# Reviewing native campaign events

Use separate capture and validation directories outside the disposable game sandbox. Run commands from the patch kit root. The C fixtures use synthetic actors. The rules in `reviewed.rules` come from native traces identified in `reviewed.labels`. Each label refers to an immutable SHA-256 digest and physical trace line. Identical repeat captures are represented once.

## Reviewed native behavior

The rule-free playback check was replayed against all 8,000 paired ticks of four fresh, 2,000-frame captures. Helic_30, Learn_10 and Rodeo_10 opened at native playback on frames 3, 3 and 2. They closed at the same frames as the earlier reviewed rules. Staff_10 opened on frame 2 and remained in credits through the end of the sample. Four separate 120-frame controls on Bast_20, Mine_10, Ski_10 and GLob_20 produced no automatic movie. Several controllers on those maps initialized without entering playback.

Four more levels exercised the shared controller alongside the bundled rules. Their playback controllers and hero handoffs agreed across an initial capture and a replay with 23,133 paired ticks. Jail_10 ran from frame 3 to 6255, Jail_20 from 3 to 5214, Batam_10 from 4 to 3278 and Seat_10 from 3 to 1355. Jail_10 transferred naturally to jail_20 and Batam_10 to chase_10. The controller on Helic_10 stayed in playback during a separate 12,000-frame sample. Another actor's 4→2 transition at frame 10 did not establish a handoff.

The scripted entrance controller began and released in repeated 1,200-frame samples on Bast_10, Bast_20, Earth_20, Earth_30, Mine_10, Nave_15, Nave_20 and Whale_10. On Bast_20, scripted movement lasted from frame 9 to 300 and overlapped a movie from 243 to 612. On Whale_10, the hero returned to reflex 7. The controller ended the entrance on frame 435 without requiring the ordinary reflex 4.

| Map | Evidence and scope |
| --- | --- |
| Bast_09 | Two fresh engines observed actor 19 switch from 1 to 6 at frame 1, immediately followed by 6 to 4. No player-control handoff occurred before natural transfers into bast_10 at host tick 951. Independent replay matched all 891 cinematic ticks and the same exit. |
| End_10 | Two captures showed native controller 12 switching from 1 to 5, followed by 5 to 4, with no return to player control before a natural exit to staff_10 at host tick 4723. An independent replay published the scene token for all 4,663 paired ticks and reached the same exit. This establishes a full-map cinematic only. |
| Helic_30 | Two captures showed controller 30 opening at frame 1. Its 4 to 2 transition at frame 631 coincided with the hero leaving the initial reflex state and regaining gameplay AI. Camera behavior changed on the following frame. The independent replay matched 630 cinematic ticks and 2,970 subsequent ticks with the token cleared. |
| Learn_10 | Controller 49 opened at frame 1 and returned to behavior 2 on frame 1488. Two runs showed the same hero AI handoff on that frame and a camera transition one frame later. Independent replay matched 1,487 cinematic ticks out of 1,701 paired ticks. |
| Rodeo_10 | Controller 32 opened at frame 1 and handed off on frame 1328. In both captures the hero resumed its gameplay behavior and the camera changed by the following frame. Independent replay matched 1,327 cinematic ticks out of 1,700 paired ticks. |

Staff_10 remained in credits through 18,000 frames with Enter held on frames 3600–3604. Neither loading that map nor observing its controller loop proves campaign completion. The native `GAM_PC_fn_bExitEventOrEndOfGame` function checks an exit signal or process shutdown, so it cannot serve as a victory signal. Two Batam_20 probes recorded no verified end of scene or natural exit in 7,200 frames each. A sampled movie can be identified while its outcome remains unknown.

An isolated Escape probe revealed the normal credits return. On Staff_10, World controller 15 (`Levelstaff_10`) checks `eCond_JustPressedBut` in rule 1. Escape at frame 120 or 3600 yielded a true result and `eProc_ChangeMap` on frame 122 or 3602 respectively. The next map was Menu at diagnostic world tick 183 or 3663. Movie controller 17 stopped running its interpreted operations at 2736 in the longer capture. Its behavior never changed out of playback. This explains why waiting for its next behavior change alone cannot identify dismissal.

To reproduce the raw input check, run `python -B qa/coverage.py --isolated --levels Staff_10 --frames 4800 --watch 15 --press ESC --press-at 3600`. These isolated probes demonstrate the native request. They provide no earned campaign proof.

## Capture and label

1. Start the campaign host with `--trace-dir captures` or use the raw probe below. The campaign host loads bundled rules by default. Keep the corresponding host logs and a recording with the map name and frame timing. Repeat relevant encounters on a second visit, including variations such as a skipped cinematic or a wipe.
2. After capture stops, run `python -B campaign/compile_events.py captures --worksheet review.csv`. The scanner reads only top-level files ending in `.trace` when given a directory. Individual files are also accepted. Use `--expect LEVEL` once for each expected map. A visit with no native edges remains untraced.
3. Filter the worksheet by map, visit and frame. Rows show rare transitions first within each visit. Sort by line to inspect chronological order. The actor ID includes the native one-based offset. Channel zero is intelligence and channel one is reflex. Match the exact transition to the recording. Compare nearby events with repeated visits and ordinary gameplay. A rare transition alone is insufficient evidence.
4. Fill only the event and group cells for confirmed transitions. Use the same event and positive numeric group for every occurrence of the same seven-field edge. Leave both cells empty to ignore an edge. Sorting is safe. Preserve the digest, physical line number and remaining cells. Save as comma-separated UTF-8. Never edit a trace after generating the worksheet.
5. Compile with `python -B campaign/compile_events.py captures --labels review.csv --rules reviewed.txt`. Add `--require-finale` for a full ending review. The output path must be new.

