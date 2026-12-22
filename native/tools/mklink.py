#!/usr/bin/env python3
"""mklink.py -- the reconstruction's link, for the ELF linker.

The game's C++ is compiled to Microsoft's ABI in ELF objects (clang's
i686-pc-windows-msvc-elf target), so its symbols have Visual C++'s names
and lithtech.exe's own link lists apply as they are:

  link/aliases.rsp   /ALTERNATENAME:a=b  -- where a is not defined, it is b
  link/vtables.txt   the vtables no source emits, slot by slot

Two things need translating. ELF linkers read '@' in a name as a symbol
version and choke on '?', so every such name is respelled ('?' as '$', '@'
as '.') in copies of the archives. And the lists become a linker script
(PROVIDE) and an assembly file.

  mklink.py escape <out dir> <archive...>
      copies each archive to <out dir>, its names respelled
  mklink.py link <out dir> <aliases.rsp[,more.rsp]|-> <vtables.txt|-> <escaped archive...>
      writes, for the program or module linked from those archives,
      <out dir>/aliases.ld    the aliases, and EXTERNs for their targets
      <out dir>/tables.S      the vtables and string literals; a trap that
                              names itself for each C++ function nothing
                              defines (Visual C++ inlined it, or no code
                              reaches it)
      <out dir>/report.txt    what was generated, and the C names left to
                              the platform layer and the C library
"""
import collections
import os
import re
import subprocess
import sys


def esc(n):
    return n.replace("?", "$").replace("@", ".")


# operator new and delete: native/msrt/msrt.c
RUNTIME = {"$$2.YAPAXI.Z", "$$3.YAXPAX.Z", "$$_U.YAPAXI.Z", "$$_V.YAXPAX.Z"}


def symbols(archive):
    defined, undefined = set(), set()
    for l in subprocess.run(["nm", archive], capture_output=True, text=True).stdout.splitlines():
        p = l.split()
        if len(p) < 2 or l.endswith(":"):
            continue
        (undefined if p[-2] in ("U", "w", "v") else defined).add(p[-1])
    return defined, undefined


def escape(out, archives):
    os.makedirs(out, exist_ok=True)
    for a in archives:
        names = set()
        for l in subprocess.run(["nm", "-a", a], capture_output=True, text=True).stdout.splitlines():
            p = l.split()
            if p and ("@" in p[-1] or "?" in p[-1]):
                names.add(p[-1])
        dst = os.path.join(out, os.path.basename(a))
        if os.path.exists(dst):
            os.unlink(dst)
        ren = dst + ".names"
        with open(ren, "w") as f:
            f.writelines("%s %s\n" % (n, esc(n)) for n in sorted(names))
        subprocess.run(["objcopy", "--redefine-syms=" + ren, a, dst], check=True)


def c_name(n):
    """A name from the lists as the objects have it: C names lose Visual
    C++'s leading underscore and stdcall's argument size."""
    if n.startswith("_") and not n.startswith("__imp"):
        return re.sub(r"@\d+$", "", n[1:])
    return n


def trapped_deletes(archive):
    """The deleting destructors of abstract classes: clang makes each a lone
    `ud2` (nothing can be of such a class). But the classes here are often
    views of real ones, their pure slots only the ones a file does not call,
    and objects do have these in their tables."""
    r = subprocess.run(["nm", "-S", "--defined-only", archive], capture_output=True, text=True).stdout
    return {p[3] for p in (l.split() for l in r.split("\n"))
            if len(p) == 4 and p[3].startswith("$$_G") and int(p[1], 16) == 2}


def vc_literal(sym):
    body = sym.split("@", 2)[2].rsplit("@", 1)[0]
    out, i = bytearray(), 0
    while i < len(body):
        if body.startswith("?$", i):
            out.append((ord(body[i + 2]) - 65) * 16 + (ord(body[i + 3]) - 65))
            i += 4
        elif body[i] == "?" and body[i + 1].isdigit():
            out.append(b",/\\:. \x0b\n'-"[int(body[i + 1])])
            i += 2
        else:
            out.append(ord(body[i]))
            i += 1
    return bytes(out)


