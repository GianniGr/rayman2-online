# Rayman 2 Online · v0.4.0

This directory contains the Windows co-op playtest source. The game port comes from [Torisutan/rayman2-pc-sdl](https://github.com/Torisutan/rayman2-pc-sdl). The co-op installers target its exact base revision `0379c83877bb864177912c00306d3f8db1423332`.

Clone the fork with history so setup can archive the engine base. See [launcher integration](net/LAUNCHER.md) for the dedicated host and save interface. For prebuilt downloads and checksums, see [Releases](https://github.com/GianniGr/rayman2-online/releases).

## Crash reports

[RayTogether v0.1.4](https://github.com/GianniGr/RayTogether-Launcher/releases/tag/v0.1.4) keeps up to ten local game crash reports. Choose **Download ZIP** to save a copy of the latest report or **Report game crash** to review a GitHub draft. The ZIP contains a short text report with the exit code, versions, timestamps and dedicated server status. Saves and player profiles stay on your PC. No ZIP is uploaded automatically.

If the game crashes during a standalone **Play.cmd** session, you can open a draft in [Rayman 2 Online Issues](https://github.com/GianniGr/rayman2-online/issues). Opening the draft sends the public build ID and game exit code to GitHub through your browser. You decide whether to post. Please include the level, player count and what happened. Leave out personal details, network addresses and save files.

If the RayTogether launcher itself crashes, use [RayTogether Issues](https://github.com/GianniGr/RayTogether-Launcher/issues).

## Build on Windows

Use a short checkout path, PowerShell 7, Git, `tar.exe`, `curl.exe`, Python 3.8+, and Visual Studio 18 Community with C++ x86 tools, a Windows SDK, CMake and Ninja. The controller installer downloads and verifies the pinned SDL3 development archive. You need the GOG PC game for gameplay and installed-data checks.

From the repository root, run:

```powershell
cd coop
./setup.ps1 -Game 'C:\Games\Rayman 2\Rayman2.exe'
python -B qa/peer_check.py local
```

`setup.ps1` archives the pinned Git object and installs the headless host in `patched/` and the Win32 OpenGL client in `client/`. Use `-PrepareOnly` instead of `-Game` to generate both trees without compiling. The script refuses to overwrite an existing archive or source tree. Make changes to the authored files here; the generated trees are disposable.

To rebuild an already configured pair:

```powershell
python -B refresh.py patched client
python -B wgl/install.py client
./build.ps1 -Source patched
./build.ps1 -Source client
python -B qa/peer_check.py local
```

Reinstall WGL after every refresh because refresh replaces the client CMake configuration. If you prepared without compiling, pass `-Game` on each first build.

## Checks and packaging

`python -B qa/check_local.py --build` runs the offline, loopback, installed-data and native checks and rebuilds the pair. Install Node.js for the presentation checks. Logs and build results go in `buildlogs/`. The full release suite requires private gameplay recordings under `T106_EVIDENCE` and `RAZOR_EVIDENCE`. A clean checkout lacks these recordings, so some replay tests will fail. To check the crash prompts and launcher handoff independently, run `python -B -m unittest qa.test_crash_reports qa.test_split_launcher`. Full campaign and multi-PC playthroughs remain outstanding.

After a passing build, `python -B qa/private_build.py` writes `buildlogs/OpenSpace-Coop.zip`. Use the first 12 hex digits of the SHA-256 of its `OpenSpace-Coop/checksums.json` as the build ID in `OpenSpace-Coop-4P-<id>.zip`. Each player needs the same build and game data. Local builds can have different IDs.

## Source map

- `install.py`, `work/` and the component installers apply hooks to both copies.
- `net/` runs the relay, campaign host, reconnect and save recovery.
- `actors/`, `campaign/`, `world/`, `combat/`, `life/` and `checkpoint*/` implement shared gameplay and persistence.
- `view/`, `menu/`, `labels/` and `wgl/` implement client presentation and input.
- `private_kit/` contains the standalone distribution entry points. `qa/` contains verification tools and packaging code.
