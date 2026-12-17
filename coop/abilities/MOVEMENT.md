# Host movement checks

## Prison exit to Learn_10

From the kit root, run `python -B -m abilities.jail_route --definitions buildlogs/evidence/story-xo3gm29t`. It reads the two recognized local PC level files into memory and checks the trace. That recording ended after four independent movement trials. Actor 15 released the opening at map tick 5214, wire tick 5334. The grille was still closed.

1. Try P1 first. Wait for the opening to end, let the party settle for 35 frames, then aim toward the small grille north of the spawn. P1 started near (711.15, 133.24, 455.48). Forward moved P1 toward (710.43, 134.90, 455.46) in the recorded trial. The grille is at (710.86, 139.61, 456.99). A first input recipe to test is 10 frames of up, 16 of up and Space, then up into the opening. The masks are 1, 33 and 1. This is a proposed route. Check actor 28 for a 2 to 3 transition before assuming the shot opened anything. A hit from a type-0 collider is the script condition.
2. Use the ordered pipe markers 25, 26, 24, 27, 29, 31, 32 and 33 to judge the descent. The definitions check prints each initial position. The pipe turns west, then northwest and finally north. The marker count does not establish a collection requirement. Watch the actual position and camera as the hero begins sliding.
3. Aim for (393.22, 321.30, 275.93) near the end. Actor 18 checks the original hero's distance to this waypoint every fourth update. Its own initial position lies outside the six-unit trigger radius. Verify actor 18's scene, then a native exit and all clients arriving at Learn_10. Check a fresh campaign before using a resumed entry, since World bit 1090 can alter the playback branch. Repeat with a remote player first to test the separate question of who can trigger the finale.

Use `python -B -m abilities.jail_route --require-exit DIRECTORY` to require the opening, grille, pipe handoff and boundary in order. Verify the destination scene, saved revision and independent movement separately against the session logs.

## Early joins

Run `python -B qa/intro_live.py` from the kit on Windows with a rebuilt host. The default levels are Learn_10, Rodeo_10 and Water_10. Each runs in a separate private campaign. P1 starts alone. P2 through P4 join after host ticks 18, 36 and 54. The probe tests each seat in turn while the others release their controls. The default control windows start at tick 1520 on Learn_10, 1360 on Rodeo_10 and 240 elsewhere. The first two maps must show the same active opening scene on all four joins and its release by the control window.

Use `--level Learn_10:1540 --level Rodeo_10:1400` to choose levels and different handoff ticks. Use `--join-ticks 10 20 30 --handoff 1600` to change the default schedule. A handoff is the chosen tick to begin measuring control. It does not mark a verified cinematic boundary.

Each `buildlogs/evidence/intro-*/intro.json` includes the first observed seat ownership ticks, hero and clone clips at entry, and each movement trial. The check compares all four peers with the host's input, ownership, life and scene records. Clone trials also require matching physical input entries in the native MOVE1 log. A direction blocked by geometry is retried on the other axes. Abrupt warps, movement dominated by other players and gravity alone do not count.

## Special moves

The following Windows checks use the rebuilt regression host and disposable campaigns. Run them from the kit root and inspect `buildlogs/evidence/ability-*/ability.json`.

* `python -B qa/ability_live.py` compares a single grounded jump against a second airborne press of A in Morb_20. P2 and P4 receive the second press first, then P3, while P1 stays put. Each extra hero must land at the original height, show a changed animation and take at least 50% longer to descend. All four diagnostic peers must agree. Check the visible rotor separately.
* `python -B qa/ability_live.py --safe-return` injects a P2 death at step 120. P1 jumps first; all survivors must be airborne at countdown expiry. This unmarked notification exercises the full-HP fallback (30 current, 12 restart). P2 must actually move to stable P1 and regain independent control.
* `python -B qa/ability_live.py --natural-return` directs three players off a Learn_40 ledge with staggered jump and fire inputs. Each must lose two HP, enter native I22, stay down for 600–602 steps, recover beside P1 with the verified positive 10 HP (12 restart), and move independently. Both probes require the rebuilt host's `RETURN_HP` and `RETURN_SUPPORT` life records. The spectator zero is not a native zero-HP death.
* `python -B qa/ability_live.py --swim-opening` joins three early players in Whale_10. It checks the native entry controller, the hero's return to swim idle and the transition from three frozen poses to independent horizontal steering, changing yaw, ascent and animation. Each active sample must retain the native swim flag. Separate diagnostics report the swim reflex, dynamics mode and water contact for all four seats. The check does not measure water depth.
* `python -B qa/ability_live.py --level Water_10 --handoff 240 --route 240:8:9:1` explores a path. Each step specifies duration in ticks and the P2, P3 and P4 keyboard masks. Add further space-separated steps to change direction or press a button. Use `--join-ticks 15 30 180` to change the arrival times. A successful exploration confirms synchronized sampling only. Add `--expect swim`, `--expect hanging`, `--expect platform` or `--expect parent` to require at least six consecutive active samples with the corresponding native flag, movement and changing animation.
* Add `--pair-p1 4` to an explicit route to send P4's inputs to P1 as well. Choose 2 or 3 for the other guests. The comparison in `ability.json` counts host ticks with equal nonzero controls, reports unequal input ticks, and records the first separation over one unit, lowest elevations and last live positions through the first death of either player. P1 movement can change camera orientation and route geometry relative to the controls. The comparison does not require the two paths to match.
* `python -B qa/ability_live.py --contact Plum_10 --detach` runs an isolated two-seat host. It places P2 next to surveyed object 119 once, redirects this object's actor lookup for the diagnostic, and injects P2 death at step 120. The native engine must supply the moving attachment before death. The check requires a stable full-HP return beside P1 with both platform and parent links absent for 30 samples. Evidence is in `buildlogs/evidence/item-probe-*/ability.json`. Omitting `--detach` explores other surveyed objects. Use `--pulse 32` to send one Space press. Placement does not establish a natural route, steering or scene completion.

