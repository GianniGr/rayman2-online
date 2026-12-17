# Second actor on the Windows host

The kit installer runs `actors/install.py` on a disposable checkout. It requires the kit's `oso_net.h` and the matching `oso_seat()` implementation. A nonempty `OSO_DIR` enables the simulation host. An assigned client seat enables a second actor for the presentation layer. The menu level is excluded. No world or character data is included in this patch.

## What runs in the engine

The host allocates a second actor in the game's finite Always pool using the main actor as its model. It uses the engine's own collision, animation, dynamics, sector and character treatment functions. The second actor owns a separate brain, live AI variables, reflex and intelligence state, action tables, and pad inertia. Model definitions and some script references remain shared. Its position comes directly from the world matrix. Both actors start at the same location and game physics may move them apart.

The second actor temporarily receives its own keyboard action states during its character step. The game then restores player one's input and pad. `input2.txt` contains a decimal sequence and mask. The lower six bits select up, down, left, right, jump (A) and shoot (Space), respectively. A repeated sequence becomes neutral after 15 ticks. Release and just-pressed transitions are based on the last actor step.

## Returning control after a sequence

The host watches every accepted cinematic or scripted section, including repeats on the same map. It also recognizes the shared native lock when the hero has both the scripted reflex and the held pose. A damage reflex alone cannot start recovery. The director keeps an ending that leads directly to another map out of this path.

When the hero regains control, the host repairs only a living teammate still stuck in a scripted pose at the same position for eight samples. The seat, owner and current and maximum HP survive the repair. Moving players, spectators, dialogue participants, carriers, riders, swimming players and players hanging from geometry are excluded. Teardown clears all observations. The same check applies to players already present and players joining during the sequence.

Run `python -B qa/sequence_live.py` from the kit for two temporary scene transitions during ordinary play. This checks late arrivals and verifies existing players stay in place. `actors/test_actor_io.c` exercises the frozen-player decision across repeated returns and interrupted handoffs.

## Departures during spectator mode

The host retains the main actor when P1 leaves. If P1 was already a confirmed spectator at zero HP with behavior 22, reflex 1 and the recorded death pose, the host keeps that actor from running its death command again while vacant. The LIFE log records VACANT HOLD and VACANT RETURN. A reserved reconnect keeps the original timer. A replacement waits for a verified landing beside a survivor. The guard checks the current world, actor and pose and leaves living players and unrelated behaviors alone.

The native fixture in `life/test_support.c` exercises both returns and verifies that changing the world or behavior invalidates the hold. The Water_10 late-join check in `qa/water_join_live.py` covers the separate case of a guest allocated during P1's death sequence.

## Diagnostics

Run `python -B -m actors.check_carry` from the kit to verify the local PC scripts for seven barrels and two magic keys. The check reads the installed game data and checks the expected file hashes, contact operands, carry requests and attachment module. It cannot establish that a given player can carry each item during play.

On Cask_30, stop beside the returned barrel to pick it up. The moving hero behavior (37) clears the barrel request each step. The stationary behavior (2) accepts it and switches to carry behavior 29 and reflex 13. Press Space to throw.

On Bast_22, generator 20 reuses barrel 21 once it becomes inactive while still valid. The barrel's flight script creates a pooled effect on collision or after two seconds. That effect can send a type 5 collider report to a machine panel. Each affected panel removes itself through its own script. The combat fixture checks that a reused P2 projectile slot confers no player credit on the barrel's effect. Run `python -B qa/grapple_script.py` for the separate panel, controller and rescue scene checks.

Set `$env:OSO_TRACE_ACTORS = '1'` before a host test and use a fresh output directory. Each processed second-actor step appends one line to `OSO_DIR/actors.txt`.

```text
PAD gameplay_tick p1_before p2_requested p2_effective p1_restored p2_owned_objects
```

Compare the two player-one columns, and the two player-two columns. These are action masks, not raw network packets. The final count comes from the native generator registry. A generated object alone does not establish an enemy hit. The tick counter excludes menu frames.

## Local checks on Morb_00

The isolated hidden Windows host ran six 480-frame gameplay trials, each preceded by 60 menu frames. These trials used file-driven inputs with an accelerated simulation. Input refresh timing affects distances. All 2,880 actor traces preserved the masks. The table shows maximum displacement relative to the idle trajectory at the same tick, in game units.

| P1 | P2 | P1 maximum | P2 maximum |
| --- | --- | ---: | ---: |
| Idle | Idle | 0 | 0 |
| Left | Idle | 23.383 | 0 |
| Idle | Right | 0 | 6.274 |
| Left | Right | 10.864 | 6.647 |
| Idle | Jump pulse | 0 | 4.900 |
| Idle | Fire pulses | 0 | 0 |

Jump returned to ground. Fire generated up to two concurrent player-two-owned objects, versus zero while idle. A separate disposable build simulated seven disconnect and reconnect cycles by toggling the local actor activation gate. It ran 720 gameplay frames, with 510 present and 210 absent. Live socket recovery is a separate test.

## Limits

The clone relies on available Always slots and the engine's packed asset layout. Unsupported AI buffers over 64 KiB or entry tables over 1,024 prevent spawning. The host can have a neutral second actor before a second client joins. A disconnected host seat goes neutral while the host stays active. The actor can respawn after pool eviction. Shared camera-relative controls, cutscene scripts, save ownership, actor references inside scripts, level transitions, multiplayer progression and full campaign play need further validation. The hidden host tests do not verify visible rendering, internet play or damage attribution.
