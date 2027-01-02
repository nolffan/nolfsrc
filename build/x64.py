#!/usr/bin/env python3
"""The 64-bit build: server.dll and object.lto, and the DLLs that they load.

    build/x64.py            (inside the 64-bit build's container; `make x64`)

It compiles the same sources as the legacy build, with Clang in place of
Visual C++ 6 and with NOLFSRC_64 defined, into out/nolf-x64/:

    server.dll, ltmsg.dll, object.lto, sres.dll     and their .pdb files
    test/      what build/x64test.py runs

docs/BUILDING.md, "The 64-bit build", says what is different and why. The
objects, and the copy of the source that is compiled, are in out/x64/. Only
what changed is compiled again.
"""
import concurrent.futures
import glob
import os
import re
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = REPO + "/out/x64"
SRC = WORK + "/src"
OUT = REPO + "/out/nolf-x64"
SDK = os.environ.get("NOLFSRC_WINSDK") or REPO + "/out/winsdk"

GENERATED = ("AnimationLex.cpp", "AnimationParse.cpp", "AnimationLexSymbols.h")   # by build.mk's flex and bison
TEXT = (".h", ".cpp", ".c", ".inl", ".rc", ".rh")
INCLUDE = re.compile(rb'^(\s*#\s*include\s*)([<"])([^>"\r\n]+)([>"])', re.M)

FLAGS = """--target=x86_64-pc-windows-msvc /nologo /c /MT /Od /Z7 /EHsc /GS- -w
    -fno-strict-aliasing -Xclang -fno-operator-names -Wno-error=address-of-temporary
    -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH -D_CRT_SECURE_NO_WARNINGS -D_CRT_NONSTDC_NO_DEPRECATE
    -D_WINSOCK_DEPRECATED_NO_WARNINGS -DWIN32 -DNDEBUG -D_WINDOWS -DNO_PRAGMA_LIBS -DNOLFSRC_64""".split()
LIBS = """libcmt.lib libucrt.lib libvcruntime.lib libcpmt.lib oldnames.lib kernel32.lib user32.lib gdi32.lib
    advapi32.lib shell32.lib ole32.lib winmm.lib ws2_32.lib""".split()

LT2 = "-I" + SRC + "/lt2/lithshared/"
SHARED = SRC + "/lithshared/"
LAST = ["-I" + SRC + "/nolfsrc", "-I" + SRC + "/x64/include"]


def sync_source():
    """Copy src/ with file names, and the names that it includes, in lower
    case with forward slashes: it is written for Windows, where neither
    matters. A file that has not changed keeps its time."""
    seen = set()
    for d, _, files in os.walk(REPO + "/src"):
        rel = os.path.relpath(d, REPO + "/src").lower()
        for name in files:
            if not name.lower().endswith(TEXT):
                continue
            with open(os.path.join(d, name), "rb") as f:
                b = f.read()
            b = INCLUDE.sub(lambda m: m[1] + m[2] + m[3].replace(b"\\", b"/").lower() + m[4], b)
            to = os.path.normpath(os.path.join(SRC, rel, name.lower()))
            seen.add(to)
            try:
                with open(to, "rb") as f:
                    if f.read() == b:
                        continue
            except FileNotFoundError:
                os.makedirs(os.path.dirname(to), exist_ok=True)
            with open(to, "wb") as f:
                f.write(b)
    for d, _, files in os.walk(SRC):
        for name in files:
            if os.path.join(d, name) not in seen:
                os.remove(os.path.join(d, name))


def run(cmd, **kw):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", **kw)
    if r.returncode:
        sys.exit(f"{r.stdout}\nerror: {os.path.basename(cmd[0])} failed: {' '.join(cmd)[:400]}")
    return r.stdout


def sdk_includes():
    return [x for d in ("crt/include", "sdk/include/ucrt", "sdk/include/um", "sdk/include/shared")
            for x in ("-imsvc", f"{SDK}/{d}")]


def up_to_date(obj, command):
    """Whether an object is newer than all that it was made from, by this command."""
    try:
        with open(obj + ".cmd") as f:
            if f.read() != command:
                return False
        with open(obj + ".d") as f:
            deps = re.findall(r"(?:\\ |\S)+", f.read().replace("\\\n", " ").split(":", 1)[1])
        t = os.path.getmtime(obj)
        return all(os.path.getmtime(d.replace("\\ ", " ")) <= t for d in deps)
    except OSError:
        return False


def compile_one(job):
    source, obj, flags = job
    cmd = ["clang-cl"] + sdk_includes() + FLAGS + flags + [f"/Fo{obj}", "/clang:-MD", f"/clang:-MF{obj}.d", "--", source]
    command = " ".join(cmd)
    if up_to_date(obj, command):
        return None
    for old in (obj, obj + ".cmd"):
        if os.path.exists(old):
            os.remove(old)
    r = subprocess.run(cmd, cwd=os.path.dirname(source), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       text=True, errors="replace")
    if r.returncode == 0:
        with open(obj + ".cmd", "w") as f:
            f.write(command)
    return r.returncode, source, r.stdout


