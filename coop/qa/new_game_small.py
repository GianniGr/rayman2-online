"""Blank Story slot to first Mapmonde, with exactly two or three sockets.

python -B -m qa.new_game_small --players 2 --record
python -B -m qa.new_game_small --players 3 --audit CAPTURE

P1 leads the slide; P2 plays the rescue. Only --record starts a private host.
"""
import argparse
import asyncio
import hashlib
import json
import math
from pathlib import Path
import re

from abilities import early_route as early
from campaign import check_learn_hub as hub
from campaign.check_guide import conversations
from campaign.compile_events import require
from net import checkpoints as cp
from net.campaign import Campaign
from net.progress import Progress
from net.server import INPUT_AGE
from qa import hub_destination, marker_receipt, new_game_checkpoint as proof
from qa import new_game_route as route, sparse_hub as sparse
from qa.astro_route import mailboxes
from qa.learn30_route import LoggedWriter


LEVELS = (*proof.ROUTE, "Mapmonde")
OPTIONS = dict(dialogue=True, p2_rescue=True, second_cage=True, five_lums=True, long_run=True)
PILOT_REVISION = 3  # Two-seat river recovery; three seats still record policy 2.


def mask(players):
    require(type(players) is int and players in (2, 3), "Expected two or three players")
    return (1 << players)-1


class CageAim:
    """Keep the running approach; aim the stationary retries by observed height."""
    def __init__(self):
        self.retry = False
        self.press = None

    def request(self, key, z, age):
        # Only the standing jumps use Jump alone after the attack starts.
        # Preserve their release and the grounded reorientation between sets.
        if key == early.JUMP:
            self.retry = True
            self.press = None
        if not self.retry or key not in (0, early.FIRE):
            return key
        # Cage 64's contact center is at Z=32.87. The wide r20 retries
        # spawned at Z=30.52-30.66. Let P2 rise before pressing Fire:
        # the shot spawns ~1.54 above P2 and then travels horizontally.
        if self.press is None and z >= 29.5:
            self.press = age
        return early.FIRE if self.press is not None and age-self.press < 8 else 0


def pilot(pilot_revision=PILOT_REVISION):
    require(type(pilot_revision) is int and pilot_revision in (1, 2, PILOT_REVISION),
            "Unknown small-party pilot revision")
    driver = early.Pilot(dialogue=True, revision=early.FIVE_LUM_REVISION, p2_rescue=True,
                         cage_lum=True, second_cage=True)
    driver.pilot_revision = pilot_revision
    driver.cage_aim = CageAim() if pilot_revision >= 2 else None
    driver.river_axis = False
    return driver


def command(driver, level, scene, xyz, flags, cells, rescued):
    if rescued:
        return [0]*len(xyz)
    path = driver.lum.downstream
    reward = lum = None
    if level == "learn_10":
        reward = flags[3], cells[26]
        lum = flags[2], cells[43], cells[36]
        if (driver.pilot_revision >= 3 and len(xyz) == 2 and driver.p2_active and not path.shelf_axis and not scene
                and not driver.stop and reward == (1, 128) and lum[1] & early.LUM_BIT):
            # A rotating camera can carry P2 north on the second takeoff.
            # Wait for level travel on the landing floor beyond its radius.
            # Rebase before climb_step chooses this frame's key, and give
            # the turn a fresh progress sample, not the airborne minimum.
            name, target, radius = path.path[path.index]
            _, y, z = xyz[1]
            if (not driver.river_axis and name == "river_landing" and path.arrived
                    and y > target[1]+radius and abs(z-target[2]) < .65
                    and path.last and abs(z-path.last[2]) < .04):
                driver.river_axis = True
                path.progress = None
            if driver.river_axis:
                path.heading = -math.pi/2
    keys = driver.controls(level, scene, xyz, False, reward, lum)
    require(not any(keys[len(xyz):]), "Pilot requested an absent seat")
    keys = list(keys[:len(xyz)])
    # At release+70 the +37 start is at Y=297.424, just short of the
    # usual turn. With two ticks of input delay, waiting another frame
    # strands P1's later scripted walk before guide 79. Aim for +72.
    if (level == "learn_10" and not driver.p2_active and driver.free == 71
            and keys[0] == early.UP and xyz[0][1] > 297.40):
        keys[0] |= early.LEFT
    if (driver.cage_aim and level == "learn_10" and not scene and not driver.stop
            and driver.p2_active and reward == (1, 128) and path.attack is not None):
        keys[1] = driver.cage_aim.request(keys[1], xyz[1][2], path.age)
    return keys


