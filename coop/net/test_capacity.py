"""Four loopback sockets against the production TCP relay. No game required."""
import asyncio
from contextlib import suppress
from pathlib import Path
import time
import tempfile
import unittest
from unittest.mock import Mock

from . import server
from .client import Client


class RelayCapacity(unittest.IsolatedAsyncioTestCase):
    async def test_unanimous_four_including_spectator_and_sparse_audience(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            ready = asyncio.get_running_loop().create_future()
            route = Mock(record=b"LEVEL 1 Water_10\n", first=1)
            task = asyncio.create_task(server.serve(root, 0, capacity=4, route=route,
                                                    ready=ready.set_result))
            clients = []

            async def expect(name, value):
                deadline = time.perf_counter() + 1.5
                while time.perf_counter() < deadline:
                    if task.done():
                        task.result()
                    with suppress(PermissionError):
                        if (root / name).read_text().strip() == value:
                            return
                    await asyncio.sleep(.01)
                self.fail(f"Timeout waiting for {name} = {value}")

            async def scene(tick, viewers):
                with (root / "world.txt").open("ab") as stream:
                    stream.write(b"LIFE %d 8 0 0 0 0\nSCENE %d 14\n" % (tick, tick))
                    stream.write(b"STATE %d 1 2 3 1 4 5 6\nWORLD %d 1 1 0 0\n" % (tick, tick))
                for client in viewers:
                    for kind in ("SCENE", "STATE", "WORLD"):
                        row = await asyncio.wait_for(client.receive(), 2)
                        self.assertEqual(row.split()[:2], [kind, str(tick)])

            try:
                address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
                for _ in range(4):
                    client = await Client.connect(address)
                    clients.append(client)
                    client.writer.write(b"SCENES\n")
                    await client.send(0)
                await expect("roster.txt", "15")
                await scene(1, clients)
                for client in clients[:3]:
                    client.writer.write(b"SKIP 1 14\n")
                    await client.send(0)
                    await expect(f"input{client.slot}.txt", "2 0")
                await expect("skip.txt", server.NO_SKIP)
                clients[3].writer.write(b"SKIP 1 14\n")
                await expect("skip.txt", "1 14 Water_10 15 1 2 3 4")
                await clients[0].leave()
                await clients[1].leave()
                await expect("roster.txt", "12")
                await expect("skip.txt", server.NO_SKIP)
                await scene(2, clients[2:])
                clients[2].writer.write(b"SKIP 2 14\n")
                await clients[2].send(0)
                await expect("input3.txt", "3 0")
                await expect("skip.txt", server.NO_SKIP)
                clients[3].writer.write(b"SKIP 2 14\n")
                await expect("skip.txt", "2 14 Water_10 12 0 0 3 4")
            finally:
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await task
                await asyncio.gather(*(client.close() for client in clients))
            self.assertEqual((root / "skip.txt").read_text().strip(), server.NO_SKIP)

    async def test_invalid_capacity_rejected_before_publication(self):
        with tempfile.TemporaryDirectory() as root:
            for capacity in (0, 5, True, 1.5):
                with self.assertRaises(ValueError):
                    await asyncio.wait_for(server.serve(root, 0, capacity=capacity), 2)
            self.assertEqual(list(Path(root).iterdir()), [])

    async def test_four_connections_and_seat_reuse(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            ready = asyncio.get_running_loop().create_future()
            route = Mock(record=b"LEVEL 1 Morb_00\n")
            task = asyncio.create_task(server.serve(root, 0, capacity=4, route=route,
                                                    ready=ready.set_result))
            clients = []

            async def join():
                c = await Client.connect(address)
                clients.append(c)
                return c

            async def expect_files(count, controls):
                expected = {"party.txt": str(count)}
                expected.update({f"input{i}.txt": value for i, value in controls.items()})
                deadline = time.perf_counter() + 1.5
                while time.perf_counter() < deadline:
                    if task.done():
                        task.result()
                        self.fail("Relay exited early")
                    try:
                        actual = {name: (root / name).read_text().strip() for name in expected}
                    except PermissionError:
                        actual = {}
                    if actual == expected:
                        return
                    await asyncio.sleep(.01)
                self.assertEqual(actual, expected)

            async def roster(mask, *names):
                for record in (f"ROSTER {mask}", *names):
                    line = await asyncio.wait_for(players[0].reader.readline(), 2)
                    self.assertEqual(line, (record + "\n").encode("ascii"))

            try:
                address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
                players = [await join() for _ in range(4)]
                self.assertEqual([p.slot for p in players], [1, 2, 3, 4])
                with self.assertRaises(ConnectionRefusedError):
                    await join()
                players[0].writer.write(b"ROSTER\n")
                await roster(15, *(f"NAME {i} Player {i}" for i in range(1, 5)))
                players[2].writer.write(b"NAME Third\n")
                self.assertEqual(await asyncio.wait_for(players[0].reader.readline(), 2),
                                 b"NAME 3 Third\n")
                # A roster subscription or a name is not an input heartbeat.
                await expect_files(1, {i: "0 0" for i in range(1, 5)})
                for i, p in enumerate(players):
                    await p.send(1 << i)
                await expect_files(4, {i+1: f"1 {1 << i}" for i in range(4)})
                players[3].writer.write(b"INPUT 1 63\nINPUT 2 64\nINPUT 3 16\n")
                await expect_files(4, {4: "3 16"})
                await players[2].close()
                await roster(11, "NAME 1 Player 1", "NAME 2 Player 2", "NAME 4 Player 4")
                await expect_files(3, {3: "0 0"})
                replacement = await join()
                self.assertEqual(replacement.slot, 3)
                await roster(15, *(f"NAME {i} Player {i}" for i in range(1, 5)))
                await expect_files(3, {3: "0 0"})
                await replacement.send(32)
                await expect_files(4, {3: "1 32"})
                # A released input does not remove the connected player from scaling.
                await expect_files(4, {i: "0 0" for i in range(1, 5)})
                players[3].writer.write(b"EXTRA\nINPUT 4 0\n")
                await expect_files(4, {4: "4 0"})
                extra = b"EXTRA 1 12 1 2 3 3 5 4 5 6 9 10\n"
                state = b"STATE 1 1 2 3 1 4 5 6\n"
                (root / "world.txt").write_bytes(extra + state)
                for row in (route.record, extra, state):
                    self.assertEqual(await asyncio.wait_for(players[3].reader.readline(), 2), row)
                route.observe.assert_any_call(b"EXTRA", 1, extra)
                self.assertEqual(await asyncio.wait_for(replacement.receive(), 2),
                                 state.decode("ascii").strip())
            finally:
                task.cancel()
                try:
                    with suppress(asyncio.CancelledError):
                        await task
                finally:
                    await asyncio.gather(*(client.close() for client in clients))
            for seat in range(1, 5):
                self.assertEqual((root / f"input{seat}.txt").read_text().strip(), "0 0")
            self.assertEqual((root / "party.txt").read_text().strip(), "1")
