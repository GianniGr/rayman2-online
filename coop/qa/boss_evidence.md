# Native boss evidence

These are local observations from isolated host visits. The checks do not install encounter rules or grant rewards. A diagnostic encounter lock exercises spectator and target policy separately.

## Recheck activation offline

Run from the kit root with the original capture folders in place.

```powershell
python -B -m unittest qa.test_boss_evidence qa.test_p2_combat_live
python -B qa/boss_evidence.py buildlogs/evidence/survey-zpq0qkb1 buildlogs/evidence/survey-9e6wlqfp buildlogs/evidence/survey-ol37_yqn buildlogs/evidence/p2-combat-_z4n58eo
```

| Map and fixed actor | Observed handoff | First native HP pool | Start of pursuit |
|---|---:|---|---|
| Rhop_10, 20 | 5007 | 24/24 at 5012 | 20 to 17 at 5012 |
| Helic_30, 14 | 631 | 30/30 at 725 | 1 to 2 at 727 |

Both Rhop runs agree through activation. Even the 11,000-frame capture has no damage, retirement or final exit. In the two-peer Helic capture the native pool changes to 45/45 at 726 after scaling. The offline report gives the initial native maximum. A changed maximum alone cannot establish damage. The activation check requires the boss itself to have been watched. A capture watching the falling object lacks those setup calls.

## Guardian contact probe

Run `python -B qa/p2_combat_live.py --guardian-track` on a fresh diagnostic build. This opt-in route sends ordinary input from both seats. Only P2 fires. It watches actor 17 on the opposite side of the loop. The result includes the closest observed guardian distance to the recorded ceiling anchor, the falling actor's behavior changes and any first-visit boundary. A wipe starts a new native frame sequence and cannot supply missing proof for the first visit.

The supplied level scripts for actors 16 and 17 point to guardian 14. They distinguish being struck from striking the guardian. The contact check requires the watched actor's positive collider test and transition from 2 to 3, then the native horizontal distance test below six units, a custom-bit write and transition from 3 to 5. It also checks matching peer samples, P2 fire and guardian proximity. The report keeps this as `object_contact` even if damage is missing.

The short route passes only if the guardian changes behavior on that frame or the next and both peers see 13 HP lost on consecutive ticks. The maximum must stay constant and the guardian must remain alive. The same subtraction must appear once in the native combat log. The host recorded owner 0 on these drops, so the report awards no personal damage or kill credit.

For the extended route use `python -B qa/p2_combat_live.py --guardian-loop`. This watches guardian 14 by default and requires two distinct matched hits in the same visit and life. The report records both falling objects' behavior edges. The optional `--watch 16` or `--watch 17` selects that object's AI calls instead. When watching 14, a two-tick delay qualifies only if the last custom-bit check on the contact tick was false, the guardian had no AI calls and unchanged HP on the intervening tick, and its next turn took the positive bit branch and subtracted HP.

Recheck existing recordings without launching the game or modifying the evidence. The first command passes. The second reports the guardian's native AI calls. The third returns exit code 1 because only one hit was observed before the wipe.

```powershell
python -B qa/p2_combat_live.py --guardian-track --offline buildlogs/evidence/p2-combat-voul8398
python -B qa/boss_evidence.py buildlogs/evidence/p2-combat-72gl7jf_ buildlogs/evidence/p2-combat-fu35btdu buildlogs/evidence/p2-combat-23h02k22
python -B qa/p2_combat_live.py --guardian-loop --offline buildlogs/evidence/p2-combat-72gl7jf_
```

