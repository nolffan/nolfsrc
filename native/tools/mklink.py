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
  mklink.py link64 <arch> <the same>
      for the builds that keep 32-bit pointers in a 64-bit program
      (tools/ir32.py; the names are respelled already): the same in <arch>'s
      assembly, and what native/host/image.cpp fills in when it loads the
      result: nolf_imports, the functions the C library, the platform layer
      and the device under the renderer provide, each behind a jump through
      a 64-bit address; and nolf_spares, jumps for functions of theirs the
      game is given pointers to
"""
import collections
import os
import re
import shutil
import subprocess
import sys


def esc(n):
    # ("$d..." and "$x..." are marks of the linker's own on ARM)
    m = "v" if n[:2] in ("?d", "?x") else ""
    return m + n.replace("?", "$").replace("@", ".")


# operator new and delete: native/msrt/msrt.c
RUNTIME = {"$$2.YAPAXI.Z", "$$3.YAXPAX.Z", "$$_U.YAPAXI.Z", "$$_V.YAXPAX.Z"}


ARCH = "x86"
NM = "nm"
SPARES = 96


def symbols(archive):
    defined, undefined = set(), set()
    for l in subprocess.run([NM, archive], capture_output=True, text=True).stdout.splitlines():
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


def code64_delete(name, body, own):
    asm = ["", '    .section .text.nolf_delete,"ax"', "    .p2align 2", '    .globl "%s"' % name,
           '    .type "%s", %%function' % name, '"%s":' % name]
    if ARCH == "x86_64":
        asm += ["    push %rbx", "    push %rsi", "    sub $8, %rsp", "    mov %edi, %ebx"]
        asm += ['    call "%s"' % body] if body else []
        return asm + ["    add $8, %rsp", "    pop %rsi", "    testb $1, %sil", "    jz 1f", "    mov %ebx, %edi",
                      '    call "%s"' % own, "1:  mov %ebx, %eax", "    pop %rbx", "    ret"]
    asm += ["    stp x29, x30, [sp, #-32]!", "    mov x29, sp", "    stp x19, x20, [sp, #16]", "    mov w19, w0",
            "    mov w20, w1"]
    asm += ['    bl "%s"' % body] if body else []
    return asm + ["    tbz w20, #0, 1f", "    mov w0, w19", '    bl "%s"' % own, "1:  mov w0, w19",
                  "    ldp x19, x20, [sp, #16]", "    ldp x29, x30, [sp], #32", "    ret"]


def code64_traps(traps):
    asm = []
    for k, (e, n) in enumerate(sorted(traps.items())):
        asm += ["    .p2align 2", '    .weak "%s"' % e, '"%s":' % e]
        if ARCH == "x86_64":
            asm += ["    lea nolf_trap_name%d(%%rip), %%edi" % k, "    and $-16, %rsp", "    call nolf_unresolved", "    ud2"]
        else:
            asm += ["    adrp x0, nolf_trap_name%d" % k, "    add w0, w0, :lo12:nolf_trap_name%d" % k,
                    "    bl nolf_unresolved", "    brk #1"]
        asm += ['    .section .rodata', 'nolf_trap_name%d: .asciz "%s"' % (k, n), "    .text"]
    return asm


def code64_jump(table, k):
    if ARCH == "x86_64":
        return ["    jmp *%s+%d(%%rip)" % (table, 16 * k + 8)]
    return ["    adrp x16, %s+%d" % (table, 16 * k + 8), "    ldr x17, [x16, :lo12:%s+%d]" % (table, 16 * k + 8), "    br x17"]


def code64_imports(names):
    if "nolf_unresolved" not in names:
        names = sorted(names + ["nolf_unresolved"])
    asm = []
    for k, n in enumerate(names):
        asm += ["    .p2align 2", "    .hidden %s" % n, "    .globl %s" % n, "    .type %s, %%function" % n, "%s:" % n]
        asm += code64_jump("nolf_imports", k)
    for k in range(SPARES):
        asm += ["    .p2align 2", "nolf_spare%d:" % k] + code64_jump("nolf_spares", k)
    asm += ["    .section .rodata"] + ['nolf_import_name%d: .asciz "%s"' % (k, n) for k, n in enumerate(names)]
    asm += ["    .data", "    .p2align 4", "    .globl nolf_imports", "nolf_imports:"]
    asm += ["    .long nolf_import_name%d, 0\n    .quad 0" % k for k in range(len(names))] + ["    .long 0, 0\n    .quad 0"]
    asm += ["    .p2align 4", "    .globl nolf_spares", "nolf_spares:"]
    asm += ["    .long nolf_spare%d, 0\n    .quad 0" % k for k in range(SPARES)] + ["    .long 0, 0\n    .quad 0"]
    return asm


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
        elif u.startswith(("$", "v$")):
            m = re.match(r"v?\$(\w+)(\..*)$", u)
            hits = [d for d in templates.get(m.group(1), []) if d.endswith(m.group(2))] if m else []
            if len(hits) == 1:
                externs.add(hits[0])
                provides.append((u, hits[0]))
            else:
                traps[u] = u
        else:
            left.add(u)
    asm = ["/* tables.S -- written by native/tools/mklink.py */"]
    ptr = '    .long "%s"'
    i = 0
    while i < len(need_vt):                 # a table's slots can want more tables
        v = need_vt[i]
        i += 1
        asm += ["", '    .section .data.rel.ro.nolf_vt%d,"aw"' % i, '    .globl "%s"' % esc(v), "    .p2align 3",
                "    .long 0", '"%s":' % esc(v)]
        asm += [ptr % target(s) for s in vt[v]]
    # the deleting destructors clang left out: destroy, delete when asked to
    if ARCH == "x86":
        deletes = set().union(*(trapped_deletes(a) for a in archives))
    else:
        deletes = {t for t in traps if t.startswith("$$_G") and t.endswith("AEPAXI.Z")}
    for d in sorted(deletes):
        cls, how = re.match(r"\$\$_G(.*)\.\.([A-Z]AE)PAXI\.Z$", d).groups()
        dtor = "$$1%s..%s.XZ" % (cls, how)
        n = unesc.get(dtor, "??1%s@@%s@XZ" % (cls.replace(".", "@"), how))
        body = target(n) if dtor in defined or resolve(n)[1] == "defined" else None
        own = "$$3%s..SAXPAX.Z" % cls
        own = own if own in defined else "$$3.YAXPAX.Z"
        if ARCH != "x86":
            asm += code64_delete(d, body, own)
            continue
        asm += ["", '    .section .text.nolf_delete,"ax"', '    .globl "%s"' % d, '    .type "%s", @function' % d, '"%s":' % d,
                "    push %esi", "    mov %ecx, %esi"]
        asm += ['    call "%s"' % body] if body else []
        asm += ["    testb $1, 8(%esp)", "    jz 1f", "    push %esi",
                '    call "%s"' % own, "    add $4, %esp",
                "1:  mov %esi, %eax", "    pop %esi", "    ret $4"]
    for d in deletes:
        traps.pop(d, None)
    for s in sorted(literals):
        asm += ["", '    .section .rodata,"a"', '    .globl "%s"' % esc(s), '"%s":' % esc(s),
                "    .byte " + ", ".join(str(b) for b in vc_literal(s))]
    asm += ["", "    .text"]
    ntraps = sorted(traps.values())
    if ARCH != "x86":
        asm += code64_traps(traps) + code64_imports(sorted(n for n in left if n not in defined))
        traps = {}
    for k, (e, n) in enumerate(sorted(traps.items())):
        asm += ['    .weak "%s"' % e, '"%s":' % e, "    call nolf_trap_here%d" % k,
                "nolf_trap_here%d:" % k, "    pop %eax",
                "    lea nolf_trap_name%d-nolf_trap_here%d(%%eax), %%eax" % (k, k), "    push %eax",
                "    call *nolf_p_unresolved", '    .byte 0x0f, 0x0b', 'nolf_trap_name%d: .asciz "%s"' % (k, n)]
    if ARCH == "x86":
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
        f.write("traps:\n" + "".join("  %s\n" % n for n in ntraps))
        f.write("C names left:\n" + "".join("  %s\n" % n for n in sorted(left)))
    print("mklink %s: %d aliases, %d vtables, %d deletes, %d traps" %
          (os.path.basename(out), len(provides), len(need_vt), len(deletes), len(ntraps)))


if __name__ == "__main__":
    if sys.argv[1] == "escape":
        escape(sys.argv[2], sys.argv[3:])
    elif sys.argv[1] == "link64":
        ARCH = sys.argv[2]
        NM = shutil.which("aarch64-linux-gnu-nm") or "llvm-nm" if ARCH == "aarch64" else "nm"
        link(sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6:])
    else:
        link(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:])
