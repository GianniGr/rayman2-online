# Rayman2.exe architecture

How the engine is put together: the original engine structure of the PC game, and what this fork puts
in place of its Windows, DirectX and sound DLL parts. Where the fork departs from the original is listed
in [DEVIATIONS.md](DEVIATIONS.md).

Source paths in sections 1-4 are relative to `Rayman2.exe/src/`. Hex numbers in code comments
are the address of the function or global in the retail exe.

## 1. Module map

The engine is split into modules named by a three-letter prefix. Each directory under `src/` is one
module, and its functions and globals carry the prefix (`fn_vEngine`, `MMG_fn_vInit`). Code that
depends on the system sits in a module's `Specif/` folder: names with `PC_` come from the original PC
version, `GAM/Specif/PC_System.c` and `LNX_System.c` hold what Windows and Linux do differently.
"Functions" is the number in the original PC game.

| Module | Owns | Main entry points | Functions |
|---|---|---|---|
| GAM | Game engine: start, window, engine modes, level loading, per-object update, the object "mini-structures" (`GAM/Actions/`: Brain, Dynam, 3dData, StdGame, CollSet, MSSound, ...), animation player (`GAM/PlayAnim/`) | `GAM_PC_fn_WinMain`, `fn_uiEngineMainLoop`, `fn_vEngine`, `fn_vInitLevelLoop` | 760 |
| AI | Script AI: tree interpreter (`Intell.c`), conditions, operators, functions, procedures, fields, camera behaviour (`CAM_*.c`), waypoints and graphs (`WParc.c`, `WPgraphe.c`) | `fn_bDoIntelligencePerso` (via `fn_vMakeCharacterThink`) | 703 |
| SND | Sound system; its sample and ADPCM drivers are the modules WAVMWBVR and APMmxBVR | `SND_fn_iInitSound`, `SND_fn_vSynchroSound` | 557 |
| GLI | Graphics interface: the renderer drivers and their choice, device and viewport layer (`GLD_*`), cameras, materials, textures, matrix stack, lights, CD file loader | `GLI_xInitGli`, `GLD_bFlipDeviceWithSynchro`, `GLI_xSendListToViewport` | 347 |
| MEC | Mechanics: base, camera, collision and platform mechanics | `MEC_p_stDynamicsBaseMechanics` | 118 |
| MMG | Memory manager (channels, blocks, pools), SNA file reader and relocation (`PC_SNA.c`, `PC_SNAReloc.c`), start of the memory manager (`PC_Init.c`) | `MMG_fn_vInit`, `Mmg_fn_vFirstInitMmgModule`, `SNA_fn_bReadAllMemoryBlocks` | 91 |
| IPT | Input: entry elements, keyword analysis, history, save | `IPT_fn_vReadInput`, `fn_vEngineReadInput` | 86 |
| GEO | Geometric objects and elements | `GEO_fn_vMorphAddInMainLoop` | 81 |
| SAI | Save-and-init: registers values and restores them at fixed moments (new game, level loaded, save loaded) | `SAI_fn_vFirstInit`, `SAI_fn_bInitAllWhen` | 69 |
| HIE | Super-object hierarchy, global matrices, matrix stack, hierarchy draw and picking | `HIE_fn_vPushMatrix`, `HIE_fn_vInvalidateAllGlobalMatrices` | 68 |
| AGO | HUD gauges and 2D overlays | `AGO_vInit`, `AGO_vDisplayGAUGES` | 52 |
| INO | Low-level input devices (keyboard, mouse and gamepads through SDL, `sdl_ino.c`) | `INO_fn_wReadAllDevices` | 45 |
| FIL | Files: data directories, concatenated files | `fn_szGetLevelsDataPath` | 42 |
| MGT | Magnets | `MGT_fn_vTreatMagnets` | 39 |
| COL | Collision between geometric objects, octrees | `COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj` | 34 |
| POS | Position matrices | `POS_fn_vSetIdentityMatrix`, `POS_fn_vGetTranslationVector` | 30 |
| INT | Segment and volume intersection tests | `INT_fn_bDetectIntersectSegmentWithBox` | 29 |
| SCT | Sectors: sector lists, sector draw, mirrors | `SCT_fn_vSendSectorWhereIAmToViewportWithMirror` | 28 |
| GMT | Game materials | `GMT_fn_hCreateGameMaterial` | 17 |
| MOR | Vertex morphing | `MOR_fn_vDoMorph` | 15 |
| MTH | Math: fast lookup tables (most math is header macros) | `MTH_fn_vInit` | 11 |
| ERM | Error manager | `Erm_fn_v_UpdateLastError` | 9 |
| PRT | Particles | `PRT_fn_bComputeParticlesGeneration` | 9 |
| RND | Random tables | `RND_fn_vFirstInitRandom` | 7 |
| TMR | Timers | `TMR_fn_wStartTimer`, `TMR_fn_wReadTimer` | 7 |
| DNM | Dynamics objects | `fn_vDynamAlloc` | 6 |
| FON | Fonts and text | | 3 |
| PO, IPO, PCS, PIC, SPO | Small modules: physical objects, their instances, physical collide sets, picking, superimposed objects | | 0-2 each |
| ALW | Storage of the "always" objects (`g_stAlways`) | | 0 |

