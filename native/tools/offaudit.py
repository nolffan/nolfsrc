#!/usr/bin/env python3
"""offaudit.py -- check class layouts against the offsets the source notes.

The reconstruction writes a field's retail offset beside it ("// +0x60",
"// 0x02c"). This compares each with where clang puts the field.

  offaudit.py <build dir> [path filter regex]
"""
import collections
import json
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shlex
import subprocess

NOTE = re.compile(r"\b(\w+)\s*(?:\[[^\]]*\]\s*)*;\s*//\s*\+?0x([0-9a-fA-F]{1,5})\b(?!\s*--)")


def layouts(e):
    a, out, skip = shlex.split(e["command"]), [], False
    for x in a:
        if skip:
            skip = False
        elif x == "-o":
            skip = True
        elif x not in ("-c", "-g"):
            out.append(x)
    out += ["-w", "-S", "-emit-llvm", "-o", "/dev/null", "-Xclang", "-fdump-record-layouts"]
    t = subprocess.run(out, cwd=e["directory"], capture_output=True, text=True, errors="replace").stdout
    res = {}
    for blk in t.split("*** Dumping AST Record Layout")[1:]:
        ls = [l for l in blk.splitlines() if "|" in l]
        name = ls[0].split("|", 1)[1].strip().split()[-1] if ls else ""
        f = {}
        for l in ls[1:]:
            o, w = l.split("|", 1)
            if len(w) - len(w.lstrip()) == 3 and o.strip().isdigit():
                f.setdefault(w.split()[-1], int(o))
        res[name] = f
    deps = subprocess.run([x for x in out if x not in ("-S", "-emit-llvm")][:-4] + ["-M"], cwd=e["directory"],
                          capture_output=True, text=True, errors="replace").stdout
    return e["file"], res, deps


def notes(path, cache={}):
    if path in cache:
        return cache[path]
    res = {}
    try:
        lines = open(path, encoding="latin-1").read().split("\n")
    except OSError:
        lines = []
    cur, depth = None, 0
    for i, l in enumerate(lines):
        c = re.sub(r"//.*", "", l)
        m = re.match(r"^\s*(?:class|struct)\s+(\w+)\b[^;]*$", c)
        if m and depth == 0:
            cur = m.group(1)
            res.setdefault(cur, [])
        if cur and depth == 1:
            m = NOTE.search(l)
            if m:
                res[cur].append((m.group(1), int(m.group(2), 16), i + 1))
        depth += c.count("{") - c.count("}")
        if depth <= 0:
            depth = 0
            if "}" in c:
                cur = None
    cache[path] = res
    return res


def main():
    flt = re.compile(sys.argv[2] if len(sys.argv) > 2 else r"/src/engine/|/native/emit/|/lithshared/rezmgr")
    cc = [e for e in json.load(open(os.path.join(sys.argv[1], "compile_commands.json")))
          if flt.search(e["file"]) and e["file"].endswith(".cpp")]
    bad, n = collections.OrderedDict(), 0
    with ThreadPoolExecutor(os.cpu_count() or 2) as ex:
        for f, lay, deps in ex.map(layouts, cc):
            files = [f] + sorted({os.path.realpath(d) for d in re.findall(r"\S+\.(?:h|cpp)\b", deps) if "/src/" in d})
            for path in dict.fromkeys(files):
                for cls, fs in notes(path).items():
                    if cls not in lay:
                        continue
                    for name, off, line in fs:
                        if name in lay[cls]:
                            n += 1
                            if lay[cls][name] != off:
                                bad[(os.path.relpath(path), cls, name, line, off, lay[cls][name])] = 1
    last = None
    for p, cls, name, line, off, got in bad:
        if (p, cls) != last:
            print("== %s %s" % (cls, p))
            last = (p, cls)
        print("     %s:%d noted 0x%x, laid out at 0x%x" % (name, line, off, got))
    print("%d offsets checked, %d differ" % (n, len(bad)))


main()
