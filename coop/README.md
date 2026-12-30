# Rayman 2 Online · v0.5.1

This directory contains the co-op playtest source for **Windows 10 or newer**. The game port comes from [Torisutan/rayman2-pc-sdl](https://github.com/Torisutan/rayman2-pc-sdl). The co-op installers target its exact base revision `0379c83877bb864177912c00306d3f8db1423332`.

Clone the fork with history so setup can archive the engine base. See [launcher integration](net/LAUNCHER.md) for the dedicated host and save interface. For prebuilt downloads and checksums, see [Releases](https://github.com/GianniGr/rayman2-online/releases).

## Updating and playing

The Windows v0.5.1 download is build `32cbb8e22617`. You can continue a v0.5.0 Story. Everyone in the party needs the same build. Before updating, stop the server, close the game and back up the host’s entire `coop-saves` folder, including its backup files. See [installation and hosting](../README.md#play-together) for the folder locations and lobby steps.

In the game, **Backspace** leaves the name or IP address page. Press **Delete** to clear the line or start typing to replace the finished value. This corrects the IP address instructions in `private_kit/START-HERE.txt`.

The bonus race gives you one try each time you enter. Press **Left** or **Right** to start, then alternate them. The party returns to the Hall of Doors after the prize sequence. If you win, the host awards the prize even when the game shows a losing message.

## Crash reports

From [RayTogether](https://github.com/GianniGr/RayTogether-Launcher/releases/latest) v0.1.7 on, the Rayman 2 page lists the ten most recent game and server reports. Select the report and choose **Download ZIP** to save `crash.txt`. Choose **Report game crash** or **Report server issue** to review a GitHub draft. No ZIP is uploaded automatically.

Server reports are on the host PC. They include available exit codes, level, tick and recognized failure reason. Dedicated server restart attempts appear immediately. For **Host Game**, RayTogether checks the server log when the server closes. Missing or incomplete logs can prevent a report. A failure during Stop can be missed if the server exits normally without recording it.

If the game crashes during a standalone **Play.cmd** session, you can open a draft in [Rayman 2 Online Issues](https://github.com/GianniGr/rayman2-online/issues). Opening the draft sends the public build ID and game exit code to GitHub through your browser. You decide whether to post. Please include the level, player count and what happened. Leave out personal details, network addresses and save files.

If the RayTogether launcher itself crashes, use [RayTogether Issues](https://github.com/GianniGr/RayTogether-Launcher/issues).

The game can also leave `profile-<id>-link.txt` beside your profile after a connection problem or a server shutdown. It may contain part of a server message, an address or details about a process exit. Leave `*-link.txt` files out of reports and manual transfers. RayTogether keeps them in the previous installation when updating.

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
./build.ps1 -Source patched
./build.ps1 -Source client
python -B qa/peer_check.py local
```

Refresh restores the OpenGL renderer, HUD and controller support automatically. If you prepared without compiling, pass `-Game` on each first build. Keep the original line endings in `coop/`: installation checks the hashes of both the inputs and the resulting files.

## Checks and packaging

`python -B qa/check_local.py --build` runs Python, presentation, native, controller, installed-data and local network checks and rebuilds the pair. Install Node.js for the presentation checks. Logs and results go in `buildlogs/`. A full run requires private gameplay recordings under `T106_EVIDENCE` and `RAZOR_EVIDENCE`. A clean checkout lacks these recordings. Some standalone test programs also need additional fixture code or expect the original headers before the host and client patches are applied. The full suite will not pass on a clean checkout.

To check the crash prompts and launcher handoff separately, run `python -B -m unittest qa.test_crash_reports qa.test_split_launcher`. `qa/peer_check.py local` compares the installed game data, relay and both builds against the expected host and client sources. It does not test network connectivity or gameplay.

After a passing build, `python -B qa/private_build.py` writes `buildlogs/OpenSpace-Coop.zip`. Use the first 12 hex digits of the SHA-256 of its `OpenSpace-Coop/checksums.json` as the build ID in `OpenSpace-Coop-4P-<id>.zip`. Each player needs the same build and game data. Local builds can have different IDs.

## Source map

- `install.py`, `work/` and the component installers apply hooks to both copies.
- `campaign_patch.py` applies the changes in `campaign_patch/` to the host and client. Its manifest records each expected input, patch and result. Comments that cite `shared/play/` refer to historical development scripts. The checked-in patches contain the changes needed to build.
- `net/` runs the relay, campaign host, reconnect and save recovery.
- `actors/`, `campaign/`, `world/`, `combat/`, `life/` and `checkpoint*/` implement shared gameplay and persistence.
- `view/`, `menu/`, `labels/` and `wgl/` implement client presentation and input.
- `private_kit/` contains the standalone distribution entry points. `qa/` contains verification tools and packaging code.
