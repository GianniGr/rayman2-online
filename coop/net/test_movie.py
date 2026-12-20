"""Offline MOVIE format and TCP relay checks. No engine or game data needed."""
import asyncio
from contextlib import suppress
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

if __package__:
    from . import server
    from .client import Client
    from .protocol import frame_key
else:
    import server
    from client import Client
    from protocol import frame_key


STATE = b"STATE %d 1 2 3 1 4 5 6\n"
WORLD = b"WORLD %d 4 5 0 0\n"
SCENE = b"SCENE %d %d\n"
MOVIE = b"MOVIE %d %d %d %d\n"
OWNERS = b"OWNERS %d 1 0 0 0\n"
TWO = b"OWNERS %d 1 2 0 0\n"
SUBSCRIBE = b"SCENES\nMOVIES\n"


class MovieWire(unittest.TestCase):
    def test_complete_cast_only(self):
        prefix = b"MOVIE 8 3 51 6 CAST "
        good = b"8 1,1 2,65535 3,65537 4,21495809 5,2 6,3 7,4 65536,4294967295"
        for ending in (b"\n", b"\r\n"):
            self.assertEqual(frame_key(prefix + good + ending), (b"MOVIE", 8))
        route = Mock(record=b"LEVEL 1 Learn_10\n", first=1)
        scene = server.SceneVotes()
        scene.observe(b"SCENE", 8, SCENE % (8, 3), route)
        for tail in (b"0", b"01 50,1", b"1", b"1 0,1", b"1 65537,1", b"1 050,1", b"1 50,01",
                     b"1 50,0", b"1 50,65536", b"1 50,4294967296", b"1 50,-1", b"1 50,+1",
                     b"1 50,1.0", b"1 50,1,", b"1 50,1\x00", b"1 50,1 ", b"1 50,1 51,2",
                     b"2 50,1", b"2 50,1 50,2", b"9" + good[1:] + b" 8,1"):
            line = prefix + tail + b"\n"
            self.assertIsNone(frame_key(line), line)
            scene.observe(b"MOVIE", 8, line, route)
            self.assertIsNone(scene.movie)
        for header in (b"65 6", b"65 6 1 12", b"51 2", b"51 6 0 12"):
            self.assertIsNone(frame_key(b"MOVIE 8 3 " + header + b" CAST 1 50,1\n"))
        scene.observe(b"MOVIE", 8, b"MOVIE 8 3 51 6", route)
        self.assertIsNotNone(scene.movie)

    def test_choice_is_a_bounded_extension(self):
        row = b"MOVIE 8 3 65 6 0 12\n"
        self.assertEqual(frame_key(row), (b"MOVIE", 8))
        for bad in (b"61 6 0 12", b"65 6 5 12", b"65 6 0 13", b"65 2 0 12",
                    b"65 6 1", b"65 6 0 14 2", b"65 6 00 12"):
            self.assertIsNone(frame_key(b"MOVIE 8 3 " + bad + b"\n"), bad)

    def test_bounds_and_framing(self):
        for tick, token, actor, start in ((1, 1, 1, 1), (12, 8, 65536, 2),
                                          (0xffffffff, 0xffffffff, 102, 0xffffffff)):
            row = MOVIE % (tick, token, actor, start)
            for ending in (b"\n", b"\r\n"):
                self.assertEqual(frame_key(row[:-1] + ending), (b"MOVIE", tick))
        for values in ((0, 1, 17, 1), (0x100000000, 1, 17, 1), (9, 0, 0, 0),
                       (9, 0, 17, 1), (9, 10, 17, 1), (9, 1, 0, 1), (9, 1, 65537, 1),
                       (9, 1, 17, 0), (9, 1, 17, 10)):
            self.assertIsNone(frame_key(MOVIE % values), values)
        row = b"MOVIE 9 2 17 4\n"
        for invalid in (row[:-1], row[:-3] + b"\n", row[:-1] + b" 1\n", row + row,
                        row.replace(b" 2", b"\t2"), row.replace(b" 2", b"  2")):
            self.assertIsNone(frame_key(invalid), invalid)
        for i in range(1, 5):
            for bad in (b"+1", b"-1", b"1.0", b"1e0", b"1\x00", b"\xd9\xa1", b"00000000001"):
                fields = row.split()
                fields[i] = bad
                self.assertIsNone(frame_key(b" ".join(fields) + b"\n"), (i, bad))


