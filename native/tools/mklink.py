#!/usr/bin/env python3
"""Reproduce the engine's link-time machinery for the native (ELF) link.

The engine (src/engine/) is a reconstruction that compiles back to the
retail binaries, and two of its link inputs do what no source says:

  link/aliases.rsp  /ALTERNATENAME pairs: a function or variable declared
                    and used under one name, defined under another (the
                    retail binary's one copy of code that many places
                    reached by different names)
  link/vtables.txt  stand-in vtables: a class's vtable assembled from
                    functions defined in other classes

Both name symbols as Visual C++ mangles them. This finds what the native
objects leave undefined, matches it to those lists by demangled signature
(symnames.py), and writes

  <out>/nolf_aliases.ld   a linker script of symbol assignments
                          (PROVIDE(undefined = defined);)
  <out>/nolf_vtables.S    the vtables clang never emitted, in clang's own
                          layout of each class (from probe classes derived
                          from it, compiled with -fdump-vtable-layouts), each
                          slot the function clang names where it is defined,
                          else what the lists put there
  <out>/nolf_link.txt     what is still undefined, for a person

    mklink.py <build dir> <aliases.rsp> <vtables.txt> <out dir> <archive>...
"""

import collections
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from symnames import cxxfilt, key, method_of, name_of, nm_symbols, nparams, undname  # noqa: E402


def parse_aliases(path):
    pairs = []
    for line in open(path):
        m = re.match(r"/ALTERNATENAME:(\S+)=(\S+)", line.strip())
        if m:
            pairs.append((m.group(1), m.group(2)))
    return pairs


def parse_vtables(path):
    vt, cur = collections.OrderedDict(), None
    for line in open(path):
        if line.startswith("vtable "):
            cur = line.split()[1]
            vt[cur] = []
        elif line.startswith("    ") and cur and line.strip() and not line.strip().startswith("#"):
            vt[cur].append(line.split()[0])
    return vt


def cname(n):
    """A Visual C++ C name without its decoration: _name, _name@12."""
    if n.startswith("_") and not n.startswith("__") and re.match(r"^_\w+(@\d+)?$", n):
        return re.sub(r"@\d+$", "", n[1:])
    return n


def vc_literal(sym):
    """The bytes of a Visual C++ string literal from its symbol: the text
    after the second '@' up to the last, with ?$AA for NUL and ?$xx codes."""
    body = sym.split("@", 2)[2].rsplit("@", 1)[0]
    out, i = bytearray(), 0
    while i < len(body):
        if body.startswith("?$", i):
            out.append((ord(body[i + 2]) - ord("A")) * 16 + (ord(body[i + 3]) - ord("A")))
            i += 4
        elif body[i] == "?" and i + 1 < len(body) and body[i + 1].isdigit():
            out.append(b",/\\:. \x0b\n'-"[int(body[i + 1])])
            i += 2
        else:
            out.append(ord(body[i]))
            i += 1
    return bytes(out)


class Resolver:
    def __init__(self, archives, aliases, vtables):
        self.defined, self.undefined = nm_symbols(archives)
        names = list(self.defined) + list(self.undefined)
        self.dem = cxxfilt(names)
        self.dkey = collections.defaultdict(list)
        for s in self.defined:
            self.dkey[key(self.dem[s])].append(s)
        ms = undname([a for p in aliases for a in p] + list(vtables) +
                     [s for slots in vtables.values() for s in slots])
        self.amap = {}
        self.literals = {}              # key -> the bytes of a VC string literal
        for a, b in aliases:
            ka = key(cname(ms[a]))
            if b.startswith("??_C@_"):
                self.literals[ka] = vc_literal(b)
                continue
            self.amap[ka] = key(cname(ms[b]))
        # stand-in vtables by class: [(key of slot function), ...]
        self.standin = {}
        self.standin_n = collections.Counter()
        for v, slots in vtables.items():
            k = key(ms[v])
            if k.startswith("vtable:"):
                c = k[7:].split("|")[0]
                self.standin_n[c] += 1
                # each slot as (key, its full demangled name): a destructor
                # is told by the name, which key() shortens
                self.standin.setdefault(c, [(key(cname(ms[s])), ms[s]) for s in slots])

    def find(self, k, depth=0, loose=False):
        """The defined (mangled) symbol for a key, through the alias chain.
        loose: also by name and parameter count alone, when one function
        has them (the layout dumps spell parameters with their typedefs)."""
        if k in self.dkey:
            return self.dkey[k][0]
        if loose and "(" in k:
            if not hasattr(self, "_byname"):
                self._byname = collections.defaultdict(list)
                for dk, syms in self.dkey.items():
                    if "(" in dk:
                        self._byname[(name_of(dk), nparams(dk))].extend(syms)
            hits = self._byname.get((name_of(k), nparams(k)), [])
            if len(set(hits)) == 1:
                return hits[0]
            if self.amap_loose(k) is not None:
                return self.find(self.amap_loose(k), depth + 1, loose)
        if k.startswith("vtable:"):
            return None
        if k in self.amap and depth < 12:
            return self.find(self.amap[k], depth + 1)
        return None