| Capture under buildlogs/evidence | Observation |
|---|---|
| p2-combat-4oejki0y | Actor 16 registered a hit at 824 and fell. The guardian was already 21 units away. The object missed and changed from 3 to 6 at 861. |
| p2-combat-mxgy5o36 | Both players ran the pursuit loop and fell near X 24, Y −95. Party wipe at 1255. |
| p2-combat-7b285a4g | P2 cleared the first gap. P1 took projectile damage before the jump. P2 reached the second gap near X 42, Y −84. Party wipe at 1521. |
| p2-combat-nvsm_fie | P1 dodged the first attacks but took another projectile hit at 1108 before landing. P2's second turn carried it back toward the near edge. Party wipe at 1611. |
| p2-combat-oy6xdw67 | Down and Right together increased P2's Y velocity in flight. P1 took projectile damage at 1104. Both missed the first landing. Party wipe at 1347. |
| p2-combat-3qwdnmqw | Both seats cleared the hazards. At 2023 the guardian passed 0.006 units from the anchor in XY. P2's first projectile launched about 92 degrees off target during a turn. Actor 17 remained in behavior 2 throughout all 2,200 frames. |
| p2-combat-f1u7leum | Actor 17 fell at 1944 and missed, changing from 3 to 6 at 1981. |
| p2-combat-voul8398 | Actor 17 fell at 1956 and made contact at 1976. Guardian 14 changed from 2 to 5 at 1977, with 45 to 32 HP on both peers. World controller 13 changed from 4 to 5 at 1986. The guardian resumed pursuit at 2185 with 32 HP. |
| p2-combat-1wvi3cj0 | P1 hit the inner corner of the eastern bend and died at 1669. The guardian changed from 2 to 6 at 1757. No object fell. |
| p2-combat-72gl7jf_ | Actor 17 made contact at 1991. Guardian 14 took the positive bit branch and lost 13 HP at 1993. World controller 13 changed from 4 to 5 at 1996. The guardian returned from 5 to 3 at 2169. The party wiped at 2853. |
| p2-combat-fu35btdu | Actor 17 made contact at 1988, the guardian lost 13 HP at 1989 and controller 13 changed from 4 to 5 at 1996. The guardian returned from 5 to 3 at 2175. P2 cleared the next gap and fell at the following one. The party wiped at 2865. |
| p2-combat-23h02k22 | The guardian checked its own mask 268435456 at 1989, lost 13 HP and compared 1 with 3. That comparison returned false. Both seats cleared the next two gaps with independent jumps and fell at the bend near X -25. The party wiped at 3428. |
| p2-combat-x8740t_f | A separate run repeated the positive bit 29 check, loss of 13 HP and comparison of 1 with 3 at 1989. P2 bounced on the spring again and missed the northern landing. The party wiped at 3089. |
| p2-combat-p9gxp9k_ | The first trace records a wipe at 2469 before either object fell. Recording was interrupted on restart. The two-peer file is missing, so this partial run cannot be scored offline. |
| p2-combat-yx2nnc17 | Actor 17 made contact at 1988, the guardian lost 13 HP at 1989, and both seats crossed the three northern gaps by 2760. Two fireballs hit P1 at 2803. P1 reached zero HP at 2804. At 3021 the guardian chose P2 but moved toward P1. No second object fell. |
| p2-combat-cgkmgk8u | The first drop again reduced the guardian's HP at 1989. P1 fell at the second northern gap and reached zero HP at 2512. P2 missed the next landing. The party wiped at 3308. |
| p2-combat-p3civ32m | Actor 17 struck at 1987. The guardian's bit check was false on 1987, it skipped 1988, then lost 13 HP at 1989. Controller 13 changed from 4 to 5 at 1996. Both seats cleared the second northern gap. A fireball killed P1 at 2540. P2 missed the third landing and the party wiped at 3135. |
| p2-combat-eodnxd32 | P1 alone lost the held input for one frame at 1026 and fell on the first crossing. The guardian caught P2 at 1442. The first visit ended in a wipe at 1635, before the new P1 dodge. Both falling objects remained armed. This run failed and did not test the dodge. |
| p2-combat-ma3gm8_x | The P1 dodge preserved 6 HP at 1820. Actor 17 struck at 1978, guardian HP fell from 45 to 32 at 1979 and controller 13 changed from 4 to 5 at 1986. P1 took two fireball contacts at 2233 and fell at 2330. The guardian caught P2 and the party wiped at 3192. No second object fell. |
| p2-combat-mxijisot | Actor 17 struck at 1981. The next guardian turn at 1983 reduced HP from 45 to 32. Controller 13 advanced at 1986 and the guardian resumed pursuit at 2155. P1 jumped as soon as the landing animation ended. A fireball at 2238 interrupted the crossing. P1 fell at 2334 and the party wiped at 3130. All 210 asymmetric input frames matched the requested controls. |

### Northern crossing and next attempt

The extended probe reads each player's ground press and health from the received frames. It starts reacting to individual frame arrivals at 2150, after the eastern shot. In `cgkmgk8u` P1 started gliding 21 ticks after takeoff at Z -51.34 and fell short near X -10.42. In `p3civ32m` P1 jumped at 2382 and P2 at 2424. Both started gliding 29 ticks after their own takeoff at Z -50.44. The landing animations began at 2501 and 2543 respectively.

The next obstacle is keeping P1 moving. With P1 down in `p3civ32m`, P2 held Down and Jump through the third gap. P2's heading changed from 211 degrees at 2678 to 358 degrees at 2690, about 14 horizontal units from the stationary P1. P2 turned back near (-28.6,-5.3) and hit the floor hazard at 2756. In `yx2nnc17` the same reversal happened on level ground near (-52,-28) after P1 fell farther along the route. These observations do not establish the cause of the steering change.

