# Native combat authority

Run the kit installer on a fresh checkout. Its combat step follows actor, world, targeting and scaling installation. It modifies the generated copies of `GAM/GameEng.c`, `GAM/Always.c`, `GAM/ia_dnm.c`, `AI/Procedur.c`, `AI/Cond.c`, `AI/Function.c`, `AI/Functio1.c`, `AI/Intell.c`, `AI/Operator.c` and `oso_targeting.h`. The online HP guards are enabled in builds with `RAYMAN2_REGRESS`.

## Shooter identity

Host targeting and damage ownership share the living-hero check in `targeting/oso_eligible.h`. A hero must occupy a participating seat, be active, have positive HP and have neither a pending nor a confirmed death. The camera hook also identifies terminal behaviors 22, 44 and 45 before the HP byte or death mask changes. Guest projectile checks use the assigned actor and the host death mask because local HP can still be initializing.

The engine may reuse a projectile's address before a delayed effect hits. The generated-object count and the GeneratedByMe test compare the parent allocation serial as well as its address. Damage follows the original shooter and seat lease captured at creation. A queued hit survives ordinary projectile retirement. A disconnect, spectator transition or death invalidates the shooter's outstanding hits, including when that hero later returns to the same seat.

Each fixed enemy has its own pending hit record. When its script consumes a collision and subtracts the matching real field from its own HP in that frame, the setter can credit the original shooter. Two recipients can consume an area hit in either order. Multiple reads, mixed writers or an unrelated scalar leave the damage uncredited. The offline authority fixture checks two recipients, two reused pool slots, delayed consumption, duplicate callbacks and replacement during a setter. A live multi-target fight remains to be verified.

Up to 64 HP operations may be pending together. Each receives a unique token that identifies the shooter, lease, target, world and frame. A callback for another actor or a previously completed operation leaves the current operation intact. At capacity, additional operations retain native damage without player credit. Roster loss invalidates pending credit even if the player immediately returns to the same seat with the same lease.

The campaign installer calls the combat retirement observer in `GAM/Objinit.c` after recording permanent removal. That observer cancels outstanding damage operations, collider reports and pending guardian falls for the departing actor. A temporary deactivation keeps its existing behavior. The observer never writes HP or increments the kill counter. The offline fixture exercises the guardian's third subtraction down to 6 HP followed by a permanent departure while another attack is pending.

A returning player's fresh self-effect cannot mix new fields into an expired collider report at the same priority. The old report must first be consumed or replaced. Higher priority contacts and ordinary native hazards retain the engine's handling. The authority test checks both a reserved seat and a changed lease.

The host resolves the linked hero for launch direction, inherited velocity and origin on a direct player projectile's first AI tick. A projectile whose pool slot has already run may begin on the tick after allocation. Only its first linked RelativeVector can open that delayed launch window. In behavior 1 the initial activity test (DSG 9), charge timer read and reset (DSG 19) and CountGeneratedObjects use the verified shooter. Later steering and child effects keep their native references.

On the PC `Alw_Projectile_` script, flight behavior 2 reads the shooter's own temporary DSG 99 to decide whether to test for a purple Lum. The game still sets that value from story progress and hero state. Attach behavior 4 and swing behavior 3 use the shooter's engine object for linked hero actions, movement and variables. A lost seat lease retires the active tether. A fixed `BNT_grappinable` Lum uses the verified projectile's shooter for reflex 1 DSG 59 and reflex 2 DSG 9. The host checks the native priority 10 contact, projectile serial and lease. When concurrent contacts on one Lum leave the single native tether reference ambiguous, that reference stays empty.

An active Lum outside P1's view can continue its normal AI polling while P2, P3 or P4 attaches or swings. The host preserves the native AI vetoes, polling cadence and visibility check for mechanics. After an observed swing, reflex 2 has up to six engine ticks to see a normal release. Expired ownership, a different hero or lease, and projectile slot reuse cancel that allowance. The Lum cannot use a retired projectile as a tether.

