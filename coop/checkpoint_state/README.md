# Checkpoint pickup state

Install after the world, life and checkpoint hooks. The host pairs the position checkpoint with a local binary record using its exact map name and global simulation tick. The two files are replaced individually. A mismatch prevents restoring either part.

The host stores up to 512 stable, deactivated Lums or Cage actors and their type IDs, together with the team contact counters. Restore resolves the entire list before deactivating pickups with the native engine routine. It marks those IDs in the shared credit ledger so later contacts cannot award duplicate credit. A yellow count of -1 means unknown.

The CP2 position row carries four sets of XYZ coordinates when seats three or four are active. A missing seat receives a fallback point. A CP1 row still works, with seats three and four using the first two points. Scripted checkpoints can regroup several actors at the same point. Players return with full health.

OSC2 records up to 8192 values from the engine's SAI player and level save lists. It keeps only scalar values, including individual boolean bits. Before applying progress, the host checks the map, tick, checksum, collectible identities, ordered scalar count, flags, memory levels and bit indices against the running engine. Each value uses the engine's declared table or current source and its initialization flags. Both processes must use matching game data and builds. Two entries with identical metadata cannot be distinguished if their engine registration order changes.

Power, mask and quest recovery depends on how the game registers each field. Their coverage across maps needs a live campaign test. Pointers and arbitrary arrays are excluded. The supported World array and native yellow counter are described below. The host writes in private scratch and the campaign checkpoint slot. It does not open the player's personal saves.

On a confirmed map change the host accepts an OSP1 record for that destination and transition tick. Only player save scalars registered in fixed memory without level save flags can cross maps. The destination must expose the same ordered registrations. A matching campaign revision can resume this entry state before its first checkpoint. A full checkpoint takes precedence.

## Shared story saves

Keep the whole party save directory together. The campaign JSON identifies the current visit. Its matching `.osc.entry` stores the incoming player state, `.osc` and `.osc.bak` hold checkpoint generations, and `.osl` files track pickups on revisits. The matching `.osc.entry.reserve` mirrors the original native transfer. A complete Bast_22 checkpoint containing the grapple unlock or a Learn_10 checkpoint containing a verified cage bit also gets an independent `.osc.earned` recovery copy. The copy advances when the same visit records an additional reviewed key. Both reserves are bound to this campaign and visit. Copy the directory only after the host stops.

After the destination sends a matching state and world frame, the host writes the validated incoming transfer and any departure ledger under the future visit's filenames before replacing the campaign JSON. If that replacement fails, the old visit stays current. A retry replaces unused records from the failed attempt or removes them if the retry has no matching data.

The host promotes the `.osl.pending` ledger into the previous map's `.osl` file after the JSON changes. An interrupted promotion resumes at startup only for the exact saved campaign and revision. A damaged pending record stops recovery and leaves the previous ledger intact. Keep pending files with the rest of the party save.

### Dedicated server recovery

Run `python -B -m net.host --story --recovery-check` in the server directory, or use `--campaign PATH --recovery-check` for another party save. The command reads the profile and companion files and reports the map, revision, selected checkpoint or entry, and any pending ledger. It does not open a port, start the game, create a lock, or repair files. It cannot confirm native actor compatibility. Check with the server stopped to avoid observing a write in progress.

The server keeps a committed `.recovery` copy of the campaign JSON. A `.recovery.pending` marker distinguishes an interrupted transition from a completed replacement. The marker alone never advances the campaign. An intact profile can finish an interrupted mirror update on the next launch. If the profile is missing, the server can restore a matching confirmed copy only after validating the visit, entry and ledgers. Missing proof, a disputed generation or a damaged campaign stops recovery. Preserve the directory and restore a matching complete backup. To start a new party, choose an unused campaign path.

The host compares eligible checkpoint generations by tick. A complete newer backup can outrank a stale primary. A generation must retain the registered awards and weighted yellow pickups of the other eligible copies. Conflicting same-tick positions stop recovery. The server never combines incompatible snapshots into a new save.

### Chapter exits and returning to a map

