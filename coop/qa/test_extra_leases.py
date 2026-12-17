"""Replay held, reserved, resumed and replaced P3/P4 input without a game."""
import asyncio
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock

if __package__:
    from .sparse_live import MeasuredClient, audit_extras
else:
    from sparse_live import MeasuredClient, audit_extras


class ExtraLeases(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.trace = Path(tmp.name) / "host.world.log"
        self.report = {"owners": [[1, 2, 3, 4], [5, 6, 3, 4]], "windows": []}
        self.links = {3: [], 4: []}
        self.rows = {}
        roster = self.report["owners"][-1].copy()
        for seat, start, resume, replacement in ((3, 10, 7, 8), (4, 50, 9, 10)):
            names = ("held", "reserved", "resumed", "held again", "empty", "replaced", "fresh input", "released")
            for n, name in enumerate(names):
                t = start + n * 4
                self.report["windows"].append(dict(name=f"P{seat} {name}", ticks=[t, t+1]))
            for offset in range(30):
                tick = start + offset
                ids = roster.copy()
                keys, samples = [0]*4, [0]*8
                if offset < 3:
                    gen, held = seat, 4
                elif offset < 7 or 15 <= offset < 19:
                    gen, held = 0, 0
                    ids[seat-1] = 0
                elif offset < 15:
                    gen, held = resume, 8 if offset >= 12 else 0
                else:
                    gen, held = replacement, 2 if 24 <= offset < 27 else 0
                    ids[seat-1] = replacement
                keys[seat-1] = held
                if gen:
                    samples[2*seat-2:2*seat] = [gen, 1]
                self.rows[tick] = dict(OWNERS=ids, KEYS=keys, SAMPLES=samples, LIFE=[0, 0], SCENE=[0],
                                       STATE=[1, 2, 3, 1, 4, 5, 6], WORLD=[12, 12, 0, 0])
            for offset, held in ((0, 4), (12, 8), (24, 2)):
                t = start + offset
                self.links[seat].append(dict(seat=seat, timeline=[
                    (b"LEVEL", 1), (b"STATE", t-1), (b"WORLD", t-1),
                    (b"INPUTT", 1, held, t-1), (b"SAMPLE", t, 1)]))
            roster[seat-1] = replacement

    def verify(self):
        self.trace.write_text("".join(f"{kind} {t} {' '.join(map(str, values))}\n"
                                      for t, row in self.rows.items() for kind, values in row.items()))
        return audit_extras(self.trace, self.report, self.links)

    def test_same_actor_on_resume_then_distinct_replacement_on_both_seats(self):
        third, fourth = self.verify()
        for row, start in ((third, 10), (fourth, 50)):
            self.assertEqual(row.pop("held"), [dict(mask=mask, tick=t, source=t-1, sequence=1, receipts=1)
                                               for mask, t in ((4, start), (8, start+12), (2, start+24))])
        self.assertEqual(third, dict(seat=3, generations=[3, 7, 8], reserved=13, resumed=17,
                                     empty=25, replaced=29))
        self.assertEqual(fourth, dict(seat=4, generations=[4, 9, 10], reserved=53, resumed=57,
                                      empty=65, replaced=69))

    def test_stale_keys_between_windows(self):
        for t, i, mask in ((13, 2, 4), (17, 2, 4), (65, 3, 8), (69, 3, 8)):
            with self.subTest(tick=t):
                self.rows[t]["KEYS"][i] = mask
                with self.assertRaisesRegex(RuntimeError, "Stale"):
                    self.verify()
                self.rows[t]["KEYS"][i] = 0

    def test_old_generation_with_neutral_keys_and_reverted_owner(self):
        self.rows[17]["SAMPLES"][4] = 3
        with self.assertRaisesRegex(RuntimeError, "Stale"):
            self.verify()
        self.rows[17]["SAMPLES"][4] = 7
        self.rows[69]["OWNERS"][3] = 4
        with self.assertRaisesRegex(RuntimeError, "owner"):
            self.verify()

    def test_no_missing_tick_or_changed_neighbor(self):
        self.rows[57]["OWNERS"][2] = 3
        with self.assertRaisesRegex(RuntimeError, "Another seat"):
            self.verify()
        self.rows[57]["OWNERS"][2] = 8
        del self.rows[17]
        with self.assertRaisesRegex(RuntimeError, "Missing"):
            self.verify()

    def test_reused_input_generation_or_missing_held_receipt(self):
        self.rows[62]["SAMPLES"][6] = 4
        with self.assertRaisesRegex(RuntimeError, "generations"):
            self.verify()
        self.rows[62]["SAMPLES"][6] = 9
        self.links[4][1]["timeline"].pop()
        with self.assertRaisesRegex(RuntimeError, "generations"):
            self.verify()


class MeasuredPeer(unittest.IsolatedAsyncioTestCase):
    async def test_captures_receipts_and_sends_latest_world_tick(self):
        reader, writer = asyncio.StreamReader(), Mock(drain=AsyncMock())
        peer = MeasuredClient(reader, writer, 3)
        peer.timeline = []
        reader.feed_data(b"TIMED 1\nLEVEL 1 Water_10\nSAMPLE 7 0\n"
                         b"STATE 7 1 2 3 1 4 5 6\nWORLD 7 12 12 0 0\n")
        self.assertTrue((await peer.receive()).startswith("STATE 7 "))
        self.assertTrue((await peer.receive()).startswith("WORLD 7 "))
        await peer.send_extended(4)
        writer.write.assert_called_once_with(b"INPUTT 1 4 7\n")
        self.assertEqual(peer.timeline, [(b"LEVEL", 1), (b"SAMPLE", 7, 0), (b"STATE", 7),
                                         (b"WORLD", 7), (b"INPUTT", 1, 4, 7)])


if __name__ == "__main__":
    unittest.main()
