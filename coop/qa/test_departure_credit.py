"""Offline relay, synthetic exit files and in-memory guest reconnects."""
import asyncio
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net import checkpoints as cp, health_transfer as hp, host, test_wipe_session as sessions
from net.progress import Progress
from net.test_generated_lums import fixture, tag
from net.test_osc8 import pair, seal, snapshot
from net.test_transfer_reservations import connect


LEVEL, HUB = "Learn_30", "Mapmonde"
FIXED = (((34, 9, 21), 1), ((23, 9, 21), 1))
ALL = FIXED + ((tag(12), 1),)
BEFORE = {7, 8, 843}
AFTER = BEFORE | {12}


class DepartureCredit(unittest.IsolatedAsyncioTestCase):
    asyncSetUp = sessions.WipeFlow.asyncSetUp
    frame = sessions.WipeFlow.frame
    checkpoint = pair(4953), snapshot(FIXED, BEFORE, tick=4953, remaining=48)
    keys = AFTER
    credit = b"CREDIT 4992 3 0 3\n"

    async def run_exit(self, capacity, rows, *, checkpoint=True, yellow=None):
        (self.root / "Data/World/Levels" / LEVEL).mkdir()
        self.args.level = LEVEL
        self.args.story = True
        self.args.frames = 5100
        self.args.players = self.args.capacity = capacity

        async def memory_server(factory, *args, **kwargs):
            self.factory = factory
            sock = Mock()
            sock.getsockname.return_value = ("127.0.0.1", 1234)
            return Mock(wait_closed=AsyncMock(), sockets=[sock])

        def ready(port):
            self.party = [connect(self.factory) for _ in range(capacity)]

        def source(env):
            guest = self.party[-1]
            guest.link.is_closing.return_value = True
            while capacity not in guest.seats.held:
                yield None
            resumed = connect(self.factory, token=guest.token)
            self.assertEqual(resumed.slot, capacity)
            self.assertNotEqual(resumed.lease, guest.lease)
            resumed.data_received(b"CREDITS\n")
            if checkpoint:
                (self.box / "checkpoint.txt").write_bytes(self.checkpoint[0])
                (self.box / "checkpoint-state.bin").write_bytes(self.checkpoint[1])
            active = (1 << capacity) - 1
            owners = tuple(range(1, capacity + 1)) + (0,) * (4 - capacity)
            fixed = (12, 30, 110, 17)
            block = hp.HealthBlock(active, active, int(env["OSO_HEALTH_EPOCH"]), fixed,
                                   tuple((i, *fixed) if i else (0,) * 5 for i in owners))
            entry = fixture(b"OSP2", keys=self.keys, level=HUB, tick=4992)
            self.transfer = seal(b"OSP3" + entry[4:-4] + hp.encode(block))
            (self.box / "checkpoint-state.exit").write_bytes(self.transfer)
            if rows:
                self.ledger = fixture(b"OSL2", rows, tick=4992, remaining=47)
                self.assertTrue(cp.ledger_items(self.ledger, LEVEL, 4992))
                cp.require_cage_flags(LEVEL, self.ledger, self.transfer, departure=True)
                (self.box / "collectibles.exit").write_bytes(self.ledger)
            (self.box / "transition.txt").write_bytes(b"4992 Mapmonde\n")
            credit = self.credit if yellow is None else b"CREDIT 4992 2 0 %d\n" % yellow
            with (self.box / "world.txt").open("ab") as out:
                out.write(credit + b"OWNERS 4992 %d %d %d %d\n" % owners)
            self.frame(4992)
            while resumed.world_tick < 4992:
                yield None
            self.assertIn(credit, b"".join(c.args[0] for c in resumed.link.write.call_args_list))

        def destination(env):
            self.assertEqual((self.box / "checkpoint-state.entry").read_bytes(), self.transfer)
            self.frame(4993)
            while self.party[0].world_tick < 4993:
                yield None

        def launch(command, *, env, **kwargs):
            step = (source, destination)[len(self.launches)]
            self.launches.append(env)
            return sessions.Process(step(env))

        self.args.on_ready = ready
        with patch.object(host, "ROOT", self.root), patch.object(host.subprocess, "Popen", launch), \
                patch.object(asyncio.get_running_loop(), "create_server", memory_server):
            await asyncio.wait_for(host.session(self.box, self.args, self.closed), 6)

    async def test_post_checkpoint_drop_cannot_disappear_at_exit(self):
        with self.assertRaisesRegex(ValueError, "yellow"):
            await self.run_exit(4, FIXED)
        self.assertEqual(len(self.launches), 1)
        self.assertEqual((self.box / "collectibles.exit").read_bytes(), self.ledger)
        self.assertEqual((self.box / "checkpoint-state.exit").read_bytes(), self.transfer)
        self.assertEqual(Progress.for_campaign(self.save, 1).candidate(LEVEL, 4992)[1:3],
                         self.checkpoint)
        self.assertEqual(host.recovery_report(self.save)["level"], LEVEL)

    async def test_missing_ledger_before_first_checkpoint(self):
        with self.assertRaisesRegex(ValueError, "yellow"):
            await self.run_exit(2, None, checkpoint=False)
        self.assertEqual(len(self.launches), 1)
        self.assertEqual((self.box / "checkpoint-state.exit").read_bytes(), self.transfer)

    async def test_complete_departure_commits_drop_once(self):
        await self.run_exit(3, ALL)
        game = host.Campaign(self.save, (LEVEL, HUB), LEVEL, dedicated=True)
        self.assertEqual(game.level, HUB)
        saved = cp.read_ledger(self.save, game.campaign_id, LEVEL)
        self.assertEqual(saved, self.ledger)
        self.assertEqual(cp.weighted_items(saved), set(ALL))
        checks = cp.Checkpoints(self.box, HUB, campaign_path=self.save, campaign_id=game.campaign_id)
        checks.outgoing.write_bytes(fixture(b"OSP2", keys=self.keys, level=LEVEL, tick=5000))
        checks.change_map(LEVEL, 5000)
        self.assertEqual(checks.revisit.read_bytes(), saved)

    async def test_exit_may_include_a_later_script_grant(self):
        await self.run_exit(4, ALL, yellow=2)
        self.assertEqual(host.recovery_report(self.save)["level"], HUB)