New campaign visits record the SHA-256 of their incoming player transfer inside the checksummed campaign JSON. Older saves still open without conversion. The host adds this field on the next committed transfer. Keep using the updated host for newly saved campaigns. Older hosts may reject this additional field.

The host accepts the final live World values even if an exit script changed them after the last network snapshot. After a complete FLAGS and CELLS pair, an absent or incomplete exit transfer stops the transition and leaves the previous campaign save intact. The game decides which levels and branches are unlocked. Visit history alone never grants progress.

On a clean arrival, the host applies a verified World-only entry before actor scripts run, including when a map has a collectible ledger. It resolves the ledger separately after initialization. Full checkpoints and fallbacks keep their existing validation order.

If one incoming file is damaged, the host can use the copy matching the committed transfer. If both copies are missing or disagree with the recorded hash, the host stops before resetting the party to default progress. Restore the complete party save directory from a matching backup. A transfer for the same level from a different branch cannot replace the original.

A missing or invalid position pair can fall back to the incoming player state even if the primary entry is damaged. Either valid entry copy can repair the other on the next save. A rescue recovery copy is eligible only inside its original tick boundary and after the same validation as an ordinary pair. A native rejection excludes its exact digest. Weighted yellow awards observed in an OSC7 checkpoint must retain their identities, native types and weights through subsequent captures and persistent departure.

A visit with a complete registered World entry or checkpoint must retain all seven scalar fields and all 45 array cells in subsequent saves and transfers. Actual values may change. A wipe cannot replace a newer valid checkpoint with an older capture or a conflicting capture from the same tick. The tests in `net.test_progress` use a synthetic grapple bit to exercise these rules. Earning the ability during gameplay and reaching a subsequent checkpoint require a separate native test.

### In-game checkpoint markers

A living player touching an active GenCheckpoint / CHR_CheckP marker can supply a save position when the host verifies current footing and a safe support sample. The host checks other touching seats if the first lacks a usable sample. A nearby teammate can retain a supported position. Other slots inherit the trigger player's verified support. A native placement or SAI event still takes precedence.

After a successful restore, a stationary spawn cannot trigger a new proximity checkpoint. The host requires a fresh approach from outside the 1.5-unit marker radius. The new marker must be farther than 3.5 units from every restored point, covering both the contact radius and the two-unit support trail. The same guard applies to the actual verified landing after a scripted recovery. This adds no new opening or scripted scene rule.

Use `python -B -m qa.marker_receipt DIRECTORY` on retained host scratch with `checkpoint.txt`, `checkpoint-state.bin`, `checkpoint.log` and `world.txt`. Add `--restore` for the Morb_00 wipe route in `qa/natural_checkpoint.py`. The check requires a native restore of the exact pair, first positions within 0.01 units and 300 living party ticks. Historical records without MARKER_SAVE prove proximity only.

For a new post-restore run, retain the native life trace as `life.log` alongside scratch. Keep the prior RESTORE receipt in `checkpoint.log` and the approach in `world.txt`. Use `--rearmed` to require the actual actor, seat, roster and traversed support sample. An outstanding case is a real Learn_10 approach to checkpoint actor 65 after restoring a rescued cage. The diagnostic should find a MARKER_SAVE on the host for actor 65, with the resumed flag set, followed by a new durable checkpoint. Test with P2 or P4 entering before P1. A recorded placement during death or a timer-driven capture cannot stand in for this route.

### Shared cage recovery

Run `python -B -m qa.cage_profiles` from the kit with the configured PC data. It reads the 14 recognized level files, verifies their hashes and checks 26 fixed Cage/ARG_CageLums actors against both the native and campaign tables. Each match requires the native ownership test, visibility checks, hit response, rescue script and Integer DSG 0. Nave_15 and Plum_10 require OI_WhenMapJustLoaded. The other maps require OI_WhenPlayerIsDead. Host reactions, guest removal and checkpoint restore all check the actor's exact reset policy.