def fix_axis(driver, scene):
    return driver.river_axis or driver.lum.downstream.shelf_axis or (driver.lum.third_page == 3 and not scene)


def decode(parts, players):
    """The two-seat protocol has no EXTRA. Only the three-seat protocol uses its P3."""
    state, extra = parts["STATE"], parts.get("EXTRA")
    require(state[3] == "1" and (extra is None if players == 2 else extra and extra[0] == "4")
            and parts["LIFE"] == ["0"] and parts["EGATE"] == ["0"] and parts["WORLD"][3] == "0",
            "Missing player, unexpected gate, death or truncated WORLD")
    xyz = [state[:3], state[4:]]
    if extra:
        xyz.append(extra[1:4])
    keys = list(map(int, parts["KEYS"]))
    require(len(keys) == 12 and not any(keys[players:4]), "Absent seat input or missing pose")
    require(("FLAGS" in parts) == ("CELLS" in parts), "Partial World inventory")
    return (int(parts["SCENE"][0]), [list(map(float, pos)) for pos in xyz], keys[:players],
            list(map(int, parts.get("FLAGS", ()))), list(map(int, parts.get("CELLS", ()))))


def common(peers, rows, tick, players):
    """Keep independent per-socket hashes of the complete pair, including CREDIT."""
    require(len(rows) == len(peers) == players and rows.count(rows[0]) == players,
            f"Missing or divergent peer at {tick}")
    t, level, first, roster, ids, parts = rows[0]
    active = int(parts["ACTIVE"][0])
    require(t == tick and roster == active == mask(players) and len(ids) == 4 and
            list(ids[:players]) == list(range(1, players+1)) and not any(ids[players:]),
            f"Wrong socket roster at {tick}")
    receipts = []
    for seat, (peer, row) in enumerate(zip(peers, rows), 1):
        require(peer.slot == seat and peer.sample and peer.sample[0] == t, f"Missing P{seat} sample at {t}")
        receipts.append([seat, peer.sample[1], sparse.fingerprint(row[-1])])
    return [t, level.lower(), first, roster, list(ids[:players]), active,
            list(map(int, parts["CREDIT"])), receipts]


