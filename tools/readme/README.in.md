# Rayman 2 Online

Play **Rayman 2: The Great Escape** with **one to four players on Windows 10 or newer**. Start a Story alone or invite friends over a trusted LAN or private VPN. The host saves the party’s progress. Each player needs the GOG PC edition and the same co-op build.

This project is a fork of **[Torisutan/rayman2-pc-sdl](https://github.com/Torisutan/rayman2-pc-sdl)**, the portable engine built on [Torisutan’s Rayman 2 PC decompilation](https://github.com/Torisutan/rayman2-pc-decomp). The co-op implementation lives in [`coop/`](coop/).

**[Download the Windows co-op playtest](https://github.com/GianniGr/rayman2-online/releases/latest)** · [Build from source](coop/README.md) · [Original engine](https://github.com/Torisutan/rayman2-pc-sdl)

## Play together

**Updating to v0.5.1?** You can continue your v0.5.0 Story. Stop hosting, close the game and back up the host’s entire `coop-saves` folder first. Everyone needs the same build to play together. The Windows download for v0.5.1 is **`32cbb8e22617`**.

**[RayTogether](https://github.com/GianniGr/RayTogether-Launcher/releases/latest)** can install and update the mod on 64-bit Windows 10 or newer with .NET Framework 4.8. Select your installed `Rayman2.exe` and choose **Play**. If the launcher bundle is still on an older build, everyone can use the same manual ZIP below.

**RecompLauncher:** use **Updates → Update** when the bundle with v0.5.1 appears. Keep your `recompdata` folder. In **Easy Setup**, choose the GOG folder containing `Rayman2.exe`. **Play** opens RayTogether with that folder selected.

1. **Host:** open **Multiplayer**. Press **Enter** on **Host IP** to select your LAN or VPN address. Choose **Host Game**, set **Max Players** to 2, 3 or 4 including yourself, and pick a Story slot. This opens the lobby.
2. **Friends:** choose **Multiplayer → Join Game**, enter the host’s address and port (default `28772`), then select **Connect** and **Ready**.
3. **Host:** when everyone is ready, choose **Start Game**. If you’re alone, the game asks “Are you sure you want to play alone?” **No** is selected first and keeps the lobby open. Choose **Yes** to start. Friends can fill empty places later.

**Correcting your name or IP address:** Backspace leaves the page. Press **Delete** to clear the line, or start typing to replace the finished value. This corrects the IP address instructions in `START-HERE.txt`. If MULTIPLAYER disappears from the pause menu after you press Backspace, close the menu and open it again.

**Dedicated server:** in RayTogether, choose **Host server**, a Story or Quick Play, then **Start server**. After `READY`, open **Multiplayer → My Server → Join** on the host PC. Friends use **Join Game** as above. With RayTogether v0.1.6 or newer and this game build, the host can also start alone here. Closing the game leaves the dedicated server running. Use **Stop server** in RayTogether.

### Standalone setup

1. Download `OpenSpace-Coop-4P-32cbb8e22617.zip` from [Releases](https://github.com/GianniGr/rayman2-online/releases) on each PC. Extract it into a fresh, writable folder **outside** the installed game and any previous co-op folder.
2. Check that you have OpenGL 3.3, the Microsoft Visual C++ **x86** Redistributable and Python 3.8 or later on PATH. Run `Setup.cmd` and select your GOG folder or `Rayman2.exe`.
3. Run `Play.cmd` and follow the lobby steps above. See [the setup and controller guide](coop/private_kit/START-HERE.txt) for remapping, compatibility checks and troubleshooting.

### Hosting and saves

**Host Game** ends when the host leaves. To run a standalone dedicated server, use `Server.cmd --story --choose-ip`, select a shared address and join through **Join Game**. This option needs two players to start. Use one hosting method at a time. The server has no password. Keep the firewall on and never forward the port on your router.

**Where are my Stories?** With standalone RayTogether, look in `%LOCALAPPDATA%\RayTogether\OpenSpace-Coop\coop-saves`. With RecompLauncher, look in `recompdata\OpenSpace-Coop\coop-saves`. For the manual ZIP, look in the extracted co-op folder. To move a Story, copy the complete folder, including backups, into an empty destination before hosting. Keep your backup if you might return to an older version. Original single-player saves stay separate. Share only the original ZIP; configured folders contain private information.

**All three slots complete?** Close the game and stop the server. Move the host’s entire `coop-saves` folder somewhere safe outside the co-op folder. This gives you three empty slots the next time you host. Keep the old folder, since moving it also takes any unfinished Stories with it. Never merge save folders.

### Playtest status

**v0.5.1** fixes a server stop on return visits and restores the bonus race. The score page counts the Lums and cages you found in that level. Find them all in a level with a bonus race, then have Player 1 press **Shoot** to continue. If you finished the level in v0.5.0, take its normal exit again.

**Bonus race:** press **Left** or **Right** to start, then alternate them. You get one try each time you enter. There’s no early exit or immediate retry. Everyone returns to the Hall of Doors after the prize sequence. A win can still show “Try again!” even though the host awards the prize.

If you stop the server and host a Story again, Players 2–4 can start with 12 health instead of their saved health. See [release notes and known issues](https://github.com/GianniGr/rayman2-online/releases).

Testing took place on one PC, mostly with two players. We used prepared saves to check the race and the ending, including a vote near the end of the credits. Nobody has played this version from New Game to the credits in one run. We haven’t tested two PCs or a real internet connection.

### Reporting a problem

From RayTogether v0.1.7 on, choose a **Game** or **Server** report on the Rayman 2 page and select **Download ZIP** to save `crash.txt`. Server reports are on the host PC. RayTogether and standalone `Play.cmd` can open a GitHub draft after you confirm. Review it before posting. Leave `*-link.txt` connection diagnostics, names, addresses, local paths and saves out of reports.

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
