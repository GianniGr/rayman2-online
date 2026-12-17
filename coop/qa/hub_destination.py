"""Read-only Mapmonde selection audit. Never infer earned provenance from a probe.

python -B -m qa.hub_destination SELECT --source HUB [--restart RESTART]
    [--earned-from CHECKPOINT [--first-cage ORIGIN]] [--replay]
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
from typing import NamedTuple

from campaign.compile_events import parse_trace, require
from net.campaign import Campaign
from net.checkpoints import HEADER, read_ledger, registered_awards, valid_entry, weighted_items
from net.host import recovery_report
from net.progress import Progress
from net.protocol import frame_key
from qa import hub_controls
from qa.checkpoint_live import world_fields
from qa.controls_live import Frame, motion


class Door(NamedTuple):
    mode: str
    level: str
    marker: int
    unlock: int
    position: tuple


# Retail Mapmonde.sna (SHA256 4b2296601b5674de8c4f1893ad89bb07f6a50de7dbdb2cc7e0df62a0c55d4087).
# StandardGame 0xc99 / 0x1009: (11,12,12/13), YAM_Pastille_Learn10/30.
# Positions at 0xb99 / 0xf09 match the native 14 -> 13 dialogue traversal.
ONWARD = Door("select", "learn_30", 14, 961, (-9.0051136, -29.7953529, -7.85974789))
REPLAY = Door("replay", "learn_10", 13, 960, (-4.54568195, -17.8530102, -7.85974789))
AWARDS = {((uid, 9, 19), 1) for uid in (22, 23, 24, 47)} | {((81, 9, 13), 1)}
MARKER = "DIAGNOSTIC-SYNTHETIC.txt"
OPPOSITE = {1: 2, 2: 1, 4: 8, 8: 4}
SETTLE = 45
PULSE = 18
RELEASE = 30
# The pre-reversal Learn_30 deposit is still a valid staging source for
# qa.learn30_route. Only its original campaign and movement receipt qualify.
ARCHIVED_DEPOSIT = ("72802d8330a8a1cfbd9603cd4d4cb8c686bba0ecb9c0d3607decb20f0cda1cd5",
                    "a564adbd68df86748f2a012a82af37c3fecc4c0cfcd78c62cee641e0c9fad1e4")


def opening_release(visit):
    """The hub landing runs with SCENE=0. Wait for the hero's actual reflex handoff."""
    reflex = [(t, key[5:]) for _, t, key in visit["rows"] if key[1:5] == (1, 0, 0, 1)]
    # Both doors perform the same staged flight; the landing tick varies.
    # A full Learn_10 restore can instead run its opening internally.
    require(len(reflex) >= 5 and [edge for _, edge in reflex[:5]] in (
        [(1, 14), (14, 5), (5, 3), (3, 1), (1, 4)],
        [(1, 14), (14, 4), (4, 3), (3, 1), (1, 4)]),
        "Missing native hero opening/release")
    release = reflex[4][0]
    require(reflex[0][0] < reflex[1][0] and reflex[2][0] < reflex[3][0] == release,
            "Invalid native opening order")
    return release


def reversal(first, second):
    """Opposed buttons alone can coincide with a scripted flight or continued drift."""
    def delta(m):
        return tuple(b-a for a, b in zip(m["start"][:2], m["end"][:2]))
    a, b = delta(first), delta(second)
    return (OPPOSITE.get(first["mask"]) == second["mask"] and
            min(math.hypot(*a), math.hypot(*b)) >= .25 and
            sum(x*y for x, y in zip(a, b)) <= -.6*math.hypot(*a)*math.hypot(*b))


def guests_idle(start, frame):
    return all(math.dist(a[:2], b[:2]) <= .02 for a, b in zip(start.xyz[1:], frame.xyz[1:]))


def staged(folder, source, mode):
    probe = json.loads((folder/"probe.json").read_bytes())
    require(probe["mode"] == mode and probe["source"] == source.name, "Wrong probe or source")
    synthetic = source.name.startswith("diagnostic-") or (source/MARKER).is_file()
    require(probe["synthetic"] is synthetic and (folder/MARKER).is_file() == synthetic and
            (synthetic or not folder.name.startswith("diagnostic-")), "Inconsistent synthetic label")
    files = {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
             for p in source.glob("campaign.json*") if p.is_file() and not p.name.endswith(".lock")}
    require("campaign.json" in files and probe.get("files") == files, "Staged campaign hash mismatch")
    require(not any((folder/name).exists() for name in ("wipe.txt", "campaign-rules-error.txt")),
            "Wipe or campaign error during probe")
    if probe.get("inventory"):
        hub_controls.check_inventory(folder)
    return synthetic