class Traversal(early.Party):
    """One timed client per seat. A heartbeat also keeps the relay alive during map loads."""
    def submit(self):
        for peer, key in zip(self.peers, self.inputs):
            client = peer.client
            client.seq += 1
            axis = " 16385" if self.fixed and client.slot == 2 else ""
            client.writer.write(f"INPUTT {client.seq} {key} {self.tick}{axis}\n".encode("ascii"))

    async def heartbeat(self):
        while True:
            self.submit()
            await asyncio.sleep(.05)

    async def drive(self, args, folder, follow, **options):
        players = args.players
        mask(players)
        require(players == args.capacity and not follow and not options.pop("party_slide", False)
                and options == OPTIONS, "Unexpected small-party route")
        await self.wait(lambda: args.port, "No listener", 20)
        with (folder/"inputs.jsonl").open("x") as inputs, (folder/"frames.jsonl").open("x") as frames, \
                (folder/"receipts.jsonl").open("x") as receipts:
            for seat in range(1, players+1):
                client = await sparse.Peer.connect(f"127.0.0.1:{args.port}", claim=True)
                peer = early.StoryPeer(client, None)
                self.peers.append(peer)
                require(client.slot == seat and client.token, "Wrong or unclaimed seat")
                peer.votes = []
                client.writer = LoggedWriter(client, inputs)
                await asyncio.wait_for(client.negotiate(), 5)
                if seat == 2:
                    client.writer.write(b"HEADING\n")
                    require(await asyncio.wait_for(client._line(), 5) == b"HEADING 1\n", "No heading support")
            clients = [peer.client for peer in self.peers]
            self.inputs, self.tick, self.fixed = [0]*players, 0, False
            self.tasks.append(asyncio.create_task(self.heartbeat()))
            driver, previous = pilot(PILOT_REVISION if players == 2 else 2), None
            rescue = arrival = None
            while not driver.stop:
                self.alive()
                rows = await asyncio.wait_for(asyncio.gather(*(p.snapshot() for p in clients)), 40)
                t = self.tick+1
                receipt = common(clients, rows, t, players)
                level = receipt[1]
                scene, xyz, held, flags, cells = decode(rows[0][-1], players)
                if scene != previous:
                    previous, since = scene, t
                for peer in self.peers:
                    if scene and t == since+90+7*peer.client.slot:
                        peer.client.writer.write(f"SKIP {t} {scene}\n".encode("ascii"))
                        peer.votes.append(scene)
                if level == "learn_10" and cells and cells[26] & 256 and rescue is None:
                    rescue = t
                if rescue:
                    if level == "mapmonde":
                        arrival = arrival or t
                        if t == arrival+32:
                            driver.stop = "transfer"
                    else:
                        require(level == "learn_10" and not arrival, "Unexpected post-rescue map")
                        if t-rescue >= 11999:
                            driver.stop = "second cage observation complete"
                keys = command(driver, level, scene, xyz, flags, cells, rescue)
                frames.write(json.dumps([t, level, scene, xyz, held, keys], allow_nan=False)+"\n")
                receipts.write(json.dumps(receipt)+"\n")
                fixed = fix_axis(driver, scene)
                self.tick = t
                if keys != self.inputs or (fixed and not self.fixed):
                    self.inputs, self.fixed = keys, self.fixed or fixed
                    self.submit()
            self.tasks[0].cancel()
            await asyncio.gather(*self.tasks, return_exceptions=True)
        return dict(players=players, capacity=players, stop=driver.stop, shared_ticks=self.tick,
                    votes=[p.votes for p in self.peers], revision=driver.revision, closest=driver.best,
                    pilot_revision=driver.pilot_revision,
                    rescue=rescue, arrival=arrival, cage_lum=True, learn_entry=False,
                    follow=False, camera_bypass=False, **OPTIONS)


async def record(players):
    mask(players)
    return await route.record(players=players, traversal=Traversal)


def votes(folder, frames, players, written):
    """Require each socket's staggered SKIP and one native application per occurrence."""
    scenes = [(t, name, token) for t, name, token, *_ in frames
              if token and (t == 1 or frames[t-2][2] != token)]
    applied = (folder/"skip-applied.txt").read_text().splitlines()
    require(set(written) == set(range(1, players+1)) and scenes and
            len(scenes) == len(applied) == len({s[2] for s in scenes}), "Missing native votes")
    for seat in range(1, players+1):
        require(written[seat] == [(t+90+seat*7, token) for t, _, token in scenes],
                f"Wrong P{seat} votes")
    for (begin, name, token), row in zip(scenes, applied):
        t, value, level, audience = row.split()
        tick = int(t)
        require(begin+90+7*players <= tick <= len(frames) and frames[tick-1][1:3] == [name, token]
                and (int(value), level.lower(), int(audience)) == (token, name, mask(players)),
                f"Wrong native vote at {tick}")
    for i, name in enumerate(route.MAPS[:2], 1):
        require((folder/name/"skip-applied.txt").read_text().splitlines() == applied[:i],
                "Changed opening votes")


