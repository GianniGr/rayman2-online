# Server enemy targeting

Run `targeting/install.py <checkout>` after the world, menu and life patches on a fresh checkout. The installer patches the ordinary character reaction in `GAM/GameEng.c` and the MainActor keyword in `AI/Keyword.c`. It also patches the distance, angle and position queries in `AI/Function.c` for pirates and reviewed spatial-only bosses.

Only the regression server with an active OSO_DIR, one to four available actors and gameplay mode selects targets. Clients, menus and unrelated actors retain the existing reaction and collectible dispatch. The integrated combat installer selects actors by exact family, model and, for bosses, map and personal ID in scaling/oso_scale_types.h. Generic projectiles remain unclassified because the same family contains player shots.

The server checks current health, transforms, disabled flags, the death mask and deaths pending in the current step. The nearest eligible hero by squared 3D distance wins, with ties going to the lowest occupied seat. If all are invalid the enemy skips its reaction. The script lookup is scoped to the current enemy, and nested reactions restore their caller. Directly stored references, collision ownership and the global main character remain unchanged.

The combat installer also covers a direct `MainActor.Position` field read in a spatial-only reaction. The native Helic_30 guardian uses this field to turn in behaviors 2 through 5 and to steer in behavior 6. Its distance function and the position read use the same selected hero. Assignments and other fields retain their existing handling.

On Helic_30 actor 14, behaviors 5 and 6 send a type 52 contact followed by vector 0 to the hero within range. In spatial-only mode this pair uses the same living hero selected for the distance test. Only direct MainActor procedures with literal priority 255 qualify. The vector requires the preceding type in the same reaction. The engine still evaluates the payload and handles priority, collision and health.

## Jano in Vulca_20

The host redirects two spatial queries on actor 41. Behavior 7 reads an angle to the linked hero, checks the 13-degree threshold and turns. Behavior 2 saves a linked position in DSG 11 before using the X and Y coordinates to orient a generated object. Each reaction selects its nearest living participant. The native script still controls the action, object creation, scale and transitions. The selector leaves the original hero reference in place for all waypoint and travel checks, including during a boss lock.

Run `python -B -m targeting.check_jano` to validate the installed map, including the initial 0/0 HP fields. A positive maximum and zero current HP exclude the boss. The authority fixture checks all 24 behaviors both in free play and under a boss lock. The four-seat fixture checks selection after player deaths and with a closer spectator. The 1,350-frame idle host recording in `buildlogs/evidence/jano-target-3bauw63z` did not activate Jano. The attack sequence and outcome still need a live route.

## Whale piranhas

On Whale_05 actor 24 and Whale_10 actors 20 and 21, the piranha used to test P1's state, angle and range while delivering contact to the nearest living teammate. The host now uses the same selected hero for the behavior 2 distance check against the actor in DSG 0, the reflex 1 state mask 8, range and angle, and the original MainActor contact block. The contact block still checks the 1.5-unit center distance and writes its native priority 10 vector, type 0 and real value 3. Other references, school controllers, guests and scripted sequences keep their previous behavior.

Run `python -B -m targeting.check_whale` to verify all three objects on the installed PC maps. The on-disk model name is MIC_PiranhaGobeBulle. The engine's 15-character label is MIC_PiranhaGobe. The four-seat fixture checks selection across deaths and spectator exclusion, plus the end of the reaction scope.

The Whale_10 native host recorded three P2 reactions in `buildlogs/evidence/whale-target-ndeudls_` without a placement. In `whale-target-5h32mhal`, the item probe positioned P2 near actor 20 on frame 20. Both piranhas then selected P2 for 33 reactions each. Each reaction had one MainActor read and one additional spatial or state read. All 3,300 targeting rows across the two runs passed the nearest-player check. P2's self-authored HP loss on frame 322 of the placement run does not establish a bite.

Run `python -B -m targeting.whale_live` for two loopback peers using ordinary inputs. P1 stays idle while P2 joins after tick 20, swims forward and turns diagonally. Add `--at-start` to require P2 on tick 1. Add `--swim-only` to check the native swimming flag, handoff, peer agreement and both enemies' P2 lookups without requiring contact.