class MovieBaseline(unittest.IsolatedAsyncioTestCase):
    async def test_only_issued_current_driver_samples_reach_disk(self):
        route = Mock(record=b"LEVEL 10 Vulca_20\n", first=10)
        seats, peers = server.LiveSeats(2), {}
        peer = server.Peer(peers, seats, server.LiveBaseline(route))
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        peer.connection_made(link)
        peer.data_received(b"JOIN\n")
        peer.data_received(b"TIMED\nSCENES\nMOVIES\nJANO1\nINPUTT 1 0 0\n")
        seats.skip.refresh(peers, seats)
        peer.level_record = route.record

        def frame(tick, start=11, driver=1, complete=True):
            movie = b"MOVIE %d 10 65 %d %d 12\n" % (tick, start, driver)
            rows = [SCENE % (tick, 10), OWNERS % tick, movie, STATE % tick]
            if complete:
                rows.append(WORLD % tick)
            for line in rows:
                key = frame_key(line)
                seats.skip.observe(*key, line, route)
                peer.send(*key, line)

        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "jano1.txt"
            previous = {1: None}

            async def write():
                peer.last = server.time.monotonic()
                await server.poll_inputs(seats, peers, {1: Path(folder)/"input1.txt"}, previous)

            frame(11, complete=False)
            peer.data_received(b"JANO 11 10 11 32\n")
            frame(12, driver=2)
            peer.data_received(b"JANO 12 10 11 32\n")
            frame(13)
            peer.data_received(b"JANO 11 10 11 32\nJANO 12 10 11 32\nJANO 13 10 11 16\n"
                               b"JANO 13 11 11 32\nJANO 13 10 12 32\nJANO 13 10 11 32 extra\n")
            await write()
            self.assertFalse(path.exists())
            frame(28)
            peer.data_received(b"JANO 13 10 11 32\n")
            await write()
            self.assertFalse(path.exists())
            peer.data_received(b"JANO 28 10 11 32\n")
            frame(29, start=29)
            await write()  # A queued choice cannot follow the native treasure loop.
            self.assertFalse(path.exists())
            peer.data_received(b"JANO 29 10 29 32\n")
            with patch.object(Path, "replace", side_effect=PermissionError):
                await write()
            await write()
            self.assertFalse(path.exists())
            frame(30, start=29)
            peer.data_received(b"JANO 30 10 29 32\nINPUTT 2 32768 30\n")
            await write()
            self.assertFalse(path.exists())
            peer.data_received(b"INPUTT 3 0 30\n")
            frame(31, start=29)
            peer.data_received(b"JANO 31 10 29 2\n")
            await write()
            self.assertEqual(path.read_bytes(), b"10 29 1 31 2\n")
            self.assertEqual((Path(folder)/"input1.txt").read_bytes(), b"3 0\n")

    async def test_complete_replay_for_same_ready_generation(self):
        route = Mock(record=b"LEVEL 1 Bast_20\n", first=1)
        seats, peers = server.LiveSeats(2), {}
        baseline = server.LiveBaseline(route)
        peer = server.Peer(peers, seats, baseline)
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        peer.connection_made(link)
        peer.data_received(b"JOIN\n")
        peer.data_received(b"INPUT 1 0\nSCENES\nACTIVE\nMOV")
        seats.skip.refresh(peers, seats)
        # A ready socket catching up from a complete, same-generation frame.
        scene, movie = SCENE % (9, 3), MOVIE % (9, 3, 102, 5)
        extended = movie[:-1] + b" CAST 1 53,1\n"
        for line in (scene, OWNERS % 9, extended, STATE % 9, WORLD % 9):
            key = frame_key(line)
            seats.skip.observe(*key, line, route)
            baseline.observe(*key, line)
        link.write.reset_mock()
        peer.data_received(b"IES\r\nBASELINE\nBASELINE\n")
        wire = b"".join(call.args[0] for call in link.write.call_args_list)
        self.assertEqual(wire, route.record + scene + b"ACTIVE 9 1\n" + movie + STATE % 9 + WORLD % 9)