| Event | Required evidence |
| --- | --- |
| BOSS or SCRIPT | The encounter actually begins. Use a distinct group for each encounter. |
| PHASE | The same encounter continues into another phase. Reuse its group. |
| END_BOSS or END_SCRIPT | The matching encounter completes. A wipe or map unload does not establish completion. |
| SCENE and END_SCENE | The original cinematic starts and hands control back. Match the same scene group. |
| SCENE_TO_EXIT | A full-map cinematic continues through a natural exit. The compiler extracts the destination from the native EXIT record and rejects forced transfers or a missing exit. |
| GATHER | A verified host transition identifies the regroup actor. A queued regroup still needs a placement check. |
| FINALE | A separate transition after the matching encounter ends and all scenes close. Confirm the campaign ending independently. |

## Check an independent run

Start another host with `--rules reviewed.txt --trace-dir validation`. Replay all reviewed paths and include ordinary visits to detect unintended triggers. Then run `python -B campaign/compile_events.py validation --check-applied reviewed.txt --require-finale`. Omit the final option when testing a limited group of maps.

The checker compares each observed edge against the compiled rules, validates applied tokens across phases, scenes and the finale, and requires every rule to execute on a visit without a wipe. The host writes VISIT boundaries when a map starts. Each visit closes independently. A WIPE boundary cancels even a simultaneous finale dispatch. An applied finale requires a matching FINALE boundary. APPLIED and PHASE records can corroborate an execution but cannot create a rule. Verify the cast, terrain safety, boss outcome and saved campaign state in the game as well.

## Focused diagnostic runs

Run `python -B qa/coverage.py --levels Astro_00 Astro_10 Ball` to repeat the forced in-process sweep across the previously hanging transition. The full survey uses the same order. Any failed engine exit still fails the stage, including when a later batch successfully samples the missing maps.

For longer idle captures, run `python -B qa/coverage.py --levels Helic_30 --frames 3600`. Add `--isolated` to run a fresh engine for each level when investigating natural exits. The standard multi-level sweep changes maps on a timer. Use `--entry` with the three or five values after the tick in a recorded transition to reproduce a particular arrival. The diagnostic writes a private survey folder and preserves the full survey summary. The folder contains native traces, the event worksheet, actor observations, the requested levels and engine exit status.

Repeat with `--rules reviewed.txt` after reviewing the controller behavior. The probe compares scene tokens against every paired STATE and WORLD tick on each visit. Run the independent `--check-applied` command as well to catch missing or unexercised rules. Idle captures cannot establish behavior that requires a particular input route or save state.

## Return portals

The host recognizes a fixed `pastille` actor with the shared `YAM_PastilleVer` model label when it enters idle behavior 7 or 2. In those behaviors the portal measures range to each living seat. Its contact check in behavior 2 measures distance between transformed bounding-sphere centers. The native script still applies its own timer, conditions and threshold. Once the portal leaves the idle behaviors the original hero handles the animation and camera, and the game chooses the destination. The hub's `YAM_Pastille` actors use a different model.

Run `python -B qa/p2_combat_live.py --portal` for the two-peer GLob_30 test. P1 stays idle while P2 walks and jumps toward actor 42. A pass requires the watched `PORTAL_CENTER_SEAT 2` result, a successful native comparison and controller activation, a natural transfer to Mapmonde and matching arrival samples on both peers. A `PORTAL_RANGE_SEAT 2` entry alone is insufficient. In the combat probe P1 was pushed into the portal by a hit after P2 came within range. The center check correctly selected P1 in that case.

The dedicated two-peer run selected P2 at tick 258 with both heroes at 12 HP. The controller entered its closing behavior at 427, requested the transfer at 490 and started Mapmonde at 491. The peers matched on all 490 source samples and 860 destination samples. The same model label appeared on 24 surveyed maps. Only GLob_30 has this original two-peer transfer evidence.

## Voting and native skip behavior

After all connected, ready seats vote, the host sends a single Enter press for an ordinary movie or Escape for a verified credits handoff. The native adapter checks the level, scene token, decision tick, current seat mask and identities. The engine retains control over the outcome. A vote cannot manufacture a terminal event or bypass a mandatory script.

Run `python -B qa/skip_live.py` after rebuilding. This starts a private host on End_10, connects two loopback diagnostic clients and checks that a duplicate vote and a wrong scene token cannot end the scene. The test requires the native transfer to Staff_10 only after both clients vote, and verifies that the receiving engine clears the old scene. For an isolated input probe, `--press ENTER` on a single diagnostic level drives the raw keyboard script directly. In those probes Enter shortened End_10, while Helic_30 retained its original frame 631 handoff.

Use `python -B qa/skip_live.py --four` to hold three valid votes until the final participant agrees. Both variants require identical scene tokens and map names on all 400 consecutive world ticks. Votes concern cutscenes only. A normal map change proceeds immediately on the first accepted request. Further requests in that AI step cannot replace its destination, and a simultaneous full-party wipe still takes priority.

The two- and four-peer runs each recorded the final valid vote and native Enter at tick 210, the exit at tick 211 and the first Staff_10 snapshot at tick 212. These are simulation ticks. The receiving engine takes additional wall-clock time to load. Enter did not create a campaign completion record.

The extended four-peer test started directly at End_10, then dismissed Staff_10 with a second vote. Credits used token 212. The earlier token 1 was ignored. The last voter agreed on tick 331, and the World controller returned to Menu on tick 332. The host emitted a DISMISS boundary and no completion. This exercises the unearned path. An actual campaign route through the previous level is still needed for a live earned completion.

Run the compiler fixtures with `python -B -m unittest discover -s campaign -p test_compile_events.py`.