In `ma3gm8_x` P1 jumped at 1780 near (50.2,-27.5) and cleared the pair of fireballs at 1819 through 1821. After the spring, P1 landed near X 18.3 at 2209. The next jump started at X 16.3 at 2229, only four ticks before the next pair of fireballs connected.

In `mxijisot` the loop observed each seat's animation separately. P1 finished landing clip 124 at 2229, received the next jump at 2231 and still took a fireball seven ticks later. P1 held Jump through reaction 127 and descent 8. At 2292 the hero touched solid ground at X 14.74, then ran off the lip at 2315 without a fresh press. The next attempt releases Jump during the reaction and requests another press on the fifth ground sample. Verify that clip 80 starts before X 11.5. If both players reach the western bend, compare heading and separation around X -52 before changing direction. Only a second matched drop with uninterrupted guardian health and actor life can pass this probe.

### First crossing input failure

In `eodnxd32`, replaying the recorded poses through the controller requests Down and Jump (mask 18) on both seats from 1008 through 1028. Both peers and host KEYS show 18 on both seats from 1011 through 1025. At 1026 they show 0 for P1 and 18 for P2. Ownership remained 1 and 2, both players were alive and the scene flag was clear. This was the only disagreement between seats from 636 through 1075.

| Tick | Observed effect |
|---|---|
| 1027 | P1 resumed mask 18. The press started glide clip 21 at Z -52.1. P2 continued ascending. |
| 1033 and 1039 | Both players released Jump and pressed it again. The press closed P1's glide with clip 23 and opened P2's glide at Z -50.5. |
| 1075 through 1179 | P1 reached Z -56.42, entered clip 143 at 1076 and recorded DEATH at 1179. |
| 1429 through 1545 | The guardian entered behavior 6, wrote both colliders to P2 at 1442 and P2 recorded DEATH at 1545. |

The cause of the one-frame zero is unresolved. The route has no intended P1 release at 1026. This capture used untimed INPUTX, recorded no send or relay sequence history and reported zero SAMPLES throughout the interval. The first zero came 15 ticks after the held mask began. That matches the native age limit only if no intervening renewal was read. The sender normally refreshes every 50 ms. The mailbox reader also returns zero immediately on a failed open or malformed record. These data cannot distinguish a sender zero, a missing renewal, relay expiry or a failed read.

### Rechecking asymmetric inputs

On a diagnostic build with the input logger, run `python -B qa/p2_combat_live.py --guardian-loop --input-audit`. To review an existing audited capture, repeat the same command with `--offline` and the printed evidence directory. The opt-in audit retains the same INPUTX transport, movement decisions and two-hit criterion. The host can report the actual mailbox sequence it read without switching the clients to timed commands.

| File in the evidence directory | What it establishes |
|---|---|
| `send.input.log` | Each seat's sequence, requested mask, controller source tick, latest individual peer tick and timestamps before sending and after drain. The sender buffers these rows in memory. |
| `relay.input.log` | The accepted sequence, owner generation and mask, then each successful mailbox commit and its reason. Several received updates can precede one commit. A release marked EXPIRED is the 350 ms relay timeout. |
| `native.input.log` | Each actual read, including the raw sequence, age, status and error. The final poll for a seat before each FRAME is compared with host KEYS and both peer snapshots. An EXPIRED read at age 15 differs from a final OPEN, IO or INVALID failure. A successful reopen after a sharing violation retains the final read status and contributes separately to `recovered_open_by_seat`. |
| `input-audit.json` | The capture identity, SHA-256 digests, counts and detailed asymmetric events. Replay verifies the identity before interpreting the logs. |

Send, relay and native timestamps use the same monotonic performance counter in nanoseconds. Send and relay totals cover the recording. The input comparison uses the first visit and requires both seats to be alive and owned, the scene flag clear and the peers in agreement. A one-frame disagreement between identical shared masks is flagged even if the command really requested zero. A last published command supplies context for an unsuccessful open, which has no readable sequence. Missing diagnostic records cannot establish a successful poll.

Recheck the first audited run with `python -B qa/p2_combat_live.py --guardian-loop --input-audit --offline buildlogs/evidence/p2-combat-ma3gm8_x`. The command returns 1 because only one hit was verified. The recording contains 2,226 send attempts. Two final attempts at tick 3600 were marked UNSENT. Replay counts 2,224 confirmed sends, 2,224 relay receipts and 2,224 commits. The original summary counted the two unsent attempts in its send total. Its untimed relay tick column was zero, so sequence, owner and monotonic timestamps tie the records together.