class MovieRelay(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.clients = []
        self.route = Mock(record=b"LEVEL 1 Learn_10\n", first=1)
        ready = asyncio.get_running_loop().create_future()
        self.task = asyncio.create_task(server.serve(self.root, 0, route=self.route,
                                                     ready=ready.set_result))
        self.address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)

    async def asyncTearDown(self):
        self.task.cancel()
        with suppress(asyncio.CancelledError):
            await self.task
        await asyncio.gather(*(client.close() for client in self.clients))

    async def join(self, commands=SUBSCRIBE, **kwargs):
        client = await Client.connect(self.address, **kwargs)
        self.clients.append(client)
        client.writer.write(commands)
        await client.send(0)
        await self.expect(lambda: (self.root / ("input%d.txt" % client.slot)).read_bytes() == b"1 0\n")
        return client

    async def expect(self, check):
        deadline = asyncio.get_running_loop().time() + 2
        while asyncio.get_running_loop().time() < deadline:
            with suppress(PermissionError):
                if check():
                    return
            await asyncio.sleep(.02)
        self.fail("Relay did not reach expected state")

    def append(self, *rows):
        with (self.root / "world.txt").open("ab") as out:
            out.writelines(rows)

    async def rows(self, client, *expected):
        for row in expected:
            self.assertEqual(await asyncio.wait_for(client.reader.readline(), 2), row)

    async def test_cast_is_per_socket_and_does_not_change_vote_identity(self):
        modern = await self.join(SUBSCRIBE + b"CAST1\r\n", claim=True)
        legacy = await self.join(SUBSCRIBE + b"CAST1 1\nCAST1 \ncast1\n")
        marker = self.root / "skip.txt"

        async def publish(n, viewer, suffix=b"", token=1):
            scene = SCENE % (n, token)
            base = MOVIE % (n, token, 51, token) if token else b""
            movie = base[:-1] + suffix + b"\n" if token else b""
            self.append(scene, TWO % n, movie, STATE % n, WORLD % n)
            for peer, row in ((viewer, movie), (legacy, base)):
                if n == 1:
                    await self.rows(peer, self.route.record)
                await self.rows(peer, scene)
                if row:
                    await self.rows(peer, row)
                await self.rows(peer, STATE % n, WORLD % n)

        await publish(1, modern, b" CAST 2 50,21495809 53,1")
        modern.writer.write(b"SKIP 1 1\n")
        await modern.send(0)
        await self.expect(lambda: (self.root / "input1.txt").read_bytes() == b"2 0\n")
        await publish(2, modern, b" CAST 1 50,21495810")
        await publish(3, modern)
        legacy.writer.write(b"SKIP 3 1\n")
        await self.expect(lambda: marker.read_bytes() == b"3 1 Learn_10 3 1 2 0 0\n")
        await publish(4, modern, b" CAST 1 50,21495811")
        await modern.close()
        await self.expect(lambda: (self.root / "roster.txt").read_bytes() == b"2\n")
        fresh = await self.join(SUBSCRIBE + b"CAST1\n", resume=modern.token)
        fresh.writer.write(b"BASELINE\n")
        await self.rows(fresh, self.route.record, SCENE % (4, 1), STATE % 4, WORLD % 4)
        await self.expect(lambda: marker.read_text().strip() == server.NO_SKIP)
        await publish(5, fresh, b" CAST 1 50,21495812")
        await publish(6, fresh, token=0)

    async def test_cast_alone_does_not_subscribe_and_malformed_is_absent(self):
        viewer = await self.join(SUBSCRIBE + b"CAST1\n")
        other = await self.join(b"SCENES\nCAST1\n")
        movie = b"MOVIE 1 1 51 1 CAST 1 50,1\n"
        self.append(SCENE % (1, 1), TWO % 1, movie, STATE % 1, WORLD % 1,
                    SCENE % (2, 1), TWO % 2, b"MOVIE 2 1 51 1 CAST 1 50,65536\n",
                    STATE % 2, WORLD % 2)
        for peer in (viewer, other):
            await self.rows(peer, self.route.record, SCENE % (1, 1))
            if peer is viewer:
                await self.rows(peer, movie)
            await self.rows(peer, STATE % 1, WORLD % 1, SCENE % (2, 1), STATE % 2, WORLD % 2)

    async def test_exact_subscription_host_only_vehicle_and_platform_order(self):
        viewer = await self.join(b"VEHICLE\nACTIVE\nPLATFORMS\nSCENES\nMOVIES\r\nMOVIES\n")
        legacy = await self.join(b"SCENES\nVEHICLE\nMOVIES 1\nMOVIES \nmovies\nMOVIE\n")
        # Learn_10 can carry an empty release, not an installed Astro shell.
        vehicle = b"VEHICLE 1" + b" 0" * 19 + b"\n"
        axes = b"PLATFORM 1 1 12,32767,0,0,0,-32767,0\n"
        scene, movie = SCENE % (1, 1), MOVIE % (1, 1, 57, 1)
        self.append(scene, TWO % 1, movie, vehicle, STATE % 1, axes)
        await self.rows(legacy, self.route.record, scene, vehicle, STATE % 1)
        await self.rows(viewer, self.route.record, scene, b"ACTIVE 1 3\n", vehicle)
        self.append(WORLD % 1)
        await self.rows(viewer, movie, STATE % 1, axes, WORLD % 1)
        await self.rows(legacy, WORLD % 1)
        # A guest cannot supply the missing host row, even for its own socket.
        viewer.writer.write(MOVIE % (2, 1, 57, 1))
        await viewer.send(0)
        await self.expect(lambda: (self.root / "input1.txt").read_bytes() == b"2 0\n")
        self.append(SCENE % (2, 1), TWO % 2, STATE % 2, WORLD % 2)
        await self.rows(viewer, SCENE % (2, 1), b"ACTIVE 2 3\n", STATE % 2, WORLD % 2)

    async def test_jano_resume_and_unanimous_skip_do_not_answer(self):
        self.route.record = b"LEVEL 1 Vulca_20\n"
        commands = SUBSCRIBE + b"JANO1\nTIMED\n"
        first = await self.join(commands, claim=True)
        other = await self.join()
        await self.rows(first, b"TIMED 1\n")
        menu = b"MOVIE 1 1 65 1 1 12\n"
        scene = SCENE % (1, 1)
        self.append(scene, TWO % 1, menu, STATE % 1, WORLD % 1)
        await self.rows(first, self.route.record, scene, menu, STATE % 1, WORLD % 1)
        await self.rows(other, self.route.record, scene, STATE % 1, WORLD % 1)
        first.writer.write(b"SKIP 1 1\n")
        other.writer.write(b"SKIP 1 1\nJANO 1 1 1 32\n")
        await self.expect(lambda: (self.root/"skip.txt").read_bytes() == b"1 1 Vulca_20 3 1 2 0 0\n")
        self.assertFalse(any(self.root.glob("jano*.txt")))
        first.writer.write(b"INPUTT 2 0 1\nJANO 1 1 1 0\nJANO 1 1 1 32\n")
        path = self.root / "jano1.txt"
        await self.expect(lambda: path.exists() and path.read_bytes() == b"1 1 1 1 0\n")
        await first.close()
        await self.expect(lambda: (self.root/"roster.txt").read_bytes() == b"2\n")
        fresh = await self.join(commands, resume=first.token)
        fresh.writer.write(b"BASELINE\nJANO 1 1 1 32\n")
        await self.rows(fresh, b"TIMED 1\n", self.route.record, scene, STATE % 1, WORLD % 1)
        self.append(SCENE % (2, 1), TWO % 2, b"MOVIE 2 1 65 1 1 14\n", STATE % 2, WORLD % 2)
        await self.rows(fresh, SCENE % (2, 1), b"MOVIE 2 1 65 1 1 14\n", STATE % 2, WORLD % 2)
        self.assertEqual(path.read_bytes(), b"1 1 1 1 0\n")
        fresh.writer.write(b"INPUTT 2 0 2\nJANO 2 1 1 0\n")
        await self.expect(lambda: path.read_bytes() == b"1 1 3 2 0\n")
        self.assertEqual((self.root/"skip.txt").read_text().strip(), server.NO_SKIP)

    async def test_scene_tick_token_omissions_and_incomplete_world(self):
        viewer = await self.join()
        self.append(SCENE % (1, 1), OWNERS % 1, MOVIE % (1, 1, 57, 1), STATE % 1, WORLD % 99,
                    SCENE % (2, 2), OWNERS % 2, MOVIE % (2, 1, 57, 1), STATE % 2, WORLD % 2,
                    OWNERS % 3, MOVIE % (3, 2, 57, 1), STATE % 3, WORLD % 3,
                    SCENE % (4, 0), OWNERS % 4, MOVIE % (4, 2, 57, 1), STATE % 4, WORLD % 4,
                    SCENE % (5, 2), OWNERS % 5, STATE % 5, MOVIE % (5, 2, 57, 1), WORLD % 5,
                    SCENE % (6, 2), OWNERS % 6, MOVIE % (6, 2, 67, 4), STATE % 6, WORLD % 6)
        await self.rows(viewer, self.route.record, SCENE % (1, 1),
                        SCENE % (2, 2), STATE % 2, WORLD % 2, STATE % 3, WORLD % 3,
                        SCENE % (4, 0), STATE % 4, WORLD % 4, SCENE % (5, 2), STATE % 5, WORLD % 5,
                        SCENE % (6, 2), MOVIE % (6, 2, 67, 4), STATE % 6, WORLD % 6)

    async def test_requires_active_owner_and_start_at_or_after_token(self):
        viewer = await self.join(SUBSCRIBE + b"ACTIVE\n")
        self.append(SCENE % (1, 1), MOVIE % (1, 1, 57, 1), STATE % 1, WORLD % 1,
                    SCENE % (2, 1), b"OWNERS 2 7 0 0 0\n", MOVIE % (2, 1, 57, 1), STATE % 2, WORLD % 2,
                    SCENE % (3, 2), OWNERS % 3, MOVIE % (3, 2, 57, 1), STATE % 3, WORLD % 3,
                    SCENE % (4, 2), OWNERS % 4, MOVIE % (4, 2, 57, 2), STATE % 4, WORLD % 4)
        await self.rows(viewer, self.route.record, SCENE % (1, 1), STATE % 1, WORLD % 1,
                        SCENE % (2, 1), b"ACTIVE 2 0\n", STATE % 2, WORLD % 2,
                        SCENE % (3, 2), b"ACTIVE 3 1\n", STATE % 3, WORLD % 3,
                        SCENE % (4, 2), b"ACTIVE 4 1\n", MOVIE % (4, 2, 57, 2), STATE % 4, WORLD % 4)

    async def test_level_actor_and_engine_boundaries(self):
        viewer = await self.join()
        for tick, level, token, actor, start, allowed in (
                (1, b"Bast_20", 1, 102, 1, True), (2, b"Learn_10", 2, 102, 2, False),
                (3, b"Staff_10", 3, 17, 3, True), (4, b"End_10", 4, 17, 4, False),
                (5, b"Staff_10", 5, 17, 3, False), (6, b"Staff_10", 3, 17, 6, False)):
            self.route.first = tick
            self.route.record = b"LEVEL %d %s 1 2 3\n" % (tick, level)
            scene, movie = SCENE % (tick, token), MOVIE % (tick, token, actor, start)
            self.append(scene, OWNERS % tick, movie, STATE % tick, WORLD % tick)
            await self.rows(viewer, self.route.record, scene)
            if allowed:
                await self.rows(viewer, movie)
            await self.rows(viewer, STATE % tick, WORLD % tick)
        # Reopening the engine on the same level also retires old starts.
        self.assertEqual(await server.drain_world(self.root, self.task), 6)
        self.append(SCENE % (7, 6), OWNERS % 7, MOVIE % (7, 6, 17, 6), STATE % 7, WORLD % 7,
                    SCENE % (8, 7), OWNERS % 8, MOVIE % (8, 7, 17, 7), STATE % 8, WORLD % 8)
        await self.rows(viewer, SCENE % (7, 6), STATE % 7, WORLD % 7,
                        SCENE % (8, 7), MOVIE % (8, 7, 17, 7), STATE % 8, WORLD % 8)

    async def test_learn_waypoint_requires_new_votes_after_resume(self):
        host, guest = await self.join(), await self.join(claim=True)
        marker, proof = self.root / "skip.txt", self.root / "ski-vote.txt"
        empty = server.NO_SKIP.encode() + b"\n"

        async def frame(tick, actor, token, other):
            scene, movie = SCENE % (tick, token), MOVIE % (tick, token, actor, token)
            self.append(scene, TWO % tick, movie, STATE % tick, WORLD % tick)
            for peer in (host, other):
                if tick == 1 or (tick == 2 and peer is other):
                    await self.rows(peer, self.route.record)
                await self.rows(peer, scene, movie, STATE % tick, WORLD % tick)

        await frame(1, 51, 1, guest)
        for peer in (host, guest):
            peer.writer.write(b"SKIP 1 1\n")
        await self.expect(lambda: marker.read_bytes() == b"1 1 Learn_10 3 1 2 0 0\n")
        self.assertEqual(proof.read_bytes(), b"1 1 Learn_10 3 1 2 0 0 1 2 0 0\n")
        await guest.close()
        await self.expect(lambda: (self.root / "roster.txt").read_bytes() == b"1\n")
        resumed = await self.join(resume=guest.token)
        await self.expect(lambda: proof.read_bytes() == marker.read_bytes() == empty)
        await frame(2, 51, 1, resumed)
        resumed.writer.write(b"SKIP 2 1\n")
        host.writer.write(b"SKIP 1 1\n")
        await host.send(0)
        await self.expect(lambda: (self.root / "input1.txt").read_bytes() == b"2 0\n")
        self.assertEqual(marker.read_bytes(), empty)
        host.writer.write(b"SKIP 2 1\n")
        await self.expect(lambda: marker.read_bytes() == b"2 1 Learn_10 3 1 2 0 0\n")
        self.assertEqual(proof.read_bytes(), b"2 1 Learn_10 3 1 2 0 0 1 3 0 0\n")
        await frame(3, 57, 3, resumed)
        for peer in (host, resumed):
            peer.writer.write(b"SKIP 3 3\n")
        await self.expect(lambda: marker.read_bytes() == b"3 3 Learn_10 3 1 2 0 0\n")
        self.assertEqual(proof.read_bytes(), b"3 3 Learn_10 3 1 2 0 0 1 3 0 0\n")

    async def test_disconnect_resume_baseline_and_split_audience_changes(self):
        viewer = await self.join()
        old = await self.join(claim=True)
        scene, movie = SCENE % (1, 1), MOVIE % (1, 1, 57, 1)
        self.append(scene, TWO % 1, movie, STATE % 1, WORLD % 1)
        await self.rows(viewer, self.route.record, scene, movie, STATE % 1, WORLD % 1)
        await old.close()
        await self.expect(lambda: (self.root / "roster.txt").read_bytes() == b"1\n")
        fresh = await self.join(SUBSCRIBE + b"ACTIVE\n", resume=old.token)
        fresh.writer.write(b"BASELINE\n")
        await self.rows(fresh, self.route.record, scene, b"ACTIVE 1 3\n", STATE % 1, WORLD % 1)
        self.append(SCENE % (2, 1), TWO % 2, MOVIE % (2, 1, 57, 1), STATE % 2)
        await self.rows(viewer, SCENE % (2, 1))
        await fresh.close()
        await self.expect(lambda: (self.root / "roster.txt").read_bytes() == b"1\n")
        self.append(WORLD % 2)
        await self.rows(viewer, STATE % 2, WORLD % 2)
        self.append(SCENE % (3, 1), TWO % 3, MOVIE % (3, 1, 57, 1))
        await self.expect(lambda: b"MOVIE" in server._streams[self.task].extras)
        resumed = await self.join(SUBSCRIBE + b"ACTIVE\n", resume=fresh.token)
        self.append(STATE % 3, WORLD % 3, SCENE % (4, 1), TWO % 4, MOVIE % (4, 1, 57, 1),
                    STATE % 4, WORLD % 4)
        await self.rows(viewer, SCENE % (3, 1), STATE % 3, WORLD % 3,
                        SCENE % (4, 1), MOVIE % (4, 1, 57, 1), STATE % 4, WORLD % 4)
        await self.rows(resumed, self.route.record, SCENE % (3, 1), b"ACTIVE 3 3\n", STATE % 3, WORLD % 3,
                        SCENE % (4, 1), b"ACTIVE 4 3\n", MOVIE % (4, 1, 57, 1), STATE % 4, WORLD % 4)
        # A break before MOVIE itself must not rebind the already-read OWNERS.
        self.append(SCENE % (5, 1), TWO % 5)
        await self.expect(lambda: b"OWNERS" in server._streams[self.task].extras)
        await resumed.close()
        await self.expect(lambda: (self.root / "roster.txt").read_bytes() == b"1\n")
        self.append(MOVIE % (5, 1, 57, 1), STATE % 5, WORLD % 5)
        await self.rows(viewer, SCENE % (5, 1), STATE % 5, WORLD % 5)


if __name__ == "__main__":
    unittest.main()
