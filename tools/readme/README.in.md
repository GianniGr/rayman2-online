# Rayman 2 Online

Play **Rayman 2: The Great Escape** with 2–4 players on Windows over a shared LAN or VPN. One host runs the campaign and saves the party’s progress. Each player needs their own copy of the GOG PC edition.

This project is a fork of **[Torisutan/rayman2-pc-sdl](https://github.com/Torisutan/rayman2-pc-sdl)**, the portable engine built on [Torisutan’s Rayman 2 PC decompilation](https://github.com/Torisutan/rayman2-pc-decomp). The co-op implementation lives in [`coop/`](coop/).

**[Download the Windows co-op playtest](https://github.com/GianniGr/rayman2-online/releases/latest)** · [Build from source](coop/README.md) · [Original engine](https://github.com/Torisutan/rayman2-pc-sdl)

## Play together

**[RayTogether](https://github.com/GianniGr/RayTogether-Launcher/releases/latest)** can install and update the mod for you. Select your installed `Rayman2.exe` and choose **Play**. Everyone should use the same build.

For a dedicated session, start Story or Quick Play from RayTogether. The host opens **Multiplayer → My Server** to preview the lobby, then chooses **Join**. Guests open **Join Game**, enter the host’s LAN or VPN address and port, and choose **Connect**. Once at least two people have joined and everyone is **Ready**, the host chooses **Start Game**. Keep the launcher server running to let friends continue if the host closes the game.

### Standalone setup

1. Download the same `OpenSpace-Coop-4P-<build>.zip` release asset on each PC. Extract it to a writable folder **outside** the installed game. Leave the game’s original files in place.
2. Run `Setup.cmd` and select your installed game folder or `Rayman2.exe`. Run `Play.cmd` to launch.
3. **Host:** open **Multiplayer → Host Game**. Pick a shared LAN or VPN address, player capacity and story slot.
4. **Friends:** choose **Multiplayer → Join Game** and enter the host’s address and TCP port (default `28772`). The session starts when two players join.

For manual installation, use Python 3.8+ on PATH, the Microsoft Visual C++ x86 Redistributable and OpenGL 3.3. See [the setup and controller guide](coop/private_kit/START-HERE.txt) for remapping, compatibility checks and troubleshooting.

### Hosting and saves

**Host Game** starts a server tied to the host’s game. For a server that stays online when the host closes the game, run `Server.cmd --story --choose-ip` separately. Choose a shared interface and join through **Join Game** using that address. Keep the server process running.

The host owns the story saves. Stop hosting before backing up or moving the **entire** `coop-saves` folder. Use a trusted LAN or VPN; the game protocol is not designed for public internet hosting.

### Playtest status

**v0.4.0** improves checkpoint saving, passenger recovery, guest movement and camera tracking. Join Game remembers your last address. Port Options is under **Options → Video**. For skippable scenes, each player can vote with Enter, Start or the bottom face button (Cross on PlayStation). Some scenes require a full first viewing.

With [RayTogether v0.1.4](https://github.com/GianniGr/RayTogether-Launcher/releases/tag/v0.1.4), choose **Download ZIP** after a game crash to save a local report. **Report game crash** opens a GitHub draft after you confirm. Standalone `Play.cmd` can also offer a draft. You decide what to submit.

Local parties have completed the Woods of Light, the Fairy Glade and the Marshes of Awakening and reached the Bayou. A full Story run through the ending and testing across multiple PCs are still pending. Some scripted sequences, guest animations and recovery after a fall need further testing.

## Development

Follow the [co-op build guide](coop/README.md) to generate and build the dedicated server and graphical client together. The co-op setup script uses a pinned engine revision from Git history. The root CMake project builds the underlying engine.

<details>
<summary>Upstream engine documentation, releases and build options (single-player)</summary>

The following instructions describe [Torisutan’s upstream port](https://github.com/Torisutan/rayman2-pc-sdl), not the online playtest above.

## rayman2-pc-sdl

A portable engine for **Rayman 2: The Great Escape**, built from the decompiled PC source of
[rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp) (the retail `Rayman2.exe`,
GOG release, rebuilt byte for byte). This fork builds it with current compilers, removes the copy
protection, fixes the original engine's bugs, adds modern display and gamepad support, and runs on
Linux through SDL3. The original engine structure (modules, names, data structures, coding style)
is kept; every departure is listed in [docs/DEVIATIONS.md](docs/DEVIATIONS.md).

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
  (`Rayman2.exe`, `SDL3.dll`, `DLL/GliGL3vf.dll`) into the game folder. Needs the Visual C++
  2015-2022 redistributable (x64 for `win64`, x86 for `win32`). The OpenGL 3.3 renderer is used
  while `DLL/GliGL3vf.dll` is there; in the 32-bit build delete it to go back to the install's
  renderer (the 64-bit build has no other).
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

SDL builds (Linux, Windows SDL) keep `ubi.ini`, options and saves per user: Windows
`Documents\UbiSoft\Rayman 2`, Linux `$XDG_CONFIG_HOME` / `$XDG_DATA_HOME` under
`UbiSoft/Rayman 2`. A `portable.txt` in the game folder keeps them in the game folder.

Started from anywhere (SDL builds, Windows and Linux): `RAYMAN2_GAME_DIR` names the game folder,
and `RAYMAN2_USER_DIR` one folder for `ubi.ini`, options and saves, used even with
`portable.txt`. Without `RAYMAN2_GAME_DIR`, and outside a game folder, the game asks for the
installed game folder once with a folder dialog and remembers it (Windows
`%APPDATA%\rayman2-pc-sdl\gamedir`, Linux `~/.config/rayman2-pc-sdl/gamedir`, the file
`--setup` writes).

## Controls

Keyboard: as in the original game.

Gamepad (SDL builds; Xbox layout, other pads by position):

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

The Windows build without SDL uses DirectInput and the original game's pad bindings.

## Building

Windows: Visual Studio 2022+ with the C++ x86 tools, CMake 3.20+, Python 3, and Visual C++ 6.0
for `DINPUT.LIB` only. Create `local.json` in the repository root: `{ "vc6": "C:\\path\\to\\VC6" }`.

```
cmake -S . -B build-cmake -A Win32
cmake --build build-cmake --config Release
```

SDL3 build with the OpenGL 3.3 renderer (SDL3 from Visual Studio's vcpkg, manifest mode):

```
cmake -S . -B build-gl -A Win32 -DR2_USE_SDL=ON -DR2_GLI_GL3=ON -DVCPKG_TARGET_TRIPLET=x86-windows ^
      -DCMAKE_TOOLCHAIN_FILE="%VCINSTALLDIR%vcpkg\scripts\buildsystems\vcpkg.cmake"
cmake --build build-gl --config Release
```

Copy the exe (and, for the SDL build, `SDL3.dll` and `DLL/GliGL3vf.dll`) into the game folder;
`GLI_DllFile=GliGL3` in `ubi.ini` selects the OpenGL renderer.

Linux: gcc with 32-bit support, CMake, Ninja, 32-bit SDL3 (Debian/Ubuntu `gcc-multilib`
`libsdl3-dev:i386`; Arch `lib32-sdl3`).

```
cmake -S . -B build-linux -G Ninja --toolchain tools/linux-i686.cmake -DCMAKE_BUILD_TYPE=Release \
      -DR2_USE_SDL=ON -DR2_SND_LINKED=ON -DR2_GLI_DX6=OFF -DR2_GLI_GL3=ON
cmake --build build-linux
tools/linux/package.sh VERSION build-linux OUT deb appimage   # optional packages
```

CMake options (default in brackets):

{{options}}

The original-toolchain build (byte matching) is upstream's: [BUILDING.md](BUILDING.md).

## Tools

| Command | Purpose |
|---|---|
| `python tools/run.py EXE --level Morb_00 --shot 10` | run in a sandbox (the install is never written), load a level, take screenshots |
| `python tools/regress.py run EXE OUT` / `diff A B` | regression run and comparison |
| `python tools/build_ref.py --define ...` | original-toolchain build with the fork's defines |

## Documentation

[docs/ROADMAP.md](docs/ROADMAP.md) milestones · [docs/PLAN.md](docs/PLAN.md) plan, rules,
measurements · [docs/DEVIATIONS.md](docs/DEVIATIONS.md) departures from the original structure ·
[docs/architecture.md](docs/architecture.md) engine structure · [BUILDING.md](BUILDING.md) upstream
build

</details>

## Credits

- [Torisutan/rayman2-pc-sdl](https://github.com/Torisutan/rayman2-pc-sdl): the original portable engine and parent of this fork.
- [rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp): the decompilation this fork
  is built on.
- [Ray2Fix](https://github.com/spitfirex86/Ray2Fix) by Spitfire_x86 (MIT): the Hor+ formula and the
  full-width sprite rule of the widescreen support.

## Legal

The prebuilt binaries on the Releases page are compiled from this source. They contain no game
data, assets or original Ubisoft binaries and run only with your own copy of the game (GOG
release). Rayman is a trademark of Ubisoft. This project is not affiliated with or endorsed by
Ubisoft.