Each Lum can hold a second collider message while occupied. When reflex 1 next checks it, the host rejects a known grapple report if every matching tether has gone. This prevents a second activation after both players have left. The host tracks up to 64 pending Lums independently of the shooter. Mixed reports with unknown writers and reports beyond that limit keep native behavior. Run `python -B qa/grapple_pair.py` for the Learn_40 paired route with synthetic ability progress.

During play the interpreter evaluates the original AI arguments, then checks the setter before changing HP. Connected clients skip Set, Add, Sub and Restore-to-Init writes for heroes and recognized static enemies. Replication writes through the native standard-game setters separately. The host blocks direct damage from another hero and damage to heroes from tracked player projectiles. A character can still execute its own native health script. Both scripted removal procedures reject unconfirmed client kills of living tracked enemies and heroes. The host rejects cross-player removal and maximum-HP reductions. Clients initially allow native hero maximum initialization and upgrades. A paired MAXHP or EXTRA sample transfers control of that maximum to the host. Expression forms of AddAndGet and SubAndGet return the unchanged value on a veto. Maximum subtraction can clamp current HP, so it uses the damage observer too. A Lum healing expression follows its verified pickup recipient.

A validated host position marks a recognized regular enemy as host controlled for the current engine frame and the next three. Replaying a packet cannot extend this interval. A missing or stale update restores normal client reactions. A team pause retains a previously matched pose until updates resume. Native animation, particles and sector processing remain enabled. Scripted bosses and alarm controllers keep their own reactions.

The host appends the facing of living fixed combat actors after the real platforms in the existing PLATFORM companion. Enemy rows have six axes values and no rider field. The host includes only identities in the paired WORLD. Both sides skip cutscenes, uninitialized pools and transforms with scale or shear. Applying the orientation leaves the guest's boss AI and targeting decisions separate. Only the server chooses the actual target and resolves damage.

For a native guest trial, set separate OSO_ENEMY_LOG and OSO_FACING_LOG paths per guest. Run `python -B -m combat.facing host.world.log --guest p1.enemy p1.facing --guest p2.enemy p2.facing` for one visit. It checks every recorded axis against the host companion and requires at least 20 shared ticks with a turn and matching position, identity and HP.

Outside an encounter lock, the guardians on Water_20 (native personal ID 22) and Helic_30 (ID 13) accept host position updates and nearest-player spatial queries. Their scripts keep the original MainActor reference. Clark in Morb_20 (ID 15) has the same spatial permissions. The spider in Plum_20 (ID 72) receives host positions and can pursue the nearest living participant in free play. Jano in Vulca_20 (ID 40) uses nearest-player spatial targeting only during attack behaviors 2 and 7. Waypoint and travel rules retain native targeting. Rhop_10 (ID 19) retains native targeting through its 10/0 intro. Its 24/24 pool can first scale when the game initializes a positive maximum. This change does not establish a boss lock, terminal phase or scripted victory. The additional piranha models observed on Whale_05, Whale_10 and Ski_10 accept movement and targeting while retaining their local reactions. The school controller and map-screen pirate are outside the combat allowlist.

The host counts ready seats from the same atomic roster as its actor update. Standalone probes without OSO_PLAYERS retain party.txt. The native HP limit is 255. When multiple party sizes produce that same limit, the next adjustment still uses the fraction from the last observed damage or heal.

The Always allocator records the generator and its seat lease before native initialization. Allocation, release, disconnect and level teardown invalidate stale ownership. The allocator, both native custom bit procedures and the damage hook remember a confirmed projectile bit for that allocation. This includes effects whose script sets and clears the bit between allocation and impact. Restoring initial HP now checks the actual saved value, so a delayed effect cannot restore a defeated enemy through an initialization call. Impact scripts can clear the bit before delayed damage. The native slot, generator, creator, seat and lease must still match. A stale effect cannot change HP and a player projectile cannot revive a defeated enemy to score another kill. When a projectile creates another projectile, the child inherits the verified seat and lease at allocation. Recycling the parent does not transfer ownership to the replacement. Child effects with their own damage scripts keep this verified ancestry even without a projectile flag. Ordinary helpers with no verified projectile ancestor get no indirect credit. The table covers 1,024 slots. Unverifiable out-of-range projectile writes to tracked targets are rejected. The engine retains its original collision and projectile behavior.