def link(out, aliases, vtables, archives):
    os.makedirs(out, exist_ok=True)
    defined, undefined = set(), set()
    for a in archives:
        d, u = symbols(a)
        defined |= d
        undefined |= u
    amap = {}
    if aliases != "-":
        for l in (l for f in aliases.split(",") for l in open(f)):
            m = re.match(r"/ALTERNATENAME:(\S+?)=(\S+)", l.strip())
            if m:
                amap[c_name(m.group(1))] = c_name(m.group(2))
    vt = collections.OrderedDict()
    if vtables != "-":
        cur = None
        for l in open(vtables):
            if l.startswith("vtable "):
                cur = l.split()[1]
                vt[cur] = []
            elif l.startswith("    ") and cur and l.strip() and not l.strip().startswith("#"):
                vt[cur].append(c_name(l.split()[0]))

    # Visual C++ 6 names a function template's instance without its
    # arguments; clang, as later versions, with them (??$ReadType@E@CPacket)
    templates = collections.defaultdict(list)
    for d in defined:
        m = re.match(r"\$\$\$(\w+)\.", d)
        if m:
            templates[m.group(1)].append(d)

    def template(n):
        m = re.match(r"\?(\w+)@(.*)$", n)
        rest = esc("@" + m.group(2)) if m else ""
        hits = [d for d in templates.get(m.group(1), []) if d.endswith(rest)] if m else []
        return hits[0] if len(hits) == 1 else None

    def resolve(n):
        """What a name comes to: (name, how), through the aliases."""
        for _ in range(20):
            if n in vt:                     # the list's, over any partial one
                return n, "vtable"
            if esc(n) in defined:
                return n, "defined"
            if template(n):
                return template(n), "defined"
            if n not in amap:
                break
            n = amap[n]
        if n.startswith("??_C@"):
            return n, "literal"
        if not n.startswith("?"):
            return n, "c"
        return n, "missing"

    unesc = {esc(n): n for n in list(amap) + list(vt) + [s for v in vt.values() for s in v]}
    externs, provides, need_vt, literals, traps, left = set(), [], [], set(), {}, set()
    seen_vt = set()

    def target(n):
        r, how = resolve(n)
        if how == "vtable":
            if r not in seen_vt:
                seen_vt.add(r)
                need_vt.append(r)
        elif how == "literal":
            literals.add(r)
        elif how == "missing":
            traps[esc(r)] = r
        elif how == "c":
            left.add(r)
        externs.add(esc(r))
        return esc(r)

    for v in vt:
        if esc(v) in defined or esc(v) in undefined:
            target(v)
    for u in sorted(undefined - defined):
        n = unesc.get(u, u)
        if n in amap or n in vt:
            t = target(n)
            if t != u:
                provides.append((u, t))
        elif u in RUNTIME:
            continue
        elif u.startswith("$"):
            m = re.match(r"\$(\w+)(\..*)$", u)
            hits = [d for d in templates.get(m.group(1), []) if d.endswith(m.group(2))] if m else []
            if len(hits) == 1:
                externs.add(hits[0])
                provides.append((u, hits[0]))
            else:
                traps[u] = u
        else:
            left.add(u)
    asm = ["/* tables.S -- written by native/tools/mklink.py */"]
    # the deleting destructors clang left out: destroy, delete when asked to
    deletes = set().union(*(trapped_deletes(a) for a in archives))
    for d in sorted(deletes):
        cls, how = re.match(r"\$\$_G(.*)\.\.([A-Z]AE)PAXI\.Z$", d).groups()
        dtor = "$$1%s..%s.XZ" % (cls, how)
        n = unesc.get(dtor, "??1%s@@%s@XZ" % (cls.replace(".", "@"), how))
        body = target(n) if dtor in defined or resolve(n)[1] == "defined" else None
        own = "$$3%s..SAXPAX.Z" % cls
        asm += ["", '    .section .text.nolf_delete,"ax"', '    .globl "%s"' % d, '    .type "%s", @function' % d, '"%s":' % d,
                "    push %esi", "    mov %ecx, %esi"]
        asm += ['    call "%s"' % body] if body else []
        asm += ["    testb $1, 8(%esp)", "    jz 1f", "    push %esi",
                '    call "%s"' % (own if own in defined else "$$3.YAXPAX.Z"), "    add $4, %esp",
                "1:  mov %esi, %eax", "    pop %esi", "    ret $4"]
    ptr = '    .dc.a "%s"'
    i = 0
    while i < len(need_vt):                 # a table's slots can want more tables
        v = need_vt[i]
        i += 1
        asm += ["", '    .section .data.rel.ro.nolf_vt%d,"aw"' % i, '    .globl "%s"' % esc(v), "    .p2align 3",
                "    .dc.a 0", '"%s":' % esc(v)]
        asm += [ptr % target(s) for s in vt[v]]
    for s in sorted(literals):
        asm += ["", '    .section .rodata,"a"', '    .globl "%s"' % esc(s), '"%s":' % esc(s),
                "    .byte " + ", ".join(str(b) for b in vc_literal(s))]
    asm += ["", "    .text"]
    for k, (e, n) in enumerate(sorted(traps.items())):
        asm += ['    .weak "%s"' % e, '"%s":' % e, "    call nolf_trap_here%d" % k,
                "nolf_trap_here%d:" % k, "    pop %eax",
                "    lea nolf_trap_name%d-nolf_trap_here%d(%%eax), %%eax" % (k, k), "    push %eax",
                "    call *nolf_p_unresolved", '    .byte 0x0f, 0x0b', 'nolf_trap_name%d: .asciz "%s"' % (k, n)]
    asm += ["", "    .data", "    .p2align 2", "nolf_p_unresolved: .long nolf_unresolved"]
    asm += ["", '    .section .note.GNU-stack,"",@progbits']
    open(os.path.join(out, "tables.S"), "w").write("\n".join(asm) + "\n")
    with open(os.path.join(out, "aliases.ld"), "w") as f:
        f.write("/* written by native/tools/mklink.py */\n")
        # an alias does not make the linker take its target out of an
        # archive; an EXTERN does (the script comes before the archives)
        f.writelines("EXTERN(\"%s\")\n" % e for e in sorted(externs))
        f.writelines("PROVIDE(\"%s\" = \"%s\");\n" % p for p in provides)
    with open(os.path.join(out, "report.txt"), "w") as f:
        f.write("vtables:\n" + "".join("  %s (%d slots)\n" % (v, len(vt[v])) for v in need_vt))
        f.write("traps:\n" + "".join("  %s\n" % n for n in sorted(traps.values())))
        f.write("C names left:\n" + "".join("  %s\n" % n for n in sorted(left)))
    print("mklink %s: %d aliases, %d vtables, %d deletes, %d traps" %
          (os.path.basename(out), len(provides), len(need_vt), len(deletes), len(traps)))


if __name__ == "__main__":
    if sys.argv[1] == "escape":
        escape(sys.argv[2], sys.argv[3:])
    else:
        link(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:])
