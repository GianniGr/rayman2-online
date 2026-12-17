"""Story handoff with in-memory transports and simulated children only."""
import asyncio
from unittest import IsolatedAsyncioTestCase
from unittest.mock import AsyncMock, Mock, patch

from . import host, server, test_wipe as vectors, test_wipe_session as sessions


def connect(factory, *, local=False, token=None):
    peer = factory()
    link = Mock()
    link.is_closing.return_value = False
    link.can_write_eof.return_value = False
    link.get_write_buffer_size.return_value = 0
    link.get_extra_info.return_value = ("127.0.0.1" if local else "127.0.0.2", 1234)
    peer.connection_made(link)
    peer.data_received(b"RESUME " + token + b"\n" if token else b"JOIN\n")
    if peer.lease:
        peer.data_received(b"CLAIM\nROSTER\nACTIVE\nTIMED\nINPUTT 1 0 0\nBASELINE\n")
    return peer


class Reservations(IsolatedAsyncioTestCase):
    async def test_reserved_local_owner_leaves_room_for_first_guest(self):
        seats, peers = server.LiveSeats(2), {}
        lobby = seats.lobby = server.LauncherLobby(2, 2)

        def factory():
            return server.Peer(peers, seats)

        owner = connect(factory, local=True)
        owner.link.is_closing.return_value = True
        seats.release(peers.pop(1))
        guest = connect(factory)
        self.assertEqual(guest.slot, 2)
        self.assertIsNone(lobby.owner(peers))
        resumed = connect(factory, local=True, token=owner.token)
        self.assertEqual(resumed.slot, 1)
        self.assertIs(lobby.owner(peers), resumed)

    async def test_reserved_guest_cannot_displace_launcher_owner(self):
        seats, peers = server.LiveSeats(2), {}
        lobby = seats.lobby = server.LauncherLobby(2, 2)

        def factory():
            return server.Peer(peers, seats)

        guest = connect(factory)
        guest.data_received(b"LOBBY READY\n")
        guest.link.is_closing.return_value = True
        seats.release(peers.pop(1))
        stranger = connect(factory)
        self.assertIsNone(stranger.lease)
        owner = connect(factory, local=True)
        resumed = connect(factory, token=guest.token)
        self.assertEqual((owner.slot, resumed.slot), (2, 1))
        owner.data_received(b"LOBBY READY\nLOBBY START\n")
        self.assertFalse(lobby.started)
        resumed.data_received(b"LOBBY READY\nLOBBY START\n")
        self.assertFalse(lobby.started)
        owner.data_received(b"LOBBY START\n")
        self.assertTrue(lobby.started)