During an active boss encounter, the six exact identities above reuse the nearest eligible hero selection used by ordinary pirates. This applies to the scoped MainActor expression and spatial queries only. Cinematics and scripted locks preserve native behavior. A guest removal of a recognized HP enemy requires an accepted zero-HP host record. The separate WORLD tombstone can still remove it. For exact bosses with verified script-initialized pools, a living active host record can wake a matching inactive guest actor. The guest checks the native hierarchy, animation frame, sector, tombstone and previous accepted health before calling the native activation routine. OSO_BOSS_APPLY_LOG reports activation or the rejection reason with local flags and health. The wake-up cannot open a fight or force a phase.

## Indirect impact reports

When an enemy reads a verified damage value, the host keeps the original shooter's identity with that value until the HP operation finishes. Another hit on the same enemy can queue or be consumed during that interval without taking the first shooter's credit. The setter checks the original lease and current eligibility again. The offline fixture exercises both orderings with two one-point attacks and one defeat credited to P2.

The native AI can send a priority, type, vectors and real values to a target before its script calls HitByCollider. For exact replicated enemies, the host checks the writer against the living encounter participants and rejects stale projectile ownership. The original engine still selects the highest priority and consumes it once. When a single player's report reaches the target script, the host checks the seat lease and current eligibility again. This catches a disconnect, death or spectator reassignment between the two events. If different authors share the same priority, the resulting mixed report keeps its native behavior. Client-side player reports are suppressed only while a fresh host pose controls a regular proxy's local AI.

Set OSO_IMPACT_LOG to a separate file for each process. The optional record format is shown below.

`IMPACT <map> <frame> <actor-id> <family-index> <model-index> <WRITE|READ|OPERAND|GWRITE|GREAD|SWRITE|SREAD|SIGHT|CWRITE|CREAD|FALL|DROP> <priority> <owner> <accepted>`

In Learn_10, CWRITE tracks the two cages independently on actors 78 and 64. The host can identify a living shooter before the cage reads its collider for up to four frames after a priority 10 projectile write. Mixed writers, lost seats and stale reports cannot supply a shooter. CREAD records the native read and clears the pending contact. Neither event certifies a broken cage or a team reward.

In Helic_30, FALL records a verified shooter when actor 16 or 17 consumes a shot in behavior 2 within six ticks of its report. DROP records the same owner if that object then sets bit 29 on guardian 14 during behavior 3 within 60 ticks. The guardian has two ticks to read that bit. A self-subtraction of 13 in the frame of the read can carry the shooter's credit once. The host checks the seat lease and eligibility throughout. The original projectile can retire or its slot can be reused. Neither event changes the guardian's HP, targeting or encounter state. The authority test covers successive falls from opposite sides, ownership changes and invalid event sequences.

GWRITE identifies a verified priority 10 contact with a grapple Lum. GREAD records the last writer on that collider and whether the native hit condition succeeded. SWRITE, SREAD and SIGHT refer to the separate switch policy.

An owner of 0 means no verified player or mixed authorship. A negative owner identifies an expired effect at write time. The actor ID is one-based. Accepted reports can drive local reactions without changing HP. An OPERAND record requires a verified player report to supply the scalar value used by a self-subtraction. Regular enemies with the OSO_PROXY_AI permission accept both direct hero writers and verified projectiles. Bosses retain their projectile and script-specific rules. Both the SubHitPoints procedure and SubAndGetHitPoints expression can do this. The nested argument evaluation must read exactly one matching real field, from the same actor and collider, at the same tick, for a current owner lease. The host reads back native real slot 0 or 1 after the write. The later value must match that readback and the subtraction amount, subject to the verified Clark multiplier. Nested subtraction, mixed writers, repeated reads and stale reports cannot assign indirect credit. Only an observed HP decrease can count as damage. No collider message starts an encounter or demonstrates victory. Up to 256 simultaneous target reports can be checked again at consumption. If the table fills, writes still require valid ownership.

