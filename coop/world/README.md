# Shared gameplay state

The Windows host reads the actual dynamic and inactive engine roots after gameplay. It exports a single bounded WORLD record for each STATE tick. Its format is

```text
WORLD tick hp1 hp2 count truncated id,family,model,flags,hp,maxhp,x,y,z[,interaction] ...
```

Hero HP uses -1 when the actor is absent. IDs are the level personal type plus one. The host excludes recycled Always pool slots, which would otherwise have IDs from 65537 upward. Names are sanitized to at most 15 ASCII characters. Flags are StandardGame.ucMiscFlags. Bit 0 means deactivated, bit 1 activable and bit 2 active. A disappearance can mean a sector change. A deactivation can mean a death or a pickup. Neither alone proves that a Lum was credited.

The host samples direct child actors, excluding the heroes, cameras and superimposed actors, plus deactivated actors still in the inactive root. Higher priority goes to deactivations, Lums, cages, pirate families and damaged actors. Truncated is set when the 512-candidate, 192-entry or 8192-byte budget is exceeded, a duplicate ID appears or a coordinate is unavailable. Omission never destroys an object. The sender also visits children of all four heroes. The optional interaction byte encodes the presence and value of a switch and dialogue flag in its low four bits. Values 1 through 4 in the high nibble identify the carrier. Value 6 marks an explicit reversible activation or deactivation by the host script. Only fixed actors with matching native flags and identity are eligible, and ordinary sector culling never implies a script event. Bit 7 means the host previously saw the fixed item held and now sees it released. A held item cannot be flagged released. The release tag persists across snapshots until map teardown so a later joiner can still correct a thrown or dropped item. Other script variables, objective progress, persistent rewards, projectile lifetimes and animations are outside this snapshot. Rebuild host and clients together for this format.

A client validates the full record before mutation. The client's seat determines which hero receives which HP. World corrections match personal ID, family and model on an existing local actor from an explicit list of observed families, in the same level. Active entries receive position and compatible health updates. For dead or taken static actors the game handles deactivation. Pooled objects, cameras, menu controllers and unknown families are excluded from writes. Local simulation still runs and can diverge. There is no client command to claim points or damage.

To inspect application, set OSO_APPLY_LOG to a separate writable file for each client. Every valid application appends

```text
APPLY tick seat local_hp remote_hp total_entities mapped placed hp_changed removed
```

## Respawn decisions

Run the portable policy tests from an x86 Visual Studio developer prompt.

```bat
cl /nologo /W4 /WX /TC test_respawn.c
test_respawn.exe
```

The policy in oso_respawn.h runs on the host. A successful policy test covers decisions only. The life installer adds a limited Morb_00 adapter. Full integration still needs the checks below.

1. In AI/Procedur.c, capture eProc_PlayerIsDead and eProc_PlayerIsDeadWithPlacement before the calls to fn_vSnifThePlayerIsDead and fn_vSnifThePlayerIsDeadWithResurrectionAt. Match p_SuperObjPerso to the actual hero or resolve the script's owning hero explicitly. Do not attribute a third-party controller's event to player one by default. In single-player preserve the native path. In co-op gather both events before resolving the frame. Objinit.c sends the whole game to E_EM_ModePlayerDead. Letting that run for one player would reset the survivor.
2. Run oso_life_step after both characters and world logic advance, prior to publication. Zero-initialize OsoLife for each session. Dead seats retain no input, collision or targeting until commit. On OSO_SPECTATE use the surviving seat as the camera target. A dropped connection does not count as a death.
3. For each survivor resolve the dynamics pointer with fn_p_stDynamGetDynamics and check DNM_M_bDynamicsIsOnGround as AI/Cond.c does. Independently validate the neighboring spawn point against the collision world using the hero's actual shape, floor support, material, clearance and hazards. A supported survivor alone does not prove a safe neighboring spot. Unknown results leave safe_neighbor clear. After 600 full simulation steps, once safe and ungated, restore the dead hero's AI, HP, sector and transform with the engine's placement path and acknowledge the decision immediately.
4. Trace AI/StrIntel.c fn_ucChangeComportIntell and AI/Procedur.c AI_v_InternalChangeComportProcedure for the level controller's entry and terminal script behavior. Use one distinct outer encounter token across all phases and embedded cutscenes. No universal boss-terminal flag has been verified. Set gates_known only after verifying the level adapter. Never finish on a phase change, camera release or timer alone.
5. On a confirmed checkpoint event, atomically publish an immutable private server record with all six components. GAM/GamSave.c and SAI/SAI_Pub.c save selected registered player and level values. They require supplementation for both actors, live world entities, collectibles and rewards, progression, AI/script state, level identity, encounter and deterministic state. Capture stable identities instead of process pointers. A GenCheckpoint actor's presence alone does not mean activation.
6. On both deaths, freeze simulation and load the pinned complete record into staging. Rebuild actor references and verify all components, including exact collectible state, before committing and forcing both clients to resync. Acknowledge only after successful replacement. On failure roll back any staging work and keep the previous state frozen for a retry. The native GAM/Initeng.c fn_vInitDeadLoop resets selected values or reinitializes the map and cannot establish a full checkpoint restore by itself. A compact WORLD packet also lacks enough information to be a checkpoint.

