# Changelog

What the modern build changes from the retail game: _The Operative: No One
Lives Forever_, Game of the Year Edition, version 1.003.

The legacy build is the retail game rebuilt from source, unchanged, bugs
included; none of this applies to it. [`docs/MODERN.md`](docs/MODERN.md)
covers each change in detail, under its item number (M-P1-01 and so on).
[`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md) describes the retail bugs.

## Unreleased

Since the first public release:

- **Direct3D 9: the weapon is not drawn inside out.** On some graphics
  drivers (an AMD Radeon RX 7900 XT), `d3d9.ren` drew the player's weapon
  inside out: the hand over the gun, parts of the gun missing (issue #78).
- **A message when the game's data is not installed.** The game does not
  include the data of No One Lives Forever. Without it, the game asked for
  a disc or ended without a word. Now it says that the data is not
  installed and that the install script copies it from your discs, and it
  writes this to `nolfsrc.log` (issue #102). (M-P1-40)
- **FX.txt: no duplicate keys.** Two impact effects gave a key twice; the
  second line did nothing and is gone (issue #95). (M-P5-39)
- **No flag errors as characters enter and leave a level.** With
  `DebugLevel` set, the log had many `SetObjectUserFlags` and
  `SetObjectChangeFlags` errors at the start and end of each level
  (issue #97). They did no harm. (M-P5-38)
- **No empty lines in the console.** The Game of the Year mission put
  empty lines in the console (issue #99): the engine sent each of the
  server's console messages empty. They now arrive with their text, in the
  console only. With `DebugLevel` 2, each "Loading sprite" line also had
  an empty line after it (issue #100). (M-P5-37)
- **No drawing errors with a popup or a dialogue.** With an intelligence
  item's popup or a dialogue with choices open, the log got three drawing
  errors each frame (issue #89). (M-P5-36)
- **One log file: `nolfsrc.log`.** The log was `modern.log`; the debug
  build also wrote `nolfsrc.log`. Now all builds write to `nolfsrc.log`,
  and the debug build writes more to it. The dedicated server's log is
  `nolfsrc-server.log`. (M-P2-19)
- **Startup timings in `nolfsrc.log`.** The log now says how long each
  step of the start takes, from the start of the game to the first movie:
  the resource files, the renderer, the music, the sound and so on. If the
  game is slow to start (issue #91), attach `nolfsrc.log` to the report.
  (M-P2-18)
- **The torch and the lighter are no longer blindingly bright.** The torch
  made what it lit flat white; its light is now half as strong, and the
  lit surfaces keep their texture. With the default renderer, the lit
  lighter put an orange haze and a column of light over half of the view
  (issue #107); now it looks as in the original. (M-P5-35)
- **Back and Continue: a click on the arrow works.** In the menus, the
  mouse had to be exactly on the word "Back" (or "OK", "Continue", "Next");
  the arrow behind it did nothing (issue #60). Now the arrow and the word
  are one item. The arrow keeps its original shape and look (half-
  transparent white, white when selected), and is drawn sharp at every
  resolution instead of as a scaled 3D sprite. (M-P3-29)
- **Sharp check boxes.** The check boxes and check marks of the menus (the
  mission list, the objectives, the equipment selection pages) and of the
  objectives in play are drawn smooth at every resolution, in their
  original look, instead of as small pictures made larger. (M-P3-31)
- **Smooth weapon hotkey icons.** The weapon pictures at the right edge of
  the screen are made larger with smooth (bilinear) filtering, not as
  blocky pixels. (M-P3-32)
- **Sharp scroll and slider arrows.** The up and down arrows of long pages
  and lists (Configure controls, Select mission and others) are drawn
  smooth at every resolution. The sliders' arrows (Sound, Game options and
  others) are drawn smooth too, and are now the size of the page's text
  and bars, no longer tiny. (M-P3-33)
- **Cate on the Single player page.** It has the main menu's background, so
  it now has the main menu's Cate too (the seasonal one when the main menu
  has her). Her animation goes on from one page to the other, without a
  jump. (M-P3-30)
- **Subtitles and mission text in the picture, at a size to read.** The
  subtitles and the typed mission text ("Meanwhile...") were placed across
  the whole width of a wide screen: the mission text at the screen's left
  edge, beside a 4:3 cinematic, and a subtitle in one long, low line of
  small text. They are now in the middle 4:3 area, at least at the size of
  the original at 640x480 (larger with a larger HUD size), and a long
  subtitle scrolls again, as in the original. (M-P3-23)
- **Intelligence items: text under the item, larger item.** The text of an
  intelligence item was at the left of a wide screen, small, while the
  item turns in the middle. The text is now under the item, at the size of
  the subtitles, and the item is shown 1.5 times larger. (M-P3-23)
- **Weapon icons clear of the ammo count.** With the large weapon icons at
  a large HUD size, the last icon was on the ammo count. The icons now stay
  above it, and get a little smaller if they must. (M-P3-12)
- **The "Sound filters" option works.** This option in Performance options
  puts an echo on the sounds in tunnels, caves and small rooms, and muffles
  the sounds under water. The modern build did nothing with it, because the
  filters were in the retail Miles plugins (`.flt`), which it does not load.
  We decompiled the 19 filters, and the build has its own, in `filters/`. It
  loads no other plugins, thus retail or changed ones in the game directory
  have no effect. The option is off by default, as in retail. The game also
  gave the under-water filter a name that Miles did not know, thus retail
  muffled those sounds more than the game's data asks for; that is fixed.
  Five of the filters used only the left channel, thus a sound that was fully
  on the right was silent; that is fixed too. The legacy build has our
  filters too, in place of the retail files. (M-P1-39)
- **No crash at startup over a retail install.** Recent nightlies crashed
  at startup on Windows when the game directory still had the retail Miles
  plugins (`Mp3dec.asi`, `Mss*.m3d`, `Mss*.flt`): OpenMiles used more stack
  to load them than the game has. The game now ignores these files. (an
  OpenMiles fix)
- **Fewer errors in the debug log.** The game code removed animation
  trackers that it had not added, read the reputation in the summary file
  as the wrong type, and linked objects that did not exist. Each of these
  wrote an error to `error.log` with debug logging on (issues #92, #93,
  #94). Nothing else changes in the game. (M-P5-34)
- **The settings of the retail `autoexec.cfg`.** A retail install starts
  with the disc's `autoexec.cfg`, which sets 68 more variables than
  `defaults.cfg`. A modern install started from `defaults.cfg`, and did
  not get them. Thus the multiplayer taunt keys did nothing, the crosshair
  was white and not yellow, model shadows were too dark, and the water
  did not move. The modern `defaults.cfg` now has these variables (all but
  the ones for one computer or for the performance level). An older
  config gets the ones that it does not have, once. (M-P1-38)
- **The player status page shows "Found N of M items." during a
  mission.** Before, the page (the Score key, Tab) showed only the number
  of intelligence items that the player found; the total was only in the
  mission summary at the end (issue #85). Now the page shows the same
  "Found N of M items." line as the summary, and a second line with the
  items of the current area. The game counts the items of an area when the
  player first enters it, so in the first play of a mission the page shows
  the mission total only after the player has entered each area of the
  mission. Until then it shows "Found N items." as before. (M-P3-28)
- **Cate moves again in the main menu after a game.** When the player
  went back to the main menu from a game (the Escape menu, then Main
  menu), Cate stood still (issue #84). The game is paused in the menus,
  and a change for characters after a pause (M-P1-36) also stopped the
  menu's own models. Now it stops only the characters and objects of the
  game world. (M-P1-36)
- **Fixes for some crashes and incorrect values in the game code.**
  StenApp gave a list of these bugs (issue #77). Now: a plasma surface
  (PolyGrid) that is wider than it is high does not write past its memory;
  the team summary of a multiplayer game does not use an incorrect value
  when no player is on a team; an AI that has no switch to operate attacks
  without an incorrect command; an explosion in the air does not make
  bubbles; a turning object with light animations shows the correct light
  at angle 0; and some other code paths do not use a null pointer or an
  unset value. (M-P5-27)
- **No missing-file errors for the bare hands.** With `DebugLevel 1`,
  `error.log` showed five `CacheFile returned LT_NOTFOUND` errors when the
  player got the bare hands (at the start of a new game): one for `Hands`
  and one each for four sounds of the bare hands (dry fire, reload, select
  and deselect). The game data names these sounds, but they
  are not in the game. Now the data does not name them, and the game does
  not look for a file called `Hands`. The bare hands sound and look the
  same as before. (M-P5-28)
- **The level caption fades in a dialogue.** At the start of a level the
  game types the time and the location, then fades the text. When a
  question with a list of answers came while the text showed, the text
  stopped and stayed on the screen until the answer. In M01S01 this
  occurred when the player skipped the opening cinematic (issue #83). Now
  the text fades and goes as usual while the question shows. (M-P5-31)
- **No `GetAttachmentObjects` error in each frame.** With `DebugLevel 1`
  or more, `error.log` got `ClientCommonLT::GetAttachmentObjects returned
  73` one or more times in each frame while the player had the bare hands
  (issue #79). The bare hands have no model in the player's hand, thus the
  server does not send this model to the client, and the client did not
  find it. The client skipped it correctly, but it reported an error each
  time. Now it does not report this usual condition. The game does not
  change. (M-P0-09)
- **Field of view in the options.** The field of view could only be
  changed in the console (`FovX`, `FovY`). Now Display options has a
  "Field of view" slider, from 60 to 120 degrees (90 by default, as in
  the original game). The value is the angle across a 4:3 screen; a wider
  screen sees more at the sides. It is saved and applies when you leave
  the menu. Also, with a field of view other than 90 at the start, the
  sunglasses, scuba mask and space suit views had the wrong size; now
  they fit. (M-P1-37)
- **Screenshot format.** F8 saves the screenshot as a BMP file, as
  before. To save a PNG file, which is smaller and also lossless, set
  `ScreenshotFormat png` in the console; `ScreenshotFormat bmp` sets BMP
  again. The files are `Screenshot0.png`, `Screenshot1.png` and so on, in
  the game directory as before, with each renderer. The numbers do not
  start again when the format changes. Also, the BMP files of the
  Direct3D 7 renderer were not correct at some widths (1366, say); now
  they are. (M-P0-08. Refs issue #75)
- **Characters that a cinematic moves into a shot do not fall.** When a
  level script moved a character to a point, the game put the character
  at the height of the point, and moved it to the floor a moment later.
  Thus the character could fall or rise a small distance as it came into
  the shot: for example the waiter in the first restaurant scene, with
  Bruno and Cate at the table. Now the character is on the floor
  immediately. (M-P5-26)
- **No-clip ends at a level change.** After the no-clip cheat (`mpclip`),
  the next level or a loaded game gave a player who flew but did not go
  through walls, and the next `mpclip` did nothing. Now no-clip goes off
  when a level or a saved game loads. (M-P2-17)
- **A character's restarted animation restarts.** When a level script
  started again the animation that a character was playing, the game
  world restarted it, but your computer did not. The character then
  stopped at the end of the animation and stood still until the next
  one: for example Cate at the table in the first restaurant scene, for
  about 5 seconds. Now the animation starts again on your computer too.
  This also works for players with the retail game on a server of this
  build. (M-P6-17)
- **Characters stay in step after a pause.** When the game paused (the
  console, the menus or the Pause key), the characters continued their
  animation on your computer, but the game world stopped. After the
  return, a character could stay frozen at the end of an animation, or
  be out of step, until the next animation started. With the console
  open in a cinematic, you saw the characters move and then stop. Now
  the characters stop with the game and continue from the same point.
  (M-P1-36)
- **Clear a control with the mouse or the controller.** In Customize
  controls, only the Delete key cleared the controls of an action. Now a
  right-click on an action, or the controller's X, also clears them. The
  help text tells how. Also, after a controller button was bound, the next
  mouse click did nothing; now it works. (M-P7-11)
- **High detail by default.** The game started at the Average performance
  level. Average turns off the mirrors, the environment maps on the world
  and trilinear filtering, makes fewer impact and debris effects, and
  draws the effect, prop, character, weapon and sky textures at half
  size. Now a new install starts at High, with all textures at full size.
  The modern High does not turn on triple buffering. In the launcher's
  first-run dialog, "Select High Detail" is the default button. A config
  of an earlier modern build at Low or Average goes to High once; a config
  with changed settings ("Customized") stays as it is. To select a lower
  level, use Options, Performance. (M-P1-35)
- **The game keeps running in the background.** In a window or a
  borderless window, the game stopped when another window got the focus
  (Alt+Tab, or a click on another window): the picture stopped, some
  sounds continued, and on return the screen was black for a short time.
  Now, in a window or a borderless window, the game keeps running and
  drawing while it does not have the focus, and the return is immediate.
  While another window has the focus, the game ignores the keyboard, the
  mouse and the controller, and the cursor is free and visible. Full
  screen stops as before. To stop the game in a window too, set
  `PauseWhenUnfocused 1` in the console. (M-P1-34. Refs issue #70)
- **Mirrors work with the Direct3D 9 and OpenGL renderers.** With
  `d3d9.ren` (the default) or `opengl.ren`, a mirror showed only a grey
  surface, whatever the "Mirrors" option. Now these renderers draw mirrors
  as `d3d.ren` does: you see the room and yourself in the washroom mirrors,
  the bar's mirror and a puddle. Turn on "Mirrors" in Advanced Display
  options (at 32 bits). The renderers also clip the reflection at the
  mirror's plane. (M-P0-07. Refs issue #71)
- **The music after a load or the jukebox.** The music stops before a
  level or a saved game loads, and when you leave the jukebox. When it
  started again at the same intensity as before the stop, the game
  refused the request, and the music stayed silent until the next change
  of mood. This occurred with the Game of the Year theme. Now the music
  starts again. (refs issue #68)
- **A load keeps the music of the save.** Each mood has a list of
  pieces, and the game picks one at random when the mood changes. A load
  picked again, thus each load of the same save could play a different
  piece. Now a load plays the piece of the save when it is in the list
  of the mood. (refs issue #68)
- **X on a controller closes a popup again.** When you picked up an
  intelligence item with a controller, X (Activate) did not close its
  text, and B closed it but also made you crouch. Now X, A, B and Start
  close a popup. The popup closes when you release the button, so the
  button does not also activate, jump or crouch in the game. The keyboard's
  Activate key and the right mouse button also close a popup on release
  now. (M-P5-17, M-P7-10. Refs issue #63)
- **"Press any key to continue." after loading.** On a computer of
  today a level loads in one or two seconds, and the loading screen
  went away before you could read the mission's name. Now, after a new
  level of a mission loads, the loading screen stays with "Press any key
  to continue.", as in No One Lives Forever 2 and Contract J.A.C.K. A key,
  the left mouse button or a controller button continues. The game does
  not run while the prompt waits. A saved game, a custom level and
  multiplayer do not wait. To turn the prompt off, set `LoadScreenWait 0`
  in the console. (issue #66)
- **No more two threads in the renderer at the same time.** While a
  level loads, the loading screen draws from a thread of its own, and
  the main thread also uses the renderer to load textures. The
  `d3d9.ren` and `opengl.ren` renderers did not stop the two threads from
  using the renderer and the Direct3D device at the same time, which can
  give bad data to the graphics driver. This is a possible cause of the
  hard freezes in play that were reported with an NVIDIA driver. Now
  the renderers let one thread in at a time. `d3d9.ren` also refuses or
  clips some rectangles that are partly outside a texture or the screen.
  (issue #50)
- **Better crash reports for a crash at a bad address.** When the game
  crashes at an address that is in no module (for example, a call through
  a bad function pointer or vtable), the debug build's crash report in
  `nolfsrc.log` had no backtrace. Now the report also gives the kind of
  access, the thread, the registers, and the code addresses on the stack,
  the first of which is usually the caller. This is for the crash at
  level load that was reported with the crash address `0x8b000000`.
  Our tests did not cause that crash. (issue #50)
- **The console text stays inside the console's frame.** The console
  background has an orange frame, which gets wider at higher resolutions
  (13 pixels at 1600x1200). The text started at 8 pixels from the left of
  the screen, so at high resolutions it was on the frame, and the top and
  bottom lines were on the frame too. Now the text starts inside the frame
  at all resolutions. (issue #61)
- **No more empty files in the temp folder.** At each start the game left
  one empty file, `cre<hex>.tmp`, in the Windows temp folder. Now it
  deletes that file.
- **The mouse buttons keep their bindings.** The default controls named
  the mouse buttons by the names that Windows gives them ("Button 0" and
  so on). Where Windows or the mouse driver gives other names, the mouse
  buttons did nothing, and the game removed their bindings from
  `autoexec.cfg`. Also, when a button's name has a letter such as "ó",
  a binding made in Customize Controls did nothing. Now the buttons have
  fixed names (`##button0` and so on), a binding finds its button by any
  of its names, and such letters do not stop a binding. A config that has
  no mouse button bound gets the default mouse buttons again. (issue #59)
- **No more "Couldn't play sound ''" errors in the console.** Some level
  objects, and some characters, have no sound for an event, and the game
  reported an error each time it played that nothing. Now it plays nothing
  without an error. A sound file that is missing is still reported.
  (issue #64)
- **The tunnel fans in M05S04 make a sound.** The level data names
  their sound `Snd\Amb|tunnelfan2.wav`, with `|` in place of `\`. Thus
  the fans were silent, and the console showed "Couldn't play sound" two
  times when the level started. Now the game reads `|` in a sound name as
  `\`, and the fans play `tunnelfan2.wav`. (related to issue #64)
- **No "Couldn't play sound" errors for text-only dialogue.** Some
  dialogue lines have text but no voice: Cate's choices and silent
  replies (". . .", "(Question one.)", "(Torture him.)" and others), and
  the weapon names of the weapon menu in the training levels. The game
  tried to play a voice file for each, and the console showed
  `Couldn't play sound 'Voice\9017.wav'` and so on. Now the game plays no
  voice file for these lines. The text shows as before. A voice file that
  is missing for any other line is still reported. (refs issue #65)
- **The music error gives the file.** Twelve levels (among them T01S03,
  T03S01, M08S02, M11S02, and some multiplayer maps) use a music theme,
  `Music\UrbanSpy`, that is not in any release of the game. These levels
  have no level music, and the console showed "Unable to read control
  file" with no file name. Now the error gives the path of the file. The
  levels still have no level music, as in retail: there is no theme to
  restore.
- **No default key for the crosshair toggle.** X turned the crosshair off,
  and a player who pushed it by accident lost the crosshair with no clue
  why. The toggle has no key now; you can bind one in Customize Controls.
  An existing config loses X only if X still has its old default. (issue
  #67)
- **The game's code and our data are in archives, not `custom/`.**
  `nolfsrc.rez` holds the game code built from source, the modern build's
  new files and its changes to the game's own data. It loads after the
  game's own archives, and a mod's (the launcher's custom archives,
  `Custom\*.rez`) after it, so a mod can override ours.
- **Mods made for the Modernizer**, such as the Thief mod
  (`ThiefV1.0.rez`): add the mod's `.rez` to the launcher's custom rez
  files and play, with nothing to patch. The game keeps its own DLLs, those
  in `nolfsrc.rez`, when a mod brings the Modernizer's (which do not run on
  this engine), takes the mod's texts where the game has none, reads the
  Modernizer's jukebox file and opens the mod's safes with its safe
  cracker. With the Thief mod: "Nine years ago..." on its levels' loading
  screens, its intelligence items in the gallery, saves in the Baron's
  mansion that the mod splits in two, the PS2 soundtrack (Sound options:
  "PS2 soundtrack", and a theme in the jukebox), and young Cate on the main
  menu from midnight to six. Without a mod nothing changes.
- **No more being shot during the mission-failed screen.** When a level
  fails the mission by script, the guards could go on shooting behind the
  screen, and the player's death replaced the failure's message with "You
  were killed".
- **Other players move smoothly online.** Positions went to the server 7
  times a second and back 6 times a second (2001's modem settings), so other
  players skipped about; both are 30 now, and an existing config is raised
  to 30 once.
- **The launcher's sound can be switched off**: Advanced options, "Disable
  launcher sound". It still plays by default. (issue #47)
- **The launcher keeps its settings in a file**, `launcher.ini` in the game
  directory, not the Windows registry, which under Wine and Proton is lost
  with the prefix. (issue #46; settings saved before are not carried over)
- **Multiplayer at any frame rate.** A multiplayer game was held at 60
  frames a second, so that faster machines did not fire faster; that was
  put right for single player, and multiplayer now follows the same frame
  rate limit (Interface options). Measured on a dedicated server: the same
  rate of fire at 60 and at 140 frames a second, every shot accepted.
- **A headless Linux server no longer breaks the game on the same
  machine.** `linux-server.sh --headless` (or run with no display) shared
  the game's Wine prefix, whose desktop then lived on the server's
  invisible display; the game, started afterwards, crashed as soon as it
  confined the mouse (on joining a game, say). The headless server now
  keeps its own prefix, `~/.wine-nolf-server`.
- **No more getting stuck on Rescue Attempt's bridges.** Walking anywhere
  but down the middle, the player could stick against the railings and
  not move on. The engine's physics has only ever run at the reduced
  floating-point precision the original renderer set every frame; the
  modern renderers left the processor at full precision, and the
  collision tests came out differently. They now set it as the original
  did. (issue #43)
- **The PlayStation 2 release's extra levels**, for a build from source
  with your own PS2 disc image (`make modern PS2=1`; no public archive
  yet). Young Cate's three "Nine years ago" flashbacks, as a thief in
  London and Scotland, play inside missions 3, 5 and 13 as on the PS2,
  with the lock pick and safe cracker; "A Man of Influence" gets the
  Baron's secret training rooms under his courtyard. Interface options
  can also put young Cate on the main menu, or any of the menu's other
  Cates. The levels draw with the PS2's own textures. With the Thief mod
  installed as well, the mod's versions of the same levels take their
  place. ([`docs/MODERN.md`](docs/MODERN.md), P8)
- **Sound effects at retail loudness.** OpenMiles played most sounds
  1.5-3 dB louder than Miles 6.0i (its volume curve was approximated, and
  it did not round as Miles does); its volume, master volume and pan now
  match the retail DLL within 0.01 dB, measured. (an OpenMiles fix,
  issue #31)
- **An installer for the Mac**, `mac-install.command`, to play the game
  with CrossOver or another Wine. Double-click it with the disc images in
  the game folder; it needs only the Perl every Mac has, and checks the
  folder, the images and every file it writes as the other installers do.
  Not yet tried on a Mac ([`docs/INSTALL.md`](docs/INSTALL.md), "Mac").
- **No stutter at the top of a ramp, or up a ridge of terrain.** The
  engine stepped the player up onto a slope carried on past its edge, in
  mid-air and backwards, over and over; retail does it too. (M-P5-20)
- **The crane in A Tenuous Lead no longer drills.** OpenMiles put the loop
  of a compressed (IMA ADPCM) sound in the wrong place, so the crane outside
  the warehouse repeated a 66 ms scrap of its sound while it moved; it now
  loops where Miles does. (an OpenMiles fix, issue #31)
- **Cleaner sound effects, brighter dialogue than retail.** OpenMiles
  resampled each sound without a low-pass filter, which added a faint
  mirror image of most effects at 11-22 kHz; it now filters it out. Retail
  Miles avoided it by mixing at 22050 Hz, which also cut the dialogue off
  at 10 kHz; the modern build keeps it to 14 kHz. (an OpenMiles fix)
- **Left and right move between the buttons along a menu page's bottom**
  (Back, Start mission, ...), with a controller's d-pad or stick and with
  the arrow keys; before, only up and down reached them. (M-P7-05, issue #27)
- **X on a controller closes a popup** (the text of a picked-up item), as
  the key bound to Activate does: X is the controller's Activate. (M-P5-17,
  issue #28)
- **The briefing room's Union Jack the right way round.** Every UNITY HQ
  level maps the flag mirrored, so it showed inverted; the modern build
  installs the texture mirrored, which turns it back. (M-P4-13, issue #26)
- **Antialiasing on Intel Arc**: menu and HUD text no longer comes out as
  hollow outlines with `d3d9.ren` or `opengl.ren` and Antialiasing on.
- **Models are drawn as `d3d.ren` draws them** with `d3d9.ren` and
  `opengl.ren`: back faces culled, and chrome (bottles, glasses) no longer
  see-through.
- **The hardware cursor shows when a menu opens** during play, without an
  alt-tab.
- **The dedicated server, `NolfServ.exe`**, is built from source and in the
  game directory of every build; `linux-server.sh` runs it with Wine,
  without a display if need be ([`docs/INSTALL.md`](docs/INSTALL.md), "A
  dedicated server"). In the modern build it logs to `nolfsrc-server.log`,
  starts unattended from its command line, shows its master server, and has
  four retail bugs fixed. (M-P6-11 to M-P6-14)
- **Crouch toggle.** Game options > "Toggle crouch": one press of Duck
  crouches, the next stands. It works with the keyboard, mouse and
  controller, and in multiplayer. (M-P5-19)
- **Each weapon keeps its ammo.** Switching back to a weapon loads the ammo
  you last used in it, while you have some, instead of always the "best".
  (M-P5-18)
- **Popups close with Activate or the right mouse button**, not only with
  Escape. (M-P5-17)
- **The sunglasses' zoom on wide screens** blacks out the sides, as the
  weapon scopes do. (M-P3-21)
- **Shift+Esc opens the console**, whatever your keyboard layout. (M-P2-15)
- **Frame-rate limit choices:** 60, 120, 144, 240 (the default) or none, in
  Interface options. (M-P1-25)
- **One way to start the game on Linux: `linux-run.sh` opens the launcher**,
  `NOLF.exe`, as the game starts on Windows and Steam. It replaces both the
  old `linux-run.sh`, which skipped the launcher, and `linux-run-launcher.sh`.
  It no longer forces a window: the game starts as Options > Display last
  left it (`./linux-run.sh ++windowed 1` still forces one). The archives no
  longer carry a `nolfcmds.txt`: the launcher writes its own on every Launch.
- **The installers refuse a release copied over another installation.**
  Each archive carries a `SHA256SUMS` of every file of the release and every
  file the installer writes; `linux-install.sh` and `windows-install.bat`
  check the directory against it first, and stop if a file is missing,
  changed or not part of the release.
- **Menu text in TrueType fonts.** In English the menus' text is drawn from
  TrueType fonts, made at the size the screen needs, so it is crisp instead
  of a scaled-up bitmap, at the size and width of the original text. As in
  the original, the menus have three looks: menu items, Back and Continue
  are in AdLib, the original's own face (a freeware AdLib by A. Carr); the
  page titles are in Anton, a free font near to the original's; lists,
  option values, the Display options and Jukebox pages and the help line are
  in Noto Sans Mono (bold); the in-game dialogue and its choices are in
  AdLib at the HUD's size. The in-game text (subtitles, messages, the typed
  mission text, objectives, multiplayer scores) is in Liberation Sans Bold,
  near to the original's plain bold face, at the HUD's size; the weapon and
  ammo choosers and the sunglasses' mode are in Liberation Serif Bold, near
  to the original's bold serif. The health, armour and ammo counts are in
  Liberation Sans Bold too, as are the weapon hotkey numbers, at the HUD's
  size (with the bitmap fonts, the original digits grow with the HUD now as
  well). The fonts are in `nolfsrc.rez`, Anton, Noto Sans Mono and
  Liberation Sans and Serif with their licences (SIL Open Font License).
  `TrueTypeFonts 0` brings the bitmap fonts back. (M-P3-24)
- **The developer console in Noto Sans Mono**, a monospaced font sized for
  the screen, instead of the menus' small font. (M-P3-25)
- **Menu text grows with the screen.** The menus' text was the same size at
  every resolution, so on a large screen it was small inside a full-screen
  menu (and half that again at 4K); it is now drawn at the menu page's
  scale, as on a 640x480 screen, and check boxes beside it with it; Display
  options' values line up. Message boxes follow, at the size the page has;
  the field of view slider, Weapon hotkeys and the multiplayer setup pages
  line their values up too. In play, the messages at the top left, the text
  typed over cutscenes, subtitles, the objectives and the weapon icons'
  numbers grow with the HUD (its size setting is on the Interface page), and
  a countdown timer is no longer cut off at the top of the screen. The
  Options and Display options items sit in the middle of their green box,
  and the Interface page has a box that fits its options. The weapon and
  ammo choosers (icons, frame and names) and the in-game dialogue with its
  choices grow with the HUD too, the scroll arrows of long lists grow with
  the menus, and "Intelligence gallery" is on two lines, as it is too wide
  for its box; the gallery's mission list is in the middle of its own box.
  The equipment selection pages work at every resolution: their slots no
  longer push the list of weapons and gadgets out of its box (at 4K it
  showed none), and their check marks grow with the text. (M-P3-23)
- **Black side bars beside the menus** on wide screens, instead of the
  menus' green: the main menu and the other menu pages, the splash, pause,
  failure and loading screens. (M-P3-22)
- **The intro movies keep their shape** on wide screens, with black bars,
  instead of being stretched; the Sierra logo, a 2:1 movie, is no longer
  squeezed on a 4:3 screen either. (M-P1-27)
- **Ultra texture detail.** Performance > Display > Texture resolution has
  an Ultra preset above High, which puts every slider at its top: the 357
  textures that High draws at half size (character heads, skyboxes, some
  props) are drawn at full size. (M-P1-26)
- **The Friday and Christmas main menus' Cate moves again, in her own
  outfits**: the casual and winter Cates are the NOLF Modernizer's menu
  models, not the in-game ones, which stood still. (M-P3-11)
- **DirectInput no longer enumerates every device at startup**: only the
  keyboard and mouse are opened, as the controller is read through XInput.
  A Windows 11 startup crash was inside that enumeration. (M-P7-09)
- **Climbing out of water at high frame rates** works again (near the end of
  Morocco you could not get out). (M-P1-23)
- **32-bit textures by default.** (M-P1-24)
- **Water surfaces fill their pools** with `d3d9.ren` and `opengl.ren`; they
  stopped half a wave cell short of every edge (the UNITY fountain).
- **The Intel graphics fix** applies only with `d3d7.ren`, the one renderer
  it is needed for. (M-P1-10)
- **`SetPos` and `GetPos`** console commands. (M-P2-14)
- **Documentation:** [`docs/INSTALL.md`](docs/INSTALL.md),
  [`docs/CONSOLE.md`](docs/CONSOLE.md) and
  [`docs/VARIABLES.md`](docs/VARIABLES.md).

## The modern build, compared with retail

### Graphics and display

- **Wide screens.** Every resolution of at least 640x480 is offered,
  including wide ones, in the game and in the launcher. The field of view
  widens with the screen instead of being cropped (Hor+), and the player's
  weapon keeps its shape. (M-P0-01, M-P1-07, M-P1-14)
- **Window mode:** full screen, a window, or a borderless window at the
  desktop's resolution, in Display options. (M-P1-06, M-P1-22)
- **New renderers.** `d3d9.ren` (Direct3D 9), the default, and `opengl.ren`
  (OpenGL). The original DirectX 7 renderer, with fixes, ships as `d3d7.ren`.
  (M-P0-04, M-P0-05)
- **Antialiasing** (2x, 4x or 8x multisampling) with `d3d9.ren` and
  `opengl.ren`; `VSync` too. (M-P1-18)
- **Texture filtering:** none, bilinear, trilinear, or 2x to 16x anisotropic.
  (M-P1-09)
- **32-bit textures** by default. (M-P1-24)
- **Ultra texture detail**, every texture at its full size. (M-P1-26)
- **Movies keep their shape**, with black bars, on any screen. (M-P1-27)
- **Intel graphics fix** for a black screen underwater and missing screen
  tints with `d3d7.ren`. (M-P1-10)
- **Menus and the HUD at any resolution.** The menus keep their 4:3 layout,
  centred, with black bars at the sides (M-P3-22). The HUD scales with the
  screen (Interface options: HUD size). This covers the splash, loading and
  failure screens, the multiplayer menus, the password dialog, the space-suit
  helmet, the weapon and ammo chooser (which now also shows the previous and
  next weapons), and the main menu's version text. (P3)
- **Cinematics** can be limited to 4:3 with side bars. (M-P3-08)
- **Model shadows** are no longer switched off for good by the first
  cinematic or a loaded game. (M-P5-14)
- **Fonts** draw without black boxes. (M-P3-19)
- **Main menu:** the original or the Game of the Year art, and a winter Cate
  at Christmas and a casual one on Fridays (`NoFunMenus 1` turns these off).
  (M-P3-10, M-P3-11)
- **A frame-rate counter** (Interface options). (M-P3-14)
- **Safer start-up:** a failed screen mode falls back to 800x600x32 rather than
  640x480x16, and the settings that made text draw in black boxes are put
  right. (M-P1-08)

### Frame rate and timing

- **High frame rates.** The game runs at up to 240 frames a second by
  default (60, 120, 144, 240 or unlimited), in single player and
  multiplayer; weapons fire at the same rate at any of them. (M-P1-01,
  M-P1-02, M-P1-23, M-P1-25, M-P6-15)
- **The game keeps real time at any frame rate.** In retail, above 100
  frames a second the world ran fast. Animations, physics, particle systems,
  vehicles, and climbing out of water now behave the same at any rate.
  (M-P1-23)
- **A high-resolution clock**, and **faster loading** (the loading screen
  slept 100 ms between frames). (M-P1-05, M-P1-11)
- **Faster 2D drawing** in the menus, scopes and letterbox bars, and on-screen
  messages. (M-P0-03, M-P3-16)

### Controls

- **Raw mouse input:** smooth mouse look with no stutter. "Legacy mouse look"
  in Mouse options brings the retail one back. (M-P1-03, M-P1-04)
- **Crouch toggle** (Game options). (M-P5-19)
- **Quick weapon switch:** next and previous weapon switch at once (Game
  options). (M-P5-12)
- **Step zoom:** one key steps through the zoom levels and back out.
  (M-P5-13)
- **Each weapon keeps its ammo.** (M-P5-18)
- **New default controls:** the mouse wheel switches weapons, the middle
  button steps the zoom, and backquote opens the console. (M-P4-06)
- **Popups close with Activate or the right mouse button.** (M-P5-17)

### Controller

- **Xbox-style (XInput) controllers**, including the Steam Deck's controls
  through Steam Input. They work in the game and in the menus, and are
  rebindable like keys. (P7)
- Analog look and movement, with a speed setting, inverted look and dead
  zones in Options > Controls > Controller. (M-P7-03, M-P7-04, M-P7-06)
- The menus follow the d-pad, A and B; Start opens the menu; A skips
  cutscenes. (M-P7-05)
- DirectInput joysticks are no longer used, and DirectInput no longer
  enumerates the machine's devices at startup (M-P7-09).

### Console and cheats

- **A developer console** (backquote or Shift+Esc, single player). `Help`
  lists the commands. Engine and server commands work in it, and so do cheat
  codes. (P2) See [`docs/CONSOLE.md`](docs/CONSOLE.md).
- **`Cheats`** lists the cheat codes. Six cheats the retail build left out
  work again: `mpclip` (fly through walls, also the way out of a stuck spot),
  `mpteleport`, `mphookmeup`, `mpboyisuck`, `mpbeenthere` and `mpwhoami`.
  (M-P2-09)
- **`SetPos` and `GetPos`.** (M-P2-14)
- **Big head mode** (`BigHeadMode`) and **trigger volumes**
  (`DisplayTriggers`). (M-P2-10, M-P2-11)
- **A log file**, `nolfsrc.log`. (M-P2-07, M-P2-19)
- **Speed-run helpers:** the mission, level and loading state at fixed
  addresses, for timers. (M-P2-12)

### Sound, music and movies

- **No proprietary middleware.** Miles is replaced by OpenMiles and Bink by
  our own FFmpeg-based player; the intro movies play.
- **Music plays out of the box** on Wine, Proton and the Steam Deck: the game
  directory carries Microsoft's DirectMusic. (M-P4-12)
- **A jukebox** in Options plays any of the game's music themes at any
  intensity. (M-P4-02)

### Game content

- The **Game of the Year** content's text is complete. (M-P4-08)
- A **second cosmonaut style** for multiplayer, and fixed character
  selections. (M-P4-04)
- The skydiving SMG has a name of its own. (M-P4-07)
- **The internet server list uses 333networks** (`master.333networks.com`).
  OpenSpy, the master server before, closed in December 2026. A config
  that still names `master.openspy.net` gets the new one. (M-P6-02)

### Multiplayer

- **The internet server list works again**, through 333networks' master server
  (`MasterServer`). (M-P6-02)
- **Server passwords are checked by the server.** Retail sent the password to
  anyone who asked. (M-P6-10)
- **Names and chat with `%` in them** can no longer crash clients and servers
  (a published LithTech format-string vulnerability). (M-P6-01)
- **Rejoining after a level-change timeout**, and a log of join attempts.
  (M-P6-05, M-P6-06)
- The server list shows compatible servers by default. (M-P6-03)
- The modern build plays with retail 1.003 players and servers. (M-P6-04)
- **The dedicated server** (`NolfServ.exe`, `linux-server.sh`):
  - logs its console to `nolfsrc-server.log`; (M-P6-11)
  - starts without its setup wizard with `-nowiz` wherever that is on the
    command line, and takes the level list as `-NetLevel <world>` (or
    `-NetCALevel`) once per world; (M-P6-12)
  - says which master server it reports to, set with `-MasterServer`;
    (M-P6-13)
  - no longer prints console text as a format (a `%` in a player's name),
    overruns its console buffer on a long line, writes past the game's
    option table, or leaks a find handle. (M-P6-14)

### Launcher and installation

- **Installers** for Linux (including the Steam Deck) and Windows copy the
  game's data from your own disc images and check every file. See
  [`docs/INSTALL.md`](docs/INSTALL.md).
- **The launcher starts the game on modern Windows**, and says why when it
  cannot. (M-P1-19)
- **No disc check**, and the Game of the Year archives are found without the
  original installer. A fresh install picks the screen's resolution
  (1280x800 on a Steam Deck). (M-P1-15, M-P1-16, M-P1-17)
- **No warning popups** before the launcher's Display and Advanced dialogs.
  (M-P1-20)
- **The launcher's art keeps its colours** under Wine when it loses focus.
  (M-P1-21)
- **Old settings are upgraded once.** For example, `d3d.ren` becomes
  `d3d9.ren`, and the controller bindings are added. (M-P1-12)

### Bug fixes

These retail bugs are fixed (details in
[`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md)):

- **Ones you can see:**
  - Level particle systems stopped emitting at high frame rates.
  - The world ran fast above 100 frames a second.
  - Enemies could fly off "at faster-than-light speed".
  - The player was stopped by invisible gaps between floor polygons
    (M-P5-05).
  - Model shadows were lost after cinematics.
  - Popups closed only with Escape.
  - The camera disabler made a HUD surface ten thousand icons wide.
- **Crashes:**
  - Doors and switches with no move direction.
  - A zero-length turn to face something.
  - An invalid character style.
  - Long skin and head names in player setup.
  - Window messages during shutdown (M-P1-13).
  - A dozen unchecked pointers, handles and indexes in the engine.
- **Security:**
  - Format strings in names and chat.
  - Server passwords sent in the clear.
  - The server browser trusting an index from the network.
- **Leaks and smaller errors** in the engine:
  - file handles, streams and music paths;
  - stream reads and writes;
  - the compressed-vector codec;
  - a matrix transform;
  - the box-intersect test;
  - the sound filter and reverb lookups;
  - debug messages naming the wrong function or reading a missing
    argument.

In all, 49 of the 51 retail bugs found so far are fixed. The two left alone
are explained in `docs/RETAIL_BUGS.md`.

### Not included

- Controller rumble and on-screen button prompts (M-P7-07, M-P7-08).
- The Modernizer's own art and models: the PlayStation 2 Cate, the LithTech
  tech demo, and its HD font. The game's own files are used where they can
  stand in.
