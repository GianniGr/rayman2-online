"""Run python -B net/test_net.py. OSO_DIR is a fixture, no game executable needed."""
import asyncio
import tempfile
import unittest
from contextlib import suppress
from pathlib import Path

if __package__:
    from . import server
    from .client import Client
    from .protocol import endpoint, frame_key
else:
    import server
    from client import Client
    from protocol import endpoint, frame_key


class Cases(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.world = self.root / "world.txt"
        self.world.write_bytes(b"STATE 99 0 0 0 0 0 0 0\n")
        future = asyncio.get_running_loop().create_future()
        self.task = asyncio.create_task(server.serve(self.root, 0, ready=future.set_result))
        self.clients = []
        self.address = "127.0.0.1:%d" % await asyncio.wait_for(future, 3)

    async def asyncTearDown(self):
        self.task.cancel()
        with suppress(asyncio.CancelledError):
            await self.task
        for client in self.clients:
            await client.close()
        for i in [1, 2]:
            self.assertEqual(self.control(i), (0, 0))
        self.temp.cleanup()

    async def join(self):
        player = await Client.connect(self.address)
        self.clients.append(player)
        return player

    def control(self, i):
        return tuple(map(int, (self.root / f"input{i}.txt").read_bytes().split()))

    async def expect(self, i, *values):
        # Windows asyncio may wake a 10 ms sleep before the next 15.6 ms
        # clock tick. Bound this wait by elapsed time, not wake-up count.
        loop = asyncio.get_running_loop()
        deadline = loop.time() + 1
        while loop.time() < deadline:
            if self.control(i) == values:
                return
            await asyncio.sleep(.02)
        self.assertEqual(self.control(i), values)

    async def test_roles_release_and_rejoin(self):
        one, two = await self.join(), await self.join()
        self.assertEqual((one.slot, two.slot), (1, 2))
        with self.assertRaises(ConnectionRefusedError):
            await self.join()
        await one.send(17)
        await two.send(40)
        await self.expect(1, 1, 17)
        await self.expect(2, 1, 40)
        await one.close()
        await self.expect(1, 0, 0)
        new = await self.join()
        self.assertEqual(new.slot, 1)
        await two.send(40)  # refresh across a potentially slow reconnect
        await new.send(63)
        await self.expect(1, 1, 63)
        await self.expect(2, 2, 40)

    async def test_authority_framing_and_sequence(self):
        one, two = await self.join(), await self.join()
        await one.send(4)
        await two.send(8)
        await self.expect(1, 1, 4)
        await self.expect(2, 1, 8)
        two.writer.write(b"ID 1\nINPUT 1 4\nINPUT 0 1\nINPUT 2 64\nINPUT 2 -1\n"
                         b"INPUT 3 2 1\nINPUT 2147483648 8\nSTATE 99 0 0 0 0 0 0 0\n"
                         b"WORLD 50 0 0 0 0\nINPUT 2 ")
        await asyncio.sleep(.05)
        self.assertEqual(self.control(1), (1, 4))
        self.assertEqual(self.control(2), (1, 8))
        self.assertEqual(self.world.read_bytes(), b"STATE 99 0 0 0 0 0 0 0\n")
        two.writer.write(b"48\r\n")
        await self.expect(2, 2, 48)
        two.writer.write(b"INPUT 2147483647 55\n")
        await self.expect(2, 2147483647, 55)
        two.writer.write(b"0" * 65)
        await self.expect(2, 0, 0)

    async def test_timeout_and_replay(self):
        one = await self.join()
        await one.send(8)
        await self.expect(1, 1, 8)
        await self.expect(1, 0, 0)
        one.writer.write(b"INPUT 1 2\n")
        await asyncio.sleep(.05)
        self.assertEqual(self.control(1), (0, 0))
        await one.send(32)
        await self.expect(1, 2, 32)
        with self.assertRaises(EOFError):
            await asyncio.wait_for(one.receive(), server.DROP_AFTER + 1)
        await self.expect(1, 0, 0)
        self.assertEqual((await self.join()).slot, 1)

    async def test_shutdown_fin_stops_heartbeats_after_last_pair(self):
        peers = [await self.join(), await self.join()]
        errors = []
        loop = asyncio.get_running_loop()
        previous = loop.get_exception_handler()

        def capture(loop, context):
            errors.append(context)
            if previous:
                previous(loop, context)
            else:
                loop.default_exception_handler(context)

        async def heartbeat(peer):
            while True:
                try:
                    await peer.send_extended(0)
                except ConnectionError:
                    return
                await asyncio.sleep(.01)

        async def consume(peer):
            self.assertTrue((await peer.receive()).startswith("STATE 1 "))
            self.assertTrue((await peer.receive()).startswith("WORLD 1 "))
            with self.assertRaises(EOFError):
                await peer.receive()
            self.assertTrue(peer.writer.is_closing())
            with self.assertRaises(ConnectionError):
                await peer.send(0)
            await peer.close()

        loop.set_exception_handler(capture)
        tasks = [asyncio.create_task(fn(peer)) for peer in peers for fn in (heartbeat, consume)]
        try:
            with self.world.open("ab", buffering=0) as out:
                out.write(b"STATE 1 1 2 3 1 4 5 6\nWORLD 1 10 5 0 0\n")
            await server.drain_world(self.root, self.task)
            self.task.cancel()
            with suppress(asyncio.CancelledError):
                await self.task
            await asyncio.wait_for(asyncio.gather(*tasks), 2)
            self.assertEqual(errors, [])
        finally:
            loop.set_exception_handler(previous)
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)

    async def test_partial_oversize_stale_and_world(self):
        one, two = await self.join(), await self.join()
        state = b"STATE 1 2.45 -3e-4 0 1 7 8 9"
        world = b"WORLD 1 10 5 1 0 21,Lum_1,Yellow,2,0,0,1.5,2,-1"
        with self.world.open("ab", buffering=0) as out:
            out.write(state)
            await asyncio.sleep(.05)
            out.write(b"\r\n" + state + b"\n" + b"Q" * 8200 + b"\n")
            out.write(b"STATE 2 1e500 0 0 1 0 1 0\nWORLD 1 10 10 1 0\n")
            out.write(world + b"\n")
        for client in [one, two]:
            for record in [state, world]:
                self.assertEqual(await asyncio.wait_for(client.receive(), 1), record.decode())

    async def test_client_rejections(self):
        player = await self.join()
        for mask in [-1, 64, True, 2.0, "4"]:
            with self.assertRaises(ValueError):
                await player.send(mask)
        self.assertEqual(player.seq, 0)
        for address in ["127.0.0.1:0", "127.0.0.1:65536", "12", "foo:80", "::", "127.0.0.1:"]:
            with self.assertRaises(ValueError):
                endpoint(address)
        for row in [b"STATE 1 0 2 3 4 5 6 7\n", b"STATE 0 0 2 3 0 5 6 7\n",
                    b"WORLD 1 10 5 1 0 1,a,b,0,1,1,x,0,0\n", b"ID 1\n",
                    b"WORLD 1 10 5 2 0 1,a,b,0,1,1,0,0,0 1,c,d,0,1,1,1,2,3\n"]:
            self.assertIsNone(frame_key(row))

    async def test_roster_subscription(self):
        async def expect(player, mask):
            line = await asyncio.wait_for(player.reader.readline(), 1)
            self.assertEqual(line, f"ROSTER {mask}\n".encode())
            for slot in (1, 2):
                if mask & (1 << (slot - 1)):
                    record = await asyncio.wait_for(player.reader.readline(), 1)
                    self.assertEqual(record, f"NAME {slot} Player {slot}\n".encode())

        one = await self.join()
        one.writer.write(b"ROS")
        one.writer.write(b"TER\nINPUT 1 4\n")
        await expect(one, 1)
        await self.expect(1, 1, 4)
        two = await self.join()
        await expect(one, 3)
        # A regular diagnostic client must still see STATE first.
        with self.world.open("ab", buffering=0) as out:
            out.write(b"STATE 1 1 2 3 0 0 0 0\n")
        for player in [one, two]:
            self.assertEqual(await asyncio.wait_for(player.receive(), 1), "STATE 1 1 2 3 0 0 0 0")
        two.writer.write(b"ROSTER\r\nROSTER 1\nROSTER\n")
        await expect(two, 3)
        with self.assertRaises(ConnectionRefusedError):
            await self.join()
        await one.close()
        await expect(two, 2)
        replacement = await self.join()
        await expect(two, 3)
        replacement.writer.write(b"ROSTER\n")
        await expect(replacement, 3)
        await two.close()
        await expect(replacement, 1)

    def test_staggered_respawn_clocks(self):
        line = b"LIFE 42 10 0 3 0 9\n"
        self.assertEqual(frame_key(line), (b"LIFE", 42))
        for seat, seconds in enumerate((3, 3, 3, 9), 1):
            self.assertEqual(server.life_for_slot(line, seat), b"LIFE 42 10 %d\n" % seconds)
        self.assertIsNone(frame_key(b"LIFE 42 10 0 3 0 11\n"))
        self.assertIsNone(frame_key(b"LIFE 42 10 0 3 0\n"))
        self.assertEqual(server.life_for_slot(b"LIFE 43 0 0 0 0 0\n", 3), b"LIFE 43 0 0\n")
        self.assertEqual(server.life_for_slot(b"LIFE 44 2 7\r\n", 2), b"LIFE 44 2 7\r\n")

    async def test_life_paired_subscriber_only(self):
        game, legacy = await self.join(), await self.join()
        game.writer.write(b"ROSTER\nLIFE 1 1 9\n")
        for line in (b"ROSTER 3", b"NAME 1 Player 1", b"NAME 2 Player 2"):
            self.assertEqual(await asyncio.wait_for(game.reader.readline(), 1), line + b"\n")
        state = b"STATE %d 1 2 3 1 4 5 6\n"
        with self.world.open("ab", buffering=0) as out:
            out.write(b"LIFE 1 3 10\nLIFE 1 2 5\n")
            await asyncio.sleep(.05)
            out.write(state % 1 + b"LIFE 1 2 4\nLIFE 2 16 1\nLIFE 2 1 11\n" + state % 2)
            out.write(b"LIFE 3 0 0\r\n" + state % 3 + b"LIFE 4 2 5\n" + state % 5)
        for tick in (1, 2, 3, 5):
            if tick in (1, 3):
                expected = b"LIFE 1 3 10\n" if tick == 1 else b"LIFE 3 0 0\r\n"
                self.assertEqual(await asyncio.wait_for(game.reader.readline(), 1), expected)
            for client in (game, legacy):
                self.assertEqual(await asyncio.wait_for(client.reader.readline(), 1), state % tick)

    async def test_credits_are_host_only_paired_and_opt_in(self):
        game, legacy = await self.join(), await self.join()
        game.writer.write(b"CREDITS\nCREDIT 1 4 2 98\nINPUT 1 0\n")
        await self.expect(1,1,0)
        state = b"STATE %d 1 2 3 1 4 5 6\n"
        with self.world.open("ab",buffering=0) as out:
            out.write(b"LIFE 1 0 0\nCREDIT 1 0 0 ")
            await asyncio.sleep(.04)
            out.write(b"-1\n"+state%1+b"CREDIT 1 2 2 2\nCREDIT 2 1 0 1\n"+state%3)
            out.write(b"CREDIT 4 2 0 1\nCREDIT 4 2 0 2\n"+state%4)
        for row in (b"CREDIT 1 0 0 -1\n",state%1,state%3,b"CREDIT 4 2 0 1\n",state%4):
            self.assertEqual(await asyncio.wait_for(game.reader.readline(),1),row)
        for t in (1,3,4):
            self.assertEqual(await asyncio.wait_for(legacy.reader.readline(),1),state%t)

    async def test_party_counts_connected_players_not_input_or_life(self):
        async def expect(n):
            for _ in range(100):
                if (self.root/"party.txt").read_text().strip()==str(n):return
                await asyncio.sleep(.01)
            self.fail("Unexpected party size")
        one,two = await self.join(),await self.join()
        await one.send(0)
        await expect(1)
        await two.send(0)
        await expect(2)
        two.writer.write(b"PARTY 4\nLIFE 1 1 0\n")
        await asyncio.sleep(.42)
        await expect(2)
        await two.close()
        await expect(1)

    async def test_health_is_per_tick_and_per_subscriber(self):
        game, legacy = await self.join(), await self.join()
        game.writer.write(b"HEALTH\nMAXHP 1 255 255\nINPUT 1 0\n")
        await self.expect(1,1,0)
        state = b"STATE %d 1 2 3 1 4 5 6\n"
        with self.world.open("ab",buffering=0) as out:
            out.write(b"MAXHP 1 30 18\n"+state%1+b"MAXHP 2 -1 30\nMAXHP 2 256 255\n"+state%2)
        self.assertEqual(await asyncio.wait_for(game.reader.readline(),1),b"MAXHP 1 30 18\n")
        for client in (game,legacy):
            for t in (1,2):
                self.assertEqual(await asyncio.wait_for(client.reader.readline(),1),state%t)

    async def test_scene_is_paired_optional_and_server_only(self):
        game, legacy = await self.join(), await self.join()
        game.writer.write(b"SCENES\nSCENE 1 77\nINPUT 1 0\n")
        await self.expect(1,1,0)
        state = b"STATE %d 1 2 3 1 4 5 6\n"
        with self.world.open("ab", buffering=0) as out:
            out.write(state%1 + b"SCENE 2 33\n" + state%2 + b"SCENE 3 0\n" + state%3)
        for expected in [state%1, b"SCENE 2 33\n", state%2, b"SCENE 3 0\n", state%3]:
            self.assertEqual(await asyncio.wait_for(game.reader.readline(),1),expected)
        for tick in (1,2,3):
            self.assertEqual(await asyncio.wait_for(legacy.reader.readline(),1),state%tick)
        for fields in (b"-1", b"4294967296", b"", b"1 0"):
            self.assertIsNone(frame_key(b"SCENE 1 "+fields+b"\n"))

    async def test_extra_is_optional_host_only_and_paired(self):
        game, legacy = await self.join(), await self.join()
        state = b"STATE %d 1 2 3 1 4 5 6\n"
        extra = b"EXTRA %d 12 1.5 2 -3 4 6 5 6 7 0 8\n"
        game.writer.write(b"EX")
        game.writer.write(b"TRA\r\nSCENES\n" + extra % 1 + b"INPUT 1 0\n")
        await self.expect(1, 1, 0)
        with self.world.open("ab", buffering=0) as out:
            out.write(state % 1 + extra % 1 + extra % 2 + state % 3)
            out.write(extra % 4 + extra % 4 + b"SCENE 4 9\n" + state % 4)
        for line in (state % 1, state % 3, b"SCENE 4 9\n", extra % 4, state % 4):
            self.assertEqual(await asyncio.wait_for(game.reader.readline(), 1), line)
        for tick in (1, 3, 4):
            self.assertEqual(await asyncio.wait_for(legacy.reader.readline(), 1), state % tick)

    def test_native_movement_bounds(self):
        prefix = b"KEYS 123 0 1 32 32767"
        yaw = b" 0 1 65535 65536"
        anim = b" 0 1 0 4294967295"
        for line in (prefix, prefix + yaw, prefix + yaw + anim):
            self.assertEqual(frame_key(line + b"\n"), (b"KEYS", 123))
        for line in (prefix + b" 0", prefix + b" 0 0 0 65537", prefix + yaw + b" 0 0 0 4294967296",
                     prefix.replace(b"32767", b"32768"), prefix.replace(b"32767", b"-1")):
            self.assertIsNone(frame_key(line + b"\n"))

    def test_extra_and_life_bounds(self):
        zero = b"0 0 0 0 0"
        player = b"1 -2 0.3 0 255"
        for mask in (0, 4, 8, 12):
            row = b"EXTRA 2 %d %s %s\n" % (mask, player if mask & 4 else zero,
                                         player if mask & 8 else zero)
            self.assertEqual(frame_key(row), (b"EXTRA", 2))
        for record in (b"4 1 2", b"4 1 2 3 4 256", b"4 inf 0 0 2 3",
                       b"4 1e500 2 3 0 1", b"1 " + zero, b"8 " + player,
                       b"0 0 0 0 0 1", b"4 1 2 3 -1 4", b"4 1 2 3 6 5"):
            self.assertIsNone(frame_key(b"EXTRA 2 " + record + b" " + zero + b"\n"))
        for mask in range(16):
            self.assertEqual(frame_key(b"LIFE 1 %d 10\n" % mask), (b"LIFE", 1))
        self.assertIsNone(frame_key(b"LIFE 1 16 0\n"))
        self.assertIsNone(frame_key(b"LIFE 1 15 11\n"))

    def test_credit_bounds(self):
        for fields in (b"1 0 -2",b"1 2 1001",b"0 1",b"1 2 3 4",b"-1 0 1",b"1000001 3 0"):
            self.assertIsNone(frame_key(b"CREDIT 1 "+fields+b"\n"))
        self.assertEqual(frame_key(b"CREDIT 9 10 2 1000\n"),(b"CREDIT",9))

    async def test_names_validation_ownership_and_reset(self):
        async def expect(player, *rows):
            for row in rows:
                self.assertEqual(await asyncio.wait_for(player.reader.readline(), 1), row + b"\n")

        one, two = await self.join(), await self.join()
        one.writer.write(b"NAME   Gianni_1-A   \r\nROSTER\n")
        await expect(one, b"ROSTER 3", b"NAME 1 Gianni_1-A", b"NAME 2 Player 2")
        two.writer.write(b"ROSTER\n")
        await expect(two, b"ROSTER 3", b"NAME 1 Gianni_1-A", b"NAME 2 Player 2")
        two.writer.write(b"NAME \nNAME     \nNAME 0123456789ABCDEF\nNAME Bad!\n"
                         b"NAME x\t\nNAME \xff\nNAME A\x00B\nNAME Player 2\nNAME 1 Alpha Beta 34\n")
        for subscriber in (one, two):
            await expect(subscriber, b"NAME 2 1 Alpha Beta 34")
        one.writer.write(b"NAME Z\n")
        for subscriber in (one, two):
            await expect(subscriber, b"NAME 1 Z")
        await one.close()
        await expect(two, b"ROSTER 2", b"NAME 2 1 Alpha Beta 34")
        replacement = await self.join()
        self.assertEqual(replacement.slot, 1)
        await expect(two, b"ROSTER 3", b"NAME 1 Player 1", b"NAME 2 1 Alpha Beta 34")

    async def test_join_between_state_and_world(self):
        first = await self.join()
        state = b"STATE 1 1 2 3 0 0 0 0\n"
        world = b"WORLD 1 12 -1 0 0\n"
        with self.world.open("ab", buffering=0) as out:
            out.write(state)
            self.assertEqual(await asyncio.wait_for(first.receive(), 1), state.decode().strip())
            late = await self.join()
            out.write(world + state.replace(b"STATE 1", b"STATE 2") +
                      world.replace(b"WORLD 1 ", b"WORLD 2 "))
            self.assertEqual(await asyncio.wait_for(first.receive(), 1), world.decode().strip())
            self.assertEqual(await asyncio.wait_for(late.receive(), 1), "STATE 2 1 2 3 0 0 0 0")
            self.assertEqual(await asyncio.wait_for(late.receive(), 1), "WORLD 2 12 -1 0 0")


if __name__ == "__main__":
    unittest.main(verbosity=2)
