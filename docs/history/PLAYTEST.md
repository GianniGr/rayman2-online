# Playtest checklist

A human plays, the findings are recorded here. The regression run (PLAN Phase 1) covers one level
without input; this list covers what it cannot see: menus, input devices, focus changes, sound,
saves, the display options.

Every finding ends up in exactly one place:
- **`docs/BUGS.md`** row: a crash or undefined behaviour of the original engine (Phase 3 rules).
- **`docs/PLAN.md`** open item: a fork regression or a missing feature of a backend.
- **"original behaviour"**: the retail exe does the same (checked in the same sandbox, same
  driver). Noted in the log below, nothing else to do.

## Builds

One exe holds both renderers (Vulkan with CMake `-DR2_GLI_VK=ON`); start it in the sandbox:

| Name | Renderer | Start |
|---|---|---|
| GL | OpenGL 3.3 | `python tools/run.py EXE --seconds 5 --keep` |
| VK | Vulkan 1.3 | as GL, plus `--ini GLI_DllFile=GliVK --ini GLI_Dll=Vulkan` |

Note the commit under test in the log. (Log entries up to 27.11.2026 name builds that no longer
exist: SDL-GL, SDL-DX6, W32-DX6, W32-GL.)

**Saves and options.** `tools/run.py` copies the exe into the sandbox (`build/run`) and resets
`Data/Options`, `Data/SaveGame` and `ubi.ini` at every start, and it ends any running
`Rayman2.exe` first. To keep a save across a restart (step G3), start `build\run\Rayman2.exe`
directly from that folder instead of going through `run.py` again.

## Known, not to report again

- Gamepad triggers do nothing in the SDL build (PLAN open decision "Gamepad triggers").
- Gamepads plugged in after the start are not seen (as with DirectInput).
- The mouse moves nothing unless the game itself enables it.

## Checklist

Mark each cell `ok`, `-` (not tried) or the number of a log entry.

### S: start and exit
| # | Step | Expected | GL | VK |
|---|---|---|---|---|
| S1 | Start | Intro/logos, then the menu; no stray or extra window; menu music plays | | |
| S2 | Quit from the menu | The process ends within about a second (Task Manager), no error box | | |
| S3 | Close the window (Alt+F4) in the menu | Same as S2 | | |

### G: game, levels, saves
| # | Step | Expected | GL | VK |
|---|---|---|---|---|
| G1 | New game, play the first level for a few minutes | Controls, camera, sound and music as in retail | | |
| G2 | Reach one level transition | Loading screen (see W3), next level plays | | |
| G3 | Save the way the game offers it, quit, start again (directly, see above), load | Same place and progress | | |

### O: options menu
| # | Step | Expected | GL | VK |
|---|---|---|---|---|
| O1 | Change the display mode, if the menu offers it | New mode, picture correct, menu still usable | | |
| O2 | ~~Rebind keys~~ | Retail has no key-binding option (log 5) | n/a | n/a |
| O3 | Change the sound and music volumes | Audible change; kept after restart | | |

### F: focus and window
| # | Step | Expected | GL | VK |
|---|---|---|---|---|
| F1 | Alt+Tab away during play, wait, come back | Away: pause title, sound stops. Back: fullscreen again, sound resumes, play continues | | |
| F2 | Same in the menu | Same | | |
| F3 | Minimise (Win+Down or taskbar) and restore | Same as F1. Watch for a crash: a minimise once ended a run with 0xC000041D (BUGS.md, Open) | | |
| F4 | Close the window while away/paused | Process ends | | |

### I: input devices
| # | Step | Expected | GL | VK |
|---|---|---|---|---|
| I1 | Keyboard with an AZERTY layout (Win+Space to switch), in menu and game | Same keys as retail with that layout | | |
| I2 | Mouse, where the game uses it | Same as retail | | |
| I3 | Gamepad: every button, both sticks, D-pad, in menu and game | Note what each one does (log) | | |
| I4 | Gamepad triggers, each on its own | W32 builds: note what each trigger does (answers which trigger moves DirectInput's Z axis which way). SDL builds: nothing (known) | | |

### W: widescreen and loading screen (16:9 mode)
| # | Step | Expected | GL | VK |
|---|---|---|---|---|
| W1 | Play, open the in-game menu | 3D view wider (not stretched); menus 4:3 in the middle; HUD at the screen corners | | |
| W2 | Logos and script text on screen (not seen in tests so far) | 4:3 proportions; note where they appeared | | |
| W3 | Watch a level load | The bar visibly advances and ends full | | |

### R: anything else
Anything that looks, sounds or reacts differently from the retail game: one log entry each.

## Log

| # | Date | Commit | Build | Step | What happened | Retail does the same? | Recorded as |
|---|---|---|---|---|---|---|---|
| 1 | 24.11.2026 | 05a2305 | SDL-GL | W1 | Hall of doors at 1920x1080: the lum and cage icons and the cage counter sit at the left screen edge, the lum counter (826/999) stays in the 4:3 band, so icon and counter are far apart (Screenshot 19). Before 15d20d9 all of it stayed in the band together. Cause: DEVIATIONS 11 decides per element; the lum counter reaches past the left third of the 4:3 layout (its right edge at 36 %), the icon and the cage counter do not. | no (fork change) | fixed: PLAN, Widescreen "HUD at the screen edges" (anchor per group); DEVIATIONS 11 |
| 2 | 24.11.2026 | 05a2305 | SDL-GL | G3 | Two slots in the menu, 0 % and 88 %. Whichever is chosen, the game loads either the current progress or the 88 % slot. On disk `Slot1` holds 68 files dated 14.06.2026, `Slot2` (created 24.11.2026 22:59) is empty. Steps: new game (0 % slot), quit, start again, load the 88 % slot, then load the other slot during play. The slot code (`GAM/GAM_save_slot.c`) is unchanged from the export, but 7 of its functions do not match retail yet (PLAN). | user: retail's slots are odd too; not compared step by step | PLAN, Phase 4 "Save slots", open |
| 3 | 24.11.2026 | 05a2305 | SDL-GL | I3 | Gamepad works, but the buttons do other things than expected. Today's layout is DirectInput's XInput order (DEVIATIONS 16); the Dreamcast layout is handoff task 2b. | n/a | task 2b |
| 4 | 24.11.2026 | 05a2305 | SDL-GL | I3 | No rumble. The decompiled exe declares DirectInput's effect interface but never calls `CreateEffect`, so the PC game most likely has no rumble (from the code; not played on retail). | yes (from code) | original behaviour |
| 5 | 24.11.2026 | - | - | O2 | Retail has no key-binding option in its menu. | yes | original behaviour |
| 6 | 24.11.2026 | 05a2305 | SDL-GL | F1, G2 | Alt+Tab and a level transition work. | - | ok |
| 7 | 27.11.2026 | 8131080 | W32-DX6 | G2 | Leaving the Marshes of Awakening (`Ski_10`) by its exit portal into the Hall of Doors: the portal and the paths between the doors are not visible. In the regression run this follows from the scenario: it requests `Ski_10` directly, so the Hall of Doors has no save game to build the paths and the portal from (user, 27.11.2026). There the VC5 reference and the modern build send the same sprites to the driver (`ski_10 --dx6`, field `drv.2d`). The paths are still faulty in normal play, apart from this: not investigated yet. | yes (user, 27.11.2026) | open (paths in normal play) |