def compile_all(groups):
    """groups: {directory of objects: [(source, flags)]}. Returns {directory: [object]}."""
    jobs, objects = [], {}
    for group, files in groups.items():
        d = f"{WORK}/{group}"
        os.makedirs(d, exist_ok=True)
        objects[group] = []
        for source, flags in files:
            # the directory too: rezmgr.cpp and the like are in more than one
            name = os.path.relpath(source, SRC).replace("/", "_")
            obj = f"{d}/{os.path.splitext(name)[0]}.obj"
            jobs.append((source, obj, flags))
            objects[group].append(obj)
        for old in glob.glob(d + "/*.obj"):
            if old not in objects[group]:
                os.remove(old)
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("NOLFSRC_JOBS") or os.cpu_count())) as ex:
        done = [r for r in ex.map(compile_one, jobs) if r]
    failed = [r for r in done if r[0]]
    for _, source, text in failed:
        print(f"== {os.path.relpath(source, SRC)}\n{text}")
    if failed:
        sys.exit(f"error: {len(failed)} of {len(jobs)} files do not compile")
    print(f"== compiled {len(done)} of {len(jobs)} files")
    return objects


def link(out, inputs, options=(), dll=True, may_repeat=None):
    """may_repeat: the symbols that may be defined more than once (the first
    definition counts), as a pattern. Any other is an error."""
    cmd = ["lld-link", "/nologo", "/debug", "/machine:x64", "/errorlimit:0", f"/out:{out}", f"/implib:{WORK}/{os.path.basename(out)}.lib",
           f"/libpath:{SDK}/crt/lib/x86_64", f"/libpath:{SDK}/sdk/lib/ucrt/x86_64", f"/libpath:{SDK}/sdk/lib/um/x86_64"]
    cmd += ["/dll"] * dll + ["/force:multiple"] * bool(may_repeat) + list(options) + inputs + LIBS
    text = run(cmd)
    twice = [s for s in re.findall(r"duplicate symbol: (.*)", text) if not (may_repeat and re.fullmatch(may_repeat, s))]
    if twice:
        os.remove(out)
        sys.exit(f"error: {os.path.basename(out)}: defined more than once:\n  " + "\n  ".join(twice))


def resources(script):
    res = f"{WORK}/{os.path.basename(script)}.res"
    inc = [f"-I{SRC}/x64/include"] + [x.replace("-imsvc", "-isystem") for x in sdk_includes()]
    run(["clang", "--target=x86_64-pc-windows-msvc", "-E", "-P", "-xc", "-DRC_INVOKED", "-DNDEBUG"] + inc + [script, "-o", res + ".rc"])
    run(["llvm-rc", "/no-preprocess", "/l", "0x409", "/FO", res, res + ".rc"])
    return res


def makefile_list(name):
    """A list of sources in build/build.mk, so that there is one list for both builds."""
    with open(REPO + "/build/build.mk") as f:
        m = re.search(rf"^{name} := ((?:.*\\\n)*.*)", f.read(), re.M)
    return m[1].replace("\\\n", " ").split()


def server_sources():
    d = SRC + "/engine/server/"
    flags = ["/std:c++17", "-Dexport=export_", "-DLT_SERVER_TIMERS", "-DLT_SERVER_BUILD", "-I" + d, f"-I{SRC}/lt2/sdk/inc"] + LAST
    return [(d + f, flags) for f in makefile_list("SERVER_SRC") + makefile_list("SERVER_OS_SRC") + ["layout64.cpp"]]


def server_library_sources():
    """RezMgr.lib, StdLith.lib and Lith.lib, as far as the server needs them"""
    libs = sorted(glob.glob(SHARED + "rezmgr/*.cpp") + glob.glob(SHARED + "stdlith/*.cpp"))
    libs += [f"{SHARED}lith/{f}.cpp" for f in ("basehash", "baselist", "virtlist")]
    return [(f, ["/std:c++17", "-D_NOMFC", "-D_LITHTECH2", "-I" + os.path.dirname(f), LT2 + "incs", LT2 + "lith", LT2 + "stdlith",
                 f"-I{SHARED}zlib", f"-I{SHARED}stdlith/sys/win", f"-I{SRC}/lt2/sdk/inc"] + LAST) for f in libs]