| Map | Actor and one-based World key |
| --- | --- |
| Chase_10 | 38 &rarr; 854, 55 &rarr; 855, 58 &rarr; 856, 63 &rarr; 857, 88 &rarr; 858 |
| GLob_20 | 55 &rarr; 873 |
| Learn_10 | 78 &rarr; 840, 64 &rarr; 841 |
| Learn_30 | 52 &rarr; 842, 24 &rarr; 843 |
| Learn_31 | 53 &rarr; 844 |
| Learn_40 | 57 &rarr; 917, 58 &rarr; 918 |
| Learn_60 | 19 &rarr; 847 |
| Morb_10 | 78 &rarr; 913, 84 &rarr; 914, 161 &rarr; 915 |
| Morb_20 | 37 &rarr; 916 |
| Nave_15 | 48 &rarr; 895, 100 &rarr; 896 |
| Nave_20 | 96 &rarr; 897 |
| Plum_00 | 43 &rarr; 883, 78 &rarr; 884, 54 &rarr; 885 |
| Plum_10 | 51 &rarr; 886 |
| Whale_10 | 19 &rarr; 878 |

Nave_15 actor 100 owns the high bit of cell 27. Actor 48 owns the adjacent bit. With both rescues and Plum_10 key 886 present, the mask for those three bits is `0xc0200000`. Preserve the other bits in the cell.

The host can wake these scripts for a nearby guest and identify the living shooter. Native code decides the result. A CAGE_GRANT receipt requires an exact new ownership bit and a one-step change in World byte 46 during the same actor reaction. A guest that missed actor retirement can remove the matching visual after receiving the ownership bit. The campaign checks every reviewed map's committed cage receipts during transfer and recovery. Once a full checkpoint includes a local rescue, the existing earned reserve protects it.

Each confirmed reaction requests a checkpoint. A normal checkpoint can satisfy the request. Otherwise the host waits until all active players are alive, mobile and supported outside scripted sequences and encounters. It checks each rescue bit again before acknowledging a successful publication. Several rescues can share the same checkpoint. The two Learn_10 log labels are unchanged. Other maps log `RESCUE_SAVE checkpointTick source grantTick map actor key`.

The extra 24 cages have script checks and synthetic scheduling, save, restore and revisit tests. Live multiplayer routes for them remain unverified. For example, on Learn_30 check actor 52, key 842, cell 26, mask 512. After a teammate breaks the cage, verify the host receipt and all peers' World snapshots. Check that the host emits a matching RESCUE_SAVE after safe landing or a native checkpoint. Restart the host and confirm the cage stays gone with no second grant.

### Learn_10 cage recovery

Two fixed Cage/ARG_CageLums actors share a reviewed rescue script. Actor 78 owns one-based key 840, mask 128 in World cell 26. Actor 64 owns key 841, mask 256 in that cell. The host checks both independently of the grapple key. A transfer or replacement checkpoint must preserve the permanent keys it inherited. Global cage count 46 is a byte and may wrap.

A rescue can precede actor retirement. The host saves the key directly from the registered World snapshot. An actual retirement contact on either reviewed actor can also survive a revisit when its exact native type, script key and ownership bit agree. An ownership bit can stand alone. A ledger cannot create that bit, convert a grille into a rescued cage or grant a counter increment. Returning with a contradictory ledger and transfer fails validation.

For each actor the host watches its own verified grant and waits for stable footing across the active party. An ordinary checkpoint can satisfy either or both pending saves. The host logs `CAGE_SAVE` for actor 78 and `CAGE2_SAVE` for actor 64 only after successful native publication.

Use `python -B -m qa.cage_persistence DIRECTORY --entry-from SOURCE` for a recorded Learn_10 visit that started from the original Jail_10 and Jail_20 route. Keep the interaction, impact, life and world logs alongside frames.jsonl, the campaign and its companion files. The audit compares the original transfer, native reaction, save receipt and all 52 fields. It stages the recovery copy in empty scratch without launching a game. Omit the origin argument for a standalone visit. Add `--actor 64` to select the second cage. When both grants occur the auditor checks both and their shared recovery copy. An actual restart or return trip needs separately recorded native evidence.