The program entry point is in `src/GAM/Specif/` (`PC_System.c`, `LNX_System.c`).

**Dependency shape.** GAM sits on top and calls into nearly every module. Below it are three
chains:
- **Objects:** GAM → AI (thinking) and MEC/DNM (mechanics) → COL, INT, GEO for collision → POS
  and MTH.
- **Rendering:** GAM → SCT (sectors) and HIE (hierarchy) → GLI → the renderer driver (OpenGL or
  Vulkan), a table of entry points in `GLI/Specif/GLI_Drivers.c`.
- **Loading:** GAM → MMG's SNA reader → the memory manager.

MTH, POS, ERM and MMG form the bottom layer that most modules include. SND depends only on ERM
and MMG. It talks to the rest of the game through its exports and through
`SND_fn_vSynchroSound`, which GAM calls once per frame.

## 2. Boot path

**One thread.** The original ran the window in one thread and the engine in a second one. Here both
run in the main thread, as on the consoles; only the sound mixer has a thread of its own.
`GAM/Specif/PC_System.c` or `LNX_System.c` calls `GAM_PC_fn_WinMain` (`GAM/sdl_main.c`).

**`GAM_PC_fn_WinMain` in order:**
1. Find the game folder (`GAM_fn_bSetGameFolder`) and open the log file.
2. Find the user's `ubi.ini` (`GAM/GAM_userdir.c`), a copy of the game folder's on the first start.
3. Allow one instance only (`GAM_fn_bIsSecondGame`), start SDL video, probe the display.
4. `MMG_fn_vInit(1)`: the memory manager's table.
5. `GAM_PC_fn_vInitModulesWhenInitApplication` (`GAM/GameITF.c`): error channels,
   `Mmg_fn_vFirstInitMmgModule(10)`, `GMT_fn_vInitFor3DOS`, then `fn_vInitEngineWhenInitApplication`
   (`GAM/Initeng.c`), which reads `ubi.ini` (`GAM_fn_vReadUbiIniFileForGame`), binds the renderer
   driver, and initialises input (`IPT_fn_vFirstInitInput`), random tables, SAI, and the AI and game
   memory (`fn_vFirstInitAIMemory`, `fn_vFirstInitGameMemory`).
6. `GAM_fn_bCreateMainWindow`: the SDL window, then the display device and viewport on it
   (`fn_bCreateMainDisplayScreen`).
7. `fn_uiEngineMainLoop` (section 3) until the game ends, then release the display and leave.

A step that fails shows its reason in a message box, writes it to the log, and ends the program with
an exit code of its own (`GAM/GAM_errlog.h`).

**First engine init.** The engine starts in mode `EM_ModeStartingProgram`, so the first
`fn_vChooseTheGoodInit` (`GAM/Engine.c`) calls `fn_vFirstInitEngine` (`GAM/Initeng.c`). In order, that
function:
- initialises the math tables (`MTH_fn_vInit`) and the engine clock;
- starts the renderer driver (`GLI_xInitGli`) and creates the game viewports
  (`GAM_fn_vCreateGameDeviceAndViewPorts`), loading screens and fonts;
- initialises sound (`SND_fn_vSetSoftDirectory`, `SND_fn_iInitSound`, `SND_fn_bInitDataLoadSnd`);
- loads the fix data (`fn_vLoadFix`, section 4);
- creates the animation heaps (`PLA_fn_vCreateAndInitHeaps`), the shadows and the matrix stack.