Recheck the recorded encounter with `python -B -m targeting.whale_live --capture buildlogs/evidence/whale-swim-lmwt1utj`. P2 joined on tick 23. Both peers agreed on 1,078 samples. Each piranha made 302 reactions with both linked and MainActor reads for P2 from tick 490 onward. On tick 1003 actor 20 made four MainActor reads and delivered three priority 10 collider writes to P2. On the next tick P2's native script reduced HP from 12 to 9, with P1 at 12. This route used no diagnostic placement.

Both v36 captures switched P2 to swim clip 50 at tick 436 and used clip 51 at tick 500. In both, actor 20 delivered three contacts to P2, then both peers and the host reported a change from 12 to 9 HP for P2 while P1 stayed at 12. The audit requires an unchanged P2 lease and matches the actor in the hero's contact reset with the actor in HURT on the same tick. The opening can rebuild a swimmer in a new slot.

| Capture under `buildlogs/evidence` | First P2 tick | Matching samples | P2 reactions by 20 and 21 | Contact → hurt | Hero ID |
| --- | ---: | ---: | --- | --- | ---: |
| `whale-swim-o42ox6on` | 1 | 1,100 | 300 and 301 | 997 → 998 | 65538 |
| `whale-swim-px13_wc_` | 22 | 1,079 | 301 and 302 | 1001 → 1002 | 65537 |

Whale_05 starts on land. In the separate v36 capture `buildlogs/evidence/whale05-swim-tnyhww8l`, P2 joined on tick 1 and used ordinary controls to enter water at tick 944. The host recorded 603 swimming ticks. The peers agreed on all 1,540 common samples. Actor 24 selected P2 from tick 708 through 1600 as the nearer hero. The closest approach was 57.25 units, outside the 45-unit range check. The script made no covered lookups and neither hero lost HP. The underwater opening handoff remains specific to the Whale_10 recordings above.

Two further Whale_05 routes used ordinary movement and dive controls. Actor 24 remained stationary at WORLD flags 14 on both routes. It made no covered lookups and sent no collider events to either player, even at close range. The captures establish nearest-player selection only.

- In `whale05-dive-6u34wq3e`, P1 stayed ashore. P2 entered the water near X 42.53 and Y −236.42, then used Z (mask 512) to descend to the piranha's depth. Across 1,890 matching samples P2 spent 551 within 45 units and 491 within 35 units. The closest approach was 3.16 units. Both players finished at 12 HP.
- In `whale05-pair-eylgrkp_`, P1 was already swimming when P2 crossed Z −24.24 near X 25.52 and Y −236.30. P2 fell to Z −75, then moved on foot. The host never set P2's swim flag in 2,200 ticks. Both peers agreed on 2,140 samples, including 1,146 with P2 within 1.5 units of actor 24. P1's own script recorded a change from 12 to 9 HP at tick 1907. P1 reached zero at tick 2012 while P2 retained 12 HP. The routes differ in both entry position and party movement. The cause of the missed swim transition remains unresolved.

## Plum_20 spider

The host can select a target for boss 73 during free play when the spider is active, has a valid positive HP pool and is in one of its nine intelligence behaviors. The spider uses the selected hero for MainActor reads throughout that reaction. The native contact check, real field 0, type 5, direction and knockback vector therefore follow the same hero. A separate hit on the spider uses the projectile writer for damage attribution. Cinematics and scripted locks keep their previous behavior.

Run `python -B -m combat.check_plum_spider` to verify that actors 30 and 73 share their script on the local PC map. The check walks nine behaviors, two reflexes and three macros. The four-seat fixture checks selection after a death and spectator exclusion. The authority fixture checks a released P3 projectile and the spider's self-subtraction. The previous idle survey did not reach an active boss. Live pursuit, contact and clearance still need a route.

## Water_10 opening pool

The kit installs `targeting.water_school` after the combat hooks. The opening piranha school (actor 41, family 25, model 34) normally tests one linked hero, freezes the camera and replaces its water level with a repeating timer. The adapter keeps the school's native comparison and polling interval. The campaign host checks each living participant in the school's sector against that threshold. A qualifying hero receives the original priority 10, type 50 and real field 0 value 2. Existing higher priorities take precedence.

Each affected hero keeps its own native death animation. Movement pauses only for the matching hero and seat lease. Behavior 15 subtracts the actual damage. The host skips the two shared power updates in that reaction and the two camera assignments and final camera macro in behavior 22. A client suppresses this school's single-player trigger and receives authoritative life updates. This covers the opening pool only. Actor 73 and other schools keep their original scripts.