Run `python -B -m qa.cage_restart SOURCE --entry-from ARRIVAL --players 4 --reserve-only --verify DIRECTORY` to review a four-guest restart with neither ordinary generation present before launch. The input inventory, native receipt, World fields, guest actor retirement and correction logs must agree. Remove `--reserve-only` for a primary run. The default party has two guests. Replace `--verify DIRECTORY` with `--record` only when intentionally launching a new local WGL test.

### Earned grapple and recovery

On Bast_22 the host watches the panel, controller and rescue scene transitions and the native change of World key 1095. It never writes that bit to grant a power. A successful native checkpoint can already include the award. Otherwise the host requests a `GRAPPLE` checkpoint after the scene has released, every active player is alive, and all occupied positions have stable support without a moving platform or interaction. A failed publication leaves the request pending. A wipe or host shutdown before publication can still return the party to the preceding checkpoint.

A saved Bast_22 award and a power carried in on a later map must survive subsequent checkpoints and transfers. The supervisor rejects a complete-looking record that loses that bit. Unrelated script values can still change. If an old primary contradicts an earned entry, the supervisor tries the prior checkpoint and then the original entry. A positive native yellow Lum count also requires a validated departure ledger. A malformed ledger stops a durable transfer before the current visit is cleared.

### Offline evidence

Run `python -B -m qa.story_receipt buildlogs/evidence/private-EXAMPLE` against a completed two-player ZIP recording. It checks the campaign visit and matching health snapshots on both guests. Add `--checkpoint` to require explicit native acceptance of a primary checkpoint. A visit resumed on tick 1 establishes level continuity alone.

Run `python -B -m qa.pickup_recovery buildlogs/evidence/pickup-transfer-8j2c1rcm` to compare a Water_10 award with the recorded transfer, restart and all 52 host fields. The two diagnostic peers observed the seven scalar values. The test replays interrupted ledger publication and a torn checkpoint in temporary storage. It does not exercise a live game or establish that a natural rescue completed.

OSC3 adds up to 512 damaged enemies recognized by the scaling module. The host resolves each fixed personal ID, family and model before applying any changes. The scaling module retains the original numerator and denominator for later roster changes, projecting to the nearest HP and retaining at least one HP for a living enemy. Zero HP stays zero. This does not recreate deleted actors, boss phases, AI behavior, movement or projectiles. If a saved actor cannot be matched, the engine rejects the checkpoint.

The Windows little-endian layout uses a header of `<4s32sIIIiI` containing OSC1 or OSC2, zero-padded map, tick, Lum contacts, cage contacts, yellow count and item count. Each `<III` item contains a one-based personal ID, family and model. OSC2 adds a 32-bit count and `<HBB8s` records for flags, memory level, bit index and zero-padded scalar bytes. The trailing 32-bit FNV-1a checksum covers all preceding bytes. The host owns the directory and clients never supply these bytes.

OSC3 follows OSC2 with a 32-bit enemy count and `<IIIHH` records for personal ID, family, model, remaining HP and maximum HP before the checksum. The scalar count may be zero. OSP1 uses the OSC2 layout with the destination level and no pickup records.

## Version four recovery

The host still reads OSC1, OSC2 and OSC3. It emits OSC4 only when a checkpoint includes a matched script field or a confirmed enemy removal. Older saves have no removal or binding records and keep their original interpretation. Keep a backup before using a newer checkpoint with an older executable.

OSC4 adds a count followed by `<IIIHHII` records after the enemy list. Each record identifies a fixed actor, family, model, script field index, byte width, engine type and scalar ordinal. The actor model and the native save registry must independently identify the same current-value field. The host resolves all bindings before applying changes. Supported actors are the World actor, allowlisted enemies and bosses, and explicitly mapped switches. A saved integer or boolean can preserve a quest or ability only when the game registers it this way.

Bit 8 of an enemy's stored maximum marks an inactive, permanently deactivated, zero-HP actor. The low byte remains its maximum HP. The host removes only a matching fixed actor. It cannot reconstruct an actor absent from both native lists. The host retains the checkpoint preceding a known cutscene or scripted encounter because it cannot safely recreate AI instruction pointers or an unverified boss phase.

