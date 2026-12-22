#!/usr/bin/env python3
"""vtaudit.py -- find virtual calls whose slot differs between two
descriptions of one class.

The engine's reconstruction describes a class anew in each file that uses
it (CBaseRezFileRz48 in rezmgr.cpp, CBaseRezFileRf90 in rezfile.cpp), with
the virtual functions it calls declared so they land in Visual C++'s slots.
Visual C++ gives a virtual destructor one slot; the Itanium ABI (Linux,
Android) gives it two, and the two descriptions can disagree about what
comes before a function: then a call through one description lands on
another function in the other's vtable (rezmgr.cpp's Read on rezfile.cpp's
deleting destructor).

This compiles each source of the given build (compile_commands.json) with
clang's vtable dump, groups the classes that are views of one class (same
name once the reconstruction's address suffix is taken off), and lists
each function the views share whose slot is not the same in all of them.

  vtaudit.py <build dir> [path filter regex] > report.txt
"""

import collections
import json
import os
import re
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

# a reconstruction view's suffix: Q438, Rz48, Rf90, X720, QC5, Q42D ...
SUFFIX = re.compile(r"(?:Q[0-9A-F]{1,4}[A-Za-z]?|Rz\d+|Rf\d+|X\d+|LT\d*|Q\d+[A-Z]*)$")


def base_name(cls):
    cls = cls.split("<")[0]
    m = SUFFIX.search(cls)
    return cls[: m.start()] if m and m.start() > 1 else cls


def dump(entry):
    args = shlex.split(entry["command"]) if "command" in entry else list(entry["arguments"])
    out = []
    skip = False
    for a in args:
        if skip:
            skip = False
            continue
        if a == "-o":
            skip = True
            continue
        if a == "-c":
            continue
        out.append(a)
    out += ["-S", "-o", "/dev/null", "-Xclang", "-fdump-vtable-layouts", "-w"]
    r = subprocess.run(out, cwd=entry["directory"], capture_output=True, text=True, errors="replace")
    return entry["file"], r.stdout


ENTRY = re.compile(r"^\s+(\d+) \| (.*)$")


def parse(text):
    """{class: [(index from the address point, function text)]}, primary vtables."""
    res = {}
    cur = None
    point = None
    for line in text.splitlines():
        m = re.match(r"^Vtable for '(.+)' \(\d+ entries\)\.$", line)
        if m:
            cur, point, rows = m.group(1), None, []
            res[cur] = rows
            continue
        if cur is None:
            continue
        if not line.strip():
            cur = None
            continue
        m = ENTRY.match(line)
        if not m:
            continue
        i, what = int(m.group(1)), m.group(2)
        if what.startswith("offset_to_top"):
            if point is not None:
                cur = None              # a secondary vtable: primary only
            continue
        if what.endswith(" RTTI"):
            point = i + 1
            continue
        if point is None:
            continue
        res[cur].append((i - point, what))
    return res


def func_key(what):
    """The function's name and parameters, without its class or return type."""
    what = re.sub(r"\s*\[(pure|complete|deleting|scalar deleting)\]", lambda m: " [" + m.group(1) + "]", what)
    tag = ""
    m = re.search(r" \[(complete|deleting)\]$", what)
    if m:
        tag = " " + m.group(0).strip()
    what = re.sub(r" \[[a-z ]+\]", "", what)
    m = re.search(r"([~\w]+)\((.*)\)( const)?$", what)
    if not m:
        return None
    name, params = m.group(1), m.group(2)
    if name.startswith("~"):
        return "~" + tag
    # by name and parameter count: each view spells its types its own way
    # (DWORDRz48, DWORD_Rf90)
    depth, n = 0, (1 if params.strip() and params.strip() != "void" else 0)
    for ch in params:
        depth += ch in "<(" 
        depth -= ch in ">)"
        n += ch == "," and depth == 0
    return "%s/%d" % (name, n)


def main():
    build = sys.argv[1]
    flt = re.compile(sys.argv[2] if len(sys.argv) > 2 else r"/src/(engine|lithshared|LT2)/|/native/emit/")
    cc = [e for e in json.load(open(os.path.join(build, "compile_commands.json"))) if flt.search(e["file"])
          and e["file"].endswith(".cpp")]
    views = collections.defaultdict(dict)          # base -> {class: rows}
    where = {}
    with ThreadPoolExecutor(os.cpu_count() or 2) as ex:
        for f, text in ex.map(dump, cc):
            for cls, rows in parse(text).items():
                b = base_name(cls)
                # one entry per distinct layout: a class of one name can be
                # described differently in different files
                sig = tuple(func_key(w) or w for _, w in rows)
                known = [k for k in views[b] if k.split("@")[0] == cls]
                if any(views[b][k][1] == sig for k in known):
                    continue
                k = cls if not known else "%s@%s" % (cls, os.path.basename(f))
                views[b][k] = (rows, sig)
                where[k] = os.path.relpath(f)
    n = 0
    for b in sorted(views):
        vs = {k: v[0] for k, v in views[b].items()}
        if len(vs) < 2:
            continue
        slots = collections.defaultdict(dict)       # function -> {class: index}
        for cls, rows in vs.items():
            for i, what in rows:
                k = func_key(what)
                if k and not re.match(r"_[a-z]{1,2}[0-9a-f]+/", k):
                    slots[k].setdefault(cls, i)
        bad = {k: v for k, v in slots.items() if len(v) > 1 and len(set(v.values())) > 1}
        # a view with no destructor that reaches past the slot where another
        # view has its (Itanium's two-slot) destructor: its calls past that
        # point are a slot short, whatever its placeholders are called
        # (a view's nolf_dtor2_ is the second slot of the destructor it
        # declares as a placeholder: that view is already right)
        dtor = {cls: min([i for i, w in rows if "[complete]" in w] +
                         [i - 1 for i, w in rows if "nolf_dtor2_" in w] or [None], key=lambda x: (x is None, x))
                for cls, rows in vs.items()}
        with_d = {c: d for c, d in dtor.items() if d is not None}
        if with_d:
            d0 = min(with_d.values())
            for cls, rows in vs.items():
                if dtor[cls] is None and rows and max(i for i, _ in rows) > d0:
                    bad["(no destructor, reaches past slot %d) %s" % (d0, cls)] = {cls: max(i for i, _ in rows)}
        if not bad:
            continue
        n += 1
        print("== %s" % b)
        for cls, rows in sorted(vs.items()):
            print("   %-40s %s" % (cls, where[cls]))
            for i, what in rows:
                print("      %3d  %s" % (i, what))
        for k, v in sorted(bad.items()):
            print("   MISMATCH %s: %s" % (k, ", ".join("%s=%d" % (c, i) for c, i in sorted(v.items()))))
        print()
    print("%d classes with mismatched slots" % n, file=sys.stderr)


if __name__ == "__main__":
    main()
