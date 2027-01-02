# Building

`make` is the whole build. This file describes what it does, and how to run
parts of it by hand.

## What you need

* **Linux with Docker.** The compilers are Win32 programs and run under Wine
  in a container; the host needs nothing else (no Wine, no Python).
* **Your own images of the two discs** of *The Operative: No One Lives
  Forever, Game of the Year Edition* (Europe). The build takes the game's
  data from them. This repository does not supply them. Put both images in
  `isos/` at the root of the checkout, or set `NOLFSRC_ISOS=<directory>` (make
  mounts that directory read-only in the container). The directory must
  hold the files, not symbolic links to files outside it: the container
  cannot follow those. A hard link is good and uses no more disk:
  `ln <image> isos/`. An image can be:
  * a `.iso`, 2048-byte sectors (your own rip, for example);
  * a raw `.bin`, 2352-byte MODE1 sectors, with or without its `.cue`;
  * a `.zip` that holds one `.bin` or `.iso` (read in place).

  For example, the redump dumps of the discs are good images, as
  `Operative, The - No One Lives Forever (Europe) (Disc 1) (Game of the Year
  Edition)` and `Operative, The - No One Lives Forever (USA, Europe) (Disc 2)
  (Game of the Year Edition)`. Any correct copy of the discs is good: the
  build does not check the image as a whole. It recognises each disc by its
  volume label and size, and it checks each file that it installs against
  `build/retail-files.txt`.

  `make retail` (every build runs it) installs the game from the images
  into `out/retail/nolf-eu-goty/` the first time, as the discs' own setup
  does (`build/discs.py`). `build/retail-files.txt` is the list of the
  installed files: for each one, its size, its SHA-256 and where it is on
  which disc. It holds no game data. Without the images, `make` stops with
  a message that tells you what to supply.
