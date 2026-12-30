rayman2-pc-sdl {version} - modern Rayman2.exe (SDL3, OpenGL 3.3, Vulkan), {bits}
https://github.com/Torisutan/rayman2-pc-sdl

A drop-in replacement for the game's Rayman2.exe, built with current MSVC from the decompiled
engine: no copy protection, DPI aware, widescreen (Hor+ 3D view, 4:3 menus, HUD at the screen
edges), high resolutions, high frame rate (the game logic keeps its speed), faster loading,
original engine crashes fixed, gamepad support with rumble, OpenGL 3.3
and Vulkan 1.3 renderers. No game data is included: you need your own copy of the game (GOG
release).

Install
1. Back up the Rayman2.exe in your game folder.
2. Copy Rayman2.exe and SDL3.dll into the game folder.
3. Start it. If Windows reports VCRUNTIME140.dll missing, install the Microsoft Visual C++
   Redistributable for Visual Studio 2015-2022, {redist} version.
Started outside a game folder, it asks for the installed game folder once (a folder dialog) and
remembers it. RecompLauncher installs it from the repository and passes the folder itself.

Renderers: OpenGL 3.3 (the default) and Vulkan 1.3, both built into the exe. Port Options, Graphics
changes it in the game; ubi.ini chooses the one to start with:
GLI_DllFile=GliGL3 or GLI_DllFile=GliVK (any other value is set to GliGL3 at the start).
{renderer} A DLL\GliGL3vf.dll of an earlier version is not used any more and can be deleted.
The display mode comes from GLI_Mode.

Settings and saves: Documents\UbiSoft\Rayman 2. The first start copies the game folder's ubi.ini,
options and saves there once. An empty file named portable.txt in the game folder keeps them in
the game folder instead.

Port Options (main menu): the pages Display (High FPS, VSync, FPS limit, Interpolation, Widescreen),
Graphics (renderer, anisotropy, render scale, anti-aliasing), Modern graphics (64-bit, Vulkan: on or off,
quality, shadows, glow light, bloom), then Rumble and Dreamcast levels. Entries the renderer or the graphics card cannot do are greyed out; what this build can never
do is not listed.

Gamepad (Xbox layout): A jump, X shoot, Y or LB+RB look, LB/RB and right stick camera, RT strafe,
Start menu, d-pad or left stick move; menus A confirm, B back. Rebind the buttons in Options >
Controls > Gamepad buttons.

Logs: Documents\UbiSoft\Rayman 2\logs (the 5 newest runs); attach the newest to a bug report.
After a crash or a failed start the game offers to open a filled-in GitHub report in the browser;
it sends nothing itself. CrashReport=0 in ubi.ini turns the question off.

Known limitations: see CHANGELOG.md in the repository. Report problems on GitHub.

Rayman is a trademark of Ubisoft. This project is not affiliated with or endorsed by Ubisoft.