At 1 or 2 HP, the hit leaves zero HP before the sequence of clips 140, 142, 141 and 143. This takes roughly 260 ticks, so the reaction has a 360-tick limit. Other hits keep the 240-tick limit. At the end of clip 143, the verified lethal reaction uses the native PlayerIsDead command in the terminal macro, bypassing the single-player checkpoint reset and camera behaviors 44 and 45. The guard checks the optional gamepad vibration instructions that the loader inserts into the rule and macro. A LOW_HP row records the engine tick, seat and starting HP when that command is selected.

If a new hero is allocated while P1 is in this reaction, the host checks for the copied behavior 22 and reflex 1 before that hero's first step. It resets the new hero's private script variables and waits for the normal safe-respawn checks to find a valid landing beside a survivor. The survivor supplies a position only. The LIFE log records WATER_JOIN WAIT at allocation and READY after successful placement. A fresh entrant gets maximum HP. A returning living player keeps the HP saved for that owner. A previously dead player keeps the existing respawn timer.

The installer reads only kit and checkout source files. To check the local PC script signatures separately, run `python -B -m targeting.water_trial`. Use `python -B qa/water_hazard.py <evidence-folder> --trial` for a recorded paired route. The LIFE log records SCHOOL events per seat. HIT indicates a queued native report, CAMERA indicates camera isolation, and CLEAR follows a confirmed death. TIMEOUT indicates a reaction that failed to complete within its expected window.

## Verification

Run `python -B -m targeting.check_guardian` to check the local PC script operands. For a live behavior 6 reaction on Helic_30 actor 14, expect scope 2 with two spatial reads and zero redirected MainActor keywords. Check the guardian's position against the living hero over time as well. With actor 14 watched, the AI trace records accepted priority 255 writes as `COLLIDER_TYPE 52` and `COLLIDER_VECTOR 0`. Verify the recipient separately in the INCOMING log. A collider report alone cannot establish an HP change.

Run `python -B -m targeting.guardian_route --observed <capture>` to inspect both peer recordings, native behavior changes and combat records offline. The report lists the southern jump, northern pause and landing, observed damage and credited drops separately. Each credited drop requires a matching FALL and DROP in impact.log plus the same owner in combat.log. Earlier recordings without those events can still demonstrate damage.

Only `python -B -m targeting.guardian_route --trial` launches a new two-peer session. The controller releases and presses P1's jump again on the southern bend. After the eastern hit, it briefly stops P1 on the northern landing strip if P2 and the pursuer are still far behind. P2 keeps the original steering and fire controls until the western shot. The audited probe requires two distinct native HP losses on one guardian life in the same visit.

Add `--extended` for a 5,400-frame trial. Both seats try to glide clear of the second spring. The controller waits for the western HP change before aiming for the eastern anchor again. The standard two-hit result stays in results.json. The extended command additionally prints a separate replay report and returns success only for three verified P2 drops in eastern, western and eastern order on one guardian life, with HP changing from 45 to 32 to 19 to 6. This is a damage test. A scripted fight ending or campaign release needs independent evidence.

Use `python -B -m targeting.guardian_route --trial --extended --require-exit` for a 6,600-frame run. P1 jumps over the western fireball lane. P2 waits at the spring lip and retries if it starts walking away before launch. The controller releases the attack inputs at 6 HP. The extended recording saves destination samples in guardian-arrivals.json when the peers see Poloc_30 or Mapmonde.

Recheck a finished recording with `python -B -m targeting.guardian_route --observed --require-exit <capture>`. A successful party_transfer requires three credited hits, the observed positive-HP departure, the controller's bit 17, one native change-map request, an EXIT boundary and a fresh matching destination visit. Both original seat owners must remain alive through the first destination frame. The recheck compares both peer samples with the host's destination pool and positions. Earlier captures without arrival samples can demonstrate damage but cannot pass this transfer test.

The PC map check follows actor 27's brain to the cinematic rule that requests Poloc_30 on signal 99. A transfer to that map requires actor 27's request and the first World actor 11, LevelPoloc_30, on both peers and the host. A Mapmonde transfer still needs its own native request and World actor 12, LevelMapmonde. Finding the rule in the supplied level data does not establish that the cinematic ran.