def inputs(folder, frames, players):
    """Match actual socket writes to relay receives and commits, including idle P3."""
    writes, commits = {}, {}
    modes = {s: [] for s in range(1, players+1)}
    skipped = {s: [] for s in modes}
    last = [0]*players
    sources = []
    with (folder/"inputs.jsonl").open() as stream:
        for seat, observed, line in map(json.loads, stream):
            require(type(seat) is int and seat in modes, "Wrong input socket")
            kind, *fields = line.split()
            if kind in ("TIMED", "HEADING"):
                require(not observed and not fields, "Late negotiation")
                modes[seat].append(kind)
            elif kind == "SKIP":
                tick, token = map(int, fields)
                require(tick == observed, "Stale vote")
                skipped[seat].append((tick, token))
            else:
                seq, key, src, *axis = map(int, fields)
                require(kind == "INPUTT" and seq == last[seat-1]+1 and 0 <= src <= len(frames)
                        and src <= (observed or 0) <= src+1 and (not axis or seat == 2 and axis == [16385])
                        and key == (frames[src-1][5][seat-1] if src else 0), "Unrequested socket command")
                if seat == 1:
                    require(not sources or src >= sources[-1], "Reversed input clock")
                    sources.append(src)
                require(seq <= len(sources) and src == sources[seq-1], "Unpaired input round")
                last[seat-1] = seq
                writes[seat, seq] = src, key, bool(axis)
    submitted = set(sources)
    require(sources and sources[0] == 0 and min(last) == max(last) and
            all(t in submitted for t, *_, keys in frames[1:] if keys != frames[t-2][-1]),
            "Missing socket command round")
    votes(folder, frames, players, skipped)
    require(all(modes[s] == (["TIMED", "HEADING"] if s == 2 else ["TIMED"]) for s in modes),
            "Missing timed clients")
    received = [0]*players
    accepted = {}
    with (folder/"relay.input.log").open() as stream:
        for kind, ns, slot, lease, number, raw, clock, field, reason in map(str.split, stream):
            seat, seq, key, tick, ref = map(int, (slot, number, raw, clock, field))
            require(seat in modes and int(lease) == seat, "Foreign relay lease")
            if kind == "RECV":
                require(seq == received[seat-1]+1 and writes[seat, seq][:2] == (ref, key)
                        and ref <= tick and reason in ("OK", "STALE"), "Changed relay receive")
                received[seat-1] = seq
                if reason == "OK":
                    accepted[seat, seq] = tick
            elif kind == "COMMIT" and ref:
                src, sent, axis = writes[seat, seq]
                require(ref == seat and seq == received[seat-1] and (seat, seq) not in commits
                        and 0 < src <= accepted.get((seat, seq), 0) <= tick and key == sent
                        and reason == "OK", "Invalid relay commit")
                commits[seat, seq] = src, key, tick, axis
            else:
                require(kind == "COMMIT" and not key, "Unsigned command")
    require(min(received) > 0 and all(a <= b <= a+1 for a, b in zip(received, last)),
            "Missing socket input stream")
    return commits


def applied(t, first, held, samples, receipts, commits, polls, last, fixed):
    """A proposed pilot mask alone cannot prove application."""
    require(len(samples) == 8 and not any(samples[2*len(held):]), "Unexpected host input samples")
    for i, key in enumerate(held):
        seat = i+1
        owner, seq = samples[2*i:2*i+2]
        ack = receipts[i][1]
        require(ack == seq and (not key or seq) and owner == (seat if seq else 0),
                f"Missing P{seat} acknowledgement at {t}")
        if not seq:
            continue
        src, sent, when, axis = commits.get((seat, seq), (0, None, 0, False))
        require(seq >= last[i] and first <= src <= when < t and t-src <= INPUT_AGE and sent == key
                and axis == bool(seat == 2 and fixed and src >= fixed)
                and polls.get((t, seat)) == (seq, owner, key), f"Unbound P{seat} input at {t}")
        last[i] = seq


def paired(frame, host, receipt, first, players):
    t, level, scene, xyz, held, sent = frame
    require({b"OWNERS", b"SAMPLES", b"STATE", b"WORLD", b"LIFE", b"KEYS", b"SCENE", b"EGATE", b"CREDIT"}
            <= host.keys(), f"Incomplete paired host frame at {t}")
    owners = list(map(int, host[b"OWNERS"]))
    require(len(owners) == 4 and owners[:players] == list(range(1, players+1))
            and not any(owners[players:]) and host[b"LIFE"] == [b"0"]*(2 if players == 2 else 5),
            f"Lost or extra owner at {t}")
    parts = {k: [v.decode("ascii") for v in host[k.encode()]] for k in sparse.SHARED if k.encode() in host}
    parts["LIFE"] = parts["LIFE"][:1]
    token, points, keys, flags, cells = decode(parts, players)
    require(type(t) is type(scene) is int and token == scene and xyz == points and held == keys
            and all(len(group) == players and all(type(k) is int and 0 <= k <= 63 for k in group)
                    for group in (held, sent)) and (not scene or not any(held+sent)),
            f"Host/peer disagreement at {t}")
    credit = list(map(int, parts["CREDIT"]))
    digest = sparse.fingerprint(parts)
    peers = receipt[-1]
    require(receipt[:-1] == [t, level, first, mask(players), owners[:players], mask(players), credit]
            and len(peers) == players and all(s == i and type(seq) is int and value == digest
                for i, (s, seq, value) in enumerate(peers, 1)), f"Wrong socket pair or credit at {t}")
    return flags, cells, credit