The mode then becomes `EM_ModeEnterGame`. `fn_vInitGameLoop` takes the next level name if one
is set, else the first level name, and calls `fn_vInitLevelLoop`, which loads it (section 4).

**Copy protection.** None is left: no private import resolver, CD check, call stubs, or program code
run out of level data (DEVIATIONS rows 2 to 6). Only the decoding of the level files stays, because
the data needs it.

## 3. Main loop

**Outer loop.** `fn_uiEngineMainLoop` (`GAM/GameITF.c`):

```
while (!end of game) {                             GAM_PC_fn_bExitEventOrEndOfGame
    GAM_PC_fn_vChooseTheGoodInit();                init for the current engine mode
    while (!end of step)                           GAM_PC_fn_bExitEventOrEndOfOneStep
        GAM_PC_fn_vOneTrameWithPauseHandshake();   window events, pause, one frame
    GAM_PC_fn_vChooseTheGoodDesInit();             de-init for the current engine mode
}
```

`GAM_PC_fn_vOneTrameWithPauseHandshake` (`GAM/sdl_main.c`) first handles the window events. When the
window has lost the focus it calls `fn_vSetEngineInPaused`, waits for window events only until the
engine may run or has to exit, then calls `fn_vResetEngineFromPaused`. After that it runs one frame.

**One frame.** `fn_vOneTrame` (`GAM/Engine.c`) calls four function pointers in order:

| Slot | Set to | Does |
|---|---|---|
| `p_fn_vNetEngine` | empty | network hook (unused) |
| `p_fn_vEngine` | `fn_vEngine` | update and draw |
| `p_fn_vDisplayAll` | `fn_vDisplayAll` | send to the screen |
| `p_fn_vReadInput` | `fn_vEngineReadInput` | input for the next step |

`fn_vChooseTheGoodInit` installs `fn_vEngine` and `fn_vDisplayAll` when it enters a game
or a level. Until then they are empty stubs.

**Fixed step.** With High FPS on, the game logic runs in steps of 1/60 s and the picture at the
display's rate. `GAM_fn_ulComputeStepsToDo` says how many steps the elapsed time asks for;
`GAM_g_ucEnginePass` tells `fn_vEngine` whether a pass is a step, a draw or both. A draw between two
steps shows blended positions (`HIE_fn_bBeginBlend`, `PLA_fn_vBlendAnimations`), which the logic never
sees. With High FPS off every displayed frame is one step, as in the original.

**`fn_vEngine`** (`GAM/GameEng.c`):
1. **Sound:** `SND_fn_vSynchroSound`.
2. **World update**, in a step only, and skipped while the engine is paused:
   - `HIE_fn_vInvalidateAllGlobalMatrices`, main-character swap, `fn_vUpdateDynamicHierarchy`,
     `fn_vKillAllAlwaysInNonActiveSectors`;
   - magnets (`MGT_fn_vTreatMagnets`);
   - `fn_vTreatDynamicHierarchyOfPlatForms`, then `fn_vTreatDynamicHierarchy`. This walks the
     dynamic world and calls `fn_vTreatCharactersInSector` for each active actor:
     - **animation:** `PLA_fn_bDoAnimPlayerForCharacter`, unless the frame is skipped;
     - **AI:** `fn_vMakeCharacterReact` → `fn_vMakeCharacterThink` (reflex, then the
       intelligence script);
     - **mechanics:** `fn_vMakeCharacterMechanicallyReact`, which calls the dynamics function for
       the actor's mechanics type (`MEC_p_stDynamicsBaseMechanics` or
       `DNM_p_stDynamicsCameraMechanics`);
     - then particles (`fn_vMSPrtSrcSourceGenerateParticles`), lights (`fn_vUpdateLight`) and
       the sector change test.

     The actor's custom bits can switch off AI, mechanics or animation, or switch them off only
     when the actor is too far from the main character.
   - Cameras (`CAM_fn_vCameraManagement`) and cycling textures.
3. **Frame sync:** flip (`GLD_bFlipDeviceWithSynchro`), advance the engine clock
   (`fn_vActualizeEngineClock`), clear the viewport.
