# Roadmap

Milestones of this fork. The detailed plan, its rules and measurements are in [PLAN.md](PLAN.md);
this page is the overview. Milestone numbers are not release numbers: the last column names the
release that shipped a milestone or a large part of it ([CHANGELOG.md](../CHANGELOG.md)). Order can
change when measurements say so. Latest release: v0.8.1 (2026-12-28).

| Milestone | Content | Status | Released in |
|---|---|---|---|
| v0.1 | Modern Windows build, protection removed, DPI aware, widescreen | **done** | v0.1.0 - v0.1.2 |
| v0.2 | Cleanup and original bugs fixed | **done** (2026-12-25) | v0.1.1 - v0.2.0 |
| v0.3 | Solid codebase, portability inventory | **done** (2026-12-25) | v0.7.0 |
| v0.4 | Own sound drivers (no retail sound DLLs) | **done** (2026-12-24: part of the exe on every system) | v0.5.0 (x64), v0.7.0 |
| v0.5 | Platform layer and own renderer (no retail DLLs at all) | mostly done: SDL backends, OpenGL 3.3 renderer (standard since v0.4.0), Linux, 64-bit | v0.2.0 (Linux), v0.4.0, v0.5.0 (64-bit) |
| v0.6 | Frame rate decoupled from game logic | **done** (2026-12-09) | v0.6.0 |
| v1.0 | Windows (32- and 64-bit) and Linux | builds released; all play identically (2026-12-25) | v0.5.0, v0.7.0 |
| cleanup | Code cleanup without new features: dead console and editor code, always-on options, DirectX 6 and the Windows sound backends; strict compiler warnings, one build description, the renderer switchable while the game runs | **done** (2026-12-25) | v0.7.0 |
| later | macOS | in scope, postponed | |
| later | Advanced settings menu (now "Port Options"; replaces the website entry) | **done** (2026-11-29; its Dreamcast switch waits for the reading below) | v0.3.0 |
| later | Port Options in pages: display, graphics, lighting, effects; with the renderer, Moving lights and Bloom | **done** (2026-12-25) | v0.8.0 |
| later | Loading without stutter | music, saving, level changes and the start done (2026-12-26); a test on a slow machine open | v0.8.1 |
| later | Language screen only at the first start | **done** (2026-11-29) | v0.3.0 |
| later | Gamepad hotplug | **done** (2026-12-09) | v0.6.0 |
| later | Gamepad rumble | **done** (2026-12-09) | v0.6.0 |
| later | Homebrew ports (PSP, Wii U, the first Xbox) | open | |
| later | Vulkan renderer: the original's look, transform and lighting on the GPU | **done** (2026-12-25) | v0.7.0 |
| later | Original and modern apart: the lighting extras leave the original renderer | **done** (2026-12-28) | |
| later | Modern renderer beside the original one: lights per pixel, shadows, materials, probes, effects | open | |
| later | Path traced renderer | open, after the modern renderer | |
| later | Reading the Dreamcast level files | inventory done (2026-11-29), loading open | |

How the finished milestones were reached: [history/PLAN_full.md](history/PLAN_full.md).

## v1.0: desktop platforms
Windows (32- and 64-bit) and Linux from one source. The regression run of the 32-bit Windows build is the
one reference for all of them. macOS is in scope but comes after v1.0.

## Loading without stutter
On slow machines the picture stops while something loads. A test that slows down file reads (12 ms for each
open or seek, 20 ms per MB) showed where. With it, the next piece of music no longer holds up the picture,
the save question takes 0.09 s instead of 1.3 s, a level change waits 2.6 s instead of 6.5 s for the disk and
the start 2.7 s instead of 8.1 s (2026-12-26). The game plays the same, and the buffers stay small for
systems with little memory. Open: a test on a slow machine; loading a save, which copies all of its files.

## Later: Vulkan renderer
Two paths side by side. The original's look, on OpenGL and Vulkan, with transform and lighting on the GPU, stays as
it is. A modern renderer is built beside it (Vulkan, 64-bit), and a path traced one after that; the lighting extras
of v0.7.0 and v0.8.0, which were built onto the original path, are removed (2026-12-28). A GPU physics step simulates what is
only drawn: particles and debris that bounce and settle on the level, parts thrown off enemies
and objects; it never feeds the game logic, so the game plays exactly as before. The first step, a Vulkan driver of the
existing interface, is done (2026-12-09: CMake `R2_GLI_VK`, same picture as OpenGL); so are transform and
lighting of the level's elements on the GPU (64-bit builds). Open: PLAN, "Vulkan renderer".

## Later: Dreamcast level files
The engine reads the PC release's level files. Goal: also load the levels of the Dreamcast
release, beside the PC ones. Inventory first: which files and structures differ from the PC
format (container, relocation, textures, sound banks), and whether each difference is read at
load time or converted offline. Nothing about the format is assumed until measured.

## Later: homebrew ports
PSP and the first Xbox (memory budget to measure first), and Wii U (big-endian data: swap at load
time or convert offline).

## Open decisions
- Big-endian data: swap at load time or convert offline.
- License: none so far, as the decompilation.
