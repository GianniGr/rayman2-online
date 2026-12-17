"""Offline evidence checks. No sockets, native launches or staged saves."""
import asyncio
from copy import deepcopy
import io
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from qa import new_game_small as small


def sample(n, tick=1):
    """Fixed native channels use their protocol widths, player observations do not."""
    host = dict(LIFE="0 0" if n == 2 else "0 0 0 0 0", CREDIT="0 0 -1",
                SCENE="0", EGATE="0", KEYS="0 0 0 0 1 1 1 0 2 2 2 0",
                STATE="1 2 3 1 4 5 6", WORLD="12 12 0 0", FLAGS="0 0 255 0 0 0 0",
                CELLS=" ".join(["0"]*45), OWNERS="1 2 0 0" if n == 2 else "1 2 3 0",
                SAMPLES="0 0 0 0 0 0 0 0")
    if n == 3:
        host["EXTRA"] = "4 7 8 9 12 30 0 0 0 0 0"
    parts = {k: v.split() for k, v in host.items() if k in small.sparse.SHARED}
    parts.update(LIFE=["0"], ACTIVE=[str((1 << n)-1)])
    row = (tick, "Jail_10", 1, (1 << n)-1, tuple(map(int, host["OWNERS"].split())), parts)
    peers = [SimpleNamespace(slot=i, sample=(tick, 0)) for i in range(1, n+1)]
    raw = "".join(f"{k} {tick} {v}\n" for k, v in host.items() if k not in ("STATE", "WORLD"))
    raw += f"STATE {tick} {host['STATE']}\nWORLD {tick} {host['WORLD']}\n"
    parsed = next(small.hub_destination.host_frames(io.BytesIO(raw.encode()), tick, tick))
    frame = [tick, "jail_10", 0, [[1, 2, 3], [4, 5, 6], [7, 8, 9]][:n], [0]*n, [0]*n]
    return peers, [deepcopy(row) for _ in peers], parsed, frame


class Wire(unittest.TestCase):
    def test_exact_width_and_credit_for_each_socket(self):
        for n in (2, 3):
            peers, rows, host, frame = sample(n)
            receipt = small.common(peers, rows, 1, n)
            self.assertEqual(small.paired(frame, host, receipt, 1, n)[2], [0, 0, -1])
            for index in (3, 4, 5):
                padded = deepcopy(frame)
                padded[index].append(padded[index][-1])
                with self.assertRaises(ValueError):
                    small.paired(padded, host, receipt, 1, n)
            for key, fields in ((b"OWNERS", b"1 2 3 4"), (b"OWNERS", b"1 1 0 0"),
                                (b"WORLD", b"11 12 0 0"), (b"CREDIT", b"1 0 -1"),
                                (b"STATE", b"1 2 3 0 4 5 6"), (b"EXTRA", b"12"),
                                (b"KEYS", b"0 0 0 1 1 1 1 0 2 2 2 0")):
                with self.subTest(n=n, channel=key), self.assertRaises(ValueError):
                    small.paired(frame, {**host, key: fields.split()}, receipt, 1, n)
            for key in (b"CREDIT", b"STATE", b"WORLD", b"SAMPLES", b"CELLS"):
                with self.subTest(n=n, missing=key), self.assertRaises(ValueError):
                    small.paired(frame, {k: v for k, v in host.items() if k != key}, receipt, 1, n)
            for bad in (receipt[-1][:-1], receipt[-1]+[receipt[-1][0]], receipt[-1][::-1]):
                with self.assertRaises(ValueError):
                    small.paired(frame, host, receipt[:-1]+[bad], 1, n)
            receipt[-1][-1][-1] = "0"*64
            with self.assertRaises(ValueError):
                small.paired(frame, host, receipt, 1, n)

    def test_missing_stale_repeated_and_divergent_peer(self):
        for n in (2, 3):
            peers, rows, _, _ = sample(n)
            for group in (peers[:-1], peers+[peers[-1]], peers[:-1]+[peers[0]]):
                with self.assertRaises(ValueError):
                    small.common(group, rows, 1, n)
            peers[-1].sample = (2, 0)
            with self.assertRaises(ValueError):
                small.common(peers, rows, 1, n)
            peers[-1].sample = (1, 0)
            for channel in ("CREDIT", "STATE", "WORLD", "FLAGS", "CELLS", "ACTIVE"):
                altered = deepcopy(rows)
                del altered[-1][-1][channel]
                with self.subTest(n=n, channel=channel), self.assertRaises(ValueError):
                    small.common(peers, altered, 1, n)

    def test_mask_requires_ack_commit_and_same_tick_native_poll(self):
        for n in (2, 3):
            held = [0, 32, 0][:n]
            commits = {(s, 8): (99, held[s-1], 99, s == 2) for s in range(1, n+1)}
            polls = {(100, s): (8, s, held[s-1]) for s in range(1, n+1)}
            samples = [1, 8, 2, 8, 0, 0, 0, 0]
            if n == 3:
                samples[4:6] = [3, 8]
            receipts = [[s, 8, "hash"] for s in range(1, n+1)]
            args = dict(t=100, first=80, held=held, samples=samples, receipts=receipts,
                        commits=commits, polls=polls, last=[1]*n, fixed=98)
            small.applied(**args)
            self.assertEqual(args["last"], [8]*n)
            for change in (dict(first=100), dict(polls={}), dict(commits={}), dict(fixed=None),
                           dict(last=[9]*n), dict(held=[0]*n), dict(samples=samples[:-2]+[4, 8]),
                           dict(samples=samples[:2]+[0, 0]+samples[4:]),
                           dict(receipts=receipts[:-1]+[[n, 7, "hash"]])):
                with self.subTest(n=n, change=change), self.assertRaises(ValueError):
                    small.applied(**{**args, **change})