class BoundaryWeights(unittest.TestCase):
    def test_two_bundles_share_a_cage_but_each_contributes_five_units(self):
        with tempfile.TemporaryDirectory() as work:
            checks = cp.Checkpoints(Path(work), "Morb_10")
            keys = {913, *range(671, 681)}
            checks.outgoing.write_bytes(fixture(b"OSP2", keys=keys, level=HUB))
            both = ((tag(671), 5), (tag(676), 5))
            for rows in (both[:1], both[1:]):
                checks.departure.write_bytes(fixture(b"OSL2", rows, level=checks.level, remaining=40))
                with self.assertRaisesRegex(ValueError, "yellow"):
                    checks.change_map(HUB, 90, last_yellow=(90, 10))
            complete = fixture(b"OSL2", both, level=checks.level, remaining=40)
            checks.departure.write_bytes(complete)
            checks.change_map(HUB, 90, last_yellow=(90, 10))
            checks.commit_departure()
            self.assertEqual(checks.ledgers["morb_10"], complete)

    def test_previous_frame_or_uncredited_rescue_is_not_a_drop(self):
        with tempfile.TemporaryDirectory() as work:
            for observed in ((89, 5), (90, -1), (90, 0), None):
                checks = cp.Checkpoints(Path(work), LEVEL)
                transfer = fixture(b"OSP2", keys={843}, level=HUB)
                checks.outgoing.write_bytes(transfer)
                self.assertEqual(checks.change_map(HUB, 90, last_yellow=observed), transfer)
                self.assertIsNone(checks.staged)