def inventory(cages, cells, *, rescues=()):
    require(cages == 2+len(rescues) and len(cells) == 45 and all(
        cells[(key-1)//32] & (1 << ((key-1) % 32))
        for key in (840, 841, 1133, *range(1396, 1401), *rescues)), "Missing cage, Lum or completion flag")


def saved(folder, replay=False, *, checkpoint_rescues=()):
    path = folder/"campaign.json"
    game = Campaign(path, None, inspect=True)
    report = recovery_report(path, game)
    require(report["campaign"] == "campaign" and report.get("entry") == "primary" and
            not report["pending_ledger"], "Missing primary campaign, entry or ledger commit")
    slot = Progress.for_campaign(path, game.revision)
    entry = slot.entry_data(game.level)
    require(slot.entry_sha256 == hashlib.sha256(entry).hexdigest(), "Unbound campaign entry")
    ledger = read_ledger(path, game.campaign_id, "Learn_10")
    require(weighted_items(ledger) == AWARDS, "Changed Learn_10 Lum ledger")
    record = slot.candidate(game.level, 0xffffffff)
    if replay and record:
        require(game.level.lower() == REPLAY.level and weighted_items(record[2]) == AWARDS,
                "Changed replay checkpoint grants")
    require(not checkpoint_rescues or (record and not replay and
            registered_awards(record[2]) == {840, 841, *checkpoint_rescues}), "Wrong checkpoint rescues")
    for data in (entry, record[2]) if record else (entry,):
        require({840, 841} <= (registered_awards(data) or set()), "Missing saved cage ownership")
        values = {k: int.from_bytes(v[-1], "little") for k, v in world_fields(data).items()}
        inventory(values[46], [values[f"42[{i}]"] for i in range(45)],
                  rescues=() if data is entry else checkpoint_rescues)
        if replay:
            phase = (0, 4) if game.level.lower() == "mapmonde" else (2, 0)
            require((values[6], values[45]) == phase and values["42[43]"] == 16252928
                    and values["42[26]"] == 384, "Wrong counter phase or changed collectible words")
    return game, entry, ledger, record


def committed(folder, before, after, tick, door):
    hub, incoming, ledger, _ = before
    game, entry, carried, _ = after
    target = door.level
    revisiting = target in {v.lower() for v in hub.visited}
    history = hub.visited if revisiting else hub.visited+(game.level,)
    require(hub.level.lower() == "mapmonde" and (hub.previous or "").lower() == "learn_10" and
            revisiting == (door == REPLAY) and game.level.lower() == target and
            game.previous == hub.level and game.campaign_id == hub.campaign_id and
            game.revision == hub.revision+1 and game.visited == history,
            "Not the next committed campaign visit")
    require(ledger == carried, "Replaced Learn_10 ledger")
    require((folder/"checkpoint-state.entry").read_bytes() == incoming and
            registered_awards(incoming) <= registered_awards(entry), "Wrong incoming hub state or lost ownership")
    require(valid_entry(entry, game.level, tick) and entry == (folder/"checkpoint-state.exit").read_bytes(),
            "Saved entry differs from native departure")
    require((folder/"transition.txt").read_text().lower().split() == [str(tick), target] and
            (folder/"exit-proof.txt").read_text().lower().split() == [str(tick), "mapmonde", target, "0"],
            "Wrong native transition or exit proof")
    boundary, *values = map(int, (folder/"transition-entry.txt").read_text().split())
    require(boundary == tick and tuple(values) == game.entry, "Wrong native map entry parameters")


def visits(folder, door, restart=False):
    paths = sorted(folder.glob("*.trace"))
    require(paths, "Missing native trace")
    result = []
    for path in paths:
        raw = path.read_bytes()
        visit, = parse_trace(raw)
        require(raw.startswith(b"VISIT ") and visit["rows"], "Missing native visit")
        result.append(visit)
    if not restart:
        exit_event = result[0]["boundary"]
        require(result[0]["level"].lower() == "mapmonde" and exit_event and
                exit_event["event"] == "EXIT", "No native Mapmonde EXIT")
        require(exit_event["target"].lower() == door.level, "Wrong selection: "+exit_event["target"])
    require(len(paths) == (1 if restart else 2) and result[-1]["level"].lower() == door.level and
            result[-1]["boundary"] is None, "Missing or interrupted destination visit")
    return paths, result


def clocks(paths, first, last, boundary, door):
    """Relate native AI ticks to the continuous wire timeline, across engine launches."""
    clock = {}
    for path in paths:
        previous = 0
        with path.with_suffix(".interaction.log").open() as stream:
            for line in stream:
                if door == REPLAY and line.startswith("CAGE_GRANT "):
                    raise ValueError("Unexpected fresh cage grant during replay")
                if not line.startswith("LEVEL "):
                    continue
                _, wire, native, level = line.split()
                tick, local = int(wire), int(native)
                if tick > last:
                    break
                expected = "mapmonde" if tick <= boundary else door.level
                require(tick == first+len(clock) and local > previous and level.lower() == expected
                        and (path == paths[-1]) == (tick > boundary), f"Invalid LEVEL clock at {tick}")
                clock[tick] = previous = local
    require(last in clock, "Truncated LEVEL clock")
    return clock


def host_frames(stream, first, last):
    parts = {}
    tick = first
    for raw in stream:
        if tick > last:
            break  # The host can run ahead of the common peer watermark at shutdown.
        key = frame_key(raw)
        require(key and key[1] == tick and key[0] not in parts, f"Bad host frame at {tick}")
        parts[key[0]] = raw.split()[2:]
        if key[0] == b"WORLD":
            yield parts
            parts = {}
            tick += 1


def wire(rows, stream, first, boundary, door, ledger, counter_tick=0):
    """The probe emits a row only after equality of all four StoryPeer samples."""
    last = first + len(rows) - 1
    require(last >= max(first, boundary+1)+45, "Short destination capture")
    owners = None
    markers = {}
    frames = []
    credit = HEADER.unpack_from(ledger)[3:6] if door == REPLAY else None
    restored = False
    if credit:
        require(credit == (5, 0, 5), "Unexpected Learn_10 departure credits")
    for tick, (row, host) in enumerate(zip(rows, host_frames(stream, first, last)), first):
        t, level, scene, xyz, held, sent = row
        expected = "mapmonde" if tick <= boundary else door.level
        require(type(t) is int and t == tick and isinstance(level, str) and level.lower() == expected and
                type(scene) is int and all(len(m) == 4 and all(type(k) is int and 0 <= k <= 65535
                for k in m) for m in (held, sent)) and (not scene or not any(sent)),
                f"Invalid common wire frame at {tick}")
        require({b"STATE", b"EXTRA", b"KEYS", b"OWNERS", b"LIFE", b"EGATE", b"SCENE"} <= host.keys(),
                f"Incomplete host roster at {tick}")
        state, extra = host[b"STATE"], host[b"EXTRA"]
        points = [list(map(float, p)) for p in (state[:3], state[4:], extra[1:4], extra[6:9])]
        leases = list(map(int, host[b"OWNERS"]))
        owners = owners or leases
        require(leases == owners and min(leases) > 0 and len(set(leases)) == 4 and
                state[3] == b"1" and extra[0] == b"12" and host[b"LIFE"][0] == b"0" and
                points == xyz and list(map(int, host[b"KEYS"][:4])) == held and
                int(host[b"SCENE"][0]) == scene, f"Host/peer disagreement or lost seat at {tick}")
        # Native teardown can omit the two World records on the EXIT tick.
        if tick != boundary or b"FLAGS" in host or b"CELLS" in host:
            require(b"FLAGS" in host and b"CELLS" in host, f"No live inventory at {tick}")
            inventory(int(host[b"FLAGS"][3]), list(map(int, host[b"CELLS"])))
            if credit:
                phase = (b"0", b"4") if tick < counter_tick else (b"2", b"0")
                require((host[b"FLAGS"][0], host[b"FLAGS"][2]) == phase and host[b"CELLS"][26] == b"384" and
                        host[b"CELLS"][43] == b"16252928", f"Changed earned grants at {tick}")
        if credit and tick > boundary:
            live = tuple(map(int, host.get(b"CREDIT", ())))
            # The native entry applies the actor ledger after player state.
            # No input or credit regression is valid before or after that handoff.
            if live == credit:
                restored = True
            else:
                require(not restored and live == (0, 0, -1) and not any(held) and not any(sent),
                        f"Missing or changed Learn_10 replay credit at {tick}")
        if tick < boundary and held == [16, 0, 0, 0]:
            for actor in host[b"WORLD"][4:]:
                fields = actor.split(b",")
                if fields[:3] == [str(door.marker).encode(), b"pastille", b"YAM_Pastille"]:
                    position = list(map(float, fields[6:9]))
                    if (int(fields[3]) & 5 == 4 and fields[4:6] == [b"0", b"0"]
                            and math.dist(position, door.position) < .001
                            and math.dist(points[0], position) < .001):
                        cell, bit = divmod(door.unlock-1, 32)
                        markers[tick] = bool(int(host[b"CELLS"][cell]) & (1 << bit))
        # Mapmonde's special avatar has zero HP. The onward stage uses regular heroes.
        alive = tick <= boundary or min(map(int, (*host[b"WORLD"][:2], extra[4], extra[9]))) > 0
        playable = not scene and host[b"EGATE"] == [b"0"] and alive
        frames.append((Frame(t, points, held, list(map(int, host[b"KEYS"][4:8]))), sent, playable))
    require(len(frames) == len(rows), "Truncated host stream")
    require(not credit or restored, "No native Learn_10 replay credit")
    return frames, markers, owners


def selection(visit, events, clock, frames, markers, door):
    tick = visit["boundary"]["tick"]
    calls, confirmations = [], []
    for line in events:
        if " eProc_ChangeMap " in line:
            calls.append(line.split())
        elif " eCond_JustPressedBut 1" in line:
            level, local, actor, _, _, value = line.split()
            if level == "Mapmonde" and actor == "84" and value == "1":
                confirmations.append(int(local))
    require(len(calls) == 1 and calls[0][:3] == ["Mapmonde", str(clock[tick]), str(door.marker)],
            "Wrong or repeated native map request")
    edges = [(t, key[5:]) for _, t, key in visit["rows"] if key[1:5] == (34, 12, 13, 0)]
    require([edge for _, edge in edges[-2:]] == [(2, 4), (4, 5)] and
            edges[-2][0] < edges[-1][0] <= clock[tick], "Missing native selection sequence")
    marker = [(t, key[2:]) for _, t, key in visit["rows"] if key[1] == door.marker and not key[4]]
    require(marker and marker[-1][1] == (11, 12, 0, 2, 3) and
            edges[-2][0] <= marker[-1][0] <= clock[tick], f"Missing marker {door.marker} selection edge")
    jump = next((t for t in markers if clock[t] == edges[-2][0]), None)
    require(jump and frames[jump-1][2] and any(sent == [16, 0, 0, 0]
            for _, sent, _ in frames[max(0, jump-46):jump-1]), f"No P1 Jump on marker {door.marker}")
    require(markers[jump], f"Missing live key {door.unlock} on Jump")
    presses = {clock[t] for t in range(2, jump) if frames[t-1][0].held == [32, 0, 0, 0]
               and not frames[t-2][0].held[0] and any(sent == [32, 0, 0, 0]
               for _, sent, _ in frames[max(0, t-46):t-1])}
    require(len(confirmations) == 6 and confirmations == sorted(set(confirmations)) and
            presses.issuperset(confirmations), "Missing six Murfy confirmations before selection")
    if door == REPLAY:
        up = [1, 0, 0, 0]
        travel = [f for f, _, free in frames[:jump-1] if free and f.held == up and
                  clock[f.tick] > confirmations[-1]]
        require(len(travel) >= 3 and math.dist(travel[0].xyz[0], ONWARD.position) < .001 and
                any(sent == up and clock[f.tick] > confirmations[-1] for f, sent, _ in
                    frames[max(0, travel[0].tick-46):travel[0].tick-1]) and
                any(1 < math.dist(f.xyz[0], ONWARD.position) < 11 for f in travel) and
                math.dist(frames[jump-2][0].xyz[0], REPLAY.position) < .001 and
                not any(frames[jump-2][0].held), "Missing 14-to-13 UP traversal before replay")
    return jump


def guard(path, native, owners, door=ONWARD):
    """If instrumented, require one accepted ChangeMap and its synchronous native return."""
    if not path.exists():
        return None
    lines = path.read_text().splitlines()
    require(len(lines) == 7, "Missing or repeated guard/RETURN records")

    def fields(line, prefix):
        parts = line.split()
        require(parts[:len(prefix)] == prefix, "Wrong guard event or native tick")
        pairs = parts[len(prefix):]
        result = dict(pair.split("=", 1) for pair in pairs)
        require(len(result) == len(pairs), "Repeated guard field")
        return result

    # GAM_tdeEngineMode: 9 = playing, 6 = changing level. YAM_Lums cursors
    # are not gameplay survivors, so the ordinary live mask stays zero.
    verdict = fields(lines[0], ["GUARD", str(native)])
    require(verdict.get("literal", "").lower() in ("-", door.level) and
            all(verdict.get(k) == v for k, v in dict(mode="9", active="15", combat="15", dead="0",
                deaths="0", live="0", allow="1", lock="0", autosave="1").items()),
            "Rejected or inconsistent native map guard")
    ids = []
    for seat, line in enumerate(lines[1:6]):
        actor = fields(line, ["ACTOR"])
        family, model = ("9:Lums", "14:YAM_Lums") if seat else ("11:pastille", "12:YAM_Pastille")
        require(actor.keys() == {"seat", "owner", "bound", "matrix", "terminal", "main", "caller",
                                 "family", "model", "hp", "id", "flags"}
                and actor["seat"] == str(seat) and actor["owner"] == str(owners[seat-1] if seat else 0)
                and actor["bound"] == actor["matrix"] == "1" and actor["terminal"] == "0"
                and int(actor["flags"]) & 5 == 4  # GAM_C_Active, not GAM_C_DesactivateAtAll
                and actor["main"] == str(int(seat == 1)) and actor["caller"] == str(int(not seat))
                and actor["family"] == family and actor["model"] == model and actor["hp"] == "0/0",
                f"Wrong guard caller or seat {seat}")
        ids.append(int(actor["id"]))
    require(ids[:2] == [door.marker, 35] and sorted(ids[2:]) == [65537, 65538, 65539],
            "Wrong guard marker or cursor identities")
    require(fields(lines[-1], ["RETURN", str(native)]) == {"mode": "6", "changing": "1"},
            "Native map call did not enter change-level mode")
    return dict(native_tick=native, caller=ids[0], changing=True)


def settled_request(frames, previous, begin, seat, reverse):
    """Find the request preceding the held echo, allowing for wire latency and failed attempts."""
    held = frames[begin][0].held
    request = begin
    while request > previous+1 and frames[request-1][1] == held:
        request -= 1
    require(1 <= begin-request <= 45 and request-SETTLE > previous and
            all(free and not any(f.held) and not any(sent)
                for f, sent, free in frames[request-SETTLE:request]) and
            all(free and not any(f.held) for f, _, free in frames[request:begin]),
            "Missing settled neutral interval before input")
    # A previous button can remain held while its release is in flight.
    gap = previous+1
    while previous >= 0 and gap < request and frames[gap][0].held == frames[previous][0].held:
        require(not any(frames[gap][1]), "Unreleased destination command")
        gap += 1
    if reverse:
        require(all(free and not any(f.held) and not any(sent) for f, sent, free in frames[gap:request]),
                "Intervening input or lock between opposed P1 pulses")
    else:
        require(all(not any(mask[:seat]+mask[seat+1:]) and mask[seat] in (0, *OPPOSITE)
                    for f, sent, _ in frames[gap:request] for mask in (f.held, sent)),
                "Unexpected input from another seat")
    return request


def controls(frames, summary, door, visit, clock, *, archived=False):
    """Bind the native opening to the wire clock and remeasure the held pulses."""
    first = frames[0][0].tick
    require(summary["arrival"] == first and summary["destination"] == door.level and
            summary["shared_ticks"] == frames[-1][0].tick and
            len(summary["votes"]) == 4, "Incomplete destination or four-peer receipt")
    require(frames[-1][2] and not any(frames[-1][0].held) and not any(frames[-1][1]),
            "Missing neutral release")
    native = opening_release(visit)
    landing = next((f.tick for f, _, _ in frames if clock[f.tick] >= native), None)
    require(landing is not None, "Native landing outside common capture")
    seats = (0, 1, 2, 3) if archived else (0, 0, 1, 2, 3)
    require(len(summary["moves"]) == len(seats), "Missing post-intro P1 reversal or guest movement")
    if not archived:
        require(summary.get("intro_release") == landing, "Wrong native landing receipt")
        require(all(not any(f.held) and not any(sent) for f, sent, _ in frames[:landing-first+1+SETTLE]),
                "Input during native opening or settling")
    moves, requests = [], []
    previous = -1
    for seat, claim in zip(seats, summary["moves"]):
        begin, end = (t-first for t in claim["ticks"])
        require(previous+1 < begin and end == begin+PULSE-1 and end < len(frames)-1,
                "Overlapping or truncated control window")
        pulse = frames[begin:end+1]
        held = pulse[0][0].held
        require(held[seat] in OPPOSITE and sum(map(bool, held)) == 1 and
                all(f.held == held and free for f, _, free in pulse) and
                not any(frames[begin-1][0].held) and
                all(sent == held for _, sent, _ in pulse[:-1]) and not any(pulse[-1][1]),
                "Unconfirmed or overlapping destination input")
        if archived:
            require(any(sent == held and free for _, sent, free in frames[max(previous+1, begin-45):begin]),
                    "Unconfirmed archived input")
        else:
            requests.append(settled_request(frames, previous, begin, seat, reverse=len(moves) == 1))
        result = motion([f for f, _, _ in pulse], seat)
        require(result["moved"] and result == claim, f"Unverified P{seat+1} movement")
        moves.append(result)
        previous = end
    if not archived:
        require(reversal(*moves[:2]), "No physical reversal under opposed P1 inputs")
        pair = frames[requests[0]:moves[1]["ticks"][1]-first+1]
        require(all(guests_idle(pair[0][0], f) for f, _, _ in pair), "Guest motion during P1 reversal")
        require(len(frames)-previous-1 >= RELEASE and
                all(not any(sent) for _, sent, _ in frames[previous+1:]) and
                all(free and not any(f.held) and not any(sent) for f, sent, free in frames[-RELEASE:]),
                "Missing final neutral interval")
    return dict(intro_release=landing, p1_reversal=not archived,
                moves=[] if archived else [m["ticks"] for m in moves])


def capture(folder, paths, door, ledger, first, boundary=0, hub=None):
    rows = [json.loads(line) for line in (folder/"frames.jsonl").read_text().splitlines()]
    clock = clocks(paths, first, first+len(rows)-1, boundary, door)
    counter_tick = 0
    if door == REPLAY and boundary:
        # Mapmonde's YAM_GenCompteur initialization coincides with World[6]
        # 0->2 and World[45] 4->0. The durable awards are in the ledger and
        # World[42], not the transient ordinal. Require the exact native edge.
        counter = [(t, key[5:]) for _, t, key in hub["rows"] if key[1:5] == (83, 3, 32, 0)]
        require(len(counter) >= 2 and counter[:2] == [(counter[0][0], (1, 3)), (counter[0][0], (3, 2))],
                "Missing native hub counter initialization")
        counter_tick = next((t for t in range(2, boundary) if clock[t] == counter[0][0]), None)
        require(counter_tick, "Counter initialization outside hub visit")
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream:
        frames, markers, owners = wire(rows, stream, first, boundary, door, ledger, counter_tick)
    return clock, frames, markers, owners


def check_receipts(folder, expected, arrival=None, revisit=None):
    path = folder/"checkpoint-final.log"
    lines = (path if path.exists() else folder/"checkpoint.log").read_text().splitlines()
    receipts = [line for line in lines if line.startswith(("ENTRY ", "REJECT ", "RESTORE ", "REVISIT "))]
    if revisit:
        expected = [expected, arrival] if arrival else [expected]
        require(receipts == expected + ["REVISIT Learn_10 COLLECTIBLES"], "Missing native revisit ledger")
        staged_ledger = folder/"collectibles.entry"
        if staged_ledger.exists():
            require(staged_ledger.read_bytes() == revisit, "Wrong staged revisit ledger")
        return
    # Older select probes preserved the source log at host.next_map, before arrival.
    if arrival and (path.exists() or len(receipts) > 1):
        require(receipts == [expected, arrival], "Missing or rejected native arrival")
    else:
        require(receipts == [expected], "Missing or rejected native entry/restore")


def resumed(folder, source, original, door):
    staged(folder, source, "restart")
    paths, (visit,) = visits(folder, door, restart=True)
    game, entry, ledger, record = original
    after, incoming, carried, _ = saved(folder, replay=door == REPLAY)
    require(after.snapshot == game.snapshot and incoming == entry and ledger == carried,
            "Restart changed the committed campaign or inventory")
    require((folder/"checkpoint-state.entry").read_bytes() == entry, "Wrong staged native entry")
    expected = "RESTORE "+record[1].decode("ascii").strip()+" WIPE" if record else "ENTRY "+game.level+" PLAYER"
    # A full checkpoint reinstates the ledger itself instead of replaying the entry.
    check_receipts(folder, expected, revisit=ledger if door == REPLAY and record is None else None)
    first = record[0]+1 if record else 1
    clock, frames, _, _ = capture(folder, paths, door, ledger, first)
    require(visit["rows"][0][1] <= clock[frames[-1][0].tick], "No native restart frames in capture")
    summary = json.loads((folder/"destination.json").read_bytes())
    return dict(first=first, shared_ticks=frames[-1][0].tick, **controls(frames, summary, door, visit, clock))


def audit(folder, source, restart=None, *, checkpoint=None, origin=None, replay=False):
    """An earned, selection-only API call may also authenticate the archived staging deposit."""
    require(origin is None or checkpoint is not None, "--first-cage requires --earned-from")
    require(not replay or checkpoint is not None, "--replay requires --earned-from")
    door = REPLAY if replay else ONWARD
    earned = None
    if checkpoint is not None:
        proof = hub_controls.earned_source(folder, source, checkpoint, origin)
        earned = dict(checkpoint=checkpoint.name, first_cage=origin.name if origin else None,
                      learn_exit_tick=proof["exit_tick"], scene=proof["scene"])
        if proof.get("new_game"):
            earned["new_game"] = True
        if proof.get("new_game_checkpoint"):
            earned.update(new_game_checkpoint=True, restored=True, uninterrupted=False)
    paths, (hub, destination) = visits(folder, door)
    synthetic = staged(folder, source, door.mode)
    tick = hub["boundary"]["tick"]
    before, after = saved(source, replay), saved(folder, replay)
    committed(folder, before, after, tick, door)
    clock, frames, markers, owners = capture(folder, paths, door, after[2], 1, tick, hub)
    with paths[0].with_suffix(".trace.ai").open() as events:
        jump = selection(hub, events, clock, frames, markers, door)
    verdict = guard(folder/"hub.guard.log", clock[tick], owners, door)
    require(destination["rows"][0][1] <= clock[len(frames)], "No native destination frames in capture")
    game = after[0]
    check_receipts(folder, "ENTRY "+before[0].level+" PLAYER", "ENTRY "+game.level+" PLAYER",
                   revisit=after[2] if replay else None)
    receipt = (folder/"destination.json").read_bytes()
    archived = (restart is None and not replay and earned is not None and
                (hashlib.sha256((folder/"campaign.json").read_bytes()).hexdigest(),
                 hashlib.sha256(receipt).hexdigest()) == ARCHIVED_DEPOSIT)
    proof = controls(frames[tick:], json.loads(receipt), door, destination, clock, archived=archived)
    return dict(mode=door.mode, forward_progress=not replay and earned is not None,
                synthetic=synthetic, earned=earned, marker=door.marker, unlock=door.unlock, jump=jump, guard=verdict,
                exit_tick=tick, arrival=tick+1, destination=game.level,
                revision=game.revision, shared_ticks=len(frames), cages=2, lums=5, **proof,
                restart=resumed(restart, folder, after, door) if restart else None)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("select", type=Path)
    cli.add_argument("--source", type=Path, required=True, help="Original Mapmonde capture")
    cli.add_argument("--restart", type=Path, help="Require another P1 reversal and P2–4 moves after restart")
    cli.add_argument("--replay", action="store_true",
                     help="Audit earned marker 13 return to Learn_10, never forward progress")
    cli.add_argument("--earned-from", type=Path, metavar="CHECKPOINT",
                      help="Learn_10 checkpoint, or the source itself for an uninterrupted New Game")
    cli.add_argument("--first-cage", type=Path, metavar="ORIGIN",
                     help="Require the restored contact chain from the first rescue")
    args = cli.parse_args()
    try:
        proof = audit(args.select, args.source, args.restart, checkpoint=args.earned_from,
                      origin=args.first_cage, replay=args.replay)
        require(proof["p1_reversal"], "Archived Learn_30 deposit lacks post-intro P1 reversal")
        print(json.dumps(proof, indent=2))
    except (OSError, ValueError, KeyError, TypeError, IndexError, RuntimeError) as error:
        cli.error(str(error))
