# Campaign events on the host

With `OSO_CAMPAIGN=1` and a private `OSO_DIR`, an accepted same-map link records the engine's destination. At the end of the simulation step, the host gathers living, connected players attached to the dynamic world. The destination comes from the main character's native transform even when seat one is empty. A failed link produces no regroup.

Platform riders can follow an accepted native link only when the main hero has a supported landing at the exact recorded position and the sector lookup agrees. The host uses the same guarded dismount and placement routine as respawn. An unconfirmed marker, an unsafe floor or a carried actor without a verified platform link leaves the attachment alone. A sector mismatch after placement attempts a position rollback. The original mount cannot be reconstructed if it has already detached. The fixture checks the gate. A native rider transfer still needs a live route.

The host writes `PLACED frame living_mask moved_mask` after a regroup attempt. The masks use bits 0 through 3 for seats one through four. A queued GATHER can only pass replay validation when all living teammates were placed that frame. A successful transform alone cannot establish safe terrain.

On cross-map changes, `transition-entry.txt` carries the outgoing tick and three native entry bytes. A destination with a submap suffix also carries the effective submap and entry numbers as two unsigned 16-bit integers. Basic.c clears the first index when leaving an unnumbered map. The receiver reconstructs the numeric suffix for the loader and keeps the campaign level identifier separate.

The host checks a personal exit against the current seat and any active encounter roster. A disconnected hero clone cannot issue a request as a level controller. A verified controller can represent a surviving party with an empty first seat. Zero HP, pending death notifications, lethal capture and permanent deactivation exclude a hero from a request or regroup. A skipped request alone cannot start a death timer or commit a wipe.

Up to 32 simultaneous native green portal actors retain independent range and contact states. The host checks actor, family, model and personal ID before using the party distance calculation. A behavior change closes only that actor's entry. Untracked objects retain the game's distance calculation. Level teardown clears portal entries, placed camera subjects, pending camera return and queued spectator cycling even if the engine reuses the same map name and seat leases.

During playback, a change to the active seat mask or any active owner cancels the current skip key burst. A replacement audience must have a relay decision newer than the last one used. Reserved seats outside the active mask may retain their IDs. The host also checks the active voters again when processing credits dismissal.

### Learn_10 guides and hub exit

The opening cinematic on controller 49 keeps its standard Enter vote. On the recognized PC script, three guides enter behavior 11 from 4 to wait for a fresh button press. Each player presses Enter to vote for that page. Unanimity satisfies only the guide's own button condition. It cannot issue a global attack or call a behavior change.

The native trace records `DIALOGUE frame BEGIN|NEXT|END|CANCEL actor token`. Controls remain paused through the 11 to 4 redraw. The next 4 to 11 edge changes the token and starts a fresh vote. The guide dismisses itself through 11 to 5. The host never predicts the number of pages or the time to read them.

Guide tokens use the existing unsigned 32-bit SCENE field. The top three bits identify the guide, bits 24 through 28 contain the one-based page number and the low 24 bits carry the serial.

| Native actor | High bits | Pages | Local handles |
|---|---|---|---|
| 54 | 101 | 9 | 505–513 |
| 79 | 110 | 7 | 515–521 |
| 63 | 111 | 3 | 524–526 |

Each speaker tracks guest progress independently. Clients in the native prompt process one locally observed button check at a time to reach the host's confirmed page. The bridge never moves a guest into range. Clients outside the trigger see the same vote prompt and read two or three lines from their own language table. A map reload, disconnected session or wipe clears pending local approvals.

Run `python -B -m campaign.check_guide CAPTURE` to check the installed PC guides and a recorded visit with native traces and `frames.jsonl`. It reports each recorded dialogue's page interval, subsequent movement edge and cage state changes. Use `python -B -m qa.guide_guests --verify CAPTURE` for two-client graphical recordings with per-seat caption and vote receipts.

Add `--require-guide 79` or `--require-guide 63` to reject a missing or unshared conversation. Add `--approach` to inspect actor 63's ten-unit trigger by seat and owner. This guide checks the native hero's ground report and positions its camera relative to that hero. Keep the primary hero nearby for the approach. A teammate entering the radius alone does not establish a native conversation.