### Distinguishing direct and generated damage

The P2 combat probe sets `OSO_SOURCE_LOG` to `source.log` in its evidence directory. Run `python -B -m combat.hit_sources CAPTURE` to audit a folder, or pass several folders to group results by map, actor, family and seat. Add `--require direct` or `--require generated` to fail when the requested source has no matching loss.

`SOURCE <map> <frame> <actor-id> <family-index> <model-index> <seat> <lease> <cause> <priority> <before> <after>`

The host writes a row only after a verified scalar operation reduces HP. Cause 1 identifies a direct hero collider writer. Cause 2 identifies a verified player-generated effect, including a projectile descendant. Ordinary HP procedures without a collider operand, guardian falls and Rhop's fixed amounts do not generate these rows. The reader requires matching OPERAND and COMBAT events, skips ambiguous frames and checks any matching kill against the owner, lease, life and cause. Older captures without SOURCE keep the per-hit cause unknown. Their KILL records still identify the cause of the defeat. The paired peer checks remain in `qa/p2_combat_live.py`.

Direct scalar credit is limited to fixed regular enemies with host-controlled AI. The current allowlist includes the following exact family and model pairs.

| Family | Models |
| --- | --- |
| araignee | ARG_Araignee except the Plum_20 boss |
| crab | MIC_Krab |
| piranha | MIC_PiranhaSaut |
| pirate_sbire | FRH_sbire_gnak, MIC_SbireNinja, ARG_SimpleSbire |

Eligibility alone does not establish that a hero writes a damage field on a given route. A Water_10 crab can react to a hit without losing HP.

Run `python -B -m combat.check_hero_colliders` to inspect the installed PC hero's 46 behaviors, 16 reflexes and 65 macros. All 14 SetColliderReal sites are inside macros. Neither these sites nor the macro calls in that script have an explicit cross-actor operator. The direct path is covered by a synthetic four-seat fixture. The on-disk check does not establish whether an externally invoked script can produce such a message.

The two-peer `python -B qa/p2_combat_live.py --defeat` recording in `buildlogs/evidence/p2-combat-3c7mjfkn` matched nine generated P2 hits on GLob_30 spider 16. The HP pool fell from 9/9 to 0/9, with one P2 defeat at tick 1940. Both peers agreed through tick 2800. No direct scalar hit occurred in that run.

## Boss probes

- Run `python -B qa/campaign_live.py --boss` for Clark or `--guardian` for the fire guardian on Helic_30. Adding `--four` checks the four-player tier. These routes compare health and position on common host ticks. The guardian route also checks the initial 0/0 interval, movement and actual targeting reads.
- Run `python -B qa/campaign_live.py --rhop` for an uninterrupted Rhop_10 movie and a post-movie check of the actual 36/36 pool. With `--four` this requires 60/60. The validator requires shared motion during the full-tier samples. Intro movement cannot qualify. This route does not synthesize a boss lock.
- Run `python -B qa/campaign_live.py --guardian --test-lock` to check the full boss targeting scope. Run `python -B qa/campaign_live.py --late-boss` for two idle diagnostic peers and a third joining after the lock. The late peer sends movement while all three streams are checked for zero spectator HP, no countdown and an unchanged two-player boss pool.
- The lock probes use the observed Helic_30 actor 14 transition on channel 0 from state 1 to 2, first recorded near frame 727 after HP initialization. This is a temporary QA rule only. An encounter end and victory have not been verified. No terminal transition is synthesized. The test shuts down its private session.

## Player two combat probe

Run `python -B qa/p2_combat_live.py` for a private Water_10 host with two loopback peers. P1 stays idle while P2 steers toward crab 86 and presses Space repeatedly. Use `--stationary` to omit steering. The `--guardian` route tests Helic_30 actor 14 following the normal opening. Use `--spider-close` to approach the spider on GLob_30 before jumping and attacking. Use `--pirate` for Water_10 actor 24. This route waits for its real descent before approaching and attacking. The original `--spider` route remains available as a longer-range comparison. The probe never forces a position, combat event, encounter or HP value. Its pass condition requires an active native P2 Space binding, an observed P2-owned HP decrease and the same before/after health at an unchanged tier on both peer streams. Collider messages and pooled allocations alone are insufficient.

