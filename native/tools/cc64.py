#!/usr/bin/env python3
"""The compiler launcher of the 64-bit builds: cc64.py <arch> <compiler> <arguments>.

The game's files, which ask for 32-bit x86, go through ir32.py to machine
code for <arch> with 32-bit pointers. The rest (native/plat, native/host) are
passed on as they are.
"""
import os
import re
import shutil
import subprocess
import sys

import ir32


def tool(compiler, name):
    """opt or llc of the compiler's own version"""
    v = re.search(r"version (\d+)", subprocess.run([compiler, "--version"], capture_output=True, text=True).stdout)
    return shutil.which(f"{name}-{v.group(1)}") or shutil.which(name) or sys.exit(f"cc64: no {name}: install llvm")


def main():
    arch, args = sys.argv[1], sys.argv[2:]
    if "-m32" not in args or "-c" not in args:
        os.execvp(args[0], args)
    out = args[args.index("-o") + 1]
    skip = {"-c", "-fPIC", "-g", "-gdwarf-4"}
    # (a cross compiler's target is this side's; the game's files name their own)
    ms = [a for a in args if a.startswith("--target=i686")]
    cmd = [a for a in args if a not in skip and not (a.startswith("--target=") and a not in ms)]
    if not ms:
        cmd.insert(1, "--target=i686-linux-gnu")
    cmd[cmd.index("-o") + 1] = "-"
    if "-O2" not in cmd:
        cmd.append("-O2")
    cmd += ["-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes", "-fno-math-errno", "-ffp-contract=off", "-gline-tables-only"]
    # the dependency file still has to name the object
    if "-MD" in cmd and "-MT" not in cmd:
        cmd += ["-MT", out]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, text=True)
    if r.returncode:
        sys.exit(r.returncode)
    opt, llc = tool(args[0], "opt"), tool(args[0], "llc")
    text = ir32.rewrite(r.stdout, arch, os.path.basename(out), opt)
    ll = out + ".ll"
    with open(ll, "w") as f:
        f.write(text)
    bc = subprocess.run([opt, "-O2", ll, "-o", "-"], stdout=subprocess.PIPE)
    if bc.returncode:
        sys.exit(f"cc64: {ll}: opt failed")
    # aarch64: LLVM's own scheduling, no assumption about the processor
    r = subprocess.run([llc, "-O2", "-relocation-model=pic", "-filetype=obj", "-function-sections", "-data-sections",
                        "-o", out], input=bc.stdout)
    if r.returncode:
        sys.exit(f"cc64: {ll}: llc failed")
    if not os.environ.get("NOLF_KEEP_LL"):
        os.unlink(ll)


main()