## Typed designer fields and recovery order

The supplied engine's `AI_Proto.c` registers even individual designer booleans and integers through `SAI_fn_bInsertArrayInTable`. This creates an `SAI_eTypeXX` registration. OSC5 accepts these only when the actor's designer model identifies a bounded one-, two- or four-byte integer or boolean at the same live address with matching save flags and registration size. No pointer is persisted. OSC5 extends the OSC4 layout with a 32-bit count and up to 2,048 `<IIIHHIHBB4s` records before the checksum. These identify actor, family, model, field index, width, type, flags, memory level, a zero reserved byte and padded value. The host resolves the entire set before changing live or table values.

OSP2 adds the same section to OSP1 for player current-value fields on the global World actor. All 69 sampled entries showed `World/GlobalActorMode` at one-based ID 3. Both ends require that exact label and ID. This entry format uses zero for level-local family and model numbers and excludes level-only fields. A changed destination field layout rejects the entry. Synthetic tests cover player-only transfer and retention of level data within a full checkpoint. They do not identify a particular game quest, power or mask.

The host stages the newest validated position and sidecar, an older generation when available and the original map-entry state. On a native mismatch the same engine tries the previous generation before returning to gameplay. If neither candidate works it tries the map entry. An explicit rejection excludes the primary pair from later wipes and backup rotation for the current host visit. A missing acknowledgment alone does not permanently invalidate the saved slot. Recognized bosses with partial health or unconfirmed removal cannot replace a stable checkpoint. A confirmed permanent boss removal can be applied only to a matching fixed actor.

## Native player registrations

`python -B qa/save_survey.py` inventories Water_10, Morb_00, Bast_09 and Helic_30. At entry each had 55 player-save registrations. Three correspond to the protagonist's current health, maximum and upper limit. Seven are individual World fields. World field 42 has the engine's IntegerArray type. The engine registers each integer separately in `AI_fn_vInsertDsgVarInSAI`.

The host resolves 45 signed integer elements by verifying World identity, array bounds, element type, length, exact live addresses and engine registration metadata. It preserves all 32 bits of each value. The former reserved byte in each script record contains zero for ordinary fields and 1 through 45 for the individual elements of field 42. A transfer or full checkpoint must contain the entire array or omit it as older records did. Partial or duplicate sets fail validation. No file contains array headers or pointers. The identity of individual quest, mask and power bits within these values remains unverified.

## Native yellow Lum counter

OSC6 extends OSC5 with four bytes immediately before the checksum. They store the World actor ID (3), field index (43), reviewed total and actual remaining Lum count. The host rechecks the native World and Lum models, field widths and save settings. The counter must fit the total after accounting for the collected items. A single contact can give five yellow Lums on Bast_09 (ID 14) or Bast_10 (ID 57). The contact count still advances by one. A wipe restores the original remaining count, which can include earlier submaps. An OSL1 revisit subtracts the recovered items from the new map's entry counter.

OSC7 and OSL2 add an award byte in item order immediately before the four counter bytes. The counter now records the measured entry value and remaining value. An item without a verified yellow reaction has weight zero. Each confirmed award stores one or five. The host requires the weights to sum to the saved total and the remaining count plus that total to equal the entry value. Both counts must fit the native signed byte. A restore verifies each nonzero award against the fixed Lum and its local designer signature before altering the ledger. A revisit uses the lower of the saved and current entry counts to preserve earlier submap credit. A new departure cannot drop or reassign a previously committed award.

The registered World array records global ownership independently of a map's actor IDs. The tested pickups use a one-based designer key. Subtract one, divide by 32 for the element, and use the remainder as the bit number. For example, keys 712, 713 and 720 on Learn_40 and Mine_10 set distinct bits in element 22. Five-unit bundles span five consecutive bits. The observed Bast_09 key 416 set the top bit in element 12 and the four low bits in element 13.