Run a human-controlled session on a private test map. Use the same game build, level, progress and keyboard bindings on both machines. Set `OSO_MOVEMENT_LOG` on the native host process to a fresh writable file outside its mailbox directory. Leave it unset outside testing. The host appends one MOVE1 record per extra character step. Client and seat-one movement are outside this log.

Build from the patch kit root with `cc -std=c99 -Wall -Wextra -pedantic abilities/test_movement.c -o test_movement`. Run `test_movement.exe` without arguments for synthetic checks. This program only reads logs and never sends input.

## Water_10 piranha hazard

The opening pool has a lethal school of piranhas. The native swimming test runs separately in Whale_10. Use `python -B qa/ability_live.py --hazard` to test the pool in a fresh campaign. P1 and P4 approach together, P2 takes a separate path and P3 stays behind as a survivor. The check fails if any of the three misses the pool or the stationary player moves or dies.

Run `python -B qa/water_hazard.py DIRECTORY` to audit a standard recording. The baseline `buildlogs/evidence/ability-vrhd9h9o` included a moving P3. It fails for P2, P3 and P4. The verifier uses the initial school height minus 0.5, tracks sustained crossings in the opening pool and checks each exposed seat for the native animation, death notification, zero HP and spectator state. A later crossing after recovery needs its own death sequence.

The `--hazard` recording also requires a hit, camera guard and release on each affected seat, unchanged values for the two watched World power bits and no solo school transition. Use `python -B qa/water_hazard.py --trial DIRECTORY` to apply those same checks to a manually supplied paired route. The guard log records code execution. A visual camera check on a rendered client remains separate.

To repeat the crossing after the first recovery countdown, use `python -B qa/ability_live.py --level Water_10 --handoff 240 --pair-p1 4 --route 230:9:0:9 90:9:0:8 150:9:0:8 615:0:0:0 230:9:0:9 90:9:0:8 150:9:0:8 150:0:0:0`. Run the offline verifier with `--trial` and check for two crossings per active player. A route alone only checks that the peers received matching snapshots.

## Purple Lum and grapple release

Run `python -B qa/grapple_script.py` to check the known PC scripts in memory. It reports the initial Bast_22 barrel and panel placements, the Ly rescue test and the linked projectile mask. Barrel 21 can generate an explosion that writes collider type 5 and a strength of 5. All three panels test for type 5 and strength of at least 5. Both ordinary and grapple shots use priority 10 and type 0.

Use `python -B qa/grapple_pair.py` to run P1 first, P2 first and simultaneous shots on Learn_40. Each trial starts a fresh private host with only World bit 1095 changed. The host supplies the shots, native contacts, swings and releases. Recheck a recording with `python -B qa/grapple_pair.py --offline DIRECTORY`. The two launches must have different slots, serials and owners. Both players must swing together and release separately while P3 and P4 stay still. The Lum must remain occupied between releases and then reset. The checker rejects every later hit or return to occupied state in the recording.

The Lum has one native collider. Two writes can share one read. A second report that arrives during a swing may remain queued until after reset. A rejected read in `impact.log` must match a false native hit test. If the Lum stops updating before its next poll, the checker reports that rejection is unverified. For a single shooter use `python -B qa/grapple_live.py --grapple-unlocked --seat 2 --expect swing --route 34:9 13:25 12:9 11:41 86:9 12:25 30:9` and change the seat as needed.

For the earned ability, use `python -B qa/grapple_unlock.py --seat 2 --route` followed by a sequence of `ticks:mask` inputs. This starts Bast_22 with a fresh campaign and watches controller 48. A passing route must show a native hit response and disappearance for each panel, the three-panel threshold and custom bit write, the Ly award behavior, then a new World bit 1095 through at least 30 more host ticks. Use `--offline DIRECTORY` to audit a recording. The input route through the complete rescue still needs live verification. Transfer, restart and native guest readback require separate checks.

