"""Synthetic loopback transcripts only: no sockets, builds or engine."""
import asyncio
from copy import deepcopy
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net.campaign import Campaign
from qa import bonus_delegate as race


ORIGINAL = [1, 2, 3, 4]
VACANT = [0, 2, 3, 4]
AWAY = [0, 0, 3, 4]
RETURNED = [0, 5, 6, 4]
EXIT = 1090


def local(t):
    return t+7 if t <= EXIT else t-EXIT


def traces(folder, resume):
    # Native clocks are independent of wire ticks. The runner wakes 43 frames
    # after the controller starts the race, and accepts only the later strokes.
    edges = [(1, "12 2 11 1 1 3"), (1, "12 2 11 0 1 2"), (2, "12 2 11 1 3 2"),
             (58, "12 2 11 0 2 3"), (792, "12 2 11 0 3 4"), (835, "13 10 12 0 1 4"),
             (996, "12 2 11 0 4 14"), (996, "12 2 11 1 2 1"), (1006, "12 2 11 0 14 13"),
             (EXIT, "12 2 11 0 13 10")]
    (folder/"1.trace").write_text("VISIT 1 Bonux\n"+"".join(
        f"EDGE {local(t)} Bonux {key}\n" for t, key in edges)+f"BOUNDARY {EXIT} EXIT Mapmonde 0\n")
    (folder/"2.trace").write_text("VISIT 1 Mapmonde\n")
    events = [(1, "12 2 eProc_SetMainActor -1"), (58, "12 1 eCond_JustPressedBut 1"),
              (792, "12 1 eCond_PressedBut 1"), (996, "12 1 eCond_JustPressedBut 1"),
              (1005, "12 1 eCond_PressedBut 1"), (1006, "12 1 eCond_PressedBut 0"),
              (1042, "12 2 eCond_JustPressedBut 1"), (EXIT, "12 1 eCond_JustPressedBut 1"),
              (EXIT, "12 1 eProc_ChangeMap -1")]
    for t in range(848, 947, 14):
        events.extend([(t, "13 1 eCond_JustPressedBut 1"), (t, "13 1 eFunc_MinimumReal -1")])
    for a, b, test in ((10, 44, "12 1 eCond_JustPressedBut"), (682, 692, "12 1 eCond_PressedBut"),
                       (727, 737, "12 1 eCond_JustPressedBut"), (972, 980, "13 1 eCond_JustPressedBut"),
                       (1022, 1029, "12 2 eCond_JustPressedBut"), (1066, 1073, "12 1 eCond_JustPressedBut")):
        events.extend((t, test+" 0") for t in range(a, b))
    if resume:
        events.extend((t, "12 1 eCond_JustPressedBut 0") for t in range(366, 448))
    (folder/"1.trace.ai").write_text("".join(
        f"Bonux {local(t)} {call}\n" for t, call in sorted(events, key=lambda x: x[0])))
    for i, ticks, name in ((1, range(1, EXIT+1), "Bonux"), (2, range(EXIT+1, EXIT+61), "Mapmonde")):
        (folder/f"{i}.interaction.log").write_text("".join(f"LEVEL {t} {local(t)} {name}\n" for t in ticks))