4. **Render:** `GLI_PC_fn_vBeginScene`, `GLD_bRequestWriteToViewport`, morphs
   (`GEO_fn_vMorphAddInMainLoop`), then from the active camera's sector
   `SCT_fn_vSendSectorWhereIAmToViewportWithMirror`. Last comes the menu background
   (`GLI_fn_vDisplayMenuBackground`) or the sky (`fn_bDisplaySky`).

**`fn_vDisplayAll`**: `GLI_xSendListToViewport`, `GLD_bWriteToViewportFinished`, the fix
viewport overlay (`fn_vDisplayFix`), `GLI_PC_fn_vEndScene`.

**`fn_vEngineReadInput`** (`GAM/Input.c`): in normal input mode, `IPT_fn_vReadInput` (reads
all devices through INO), then `fn_vAnalyse3DOSSpecialInputActions`.

**Engine modes** (`g_stEngineStructure.eEngineMode`, `GAM/STRUCTUR/Engmode.h`). The
init/de-init pair around each run of frames moves between them:

| Mode | Init (`fn_vChooseTheGoodInit`) | De-init (`fn_vChooseTheGoodDesInit`) |
|---|---|---|
| 1 StartingProgram | `fn_vFirstInitEngine`, then falls through to EnterGame | |
| 2 StoppingProgram | | `fn_vDesInitLevelLoop`, engine shutdown |
| 3 EnterGame | `fn_vInitGameLoop` (loads the first level) → Playing | |
| 5 EnterLevel | `fn_vInitLevelLoop` → Playing | |
| 6 ChangeLevel | | optional save (`fn_bPlayerSaveGameAll`, `fn_bLevelSaveGameAll`), `fn_vDesInitLevelLoop`, next level name → EnterLevel |
| 7 DeadLoop | `fn_vInitDeadLoop` → Playing | |
| 8 PlayerDead | | `fn_vDesInitDeadLoop` → DeadLoop |
| 9 Playing | (frames run) | |

A level change is therefore one ChangeLevel de-init followed by one EnterLevel init. The pause
is not a mode. It is the handshake above, together with `fn_bIsEngineInPause`, which makes
`fn_vEngine` skip the world update.

## 4. Data and memory

**Files.** Paths are built from the level folder (`fn_szGetLevelsDataPath`):

| File | Holds | Loaded by |
|---|---|---|
| `Fix.sna`, `Fix.gpt`, `Fix.ptx`, `Fix.snd` | Data shared by all levels | `fn_vLoadFix` (`GAM/Initeng.c`) |
| `<lvl>\<lvl>.sna` | The level's memory blocks | `SNA_fn_bReadAllMemoryBlocks`, or `SNA_fn_bWideLoadFile` |
| `<lvl>\<lvl>.gpt` | Global pointers: engine structure, object types, always-models, animation stacks, main character | `SNA_fn_xReadOpenGlobalPointersFile`, `SNA_fn_vReadPointerFromGlobalPointersFile` |
| `<lvl>\<lvl>.ptx` | Textures | `SNA_fn_xReadOpenGlobalTextureFile` |
| `<lvl>\<lvl>.snd` | Sound event fix-ups | `SNA_fn_xReadOpenSoundTableFile`, `SNA_fn_vReadAndUpdateSoundPointers` |
| `.rtb` `.rtp` `.rts` `.rtt` | Relocation tables for the `.sna`, `.gpt`, `.snd` and `.ptx` loads | `SNA_fn_pLoadRelocationTable` |
| `LEVELS0.DAT` | The levels' relocation tables | `SNA_fn_bGetHandleToRelocationTableInBigFile` |

**SNA stream.** `SNA_fn_ulFRead` (`MMG/Specif/PC_SNA.c`) reads every one of these files.
Encoded streams are XORed with a Park-Miller keystream (multiplier 16807, modulus 2^31-1). For a
`.sna` file the 4-byte header is the seed, `0x6AB5CC79`.

**Relocation.** A snapshot file stores memory blocks with the pointers they held when the file
was written.
- `SNA_fn_bReadAllMemoryBlocks` (`MMG/Specif/PC_SNAReloc.c`) reads each block that the static load
  lists select into the MMG block with the same module and block number. It records the shift between
  the block's old base (stored in the file) and its new one. Blocks the lists do not select are
  skipped.
- The block's relocation table then gives the pointer slots inside it. Each slot is an offset
  plus the target block's module and block number, and the target block's shift is added to the
  pointer.
