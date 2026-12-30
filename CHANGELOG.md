# Changelog

All notable changes of this fork. The decompilation it is built from,
[rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp), is finished; its progress is
not listed here.

## Unreleased

- **The original's look only, for now**: HDR, bloom, dynamic lighting, moving lights, per-pixel lighting, shadows,
  ambient occlusion and global illumination are gone from the game, its menu and the launcher, with their pages Lighting
  and Effects. They were built onto the original renderer one by one; a separate modern renderer beside it will replace
  them. Until then v0.8.1 has them. Renderer, anisotropy, render scale, anti-aliasing, widescreen and High FPS stay.
- **New: Modern graphics** (Port Options, a page of its own; 64-bit with Vulkan; off by default): the start of a new renderer
  beside the original one. Characters and objects are lit at every pixel instead of at their corners, so light falls
  smoothly over them, and they throw soft shadows in the shape of their body onto the ground and onto each other. What glows, such as lums,
  sparks, teleporters, laser beams and fire, lights its surroundings. Metal, water and wet stone shine where
  such a light or a lamp falls on them. The surroundings throw their light back on the characters, so the side turned away
  from the lamps is no longer black. Glows, smoke and explosions fade out where they touch a wall or the ground, without
  the straight cut, and water gets clear towards its shore. Fog lies evenly on large
  surfaces such as sky and water. Beams, sparks, fire and polished metal have a soft halo. Anti-aliasing smooths the edges of leaves and nets too. Shadows, glow light and bloom can be switched off, and Quality (low, medium,
  high, ultra) sets them together with anisotropy, render scale and anti-aliasing. All of it can be switched during play. Levels with many beams of
  light, such as the Whale Bay, no longer cost it several times what others do.
- **Vulkan is faster**: at 100 % render scale the picture is drawn straight into the window's image instead of being
  copied there at the end. A frame costs the graphics card up to a quarter less (GeForce MX130, Full HD).
- **Vulkan stutters less**: the graphics card's programs are made at the start, not when a picture first needs one, and
  the game no longer waits for the graphics card when something new appears during play.
- **Vulkan**: a lost graphics device (black picture, the game goes on) is now said in the log file.
- **Fixed**: a short stutter whenever something new appeared during play. Every line of the log file waited for the disk.
- **Fixed**: a see-through character could vanish in plain view when the one drawn before it was far away. Found in the
  code; no such place is known in the game.
- **Fixed**: a moving light could go missing on the scenery, depending on which character was drawn last. Found in the
  code as well.
- **Fixed (Linux)**: sprites on objects, such as the glow of a lamp, took their fog from the wrong place.
- **Fixed**: a particle or sprite just below full opacity vanished for a moment. Found in the code.
- **Fixed (Vulkan)**: a missing wait between two parts of a frame, which could show wrong pixels on some graphics cards.
  None were reported.
- **Fixed (64-bit)**: some objects showed the wrong half of their texture, such as some wooden planks.
- **Fixed (64-bit)**: characters were lit by lights that are switched off. Globox, for example, was half black in one
  scene.

## v0.8.1 (2026-12-28)

Bugfixes: flickering and shaking things in the 64-bit versions, and shorter pauses while the game loads or saves.
Settings and saves carry over.

- **Fix: flickering shapes on the OpenGL renderer** (issue #12): in the 64-bit versions, things that change their
  shape, such as the butterfly in the menu, were drawn wrongly in every second picture.
- **Fix: moving objects shook with High FPS**: in the 64-bit versions with interpolation on, objects stood still between
  two of the game's 60 steps a second while the camera moved on smoothly. Now they move with it.
- **Fix: wrong colours on the back of a branch** in the four scenes at Polokus' stone (after each mask): the game's data
  lacks half of the colours, and random memory was shown instead.
- **Music no longer stops the picture on slow disks**: many tunes are chains of short files, a new one every second or
  two, and the game waited while each was opened and read. The next one is now read in advance, in the background.
- **Saving no longer stops the picture as long**: every save copied all files of the slot, about 70; now only those that
  changed. A crash or power cut during a save no longer leaves an emptied slot.
- **Levels load faster from slow disks**: a level change went to the disk several hundred times for small pieces. With an
  old hard disk's access times it now waits for the disk 2.6 s instead of 6.5 s on average. The start of the game gains too.
- **Unknown resolution**: if `ubi.ini` names a resolution the screen does not have, the game now starts in the screen's
  own resolution instead of 640 x 480.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.8.1-win64.zip` | `rayman2-pc-sdl-v0.8.1-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.8.1-x86_64.AppImage` | `rayman2-pc-sdl-0.8.1-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.8.1_amd64.deb` | `rayman2-pc-sdl_0.8.1_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.8.1-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.8.1-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

## v0.8.0 (2026-12-25)

The new options menu: Port Options is sorted into pages, and the renderer, moving lights and bloom can now be set
in the game. Settings and saves carry over.

- **Port Options in pages**: the menu's settings are sorted into Display (High FPS, VSync, FPS limit,
  Interpolation, Widescreen), Graphics (renderer, anisotropy, render scale, anti-aliasing, HDR), Lighting and Effects;
  Rumble and Dreamcast levels stay on the first page. A setting the build can never do, such as per-pixel lighting in a
  32-bit build, is no longer listed; one the renderer or the graphics card cannot do stays greyed out. Settings
  already made are kept.
- **Renderer in the menu**: OpenGL or Vulkan can be chosen on the Graphics page. The change takes effect at once,
  with a new window and a short pause, and is kept for the next start. The entry is greyed out when the graphics
  driver has no Vulkan 1.3.
- **Moving lights and Bloom in the menu**: until now only in `ubi.ini`; Moving lights is on the Lighting page,
  Bloom on the new Effects page (it needs HDR). Long texts of these pages are shorter in French, German,
  Italian and Spanish: the value of some was cut off.