Run `python -B qa/p2_combat_live.py --reaction` to test the Water_10 crab's response independently of HP. This check requires a verified P2 report consumed at the exact native 2→3 behavior change on actor 86, followed by its matching 3→2 return. The probe checks the identity and living HP on both network peers at both edges. A qualifying reaction awards no defeat or damage credit.

OSO_INCOMING_LOG identifies scripts writing collider data to heroes. The host blocks verified teammate projectile reports and effects belonging to expired player leases. Ordinary interaction messages and unowned environment reports keep native behavior. OSO_HURT_LOG records actual same-frame HP decreases by guarded native setters, including the actor executing the setter. A hero script can lower its own HP in response to an external event. The two logs stay separate because matching timestamps alone cannot assign damage ownership.

The optional OSO_SHOT_LOG records the native allocation history for a single host process. The probe writes it to shot.log. Each ALLOC receives a new serial even when the pool slot is reused. A MARK identifies a projectile classified after allocation. EXPIRE records the previous seat lease and RELEASE closes the slot. Ownership 0 denotes an unverified source. No raw object addresses are recorded.

`SHOT <map> <frame> <action> <slot> <serial> <parent-serial> <owner> <lease> <projectile> <family> <model>`

## Clark in Morb_20

Run `python -B -m combat.check_clark` from the kit root to inspect the local PC script and compare the recorded full-health tiers in `qa/scale-results.json`. Actor 16 starts with 30 HP. The recorded maxima for two, three and four participants are 45, 60 and 75 HP.

Behavior 5 asks whether the original hero intersects Clark's first body zone. During active host combat, that query follows the hero selected for the reaction. A positive native result keeps the knockback vector, type 5 and real value 3 together on the same seat. This override only recognizes the priority 100 sequence. Other scripts retain their own contact rules.

Behavior 9 checks a native hit, the 2000 ms timer and type zero. Its self-subtraction multiplies integer field zero by five. The host can attribute that operation when a single priority 10 projectile report proves the field and the actual subtraction matches exactly. Fractional inputs, conflicting writers and byte overflow leave the operation uncredited. The engine still decides when to take damage. The native zero-HP branch sets slot 1160 and bits 16 and 17. A separate rule can return to behavior 2.

The linked fixture exercises a four-player sequence of fifteen five-point subtractions with rotating owners and one final credit. A live test must still verify guest contact, ownership on actual HP changes, script completion and the party's arrival after a native exit. The recorded health tiers alone establish none of those events.

## Rhop in both arenas

`python -B -m combat.check_rhop` reads the installed PC map, verifies actor 20 and walks all 25 intelligence behaviors and four reflexes. All MainActor uses found there belong to contact blocks. Each reads position twice, then sends a type and two real values. Six of these blocks also check the original hero's distance along X.

The host selects one living participant for the whole reaction in behaviors 2, 3, 13, 14, 16, 17 and 19. The linked distance check uses that participant as the query origin. The 10/0 intro, scenes, other behaviors and the later vehicle sequence retain native targeting. The observed startup is behavior 20 to 17 at 24/24 HP.

Five branches subtract two and increment a hit counter. When the counter exceeds two, a branch can enter 24 and later switch to 6. Behavior 6 sets 18 HP and a maximum of 24. With four participants the fixture reaches 54/60 before the reset, then 45/60 after scaling. The intermediate assignment of 18 HP updates the observer without recording a spurious 36-point hit. Neither the counter nor the phase change awards credit or ends the visit. The second arena and final exit still need a native capture.

