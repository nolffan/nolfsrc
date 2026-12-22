#!/usr/bin/env python3
"""Link aliases that join names called in different ways (needs llvm-undname).

  convaudit.py <aliases.rsp>...

A plain function whose definition is a member function (thiscall), or the
other way round, gets its object from whatever Visual C++ happened to leave
in %ecx: clang leaves something else, so such a caller has to pass the object
itself. And where the callee takes its arguments off the stack (thiscall,
stdcall), both names have to have as many bytes of them.
"""
import re
import subprocess
import sys


def split(args):
    out, depth, cur = [], 0, ""
    for ch in args:
        depth += (ch in "(<") - (ch in ")>")
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    return [a.strip() for a in out + [cur] if a.strip() and a.strip() != "void"]


def shape(d):
    """(convention, argument bytes or None, returns a struct) of a demangled name"""
    m = re.search(r"\b__(cdecl|thiscall|stdcall|fastcall)\b", d)
    if not m or not d.rstrip(" const").endswith(")"):
        return None
    d = d.rstrip()
    if d.endswith("const"):
        d = d[:-5].rstrip()
    depth = 0
    for i in range(len(d) - 1, -1, -1):
        depth += (d[i] == ")") - (d[i] == "(")
        if depth == 0:
            break
    n = 0
    for a in split(d[i + 1:-1]):
        if a.startswith(("class ", "struct ", "union ")) and not a.endswith(("*", "&")):
            n = None
            break
        n += 8 if re.match(r"(double|(unsigned )?__int64)$", a) else 4
    ret = d[:m.start()].strip()
    return m.group(1), n, bool(re.search(r"\b(class|struct) .*[^*&]$", ret))


pairs = []
for f in sys.argv[1:]:
    for l in open(f):
        m = re.match(r"/ALTERNATENAME:(\S+?)=(\S+)", l.strip())
        if m and m.group(1).startswith("?") and m.group(2).startswith("?"):
            pairs.append(m.groups())
r = subprocess.run(["llvm-undname"], input="\n".join(x for p in pairs for x in p) + "\n",
                   capture_output=True, text=True).stdout.split("\n")
names = [l for l in r if l]
dem = dict(zip(names[::2], names[1::2]))
bad = 0
for a, b in pairs:
    sa, sb = shape(dem.get(a, "")), shape(dem.get(b, ""))
    if not sa or not sb:
        continue
    why = []
    if sa[0] != sb[0]:
        why.append(f"{sa[0]} called, {sb[0]} defined")
    if None not in (sa[1], sb[1]) and sa[1] != sb[1] and "cdecl" not in (sa[0], sb[0]):
        why.append(f"{sa[1]} bytes of arguments passed, {sb[1]} taken")
    if sa[2] != sb[2]:
        why.append("a returned struct on one side")
    if why:
        bad += 1
        print("; ".join(why) + f"\n    {dem[a]}\n    {dem[b]}")
print(f"{len(pairs)} aliases, {bad} to look at")
