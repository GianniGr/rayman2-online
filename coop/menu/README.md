# Multiplayer menu

The Windows client uses the game's own main menu and in-game pause menu. Press Escape during gameplay to open the pause menu. Open **Options → Video → Port Options** for the port settings, including **Graphics**. **Port Options** sits between **Toggle Fullscreen** and **Luminosity**. Back returns to Video with Port Options selected. The labels added to Multiplayer are English.

In the private kit, **Play.cmd** runs the game and supervises an optional hidden server. **Multiplayer** opens the same page in the main menu and during solo play. Once connected it shows the party roster and **Disconnect**.

### Host Game

Select **Host IP** to cycle between private adapters and local loopback. Share the selected IPv4 address with your guest. **Host Game** shows three campaign slots. Before selecting a slot, press Enter on **Max Players** to cycle between 2 (default), 3 and 4, including the host. Continue the existing Story in slot 1 or select an empty slot for a new campaign. Slots 2 and 3 use separate files. The host can play alone before a guest joins. Disconnecting or closing the host game shuts down its server. The separate Server.cmd workflow still works independently.

Solo New Game and Load Game use the temporary single-player profile. Starting a host from Settings loads the selected co-op campaign, leaving that solo session. Only the server writes the shared campaign. Copy the full coop-saves directory when moving between builds.

### Join Game

1. Select **Multiplayer** then **Join Game**. Highlight **IP** and type the server's dotted IPv4 address. The default is `127.0.0.1` for a server on the same PC. Select **Port** and type a port if the server uses a value other than `28772`.
2. The first digit replaces the default. Use Backspace to remove a digit or Delete to clear the field. Confirm a field to replace its current contents on the next keystroke.
3. Optional steps include editing **Display Name** and toggling **Nameplates**. Select the name row and type up to 15 letters, digits, spaces, underscores or hyphens using US keyboard positions. Press Enter or move to another row to apply. The menu shows uppercase text and stores the original case. Delete and confirm to use the default player name.
4. Select **Connect**. Use **Cancel** or Escape while waiting. The client waits for a seat and a paired game snapshot before loading the host's current level. Older hosts that send no level information default to `Morb_00`. Connecting from a paused game leaves your current level and discards unsaved progress. Save before connecting.
5. In a session, go to **Multiplayer** to see who is connected. The local seat is marked **YOU**. A vacant seat shows **EMPTY**. Name changes update the roster when the server sends them back. Choose **Disconnect** to return to the main menu. After an unexpected connection loss, a client with a reserved seat attempts to rejoin and reloads the host's current level on success.

Online sessions block the game's slot save, load and erase actions and automatic progress writes until the main menu returns. The name and nameplate preference use a separate profile. These guards were reviewed in code. The regression runs use private copies of game data and do not test a real save slot.

Install via the kit installer in a disposable checkout. Keep `R2_ADVANCED_SETTINGS` on. The menu uses the network functions declared in `Rayman2.exe/src/oso_net.h`. The rendering client needs a graphics driver. Use a separate null-renderer build for the following checks.

## Reproduce the menu checks

From the kit directory, with `patched` pointing to the instrumented null-renderer checkout, run each command. A clean profile with no save slots is assumed. The test scripts use the game's regression keyboard and create a private test copy of the game data for each run.

```powershell
python -B menu/test_menu.py patched
python -B menu/test_menu.py patched --full
python -B menu/test_menu.py patched --cancel
python -B menu/test_menu.py patched --invalid
python -B menu/test_menu.py patched --options
python -B menu/test_menu.py patched --profile
python -B menu/test_menu.py patched --waiting
python -B menu/test_menu.py patched --pause
python -B menu/test_menu.py patched --disconnect
python -B menu/test_menu.py patched --drop
python -B menu/test_menu.py patched --online
python -B menu/test_menu.py patched --campaign
```

The tests use a loopback stub on an ephemeral port. The script types that port and the IPv4 address in the real menu. The tests check the native action trace, socket acceptance and engine level. Additional checks cover name changes, label settings, a roster update, both local seat assignments, the first snapshot requirement and disconnects. The pause test compares the engine's level clock before and after the same level reloads. A null renderer cannot verify the appearance of text, and the stub does not simulate gameplay.

The default test checks the legacy handshake. The campaign case sends a synthetic initial level, team restart and transition, including repeated level announcements. During an online session, the host determines the destination. The client suppresses local AI map changes until it returns to the main menu.

An announced destination may include a submap and entry. The client compares bare map names for gameplay and retains the complete destination for loading. A same-map restart forces the normal reload path so the existing world cannot survive a wipe. The standalone `menu/test_destination.c` fixture checks the request length, suffix bounds and exact bare-name match.

The regression harness enables the page via `R2_REGRESS_ADVSET=1`. Its optional `OSO_MENU_TRACE` log includes typed addresses and names. The tests use temporary logs. Leave tracing unset for normal play.