def _amap_loose(self, k):
    if not hasattr(self, "_abyname"):
        self._abyname = collections.defaultdict(list)
        for ak, bk in self.amap.items():
            if "(" in ak:
                self._abyname[(name_of(ak), nparams(ak))].append(bk)
    hits = self._abyname.get((name_of(k), nparams(k)), [])
    return hits[0] if len(set(hits)) == 1 else None


Resolver.amap_loose = _amap_loose


# ---- the vtables -----------------------------------------------------------------------

def object_sources(build):
    """object file name -> (source, compile command, directory)."""
    cc = json.load(open(os.path.join(build, "compile_commands.json")))
    res = {}
    for c in cc:
        out = c.get("output")
        if not out:
            args = shlex.split(c["command"])
            out = args[args.index("-o") + 1]
        res[os.path.basename(out)] = c
    return res


def referencing_objects(archives, sym):
    for a in archives:
        out = subprocess.run(["nm", "-A", "--undefined-only", a], capture_output=True, text=True).stdout
        for line in out.splitlines():
            if line.split()[-1] == sym:
                return line.split(":")[1]
    return None


LAYOUT_ENTRY = re.compile(r"^\s+(\d+) \| (.*)$")


def probe_layouts(build, archives, classes):
    """{class spelling: [entry, ...]} for each class, from probe classes
    derived from it, compiled with -fdump-vtable-layouts in a copy of a
    translation unit that uses the class."""
    objs = object_sources(build)
    by_obj = collections.defaultdict(list)
    for cls, sym in classes.items():
        o = referencing_objects(archives, sym)
        if o and o in objs:
            by_obj[o].append(cls)
    layouts = {}
    n = 0
    for o, clss in by_obj.items():
        c = objs[o]
        args = shlex.split(c["command"])
        src = c["file"]
        probes = []
        body = ['#include "%s"' % src]
        for cls in clss:
            n += 1
            p = "NolfProbe_%d" % n
            probes.append((p, cls))
            body.append("struct %s : public %s { virtual void nolf_probe_%d(); };" % (p, cls, n))
            body.append("void %s::nolf_probe_%d() {}" % (p, n))
        with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False, dir=os.path.dirname(src)) as f:
            f.write("\n".join(body) + "\n")
            tmp = f.name
        try:
            i = args.index("-o")
            a2 = args[:i] + ["-o", "/dev/null"] + args[i + 2:]
            a2 = [tmp if x == src else x for x in a2]
            a2 += ["-Xclang", "-fdump-vtable-layouts", "-w"]
            r = subprocess.run(a2, cwd=c["directory"], capture_output=True, text=True)
        finally:
            os.unlink(tmp)
        for p, cls in probes:
            m = re.search(r"Vtable for '%s' \(\d+ entries\)\.\n((?:\s+\d+ \|.*\n|\s+--.*\n)+)" % p, r.stdout)
            if not m:
                sys.stderr.write("mklink: no layout for %s (%s)\n%s\n" % (cls, o, r.stderr[-1500:]))
                continue
            entries = []
            for line in m.group(1).splitlines():
                e = LAYOUT_ENTRY.match(line)
                if e:
                    entries.append(e.group(2).strip())
            layouts[cls] = (p, entries)
    return layouts


def entry_function(e):
    """(demangled function, kind) for a layout entry: kind is 'func',
    'pure', 'complete', 'deleting', 'offset', 'rtti'."""
    if e.startswith("offset_to_top") or e.startswith("vcall_offset") or e.startswith("vbase_offset"):
        return None, "offset"
    if e.endswith(" RTTI"):
        return None, "rtti"
    kind = "func"
    if e.endswith(" [pure]"):
        kind, e = "pure", e[:-7]
    m = re.search(r" \[(complete|deleting)\]$", e)
    if m:
        kind, e = m.group(1), e[:m.start()]
    e = re.sub(r"\s*\n?\s*\[this adjustment:.*\]$", "", e)
    return e, kind