def jail_contacts(path, start, end):
    events, actors = {}, set()
    for row in path.with_suffix(".credit.log").read_text().splitlines():
        if not row.startswith("CONTACT "):
            continue
        _, name, local, actor, *fields = row.split()
        t = start+int(local)-1
        require(name == "Jail_20" and actor not in actors and start < t < end and
                (not events or t > max(events)) and list(map(int, fields)) == [1, 1, 1, len(events)+1, 0, -1],
                "Wrong native Jail contact")
        actors.add(actor)
        events[t] = len(actors)
    require(events, "Missing P1 slide contacts")
    return events


def party(folder, players, frames, starts, snapshots, grants, pilot_revision):
    require(players == 2 or pilot_revision in (1, 2), "Wrong pilot revision for three players")
    world, = folder.glob("*.world.log")
    commits = inputs(folder, frames, players)
    polls = mailboxes(folder, len(frames))
    jail = jail_contacts(sorted(folder.glob("*.trace"))[1], starts[1], starts[2])
    driver, last, fixed = pilot(pilot_revision), [0]*players, None
    lums, count, seen = {}, 0, set()
    with world.open("rb") as stream, (folder/"receipts.jsonl").open() as rows:
        hosts = hub_destination.host_frames(stream, 1, len(frames))
        for frame in frames:
            t, level, scene, xyz, held, sent = frame
            first = starts[route.MAPS.index(level)]
            host, receipt = next(hosts, None), next(rows, None)
            require(host and receipt, f"Missing paired state at {t}")
            receipt = json.loads(receipt)
            flags, cells, credit = paired(frame, host, receipt, first, players)
            if t == first:
                count = 0
            if t in snapshots:
                require(flags+cells == proof.inventory(snapshots[t]), f"Wrong saved World at {t}")
            if not flags:
                require(t+1 in starts[1:], "Missing in-visit inventory")
            elif level == "learn_10":
                cages = int(t >= grants[0])+int(t >= grants[1])
                require([flags[3], cells[26]] == [cages, (0, 128, 384)[cages]] and not cells[35] & 4096,
                        f"Unexpected rescue or completion at {t}")
                count = bin(cells[43]).count("1")
                lums[t-first+1] = [flags[2], cells[43], cells[36]]
            elif level == "mapmonde":
                hub_destination.inventory(flags[3], cells)
                require(flags[2] == 4 and cells[26] == 384 and cells[43] == 16252928, "Changed hub grants")
            else:
                count = jail.get(t, count)
                require(flags[2:4] == [255, 0] and not (cells[26] or cells[43] or cells[35] & 4096),
                        "Pre-owned Learn progress")
            require(credit == [count, 0, count if count and level == "learn_10" else -1],
                    f"Wrong credit at {t}")
            expected = command(driver, level, scene, xyz, flags, cells, t >= grants[1])
            require(not driver.stop and sent == expected, f"Changed pilot command at {t}")
            if not fixed and fix_axis(driver, scene):
                fixed = t
            samples = list(map(int, host[b"SAMPLES"]))
            applied(t, first, held, samples, receipt[-1], commits, polls, last, fixed)
            seen.update(i for i, key in enumerate(held, 1) if key)
        require(not rows.readline(), "Extra peer receipts")
    require(seen == {1, 2} and all(commits.get((s, seq), (0,))[0] >= starts[3]
                                  for s, seq in enumerate(last, 1))
            and fixed and driver.p2_active and driver.page == 9,
            "Missing applied commands, neutral acknowledgement or guide handoff")
    return receipt[4], lums


