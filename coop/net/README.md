# OpenSpace Online TCP host

Use Python 3.8 or newer. From the kit root after building the dedicated Windows executable in `patched`, start a single session.

```powershell
python -B net/host.py --bind 127.0.0.1 --port 28772 --frames 18000
```

Connect two players to `127.0.0.1:28772` on this machine. For another computer on a trusted LAN or private VPN, bind to the host's address on that network and enter that same address on each client. The transport is unauthenticated and unencrypted. Keep it off the public internet.

The host waits for two players by default, then starts the hidden, paced Windows engine on Morb_00. Use `--players 1 --capacity 4` to start with one and allow three more. The default 18,000 gameplay frames take about five minutes at 60 Hz. Use Ctrl+C to request shutdown. A forced stop can leave the private runtime folder behind.

For diagnostics, each of these commands simulates one client in a separate terminal. They print snapshots and do not render the game.

```powershell
python -B net/client.py 127.0.0.1:28772 --mask 4
python -B net/client.py 127.0.0.1:28772 --mask 8
```

Omit `--mask` for Windows console input using W, S, A, D, Space and F. Windows Terminal provides key events, so held-key behavior can differ. The Python API provides `await Client.connect("127.0.0.1:28772")`, `client.slot`, `await client.send(mask)`, `await client.receive()` and `await client.close()`. Read snapshots concurrently while sending controls every 50 ms.

## Compare two PCs offline

After building, open PowerShell in the kit directory on the host PC and run

```powershell
python -B qa/peer_check.py host
```

Copy the printed `oso1-` code to each guest PC. In the guest's kit directory, replace `HOST_CODE` with that entire code and run

```powershell
python -B qa/peer_check.py guest --compare HOST_CODE
```

Exit code 0 means the checked files match. Exit code 1 names the groups that differ. Exit code 2 means the check could not complete, for example because the executable predates a shared source file. Refresh and rebuild a stale target before comparing again.

The check reads the installation path from the build's `local.json`, hashes the installed level data, relay modules and selected shared native sources, and checks build timestamps. It compares compiled host and client code indirectly because their renderers differ. It reads no player profiles or saves, prints no local paths and opens no network connections. If using a custom world profile, select the same reviewed file separately on each PC. Matching codes cannot verify connectivity, executable identity or gameplay.

## Reconnecting

The native client requests a ticket automatically. For a diagnostic peer use `python -B net/client.py 127.0.0.1 --mask 0 --reconnect`. A dropped connection clears its controls and pause vote. The host holds the claimed seat, display name and actor identity for eight seconds. An explicit `LEAVE` releases the seat immediately. A host restart loses all reservations.

The client sends `JOIN` for immediate admission or waits for the compatibility greeting after 350 ms. To reclaim a seat, send `RESUME` with the original ticket immediately on connecting. The host issues a new ticket. If the connection drops before the client acknowledges receipt, either ticket can recover the same reservation within the original time limit. The first accepted attempt consumes both candidates. After acknowledgement only the new ticket works. Diagnostic clients acknowledge with `ACK`. Native clients subscribe to `ROSTER` after reading the ticket. Keep these private-network tickets out of logs.

On a rebuilt Windows kit, run `python -B qa/rejoin_live.py` for a dropped connection on Morb_00, then `python -B qa/rejoin_live.py --transfer` for a loss during a forced move to Water_10. Each run writes an independent `buildlogs/evidence/rejoin-*/rejoin.json` containing attempts, seat assignment, host ticks, client commits and frame counts. Neither test establishes remote network performance.

Use `python -B qa/rejoin_live.py --startup` to drop a claimed seat before the engine starts. The proxy holds the first connection's inputs while the host waits for two players. The rejoined client must use its original seat and receive a fresh ticket before both players can enter the game.

Add `--impairment` to any reconnect command for scheduled one-way delays varying between 30 and 65 ms on each peer in both directions. The proxy preserves TCP order and records actual maximum queue delay, which can exceed the requested interval when Windows schedules a late wakeup.