## Collectible accounting

The authoritative host records an active Lum or cage that deactivates during its own scripted reaction as a contact. The accounting unit is the level personal ID. A bounded bitset accepts the first observation only, even when both heroes arrive at the same time. Pooled, inactive and absent actors cannot grant credit. A map change clears the ledger. A checkpoint restore replaces its IDs and counts together after checking the whole set.

The additional wire record is `CREDIT tick lumContacts cageContacts yellowCount`. Clients replace their displayed totals with the authoritative snapshot for the same world tick. Both count fields measure unique observed contacts. A disappearing entity in an incomplete snapshot never grants credit.

The host measures yellow credit from native reactions. It checks a fixed Lums actor using a verified model, subtype 1, an unchanged positive script key and a MainActor lookup. A unit requires a one-step decrement of the signed remaining counter at World ID 3, field 43, plus a one-step increase of unsigned field 45 modulo 256. A five-unit bundle must also have its Boolean set at index 4 throughout and change byte 7 from 0 to 5. The host checks both counters for the same five-unit change. A collectible key also identifies a one-based bit in the 45 registered integers of World field 42. A new pickup must set exactly the expected bits, including any that cross into the next word. Earlier bits must stay set. If the first bit is already set, the host can retire a fixed map-loaded duplicate before its reward script runs. It uses the remaining count immediately before the first confirmed award as the local baseline. Later awards must continue from that count. The yellow field stays at -1 until a matching observation. Historical IDs are used only when interpreting old saves.

On Water_10, the P1 and P2 routes each deactivated Lum 44. Field 43 dropped from 50 to 49 while field 45 wrapped from 255 to 0. This measures a level-local script change. Permanent campaign awards and retail saves remain outside this measurement.

For diagnostics set OSO_CREDIT_LOG to a separate file for each server run. CONTACT records show map, native tick, actor ID, kind, seat, deduplication outcome and all three ledger values. VAR records show actor group (0 pickup, 1 or 2 hero, 3 World), script index, byte width, low save flag byte, before and after values. TYPES records give the native types of indices 0, 4, 7, 43 and 45 for the pickup and World. KEYBIT and KEYBIT_NEXT records contain the collectible key, zero-based World array index and unsigned before/after cell values. OWNED identifies an already collected fixed object retired without another award. The diagnostic only reads scalar integers and registered cells in this array.

From a Visual Studio developer prompt in world/ run the two standalone tests.

```bat
cl /nologo /W4 /WX /TC test_pickups.c
test_pickups.exe
cl /nologo /W4 /WX /TC test_credit.c
test_credit.exe
```

## Reviewing additional maps

Use `python -B -m world.profiles compile --world world.txt --interaction run.interaction.log --level MAP` against captures from the same launch. A Boolean edge with no observed player interaction is insufficient for export. Check the actual role of the script in game. Dialogue evidence requires a full off-to-on-to-off cycle. The final script step may run automatically, but cannot belong to another seat. Each candidate must appear in an untruncated WORLD record on that exact native tick. Discontinuous, repeated and missing observations are rejected.

The December 15 entry survey in `survey-6s9eqzru` contains 255 Boolean transitions across the 69 maps, covering 235 distinct map, actor and index combinations. All were recorded with seat zero. None establishes a switch activation or completed conversation. A manually selected actor can be scoped for a subsequent tracing run using the exact `OSO_INTERACTIONS` record `MAP:ID:FAMILY:MODEL` without choosing a Boolean index.