Run `python -B -m campaign.check_learn_hub CAPTURE` to check the exit scripts and report native progress. Controller 73 waits for cage 64's flag 841 or, when it was already set, a nearby hero. It can choose controller 57, 67, 68 or 69. Their common scripted hero 55 clears flag 1133 on signal 98 and sets it on signal 99 before requesting MapMonde. A later visit with flag 1133 already set can use portal 83. The report distinguishes playback, an accepted exit and actual arrival on the next map. These checks do not change any flags or issue a map request.

Only controller 73's native revisit state 3 checks the range of all living seats. Its state 4 still waits for the cage. A movie controller entering playback before the primary hero locks can open a shared scene if the selector chose an ending, the same controller advanced through 1 to 6 to 4, and the hero entered reflex 14 in that same engine step. Add `--require-transfer` for a four-seat traversal to reject missing dialogue handoffs, unpaired exits or an absent first MapMonde frame.

The first rescue also has a recorded path without a hero reflex change. Cage 64 passes through 3, 7, 8 and 4 in one step and selector 73 leaves state 4 for 2 in that step. Controller 67 then transitions from 1 to 6 and from 6 to 4 on the next two steps. The host now opens the shared movie at the latter transition. It still needs an original controller leaving playback, a hero handoff or map teardown to clear the scene. The host leaves the map request and completion flags to the native script.

The dialogue in controller 67 waits for actor 70's held guide action. A unanimous Enter across the whole movie cannot satisfy that condition directly. The host checks the same scene token, relay approval and current audience when each newly armed prompt actually reads its button. It delivers the action once per prompt. Native scripts retain control over the camera, awards and exit. On the four-peer recording upper-scene-qbbcxu56 playback ended at wire tick 16814 and the grounded party saved both cage keys at 16826.

For the insufficient-progress revisit, the selector needs a fresh trip outside and back inside its ten-unit radius. A restored player already inside cannot retrigger it by standing still. A new owner cannot use a previous player's approach. The confirmed selector sequence can then open controller 69 with its own shared token. Dialogue actor 71 released naturally in testing and receives no forced guide action.

Run `python -B -m campaign.upper_scene_probe buildlogs/evidence/upper-scene-qbbcxu56 --record --revisit --limit 2100` to stage a private copy and repeat the approach. In upper-scene-phwit8rc P2 left at 17389, returned at 17413, playback started at 17416, and the scene cleared at 18090. The four players each voted on token 16828. The route had four Lums outstanding and did not open MapMonde. Use `python -B -m campaign.check_learn_hub buildlogs/evidence/upper-scene-phwit8rc` to distinguish playback from an exit.


### Successful branches and saved hub entry

The selector checks whether World field 43 equals zero. The first rescue can select 57 or 67. A fresh approach can select 68 or 69. The host tracks the same controller's 1 to 6 transition on the next step and 6 to 4 on the step after that. Controller 57 uses dialogue actor 58. Its held guide action shares the existing vote checks for 67 and 70. Controller 68 and dialogue actor 72 advance with the normal movie vote.

The following four-peer runs used **synthetic five-Lum checkpoints**. They exercise native success scripts, party controls and persisted transfers. Earning all five Lums through play remains a separate test.

| Private capture under `buildlogs/evidence` | Controller | Shared playback | Native exit | MapMonde arrival |
|---|---|---|---|---|
| `diagnostic-synthetic-upper-scene-p0m20h38` | 57 | 12082, token 11585 | 17645 | 17646 |
| `diagnostic-synthetic-upper-scene-l1jonvib` | 68 | 17416, token 16828 | 19463 | 19464 |

Both runs retained the movie token through the outgoing snapshot. The first MapMonde frame cleared it. Actor 55 issued ChangeMap at engine frames 7593 and 4168 respectively. Each run recorded 31 hub snapshots. The last outgoing frame omitted the World arrays, which the probe accepts only when all peers agree and the next frame is MapMonde.