def object_sources():
    d = SRC + "/game/objectdll/"
    listed = run(["python3", "ext/tools/dsp2files.py", "src/game/ObjectDLL/Object.dsp", "Release", "cpp"], cwd=REPO).split()
    names = {os.path.normpath(d + f.replace("\\", "/").lower()) for f in listed} | {d + f.lower() for f in GENERATED if f.endswith(".cpp")}
    flags = ["/std:c++14", "/GR", "-D_NOLFBUILD", "-D_REZFILE", "-D_FINAL", "-I" + d, f"-I{SRC}/lt2/sdk/inc", LT2 + "incs", f"-I{SRC}/game/shared"]
    files = [(f, flags + LAST) for f in sorted(names)]

    def lib(name, sources, *inc):
        for f in sources or sorted(os.path.basename(p) for p in glob.glob(f"{SHARED}{name}/*.cpp")):
            files.append((f"{SHARED}{name}/{f}", ["/std:c++14", "/GR", *inc, f"-I{SHARED}{name}"] + LAST))
    lib("stdlith", None, LT2 + "stdlith", LT2 + "lith", f"-I{SHARED}stdlith/sys/win", f"-I{SHARED}zlib")
    lib("cryptmgr", ["cryptmgr.cpp", "blowfish.cpp"], LT2 + "cryptmgr", LT2 + "incs")
    lib("mfcstub", ["mfcs_string.cpp", "mfcs_rect.cpp", "mfcs_point.cpp"], LT2 + "mfcstub", LT2 + "incs", LT2 + "lith")
    lib("ztools", None, "-D_NOMFC", LT2 + "incs")
    lib("butemgr", ["butemgr.cpp"], "-D_NOMFC", *(LT2 + i for i in ("butemgr", "mfcstub", "incs", "lith", "cryptmgr")))
    lib("gamespy", ["gamespymgr.cpp"], LT2 + "incs", LT2 + "mfcstub")
    lib("regmgr", ["regmgr.cpp"], LT2 + "incs")
    return files


def main():
    if not os.path.isdir(SDK + "/crt/include"):
        sys.exit(f"error: no Windows SDK in {SDK}: run `make x64-sdk` first (docs/BUILDING.md, \"The 64-bit build\")")
    missing = [f for f in GENERATED if not os.path.exists(f"{REPO}/src/game/ObjectDLL/{f}")]
    if missing:
        sys.exit(f"error: src/game/ObjectDLL/ has no {', '.join(missing)}: `make x64` makes them")
    sync_source()
    os.makedirs(OUT + "/test/data", exist_ok=True)
    one = ["/std:c++17"]
    test = [f"-I{SRC}/lt2/sdk/inc", f"-I{SRC}/game/shared"] + LAST
    objects = compile_all({
        "server": server_sources(),
        "serverlib": server_library_sources(),
        "object": object_sources(),
        "floatmath": [(SRC + "/x64/floatmath.cpp", one)],
        "ltmsg": [(SRC + "/engine/ltmsg/ltmsg.cpp", one)],
        "sres": [(SRC + "/engine/sres/sres.cpp", one)],
        "test": [(SRC + "/x64/test/host.cpp", one + test)],
        "testobject": [(SRC + "/x64/test/testobject.cpp", one)],
    })
    math = r"a?(sin|cos|tan)f|atan2f|expf|log(10)?f|powf"   # floatmath.cpp's, over the C library's
    tied = WORK + "/link"
    os.makedirs(tied, exist_ok=True)
    print(run([sys.executable, REPO + "/build/x64link.py", tied, WORK + "/server", WORK + "/serverlib"]), end="")
    run(["clang", "--target=x86_64-pc-windows-msvc", "-c", tied + "/vtables.s", "-o", tied + "/vtables.obj"])
    # A library, as in VC6's link, which takes only what is asked for: stdlith
    # has a CAbstractIO that is not the server's class of that name.
    library = WORK + "/serverlib.lib"
    run(["llvm-lib", "/nologo", "/out:" + library] + objects["serverlib"])
    # The vtables go first, over the ones the compiler made of each class's
    # partial descriptions.
    link(OUT + "/server.dll", [tied + "/vtables.obj"] + objects["floatmath"] + objects["server"] + [library, resources(SRC + "/engine/server/server.rc")],
         ["@" + tied + "/alias.rsp", "/export:CreateServer", "/export:DeleteServer"],
         may_repeat=rf"{math}|const .*::`vftable'")
    link(OUT + "/object.lto", objects["floatmath"] + objects["object"], may_repeat=math)
    link(OUT + "/ltmsg.dll", objects["ltmsg"] + [resources(SRC + "/engine/ltmsg/ltmsg.rc")])
    link(OUT + "/sres.dll", objects["sres"])
    link(OUT + "/test/host.exe", objects["test"] + [WORK + "/server.dll.lib", "dbghelp.lib"], ["/subsystem:console"], dll=False)
    link(OUT + "/test/data/object.lto", objects["testobject"])
    for f in ("server.dll", "ltmsg.dll"):
        shutil.copy(f"{OUT}/{f}", OUT + "/test/")
    shutil.copy(OUT + "/sres.dll", OUT + "/test/data/")
    print("== out/nolf-x64/: " + " ".join(sorted(f for f in os.listdir(OUT) if f.endswith((".dll", ".lto")))))


if __name__ == "__main__":
    main()