Use `python -B qa/rejoin_live.py --jitter-controls` to isolate the same delays on two uninterrupted native connections. Each guest sends two 24-frame steering pulses. Every pulse needs at least two distinct acknowledged commands and a neutral release. The report in `buildlogs/evidence/jitter-*/jitter.json` includes the scheduled delays, observed queue times, host tick ages, guest steps to acknowledgement, input history and placement corrections. This local test does not model packet loss or measure a remote connection.

Use `python -B qa/sparse_live.py` for joins during the Water_10 opening sequence. Add `--after-intro` for later joins. Both scenarios check the scaling of two crabs, remove the first two players while moving, measure P3 and P4 independently and verify replacement ownership against the host trace.

Add `--extra-leases` to disconnect P3 and P4 in turn while holding a direction. Each peer resumes its ticket, moves in another direction, then leaves for a fresh player to take the seat. The test checks the three other players' ownership, verifies neutral controls through both absences and matches held commands against the three input generations per seat. It uses four diagnostic connections and one native host.

## Scene votes

`CANNOT SKIP` means this scene plays through. `CONTINUE` lets the party advance dialogue. `PAGE` covers one guide page. `SCENE` is a general ballot when the exact action is unknown. A `SKIP` vote requests a shortcut when the script allows it. Even a full count only confirms the vote.

Press Enter, Start or the bottom face button (PlayStation Cross, Xbox A, Switch B or mapped South) during a recognized scene to vote. Release Jump before voting. All connected, ready players must agree, including spectators. If someone leaves during a pending vote, the relay counts the remaining players' votes immediately. A join or reconnect requires everyone to vote again when the new connection becomes ready. An audience change after approval or during the ending or credits always requires fresh votes. The native host decides how the scene can finish.

Clients subscribing with `SCENES` receive host scene tokens. Send `SKIP tick token` for a complete scene snapshot on the current map. Each connection can contribute one vote to the current occurrence. A scene change, engine restart or gap in the stream clears the votes. Held seats and connections awaiting their first heartbeat have no vote. The relay writes `skip.txt` when the decision changes. A positive marker includes the decision tick, scene token, bare level name, ready mask and four actor identities. For scenes with a socket proof, `ski-vote.txt` binds that marker to the voting connections. Unanimous `VOTE` feedback follows publication; it does not confirm native playback has ended.

The optional `GATES` subscription delivers `EGATE tick 0|1` before its matching snapshot. A value of 1 means the encounter is waiting for a reserved survivor. The native client suppresses the team-wipe indication while that hold is active.

## Protocol

The private kit uses `JOIN 1 code` or `RESUME ticket 1 code` on each connection. The code combines the kit manifest fingerprint and the installed level data fingerprint. The packaged relay checks both before allocating a slot or consuming a held ticket. It sends `COMPAT 1` before a successful greeting and specific `ERROR` replies for failed checks. These fingerprints detect incompatible installations. They do not authenticate players. The plain diagnostic handshake remains available on an unconfigured relay.

TCP, IPv4, ASCII, one line per record. The server grants `ID 1` through `ID 4` according to capacity. A rejected connection receives `FULL` and closes. Clients submit controls for their own seat with `INPUT sequence mask`. Sequence numbers increase from 1 through 2147483647 independently per connection. The mask combines up (1), down (2), left (4), right (8), jump (16) and shoot (32). `INPUTX` accepts a 16-bit mask with bit 15 reserved for a pause vote. Send idle masks too. After 350 ms without a fresh valid input, the server resets the controls. At five seconds, it disconnects the client. Input lines over 64 bytes or bursts above 4096 bytes in a one-second window cause disconnection.

Native clients request `TIMED` on each connection. A relay that supports it answers `TIMED 1`. The client then sends `INPUTT sequence mask world_tick` using the 16-bit mask and its latest paired tick. It sends tick zero while waiting to enter play. An older relay ignores the request, so the client keeps using `INPUT` and `INPUTX`.