Both seats had no poll at the scene handoff on tick 631. At 848, P1 successfully reopened the mailbox and read sequence 285, mask 2, about 2.69 ms after its commit. Both peers and host agreed. All 216 asymmetric frames in the eligible interval reflected different requested controls. No isolated discrepancy was observed. This run cannot establish the cause of the earlier uninstrumented zero in `eodnxd32`.

## Guardian pursuit and capture

The guardian's transition from behavior 2 to 6 starts a close pursuit. It can happen while both players are alive. The target log alone cannot prove which player the guardian followed or caught. Three separate probes use the same ordinary movement inputs and watch actor 14.

| Probe | Required observations |
|---|---|
| `--guardian-catch` | Both peers agree with the host for the eight steps starting at the first 2 to 6 transition. Each step targets P2 and follows the level script's velocity of four times the displacement at 60 Hz. The error for P2 must be below 0.003 units and that for P1 above 0.05. |
| `--guardian-catch-damage` | The motion check passes. The guardian's distance test succeeds inside three units, and its type 52 and vector writes reach P2 alone. A matching P2 health subtraction must occur on contact with a native HURT record and agreement on both peers. |
| `--guardian-catch-death` | The motion and contact checks pass. P2 issues the corresponding self-write and enters clip 143. All 49 animation frames play over 103 ticks with uninterrupted targeting, matching guardian writes and no competing hit. The host then records P2's death. Both peers show the same loss of P2 health on the following tick and the host sets the P2 life mask. P1's health stays constant. |

For an offline comparison, run the following from the kit root. The first two are negative controls. The last three verify independent captures.

```powershell
python -B qa/p2_combat_live.py --guardian-catch --offline buildlogs/evidence/p2-combat-61w9wpcs
python -B qa/p2_combat_live.py --guardian-catch-death --offline buildlogs/evidence/p2-combat-tep3g1r3
python -B qa/p2_combat_live.py --guardian-catch-death --offline buildlogs/evidence/p2-combat-h2qkbr13
python -B qa/p2_combat_live.py --guardian-catch-death --offline buildlogs/evidence/p2-combat-2vuhj3e7
python -B qa/p2_combat_live.py --guardian-catch-death --offline buildlogs/evidence/p2-combat-nm9zr34n
```

In `61w9wpcs` and `tep3g1r3` the pursuit began at tick 901 with P1 at 9 HP and P2 at 12. The earlier capture followed P1 within 0.000093 units. The second followed P2 within 0.000107 units, but both collider writes went to P1 at 916. P1 lost three HP there.

In `h2qkbr13` and `2vuhj3e7` both writes reached P2 at 924. The immediate damage check remains negative. P2 retained 12 HP through the capture, the host recorded DEATH at 1027, and both peers reported P1 at 9 HP and P2 at zero at 1028. The fresh `nm9zr34n` run repeated the sequence eight ticks earlier, with contact at 916, DEATH at 1019 and peer confirmation at 1020. Later contact with P1 is a separate attack. Neither player death proves guardian defeat or an encounter exit.

## What would establish release

The local PC script for World actor 13 points to guardian 14 at object address `0x7e51834`. At file offset `0x640c7`, behavior 4 checks the guardian's custom bit 29 before moving to 5. This matches the first hit in the captures above. At `0x64143`, behavior 5 checks whether the guardian object is invalid, then writes 4 to the controller's variable 0 and enables its own custom bit 17. This branch contains no further behavior transition. A live run must establish whether that branch executes after a genuine victory and when control returns. The first 4 to 5 transition cannot safely release or complete a boss encounter.

The watched guardian checked its own custom bit 29, subtracted 13 HP and compared 1 with 3 on the first successful drop in the instrumented run. Static inspection suggests a counter advances on each hit and the third contact triggers a terminal branch. The subsequent script appears to write the shared progress array at one-based index 1159, corresponding to CELLS word 36 mask 64, then request its own removal. The equivalent candidate masks for Water_20 and Clark are 32 and 128. These are hypotheses for capture review. No completion rule follows from static inspection.

The first successful drops left zero-based CELLS word 36 mask 64 clear. Word 35 mask 64 was already set at 632, including on misses. The AI watch records the guardian's own tested mask and small integer equality operands when available. They are separate from the shared progress array.

Reproduce the terminal sequence with the guardian watched, including the shared bit changing from clear to set, control returning to the party or a native destination request, and the persisted state on re-entry. Compare against a miss, a party wipe and a visit starting with the bit already set. A scripted disappearance, forced transfer, timer, or a pre-existing bit cannot by itself prove a new win.
