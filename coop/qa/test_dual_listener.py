"""Verify the launcher's two explicit listeners, including Python 3.12+ shutdown."""
import asyncio
from contextlib import suppress
from pathlib import Path
import socket
import tempfile
import unittest

from net import server
from net.client import Client


class DualListener(unittest.IsolatedAsyncioTestCase):
    async def test_guest_first_owner_reservation_and_explicit_start(self):
        with tempfile.TemporaryDirectory() as work:
            with socket.socket() as test:
                test.bind(("127.0.0.1", 0))
                port = test.getsockname()[1]
            lobby = server.LauncherLobby(2, 2)
            announced = asyncio.get_running_loop().create_future()
            task = asyncio.create_task(server.serve(Path(work), port, "127.0.0.2",
                                       include_loopback=True, lobby=lobby, ready=announced.set_result))
            connections = []

            async def join(ip, expect):
                reader, writer = await asyncio.open_connection(ip, port)
                connections.append(writer)
                writer.write(b"JOIN\n")
                self.assertEqual(await asyncio.wait_for(reader.readline(), 2), expect)
                if expect != b"FULL\n":
                    writer.write(b"ROSTER\nINPUT 1 0\n")
                return reader, writer

            async def expect(reader, row):
                item = await asyncio.wait_for(reader.readuntil(row + b"\n"), 2)
                self.assertTrue(item.endswith(row + b"\n"))

            try:
                await asyncio.wait_for(announced, 3)
                guest, g = await join("127.0.0.2", b"ID 1\n")
                g.write(b"LOBBY READY\n")
                await expect(guest, b"LOBBY 2 0 1 0")
                await join("127.0.0.2", b"FULL\n")
                host, h = await join("127.0.0.1", b"ID 2\n")
                await expect(host, b"LOBBY 2 2 1 0")
                h.write(b"LOBBY START\nLOBBY READY\n")
                await expect(host, b"LOBBY 2 2 3 1")
                g.write(b"LOBBY START\nLOBBY WAIT\n")
                await expect(host, b"LOBBY 2 2 2 0")
                self.assertFalse(lobby.started)
                g.write(b"LOBBY READY\n")
                await expect(host, b"LOBBY 2 2 3 1")
                g.write(b"LEAVE\n")
                await expect(host, b"LOBBY 2 2 2 0")
                guest, g = await join("127.0.0.2", b"ID 1\n")
                await expect(guest, b"LOBBY 2 2 2 0")
                self.assertFalse(lobby.started)
                h.write(b"INPUT 2 0\n")
                g.write(b"LOBBY READY\n")
                await expect(host, b"LOBBY 2 2 3 1")
                h.write(b"LOBBY START\n")
                await expect(guest, b"LOBBY GO")
                await expect(host, b"LOBBY GO")
                self.assertTrue(lobby.started)
            finally:
                for writer in connections:
                    writer.close()
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await asyncio.wait_for(task, 4)

    async def test_one_roster_and_no_partial_ready(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            announced = asyncio.get_running_loop().create_future()
            with socket.socket() as busy:
                busy.bind(("127.0.0.1",0))
                busy.listen()
                port = busy.getsockname()[1]
                async def start():
                    await server.serve(root, port, "127.0.0.2", include_loopback=True,
                                       ready=announced.set_result)
                with self.assertRaises(OSError):
                    await asyncio.wait_for(start(), 3)
                self.assertFalse(announced.done())
            task = asyncio.create_task(start())
            clients = []
            try:
                self.assertEqual(await asyncio.wait_for(announced, 3), port)
                for ip in ("127.0.0.1", "127.0.0.2"):
                    clients.append(await Client.connect(f"{ip}:{port}"))
                self.assertEqual([client.slot for client in clients], [1,2])
            finally:
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await asyncio.wait_for(task, 4)
                for client in clients:
                    await client.close()