`python -B -m world.probe_lums` is an isolated hidden diagnostic. It places the second hero near selected fixed Lums to provoke their own native reaction and records the before and after counts. It cannot establish normal reachability. It uses no existing save and writes its observations under `buildlogs/evidence`. Treat candidate counter totals as provisional until reproduced on a fresh host with a matching World signature. The explicit `OSO_LUM_PROBE` flag is for this disposable test only. See `pooled_carry.md` for the separate reusable-slot capture and replay.

## Additional yellow Lum evidence

Two disposable native launches, `lum-probe-qlpt6e0u` and `lum-probe-cfg02po7`, produced the same P2 reactions. In each case World ID 3 matched GlobalActorMode. The Lum was a fixed Alw_Lums_Model instance with a subtype byte of 1.

| Map | Actor | Native tick | Remaining before and after | Map award |
| --- | ---: | ---: | --- | ---: |
| Water_10 | 44 | 62 | 50 to 49 | 1 |
| Bast_09 | 14 | 42 | 50 to 45 | 5 |
| Bast_10 | 57 | 22 | 45 to 40 | 5 |
| Nave_10 | 169 | 22 | 50 to 49 | 1 |

The two Bast maps share a counter across this sequence. The second map records five local units even when the shared counter already shows five collected in the previous map. Both bundle reactions changed Lum byte 7 from 0 to 5 while byte 4 remained 1 and World byte 45 rose by 5. For comparison, Bast_10 actor 59 deactivated with zero player reads and no counter change, so it earned no yellow credit. GLob_20 actor 33 had a different subtype and no counter change. The remaining probe maps have no verified yellow reaction.

After enabling those bindings, `lum-probe-jfoug3c8` confirmed all four amounts in 1,079 native frames. The hidden test requires the exact award, actor labels, P2 pickup and matching wire records for each of the four reactions. This checks observed contacts under controlled placement. The separate save tests cover return to a map and checkpoint persistence.

A subsequent run in `lum-probe-l5x5_mop` reproduced the four amounts with dynamic recognition. A second survey in `lum-probe-pe5lyii4` found five CHR_lums_basic reactions with an integer subtype and distinct script keys. Learn_40 and Ly_10 each had two units. Mine_10 started at 48 and dropped to 47. This model is eligible for single units only. Run `python -B -m world.probe_lums --basic` to check those five pickups and their cumulative wire totals.

The subsequent native probes in `lum-probe-mx99rv5b`, `lum-probe-8nuie17j` and `lum-probe-wgvtomhj` covered 71 placements across all 30 surveyed CHR_lums_basic maps. Two additional units came from Chase_22 and Rodeo_40. All seven had a matching P2 reaction, matching World counters and a single registered key bit change. In particular Mine_10 key 720 changed word 22 from 384 to 33152, retaining the two bits previously set on Learn_40. The Alw run in `lum-probe-o6ofo6wq` also showed Bast_10 actor 59 sharing key 416 with Bast_09 actor 14 and leaving that bit unchanged.

The cross-map run `lum-probe-hhyuz2yu` confirmed that bundle 416 set the last bit of word 12 and the first four bits of word 13. The second map retired its alias on tick 1 with no second contact. Key 411 then set bits 26 through 30 of word 12 on tick 22, preserving bit 31. The probe checks both words, the duplicate retirement and each cumulative CREDIT snapshot.

## Scripted barrel carry

A fixed `tonneau_boum/BNT_TonneauFuse` can stay in the dynamic root while its script copies a hero's animation channel transform. The host observes successful `SetPersoAtModulePosition` calls after the matrix copy and uses the actual hero and current seat lease. A held snapshot requires a copy on that tick. The first snapshot without another copy reports release. The existing interaction byte carries both states. This does not assign nearby players to an item or make a pickup happen.

Run these from the patch kit directory. For the second command substitute the survey directory printed by the first.

```powershell
python -B qa/coverage.py --isolated --levels Cask_30 --frames 460 --watch 23 --press SPACE --press-at 375
python -B -m world.probe_carry --watch-audit buildlogs/evidence/survey-zv9jvtd2
python -B qa/campaign_live.py --barrel
```

