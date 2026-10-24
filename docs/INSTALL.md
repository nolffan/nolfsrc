# Installing and playing

This guide is for players. It explains how to get from a release download to
a running game. To build the game from source instead, see
[`BUILDING.md`](BUILDING.md).

## What to download

Each release has these archives, named for its version (`v0.0.3-alpha`, for
example):

| Archive | What it is |
|---|---|
| `nolfsrc-<version>.tar.gz` | **The one you want.** The game built from source with the modern build's fixes and features. |
| `nolfsrc-debug-<version>.tar.gz` | The same with debug information. It writes more to the log, `nolfsrc.log`, and if the game crashes, it writes a backtrace there. |

To try changes before the next release, there is the
[nightly](https://github.com/nolffan/nolfsrc/releases/tag/nightly): the
latest `master`, rebuilt each time a change is merged and its builds pass.
Its archives are named for the commit they were built from,
`nolfsrc-nightly-<commit>.tar.gz` and `nolfsrc-debug-nightly-<commit>.tar.gz`
(the first seven digits of its hash, `nolfsrc-nightly-a16e5e8.tar.gz` for
example), and each unpacks to a directory of that name. It has had no
testing beyond the builds, so expect the occasional new bug; say in a bug
report that you are on a nightly, and which commit. It installs like any
release.

The legacy build, the game built exactly as it shipped in 2001, bugs
included, is kept for archive purposes and is not attached to releases. To
get it, build it ([`BUILDING.md`](BUILDING.md)); each build on GitHub
Actions also keeps it as an artifact for a while.

No unchanged game files are included. Each archive has an installer script
that copies the game's data from your own disc images and checks every file
it writes. The modern build's archive includes the few game files that it
changes (bug fixes, and changes as a mod makes them), in `nolfsrc.rez` and
as `defaults.cfg` and `defctrls.cfg`. The programs built from source contain
the retail icons, the launcher's splash bitmap and sound, the dedicated
server's wizard bitmap and the Game of the Year text, as the retail
programs do.

**Each release is the whole game, not a patch.** For a first installation,
unpack it into a new, empty directory, then run the installer. The installer
checks this first and stops if the directory holds a file that the release
does not have: it lists every file of the release, and every file the
installer writes, in `SHA256SUMS`.

**To upgrade, unpack the new release over your installed game.** Use the
same build (legacy or modern) as the installed game. Each archive holds one
directory with the name of its release, so put the files that are in that
directory into the directory of the installed game. On Linux:

```sh
tar xzf nolfsrc-v0.0.4-alpha.tar.gz --strip-components=1 -C /path/to/installed/game
```

On Windows or a Mac, unpack the archive, then copy the files in its
directory into the folder of the installed game, and replace the files that
are there. Do not run the installer again: the release replaces all of our
files, and the files from your discs stay. Your saved games (`Save`) and
your settings stay too. Then use `sha256sum -c SHA256SUMS` to check the
directory.

Once the game is installed, `sha256sum -c SHA256SUMS` in its directory checks
every file of it (all but your settings, `autoexec.cfg`, which the game
rewrites).

## What you need

- **The two discs of _The Operative: No One Lives Forever_, Game of the Year
  Edition (Europe)**, as disc images. These are the images the installer
  expects (the redump dumps of the two discs):
  - Disc 1: `Operative, The - No One Lives Forever (Europe) (Disc 1) (Game of
    the Year Edition)`, redump ID 42823
  - Disc 2: `Operative, The - No One Lives Forever (USA, Europe) (Disc 2) (Game
    of the Year Edition)`, redump ID 42561

  An image can be a plain `.iso`, a raw `.bin` (or its `.cue`), or a `.zip`
  that holds them. A `.bin` or `.zip` is first
  converted to a temporary `.iso`, which needs about 0.6 GB of free space per
  disc; it is removed at the end. Other editions and other regions' discs
  are not supported: the installer checks each image's checksum.
- **On Linux:** Wine with 32-bit support, or Proton (Steam), and `python3`
  if your images are `.bin` or `.zip`.
- **On Windows:** nothing else. The game is a 32-bit Windows program.
- **On a Mac:** CrossOver, or another Wine for macOS, to run it. The
  installer needs nothing more: it is a Perl script, and every Mac has Perl.

## Linux

1. Unpack the archive:

   ```sh
   tar xzf nolfsrc-v0.0.3-alpha.tar.gz    # the version you downloaded
   cd nolfsrc-v0.0.3-alpha
   ```

   Each archive unpacks to a directory of its own name
   (`nolfsrc-debug-v0.0.3-alpha` for the debug one).

2. Install the game data from your disc images, in either order:

   ```sh
   ./linux-install.sh /path/to/disc1.zip /path/to/disc2.zip
   ```

   With no arguments it looks for the images in the game directory and the
   directory above it. You can run it again safely: files already in place
   are checked and kept, and your saves, settings, logs and screenshots are
   left alone.

3. Play:

   ```sh
   ./linux-run.sh
   ```

   This starts the game immediately using your saved settings. To open the
   launcher, run `wine NOLFLauncher.exe` with the same Wine prefix
   (`WINEPREFIX=~/.wine-nolf` by default). Its Display and Advanced buttons
   set the renderer, the resolution and the engine's options.

   The game uses its own Wine prefix, `~/.wine-nolf`, which is created on
   the first run, so your own prefix is left alone. Arguments go to the
   game: `./linux-run.sh ++windowed 1` starts it in a window whatever
   Options > Display says. `./linux-run.sh --help` says more.

Sound needs Wine's audio to work on your machine (`winecfg`, Audio tab). The
music needs nothing extra: the game directory has its own DirectMusic.

## Steam Deck and Proton

1. In Desktop Mode, unpack the archive and run `linux-install.sh` as above.
2. In Steam, use Games > Add a Non-Steam Game and pick the game directory's
   `NOLF.exe`.
3. In the shortcut's Properties > Compatibility, force a Proton version.

The controller works as an Xbox-style pad (see [Controller](#controller)).
No winetricks or Protontricks are needed.

## Windows

1. Unpack the archive into a new, empty folder (7-Zip and Windows 11's
   Explorer both open `.tar.gz`). To upgrade, copy the files in its folder
   over the installed game instead, and skip step 2 (see above).
2. Drop both disc images onto `windows-install.bat`, or put them in the game
   folder and double-click it.
3. Start `NOLF.exe` to play immediately. Open `NOLFLauncher.exe` to change
   launcher settings or use its Launch button.

Windows support has had less testing than Linux. The programs are not
signed, so SmartScreen may warn before the first start. If something goes
wrong, please report it.

## Mac (CrossOver)

The game is a Windows program, so on a Mac it runs in CrossOver (or another
Wine). Its data is installed in macOS itself, with `mac-install.command`.

1. Unpack the archive into a folder of its own: double-click it in Finder.
2. Put both disc images into the game folder, then double-click
   `mac-install.command`. It runs in a Terminal window and says when it is
   done.

   macOS may refuse to open it, as it was downloaded and is not signed. Then
   allow it in System Settings > Privacy & Security ("Open Anyway"), or run
   it in Terminal, which can also take the images from elsewhere:

   ```sh
   cd ~/Downloads/nolfsrc-v0.0.3-alpha    # the game folder
   ./mac-install.command /path/to/disc1.zip /path/to/disc2.zip
   ```

3. In CrossOver, make a new bottle (Windows 10), then use the bottle's Run
   Command, browse to the game folder's `NOLF.exe` and run it; "Save command
   as a launcher" keeps it for next time. The game starts immediately.
   Run `NOLFLauncher.exe` in the same bottle to open the launcher.

The game, its movies and its music need nothing installed in the bottle.
If the picture is wrong, try `opengl.ren` or `d3d7.ren` in Options >
Display. The Mac installer has been tested on Linux, which runs the same
Perl, but not on a Mac yet, and the game has not been tried in CrossOver
here: please report how it goes.

## First start

- **"The game's data is not installed".** nolfsrc does not include the
  game's data, and it does not download it. If you see this message, or the
  game ends at once in Steam's Game Mode, run the install script of your
  system first (see above), with the images of your own discs. The game
  also writes the message to `nolfsrc.log`, next to `NOLF.exe`.
- **Screen.** The game starts full screen, at a resolution that fits your
  screen. Choose the resolution and window mode in Options > Display (or the
  launcher's Display button). Window mode can be Full screen, Window or
  Borderless window, and the game starts as you last left it. Wide screens
  are supported.
- **Renderer.** The default renderer is `d3d9.ren` (Direct3D 9). If you see
  rendering problems, pick `opengl.ren` or `d3d7.ren` (the original DirectX 7
  renderer) in Options > Display. On Intel integrated graphics with
  `d3d7.ren`, turn on "Intel graphics fix" if the screen goes black
  underwater.
- **Frame rate.** Single player is limited to 240 frames a second by default.
  Options > Interface offers 60, 120, 144, 240 or no limit. Multiplayer always
  runs at 60.
- **Crouch.** To press Duck once to crouch and once more to stand, set Options
  > Game > "Toggle crouch" to Yes.

## Controller

An Xbox-style (XInput) controller works in the menus and in the game. That
is also what Steam Input makes of the Steam Deck's controls and of most other
pads.

- In the game, the left stick moves and the right stick looks; the triggers
  fire and zoom.
- In the menus, use the d-pad or a stick to move, A to choose and B to go
  back.
- Start opens the menu; A skips a cutscene.
- Options > Controls > Controller sets the look speed, inverted look and dead
  zones. Customize Controls binds the buttons like keys.

## Console and cheats

Press the key left of `1` (backquote), or Shift+Esc, to open the developer
console in single player. Type `Help` for the commands and `Cheats` for the
cheat codes.

- [`CONSOLE.md`](CONSOLE.md) lists every command and cheat.
- [`VARIABLES.md`](VARIABLES.md) lists the settings you can change there.

If you get stuck in the level geometry, `mpclip` lets you fly out.

## Where things are

| File | What |
|---|---|
| `autoexec.cfg` | Your settings and key bindings, rewritten when the game exits. Delete it to start from the defaults (`defaults.cfg`). |
| `Save/` | Saved games. |
| `nolfsrc.rez` | This project's archive: the game's code, built from source, the modern build's own new files (the jukebox's list, the seasonal main menus, the menus' fonts with their licences) and its changes to the game's own data (weapon and layout tables, a few textures). It loads after the game's own archives, so it overrides them. |
| `defaults.cfg`, `defctrls.cfg` | The default settings and controls. The modern build has its own (for example, the mouse wheel changes weapons); the archive includes them. |
| `nolfsrcps2.rez` | Only in a game you build with `make modern PS2=1`: the PlayStation 2 release's levels, made from your own PS2 disc. It loads after `nolfsrc.rez`, and before the mods in `Custom/`. |
| `Custom/` | Mods: a `.rez` archive here can be picked in the launcher's custom archives, and loads after `nolfsrc.rez`. Mods made for the NOLF Modernizer, such as the Thief mod (`ThiefV1.0.rez`), go here too. When a mod's archive holds the Modernizer's game code (`CShell.dll`, `CRes.dll`, `Object.lto`), the game runs the code in `nolfsrc.rez`, not the mod's. It reads only the texts in the mod's `CRes.dll`. |
| `launcher.ini` | The launcher's settings (its Advanced options, the custom archives to load, the command line), in the modern build; the original kept them in the Windows registry. |
| `nolfsrc.log` | The log, emptied each run. The debug build writes more to it than the release build. Attach it when you report a problem. |
| `NetHost.txt`, `nolfsrc-server.log` | The dedicated server's settings, and its log in the modern build (below). |

## Multiplayer

The internet server list uses the 333networks master server
(`master.333networks.com`) in place of GameSpy's, which is gone. The modern build
plays with retail 1.003 players and servers.

## A dedicated server

The game directory also has the game's stand-alone server, `NolfServ.exe`:
a server with no player of its own, that keeps hosting deathmatch or
H.A.R.M. vs UNITY games for others to join. Players join it from the
Multiplayer menu (on the internet list, or over a LAN), or start the game
with `+connect <address>:27888`.

- **Windows:** start `NolfServ.exe`. Its setup wizard asks for the
  session's name, the game type, the number of players, the port, the
  options and the worlds; Finish starts the server.
- **Linux:** `./linux-server.sh`. The first time it shows the same wizard;
  after that it starts straight away with the saved settings. Without a
  display (a server machine, a container) it runs under `xvfb-run`, a
  virtual display, which then needs to be installed (`xvfb`); the wizard
  then cannot be shown, so start it once on a desktop, or give the settings
  on the command line.

The settings are kept in `NetHost.txt` in the game directory. Each can also
be given on the command line as `-<setting> <value>`: `-NetSessionName`,
`-NetPort` (default 27888), `-NetMaxPlayers` (up to 16), `-NetGameType` (2
deathmatch, 1 H.A.R.M. vs UNITY), `-NetUsePassword` and `-NetPassword`, and
the game's options (`-NetEndFrags`, `-NetEndTime`, `-NetRunSpeed`, ...).
`-nowiz` starts without the wizard. For example:

```sh
./linux-server.sh -NetSessionName "My server" -NetMaxPlayers 8
```

The modern build adds to that:

- `-NetLevel <world>`, once per world, sets the deathmatch level list
  (`-NetCALevel` for H.A.R.M. vs UNITY), for example `-NetLevel
  'Worlds\Multi\DeathMatch\001THEPAD_DM'`;
- `-MasterServer <host>` names the master server the game is listed on
  (default `master.333networks.com`; `none` lists it nowhere), which the
  server's console shows when it starts;
- everything the console shows also goes to `nolfsrc-server.log`.

The server answers on UDP port 27888 (or the `-NetPort` you give it): let
it through the firewall for players on other machines. It runs until Stop
Server is clicked (or the process is ended). Players on your own network
need nothing more. For the internet's server list, forward that UDP port on
your router to the server: the server reports to the master server itself,
but each player's browser then asks the server for its details directly,
and joins on the same port.

Run headless (`--headless`, or with no display), `linux-server.sh` keeps a
Wine prefix of its own, `~/.wine-nolf-server`, so a game started on the same
machine is not tied to the server's invisible display.

In the legacy build, `-nowiz` is only read when another argument follows
it (a bug of the original server, which `linux-server.sh` works around).
