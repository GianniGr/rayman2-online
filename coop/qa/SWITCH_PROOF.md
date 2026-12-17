# Morb_20 switch verification

The host probe uses P2 movement and attack inputs. Run `python -B qa/switch_live.py --feedback --strict` on a built disposable host. It requires a verified P2 collider write and read, the native switch branch, the typed Boolean change on actor 28, consecutive complete WORLD rows, and the linked door's rule transition. Proximity does not count.

## Clean build validation

Run the following checks separately on the same build. Each creates its own temporary campaign and prints its own evidence directory.

1. Run `python -B qa/switch_guests.py --passage`. P1 and P2 are controlled through loopback inputs. P3 and P4 are native guests at the entrance. After a confirmed switch publication, P2 starts steering during descent to avoid landing idle near the eastern ledge. No further jumps or attacks are accepted. The verifier checks a continuous P2 lease, live control, direction masks, door identity, a central crossing of door 19 and four units of travel into the room. It requires paired guest switch readbacks within six ticks on both sides of the crossing and clearance. A saved `paired.json` alone proves only the switch. Successful crossing also produces `passage.json`.
2. Run `python -B qa/switch_guests.py --late-readback`. P3 starts only after the switch becomes active. The verifier checks the empty slot before activation, first fresh commit, one new lease and at least ten distinct active switch samples. This test needs no extra guest rule tracing.
3. Run `python -B qa/switch_reload.py` for the separate wipe and restart test described below.

For both guest checks, verify that each checked guest remains alive and at least 20 horizontal game units from P2 for the reported interval. This measures physical separation. It does not identify loaded sectors or prove that a guest walked through the doorway. Guest door and fan decisions require the instrumented check below.

Append `--check FOLDER` to any of these commands to repeat the verification offline. For a failed crossing, run `python -B qa/switch_guests.py --check FOLDER` to inspect the switch independently. Retain the failed passage result. The fixed-time `qa/campaign_live.py --switch-route` is an observation control. Archived camera headings at host tick 610 differed by approximately 65 degrees for identical direction masks, so the passage test uses feedback from each actual heading.

## Combined offline audit

    python -B qa/puzzle_lifecycle.py --paired PASSAGE_DIR --late LATE_DIR --reload RELOAD_DIR

Supply the three original capture directories for one executable. The command never launches a game. It prints a JSON report, retaining successful checks even when the full set is incomplete. A zero exit code requires all stages to pass with the same executable SHA-256. Each capture records the executable before and after the run and hashes the raw files in `puzzle-capture.json`. This detects accidental file substitutions. Older recordings without this file can support individual replay checks, but cannot verify executable identity.

The paired stage follows one P2 jump, attack, projectile slot and generation through release on the accepted switch collision. It checks the same lease and controls through the door change and the walk into the room. It accepts guest readbacks only from that folder. Separate late and recovery runs repeat the hit independently on their own clocks. Neither can supply a missing crossing. The combined check ignores earlier result files such as `passage.json`.

Optional `--cask DIR` checks the Cask_30 throw, storage, reappearance and second P2 pickup alongside two native guests. Optional `--bast DIR` checks all three Bast_22 panel hits, the controller, Ly's award and matching native P3 and P4 panel removal logs. A host-only rescue can retain its own evidence but cannot satisfy that guest requirement. Neither barrel map substitutes for the Morb_20 door.

### Recorded v9 check

The three captures below passed the combined Morb_20 audit with executable SHA-256 `97dafe8d6d5f2d552ff022cc7310f1738e02ee723af34972a04dd206694c21a4`. Ticks belong to each individual run.

| Capture | Observed result |
| --- | --- |
| `switch-passage-891e7on3` | P2 activated 28 at 965, door 19 changed at 966, P2 crossed at 1062 and cleared four units at 1088. Both guests stayed at least 51.52 horizontal units away with 137 paired active readbacks. |
| `switch-late-tncwh4io` | The switch activated at 813. Fresh P3 committed at 1035 and applied the active state at 1051. The check counted 763 distinct active readbacks. |
| `switch-reload-5dcoff9w` | The test saved at 1080 and observed the wipe boundary at 1469. Both peers matched all 660 host frames. The native door changed at local tick 22 after each restore. |

This run establishes P2 movement on the host and guest switch state. Guest walking, guest door animation, automatic checkpoint timing and cross-sector behavior require separate observations.

## Guest rule observation

For native guest decisions, install both diagnostic traces on the disposable tree and rebuild. Use each run's own evidence folder in the verification commands.

    python -B refresh.py patched
    python -B qa/switch_guest_trace.py install patched
    python -B qa/install_door_trace.py patched
    .\build.ps1 -Source patched

    python -B qa/switch_guests.py
    python -B qa/switch_guest_trace.py verify buildlogs/evidence/switch-guests-<run>

The first command checks the host and both guests' Boolean readback. The second additionally requires guest door 19 to change from rule 3 to 4, then fan 15 from rule 1 to 2. A startup change from 1 to 3 proves only that the door initialized. The guest rules provide evidence of script progress. Confirming traversable geometry requires a separate crossing test. Refresh generated trees before the release build.

## Late joining

    python -B qa/switch_guests.py --late
    python -B qa/switch_guest_trace.py verify-late buildlogs/evidence/switch-late-<run>

A new native client requests DETAILS before BASELINE. The server replays a complete STATE and untruncated WORLD frame for the current level. A new P3 needs an assigned roster slot and EXTRA position before it can apply this state. On each simulation step the native hierarchy runs before the view applies the snapshot. Verify that native initialization neither loses the already-active Boolean nor leaves the door waiting indefinitely.

1. Start a fresh Morb_20 server with two required players and capacity at least three. Keep P1 and P2 connected throughout the ordinary feedback route. Capture the normal host QA trace and WORLD log. Use a longer session so a new native guest has time to enter after the hit.
2. On the first complete actor 28 record with Boolean 6 active, launch a fresh P3 profile. Save the guest's first COMMIT log as `late.commit`, its `OSO_SWITCH_APPLY_LOG` as `late.log` and its `OSO_SWITCH_EDGE_LOG` as `late.edges` in the host evidence folder.
3. Check that the third slot was empty through activation, that the new lease and stream match the commit and that the switch changed once and stayed active. An early fan can initialize independently of the door. If the fan activates first on fresh startup, the verifier also requires the door's initialization, a failed timer check, a later successful check and the switch's AIUser1 bit read at the native door transition in `late.edges.door`. The ordinary two-guest test still requires door then fan.

The ordinary four-seat run starts with both guests connected. Its earlier zero samples cannot substitute for this late-join proof.

## Checkpoint persistence

Run `python -B qa/switch_reload.py` on a clean build. It uses real P2 actions and forces the timing of the checkpoint and deaths. Check the typed Boolean in the saved payload, identical application after restart and wipe, the first paired snapshots and the door transition without a second hit. The fan can start with the switch clear, so a fan event by itself cannot establish recovery.
