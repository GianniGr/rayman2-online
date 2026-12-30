# Rayman 2 Online upstream trial · 30 December 2026

**51 distinct engine paths need attention.** The server and client share 38. Another 3 conflict only on the server and 10 only on the client. The two documentation files from the repository merge are separate.

| Three-way merge | Files with conflicts | Content conflicts by file | Modified here and deleted upstream | Conflict blocks |
| --- | ---: | ---: | ---: | ---: |
| Repository as tracked | 2 | 2 | 0 | 3 |
| Generated headless host | 41 of 44 modified | 37 | 4 | 189 |
| Generated Win32 client | 48 of 54 modified | 43 | 5 | 208 |

## What this branch contains

The repository merge keeps the fork's title, play instructions and credits. The only conflicts were in the [README](README.md) and its [template](tools/readme/README.in.md). The template retains the co-op attribution and the README was regenerated. The upstream engine changes are present in the checkout. The co-op kit is unchanged.

[Setup](coop/setup.ps1) still archives the old engine. Pointing either unmodified installer at the new engine stopped at the pinned input check for `app/regress.c`. The two generated engine merges were measured in disposable worktrees. No generated game code, SDK files, conflict markers or binaries were added to this branch. No build or gameplay validation was performed on the new engine.

## Inputs and checks

