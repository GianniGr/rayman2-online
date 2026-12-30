# rayman2-pc-sdl

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

A portable engine for **Rayman 2: The Great Escape** on Windows and Linux, 32- and 64-bit. It has no
copy protection, fixes the original engine's bugs, and adds widescreen, high frame rates, gamepad
support and OpenGL and Vulkan renderers.

It grew out of [rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp), the finished
decompilation of the retail `Rayman2.exe` (GOG release), and has been a project of its own since
December 2026: it no longer follows the decompilation or matches the retail bytes. The original
engine structure (modules, names, data structures, coding style) is kept; every departure is
listed in [docs/DEVIATIONS.md](docs/DEVIATIONS.md).

You need your own copy of the game. This repository contains no game data and no executables.

## Status

{{status}}

Every change is measured with a regression harness (fixed input, engine state hashed every frame,
compared against a baseline).

Details: [CHANGELOG.md](CHANGELOG.md). Next: [docs/ROADMAP.md](docs/ROADMAP.md).

## Install

Latest release: **[v{{version}}](https://github.com/Torisutan/rayman2-pc-sdl/releases/tag/v{{version}})**
({{date}}): {{summary}} Older ones: [Releases](https://github.com/Torisutan/rayman2-pc-sdl/releases).

{{downloads}}

On a 64-bit system take the 64-bit file: it needs no 32-bit libraries.

- **Windows:** back up the game folder's `Rayman2.exe`, then copy the zip's contents
  (`Rayman2.exe`, `SDL3.dll`; up to v0.6.3 also `DLL/GliGL3vf.dll`) into the game folder. Needs the Visual C++
  2015-2022 redistributable (x64 for `win64`, x86 for `win32`). The renderers
  are part of the exe.
- **Renderer:** OpenGL 3.3 (default) or Vulkan 1.3: Port Options, Graphics.
- **Linux:** the AppImage (any distribution; make it executable), the tarball (the AppImage's
  folder, start its `AppRun`) or the `.deb`; Arch: `tools/linux/PKGBUILD` (the release) or
  `tools/linux/git/PKGBUILD` (the newest commit, `rayman2-pc-sdl-git`). The `i686` builds need
  the system's 32-bit OpenGL, window and audio libraries (Arch `lib32-sdl3` `lib32-mesa`,
  Debian/Ubuntu `libsdl3-0:i386` after `dpkg --add-architecture i386`). The first start asks for
  the installed game folder (the one with `Data/`) with a folder dialog and remembers it. Or, in a
  terminal:

  ```
  rayman2-pc-sdl --setup /path/to/Rayman2        # installed game folder (holds Data/)
  rayman2-pc-sdl --setup setup_rayman_2_*.exe    # or the GOG offline installer (needs innoextract)
  rayman2-pc-sdl                                 # play
  ```

  The game folder is only read. `RAYMAN2_GAME_DIR` overrides it.
- **RecompLauncher:** install it there and pick your installed game folder (the one with `Data/`)
  when it asks; it is only read and has to stay where it is. The launcher picks the right file
  for the system. `ubi.ini`, options and saves stay in the launcher's data folder for the game
  (`recomplauncher.json`).

The game keeps `ubi.ini`, options and saves per user: Windows
`Documents\UbiSoft\Rayman 2`, Linux `$XDG_CONFIG_HOME` / `$XDG_DATA_HOME` under
`UbiSoft/Rayman 2`. A `portable.txt` in the game folder keeps them in the game folder.

Started from anywhere: `RAYMAN2_GAME_DIR` names the game folder,
and `RAYMAN2_USER_DIR` one folder for `ubi.ini`, options and saves, used even with
`portable.txt`. Without `RAYMAN2_GAME_DIR`, and outside a game folder, the game asks for the
installed game folder once with a folder dialog and remembers it (Windows
`%APPDATA%\rayman2-pc-sdl\gamedir`, Linux `~/.config/rayman2-pc-sdl/gamedir`, the file
`--setup` writes).

## Controls

Keyboard: as in the original game.

Gamepad (Xbox layout, other pads by position):

| Button | In game | In menus |
|---|---|---|
| Left stick, D-pad | move | select |
| A | jump, helicopter | confirm |
| B | | back |
| X | shoot (hold to charge) | |
| Y, or LB + RB | look (first person) | |
| LB / RB, right stick | camera left / right | list down / up |
| RT | strafe | |
| Start | menu | back (main menu) |

## Options

**Port Options** in the main menu:

- **Display**: High FPS, VSync, FPS limit, Interpolation, Widescreen
- **Graphics**: renderer (OpenGL, Vulkan), anisotropy (texture filtering), render scale, anti-aliasing
- **Modern graphics** (a new renderer in the making: 64-bit, Vulkan): on or off, quality (low to ultra: the settings here and in Graphics at once), shadows, glow light, bloom
- Rumble, Dreamcast levels

Entries the renderer or the graphics card cannot do are greyed out. The Graphics options and Modern graphics are off by default.

What each option does: [CHANGELOG.md](CHANGELOG.md), v0.7.0.

## Building

Windows: Visual Studio 2022 or newer with the C++ tools and vcpkg, and Python 3. In a "Developer
PowerShell for VS":

```
cmake --preset windows-x64
cmake --build --preset windows-x64
```

Linux: gcc or clang, CMake, Ninja and SDL3 (Debian/Ubuntu `libsdl3-dev`, Arch `sdl3`):

```
cmake --preset linux
cmake --build --preset linux
```

`windows-x86` and `linux-i686` are the 32-bit builds. The program is in `build/PRESET/Release`; on
Windows copy it and `SDL3.dll` into the game folder. More: [BUILDING.md](BUILDING.md).

CMake options (default in brackets):

{{options}}

## Tools

| Command | Purpose |
|---|---|
| `python tools/run.py EXE --level Morb_00 --shot 10` | run in a sandbox (the install is never written), load a level, take screenshots |
| `python tools/regress.py run EXE OUT` / `diff A B` | regression run and comparison |

## Documentation

[docs/ROADMAP.md](docs/ROADMAP.md) milestones · [docs/PLAN.md](docs/PLAN.md) plan, rules,
measurements · [docs/DEVIATIONS.md](docs/DEVIATIONS.md) departures from the original structure ·
[docs/architecture.md](docs/architecture.md) engine structure · [BUILDING.md](BUILDING.md)

## Credits

- [rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp): the decompilation this engine
  started from.
- [Ray2Fix](https://github.com/spitfirex86/Ray2Fix) by Spitfire_x86 (MIT): the Hor+ formula and the
  full-width sprite rule of the widescreen support.

## Legal

The prebuilt binaries on the Releases page are compiled from this source. They contain no game
data, assets or original Ubisoft binaries and run only with your own copy of the game (GOG
release). Rayman is a trademark of Ubisoft. This project is not affiliated with or endorsed by
Ubisoft.
