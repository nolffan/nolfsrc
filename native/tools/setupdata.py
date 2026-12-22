#!/usr/bin/env python3
"""The project's game-data changes (src/modern/data), made from the player's
own archives into a folder of their own.

  setupdata.py <game directory> [<program directory>]

writes <program directory>/nolfdata (by default out/native/nolfdata), which
the native program adds after the game's own archives. The game directory is
only read. A change that does not fit the archives found there (another
edition, say) is left out and named; the game runs without it.

The game-directory recipes (defaults.cfg, defctrls.cfg) are not applied:
those files are the player's settings.
"""
import os
import re
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import moddata  # noqa: E402

STOCK = ["nolf.rez", "nolf2.rez", "nolfu003.rez", "nolfcres003.rez", "nolfgoty.rez"]


def stack(gamedir):
    """The archives in load order, whatever the case of their names."""
    have = {f.lower(): f for f in os.listdir(gamedir)}
    names = STOCK
    if "nolfcmds.txt" in have:
        cmds = open(os.path.join(gamedir, have["nolfcmds.txt"]), errors="replace").read()
        names = [n.lower() for n in re.findall(r"-rez\s+(\S+)", cmds)]
    paths = [os.path.join(gamedir, have[n]) for n in names if n in have and n.endswith(".rez")]
    return [p for p in paths if readable(p)]


def readable(path):
    """Mods' archives are sometimes made by other tools: those are left alone."""
    try:
        moddata.Rez(path)
        return True
    except Exception as e:
        print(f"   not read: {os.path.basename(path)} ({e})")
        return False


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    gamedir = sys.argv[1]
    out = os.path.join(sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "out", "native"), "nolfdata")
    if not os.path.isdir(gamedir):
        sys.exit(f"setupdata: no folder {gamedir}")
    moddata.rez_stack = stack
    data = moddata.Data(gamedir)
    if not data.rez:
        sys.exit(f"setupdata: no NOLF .rez archives in {gamedir}")
    shutil.rmtree(out, ignore_errors=True)
    done = skipped = 0
    for target, path, kind, recipe in moddata.recipes(os.path.join(ROOT, "src", "modern", "data")):
        if target == "gamedir":
            continue
        real = path
        try:
            if kind == "file":
                content = open(recipe, "rb").read()
            elif kind == "from":
                content, _ = data.read_from(*open(recipe).read().split())
            else:
                raw, real = data.read(path)
                if raw is None:
                    raise SystemExit(f"{path}: not in the game's archives")
                if kind == "bytes":
                    content = moddata.apply_bytes(raw, recipe, path)
                elif kind == "flop":
                    content = moddata.flop_dtx(raw, path)
                else:
                    content = moddata.apply_patch(raw.decode("latin-1"), open(recipe, encoding="latin-1").read(),
                                                  path).encode("latin-1")
            if content is None:
                raise SystemExit(f"{path}: not in the game's archives")
        except FileNotFoundError:
            print(f"   left out: {path}: needs a submodule that is not fetched (ext/)")
            skipped += 1
            continue
        except SystemExit as e:
            print(f"   left out: {e}")
            skipped += 1
            continue
        dest = os.path.join(out, *real.split("/"))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(content)
        done += 1
    print(f"setupdata: {done} file(s) in {out}" + (f", {skipped} left out" if skipped else ""))


if __name__ == "__main__":
    main()