The native type setter, collider consumption and HP subtraction must agree on Rhop's identity and behavior. Only a single living player's generated projectile with priority 10 and a type write at most four frames old can establish ownership. Behaviors 2, 4, 13, 18 and 19 use type 1 for two points. In the second arena, behavior 15 with reflex 4 consumes a contact for one point. Behavior 9 subtracts two during a fall without a shooter. A `SHELL` impact record reports the operand check. Verify the actual HP decrease and seat separately in `COMBAT`.

The second arena depends on the native vehicle and script state. Once behavior 6 sets 18 HP the host keeps the last usable checkpoint. This protection follows the loaded World through player deaths or replacements. Teardown, a different World, a frame rewind or a map change removes it. A reload cannot restore the middle of the vehicle sequence from HP alone.

The PC map contains two zero-HP branches to behavior 12. Actor 20 activates the ending controller 55. The final change request comes from actor 61 and targets End_10. Use `python -B -m combat.rhop_progress --require-departure FOLDER` for one isolated visit with a complete WORLD stream and AI logs covering actors 20 and 61. The report checks the actual phase reset, final HP delta, controller and flash transitions, native change request and EXIT boundary. A separately recorded release needs a matched non-diagnostic encounter token. A departure alone cannot prove party arrival, completion of the campaign or the credits.

The two historical captures `survey-zpq0qkb1` and `survey-9e6wlqfp` reach behavior 17 at frame 5012 and remain in arena one. Neither satisfies the departure check.

## Host diagnostics

Use fresh output paths per simulation. Set `OSO_COMBAT_LOG` for HP decreases and `OSO_KILL_LOG` for credited defeats. Both are optional append-only text outputs.

`COMBAT <map> <frame> <actor-id> <family> <life> <before> <after> <damage> <defeated> <owner>`

`KILL <map> <frame> <actor-id> <life> <owner> <lease> <cause> <sequence> <lease-total>`

Owner 0 means unconfirmed. Seats 1 through 4 receive credit only for a verified native HP decrease. Cause 1 identifies a direct actor and 2 a projectile creator. A positive-to-zero transition produces one defeat per observed life. Healing updates the baseline and a zero-to-positive transition begins a new life. A party-size change uses the stored HP fraction and resets the observer baseline without counting the adjustment as a hit.

The host exposes `uint64_t oso_combat_kills(unsigned seat)` for the current native seat lease. A new lease begins at zero. The native counter advances even when no log is open. Each credited defeat has a process-wide sequence number and a cumulative total for the lease. Use a fresh log for each engine process.

From the kit root run `python -B combat/kill_counter.py PATH_TO_KILL_LOG` or call `read_counts(path)` from that module. The reader groups totals by seat and native lease, ignores replayed rows and a partial final write, and rejects conflicting sequence numbers. A later record for the same lease recovers its cumulative count after a missed write. The log cannot recover an unwritten final event.

Tracking covers 256 fixed map actors using the targeting families and scaling allowlist. Dynamic targets, delayed self-damage with no verified generator, and damage outside these interpreter calls can remain uncredited. A cached collision alone does not establish who caused an HP change. The logs do not award campaign currency or replicate a scoreboard. A live engine trace is still required to establish which enemy scripts use these paths.

## Tests

From the kit root, build and run each binary with assertions enabled.

```sh
python -B -m unittest combat.test_kill_counter combat.test_hooks combat.test_rhop_progress qa.test_enemy_sync qa.test_p2_combat_live
cc -std=c99 -Wall -Wextra combat/test_combat.c -o test_combat
cc -std=c99 -Wall -Wextra -Iscaling combat/test_authority.c -o test_authority
cc -std=c99 -Wall -Wextra scaling/test_scaling.c -o test_scaling
cc -std=c99 -Wall -Wextra targeting/test_targeting.c -lm -o test_targeting
cc -std=c99 -Wall -Wextra targeting/test_targeting_four.c -o test_targeting_four
```

The four-seat direct collision fixture checks both real slots, changing writers, stale leases, invalid fields, mismatched priority, changed values, spectator exclusion, duplicate callbacks and a boss rejection. It does not show which routes produce direct hero messages during live play.

The authority test substitutes synthetic engine objects for the native pool, actors and standard-game records while invoking the same hook implementations as the installer.