A checkpoint with a complete array and contradictory award bits is rejected before mutation. For a ledger-only revisit or an older checkpoint without the array, the host merges verified bits into the live and saved values without replacing unrelated bits. Reapplying an already loaded ledger does not debit its Lums again.

Run `python -B qa/sync_live.py ledger` to omit the player entry on a fresh Water_10 revisit. On 15 December, the committed ledger alone restored the observed bit for Lum 44 in element 5, preserved all other array values and kept 49 remaining Lums with one contact across 331 measured ticks. The separate checkpoint probe compares all 45 native elements after a full wipe against the saved record.

## Guest progress

Native guests opt in to FLAGS before gameplay. Each host record carries the simulation tick and seven current player fields from World, in index order 6, 20, 45, 46, 49, 50 and 67. The wire values are unsigned decimal bit patterns. The relay rejects invalid widths, boolean values outside 0 or 1, and guest-supplied snapshots. The guest updates live fields only on a matching map and frame. Both ends require World/GlobalActorMode at fixed ID 3, nonoverlapping typed fields, and matching engine save registrations. The guest leaves its save table untouched.

CELLS is an independent opt-in record for the 45 validated array elements, sent in native index order. Each endpoint resolves the same local registrations. Guests apply a complete host frame to current runtime values only. `python -B qa/campaign_live.py --pickup` compares the host snapshots with both native guests. `python -B qa/pickup_transfer.py` uses two diagnostic peers and a forced Water_10 exit to test the changed counter and the complete array across a fresh host restart.

Run `python -B qa/campaign_live.py` to compare host values with two native guest readbacks across a forced transfer and a fresh host restart. Use `python -B qa/campaign_live.py --pickup` to require an actual change during a Water_10 yellow Lum reaction. The script supplies walking input to the host in temporary test storage and leaves both remote controls idle. The 15 December run took Lum 44 at tick 771. Field 45 changed from 255 to 0 and the sixth integer in field 42 changed from 0 to 32. Both guests matched on 482 common simulation ticks before the pickup and 290 afterward.

## Revisiting a map

The host stages a separate OSL1 collectible ledger at a map exit and commits it after the relay confirms the destination. Each durable `.osl` file is bound to the campaign ID and canonical map name. Temporary campaigns keep the same records in memory. Keep the companion files alongside the host JSON. A fresh campaign at a reused filename has a new ID and starts empty.

OSL1 contains the existing header, fixed ID/family/model triples and checksum. It carries no positions, combat state or general script values. The native host checks the entire set before changing credit or deactivating objects. It keeps only credited, permanently deactivated Lums and cages with the native never-return flag, plus yellow Lums whose typed World counter and count match the reviewed map signature. Unverified or transient pickups remain subject to normal level initialization. A full checkpoint takes precedence on a wipe. Without a usable checkpoint the party gets the map-entry state and the last confirmed visit's persistent pickups.

Run `python -B qa/checkpoint_live.py --transfer` to check a forced Morb_00 to Water_10 transfer, then compare the registered World fields in the saved player entry and the first checkpoint of a fresh host. The 15 December probe recaptured all seven scalar indices (6, 20, 45, 46, 49, 50 and 67) and 45 integer array members on tick 2. A separate `qa/pickup_transfer.py` run took Lum 44 on Water_10 and forced an exit at tick 970. Both changed World fields persisted across 400 destination ticks on Morb_00 and 360 ticks on a fresh host. All 45 recovered cells matched the saved entry. This covers the measured pickup. Unchanged default values cannot establish quest completion or power acquisition.

Run `python -B qa/sync_live.py checkpoint` for a scripted Water_10 pickup, wipe and full restore. Run `python -B qa/sync_live.py revisit` for a separate three-launch route. The latter uses ordinary gameplay input to take yellow Lum 44, forces an exit at tick 970, spends 120 ticks on Morb_00, then verifies a new Water_10 engine against a saved campaign ledger in fresh scratch. The 15 December revisit retained Lum 44 and its credit on all 331 sampled frames. The native launches use the Python campaign and checkpoint helpers directly. They do not measure transport or remote rendering.

