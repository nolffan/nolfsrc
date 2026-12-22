#!/usr/bin/env python3
"""The strings the modern build adds to CRes.dll (src/modern/cres/p*.rc), as
a table for the platform layer's LoadString: the player's cres.dll is the
original one and does not have them.

  mkstrings.py <src/modern/cres> <out.inc>
"""
import glob
import os
import re
import sys

src, out = sys.argv[1:]
ids = {}
for h in sorted(glob.glob(os.path.join(src, "*.h"))):
    for m in re.finditer(r"^#define\s+(IDS_\w+)\s+(\d+)", open(h, encoding="latin-1").read(), re.M):
        ids[m.group(1)] = int(m.group(2))
table = {}
for rc in sorted(glob.glob(os.path.join(src, "*.rc"))):
    text = open(rc, encoding="latin-1").read()
    text = re.sub(r"^\s*//.*$", "", text, flags=re.M)
    for m in re.finditer(r'\b(IDS_\w+)\s*,?\s*"((?:[^"]|"")*)"', text):
        if m.group(1) not in ids:
            sys.exit(f"mkstrings: {rc}: {m.group(1)} has no number")
        table[ids[m.group(1)]] = m.group(2).replace('""', '\\"')
with open(out, "w", encoding="latin-1") as f:
    f.write("// by native/tools/mkstrings.py from src/modern/cres\n")
    for n in sorted(table):
        f.write(f'{{ {n}, "{table[n]}" }},\n')
