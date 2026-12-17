"""Offline campaign receipts, in-memory peers and synthetic engine publications."""
import asyncio
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net import checkpoints as cp, health_transfer as hp, host
from net import test_wipe_session as sessions
from net.progress import Progress
from net.test_generated_lums import fixture, owned, tag
from net.test_osc8 import pair, seal, snapshot
from net.test_transfer_reservations import connect


class StageCounts(unittest.TestCase):
    def test_fixed_checkpoint_and_hub_exit_use_the_whole_stage(self):
        # Bast_10 owns #57 and #58, Bast_09 owns #14. The last five span
        # two words. A stale local count of 40 is no longer current.
        level = "Bast_10"
        rows = (((57, 9, 12), 5), ((58, 9, 12), 5))
        keys = set(range(401, 406)) | set(range(411, 421))
        entry = fixture(b"OSP2", keys=keys, level="Mapmonde")
        with tempfile.TemporaryDirectory() as work:
            checks = cp.Checkpoints(Path(work), level)
            for left in (34, 40, 41, 35):
                ledger = fixture(b"OSL2", rows, level=level, remaining=left)
                self.assertTrue(cp.ledger_items(ledger, level))
                for raw in (snapshot(rows, keys, level=level, remaining=left),
                            fixture(b"OSC7", rows, keys, level=level, remaining=left)):
                    self.assertEqual(cp.validate(pair(90, level), raw, level, 90), left == 35)
                checks.departure.write_bytes(ledger)
                checks.outgoing.write_bytes(entry)
                if left == 35:
                    self.assertEqual(checks.change_map("Mapmonde", 90), entry)
                    checks.commit_departure()
                    continue
                with self.assertRaisesRegex(ValueError, "stage count"):
                    checks.change_map("Mapmonde", 90)
                self.assertEqual(checks.level, level)
                self.assertEqual(checks.departure.read_bytes(), ledger)
                self.assertEqual(checks.outgoing.read_bytes(), entry)
                if left == 40:  # Valid as a prior visit, never as this exit.
                    cp.require_cage_flags(level, ledger, entry)
                else:
                    with self.assertRaisesRegex(ValueError, "stage count"):
                        cp.require_cage_flags(level, ledger, entry)

    def test_exceptional_stage_ranges_ignore_adjacent_bits(self):
        for level, actor, key, sibling, left in (
                ("Learn_10", (81, 9, 13), 1399, 1396, 3),
                ("Boat01", (32, 9, 19), 1371, 1301, 92),
                ("Astro_10", (43, 9, 18), 1302, 1394, 92),
                ("Water_10", (44, 9, 10), 166, 200, 48)):
            keys = {key, sibling, 1395, 1300, 150, 201, 842, 962}
            for count in (left-1, left, left+1):
                with self.subTest(level=level, count=count):
                    raw = snapshot(((actor, 1),), keys, level=level, remaining=count)
                    self.assertEqual(cp.validate(pair(90, level), raw, level, 90), count == left)


LEVEL, HUB = "Learn_30", "Mapmonde"
FIVE = ((tag(1), 5),)
FIRST = {1, 2, 3, 4, 5, 842}
BOTH = FIVE + ((tag(12), 1),)
SECOND = FIRST | {12, 843}


