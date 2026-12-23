# Trying the native build on a PC

The native build runs on 64-bit Linux, from the game directory of the
Windows build, as a 64-bit program (section 7) or a 32-bit one (sections 1
to 6). The 64-bit one is what becomes the Android version, and needs no
32-bit packages. On Windows, run it in WSL 2 (Windows 11,
or Windows 10 with WSLg), which shows Linux windows on the desktop.

What to expect at this stage: the menus, the cutscenes and the levels run,
with keyboard, mouse and sound. **No music and no movies yet** (the logos
at the start are movies), and no controller.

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

## 4. The project's own data changes (once)

    python3 native/tools/setupdata.py ~/nolf-game

It reads the game's archives and writes the few files this build changes
(menu layouts, the jukebox list, fonts) to `out/native/nolfdata`, beside the
program. The game directory is only read. The game runs without this step
too, with the original menus.

## 5. Run

    NOLF_DIR=~/nolf-game ./out/native/nolf

It uses the game's own `nolfcmds.txt`, with its resolution and its mods.
`NOLF_ARGS` adds to it, and arguments replace it. The plain game in a
window, without mods:

    NOLF_DIR=~/nolf-game ./out/native/nolf -rez nolf.rez -rez nolf2.rez -rez nolfu003.rez \
        -rez nolfcres003.rez -rez nolfgoty.rez \
        ++windowed 1 ++screenwidth 1280 ++screenheight 720 ++bitdepth 32 +DisableMovies 1

Loading from a Windows drive (`/mnt/...`) is slower than from a copy inside
Linux (section 3), which is worth having if you play much.

To start in a level directly, add `+runworld "Worlds\M02S01"`.

Sound goes to the system's usual output (under WSL, to Windows). If there is
none, `nolf.log` says why; `SDL_AUDIODRIVER=dummy` in front of the command
runs the game without.

The game writes `autoexec.cfg` (settings and keys) when it ends. The first
run keeps the file as it was, as `autoexec.cfg.before-native`.

## 6. What to send back

- `nolf.log` from the game directory (every run writes a new one), and
  what the terminal printed if it is different
- what you saw: how far it got (a window? the menus? a level?), and a
  screenshot if anything looks wrong
- if it crashed, the last lines of the log, and the same run under gdb
  gives the place:

      sudo apt install -y gdb
      cd ~/nolf-game && gdb -batch -ex run -ex bt --args ~/nolfsrc-android/out/native/nolf

## 7. The 64-bit version

    sudo apt install -y git clang llvm cmake ninja-build python3 flex bison pkg-config \
        libsdl2-dev libgles-dev libegl-dev libgl1-mesa-dri libegl-mesa0

Get the source as in section 2, then:

    cmake -S native -B out/native64 -G Ninja -DNOLF_ARCH=x86_64 -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
    cmake --build out/native64
    python3 native/tools/setupdata.py ~/nolf-game out/native64
    NOLF_DIR=~/nolf-game ./out/native64/nolf

Saves and settings are shared with the 32-bit version. If it crashes, the
end of `nolf.log` says where: send that.

## 8. Android

Build it (or take a built one), with Google's NDK r27, build tools 35 and
platform 35, and SDL2 2.30's source:

    sudo apt install -y binutils-aarch64-linux-gnu default-jdk-headless zip
    ANDROID_NDK=... ANDROID_SDK=... SDL2_SOURCE=... native/android/build.sh      # out/android/nolf.apk

On the device (Android 11 or later, 64-bit ARM):

1. Copy the PC's game folder to the device's storage or its SD card, as a
   folder named `NOLF`. For the menus this project changes, copy the
   `nolfdata` folder that section 4 or 7 made into it.
2. Install `nolf.apk` and start it. It asks for access to files once, finds
   the folder, and starts. `nolfcmds.txt` in the folder is used, except for
   the resolution, which is the screen's.

A controller works by itself (Options, Controls has its page). Touching the
screen in a level brings up touch controls; using the controller puts them
away. `nolf.log` in the game folder says what happened.

On a PC, `NOLF_TOUCH=1` shows the touch controls, with the mouse as a finger.
