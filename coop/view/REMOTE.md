# Remote movement on guest clients

The receive loop retains up to nine confirmed poses per remote seat. Each
pose comes from a committed STATE and WORLD pair after roster, EXTRA,
life and scene updates. Incomplete TCP reads never enter the trail. The
client view reads this history before the camera pass. Host simulation
and the wire format are unchanged.

The playback cursor follows received line segments, including corners in
a burst. A host tick is 1,000 clock units at 60 Hz. The usual one-tick
buffer approaches half a tick after three consecutive regular arrivals.
When the view samples more than twice per host tick, it reserves the rest
of the segment for the frames before the next expected update.
It can run at 1.5 times real time to recover. Silence drains the path
and holds the last confirmed position. No position is extrapolated.
Animation uses the newest confirmed tick. Facing follows recorded turns
with a 30-degree cumulative limit. A missing angle or an abrupt reversal
stops the facing interpolation at the newer sample.

After a displayed stop, three identical consecutive positions and angles
can delay the first movement of a received burst. The cursor can enter
the first half of a confirmed movement segment when that segment is at
most half a world unit, keeps the same facing and does not descend.
This keeps the approach to a stop, turns and the descent from a flat
jump apex on the normal timeline.

The client uses current host placement across actor or generation changes,
map boundaries, missing seats, death and respawn, scene control, pause,
reconnect and attachment changes. A platform or locked rider stays on the
same host tick as its support through the first dismounted snapshot.
More than four tick intervals between points, a step over four units
in one tick or eight across a gap, a 150 ms interruption, over eight
ticks of backlog, or a proposed
placement over four units behind the host discards interpolation.

For jumps and falls, the client shortens the delay along the same 3D
segment to keep the altitude error within 0.45 world units. It never
projects past the host or invents a landing. A change of vertical
direction limits delay to the turning point. A flat sample immediately
after a descent clears the old path. A vertical step above 1.25 units per
host tick starts a new path. These thresholds are presentation choices.
The host retains all collision, damage and landing decisions.

The controlled intro pose and tagged platform riders break the path on
receipt, even if an entire attachment or scripted hold occurs within one
socket read. The guest checks local script control and attachment state
again before placement. Legacy PLATFORM rows without passenger tags
still rely on the current client hierarchy.

On the guest, a current collision report can identify mobile ground even
without a platform link. If both ground and mobile bits are set and both
obstacles name the same non-null object, the remote clone uses the latest
host pose through the first clear snapshot. A side contact, a forced
collision alone or old obstacle slots do not qualify. This check grants
no attachment and never follows the reported object pointer.

Guest release history also checks the live mechanical parent, world,
engine object, standard-game binding and numeric identity. Freeing an
Always slot invalidates that support even when its replacement uses the
same storage and model. A repeated dead frame cannot adopt a new parent.
These checks use native state local to the guest; pooled objects never
acquire a fixed network ID.

## Ground steering and braking

The local preview keeps up to 12 movement steps after a matched
input receipt. Each new position starts from the corrected host pose.
A direct reversal retires the outgoing movement and suppresses native
coasting in that direction until the turn starts or the host confirms
the new mask. A camera swing can turn an unchanged key into opposite
world movement. The client also drops conflicting older movement when
the measured directions disagree.

When steering starts from a stationary host idle (clip 0, neutral
receipt), two or more fully sent steering commands can still be waiting
for their first acknowledgement. If the contiguous pending commands all
match the measured start, the preview uses half the measured path without
adding the preceding display's lead. This softens the return to the host
if the 12-step window expires. A path already using continuous correction
does not switch midway. This never renews the receipt or resends input.

On steps 7–12 of a receipt, a continuous ground preview can also build
up just before expiry. Require a complete pending sequence of the held
direction (idle heartbeats may precede the press), matching measured
steps and continued native travel along the lead. Limit the blend about
the midpoint of the host segment, or a quarter step back from the new
host position for opposing travel. The radius normally approaches 0.25
units, easing larger leads down by quarters. Growth is bounded using
the last native step and host progress, with a 0.125 minimum radius.
Accept only a shorter offset within 30 degrees of the original and
still along native travel. The jitter audit reconstructs these `LIMIT`
suffixes on ground `PREVIEW` records. The first response, expiry and
release rules still use the same receipt and measured path.

On the last eligible step (age 12), the host can be stationary or
moving against the lead while multiple steering commands are in flight.
For a continuous walk on clips 0–3, 12 or 159, the guest can shorten
that lead by replaying the commands' **measured** movement. Require
at least two contiguous completed writes of the held mask. Each camera
axis must have been transmitted on the capture step and be within 30°
of the current local camera, including across angle wrap.