Use `python -B -m campaign.check_learn_hub CAPTURE --require-save` to compare the accepted exit, four-peer frames, saved entry, both cage keys, completion flag 1133, Lum flags 1396 through 1400 and the five committed Lum awards. The checker reports `synthetic` for marked diagnostic inputs. The host leaves all grants and exits to the original game.

In the longer synthetic MapMonde restart `diagnostic-synthetic-hub-resume-kp1jwt85`, P2, P3 and P4 moved independently by 12.75 units each. P1 stayed still during all four directional inputs despite the host recording each one. The transfer test alone does not establish hub control for every player.

Run `python -B -m campaign.hub_resume_probe buildlogs/evidence/diagnostic-synthetic-upper-scene-l1jonvib --record directions` to repeat the directional check in a private copy. Replace `directions` with `action` for P1 A, Space and Ctrl each followed by Up, or `heading` for timed Up, Down and Up with a fixed heading. In the action capture `diagnostic-synthetic-hub-resume-yn4ufx_n`, actor 34 saw A at tick 301 but its equality condition failed. Actor 84 saw Space at 614 and dismissed itself. Camera actor 2 saw Ctrl at 938. P1 movement remained blocked in both this run and `diagnostic-synthetic-hub-resume-noekufqn` with a timed heading.

## Identifying script events

The host can recognize the shared cinematic controller without a map rule. A fixed `Gen_Cinematique` actor must enter playback through `OLD_THX` 6→4 or `THX_Spielberg` 5→4 while the main hero is in reflex 14 or is still in reflex 2 during a confirmed scripted entrance. The controller leaving playback or the main hero leaving reflex 14 releases the scene. The host also clears it on teardown. Dialogue actors, initialization alone and a hero taking damage cannot start a movie. Explicit scene rules retain their earlier start time and their own matching release.

The trace records these observations as `AUTO frame SCENE actor token` and `AUTO frame END_SCENE actor token`. The replay checker compares the token with every paired snapshot. A bounded capture ending during playback reports `native_open`. The next supervised engine seeds its token sequence from `OSO_TICK_BASE`. A vote still has to match the current map, scene, snapshot interval and voter identities.

The shared `Gen_ARG` controller `ARG_DebutDeMap` handles some scripted entrances. Its 4→2 transition opens a gate only while the hero is in reflex 2. The controller leaving behavior 2 or the hero returning to reflex 4 clears the gate. The host pauses respawn clocks and defers checkpoints while allowing living players to join. These sequences have no skip vote. The trace uses `ENTRY frame BEGIN actor` and `ENTRY frame END actor`.

`RETIRED frame actor family model maximum` records a known boss body with zero HP, a positive maximum and permanent deactivation in the engine's non-returning object kill path. Compare it with the earlier health and impact records for that actor. This can mark the removal of one phase. Neither AUTO nor RETIRED produces an encounter victory or finale.

Set `OSO_EVENT_TRACE` to a private trace filename for a host run. The AI hook records confirmed changes to the target actor's intelligence or reflex behavior. Each line contains `EDGE frame level actor family model reflex from to`. Compare the frame with the outer controller's script and confirm that the transition has a single meaning across repeat visits and after a wipe. Actor and behavior IDs are one-based. Zero means no previous behavior. Family and model are native indices. Reflex is 0 for intelligence and 1 for reflex.

Use `--watch ID` with an isolated diagnostic survey to inspect a fixed actor's interpreted AI. With `OSO_AI_WATCH` and the event trace enabled, the engine writes a separate `.trace.ai` file. Rows contain the level, native frame, one-based actor, native rule index, engine operation and result. Conditions record their original Boolean result. Function calls, procedures and meta-actions record -1 and do not expose their parameters. The observer also records map change procedures from other actors to identify the native caller. A procedure invocation does not prove a successful transfer. The observer never calls an operation twice. Keep probes focused because a busy script can generate many rows.