def continuity(folder, starts, frames, players, grants, path):
    """Bind the blank slot and each subsequent revision to the same campaign and native EXIT."""
    game, entry, ledger, record = route.saved(folder, True)
    require(game.visited == LEVELS and game.revision == 4 and not record and
            cp.HEADER.unpack_from(ledger)[3:6] == (5, 0, 5), "Wrong first hub commit")
    boxes = [folder/"jail_10", folder/"jail_20", folder]
    snapshots = {t: (box/"checkpoint-state.exit").read_bytes() for t, box in zip(starts[1:], boxes)}
    snapshots[1] = snapshots[starts[1]]
    blank = [0, 0, 255, 0, 0, 0, 0]+[0]*32+[12, 12]+[0]*11
    require(proof.inventory(snapshots[1]) == blank and snapshots[starts[3]] == entry
            and not (boxes[0]/"checkpoint.log").exists(),
            "Wrong initial or final entry")
    save = folder/"campaign.json"
    entries = set()
    for i, box in enumerate(boxes+[folder/"last-visit"]):
        before = game if i == 3 else Campaign(box/"campaign.before.json", None, inspect=True)
        require(before.campaign_id == game.campaign_id and before.revision == i+1
                and before.visited == LEVELS[:i+1] and before.level == LEVELS[i]
                and before.previous == (LEVELS[i-1] if i else None), "Changed campaign history")
        if not i:
            require(before.entry is None, "Staged opening")
            continue
        actions = (box/"checkpoint.log").read_text().splitlines()
        require([r for r in actions if r.startswith(("ENTRY ", "REJECT ", "REVISIT ", "RESTORE ", "PREVIEW "))]
                == [f"ENTRY {name} PLAYER" for name in LEVELS[1:i+1]], "Unexpected native entry or restore")
        params = list(map(int, (boxes[i-1]/"transition-entry.txt").read_text().split()))
        slot = Progress._snapshot(save, i+1, before.snapshot)
        data = snapshots[starts[i]]
        require(before.entry and params == [starts[i]-1, *before.entry] and slot.entry.read_bytes() == data
                and slot.entry_sha256 == hashlib.sha256(data).hexdigest(), "Unmatched native transfer")
        entries.add(slot.entry)
        if i == 2:
            learn = slot
    require(entries == set(folder.glob("campaign.json.*.osc.entry")), "Additional campaign entry")
    earned, upper = proof.cage_generations(learn, grants[0])
    require((folder/"checkpoint.txt").read_bytes() == upper[1]
            and (folder/"checkpoint-state.bin").read_bytes() == upper[2]
            and grants[0] < upper[0] < grants[1], "Lost earned checkpoint continuity")
    xyz = list(map(float, earned[1].split()[3:]))
    require(len(xyz) == (6 if players == 2 else 12) and
            [xyz[3*i:3*i+3] for i in range(players)] == frames[grants[0]-1][3], "Changed cage positions")
    life = path.with_suffix(".life.log").read_text().splitlines()
    captures = (folder/"checkpoint.log").read_text().splitlines()
    require(captures.count("CAPTURE "+earned[1].decode("ascii").strip()+" CAGE") == 1 and
            [r for r in life if r.startswith(("CAGE_SAVE ", "CAGE2_SAVE "))] ==
            [f"CAGE_SAVE {grants[0]} CAGE {grants[0]-starts[2]+1}"], "Missing native cage save")
    landing = marker_receipt.verify(folder)
    require(landing["mask"] == mask(players) and landing["checkpoint"] == upper[0] and
            landing["trigger"] == dict(actor=65, seat=2, after_restore=False), "Wrong P2 checkpoint")
    snapshots[earned[0]], snapshots[upper[0]] = earned[2], upper[2]
    return snapshots, upper[0], game.campaign_id