After `TIMED`, the client can request `HEADING`. A `HEADING 1` reply allows a final camera angle on `INPUTT`, encoded as one plus the unsigned 16-bit angle. The angle comes from the same foreground sample as the mask. A neutral release can carry its own angle. The relay preserves the original press angle for a retained jump and writes `sequence mask generation heading` only when the host emits `HEADING tick 1` with `SAMPLES` at that tick. Missing directions, unnegotiated clients and older engines keep the shorter mailbox formats.

On negotiated connections the relay accepts movement or a pause vote only for a playable frame it sent to that seat in the current engine run. It allows up to 45 ticks of lag, about 750 ms at 60 Hz. A frozen world stays current. Delayed actions from the previous map or a wiped encounter become neutral heartbeats. The same applies to an initial untimed heartbeat while the handshake is in flight. These neutral heartbeats can still ready a player for startup. Legacy peers retain the sequence and timeout checks above.

Native clients request `JUMPEDGES` after `TIMED`. They can send up to two early jump transitions in 50 ms. The relay wakes its input writer on each transition. If the release arrives before the engine reads the press, the relay retains one original command until the matching host read, three host ticks or 50 ms, whichever comes first. The matching read wakes the writer again so a waiting release can go out immediately. A change to another control cancels the retained press. The relay also drops it on pause, death, a scene, lost ownership or a map change.

Clients requesting `SAMPLES` receive `SAMPLE tick sequence`. A nonzero sequence refers to a command the relay published for this connection and the host read for this seat. The relay verifies the connection generation, which changes on resume. The client accepts a receipt only with its matching `STATE` and `WORLD`. With input sampling enabled it retains up to 32 fully sent commands for at most 45 host ticks. Matching the returned sequence and control mask retires the command and older coalesced sends. Gaps, warps over eight units and interruptions to control clear the history. The client still places the local hero at the host position without replaying inputs.

After the greeting a client can send `ROSTER` once to subscribe to seat occupancy. The low four bits represent the occupied seats. For example, `ROSTER 15` indicates four connected players. The host sends updates when a player joins or leaves, independent of which heroes have spawned. Subscribing does not renew the input timeout.

The host follows each roster with `NAME seat text` for every occupied seat in numeric order. Set your own label with `NAME text`. After trimming outside spaces, a label must contain 1 to 15 ASCII letters, digits, spaces, underscores or hyphens. Only roster subscribers receive name changes. Names are display labels, so use the seat number to distinguish duplicate names.

The relay writes the latest validated controls atomically to one input file per seat. The engine appends snapshots to `world.txt` or segmented storage under `world-ring`. The relay accepts bounded, increasing records up to 8192 bytes including the line ending. A client sees a world record only after its matching state.

```text
STATE tick x1 y1 z1 present2 x2 y2 z2
WORLD tick hp1 hp2 count truncated id,family,model,flags,hp,maxhp,x,y,z ...
```

Clients subscribing with `PLATFORMS` may receive one host record between `STATE` and `WORLD` for the same tick. The format is `PLATFORM tick count id,xx,xy,xz,yx,yy,yz ...`. Each unique object ID has two local axes quantized to signed integers from −32767 to 32767. The limits are 160 records and 8192 bytes per line. A complete baseline replays this companion in the same order. The native client publishes it only when the matching world arrives. A world without a companion clears earlier axes.

Roster subscribers can also receive `LIFE tick dead_mask seconds` before the matching state. The four low bits mark dead players one through four. The host supplies the countdown in whole seconds from 0 to 10.

Set `OSO_AIR_HUD=1` on a native client to show its own remaining whole air points below the health gauge while below full. `LOW AIR` starts below 50. This status works with names hidden. A client requests `AIRHUD 1` after `ROSTER`, `GENERATIONS`, `ACTIVE` and `TIMED` on every connection. A supporting relay replies `AIRHUD 1 owner generation`. Only this socket can receive `AIR tick seat owner generation points 300` before its matching `STATE`. The internal `AIRDATA` record has four owner/generation/points/limit groups, all zero when absent. Missing data clears the status at the next paired world; an older relay or engine leaves it hidden. The client never supplies air values.

