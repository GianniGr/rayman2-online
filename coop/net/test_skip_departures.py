"""Real relay polls, in-memory TCP transports, synthetic paired host frames."""
import asyncio
from contextlib import suppress
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from . import server


class SkipDepartures(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.route = Mock(first=1, record=b"LEVEL 1 Ski_10\n")
        ready = asyncio.get_running_loop().create_future()

        async def memory(factory, *args, **kwargs):
            self.factory = factory
            sock = Mock()
            sock.getsockname.return_value = ("127.0.0.1", 1234)
            return Mock(sockets=[sock], wait_closed=AsyncMock())

        with patch.object(asyncio.get_running_loop(), "create_server", memory):
            self.task = asyncio.create_task(server.serve(
                self.root, 0, capacity=4, route=self.route, ready=ready.set_result))
            await asyncio.wait_for(ready, 2)

    async def asyncTearDown(self):
        self.task.cancel()
        with suppress(asyncio.CancelledError):
            await self.task

    def join(self, token=None):
        peer = self.factory()
        link = Mock()
        link.is_closing.return_value = link.can_write_eof.return_value = False
        link.get_write_buffer_size.return_value = 0
        peer.connection_made(link)
        peer.data_received(b"RESUME " + token + b"\n" if token else b"JOIN\n")
        peer.data_received(b"CLAIM\nROSTER\nACTIVE\nSCENES\nVOTES\nTIMED\nBASELINE\n")
        if not token:
            peer.data_received(b"INPUTT 1 0 0\n")
        return peer

    def drop(self, peer, *, leave=False):
        if leave:
            peer.data_received(b"LEAVE\n")
        peer.link.is_closing.return_value = True
        peer.connection_lost(None)

    def row(self, name):
        return (self.root / name).read_text().strip()

    async def wait(self, check):
        for _ in range(150):
            if self.task.done():
                self.task.result()
            if check():
                return
            await asyncio.sleep(.01)
        self.fail("Relay did not reach expected state: " + self.row("skip.txt"))

    async def frame(self, peer, tick, owners="1 2 3 4"):
        with (self.root / "world.txt").open("ab") as out:
            out.write((f"LIFE {tick} 4 0 0 0 0\nSCENE {tick} 1\nOWNERS {tick} {owners}\n"
                       f"STATE {tick} 1 2 3 1 4 5 6\nWORLD {tick} 4 5 0 0\n").encode())
        await self.wait(lambda: peer.world_tick == tick)

    async def status(self, peer, members, voted):
        expected = b"VOTE %d 1 %d %d\n" % (peer.world_tick, members, voted)
        await self.wait(lambda: peer.link.write.call_args.args[0] == expected)

    async def test_three_including_spectator_hold_restore_and_revote(self):
        one, two, three = (self.join() for _ in range(3))
        await self.frame(one, 1)
        one.data_received(b"SKIP 1 1\n")
        await self.status(one, 7, 1)
        self.drop(two)
        await self.status(one, 5, 1)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        back = self.join(two.token)
        back.data_received(b"SKIP 1 1\n")
        three.data_received(b"SKIP 1 1\n")
        await self.status(one, 5, 5)
        approval = "1 1 Ski_10 5 1 2 3 0"
        self.assertEqual(self.row("skip.txt"), approval)
        self.assertEqual(self.row("ski-vote.txt"), approval + " 1 0 3 0")
        back.data_received(b"INPUTT 1 0 0\nSKIP 1 1\n")
        await self.status(one, 7, 0)
        for name in ("skip.txt", "ski-vote.txt"):
            self.assertEqual(self.row(name), server.NO_SKIP)
        await self.frame(one, 2, "1 0 3 0")
        for peer in (one, back, three):
            peer.data_received(b"SKIP 2 1\n")
        await self.status(one, 7, 5)  # No playable frame for the returning lease yet.
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        await self.frame(one, 3)
        await self.status(back, 7, 5)
        back.data_received(b"SKIP 3 1\n")
        await self.status(one, 7, 7)
        self.assertEqual(self.row("ski-vote.txt"), "3 1 Ski_10 7 1 2 3 0 1 4 3 0")

    async def test_four_sparse_voter_and_nonvoter_departures(self):
        one, two, three, four = (self.join() for _ in range(4))
        await self.frame(one, 1)
        for peer in (one, two, three):
            peer.data_received(b"SKIP 1 1\n")
        await self.status(one, 15, 7)
        self.drop(two, leave=True)
        await self.status(one, 13, 5)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        await self.frame(one, 2)
        self.drop(four)
        await self.status(one, 5, 5)
        self.assertEqual(self.row("drivers.txt"), "5 1 0 3 4 1 0 3 0")
        self.assertEqual(self.row("ski-vote.txt"), "2 1 Ski_10 5 1 0 3 4 1 0 3 0")
        self.assertEqual(self.row("skip.txt"), "2 1 Ski_10 5 1 0 3 4")
        self.drop(three)
        await self.status(one, 1, 0)  # Never recycle a previously issued decision.
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        # Two resumes retain their owners; an explicit leaver gets a new owner.
        new, third, fourth = self.join(), self.join(three.token), self.join(four.token)
        for peer in (third, fourth):
            peer.data_received(b"INPUTT 1 0 0\nSKIP 2 1\n")
        await self.status(one, 15, 0)
        await self.frame(one, 3, "1 7 3 4")
        for peer in (one, new, third):
            peer.data_received(b"SKIP 3 1\n")
        await self.status(one, 15, 7)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        fourth.data_received(b"SKIP 3 1\n")
        await self.status(one, 15, 15)
        self.assertEqual(self.row("ski-vote.txt"), "3 1 Ski_10 15 1 7 3 4 1 7 6 5")

    async def test_unanimous_feedback_waits_for_neutral_release_and_marker(self):
        one, two = self.join(), self.join()
        await self.frame(one, 1)
        one.data_received(b"SKIP 1 1\n")
        await self.status(one, 3, 1)
        replace = Path.replace

        def busy(tmp, target):
            if target.name == "input2.txt":
                raise PermissionError
            return replace(tmp, target)

        with patch.object(Path, "replace", busy):
            self.drop(two)
            await self.wait(lambda: two.input_retries)
            self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
            self.assertNotIn(b"VOTE 1 1 1 1\n", [c.args[0] for c in one.link.write.call_args_list])
        await self.status(one, 1, 1)
        self.assertEqual(self.row("drivers.txt"), "1 1 2 0 0 1 0 0 0")
        self.assertEqual(self.row("skip.txt"), "1 1 Ski_10 1 1 2 0 0")

    async def test_last_vote_in_flight_after_p1_leaves_and_then_empty(self):
        one, two = self.join(), self.join()
        await self.frame(two, 1)
        self.drop(one, leave=True)
        two.data_received(b"SKIP 1 1\n")
        await self.status(two, 2, 2)
        self.assertEqual(self.row("ski-vote.txt"), "1 1 Ski_10 2 0 2 0 0 0 2 0 0")
        self.drop(two)
        await self.wait(lambda: self.row("roster.txt") == "0")
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        self.assertEqual(self.row("ski-vote.txt"), server.NO_SKIP)

    async def test_credits_still_require_fresh_consent_after_departure(self):
        self.route.record = b"LEVEL 1 Staff_10\n"
        one, two = self.join(), self.join()
        await self.frame(one, 1)
        one.data_received(b"SKIP 1 1\n")
        await self.status(one, 3, 1)
        self.drop(two)
        await self.status(one, 1, 0)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        await self.frame(one, 2)
        one.data_received(b"SKIP 2 1\n")
        await self.status(one, 1, 1)
        self.assertEqual(self.row("ski-vote.txt"), "2 1 Staff_10 1 1 2 0 0 1 0 0 0")

    async def test_ordinary_rename_retry_rechecks_current_socket(self):
        self.route.record = b"LEVEL 1 Water_10\n"
        await self.check_retry("skip.txt", "1 1 Water_10 3 1 2 0 0", "1 1 Water_10 1 1 2 0 0")

    async def test_proof_retry_rechecks_current_socket(self):
        await self.check_retry("ski-vote.txt", "1 1 Ski_10 3 1 2 0 0 1 2 0 0",
                               "1 1 Ski_10 1 1 2 0 0 1 0 0 0")

    async def check_retry(self, name, stale, fresh):
        one, two = self.join(), self.join()
        await self.frame(one, 1)
        replace = Path.replace
        attempted, installed = [], []

        def busy(tmp, target):
            if target.name == name:
                value = tmp.read_text().strip()
                if not attempted:
                    attempted.append(value)
                    self.drop(two)
                    raise PermissionError
                installed.append(value)
            return replace(tmp, target)

        with patch.object(Path, "replace", busy):
            for peer in (one, two):
                peer.data_received(b"SKIP 1 1\n")
            await self.status(one, 1, 1)
        self.assertEqual(attempted, [stale])
        self.assertNotIn(stale, installed)
        self.assertEqual(installed[-1], fresh)
        self.assertEqual(self.row("skip.txt"), " ".join(fresh.split()[:8]))
        self.assertNotIn(b"VOTE 1 1 3 3\n", [c.args[0] for c in one.link.write.call_args_list])

    async def test_drain_retires_pending_votes_even_if_token_and_map_repeat(self):
        one, two = self.join(), self.join()
        await self.frame(one, 1)
        one.data_received(b"SKIP 1 1\n")
        await self.status(one, 3, 1)
        self.assertEqual(await server.drain_world(self.root, self.task), 1)
        await self.frame(one, 2)
        one.data_received(b"SKIP 1 1\n")
        two.data_received(b"SKIP 2 1\n")
        await self.status(one, 3, 2)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)

    def learn_rows(self, tick, *, movie=b"1 51 1 CAST 1 50,21495810", owners=b"1 2 3 0"):
        return (b"SCENE %d 1\n" % tick, b"OWNERS %d %s\n" % (tick, owners) if owners else b"",
                b"MOVIE %d %s\n" % (tick, movie) if movie else b"",
                b"STATE %d 1 2 3 1 4 5 6\n" % tick, b"WORLD %d 4 5 0 0\n" % tick)

    def learn_append(self, data):
        with (self.root / "world.txt").open("ab") as out:
            out.write(data)

    def learn_wire(self, peer):
        return b"".join(call.args[0] for call in peer.link.write.call_args_list)

    async def learn_open(self, initial=b"1 51 1 CAST 1 50,21495809"):
        self.route.level, self.route.record = "Learn_10", b"LEVEL 1 Learn_10\n"
        self.stream = server._streams[self.task]
        self.one, self.two, self.three = (self.join() for _ in range(3))
        for peer in (self.one, self.two, self.three):
            peer.data_received(b"MOVIES\nCAST1\n")
        self.scene = self.one.seats.skip
        rows = self.learn_rows(1, movie=initial)
        self.learn_append(b"".join(rows))
        await self.wait(lambda: self.one.world_tick == 1)
        if initial:
            self.assertIn(b"".join(rows[2:]), self.learn_wire(self.one))
        self.one.data_received(b"SKIP 1 1\n")
        await self.status(self.one, 7, 1)

    async def learn_split(self, after_state, *, change=None, unanimous=False, **options):
        rows = self.learn_rows(2, **options)
        cut = 4 if after_state else 3
        # Leave an incomplete line: the next read must start at its first byte.
        prefix = b"".join(rows[:cut])
        tail = b"".join(rows[cut:])
        offset = self.stream.offset + len(prefix)
        self.learn_append(prefix + tail[:3])
        await self.wait(lambda: self.stream.offset == offset)
        self.assertEqual(self.one.world_tick, 1)
        self.drop(self.three)
        await self.wait(lambda: self.row("roster.txt") == "3")
        self.assertEqual(self.scene.votes, {(1, 1), (2, 2)} if unanimous else {(1, 1)})
        if change:
            await change()
        self.learn_append(tail[3:])
        await self.wait(lambda: self.one.world_tick == 2)
        for peer in (self.one, self.two):
            frames = [r for r in self.learn_wire(peer).splitlines(True)
                      if r.startswith((b"MOVIE 2 ", b"STATE 2 ", b"WORLD 2 "))]
            self.assertEqual(frames, list(rows[3:]))
        self.assertIsNone(self.scene.movie)
        if not unanimous:
            self.assertEqual(self.row("skip.txt"), server.NO_SKIP)

    async def learn_finish(self, tick):
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (1, (51, 1), {(1, 1)}))
        self.two.data_received(b"SKIP %d 1\n" % tick)
        await self.status(self.one, 3, 3)
        marker = f"{tick} 1 Learn_10 3 1 2 3 0"
        self.assertEqual(self.row("skip.txt"), marker)
        self.assertEqual(self.row("ski-vote.txt"), marker + " 1 2 0 0")
        rows = self.learn_rows(tick + 1)
        self.learn_append(b"".join(rows))
        await self.wait(lambda: self.one.world_tick == tick + 1)
        self.assertIn(b"".join(rows[2:]), self.learn_wire(self.one))
        self.assertEqual(self.row("skip.txt"), marker)

    async def test_learn_partial_state(self):
        await self.learn_open()
        await self.learn_split(False)
        await self.learn_finish(2)

    async def test_learn_partial_world(self):
        await self.learn_open()
        await self.learn_split(True)
        await self.learn_finish(2)

    async def learn_budget(self, after_state):
        await self.learn_open()
        # 12 complete frames + 4 rows of tick 14. Force the departure between
        # actual poll calls, with the entire suffix already readable on disk.
        rows = self.learn_rows(14)
        prefix = b"".join(b"".join(self.learn_rows(n)) for n in range(2, 14))
        if not after_state:
            prefix += b"LIFE 14 4 0 0 0 0\n"
        start = self.stream.offset
        boundary = start + len(prefix + b"".join(rows[:4 if after_state else 3]))
        poll = self.stream.poll
        offsets = []

        def split():
            yield from poll()
            if self.stream.offset > start and not offsets:
                offsets.append(self.stream.offset)
                self.drop(self.three)

        with patch.object(self.stream, "poll", split):
            self.learn_append(prefix + b"".join(rows))
            await self.wait(lambda: self.one.world_tick == 14)
        self.assertEqual(offsets, [boundary])
        self.assertNotIn(b"MOVIE 14 ", self.learn_wire(self.one))
        self.assertIn(b"".join(rows[3:]), self.learn_wire(self.one))
        self.assertIsNone(self.scene.movie)
        await self.learn_finish(14)

    async def test_learn_budget_after_movie(self):
        await self.learn_budget(False)

    async def test_learn_budget_after_state(self):
        await self.learn_budget(True)

    async def test_learn_unanimous_during_partial_world(self):
        await self.learn_open()
        self.two.data_received(b"SKIP 1 1\n")
        await self.status(self.two, 7, 3)
        await self.learn_split(True, unanimous=True)
        # Departure alone completed the earlier paired ballot. Closing the open
        # frame must neither revoke it nor issue a second decision at tick 2.
        marker = "1 1 Learn_10 3 1 2 3 0"
        self.assertEqual(self.row("skip.txt"), marker)
        self.assertEqual(self.row("ski-vote.txt"), marker + " 1 2 0 0")
        self.assertTrue(self.scene.issued)
        self.drop(self.two)
        await self.status(self.one, 1, 0)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)

    def learn_reset(self):
        self.assertEqual((self.scene.first, self.scene.votes), (2, set()))
        self.one.data_received(b"SKIP 1 1\n")
        self.two.data_received(b"SKIP 2 1\n")
        self.assertEqual(self.scene.votes, {(2, 2)})
        self.assertEqual(self.scene.marker(self.one.peers, self.one.seats, self.route), server.NO_SKIP)
        self.assertIsNone(self.scene.bound_vote())

    async def test_learn_changed_start(self):
        await self.learn_open()
        await self.learn_split(False, movie=b"1 51 2")
        self.learn_reset()

    async def test_learn_changed_actor(self):
        await self.learn_open()
        await self.learn_split(True, movie=b"1 57 1")
        self.learn_reset()

    async def test_learn_waypoint_to_guide_same_token(self):
        await self.learn_open()
        await self.learn_split(True, movie=None)
        self.learn_reset()
        self.assertIsNone(self.scene.learn_movie)

    async def test_learn_guide_to_waypoint_same_token(self):
        await self.learn_open(initial=None)
        await self.learn_split(False)
        self.learn_reset()

    async def test_learn_invalid_cast(self):
        await self.learn_open()
        await self.learn_split(False, movie=b"1 51 1 CAST 1 50,65536")
        self.learn_reset()

    async def test_learn_wrong_token(self):
        await self.learn_open()
        await self.learn_split(True, movie=b"2 51 2")
        self.learn_reset()

    async def test_learn_wrong_surviving_owner(self):
        await self.learn_open()
        await self.learn_split(True, owners=b"9 2 3 0")
        self.learn_reset()
        self.assertIsNone(self.scene.learn_movie)

    async def test_learn_missing_owners(self):
        await self.learn_open()
        await self.learn_split(False, owners=None)
        self.learn_reset()

    async def test_learn_level_change(self):
        await self.learn_open()

        async def change():
            self.route.level, self.route.record = "Water_10", b"LEVEL 1 Water_10\n"

        await self.learn_split(True, change=change)
        self.learn_reset()
        self.assertIsNone(self.scene.learn_movie)

    async def test_learn_ready_resume_between_reads(self):
        await self.learn_open()

        async def change():
            self.back = self.join(self.three.token)
            self.back.data_received(b"MOVIES\nCAST1\nINPUTT 1 0 0\n")
            await self.wait(lambda: self.row("roster.txt") == "7")
            self.assertNotEqual(self.three.lease.generation, self.back.lease.generation)

        await self.learn_split(False, change=change)
        self.learn_reset()
        self.assertIsNone(self.scene.learn_movie)
        self.assertNotIn(b"MOVIE 2 ", self.learn_wire(self.back))

    async def test_learn_replay_cannot_recover_suppressed_movie(self):
        await self.learn_open()
        await self.learn_split(True)
        # A cached pre-departure MOVIE can still be in the baseline's raw rows.
        # Exercise replay on a socket subscribing to MOVIES before BASELINE.
        back = self.factory()
        link = Mock()
        link.is_closing.return_value = link.can_write_eof.return_value = False
        link.get_write_buffer_size.return_value = 0
        back.connection_made(link)
        back.data_received(b"RESUME " + self.three.token + b"\n")
        back.data_received(b"SCENES\nMOVIES\nCAST1\nTIMED\nINPUTT 1 0 0\nBASELINE\n")
        self.assertIn(b"".join(self.learn_rows(2)[3:]), self.learn_wire(back))
        self.assertNotIn(b"MOVIE ", self.learn_wire(back))
        self.assertEqual(self.scene.votes, set())

    async def test_learn_split_before_movie_never_joins_companions(self):
        await self.learn_open()
        rows = self.learn_rows(2)
        self.learn_append(b"".join(rows[:2]))
        await self.wait(lambda: b"OWNERS" in self.stream.extras)
        self.drop(self.three)
        await self.wait(lambda: self.row("roster.txt") == "3")
        self.learn_append(b"".join(rows[2:]))
        await self.wait(lambda: self.one.world_tick == 2)
        self.assertNotIn(b"MOVIE 2 ", self.learn_wire(self.one))
        self.learn_reset()

    async def test_learn_restarted_engine_same_level(self):
        await self.learn_open()

        async def change():
            self.stream.base = 1

        await self.learn_split(False, change=change)
        self.learn_reset()
        self.assertIsNone(self.scene.learn_movie)

    async def ballot_part(self, movie, cut):
        rows = self.learn_rows(2, movie=movie)
        prefix, suffix = b"".join(rows[:cut]), b"".join(rows[cut:])
        boundary = self.stream.offset + len(prefix)
        self.learn_append(prefix + suffix[:3])
        await self.wait(lambda: self.stream.offset == boundary)
        self.assertEqual(self.one.world_tick, 1)
        return suffix[3:]

    async def ballot_end(self, suffix, *viewers):
        self.learn_append(suffix)
        await self.wait(lambda: self.one.world_tick == 2)
        for peer in viewers:
            wire = self.learn_wire(peer)
            self.assertIn(b"".join(self.learn_rows(2)[3:]), wire)
            self.assertEqual([row for row in wire.splitlines() if row.startswith(b"MOVIE 2 ")], [])
        self.assertIsNone(self.scene.movie)
        self.assertIsNone(self.stream.ballot_frame)

    async def ballot_rescue(self, actor, cut, leave):
        movie = b"1 %d 1" % actor
        await self.learn_open(movie)
        suffix = await self.ballot_part(movie, cut)
        self.drop(self.three, leave=leave)
        await self.wait(lambda: self.row("roster.txt") == "3")
        self.assertEqual(self.scene.votes, {(1, 1)})
        await self.ballot_end(suffix, self.one, self.two)
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (1, (actor, 1), {(1, 1)}))
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        # A later poll of this same dialogue needs a matching socket proof.
        self.two.data_received(b"SKIP 2 1\n")
        await self.status(self.one, 3, 3)
        owners = b"1 2 0 0" if leave else b"1 2 3 0"
        marker = "2 1 Learn_10 3 " + owners.decode()
        self.assertEqual(self.row("skip.txt"), marker)
        self.assertEqual(self.row("ski-vote.txt"), marker + " 1 2 0 0")
        rows = self.learn_rows(3, movie=movie, owners=owners)
        self.learn_append(b"".join(rows))
        await self.wait(lambda: self.one.world_tick == 3)
        for peer in (self.one, self.two):
            self.assertIn(b"".join(rows[2:]), self.learn_wire(peer))
        self.assertEqual(self.row("skip.txt"), marker)
        self.assertEqual(self.row("ski-vote.txt"), marker + " 1 2 0 0")

    async def test_ballot_57_after_movie_leave(self):
        await self.ballot_rescue(57, 3, True)

    async def test_ballot_57_after_state_hold(self):
        await self.ballot_rescue(57, 4, False)

    async def test_ballot_67_after_movie_hold(self):
        await self.ballot_rescue(67, 3, False)

    async def test_ballot_67_after_state_leave(self):
        await self.ballot_rescue(67, 4, True)

    async def ballot_budget(self, actor, cut):
        movie = b"1 %d 1" % actor
        await self.learn_open(movie)
        rows = self.learn_rows(14, movie=movie)
        prefix = b"".join(b"".join(self.learn_rows(n, movie=movie)) for n in range(2, 14))
        if cut == 3:
            prefix += b"LIFE 14 4 0 0 0 0\n"
        start = self.stream.offset
        poll = self.stream.poll
        stops = []

        def split():
            yield from poll()
            if self.stream.offset > start and not stops:
                stops.append(self.stream.offset)
                self.drop(self.three, leave=True)

        with patch.object(self.stream, "poll", split):
            self.learn_append(prefix + b"".join(rows))
            await self.wait(lambda: self.one.world_tick == 14)
        self.assertEqual(stops, [start + len(prefix + b"".join(rows[:cut]))])
        for peer in (self.one, self.two):
            self.assertNotIn(b"MOVIE 14 ", self.learn_wire(peer))
            self.assertIn(b"".join(rows[3:]), self.learn_wire(peer))
        self.assertIsNone(self.scene.movie)
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (1, (actor, 1), {(1, 1)}))

    async def test_ballot_57_budget_after_movie(self):
        await self.ballot_budget(57, 3)

    async def test_ballot_67_budget_after_state(self):
        await self.ballot_budget(67, 4)

    async def test_ballot_57_guide_cannot_vote_for_rescue(self):
        await self.learn_open(initial=None)
        await self.learn_split(False, movie=b"1 57 2")
        self.learn_reset()
        self.assertEqual(self.scene.learn_movie, (57, 2))

    async def test_ballot_67_guide_cannot_vote_for_rescue(self):
        await self.learn_open(initial=None)
        await self.learn_split(True, movie=b"1 67 2")
        self.learn_reset()
        self.assertEqual(self.scene.learn_movie, (67, 2))

    async def test_ballot_57_to_67_same_token(self):
        await self.learn_open(b"1 57 1")
        await self.learn_split(True, movie=b"1 67 1")
        self.learn_reset()
        self.assertEqual(self.scene.learn_movie, (67, 1))

    async def test_ballot_67_new_start(self):
        await self.learn_open(b"1 67 1")
        await self.learn_split(False, movie=b"1 67 2")
        self.learn_reset()
        self.assertEqual(self.scene.learn_movie, (67, 2))

    async def test_ballot_67_wrong_survivor(self):
        await self.learn_open(b"1 67 1")
        await self.learn_split(True, movie=b"1 67 1", owners=b"1 9 3 0")
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (2, None, set()))

    async def test_ballot_57_departure_completes_prior_pair_once(self):
        await self.learn_open(b"1 57 1")
        self.two.data_received(b"SKIP 1 1\n")
        await self.status(self.one, 7, 3)
        await self.learn_split(True, movie=b"1 57 1", unanimous=True)
        marker = "1 1 Learn_10 3 1 2 3 0"
        self.assertEqual(self.row("skip.txt"), marker)
        self.assertEqual(self.row("ski-vote.txt"), marker + " 1 2 0 0")
        self.assertTrue(self.scene.issued)
        self.drop(self.two, leave=True)
        await self.status(self.one, 1, 0)
        self.assertEqual(self.row("ski-vote.txt"), server.NO_SKIP)

    async def test_ballot_67_replacement_needs_new_owner_and_votes(self):
        movie = b"1 67 1"
        await self.learn_open(movie)
        suffix = await self.ballot_part(movie, 3)
        self.drop(self.three, leave=True)
        await self.wait(lambda: self.row("roster.txt") == "3")
        fresh = self.join()
        fresh.data_received(b"MOVIES\nCAST1\n")
        await self.wait(lambda: self.row("roster.txt") == "7")
        self.assertEqual((fresh.slot, fresh.lease.generation), (3, 4))
        await self.ballot_end(suffix, self.one, self.two, fresh)
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (2, None, set()))
        self.one.data_received(b"SKIP 1 1\n")
        fresh.data_received(b"SKIP 2 1\n")
        self.assertFalse(self.scene.votes)
        self.learn_append(b"".join(self.learn_rows(3, movie=movie, owners=b"1 2 4 0")))
        await self.wait(lambda: fresh.world_tick == 3)
        for peer in (fresh, self.two):
            peer.data_received(b"SKIP 3 1\n")
        await self.status(self.one, 7, 6)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        self.one.data_received(b"SKIP 3 1\n")
        await self.status(fresh, 7, 7)
        self.assertEqual(self.row("ski-vote.txt"), "3 1 Learn_10 7 1 2 4 0 1 2 4 0")

    async def test_ballot_57_resume_after_state_rejects_cached_movie(self):
        movie = b"1 57 1"
        await self.learn_open(movie)
        suffix = await self.ballot_part(movie, 4)
        self.drop(self.three)
        await self.wait(lambda: self.row("roster.txt") == "3")
        back = self.join(self.three.token)
        back.data_received(b"MOVIES\nCAST1\nINPUTT 1 0 0\n")
        await self.wait(lambda: self.row("roster.txt") == "7")
        self.assertEqual(self.one.seats.identities[2], 3)
        self.assertEqual(back.lease.generation, 4)
        await self.ballot_end(suffix, self.one, self.two, back)
        self.assertEqual((self.scene.learn_movie, self.scene.votes), (None, set()))
        self.learn_reset()

    async def test_ballot_ready_join_then_leave_before_next_poll(self):
        movie = b"1 57 1"
        await self.learn_open(movie)
        suffix = await self.ballot_part(movie, 4)
        fourth = self.join()
        self.assertEqual(self.one.seats.snapshot().ready, 15)
        self.drop(fourth, leave=True)
        await self.wait(lambda: 4 not in self.one.peers)
        await self.ballot_end(suffix, self.one, self.two, self.three)
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (2, None, set()))

    async def test_ballot_51_ready_resume_then_leave_before_poll(self):
        await self.learn_open()

        async def change():
            back = self.join(self.three.token)
            back.data_received(b"MOVIES\nCAST1\nINPUTT 1 0 0\n")
            self.assertEqual(self.one.seats.snapshot().ready, 7)
            self.assertEqual(back.lease.generation, 4)
            self.drop(back, leave=True)
            await self.wait(lambda: 3 not in self.one.peers)

        await self.learn_split(False, change=change)
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (2, None, set()))

    async def test_ballot_67_resume_waits_for_first_input(self):
        movie = b"1 67 1"
        await self.learn_open(movie)
        suffix = await self.ballot_part(movie, 4)
        self.drop(self.three)
        await self.wait(lambda: self.row("roster.txt") == "3")
        back = self.join(self.three.token)
        back.data_received(b"MOVIES\nCAST1\n")
        await self.ballot_end(suffix, self.one, self.two, back)
        self.assertEqual((self.scene.learn_movie, self.scene.votes), ((67, 1), {(1, 1)}))
        self.two.data_received(b"SKIP 2 1\n")
        await self.status(self.one, 3, 3)
        self.assertEqual(self.row("ski-vote.txt"), "2 1 Learn_10 3 1 2 3 0 1 2 0 0")
        back.data_received(b"INPUTT 1 0 0\nSKIP 2 1\n")
        await self.status(self.one, 7, 0)
        self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
        self.assertEqual(self.row("ski-vote.txt"), server.NO_SKIP)

    async def test_ballot_57_departing_voter_sparse_survivors(self):
        movie = b"1 57 1"
        await self.learn_open(movie)
        self.two.data_received(b"SKIP 1 1\n")
        await self.status(self.one, 7, 3)
        suffix = await self.ballot_part(movie, 3)
        self.drop(self.two, leave=True)
        await self.wait(lambda: self.row("roster.txt") == "5")
        await self.ballot_end(suffix, self.one, self.three)
        self.assertEqual(self.scene.votes, {(1, 1)})
        self.three.data_received(b"SKIP 2 1\n")
        await self.status(self.one, 5, 5)
        self.assertEqual(self.row("ski-vote.txt"), "2 1 Learn_10 5 1 0 3 0 1 0 3 0")

    async def test_ballot_ready_join_then_smaller_audience(self):
        movie = b"1 67 1"
        await self.learn_open(movie)
        suffix = await self.ballot_part(movie, 3)
        fourth = self.join()
        await self.wait(lambda: self.row("roster.txt") == "15")
        self.drop(self.three, leave=True)
        self.drop(fourth, leave=True)
        await self.wait(lambda: self.row("roster.txt") == "3")
        await self.ballot_end(suffix, self.one, self.two)
        self.assertEqual((self.scene.first, self.scene.learn_movie, self.scene.votes),
                         (2, None, set()))

    async def ballot_control(self, level, movie, proof, ending=False):
        self.route.level, self.route.record = level, f"LEVEL 1 {level}\n".encode()
        self.stream = server._streams[self.task]
        self.one, self.two, self.three = (self.join() for _ in range(3))
        self.scene = self.one.seats.skip
        for peer in (self.one, self.two, self.three):
            peer.data_received(b"MOVIES\nCAST1\nJANO1\n")
        self.learn_append(b"".join(self.learn_rows(1, movie=movie)))
        await self.wait(lambda: self.one.world_tick == 1)
        self.assertIn(b"MOVIE 1 " + movie + b"\n", self.learn_wire(self.one))
        self.one.data_received(b"SKIP 1 1\n")
        await self.status(self.one, 7, 1)
        suffix = await self.ballot_part(movie, 4)
        self.drop(self.three, leave=True)
        await self.wait(lambda: self.row("roster.txt") == "3")
        await self.ballot_end(suffix, self.one, self.two)
        self.assertIsNone(self.scene.learn_movie)
        self.assertEqual(self.scene.votes, set() if ending else {(1, 1)})
        self.two.data_received(b"SKIP 2 1\n")
        if ending:
            await self.status(self.one, 3, 2)
            self.assertEqual(self.row("skip.txt"), server.NO_SKIP)
            self.one.data_received(b"SKIP 2 1\n")
        await self.status(self.one, 3, 3)
        marker = f"2 1 {level} 3 1 2 0 0"
        self.assertEqual(self.row("skip.txt"), marker)
        if proof:
            self.assertEqual(self.row("ski-vote.txt"), marker + " 1 2 0 0")
        else:
            self.assertIsNone(self.scene.bound_vote())
            self.assertFalse((self.root / "ski-vote.txt").exists())

    async def test_ballot_bast_102(self):
        await self.ballot_control("Bast_20", b"1 102 1", False)

    async def test_ballot_glob_63(self):
        await self.ballot_control("GLob_20", b"1 63 1", True)

    async def test_ballot_staff_17(self):
        await self.ballot_control("Staff_10", b"1 17 1", True, ending=True)

    async def test_ballot_vulca_65_no_menu_answer(self):
        await self.ballot_control("Vulca_20", b"1 65 1 1 12", False)
        self.one.data_received(b"JANO 1 1 1 32\nJANO 2 1 1 32\n")
        self.assertIsNone(self.one.jano.sample)
        self.assertFalse((self.root / "jano1.txt").exists())
