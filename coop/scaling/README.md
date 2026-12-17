# Party health scaling

The host updates eligible native actor health before the character AI pass. Only the server reads the current connected party size. A roster of one, two, three or four selects 1×, 1.5×, 2× or 2.5×. The native maximum rounds half up and saturates at 255. A nonzero native ceiling below the target increases only while needed. A ceiling of zero or 255 stays unchanged. Returning to one player restores the original maximum and ceiling. No slot capacity changes are included here.

Each stable level actor keeps its original maximum and the last genuine health fraction. A party change projects that fraction onto the new maximum. Rounding never gets fed back as extra health on the next party change. Living actors retain at least one HP and actors at zero are never revived. An independently changed native maximum starts a new baseline, allowing scripts to change phases. Host scaling skips actors with zero maximum or HP above maximum. Clients use exact script-initialized maxima for allowlisted spawn records in Water_10, Helic_30, Morb_20, Rhop_10, Bast_10, Earth_10, GLob_10 and GLob_30. This handles native records which start at 0/0 or above maximum. A client cannot revive an actor after accepting a host death. In GLob_10 the pirate's native 3 to 6 transition is recognized even if the three-player scale already produced 6.

The host restores a checkpoint enemy using the saved numerator and denominator. For example, a 1/8 enemy loaded by one player displays 1/3 and returns to 1/8 when three players join. The saved fraction remains the baseline until the next real HP change.

Guests revalidate even identical HP bytes on a paired update. After a roster or connection change, a previously confirmed zero cannot authorize a local death script until a fresh host sample arrives. This preserves the native scale base. The Helic_30 guardian can wake from a pre-fight 0/30 only before accepting its first real pool. A dormant enemy can follow an explicit host deactivation in a complete snapshot when its exact script pool and reset policy match. The GLob_30 spider's observed 0/9 and the Helic_30 guardian's 6/45 departure are distinct examples. Neither grants a new kill.

The allowlist in oso_scale_types.h uses engine family and model labels, plus level and native personal type for boss candidates. These IDs are zero-based. The network adds one. Boss identity does not establish that its script uses ordinary HP for victory. A fight with a separate scripted counter or a zero maximum stays governed by the original script. Pooled actors, projectiles, heroes, pickups, inactive actors, unknown models and cinematic stand-ins are excluded. The initial implementation covers direct children of the active dynamic world and up to 1,024 recognized identities per level.

Run scaling/install.py after the actor, world and view hooks. The caller of oso_apply_scaled_hp validates the level, family, model and ID before applying server values. The client also checks local eligibility and accepts only a supported tier of its native maximum. A client cannot request a health value.

## Native readbacks

The campaign check compares each ENEMY position, current HP and maximum with the same host WORLD tick and fixed identity. The Water_10 routes require at least 20 ticks shared by every client for each of the two moving crabs and the pirate, at the correct full-party HP. The Astro_00 route checks the stationary ninja. Older position-only logs are still readable and cannot establish HP coverage.

## Verification

Run the following in a Visual Studio developer prompt from this directory.

```bat
cl /nologo /W4 /WX /TC test_scaling.c
test_scaling.exe
```

To trace a server, set OSO_SCALING_LOG to a separate writable file for each run. SCALE rows contain the level, engine tick, wire ID, family, model, party size, base maximum, HP before, maximum before, HP after, maximum after, original ceiling and resulting ceiling. Verify the final WORLD rows as well. A script may overwrite a field after scaling. On Water_10 a 3 HP crab should have maximum 5 with two players and 8 with four. On a damaged enemy, compare the health fraction across repeated roster changes and confirm exact restoration on returning to the same party size without intervening damage.
