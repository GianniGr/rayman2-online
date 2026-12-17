# Remote player names

The native HUD draws up to three living teammates after the gauges. Each label requires a paired snapshot for the current map, an active remote seat, a valid actor and enabled labels. The local seat keeps its original hero and regular gauge. F6 changes the spectator camera without assigning the spectator another player's gauge.

The code projects a point 2.25 game units above the actor through the scene camera. It submits glyphs using the HUD camera and the installed game's family 7 text table. The Windows OpenGL client uses cached Segoe UI text with a dark backing after the HUD draw list. The legacy fallback maps letters to capitals. Names are limited to 15 characters. Spaces leave gaps. No font or image data is distributed. Labels are hidden behind the camera and outside the viewport. The HUD does not test occlusion by walls.

Set the client environment variable `OSO_LABEL_TRACE` to an absolute path for a fresh writable file to record visible label submissions. Each line contains the remote seat, actor coordinates, projected head anchor in scene pixels, requested label center in HUD pixels and submitted glyph count.

```text
LABEL seat worldX worldY worldZ headX headY centerX centerY glyphCount
```

In the Windows OpenGL client, `OSO_HUD_LOG` records the virtual viewport and the final rectangle submitted for each line. Opening notices and countdowns receive priority. The renderer keeps overlays clear of the top-left health gauge and top-right Lum and cage counters. It places overlapping names at the nearest free vertical positions. A line with no space is omitted. Seat zero denotes status text. Each client needs a separate log. The last field may contain spaces.

```text
VIEWPORT frame width height
HUD frame seat hp maximum left top width height text
CAMERA epoch tick local roster dead placed mode target
```

Set `OSO_CAMERA_LOG` to capture the second format. Camera modes 0 through 4 mean waiting, local, following, scene and wipe. A target of zero leaves the native camera in control. HUD frames count eligible draw passes on that client. Camera ticks use the host snapshot clock, so the two counters may differ. Verify actual pixels against backbuffer captures as well as reading these logs.

Local tests used the Windows hidden renderer on Morb_00 with stubbed seat, roster and name responses, and the real second actor, game data and draw functions. Seat 1 displayed six submitted glyphs for Gianni on 360 frames. Seat 2 submitted nine for ABC_123-Z on 360 frames. Disabled labels produced zero trace records. A debug run confirmed that the game projected the six glyph quads above the actor. These checks cover geometry and submission. OpenGL backbuffer captures subsequently verified the remote name and the countdown in gameplay.

## Respawn status

The HUD reports the server's death mask and countdown even if player names are hidden or the other player is off screen. The timer appears at the top center of the HUD, independently of the remote actor's projected position.

- A dead player sees their seat and RESPAWN 10 through RESPAWN 1. Survivors see the lowest numbered dead seat.
- A zero countdown shows SPECTATING while the host waits for a safe landing or an encounter to end.
- A new player joining a locked boss fight or scripted encounter spectates until it ends. An original living player can resume on the same seat while the relay holds its reservation. An original dead player remains a spectator.
- WAITING FOR TEAMMATE appears when the only surviving fighter is disconnected and the relay still holds their eight-second reservation. Returning in time resumes the fight. A confirmed wipe or expiry with no survivors triggers TEAM WIPE and checkpoint recovery.
- Menus and recognized scenes hide overlays. Join notices operate independently of the nameplate setting.

Set OSO_TIMER_TRACE to an absolute output filename to record the following data for each status submission. The client does not run its own timer.

```text
TIMER localSeat deadMask seconds centerX centerY glyphCount displayedText
```

A hidden test with scripted API results exercised 23 status strings on each seat. Both seats emitted the same 249 status records apart from the local seat number, with correct glyph counts. Names were disabled on seat one and enabled on seat two. A separate forced in-game menu test suppressed all timer and name submissions.

Run `python -B qa/renderer_live.py` from the kit for the hidden Morb_00 OpenGL check. The native client joins as P2 with three diagnostic peers. The audit checks the HUD log for notices, names and nonoverlapping rectangles, then checks the captured framebuffer for three remote health bars with matching colors and fill fractions. Add `--death` to force a P2 death, verify the full local countdown and check that F6 visits P1, P3 and P4 in order before returning to P2. This check uses a private desktop and temporary profile. It does not exercise a boss fight.