For related fixed actors, set `OSO_AI_WATCH=21,45,48` to record the barrel, rescue scene and controller in the same Bast_22 visit. The list accepts up to eight distinct IDs from 1 through 65536, separated by commas without spaces. An invalid list disables the observer. The extra comparisons for actor 14 require the single-ID setting.

The combat diagnostic accepts `--watch-pool` to set `OSO_AI_WATCH=pool` for one run. This mode records only actors in slots 0 through 1023, using one-based IDs 65537 through 66560. It also distinguishes direct MainActor keywords, linked actor references and variable, field and operator IDs. Match each sample to an allocation and its lifetime in `shot.log`. Pool slots can be reused.

Campaign hosts use `campaign/reviewed.rules` by default. Pass `--rules` to replace it with a separate trusted file. Use one whitespace-separated row per verified edge, in the form `level actor family model reflex from to event group`. A SCENE_TO_EXIT row also carries the observed destination after the group. Group is a positive integer shared by the start, phases and terminal event of one sequence. The host reads up to 256 rows on the first observed change. Duplicate keys, including case aliases, invalidate the file. Lines beginning with `#` are comments.

| Event | Host action |
|---|---|
| SCENE, END_SCENE | Open and close the scene token while preserving an enclosing encounter. |
| SCENE_TO_EXIT | Keep a full-map cinematic active through teardown. Replay verification requires the recorded natural exit to the same destination. |
| BOSS, SCRIPT | Start a new encounter when a living participant is available and no encounter is active. The rule file must include a matching terminal on the same level. |
| PHASE | Keep the current encounter token and log the matching phase if tracing is enabled. |
| END_BOSS, END_SCRIPT | Mark the matching type and group as ending. Hold its original party through any remaining scene or entrance. |
| GATHER | Use the target actor's current position as the regroup point. Verify an unobstructed arrival marker before enabling this edge. |
| FINALE | Commit completion after the matching terminal event, a closed scene and a surviving party on the published world tick. |

The bundled rules cover only the verified behaviors described in `EVENT_REVIEW.md`. The synthetic events in `test_director.c` exercise the adapter separately. Missing actors, engine freezes, HP changes and map teardown never count as a victory.

The two private group 9001 pursuit probes on Helic_30 and Rhop_10 are the only exceptions to the terminal pairing check. They intentionally hold the party through test shutdown. Neither probe belongs in the bundled rules.

The host processes a terminal after AI traversal and the life update. It keeps late arrivals in spectator mode until playback ends and an original fighter is active again with a world transform. A party pause, reconnect, engine freeze or in-game menu holds the terminal and any pending finale. A successful handback writes `RELEASE frame group token fighter_mask phase_count`. No release is written on a last-frame wipe. Independent replay checks require this record for every completed encounter and reject mismatched tokens, phase counts, repeated releases and releases during a scene.

Release clears the landing history. A grounded teammate in a lethal capture cannot supply a respawn position even when their HP remains positive. A death notification received just before a transport loss follows the reserved owner, so a reconnect cannot restore that player as a living fighter.

On Helic_30, actor 14's native type 52 contact uses a distance below eight units in behavior 5 or below three in behavior 6. The host checks a proposed landing against the guardian's current position in these two states. Other safe teammates remain eligible. If none qualify the spectator waits for a new safe placement. The check applies without an encounter rule and grants no victory. Run `python -B -m targeting.check_guardian` to verify the installed operands. The synthetic runtime fixture exercises both thresholds, a moving guardian and a delayed return. A live return at those thresholds remains unverified.

Run `python -B -m campaign.spectator_evidence FOLDER --seat 4 --require-release` on a fresh first visit. Use the actual spectator seat. The checker compares the original participants with the surviving fighter mask, then requires a later supported placement and 30 healthy snapshots including the placement tick. A wipe or interrupted encounter cannot certify the release.

### Helic_30 pursuit audit

Run `python -B -m campaign.guardian_progress FOLDER` on an isolated first visit recorded with actor 14 watched. The checker reads the native trace, AI calls, host world and optional combat log. It uses the host boundary to stop before the next visit. Add `--seat 2 --require-return` to check a P2 spectator against the matching life log. A diagnostic 9001 lock cannot establish a release.

