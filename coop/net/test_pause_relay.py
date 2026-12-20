"""Native pause votes over real loopback sockets, without an engine."""
import asyncio
from contextlib import suppress
from pathlib import Path
import tempfile
import unittest

if __package__:
    from . import server
else:
    import server


PACKAGE = "123456789abc-0123456789abcdef01234567"
SUBSCRIPTIONS = (
    b"CLAIM\nROSTER\nGENERATIONS\nCREDITS\nFLAGS\nCELLS\nPLATFORMS\nRIDERS\n"
    b"HEALTH\nSCENES\nMOVIES\nJANO1\nVOTES\nGATES\nEXTRA\nVEHICLE\nKEYS\n"
    b"PAUSE\nCOMPLETE\nSAVED\nACTIVE\nDETAILS\nWREF\nTIMED\nHEADING\n"
    b"JUMPEDGES\nSAMPLES\nBASELINE\n"
)


class NativePause(unittest.IsolatedAsyncioTestCase):
    async def start(self, count):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        ready = asyncio.get_running_loop().create_future()
        task = asyncio.create_task(server.serve(
            self.root, 0, ready=ready.set_result, capacity=count, compatibility=PACKAGE,
            bounded_world=True, pause_empty=True))

        async def shutdown():
            task.cancel()
            with suppress(asyncio.CancelledError):
                await task

        self.addAsyncCleanup(shutdown)
        port = await asyncio.wait_for(ready, 3)
        self.peers = {}
        self.seq = 0
        for seat in range(1, count + 1):
            reader, writer = await asyncio.open_connection("127.0.0.1", port)
            self.addAsyncCleanup(writer.wait_closed)
            self.addCleanup(writer.close)
            self.peers[seat] = reader, writer
            writer.write(f"JOIN 1 {PACKAGE}\n".encode())
            self.assertEqual(await asyncio.wait_for(reader.readline(), 2), b"COMPAT 1\n")
            self.assertEqual(await asyncio.wait_for(reader.readline(), 2), b"ID %d\n" % seat)
            writer.write(SUBSCRIPTIONS)
            await asyncio.wait_for(reader.readuntil(b"TIMED 1\nHEADING 1\n"), 2)
        await self.pause(0)
        self.inputs(0)
        await self.roster()
        await self.frame(1)

    async def expect_file(self, name, value):
        for _ in range(100):
            with suppress(PermissionError):
                if (self.root / name).read_bytes() == value:
                    return
            await asyncio.sleep(.01)
        self.fail(f"{name} did not become {value!r}")

    async def roster(self):
        mask = sum(1 << (seat - 1) for seat in self.peers)
        await self.expect_file("roster.txt", b"%d\n" % mask)

    async def frame(self, tick):
        mask = (1 << len(self.peers)) - 1
        owners = (self.root / "leases.txt").read_bytes().strip()
        extra = b"".join(b" 1 2 3 4 5" if mask & bit else b" 0 0 0 0 0" for bit in (4, 8))
        world = b"WORLD %d 4 5 0 0\n" % tick
        with (self.root / "world-ring" / "0.txt").open("ab") as out:
            out.write(b"OWNERS %d %s\n" % (tick, owners) +
                      b"EXTRA %d %d%s\n" % (tick, mask & 12, extra) +
                      b"SAMPLES %d 0 0 0 0 0 0 0 0\n" % tick +
                      b"STATE %d 1 2 3 1 4 5 6\n" % tick + world)
        for reader, _ in self.peers.values():
            rows = await asyncio.wait_for(reader.readuntil(world), 2)
            self.assertIn(b"ACTIVE %d %d\n" % (tick, mask), rows)

    def inputs(self, tick, leaving=None):
        self.seq += 1
        for seat, (_, writer) in self.peers.items():
            # oso_poll: while party_paused, valid is false. Closing the menu
            # sends a fail-safe zero with source=0, not a sampled neutral.
            if not tick or seat == leaving:
                writer.write(b"INPUTT %d 0 0\n" % self.seq)
            else:
                writer.write(b"INPUTT %d 32768 %d\n" % (self.seq, tick))

    async def pause(self, value):
        for seat, (reader, _) in self.peers.items():
            while True:
                row = await asyncio.wait_for(reader.readline(), 3)
                self.assertTrue(row, f"P{seat} disconnected")
                if row.startswith(b"PAUSE "):
                    self.assertEqual(row, b"PAUSE %d\n" % value, seat)
                    break
        self.assertEqual((self.root / "paused.txt").read_bytes(), b"%d\n" % value)

    async def release(self, seat, tick):
        self.inputs(tick, leaving=seat)
        await self.pause(0)
        # A vote expiring after 350 ms would also thaw the game. Require
        # the new sequence in every mailbox, including all still-open menus.
        for slot in self.peers:
            self.assertEqual((self.root / f"input{slot}.txt").read_bytes(),
                             b"%d 0\n" % self.seq, slot)

    async def exercise(self, count):
        await self.start(count)
        self.inputs(1)
        await self.pause(1)
        if count == 4:
            # Hold the same playable WORLD past the real PAUSE heartbeat.
            async def keep_open():
                while True:
                    await asyncio.sleep(.05)
                    self.inputs(1)

            beats = asyncio.create_task(keep_open())
            try:
                await self.pause(1)
            finally:
                beats.cancel()
                with suppress(asyncio.CancelledError):
                    await beats

        # Each seat can exit alone and reopen on the same frozen WORLD.
        for seat in self.peers:
            await self.release(seat, 1)
            self.inputs(1)
            await self.pause(1)

        # After the next WORLD a fresh movement sample reaches the host.
        # The other players haven't closed their menus.
        await self.release(1, 1)
        await self.frame(2)
        self.seq += 1
        self.peers[1][1].write(b"INPUTT %d 1 2\n" % self.seq)
        await self.expect_file("input1.txt", b"%d 1 1\n" % self.seq)
        self.assertEqual((self.root / "paused.txt").read_bytes(), b"0\n")
        self.inputs(2)
        await self.pause(1)

        if count > 2:
            # Losing the only unpaused player restores unanimity.
            await self.release(count, 2)
            self.peers.pop(count)[1].close()
            await self.pause(1)
            await self.roster()

        # Drop the remaining guests while paused. Reserved identities must
        # not keep P1 frozen after P1 leaves the menu.
        for seat in list(self.peers):
            if seat == 1:
                continue
            self.peers.pop(seat)[1].close()
        await self.roster()
        self.assertEqual((self.root / "paused.txt").read_bytes(), b"1\n")
        await self.release(1, 2)
        self.inputs(2)
        await self.pause(1)
        await self.release(1, 2)

    async def test_two_players(self):
        await self.exercise(2)

    async def test_three_players(self):
        await self.exercise(3)

    async def test_four_players(self):
        await self.exercise(4)


if __name__ == "__main__":
    unittest.main()