The `FLAGS` and `CELLS` subscriptions deliver registered host script data before the matching state. `CELLS tick` carries exactly 45 unsigned 32-bit decimal values for the integer array in World field 42. A guest applies the array only at the matching paired tick and outside pending map changes or restarts. A guest cannot send array values back to the host.

An unavailable hero has HP -1. A world snapshot carries up to 192 entities. Truncation and rotating subsets mean a missing entity does not imply removal. The relay caches a complete snapshot for `BASELINE` and checks map boundaries before replay. The native host supplies campaign state.

Clients subscribing to both `DETAILS` and `WREF` can receive `WREF tick base hp1 hp2 count truncated rows...`. A dot replaces a byte-identical entity at the same ordinal in the preceding world. A changed position, holder or release field sends the entire row. Bootstraps, map changes, missed ticks and each 60th tick carry full worlds. A guest with the wrong base reconnects for a fresh snapshot. Other records keep their usual order. Each relay poll groups available bytes into writes of up to 16 KiB, flushing before vote updates without waiting for another world.

## Lost controls and reconnects

The guest shows `WAITING FOR HOST` when no fresh playable snapshot has arrived for 600 ms. A one-way problem can instead keep showing fresh poses while commands fail to reach the host. Once the current lease has a real input receipt, five or more newer completed writes and 1.2 seconds without receipt progress trigger `INPUT DELAY - WAIT`. The guest continues sending neutral heartbeats. It resumes movement after a heartbeat sent during the suspension is acknowledged and a fresh foreground input sample arrives. A held Jump requires release. Older hosts without sample receipts do not use this detector.

`RECONNECTING P2 - 7S` shows the guest's seat and remaining retry time. The server independently starts its eight-second reservation when it detects the loss. `SEAT RESTORED - WAITING` means the new connection has confirmed its lease and still needs a playable world. If retries expire, the guest clears the proof and controls and returns to the menu. A new Connect is an explicit new session.

## Test

Run `python -B -m qa.latency_loopback` from an x86 Visual Studio developer shell for a paced WinSock test. It withholds only the guest's control records, checks recovery on a neutral receipt, restores the seat once and then withholds all subsequent handshake replies through retry expiry.

An x86 Visual Studio developer shell can run `python -B -m qa.network_soak --players 4 --rounds 3` on loopback. This starts real WinSock guest fixtures against the relay with synthetic 180-entity frames, delayed data, a corrupt reference stamp, a cut connection during transfer and stale seat ownership. It checks each seat's angle and input lease, including jump release across recovery. Use `python -B -m qa.world_load --native CAPTURE.world.log` to compare a recording with its decoded replay. Replay totals omit TCP headers and session setup.

```powershell
python -B -m unittest net.test_live_sessions net.test_net net.test_capacity net.test_reconnect net.test_party net.test_world_ring -v
python -B -m unittest net.test_input_timeline qa.test_input_edges qa.test_input_samples
```

These tests exercise TCP and a temporary runtime fixture. They do not prove gameplay or rendering. For automation, `python -B net/server.py FRESH_OSO_DIR 0` runs only the transport, prints `READY` with its assigned port and skips existing bytes in the append-only world file. Start the engine separately after the relay is ready. Each game run needs a fresh private directory and a new relay.

For a native four-client transfer, run `python -B qa/campaign_live.py --four --sample-taps --require-delivery`. The runner checks the scheduled capture count, input history and measured local corrections. To recheck a completed recording, point `python -B qa/input_edges.py RUN_DIRECTORY --require-delivery` at its numbered folder. Each captured one-step tap must produce one jump transition from clear to pressed on consecutive host `KEYS` frames, with the same seat, generation and acknowledged sequence. Omit `--require-delivery` to measure loss.

The Windows loopback run in `buildlogs/evidence/campaign-6ekur371/1` delivered 14 of 14 taps on each seat. The earlier `campaign-3igzg51b/1` missed one of 56 when three consecutive host reads still showed the previous input. In the later run all 4,771 measured local placements matched the host after correction, including repeated guest steps.

### Tracking a missing input