class Transfer(IsolatedAsyncioTestCase):
    asyncSetUp = sessions.WipeFlow.asyncSetUp
    frame = sessions.WipeFlow.frame

    async def play(self, boundary, arrival):
        self.args.level = "Jail_20"
        self.args.story = True
        self.args.players = 2

        async def in_memory(factory, *args, **kwargs):
            self.factory = factory
            listener = Mock(wait_closed=AsyncMock())
            sock = Mock()
            sock.getsockname.return_value = ("127.0.0.1", 1234)
            listener.sockets = [sock]
            return listener

        def ready(port):
            self.lead = connect(self.factory)
            self.guest = connect(self.factory)

        def depart(env):
            rows = ((1, 24, 30, 110, 12), (2, 7, 30, 110, 6), vectors.EMPTY, vectors.EMPTY)
            self.block = vectors.LIVE._replace(epoch=int(env["OSO_HEALTH_EPOCH"]), presence=3,
                                               continuation=3, rows=rows, fixed=rows[0][1:])
            self.entry = vectors.snapshot(50, entry=True, block=self.block)[1]
            (self.box / "checkpoint-state.exit").write_bytes(self.entry)
            (self.box / "transition.txt").write_bytes(b"50 Learn_10\n")
            (self.box / "world.txt").write_bytes(b"OWNERS 50 1 2 0 0\n")
            self.frame(50)
            while self.lead.world_tick != 50:
                yield None
            yield from boundary()

        def launch(command, *, env, **kwargs):
            step = (depart, arrival)[len(self.launches)]
            self.launches.append(env)
            return sessions.Process(step(env))

        self.args.on_ready = ready
        with patch.object(host, "ROOT", self.root), patch.object(host.subprocess, "Popen", launch), \
                patch.object(asyncio.get_running_loop(), "create_server", in_memory):
            await asyncio.wait_for(host.session(self.box, self.args, self.closed), 4)
        self.assertEqual(len(self.launches), 2)

    def drivers(self):
        return tuple(map(int, (self.box / "drivers.txt").read_bytes().split()))

    def drop(self):
        self.guest.link.is_closing.return_value = True
        return ()

    async def test_drop_after_final_poll_then_resume_in_next_map(self):
        def arrive(env):
            self.assertEqual(self.drivers(), (1, 1, 2, 0, 0, 1, 0, 0, 0))
            self.assertEqual((self.box / "presence.txt").read_bytes(), b"1 1 2 0 0\n")
            self.assertEqual((self.box / "input2.txt").read_bytes(), b"0 0\n")
            self.assertEqual(int(env["OSO_HEALTH_EPOCH"]), self.block.epoch)
            self.assertEqual((self.box / "checkpoint-state.entry").read_bytes(), self.entry)
            resumed = connect(self.factory, token=self.guest.token)
            self.assertEqual(resumed.slot, 2)
            self.assertNotEqual(resumed.token, self.guest.token)
            self.assertEqual(resumed.world_tick, 0)
            with (self.box / "world.txt").open("ab") as out:
                out.write(b"OWNERS 51 1 0 0 0\n")
            self.frame(51)
            while resumed.world_tick < 51:
                yield None
            self.assertFalse(resumed.current_frame(51))
            self.assertEqual(self.drivers(), (3, 1, 2, 0, 0, 1, 3, 0, 0))
            with (self.box / "world.txt").open("ab") as out:
                out.write(b"OWNERS 52 1 2 0 0\n")
            self.frame(52)
            while resumed.world_tick < 52:
                yield None
            self.assertTrue(resumed.current_frame(52))

        await self.play(self.drop, arrive)

    async def test_resume_between_last_driver_poll_and_launch(self):
        def resume():
            self.drop()
            while self.drivers()[0] != 1:
                yield None
            self.resumed = connect(self.factory, token=self.guest.token)

        def arrive(env):
            self.assertEqual(self.drivers(), (3, 1, 2, 0, 0, 1, 3, 0, 0))
            self.assertEqual((self.box / "presence.txt").read_bytes(), b"3 1 2 0 0\n")
            self.frame(51)

        await self.play(resume, arrive)

    async def test_fresh_guest_during_presence_retry_cannot_use_old_owner(self):
        publish = server.publish

        async def busy(path, seq=0, *args, **kwargs):
            if path.name == "presence.txt" and seq == "1 1 0 0 0":
                # The driver rename succeeded. While presence is still busy,
                # the vacancy is claimed by a different connection.
                self.replacement = connect(self.factory)
                await asyncio.sleep(.035)
            return await publish(path, seq, *args, **kwargs)

        def leave():
            self.guest.data_received(b"LEAVE\n")
            return self.drop()

        def arrive(env):
            self.assertEqual(self.drivers(), (3, 1, 3, 0, 0, 1, 3, 0, 0))
            self.assertEqual((self.box / "presence.txt").read_bytes(), b"3 1 3 0 0\n")
            self.assertEqual(self.replacement.slot, 2)
            self.assertNotEqual(self.block.rows[1][0], self.drivers()[2])
            self.assertEqual((self.box / "checkpoint-state.entry").read_bytes(), self.entry)
            with (self.box / "world.txt").open("ab") as out:
                out.write(b"OWNERS 51 1 2 0 0\n")
            self.frame(51)
            while self.replacement.world_tick < 51:
                yield None
            self.assertFalse(self.replacement.current_frame(51))

        with patch.object(server, "publish", busy):
            await self.play(leave, arrive)

    async def test_clean_stop_after_first_destination_pair_keeps_entry(self):
        def arrive(env):
            self.frame(51)
            self.closed.set()

        await self.play(self.drop, arrive)
        report = host.recovery_report(self.save)
        self.assertEqual((report["revision"], report["level"]), (2, "Learn_10"))
        slot = host.Progress.for_campaign(self.save, 2)
        self.assertEqual(slot.entry_data("Learn_10"), self.entry)

    async def test_stop_with_unpaired_arrival_keeps_previous_visit(self):
        def arrive(env):
            with (self.box / "world.txt").open("ab") as out:
                out.write(b"STATE 51 1 2 3 1 4 5 6\n")
            self.closed.set()

        await self.play(self.drop, arrive)
        self.assertEqual(host.recovery_report(self.save)["level"], "Jail_20")