def stand_layout(stand):
    """A stand-in vtable's slots in the Itanium layout: [(key, kind)], the
    deleting destructor's one slot made two (complete, deleting)."""
    out = []
    for sk, raw in stand:
        if "deleting destructor'" in raw or "deleting dtor'" in raw:
            cls = re.sub(r"^.*?(?:__thiscall|__cdecl|__stdcall) ", "", raw).split("::`")[0]
            out += [(cls, "complete"), (cls, "deleting")]
        elif raw in ("__purecall", "_purecall"):
            out.append((raw, "pure"))
        else:
            out.append((sk, "func"))
    return out


def destructor(res, clskey, which):
    """The class's complete (D1) or base (D2) destructor symbol, if defined."""
    short = clskey.split("::")[-1].split("<")[0]
    for s in res.dkey.get(clskey + "::~" + short + "()", []):
        if s.endswith(which + "Ev"):
            return s
    return None


def build_vtables(res, build, archives, out):
    thunks = {}
    missing = {res.dem[s][len("vtable for "):]: s for s in res.undefined
               if res.dem[s].startswith("vtable for ") and not res.dem[s].startswith("vtable for __cxxabiv1::")}
    layouts = probe_layouts(build, archives, missing)
    asm, unresolved = [], []
    asm.append("/* nolf_vtables.S -- written by native/tools/mklink.py: the vtables the engine's")
    asm.append("   reconstruction leaves to its link (link/vtables.txt), in clang's layout. */")
    traps = []
    for cls, sym in sorted(missing.items()):
        clskey = key(cls + "::x()").split("::x(")[0]
        stand = res.standin.get(clskey, [])
        probe, entries = layouts.get(cls, (None, []))
        declared = [e for e in entries if entry_function(e)[1] not in ("offset", "rtti")
                    and "::nolf_probe_" not in (entry_function(e)[0] or "")]
        if os.environ.get("MKLINK_REPORT"):
            sys.stderr.write("mklink-report %s declared=%d stand=%d\n" % (cls, len(declared), len(stand)))
        # the stand-in's whole table where the class declares fewer slots
        # than Visual C++'s table has (it was truncated to them otherwise);
        # where it declares them all, its own layout, which its callers use
        if stand and res.standin_n[clskey] == 1 and len([d for d in declared
                if entry_function(d)[1] != "deleting"]) < len(stand):
            # The whole table, from the stand-in (Visual C++'s slots in
            # order) with its one destructor slot made Itanium's two: the
            # class as compiled here often declares only the few slots
            # its own file calls (CLTClientQ404: 2 of ILTClient's 113),
            # and the game calls the rest through the SDK's interface,
            # whose layout this is (no interface here overloads a virtual).
            asm.append("")
            asm.append("    .section .data.rel.ro.%s,\"aw\"" % sym)
            asm.append("    .globl %s" % sym)
            asm.append("    .p2align 3")
            asm.append("%s:  /* vtable for %s, from link/vtables.txt */" % (sym, cls))
            asm.append("    .dc.a 0  /* offset_to_top */")
            asm.append("    .dc.a 0  /* RTTI */")
            # the slots the class itself declares should be where the
            # stand-in has them; say so where not (an overload Visual C++
            # ordered differently, or a view's slot guessed wrong)
            sl = stand_layout(stand)
            for i, e in enumerate(declared):
                fn, kind = entry_function(e)
                if kind in ("complete", "deleting"):
                    ok = i < len(sl) and sl[i][1] == kind
                else:
                    m = re.search(r"([~\w]+)\(", fn or "")
                    if not m or re.match(r"_[a-z]{1,3}[0-9a-f]", m.group(1)):
                        continue
                    ok = i < len(sl) and sl[i][1] == "func" and method_of(sl[i][0]) == m.group(1)
                if not ok:
                    sys.stderr.write("mklink: %s slot %d: the class has %s, link/vtables.txt %s\n"
                                     % (cls, i, fn or kind, sl[i] if i < len(sl) else "nothing"))
            for i, (sk, kind) in enumerate(sl):
                target = None
                if kind == "pure":
                    target = "__cxa_pure_virtual"
                elif kind in ("complete", "deleting"):
                    other = key(sk + "::x()").split("::x(")[0]
                    d1 = (destructor(res, other, "D1") or destructor(res, other, "D2") or
                          destructor(res, clskey, "D1") or destructor(res, clskey, "D2"))
                    if d1 and kind == "complete":
                        target = d1
                    elif d1:
                        target = re.sub(r"D[12]Ev$", "D0Ev", d1)
                        if target not in res.defined:
                            thunks[target] = d1
                else:
                    target = res.find(sk) or res.find(sk, loose=True)
                if not target:
                    unresolved.append("vtable %s slot %d: %s" % (cls, i, sk))
                    target = "nolf_vtrap_%d" % len(traps)
                    traps.append("%s slot %d (%s)" % (cls, i, sk))
                asm.append("    .dc.a %s  /* %d: %s */" % (target, i, sk[:120]))
            continue
        if cls not in layouts:
            unresolved.append("vtable %s: no layout" % cls)
            continue
        asm.append("")
        asm.append("    .section .data.rel.ro.%s,\"aw\"" % sym)
        asm.append("    .globl %s" % sym)
        asm.append("    .p2align 3")
        asm.append("%s:  /* vtable for %s */" % (sym, cls))
        for e in entries:
            fn, kind = entry_function(e)
            if fn and "NolfProbe_" in fn and kind == "func":
                continue                    # the probe's own slot
            if kind in ("offset", "rtti"):
                asm.append("    .dc.a 0  /* %s */" % e)
                continue
            if kind == "pure":
                asm.append("    .dc.a __cxa_pure_virtual  /* %s */" % fn)
                continue
            if kind in ("complete", "deleting"):
                # the probe's implicit destructor stands for the class's own,
                # or, where the source defines none, for the one the
                # stand-in vtable has (another class's, by alias)
                d1 = destructor(res, clskey, "D1") or destructor(res, clskey, "D2")
                if not d1:
                    for sk, raw in stand:
                        if "deleting destructor'" in raw or "deleting dtor'" in raw:
                            other = key(re.sub(r"^.*?(?:__thiscall|__cdecl|__stdcall) ", "", raw).split("::`")[0] + "::x()").split("::x(")[0]
                            d1 = destructor(res, other, "D1") or destructor(res, other, "D2")
                            if d1:
                                break
                if not d1:
                    unresolved.append("vtable %s: %s destructor" % (cls, kind))
                    asm.append("    .dc.a __cxa_pure_virtual  /* %s destructor: none */" % kind)
                    continue
                if kind == "complete":
                    target = d1
                else:
                    target = re.sub(r"D[12]Ev$", "D0Ev", d1)
                    if target not in res.defined:
                        thunks[target] = d1
                asm.append("    .dc.a %s  /* %s destructor */" % (target, kind))
                continue
            k = key(fn)
            target = res.find(k) or res.find(k, loose=True)
            if not target:
                # what the stand-in vtable has in that method's slot
                cands = [s for s, _ in stand if method_of(s) == method_of(k) and nparams(s) == nparams(k)]
                for c in cands:
                    target = res.find(c) or res.find(c, loose=True)
                    if target:
                        break
            if not target:
                unresolved.append("vtable %s: %s" % (cls, fn))
                target = "__cxa_pure_virtual"
            asm.append("    .dc.a %s  /* %s */" % (target, fn))
    # tables only: the stack stays non-executable (the GNU linker otherwise
    # warns, and makes the whole program's stack executable)
    asm.append("")
    asm.append("    .section .note.GNU-stack,\"\",@progbits")
    with open(os.path.join(out, "nolf_vtables.S"), "w") as f:
        f.write("\n".join(asm) + "\n")
    # deleting destructors for the vtables made here: the complete
    # destructor, then operator delete (what clang emits beside a vtable)
    c = ["/* nolf_thunks.c -- written by native/tools/mklink.py: deleting destructors",
         "   for the vtables in nolf_vtables.S. */",
         "extern void nolf_operator_delete(void* p) __asm__(\"_ZdlPv\");"]
    for i, (d0, d1) in enumerate(sorted(thunks.items())):
        c.append("extern void nolf_d1_%d(void* p) __asm__(\"%s\");" % (i, d1))
        c.append("void nolf_d0_%d(void* p) __asm__(\"%s\");" % (i, d0))
        c.append("void nolf_d0_%d(void* p) { nolf_d1_%d(p); nolf_operator_delete(p); }" % (i, i))
    c.append("extern void nolf_unresolved(const char* pName);")
    for i, t in enumerate(traps):
        c.append('void nolf_vtrap_%d(void) { nolf_unresolved("vtable %s"); }' % (i, t.replace("\\", "\\\\").replace('"', "'")))
    with open(os.path.join(out, "nolf_thunks.c"), "w") as f:
        f.write("\n".join(c) + "\n")
    return set(missing.values()), unresolved