Use `python -B qa/p2_combat_live.py --guardian-loop --input-audit` for the diagnostic route. For other local host sessions, set `OSO_INPUT_AUDIT` to an existing, empty directory. The relay and native host append separate logs across level changes. They use Windows performance counter timestamps in nanoseconds and omit names, connection tickets and network addresses.

| Log | Record | Meaning |
| --- | --- | --- |
| relay.input.log | `RECV ns seat generation seq mask world_tick source_tick reason` | Original input before pause or stale-frame filtering. Untimed input has source tick zero. |
| relay.input.log | `COMMIT ns seat generation seq mask world_tick written_generation reason` | Successful mailbox replacement. A newer input may supersede a receipt before publication. Legacy mailboxes have written generation zero. |
| native.input.log | `POLL ns seat seq generation mask age reason error` | One native read. The mask is the parsed value, including on expiry. An unreadable record has zero sequence, generation and mask. |
| native.input.log | `FRAME ns world_tick` | End of a group of reads. Compare the last read for each seat with the matching host `KEYS`, `LIFE`, `OWNERS` and `SCENE` records. |

On Windows a sharing violation during atomic replacement triggers one immediate fresh open. A successful read with error 13 indicates recovery on that attempt. A failed open, invalid record or I/O error releases the input, as does a sequence that reaches age 15. The read never substitutes a previous mask. A missing poll can also mean a seat was inactive or a scene prevented polling.

### When large corrections occurred

The table counts pre-placement differences over one world unit out of all measured seat and tick pairs. It uses the first guest correction per seat per host tick. The native hero trace and animation identify the opening. The forced transfer followed tick 120, so Water_10 frame 184 corresponds to host tick 304.

| Host phase | Earlier run | Later run |
| --- | ---: | ---: |
| Opening through tick 303, hero reflex 14 and clip 125 | 489 / 652 | 509 / 675 |
| Handoff from tick 304 until the first return to reflex 4 | 3 / 106 | 1 / 190 |
| Gameplay from reflex 4 onward, starting at ticks 346 and 380 respectively | 0 / 1,729 | 0 / 1,344 |

All four large handoff corrections occurred at tick 305. Neither run showed an explicit party lock. Host `SCENE`, `EGATE` and `LIFE` stayed clear. For 86 of the 1,002 large corrections, native `MOVE1` confirmed active clone controls matching `KEYS`. The hero's opening state alone cannot establish that all guests were locked. These local runs establish neither the gameplay outcome of each press nor the safety of input replay.

## Campaign sessions

Use `--campaign progress.json` for a host-owned campaign or `--level Morb_00` for a temporary campaign. Keep companion checkpoint files with the save.

The relay sends `LEVEL` followed by the first eligible tick and installed map name before the first snapshot for that map. An optional group of three decimal bytes supplies the previous ID, exit ID and global map counter. Two additional unsigned 16-bit values can specify the submap and entry. For example, `LEVEL 100 Water_10 1 2 3 4 5` uses `Water_10` for installation checks and `Water_10$4$5` as the engine load request. The client waits for a complete paired snapshot before loading.

### Credits and completion

The host can carry a reviewed scene exit into the credits process. A `# CREDITS source group target` directive must identify exactly one `SCENE_TO_EXIT` rule. The native engine writes `exit-proof.txt` only for natural exits. The supervisor checks both map names and the final paired tick against the accepted transfer. The next engine receives the reviewed entry once.

An accepted credits dismissal awards completion only if the host also observed a natural transfer into the preceding scene map in this campaign. A direct diagnostic start on that scene can dismiss the credits cleanly without a victory. A valid earned dismissal must match the final paired frame and group in both `credits-dismissed.txt` and `campaign-complete.txt` before the host announces `COMPLETE` or writes the campaign's `.complete.json` file.

Keep the optional `.ending` companion beside a saved campaign. The host writes it only after confirming the first paired snapshot on the ending scene or earned credits map. It binds that transition to the campaign ID, revision, current and previous level, entry and reviewed credits rule. Restarting the host there preserves eligibility and uses the latest valid checkpoint tick when available. Forced transfers, wipes, mismatches and completion clear the evidence. Older saves still open, and visit history alone never grants victory.
