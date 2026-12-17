# Carrying objects from the Always pool

The host can detach a live pool child before a player is removed. Its current parent, pool array entry and nonempty generator slot must still match. This check is local to one engine. The WORLD sender and receiver both exclude pooled actors, including a replacement in the same slot. A remote player can therefore miss a pooled object's pickup, flight or landing.

## What identifies the object

In `GAM/Always.c`, `fn_p_stAllocateAlways` selects the first available slot and sets the personal type to `C_AlwaysObjectType + i`. The client and host allocate separately. `fn_vKillAlwaysByPersonalType` clears the generator and resets the personal type. A later allocation can reuse the same slot, object address, model, family and generator.

`fn_ulGetNumberOfAlwaysBelongingToMe` counts multiple live objects from one generator. The generator is a local pointer. A seat lease in `oso_combat_pool.h` distinguishes a player's connection, but several objects can share that lease. The optional protection counter advances by a random amount and wraps in one byte. Animation timestamps use each engine's own timer. None of these values can establish a shared spawn order after a late join, a missed spawn or different visibility culling.

## Evidence needed to replicate pooled items

1. Capture allocation, successful attachment, release and destruction for the same item on both machines. Exercise simultaneous identical siblings from one generator and a second allocation immediately after destruction.
2. Verify a unique identity that survives different local allocation orders. Without a native identity, the host must issue a spawn ID scoped to the session and map revision. The client must bind the ID to the local spawn created for that exact host event. A matching model or the nearest live object cannot establish the binding.
3. Retire the binding before slot reuse. Reject delayed updates from an older spawn or map. Late joiners need the live spawn set and current parent or free transform before applying a carry update.
4. Replay the captures with a missed spawn, duplicate release, disconnect during a throw and an old placement arriving after reuse. Confirm the replacement object never moves and the intended object agrees on both clients.

`test_interaction_policy.c` checks the local slot guard and the shared WORLD eligibility rule with synthetic values. It cannot establish that two live engines created the same pooled object.

## Native capture and reference replay

Set a distinct `OSO_POOL_LOG` file for each engine launch. A traced host already supplies a fresh filename. The installer observes the allocator's success return, excludes cloned players and retires the allocation before the native slot is freed. The log contains no engine pointers. A new process, including a same-level wipe, needs a unique launch identity. Within it the visit changes on Always teardown and the serial increases on each successful spawn. Destruction clears the old serial. An overflow or invalid transform invalidates the trace.

`python -B -m world.pooled_carry <path-to-pool.log>` reconstructs complete frame baselines from allocation, actual post-step parent and position, retirement and visit boundaries. The receiver model in `pooled_carry.py` accepts a local allocation only for the current host event. It checks the local allocation generation on every lookup, rejects stale visits and treats omission from a complete baseline as retirement. That rule must never be applied to partial WORLD snapshots. Tests cover two same-model siblings allocated in different local slots, release, late join, missing frames, slot reuse, old packets and teardown.

This is a diagnostic channel. Live WORLD placement still deliberately excludes pooled slots. A native receiver needs a dedicated, side-effect-safe way to instantiate a replica on receipt of the exact host spawn event. The original allocator initializes game logic and can alter the shared pool and script counts, so it cannot be used blindly to duplicate gameplay objects. Recording a client allocation does not establish that it came from that host event.

## Validation status

The 69-map entry survey in `survey-oglgr8k_` recorded 69 spawns, 67 retirements and 2 live items in the last recorded frame. It recorded 2,999 frames during visits with allocations. Of these, 375 contained at least two siblings with the same model and family. Replaying a persistent receiver with reversed synthetic local slot order and a fresh late join at each frame produced matching state. The captures show no player carrying a pooled actor and no same-visit reuse.

Before enabling a native replica, take two traces from the same controlled scene. Confirm the host observed an item on a living player, then an actual drop or throw. Repeat with death, a seat change, the last survivor disconnecting and a wipe. Check the client allocated a non-gameplay replica for each host serial without increasing the generator's native count. Compare the rendered parent and world transform, then check the replica is gone before reuse. Rejoin while carrying and after release. Delayed packets for the first serial must have no effect on a replacement at the same address.

## Reuse observed in longer captures

A separate pass over 31 available traces, including repeat runs, replayed 80,593 frames with 719 allocations and 512 same-visit slot reuses. In 465 cases the replacement even had the same family and model. The observed examples include 318 repetitions of CHG_TexteMenu, 122 of DS1_Staffman and 25 of DS1_go. No player attachment or release was observed in those traces.

In `campaign-20l3utkk` visit 2 the host used rank 1 for Lum serial 2, retired it, then used it for projectile serial 4, retired it again and allocated text serial 5. The test in `test_profiles.py` replays that order with synthetic positions. A late position update for either earlier serial cannot target the text object. Any future replication should exclude these unrelated roles from a carry stream unless an actual player attachment is recorded.
