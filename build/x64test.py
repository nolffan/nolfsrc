#!/usr/bin/env python3
"""Test the 64-bit server: clients join it and play levels.

    build/x64test.py [level...|all]   (inside its container; `make test-x64`)

Each level is hosted by out/nolf-x64/'s server.dll and object.lto under Wine,
for TEST_FRAMES frames (600) of game time. One client joins a single player
level, or three a multiplayer one, and plays (src/x64/test/). `all` is every
level of the game, 8 at a time. The output is in out/play/x64-<level>/.
"""
import concurrent.futures
import os
import re
import shutil
import struct
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = REPO + "/out/retail/nolf-eu-goty"
TEST = REPO + "/out/nolf-x64/test"
REZ = ("NOLF.REZ", "NOLF2.REZ", "NOLFGOTY.REZ")
DEFAULT = ["T01S01", "M03S01", "MULTI/DEATHMATCH/005UNITY_DM"]


def find(directory, name):
    return next((directory + "/" + f for f in os.listdir(directory) if f.lower() == name.lower()), None)


def rez_files(path):
    """The names of the files in a .rez archive."""
    with open(path, "rb") as f:
        f.seek(127)
        _, pos, size = struct.unpack("<III", f.read(12))

        def walk(pos, size, prefix):
            f.seek(pos)
            b, i = f.read(size), 0
            while i < size:
                is_directory, pos, length = struct.unpack_from("<III", b, i)
                i += 16   # and a time
                if is_directory:
                    end = b.index(0, i)
                    yield from walk(pos, length, prefix + b[i:end].decode("latin1") + "/")
                    i = end + 1
                else:
                    _, kind, keys = struct.unpack_from("<III", b, i)
                    end = b.index(0, i + 12)
                    extension = struct.pack(">I", kind).strip(b"\0").decode("latin1")
                    yield prefix + b[i + 12:end].decode("latin1") + "." + extension
                    i = b.index(0, end + 1) + 1 + 4 * keys   # a description, and the keys
        yield from walk(pos, size, "")


def all_levels(archives):
    levels = {}   # in order, each once
    for a in archives:
        for f in rez_files(a):
            m = re.fullmatch(r"WORLDS/(.*)\.DAT", f.upper())
            if m:
                levels[m[1]] = True
    return list(levels)


def play(level, archives):
    """(level, whether it passed, its output)"""
    d = REPO + "/out/play/x64-" + level.replace("/", "-")
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d + "/Save")
    # The game's client makes this file before the server needs it. Without it
    # the server waits for ever, as the retail one does.
    with open(d + "/Save/Summary.sav", "wb") as f:
        f.write(b"[NOLF]\r\ntemp=555\r\n")
    if level.upper().startswith("MULTI"):
        game = ["assault" if "ASSAULT" in level.upper() else "deathmatch", "3"]
    else:
        game = ["single", "1"]
    cmd = ["wine", TEST + "/host.exe", "worlds/" + level, os.environ.get("TEST_FRAMES") or "600"] + game + archives + [TEST + "/data"]
    env = dict(os.environ, TEST_OBJECT="Z:" + (REPO + "/out/nolf-x64/object.lto").replace("/", "\\"))
    with open(d + "/output.txt", "wb") as out:
        try:
            code = subprocess.run(cmd, cwd=d, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=600).returncode
        except subprocess.TimeoutExpired:
            code = "none after 10 minutes"
    with open(d + "/output.txt", errors="replace") as f:
        return level, code == 0, f"exit code {code}\n{f.read()}"


def main():
    if not os.path.exists(TEST + "/host.exe"):
        sys.exit("error: no out/nolf-x64/test/host.exe: run `make x64` first")
    if not os.path.isdir(GAME):
        sys.exit(f"error: no retail game in {GAME}: run `make retail` first")
    archives = [find(GAME, r) for r in REZ]
    if None in archives:
        sys.exit(f"error: not all of {', '.join(REZ)} are in {GAME}")
    levels = sys.argv[1:] or DEFAULT
    if levels == ["all"]:
        levels = all_levels(archives)
    subprocess.run(["wine", "wineboot", "-u"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(min(8, os.cpu_count())) as ex:
        for level, good, text in ex.map(lambda l: play(l, archives), levels):
            failed += not good
            lines = text.splitlines()
            if good:
                notes = [l for l in lines if re.match(r"Player\d+: \d+ messages", l)]
            else:
                notes = lines[:1] + ([l for l in lines if re.match(r"CRASH|FAILED|  #|Player", l)] or lines[1:][-5:])
            print(f"{'passed' if good else 'FAILED'}  {level}\n        " + "\n        ".join(notes[:20]), flush=True)
    print(f"== {len(levels) - failed} of {len(levels)} levels passed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