The report keeps HP reactions separate from hits confirmed by the native bit 29 branch and a matching combat record. Repeated damage needs one guardian life and a continuous pool between hits. Party scaling before the first hit is allowed. The comparison with three, cell 1159, positive-HP removal, zero-HP retirement, controller bit 17 and a committed exit are separate observations. Review flags identify sequences worth checking against the native script. They never install a rule or grant victory.

`stopped_party` requires at least 60 final frames with two connected heroes at zero HP, unchanged positions and an unchanged active guardian, outside scenes or reconnect holds. This is a diagnostic threshold. Only a native WIPE boundary confirms a wipe. A natural EXIT is distinct from TEST_EXIT and from an in-visit placement. If a level ends before placement, check destination owners, health and controls independently.

## Reviewing coverage and completion

Keep one unedited trace per host visit. Run `python -B campaign/compile_events.py visit.log --expect LEVEL` to print its SHA-256, observed level, edge count and missing expected levels. Repeat `--expect` for every required map. A traced map does not prove that every encounter was observed.

After checking the native controller and frame against gameplay, annotate only verified edges in a separate ASCII file. Each row is `trace_SHA256 line_number EVENT group`. Use the one-based line number in the original file, including diagnostic lines in the count. Every occurrence of a mapped transition must have the same review. Include repeat visits and ordinary non-encounter play in the review set.

Run `python -B campaign/compile_events.py visit.log repeat.log --review reviewed.txt --rules approved.txt` to check ordering and create a fresh candidate rules file. Point `OSO_CAMPAIGN_RULES` at the output after checking the report. The compiler verifies trace identity and ordering. The reviewer establishes event meaning.

The report lists annotated terminal sequences under `reviewed_finales`. Only a matching native FINALE boundary in the same visit can add a sequence to `verified_finales`. A credits receipt follows a separate path. Use `python -B campaign/compile_events.py replay.trace --check-applied approved.txt --require-finale` on an independent replay to check the event tokens and native completion together.

A separate `FINALE` edge must follow a matching `END_BOSS` or `END_SCRIPT` group with no open scene. If both events occur in the same traversal, the host defers completion until the encounter releases. The host writes `campaign-complete.txt` as `tick level group` after the world snapshot and exits its bounded run. A wipe takes priority. No default level, menu transition, or missing actor implies victory.

## Credits dismissal

The supervisor recognizes a separate cross-engine ending path. The directive `# CREDITS end_10 1 staff_10` must accompany a matching reviewed `SCENE_TO_EXIT` row. A natural exit writes `exit-proof.txt` with the tick, source, target and active exit group. Ordinary natural exits have group zero. The supervisor validates this against the last paired host snapshot. A forced transfer sends no proof.

Only the immediately following engine can use `OSO_CREDITS_ENTRY`. During the confirmed credits movie a fresh unanimous decision sends Escape. The engine must actually accept a Menu request from the current level's World controller. The host records `CREDITS tick movie_actor token caller` and writes `credits-dismissed.txt`. A session started directly at the ending movie records a `DISMISS` boundary with group zero. An independently confirmed preceding natural transfer in that same campaign is required for `FINALE` and the matching completion marker. Loading the credits directly, an arbitrary Escape or a wipe cannot grant completion.

The compiler checks the credits receipt against the active movie and terminal tick. Its `--require-finale` check continues to require a separately reviewed AI finale. Only the supervisor can verify the preceding engine visits and campaign state.

The final trace row for a committed engine handoff is `BOUNDARY tick event map group`. The tick is the host world tick. EDGE rows instead use native simulation frames within a visit. EXIT records a native destination. TEST_EXIT identifies a transfer requested by the harness. WIPE names the current map and cancels all event credit for the visit. FINALE identifies the current map and the completed group. All other boundary groups are zero. The exit hook counts pending death notifications before the mode change can skip the life tick. If everyone died, the host signals a wipe immediately instead of waiting 90 ticks in a map that is unloading.