Capture r2awrafy showed the three P2-credited falls at ticks 1969, 3239 and 4969. The last left 6/45 HP. The script ran 25 transparency updates, then SetBooleanInArray and KillPerso at 5017. WORLD flags changed from 46 to 43 and remained deactivated through the controller's bit 17 at 5026. The audit accepts this complete sequence even without a REMOVED record. This proves scripted departure. Neither hero died by tick 6600, but both stood on the upper rim and no map exit was recorded. Post-fight steering now tries the central shaft and the lower cinematic's location.

### Guardian departure above zero HP

The local PC map check in `targeting.check_guardian` verifies the same counter test in behaviors 2, 3 and 4. After the bit 29 check, the guardian subtracts 13 HP from itself and increments DSG 12. Counts 1 and 2 select recovery behavior 5. Count 3 selects behavior 7 even when the scaled pool still contains 6 HP. Its transparency counter starts at 250 and drops by 10 per update. At zero, rule 4 ends with a boolean array write at index 1159 and a call to remove the guardian itself. This read-only script check establishes the branch conditions. Use the recording to establish what ran.

| Question | Required evidence |
| --- | --- |
| Did P2 cause the damage? | `credited_drops` matches the same shooter across FALL, DROP and the guardian's recorded HP loss. |
| Did the guardian enter its final behavior? | `scripted_ending.third_branch` requires the three observed comparisons against 3, the same living HP pool, bit 29 and a final transition to behavior 7. |
| Did it leave with positive HP? | `scripted_ending.positive_hp_removal` also requires 25 distinct transparency updates, the ordered rule 4 array write and removal call, and a single matching REMOVED record before the visit ends. Earlier removal calls can target temporary objects. |
| Was a kill awarded? | A normal HP defeat requires a fall to zero, a matching KILL event and a counter increment for the same seat lease. A scripted removal at 6 HP awards no HP defeat. |
| Did the party leave or regroup? | Run `python -B -m campaign.guardian_progress <capture>` to check the controller, native boundary and release events. For a spectator return, use `--seat 2 --require-return` with a recorded spectator in that seat. |

An already-set progress bit, a wipe or a later visit cannot supply missing departure evidence. The two-peer steering trial records play through normal controller inputs and leaves the campaign rules unchanged.

The PC map check follows actor 13's intelligence table to behavior 5. Its single rule tests whether guardian 14 is invalid. If so, it writes 4 to DSG 0 and sets its own bit 17, the engine's NoAI flag. The rule contains no map request. The exit check therefore records which actor actually made the request.

The hero's behavior 15 reads the contact type and resets its own vector. This accounts for a separate self-authored INCOMING row. Its HP subtraction uses the collider's real field 0, which the guardian's contact pair leaves untouched. A type 52 catch can therefore start the death action with HP remaining. Behavior 22 waits for the action to end before calling the native death procedure. Match the LIFE mask and both peers' HP after the action, even when there is no immediate HURT event.

Set `OSO_TARGET_LOG` to a new file path before launching the server. Each eligible reaction appends one line.

```text
TARGET <map> <frame> <actor-id> <family> <slot> <P1-distance-squared> <P2-distance-squared> <P3-distance-squared> <P4-distance-squared> <lookups> <scope> <MainActor-reads>
```

A distance of -1 indicates an unavailable hero. Slot 0 means no hero is available. The campaign checks use all four distances to audit every target choice. A change counts only between reads by the same actor on the same map. The lookup count includes MainActor reads and spatial queries. Scope 0 indicates no target, 1 selects an ordinary enemy target, 2 permits spatial queries only, and 3 uses the same actor-scoped targeting as ordinary pirates for a living boss during an active boss lock. The last field counts direct MainActor reads. Cutscenes and scripted locks bypass boss targeting. Late spectators cannot contribute to target selection, hostile HP writes or the party size used by scaling. A zero means the script did not use a covered lookup during this reaction. A selection alone cannot demonstrate aggro, hit delivery or damage.

Run `python -B qa/sync_live.py target` against the refreshed native server. The Water_10 probe checks choices against distances and traces retargeting on death. Run `python -B qa/sync_live.py route` for the scripted approach to the pirate. The standalone test_targeting.c exercises the two-seat actor table, nested reactions, read counters, missing transforms, invalid distances and a recycled pointer. The standalone test_targeting_four.c exercises a sparse roster, invalid and inactive targets, death, disconnect, replacement and distance ties.
