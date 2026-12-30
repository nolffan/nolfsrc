# Bugs in the retail game

Bugs in *No One Lives Forever* (GOTY Edition, version 1.003) as it shipped,
found while reconstructing it. Each is a mistake in the code that a source
change would fix.

The release build reproduces every one of them, on purpose: compiling to the
retail machine code means compiling its mistakes too. They are fixed in the
**modern build** (`make modern`, the `NOLFSRC_MODERN` define; see
`BUILDING.md`, "Variant builds"): each fix goes behind `#ifdef
NOLFSRC_MODERN`, with the retail code kept in the `#else`, so the release
build is unchanged and still matches.

An entry that is fixed says so under its heading, with the file the fix is
in.

**Fixed so far** (in the modern build):

* [After a pause, characters are stuck or out of step](#after-a-pause-characters-are-stuck-or-out-of-step) (M-P1-36)
* [`CSoundMgr::GetFilterIndex`: the name comparison is inverted](#csoundmgrgetfilterindex-the-name-comparison-is-inverted)
* [`CSoundInstance::SetFilterParam`: Miles does not know the name](#csoundinstancesetfilterparam-miles-does-not-know-the-name)
* [The Miles filters: wrong sound and wrong memory](#the-miles-filters-wrong-sound-and-wrong-memory) (part of the list)
* [The hit-sphere debug view loads a model that does not exist](#the-hit-sphere-debug-view-loads-a-model-that-does-not-exist) (M-P2-11)
* [The ammo HUD surface is sized for a 10000-shot clip](#the-ammo-hud-surface-is-sized-for-a-10000-shot-clip) (M-P5-10)
* [`GetMovementData` reads one past its table, and the word there is a NaN](#getmovementdata-reads-one-past-its-table-and-the-word-there-is-a-nan) (M-P5-01)
* [Doors and switches with no move direction normalise a zero vector](#doors-and-switches-with-no-move-direction-normalise-a-zero-vector) (M-P5-03)
* [`FACEOBJECT` normalises a zero vector](#faceobject-normalises-a-zero-vector) (M-P5-04)
* [`CCharacterFX::InitLocalPlayer` indexes the style table unchecked](#ccharacterfxinitlocalplayer-indexes-the-style-table-unchecked) (M-P5-06)
* [Player setup copies the skin and head settings into a 32-byte buffer](#player-setup-copies-the-skin-and-head-settings-into-a-32-byte-buffer) (M-P5-09)
* [Player names and chat are used as printf format strings](#player-names-and-chat-are-used-as-printf-format-strings) (M-P6-01)
* [The server browser indexes an option table with a value from the network](#the-server-browser-indexes-an-option-table-with-a-value-from-the-network) (M-P6-02)
* [`ar_FindFile` closes a find handle it never opened](#ar_findfile-closes-a-find-handle-it-never-opened)
* [`ci_GetRenderModes` never closes its find handle](#ci_getrendermodes-never-closes-its-find-handle)
* [`streamsim_Open` leaks the file when the stream cannot be allocated](#streamsim_open-leaks-the-file-when-the-stream-cannot-be-allocated)
* [`InitLevel`'s trace misspells a parameter](#initlevels-trace-misspells-a-parameter)
* [`CLTDirectMusicMgr::InitLevel` leaks the path it built when the control file will not open](#cltdirectmusicmgrinitlevel-leaks-the-path-it-built-when-the-control-file-will-not-open)
* [`CMemStream::Read`'s debug line reads a missing argument](#cmemstreamreads-debug-line-reads-a-missing-argument)
* [`ci_SetLightRadius` does not check its object handle](#ci_setlightradius-does-not-check-its-object-handle)
* [`ci_GetSurfaceDims` writes through unchecked pointers](#ci_getsurfacedims-writes-through-unchecked-pointers)
* [`sm_WriteObjectFiles` dereferences the first file identifier unchecked](#sm_writeobjectfiles-dereferences-the-first-file-identifier-unchecked)
* [The torch makes what it lights flat white](#the-torch-makes-what-it-lights-flat-white) (M-P5-35)
* [The lighter's flame glow is turned towards the wrong point](#the-lighters-flame-glow-is-turned-towards-the-wrong-point) (M-P5-35)
* [Error messages that name the wrong function](#error-messages-that-name-the-wrong-function)
* [`CSoundMgr::GetReverbProperties`: damping is guarded by the wrong flag](#csoundmgrgetreverbproperties-damping-is-guarded-by-the-wrong-flag)
* [`CObjBase::InitFields` leaves `m_StandingLink` uninitialised](#cobjbaseinitfields-leaves-m_standinglink-uninitialised)
* [Level particle systems stop emitting at high frame rates](#level-particle-systems-stop-emitting-at-high-frame-rates)
* [Above 100 frames a second the game world runs fast](#above-100-frames-a-second-the-game-world-runs-fast) (M-P1-23)
* [`at_Advance` divides by the last keyframe's time](#at_advance-divides-by-the-last-keyframes-time)
* [Model shadows are switched off for good by the first cinematic](#model-shadows-are-switched-off-for-good-by-the-first-cinematic) (M-P5-14)
* [`StopSecondary` and `StopMotif` test the wrong object when given a name](#stopsecondary-and-stopmotif-test-the-wrong-object-when-given-a-name)
* [After a stop, the music does not start again at the same intensity](#after-a-stop-the-music-does-not-start-again-at-the-same-intensity) (M-P4-15)
* [A load chooses the music of the save again, at random](#a-load-chooses-the-music-of-the-save-again-at-random) (M-P4-16)
* [`ci_GetModelNodeName` refuses node 0 and does not terminate](#ci_getmodelnodename-refuses-node-0-and-does-not-terminate)
* [`se_ModelHashCleanup` uses a global instead of its argument, and leaks](#se_modelhashcleanup-uses-a-global-instead-of-its-argument-and-leaks)
* [`ws_AddClippedContact` divides by a dot product that can be zero](#ws_addclippedcontact-divides-by-a-dot-product-that-can-be-zero)
* [The property-type guard normalises to a value that is also out of range](#the-property-type-guard-normalises-to-a-value-that-is-also-out-of-range)
* [The tree-path builder ignores the buffer length it is given](#the-tree-path-builder-ignores-the-buffer-length-it-is-given)
* [The object-DLL temp name: one copy unterminated, two unbounded](#the-object-dll-temp-name-one-copy-unterminated-two-unbounded)
* [`CBaseStream::ReadString` never reports a short read](#cbasestreamreadstring-never-reports-a-short-read)
* [`CBaseStream::WriteStream`: the source offset is ignored](#cbasestreamwritestream-the-source-offset-is-ignored)
* [`CString::Concat(LPCTSTR)`: appending leaves the length short](#cstringconcatlpctstr-appending-leaves-the-length-short)
* [`Model::LoadChildModels` reports success when it cannot size one table](#modelloadchildmodels-reports-success-when-it-cannot-size-one-table)
* [`ServerMessage::ReadData` and `WriteData` bound-check a truncated size](#servermessagereaddata-and-writedata-bound-check-a-truncated-size)
* [The fragment-record allocator passes a null to the list splice](#the-fragment-record-allocator-passes-a-null-to-the-list-splice)
* [Explosions outside a container use an unset container code](#explosions-outside-a-container-use-an-unset-container-code) (M-P5-27)
* [A rotating world model at angle 0 gives an unset light-animation percent](#a-rotating-world-model-at-angle-0-gives-an-unset-light-animation-percent) (M-P5-27)
* [`CPolyGridFX::PrecalculatePlasma` uses the height as the row stride](#cpolygridfxprecalculateplasma-uses-the-height-as-the-row-stride) (M-P5-27)
* [`CBareList::InsertAfter` and `InsertBefore` use a null neighbour](#cbarelistinsertafter-and-insertbefore-use-a-null-neighbour) (M-P5-27)
* [`CDestructible::AddGear` does not check the gear entry](#cdestructibleaddgear-does-not-check-the-gear-entry) (M-P5-27)
* [The team summary reads one before its control table](#the-team-summary-reads-one-before-its-control-table) (M-P5-27)
* [`CAIHuman::HitSwitch` formats a string with a missing argument](#caihumanhitswitch-formats-a-string-with-a-missing-argument) (M-P5-27)
* [Time of day: when no ramp holds the hour, the ramp index is unset](#time-of-day-when-no-ramp-holds-the-hour-the-ramp-index-is-unset) (M-P5-27)
* [Checks reported at the wrong debug level](#checks-reported-at-the-wrong-debug-level)
* [A screenshot BMP is not correct at some widths](#a-screenshot-bmp-is-not-correct-at-some-widths) (M-P0-08)
* [The value-returning readers quote the shutdown message](#the-value-returning-readers-quote-the-shutdown-message)
* [The compressed-vector codec does not round-trip](#the-compressed-vector-codec-does-not-round-trip)
* [The box-intersect test reports the wrong plane on three of six faces](#the-box-intersect-test-reports-the-wrong-plane-on-three-of-six-faces)
* [`LTMatrix::TransformPlane` never transforms the point it dots](#ltmatrixtransformplane-never-transforms-the-point-it-dots)
* [`w_IsPolyBlocking` has no bounds checks](#w_ispolyblocking-has-no-bounds-checks)
* [`wm_ResetGeometry`: wrong block centres, unguarded divisions, and a missing null check](#wm_resetgeometry-wrong-block-centres-unguarded-divisions-and-a-missing-null-check)
* [`ServerMessage::WriteData` clips the count, then grows the buffer anyway](#servermessagewritedata-clips-the-count-then-grows-the-buffer-anyway)
* [A server's join password is sent to anyone who asks](#a-servers-join-password-is-sent-to-anyone-who-asks) (M-P6-10)
* [The dedicated server's console prints text as a format](#the-dedicated-servers-console-prints-text-as-a-format) (M-P6-14)
* [The dedicated server's console line can lose its terminator](#the-dedicated-servers-console-line-can-lose-its-terminator) (M-P6-14)
* [The dedicated server fills the game's option table unbounded](#the-dedicated-server-fills-the-games-option-table-unbounded) (M-P6-14)
* [`-nowiz` is not seen as the last argument](#-nowiz-is-not-seen-as-the-last-argument) (M-P6-12)
* [`-NetLevel` and `-NetCALevel` set settings nothing reads](#-netlevel-and--netcalevel-set-settings-nothing-reads) (M-P6-12)
* [The server's setup wizard never closes its find handle](#the-servers-setup-wizard-never-closes-its-find-handle) (M-P6-14)
* [Stepping up onto a slope where it is not](#stepping-up-onto-a-slope-where-it-is-not) (M-P5-20)
* [On a scaled display the cursor is held to part of the screen](#on-a-scaled-display-the-cursor-is-held-to-part-of-the-screen) (M-P1-30)
* [Empty and placeholder sound names fill the console with errors](#empty-and-placeholder-sound-names-fill-the-console-with-errors) (M-P5-22)
* [M05S04's tunnel fans name their sound with a bar in place of a backslash](#m05s04s-tunnel-fans-name-their-sound-with-a-bar-in-place-of-a-backslash) (M-P5-23)
* [Each start leaves an empty file in the temp folder](#each-start-leaves-an-empty-file-in-the-temp-folder) (M-P1-32)
* [Twelve worlds use a music theme that is not in the game](#twelve-worlds-use-a-music-theme-that-is-not-in-the-game) (M-P5-24)
* [The default mouse buttons are bound by names that Windows can change](#the-default-mouse-buttons-are-bound-by-names-that-windows-can-change) (M-P1-33)
* [The console ends a command at some characters above 127](#the-console-ends-a-command-at-some-characters-above-127) (M-P1-33)
* [A restarted animation does not restart on the client](#a-restarted-animation-does-not-restart-on-the-client) (M-P6-17)
* [A prop's `ANIM` does not start the animation that plays](#a-props-anim-does-not-start-the-animation-that-plays) (M-P6-18)
* [A popup only closes with Escape](#a-popup-only-closes-with-escape) (M-P5-17)
* [Text-only dialogue lines try to play a voice file](#text-only-dialogue-lines-try-to-play-a-voice-file) (M-P5-25)
* [After a joystick button is bound, the next mouse click is lost](#after-a-joystick-button-is-bound-the-next-mouse-click-is-lost) (M-P7-11)
* [A teleported AI is at the teleport point's height for one tick, then at the floor](#a-teleported-ai-is-at-the-teleport-points-height-for-one-tick-then-at-the-floor) (M-P5-26)
* [With another field of view at the start, the overlays have the wrong size](#with-another-field-of-view-at-the-start-the-overlays-have-the-wrong-size) (M-P1-37)
* [The bare hands name sound files that are not in the game, and cache "Hands" as a texture](#the-bare-hands-name-sound-files-that-are-not-in-the-game-and-cache-hands-as-a-texture) (M-P5-28)
* [Data names files that are not in the game, and two names have typing mistakes](#data-names-files-that-are-not-in-the-game-and-two-names-have-typing-mistakes) (M-P5-29)
* [The mission text stops in the dialogue window](#the-mission-text-stops-in-the-dialogue-window) (M-P5-31)
* [An attachment whose child is not visible gives an error in each frame](#an-attachment-whose-child-is-not-visible-gives-an-error-in-each-frame) (M-P0-09)
* [Arrays freed with `delete` or `dfree`](#arrays-freed-with-delete-or-dfree)
* [Game strings and menu controls that are not freed](#game-strings-and-menu-controls-that-are-not-freed) (M-P5-30)
* [A sound that the game killed is reported as unfreed](#a-sound-that-the-game-killed-is-reported-as-unfreed) (M-P5-30)
* [A light with no light animation gives two errors in each frame](#a-light-with-no-light-animation-gives-two-errors-in-each-frame) (M-P5-32)
* [A level exit from the screen fade starts the loading screen inside the frame's 3D block](#a-level-exit-from-the-screen-fade-starts-the-loading-screen-inside-the-frames-3d-block) (M-P5-33)
* [The font sets the 2D blend mode when it draws into a surface that is not the screen](#the-font-sets-the-2d-blend-mode-when-it-draws-into-a-surface-that-is-not-the-screen) (M-P5-33)
* [HUD and message code uses surfaces that do not exist](#hud-and-message-code-uses-surfaces-that-do-not-exist) (M-P5-33)
* [Animation trackers are removed before they are added](#animation-trackers-are-removed-before-they-are-added) (M-P5-34)
* [The rank data's reputation is read as a byte](#the-rank-datas-reputation-is-read-as-a-byte) (M-P5-34)
* [Links to an object that does not exist](#links-to-an-object-that-does-not-exist) (M-P5-34)
* [The cursor and the message box close the frame's drawing block](#the-cursor-and-the-message-box-close-the-frames-drawing-block) (M-P5-36)
* [The server's console messages arrive empty](#the-servers-console-messages-arrive-empty) (M-P5-37)
* [Each "Loading sprite" line has an empty line after it](#each-loading-sprite-line-has-an-empty-line-after-it) (M-P5-37)
* [A character's flags change before it is in the world](#a-characters-flags-change-before-it-is-in-the-world) (M-P5-38)
* [FX.txt gives two keys twice](#fxtxt-gives-two-keys-twice) (M-P5-39)

Every entry names the retail address it was read from, the binary, and the
file that reproduces it. An entry is listed only once its function is
byte-identical, or a known near match, so it describes what the retail code
does, not a guess. Addresses are as in the retail images
(`build/reference.sh` extracts them into `out/reference/`). The game DLLs
(`CShell.dll`, `Object.lto`) are built from Monolith's own source as it
shipped, so their entries name the function and the source file instead.

---

## Wrong results

### After a pause, characters are stuck or out of step
`cs_UpdateAnimations` (lithtech.exe 0x00415d00) · `src/engine/lithtech/clientmgr2.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P1-36):
> while the local server is paused, the client does not advance the
> animations of its copies of the server's models. The models that the
> client makes itself (for example, the Cate of the menus) continue.

To pause the game (the menus, the Pause key, a message box), the client
shell sends `MID_GAME_PAUSE`, and the server shell sets `SS_PAUSED`.
`CServerMgr::Update` then runs no ticks, so the server's clock and the
animations of its models stop. The client animates its own copies of the
models with its frame time, and nothing tells it about the pause: each
frame, `cs_UpdateAnimations` advances every model's trackers by the frame
time. The server sends a new animation when it starts one, but not the
time in an animation. Thus, after the pause:

* an animation that does not loop is at its end on the client, and the
  character stays frozen there until the server starts the next
  animation;
* an animation that loops is out of step with the server by the pause
  time modulo the animation length, until the next animation.

The retail menus and pause screen do not draw the world, so the player
sees only the result after the return. Measured in the T01S02 restaurant
cinematic: after 9.5 s in the Escape menu, a looping 3 s animation was 0.4
s ahead of the server.

Also seen in the T01S01 opening credits (issue #74). Each credits
key-framer moves Cate (`credithero`) across the view and gives her an
animation that does not loop (`ANIM`). After a return from the Escape
menu, the key-framer continues to move her, but she stays in the last
frame of the animation until the next credits segment.

### A prop's `ANIM` does not start the animation that plays
`Prop::TriggerMsg` · `src/game/ObjectDLL/Prop.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P6-18):
> when the animation is the one that plays, `ANIM` starts it again.

The `ANIM` message of a `Prop` sets the model to not loop and calls
`SetModelAnimation`. `SetModelAnimation` does nothing when the animation is
the one that plays. Thus, when a prop gets `ANIM` with its current
animation, the animation does not start again: it continues from the time
of its loop and stops at its end.

Seen in the T01S01 opening credits. Cate (`credithero`) loops `dance1`
(8.3 s), out of view, from the start of the level. The first credits
key-framer moves her across the view in 8 s and sends
`msg credithero (anim dance1)`. The animation continues from where the loop
was, in the test about 2.8 s. From 2.8 s to 4.8 s, `dance1` turns her from
the side to the front with small movements. At 4:3 she is out of view
during that time. On a wider display she is in view at the left side, and
she looks frozen until she gets to where the 4:3 view starts. The other
credit segments start a different animation, so they start at 0.

### A restarted animation does not restart on the client
`sub_478a50` (lithtech.exe 0x00478a50) · `src/engine/lithtech/cchandler.cpp`;
`sub_100291c7` (server.dll) · `src/engine/server/smgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P6-17):
> a reset of the animation also goes in the guaranteed update.

The AI characters and the players have `NETFLAG_ANIMUNGUARANTEED`: the
server sends their animation only in the unguaranteed part of each update,
and removes `CF_MODELINFO` from the guaranteed part. For each tracker, the
update has the animation index, the looping and playing bits and the time.
The client applies an unguaranteed update only when the index is not the
index that it plays, or when the animation does not play. Otherwise it
ignores the update, so that the time does not jump at each packet.

`ResetModelAnimation` and `ILTModel::ResetAnim` set the time to 0 and keep
the index. Thus the client does not see the restart, and plays the
animation on from where it was. An animation that does not loop then goes
to its end on the client and stays on its last frame, until the server
starts a different animation. Monolith knew of the problem for one case:
`CCharacter`'s recoil tracker sends a special-effect message to restart the
animation on the client ("TODO: it'd be nice if we didn't have to
EXPLICITLY TELL THE CLIENT TO RESET THE ANIMATION", `Character.cpp`).

Seen in the T01S02 restaurant cinematic: the level script gives Cate
(`hero1`) `archmove4` (8 s, looping), and 4.8 s later `archmove4` again,
not looping. The server starts it again at 0; the client goes on to the end
at 8 s and Cate stands still for 4.8 s, until the server starts
`archmove5`.

### On a scaled display the cursor is held to part of the screen
`WinMain` (lithtech.exe) · `src/engine/lithtech/clientwin.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P1-30):
> `WinMain` declares the process DPI-aware (per-monitor where Windows has it) before any
> window is made, so every size and position the game sees is in pixels.

The game declares nothing about DPI, so with Windows display scaling above
100% it is virtualised: window rectangles, `GetSystemMetrics`, the cursor
position and `ClipCursor` are all in scaled units (2560x1440 for a
3840x2160 screen at 150%), and Windows stretches the window to fit. The
game's own cursor then covers only the top-left 1/scale of the screen and
the system cursor is drawn larger than the game's. The modern build's
borderless window made it worse, as it is sized from the desktop's real
resolution (`EnumDisplaySettings`, in pixels) while the cursor is clipped to
it in scaled units.

### Level particle systems stop emitting at high frame rates
`CParticleSystemFX::Update` (CShell.dll) · `src/game/ClientShellDLL/ParticleSystemFX.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): an update that owes
> less than one particle returns without restarting the clock, so the time
> adds up until one is owed.

Each update adds `floor(fParticlesPerSecond * dt)` particles, `dt` being
the time since the last update (capped at 1/15 s), and then restarts the
clock. When a frame is shorter than one particle's worth of time the
count rounds down to 0 every frame, and the emitter never emits: at 100
frames a second, every system slower than 100 particles a second goes
dark. M06S03's ambient underwater particles were never there with a fast
renderer.

### Above 100 frames a second the game world runs fast
`CServerMgr::Update` (lithtech.exe, server.dll) · `src/engine/server/smgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P1-23): a
> tick runs only once 10 ms have passed since the last one.

In single player the client runs the server once a frame, and each tick
takes the real time since the previous call, clamped to between 10 and 200
ms, as its step: `LTCLAMP(m_FrameTime, 0.01f, 0.2f)`. A frame shorter than
10 ms still advances the world by 10 ms, so above 100 frames a second game
time runs ahead of real time -- measured at 1.6 times at 159 frames a second
-- and with it everything on the server: AI, doors, moving platforms, the
cut-scenes' cameras and the timers that end their lines of dialogue. A
machine of 2000 never got near it; a fast renderer today does.

The animations are off at high frame rates too, the other way: client and
server advance them by `(int)(frame time * 1000)` milliseconds and drop
the rest, up to a millisecond a frame (`cs_UpdateAnimations`,
`clientmgr2.cpp`, and the sprite updates in `csvis.cpp`;
`sm_UpdateObjectTrackers`, `servermodel.cpp`), which at 300 frames a second
is a sixth of the time.

### Stepping up onto a slope where it is not
`ws_StairStep` (lithtech.exe 0x0041a0e0, and server.dll) · `src/engine/server/worldsim.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-20): a
> floor or a slope one can walk on lifts the feet straight up onto the
> highest point of it that is under them.

Before a player's move, the engine looks for floors the feet are moving
into and steps the move up onto them. It finds them by walking the world's
tree, which finds a polygon by its plane, and lifts the move by how far the
swept box's lowest corner is below that plane, along the plane's normal. It
never asks whether that corner is over the polygon, and the plane goes on
past the polygon's edges. Where the ground beyond an edge is lower than the
slope carried on -- the top of a ramp, a ridge between two slopes of
terrain -- a corner out there is below the plane, so the player is stepped
up onto the slope in mid-air. The lift along the normal is backwards, too,
off the slope, so the next move does not meet it: the player falls, gravity
adds up, and the next lift is bigger. Measured in the release build at a
ramp in M01S03 (a slope of 1 in 2, its top edge at y 53.8, the floor beyond
at 53): shoves of 6 to 16 units, lifting the player as high as y 72, and 44
frames in the air; walking a ridge up a hillside in M01S04, lifts of 4 to 9
units every few frames and 27 shoves back, the player in the air most of the
way. A stutter at the top of a ramp and up some terrain, at any frame rate.

### Snow ignores the size of its weather volume
`CWeatherFX::CreateSnow` (CShell.dll) · `src/game/ClientShellDLL/WeatherFX.cpp`

`CreateSnow` reads the flake rate for the volume's snow level
(`SnowNumLightFlakes` 100, `SnowNumNormalFlakes` 300 or `SnowNumHeavyFlakes`
700 a second, `CLIENTBUTES.TXT` `[Weather]`), scales it by the volume's size
against a 1000-unit cube into `fFlakesPerSec`, and then never uses it: the
particle system is created with the rate read from the attributes a second
time. Every snow volume snows at the same rate, however big it is. Rain
(`CreateRain`) uses its scaled rate, so a rain volume's density does follow
its size.

Not fixed: the snowy levels were made and tuned with it, and their volumes
are far from the 1000-unit cube the scaling assumes. Measured in the game,
M12S04's eight outdoor volumes are 45 to 548 times that cube, so with the
scaling every one would hit the particle system's cap of 5000 flakes a
second: about 250,000 flakes alive at once where the retail game has 2,000
to 3,000, a blizzard where Monolith placed light snow. The small volumes in
M13S01, M13S02 and M14S02, 0.003 to 0.06 times the cube, would fall to a
flake a second or less. Snow as the retail game draws it is what the levels
were designed to look like.

### The property-type guard normalises to a value that is also out of range
`0x100016be` (server.dll) · `src/engine/server/counter.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> an object DLL that declares a property type outside
> `PT_STRING`..`PT_ROTATION` is refused as an invalid object DLL
> (`src/engine/server/counter.cpp`). The release build keeps the rewrite to 8.

Walking a freshly loaded object DLL's class table, every `PropDef::m_PropType`
outside `PT_STRING`..`PT_ROTATION` is rewritten to 8, which is one past
`PT_ROTATION` and so not a valid type either. A level with a corrupt property
type is silently given a type nothing can interpret, rather than being
refused.

### `ar_FindFile` closes a find handle it never opened
`0x1000706a` (server.dll) · `src/engine/server/filemgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/filemgr.cpp` closes the handle only when `_findfirst`
> opened one. The release build keeps the retail close.

`_findclose` is called with the handle even when `_findfirst` returned -1:
the close sits after the `if`, not inside it.

### `CSoundMgr::GetFilterIndex`: the name comparison is inverted
`0x00482fd0` (lithtech.exe) · `src/engine/lithtech/clientsound.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientsound.cpp` tests `stricmp(...) == 0`. The
> release build keeps the retail test.

The function answers "which index is the filter called this?" by walking
Miles' filter enumeration, and the comparison is the wrong way round:

```c
if (stricmp(pFilter, pName))
    return LT_OK;      /* names DIFFER -> report found */

(*pIndex)++;           /* names MATCH  -> keep walking */
```

So the first filter whose name is *not* the one asked for is reported as
found, and a name that matches makes the walk carry on past it.
`CSoundMgr::GetFilterParamName` (`0x004830d0`) does the same search and gets
it right; this one is missing `== 0`.

### `CSoundInstance::SetFilterParam`: Miles does not know the name
`0x0047e480` (lithtech.exe) · `src/engine/lithtech/clientsoundinst.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): `SetFilterParam` and
> `GetFilterParam` give Miles its own spelling of the name, from
> `CSoundMgr::GetFilterParamName`. The release build gives it the caller's.

`CSoundMgr::GetFilterParamIndex` finds a parameter with `stricmp`, which
ignores the case. Then `SetFilterParam` gives the caller's spelling to
`AIL_set_filter_sample_preference`, and Miles compares the case. Thus a name
with a different case passes the engine's test, and Miles ignores the value
with no error.

`Attributes\SoundFilters.txt` has such names: Miles calls the low-pass
filter's parameter `Lowpass Cutoff`, the file `LowPass Cutoff`. The filters
`Underwater` (500 Hz) and `LowPass2` (800 Hz) then keep Miles' default,
100 Hz. Thus, with "Sound filters" on, retail muffles the sounds under
water much more than the file asks for. We measured this with the retail
`mss32.dll` and `lowpass.flt` in a test program: the output with
`LowPass Cutoff` at 500 is the same as the output at 100 Hz. The file's
`HighPass`, `BandPass` and `ParamEQ` names are different from Miles' names
too, but the values in the file are Miles' defaults.

The bug occurs only for a sound that has its Miles sample when the game sets
the filter. `ApplyFilter` (`0x0047e610`), for a sound that gets its sample
later, uses Miles' own names.

### The Miles filters: wrong sound and wrong memory

The `.flt` files of the Miles Sound System 6.0i · `src/engine/filters/`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`), where the list says
> so. The others stay in both builds: the correct sound is not known, or the
> correction would change the sound that the game was made with.

These are bugs of the middleware, not of Monolith's code. We found them when
we decompiled the filters. The game uses the filters only with "Sound
filters" on.

Fixed in the modern build:

* **`Reverb1.flt`, `set_delays`:** a very short reverb time gives a delay
  line with a length of zero or less. The index is compared for equality
  only, thus it does not go back to the start. It goes past the end of the
  buffer, and the filter writes there.
* **`Reverb2.flt` and `Reverb3.flt`, `FLTSMP_open_sample`:** the flag that
  makes the filter clear its buffers is for the full module, and the first
  sample resets it. The later samples start with the old contents of the
  memory, which can be heard as a noise.
* **`Reverb3.flt`, `FLTSMP_set_sample_preference`, damping:** the limit is
  half the sample rate. The filter is not stable there.
* **`Reverb3.flt`, `FLTSMP_set_sample_preference`, environment:** the limit
  is 26, but the table has the values 0 to 25. The value 26 reads past it.
* **`Chorus.flt`, `FLTSMP_sample_process`:** the interpolation uses the whole
  part of the position and not the fraction. Thus the delay changes in steps
  of one frame. `Flange.flt` has the correct expression.
* **`Ringmod.flt`, `FLTSMP_sample_process`:** with a mono output the phase
  does not move, thus there is no modulation.
* **`Capture.flt`:** `FLT_open_driver` frees the state while its thread uses
  it, if the file cannot be made. `FLT_set_provider_preference` copies a file
  name of any length into 256 bytes.
* **`Chorus.flt`, `Flange.flt`, `Mdelay.flt`, `Reverb1.flt` and
  `Reverb2.flt`:** with a stereo output, the filter reads only the left
  channel and writes it to the two channels. A sound that is fully on the
  right is silent.
  The modern build puts the average of the two channels into the delay
  lines, and keeps the dry sound of each channel on its own side. A sound
  in the center does not change.

Not fixed:

* **`Chorus.flt` and `Flange.flt`, `set_sweep`:** the delay plus the depth can
  be longer than the 4096 frames of the buffer. The filter uses the length of
  the buffer, and a long delay stops the sweep.
* **`Phaser.flt`:** the left and right channels go through the same stages in
  turn, thus each one leaks into the other.
* **`Parmeq.flt`, `set_coefficients`:** the correction of the center
  frequency has a reciprocal in the wrong place, thus high centers are too
  low (8000 Hz at a rate of 22050 Hz is near 5970 Hz). The gain is an
  approximation: 18 dB gives approximately 26 dB.
* **`Compress.flt`:** the gain is `(10 - ratio) * 0.1`, thus the ratio works
  in the opposite direction, and a ratio of 10 with a full mix is silent.
* **`Laginter.flt`:** it ignores the volume and the pan. Each block starts
  again at the last frame of the block before it, thus one frame occurs
  twice.
* **`Sdelay.flt` and `Mdelay.flt`, `FLTSMP_open_sample`:** the allocations of
  the delay lines are not checked.
* **`Ringmod.flt`:** the phase is a `float` that counts frames. It stops at
  2^24, approximately 6 minutes at 44100 Hz.

### `CSoundMgr::GetReverbProperties`: damping is guarded by the wrong flag
`0x00482230` (lithtech.exe) · `src/engine/lithtech/clientsound.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientsound.cpp` tests `REVERBPARAM_DAMPING` (0x10) for
> the damping. The release build keeps the retail test.

`ReverbProperties::m_dwParams` says which fields the caller wants. The getter
tests bit 1 for the volume, 2 for the room type, 4 for the reflection time,
8 for the decay time, and 8 again for the damping, which is bit 0x10's.
`SetReverbProperties` (`0x00482010`) uses 0x10, so a caller can set the
damping but cannot read it back unless it also asks for the decay time.

### `CString::Concat(LPCTSTR)`: appending leaves the length short
`MFCStub.lib` (also in `ButeMgrNoMFC.lib`) · `src/lithshared/MFCStub/mfcs_string.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the length is set after the copy
> (`src/lithshared/MFCStub/mfcs_string.cpp`, the copy the game links). The
> release build keeps the retail code.

It expands the buffer, copies the new characters in and returns, without
calling `SetLength`. The stored length stays what `ExpandBuffer` carried over,
and `GetLength()` under-reports the string from then on.

### `CBaseStream::WriteStream`: the source offset is ignored
`0x10011402` (server.dll) · `src/engine/server/basestream.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> a start the caller gives is sought to before the copy; the default still
> copies from the source's current position, as every caller expects
> (`src/engine/server/basestream.cpp`). The release build keeps the retail
> code.

The function copies a range out of another stream, starting at `dwMin`.
`dwMin` is used to work out how many bytes to copy and for nothing else: the
body never seeks the source stream (no call through its `SeekTo` slot), so
the bytes are read from wherever the source happened to be. Every caller in
the game passes `WRITESTREAM_DEFAULT`, which is why it never shows.

### The compressed-vector codec does not round-trip
`0x10012d4e` writer, `0x10014830` reader (server.dll) ·
`src/engine/server/servermsg.cpp`, `src/engine/server/lmessage.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): the reader divides
> by 2^18 - 1, the writer's own scale (`src/engine/server/lmessage.cpp`).
> Only the reader changes, so a vector from a retail writer decodes exactly
> too, and what the modern writer sends a retail reader is unchanged. The
> release build keeps the retail constant.

The writer scales each minor-axis fraction by `262143.0` (2^18 - 1); the
reader multiplies by `3.814697265625e-06`, which is 2^-18 (1/262144). They
are not reciprocals, so every decoded vector comes back short by one part in
262144 on both minor axes.

### `wm_ResetGeometry`: wrong block centres, unguarded divisions, and a missing null check
`0x1000a411` (server.dll) · `src/engine/server/worldmodels.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> a block with no vertices keeps a zero centre instead of dividing by zero,
> and the polygon half skips a null polygon or one with no vertices
> (`src/engine/server/worldmodels.cpp`). The block centre still weights a
> shared vertex once per polygon: that only moves the centre, and the radius
> pass reaches every vertex, so the sphere is still a bound. The release
> build keeps the retail code.

Three faults in one function:

* A block's centre is the sum of its vertices divided by a count that is
  summed over the block's polygons, not over its distinct vertices. A vertex
  shared by two polygons is added once and counted twice, so the centre is
  pulled toward the most-shared corners.
* That division (`0x1000a4ae`) is never checked. The loop above it skips null
  and vertex-less polygons, so a block with none that count divides 0 by 0;
  the radius loop then compares against a NaN, and the block ends up with a
  garbage centre and a radius of 5.0. The per-polygon division by
  `m_nVertices` (`0x1000a5bd`) is unguarded too.
* The block half checks each `m_ppPolies` entry for null (`0x1000a4df`); the
  polygon half dereferences the same array (`0x1000a562`) without checking.

### The box-intersect test reports the wrong plane on three of six faces
`0x1000f1f7` (server.dll) · `src/engine/server/objbank.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the three positive faces take their distance from the box's maximum
> (`src/engine/server/objbank.cpp`). The release build keeps the retail
> planes.

`w_IsectObjectShape` builds all six faces of the object's bounding box. The
three negative faces are right: the normal points along -axis and the distance
is the box's minimum, negated. The three positive faces set the normal to +1
along the axis and then take the distance from the minimum as well:

    1000f358:  fld1                     ; +1.0f, into the normal
    1000f366:  mov    0xf0(%ecx),%ecx   ; m_BBoxMin.x, not m_BBoxMax.x
    1000f640:  mov    %ecx,0xc(%eax)    ; m_Dist = min.x

(`0xf4` on the +Y face and `0xf8` on +Z are the same slip.) A hit on the far
side of any object comes back with a plane through the near face, displaced
by the width of the box, although the intersection point itself is right.
Anything that reflects or slides along the reported plane gets a surface in
the wrong place.

### `LTMatrix::TransformPlane` never transforms the point it dots
`0x1000f74e` (server.dll) · `src/engine/server/objbank.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the point on the plane goes through the object's transform before the dot
> product, as in the SDK's `ltmatrix.h` (`src/engine/server/objbank.cpp`).
> The release build keeps the retail code.

The plane transform inlined into `w_IsectObjectGeometry` is
`LTMatrix::TransformPlane` from a version of `ltmatrix.h` that is one line
shorter than the SDK's (`src/LT2/sdk/inc/ltmatrix.h`):

    startPt = thePlane.m_Normal * thePlane.m_Dist;
    MatVMul_3x3(&ret.m_Normal, this, &thePlane.m_Normal);
    MatVMul_InPlace_H(this, &startPt);        // <-- missing in the retail code
    ret.m_Dist = ret.m_Normal.Dot(startPt);

So the new distance is the transformed normal dotted with a point still in
the object's own space: the reported plane is right only when the transform
has no translation. (The source writes the shorter version out in place,
since calling the header would emit the missing line.)

### `Model::LoadChildModels` reports success when it cannot size one table
`0x1001c604` (server.dll) · `src/engine/server/commonmodel.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the failure goes to the shared exit with the recorded `LT_ERROR`, like
> every other (`src/engine/server/commonmodel.cpp`). The release build keeps
> the retail jump.

Every failure in the function goes to the exit that returns the `LT_ERROR`
recorded on entry, except one: when sizing the table at `+0x8c` fails, it
jumps to the success return instead:

    1001c6c3:  call   0x10019f29        ; SetSize2(...)
    1001c6c8:  test   %eax,%eax
    1001c6ca:  je     0x1001cb25        ; 0x1001cb25 is `xor %eax,%eax`

A model whose table cannot be allocated loads as `LT_OK` with none of its
pieces, nodes, child models or animations read.

### `ServerMessage::WriteData` clips the count, then grows the buffer anyway
`0x1002616a` (server.dll) · `src/engine/server/servermsg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/servermsg.cpp` keeps the clip (it is the packet-size
> cap) and reports the lost tail to `OutputDebugString`, the first eight
> times, so a message that outgrows a packet shows. The release build keeps
> the silent clip.

The byte count is clipped against `m_MaxDataLen` first, and the loop after it
grows the allocation until the write fits. A write longer than `m_MaxDataLen`
silently loses its tail, while the buffer is enlarged to a size that would
have held it.

The clip is the packet-size cap doing its job; the fault is that the loss is
silent. `WriteData` returns nothing, so telling the caller would mean
changing the writer's interface and every caller: the fix reports it
instead.

### `CBaseStream::ReadString` never reports a short read
`0x10011314` (server.dll) · `src/engine/server/basestream.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> a length that cannot be read is returned as the error it is
> (`src/engine/server/basestream.cpp`). The release build keeps the retail
> code.

The string is read in two parts, a two-byte length and then the body, and
only the body read's result is returned. A stream that runs out between the
two returns `LT_OK` with an empty string. (A caller that checks
`ErrorStatus` afterwards, as the SDK advises, still finds out.)

### The hit-sphere debug view loads a model that does not exist
Object.lto · `src/game/ObjectDLL/CharacterHitBox.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P2-11):
> the same file loads `364.abc` and scales it by twice the radius. The
> release build keeps the retail code.

`CCharacterHitBox::CreateNodeRadiusModels`, the debug view that shows each
model node's hit sphere, creates its spheres from
`SFX\Expl\Models\264.abc`; no archive has that file (the sphere is
`364.abc`), so the view shows nothing. It also scales the sphere by the
radius, where the model needs twice that to match the hit sphere. Both found
by NOLF Modernizer.

### `CLTDirectMusicMgr::Stop` discards the queue it was asked to wait for
`0x00440480` (lithtech.exe) · `src/engine/lithtech/clientmusic.cpp`

`Stop(LTDMEnactNextSegment)` means "stop when the current segment ends". The
enact type is honoured only for the primary segment, which is left to run out;
the pending queue is emptied at once, and the secondary segments and motifs
are stopped immediately, whatever was asked.

Not fixed: honouring the request means queueing a stop to run when the
segment ends, which the manager has no request type for, and the game only
ever calls `Stop` with the default enact type (`CMusic::Stop`).

### `StopSecondary` and `StopMotif` test the wrong object when given a name
`0x00440ae0`, `0x00440dc0` (lithtech.exe) · `src/engine/lithtech/clientmusic.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> one walk serves both the by-name and the stop-everything case: each node is
> visited once, its next link read first, and only a node with a segment
> state is stopped, so no node can be found forever (`dm_StopPlayingNodes`).

Stopping everything asks each node `pNode->m_pSegState` (is it playing?);
stopping one by name asks `pNode->m_pSegment->m_pDMSegment` (is it loaded?)
instead. The by-name loop re-runs `FindByName` until nothing is found and
`StopNode` does nothing to a node that is not playing, so a node that is
loaded but not playing would be found forever: a hang. Nothing reaches that
state today (a node is only added once DirectMusic has returned a segment
state), so the wrong test is the only thing between the loop and the hang.

### After a stop, the music does not start again at the same intensity
`0x00440480` (lithtech.exe) · `src/engine/lithtech/clientmusic.cpp` (`CLTDirectMusicMgr::Stop`)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P4-15,
> refs issue #68): `Stop` sets the current intensity to 0, as `InitLevel`
> does. The release build keeps the retail code.

`Stop` stops the performance and empties the queue, but it does not
change `m_nCurIntensity`. `ChangeIntensity` does nothing when the new
intensity is equal to `m_nCurIntensity` ("new intensity same as old
nothing to do"). Thus, after a stop, a request for the same intensity
does not start the music.

The game stops the music before it loads a level or a saved game
(`CInterfaceMgr::PreLoadingLevelState`), and the modern build's jukebox
stops it when the player leaves. To start the music again, `CMusic::Play`
calls `Play`, which asks for the initial intensity of the control file,
and then `ChangeIntensity`. When the intensity before the stop, the
initial intensity and the new intensity are the same, the manager refuses
both requests and the music stays silent until the next change of mood.
In the retail data, only the Game of the Year theme (`Music\GOTY`) has
an initial intensity that is not silent: intensity 2, "Ambience". Tested:
in `GOTY\M16S01`, with `LTDMConsoleOutput 4`, the console commands
`music i 2`, `music s x` and `music i 2` give `Stop` and then two
refusals.

### A load chooses the music of the save again, at random
`src/game/ObjectDLL/MusicMgr.cpp` (`CMusicMgr::Update`, `CMusicMgr::Load`)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P4-16,
> refs issue #68): after a load, the first choice of a mood keeps the
> saved intensity when that intensity is a level of the mood. The release
> build keeps the retail code.

Each mood has a list of intensities (`ATTRIBUTES/Music.txt`, for example
`None0` and `None1`). When the mood changes, `Update` picks one of them at
random. A saved game has the moods, but not the last mood
(`m_eLastMood`), thus the first update after a load sees a change of mood
and picks again. The music after a load is then often not the music at
the save. Tested: in `GOTY\M16S01`, six loads of one quicksave, made at
intensity 1 (mood "Routine", which has four intensities), played
intensities 3, 1, 3, 2, 4 and 2.

The save also has the intensity of the client at the save
(`m_iRestoreMusicIntensity`, from `MID_SAVE_GAME`), but the retail code
uses it only when the mood is locked (scripted music).

### Model shadows are switched off for good by the first cinematic
`CGameClientShell::TurnOnAlternativeCamera`, `TurnOffAlternativeCamera` (CShell.dll) · `src/game/ClientShellDLL/GameClientShell.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-14):
> `TurnOffAlternativeCamera` and `FirstUpdate` set `MaxModelShadows` from
> the player's `DrawShadows` setting (`src/modern/cshell/p5_gameplay.cpp`,
> `P5_RESTORE_MODEL_SHADOWS`). This bug had been hiding a crash in our
> reconstructed `d3d.ren`'s shadow pass (Direct3D's `DrawPrimitive`
> declared without `__stdcall`), now fixed too.

Cinematics turn model shadows off: `TurnOnAlternativeCamera` saves
`MaxModelShadows` in `g_nCinSaveModelShadows`, sets it to 0, and
`TurnOffAlternativeCamera` writes the saved value back. But
`UpdateAlternativeCamera` calls `TurnOnAlternativeCamera` on every frame a
cinematic camera is live, so from the second frame on the value it saves is
its own 0, and the end of the cinematic restores 0. `TurnOffAlternativeCamera`
is also called by `ExitLevel` and `LoadGame` whether or not a cinematic ran,
and then writes the global's initial 0. Either way the variable is written
with `+`, so the 0 goes into `autoexec.cfg`: shadows stay off, in this and
later sessions, until the player sets them again in the display options.

### The ammo HUD surface is sized for a 10000-shot clip
`CPlayerStats::UpdateAmmoSurfaces` (CShell.dll) · `src/game/ClientShellDLL/PlayerStats.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-10): the surface
> is never made wider than the screen, and one that is gets made again
> (`P5_FitAmmoHUD`, `src/modern/cshell/p5_gameplay.cpp`).

The ammo bar's surface is made as wide as a full clip of ammo icons
(`nShotsPerClip * m_AmmoSz.x`) and only ever grows. The camera disabler's
`ShotsPerClip` in `ATTRIBUTES/WEAPONS.txt` is 10000, so selecting it once
creates a surface ten thousand icons wide, which every later weapon then
uses (cleared, drawn into and blitted, mostly off the screen's left edge)
until the HUD is rebuilt.

### A popup only closes with Escape
`CPopupText::OnKeyDown`, `CInterfaceMgr::OnCommandOn` (CShell.dll) · `src/game/ClientShellDLL/PopupText.cpp`, `InterfaceMgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-17): the key
> bound to Activate and the right mouse button close a popup too
> (`CInterfaceMgr::OnKeyDown`, `OnRButtonDown`).

A popup, such as the text of a picked-up intelligence item, is meant to close
with Activate as well as Escape: `OnCommandOn` closes it on
`COMMAND_ID_ACTIVATE`, and `OnKeyDown` has the test for the Activate key
commented out (`if (key == VK_ESCAPE)// || key == m_nKey)`). But showing a
popup pauses the game, which turns the input off, so the Activate command
never arrives, and Escape is the only way out.

### A server's join password is sent to anyone who asks
`0x100f4bb0` (Object.lto) · `src/game/ObjectDLL/MyGameSpyMgr.cpp`;
`0x1001cc90` (CShell.dll) · `src/game/ClientShellDLL/FolderJoin.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P6-10):
> a locked server answers queries with `\PasswordRequired\1` instead of the
> password (`MyGameSpyMgr.cpp`) and checks the password itself: the client
> appends it, masked, to its handshake reply (`GameClientShell.cpp`), and
> the server boots a client whose reply lacks it or carries the wrong one
> (`GameServerShell.cpp`). The join folders ask for it (the LAN one gains a
> Password field; it never asked), and `+connect` takes it from
> `NetJoinPassword`. The release build keeps the retail behaviour.

`CMyGameSpyMgr::OnRulesQuery` answers every GameSpy `\rules\` or
`\status\` query with `\Password\<the password>` when the server has
one, and the server never checks it: `CFolderJoin::JoinCurGame` compares
what the player typed with that value and refuses the join itself. Anyone
who can query the server (or the master server listing it) can read the
password, and a client that skips the check joins anyway.

A real check needs the server to see the password, which the 1.003
handshake does not carry. The fix adds it after the three values every
client sends, which a retail server never reads.

### `-nowiz` is not seen as the last argument
`0x00408380` (NolfServ.exe) · `src/engine/nolfserv/ServerDlg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-12):
> `CServerDlg::ParseCommandLine` reads `-nowiz` wherever it is, and only
> the options that take a value need one after them. The release build
> keeps the retail parser.

`NolfServ.exe -nowiz` is the obvious way to start the dedicated server
without its setup wizard, from the settings saved in `NetHost.txt`, and it
does not work: the parser stops as soon as the argument it looks at is the
last one, because it takes every option to have a value after it,
`-nowiz` included. `-nowiz` only counts with another argument behind it
(`-nowiz -NetPort 27888`, or `-nowiz` twice).

### `-NetLevel` and `-NetCALevel` set settings nothing reads
`0x00449550` (NolfServ.exe, the option table) · `src/engine/nolfserv/ServerDlg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-12):
> each `-NetLevel <world>` (or `-NetCALevel`) adds a world to the game
> type's list (`NetLevel0`, `NetLevel1`, ... and `NetNumLevels`), the first
> one replacing the saved list. The release build keeps the retail table.

The command line can set any of the server's 27 settings as `-<setting>
<value>`, and the table includes `-NetLevel` and `-NetCALevel`. They write
the settings `NetLevel` and `NetCALevel`, which nothing reads: the levels
are `NetLevel0`, `NetLevel1`, ... (and `NetCALevel0`, ...), counted by
`NetNumLevels` (`NetCANumLevels`). The level list can only be set by the
wizard, or by editing `NetHost.txt`.

### Empty and placeholder sound names fill the console with errors
Object.lto · `src/game/ObjectDLL/ServerSoundMgr.cpp`, `RotatingWorldModel.cpp`, `AISounds.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-22,
> issue #64): `CServerSoundMgr::PlaySound` ignores an empty sound name and
> does not print an error (`ServerSoundMgr.cpp`). `GetSound` gives "no
> sound" for the placeholder `"x"` (`AISounds.cpp`). A sound name that is
> not found is still reported. The release build keeps the retail code.

The console shows `ERROR in CServerSoundMgr::PlaySound() - Couldn't play
sound ''`, one time or more, when some levels start. The sound name is
empty. The game plays nothing in its place, thus the only effect is the
error lines.

The cause is level objects that read a sound property into a string and do
not check for an empty value. `RotatingWorldModel::ReadProp` makes a string
from `BusySound`, `SpinUpSound` and `SpinDownSound` when the property is
there, also when it is empty. `StartSound` only checks for no string, not
for an empty one, and plays it (for example, `SetNormalRotation` plays the
busy sound when the level starts). The engine cannot find a file with no
name, and `CServerSoundMgr::PlaySound` prints the error. M07S01 gives two of
these lines when it starts. The fix is in `PlaySound`, thus it also covers
other callers that give an empty name.

`ATTRIBUTES/ServerSnd.txt` also gives `"x"` as the sound for some character
events: `CombAggr0` and `CombDef0` for `[Partner]`, all events but `Death`
and `Pain` for `[Frogman]`, and all events for `[Animal]` (the dog's and
the shark's last step). The entry stops `GetSound` at the character's own
set, thus the character does not use the lines of its nationality or its
sex. But `"x"` is not a file: the game plays it, and the console shows
`Couldn't play sound 'x'`.

### M05S04's tunnel fans name their sound with a bar in place of a backslash
`WORLDS/M05S04.dat` (NOLF.REZ, level data) · `src/game/ObjectDLL/ServerSoundMgr.cpp`, `RotatingWorldModel.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-23;
> related to issue #64): `CServerSoundMgr::PlaySound`
> (`ServerSoundMgr.cpp`) plays a sound name that has `|` with `\` in
> place of each `|`. It uses a copy of the name, thus the caller's name
> does not change. A sound name that is still not found is reported. The
> release build keeps the retail code, and the level data does not change.

This is a mistake in the level data, not in the code. In M05S04 (the
fourth level of "A Tenuous Lead"), two `RotatingWorldModel` objects,
`RotatingWorldModel2` and `RotatingWorldModel3`, are the tunnel fans. Their
`BusySound` property is `Snd\Amb|tunnelfan2.wav`. The `|` is where the path
separator `\` was meant. The sound file that was meant,
`SND\AMB\TUNNELFAN2.wav` (104,400 bytes), is in NOLF2.REZ. The `SoundFX`
objects `fan0` to `fan5` near the fans use the correct name.

The two fans have `StartOn` set, thus each plays its busy sound when the
level starts. The engine does not find a file with that name, so the fans
are silent, and the console shows two lines:
`ERROR in CServerSoundMgr::PlaySound() - Couldn't play sound 'Snd\Amb|tunnelfan2.wav'`.
Tested: a run of the retail game on M05S04 shows the two lines at the
start. The other rotating objects of the 102 worlds have correct sound
names.

### Text-only dialogue lines try to play a voice file
`src/game/ObjectDLL/Character.cpp` (`CCharacter::PlayDialogue`), `src/game/ClientRes/ClientRes.rc` (`IDS_TEXT_DIALOGUE_9000` to `9017`)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-25,
> refs issue #65): `PlayDialogue` does not play a voice file for a fixed
> list of text-only IDs (`IsTextOnlyDialogueId` in
> `src/game/Shared/SoundMgr.h`). It stops the current dialogue sound, as
> retail did, and shows the text. A voice file that is missing for any
> other ID is still reported. The release build keeps the retail code.

`CCharacter::PlayDialogue` does two things for each dialogue line. It plays
the voice file of the line's ID (`GetSoundFilenameFromId("Dialogue", id)`,
which is `Voice\<id>.wav`), and then it shows the ID's text in the dialogue
window. It does not know which lines have a voice.

Some lines are text only. `IDS_TEXT_DIALOGUE_9000` to `IDS_TEXT_DIALOGUE_9017`
(`ClientRes.rc`) are Cate's choices and her silent replies: `". . ."`,
`"(Question one.)"` to `"(Question eight.)"`, `"(Torture him.)"`,
`"(What now?)"`, `"(Which weapon would you like to practice with?)"` and
others. The worlds use them in the `Dialogue` and `Decisions` properties of
`CinematicTrigger` objects (M01S02, M01S03, M02S02, M03S01, M07S02, M07S03,
M13S02, T01S02, T01S03, T02S01, T03S01, T08S01). The weapon menu of T01S03
and T08S01 (`weaponchoice`) also gives four choices that are not dialogue:
4001, 4000 and 4008 (`IDS_WEAPON_2`, `IDS_WEAPON_1`, `IDS_WEAPON_9`, the
weapon names) and 37 (`IDS_NONE`, "None"). The player "says" the choice
that is picked, thus the game also plays its ID as a voice file.

No release of the game has a voice file for these IDs (we examined the
VOICE folder of 9 NOLF releases: EU, EU GOTY, USA, USA GOTY, German,
French, Spanish, Swedish and Italian). Thus the console shows two errors
for each such line, for example
`ERROR in CServerSoundMgr::PlaySound() - Couldn't play sound 'Voice\9017.wav'`
and the same from `CClientSoundMgr::PlaySound()`. The dialogue itself
works. Tested: in T01S03, in the modern build without the fix (this code
is retail), `trigger weaponchoice on` in the console, then the first
choice, gives four errors (`Voice\9017.wav` and `Voice\4001.wav`).

Not all missing voice files are of this type. Some lines with real text
have no voice file in any release, for example `IDS_DIALOGUE_13717` ("I
guess the blokes in the lab have something new to show you.", T01S03,
`guardconv2`). The modern build still reports these.

### The bare hands name sound files that are not in the game, and cache "Hands" as a texture
`ATTRIBUTES/WEAPONS.txt` (NOLF.REZ, attribute data) · `src/game/Shared/WeaponMgr.cpp` (`WEAPON::Cache`)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-28,
> refs issue #76): a data recipe
> (`src/modern/data/ATTRIBUTES/WEAPONS.txt.patch`) sets the five missing
> sounds of the four bare-hands weapons to `""`, which the game reads as
> "no sound". `WEAPON::Cache` does not cache a `PVSkin` of `"Hands"`
> (`WeaponMgr.cpp`). The release build keeps the retail code and data.

When a character gets a weapon, the server caches the files of the
weapon (`CHHWeaponModel::SetParent` calls `CWeapon::CacheFiles`, which
calls `WEAPON::Cache`). In a new game, the player gets the bare hands as
the default weapon (`CPlayerObj::AcquireDefaultWeapon`). With
`DebugLevel 1` or more, `error.log` then shows five lines:

```
LT ERROR: ILTServer::CacheFile returned LT_NOTFOUND (Hands)
LT ERROR: ILTServer::CacheFile returned LT_NOTFOUND (Guns\Snd\Karatechop\dryfire.wav)
LT ERROR: ILTServer::CacheFile returned LT_NOTFOUND (Guns\Snd\Karatechop\reload1.wav)
LT ERROR: ILTServer::CacheFile returned LT_NOTFOUND (Guns\Snd\Karatechop\select.wav)
LT ERROR: ILTServer::CacheFile returned LT_NOTFOUND (Guns\Snd\Karatechop\deselect.wav)
```

There are two causes.

The sounds are a mistake in the data. Four weapons of
`ATTRIBUTES/WEAPONS.txt` are bare hands: "Fisty cuffs" (`[Weapon18]`),
"Space Fists", "Scot Punch" and "Scot Slam". Each gives six sounds in
`Guns\Snd\Karatechop\`: `AltFireSnd` `altfire.wav`, `FireSnd`
`fire.wav`, `DryFireSnd` `dryfire.wav`, `ReloadSnd1` `reload1.wav`,
`SelectSnd` `select.wav` and `DeselectSnd` `deselect.wav`. The only file
in that folder is `GUNS/SND/KARATECHOP/FIRE.wav` (9,314 bytes, NOLF.REZ).
No other archive (NOLF2.REZ, NOLFU003.REZ, NOLFGOTY.REZ and the
`*CRES*` archives of the EU GOTY release) has a file in that folder.
`WEAPON::Cache` caches the fire, dry-fire, reload, select and deselect
sounds, but not the alternative-fire and silenced-fire sounds. Thus
`altfire.wav` is also missing, but it gives no error at load time. These
sounds never played, thus the only effect is the error lines.

`"Hands"` is a mistake in the code. It is the `PVSkin` of "Fisty cuffs"
and "Space Fists". The comment at the top of `WEAPONS.txt` tells that
`"Hands"` is a special value: "use the player-view hands texture
associated with the current player model style". The client knows this:
`CWeaponModel::CreateModel` and `CWeaponModel::SetupModel` put the hands
skin of the model style (or `MultiHands_pv.dtx` in multiplayer) in its
place. But `WEAPON::Cache`, on the server, does not know it, and caches
`Hands` as a texture file. The hands skin itself is correct in the game.

Other weapons also name sound files that are not in the game (for
example `Guns\Snd\Lighter\dryfire.wav`). These are not part of this
entry. The next entry (M-P5-29) fixes them.

Tested: a new game with `ErrorLog 1` and `DebugLevel 1`. The legacy
build gives the five lines in T01S01. The modern build gives none of
them.

### Data names files that are not in the game, and two names have typing mistakes
`WORLDS/*.dat` (level data), `ATTRIBUTES/WEAPONS.txt`, `SURFACE.txt`, `SERVERSND.txt`, `FX.txt` (attribute data) · `src/game/ObjectDLL/CachedFiles.cpp`, `ServerSoundMgr.cpp` (`CacheSounds`), `RotatingWorldModel.cpp` (`CacheFiles`)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-29,
> refs issue #88): a door with `CloseSound` `Snd\Doors\0wood_c.wav` uses
> `Snd\Doors\01wood_c.wav` (`Door.cpp`). Data recipes give the snow
> surface's melee sounds the snow impact sounds, give the wood surface's
> second motorcycle sound the first one, remove the German `Backup9`
> entry and the sleep gas impact's three pixie dust effects, and set the
> missing dry-fire and reload sounds to `""`. The pre-load list does not
> have `electro1.wav`. The engine does not log an empty name
> (`smgr.cpp`), and `CacheSounds` does not cache `"x"`. The release build
> keeps the retail code and data.

When a level starts, the server caches the files that the level and the
game will use (`ILTServer::CacheFile`). For each name that it does not
find, the engine writes `LT ERROR: ILTServer::CacheFile returned
LT_NOTFOUND (<name>)` to `error.log` (with `ErrorLog 1` and `DebugLevel 1`
or more). A player reported about 30 such names (issue #88). We examined
each name against all the archives of the EU Game of the Year release
(NOLF.REZ, NOLF2.REZ, NOLFGOTY.REZ, NOLFU003.REZ and the `*CRES*`
archives), with no difference in case.

Two names are typing mistakes. The correct file is in the game, but the
game does not play it:

* 1201 doors in 75 worlds (most of the single-player levels, the
  training levels and some multiplayer maps; NOLF.REZ, NOLF2.REZ,
  NOLFGOTY.REZ and NOLFU003.REZ) have `CloseSound` =
  `Snd\Doors\0wood_c.wav`. The default of the property is
  `Snd\Doors\01wood_c.wav` (`Door.cpp`), and the `OpenSound` of the same
  doors is `Snd\Doors\01wood_o.wav`. `SND\DOORS\01WOOD_C.wav` is in
  NOLF2.REZ; `0WOOD_C.wav` is not in any release. Thus these doors open
  with a sound and close with no sound.
* The snow surface (`[Surface16]`) gives `MeleeImpactSnd1` and `2` as
  `Guns\Snd\impacts\hand\snow\impact1.wav` and `impact2.wav`. The
  `IMPACTS\HAND` folder has only `FENCE`, `GEN`, `GLASS`, `METAL` and
  `WOOD`. The snow impact sounds are in `GUNS\SND\IMPACTS\SNOW\` (the
  bullet impact sounds of the same surface). Thus a melee hit on snow has
  no sound.

Other names are files that no release has. The data names a file that
was not made, and the game plays or shows nothing in its place:

* The wood surface's `MotorcycleSnd2` is `crosswood2.wav`. Only
  `CROSSWOOD1.wav` is in the game. The game picks one of the two sounds
  at random for each step of the motorcycle, thus half of the steps on
  wood have no sound. The metal surfaces give `crossmetal1.wav` for the
  two sounds.
* `[Germanic]` `Backup9` in `SERVERSND.txt` is `Backup10.wav`. The game
  has `BACKUP1` to `BACKUP9` for the German voice. The game picks one of
  the ten entries at random, thus one call in ten has no sound.
* The sleep gas impact (`ImpactFX31` in `FX.txt`) shows three pixie dust
  effects (`ScaleName7` to `ScaleName9`). Their sprites,
  `SFX\Particle\Spr\PixieDust1.spr` to `3`, are not in the game, thus
  these effects show nothing.
* `WEAPONS.txt` gives dry-fire and reload sounds that are not in the game
  to 19 weapons and gadgets: the crossbow, the speargun, the sunglasses,
  the code decoder, the briefcases, the poodle, the zipcord, the barrette,
  the lighter, the lipsticks, the perfumes and the decay. The bare hands
  are the same type of mistake (see the previous entry).
* `CachedFiles.cpp` (the pre-load list) has `Interfce\Snd\electro1.wav`.
  The folder name has a typing mistake, but `Interface\Snd\electro1.wav`
  is not in the game either.

Two more names are not files at all:

* An empty name. `RotatingWorldModel::ReadProp` makes a string from an
  empty sound property, and `CacheFiles` caches it (see "Empty and
  placeholder sound names fill the console with errors"). Other level
  objects (`Trigger`, `SoundFX`, `Lock`, `KeyData`, `Spawner`,
  `ScreenShake`, `ScaleSprite`) also do not check for an empty name.
  M07S01 gives 8 of these lines.
* `x`, the "no sound" entry of `SERVERSND.txt`. `CacheSounds` caches it.

Tested: M07S01 in the modern build with `ErrorLog 1` and `DebugLevel 3`.
Without the fix, `error.log` has 16 `CacheFile` lines; with it, none.

### Twelve worlds use a music theme that is not in the game
`WORLDS/T01S03.dat` and 11 other worlds (NOLF.REZ, NOLFGOTY.REZ, level data) · `0x0043fcd0` (lithtech.exe) · `src/engine/lithtech/clientmusic.cpp` (`CLTDirectMusicMgr::InitLevel`)

> **✅ FIXED in the modern build, the message only** (`NOLFSRC_MODERN`,
> MODERN.md M-P5-24): the error from `CLTDirectMusicMgr::InitLevel`
> (`clientmusic.cpp`) gives the path of the control file that it cannot
> read. It is still an error. These levels still have no level music, as
> in retail. The release build keeps the retail message, and the level
> data does not change.

This is a mistake in the level data. In 12 worlds, the `WorldProperties`
object has `MusicControlFile` = `Music\UrbanSpy\UrbanSpy.txt`. No release
of the game has a `Music\UrbanSpy` theme. It is not in the GOTY archives
(NOLF.REZ, NOLF2.REZ, nolfu003.rez, NOLFGOTY.REZ). It is also not in the
EU, USA, USA GOTY, German, French, Spanish, Swedish, Italian or Mac
releases. Thus there is nothing to restore.

| world | archive | where |
|---|---|---|
| `T01S03` | NOLF.REZ | "The Assignment", level 3 |
| `T03S01` | NOLF.REZ | "Care to Explain?", level 1 |
| `M08S02` | NOLF.REZ | "Safecracker", level 2 |
| `M11S02` | NOLF.REZ | "Low Earth Orbit", level 2 |
| `MULTI/ASSAULTMAP/01CONSTRUCTIONSITE_AM` | NOLF.REZ | multiplayer, assault |
| `MULTI/ASSAULTMAP/03MARRAKECH_AM` | NOLF.REZ | multiplayer, assault |
| `MULTI/ASSAULTMAP/04CITYINRUINS_AM` | NOLF.REZ | multiplayer, assault |
| `MULTI/ASSAULTMAP/06STORM_AM` | NOLF.REZ | multiplayer, assault |
| `MULTI/DEATHMATCH/001THEPAD_DM` | NOLF.REZ | multiplayer, deathmatch |
| `MULTI/DEATHMATCH/002REBAR_DM` | NOLF.REZ | multiplayer, deathmatch |
| `MULTI/DEATHMATCH/004LOTSABRICK_DM` | NOLF.REZ | multiplayer, deathmatch |
| `MULTI/DEATHMATCH/008INC2001_DM` | NOLFGOTY.REZ | multiplayer, deathmatch |

The paths are under `WORLDS/`. A later archive does not replace these
worlds. The other 90 worlds of the GOTY archives (102 in all) use a theme
that is in the game, or no theme. The list comes from a read of the object
list of each world, not from a search for the text.

When one of these levels starts, the server splits the property into the
directory `Music\UrbanSpy` and the file `UrbanSpy.txt`.
`CLTDirectMusicMgr::InitLevel` cannot read that file, and stops. The level
has no level music, and the console shows
`ERROR! Unable to read control file. (CLTDirectMusicMgr::InitLevel)`. The
message does not give the file, thus the cause is not clear.

### The default mouse buttons are bound by names that Windows can change
`0x00438140`, `0x00438470`, `0x00438ad0`, `0x00438d80` (lithtech.exe) · `src/engine/lithtech/clientinput.cpp` (`di_FindDeviceObject`, `cc_SaveInputBindings`), `diblit.cpp` (`di_AddDeviceObjectQ438`, `di_MatchObjectCallbackQ438`); `defctrls.cfg`, `defaults.cfg`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P1-33,
> issue #59): each mouse button has a fixed name by its number,
> `##button0` to `##button7` (`src/modern/engine/p1_mousebutton.cpp`). A
> binding finds the button by this name, by the name that DirectInput
> gives, or by the retail name `Button <N>`. The config save writes the
> fixed name, and the default controls use it. The release build keeps the
> retail code.

A binding names a device object (a key, an axis or a button) by its name.
The engine finds the object only by its name: `di_FindDeviceObject`
compares the name with the two names of each object that has a binding,
and `di_AddDeviceObject` compares it with the DirectInput name (`tszName`)
of each object of the device. A name that starts with `##` is different:
the engine finds that object by its type and position. The default
controls use such names for the keys (`##<code>`) and for the mouse axes
(`##x-axis`, `##y-axis`, and `##z-axis` for the wheel).

But the default controls (`defctrls.cfg`, `defaults.cfg`) bind the three
mouse buttons by their DirectInput names: `"Button 0"` (Fire), `"Button 1"`
(Activate) and `"Button 2"`. DirectInput gets these names from Windows. The
names are `Button 0` and so on with an English Windows, but Windows in
another language, or a mouse driver, can give other names. Then the button
bindings do not attach to a button, and the mouse buttons do nothing. The
config save (`cc_SaveInputBindings`, 0x00438d80) writes only the bindings
that are attached, thus `autoexec.cfg` loses the three lines when the game
stops. The mouse turns the view and the wheel operates, because their names
are fixed names.

The engine has fixed names for three buttons (`##Button 0` to
`##Button 2`, by type and data offset, 0x00438470), but the default
controls do not use them. Also, the config save writes the name that the
binding used, thus a binding made in Customize Controls is saved with the
DirectInput name. When that name has a character above 127, the binding
can also fail in Customize Controls (see the next entry).

### The console ends a command at some characters above 127
`0x0041b710` (lithtech.exe), `0x10005e24` (server.dll) · `src/engine/server/console.cpp` (`parse_Token`)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P1-33,
> issue #59): `parse_Token` gives the character to `iscntrl` as an
> `unsigned char`. The release build keeps the retail code.

The console parser tests each character of a command with `iscntrl(c)`,
and `c` is a signed `char`. Thus a character above 127 is a negative
number, and `iscntrl` uses it as an index into the type table of the C
library: it reads memory before the table. For some of these characters,
the bit for "control character" is set in that memory, and the parser ends
the command at the character. Which characters these are depends on the
data before the table in the program. In the file of the retail
lithtech.exe, 22 of the 128 characters have the bit, for example 0xDF
(German "ß" in code page 1252) and 0xE0 to 0xE2 (Russian "а" to "в" in code
page 1251). In the modern build before the fix, 41 characters have it, for
example 0xF3 (Spanish "ó"). The data can change while the program runs,
thus these lists are not certain.

Customize Controls binds a mouse button by its DirectInput name, with a
console command (`rangebind "Mouse" "<name>" ...`). When the name has one of
these characters, the command stops at that character. It then has too few
arguments, and it does nothing, without a message. The menu shows the new
binding, but the binding is not there: the button does nothing, and the
config save does not write it. Keys are not affected when they are bound,
because Customize Controls binds a key by its code (`##<code>`). But it
removes the old binding of a key by the key's name.

---

### After a mirror, the main view draws the mirror's translucent objects
`sub_10026728` (d3d.ren, the mirror pass) · `src/engine/d3d/w28_100256d0_qipni.cpp`; `sub_1004fbc0` (d3d.ren) · `src/engine/d3d/w7_100500a0_qip.cpp`

> **Not fixed in `d3d7.ren`.** The modern build's own renderers,
> `d3d9.ren` (the default) and `opengl.ren`, draw the mirrors with a
> second set of objects for the view through the mirror, so the main view
> keeps its own (MODERN.md, M-P0-07). `d3d7.ren` is the retail renderer
> and still has the problem.

`d3d.ren` draws a mirror from the middle of the main view's object pass
(`sub_1004fbc0`): after the solid and the chromakey objects, the mirror
hook (`g_1008ef80`) runs, and then the pass draws the translucent objects
from the renderer's object sets. The view through the mirror is a full
`r_FullDrawScene` (`sub_10029890`): each object type's PreFrame
(`sub_10050390`) and the visibility walk from the mirror fill the object
sets again, and its own `sub_1004fbc0` makes the draw sets (for example
`sub_1005d9c0`, which fills the set at +0x284) from them. These are the
sets that the main view's pass reads after the hook. Thus in a frame that
draws a mirror, the main view draws the translucent objects (sprites,
particle systems, translucent models and world models) that the mirror's
walk found in the mirror's small frustum, and not the ones that it found
itself. This was found in the code; it was not looked for in play.

### Inside a mirror, the screen's tint is applied twice
`sub_10026728` (d3d.ren, the mirror pass) and `sub_10029890` · `src/engine/d3d/w28_100256d0_qipni.cpp`

> **Not fixed in `d3d7.ren`.** The modern build's own renderers,
> `d3d9.ren` (the default) and `opengl.ren`, do not draw the screen
> passes in the view through a mirror (MODERN.md, M-P0-07). `d3d7.ren`
> is the retail renderer and still has the problem.

The view through a mirror is a full `r_FullDrawScene` (`sub_10029890`),
and that ends with the scene's light scale and light add passes
(`sub_10025db0`, `sub_10025890`): the tint of the whole screen, for
example the red of damage. The stencil test is still on, so they cover
the mirror's outline. Then the main view draws them again over the whole
screen. Thus a mirror gets the tint twice. A screenshot of M08S02's
puddle mirror while the player takes damage shows it: the puddle is much
redder than the rest of the screen.

### After a joystick button is bound, the next mouse click is lost
`CFolderCustomControls::Render` (CShell.dll) · `src/game/ClientShellDLL/FolderCustomControls.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P7-11):
> the folder waits for a release only when the control is a mouse button.

In Customize controls, when a control is captured, the folder ignores the
next release of a mouse button (`bEatMouseButtonUp`), so that the release of
the mouse button that was bound does not also select an action. The folder
does this for each control of the type "button", also a joystick button.
The release of a joystick button does not come to the folder, so the flag
stays set, and the folder ignores the release of the next mouse click. Thus,
after a joystick button is bound, the next click on an action does nothing.

### A screenshot BMP is not correct at some widths
`sub_10036e40` (d3d.ren, MakeScreenShot) · `src/engine/d3d/d3dblit.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): the BMP has the row
> padding, and `ScreenshotFormat png` gives a PNG
> (`src/modern/render/shotfile.h`; MODERN.md, M-P0-08).

F8 makes `d3d.ren` write the screen as a 24-bit BMP. It writes each pixel
with `fwrite(pPixel, 3, 1, fp)`, and a row has no more bytes. A BMP row
must be a multiple of 4 bytes long. Thus when the width is not a multiple
of 4 (1366 or 1365, say), each row is short by 1 to 3 bytes. A viewer reads
each row from the wrong position, thus it shows the picture sheared, or it
does not open the file because the file is too short. `bfSize` also counts
the rows without the padding. At the widths of the retail screen modes
(640, 800, 1024, ...) the rows need no padding, so this was not seen.
### A teleported AI is at the teleport point's height for one tick, then at the floor
`CAIHuman::HandleTeleport` (Object.lto) · `src/game/ObjectDLL/AIHuman.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-26):
> `HandleTeleport` puts the AI on the floor at once, with the floor test of
> `UpdateMovement`. The release build keeps the retail code.

A level script moves an AI with `msg <ai> (teleport <point>)`. `CAI::HandleTeleport`
moves the AI to the position of the `TeleportPoint`. When the point has
`MoveToFloor` (the default), `CAIHuman::HandleTeleport` only sets
`m_bPosDirty`. The move to the floor occurs in the next `UpdateMovement`,
in the next server tick. The server sends the two positions to the
clients, each as a teleport. Thus the AI shows at the height of the point
for one tick (10 to 16 ms), and then falls or rises to the floor. The
distance is the difference between the height of the point and the height
at which the AI stands.

Many cinematics teleport an AI into the shot at a camera cut. Example:
T01S02 (the first restaurant scene, Bruno and Cate at the table). The
dialogue `dialogue2`, line 3 (`10005`, the waiter), sends
`msg waiter (teleport tp0)` and moves the camera `cinema1` to `cama08`
with the same message. The waiter has `Dims` y 53 and stands at y -1099.
The point `tp0` is at y -1096. Thus the waiter comes into the shot 3 units
high and falls 3 units after one tick. Measured in the modern build, with
a temporary log on the server and on the client: teleport at 63.8166 s to
y -1096, then 16 ms later y -1099; the client received both positions.

The waiter also comes into view in the middle of the screen, from no
position: `cama08` is also the first shot of the scene (the trigger
`clean1`), and in that shot the waiter is not there. That is how the level
was made, and it is not a bug. The legacy build shows the same.

The animation of the waiter on the server is correct. A temporary log on
the server showed this: the waiter plays `3StGd` (index 206), and its time
increases in each update before and after the teleport. The AI that stays
at animation time 0 for all of the scene is not the waiter. It is
`researcher1` at (148, 56, -64), on a different floor, out of view. At
0.6 s it starts `St-Si` (index 268, stand to sit). Then `CAI::EngineMessageFn`
deactivates it (`OBJSTATE_AUTODEACTIVATE_NOW`, because the autosave is
done and the AI has no initial command and no cinematic). The server does
not update an inactive object, thus its animation time stays at 0. The
client does not know that the object is inactive and plays `St-Si` to the
end. This is the design of the engine, and the player does not see it in
this scene.

### The mission text stops in the dialogue window
`CInterfaceMgr::PostPlayingState` and `CInterfaceMgr::UpdateDialogueState` (CShell.dll) · `src/game/ClientShellDLL/InterfaceMgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-31):
> the mission text goes on in the dialogue window. The release build keeps
> the retail code.

The mission text (`CMissionText`) is the caption that the game types at
the start of a level, for example the time and the location. A level
script starts it with `msg player (MissionText <id>)`. The text shows, then
fades and goes. `CMissionText::Update` does this, from the frame time.

When the game goes from play to another state, `PostPlayingState` pauses
the mission text. This is correct for a menu, because the menu pauses the
game. It is also done for the dialogue window (a question with a list of
answers, `GS_DIALOGUE`), but this window does not pause the game:
`PreDialogueState` does not call `PauseGame`. `UpdateDialogueState` does
not update the mission text, but `CInterfaceMgr::Draw` draws it in all
states. Thus, when the window opens while the text shows, the text stays
on the screen and does not fade. It goes on when the window closes.

In M01S01, the first key of the camera `camera1` sends
`delay 2.0 (msg player (MissionText 6000))` (the time and the location of
the level). When the player skips the opening cinematic before the text
has gone, the clean-up message of `camera1` starts `cinema2` at once, and
`cinema2` asks "Would you like me to call out the targets for you?". The
text stays with the question until the player selects an answer (issue
#83). After the answer, the text fades and goes. Without the skip, the
text has gone before the question.

Seen in the legacy build: the cinematic skipped 3 s after it started,
while the text typed. The text (complete, at full brightness) stayed with
the question for more than 20 s, until the answer. The modern build
without the fix also showed it, with the text half-faded.

### With another field of view at the start, the overlays have the wrong size
`CInterfaceMgr::Init` and `CInterfaceMgr::UpdateOverlays` (CShell.dll) · `src/game/ClientShellDLL/InterfaceMgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P1-37):
> the overlays are scaled against the default field of view, 90 by 78
> degrees.

`CInterfaceMgr::Init` keeps the tangents of half of `FovX` and `FovY`
(`g_fFovXTan`, `g_fFovYTan`). Each frame, `UpdateOverlays` scales the
overlays (the sunglasses, the scope, the scuba mask, the space suit and
the camera) by the tangents of the camera's field of view, divided by
these. The overlays' own scales are for the default field of view, 90 by
78. Thus when `autoexec.cfg` sets another `FovX`, the overlays have the
wrong size: at `FovX` 120 they have the size for 90, which is too small
for the view. This was found in the code; it was not seen in play.

### Explosions outside a container use an unset container code
`CExplosionFX::CreateObject` (CShell.dll) · `src/game/ClientShellDLL/ExplosionFX.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> the container code starts as `CC_NO_CONTAINER`.

The explosion finds the container at its position, to give the code to
the impact effect. It sets `eCode` only when it is in a visible container.
In the open air, `eCode` keeps the value that was on the stack. The
impact effect gives the code to `CFXButeMgr::CreatePExplFX`, which makes
bubbles, with the colours of the liquid, when the code is a liquid. Thus
an explosion in the air can make bubbles, if the stack value is a liquid
code. Found by StenApp (issue #77; StenApp's fork of the Modernizer,
commit 3d8b83d).

### A rotating world model at angle 0 gives an unset light-animation percent
`RotatingWorldModel::UpdateNormalRotation` (Object.lto) · `src/game/ObjectDLL/RotatingWorldModel.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> the angle 0 gives 0 percent.

A rotating world model with light animations sets the frame of the
animations from its angle on the shadow axis. For shadow axis 1, 2 or 3,
the code sets `fPercent` only when the angle is not 0. At angle 0 (for
example, before the model moves), it gives the unset `fPercent` to
`SetLightAnimPercent`, which calculates the frames from it. Thus the
light animation can show an incorrect frame. Found by StenApp (issue
#77; commit 3d8b83d).

## Crashes and corruption: checks that are missing

### Warping onto a surface taller than 1024 rows overwrites the stack
`InternalWarpSurfaceToSurface` (lithtech.exe, 0x0040e120) · `src/engine/lithtech/clientinterface.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P3-23): the edge
> tables are static and hold 8192 rows; a taller destination is refused.

The software warp behind `WarpSurfaceToSurface*` (and the scaled draws that
fall back to it) builds a left and a right edge table for the polygon,
indexed by the destination's row, in two 1024-entry arrays on its stack. The
polygon is clipped to the destination first, so on a surface up to 1024 rows
high this holds; on a taller one (the screen at 1080p, 1440p or 4K) any warp
reaching below row 1023 writes past the arrays, over the function's own
arguments, and the call to the format's warp routine jumps to whatever its
pointer has become (a page fault at address 0). Retail's 2001 screens were
never that tall.

### `GetMovementData` reads one past its table, and the word there is a NaN
`GetMovementData` (Object.lto) · `src/game/ObjectDLL/AIMovement.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-01): the time is
> clamped to 0..1 and the last sample is used without a neighbour
> (`P5_GetMovementData`, `src/modern/object/p5_fixes.cpp`).

AI dodges and cover moves are driven by tables of distances sampled over the
animation (`s_afRifleShuffleLeft` ... `s_afPistolCornerLeft`, each `cData+1`
floats). The lookup interpolates between `afData[int(fTime*cData)]` and
`afData[int(fTime*cData+1)]`, with `fTime` the animation's time over its
length. When the animation reaches its end, `fTime` is 1.0 and the second
index is `cData+1`, one past the table. Its weight is 0, which hides the read
for most tables (the next table's first value follows), but not for the last
one: in every retail `OBJECT.lto` the word after `s_afPistolCornerLeft` is
`0xffffffff`, a NaN, and 0 times a NaN is a NaN. A pistol-armed AI finishing a
cover move to the left is moved by a NaN distance and vanishes. (An animation
of length 0 makes `fTime` 0/0, a NaN, with the same result.)

### Doors and switches with no move direction normalise a zero vector
`Door::InitialUpdate`, `Door::CalculateNewPos` (Object.lto) · `src/game/ObjectDLL/Door.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-03): a zero
> direction is left zero, a door already at its destination arrives, and a
> door loaded from a retail save gets its NaN direction and open position
> repaired (`src/modern/object/p5_fixes.cpp`).

`InitialUpdate` normalises `MoveDir` with `VEC_NORM`, which multiplies by
`1/|v|`: a zero vector becomes `0 * inf`, NaN in every component, and the open
position computed from it is NaN too. `Switch` declares `MoveDir` with a
default of (0, 0, 0). Opening such a door moves it towards a NaN position
(`CalculateNewPos` takes its `else` branch: the x87 compare with a NaN is
unordered), and `vNewPos == m_vOpenPos` is never true, so it never reaches
the open state. A `Switch` still sends its trigger message (that happens in
`SetOpening`), which is why such switches seem to work. `CalculateNewPos`
also normalises the remaining distance without a check, so a door that has
arrived, or does not move, computes NaNs as well. The NaNs are saved with the
game and come back on load.

### `FACEOBJECT` normalises a zero vector
`CPlayerObj::ProcessCommand` (Object.lto) · `src/game/ObjectDLL/PlayerObj.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-04): with no
> horizontal direction the player's rotation is left alone.

Turning the player to face an object, the direction is flattened to the
horizontal and normalised with `VEC_NORM`. An object straight above or below
the player leaves a zero vector, which becomes NaN, and the player's
rotation is set from it.

### `CCharacterFX::InitLocalPlayer` indexes the style table unchecked
`CCharacterFX::InitLocalPlayer` (CShell.dll) · `src/game/ClientShellDLL/CharacterFX.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-06): an invalid
> style falls back to the default one.

The player's model style comes from the server in the character's create
struct and goes straight into `CModelButeMgr::GetStyleName`, which returns
`m_aStyles[eStyle].m_szName` with no range check, and into
`GetPlayerHeadOffset`. `eModelStyleInvalid` is 0xFF, so an invalid style
reads 255 entries into a heap array that holds a handful.

### Player setup copies the skin and head settings into a 32-byte buffer
`CFolderPlayer::OnFocus` (CShell.dll) · `src/game/ClientShellDLL/FolderPlayer.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-09): the
> settings are compared where they are, without a copy.

Leaving the multiplayer player setup, the folder checks for changes by
copying each console value into `char szTemp[32]` and comparing. The model
and name copies are bounded (`SAFE_STRCPY`, which truncates them, so a long
one always reads as changed); `NetPlayerSkin` and `NetPlayerHead` are copied
with `GetConsoleString`, a plain `strcpy`, and hold "display name,file name"
pairs that are usually longer than 31 characters. In the shipped build's
stack frame the overrun lands in space only another branch uses, so it does
no visible harm there; another frame layout crashes.

### `CObjBase::InitFields` leaves `m_StandingLink` uninitialised
`0x10024802` (server.dll) · `src/engine/server/objtypes.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/objtypes.cpp` ties the link off like the other four. The
> release build keeps the retail setup.

Of the five links the function sets up, `m_StandingLink` (`+0x114`) is the
only one given its `m_pData` and not tied off, so an object that has never
stood on anything carries a link whose `m_pPrev`/`m_pNext` are whatever the
object bank's memory held. (It also ties off the link at `+0x060` twice,
which is harmless.)

### The fragment-record allocator passes a null to the list splice
`0x10023495` (server.dll) · `src/engine/server/netmgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> a record that cannot be allocated is not appended, and the fragment is
> dropped as an invalid one would be (`src/engine/server/netmgr.cpp`). The
> release build keeps the retail code.

When the six-record cap is not reached the function does `new CNetFragRec`,
and on failure (`xor %edi,%edi` at `0x100234f2`) both paths still call
`LMessageList::Append` with the result. `Append` writes through its argument
either way (`0x10024311`, `0x100242f5`), so running out of memory here is a
write through null, not a dropped fragment.

### `ws_AddClippedContact` divides by a dot product that can be zero
`0x10004512` (server.dll) · `src/engine/server/worldsim.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> a move parallel to the contact plane is left as it is
> (`src/engine/server/worldsim.cpp`). The release build keeps the division.

The divisor reduces to the dot product of the move with the contact plane's
normal. A move exactly parallel to a contact plane divides by zero, and the
infinity or NaN is copied into the object's position.

### `w_IsPolyBlocking` has no bounds checks
`0x10001cad` (server.dll) · `src/engine/server/worldsim.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> a polygon of more than 40 vertices, or a clip that would run past the
> 200-entry pool or pointer list, is answered as blocking, the safe mistake
> for a polygon already inside the sphere test
> (`src/engine/server/worldsim.cpp`). The release build keeps the retail
> code.

The clip pool (200 vertices) and the working pointer list (200) are
allocated across all six clip rounds and never reset, and the input list
holds 40 pointers filled straight from `m_nVertices`. A polygon with more than
40 vertices, or a clip sequence producing more than 200 new vertices, writes
past the end of the stack frame (`0x10001d36`-`0x10001e6d`).

### `at_Advance` divides by the last keyframe's time
`0x100012b6` (server.dll) · `src/engine/server/modelanim.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/modelanim.cpp` wraps a zero-length animation to time 0.
> The release build keeps the retail division.

A looping animation past its end wraps with `m_Cur.m_Time %= nLength`, where
`nLength` is the last keyframe's time. The only guard is `nKeyFrames > 1`, so
an animation with several keyframes all at time 0 divides by zero. (The
blend-percentage division just before it, `0x10001320`, does check.)

### `sm_WriteObjectFiles` dereferences the first file identifier unchecked
`0x10029087` (server.dll) · `src/engine/server/servercommon.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/servercommon.cpp` sends `0xffff` for a missing first
> identifier, as for the other two. The release build keeps the retail read.

Of the three file identifiers it sends, the first is read through
`m_pSData->m_pFiles[0]->m_FileID` (`0x10029092`) with no null test; the other
two are tested and replaced by `0xffff` when missing. An object with no model
faults here.

### `ci_SetLightRadius` does not check its object handle
`0x0040bf30` (lithtech.exe) · `src/engine/lithtech/clientinterface.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientinterface.cpp` returns on a null handle. The
> release build keeps the retail read.

Every other accessor in the client interface checks the handle for null; this
one reads the object type straight off it, so a null handle is a read of
address `0xbc`.

### `ci_GetSurfaceDims` writes through unchecked pointers
`0x0040cfd0` (lithtech.exe) · `src/engine/lithtech/clientinterface.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientinterface.cpp` zeroes only the outputs it was
> given. The release build keeps the retail writes.

Given a surface, it checks both output pointers and fills in whichever were
asked for. Given a null surface, it zeroes both without checking either.

### `ci_GetModelNodeName` refuses node 0 and does not terminate
`0x004363f0` (lithtech.exe) · `src/engine/lithtech/clientinterface.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> only the node-count bound refuses a node handle, and the copy is terminated
> (`src/engine/server/commonmodel.cpp`). The release build keeps the retail
> checks.

The node handle is tested against null before it is tested against the node
count, so node 0, a valid node, is refused as an invalid parameter. The copy
is `strncpy(pName, ..., maxLen - 1)` with nothing writing the terminator, so
a name of `maxLen - 1` characters or more comes back unterminated.

### The tree-path builder ignores the buffer length it is given
`0x100070b6` (server.dll) · `src/engine/server/filemgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the path is written with `_snprintf` bounded by `nOutLen`, always
> terminated, and one that does not fit is reported as a failure
> (`src/engine/server/filemgr.cpp`). The release build keeps the `sprintf`.

The fourth argument, `nOutLen`, is the size of the caller's buffer; the body
is `sprintf(pOutPath, "%s\\%s", pTree->m_szDir, pFilename)` and never reads
it, so a long path overruns the buffer (`cb_LoadServerObjects` passes 256
bytes).

### The object-DLL temp name: one copy unterminated, two unbounded
`0x1000e05b` (server.dll) · `src/engine/server/counter.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the `strncpy` copy is terminated, the temp-directory path is written with
> a bounded `_snprintf`, and the tree path goes through the bounded builder;
> a name that does not fit fails as a copy error would
> (`src/engine/server/counter.cpp`). The release build keeps the retail
> copies.

Extracting an object DLL to a temporary file, the `GetTempFileName` fallback
copies with `strncpy(pOutPath, sUnique, nOutLen - 1)` and nothing writes the
terminator, which `strncpy` does not add when the source fills the count. The
other two paths `sprintf` into the caller's buffer without any bound.

### `ServerMessage::ReadData` and `WriteData` bound-check a truncated size
`0x100260d9`, `0x1002616a` (server.dll) · `src/engine/server/servermsg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> both compare against the allocation's full 32-bit size
> (`src/engine/server/servermsg.cpp`). The release build keeps the 16-bit
> compares.

Both compare the position against `(uint16)m_Data.m_AllocSize`, a 16-bit
truncation of a 32-bit field (`0x1002619e`, `0x10026102`), while
`CPacket::WriteType` (`0x10013957`) compares the same field as a full 32-bit
value. Only the `0x1000`-byte cap on packets keeps it from mattering.

### Player names and chat are used as printf format strings
`0x100d7be0`, `0x100d6d40` (Object.lto) · `src/game/ObjectDLL/GameServerShell.cpp`;
`0x10103e10` (Object.lto) · `src/game/ObjectDLL/PlayerObj.cpp`;
`0x100343d0` (CShell.dll) · `src/game/ClientShellDLL/InterfaceMgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-01):
> `FilterFormatChars` (`src/game/Shared/CommonUtilities.cpp`) removes `%`
> from player names and chat on the server (`GameServerShell.cpp`,
> `PlayerObj.cpp`), from names and chat a client receives
> (`InterfaceMgr.cpp`, `src/modern/cshell/p6_multiplayer.cpp`), from the
> host's own session and player names (`FolderHost.cpp`, `FolderPlayer.cpp`)
> and from server and player names in the browser (`FolderJoin.cpp`). The
> release build keeps the retail code.

`CGameServerShell::OnMessage` passes the chat line a client sent straight
to `g_pLTServer->CPrint(szString)` as the format (`MID_PLAYER_MESSAGE`, the
team and ghost variants alike), then relays it to every client, whose
`CMessageMgr::AddLine` does `g_pLTClient->CPrint(pStr)` with it. Player
names travel the same way: `CInterfaceMgr::OnMessage` formats them into
the kill, score and join messages and prints the result with
`CPrint(GetStringData(hStr))`. A `%n` in a name or chat line writes
through whatever the stack holds, on the server and on every client: in
the release build, a client named `Retail%n%s` joining and chatting
`%n%n%n%n%s%s%s%s` crashed the host with a write access violation inside
the engine's formatter (tested with two copies of the game on one docker
network). This is the publicly documented LithTech format-string
vulnerability.

### The server browser indexes an option table with a value from the network
`0x1001e330` (CShell.dll) · `src/game/ClientShellDLL/FolderJoin.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-02):
> `CFolderJoin::UpdateOptions` treats a value outside the table as 0. The
> release build keeps the retail code.

For a toggle or cycle option, the value a server reports in its GameSpy
reply is used as an index, `pOpt->nStringId[nVal]`, into a five-entry
array (`SO_MAX_STRINGS`), and the string ID found there is loaded and
shown. Any server, or anything answering the browser's query, can make the
browser read past the array.

### The dedicated server's console prints text as a format
`0x00404cc0` (NolfServ.exe), called from `0x00405300` and `0x00406090` · `src/engine/nolfserv/ServerDlg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-14):
> `CServerDlg::UpdateUI` and `OnConsoleSend` pass their text with a `"%s"`
> format. The release build keeps the retail calls.

`CServerDlg::WriteConsoleString` is printf-style, and its two callers with
text from outside pass that text as the format: `UpdateUI`, every line of
the engine's and the game's console output (which carries player names),
and `OnConsoleSend`, the command the operator typed. A `%` in a line is read
as a conversion: `%s` and `%n` in a player's name read and write through
whatever the stack holds. (The same flaw as the game's own,
[Player names and chat are used as printf format strings](#player-names-and-chat-are-used-as-printf-format-strings),
on the dedicated server's side.)

### The dedicated server's console line can lose its terminator
`0x00404cc0` (NolfServ.exe) · `src/engine/nolfserv/ServerDlg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-14):
> the formatted line is cut to 497 characters, terminated, before the line
> end is added. The release build keeps the retail buffer handling.

`WriteConsoleString` formats into a 500-byte buffer with `_vsnprintf(str,
499, ...)`, which leaves the buffer without a terminating zero when the
text is 499 characters or more; the `strlen` that follows then runs past
it, and the `strcat` of `"\r\n"` writes past the buffer's end for a line
of 498 characters or more.

### The dedicated server fills the game's option table unbounded
`0x00404902` (NolfServ.exe, in `CServerDlg::DoHost`) · `src/engine/nolfserv/ServerDlg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-14):
> `DoHost` stops at the table's 20 entries. The release build keeps the
> retail loop.

`DoHost` copies one value per server option of
`Attributes\ServerOptions.txt` into the `NetGame` it hands the game,
whose `m_fOptions` has room for `MAX_GAME_OPTIONS` (20), with no check. The
retail file has 17 options; a modified one with more than 20 overwrites
the level count and the levels that follow the table.

---

### The loading screen draws from a second thread while the main thread uses the renderer
`CLoadingScreen::RunThread` (CShell.dll) · `src/game/ClientShellDLL/LoadingScreen.cpp`; `RenderDLLSetup` (d3d.ren, `0x10021410`) · `src/engine/d3d/w26_10020fd0_osoiqip.cpp`

> **Not fixed in `d3d7.ren`.** The modern build's own renderers,
> `d3d9.ren` (the default) and `opengl.ren`, let one thread in at a time
> (MODERN.md, M-P0-06). `d3d7.ren` is the retail renderer and still has
> the problem.

`CLoadingScreen::Resume` starts a thread that draws the loading screen
about ten times a second (`ClearScreen`, `Start3D`, the interface effects,
2D, `FlipScreen`) while the main thread loads the level. During the load
the main thread also calls the renderer: it binds textures, makes surfaces
and makes the world's render context. Nothing in the game, the engine or
`d3d.ren` stops the two threads from being in the renderer at the same
time, and `d3d.ren` sets its DirectDraw cooperative level without
`DDSCL_MULTITHREADED`. Thus the two threads can change the renderer's
state and call DirectDraw and Direct3D at the same time. The playtests of
the modern build's debug renderer show this at each level load.

### `CPolyGridFX::PrecalculatePlasma` uses the height as the row stride
`CPolyGridFX::PrecalculatePlasma` (CShell.dll) · `src/game/ClientShellDLL/PolyGridFX.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> the row stride is the width.

The distance grid is `width*height` bytes, and the other code reads it in
rows of `width`. The loop that fills it writes `m_DistanceGrid[y*height+x]`.
When the grid is wider than it is high, the loop writes past the end of
the heap buffer. When it is higher than it is wide, some bytes stay unset
and the plasma pattern is not correct. A square grid is correct. Found by
StenApp (issue #77; StenApp's fork of the Modernizer, commit 3d8b83d).

### `CBareList::InsertAfter` and `InsertBefore` use a null neighbour
`CBareList::InsertAfter`, `CBareList::InsertBefore` (CShell.dll, Object.lto) · `src/game/Shared/BareList.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> the functions return after `InsertFirst` or `InsertLast`.

With a null neighbour, each function adds the item at the start or at
the end of the list, as its comment says. Then it does not return: it
reads through the null neighbour, and the game crashes. No caller in
the game gives a null neighbour (`CTeamMgr`'s sorts give a list item),
thus this does not occur in play. Found by StenApp (issue #77; commit
3d8b83d).

### `CDestructible::AddGear` does not check the gear entry
`CDestructible::AddGear` (Object.lto) · `src/game/ObjectDLL/Destructible.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> an ID with no gear entry adds no gear, and the range message prints
> the ID as a number.

`AddGear` accepts a gear ID from 0 to 9 (`MAX_GEAR_ITEMS`), but the
retail `WEAPONS.txt` has 8 gear entries. For an ID with no entry,
`CWeaponMgr::GetGear` returns null. `AddGear` checks the pointer for
`bExclusive`, but not for `fArmor`, which it reads next. The other
functions that read gear entries check the pointer. Also, the message for
an ID out of range prints the ID with `%s`: `CPrint` reads the number as
the address of a string. Found by StenApp (issue #77; commit 3d8b83d);
the `%s` was found during the check of that change.

### The team summary reads one before its control table
`CFolderMultiSummary::OnFocus` (CShell.dll) · `src/game/ClientShellDLL/FolderMultiSummary.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> with no rows, there is no last row.

In a team game, the summary makes a row of controls for each pair of
players, and keeps the last row in `pLastCtrl`. `Render` draws the team
box from the first row to the last row. When no player is on team 1 or
team 2, there are no rows, and `pLastCtrl` gets `pCtrls[-1]`: a value
from the stack before the array. `Render` then calls `GetPos` on it.
Found by StenApp (issue #77; commit 3d8b83d).

### `CAIHuman::HitSwitch` formats a string with a missing argument
`CAIHuman::HitSwitch` (Object.lto) · `src/game/ObjectDLL/AIHumanReactions.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> the command is `ATTACK FIRSTSOUND=TRUE` or `FALSE`, from
> `bIndividual`.

When an AI has the "hit switch" reaction and no switch is near, it
attacks. The format is `"TARGET (%s);ATTACK %s"`, with one argument.
`sprintf` reads the second string from the next stack value. If that
value is not the address of a string, the server can crash. Else it adds
that text to the AI command. Each other reaction in this file that falls
back to `ATTACK` gives `FIRSTSOUND=%s` with `bIndividual ? "TRUE" :
"FALSE"`. Thus that is the argument the code was to have. With the fix,
an AI that reacts alone can play its first attack sound, as with the
other reactions. Found by StenApp (issue #77; StenApp's fork of the
Modernizer, commit 40664ad). StenApp's fix removes the second `%s`.

### Time of day: when no ramp holds the hour, the ramp index is unset
`CGameServerShell::UpdateTimeOfDay` (Object.lto) · `src/game/ObjectDLL/GameServerShell.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P5-27):
> when no ramp holds the hour, the last ramp and the current colour stay.

This code runs only when the server variable `WorldTimeSpeed` is not -1
(the default is -1). It finds the time ramp that holds the hour, and sets
`iCurRamp` and the colour from it. No ramp holds the hour when there are
no ramps, or when the hour is after the last ramp (the code does not go
from the last ramp to the first). Then `iCurRamp` and the colour are
unset. The next loop sends the trigger messages of the ramps from
`m_iPrevRamp` to `iCurRamp`. With an unset `iCurRamp` it can read past
the ramp table, or not stop. With no ramps it divides by 0. Found by
StenApp (issue #77; commit 3d8b83d).

## Leaks

### `ci_GetRenderModes` never closes its find handle
`0x0042de00` (lithtech.exe) · `src/engine/lithtech/clientinterface.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientinterface.cpp` closes it after the walk. The
> release build keeps the leak.

It walks every `*.ren` beside the executable with `_findfirst`/`_findnext`
and has no `_findclose` on any path.

### `CLTDirectMusicMgr::InitLevel` leaks the path it built when the control file will not open
`0x0043fcd0` (lithtech.exe) · `src/engine/lithtech/clientmusic.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientmusic.cpp` frees the path on the failure path
> too. The release build keeps the leak.

For a control-file name with no directory, the function allocates a full path
(`0x0043fde5`) and frees it only when the reader's `Init` succeeds
(`0x0043fecb`). The failure path returns at `0x0043fec8` without freeing it.

### `streamsim_Open` leaks the file when the stream cannot be allocated
`0x10035a8d` (server.dll) · `src/engine/server/streamsim.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/streamsim.cpp` closes the file when the stream cannot
> be allocated. The release build keeps the leak.

`fopen` succeeds, the stream object fails to allocate, and the function
returns null without closing the file.

### `se_ModelHashCleanup` uses a global instead of its argument, and leaks
`0x1002af75` (server.dll) · `src/engine/server/serverengine.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> the record is freed whether or not a manager is left
> (`src/engine/server/serverengine.cpp`). The hash is still reached through
> the global, which is null once the manager has gone, where the record's
> copy would dangle. The release build keeps the leak.

The callback exists to free a dependency record, using the manager it is
handed. It reads the global manager pointer (`0x10058bf0`) instead, and when
that is null the whole body is skipped, so the eight-byte record is lost.
(`se_LoadChildModel` stores the manager in the record, and nothing reads it.)

### The server's setup wizard never closes its find handle
`0x00409870` (NolfServ.exe, `CWizardDlg::CWizardDlg`) · `src/engine/nolfserv/WizardDlg.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P6-14):
> the search is closed once it has answered. The release build keeps the
> leak.

To decide whether to show its customization page, the wizard looks for a
`.rez` file in the `Custom` folder with `_findfirst`, and never calls
`_findclose` on the handle it gets back.

### Each start leaves an empty file in the temp folder
`0x0042e110` (lithtech.exe) · `src/engine/lithtech/clientdsi.cpp`;
`0x1000e05b` (server.dll) · `src/engine/server/counter.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P1-32):
> when the second copy fails, the function deletes the file that
> `GetTempFileName` made. The release build keeps the empty files.

The engine copies each game DLL out of the resource files into the Windows
temp folder, and loads it from there. If the copy to `<temp>\<name>`
fails, the function gets a new name from `GetTempFileName` and copies to
that name. `GetTempFileName` makes the file. If this second copy also
fails, the function returns the error and does not delete the file.

The client always asks for `cresl.dll`, and no resource file has it. Thus
each start of the game adds one empty file, `cre<hex>.tmp`, to the temp
folder. The server's function (`object.lto`, `sres.dll`) has the same
mistake, but its files are always there.

Not changed: a copy to a new name that succeeds also stays in the temp
folder after the game stops. The engine makes such a copy when a second
game runs at the same time, because the first game uses `<temp>\<name>`.

### Game strings and menu controls that are not freed
Many functions · the files below

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-30, refs issue
> #87): each place frees what it made. The release build keeps the leaks.

An `HSTRING` from `CreateString`, `FormatString`, `CopyString` or
`ReadFromMessageHString` stays allocated until the code gives it to
`FreeString`. The functions that take an `HSTRING` and keep the text (a
menu control's `AddString`, `CMessageMgr::AddLine`, a message's
`WriteToMessageHString`) make a copy or write the text, thus the caller
must free its string. At the end of a world and at shutdown, the engine
writes each string that is not free to the log (`Unfreed string: <text>`,
with `DebugLevel` 3 or more). StenApp found most of these places in a log
of the retail game (issue #87).

| File | Function | What is not freed |
| --- | --- | --- |
| `src/game/ClientShellDLL/BaseSelectionFolder.cpp` | `CBaseSelectionFolder::ClearSlots` | each slot (a group control with a bitmap and a text control, which holds the item name). It is removed from the folder's control list, but not deleted. `RemoveFromSlot` deletes a slot in the same way that the modern `ClearSlots` does now. The item names in the log of issue #87 (`Sunglasses`, `Code Breaker`) are almost certainly from here |
| `src/game/ClientShellDLL/FolderSummary.cpp` | `CFolderSummary::UpdateData` (the mission summary) | the "found" line of the intelligence items (`IDS_SUMMARY_FOUND`) |
| `src/game/ClientShellDLL/FolderStats.cpp` | `CFolderStats::UpdateData` | the "found" line of the intelligence items (`IDS_STAT_FOUND`) |
| `src/game/ClientShellDLL/FolderMain.cpp` | `CFolderMain::AddLink` | a string that the function makes and does not use. The modern build does not make it |
| `src/game/ClientShellDLL/GameClientShell.cpp` | `HandleWeaponPickup`, `HandleGearPickup`, `HandleModPickup`, `HandleAmmoPickup` | the pickup message (`IDS_GUNPICKUP` and the others). The functions free the item name, but not the message |
| `src/game/ClientShellDLL/InterfaceResMgr.cpp` | the two `CInterfaceResMgr::CreateSurfaceFromString` overloads that take a string ID or a `char*` | the temporary string. The `FreeString` call is after the `return`, thus it never runs |
| `src/game/ClientShellDLL/JoystickAxis.cpp` | `CJoystickAxisBase::BuildAxisOption`, `CreateAxisArray` | the control's label, and the name of the "none" axis (the control and `Init` copy them) |
| `src/game/ClientShellDLL/BaseFolder.cpp` | `CBaseFolder::CreateContinue` | the label, when the Continue control is there already (the path that makes a new control frees it) |
| `src/game/ObjectDLL/AIUtils.h` | the constructors of the alignment classes (`AI_BAD_Hero`, `AI_GOOD_Dog`, ...) | the base class's attribute template name. The base constructor makes it (`Hero`, `Dog`), and the alignment constructor puts a new name in its place. This gave the bare names in the log (`Hero`, `Scotsman`, `WinterGuard`) |
| `src/game/ObjectDLL/AI.cpp` | `CAI::Load` | the attribute template name from the constructor (`Poodle`), which the loaded name replaces |
| `src/game/ObjectDLL/CinematicTrigger.cpp` | `~CinematicTrigger` | the dialogue IDs (`m_hstrDialogue`). The destructor frees each other string of the trigger. This gave the numbers in the log (`12966` to `12993` in issue #87; `10000` to `10101` in T01S01) |
| `src/game/ObjectDLL/GameServerShell.h`, `GameServerShell.cpp`, `WorldProperties.cpp` | `~TimeRamp`, `CGameServerShell::Load`, `WorldProperties::ReadProp` | the time ramps' target names (at shutdown), and both strings of each ramp when a new world or a saved game gives new ones. The ramps are in the server shell, which stays from world to world |
| `src/game/ObjectDLL/KeyPad.cpp` | `~KeyPad` | the pick sound name (`m_hstrPickSound`) |
| `src/game/ObjectDLL/KeyFramer.cpp` | `KeyFramer::Save` | the copy of the command string that it writes to the save |
| `src/game/ObjectDLL/Attachments.cpp` | `CAttachmentPosition::Load` | a name that the position has before the load. The player's right hand gets `Fisty Cuffs` in the constructor of `CPlayerAttachments` |
| `src/lithshared/stdlith/stringholder.cpp` | `CStringHolder::AddString` | a new buffer, when `m_Strings.Append` fails. The line that must free it is `theString.m_pString;`, which does nothing. `Append` fails only when there is no memory |

Not changed: `BaseFolder.cpp` and `FolderJoin.cpp` do not free the demo
version string (`hDemoBuildVersion`), but only a demo build (`_DEMO`)
compiles that code, and no build of this project defines `_DEMO`.
`CMessageMgr::AddLine` does not free the pickup icon when
`PickupMessageDuration` is 0 or less. That is a surface, not a string,
and the retail settings do not set it.

---

## Memory freed the wrong way

### Arrays freed with `delete` or `dfree`
Many functions · the files below

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): each place uses
> `delete []`. The release build keeps `delete`.

A block from `new T[n]` must be freed with `delete []`. These places free
it with `delete`, or with the engine's `dfree`. In C++ that is undefined
behaviour.

In the retail game it does no damage. Each `T` is plain data or a class
with no destructor, so VC6 puts no element count before the array, and
`delete` and `delete []` both call `operator delete` with the same
address. The engine's `operator delete` and `dfree` free into the same
heap. The modern build gives the same machine code, except in the two
`dfree` calls, which become a call to `operator delete`. A checking tool,
such as AddressSanitizer, reports the mismatch.

| File | Function | Array |
| --- | --- | --- |
| `src/lithshared/ButeMgr/butemgr.cpp` | `CButeMgr::Save` | the `strstream` buffer (`ss.str()`), two places |
| `src/LT2/lithshared/incs/butemgr.h` (and its copy in `butemgr/`) | the three `CButeMgr::Parse` overloads that decrypt | the decrypt buffer |
| `src/engine/launcher/dib.cpp` | `CDib::InitPcx` (two), `InitPid`, `InitRid` | the file data and the PCX scan line |
| `src/engine/lithtech/clientinput.cpp` | `~SInputBinding` (`0x004369cc`); `input_StartDeviceTrack`, `input_EndDeviceTrack` | the action name; the device's object table and data formats |
| `src/engine/lithtech/warpblit.cpp` | the bind-node free (`0x004368de`) | the action name |
| `src/engine/lithtech/dmextra.cpp` | `CLTDirectMusicMgr::SetWorkingDirectory`, `CDMSegment::SetName`, the segment and style teardown | the two directory names; segment and style names |
| `src/engine/lithtech/cltcursor.cpp` | `~CDMSegmentRecord`, `~CDMUnknown58Record` | the record name |
| `src/engine/lithtech/clientsoundmgr.cpp` | `Free3DVoices`, `FreeSWVoices` | the voice tables (`dfree`) |
| `src/engine/server/commonmodel.cpp` | `Model::FreeFilename` (server.dll `0x10017b4a`) | the model file name |
| `src/lithshared/rezmgr/rezmgr2.cpp` | `~CRezMgr` | each chunk of resource items |
| `src/lithshared/ztools/ptctdt.cpp` | `zPTree::cleanup` | a node's symbol |
| `src/lithshared/MFCStub/mfcs_string.cpp` | `CString::ExpandBuffer`, `ShrinkBuffer` | the old string buffer |
| `src/lithshared/stdlith/stringholder.cpp` | `CStringHolder::ClearStrings` | each string bank (M-P5-30, refs issue #87) |

The device's object table (`clientinput.cpp`) is a `DIObjectRow` array
that the device keeps as `uint8*`. The modern build allocates it as a
`uint8` array of the same size, so that `delete []` frees it as the type
it has.

Not changed: `src/game/Shared/DebugMgr.cpp` has the same mistake twice,
but no build compiles it. Some files allocate a name with `::operator new`
and free it with `delete` (`rezfile.cpp`, `rezdir.cpp`, `rezmgr2.cpp`,
`tcpdriver.cpp`). These are not arrays, and for a `char*` that `delete`
compiles to the same call as `::operator delete`, so the pair does what it
must.

---

## Wrong diagnostics

Minor: these change what the engine reports, not what it does.

### A sound that the game killed is reported as unfreed
`0x100347a4` `sm_EndWorldD` (server.dll) · `src/engine/server/smgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-30, refs issue
> #87): a killed sound is freed without the report. The release build
> keeps the report.

At the end of a world, the server frees each sound that remains. With
`DebugLevel` 3 or more, it first writes `Unfreed sound file (server)
<file>` for each sound with a handle (`PLAYSOUND_GETHANDLE`). But
`KillSound` and `KillSoundLoop` only set the sound's kill flag
(`m_bKill`). The server's next update frees the sound. The game kills
many sounds in the destructors of its objects (`KeyPad` and others),
which run when the world ends, thus no update comes before the report.
Thus the log names sounds that the game freed correctly. The modern
build does not report a sound that has the kill flag. A sound that the
game did not kill is reported as before. Found by StenApp (issue #87).

### Error messages that name the wrong function

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): every one in the
> table reports its own name (`src/engine/lithtech/clientinterface.cpp`,
> `clientphysics.cpp`, `src/engine/server/servermessage.cpp`, and
> `commonmodel.cpp`'s twin of `ci_GetModelNodeName`), and
> `CPhysicsLT::SetObjectDims`'s first check uses the client's debug level.
> The release build keeps the retail names.

The engine's parameter checks report through a macro taking the function's
own name. These were written by copying a neighbour, and the name was never
changed:

| function | address | reports itself as |
|---|---|---|
| `ci_GetParticleTotalLifetime` | `0x0040b750` (lithtech.exe) | `CLTClient::GetParticleLifetime` |
| `ci_FreeServiceList` | `0x004081e0` (lithtech.exe) | `CLTClient::GetServiceList` |
| `ci_SetSurfaceAlpha` | `0x0040ecc0` (lithtech.exe) | `ILTClient::GetSurfaceAlpha` |
| `ci_UnoptimizeSurface` | `0x0040cdf0` (lithtech.exe) | `OptimizeSurface` |
| `ci_RenderObjects` | `0x00408f90` (lithtech.exe) | `RenderCamera`, at three of its four checks |
| `ci_GetModelNodeName` | `0x004363f0` (lithtech.exe) | `GetNextModelNode`, at both |
| `CPhysicsLT::SetObjectDims` | `0x00405000` (lithtech.exe) | `SPhysicsLT::SetObjectDims`, at the first check (which also uses the server's debug level, 2, where the next uses the client's 1) |
| `CLTServer::UnloadModel`, `UnloadTexture` | server.dll | `ThreadLoadTexture`, in both |

### Checks reported at the wrong debug level

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): all three report
> at 1, like their siblings (`src/engine/lithtech/clientinterface.cpp`,
> `ScaleSurfaceToSurface`'s internal half included). The release build
> keeps the retail levels.

A check's message prints only when `g_DebugLevel` is at least the level it
names, and in the client interface that is almost always 1:

* `ci_ScaleSurfaceToSurface` (`0x0040dc50`) reports at 4, where its seven
  siblings in the blit family use 1.
* `ci_RenderCamera` (`0x00408ea0`) reports all three checks at 15, which
  nothing sets, so they can never print.
* `ci_GetPolyGridInfo` (`0x0040bc80`) reports at 0, so it always prints.

### The value-returning readers quote the shutdown message
`0x0041f150`-`0x0041fbd0` (lithtech.exe), and their server.dll twins ·
`src/engine/server/csbase.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`): the two error
> macros they use pass the single space every other check passes
> (`src/engine/server/de_error.h`). The release build keeps the retail
> description.

`ILTCSBase`'s error reporter takes a description as its last argument. Every
method returning `LTRESULT` passes a single space; every method returning
void or a value passes the engine's pending shutdown-message buffer (the one
`ci_Shutdown` hands to `ci_ShutdownWithMessage`). It is empty in practice; if
a shutdown message were ever pending, all twenty-nine of those errors would
quote it.

### A light with no light animation gives two errors in each frame
`CLightFX::CreateObject`, `CLightFX::Update` (CShell.dll) · `src/game/ClientShellDLL/LightFX.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-32, refs issue
> #81): `CLightFX` does not call `GetLightAnimInfo` and
> `SetLightAnimInfo` when its handle is `INVALID_LIGHT_ANIM`. The release
> build keeps the retail calls.

`CLightFX` is the client's dynamic light. A light can have a light
animation (a lightmap animation that the preprocessor made), and then
`CLightFX` sends its radius and colour to the animation through the
engine's `ILTLightAnim`. A light with no animation has the handle
`INVALID_LIGHT_ANIM` (0xFFFFFFFF). The fire effect (`CFireFX`, the light
of a `Fire` object with `CreateLight`) always makes its light with this
handle. A `ClientLightFX` whose animation the server does not find also
gets it.

`CreateObject` (one time) and `Update` (in each frame) call
`GetLightAnimInfo` and `SetLightAnimInfo` with the handle and do not
examine it first. The engine (`ClientLightAnimLT`, `lithtech.exe`
`0x00406580` and `0x00404af0`) refuses the handle, which is not less than
the number of light animations, and with `DebugLevel` 2 or more writes
these two lines to `error.log`:

```
LT ERROR: ClientLightAnimLT::GetLightAnimInfo returned LT_INVALIDPARAMS ( )
LT ERROR: ClientLightAnimLT::SetLightAnimInfo returned LT_INVALIDPARAMS ( )
```

Thus each fire with a light gives two lines in each frame. Nothing else
occurs: the engine changes nothing, and `CLightFX` sets the radius and
the colour of its light object itself. The destructor of `CLightFX`
already examines the handle before it makes the same two calls. This does
not depend on the renderer. Fires with a light are in seven
single-player worlds (M01S04, M05S01, M05S02, M05S05, M07S01, M08S02,
M09S03) and in two multiplayer worlds (Treetop Assault, Ruins). In
M07S01, with the opening cinematic skipped and 30 s of play, the legacy
build wrote about 1,580 of each line. Reported by StenApp (issue #81).

### An attachment whose child is not visible gives an error in each frame
`0x00462080` `rs_ProcessAttachment`, `0x00434cd0` `SharedCommonLT::GetAttachments`, `0x00405cf0` `ClientCommonLT::GetAttachmentObjects` (lithtech.exe) · `src/engine/lithtech/clientrender.cpp`, `src/engine/server/sharedcommon.cpp`, `src/engine/lithtech/cltapi.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, MODERN.md M-P0-09,
> refs issue #79): `rs_ProcessAttachment` looks for the child first and
> returns null without the report when the client does not have it.
> `GetAttachments` sets `g_nQuietAttachmentLookup` while it looks up its
> attachments, and `GetAttachmentObjects` then does not report a missing
> object. The release build keeps the retail code.

The server does not send an object that is not visible (no `FLAG_VISIBLE`,
no `FLAG_FORCECLIENTUPDATE`) to the clients. But it sends all the
attachments of an object, also an attachment whose child is not visible.
On the client, `GetAttachmentObjects` looks up the parent and the child of
an attachment in the object table. For such a child, it does not find the
object and reports `LT_NOTINITIALIZED` at debug level 1.

Two callers do this in each frame for each attachment of the player:

* `rs_ProcessAttachment` (through `ILTClient::ProcessAttachments`, which
  `CGameClientShell` and `CCharacterFX` call in each frame) asks for the
  transform of the attachment (`GetAttachmentTransform`, which calls
  `GetAttachmentObjects`) before it looks for the child.
* `GetAttachments` (from `CGameClientShell::HideShowAttachments` and
  `CBodyFX`) calls `GetAttachmentObjects` for each attachment.

Both callers then skip the attachment, which is correct. Only the report is
wrong. The player's hand-held weapon model (`CHHWeaponModel`, on the
`RightHand` socket) has no model for the bare hands (`HHModel = ""` in
`ATTRIBUTES/WEAPONS.txt`), thus `CHHWeaponModel::Setup` removes its
`FLAG_VISIBLE`. The player has the bare hands at the start of a new game.
With `DebugLevel 1` or more and `ErrorLog 1`, `error.log` then gets this
line one or more times in each frame, until the player selects a weapon
that has a hand-held model:

```
LT ERROR: ClientCommonLT::GetAttachmentObjects returned 73 ( )
```

In a scripted run of T01S01 and T01S02 (about two minutes), the legacy
build wrote 4,612 of these lines. A player's log (issue #79) had 184,019
of them in 189,175 lines.

### A level exit from the screen fade starts the loading screen inside the frame's 3D block
`CInterfaceMgr::UpdateScreenFade`, `CLoadingScreen::Show` (CShell.dll) · `src/game/ClientShellDLL/InterfaceMgr.cpp`, `src/game/ClientShellDLL/LoadingScreen.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-33, refs issue
> #80): `UpdateScreenFade` asks for the exit, and
> `CGameClientShell::RenderCamera` does it after its `End3D`
> (`CInterfaceMgr::Update` does it after the menu states).
> `CLoadingScreen::Show` does not call `EndOptimized2D`. The release build
> keeps the retail code.

A level can end with a fade to black (`IC_FADE_SCREEN_ID` with "exit
after the fade", for example at the end of T01S01). The fade is drawn by
`UpdateScreenFade`, which `CInterfaceMgr::Draw` calls. In the playing
state, `CGameClientShell::RenderCamera` calls `Draw` between its
`Start3D`/`StartOptimized2D` and its `EndOptimized2D`/`End3D`. When the
fade is complete, `UpdateScreenFade` calls `ExitLevel` immediately. Thus
the next level loads inside the frame's 3D block:

1. `DoLoadWorld` changes the state to `GS_LOADINGLEVEL`, and
   `CLoadingScreen::Show` calls `EndOptimized2D`. This ends the optimized
   2D mode of the frame.
2. `CLoadingScreen::Update` calls `Start3D`. The engine is still in the
   frame's 3D block, thus it refuses the call: `Start3D returned 74`
   (`LT_ALREADYIN3D`). `Update` draws, then calls `End3D`, which ends the
   frame's block.
3. `RenderCamera` continues and calls `EndOptimized2D` and `End3D`. The
   engine is not in a 3D block, thus it refuses the two calls:
   `EndOptimized2D returned 75` and `End3D returned 75` (`LT_NOTIN3D`).

The `EndOptimized2D` in `Show` has the comment "Make sure we're not in
optimized 2D mode (happens sometimes...)": it is a work-around for this
case. At the other loads that we tested (the first level of a run, a
quick load) `Show` is not in a 3D block, and the engine refuses the call:
`EndOptimized2D returned 75` one time at each load.

Nothing that the player can see is wrong: the engine refuses the calls and
does not change its state. With `DebugLevel 1` or more and `ErrorLog 1`,
`error.log` gets the lines. This does not depend on the renderer.

### The font sets the 2D blend mode when it draws into a surface that is not the screen
`CLTGUIFont::Draw`, `CLTGUIFont::DrawFormat` (CShell.dll, lithshared `ltguimgr`) · `src/lithshared/ltguimgr/ltguifont.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-33, refs issue
> #80): `Draw` and `DrawFormat` set the blend mode and the colour only when
> the destination is the screen surface. They draw the same passes as
> retail. The release build keeps the retail code.

For a bitmap font, `Draw` and `DrawFormat` draw the text in one or two
passes (a mask pass, then the text in its colour). Before each pass they
call `SetOptimized2DBlend` and `SetOptimized2DColor`, and after the passes
they set the blend mode and colour back to `LTSURFACEBLEND_ALPHA` and white.
They do this for each destination surface.

The game also draws text into surfaces that are not the screen. For
example, `CInterfaceResMgr::CreateSurfaceFromString` makes the surfaces of
the HUD messages ("Mission objectives updated", the pick-ups) and of the
weapon binding numbers. The blend mode and the colour have an effect only
on a draw to the screen. A draw into a surface that is not the screen is a
copy that does not use them. These draws are usually not in a
`Start3D`/`End3D` block (`CMessageMgr::AddLine` runs from a message,
`CPlayerStats::UpdateWeaponBindings` from `Init`), and outside a 3D block
the engine refuses the two calls. With `DebugLevel 1` or more and
`ErrorLog 1`, `error.log` gets these lines for each such text:

```
LT ERROR: SetOptimized2DBlend returned 75 ( )
LT ERROR: SetOptimized2DColor returned 75 ( )
```

Each new HUD message gives more lines. In a scripted run of the menus
(about 30 s), the legacy build wrote 52 and 26 of these lines.

### HUD and message code uses surfaces that do not exist
`CPlayerStats::UpdatePlayerAmmo`, `CPopupText::ClearSurfaces`, `CSubtitle::ClearSurfaces`, `CMessageMgr::AddLine`, `CMessageMgr::Draw`, `CInterfaceResMgr::CreateSurfaceFromString` (CShell.dll) · `src/game/ClientShellDLL/PlayerStats.cpp`, `PopupText.cpp`, `Subtitle.cpp`, `MessageMgr.cpp`, `InterfaceResMgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-33, refs issue
> #80): each of these functions examines the surface first, and does not
> make the calls when the surface is null. The release build keeps the
> retail code.

These functions give a null `HSURFACE` to the engine. The engine refuses
each call with `LT_INVALIDPARAMS` (60) and does nothing:

* `UpdatePlayerAmmo` draws the ammo bar into `m_hHUDAmmo`.
  `UpdateAmmoSurfaces` does not make this surface for a melee weapon (the
  bare hands at the start of a new game). Thus `FillRect` (two times),
  `ScaleSurfaceToSurfaceTransparent`, `DrawSurfaceToSurfaceTransparent`
  and `OptimizeSurface` fail each time that the ammo changes.
* `CPopupText::Clear` and `CSubtitle::Clear` call `ClearSurfaces`. The
  surface is made with the first text that they show. Before that,
  `FillRect` and `OptimizeSurface` fail (at each level exit, and when a
  cinematic starts).
* `CMessageMgr::Draw` fades a message out with `SetSurfaceAlpha` on its
  icon. A message without an icon (most messages) has no icon surface.
  Thus the call fails in each frame of each fade (at debug level 2;
  retail names the function `ILTClient::GetSurfaceAlpha`, the modern
  build `ILTClient::SetSurfaceAlpha`: see "Error messages that name the
  wrong function").
* `CMessageMgr::AddLine` calls `OptimizeSurface` on the old icon surface
  of the message slot before it puts the new icon in the slot. The old
  surface is always null (`DeleteMessageData` frees it and sets it to
  null), thus the call fails for each message, and the new icon is not
  optimized. The modern build keeps this: the icon is not optimized.
* `CreateSurfaceFromString` gets no surface from the engine for an empty
  string (its size is 0), and then calls `FillRect` and the font's draw
  with the null surface. In `GOTY\M16S01` the server sends empty
  `STC_BPRINT` messages, and `CGameClientShell::OnMessage` adds them to
  the message list.

With `DebugLevel 1` or more and `ErrorLog 1`, `error.log` gets these lines:

```
LT ERROR: FillRect returned 60 ( )
LT ERROR: InternalScaleSurfaceToSurface returned 60 ( )
LT ERROR: cis_DoDrawSurfaceToSurface returned LT_INVALIDPARAMS ( )
LT ERROR: OptimizeSurface returned 60 ( )
LT ERROR: ILTClient::GetSurfaceAlpha returned LT_INVALIDPARAMS ( )
```

(`InternalScaleSurfaceToSurface` only from debug level 4 in retail: see
"Checks reported at the wrong debug level".)

### `CMemStream::Read`'s debug line reads a missing argument
`0x10007854` (server.dll) · `src/engine/server/fsstream.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/server/fsstream.cpp` passes the size. The release build
> keeps the retail call.

The format is `"read from stream %p size %u"` and only `this` is passed, so
`%u` prints whatever is next on the stack. It fires only at stream debug level
4 or above; `CTreeStream::Read` passes both.

### `InitLevel`'s trace misspells a parameter
`0x004ab834` (lithtech.exe, the string)

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`):
> `src/engine/lithtech/clientmusic.cpp` spells it `sDefine3`. The release
> build keeps the retail string.

`... sDefine1=%s sDefine2=%s sDeine3=%s`: `sDeine3` for `sDefine3`, in every
trace the music system's level setup writes at debug level 3.

### Animation trackers are removed before they are added
`CAnimatorPlayer::~CAnimatorPlayer`, `CAnimatorPlayer::Reset`, `CPlayerObj::ResetModel` (Object.lto), `CCharacterFX::~CCharacterFX` (CShell.dll) · `src/game/ObjectDLL/AnimatorPlayer.cpp`, `src/game/ObjectDLL/PlayerObj.cpp`, `src/game/ClientShellDLL/CharacterFX.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-34, refs issue
> #92): each of these removes its trackers only when it added them. The
> release build keeps the retail calls.

With `DebugLevel` 2 or more (3 for the second) and `ErrorLog 1`,
`error.log` gets these lines:

```
LT ERROR: ILTModel::RemoveTracker returned LT_INVALIDPARAMS ( )
LT ERROR: ILTModel::RemoveTracker returned 61 ( )
```

There are four causes:

* `CAnimatorPlayer::Init` adds the upper, lower and two pitch trackers.
  The destructor removes all four and does not examine `m_bInitialized`.
  An animator that `Init` never set up (for example, a body's) has the
  tracker indices `eAniTrackerInvalid` (-1, from the constructors of
  `CAnimatorPlayer` and `CAnimator`) and no object. Thus it reads
  `m_aAniTrackers[-1]`, outside the array, and the engine refuses the
  null object.
* `CAnimatorPlayer::Reset` makes the same four calls before it calls
  `Init`. The first `Reset` (the player's first spawn) comes before any
  `Init`.
* `CPlayerObj::ResetModel` removes the recoil tracker, which
  `CCharacter::InitAnimation` adds. At the first spawn, `InitAnimation`
  did not run yet, and the engine does not find the tracker (61,
  `LT_NOTFOUND`).
* `CCharacterFX`'s destructor removes its trackers from the server
  object's model. When the server object was removed first, its handle is
  null; the model and its trackers are already gone.

Nothing else occurs: the engine changes nothing. In the scripted T01S01
and M03S01 runs, the modern build before the fix wrote 5 and 9 of these
lines. Reported by StenApp (issue #92).

### The rank data's reputation is read as a byte
`PLAYERRANK::ReadRankData` (Object.lto, CShell.dll) · `src/game/Shared/SharedMission.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-34, refs issue
> #93): it reads the value with `GetInt`. The release build keeps
> `GetByte`.

`WriteRankData` writes `[RankData]:Reputation` to the summary file with
`SetInt`. `ReadRankData` reads it with `GetByte`, which refuses an integer
value, writes `Type mismatch - [RankData]:Reputation` with `DebugLevel`
15, and gives the default, 0. The effect is only the line: nothing in the
game reads `nReputation`, and `CPlayerSummaryMgr` calculates it again
from the best rank of each mission before it writes it. Reported by
StenApp (issue #93).

### Links to an object that does not exist
`Trigger::DoTrigger`, `CinematicTrigger::CreateCamera`, `CinematicTrigger::CreateKeyFramer` (Object.lto) · `src/game/ObjectDLL/Trigger.cpp`, `src/game/ObjectDLL/CinematicTrigger.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-34, refs issue
> #94): these calls are not made without both objects. The release build
> keeps the retail calls.

With `DebugLevel` 1 or more and `ErrorLog 1`, `error.log` gets
`LT ERROR: ILTPhysics::CreateInterObjectLink returned 60 ( )`
(`LT_INVALIDPARAMS`). There are two causes:

* A timed trigger (`TriggerTime` and its random range) fires from
  `Trigger::Update` with `DoTrigger(LTNULL, LTFALSE)`. `DoTrigger` links
  the trigger to the object that activated it, and only makes sure that
  the object is not the trigger itself. Here there is no object.
* `CinematicTrigger::ReadProp` (at `PRECREATE_WORLDFILE`) makes the
  cinematic's camera and key framer, and `CreateCamera` and
  `CreateKeyFramer` link the trigger to them. At that time, the trigger's
  own object does not exist yet (`m_hObject` is null). Thus retail never
  makes these links: the trigger's `HandleLinkBroken` never clears
  `m_hCamera` or `m_hKeyFramer`. The modern build keeps this behaviour and
  only does not make the call.

In the scripted T01S01 and M03S01 runs, the modern build before the fix
wrote 11 and 9 of these lines. Reported by StenApp (issue #94).

### The torch makes what it lights flat white
`CFlashLight::Update` (CShell.dll) · `src/game/ClientShellDLL/FlashLight.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-35, refs issue
> #107): the light adds half as much. The release build keeps the retail
> colour.

Each frame, `Update` gives the torch's dynamic light a random colour from
235 to 255 (red and green) and from 200 to 235 (blue). The engine adds
2 x colour - 255 to the lightmap of each surface in the light's radius,
with a falloff of 1 - (d/r)^2. Thus the torch adds nearly full white
(+215 to +255) over most of its circle, and the surface goes to the
colour of its texture: a flat white disc with a hard edge on a dark wall.
The three renderers (`d3d.ren`, `d3d9.ren`, `opengl.ren`) all show it.
The beam (`FLPolyBeam`) is not the cause: without it, the disc stays.
Reported by nolffan (issue #107).

### The lighter's flame glow is turned towards the wrong point
`CBaseScaleFX::UpdateRot` (CShell.dll) · `src/game/ClientShellDLL/BaseScaleFX.cpp`

> **✅ FIXED in the modern build** (M-P5-35, refs issue #107): the modern
> renderers (`src/modern/render/mr_sprites.cpp`) do not draw a
> really-close rotatable sprite, as `d3d.ren` in effect does not. The game
> code is unchanged.

The lit lighter shows the scale effect `PVLighterSprite` (`FX.txt`), an
orange flicker sprite with `ReallyClose 1`, `Rotate 1` and `FaceCamera 1`.
A really-close object has its position in camera space. `UpdateRot` turns
a face-camera rotatable sprite towards the camera: it takes the direction
from the sprite's position to the camera's position in the world. For a
really-close sprite these two are in different spaces, so the rotation it
gives means nothing.

`d3d.ren` draws a rotatable sprite in world space and does not examine the
really-close flag for it (0x10060010). Thus the glow is drawn near the
world's origin, where the player does not see it, and the lit lighter shows
only its flame models. The modern renderers placed it in camera space with
the wrong rotation: an orange quad across the view, with a column of light
where it was nearly edge-on. Reported by nolffan (issue #107).

### The cursor and the message box close the frame's drawing block
`CInterfaceMgr::Draw`, `CInterfaceMgr::UpdateCursor` (CShell.dll) · `src/game/ClientShellDLL/InterfaceMgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-36, refs issue
> #89): in `Draw()`, the message box and the cursor are drawn in the open
> block.

`CGameClientShell::RenderCamera` opens a block with `Start3D` and
`StartOptimized2D`, and calls `CInterfaceMgr::Draw` in it. When a message
box shows, `Draw` opens a second block for it. When the software cursor
shows (a dialogue with choices, such as Mr. Smith's in `T01S03`; in the
modern build also an intelligence item's popup), `UpdateCursor` opens a
second block for it. The second `Start3D` fails with `LT_ALREADYIN3D` (74).
Its `EndOptimized2D` and `End3D` then close the outer block, so the two End
calls of `RenderCamera` fail with `LT_NOTIN3D` (75). With `DebugLevel` 1 or
more, `error.log` gets the three errors each frame. The cursor and the box
still show. Reported by StenApp (issue #89).

### The server's console messages arrive empty
`sm_BroadcastPrintf` (lithtech.exe, server.dll) · `src/engine/server/smgr.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-37, refs issue
> #99): the text is written first, then the message id. The game prints a
> `BPrint` to the console only, and not when it is empty.

`ILTServer::BPrint` and the server's console commands (for example
`serv ShowUsedFiles`) send a text to the clients as the game message
`STC_BPRINT` (id 0), through `sm_BroadcastPrintf`. That function writes the
id first and then the text. But the client takes the id of a game message
from its last byte (`cchandler.cpp`, `sub_47a480`): `SendToClient` writes it
after the data. Thus the client took the text's terminating 0 as the id,
which is `STC_BPRINT` by chance, and read the text from the start, where
the 0 of the id is. Every text arrived empty.

The game client (`CGameClientShell::OnMessage`) adds a `STC_BPRINT` text to
the messages on the screen and prints it to the console. So each one gave
an empty line in the console and an empty message, which took the place of
a real message on the screen. The Game of the Year mission's keyframers
(`Worlds\GOTY\M16S01`) have keys with test texts ("finished", "suck me
down"), which they print as their objects move: empty lines in the console,
with any `DebugLevel`. Reported by StenApp (issue #99).


### Each "Loading sprite" line has an empty line after it
`cm_LoadSprite` (lithtech.exe) · `src/engine/lithtech/cmodelload.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-37, refs issue
> #100): the format has no `\n`.

With `DebugLevel` 2 or more, the client prints `Loading sprite: %s\n` for
each sprite it loads. The console ends each line itself, so the `\n` gave
an empty line after each one, in the console and in `error.log`.
Reported by StenApp (issue #100).

### A character's flags change before it is in the world
`GameBase::EngineMessageFn` (`MID_ACTIVATING`), `CAI::UpdateUserFlagCanActivate`, the character destructors (Object.lto) · `src/game/ObjectDLL/GameBase.cpp`, `AI.cpp`

> **✅ FIXED in the modern build** (`NOLFSRC_MODERN`, M-P5-38, refs issue
> #97): the engine skips the change notice for an object that is not in the
> world (`sm_IsObjectInWorld`, `src/engine/server/servermodel.h`), and
> `UpdateUserFlagCanActivate` does nothing without an object.

With `DebugLevel` 1 or more, `error.log` gets many lines of three kinds
when a level starts and ends:

* `ILTPhysics::SetObjectUserFlags returned 1`: `CAIHuman`'s constructor
  sets the idle state, which calls `CAI::UpdateUserFlagCanActivate` before
  the object exists (`m_hObject` is NULL). `InitialUpdate` calls it again,
  so the flag is right after all.
* `SetObjectChangeFlags returned LT_OBJECTNOTINWORLD (<class>)`:
  `sm_CreateObjectInWorld` sends `MID_ACTIVATING` before it puts the object
  in the world. For a character, `GameBase` then sets
  `USRFLG_GAMEBASE_ACTIVE` in its user flags. The engine stores the flags,
  but refuses the change notice.
* `SetObjectChangeFlags returned LT_ERROR (<class>)` and more
  `LT_OBJECTNOTINWORLD`: as a level ends, the destructors of `CAIHuman`
  (`CAnimationContext::Term`) and `CPlayerObj` (`CAnimatorPlayer`) remove
  their animation trackers from an object that is leaving.

The refused notice does no harm: an object goes to the clients whole when
it enters the world, and a leaving object needs no update. Only the errors
are wrong. Reported by StenApp (issue #97).

### FX.txt gives two keys twice
`ATTRIBUTES/FX.txt` (game data, `nolf.rez`)

> **✅ FIXED in the modern build** (M-P5-39, refs issue #95): the second
> lines are removed (`src/modern/data/ATTRIBUTES/FX.txt.patch`). The game
> uses the same values as before.

Two impact effects give a key twice. The attribute reader (`CButeMgr`)
keeps the first value and ignores the second:

* `[ImpactFX18]` (`UWRocket`, the rocket under water): `ScaleName0` is
  `UWRocketScaleFX1`, and later `RocketExp1`, among lines of the normal
  rocket that are commented out.
* `[ImpactFX35]` (`Splash`): `DoSurfaceFX` is `0`, and two lines later `1`.

The second lines are left over from edits. The first values are the ones
that the game has always used, so they stay. Reported by StenApp
(issue #95).