A send at step S covers the native steps after S through the next send
or the present step. Skip intervals that start before the retained path.
Each covered command contributes its mean native XY step plus half the
preceding replay result. Reject an empty result, blocked travel, a turn
over 30° from the latest native step or a result outside the lead's 30°
cone. Blend a shorter result halfway into the existing correction and
reapply the 0.5 combined-axis bound. The `REPLAY` journal suffix follows
`LIMIT` when both apply. Expiry still requires a new receipt. The replay
does not run native controls, collision, scripts or physics.

On confirmed walks, a two- to four-tick burst can overtake the last
visible point plus the current native step. Dropping the carry then
adds half the pending path on top of the burst. `PACE` shortens an
already accepted ground lead after `LIMIT` and `REPLAY`. It requires
a previous preview, two retained steps, compatible nonzero steering
and receipt, no partial write, and a known walk clip. New host travel
must advance along the lead. On the same WORLD, only continuous
running (clip 2) qualifies. Each WORLD must still be processed in
order: a missing tick in the stream breaks the anchor.

Project the last visible point relative to the new host onto the lead.
Budget one native step along it (half on a repeated WORLD), targeting
between half and 2.5 native steps without going behind that projection.
On a continuous path keep a quarter of the excess. Preserve lateral
carry toward a turn up to half the measured lateral step, half the
target radius and the amount removed. Retain enough lead to avoid
backwards travel along the native step, or reject the correction.
The result must be shorter, within 27 degrees and within the original
0.5 combined-axis limit. No extra path or expiry state survives release.
The jitter audit reconstructs `PACE` from consecutive corrections.

`TAPER` can further shorten the result along its existing direction.
It requires a continuous ground preview, at least two retained steps,
the same complete pending walk history as `LIMIT`, a known walking
clip and native motion along the lead. When host and local travel
differ by at least 60 degrees, use the larger of 0.25 units and 75%
of the previous lead. Raise that bound or skip the adjustment if it
would introduce backwards travel along the native step.

On the last eligible step with at least two pending writes, use the
larger of 0.125 units and half the previous lead instead, even on a
stationary host. Require at least nine host ticks since the receipt's
source as well as twelve local steps: a short host timeline may be a
delivery gap just before catch-up. This divides the return towards the
host across displays and can move a correction earlier if a new receipt
arrives. The prediction still expires immediately at step 13.

At placement and both display passes, walking also requires clear
ground. Wall contact, sliding, platform crash and the existing support
hazard checks (including mobile ground) suppress the preview.

On release, the client can split a backward correction across two
displays. The host must still be sampling the same held direction.
After subtracting host travel, the remaining correction must be shorter
or unchanged, within 30 degrees of the old direction and aligned with
the current native movement. Only half the remainder is displayed.
The next step discards it. Overshoot, a changed direction or a neutral
receipt clears the lead immediately. This uses recorded native steps
without running input handling or physics a second time.

The jitter audit verifies each BRAKE record against adjacent CORRECTION
samples and the prior preview. Its brake_pairs count includes releases
observed by both the camera and viewport. A simulated delay can leave
no eligible release in a run.

After release, a guest can be at rest while several delayed running
positions arrive together. `BURST` is a separate, one-step XY display
offset for this case. Both local placements must be neutral and clear,
with no visible lead. The guest may coast at most .0625 units within
30 degrees of the last segment. Require 3–6 consecutive confirmed host
segments on flat ground, all clip 2, each .10–.18 units and within about
14 degrees of the first. Host commands may release, never turn or restart.
Missing or blocked frames and unsafe contacts cancel immediately.

Show a point on the last segment, behind the latest pose by the smaller
of half its length and 75% of the margin to .18. Skip amounts below .004.
The offset cannot exceed .054. It is discarded by the next step or WORLD,
even if this means a larger following movement. It never feeds prediction
or changes the normal receipt and displacement resets. The jitter audit
checks the offset against each host sample, receipt and local correction.

## Local jump presentation

The local camera and viewport can temporarily show a small lead during
an ordinary jump. The host must report a known jump clip (4, 6, 7 or 8)
and a paired input receipt. The client must independently identify the
native jump action and reflex, with no ground, interaction, hazard or
support contact. The client checks eligibility again at each display
pass and restores both matrices afterwards. Tagged platform riders,
including intermediate updates in a burst, cancel this preview.

Steering reuses the walking correction over at most 12 guest steps
after a verified input. Releasing steering clears horizontal travel.
Upward lead is limited to one step at the slower of the two measured
ascents, capped at 0.25 world units. The correction subtracts height
already covered by the host. A flat or descending step on either side
clears upward prediction. On a descending burst, clips 6 and 8 allow
one display step of smoothing when at least two consecutive host drops
arrive before the camera pass and the guest is also descending. The
amount deferred is the smallest of half the host drop, the last verified
segment and 0.20 units. A repeated host tick drains the delay immediately.
The client never simulates another physics step
or projects below the host. Landing and clip changes outside the known
jump set discard the airborne path. Set `OSO_PREDICT=0` to disable both
walking and jump previews.

