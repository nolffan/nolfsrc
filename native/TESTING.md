# Trying the native build on a PC

The native build runs on 64-bit Linux as a 32-bit program, from the game
directory of the Windows build. On Windows, run it in WSL 2 (Windows 11,
or Windows 10 with WSLg), which shows Linux windows on the desktop.

What to expect at this stage: **no sound and no music** (silent stand-ins
for now), keyboard and mouse only (and an Xbox-style controller later,
through the gamepad code), and the first things to fail are what we are
looking for.

## 1. Linux or WSL 2

On Windows, in PowerShell: `wsl --install -d Ubuntu-24.04`, then open
"Ubuntu" from the Start menu. Everything below runs in that terminal (or
any Ubuntu 24.04).

    sudo dpkg --add-architecture i386
    sudo apt update
    sudo apt install -y git clang llvm cmake ninja-build python3 flex bison pkg-config \
        g++-multilib libsdl2-dev:i386 libgles-dev:i386 libegl-dev:i386 \
        libgl1-mesa-dri:i386 libegl-mesa0:i386

## 2. Build

    git clone -b android-port https://github.com/GenWorldOfficial/nolfsrc-android
    cd nolfsrc-android
    # the submodules are listed by SSH address; this fetches them over HTTPS
    # instead, with no GitHub key needed
    git config --global url."https://github.com/".insteadOf "git@github.com:"
    git submodule update --init tools
    cmake -S native -B out/native -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
    cmake --build out/native

It takes a while the first time (about 600 files). The result is
`out/native/nolf` with four libraries beside it (`libnolfplat.so`,
`libnolf_render.so`, `libnolf_cshell.so`, `libnolf_object.so`).

## 3. The game directory

The folder you play this repository's Windows build from: it has
`lithtech.exe`, `nolfcmds.txt`, the `.rez` files and a `custom` folder.
Nothing in it is changed except what the game writes (`nolf.reg`, which
stands in for the registry, `nolf.log`, saves and `autoexec.cfg`), but a
copy is safest, and on WSL a copy inside Linux is much faster than reading
it from `C:` (Windows paths are under `/mnt/c/`):

    cp -r "/mnt/c/path/to/the/game" ~/nolf-game

## 4. Run

    NOLF_DIR=~/nolf-game ./out/native/nolf

It runs the game's own `nolfcmds.txt` (a 640x480 window, as the Windows
build's playtests use). To start in a level directly:

    NOLF_DIR=~/nolf-game ./out/native/nolf -cmdfile nolfcmds.txt +runworld "Worlds\T01S01"

## 5. What to send back

- `nolf.log` from the game directory (every run writes a new one), and
  what the terminal printed if it is different
- what you saw: how far it got (a window? the menus? a level?), and a
  screenshot if anything looks wrong
- if it crashed, the last lines of the log, and the same run under gdb
  gives the place:

      sudo apt install -y gdb
      cd ~/nolf-game && gdb -batch -ex run -ex bt --args ~/nolfsrc-android/out/native/nolf