To explore the lower tunnel and barrel room, run `python -B qa/grapple_unlock.py --seat 2 --route 375:1 60:9 227:8 110:0 114:5 76:4 25:0 45:6 68:4 157:1 121:4 24:5 110:0 8:32 120:0 --observe --watch-barrel`. Controller 51 carries P1 past the first flame. The other seats join P1 at the first checkpoint when the opening ends. P2 crosses the laser corridor, turns south down the upper slope and drops off the east side of the upper walkway into the lower tunnel. Compare recorded positions with the floor midpoints printed by `qa/grapple_script.py`. The two passages overlap in plan view at different elevations. Timing can vary between runs. On a host lacking guest sector activation, the barrel may never appear even when P2 reaches the room.

Use `--offline DIRECTORY --observe` to inspect partial recordings. When the barrel appears on the wire, the report compares its coordinates to the selected player on the same host ticks. With `--all-panels`, `--watch-barrel` watches 21, 45 and 48 together. Without that option a barrel-only trace lacks the controller evidence required by the rescue audit.

For a diagnostic build with the optional native grapple trace, use `python -B qa/grapple_unlock.py --all-panels --observe --watch-barrel --late-entry --after 4200`. Run `python -B -m world.barrel_panels DIRECTORY --rescue`, `python -B qa/grapple_entry.py DIRECTORY` and `python -B qa/grapple_persistence.py DIRECTORY --restart --use` on the same recording. The input probes require P2 before any roster change, a new P4 after voluntary departure and P2 on the restored host to jump and launch a projectile that actually queries material mask 8. This does not establish a successful swing. For a locked control with no award, use `--locked` with the entry audit.

The route retains its disposable campaign. If it never reaches a post-award save, a separate diagnostic trial can add `--test-checkpoint 9100` to the capture. This asks for a checkpoint at or after 9100, subject to normal scene and death restrictions. The persistence audit still requires the earned award and matching 52 saved fields. A timed save cannot establish that the map saves automatically on rescue.

## Capture a trial

1. Confirm the starting action with the regular hero. Record a short reference clip or write down the visible action, starting point and physical keys. Repeat on the same spot with a remote player in seat 2, 3 or 4.
2. Start the selected window with the test key up. Press it, complete the action, release it and wait several steps. Use a short window containing just one attempt. Repeat using a different remote seat and a separate file.
3. Pick the first and last host steps from the log. Run `test_movement.exe LOG SEAT FIRST LAST MODE KEY_BIT`. For example, `test_movement.exe movement.txt 2 120 160 swim 1` checks the up arrow in a swim trial. This example assumes the player used that key in water.
4. Save the command, output, two viewpoints and exact game bindings. Treat an exit code of 0 as a candidate for visual review. Code 1 means missing or ambiguous evidence. Code 2 means invalid input or a file error.

| Mode | Native evidence | Required observation |
| --- | --- | --- |
| hover | Moving airborne descent without ground, swim, hanging or platform flags | Compare the same jump with and without hover. Check the visible rotor and slower descent before landing. Ordinary falling can produce this signal. |
| grapple | Hanging flag during movement | Confirm attachment to the intended target, swing and release. A ledge can trigger hanging. |
| swim | Swim flag during movement | Enter water, steer under the surface and exit. Confirm the same position and action on the observing client. |
| ride | Complex dynamics platform link or actor parent during movement | Verify the actual mount, steering and dismount. A moving floor can produce this signal. |

## Key checks

The key argument is a decimal bit for one physical control. Arrows up, down, left and right use 1, 2, 4 and 8. A, Space, left Ctrl, left Shift, left Alt, Z, X, C, Q, keypad zero and J use 16 through 16384 in successive powers of two. Use the key demonstrated by the reference run. Pause and F6 are separate controls.

The host compares the received gameplay mask with activated IPT entries after the clone input swap. Repeated entries, unbound keys and divergent masks need inspection. Check game remaps on both sides, alternate keys, chords and controller-only mappings. A matching mask proves delivery to the selected entries only. Its action still depends on level scripts and unlocks.

## Reading the evidence

Each row records `MOVE1 step seat generation map wanted bound active duplicate flags animation x y z`. State and position precede the current simulation step. Flags use ground 1, swim 2, hanging 4, platform link 8 and actor parent 16. The animation word stores the level clip ID in its upper half and the one-based frame in its lower half.

The checker requires an uninterrupted window with the same map and seat generation, exactly one press and release, and at least four samples of movement with a progressing clip and the indicated signal. It counts samples from the step after the press through 30 steps after release to accommodate delayed attachment. A displacement over eight game units per step is treated as a discontinuity. A rejected trial can also mean the clip changes quickly, the actor skipped simulation or its behavior uses another mechanic. Keep the log for investigation.