* **The submodules**: `git submodule update --init`.
  * `ext/toolchains/`, the compilers (about 560 MB). See `ext/toolchains/README.md`.
  * `ext/tools/`, the build's helpers (the scorer, the object makers, the
    playtest, ...) and the reconstruction tools and guides
    ([nolffan/tools](https://github.com/nolffan/tools)). Every build needs it.
  * `ext/openmiles` and `ext/ffmpeg`, the upstream projects the modern build
    uses in place of Miles and Bink ("The modern build's middleware" below).
    The release build does not need them.
* About 8 GB of disk: 2.6 GB for the docker image, 2.8 GB for `out/` (the
  game directory, its two .tar.gz, and the 0.6 GB Wine prefix), 1.1 GB for
  the installed retail game in `out/retail/`, 1.2 GB for the two disc
  images in `isos/` (none if they are hard links), a few hundred MB of
  objects.

## What `make` does

1. Checks the compilers are in `ext/toolchains/`.
2. Builds the docker image `nolfsrc-build` from `docker/Dockerfile` if
   needed (a few minutes, once).
3. `make retail`, in a container: the first time, installs the retail game
   from your disc images into `out/retail/nolf-eu-goty/` (`build/discs.py
   install`, about a minute); every time, checks the installed files
   against `build/retail-files.txt` (the result is remembered in
   `out/.retail-verified` while the files are unchanged). See
   `build/retail.sh`. `make clean` removes the install with the rest of
   `out/`, and the next build installs it again.
4. Runs `build/all.sh` in a throwaway container (`--rm --init`, named
   `nolfsrc-build`), as your user, with the checkout mounted at `/repo`.

`build/all.sh` then:

| Step | What | Output |
|---|---|---|
| 1. resources | game data from the retail game: the four `.rez` archives, configs, text, movies -- with the retail game DLLs inside the archives overwritten with zeros. The modern build then replaces `defaults.cfg` and `defctrls.cfg` with its own, from `assets/modern/gamedir/` | `out/nolf-legacy-release/` |
| 2. third-party runtime | Miles Sound System (`mss32.dll` and its `.m3d` / `.asi` / `.as6` providers; its `.flt` filters are built from `src/engine/filters/`) and Bink (`binkw32.dll`) from the retail game: licensed middleware with no source, which the engine imports | `out/nolf-legacy-release/` |
| 2b. launcher, server and engine art | the splash bitmap, palette, music, icon and cursors `launcher.rc` compiles into `NOLF.exe`, which are the retail `NOLF.exe`'s; the icons and wizard bitmap `nolfserv.rc` compiles into `NolfServ.exe`, the retail `NolfServ.exe`'s; the icon and console font `lithtech.rc` compiles into `lithtech.exe`, the retail `lithtech.exe`'s. They are committed in `assets/art/` (`assets/README.md`), and this step copies them. A build with the retail game first checks them against the retail binaries' resources (`make art-check`; `make art` writes them again). The text resources (dialogs, string tables, version blocks) are `.rc` source in the repository: `launcher.rc`, `nolfserv.rc`, `lithtech.rc`, `server/server.rc`, `d3d/d3d.rc`, `ltmsg.rc`; MFC's own resources come from the toolchain's `afxres.rc` | `src/engine/launcher/res/`, `src/engine/nolfserv/res/`, `src/engine/lithtech/res/` |
| 2c. Game of the Year text | the strings of the Game of the Year content (the "Rest and Relaxation" mission) and the GOTY credits, which Monolith's v1.003 source of `CRes.dll` lacks, which are the retail GOTY `CRES.dll`'s (in `NOLFGOTY.REZ`): committed in `assets/art/goty/` and copied and checked as in step 2b; compiled into our `CRes.dll` beside `ClientRes.rc`, so its resources are the retail ones | `src/game/ClientRes/goty/` |
| 3. compile | `build/compile.sh`: every compile and link, by `build/build.mk` (below) -- the lithshared libraries (`RegMgr` twice, as Monolith built it for each game DLL: the Release build for `NOLF.exe` and `Object.lto`, the Debug build, `RegMgr_Debug.lib`, for `CShell.dll`, which the Game of the Year `CShell.dll` linked; and `ButeMgr` twice, without MFC for the game DLLs and with it for `NolfServ.exe`); the game DLLs `CRes.dll`, `CShell.dll`, `Object.lto`; the engine, `ltmsg.dll`, `sres.dll`, `NOLF.exe` (the launcher), `NolfServ.exe` (the dedicated server), `server.dll`, `lithtech.exe`, `d3d.ren` | `src/lithshared/out/*.lib`, `src/game/*/Release`, `Final_Release`, `src/engine/*/Release` |
| 4. assemble | the built binaries into the game directory; the game DLLs and `sres.dll` go in `custom/`, the rez directory the engine searches last (and that `startup.txt`, the rez list of the dedicated server `NolfServ.exe`, gets as its last entry; `build/all.sh` writes this file: the retail file's nine names, then ours). The modern build instead packs them, with our own data files from `assets/modern/rez/` (`assets/README.md`), into `nolfsrc.rez` by lithtools' `lithrez` (`build/lithrez.sh`, with a fixed time, so every build of the same inputs is the same bytes), the archive it loads last of the game's (staged in `out/stage/<game directory>/`). `assets/modern/rez/` includes the retail files that the modern build changes, which the recipes of `src/modern/data/` make; `build/moderndata.py check` makes sure that they are the same. What an older modern build left is removed: the game DLLs in `custom/`, and `nolfsrcdisc.rez`, `MODERN-DATA.txt` and the `.retail` copies of the configs | `out/nolf-legacy-release/` |
| 5. audit | every PE file in `out/nolf-legacy-release/` listed with its origin (`out/nolf-legacy-release/MANIFEST.txt`; in the modern build each DLL in `nolfsrc.rez` has a row `built <source>`, `nolfsrc.rez:<name>`); the build fails if one is unaccounted for, or if a `.rez` archive other than ours still holds one | |
| 6. package | `out/nolf-legacy-release/` as a compressed tar, whole (`-private`), and without the disc data plus the scripts that install it from the player's disc images and a `SHA256SUMS` of every file, which they check the directory against first (`-public`; `build/package.sh`, `build/mkinstall.py`) | `out/nolf-legacy-release-private.tar.gz`, `out/nolf-legacy-release-public.tar.gz` |

Every binary in `out/nolf-legacy-release/` is built from this repository except the 35
Miles and Bink files of step 2; the audit prints them all. The steps are
idempotent: running `make` again rebuilds only what changed and leaves the
data in place.

### build/build.mk

Step 3 is one Makefile, `build/build.mk`, for every binary: the libraries,
the game DLLs and the engine are one dependency graph, so `make -j`
compiles objects of all of them at once, one job per CPU (`make JOBS=<n>`
for another number), and a rebuild redoes only what changed. An object is
rebuilt when its source, a header it includes, or its command line changes;
a binary when one of its inputs does. VC6 cannot list the headers a file
includes (`/showIncludes` came with VS2005), so `ext/tools/mkdeps.py` finds them
the way the compiler does, and every command line is kept beside its output
(`<output>.cmd`) to be compared with the next. A one-file change rebuilds in
seconds; a full build takes about half the time it did as a sequence of
batch compiles (more on a fast disk: Wine's file access is most of a
compile). `make clean` starts from nothing.

Each compile is the command the original build scripts ran, flag for flag,
one source at a time instead of one batch per directory -- and the
binaries come out the same, byte for byte (only the time stamps the tools
write differ; `ext/tools/buildcmp.py` compares two sets of build outputs that
way). The objects themselves are not reproducible from one build to the
next, with any build: VC6 leaves memory it never initialised in some fields
and orders some symbols and relocations differently, none of which reaches
a linked image.

The compiles run under Wine in two prefixes the Makefile keeps in the tree
it builds (`.wine/`), one for the game DLLs (the drives `S:` and `T:`,
below) and one for everything else.

### The linker runs with Microsoft's msvcrt.dll

With `/OPT:ICF`, `link.exe` folds functions that have the same code into
one function. Only one copy of each group stays in the image. To find the
groups, `link.exe` sorts the COMDATs with `qsort` from `msvcrt.dll`. This
sort does not keep equal items in their input order. The copy that stays
is the first item of its group after the sort. Wine's builtin `qsort`
sorts equal items in a different order. Under that `qsort`, the linker
can keep a copy from a different object. Then all the code after that copy
moves to a different address.

Thus the build runs `link.exe` with Microsoft's `msvcrt.dll`:

* `build/build.mk` copies `link.exe`, `cvtres.exe` and `mspdb60.dll` of each
  linker (VC6 9782 and 8168) into `out/native-link/<version>/`. It also
  copies `ext/toolchains/icl-5.0.1/BIN/Msvcrt.dll` into the same directory
  as `msvcrt.dll`.
* Each link runs with `WINEDLLOVERRIDES=msvcrt=n`. Wine then loads the DLL
  that is in the directory of `link.exe`, not its builtin DLL.
* Only one link runs at a time (`flock` on `out/native-link/.lock`).
  Two links under Microsoft's `msvcrt.dll` use the same temporary file,
  and one of them then fails (`LNK1104`).

The compiles do not use this `msvcrt.dll`. Only the links use it.

With Microsoft's `qsort`, the order of equal items can depend on all the
other items in the sort. Thus a change in one function can change the
kept copy of an unrelated group. (In a test link of three objects, each
with one equal function, both `qsort`s keep the copy of the first object.)
The copy that our link keeps can then be different from the copy that
the retail link kept. Example: `Object.lto` 0x1007f360, the constructor
of `CAIVolumeNeighbor`. The retail link keeps the copy of `AIVolume.obj`.
Our link keeps the copy of `cryptmgr.obj` (the `CCryptMgr` constructor,
the same 3 bytes). The code is the same, thus `make progress` finds the
function at the address of the copy that our link keeps
(`ext/tools/progress.py`, `_ours_at`).

## Other targets

```sh
make test         # build/playtest.sh with ext/tools/playtest-basic.txt on
                  #   Worlds\T01S01 and Worlds\M03S01, under Xvfb; passes if the
                  #   game is still running after the script on both
make test TEST_LEVELS="M06S01"   # other levels
make progress     # score the build against the retail binaries, function by
                  #   function (and resource by resource); fails if a function
                  #   recorded as byte-identical in progress/identical.txt no
                  #   longer is, or if the text in an image's data differs from
                  #   the retail text in a way progress/data-known.txt does not
                  #   list (ext/tools/datacheck.py); our lithshared libraries too,
                  #   against Monolith's prebuilt ones in progress/reference/
make progress-update   # record the score in progress/ (and its README.md table),
                  #   and the hashes progress-ci checks against (progress/hashes/)
make progress-ci  # the check without the retail game: the build against
                  #   progress/hashes/ ("The CI build", below)
make ci           # make NODISCS=1, then make progress-ci: what the CI runs
                  #   for the legacy release build
make retail       # install the retail game from your disc images (every build
                  #   runs it)
make reference    # extract the retail binaries and their function and vtable
                  #   tables into out/reference/ (build/reference.sh; make
                  #   progress also does this when they are missing or stale)
make x64          # the game's server for 64-bit Windows, and its test
make test-x64     #   ("The 64-bit build", below)
make shell        # a shell in the build container, at /repo
make clean        # remove out/ and every build output in the source tree
make distclean    # clean, and remove the docker image
```

`make test` leaves each run in `out/play/test-<level>/`: `result.txt`,
`wine.log`, `script.log`, the screenshots in `shots/` and a contact sheet
`shots.png`.

The dedicated server has a test of its own, `ext/tools/servertest.sh` (in
`make shell`): it starts the game directory's `NolfServ.exe` unattended
under Xvfb, hosting a deathmatch, checks it hosts and stops cleanly, and
with `SERVERTEST_CLIENT=1` has the game join it; the run, its screenshots
and logs are in `out/play/<game directory>-server/`:

```sh
SERVERTEST_CLIENT=1 ext/tools/servertest.sh out/nolf-legacy-release 60
```

`make progress` scores what the last `make` built (it compiles nothing), so
run `make` first; the retail images it compares against are extracted from
the retail game into `out/reference/` the first time. `progress/README.md` describes
the scoring and the test.

## Running parts of the build

Inside `make shell` every script runs on its own:

```sh
build/compile.sh                      # every binary (build/build.mk all)
build/compile.sh lithtech d3d         # some (libs, game, engine, a binary, <binary>-objs,
                                      #   or any output file)
build/libs.sh stdlith                 # one library (or: all)
build/build.sh cshell final           # one game DLL (cres | cshell | object | all)
build/engine.sh server                # one engine target's objects ...
build/engine.sh server-link           # ... and its link
build/all.sh                          # the whole thing
build/reference.sh                    # the retail images, into out/reference/
build/engine.sh server verify         # compile, then match every function
                                      #   against the retail server.dll
build/engine.sh server-one smgr.cpp PlaySound   # recompile one file, match it
build/engine.sh nolfserv verify       # the dedicated server's objects, matched
build/engine.sh nolfserv-one ServerDlg.cpp OnTimer   # (likewise one file)
build/playtest.sh out/nolf-legacy-release 'Worlds\M01S01' 60   # idle for 60 s on a level
ext/tools/servertest.sh out/nolf-legacy-release 60  # host with NolfServ.exe for 60 s
```

All of them build through `build/build.mk`, which has every compiler and
flag (they differ per binary, and for some files within one, because they
reproduce what the original build used). `build/env.sh`, which every script
sources, defines `run_cl`, `run_link`, `run_lib`, `run_rc` and `run_icl` (the
compilers under Wine) for one-off commands. `src/engine/server/` is
compiled into both `server.dll` and `lithtech.exe`; a full build rebuilds
both after a change to it, a `*-one` loop only the object it names.

The `verify` and `*-one` targets are the reconstruction loop:
`ext/tools/guides/02-the-loop.md` explains it, and `ext/tools/guides/` the rest of the method.

## Variant builds: debug and modern

`make` builds the release game: what the retail game was, compiled to its
exact machine code, and the only build `make progress` ever scores. Two
project defines add to it, each in a build of its own:

| | define | for | into |
|---|---|---|---|
| `make debug` | `NOLFSRC_DEBUG` | symbols, logging and crash backtraces: finding out why something goes wrong | `out/nolf-legacy-debug/` |
| `make modern` | `NOLFSRC_MODERN` | the retail bugs fixed (`RETAIL_BUGS.md`), and later new features | `out/nolf-modern-release/` |
| `make modern-debug` | both | debugging the modern build | `out/nolf-modern-debug/` |

All three are `build/variant.sh <variant>`. Each copies the source (without
any build output) into `out/build-<variant>/` and builds it there with the
same `build/all.sh`, so `src/*/Release` (what `make progress` scores),
`out/nolf-legacy-release/` and the release command lines are left exactly as they were.
The copy keeps its build outputs between runs, so a variant also rebuilds
only what changed.
`build/env.sh` passes the extra flags to the compilers only inside those
copies, and refuses them anywhere else, so neither define can reach the
release build or the scoring by accident. The first run of each variant
extracts the game data again (about 1.1 GB); later runs take as long as
what changed takes to rebuild. Each is packaged like the release game, as
`out/<directory>-private.tar.gz` and `-public.tar.gz`
(`out/nolf-modern-release-private.tar.gz`, ...); `NOLFSRC_ARCHIVES=public
make ...` writes only the public one. The modern build's changes to retail data files
are committed in `assets/modern/`, made from the recipes of
`src/modern/data/`: `make modern-data` writes them again from the retail
game, and `make modern-data-check` (also part of `make modern` and `make
progress`) makes sure that they agree (`src/modern/data/README.md`). Play them as the release game, from the directory the
table gives: `out/nolf-modern-release/linux-run.sh` (starts the game directly),
or open `NOLFLauncher.exe` for the modern launcher. Modern `NOLF.exe` uses
the same settings and game commands as the launcher and stays running until
`lithtech.exe` exits. For a scripted test, use `build/playtest.sh out/nolf-modern-release 'Worlds\T01S01'`.

Every variant can also be built without the retail game: see "The CI
build" below.

### The CI build: without the retail game

The GitHub Actions workflow `.github/workflows/ci.yml` runs on every push to
`master`, every `v*` tag and every pull request. It has no disc images and
no retail data. It builds the four variants, each in a job of its own named
for the variant, with `NOLFSRC_ARCHIVES=public`:

```sh
make NODISCS=1               # nolf-legacy-release, then make progress-ci
make NODISCS=1 debug         # nolf-legacy-debug
make NODISCS=1 modern        # nolf-modern-release
make NODISCS=1 modern-debug  # nolf-modern-debug
```

Each job uploads its public archive, `out/<name>-public.tar.gz`, as a
workflow artifact. A push to `master` puts the two modern archives on the
pre-release "nightly", and a `v*` tag on a release of that tag (the
workflow's header has the details). The CI never makes a private archive.

`make NODISCS=1 [variant]` (`build/all.sh` with `NOLFSRC_NODISCS=1`) compiles
every binary as `make` does. The binaries are the same as in a build with
the retail game, because the retail art that they are compiled with is
committed (`assets/art/`). These are the differences:

* Steps 1 and 2 copy no game data and no Miles or Bink. They write only
  the manifest's rows of those files, from `build/retail-files.txt` and
  `build/retail-ranges.txt`. The modern build makes its open middleware as
  always.
* The checks against the retail game do not occur: `assets/art/` against
  the retail binaries, and `assets/modern/` against the recipes (`make
  progress` does both).
* The game directory is `out/<name>-nodiscs/`, with `NOT-PLAYABLE.txt` in
  it. It does not play: `linux-run.sh`, `linux-server.sh` and
  `build/playtest.sh` refuse it.
* Step 6 makes only the public archive, `out/<name>-public.tar.gz`. This is
  the playable form. Unpack it and run its install script with your disc
  images, as for any public archive ("Playing your build").

The public archive is the same as that of a build with the retail game:
the same files, and the same install scripts.

`build/retail-ranges.txt` is metadata of the retail game, and no game data:
which files are PE images, and where the retail game DLLs are in the four
archives, with the SHA-256 of each archive after they are zeroed. `make
retail-ranges` writes it again from the retail game. A build with the
retail game checks it: the PE list in step 1, and the archives when
`build/mkinstall.py` makes the install scripts.

`make progress-ci` is described in `progress/README.md`, "The check without
the retail game". `make ci` runs the legacy release build and that check on
your own machine, also when you have the disc images.

### The modern build: `NOLFSRC_MODERN`

`make modern` compiles everything with `/D NOLFSRC_MODERN` and nothing else
changed. Every departure from the retail game -- a bug fix, later a new
feature -- goes behind it, with the retail code kept, unchanged, in the other
branch:

```cpp
#ifdef NOLFSRC_MODERN
    if (stricmp(pFilter, pName) == 0)       // fixed: report the filter that matches
#else
    if (stricmp(pFilter, pName))            // retail: reports the first that does not
#endif
```

The release build never sees such a block: `build/compile.sh` (and
`build/libs.sh`, `build/build.sh`, `build/engine.sh`) compile a copy of
`src/` in `out/release-tree/` with
every `#ifdef`/`#ifndef NOLFSRC_MODERN` (and `NOLFSRC_DEBUG`) block resolved
and its directives removed (`ext/tools/releasesrc.py`), then copy their outputs
back into `src/`. Merely skipping the blocks is not enough: VC6 lets a file's
layout, skipped lines included, decide where some out-of-line inline
functions go (`src/modern/README.md`). So the release build compiles exactly
what it compiled before -- as long as nothing is added outside a block, not
even a blank line; `python3 ext/tools/releasesrc.py diff master` lists anything
that is. It still matches the retail binaries and `make progress` still
passes; check that after any such change (`build/engine.sh <target>-one
<file>` shows the function still matching). Test the two macros only with
`#ifdef`/`#ifndef`: anything else stops the release build with an error.

The game DLLs are also built from the same paths wherever the checkout is:
`build/build.mk` makes the tree's `src/` Wine's drive `S:` and its
`ext/toolchains/` drive `T:` (in a Wine prefix of their own), so their compiles
run in `S:\game\...` with
`T:\...` on the include path. VC6's output for `CShell.dll` and
`Object.lto` depends on those paths (the same source built in two
directories of different path lengths gave different binaries), so without
this a worktree, the main checkout and `out/release-tree/` would each build
their own. The engine and the libraries keep `Z:` (`/`): their output never
depended on the path, and Intel C/C++ builds a different `d3d.ren` from a
working directory on a drive of its own (`build/build.mk`). The modern build is never scored -- it differs from
the retail game on purpose. When a fix lands, mark its entry in
`RETAIL_BUGS.md` as fixed, naming the file.

### The modern build's middleware: `ext/`

The release build plays its sound through RAD's Miles Sound System 6.0i and
its movies through RAD's Bink 1.0h, both taken from the retail game
(`build/all.sh` step 2). The modern build uses neither: `build/variant.sh`
sets `NOLFSRC_MIDDLEWARE=open`, and step 2 then runs `build/ext.sh`, which
builds

| File | From | In place of |
|---|---|---|
| `mss32.dll` | [OpenMiles](https://github.com/maci0/openmiles) (`ext/openmiles`), a clean-room Miles reimplementation, with the Miles 6.0 export table (`-Dmss-version=6.0`) | Miles 6.0i and its 25 provider files (`.m3d`, `.flt`, `.asi`, `.as6`): OpenMiles mixes, positions and decodes MP3 itself. Our `.flt` filters (`src/engine/filters/`) are in `filters/` |
| `binkw32.dll` | our Bink player, `src/modern/binkw32/`, linked with a static [FFmpeg](https://ffmpeg.org/) (`ext/ffmpeg`) cut down to its Bink demuxer and decoders | Bink 1.0h |
| `d3d9.ren` | our Direct3D 9 renderer, `src/modern/render/` with its `d3d9/` backend (MODERN.md, M-P0-05) | `d3d.ren` as the default renderer (our `d3d.ren` is installed beside it as `d3d7.ren`) |
| `opengl.ren` | our OpenGL renderer, `src/modern/render/` with its `gl/` backend (MODERN.md, M-P0-04) | nothing: picked with `"RenderDll" "opengl.ren"` |

into `out/ext/` (shared by every modern variant, rebuilt only when a
submodule's commit, the build script or the renderer's source changes; the first build takes about
two minutes), and installs them in the game directory, removing any retail
Miles or Bink file a previous build left there. The audit lists them as
`EXT`. The engine is unchanged: it loads whichever `mss32.dll` and
`binkw32.dll` are beside it. Because the movies now play reliably under
Wine, the modern build's `nolfcmds.txt` leaves out `+DisableMovies 1`.

The same step installs Microsoft's DirectMusic, so the music plays under Wine
and Proton without winetricks: the nine DLLs in
`ext/toolchains/directmusic-5.3.1.904/` (checked against its `SHA256SUMS`) go in
as `ms_<name>.dll`, with `src/modern/directmusic/lithtech.exe.manifest`,
which points the engine's DirectMusic classes at them (`src/modern/directmusic/README.md`, MODERN.md
M-P4-12). The audit lists them as `THIRD-PARTY`. Without
`ext/toolchains/directmusic-5.3.1.904/` the build warns and installs neither.

Everything in `ext/` is compiled with [Zig](https://ziglang.org/) 0.17.1,
which the build image installs (pinned and checksummed in
`docker/Dockerfile`, the version `ext/openmiles/build.zig.zon` asks for):
OpenMiles is written in Zig, and `zig cc` is clang with its own mingw-w64
headers and libraries, so FFmpeg and the Bink player are cross-compiled for
32-bit Windows with it too. The same compiler targets Linux and macOS, which
a native port of the game would need. None of this touches the 2000-era
compilers in `ext/toolchains/`, which still build every game and engine binary.

Each upstream project is a submodule under `ext/`, pinned to a commit
(FFmpeg n8.1.4, a shallow clone). Nothing is written into `ext/`: the builds
happen in `out/ext/`. OpenMiles is our fork, github.com/nolffan/openmiles,
on its `miles6-fixes` branch: upstream's main (0.15.0) with our fixes that
upstream does not have yet as commits, each with its tests and changelog
entry, as upstream takes them, and offered upstream as a pull request. A fix for a project we have no fork of can be a
patch in `ext/patches/<project>/`, applied in order to a copy of the source
in `out/ext/` (`build/ext.sh`; none today). The OpenMiles fixes for NOLF,
seven, are all in upstream's main now. Each makes it behave as Miles 6.0i
does, or better:

* Sample user data: `AIL_init_sample` cleared a sample handle's user data, which the
  engine relies on to recycle its voices -- the game ran out of voices after
  a few dozen sounds and went silent (dialogue stopped mid-conversation).
* Volume and pan: the 0..127 sample volume followed later Miles versions' much
  steeper curve, combined with the master volume and the pan as exact
  floating-point gains. Miles 6.0i's arithmetic is integer and linear,
  measured from the retail DLL (a test tone played through each at every
  volume under Wine, with ALSA's output recorded to a file): each volume
  is scaled to 0..128, a sample's level is (sample * master) >> 7, and a
  pan's far side is its distance from that edge over 64.5. OpenMiles now
  does the same, and the two agree within 0.01 dB at every volume, master
  volume and pan, and for the game's own PCM, IMA ADPCM and MP3 sounds.
  The engine lowers the volume of distant speakers, so their dialogue had
  been 10-30 dB too quiet to hear; a first, interpolated version of the
  curve was 1.5-3 dB too loud at the middle and low volumes most sounds
  use (issue #31).
* Streams from a handle: `AIL_open_stream` did not understand the `\\<handle>` file names
  the engine streams a sound inside a `.rez` archive with (an open file
  handle, seeked to the sound), so every such sound was silent -- the
  opening credits' song in T01S01 among them, danced to in silence. It now
  reads the sound from the handle.
* Resampling: each sound is resampled to the 44100 Hz mix on its own, by
  miniaudio's pitch resampler, which miniaudio runs without its low-pass
  filter -- so a 22050 Hz sound (most effects) came out with its mirror
  image at 11-22 kHz, 30-45 dB down. The filter is now on at its highest
  order: the image is 58-84 dB down above 12 kHz. An improvement on retail
  rather than a match: Miles 6.0i avoids the image only by mixing at the
  22050 Hz NOLF asks for, which also cuts the dialogue (44100 Hz) off at
  10 kHz, where OpenMiles keeps it to 14 kHz.
* ADPCM loops: a sample's loop block (`AIL_set_sample_loop_block`) is in bytes
  of the sample's own data, which for IMA ADPCM are compressed blocks;
  OpenMiles divided the offsets by the decoded frame size, so an ADPCM
  sound looped a stretch an eighth of the way in. The engine loops a
  sound over its WAV cue region: the crane in M05S03 (`LIFT3.wav`) looped
  66 ms of its start for as long as it moved, a rattling drill (issue
  #31). Miles 6.0i loops at the start of the block an offset falls in, as
  recorded in-game, and OpenMiles now does the same.
* ASI decoding: `AIL_decompress_ASI` and the ASI stream provider decoded
  every MP3 to 16-bit stereo at 44100 Hz. A mono or 22050 Hz sound (most
  of NOLF's dialogue and many effects) came back two or four times its
  size, with a header that described the converted sound. Miles 6.0i
  gives the source's own channels and rate. OpenMiles now does the same.
* Clipping: the mix went to a floating-point device without a clip, so a
  sum above full scale was clipped, or not, by what came after it. Miles
  6.0i saturates the mix to full scale. OpenMiles now clips each mixed
  block to full scale before it leaves the mixer.

Upstream also has two of our fixes for other LithTech engines (Aliens vs.
Predator 2): the 3D provider's "Maximum supported samples" and "EAX
environment selection" attributes, and stream handles named with four
backslashes. The branch itself has two more, for Shogo and Blood II: the
export table of Miles 5.0f and the 3D provider's handles. None of them
change what NOLF does. It also has a fix that every game needs: at startup
OpenMiles loads the Miles plugins (`.asi`, `.m3d`, `.flt`) in the game
directory, and its path buffers for that took more stack than the 1 MB a
game's main thread has. The game crashed at startup on Windows when it was
installed over a retail copy, which has 32 of them. We now build with
`-Dplugin-scan=false`, also on the branch, so those files are not opened.
The branch can run `.flt` filter plugins (MODERN.md, M-P1-39). With
`-Dplugin-scan=false` it opens only those that the game names, and the
engine names ours, in `filters/`.

Send such fixes upstream too (OpenMiles' are on its branch for that).

### The debug build: `NOLFSRC_DEBUG`

`make debug` builds the same game with debug symbols and the project's
debug-only diagnostics compiled in, for finding out why something misbehaves
or crashes.

What differs from the release build: every compile adds `/Z7 /Oy-
/D NOLFSRC_DEBUG` (debug information, frame pointers kept so a backtrace can
walk the stack, and the project's debug define; every other flag, the
optimisation included, is the release one), and every link adds `/DEBUG
/OPT:REF /INCREMENTAL:NO`. Each binary's `.pdb` and `.map` are put beside
it.

In the source, use `src/nolfsrc/nolfsrc_debug.h` (on every compiler's include
path, so any file of any target can include it):

```cpp
#include "nolfsrc_debug.h"

NOLFSRC_LOG(("loading world %s, %d objects", pName, nObjects));  // note (( ))
NOLFSRC_ASSERT(pObj != NULL);
#ifdef NOLFSRC_DEBUG
    // ... anything else that must exist only in the debug build ...
#endif
```

Without `NOLFSRC_DEBUG` the macros expand to nothing, arguments included, so
they can stay in the source; never put a side effect in their arguments. Log
lines go to `nolfsrc.log` in the game's working directory (`$NOLFSRC_LOG`
names another file), stamped with the time and source position, and to
`OutputDebugString` (`WINEDEBUG=+debugstr` shows them). The modern build's
own log lines (`ModernLog`, M-P2-07) go to the same file, in the release
build too: the only difference between the builds is how much they write.
The first line of each run empties the file
(`src/nolfsrc/nolfsrc_logfile.h`).

`lithtech.exe` installs a crash handler in the debug build
(`src/nolfsrc/nolfsrc_crash.h`, from `WinMain`): an unhandled exception
anywhere in the process -- engine, renderer or game DLLs -- writes a
backtrace to `nolfsrc.log`, for example

```
[ 450171572] crash: CRASH: exception 0xc0000005 at 0x025a6d1c
[ 450171940] crash:   #0  0x025a6d1c d3d.ren+0x36d1c  (0x10036d1c in its .map)
[ 450171970] crash:   #1  0x0041ac50 lithtech.exe!r_InitRender+0x130  [clientrender.cpp:1207]
[ 450171971] crash:   #2  0x00409eef lithtech.exe!ci_SetRenderMode+0x9f  [clientdsi.cpp:398]
[ 450171998] crash:   #3  0x01a8481f cshell.dll!CGameClientShell::OnEngineInitialized+0x1a0f  [GameClientShell.cpp:1037]
```

and the crash then goes on as it would have (Wine's own crash dialog, or the
playtest's CRASHED). A frame with no name is in code without debug
information -- the static C runtime, or a `d3d.ren` file compiled with
`/Qip`, for which Intel C/C++ 4.0 writes none -- and is given at the
binary's preferred base; `ext/tools/mapaddr.py out/nolf-legacy-debug/d3d.map
0x10036d1c` names it from the map.

Before the backtrace, the handler writes what the access violation did
(`read`, `write` or `execute`, and the address), the ID of the thread
that crashed, and the registers. The game has more than one thread: for
example, the loading screen draws from a thread of its own. When the crash
address is in no module (a call through a bad function pointer or vtable),
the backtrace cannot start. Then the handler also lists the stack words
that point into a module. The first of them is usually the return address
of the call that went wrong, thus it names the caller:

```
crash: CRASH: exception 0xc0000005 at 0x8b000000
crash: CRASH: execute of 0x8b000000
crash: CRASH: thread 36, eax 8b000000 ebx ... ecx 0040cf78 ... esp 0031ff10
crash:   #0  0x8b000000 ?
crash: CRASH: 0x8b000000 is in no module; stack words that point into a module (the first is likely the caller):
crash:   [esp+0x000] 0x00401022 t.exe!main+0x12  [t.cpp:4]
```

The playtest runs the game in `out/play/<name>/`, so a playtest's
`nolfsrc.log` is there.

The modern debug build (`make modern-debug`) has test hooks that the
release builds do not have:

| Variable | What it does | For |
|---|---|---|
| `NOLFSRC_TEST_MOUSENAMES` | a `printf` format, for example `Taste %d`: the system mouse's buttons get the names that it gives, by button number, as on a Windows in another language | M-P1-33 (issue #59) |

## The 64-bit build

`make x64` compiles the game's server for 64-bit Windows: `server.dll` and
`object.lto`, with the two DLLs of strings that they load (`ltmsg.dll`,
`sres.dll`), into `out/nolf-x64/`. It is not a game yet: `lithtech.exe`,
`CShell.dll`, the renderer and `NolfServ.exe` are 32-bit only, and nothing
but the test loads these DLLs.

```sh
make x64-sdk ACCEPT_LICENSE=1   # once; read the licence first (below)
make x64
make test-x64                   # T01S01, M03S01 and a deathmatch
make test-x64 TEST_LEVELS=all   # every level of the game
```

It needs the same checkout as the legacy build, and Microsoft's C runtime
and Windows SDK. Their licence does not let this repository supply them, so
`make x64-sdk` downloads them (with
[xwin](https://github.com/Jake-Shadle/xwin)) into `out/winsdk/` after you
have read and accepted their terms. `make clean` removes them with the rest
of `out/`: to keep them, set `NOLFSRC_WINSDK=<directory>` for all these
targets.

### How it is built

`build/x64.py` runs in a docker image of its own (`docker/x64/`), so the
image of the legacy and modern builds stays as it is. It compiles the
sources of `build/build.mk`'s lists with Clang, with `NOLFSRC_64` defined.

* **The link.** `server.dll`'s sources describe some classes and functions
  more than once, and `src/engine/server/link/` ties the names together
  (`aliases.rsp`) and fills in the vtables (`vtables.txt`). Both use the
  32-bit decorated names. `build/x64link.py` translates them, so the two
  builds share one list. It stops if a vtable slot has no 64-bit function.
  The link stops if a name is defined twice, other than the vtables.
* **No optimisation.** Some functions are inline in one file and are called
  by another name in a second one. The optimiser drops their bodies, and
  the link then fails.
* **Float functions.** Microsoft's 64-bit `sinf` and `cosf` differ from
  Visual C++ 6's in the last bit of about one result in 700.
  `src/x64/floatmath.cpp` replaces them.

### In the source: `NOLFSRC_64`

Code that is only for 64 bits goes behind `NOLFSRC_64`, with the code that
compiles to the retail bytes in the `#else`. The legacy build resolves these
blocks away before it compiles, as it does with the modern and debug ones.
Most are of these kinds:

* **Layouts.** A reconstructed class often names only the fields that one
  file uses, with gaps (`m_pad_...`) between them. A gap that holds pointers
  is larger in 64 bits. `src/engine/server/layout64.cpp` holds no code: it
  checks, as the 64-bit build compiles, that the descriptions of one object
  agree on where its fields are. Add to it when you add a description.
* **Files and messages.** What is read from a level, a save or the network
  has 32-bit fields in both builds. Pointers are never written to them.
* **NaN.** Visual C++ 6's x87 code takes `<`, `<=` and `==` as true if an
  operand is a NaN, and the game depends on it in a few places (a door with
  nowhere to go). The 64-bit code tests for it.
* **Variable arguments.** VC6 lets a `CString` be passed to `%s`. In 64
  bits it must be converted first.

The retail bugs are all still there, as in the legacy build: `NOLFSRC_64`
changes no behaviour on purpose. The modern build's fixes
(`NOLFSRC_MODERN`) are not in it.

### The test

`build/x64test.py` runs a test program (`src/x64/test/`) under Wine for each
level. It hosts the level with the two DLLs. One client joins a single
player level, or three a multiplayer one, by the engine's own protocol over
UDP. The client goes round the characters and things of the level, fires
every weapon and activates, and respawns; in a single player level it also
saves, and loads the save. A level passes if nothing crashes, the server
refuses nothing and each client gets into the level as often as it should.
The output is in `out/play/x64-<level>/output.txt`. A crash leaves its stack
there.

The test does not compare the server's answers with the 32-bit server's.

## Playing your build

To play a release download, see [`INSTALL.md`](INSTALL.md); this is about
playing a build of your own.

`out/nolf-legacy-release/` is a complete game directory. On a Linux machine with Wine
(32-bit support needed):

```sh
out/nolf-legacy-release/linux-run.sh                # the launcher, NOLF.exe: click Launch
```

The legacy build starts through its launcher. In modern builds, `NOLF.exe`
(and `linux-run.sh`) starts the game immediately with the same saved settings
and waits until it exits; `NOLFLauncher.exe` opens the launcher. To go
straight into a level when testing a build, use `build/playtest.sh`
(`make test` and `make shell`; its header has the options).

To play elsewhere, copy `out/nolf-legacy-release-private.tar.gz` (one file), unpack it
and run `nolf-legacy-release/linux-run.sh`. Every variant is packaged the same way:
`out/nolf-legacy-debug-private.tar.gz`, `out/nolf-modern-release-private.tar.gz` and
`out/nolf-modern-debug-private.tar.gz`. `nolf-legacy-release/linux-server.sh` runs a
dedicated server (`NolfServ.exe`; without a display it runs under
`xvfb-run`). The scripts document their options in their headers. Sound needs Wine's audio to work on that machine.

The `-private` archives hold the retail game's data (1.1 GB of it), so they
are for your own machines and for others developing on the build. To give
the game to anyone else, give them the `-public` archive instead
(`out/nolf-modern-release-public.tar.gz`, about 6 MB): the same directory
without anything from the discs, and three scripts that copy it out of their
own disc images of the Game of the Year Edition (Europe). An image can be a
plain `.iso`, a raw `.bin` (or its `.cue`), or a `.zip` that holds them; a
`.bin` or `.zip` is converted to a temporary `.iso` first (about 0.6 GB a
disc; on Linux this needs `python3`). They check each image's SHA-256 (the
images must be byte for byte the known images of `build/retail-files.txt`)
and every file they write, so the result is the `-private` archive's
directory, byte for byte:

```sh
nolf-modern-release/linux-install.sh disc1.zip disc2.zip    # Linux, Steam Deck
nolf-modern-release/mac-install.command disc1.zip disc2.zip # a Mac, for CrossOver
```

On Windows, drop both images onto `windows-install.bat` (or put them in the
game folder and double-click it), then start `NOLF.exe`. Each script finds
the images in the game directory or the one above it by itself, and can be
run again: a file already in place is checked and kept. `build/mkinstall.py`
writes the scripts from `build/retail-files.txt` and
`build/retail-ranges.txt` only, so the public archive needs no disc image
and no retail game to build ("The CI build").

Music needs more in the release build: it is DirectMusic, which Wine
implements only in part. Its own DirectMusic cannot load the music's styles,
so the game plays in silence apart from the sound effects. The modern build
carries Microsoft's DirectMusic in its game directory and needs nothing
installed, in Wine or in Proton (a Steam Deck included;
`src/modern/directmusic/README.md`). For the release build, install
Microsoft's DirectMusic into the Wine prefix the game runs in
(`linux-run.sh` uses `~/.wine-nolf`):

```sh
WINEPREFIX=~/.wine-nolf winetricks dmband dmcompos dmime dmloader dmscript \
    dmstyle dmsynth dmusic dmusic32 dswave gmdls
```

Not winetricks' `directmusic` verb: it also replaces Wine's DirectSound with
Microsoft's, which the sound effects play through, and they then repeat. If
it is already installed, give DirectSound back to Wine:
`WINEPREFIX=~/.wine-nolf wine reg delete 'HKCU\Software\Wine\DllOverrides' /v dsound /f`.

## Notes

* The build is deterministic for a given checkout: rebuilding gives the same
  bytes except for the timestamps the linker writes. (The game DLLs also
  vary by a few bytes between builds made at different times; the engine
  binaries do not.)
* The game DLLs are the `Final_Release` configuration (`_REZFILE`, `_FINAL`),
  which reading data from `.rez` archives requires.
* `out/nolf-legacy-release/nolfcmds.txt` is the command file the playtest starts the
  engine with (`linux-run.sh`'s launcher writes its own): the rez stack of the retail GOTY install with
  `custom/` last (the modern build: `nolfsrc.rez`), a
  640x480 window, and the intro movies off (they stall under some Wine
  setups). In the modern build a mod's archives load after `nolfsrc.rez`:
  the launcher's custom archives (`Custom\*.rez`) come last on its command
  line.
