# Building

You need your own copy of the game to play; building needs no game files.

## Windows

- **Visual Studio 2022 or newer** with "Desktop development with C++", its CMake and its vcpkg
- **Python 3** (makes the program's icon)

In a "Developer PowerShell for VS" (it sets `VCPKG_ROOT`; with a vcpkg of your own set it yourself):

```
cmake --preset windows-x64
cmake --build --preset windows-x64
```

The first line also fetches and builds SDL3 (`vcpkg.json`). `windows-x86` is the 32-bit build. Copy
`Rayman2.exe` and `SDL3.dll` from `build/windows-x64/Release` into the game folder.

## Linux

gcc or clang, CMake 3.24, Ninja and SDL3:

| | Packages |
|---|---|
| Debian, Ubuntu | `gcc cmake ninja-build libsdl3-dev` |
| Arch | `gcc cmake ninja sdl3` |
| 32-bit build on Debian, Ubuntu | also `gcc-multilib libsdl3-dev:i386` (after `dpkg --add-architecture i386`) |
| 32-bit build on Arch | also `lib32-gcc-libs lib32-sdl3` |

```
cmake --preset linux
cmake --build --preset linux
```

`linux` builds for the machine's processor (x86_64, aarch64), `linux-i686` for 32-bit x86. Start the
program with the game folder named in `RAYMAN2_GAME_DIR`; without it the game asks once.

Packages: `tools/linux/package.sh VERSION BUILD_DIR OUT_DIR deb appimage` makes the `.deb` and the
AppImage, `tools/linux/PKGBUILD` the Arch package.

## Options

Add them to the first line, e.g. `cmake --preset windows-x64 -DR2_GLI_VK=ON`. The list is in
[README.md](README.md#building). The releases are built with
`R2_GLI_VK`, the Vulkan renderer. It needs the Vulkan SDK, or on Linux the Vulkan headers and `glslc` (Debian, Ubuntu
`libvulkan-dev glslc`, Arch `vulkan-headers shaderc`).

Every compiler warning is an error. If a compiler newer than ours finds something new, add
`--compile-no-warning-as-error` to the first line, and tell us.

## Checking a change

The regression run plays fixed input and hashes the engine's state in every frame. Record it before
a change and compare after it. `local.json` in the repository's root names your game's exe:

```
{ "gog": "D:/Rayman 2/Rayman2.exe" }
```

```
python tools/regress.py all EXE build/regress/before
python tools/regress.py all EXE build/regress/after --base build/regress/before
```

`python tools/run.py EXE --level Morb_00 --shot 10` starts one level and takes a screenshot. Both run
on a copy; the game folder is never written to.

The byte-matching build with the original compiler belongs to the
[decompilation](https://github.com/Torisutan/rayman2-pc-decomp); this repository's last state that
still had it is the tag `pre-cleanup`.
