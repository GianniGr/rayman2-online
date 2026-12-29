"""Exercise live relay resync, seat leases and input suspension over loopback."""
import asyncio
from contextlib import redirect_stderr, redirect_stdout, suppress
from io import StringIO
import json
from pathlib import Path
import time
import tempfile
import unittest
from unittest.mock import Mock, patch

if __package__:
    from . import server
    from .client import Client
else:
    import server
    from client import Client


STATE = b"STATE %d 1 2 3 1 4 5 6\n"
WORLD = b"WORLD %d 4 5 0 0\n"
KEYS = b"KEYS %d 12 0 0 3 4 5 6 7 11 22 33 44\n"


class LiveSessions(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.route = Mock(record=b"LEVEL 1 Morb_00\n", first=1)
        ready = asyncio.get_running_loop().create_future()
        self.task = asyncio.create_task(server.serve(
            self.root, 0, ready=ready.set_result, route=self.route))
        self.address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
        self.clients = []

    async def asyncTearDown(self):
        self.task.cancel()
        try:
            with suppress(asyncio.CancelledError):
                await self.task
            self.assertEqual((self.root / "paused.txt").read_bytes(), b"0\n")
        finally:
            await asyncio.gather(*(peer.close() for peer in self.clients))
            self.temp.cleanup()

    async def join(self, baseline=False):
        client = await Client.connect(self.address, baseline=baseline)
        self.clients.append(client)
        return client

    def append(self, data):
        with (self.root / "world.txt").open("ab", buffering=0) as output:
            output.write(data)

    async def expect(self, filename, value):
        deadline = time.perf_counter() + 1.5
        while time.perf_counter() < deadline:
            with suppress(PermissionError):
                if (self.root / filename).read_bytes() == value + b"\n":
                    return
            await asyncio.sleep(.01)
        self.fail("Timed out waiting for %s = %r" % (filename, value))

    async def rows(self, client, *expected):
        for row in expected:
            self.assertEqual(await asyncio.wait_for(client.reader.readline(), 2), row)

    async def test_orphan_world_preserves_last_baseline_and_next_platform_pair(self):
        axes = b"PLATFORM %d 1 12,32767,0,0,0,-32767,0\n"
        host = await self.join()
        # A rejected STATE leaves both its axes and WORLD without a pair.
        self.append(STATE % 1 + axes % 1 + WORLD % 1 +
                    b"STATE 2 nan 2 3 1 4 5 6\n" + axes % 2 + WORLD % 2)
        await self.rows(host, self.route.record, STATE % 1, WORLD % 1)
        late = await self.join()
        late.writer.write(b"PLATFORMS\nBASELINE\n")
        await self.rows(late, self.route.record, STATE % 1, axes % 1, WORLD % 1)

        # A future WORLD in the middle of a pair cannot consume the open
        # STATE or suppress its real WORLD and subsequent frames.
        self.append(STATE % 3 + WORLD % 99 + axes % 3 + WORLD % 3 + STATE % 4 + WORLD % 4)
        await self.rows(late, STATE % 3, axes % 3, WORLD % 3, STATE % 4, WORLD % 4)
        await self.rows(host, STATE % 3, WORLD % 3, STATE % 4, WORLD % 4)

    async def test_cached_identity_cannot_follow_a_reassigned_seat(self):
        first, old = await self.join(), await self.join()
        await first.send(0)
        await old.send(0)
        await self.expect("presence.txt", b"3 1 2 0 0")
        self.append(b"OWNERS 1 1 2 0 0\n" + STATE % 1 + WORLD % 1)
        await self.rows(first, self.route.record, STATE % 1, WORLD % 1)
        await self.rows(old, self.route.record, STATE % 1, WORLD % 1)
        await old.close()
        await self.expect("presence.txt", b"1 1 0 0 0")
        fresh = await self.join()
        fresh.writer.write(b"ACTIVE\nACTIVE 1 3\nOWNERS 1 1 3 0 0\n")
        await fresh.send(0)
        await self.expect("presence.txt", b"3 1 3 0 0")
        fresh.writer.write(b"BASELINE\n")
        await self.rows(fresh, self.route.record, b"ACTIVE 1 1\n", STATE % 1, WORLD % 1)
        self.append(b"OWNERS 2 1 3 0 0\n" + STATE % 2 + WORLD % 2)
        await self.rows(fresh, b"ACTIVE 2 3\n", STATE % 2, WORLD % 2)
        await self.rows(first, STATE % 2, WORLD % 2)

    async def test_details_are_opt_in_and_checked(self):
        subscriber, legacy = await self.join(), await self.join()
        subscriber.writer.write(b"DETAILS\n")
        await subscriber.send(0)
        await self.expect("input1.txt", b"1 0")
        old = b"WORLD 1 2 3 1 0 3,Door,Test,1,1,2,-1,2,3"
        detail = old + b",79\r\n"
        for released in (b"128", b"129", b"131"):
            self.assertEqual(server.frame_key(old + b"," + released + b"\n"), (b"WORLD", 1))
        for invalid in (b"0", b"2", b"8", b"80", b"144", b"192", b"256", b"1,1", b"-1"):
            self.assertIsNone(server.frame_key(old + b"," + invalid + b"\n"))
        self.append(STATE % 1 + detail)
        await self.rows(subscriber, self.route.record, STATE % 1, detail)
        await self.rows(legacy, self.route.record, STATE % 1, old + b"\r\n")

    async def test_state_before_subscription_cannot_enter_play(self):
        first = await self.join()
        # A listener can deliver a frame before ID has reached the menu.
        self.append(b"OWNERS 1 77 0 0 0\n" + STATE % 1 + WORLD % 1)
        await self.rows(first, self.route.record, b"STATE 1 1 2 3 0 4 5 6\n", WORLD % 1)
        first.writer.write(b"ACTIVE\nBASELINE\n")
        await first.send(0)
        await self.expect("presence.txt", b"1 1 0 0 0")
        self.append(b"OWNERS 2 0 0 0 0\n" + STATE % 2 + WORLD % 2)
        await self.rows(first, b"ACTIVE 2 0\n", STATE % 2, WORLD % 2)
        self.append(b"OWNERS 3 1 0 0 0\n" + STATE % 3 + WORLD % 3)
        await self.rows(first, b"ACTIVE 3 1\n", STATE % 3, WORLD % 3)

    async def test_complete_replay_filtered_and_not_duplicated(self):
        legacy = await self.join()
        self.append(KEYS % 1 + STATE % 1 + WORLD % 1)
        await self.rows(legacy, self.route.record, STATE % 1, WORLD % 1)
        late = await self.join()
        late.writer.write(b"KEYS\nBASELINE\r\nBASELINE\n")
        await self.rows(late, self.route.record, KEYS % 1, STATE % 1, WORLD % 1)
        self.append(KEYS % 2 + STATE % 2 + WORLD % 2)
        await self.rows(late, KEYS % 2, STATE % 2, WORLD % 2)
        await self.rows(legacy, STATE % 2, WORLD % 2)

    async def test_join_between_state_and_world(self):
        first = await self.join()
        platform = b"PLATFORM 1 1 100,0,1,0,1,0,0\n"
        self.append(KEYS % 1 + STATE % 1)
        await self.rows(first, self.route.record, STATE % 1)
        late = await self.join()
        late.writer.write(b"KEYS\nPLATFORMS\nBASELINE\n")
        await late.send(0)
        await self.expect("input2.txt", b"1 0")
        self.append(platform + WORLD % 1)
        await self.rows(late, self.route.record, KEYS % 1, STATE % 1, platform, WORLD % 1)
        await self.rows(first, WORLD % 1)

    async def test_no_replay_after_truncation_or_map_change(self):
        legacy = await self.join()
        truncated = b"WORLD 2 4 5 0 1\n"
        self.append(STATE % 1 + WORLD % 1 + STATE % 2 + truncated)
        await self.rows(legacy, self.route.record, STATE % 1, WORLD % 1, STATE % 2, truncated)
        late = await self.join(True)
        await late.send(0)
        await self.expect("input2.txt", b"1 0")
        self.append(STATE % 3 + WORLD % 3)
        await self.rows(late, self.route.record, STATE % 3, WORLD % 3)
        await late.close()
        await self.expect("roster.txt", b"0")
        self.route.first = 4
        fresh = await self.join(True)
        await fresh.send(0)
        await self.expect("input2.txt", b"1 0")
        self.route.record = b"LEVEL 4 Morb_01\n"
        self.append(STATE % 4 + WORLD % 4)
        await self.rows(fresh, self.route.record, STATE % 4, WORLD % 4)

    async def test_rotating_seat_generations_and_reconnect(self):
        first, second = await self.join(), await self.join()
        first.writer.write(b"GENERATIONS\n")
        await self.rows(first, b"GENERATIONS 1 2 0 0\n")
        await second.send(63)
        await self.expect("input2.txt", b"1 63")
        self.append(STATE % 7 + WORLD % 7)
        await self.rows(first, self.route.record, STATE % 7, WORLD % 7)
        await self.rows(second, self.route.record, STATE % 7, WORLD % 7)
        await second.close()
        await self.rows(first, b"GENERATIONS 1 0 0 0\n")
        await self.expect("input2.txt", b"0 0")
        fresh = await second.reconnect(self.address)
        self.clients.append(fresh)
        self.assertEqual((fresh.slot, fresh.seq), (2, 0))
        await self.rows(first, b"GENERATIONS 1 3 0 0\n")
        self.assertEqual(await asyncio.wait_for(fresh.receive(), 2), STATE.decode().strip() % 7)
        self.assertEqual(fresh.level, "Morb_00")

    async def test_extended_and_legacy_share_sequence(self):
        peer = await self.join()
        peer.writer.write(b"INPUT 1 64\nINPUTX 2 65536\nINPUTX 3 -1\n")
        await peer.send_extended(32767)
        await self.expect("input1.txt", b"1 32767")
        peer.writer.write(b"INPUTX 1 65535\n")
        await peer.send(4)
        await self.expect("input1.txt", b"2 4")
        for value in (65536, -1, True):
            with self.assertRaises(ValueError):
                await peer.send_extended(value)
        self.assertEqual(peer.seq, 2)

    async def test_unanimous_pause_heartbeat_and_timeout(self):
        one, two = await self.join(), await self.join()
        await two.send(3)
        await self.expect("input2.txt", b"1 3")
        one.writer.write(b"PAUSE\n")
        await one.send_extended(65535)
        await self.rows(one, b"PAUSE 0\n")
        await self.expect("input1.txt", b"1 0")
        with patch.object(server, "PAUSE_HEARTBEAT", .03):
            await one.send_extended(32768)
            await two.send_extended(32768)
            await self.rows(one, b"PAUSE 1\n", b"PAUSE 1\n")
            await self.expect("paused.txt", b"1")
        # No more heartbeats. Controls and pause clear before the sockets expire.
        await self.expect("paused.txt", b"0")
        await self.expect("roster.txt", b"3")
        await two.send(6)
        await self.expect("input2.txt", b"3 6")

    async def test_claim_survives_disconnect_and_rotates(self):
        occupant = await self.join()
        owner = await Client.connect(self.address, claim=True)
        self.clients.append(owner)
        old = owner.token
        self.assertRegex(old, rb"^[0-9a-f]{64}$")
        owner.writer.write(b"NAME Friend\n")
        await owner.send(3)
        await self.expect("roster.txt", b"2")
        await self.expect("leases.txt", b"1 2 0 0")
        await self.expect("presence.txt", b"2 1 2 0 0")
        await self.expect("drivers.txt", b"2 1 2 0 0 0 2 0 0")
        await owner.close()
        await self.expect("roster.txt", b"0")
        await self.expect("presence.txt", b"0 1 2 0 0")
        await self.expect("drivers.txt", b"0 1 2 0 0 0 0 0 0")
        await self.expect("input2.txt", b"0 0")
        # A normal connection has no right to the held seat.
        with self.assertRaises(ConnectionRefusedError):
            await self.join()
        with self.assertRaises(ConnectionRefusedError):
            await Client.connect(self.address, resume=b"0" * 64)
        await occupant.close()
        await self.expect("leases.txt", b"0 2 0 0")
        fresh = await owner.reconnect(self.address)
        self.clients.append(fresh)
        self.assertNotEqual(fresh.token, old)
        self.assertEqual((fresh.slot, fresh.seq), (2, 0))
        fresh.writer.write(b"ROSTER\n")
        await self.rows(fresh, b"ROSTER 2\n", b"NAME 2 Friend\n")
        await fresh.send(5)
        await self.expect("roster.txt", b"2")
        await self.expect("presence.txt", b"2 0 2 0 0")
        await self.expect("drivers.txt", b"2 0 2 0 0 0 3 0 0")
        await self.expect("leases.txt", b"0 2 0 0")
        with self.assertRaises(ConnectionRefusedError):
            await Client.connect(self.address, resume=old)
        await fresh.leave()
        await self.expect("leases.txt", b"0 0 0 0")

    async def test_expiry_and_voluntary_release(self):
        with patch.object(server, "HOLD_SECONDS", .15):
            owner = await Client.connect(self.address, claim=True)
            self.clients.append(owner)
            await self.expect("leases.txt", b"1 0 0 0")
            await owner.close()
            await self.expect("leases.txt", b"0 0 0 0")
        next_owner = await Client.connect(self.address, claim=True)
        self.clients.append(next_owner)
        self.assertEqual(next_owner.slot, 1)
        await self.expect("leases.txt", b"3 0 0 0")
        with self.assertRaises(ConnectionRefusedError):
            await Client.connect(self.address, resume=owner.token)
        await next_owner.leave()
        await self.expect("leases.txt", b"0 0 0 0")
        self.assertEqual((await self.join()).slot, 1)

    async def test_voluntary_leave_drains_pending_frames_before_closing(self):
        owner = await Client.connect(self.address, claim=True)
        self.clients.append(owner)
        await owner.send(18)
        await self.expect("input1.txt", b"1 18")
        await self.expect("leases.txt", b"1 0 0 0")
        # Delay handling LEAVE at the server. A write-buffer drain alone
        # cannot establish that the slot has been relinquished.
        arrived = asyncio.get_running_loop().create_future()
        dispatch = server.Peer.data_received

        def delayed(peer, data):
            if data == b"LEAVE\n":
                arrived.set_result(peer)
            else:
                dispatch(peer, data)

        pending = asyncio.create_task(owner._line())
        with patch.object(server.Peer, "data_received", delayed):
            leaving = asyncio.create_task(owner.leave())
            peer = await asyncio.wait_for(arrived, 1)
            peer.write((STATE % 1 + WORLD % 1) * 50)
            self.assertEqual(await asyncio.wait_for(pending, 1), STATE % 1)
            self.assertFalse(owner.writer.is_closing())
            self.assertFalse(leaving.done())
            dispatch(peer, b"LEAVE\n")
            await asyncio.wait_for(leaving, 1)
        self.assertTrue(owner.reader.at_eof())
        await self.expect("leases.txt", b"0 0 0 0")
        await self.expect("input1.txt", b"0 0")
        self.assertEqual((await self.join()).slot, 1)

    async def test_lost_leave_with_an_active_reader_still_reserves_the_seat(self):
        owner = await Client.connect(self.address, claim=True)
        self.clients.append(owner)
        ticket = owner.token
        await owner.send(18)
        await self.expect("input1.txt", b"1 18")
        # A diagnostic consumer is waiting directly on the socket and the
        # relay never sees the final command. Leaving must still return.
        pending = asyncio.create_task(owner.reader.readline())
        await asyncio.sleep(0)
        with patch.object(server.Peer, "data_received", lambda peer, data: None):
            await asyncio.wait_for(owner.leave(), 1)
            self.assertEqual(await asyncio.wait_for(pending, 1), b"")
        await self.expect("input1.txt", b"0 0")
        await self.expect("presence.txt", b"0 1 0 0 0")
        fresh = await Client.connect(self.address, resume=ticket)
        self.clients.append(fresh)
        self.assertEqual(fresh.slot, 1)

    async def test_expired_ticket_never_temporarily_occupies_a_seat(self):
        watcher = await self.join()
        with patch.object(server, "HOLD_SECONDS", .05):
            owner = await Client.connect(self.address, claim=True)
            self.clients.append(owner)
            await self.expect("leases.txt", b"1 2 0 0")
            await owner.close()
            await self.expect("leases.txt", b"1 0 0 0")
        watcher.writer.write(b"GENERATIONS\n")
        await self.rows(watcher, b"GENERATIONS 1 0 0 0\n")
        with self.assertRaises(ConnectionRefusedError):
            await Client.connect(self.address, resume=owner.token)
        replacement = await self.join()
        self.assertEqual(replacement.slot, 2)
        # A stale RESUME must not produce join/leave notifications or
        # consume another generation before the replacement joins.
        await self.rows(watcher, b"GENERATIONS 1 4 0 0\n")
        await replacement.send(0)
        await self.expect("presence.txt", b"2 1 4 0 0")
        await self.expect("input2.txt", b"1 0")

    async def test_stale_ticket_on_new_listener_does_not_consume_first_generation(self):
        with self.assertRaises(ConnectionRefusedError):
            await Client.connect(self.address, resume=b"f" * 64)
        first = await self.join()
        await first.send(0)
        await self.expect("presence.txt", b"1 1 0 0 0")

    async def test_lost_rotation_delivery_and_competing_resumes(self):
        watcher = await self.join()
        owner = await Client.connect(self.address, claim=True)
        self.clients.append(owner)
        await owner.send(32)
        await self.expect("presence.txt", b"2 1 2 0 0")
        await owner.close()
        await self.expect("input2.txt", b"0 0")
        watcher.writer.write(b"GENERATIONS\n")
        await self.rows(watcher, b"GENERATIONS 1 0 0 0\n")
        # Simulate a connection dying before delivery of the new ticket.
        reader, writer = await asyncio.open_connection("127.0.0.1", int(self.address.split(":")[1]))
        try:
            writer.write(b"RESUME " + owner.token + b"\n")
            self.assertEqual(await asyncio.wait_for(reader.readline(), 2), b"ID 2\n")
            await self.rows(watcher, b"GENERATIONS 1 3 0 0\n")
        finally:
            writer.close()
            await writer.wait_closed()
        await self.rows(watcher, b"GENERATIONS 1 0 0 0\n")
        attempts = await asyncio.gather(*(Client.connect(self.address, resume=owner.token)
                                          for _ in range(2)), return_exceptions=True)
        accepted = [item for item in attempts if isinstance(item, Client)]
        self.clients.extend(accepted)
        self.assertEqual(len(accepted), 1)
        self.assertEqual(sum(isinstance(item, ConnectionRefusedError) for item in attempts), 1)
        fresh = accepted[0]
        self.assertTrue(fresh.slot == 2 and fresh.token != owner.token)
        await fresh.send(0)
        await self.expect("presence.txt", b"2 1 2 0 0")
        await fresh.close()
        await self.expect("roster.txt", b"0")
        # After acknowledgement only the rotated ticket is valid.
        with self.assertRaises(ConnectionRefusedError):
            await Client.connect(self.address, resume=owner.token)
        restored = await fresh.reconnect(self.address)
        self.clients.append(restored)
        self.assertEqual(restored.slot, 2)

    async def test_unconfirmed_exchange_never_extends_hold(self):
        with patch.object(server, "HOLD_SECONDS", .4):
            owner = await Client.connect(self.address, claim=True)
            self.clients.append(owner)
            await owner.send(8)
            await self.expect("presence.txt", b"1 1 0 0 0")
            await owner.close()
            await self.expect("roster.txt", b"0")
            reader, writer = await asyncio.open_connection("127.0.0.1", int(self.address.split(":")[1]))
            try:
                writer.write(b"RESUME " + owner.token + b"\n")
                self.assertEqual(await asyncio.wait_for(reader.readline(), 2), b"ID 1\n")
                await self.expect("presence.txt", b"0 0 0 0 0")
            finally:
                writer.close()
                await writer.wait_closed()
            with self.assertRaises(ConnectionRefusedError):
                await Client.connect(self.address, resume=owner.token)
            self.assertEqual((await self.join()).slot, 1)

    async def test_resume_during_pause_requires_a_new_vote(self):
        survivor = await self.join()
        owner = await Client.connect(self.address, claim=True)
        self.clients.append(owner)
        await survivor.send_extended(32768)
        await owner.send_extended(32769)
        await self.expect("paused.txt", b"1")
        await owner.close()
        await self.expect("roster.txt", b"1")
        await self.expect("input2.txt", b"0 0")
        await survivor.send_extended(32768)
        fresh = await owner.reconnect(self.address)
        self.clients.append(fresh)
        self.assertEqual(fresh.slot, 2)
        await self.expect("paused.txt", b"1")
        fresh.writer.write(b"PAUSE\n")
        # A subscription can be processed before the first input. Assert both
        # edges explicitly, without depending on TCP coalescing.
        await self.rows(fresh, b"PAUSE 1\n")
        await fresh.send(0)
        await self.rows(fresh, b"PAUSE 0\n")
        await self.expect("paused.txt", b"0")
        await self.expect("input2.txt", b"1 0")
        await survivor.send_extended(32768)
        await fresh.send_extended(32768)
        await self.expect("paused.txt", b"1")

    async def test_resume_during_map_load_rejects_old_baseline_and_input(self):
        survivor = await self.join()
        owner = await Client.connect(self.address, claim=True)
        self.clients.append(owner)
        await survivor.send(0)
        await owner.send(32)
        await self.expect("presence.txt", b"3 1 2 0 0")
        self.append(b"OWNERS 7 1 2 0 0\n" + STATE % 7 + WORLD % 7)
        await self.rows(owner, self.route.record, STATE % 7, WORLD % 7)
        await owner.close()
        await self.expect("input2.txt", b"0 0")
        self.route.first = 8
        self.route.record = b"LEVEL 8 Water_10 1 2 3\n"
        fresh = await owner.reconnect(self.address)
        self.clients.append(fresh)
        fresh.writer.write(b"ACTIVE\n")
        await fresh.send(0)
        await self.expect("input2.txt", b"1 0")
        await self.expect("presence.txt", b"3 1 2 0 0")
        self.append(b"OWNERS 8 1 2 0 0\n" + STATE % 8 + WORLD % 8)
        await self.rows(fresh, self.route.record, b"ACTIVE 8 3\n", STATE % 8, WORLD % 8)
        fresh.writer.write(b"INPUT 1 32\n")
        await fresh.send(4)
        await self.expect("input2.txt", b"2 4")

    async def test_gate_is_paired_subscriber_only_and_host_only(self):
        watcher, legacy = await self.join(), await self.join()
        watcher.writer.write(b"GATES\nEGATE 3 1\n")
        await watcher.send(0)
        await self.expect("input1.txt", b"1 0")
        for invalid in (b"2", b"01", b"-1", b"1 0", b"0 "):
            self.assertIsNone(server.frame_key(b"EGATE 1 " + invalid + b"\n"))
        self.append(b"EGATE 1 1\n" + STATE % 1 + WORLD % 1 + b"EGATE 2 0\n"
                    + STATE % 2 + WORLD % 2 + STATE % 3 + WORLD % 3)
        await self.rows(watcher, self.route.record, b"EGATE 1 1\n", STATE % 1, WORLD % 1,
                        b"EGATE 2 0\n", STATE % 2, WORLD % 2, STATE % 3, WORLD % 3)
        await self.rows(legacy, self.route.record, STATE % 1, WORLD % 1, STATE % 2, WORLD % 2,
                        STATE % 3, WORLD % 3)

    async def scene(self, peers, tick, token, *, enter=False):
        scene = b"SCENE %d %d\n" % (tick, token)
        self.append(b"LIFE %d 2 0\n" % tick + scene + STATE % tick + WORLD % tick)
        for peer in peers:
            if enter:
                await self.rows(peer, self.route.record)
            await self.rows(peer, scene, STATE % tick, WORLD % tick)

    async def test_skip_includes_dead_spectator_and_rejects_stale_occurrences(self):
        player, spectator = await self.join(), await self.join()
        for peer in (player, spectator):
            peer.writer.write(b"SCENES\n")
            await peer.send(0)
        await self.expect("roster.txt", b"3")
        await self.scene((player, spectator), 1, 123, enter=True)
        player.writer.write(b"SKIP 1 123\nSKIP 1 123\nSKIP 1 123 2\n")
        spectator.writer.write(b"SKIP 2 123\nSKIP 1 124\n")
        await player.send(0)
        await spectator.send(0)
        await self.expect("input1.txt", b"2 0")
        await self.expect("input2.txt", b"2 0")
        await self.expect("skip.txt", server.NO_SKIP.encode())
        spectator.writer.write(b"SKIP 1 123\n")
        await self.expect("skip.txt", b"1 123 Morb_00 3 1 2 0 0")
        await self.scene((player, spectator), 2, 123)
        await self.expect("skip.txt", b"1 123 Morb_00 3 1 2 0 0")
        await self.scene((player, spectator), 3, 0)
        await self.expect("skip.txt", server.NO_SKIP.encode())
        await self.scene((player, spectator), 4, 123)
        player.writer.write(b"SKIP 1 123\n")
        spectator.writer.write(b"SKIP 4 123\n")
        await player.send(0)
        await self.expect("input1.txt", b"3 0")
        await self.expect("skip.txt", server.NO_SKIP.encode())
        player.writer.write(b"SKIP 4 123\n")
        await self.expect("skip.txt", b"4 123 Morb_00 3 1 2 0 0")
        self.route.first = 5
        await self.expect("skip.txt", server.NO_SKIP.encode())

    async def test_pending_skip_shrinks_but_resume_requires_fresh_votes(self):
        one = await self.join()
        two = await Client.connect(self.address, claim=True)
        self.clients.append(two)
        for peer in (one, two):
            peer.writer.write(b"SCENES\n")
            await peer.send(0)
        await self.expect("roster.txt", b"3")
        await self.scene((one, two), 1, 8, enter=True)
        one.writer.write(b"VOTES\nSKIP 1 8\n")
        await self.rows(one, b"VOTE 1 8 3 1\n")
        await two.close()
        await self.expect("roster.txt", b"1")
        await self.rows(one, b"VOTE 1 8 1 1\n")
        await self.expect("skip.txt", b"1 8 Morb_00 1 1 2 0 0")
        await self.scene((one,), 2, 8)
        await self.expect("skip.txt", b"1 8 Morb_00 1 1 2 0 0")
        new = await Client.connect(self.address, resume=two.token)
        self.clients.append(new)
        new.writer.write(b"SCENES\n")
        await new.send(0)
        await self.expect("roster.txt", b"3")
        await self.expect("skip.txt", server.NO_SKIP.encode())
        await self.rows(one, b"VOTE 2 8 3 0\n")
        await self.scene((one,), 3, 8)
        await self.rows(new, self.route.record, b"SCENE 3 8\n", STATE % 3, WORLD % 3)
        new.writer.write(b"SKIP 3 8\n")
        one.writer.write(b"SKIP 2 8\n")
        await new.send(0)
        await self.expect("input2.txt", b"2 0")
        await self.expect("skip.txt", server.NO_SKIP.encode())
        one.writer.write(b"SKIP 3 8\n")
        await self.expect("skip.txt", b"3 8 Morb_00 3 1 2 0 0")

    async def test_ski_approval_follows_voting_sockets_not_reserved_ids(self):
        await self.check_bound_approval(b"Ski_10")

    async def test_helic_held_reply_requires_resumed_socket_vote(self):
        await self.check_bound_approval(b"Helic_10")

    async def test_batam_held_reply_requires_resumed_socket_vote(self):
        await self.check_bound_approval(b"Batam_20")

    async def test_globox_reunion_requires_resumed_socket_vote(self):
        await self.check_bound_approval(b"GLob_20")

    async def check_bound_approval(self, level):
        self.route.record = b"LEVEL 1 %s\n" % level
        host = await self.join()
        guest = await Client.connect(self.address, claim=True)
        self.clients.append(guest)
        for peer in (host, guest):
            peer.writer.write(b"SCENES\n")
            await peer.send(0)
        await self.expect("roster.txt", b"3")
        await self.scene((host, guest), 1, 8, enter=True)
        for peer in (host, guest):
            peer.writer.write(b"SKIP 1 8\n")
        await self.expect("skip.txt", b"1 8 %s 3 1 2 0 0" % level)
        await self.expect("ski-vote.txt", b"1 8 %s 3 1 2 0 0 1 2 0 0" % level)
        await guest.close()
        await self.expect("roster.txt", b"1")
        await self.scene((host,), 2, 8)
        host.writer.write(b"SKIP 2 8\n")
        await self.expect("skip.txt", b"2 8 %s 1 1 2 0 0" % level)
        await self.expect("ski-vote.txt", b"2 8 %s 1 1 2 0 0 1 0 0 0" % level)
        resumed = await Client.connect(self.address, resume=guest.token)
        self.clients.append(resumed)
        resumed.writer.write(b"SCENES\n")
        await resumed.send(0)
        await self.expect("roster.txt", b"3")
        await self.expect("ski-vote.txt", server.NO_SKIP.encode())
        await self.scene((host,), 3, 8)
        await self.rows(resumed, self.route.record, b"SCENE 3 8\n", STATE % 3, WORLD % 3)
        resumed.writer.write(b"SKIP 3 8\n")
        host.writer.write(b"SKIP 2 8\n")
        await host.send(0)
        await self.expect("input1.txt", b"2 0")
        await self.expect("skip.txt", server.NO_SKIP.encode())
        host.writer.write(b"SKIP 3 8\n")
        await self.expect("skip.txt", b"3 8 %s 3 1 2 0 0" % level)
        await self.expect("ski-vote.txt", b"3 8 %s 3 1 2 0 0 1 3 0 0" % level)

    async def test_ski_rechecks_decision_after_pending_proof_write(self):
        self.route.record = b"LEVEL 1 Ski_10\n"
        host, guest = await self.join(), await self.join()
        for peer in (host, guest):
            peer.writer.write(b"SCENES\n")
            await peer.send(0)
        await self.expect("roster.txt", b"3")
        await self.scene((host, guest), 1, 8, enter=True)
        publish = server.publish
        applied = []
        done = asyncio.Event()

        async def interrupt(path, *args, **kwargs):
            wrote = await publish(path, *args, **kwargs)
            if path.name == "ski-vote.txt" and args[0] != server.NO_SKIP:
                # The route advances while an atomic replace yields.
                self.route.first = 2
            if wrote and path.name == "skip.txt":
                applied.append(args[0])
                done.set()
            return wrote

        with patch.object(server, "publish", interrupt):
            for peer in (host, guest):
                peer.writer.write(b"SKIP 1 8\n")
            await asyncio.wait_for(done.wait(), 2)
            self.assertEqual(applied, [server.NO_SKIP])
            await self.expect("ski-vote.txt", server.NO_SKIP.encode())

    async def test_vote_feedback_is_opt_in_authoritative_and_resets_per_page(self):
        one = await self.join()
        two = await self.join()
        one.writer.write(b"SCENES\nVOTES\n")
        two.writer.write(b"SCENES\n")
        for c in (one, two):
            await c.send(0)
        await self.expect("roster.txt", b"3")
        await self.scene((one,two), 1, 2701131778, enter=True)
        await self.rows(one, b"VOTE 1 2701131778 3 0\n")
        two.writer.write(b"SKIP 1 2701131778\nSKIP 1 2701131778\n")
        await self.rows(one, b"VOTE 1 2701131778 3 2\n")
        await self.scene((one,two), 2, 2701131778)
        one.writer.write(b"SKIP 2 2701131778\n")
        await self.rows(one, b"VOTE 2 2701131778 3 3\n")
        await self.scene((one,two), 3, 2717908995)
        await self.rows(one, b"VOTE 3 2717908995 3 0\n")
        two.writer.write(b"SKIP 2 2701131778\n")
        await self.scene((one,two), 4, 2717908995)
        await two.close()
        await self.rows(one, b"VOTE 4 2717908995 1 0\n")

    async def test_skip_requires_complete_host_pair(self):
        peer = await self.join()
        peer.writer.write(b"SCENES\n")
        await peer.send(0)
        await self.expect("roster.txt", b"1")
        self.append(b"SCENE 1 2\n" + STATE % 1)
        await self.rows(peer, self.route.record, b"SCENE 1 2\n", STATE % 1)
        peer.writer.write(b"SKIP 1 2\n")
        await peer.send(0)
        await self.expect("input1.txt", b"2 0")
        self.append(WORLD % 1)
        await self.rows(peer, WORLD % 1)
        await self.expect("skip.txt", server.NO_SKIP.encode())
        peer.writer.write(b"SKIP 1 2\n")
        await self.expect("skip.txt", b"1 2 Morb_00 1 1 0 0 0")

    async def test_checkpoint_notice_requires_a_new_commit_and_its_playable_world(self):
        watcher, other = await self.join(), await self.join()
        self.route.level = "Morb_00"
        watcher.writer.write(b"SAVED\nTIMED\n")
        await self.rows(watcher, b"TIMED 1\n")
        self.route.saved_tick = 8
        self.append(STATE % 7 + WORLD % 7)
        await self.rows(watcher, self.route.record, STATE % 7, WORLD % 7)
        self.append(STATE % 8 + WORLD % 8)
        await self.rows(watcher, STATE % 8, WORLD % 8, b"SAVED 8 Morb_00\n")
        self.append(STATE % 9 + WORLD % 9)
        await self.rows(watcher, STATE % 9, WORLD % 9)
        await self.rows(other, self.route.record, STATE % 7, WORLD % 7,
                        STATE % 8, WORLD % 8, STATE % 9, WORLD % 9)
        # A late subscription must not advertise a prior checkpoint as new.
        other.writer.write(b"SAVED\nTIMED\n")
        await self.rows(other, b"TIMED 1\n")
        self.append(STATE % 10 + WORLD % 10)
        for peer in (watcher, other):
            await self.rows(peer, STATE % 10, WORLD % 10)
        self.route.saved_tick = 10
        for peer in (watcher, other):
            await self.rows(peer, b"SAVED 10 Morb_00\n")

    async def test_completion_is_subscribed_after_world(self):
        subscriber, regular = await self.join(), await self.join()
        subscriber.writer.write(b"COMPLETE\n")
        await subscriber.send(0)
        await self.expect("input1.txt", b"1 0")
        self.append(STATE % 8 + WORLD % 8)
        await self.rows(subscriber, self.route.record, STATE % 8, WORLD % 8)
        self.route.completion = b"COMPLETE 8 Morb_00 53\n"
        await self.rows(subscriber, self.route.completion)
        await self.rows(regular, self.route.record, STATE % 8, WORLD % 8)

    async def test_submap_request_and_legacy_level_fallback(self):
        peer = await self.join()
        for tick, (suffix, request, entry) in enumerate((
                (b" 255 0 3 65535 0", "Water_10$65535$0", (255, 0, 3, 65535, 0)),
                (b" 0 1 2", "Water_10", (0, 1, 2)),
                (b"", "Water_10", None)), 1):
            self.route.record = b"LEVEL %d Water_10%s\n" % (tick, suffix)
            self.append(STATE % tick + WORLD % tick)
            await asyncio.wait_for(peer.receive(), 2)
            await asyncio.wait_for(peer.receive(), 2)
            self.assertEqual((peer.level, peer.level_request, peer.entry), ("Water_10", request, entry))
        for suffix in (b" 0 1 2 3", b" 0 1 256", b" 1 2 3 65536 0", b" 1 2 3 0 -1", b"$3$4"):
            peer.buffered.append(b"LEVEL 4 Water_10" + suffix + b"\n")
            with self.assertRaises(ValueError):
                await asyncio.wait_for(peer.receive(), 1)
            self.assertEqual((peer.level_tick, peer.level_request), (3, "Water_10"))

    async def test_timed_input_is_negotiated_and_requires_playable_world(self):
        guest, legacy = await self.join(), await self.join()
        guest.writer.write(b"ACTIVE\nTIMED\r\nINPUT 1 4\n")
        await self.rows(guest, b"TIMED 1\n")
        await self.expect("input1.txt", b"1 0")
        legacy.writer.write(b"INPUTT 99 65 1\nINPUTX 1 65\n")
        await self.expect("input2.txt", b"1 65")
        await self.expect("roster.txt", b"3")
        guest.writer.write(b"INPUTT 2 32768 0\n")
        await self.expect("input1.txt", b"2 0")
        self.append(b"OWNERS 1 1 2 0 0\n" + STATE % 1)
        await self.rows(guest, self.route.record, b"ACTIVE 1 3\n", STATE % 1)
        guest.writer.write(b"INPUTT 3 2 1\n")
        await self.expect("input1.txt", b"3 0")
        self.append(WORLD % 1)
        await self.rows(guest, WORLD % 1)
        guest.writer.write(b"INPUTT 4 65536 1\nINPUTT 4 1 4294967296\nINPUTT 4 1024 1\r\n")
        await self.expect("input1.txt", b"4 1024")
        guest.writer.write(b"INPUTT 5 1 2\n")
        await self.expect("input1.txt", b"5 0")
        guest.writer.write(b"INPUTT 6 8 1\nINPUTT 5 1 1\n")
        await self.expect("input1.txt", b"6 8")
        self.append(b"OWNERS 2 99 2 0 0\n" + STATE % 2 + WORLD % 2)
        await self.rows(guest, b"ACTIVE 2 2\n", STATE % 2, WORLD % 2)
        await self.expect("input1.txt", b"6 0")
        guest.writer.write(b"INPUTT 7 8 2\n")
        await self.expect("input1.txt", b"7 0")
        guest.writer.write(b"INPUTX 8 2\n")
        await self.expect("input1.txt", b"8 0")
        await self.rows(legacy, self.route.record, STATE % 1, WORLD % 1, STATE % 2, WORLD % 2)

    async def test_timed_input_expiry_transfer_and_same_map_restart(self):
        guest = await self.join()
        guest.writer.write(b"TIMED\nINPUTT 1 0 0\n")
        await self.rows(guest, b"TIMED 1\n")
        await self.expect("input1.txt", b"1 0")
        self.append(STATE % 1 + WORLD % 1 + STATE % 46 + WORLD % 46)
        await self.rows(guest, self.route.record, STATE % 1, WORLD % 1, STATE % 46, WORLD % 46)
        guest.writer.write(b"INPUTT 2 8 1\n")
        await self.expect("input1.txt", b"2 8")
        self.append(STATE % 47 + WORLD % 47)
        await self.rows(guest, STATE % 47, WORLD % 47)
        await self.expect("input1.txt", b"2 0")
        guest.writer.write(b"INPUTT 3 8 1\n")
        await self.expect("input1.txt", b"3 0")
        guest.writer.write(b"INPUTT 4 8 45\n")  # Never sent, despite being recent.
        await self.expect("input1.txt", b"4 0")
        guest.writer.write(b"INPUTT 5 32768 47\n")
        await self.expect("paused.txt", b"1")
        self.route.first = 48
        await self.expect("paused.txt", b"0")
        guest.writer.write(b"INPUTT 6 4 47\n")
        await self.expect("input1.txt", b"6 0")
        self.route.record = b"LEVEL 48 Water_10\n"
        self.append(STATE % 48 + WORLD % 48)
        await self.rows(guest, self.route.record, STATE % 48, WORLD % 48)
        guest.writer.write(b"INPUTT 7 8 48\n")
        await self.expect("input1.txt", b"7 8")
        # A team wipe retires the old process without changing LEVEL.
        self.assertEqual(await server.drain_world(self.root, self.task), 48)
        await self.expect("input1.txt", b"7 0")
        guest.writer.write(b"INPUTT 8 32768 48\n")
        await self.expect("input1.txt", b"8 0")
        self.append(STATE % 49 + WORLD % 49)
        await self.rows(guest, STATE % 49, WORLD % 49)
        guest.writer.write(b"INPUTT 9 2 49\n")
        await self.expect("input1.txt", b"9 2")

    async def test_platform_records_are_host_only_and_paired_through_baseline(self):
        axes = b"PLATFORM %d 2 1000000,32767,0,0,0,-32767,0 1,0,0,-32767,0,32767,0\r\n"
        self.assertEqual(server.frame_key(axes % 1), (b"PLATFORM", 1))
        self.assertEqual(server.frame_key(b"PLATFORM 1 0\n"), (b"PLATFORM", 1))
        entity = b" 1,32767,0,0,0,-32767,0"
        for invalid in (b"", b"0" + entity, b"1", b"2" + entity * 2, b"1 0,1,1,1,1,1,1",
                        b"1 1000001,1,1,1,1,1,1", b"1 1,0,0,0,0,1", b"1 1,1,2,3,4,5,6,7",
                        b"1 1,32768,0,0,0,1,0", b"1 1,-32768,0,0,0,1,0", b"1 1,0,0,0,0,1,0.5",
                        b"1 1,0,0,0,0,1,NaN", b"1 1,0,0,0,0,1,--1"):
            self.assertIsNone(server.frame_key(b"PLATFORM 1 " + invalid + b"\n"), invalid)
        many = b"".join(b" %d,1,2,3,4,5,6" % n for n in range(1, 161))
        self.assertEqual(server.frame_key(b"PLATFORM 1 160" + many + b"\n"), (b"PLATFORM", 1))
        self.assertIsNone(server.frame_key(b"PLATFORM 1 161" + many + b" 161,1,2,3,4,5,6\n"))
        legacy = await self.join()
        self.append(STATE % 1 + axes % 1 + WORLD % 1)
        await self.rows(legacy, self.route.record, STATE % 1, WORLD % 1)
        guest = await self.join()
        guest.writer.write(b"PLATFORMS\r\nBASELINE\n")
        await self.rows(guest, self.route.record, STATE % 1, axes % 1, WORLD % 1)
        guest.writer.write(b"PLATFORM 2 1" + entity + b"\n")
        await guest.send(0)
        await self.expect("input2.txt", b"1 0")
        # A future companion, late row, or duplicate must never escape or
        # prevent the next correctly paired row from being delivered.
        self.append(axes % 2 + STATE % 2 + axes % 99 + WORLD % 2 + axes % 2)
        self.append(STATE % 3 + axes % 3 + b"PLATFORM 3 0\n" + WORLD % 3)
        await self.rows(guest, STATE % 2, WORLD % 2, STATE % 3, axes % 3, WORLD % 3)
        await self.rows(legacy, STATE % 2, WORLD % 2, STATE % 3, WORLD % 3)

    async def test_vehicle_needs_current_pilot_and_passenger_owners(self):
        self.route.record = b"LEVEL 1 Astro_10\n"
        pilot, passenger = await self.join(), await self.join()
        passenger.writer.write(b"ACTIVE\nVEHICLE\n")
        await pilot.send(0)
        await passenger.send(0)
        await self.expect("drivers.txt", b"3 1 2 0 0 1 2 0 0")
        vehicle = b"VEHICLE %d 14 11 13 2 1 %d 2 0 0 1 32767 0 0 0 32767 0 0 3 3\n"
        def frame(tick, owner):
            return (vehicle % (tick, owner) + b"OWNERS %d 1 2 0 0\n" % tick +
                    STATE % tick + WORLD % tick)
        self.append(frame(1, 7) + frame(2, 1))
        await self.rows(passenger, self.route.record, b"ACTIVE 1 3\n", STATE % 1, WORLD % 1,
                        b"ACTIVE 2 3\n", vehicle % (2, 1), STATE % 2, WORLD % 2)
        await pilot.close()
        await self.expect("drivers.txt", b"2 0 2 0 0 0 2 0 0")
        replacement = await self.join()
        await replacement.send(0)
        await self.expect("drivers.txt", b"3 3 2 0 0 3 2 0 0")
        replacement.writer.write(b"ACTIVE\nVEHICLE\nBASELINE\n")
        await self.rows(replacement, self.route.record, b"ACTIVE 2 2\n", STATE % 2, WORLD % 2)
        self.append(frame(3, 1))
        await self.rows(passenger, b"ACTIVE 3 2\n", STATE % 3, WORLD % 3)

    async def test_platform_passengers_opt_in_on_live_and_baseline(self):
        axes = b"PLATFORM %d 2 2,32767,0,0,0,-32767,0,R5 3,0,0,-32767,0,32767,0,R10\r\n"
        plain = axes.replace(b",R5", b"").replace(b",R10", b"")
        self.assertEqual(server.frame_key(axes % 1), (b"PLATFORM", 1))
        for invalid in (b"R1", b"R05", b"R16", b"R-1", b"R", b"R3,R2", b"r6"):
            self.assertIsNone(server.frame_key((axes % 1).replace(b"R10", invalid)), invalid)
        old = await self.join()
        old.writer.write(b"PLATFORMS\n")
        await old.send(0)
        await self.expect("input1.txt", b"1 0")
        self.append(STATE % 1 + axes % 1 + WORLD % 1)
        await self.rows(old, self.route.record, STATE % 1, plain % 1, WORLD % 1)
        new = await self.join()
        new.writer.write(b"PLATFORMS\nRIDERS\r\nBASELINE\n")
        await self.rows(new, self.route.record, STATE % 1, axes % 1, WORLD % 1)
        self.append(STATE % 2 + axes % 2 + WORLD % 2 + STATE % 3 + plain % 3 + WORLD % 3)
        for client, expected in ((old, plain), (new, axes)):
            await self.rows(client, STATE % 2, expected % 2, WORLD % 2, STATE % 3, plain % 3, WORLD % 3)
        await old.close()
        self.append(STATE % 4 + axes % 4 + WORLD % 4)
        await self.rows(new, STATE % 4, axes % 4, WORLD % 4)
        late = await self.join()
        late.writer.write(b"PLATFORMS\nBASELINE\n")
        await self.rows(late, self.route.record, STATE % 4, plain % 4, WORLD % 4)

    async def test_resume_before_the_first_heartbeat_retains_actor_and_lease(self):
        first = await Client.connect(self.address, claim=True)
        self.clients.append(first)
        other = await self.join()
        await other.send(0)
        await self.expect("presence.txt", b"2 1 2 0 0")
        old = first.token
        fresh = await first.reconnect(self.address)
        self.clients.append(fresh)
        self.assertNotEqual(old, fresh.token)
        self.assertEqual((fresh.slot, fresh.seq), (1, 0))
        fresh.writer.write(b"ACTIVE\n")
        await fresh.send(0)
        await self.expect("presence.txt", b"3 1 2 0 0")
        self.append(b"OWNERS 1 1 2 0 0\n" + STATE % 1 + WORLD % 1)
        await self.rows(fresh, self.route.record, b"ACTIVE 1 3\n", STATE % 1, WORLD % 1)

    async def test_late_pickup_baseline_keeps_credit_array_and_actor_together(self):
        self.route.record = b"LEVEL 1 Water_10\n"
        def frame(tick):
            # Lum 44 changed World[42][5] and World[45] on the same host
            # tick it became inactive. Credit is a snapshot, never a delta.
            words = [0] * 45
            words[5], words[32], words[33] = 32, 12, 12
            return (b"CREDIT %d 1 0 1\n" % tick, b"FLAGS %d 0 0 0 0 0 0 0\n" % tick,
                    b"CELLS %d " % tick + " ".join(map(str, words)).encode() + b"\n",
                    STATE % tick, b"WORLD %d 4 5 1 0 44,Lums,Alw_Lums_Model,43,0,0,-135.59,-202.906,-71.0089\n" % tick)

        first = await self.join()
        first.writer.write(b"CREDITS\nFLAGS\nCELLS\n")
        await first.send(0)
        await self.expect("input1.txt", b"1 0")
        complete, following = frame(771), frame(772)
        self.append(b"".join(complete + following[:3]))
        await self.rows(first, self.route.record, *complete)
        late = await self.join()
        late.writer.write(b"CREDITS\nFLAGS\nCELLS\nBASELINE\n")
        await self.rows(late, self.route.record, *complete)
        # A stale pre-award observation cannot replace the accepted cells
        # or re-activate a consumed collectible on either peer.
        self.append(b"CREDIT 770 0 0 -1\nFLAGS 770 0 0 255 0 0 0 0\n" +
                    b"CELLS 770 " + b"0 " * 44 + b"0\n" + b"".join(following[3:]))
        for peer in (first, late):
            await self.rows(peer, *following)

    async def test_registered_world_cells_are_bounded_host_only_and_opt_in(self):
        flags = b"FLAGS %d 0 1 2 3 0 0 8\n"
        cells = b"CELLS %d " + b"0 " * 43 + b"2147483648 4294967295\r\n"
        self.assertEqual(server.frame_key(cells % 1), (b"CELLS", 1))
        for invalid in (b"", b"0 " * 43 + b"0", b"0 " * 45 + b"0", b"0 " * 44 + b"-1",
                        b"0 " * 44 + b"4294967296", b"0 " * 44 + b"00000000001"):
            self.assertIsNone(server.frame_key(b"CELLS 1 " + invalid + b"\n"), invalid)
        legacy = await self.join()
        legacy.writer.write(b"FLAGS\n")
        await legacy.send(0)
        await self.expect("input1.txt", b"1 0")
        self.append(flags % 1 + cells % 1 + STATE % 1 + WORLD % 1)
        await self.rows(legacy, self.route.record, flags % 1, STATE % 1, WORLD % 1)
        guest = await self.join()
        guest.writer.write(b"CELLS\r\nFLAGS\nBASELINE\n")
        await self.rows(guest, self.route.record, flags % 1, cells % 1, STATE % 1, WORLD % 1)
        self.append(cells % 2 + STATE % 3 + cells % 3 + WORLD % 3)
        await self.rows(guest, STATE % 3, WORLD % 3)
        self.append(cells % 4 + cells % 4 + STATE % 4 + WORLD % 4)
        await self.rows(guest, cells % 4, STATE % 4, WORLD % 4)
        guest.writer.write(cells % 5)  # Host rows exceed the inbound control limit.
        with suppress(ConnectionResetError):
            self.assertEqual(await asyncio.wait_for(guest.reader.readline(), 2), b"")
        self.append(STATE % 5 + WORLD % 5)
        await self.rows(legacy, STATE % 3, WORLD % 3, STATE % 4, WORLD % 4, STATE % 5, WORLD % 5)
        self.assertNotIn(cells % 5, (self.root / "world.txt").read_bytes())

    async def test_progress_flags_are_host_only_paired_and_opt_in(self):
        legacy = await self.join()
        flags = b"FLAGS %d 4294967295 1 255 0 0 1 12\n"
        self.assertEqual(server.frame_key(flags % 1), (b"FLAGS", 1))
        for invalid in (b"0 1 255 0 2 0 0", b"0 0 0 256 0 1 0", b"1 0 0 0 0 0",
                        b"1 0 0 0 0 0 4294967296", b"1 -1 0 0 1 1 0", b"1 0 0 0 0 0 1 2"):
            self.assertIsNone(server.frame_key(b"FLAGS 1 " + invalid + b"\n"))
        self.append(flags % 1 + STATE % 1 + WORLD % 1)
        await self.rows(legacy, self.route.record, STATE % 1, WORLD % 1)
        fresh = await self.join()
        fresh.writer.write(b"FLAGS\r\nBASELINE\n")
        await self.rows(fresh, self.route.record, flags % 1, STATE % 1, WORLD % 1)
        fresh.writer.write(flags % 3)
        await fresh.send(0)
        await self.expect("input2.txt", b"1 0")
        self.append(flags % 2 + STATE % 3 + WORLD % 3)
        for peer in (legacy, fresh):
            await self.rows(peer, STATE % 3, WORLD % 3)
        self.append(flags % 4 + STATE % 4 + WORLD % 4)
        await self.rows(legacy, STATE % 4, WORLD % 4)
        await self.rows(fresh, flags % 4, STATE % 4, WORLD % 4)

    async def test_last_disconnect_unfreezes(self):
        peer = await self.join()
        await peer.send_extended(32769)
        await self.expect("paused.txt", b"1")
        await peer.close()
        await self.expect("paused.txt", b"0")
        await self.expect("roster.txt", b"0")


class OfflinePeers(unittest.TestCase):
    def setUp(self):
        if not __package__:
            import sys
            sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
        from qa import peer_check
        self.check = peer_check
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def create(self, role):
        def write(path, data):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

        root = self.root / role
        tree = root / self.check.ROLES[role]
        installed = self.check.ROOT / tree.name
        game = root / "PrivateLocation"
        levels = game / "Data/World/Levels"
        write(tree / "local.json", json.dumps({"gog": str(game / "Rayman2.exe")}).encode())
        line = b"shared\n" if role == "host" else b"shared\r\n"
        for name in self.check.PROTOCOL:
            write(root / "net" / name, line)
        # Exercise the installed sources and patch bundle without editing the installation.
        for name in self.check.COPIES:
            write(root / name, (self.check.ROOT / name).read_bytes())
        for folder in ("include", "src"):
            for path in self.check.source_files(installed / "Rayman2.exe" / folder):
                write(tree / path.relative_to(installed), path.read_bytes())
        if role == "guest":
            gl = "GliGL3vf.dll/src/oso_wgl.c"
            write(tree / gl, (installed / gl).read_bytes())
            write(root / "wgl/oso_wgl.c", (self.check.ROOT / "wgl/oso_wgl.c").read_bytes())
            write(tree / "build/Release/DLL/GliGL3vf.dll", b"renderer")
        write(tree / "build/Release/Rayman2.exe", role.encode())
        for name in self.check.SHARED:
            write(levels / name, b"common")
        for ext in self.check.MAP_TYPES:
            write(levels / "Water_10" / ("Water_10" + ext), b"level")
        return root

    def test_offline_match_ignores_renderer_paths_preferences_and_saves(self):
        host, guest = self.create("host"), self.create("guest")
        code = self.check.fingerprint("host", host)
        self.assertRegex(code, r"^oso1(?:-[0-9a-f]{24}){3}$")
        private = [guest / "profile-player.txt", guest / "progress.json",
                   guest / "PrivateLocation/ubi.ini",
                   guest / "PrivateLocation/Data/World/Levels/Water_10/save.sna"]
        for path in private:
            path.write_bytes(b"must remain unread")
        original = Path.open

        def checked(path, *args, **kwargs):
            self.assertNotIn(path, private)
            return original(path, *args, **kwargs)

        result = StringIO()
        with patch.object(Path, "open", checked), redirect_stdout(result):
            self.assertEqual(self.check.main(["guest", "--compare", code], root=guest), 0)
        self.assertNotIn("PrivateLocation", result.getvalue())

    def test_offline_mismatch_locates_changed_group_without_importing_peer_data(self):
        guest = self.create("guest")
        code = self.check.fingerprint("guest", guest)
        (guest / "PrivateLocation/Data/World/Levels/Water_10/Water_10.sna").write_bytes(b"other")
        self.assertEqual(self.check.differences(self.check.fingerprint("guest", guest), code),
                         ["installed level data"])
        (guest / "net/protocol.py").write_bytes(b"other")
        # A different valid remote code can disagree in all three groups.
        # Local native drift must instead prevent a code from being issued.
        code = code[:-1] + ("1" if code[-1] == "0" else "0")
        result = StringIO()
        with redirect_stdout(result):
            self.assertEqual(self.check.main(["guest", "--compare", code], root=guest), 1)
        self.assertIn("Different installed level data, relay protocol, native co-op code", result.getvalue())
        with self.assertRaises(self.check.CheckError):
            self.check.differences(code, "../path")

    def test_offline_installed_life_and_ai_hooks_match_across_roles(self):
        guest = self.create("guest")
        src = guest / "client/Rayman2.exe/src"
        original = guest / "life/oso_life.h"
        original.parent.mkdir(exist_ok=True)
        original.write_bytes(b"before checkpoint hook")
        code = self.check.fingerprint("guest", guest)
        for name in ("oso_life.h", "AI/Intell.c", "AI/Keyword.c", "app/regress.c",
                     "GAM/Basic.c", "GAM/GamSave.c", "GAM/GAM_advset.c",
                     "GAM/Objinit.c", "HIE/HieDraw.c"):
            with self.subTest(hook=name):
                self.assertRefusedChange("guest", guest, src / name)
        for name in ("campaign/oso_ai_watch.h", "menu/oso_menu.h",
                     "menu/oso_destination.h", "combat/combat_policy.h"):
            with self.subTest(name=name):
                source = guest / name
                self.assertRefusedChange("guest", guest, source, authored=True)
        self.assertEqual(self.check.fingerprint("guest", guest), code)

    def assertRefusedChange(self, role, root, source, *, authored=False):
        tree = root / self.check.ROLES[role]
        exe = tree / "build/Release/Rayman2.exe"
        original = source.read_bytes()
        try:
            source.write_bytes(b"changed")
            exe.write_bytes(b"rebuilt")
            if authored:
                with self.assertRaisesRegex(self.check.CheckError, "Native sources changed"):
                    self.check.fingerprint(role, root)
            else:
                with self.assertRaisesRegex((self.check.CheckError, ValueError),
                                            "Unexpected native source inventory|Postimage mismatch"):
                    self.check.fingerprint(role, root)
        finally:
            source.write_bytes(original)
            exe.write_bytes(b"rebuilt")

    def test_offline_every_packaged_relay_module_affects_the_code(self):
        from qa.private_build import NET
        modules = [name + ".py" for name in NET]
        self.assertCountEqual(self.check.PROTOCOL, modules)
        guest = self.create("guest")
        code = self.check.fingerprint("guest", guest)
        for name in modules:
            with self.subTest(module=name):
                (guest / "net" / name).write_bytes(b"changed")
                changed = self.check.fingerprint("guest", guest)
                self.assertEqual(self.check.differences(code, changed), ["relay protocol"])
                code = changed

    def test_offline_jano_and_earth_copies_in_both_roles(self):
        for role, folder in self.check.ROLES.items():
            root = self.create(role)
            tree = root / folder
            code = self.check.fingerprint(role, root)
            for name in ("campaign/oso_jano_travel.h", "world/oso_earth_animation.h"):
                with self.subTest(role=role, header=name):
                    self.assertIn(name, self.check.COPIES)
                    self.assertRefusedChange(role, root, root / name, authored=True)
                    installed = tree / "Rayman2.exe/src" / Path(name).name
                    original = (root / name).read_bytes()
                    (root / name).write_bytes(b"changed")
                    self.assertRefusedChange(role, root, installed)
                    (root / name).write_bytes(original)
            self.assertEqual(self.check.fingerprint(role, root), code)

    def test_offline_wrong_role_and_equal_native_drift_are_refused(self):
        roots = {role: self.create(role) for role in self.check.ROLES}
        engines = {role: root / self.check.ROLES[role] / "Rayman2.exe"
                   for role, root in roots.items()}
        code = self.check.fingerprint("host", roots["host"])
        self.assertEqual(self.check.fingerprint("guest", roots["guest"]), code)
        spare = self.root / "spare"
        for swapped in (True, False):
            engines["host"].rename(spare)
            engines["guest"].rename(engines["host"])
            spare.rename(engines["guest"])
            for role, root in roots.items():
                if swapped:
                    with self.assertRaisesRegex(ValueError, "Postimage mismatch"):
                        self.check.fingerprint(role, root)
                else:
                    self.assertEqual(self.check.fingerprint(role, root), code)
        for role in roots:
            (engines[role] / "src/oso.h").write_bytes(b"same drift")
            (engines[role].parent / "build/Release/Rayman2.exe").write_bytes(b"rebuilt")
        for role, root in roots.items():
            output = StringIO()
            with redirect_stdout(output), redirect_stderr(StringIO()):
                self.assertEqual(self.check.main([role, "--compare", code], root=root), 2)
            self.assertEqual(output.getvalue(), "")

    def test_offline_stale_build_and_missing_assets_are_inconclusive(self):
        import os

        guest = self.create("guest")
        code = self.check.fingerprint("guest", guest)
        dll = guest / "client/build/Release/DLL/GliGL3vf.dll"
        os.utime(dll, (946684800, 946684800))
        with self.assertRaisesRegex(self.check.CheckError, "stale"):
            self.check.fingerprint("guest", guest)
        dll.write_bytes(b"rebuilt")
        self.assertEqual(self.check.fingerprint("guest", guest), code)

        root = self.create("host")
        code = self.check.fingerprint("host", root)
        exe = root / "patched/build/Release/Rayman2.exe"
        os.utime(exe, (946684800, 946684800))
        with self.assertRaisesRegex(self.check.CheckError, "stale"):
            self.check.fingerprint("host", root)
        exe.write_bytes(b"rebuilt")
        self.assertEqual(self.check.fingerprint("host", root), code)
        missing = root / "PrivateLocation/Data/World/Levels/Fix.sna"
        missing.unlink()
        with self.assertRaises(FileNotFoundError) as caught:
            self.check.fingerprint("host", root)
        self.assertEqual(Path(caught.exception.filename), missing)
        result = StringIO()
        with redirect_stderr(result):
            self.assertEqual(self.check.main(["host"], root=root), 2)
        self.assertNotIn("PrivateLocation", result.getvalue())


if __name__ == "__main__":
    unittest.main()