async def capture(folder, resume, restart=None):
    """Run the actual sender against a two-tick delayed, in-memory relay."""
    scratch = folder/"scratch"
    scratch.mkdir()
    game = Campaign(folder/"campaign.json", ["Bonux", "Mapmonde"], "Bonux")
    game.advance("Mapmonde")
    traces(folder, resume)
    frames, sent, clients = {}, {}, []
    gate = asyncio.Event()
    beats = {2: 0, 3: 0, 4: 0}

    def snapshot(t):
        ids = ORIGINAL if t <= 24 else VACANT
        owners = ORIGINAL if t <= 25 else VACANT
        if resume and t > 300:
            ids = AWAY if t <= 360 else [0, 5, 3, 4]
            owners = VACANT if t == 301 or t >= 364 else AWAY
        active = 15 if t <= 24 else 12 if resume and 300 < t < 364 else 14
        if resume and t > 420:
            ids = [0, 5, 0, 4] if t <= 480 else RETURNED
            if t < 484:
                active = 10
                if t > 421:
                    owners = [0, 2, 0, 4]
        roster = sum(1 << i for i, ident in enumerate(ids) if ident)
        if t in (24, 36, 360, 390, 480, 510, 790, 1088):
            presence = ORIGINAL if t == 24 else VACANT
            (scratch/"drivers.txt").write_text(" ".join(map(str, [active, *presence, *ids])))
        keys, samples = [], []
        first, level = (1, "Bonux") if t <= EXIT else (EXIT+1, "Mapmonde$0$0")
        for seat, owner in enumerate(owners, 1):
            gen = 5 if resume and seat == 2 and t >= 364 else 6 if resume and seat == 3 and t >= 484 else owner
            seq, key = sent.get((gen, t-2), (0, 0)) if t-2 >= first else (0, 0)
            samples.extend([gen if seq else 0, seq])
            keys.append(key)
        hp = 12 if t <= EXIT else 0
        main = 12 if t == 1 else 3 if t <= EXIT else 0
        x = max(0, min(t, 996)-792)/20
        extras = f"12 1 2 3 {hp} 30" if owners[2] else "8 0 0 0 0 0"
        parts = dict(ACTIVE=str(active), LIFE="0", SCENE="0", EGATE="0", STATE=f"{x} 1 1 1 5 6 7",
                     EXTRA=f"{extras} 4 5 6 {hp} 30", KEYS=" ".join(map(str, keys)),
                     WORLD=f"{main} {hp if owners[1] else -1} 0 0")
        parts = {k: v.split() for k, v in parts.items()}
        frame = dict(OWNERS=list(map(str, owners)), SAMPLES=list(map(str, samples)),
                     **{k: v for k, v in parts.items() if k != "ACTIVE"})
        frame["LIFE"] = ["0"]*5
        frames[t] = frame
        return t, level, first, roster, ids, parts

    class Peer(race.sparse.Peer):
        def __init__(self, slot, generation):
            super().__init__(asyncio.StreamReader(), self, slot)
            self.generation = generation
            self.tick = {5: 361, 6: 481}.get(generation, 0)
            self.token = str(generation).encode()*64
            self.buffered.append(b"TIMED 1\n")
            self.closed = self.left = False

        def write(self, data):
            if data.startswith(b"TIMED"):
                assert data.startswith(b"TIMED\nSAMPLES\n")
            elif data.startswith(b"INPUTX"):
                assert data.endswith(b" 0\n") and self.token and not self.closed
                if self.last:
                    assert restart and self.tick == EXIT and self.generation == RETURNED[self.slot-1]
                    beats[self.slot] += 1
                    if min(beats.values()) >= 3:
                        gate.set()
            else:
                cmd, seq, key, tick = data.split()
                assert cmd == b"INPUTT" and 0 < int(tick) == self.tick
                sent[self.generation, self.tick] = int(seq), int(key)

        async def drain(self):
            pass

        def is_closing(self):
            return self.closed

        async def leave(self):
            self.left = self.closed = True

        async def close(self):
            self.closed = True

        async def snapshot(self):
            if restart and self.tick == EXIT:
                # The engine is silent until repeated keepalives have reached
                # *all* currently claimed sockets. A timeout must not cancel this read.
                await gate.wait()
                if restart == "lost":
                    raise EOFError("Server disconnected")
            self.tick += 1
            row = snapshot(self.tick)
            self.last[b"WORLD"] = self.tick
            self.sample = self.tick, int(frames[self.tick]["SAMPLES"][2*self.slot-1])
            return row

    async def connect(address, *, claim=False, resume=None):
        gen = len(clients)+1
        assert address == "127.0.0.1:42"
        slot = gen if gen <= 4 else gen-3
        assert claim if gen <= 4 else resume == clients[slot-1].token and clients[slot-1].closed
        peer = Peer(slot, gen)
        clients.append(peer)
        return peer

    clock = SimpleNamespace(monotonic=lambda: len(frames)/60 + (6 if gate.is_set() else 0))
    with patch.object(race.sparse.Peer, "connect", connect), patch.object(race, "time", clock), \
            patch.object(race, "HEARTBEAT", .001):
        try:
            await asyncio.wait_for(race.play(None, SimpleNamespace(port=42), folder, scratch, resume), 5)
        finally:
            assert all(p.closed for p in clients) and [p.slot for p in clients if p.left] == [1]
    with (folder/"session.world.log").open("w") as stream:
        for t, frame in sorted(frames.items()):
            for k, v in frame.items():
                stream.write(f"{k} {t} {' '.join(v)}\n")