## First actor update

Use `python -B qa/pickup_transfer.py` to verify all seven registered World values and 45 array cells immediately before the first platform and actor updates on Morb_00. Compare with `python -B qa/pickup_transfer.py --late-entry` to delay replay until after that actor pass. Each run compares live reads against the durable entry on both a transition and a fresh host restart. The two samples in each `entry-update.log` use 1 and 2 as phase numbers within a single frame.

A private campaign host applies only complete, validated World-only OSP2 entries before the first actor pass. Generic scalars, legacy entries, full checkpoint recovery, wipes and revisit ledgers retain the conventional path. A stale boundary or any missing registration prevents early application. After successful application, the ordinary post-update entry handler skips the player file to preserve changes made by the first native update. In the Water_10 transfer probe both direct arrival and fresh restart saw field 45 change from 255 to 0 and array element 5 from 0 to 32 before the first actor update. Delayed replay left both at their defaults during that update.

For a full checkpoint, the host can expose only the registered World values to the first actor update. This requires an OSC5 snapshot matched to the resume tick, valid positions and sectors for every active hero, a verified three-byte protagonist health layout, all 52 World registrations and no collectible, enemy or level binding records. A zero current health byte is valid on a death placement. The host temporarily updates the live World fields, leaves the native save tables and health untouched, and retracts the temporary values before the ordinary restore. The complete checkpoint must still pass its checks again. Neither a rejected primary nor an older fallback is eligible for an early World update in its place.

On Rhop_10, the original post-update restore exposed the initial map defaults to the first update. In a 5,300-tick recording the opening ran for 5,004 ticks and the fight started at update 5,082. A separate disposable OSP2 control supplied the 52 values from placement 6,833 before actor logic. Only World field 42, element 35 differed from the default, with bit 23 set. The native fight began at update 84 without a skip command. These observations establish a timing dependency on this map. They do not identify a general ability, quest or mask mapping.

Run `python -B qa/progress_reload.py buildlogs/evidence/survey-9e6wlqfp --require-fight --frames 240` to validate the private placement replay, exact payload, native readback, two loopback diagnostic peers and natural fight entry. Add `--entry-only` for the synthetic control or `--stage-only` for offline validation. The source survey stays untouched.

## Rhop arena landing

The death marker in the observed Rhop_10 checkpoint points to the opening spawn. Applying those coordinates after the native entry moved both heroes outside the fight. The host now compares both saved CP1 positions with the actual spawn before the first actor update. An exact match, zero saved health and the post-movie bit in a validated World preview allow up to 60 simulation steps for the native handoff. The host checks the boss and protagonist transitions, normal control, safe footing over consecutive updates and an independent sector lookup. A rider or an actor in an interaction cannot qualify. Only a second full validation with the same payload checksum allows the party to use the protagonist's current landing. The original checkpoint stays unchanged.

On an ordinary opening the native protagonist keeps its position. The host can move eligible teammates left at the opening spawn once, using that same support check. Run `python -B qa/campaign_live.py --rhop`, then `python -B qa/progress_reload.py --opening buildlogs/evidence/campaign-<run>/1`. The latter command checks the recorded host positions, control handoff, support, fight and both native guests' World array readbacks. The guests' World arrays establish shared progression. The host trace supplies the player positions.

## Morb_20 switch checkpoints

The first switch has a verified gameplay signal but no SAI registration. A full checkpoint can include a single level-local script record with zero flags, memory level and array element. Its only accepted identity is Morb_20 actor 28, family 20, model 22, Boolean 6, width 1 and value 1. Capture checks the configured switch binding, live model and agreement between the Boolean and AIUser1. On restore the host resolves the entire checkpoint before applying that Boolean and synchronizing the single linked bit. The door runs its own rules. A missing actor or conflicting profile rejects a record carrying this tag. Older checkpoints without the tag leave the switch untouched. Map transfers and revisit ledgers exclude it. Older hosts cannot load a checkpoint containing this new tag.