- `.gpt` reads work slot by slot: `SNA_fn_vReadPointerFromGlobalPointersFile` reads one value and adds
  the shift if the current slot covers it.
- Fix tables are loose files next to `Fix.sna`. A level's tables are found in `LEVELS0.DAT`, at
  an offset computed from the level's number (`SNA_fn_hGetOffSetInBigFileWithSinusHeader`).

**Wide loaders.** The files hold 32-bit pointers and the structures of a 32-bit program, so a 64-bit
build can't use the blocks in place. Built with `RAYMAN2_WIDE_LEVELS` (always on 64-bit, an option on
32-bit), the engine reads the file's structures (`MMG/SNA_wide.c`) and builds its own from them, one
`Wide*.c` file per kind of structure in the module that owns it. The same path reads the levels of the
Dreamcast version.

**Level load order** (`fn_vInitLevelLoop`, `GAM/Initeng.c`):
1. `.sna` blocks.
2. `.gpt`, which provides:
   - the fix-object links and always-models;
   - the object-type lists;
   - the whole `g_stEngineStructure`, keeping mode, level names and timer;
   - the main character and the animation stacks.
3. Textures (`GLI_vEndofGeometricLoad`).
4. `.snd`.
5. Object init (`fn_vInitAllObjectsWhenMapJustLoaded`) and cameras (`CAM_fn_vInitCameras`).
6. Saved game, if any (`fn_bLoadLevelSaveGameAfterLoadLevel`, then `SAI_fn_bInitAllWhen`).
7. Map music, dynamics table (`InitArrayOfDynamicFunction`), input reset, `AGO_vInit`.

**Memory manager (MMG).**
- **Channels:** `Mmg_fn_vFirstInitMmgModule(10)` allocates the channel tables and
  creates the lock. Every allocation names a channel, and
  `Mmg_fn_ucGiveChannelId` hands one out per thread.
- **Blocks:** each module registers blocks (`Mmg_fn_v_InitMmg`, `g_a_p_stMmgModuleBlocksInfo`),
  and `Mmg_fn_v_SetModeAlloc` chooses which block the next allocations come from.
- **Allocator families** (`MMG/CpaMmg.c`): `fn_p_vStaAlloc`/`fn_vStaFree` (static, inside
  a block), `fn_p_vDynAlloc`/`fn_vDynFree` (dynamic) and `fn_p_vGenAlloc`/`fn_vGenFree` (general
  heap). Blocks carry an overflow guard word.
- **Fix and level memory:** SAI sets up separate fix and level static memory
  (`SAI_fn_vInitFixMemory`, `SAI_fn_vInitLevelMemory`).

## 5. Renderers, sound, and the build

**Renderers.** GLI fills vertex lists and render states and hands them to a driver. The drivers are
`GLI_DRV_*` tables (`GLI_tdstDriver`, `GLI/Specif/GLI_Drivers.h`): OpenGL 3.3, and Vulkan when it is
built in (`USE_GLI_VK`). `ubi.ini` names the one to start with; it can be changed while the game runs, in Port Options
(`GAM_PC_fn_bReplaceMainWindow` makes a window for the new driver).

**Sound.** SND asks two drivers for its samples and streams: the mixer in `WAVMWBVR.dll/` and the
music and voice decoder in `APMmxBVR.dll/`. The folders are named after the original's DLLs; here
both are linked into the program and play through SDL. A thread of the decoder's reads the next piece of
the music in advance (`sdl_sndahead.c`), so that the engine does not wait for the disk when the music goes on.

**Build.** `CMakeLists.txt` describes the targets, `Rayman2.exe/sources.cmake` lists the sources by
module, `CMakePresets.json` holds the usual configurations; [BUILDING.md](../BUILDING.md) says how to
use them. Every compiler warning is an error.

**Arithmetic.** The original was compiled for the x87 and keeps some intermediate results wider than
`float`. Where the game depends on that, the C computes in `double` and rounds where the original
stored (`MTH/MTH_def.h`, DEVIATIONS "Arithmetic"). `LDR/Specif/u_script.h` likewise gives other systems
the Microsoft C runtime's `rand`, `sprintf` and `qsort`.

**Checking that the game is unchanged.** Built with `RAYMAN2_REGRESS`, the program plays a scenario by
itself and writes a hash of the game state for every frame; `tools/regress.py` runs the scenarios and
all levels and compares two such records.