The isolated survey matched 171 held snapshots for player one from ticks 231 through 401. At tick 402 the script applied speed and WORLD reported release. In `campaign-l_mof5_g`, both native clients matched 104 held and 522 released samples. The per-client `OSO_CARRY_LOG` records the wire tick, actor ID, carrier (8 for released), family, model and corrected position. These checks cover one scripted barrel on Cask_30. Pooled item replication remains unverified.

## P2 barrel route

The opening on Cask_30 gives barrel 23 to P1. The P2 route steers through door 35 before it shuts, waits for P1 to throw, then approaches the returned barrel and releases the direction key at contact range. P2 sends Space only after a host snapshot identifies P2 as the carrier. The test uses two loopback players and a private campaign. No placement, death or pickup is injected.

Install the extra observations on the disposable tree after refresh and before building the host. Run the route after the build and substitute its printed directory for `DIRECTORY` in the final command.

```powershell
python -B -m world.barrel_trace patched
python -B -m world.probe_carry --route Cask_30
python -B -m world.probe_carry --route Cask_30 --verify-route DIRECTORY
```

The route prints observations even if no pickup occurs. The verifier requires the accepted native barrel and P2 collision, at least 30 consecutive completed copies from P2's animation module, a live unchanged seat lease, matching WORLD ownership and an acknowledged P2 Space press. The native throw must coincide with release and a moving free barrel. An earlier tag 8 from P1's throw cannot establish a P2 release.

In `barrel-p2-arhlhxwv` P2 reached 1.604 units from the returned barrel but the barrel still checked P1 on all 97 range reads. It uses a literal reference to the original hero. The host now scopes that reference to the returned Cask_30 barrel's approach and hold rules. A successful native collision temporarily pins the player during the take animation. Completed module copies identify the holder.

In the first follow-up, `barrel-p2-tozki34p`, P2 had 231 accepted collisions while holding movement, with no confirmed carry. After releasing movement in `barrel-p2-hcwr_xwm`, P2's last accepted contact was on 649. The hero entered carry rule 29 on 650. Barrel 23 followed the P2 module for 117 consecutive steps from 667 through 783. P2 pressed Space at 759. The native throw and release occurred on 784, followed by 4.28 units of travel in 12 steps. The barrel returned again for a separate take on 969. The verifier scopes the first throw independently of the second pickup. The original diagnostic compared the wrong pointer type for `HERO_59_MATCH`. That field is excluded from the proof and the diagnostic now checks the native superobject. Cask_10 is a separate exploratory route and has no such binding.

Run `python -B qa/barrel_guests.py` on the same diagnostic build to add two native guests. Replay `python -B qa/barrel_guests.py --offline buildlogs/evidence/barrel-guests-2oem4_nl` for the four-player capture. P2 touched the barrel at 648, held it from 668 through 784 and threw it at 785. P3 and P4 agreed with the host on the carrier and transform at 67 shared held ticks and 104 shared released ticks. P3 and P4 acquiring the barrel and losing a carrier during a throw remain unverified.

## Fixed barrel trials

The entry probes use ordinary inputs. Cask_10 seeks barrel 42 near spawn. The older placement diagnostic still uses 41. Bast_22 admits P2 on tick 15 while actor 51 handles the entrance. The route crosses the upper bridge, drops east of the lip and follows the lower tunnel to the dispenser for barrel 21.

Use `--observe-route DIRECTORY` with `--route LEVEL` for offline range observations. The longest interval under three units needs complete snapshots with a free barrel and a live, unchanged P2 lease. The map coordinate is reported separately for Bast_22. In `barrel-p2-trv_zql2`, P2 reached 2.956 units from Cask_10 barrel 42 and was in range on ticks 798–800. No carry was observed. In `rescue-gwj3rieb` P2 reached 0.797 units from the surveyed Bast_22 coordinates at tick 1567. The host sent no barrel 21. These runs precede the current route adjustments.

The host supports Bast_22 barrel 21 and Cask_30 barrel 23 after P1's first release. To try Cask_10 barrel 42, refresh the disposable tree and apply the optional trial before building. The first command accepts `--check` to validate all source anchors in memory.

```powershell
python -B -m world.barrel_trace patched --trial Cask_10
python -B -m world.probe_carry --route Cask_10
python -B -m world.probe_carry --route Cask_10 --verify-route DIRECTORY
```

