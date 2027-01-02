#!/usr/bin/env python3
"""The 64-bit server.dll's link inputs, from the 32-bit ones.

    build/x64link.py <output directory> <directory of .obj files>...

server.dll's sources describe some classes and functions more than once,
under different names. For the 32-bit link, src/engine/server/link/ ties the
names together: aliases.rsp says which function each undefined name is, and
vtables.txt what is in each vtable. Both use Visual C++ 6's decorated names,
which hold the 32-bit calling convention and pointer size. This translates
them, so that the two builds have one list:

    alias.rsp   lld-link's /alternatename options
    vtables.s   the vtables, as assembler source

A name of one kind is matched to the other by what it demangles to. Where
that differs (an argument that is a DWORD in one and a pointer in the other),
the name without its arguments decides, if only one function has it. A vtable
slot that nothing matches is an error. An undefined name that nothing matches
is left for the linker to find in a library, or to report.
"""
import collections
import glob
import os
import re
import subprocess
import sys

LINK = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/engine/server/link/")

# The compiled table does: it is live only while the object is destroyed.
SKIP_VTABLES = {"??_7ILTCommon@@6B@"}
# What has no 32-bit counterpart to translate (servermsg.h).
EXTRA = {"?_v00@ServerMessage@@UEAAXXZ": "msg64_DeleteMessage"}
# The retail linker folded functions whose x86 bytes were the same, so its
# tables name one of them for both. In x64 a float and a DWORD travel in
# different registers, so the two need their own: where two neighbours are
# the same, the first is the DWORD's.
FOLDED = {
    "?WriteFloat@LMessageImpl@@QAEKM@Z": "?WriteDWord@LMessageImpl@@QAEKK@Z",
    "?ReadFloatFL@LMessageImpl@@QAEKAAM@Z": "?ReadDWordFL@LMessageImpl@@QAEKAAK@Z",
}


def demangle(names):
    """{decorated name: what it means}"""
    out = subprocess.run(["llvm-undname"], input="\n".join(names) + "\n", capture_output=True, text=True).stdout
    res = {}
    for block in out.split("\n\n"):
        lines = block.strip().split("\n")
        if len(lines) >= 2:
            res[lines[0]] = lines[1]
    return res


def canonical(d):
    """A demangled name without what differs between 32 and 64 bits."""
    d = re.sub(r"\b(__cdecl|__thiscall|__stdcall|__fastcall|__ptr64|public:|private:|protected:)\s*", "", d)
    d = re.sub(r"\b(class|struct|enum|union) ", "", d)
    return re.sub(r"\s+", " ", d).strip()


def bare(c):
    """A canonical name without its result and arguments."""
    m = re.search(r"([\w:<>*~$ ,?`']+?)\(", c)
    s = (m[1] if m else c).strip()
    k = re.search(r"\S+::`[^']+'$", s)
    if k:
        return k[0]
    depth, out = 0, ""
    for ch in reversed(s):
        depth += (ch == ">") - (ch == "<")
        if ch == " " and depth == 0:
            break
        out = ch + out
    return out.lstrip("*&")


def n_args(c):
    """The number of arguments of a canonical name."""
    m = re.search(r"\((.*)\)", c)
    if not m or m[1] in ("", "void"):
        return 0
    depth, n = 0, 1
    for ch in m[1]:
        depth += (ch in "<([") - (ch in ">)]")
        n += ch == "," and depth == 0
    return n


def read_symbols(directories):
    """(defined, undefined) names of the objects"""
    defined, undefined = set(), set()
    objects = [o for d in directories for o in sorted(glob.glob(d + "/*.obj"))]
    r = subprocess.run(["llvm-nm"] + objects, capture_output=True, text=True)
    if r.returncode:
        sys.exit("x64link.py: llvm-nm: " + r.stderr)
    for line in r.stdout.splitlines():
        m = re.match(r"^\s*[0-9a-f]*\s+(\w)\s+(\S+)$", line)
        if m and m[1] == "U":
            undefined.add(m[2])
        elif m and m[1] in "TDBRVWCS":
            defined.add(m[2])
    return defined, undefined - defined


def read_aliases():
    """[(name, the function it is)]"""
    with open(LINK + "aliases.rsp") as f:
        return [tuple(l.strip()[len("/ALTERNATENAME:"):].split("=", 1)) for l in f if l.startswith("/ALTERNATENAME:")]