class Pilot(unittest.TestCase):
    def test_retry_uses_the_observed_jump_not_the_requested_takeoff(self):
        aim = small.CageAim()
        jump, fire, up, left = small.early.JUMP, small.early.FIRE, small.early.UP, small.early.LEFT
        # Preserve the running attack and its follow-up on descent.
        self.assertEqual(aim.request(up | left | fire, 26., 1), up | left | fire)
        self.assertEqual(aim.request(fire, 27.2, 43), fire)
        # A dropped jump must not turn into a ground shot.
        self.assertEqual(aim.request(jump, 25.35, 71), jump)
        self.assertEqual(aim.request(fire, 25.35, 86), 0)
        for start, lift in ((153, 10), (235, 13)):
            self.assertEqual(aim.request(jump, 25.35, start), jump)
            for step in range(lift):
                key = fire if step < 9 else 0
                self.assertEqual(aim.request(key, 27.75+1.7*step/lift, start+15+step), 0)
            # One bounded press even when high for longer than a shot.
            presses = [aim.request(0, 29.6, start+15+lift+i) for i in range(25)]
            self.assertEqual(presses, [fire]*8+[0]*17)
        self.assertEqual(aim.request(left, 25.38, 305), left)
        self.assertEqual(aim.request(up, 25.38, 317), up)

    def test_pilot_version_is_exact(self):
        for bad in (None, False, True, 0, 1., 2., 3., "2", "3", 4):
            with self.subTest(revision=bad), self.assertRaisesRegex(ValueError, "pilot revision"):
                small.pilot(bad)
        self.assertIsNone(small.pilot(1).cage_aim)
        for revision in (2, 3):
            self.assertIsInstance(small.pilot(revision).cage_aim, small.CageAim)
        with self.assertRaisesRegex(ValueError, "three players"):
            small.party(None, 3, [], [], {}, [], 3)

    def test_river_recovery_needs_a_level_north_miss_and_a_real_return(self):
        flags, cells = [0]*7, [0]*45
        flags[3], cells[26], cells[43] = 1, 128, small.early.LUM_BIT
        for n, rev in ((2, 2), (3, 2), (2, 3)):
            driver = small.pilot(rev)
            driver.p2_active = True
            driver.attack, driver.elapsed = 1, 275
            path = driver.lum.downstream
            path.index, path.heading = 2, .236

            def step(y, z, scene=0):
                xyz = [[0., 0., 0.], [-89.5, y, z], [0., 0., 0.]][:n]
                return small.command(driver, "learn_10", scene, xyz, flags, cells, False)

            for y, z, scene in ((287., -21., 0), (287., -21., 0), (287., -24.1, 0),
                                (287., -24.1, 123), (288., -24.1, 0)):
                step(y, z, scene)
                self.assertFalse(small.fix_axis(driver, scene))
            keys = step(288., -24.1)
            self.assertEqual(small.fix_axis(driver, 0), rev == 3)
            if rev == 3:
                self.assertEqual(keys, [0, small.early.UP])
                for y in (287., 286., 285.8, 285.65):
                    self.assertEqual(step(y, -24.1), [0, small.early.UP])
                    self.assertEqual(path.index, 2)
                self.assertEqual(step(285.5, -24.1), [0, 0])
                self.assertEqual(path.path[path.index][0], "low_bank")
                self.assertEqual(step(285.4, -24.1), [0, small.early.UP | small.early.JUMP])
                self.assertTrue(small.fix_axis(driver, 0))

    def test_opening_turn_tracks_the_approach_before_handoff(self):
        # Observed P1 positions at release+69 through +72, for forward
        # first applied at +36, +37 (both r16 runs), and +38 respectively.
        for n in (2, 3):
            for start, ys, turn in (
                    (36, (297.4242, 297.4894, 297.5412, 297.5811), 70),
                    (37, (297.3518, 297.4242, 297.4894, 297.5531), 70),
                    (38, (297.2791, 297.3517, 297.4242, 297.4893), 72)):
                with self.subTest(players=n, start=start):
                    driver = small.pilot()
                    xyz = [[30., 295., -7.] for _ in range(n)]
                    for scene, level in enumerate(small.route.MAPS[:3], 1):
                        small.command(driver, level, scene, xyz, [0]*7, [0]*45, False)
                    for offset in range(73):
                        if offset >= 69:
                            xyz[0][1] = ys[offset-69]
                        keys = small.command(driver, level, 0, xyz, [0]*7, [0]*45, False)
                        if offset >= 69:
                            self.assertEqual(keys, [5 if offset >= turn else 1]+[0]*(n-1))