The retained Cask_10 route leaves P1 at spawn and uses a short P2 jump near the camera. In `barrel-p2-5lmiyu4m`, P2 came within three units on ticks 842–849 and reached 2.814 units on tick 845. The barrel entered its closer collision test at 844. All 29 tests against P2 missed. In `barrel-p2-dkd1s31z`, advancing P1 first left P2 stuck at the edge of the lane, 17 units from the barrel. The Cask_10 trial remains diagnostic only.

The host matches the exact level, actor ID and `tonneau_boum:BNT_TonneauFuse` model. It scopes the literal hero reference to ground rule 6 with reflex 5 or 6 and held rule 4 with reflex 2. A new search under reflex 5 clears the prior contact. A successful native collision pins the living seat, its lease and the barrel ID during the take animation. Each subsequent hold requires the exact barrel's previous module copy. The Cask_30 opening retains its P1 guard. The optional trial uses these same rules.

The same model occurs at Cask_10 IDs 40–42, Cask_30 IDs 23–25 and Bast_22 ID 21. Static script matches establish candidates only. Multiple simultaneous barrels would need separate contact records keyed by actor and visit, with cleanup on recycling, release, disconnect and death. The current binding is limited to one barrel per map.

## Bast_22 sector observations

On a disposable checkout, install the passive sector trace after refresh and before building. Run the desired Bast_22 route and pass its evidence folder to the reader.

```powershell
python -B -m world.sector_trace patched
python -B -m world.probe_carry --route Bast_22
python -B -m world.sector_report DIRECTORY --start 1030 --end 1080
```

The reader compares samples before and after the dynamic hierarchy update and just before WORLD. Omit the interval to inspect all changes. The per-player fields show the assigned sector, the sector found at the player's position raised by 0.2 along Z, and the grounded or hanging flags. The raised point is an independent geometric check. The engine can use movement history and the character's local up direction. Objects 20, 21, 48 and 60 report the dynamic or inactive hierarchy, sector, flags and membership in the main and P2 activity lists. A relation of `self` means the same sector, `neighbor` means the native activity list includes it, and `outside` means neither test passed. The observer never activates objects.

For four-seat tunnel captures, run `python -B -m world.sector_report DIRECTORY --verify-union`. This check follows the idle P1, P3 and P4 at checkpoint 60 in sector 6 while P2 enters sector 9, which includes sector 2 in its activity list, and finally sector 2 itself. Generator 20 and barrel 21 must move from the inactive hierarchy to the active one while P2 is in sector 9. Both actors must stay active in complete host snapshots, with all four seats alive and unchanged, and P2 must spend at least 15 successive ticks within three units of the live free barrel. This proves activation and range only.

The two pre-change traces, `rescue-thev264o` and `rescue-jvoik2ce`, fail this check. P2 occupied sector 2 by tick 1530. Both actors were still in the inactive hierarchy with flags 0x0A. The nearest distances to the map position were 1.269 and 1.126 units.

The four-player sector trial `rescue-uabe3eft` passed. The host first published both actors on tick 1332. The sector trace confirmed active flags 0x0E by tick 1335 with P2 in sector 9, then P2 in sector 2 by tick 1530. The closest recorded distance to the live barrel was 1.613 units on tick 1558. The verifier counted 148 consecutive ticks within three units through the last sector sample at 1695. The other three players stayed on the checkpoint floor.

On the disposable build with `python -B -m world.barrel_trace patched` applied before compiling, the same four-player approach can include a P2 Space press. The barrel watch selects actor 21. Use the carry verifier for this trial, since the free-barrel check requires no holder.

```powershell
python -B qa/grapple_unlock.py --seat 2 --observe --watch-barrel --route 375:1 60:9 227:8 110:0 114:5 76:4 25:0 45:6 68:4 157:1 121:4 24:5 110:0 8:32 120:0
python -B -m world.probe_carry --route Bast_22 --verify-route DIRECTORY
```

In the original diagnostic run `rescue-rlqslzkv`, the last P2 contact was on step 1573. The hero entered carry rule 29 on 1574. The barrel followed P2 for 113 consecutive native module copies from 1591 through 1703. P2 pressed Space on 1679, with release at 1704 and 2.434 units of displacement over seven steps. The engine deactivated the barrel at 1712 and moved it 15 units upward for storage. The verifier excludes that relocation from the flight distance. The generator reused the barrel at 1722. None of the three rescue panels registered a hit.