On a rebuilt Windows checkout run
`python -B -m qa.rejoin_live --jump-preview --require-descent` from the kit. Two hidden
native guests jump from rest and under steering through the existing
30–65 ms delay proxy with private profiles and a temporary campaign.
Run `python -B -m view.air_preview EVIDENCE_DIRECTORY` to recheck the
host positions, receipts, corrections, vertical lead and matching
camera and viewport restorations. The live test additionally checks
proxy delivery. AIR_PREVIEW records append height and a signed vertical
step to the walking fields. A negative step identifies delayed descent.
AIR_PRESENT records include applied Z before
the restoration flag. These checks cover guest transforms on loopback.
Actual pixels and separate-PC latency need separate checks.

## Joining a running session

The native client sends JOIN immediately for a fresh seat. A recovered
seat uses only RESUME with its in-memory proof. Supervised LEVEL sessions
wait for registration, the rotated proof on resume, the lease table,
TIMED negotiation and matching ACTIVE, LIFE, STATE and WORLD records.
A cached wipe frame delays new entry until a survivor is available.
Established clients retain the wipe display. A held encounter is a
separate state and can remain visible during recovery.

From an x86 Visual Studio developer shell, run
`python -B -m qa.guest_loopback`. It compiles a temporary WinSock
fixture around the actual client implementation and runs an offline
transcript plus the Python relay on 127.0.0.1. The fixture checks late
entry, two socket drops, recovery across a map change and a wipe, lease
rotation, stale poses and explicit departure using synthetic host frames.
It never starts the game.

## Replaying a captured traversal

Run `python -B -m qa.remote_pacing CAPTURE.world.log --seat 2 --paced`
in an x86 Visual Studio developer shell. The default schedule delivers
bursts of one to eight recorded poses. Use `--batches 1` for steady
delivery. `--baseline DIRECTORY` replays the same measured render times
through an earlier copy of `oso_remote.h` for comparison. Mean deviation
is the distance to the latest delivered host position in world units.
A moving hold counts an unchanged rendered position while the latest
host point is elsewhere. These are native presentation calculations
under simulated arrival patterns, without a renderer or a live network.

## Partial frames and stalled links

The guest keeps the last paired pose when a later STATE arrives without
WORLD. Once a world is over 150 ms old, remote movement buttons, local
prediction and queued jump state go neutral. The relay continues receiving
heartbeats. At 600 ms the HUD shows WAITING FOR HOST. A complete recovery
clears the notice. The next valid foreground input poll resumes movement.
A jump held through an outage needs a fresh edge. A real foreground release
during the outage counts toward that edge.

The guest reads queued replies before checking world timeouts. One silent
resume attempt has 2.25 seconds within the original eight-second window.
Receiving a rotated token does not extend the window until the server
acknowledges the subscription. A write that remains blocked for 350 ms
triggers a reconnect instead of completing an old command on a new frame.

Run `python -B -m qa.guest_loopback --unstable` to add a silent retry and
a lost token response. The test verifies two confirmed recoveries across
five TCP attempts. It also delays WORLD on an established connection and
checks the input mailbox before, during and after recovery. The offline
part begins at host tick 5,184,000 and processes 36,000 synthetic frames
with 60 stalls and a Windows millisecond timer rollover. It does not
represent a full day of real-time play.

## Verification

Run the C11 fixtures in `view/test_remote.c` and `view/test_view.c` and
`python -B -m unittest qa.test_remote_motion qa.test_jitter_controls`.
The burst fixture compares peak render displacement against the old
single midpoint at 0.125 units per tick. Its figures describe synthetic
trajectories at a fixed render cadence.

Refresh both source trees before rebuilding. The installer copies
`view/oso_remote.h` to the same include directory as `oso_view.h`.
For native evidence run
`python -B -m qa.rejoin_live --jitter-controls --require-prediction`
and then `python -B -m qa.remote_motion <jitter evidence directory>`.
The native harness assigns OSO_REMOTE_LOG per guest. Its paired journal
records epoch, host tick, remote seat, generation, clock, lag, eligibility,
history count, target XYZ, applied XYZ, target yaw, applied yaw and
segment start and end ticks. The verifier compares translations against
the original two-player host STATE log and requires moving and coalesced
placements for both clients. This evidence measures client placement
before drawing. Pixel output and cross-PC latency need separate checks.