class Delegation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        asyncio.run(capture(cls.folder, True))
        cls.record = json.loads((cls.folder/"handoff.json").read_bytes())
        cls.rows = list(map(json.loads, (cls.folder/"receipts.jsonl").read_text().splitlines()))
        cls.commands = list(map(json.loads, (cls.folder/"inputs.jsonl").read_text().splitlines()))
        with (cls.folder/"session.world.log").open("rb") as stream:
            cls.frames = list(race.host_frames(stream, 1, len(cls.rows)))

    def replay(self, rows=None, frames=None, commands=None, record=None):
        return race.wire(rows or self.rows, frames or self.frames, iter(commands or self.commands),
                         record or self.record)

    def test_both_arms_with_delayed_echoes_and_new_sequence_space(self):
        with tempfile.TemporaryDirectory() as tmp:
            asyncio.run(capture(Path(tmp), False))
            direct = race.audit(Path(tmp))
        resumed = race.audit(self.folder)
        for report in (direct, resumed):
            self.assertEqual((report["driver"], report["intro"], report["exit_tick"]), (2, 58, EXIT))
            self.assertEqual(report["strokes"], list(range(792, 947, 14)))
            self.assertEqual((report["menu"], report["release"], report["choice"]), (996, 1006, 1042))
            self.assertEqual(report["shared_ticks"], EXIT+60)
            self.assertEqual([p[2:] for p in report["rejected"] if p[2] != 2],
                             [[3, 8], [4, 4096], [3, 8], [3, 2], [4, 32]])
        self.assertEqual(direct["generations"], VACANT)
        self.assertEqual(resumed["generations"], RETURNED)
        self.assertEqual(resumed["rejected"][:2], [[10, 43, 2, 4096], [366, 447, 2, 4096]])

    def test_silent_restart_keeps_rotated_peers_and_script_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            asyncio.run(capture(folder, True, "slow"))
            identity = dict(resume=True, host_sha256="b"*64, bonux_sha256=race.BONUX_SHA,
                            script_sha256=race.host_hash(Path(race.__file__)))
            manifest = folder/"probe.json"
            manifest.write_text(json.dumps(identity))
            report = race.audit(folder)
            self.assertEqual(report["script_sha256"], identity["script_sha256"])
            self.assertEqual(report["host_sha256"], identity["host_sha256"])
            self.assertGreater(report["restart_seconds"], 5)
            self.assertEqual(report["restart_heartbeats"], {"2": 3, "3": 3, "4": 3})
            self.assertEqual(report["generations"], RETURNED)
            self.assertEqual(report["arrival"], EXIT+1)
            manifest.write_text(json.dumps(dict(identity, bonux_sha256="0"*64)))
            with self.assertRaisesRegex(ValueError, "Bonux scripts"):
                race.audit(folder)

    def test_failure_retains_handoff_without_claiming_arrival(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            with self.assertRaises(EOFError):
                asyncio.run(capture(folder, True, "lost"))
            partial = json.loads((folder/"handoff.json").read_bytes())
            self.assertEqual(partial["error"], "EOFError")
            self.assertEqual((partial["level"], partial["tick"], partial["confirm"]), ("bonux", EXIT, EXIT))
            self.assertNotIn("arrival", partial)
            self.assertEqual(race.bindings(partial, ORIGINAL), RETURNED)
            self.assertEqual(len((folder/"receipts.jsonl").read_text().splitlines()), EXIT)
            self.assertEqual(json.loads((folder/"inputs.jsonl").read_text().splitlines()[-1])[2:], [EXIT, 0])
            with self.assertRaisesRegex(ValueError, "Incomplete capture"):
                race.audit(folder)

    def test_heartbeats_cannot_replace_hub_samples(self):
        rows, frames = deepcopy(self.rows), deepcopy(self.frames)
        for row, frame in zip(rows[EXIT:], frames[EXIT:]):
            row[6]["2"] = 0
            frame[b"SAMPLES"][2:4] = [b"0", b"0"]
        with self.assertRaisesRegex(ValueError, "Mapmonde neutral"):
            self.replay(rows=rows, frames=frames)

    def test_no_reservation_in_place_of_leave_or_replacement_in_place_of_resume(self):
        for tick, index, change in (("36", 1, 1), ("360", 2, 0), ("390", 6, 2), ("790", 2, 5),
                                    ("480", 3, 0), ("510", 7, 3)):
            record = deepcopy(self.record)
            record["drivers"][tick][index] = change
            with self.subTest(tick=tick), self.assertRaises(ValueError):
                self.replay(record=record)
        for change in (dict(rotated=False), dict(elapsed=8.1), dict(joined=364)):
            record = deepcopy(self.record)
            record["returns"][0].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.replay(record=record)
        with self.assertRaises(ValueError):
            self.replay(record=dict(self.record, leave_elapsed=8))
        frames = deepcopy(self.frames)
        frames[790][b"OWNERS"][1] = b"5"
        with self.assertRaisesRegex(ValueError, "owner"):
            self.replay(frames=frames)

    def test_every_intervention_and_neutral_needs_current_ack(self):
        for t, seat in ((24, 2), (44, 2), (56, 2), (366, 2), (420, 2), (448, 2), (682, 3), (727, 4),
                        (790, 2), (792, 2), (972, 3), (1006, 2), (1022, 3), (1066, 4), (EXIT, 2)):
            rows = deepcopy(self.rows)
            rows[t-1][6][str(seat)] = 0
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "unacknowledged"):
                self.replay(rows=rows)
        for t in (44, 56, 448, 791, 1006):
            rows, frames = deepcopy(self.rows), deepcopy(self.frames)
            rows[t-1][6]["2"] = 0
            frames[t-1][b"SAMPLES"][2:4] = [b"0", b"0"]
            with self.subTest(gap=t), self.assertRaisesRegex(ValueError, "neutral|release"):
                self.replay(rows=rows, frames=frames)

    def test_expired_backwards_or_old_generation_samples_even_with_matching_ack(self):
        for t, old in ((790, 750), (791, 788), (366, None)):
            rows, frames = deepcopy(self.rows), deepcopy(self.frames)
            if old:
                frames[t-1][b"SAMPLES"][2:4] = frames[old-1][b"SAMPLES"][2:4]
                rows[t-1][6]["2"] = rows[old-1][6]["2"]
            else:
                frames[t-1][b"SAMPLES"][2] = b"2"
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "Stale"):
                self.replay(rows=rows, frames=frames)
        for index, value in ((1, 0), (2, 0), (2, 789), (3, 0)):
            commands = deepcopy(self.commands)
            next(c for c in commands if c[0] == 2 and c[2] == 790)[index] = value
            with self.subTest(index=index), self.assertRaisesRegex(ValueError, "submission"):
                self.replay(commands=commands)

    def test_no_peer_loss_or_divergence_at_arrival(self):
        rows = deepcopy(self.rows)
        del rows[-1][6]["4"]
        with self.assertRaisesRegex(ValueError, "Missing peer"):
            self.replay(rows=rows)
        frames = deepcopy(self.frames)
        frames[-1][b"KEYS"][1] = b"32"
        with self.assertRaisesRegex(ValueError, "disagreement"):
            self.replay(frames=frames)
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            self.replay(frames=self.frames[:-1])

    def test_no_inherited_edge_guest_action_or_echo_only_pass(self):
        probe, rejected, _ = self.replay()
        visit, = race.parse_trace((self.folder/"1.trace").read_bytes())
        events = (self.folder/"1.trace.ai").read_text()
        clock = {t: local(t) for t in range(1, EXIT+1)}
        for t, call in ((28, "12 1 eCond_JustPressedBut"), (366, "12 1 eCond_JustPressedBut"),
                        (682, "12 1 eCond_PressedBut"), (727, "12 1 eCond_JustPressedBut"),
                        (972, "13 1 eCond_JustPressedBut"), (1022, "12 2 eCond_JustPressedBut"),
                        (1066, "12 1 eCond_JustPressedBut")):
            line = f"Bonux {local(t)} {call} 0"
            for altered in (events.replace(line+"\n", ""), events.replace(line, line[:-1]+"1")):
                with self.subTest(t=t), self.assertRaises(ValueError):
                    race.native(probe, rejected, visit, altered.splitlines(), clock)
        with self.assertRaisesRegex(ValueError, "stroke"):
            race.native(probe, rejected, visit, events.replace("MinimumReal", "Other").splitlines(), clock)
        probe.positions = dict.fromkeys(probe.positions, (0, 0, 0))
        with self.assertRaisesRegex(ValueError, "did not move"):
            race.native(probe, rejected, visit, events.splitlines(), clock)