## Bast_22 barrel and panel replay

Use the four-seat host capture with `--watch-barrel`. The replay reads the logs offline. Panel 23 is the default. Use `--panel 19` or `--panel 22` to check a different target in the same visit.

```powershell
python -B -m world.barrel_panels buildlogs/evidence/rescue-fgrfz4i7 --panel 23
python -B -m world.barrel_panels buildlogs/evidence/rescue-6__9qf2t --panel 23
python -B -m world.barrel_panels buildlogs/evidence/rescue-uyfah2n4 --panels 23 22
python -B -m unittest qa.test_barrel_panels
```

The verifier checks P2's lease, accepted input and pose against continuous WORLD carrier records. It follows native barrel 21 through pickup, module calls, the throw, flight and removal. At impact it checks that the only new explosion appears at the final active barrel location. It joins the shot and pool logs by allocation step and slot, then checks the corresponding native explosion behavior and the selected panel's transition from behavior 2 to 3. The blast must overlap the panel in three dimensions. The local geometry and collider rules are checked separately by `python -B qa/grapple_script.py`.

| Clean host capture | Panel | Module calls while WORLD shows P2 | P2 Space | Release | Impact | Blast to panel | Activation |
|---|---:|---:|---:|---:|---:|---:|---:|
| `rescue-fgrfz4i7` | 23 | 976 | 2548 | 2573 | 2637 | 0.257 | 2647 |
| `rescue-6__9qf2t` | 23 | 977 | 2546 | 2571 | 2634 | 0.291 | 2644 |
| `rescue-uyfah2n4` | 23 | 977 | 2542 | 2567 | 2631 | 0.267 | 2640 |
| `rescue-uyfah2n4` | 22 | 900 | 3936 | 3961 | 4033 | 1.714 | 4042 |

Supply two or three distinct panel IDs to `--panels` in hit order. This also checks the interval between consecutive throws. In `rescue-uyfah2n4`, the inactive barrel returned at generator 20's outlet on step 2635. It reached its free state at 2666. P2 made contact at 3041 and began carrying again at 3061. The first explosion retired at 2663 before the engine reused slot 7 for a separate allocation on step 4033. A missing return, duplicate shot generation or repeated panel ID fails the joint check.

The later recording `rescue-85gh_pr1` shows hits on 23, 22 and 19 in a single visit. The controller stayed dormant in that recording. The new sector condition and the award still need a combined demonstration. Clean builds identify P2 through WORLD while the native log records calls. The result leaves `verified_p2_post_copies` null. If the barrel diagnostic is present, the replay additionally requires an exact P2 contact operand and a P2 post-copy record at every held step. The drops in `rescue-grtcdlpi` and `rescue-jofoswdm` and the generator miss in `rescue-rlqslzkv` fail the panel check.

## Interrupted carries and door passage

After a carrier dies or leaves, the host checks for an abandoned fixed barrel before publishing the next WORLD frame. This covers barrels that moved to the inactive hierarchy and missed their normal reaction. The native throw and dispenser remain responsible for flight and reuse. The guest only stores a released barrel on explicit host storage. A sector change alone leaves the actor intact.

The host can now run the native waiting behavior of Bast_22 machine 48 off camera once all three fixed panels are retired. Missing or culled panels never count. Ly 45 can poll the actual controller signal in behavior 6 after controller 48 reaches behavior 3 and sets AIUser1. The native scene still owns the World 1095 write. This path has offline coverage and needs an end-to-end live award.

Morb_20 switch 28 retains Boolean 6 and AIUser1 in a remote sector. Active and dormant guest switches receive only that linked signal. Native door 19 can initialize on fresh guests and poll its waiting behavior off camera. Fan 15 can independently poll its first behavior. Both require the genuine switch state. Guests also require a complete current snapshot with matching seat, map and connection epoch. Teardown clears the observation, module holds and pending releases.

New switch runs request `OSO_SWITCH_RULE_LOG` after guest placement and before camera preview. Replay with `python -B -m world.guest_passage PASSAGE_DIR` or `python -B -m world.guest_passage LATE_DIR --late`. The first checks the two guests' actual P2 clone transforms against the host path, allowing presentation interpolation. Both require native guest door and fan readback. Add `--sectors` to demand distinct local and P2 sector handles. A missing sector is reported as unknown. Neither test establishes that P3 or P4 personally walked through the door.