class GuestReturn(unittest.IsolatedAsyncioTestCase):
    asyncSetUp = sessions.WipeFlow.asyncSetUp
    frame = sessions.WipeFlow.frame

    async def run_visits(self, *, incomplete_at=None):
        (self.root / "Data/World/Levels" / LEVEL).mkdir()
        self.args.level = LEVEL
        self.args.players = 2
        self.args.story = True
        self.ledger = self.transfer = None

        async def memory_server(factory, *args, **kwargs):
            self.factory = factory
            sock = Mock()
            sock.getsockname.return_value = ("127.0.0.1", 1234)
            return Mock(wait_closed=AsyncMock(), sockets=[sock])

        def ready(port):
            self.lead = connect(self.factory)
            self.guest = connect(self.factory)

        def process(env, index):
            level, target = (HUB, LEVEL) if index % 2 else (LEVEL, HUB)
            self.assertEqual(env["OSO_EXPECT_MAP"], level)
            if index:
                self.assertEqual((self.box / "checkpoint-state.entry").read_bytes(), self.transfer)
            revisit = self.box / "collectibles.entry"
            if level == LEVEL and index:
                self.assertEqual(revisit.read_bytes(), self.ledger)
                self.assertFalse(self.restore.exists())
            else:
                self.assertFalse(revisit.exists())
            if level == HUB:
                self.previous = Progress.for_campaign(self.save, index)
                if index == 1:
                    self.original = self.previous
                self.assertEqual((self.box / "presence.txt").read_bytes(), b"1 1 2 0 0\n")
                if incomplete_at == index:
                    with (self.box / "world.txt").open("ab") as out:
                        out.write(b"STATE %d 1 2 3 1 4 5 6\n" % (50*index+1))
                    self.closed.set()
                    return
                self.guest = connect(self.factory, token=self.guest.token)
                self.assertEqual(self.guest.slot, 2)
                self.guest.data_received(b"CELLS\n")
            tick = (index+1)*50
            keys, rows = (FIRST, FIVE) if index < 2 else (SECOND, BOTH)
            block = hp.HealthBlock(3, 3, int(env["OSO_HEALTH_EPOCH"]), (12, 30, 110, 17),
                                   ((1, 12, 30, 110, 17), (2, 8, 30, 110, 8), (0,)*5, (0,)*5))
            entry = fixture(b"OSP2", keys=keys, level=target, tick=tick)
            words = [int.from_bytes(s[-1], "little") for s in cp._world_scripts(entry) if s[3] == 42]
            cells = ("CELLS %d " % tick + " ".join(map(str, words)) + "\n").encode()
            with (self.box / "world.txt").open("ab") as out:
                out.write(b"OWNERS %d 1 2 0 0\nFLAGS %d 0 0 0 0 0 0 0\n" % (tick, tick))
                out.write(cells)
            self.frame(tick)
            while self.guest.world_tick < tick:
                yield None
            if index:
                self.assertIn(cells, b"".join(call.args[0] for call in self.guest.link.write.call_args_list))
            if level == LEVEL:
                state = snapshot(rows, keys, tick=tick, remaining=45 if not index else 44,
                                 health=hp.encode(block))
                (self.box / "checkpoint.txt").write_bytes(pair(tick))
                (self.box / "checkpoint-state.bin").write_bytes(state)
                if index == 4:
                    self.final = state
                    return
                self.ledger = fixture(b"OSL2", rows, tick=tick, remaining=45 if not index else 44)
                (self.box / "collectibles.exit").write_bytes(self.ledger)
            self.transfer = seal(b"OSP3" + entry[4:-4] + hp.encode(block))
            (self.box / "checkpoint-state.exit").write_bytes(self.transfer)
            (self.box / "transition.txt").write_text(f"{tick} {target}\n")
            if level == LEVEL:
                self.guest.link.is_closing.return_value = True

        def launch(command, *, env, **kwargs):
            index = len(self.launches)
            self.launches.append(env)
            return sessions.Process(process(env, index))

        self.args.on_ready = ready
        with patch.object(host, "ROOT", self.root), patch.object(host.subprocess, "Popen", launch), \
                patch.object(asyncio.get_running_loop(), "create_server", memory_server):
            await asyncio.wait_for(host.session(self.box, self.args, self.closed), 8)

    async def test_drop_during_exit_rejoin_two_hub_trips_and_torn_primaries(self):
        await self.run_visits()
        self.assertEqual(len(self.launches), 5)
        slot = Progress.for_campaign(self.save, 5)
        self.assertEqual(cp.weighted_items(slot.revisit), set(BOTH))
        self.assertEqual(slot.revisit, self.ledger)
        slot.path.write_bytes(b"torn")
        slot.entry.write_bytes(b"torn")
        report = host.recovery_report(self.save)
        self.assertEqual((report["revision"], report["level"], report["tick"]), (5, LEVEL, 250))
        self.assertEqual((report["entry"], report["selected"]), ("reserve", "earned"))
        cold = Progress.for_campaign(self.save, 5)
        self.assertEqual(cold.candidate(LEVEL, 250)[2], self.final)
        self.assertEqual(owned(cold.entry_data(LEVEL)), SECOND)
        self.assertIsNone(cold.candidate(LEVEL, 249))
        cold.earned.write_bytes(self.original.earned.read_bytes())
        with self.assertRaisesRegex(ValueError, "No valid saved checkpoint"):
            host.recovery_report(self.save)

    async def test_drop_and_unpaired_hub_never_publish_departure(self):
        await self.run_visits(incomplete_at=1)
        report = host.recovery_report(self.save)
        self.assertEqual((report["revision"], report["level"], report["tick"]), (1, LEVEL, 50))
        self.assertFalse(list(self.root.glob("*.osl*")))
        self.assertEqual(owned(Progress.for_campaign(self.save, 1).candidate(LEVEL, 50)[2]), FIRST)

    async def test_unpaired_second_return_torn_primary_keeps_new_drop(self):
        await self.run_visits(incomplete_at=3)
        self.previous.path.write_bytes(b"partial")
        report = host.recovery_report(self.save)
        self.assertEqual((report["revision"], report["level"], report["selected"]), (3, LEVEL, "earned"))
        cold = Progress.for_campaign(self.save, 3)
        self.assertEqual(cp.weighted_items(cold.revisit), set(FIVE))
        self.assertEqual(owned(cold.entry_data(LEVEL)), FIRST)
        restored = cold.candidate(LEVEL, 150)[2]
        self.assertEqual(owned(restored), SECOND)
        self.assertEqual(cp.weighted_items(restored), set(BOTH))