- **RecompLauncher settings in the same groups**: Display, Graphics, Lighting and Effects, as the menu's pages.
- **Fix: lens flares keep their own fade**: when one of several lens flares ended, the others could go on
  with the wrong fade.
- **Fix: erasing a save slot**: a slot that is not in the list can no longer crash the game, and the first
  slot is no longer read after its memory was freed.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.8.0-win64.zip` | `rayman2-pc-sdl-v0.8.0-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.8.0-x86_64.AppImage` | `rayman2-pc-sdl-0.8.0-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.8.0_amd64.deb` | `rayman2-pc-sdl_0.8.0_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.8.0-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.8.0-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

## v0.7.2 (2026-12-25)

A bugfix: opening the in-game menu could crash the game. Recommended for everyone.

- **Fix: a crash when the in-game menu is opened** (issue #11): from the second level change on, opening the
  menu in a level could crash the game. All systems were affected.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.7.2-win64.zip` | `rayman2-pc-sdl-v0.7.2-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.7.2-x86_64.AppImage` | `rayman2-pc-sdl-0.7.2-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.7.2_amd64.deb` | `rayman2-pc-sdl_0.7.2_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.7.2-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.7.2-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

## v0.7.1 (2026-12-25)

For RecompLauncher players: the new options of v0.7.0 as launcher settings. The game itself is unchanged.

- **RecompLauncher settings**: the renderer (OpenGL or Vulkan) and all of v0.7.0's picture and lighting
  options can be set on the game's page in the launcher, in the new groups Graphics and Lighting.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.7.1-win64.zip` | `rayman2-pc-sdl-v0.7.1-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.7.1-x86_64.AppImage` | `rayman2-pc-sdl-0.7.1-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.7.1_amd64.deb` | `rayman2-pc-sdl_0.7.1_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.7.1-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.7.1-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

## v0.7.0 (2026-12-25)

The stability release: 32-bit Windows, 64-bit Windows and 64-bit Linux now play exactly alike, checked frame by
frame over all 70 levels. Several crashes are fixed, renderers and sound are part of the exe, a
Vulkan renderer comes with every download, and the picture has new options (HDR, bloom, per-pixel
lighting, shadows, moving lights; with Vulkan also anti-aliasing, render scale and ray tracing), all
off by default.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.7.0-win64.zip` | `rayman2-pc-sdl-v0.7.0-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.7.0-x86_64.AppImage` | `rayman2-pc-sdl-0.7.0-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.7.0_amd64.deb` | `rayman2-pc-sdl_0.7.0_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.7.0-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.7.0-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

### Crashes and blockers
- **Fix: a crash with on-screen texts in the Fairy Glade** (Learn_30): when the game had no room
  left for another text, a script went on using the text it did not get and the game crashed (after
  a long time in the level). The text is now left out.
- **Fix: a possible crash in the camera code**: a level script asking where a camera looks, while
  that camera had nobody to look at, crashed the game.
- **Fix: a crash in the sound code**: when a sound with several random variants could not start the
  first time it was needed (no free voice), the game read a wrong place in memory and could crash.
- **Fix: the 64-bit game closed by itself in the Sanctuary of Stone and Fire** (issue #10): the list
  of values to reset in a level ran out of memory in the sanctuary's last part, as its entries are
  larger in 64-bit builds; it now has twice the room.

### Fixes
- **Linux 64-bit: music and voices play right** (issue #5): the `.apm` streams' header was read
  with 8-byte fields, so the music did not play and voices came out garbled. The 32-bit Linux
  build and Windows were not affected.
- **64-bit builds: sounds in the levels play at their place**: the game and its sound driver
  laid out a sound's parameters differently (position, listeners, fade distances), so the driver
  read them from the wrong places and sounds could come out at the wrong loudness or side. The
  32-bit builds were not affected.
- **Fix: 64-bit and Linux games compute positions and rotations as the original does**: their vector and
  matrix maths rounded differently from the 32-bit game, and gave wrong results in a few places.
- **Fix: level scripts no longer take 0 for "yes" on 64-bit systems**: a condition on a decimal
  number could be true by chance (seen on Linux: objects in the caves acted differently).
- **Fix: the camera picks the same view on Linux as on Windows**: among equally good positions the C
  library of Linux chose another one, and the game went on differently from there.
- **Fix: scripts that filter a list of objects keep the right ones**: the original left the size of
  a work list to chance, so entries could get lost.
- **Fix: random values in the in-game menu and in mouse input**: whether an object behind the menu was
  drawn, and the position of a mouse axis without an active mouse, were left to chance.
- **Fix: sound can be switched off in `DLL/Snd_Cpa.ini` again**: `Sound_ON_OFF`, `WAV_ON_OFF` and
  `ADPCM_ON_OFF` had no effect in the 64-bit and Linux games.
- **Fix: objects with wrong shapes after a change of the resolution**: after changing the resolution
  in a level, the game drew most objects the slow way, and in the next level some could take
  another object's shape (OpenGL and Vulkan).
- **Fix: black loading screens in the 64-bit Linux game**: the loading picture and its progress
  bar are drawn again.
- **Fix: a transparency left to chance in the 64-bit game**: the value objects are drawn with when
  nothing else sets it was read from the wrong place; it is now the 32-bit game's.
- **Fix: particle bursts and spirals look as in the original game again**: some sprite bursts (seen
  in Learn_40, Vulca_10 and Whale_00) used their random numbers in the wrong order and slightly wrong
  axes, so the sprites flew to other places than in the original.
- **Fix: particles and cameras round their numbers as in the original**: many sprite effects and
  some camera modes were off by the last digit of a number; they now give the same values as the
  original game.
- **Fix: with more than ten lens flares at once, one of them lost its fade**: the game wrote the
  eleventh one's values over the tenth one's.
- **Fix: checkpoints could keep showing "Go, Rayman!"** (64-bit Windows builds): a checkpoint picks
  another of its messages after this one, but the comparison of the two texts could fail.

### Changed
- **The Direct3D 6 renderer is gone**: OpenGL 3.3 or Vulkan draws the game on every system. An `ubi.ini` that names another renderer is switched to OpenGL at the start. The
  Windows build needs no Visual C++ 6.0 library any more.
- **The renderer is part of the exe**: `DLL/GliGL3vf.dll` (Linux: `DLL/GliGL3vf.so`) is no longer
  needed. One left in the game folder by an earlier version is not used and can be deleted.
- **The sound drivers are part of the exe on every system**: the 32-bit Windows game no longer loads
  `DLL/WAVMWBVR.dll` and `DLL/APMmxBVR.dll` from the game folder, and plays its sound through SDL as
  the 64-bit and Linux games do. `DLL/Snd_Cpa.ini` is still read.
- OpenGL renderer, 64-bit builds: the levels' objects are moved and lit by the graphics card from
  geometry kept on it, as the Vulkan renderer does; faces cut by the screen's edges keep their
  exact shading (a few levels brighter than before).

### Vulkan renderer
- **A second renderer, Vulkan 1.3, is in every download**: it draws the same picture as OpenGL and has
  picture options of its own. To use it, set `GLI_DllFile=GliVK` in `ubi.ini` (back to OpenGL:
  `GLI_DllFile=GliGL3`); it needs a graphics driver with Vulkan 1.3. OpenGL stays the default.
- **Render scale** (Graphics page, ubi.ini `RenderScale` 50, 75, 100, 150, 200): the picture is drawn at
  0.5x to 2x the window's size and filtered to it; above 1x smooths jagged edges (supersampling),
  below 1x is lighter on weak graphics cards. Default 1x, the original's picture.
- **Anti-aliasing** (Graphics page, ubi.ini `AntiAliasing` 1, 2, 4, 8): multisampling smooths the edges
  of polygons (off, 2x to 8x as far as the graphics card goes).
- **Anisotropic texture filtering** (ubi.ini `Anisotropy=2`, `4`, `8` or `16`) keeps textures seen at a
  slant sharp (default 1, the original's filter).
- **Ray-traced shadows** with Per-pixel lighting (64-bit builds, graphics cards with ray tracing;
  Lighting page; ubi.ini `Shadows` 0, 1): characters, objects and the scenery cast shadows from the game's lights,
  traced per pixel. Lights the levels shine through walls on purpose keep lighting what they lit:
  where most of a light's rays towards an object are blocked, that object stays unshadowed.
  Without ray tracing the shadows are those of the OpenGL renderer. Off by default.
- **Ambient occlusion** with Per-pixel lighting (64-bit builds, graphics cards with ray tracing;
  Lighting page; ubi.ini `AmbientOcclusion` 0, 1): corners, crevices and the ground under overhangs are darkened
  where short traced rays find nearby surfaces. Costs a few milliseconds a frame. Off by default.
- **Global illumination** with Per-pixel lighting (64-bit builds, graphics cards with ray tracing;
  Lighting page; ubi.ini `GlobalIllumination` 0, 1): light bouncing off nearby surfaces tints what is around them,
  green off grass, red off a red wall. Costs a few milliseconds a frame. Off by default.

### New picture options in both renderers
- **HDR** (Graphics page, ubi.ini `HDR` 0, 1): the picture is drawn
  with more range, so overlapping glows, fire and light beams no longer burn to flat white,
  then brought back into the screen's range by a tone map that leaves colours below 80 %
  brightness as they are (whites come out about 10 % dimmer). Off by default.
- **Bloom** (ubi.ini `Bloom=1`, with `HDR=1`; default off): what shines above white
  (the sun, lums, magic sparkles, beams) bleeds a soft glow into its surroundings.
- **Per-pixel lighting** in the 64-bit builds (Graphics, then Lighting page; ubi.ini `PixelLighting` 0, 1):
  the game's lights are computed at every pixel of characters and objects instead of at their
  corners, so light pools and spots on large faces come out round and smooth; objects lit by many
  lights at once (more than 8) are included too, and so is the scenery of levels with box-shaped
  lights. Off by default.
  With Dynamic lighting on, the scenery's lights reach only as far as their real range, so
  some walls painted by small lights come out darker.
- **Shadows** in the 64-bit builds (Lighting page; ubi.ini `Shadows` 0, 1), on any graphics card: Rayman and the
  other characters near him cast soft shadows straight down onto the scenery and onto themselves,
  sharp close to the ground and softer higher up; shape-changing objects such as the butterflies'
  wings and the waving flags cast them too. Off by default.
- **Moving lights** (ubi.ini `MovingLights=1`, default off): lums, fireballs, flames, lava
  splashes, the fairy and shots (Rayman's own too) light the walls, floors and characters near
  them, each lum in its own colour (yellow, red, blue, green, purple); with per-pixel lighting
  each casts a soft local glow, and with shadows on they cast shadows too (all of them with ray
  tracing, otherwise the two nearest the camera).

### Crash reports
- **The log says why the game closed by itself**: when the engine gives up on an error of its own,
  the log now names the error and where it happened, and the next start offers to report it, as
  after a crash. Before, the game just closed.
- Windows crash line (log and GitHub report): names the module and offset of the fault
  (`in GliGL3vf.dll+0x...`), a jump to an address holding no code as `executing` (was shown as
  `writing`), and for such a jump the caller (`called from Rayman2.exe+0x...`), so a report
  points at the code that crashed. The 64-bit build also writes the call stack below it,
  one `    at Module+0x...` line per frame.
- Linux crash line (log and GitHub report): the same as on Windows. After the faulting address
  it says `reading`, `writing` or `executing`, names the library or module and offset of the
  faulting code (`in GliGL3vf.so+0x...`; for a jump to no code, the caller), and writes the
  call stack below it, one `    at Module+0x...` line per frame (32- and 64-bit).

## v0.6.3 (2026-12-11)

Fullscreen starts fixed (no small window first, no small picture in a corner of a black screen,
desktop fullscreen when the display mode is refused), dynamic lighting for the scenery, and Port
Options no longer switches High FPS off when opened from the pause menu.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.6.3-win64.zip` | `rayman2-pc-sdl-v0.6.3-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.6.3-x86_64.AppImage` | `rayman2-pc-sdl-0.6.3-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.6.3_amd64.deb` | `rayman2-pc-sdl_0.6.3_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.6.3-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.6.3-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

### Game
- **Fullscreen start fixed:** the game opens directly in the ubi.ini display mode: no
  small 320x200 window first, and no more small picture in the lower left corner of a black
  screen (about 1 start in 20 with OpenGL 3.3); its picture also follows the window's size.
  A display mode the system refuses gives fullscreen at the desktop's resolution instead of
  a small window, the picture scaled to the screen.
- **Dynamic lighting** with every renderer (Graphics, then Lighting page; ubi.ini
  `SceneryLights` 0, 1): the level's walls and floors are lit by their lights while you play
  instead of by the lighting stored with the level; with unchanged lights the picture is the
  same, and a light a level's script switches off (Rhop_10) leaves the scenery dark. The box-shaped lights that
  darken or tint parts of Cask, Nave_10 and Ski_60 are kept. Off by default.
- **Graphics page in Port Options:** the new Graphics entry (where Widescreen was) opens a page
  with Widescreen and the Lighting page. Its other entries belong to the Vulkan renderer, which
  is not part of the release downloads yet; they stay greyed out.
- Port Options opened from the pause menu in a level no longer switches High FPS off: the
  press that opened the page also reached its first entry.

### Windows
- Rayman2.exe and the renderer DLLs carry version information (product, description,
  version), shown under Properties > Details.

## v0.6.2 (2026-12-10)

Less input lag with High FPS (input read later, VSync low latency), the Iron Mountains switch
icons dim again, and a 64-bit Linux fix for the copy-protection screen during play.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.6.2-win64.zip` | `rayman2-pc-sdl-v0.6.2-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.6.2-x86_64.AppImage` | `rayman2-pc-sdl-0.6.2-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.6.2_amd64.deb` | `rayman2-pc-sdl_0.6.2_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.6.2-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.6.2-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

### Game
- **Less input lag with High FPS:** the gamepad, keyboard and mouse are read right before the
  logic step that uses them, no longer after the previous step. This removes up to one step
  (16.7 ms) of delay, more on displays above 60 Hz. The game logic is unchanged (all 75
  regression parts identical).
- **Port Options: VSync has a third value, LOW LATENCY** (ubi.ini `VSync=2`; the entry now steps
  on, low latency, off). With the OpenGL renderer, after each frame the game waits until the
  frame is shown, so the graphics driver cannot queue frames ahead of the screen: less input
  lag, at a small cost in frame rate on slow machines. With Vulkan it keeps the fewest frames in
  the display queue and waits until each frame is on the screen (present wait, where the
  graphics driver has it; else until the frame is drawn). Direct3D 6 treats it as on.
- **Switch icons dim again in the Iron Mountains** (Learn_40): when a switch is hit, its icon in
  the bottom right now dims, as with the game's original 3dfx Glide renderer. The Direct3D,
  OpenGL and Vulkan renderers ignored the fade of glowing (additive) textures; they now fade
  them as Glide does, so fading sparkles and glows elsewhere follow it too.

### Linux
- **64-bit: no more pirate head with "CD missing" during play** (Steam Deck and other x86_64
  systems, reported in PR #3). One copy-check object the levels spawn now and then adds up
  numbers that must overflow as on 32-bit; on 64-bit Linux they did not, the check failed and the
  game showed its copy-protection screen. The game scripts' whole-number arithmetic now wraps
  at 32 bits there, as in the original.

## v0.6.1 (2026-12-10)

Linux fix for the first start on desktops without a folder dialog.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.6.1-win64.zip` | `rayman2-pc-sdl-v0.6.1-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.6.1-x86_64.AppImage` | `rayman2-pc-sdl-0.6.1-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.6.1_amd64.deb` | `rayman2-pc-sdl_0.6.1_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.6.1-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.6.1-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself.

### Linux
- On a desktop without a folder dialog (no portal, no zenity), the first start shows its game
  folder help over a game window, so it is a normal window to the desktop.

## v0.6.0 (2026-12-10)

High frame rate with the game logic kept at its speed, Port Options for it, gamepad rumble and
button rebinding, startup errors, a log file and crash reports, RecompLauncher settings.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.6.0-win64.zip` | `rayman2-pc-sdl-v0.6.0-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.6.0-x86_64.AppImage` | `rayman2-pc-sdl-0.6.0-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.6.0_amd64.deb` | `rayman2-pc-sdl_0.6.0_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.6.0-linux-x86_64.tar.xz` | `rayman2-pc-sdl-0.6.0-linux-i686.tar.xz` |

On a 64-bit system take the 64-bit file (Windows: the Visual C++ 2015-2022 x64
redistributable; Linux AppImage and folder: glibc 2.35 or newer, OpenGL 3.3). RecompLauncher
picks the right file by itself. The Vulkan renderer is a build option and not in these files.

### Game
- **Frame rate decoupled from the game logic** (on by default, CMake `R2_HIGH_FRAMERATE`): the
  logic runs at a fixed 60 Hz step as the original on a 60 Hz display, so game speed no longer
  depends on the display. Above 60 Hz the frames between two steps show actors, camera and
  animations blended between them; below 60 Hz several steps run per displayed frame. Particles
  and effects run once per step. Animations are drawn between their frames too (most play 25
  or 30 frames per second), and shadows follow the blended body.
- **Gamepads plugged in after the start, or unplugged and plugged in again, are used** (SDL
  builds). Before, only the gamepads present at the start were read, and an unplugged one kept
  its last input.
- The Advanced Settings page is now called **Port Options** (all five languages).
- **Port Options:** two new entries, **VSync** (on or off; ubi.ini `VSync`) and **FPS limit**
  (unlimited, 30, 60, 90, 120, 144; ubi.ini `FrameLimit`), both applied at once.
- Port Options page: on the main menu after the language screen the inactive Dreamcast entry
  moved the cursor instead of greying out.
- **Port Options: High FPS on or off** (first entry; ubi.ini `HighFrameRate`). Off, the game
  runs with the original's timing (one logic step per displayed frame at the display's refresh
  rate, VSync on, no FPS limit, nothing blended); VSync and FPS limit are greyed out then.
- **Port Options: Widescreen on or off** (ubi.ini `Widescreen`). Off, wide display modes show
  the original's 4:3 view stretched over the screen, as the regular PC version.
- **Port Options: Interpolation on or off** (ubi.ini `Interpolation`, under High FPS). Off,
  frames drawn between two logic steps show the step as it is, without blending.
- Port Options page: the camera moves to the Options page's view when the page opens (as the
  Controls page), and back to the main menu's view when it closes. Before, it stayed still.
- Port Options page: the Dreamcast levels entry is now the last one, so the cursor starts on an
  entry that can be changed; the page makes room for up to seven entries.
- **Gamepad rumble** (SDL builds, CMake `R2_RUMBLE`, on by default): the Dreamcast
  version's vibration is carried over to the PC's scripts: Rayman's helicopter, hits, crushes,
  rocket barrel, death and falls, and the planks, nets, bridges, bastions, climbing walls, the
  pontoon, the rideable shell and the trampoline web. Each request's strength and motor mix come
  from the Dreamcast's power and frequency. **Port Options: Rumble on or off** (ubi.ini `Rumble`).
  The vibration stops at the pause and, as on the Dreamcast, at every level change.
- **Vulkan renderer** (CMake `R2_GLI_VK`, off by default; needs Vulkan 1.3): a third renderer
  module beside Direct3D 6 and OpenGL 3.3, drawing the same picture as the OpenGL one. Chosen
  in ubi.ini (`GLI_DllFile=GliVK`, `GLI_Dll=Vulkan`); `GLI_Device` names the GPU, otherwise the
  first dedicated GPU is used.
- **Gamepad buttons can be rebound in ubi.ini** (SDL builds): one key per action, `PadJump`,
  `PadShoot`, `PadLook`, `PadCameraLeft`, `PadCameraRight`, `PadStrafe`, `PadMenu`, `PadKeyJ`,
  set to a button name (`A`, `B`, `X`, `Y`, `LB`, `RB`, `LT`, `RT`, `Back`, `Start`, `LS`,
  `RS`), e.g. `PadJump=B`. A missing key or an unknown name keeps the default layout; the
  menus keep A confirm, B back.
- **Start no longer jumps to the main menu** in the title menus (SDL builds); in a level it
  still opens and leaves the pause. Esc keeps both.
- **Controls page: new entry Gamepad buttons** (SDL builds, all five languages) under
  Calibration. It opens a page that lists seven actions with their current button; back
  returns to the Controls page. Confirm on a line and press the new pad button: the
  action takes it, and the action that had it gets the old one (saved in ubi.ini). Esc
  cancels. `PadKeyJ` is set in ubi.ini only.

### Engine (SDL builds)
- **A failed start says why** (Windows and Linux): when SDL video, the game window or the
  renderer cannot start, a message box and the terminal name the step and the system's reason.
  Without OpenGL 3.3 (or Vulkan 1.3 for the Vulkan renderer) the game now stops with that
  message; before, it closed without a word or crashed loading the first level
  ([docs/DEVIATIONS.md](docs/DEVIATIONS.md) 95).
- **Each startup failure has its own exit code** (SDL builds) instead of -1 (255): 10 no game
  folder, 11 already running, 12 SDL video, 13 display mode, 14 window, 15 display device, 16
  no OpenGL 3.3 / Vulkan 1.3, 17 fatal engine error. Launchers can tell the player what failed.
- **Log file** (SDL builds): every run writes its messages to `rayman2-<date>-<time>.log` in a
  `logs` folder: Windows `Documents\UbiSoft\Rayman 2\logs`, Linux
  `~/.local/state/UbiSoft/Rayman 2/logs` (`$XDG_STATE_HOME`), the launcher's data folder, or the
  game folder with `portable.txt`; the 5 newest runs are kept. Attach it to bug reports.
- **Crashes are logged** (SDL builds): a crash writes a `CRASH:` line with the fault and its
  address to the log and the terminal before the game ends (Linux: the fatal signal; Windows:
  the exception, with the exe's load address). The exit code stays the crash's.
- **Report on GitHub** (SDL builds): after a crash the next start, and a start that fails right
  away, ask whether to report it. Yes opens the project's new-issue page in the browser with
  the version, system, renderer, the failure and the log's last lines filled in (the home folder
  shown as `~`); you review it and send it from your own account, the game sends nothing.
  ubi.ini `CrashReport = 0` turns the question off (on by default, written on the first start).
- The log names the version, and the OpenGL 3.3 renderer logs the graphics driver and its
  OpenGL version.

### Releases
- **Settings on RecompLauncher's game page:** the Port Options (High FPS, Interpolation, VSync,
  FPS limit, Widescreen, Rumble), the gamepad buttons and the crash report question can be set
  there before playing; they are the same `ubi.ini` keys the game's own menus write. Looks
  (ReShade) know the renderer from `ubi.ini`.
- With RecompLauncher, settings picked on the game's page before its first start no longer keep
  the installed game's `ubi.ini` (language, display mode, renderer) from being taken over: the
  keys the launcher's `ubi.ini` lacks are added from it at each start
  ([docs/DEVIATIONS.md](docs/DEVIATIONS.md) 74).
- **RecompLauncher shows why the game stopped:** `recomplauncher.json` gives a line for each
  startup exit code (10 to 17, e.g. "Your graphics driver gives no OpenGL 3.3" with the 32-bit
  packages to install on 64-bit Linux), and names the log folder (`{data}/logs`), so the newest
  log goes with a crash report.
- Linux AppImages and tarballs are built on Ubuntu 22.04: they need glibc 2.35 (was 2.38), so
  they also run on Ubuntu 22.04, Debian 12 and SteamOS 3. The `.deb` files are unchanged.

## v0.5.0 (2026-12-08)

64-bit builds, a folder dialog at the first start, RecompLauncher support, arithmetic as the
original exe computes it.

### Downloads

| System | 64-bit | 32-bit |
|---|---|---|
| Windows | `rayman2-pc-sdl-v0.5.0-win64.zip` (new) | `rayman2-pc-sdl-v0.5.0-win32.zip` |
| Linux, any distribution | `rayman2-pc-sdl-0.5.0-x86_64.AppImage` (new) | `rayman2-pc-sdl-0.5.0-i686.AppImage` |
| Debian 13 / Ubuntu 26.04+ | `rayman2-pc-sdl_0.5.0_amd64.deb` (new) | `rayman2-pc-sdl_0.5.0_i386.deb` |
| Linux, plain folder (start `AppRun`) | `rayman2-pc-sdl-0.5.0-linux-x86_64.tar.xz` (new) | `rayman2-pc-sdl-0.5.0-linux-i686.tar.xz` (new) |

On a 64-bit system take the 64-bit file: it needs no 32-bit libraries (Windows: the Visual C++
2015-2022 x64 redistributable; Linux: glibc 2.38 or newer, OpenGL 3.3). RecompLauncher picks the
right file by itself.

### Releases
- **64-bit builds:** Windows x64 (`win64` zip) and Linux x86_64 (AppImage, `.deb` amd64,
  tarball) beside the 32-bit ones. The level data is widened to native size while it loads;
  every level's regression state equals the 32-bit build's. On 64-bit systems no 32-bit
  libraries are needed any more. The Windows x64 build has its sound drivers built in and the
  OpenGL 3.3 renderer only (the install's renderers are 32-bit).
- **RecompLauncher support:** `recomplauncher.json` in the repository and at the top of every
  release (Windows zips, Linux AppImages and tarballs). The launcher asks for the installed game
  folder, starts the engine with it and keeps `ubi.ini`, options and saves in the game's own data
  folder. Players who install by hand are not affected.
- New Linux tarball (`linux-<arch>.tar.xz`): the AppImage's folder, started with its `AppRun`.

### Engine (SDL builds)
- **First start without a game folder** (Windows and Linux): the game asks for the installed
  game folder with a folder dialog and remembers it, instead of exiting (Linux: with a message in
  the terminal only). Without a dialog on the system a message box tells how to set it up
  ([docs/DEVIATIONS.md](docs/DEVIATIONS.md) 91).
- `RAYMAN2_GAME_DIR` (the game folder) and `RAYMAN2_USER_DIR` (one folder for `ubi.ini`, options
  and saves, ahead of `portable.txt`) are read by the engine on Windows too
  ([docs/DEVIATIONS.md](docs/DEVIATIONS.md) 74).

### Game
- **Arithmetic as the original exe:** where the original compiler kept intermediate results at
  x87 precision (particles, camera, mechanics, AI angles, joystick, animation, text layout,
  sprites), the modern builds now compute them the same way. The regression runs (five
  scenarios and all 70 levels) of the modern build equal those of a build with the original
  compiler in every part; before, particles, camera paths and a few collisions drifted.
- Original engine bugs fixed ([docs/BUGS.md](docs/BUGS.md) 13-15): an `ubi.ini` value of 256-259
  characters overran a buffer at start; a damaged `Game.dsc` overran the animation stack
  message; the script condition "a pad button was just pressed" tested the wrong buttons and
  read before its table.
- Faster loading: texture conversion and the loading screen's scaling do less work per pixel.

## v0.4.0 (2026-12-01)

Gamepad layout, OpenGL 3.3 as the standard renderer on Windows too, high resolutions.

### Windows build
- **The prebuilt Windows exe is now the SDL3 build with the OpenGL 3.3 renderer** (as on Linux):
  the zip holds `Rayman2.exe`, `SDL3.dll` and `DLL/GliGL3vf.dll`. At start an `ubi.ini` naming
  another renderer is switched to OpenGL 3.3 while `DLL/GliGL3vf.dll` is installed; delete that
  file to go back to the install's renderer (the Direct3D 6 renderer stays built in).
- Settings and saves now live in `Documents\UbiSoft\Rayman 2` (as in v0.2.0's SDL builds): the
  first start copies the game folder's `ubi.ini`, options and saves there once. An empty
  `portable.txt` in the game folder keeps everything in the game folder.

### Game
- **Gamepad layout (SDL builds, Windows and Linux):** A jump, X shoot, Y or LB + RB look, LB / RB
  and the right stick turn the camera, RT strafe, Start opens the menu, the d-pad moves like the
  left stick; menus A confirm, B back. The original data bound the pad for the DirectInput pads of
  1999 (on an Xbox pad: B jumped, A shot, Back/Start turned the camera, Start did not open the
  menu; X, Y, the triggers, the right stick and the d-pad did nothing). See the README's Controls.
- **High resolutions:** a `GLI_Mode` ending in `x 32` now takes its size (it fell back to
  640 x 480), and modes wider or taller than 2048 pixels (2560 x 1440, 3840 x 2160) no longer
  crash at start (docs/BUGS.md 11, 12). Both v0.3.x known issues are gone.
- Widescreen: a HUD group centred in an outer third keeps its edge anchor.
- OpenGL 3.3 renderer: untextured surfaces get their diffuse colour.

## v0.3.1 (2026-11-29)

Hotfix for a hang when the rings spawn their particles.

### Fixes
- **Hang at the rings:** shooting the rings in Learn_40 (and any other place that spawns the
  ring sparkle particles, type 21) froze the game for good. The decompiled particle loop never
  advanced its counter; it now ends as in retail (decompilation fix, from upstream). All platforms.

### Known issues
- As v0.3.0: `GLI_Mode` in `ubi.ini` must end in `x 16`; modes wider or taller than 2048 pixels
  crash at start.

## v0.3.0 (2026-11-29)

Hotfix for missing level objects, plus the language and Advanced Settings changes since v0.2.0.

### Fixes
- **Missing level objects:** level content gated by the original's code checks did not appear,
  for example the planks bridge at the start of Learn_40 (65 such checks in 27 levels, among them
  Morb_00, Bast_10, Earth_10-30, Helic_30, Mine_10, Nave_10, Plum_20, Whale_00). The copy
  protection's removal kept these checks from running; they now get the result of an untampered
  original game, so their scripts enable the content as in retail (docs/DEVIATIONS.md 5-6). All
  platforms.
- **Display mode table:** the engine's mode table holds 128 modes instead of 36, so displays that
  report many modes (a 4K display under Wayland: 29) no longer overrun it (docs/BUGS.md 10).

### Known issues
- `GLI_Mode` in `ubi.ini` must end in `x 16` (as Direct3D 6, the renderers list 16-bit modes);
  with `x 32` the game starts at 640 x 480.
- Modes wider or taller than 2048 pixels (2560 x 1440, 3840 x 2160) crash at start; use
  1920 x 1080 (the size the regression runs use) until a later release.

### Game
- **Language screen only at the first start:** once a language was chosen, later starts go
  straight to the main menu (the choice is kept in `ubi.ini`, `LanguageChosen=1`; the language
  itself is still `Language=` and can be changed under Options > Language). CMake
  `R2_LANGUAGE_ONCE` (on).
- **Advanced Settings page:** the main menu's website entry is replaced by "Advanced Settings"
  (English, French, Spanish, Italian, German; the translations are drafts). Its first entry,
  "Dreamcast levels", is on/off (`DreamcastLevels=` in `ubi.ini`) and selectable only when the
  Dreamcast data folder `DCDATA/` from your own disc is in the game folder. The levels themselves
  are not read yet (PLAN "Advanced settings and Dreamcast levels"). Nothing of the game's data is
  changed on disk. CMake `R2_ADVANCED_SETTINGS` (on).

## v0.2.0 (2026-11-29)

First Linux build (32-bit x86) with AppImage, `.deb` and Arch packages; settings and saves per user
in SDL builds. The prebuilt Windows `Rayman2.exe` is the default build as before.

### Game
- **Settings and saves per user (SDL builds):** `ubi.ini`, the options and the save games now live
  in the user's folders instead of the game folder: Windows `Documents\UbiSoft\Rayman 2`; Linux
  `ubi.ini` and `Options/` in `~/.config/UbiSoft/Rayman 2`, `SaveGame/` in
  `~/.local/share/UbiSoft/Rayman 2` (or where `XDG_CONFIG_HOME` / `XDG_DATA_HOME` point). The first
  start copies the game folder's `ubi.ini`, `Data/Options` and `Data/SaveGame` there once; the game
  folder is never written and nothing is overwritten. Put an empty `portable.txt` in the game folder
  to keep everything there as before. CMake `R2_USER_FOLDER` (on).

### Build
- **Linux (32-bit x86):** the game starts, shows the menu and plays levels with the
  OpenGL 3.3 renderer module (`tools/linux-i686.cmake`, see `CMakeLists.txt` for the configure
  line). Its engine state matches the Windows build that uses the same C math branch frame for
  frame in four of the five regression scenarios. The exe now goes to `<build>/<configuration>/`
  with every generator, beside its `DLL/` folder.
- **Linux packages:** AppImage (i686, own SDL3), `.deb` (i386) and an Arch `PKGBUILD`, engine
  only. The launcher `rayman2-pc-sdl --setup` takes an installed game folder or extracts the GOG
  offline installer (innoextract), only what the game reads; see the README's Linux section.
  Built in CI (`.github/workflows/linux.yml`, `tools/linux/package.sh`).
- The Linux build keeps one rounding per float operation with any `-march` (`-ffp-contract=off`):
  distribution flags with FMA changed the results.

### Tools
- `tools/regress.py` runs on Linux too (`python3`, sandbox in the user's cache folder).
- The regression harness gives fixed timer rates, so runs on different systems can be compared.

## v0.1.2 (2026-11-24)

Widescreen HUD fix, Direct3D 6 renderer built in. The prebuilt `Rayman2.exe` is the default
Windows build; the SDL build is source-only for now.

### Game
- **Direct3D 6 renderer built in** (`USE_GLI_DX6`, CMake `R2_GLI_DX6`, on): the
  decompiled `GliDX6vf.dll` is linked into the exe. `GLI_DllFile=GliDX6` in `ubi.ini` uses it
  without `DLL/GliDX6vf.dll`; any other renderer is still loaded from the `DLL` folder as before.
  On Windows 10 and later, native DirectDraw needs the `DWM8And16BitMitigation` compatibility
  layer to list the driver's 16-bit modes (as with the retail DLL).
- **Widescreen HUD kept together:** at wide modes an icon and its counter (or a panel) now move
  to the screen edge as one group, so they keep their 4:3 layout. Before, the hall of doors showed
  the lum counter far from its icon, and the level panel's lum icon outside the panel.

### Build
- **SDL build** (CMake `R2_USE_SDL`, off; SDL3 from vcpkg): window, events, timers, locks and
  input (keyboard, mouse, gamepads) through SDL, the engine loop on the main thread. Windows only
  for now: rendering and sound still use the installed drivers. Alt+Tab returns to fullscreen;
  the window shows once the display is ready. Regression identical to the Win32 build.
- **C runtime branches** for level data files, ini files and engine memory, beside the Win32
  ones (the first step towards Linux). Windows keeps the Win32 API; CMake `R2_C_RUNTIME`
  (`RAYMAN2_C_RUNTIME`) takes the C runtime there too. Regression identical either way.

### Tools
- `tools/run.py --ini KEY=VALUE` sets a key of the sandbox's `ubi.ini` (repeatable).

## v0.1.1 (2026-11-24)

Bug fixes, faster loading, HUD at the screen edges, own icon. First release with a prebuilt
`Rayman2.exe`; you still need your own copy of the game.

### Game
- **Crash at start once a save exists** fixed: on the modern C runtime the engine read file
  names from the wrong place in directory listings, and the startup cleanup of
  `Data/SaveGame/HiddenSlot` recursed until the stack overflowed.
- **Original engine bugs fixed** (`RAYMAN2_FIX_BUGS`, CMake `R2_FIX_BUGS`, on): crashes and
  undefined behaviour of the retail engine, gameplay unchanged. Catalogue and evidence in
  [docs/BUGS.md](docs/BUGS.md); fixed so far: #1-#8 (uninitialised reads in the engine loop,
  sphere culling, magnets and the loading bar, NULL writes in the AbsoluteAxis AI fields, an
  out-of-bounds index on an empty temp path, a read after free at exit, a crash or hang on a
  damaged options file).
- **Faster loading** (`RAYMAN2_FAST_LOADING`, CMake `R2_FAST_LOADING`, on): the loading screen
  no longer waits for a synchronised screen flip at every progress step; the bar is refreshed at
  most every 100 ms. Level loads take about 0.4 s instead of 0.8-1.4 s; image and bar stay.
- **Widescreen HUD at the screen edges:** health bar and lum/cage counters sit in the screen
  corners instead of the corners of the 4:3 band. Menus and the pause screen keep their
  centred 4:3 layout.
- **Window icon:** taskbar and title bar show the exe's icon instead of the generic one
  (DEVIATIONS 12).

### Build
- **Own icon and manifest:** the modern build no longer needs the GOG exe. An original icon
  (generated by `tools/make_icon.py`) and a manifest with the same DPI awareness as retail
  (per monitor) are linked from `Rayman2.exe/src/app/Rayman2.rc`; `local.json` needs only `vc6`.
- clang-cl builds every file (225 of 225) and runs the regression.
- CMake Debug configuration with `/RTC1`; the regression runs clean under it.

## v0.1.0 (2026-11-23)

First release: the decompiled engine as a modern 32-bit Windows build, without copy protection,
with DPI awareness and widescreen. Source only; bring your own game.

### Build
- CMake build with current MSVC (and clang-cl as a second compiler, not complete yet), 32-bit x86.
  Translation units and link order come from upstream's `tu.json`, so new upstream files build
  without edits.
- The GOG exe's resources (icons, DPI-aware manifest) are linked into the build; the window is no
  longer bitmap-scaled by Windows.
- `tools/build_ref.py`: original-toolchain reference build with the fork's defines.

### Game
- **Copy protection removed at the source** (`RAYMAN2_NO_PROTECTION`): no CD check, no hidden
  import resolver, no code executed from level data, no tamper checks in the scripts; level
  relocation tables are read from the first copy in `LEVELS0.DAT`. DEVIATIONS 2-6.
- **`ubi.ini` from the game folder** (`RAYMAN2_LOCAL_UBIINI`) instead of the Windows folder, as
  current installs ship it. DEVIATIONS 1.
- **Widescreen** (`RAYMAN2_WIDESCREEN`). The ratio is computed from the resolution, nothing to
  configure:
  - 3D view Hor+: a wider screen sees more on the sides, the vertical view stays as at 4:3;
  - text, health bar, icons, logos and the loading screen are drawn in a centred 4:3 band;
  - HUD, menu cursor and menu objects (3D objects drawn over the screen) keep their 4:3 size and
    place;
  - 4:3 and taller resolutions (5:4) are unchanged.
  DEVIATIONS 7-9.

### Testing
- Regression harness (`RAYMAN2_REGRESS`, `tools/regress.py`): fixed timing, fixed random seeds and
  a scripted input sequence on a level; the engine state is hashed every frame and compared with a
  recorded baseline. Runs at any display mode (`--mode WxH`).
- `tools/run.py`: runs the game in a sandbox that never writes into your install; direct level
  load, screenshots, timed key presses, display mode.

### Known limitations
- Still needs the install's renderer and sound DLLs and runs on Windows only.
- The modern build's floating-point results differ slightly from the 1999 build (one matrix field
  in the regression hash, from intermediate rounding); every other hashed field matches.
- Widescreen: the windowed/fullscreen switch, window resizing and 21:9 are not tested yet.
