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

## Lobby and solo starts

`READY` means the server is listening. Open **Multiplayer → My Server** to
preview seats, then **Join** to connect on loopback. Guests use **Join Game**.
**Ready** belongs to a connection. The owner chooses **Start Game** once all
occupied seats are active and ready. Closing the game leaves the dedicated
server running. Empty seats can join after the game starts.

**Players** sets capacity (2–4, including the host). RayTogether v0.1.6 uses
its embedded bridge to request a one-player start only when
`LauncherLobby.solo_confirmation is True` in the installed game. For older
packages it requests two players. The `--launcher-v1 server` command above
and standalone `Server.cmd` still require two players to start.

The in-game **Host Game** option opens a lobby first. Here and on a compatible
RayTogether server, choosing **Start Game** with only the owner present asks
“Are you sure you want to play alone?” **No** is preselected and keeps the
lobby open. **Yes** sends `LOBBY ALONE`. The relay accepts it only while the
owner is alone. A regular `LOBBY START` requires company, even if a guest
leaves while the request is in transit. Leaving a game hosted through
**Host Game** also stops its server.

## Updating the kit

The mod owns display and audio preferences outside the replaced kit at
`%LOCALAPPDATA%\RayTogether\Rayman2\<profile>.ini`. Stop the game and server
before updating. Keep `coop-saves` and its backups together, omitting
`*.host.lock`. Preserve `profile-<id>.txt` (letters and digits in the ID),
`controllers.txt` and its numbered or unnumbered `.bak` backups, and
`server-ip.txt`. Leave `*-link.txt` in the old installation. These local
diagnostics can include server message fragments, addresses and exit details.
Exclude them from transfers and issue reports.
