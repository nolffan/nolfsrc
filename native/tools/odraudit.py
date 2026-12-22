#!/usr/bin/env python3
"""odraudit.py -- find inline functions and vtables of one name whose
contents differ between objects.

Each file of the reconstruction describes the classes it uses for itself,
sometimes under one name with different bodies. Visual C++ expanded those
bodies in place; here they are emitted (-fno-inline), and the linker keeps
one copy of each name for the whole program: the wrong one, for the files
that meant another.

  odraudit.py <archive...>        (needs pyelftools)
"""
import collections
import io
import subprocess
import sys

from elftools.elf.elffile import ELFFile


def members(path):
    d = open(path, "rb").read()
    pos, names = 8, b""
    while pos < len(d):
        h = d[pos:pos + 60]
        name, size = h[:16].decode().strip(), int(h[48:58])
        body = d[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if name == "//":
            names = body
        elif name not in ("/", "/SYM64/"):
            if name.startswith("/"):
                o = int(name[1:])
                name = names[o:names.index(b"/\n", o)].decode()
            yield name.rstrip("/"), body


def scan(name, body, out, strong):
    elf = ELFFile(io.BytesIO(body))
    secs = list(elf.iter_sections())
    syms = elf.get_section_by_name(".symtab")
    rel = collections.defaultdict(list)

    def desc(i, addend_src, off):
        s = syms.get_symbol(i)
        if s["st_info"]["type"] == "STT_SECTION" or (s.name.startswith(".L") and isinstance(s["st_shndx"], int)):
            sec = secs[s["st_shndx"]]
            if sec.name.startswith(".rodata") or sec.name.startswith(".L"):
                data = sec.data()
                a = int.from_bytes(addend_src[off:off + 4], "little", signed=True) + s["st_value"]
                if ".str" in sec.name and 0 <= a < len(data):
                    return "str:%r" % data[a:data.index(b"\0", a)]
                return "ro:%s" % data[a:a + 4].hex() if 0 <= a < len(data) else "ro"
            return "sec:" + sec.name.split(".")[1]
        return s.name
    for sec in secs:
        if sec["sh_type"] == "SHT_REL":
            src = secs[sec["sh_info"]].data()
            for r in sec.iter_relocations():
                rel[sec["sh_info"]].append((r["r_offset"], r["r_info_type"], desc(r["r_info_sym"], src, r["r_offset"])))
    for s in syms.iter_symbols():
        if not isinstance(s["st_shndx"], int) or not s["st_size"]:
            continue
        if s["st_info"]["bind"] == "STB_WEAK":
            i, a, n = s["st_shndx"], s["st_value"], s["st_size"]
            if secs[i]["sh_type"] == "SHT_NOBITS":
                continue
            data = bytearray(secs[i].data()[a:a + n])
            rr = []
            for o, t, d in rel[i]:
                if a <= o < a + n:
                    rr.append((o - a, t, d))
                    data[o - a:o - a + 4] = b"\0\0\0\0"
            out[s.name][(bytes(data), tuple(sorted(rr)))].append(name)
        elif s["st_info"]["bind"] == "STB_GLOBAL":
            strong[s.name].append(name)


def main():
    out, strong = collections.defaultdict(lambda: collections.defaultdict(list)), collections.defaultdict(list)
    for a in sys.argv[1:]:
        for n, b in members(a):
            scan(n, b, out, strong)
    bad = {s: v for s, v in out.items() if len(v) > 1 or s in strong}
    dem = dict(zip(bad, subprocess.run(["c++filt"], input="\n".join(bad), capture_output=True, text=True).stdout.splitlines()))
    for s in sorted(bad, key=lambda x: dem[x]):
        print("== %s%s" % (dem[s], "   STRONG in " + ",".join(strong[s]) if s in strong else ""))
        for (d, r), files in bad[s].items():
            print("     %4d bytes: %s" % (len(d), ", ".join(files[:6]) + (" +%d" % (len(files) - 6) if len(files) > 6 else "")))
    print("%d weak names, %d with differing copies" % (len(out), len(bad)))


main()
