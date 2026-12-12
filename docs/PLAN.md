# rayman2-pc-sdl: plan

This fork turns the byte-matching decompilation (upstream:
[rayman2-pc-decomp](https://github.com/Torisutan/rayman2-pc-decomp)) into a portable,
maintainable game engine. The long-term goal is multiplatform: PC (Windows, Linux, macOS) and
homebrew targets such as PSP and Wii U. You need your own copy of the game data. None is included.

## Rules

1. **Keep the original engine structure.** Keep the module split (`GAM`, `GLI`, `SND`, `MMG`, ...),
   the function and global names, the file layout and the data structures. Deviate only when
   there is no other way. Each deviation gets a comment saying why, and an entry in
   [DEVIATIONS.md](DEVIATIONS.md).
2. **Stay mergeable with upstream.** Fetch upstream with `git fetch upstream && git merge
   upstream/main`. Keep changes inside upstream files small and local. New code goes in new files.
3. **One concern per commit.** Bug fixes, protection removal and portability changes are separate
   commits, so each one can be reviewed and reverted on its own.
4. **Measure before and after.** Every phase ends with the regression run (below) unchanged, except
   where the phase intends a change.
5. **Write in the original engine's style.** Names (module prefix, type-prefixed identifiers such
   as `ul`, `p_st`, `fn_v`), `/* */` comments, and its way of fencing platform code: platform- or
   compiler-specific code sits under a preprocessor condition, next to a branch for the other
   targets, and every `#endif` names its condition (`#endif /* NAME */`). New targets (x64, PSP,
   Wii U, ...) get another branch beside the existing code. Do not rewrite the existing branch.
   This applies to every edit, not only to protection removal.
   Platform calls in shared code go through names the module owns, defined per platform in the
   module's header, as the original engine does (`OPENFILESND_READ` in `WAVMWBVR.dll/include/SND/sndfile.h`,
   `TypeCriticalSection` in `MMG/MMG_alloc.h`). Never `#define` a system API name (`CreateFileA`,
   `WaitForSingleObject`, ...) to something else, and no Win32 types in a non-Win32 branch
   (Phase 5, "Platform glue"), except names the original engine keeps on every target and
   declares per platform itself (`HWND`, `GetTickCount`; the console types header
   `LDR/Specif/u_types.h` declares `BYTE` .. `DWORD`, `HANDLE`, `RECT`, ... for those targets, as
   the original's console `u_types.h` does, and `LDR/Specif/u_script.h` the CRT names such as
   `_strupr`). Those headers are the only place for such names; code of a non-Win32 branch uses
   the module's own types where it has them (`SNA_PC_tdhFile`).

## Phases

### Phase 1: modern toolchain, no behaviour change
- A CMake build with current MSVC (and clang-cl), **32-bit x86**. The level files store 32-bit
  pointers that the loader rebases (`SNA_fn_bReadAllMemoryBlocks`), and every intended target (PSP,
  Wii U) is 32-bit too, so 32-bit stays the model throughout. (2026-11-24: 64-bit targets are in
  scope as well, `WIN64` and later `OSX`; Phase 5, platform macros.)
- First build the sources as they are. Current 32-bit MSVC still accepts inline asm, naked
  functions and `_emit`, so only real incompatibilities change at this step (headers, shims,
  declarations).
- No other target compiler accepts the MSVC inline-asm dialect, so the asm leaves the other
  targets' builds in two ways:
  - `__declspec(naked)` gates and `_emit` NOP runs are protection code: they are excluded with
    the protection in Phase 2;
  - inline-asm math helpers and `#pragma optimize` frame tricks stay as they are for x86 MSVC,
    under a platform condition (rule 5). A portable C branch goes beside them for the other
    targets: Phase 4.
- The game still uses the retail renderer and sound DLLs at this stage.
- **Status.** `CMakeLists.txt` builds with MSVC 19.51 (no source edits; 136 warnings at the default
  level, cleaned in Phase 4). Without the crack it behaves like the VC5 build: alive, no window.
  clang-cl is selectable (see the head of `CMakeLists.txt`); all 225 TUs compile
  (2026-11-23, clang 23.1; 198 before the decompilation fixes, the last one the `INO/INO.h`
  include order in `GAM/GAM_init.c`). `GAM_PC_fn_vLoadGliDll` is C
  under `RAYMAN2_NO_PROTECTION` (its asm only served the protection gate; the naked version
  crashes clang). clang-cl links (`/SAFESEH:NO`, the VC6
  `DINPUT.LIB` has no SEH tables) and runs the regression: 1860 frames, every field identical to
  the MSVC baseline except `actor.matrix` from frame 961 (per-target arithmetic, see Phase 2).
  Its own baseline: `build/regress/clang_baseline.txt`.
  The uninitialised-read pass on the 198 TUs that compile is in BUGS.md (Checked).
- **Crack behaviour (decided).** The post-link crack (`tools/crack.py`) only partly translates
  to modern codegen (21 of 29 patches; the result crashes). Instead Phase 2 comes first: the
  protection is removed, not emulated, and excluded from the build with `#ifndef
  RAYMAN2_NO_PROTECTION`, compiled into BOTH builds. Excluding instead of deleting keeps upstream
  merges clean; the code is deleted later. Measured chain: VC5 cracked = VC5 + define on every
  game field (protection state such as the LCG leaves the hash), then VC5 + define = modern +
  define.
- **Regression harness.** `Rayman2.exe/src/app/regress.c` (`RAYMAN2_REGRESS`), `tools/regress.py`,
  `tools/build_ref.py`. Two runs of the VC5 cracked build on Morb_00 (1860 frames) are identical.
- **Regression run:** load a fixed level, play a recorded input sequence for N frames, and hash
  the engine state each frame (engine structure, main character position, random state). The
  upstream exe produces the reference hashes. This harness is the first deliverable, because every
  later phase relies on it.

### Phase 2: remove the copy protection
Remove it at the source, not by patching (upstream `docs/architecture.md`, section 2, lists every
check). Excluded with `#ifndef RAYMAN2_NO_PROTECTION` (CMake option `R2_NO_PROTECTION`, on;
VC5 reference: `tools/build_ref.py --define RAYMAN2_NO_PROTECTION --define RAYMAN2_LOCAL_UBIINI`).
Each removed mechanism has a row in [DEVIATIONS.md](DEVIATIONS.md) (2-6).
- **Done:** the CD check; the private import resolver, LCG code pool and call stubs (the file
  layer calls Win32 directly); the level-load tamper block that runs code from level data; the
  random relocation-table copy selection, decoy reads, key/state recording and checksum
  bit-flip; the AI integrity probes.
- **Decided: protection actors are inert.** Actors flagged `GAM_C_CustBitProtection` do not think,
  and the AI functions of the PC protection block flag their caller. Their checks compare against
  the original code image, which a rebuilt engine cannot reproduce, and no fixed "OK" values are
  substituted.
- **Decided: relocation tables** are decoded from `LEVELS0.DAT`, always from the first copy (load
  key byte 2 = 0). No extracted files.
- **Measured (Morb_00, 1860 frames).** VC5 + define against VC5 cracked: every hashed field is
  identical except `rnd.index` from frame 708, because the protection actors no longer draw from
  the shared random generator. Reading copy 0 instead of random copies changes nothing.
  Modern MSVC + define against VC5 + define: only `actor.matrix` differs, from frame 64: float
  intermediate precision, not a bug. See "modern build regression reference" below.
- **Decided: regression reference.** With the protection actors inert, `rnd.index` no longer
  follows the original from the first draw they would have made. From now on the reference is
  VC5 + define (`tools/build_ref.py --define RAYMAN2_NO_PROTECTION --define
  RAYMAN2_LOCAL_UBIINI`), not VC5 cracked.
- **Decided: modern build regression reference.** Measured cause of the `actor.matrix` difference
  (Morb_00 frame 64): `POS_fn_vNormalizeMatrix` (from `MEC_fn_vCorrectMatrix`) gets bit-identical
  input in both exes. VC5 keeps the sum of squares, the square root and `inv_norm` on the x87 stack
  (control word 0x027F, 53-bit precision) and rounds to float only at the stores; modern MSVC
  (`/fp:precise`, SSE2 and x87 alike) rounds each intermediate to float. Not CRT math, not an asm
  helper, not an engine bug. The 1-ulp start feeds back through the dynamics: by frame ~980 a
  rotation element is off by 1.54 and the translation by 0.39; no other hashed field differs in 1860
  frames. x87 with `/fp:fast` diverges too (from frame 63).
  **Tried (removed again):** a `double` branch (`OPTIMIZED_FOR_PC_FLOATS_LIKE_X87`) in
  `MTH3D_M_vNormalizeVector` moved the first difference to frame 210. The next site,
  `POS_fn_vQuatToMat` (from `POS_fn_vRotatePositionAroundAxisNoTranslation`, AI 3D procedure;
  sin/cos identical), is register-allocation bound: VC5 keeps some products on the x87 stack and
  spills others to float locals. Over 180 calls, all-`double` matches VC5 131 times, a model of
  VC5's exact spills 180 times. A precision rule cannot reproduce VC5; only copying its register
  allocation, site by site, can.
  **Original engine structure:** MTH chooses the real type and the math path per target (PC: float
  with `OPTIMIZED_FOR_PC_FLOATS_WITH_ASM`; `U64`: float on a single-precision FPU with its own asm;
  `NITRO`: 19.12 fixed point). Engine code such as `POS_fn_vQuatToMat` is one source for all
  targets, so each target computes its own numbers; no target reproduces the PC's. Cross-target bit
  equality was never a property of the engine. **Decided:** follow the original: per-target
  arithmetic, each target checked bit-exact against its own baseline (same compiler and flags, last
  green commit, recorded by `tools/regress.py`), starting with the modern x86 build
  (`build/regress/modern_baseline.txt`, from the commit that drops the branch). Check:
  `regress.py diff BASELINE NEW` gates; `regress.py diff VC5 NEW --report actor.matrix` gates the
  other fields and reports the matrix. VC5 + define
  stays the reference for every other hashed field and for `actor.matrix` up to its first
  difference, reported, not gating. The `double` branch was dropped (it bought 146 frames, not
  equality). Target selection belongs in one MTH target block (Phase 5): x64 and other targets take
  `OPTIMIZED_FOR_PC_FLOATS` without `_WITH_ASM` (the original C branch), as U64 did.
  **Amended (user, 04.12.2026): closeness to retail, measured.** The gates stay per target; the
  new goal is to bring the modern arithmetic as close to the retail values as measurement allows.
  Tool: `tools/mth_retail_check.py` (real `Position.c` per compiler/flags, against the MSVC 5.0
  build; the one MISMATCH function covered, `POS_fn_vInvertMatrix`, differs from retail only in
  integer registers of a pointer copy, every x87 instruction equal, so the MSVC 5.0 build is the
  retail arithmetic for all of them). First result, 20000 seeded records per function, exact
  records:

  | function | msvc SSE2 (gate) | msvc /arch:IA32 | msvc C branch | msvc C branch x87 | gcc i686 SSE | gcc x87 (`-mpc64` same) |
  |---|---|---|---|---|---|---|
  | `POS_fn_vNormalizeMatrix` | 16.5% | 20.5% | 2.2% | 20.5% | 2.2% | 14.8% |
  | `POS_fn_vQuatToMat` | 5.7% | 26.8% | 5.7% | 26.8% | 5.7% | 6.2% |
  | `POS_fn_vRotatePositionAroundAxisNoTranslation` | 60.6% | 71.1% | 2.7% | 71.1% | 2.7% | 58.9% |
  | `POS_fn_vInvertMatrix` | 100% | 100% | 56.6% | 75.8% | 56.6% | 77.7% |
  | `POS_fn_vMulMatrixMatrix` | 100% | 100% | 65.8% | 79.6% | 65.8% | 100% |
  | `POS_fn_vMulMatrixVertex` | 100% | 100% | 67.4% | 100% | 67.4% | 72.1% |
  | `POS_fn_xGetMaxScale` | 84.3% | 87.7% | 84.3% | 87.7% | 84.3% | 90.4% |

  Read: (1) where MTH has an asm form (matrix products, inverse) the modern 32-bit builds that
  keep the asm branch are already exact; the C branch is not, and on x87 only partly. (2)
  `/fp:strict`, a 53-bit control word under `/arch:IA32` (the C runtime's default already is
  0x027F) and clang-cl change nothing against their base; gcc `-ffloat-store` equals SSE; gcc
  `-mpc64` equals plain gcc x87. (3) No flag makes normalise or quaternion-to-matrix exact (best
  20.5% / 26.8%): flags alone cannot reproduce MSVC 5.0's choice of which intermediates stay on
  the x87 stack, as measured at the game level before.
  **Game level, flag candidate `/arch:IA32` (measured 04.12.2026, dropped):** build-cmake options
  plus `/arch:IA32`, suite against `base_vc5` (`--report actor.matrix --report world.matrix
  --report drv.2d`; `drv.2d` because the current options count other 2D calls than the VC5
  baseline). First `actor.matrix` difference unchanged in every scenario (boat01 68, Morb_00 64,
  Ski_10 60, Water_10 60, same as SSE2), and Morb_00 gains a `world.nb` difference at frame 1222
  that the SSE2 build does not have; runs twice identically. Not better: no flag change. Next:
  per-form precision in a new MTH branch.
  **Per-form precision, normalise (done 04.12.2026):** `OPTIMIZED_FOR_PC_FLOATS_LIKE_X87`
  (`MTH/MTH_def.h`, every compiler but MSVC 5.0/6.0; Platform macros table) gives
  `MTH3D_M_vNormalizeVector` a `double` form in the retail order (MSVC 5.0 keeps sum of squares,
  `fsqrt`, `1/x` and each product on the stack, no spill; one rounding per stored component).
  The retail compilers never see it (bytes unchanged). Unit level: normalise and the
  correct-matrix pair 100% exact in every build with the asm branch (MSVC SSE2, clang-cl, x87) and
  in the MSVC C branch on x87; the C branch on SSE stays at 12.8% (its cross product rounds each
  product: the C forms of the asm functions need their own `double` forms, next step). Game level,
  first `actor.matrix` difference against `base_vc5`: boat01 68 -> 69, Morb_00 64 -> 210, Ski_10
  60 -> 107, Water_10 60 -> 205 (menu has none; its `rnd.index` difference at frame 66 is the
  same in every modern build); the drift then reaches `world.nb`/`rnd.index` later (Morb_00 1204,
  boat01 465, Water_10 1096, Ski_10 501 as before). Runs twice identically. New baseline for the
  MSVC configuration: `build/regress/base_modern` (the old one kept as `base_modern_prex87`); the
  clang, noasm and Linux gates take the same branch and record theirs at their next run. The next
  site in Morb_00 is `POS_fn_vQuatToMat` (frame 210, as measured before).
  **Per-form precision, next sites (done 04.12.2026):** found by probing the first differing
  value per frame back to its site (local probes, not committed): `POS_fn_vQuatToMat`, the dot
  product, the divide by a scalar (the camera's averaged target, 1 ulp from the level's second
  frame) and the joystick reader's blends and turn angle get the retail precision (DEVIATIONS 36,
  37). Unit level 100% for quaternion to matrix in every build. Game level, first `actor.matrix`
  difference against `base_vc5`: boat01 69 -> 83, Morb_00 210 -> 246, Ski_10 107 -> 245,
  Water_10 205 -> 249; first difference of any field: boat01 465 -> 830, the others unchanged
  (Morb_00 1206, Ski_10 501, Water_10 1096, menu 66). Runs twice identically. `world.matrix`
  still differs at frame 0: two menu actors differ already at load, not followed yet. New
  baseline `build/regress/base_modern`, suite and all 70 levels (70 ok; previous kept as
  `base_modern_x87a`). Next in Morb_00:
  the main actor's previous speed (frame 246, 2 ulp) and a designer variable (frame 247).
  **Per-form precision, mechanics (done 04.12.2026):** the previous speed came from the base
  mechanic's inertia blend and gravity sum (and the rounding quotient beside them), which the
  retail code keeps on the x87 stack (DEVIATIONS 38); the previous speed is now equal. Measured
  against a VC5 build with the `build-mth` options (`build/regress/vc5_same`; `base_vc5` has
  another define set and other timing), first `actor.matrix` difference: boat01 84, Morb_00 305,
  Ski_10 259 -> 281, Water_10 250, menu none. Every scenario's first difference of any field is
  now a designer variable (`world.dsg`: boat01 69, Ski_10 and Water_10 62, menu 232, Morb_00
  248): AI arithmetic is the next site. Runs twice identically. The gate `base_modern` is
  recorded again as a full run (suite equal to the two check runs; 15 of 75 levels and
  scenarios unchanged, 60 move as intended).
  **Per-form precision, random and collision (done 05.12.2026):** the first designer-variable
  difference (Ski_10, Water_10 at the level's first frame) was the random real of an AI function
  (DEVIATIONS 39); the next one in Ski_10 led through an actor's fall translation to the
  sphere-edge collision push (DEVIATIONS 40). Against `vc5_same`, first `actor.matrix`
  difference: boat01 84, Morb_00 305, Ski_10 281 -> 290, Water_10 250, menu none; first
  difference of any field: boat01 69, menu 232, Morb_00 248 (`world.dsg`), Ski_10 261
  (`world.dsg`, transient), Water_10 250 (`actor.matrix`). Next site in Ski_10: a time of contact
  of a moving-sphere collision test (trame 192). The gate suite changes only in Ski_10 and
  Water_10 (designer variables from the level's first frame); runs twice identically.
- `ubi.ini` is read from the working directory (`RAYMAN2_LOCAL_UBIINI`, DEVIATIONS 1), as the
  current installs ship it. The per-user location is planned in "User folder" (below).
- **Unreferenced leftovers excluded (2026-11-23):** the resolver, code pool, kernel32 search and
  process enumeration in `MMG/MMG_init.c` (all but `MMG_fn_vInit`), `MMG_PC_fn_vNopGate`, the
  import tables in `MMG/pc_protect.c`, and the `SNA_g_lProtectionGate` gates of live functions
  (`MMG_fn_vInit`, `FUN_00405850`, `SNA_fn_ulFRead`, `SNA_fn_bGetHandleToRelocationTable`,
  `SNA_fn_pLoadRelocationTable`). The gate variable is never written, so every gate was dead. Link
  maps (modern, VC5 with the define) contain none of these symbols; regressions identical. 
- **Decided (user, 26.11.2026): the excluded code stays, excluded.** Closing this phase meant deleting
  it: 2,106 lines in 12 files behind 61 fences, every fence a fork edit inside an upstream file.
  Deleting them would conflict with every upstream change to those files (rule 3); the define keeps
  them out of every fork build, and the VC5 build without the define stays the protected original.
  Phase 2 is closed with this. The unused variables they leave (Phase 4 warnings) stay too.

### Phase 3: fix the original engine's bugs
- Keep a catalogue in `docs/BUGS.md`: symptom, cause, function, fix. Known candidates from the
  decompilation include uninitialised reads (for example `bEnabledWrite` in `fn_vEngine`,
  which is read before `GLD_bRequestWriteToViewport` sets it) and the ini parser's skipped-rate
  path.
- One fix per commit, each marked `/* FIX(BUGS.md#n) */` at the site.
- **Decided (2026-11-23):**
  - **Fenced:** fixes under `#ifdef RAYMAN2_FIX_BUGS` (CMake option `R2_FIX_BUGS`, on; VC5
    reference: `tools/build_ref.py --define RAYMAN2_FIX_BUGS`), the original code untouched in the
    `#else` branch.
  - **Scope:** crashes and undefined behaviour only (NULL reads, uninitialised reads, dangling
    pointers, overruns). Gameplay-visible quirks (glitches, exploits) are not touched in this
    phase; if ever, under a separate opt-in define, since players and speedrunners may rely on them.
  - **Widened (user, 2026-12-10):** also display bugs of one retail renderer driver that
    another retail driver of the game does not have (BUGS.md #17: the Direct3D 6 driver drops
    the vertex alpha of additive textures, the Glide driver keeps it). Under `RAYMAN2_FIX_BUGS`,
    which now also reaches the driver targets (GliDX6vf, GliGL3vf, GliVKvf).
  - **Status (2026-11-23):** `docs/BUGS.md` lists 6 confirmed bugs, all fixed (#1-#6), regression
    unchanged by each (Morb_00, 1860 frames), so `modern_baseline.txt` stays. The ini parser's
    `ParticuleRate` path was checked and is well defined. Open leads in BUGS.md.
  - **Regression:** a fix may change the hashes (the original read undefined values). Every change
    is explained in the commit and in BUGS.md, and the modern baseline is re-recorded from that
    commit (the previous one is kept).

### Display: widescreen with 4:3 UI (`RAYMAN2_WIDESCREEN`)
CMake option `R2_WIDESCREEN` (on); VC5 reference: `tools/build_ref.py --define RAYMAN2_WIDESCREEN`.
- **Goal.** At a mode wider than 4:3 the 3D view widens (Hor+) and every UI element keeps its 4:3
  proportions inside a centred 4:3 band. At 4:3, and taller (5:4), nothing changes (k = 1).
- **Ratio.** Computed from the resolution, never configured: k = (height / width) / 0.75 in
  physical units (device pixel dimensions), clamped to 1; band offset (1 - k) / 2. Recomputed
  whenever the engine adjusts a camera to a viewport (device creation, mode switch, viewport ratio
  change), in `GLI/GLI_ratio.c`.
- **Inventory at 16:9 (2026-11-23), draw path per element:**

  | Element | Path |
  |---|---|
  | 3D view (game, cinematics) | `GLI_xAdjustCameraToViewport2`, perspective camera |
  | Loading vignette and progress bar | 16-bit bitmap to the back buffer (`GLI_PC_fn_vWrite16bBitmapToBackBuffer`), rect = overlay viewport clip |
  | Text (menus, pause, dialogues), health bar, 2D icons | `GLI_vDraw2DSpriteWithPercent` (JFFTXT, gauges, `AGO_vDisplayIcones`) |
  | Logos | `GLI_vDraw2DSpritePixels` |
  | Murfy cursor, HUD head/lum/cage icons, pause masks | superimposed objects, AI procedures 409/410: `GLI_vGet3DVertexFromScreenPos` + scale fix viewport width / 640 |
  | Script text (`fn_p_stCode4TextAffiche`) | same, scale width / 640 and height / 480 |
  | Cinematic letterbox | viewport clip + black polygons; the viewport stays full size, nothing to do |

- **Camera.** The camera AI (`CAM_fn_vCameraManagement`) rewrites `xAlphaX` from the camera's
  focal with the stored ratio, so widened angles passed by the `GLI_xSetCameraAspectAndRatio`
  callers would not survive. The camera keeps its 4:3 angles; the perspective projection divides
  tan(xAlphaX / 2) by k.
- **2D.** Percent and pixel sprites map into the band (full-width ones keep the full width);
  the loading vignette is squeezed into the band of its own bitmap; superimposed objects map
  their screen position into the band and scale to its width (DEVIATIONS 7-9).
- **HUD at the screen edges (2026-11-23, groups 2026-11-24).** The in-game HUD is drawn by the
  AGO gauge, icon and text tables (`AGO_vDisplayGAUGES`; measured: no superimposed objects), which
  the menus use too. The original separates them by `GAM_g_bEngineFrozen` (pause icons 15-24 and
  text slots below 15 draw while frozen). While not frozen, the boxes of all gauges, icons and
  strings drawn in the frame are grouped where they touch (gap up to 1 % of the 4:3 layout), and
  each group gets one anchor: left screen edge when it starts in the left third and ends in the
  left half or has its middle in the left third (a late save's long health bar ends past the
  middle), right edge mirrored, else the centred band (`fn_vComputeSafeAreaAnchors`,
  `GLI_fn_vComputeSafeAreaAnchors`, DEVIATIONS 11). A group keeps its 4:3 inner layout.
  Why groups: the tables do not pair an icon with its counter (measured: the hall of doors puts
  the lum counter in text slot 1 beside icon 1, Morb_00 in text slot 15 beside icon 2), so the
  pairing is only spatial. Measured boxes (percent of the 4:3 layout):

  | Screen | Group | Extent | Anchor |
  |---|---|---|---|
  | Morb_00 | head icon 0 + health gauge 0 | 2-25.8 | left |
  | Morb_00 | lum/cage icons 2, 3 + texts 15, 16 | 68-96.5 | right |
  | Hall of doors (`Mapmonde`) | lum/cage icons 1, 0 + texts 1 ("0/1000", 13-34.2), 0 | 7-34.2 | left |
  | Hall of doors | level panel: icons 2, 3, texts 16, 17 and the level name 15 (6-72.1) | 6-72.6 | centre |
  | Language menu (not frozen) | one group per line | 1.5-67.8 | centre |

  The earlier per-element rule (whole element in an outer third) split the hall's lum counter
  from its icon (PLAYTEST log 1); groups fixed it (screenshots at 1920x1080; at 4:3 and taller
  every anchor maps to the same place, k = 1).
- **Verified (screenshots, 2026-11-23):** at 1920x1080 and 1680x1050 the menu text, Murfy
  cursor, HUD (head, health bar, lum/cage counters and icons), pause menu (text, counters,
  masks; swirl background full width) and the loading vignette and bar keep 4:3 proportions
  in the band; the 3D view is Hor+. 1280x960 is unchanged.
- **Open (2026-11-29):** user report: in `Glob_30` the health bar once stayed in the band. Not
  reproduced: a fresh `Glob_30` run anchors it left (same boxes and group as Morb_00, not frozen).
  Postponed until a reproduction (save or steps) exists.
- **Not verified yet:** the logo path (`AGO_vDisplayLogo`) and script text
  (`fn_p_stCode4TextAffiche`) were not on screen in the test runs; windowed/fullscreen toggle
  and window resize are not tested; 21:9 needs windowed mode (no such monitor mode here).

### User folder: `ubi.ini`, options and saves per user (decided 24./29.11.2026; done 29.11.2026)
User decisions: the game folder decides by a marker file (24.11.2026); Linux follows the XDG base
directories, the game folder's files are copied once, Windows moves too (29.11.2026).
- **`portable.txt` in the game folder:** everything stays local: `ubi.ini` in the game folder
  (DEVIATIONS 1), options in `Data/Options`, saves in `Data/SaveGame`.
- **No `portable.txt`:** Windows: `ubi.ini`, `Options/` and `SaveGame/` in
  `Documents\UbiSoft\Rayman 2` (the Documents known folder through SDL, not a fixed path). Linux:
  `ubi.ini` and `Options/` in `$XDG_CONFIG_HOME/UbiSoft/Rayman 2` (default `~/.config`),
  `SaveGame/` in `$XDG_DATA_HOME/UbiSoft/Rayman 2` (default `~/.local/share`); a variable that is
  unset, empty or not absolute takes the default. Folders are created when missing. If the system
  gives no folder, or a folder name would not leave room in the engine's 260-character paths, the
  game folder's are used and the log says so.
- **First start:** a file or folder the user's folder lacks is copied once from the game folder
  (`ubi.ini`: it holds the renderer the installer chose; `Data/Options`, `Data/SaveGame`): never
  overwritten, the game folder never written. Files keep their write time and folders theirs (the
  save code orders slots by `General.sav`'s time, a slot without one by its folder's). On Linux an
  `ubi.ini` naming another renderer than the GL3 module gets the module's keys (`GAM/sdl_main.c`).
- **What moves, from the code:** the ini path (`FUN_00405a30`, `GLI_pc_fn_vRead/WriteIniString`,
  and the creation in `GAM_PC_fn_WinMain`); Game.dsb's save folder (tag `0x2e`, `FIL_PC_fn_vSetDirectoryOfSaveGame`) and
  options folder (tag `0x31`, `FIL_PC_fn_vSetDirectoryOfOptions`), built from the user folder instead of the data folder.
  The other directories of that table stay in the game folder; `DLL/Snd_Cpa.ini` too.
- **Absolute save folder:** the save code creates folders with `FIL_fn_bValidatePath(".", file)`,
  which takes names relative to the game folder (an absolute one got `.\` in front, and the walk
  stopped at the empty root component: the new-game slot folder was never made). Under the switch
  it takes absolute names.
- **Switch:** `RAYMAN2_USER_FOLDER`, CMake `R2_USER_FOLDER`, SDL builds only (`GAM/GAM_userdir.c`,
  `SDL_GetUserFolder`, `SDL_CreateDirectory`, `SDL_EnumerateDirectory`; files through the save
  code's `FIL_PC_M_bCopyFile`). The engine's sites are byte-neutral fenced branches in upstream files
  (decomp order, merged 29.11.2026). **On by default** since 29.11.2026 (DEVIATIONS 21, CHANGELOG).
- **Tests stay out of the user's folders:** `tools/run.py` (and `tools/regress.py`) put
  `portable.txt` in their sandbox.
- **Measured 29.11.2026** with the sites applied locally: user-folder mode, menu scenario (new game,
  save into a new slot, level change): Linux with the XDG folders on tmpfs = `base_linux`, Windows
  (Documents) = `base_modern`, 2400 frames each; ini, options and saves in the user's folders, the
  sandbox not written. Portable mode: suites unchanged (Phase 5, "Levels play on Linux").

### Display: high resolutions (`RAYMAN2_HIGH_RESOLUTION`; started 29.11.2026)
CMake option `R2_HIGH_RESOLUTION` (on); VC5 reference: `tools/build_ref.py --define RAYMAN2_HIGH_RESOLUTION`.
- **Goal.** The game starts in the ini's mode up to 3840 x 2160 (4K), with the ini's `x 32` or
  `x 16`.
- **Step 1 (done 29.11.2026).** The renderers list 16-bit modes only; `GLI_fn_lChooseDisplayMode`
  needed an exact match, so `x 32` fell back to 640 x 480 x 16. Now the same size at 16 bits is
  taken first (DEVIATIONS 25). 32-bit modes stay unlisted: the engine's 32-bit path is not the
  one retail runs, and its loading-screen copy reads `w * h * 2` bytes of the 640 x 480 24-bit
  bitmap.
- **Step 2 (done 29.11.2026, under `RAYMAN2_FIX_BUGS`):** the loading overlay buffer from the C
  heap (BUGS 11) and `GLD_fn_vBlitStretched16b`'s tables sized from the destination (BUGS 12).
  Suites unchanged; not yet run above 2048 pixels (the Windows test display is 1920 x 1080).
- **Next:** 3840 x 2160 x 16 on the Arch box until Learn_40 and Morb_00 play; check the 4:3
  band/HUD.

### Loading screen: bounded refresh rate (`RAYMAN2_FAST_LOADING`)
CMake option `R2_FAST_LOADING` (on); VC5 reference: `tools/build_ref.py --define RAYMAN2_FAST_LOADING`.
- **Cause.** `GLI_AddToProgressBar` redraws the loading screen whenever the bar moves by more than
  1/50 of its width: `GLI_RefreshUiSurfaceIfVisible` copies the vignette to the back buffer and
  waits for a synchronised flip (`GLD_bFlipDeviceWithSynchro`), up to ~50 times per load.
- **Change.** The bar is still drawn into its buffer at every step; the refresh runs at most once
  per 100 ms (`GLI_C_ulProgressRefreshPeriod`, `GLI/GLI_fastload.c`). The end of the load
  shows the full image again (`GLI_PC_fn_vShowProgressUiIfOverlay`), so the screen always ends on the full bar.
  DEVIATIONS 10.
- **Measured (2026-11-23, `tools/run.py --level`, mode-6 request to level playing, 3 runs, 0.1 s
  resolution):**

  | Build | Morb_00 | Rhop_10 |
  |---|---|---|
  | before | 0.8-0.9 s | 0.9-1.4 s |
  | per-step refresh skipped (test patch) | 0.3-0.4 s | 0.4 s |
  | loading screen disabled (the five functions `ret`, lower bound) | 0.3 s | 0.3-0.4 s |
  | `RAYMAN2_FAST_LOADING` | 0.4 s | 0.4 s |

  The per-step refreshes are the whole cost; showing the vignette is not. Regression identical
  (Morb_00, 1860 frames). Not checked by eye yet: the bar visibly advancing during a load.

### Display: frame rate decoupled from game logic (`RAYMAN2_HIGH_FRAMERATE`; planned 29.11.2026)
ROADMAP v0.6. Decided (user, 29.11.2026): logic at a fixed 60 Hz step, one define for the whole
feature, work starts now, one step per session.

**Measured in the code (29.11.2026).**
- **The step follows the display.** `GLI_xInitGli` sets `GLI_PC_g_lTickBudget` = timer ticks per
  second / `xRefreshRate` (accepted 40-210 Hz, else 60); `fn_vInitFrameLenght` derives
  `GAM_g_xFrameLength` = 1 / refresh from it. DX6 measures the refresh, GL3 takes SDL's display
  mode (`ogl_drv.c`). On a 144 Hz display the logic step is 1/144 s. The original engine structure
  fixes it on the consoles (`fn_vInitFrameLenght`: 1/60, PAL 1/50); PC is the only target where it
  varies.
- **One frame = one step + one draw** (`fn_vEngine`): world update, flip with synchro
  (`GLD_bFlipDeviceWithSynchro`, extra waits `GLD_PC_lComputeWaitFrameForSmoothSynchro` /
  `GLD_vSimulateFlipSynchroWithoutVSync`), `fn_vActualizeEngineClock`, render.
- **Clock.** `ulDeltaTimerCount` = measured ms, summed into `ulCurrentTimerCount`;
  `ulUsefulDeltaTime` = `fn_ulDetermineUsefulDT`: the delta rounded to 1-8 frame lengths, never
  below one.
- **Readers.**

  | Clock | Read by |
  |---|---|
  | useful DT (frame-length multiples) | mechanics (`ia_dnm.c`; `MEC_fn_lComputeCall` counts frame lengths), magnets, morphs, effects, cycling textures, `MS_Micro`, AI functions, cine camera |
  | ms clock `ulCurrentTimerCount` | animation frame choice (`PlayAnim.c`: stored rate x elapsed ms, no blending), AI timers, camera actions, particles, AGO |
  | frame counters `ulTrameNumber`, `a_ulCounter` | animation frame skip (`GameEng.c`), frames since mechanics event (`Cond.c`), AI `ulLastTrame` |

- **Consequences.** Above 60 Hz the game already behaves differently (shorter mechanics step,
  frame-counted logic runs faster). Drawing faster than the step without splitting the loop would
  clamp the useful DT up to one frame length per drawn frame: the game would run ~2.4x fast at
  144 Hz.
- **Regression.** Virtual clock at 60 fps (`app/regress.c`), flip wait skipped. `tmr.framelen`
  is hashed from the driver's refresh: the gates are valid only on a 60 Hz display (step 0
  checks).

**Steps** (each measured; suites unchanged unless said):
0. **Measure, no code.** Confirm the gate baselines' frame length is 1/60. One suite with the
   virtual clock and the frame length at 144 Hz (temporary, not committed): how far the logic
   diverges from the 60 Hz run. Result here.
   **Result (30.11.2026; temporary patch, not committed: virtual clock and refresh at N Hz, input
   scripts, frame counts and the menu's settle time scaled by N/60 so the same real times are
   compared; SDL gate config without Dreamcast levels).**
   - The gates ran with `xFrameLength` 0x3C888865 (0.0166666 s: 1/60 through the integer tick
     budget at the regress counter's 10 MHz, not the float 1/60 0x3C888889), in all four
     baselines. The regression run does not pin the refresh: the gates hold only on a 60 Hz
     display (this machine: 60 Hz). Step 1 pins it.
   - Control: the patched build at 60 Hz equals the two newest suite runs (`base_modern` itself
     predates fields and menu changes added since; it differs from frame 0 at HEAD).
   - 144 Hz against 60 Hz, compared at equal real time: every scenario diverges after 0.08 s
     (first common sample): main actor and world matrices, designer variables. Standard game
     values follow at ~3 s, actor counts and hit points at 7-11 s. The random index differs from
     the first frame (draws are per step). Menu flow keeps real time: menu 13.8 s, the Jail_10
     intro 5.55 s at both rates (time-driven). Main actor position (raw print), Morb_00: equal while
     standing, up to 10 units apart at 15-20 s. **Ski_10: at 60 Hz Rayman reaches the exit portal
     after 13.0 s; at 144 Hz he has not reached it after 25 s.** Boat01: up to 13 units apart at
     25 s.
   - 50 Hz: the same first divergence (0.1 s), smaller drift (Morb_00 under 0.5 units to 20 s;
     Boat01 under 3 units); Ski_10 still reaches the portal (13.8 s against 13.0 s).
   - So the logic is not rate-independent in either direction: above 60 Hz the gameplay changes
     enough to fail a route the 60 Hz game takes. Which readers cause it (useful DT rounding,
     frame-counted logic, the ms clock) is not split out; step 1 removes the dependency, so it is
     not needed for the plan.
1. **Fixed step.** Under the define, `GAM_g_xFrameLength` = 1/60 from a constant, as a platform
   branch beside the PC one (console form of `fn_vInitFrameLenght`); presentation capped at 60
   by the existing software pacing. Result: the 60 Hz game on any display. Suites unchanged by
   construction.
   **Result (30.11.2026).** Form chosen: the PC one with the refresh pinned, not the console
   form's float 1/60 (that would be 0x3C888889 and change every gate hash). `GLI_xInitGli`
   (`RAYMAN2_HIGH_FRAMERATE`, CMake `R2_HIGH_FRAMERATE`, off): a reported rate other than 60 Hz
   becomes 60 Hz and is marked defaulted (`GLI_PC_C_ulDrvCapsRefreshRateDefaulted`), as the
   original does for a rate out of range (DEVIATIONS row 28). All four readers then see 60: tick
   budget, frame length (`fn_vInitFrameLenght`), flip pacing (`DevVpt.c`), cycling textures (`Material.c`,
   which counts in frames: `xDisplayTime * xRefreshRate` against the useful DT in frame lengths).
   The defaulted mark is needed, not only the number: with it both drivers (DX6, GL3) flip without
   waiting for the vertical blank and the engine times the frame (`GLD_vSimulateFlipSynchroWithoutVSync`);
   a vsynced flip on a 144 Hz display would return 144 times a second and, with the useful DT
   rounded up to one frame length, run the game ~2.4x fast. On a 60 Hz display nothing changes
   (vsync kept).
   - Measured (SDL off, MSVC gate config, no Dreamcast levels; suites against `harness2`): define
     off: 5 identical. Define on, 60 Hz display: 5 identical. Define on, driver reporting 144 Hz
     (temporary hook after the driver init, not committed): 5 identical. Control, same hook with
     the define off: all 5 differ from frame 0 (`tmr.framelen`, `tmr.useful`, `world.matrix`), so
     the hook took effect and the pin removes the dependency.
   - Not measured: a live run on a display above 60 Hz (this machine has 60 Hz only). The pacing
     path it takes is the original's for an out-of-range rate.
   - Presentation is now capped at 60 on every display; step 2 lifts it.
2. **Split logic and render.** `fn_vOneTrame` becomes a fixed-step loop: as many logic steps as
   real time asks for (each with DT = 1/60, the clock advanced per step), then one render per
   display frame; vsync at the display's rate. Proof: a regression mode drawing 2-3 times per
   step gives identical hashes (the draw path changes no logic state).
   **Result (30.11.2026; define off by default, DEVIATIONS 28-29).**
   - Loop: `fn_vOneTrame` runs the steps due as passes of `fn_vEngine` that step without
     drawing (input read after each), then one pass that steps and draws (the original frame), or
     only draws when no step is due. The body of `fn_vEngine` is kept; each part carries a
     gate (`M_IfCanDoFullStep` / `M_IfCanDoDraw`, after the original engine structure's debug step
     mode). Step: sound synchro, the logic block, the clock, `GLI_vUpdateEffectData`,
     `GEO_fn_vMorphAddInMainLoop` (both advance by the useful DT, so they left the render). Draw:
     flip, clear, scene, `fn_vDisplayAll`, and `FUN_0044c440` (it resets a counter the sector draw
     increments, `SCT/Sector.c`).
   - Clock: `fn_vActualizeEngineClock` still reads the timer (the pause and the AI freeze,
     procedure 0x132, rewind it through `fn_vSaveEngineClock` / `fn_vLoadEngineClock`), but a step
     counts one 60 Hz frame; right after the clock was set elsewhere the measured time stays. A
     first version that never read the timer differed at the first frame after an AI freeze
     (ski_10, Mapmonde frame 941: the original's delta is 0 there).
   - Schedule (`GAM_fn_ulComputeStepsToDo`): the engine timer is read right after the flip
     (`GAM_fn_vSampleFrameTime`), as the original reads its clock after the synchro; the time
     between two flips is added to what was not stepped yet and taken in whole steps (at most 8,
     the rest dropped); a timer that went back counts as no time. The rest, under one step, is
     the blend factor step 4 needs. In a regression run the harness says when to step.
   - Flip: the rate stays pinned to 60 for the readers but is no longer marked defaulted, so the
     flip waits for the display's own vertical blank (DEVIATIONS 28).
   - Harness: with the define, one hash line per step (`REGRESS_fn_vBeforeFrame` before each);
     `R2_REGRESS_DRAWS=N` draws N times per step; `drv.*` count the first draw after a step.
   - Measured (MSVC gate config, SDL off, no Dreamcast levels; suites against `harness2`): define
     off 5/5 identical; define on, one draw per step 5/5 identical.
   - **Proof not met: two draws per step differ in all 5** (three draws: the same first
     differences). The draw path writes state the hash reads; these are step 3's first targets:
     - `world.matrix` from the first frames of a level (Morb_00, Boat01 frame 60; menu run at the
       Jail_10 intro, 829): in Morb_00 a single dynamic-world actor that appears at frame 61 gets
       its global matrix from the draw (one draw: translation (-0.276, -5, 0.153), scale x/z 0.75;
       two draws: (-0.227, -5, 0.154), scale 2.25), then keeps it. Main actor, designer variables
       and standard game values stay identical in the whole Morb_00 run.
     - `drv.2d` (Ski_10, Water_10 frame 125; Morb_00): 3 more sprites in the first draw after a
       step: 2D state advancing per draw.
     - Boat01: `world.game` differs from frame 609: a real logic divergence, cause not traced.
   - Not measured: a live run above 60 Hz (none here), frame pacing on a real display.
3. **Inventory of the draw path**, written here before code: superobject global matrices,
   animation channel matrices, camera, particles, morphs, lights, lens flare, water, HUD / fix
   viewport, and the steps done inside the render today (`GLI_vUpdateEffectData`,
   `GEO_fn_vMorphAddInMainLoop`).
   **Result (30.11.2026; DEVIATIONS 29-30).** The three targets of step 2 had two causes.
   - **The first step of a level read the draw's fix viewport.** The Morb_00 actor was a
     superimposed object (family 2, the HUD's 3D objects): its AI procedure (0x199,
     `fn_p_stSPOSuperimpoed`) places it from the fix viewport's attributes (size and the 4:3
     band's width). `fn_vDisplayFix` fills those through `GLD_bRequestWriteToViewport`; after a
     level load they hold the 640x480 defaults until the first draw. The original's first frame
     steps before it draws, so its first AI step sees 640x480 (scale 0.75); with an extra draw
     between the load and that step it saw 1920x1080 (scale 2.25). Found with a temporary hardware
     write watch on the actor's matrix (stack per write). Fix: the first frame after the clock
     starts always steps (`GAM_fn_ulComputeStepsToDo`), which a real display needs as well (the
     timer reset counts as no time, so that frame could draw only). The Boat01 logic divergence and
     the menu run's difference were the same cause.
   - **Particles advanced per draw.** Every extra 2D send came from `AGO_vProcessAllParts`, called
     from the sector draw: it reads the time, moves, fades and kills the parts, toggles the
     alternate-frame flag, calls `rand()`, counts frames for the AGO triangles and draws, all in
     one call (the original engine structure has the same single call on every target). In a
     draw without a step it now only draws, each part from a copy (the display writes the part).
   - **Measured** (MSVC gate config, SDL off, no Dreamcast levels; suites against `harness2`):
     define off 5/5, define on with one, two and three draws per step 5/5 identical.
   - **Inventory.** Logic state the hash reads is no longer written by a draw (two and three
     draws per step change no line). What the draw keeps per draw, by part (step 4 and 5 work):

     | Part | Where it advances | Note |
     |---|---|---|
     | actor and world global matrices | step (`fn_vTreatDynamicHierarchy`, AI) | the write watch saw no draw-path writes |
     | animation channel matrices | step (animation player in the hierarchy pass) | not hashed; not checked per draw |
     | camera | step (`CAM_fn_vCameraManagement`); the draw adjusts the GLI camera to the viewport (`GLI_xAdjustCameraToViewport2`, the 4:3 band ratio) | same value every draw |
     | fix viewport attributes | draw (`fn_vDisplayFix` request) | read by the AI: stable after the first draw of a level |
     | particles, AGO triangles | the pass that steps and draws | a draw without a step shows them as the step left them. Steps without a draw (several steps in one display frame) skip them, as the original skips them in a dropped frame: time-driven motion and fades catch up in one jump, the per-call counters (alternate frame, triangle lifetimes, random shade) advance once per display frame. Once per step: step 5 |
     | morphs, sinus effects, cycling textures | step (step 2) | |
     | lens flare | draw: its fade counter (`lCounter`) counts draws, its visibility test is keyed on the step's frame number | visual only; fades faster above 60 Hz: step 5 |
     | HUD gauges, icons, text | draw (`AGO_vDisplayGAUGES`, text display) | gauges read their step values; text fades not checked |
     | lights, water | not checked | not hashed |
   **Gates with the define (08.12.2026).** Every gate build now has `RAYMAN2_HIGH_FRAMERATE` on
   (CMake default still off). Full GL3 runs (suite + 70 levels chained): the define-off GL3 build
   equals `vc5_m91_all` 75/75; the define-on build with one, two and three draws per step equals
   it 75/75 (first chained level changes with the define: no difference). The VC5 build with the
   define compiles (216/216) and its DX6 full run equals `vc5_m91_all` 75/75. Suites with the
   define on equal the same build with it off at the same source: MSVC 5/5, clang-cl 5/5; the
   VC5 gate equals the VC5 full run's suite 5/5. The recorded `base_modern`, `base_clang` and
   `base_vc5` predate the x87 arithmetic series (`world.matrix` from frame 0, `drv.2d`) and need
   re-recording, define on or off alike. `base_noasm`: the build crashes while loading the first
   level, define on or off (AI behaviour pointer 3 in `fn_ucChangeComportIntell`): `WIN64` on
   x86 now selects more than the MTH C branch (open question, Phase 1).
   Fixed 09.12.2026 (746250a): the gate selects the C branch by `MTH_C_DEV`, re-recorded.
4. **Interpolation, display only.** Previous and current matrices per step (actors, channels,
   camera); the draw swaps in blended matrices (lerp translation, nlerp rotation) and restores
   them, so logic never sees them. Teleports, camera cuts and sector changes snap. HUD and
   cycling textures stay on the step.
   Trace (09.12.2026, before code), what the draw reads:
   - **Render matrices are local matrices.** `HIE_fn_bInitCameraMatrixStack` copies the viewport
     camera's matrix; every send (`HIE_fn_vSendStaticWorldToViewport`,
     `HIE_fn_vSendCharacterToViewport`, `HIE_fn_vSendCharacterModulesToViewPort`) pushes the
     superobject's `hLocalMatrix` on the camera stack (`HIE_fn_vPushOnCameraMatrixStack`), so
     camera x father's local x ... x local is what the vertices get. Characters on a platform
     push the father first.
   - **Channels** are child superobjects of the actor (`hFirstElementDyn` walk, not actors),
     taken from the anim player's heap (`PLA_g_d_stSupObjHeap`, local matrices in
     `PLA_g_d_stMatrixHeap`). Their local matrices are written in the step by the anim player
     (`fn_vUpdateFrameMatrix` -> `fn_v_InterpolBetweenKeys`, from `PLA_fn_bDoAnimPlayerForCharacter`
     in `fn_vTreatCharactersInSector`, and from `PLA_fn_bSetNewState` / `PLA_fn_vSetCurrFrame`).
     A state change can hand the actor other heap superobjects: the previous matrix of a channel
     superobject is valid only if it belonged to the same actor in the previous step.
   - **Camera:** `CAM_fn_vActualizeAViewport` (end of `CAM_fn_vCameraManagement`, in the step)
     turns the camera superobject's global matrix into the GLI camera matrix (axes swapped,
     inverted) and sets it on the viewport; the draw reads it in `HIE_fn_bInitCameraMatrixStack`
     and in `GEO_fn_vComputeCameraParametersForCulling` (`Sectmir.c`). The camera's sector and
     position for the send come from its global matrix and `SectInfo` (`fn_vEngine`).
   - **Global matrices** are read by the draw for culling (`GEO_lCullingSphereNoMMM`, static
     children's boxes), lights per character (`POS_fn_vMulMatrixVertex` of the sphere centre),
     shadows (`SHW_fn_vDrawShadow`), mirrors (`Sectmir.c`). `HIE_fn_vPushMatrix` recomputes a
     global matrix not computed in this step from the father's and the local one and marks it
     valid: a draw with blended locals would leave blended globals valid until the next step's
     `HIE_fn_vInvalidateAllGlobalMatrices` (sound synchro runs before that call).
   - **The draw writes logic state:** `HIE_fn_vSendCharacterToViewport` sets the custom bit
     `GAM_C_CustBitOutOfVisibility` and `UselessCulling` from its culling, which logic reads
     (`GameEng.c` freeze of unseen actors, `ia_dnm.c`). So culling must stay on the step's
     state (current camera, current global matrices), or the blend factor reaches logic.
   Form that follows: culling, lights, shadows and the logic bits on the step's state
   (unchanged); only what the vertices get is blended: the camera matrix stack starts from a
   blended camera matrix, and each drawn superobject's local matrix (actors, platforms,
   channels) is blended in place for the draw and bit-restored after it; global matrices are
   not touched and the draw must not validate one computed from a blended local. Cost: an
   object culled on the step's state may pop at the screen's edge by at most one step of motion
   (DEVIATIONS row with 4a). Static world: its superobjects' local matrices are loaded data;
   moving ones (if any) are actors. Open for 4c: shadows and per-character lights stay on the
   step's global matrix (up to one step off the blended body).
   Refined while coding: the character culling (`GEO_lCullingSphereNoMMM`) reads the camera
   stack's top (`HIE_hRetrieveCurrentMatrix`), so blending in place would reach the visibility
   bits. Form done instead (4a, DEVIATIONS 92): while the main view is sent the camera stack is
   two stacks, the drawn one (blended camera x blended locals, `HIE/HieBlend.c`) and the step's
   one computed as the original does, which `HIE_hRetrieveCurrentMatrix` returns; no local
   matrix is changed, no global matrix is computed from a blended one. Locals kept per step in
   a table keyed by superobject (father checked); the camera matrix blended as the inverse of
   the blended camera position; `POS_fn_vBlendPosition` (`POS/PosBlend.c`); blend factor
   `GAM_fn_xGetBlendFactor` (step lag / step budget), harness `R2_REGRESS_BLEND` (default 1).
   Result 4a (09.12.2026): full GL3 runs with 1, 2, 3 draws per step (factor 1) = `fr_off`
   75/75; factor 0.5 at 1 and 2 draws: every logic field of the 75 parts unchanged
   (`tools/local/fr/nodrv.py`), only `drv.2d` differs in 11 levels (2D sprites placed from the
   blended view); VC5 with the gate defines compiles (218/218). Factor 1 takes the original's
   path (no second stack), so its screens are the original's. Not blended yet (4c): mirrors, the
   fix viewport, look-at objects (world stack x step camera), shadows, per-character lights.
   For 4b: an animation state change that hands an actor other channel superobjects of the
   same father is blended from the wrong matrix for one draw; level start / mode changes are
   covered only by the father check and the step stamp.
   Result 4b (09.12.2026): measured first (probe over the 75 parts at factor 0.5, per-step
   move of every kept superobject of the dynamic world and of the camera): actors' steady
   motion stays under 4 (only 2 sustained moves above 16), one-step jumps 4 to above 64 (119);
   camera moves under 2 (7 between 2 and 4), jumps above 4 (126), 49 turns above about 90
   degrees in one step. The camera module has no cut flag the draw could read (the cine info
   keeps cut state for its own visibility tests), so cuts are told by the same measure. Snaps
   (`POS_fn_bIsBlendJump`): a superobject that moved above 4 is drawn on the step; the camera
   on a move above 4 or a turn above about 45 degrees; the first step after
   `fn_vStartEngineClock` (level start, death, map reinit; its callers) is drawn on the step.
   Already from 4a: spawn / activation / sector entry (not kept in the previous step), change
   of father. Pause and menu: the step still runs its snapshot with nothing moving, nothing to
   blend. Proof: factor 1 = `fr_off` 75/75; factor 0.5 logic unchanged, drv.2d differences
   down from 11 parts to 5. The visual check on scripted cuts needs a visible window
   (frame read-back has no drawable on the hidden desktop): left to the play test.
   Result 4c (09.12.2026), what the draw reads besides the superobject matrices:
   - Camera readers: the draw reads the viewport camera's matrix directly in many places
     (`GLI/Object.c` look-at objects and the driver's `gs_st_CameraMatrix`, the light
     pipeline `pc_light_pipeline.c`, particles and sprites `u_Draw.c`, level-of-detail and
     fog distances `HIE/HieDraw.c`, `GEO_vTurnLookAt`); after 4a they saw the step's camera
     while the vertices saw the blended one. Done: the camera holds the blended matrix while
     the main view is sent (restored when it ends); the frustum culling
     (`GEO_fn_vComputeCameraParametersForCulling`, `GEO_lCullingSphere`) reads the step's.
     The AI's reader (`AI/Function.c`) runs in the step: the step's camera.
   - Animation channels: blended since 4a. Channel superobjects are linked under the actor
     or their father channel (`HIE_fn_vSuperObjectAddTail`, `PlayAnim.c`), so the snapshot
     walk keeps them; a relink to another father is drawn on the step.
   - Morphs, sinus effects (water surfaces: the sinus effect module `GLI/WatrPlan.c`,
     `GLI_vUpdateEffectData`), cycling textures: advance per step, stay on the step (a state
     per step, as the original at 60 Hz; blending would need each one's previous state; the
     animation-key blending plan entry is where morph weights would go).
   - Shadows (`SHW_fn_vDrawShadow`) and lights carried by characters (`fn_vUpdateLight`):
     placed from global matrices of the step, drawn through the blended camera: up to one
     step of the actor's motion off its blended body. Open (needs the blended global of the
     body; not done here).
   - Mirrors and the fix viewport: their own camera, the step's local matrices.
   Proof: factor 1 = `fr_off` 75/75; factor 0.5 every logic field unchanged, only `drv.2d`
   differs (33 parts, 311 lines: 2D elements placed through the blended camera); VC5 with
   the gate defines compiles (218/218).
   Step 5 finding (09.12.2026), before any change: the grouping of steps into display frames
   reaches logic. Harness `R2_REGRESS_STEPS=N` (N steps in every display frame, as a display
   slower than the step). Full GL3 run, 2 steps per frame, against `fr_off` with the drawn
   counts set aside (`tools/local/fr/nodrv.py`): 75/75 parts differ, first at each level's
   first playing line in `world.game` (custom bits). Probe with the draw-written visibility
   bits masked out of the hash (`GAM_C_CustBitOutOfVisibility`, `GAM_C_UselessCulling`; both
   runs masked): 17 parts become identical, 59 still differ, first `world.matrix` on the
   second line of every suite scenario, later `world.dsg`, `world.game`, `rnd.index`. So at
   least two draw-written states feed the steps that have no draw: the visibility bits (set
   by the character culling of the send) and something read in the first steps (candidates,
   not checked: the fix viewport's attributes filled by the draw request and read by the AI,
   the AGO parts' `rand()` that `fnRandomPad` shares). With one step per draw (60 Hz and
   above) nothing changes (rows 4a-4c proofs); below 60 Hz the logic differs from the
   original's one-logic-frame-per-draw anyway (fixed step), but it should not depend on how
   steps are grouped. Open decision (row 5g): run what the logic reads from the draw in every
   step (the character culling without sending: a cost exactly when the display is slow),
   or accept that steps without a draw read the last draw's visibility, documented.
   Decided (user, 09.12.2026): every step draws. Done: the steps before a display frame's
   last one run as step + hidden draw (`GAM_C_ucEnginePassHidden`, `fn_vOneTrame`): the
   whole draw as the original frame, on the step (factor 1), and the next flip is skipped so
   the picture never reaches the screen. This covers the visibility bits and whatever else
   the logic reads from the draw, without copying the culling. Proof: full GL3 runs with 2
   and 3 steps per display frame = `fr_off` 75/75, drawn counts included; 1 and 2 draws per
   step 75/75; factor 0.5 logic unchanged; VC5 compiles. Cost: below 60 Hz one draw per step
   (the original's cost at 60 Hz); a cheaper hidden draw (no driver submission) is possible
   later if the slow case needs it. Row 5 proper (particles once per step) now has a
   grouping-invariant base: the AGO already processes in every pass that steps.
   Result 5 (09.12.2026): particles and AGO triangles: processed once per step now that every
   step draws (`AGO_vProcessAllParts` processes in a pass that steps, hidden or shown; a draw
   without a step redisplays the parts as the step left them, from copies). Their display is
   not blended: a part has no identity across steps to blend from (`AGO_PC_vRemoveMustDieParts`
   compacts the table; the struct would need a previous position), and since 4c they are
   seen through the blended camera, so they stay put in the world while the camera moves;
   their own motion shows at 60 Hz. Lens flare: the fade in (`lCounter`, 4 increments) counted
   draws (faster above 60 Hz); it now counts engine frames like the fade out
   (`lApparitionTrame`); its visibility test is the step's frame parity as before. HUD gauges
   read their step values (step 3). Proof: full GL3 runs 1 and 2 draws per step and 2 steps
   per display frame = `fr_off` 75/75; VC5 compiles.
   Result 4d (09.12.2026): shadows follow the body drawn. `SHW_fn_vDrawShadow` (drawn right
   after each character, in the main view's send) took its origin and direction from the
   step's global matrix while the body was drawn blended: the shadow trailed the body by up to
   one step of motion. While the main view is blended it now casts from the matrix the body
   is drawn with (`HIE_fn_p_stGetBlendedCharacterMatrix`: the platform the character stands
   on, then its own local matrix, each blended as the push does; NULL when neither is, then
   the step's global matrix as the original). The rays hit the ground and platforms at the
   step's positions: on a platform moving vertically the shadow's height can be up to one
   step of the platform's motion off. The shadow writes no logic state (the ray casts read;
   `AI_g_ulSpoMask` is set and cleared inside). Lights carried by characters stay on the step
   (`fn_vUpdateLight` sets the light's matrix in the step, with per-step turns and pulses:
   blending needs the light's previous matrix; not done). Proof: factor 1 = `fr_off` 75/75;
   factor 0.5 every logic field unchanged (`nodrv.py` 0 of 75), against the same run without
   the change only `drv.3d` differs (31 parts: the shadow quads); VC5 with the gate defines
   compiles (219/219).
   Result P (09.12.2026): the vertical sync is a setting. `ubi.ini` key `VSync` in `[Rayman2]`
   (1 default, 0 off), read at each level load by the Port Options code (so builds without
   `RAYMAN2_ADVANCED_SETTINGS` keep the wait); the engine keeps it (`GLD_PC_vSetVerticalSync`)
   and gives the driver a common function `GetVerticalSync`, asked at each flip, so a change
   holds from the next frame. With 0 the GL3 driver swaps without waiting; the DX6 driver skips
   its waits after the flip, but its fullscreen `Flip` still waits for the blank (DirectDraw's
   no-wait flip flag belongs to a later interface; not verified here, not used). Port Options
   page, second entry "VSYNC - ON/OFF" (five languages, drafts), only with the define: the
   setup's entry 1 statements repeated for entry 2 (lines 400/600 as the sound page), the line
   count and the cursor's last line one more, and a confirm rule per entry inside the setup's
   own choice "If <selected> = n Then". Found on the way: the Menu level holds two menu models
   numbered differently (the one after the language screen: selected entry dsgvar 16, entry
   states 12, no first/last line pair); the page now reads its variables from the copied setup
   (fix 66b127d). Proof: full GL3 run with the key absent = `fr_off` 75/75; menu runs with
   `R2_REGRESS_ADVSET=1`: entry 2 toggled writes `VSync=0`, entry 1 toggled writes
   `DreamcastLevels=1` (define on, DX6) and the define-off page still toggles entry 1 (GL3);
   suites unaffected by construction (the harness keeps the original menu, the key is absent).
   Play test (user, 09.12.2026, GL3 x86 and x64 with the define): works.
   Frame limiter (ad25211): ubi.ini `FrameLimit` and a third Port Options entry (unlimited, 30,
   60, 90, 120, 144); the flip waits until 1/N second after the previous one, with or without
   the vertical sync.
   Result 6 (09.12.2026): pacing above 60 Hz, simulated with the limiter (user's choice; this
   machine has a 60 Hz display). Live GL3 x86 runs in the main menu, VSync off, a window on the
   user's desktop (the hidden regression desktop is composited and holds 60 whatever the swap
   interval), 18.5 s each after boot, a local probe logging real time and steps per display
   frame:

   | limit | fps | frame ms p50 / p95 / p99 / max | steps per frame (0:n 1:n) | game speed |
   |---|---|---|---|---|
   | 60 | 60.0 | 16.69 / 17.45 / 18.60 / 19.85 | 1:1111 | 1.0001 |
   | 90 | 90.0 | 11.12 / 11.64 / 12.87 / 14.85 | 0:556 1:1112 | 1.0000 |
   | 120 | 120.0 | 8.33 / 8.81 / 10.24 / 11.45 | 0:1107 1:1108 | 1.0004 |
   | 144 | 144.0 | 6.95 / 7.35 / 8.60 / 9.76 | 0:1567 1:1118 | 0.9993 |
   | none | 521.5 | 1.86 / 2.65 / 3.43 / 7.49 | 0:8642 1:1123 | 0.9995 |
   | 30 (hidden desktop) | 30.0 | 33.38 / 34.94 / 36.78 / 40.00 | 2:360 | 0.9998 |

   The step count follows real time at every rate (game speed within 0.1 %, no drift), never
   two steps in a frame above 60 Hz, and the limiter holds its rate exactly (the carried
   deadline). Not measured: a heavy level above 60 Hz (the menu is light) and a real display
   above 60 Hz with VSync on.
   Cursor after ESC, second menu model (09.12.2026; 66b127d derived it from the code only).
   Measured with a local probe logging the menu actor's design variables per frame (menu runs,
   `R2_REGRESS_ADVSET=1`, DX6, define on): the main menu counts its entries from 0 (NEW GAME),
   entry 4 opens the Port Options page. ESC from the page returns to the main menu (page
   variable 6) with the cursor on 0, NEW GAME; ESC from the original options page does the
   same (page 6, cursor 0). The copied back rule's "selected := 3", set to 4, sits in its other
   two branches, which ESC does not take: the page behaves as the original here, no change.
   Proof of the patch: the copied rule holds three such statements, all changed to 4.
5. **Particles and effects** that move per step: blend or keep on the step, as step 3 decides.

Afterwards "Animation: smoother playback" option 1 (blending animation keys) reuses step 4.

### Performance (`RAYMAN2_PERFORMANCE`, profiler `USE_PROFILER`; started 01.12.2026)
Goal (user, 01.12.2026): smooth on very low-end machines, behind a define of its own. CMake
`R2_PERFORMANCE` (on): the same picture and the same game with less work per frame. A change
that alters a float result or the picture is not an optimisation here; it is a behaviour change.

**Profiler.** The original engine structure's `PRF` module, rehomed in its form
(`include/PRF.h`, `src/PRF/Profile.c`; `USE_PROFILER`, CMake `R2_PROFILER`, off, off in every
gate): `PRF_fn_vStartChrono` / `PRF_fn_vStopChrono` per function slot (the original's slot
numbers, the fork's from 26 on), `PRF_fn_vComputeAllChrono` once per frame, independent variables
as counters. Without the define every call is an empty macro, as in the original. The backend is
the Tracy profiler (DEVIATIONS 34): `R2_TRACY_DIR` = the Tracy source tree of the profiler's
version (0.15.0 here); the client is built as a shared `TracyClient` so the exe and the renderer
module send to one client. Chronos: main loop, sound synchro, logic (world update), AI, mechanics,
animation player, particles, lights, camera, flip, input, display (sector send: static world,
characters, shadows, AGO, animations between two frames; list to viewport; fix viewport; end
scene), the GL driver's draws. Profiler builds only: plots of GL draws, vertices and GPU time per frame (time-elapsed queries), and two
environment switches of the GL3 driver: `R2_PRF_NOVSYNC=1` (never wait for the vertical blank, to
time a frame) and `R2_PRF_FRAMEHASH=FILE` (a hash of every presented frame: the proof that a draw
path change keeps the picture).

**Method.** `regress.py run ... --gl3 --present 1` under the game lock with `tracy-capture`
beside it, then `tracy-csvexport` (zones, self times, plots). Virtual clock, same input: runs are
repeatable. Present 0 is not a measure of the GL path (no flip: the driver queues without
bound). The hidden desktop of the regression run has no full-size drawable: GPU fill is not
measured there (1920x1080 and 640x480 give the same GPU times); `--window` for that.

**Baseline (01.12.2026, i5-8250U laptop, Intel UHD 620, GL3, 1920x1080 mode, Release, define off).**
Per frame, CPU time of `fn_vOneTrame`:
- Engine work (self time of every chrono outside the driver) is 0.35-0.55 ms: logic 0.07, AI 0.03-0.06,
  mechanics 0.02, static world send 0.15, characters 0.08. The rest is the GL driver.
- Without vsync: p50 0.76-1.18 ms, p90 1.3-1.9 ms; the driver's draws 0.33-0.43 ms (46-82 GL draws,
  ~2,200 vertices; one `glBufferData` store and ~15 state calls per list).
- With vsync (60 Hz): **10-15 % of all frames take two vertical blanks** (Ski_10 144 of 1,558
  frames over 20 ms, Morb_00 257 of 1,859, Boat01 211, Water_10 241), each one a single list draw
  that blocks ~16 ms: a store per list stalls the Intel driver against the presented frames.
- Spikes without the flip (present 0): single list draws up to 131 ms.

**Step 1: GL3 driver draw path (`GliGL3vf.dll/src/render/ogl_draw.c`, done 01.12.2026).**
- Lists are kept back with the device states they are drawn under (a list under unchanged states
  and primitive extends the draw before it); every call that touches GL outside the lists (clear,
  bitmap, textures, viewport, flip) and a full array draw them first: one `glBufferData` per
  flush, then the draws in their order. GL states and uniforms are cached: only changed ones are
  set.
- Tried and dropped: a stream buffer filled through unsynchronised `glMapBufferRange` per batch.
  Smooth with vsync, but without vsync CPU p50 3.4 ms against 1.2 (Ski_10): mapping is slow on this
  driver. Shader without `discard` (early depth): no difference on this GPU.
- Measured (01.12.2026, same machine, profiler builds `R2_PERFORMANCE` off / on, interleaved;
  frames of `fn_vOneTrame` over 20 ms with vsync, CPU p50 / p90 without vsync):

  | Scenario | vsync: frames > 20 ms, off | on | no vsync p50 / p90 ms, off | on |
  |---|---|---|---|---|
  | Ski_10 (1,560 frames) | 144, 152 | 1, 3 | 1.18 / 1.92, 0.84 / 1.25 | 0.62 / 0.91, 0.42 / 0.67 |
  | Morb_00 (1,859) | 257, 235 | 6 | 0.91 / 1.53, 0.93 / 1.60 | 0.79 / 1.23 |
  | Boat01 (1,560) | 211, 242 | 8 | 0.76 / 1.32, 0.64 / 1.14 | 0.63 / 1.01 |
  | Water_10 (1,560) | 241, 234 | 10 | 0.97 / 1.66, 0.84 / 2.11 | 0.63 / 1.07 |

  With vsync the dropped frames fall from 10-15 % to under 0.6 %; the frame's own time drops by
  0-45 % (run-to-run noise of the same build is up to 30 %). The driver's draws: 0.23-0.43 ms
  per frame off, 0.16-0.29 on. GL draws per frame are about the same (41-80): the device states
  change between most lists, so lists seldom merge; the gain is one store per flush and the
  skipped state calls.
- Picture: `R2_PRF_FRAMEHASH`, `--window --present 1`, Morb_00 (900 frames) and the menu run
  (1,500), define off twice and on once. After the loading screen every frame's hash is the
  same in all three runs; the loading frames differ between the two runs of the same build too
  (their number follows real time: 987-990, 1,584-1,589 presented frames).
- Logic: suite of the gate config (DX6, SDL off) against HEAD: 5 identical (the exe has no code
  under the define yet).
- Slower machine (`R2_PRF_FRAMECOST=15`: 15 ms more work per frame, Ski_10, vsync): define off
  211 frames over 20 ms, 54.7 fps on average; on 5 frames over 20 ms, 60 fps.
- Adaptive synchro (same define, `ogl_dev.c`): synchronised flips use swap interval -1 (a late
  frame is shown at once instead of a refresh later), interval 1 where the driver refuses it.
  Not measured: the regression run is windowed and composited, where a strict synchro does not
  halve the rate either (`R2_PRF_FRAMECOST=18`: 53.6 fps off and on). Its case is fullscreen on
  a machine just below the refresh rate. **Correction (e7adc87):** until that commit interval -1
  was never set (the "none set yet" value was -1 as well), so every step 1 vsync number above ran
  under the platform's default interval (1 on this Windows driver), not the adaptive one.
  **Re-measured at e7adc87 (01.12.2026):** this machine's Windows GL driver refuses interval -1
  (a stand-alone SDL3 probe: "Negative swap interval unsupported in this GL"), so the driver
  falls back to 1 and step 1's numbers are the adaptive path's numbers here. Same matrix, three
  interleaved runs, frames over 20 ms with vsync, define off / on: Ski_10 163, 134, 124 / 1, 1, 0;
  Morb_00 267, 271, 234 / 0, 0, 1; Boat01 249, 234, 243 / 1, 1, 1; Water_10 257, 252, 251 /
  0, 1, 0. Interval -1 itself is measured only on Linux (e7adc87).

**GPU fill (measured 01.12.2026, `--window`, define on, no vsync, Ski_10).** GPU time per frame
(time-elapsed query, includes waits for the CPU): 1920x1080 p50 2.7 ms, p90 4.8 ms; 640x480 p50
1.25 ms, p90 2.0 ms. A GPU three times slower than this one keeps 1080p under the 60 Hz budget at
p90; slower ones need a smaller display mode (the options already offer them).

**Linux (done 01.12.2026, Arch box, gcc 16 `-m32`, GL3 module, c7af468).** Builds with the define
on and off without a warning in the driver files it touches. Suite: define off and on identical
in all five scenarios (on run three times, all identical). Against `base_linux` both differed in
one field: menu frame 1112, `drv.2d` 48 sprites against 47. Not the define: bisected to e2b235d
(the harness's sound-off, uncapped defaults); HEAD with `--sound --present 1` equals the old
baseline 5/5, the sprite count following real-time sound as measured there. `base_linux` was
recorded before that commit with sound on: recorded again at c7af468 with the current defaults
(the four runs above, identical); the old one stays as `base_linux_presnd`.
- Profiler build on Linux (`R2_PROFILER`, Tracy 0.15.0 client source on the box, the
  distribution's `tracy-capture` / `tracy-csvexport`): needed the C++ target flags in
  `tools/linux-i686.cmake` (a7aaf35: the client is C++).
- Found and fixed: the adaptive synchro's interval -1 was never set (e7adc87). On Wayland the
  define therefore ran without any wait for the display (SDL's default interval there is 0):
  1,560 frames of Ski_10 in 1.85 s instead of 26 s. After the fix the define waits as without it.
- Measured after the fix (Ryzen 7 5800X, Radeon RX 9060 XT, Mesa 26.3, GNOME 51 Wayland, SDL 3.4.20;
  Ski_10, 1,560 frames of `MainLoop`, define off / on interleaved, two runs each): with vsync
  frames over 20 ms 9, 4 / 2, 3 (p50 16.43 ms in all: the compositor paces, the 10-15 % doubled
  frames of the Intel driver on Windows do not occur here); without vsync p50 0.65, 0.63 /
  0.60, 0.56 ms, p90 0.80, 0.80 / 0.72, 0.72 ms. Suite with the fix: `base_linux` 5/5.

**Sound mixer thread (measured 01.12.2026, no change needed).** Chrono `SoundMix` around the
SDL output thread's feed step (`WAVMWBVR.dll/src/sdl_sndwave.c`; voice selection, the C mixer,
the ADPCM streams decoded through their buffer clients, the write to the SDL stream; profiler
builds of the linked drivers only). Same machine, `R2_SND_LINKED` profiler builds
(`build-prof-snd`, `build-prof-snd-off`), `--sound --gl3 --present 1`, two runs each, interleaved:

| Scenario | feeds | sound thread per frame, off | on | longest feed, off | on |
|---|---|---|---|---|---|
| Ski_10 (1,619 frames) | 4,998-5,240 | 0.142, 0.073 ms | 0.074, 0.076 ms | 16.8, 0.54 ms | 0.60, 0.56 ms |
| Morb_00 (1,918) | 5,695-5,843 | 0.074, 0.071 ms | 0.073, 0.072 ms | 3.96, 0.22 ms | 4.07, 0.23 ms |

The mixer takes about 0.07 ms per 16.3 ms frame, under 0.5 % of one core (mean feed 24 us, every
~5 ms), the same with the define off and on (no sound code under it). The longest feeds (4-17
ms, one per run in three of eight runs) are single outliers, not a load. On a one-core machine the
mixer costs less than the engine's own frame work; nothing to optimise here.

**Step 2: level load, GL3 texture conversion (`GliGL3vf.dll/src/texture/ogl_tex.c`, done
01.12.2026).** Measured with `regress.py sweep` (one launch, ten levels chained: Morb_00, Ski_10,
Boat01, Water_10, Learn_10, Chase_10, Vulca_10, GLob_10, Seat_10, Whale_00; 60 frames each,
`--sound --gl3 --present 1`) and the `Load` / `DrvTexture` chronos, same machine.
- Where a load goes (define on, before the change, temporary sub-chronos in the driver's texture
  load, ten loads): `DrvTexture` 4.6 s of 6.9 s `Load`. Inside it: the pixel conversion
  (`fn_vConvertLevel`, 19,097 levels of 4,103 textures) 2.2 s, the engine's texel read
  (`GLI_g_LoadTextureInTexelField`) 0.93 s, `glTexImage2D` 0.85 s, the loading screen refreshes
  (`AddToProgressBar`, 107 calls, at most one per 100 ms, `RAYMAN2_FAST_LOADING`) 0.56 s, the mip
  halving 0.03 s.
- Change (under the define): the conversion widened each channel with `fn_ulWiden`, which scans
  the channel's mask bit by bit, four times per texel. It now reads a 256-entry table per format
  and channel (built once from the five formats). The table holds the same widening written
  out: `fn_ulWiden`'s scan of the top bit of `0xff000000` shifts by 32 (undefined in C; x86
  gives the intended 8 bits, clang -O2 does not when the call is inlined into a table fill).
- Proof: every value of every channel of the five formats (2,084) against `fn_ulWiden`, clang
  -O0 and -O2: identical. Frame hashes (`R2_PRF_FRAMEHASH`, `--window --present 1`, the ten
  levels, 120 frames each): every level's frames after its loading screen are identical off and
  on (119-127 per level); the 1-5 loading-screen frames per load differ, as between two runs of
  one build (the bar follows real time).
- Measured (interleaved, two runs each; ms, the ten level loads after the boot load):

  | Build | `Load` sum | `DrvTexture` sum | `Load` per level |
  |---|---|---|---|
  | define off | 5,678, 5,732 | 4,333, 4,338 | 392-707 |
  | define on | 3,778, 3,880 | 2,444, 2,483 | 261-490 |

  A level load takes a third less (about 570 to 380 ms here); the texture load 43 % less.
- Still in a load (define on): `glTexImage2D` and the engine's texel read (about 0.09 s per
  level each, measured before the change), the loading screen refreshes (0.06 s per level), and
  the part outside the texture load (about 0.13 s per level): step 3.

**Step 3: level load outside the texture load (`Rayman2.exe/src/GLI/cluster3_texture_table.c`,
done 01.12.2026).** Same sweep and machine, define on, temporary sub-chronos in the level init
(`fn_vInitLevelLoop`), in the command reader of the level's DSB (`SNA_fn_vReadSectionFromDscFile`)
and in the loading-screen image load; ten loads, ms per level:
- Level init, about 385: the DSB commands at its start about 105, the level's SNA load 10, the
  GPT 1, the textures 250 (`DrvTexture`, the bar refreshes inside), sound, objects and cameras
  under 1, the tail 16 (heaps, inputs, waterplane, AGO). The level end before it
  (`fn_vChooseTheGoodDesInit`) 2-3.
- The DSB commands: the loading-screen setup (command 0x46) 70-90, the sound banks (0x5c) 20-38.
- The loading-screen setup: image load 45-55 (tag 0x48), the image shown twice 30 (0x4b: two
  presents, each waits for the display), the bar frame 1.3. The image load: the RLE decode of the
  `.gf` file 7-9 (its byte reads go through the file cache), the scale to the display buffer
  about 40 (the device reports 16 bits: `GLD_vBitmapConvert24bTo16bPixelFormatAndFiltre`, a
  bilinear 640x480 to 1920x1080 in float, one integer division per pixel for the source column).
- Change (under the define): the source column `lXAcc / lWDst` is the same for every row; it is
  kept as a quotient and a remainder that follow `lXAcc`. Same integers, the float operations
  unchanged. The scale takes 22 ms instead of 40; what is left is the float filter itself (four
  samples, three channels per pixel), which must stay as it is.
- Proof: old and new function on a random 640x480 image, twelve display modes up to 3840x2160
  and every width 1-4,000 (4,012 sizes): identical output, MSVC /O2 and /Od, clang -O2 and -O0.
  Suite of the modern build against HEAD built the same way: 5 identical (`base_modern` itself is
  stale: both differ from it at frame 0 of the menu).
- Measured (interleaved, two runs each; ms, the ten level loads after the boot load): define off
  5,845, 5,586; on 3,619, 3,515 (step 2: 3,778, 3,880). A level load about 360 ms here.

**Step 4: level load, the texture files' RLE decode (`Rayman2.exe/src/FIL/File.c`, done
01.12.2026).** Same sweep and machine, define on, temporary sub-chronos in the driver's texture
loop and in the GF reader; ms per level:
- The texture load (`DrvTexture`, about 325 in these runs): the engine's texel read 131, of it
  the `.gf` file load (`FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture`) 124; `glTexImage2D` 92; the conversion 47.
- The `.gf` load (second run, slower overall: 140 per level): the open 6, the close under 1,
  the cache fills (`fread`, XOR and checksum) 17, the rest, about 117, the RLE decode itself:
  every byte of the file (code, value, count) is a call of `FIL_fn_lReadFileInConcatFile`
  with its seek arithmetic and a one-byte `memcpy`.
- Change (under the define): the decode takes a byte straight from the stream's cache while the
  cache holds one, and calls the read otherwise (it refills the cache and answers the end of the
  file). Same byte, same seeks: the read itself copies `p_ucCache[ulCacheSeek]` and advances the
  seek whenever the cache is not empty. One macro with a branch per define; without the define
  it expands to the old call.
- Proof: a temporary hash log of every decoded file (name, size, bitmap, palette) in a define off
  and a define on build over the ten-level sweep: 4,116 decodes (792 files, the loading-screen
  images included), identical. Suite of the modern build against HEAD built the same way
  (`perf5_modern`, step 3): 5 identical.
- Measured (interleaved, three runs each; ms, the ten level loads after the boot load):

  | Build | `Load` sum | `DrvTexture` sum |
  |---|---|---|
  | define off | 8,968 (outlier: every load slow), 5,478, 5,405 | 6,924, 4,159, 4,094 |
  | define on | 3,728, 2,932, 3,152 | 2,307, 1,838, 1,941 |

  Against step 3 (on 3,619, 3,515) a level load takes about 300-320 ms instead of 360 here.

**Step 5: level load, BGRA texture uploads (tried 01.12.2026, dropped).** The conversion wrote
B, G, R, A from the low byte and `glTexImage2D` took `GL_BGRA` (internal `GL_RGBA8` as before),
with `GL_UNSIGNED_INT_8_8_8_8_REV` and with `GL_UNSIGNED_BYTE`. Picture: frame hashes over the
sweep (`--window --present 1`), Windows and Linux (Mesa, profiler build `build-linux-prof`):
every gameplay frame identical, only loading-bar frames differ, as between two runs of one build.
Measured (define on, interleaved, three runs each; ms, ten level loads after the boot load):

| Build | `Load` sum | `DrvTexture` sum |
|---|---|---|
| RGBA (HEAD) | 5,146 (outlier), 2,950, 2,971, 2,970, 2,931, 2,951 | 2,796, 1,834, 1,853, 1,861, 1,840, 1,823 |
| BGRA, `8_8_8_8_REV` | 3,139, 2,996, 3,070 | 1,948, 1,879, 1,921 |
| BGRA, `UNSIGNED_BYTE` | 3,093, 3,004, 2,920 | 1,962, 1,864, 1,799 |

No gain on this driver (Intel UHD 620): the upload's cost does not depend on the channel order
here. Not committed; other drivers unmeasured.

**Step 6: level load, the texture conversion per source byte (`GliGL3vf.dll/src/texture/ogl_tex.c`,
done 01.12.2026).** Same sweep and machine (slower overall today: HEAD's `Load` about 490 ms per
level against 295 in step 5, both builds alike), define on, temporary sub-chronos in the driver's
texture loop; ms per ten level loads: the engine's texel read 600-610, the conversion 593-601,
`glTexImage2D` 1,250-1,400, the bar refreshes 565-575.
- Change (under the define): the masks of the five formats are apart, so each byte of the GL
  texel comes from one source byte alone. Each channel's table now also holds, per source byte,
  its packed term (`M_Term`) and that term widened into its GL byte; a texel is four lookups
  ORed. A keyed 16-bit texture still packs the texel (from the tables) and compares it with the
  key; a texel equal to the key takes the old path (key or near miss). A format whose masks
  overlap keeps the old loop.
- Proof: a temporary hash log of every converted level, HEAD against the change, over the
  ten-level sweep: 19,097 levels (all 16-bit, none keyed), identical. The key path: old and new
  function in a standalone test, the five formats, unkeyed and six chroma keys, every RGB of
  2^24 with a varying alpha and every alpha: identical with MSVC /O2 and /Od, clang-cl /O2 and
  /Od. The modern gate builds use the Direct3D 6 driver (the file is not in them).
- Measured (interleaved, three runs each; ms, the ten level loads after the boot load):

  | Build | `Load` sum | `DrvTexture` sum | conversion |
  |---|---|---|---|
  | HEAD | 5,025, 4,879, 4,866 | 3,251, 3,124, 3,124 | 593, 601, 596 |
  | change | 4,512, 4,657, 4,476 | 2,789, 2,821, 2,777 | 243, 251, 243 |

  The conversion takes 59 % less, a level load about 35 ms less.

**Step 7: level load, the texture files' RLE decode in locals (`Rayman2.exe/src/FIL/File.c`,
done 01.12.2026).** Same sweep and machine (faster again today: `Load` about 280 ms per level),
define on, temporary sub-chronos; ms per ten level loads, two runs:
- The engine's texel read (`GLI_xLoadTextureInTexelField`, 364-476): the `.gf` load 332-404, of
  it the RLE decode loop 211-258 (the few cache refills inside it included), the cache fills
  (`fread`, XOR, checksum) 99-103, the open (a name compare per entry of the concat file) 29-31,
  the bitmap allocation 5; outside the `.gf` load (pixel copy, bar, mirror and halving) 25-35.
- Change (under the define): step 4's decode still went through the stream and the GF header
  for every byte: each byte store into the bitmap (`unsigned char *`, may alias anything) made
  the compiler reload the stream's cache seek, size and pointer and the header's bytes per
  pixel, size and RLE code, and the write position was a product per byte. The decode is now
  `FIL_fn_vDecodeGFPlanes`: those values in locals, the write position a pointer stepping by
  the bytes per pixel, the stream's seek written back before a refill and at the end. Same
  bytes in the same order, same reads and seeks; step 4's macro is folded into it, and the
  branch without the define is the original loop again.
- Proof: the temporary hash log of every decoded file (step 4) over the ten-level sweep: 4,116
  decodes identical to step 4's define-off log (the original decode) and its define-on log.
  Define-off build compiles. Suite of the modern build against `perf6_modern`: 5 identical
  (new reference `perf7_modern`).
- Measured (interleaved, three runs each; ms, the ten level loads after the boot load):

  | Build | `Load` sum | texel read | decode loop |
  |---|---|---|---|
  | HEAD | 3,131, 2,804, 2,849 | 424, 396, 392 | 235, 228, 221 |
  | change | 2,728, 2,731, 2,761 | 318, 314, 316 | 145, 142, 144 |

  The decode takes 36 % less, a level load about 8 ms less.

**Step 8: level load, texture storage allocated at once (tried 01.12.2026, dropped).** Same
sweep and machine, define on, temporary sub-chronos in the driver's texture loop; ms per ten
level loads, three runs: `Load` 3,457-3,884, `DrvTexture` 2,094-2,391, `glTexImage2D`
1,154-1,222 (19,097 calls, p50 47 us, p90 117 us, the longest 14 ms; the 1,000 longest 36 % of
the sum: a cost per call, not a few stalls), the bar refreshes 287-442 (107 calls, about 15 of
them refresh and flip, 15-38 ms each, the rest under 0.1 ms), the engine's texel read 393-454,
the conversion 149-173.
- Change: where the context has `GL_ARB_texture_storage` and GL's mip chain holds the
  engine's, `glTexStorage2D` allocated every level of a texture at once and `glTexSubImage2D`
  filled each level (same texels); otherwise the allocation per level as before. Taken by all
  4,103 textures of the sweep.
- Measured (interleaved, three runs each; ms, the ten level loads after the boot load):

  | Build | `Load` sum | `DrvTexture` sum | level uploads | storage |
  |---|---|---|---|---|
  | HEAD | 2,707, 2,653, 2,705 | 1,549, 1,545, 1,591 | 854, 849, 861 | - |
  | change | 2,650, 2,641, 2,717 | 1,539, 1,502, 1,554 | 677, 656, 645 | 184, 201, 193 |

  The uploads take 200 ms less and the allocation of the 4,103 textures 190 ms more: no gain
  on this driver (Intel UHD 620). The cost is per texture, not per level. Not committed.

**Step 9: level load, the loading image redrawn by rows (`GliGL3vf.dll/src/driver/ogl_drv.c`,
`render/ogl_draw.c`, done 01.12.2026).** Measured on the Linux machine (faster: Ryzen 7 5800X,
Radeon RX 9060 XT, Mesa, GNOME Wayland; profiler builds `build-linux-prof`, 1920x1080 mode), the
ten-level sweep as in steps 2-8, temporary chronos around the bar refresh
(`GLI_RefreshUiSurfaceIfVisible`: bitmap and flip) and around the driver's bitmap blit
(`GLI_DRV_vWrite16bBitmapToBackBuffer`); ms per ten level loads, define on, HEAD:
- `Load` 1,780-1,820. The bitmap blit 548-574 (45-47 calls: about 15 bar refreshes, the two
  presents of each loading image, the rest): 12 ms per call, of it the stretch 1, the
  allocation and widening about 3.5, the full-size `glTexImage2D` and the draw about 7.3. The
  flip 7 in all (0.1 ms each: the compositor does not block here; on the Intel laptop each flip
  waits for the display, step 3).
- Change (under the define): between two refreshes only the bar's rows of the stretched image
  change (31 of 1,080 rows; none for the second present of an image). The driver keeps the last
  two stretched 16-bit images, compares the new one with the one before row by row, widens only
  the rows that differ and sends them with `glTexSubImage2D` into the bitmap texture, which
  holds the rest already; the first image, a new size or a texture that holds something else
  (renderer opened again, the 32-bit blit) takes the whole path as before. The renderer records
  the size the bitmap texture holds (`GLI_fn_bDrawBitmapRows` refuses any other). The two
  buffers (4 MB each at 1920x1080) stay allocated after the first loading screen.
- Proof: a temporary read-back of the bitmap texture (`glGetTexImage`) after every row redraw of
  the sweep, against the whole new image widened: 52 redraws (27 of 31 rows, 14 of none, 11 of
  634-1,000 rows), all identical. Linux suite (`build-linux`, define on) against `base_linux`:
  5 identical. The Windows gate builds use the Direct3D 6 driver (the files are not in them);
  the profiler builds compile on MSVC with the define on and off without a warning.
- Measured (interleaved, three runs each; ms, the ten level loads after the boot load):

  | Build | `Load` sum | bitmap blit sum | blit p50 |
  |---|---|---|---|
  | HEAD | 1,789, 1,818, 1,780 | 559, 574, 548 | 11.9 |
  | change | 1,451, 1,474, 1,477 | 153, 157, 158 | 1.3 |

  A level load takes 19 % less here (about 33 ms). The flips now wait for the display more
  often (71-91 ms against 7: the bar refresh is no longer slower than the refresh rate).

**Next candidates (ranked).** Engine work is 0.35-0.55 ms per frame here, so on this machine
nothing left is large:
1. Sound mixer thread: measured above, no change needed.
2. Level load: steps 2-4, 6, 7 and 9 above. Left per level (step 8's runs, `Load` about 270 ms):
   `glTexImage2D` about 85 (a cost per texture on this driver: BGRA uploads, step 5, and storage
   at once, step 8, no faster), the engine's texel read 31, the bar refreshes 18-21 (about 15
   flips per load, each waiting for the display), the texture conversion 12; from step 3: the
   two presents of the loading image (30, display waits), the sound banks (20-38). The redraw
   of the whole loading image per refresh: step 9.
3. Engine CPU (static world send 0.15 ms, characters 0.08, AI 0.03-0.06): only float-identical
   changes (gates unchanged).

### Phase 4: make the codebase solid
- Clean warnings at a high level (`/W4`, `-Wall -Wextra`), static analysis, and AddressSanitizer
  runs of the regression sequence.
- Replace the remaining raw struct offsets and casts with typed fields.
- Document every assumption about endianness, pointer size and struct packing at the place it is
  made (`docs/PORTABILITY.md`). Phase 5 works from this list.
- **Order (user, 2026-11-24):** Phase 5 steps 1, 3, 4 and 5 ran ahead of this phase. Before more
  Phase 5 work, one task per session: a playtest, a wider regression (more levels, recorded
  input), then this phase, then closing Phase 2.
- **Wider regression (done, 2026-11-26).** `tools/regress.py suite EXE OUTDIR` runs the scenarios of
  `tools/regress/suite.txt` (level, frames, input script; the file says why each was chosen):
  `morb_00` (the first run, unchanged), `menu` (no level request: language and options screens,
  name entry, the new-game save, the level change into the Jail_10 intro), `ski_10` (walks into
  the exit portal: save prompt, level change from play into the hall of doors), `boat01`
  (damage, fire, enemies), `water_10` (lums, several enemies). `regress.py diff` takes two suite
  folders. The input scripts are written in the script format (`R2_REGRESS_RECORD` writes the same
  format from a real keyboard); each was checked against an empty script: the input changes the
  state from the first keys on (Learn_10 was dropped: its opening cutscene ignores input for
  ~1490 frames). New hashed fields: `world.nb` and `world.matrix`, the number and the global
  matrices of the dynamic world's actors (enemies, AI, scripted objects); every earlier field of
  Morb_00 unchanged against `modern_baseline.txt`.
  **Baselines** (`build/regress/base_<gate>/`, each recorded twice, both runs identical):
  `base_modern` (SDL, MSVC and ANSI builds give identical files), `base_clang`, `base_vc5`. The VC5
  reference now gets the same feature defines as the CMake builds (`--define` each of
  `RAYMAN2_NO_PROTECTION`, `RAYMAN2_LOCAL_UBIINI`, `RAYMAN2_WIDESCREEN`, `RAYMAN2_FAST_LOADING`,
  `RAYMAN2_FIX_BUGS`; out `build/ref_npf`): with only the first two, the widescreen 4:3 UI scales
  a menu actor (0.75) and Water_10's random index differs from its first frame. Since 08.12.2026
  every gate also builds with `RAYMAN2_HIGH_FRAMERATE` (CMake `R2_HIGH_FRAMERATE=ON`, VC5
  `--define`); it changes no hash with one draw per step.
  **Cross-target (measured):** VC5 and modern differ in `world.matrix` from the first frame (1 ulp
  in four menu actors after load: per-target arithmetic, Phase 2) and in `actor.matrix` from the
  level start. With gameplay the drift reaches other fields: `world.nb` (morb_00 frame 1206,
  ski_10 501, water_10 515), clang-cl and VC5 agreeing there against MSVC; ski_10 on clang-cl
  also `eng.prevlevel` (776). Every such difference comes after the matrices differ. So the gate
  is each target against its own baseline; `diff base_vc5 NEW --report actor.matrix --report
  world.matrix` is a report (menu and boat01 stay identical in every other field).
- **Automated regression (2026-11-30).** `tools/regress.py all EXE OUTDIR --base BASEDIR` runs
  everything unattended: the suite, then a sweep of every level of the install (70, 900 frames
  each, `play.txt` input), then the diff. The harness takes a level list (`R2_REGRESS_LEVEL=A,B,C`)
  and chains the levels in one launch (batches of 10, resumed after a crash or hang; outcome per
  level in `levels/status.txt`). Runs are headless: on Windows the game starts on a desktop of its
  own, so no window, mode change or focus reaches the user's screen. That works for every build,
  the VC5 reference and retail included. (Hiding the main window does not: the display driver
  shows it again, and a hidden Win32 window ends in 0xC000041D.) New hashed fields: `world.game`
  (standard game values of every actor: types, capabilities, hit points, custom bits, flags),
  `world.dsg` (designer variables of the scalar types, no pointers or arrays), `world.hp`,
  `drv.3d` (3D element sends). Fields only one file has do not gate, so the older baselines still
  compare. Every earlier field identical to the last suite run (`fix12`); `base_modern` predates
  the display-mode commits (7c9d744, BUGS #11/#12) and differs from frame 0 in `world.matrix` and
  `drv.2d`: re-record it. A level's start state includes `eng.prevlevel`, `eng.exitid` and the
  global designer variables left by the level before it in the chain: per-level files compare only
  between sweeps with the same level list and batch size (the defaults of `all`). Linux: still
  windowed.
  **Uncapped.** With the virtual clock the only real-time wait left was the driver's flip (vsync):
  the harness wraps `GLI_DRV_g_vFlipDeviceWithSyncro` and presents every Nth frame
  (`R2_REGRESS_PRESENT`, `--present N`, default 0 = never): a 10-level batch 158 s -> ~108 s
  (CPU-bound after that), the suite's menu scenario unchanged (~45 s). Measured: without a
  present every frame, plain sprite counts (`drv.2d`, first column) differed between two
  identical runs in 2 of 10 levels (Whale, Water_20, ...), every other field identical. Cause:
  sound plays in real time, and some sprite effects follow it. With sound off
  (`Sound_ON_OFF=OFF` in the sandbox's `DLL/Snd_Cpa.ini`, the default; `--sound` keeps it) two
  uncapped runs are identical, and no field except `drv.2d` in 3 Whale levels differs from a run
  with sound. So the gate needs runs with sound off; a sound-on run at 60 fps only matched itself
  because real time and the virtual clock moved together.
- **Warnings (inventory 2026-11-26; open).** Measured with extra build folders, configured as the
  gate builds plus `CMAKE_C_FLAGS` `/W4` (MSVC, with and without SDL) and clang-cl `/W4` (= `-Wall
  -Wextra`), every TU rebuilt; a site counts once per file, line and warning. Before: MSVC 882
  sites in 28 warnings, clang-cl 1714 in 35. Almost all are in upstream files; the fork's own
  files and lines had 24 (MSVC) and 80 (clang-cl). Dispositions:
  - **Fork code, fixed** (the commit after this inventory): the missing `fn_vOneTrame` prototype in
    `GAM/sdl_main.c`; the regression recorder wrote the frame number instead of the key code for
    the second and later keys held in one frame (`app/regress.c`; the suite's scripts are written by
    hand, so no baseline depended on it); `GLI/GLI_linkdrv.c` keeps its entry points as a generic
    `void (__cdecl *)(void)` and converts to `FARPROC` once, where it answers like
    `GetProcAddress` (42 calling-convention and 20 function-type casts in clang-cl).
  - **C runtime deprecations** (C4996, 318 of 320 sites: `strcpy`, `sprintf`, `fopen`, ...):
    `_CRT_SECURE_NO_WARNINGS` for both targets in `CMakeLists.txt`. The sources use the standard
    functions on every target; the `*_s` variants are Microsoft only. `GetVersionExA` (Win32 API
    deprecation, 2) stays reported. After this: MSVC 563, clang-cl 1426; no warning in a fork-only
    file.
  - **Declarations and types, to the decomp** (a request, as for the window handle): calls to
    undeclared functions (C4013 / `-Wimplicit-function-declaration`, 16), declarations inside
    function bodies (C4210, 96), argument and assignment types that differ from the declaration
    (C4133, C4047, C4024, C4057, C4113 and clang's pointer-type warnings, about 90; the pointers
    kept in `unsigned long` among them are 64-bit blockers), the two missing return values
    (`fn_uiEngineMainLoop`, `GLI_fn_lRequestNewDisplayMode`), and `%d` given a `long` (24, wrong
    where `long` is 64-bit; also a PORTABILITY item). Fixing them here would edit upstream files
    line by line (rule 2); upstream carries them once the decomp has them.
    Re-measured 26.11.2026 after upstream b102d4d (MSVC `/W4`, every TU rebuilt): 563 -> 549 sites;
    C4013 16 -> 1 (`GAM/Basic.c:494`, its declaration still missing: decomp order M12), C4716
    gone, C4715 stays (the decomp keeps `GLI_fn_lRequestNewDisplayMode` exact); C4210 96, C4133 26
    and the other type warnings unchanged (the request's next items).
  - **Possible defects (checked 2026-11-26, Phase 3 rules; BUGS.md "Checked").** Each against
    the retail asm and the original source: no retail bug. Original behaviour: `AGO/AGO.c` (the
    precedence makes `AGO_ulGetElderOne` always return -1, so a full particle table drops new
    particles; callers test for NULL), `HIE/HiePick.c` (`!a & 0x200`, a test that never fires).
    Defined: `IPT/IPT_Kwan.c` And/Or (bitwise on purpose; call order unspecified, result the
    same). Indentation only: `AI/cam_tool.c`, `SND/SND.c`. To the decomp request (items 5 and 6):
    `GAM/textfrmt.c` `p += f(++p)` (undefined in C; retail, MSVC and clang-cl all compute
    `(p + 1) + f`, other compilers need not: a port item) and the camera state enum
    (`AI/cam_base.c`, a placeholder enum with `#define`d states, same values as the original).
    Uninitialised reads: the leads outside the files of the 2026-11-23 pass are false positives
    (paired tests) or unreachable (mouse keywords: measured under cdb, never evaluated; the game
    has no mouse input). No code change, regression not affected.
  - **Protection leftovers:** unused variables whose only uses are fenced by
    `RAYMAN2_NO_PROTECTION` (most of C4101/C4189 in `MMG/SNA.c`, `MMG/MMG_init.c`, `AI/Function.c`,
    `AI/Procedure.c`, `GAM/GAM_engine.c`). They stay with the excluded code (Phase 2, decided 26.11.2026).
  - **Not changed** (style of the original code or of a matching decompilation; changing them
    would rewrite upstream files, rule 2): unused parameters (C4100, 155), narrowing assignments
    and truncating casts (C4244, C4310), initializers without every field or brace (clang 514 and
    195), `x = x` self-assignments (56, AI), unused constants and static functions, `#pragma
    optimize` arguments clang does not know (20), signed/unsigned comparisons, shadowed locals,
    function-pointer casts in the engine's own tables (SND, AI, GAM, about 100 in clang-cl).
    They stay listed; the build keeps its default warning level until the decomp's batch has
    landed, then the remaining set is decided again.
- **AddressSanitizer (done, 2026-11-26).** The regression suite under MSVC `/fsanitize=address`
  (build folder configured as the SDL gate build plus `CMAKE_C_FLAGS` `/fsanitize=address /Zi`,
  linker `/DEBUG /INCREMENTAL:NO`; the runtime DLL from the compiler's `bin/Hostx86/x86` on `PATH`;
  `ASAN_OPTIONS` `log_path` (quoted, the path has a colon), `windows_hook_rtl_allocators=true`,
  `detect_stack_use_after_return=1`). Two findings: an overlapping `memcpy` in the camera's
  history shifts (original engine source; BUGS.md #9, fixed) and the centre vector of
  `fn_vSendOneModuleToViewPort` kept in three locals (a decompilation difference; decomp
  request item 7). After both, every scenario ends without a report and equals `base_modern`. With
  the fix, SDL, MSVC, ANSI and VC5 equal their baselines; clang-cl changed as intended (its inlined
  copy ran from the end and corrupted one history entry per call), `base_clang` re-recorded (twice, identical) at 409d70b and
  now equal to `base_modern` in every field and scenario: the clang-cl drift described under "Wider
  regression" (`world.matrix` from frame 62, `world.nb`, `eng.prevlevel`) was this bug, not
  per-target arithmetic. VC5 against modern is unchanged (menu actors 1 ulp after load). Not covered: allocations inside the memory
  manager's heaps (one `malloc` per heap). Instrumenting them (poisoning in MMG) would be a fork
  change of its own; not planned.
  Rerun 26.11.2026 after the decomp's fix of the centre vector (upstream b102d4d, merged e31360d):
  no report in any scenario, all five equal `base_modern`.
- **Sound work consolidated (27.11.2026, after Sound items 11-15).**
  - **Gates rebased for `drv.2d`.** Every baseline predated the field (f2494b2). Each gate recorded
    again twice at a9232c2 (both runs identical), against its previous baseline identical in every
    field but `drv.2d` (absent before), in all five scenarios: `base_modern` (four builds, SDL,
    MSVC, ANSI and `build-sndlink`, identical to each other), `base_clang`, `base_noasm`,
    `base_vc5` (VC5 rebuilt: `tools/build_ref.py` outside a modern developer shell; inside one,
    VC5 failed with an internal compiler error). The old ones stay as `base_<gate>_pre2d`.
    `--report drv.2d` is no longer needed.
  - **Warnings, linked sound drivers.** `/W4` (MSVC) over the gate configuration plus
    `R2_SND_LINKED`, every TU rebuilt: 549 sites, as the inventory above. The fork's sound files
    (`SND/sdl_snd.c`, `SND/SND_file.c`, `sdl_sndwave.c`, `sndmix_pc.c`, `sndadpcm_mmx_pc.c`) give
    only C4100 in `sndmix_pc.c` (11: parameters of the `sndmix_pc.h` signatures the C branch
    does not read, as the asm); not changed.
  - **AddressSanitizer, linked sound drivers.** The suite under `/fsanitize=address` (setup as
    above) with `R2_SND_LINKED` (C mixer, C ADPCM, SDL output; the mixer's fixed values for reads
    outside the delay lines, DEVIATIONS 17, included): no report in any scenario, all five equal
    `base_modern`.
- **MTH target selection (done 2026-11-26).** The original engine
  chooses the MTH path in one header, `MTH/MTH_def.h` ("Detect Targets": `_MSC_VER` -> `VISUAL`
  -> `MTH_PC_DEV`, `U64` -> `MTH_U64_DEV`, `NITRO` -> `MTH_NITRO_DEV`, else `MTH_UNKOWN_DEV`; only
  `MTH_PC_DEV` sets `OPTIMIZED_FOR_PC_FLOATS_WITH_ASM`). The decompilation sets the same macros
  unconditionally in `MTH_flt.h` and `MTH3D.h`; asked of the decomp: `MTH_def.h` in the original's
  form (byte-neutral under VC5). The fork then adds its targets as a branch beside `MTH_PC_DEV`
  (asm only on 32-bit x86 MSVC / clang-cl, not `WIN64`).
  **Asm off, measured** (temporary build, `OPTIMIZED_FOR_PC_FLOATS_WITH_ASM` undefined, gate MSVC
  configuration): the C branch of `MTH3dopt.h` builds after two decompilation gaps are closed
  (asked of the decomp): a local copy of `MTH_M_bDifferentZeroOpt` in `AI/CAM_Tool.c` (not in the
  original) collides with the header's C form, and `MTH3D_M_fn_vMulMatrixMatrixWithoutBufferORG`
  (the C branch of the matrix product; the original defines it in `MTH/MTH_Debug.c`) has no
  definition. The suite runs, twice identical; against `base_modern` it differs as per-target
  arithmetic predicts: `world.matrix` from frame 0, `actor.matrix` from 63, and through the drift
  `world.nb` (Morb_00 frame 1206, Water_10 515) and `eng.prevlevel` (Ski_10 776); `boat01` and
  `menu` equal apart from the matrices. Its own baseline is recorded once the target block is in
  (`build/regress/noasm_a` is only the measurement).
  **Asm left after that** (outside the protection, task "close Phase 2", and the `USE_SDL`-fenced
  PC timer and window code): `MTH_fopt.h` table functions (`MTH_fn_fSquareRootOpt`, inverse,
  inverse square root): asm in the original's PC branch, C only in its `U64`/`NITRO` branches, so
  a non-x86 target needs a branch there (**open:** which condition; the original only knows "PC"
  = not `U64`/`NITRO`); local copies of MTH asm (`AI/Function.c` `AI_FUNC_fn_fSquareRootOpt`,
  `GLI/pc_light_pipeline.c` `GLI_pc_xFastSqrt`, `GAM/effect.c` `FP_M_vAddVectorASM`) and
  `GLI/Texture.c` `gli_ftol_truncate` (asked of the decomp: use the MTH forms);
  `AI/FuncRay2.c` `fn_p_stGetCPUCounter` (`rdtsc`, a debug AI function: needs a timer branch),
  `SND/SND.c` `SND_pc_fn_vProbeCpu` (CPUID/MMX, chooses the sound driver: sound task),
  `MMG/SNA.c` `SNA_fn_bFOpen` `__asm int 3` (bad open mode: needs a branch per target).
  **Done (26.11.2026):** the decomp added `MTH_def.h` in the original's form (upstream b102d4d,
  with the `CAM_Tool.c` copy removed and the MTH copies in `Function.c`, `pc_light_pipeline.c`,
  `effect.c` replaced by the MTH forms). The fork adds `MTH_C_DEV` beside `MTH_PC_DEV` (targets
  `WIN64`, `LINUX`, `OSX`, `PSP`, `WIIU`: `OPTIMIZED_FOR_PC_FLOATS` without the asm; Platform
  macros table) and `src/MTH/MTH_Debug.c` (the C branch's matrix product, body as the original).
  Measured: SDL, MSVC, ANSI, clang-cl and VC5 + define equal their baselines; a measurement build
  defining `WIN64` on x86 (`build-noasm`, `CMAKE_C_FLAGS` `/DWIN32 /D_WINDOWS /DWIN64`; since
  09.12.2026 `/DMTH_C_DEV`, as `WIN64` selects the x64 data paths too) takes the C
  branch, runs the suite twice identically, and is recorded as `base_noasm` (its own baseline;
  against `base_modern` it differs as measured above). `MTH_fopt.h`: done 28.11.2026 (Phase 5
  step 8, "MTH_fopt.h C branch"): the fork's targets do not join the `U64`/`NITRO` lists (their
  forms lack the three table functions PC code calls and give other values), the table functions
  get a `MTH_C_DEV` branch instead. Left: the other asm listed above.
- **Portability list (done, 2026-11-26).** `docs/PORTABILITY.md`: every pointer-size, `long`-size,
  packing and byte-order assumption with its sites. Pointer size measured (the SDL gate's
  translation units compiled again as x86-64 with clang-cl, syntax only, pointer diagnostics on,
  minus what x86 reports): 171 pointer-to-integer and 301 integer-to-pointer casts, 12 narrowings,
  79 layout asserts (retail offsets, correct guards: level blocks are 32-bit memory images). LP64
  not measurable without a Linux toolchain; its known sites are listed. Decisions it feeds: Phase 5
  "Open decisions" (64-bit data, big-endian, `long` on LP64). Handles in `long` in the original's
  interfaces (sound voices, AI values, MMG chain) are fork work later; `int` locals holding
  pointers are the decomp's (request "warnings", category 2).
- **Playtest (2026-11-24):** checklist in `docs/PLAYTEST.md` (start/exit, game and saves,
  options, focus, input devices, widescreen and loading screen; SDL and Win32 builds, both
  drivers). Findings go to BUGS.md, to this plan, or are logged as original behaviour. First
  round (24.11.2026, SDL build, OpenGL): focus changes and level transitions fine; HUD split in
  the hall of doors (Widescreen "Open"); **open:** loading a save slot loads the current progress
  or the 88 % slot whichever is chosen, one slot folder is empty (log 2).
- **Save slots (read from the code 24.11.2026; driven on retail and fork 26.11.2026: no difference).** The running game lives in
  `Data/SaveGame/HiddenSlot` (`General.sav` plus one file per level, written by `fn_bPlayerSaveGameAll` and
  `fn_bLevelSaveGameAll`; when the engine calls them is unchecked);
  the menu slots are `Data/SaveGame/SlotN`. Saving to a slot (`fn_bSaveGameInSlot`) deletes
  `SlotN` and copies `HiddenSlot` into it; without a `HiddenSlot` it reports success and copies
  nothing. Loading (`fn_bLoadGameFromSlot`) deletes `HiddenSlot` and copies `SlotN` into it; an
  empty `SlotN` leaves an empty `HiddenSlot`. The menu lists the slots sorted by the date of
  their `General.sav` (folder date when there is none) and maps the menu position to a slot
  number through that list. An empty slot folder (log 2: `Slot2`) is a slot never saved into.
  Not matching retail yet (decomp status): `GAM_PC_fn_ucSortSaveSlotsByDate`,
  `fn_bSaveGameInSlot`, `GAM_PC_fn_bCopyDirectoryTree`, `GAM_PC_fn_bDeleteDirectoryTree`,
  `GAM_PC_fn_ucGrowSaveSlotList`, `GAM_PC_fn_lEnsureDefaultSaveSlot`,
  `GAM_PC_fn_ulEraseSaveSlotDir`; the sort, for one, copies the score text of only one of the two
  slots it swaps. Whether retail does the same is unchecked, so log 2 may be original
  behaviour or a decomp difference. Next: compare these seven with retail (`tools/byte_match.py
  NAME --asm`; fixes belong to the decomp, so they arrive through upstream), then play one fixed
  sequence (new game, save, second game, save, load each from the menu and during play) on the
  retail exe and on the fork, with copies of `Data/SaveGame`.
  Seen 26.11.2026 (fork, regression `menu` scenario, stopped at the "game saved" message after a
  new game): a new `Slot3` folder exists and is empty, and there is no `HiddenSlot`.
  **Driven, 26.11.2026.** 21 scenarios played automatically on the retail exe and the SDL build
  (local tooling: menus driven by key presses at fixed seconds, only while the game window has
  the foreground; screenshots; afterwards the tree of `Data/SaveGame` and `Data/Options`: folders,
  files, sizes, hashes, dates). Fixtures from the reference install's saves, frozen once per run
  and copied fresh per scenario: as they are (Slot1 82.6 %, Slot2 an empty folder), no saves, no
  `HiddenSlot`, only `HiddenSlot`, slot dates set apart; and "after" another scenario (quit and
  restart). Scenarios: the load list (as is, dated, none, only `HiddenSlot`), new game (as is,
  none, no `HiddenSlot`), load each entry from the menu, save during play (into the used slot
  under another name, under the same name, into a free entry), restart after a new game, a save
  and an erase, load the newly saved slot, load during play, erase each entry (yes, no).
  **Result: every tree identical on retail and fork** (dates compared as order only; the
  screenshots agree, apart from the fork's widescreen layout). So the seven non-matching
  functions behave as retail in everything the menus reach, and the playtest findings are
  original behaviour:
  - the menu deletes `HiddenSlot` when it starts; a new game writes a 2-file `HiddenSlot`
    (`General.sav`, `Menu_0.sav`) and an **empty** new `SlotN` folder, filled only by the first
    save during play;
  - an empty slot folder lists as "9AA 00.0%" with the folder date (the name of the game that
    created it: the name entry's up key turns A into 9) and loading it starts a new game (intro);
  - the list is sorted newest first by `General.sav` date, folder date without one;
  - saving under the name the slot already has is refused ("... ist bereits in diesem
    Verzeichnis ..."); under another name it overwrites (Slot1 then dated now) or fills a new
    `SlotN`; the overwrite and erase questions default to "Nein";
  - checked in the retail asm as well: the sort's swap copies one score tail only one way, and
    the slot walk of `fn_bSaveGameInSlot` stops on the "new slot" flag set by the AI save
    procedure; both as in retail.
  Not driven by the script (identical on both, but the step did not happen): overwriting the
  empty Slot2 (the name entry keeps "9AA"), loading from the in-game menu (the list does not take
  the selection at the timings used), saving without a `HiddenSlot` (the menu always recreates
  it). The set reruns in about 35 minutes per exe; run it again after any save-code change (the
  saves port: Win32 file calls in `GAM_save_slot.c`, `SAI_Save.c`).
  **Rerun after the decomp rewrote the seven (upstream ce07441, 26.11.2026):** all 21 trees still
  identical to retail; regression unchanged on all gates.
- **Engine style review (30.11.2026; all 9 steps fixed the same day; step 9's second half after
  the decomp's `INO_pc_M_*` call-site names, upstream f2405b1).** Everything the fork adds or changes in C
  against upstream (126 files: 61 new, 65 upstream files touched; `tools/` excluded) checked
  against Rules 1, 2 and 5 and the platform glue: names, fencing, glue, comments and form,
  mergeability, deviation rows, public text. 14 findings:
  | Rule | Findings | Scope |
  |---|---|---|
  | Names | 3 | 96 file-static functions and globals with the module prefix instead of `fn_*` / `gs_*` / `C_*` (mostly the sound C branches and `app/regress.c`); 13 fork names with a platform or mode word (`SND_fn_*Ansi`, `AI_pc_fn_vSetProtectionActor`, `GLI_pc_C_lMaxDisplayModes`, ...); 1 file macro without module prefix (GL3 driver) |
  | Fencing | 2 | the "no x86 inline assembly" target list repeated at 4 sites and the "no ShellExecute" list at 4 (one in a fork file where `WIN32` belongs); 6 `#endif` without their condition |
  | Platform glue | 3 | `INO/sdl_ino.h` reaches the SDL backend by `#define` of 8 decomp names (the rename pattern); Win32 types in the C form of the no-protection level-file reads where `SNA_PC_tdhFile` exists; the rule's exception list (`HWND`, `GetTickCount`) is narrower than `LDR/Specif/u_types.h`, which follows the original's console types header |
  | Comments, form | 2 | 5 platform `#else` without `/* original Win32 */`; `E_ucDynamic` without comment (also in `GEO/GeoMem.h`) |
  | Mergeability | 1 | `GAM/GameEng.c` moves the `ReleaseSemaphore` declaration |
  | Deviations | 3 | no row for the C branches of targets without x86 asm outside MTH (`FuncRay2.c`, `SNA.c`, `pc_cputest.c`), for the `RAYMAN2_REGRESS` hooks, for the Dreamcast loading hooks (`Texture.c`, `Initeng.c`) |
  | Public text | 0 | |

  Compliant: every new file fenced whole with a named `#endif`; no `#define` of a Win32 API name;
  SDL only in backend files; stand-in functions keep the PC names; BUGS rows and `FIX` sites
  match one to one; DEVIATIONS rows 1-27 have comments at their sites; `//` only in the two sound
  C branches, as the sound driver sources write their headers.
  Order of fixes (one concern per commit, regression gates unchanged): (1) the `#endif`/`#else`
  forms; (2) file-static names in fork files; (3) the same in the sound C branches; (4) fork names
  in upstream files; (5) `SND_fn_*Ansi` to the module's `SND_fn_*Snd` form (the GL3 file macros `M_*` are no
  finding: the original's `.c` files write file-local macros that way, see Backend library);
  (6) "no x86 inline assembly" as the original engine does it: no group macro, `MTH_C_DEV` sets one
  `NO_ASSEMBLY_IN_<MOD>` per module beside the original's `NO_ASSEMBLY_IN_GLI` and each site
  tests its module's (decided 30.11.2026; platform macros table); (7) level-file types, `GameEng.c` declaration back in place; (8) the missing DEVIATIONS
  rows and the exception list; (9) the four neutral-named INO calls go to stand-in functions of the same name in
  `INO/sdl_ino.c`; the four DirectInput-named ones take neutral `INO_pc_M_*` call-site names
  (from the decomp), then the SDL branch. Steps touching the frame-rate work's files wait until it lands.
### Phase 5 (later): platform layer and ports
The engine already has seams at the right places: the renderer function table (`GLI_DRV`), input
devices (`INO`), the sound driver interface (`SND`), files (`FIL`) and timers (`TMR`). The platform
layer puts backends behind those seams instead of adding a new layer on top, which keeps the
engine structure intact.

**Inventory (2026-11-24).** The game modules (AI, COL, DNM, MEC, GEO, HIE, IPT, POS, PRT, SCT,
MTH, ...) make no Win32 calls. The platform code sits in seven places:

| Area | Where | Win32 use |
|---|---|---|
| Window, message loop, threads | `GAM/pc_winmain.c`, its API in `GAM/GAM_pc.h` | window and message loop; the engine runs in a thread of its own (`GAM_PC_fn_vCreateEngineThread`), driven by five named events; a draw semaphore |
| Draw lock | `GLD.c`, `Texture.c`, `ui_state.c`, `GAM_GameEng.c`, `Basic.c`, `ToolCam.c` | `WaitForSingleObject`/`ReleaseSemaphore` on the draw semaphore, which the renderer driver also gets (`"DrawSem"`) |
| Renderer binding | `GLI/Init_Gli.c` (`GLI_fnl_InitDll`) | `LoadLibraryA` + 43 `GetProcAddress`; about 25 callbacks and 8 data blocks the other way (`SetCommonFct`/`SetCommonData`) |
| Input | `INO/INO.c` | DirectInput, already split per device type (`INO_PC_ReadKeyboard`, `_ReadMouse`, `_ReadJoystick*`) |
| Sound | `SND/SND.c`, `SndThrd.c`, `sndseq.c`, `sndfile.c` | driver DLLs, threads, mutexes (see Sound) |
| Files | `MMG/SNA*.c`, `SND/sndfile.c` | `CreateFileA`/`ReadFile` directly; `FIL` already uses the C runtime |
| Small helpers | `TMR`, `GLI/cpu_timer.c`, `GLI/timer_sub2.c`, `RND`, `MMG` allocators, ini reads | performance counter, `timeGetTime`/`GetTickCount`, `GlobalAlloc`, critical sections, 26 `GetPrivateProfileStringA` calls |

**Original engine structure.** The PC renderer DLL boundary and the engine thread are PC-only:
the console targets (`U64`, `NITRO`) link GLI statically, with the platform files beside the
common ones, and call `fn_uiEngineMainLoop` directly instead of from a thread.

**Console renderers in the original engine (read 27.11.2026).** The N64 code exists only as the
`U64` branches of the files the DS port uses; both come from one reading:
- No driver layer on a console: GLI's and GLD's public functions themselves
  (`GLI_xSendObjectToViewportWithLights`, `GLI_xSendListToViewport`, `GLD_bFlipDevice`,
  `GLD_bRequestWriteToViewport`, ...) are implemented in `GLI/Specif/` and `GLD/Specif/`; the
  project's file list picks them. Only the PC splits GLI into the engine part and `GLI_DRV`
  driver DLLs.
- Hardware transform and lighting: a matrix per object goes to the GPU (N64 `gSPMatrix`, DS
  `G3_LoadMtx44` + `G3_Scale`), up to 7 (N64) / 4 (DS) lights. The PC transforms, lights and clips
  on the CPU and hands the driver screen-space vertices.
- Geometry converted offline into GPU command lists, a console element type
  (`GEO_C_xElementU64IndexedTriangles` = 128: an N64 display list, or a DS GX command list sent by
  DMA); textures in native formats (N64 4/8/16 bit with palettes, DS `PLTT16`, `A5I3`/`A3I5`),
  streamed by a cache (`GLI/Specif/cache.c`: a preload list per level, the rest fetched on first
  use, DS uploads to VRAM queued for the vertical blank).
- One file for both consoles, platform branches inline at each site (`#if defined(NITRO)` ...
  `#elif defined(U64)` ... `#endif // NITRO / U64`), a whole function per platform where the
  signatures part (the N64 functions pass and return their display-list pointer); never a copy
  per platform. Names stay across platforms (the DS keeps `..U64..` names); a platform word only
  where the value is that platform's (`p_stDSGfxList`). Unfinished DS branches are
  `#pragma message("TBD")`: the `U64` branch is the complete reference.
- Frame: GLD's flip / clear / write calls reach three hooks (`fn_vInitList`, `fn_vReInitList`,
  `fn_vDrawList`, `GLD/Specif/rcptask.c`): N64 closes its double-buffered display lists and
  starts the graphics task; DS swaps (`G3_SwapBuffers`), waits for the blank, uploads textures and
  fog. One thread, no draw lock.
What follows for the fork: desktops keep the PC form (engine GLI + `GLI_DRV` modules, the GL
drivers); the shared Direct3D 6 files with one branch per renderer (`GLI_DRV_M_*`) follow the
consoles' one-file-many-branches rule. Consoles: open decision "Console renderers" below.

**The `GLI_DRV` interface** stays the renderer interface. What a new driver has to cope with:
- the driver reads the engine's `GLI_tdstInternalGlobalValuesFor3dEngine` through the exe's own
  declaration (`GLI/GLI_BigGlobals.h`, typed since decomp order M11/M15, private 958f919; step 2);
  a few structures it reads are still named offsets (step 2);
- four entry points take an `HWND` (`xInitDriver`, `bPrepareForGliWindowed`,
  `vPrepareForGliFullScreen`, `vActivateGli`). Decided 25.11.2026, as the original engine: the
  type stays `HWND` on every target, no new handle type. The original's console builds declare
  `HWND` themselves (`typedef int HWND;` in a console types header under `NITRO` / `U64`); a
  non-Windows target of the fork declares it pointer-sized in its types header, and
  `GAM/sdl_main.c` puts SDL's window in it there (on Windows the window's real `HWND`). GLD's window
  is `HWND` end to end since the decomp's e4d0867 (merge 2a88a7f: `GLD_tdstDeviceAttributes` as
  the original's, `HWND` in `GLD_bSetFullScreenModeForDevice` and the driver calls;
  `sdl_main.c`'s copies follow). `GAM_PC_fn_vGetAppContext` (`pc_winmain.c`) hands instance,
  window and mutex out as `unsigned long`; under `WIDE_POINTERS` as pointers (the sound init
  struct's members, 8 bytes on WIN64);
- DirectDraw-shaped parts carry over: `bLockDevice` is bound but never called by the exe; display
  mode enumeration, windowed-mode variants and texture pixel-format negotiation (565/4444/1555
  callbacks) map to GL, GX2 and GU;
- on PC the window thread renders too (the pause / fullscreen re-entry path), which a GL context,
  bound to one thread, does not allow. Non-Win32 targets therefore run the engine loop on the main
  thread, as the consoles do; the engine events and the draw lock then have nothing to guard.

**Steps.** Finished steps keep one entry; their measurements are in the commit messages.
1. **Done: linked-in renderer drivers** (23fd887; `USE_GLI_DX6`, CMake `R2_GLI_DX6`, on;
   DEVIATIONS 13). The Direct3D 6 driver from `GliDX6vf.dll/` is built into the exe and answers
   `GLI_fnl_InitDll`'s by-name binding from a table (`GLI/GLI_linkdrv.c`); any other driver is
   still loaded from the DLL folder, chosen by `GLI_DllFile` as before. Consoles use the same
   table without DLLs. On Windows 10 native DirectDraw lists the 16-bpp modes only under the
   `DWM8And16BitMitigation` compatibility layer, for the retail driver as for the linked-in one.
2. **Done, mostly: typed fields** (decomp orders M11/M15, private 958f919, merged since).
   The Direct3D 6 driver includes `GLI/GLI_BigGlobals.h` and reads
   `GLI_tdstInternalGlobalValuesFor3dEngine` typed (`GLI_g_GliBigGlobals`, the sprite and list
   sends, the clip files); one declaration for exe and driver, byte-neutral in the exe (the
   driver: one 2-byte register-order flip in `GLI_PL_CulledVertexCheck`). A header split
   (`POS/PosPubSt.h`, `GEO/color.h`) was measured and dropped: any new file in `POS/POS_types.h`'s
   include set changes VC5 code generation in its includers. Still named offsets, with no type in
   the driver: camera `xNear` (`GLI_CAMERA_XNEAR_OFFSET` +0x6c; including `GLI/Camera.h` flips three
   driver functions), GEO object vertex count (`GLI_GEOOBJ_NB_POINTS_OFFSET` +0x2c), the Z-list
   block and node layouts (`p_TheZListe`: +0x4008, +0x10010, +0x10014, node +0x04..+0x14), texture
   fields (+0x14, +0x20/24/28, +0x45), the bit masks `GLI_CTX_FLAGS*` / `CTX_DRAW_MASK_ZTEST_BIT`.
   Known type conflict: `xWaterPlaneDistance` is `long` in the exe's declaration (the exe stores
   only 0/1), the driver reads it as the float plane constant (cast at the site). A new driver
   reads these through the same declaration and the same named offsets until they get types.
   `docs/PORTABILITY.md` holds the layout asserts.
3. **Done: C runtime branches** (cfe971f, d6db94b, d16feaf) beside the Win32 code, selected by
   `FILE_MODE_C_WIN95` (set in `SND/snddef.h` as in the original engine) and forced on Windows by
   `RAYMAN2_C_RUNTIME` (CMake `R2_C_RUNTIME`, off): level data files (`MMG/SNA_file.c`), ini files
   (`FIL/FIL_ini.c`; differential test against the Win32 functions: same results and bytes except
   deleting an indented key, which the engine never does), MMG system memory (`CPA_MALLOC`/
   `CPA_FREE`). Since the platform glue each module header carries the branch.
   **Not in this step:** `sndfile`'s file functions stay Win32: the retail sound DLLs look them up
   by name and use their handles (two also call `ReadFile` on them), so they change with the own
   sound drivers (Sound, below).
4. A second platform file beside `pc_winmain.c`, same `GAM_pc.h` API: window and events, engine
   loop on the main thread; timers, tick counts and locks through the same backend.

   **Inventory (2026-11-24).** Two threads on PC. The *window thread* (`GAM_PC_fn_WinMain`):
   ubi.ini bootstrap, single-instance mutex `RAYMAN2EXE`, desktop depth probe (GDI), the draw
   semaphore and five named events, `MMG_fn_vInit`, `fn_vInitEngineWhenInitApplication`, window
   class `Rayman2` + window (320x200 client, caption, resizable frame), `Erm_fn_vSetWndHdl4Request`,
   `fn_bCreateMainDisplayScreen` (GLD device and viewport on the HWND), screensaver off, engine
   thread started; it spins until the engine thread has opened the events (`GAM_g_ulQuitFlag`),
   hides the cursor and runs the message loop until `WM_QUIT`, then waits for `ISDEADEVT`,
   terminates the thread and releases device, viewport and the MMG table. The *engine thread*
   runs `fn_uiEngineMainLoop`, which ends in `GAM_PC_fn_vEngineThreadExit` (posts `WM_QUIT`, sets
   `ISDEADEVT`, sleeps forever).

   The per-frame wait point is `GAM_PC_fn_vOneTrameWithPauseHandshake`, before every `fn_vOneTrame` (and the regression
   hook): when neither `EXEFRAMEEVT` nor `EXITEVT` is set, it sets `ISPAUSEDEVT`, puts the engine in
   pause and blocks in `GAM_PC_fn_vWaitForEitherEngineEvent`. `GAM_PC_fn_bExitEventOrEndOfGame`/`GAM_PC_fn_bExitEventOrEndOfOneStep` (end of
   game / end of step) poll `EXITEVT`. `MSGBOX` is created and never used; `RAYMAN2EXE` is never
   released.

   | Window-thread work | Trigger | SDL main-thread loop |
   |---|---|---|
   | Focus loss: `GAM_PC_fn_vEnterPauseOnDeactivate` (debounce 2 s / 30 s at level init, engine paused at its next frame, title "pause", sound driver released; from fullscreen `GAM_PC_fn_vDispatchWmActivate` swaps the device mode and minimizes) | `WM_ACTIVATEAPP` off, `WM_CANCELMODE`, `SC_MINIMIZE`, caption clicks while windowed | needed: window focus-lost event, SDL title / minimize / restore |
   | Focus return: `GAM_PC_fn_vRestoreEngineOnActivate` (fullscreen back, title, sound restored, engine resumed) | `WM_ACTIVATEAPP` on | needed: focus-gained event |
   | Display mode change from the options menu: `GLI_fn_lRequestNewDisplayMode` posts `WM_USER 0x25`, `GAM_PC_fn_vResumeAfterFocusReturn` pauses the engine, applies the mode under the draw lock, resumes | engine thread request | needed: a request flag served at the wait point, between frames (nothing to pause) |
   | Error message box: `Erm_fn_iMessageBox` sends `WM_USER 0x24` (cursor shown, pause, `MessageBoxA`) | engine thread request | ERM's own no-window path (`MessageBox(NULL, ...)`) on the main thread |
   | `WM_USER 0x21` (title text) and `0x22` (activate) | nobody posts them | not needed |
   | Close: `WM_CLOSE`/`SC_CLOSE` -> `WM_DESTROY` -> `GAM_PC_fn_vSignalEngineAndPostQuit` (sound released, `EXITEVT`) | user | needed: quit / close-requested event |
   | Alt+Enter (`WM_SYSKEYDOWN` `VK_RETURN`): input entries reset, so the key does not reach the game | user | needed: key event with Alt |
   | Alt, `SC_KEYMENU`, screensaver / monitor power swallowed; screensaver off for the run | user, system | SDL does it (keeps `SC_KEYMENU` from the menu loop, screensaver off while video is up) |
   | Power suspend / resume: engine thread suspended under the draw lock, sound paused | `WM_POWERBROADCAST` | not needed: one thread, the system suspends the process |
   | Minimum track size (`WM_GETMINMAXINFO`), `WM_MOVE`/`WM_SIZE` swallowed during play | system | not carried over (window chrome only) |
   | Draw semaphore around viewport/camera changes and flips (`GLD.c`, `Basic.c`, `GAM_GameEng.c`, `ToolCam.c`, the progress screen in `Texture.c`/`ui_state.c`); `"DrawSem"` given to the driver | both threads | nothing to guard: no draw lock (`GAM/GAM_PC_DrawLock.h` empty under `USE_SDL`), `fn_hGetDrawSemaphore` gives NULL as on the original's consoles. Neither the Direct3D 6 driver nor GOG's `GliOGLvf.dll` waits on, releases or closes `"DrawSem"` (no wait or semaphore function in either binary; both start with it NULL), so they get NULL |

   Outside `pc_winmain.c` the API is used by: `GAM_engine.c` (`fn_hGetDrawSemaphore`,
   `GAM_PC_fn_vGetAppContext` for the sound init), `GAM_init.c` (`GAM_PC_fn_hGetAppInstance` for
   input), `Init_Gli.c` (`"DrawSem"`; `GLI_FatalExitOrSleep` sets `ISDEADEVT` and sleeps when an
   engine thread exists, else exits), `Init_Gli_helpers.c` (`GAM_PC_fn_vPostResumeAfterFocus`),
   `INO.c` (`g_hInstance`), `ERM` (`WM_USER` message box), `main.c` (`WinMain`).

   **File split.** The decompiled `pc_winmain.c` also holds engine code that the original keeps
   in common files (`fn_vOneTrame`, `fn_uiEngineMainLoop`, `fn_bCreateMainDisplayScreen`, the fix
   camera and viewports). That code stays shared; only the Win32 functions (window, message loop,
   thread, events, focus) are fenced `#ifndef USE_SDL`, and `GAM/sdl_main.c` gives the same
   functions for the SDL loop. SDL pumps nothing while a level loads (Windows marks a window
   "not responding" after 5 s without messages); the largest levels load in 0.4 to 1.1 s, so no
   pump during loads. Revisit if a target loads much slower (consoles, cold media).

   Done (each measured in its commit):
   - **SDL window, events and main-thread loop** (0a68c74; `GAM/sdl_main.c`, CMake `R2_USE_SDL`,
     DEVIATIONS 14). On Windows the SDL window's HWND goes to the GLI driver, DirectInput and the
     sound driver unchanged.
   - **Timers** (efd0b39; `TMR/sdl_timer.c`, DEVIATIONS 15): `fn_vTimerGetCounter`,
     `fn_ulTimerTickPerSecond`, `fn_ulTimerEventTickPerSecond` as the original console timer code
     gives them; channel 0 milliseconds, 1 and 2 SDL's performance counter. The engine creates
     only channel-1 timers and the Direct3D 6 driver reads channel 1; channel 2 (the time stamp
     counter, its rate measured by a one-second busy wait at init) is read by nothing in the exe
     (GOG's `GliOGLvf.dll` unchecked). Its calibration keeps the low 32 bits of the delta, which
     wraps above about 4.29 GHz; no effect while nothing reads it. `GetTickCount` is the system's
     on `WIN32`, `TMR/sdl_timer.c`'s elsewhere (edf95ba).
   - **MMG lock** (e8bae53, glue f628850): `TypeCriticalSection` is an SDL mutex, reentrant as the
     critical section. `SND/SndThrd.c` keeps its own Win32 one (Sound).
   - **Draw lock** (3c22ed4, replaced by f12d3b2): none with one engine thread (platform glue).
   - **Window hidden until the device exists** (e1fac45, user decision): no 320x200 window while
     the driver starts.
   - **Focus return to fullscreen** (3ed919f). The decompiled names on the activation path are
     inverted: on loss `GAM_PC_fn_vHandleActivateEnterFullScreen` -> `GLD_bSwapDeviceMode` ->
     `vActivateGli(hWnd, 0)`; on return `GAM_PC_fn_vHandleActivateExitToWindowed` ->
     `GLD_bSwapToWindowedMode` -> `vActivateGli(hWnd, 1)`. GOG's OpenGL driver makes the window a
     popup itself (`SetWindowLongA`); SDL 3.4 puts its own style back whenever the window leaves
     the minimized state, so on focus loss SDL is told whether the driver left the window without
     a caption (`SDL_SetWindowBordered`).
   - Still Win32 in the SDL build outside SND (open for Linux): `Sleep` on the engine-thread path
     of `Init_Gli.c` and the rows of the platform glue inventory below.

   **Focus test with the Direct3D 6 driver (2026-11-24; dec93b9, d752d75).** Original retail exe,
   VC5 + define and the MSVC Win32 build behave alike on this system (16 bpp under
   `DWM8And16BitMitigation`): on focus return the window stays white with the pause title and
   ignores `WM_CLOSE`. Cause: a deadlock. The driver took DirectDraw's exclusive mode on the
   engine thread (`xInitDriver` -> `SetCooperativeLevel`), `vActivateGli(hWnd, 0)` on loss only
   sets a flag, so the engine thread still holds `__DDrawExclMode__` while paused; the window
   thread restoring the window waits for that mutex, the engine thread for the window thread.
   The SDL build (one thread) returns and plays. Not fixed (it would change the original
   threading). Open: a `docs/BUGS.md` entry with a fix (release exclusive mode on the engine
   thread before it pauses) only if the user wants the Win32 path usable on this system.
5. **Done: `INO` backend through SDL** (b8b0278; `INO/sdl_ino.c`, `INO/sdl_ino.h`, DEVIATIONS 16).
   The device layer of `INO/INO.c` stays shared; its DirectInput parts are fenced `#ifndef
   USE_SDL` and `sdl_ino.h` maps their names to the SDL functions. Keyboard through a `DIK_` -> SDL
   scancode table (AZERTY found as on PC), mouse (relative motion, wheel, four buttons), one
   joystick device (pad port) per SDL gamepad present at init, at least one, taking gamepads
  plugged in later or again (hotplug, 09.12.2026, play-tested by the user), laid out as DirectInput shows an XInput
   gamepad; no input without keyboard focus, as DirectInput's foreground mode. Not tested: mouse
   (enabled only by a data command). Gamepads tested 01.12.2026 (Xbox pad): default layout,
   triggers and d-pad below ("Default gamepad layout").
6. OpenGL driver behind `GLI_DRV`, specified by the Direct3D 6 driver, compared by screenshots on
   Windows first. Plan below ("OpenGL driver"), sub-steps 6a-6f.
7. Sound (below) at any point, independently.
8. Linux (compiler, asm C branches from Phase 4, calling-convention macros, case-sensitive data
   paths); `WIN64` (pointer-carrying level data widened at load); the consoles (GX2 and GU drivers
   linked in, big-endian data, memory). macOS (`OSX`) is in scope but postponed until after these.
   **Linux decided 27.11.2026 (user):** toolchain WSL2 + Ubuntu; first target i686 (`-m32`, ILP32:
   pointers and `long` 32-bit as on Windows x86, so the level data loads unchanged); x86_64 waits
   for the "64-bit data" decision. Case-sensitive data paths: measured on the real data first.
   **Inventory 27.11.2026** (SDL gate config, x86, preprocessed with its defines, system headers
   excluded; a gcc pass on Linux completes it):
   - Win32 calls left in the SDL objects: saves (`GAM_save_slot`: `CopyFileA`, `DeleteFileA`,
     `Find*FileA`, `RemoveDirectoryA`, `Get/SetCurrentDirectoryA`; `SAI_Save`: `DeleteFileA`), the
     driver loaders (`GLI_linkdrv`: `LoadLibraryA`, `GetProcAddress`, `GetModuleHandleA`; `SND`: the
     same plus `FreeLibrary`, `GetModuleFileNameA`), `ShellExecuteA` (`Procedure`), `GetTickCount`
     (`GLI_fastload`, `RND`), `sdl_main` (`CreateMutexA`, `GetWindowLongA`, `SetErrorMode`),
     `regress` (`ExitProcess`, `GetEnvironmentVariableA`).
   - MSVC syntax reaching the compiler: `__cdecl` 5077 lines in 371 files, `__stdcall` 579 in 49
     (SND, the GliDX6vf headers, `dinput_dx6.h`), `__declspec` 79 in 37 (GliDX6vf exports),
     `__fastcall` 8 (`MTH_fopt.h`, `pc_light_pipeline.c`), `__int64`/`i64` 24 in 10; `__asm`: the MTH
     asm (C branch under `LINUX`) plus four unfenced blocks, `AI/FuncRay2.c:474`, `GLI/Texture.c:39`
     (FPU control word), `MMG/SNA.c:173` (`int 3`), `SND/SND.c:2486`; C runtime names `_stricmp` 30,
     `_chdir` 6, `_access` 4, `_itoa`, `_strupr`, `_mkdir`, `_getcwd`, `_snprintf`, `_strnicmp`.
     `windows.h` is included by 35 compiled files.
   Order, one per session: gcc `-m32` compile-only pass; calling-convention form and the per-target
   types header; CMake Linux branch; GL driver loader through SDL (6f); case measurement on the
   data; a Linux regression runner, gated on its own baseline.
   **gcc `-m32` compile-only pass, done 28.11.2026** (WSL2 Ubuntu 26.04.1, gcc 15.2, `-std=gnu17`;
   SDL3 3.4.2 for i386 comes from the Ubuntu archive, `libsdl3-dev:i386`, no source build needed;
   `tools/local/linux_check.py`, run in WSL). Files: the SDL gate's 234 exe files with `LINUX`
   instead of `WIN32`, `USE_GLI_DX6` dropped and `R2_SND_LINKED`'s defines, plus the 11 linked
   sound-driver files and the Linux renderer, the GliGL3 module as `GliGL3vf.dll/CMakeLists.txt`
   lists it (its 4 `ogl_*.c` files and the 50 shared GliDX6vf files, `USE_GLI_GL USE_SDL`).
   - As the sources are: 216 of 234 exe files fail, 2.629 error sites; 2.108 of them on a line with
     `__cdecl` (gcc on Linux has no such keyword: `(__cdecl *)` function-pointer types in the AI
     tables, `AI_types.h` alone 441), 30 `windows.h` includes stop their file (fatal); both sound
     drivers stop at `#include "SND\snddef.h"` (backslash: `SNDinc.h`; also `SND\sndhandl.h`), 53 of
     the 54 GliGL3 files at `windows.h` (`GliDX6vf.h`, `GliDX6vf_State.h`).
   - With the MSVC keywords empty, empty SDK headers and backslash forwarders (measurement only):
     105 exe files still fail, 341 sites, nearly all Win32 types (`DWORD` 59, `LONG` 34, `HWND` 31,
     `HINSTANCE` 23, `HANDLE` 21, `BOOL` 17, `LARGE_INTEGER`, `HRESULT`, `HMODULE`, `RECT`, ... and
     `INVALID_HANDLE_VALUE`, `MAX_PATH`, `FALSE`/`TRUE`) in the files the inventory names (saves,
     loaders, `GLD`, `Init_Gli`, `TMR`, `SNA`, `MMG`, `sdl_main`, `regress`, `dinput_dx6.h` 40,
     `GAM_pc.h` 23). Besides them: **`MTH/MTH_fopt.h` (via `MTH_flt.h`, every TU)**: its 14 asm
     helpers are fenced only by `U64 || NITRO`, so under `LINUX` they reach gcc and swallow the rest
     of each file (needs the `MTH_C_DEV` fence; skipped by its guard for this measurement); the
     unfenced asm `AI/FuncRay2.c:474`, `GLI/Texture.c:39`, `MMG/SNA.c:173` (`SND/SND.c:2486` is
     fenced now); `ui64` literals (`GLI/Texture.c` 13, `app/regress.c` 4, `RasterDefaults.c`,
     `Procedure.c`); MSVC CRT forms `struct _stat` (`FIL/File.c`), `_findfirst`/`_A_SUBDIR`/
     `_A_RDONLY`/`_S_IREAD`/`_S_IWRITE` (`GAM_save_slot.c`); `tlhelp32.h` (`MMG_init.c`),
     `intrin.h` (`SNA.c`). Implicit (undeclared) calls: the inventory's Win32 list and CRT names
     (`_stricmp` 10 files, `_access`, `_chdir`, `_itoa`, `_mkdir`, `_getcwd`, `_snprintf`,
     `_strnicmp`, `_strupr`, `_open`/`_close`/`_filelength`/`_unlink`/`_chmod`/`_rmdir`, `alloca`).
   - Sound drivers, past the backslash: Win32 types (`HWND`, `HANDLE`, `BOOL`, `HMODULE`,
     `INVALID_HANDLE_VALUE`) and one real C error: `snd_pc.h` names `struct _SND_pc_tdstVirtualVoice`
     first in prototypes (prototype scope; MSVC and clang-cl's MS mode take it as file scope), so
     the 8 definitions in `sndvirt.c` conflict (needs a forward declaration before the prototypes).
   - GliGL3: 169 sites, all Win32 / Direct3D 6 types the shared headers and `ogl_dev.c` /
     `ogl_drv.c` name (`LONG` 50, `DWORD` 19, `HWND` 15, `BOOL` 10, `RECT`, `HRESULT`, `GUID`,
     `WORD`) and their cascades, the 6f types header's job.
   - The same pass with clang 21 (`--clang`, `--clang-ms`): plain clang on i386 takes `__cdecl` /
     `__stdcall` (2 sites left, `GLI/timer_sub2.h` and its `__int64`); left are the `windows.h`
     includes, `__int64` (`SAI_types.h`, `GLI/Object.c`), the asm (`MTH_fopt.h` 14,
     `FuncRay2.c:474`). With `-fms-extensions`: as the sources are, only the 30 `windows.h`
     includes and the two backslash includes stop files; the MSVC keywords, `__int64`, `ui64` and
     every `__asm { }` block parse (syntax only; not assembled or run). Past the headers it leaves
     the same rest as gcc minus the asm and `ui64`: Win32 types, the CRT forms, `snd_pc.h`. It
     does not change the plan: the MTH asm is decided C on every target but 32-bit Windows (Platform
     macros, `MTH_C_DEV`), x86_64 and arm64 can take no x86 asm, and `-fms-extensions` would let
     MSVC-only forms into the Linux build unnoticed. gcc stays the strict check; clang without
     `-fms-extensions` the second compiler.
   - Fences, checked with `gcc -E -dM` per group: the exe and GliGL3 get `MTH_C_DEV` and
     `OPTIMIZED_FOR_PC_FLOATS` (no `..._WITH_ASM`), no `FILE_MODE_C_WIN95`, no `WIN32`/`_MSC_VER`;
     the macro set is what a Linux build would define (no fence was left off). The sources' fences
     are not yet Linux-complete: the original SND fences test "not a console" for Windows, so they
     hold on Linux too: `SND/SND.h` includes `windows.h` unconditionally, `SND/snddef.h` (exe and
     driver copies) includes it and sets `SND_CALL WINAPI` under `!GAMECONSOLE || WIN95 || WIN32`,
     and the drivers' `snddef.h` sets `FILE_MODE_C_WIN95` under `!GAMECONSOLE || GENERIC` (the
     exe's copy has the fork's `!USE_SDL && !RAYMAN2_C_RUNTIME` fence, the driver copy not, so the
     drivers take the Win32 file branch, `HANDLE tdhSndFile`). Every other platform test in the
     trees (`WIN32` 19, `_MSC_VER` 6, `LINUX`/`OSX`/`WIN64`, `USE_SDL` 45) is already in the
     platform form.
   - Include case: every header path as spelled matches the case on disk (0 mismatches; checked
     against the directory listings, since `/mnt/c` itself is case-insensitive).
   Result for the next step: the calling-convention form (`__cdecl`/`__stdcall`/`__fastcall`/
   `__declspec` as macros per target) and the per-target types header cover all but the list
   above; that list (MTH_fopt.h fence, three asm blocks, `ui64`, the CRT forms, two SDK headers,
   the backslash includes, the `snd_pc.h` forward declaration, the SND `windows.h` / `SND_CALL` /
   driver `FILE_MODE_C_WIN95` fences) is the rest of the compile-only work.
   **Calling-convention form and target types header, done 28.11.2026.** Mirrors the original
   engine structure (decided 28.11.2026, user: exactly as the original, serving every target to
   come). The original's console projects include a prefix file first in every file (the target's
   configuration header, then its system headers, `Nitro_Precomp.h`); the shared files reach the
   per-target switch `cpa_std.h` through their own includes (`ERM/CpaError.h`, under a console
   fence), whose console branch brings `u_define.h` (calling-convention keywords defined empty under
   `#ifndef`) and `u_types.h` (the Windows names the engine keeps, one branch per target). Fork:
   - `Rayman2.exe/include/cpa_std.h`: the original's switch with a `LINUX` branch beside the console
     and PC branches: `TMR/Specif/u_define.h`, `LDR/Specif/u_types.h`, then the C headers as on PC.
     The original's text and its console include in `ERM/CpaError.h` come from the decomp (order
     M39, private d055f23f, merged 930a213); the fork adds the `LINUX` branch here and `LINUX` to
     `CpaError.h`'s console fence. After that merge (the decomp's file layout step: 222 exe files)
     pass 1 is 194 failing files, 1.076 sites (27 fatal `windows.h`), pass 2 30 files, 229 sites.
   - `TMR/Specif/u_define.h`, `LDR/Specif/u_types.h`: the original's names and places, one branch per
     target; a new target adds its branch there (and to `cpa_std.h`). `u_define.h`: `__cdecl`,
     `__stdcall`, `__fastcall`, `__declspec(x)` empty. `u_types.h`: `__int64` as `long long` (a macro:
     the shared code writes `unsigned __int64`), `BYTE`, `CHAR`, `WORD`, `UINT`, `BOOL`, `LONG`,
     `DWORD`, `LPSTR`, `LPCSTR`, `LPVOID`, `WPARAM`, `LPARAM`, `LRESULT`, `HANDLE`, `HWND`,
     `HINSTANCE` (handles pointer-sized), `RECT`, `POINT`, `TRUE`/`FALSE`, with their 32-bit Windows
     widths and layouts (the names the original's console types header declares that the shared code
     uses; `DWORD`/`LONG` are `long`, which the x86_64 decision revisits with the rest of the data).
   - `Rayman2.exe/include/<Target>_Precomp.h` per target, as `Nitro_Precomp.h`; `Linux_Precomp.h`
     now. The build includes it first in every file (`-include`, the CodeWarrior prefix's role);
     configuration stays the build's defines (the role of the original's `DS_R2_<config>.h`). It also
     includes `cpa_std.h`, because the decomp spells `__cdecl` in files the original's include chains
     never reach (DEVIATIONS row 19). The CMake Linux branch adds the `-include` for the exe and both
     driver kinds; `linux_check.py` passes it already. Windows builds include none of these files: no
     Windows object changes (no compiled file changed).
   - Pass 1 (sources as they are): exe 216 -> 205 of 234 files fail, 2.629 -> 1.077 error sites.
     What is left is the rest list's: the 30 `windows.h` includes (fatal) and the `MTH_fopt.h` asm
     with the three unfenced asm blocks, whose cascades are the remaining errors on `__cdecl` lines
     (385 "static declaration follows non-static": functions after an unclosed asm body). Sound
     drivers and GliGL3 still stop at the backslash include and `windows.h`.
   - Pass 2 (what those mask): exe 107 -> 29 files, 429 -> 218 sites (429 = step 2's 341 plus
     upstream code merged since, e.g. `FuncRay2.c`'s asm now at line 2316); WAVMWBVR 8 -> 1 file
     (`sndvirt.c`, the `snd_pc.h` forward declaration); APMmxBVR 3 files, 6 sites; GliGL3 169 -> 24
     sites. The header causes no error (no conflict or redefinition). Names left, each for a module
     branch rather than the types header (the original's console code does not declare them):
     `LARGE_INTEGER` 10 (TMR: `fn_vTimerGetCounter`, `cpu_timer.h`, `sdl_timer.c`, `regress`; the
     original's console timer takes `void *`), `HMODULE` 5 / `FARPROC` (driver loaders, `sdl_main`,
     `sndadpcm_pc.h`), `WIN32_FIND_DATAA`, `INVALID_HANDLE_VALUE`, `FILE_ATTRIBUTE_DIRECTORY`,
     `LPOVERLAPPED`, `LPDWORD`, `LPSECURITY_ATTRIBUTES`, `HGLOBAL` (saves, SNA), `MSG` (Win32
     window procedure prototypes in `GAM/GAM_pc.h`), `GUID` / `MAX_PATH` (`INO/dinput_dx6.h`),
     `GUID` / `HRESULT` / `LONG_PTR` / `STDMETHODCALLTYPE` (Direct3D 6 parts of the shared GliDX6vf
     headers, 6f), and the CRT forms (`NULL` in files without a C header is gone: `cpa_std.h` brings
     the C headers, as on PC).
   Rest of the compile-only work: step 2's list plus those names.
   **MTH_fopt.h C branch, done 28.11.2026.** The PC-only part of `MTH/MTH_fopt.h` (the original's
   `#if !defined(U64) && !defined(NITRO)`) keeps its x87 assembly; under `MTH_C_DEV`
   `MTH_fn_fSquareRootOpt`, `MTH_fn_fInverseOpt` and `MTH_fn_fInvSquareRootOpt` take a C branch
   (the same bit operations and tables), and the precision setters, the `...ASM` float-to-long
   forms and the `MTH_M_b...ZeroAsm` comparisons are left out (no caller there). The `U64`/`NITRO`
   macro branches stay the original's: the PC branch macros are C already (DEVIATIONS row 20).
   `MTH/MTH_fopt.c` includes `MTH/MTH_def.h` first (it included `MTH_fopt.h` before anything
   selected the target; byte match of its four functions unchanged). Measured:
   - `tools/mth_fopt_check.py`: all 2^32 inputs of the three functions, C branch equal to the x87
     branch (MSVC 5.0, 0 mismatches); gcc 15 `-m32 -O2` gives the same checksums.
   - `base_noasm` (`build-noasm`, now the C branch): suite identical (5 scenarios). The other gates
     preprocess the same tokens (`MTH_C_DEV` undefined there).
   - Linux pass 1: exe 205 -> 127 of 222 files fail, 1.077 -> 43 error sites (no `__cdecl`
     cascade left); pass 2: 30 -> 28 files, 229 -> 232 sites (the measurement no longer skips
     `MTH_fopt.h`; its users were implicit calls before). Left in pass 1: the 27 `windows.h`
     includes, `AI/Operator.c` 9, `AI/FuncRay2.c` 6 (asm), one site each in 18 files.
   - Open for the CMake Linux branch: `INLINE` is `__inline`, which gcc in C99+ modes takes as an
     inline definition without an external symbol (warning in `MTH_fopt.c`: static `m` in a
     non-static inline function); a call not inlined would not link. Needs the target's `INLINE`
     form (or `-fgnu89-inline`), decided with the CMake branch.
   **Unfenced asm and `ui64`, 28.11.2026.** `AI/FuncRay2.c` `fn_p_stGetCPUCounter` (`rdtsc`) and
   `MMG/SNA.c` `SNA_fn_bFOpen`'s `__asm int 3` take a branch beside the asm on the targets
   without x86 inline assembly (fence `WIN64 || LINUX || OSX || PSP || WIIU`, as
   `SND_pc_fn_vProbeCpu`): the counter in the original's form, `TMR_fn_ulFastGetInternalCounter`
   (new `TMR/Specif/counter.h`; defined in `TMR/sdl_timer.c`, and in `GLI/timer_sub2.c` for a
   non-SDL build of those targets), no debugger stop (the original's `Erm_M_StopForDebug` without
   the error window). `app/regress.c` builds its FNV constants from 32-bit halves. No
   all-inputs check applies (a clock read, a trap). The `ui64` literals of the upstream files
   (`GLI/Texture.c`, `AI/Procedur.c`, `GLI/RasterDefaults.c`) and the unused `GLI/Texture.c`
   `gli_ftol_truncate` (a copy of the CRT `_ftol`, the last asm in that file) are ordered from the
   decomp (M41, byte-neutral). Measured: suite identical to `base_modern` and `base_noasm` (which
   compiles the new branches); Linux pass 1 43 -> 37 sites, pass 2 28 -> 26 files, 232 -> 220
   sites. Seen on the way: `build-clang` fails at HEAD in `ERM/CpaError.c` (`SAI/SAI.h`:
   conflicting types for `SAI_fn_p_vGetTableValuePointerOf`), not caused by this step.
   **`windows.h` includes, done 28.11.2026.** After M41 (merged 77947c8) Linux pass 1 was 126 of
   222 exe files, 36 sites (27 fatal `windows.h`). The original engine includes `windows.h` in few
   places, each fenced (`CpaError.c`, `CpaMmg.c` `#ifdef WIN32`, `SND/snddef.h`, `SND/sndfile.h`
   under `FILE_MODE_C_WIN95`, `PIC.h`); other files get the Win32 names through those module
   headers. Done by the decomp (orders M43 + M44, R33, private 1b10085e, merged 48d1a13), in the
   original's form (user, 28.11.2026: original engine style):
   - `/D WIN32` on every VC5 compile (exe, three drivers), as the original's PC projects;
     byte-neutral (VC5's `ole2.h` defines `WIN32` only when unset);
   - `#ifdef WIN32` around `windows.h` at the original's places; ~20 includes the original lacks
     dropped (objects identical), the rest kept under `#ifdef WIN32` where dropping changed an
     object or broke the compile;
   - merge: the original's `FILE_MODE_C_WIN95` line, new in the exe's `SND/snddef.h`, carries the
     fork's `!USE_SDL && !RAYMAN2_C_RUNTIME` (the fork's separate block is gone).
   `WIN32` now means Windows in every build, so the "Win32 stays the `#else`" rule for upstream
   files can be revisited. Measured: suites = `base_modern` (SDL) and `base_vc5` (VC5 with
   `/D WIN32`); Linux pass 1 exe 126 -> 52 of 222 files fail. Left fatal: the SND fence
   (`snddef.h`'s `windows.h` holds on Linux), `app/regress.h`, `GLI_fastload.c`, `io.h`, `direct.h`,
   `tlhelp32.h`, `intrin.h`; drivers: `SNDinc.h` backslash include, GliDX6vf headers. Fork side of
   the rest list after that: SND fences, CRT headers and forms, backslash includes, `snd_pc.h`
   forward declaration.
   **SND fences and fork files, done 28.11.2026.** The original's SND headers know two kinds of
   target: consoles (`GAMECONSOLE`, no Win32) and PC (`!GAMECONSOLE`, Windows): `windows.h` and
   `SND_CALL WINAPI` under `!GAMECONSOLE || WIN32 || WIN95`. Linux is neither: it is not a console
   (the PC options, `SND_tdstInitStruct`'s window handles, stay), and it has no Win32. So
   `LINUX` does not join `GAMECONSOLE`; it gets its own branch before the original's condition,
   whose text stays: `#if defined(LINUX)` (no `windows.h`; the names come from `u_types.h`) /
   `#elif <original>` in `SND/snddef.h` (exe and `WAVMWBVR` copies) and `SND/SND.h` (`SND_CALL`
   empty). Fork files: `app/regress.h` and `GLI/GLI_fastload.c` include `windows.h` under
   `#ifdef WIN32`; `GAM/sdl_main.c` takes `access` as `SND/SND_file.c` takes `chdir`
   (`GAM_M_iAccess`, `_access` under `WIN32`, `unistd.h` otherwise); `app/regress.c` writes its
   64-bit hash as two 32-bit halves (`%08lx%08lx`, the same text as `%016I64x`). Upstream rest
   ordered (M46): the original's CRT names (`stricmp`, `strnicmp`, `itoa`: the original's shared
   code calls these, its console targets declare them in `LDR/Specif/u_script.h`), the CRT/SDK
   headers (`intrin.h` unused, `tlhelp32.h` to the protection fence, `io.h`/`direct.h`), the
   drivers' backslash includes, the `snd_pc.h` forward declaration. Measured: builds clean,
   suites = `base_modern` (SDL) and `base_vc5`, 5/5 each (Windows objects unchanged: `LINUX` is
   unset there; the hash text is the same); Linux pass 1 exe 52 -> 25 of 222 files fail, 153 -> 81
   sites (left fatal: the M46 headers); pass 2 unchanged (23 files, 100 sites).
   M46 result (R34, private 00907de2, merged 0fed194): `io.h`/`direct.h` (`FIL/File.c`,
   `GAM/GamOpt.c`), `tlhelp32.h` (`MMG/MMG_init.c`), and the unused `intrin.h` (`MMG/SNA.c`) and
   `io.h` (`GAM/pc_winmain.c`) under `#ifdef WIN32` (dropping those two changes VC5's objects);
   the `snd_pc.h` forward declaration. Not byte-neutral, so fork side: the CRT names (`stricmp`
   & co. move the import thunks in the link) and the drivers' `SND\` backslash includes (the
   original's form; objects change in static-local numbering). Fork answer: the Linux target
   declares the underscore names the shared code spells (the original's console `u_script.h`
   declares `_strupr` that way), and the Linux build supplies forwarding headers for the
   backslash spellings (as `linux_check.py` pass 2). Measured: builds clean, suites = base, 5/5
   each; Linux pass 1 exe 24 of 222 files fail, 105 sites, no fatal header left (more sites:
   the headers no longer stop files); WAVMWBVR pass 2 0 errors.
   **CRT names, done 28.11.2026** (fork side of M46 item 1): `LDR/Specif/u_script.h`, reached
   through `cpa_std.h`'s `LINUX` branch beside `u_types.h` (the original's console `Ultra.h`
   includes its `u_script.h` the same way). As the original's console headers: a name the C
   library has is a macro onto it (`u_string.h`: `strnicmp`), so `_stricmp`, `_strnicmp`,
   `_access`, `_chdir`, `_getcwd`, `_rmdir`, `_unlink`, and `_alloca` (object-like onto
   `__builtin_alloca`: `GAM/GamOpt.c` declares `_alloca` itself); a name it lacks is declared
   there (`u_script.h`: `_strupr`) and implemented in the Linux-only `LDR/Specif/U_script.c`:
   `_itoa` (sign only in base 10), `_strupr`, `_mkdir`, `_snprintf` (-1 on truncation, as the
   Microsoft runtime; the cut text keeps its terminator). Left for step 4 (module seams):
   `_open`/`_close`/`_filelength`/`_stat`/`_chmod` and `_findfirst` & co (`FIL/File.c`,
   `GAM/GamOpt.c`, with their `_S_*`/`_A_*` constants). The backslash includes
   (`SND\snddef.h`, `SND\sndhandl.h`) get forwarders the Linux build generates (no such file name
   on Windows, so not committed; `linux_check.py` pass 1 writes them, the CMake Linux branch will).
   Measured: Windows builds include none of it (`LINUX` unset, `U_script.c` not in `tu.json`);
   Linux pass 1 exe 24 of 223 files, 105 sites (unchanged, `U_script.c` clean), sound drivers now
   stop at `windows.h` in `WAVMWBVR` `SND/sndfile.h` (the `FILE_MODE_C_WIN95` open below); pass 2
   23 files, 100 sites (unchanged), the names above gone from its implicit declarations.
   **Open (closed 28.11.2026, below: "Sound drivers compile on Linux"):** the drivers'
   `FILE_MODE_C_WIN95` (`WAVMWBVR` `snddef.h`, `!GAMECONSOLE || GENERIC`) still holds on Linux. Its file branch is `HANDLE` with the Win32 values, which the exe's C
   runtime branch keeps on purpose (`SND/sndfile.h`: a driver tests a failed open against
   `INVALID_HANDLE_VALUE`); the drivers' other branches (`long`, values 1..5) would not match the
   exe. Decide with the module seams (step 4).
   **Module seams (step 4), GLI driver binding, done 28.11.2026.** The original's console GLI has
   no driver modules (linked driver, no handle); its SND names `HMODULE` only under
   `_DLL_COMPILATION_MODE` (PC). Handle names per module as `GLD_tdhDevice`, in the macro form of
   the original's `SND/sndfile.h` (`#define tdhSndFile HANDLE`): `GLI_tdhDriver` /
   `GLI_tdpfnDriverProc`. Decomp (M50/R36, public 0ad37a9): `GLI/GLI_pc.h` Win32 branch
   `HMODULE`/`FARPROC` (typedefs changed `Init_Gli.obj`, macros do not), `Init_Gli.c` uses the
   names. Fork (ba4fab8 + merge): `GLI_pc.h` fork branch `USE_GLI_DX6 || LINUX` ->
   `GLI/GLI_linkdrv.[ch]`: `WIN32` `HMODULE`/`FARPROC` (`LoadLibraryA`/`GetProcAddress` fallback),
   `LINUX` `SDL_SharedObject *`/`SDL_FunctionPointer` (`SDL_LoadObject`/`SDL_LoadFunction`, 6f);
   the linked-in table stays `USE_GLI_DX6`. Measured: suites = `base_modern` (SDL, and `--gl3`
   through the module fallback), Linux pass 1 exe 92 -> 60 sites (`Init_Gli.c`, `sdl_main.c`
   clean). Open for run time: the module file name on Linux (`GLI_fnv_SetDllFileName` builds
   `dll/%s%s.dll`).
   Same day, from the decomp (M51/R37, M52/R38, public e531994, merged 720cbe5, byte-neutral):
   declarations gcc rejects made to agree (`Basic.c` vs `SAI.h`, which also unblocks
   `build-clang`; `Dynam.c`; `Operator.c` as the original's prototypes; `WPG_fn_lGetArcCapabilities`
   declared in `WPgraphe.c`, in `WPgraphe.h` it changed 6 objects); the Win32 window backend
   prototypes and `timeGetTime` under `#ifndef USE_SDL` as their definitions; `CPA_FREE` without
   `(HGLOBAL)` as the original; `main.c` a `LINUX` `main` beside `WinMain` (the original's
   per-platform entry, as `NitroMain`). Fork (f1a9b69): `SNA_reloc.c`'s three Win32 file wrappers,
   called only by the protection, under `RAYMAN2_NO_PROTECTION`; `LDR/Specif/u_script.h` maps
   `_stat` (structure and call, object-like) for `FIL/File.c`; `app/regress.c` sizes its
   environment buffer with its own `REGRESS_C_lMaxPath` instead of `MAX_PATH`. Measured: suites =
   `base_modern` (SDL and `--gl3`), `base_vc5`, `base_clang` (5/5 each; `build-clang` builds again);
   Linux pass 1 exe 18 -> 2 of 223 files fail, 92 -> 29 sites; left: saves (`GamOpt.c` 25),
   `INO/dinput_dx6.h` 4 (DirectInput slot table shared with the device layer).
   **Exe compiles on Linux, 28.11.2026** (pass 1: 224 of 224 files, 0 errors). INO (M54/R39,
   merged a52cb37): `dinput_dx6.h` and the DirectInput slot table under `#ifndef USE_SDL`, as every
   use. Saves: the Microsoft C runtime's `_findfirst`/`_findnext`/`_findclose`/`_chmod`/`_open`/
   `_filelength`/`_close` declared and implemented for `LINUX` in `LDR/Specif/u_script.h` /
   `U_script.c` (7fb2030), the original's console way for runtime names the
   target lacks; the Win32 save calls (`Find*FileA`, `CopyFileA`, `DeleteFileA`, `RemoveDirectoryA`,
   `Get/SetCurrentDirectoryA`) through `FIL_pc_M_*` / `FIL_PC_tdstFindData` / `FIL_PC_tdhFind`
   (M55/R40: Win32 branch and call sites in `GAM/GamOpt.c`, `SAI/SAI_Save.c`; the names sit in
   `FIL/File.h`, including `FIL_pc.h` in those TUs changed VC5 objects); fork C runtime branch beside
   it (`!FILE_MODE_C_WIN95`, 66cf4a9) with `FIL/FIL_file.c` (copy keeping times and read-only state,
   current folder). Measured: suites = base_modern (SDL, ansi, --gl3), base_vc5, base_clang; WSL
   tests of the runtime functions. Save-slot scenarios (`tools/local/save_scenarios.py`, live
   desktop, 28.11.2026): `build-ansi` (the only Windows build on the C runtime save branch) =
   `build-cmake` (Win32 branch), 21 of 21 scenarios identical (trees with sizes, SHA-1, times).
   **Sound drivers compile on Linux, 28.11.2026.** The drivers' `SND/snddef.h` sets
   `FILE_MODE_C_WIN95` under the exe's condition (not under `USE_SDL` / `RAYMAN2_C_RUNTIME`, which
   CMake now passes to the linked drivers too), so a sound file handle means the same on both sides;
   their `sndfile.h`/`sndtype.h` get a PC C-ANSI branch beside the console ones with the exe's
   values (`void *`, the Win32 numbers). Decomp (M58/R42, public 58e440c, byte-neutral): APMmxBVR
   tests `OPENFILESND_FAILED` instead of `INVALID_HANDLE_VALUE`, its `HMODULE` entry-point
   declarations sit under `_DLL_COMPILATION_MODE` as their caller, `sndwave.c`'s `<process.h>`
   (`_beginthread`, the Win32 callback thread) under `!LINUX`. Measured: Linux pass 1 WAVMWBVR
   8/8, APMmxBVR 3/3 files, 0 errors (were all failing at `windows.h`); `build-sndlink` suite
   `build/regress/l12_sndlink` = `base_modern`, 5/5 identical.
   **GliGL3 compiles on Linux, 28.11.2026.** The shared GliDX6vf headers take the exe's form:
   `windows.h` / `objbase.h` under `WIN32`, and so do the Direct3D 6 parts no GL3 file uses (COM
   vtables and interface structs, GUIDs, interface pointers, `GLI_DDCAPS_DX6`, the `HRESULT`
   DirectDraw prototypes, their definitions in `GliDX6vf_State.c`, the surface release in
   `GLI_vTextureLoadError.c`); the timer callback type takes `void *` as the exe's
   `fn_vTimerGetCounter`. Decomp order M60 (byte-neutral, its driver build defines `WIN32`); fork:
   `ogl_drv.c` without `LONG_PTR` (8a6cc81). Measured with the M60 edits: Linux GliGL3 54/54 files,
   0 errors in both passes (were 53 failing at `windows.h`); the Windows GL3 driver identical but
   the link timestamp.
   **CMake Linux branch, 28.11.2026.** `cmake -S . -B build-linux -G Ninja --toolchain
   tools/linux-i686.cmake -DCMAKE_BUILD_TYPE=Release -DR2_USE_SDL=ON -DR2_SND_LINKED=ON
   -DR2_GLI_DX6=OFF -DR2_GLI_GL3=ON` (WSL, gcc 15, CMake 4.2, Ninja); the configure stops with that
   line when one of the four is missing (Linux has one configuration). The toolchain file sets
   `-m32` and the i386 multiarch folder (SDL3's CMake package from `libsdl3-dev:i386`). In the
   CMake files: `LINUX` for the exe, both sound drivers and GliGL3; `-include Linux_Precomp.h` for
   the same; `LDR/Specif/U_script.c` and `GLI/GLI_linkdrv.c` in the exe; forwarders for the
   drivers' backslash includes generated at configure time (`-idirafter`); `-std=gnu17`
   (gcc 15 defaults to C23); `libm`. Windows-only parts under `WIN32`: `local.json`, the RC
   language and icon, `/MAP /MANIFEST:NO`, the export list, the Win32 libraries,
   `NO_STRICT`/`RAYMAN2_WINDOW_ICON`; MASM only with `R2_SND_MMX_ASM`. The optimisation flags
   (`/O2 /Gy` or `-O2`) and the warning policy (clang, clang-cl, gcc) are one variable each. The
   GliGL3 shader rule needed `VERBATIM` (the shell split `-DFILES=a;b`). `INLINE`: the original
   engine's form for every compiler but CodeWarrior, `static __inline`, in the Linux branch of
   `TMR/Specif/u_define.h` (included first through the prefix, so it wins over the decomp's
   `#ifndef INLINE` / `__inline` in `MTH_fopt.h`, `MTH3D.h`).
   Result: every file compiles; `libGliGL3vf.so` links (ELF i386, nothing undefined beyond libc
   and SDL3). The exe link is short five names, the decomp's hand-written import slots
   (`_imp__time`/`_imp__srand`/`_imp__rand` in `INO/INO.c`, `_imp__fread` in `IPT/IPT_Save.c`,
   `_imp__exit` in `GLI/Init_Gli.c`); with those five supplied by a scratch object the exe links
   (ELF i386 PIE), nothing else undefined. Ordered as calls by name (M62). Windows: same flags
   (define order aside); suites = `base_modern` (MSVC, and `--gl3`) and `base_clang`, 5/5 each.
   M62 done by the decomp (R44, public 975a012, merged 6c4eda5): VC5 refuses a `dllimport`
   redeclaration after the C headers, so on `WIN32` each name is a macro onto its slot and the code
   calls the C names (also `pc_winmain.c`'s ubi.ini block); objects identical. **The Linux exe
   links** (ELF i386 PIE, nothing undefined beyond libc and SDL3); suites on the merge =
   `base_modern` (MSVC and `--gl3`). Python is needed only on Windows (the icon).
   **GL3 module loads on Linux, 29.11.2026** (fd301df): `GLI_fn_hLoadDriver`'s `LINUX` branch
   swaps the engine's `.dll` for `.so`, the module builds without the `lib` prefix, and its
   `DllMain` work (`GLI_vInitDllInfo`) runs from a load-time constructor (without it the name check
   fails: "Graphics Dll not found"). First boot (WSLg, retail data in an ext4 sandbox) gets past
   `GAM_PC_fn_vLoadGliDll` and stops at `SNA_fn_vOpenDscFile` ("Please insert the CD":
   `Data\Game.dsb`).
   **Windows paths on Linux, 29.11.2026** (user: path seam before the user folder). The original's
   console targets supply the shared code's C runtime file calls themselves (`LDR/Specif/u_files.h`
   / `U_files.c`: `fopen`, `remove`, `chdir`, ... "Windows compatible"). The fork's `LINUX` branch
   of that file: `LDR_fn_szSystemPath` turns a Windows path into the target's (`\` -> `/`, each name
   takes the case it has on disk; a name not found and the rest stay as written, so creating works),
   and `fopen` / `remove` are macros onto `LDR_fn_p_stOpenFile` / `LDR_fn_iRemoveFile` (the C
   library owns the names; `cpa_std.h` includes `u_files.h` after `stdio.h`). The Microsoft path
   calls of `u_script.h` take the same path (`_access`, `_chdir`, `_rmdir`, `_unlink`, `_stat`,
   `_mkdir`, `_open`, `_findfirst`, `_chmod`; `struct _stat` without the time members: the C
   library's are macros, no caller reads them); fork files call those names on every target
   (`sdl_main.c`, `SND/SND_file.c`), `FIL_file.c`'s copy translates for `stat`/`utime`, the module
   loader for `SDL_LoadObject`. No call site of the shared code changed; no decomp order.
   Measured: WSLg boot in the ext4 sandbox without the two measuring hacks loads `ubi.ini`, the GL3
   module from `DLL/`, `Game.dsb`, `Fix`, the menu level (`Menu.sna`, ...), the sound banks and
   streams the menu music; alive at 30 s, no message box. Windows: the Win32 text of the two fork
   files is the same; suite `build/regress/l15_paths` = `base_modern`, 5/5 identical.
   Still open for Linux: text mode (`"rt"`/`"wt"` keep CR LF on Linux; the ini reader takes both;
   whether a text read of the shared code needs the Microsoft translation is not measured), where
   `ubi.ini` and saves live (the per-user folder of "User folder"; on Linux the XDG folders; until
   then the working directory, as `RAYMAN2_LOCAL_UBIINI`), a look at the running menu (picture,
   input), and a Linux regression runner.
   Saves compile on Linux since the C runtime branch (66cf4a9); left for them is only where they
   live, the per-user folder of "User folder" (a feature, not a Linux blocker).
   **Levels play on Linux; Linux regression, 29.11.2026.** The menu renders (GL3 module, WSLg).
   Five causes, each measured against the Windows gates:
   - Microsoft C runtime behaviours the shared code relies on, given by the target's C runtime layer
     (`LDR/Specif/u_script.h`, 53d092d): `rand` with 15-bit results (glibc: 31; AGO scales by
     1/32767, the loading-screen pick and RND's table use it) and `sprintf` with the buffer as an
     argument (`VIG_fn_vLoadBMPVignette`: glibc lost the prefix, the vignette was not found,
     the first level load faulted).
   - The harness's virtual clock used the system's counter rate (Windows 10 MHz, Linux 1 GHz), so
     the frame length rounded differently: fixed rates while a run is active (a5bb0e9; Windows
     SDL/GL3 suite `l16_gl3` = `base_modern`).
   - gcc's i386 floats on the x87 and its type-based aliasing (`*(long *)&xZ` culls NaN depths in
     the projection): `-msse2 -mfpmath=sse` (MSVC's `/arch:SSE2`), `-fno-strict-aliasing -fwrapv`
     (fda01b6). Before: matrices from frame 0, garbage sprites, the level flow diverged.
   - `_findfirst` lists in the order NTFS does (names compared upper case), not the file system's
     (tmpfs gives the newest first); the save slots are found through it.
   - Regression runs on Linux (54c7d7c): `python3 tools/regress.py suite build-linux/Release/<exe>
     OUTDIR` in WSL, sandbox in `$XDG_CACHE_HOME/rayman2-pc-sdl/run` (ext4).
   Result: Linux suite against Windows `base_noasm` (the MTH C branch, which Linux takes): menu,
   morb_00, ski_10, boat01 identical; water_10 differs from frame 560 (`world.matrix`, then
   `actor.matrix`, `drv.2d`, `rnd.index`), float results, cause not measured (candidate: the C
   libraries' math functions). Linux gates on its own baseline `base_linux`.

**Platform macros (decided 2026-11-24).** Modelled on the original engine's three kinds: target
macros named after the platform (`U64`, `NITRO`, `WIN32`), a group macro derived from them
(`GAMECONSOLE`, `SND/snddef.h`), and `USE_`/feature macros for a choice within a target
(`USE_PROFILER`, `OPTIMIZED_FOR_PC_FLOATS[_WITH_ASM]`, `FILE_MODE_C_WIN95`). Every `#endif` names
its condition.

| Macro | Kind | Meaning |
|---|---|---|
| `WIN32` | target | Windows and the Win32 API. Kept as it is; also defined on 64-bit Windows, as `_WIN32` is |
| `WIN64` | target | 64-bit Windows, in addition to `WIN32`: only where pointer size or x86-only code matters |
| `LINUX` | target | Linux |
| `WIDE_POINTERS` | group | the 64-bit targets (`WIN64`, x86_64 `LINUX`), set by CMake when pointers take 8 bytes: where the original's data or allocator units hold a pointer (`MMG/CpaMmg.h` allocation unit, as the original's `U64` branch); decided 07.12.2026 |
| `OSX` | target | macOS (in scope, postponed) |
| `PSP` | target | PSP |
| `WIIU` | target | Wii U |
| `GAMECONSOLE` | group | any console: `snddef.h`'s list plus `PSP` and `WIIU`. Not `LINUX`/`OSX`: no console, no Win32; they get their own branch before the original's `!GAMECONSOLE \|\| WIN32` tests (Phase 5 step 8, "SND fences") |
| `USE_SDL` | backend | window, events, input, audio output and timers through SDL (SDL3; SDL2 on `WIIU`), on any target that takes it (Windows too, to compare against the Win32 path) |
| `USE_GLI_DX6` | renderer | Direct3D 6 driver linked in (`GLI_DllFile=GliDX6`; CMake `R2_GLI_DX6`) |
| `USE_GLI_GL` | renderer | the OpenGL and Vulkan drivers: set when compiling them (the shared Direct3D 6 files take the branch of `GLI_DRV_M_*` that calls the module's `GLI_fn_v*`); in the exe only on a target without driver modules, where it is linked in (desktops load `GliGL3`, ... as modules) |
| `USE_GLI_HW` | renderer | the GLI hardware transform-and-lighting branch (`GLI/GLI_hwdrv.c`): its entry points bound from a driver that answers "Hardware" and exports them all (CMake `R2_GLI_HW`, on); added 10.12.2026 |
| `USE_GLI_GX2` | renderer | Wii U driver linked in (`GliGX2`) |
| `USE_GLI_GU` | renderer | PSP driver linked in (`GliGU`) |
| `OPTIMIZED_FOR_PC_FLOATS_WITH_ASM` | feature | MTH asm branch: 32-bit x86 MSVC / clang-cl only, not with `WIN64` |
| `OPTIMIZED_FOR_PC_FLOATS` | feature | MTH C branch: every other target (Phase 2) |
| `MTH_C_DEV` | MTH target | set in `MTH/MTH_def.h` beside the original's `MTH_PC_DEV`/`MTH_U64_DEV`/`MTH_NITRO_DEV` when `WIN64`, `LINUX`, `OSX`, `PSP` or `WIIU` is defined: `OPTIMIZED_FOR_PC_FLOATS` without `..._WITH_ASM` (Phase 4 "MTH target selection") |
| `OPTIMIZED_FOR_PC_FLOATS_LIKE_X87` | MTH precision | set in `MTH/MTH_def.h` for `MTH_PC_DEV` and `MTH_C_DEV` on every compiler but the retail ones (`_MSC_VER` above 1200 or not MSVC): shared forms whose retail code keeps every intermediate on the x87 stack compute them in `double` (Phase 2 "modern build regression reference", amendment) |
| `NO_ASSEMBLY_IN_AI`, `NO_ASSEMBLY_IN_SNA`, `NO_ASSEMBLY_IN_SND` | feature | set by `MTH_C_DEV` in `MTH/MTH_def.h` beside the original's `NO_ASSEMBLY_IN_GLI` (which its non-PC targets set and `GLI` tests): the module's C form instead of its x86 inline assembly (`AI/FuncRay2.c` CPU counter, `MMG/SNA.c` debugger stop, `SND/pc_cputest.c` CPU probe; `GLI/timer_sub2.c` defines the counter AI's C form reads under `NO_ASSEMBLY_IN_AI`); the PC asm stays the `#else` |
| `OPTIMIZED_FOR_MMX_WITH_ASM` | feature | the linked sound drivers' MMX asm objects (`WAVMWBVR.dll/src/mixer/mix*.asm`, `APMmxBVR.dll/src/mmx/mmx*.asm`), set only on request (CMake `R2_SND_MMX_ASM`, 32-bit x86 MSVC / clang-cl, for comparison); by default and on every other target their C branches `src/mixer/sndmix_pc.c`, `src/mmx/sndadpcm_mmx_pc.c` |
| `FILE_MODE_C_WIN95` | feature | Win32 API for level data files, ini files and MMG memory; set in `SND/snddef.h` unless `GAMECONSOLE`, `USE_SDL` or `RAYMAN2_C_RUNTIME`; C runtime otherwise |
| `RAYMAN2_C_RUNTIME` | fork | takes the C runtime branches on Windows too, to check them against the regression run (CMake `R2_C_RUNTIME`) |
| `RAYMAN2_WIDE_LEVELS` | fork | level data read at the retail layout for wide pointers ("64-bit data"): on x86 a check beside the PC's relocated load, on `WIN64` and x86_64 `LINUX` the only load path once the loaders exist (CMake `R2_WIDE_LEVELS`) |
| `_DLL_COMPILATION_MODE` | feature (original) | sound drivers as DLLs bound by name (`snddll.c`), the retail PC form; set by default. CMake `R2_SND_LINKED` leaves it unset and links `WAVMWBVR` and `APMmxBVR` in (Sound, item 11) |
| `DISABLE_MPEG`, `DISABLE_MIDI`, `DISABLE_CD`, `DISABLE_RECORD` | feature (original) | sound modules without a driver; set with `R2_SND_LINKED` (retail binds none of them either) |

- New code goes beside the original branch. Fence by what the code depends on: Win32-only code
  in fork files by the target (`#ifdef WIN32 ... #endif /* WIN32 */`, never `_WIN32`; the CMake
  build defines `WIN32` for every Windows target), a backend choice by its `USE_` macro
  (`#ifdef USE_SDL ... #else ... #endif /* USE_SDL */`). In upstream files the Win32 code stays
  the `#else` branch (the VC5 reference build does not define `WIN32` on its command line; its
  `ole2.h`, which `windows.h` includes, does `#define WIN32 100`, so after a `windows.h` include
  `WIN32` holds under VC5 too, e.g. in `app/regress.c`). `#ifndef USE_SDL` alone
  does not mean "Win32": it stops holding once a non-Windows target exists.
- Fences classified (25.11.2026). In upstream files every `USE_SDL` fence is a backend choice
  with its counterpart in an SDL file: `pc_winmain.c` (window, message loop, engine thread ->
  `GAM/sdl_main.c`), `INO.c` (DirectInput -> `INO/sdl_ino.c`), `cpu_timer.c`, `timer_sub2.c`
  (-> `TMR/sdl_timer.c`), the draw lock (`GAM_PC_DrawLock.h`, `GAM_GameEng.c`, its
  `ReleaseSemaphore` declaration fenced where upstream has it), the MMG lock (`CpaMmg.h`,
  `MMG_alloc.h`), `Erm_fn_iMessageBox` (`ERM/CpaError.c` -> `ERM/sdl_erm.c`). Fork files: the Win32 calls of `sdl_main.c` fenced `WIN32` (single-instance
  mutex, `SetErrorMode`, the Windows-folder `ubi.ini`; other targets take the game folder until
  "User folder"); `GLI_linkdrv.[ch]` serve `USE_GLI_DX6` and `LINUX` (28.11.2026): the
  DLL fallback per platform (`WIN32` / `LINUX` SDL) and the handle names `GLI_tdhDriver` /
  `GLI_tdpfnDriverProc`; Direct3D 6 stays Win32. Fork `#endif`s name their condition. Header macros carry the module prefix
  (`<MOD>_M_*`); file-local macros may (`SNA_M_bIsNoFile`, `GLI_M_LinkedProc`, d0703c0, f02ea3e)
  or may not: the original's `.c` files define 189 `M_*` against 62 `<MOD>_M_*` (counted
  30.11.2026), so `M_GL`, `M_TexUL` in the GL3 driver stay.
- Backend function names (decided 25.11.2026, as the original engine: its file functions are
  `SND_fn_*` whatever the file mode, the platform only in branches and file names):
  `<MOD>_fn_*`, no platform infix, no suffix. `FIL_fn_ulGetProfileString`, `SNA_fn_hOpenFile`,
  `MMG_fn_vEnterCriticalSection`, `GLI_fn_hLoadDriver`, ... (were `FIL_pc_fn_*C`,
  `SNA_pc_fn_*C`, `MMG_sdl_fn_*`, `GLI_pc_fn_*`). The decomp's own `<MOD>_pc_*` names stay.
  Sound keeps one suffix per layer (decided 30.11.2026): the exe's glue `SND_fn_*Snd`, the
  form of the original's exe file layer (`SND_fn_hOpenFileReadSnd`), also for the C runtime file
  calls (`SND_fn_hOpenFileSnd`, were `*Ansi`); the driver's glue (`WAVMWBVR.dll`
  `SND/snddef.h`) `SND_fn_*` without suffix. The linked build (`R2_SND_LINKED`) puts both layers
  in one image, so their names must differ (`SND_fn_hCreateLockSnd` / `SND_fn_hCreateLock`).

**Platform glue (decided 2026-11-25).** Below the seams (files, ini, locks, semaphores, tick
counts, `Sleep`, thread ids) shared code calls module-owned names, not system API names:
- each module gets neutral macros or functions in its own header (names below), with one
  branch per platform. In headers the decomp shares, the Win32 branch is the `#else`, as in the
  original engine (`#if (defined(U64) || defined(NITRO) || defined(PSX))` ... `#else` Win32 in
  its MMG header): the VC5 reference build defines neither `WIN32` nor `USE_SDL`, only the
  compiler's `_WIN32`. The other branches come first (`USE_SDL`, `GAMECONSOLE`, or
  `FILE_MODE_C_WIN95` unset for the C runtime);
- the call sites use the neutral name. Under VC5 the Win32 branch expands to the same call, so
  the change is byte-neutral and belongs in the decomp (arrives through upstream); the fork adds
  only the non-Win32 branches;
- neutral types for handles and results (`SNA_tdhFile`, ...), so the non-Win32 branches compile
  without `windows.h`; except where the original engine keeps the Win32 name on every target
  (`HWND`, `GetTickCount`: a non-Windows target declares them in its types header or timer file);
- SDL only in backend files (`sdl_*.c`): a header branch for `USE_SDL` calls a backend function,
  not SDL itself;
- replaces the current Win32 name renames. No new renames meanwhile: the local pre-commit check
  rejects added lines that `#define` a Win32 API name, none left (19 at first; the allow list is
  empty since the TMR step).

Inventory (25.11.2026; system calls in the SDL build measured per object with the import list of
the game's binaries; sound left to Sound, below):

| Module | Today | Users | Neutral name | Name from |
|---|---|---|---|---|
| MMG lock | **done** (f628850): `USE_SDL` branch in `MMG/CpaMmg.h` -> `MMG/sdl_mmg.c` (`MMG_fn_*`), Win32 `#else` | MMG allocators | `Mmg_MCreateCriticalSection()`, `Mmg_MEnterCriticalSection()`, `Mmg_MLeaveCriticalSection()`, `Mmg_MDeleteCriticalSection()` on `g_csMmg` | original engine (empty on the consoles) |
| MMG memory | **done** (f628850): C runtime branch in `MMG/PrivMmg.h` without `FILE_MODE_C_WIN95` | MMG allocators | `CPA_MALLOC`, `CPA_FREE` | original engine |
| ERM | **done** (729219e): `Erm_fn_iMessageBox` per platform, as the original (whole function per platform; its consoles print and return 0): Win32 the `#else` of a `USE_SDL` fence in `ERM/CpaError.c`, SDL in `ERM/sdl_erm.c` (`SDL_ShowMessageBox`, parent the focused window; stderr and 0 if SDL cannot show it). Style and result keep the Win32 encoding on every target: the callers pass numbers (`0x40035`, `0x40010`) and test numbers (2 = cancel); `sdl_erm.c` spells them `ERM_C_*`, no `MB_*`/`ID*` outside Win32 (the original's consoles declared `MB_*` in their types header with values of their own and ignored them) | `GAM_init.c`, `GLI/Cache.c` (CD and driver messages) | `Erm_fn_iMessageBox` | original engine |
| SNA level files | **done** (5e07224, e027e35): C runtime branch in `MMG/SNA_pc.h` without `FILE_MODE_C_WIN95` -> `MMG/SNA_file.c` (`SNA_fn_*`, handle `void *`); Win32 values through `SNA_pc_C_*` | `SNA.c`, `SNA_reloc.c` (also the fork's no-protection branches), `GAM_init.c` | `SNA_PC_M_hOpenFile`, `_bReadFile`, `_ulSeekFile`, `_bCloseFile`, `_ulGetFileAttributes`, `_bSetFileAttributes`; type `SNA_tdhFile` | fork, shaped as SND's `tdhSndFile` / `SND_fn_hOpenFileReadSnd` (SNA's own source is not at hand) |
| FIL ini | **done** (cf740d7, 6d31e2b): C runtime branch in `FIL/FIL_pc.h` without `FILE_MODE_C_WIN95` -> `FIL/FIL_ini.c` (`FIL_fn_*`) | `GAM_init.c`, `GLI/Init_Gli_helpers.c`, `SND/SND.c` | `FIL_PC_M_ulGetProfileString`, `FIL_PC_M_bWriteProfileString` | fork |
| GAM draw lock | **done** (f12d3b2): empty `USE_SDL` branch in `GAM/GAM_PC_DrawLock.h` and in `GAM_GameEng.c`'s copy (an include there changes a function's bytes); the driver gets NULL | `GLD.c`, `Basic.c`, `GAM_GameEng.c`, `ToolCam.c`, `Texture.c`, `ui_state.c` | `GAM_PC_M_ulWaitDrawSemaphore`, `GAM_PC_M_bReleaseDrawSemaphore`; **empty** with one engine thread: the original's console build has no draw lock (`fn_hGetDrawSemaphore` returns 0) | fork |
| TMR tick count | **done** (edf95ba): `GetTickCount` declared and defined in `TMR/sdl_timer.[ch]` only `#ifndef WIN32` | `RND.c`, `GLI_fastload.c` | **none**: the original's console timer code declares its own `GetTickCount(void)`; on Windows the system's serves | original engine |
| GLI driver binding | **done** (109cdcf; `LINUX` 28.11.2026): `USE_GLI_DX6 \|\| LINUX` branch in `GLI/GLI_pc.h` -> `GLI/GLI_linkdrv.c` (`GLI_fn_*`; linked-in drivers, module fallback `LoadLibraryA` / `SDL_LoadObject`; types `GLI_tdhDriver`, `GLI_tdpfnDriverProc`), Win32 `#else` | `GLI_fnl_InitDll` | `GLI_PC_M_hLoadDriver`, `GLI_PC_M_pfnGetDriverProc` | fork |
| GLI window handle | **done** (7cc0a2a, e4d0867): `HWND` on every target, GLD's window fields `HWND` | `GLD.c`, `Init_Gli.c`, `pc_winmain.c`, `sdl_main.c` | `HWND`, declared by a non-Windows target's types header | original engine (console types headers) |
| GLI fatal exit | **done** (8225e50): the engine-thread path is the `#else` of a `USE_SDL` fence (no engine thread there), only `GLI_RT_exit(-2)` left | `GLI_FatalExitOrSleep`, path taken only with an engine thread | none | original engine (consoles: no engine thread) |
| GLD thread id | **done** (5f1b3da): `MMG_PC_M_ulGetCurrentThreadId()` at the 8 `GLD.c` sites (from the decomp); `USE_SDL` branch in `MMG/MMG_pubaccess.h` -> `MMG_fn_ulGetCurrentThreadId` (`MMG/sdl_mmg.c`, `SDL_GetCurrentThreadID`), Win32 `#else`. The real id, not channel 0 as on the original's consoles: the sound code still asks with `GetCurrentThreadId` and must get the same channel | MMG channel of the calling thread (`Mmg_fn_ucGiveChannelId`) | `MMG_PC_M_ulGetCurrentThreadId` | decomp, original engine style |
| Saves | `CopyFileA`, `DeleteFileA`, `Find*FileA`, `RemoveDirectoryA`, `Get/SetCurrentDirectoryA` direct (`GAM_save_slot.obj`); `DeleteFileA` (`SAI_Save.obj`) | save slots, SAI | open, with the per-user folder (PLAN "User folder") | |
| FIL temp path | **done** (5452b54): `FIL_PC_M_ulGetTempPath` in `GAM_init.c` (from the decomp); C runtime branch in `FIL/FIL_pc.h` without `FILE_MODE_C_WIN95` -> `FIL/FIL_path.c` (`TMP`, `TEMP`, `TMPDIR`, else `/tmp`) | fills `FIL_PATH_BUFFER(10)`, read only by the saves (`TT.tmp`); `FIL_PC_fn_vInitTempPath`/`FIL_PC_fn_szGetTempPath` not yet named | `FIL_PC_M_ulGetTempPath` | fork, as the ini calls |
| Misc direct | **done**: `ShellExecuteA` (f7831e7) only on Windows, SDL backend included: `LINUX`/`OSX`/`PSP`/`WIIU` take `fn_p_stNoneProcedure` in the procedure table; `FreeLibrary` (91073b9) excluded with the protection (PSAPI handle and MMG table exist only with it); `GetClientRect` (7d780ea, result never read) `#ifndef USE_SDL` | `AI/ConvProc.c`, `AI/Procedure.c`, `pc_winmain.c` | none | original engine (`ShellExecute` mapped to its dummy except on `WIN32`) |
| Fork-only | `sdl_main.obj` (`CreateMutexA`, `GetLastError`, `GetWindowLongA`, `SetErrorMode`, `GetWindowsDirectoryA`, `CreateDirectoryA`, under `WIN32`), `regress.obj` (C runtime branch beside it since bb2f980: `getenv`, `exit`) | | stays, fenced `WIN32` | |

Migrated 25.11.2026 (TMR, MMG, GAM draw lock, FIL, SNA, GLI, window handle): the decomp put
`<MOD>_pc_M_*` names at the call sites, Win32 branch only (merge f628850 and later); the fork
adds the other branches. ERM and the rest go with the targets that need them.
Why: a rename keeps the Win32 types at every call site (a `windows.h` stand-in on Linux and the
consoles, i.e. Win32 emulation), reroutes every call of that name in the file (an upstream merge
that adds an unrelated `WaitForSingleObject` would silently reach the SDL semaphore), and depends
on include order.
- No linked-in driver takes the name `GliOGL`: GOG ships a `GliOGLvf.dll`, which a linked-in
  driver of that name would shadow.
- The fork's own options keep the `RAYMAN2_` prefix (`RAYMAN2_WIDESCREEN`, `RAYMAN2_FIX_BUGS`, ...),
  so a fork option and a platform choice are told apart by name.

**Backend library (decided 2026-11-24): SDL3 for the PCs** (Windows, Linux, later macOS) and
PSP (SDL3 has a PSP port); SDL2 on Wii U (the port available there). Getting it: Visual Studio's
vcpkg in manifest mode (`vcpkg.json`, triplet `x86-windows`).
- SDL3 covers what the engine's seams need: window and events (`GAM_pc.h`), keyboard, mouse and
  gamepads with its controller mapping table (`INO`), audio output (`SND`'s output backend; the
  mixer, bank reader and ADPCM decoder stay the engine's own), timers, threads and locks, an
  OpenGL / GLES context for the GL driver, and a per-user folder (`SDL_GetPrefPath`, for the
  per-user `ubi.ini` and saves). License zlib.
- Not used: SDL's 2D renderer and GPU API (they would replace GLI, not sit behind `GLI_DRV`, and
  cover no console), and its file streams (the C runtime branches serve, step 3).
- SDL stays out of the engine: it is called only from backend files behind the seams. The Wii U
  build needs SDL2 equivalents of the SDL3 calls those files make; keeping SDL to these files
  keeps that difference small (a few `#if` in them, or an SDL2 variant of a backend file).
- **Original engine style for backend code**, as its console files are written (the DS and
  U64 share `<MOD>/Specif/u_*.c`; the project's file list picks a platform's files, their own
  `#if`s are feature switches): one backend file per module beside the PC one, the backend in
  the file name, header as its file (`GAM/pc_winmain.c` -> `GAM/sdl_main.c`, `INO/sdl_ino.c` +
  `INO/sdl_ino.h`); CMake's file list picks them, as the original's project files do. No
  central platform folder (the original has none); a `<MOD>/Specif/` folder for the fork's
  backend files only once a module has several per target, then for every module at once. The
  platform is never in a prefix. Names as the original writes them (counted in its sources):
  a function that stands in for a PC function keeps its name (`fn_vTimerGetCounter` in both
  timer files); other external functions `<MOD>_fn_*`; file-static functions `fn_*`; file-static
  globals `gs_*`, shared globals `g_*`; file constants `C_*`, header constants `<MOD>_C_*`;
  header macros `<MOD>_M_*`, file-local macros `M_*` or `<MOD>_M_*`; types `<MOD>_tdst*`. A platform word appears only inside a name whose value
  is the platform's own (the original's `g_uNextNitroCache`, `Nitro_Init3D`; here
  `gs_p_stSDLWindow`, `INO_fn_wReadMouseSDL` beside the decomp's `INO_PC_wReadMouseDI`).
  Hungarian type prefixes, `/* */` comments, file headers and description blocks as in the
  fork's other files; the whole file fenced `#ifdef USE_SDL ... #endif /* USE_SDL */`, its PC
  counterpart `#ifndef USE_SDL` with the original code untouched. The decomp's own names
  (`<MOD>_pc_*`) stay as they are.
**Open decisions.**
- **64-bit data (decided: in scope, 2026-11-24).** `WIN64` and `OSX` need it. The level files store
  32-bit pointers, so every pointer-carrying structure loaded from level data has to be widened at
  load. How (per-type load tables or an offline converter, as for big-endian data) is open; decide
  it with the big-endian question, from Phase 4's portability list.
  Measured 26.11.2026 (`docs/PORTABILITY.md` sections 1, 2): 79 layout asserts pin level-block
  structures to retail offsets, 472 pointer/integer casts besides. A third option exists in the
  headers: the original's own cartridge level format (`include/BLC/`, index-based, packed), so an
  offline converter could target the original's binary loaders.
  **Decided 01.12.2026 (user): widen at load.** Inventory (01.12.2026, measured):
  - Relocation tables (`.rtb` = `.sna` blocks, `.rtp` = `.gpt`, `.rts` = `.snd`, `.rtt` = `.ptx`;
    no `.rtl` read by any level): Fix offline from its table files (parsed to the last byte), the
    70 levels by a temporary log in `SNA_fn_pLoadRelocationTable` / `SNA_fn_bReadAllMemoryBlocks` over one
    chained sweep on the Linux i686 build (not committed; the Fix rows of the log equal the
    offline parse). Fix: 30,100 pointer slots, `.sna` 29,495 in 5 blocks (module/block 4/0 9,687,
    5/1 10,007, 6/0 311, 13/0 3,207, 14/0 6,283; 7,682,588 bytes), `.gpt` 67, `.snd` 281, `.ptx`
    257. Each level: 3 blocks (4/1, 5/2, 13/1), 96,804 to 1,977,972 bytes; 939 to 53,279 slots
    (`.sna` 853 to 52,809, `.gpt` 79 to 864, `.snd` 4 to 418, `.ptx` 3 to 209); 1,532,202 slots
    over the 70 levels. Targets of the Fix slots: blocks 4/0, 5/1, 6/0, 13/0, 14/0 and 10/0 (the
    `.gpt`/`.ptx` side).
  - Types: the tables give where pointers are, not the type around them. The Dreamcast walk
    (`GAM/Specif/DCWalk.c`) visits 90 structure kinds from the fix and level headers
    (`GAM_tdeDCVisit`); the PC layouts differ from those by the PLAN's difference table (double
    lists, script node and behaviour sizes, matrices, ...). The 79 layout asserts cover 9 files.
    Not measured yet: the number of distinct PC types holding the 1.5 M slots (the first code step
    measures it: every table slot reached by a typed field).
  - Options compared: (1) widen at load: a PC-layout walk (from the DC walk) plus per-type moves
    to the native layout; provable on x86 (the walk reaches exactly the table's slots; the
    identity conversion leaves every gate hash unchanged); reused by Linux x86_64, macOS and,
    with field sizes for byte swapping, Wii U. (2) offline converter to the original's
    cartridge format: needs the same type descriptions plus new binary loaders and a tool the
    player runs; the gate is weaker (a different load path changes allocation order). (3) low
    4 GB: does not change the C structs (8-byte pointer fields), not workable alone.
  - **Form (original engine structure):** the original's non-PC targets load per module from
    their own format into native objects: `<MOD>/Specif/u_Ld*.c` (`fn_h_LoadStandardGame`: allocate the native object,
    fill it field by field from the stored structure, load referenced objects through their own
    loaders). The 64-bit branch follows that: per-module `Specif` loaders that read a structure
    at its retail offsets from the 32-bit image and build the native one, memoised by source
    address, beside the PC branch (`SNA_fn_bReadAllMemoryBlocks` unchanged), as the Dreamcast loader
    (`GAM/Specif/DC*.c`) already does for its images.
  **Step 1 done (01.12.2026): images, slot sets, memo, roots, coverage report.** Option
  `RAYMAN2_WIDE_LEVELS` (CMake `R2_WIDE_LEVELS`, off). `MMG/SNA_wide.c`: after
  `SNA_fn_bReadAllMemoryBlocks` (unchanged) the same `.sna` file is read again with the same load key
  and its table: each block kept as the file holds it (unrelocated) with its slots (sorted, a
  reached bit each); readers for a dword, a `long` (4 bytes, sign-extended) and a pointer slot (its
  source address, 0 for a null slot; marks it reached, counts pointer reads off a slot and slots
  whose value is not in the block the table names); the `.gpt` stream read whole with its table, a
  dword a pointer when it equals the table's next value (as `SNA_PC_ulReadAndRelocateLong`); a memo
  (source address + kind -> native object, open addressing; a replaced block's entries dropped).
  `GAM/Specif/WideLoad.c`: the fix's and the level's `.gpt` read again in `GAM/Initeng.c`'s order
  with the retail sizes of the blocks the engine reads whole (fix block 0xAC, input 0xB20, font
  0x14, matrix 0x58, always 0x1C, object types 0x24, engine structure 0xC30, the animation stacks'
  elements); every pointer is a root (41 kinds, `GAM_tdeWideRoot`). Where the engine's order depends
  on the data (a fix object has a record when its perso has a super-object) the test is the
  engine's own on its fix objects: the previous level set that super-object, the fix image does not
  hold it (reading the image desynchronised the stream on the second level). Hooks: four fenced
  calls in `GAM/Initeng.c`. Coverage report: one block per level appended to the file named by
  `R2_WIDE_REPORT` (the level tables come only through the engine, LEVELS0.DAT's container, so the
  check is the engine's report, not an offline tool). Measured on the Arch box (i686, option on;
  `R2_WIDE_REPORT=F python3 tools/regress.py sweep EXE OUT --frames 30 --batch 70`: 70 levels in
  one launch):
  - every `.gpt` stream (Fix and 70 levels) read to its last byte with every table slot met: 15,617
    slots (Fix 67, Menu 155, Morb_00 262); 0 streams out of step;
  - `.sna` table slots: Fix 29,495 in 5 blocks (4/0 9,687, 5/1 10,007, 6/0 311, 13/0 3,207, 14/0
    6,283), levels 853 (Menu has 8,522) to 52,809, 1,497,357 over the 70; Morb_00 39,150 (4/1
    5,303, 5/2 29,173, 13/1 4,674); 0 pointer reads off a slot, 0 slots with a target outside the
    named block;
  - reached so far (roots only, as expected): Fix 4/0 10, 5/1 6, every other block 0;
  - block bases: the fix's and a level's do not overlap (Fix 0x00142E78-0x022D3790, every level from
    0x07900020), so a source address names one byte of the loaded images.
  Open for the next steps: the `.ptx` and `.snd` tables (Fix 257 and 281 slots, levels 3 to 209 and
  4 to 418) are not read on the wide side yet (textures and sound events are written into the
  images by slot); the fix objects' test runs after the engine's read on x86, while on a 64-bit
  target the loader is the read itself and tests the native fix persos before it sets this
  level's super-object.
  **Step 2 done (01.12.2026): first loader family, x86 check field by field.** The original
  engine's console loaders give names and form: `fn_h_LoadSuperObject`, `fn_p_stLoadMatrix`
  (`HIE/Specif/WideHie.c`), `fn_p_stLoadCharacter`, `fn_h_Load3DData` and the brain
  (`GAM/Specif/WideLvl.c`), `fn_h_LoadStandardGame` (`GAM/Specif/WideStdG.c`), `fn_p_stLoadBrain`
  (the mind, `AI/Specif/WideRule.c`): memo first, allocate, remember, fill field by field from
  the retail offsets (named constants per structure), load references through their loaders. A
  super-object loads its children; one reached from elsewhere loads its father first; brothers
  are set once the child list is built. The 3D data is loaded before the standard game (its
  inline matrix is the perso super-object's matrix). A pointer field of a kind without a loader
  stays NULL ("deferred": counted by the check, its slot unreached). Native memory: per source
  block, freed with it (`SNA_fn_p_vWideAlloc`). Driver `GAM_fn_vWideLoadLevel`: fix objects, the
  worlds, father sector, main character, then the level `.gpt`'s fix-object patches (super-object
  links, flags, transparence, the 3D data's matrix, the first level's misc flag), as the engine
  applies them. Readers are byte-order independent (floats from the dword's bits).
  Found on the way (both now handled): (1) a fix object's super-object lies in the fix image; the
  level's `.gpt` links it into the level's child lists, so a child list is followed through the
  `.gpt`'s links for those (`GAM_fn_bWideFixLinks`), not the fix image's old ones. (2) A file's
  header names the base it was written for of every block, the fix's included, and the engine
  relocates by the delta from the last header (`SNA_C_pRelocDelta` is set for blocks it does not
  load): Morb_00 was written with fix block 4/0 8 bytes off, so its pointers into the fix are
  moved by that difference (`SNA_wide.c`: per-file alias, image and `.gpt` slots).
  The check (x86, `GAM_fn_vWideCheck`, report lines `kind`/`difference`): every memo entry against
  the engine's relocated object at its source address; values byte-equal, pointers equal through
  the memo (the native target is the object built from the engine target's source address); fix
  objects only at the first level (later, play has changed them). Measured, Arch i686, Menu + 70
  levels in one launch: 0 differences; checked super-objects 11,320 (163,278 fields), matrices
  10,043, persos 4,803, standard games 4,803 (105,666 fields), 3D data 4,803 (206,529 fields),
  brains 4,707, minds 4,707; 0 pointer reads off a slot, 0 wrong targets, every `.gpt` exact.
  Coverage: level slots reached 89,804 of 1,505,879 (6.0 %; Morb_00 4/1 606 of 5,303, 5/2 1,614
  of 29,173, 13/1 0); fix 64 of 29,495.
  Next families (deferred fields by count, sweep): AI (model, intelligence, reflex, designer
  variables; 14,039 mind fields), the 3D data's family, states, object tables, channels and
  frame (29,187), the super-objects' other linked objects (sectors, physical objects) and
  bounding volumes (17,195), the perso's other parts (dynamics, collision set, way, light,
  sector info, micro, ...: 10,086); then the always list, object types, engine structure, and the
  `.ptx`/`.snd` tables. Not verified: the option on with MSVC (built with gcc only); the later
  levels' fix-object patches (fix objects are checked at the first level only) and the
  dynamics' init they trigger (`fn_vDynamInit`, with the dynamics' loader).
  **Step 3 done (01.12.2026): the AI scripts (`AI/Specif/WideRule.c`).** The original console
  loader's names and order (`u_RdRule.c`): `fn_p_stLoadBrain` loads the mind's model
  (`fn_pstLoadAIModel`: intelligence and reflex script AIs), then its intelligence and reflex;
  `fn_pstLoadScriptAI`, `fn_pstLoadComportList`/`fn_p_stLoadComport` (behaviours: an array,
  stride 0xC), `fn_pstLoadRulesList`/`fn_pstLoadRule` (trees), `fn_pstLoadNodeList` (8-byte PC
  nodes to the end node, depth 0), `fn_p_stLoadMacro`; the intelligence (0x18) and its action
  table (entries 0x68). Elements of the arrays (behaviours, trees, nodes, action entries) are
  remembered one by one: the intelligence's current schedule and the action entries point at a
  node, nodes and intelligences at a behaviour, and the intelligence's `p_p_stScriptAI` at the
  model's field (intelligence or reflex script AI, as `fn_p_stSimulateAllocIntelligence` sets
  it). A behaviour may be named before its script AI is loaded: `SNA_fn_vWideLoadRef` writes the
  field now or after the level's loaders (`SNA_fn_ulWideResolveRefs`, the original's
  `fn_vPushRef`). Node parameters by type (`tdeTypeInterpret`): perso, super-object, behaviour,
  AI model and macro loaded; states, families, waypoints, strings, object tables, game
  materials, lights, graphs, ... deferred; values by type (real, signed constant, else the
  dword). Measured: every node parameter the type set calls a pointer is a slot of the block's
  table and no other is, except the sound event's (type 30): its pointer is not in the `.sna`
  table, the engine writes it from the sound table (`.rts`; deferred with that table).
  Sweep, Arch i686, Menu + 70 levels in one launch: 0 differences; checked AI models 1,902,
  script AIs 2,115, behaviours 12,133, trees 20,687, nodes 955,392 (3,796,400 fields), macros
  1,049, intelligences 5,377, action tables 5,377 (entries 16,131); references pushed 1,129,
  0 unresolved; 0 node type/slot mismatches; 0 slots among the action parameters (run-time
  data). Coverage: level slots reached 224,488 of 1,505,879 (14.9 %; step 2: 89,804); fix
  2,277 of 29,495. Deferred now (fields the engine has set, sweep): designer variables (mind
  4,576, model 1,776), node parameters 25,168, the 3D data's family side 30,334 (more persos
  reached through nodes), super-objects 17,195, persos 10,912, brains 5,015. The option on
  builds with MSVC (Win32, not run). Open: `ulNoComportInitDefault` and `ulNoComportInit` hold a
  behaviour in an `unsigned long` (as the original): fine where `long` is pointer-wide (x86,
  LP64), not on LLP64 (Windows x64): decided 07.12.2026, pointer-wide on `WIN64` only
  (`docs/DEVIATIONS.md` 73).
  Next: the designer variables (`fn_pstLoadDsgVar`, the mind's memory: declaration, info,
  default/initial/current buffers; lists and arrays by type). The buffers' offsets are written
  for 4-byte pointers: a 64-bit target needs its own offsets (a layout rule from the variable
  types, provable on x86 when it gives the retail offsets for every model): decide first.
  **Decided 01.12.2026 (user): designer variable offsets by the measured layout rule.** Measured
  (scratch probe on the engine's relocated models, Arch i686, Menu + 70 levels in one launch):
  390 distinct AI models, 4,588 variables (integer 1,030, float 871, perso 726, vector 561,
  boolean 550, waypoint 345, 0..255 229, graph 75, arrays 90, lists 17, others 94). The retail
  layout is not the original binarizer's (`fn_vComputeVarOffsets`: 4-, 2-, 1-byte zones, the rest
  after them; 238 models differ) nor declaration order (220 differ). This rule gives every
  retail `ulOffsetInDsgMem` and `ulSize` (390 of 390): sizes by `fn_ulSizeOfDsgVar`; zones by
  alignment, largest first, declaration order inside a zone, the super-object variable last in
  its zone (one variable in one model shows it); 2-byte variables after them; 1-byte variables
  from the end of the buffer downward, in declaration order; `ulSize` the sum of the sizes with
  every array counted as a vector array (three elements per element: 54,306 bytes against
  34,130 used, kept so one formula serves both widths). On x86 every variable of 4 bytes or more
  aligns to 4, so the 8- and 4-byte zones are one and the rule is the identity (the x86 check
  compares the buffers). Native sizes on 64-bit (pointer, array element and list element 8,
  `long` 8 on LP64): 96,858 bytes over the 390 models, largest 27,720 (LLP64 92,482).
  **Step 4 done (01.12.2026): the designer variables (`AI/Specif/WideDsg.c`).** The original
  console loader's names (`u_RdRule.c`, `u_DsgMem.c`): `fn_pstLoadDsgVar` (the model's
  declaration: info read from the image, offsets and size by the layout rule, the lists' and
  arrays' max sizes from the default buffer, then the default buffer) and `fn_p_stLoadDsgMem`
  (the mind's memory: `p_p_stDsgVar` the model's field, initial and current buffers). Buffers
  are remembered by address (kind `dsgbuffer`, checked by their owner): each variable read at
  its retail offset and written at its native one; values by type; perso and super-object
  through `fn_h_LoadSuperObject`, behaviours as references, list elements (to the max size)
  and array elements by the array's element type (vectors three elements apart); waypoints,
  actions, game materials and graphs deferred. Found on the way: a model's scripts reach minds
  of the same model before the model's field is set, so the memory takes the declaration through
  its loader (laid out before its default buffer loads anything). New report line
  `dsgvar layout overflows` (zones meeting the 1-byte variables). Measured, Arch i686, Menu + 70
  levels in one launch: 0 differences; checked declarations 1,776 (140,658 fields: every
  offset, type, save and init type, size, and the default buffers' values), memories 4,576
  (188,968 fields), buffers built 11,512; 0 layout overflows; references pushed 1,130, 0
  unresolved; 0 pointer reads off a slot (list elements past the count included). Coverage:
  level slots reached 256,136 of 1,505,879 (17.0 %; step 3: 224,488); fix 2,329 of 29,495.
  Deferred in the memories: 3,928 pointers of the deferred types. The option builds with MSVC
  (Win32, not run). Not run yet: a 64-bit build of the layout (no 64-bit target loads levels).
  **Step 5 done (01.12.2026): the families (`GAM/Specif/WideFml.c`, `WideTbl.c`).** Chosen by
  the deferred fields per field (scratch tally, sweep): the 3D data's states, objects tables and
  families 30,246 plus the state, objects table and family node parameters 8,584; game materials
  11,409, bounding volumes 10,957, sound events 7,386, linked objects 6,238, waypoints and graphs
  4,560. The original console loader's names (`LoadFml.c`, `TBLLoad.c`): `fn_h_LoadFamily`
  (default objects table, the objects tables list, `fn_vLoadStateList`, channels), `fn_h_LoadState`
  (transitions and prohibited states: static lists, elements in the anchor's count, linked again;
  next state), `fn_h_LoadObjectsTable` (both element arrays, stride 0x14, elements remembered one
  by one; custom zoom vectors; events in table). Lists of states and of objects tables are single
  links through each element's first field: the element's next is a reference
  (`SNA_fn_vWideLoadRef`), the list loader loads the elements in order. The 3D data loads its
  family first, then its states (initial, current, first of action, last frame, wanted) and objects
  tables; node parameters of type action (state), objects table and family, and designer variables
  of type action, through these loaders. The family list: walked from the engine structure's last
  family (its `.gpt` root) through the previous brothers; next brothers and father set as
  `GAM/Initeng.c` sets them after its read. Portability: the state's first field (the list link)
  was declared as four bytes; now the original's `hNextBrotherSLk` pointer (same x86 layout).
  Measured, Arch i686, Menu + 70 levels in one launch: 0 differences; checked families 1,215
  (17,010 fields), states 10,204 (122,448), transitions 3,588, prohibitions 239, objects tables 881,
  table elements 15,808 (115,468 fields), events in table 4,812 (generic events' values equal, the
  engine does not relocate them), custom zooms 857; references pushed 9,164, 0 unresolved; 0 pointer
  reads off a slot. The fix's transitions (most of the 129,448 built) are checked at the first level
  only, as every fix object. Coverage: level slots reached 326,896 of 1,505,879 (21.7 %; step 4:
  256,136); fix 9,000 of 29,495 (step 4: 2,329). Deferred now (fields the engine has set, sweep):
  super-object bounding volumes 10,957 and linked objects 6,238, table element targets (physical
  objects, ...) 9,934, state animations 9,772 and mechanics cards 9,368, node parameters 16,584
  (sound events 7,386, game materials 6,394, strings 1,869, ...), persos 10,912, brains 5,015, sound
  events in tables 4,709, designer memories 3,928 (waypoints, graphs), family bounding spheres
  1,193. The option builds with MSVC (Win32, not run).
  **Step 6 done (01.12.2026): the bounding volumes.** Chosen over the physical objects (16,172
  deferred, but they pull in geometry) and the animations (9,772) as the smallest family: plain
  float structures without pointers. The original console loader's names: `fn_hLoadBoundingVolume`
  (`LoadFml.c`, the family's sphere; `GAM/Specif/WideFml.c`) and the super-object's box built in
  `fn_h_LoadSuperObject` (`HieLoad.c`; `HIE/Specif/WideHie.c`). The console builds a box for every
  super-object; the PC holds a box or a sphere, named by `HIE_C_Flag_ulTypeOfBoundingVolume`, so the
  super-object's loader reads its flags first and loads a box (kind `box`, GEO_tdstParallelBox,
  0x18) or a sphere (kind `sphere`, GEO_tdstBoundingSphere, 0x10). A perso's super-object holds
  its family's sphere in the image (`GAM/Objinit.c` and `GAM/Always.c` set the same at init).
  Measured, Arch i686, Menu + 70 levels in one launch: 0 differences; checked boxes 6,238,
  spheres 1,193 (every super-object sphere is its family's); deferred super-object fields 17,195
  -> 6,238 (the linked objects), family 1,193 -> 0; 0 pointer reads off a slot. Coverage: level
  slots reached 339,037 of 1,505,879 (22.5 %; step 5: 326,896); fix 9,009 of 29,495. Deferred
  now: table element targets 9,934 and super-object linked objects 6,238 (physical objects,
  sectors), state animations 9,772 and mechanics cards 9,368, node parameters 16,584, persos
  10,912, brains 5,015, sound events in tables 4,709, designer memories 3,928.
  **Step 7 done (01.12.2026): the mechanics identity cards (`MEC/Specif/WideDnm.c`).** Chosen
  (user) over the game materials (11,409 deferred, the visual material pulling in textures) as the
  smallest family: plain value structures, the state's last deferred field but its animation.
  The original console loader's names (`DNMLoadI.c`): `fn_hLoadMecIdCard`, which takes the type
  from the card's binary record on the console; the PC image holds the card itself, its identity
  first (`DNM_fn_eIdentityCardGetType`), so the identity names the loader:
  `fn_hLoadBaseIdentityCard` (`DNM_eBase`, DNM_tdstMecBaseIdCard, 0x3C) or
  `fn_hLoadCameraIdentityCard` (`DNM_eCamera`, DNM_tdstMecCameraIdCard, 0x10); one kind `idcard`,
  checked by its identity. Only the state points at cards in the level data (no node or designer
  variable type does; the dynamics' current card comes with the dynamics). The types moved to the
  original's headers first (`MEC/mbase.h`, `MEC/MCAMIC.h`; VC5 `.text` identical with the include
  where the structure stood in `MECTools.c`, not hoisted: hoisted, VC5 orders two loads
  differently in three functions). Measured, Arch i686, Menu + 70 levels in one launch: 0
  differences; cards built 1,043, checked 203 (2,630 fields), every identity base or camera;
  state deferred fields 19,140 -> 9,772 (the animations); 0 unresolved references, 0 pointer
  reads off a slot. Coverage: level slots reached 348,029 of 1,505,879 (23.1 %; step 6:
  339,037); fix 9,385 of 29,495 (step 6: 9,009). Deferred now: table element targets 9,934 and
  super-object linked objects 6,238 (physical objects, sectors), state animations 9,772, node
  parameters 16,584, persos 10,912, brains 5,015, sound events in tables 4,709, designer
  memories 3,928.
  **Step 8 done (01.12.2026): the game materials (`GMT/Specif/WideGmt.c`).** Chosen over the
  animations (9,772: the shell is small, but its events live in the engine's animation stacks,
  read from the `.gpt`, not in an image: a design question of its own). Found first: the brains'
  5,015 deferred fields were no game materials: `fn_vBrainInit` sets
  `hLastCollidedGoThroughMaterial` to `GMT_C_ulInvalidHandle` at every map's init, so the brain's
  loader sets it the same way (checked as a value). The original console loader's names
  (`GmtLoad.c`, `GmtZnLod.c`, `DNMLoadI.c`): `fn_h_LoadGameMaterial` (GMT_tdstGameMaterial, 0x10),
  `fn_h_LoadCollideMaterial` (0x04), `fn_h_LoadMecMatCharacteristics` (`MEC/Specif/WideDnm.c`,
  0x08). The console leaves a part at its created value when the record names none; the PC image
  holds each part as a pointer (a slot) or that value (the collide material's -1 is not a slot;
  the loader maps it to `GMT_C_InvalidCollideMaterial`). The visual material stays deferred (the
  visual materials' loaders, with the textures). Node parameters and designer variables of type
  game material go through the loader. Measured, Arch i686, Menu + 70 levels in one launch: 0
  differences; game materials built 4,290, checked 657 (1,971 fields), visual material deferred
  657; no collide or mechanics material reached yet (the AI's game materials hold none: they come
  with the geometry); brains deferred 5,015 -> 0; node deferred 16,584 -> 10,190; 0 unresolved
  references, 0 pointer reads off a slot. Coverage: level slots reached 354,097 of 1,505,879
  (23.5 %; step 7: 348,029); fix 9,711 of 29,495 (step 7: 9,385). Deferred now: table element
  targets 9,934 and super-object linked objects 6,238 (physical objects, sectors), state
  animations 9,772, node parameters 10,190 (sound events 7,386, strings 1,869, buttons 680, ...),
  persos 10,912, sound events in tables 4,709, designer memories 3,928 (waypoints, graphs), game
  materials' visual materials 657.
  **Decided 01.12.2026 (user): animations from the raw stacks, only the events widened.**
  Measured first (scratch probe, Menu + Morb_00): every state's animation (`tdstAnim3d`, 0x1C)
  lies in an image; its event and morph data fields are slots whose targets are the engine's
  stacks at the engine's offsets. The stacks lie in the fix's block 5/1 (the fix's `.gpt` names
  their addresses); the fix's part of each (events: 333) comes with that image, the level's
  part (from the reset position) from the level's `.gpt`. Of the 12 stacks only the events
  (0x0C: a pointer to an objects table's event, then three words) hold a pointer; the others
  (general, vectors, quaternions, hierarchies, NTTO, only-frames, channels, frames, frames KF,
  keyframes, morph data) hold indices and serve every target as read.
  **Step 9 done (01.12.2026): the animations (`GAM/Specif/WideAni.c`).** The original console
  loader's name: `fn_p_stLoadAnim` (`LoadAni.c`). The state loads its animation; the animation's events go to a native event
  stack (`tdstEvent`, the engine's maximum, allocated with the fix's roots) at the engine's
  index: the fix's part read from the fix's image, the level's from the level's `.gpt` (kept by
  `GAM/Specif/WideLoad.c`); each event's table event through `fn_p_stLoadEventInTable`. The
  morph data points into the engine's stack at its index. Check (kind `anim`): values, the
  morph data pointer, the events' index in the native stack against the engine's, and each event
  (table event through the memo, three words). Measured, Arch i686, Menu + 70 levels in one
  launch: 0 differences; animations built 27,403, checked 7,173 (105,181 fields, events 10,156);
  states checked 10,204, deferred 9,772 -> 0; events written 10,156, 0 stack addresses outside
  the stacks; 0 unresolved references, 0 pointer reads off a slot, 0 wrong targets, every
  `.gpt` exact. Coverage: level slots reached 367,379 of 1,505,879 (24.4 %; step 8: 354,097);
  fix 10,589 of 29,495 (step 8: 9,711). The option builds with MSVC (Win32, not run).
  Open: on a wide-only target nobody fills the 11 raw stacks yet (on x86 the engine's own read,
  `GAM/Initeng.c`): copy the fix's part from the fix image's block and the level's from the
  `.gpt` when the wide load becomes the only path; the engine's event stack
  (`p_stEvents`, allocated at 0x0C per event in `GAM/PlayAnim/a3x_mem.c`) is then
  the native one. Deferred now (fields the engine has set, sweep): table element targets 9,934
  and super-object linked objects 6,238 (physical objects, sectors), node parameters 10,190
  (sound events 7,386, strings 1,869, buttons 680, ...), persos 10,912, sound events in tables
  4,709, designer memories 3,928 (waypoints, graphs), game materials' visual materials 657, 3D
  data's shadow materials 88 (listed now; not changed by this step).
  **Step 10 done (01.12.2026): the physical objects' shell (`PO/Specif/WidePO.c`).** Chosen
  (user) over the sound events (12,095) and the persos' other parts (10,912; by a scratch tally:
  sector info 5,115, sound 2,171, collision set 1,773, dynamics 1,452, way 387, light 12, micro
  1, cine info 1). Measured first (scratch probe, sweep): every deferred table element target
  is a physical object (9,934), each with its visual set, collide set and bounding volume set;
  the super-objects' deferred linked objects are instantiated physical objects (4,825) and
  sectors (1,413). The original console loader's name: `fn_h_LoadPhysicalObject` (`POLoad.c`),
  which loads the visual set and the collide set; the PC's physical object
  (PO_tdstPhysicalObject, 0x0C) holds a bounding sphere besides (no such field on the console),
  loaded through the family's sphere loader (kind `sphere`). Kind `po`; objects table elements
  of target type physical object go through the loader. The visual set and the collide set stay
  deferred (the geometry's loaders). Measured, Arch i686, Menu + 70 levels in one launch: 0
  differences; physical objects built 41,294, checked 9,934; every bounding volume a sphere;
  table element targets deferred 9,934 -> 0; 0 unresolved references, 0 pointer reads off a
  slot, 0 wrong targets. Coverage: level slots reached 386,351 of 1,505,879 (25.7 %; step 9:
  367,379); fix 11,485 of 29,495 (step 9: 10,589). The option builds with MSVC (Win32, not run).
  Open: the instantiated physical object has no declared type (the decomp knows only its first
  field, the physical object: `IPO_fn_hGetPhysicalObject`); its layout is measured and its type
  declared (decomp order) before its loader. Deferred now (fields the engine has set, sweep):
  physical objects' visual sets and collide sets 19,868 (two per physical object checked), super-
  object linked objects 6,238 (instantiated physical objects 4,825, sectors 1,413), node
  parameters 10,190, persos 10,912, sound events in tables 4,709, designer memories 3,928,
  visual materials 657, 3D data's shadow materials 88.
  **Step 11 measured (01.12.2026): the instantiated physical object's layout.** Chosen (user)
  over the geometry, sectors and sound events. Measured (scratch probe on the retail images,
  Arch i686, Menu + 70 levels in one launch; every IPO reached through a super-object of type
  IPO or IPO mirror, 4,825, no mirror among them): the image's allocations carry a header dword
  before each block (its size in dwords plus one), so the size of a structure is read off the
  next block's header: 3 before every IPO, 4 or 3 right after it (an inline physical object of
  0x0C, an inline RLI of 0x08). The IPO is **0x08 bytes**: +00 the physical object, +04 the
  received light intensity (RLI), both slots, always set; no RLI shared. As the original
  engine's console format (physical object, received light intensity) and the DC walk. The RLI
  (0x08): number of LODs (a dword in the image, read as a `short`; 1 for every IPO) and a
  pointer to the LOD entries (0x08 each: number of vertices, read as a `short`, and a pointer to
  the colours, `ISI_tdstColor`, 4 `short`s each); 102,517 colours, no slot inside them, every
  header consistent. The visual set's RLI table holds the same type. The decomp names this type
  a "frame table" (`HIE/HieDraw.c`) and reaches the IPO through game material and sector info
  accessors in one AI procedure: the types and the names are ordered from the decomp (orchestra
  M76) before the loader.
  Next: on M76's merge, `IPO/Specif/WideIPO.c` (`fn_h_LoadInstanciatedPhysicalObject`, kind
  `ipo`, and the RLI with its LOD entries and colours copied), super-objects of type IPO and IPO
  mirror loaded through it, check field by field, 0 differences on Menu + Morb_00, then the
  sweep.
  **Step 11 done (01.12.2026): the instantiated physical objects (`IPO/Specif/WideIPO.c`).**
  Types and names from the decomp (M76): `IPO_tdstInstanciatedPhysicalObject` {hPhysicalObject,
  hReceivedLightIntensity}, `ISI_tdstRLI` {xNbLOD, d_stLODRLI}, `ISI_tdstLODRLI` {xNbVertices,
  d_stVertexColor}, `ISI_tdstColor`. `fn_h_LoadInstanciatedPhysicalObject` (kind `ipo`) loads the
  physical object through `fn_h_LoadPhysicalObject` and the RLI through `fn_h_LoadRLI`: a kind of
  its own (`rli`), as the visual sets' RLI tables will reach the same type. The LOD entries
  (`lodrli`) and the colours (`colors`, four shorts read one by one) are copied into native
  arrays and checked by the RLI (pointers through the memo, colours byte-equal). Super-objects of
  type IPO and IPO mirror load their linked object through it. Measured, Arch i686, Menu + 70
  levels in one launch: 0 differences; instantiated physical objects built and checked 4,825
  (9,650 fields), RLIs 4,825 (24,125 fields: one LOD each, its vertex count, pointers and colours);
  super-object linked objects deferred 6,238 -> 1,413 (the sectors); 0 unresolved references, 0
  pointer reads off a slot, 0 wrong targets, every `.gpt` exact. Coverage: level slots reached
  415,283 of 1,505,879 (27.6 %; step 10: 386,351); fix 11,485 of 29,495 (unchanged: no IPO in
  the fix). The option builds with MSVC (Win32, not run). Deferred now (fields the engine has set,
  sweep): physical objects' visual sets and collide sets 28,342 (step 10: 19,868; the IPOs'
  physical objects added), persos 10,912, node parameters
  10,190, sound events in tables 4,709, designer memories 3,928, super-object linked objects 1,413
  (sectors), visual materials 657, 3D data's shadow materials 88.
  **Step 12 measured (01.12.2026): the geometry's layout.** Chosen (user) over the persos, node
  parameters and the small families. Measured (scratch probe on the retail images from every
  physical object the loaders reach, allocation headers and slots, Arch i686, Menu + 70 levels in
  one launch; 0 differences): every type is declared at its retail size, every slot lies on a
  declared pointer field and every declared pointer that is set is a slot, every array's header
  equals its count (a few allocations carry 4 bytes slack): visual set `GEO_tdstVisualSet` 0x18
  (10,960; one LOD each, the word at +6 always 0; RLI table of 0 to 4 `ISI_tdstRLI`, 1,314),
  collide set `tdstPhysicalCollSet` 0x10 (13,601; ZDR 4,050, ZDD 4, ZDE 2, ZDM none), geometric
  object `GEO_tdstGeometricObject` 0x44 (visual 10,958, collision 939): points and normals (0x0C
  each), point materials (5,953 tables, 124,855 game materials), element types and elements, edges
  (4 bytes) and their materials (9,113 game materials); point RLIs and parallel boxes always null.
  Elements used: indexed triangles 0x20 (21,696; 14 without faces), sprites 0x0C (1,606; indexed
  sprite 0x2C, its `GEO_tdstSprite` 0x18 with one sprite each), spheres 0x08 (12; 0x0C each), cones
  0x08 (2; 0x0C each); none of the other five types. Every material pointer of the family targets
  a game material (0x10). Octree `COL_tdstOctree` 0x24 (4,541, the collision geometric objects'):
  root node, `xNbFaces`, element bases (one short per element); nodes `COL_tdstOctreeNode` 0x20
  (168,069, depth 0 to 3), child list of 8 (0x20), face index list: a short count, then element and
  face index pairs of one byte (< 0x80) or two (big-endian, top bit set); the decoded length equals
  the header for all 132,740 lists, every element index in range. The original's console loaders
  (`VSLoad.c` `fn_h_LoadVisualSet`, `CSLoad.c` `fn_h_LoadCollideSet`, `GLI/Specif/load.c`
  `fn_h_LoadGeometricObject`, `fn_h_LoadElementIndexedTriangles`, `fn_h_LoadElementSprites`,
  `fn_h_LoadSprite`, `fn_h_LoadElementSpheres`, `fn_h_LoadElementCones`) give the names; the
  console builds the ZDR's octree at load (`COL_fn_bCreateOctree`, not in the PC exe), the PC image
  holds it: the loader copies it (no console name; checked node by node). No decomp order needed
  (no missing type, no misname). Visual materials (indexed triangles' and sprites' game materials
  hold them) stay deferred with the textures.
  Next: the loaders (`PO/Specif/WideVS.c`, `WideCS.c`, `GLI/Specif/WideGeo.c` or as the module
  split decides), check field by field and the arrays byte-equal, 0 differences on Menu +
  Morb_00, then the sweep.
  **Step 12 done (01.12.2026): the geometry's loaders.** Files as the original's module split:
  `PO/Specif/WideVS.c` (`fn_h_LoadVisualSet`, kind `vs`: thresholds, LOD list, RLI table through
  `fn_h_LoadRLI`), `PO/Specif/WideCS.c` (`fn_h_LoadCollideSet`, kind `cs`: one geometric object
  per zone), `GLI/Specif/WideGeo.c` (`fn_h_LoadGeometricObject`, kind `geo`; the elements
  `fn_h_LoadElementIndexedTriangles` `it`, `fn_h_LoadElementSprites` `sprites` with their indexed
  sprites, `fn_h_LoadSprite` `sprite`, `fn_h_LoadElementSpheres` `spheres`,
  `fn_h_LoadElementCones` `cones`), `COL/Specif/WideOct.c` (`COL_fn_p_stWideLoadOctree`, no
  console name: kinds `octree`, `onode`). `fn_h_LoadPhysicalObject` loads both sets. Arrays
  without pointers are copied element by element (`GAM/Specif/WideLoad.c`: kinds `reals`,
  `indices`, `facelist`, face index lists by their decoded length), pointer arrays element by
  element (kind `pointers`; materials through `fn_h_LoadGameMaterial`); arrays are checked by
  their owner (pointer through the memo, contents byte-equal, pointer arrays element by
  element). Element types other than 1, 3, 7, 9, the points' RLIs and the parallel boxes stay
  NULL (deferred, counted). Measured, Arch i686, Menu + 70 levels in one launch: 0
  differences; checked: visual sets 10,960, collide sets 13,601, geometric objects 11,897,
  indexed triangles 21,696, sprite elements and sprites 1,606 each, spheres 12, cones 2,
  octrees 4,541, nodes 168,069 (face index lists 132,740 built); deferred in the geometry 0 (no
  other element type, no point RLI, no parallel box); physical objects' sets deferred 28,342 ->
  0; 0 unresolved references, 0 pointer reads off a slot, 0 wrong targets, every `.gpt` exact.
  Coverage: level slots reached 1,159,858 of 1,505,879 (77.0 %; step 11: 415,283); fix 17,974 of
  29,495 (step 11: 11,485). The option builds with MSVC (Win32, not run). Deferred now (fields
  the engine has set, sweep): persos 10,912, node parameters 10,190, game materials' visual
  materials 9,478 (step 11: 657; the geometry's game materials added), sound events in tables
  4,709, designer memories 3,928, super-object linked objects 1,413 (sectors), 3D data's shadow
  materials 88.
  **Step 13 measured (01.12.2026): the persos' other parts.** Chosen (user) over the node
  parameters, visual materials and the small families. Measured (scratch probe on the retail
  images, every part of every perso the loaders reach, allocation headers and slots, three levels
  deep; Arch i686, Menu + 70 levels in one launch, 0 differences): every part has one size and
  matches its declared type; no part is shared between persos (the collision sets' lists are).
  Parts set: sector info 5,115, collision set 1,773, dynamics 1,452, sound 2,171, way 387, light
  12, micro 1, cine info 1; particle source, animation effect and magnet never set; every set
  part pointer is a slot.
  - dynamics `MS_tdstDynam` 0x0C: +00 `DNM_tdstDynamics` (slot) of 0x154 (941, base block),
    0x1DC (382, advanced) or 0x338 (129, complex), +04 parsing data 0x1C (slot, no slot inside),
    +08 the used mechanics (no slot). In the dynamics the only slot is the report (+150, 1,249
    set, 0x16C, no slot inside); the identity card (+04) is null in every image (the engine's
    init sets it).
  - collision set `tdstCollSet` 0x68: ZDx lists +00..+0C (0x10: anchor, number of zones;
    elements 0x08: next, geometric object 0x44), activation lists +10..+1C (0x0C anchor; zone
    set encapsulations 0x0C: next, zone set list, index), current activations +20..+2C (zone set
    lists 0x0C; index elements 0x08: next, index); lists shared between persos (ZDx lists 1,891
    references to 1,359). The ZDx geometric objects are not the physical objects' (no memo
    entry).
  - sector info `tdstSectInfo` 0x14: +00 current sector (a super-object, 4,793 set), +04 node in
    sector (0x10, always set: an element of the sector's character list: character, next,
    previous, father = the sector object 0x184), +08 previous position.
  - light `tdstMSLight` 0x40: GLI light +2C (0x100), visual light +30 (0x44), light in sector +34
    (0x10, an element of the sector's light list); no other slot.
  - sound `tdstMSSound` 0x08 (roll-off), way `tdstMSWay` 0x0C (the path null in every image),
    micro 0x08 (+00 a matrix 0x58), cine info 0x180 (+00..+0C four internal structures 0x7C, no
    slot inside): no other slot.
  The original's console loaders give the names (`GAM/Specif/LoadLvl.c` `fn_p_stLoadCharacter`):
  `fn_h_LoadCharacterDyn`, `fn_vLoadCineInfo`, `fn_h_LoadCharacterCollSet` (`fn_h_LoadZdxArray`,
  `fn_h_LoadArrayOfZoneSet`), `fn_h_LoadCharacterLight`, `fn_h_LoadMicro`,
  `fn_h_LoadCharacterWay`, `fn_h_LoadSound`; the console allocates the sector info
  (`fn_vSectInfoAlloc`) instead of loading it. Decided (user): the sector parts (sector info's
  node, the light's node in sector) wait for the sectors (step 14: the sector object 0x184 and
  its character, light, graphic, collision, activity and sound lists); the GLI light stays
  deferred with the lights. The types declared in .c files (sector info, MS light, MS sound, the
  six ZDx list types) go to their headers first (orchestra M77).
  **Step 13 done (01.12.2026): the persos' other parts.** Types from the decomp (M77, under the
  original's `D_<X>_StructureDefine` guards). Files as the original's module split:
  `GAM/Specif/WideDynm.c` (`fn_h_LoadCharacterDyn`, kind `dynam`; the dynamics `dynamics`
  allocated at the size its end flags name, report `report`, parsing data `parsing`),
  `WideCine.c` (`fn_vLoadCineInfo`, `cineinfo`, internal structures `icineinfo`), `WideMicr.c`
  (`fn_h_LoadMicro`, `micro`; its matrix through `fn_p_stLoadMatrix`), `WideWLst.c`
  (`fn_h_LoadCharacterWay`, `way`; the path deferred with the graphs), `WideColl.c`
  (`fn_h_LoadCharacterCollSet`, `collset`), `WideZdx.c` (`fn_h_LoadZdxArray`, `zdxlist`,
  elements `geozdx` with their geometric objects through `fn_h_LoadGeometricObject`),
  `WideAcz.c` (`fn_h_LoadArrayOfZoneSet` `csalist`, elements `zse`; `fn_p_stLoadActivationZone`
  `zonesetlist`, elements `zdxindex`), `WideSnd.c` (`fn_h_LoadSound`, `sound`), `WideLgt.c`
  (`fn_h_LoadCharacterLight`, `mslight`; the visual light through `fn_h_LoadGeometricObject`), the
  sector info in `WideLvl.c` (`GAM_fn_hWideLoadSectInfo`, `sectinfo`: current sector, previous
  position). The PC's single-link lists are linked again element by element (anchor count,
  each element's next; the last element through the memo). Measured, Arch i686, Menu + 70
  levels in one launch: 0 differences; the end flags give the allocated size of all 1,452
  dynamics (scratch probe); checked: dynamics 1,452 (reports 1,249), collision sets 1,773 (ZDx
  lists 1,275, their elements 1,659, activation lists 768, zone set encapsulations 12,693,
  zone set lists 1,430, index elements 1,030), sounds 2,171, sector infos 5,115, ways 387,
  lights 12, cine info 1, micro 1 (the fix's: checked at the first level); 0 unresolved
  references, 0 pointer reads off a slot, 0 wrong targets, every `.gpt` exact. Coverage: level
  slots reached 1,228,941 of 1,505,879 (81.6 %; step 12: 1,159,858); fix 19,604 of 29,495 (step
  12: 17,974). The option builds with MSVC (Win32, not run). Deferred now (fields the engine
  has set, sweep): persos 0 (step 12: 10,912); sector infos' nodes 5,115 and the lights' sector
  nodes 12 (step 14, the sectors), the lights' GLI lights 12; aligned boxes (element type 8)
  230, all in the ZDx zones' geometric objects (the geometry's loader has no aligned box yet);
  node parameters 10,190, game materials' visual materials (with the textures), sound events in
  tables 4,709, designer memories 3,928, super-object linked sectors 1,413, 3D data's shadow
  materials 88.
  **Step 14 measured (01.12.2026): the sector's layout.** Chosen (user). Measured (scratch probe on the retail
  images, every sector a super-object of type sector links, allocation headers and slots, slot
  targets three levels deep; Arch i686, Menu + 70 levels in one launch, 70 ok): 1,413
  sectors, none in the fix, each allocated **0x184**; the decomp declares `SECT_tdstSector` at
  0x88 (fields to +84 as declared, +85..+183 zero in every image; the original engine structure
  ends the PC sector with a 255-byte name in debug and profiler builds, 0x85 + 255 = 0x184:
  asked from the decomp, M78). Every list's anchor (first, last, number of elements) agrees with
  the walk; lists are linked element by element, not arrays (elements of one list in separate
  allocations; 60 character elements and 2 of their super-objects carry 4 bytes of slack).
  - character list +00 (dynamic, elements 0x10: super-object, next, previous, father): 4,793
    elements in 907 sectors, father = the anchor (the sector's address);
  - static lights +0C (single link, 0x08: GLI light 0x100, next): 21,233 in 1,320 sectors;
  - DNM lights +18 (dynamic, 0x10: GLI light 0x100, next, previous, father = the sector +18):
    7 in 7 sectors;
  - graphic interaction +24 (0x0C: level of detail, display mode, sector super-object, next):
    6,815 in 1,136; collision +30 (0x08: sector super-object, next) 2,105 in 964; activity +3C
    (0x08) 5,502 in all 1,413; sound interaction +48 (0x0C: sector super-object, volume, next)
    163 in 102;
  - sound events +54 (0x0C: sector super-object, sound event, next): 201 in 184; the sound
    event is not a `.sna` slot (sound event addresses, as the tables' sound events);
  - sky visual material +80 (0x78, 50 sectors, 7 distinct; its texture inside), fog intensity
    +84 (nonzero in exactly those 50); z far 0 everywhere; virtual, camera type, counter and
    priority (0x3E..0x41) bytes at +7C.
  The original's console loader (`SCT/Specif/Sectload.c`, `fn_h_LoadSector`) gives the name;
  the list elements have its setters (`SECT_fn_vSetCharacterPointerInCharacterList`, ...) but no
  loaders of their own. Types: every element type is declared; the sound interaction element in
  `GAM/Micros.c` (a .c file): into the SCT header first (orchestra M78). Next: `SCT/Specif/WideSct.c`
  (`fn_h_LoadSector`, kind `sector`, the elements one kind per list), super-objects of type sector
  through it, the sector info's node and the light's node in sector through the character and DNM
  element loaders; GLI lights (static, DNM, the lights' own) deferred with the lights, the sky
  material with the visual materials, the sound events with the sound events.
  **Step 14 done (01.12.2026): the sectors (`SCT/Specif/WideSct.c`).** Types from the decomp
  (M78): both interaction elements (activity, sound) in `SCT/Sector.h`; the sector stays declared
  at 0x88: the exe has no sector allocation and no access past +84, so +85..+183 (zero in every
  image) are the writing build's bytes (the original engine structure's debug/profiler sector
  name), not a field: open, not loaded. `fn_h_LoadSector` (kind `sector`) in the original
  loader's form: the declared fields (the sky visual material deferred with the visual
  materials) and the eight lists built through the list macros of the target's list system
  (user, 01.12.2026: lists as the original builds them, per list system): the dynamic lists
  (characters, DNM lights) created and added first (`LST2_M_DynamicAddTail`, father = the native
  anchor), before any element loads what it points to; each static list's elements created,
  added (`LST2_M_StaticAddTail`) and filled in order, or, under `LST2_StaticIsOptimised` (the
  consoles' list system; no fork target uses it, so that branch is not compiled), one table set
  as the list's first element with its count. The anchors' last element and the last element's
  next follow from the macros (the check compares them with the engine's). One kind per element:
  `charnode`, `slight`, `dnmnode`, `graphicint`, `collint`, `actint`, `soundint`, `soundevt` (no
  console loader for the elements; the GLI lights and the sound events deferred). Super-objects
  of type sector load their linked object through it; the sector info's node and the light's
  node in sector through `SECT_fn_hWideLoadCharacterNode` and `SECT_fn_hWideLoadDNMLightNode`: the
  sector the element's father names builds it in its list; an element in no list keeps its links
  as stored. The step-13 lists likewise (separate commit): ZDx lists and zone set lists through
  the macros, the activation lists by the original's insertion in the order of the state's number
  (`fn_vInsertZSEInZoneSetList`, a copy in `WideAcz.c`: the PC engine reads the list linked and
  has none; the optimised branch a table of the family's states), which gives the image's order
  for every list; `fn_h_LoadCharacterCollSet` and `fn_h_LoadArrayOfZoneSet` take the character as
  the original's. Families, states, transitions, prohibits and objects tables still link by
  hand: the decomp declares their anchors outside the list macros (orchestra M79).
  Measured, Arch i686, Menu + 70 levels in one launch: 0 differences; checked: sectors 1,413
  (43,803 fields), character nodes 5,115 (every sector info's node, in a list or not), static
  lights 21,233, DNM light nodes 12, graphic 6,815, collision 2,105, activity 5,502, sound
  interaction 163, sound events 201; the step-13 lists as before; 0 unresolved references, 0
  pointer reads off a slot, 0 wrong targets, every `.gpt` exact. Coverage: level slots reached
  1,297,689 of 1,505,879 (86.2 %; step 13: 1,228,941); fix 19,587 of 29,495 (step 13: 19,604).
  The anchors' last-element slots are set by the macros, not read (sectors 6,033 lists, step-13
  lists level 2,980 and fix 27 slots), so the counts no longer include them. The option builds
  with MSVC (Win32, not run); the sector file compiles clean for x86_64 (gcc, -Wall -Wextra).
  Deferred now (fields the engine has set, sweep): super-object linked objects 0 (step 13:
  1,413), sector infos' nodes 0 (5,115), the lights' sector nodes 0 (12); GLI lights 21,256
  (static lights 21,233, DNM light nodes 11, the lights' own 12), sound events in sectors 201, sky
  visual materials 50; node parameters 10,190, game materials' visual materials 9,546, sound
  events in tables 4,709, designer memories 3,928, aligned boxes 230, 3D data's shadow materials
  88.
  **After step 14 (01.12.2026): families and states through the list macros.** On the decomp's
  original LST2 declarations (M79: `GAM/GAMHandl.h`, `GAM/GAMLst.h`; `tdstFamily`,
  `otObjectFamilyType`): `WideFml.c` builds the family list (`LST2_M_DynamicAddTail`, again each
  level, in a list of its own: on x86 the engine's anchor stays the engine's read; fathers = the
  engine's anchor), each family's states and each state's transitions and prohibitions
  (`LST2_M_StaticAddTail`; a table under `LST2_StaticIsOptimised` for transitions and
  prohibitions; the optimised state list needs the original's reference stack and stays
  unwritten, an `#error` there). The family's objects tables keep the image's links: the retail
  lists are not all well formed (measured: anchors counting past the chain, last tables with a
  next, one table its own next; 10 differences when added again). Sweep: 0 differences
  (families 1,215, states 10,204, transitions 3,588, prohibitions 239, objects tables 881);
  level slots reached 1,298,468, fix 19,594.
  **Step 15 done (01.12.2026): the lights (`GLI/Specif/WideLight.c`).** Chosen (user) over the
  node parameters, visual materials and the smaller families. The original console loader's name
  (`GLI/Specif/LgtLoad.c`): `fn_p_stLoadStaticLight` (kind `light`), one loader for every light
  the images hold: the sectors' static lights and DNM lights (in the list loop and in the DNM
  node's own loader), the perso's light (`tdstMSLight` +2C) and the scripts' light parameters
  (`E_ti_Light`). The PC image holds the light itself (`GLI_tdstLight`, 0x100 as declared): every
  field read at its retail offset, the matrix in place (0x24, 0x58). The z-buffer maps are not
  loaded (the light holds no size for them): deferred, and null in every image (0 deferred).
  Measured, WSL i686 (the Arch box unreachable; same report, `R2_WIDE_REPORT=F python3
  tools/regress.py sweep EXE OUT --frames 30 --batch 70`), Menu + 70 levels in one launch, 70 ok:
  0 differences; lights checked 10,816 (28 fields each; static light elements 21,233, DNM nodes
  12, perso lights 12 now point at them); 0 unresolved references, 0 pointer reads off a slot, 0
  wrong targets. Coverage: level slots reached 1,319,734 of 1,505,879 (87.6 %; before: 1,298,468,
  +21,266: the 21,256 light slots and 10 light parameters); fix 19,594 of 29,495 (unchanged: no
  light in the fix). Deferred now (fields the engine has set, sweep): node parameters 10,180,
  game materials' visual materials 9,546, sound events in tables 4,709, designer memories 3,928,
  aligned boxes 230, sound events in sectors 201, 3D data's shadow materials 88, sky visual
  materials 50. The option builds with MSVC (Win32, not run).
  **Step 16 measured (01.12.2026): the scripts' and designer variables' parameters.** Chosen
  (user): the node parameters. Measured (scratch probe on the retail images, sweep, Menu + 70
  levels): the 10,180 deferred node parameters are sound events 7,386 (not `.sna` slots: the
  `.rts` table's, with the sound events), strings 1,869, buttons 680, waypoints 225, graphs 20;
  the designer memories' 3,928 deferred pointers are waypoints and graphs. Unique objects reached
  (allocation headers and slots): waypoints 3,251 (`WP_tdstWayPoint` 0x14 as declared; the only
  slot the super-object +10, 45 set), graph nodes 2,413 (0x1C), arc lists 2,413 (0x0C), arcs
  2,868 (0x20), every slot on a declared link or pointer; strings 1,673 (82 in the fix), no slot
  inside; graphs 255 at **0x14 in the image**, while the exe's graph is the node list's anchor
  (0x0C: `WPG_fn_hCreate` allocates `sizeof(WP_tdstGraph)` and byte-matches); +0C and +10 are
  slots to the writing build's name and reference section (the original engine structure's
  `m_szNameOfGraph`, `m_szReferenceSection` under its script option), as the sector's tail in
  step 14: not loaded, their slots stay unreached (2 per graph). Buttons point into the fix's
  input entry elements (block 6/0, stride 0x18, unreached so far): the input module's loader,
  not this step.
  **Step 16 done (01.12.2026): waypoints, graphs and strings (`AI/Specif/WideWP.c`,
  `WideGrph.c`).** The original console loaders' names: `fn_h_LoadWaypoint` (`u_LdWP.c`; kind
  `waypoint`: vertex, radius, super-object), `fn_hLoadGraph` and `fn_h_LoadNode` (`u_LdGrph.c`;
  kinds `graph`, `gnode`, `arclist`, `arc`): the graph created with an empty node list, its nodes
  created and added (`LST2_M_DynamicAddTail`) in the image's order before any is filled (an arc
  finds its target linked), then each node's waypoint, types and arc list (created empty, arcs
  added in order); a node reached from an arc loads its graph through its father. String
  parameters copied to their terminator (`fn_vReadStringNode`; kind `string`, checked by
  contents). Node parameters of type string, waypoint and graph and designer variables of type
  waypoint and graph (arrays of waypoints included) go through them. Measured, WSL i686, Menu +
  70 levels in one launch, 70 ok: 0 differences; checked waypoints 3,366, graphs 257, nodes
  2,442 (17,094 fields), arc lists 2,442, arcs 2,908 (23,264 fields), strings 1,869 (7,609 built:
  fix strings are checked at the first level only), designer memories 4,576 (202,244 fields, 0
  deferred; step 4: 3,928 deferred); 0 unresolved references, 0 pointer reads off a slot, 0
  wrong targets. Coverage: level slots reached 1,341,054 of 1,505,879 (89.1 %; step 15:
  1,319,734); fix 19,676 of 29,495 (step 15: 19,594; the fix's strings). Deferred now (fields
  the engine has set, sweep): node parameters 8,066 (sound events 7,386, buttons 680), game
  materials' visual materials 9,546, sound events in tables 4,709, aligned boxes 230, sound
  events in sectors 201, 3D data's shadow materials 88, sky visual materials 50. The option
  builds with MSVC (Win32, not run).
  **Step 17 done (01.12.2026): visual materials and textures (`GLI/Specif/WideVmt.c`).** Chosen
  (user). The original console loader's names: `fn_h_LoadVisualMaterial`, `fn_p_stLoadTexture`
  (`GLI/Specif/load.c`); the console creates both and sets them from their records, the PC's
  image holds both (material 0x78, texture 0xC8, animated texture node 0x0C), read field by
  field. A material's animated textures are a chain of display nodes (the PC's form of the
  console's texture list; kind `atexnode`), each built once in the chain's order (the current
  node one of them). A texture's bitmap, colour table and driver parameters are the texture
  loader's (`GLI_vComputeTextures`, from the textures file; their slots target the GLI module,
  which the relocation sets to NULL): they stay NULL, 0 non-NULL on the engine side. Loaded from
  the game materials, the sector's sky, the 3D data's shadow material (a game material, 0xCC)
  and shadow texture (0xD0), and the level `.gpt`'s text visual material, game materials and
  texture. Measured, WSL i686, Menu + 70 levels in one launch, 70 ok: 0 differences; checked
  visual materials 9,548 (171,864 fields), animated texture nodes 3,061, textures 7,885 (149,815
  fields). 0 pointer reads off a slot, 0 wrong targets. Coverage: level slots reached
  1,380,905 of 1,505,879 (91.7 %; step 16: 1,341,054); fix 21,062 of 29,495 (step 16: 19,676).
  Deferred now (sweep): node parameters 8,066 (sound events 7,386, buttons 680), sound events
  in tables 4,709, aligned boxes 230, sound events in sectors 201. On wide targets the texture
  loader's table (the `.ptx` slots, `GLI_gs_aDEFTableOfTextureAlreadyRead`) must name the native
  textures: with the load path, not this step. The option builds with MSVC (Win32, not run).
  **Step 18 done (01.12.2026): the sound events (`MMG/SNA_wide.c`).** Chosen (user). The engine
  writes a sound event into its slot from the `.snd` file (`SNA_PC_vReadAndRelocateSnd`): (bank
  id, slot) pairs, each slot moved by the block of the `.rts` table's next slot, the slot set to
  `SND_fn_pGetBinEvent(id)`; the `.sna` tables do not name these slots. Wide side: the module
  that owns the `.snd` load reads the file and its `.rts` table (key kind 2) per file, the fix's
  and the level's, before the loaders (`SNA_fn_bWideLoadSoundTable`; a pair whose slot differs
  from the table's is counted bad, the load refused); a sound event field is set from its slot's
  bank id through the sound module's own call (`SNA_fn_vWideLoadSoundEvent`). Loaded: node
  parameters of type sound event, events in objects tables of the sound type, the sectors'
  sound event elements. The engine writes the level's sound events after the level's loaders
  and check ran, so these fields are checked after its `.snd` load
  (`GAM_fn_vWideCheckSoundEvents`, one fenced call in `GAM/Initeng.c`; report line `snd`: both
  tables' slots, reached, bad pairs, fields checked, differences). Measured, WSL i686, Menu + 70
  levels in one launch, 70 ok: 0 differences; sound fields checked 12,296 (node parameters
  7,386, tables 4,709, sectors 201: the deferred count before), every one equal to the engine's;
  `.snd` pairs: fix 281 (all reached), levels 12,025 (reached 12,015), 0 bad pairs, 0 nonzero
  sound fields without a pair. The 10 unreached are 2 each in Bast_10, Learn_31, Mine_10,
  Plum_00 and Plum_10: sound event nodes in script trees no loaded object references (probe,
  Mine_10: the `.sna` slots of the nodes from 0x07907FA0 to 0x07908224 are unreached as well,
  with reached nodes on both sides); they follow the coverage of the scripts. Coverage: level
  slots reached 1,380,905 of 1,505,879 (unchanged: the `.snd` slots are not `.sna` slots); fix
  21,062 of 29,495. Deferred now (sweep): node parameters 680 (buttons), aligned boxes 230. Open:
  the map music (`.gpt` level root, a bank id the engine converts itself) is a global, not a
  level structure: with the globals. The option builds with MSVC (Win32, not run).
  **Step 19, part 1 (01.12.2026): the fix's input actions (`IPT/Specif/WideIpt.c`).** Chosen
  (user): the buttons. A button node parameter points at an entry element of the input
  structure's array (fix block 6/0, stride 0x18). The original console loader's name:
  `IPT_fn_vLoadAllKeyActions` (`IPT/Specif/U_IPTScr.c`): the input structure's array allocated,
  each entry filled with its key word elements (an entry parameter through `fn_pvGetLoaded`, the
  entries loaded before). The PC's fix image holds the array (number of entries at the input
  structure's +700, the array from the fix `.gpt`) and the key word arrays: every entry created
  first, then filled (kind `entry`; key word arrays kind `keywords`, checked by their entry); a
  key word's union holds an entry where the block's table names a slot, else its value.
  Loaded and checked at the fix's load, as the original loads them: before the first level the
  game changes the engine's entries (measured: the pad layout, `IPT_fn_vInitPadMapping`, gives 4
  entries new key word arrays; the options file rewrites 7 key values), so the levels skip them
  and the report has a `fix load` block before the first level. Measured, WSL i686, Menu +
  Morb_00: 138 entries, 3,122 fields, 0 differences; block 6/0 reached 229 of 311 (the 82 left:
  not measured; the key and pad name table `IPT_gd_hKeyAndPadDefine` is a `.gpt` global). The
  option builds with MSVC (Win32, not run); an x86_64 compile of the file stops at the IPT
  headers' retail layout asserts (`docs/PORTABILITY.md`).
  **Step 19 done (01.12.2026): the buttons.** The decomp declares the node's id as the
  original's union (`tduIdInterpret`, orchestra M80/R57); a button parameter is the entry it
  names (`uId.hInputAction`, through `IPT_fn_hWideLoadEntryElement`); the other non-pointer
  parameters are copied into the parameter's dword. The fork's readers of the id (advanced
  settings page, Dreamcast input map) go through the original's macros. Measured, WSL i686,
  Menu + 70 levels in one launch, 70 ok: 0 differences; node parameters deferred 0 (step 18:
  680); entries 138 checked at the fix's load, none built outside the array (9,936 built over
  the 72 report blocks = 138 each); 0 unresolved references, 0 pointer reads off a slot, 0 wrong
  targets; sound fields 12,296, 0 differences. Coverage: level slots reached 1,381,360 of
  1,505,879 (step 18: 1,380,905); fix 21,516 of 29,495 (step 18: 21,062); block 6/0 229 of 311.
  Deferred now (sweep): aligned boxes 230 (element type 8). The option builds with MSVC (Win32
  wide, gate and Dreamcast configurations).
  **Step 20 done (01.12.2026): the aligned boxes.** Chosen (user) over the anchors, globals and
  wide targets. Types in the fork's headers already (`GEO_tdstElementAlignedBoxes` 0x08: list,
  count, parallel box index; `GEO_tdstIndexedAlignedBox` 0x08: min point, max point, game
  material), no decomp order. `GLI/Specif/WideGeo.c` `fn_h_LoadElementAlignedBoxes` (the
  original's console loader's name; kinds `aboxes`, the boxes `iaboxes` checked by their
  element). Measured, WSL i686, Menu + 70 levels in one launch, 70 ok: 0 differences; aligned
  box elements 230 checked (1,380 fields), every box material a game material; 0 unresolved
  references, 0 pointer reads off a slot, 0 wrong targets, every `.gpt` exact; sound fields
  12,296, 0 differences. Coverage: level slots reached 1,381,820 of 1,505,879 (step 19:
  1,381,360); fix 21,516 of 29,495. Deferred now (sweep): none. The option builds with MSVC
  (Win32 wide).
  **Steps 21-24 (02.12.2026): coverage by reachability.** M81 merged (camera and always-active
  anchors in their LST2 declarations; `DCLevel.c` copies the always-active anchor by name).
  Measured (scratch probe on the retail images, Linux i686 in WSL): every block except the
  input block 6/0 is a chain of allocations, each headed by its length in dwords (header
  included), ending 8 bytes before the block's end. From the .gpt roots, following every slot
  allocation by allocation, each unreached slot is either reachable (the engine can read it) or
  in an allocation no root reaches (orphan, never read). Orphans (by design): the FON block's
  freed blocks (2,087 fix slots: a chain from a 4-byte allocation, each block's first dword the
  next one's header), a 0x9048-byte GEO table in the fix (1,026), the 0xB4-byte GEO objects of
  the levels (296 in Morb_00), and a 0x30-byte list in the level's GAM block hung off the .gpt
  dword the engine reads and discards (`eWideRootUnused`, 305 in Morb_00). Loaded:
  - step 21, the font module (`FON/Specif/WideFon.c`, kind `language`, checked at the fix's
    load): the language array and common language from the fix's .gpt, the text arrays and
    texts. 6 languages, 4,207 fields; fix 21,516 -> 25,711.
  - step 22, the object type lists (`GAM/Specif/WideOTyp.c`, kind `otype`): g_stObjectTypes's
    three lists from each anchor's last element, built as the family list. 10,512 built;
    level 1,381,820 -> 1,398,584.
  - step 23, the always structure (`GAM/Specif/WideAlw.c`): the models' list, the arrays the
    original's `fn_vFirstInitAlwaysStructure` allocates (engine objects and super-objects in
    place: the character and super-object loaders split into allocate and fill; the
    generators), each generated always's mind a buffer as the original's
    `fn_vInitMindForAlways` makes it (ported with `fn_ulGetSizeOfMindWithoutAIModel`: the PC
    has neither; kind `alwmind`, 2,696 checked byte for byte and against the image's
    allocation size). Level 1,398,584 -> 1,431,814.
  - step 24, the collision module's two geometric objects (fix roots) and the points element
    (`fn_h_LoadElementPoints`, kind `points`). Fix 25,777 -> 25,803; the fix GEO block has no
    reachable unreached slot.
  Sweep after step 24 (Menu + 70, 70 ok): 0 differences, 0 deferred, 0 unresolved, 0 pointer
  reads off a slot, 0 wrong targets; level slots reached 1,431,814 of 1,505,879, fix 25,803 of
  29,495. MSVC Win32 wide and gate build. Still reachable and not loaded (Morb_00): the list
  back-links the loaders rebuild through the macros and never read (next or previous, father
  and last-element slots of states, arcs, graph nodes, arc lists, character nodes, sectors,
  families, ZDx / zone set / activation lists, object types, always models, AI models: covered
  by the check, not counted); the 3D data's +0x78, +0x9C, +0xB8 (the engine clears them: 0
  deferred); the key and pad name table (block 6/0, 82); the text font and text geometric
  objects (level roots `eWideRootTextFont`, `eWideRootTextGeoObject`: loaded, the text font's
  point array differs once in Morb_00, not committed: the engine likely rewrites it when it
  draws text, unverified); 0x10-byte elements with an exe-side father in the level's GAM block
  (44), small AI allocations (13/0 ~24, 13/1 ~20), the alphabet root.
  **Steps 25-26 (02.12.2026).** Upstream f42b901d merged (Fields.c, cineinfo.c in the original's
  form; FIX #4, #9 re-applied; GAM_types.h CollSet init prototypes take tdeObjectTreeInit, order
  M82). Step 25: the text geometric objects and the magic mirror's geometric object (the root
  named "text font" before: GLI_fn_vDisplayMenuBackground's object, +0x14 its elements). On x86
  the PC's fix and game cameras lie at the mirror object's address and in its points (gdb
  watchpoint): GLI_xAdjustCameraToViewport2 writes their translation into points 3-4 and 22-23
  before the first level, so the object is not checked. Step 26: the key and pad name table
  (`IPT_fn_hWideLoadKeyAndPadDefine`, kind keypad, at the fix's load): 118 records; 82 names are
  image strings, the others raw addresses in the retail exe's .bss (0x556BF8, 0x5797xx-0x579834)
  no retail code names, kept as values (open question, order M83). Sweep (Menu + 70, 70 ok):
  0 differences, 0 deferred; level 1,431,814, fix 25,993 of 29,495; block 6/0 311 of 311.
  Reachable and not loaded in Morb_00, classified (probe): list back-links (step 4's decision:
  states +0xC/+0x18, families +0/+0x14, object types +0, ZDx/zone set/activation lists +4,
  graphs/nodes/arc lists/arcs, sectors' list anchors, character nodes +8, always models +0);
  3D data +0x78/+0x9C/+0xB8 (cleared); the AI models' p_stListOfMacro (+0xC; missing in the
  fork's and the decomp's AI_tdstAIModel: order M84) and its macros, trees, nodes (13/0, 13/1);
  the engine structure's hAlwaysActiveCharactersList (+0x1EC: 0x10-byte elements {super-object,
  next, prev, father}, father the retail exe address 0x5FFA0C, no slot; the engine reads the
  list (AlwAct.c) until the level's desinit resets it: to load next); a_hViewportArray (+0x1D0,
  0x28 bytes): discarded, CAM_fn_vInitCameras replaces it and nothing reads it before (gdb read
  watchpoints, Menu); one string +0x10 (14/0); the alphabet root.
  **Step 27 (06.12.2026): the always-active characters.** The wide loaders followed upstream's
  names first (super-object links as the LST2 Dyn fields, 3D data padding implicit, struct tags).
  The engine structure's hAlwaysActiveCharactersList (+0x1EC first) is loaded from its first
  element through the next ones (`GAM_fn_vWideLoadAlwaysActiveCharacters`, kind `alwact`), each
  node's father the engine's anchor; the check compares super-object, next and previous (the
  engine's father is the retail exe's 0x5FFA0C, no slot). Sweep (Menu + 70, 70 ok): 685 nodes,
  2,055 fields, 0 differences, 0 deferred; level 1,433,113 of 1,505,879 (was 1,431,814), fix
  25,993 of 29,495.
  **Step 28 (06.12.2026): the AI models' lists of macros** (orchestra M84/R60). Measured: an AI
  model's allocation in the images is 0x14 bytes (the PC has no CFast block; order M90), the
  list of macros 8, its array 8 per macro. `fn_p_stLoadListOfMacro` (kind `macrolist`) loads the
  list before the model's scripts (their nodes name the macros), every macro of the array
  remembered first; the model's ucSecondPassDone with it. Sweep (Menu + 70, 70 ok): 0
  differences, 0 deferred; level 1,434,302 of 1,505,879, fix 26,017 of 29,495.
  **Step 29 (06.12.2026): the alphabet root; coverage closed.** `g_AlphabetCharacterPointer`
  (level root `eWideRootAlphabet`) is loaded as a character: no coverage change (the
  character is reached through the hierarchy already), needed for the switch. The 14/0
  slot at +0x10 of a 0x14-byte allocation is a text buffer ("/E109:/E104:" and padding) whose
  tail the image's relocation table lists; the engine reads it as characters: not loaded.
  **Decision (step 4): back-links are not counted.** The loaders rebuild the next / previous /
  father / last-element slots through the LST2 macros and the check compares them, so the
  native objects are complete; the coverage line stays a count of slots read, and the
  reachable slots left are the classified ones above (back-links, the cleared 3D data fields,
  the discarded viewport array, the text buffer). Loading is done; next is the switch.
  **Step 30 (planned 06.12.2026): the switch to 64-bit.** Order of work, each measured:
  - (a) Configurations: CMake accepts a 64-bit compiler when `R2_WIDE_LEVELS` is on;
    `build-linux-x64` (WSL, gcc x86_64, the gate options of `build-linux-wide` without `-m32`)
    and `build-win64` (MSVC `-A x64`, vcpkg x64 SDL3). Measured 06.12.2026 on x86_64 Linux:
    everything compiles except the retail layout asserts (2,089 errors in 10 files: GAM_types.h,
    IPT_Str.h, DNMObsta.h, MGTStruc.h, DNMRepor.h, CsSphElt.c, CollGO.c, CsEltEdg.c, 3dData.c,
    Timer.c). They are decomp files: order M91 (the asserts under a condition that holds on the
    32-bit targets only, in the original engine's fencing).
  - (b) The switch proper: on `WIN64` and x86_64 `LINUX` the wide loaders are the only load
    path. SNA reads each block's image into a buffer the loaders read (no relocation into the
    engine's blocks); the engine's `.gpt` reads (`SNA_PC_ulReadAndRelocateLong` and the root
    reads of `GAM_fn_vWideLoadLevel`) return the native object the memo holds for the address;
    the fix and level roots go into the engine's globals; the x86 check is off (nothing to
    compare against). Fork files only (`MMG/SNA_wide.c`, `GAM/Specif/Wide*.c`), one branch per
    target beside the PC's in the upstream call sites.
  - (c) Pointer-sized integers at run time (`docs/PORTABILITY.md` section 2: 171 + 301 casts):
    fixed as the boot and the sweep reach them; decomp placeholders by order, the original
    engine's interfaces with a pointer-sized type per target in the module header.
  - (d) LP64 `long` (x86_64 `LINUX` only; `WIN64` is LLP64): decided 01.12.2026, the loaders
    store native `long`; the file headers get per-site `LINUX` branches, the float bit tests
    the MTH name `MTH_M_[u]lInterpretFloatAsLong` (07.12.2026, see the `long` on LP64 entry).
    `WIN64` first if LP64 blocks Linux for long.
  - (b) in detail (06.12.2026). The engine fills its globals from the `.gpt` in two forms:
    pointer reads (`SNA_PC_ulReadAndRelocateLong`, e.g. the worlds, the main character, the
    alphabet) and whole blocks read raw then relocated (the engine structure, g_stAlways, the
    object type anchors, the input structure, the fix block, the font general block, the
    animation stacks). `GAM_fn_bWideLoadFixRoots`/`LevelRoots` already read the same stream in
    the same order into the root table (`GAM_tdeWideRoot`, kind + index + address). The switch
    is a fill of every such global from the roots: a pointer root gets the native object the
    memo holds for its address (by the root's kind), a block root is written field by field
    (named fields, retail offsets as constants in the loader files, pointers through the memo).
    Proof on i686 first: a test switch that, after the x86 check, points every engine global at
    the native objects (the relocated ones stay allocated, unused) must give regression states
    equal to the relocated load's. On the 64-bit targets the same fill runs without the
    relocated load (SNA only keeps the images for the loaders).
  - (b) inventory (06.12.2026, GAM/Initeng.c): what the switch fills, by root kind. P = a
    pointer global (native object by kind), B = a block written by fields, V = a value, R = raw
    data without pointers (the loaders' copy serves).
    Fix `.gpt`: P `POS_g_p_stIdentityMatrix` (IdentityMatrix; the engine rewrites its 22
    dwords); P x50 `HIE_g_a_hMatrixStack_backing[1..50]` (MatrixStack); V
    `HIE_g_lNbMatrixInStack` (MatrixCount); P `g_hCollisionGeoObj`, `g_hStaticCollisionGeoObj`;
    B the 0xAC fix block (FixBlock; its first dword is `IPT_g_hEngineMonitoredEntry`); P
    `IPT_gd_hKeyAndPadDefine` (KeyAndPadDefine); B `IPT_g_hInputStructure` (InputStructure; the
    engine keeps its event history, devices, keyboard type and one-pad flag) and P its
    `d_stEntryElementArray` (EntryElementArray); B `FON_g_stGeneral` 0x14 (FontGeneral); R the
    stack table; P x13 the animation stacks (AnimStack: R stacks the engine reads raw; the event
    stack `p_stEvents` is native, WideAni.c) and `GAM_PC_g_p_ulFixInfo`.
    Level `.gpt`: P the fix object table `GAM_PC_g_a_ulFixObject[]` with each super-object's
    patch (FixObject, FixObjectSuperObject, FixObjectMatrix, FixObjectLink: already applied to
    the natives by `GAM_fn_vWideLoadLevel`); P `gp_stActualWorld` (ActualWorld),
    `gp_stDynamicWorld`, `gp_stInactiveDynamicWorld`, `SECT_hFatherSector` and
    `g_hLoadedSuperObjectRoot` (FatherSector), V/P `GAM_PC_g_p_stMapLinkPosList` (MapLinkPosList); B
    `g_stAlways` 0x1C (Always) and its model list anchor (AlwaysModelFirst/Last; the list is
    native); P x4 the fix links (FixLink: written into the fix objects at +4); B
    `g_stObjectTypes` (ObjectTypes; lists native); B `GAM_g_stEngineStructure` 0xC30
    (EngineStructure; the engine keeps its mode, level name list, previous level, exit id, draw
    semaphore and the fix viewport's near; family and always-active lists native); P
    `gp_stLight`, `GAM_PC_g_hMainCharacterSO`, `g_hCharacterLauchingSoundEvents`,
    `g_hTextVisualMaterial`, `g_hTextGameMaterialPub`, `g_hTextGameMaterial`, `g_hTextTexture`,
    `COL_g_d_lTaggedFacesTable`; P/V `g_a_hTextGeoObject[]`/`g_a_xTextElement[]` (TextGeoObject);
    R the stacks' level parts, native events (AnimEvent); P `g_AlphabetCharacterPointer`
    (Alphabet), `GLI_PC_g_p_stMenuBackgroundGeometricObject` (MagicMirrorObject, and its first
    element); V map music (MapMusic, then the sound table's event). Then the `.snd`: sound
    events native (SNA_fn_vWideLoadSoundEvent).
    On i686 a block's layout is the retail one: each slot of the block's dwords is replaced by
    the native object; on the 64-bit targets the blocks need their fields by name.
  - Local helper while order M91 is open: `build-linux-x64` cannot compile in the tree; a
    local copy with the asserts neutralised links (06.12.2026).
  - (e) Done when both 64-bit builds boot and the sweep (Menu + 70) runs without a crash, and
    the regression states (`regress.py` suite reports) equal the 32-bit build's.
    **Done (07.12.2026).** x86_64 `LINUX` (gcc, WSL) and `WIN64` (MSVC `-A x64`, GL3 driver):
    Menu + 70 levels ok, and the regression states of every level, field by field, equal the
    32-bit build's sweep (`--frames 30`; x86_64 since 07.12.2026, `WIN64` since c369c31). The
    last `WIN64` differences were 4-byte `long` meeting 8-byte stores: the sound object handle
    on kill, the input module's copy of the AI parameter union, and the text/caps designer
    variable setters folded into the way point's (DEVIATIONS 75, 77, 80).
  - (f) The 64-bit compiler warnings (08.12.2026). Clean `WIN64` (MSVC) and x86_64 `LINUX`
    (gcc) builds: 278 unique sites, each read with its data flow and classed: A a real
    truncation (an address kept in 4 bytes and used again), B harmless by data (one array's
    pointers compared, constants, small values, unused parameters, the relocated-image paths
    the 64-bit targets never take since their native load is the only one), C a prototype or
    declaration that differs from its definition, D correctness on every target, N noise
    (unchecked `fread`/`fwrite` results, unknown pragmas). Before: A 15, B 153, C 62, D 3,
    N 45. Fixed: the collision geometric objects' extern in `WideSwap.c`; the wave driver's
    virtual voice handle and its stream and transition buffer callbacks (DEVIATIONS 75); the
    save module's pointer arithmetic (DEVIATIONS 81); the fork's duplicate `E_ucDynamic` and
    the regression hook's viewport tag. After: 257 sites, A 2 (the material palette's range
    check on truncated addresses, `GMT/cpagmt.c`, order M112.5, patched locally in the 64-bit
    builds until it lands), B 153, C 54 (order M112), D 3 (missing returns whose callers ignore
    the value; the save-structure overrun in `GAM/Initeng.c`, a branch the 64-bit targets never
    run, order M112.4), N 45. `WIN64` 149 sites, x86_64 `LINUX` 108.
- **`long` on LP64 (Linux, macOS; new 26.11.2026):** the code assumes a 32-bit `long` in file
  headers, `.gpt` dwords and float bit tests (`docs/PORTABILITY.md` section 3). Fixed-width types
  per target in the base headers, or `-m32`-like data models where available; decide before the
  first Linux build, measured with a Linux toolchain then. The first Linux build is i686 (ILP32,
  decided 27.11.2026), so this stays open until x86_64.
  **Decided 01.12.2026 (user): widen like pointers.** `long` fields of level structures are read
  as 4 bytes from the image and stored at native size (sign-extended) by the same loaders; the
  declarations stay. File headers and dword images through `long *` get per-site `LINUX`/`OSX`
  branches (Windows x64 is LLP64: `long` stays 32-bit there).
  **Float bit tests (decided 07.12.2026, user):** one module-owned name instead of per-site
  branches. `MTH/MTH_def.h` defines `MTH_M_lInterpretFloatAsLong(a)` and
  `MTH_M_ulInterpretFloatAsLong(a)`, the counterpart of the original's
  `MTH_M_xInterpretLongAsFloat` and an lvalue like the `*(long *)&f` it replaces: `int`/`unsigned int`
  under `LINUX`, the original's `long`/`unsigned long` in the `#else`. In `MTH_def.h` (only macros),
  not `MTH_flt.h`: including `MTH_flt.h` earlier in a file moves its constants in the VC5 image.
  72 uses in 11 files; the VC5 exe is identical but for the link timestamp. Not float bits, so
  per-site `LINUX` branches: `GLD_bClearDevice`/`GLD_bReleaseViewportAndDevice` (a `short` read as
  a dword: the handle passed as it is), the `GamSave.c` suffix dword, `u_Draw.c`'s `aUv` (read as
  float UVs). `AI_VSN_ulSlotCount` (a `long` read as `unsigned long`) is the same size on LP64.
  Driver interface: `GLI_DRV_vSendSpriteToClipWithColors` reads four 4-byte colours, the engine
  passed `unsigned long[4]`: `unsigned int` under `LINUX` in `GLI/Object.c` (the text sprites),
  the function pointer (`GLI_globals.h/.c`), its binding (`Init_Gli.c`) and the regress hook
  (07.12.2026; before, x86_64 text lost its tint: the selected menu item silver, not yellow).
  AI integer arithmetic (10.12.2026): designer variables and node values hold native `long`, so
  `AI/Operator.c`'s `AI_MTH_M_lAdd`/`lSub`/`lMul` wrap at 32 bits under `LINUX` (the level
  scripts rely on the overflow: the generated `DS1_Gen_PTC_CKS` objects compare sums of
  squares of code addresses; unwrapped, x86_64 showed the "CD missing" screen, PR #3).
  ADPCM driver (12.12.2026, issue #5): the `.apm` header (`SND_pc_tdstHeaderADPCM`, 100 bytes in
  the file, read as it is, the samples behind it) and the decoder state are 4-byte fields:
  `SND_pc_tdxLongADPCM`/`ULongADPCM` are `int` under `LINUX` (`sndadpcm_pc.h`); the mix buffer's
  clear and the decoded memory voices' allocation count `sizeof(long)`. Before, x86_64 played
  no music. Measured with SDL's disk audio, Learn_10 900 frames: RMS per second ~60 (effects
  only) before, ~900-4000 after, as i686 (WSL and the Arch box).
- **Big-endian targets (Wii U):** the data files are little-endian. The choices are byte-swapping
  at load time, which needs type information for every relocated block, or an offline data
  converter. Decide it when Phase 4's portability list exists.
- **Key codes (decided 2026-11-24): DirectInput key codes on every target.** Checked: the
  original engine's key constants are `DIK_` codes (`C_ucKey_1 = DIK_1`, ...) and its script key table (key name -> value, compiled into the level data)
  uses them, with an AZERTY/QWERTY swap table beside it. In the exe IPT indexes the 256-byte
  keyboard state directly with the key values of the entry elements (`IPT_Kwan.c`,
  `IPT_Hist.c`); `ubi.ini` holds no bindings. The input backends map their own key codes to
  `DIK_` (SDL: scancode table in `INO/sdl_ino.c`).
- **Gamepad triggers:** DirectInput puts an XInput gamepad's two triggers on one Z axis, and the
  PC reader turns "Z down" into button 5. Which trigger moves Z which way is unchecked (needs a
  gamepad on the DirectInput build). The SDL backend leaves Z centred and reports the triggers as
  buttons 10 (left) and 11 (right) instead (DEVIATIONS 33).
- **Gamepad data bindings (measured 26.11.2026, corrected 01.12.2026 with an Xbox pad).** The pad
  bindings are IPT entry actions from the fix, read at run time (local tool, Morb_00 loaded, SDL
  build): 138 entries, names not kept in the retail data; pad operands are `JoystickOrPadPressed
  pad action`, axes 4/5/6/7 = X/Y/Z/Rx. A button action is 10 + n, and **`IPT_g_ulPadAndJoyButtonFlag`
  maps n to a device button out of order** (n 0..7 -> button 0, 1, 6, 7, 4, 5, 2, 3; then n -> n):
  on an XInput pad action 10 = A, 11 = B, 12 = Back, 13 = Start, 14 = LB, 15 = RB, 16 = X, 17 = Y.
  The 26.11 reading missed that table and swapped jump and shoot. The retail data, by PC keys:
  - A key / numpad 8 (#10, #15): jump, pad B. Space / numpad 1 (#11, #21): shoot, pad A.
  - Enter / Space (#9): the main menu's confirm (`YAM_GenMenu`), pad A; Backspace (#8): its back,
    pad B; Esc (#7): its back too, no pad operand. In-level menus: up/down (#101, #102) RB/LB,
    confirm/back (#103, #104) A/B (KeyJustPressed entries).
  - Q / Del (#17): camera, Back; W / PgDn (#16): camera, Start; numpad 0 or Back+Start held (#18):
    look. Strafe (#12): LB or Z below -50; #13 Ctrl, #14 Z/Y key validate when #12 does.
  - J (#24): RB. F1 (#22, #23): no pad operand. Two chords #99/#100 (LB+RB, then A/B in sequence).
  - Nothing binds X, Y, the triggers, the right stick or the d-pad; the PC reader never fills the
    point-of-view flags (`C_ulJoyPOV*`).
- **Default gamepad layout (SDL build; user decision 01.12.2026, after the Rayman 3 Xbox layout:
  A jump, X attack, Y look; DEVIATIONS 33).** `IPT/Specif/sdl_ipt.c` rewrites the fix's pad
  operands after the fix is read: A jump, X shoot, Y or LB+RB look, LB/RB camera left/right (and
  the right stick's X beyond 50 %), RT strafe, Start the Esc entry, Back the J entry; menus keep A
  confirm, B back, LB/RB down/up. The d-pad moves the left stick's axes while the stick is at rest
  (`INO/sdl_ino.c`). The DirectInput build keeps the retail bindings. Open: the camera direction
  of #16/#17 checked in play only; what J (#24) and F1 (#22, #23) do in a level.
  **Decided 10.12.2026 (user):** pad buttons are rebound on an in-game page under Port Options
  (the map saved with the options and also written to the ini, where it can be edited by
  hand), SDL build only (the DirectInput build keeps the retail
  bindings); Start gets its own entry, split from Esc (#7), so it no longer goes back in menus;
  B is back in menus only and leaves Backspace's entry (#8) in a level. Design: "Pad
  customisation" below.
  **Measured 10.12.2026 (P1g, Astro_00 and Menu AI dumps, entries #7/#8 by address, entry 0
  = lowest Button address, 0x18 apart):** in a level only the pause menu actor
  (`YAM_GenMenuMap`) tests #7 and #8 (Rayman, the global actor and the rest never do): INTEL 1
  rule 0 opens the pause on #7, its pages' rule 0 leave it on #7 (to INTEL 2), their rule 1
  goes back on #8. In the Menu level #7 is "to the main menu" (Controls page rule 0), #8
  back, #9 confirm. So B in #8 is already back in menus only (no change); Start stays in #7 in
  the levels (open and leave the pause) and leaves it in the Menu level
  (`IPT_fn_vSetPadMenuLevel`, after each level load: the entry read as its `KeyPressed 1`
  operand there).
- **Pad customisation (design 10.12.2026, P1b inventory; SDL build).**
  - *What the original has:* the Menu level's scripts call none of the key-change procedures
    (`OPTION_ChangeActionKey`, `OPTION_ConfigureKey`; measured on the Menu dump, every behaviour of
    every actor): the PC menu has no redefinition page; the scripts only read entry names
    (`Func_GetInputEntryName`, `YAM_GenMenu` INTEL 7, 9, 11, REFLEX 2). The engine's own form is
    `IPT_fn_bChangeIPTValue` (`IPT/IPT_Main.c`, called only by `OPTION_ChangeActionKey`): wait for
    the next key / pad button just pressed and write it into an entry that *starts* with
    `KeyPressed` or `JoystickOrPadPressed`; modes `IPT_C_Duplicate`, `IPT_C_NoDuplicate`,
    `IPT_C_Exchange` (the other entry holding that button gets the old one). The retail entries
    hold their pad operand inside `Or` (`build/ipt_entries_sdl.txt`: #10 `Or Or KeyPressed 30
    KeyPressed 72 JoystickOrPadPressed 0 10`), so the function cannot reach them unchanged.
  - *Persistence:* `IPT_fn_bSaveOptionsInFile` stores entries by name with `pc_bSaveInOptions`;
    the retail fix has no entry names (all 138 unnamed in the Morb_00 dump), so the options
    file holds no binding today. Port Options keeps every value in ubi.ini (`[RAYMAN2]`,
    `GLI_PC_fn_vReadIniString`), so the pad map goes to the same section, one key per action,
    the button by name (`PadJump=A`). **Decided 10.12.2026 (user): the ini is the only store**
    (no copy in the options file). Read at the end of `IPT_fn_vInitPadMapping` (`sdl_ipt.c`,
    `gs_a_stPadBind`).
  - *Bindable actions* (the rules of `gs_a_stPadRule`, ids = the ini key names): jump (#10/#15),
    shoot (#11/#21), look (#18, Y; the LB+RB combination stays fixed), camera left (#17), camera
    right (#16), strafe (#12), pause (Start's own entry, P1g), J action (#24, Back). Eight
    actions; a fork page holds 7 lines (`C_lMaxEntries`, `GAM/GAM_advset.c`: lines 250-850 every
    100). **Decided 10.12.2026 (user):** the page shows the seven others; the J action stays
    ini-only (`PadKeyJ`). Port Options is full in the SDL build (7 of 7), so the page opens from
    a new entry of the original Controls page (Options > Controls, under Calibration).
  - *The Controls page (measured 10.12.2026, Menu dump, `YAM_GenMenu`, model of the options
    page):* the options page (INTEL 3) confirm rule, branch "If dsg17 = 2 Then", writes the
    Controls setup (text array dsg11: [0] title 0x175, [1] Calibration 0x176; line arrays
    dsg12/dsg13/dsg15/dsg16; the entry count) and changes to INTEL 21 (comport C1185BA08).
    INTEL 21 is the Controls page: rule 0 (Button 89d704) to the main menu (INTEL 2), rule 1
    (Button 89d71c, back) rewrites the options page's four entries and returns to it, rule 2
    (Button 89d734, confirm) "If dsg17 = 1 Then" sets up the calibration screen and changes to
    INTEL 23. INTEL 23 (calibration) runs its first statements unconditionally every frame
    (reads the stick, draws the cross) and on confirm writes the Controls setup again (title,
    Calibration) and returns to INTEL 21. Two setups therefore draw the Controls page: INTEL 3
    rule 2 and INTEL 23 rule 0.
  - *Page design (P1e2, P1e3), as Port Options (`GAM/GAM_advset.c`):* after the Menu level is
    loaded, both Controls setups get a third line (text "Gamepad buttons", five languages; the
    setup's entry 1 statements repeated, lines spread as `fn_lEntryLine`), and INTEL 21's
    confirm rule a branch "If dsg17 = 2 Then" with a copy of the setup that opens a fork page
    behaviour, built as the Port Options page's: seven lines `JUMP - A` (the action's name and
    `gs_a_szPadButtonName`), back to the Controls page with the cursor on line 2, the camera
    kept on the Controls page's view (C1's copied camera rule). Confirm on a line calls
    procedure 0x171 with the page's action string; the line then reads "PRESS A BUTTON" and a
    rule without condition (the calibration screen's per-frame form) calls 0x171 with a poll
    action that runs `IPT_fn_bChangePadBind(lBind, IPT_C_Exchange)` and redraws the page when
    it returns TRUE. The poll starts the frame after the confirm press (the press is a
    just-pressed test, so A would bind itself). Leaving the page ends the wait.
  - *Rebind core (P1d):* a fork function beside `IPT_fn_vInitPadMapping`, in the pad branch's form
    of `IPT_fn_bChangeIPTValue` (the same button loop over `IPT_E_PadFirstButton` ..
    `IPT_E_PadLastButton` with `IPT_PC_M_bJoystickButtonJustPressed`, the same three modes,
    exchange by default as `OPTION_ChangeActionKey` uses it), but it writes the rule's pad
    operand wherever it is in the entry's expression (`fn_vReplacePadAction`'s walk). The menu
    entries (#9, #101-#104) are never rewritten: binding the jump to A must not move the menu's
    confirm (controller_2 trap).
- **Gamepad rumble: inventory (09.12.2026; ROADMAP "Later: gamepad rumble").**
  - *Original engine source:* the console input module knows a Rumble Pak only as an accessory
    to detect (`INO_CONT_RUMBLE`, `INO_fn_bIsRumblePakPlugged`; the N64 loader calls
    `osMotorInit`); no motor is ever started, and the AI tables (procedures, functions,
    conditions) have no vibration entry. The PC exe: DirectInput's effect interface declared,
    never created (24.11.2026).
  - *Dreamcast executable:* Sega's vibration library (`pdVib Ver 1.02`), menu texts "Activate /
    Disable Puru-Puru", "JUMP PACK", "VIBRATION PACK". The console's AI table has 16 procedures
    the PC lacks (`dc_scriptmap.py --rows`); console procedure **527** is the vibration request:
    three integer arguments (a, b, c); frequency = max(15, 50Â·min(a, 79) / 79), power =
    min(b, 7), c = 1 sets power 0 (stop); it stores them and raises a request flag. Once per
    frame the engine loop sends a raised request to the pack's port (none: -1) as
    `{unit 1, flag 1, power, frequency, increment 0}` (library start), or stops it when power is
    0. Console procedures 374 and 375 (one per port argument 1 / 2) open the pack and set its
    unit 1's auto-stop time to 2 (library block write); the game also stops the pack in five
    other places (pause and menus, not traced one by one). The options menu's test pulse:
    power -7, frequency 50.
  - *Dreamcast scripts* (`tools/local/dc_rumble.py DCDATA [LEVEL] --calls`, behaviours named by
    each level's `INFO.LOG`): 24 calls in the fix, all in Rayman's model (`YLT_Helico`,
    `CHG_RaymanPaf` hit, `CHG_RayPafEcrase` crushed, `YLT_TonneauFuseeComport` rocket barrel,
    `BNT_RayPafAttendLaMort` death, `YLT_ChuteInfinie` fall, `BNT_DansLeSiegeRusse`,
    `BNT_PafElectrique`, 4 in macros), arguments a 15-79, b 0-7 (once a function result); 112
    calls in 20 of 78 levels (one, `B_TOILE`, Dreamcast-only), all in level actors: planks cracking / exploding and their rumble
    reflexes (`STN_planches`, Nave, Cask, Learn_31, Ski_60, Chase_10), nets, climbing walls,
    bastions, bridges (`DS1_*_Rumble_Rfx`), the rideable shell (`MIC_Obus_Complexe` rodeo,
    destruction, gliding: Astro, Ile, Plum_20, Rhop, Rodeo, Whale_05), the trampoline web
    (`GRP_Touche_Toile`), the pontoon, the Rhop shake (15, 7).
  - *PC data:* the PC's procedure table has no number for it (514 vs 530 entries, the console's
    extra ones unmatched), so **the PC levels carry no rumble calls**; the same behaviours exist
    there without them.
  - *Decided (user, 09.12.2026):* carry the Dreamcast calls over to the PC's matching behaviours.
    On SDL (user, 09.12.2026): power gives the strength, the Dreamcast frequency the mix of the
    low- and high-frequency motors (SDL has no frequency).
  - *Alignment measured (09.12.2026):* the PC trees of the 19 PC levels with calls, dumped in one
    launch (`tools/local/aidump.inc`, now chaining `R2_AIDUMP_LEVELS`), against the Dreamcast
    trees with the calls removed and the console's numbers translated
    (`tools/local/dc_rumble_align.py DCDATA DUMPDIR --table`; key: model name, INTEL / REFLEX
    behaviour index, rule; macros by content). **47 distinct call sites:** 15 in trees equal to
    the PC's, 13 anchored (both neighbours of the insertion point in blocks equal between the
    two trees: sequence match), 19 open: 12 in reflex behaviours only the Dreamcast has
    (`*_rfx_rumble` of the planks, nets, bastions, bridges, climbing walls; the pontoon's reflex
    1), started by code the Dreamcast added (planks: "if Rayman stands on me: rumble, custom bit
    30 on"), and 7 in code the Dreamcast rewrote around the call (Rayman's behaviours 14 and 19,
    the shell's 12, the planks' 1 and 3, the net's 1). The Dreamcast also changed Rayman's
    scripts elsewhere (e.g. `SetAGO` calls), so whole-tree equality is not the test.
  - *Units (Sega's Dragon SDK vibration header `vib.h`, the same pack on Windows CE; public
    archive github.com/Kochise/dreamcast-docs, 09.12.2026):* auto-stop byte n = (n + 1) x 0.25 s
    (0 = 0.25 s, 0xFF = 64 s), frequency byte n = (n + 1) x 0.5 Hz (0 = 0.5 Hz, 0xFF = 128 Hz),
    power 0 none, 1 minimum to 7 maximum. So Rayman 2's auto-stop 2 = **0.75 s**: each request
    vibrates until the script's stop call or 0.75 s, and the scripts' frequencies 15-50 are
    **8 to 25.5 Hz** (the menu test: 25.5 Hz). The Dragon SDK's settings start with a
    "continuous vibration" field and its samples pair continuous vibration with an auto-stop
    time; that flag 1 (bit 0 of the condition's first byte) is that field is read from the field
    order, not stated (KallistiOS names the bit "pulse", by its own account from guesses).
  - *Complete (09.12.2026):* a raw scan of every dword of the fix and the 78 level images for a
    node "procedure 527" (`tools/local/dc_rumble_raw.py`) finds exactly the walk's calls: 24 in
    the fix, 112 in the levels. Sites are keyed by model, so every PC level using a model with
    calls gets them, not only the 19 dumped.
  - *Decided (user, 09.12.2026), the 19 open sites, each by its nearest PC point
    (`tools/local/dc_rumble_view.py`: both trees side by side, nodes named):* all carried over
    with the Dreamcast's own code around the call. Rayman hit (`CHG_RaymanPaf`, PC behaviour
    14): the Dreamcast's If/Else (state 3: 60, 5; else 15, 4) at the start of the PC's branch
    (PC node 366). Rocket barrel (`YLT_TonneauFuseeComport`, 19): its Else branch with (45, 2)
    after the PC's Then branch (PC node 15). Shell gliding (`MIC_Obus_Complexe` 12) at the PC
    rule's start; planks 1 and net 1 before the PC's behaviour change; the plank explosion
    (planks 3) inside the Dreamcast's "if Rayman stands on me". The Dreamcast-only reflexes
    (nets, planks, bastions, bridges, climbing walls: "if Rayman stands on me: rumble (20, 2),
    custom bit 30 on; else if bit 30: stop, bit 30 off"; the pontoon's: rumble (30, 3) /
    stop, under `If8`) carried over as new reflex behaviours, switched on where the Dreamcast
    does (e.g. the net's `ChangeMyComportAndMyReflex` in place of the PC's
    `ChangeMyComport`). So the unit carried over is the Dreamcast's block, not only the call.
  - *Custom bit 30 (measured 09.12.2026, PC dumps of the 19 levels with actor addresses and
    custom bits):* script bit n is mask `1 << (n - 1)` (`fn_p_stCustomBitsProc`,
    `fn_p_stCustomBitsCond`), so bit 30 is `GAM_C_CustBitAIUser3`, which no engine code reads.
    The six models (`STN_planches`, `STN_varappe`, `OLD_ponton`, `STN_filetGI`,
    `STN_pitibastion`, `STN_pont`) never touch it in their own scripts, and no actor has it set
    at load. Other models use bit 30 a lot (773 accesses, on themselves or through `Operator_Ultra`).
    No ultra access that names an actor reaches the six. Of the ultra accesses through a designer
    variable, the 35 variables set at load point at other models; 21 are null at load and are
    set while the level runs (`Alw_Bombe_Model`, `SDZ_SteleAOJ`, `SDZ_EtatAOJ`, `THX_Spielberg`,
    `STN_Spoutz_generator`, `ARG_Gen_Tono_Roule`, `DS1_GEN_PTC_Action`, `MIC_CaisseFlottante`:
    none of them is about planks, nets, bastions, bridges, climbing walls or the pontoon). The
    proof run logs every bit-30 change on the six models' actors.
  - *Reflex switches (measured 09.12.2026, Dreamcast walk vs PC dumps, behaviour references
    resolved to indices on both sides):* on the PC the six models have **no reflex script at
    all**. The Dreamcast gives each two reflexes, an empty one (`*_rfx_void` / `*_Rfx_Vide`, the
    script's initial reflex in all six) and the rumble one. Switch on: the five "stands on me"
    models replace the PC's `ChangeMyComport(X)` by `ChangeMyComportAndMyReflex(X, rumble)`,
    with the same X and the rest of the tree equal (planks INTEL 6, net INTEL 1, climbing wall
    INTEL 2, bastion INTEL 1, bridge INTEL 8). Switch off (back to the empty reflex), the same
    replacement: net INTEL 3, climbing wall INTEL 5, bastion INTEL 5, bridge INTEL 5; the planks
    never switch off. The pontoon inserts `ChangeMyComportReflex(rumble)` at the start of
    INTEL 1's Then branch (PC node 6). Its rumble reflex's rule 1 switches back to the empty
    reflex when the animation ends. The Dreamcast also rewrote the rest of that rule (custom bits
    18 / 17 replaced by a change to behaviour 3), which is not rumble and is not carried over.
    So the fork adds per model a reflex script of two behaviours (empty, initial; rumble),
    swaps the procedure node at the switch sites and adds the reflex reference.
  - *Anchored sites read (09.12.2026, both trees side by side, every node outside the call
    compared):* the alignment's anchored list holds **9 sites, all in Rayman's model, each in
    the same statement list on both sides**: `YLT_Helico` (INTEL 4) PC nodes 35, 73, 104, 121
    (the tree's only other difference, node 202, is another actor's designer variable number,
    far from the calls); `CHG_RaymanPaf` (14) PC nodes 420, 575, 653 (after the rewritten
    If/Else already decided; the other differences, an added `SetAGO` at the start and other
    actors' variable numbers, lie outside these lists); `CHG_RayPafEcrase` (17) PC node 19;
    `BNT_RayPafAttendLaMort` (21) PC node 30. The earlier count of 13 also held 4 calls whose
    sequence match found no anchor. They are not anchored: `CHG_RayPafEcrase` (17): the
    Dreamcast adds an Else branch to the PC's `If2` (elapsed time) holding only the call
    (50, 7, start), the same form as the rocket barrel's decided Else. `BNT_RayPafAttendLaMort`
    (21): the Dreamcast rewrote the rule's end. PC: "if action X ends: `ProposeAbsoluteSpeedY`
    2.5; `If8` action Y ends: dust (four `SetAGO`)". Dreamcast: "if `BNT_St_ry_mortpiranha_cycle1`
    ends: `If8`: rumble (30, 3), dust; else if `BNT_St_ry_na_mort_cycle` ends:
    `ProposeAbsoluteSpeedY` 2.5, rumble (15, 3); `If8` `BNT_St_ry_mortlave_cycle1` ends:
    rumble (20, 3)" (state names from the level's `INFO.LOG`). Which PC states X and Y are is
    not measured (the PC dump holds state addresses only); the third state has no reference in
    the PC rule. Tool fix: `dc_rumble_align.py` printed every earlier anchor note of a tree on
    each line; now one note per call (`build/aidump_rumble2/align.txt`, same 9 anchored, 54
    equal, 72 open call lines over the 19 levels).
  - *Decided (user, 09.12.2026: "do it like ubisoft would have done it"):* the 4 unanchored
    calls are carried over as the Dreamcast's own code, as the 19 open sites. Measured first:
    Rayman's family has 312 states on the PC and 313 on the Dreamcast (a contiguous array of
    0x20-byte states, the extra one last: `IKI_STA_Grimace`); over all 35 sequence-matched
    `ActionRef` nodes of his trees (18 different states, indices 17 to 275) the PC's list index
    equals the Dreamcast's array index (`tools/local/aidump.inc` prints each actor's family
    states, `STATES family count addresses...`; `tools/local/dc_rumble_states.py`). So PC X is
    `BNT_St_ry_na_mort_cycle` (87), Y is `BNT_St_ry_mortpiranha_cycle1` (158), and
    `BNT_St_ry_mortlave_cycle1` is the PC's state 163. `If2` / `If8` are random gates
    (`fn_p_stIfKeyWord`: skip unless `gcGlobAleat & 1` / `& 7` is 0; one value per frame, the
    conditions here have no side effect), and an actor is in one state at a time, so the
    Dreamcast's rewritten end of `BNT_RayPafAttendLaMort` does what the PC's does (upward speed
    when `na_mort_cycle` ends, dust one frame in 8 when `mortpiranha_cycle1` ends) and adds
    only the rumble: (30, 3) with the dust, (15, 3) with the speed, (20, 3) one frame in 8 when
    `mortlave_cycle1` ends. The fork replaces the PC rule's end by the Dreamcast's block (an
    inserted `ActionRef` node names a state by its family index). `CHG_RayPafEcrase`: the
    Else with its call is added to the PC's `If2`.
  - *Macro identity (09.12.2026):* `aidump.inc` prints each model's macro array (`MACROS base
    count`, `MACROSIZE` 8), so a macro's model index is (address - base) / size; the Dreamcast's
    model holds the same form (list entries of 8 bytes: init and current script).
    `dc_rumble_align.py` now keys macro sites by (model, macro index) on both sides and compares
    macro references (`MacroRef` nodes) by that index instead of skipping them. Result over the
    19 levels: every macro site the content search had placed is the PC macro of the same index
    (`MIC_Obus_Complexe` 7, 8, 19; Rayman 30, 38, 61: equal trees), and Rayman's macro 7, which
    the content search could not place, is now anchored: the call (30, 0, stop) goes first, PC
    node 0, depth 1; both trees have 49 nodes outside the call, the same statement list, and
    differ only in another actor's designer variable number (31 / 29, three references, the
    shift already seen in `YLT_Helico`). Alignment now 10 anchored, 54 equal, 71 open call
    lines (`build/aidump_rumble2/align.txt`); the site table's macro rows carry the model's
    macro index.
  - *Default (user, 09.12.2026, after the play test):* `R2_RUMBLE` on by default, so releases
    ship it; the regression gates build with `-DR2_RUMBLE=OFF` and keep their baselines (their
    existing build folders keep the cached off).
  - *Core (U1, 09.12.2026; define `RAYMAN2_RUMBLE`, CMake `R2_RUMBLE`, off by default):*
    `fn_p_stRumbleProcedure` (`GAM/Specif/Rumble.c`) is the console's procedure 527 at a row past
    the PC's (514; 515 in Dreamcast mode, past its dummy row, where `DCConv.c` now maps 527), so
    no PC row moves. It keeps the request; `GAM_fn_vSendRumble` sends it once per frame at the
    end of `fn_vOneTrame` (several fixed steps in one frame: the last request wins, as the
    console's flag); `fn_vSetEngineInPaused` stops the motors. `INO_fn_vRumble`
    (`INO/INO_rumble.h`, SDL branch in `INO/sdl_ino.c`; the DirectInput branch is empty) drives
    every pad port's gamepad, since IPT reads every pad port (`IPT_E_Pad00DeviceEvent` + n).
    Mapping: strength = power / 7 (since the play test of 09.12.2026: 30 % at power 1, rising evenly to 100 % at 7; user: "a little too weak"), the high-frequency motor's share = (frequency - 15) / 35,
    duration 750 ms (auto-stop 2). Proof: GL3 full run of the rumble-on build = before, 75/75
    (no level calls it yet). **Settled 10.12.2026 (R1):** the console's handler of 527
    (`8c030820`) computes the frequency in integers: `mul.l` 50Â·min(a, 79), then the compiler's
    unsigned divide routine (`div0u`/`div1`, `8c0679f4`) by 79, truncated; its clamps are unsigned
    (`cmp/hi`), so a negative a gives 79 and a negative b gives power 7 (the options page's test
    pulse, power -7, vibrates at full power). The fork now clamps unsigned too. **Stop sites
    named (R1b, 10.12.2026):** `8c045b80` is the console's `GAM_fn_vAskToChangeLevel` (same
    `'$'` submap/entry parse as `GAM/Basic.c`); the fork now stops there too (call log: pause
    in Morb_00, Quit, Yes: "ask menu" then a stop in Morb_00; gate 5 identical). `8c03064e` is
    the options page's vibration on/off item (its callers toggle the setting byte `8c0c5190` and
    clamp the test pulse's frequency 15..50 and power 0..7): the fork's counterpart is
    `GAM_fn_vSetRumble` (off stops already). `8c04ee88` resets the port and re-detects the pack
    (Dreamcast hot-plug; SDL reports removal itself) and `8c0652e0`/`8c06536c` stop the pack
    before a memory-card write (`vm_backup.c`, `ICONDATA_VMS`; the maple bus is shared): both
    are console hardware, no PC counterpart. Measured map: the pack stop routine `8c0db69c(port)` (start `8c0db66e(port,
    params)`, port global `8c2d20d0`, -1 = none) is called by the per-frame send (power 0) and at
    five other sites: `8c03064e` (takes an on/off byte; stops when set), `8c045b80` (called by
    procedure 375's handler `8c02fbba`, a case of a multi-procedure handler near `8c0303d4`,
    `8c0499dc`, `8c04ee88`, `8c06e66c`), `8c04ee88` (twice: stops, sets the port to -1, and runs
    the pack detection `8c05c036` again; called from procedure 375's handler and from the frame
    function at r2dc line 69484/69546), and the pair `8c0652e0` / `8c06536c` (same prologue,
    called from `8c066576`). The pause stop is a fork choice (U1), not one of these sites; the
    Dreamcast-mode build (`R2_DREAMCAST_LEVELS`) compiles again (D1, 10.12.2026: the
    super-object's link fields and the texture struct's tag had been renamed upstream). Its
    first suite (`build/regress/d1_dc`, the baseline from now on): Morb_00 and Water_10 run to
    the end, the Menu ends 0xC000041D at frame 1159, Ski_10 (404) and Boat01 (512) fault
    0xC0000005; no earlier suite of this build exists to compare.
  - *Entry (U2, 09.12.2026):* `GAM_fn_vSetRumble` (off: requests are dropped, the motors stop at
    once), ubi.ini `Rumble` (default 1), Port Options entry 6 of 7 (text 19007, "RUMBLE - ON/OFF"
    in five languages, drafts), the page's maximum. Page run: entry 6 confirmed writes `Rumble=0`,
    the other keys unchanged; suite of the rumble build unchanged.
  - *Site table (U3, 09.12.2026):* `GAM/Specif/RumbleSites.h`, generated by
    `tools/local/dc_rumble_align.py DCDATA DUMPDIR --c` (numbers and model names only): the 24
    equal and anchored sites (17 in Rayman's model in the fix, 7 in level actors:
    `MIC_Obus_Complexe`, `GRP_Toile_Trampoline`, `SUN_Rhop_MK1`), each with its tree's PC node
    count, the node the call goes before, its depth and its argument nodes in PC numbering (one
    argument is an expression, Rayman's behaviour 23: `Int((1 - dsg35 / 1500) * 7)`; dsg35 is
    the same variable on both sides, used at the same four places of the equal tree).
    `GAM_fn_vRumbleAfterLoad` (end of `fn_vInitLevelLoop`) walks the dynamic world as the
    advanced settings do, finds each actor's model by name, and gives each tree with sites a
    new node array with the calls inserted, the cached node skips cleared (the interpreter
    recomputes a zero skip on first use: `AI/Cond.c`, `AI/Intell.c`). A tree whose node count
    is not the measured one is left alone. Fix trees once (kept); level trees at each load (the
    previous level's freed). A macro's current script follows its init one when they were the
    same array. Proof: a local log in a full run showed every site's tree patched where its
    model loads (Rayman's 11 trees in every level, the shell in 10, the web and Rhop in 1) and
    2168 calls; the build without the log = before, 75/75. Left for U4: the 4 unanchored and
    the 19 open sites.
  - *Rayman's blocks (U4a, 09.12.2026):* the table is now one form, "PC nodes [b, e) replaced
    by the Dreamcast's nodes" (`tools/local/dc_rumble_patch.py DCDATA DUMPDIR`, which replaces
    the `--c` output of the alignment tool): an insertion for each measured call, and the
    decided blocks, given by their node ranges in the tool: behaviour 14 (hit If/Else, before
    PC node 366), 17 (Else of the `If2`, before 20), 19 (rocket barrel Else, before 15), 21 (PC
    nodes 33-102, the rule's end, replaced by the Dreamcast's 37-126). A patch node is copied
    from the PC node it matches (the two ranges sequence-matched with state references
    compared by family index; pointer nodes a deeper block leaves unmatched paired in order
    with the PC range's nodes of the same type when the counts agree: the four
    `GameMaterialRef` of 21), else written: the vibration procedure, a state of the actor's
    family by list index (21: 87 `na_mort_cycle`, 163 `mortlave_cycle1`), a macro of the model
    by index, or a value in PC numbering. The tool checks that the patched PC tree has no
    difference to the Dreamcast tree that holds a call. New dumps with states:
    `build/aidump_rumble3` (the 19 levels and the Menu; `aidump_rumble2` had no `STATES`).
    28 patches. Proof: full run = before, 75/75; Rayman's trees dumped from the rumble build
    (`tools/local/dc_rumble_check.py`): 9 of 12 equal to the Dreamcast's with the calls, the
    other 3 (behaviours 4, 14, macro 7) differ only outside the calls (other actors' variable
    numbers, the added `SetAGO`), as measured before.
  - *Level actors' blocks (U4b, 09.12.2026):* shell gliding (`MIC_Obus_Complexe` 12): only the
    call, at the rule's start (the Dreamcast's three `SetAGO` before it are not rumble); planks
    1: the call and "custom bit 30 on" before the PC's `ChangeMyComport`; planks 3: the
    Dreamcast's "if Rayman stands on me: rumble (50, 4), bit 30 on" before the PC's last two
    statements (the PC's `FactorAnimationFrameRate` and `ChangeMyComport`, which the
    Dreamcast's rule no longer has, are kept); net 1: the call before the behaviour change (the
    switch to `ChangeMyComportAndMyReflex` is U4c). 32 patches. Proof: full run = before except
    Nave_15 `world.game` (custom bits) from frame 2957, 446 of 901 frames, every other field
    equal; a Nave_15 run of 4060 frames, rumble build against the same build without rumble:
    differs from frame 254 (`world.game`), identical when bit 30 is masked out of the digest
    (local probe). So the only change is the planks' bit 30, which nothing reads until U4c.
  - *Reflex scripts and switches (U4c, 09.12.2026):* the table also holds the six models'
    Dreamcast reflex scripts (`dc_rumble_patch.py`, `REFLEX_MODELS`; read with
    `tools/local/dc_rumble_rfxscript.py`): two behaviours each, the empty one (no rules) and
    the rumble one, action table of 3 entries as the Dreamcast's; the planks, net, bastion,
    bridge and climbing wall share one 26-node rule ("if Rayman stands on me: rumble (20, 2),
    custom bit 30 on; else if bit 30: rumble stop, bit 30 off"), the pontoon has two (rumble
    (30, 3) on / stop; at the animation's end back to the empty reflex). At load each such model
    gets the script (only if its data has none: the Dreamcast levels keep theirs) and each of
    its actors a reflex of it in the initial behaviour (`fn_p_stSimulateAllocIntelligence`,
    `fn_vReinitComport`, as a copied mind's). The script hangs on the minds only, not on the
    model, so a copy of the model made while the level runs is sized and made as before.
    Level-made memory is freed at the next level load (only real loads run the after-load; a
    death goes through the dead loop, which resets the reflex to its initial behaviour).
    Switch sites: the whole tree's differences (`SWITCH`), each a call or `ChangeMyComport` ->
    `ChangeMyComportAndMyReflex` plus the reflex behaviour reference, or the pontoon's inserted
    `ChangeMyComportReflex`; the pontoon INTEL 1's other differences (custom bits 18 / 17 vs a
    behaviour change, not rumble) are left as the PC has them. Behaviour references compare as
    (script, index) on both sides. Custom bit 30 is mask `0x20000000` (bits count from 1). The
    reflex rules hold procedures and conditions only, no action, so the reflex never makes the
    engine skip the actor's intelligence for the frame. Load walk: the inactive dynamic world
    too. 50 patches, 6 scripts, 7 rules. Proof: full run with bit 30 masked out of the digest
    (local probe) = the build without rumble, 75/75; the probe's bit-30 change log equal on
    both except 16 changes on `STN_planches` (the only model whose bit 30 changes in the
    runs); trees dumped from the rumble build (Nave_10, Cask_30, Chase_10; the dump hook now
    prints a mind's own reflex script): every switch tree and reflex rule equal to the
    Dreamcast's, except the planks' 3 and the pontoon's INTEL 1 (the differences above).
  - *Proof (U6, 09.12.2026):* built off (the gates' default) the code is not compiled; built in
    with Port Options Rumble off or no gamepad only the sending is skipped (state as with
    rumble on: the full runs above). Call log (local probe in the procedure, full run of the
    rumble build): 2788 requests, by model and arguments: Rayman 2174 (hits, crushes, death,
    helicopter, falls, the rocket barrel), the rideable shell 575, the planks 39 (31 starts
    (20, 2), 8 stops). Play build for the user's test: `build-rumble` (GL3, High FPS, rumble),
    deployed as `Rayman2_rumble.exe`.

- **Direct3D 6 driver:** 26 of its 130 functions do not match their original bytes yet; which of
  them behave differently is unchecked.
- **Memory:** PSP has 32-64 MB in total. Measure MMG's block budgets per level before
  committing to that port. Precedent for textures: the consoles' texture cache (preload list,
  fetch on first use, upload at the blank; "Console renderers in the original engine" above)
  instead of the PC's upload of every texture at level load.
- **Console renderers (new 27.11.2026).** The plan puts GX2 / GU drivers behind `GLI_DRV`
  (CPU transform and clipping, as on PC); the original put console GPUs behind GLI's public
  functions with hardware transform and converted data, because the N64's CPU could not do the
  work. Wii U (three 1.24 GHz cores): `GLI_DRV` is likely enough. PSP (333 MHz): measure the CPU
  transform there first; if too slow, the original's console form (GU hardware transform,
  converted geometry, texture cache) is the precedent. Decide at the PSP step.
- **Converted data (precedent, 27.11.2026):** both consoles ran on offline-converted level data
  (console element types, native texture formats, the cartridge binary format). This backs the
  converter option of "64-bit data" and "Big-endian targets" above.

## OpenGL driver (planned 27.11.2026; Phase 5 step 6)

**Decided (user, 27.11.2026).**
- OpenGL 3.3 core profile (shaders, vertex buffers); it runs on every desktop target, macOS
  included (core profiles up to 4.1 there). GLES is not in this step.
- Targets: Windows x86 first (the measuring point, beside Direct3D 6), then Windows x64, Linux,
  macOS, each with its step (x64 and Linux need step 8's prerequisites).
- Display modes, windowed and fullscreen behave as the Direct3D 6 driver's, through SDL: a real
  mode switch for fullscreen, the windowed variants as DX6's.
- The renderer stays switchable: `GLI_DllFile` (`GliDX6`, `GliGL3`, ...) picks the driver at start, as
  the retail game picks its DLL.
- Original engine style throughout (Rules 5): names, comments, file layout, platform fences.

**Shape.** A driver folder `GliGL3vf.dll/` beside `GliDX6vf.dll/`, laid out as it (`src/clip`,
`core`, `device`, `driver`, `render`, `texture`; `include/GliGL3vf/`), `GLI_DllFile=GliGL3` (file name
`dll/GliGL3vf.dll` through `GLI_fnv_SetDllFileName`; not `GliOGL`, see Platform glue). It implements
the same 42 entry points (`GLI_DRV_*`, the names `GLI_fnl_InitDll` binds), the same callbacks
(`GLI_DRV_lSetCommonFct`: `CompressTex565`, `CompressTex4444`, `CompressTex1555`,
`DivideBitmapSurfaceBy2*`, `TmpMalloc`, ...) and data blocks (`GLI_DRV_lSetCommonData`). The
engine side (`GLI/Init_Gli.c`, the `GLI_DRV` interface) does not change. Every behaviour is taken
from the Direct3D 6 driver (no other GL code is used as a reference).

**What is shared with the Direct3D 6 driver.** Most of the DX6 driver is not Direct3D: of its
5.900 lines, the clip pipeline (`src/clip`, 2.160 lines) has Direct3D in two files only
(`clip_staging.c`: the `DrawPrimitive` calls; `GLI_DRV_xSendListToViewport.c`: render and
texture-stage states), the texture conversion (`src/texture`) mostly works on the engine's
bitmaps. The vertices it builds are pre-transformed (`D3DTLVERTEX`: screen x, y, z, `rhw`,
colour, specular with the fog factor in its alpha, u, v), drawn as triangle and line lists. The GL
driver reuses those files instead of copying them: the Direct3D calls at their sites go behind
driver-owned names with one branch per driver (Platform glue: `GLI_DRV_M_*` macros in a driver
header, the Direct3D 6 branch expanding to the same call, so byte-neutral under VC5 and a decomp
order), and the GL driver supplies its branch. `D3DTLVERTEX` and the few Direct3D constants the
shared files use get a declaration of their own on non-Windows targets (in the driver header, not
a `d3d.h` stand-in).

**Mapping, entry point by entry point** (Direct3D 6 -> GL 3.3 / SDL3):

| Entry points | Direct3D 6 | GL driver |
|---|---|---|
| `xInitDriver`, `vCloseDriver`, `lGetDllInfo`, `vGetStats` | DirectDraw + Direct3D 3 device, caps | GL context on the window `GAM/sdl_main.c` owns (`SDL_GL_CreateContext`, 3.3 core), GL functions through `SDL_GL_GetProcAddress` into a driver-owned table (no third-party loader), one shader program, one vertex buffer |
| `fnl_EnumModes`, `fn_lGetAllDisplayConfig`, `hChangeMode`, `vReadaptDisplay` | `DirectDrawEnumerateExA`, `EnumDisplayModes`, `SetDisplayMode` (16 bpp) | `SDL_GetFullscreenDisplayModes`, `SDL_SetWindowFullscreenMode`; the modes reported as the engine expects them from DX6 (bit depth: open, below) |
| `bPrepareForGliWindowed`, `vPrepareForGliFullScreen`, `vActivateGli`, `bWindowedModeIsOptimized`, `vOptimizedWindowedMode`, `vNonOptimizedWindowedMode` | cooperative level, clipper, back buffer per mode | `SDL_SetWindowFullscreen`, window size; the windowed variants as DX6 reports them |
| `bBeginScene`, `bEndScene`, `vClearDevice`, `vClearZBufferRegion` | `BeginScene`/`EndScene`, `Clear`, region clear | no-op / `glClear`; region with `glScissor` |
| `vFlipDevice`, `vFlipDeviceWithSyncro` | `Flip`, `WaitForVerticalBlank`, `GetFlipStatus` | `SDL_GL_SwapWindow`, swap interval for the synchronised flip |
| `bLockDevice`, `bUnlockDevice`, `vWrite16bBitmapToBackBuffer` | surface `Lock`/`Blt` of 16-bit pixels | the 16-bit bitmap uploaded as a texture, drawn as a full-screen quad (`bLockDevice` is never called by the exe) |
| `vDownLoadTextures`, `vUnLoadTextures`, `lGetSizeOfTexture`, `vDoOpaqueTextureSelection` | texture surfaces in the formats DX6 enumerated (565 / 4444 / 1555), colour key on the surface | `glTexImage2D` with `GL_UNSIGNED_SHORT_5_6_5`, `_4_4_4_4_REV`, `_1_5_5_5_REV` (`GL_BGRA`), the engine converting through the same callbacks; mip levels from `DivideBitmapSurfaceBy2*`; colour key as discard in the shader |
| `xSendListToViewport`, `xSendElementTIToClip_TRIANGLES`, `xSendSingleTriangleToClip_TRIANGLES`, `vSendSingleLineToClip`, `vSendSpriteToClip*`, `xClearViewingList`, `vAddBlackPolygon`, `vNoBlackPolygon`, `vSetClipWindow`, `vSetZClip`, `vComputeFogEffect` | shared clip pipeline, `DrawPrimitive(TRIANGLELIST / LINELIST, TLVERTEX)` | same clip pipeline; the staged vertices into the vertex buffer, drawn as `GL_TRIANGLES` / `GL_LINES` |

Render states DX6 sets (counted in its sources) and their GL form: alpha blend `SRCALPHA` /
`INVSRCALPHA` -> `glBlendFunc`; alpha test `GREATEREQUAL` -> shader `discard` with the reference as a
uniform; colour key -> shader `discard`; Z enable / write / `ZFUNC` -> depth state; vertex fog
(specular alpha, `FOGCOLOR`) -> shader mix; texture stage `MODULATE` / `SELECTARG1` of texture and
diffuse -> shader switch; `WRAP` / `CLAMP` -> sampler wrap modes; linear min/mag/mip filter ->
sampler filter; cull none; specular off. The vertex shader rebuilds the clip position from screen
x, y, z and `rhw` (perspective-correct texturing and fog); Z keeps DX6's [0, 1] depth meaning.

**Shader files (28.11.2026).** The shaders are files, `GliGL3vf.dll/shaders/GLI_TLVertex.vert` /
`.frag` (driver-neutral names: they serve the Direct3D 6 driver's pre-transformed vertices, so
every GL driver can share them, as GliGL3 shares the clip files). They carry no `#version` line:
each driver passes its own first (`glShaderSource` with two strings; GliGL3 `#version 330 core`,
a GLES driver would add `precision mediump float;`). The build embeds them as string literals
(`shaders/embed.cmake` writes `gen/GliGL3vf/GLI_Shaders.h`, rebuilt when a shader changes), so a
driver finds no file at run time. Measured: the GLSL the driver compiles is the former text
(apart from the files' head comment); suite `--gl3` = `base_modern`.

**Threads.** A GL context belongs to one thread. The GL driver runs only with the SDL backend
(`USE_SDL`: engine loop on the main thread, as the consoles; the window thread never renders).
`GliGL3` with the Win32 window and engine thread (`pc_winmain.c`) is not supported; selecting it
there gives the existing "driver not found" path.

**Linking both drivers into one image.** The two drivers export the same `GLI_DRV_*` names and
share the clip files, so they cannot both be linked in under those names. **Decided (user,
27.11.2026): switchable as it is**, as the original PC: GL drivers are driver modules
(`dll/GliGL3vf.dll` on Windows, built by CMake beside the exe; a shared object on Linux and macOS,
loaded through the DLL fallback of `GLI_fn_hLoadDriver`, which gets an SDL branch
(`SDL_LoadObject`) beside its Win32 one). DX6 stays linked in. No renames; the shared files compile
once per module. Several GL drivers are planned, one after another: **`GliGL3`** (3.3 core) now,
`GliGL4` and later versions as drivers of their own beside it, sharing the clip files the same
way. Linked-in GL (`USE_GLI_GL`) only where a target has no driver modules.

**Measuring.**
1. Regression: the suite with `GliGL3` against `base_modern` must be unchanged. This checks the
   claim that the hashed state does not depend on the renderer: `drv.2d` counts the 2D sends on
   the exe side (`fn_vAddSends`), before the driver; the paths where the driver feeds back
   (mode list, texture sizes, flip timing) are the suspects if it changes.
2. Screenshots: `tools/run.py --shot` at fixed frames of the five suite scenarios, DX6 and GL,
   compared by a small diff tool (per-pixel tolerance for filtering and dithering; report
   differing pixel share per image). New tool, public (`tools/`).
3. `/W4` and an ASan suite over the driver, as for the sound drivers.

**Sub-steps (one per session).** The user asked for 6a-6d in one go (27.11.2026).
- 6a. **Done** (fork a4d8015, then the same text from the decomp: private 47af826, merged): the
  74 Direct3D calls of
  the shared files behind `GLI_DRV_M_SetRenderState`, `_SetTextureStageState`, `_SetTexture`,
  `_DrawPrimitive` (`GliDX6vf_State.h`; `USE_GLI_GL` branch: `GLI_fn_v*` of the GL driver). Shared:
  `src/clip` (all), the render-state helpers, `GLI_DRV_vDoOpaqueTextureSelection`, and every file
  without device calls (common functions and data, texture format and cost helpers, the entry
  points that only call the device layer: `hChangeMode`, `bPrepareForGliWindowed`,
  `vActivateGli`, `vCloseDriver`, `vClearZBufferRegion`, ...). `GliGL3vf.dll/CMakeLists.txt` lists
  them.
- 6b-6d. **Done, first version** (`GliGL3vf.dll/`, CMake `R2_GLI_GL3`, build tree `build-gl` with
  triplet `x86-windows`): four files beside the shared ones. `ogl_dev.c` the device layer the shared
  files call (`GLI_CreateOrResetDevice`, `GLI_ReleaseDeviceObjects`, `GLI_DestroyOrCleanupDevice`),
  fullscreen through `SDL_SetWindowFullscreenMode`, flips, clears; `ogl_drv.c` init, caps, modes,
  driver information, the 16-bit bitmap; `ogl_draw.c` GL functions through
  `SDL_GL_GetProcAddress`, one shader program for DX6's fixed-function states, the device-call
  functions; `ogl_tex.c` formats, cost table, download (DX6's packing, widened to RGBA8).
  The window: `GAM/sdl_main.c` asks the bound driver (`GLI_fnl_InitDll` runs before the window
  exists) for the driver information `"Window"`; GL3 answers `"OpenGL"`, other drivers know no
  such name and keep their window (an unconditional `SDL_WINDOW_OPENGL` crashed the install's
  default driver in all five scenarios; Direct3D 6 was unaffected).
  Measured: regression suite with `--gl3` 5/5 identical to `base_modern` (so the hashed state,
  `drv.2d` included, does not depend on the renderer); the gate build with the install's driver
  and with `--dx6` unchanged; `/W4` over the driver's own files: no warning. Frames read back from
  GL (a local debug dump, not committed) show menus, fonts, the cinematic letterbox, 3D levels with
  textures, colour keys, alpha, particles, HUD sprites. ASan suite of exe and driver
  (`build-asangl`, `build/asangl_suite.cmd`, `--gl3`): no report, 5/5 = base_modern. Switching:
  the same `build-gl` exe with `--dx6` (Direct3D 6 linked in, GL3 module beside it): 5/5. **Not done:**
  screenshots against Direct3D 6 (the session was locked: Desktop Duplication refused;
  `tools/run.py --shot` needs an unlocked, awake desktop; `tools/shotdiff.py` compares them),
  windowed / fullscreen switching by hand.
- 6e. Windows x64 (with step 8's `WIN64` data work).
- 6f. Linux, then macOS (with step 8): the driver module through `SDL_LoadObject`, the shared
  files' Win32 / Direct3D 6 parts sit under `WIN32` (order M60, 28.11.2026; the basic Windows
  names come from the target's `LDR/Specif/u_types.h`), so GliGL3 compiles on Linux.

**Answered from the DX6 driver (27.11.2026).**
- Texture formats: DX6 selects 4444 (slot 0, alpha textures), 1555 (slot 1), 565 (slot 2), no
  palette format (the 8-bit palette capability is cleared), X8R8G8B8 / A8R8G8B8 (slots 4, 5) in
  32-bit modes; GL3 announces the same records, so `GLI_vSelectPixelFormatForTexture` picks as on
  DX6, and packs as DX6 (`GLI_lConvertTexturePixels`), then widens to RGBA8.
- Colour key: DX6 packs the key in the surface format, clears the alpha of key texels, moves near
  misses off the key, sets it as the surface's source colour key; `COLORKEYENABLE` then drops key
  texels. GL3: key texels get alpha 0, the shader discards alpha 0 while the key is on.
- Mode list: 16 bpp, as DX6 (the ini mode names one of those).

**Open questions.**
- Texture memory: GL3 reports a fixed 1 GB (`C_ulTextureMemory`); DX6 reports what DirectDraw
  measures. Whether the engine lowers texture quality on DX6 here: compare with DX6's
  `GLI_PC_g_stGliCaps`.
- Refresh rate: GL3 takes SDL's display mode, DX6 measures 70 vertical blanks; the extra wait
  frames of a synchronised flip are timed by the engine (`SimulateFlipSynchroWithoutVSync`) since a
  GL swap cannot wait for a blank without presenting.
- Expected differences in the screenshots: 32-bit colour buffer and no dithering (DX6 renders into
  a 16-bit mode), key discard after filtering.
- Settled 30.11.2026: a texture-less stage gives the diffuse colour whatever its operation. The
  shared files leave SELECTARG1 (texture) set for a texture-less draw that follows an additive
  texture; DX6 draws the diffuse colour there (hall of doors' level-name window after a save
  load: black translucent), while reading the texture as white drew it opaque white.
- With the key on, GL3 also discards alpha-0 texels of alpha formats (Direct3D compares colour only).
- Which of the 26 non-matching DX6 functions are among the shared files (they specify the GL
  driver too).

## Vulkan renderer: transform and lighting on the GPU, ray and path tracing (planned 07.12.2026)

Goal (user, 07.12.2026): a second rendering path beside the existing one, with everything useful
done on the GPU, for higher fidelity up to path tracing; Vulkan; in the original engine's way of
handling it; several cores where they help. The existing path (DX6, GL3, software transform and
lighting) stays as it is and stays the reference.

**Measured in the code (07.12.2026).**
- The PC draw does transform and lighting on the CPU: `GLI/Object.c` transforms every vertex
  (`GLI_PC_fn_vTransformObjectVertices*`, sinus variants included), `GLI/pc_light_pipeline.c`
  lights every vertex (parallel, spherical, hot spot, ambient, parallel with limit, fog lights;
  box attenuation; water depth colour), adds the static vertex lighting (RLI), and the clip files
  hand pre-transformed screen vertices (`D3DTLVERTEX`) to the driver. A driver under the present
  `GLI_DRV` interface never sees world positions, normals, lights or materials: it can raise
  resolution and anti-aliasing, not lighting.
- The original engine structure already has the hardware form, in its console branch: the GLI
  draw of geometric objects and their indexed-triangle elements is a platform branch that sends
  matrices and lights to the graphics chip; elements are converted at load into a platform
  element type holding a ready command list; the frame's command list is handed to the graphics
  chip through a message queue, the CPU building the next one meanwhile. This is the model.
- Engine CPU time per frame is 0.35-0.55 ms (Performance, baseline 01.12.2026): more cores do not
  speed up the game logic; they serve the render pipeline and loading.
- Objects are rigid per animation channel (no skinning): one acceleration structure per element,
  placed per frame as an instance. Only morphing (`MOR`) and the sinus effect deform vertices.

**Decided (user, 07.12.2026).**
- The hardware transform-and-lighting branch is chosen **at run time** (the bound driver offers
  it), not at compile time as in the original console branch: DX6, GL3 and Vulkan stay
  switchable through `GLI_DllFile`. One `DEVIATIONS.md` row when the branch lands.
- Test hardware for ray and path tracing: the Arch box (AMD Radeon RX 9060 XT).
- Ray and path tracing on x64 only (Windows x64, Linux x64); the steps without ray tracing on
  every target that has Vulkan.
- Upscaler: FSR.
- Static vertex lighting (RLI) under path tracing: first try replaces it completely; the final
  choice (replace, tint, setting) after seeing it.

**Shape.**
- **Driver `GliVKvf.dll/`**, laid out as `GliDX6vf.dll/` and `GliGL3vf.dll/`, `GLI_DllFile=GliVK`.
  It implements the 42 `GLI_DRV_*` entry points over the shared clip files (menus, HUD, fonts,
  videos, 2D and every path not converted keep working). Vulkan through SDL3 (`SDL_Vulkan_*`,
  functions into a driver-owned table from SDL's `vkGetInstanceProcAddr`, no third-party
  loader, as GL3). Shaders: GLSL files compiled to SPIR-V at build time and embedded, as GL3's.
- **Hardware entry points beside the 42**: new `GLI_DRV_*` names that `GLI_fnl_InitDll` binds only
  when the module exports them, announced through `lGetDllInfo`: load / free an element, the
  frame's lights, send an object instance (matrix, element, material, light set, RLI, draw
  flags), camera and viewport. The PC counterpart of the console branch's command-list task.
- **Engine side**: `GLI_xSendObjectToViewport` and the element, sprite, shadow and mirror draws
  get a hardware branch beside the PC one (the PC branch untouched); the wide loaders
  (`GLI/Specif/Wide*.c`) also build the GPU elements, the counterpart of the platform element
  type.
- **Each original effect gets a GPU form; the original form stays as the "classic" setting.**

  | Original (CPU) | GPU form |
  |---|---|
  | vertex lights, RLI, water depth colour | vertex shader with the light pipeline's formulas (classic), then per pixel |
  | sinus effect, morphing | compute pass writing the deformed vertices, acceleration structure refit |
  | sector visibility (`SCT`) | culling for raster; the ray-traced scene is the sector and its graphic neighbours |
  | mirror sectors, magic mirror, water planes | ray-traced reflections; the original as raster tier |
  | shadows (`SHW`) | ray-traced shadows; the original shadow kept as an option (gameplay cue) |
  | fog light, `vComputeFogEffect` | shader fog, later volumetric in the path tracer |
  | additive / emissive materials | light sources of the path tracer |

**Physics: particles, debris, enemy parts (added 09.12.2026, user).** A physics simulation on
the GPU for what the game only shows: particles and debris that fall, bounce, roll and settle on
the level's geometry, and parts that fly off enemies and objects.
- *Measured (09.12.2026):* the particles the game shows are mostly AGO parts (`AGO/AGO.c`,
  `AGO_vCreatePart` / `AGO_vAddParticle`, 83 part types, started by scripts' `SetAGO` and engine
  events); their motion (`AGO_vProcessPart`) is a fall with fixed gravity constants, straight moves
  and "go to" moves, with no collision with the world; they are processed on the draw path
  (`AGO_vProcessAllParts`; with `RAYMAN2_HIGH_FRAMERATE` once per step). Beside them the `PRT`
  sources (`PrtSrc.c`, point, segment and sprite particles, `PrtMeca.c`). Actors move by the game
  logic's dynamics and collision (`DNM`, `MEC`, `COL`).
- *Rule:* the simulation never feeds the game logic. It runs on drawn copies only (spawned from
  the original part or event, with its position, speed and material), so the logic stays
  deterministic and every logic field of the regression run is unchanged with physics on;
  actors keep the engine's own dynamics. The original motion stays as the "classic" setting.
- *GPU form* (a row for the table above): AGO parts and `PRT` particles simulated in a compute
  pass, collision against the current sector's collision geometry (`COL`, uploaded at level
  load as the elements are) or the depth buffer, contact friction and restitution from the
  game material where it has them; settled debris kept for a set time, then faded.
- *Enemy parts, inventory first:* which actors break into parts or lose parts (destroyed
  planks and barrels, defeated enemies), and whether those parts are actors (logic: stay as they
  are) or drawn parts (AGO, animation channels): only drawn copies get physics, e.g. an
  enemy's channels thrown as rigid bodies when its death is drawn.
- *Simulator, open:* a small compute solver of our own (particles, spheres, boxes against
  triangles) or a third-party library on the CPU (licence, C++ beside a C engine, x86 and x64);
  decided after the inventory, by what the effects need.
- *Placement:* step VKP after VK2 (it needs the compute passes of VK1 and the frame packet of
  VK2; it simulates on the render side at the step time, drawn blended as the rest); independent
  of ray tracing.

**Threads.** The console model: the CPU builds list N+1 while the GPU runs list N. GLI fills a
frame packet (instances, matrices, lights, 2D lists) instead of drawing; a render thread records
Vulkan from it while the engine runs the next step. Game logic stays on one thread and
deterministic; the render thread reads the packet only. Vulkan has no thread-bound context (the
GL3 main-thread limit does not apply). Load workers: acceleration structure builds, texture
uploads, pipeline cache during level load. Parallel command recording per pass only if the
profiler asks for it. Depends on the step / draw split of `RAYMAN2_HIGH_FRAMERATE`.

**Steps (one per session) and proof.**

| Step | Content | Proof |
|---|---|---|
| VK0 | GliVK with the 42 entry points (GL3's form on Vulkan); **done 09.12.2026** | suite `--vk` = `base_modern`; `shotdiff` against GL3 ~0 |
| VK1 | hardware transform and lighting: resident elements, classic lighting in shaders, morph / sinus in compute (moved to VK3, V1f); **done 11.12.2026** | suite unchanged; `shotdiff` against VK0 within tolerance; CPU per frame down (Tracy) |
| VK3 | raster fidelity: per-pixel lighting, HDR + tone map, MSAA / SSAA, anisotropic filtering, render scale | screenshots; classic setting still = VK1 |
| VK4 | hybrid ray tracing (ray queries): shadows, mirror and water reflections, ambient occlusion | screenshots and frame time on the Arch box |
| VKL | dynamic lighting, then physically lit scenery (11.12.2026, user): L0 survey of the lights against the RLI; L1 scenery lit by its sector's lights per pixel (RLI split into ambient residual + live direct term); L2 lights of moving things, per-frame light buffer; L3 ray-traced shadows of every light, walls included, lights classed physical / fill; L4 ray-traced AO, then one-bounce GI replacing the residual | L0 numbers; L1 with unchanged lights close to the original (shotdiff); each step a Lighting page setting, off = the picture before |
| VK2 | render thread and frame packet; **postponed after VK4 (11.12.2026)** | suite unchanged; frame time distribution |
| VKP | physics on the GPU for drawn copies: AGO / `PRT` particles and debris with collision against the sector's geometry; enemy parts after their inventory; classic = original motion | suite: every logic field unchanged with physics on (only drawn counts may differ); screenshots; GPU time per frame |
| VK5 | path tracing: many-light sampling, emissive materials, sky from the level's sky object, accumulation, denoiser, FSR; RLI replaced (first try) | reference images from long accumulation |

**VK0 done (09.12.2026).** `GliVKvf.dll/` (`DLL/GliVKvf.dll`, Linux `GliVKvf.so`; CMake `R2_GLI_VK`,
off by default; ubi.ini `GLI_DllFile=GliVK`, `GLI_Dll=Vulkan`): the 42 entry points in GL3's form,
four own files (`vk_drv.c`, `vk_dev.c`, `vk_draw.c`, `vk_tex.c`) plus the shared Direct3D 6 files
(`USE_GLI_GL`: the module supplies `GLI_fn_vSetRenderState` and the three other device calls) and
GL3's texel conversion, moved for it into `GliGL3vf.dll/src/texture/tex_convert.c` (both modules
compile it; the shared file list is `GliGL3vf.dll/dx6_sources.cmake`).
- Decisions (user, 09.12.2026): Vulkan 1.3 core (dynamic rendering, synchronization2; nothing from
  1.4); device from the engine's device list (every usable Vulkan device listed by name, ubi.ini
  `GLI_Device` picks it, default the first discrete GPU, else the first); validation layers
  checked on the Windows x64 build (the SDK's layers are 64-bit only).
- Form: functions through SDL's loader (`SDL_Vulkan_GetVkGetInstanceProcAddr`, a driver-owned
  table, no Vulkan library linked); swapchain on the SDL window (the exe makes it a Vulkan window
  when the driver information "Window" says "Vulkan"); two frames in flight with host-visible
  vertex rings; pipelines per blend combination and primitive type, depth test / write / compare
  as dynamic state, the remaining states as push constants; GL3's batching (a list under the
  same states right after the previous one extends that draw); depth 16 bits in Direct3D's
  [0, 1] (Vulkan's own), cleared to 0, GEQUAL; the 16-bit bitmap as a texture quad; present
  mode from the flip's interval (FIFO, FIFO relaxed for adaptive, immediate or mailbox for none);
  shaders: GL3's pair in Vulkan GLSL, SPIR-V for the Vulkan 1.2 environment (there `discard`
  ends the invocation as in GL; 1.3 makes it a demote to helper) compiled by `glslc` and
  embedded at build time.
- Open GL3 questions answered as GL3 answers them: texture memory reported as a fixed 1 GB;
  refresh rate from SDL's display mode.
- Measured: suite `--vk` 5/5 identical to `base_modern`; the `--gl3` suite of the same build 5/5
  identical (the conversion move); `--dx6` suite of an SDL build with and without the exe edit
  5/5 identical; validation layer (errors, warnings, performance, synchronization) silent over
  the 5 scenarios on x64; `/W4`: no warning in the four files; ASan-built exe and driver modules
  (with BUGS.md #16, which the first ASan run found): suite 5/5 identical, no report. Screenshots at fixed frames (a local hold of the
  regress run, captured by Desktop Duplication), Vulkan on the Intel UHD 620 against GL3: 5 of
  7 scenes equal outside the overlay corner (max channel difference 1-2), 2 differ (open
  questions); Vulkan on the NVIDIA MX130, checked on Morb_00 frames 300 and 900: equal (0.009 %
  and 0.002 % of the pixels). Full run (`regress.py all --vk --jobs 2`, suite + 70 levels, 70 levels in 58 s) against the
  GL3 full run of the same build: 75/75 identical.
- Seen while measuring: on the laptop's discrete GPU the screen shows the last present one frame
  late (the frame is handed to the integrated GPU's display on the next present); the integrated
  GPU shows it at once.

**VK1 shape (inventory 10.12.2026, V1a; accepted by the user the same day).**
- *The original's console branch (the model).* GLI there has no per-vertex CPU path for
  objects: at level load each indexed-triangle element is loaded as a platform element type
  (the console element holds its material and a ready command list of vertices, normals, UVs
  and colours; the source vertex lists are dropped), and per object the draw sends only state:
  `GLI_p_stDrawGeometricObject` builds view x object matrix and scale (`GLI_lMakeViewMatrix*`
  in `Matstack.c`), loads it into the hardware matrix, then per element
  `GLI_p_stDrawElementIndexedTriangles` sets the material (`GLI_p_stSendMaterialToViewport`:
  blend, cull, alpha, polygon id) and sends the element's prebuilt list. Lights:
  `GLI_xSendObjectToViewportWithLights` -> `fn_vComputeLightsForCharacter` reduces the
  viewport's light list to the hardware's few directional lights (direction in object space,
  colour), with RLI objects drawn unlit (their colours are in the list). The frame's lists go
  to the graphics processor through a message queue (`GLD` task code). Sprites, the sky, fades
  and 2D stay immediate-mode draws beside it. The sinus (water) effect edits vertex positions
  on the CPU (`WatrPlan.c`) before the send.
- *PC engine today (the sites that get a branch).* `GLI_xSendObjectToViewportWithLights`
  (`GLI/Object.c`) transforms every vertex on the CPU (`GLI_PC_fn_vTransformObjectVertices*`,
  clipped / sinus variants), lights them (`GLI/pc_light_pipeline.c`, `GLI_vSendObjectToLights`),
  packs colours, and sends each element through `GLI_DRV_xSendElementTIToClip_TRIANGLES`;
  sprites per element through `GLI_vDrawIndexedSprite`. Load: `GLI/Specif/WideGeo.c` (geometric
  objects and elements), `WideVmt.c` (visual materials), `WideTex.c`, `WideLight.c`, `WideCam.c`.
- *Proposal.* (1) A hardware branch beside the PC one, as the console branch sits beside it:
  `GLI_xSendObjectToViewportWithLights` asks the bound driver (`lGetDllInfo`, as V1b) and, when
  it answers, sends object matrix + light set + per-element material instead of transformed
  vertices. (2) New driver entry points in the original style, bound by `GLI_fnl_InitDll` only
  when exported: `GLI_DRV_xLoadElementIndexedTriangles` / `GLI_DRV_vFreeElement` (from the wide
  loaders, resident vertex and index buffers per element, the console's load-time element),
  `GLI_DRV_vSetObjectMatrix`, `GLI_DRV_vSetObjectLights`, `GLI_DRV_xSendElementIndexedTriangles`.
  (3) Element lifetime: level load to level free (the `WideGeo.c` allocation lifetime); object
  pointers stay the engine's. (4) Stays on the CPU: visibility and culling, sector and light
  selection, the AI and animation side, morphing and the sinus effect (until V1f moves them to
  compute), RLI colours (sent as a vertex colour stream per object when they change), sprites,
  shadows and mirrors (V1g decides). (5) Lighting in the shader in the PC pipeline's own
  formulas (not the console's reduced light count), fog per vertex as now, so "classic" equals
  VK0 within tolerance (V1e).

**VK1 shape, amendments for ray and path tracing (user, 10.12.2026).** The shape above stays;
what V1b/V1c build also serves VK3-VK5, so these are fixed now:
- *Scene list per frame:* the hardware branch gets every object of the active sectors, not
  only the visible ones (reflections and shadows need geometry outside the view); visibility
  becomes a flag per entry, decided outside the send. Each entry: a stable object id, its
  matrix and its previous frame's matrix (motion vectors for FSR and the temporal denoiser).
- *Camera:* view and projection matrices sent explicitly, with a jitter offset (FSR); the CPU
  projection stays on the PC branch only.
- *Lights:* one light buffer per frame with every light (type, position, direction, range,
  colour); the per-object selection of the PC pipeline becomes indices into it.
- *Materials:* a material table per level; the per-element send carries an index into it, and
  textures are indexable from any shader stage (not one descriptor per draw only).
- *Buffers:* element vertex and index buffers created with storage, device-address and
  acceleration-structure build-input usage where the device has them (x64), so morph and sinus
  output (V1f) can be refitted, not copied; the 32-bit build leaves those flags off.
- *Vertex data:* positions, normals, UVs and each element's index subset uploaded whole (V1c
  checks that the loaded geometric object holds per-vertex normals; open until measured).
- *V1g:* sprites and particles need a world-space path for VK4/VK5 (screen-space quads are not
  in the ray-traced scene); shadows and mirrors are decided there with that in mind.
- *Bump and parallax mapping (user, 10.12.2026; step not chosen yet, VK3 at the earliest):*
  normal and height maps generated outside the game (an external tool, not this repo's job)
  and loaded beside the original textures. So now: each material table entry has slots for a
  normal map and a height map, empty by default (flat normal, no offset: the picture stays the
  original's); the element vertex layout leaves room for a tangent (per-vertex tangent space,
  computed at load from positions, normals and UVs) so the buffers need no new layout later.
  Decided (user, 10.12.2026: run-time speed decides, above everything else):
  - *Format:* GPU block formats baked offline with the full mip chain, nothing decoded or
    generated by the game: normal map BC5 (X, Y; Z rebuilt in the shader), height map BC4
    (separate: parallax samples it many times per pixel, the smallest format keeps those fetches
    cheap). No supercompression (no CPU transcoding at load).
  - *Container:* one pack file for the whole game (table of contents keyed by the original
    texture's name, hashed; data blocks aligned to be copied straight into the upload buffer),
    in a port data folder beside the install's data; one open, no per-texture file search.
  - *When:* with the level's textures, at level load, resident for the level (no streaming:
    no load work or stalls during play).
  - *Shader cost:* materials without maps take a pipeline variant without the bump/parallax
    code, so they cost nothing extra; parallax steps bounded per material.
  - *Tangents:* computed once at element load (V1c), stored in the element buffer.

**V1b done (10.12.2026): the hardware entry points.** `GLI/hwdrv_st.h` (shared by the engine and
the driver modules) names nine entry points beside the 42 and their data: `GLI_DRV_xLoadElementIndexedTriangles` / `GLI_DRV_vFreeElement` (an element's whole vertices and
triangles; NULL: the PC branch draws it), `GLI_DRV_vSetMaterial` / `GLI_DRV_vFreeMaterials` (the
level's material table, set again when an animated texture or UV scroll changes, with empty normal
and height map slots), `GLI_DRV_vSetCamera` (view, projection, jitter), `GLI_DRV_vSetLights` (the
frame's light buffer: the light pipeline's parameters per light), `GLI_DRV_vSetObjectMatrix` (scene
list entry: stable id, visible flag, matrix, previous matrix), `GLI_DRV_vSetObjectLights` (indices
into the light buffer), `GLI_DRV_xSendElementIndexedTriangles` (element, material index). Matrices
4x4 in Vulkan's column order. A driver announces them by answering the driver information
"Hardware" with the interface version (1); `GLI_fnl_InitDll` then binds all nine or none
(`GLI_fn_vBindHardwareDriver`, `GLI/GLI_hwdrv.c`, under `USE_GLI_HW`). `GliVKvf` exports them
(`src/render/vk_hw.c`, interface only: no element resident yet, so every draw keeps the PC
branch). Measured: the run log says the branch is bound with Vulkan, not with GL3; suites `--vk`,
`--gl3`, `--dx6` of the build 5/5 identical to each other and the `--vk` suite 5/5 identical to the
same build without the change; Linux x64 builds. (`build-vk` differs from `base_modern` at frame 0,
`world.dsg`, with and without the change: its option set is not the gate's.)

**V1c done (10.12.2026): GPU elements.** Decided (user): x86 builds them as x64 does, in the wide
loaders; the x86 build draws the native objects in its native mode (`R2_WIDE_LEVELS` with
`R2_WIDE_NATIVE=1/2`, equal to the relocated load on all 70 levels), so the hardware branch needs
the wide load there; with the relocated load the engine's elements have no GPU twin and keep the
PC branch. `fn_h_LoadGeometricObject` (`GLI/Specif/WideGeo.c`) hands each new object to
`GLI_fn_vHwLoadGeometricObject` (`GLI/GLI_hwdrv.c`): per indexed-triangle element the vertices
whole (one per point and UV pair its faces use, the object's point normals), its 16-bit
triangles; the driver makes it resident. The twins sit in a table beside the elements (element ->
GPU element, with the element's source address): the retail element has no field for them. The
wide block's free (`MMG/SNA_wide.c`, a level's blocks at the next level, the fix's at its reload)
frees the twins of its range (`GLI_fn_vHwForgetRange`). Driver (`GliVKvf.dll/src/render/vk_hw.c`):
vertex = position, normal, UV, tangent (xyz + handedness, from the faces' UV derivatives,
orthogonal to the normal; the faces' normals where an object had none) = 48 bytes; vertices then
indices in one range of a 16 MB device-local chunk (first fit, freed ranges joined; one
allocation per element would exhaust the device's allocations), filled through the texture
uploads' staging buffer, sent before the next frame's submission with a barrier to vertex, index
and storage reads; freed ranges reused only after the device is idle. On the 64-bit targets the
chunks carry storage and device-address usage (buffer device addresses enabled); the
acceleration-structure input usage needs `VK_KHR_acceleration_structure`, enabled at VK4.
Measured (all 70 levels in one run, native mode, x86 and x64): every level makes its elements and
frees the previous level's (71 reports); at most 1087 elements resident (one chunk); no element
without its object's normals; 14 elements over the run skipped by the engine (no faces or no
lists), none over 65536 vertices, none refused by the driver. x64 under the validation layer
(errors, warnings, performance, synchronization): silent over the 70 levels. Suites: `--vk`, `--gl3`,
`--dx6` of the relocated build 5/5 identical to V1b's; the native build's `--vk` suite (twins made)
5/5 identical to its `--gl3` suite (none); Linux x64 builds.

**V1d done (10.12.2026): objects transformed on the GPU, with the CPU's colours.** In
`GLI_PC_fn_vSendTriangleElement` (`GLI/Object.c`, fenced), after the element's colours are packed,
`GLI_fn_bHwSendElement` (`GLI/GLI_hwdrv.c`) sends the element's GPU twin in place of the clip
send when the PC branch would draw it as the twin can: UVs of the element (not the environment
map), no water culled-vertex test, no water flag clip, no sinus effect, not the menu. It passes the
camera (view = camera matrix; projection = the PC branch's screen scale and centre, 0.25/z as the
depth; near plane; clip window), the object's matrix (current matrix), and per draw
(`GLI_tdstHwDraw`, `GLI/hwdrv_st.h`): the packed colours and fog of the object's points (the CPU's
lighting, `GLI_ScreenPoint`, `GLI_aDEF_stColorsRLIS`), the UV offset and scale of the PC branch's
pipeline, the backface side (`GLI_C_lHwCull*`, the PC branch's selection), the z-sorting depth
bias. Material `GLI_C_lHwMaterialOfStates`: the driver draws with the device states the material
selection just set. The driver refuses (the PC branch draws) a draw it cannot place: an element in
the z-sorted list mode (transparent: drawn later, sorted), no clip distances on the device, more
points than one draw's data range. Driver: vertex shader `GLI_HwElement.vert` (object, view,
projection; the TL vertex shader's screen mapping and reverse depth, the bias added in screen
depth as the PC branch adds it; near plane as a clip distance; colour and fog per point from a
storage buffer, the element vertex's point index), the TL fragment shader, pipelines keyed by the
states plus cull side, the clip window as the scissor. Element sends refused: none; about 3/4 of
the element sends of a level are drawn by the GPU, the rest are transparent. Measured
(`build-vkw` native, branch on vs `R2_GLI_HW=0`, read-back of the same frames): Morb_00, Water_10,
Chase_10, Rodeo_10, Learn_10, Ski_10 at most 0.03% of pixels over the tolerance; large surfaces
cut by the screen edges are a few levels brighter on average through the GPU (V1d2). Suites
(states, not pixels): relocated build `--vk --gl3 --dx6` 5/5 identical to V1c; native build branch
on vs off 5/5 identical except the driver's input hash (`drv.3d`), off 5/5 identical to V1c's
native `--vk`. x64 under the validation layer over the 70 levels: no errors; two performance
warnings, the normal and tangent attributes not read yet (V1e reads the normals). Linux x64 builds.

**V1d2 done (10.12.2026): the shading gap on surfaces cut by the screen edges.** Cause: the PC
branch clips triangles to the clip window and the near plane on the CPU; each new vertex gets its
colour and fog from `GLI_InterpolatePackedColor`, which weights the two packed colours with a
6-bit fraction as a sum of truncating shifts, so a clipped vertex comes out up to several levels
darker than either end (a surface whose points all carry fog 108 shows 97-101 where it is clipped).
The GPU path draws the whole triangle and lets the rasteriser clip it, so its colours are exact.
Shown (Learn_10 frame 400, read-back, output of the vertex colour, the fog or the UVs alone):
UVs equal; colour and fog brighter on the GPU (mean difference 5.3 and 5.2); with an exact
interpolation put in the PC branch for the probe, mean difference 0.4 for the full picture
(two equal runs: 0.5-1.3). Decided: the GPU path keeps the exact picture; matching it would mean
reproducing the CPU's clip per triangle. The DEVIATIONS row of VK1 (V1h) records it.

**V1e1 (10.12.2026): the PC light pipeline, inventory for the shader.** Per object
(`GLI_xSendObjectToViewportWithLights`, `GLI/Object.c`), after the transform:
- *Start colour* per point (`GLI_aDEF_stColorsRLID`, float RGBA): the object's RLI list when
  one is set and the draw mask has `GLI_C_lIsUseRLI` (`GLI_PC_fn_vLoadColorsRLID`, then
  `GLI_PC_fn_vSetSinusEffectVertexColors` under the sinus states), else 0.
- *Lights* (`GLI_vSendObjectToLights`, `GLI/pc_light_pipeline.c`): the viewport's current light
  list (`GLI_gs_aDEF_p_CurrentListOfLight`, `g_lActiveLightCount`), each light skipped unless
  valid and enabled for the character (`GLI_PC_g_aucActiveLightForChar`). `ucIsAlpha` chooses
  the channels a light adds to (0 RGBA, 1 A, 2 RGB). By `lTypeOfLight`:
  1 parallel: the light's z axis dotted with the object-space normal; only negative products,
  subtracted (adds `-colour * dot`).
  2 spherical: whole object skipped when the bounding sphere is outside `xFar`; `bIsPainting`:
  attenuation by camera-space distance only (`(far² - d²) / (far² - near²)` times the matrix's
  largest scale, 1 inside `near`); else the object-space normal against the direction to the
  light, only facing points, `-dot / d` inside `near`, scaled by `(d² - far²) / (far² - near²)`
  between them (a scale branch for matrices whose largest scale differs from 1 by 0.05 or more).
  3 spot: camera-space cone along the light's x axis, cone from `xLittleTangent` to
  `xBigTangent` (ratio of the squared lateral to the squared axial distance), distance falloff
  as type 2; weight from the normal (`(n·axis + 1) / 2`, painting: none); with a light z-buffer
  map (`stZBuffer`) a point is lit only when its cell's stored depth passes (a shadow map
  sampled per vertex), weight then squared in the normal term.
  4 ambient: the colour added once per object (`GLI_aDEF_stColorsRLIA`, not per point).
  5 box: per point in the light's space, the product of three ramps (`xExter/xInter_Min/Max_Pos`)
  between `xIntensity_Min` and `xIntensity_Max`; without painting only points whose normal's
  local z sign differs, weighted by |n.z|; whole object skipped when its sphere overlaps the
  light's radius (as coded).
  Then the water depth colour (`GLI_vFogWaterPlaneEffect`: points below the
  water plane get the depth colour, linear to `GLI_PC_g_xWaterDepthColorRange`).
- *Fog* (the driver's `GLI_DRV_vComputeFogEffect`): per point from camera-space z, a linear
  ramp between the fog's offset and end, stored as the alpha byte of `GLI_aDEF_stColorsRLIS`.
- *Pack* per element (`GLI_PC_fn_vPackVertexColours*`, `GLI/Object.c` before the send):
  `colour * GLI_stColorsMul + GLI_stColorsAdd` (both set by the material selection of the
  element), each channel to a byte by the +24576 float trick: below 0 -> 0, over 255/512 -> 255,
  else round(value * 512); alpha from the add term alone, or per point in the `Raw` variants
  (draw mask without `GLI_C_lIsNotLightAlphaSensitive`).
- *Precision:* the CPU uses the engine's approximate reciprocal and inverse square root
  (`MTH_fn_fInverseOpt`, `MTH_fn_fInvSquareRootOpt`); the shader's exact ones differ by a
  level now and then, inside the tolerance.
Split: V1e2 the comparison harness (the shader computes the colours beside the CPU's, which V1d
still sends, and counts the points that differ by more than one level, read back per frame),
the frame's light buffer and the object's light set, start colour and pack; V1e3 types 1, 2, 4;
V1e4 types 3 (with the z-buffer map) and 5; V1e5 water depth, sinus colours and fog, then the
shader's colours drawn and the CPU's lighting skipped for elements the GPU draws.

**V1e2 done (10.12.2026): the lighting check, start colour and pack.** `GLI_tdstHwDraw` carries
what the shader's lighting starts from: the object's start colours (`d_wStartColor`, its RLI list
as loaded, 4 x 16 bits per point in 1/256 units; NULL: 0), the element's colour terms
(`stColorsMul`, `stColorsAdd`, set by its material selection) and whether alpha comes per point
(`bAlphaPerPoint`); `GLI_C_ulHwDrawLightsOnCPU` marks draws whose CPU colours hold terms the shader
does not compute yet (a light other than ambient enabled for the object, the water depth colour,
the sinus effect's colours). The RLI list reaches `GLI/GLI_hwdrv.c` from
`GLI_xSendObjectToViewportWithLights` (`GLI_fn_vHwSetObjectStartColors`, fenced, before the
lights). `GLI_HwElement.vert` packs as the PC branch does (the +24576 float, its low mantissa
byte, `precise` so no fused multiply-add changes the rounding). Built with `GLI_HW_CHECK`
(`GLI_HwElementCheck`, chosen under the environment variable `R2_VK_LIGHTCHECK` when the device
has vertex-stage storage writes), the shader compares its colour with the CPU's per point and
counts the points that differ by more than one level; the counts sit at the start of each
frame's data buffer, are read after the frame's fence and logged with the element report (per
level). Each draw's data now holds 4 words per point (range 64 KB, 16 MB per frame). Measured,
70 levels in one run: x86 native 5 352 273 points compared, none off, largest difference 0
(7 680 489 lit on the CPU, not compared); x64 the same (5 744 667, none off); negative control
(start colours dropped): about 60 % off, up to 255. Suites: relocated build `--vk --gl3 --dx6`
5/5 identical to V1d; native build's `--vk` 5/5 identical to V1d's except the driver's input hash
(`drv.3d`: draws refused before for their data size now go through the GPU). x64 under the
validation layer with the check on: no errors (the two unread-attribute warnings). Linux x64
builds. The light buffer and object light set move to V1e3, where the shader first uses them.

**V1e3 done (10.12.2026): parallel, spherical and ambient lights in the shader.** The ambient
light needs nothing more: the PC branch folds it into the element's colour terms
(`GLI_stColorsAdd = RLIA * ColorsMul + ...`, `GLI/Object.c`), which V1e2 already hands over. For
the others the engine hands the driver each object's lights with the terms the PC light
pipeline computes per object (`GLI_tdstHwObjectLight` through `GLI_DRV_vSetObjectLights`, which
now takes them in place of indices into a frame light buffer; interface version 2):
`GLI_fn_vHwSetObjectLighting` (`GLI/GLI_hwdrv.c`, the Object.c hook of V1e2 renamed, called with
the engine globals) walks the light list as `GLI_vSendObjectToLights` does (valid, enabled for
the character, the spherical light's bounding-sphere test) and computes with the engine's own
code what the CPU computes once per object: the parallel light's axis through the object's
rotation, the spherical light's position in object space (`POS_fn_vInvertMatrix`) and camera
space, the matrix's largest scale and the branch it chooses (painting; scale within 0.05 of 1:
object space distance; else camera space distance times the scale), and the channels the
light's `ucIsAlpha` gives each formula. The per-point part is in `GLI_HwElement.vert`
(`GLI_fn_vLightColor`), in the CPU's order of lights and operations (`precise`, the squared
distance given up part by part at far^2 as the CPU does), with the exact inverse square root
where the CPU uses its table one. At most 8 lights per object (`GLI_C_lHwMaxObjectLights`; 300 since VKL2a);
spot and box lights, more lights, the water depth colour and the sinus colours still mark the
draw `GLI_C_ulHwDrawLightsOnCPU`. The per-draw frame light buffer (`GLI_DRV_vSetLights`) stays
unused: a frame buffer gains nothing while every object's terms are computed on the CPU.
Measured, 70 levels in one run (x86 native, `R2_VK_LIGHTCHECK`): 12 209 341 points compared,
none off by more than one level (largest difference 1 on 23 levels, 0 on 46: the approximate
inverse square root), 823 421 still lit on the CPU (was 7 680 489); negative control (lights
dropped in the driver): 4 372 371 off. Every kind occurs: parallel 268 917 object sends,
spherical 40 068, scaled 16 205 (24 levels), painting 37 235 (23 levels). Suites: relocated build
`--vk --gl3 --dx6` 5/5 identical to V1e2; x64 under the validation layer with the check on: no
errors, 12 797 999 points compared, none off. The native suite differs from V1e2 only in
`drv.3d`, and only without presents: the suites present no frame by default (`--present 0`),
so the driver's frame never closes and its per-frame data of the resident elements (16 MB) fills;
from then on every element goes to the PC branch, earlier now that a draw carries its lights.
With `--present 1` both versions send the same elements on every frame of all 5 scenarios
(0 failed allocations). `drv.3d` of a native run without presents measures that buffer, not the
branch: compare native suites with `--present 1` or `--report drv.3d`.

**V1e4 (10.12.2026): spot and box lights stay on the CPU.** A census of the light lists (every
listed light, enabled or not, per object sent through the light pipeline; a temporary count):
the 5 suite scenarios and 70 levels' first 120 frames list 174 594 parallel, 218 393 spherical
and 107 500 ambient light entries, and no spot or box light. A shader form of
`GLI_vSendObjectToHotSpotLight` (spot, cone and distance falloff, normal weight, the
light depth map `stZBuffer` sampled per vertex through `MTH_fn_fInverseOpt`, whose truncation
picks the cell) and of `GLI_vSendObjectToParallelLightOtherType` (box, three ramps in the
light's space) would have nothing to be checked against, so it is not written (open question
above). `GLI_fn_vHwSetObjectLighting` keeps marking a draw lit on the CPU when either type lights
its object: V1e5 keeps the CPU's colours for such draws. The CPU-lit points left (0.82 M of
13 M in the 70-level check) are the water depth colour and the sinus colours.

**V1e5a (10.12.2026): the fog light adds nothing per point.** A count of why draws stayed lit on
the CPU (temporary): neither the water depth colour nor the sinus colours occur in the 70
levels' first 120 frames, and no object has more than 8 lights (none left to the CPU after
the fix); the flagged points came from fog lights (type 6, `GLI_C_lFogLight`), which `GLI_fn_vHwSetObjectLighting`
marked as a light the driver does not compute although `GLI_vSendObjectToLights` has no branch
for them. It now skips every type other than parallel and spherical (named by `GLI/light.h`) and
marks only spot and box lights. Check, 70 levels: 13 032 762 points compared, none off by more
than one level, none left to the CPU (was 823 421). The water depth colour and the sinus colours
keep their mark: no measured frame has one to check a shader form against.

**V1e5b (10.12.2026): fog in the element shader.** Each element draw carries the driver's fog
ramp (`GLI_g_FogOffset`, `GLI_g_FogSlope`, `GLI_g_FogEnd`, `GLI_g_FogAlphaFar`, set by
`GLI_UpdateFogParameters`) and the shader forms a point's fog byte from its camera space depth as
`GLI_DRV_vComputeFogEffect` does, the +49152 float included; the check compares it with the
CPU's byte. One fog (Learn_10) has equal near and far alpha: its offset divides by zero to -inf
with a zero slope, so the CPU's ramp is the default NaN, byte 0, where a GPU folds the product to
a finite value (byte 255, 37 818 points off); the shader returns 0 for an offset that is not
finite. Check, 70 levels: 10 752 356 fog bytes compared (x64: 11 255 157), none off by more than
one level; the colours unchanged (13 032 762, none off).

**V1e5c (10.12.2026): the shader's colours are drawn.** A draw not marked lit on the CPU now
takes the element shader's colour and fog byte; a marked draw keeps the CPU's words. Pictures of
eight levels (Morb_00, Learn_10, Learn_30, Ball, Chase_10, Water_10, Rodeo_10, Ski_10; frames 60
and 150) equal those drawn with the CPU's colours at tolerance 2 (0.00 % of pixels); the native
suite with presents is unchanged. The CPU still lights every object.

**V1e5d (10.12.2026): the CPU's lighting stays.** Timed (temporary counters) over the 70 levels'
first 120 frames, about 161 s of play: `GLI_vSendObjectToLights` with the fog pass took 161 ms
in all and the colour pack 191 ms, about 0.04 ms a frame. Skipping them for objects drawn on the
GPU would split the light pass (the material's colour terms in `GLI_vDoMaterialSelection` read
its ambient sum RLIA) and need a late CPU lighting for an element the driver refuses; neither is
worth 0.04 ms. The CPU's colours also keep the check build and the refused elements working.
Measure again only if a profile shows the light pass.

**V1f (10.12.2026): morphing and the sinus effect stay on the CPU in VK1.** A morphed object is
a copy with elements of its own (`MOR_fn_xCopyGeometricObjectForMorph`), so it has no GPU twin
and takes the PC branch; a sinus object is refused by `GLI_fn_bHwSendElement`. Counted over the
70 levels' first 120 frames (temporary): 26 174 445 points drawn on the GPU, 158 583 in elements
without a twin (morph copies among them), 32 707 refused for the sinus effect: 0.7 % of the
points. A compute pass for them waits for the ray-traced steps (VK3 on), which need every
deformed vertex in the GPU's scene; there it builds on the storage-usage element buffers.

**V1g (10.12.2026): sprites and shadows stay on the PC branch in VK1; mirrors already take the
hardware branch** (`GLI_fn_bHwSendElement` turns the cull side for a mirrored hierarchy). Timed
over the 70 levels' first 120 frames, about 162 s (temporary counters around the element
sends): 304 588 hardware sends took 1 087 ms, 86 740 PC-branch sends (elements without a GPU
twin: shadows, morph copies and the like) 218 ms, 8 672 sprite elements 11 ms, together about
0.02 ms a frame for what stays on the CPU. The world-space sprite path the ray-traced steps need
(amendment above) comes with VK4. A hardware send costs 3.6 us against 2.5 us for a PC-branch
one: the camera and object matrices it builds per element are the first thing V1h measures.

**V1h1 (10.12.2026): CPU per frame, VK0 against VK1.** A hardware send splits (temporary
counters, 70 levels x 120 frames) into 0.33 us for its camera and object matrices, 0.16 us
handing them to the driver, 0.3 us copying the per-point words and 1.2 us recording the draw
(states, descriptor offset, scissor, buffers): about 0.1 ms a frame in all, left as it is. The
CPU per frame (temporary, in the driver: from one present to the next, less the fence, acquire
and present waits; the same build, the hardware branch on and off with `R2_GLI_HW`; two runs
each; frames under 50 ms, which leaves out the level loads, about 3 %):

| | VK1 (hardware branch) | VK0 (PC branch) |
|---|---|---|
| mean | 1.218 / 1.206 ms | 1.334 / 1.302 ms |
| median | 0.984 / 0.983 ms | 1.027 / 1.050 ms |
| 90th percentile | 1.460 / 1.427 ms | 1.977 / 1.626 ms |

VK1 takes about 0.1 ms (8 %) off the mean and most off the slow frames; the engine's own work
(AI, animation, collision) holds the rest. Means over every frame are useless here: the level
loads (over 100 ms each) swing them by more than the difference.

**V1h2 (11.12.2026): full run; VK1 done.** `regress.py all build-vkw/... --vk --present 1 --jobs 2`
(native levels) with the hardware branch, against the same exe with `R2_GLI_HW=0`: all 75 parts
differ in `drv.3d` (the PC branch's element sends, fewer with the branch); Chase_10 and Vulca_10
also differ in game state. A second run with the branch off differs from the first in the same
way (Chase_10 and four more levels: `world.*`, `rnd.index`), and both levels alone, 900 frames,
twice each way, are identical with and without the branch: the native full run with presents and
two instances varies from run to run on its own (open question: why). The branch itself changes
only `drv.3d`. DEVIATIONS row 96.

**VK3 split (11.12.2026, user: the renderer's entries on a Graphics sub-page of Port Options,
Widescreen moved there; the page holds seven entries at most).** V3a anisotropic filtering, V3b
an off-screen colour target with a render scale (above 1: SSAA), V3c MSAA, V3d HDR and tone map,
V3e per-pixel lighting; each a setting whose first value is VK1's picture.
**V3a1 done (11.12.2026): the quality settings and anisotropic filtering.** The engine keeps the
renderer's quality settings (new `GLI/DevQual.c`, `RAYMAN2_ADVANCED_SETTINGS`; ubi.ini
`Anisotropy` 1, 2, 4, 8, 16, default 1) and gives the driver two common functions beside the
original's (`GLI/Init_Gli.c`): "GetQuality" (a setting) and "SetQualityLimit" (the most the device
can do, which the menu will read). The Vulkan driver enables `samplerAnisotropy` where the device
has it, makes a sampler per address mode and anisotropy at renderer init (20, descriptor sets made
on first use per texture and sampler) and takes the setting at each frame's start; DX6 and GL3
ignore it. Proof: `--vk` suite of `build-vk` 5/5 identical to the same build without the change,
and 5/5 identical with `Anisotropy=16`; fixed-frame shots (Morb_00 presents 400/700/1000, 1280x720)
at 1 equal a repeat at 1 (0.00 %) and differ at 16 by 0.02-0.04 % (mean 0.1-0.3), on the steep
rock faces; validation layers on the x64 build at 16: no error (three earlier performance
warnings on an unused vertex attribute). DEVIATIONS row 97. Next: V3a2, the Graphics sub-page.

**V3a2 done (11.12.2026): the Graphics page.** Port Options' Widescreen entry became Graphics, opening a page of the fork's (`GAM/GAM_advset.c`, as the pad page opens from the control page): Widescreen and Anisotropy (off, 2x, 4x, 8x, 16x up to the limit the driver gives; inactive below 2x, so with DX6 and GL3). The page's rules are the options page's: its confirm rule built from the page table, every way out (a rule that waits and changes behaviour; the options page has two, one per back key) made a way back to Port Options with the cursor on Graphics. An entry that opens a page gets that page's setup in Port Options' confirm rule. Texts 19016-19017. Proof: menu input runs (`R2_REGRESS_ADVSET=1`) on `build-vk` (main 50 -> Port Options -> Graphics -> Anisotropy 2x, 4x written -> back, cursor on Graphics -> Graphics -> back -> main, deterministic twice, fixed-frame shots) and on `build-gl` (Anisotropy inactive, ini value kept; Widescreen toggles); `--vk` suite 5/5 identical to V3a1. Next: V3b.

**V3b split (11.12.2026):** V3b1 the off-screen colour target at the swapchain's size, copied at the flip (picture unchanged); V3b2 the render scale (target larger or smaller than the window, filtered blit, Graphics page entry).

**V3b1 done (11.12.2026): the off-screen colour target.** The Vulkan driver draws each frame into a colour image of its own (the swapchain's format, the render extent: today the swapchain's) with its depth buffer at the same size, and copies it into the acquired swapchain image at the flip; the swapchain images are only copied into (no views, transfer usage). Clip, scissor and clear rectangles take the render extent. Proof: fixed-present shots (Morb_00, Learn_10, presents 400/700/1000) byte-equal to V3a1's; `--vk` suite 5/5 identical; validation with synchronisation checks on `build-vk64` clean (the 3 old OutputNotConsumed warnings). Next: V3b2.

**V3b2 done (11.12.2026): the render scale.** A third quality setting (`GLI/DevQual.c` `GLD_PC_C_lQualityRenderScale`, ubi.ini `RenderScale` 50, 75, 100, 150, 200 % of the window, default 100) with its Graphics page entry (0.5X ... 2X; inactive below a limit above 100). The Vulkan driver gives the limit 200 where its colour format can be blitted with linear filtering, makes the target and depth at the scaled size (again, device idle, when the setting changes) and at the flip copies at the same size or blits with linear filtering (2x: each 2x2 block averaged). Proof: `--vk` suites 5/5 identical at 100 and at 200; fixed-present shots (Morb_00 400/700/1000) at 100 byte-equal to the driver before, both repeated; 200 differs by 0.05-0.25 % of pixels (edges), 50 by 0.6-1.1 %; menu run through every value (ini written); validation with synchronisation checks on `build-vk64` over that menu run clean. Next: V3c (MSAA).

**V3c done (11.12.2026): anti-aliasing.** A fourth quality setting (`GLD_PC_C_lQualityAntiAliasing`, ubi.ini `AntiAliasing` 1, 2, 4, 8 samples a pixel, default 1) with its Graphics page entry (off, 2X ... 8X; anisotropy and anti-aliasing share the factor helpers). The Vulkan driver gives as limit the most samples both colour and depth attachments take (at most 8), draws into a multisampled image and depth resolved (average) into its target at each end of rendering, and remakes images and pipelines (device idle) when the setting changes. Proof: `--vk` suites 5/5 identical with 1 and 4; fixed-present shots (Morb_00 400/700/1000) with 1 byte-equal to the driver before and repeated; 4 and 8 differ by 0.00-0.05 % of pixels (edges, 320x200 hidden-desktop shots), 8 with scale 200 by 0.05-0.24 %; menu run through every value (limit 8 here); validation with synchronisation checks on `build-vk64` clean over the menu run and over Morb_00 at 8 samples and scale 200. Next: V3d (HDR + tone map).

**V3d done (11.12.2026): HDR and tone map.** The Dreamcast pipeline and the Glide driver were read first for a wider colour range: none (both clamp every colour to 8 bits; the Dreamcast lights vertices at 2x, x510, then clamps to 255). A fifth quality setting (`GLD_PC_C_lQualityToneMap`, ubi.ini `HDR` 0, 1, default 0) with its Graphics page entry (HDR - ON / OFF). The Vulkan driver gives the limit 1 where R16G16B16A16_SFLOAT can be drawn into, blended and sampled; with it on the target and multisampled image are of that format (pipelines remade) and at the flip a tone map pass (`GLI_ToneMap.vert/.frag`: one triangle, texelFetch) draws the target into an image of the window's format, which is then copied or blitted as before. Curve: identity while the brightest channel is below 0.8, above it a hue-keeping roll-off towards 1 (1 - d^2 / (peak + d - 0.8), d = 0.2) with highlights turned towards white (desaturation 0.15): the neutral tone map's shoulder without its toe; full white comes out at 0.9. Proof: `--vk` suites 5/5 identical with 0 and 1; shots with 0 byte-equal to the driver before (same arguments); on, 1-6 % of pixels differ; menu run on/off; validation with synchronisation checks on `build-vk64` clean over the menu run and over Morb_00 with HDR, 8 samples and scale 200. Found: the fixed-present shots are not always repeatable (5 runs of one build fall into 3-4 picture classes, state hashes identical): a present count does not always land on the same game frame. Picture proofs need several runs and one byte-equal pair.

**V3e done (11.12.2026): per-pixel lighting.** A sixth quality setting (`GLD_PC_C_lQualityPixelLighting`, ubi.ini `PixelLighting` 0, 1, default 0) with its Graphics page entry, active where the hardware branch is built (`USE_GLI_HW` with `RAYMAN2_WIDE_LEVELS`) and the bound driver offers it. The element shader's light code moved to `GLI_HwLight.glsl` (shared by `GLI_HwElement.vert` and the new `GLI_HwElement.frag`); a variant of the vertex shader (`GLI_HW_PIXEL`) hands the start colour, object-space position, normal and camera to the fragment shader, which runs the same light formula per pixel (normal made unit length again) and packs the colour as the CPU does; draws whose colours hold terms the shader does not compute (`v_Flags.w` != 0) keep the point colours. Light buffer binding visible to the fragment stage; pipeline key bit `C_ulKeyHwPixel`. Proof: suites 5/5 identical with 0 and 1 (`build-vk` and `build-vkw`); shots with 0 byte-equal to the driver before (a pair among 5 runs); on (`build-vkw`), about 2 % of pixels differ where the frames match; the lighting check (`R2_VK_LIGHTCHECK`, per point) after the move: 59756 points, none off, fog none off; validation on `build-vk64` clean over the menu run and Morb_00 with per-pixel, HDR, 8 samples and scale 200. Next: V4 (hybrid ray tracing).

**V4a done (11.12.2026): ray-tracing device features.** The Arch box was offline; ray tracing is developed on Linux x86_64 with Mesa's software Vulkan device (llvmpipe offers acceleration structures and ray queries; pictures and correctness, not frame times, which wait for the RX 9060 XT). That build first hung loading a level: the hardware branch's vertex map tested its free slots against a 32-bit constant while `unsigned long` is 64 bits there (fixed, 28f8e3b). On the 64-bit targets the device now enables `VK_KHR_acceleration_structure`, `VK_KHR_ray_query` and `VK_KHR_deferred_host_operations` with their features where the device offers all of them (`GLI_g_bVKRayQuery`; the log names "(ray queries)"). Measured: llvmpipe enables them, validation over Morb_00 shows only the known OutputNotConsumed warnings; the Windows x64 device (no ray tracing) runs as before; `--vk` suite of the x86 build 5/5 identical. 

**V4b done (11.12.2026): bottom-level structures.** Where the device has ray queries, each resident element gets a bottom-level acceleration structure of its triangles (positions from its vertices, its 16-bit indices, in its chunk; non-opaque, fast trace, compactable). At the report after a frame's uploads the new elements are built in one batch into a temporary buffer, their compacted sizes read back, and each copied compacted into a range of a structure chunk (16 MB, first fit, as the elements' chunks); a freed element's structure is destroyed once the device is idle, as its ranges are reused only then. Measured on the software device (Morb_00 then Learn_10 in one run): structures = elements at every report (469, 915, 712 after the level change), none refused, about 1.3 MB for 915; validation with synchronisation checks shows only the known warnings; the software device does not shrink a compacted structure, a real one is expected to. Windows x64 (no ray queries) and the x86 `--vk` suite unchanged (5/5). 

**V4c done (11.12.2026): the frame's top-level structure.** Each hardware draw of an element with a bottom-level structure adds an instance (the object's matrix as Vulkan's 3x4 transform, the element's structure, facing culling off, custom index = its place in the submission). At each submission the instances recorded since the last one make the top-level structure of the frame in flight (instance buffer host-visible, structure and scratch device-local, made larger when a submission has more instances), built by a command buffer sent first in the same submission and ending in a barrier to every later stage's structure reads. Only the drawn objects are in it so far: shadows of objects outside the view need the scene list's other objects (open, at the shadow step). Measured on the software device with every frame presented (Morb_00 then Learn_10): one build per submission (77, then 215), at most 61 instances a frame; validation with synchronisation checks shows only the known warnings. Windows x64 (no ray queries) and the x86 `--vk` suite unchanged (5/5). Next: V4d.

**V4d decisions (user, 11.12.2026).** Ray-traced effects get their own page, Lighting, opened from the Graphics page in place of its Per-pixel lighting row (both pages hold 7 entries, the most the measured line layout fits); Per-pixel lighting moves onto it, ray-traced shadows (and later reflections, ambient occlusion) join it. Shadows: cast for parallel and point lights both (one ray per light per pixel). The game's round shadow under characters stays (a landing aid). Split: V4d1 the Lighting page; V4d2 the shadows.

**V4d1 done (11.12.2026): the Lighting page.** The Graphics page's sub-page patch is now one for any page opened from another (`fn_vPatchSubPage`, each made before the page it is opened from); the Lighting page (text handle 19022) holds Per-pixel lighting, its entry inactive where per-pixel lighting is. Menu run on the wide x86 Vulkan build: Graphics, Lighting, the setting on and off (ubi.ini written), back to Graphics with the cursor on Lighting, Port Options, main menu. `--vk` suite 5/5 identical. Next: V4d2 (shadows).

**V4d2 infrastructure (11.12.2026), the setting without a menu entry.** Quality index 5 (`GLD_PC_C_lQualityShadows`, ubi.ini `Shadows`, default 0); the Vulkan driver's limit 1 where it made the shadow fragment shader (devices with ray queries). Each frame's set holds its top-level structure (binding 2), made when the frame begins (a submission with more instances than it holds builds those it holds; the next beginning makes it larger). `GLI_HwElement.frag` built with `GLI_HW_SHADOW` (GLSL 460; the plain build's SPIR-V unchanged): a light's term is added only where a ray from the pixel towards it (parallel: against its axis; spherical: to its position; painting lights unshadowed) meets nothing of the structure. Measured on the software device (Morb_00, Learn_10, every frame presented): validation only the known warnings; with shadows on only the shader-lit draws change (Rayman), and they go dark: the levels' lights are placed for the look, many behind walls and ceilings, and the scenery is lit by its RLI, not by lights, so it neither changes nor receives a shadow. Hence the menu entry waits for VKL L3 (user, 11.12.2026: the goal is physically ray-traced scenery and dynamic lighting in the regular rendering too, remaster territory accepted). x86 `--vk` suite 5/5 identical.

**VKL plan (user, 11.12.2026), before V4e.** Every step a Lighting page setting, off = the picture before.
- *L0 survey (no picture change):* per level every light (kind, position, range, colour) and the scenery it reaches; how much of the RLI at the scenery's points these lights explain (direct) against the rest (ambient, painted); which lights are hidden by walls from the region they light. Answers what would otherwise be guessed.
- *L1 dynamic scenery lighting (raster):* scenery draws get their sector's map lights as the actors get the character lights; the RLI replaced by the lights' direct term computed per pixel (L0: the RLI is that term, no residual); with unchanged lights close to the original (shotdiff); lights that change now light the scenery.
- *L2 lights of moving things:* lights carried by actors and effects light scenery and characters through the per-frame light buffer (VK1 amendments); tile light lists when counts need them.
- *L3 ray-traced shadows (V4d2 resumed):* everything casts, scenery and characters receive; lights classed physical (shadowed) or fill (unshadowed) from L0's measurement, a per-level table to override; a "physical" mode makes every light physical. The Shadows menu entry comes back here.
- *L4 indirect:* ray-traced AO on the ambient lights' terms (V4f), then one-bounce GI (ray-traced probes); the original has neither (L0). VK5 path tracing stays the top tier.

**VKL0 done (11.12.2026), the survey.** A local dump over all 70 levels (frame 60 of each): per sector its static lights; per scenery point (IPO, LOD 0) its RLI against the sum of its sector's lights flagged `GLI_C_LightMap`, each with the PC light pipeline's formula (parallel, spherical facing, painting by the distance alone, ambient; the parallel-with-limit and fog kinds not modelled), light matrices taken as world space. Lights: 21,233 static (17,088 spherical, 11,572 of them painting; 1,522 ambient; 1,462 parallel; 158 parallel with limit; 913 fog); by target 17,395 map only, 2,981 characters only, 718 both, 49 neither; 93 off; none z-buffered. Result: **the RLI is the map lights' direct sum, unshadowed, not radiosity.** In 49 of 70 levels (74,677 of 101,816 points) RLI = 1.00 x direct + 0.000, r 1.0000, rms under 0.01 (1/256 units: under 3). Of 4,810 objects, 421 (in 21 levels) differ by more than 0.05 at some points; those points carry lights of the kinds not modelled, lights the scripts switch off (Learn_10: RLI 0 where the lights give light), or extreme values (Cask_30: -45 where the lights give 0); every other point of those objects matches too. So there is no ambient residual to split off: the characters' lights and the scenery's are separate sets (map vs character flag), and the RLI holds no occlusion: a wall between a map light and a point does not darken it. Consequences: L1 is the RLI computed live per pixel from the sector's map lights, equal to the original at every point with unchanged lights; L3's shadows are the first physical change; L4 adds what the RLI never had (occlusion, bounce). Open: whether the levels' RLI is read as stored or recomputed at run time by the script procedure `CalculeLumiereEffet` (the PC's AI walk writes the RLI of a sector's IPOs; the original console engine's procedure is empty). The 21 levels that do not fit may be those whose scripts call it, or whose lights the scripts changed after the bake.

**VKL1a done (11.12.2026), the scenery lit by its lights (ubi.ini only).** Quality index 6 (`GLD_PC_C_lQualitySceneryLights`, ubi.ini `SceneryLights`, default 0), every driver. New `SCT/Specif/SectLgt.c`: in the sector's static draw (`SCT_fn_lSendSectorToViewportStatic`) the sector's static lights flagged `GLI_C_LightMap` are sent to the viewport, each active, as the dynamic draw sends the character lights (`SECT_fn_xSendStaticLightsToViewportForChar`), the draw mask loses `GLI_C_lIsUseRLI`, and the lights are popped after the draw. Measured: setting off, boat01 identical to the build before (1,560 frames; `base_modern` itself differs from HEAD at `world.dsg` since earlier work: re-record it); the state hashes cannot show it (`drv.3d` counts draws), so pictures: lavapipe Morb_00 frames 150/300/450, setting on vs off, the scenery identical (only the animated portal differs, capture timing; state hashes equal every frame); with the lights withheld (probe) 19% of pixels dark, so the path is live. With per-pixel lighting on as well (5.5% differ) one wall (the teal door frame left of the start) goes dark: a light whose vertex term lights it does not per pixel; VKL1b looks at it. The mirror path (`Sectmir.c`) still draws its scenery with the RLI.

**VKL1b done (11.12.2026), the dark wall and the menu entry.** Morb_00's teal wall left of the start (an object of 12 points) is painted by two map lights sitting on its points: a painting light (by the distance alone) of colour (-1, 1, 0.7) and far radius 1.0, and a spherical light (-0.12, 1, 0.76) of radius 4.5 that reaches 2 of its points. Per point the Gouraud interpolation spreads their colour over the whole wall (as the RLI, their sum per point, does); per pixel they reach only their discs, one bright spot at the wall's corner. Found by a local probe masking one light at a time (both paths) and logging the light sets of the draws over the wall; not the 8-light limit (draws above it keep the CPU's colours in both paths), not the normals (all unit length), not the formulas (identical inputs). The levels use small lights as a vertex-painting tool, so per-pixel evaluation of the map lights changes such walls by design. **Decision (user, 11.12.2026): keep per pixel**, the lights at their true range (remaster look). The Lighting page gets "Dynamic lighting" (`SceneryLights`, text handle 19023, five languages) as its first entry, active with every driver; the Graphics page's Lighting entry is active with every driver too. Menu runs: wide Vulkan build (on, per-pixel on and off, back x3; ubi.ini `SceneryLights=1`, `PixelLighting=0`) and GL3 build (per-pixel inactive; on, off, on, back x3).

**VKL1c done (11.12.2026), switched lights; no mirrors.** A dump of every level's AI trees finds one level whose scripts switch a map light: Rhop_10 (`Proc_SetStaticLightOnOff`, 26 calls on one light, off in the World's and the cinematics' scripts, on in the bearded pirate's). The engine's light pipeline never reads a light's switch (`GLI_xSetLightState`), the RLI was made without the lights off at the time (Learn_10's four). `SECT_fn_xSendStaticLightsToViewportForMap` now leaves out a light switched off: Learn_10 at frame 300, setting on against off, differs in 0.07 % of the pixels (2.56 % without the check); Rhop_10's scenery matches too (only the animated pirate differs). Mirrors: a count of every level's hierarchy (Arch box, 70 levels) finds 1437 sectors, all flagged no mirror, and no mirror object, so `Sectmir.c`'s path draws nothing in this game and gets no hook.

**VKL2 survey (11.12.2026), lights of moving things.** A local probe over all 70 levels (Arch box, 1,800 frames each, no input, ubi.ini `SceneryLights` 1) counted per object drawn on the hardware branch its lights (the PC pipeline's: valid, active, spherical ones reaching its bounding sphere) and why the CPU lights it. Lights carried by moving things (the sectors' dynamic lists, `SECT_fn_vSendDynamicLightsOfASector`) are rare: one at a time, in 3 levels (Batam_10, Boat02, Chase_22), and they already reach scenery and characters through the same per-object path (12,959 scenery and 8,747 other objects lit by one). The limit is elsewhere: of 1,355,863 scenery objects 600,893 (44 %) fall back to the CPU's point colours, 517,649 for having more than 8 lights (up to 295 in Mine_10, 187 in Bonux, 130 in Mapmonde; 296,063 more have 5 to 8) and 112,052 for a spot or parallel-with-limit light (all the scenery of Cask_10, Cask_30, most of Nave_10 and Ski_60). Characters and other objects: 0.1 % (1,946 over 8 lights, 1,986 sinus or water colours). So the per-pixel lighting of the scenery holds for only half of it, and the CPU still lights the other half every frame. Split: VKL2a no limit of 8 (an object's lights as a variable tail of its per-draw data, the shader looping over the count); VKL2b the spot and parallel-with-limit lights in the shader; VKL2c tile light lists only if VKL2a's frame times ask for them (measured on the Arch box).

**VKL2a done (11.12.2026), no limit of 8 lights.** `GLI_C_lHwMaxObjectLights` is now the viewport list's size (300); the driver writes an object's lights after its points in the per-draw data (`GLI_tdstHwDrawData.a4_ulLights`: count, first word) and the shaders read them from there (`GLI_fn_stLight`); interface version 3. Measured on the Arch box, 70 levels, 900 frames each, every frame presented, ubi.ini `SceneryLights` 1, the lighting check (`R2_VK_LIGHTCHECK`, the shader's colour per point against the CPU's): points lit on the CPU 16,174,291 -> 460,890 (the rest: spot / limit lights, sinus, water); points compared 41.2 M -> 56.9 M; off by more than one level 6,858 -> 7,481 (623 more among the 15.7 M newly compared, largest unchanged: the 122 and 96 of two level loads, and their 6,813 of one, are there before). Frame times: the regress harness paces 60 steps a second whatever the ini (1,861 frames in 31 s with or without the frame limit), so they wait for the profiler (V4h); VKL2c (tile lists) only if they ask for it.

**VKL2b done (11.12.2026), spot and box lights.** Counted over 70 levels (Arch box, 1,800 frames): no spot light (`GLI_C_lHotSpotLight`) reaches an object; the parallel lights with limit (box lights, 158 in 5 levels: Cask_10, Cask_30, Nave_10, Ski_60, Rodeo_40; all map lights) pass the object test 39,516 times and light no point. The PC pipeline (`GLI_vSendObjectToParallelLightOtherType`) returns when the object's bounding sphere meets the light's (centre and radius from `GLI_vComputeLight_SphereBox`: the outer box's middle, half its diagonal); otherwise every point is at least the light's radius away and its points' test fails. The original console engine's light loop has an empty branch for the kind. So the hardware branch leaves the box light out of an object with a bounding sphere (`GLI_fn_vHwSetObjectLighting`), and the CPU lights only what still has a spot light. Lighting check, 70 levels, 900 frames, every frame presented, `SceneryLights` 1: points lit on the CPU 460,890 -> 0; off by more than one level 7,481 -> 7,481. Open: the Dreamcast's light module (order to the decomp: whether its sphere test runs the other way, which would make PC's a bug). Note: the levels' RLI holds the box lights (VKL0: Cask_30 mean RLI -7.7 against 0.37 from the direct terms, Ski_60 -0.14 against 0.09; colours -100, -10, -1: dark boxes, and orange 10, 5, 0 in Cask_10), so with `SceneryLights` on these levels lose them: VKL1d.

**VKL1d done (11.12.2026), box lights in the scenery.** The decomp's reply to the Dreamcast question: the DC light module runs the same object test (return when dist(light sphere centre, object centre) < object radius + light radius), so the box light lights nothing while playing on PC, DC and iOS alike: engine-wide, no BUGS row. The RLI holds it per point: the VKL0 fit with the box term (the ramps of the outer and inner box in light space times |normal z|, painting the ramps alone, every channel; no radius test) gives rms 0.001 on Cask_10, Ski_60, Rodeo_40, 0.012 on Cask_30 (mean RLI -7.709 against -7.709) and 0.047 on Nave_10 (r 0.999), against 0.24, 17.9, 3.4, 0.28 without it. So with `SceneryLights` on, the object test is skipped (`GLI_vSendObjectToParallelLightOtherType`, and the hardware branch keeps such an object on the CPU). Shots on Arch at 300 and 600 presents, setting 0 against 1: Cask_10 2.4 % -> 0 %, Nave_10 8.2 % -> 0 %, Ski_60 mean 0.4 -> 0.2; Cask_30 1.2/3.2 % both ways, a swinging sign only. Not in the shader yet (only these objects, 5 levels).

**VKL3 survey (11.12.2026), which lights the walls hide.** The survey probe (frame 120 of all 70 levels, Arch box) tests, for each map light and each scenery point it lights (term above 0.01; painting lights left out, they stay unshadowed), a segment from the point (0.1 off its surface) to the light (parallel: 200 against its axis) against the world's collision geometry (`HIE_bDetectIntersectSegmentWithSuperObject` from the father sector). Per light the share of its light (by term) that a wall stops: 0-10 % for 2,233 lights, 10-50 % for 309, 50-90 % for 98, 90-100 % for 158. So the levels' lights are mostly placed where they see what they light, with a distinct group behind walls or ceilings (fill lights). Per level the stopped share ranges from 0 % (Jail_20, nego_10) and under 10 % (Chase_10, Nave_10, Cask_30) to over half (Plum_10 52 %, Boat01 53 %, Learn_30 61 %, Astro_10 62 %, Batam_10 97 %, its one light). Consequence for L3: the class is measured, not tabled: at level load the engine runs the same test per map light and marks a light whose light is mostly stopped (over half) as fill (unshadowed); every other light is physical (shadowed by the shader's rays). Caveats: collision geometry is not the drawn geometry (decorations without collision cast no shadow in the test), and a per-level override stays possible. Split: VKL3a the class at load (engine), VKL3b shadows on the scenery and characters from physical lights, VKL3c the Shadows menu entry.

**VKL3a done (11.12.2026), the light class.** `SECT_fn_bIsFillLight` (`SCT/Specif/SectLgt.c`) runs the survey's test for a light the first time the hardware branch sends it with `Shadows` 1 (kept per light until the father sector changes): over half of its light at the scenery of the sectors that hold it stopped = fill. `GLI_tdstHwObjectLight` gains `ulFlags` (`GLI_C_ulHwLightUnshadowed`), interface version 4; the driver writes it into the record's kind word (z), the shadow shader skips its ray. Arch, six levels, 300 frames with `Shadows`, `PixelLighting`, `SceneryLights` 1: fill lights Morb_00 2, Learn_10 2, Plum_10 3, Astro_10 3, Batam_10 1, Jail_20 1 (50-100 % stopped); a level's lights classed within a few ms of its first frame. With `Shadows` 0 the flag stays 0 (no picture change).

**VKL3b first measurement (11.12.2026).** With `Shadows`, `PixelLighting`, `SceneryLights` 1 the scenery already receives the rays (Arch shots at 300/600 presents against `Shadows` 0): Morb_00 0.5/0.6 %, Learn_10 0.03/0.14 % of pixels differ (Rayman's own shadow), but Plum_10 33/10 % and Astro_10 23/0 %: whole walls and Rayman's front go dark. Probes: leaving blended, alpha-tested and colour-keyed draws out of the top-level structure (kept: a glow or cut-out would stop rays as a whole face) 22.9 -> 21.6 %; stopping the ray 1 unit before a spherical light: no change; parallel lights unshadowed: Plum_10 0.09/0.12 %, Astro_10 0/0 %. So it is the parallel lights: their ray (1000 against the axis) leaves the room through its drawn shell; the classifier's collision test does not see it (no change with its ray at 1000 too: the shells have no collision). Decided (user, 11.12.2026): the class is measured on the GPU, by the shadow shader's own rays against the drawn geometry (VKL3b1).

**V4e1 done (11.12.2026), what marks water.** Nothing in the data: a probe of the textures the hardware branch is offered (file name, `ulTextureCaps`, draw mask, count; `tools/local/watprobe*`) in Learn_10, Water_10, Water_20, Whale_00, Whale_05, Morb_00 (Boat01 drew none; Sea_10 hung in that run, the earlier sweeps pass it) finds the water surfaces as `textures_temple_eau\eau_eau_txy_aaa.tga` (caps 0x80000208; Water_10, Whale_00, Whale_05, the menu) and `textures_beach\eau2_anu_txy.tga` (0x80000008, Water_10), and their caps are those of shadow blobs, alphabet letters, stars and background planes; the `eau_` prefix names the water temple's walls and floors too. Decision (user, 11.12.2026): reflective surfaces by a table of water texture file names in the port (a deviation). Next: e2a the table's entries from a sweep of all 70 levels (candidates by name and blended caps, each checked on a shot), e2b the reflection rays.

**V4e survey (11.12.2026), reflections.** What the engine reflects on PC: nothing. Its mirror pass (`SCT_fn_vSendSectorWhereIAmToViewportWithMirror`: the camera mirrored in each visible mirror, the scene drawn again clipped to the mirror, the water plane set for a one-face mirror) finds mirror super-objects (`HIE_fn_hFindAllMirrorsInHierarchy`, types Mirror, PO_Mirror, IPO_Mirror); a count over the static and dynamic worlds of all 70 levels finds none, and over 900 frames per level the pass collects none. Chromed materials (environment UVs, `GLI_C_lIsNotChromed` clear): of 2,823,786 element draws offered to the hardware branch in 70 levels x 600 frames, none chromed, none water-culled or water-clipped; 2,782,606 taken (98.5 %), 24,188 under the sinus effect, 16,992 without a GPU element. Water is ordinary blended geometry the hardware branch draws; blended draws are not in the ray scene (only opaque ones cast). So ray-traced reflections are a new effect, not a replacement: e1 find what marks a reflective surface (water) among the blended draws (material, texture, sector water flags; probe in the water levels); e2 one reflection ray per pixel of those draws along the mirrored view, the colour at the hit as the bounce's (`GLI_fn_vHitColor`: lit colour x texture mean, so a soft reflection; true texels at the hit need the hit's UVs and every texture bound, a later step) and the sky's colour where it misses, blended by a Fresnel term; ubi.ini `Reflections` (quality 9), shots and GPU time on Arch; e3 its row on the Lighting page. Probes: `tools/local/mirprobe*`, `tools/local/hwgateprobe*`.

**VKL4c3 done (11.12.2026), the Global illumination row.** The Lighting page's fifth row (text handle 19026); the three ray-traced rows are one table in GAM_advset.c (`gs_a_stRayTraced`: text, action, quality, ubi.ini key, texts) read by the text and action handlers. Menu run on Arch (`tools/local/advset_gi_arch_input.txt`): on, off, on, back to the main menu, ubi.ini `GlobalIllumination=1`, Shadows and AO rows shown off.

**VKL4c2 done (11.12.2026), one-bounce GI (ubi.ini only).** Quality 8 (`GLD_PC_C_lQualityGlobalIllumination`, ubi.ini `GlobalIllumination`, default 0; the Vulkan driver's limit as AO's). The per-draw record's `v_Params.w` is now the frame's rays (1 shadows, 2 AO, 4 bounce), `z` the short rays' length when AO or the bounce is on. The light formula of `GLI_HwLight.glsl` is split into `GLI_fn_bLightFactor` (one light's factor at a point) and the loop of `GLI_fn_vLightColor`; the lighting check after the split (`R2_VK_LIGHTCHECK`, 6 levels, 600 frames each, `SceneryLights` 1): 3,913,689 points compared, none off by more than one level, fog none off. The AO rays (`GLI_fn_vAmbientRays`) that hit something add the light leaving the hit (`GLI_fn_vHitColor`: the hit draw's lights at the object-space hit, the normal facing the ray, unshadowed, through its colour terms, times its texture's mean), mean over the 8 rays, times `C_xBounceStrength` 3 (user, 11.12.2026: 1, the physical scale, changed 0.03-0.24 % of pixels; 3 changes Plum_00 1.8 %, mean 3.0, colour bleeding off the ground and the red structure). Off: identical to VKL4c1 (0.00 %, mean 0.0); AO alone unchanged. GPU time at 1920x1080 on the RX 9060 XT: GI 6.4 ms average (at most 11-14 ms), AO + GI 6.4 ms, AO 4.8-5.0 ms, neither 0.5 ms. Shots `build/arch/gi_shots`.

**VKL4c1 done (11.12.2026), the records reachable from a hit.** The draw-data buffer is also bound whole (set 1 binding 1, read as `vec4` records), an instance's custom index is its draw record's offset / 16 (`C_ulHwRecordUnit`), and each record carries the bound texture's mean colour (`v_Texture`; vk_tex.c: at most 8 x 8 texels of the smallest uploaded level, the key's texels left out; white without a texture). Check `R2_VK_HITCHECK` (counts in the AO rays' hits at every 16th pixel whether the hit's record holds the frame's near plane): Learn_10 20,703,555 of 20,703,555, Plum_00 40,318,419 of 40,318,419 over 600 frames. Picture: AO off identical to before (0.00 %, mean 0.0), AO on 0.00 % (mean 0.2 Learn_10, 0.0 Plum_00); GPU time unchanged (4.7-4.8 ms with AO).

**VKL4c survey (11.12.2026), one-bounce GI.** What a bounce ray can read where it hits: today nothing but the hit. The scene's instances are the opaque hardware draws of the frame (`fn_vAddInstance`, vk_hw.c), their custom index is the instance's number, and the fragment shader sees only its own draw's record (`GLI_tdstHwDrawData`, a dynamic storage buffer offset per draw), its own texture, the scene and the stop counts; no other draw's texture, vertices or lights. What the bounce needs at a hit is the light leaving that surface: (1) its incoming light: the hit draw's record already holds its object lights, matrices and colour terms, so `GLI_fn_vLightColor` can be evaluated at the hit point with that record, once the buffer is also bound whole (non-dynamic) and the instance's custom index names the record (offset / the storage alignment: 24 bits reach far past the frame's data); (2) its albedo: the texture's mean colour, kept per texture when it is loaded and written into the draw record (no bindless textures: per-draw mean x the draw's `v_ColorsMul` is the coarse colour a one-bounce term needs). Cost: the bounce reuses AO's rays (a ray that hits gives the bounce, one that misses gives no occlusion), so GI on top of AO adds only the light evaluation at the hits, not new rays; without AO, the same 8 rays (about 4.5 ms at 1920x1080 on the RX 9060 XT). Order: c1 the records reachable from a hit (whole binding, custom index, texture mean); c2 the bounce in `GLI_HwElement.frag` (ubi.ini `GlobalIllumination`, quality 8), shots and GPU time on Arch; c3 its row on the Lighting page.

**VKL4b done (11.12.2026), the Ambient occlusion row.** The Lighting page's fourth row (text handle 19025), active as the Shadows row (`fn_bRayTraced`: per-pixel lighting on, the driver's ray limit). Menu run on Arch (`tools/local/advset_ao_arch_input.txt`, `R2_REGRESS_ADVSET=1`, `--ini LanguageChosen=1`): on, off, on, back to the main menu, ubi.ini `AmbientOcclusion=1`.

**VKL4a done (11.12.2026), ray-traced AO (ubi.ini only).** Quality 7 (`GLD_PC_C_lQualityAmbientOcclusion`, ubi.ini `AmbientOcclusion`, default 0); the Vulkan driver's limit 1 where it made the ray-traced fragment shader, which a frame now uses for shadows or AO (`GLI_fn_lHwRays`; per-draw `v_Params` z = AO ray length, w = shadows on). First built on the ambient lights' term alone (the survey's plan): 0-0.6 % of pixels changed at up to 3.8 ms, nearly invisible; so (user, 11.12.2026) AO darkens the whole lit colour of the GPU-lit draws: 8 cosine-weighted rays per pixel about the normal (a fixed rotation per pixel of a 4 x 4 tile), 3 world units long, colour x (1 - 0.7 x share stopped). Shots on Arch at 600 presents, AO on vs off (`SceneryLights`, `PixelLighting` 1): the slopes and tree feet of Learn_10 and Plum_00's crevice darker (Plum_00 2.6 % of pixels, mean 3.9; Batam_10 1.6 % with 1-unit rays); off identical to the build before (Learn_10 0.00 %). GPU time 0.3-0.6 ms -> 4.8-4.9 ms average (at most 11 ms) at 1920x1080 on the RX 9060 XT: fewer rays or half resolution if it matters (V4h).

**H1 (12.12.2026): the x86 wide build loads the native objects by default.** For the regular renderers to get the scene in world space (user, 11.12.2026: shadows, lights and per-pixel lighting on every regular driver, not only on ray-tracing hardware), the x86 build with `R2_WIDE_LEVELS` now runs mode 3 without `R2_WIDE_NATIVE` (natives only, as the 64-bit targets; `GAM_fn_ucWideNativeMode`), so its elements get their GPU twins and Vulkan draws them with the hardware branch; `R2_WIDE_NATIVE=0` keeps the relocated load for tests. Measured on Windows x86 Vulkan, every frame presented: all 70 levels + the 5 scenarios of `build-vkw` with mode 3 against `build-vk` (relocated, no hardware branch): every state field equal in all 76 runs, only `drv.3d` (the PC branch's draw count) differs, 70,514 frames; the build without the variable equals the run with `R2_WIDE_NATIVE=3` (suite 5/5); peak working set Mine_10 235 -> 241 MB, Nave_10 234 -> 237 MB, run time +1 s. The CMake default of `R2_WIDE_LEVELS` stays OFF (gates); the play build uses it. Next: H2, the hardware branch on GL3.

**H2a (12.12.2026): the GL3 driver announces the hardware branch and keeps the elements resident.** `GliGL3vf.dll/src/render/ogl_hw.c`, in the Vulkan driver's form: `GLI_DRV_lGetDllInfo("Hardware")` answers `GLI_C_lHardwareVersion`, the nine entry points are exported, each element's vertices and indices go into a 16 MB buffer object shared by many (`GL_COPY_WRITE_BUFFER`, so no binding of the draws changes; GL orders uploads and frees after the draws, nothing waits). What the two drivers share moved to `GliGL3vf.dll/src/render/hw_shared.c` (compiled by both, as `tex_convert.c`): the vertices (13 words, tangents from the UV derivatives) and the free-range lists, so both make the same vertices. Every draw is still refused (the PC branch draws it); the shaders are H2b. Measured: GL3 and Vulkan make the same elements (Morb_00 915 resident, 14950 vertices; Learn_10 712, 10262); GL3 all 70 levels natives vs relocated identical; Vulkan suite (`--present 1`) identical to H1's.

**H2b (12.12.2026): the GL3 driver draws the resident elements.** `GLI_DRV_xSendElementIndexedTriangles` (`ogl_hw.c`) builds the draw's data with the Vulkan driver's code, now shared (`hw_shared.c`: `GLI_fn_bHwDrawable` the refusals, `GLI_fn_vHwBuildDrawData` header, points and lights; the Vulkan driver adds only what its rays read), and `GLI_fn_bDrawHwElement` (`ogl_draw.c`) draws it by a second program under the PC branch's states: `GliGL3vf.dll/shaders/GLI_HwElement.vert` (the Vulkan shader in GL's form: y turned over, depth z = 2 - w k for GL's [-1, 1]) after the shared `GLI_HwLight.glsl` with `GLI_GL`, whose branch reads the header as a uniform block (std140, the same layout) and the points and lights from a texture buffer (R32UI) over the same 4 MB ring (orphaned when full; the points' first word in `v_Lights.z`); GLSL 3.30 has no `precise` (left out) nor `bitfieldExtract` (a function of another name). The element draws add culling (counter-clockwise front, the same faces as Vulkan's), the clip window as a scissor and the near plane as `gl_ClipDistance`; every PC branch draw selects its own program again, which turns them off. Measured (same exe, `build-vk`, elements vs `R2_WIDE_NATIVE=0`, read-back shots of Morb_00 and Learn_10 at frames 90-360): GL3 elements vs Vulkan elements 0.1-3.0 % of pixels over tolerance 2 (mean 0.5-1.2), as close as the two drivers' PC branches (1.9-37 %, mean 0.8-1.9; two frames of Learn_10 jitter in both); against GL3's PC branch, faces cut by the screen edges a few levels brighter, the V1d2 difference (the CPU's truncating clip interpolation), also with the CPU's colours forced. GL3 all 70 levels identical to H2a's except `drv.3d` (75/75); Vulkan suite (`--present 1`) identical to H2a's; wall time of 1500 frames 5-6 s against 6-8 s (Intel UHD 620, rough; H2d measures).

**H2c (12.12.2026): per-pixel lighting on GL3.** `GliGL3vf.dll/shaders/GLI_HwElement.frag` is the Vulkan driver's shader of that name in GL's form without its rays (they need ray queries); `GLI_HwElement.vert` built with `GLI_HW_PIXEL` hands it the start colour, position, normal and camera point. The driver links a third program of the two after `GLI_HwLight.glsl` (`GLI_GL`, `GLI_HW_PIXEL`), gives the quality limit 1 when it links (`GLD_PC_C_lQualityPixelLighting`, as the Vulkan driver) and takes it for each element draw while the quality is 1; the ray-traced rows stay inactive (no limit). Measured (`build-vk`, `PixelLighting=1`, read-back shots of Morb_00 and Learn_10, frames 90-360): GL3 per pixel vs Vulkan per pixel 0.01-2.5 % of pixels over tolerance 2 (mean 0.2-1.0), while per pixel vs per point differs on 60 % of Morb_00's pixels in both drivers; menu run (`R2_REGRESS_ADVSET=1`): with GL3 the Lighting page's Per-pixel lighting row is reached and set (ubi.ini `PixelLighting=1`). GL3 all 70 levels identical to H2b's with the quality 0 and with it 1 (75/75 each).

**H2d (12.12.2026): the hardware branch's cost, Windows x86 Intel.** Profiler build of `build-vk`'s options (`build-prof-wide`), Tracy capture per run with `R2_PRF_NOVSYNC=1` and `--present 1`, frames 300-1200 of Morb_00, Learn_10 and Ski_10, the hardware branch against the PC branch (`R2_WIDE_NATIVE=0`) in the same exe, two interleaved rounds (Intel UHD 620). Median ms, main loop / frame to frame:

| level | GL3 elements | GL3 PC branch | Vulkan elements | Vulkan PC branch |
|---|---|---|---|---|
| Morb_00 | 3.01 / 3.78 | 1.50 / 2.32 | 2.48 / 3.11 | 2.44 / 3.06 |
| Learn_10 | 2.35 / 2.98 | 1.47 / 2.12 | 2.39 / 3.10 | 2.21 / 2.84 |
| Ski_10 | 2.48 / 3.14 | 1.46 / 2.11 | 2.60 / 3.25 | 2.48 / 3.13 |

On Vulkan the two branches cost the same; the elements' p90 is lower (3.5-5.0 against 4.2-5.1 ms). On GL3 the elements cost about 1 ms more per frame: the driver's draw zone (`DrvDraw` self time) doubles (Ski_10: 1720 against 779 ms over the run) and the flip waits longer. Each element draw flushes the PC branch's batched draws, captures and applies the states again, uploads its data (`BufferSubData` into the ring: header, 16 bytes per point, the lights) and sets five vertex attributes: about 20 GL calls where the PC branch batches. Decision: the play folder's `Rayman2_gl.exe` stays the narrow build (the hardware branch would make it slower on this GPU) until H2e brings the GL3 elements to at most the PC branch's cost; NVIDIA and Linux numbers are measured with H2e (WSL's GL is no measure).

**H2e1 (12.12.2026): the GL3 element draws kept back.** Tracy variants (a switch skipping one part of each element draw, Ski_10): without the data's upload the elements cost as the PC branch (2.13 against 2.08 ms frame to frame, 3.14 with it); the upload of the header alone costs as much as the whole (3.30), an unsynchronized mapped write more (5.43); skipping the states' apply or the vertex attributes gains nothing. So each upload call is the cost. The element draws are now kept back (`fn_vFlushHwDraws`, `ogl_draw.c`) with their states, culling and scissor, their data staged in a copy of the ring; one `BufferSubData` sends the staged range before the next PC branch draw, a clear, a bitmap, a texture load, a new element's upload (`ogl_hw.c`) or the flip, then the draws follow in their order; culling, scissor and the screen size are set only where they change. `glDrawElementsBaseVertex` from one set of vertex attributes per chunk (elements on whole vertices) drew nothing on the Intel UHD 620, without a GL error, even with base 0 and the attributes per draw it drew only with base 0: not used. Measured (H2d's method): GL3 elements 2.18 / 2.27 / 2.71 ms frame to frame against the PC branch's 1.88 / 2.04 / 2.22 (Morb_00, Learn_10, Ski_10; H2d: about 1 ms more, now 0.2-0.5); Vulkan unchanged. Shots: GL3 elements vs H2b's as two runs of the same exe (1.5-2 % of pixels, particles); GL3 all 70 levels identical to H2c (75/75), suite after the element flush identical.

**H2e2 (12.12.2026): the lights four words at a time.** With the uploads gone the GL3 elements' extra time was the GPU's: Tracy's GPU time per frame 2.47 against the PC branch's 1.63 ms (Morb_00), the driver waiting in `DrawElements` (51 draws per frame against 33; skipping the draw call itself removed the difference, skipping the attributes, the block's binding or the states did not). The GL form read every point and light word with its own texel fetch, 20 per light per point. `GLI_HwLight.glsl` now reads a light's vectors and a point's start colour through `GLI_fn_v4PointWords` (GL: one fetch of a second texture buffer view of the ring, RGBA32UI on unit 2, every light's and point's first word being a multiple of 4; Vulkan: the same four words of the storage block). GPU time 1.75 against 1.45 ms (Morb_00), 1.60 against 1.36 (Ski_10); frame to frame 1.62 / 1.64 against 1.42 / 1.44 ms. The rest is the method's: the GPU shades every point of an element (1.9 times the PC branch's points, which the CPU culls first) and lights them. GL3 shots as run to run against H2e1, Vulkan shots as run to run against H2b; GL3 all 70 levels identical to H2c (75/75), Vulkan suite (`--present 1`) identical to H2a's.

**S1a (12.12.2026): the Shadows setting in the engine's form.** The original engine caps every character's shadow quality (its 3dData's: 0 none, 1 blob, 2 complex) by a general level set by `SHW_fn_vSetLevelOfQualityOfShadows`; the PC game kept neither. New `SHW/Specif/ShwLevel.c` brings the level back: ubi.ini `Shadows` (quality index 5) and the Lighting page's Shadows row set it to 2 (the drawn actors cast a shadow, drawn by the driver) or 1 (the original PC game); the blob stays at both. The row is active while the bound driver gives a Shadows limit of 1, that is, while it draws them: the Vulkan driver gives it every frame (its ray-traced shadows need per-pixel lighting on and ray queries, 64-bit), the OpenGL driver from S1c on; with no driver drawing them the row stays inactive as before. Checks: menu runs (Vulkan x86 on Intel and GL3, PixelLighting=1: the cursor passes over the inactive Shadows row), GL3 all 70 levels identical to H2e2, Vulkan suite identical to H2a.

**S1b1 (12.12.2026): one ordered queue of the frame's draws (GL3).** The PC branch's draws and the element draws were kept back in two queues, each drawing the other's first whenever they alternated. Now an element draw records how many of the PC branch's draws came before it, and `GLI_fn_vFlushDraws` draws both in the order they came: the vertices in one upload, the element data in another (`fn_vDrawHwDraw` keeps the GL states the last element draw set and sets them again after a PC branch's draw). A probe counted the flushes holding element draws: 1.01 to 1.03 per frame (Morb_00, Ski_10, Learn_10; a second flush in Morb_00 holds only the PC branch's draws), so a shadow map drawn at the flush is ready before every draw of the frame (S1b3). GL3 shots identical to H2e2 (every pixel), all 70 levels identical (75/75), frame to frame as H2e2 within the runs' spread.

**S1b2 (12.12.2026): the casters marked by the engine.** The sector's character draw (`SCT/Sectdraw.c`, fenced) calls `SHW_fn_vSetShadowCaster` around each actor's send; at level 2 that sets `GLI_fn_vHwSetShadowCaster`, and the hardware branch flags the objects sent meanwhile `GLI_C_ulHwObjectCastsShadow` (`GLI/hwdrv_st.h`). The OpenGL driver keeps the flag with each element draw kept back. The PC branch's draws (screen space) cast nothing. A probe counted the element draws per frame: Morb_00 39 of which 16 casters, Learn_10 53 to 58 with 8 to 13, Ski_10 41 with 16 (Shadows=1; none at 0). GL3 all 70 levels identical with Shadows 0 and 1, Vulkan suite identical.

**S1b3 (12.12.2026): the drawn actors' shadow map (GL3).** `SHW_fn_vInitShadowView`, called by the frame's shadow counter (`SHW_fn_vInitShadowCounter`, fenced), makes the frame's view at level 2: straight down, orthographic, 40 m square around the main actor, from 30 m above it to 50 m below (`SHW/ShwLevel.h`); `GLI_fn_vHwSetShadowView` hands it to the driver in the hardware camera (`GLI_tdstHwCamera.stShadow`, interface version 6). At the flush, before the frame's draws, the OpenGL driver draws the element draws flagged casters into a 2048 x 2048 depth texture (2 cm a texel; `GLI_HwShadow.vert`, depth only, both faces), the view's centre moved to whole texels so that still casters keep their texels; target and texture made at the first map (none when GL refuses them). Dumps of the map (Morb_00, Learn_10, Ski_10, frames 300 to 900) show Rayman from above at the centre: body, hands and feet apart. Nothing samples it yet (S1c): GL3 all 70 levels identical with Shadows 0 and 1, Vulkan suite identical; Tracy (Intel UHD 620, Morb_00 / Ski_10) frame to frame 1.22 / 1.25 ms with the map against 1.22 / 1.39 without, within the runs' spread.

**S1c (12.12.2026): the elements receive the actors' shadow (GL3).** Both element programs (vertex and per-pixel lighting) read the map (unit 3) through `GLI_HwShadow.glsl` (built with `GLI_HW_SHADOW_MAP`; `GLI_HW_SHADOW` stays the Vulkan traced shadows' name): the point's place in the map's view, moved 5 cm out along its normal, then a blocker search and a 16-sample filter as wide as the distance to the casters gives (2.5 texels a metre: sharp at the feet, softer higher up), darkening to 0.45 of the colour. The map pass adds a slope-scaled offset (`glPolygonOffset(2, 4)`); without both, Rayman's hair and face showed dotted self-shadow (Learn_10 close-up). To keep the cost down the driver gives the shaders up to 8 squares around the casters (their bounding spheres, made at the element's load, through the draw's object matrix, widened by the filter), and a point outside every one reads no texel; inside one, 5 samples come first. Tracy (Intel UHD 620, 1080p, Morb_00 / Ski_10, frame to frame): 1.28 / 1.42 ms off, 1.73 / 1.84 ms on (the plain filter everywhere cost 2.2 / 2.3; one sample everywhere 1.7). TL-path draws (the PC branch's own: sprites, the menus) receive nothing. GL3 init sets the Shadows limit 1 when the depth-only program builds, so the Lighting page's row turns active (menu run: Shadows toggled on). Shots (Morb_00, Ski_10, Learn_10, Plum_00, Nave_10, Shadows 1 against 0): Rayman's shadow on the ground under him and on his own body, up to 7 % of the picture's pixels changed in Learn_10's play; GL3 all 70 levels identical with Shadows 0, Vulkan suite identical.

**S1d (12.12.2026): the actors' shadow map in the Vulkan driver.** Where the ray-traced shadows do not run (no ray queries, 32-bit, or Per-pixel lighting off) the Vulkan driver draws the same map as the OpenGL driver: the shared parts move to the drivers' common files (`GLI_HwShadow.glsl` with both bindings, `GLI_fn_vShadowPoint`; map size, bounding sphere, snapped view and caster squares in `hw_shared.c`). The casters are recorded while the frame's draws are, into a second command buffer that renders a 2048 x 2048 depth image (`GLI_HwShadow.vert`, depth bias 4 / 2, both faces) and is submitted before the frame's; the view and the squares go in a storage block at the start of the frame's hardware buffer (set 1, binding 4), the map at binding 3. Receivers (both element programs and the TL path's element pipeline) take a pipeline variant built with `GLI_HW_SHADOW_MAP` once a map was laid out. The Shadows limit is 1 while either kind runs. Shots (Learn_10, Shadows 1, vertex and per-pixel lighting, Intel UHD 620 without ray queries): the shadows of the GL3 driver, pictures within 0.1 % of GL3's but at the start and one turn; Vulkan x86_64 on the Arch box (ray queries) draws the traced shadows with Per-pixel lighting and the map without. GL3 all 70 levels identical with Shadows 0, Vulkan suite identical; menu run (Vulkan, Intel): the Shadows row active. Cost (Tracy, Intel UHD 620, Morb_00 / Ski_10, MainLoop median): 2.34 / 2.55 ms off, 4.41 / 4.59 ms on, several times the GL3 driver's: S1e.

**S1e (12.12.2026, first part): the Vulkan driver's cost with Shadows on.** Most of S1d's measured cost was not the map: the same +1.7 ms showed with the map pass skipped and with the driver before S1d. Tracy put it in the submission (Flip): with the Shadows setting on, the engine gives each object light its class slot, the driver held every draw's lights as object-light pairs (also where no shadow ray is cast) and walked all 65536 pairs at each submission to log their classes, every frame. The pairs are now held only while the frame casts shadow rays, the classes' counts follow each change, and the report comes when they change (9a33020). Intel UHD 620, 32-bit, Morb_00 / Ski_10, MainLoop median: 2.39 / 2.76 ms off, 2.71 / 2.67 ms on (4.41 / 4.59 before). The ray-traced classes still decide (x86_64, RX 9060 XT: 12 shadowed, 6 fill after Learn_10's 1500 frames).

**S1e (12.12.2026): the shadows' cost.** Tracy, MainLoop median, Morb_00 / Ski_10, 1200 frames less the first 300, two interleaved runs. Intel UHD 620 (32-bit, 1080p): OpenGL 1.56 / 1.51 ms off, 2.05 / 2.11 ms with the map; Vulkan 2.39 / 2.76 ms off, 2.71 / 2.67 ms with the map. AMD RX 9060 XT (x86_64 Linux, Vulkan): 0.50 / 0.51 ms off, 0.59 / 0.62 ms with the map, 0.56 / 0.57 ms with Per-pixel lighting, 0.74 / 0.74 ms with its ray-traced shadows. The map stays 2048 x 2048 for now; NVIDIA numbers and the map size for an MX130 class card wait for those machines (H2f).

**S2a (12.12.2026): morph copies drawn from their sources' twins (engine).** The butterflies (`popolopoi`) have no sprite elements: their body's elements take the hardware branch (and cast, as solid cards), but their wings are morph copies (`MOR_fn_xCopyGeometricObjectForMorph`) whose points the morph task sets every frame; they have no GPU twin and took the PC branch, unlit by the element shaders and out of the shadow map (Ly_20: 873 of the family's 1,280 element draws in 1500 frames). The original engine's console morph builds the copy's display list from the two sources' lists at the ratio (`DS_GenerateMorphGfxList`); likewise `MOR_fn_vMorphTo` now records each level of detail's copy with its start, end and ratio (`GLI_fn_vHwSetMorph`, the list cleared at the frame's morph step), and `GLI_fn_bHwSendElement` sends a copy's element through the optional driver entry `GLI_DRV_xSendElementMorphTriangles` (start twin, end twin, ratio) when both twins exist and the three elements have the same faces and UV indices (the copy also the start's UVs); otherwise the PC branch as before. A probe (Ly_20): 512 copy elements, all with both twins, 479 alike. No driver exports the entry yet (S2b, S2c): GL3 all 70 levels and the Vulkan suite identical.

**S2b (12.12.2026): the OpenGL driver's morph draw.** GliGL3vf exports `GLI_DRV_xSendElementMorphTriangles`: the draw keeps the end element's vertex buffer and offset beside the start's, binds its positions and normals as two more vertex attributes (`a_EndPosition`, `a_EndNormal`, on only for morph draws) and hands the ratio in the draw data's `v_Lights.w` (its bits; 0: not a morph). The element and shadow-map vertex programs move the point (as `MOR_fn_vMorphTo`: (end - start) * ratio + start) and the normal (mixed, normalised: the engine computes the copy's normals again from its points) before the lighting, the per-pixel inputs and the shadow point. Shots (Ly_20, Shadows 1): the butterflies' wings keep their shape, now lit by the element shaders and casting into the actors' map; the waving flags are morphs too. Game state identical in all 76 parts against S2a (only `drv.3d`, the PC branch's draws, falls); Vulkan suite identical (no entry yet). Learn_30's shots differ as much between two runs of the same build (the read-back's flips), so they prove nothing here.

**S2c (12.12.2026): the Vulkan driver's morph draw.** GliVKvf exports `GLI_DRV_xSendElementMorphTriangles` as GliGL3vf does: the element and shadow-map pipelines take a second vertex binding (locations 5 and 6: the end element's position and normal), bound to the end element for a morph and to the element itself for any other draw (one `vkCmdBindVertexBuffers` of two buffers, no pipeline variant); the vertex programs move point and normal by the ratio in `v_Lights.w`. A morph's acceleration structure would be its start's shape, so morph draws are left out of the frame's top-level structure: they receive traced shadows but cast none (the shadow map takes them). Shots (Ly_20, map and per-pixel): the wings drawn as with the PC branch, lit by the element shaders; the pairs' larger differences are the level's text animation on other presents in the two runs. Vulkan suite: game state identical to `h2a_vk_suite1`, `drv.3d` lower. The ray-traced path is unchecked here (Intel UHD 620 has no ray queries; the Arch box was offline).

**S2d1 (12.12.2026): cut-out casters in the OpenGL shadow map.** A probe counted the shadow casters' device states: every caster draw that is not opaque is alpha-tested (none blended, none colour-keyed): Ly_20 9,670 of 60,416, Learn_10 2,681 of 18,432, Morb_00 3,080 of 22,528, Ski_10 7,874 of 26,624. They cast their whole faces. The kept element draw now records, for a caster with alpha test or colour key and a texture with alpha, the texture and the alpha its texels cast from (the alpha reference, at least the colour key's 0.5/255); the shadow program takes the UVs and discards the texels below it (`GLI_HwShadow.frag`), texture alpha only (the vertex alpha is left out). Shots (Morb_00, Shadows 1): the streaks a see-through part of the portal cast on the wall and floor are mostly gone. GL3 all 76 parts identical (Shadows 0). Also checked on the Arch box: S2a to S2c build for x86_64 and run Ly_20 with the map and with ray queries, no validation message.

**S2d2 (12.12.2026): cut-out casters in the Vulkan shadow map.** The map's pipeline, depth only until now, gets a fragment shader (`GliVKvf.dll/shaders/GLI_HwShadow.frag`, as GL3's): the vertex shader hands on the UVs, `GLI_fn_vDrawHwCaster` binds the draw's texture set (set 0; the white texture for a caster that is not a cut-out) and pushes the alpha its texels cast from beside the view (fragment push range at 64 bytes; -1: every texel), taken from the device states as in S2d1. A probe (Morb_00): 889 of 6,144 caster draws take the cut-out path, the switch works both ways; the shots show no change at the frames taken (Vulkan's map never had the streaks GL3's showed under the portal; other pairs drift with the level's animation). Vulkan suite identical (game state; fewer PC branch draws since S2c); Arch box (x86_64, Radeon): Morb_00 with the map and with ray queries, no validation message.

**L0 (12.12.2026): which moving things look like light sources, and which carry a light.** Survey of the 67 playable levels (300 frames each, one launch per half): per actor family whether its actors carry an engine light (`tdstEngineObject.h_MSLight` with a `GLI_tdstLight_`), how often it is on, its type and colour. Only 9 family/script pairs in 9 levels carry one, all props or cinematics (beams `faisceau`, a chest, smoke, a magic plaster), white (0.8) parallel or spherical lights. None of what the player sees as a light source carries one: `Lums` (37 of 43 levels in the first pass, the most frequent family by far), `boule_feu` (fireballs, 9 levels), `flamme`, `flaque_plouf_lave`, `ly` (fairy), the shots (`megashoot`, `gen_shoot_zde`). The lum kinds are not told apart by model type (the model names are their scripts'). The way in: a hardware draw already takes up to `GLI_C_lHwMaxObjectLights` (300) lights from the viewport's list, which the sectors' dynamic lights fill through `GLI_vAddLightToViewport`; a moving light is one more spherical `GLI_tdstLight_` added there each frame at a luminous actor, so the drivers need nothing new. Open: the lum kinds' colours (personal type, state or the drawn material), and the family of Rayman's shot.

**L1a (12.12.2026): moving lights.** `SCT/Specif/SectMov.c`, ubi.ini `MovingLights` (no menu entry until the menu's redesign, user 12.12.2026): each drawn actor (draw mask with `GLI_C_lDrawNothing`) of the sector and the sectors it sees whose family is in a table (Lums 1/0.8/0.35, near 1, far 8; boule_feu, flamme far 10; flaque_plouf_lave 6; ly, megashoot, gen_shoot_zde blue-white) gives a spherical `GLI_tdstLight_` at its global matrix's place, the 16 nearest the camera kept sorted, added to the viewport's list after `SECT_fn_vSendDynamicLightsFromWhereIAmToViewport`. The characters take them by their bounding sphere (`HIE_fn_vSendCharacterToViewport`); the scenery's draw keeps the activity table the last character's draw left, so `SECT_fn_vActivateMovingLights` marks them active before it (as `SectLgt.c` its map lights). Only the hardware element branch shows them (a build without it lights by the CPU pipeline, untested here). Shots (GL3, Intel): Water_10 the rock wall around the lums turns warm, broad per point, a soft local glow per pixel; 5 units of range lit almost nothing (Learn_30: one branch). Cost: 14 to 19 us a frame for the selection (CPU, Ly_20, Water_10, Learn_30). GL3 full run with the key off: all OK against s2d_gl3_nat.

**L1b (12.12.2026): the lights' colours.** A lum family's kinds are not told apart by their model or state in a way that holds across levels (yellow lums are `CHR_lums_basic` or `Alw_Lums_Model` in states 0, 3, 4 and 13; red ones `ARG_SerieRouge` state 0 or 2, but also `CHR_lums_basic` state 2 in Learn_31), and their designer variable reads the same for yellow and red. The texture each draws is named by its colour (`gra01j` .. `gra03j` jaune, `r` rouge, `b` bleu, `v` vert, `gra0n_lum`/`_lumbl` purple, `lums_corps_<colour>` the lum bodies, `lums_anneau` the purple ring). So around each character's send (`SCT/Sectdraw.c`) `SECT_fn_vMarkMovingLightTexture` keeps the selected texture and `SECT_fn_vNoteMovingLightTexture` reads the one the send left (`p_stCurrentTexture`): for a luminous actor a texture named in `gs_a_stTextureColour` gives its light the colour from the next frame on, kept per actor in a 1,024-slot table by its address. The colours are the textures' alpha-weighted average colours, measured at the GL3 upload, scaled to a brightest channel of 1. Rayman's shot is family `projectiles` (model `Alw_Projectile_Rayman_Model`; light survey with the play input, Learn_30, Ski_10), texture `shoot_white_adnzw_mxy` (near white, a little cyan), added. Shots (GL3 per pixel): Earth_10 the red lums tint the pillar tops red, Water_10 the yellow ones warm as before. GL3 full run with the key off: all OK against s2d_gl3_nat.

**L1c (12.12.2026): moving lights on Vulkan.** No code: the lights go through the hardware element branch's object lighting (`GLI_fn_vHwSetObjectLighting`), which both drivers take. Shots (Vulkan, Intel), setting on vs off at the same frames: Earth_10 per pixel the red lums tint the pillar tops red (40 to 53% of pixels differ), per point a few percent; Water_10 per point the yellow lum lights the rock wall above it. Arch (x64, Radeon RX 9060 XT, ray queries): Water_10 per point, and Earth_10 with shadows (rays) and per-pixel lighting, 900 frames each: exit 0, no validation message. The moving lights cast no shadow yet (L2).

**L2a (12.12.2026): the moving lights' ray-traced shadows (Vulkan).** The ray path already casts a shadow ray to each point light, but classes each light by its rays (`fn_vClassForRecord`): a light whose rays the drawn world mostly stops is taken for a fill light and left unshadowed, and the moving lights' 16 entries are refilled every frame (an entry is not the same light from frame to frame), so a measured class would mix lights. `SECT_fn_ulLightClassSlot` now gives a moving light (`SECT_fn_bIsMovingLight`, an entry of `SectMov.c`'s array) the slot `GLI_C_ulHwClassMoving`: the driver flags it (`v_Kind.z` 2) without a class, always shadowed, and the shader's ray stops at the light's near radius (the actor's own model lies inside: a light source does not shadow its own light). Arch (Radeon, rays, per pixel), the commit before vs this one at the same frames: Earth_10 2.6/2.0/0.9% of pixels differ, all darker (none brighter), sharp shapes by the red lums: pillar edges' shadows and the red light that leaked onto the pillars' far faces; the pillar tops the lums light stay lit. Water_10 unchanged (0.01%). Exit 0 both. GL3 full run with the key off: all OK against s2d_gl3_nat. Raster shadows (point-light shadow maps, GL3 and Vulkan without rays): L2b.

**L2b1 (12.12.2026): the moving lights' shadow maps (OpenGL, per pixel).** The two moving lights nearest the camera (`GLI_C_lHwNbPointShadows`) go to the driver with the camera (`a_a4_xPointShadow`: world position, far; `a_xPointShadowNear`; `GLI_fn_vHwSetPointShadows` from `SectMov.c`, none with shadows off; hardware version 6 to 7). Their class slot carries their number (`GLI_M_ulHwClassMoving(n)`), which the record's flags take (`v_Kind.z` 2, the number from bit 8; `hw_shared.c` and the Vulkan class). The GL3 driver, after the actors' map: per light a 256-texel depth cube, each face (`GLI_fn_vHwPointShadowFace`, GL's cube order) drawn from every element draw kept back whose bounding sphere meets the light's (`GLI_fn_bHwSphereMeetsLight`; a draw now keeps its sphere whether it casts the actors' shadow or not), by the shadow program in a cube mode (`u_Cube`; the fragment writes the distance over far, nothing within the light's near radius). The per-pixel program (`GLI_HW_POINT_SHADOW`) samples it compared and filtered 2 x 2 (`samplerCubeShadow`, units 4 and 5), the point moved 0.04 along its normal, the reference 0.04 (+1% of the distance) short. Per point lighting has no map. Shots (GL3, Intel), same build, maps withheld by a probe vs drawn: Earth_10 0.5 to 1% of pixels, all darker, the pillar edges' shapes the rays give (L2a); Water_10 f150 a wedge of floor below the left lum goes dark, and the Arch rays (Shadows 0 vs 1, same frame) darken the same wedge in the same shape (the niche's lip). (Water_10's frames 90, 270, 330 differ by timing between any two runs, L1c too.) GL3 full run with the key off: all OK; Vulkan Earth_10 400 frames with the keys on: exit 0. Not measured yet: the cube pass's cost (L2b2).

**L2b2a (12.12.2026): the cube pass's cost, per-face cull (OpenGL).** Measured with a probe (`glFinish` before and after the pass, Intel UHD, 1,500 frames, MovingLights, Shadows, PixelLighting): about 80 to 220 element draws go into the cubes per frame with maps (Earth_10 94, Water_10 80, Learn_30 200); the pass took 0.8 to 3.5 ms averaged over all frames, the same build varying by up to half between runs (Water_10 2.1, then 1.5 ms), against 0.04 to 0.5 ms with no maps. Each draw is now drawn only into the faces its bounding sphere can show in (`GLI_fn_ulHwSphereLightFaces`, a face's quarter turn wide view with the radius times the square root of 2; the masks per light in `gs_a_ucPointShadowFaces`): little gained (Earth_10 109 to 94 draws, Water_10 82 to 80; the scenery's large elements near a light span several faces). Same build, cull on vs off (probe): Earth_10 pixel identical, 15 frames. A steadier cost figure needs GPU timer queries or the Arch box (open: L2b2b measures it with the Vulkan cubes).

**L2b2b (12.12.2026): the moving lights' shadow cubes (Vulkan, no rays).** Where the shadows are not ray traced and the lighting is per pixel, the Vulkan driver draws the same cubes as the OpenGL driver: every drawn element whose bounding sphere may show in a light's cube is kept (`GLI_fn_vDrawHwPointCaster`, with its faces per light and a cut-out's texture, as the actors' caster: `fn_hCasterTexture`); at the submission the shadow commands (now begun once for the actors' map and the cubes: `fn_vOpenShadowCommands`) clear and draw each face of the lights with a caster (`fn_vDrawPointShadows`: one depth image, 2 x 6 layers, cube compatible, 256 texels, a view per face; pipeline as the actors' map's without bias, shaders `GLI_HwShadow.vert/.frag` with `GLI_HW_POINT_MAP`: the face's perspective, GL's depth range halved into Vulkan's, the distance over far written, nothing within the near radius). The per-pixel map shader (`GLI_HwElementMap.frag`, `GLI_HW_POINT_SHADOW`) reads them at set 1 bindings 5 and 6 (compared, linear), the lights at binding 7 (the frame's per-draw data, `C_ulHwPointShadowOffset`; far 0: no cube). The record's moving flag is now passed without rays too (`vk_hw.c`, it was dropped with the class slots). Measured: Water_10 (Windows, NVIDIA MX130, no ray queries) cubes withheld by a probe vs drawn, same build: 1.2 to 3.3% of pixels, all darker, the floor wedge below the left lum that the OpenGL cubes and the Arch rays give (L2b1); the x64 build under the validation layer (sync validation on), Water_10 and Earth_10 200 frames: no message; Arch ray-traced Water_10 against L2b1's: only the animated parts differ; GL3 full run with the key off: all OK. Not measured: the Vulkan pass's GPU time (open, with G1's timings).

**G1a (12.12.2026): bloom (Vulkan).** ubi.ini `Bloom` (quality `GLD_PC_C_lQualityBloom` 10, driver `C_lVKQualityBloom`; no menu entry) with the tone map (`HDR`): the target is made with `C_lToneMapBloom` in `gs_lToneMap`; before the tone map, `fn_vBloom` draws what the frame drew above 0.9 (its brightest channel, the hue kept; 2 x 2 texels averaged, `GLI_Bloom.frag`) into an image of half the picture's size, blits each of its 6 mips from the one before (linear), and the tone map (`GLI_ToneMap.frag` with `GLI_BLOOM`, set 1 the image, clamped and filtered) adds each mip times 0.35 before its curve. The device's limit: the floating-point format blitted and filtered (`gs_lBloomLimit`); a failure leaves the tone map alone. Shots (Windows, NVIDIA MX130, 1080p): Learn_30 the sun gets a halo, the magic sparkles a blue haze, the waterfall and the HUD's lum a glow (11 to 12% of pixels, mostly brighter); Water_10 little shines above white (2 to 4%). x64 under the validation layer (sync on), Learn_30 and Water_10: no message. GPU time (`R2_VK_GPUTIME`, 600 frames, two runs each): Learn_30 3.4 to 4.7 ms off, 4.2 ms on; Water_10 2.7 to 3.0 off, 3.4 to 3.6 on: about 0.6 ms, within the runs' spread. GL3 full run (key off): all OK. The OpenGL driver has no floating-point target: G1b.

**G1b1 (12.12.2026): the tone map in the OpenGL driver.** The GL3 driver drew into the window; with `HDR` (`C_lGLQualityToneMap` 3, its limit 1 once the pass builds) it now draws into a floating-point picture (RGBA16F colour, 24-bit depth textures, the drawable's size; `GLI_fn_vBindFrameTarget` after each swap and at `GLI_fn_vSetViewport`, every pass of its own returning to it), brought into the window before the swap and the frame's hash by one triangle (`GLI_fn_vToneMap`). The curve is one file for both drivers (`GliVKvf.dll/shaders/GLI_ToneMap.glsl`, included by the Vulkan pass, embedded before the GL pass). A target that cannot be made leaves the window (limit 0). Shots (Intel UHD 620, 1080p): Learn_30 the sun's near-white rolls off as with Vulkan, the rest unchanged (4 to 6% of pixels, all darker); Vulkan's HDR shots after the shared curve: only animated parts differ between runs. GL3 full run (HDR off): all OK; a GL3 run with HDR, per-pixel lights, shadows and moving lights: exit 0.

**G1b2 (12.12.2026): bloom (OpenGL).** With `Bloom` and the GL3 tone map's picture (`C_lGLQualityBloom` 10, its limit 1 once both passes build): a half-size RGBA16F image with 6 mips and its target (`fn_bMakeBloom`, made and dropped in `GLI_fn_vBindFrameTarget`); in `GLI_fn_vToneMap` the bright pass into mip 0 (`GLI_Bloom.frag` of the GL3 shaders), `glGenerateMipmap` (new in the driver's GL functions), then the tone map with `GLI_BLOOM` adds the mips. The bright pass's threshold and the mip sum are now `GLI_fn_vBright` and `GLI_fn_vBloom` in the shared `GLI_ToneMap.glsl`, so the Vulkan and GL passes use one formula. Shots (Intel UHD 620, 1080p, HDR on): Learn_30 bloom on vs off: the sun's halo, the magic sparkles' haze, the HUD lum's glow (5 to 11% of pixels, nearly all brighter); Vulkan bloom after the move: 11 to 12% on vs off as before. GL3 full run (keys off): all OK; a GL3 run with HDR, bloom, per-pixel lights, shadows and moving lights: exit 0. Not measured: the GL pass's GPU time (the GL3 driver has no GPU timer outside the profiler build).

**H2f (12.12.2026): NVIDIA and Linux numbers.** H2d's method (Tracy, MainLoop median, frames 300-1200, two interleaved rounds, `R2_PRF_NOVSYNC=1`, `--present 1`), Morb_00 / Ski_10, ms. Windows x86, NVIDIA GeForce MX130 (OpenGL put on it by `SHIM_MCCOMPAT=0x800000001`), 1080p: OpenGL hardware branch 2.48 / 2.49, PC branch 2.31 / 2.03, shadow map 3.04 / 2.77, per-pixel 3.09 / 2.69, both 3.16 / 2.97; Vulkan 1.96 / 2.19, 1.89 / 2.15, 2.30 / 2.31, 2.56 / 2.20, 3.28 / 2.84 (rounds differ by up to 0.7 ms). The shadow map at 1024 a side (a local build): OpenGL 2.78 / 2.77, Vulkan 2.37 / 2.26, no gain worth its coarser shadows: the map stays 2048. Linux x86_64 (the AMD RX 9060 XT box), Vulkan: 0.23 / 0.24 every branch and per-pixel, 0.29 with the map, 0.30 / 0.28 with the rays; OpenGL (native, the hardware branch active: 915 elements resident in Morb_00, none refused) 0.24 to 0.32 in every mode: within the runs' noise. The wide build with the OpenGL driver goes to the play folder as a build of its own (`build-gl`'s options with wide levels and High FPS); the narrow `build-gl` stays as the test inputs expect it.

**VKL4 survey (11.12.2026), the ambient term AO would darken.** The PC pipeline adds the ambient lights' sum (`GLI_aDEF_stColorsRLIA`, from `GLI_vSendObjectToLights`) once per object: `GLI_stColorsAdd` = ambient x the material's diffuse + the material's own ambient (GLI/Object.c), the hardware branch's per-draw `v_ColorsAdd`. The light dump of the VKL3 survey (static lights per sector, type 4): 64 of 70 levels have ambient lights (Boat01, Earth_30, Morb_00, Water_20, Whale_00, Whale_05 none), most of strength 0.1-0.4 (luminance; Batam, Nave_10, Plum_00 0.4-0.55, GLob_20 up to 8, the poloc and end levels negative), for the scenery (map) and the characters both. So AO has a term of its own to scale, and the direct terms (lights, shadows) stay as they are. Split: VKL4a the ambient part sent apart (`GLI_tdstHwDraw`, interface version 6) and scaled per pixel by the share of short rays (cosine-weighted about the normal, a fixed per-pixel pattern, no accumulation) that leave the scene, ubi.ini `AmbientOcclusion` (quality 7), with shots and GPU time; VKL4b its Lighting page row; VKL4c one-bounce GI (survey first).

**VKL2c decided (11.12.2026): no tile light lists.** GPU time of the frames' commands (driver timestamps, `R2_VK_GPUTIME=1`, averaged per 600 frames; the top-level structure build not included), Arch RX 9060 XT, 1920x1080, 1300 frames, two windows per run: everything off 0.15-0.21 ms; `SceneryLights` + `PixelLighting` 0.18-0.53 ms (Morb_00, Learn_10, Plum_10 the most); + `Shadows` 0.19-1.64 ms average, at most 2.9 ms (Morb_00). The lights per pixel cost a few tenths of a millisecond, far inside a 60 Hz (16.7 ms) or 240 Hz (4.2 ms) frame: VKL2c is not needed on this card; measured again on a weaker one if one shows up (V4h).

**VKL3c done (11.12.2026), the Shadows entry.** The Lighting page's third row, `Shadows` (ubi.ini `Shadows`), active while per-pixel lighting is on and the bound driver casts rays (its quality limit). Menu run on Arch (`R2_REGRESS_ADVSET=1`, `tools/local/advset_shadows_arch_input.txt`): inactive until Per-pixel lighting is on, then on, off, on, back to the main menu, ubi.ini written; on the Windows test machine (no ray queries) the row stays inactive.

**VKL3b1 done (11.12.2026), the class measured on the GPU.** A class per light (the shader counting each light's rays over the level) classed 3-4 lights fill in Plum_10 and Astro_10 and left the dark walls as they were: the parallel light over a closed room reaches most of the level and is stopped only in that room. So the class is per object and light: the engine numbers the lights per level (`SECT_fn_ulLightClassSlot`, replacing the collision test of VKL3a; `GLI_tdstHwObjectLight.ulClassSlot`, interface version 5), the driver keeps a pair table (object id, light slot; 65,536 pairs) whose index rides in the record (kind w), the shadow shader adds rays and rays stopped per pair at one pixel in 16 into the frame's check buffer, the driver adds them after the frame's fence: after 256 rays the pair is shadowed, or fill when over half are stopped; then measured on with halved counts and a margin (fill above 60 %, shadowed below 40 %), so a moving object under a roof follows. A pair not decided yet is unshadowed. Shots on Arch at 300/600 presents, `Shadows` 1 against 0 (`SceneryLights`, `PixelLighting` 1): Plum_10 33.8/10.0 % -> 0.05/2.4 % (Rayman's and a column's shadows on the floor), Astro_10 21.6/0 % -> 0/0 %, Morb_00 0.4/0.55 %, Learn_10 0/0 %; log at 620 frames: 60-326 pairs, about a third decided.

**Order (decided 07.12.2026, feasibility).** VK0 touches no engine file (a driver module beside
GL3): it may take a free session once the current consolidation order allows. VK1 changes the
engine's GLI and is ray tracing's base: after Phase 4 and the x64 builds (Windows x64, Linux x64).
Decided 10.12.2026 (user): VK1 starts now; the Phase 4 items still open (the `/W4` warnings
batch, the last named driver offsets) do not gate it.
VK2 after `RAYMAN2_HIGH_FRAMERATE` (it needs the step / draw split; unblocked 09.12.2026: the define is on by default, the step / draw split done). VK3-VK5 in order, measured on
the Arch box.
Decided 11.12.2026 (user): VK2 postponed after VK4, VKP with it (it needs VK2's frame packet);
the order is VK3, VK4, VK2, VKP, VK5. Measured first: the scene send
(`SCT_fn_vSendSectorWhereIAmToViewportWithMirror` in `GAM/GameEng.c`, the part a render thread
could hide), 70 levels x 120 frames, native load, Windows x86 Vulkan build: hardware branch
median 0.196 / p90 0.440 / p99 0.774 / mean 0.243 ms, PC branch 0.196 / 0.453 / 0.805 / 0.247 ms,
against a CPU frame of about 1.0-1.3 ms at 60 fps: a render thread would gain about 0.2 ms today.
Per-pixel lighting (VK3) and ray tracing (VK4) make recording heavier; VK2 is measured again
then.

**Open questions.**
- Physics: own compute solver or a library; which enemies and objects have parts to throw;
  whether settled debris needs a budget per sector (memory, GPU time).
- Denoiser: own (spatio-temporal variance-guided type) or third-party; decided at VK5.
- 32-bit Vulkan drivers and ray tracing; macOS (MoltenVK) ray tracing: unchecked, not needed by
  the decisions above.
- Whether the classic lighting in shaders matches the CPU's floats closely enough for a
  pixel-tolerance proof (VK1), or needs per-vertex results compared in a test tool.
  **Answered 10.12.2026 (V1e2, V1e3): compared per vertex in the shader itself** (the
  `GLI_HW_CHECK` build under `R2_VK_LIGHTCHECK`); start colour, pack, ambient, parallel and
  spherical lights within one level of the CPU's.
- Spot (type 3, with its light depth map) and box (type 5) lights: no level lists one (V1e4
  census, 10.12.2026: the light lists of the 5 suite scenarios and of 70 levels' first 120 frames
  hold parallel, spherical and ambient lights only). Their formulas stay on the CPU (the draw is
  marked lit on the CPU); a shader form waits for a scene that has one to check it against.
- Intel UHD 620 (Vulkan driver 1.3.215): two scenes differ from GL3 at alpha-tested holes
  (Morb_00 frame 300: 0.39 % of the pixels, light fringes in the fence's holes; the menu 0.006 %).
  **Answered 10.12.2026: driver behaviour, not ours.** Measured on frame 300 (a local hold of the
  run, Desktop Duplication; GL3 forced onto the same GPU): the fringe pixels are covered by no
  draw (every draw painted by state: they keep their colour; discard and the alpha test work) and
  show the frame's clear. A clear to exact black (0, 0, 0, 1) leaves whole tiles of them with old
  contents (one stale colour, in texel-like steps), whether as the attachment's load op, by
  `vkCmdClearAttachments` or by `vkCmdClearColorImage`, and with the swapchain image moved from
  its real layout instead of UNDEFINED; a clear to grey, magenta or (1/255, 0, 0) reaches every one
  of them. Mip level, colour key, write mask and fog play no part. GL3 on that GPU and Vulkan on
  the NVIDIA MX130 show black there. No change to the driver module: a workaround would draw or
  clear something other than the engine's black on one vendor's devices; to reconsider if a
  current Intel driver still shows it.

## Dreamcast render effects (decided 12.12.2026)

The Dreamcast version's rendering core is the PC's code; its additions sit in the driver back end (modifier-volume shadows, a bump second pass on marked materials, hardware table fog, a depth-equal overlay pass), in the engine's fog and sprites (sprite fog, fog as transparency, an infinite fog band, an underwater ramp) and in script-driven particle types the PC lacks (halo sprites, character overlays, vertex-colour light bands with underwater caustics, new particle motions and shapes).

**Decided (user, 12.12.2026).**
- Built on the original pipeline (the PC branch, the plain OpenGL driver), not on the extras of the Vulkan and Lights sections; those are folded in later.
- The Dreamcast's script calls that start effects are carried over into the PC levels' matching behaviours, as the rumble's were; the Dreamcast levels are not loaded for this.
- Reference pictures from the Flycast emulator with the user's disc copy.
- OpenGL only; the Direct3D 6 driver is legacy and keeps the original picture.
- Engine form: one fork macro for the series, the original as the `#else` branch; engine-side parts in the module the Dreamcast has them in, driver-side parts as new optional `GLI_DRV` entry points; each effect an ubi.ini key, default off.

**Steps.** D0 inventory of the Dreamcast-only particle types and their script calls, the bump materials, and the Flycast reference setup; D1 the macro and the trigger form; D2 fog and sprites; D3 shadow volumes; D4 particle motions, halo sprites and overlays; D5 light bands; D6 bump pass; D7 table fog; D8 the fold-in to the hardware branch and Vulkan.

## Sound

**Today.** The `SND` module (in the exe) manages events, banks, 3D positioning (`sndspace`,
`sndvect`), themes and sequences. It loads driver DLLs from the game's `DLL` folder at run time,
chosen by `DLL/Snd_Cpa.ini`, and they call back into the ~110 functions the exe exports. The data
is `.bnm` banks and `.apm` streams (ADPCM, used for music and voices). Drivers named by the
install's `Snd_Cpa.ini`:

| Section | Driver (MMX test passes) | Fallback | Source |
|---|---|---|---|
| `DLL_Sxd` (samples, 3D, mixer, output) | `WAVMWBVR.dll` | `WAVPWBVR.dll` | decompiled: `WAVMWBVR.dll/` (upstream, 758 of 767 functions byte-exact, `tools/build_wavmw.py`) |
| `DLL_Adpcm` (`.apm` streams) | `APMMXBVR.dll` | `APMPWBVR.dll` | none yet |

The `DLL` folder also holds MPEG drivers (`MPGMXBVR.dll`, `MPGP5BVR.dll`) and `MPEG_ON_OFF=ON`,
but `Snd_Cpa.ini` has no section for them; whether the game loads them is unchecked.

**Plan** (rewritten 24.11.2026 now that the sample driver is decompiled; the earlier plan wrote a
mixer and decoders from the file formats):
1. **Keep the `SND` module as it is.** It is decompiled, almost all of it byte-exact, and it already
   does the game-side logic, including 3D attenuation and panning.
2. **Link `WAVMWBVR` into the exe**, as the Direct3D 6 driver was (DEVIATIONS 13): its entry
   points through a table instead of `LoadLibraryA`/`GetProcAddress`, selected as before by
   `Snd_Cpa.ini`, the DLL path unchanged for any other driver. First an inventory of the
   boundary (exports both ways, call order, threads), in `docs/SOUND.md`; name clashes between the
   exe's `SND` and the driver's sources are to be measured, not assumed.
3. **Platform branches inside the driver, in the original engine's style:** the MMX mixer (`src/mixer/*.asm`) stays as
   written under its condition, with a C branch beside it for targets without it; the waveOut
   output, its thread and locks get an SDL audio branch under `USE_SDL`. Mixer and streaming code
   stay shared.
4. **ADPCM streams:** `APMMXBVR.dll` is not decompiled. Either it arrives through upstream like
   `WAVMWBVR`, or an `.apm` decoder is written from the file format behind the same interface.
   Decide when step 3 is done; until then the SDL build keeps loading it on Windows.
5. **Check:** the linked-in driver against the retail DLL with the same data (mixed output of a
   scripted scene captured from both), then the SDL output branch against the waveOut branch.
6. **Order:** unchanged, after Phase 4 and before the renderer.
7. **Inventory done (26.11.2026, `docs/SOUND.md`).** Step 4 is decided by the facts: `APMmxBVR` is
   decompiled too (upstream, 156 of 161 EXACT), so it is linked in like `WAVMWBVR`, no decoder of
   our own. Measured: only `WAVMWBVR` and `APMmxBVR` load (the MPEG drivers never: no `[DLL_MPEG]`
   section); the exe calls the WAV driver (69 names) and the ADPCM driver once; the drivers bind the
   exe and each other through one shared source, `snddll.c` (295 same-named stubs), which clashes
   with the exe in one image (132 and 128 names) and with each other (384). Linking in therefore
   replaces that binding layer; the WAV driver owns the output thread, waveOut and two mutexes, the
   ADPCM driver no thread; all driver file access goes through the exe's `sndfile`.
8. **How to link them in: decided a) (user, 26.11.2026).** The original engine has both forms in
   its headers (`snddef.h`, `sndxd.h`, `sndmem.h`, ...): with `_DLL_COMPILATION_MODE` (its PC build)
   the exe sees the driver functions as pointers and the drivers bind the exe by name (`snddll.c`);
   without it (its console targets) driver and engine are one library and call each other
   directly, with the platform output in `SND/Specif/` (`sndwave.c`, `audioU64.c`, ...). Options:
   a) **the original's non-DLL form** (structure as the original's consoles): a build option compiles
      the exe's `SND` and both drivers without `_DLL_COMPILATION_MODE`, drops `snddll.c` and the
      exe's pointer layer (its `SND_pc_fn_vLoad*Procs` wrappers), and calls directly. `Snd_Cpa.ini`
      then selects nothing (one driver set per build); the DLL path stays the default build. Needs
      the exe's pointer layer fenced by `_DLL_COMPILATION_MODE` first (a decomp change, in the original engine's form;
      today the exe build does not define it).
   b) **the DX6 form** (DEVIATIONS 13: a table answers the exe's by-name lookups, `Snd_Cpa.ini` still
      selects, other drivers still load from `DLL`): requires renaming the drivers' 295 binding stubs
      or the exe's same-named wrappers (they clash, `docs/SOUND.md` section 5) and a second, private
      binding for the drivers' calls into the exe: a structure the original never had.
   Recommendation: a), the original's own form, consoles need it anyway; the DLL default build keeps
   the ini selection on Windows.
9. **Form a), measured first (26.11.2026).** The VC5 exe objects and both drivers' objects without
   `snddll.c`, as one image (`llvm-nm`): 31 names left in common, all the exe's driver wrappers in
   `SND/SND.c` (29 Sxd functions, `SND_fn_bCanFreeDataSample`, `SND_fn_bCanFreeDataADPCM`); WAV and
   APM none. Unresolved in the drivers: the binding calls already under `_DLL_COMPILATION_MODE`, the
   MPEG calls of the WAV driver (the original fences them with `DISABLE_MPEG`), its debug-module
   calls, the asm mixer objects and C runtime names. Next: the decomp fences the exe's binding
   layer and those calls in the original's form (byte-neutral); then the fork's build option.
10. **Form a), tried (26.11.2026, scratch build, not committed).** The SDL build without the exe's 31
   driver wrappers, with both drivers' sources compiled in without `_DLL_COMPILATION_MODE` (modern
   MSVC and ML; no-op stand-ins for the MPEG and debug-module calls and the ADPCM driver's binding
   calls) links, runs the regression set identical to its baseline and plays sound: captured at
   `waveOutWrite` (22,050 Hz, stereo, 16 bit) over 30 s of Morb_00, the output level per second
   follows the retail DLLs' within a few percent. Not sample-equal: when a sound starts relative
   to the output buffers depends on wall-clock timing, so the step 5 comparison needs a fixed
   timing (to be found). Needed besides the fences: the ini reading other than driver loading
   stays (switches, distances and roll-off, supervisor), and modern ML wants `dword ptr` on 13
   MMX operands.
11. **Form a), done (27.11.2026): CMake `R2_SND_LINKED`, off by default.** Upstream now has the
   original's non-DLL form in place (exe and drivers byte-identical): binding layer and ini driver
   loading under `_DLL_COMPILATION_MODE`, the Midi/CD/record/MPEG call sites under the original's
   `DISABLE_*` with the no-module values, the Release/Restore trampolines in `SND_CALL`, the ADPCM
   and exe-service declarations for the non-DLL branch (`sndxdadpcm.h`, `sndthrd.h`), and the 13 MMX
   operands untyped (both ML versions accept that). With the option on, CMake builds both drivers
   from their tu.json (without `snddll.c` and the `.rc`) as static libraries and links them in; no
   stand-ins of our own. Measured on the SDL build (`build-sndlink`): regression 5/5 identical to
   `base_modern`; sound captured at `waveOutWrite` over 30 s of Morb_00 against `build-sdl` with the
   retail DLLs: same format (22,050 Hz, stereo, 16 bit), 2,966 vs 2,967 buffers, RMS per second
   within a few percent (at most about 12 %, the start-time jitter of item 10). With the option
   off (the default), the six gates stay identical. Next: step 3 (C mixer beside the MMX asm, SDL
   audio output).
12. **Step 3, plan (27.11.2026).** Win32 in the linked drivers, measured per object in
   `build-sndlink`: `sndwave.c` (output thread with a message loop, `waveOut*`, events, the sample
   mutex, `QueryPerformance*` for mix-time statistics, `_beginthread` for voice-end callbacks,
   `MessageBoxA`), `Win95/pc_sndtrans.c` (one mutex), `pc_mixervol.c` (the game's sound volume
   option sets the system mixer's wave line, `mixer*`), APM `SndAdpcm.c` (one critical section).
   Same route as the platform glue: the decomp puts `<MOD>_pc_M_*` names at the call sites, Win32
   branch only (byte-neutral), and names the functions involved; the fork adds the `USE_SDL`
   branch, which calls a backend in an `sdl_*.c` file.
   - **Output:** the SDL backend opens an audio stream (22,050 Hz, stereo, 16 bit, as the PC
     driver opens waveOut) whose callback runs the driver's own buffer fill (mix, buffer clients)
     and queues the buffer where the PC driver calls `waveOutWrite`; no message thread. Release
     and restore of the driver (focus) pause and resume the stream; the volume option sets the
     stream's gain.
   - **Mixer:** the 21 asm entry points (`src/mixer/*.asm`) get names and prototypes from the decomp,
     then the fork writes a C branch beside the asm under the original's condition style, checked
     against the asm buffer for buffer on the same input (the mixer is deterministic, so equal
     bytes, not an envelope).
   - **Check:** regression gates; sound capture of the SDL output (capture point in the backend)
     against the waveOut one.
13. **SDL output, done (27.11.2026)** (`R2_SND_LINKED` with `R2_USE_SDL`; upstream seam from the
   decomp: `SND_pc_M_*` names, `SND_pc_tdh*` handle types, `sndmixvol_pc.h`,
   `SND_pc_fn_vSelectAudibleVoices`). `WAVMWBVR.dll/src/sdl_sndwave.c` answers the waveOut macro
   group of `SND/snddef.h` (`USE_SDL` branch, Win32 the `#else`) with an SDL audio stream in the
   format the driver opens, and replaces `pc_mixervol.c` (volume = stream gain, 0..100, kept across
   reopening). In `sndwave.c` three `USE_SDL` branches: the message thread's place holds the feed
   step, `SND_fn_iInitSample` / `SND_fn_vDesInitSample` start and stop the backend's output thread
   and run the thread-side init on the calling thread. Open, close, mix and write stay shared.
   - **Why a thread, not an SDL stream callback:** the driver holds its sample lock while it opens,
     primes and closes the device; a callback would hold SDL's stream lock while waiting for that
     lock (deadlock). The output thread polls every 5 ms and keeps `SND_pc_l21E04` buffers (25 x 10
     ms) queued, as the waveOut thread keeps them in waveOut's queue; lock order sample lock, then
     device lock, everywhere. The 100 silent buffers primed at open stay, so sound starts after
     about 1 s, as with waveOut.
   - **Measured:** regression 5/5 identical to `base_modern`; capture at `SND_fn_ulWriteDevice`
     (`wave_capture.py --sdl`), 30 s of Morb_00: 22,050 Hz stereo 16 bit, 2,927 buffers, RMS per
     second follows the waveOut captures of item 11 (same few-percent spread). The other gates do
     not compile the drivers (unchanged). Focus loss (27.11.2026): window minimized for 6.7 s during a capture
     of Morb_00 (no keystrokes; `SND_fn_vReleaseDriverSound` / restore): the output stops for 6.8 s,
     then 898 buffers in the remaining 8.7 s (real time again); the game closes cleanly.
   - **System macros through SDL (27.11.2026).** The driver's `SND_pc_M_*` system group in
     `SND/snddef.h` has a `USE_SDL` branch (Win32 the `#else`): locks (recursive SDL mutexes; a timed
     wait polls), auto-reset events (mutex + condition), the voice-end callback thread (detached SDL
     thread), the mix-time counter, the error box and the break, in `sdl_sndwave.c`. The SDL output
     has no message thread, so the driver's thread id is one constant: taking and releasing the device
     always goes the direct way under the sample lock, nothing is posted (in the Win32 branch a call
     from another thread posts to the init thread, which in the SDL build has no receiver for it).
     Measured with `tools/local/snd_win32.py` (Win32 imports per object): `sndwave.obj` and
     `pc_sndtrans.obj` call no Win32 function any more (52 -> 34 in the sound code); regression 5/5
     identical to `base_modern`; capture and the focus test (release and restore) as before.
   - **The rest of the sound code (27.11.2026; seams from the decomp, order M32).** The sound code
     of the SDL build calls no Win32 function (`snd_win32.py`: 34 -> 0).
     - Exe, `SND/snddef.h` `USE_SDL` branch -> `SND/sdl_snd.c`: the sound mutex, the error-display
       lock and event and SndThrd.c's wait for either (one guard mutex and one condition over lock
       and event records; a lock keeps owner and depth, so it stays recursive and leaving the
       error-display section unheld, as `SND_pc_fn_vDesInitErrorDisplayCs` does, does nothing),
       sleep, the thread id (`SDL_GetCurrentThreadID`, the id MMG's channels and ERM's slots
       get), sndseq.c's callback threads (detached SDL threads; the handle is only tested against
       NULL), the assert box, the break, and the driver tests (every PCM format bit: SDL converts;
       platform answered as Windows NT, so the sound initialisation goes as on the PC). The
       exe needs its own backend: in the DLL build it does not contain `sdl_sndwave.c`.
     - Exe, `SND/sndfile.h` without `FILE_MODE_C_WIN95` -> `SND/SND_file.c` (C runtime streams,
       as `MMG/SNA_file.c`): handle `void *`, the Win32 numbers kept (the drivers test the open
       against `INVALID_HANDLE_VALUE` and seek with 0 and 1), 32-bit signed seeks (APM seeks by
       -8 as `unsigned long`), working directory through `_chdir`/`_getcwd` (WIN32) or
       `chdir`/`getcwd`. The error text is `errno`'s; the last error passed in gives no more.
       Also the `ansi` gate (`RAYMAN2_C_RUNTIME`).
     - Driver: APM's critical section is a recursive SDL mutex (`sdl_sndwave.c`).
     - Measured: regression 5/5 identical to `base_modern` for `build-sndlink`, `build-sdl` and
       `build-ansi`. Capture (`build-sndlink`, Morb_00, 30 s): 2,955 buffers, 29.5 s, RMS per
       second within a few percent of the capture before (the first, partial second follows the
       level load). Focus test (minimized 12.9 -> 19.5 s): 23.1 s of output, so the output stops
       while minimized and resumes; the game closes cleanly.
     - **Types of the SDL branches (27.11.2026).** Both `SND/snddef.h` `USE_SDL` branches name no
       Win32 type but `HWND` (kept on every target): the instance and the driver's message
       parameters are `void *` (only passed on; nothing is posted), the PCM format is the backend's
       struct with `WAVEFORMATEX`'s fields in its order (`SND_tdstWaveFormat` in `sdl_sndwave.h`,
       `SND_tdstWaveFormatSnd` in the exe's `SND/sdl_snd.h`: the exe's `SND_fn_bTestSnd_WinMM` reads
       what a driver hands it, a retail DLL included), the buffer header the `WAVEHDR` fields
       `sndwave.c` fills. Measured: regression 5/5 = `base_modern` for `build-sndlink` and
       `build-sdl` (`build/regress/sndtypes_*`; `drv.2d` only reported: `base_modern` predates it).
     - **Constants and the device result (27.11.2026; seams from the decomp, order M34).** Shared
       code names `SND_pc_tduiDeviceResult`, `SND_pc_C_uwFormatPcm`, `SND_pc_C_ulBufferDone`
       (driver `SND/snddef.h`) and `SND_pc_C_ulFormat1M08` .. `4S16` (exe `SND/snddef.h`,
       `SND_fn_bTestSnd_WinMM`); the `USE_SDL` branches give them Win32's numbers, the result is
       `unsigned int`. Only `SND_pc_fn_ulWaveOutThread` (the waveOut backend, Win32 branch) keeps
       `WHDR_*`. Measured: regression 5/5 = `base_modern` for `build-sndlink` and `build-sdl`
       (`build/regress/m34_*`, `drv.2d` only reported).
     - **`BOOL` / `DWORD` / `LPCSTR` / `WINAPI` in sound prototypes (answered 27.11.2026 from the
       original engine structure).** The original's console targets keep these names: a target types
       header of the loader module declares `BOOL`, `DWORD`, `LPCSTR`, `WPARAM`, `HINSTANCE`, `MMRESULT`
       and others per target (U64; NITRO a subset). So: `sndload.h`'s `BOOL SND_fn_b*LogEventNames`
       (declared only, as in the original) and `SND_fn_bGetOptions`' `LPCSTR` / `DWORD` (a retail
       function the original structure does not show) stay; the non-Windows target gets these names
       from its own types header, as the consoles do (decide with that step). Two seams follow the
       original instead (order M35): `SND_fn_b{Release,Restore}DriverSound` return `SndBool` there, and
       `SND_CALL` is `WINAPI` only off the consoles or on `WIN32`, empty otherwise, with the sound
       prototypes written through `SND_CALL` (the exe's decomp wrote `__stdcall`). Done upstream
       (private d839b80, merged a9232c2): 368 sites are `SND_CALL`; `SND.h` repeats the fence
       (`#ifndef SND_CALL`) because including `snddef.h` there changed codegen. 317 `__stdcall`
       stay: 11 the original declares without `SND_CALL`, 306 on functions the original structure
       does not show (CD, record, threads, the driver-table stubs and typedefs); `__cdecl` (313)
       stays. Both decide with the non-Windows step. Measured: regression 5/5 = `base_modern` for
       `build-cmake`, `build-sndlink`, `build-sdl`, `build-ansi` (`build/regress/m35_*`, `drv.2d`
       only reported). A non-Windows desktop target is neither console nor `WIN32` in that fence:
       its branch needs an empty `SND_CALL` too (non-Windows step). (`sndldbin.c` tested the bank open against
       `(HANDLE)0xffffffff`, not `INVALID_HANDLE_VALUE` on x64; upstream now tests `OPENFILESND_FAILED`,
       regression 5/5 unchanged for build-cmake, build-sndlink, build-ansi.)
14. **C mixer, done (27.11.2026)** (`R2_SND_LINKED`; `WAVMWBVR.dll/src/mixer/sndmix_pc.c`, the 21
   entry points of `sndmix_pc.h`). Selected by `OPTIMIZED_FOR_MMX_WITH_ASM` (Platform macros): the
   C branch by default on every target (decided 27.11.2026: x64 is a goal, and the asm needs the retail
   DLL's .bss layout, see below); the asm only with `R2_SND_MMX_ASM` on 32-bit x86, for comparison. It computes
   what the asm computes, its quirks included (extra and skipped blocks at a voice's end, the wrap
   position of each mixer, the swept comb's tap past its ring, Comb and EchoSide fetching from
   `lSlot * 4`); where the asm reads memory outside its delay lines the C branch gives fixed values
   (DEVIATIONS 17). The delay lines are the C file's own arrays with their full extent; counters and
   indices stay `sndwave.c`'s longs. The voice struct comes from `sndwave.h` (upstream since
   private 5a48f87).
   - **Measured:** a harness (local tooling) runs the same scripted calls into both builds of the
     mixer, the asm with its data in the retail layout and zeroed MMX registers: 6 seeds x 20,000
     calls over all 21 entry points (the four without caller too), random voices (ends, loops,
     starts at or past the end, saturating samples, odd positions), lengths, `bAdd` / `bSide`,
     offsets as the driver passes them (multiples of 8, up to the 100th buffer); every reachable
     end and wrap path runs (counted). After every call outputs, side buffer, voices, every delay
     line and the counters are identical. With the C branch forced on x86 (`build-sndmixc`,
     then `R2_SND_MIXER_C`) and with the asm (`build-sndlink` before the default changed): regression 5/5 identical to
     `base_modern`. Capture at `SND_fn_ulWriteDevice`, 30 s of Morb_00: C 2,972 buffers, asm 2,970
     and 2,977; the C branch's RMS per second lies within the spread of the two asm runs (start
     jitter, as in item 11). The other gates do not build the drivers (unchanged).
   - **Found on the way, linked asm build:** the asm relies on the retail DLL's .bss layout (rings read
     across the arrays, the send ring running 0x20 bytes on at the 100th buffer); the modern linker
     orders those communals differently, so in `build-sndlink` the effects' taps and the Dolby send
     read and write other arrays (the send's run-on past `SND_pc_a2B160_2222`'s 0x6C40 bytes lands
     in unrelated .bss). Resolved by the default: linked builds take the C branch; the asm option keeps this limitation (comparison only).

15. **ADPCM C branch, done (27.11.2026)** (`APMmxBVR.dll/src/mmx/sndadpcm_mmx_pc.c`, the four entry
   points of `sndadpcm_pc.h`: mono and stereo IMA ADPCM decoders, the voice mixer, the 16-bit output;
   names and semantics from the decomp, private e8cc3a2). Same switch as the mixer
   (`OPTIMIZED_FOR_MMX_WITH_ASM`, CMake `R2_SND_MMX_ASM`, C by default). The asm's six internal mixer
   parts, which share the voice mixer's stack frame, are blocks of `SND_pc_fn_vMixVoiceADPCM`; the
   decoders keep the asm's 64-bit source register as two dwords (it is shifted as a qword and per
   dword), so the nibble lanes and the state's source dwords come out as the asm's. No deviation:
   everything the asm reads is the call's own data.
   - **Measured:** a harness (local tooling) runs the same calls against both: 6 seeds x 20,000 calls
     (decoders with any phase, alignment, length and carried state; the mixer mono and stereo, native
     and resampled, faded, gains past 16 bits, lengths below one MMX block; the output with odd and
     empty lengths); after every call buffers, states and pointers are identical. `build-sndlink`
     (both drivers in C, no asm left in the linked sound drivers): regression 5/5 identical to
     `base_modern`; capture of Morb_00, 2,967 buffers, RMS per second within the spread of the asm
     captures of item 14.

## Advanced settings and Dreamcast levels (inventory 29.11.2026)

User goal (29.11.2026): the main menu's website entry becomes "Advanced Settings" (every shipped
language); its first entry "Use Dreamcast Levels" on/off, selectable only when `DCDATA/` (the
Dreamcast disc's data folder, copied by the player into the game folder) is present; the language
screen only at the first start. Steps: inventory (this section), language once, the settings page,
Dreamcast level loading (several sessions), docs.

**Switches (chosen 29.11.2026, one per feature; each leaves the regression scenarios unchanged:
off, or inactive with the sandbox's ubi.ini):**

| Define | CMake | What |
|---|---|---|
| `RAYMAN2_LANGUAGE_ONCE` | `R2_LANGUAGE_ONCE` | language screen only until a language was chosen |
| `RAYMAN2_ADVANCED_SETTINGS` | `R2_ADVANCED_SETTINGS` | "Port Options" page (first "Advanced Settings") in place of the website entry |
| `RAYMAN2_DREAMCAST_LEVELS` | `R2_DREAMCAST_LEVELS` | reading the Dreamcast data (`DCDATA/`) |

ubi.ini keys, in the original's `[Rayman2]` section beside `Language` (written with the original's
`fn_vWriteProfileString` path, so the user folder applies): `LanguageChosen=1` (written when the
language screen sets the language), `DreamcastLevels=0|1`.

### Menu (measured: AI trees of the Menu level dumped at run time, local tool)
- **Owner.** The front end is the actor `YAM_GenMenu` (family `Gen_YAM`) of the `Menu` level; its
  27 intelligence and 7 reflex behaviours draw every page. Nothing of the menu is in the exe.
- **Page model.** A page fills four parallel arrays of the actor's design variables, one slot per
  entry: dsgvar 11 (text array: the entry's text handle), 12/13 and 15/16 (integer arrays: x and y
  positions), 14 (integer array: entry state), and dsgvar 21 = number of entries, 17 = selected
  entry. A loop draws each entry with `fn_p_stJFFTXTProcedure` (text slot, position, text, alpha).
  On confirm (button), the page's behaviour branches on dsgvar 17.
- **Main menu** (intelligence behaviour 0, rule 3; again in behaviours 1 and 3 for the return paths):
  entries 0-5 = text handles 0x166 NEW GAME, 0x167 LOAD, 0x16D DELETE, 0x168 OPTIONS,
  **0x16A website**, 0x16B EXIT. Entry 4 selected and confirmed (behaviour 2, rule 2):
  procedure 0x171 (`fn_p_stShellExecuteProcedure`) with the string node "http://www.rayman2.com/".
  The in-game pause menu has the same list with 0x16C SAVE and 0x170 (abandon) and the same entry 4.
- **Inactive entries exist:** entry state 1 is drawn with alpha dsgvar 1 (= 90) instead of 255,
  and the cursor selects only entries with state > 1 and != 4. The main menu uses it for LOAD
  (state 1 when no save slot exists, `OPTION_GetNbSlotsAvailable`) and DELETE (at most one slot).
  "Use Dreamcast Levels" without `DCDATA/` takes state 1 the same way.
- **Options page** (behaviour 3 and 4): VIDEO 0x173, SOUND 0x174, CONTROL 0x175, LANGUAGE 0x172;
  sub-pages: video (resolution low/medium/high 0x17D-0x17F, save resolution 0x17C, brightness
  0x181), sound (music 0x179, effects 0x17A), control (pad calibration 0x176). No page has an
  on/off entry; the video page's choice entries (low/medium/high) are the nearest model.
- **Engine-side change, no data change:** the Menu level's trees are in the level's memory after
  load. Under `RAYMAN2_ADVANCED_SETTINGS` the engine changes them after the Menu level's load:
  the website entry's text handle becomes the new "Advanced Settings" text, and the confirm branch
  of entry 4 opens the new page instead of procedure 0x171. The page itself (title, one entry with
  its value, inactive state, back) is built the same way the existing pages are: a behaviour of
  `YAM_GenMenu` copied from the control page (title + one entry) with its texts and the confirm
  action replaced. How the copy is made and found (by the text handles and the string node
  measured above, not by addresses) is step 3's design; the value is applied by a fork procedure.
- **Done 29.11.2026 (step 3, `GAM/GAM_advset.c`, DEVIATIONS 24).** Script nodes delimit their
  arguments by depth only (`fn_p_stSkipThisArgument`; `uwNodeToSkip` is never read), so trees are
  copied with a depth shift. After the Menu level loads: text 0x16A becomes the fork's handle
  19000; each call of 0x171 with a web address (main menu behaviours 2 and 11) becomes a copy of
  the control page's setup block (the Then block with texts 0x175/0x176) with handles 19000/19001,
  entry 1's state 1 when `DCDATA/FIX.DAT` is missing, and its comport change pointed at the fork's
  page behaviour. That behaviour has the options page's two back rules (copied; where one puts the
  cursor back on entry 3, the copy puts it on entry 4) and a confirm rule `If <confirm button> Then { 0x171 "<action>"; <setup
  block> }` (redraws the page with the new value). Procedure 0x171 is the fork's on every target
  (`AI/ConvProc.c`): the action string switches `DreamcastLevels`; other strings as before. Texts
  (drafts): EN/FR/ES/IT/DE title and "Dreamcast levels - on/off"; accented letters in lower case,
  as the game's own texts (only lower-case accents occur in the five tables).
  Measured (menu input, 950 frames, `R2_REGRESS_ADVSET=1`, German): main menu 60 glyphs (the
  website's 53 + 7), entry 4 opens the page (43 glyphs: title 23 + "DREAMCAST-LEVELS - AUS" 20);
  without `DCDATA` confirm changes nothing; with it 43 -> 42 ("AN") -> 43, ubi.ini written; ESC back
  to the main menu (60). English: main menu 44 (39 + 5), page 35 -> 34 ("ON") -> 35; Spanish page
  38. Inactive under the harness otherwise: suite 5/5 = `base_modern`; Linux builds.
  Seen on screen (GL3 driver, frames read back with a local `glReadPixels` dump; the desktop was
  locked): the page in all five languages, off and on, the accented letters drawn; without
  `DCDATA` the entry drawn dimmed (alpha 90) with the cursor on it (it is the page's only entry).
  ESC from the page returns to the main menu with the cursor on NEW GAME, as ESC from the options
  page does in the original (its other back rule, the one copied with the cursor set to 4 instead
  of 3, is the second back button's).

### Port Options entries (user, 09.12.2026)
Every addition over the regular PC version is a runtime entry on the page, saved in ubi.ini; the
define only decides whether the feature and its entry exist; with the entry off the game behaves
as the regular PC version. An entry that only has meaning under another is inactive (state 1,
dimmed, not selectable, its effect off) while its parent is off.

| Feature (define) | Entry | Notes |
|---|---|---|
| Dreamcast levels (`DREAMCAST_LEVELS`) | yes (exists) | inactive without `DCDATA/` |
| High FPS (`HIGH_FRAMERATE`) | yes | off = retail timing and presentation |
| VSync, FPS limit (`HIGH_FRAMERATE`) | yes (exist) | children of High FPS |
| Frame interpolation (`HIE/HieBlend.c`) | yes | child of High FPS; later animation-frame interpolation under the same entry |
| Rumble (`RUMBLE`) | yes | off = no request reaches the device |
| Widescreen (`WIDESCREEN`) | yes | Hor+ view and 4:3 UI; when it takes effect (mode change, level) to measure |
| Crash and UB fixes (`FIX_BUGS`) | no | |
| Performance (`PERFORMANCE`) | no | same picture and game |
| File locations (`USER_FOLDER`, `LOCAL_UBIINI`) | no | |
| Language once (`LANGUAGE_ONCE`) | no | |
| High resolution modes (`HIGH_RESOLUTION`) | no | only adds display modes |
| Fast loading (`FAST_LOADING`) | no | loading-bar refresh rate |

**Page layout (T2, 09.12.2026, measured in the Menu level's trees).** The original's pages draw
their lines from 150 (titles) to 850 (the video page's brightness): spacing 150 or 200 on short
pages (sound 400/600), 100 on long ones (video 350-650 and 850; save page entries from 250 under
its title on 150). The page keeps 350 every 150 up to three entries; more go every 100, ending at
most on 850 and starting at most on 350 (four: 350-650, six: 350-850, seven: 250-850); seven is
the most. Entries come from a table (`gs_a_stEntries`: text, action, parent test); the copied
setups' entry state constants are kept and written again after every action, so a child entry
goes inactive (state 1, dimmed, skipped by the cursor) the moment its parent goes off. The
Dreamcast levels entry is now last (inactive without `DCDATA/`; the cursor starts on entry 1).
Measured (`R2_REGRESS_ADVSET=1`, menu input): three entries with `DCDATA`: entries 1, 2, 3
confirmed write `VSync=0`, `FrameLimit=30`, `DreamcastLevels=1`; without `DCDATA` two downs
leave the cursor on entry 2 (`FrameLimit=30`, Dreamcast unchanged); one entry (define off, GL3):
`DreamcastLevels=1`. Suites: the harness keeps the original menu, and the page's ubi.ini reads
are unchanged.

**Page camera (C1, 10.12.2026, measured in the Menu level's trees).** The Menu level's camera
target actor goes to one of eight waypoints by rules "If IsInComport(<menu actor>, <page
behaviour>) Then <waypoint>" of its behaviour; a camera actor whose zone the target enters takes
the camera to its own position, aimed at the target. Main menu: waypoint 0; options page:
waypoint 1; video, sound and the save pages have their own; the control page has no rule and
keeps the options page's view. The page's behaviour is the fork's, so no rule matched and the
camera stayed on the main menu. Decided (user): the page takes the options page's view, as the
control page: at load a copy of the options rule for the page's behaviour goes right after it.
Measured (`R2_REGRESS_ADVSET=1`, page input): on the page, target on waypoint 1 and camera on the
options camera's position; after Esc, both back on the main menu's. Suite `--gl3` 5/5 identical
to `base_modern` (the harness keeps the original menu).

**High FPS switch (T3a, 09.12.2026).** `RAYMAN2_HIGH_FRAMERATE` changes, per site: the rate the
game is timed by (forced 60 Hz: tick budget, frame length, flip pacing, cycling textures;
`GLI/Init_Gli.c`), the frame loop (steps per display frame, hidden draws; `GAM/Engine.c`), the
step's fixed DT (`GAM/Basic.c`), the snapshot and blend (`GAM/GameEng.c`, `HIE/HieBlend.c`), the
vertical sync setting and the frame limiter (`GLI/DevVpt.c`, `GLI/DevLimit.c`); AGO, lens flare,
shadows and culling follow the engine pass and the blend state. The run-time switch
(`GLI_PC_fn_vSetHighFrameRate`, ubi.ini `HighFrameRate`, default 1, read at each level load) gates
exactly these: off = the display's rate (kept at init), one step per display frame, measured DT,
no snapshot or blend, vsync in effect always, no frame limit. Switched on again, the steps count
from that moment (`GAM_fn_vRestartSteps`). Proof (GL3 builds differing only in the define, both
with Port Options): key absent = before the change, 75/75; `HighFrameRate=0` = the define-off
build, 75/75. The harness's virtual clock gives one 60 Hz step per frame in both modes, so it
cannot tell them apart (define on vs off itself 75/75, also with `R2_REGRESS_DRAWS=2` or
`R2_REGRESS_STEPS=2`); the switch was measured live (pace probe, hidden desktop): `FrameLimit=30`
with High FPS on 30.0 fps, 2 steps per frame; off 60.2 fps, 1 step per frame (limit ignored,
vsync forced).
**High FPS entry (T3b, 09.12.2026).** First entry "HIGH FPS - ON/OFF" (text 19004, five languages,
drafts), action `R2:AdvancedSettings:HighFps` switches `GLI_PC_fn_vSetHighFrameRate` and writes
`HighFrameRate`; VSync and FPS limit have it as parent (inactive while off). Page runs
(`R2_REGRESS_ADVSET=1`, DX6, `DCDATA`): High FPS off, one down, confirm -> `HighFrameRate=0`,
`DreamcastLevels=1`, VSync and limit unchanged (the cursor skipped both); off, on, down, confirm
-> `HighFrameRate=1`, `VSync=0`.
**Interpolation entry (T4, 09.12.2026).** "INTERPOLATION - ON/OFF" (text 19005, five languages,
drafts), fourth entry, child of High FPS; ubi.ini `Interpolation` (default 1). The switch is HIE's
(`HIE_fn_vSetBlendOn`, `HIE/HieBlend.c`); off, `fn_vEngine` skips the step's snapshot and the
blend, so every draw shows the step (animation-frame interpolation, PLAN "Interpolate animation
frames", goes under the same switch). Proof (GL3 suite, `R2_REGRESS_DRAWS=2`, drv fields
reported): `R2_REGRESS_BLEND=0.5` differs from 1 in `drv.3d`/`drv.2d` in all 5 scenarios;
0.5 with `Interpolation=0` = 1 in every field. Page run: entry 4 confirmed writes
`Interpolation=0`.
**Widescreen entry (W1, 09.12.2026).** Every widescreen effect derives from
`GLI_fn_xComputeSafeAreaRatio` (Hor+ in `GLI/AdjustCamera.c`, the 4:3 band of the 2D in
`GLI/Proj.c`, `Object.c`, `u_Draw.c`, `misc_trivial.c`, `AI_TA_dwScreenWidth`, HUD anchors in
`AGO/AGO.c`); every reader is the original's path at ratio 1 (guarded by `< 1`, or a product by
exactly 1). Switch `GLI_fn_vSetWidescreen` (off: ratio 1), ubi.ini `Widescreen` (default 1), page
entry 5 (text 19006, five languages, drafts). The ratio is taken at each camera adjust: every
frame for the cameras the camera management drives, only at creation for the main and fix
viewports of the Menu, so a change adjusts both again (`GAM_fn_vActualizeAllGameViewportSize`, as
a viewport size change does). Proof (GL3, builds differing only in the define): key absent =
before, 75/75; `Widescreen=0` = the define-off build, 75/75 (the two builds differ in 74 of 75,
so the runs see it). **Measured limit:** switched on the page in the Menu, the actors match a
Menu started with the key off, but `world.matrix` still differs until the Menu is left (1000 of
1000 frames of a page run); probably superimposed objects the Menu's scripts place once (their
screen position projected through the camera), not verified. Decided (user, 09.12.2026): keep the
hot switch as it is; those objects are right again from the next level load.

### Texts (measured)
- Text handles below 20000 index the current language's table
  (`FON_g_stGeneral->d_sLanguageArray[GAM_g_ucCurrentLanguage]`), from 20000 the common table
  (`FON_fn_szGetTextPointerForHandle`). Languages: 0 English, 1 French, 2 Spanish, 3 Italian,
  4 German. Each language table holds 666 texts of 1090 reserved, the common table 859 of 1366
  (`uwNumberOfTexts` / `uwMaxNumberOfTexts`).
- **No on/off text exists** in any language (searched all five tables). The fork's new strings
  ("Advanced Settings", "Use Dreamcast Levels", "On", "Off") are the fork's own text, in the five
  languages, kept in the exe and appended to each language table after the fix loads (handles
  666 and up; reserve checked at run time, else the feature stays off). Translations are drafts to
  be checked by a speaker of each language.
- **Renamed 09.12.2026 (user): "Port Options"** (German "Port-Optionen"; French, Spanish,
  Italian drafts "Options du portage", "Opciones del port", "Opzioni del port"). The page is the
  place for the fork's settings: next the frame-rate presentation (frame-rate section, row 6:
  vsync at the display's rate by default, an ini key and an entry here for vsync off, uncapped).
  The page is a copy of the control page's setup, which has one entry; a second entry needs a
  page model with more entries or the setup's entry statements repeated, and a confirm rule per
  selected entry (dsgvar 17).

### Language screen (measured)
- At the first arrival in the `Menu` level (`MAP_GetUsedExitIdentifier` = 0/0, dsgvar 24),
  behaviour 0 rule 3 tests **bit 1006 of the global actor's boolean array** (actor `global`, model
  `GlobalActorModel`, dsgvar 42, `ACT_GetBooleanInArray`): set = main menu, clear = language page.
  The language page (behaviour 6) sets the language with procedure 0xF2 (`fn_p_stStringProc`:
  `GAM_g_ucCurrentLanguage`, and `[Rayman2] Language` written to ubi.ini) and then sets bit 1006.
  The bit is not kept across starts, so the screen shows at every start; the language is kept.
- **Smallest engine-side way:** under `RAYMAN2_LANGUAGE_ONCE`, procedure 0xF2 also writes
  `LanguageChosen=1`; at the start, when the key is set, the engine sets bit 1006 in the global
  actor before the Menu level's first AI frame. The regression's `menu` scenario must still start
  with the language screen.
- **Done 29.11.2026** (`GAM/GAM_langonce.c`, DEVIATIONS 23): the key is written by procedure 0xF2,
  and at the end of every level load (`fn_vInitLevelLoop`, before the language is read) the bit is
  set when the key is there. On by default: the regression sandbox copies the install's ubi.ini
  before every run, and it has no such key, so the scenarios still start with the language screen.
  Measured (menu input, 400 frames): without the key, frames 0-127 draw the language list (37
  glyphs) and after the choice ubi.ini holds `LanguageChosen=1`; with the key, frame 0 already draws
  the main menu (53 glyphs, as the first run after its choice). Suite: see the commit.

### Dreamcast data (measured on the user's disc copy, 29.11.2026)
- **Container.** `FIX.DAT` and per level `NAME.DAT`: raw memory images of the console's RAM, loaded
  at a fixed address (fix: the dword at 0x10, 0x8CCE4B20; level: the dword at 0x94, e.g. Menu
  0x8CA542E0, Morb_00 0x8C8DCAE0), little-endian, 32-bit pointers as absolute console addresses.
  A level image points into the fix image (dwords whose value lies in the fix image's range:
  Menu 355, Morb_00 1464; the ranges do not overlap), so **a Dreamcast level loads only with the Dreamcast fix**: Dreamcast mode means the
  whole Dreamcast data set (fix, levels, texts), chosen before the fix loads, i.e. at start.
- **No pointer table measured.** `NAME.TMP` (header: 0x10, count n, offset of a second table,
  count m; then n addresses, then m address/value pairs) is not the level's relocation table:
  of 40620 Menu entries, 11955 lie in the level image and 625 of the values there are pointers.
  The entries are addresses in groups of three (mostly fix-fix-fix or level-level-level, stride 12
  within each column) of plain values (floats such as 5.0, small integers); the second table pairs
  a level address with two 16-bit numbers. So it lists values, probably to save or reinitialise,
  not pointer slots. The open-source OpenSpace viewer (Raymap; read as documentation only, its
  licence unchecked) treats every dword in an image's address range as a pointer. A loader in the
  engine needs exact pointer slots: from walking the structures (below), not from a range guess.
- **Structures.** Same engine generation as the PC data: the viewer reads Dreamcast Rayman 2 with
  the PC's AI tables (same ids for procedures, functions, conditions) and its PC structure readers,
  with Dreamcast branches in about 25 places: linked lists (single-linked, no tail/count), script
  nodes (12 bytes: an extra dword after the parameter), matrices, lights, texture info, visual
  materials, sprites, animation events, design variables, collision sets, object lists, waypoint
  graphs, standard game, physical objects, entry actions and keywords, behaviours. Every one of
  them needs a conversion into the PC engine's layout; everything else can be relocated as is.
- **Textures.** `NAME.TEX` / `FIX.TEX`: LZSS-compressed PowerVR textures (`GBIX`/`PVRT` headers,
  twiddled and VQ formats); `TEXTURE_NAME.LOG` lists their names. Decoded to the PC's texture
  formats at load time. **Measured over the whole disc (79 files, 9654 textures, local tool):**
  container = "LZSS", then per texture a dword (packed size + 4) and the packed bytes (the viewer's
  LZSS); every texture has `GBIX` + `PVRT`. Pixel formats 0, 1, 2 (ARGB1555, RGB565, ARGB4444 in
  the PowerVR numbering), data formats 1 (square twiddled, 399), 2 (square twiddled with mipmaps,
  6207), 4 (VQ with mipmaps, 529), 13 (rectangular twiddled, 2519); sizes 8x8 to 512x64, powers of
  two. Data lengths: formats 1 and 13 = 2Â·wÂ·h; format 2 = the mipmap chain (2Â·nÂ² for n = w..1)
  + 2; format 4 = 2048-byte codebook + the index chain ((n/2)Â² for n = w..2) + 11, constant over
  all 529. In each the full-size level is the last block. Twiddled = Morton order (y in the even
  bits, x in the odd); rectangles = square blocks of the short side in a row; VQ = 2x2 blocks,
  indices twiddled, entry texels twiddled. Decoded this way, the Menu's textures show the expected
  images (Murfy, flames, the VMU icons, the title logo); some come out mirrored or upside down, so
  the orientation is checked against the PC texture of the same name when the engine uses them.
  **Decoder done 29.11.2026 (step 4.1):** `GLI/GLI_pvr.c` (`RAYMAN2_DREAMCAST_LEVELS`, CMake
  `R2_DREAMCAST_LEVELS`, off until levels load): container unpacking, header check (only the
  measured formats, bounds checked), full-size level to 32-bit ARGB. `tools/dc_tex_check.py
  DCDATA` builds it with MSVC 5.0 (or `--gcc`) and compares every texture with an independent numpy
  decoder: 79 containers, 9654 textures, 0 differ; `--sheet` draws a level's textures (Menu and
  Morb_00 checked by eye). gcc -m32 `-std=c89 -Wall -Wextra -pedantic`: no warning. Not decided
  yet: the format handed to the renderer (the PC texture path is read when the loader is built).
- **Texts.** `TEXTS/<LANGUAGE>.LNG`: per language a table of console pointers + strings, based at
  an address given in `FIX.DAT`.
- **Sound: the Dreamcast scripts carry no sound events.** Every `SoundEventRef` node in the
  Dreamcast scripts has parameter 0 (Menu 50 of 50, Morb_00 152 of 152); text refs carry their
  handles. The banks differ too (PC: 405 `Bnk_N.bnm`; Dreamcast: 79 `BNK_N.DAT` + `.OSB`, music
  `.DCZ`, driver `MANATEE.DRV`). So with the PC sound system the Dreamcast levels load and play
  **without sound** from scripts (still to check: animation sound events, and that a null event is
  safe in every sound procedure). Sound for Dreamcast levels means reading the Dreamcast sound
  data: user decision (open questions).
- **Levels.** Dreamcast 78 levels, PC 70 (69 + `Mapmonde`). Only on the Dreamcast: `B_DISC`,
  `B_INVADE`, `B_LIFT`, `B_PYRAM`, `B_TOILE`, `GLOBVILL`, `GLODISC_CINE`, `LIBER_10`, `MAPMONDE2`
  (its hall of doors). Only on PC: `Mapmonde`. The Dreamcast level list is in `FIX.DAT`.
- **Saves.** The level set and the hall of doors differ, so a PC save and a Dreamcast-data save
  are not interchangeable (not measured further): Dreamcast mode needs its own save folder.
- **Placement:** read at load time by the engine (`RAYMAN2_DREAMCAST_LEVELS`), from `DCDATA/` in the
  game folder; nothing converted is written to disk.

### Dreamcast loading: differences and design (groundwork 29.11.2026)
- **Checked against the data:** the level header (11 animation pointers, a dword, a pointer, then
  actual world, dynamic world, inactive dynamic world, father sector); the super-object layout is
  the PC's (`HIE_tdstSuperObject`: walking the Menu image with it gives consistent fathers and child
  counts: 75 objects in the actual world, 39 actors in the dynamic world, 7 sectors; PC Menu: 38
  actors); script nodes are 12 bytes (parameter, an extra dword, then the PC's 4 bytes; the extra
  dword is 13 in every text, string and sound node found in Menu and Morb_00); scripts' sound refs are 0 (above).
- **Per the OpenSpace viewer's Dreamcast branches (documentation, not yet checked one by one):**

  | Structure | Dreamcast vs PC | Conversion |
  |---|---|---|
  | linked lists | PC: double (header head, tail, count; elements next, prev, father). Dreamcast: single by default (header head + count; elements a next pointer only), and lists the data marks "minimised" are arrays (elements one after another, no link fields); the object-type name lists keep prev pointers, next and father are filled at load (the viewer's `FillLinkedListPointers`). **Checked for the family's static lists** (states, transitions, prohibited states, object tables): arrays on the Dreamcast (anchor first + count), single link lists on the PC's release build (anchor first, last, count; element starts with its next brother; original engine structure `LST2_StaticIsSingleLink`) | every list element structure is shorter: rewrite with the PC's link fields (**done for the family's lists, 4.3b**) |
  | script node | 12 bytes, extra dword after the parameter (the console's function field, filled at load from the node list in `LEVEL.TMP`) | new 8-byte arrays, tree pointers moved (**done, 4.3b**) |
  | behaviour (comport) | an extra dword after the two tree pointers: 16 bytes (**checked**: `INFO.LOG`'s comport addresses fall on this stride) | new array, refs moved (**done, 4.3b**); script AI and intelligence unchanged (their default and initial behaviour are pointers on the PC too) |
  | design variable memory | the current buffer holds only the fill byte 0xAB (**checked**, Morb_00: 78 buffers, 6272 bytes); values only in the initial buffer. **Checked (all levels):** every actor with such a buffer (5755) has `GAM_C_AllSecondPassDone` set, so the brain init at map load runs `fn_vReinitAI`, but `ReinitDesignerVariables` skips the variables initialised `OTI_WhenGameStart` (kept from the loaded data) | copy the initial buffer to the current one once after loading (a post-load step with the hooks, 4.3c; the model gives the size), not a layout conversion |
  | matrix | 0x68 bytes: type, rotation 3x3, the transform 3x3 as three rows of four floats (fourth 0), translation, a float 1.0 (**measured**, all 18541 free matrices: pads 0, last 1.0; type 3 transform = rotation, type 4 rotation x scale); PC `POS_tdstCompletePosition` 0x58: type, translation, rotation 3x3, transform 3x3. Inline in the 3D data at 0x18 (the super-object's global matrix points there: 8954 on the 78 levels), in the dynamics (two in the base block, two in the complex one) | rewrite (**done, 4.3b**: free ones and the 3D data's) |
  | standard game | 0x30 bytes instead of 0x34 (**checked**): the two init enums are bytes in one dword at 0x10, dead-or-taken first (**measured**, Menu and Morb_00: that byte 0 or 5 = `OI_NeverBackWhenTaken`, the other 0 to 3), the rest follows 4 bytes earlier | rewrite (**done, 4.3b**) |
  | object list entry | 4 bytes shorter: 16 bytes, the console form of the original structure (no phoneme, intensity, expression; only the lips synchro reads them) (**checked by the walk**); the table header 12 bytes (no list link), its initial table 0 (**measured**, all levels: `fn_v3dDataInit` then keeps the table at reinit) | new array, the three bytes 0 (**done, 4.3b**) |
  | physical object | no level-of-detail table: the visual set is 16 bytes (last distance 0, geometric object, RLI table, RLI count) (**measured**, all 41374); the physical object itself the PC's | rewrite (**done, 4.3b**: the PC's threshold and level-of-detail arrays, one element each, after the copy) |
  | waypoint graph | no name pointers (**checked by the walk**, `INFO.LOG` graphs all reached); the PC structures the engine uses have none either (graph = node anchor 12 bytes, node 0x1C, arc 0x20, waypoint 0x14; the names exist only in the original engine's script build) | none: same layout |
  | light | 0xF8 bytes (**measured**, Menu, Morb_00 and 6 more, all levels by the check): on, type (no ZBuffered flag), far, near, angles, tangents, a dword (0), the 0x68 matrix, no ZBuffer block, then the PC's color to the end; PC 0x100 (`GLI_xCreateLight` zeroes the fields the Dreamcast lacks). Named by the sectors' static light arrays and the actors' lights (+0x2C) only | rewrite (**done, 4.3b**) |
  | texture info, visual material | texture info 28 bytes without pointers (pixels from the `.TEX` file, in order); visual material 0x14C bytes: an extra dword at 4 (0), the PC's fields to the texture, 0xD0 bytes (0), the PC's rest; one byte after the lock (0x149) without a PC field, nonzero in 141 of 32148 (values 1 to 3, meaning open) (**measured**, all levels) | material rewritten (**done, 4.3b**; its texture still names the texture info); texture info: with the textures (4.3c) |
  | sprite element | one sprite inline instead of a pointer + count (**checked by the walk**): the original engine's simple form (`D_THROW_COMPLEX_SPRITE`: visual material, size, parallel box, center point, draw mode); the PC has the complex one (element, indexed sprites, `GEO_tdstSprite` with five arrays and game materials). The PC's own values for what the simple form lacks **measured** (in-engine dump, 334 sprite elements of 13 PC levels): one sprite each, indexed size 1, 1, axis and UV 0, fast draw 0, threshold 0, displacement 0 but for a few hundredths, game material: visual, no mechanics, sound and collide -1 | built (**done, 4.3b**): the complex form in one 0x7C-byte copy per element |
  | animation event | 6 bytes instead of 12: number in the table, frame, channel; no table pointer. **From the console executable:** an animation's events are its own array (`d_stAnimEvent`, no bank); the level's events (level header dwords 10, 11: array, count) are appended by the level loader after the fix's (fix header 35, 36), where the level's animations name them (that part of the fix image is the 0xCD fill); the table entry is resolved at each play: the actor's current object table's element of that number (non-0, in range), else the family's default table's | new arrays (**done, 4.3b**): the loader appends the level's events (`DCLoad.c`), the entry is resolved through the family (unique over its tables for 33647 of 33969 events, 74 levels). **Open (4.3c):** 322 events (9 levels) name different targets in different tables of the family; they stay 0, and need the console's play-time resolution in Dreamcast mode (the PC's `fn_p_GetEventsAddress` is folded onto a field read) |
  | input structure, entry actions, keywords | Dreamcast pad: other layout (0x278 bytes before the entry actions), a second name pointer per entry action, the Dreamcast key codes and keyword function table | **keep the PC's input**: map the scripts' button nodes from the Dreamcast entry actions to the PC's **by name** (measured: the Dreamcast fix has 156 entry actions of 0x1C bytes, each named, e.g. `Action_Pad_AxeX`, `CheatMurfy`, `SoftReset`; the counts differ). **Corrected (30.11.2026):** the PC's entry actions have no names at run time (`ipt_dump.py`, Morb_00: 138 entries, every `p_szEntryName` NULL), and their order does not follow the Dreamcast's (156 named; aligning by keyword count matches only the first few). The map has to come from the scripts: the same behaviours exist on both, so a Dreamcast button node and the PC's node at the same place in the same tree name corresponding entry actions (a PC script dump against the Dreamcast nodes, 4.3c) |
  | localisation | no `field4`; the texts in `TEXTS/<LANGUAGE>.LNG` | read the LNG files |
  | fix and level headers | other order than the PC's SNA/GPT streams; the level patches the fix characters it uses (perso, super-object, matrix 0x68, flags, brothers/father), as the PC's GPT does (`GAM_PC_g_a_ulFixObject`) | own header readers |

  Structures with the same layout (super-object, perso, brain/mind/model, families, states,
  animation channels and frames, geometry, sectors, collision sets per the viewer) are relocated
  as they are.
- **Pointers:** no pointer table was found, so the loader finds every pointer slot by walking the
  structures from the headers (as the viewer reads them), relocating them in the walk and
  converting the structures above. A slot not reached by the walk is not relocated. Treating every
  dword in the image's range as a pointer (the viewer's way) is not safe for the engine: packed
  colours (e.g. alpha 0x8C) fall in that range.
- **Walker started (29.11.2026, local tool):** level header, super-objects, actors, standard game,
  brain, mind, intelligences, AI model, behaviours (16 bytes), 12-byte script nodes (pointer
  parameters by node type), macros, design variables and their buffers (pointer types), 3D data,
  families, states (arrays of 0x20 bytes), transitions (12), prohibitions, object lists (12) and
  their entries (16; an entry's object only when its third dword is set, as the viewer),
  instantiated and physical objects (the visual set is the geometric object), geometric objects
  (R2 layout) and their triangle elements, sector list heads. A pointer field whose value lies
  outside both images is counted as an anomaly: none (two wrong layouts found and fixed this way).
  Then the level header's rest (always list and spawnable actors, the fix characters' patch table
  of 0x84-byte entries, families from the tail through the previous pointers, texture list), and
  (same day) the Dreamcast visual set (16 bytes: material?, geometric object, 2 zero dwords; the
  PC's LOD table is absent), game materials (visual, mechanics, -, collide), visual materials
  (texture at 0x4C, animated textures at 0x138/0x13C after the 0xD0-byte gap), sprite elements,
  the per-vertex game material arrays (third field, count at +0x2C), collide sets (zdr at +0xC)
  and collision geometry with triangle, sphere (12-byte) and box (8-byte) elements, sector lists
  (actors from the tail, static light pointers, neighbour arrays of 8/4/4 bytes; from 0x48 a
  bounding box, not the PC's fields) and animation references (events +4, morph data +0x14).
  **The geometric object (visual and collision) has the original engine's layout** (its
  geometric object header: points, normals, point materials, received light, element types,
  elements, octree, edges, edge materials, parallel boxes, type, then the four counts at
  0x2C-0x32): walking its octree (root, element table; nodes with a child-pointer array of 8 at
  0x18 and a face list at 0x1C, the original's octree structures) and edge materials, then the
  actors' collision sets (12 pointers; zone lists = arrays of collision objects), waypoints,
  lights (0x2C-0x34) and sector info.
  Then the fix from its own header (the viewer's order, matching the data: language base, text
  count 887, texts, input structure, 12 pointers, 10 zero dwords, level names x78, languages x5,
  fix animation events, 280 fix textures): text tables (into the `.LNG` image, which lies right
  after the level in the console's memory), entry actions (0x1C bytes: keyword count, keywords,
  name, second name, data), texture list.
  The Dreamcast triangle element has one more pointer at 0x18 after the PC's four arrays (0x20
  holds one only sometimes). Visual element types found: 1 (triangles) and 3 (sprites) only.
  Then radiosity (LOD count + array of colour count/pointer), the intelligences' script pointer
  and action table, each actor's preallocated sector node (super-object at +0; the sectors'
  actor lists themselves are empty in the image, filled at run time), and waypoint graphs (double
  lists with header pointers: nodes next/prev/header/graph/waypoint/2 dwords/arc list, arcs
  next/prev/header/node; `INFO.LOG` graphs 2/2 and 10/10 walked; each graph's first node has a
  non-pointer in its previous field).
  Reached as pointers, of the dwords in range: Menu level 11171 / 12207 (91.5 %), fix 15725 /
  19819 (79.3 %); Morb_00 level 35749 / 39063 (91.5 %), fix 16689 / 19819 (84.2 %). The rest is a
  long tail (`tools/local/dc_left.py` groups it by the walked field nearest below): collision
  activation lists and zones, sector placeholder lists, animated textures, the triangle element's
  0x20 field, dynamics, cinematic info, camera lists, object-type names, and structures no walked
  field reaches.
  **Checked against the console's own `INFO.LOG`** (addresses of states, behaviours, minds,
  sectors, animation references, graphs, super-objects): walked Menu states 426/426, animation
  references 324/324, sectors 7/7, behaviours 243/279, super-objects 75/90, minds 35/50; Morb_00
  616/616, 462/462, 38/38, 359/361, 311/351, 118/158 (the missing super-objects and minds: the
  always list's reusable slots); graphs 0 (not walked yet). So the layouts used are right. Left:
  dynamics, cinematic info, collision activation lists, graphs and waypoints, the instantiated
  objects' radiosity, the design variables' current buffers, object-type name lists, camera
  lists, the animation bank, and the fix from its own header. Where the viewer is silent, the
  original engine's structures fill in (as for the octree).
- **The console executable (`1ST_READ.BIN`, measured 29.11.2026):** it keeps its source file
  names in asserts, among them a Dreamcast loader module. It loads `FIX.DAT` and the level `.DAT`
  at the addresses they were written for: **the console relocates nothing** (so there is no
  pointer table to find). The `.tmp` files hold only run-time fixups: a list of script nodes whose
  function pointer (node +4) is set from a table indexed by the node type (node +0xB), and
  (slot, value) pairs whose value is resolved by a lookup function at load. A level header reader
  fills the double lists' previous and father fields at load. The executable is the reference
  where the viewer is silent.
- **Compared with the original engine's other targets (checked in its source, 29.11.2026):**
  the console targets (U64, NITRO) do not load memory images. Their data is binarized into
  compact structures of their own (`U64_tdst...` in the original's `Rom64.h`: 16-bit vectors and
  colours, a bin info header with a coordinate scale), whose references are 16-bit indices
  (`U64_tdxIndex`) into per-type tables (`tdstStructMainTable`: offset, length). The level
  loading (`GAM/Specif/LoadLvl.c`: `fn_vLoadLevelDsc`, `fn_p_stLoadCharacterAndCreateSuperObject`,
  all by index) builds the engine's run-time structures from them, on the console loader module
  (`LDR`). The PC reads its blocks and relocates pointers (`GAM/Initeng.c`'s stream readers).
  The Dreamcast data is a third case, closest to the PC's: a memory image with real pointers and
  the PC-family structures (deltas in the difference table above). **Consequence for the fork's
  style:** the Dreamcast loading is a platform branch beside these, as the original does it: its
  own module file (as `LoadLvl.c` / `LDR` for the consoles), reading the Dreamcast data and
  building the engine's run-time structures; the PC path stays as it is. Only the structure
  definitions are shared with the console branches (the Dreamcast data matches the original's
  structures), not their loading code.
- **Walk, second pass (29.11.2026):** Menu level 11962 / 12207 (98.0 %), fix 19449 / 19819
  (98.1 %); Morb_00 level 38335 / 39063 (98.1 %), fix 19483 / 19819 (98.3 %); no anomaly;
  `INFO.LOG` behaviours now 279/279 and 361/361 (states, animation references, sectors and graphs
  unchanged at 100 %). Layouts found, each the original engine's structure:
  - visual set = `GEO_tdstVisualSet` with one level of detail inline: last distance, geometric
    object, RLI table, number of RLI (the viewer's "material?" and "always 0" fields); each RLI
    is the radiosity structure (LOD count, LOD array of colour count and colours);
  - animated textures: visual material +0x138 first node, +0x13C current, +0x140 count; node
    texture, time, next;
  - script node parameters follow the node type in the original `DefType.h` order (family 22,
    perso 23, state 24, super-object 25, behaviour 28, object table 31, game material 32, model
    35, graph 38, macro 39); object tables reached only through scripts exist (as on the PC);
  - 3D data = `tdst3dData` with the 0x68-byte matrix inline at 0x18: absolute matrix 0x80, event
    activation 0x88, hierarchy couples 0x8C, state in last frame 0x94, wanted state 0x98,
    channels 0xA0, first active channel 0xA8;
  - dynamics = `tdstDynam` (dynamics, parsing data, mechanics id) with `DNM_tdstDynamics` after
    it; with 0x68-byte matrices the base block's collision report is at +0x170 (the "only
    pointer at +0x170" above); identity card +4;
  - graph node 0x1C bytes (next, prev, graph, waypoint, 2 dwords, arc list); arc list (head,
    tail, count); arc 0x20 bytes (next, prev, list, target node, capabilities x2, weights x2);
  - collide triangles have the extra array at 0x18 too; activation lists are arrays (entries,
    count) of {zone list, index}, a zone list an array (indices, count);
  - behaviour list header: entries, count, a third pointer;
  - level header 20: three object-type name lists (elements next, prev, father, name, index);
    header 29: a double list of super-objects (elements data, next, prev, father).
  Left (about 2 %): the level header's 11 animation pointers (the animation bank, not walked
  yet), a fix object table nothing in the images points to (to find in the executable's fix
  reader), the always list's 0x2C-byte entries, some super-object and design-variable memory
  fields, and the fix header's remaining pointers.
- **Walk, third pass (29.11.2026): Menu and Morb_00 fully explained.** Level and fix 100 % of
  the dwords in range reached as pointers (Menu 12207 / 12207 and 19819 / 19819, Morb_00
  39063 / 39063 and 19819 / 19819), no anomaly; `INFO.LOG`: super-objects now 90/90 and 351/351,
  states, behaviours, animation references, sectors, graphs 100 %; minds 36/50 and 118/158, the
  missing ones being exactly the always slots' placeholder minds (14 and 40: blocks filled with
  the slot number, set at spawn, no data). Taken from the console executable's level and fix
  header readers and the original engine's structures:
  - level header: dwords 0-9 the animation bank (its 10 arrays hold **no pointers**: index data,
    one starts on a 2-byte boundary), 10/11 the level's animation events (6 bytes each), appended
    after the fix's; 23 is the count of the fix-character table at 25 (24 is not), and an entry
    is only the perso (4 bytes) when the perso is an always model (personal type >= 0x10000 or
    one of the always model list's), else 0x84 bytes (perso, super-object, 0x68-byte matrix,
    then the super-object's flags and brothers / father); 26 a pointer kept by the reader (a
    super-object at +0); 27 a second double list of super-objects like 29; 37 the header
    itself; 39 and 40 the demo lists (array, count): game materials and super-objects
    (0x2C-byte entries, super-object at +0, read by the demo playback; the PC level has the
    demo super-object list too);
  - always structure = the original `tdstAlways`: max count, model list (elements next, prev,
    father, type, perso), super-object array (max count x 0x48), engine-object init array (max
    count x 0x2C, the "0x2C-byte entries"), generator array;
  - perso = the original `tdstEngineObject` with the console build's throw defines: 11 fields,
    cine info +0x10 (init, current, visibility, work: 0x7C bytes each, targeted super-objects at
    +0x68/+0x6C), micro +0x24 (matrix, active flag), sound +0x28 (two roll-off distances, no
    pointers; the "super-object +0x28" slots were these);
  - 3D data: `tdstFrame3d` at 0xAC (elements, speed matrix and vector, hierarchy couples, anim
    at 0xC0), morph channel list 0xC8, shadow game material 0xDC, shadow texture 0xE0;
  - object table element = the original `tdstObjectsTableElement`: the target's kind is the
    type word at +0xC (0 physical object, 5 event, 0xFFFF none), not the viewer's "third dword
    set" test;
  - design variables: the typed arrays (perso, waypoint, text) are the original `tdstArray`
    (element type, max size, 4-byte elements);
  - sector = the original `SECT_tdstSector`: after activity also sound interaction (+0x38;
    sector, volume) and sound events (+0x40; sector, event, the event 0xCDCDCDCD on the console),
    8-byte array elements; activation lists longer than 256 entries exist;
  - fix header (the executable's fix reader): dword 0 the text base (LNG image), 4 the header
    itself, 7 a table of 42 entry actions (0xA8 bytes copied by the reader), 43 a perso, 47 a
    geometric object, 49 a table of 16-bit pairs; **41 and 48 point below the fix image** (a
    run-time buffer of the console, not in the data: the loader must not relocate them).
  **All levels of the disc (same walk):** 58 of 78 at 100 % / 100 %; the fix is 100 % from every
  level. The other 20 (e.g. BAST_22, GLODISC_CINE 96.6 %, JAIL_20, MINE_10, RODEO_40) hold kinds
  Menu and Morb_00 do not: structures no walked field reaches (most of the ~2400 slots left), more
  waypoint and radiosity forms, collide set fields, and 3 levels with an `mslight` anomaly (a
  light layout to check). They belong to step 4 ("the other levels"), not to the Menu loader.
- **Engine side:** a Dreamcast branch of the fix and level loading (`GAM/Initeng.c`'s stream
  readers), behind `RAYMAN2_DREAMCAST_LEVELS`, taken at start when `DreamcastLevels=1` and
  `DCDATA/FIX.DAT` exists. New code in a new module file; the PC path unchanged.
- **Module split (user, 29.11.2026):** `GAM/Specif/`, as the original engine's console loaders
  (`GAM/Specif/LoadLvl.c`, `u_Ld*.c`) and the console executable's own loader module (`DCLoad.c`):
  `DCLoad.c` (the images, their slot bitmaps, the relocation), `DCWalk.c` (the walk), `DCConv.c`
  (the difference table's conversions; split per family later if it grows), `DCInput.c` (entry
  actions by name); `GAM/Initeng.c` gets only two fenced calls (fix and level), by order to the
  decomp. Sub-steps, one per session: 4.3a load + walk + relocate, checked offline; 4.3b the
  conversions; 4.3c hooks, input, texts and textures, measured by the menu.
- **4.3a done (29.11.2026):** `GAM/Specif/DCLoad.c` and `DCWalk.c` (the walk of the local tool, in
  C, same order of visits). `tools/dc_walk_check.py` (MSVC 5.0, or `--gcc`): Menu and Morb_00, the
  slots are exactly the fix's and level's dwords in range (Menu 19819 + 12207, Morb_00 19819 +
  39063), no anomaly, no unaligned field, and after relocation every slot points at its target's
  byte and every other dword is unchanged; also equal slot by slot to the local tool's set. Not
  called by the game yet; with the option off nothing is compiled (suite unchanged). Open for the
  next sub-steps: relocation in place needs 4-byte pointers (`fn_lDCRelocateSlots` refuses
  otherwise): the 64-bit targets need the structures rebuilt, decide with "64-bit data" (Phase 5);
  the images are read with the C runtime (`fopen`, `malloc`), to move onto the engine's file and
  memory modules when the hooks go in (4.3c; done, 4.3c2e).
- **4.3b, first part (29.11.2026): the conversion machinery and the AI/game kinds.** Design
  (user decision): convert from the walk's record, not from callbacks. `DCWalk.c` keeps its visit
  table after the walk, sorted by kind and address, with the element count of the arrays
  (`fn_ulDCWalkVisits`; script nodes, behaviour arrays). `GAM/Specif/DCConv.c`: per kind a table
  of moves (Dreamcast offset, PC offset, size; other bytes 0); every visited array of a converted
  kind is rebuilt in a fourth image (`GAM_C_lDCConv`, placed above the others), moved pointer
  fields stay slots, then every slot of every image whose value lies in a rebuilt array is pointed
  at the same field of its copy (so pointers into an array follow), and `fn_lDCRelocateSlots`
  relocates the four images. An element kind (a behaviour) is rebuilt alone where no array of
  its kind holds it. Kinds so far: script nodes (12 -> 8), behaviour arrays and lone behaviours
  (16 -> 12), standard game (0x30 -> 0x34).
  Measured (`tools/dc_walk_check.py`, its own field tables): the conversion image is exactly the
  moved fields, its slots exactly the moved slots, every slot's value its Dreamcast value
  redirected; no slot at a dropped field, no overlapping arrays; **the rebuilt nodes are exactly
  the console's node list in `LEVEL.TMP`** (Menu 40620, Morb_00 41939; all 78 levels equal); every
  behaviour the walk met is rebuilt (Morb_00: 8 lone ones named by script nodes, one rule each;
  Mine_10: a model's empty default behaviour). All 78 levels convert with these checks clean (37
  pass completely, the others only miss walk coverage). Menu and Morb_00 relocate with 0 wrong.
  Slots equal to an array's end (Menu 857) point at the structure allocated after it (a
  behaviour's rule scripts after a node array, a perso's brain after its standard game), not at
  an end: left as they are.
  Found on the way: the script AI's default behaviour and the intelligence's initial one are
  pointers on the Dreamcast; on the PC the fields are `unsigned long` (`ulNoComportInitDefault`,
  `ulNoComportInit`) but hold the pointer too (the engine casts them to `AI_tdstComport *`), so
  neither structure changes.
- **4.3b, second part (30.11.2026): the family and its static lists.** `DCConv.c` moves get a
  type: a copy, the next brother (the next element of the same array, 0 for the last), an
  anchor's last element (first + (count - 1) Dreamcast elements); both links are written as
  Dreamcast addresses and made slots, so the redirection points them at the copies. The walk
  records the family's arrays with their counts (states, transitions, prohibited states, object
  tables, object table elements). Kinds: family 0x30 -> 0x38 (two anchors), states 0x20 -> 0x2C,
  transitions 0xC -> 0x10, prohibited states 4 -> 8, object table headers 0xC -> 0x10 (in the
  family's array, or alone: Menu has 5 named only by script nodes), elements 0x10 -> 0x14.
  Measured (`dc_walk_check.py`, own tables with the two links): all 74 levels convert clean
  (37 pass completely, as before; the rest only walk coverage or a walk anomaly); every state
  and object table the walk met is rebuilt. The family list itself (a dynamic double list) has
  the PC's layout; whether the console fills its next pointers at load (the walk follows it
  from the tail) is for the level header reader (4.3c).
- **4.3b, third part (30.11.2026): matrices and the 3D data.** The walk records the matrices
  pointers name (super-object local and global, micro, the 3D data's absolute matrix). Kinds:
  matrix 0x68 -> 0x58 (rebuilt alone unless inline in a 3D data), 3D data 0x124 -> 0x118 (the
  matrix inline; from the absolute matrix to the transparency the PC's fields 0x10 earlier;
  the Dreamcast has no light computation frequency and counter, **measured**: its shadow
  deformation vector and height (0.2 in 9308 of 9698) follow the transparency's byte hole; the
  PC fields get the values of the engine's allocation, `fn_h_3dDataRealAlloc`: 1, -1; a new
  move type writes them). Measured: 74 levels convert clean, 37 pass completely (unchanged);
  every matrix met is rebuilt, the global matrices that point into a 3D data follow it.
  Dynamics (measured, for the next part): `ulEndFlags` 2 / 4 choose advanced / complex
  (0x174, 0x1FC, 0x380 bytes on the Dreamcast; PC 0x154, 0x1DC, 0x338); base block: the two
  matrices at 0x78 and 0xE0, the rest as the PC 0x20 later after them; advanced block the
  PC's; complex block 0 on all 318 except its two matrices' 1.0 (at 0x2B0 and 0x318: its
  prefix is 8 bytes longer than the PC's, all 0).
  **Dynamics done (30.11.2026):** the walk records each dynamics under its size's kind (end
  flags, as the engine allocates it); kinds 0x174 -> 0x154, 0x1FC -> 0x1DC, 0x380 -> 0x338, the
  complex block left 0; `dc_walk_check.py` also checks that the dropped bytes are empty (the
  complex block but for its matrices' 1.0). 74 levels clean, 37 pass completely (unchanged).
  **Visual set and visual material done (30.11.2026):** visual set 0x10 -> 0x20 (a new move
  type points the copy's fields at its own tail), material 0x14C -> 0x78; the check verifies
  the material's dropped bytes are 0 on all levels. 74 levels clean, 37 pass completely.
  **Fixed (30.11.2026):** a pointer at a structure's start now points at its copy's start; it
  had followed the copy move of the first field, which the PC moves for the list elements (a
  state's animation, at 4 behind the next brother): every pointer to a state, transition,
  prohibited state or object table and every list link was 4 bytes off. The check shared the
  rule; it now also tests the links on their own (next brother = next copy's start, last =
  a copy's start: the old code fails Menu with 2300).
  **Lights done (30.11.2026):** the walk records the lights (sectors, actors' lights); 11200 on
  the 74 levels, all clean, verdicts unchanged.
  **Sprites done (30.11.2026):** 5626 elements on the 74 levels, clean, verdicts unchanged (a
  32-bit constant move type for the 1.0 sizes).
  **Animation events done (30.11.2026):** see the table; 33969 events on the 74 levels.
  Second compiler (30.11.2026): the check program built with clang-cl (32-bit, `/W4`: no
  warning) gives output and conversion image identical to the MSVC 5.0 build (Menu, Morb_00,
  Plum_10, Batam_10). The gcc run on Linux is still to do (the test machine was off).
  **4.3b is complete** but for what belongs to 4.3c: the texture information (with the
  textures), the design variables' post-load copy, the 322 events needing the play-time
  table entry (all in the table).
- **4.3c groundwork (30.11.2026, from the console executable's loader):**
  - Fix loader (`FUN_8c03af20`, the console's own `DCLoad.c`): fix header dword 5 (the
    localisation) copied 0x10 bytes into its font structure (the PC's `FON_g_stGeneral` block is
    0x14); dword 6, the input structure, copied 0x288 bytes; dword 7 a 0xA8-byte block (the PC's
    fix GPT has an 0xAC-byte block, `IPT_g_hEngineMonitoredEntry` first); dwords 8, 29, 31, 42,
    43, 47 stored into globals; dword 9 used in place (its address kept); dword 30: 0x960 bytes
    into the engine structure at +0x2CE, with the bytes of dwords 32 and 33 beside; dword 35
    the fix's animation events (36 their count), 41 as found before (below the fix image).
    Which PC global each console global is: still to identify (the PC's fix GPT order is
    `fn_vLoadFix`: identity matrix, 50 matrix stack entries, matrix count, two
    collision objects, the 0xAC block, key and pad define, input structure, entry elements,
    font block, stacks, 13 animation bank pointers).
  - Level header reader (`FUN_8c03b6e0`): dwords 0-9 into ten consecutive globals, the one
    after them getting the fix's events (fix loader, dword 35): the original animation module's
    order (`a3x_mem.c`: `p_stA3dGENERAL`, vectors, quaternions, hierarchies, NTTO, only frames,
    channels, frames, frames KF, key frames, then events), the same order as the first ten
    animation pointers of the PC's fix GPT (`p_stA3dGeneral` .. `p_stKeyFrames`); then it copies
    the level's events (dword 10, count dword 11) after the fix's (as `DCLoad.c` now does);
    dwords 12-17 into globals (13-16 the worlds), dword 18: 0x1C bytes copied. The arrays'
    element sizes are the PC's (**measured**, Morb_00: each array's span divides by the PC's
    size: A3dGENERAL 0x38 (462 = the animations' distinct indices), vectors 12, quaternions 8,
    couples 4, NTTO 6, only frames 10 (+2 alignment bytes), channels 0x10, frames 2, frames KF
    4), and with the PC's field offsets every animation's channels and only frames (Menu,
    Morb_00, Plum_10, Ski_10) and every channel's key frames lie inside their arrays: the bank
    looks like the PC's layout (key frames, 0x24, not yet checked field by field).
  - `LEVEL.TMP`: header (0x10, node count, offset of the second table, its count); the node
    list (each node's function field from a table by the node type byte at +0xB); the second
    table, (address, value) pairs: at load `*address = element (value & 0xFFFF) of resource
    bank (value >> 16)` (0x20-byte elements, `FUN_8c061b70`), 0xFFFFFFFF none. **Measured, all
    levels:** 8255 are parameters of script nodes of type 30 (the scripts' sound references, 0
    in the image), 8140 the `p_xEvent` of animation event table entries (the events' sounds),
    197 others. With "Dreamcast levels without script sound first" they stay 0, which the PC
    engine takes: a sound request with a NULL event returns at once (`EVT_FANTOME_PTR` is NULL in
    `SND_fn_lSendRequestChannelSound`; animation events go through it from `fn_vPlayEvent`).
- **4.3c plan (user, 30.11.2026):** one sub-step per session: c1 the header map below (offline);
  c2 the hooks (the two fenced calls, file and memory modules, relocation and conversion at
  load, the PC globals filled from the map, the design-variable copy), measured by the Menu
  level loading and running its scripts, **textures blank** until c3; c3 textures (texture
  info + PVR); c4 the LNG texts; c5 input; c6 the play-time event resolver. **Input map
  computed at load** (user decision): in Dreamcast mode the PC level scripts are read too and
  the button nodes matched by tree position, so the PC data stays needed beside `DCDATA`.
  **Hooks (order M72 to the decomp, 30.11.2026):** `fn_vDCLoadFix` as the last statement of
  `fn_vLoadFix`, `fn_vDCLoadLevel` in `fn_vInitLevelLoop` after the level's
  `.snd` read (before the map-loaded inits). Both run after the PC's own reader, which keeps
  the PC's input (it lives in the PC fix) and the PC level's scripts for the input map; in
  Dreamcast mode they replace the globals the PC reader filled, else they return. Cost: the PC
  data loads too.
- **4.3c1, the header map (30.11.2026):** every dword the console's fix loader
  (`FUN_8c03af20`) and level loader (`FUN_8c03b6e0`) reads, with the PC global the PC's
  `fn_vLoadFix` / level GPT reader (`fn_vInitLevelLoop`) fills. How each row is
  known: **code** (the console's loader or the code using the global), **data** (values on
  Menu and Morb_00), **order** (only the PC's order; to confirm in c2). The console's loader
  copies blocks by pointer (`memcpy(global, header[n], size)`); the PC reads them inline.
  Fix header (`FIX.DAT` at its base):
  | dword | console | PC | known |
  |---|---|---|---|
  | 0, 2 | 8 bytes into the font structure +8: text buffer address (below the fix image), the text count (887) twice as 16-bit | the LNG texts (c4) | code |
  | 1, 3, 4 | text buffer size (0x19000, LNG loader), 0x200000, the image base | loader only | code, data |
  | 5 | 0x10 bytes: the localisation (language count at +4, languages, misc table) | `FON_g_stGeneral` (0x14) | code |
  | 6 | 0x288 bytes: the Dreamcast input structure | `IPT_g_hInputStructure` (kept, c5) | code |
  | 7 | 0xA8 bytes: 42 entry-action pointers | the 0xAC block (`IPT_g_hEngineMonitoredEntry` first; 43 on the PC, which one more open) | code, data |
  | 8 | the identity matrix (the console fills it, as the PC) | `POS_g_p_stIdentityMatrix` | code |
  | 9-28, 42 | the fix's objects, used in place (20 slots, count 10) | `GAM_PC_g_a_ulFixObject`, `GAM_PC_g_ulNbFixObject` (the PC reads them from the level GPT) | code, data |
  | 29 | a list head the level links into (level dword 19) | `GAM_PC_g_p_ulFixInfo` (fix GPT's last pointer) | code |
  | 30, 32 | 0x960 bytes, the level names; their count (78, byte) | `a_szLevelName`, `ucNumberOfLevels` | code, data |
  | 31 | the language table | `p_stLanguageTable` | code |
  | 33 | 5 (byte) | `ucNbLanguages` | code, data |
  | 34 | 78 again | unread | |
  | 35, 36 | the fix's animation events, count | `p_stEvents` (events) | code |
  | 37, 38 | the fix's texture list (count, array) | c3 | code |
  | 40, 41, 48 | `FIX.TMP` sound patches (count, pairs, buffer) | none (NULL sounds) | code |
  | 43 | a perso (one of the fix objects) | candidate `g_hCharacterLauchingSoundEvents` | open |
  | 47 | a geometric object | candidate one of the two collision objects | open |
  | 49 | a table of 16-bit pairs (a `%s.dat` list loader) | open | |
  | 39, 44-46 | 0; 322, 530, 160 | unread by the loaders | |
  Level header (`LEVEL.DAT` at its base):
  | dword | console | PC | known |
  |---|---|---|---|
  | 0-9 | the animation bank (10 arrays) | `p_stA3dGeneral` .. `p_stKeyFrames` (fix GPT) | code, data |
  | 10, 11 | the level's events, count (appended after the fix's) | `p_stEvents` | code |
  | 12 | 8-byte array indexed by `A3dGENERAL` +0x34 | `p_stMorphData` (morph data) | code |
  | 13-16 | actual, dynamic, inactive dynamic world, father sector | `gp_stActualWorld`, `gp_stDynamicWorld`, `gp_stInactiveDynamicWorld`, `SECT_hFatherSector` | order, walk |
  | 17 | a list keyed by two 16-bit values (0 on both) | `GAM_PC_g_p_stMapLinkPosList` | order |
  | 18 | 0x1C bytes (the model list anchor at +4, links filled at load) | `g_stAlways` (the PC reads the anchor separately) | code |
  | 19 | linked into fix dword 29 | the `GAM_PC_g_p_ulFixInfo` link | code |
  | 20 | 0x24 bytes, three lists filled at load | `g_stObjectTypes` | code |
  | 21 | a pointer to a global (no other user found) | candidate `gp_stLight` | open |
  | 22 | the main character's super-object (= dword 30) | `GAM_PC_g_hMainCharacterSO` | code, data |
  | 23, 25 | per fix object: super-object, 0x68 matrix, 5 dwords | the PC's fix-object records (0x58 matrix) | code |
  | 26 | engine +0x1C0 (the camera list after it zeroed) | `a_hViewportArray` | code |
  | 28, 29 | 0xC each into engine +0x1D0, +0x1DC | family list, always-active list | code, walk |
  | 30-33 | engine +0x1E8 .. +0x1F0, +0x2C8 | main actor, next main actor, standard camera, `lSubMapNumber` | code, data |
  | 34 | byte at engine +0xC2F (Morb_00 58) | `ucCurrentLevel` | code, data |
  | 35, 36 | the texture list (count, array) | c3 | code, walk |
  | 39, 40 | the demo lists | demo playback | walk |
  | 42 | a resource (bank 0x2E or 0x30, element 0) into a global and its flag | candidate the map music (sound later) | open |
  | 24, 27, 37, 38, 41, 43 | 5; a super-object list; the header; 2; the fix size; an allocation count | unread or loader only | |
  The Dreamcast engine structure is the PC's from `a_hViewportArray` on, **0x10 bytes
  earlier** to the language table, no `hLevelNameList`, 0x68-byte positions (so the level
  names 0xC later than the PC's): every loaded field's offset agrees with that (code, data).
  Not in either header: the PC's matrix stack (50) and its count, the key and pad define, the
  stacks (the console's arrays are complete per level), `GAM_PC_g_l4b72f4`..`fc`, the text
  materials, texture, geometric objects, tagged faces, alphabet and `GAM_ADDR_4a724c`: c2
  takes the PC's values where the engine needs them, or opens a question.
- **4.3c2, first part (30.11.2026): the hooks fill the engine; the Menu level loads and its
  scripts run.** New file `GAM/Specif/DCLevel.c` (the engine side; `DCLoad.c` stays the image
  machinery `tools/dc_walk_check.py` builds alone). `fn_vDCLoadFix` takes Dreamcast mode at
  start (`DreamcastLevels=1` and `DCDATA/FIX.DAT`); `fn_vDCLoadLevel` loads fix, level and the
  `Language` key's LNG (folder names upper case), walks, converts, relocates, then fills from
  the map: the animation bank (level 0-9, 12) into buffers of its own, as large as the
  Dreamcast array and the PC stack's maximum (the next level's PC reader writes its part
  through these pointers), the worlds (13-16), 17, `g_stAlways` (18), the fix 29 / level 19
  link, `g_stObjectTypes` (20), the engine fields 26 and 28-33, the lists' next and father
  links as the PC reader completes them, the fix characters (the walk now records each table
  entry with its size: fix object table, standard game super-object, the 3D data's matrix,
  transparency, flags, links; first load clears the misc flag, later ones init the dynamics,
  as the PC reader), the design variables' initial buffers copied into the current ones, and
  every visual material's texture 0 (c3). The PC values stay for 21, the fix 43 and 47
  candidates, `ucCurrentLevel` (the PC's index of the same name) and the level names.
  Found while running the Menu (each fixed, `dc_walk_check` field tables extended, Menu and
  Morb_00 pass, 74 levels below):
  - the collide set's ZDx lists (array, count, the count again as 16 bits: equal on all 1983),
    activation lists (array of {zone list, 16-bit index}) and zone lists (16-bit indices) are
    arrays, the PC's single link lists: six kinds (anchor 0xC / 0x8 -> 0x10 / 0xC, elements
    4 -> 8, 8 -> 0xC, 2 -> 8); the "current" pointers name zone lists (2033 of 9440);
  - the actor (`tdstEngineObject`) has 11 handles (0x2C), the PC's 14: the Dreamcast's last is
    the sound (8 bytes, two roll-off distances, the PC's `tdstMSSound`); particle source,
    animation effect and magnet 0;
  - the events whose entry differs between the family's object tables now take the default
    table's (the console's choice for an actor in its default table) until c6; Menu 29.
  Measured with `build-dc` (RelWithDebInfo under cdb, `tools/run.py` now links `DCDATA` into
  the sandbox and keeps the game's stderr): `DCLoad: MENU: 32026 slots, 0 anomalies, 0
  unaligned; 48563 rebuilt, 0 unmapped; relocation 0`; the map-loaded inits pass, frames run,
  the actors' scripts run.
  **Found: the script numbers differ.** The Dreamcast's condition, function and procedure
  numbers go past the PC's tables (Menu: procedures up to 529, PC 514 entries, 561 of 2878
  procedure nodes past the end; functions up to 321, PC 314; conditions up to 157, PC 149;
  keywords, fields, meta-actions within). The low numbers agree (Menu's most used: change
  behaviour 0x45-0x47, change action 0x48, sound request 0x73), so the console inserted
  entries. The OpenSpace viewer reads both with one table (so it names them wrongly past the
  insertions). First fault from it: procedure 0x1AD (change character) given another
  procedure as its actor, then a camera procedure on an actor without cine info. Next
  (**c2b**): a map per node type (condition, function, procedure; keywords and operators
  checked too), applied to the rebuilt nodes. Derive it from the console executable's own
  tables (handler pointer + ultra flag per number) aligned to the PC's tables
  (`a_stProcedureTable` ..., same handler runs), and check it against the scripts: a PC and a
  Dreamcast tree of the same behaviour, node by node (the PC's trees dumped at load). Never
  guess an entry; an unmatched number stays an open row.
- **4.3c2b (30.11.2026): the script number map.** The console executable's tables, found by
  their shape (8 bytes per row: handler, ultra flag; 1.0f-filled gaps between them): conditions
  160 rows, functions 322, procedures 530; keywords 20 and operators 28 as the PC's (same
  handler runs). Aligned to the PC's tables (`Intell.c`, `ConvFunc.c`, `ConvProc.c`) by handler
  identity (each PC handler one console handler) and ultra flag: every PC row has its console
  row, in order; the console inserts 11 conditions (125-133, 136, 138), 8 functions (19, 96-99,
  101, 290, 291) and 16 procedures (356, 357, 369, 372-379, 454, 455, 527-529). **Checked** by
  the console handlers' own number tests (a handler that serves several rows compares its
  node's number, the node before its parameters): the constants name rows of that same handler
  in the console's numbering for conditions 62 of 63, functions 120 of 129 (the other 9 test
  other values), procedures 183 of 183; read in the PC's numbering only 58, 34 and 121 fit.
  The node type byte (+0xB) and depth agree. Applied in `DCConv.c` (move `eMoveScriptId`, in
  the node kind; `dc_walk_check` keeps its own copy of the map: Menu, Morb_00 pass, and a
  changed row fails). An inserted row that repeats a PC handler which ignores its number takes
  that PC row (conditions 136 -> 126 IsMusicPlaying, 138 -> 127 IsSharpnessMax; function
  101 -> 95 IsAValidSlotName); the others take the row each PC table gets in Dreamcast mode
  (149, 314, 514: the original engine's dummies, `GAM/Specif/DCScript.c`, DEVIATIONS 26;
  fenced in the three tables).
  Used by the data (LEVEL.TMP node lists, fix and level): procedure 527 (1984 nodes, every
  level: two parameters clamped to 0x4F and 7, a controller call), 528 (323), 377-379 (79 each:
  a value stepped by 1 within -50..50 and -17..17, a change flag set: the screen position),
  356 (82: one parameter into a global); functions 97, 99, 291 and condition 138 in every
  level; the rest in Menu only (conditions 125-133: controller and memory-card state; functions
  96, 98; procedures 369, 373-376) or one level (function 19 GLOBVILL, 290 and procedure 455
  B_DISC, procedure 454 STAFF_10).
  Measured (`build-dc`): the Menu's scripts run past the first fault (procedure 0x1AD), frames
  run for about 5 s; then an animation event plays a Dreamcast sound event through the PC's
  sound module (`SND_fn_lSendRequestChannelSound`, `fn_vPlayEvent`): the sound step.
  **Open rows (c2b):** what each dummied row should do on the PC (for now: nothing, parameters
  skipped, functions 0, conditions true as the original's dummy; the Menu's controller and
  memory-card conditions 129-132 are then all true). Candidates to give a PC behaviour later:
  527/528 (controller), 377-379 (screen position), the Menu's memory-card rows.
- **4.3c2c (30.11.2026): sound references NULL.** The console resolves its sound references at
  load from the `.TMP` (slot, value) pairs (value: bank << 16 | element): `FIX.TMP` is only the
  pairs (count at fix header dword 40: 260), `LEVEL.TMP` has them after its node list.
  Measured, all 78 levels (16592 level pairs, 260 fix pairs): every slot lies in its own image
  on a dword; the images hold 0 there (8255 `SoundEventRef` parameters), 0x88888888 (8140
  event table entries' `p_xEvent`, 147 more in the fix; these are every 0x88888888 dword of the
  images) or 0xCDCDCDCD (197, owner not yet named). The event table entry
  (`tdstEventInTable`, 8 bytes) has the PC's layout. With "Dreamcast levels without script sound
  first" `fn_bDCLoadImages` sets every such slot to NULL (`DCLoad.c fn_bClearSoundSlots`), which
  the PC's sound module takes as no sound; the Dreamcast sound step will resolve them instead.
  Measured (`build-dc`): `dc_walk_check` Menu, Morb_00 pass; the Menu runs past the sound
  fault, then faults at about 5 s in `SECT_fn_vSendDynamicLightsFromWhereIAmToViewport`
  (`Sectdraw.c:58`): a sector's `stListOfSectorsInGraphicInteraction` yields element 6, so the
  sector's static lists are still in the console's form (the next step).
  The 197 0xCDCDCDCD slots are the sectors' sound events (sector, event).
- **4.3c2d (30.11.2026): sectors.** The Dreamcast sector is the original `SECT_tdstSector`
  with minimised static lists, 0x70 bytes; the PC's 0x88 (single link lists). Measured on the
  1427 sectors of all levels: the dynamic lists' anchors (characters, dynamic lights) are the
  PC's (first, last, count); characters always empty; dynamic lights empty but in 7 sectors
  (BATAM_10 3, BOAT02, CHASE_22, NAVE_10, NAVE_15: one element each, the PC's element layout
  {light, next, prev, father}, its father not the sector's anchor; elements and their light
  **not walked yet, open**); graphic interaction elements {level of detail 1 or 2, display mode
  0..2, sector}; the tail (bounding box, far plane, virtual, camera type, counter, priority,
  sky material, fog intensity) in the PC's order. Rebuilt in `DCConv.c` (`eVisitSector` and
  six element kinds: static lights, graphic, collision, activity and sound interaction, sound
  events; walk records in `fn_vSector`); `dc_walk_check` has its own tables and now also
  applies the `.TMP` sound clearing. Menu, Morb_00 pass.
  Measured (`build-dc`): **the Menu runs 30 s** and draws its world (textures blank, as planned
  until c3) and the save page (load, delete, cheat, back to game, used): likely the dummied
  memory-card conditions 129-132, all true (open rows, c2b). **Corrected in 4.3c4:** it was the
  main page with the PC's texts at the Dreamcast's text handles.
- **4.3c2e (30.11.2026): the images on the engine's file and memory modules.** The `.DAT`,
  `.LNG` and `.TMP` files are read with the level data files' calls (`SNA_PC_M_hOpenFile`,
  `_ulSeekFile`, `_bReadFile`, `_bCloseFile`: Win32, or `MMG/SNA_file.c` on the C runtime), as is
  the `DCDATA/FIX.DAT` test at start; the images, their slot bitmaps, the conversion image and the
  animation bank's buffers are the game module's dynamic memory (`fn_p_vDCAlloc`/`fn_vDCFree` in
  `DCLoad.c`: `Mmg_M_SetModeAlloc4Ch(Game, E_ucDynamic, ...)`, as GEO's dynamic channel; the
  original name `E_ucDynamic` added to `MMG/CpaMmg.h`), sized by the files and kept from one level
  load to the next, as before. Not the game's fix and level blocks: their sizes are the PC data's
  memory description, which the Dreamcast images would overflow (an own block per image: open,
  when the PC data no longer loads beside them). The walk's and the conversion's work tables
  (visit records, stacks, ranges) stay on the C runtime: the engine's dynamic realloc
  (`fn_p_vDynRealloc`) takes no NULL block (it reads the block's header), and the tables are loader
  bookkeeping, not engine data. `dc_walk_check` links C runtime stand-ins of the memory calls
  (`tools/dc_walk_check/engine.c`); its gcc build adds `MMG/SNA_file.c` (not run yet, the Linux
  machine). Measured: `dc_walk_check` Menu, Morb_00 pass (same counts); `build-dc` Menu runs
  30 s as in 4.3c2d (`DCLoad: MENU: 32026 slots, 0 anomalies, 0 unaligned; 48725 rebuilt, 0
  unmapped; relocation 0`). The default builds compile none of it (suite unchanged by
  construction: one unused macro in `CpaMmg.h`).
- **4.3c3 (30.11.2026): textures.** The texture information (28 bytes) is the PC's
  `GLI_tdstTexture` cut down: availability (0), the caps (dword 1, the PC's caps before
  loading: `0x80000000` and `0x02` colour key, `0x08` alpha, `0x10`, `0x20`, `0x40`, `0x200`,
  `0x800`), byte 24 the cycling mode, every other byte 0 (**measured**, all levels through
  `dc_walk_check`). Against the PC's records of the same name (Menu, 295 of 352 named alike):
  caps equal up to what loading changes, cycling mode equal on 293, colour key 0 and
  bilinear mode 0 on both; sizes the PVR's (often half the PC's); the PC's LOD count does not
  follow the PVR's mipmap format (129 PC textures without LODs have PVR mipmaps). The texture
  lists (fix 37/38, level 35/36) name them in the containers' order (**measured**, all 78
  levels: counts and order equal to `TEXTURE_*.LOG` and the `.TEX` containers; GBIX is 0
  everywhere, so the order is the only key; checked by eye: the Menu's logo words in log
  order). Built: a conversion kind (`eVisitTextureInfo`, 0x1C -> 0xC8: availability, caps at
  0x14, cycling mode at 0x45; the walk records the lists', materials' and animated textures'
  references), so every pointer at a texture follows. `DCLevel.c` unpacks `FIX.TEX` and
  `LEVEL/LEVEL.TEX` (`GLI_fn_lUnpackNextPvr`), gives each texture its PVR
  (`GLI/GLI_pvrtex.c`: sizes from the PVR, `lNumberOfLod` 1 for the mipmapped formats 2 and 4
  so the engine counts them, else 0: a choice, the console mipmaps exactly those), refills the
  table of textures (fix in channel 1, level in channel 2, the PC reader's channels, measured)
  and creates them again (`GLI_vComputeTextures`; the PC level's were created before the hook).
  `GLI_xLoadTextureInTexelField` gets one fenced branch: a texture with a PVR takes its texels
  from `GLI_fn_bLoadPvrTexture` (decoded `0xAARRGGBB`; the texel field's order is `0xAABBGGRR`,
  see the correction after 4.3c4); with the
  colour key a texel of alpha 0 becomes the key colour, so the PC's colour-key step makes the
  console's holes (Menu and fix: 13544 of 188354 alpha-0 texels have a colour). The rest of the
  PC path (cycling, mirror expansion, colour key, mipmaps) is unchanged. Measured (`build-dc`):
  Menu 352 textures, runs 30 s, textured (rocks, water, waterfalls, the cursor, the texts);
  Menu -> Morb_00 459 textures, runs, textured. **Open:** Morb_00 shows a blocky black patch
  at Rayman where the PC draws blue sparkles (the sparkle textures have caps 0x20 on both:
  their blending, not the texture; to compare); the PVR's rows are stored bottom-up (the logo
  words decode upside down) and go to the engine as stored: whether the engine then draws
  them upright is not checked yet (the title page with the logo words).
- **4.3c4 (30.11.2026): the texts.** The Dreamcast scripts' text handles number the console's
  tables, not the PC's (measured: Menu and Morb_00 use 163 handles, 0x129 to 0x5072; 0x167,
  0x16D, 0x16F, 0x171 are the Menu's "MAIN MENU", "NEW GAME", "OPTIONS", "Rayman II Web site"
  in the Dreamcast language table). The language table is the `.LNG`'s
  pointer array at its start (fix header dword 0; dword 2 the count, 887 in all five), the
  localisation's language array is 0 in the data (the console builds it); the common table is
  the localisation's +0xC, the original `FON_tdstLanguage` (915 texts in the fix). The walk
  now marks the 887 `.LNG` slots (`dc_walk_check` checks the texts image too: 887 / 887);
  `DCLevel.c fn_vDCTexts` points `FON_g_stGeneral`'s common language at the fix's table and
  gives each language entry its own `.LNG` (named by the engine's language table, the codes
  the ini and the language page use; the five files share the numbering), so the engine's
  current language picks the texts at any time, as on the PC; the console loads the current
  one only. The image's `.LNG` (the walk's) is the engine's current language, no longer an
  ini read of its own (that read could disagree with the engine's language). The advanced
  settings' handles (19000 on) do not meet the Dreamcast's. Measured: `build-dc` Menu shows
  the main page as the user's console shot (MAIN MENU, NEW GAME, LOAD, OPTIONS, RAYMAN II WEB
  SITE; German with the install's `Language=German`, 5 of 5 languages loaded); the earlier
  "save page" was this page with the PC's texts.
- **4.3c3 correction (30.11.2026): the texel order.** The engine's texel field is
  `0xAABBGGRR`: `GLI_fn_bLoadPvrTexture` swaps red and blue of the decoded `0xAARRGGBB`.
  Measured on `build-dc`: before, Rayman's hair cyan and scarf blue (Morb_00), the title's
  logo letters blue, the Menu cursor yellow; after, hair orange, scarf red, logo gold, cursor
  blue as on the user's console shot. The reference decoder's colours (Rayman's scarf decodes
  red) were right; c3's check by eye judged the cursor by the decoder's yellow.
- **4.3c5 (30.11.2026): the input map.** The PC's input stays; each rebuilt Dreamcast button
  node is pointed at a PC entry action (`GAM/Specif/DCInput.c`, hooks in `DCLevel.c`). The PC
  level's AI models are noted while the PC reader's globals stand, the Dreamcast's after the
  hooks; both from the dynamic worlds and the fix characters, keyed by the model's name (the
  always models are left out: at the hook the PC has not created their characters yet, and its
  always list's forward links are not filled; measured, a crash). Per paired model, each
  Dreamcast tree with a button takes the PC tree that aligns best (longest common subsequence
  of type, depth and the numbers of keywords .. meta-actions), at least 80 % of the longer tree
  and no tie; its aligned button pairs vote. **Measured:** the votes keep one order in both
  entry arrays (Menu 24 anchors, Morb_00 25; none breaks the order, no conflict): the PC's 138
  entry actions are the console's 156 in the same order with some left out (the `_Multi_n`
  copies, the cheats' Dreamcast forms, ...) and a few of the PC's own. So between two anchors
  spanning as many entries on both sides the entries pair one to one (**inferred**, logged
  apart: Menu 30, Morb_00 29; e.g. Button_1/Button_2 -> PC 63/64, the only two of that stretch
  with keywords on the PC). Uneven gaps stay unmapped; their buttons get an entry action that is
  never pressed. Result (stderr `DCInput:`): Menu 19 of 24 models paired, buttons 218 voted, 26
  inferred, 10 never pressed; Morb_00 33 of 35, 210 / 25 / 8. Live: in Morb_00 Rayman walks
  and turns with the arrow keys. The Menu's cursor starts on NEW GAME as on the console (it sat
  on the last entry before) but does not move: the main menu model (`YAM_GenMenuSimple`) runs
  dummied console rows in 30 of its trees (conditions 125-133, controller and memory card, all
  true as dummies; c2b open rows). **Next:** what the console handlers of those rows do, then a
  PC behaviour per row.
- **4.3c5b (30.11.2026): the Menu's cursor; the console rows read.** The console handlers of the
  Menu's dummied rows (c2b), read from the console executable: conditions 129/130 a memory card
  in slot 1/2 of the active pad, 131/132 the selected card is slot 1/2, 133 Start pressed on some
  pad (that pad becomes the active one), 128 a flag set once at start (a start-up block signed
  `SEGA`), 125/126 two system-library globals (meaning not found); functions 96 another save slot
  holds this 3-letter name (slot + 1, else 0), 97 the status of the card in port n (1 ready, -1
  none, -3/-4 full, 0 no port), 98 select card port n (n, -1 failure; 0 deselects), 99 the
  selected port + 1 (0 none); procedures 369 the next attract demo (`demos/*/demo000.sav`,
  shuffled), 373 quit the program (engine mode stopping program), 374/375 select card slot 1/2
  and read it, 376 deselect. **Measured** (a local trace of the dummies and the input queries):
  in the Menu only conditions 128, 129, 131, 133 run (once), functions 97 and 99 every frame,
  and setting 97 = 1, 99 = 1 changes nothing on the main page. The cursor reads up and down only
  as an analog value: `InputAnalogicValue` of `Action_Pad_AxeX` / `Action_Pad_AxeY` (PC entry
  actions 0 and 1), which on the PC only a joystick sets (the keyboard keywords set no analog
  value). Rayman walks in Morb_00 because his trees also read the arrow entry actions; the Menu
  does not. Fix (`GAM/Specif/DCInput.c` `fn_vDCInputKeysToAxes`, after `IPT_fn_vReadInput` in
  `GAM/Input.c`; DEVIATIONS 27): while the joystick is at rest, the arrows' entry actions
  (`Action_Clavier_Haut/Bas/Gauche/Droite`, found through the console's entry names and the
  input map) give the axes -100 / +100. **Measured:** the Menu cursor moves one row per press
  (NEW GAME -> LOAD -> OPTIONS); Morb_00: Rayman still walks with the arrows. The dummied rows
  stay as they are (open, c2b): none blocks the main page; the memory-card rows (97/99, 129-132)
  matter for the load and save pages, decided when those are reached.
- **Order of the work (one step each, measured):** 1. PowerVR textures: LZSS + PVR decoding, checked
  on every texture of the disc (done, see Textures); 2. the walker over fix + level as a local measurement tool (every
  structure reached, pointer slots counted, compared with the dwords in range); 3. the engine
  branch for the Menu level only (relocate, convert, input mapping, texts), measured by the menu
  showing and reacting; 4. the other levels, by family of structures; 5. sound (if decided).

### Decisions (user, 29.11.2026; were the open questions)
- Dreamcast mode switches the whole data set (fix + levels); the setting takes effect at the next
  start.
- Saves in Dreamcast mode go to their own folder (e.g. `SaveGame/Dreamcast`).
- Sound: Dreamcast levels without script sound first, Dreamcast sound later.
- Size: step 4 (~25 structure kinds, input mapping, PowerVR textures) goes on, over several
  sessions.

## Animation: smoother playback

**Status:** option 1 chosen (user, 09.12.2026: "the 30 frame animations up to par with the
frame rate of the game"); evaluation below (09.12.2026); built 09.12.2026 (result below). Option 2
not pursued.

**Options:**
1. **Interpolate animation frames to 60 fps.** Blend between two stored animation frames at
   display time, so motion is smooth when the display runs faster than the rate the animations
   were stored at.
2. **Use the Dreamcast version's animations.** Only if they are smoother and the engine can read
   them. The data comes from the player's own copy; nothing of it goes into this repo.

**Evaluate first (never guess):**
- **PC data:** the rate the animations are stored at, and how the engine picks a frame. Is the
  frame chosen by time or by engine tick? Does it already blend between frames anywhere? Where
  do display rate and logic rate meet: the fixed-frame-rate setting in the ini, and the timer
  code?
- **Coupling:** does game logic read the current animation frame? Events on animation frames,
  sound triggers, collision zones attached to channels. Interpolation has to stay display-only,
  so logic sees exactly the frames it sees today.
- **Dreamcast data:** is the animation format the same as the PC's or a different one? Is the
  stored rate higher, and the same for every family? Do the files map one to one onto the PC
  level files? A different format means a converter, and that is a separate tool, not engine
  code.
- **Cost:** for option 1, where it lives. The channel and matrix computation is in the engine;
  the drawing is in the driver. For option 2, the work of loading data from another platform.

**Rules when it is built:**
- Behind a define (like `RAYMAN2_WIDESCREEN`), off in the regression build, so the regression
  stays identical.
- Its own measurement, frame captures at a fixed time step, with the define on and off.

**Order:** after Phase 4, and not before the playtest and the wider regression. Placing it
relative to sound and the GL driver is the user's call.

**Evaluation (09.12.2026; option 1).**
- **How a frame is picked.** By time, not by tick (`g_bAnimConstantSpeed` is FALSE): each step,
  `PLA_fn_bSkipCurrentFrame` (`PlayAnim.c`) sets the current frame to
  `speed * (time - start) / 1000`, an integer; `speed` is the state's frames per second
  (`fn_scGetSpeedInState`, copied to the 3D data, changeable by the AI). When that integer did not
  change, `fn_vTreatCharactersInSector` (`GameEng.c`) skips the anim player: the channel matrices
  stay as they were. Otherwise `PLA_fn_vDoFrame` -> `fn_vUpdateFrameMatrix` (`a3x_intn.c`) builds
  each channel's local matrix from the two key frames around the frame
  (`fn_v_InterpolBetweenKeys`, linear or eased by `swInterpolationParameter`). So the engine
  already interpolates between keys, but only at integer frames; nothing evaluates a fraction.
- **Measured rates** (local probe in `fn_vTreatCharactersInSector`, all 75 parts of the full GL3
  run, 1/60 s steps; shares of character steps with an animation shown):

  | state speed (frames/s) | all characters | main actor | consecutive steps showing the same frame |
  |---|---|---|---|
  | below 25 | 1.2 % | 4.2 % | 65 % |
  | 25 | 31.7 % | 1.7 % | 97 % (all) / 57 % (main) |
  | 30 | 57.0 % | 63.0 % | 68 % / 65 % |
  | 31-49 | 1.3 % | 2.5 % | 77 % / 30 % |
  | 50-59 (the AI's speed-scaled run states) | 3.8 % | 20.4 % | 13 % / 9 % |
  | 60 | 4.7 % | 7.1 % | 38 % / 4 % |

  The same-frame share includes held last frames and one-frame states, so it is above the
  50 % / 58 % that 30 and 25 frames/s alone give. About 90 % of animated steps (two thirds of the
  main actor's) play at 25 or 30 frames/s: a new pose every second or third step, also at a 60 Hz
  display. The step blending (frame rate step 4a) cannot help: two steps with the same frame give
  the same matrices. Rayman 2's characters therefore animate at 25-30 frames/s on every display.
- **Coupling (logic must keep the integer frames).** Logic reads the frame and the channel
  matrices: animation events (`fn_vPlayEventsSinceLastOneNoLoop`: sounds, mechanic events, objects
  taken in a channel, `playevts.c`), the anim's speed vectors handed to the dynamics
  (`fn_vTransferSpeedInformationPLA_DNM`), AI functions and procedures that read a channel's
  superobject (`AI/Functio1.c`, `AI/Procedur.c`: `fn_hGetSuperObjectInChannel`), end-of-anim and
  end-of-state flags. So the fractional frame is display only, as the step blending: the step keeps
  writing the integer frame's matrices, the draw swaps in the fractional pose and restores them
  (the `HieBlend.c` pattern).
- **Where it lives (cost).** In the engine, beside the step blending (`HIE/HieBlend.c` keeps the
  channel matrices per step and swaps them for the draw). For each blended actor whose state did
  not change since the previous step: the display time (between the previous and the current
  step, as the blending's factor) gives a fractional frame `f`; each channel's matrix is evaluated
  at `f` with the same key lookup and `fn_v_InterpolBetweenKeys` (xDT from `f` instead of the
  integer), into the draw's matrix. Channels the AI controls (`bControlledChannel`), a state
  change, a wrap, a hierarchy or object change between the two frames (per-frame hierarchies and
  NTTO): fall back to the step blending. Cost: one key interpolation per channel per draw for the
  visible actors (the step does the same per new frame today). The driver is untouched.
- **Open (decide when built):** which fraction the display shows. The step shows `floor(f)`; the
  exact time gives `f`, up to one frame ahead of the pose the logic sees (33 ms at 30 frames/s);
  `f - 1` stays behind it and always lies between two frames the step has shown. Measure both
  against the logic's channel positions (a held object, a hand) before choosing. The define: the
  draw path is the frame rate's (`RAYMAN2_HIGH_FRAMERATE`, display only, no hashed value changes;
  the regression runs' pictures change); a define of its own only if the user wants it switchable.
- **Next step:** the fractional evaluation in `HieBlend.c`, proof: full GL3 run equal in every
  hashed line, frame captures of Rayman's idle and run at a fixed blend factor, define on and off.

**Result (09.12.2026, built).** New `GAM/PlayAnim/PlaBlend.c` (`RAYMAN2_HIGH_FRAMERATE`, no define
of its own); `HieBlend.c` takes a drawn matrix per kept superobject for one draw
(`HIE_fn_bSetDrawnLocalMatrix`), used in place of the blend from the previous step; `fn_vEngine`
keeps the anim player's time per step (`PLA_fn_vKeepStepTime`) and, when `HIE_fn_bBeginBlend` says
the draw is blended, evaluates the characters (`PLA_fn_vBlendAnimations`). The evaluation lives
in the PLA module (it reads the anim tables); the HIE side only swaps matrices.
- **Which fraction (the open question above), from the code:** the anim player draws the frame
  it computed in the step before (`PLA_fn_vDoFrame` with the current frame, then
  `PLA_fn_vComputeNextFrame` sets the current frame to the frame of this step's time). So the pose
  a step shows is the frame of the previous step's time, `floor(f(T[k-1]))`, and the 3D data's
  current frame is already the next one. The draw between steps k-1 and k evaluates the channels
  at `f(T[k-2] + x (T[k-1] - T[k-2]))`: on the anim player's own time base, so at x = 1 it is the
  step's pose (bit for bit, below), and between two steps it moves from the previous pose to the
  current one at the animation's speed. Neither of the evaluation's two candidates (`f`, `f - 1`
  of the display time); it is the one the steps' poses lie on.
- **Applied to** a character drawn in the main view (not culled in the step), treated in the last
  step (`lLastComputeFrame`), whose shown frame (`stFrame3d`) is the frame of the previous step's
  time under its current state's start time, with no matrices changed by the AI; channels not
  controlled. The frame below the shown one is used only with the same objects and hierarchy
  (`tdstOnlyFrame`). Otherwise the step blending as before (state started or restarted between
  the two times, end of a non-looping animation, one-frame animations).
- **Measured** (local probe `tools/local/fr/plablendprobe.*`, full GL3 run, factor 0.5, one draw
  per step, 70 200 draws):
  - evaluated at the shown frame with fraction 0, every channel matrix equals the anim player's
    bit for bit: 1 038 817 channels, 0 different;
  - character draws (visible, with an animation): 340 334; anim player not run (frozen, too far,
    no anim player) 126 683; one-frame animations 91 841; evaluated between frames 105 130, that
    is 87 % of the rest (state just started 2 666 + 1 483, other frame's objects differ 5 253,
    frame not the clock's 7 278);
  - main actor, consecutive draws of one state: the step's pose changes in 64 % (20 821 of
    32 610), the drawn pose in 98.7 % (32 193).
  - full GL3 run against `fr_bl0.5_1` (same factor, before): every logic field of the 75 parts
    equal; one drawn 2D count in one frame of Seat_10 differs (the same with fraction 0: it comes
    from drawing a channel at its step pose instead of blended, display only). Default factor 1
    (regression runs): not blended, nothing evaluated; gates `base_modern`, `base_vc5` 5/5
    identical.
- **Not measured:** pictures (the hidden regress desktop gives none, a window needs the user's
  desktop); the play test decides how it looks.
- **Follow-ups measured (09.12.2026, MSVC 19.52 after a Visual Studio update; 19.51 before):**
  - gates `base_clang`, `base_noasm`, `base_modern` 5/5 identical (the compiler update included);
  - WIN64 (MSVC x64) builds and links, no warning in `PlaBlend.c` / `HieBlend.c`;
  - Linux x86_64 (GCC, WSL), 70-level sweep: define on vs off every logic field equal; `drv.2d`
    differs in Ski_60, Vulca_10/20, Whale_00/05, and does so between two runs of the same build
    too (run-to-run, not the define). Factor 0.5 (`R2_REGRESS_BLEND`, the fractional evaluation
    on 64-bit): 70 of 70 levels run, against factor 1 only drawn counts differ (`drv.2d`,
    `drv.3d`), every logic field equal;
  - cost: profiler chrono `BlendAnim` (`PRF_C_ulFctBlendAnim`, around `PLA_fn_vBlendAnimations`),
    Tracy, factor 0.5, two draws per step, 1 260 steps, GL3, i5-8250U: per blended draw mean
    7.4 us (max 59) in Morb_00, 10.6 us (max 115) in Ski_10; the step's anim player takes 6.5 /
    7.3 us per step there. At 144 Hz (6.9 ms a frame) that is 0.1-0.15 % of a frame, at most 1.7 %.
    Script `tools/local/fr/blendcost.sh LEVEL [SECONDS]` (local).

## Releases

Versions are git tags `vX.Y.Z`; notes from `CHANGELOG.md`. Every release says that it holds no game
data; packages hold the engine only, never game data or Ubisoft binaries.
- **Windows:** `Rayman2.exe`, default options, as a zip.
- **Linux (from v0.2.0, decided 29.11.2026):** `.github/workflows/linux.yml` builds in Debian 13
  (the first release with an i386 SDL3) with `tools/linux-i686.cmake`; `tools/linux/package.sh`
  makes the `.deb` (Debian's SDL3) and the i686 AppImage (SDL3 built from the upstream tarball,
  sha256 pinned, with its default run-time backend loading, so it links only the C runtime). The
  tag's run gives the release's Linux files. Version: the tag, else `X.Y.Z+gitN.gSHA`.
- **Arch:** `tools/linux/PKGBUILD` builds the tag's tarball with makepkg's flags, without LTO
  (gcc warns of types that differ across files). Publishing it on the AUR needs the user's
  account; `sha256sums` are set for the tag. `tools/linux/git/PKGBUILD` (`rayman2-pc-sdl-git`,
  01.12.2026) builds the main branch the same way; version from `git describe`
  (`0.4.0.r38.ga72dfdf`), provides and conflicts with the release package. Measured: makepkg on
  the Arch box, the same installed tree as the release package.
- **Game data:** the launcher (`tools/linux/rayman2-pc-sdl.sh`) takes an installed game folder or
  the GOG offline installer (innoextract) and extracts only `Data/`, `DLL/Snd_Cpa.ini`, `ubi.ini`.
- **Measured for v0.2.0:** suite with the AppImage's engine and SDL3, with the makepkg package's
  engine and with the installed package = `base_linux` 5/5 identical (Arch); the `.deb` installs
  and starts its launcher in a Debian 13 container.
- License (29.11.2026, until the open decision below changes it): the packages state that none is
  granted (`tools/linux/copyright`, in each package's doc folder; PKGBUILD `LicenseRef-none`,
  metainfo `LicenseRef-proprietary`).

## Startup errors: say why the game stops (issue #2, 10.12.2026)

Issue #2: 0.5.0 from RecompLauncher on 64-bit Linux closes after 2 s with code 255, no window.
Which build ran: the launcher picks a release file by the words in its name (its `assets.rs`
scores the x86_64 AppImage above the i686 one on a 64-bit PC), but the launcher's website does
not list the 64-bit Linux build as properly released (user, 10.12.2026), so the player most
likely got the i686 build. `start.program` names only `rayman2-pc-sdl-i686.AppImage` (and
`AppRun`, which both unpacked AppImages start from). Likely cause (unconfirmed, reporter
asked): a missing 32-bit OpenGL driver.

Measured in v0.5.0: code 255 is a deliberate `-1`; most such exits print nothing:
- `GAM_PC_fn_WinMain` (`GAM/sdl_main.c`): `SDL_Init` fails, `GAM_PC_fn_bInitDisplayAndSync`
  fails (display depth probe): `return -1`, silent.
- `GAM_fn_bCreateMainWindow`: `SDL_CreateWindow`, the window handle or the display device
  fails: `return 0`, silent.
- The GL context is made later, in `GLI_DRV_xInitDriver` (engine init), which returns nothing:
  without it the engine ran on and crashed in the first GL call (Linux x86_64,
  `MESA_GL_VERSION_OVERRIDE=3.0`: SIGSEGV in `GLI_DRV_vDownLoadTextures`, code 139). Since step
  1 the renderer module shows the reason and ends the game itself (DEVIATIONS 95).
- `Erm_M_Error_Exit` (`ERM/CpaError.h`): `exit(-1)` after the ERM message box; stderr only when
  SDL cannot show the box (`ERM/sdl_erm.c`).
- Game folder (`GAM/GAM_gamedir.c`): `SDL_Log` plus a message box. Already enough.
- No log file; a player started from a launcher sees nothing.

Plan:
1. Each silent startup failure says which step failed and `SDL_GetError()`: `SDL_Log` and an
   error message box (`SDL_ShowSimpleMessageBox` works without a window), the form
   `GAM/GAM_gamedir.c` already uses. The display device failure names the GL version asked for.
2. Startup messages also go to a `.log` in a `logs` folder of the user folder
   (`GAM/GAM_userdir.c`; under the launcher `RAYMAN2_USER_DIR` = `{data}`, so `{data}/logs`),
   last few runs kept. Each startup failure exits with a code of its own (SDL, display probe,
   window, display device / GL version, game folder, ERM fatal) instead of the shared `-1`.
3. `recomplauncher.json` (the launcher's documented fields): `folders.logs` =
   `{data}/logs`, so the launcher shows the newest log after a crash and sends it with the
   player's report; `exit_codes` maps each startup code of step 2 to one line the player can
   act on ("Your graphics driver gives no OpenGL 3.3: update it"). The launcher reads the
   manifest packed in the AppImage first (`tools/linux/package.sh` copies it in), so a change
   reaches players with the next release.
4. Linux release: the 64-bit build released so the launcher's website lists it and 64-bit
   PCs get it (check what the website needs from the release); until then the manifest and
   the release notes say the i686 build needs the 32-bit libraries (OpenGL driver above all).
5. Crashes write the log too (decided 10.12.2026, user): fatal signals (SIGSEGV and the like)
   on Linux, an unhandled exception filter on Windows, each writing the fault and the
   address to the log before the game ends.
6. Report to GitHub (user, 10.12.2026): after a crash or a failed start the game offers to
   send the report as a formatted issue (version, OS and architecture, renderer and GL version,
   the failed step or fault, the log). The game holds no GitHub credentials (a token in a
   shipped binary is public), so it opens the browser on the repository's new-issue page with
   title and body filled in (`issues/new?title=...&body=...`, `SDL_OpenURL`); the player
   reviews and submits it under their own account. Asked first, never sent unasked; paths
   holding the user name are shortened to `~`. A body over the URL length limit (about 8 KB)
   is cut, and the box points to the log file to attach. Issue #2 already came in this form
   from RecompLauncher ("closed with code 255 after 2 s"); the game's report adds the cause.

Log file (step 2, `GAM/GAM_errlog.c`, 10.12.2026): every SDL log message also goes to
`rayman2-<YYYYMMDD-HHMMSS>.log` in the user's log folder (`GAM_fn_szGetUserFolder(GAM_C_lUserLog)`,
`GAM/GAM_userdir.c`): Windows `Documents\UbiSoft\Rayman 2\logs`; Linux
`$XDG_STATE_HOME/UbiSoft/Rayman 2/logs` (`~/.local/state`, the XDG place for logs: user,
10.12.2026); under the launcher `RAYMAN2_USER_DIR/logs` = `{data}/logs`; without a user folder the
game folder's `logs`. The log creates its folder; one it cannot create leaves the other user
folders in use. One file per run, flushed per line, **5 runs kept (user, 10.12.2026)**. Messages
before the game folder is known wait in memory (8 KB).

Crash log (step 5, `GAM/GAM_errlog.c`, 10.12.2026): installed when the log opens. Linux:
`sigaction` (`SA_SIGINFO | SA_ONSTACK | SA_RESETHAND`, 64 KB alternate stack) for SIGSEGV,
SIGBUS, SIGFPE, SIGILL, SIGABRT; the handler builds `CRASH: <signal> at <si_addr>` without the C
library, `write()`s it to the log's fd (`SDL_PROP_IOSTREAM_FILE_DESCRIPTOR_NUMBER`) and fd 2, and
raises the signal again (exit 128+n). Windows: `SetUnhandledExceptionFilter`, `CRASH: exception
<code> at <address>[, reading|writing|executing <address>][, in <module>+<offset>][, called
from <module>+<offset>], exe at <base>` to the log's handle and stderr,
`EXCEPTION_CONTINUE_SEARCH`. The module comes from `GetModuleHandleExA` (from address); when the
fault address lies in no module (a call through a null pointer, issue #4), the return address
at the stack's top names the caller (12.12.2026; measured with a local probe: a null call gives
`executing 0x0, called from Rayman2.exe+0x...`, a null write `in Rayman2.exe+0x...`).
x64 then writes the call stack, one `    at <module>+<offset>` line per frame (up to 24),
unwound from the exception's context (`RtlLookupFunctionEntry`/`RtlVirtualUnwind`; no entry: the
return address at the stack's top), under `__try` (probe: OpenLog, WinMain, CRT main, as the map). Not built with AddressSanitizer (its own report). Task 6 looks for
the `CRASH: ` marker. Measured with a local probe (write to address 0x10): Windows exit
0xC0000005, Linux x86_64 exit 139, the line in both logs.

Report (step 6, `GAM/GAM_errlog.c`, 10.12.2026): **ubi.ini `CrashReport`, on by default, no Port
Options entry (user, 10.12.2026)**; written as 1 when missing (`GAM/sdl_main.c`
`fn_vReadReportSettings`), off in regression runs. The previous run's log (the newest before this
run's) holding a `CRASH: ` line is asked about after `SDL_Init`; a logged `startup: ` error is
asked about as the game ends (`atexit`, so the renderer module's own `exit` is covered too). A
missing game folder (setup, not a bug) and the ERM fatal exit are not asked about. Yes:
`SDL_OpenURL` on `issues/new?title=&body=` (version from `git describe` at configure time, system,
renderer from ubi.ini, the failure, the log's last lines up to 80, the home folder as `~`), the
address at most 8000 characters, cut lines replaced by a note to attach the log. Log names get
a letter when a run starts in the same second as the previous one. Measured (WSL, a local probe
answering yes and a fake `xdg-open`): crash then next start, failed renderer start, an 8 KB
cut (URL 7955 characters); Windows: the question shows on the start after a crash.

Exit codes (step 2, `GAM/GAM_errlog.h`, SDL builds; below 128, the signal exits, and not 1):

| Code | Name | Failed step |
|---|---|---|
| 0 | | normal end |
| 10 | `GAM_C_lExitGameFolder` | no game folder (`GAM_fn_bSetGameFolder`) |
| 11 | `GAM_C_lExitSecondGame` | another game is running (Windows mutex) |
| 12 | `GAM_C_lExitSDLVideo` | `SDL_Init(SDL_INIT_VIDEO)` |
| 13 | `GAM_C_lExitDisplayProbe` | desktop display mode (cannot fail today) |
| 14 | `GAM_C_lExitWindow` | `SDL_CreateWindow` or its handle |
| 15 | `GAM_C_lExitDisplayDevice` | display modes, `GLD_bCreateDevice` (`fn_bCreateMainDisplayScreen`) |
| 16 | `GAM_C_lExitRenderer` | renderer module: no OpenGL 3.3 core context / Vulkan 1.3 device (`GLI_DRV_xInitDriver`) |
| 17 | `GAM_C_lExitErmFatal` | fatal engine error after its ERM box (`Erm_fn_vSetCallBackForExit`; `Erm_M_Error_Exit`'s own `exit(-1)` unchanged) |

## Open decisions
- Platform layer: see Phase 5, open decisions.
- Cross-build bit equality: does anything need it (demo playback, save data that stores
  positions)? Unchecked; per-target arithmetic (Phase 2, modern build reference) assumes not.
- Big-endian data: swap at load time or convert offline.
- `base_noasm` gate (08.12.2026): the x86 build with `/DWIN64` crashes while loading the first
  level (AI behaviour pointer 3, `fn_ucChangeComportIntell`), define `RAYMAN2_HIGH_FRAMERATE` on
  or off. `WIN64` now selects x64 data paths too, not only the MTH C branch the gate was made
  for. Decided (user, 09.12.2026): keep the gate; the MTH C branch gets a selection macro of
  its own, so `build-noasm` selects it without `WIN64`. Done 09.12.2026 (746250a): `MTH_C_DEV`
  given by the makefile selects the branch (`MTH/MTH_def.h`); `build-noasm` builds with
  `/DWIN32 /D_WINDOWS /DMTH_C_DEV`, runs the suite twice identically (5/5) and is the new
  `base_noasm` (the `WIN64` record kept as `base_noasm_win64`). The other `WIN64` sites select
  data widths or the x86 C runtime import slots, none the arithmetic.
- Gate baselines `base_modern`, `base_clang`, `base_vc5` predate the x87 arithmetic series:
  re-record them (twice, identical) before the next gate comparison.
- Gamepad rumble source (inventory 09.12.2026, "Gamepad rumble: inventory"): the Dreamcast's
  136 script calls carried over to the PC's matching behaviours, an event list in the fork's
  code, or rumble only with the Dreamcast levels. Decided 09.12.2026 (user): carry the calls over.
- License: none so far, same as upstream.
- Renderer choice in the game (user goal, 2026-11-25). The linked-in drivers are additive and
  chosen by name (`GLI_DllFile`), so a choice "after restart" only writes that key. Switching
  while running is new work: the driver is loaded once (`GLI_fnl_InitDll` from `GAM_init.c`)
  and never released; it needs driver release, a new window (Direct3D 6 changes the window's
  styles, an SDL GL context needs an OpenGL window) and all textures uploaded again. Unchecked:
  whether the engine can reload its textures, and whether the options menu is built in level
  data (then a new entry needs a data change or a menu of the fork's own). The window handle
  stays `HWND` (Phase 5, `GLI_DRV` interface): a linked-in GL driver on Windows gets the real
  `HWND` (SDL can wrap it), elsewhere SDL's window.
