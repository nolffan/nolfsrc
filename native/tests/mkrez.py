#!/usr/bin/env python3
"""mkrez.py -- write a small .rez (RezMgr v1) from a directory, for tests.

  mkrez.py <dir> <out.rez>
"""
import os
import struct
import sys


def main():
    src, out = sys.argv[1:3]
    f = open(out, "wb")
    f.write(b"\0" * 168)

    def tree(d):
        ents = b""
        for n in sorted(os.listdir(d)):
            p = os.path.join(d, n)
            if os.path.isdir(p):
                pos, size = tree(p)
                ents += struct.pack("<4I", 1, pos, size, 0) + n.upper().encode() + b"\0"
            else:
                data = open(p, "rb").read()
                pos = f.tell()
                f.write(data)
                base, ext = os.path.splitext(n)
                tag = ext[1:].upper().encode()[::-1].ljust(4, b"\0")
                ents += struct.pack("<5I", 0, pos, len(data), 0, 0) + tag + struct.pack("<I", 0)
                ents += base.upper().encode() + b"\0" + b"\0"
        pos = f.tell()
        f.write(ents)
        return pos, len(ents)
    pos, size = tree(src)
    end = f.tell()
    f.seek(0)
    f.write(b"\r\n" + b"RezMgr Version 1 Copyright (C) 1995 MONOLITH INC.".ljust(60) + b"\r\n" + b" " * 60 + b"\r\n\x1a")
    f.write(struct.pack("<10I", 1, pos, size, 0, end, 0, 0, 64, 64, 0) + b"\1")
    f.close()


main()
