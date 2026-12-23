# native/ -- the game without Win32

The native build: the same sources as the Windows build, compiled with clang
for Linux now and for Android next (`docs/ANDROID.md` has the plan; this is
its milestone 1). The Windows build is untouched by it.

## Building

Needs clang, CMake, Ninja, Python 3, flex and bison, and the `tools/`
submodule (for the `.dsp` source lists). For the 32-bit build, which keeps
every struct at its retail size, also the i386 C/C++ libraries:

    sudo dpkg --add-architecture i386 && sudo apt update
    sudo apt install clang cmake ninja-build python3 flex bison gcc-multilib g++-multilib libsdl2-dev:i386
    git submodule update --init tools
    CC=clang CXX=clang++ cmake -S native -B out/native -G Ninja
    ninja -C out/native

## How the source compiles unchanged

It was written for Visual C++ 6.0 on Windows. What clang needs instead:

| VC6 / Windows | Here |
|---|---|
| `#include "StdAfx.h"` for `stdafx.h`, `"..\Shared\NetDefs.h"` | `tools/mkoverlay.py` writes a case-insensitive clang VFS overlay of `src/` with every backslashed include mapped to its file (`-ivfsoverlay`), so no include is edited (their spelling reaches `__FILE__`) |
| `windows.h`, `io.h`, `winsock.h`, `mmsystem.h`, `dinput.h` (key codes), `fstream.h`, ... | stand-ins in `include/`: Windows' types at Windows' sizes, its constants, and declarations of what the platform layer implements |
| `stricmp`, `_MAX_PATH`, `_splitpath`, `_findfirst` from `stdlib.h`/`string.h`/`io.h` | `include/nolfcrt.h`, included first in every compile |
| `##` pastes that form no token; `&LTVector(...)` arguments; missing `typename` | clang's own switches: `-Wno-invalid-token-paste`, `-Wno-address-of-temporary`, `-fms-compatibility`, `-fdelayed-template-parsing` |
| `or` and `export` as names | `-fno-operator-names`, `-Dexport=nolf_export` |
| a `for` variable used after its loop | `tools/forscope.py` moved those declarations in front of their loops, on the same line (what VC6 compiled already) |
| default arguments on function pointers, a `CString` through `...`, a temporary bound to a non-const reference | `NOLF_DEFARG`, `NOLF_CSTR`, `NOLF_LVALUE` in the source: each is the original code to VC (`ltbasedefs.h`) and the standard form here (`nolfcrt.h`) |
| implicit `int`, `CBase::CBase();` as a statement, x86 `__asm` | a few `#ifdef NOLF_NATIVE` blocks, or an explicit `int` |
| Winsock's `in_addr` (`sin_addr.S_un.S_un_b.s_b1`) | `include/nolfsock.h` declares Winsock's own structs (the same bytes as the system's) and never includes `<netinet/in.h>` |
| DirectInput, COM's `IUnknown` | `include/dinput.h`, `include/nolfcom.h`: DirectInput 5's interfaces, to be implemented over SDL |
| the engine's 16-bit wide strings (`wcslen` on `uint16`) | `include/nolfwchar16.h` renames them to 16-bit versions |
| the C++ ABI: class layouts, vtable slots, `thiscall`, names | Microsoft's own, in ELF objects: clang's `i686-pc-windows-msvc-elf` target. The reconstruction describes the engine's classes at Visual C++'s vtable slots, separately in each file, and the renderer calls by slot number; the Itanium ABI's two-slot destructors would shift every one of them |
| `__stdcall` functions and COM methods | `cdecl` on both sides (`-D__stdcall=__cdecl`, `nolfcom.h`), so they cross to the platform layer, which is of the system's ABI |
| VC6's iostreams | `include/nolfios.h`: a small implementation of its own (the system's C++ library is of the other ABI) |
| `fopen`, `stat`, ... on `nolf.rez` where the file is `NOLF.REZ` | `include/nolfcrt.h` sends them through the platform layer's path lookup |
| Visual C++'s runtime helpers (`_chkstk`, `_alldiv`, `_setjmp3`), `operator new` | `msrt/` |

Every edit to `src/` keeps the Windows build's code as it was. Edits keep
their lines where `__LINE__` could reach a release binary.

## State

| Part | State |
|---|---|
| lithshared libraries (StdLith, Lith, RezMgr, RegMgr, CryptMgr, MFCStub, ButeMgr, LithFontMgr, ltguimgr, GameSpy, zlib) | compile |
| CShell (194 sources + `src/modern/cshell`) and Object (175 + the flex/bison parser + `src/modern/object`) | compile |
| the engine: `lithtech.exe`'s 125 sources, `src/engine/server`'s it compiles in, the modern gamepad device | compile |
| linking: the reconstruction's link-time aliases (`link/aliases.rsp`) and vtables (`link/vtables.txt`) | **done**: the objects have Visual C++'s names, so the lists apply as they are; `tools/mklink.py` respells the names for the ELF linker (`?` as `$`, `@` as `.`) and writes each link's script and tables (`out/native/link/*/`, with a `report.txt`) |
| the platform layer (`plat/`: what `include/` declares, on SDL2 and POSIX) | **done for a first run** (`libnolfplat.so`): the C runtime's Microsoft names, files with case-insensitive lookup, the registry as `nolf.reg`, threads and events, modules (the game modules and the renderer as shared libraries, PE resources from the Windows files), the window, message loop, keyboard, mouse and GDI, DirectInput's keyboard and mouse, COM (no DirectMusic: no music), Miles (silent: no sound yet) |
| the renderer | `libnolf_render.so`: the modern renderer core on `gles.ren`'s OpenGL ES 3 backend, on the SDL window (`src/modern/render/gles/sdl_platform.cpp`), the same backend as the Android build; every `.ren` the engine names loads it |
| the program | **links and starts**: `nolf` (`main.cpp`, the engine, the generated link) and the game modules `libnolf_cshell.so`, `libnolf_object.so`. Run from the Windows build's game directory: `TESTING.md` |
| playing | next: testing with game data |

Two checks to run after changing headers or views:

    python3 native/tools/offaudit.py out/native     # fields against the retail offsets the source notes
    python3 native/tools/odraudit.py out/native/libnolf_{engine,rezmgr,stdlith_engine,lith,zlib}.a
                                                    # one name, different bodies (needs pyelftools)

It needs `python3`, `clang`, `flex`, `bison`, the 32-bit C++ libraries
(`g++-multilib`) and the 32-bit SDL2 (`libsdl2-dev:i386`), and the `tools/`
submodule (`git submodule update --init tools`).

## The 64-bit builds

`-DNOLF_ARCH=x86_64` and `-DNOLF_ARCH=aarch64` make a 64-bit program around
the same game code, which keeps 32-bit pointers (docs/ANDROID.md, M2):

- `tools/cc64.py` is the compiler launcher; the game's files go through
  `tools/ir32.py`, which has the rules in its first lines.
- `tools/mklink.py link64` writes the link's vtables, traps and import jumps
  in the processor's own assembly.
- `host/image.cpp` loads the four images and reports crashes; `host/low.*`
  is memory below 4 GB; `host/bridge.h` turns a function here into one the
  game can call, and `bridge_*.cpp` list them all. A function the game newly
  needs is named in the log at start until it is listed.
- `NOLF_IMAGES=1` logs where the images are; `kill -USR1` logs where the
  game is.