Run `python -B qa/switch_reload.py` to exercise P2's native switch hit, a timed test checkpoint, a new supervised host and a forced team wipe. Use `python -B qa/switch_reload.py --check buildlogs/evidence/switch-reload-<run>` to replay the evidence offline. The test checks the same saved payload, switch signal, both diagnostic peers and the native door transition on each recovery. A fan transition alone can also occur on an inactive switch. The route does not establish that a hero crossed the door.

## Standalone test

In a fresh empty directory under a Windows x86 Developer Command Prompt, compile the absolute path to test_checkpoint_state.c using cl /nologo /D_CRT_SECURE_NO_WARNINGS and run test_checkpoint_state.exe. The fixture links the production codec and credit ledger to synthetic actor lists. It covers restoration, duplicate credit prevention, client gating, typed script values, player-only transfer, enemy health, boss removal and rejection of mismatched records. After a rebuild, `python -B qa/checkpoint_live.py --fallback` compares exact collectible IDs and sidecar fingerprints across wipe and fresh host recovery. Its third session inserts a checksum-valid checkpoint with an impossible actor and requires the previous generation to restore on the same launch.

## Party placement and scripted openings

A native placement marker belongs to the triggering seat. The host checks the same owner and actor lease when consuming the marker. Nearby living teammates can keep a supported position. Other occupied seats use a verified nearby support from the triggering player or the script target. Vacant seats use the script target. The current roster must resolve to distinct actors before the native sidecar is applied.

A restart can run the map's own opening before releasing the player. A successful checkpoint acknowledgement alone does not establish that later script frames kept the restored position. The host now waits for a verified release before publishing the first restored world pair on supported openings. Native simulation, AI and seat updates continue during the wait.

| Opening | Evidence used for release | Maximum held publication attempts |
|---|---|---|
| Water_10 | The original hero enters reflex 14, then goes through 5, 3, 1 and 4 and is walking | 300 |
| Learn_10 | Controller 49 completes its opening sequence and the original hero completes the fall and reaches supported ground | 1800 |

The wait requires a pending full restore, the expected map and the original occupied P1 actor. A missing initial signal follows ordinary restore logic. Losing a recognized sequence, changing map or P1 ownership, wiping or exceeding the budget aborts the held restore without claiming success. The host can still try a previous same-map pair after release if the primary pair fails validation. Map-entry state is a separate fallback. A map transfer alone never supplies a position from the departing map.

To support another verified opening, supply its own recognition callback to `oso_cp_open_arm` in the first-update hook. The callback returns -1 for no valid sequence, 0 while a verified opening runs, and 1 on confirmed release. The common lifecycle owns identity, deadline and publication. Keep the release signal separate from checkpoint coordinates and from any party regrouping.

### Checking the result

- Run `python -B -m unittest qa.test_wgl_checkpoint net.test_checkpoints net.test_progress` for offline checks. The C fixtures `checkpoint/test_placement.c` and `checkpoint/test_landing.c` cover sparse rosters, rejected openings and native handoff predicates with test actors.
- On a matching Windows build, `python -B -m qa.wgl_checkpoint --record` starts two graphical clients on loopback. Add `--players 4` to capture a CP2 row or `--restore-players 4` to expand a CP1 pair after restart. Keep the private evidence directory.
- Recheck existing evidence with `python -B -m qa.wgl_checkpoint --verify DIRECTORY`. The Water_10 route earns Lum 44 before a timed test save at tick 920. The verifier checks the primary acknowledgement, positions from ticks 921 through 980, initial guest targets, subsequent local actor readbacks, world fields, credits and health. A second-frame rewind fails even when the acknowledgement and first frame are correct.
- Use `python -B -m qa.wgl_checkpoint --record --level Learn_10` to take an idle checkpoint at tick 1700 and restart inside the tutorial. The verifier also requires the recorded opening release and compares stored credits to the host before and after restart.

The recorder tests one machine, consecutive occupied seats and a timed save. A first guest target is distinct from an actor matrix readback, which starts after the discontinuity frame. This route cannot establish a natural checkpoint trigger, remote actor matrices or every possible sparse roster in a live session.