Run these checks individually from the kit root on a clean build. They use private loopback sessions. Each prints a new evidence directory.

| Command | Required evidence |
| --- | --- |
| `python -B -m world.puzzle_replay --leave` | P2 holds the returned barrel, leaves and receives a new lease on replacement. The barrel must lose its carrier, return to its generator and reach the ready state. |
| `python -B qa/barrel_guests.py --death` | The host forces P2 death at 120 and P1 death during the opening hold at 300. P3 and P4 must stay alive and both guests must show the storage and reuse of the same barrel. |
| `python -B qa/barrel_guests.py` | P2 takes the returned barrel, holds it and throws it with acknowledged input. Two native guests must agree on transforms and ownership. On ordinary builds the carrier comes from WORLD and the engine trace supplies collision, behavior and module calls. |
| `python -B qa/switch_guests.py --passage` | After the confirmed Morb_20 switch hit, P2 must walk through door 19 and at least four units into the chamber. The host trajectory and guest switch readbacks are checked separately. Guest collision geometry remains unverified. |

Use `--offline DIRECTORY` for the barrel checks in place of `--leave` or alongside `--death`. Replay the host crossing with `python -B -m world.door_passage DIRECTORY`. For guest events from a Bast_22 capture, use `python -B -m world.puzzle_replay --offline DIRECTORY --level Bast_22 --guests guest-1.puzzle guest-2.puzzle`. These logs require a distinct `OSO_PUZZLE_LOG` per guest. Offline fixtures run with `python -B -m unittest qa.test_puzzle_replay`.

The archived Cask_30 two-player route `barrel-p2-hcwr_xwm` shows P1 and P2 passing door 35 at 108 and 161 before the rule change at 173. Barrel 23 returned on 521 and 901. P2's second hold lasted 132 ticks from 969. The separate `barrel-guests-2oem4_nl` route shows 83 common P3/P4 guest transform samples during P2's second hold. These are historical observations from before the latest production changes. Neither establishes traversal of Morb_20 door 19.

```powershell
python -B -m world.cask_reuse buildlogs/evidence/barrel-p2-hcwr_xwm
python -B -m world.cask_reuse buildlogs/evidence/barrel-guests-2oem4_nl --guests
```

## Pickup continuity

Guest reconciliation checks fixed `ARG_CageLums`, `CHR_lums_basic` and `Alw_Lums_Model` actors in the inactive hierarchy. The guest needs an explicit host retirement and matching local actor identity and reset policy. An omitted or culled host actor has no effect. Retirement does not add a reward. The native host script and its World fields remain authoritative. Barrel generators, grilles and grapple anchors are excluded from contact accounting.

The `traversal-q2_ln0tv` recording shows five transient Jail_20 Lum contacts at wire ticks 5499, 5702, 5870, 5947 and 6205. The yellow count remained unknown and the cage count remained zero. In the separate `campaign-ss_y18fl/1` recording, Water_10 Lum 44 changed to retired at 771 and remained retired through 1287.

Use `python -B -m world.pickup_continuity DIRECTORY --contacts` to align native events with visit clocks. For a new `qa/campaign_live.py --pickup` recording, use `python -B -m world.pickup_continuity DIRECTORY/1 --id 44 --guests client-1 client-2` to check the actual guest removals and paired credit totals. For a separate new-seat capture, `--late` additionally requires an empty seat at collection and an uninterrupted lease after the guest receives the retirement. A cage contact alone does not establish a rescue or permanent award.

## Carry diagnostic

Run `python -B -m world.probe_carry` to place P2 near three surveyed fixed objects in separate disposable hosts. The diagnostic causes a P2 death at simulation step 120. It requires the exact target in a complete snapshot after placement to count a held frame and an explicit later release tag to count a drop. The optional `--press 32` argument pulses Space through the ordinary P2 input mailbox after contact. The optional `--side` argument positions P2 beside the target to avoid landing on top of it. The initial Water_10, Cask_10 and Plum_10 runs reproduced placement and death. Follow-up runs with Space showed native P2 platform contact on both Cask barrels and Plum_10. In all three traces P2's dynamics and parent flags changed from 0 to 24 and then 25, which confirms the player was riding a platform. None showed a held item.
