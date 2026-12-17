# RayTogether integration v1

Run the packaged `launch.py` with the kit as its working directory. Arguments
after `--launcher-v1` match RayTogether's bridge: pass each as a separate
argument, without a shell. Use unbuffered Python with the kit on its import
path. For older packages keep the r23 bridge; v1 is available when the
verified `launch` module exports a callable `launcher_v1`.

```text
python -B -u launch.py --launcher-v1 slots
python -B -u launch.py --launcher-v1 play GAME
python -B -u launch.py --launcher-v1 server GAME ADDRESS PORT CAPACITY SLOT STOP IDENTITY
```

`slots` prints a single JSON array, in slot order 1–3. An optional game
argument is ignored. No setup, saves or repair writes occur. `State` is
`new`, `continue`, `complete` or `unreadable`. Only the first two are playable.
Saved stories include `Map`, `Level`, `Identity`, `Saved` (Unix seconds) and
`Lums` (Yellow Lums out of 1,000 or null when unavailable). Use `Identity`
unchanged when resuming, or `new` for a fresh slot. The mod rechecks the
selection before hosting. Don't infer story completion from Lum counts.

`GAME` is the GOG folder or executable. `play` waits for the supervised game.
`server` uses a separate process. Pass the selected private IPv4 address
or `127.0.0.1` for local-only play, a fixed port (1–65535), capacity 2–4,
and slot 0 for Quick Play (identity ignored) or 1–3 for Story. Both sockets
share a single roster. Wait for `READY <port>` before joining. Create the
unique, initially absent `STOP` file to request shutdown and wait for exit
before updating. Keep all other output visible in the console. Nonzero exit
means failure; do not silently retry with an empty slot or a different IP.

The dedicated lobby is available through both the original bridge and v1.
READY means listening, not playing. The host opens Multiplayer > My Server
to preview seats, then Join to connect on loopback. Guests use Join Game.
Ready is a per-connection vote, independent of input heartbeats. Start Game
requires the loopback owner, at least two active players, and unanimous
readiness among occupied seats. A new connection starts unready. Late joins
after Start enter the current session. Closing the game does not stop it.
Server.cmd and game-owned hosts keep their automatic start rules.

The mod owns display and audio preferences outside the replaced kit at
`%LOCALAPPDATA%\RayTogether\Rayman2\<profile>.ini`. Continue to migrate
`coop-saves`, `profile-*.txt`, `controllers.txt` and `server-ip.txt` when
replacing the kit.