def main():
    build, aliases_rsp, vtables_txt, out = sys.argv[1:5]
    archives = sys.argv[5:]
    os.makedirs(out, exist_ok=True)
    res = Resolver(archives, parse_aliases(aliases_rsp), parse_vtables(vtables_txt))
    vt_syms, vt_unres = build_vtables(res, build, archives, out)

    lines = ["/* nolf_aliases.ld -- written by native/tools/mklink.py: link/aliases.rsp's",
             "   /ALTERNATENAME pairs for the ELF linker. */"]
    left = []
    lits = []
    traps = []
    for s in sorted(res.undefined):
        if s in vt_syms:
            continue
        k = key(res.dem[s])
        if k in res.literals:
            lits.append((s, res.literals[k]))
            continue
        target = res.find(k)
        if target:
            lines.append("PROVIDE(%s = %s);" % (s, target))
            continue
        # a variable standing for a vtable: the vtable's first slot, where
        # Visual C++'s ??_7 symbol points
        chain = k
        for _ in range(12):
            if chain not in res.amap:
                break
            chain = res.amap[chain]
        if chain.startswith("vtable:"):
            cls = chain[7:].split("|")[0]
            vsym = None
            for d in list(res.defined) + list(vt_syms):
                if res.dem.get(d, "") == "vtable for " + cls or (d in vt_syms and key(res.dem.get(d, "")) == chain):
                    vsym = d
            if vsym:
                lines.append("PROVIDE(%s = %s + %d);" % (s, vsym, 2 * 4))
                continue
        # an engine function with no definition and no alias: the Windows
        # build never referenced it (code VC6 inlined or left out); a trap
        # that names it, should it ever be called here
        d = res.dem[s]
        if s.startswith("_Z") and "(" in d and not d.startswith("std::") and "operator" not in d:
            traps.append((s, d))
            continue
        left.append(d)
    # every target as EXTERN too: an alias does not by itself make the
    # linker take its target out of an archive (a target in the lithshared
    # libraries, which are not linked whole). The script goes on the link
    # line before the archives, so the EXTERNs are seen first.
    targets = sorted(set(re.findall(r"= ([^ ;+)]+)", "\n".join(lines))))
    with open(os.path.join(out, "nolf_aliases.ld"), "w") as f:
        f.write("".join("EXTERN(%s)\n" % t for t in targets))
        f.write("\n".join(lines) + "\n")
    # variables the reconstruction puts on Visual C++'s string literals:
    # defined here as those bytes
    with open(os.path.join(out, "nolf_thunks.c"), "a") as f:
        for i, (s, b) in enumerate(lits):
            esc = "".join("\\x%02x" % c for c in b)
            f.write('const char nolf_lit_%d[%d] __asm__("%s") __attribute__((aligned(4))) = "%s";\n'
                    % (i, max(len(b), 4), s, esc))
    with open(os.path.join(out, "nolf_thunks.c"), "a") as f:
        f.write("extern void nolf_unresolved(const char* pName);\n")
        for i, (s, d) in enumerate(traps):
            f.write('void nolf_trap_%d(void) __asm__("%s");\n' % (i, s))
            f.write('__attribute__((weak)) void nolf_trap_%d(void) { nolf_unresolved("%s"); }\n'
                    % (i, d.replace("\\", "\\\\").replace('"', '\\"')))
    with open(os.path.join(out, "nolf_link.txt"), "w") as f:
        f.write("\n".join(sorted(left) + sorted(vt_unres)) + "\n")
    print("mklink: %d aliases, %d vtables (%d slots trap), %d traps, %d symbols left for the platform layer"
          % (len(lines) - 2, len(vt_syms), len(vt_unres), len(traps), len(left)))


if __name__ == "__main__":
    main()