- Fork [2c62018b](https://github.com/GianniGr/rayman2-online/commit/2c62018bf84c98ecaffd3146a1e598cb9fb2db8f) · v0.5.1, 15 commits since the common ancestor.
- Upstream [51290784](https://github.com/Torisutan/rayman2-pc-sdl/commit/51290784c111edf8f02d312d0ee2950d51ce2821) · 459 commits since the common ancestor.
- Common ancestor [0379c838](https://github.com/Torisutan/rayman2-pc-sdl/commit/0379c83877bb864177912c00306d3f8db1423332), also the kit's engine pin.

Git 2.56.1 ran the default three-way merge on snapshots whose Git tree IDs matched all three GitHub commits. The isolated snapshots used the verified common ancestor as their parent. No custom README merge driver was configured. The path lists from `git merge-tree` and `git merge --no-ff --no-commit` agreed for each test.

Both roles were generated with the v0.5.1 installer, including the client's WGL and controller setup. On Linux the host's generated `GLI_linkdrv.c` was restored to the Windows writer's CRLF line endings. Both campaign manifests and both 878-entry source inventories matched [the release checks](coop/qa/peer_check.py). Reapplying each full-index binary Git diff to the old base reproduced its generated tree exactly.

The counts use one row per path in Git's unmerged index. The denominators exclude newly added files, including the controller SDK. A block means one pair of conflict markers. A modified file removed upstream has no block markers and needs a separate decision about where its changes now belong. Cleanly merged files can still require API or behavior changes.

## Where the work is

- 16 of the 51 paths are AI files and 17 are gameplay or menu files under GAM. Start with `AI/Procedur.c`, which has 47 blocks in each role.
- 126 blocks match byte for byte at the same path across both roles, counting repeated matches one for one. The two roles have 271 blocks after that deduplication. Recheck each resolution against the role-specific code.
- Block counts can understate work. One conflict in the host's `GAM/GameEng.c` spans more than 12,000 lines across both sides.
- Six distinct paths were removed upstream. Trace their replacements before restoring code. For instance, upstream now has `MMG/Specif/PC_SNAReloc.c` and `AI/Function.c` has expanded considerably.
- A separate dry run with `-Xignore-space-change` still reported 40 host and 47 client files. The totals above use the default merge.

## Conflict inventory

Numbers show content blocks. A dash means that role had no Git conflict at that path.

| File | Host | Client |
| --- | ---: | ---: |
| `CMakeLists.txt` | — | 1 |
| `GliGL3vf.dll/CMakeLists.txt` | — | 1 |
| `GliGL3vf.dll/src/device/ogl_dev.c` | — | 5 |
| `GliGL3vf.dll/src/render/ogl_draw.c` | — | 1 |
| `Rayman2.exe/include/GAM/GAM_advset.h` | 1 | 1 |
| `Rayman2.exe/src/AGO/AGO.c` | 7 | 7 |
| `Rayman2.exe/src/AI/AI_Proto.c` | 1 | — |
| `Rayman2.exe/src/AI/ActMain.c` | 3 | 2 |
| `Rayman2.exe/src/AI/CAM_Base.c` | 3 | 3 |
| `Rayman2.exe/src/AI/CAM_Fnct.c` | 1 | 1 |
| `Rayman2.exe/src/AI/CAM_Proc.c` | 1 | 2 |
| `Rayman2.exe/src/AI/CAM_Tool.c` | 3 | 3 |
| `Rayman2.exe/src/AI/Cond.c` | 8 | 8 |
| `Rayman2.exe/src/AI/DsgMem.c` | 1 | 1 |
| `Rayman2.exe/src/AI/Fields.c` | 1 | 1 |
| `Rayman2.exe/src/AI/FuncRay2.c` | Deleted upstream | Deleted upstream |
| `Rayman2.exe/src/AI/Functio1.c` | Deleted upstream | Deleted upstream |
| `Rayman2.exe/src/AI/Function.c` | 16 | 14 |
| `Rayman2.exe/src/AI/Intell.c` | 17 | 17 |
| `Rayman2.exe/src/AI/Keyword.c` | 1 | 1 |
| `Rayman2.exe/src/AI/Operator.c` | 5 | 5 |
| `Rayman2.exe/src/AI/Procedur.c` | 47 | 47 |
| `Rayman2.exe/src/GAM/Actions/Dynam.c` | — | 2 |
| `Rayman2.exe/src/GAM/Actions/SectInfo.c` | 2 | 2 |
| `Rayman2.exe/src/GAM/Always.c` | 4 | 4 |
| `Rayman2.exe/src/GAM/Basic.c` | 5 | 5 |
| `Rayman2.exe/src/GAM/Collisio.c` | 2 | 2 |
| `Rayman2.exe/src/GAM/Engine.c` | 3 | 4 |
| `Rayman2.exe/src/GAM/GAM_advset.c` | 14 | 17 |
| `Rayman2.exe/src/GAM/GamOpt.c` | 4 | 4 |
| `Rayman2.exe/src/GAM/GameEng.c` | 4 | 4 |
| `Rayman2.exe/src/GAM/Objinit.c` | 1 | 1 |
| `Rayman2.exe/src/GAM/PlayAnim/PlayAnim.c` | 1 | 3 |
| `Rayman2.exe/src/GAM/PlayAnim/playevts.c` | 1 | 1 |
| `Rayman2.exe/src/GAM/ZdxStuff.c` | 1 | — |
| `Rayman2.exe/src/GAM/ZeMem.c` | — | 2 |
| `Rayman2.exe/src/GAM/ia_dnm.c` | 6 | 7 |
| `Rayman2.exe/src/GAM/pc_winmain.c` | Deleted upstream | Deleted upstream |
| `Rayman2.exe/src/GLI/GLI_linkdrv.c` | Deleted upstream | — |
| `Rayman2.exe/src/GLI/Init_Gli_helpers.c` | — | Deleted upstream |
| `Rayman2.exe/src/GLI/Object.c` | — | 1 |
| `Rayman2.exe/src/HIE/HieDraw.c` | 8 | 9 |
| `Rayman2.exe/src/INO/INO.c` | 2 | 2 |
| `Rayman2.exe/src/MEC/DNMCame.c` | 1 | 1 |
| `Rayman2.exe/src/MEC/MECBase.c` | 4 | 4 |
| `Rayman2.exe/src/MEC/MECBhv.c` | 1 | 1 |
| `Rayman2.exe/src/MEC/MECTools.c` | — | 2 |
| `Rayman2.exe/src/MMG/SNA_reloc.c` | — | Deleted upstream |
| `Rayman2.exe/src/SCT/Sectdraw.c` | 4 | 4 |
| `Rayman2.exe/src/SND/sndplay.c` | 2 | 2 |
| `Rayman2.exe/src/app/regress.c` | 3 | 3 |