def read_vtables():
    """{vtable: [function of each slot]}"""
    tables, cur = {}, None
    with open(LINK + "vtables.txt") as f:
        for l in f:
            l = l.split("#")[0].rstrip()
            if l.startswith("vtable "):
                cur = tables.setdefault(l.split()[1], [])
            elif l.strip() and not l.startswith("%"):
                cur.append(l.strip())
    for slots in tables.values():
        for i in range(len(slots) - 1):
            if slots[i] == slots[i + 1] and slots[i] in FOLDED:
                slots[i] = FOLDED[slots[i]]
    return tables


class Ties:
    def __init__(self, defined, undefined, aliases, vtables):
        names = defined | undefined | {x for p in aliases for x in p} | {s for v in vtables.values() for s in v}
        meaning = demangle(n for n in names if n.startswith("?"))
        self.defined = defined
        self.canon = {n: canonical(meaning.get(n, n)) if n.startswith("?") else n.lstrip("_") for n in names}
        self.exact, self.by_name, self.no_targs = (collections.defaultdict(set) for _ in range(3))
        for n in defined:
            c = self.canon[n]
            self.exact[c].add(n)
            self.by_name[bare(c)].add(n)
            k = re.sub(r"(::\w+)<[^<>]*>\(", r"\g<1>(", c)   # VC6 leaves out a function's template arguments
            if k != c:
                self.no_targs[k].add(n)
        self.alias = {self.canon[a]: b for a, b in aliases}
        self.alias_by_name = collections.defaultdict(set)
        for a, b in aliases:
            self.alias_by_name[bare(self.canon[a])].add(b)

    def target(self, x86, seen=()):
        """The x64 function that a 32-bit name stands for, or None."""
        c = self.canon[x86]
        m = re.match(r"\?\?_[GE](\w+)@@", x86)
        if m and "del64_" + m[1] in self.defined:   # the deleting destructors written out in the source
            return "del64_" + m[1]
        if self.exact[c]:
            return min(self.exact[c])
        if c in self.alias and x86 not in seen:
            return self.target(self.alias[c], seen + (x86,))
        if c == "purecall":
            return "_purecall"
        if c.startswith("imp__"):   # a library's function, by its import thunk
            return re.sub(r"@[0-9]+$", "", c[len("imp__"):])
        if self.no_targs[c]:
            return min(self.no_targs[c])
        found = self.by_name[bare(c)]
        if len(found) > 1:
            found = {x for x in found if n_args(self.canon[x]) == n_args(c)}
        return next(iter(found)) if len(found) == 1 else None

    def resolve(self, name):
        """The function that an undefined x64 name is tied to, or None."""
        if name in EXTRA:
            return EXTRA[name]
        c = self.canon[name]
        if c.startswith("virtual unsigned long ILTPhysics::"):   # the SDK's class; CommonPhysicsLT has the bodies
            t = self.exact[c.replace("ILTPhysics::", "CommonPhysicsLT::", 1)]
            if t:
                return min(t)
        b = self.alias.get(c)
        if not b and len(self.alias_by_name[bare(c)]) == 1:
            b = next(iter(self.alias_by_name[bare(c)]))
        return self.target(b) if b else None


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    outdir = sys.argv[1]
    defined, undefined = read_symbols(sys.argv[2:])
    aliases, vtables = read_aliases(), read_vtables()
    ties = Ties(defined, undefined, aliases, vtables)
    with open(outdir + "/alias.rsp", "w") as f:
        for name in sorted(undefined):
            t = ties.resolve(name)
            if t:
                f.write(f"/alternatename:{name}={t}\n")
    lost = []
    with open(outdir + "/vtables.s", "w") as f:
        f.write('.section .rdata,"dr"\n')
        for table, slots in vtables.items():
            if table in SKIP_VTABLES:
                continue
            f.write(f'.p2align 3\n.quad 0\n.globl "{table}"\n"{table}":\n')   # the word before it: RTTI, which there is none of
            for i, slot in enumerate(slots):
                t = ties.target(slot)
                if not t:
                    lost.append(f"{table} slot {i}: {ties.canon[slot]}")
                f.write(f'.quad "{t or "_purecall"}"\n')
    if lost:
        sys.exit("x64link.py: no 64-bit function for these vtable slots:\n  " + "\n  ".join(lost))


if __name__ == "__main__":
    main()