def audit(folder, players):
    mask(players)
    folder = Path(folder)
    summary = json.loads((folder/"traversal.json").read_bytes())
    require(type(summary.get("players")) is type(summary.get("capacity")) is int
            and summary["players"] == summary["capacity"] == players
            and len(summary["votes"]) == players, "Expected uninterrupted New Game at requested size")
    require(summary["stop"] == "transfer",
            f"New Game stopped at tick {summary['shared_ticks']}: {summary['stop']}")
    require(summary["revision"] == early.FIVE_LUM_REVISION
            and all(summary[k] is True for k in (*OPTIONS, "new_game", "cage_lum"))
            and all(summary[k] is False for k in ("synthetic", "learn_entry", "camera_bypass", "follow"))
            and not summary.get("resume") and not summary.get("party_slide") and not hub.synthetic(folder)
            and re.fullmatch("[0-9a-f]{64}", summary["host_sha256"])
            and not any((folder/k).exists() for k in ("cage-start.json", "wipe.txt", "campaign-rules-error.txt")),
            "Expected uninterrupted New Game at requested size")
    frames, starts, visits, learn = proof.timeline(folder, summary, LEVELS, 1, players=players)
    path, clock, paired_clock = learn
    first, arrival = starts[2:]
    status = hub.transfer(visits, frames, summary, clock, players=players)
    require(status["path"] == "cinematic" and not status["portal"] and len(status["playback"]) == 1
            and status["playback"][0]["actor"] == 57 and summary["arrival"] == arrival
            and len(frames) == arrival+32, "Missing first cinematic hub visit")
    early.observe(folder, require_exit=True)
    require(list(visits[0]["automatic"].values()) == [("SCENE", 15, 1)] and
            list(visits[1]["automatic"].values()) == [("SCENE", 15, starts[1]), ("END_SCENE", 15, starts[1])]
            and list(visits[2]["applied"].values()) == [("SCENE", 3, first), ("END_SCENE", 3, first)],
            "Wrong native openings")
    grille, = [t for _, t, k in visits[1]["rows"] if k[1:] == (28, 17, 21, 0, 2, 3)]
    slide = frames[starts[1]-1:first-1]
    require(any(r[4][0] & early.FIRE for r in slide[:grille]) and
            any(math.dist(r[3][0], early.PIPE_END) < 6 for r in slide[grille:]), "Missing P1 grille or pipe")
    lesson = frames[first-1:arrival-1]
    tutorial = early.tutorial(lesson, [r.split() for r in path.read_text().splitlines()],
                              summary["votes"], p2_rescue=True, players=players)
    conversations_seen = conversations(visits[2], lesson)
    guides = early.guide_votes(conversations_seen, summary["votes"], lesson, True, players=players)
    pages = [token for guide in conversations_seen for token in guide["tokens"]]
    require(len(guides) == 3 and all(peer == [*starts[:3], *pages, status["scene"]]
                                    for peer in summary["votes"]), "Wrong native scene or guide sequence")
    grants = [paired_clock[int(r.split()[2])] for r in clock if r.startswith("CAGE_GRANT ")]
    movie = status["playback"][0]["tick"]
    require(len(grants) == 2 and tutorial["release"] < grants[0] < grants[1] == summary["rescue"]
            and status["gate"] == [(movie-2, 4)] and paired_clock[movie-2] == grants[1]
            and grants[1]+30 < arrival, "Wrong rescue clock or movie")
    for actor, grant in zip((78, 64), grants):
        proof.rescue(learn, visits[2], frames, grant, actor, shared=True)
    spoken = route.dialogue(path, movie, arrival-first)
    snapshots, upper, campaign_id = continuity(folder, starts, frames, players, grants, path)
    # Untagged captures predate height-based aiming. Replay exactly one policy.
    pilot_revision = summary.get("pilot_revision", 1)
    owners, lums = party(folder, players, frames, starts, snapshots, grants, pilot_revision)
    contacts = early.fixed_lum_contacts(path.with_suffix(".credit.log").read_text().splitlines(), lums)
    require(contacts.keys() == early.LEARN_LUM_KEYS.keys() and grants[0] < paired_clock[min(contacts.values())]
            and paired_clock[max(contacts.values())] <= upper, "Missing earned P2 Lum contacts")
    return dict(new_game=True, players=players, owners=owners, starts=starts, pilot_revision=pilot_revision,
                shared_ticks=len(frames), tutorial=tutorial, guides=guides, dialogue=spoken,
                grants=dict(seats=players, grant=grants[0], second=grants[1]), checkpoint=upper,
                native_contacts=contacts, scene=status["scene"], exit_tick=status["exit_tick"],
                campaign_id=campaign_id, save=hub.saved_hub(folder, status))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--players", required=True, choices=(2, 3), type=int)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--audit", type=Path)
    args = cli.parse_args()
    print("PASS New Game to Mapmonde", json.dumps(audit(args.audit or asyncio.run(record(args.players)),
                                                       args.players)))