class Evidence(unittest.TestCase):
    def test_actual_writes_and_approved_commits_including_idle_third_seat(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(small, "votes"):
            folder = Path(temp)
            for n in (2, 3):
                frames = [[t, "learn_10", 0, [], [0]*n, [0, key, 0][:n]] for t, key in ((1, 0), (2, 32))]
                commands = [[s, None, "TIMED"] for s in range(1, n+1)]+[[2, None, "HEADING"]]
                relay = []
                for seq, src in ((1, 0), (2, 2)):
                    for seat in range(1, n+1):
                        key = 32 if src and seat == 2 else 0
                        commands.append([seat, src, f"INPUTT {seq} {key} {src}"])
                        prefix = f"{seat} {seat} {seq} {key} {src}"
                        relay.append(f"RECV 0 {prefix} {src} {'OK' if src else 'STALE'}")
                        if src:
                            relay.append(f"COMMIT 1 {prefix} {seat} OK")

                def check(writes, records):
                    (folder/"inputs.jsonl").write_text("\n".join(map(json.dumps, writes)))
                    (folder/"relay.input.log").write_text("\n".join(records))
                    return small.inputs(folder, frames, n)

                self.assertEqual(len(check(commands, relay)), n)
                for writes, records in ((commands[:-1], relay[:-2]), (commands, relay+[relay[-1]]),
                                        (commands, [r.replace("2 2 2 32", "2 4 2 32") for r in relay]),
                                        (commands, [r.replace("32 2 2 OK", "32 2 2 STALE") for r in relay])):
                    with self.assertRaises(ValueError):
                        check(writes, records)

    def test_staggered_votes_require_each_socket_and_native_mask(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            for name in ("jail_10", "jail_20"):
                (folder/name).mkdir()
            frames = [[t, "jail_10" if t <= 120 else "jail_20", 1 if t <= 120 else 121]
                      for t in range(1, 241)]
            for n in (2, 3):
                mask = (1 << n)-1
                first = f"115 1 Jail_10 {mask}\n"
                both = first+f"235 121 Jail_20 {mask}\n"
                for path, content in ((folder/"jail_10", first), (folder/"jail_20", both), (folder, both)):
                    (path/"skip-applied.txt").write_text(content)
                written = {s: [(91+7*s, 1), (211+7*s, 121)] for s in range(1, n+1)}
                small.votes(folder, frames, n, written)
                for bad in ([], written[1], written[n][::-1], written[n]*2):
                    with self.assertRaises(ValueError):
                        small.votes(folder, frames, n, {**written, n: bad})
                for bad in (first, both+first, both.replace("235", "121"), both.replace(f" {mask}\n", " 15\n")):
                    (folder/"skip-applied.txt").write_text(bad)
                    with self.assertRaises(ValueError):
                        small.votes(folder, frames, n, written)

    def test_new_game_does_not_infer_size_from_a_capture(self):
        for n in (1, 4, 2.0, True):
            with self.assertRaises(ValueError):
                small.audit(Path("."), n)
            with self.assertRaises(ValueError):
                asyncio.run(small.record(n))
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            for n in (2, 3):
                for claims in (dict(players=4, capacity=4), dict(players=n, capacity=4),
                               dict(players=n, capacity=n, votes=[[]]*4)):
                    (folder/"traversal.json").write_text(json.dumps(claims))
                    with self.assertRaisesRegex(ValueError, "requested size"):
                        small.audit(folder, n)

    def test_two_and_three_clients_really_subscribe_and_vote(self):
        async def run(folder, n):
            class Socket:
                def __init__(self, slot):
                    self.slot, self.last, self.seq = slot, {}, 0
                    self.token, self.writer = True, io.BytesIO()

                async def negotiate(self):
                    self.writer.write(b"TIMED\nSAMPLES\n")

                async def _line(self):
                    return b"HEADING 1\n"

                async def snapshot(self):
                    t = self.last.get(b"WORLD", 0)+1
                    self.last[b"WORLD"] = t
                    self.sample = (t, 0)
                    return (t, *row[1:])

            connected = []
            async def connect(address, claim):
                self.assertEqual((address, claim), ("127.0.0.1:42", True))
                connected.append(Socket(len(connected)+1))
                return connected[-1]

            row = sample(n)[1][0]
            row[-1]["SCENE"] = ["1"]
            party = small.Traversal(asyncio.get_running_loop().create_future(), [])
            def control(driver, *args):
                if party.tick == 110 and n == 2:
                    driver.river_axis = True  # A heading-only change must send a round.
                if party.tick == 114:
                    driver.stop = "test"
                return [0]*n
            args = SimpleNamespace(players=n, capacity=n, port=42)
            with patch.object(small.sparse.Peer, "connect", connect), \
                    patch.object(small, "command", control):
                result = await party.drive(args, folder, False, **small.OPTIONS)
            self.assertEqual(result["pilot_revision"], 3 if n == 2 else 2)
            self.assertEqual(len(connected), n)
            self.assertEqual(result["votes"], [[1]]*n)
            for i, peer in enumerate(connected, 1):
                sent = peer.writer.writer.getvalue()
                self.assertEqual(b" 111 16385\n" in sent, n == 2 and i == 2)
                self.assertIn(b"INPUTT 1 0 0\n", sent)
                self.assertIn(f"SKIP {91+7*i} 1\n".encode(), sent)
            frames = list(map(json.loads, (folder/"frames.jsonl").read_text().splitlines()))
            self.assertEqual(len(frames), 115)
            self.assertTrue(all(len(field) == n for row in frames for field in row[3:]))
        for n in (2, 3):
            with tempfile.TemporaryDirectory() as temp:
                asyncio.run(run(Path(temp), n))


RUN = small.route.ROOT/"buildlogs/evidence/new-game-2qvzfed6"
R16 = (RUN.parent/"new-game-2p-qrg5hwm2", RUN.parent/"new-game-3p-usbuz1vq")
R20 = RUN.parent/"new-game-2p-97velrwn"
R21 = RUN.parent/"new-game-2p-z517hsrx"


@unittest.skipUnless((R21/"traversal.json").is_file(), "Local r21 evidence unavailable")
class RiverEvidence(unittest.TestCase):
    def test_old_masks_and_first_timed_correction_on_stopped_river(self):
        with self.assertRaisesRegex(ValueError, "15552: approach limit at river_landing"):
            small.audit(R21, 2)
        legacy, current = small.pilot(2), small.pilot()
        world, = R21.glob("*.world.log")
        with world.open("rb") as stream, (R21/"frames.jsonl").open() as rows:
            hosts = small.hub_destination.host_frames(stream, 1, 15552)
            for t, level, scene, xyz, held, sent in map(json.loads, rows):
                host = next(hosts)
                args = (level, scene, xyz, list(map(int, host.get(b"FLAGS", ()))),
                        list(map(int, host.get(b"CELLS", ()))), False)
                self.assertEqual(small.command(legacy, *args), sent)
                self.assertFalse(small.fix_axis(legacy, scene))
                keys = small.command(current, *args)
                self.assertEqual(small.fix_axis(current, scene), t >= 14596)
                if t < 14596:
                    self.assertEqual(keys, sent)
                if t == 14596:
                    self.assertEqual((held, sent, keys), ([0, 10], [0, 8], [0, 1]))
                    self.assertEqual(current.lum.downstream.index, 2)
        self.assertEqual((t, keys, legacy.stop), (15552, [0, 0], "approach limit at river_landing"))
        self.assertEqual(current.stop, legacy.stop)


@unittest.skipUnless((R20/"traversal.json").is_file(), "Local r20 evidence unavailable")
class CageEvidence(unittest.TestCase):
    def test_retry_height_on_stopped_run_is_not_a_grant(self):
        with self.assertRaisesRegex(ValueError, "second cage attack unconfirmed"):
            small.audit(R20, 2)
        legacy, current = small.pilot(1), small.pilot()
        first_change, presses, previous = None, [], 0
        world, = R20.glob("*.world.log")
        with world.open("rb") as stream, (R20/"frames.jsonl").open() as rows:
            hosts = small.hub_destination.host_frames(stream, 1, 20207)
            for t, level, scene, xyz, held, sent in map(json.loads, rows):
                host = next(hosts)
                flags = list(map(int, host.get(b"FLAGS", ())))
                cells = list(map(int, host.get(b"CELLS", ())))
                args = level, scene, xyz, flags, cells, False
                self.assertEqual(small.command(legacy, *args), sent)
                keys = small.command(current, *args)
                if keys != sent:
                    first_change = first_change or t
                    self.assertEqual(keys[0], sent[0])
                    self.assertEqual(keys[1] ^ sent[1], small.early.FIRE)
                if first_change and keys[1] == small.early.FIRE and not previous:
                    self.assertGreaterEqual(xyz[1][2], 29.5)
                    presses.append(t)
                previous = keys[1]
        self.assertEqual((t, first_change), (20207, 19712))
        self.assertEqual(presses, [19724, 19804, 19887, 19994, 20076, 20158])
        self.assertEqual(legacy.stop, "second cage attack unconfirmed")
        self.assertEqual(current.stop, legacy.stop)


@unittest.skipUnless(all((p/"traversal.json").is_file() for p in R16), "Local r16 evidence unavailable")
class StoppedEvidence(unittest.TestCase):
    def test_earlier_request_with_recorded_delay_and_no_false_transfer(self):
        for n, folder in enumerate(R16, 2):
            with self.subTest(players=n):
                with self.assertRaisesRegex(ValueError, "cage Lum exploration limit"):
                    small.audit(folder, n)
                frames = list(map(json.loads, (folder/"frames.jsonl").read_text().splitlines()))
                release = next(t for t, level, scene, *_ in frames if level == "learn_10" and not scene)
                requested = next(t for t, *_, sent in frames[release-1:] if sent[0] == 5)
                applied = next(t for t, *_, held, sent in frames[release-1:] if held[0] == 5)
                self.assertEqual((requested-release, applied-release), (71, 73))
                driver = small.pilot()
                for t, level, scene, xyz, held, sent in frames[:requested]:
                    keys = small.command(driver, level, scene, xyz, [0]*7, [0]*45, False)
                    if keys != sent:
                        break
                self.assertEqual((t, keys), (requested-1, [5]+[0]*(n-1)))
                self.assertEqual(t+(applied-requested), release+72)


@unittest.skipUnless((RUN/"traversal.json").is_file(), "Local four-seat evidence unavailable")
class OriginalEvidence(unittest.TestCase):
    def test_real_four_player_route_cannot_be_relabelled(self):
        for n in (2, 3):
            with self.assertRaisesRegex(ValueError, "requested size"):
                small.audit(RUN, n)
        summary = json.loads((RUN/"traversal.json").read_bytes())
        summary["votes"].pop()
        with self.assertRaisesRegex(ValueError, "votes"):
            small.proof.timeline(RUN, summary, small.LEVELS, 1)

    def test_slide_credit_on_native_clock_and_duplicate_contact(self):
        path = sorted(RUN.glob("*.trace"))[1]
        self.assertEqual(small.jail_contacts(path, 123, 7528), {5506: 1, 5711: 2, 5868: 3, 5950: 4, 6193: 5})
        original = path.with_suffix(".credit.log").read_text()
        with patch.object(Path, "read_text", return_value=original*2), self.assertRaises(ValueError):
            small.jail_contacts(path, 123, 7528)