class Resume(unittest.IsolatedAsyncioTestCase):
    async def test_level_before_timed_and_first_playable_command(self):
        reader = asyncio.StreamReader()
        reader.feed_data(b"LEVEL 1 Bonux\nSTATE 361 1 2 3 1 4 5 6\nWORLD 361 3 -1 0 0\n"
                         b"TIMED 1\nGENERATIONS 0 5 3 4\nROSTER 14\nACTIVE 362 14\nSAMPLE 362 0\n"
                         b"STATE 362 1 2 3 1 4 5 6\nWORLD 362 3 12 0 0\n")
        writer = Mock(drain=AsyncMock(), is_closing=Mock(return_value=False))
        peer = race.sparse.Peer(reader, writer, 2)
        peer.token = b"b"*64
        row = await race.authenticate(peer, 2, b"a"*64)
        self.assertEqual(row[:5], (362, "Bonux", 1, 14, (0, 5, 3, 4)))
        self.assertEqual(peer.sample, (362, 0))
        await peer.submit(row[0], race.Q, Mock())
        writer.write.assert_called_with(b"INPUTT 2 4096 362\n")
        with self.assertRaisesRegex(ValueError, "rotation"):
            await race.authenticate(peer, 2, peer.token)


if __name__ == "__main__":
    unittest.main()
