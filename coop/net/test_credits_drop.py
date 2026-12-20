"""Offline Story supervisor, real relay polls, in-memory transports and synthetic exits."""
import asyncio
import os
from unittest import IsolatedAsyncioTestCase
from unittest.mock import AsyncMock, Mock, patch

from . import health_transfer, host, test_wipe_session, wipe
from .test_completion import LEVELS, open_route, transfer
from .test_progress import world_snapshot
from .test_transfer_reservations import connect
from .test_wipe import EMPTY, LIVE


NOTICE = b"COMPLETE 35 Staff_10 1\n"


def wire(peer):
    return b"".join(call.args[0] for call in peer.link.write.call_args_list
                    if not call.args[0].startswith(b"TOKEN "))


class CreditsDrop(IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        await test_wipe_session.WipeFlow.asyncSetUp(self)
        for level in LEVELS:
            (self.root / "Data/World/Levels" / level).mkdir()
        self.args.rules.write_bytes(b"# CREDITS End_10 1 Staff_10\n"
                                    b"End_10 17 4 5 0 1 4 SCENE_TO_EXIT 1 Staff_10\n")
        self.args.story = self.args.persistent = True
        self.args.frames = None
        self.args.players = 2
        self.args.on_ready = self.ready
        self.banner = None
        transfer(self.root, open_route(self.save), 10, "End_10", 0)

    def ready(self, port):
        self.players = [connect(self.factory), connect(self.factory)]
        self.route = self.players[0].baseline.route

    def drop_all(self):
        for peer in self.players:
            peer.link.is_closing.return_value = True
            peer.connection_lost(None)
        while self.players[0].peers or (self.box / "paused.txt").read_bytes() != b"1\n":
            yield None
        self.assertEqual((self.box / "drivers.txt").read_bytes(), b"0 1 2 0 0 0 0 0 0\n")

    def frame(self, tick, *, partial=False):
        with (self.box / "world-ring/0.txt").open("ab") as out:
            out.write(b"OWNERS %d 1 2 0 0\nLIFE %d 0 0\n" % (tick, tick))
            out.write(b"STATE %d 1 2 3 1 4 5 6\n" % tick)
            if not partial:
                out.write(b"WORLD %d 4 5 0 0\n" % tick)
        if not partial:
            (self.box / "world.txt").write_bytes(b"ring\n")

    def depart(self, env):
        self.assertEqual(env["OSO_EXPECT_MAP"], "End_10")
        self.assertEqual(env["OSO_TICK_BASE"], "10")
        rows = ((1, *LIVE.fixed), (2, *LIVE.fixed), EMPTY, EMPTY)
        block = LIVE._replace(epoch=int(env["OSO_HEALTH_EPOCH"]), presence=3, continuation=3, rows=rows)
        old = world_snapshot("Staff_10", 24, player=True)
        self.entry = wipe.seal(b"OSP3" + old[4:-4] + health_transfer.encode(block))
        (self.box / "checkpoint-state.exit").write_bytes(self.entry)
        (self.box / "transition.txt").write_bytes(b"24 Staff_10\n")
        (self.box / "transition-entry.txt").write_bytes(b"24 1 2 3\n")
        (self.box / "exit-proof.txt").write_bytes(b"24 End_10 Staff_10 1\n")
        self.frame(24)
        while self.route.last_world != 24:
            yield None
        yield from self.drop_all()

    def arrive(self, env):
        self.assertEqual(env["OSO_CREDITS_ENTRY"], "24 End_10 Staff_10 1 1")
        self.assertEqual((self.box / "checkpoint-state.entry").read_bytes(), self.entry)
        self.check_save("End_10", host.StoryEnding(10))
        self.players = [connect(self.factory, token=p.token) for p in self.players]
        for p in self.players:
            self.assertNotIn(b"LEVEL ", wire(p))  # No replay from End_10 during loading.
        while (self.box / "paused.txt").read_bytes() != b"0\n":
            yield None
        self.frame(25)
        while self.route.last_world != 25:
            yield None
        self.check_save("Staff_10", host.StoryEnding(10, 24))
        for p in self.players:
            self.assertIn(b"ACTIVE 25 3\n", wire(p))
        yield from self.drop_all()

    def check_save(self, level, ending):
        report = host.recovery_report(self.save)
        self.assertEqual((report["level"], report["completed"]), (level, False))
        cold = open_route(self.save)
        self.assertEqual(cold.ending, ending)
        if ending.credits:
            self.assertEqual(cold.credits, (24, "End_10", "Staff_10", 1, 1))
            self.assertEqual(host.Progress.for_campaign(self.save, 3).entry_data(level), self.entry)

    async def play(self, *steps):
        steps = iter(steps)
        async def memory(factory, *args, **kwargs):
            self.factory = factory
            sock = Mock()
            sock.getsockname.return_value = ("127.0.0.1", 1234)
            return Mock(sockets=[sock], wait_closed=AsyncMock())

        def fake_child(command, *, env, **kwargs):
            step = next(steps)
            self.launches.append(env)
            return test_wipe_session.Process(step(env))

        sleep = asyncio.sleep

        async def presentation(delay):
            if delay != 6:
                return await sleep(delay)
            proof = host.recovery_report(self.save)["completion"]
            self.assertEqual((proof["departure"], proof["credits"], proof["tick"]), (10, 24, 35))
            if self.banner:
                await self.banner(sleep)

        with patch.object(host, "ROOT", self.root), patch.object(host.subprocess, "Popen", fake_child), \
                patch.object(asyncio.get_running_loop(), "create_server", memory), \
                patch.object(asyncio, "sleep", presentation), patch.dict(os.environ, OSO_INPUT_AUDIT=""):
            return await asyncio.wait_for(host.session(self.box, self.args, self.closed), 5)

    def markers(self):
        for name in ("credits-dismissed.txt", "campaign-complete.txt"):
            (self.box / name).write_bytes(b"35 Staff_10 1\n")

    async def test_unpaired_arrival_stop_replays_end(self):
        def partial(env):
            self.frame(25, partial=True)
            self.closed.set()
        await self.play(self.depart, partial)
        self.check_save("End_10", host.StoryEnding(10))

    async def test_churn_without_dismissal_keeps_earned_staff(self):
        await self.play(self.depart, self.arrive)
        self.check_save("Staff_10", host.StoryEnding(10, 24))

    async def test_paired_arrival_stop_then_cold_dismissal(self):
        def arrive(env):
            self.frame(25)
            self.closed.set()

        def cold(env):
            self.assertEqual(env["OSO_CREDITS_ENTRY"], "24 End_10 Staff_10 1 1")
            self.assertEqual((self.box / "checkpoint-state.entry").read_bytes(), self.entry)
            self.frame(35)
            self.markers()
            self.closed.set()

        await self.play(self.depart, arrive)
        self.check_save("Staff_10", host.StoryEnding(10, 24))
        self.box = self.root / "cold"
        self.box.mkdir()
        self.closed.clear()
        await self.play(cold)
        self.assertTrue(host.recovery_report(self.save)["completed"])

    async def test_stop_with_unpaired_dismissal_cannot_award(self):
        def torn(env):
            yield from self.arrive(env)
            self.frame(35, partial=True)
            self.markers()
            self.closed.set()
        await self.play(self.depart, torn)
        self.check_save("Staff_10", host.StoryEnding(10, 24))

    def terminal(self, env):
        yield from self.arrive(env)
        # A buffered final publication from the departing audience.
        self.frame(35)
        self.markers()

    async def test_stop_with_only_one_marker_keeps_staff(self):
        def incomplete(env):
            yield from self.terminal(env)
            (self.box / "credits-dismissed.txt").unlink()
            self.closed.set()
        await self.play(self.depart, incomplete)
        self.check_save("Staff_10", host.StoryEnding(10, 24))

    async def test_stop_with_conflicting_transition_does_not_award(self):
        def conflict(env):
            yield from self.terminal(env)
            (self.box / "transition.txt").write_bytes(b"35 End_10\n")
            self.closed.set()
        await self.play(self.depart, conflict)
        self.check_save("Staff_10", host.StoryEnding(10, 24))

    async def test_stop_after_dismissal_before_last_poll(self):
        def stop(env):
            yield from self.terminal(env)
            self.closed.set()
        await self.play(self.depart, stop)
        self.assertTrue(host.recovery_report(self.save)["completed"])

    async def test_stop_during_final_drain(self):
        drain = host.drain_world

        async def stop(*args, **kwargs):
            tick = await drain(*args, **kwargs)
            if tick == 35:
                self.closed.set()
            return tick
        with patch.object(host, "drain_world", stop):
            await self.play(self.depart, self.terminal)
        self.assertTrue(host.recovery_report(self.save)["completed"])

    def resume(self):
        self.returning = []
        for old in self.players:
            p = self.factory()
            link = Mock()
            link.is_closing.return_value = link.can_write_eof.return_value = False
            link.get_write_buffer_size.return_value = 0
            p.connection_made(link)
            p.data_received(b"RESUME " + old.token + b"\n")
            self.assertEqual(p.slot, old.slot)
            self.assertNotEqual(p.lease.generation, old.lease.generation)
            self.returning.append(p)

    async def subscribe(self, sleep):
        # Native ordering: COMPLETE can arrive a relay poll before BASELINE;
        # the initial neutral heartbeat follows the subscriptions.
        prefix = b"ROSTER\nGENERATIONS\nSCENES\nMOVIES\nPAUSE\nCOMPLETE\n"
        tail = b"SAVED\nACTIVE\nDETAILS\nWREF\nTIMED\nBASELINE\n"
        first, second = self.returning
        first.data_received(prefix)
        second.data_received(prefix + tail)
        await sleep(.05)
        first.data_received(tail)
        await sleep(.05)
        for p in self.returning:
            p.data_received(b"INPUTT 1 0 0\n")
        await sleep(.05)
        for p in self.returning:
            rows = wire(p)
            self.assertEqual(rows.count(NOTICE), 1, rows)
            self.assertIn(b"LEVEL 25 Staff_10 1 2 3\n", rows)
            self.assertIn(b"LIFE 35 0 0\n", rows)
            self.assertEqual(rows.count(b"WORLD 35 4 5 0 0\n"), 1, rows)
            self.assertLess(rows.index(b"WORLD 35 "), rows.index(NOTICE), rows)
            self.assertTrue(int(rows.split(b"ACTIVE 35 ")[1].split()[0]) & (1 << (p.slot - 1)), rows)
            self.assertFalse(p.current_frame(35))  # Drained engine cannot take commands.

    async def test_resume_after_dismissal(self):
        async def late(sleep):
            self.resume()
            await self.subscribe(sleep)
        self.banner = late
        self.assertEqual(await self.play(self.depart, self.terminal), "complete")

    async def test_resume_at_last_frame_before_subscriptions(self):
        def race(env):
            yield from self.arrive(env)
            self.resume()
            self.frame(35)
            self.markers()
        self.banner = self.subscribe
        self.assertEqual(await self.play(self.depart, race), "complete")


class GuestNotice(IsolatedAsyncioTestCase):
    asyncSetUp = CreditsDrop.asyncSetUp
    ready = CreditsDrop.ready
    frame = CreditsDrop.frame
    depart = CreditsDrop.depart
    play = CreditsDrop.play
    markers = CreditsDrop.markers
    check_save = CreditsDrop.check_save

    def drop_all(self):
        # Keep both original connections across the End -> Staff handoff.
        return ()

    async def dismissal(self, stop, *, approved=True):
        events = []
        if stop is None:
            async def presentation(sleep):
                for _ in range(50):
                    if NOTICE in wire(self.players[1]):
                        return
                    await sleep(.01)
                self.fail("Normal presentation did not deliver completion")
            self.banner = presentation
        drain = host.drain_world

        async def final_drain(*args, **kwargs):
            tick = await drain(*args, **kwargs)
            if tick == 35 and stop == "during":
                self.closed.set()
            return tick

        def staff(env):
            self.assertEqual(env["OSO_CREDITS_ENTRY"], "24 End_10 Staff_10 1 1")
            p1, p2 = self.players
            self.assertEqual((p1.slot, p2.slot), (1, 2))
            p2.data_received(b"COMPLETE\n")
            self.assertTrue(p2.completion)
            p2.link.can_write_eof.return_value = True
            p2.link.write_eof.side_effect = lambda: events.append("EOF")

            def observe(data):
                if b"WORLD 35 " in data:
                    events.append("WORLD")
                if NOTICE in data:
                    report = host.recovery_report(self.save)
                    events.append(("COMPLETE", report["selected"]))

            p2.link.write.side_effect = observe
            self.frame(25)
            while self.route.last_world != 25:
                yield None
            self.check_save("Staff_10", host.StoryEnding(10, 24))
            self.frame(35)
            if approved:
                self.markers()
            p1.link.is_closing.return_value = True
            p1.connection_lost(None)
            if stop == "before":
                self.closed.set()
            yield 0

        with patch.object(host, "drain_world", final_drain):
            result = await self.play(self.depart, staff)
        rows = wire(self.players[1])
        self.assertIn(b"LEVEL 25 Staff_10 1 2 3\n", rows)
        self.assertIn(b"WORLD 35 ", rows)
        if approved:
            self.assertEqual(result, "complete")
            report = host.recovery_report(self.save)
            self.assertEqual(report["selected"], "complete")
            proof = report["completion"]
            self.assertEqual((proof["departure"], proof["credits"], proof["tick"]), (10, 24, 35))
            self.assertEqual(events, ["WORLD", ("COMPLETE", "complete"), "EOF"])
            self.assertEqual(rows.count(NOTICE), 1)
            self.assertLess(rows.index(b"WORLD 35 "), rows.index(NOTICE))
        else:
            self.check_save("Staff_10", host.StoryEnding(10, 24))
            self.assertEqual(events, ["WORLD", "EOF"])
            self.assertNotIn(NOTICE, rows)

    async def test_p1_connection_only(self):
        await self.dismissal(None)

    async def test_host_stops_before_drain(self):
        await self.dismissal("before")

    async def test_host_stops_during_drain(self):
        await self.dismissal("during")

    async def test_no_native_approval_keeps_staff(self):
        await self.dismissal("during", approved=False)
