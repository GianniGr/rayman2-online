"""Bounded transport tests. Synthetic native records, no game executable."""
import asyncio
from contextlib import suppress
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

if __package__:
    from . import host, server
    from .client import Client
else:
    import host, server
    from client import Client


def frame(tick):
    return (b"SCENE %d 2\nSTATE %d 1 2 3 1 4 5 6\nWORLD %d 4 5 0 0\n"
            % (tick, tick, tick))


class Storage(unittest.TestCase):
    def test_orphan_world_after_nonzero_base_cannot_finish_engine(self):
        with tempfile.TemporaryDirectory() as test:
            reader = server.RingStream(Path(test), 63)
            path = reader.segment(0)
            path.write_bytes(b"WORLD 64 4 5 0 0\n")
            self.assertEqual(list(reader.poll()), [])
            self.assertFalse(reader.at_end())
            with path.open("ab") as out:
                out.write(frame(64))
            self.assertEqual(b"".join(row for _, _, row in reader.poll()), frame(64))
            self.assertTrue(reader.at_end())
            with path.open("ab") as out:
                out.write(b"WORLD 65 4 5 0 0\n")
            self.assertEqual(list(reader.poll()), [])
            self.assertFalse(reader.at_end())
            self.assertEqual(reader.last[b"WORLD"], 64)

    def test_platform_record_split_across_reads_at_rollover(self):
        with tempfile.TemporaryDirectory() as test:
            reader = server.RingStream(Path(test), 63)
            platform = b"PLATFORM 64 1 12,32767,0,0,0,-32767,0\n"
            prefix, world = frame(64).split(b"WORLD")
            reader.segment(0).write_bytes(prefix + platform[:-2])
            self.assertEqual([kind for kind, _, _ in reader.poll()], [b"SCENE", b"STATE"])
            self.assertFalse(reader.at_end())
            with reader.segment(0).open("ab") as out:
                out.write(platform[-2:] + b"WORLD" + world)
            reader.segment(1).write_bytes(frame(65))
            self.assertEqual(list(reader.poll()), [(b"PLATFORM", 64, platform),
                                                   (b"WORLD", 64, b"WORLD" + world)])
            self.assertEqual([kind for kind, _, _ in reader.poll()], [b"SCENE", b"STATE", b"WORLD"])
            self.assertTrue(reader.at_end())

    def test_slow_reader_and_segment_reuse(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            reader = server.RingStream(root, 0)
            unrelated = reader.directory / "keep.txt"
            unrelated.write_bytes(b"untouched")
            for n in range(8):
                reader.segment(n).write_bytes(b"".join(
                    frame(t) for t in range(n * 64 + 1, (n + 1) * 64 + 1)))
            records = list(reader.poll())
            self.assertTrue(reader.segment(0).exists())
            for _ in range(8):
                if not reader.segment(0).exists():
                    break
                records.extend(reader.poll())
            self.assertFalse(reader.segment(0).exists())
            self.assertEqual(records[-1][:2], (b"WORLD", 64))
            reader.segment(8).write_bytes(frame(513))
            for _ in range(64):
                records.extend(reader.poll())
                if reader.at_end():
                    break
            self.assertTrue(reader.at_end())
            self.assertEqual(b"".join(line for _, _, line in records),
                             b"".join(frame(t) for t in range(1, 514)))
            self.assertEqual(list(reader.directory.glob("[0-9]*.txt")), [reader.segment(8)])
            self.assertEqual(unrelated.read_bytes(), b"untouched")

    def test_windows_lock_and_nonzero_start(self):
        with tempfile.TemporaryDirectory() as test:
            reader = server.RingStream(Path(test), 639)
            reader.segment(9).write_bytes(frame(640))
            reader.segment(10).write_bytes(frame(641))
            with patch.object(Path, "unlink", side_effect=PermissionError):
                self.assertEqual(list(reader.poll())[-1][:2], (b"WORLD", 640))
            self.assertTrue(reader.segment(9).exists())
            self.assertFalse(reader.at_end())
            self.assertEqual(list(reader.poll()), [])
            self.assertEqual(list(reader.poll())[-1][:2], (b"WORLD", 641))
            self.assertTrue(reader.at_end())

    def test_reject_incomplete_boundary_without_removing_it(self):
        with tempfile.TemporaryDirectory() as test:
            reader = server.RingStream(Path(test), 63)
            reader.segment(0).write_bytes(b"STATE 64 1 2 3 1 4 5 6\n")
            reader.segment(1).write_bytes(frame(65))
            with self.assertRaises(RuntimeError):
                list(reader.poll())
            self.assertTrue(reader.segment(0).exists())
            self.assertTrue(reader.segment(1).exists())

    def test_never_adopt_existing_segments(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            path = root / "world-ring" / "0.txt"
            path.parent.mkdir()
            path.write_bytes(b"existing data")
            with self.assertRaises(FileExistsError):
                server.RingStream(root, 0)
            self.assertEqual(path.read_bytes(), b"existing data")

    def test_default_stream_retains_trace(self):
        with tempfile.TemporaryDirectory() as test:
            path = Path(test) / "world.txt"
            path.write_bytes(frame(1))
            stream = server.Stream(path)
            trace = frame(1) + frame(2)
            path.write_bytes(trace)
            self.assertEqual(list(stream.poll())[-1][:2], (b"WORLD", 2))
            self.assertEqual(path.read_bytes(), trace)


class PersistentSession(unittest.IsolatedAsyncioTestCase):
    async def test_full_trace_commits_one_frame_visit_before_next_map(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            path = root / "world.txt"
            visits = []
            progress = SimpleNamespace(level="Morb_00", entry=None, revision=1,
                                       resolve=lambda level: level,
                                       advance=lambda level, entry, *, prepare=None: visits.append(level))
            route = host.Route(progress)
            ready = asyncio.get_running_loop().create_future()
            task = asyncio.create_task(server.serve(root, 0, route=route, ready=ready.set_result))
            try:
                await asyncio.wait_for(ready, 3)
                original = b"".join(frame(t) for t in range(1, 66))
                path.write_bytes(original)
                self.assertEqual(await server.drain_world(root, task), 65)
                route.stage(66, "Water_10", None)
                with path.open("ab") as out:
                    out.write(frame(66)[:-1])
                with self.assertRaises(RuntimeError):
                    await server.drain_world(root, task, timeout=.05)
                self.assertFalse(route.confirmed)
                with path.open("ab") as out:
                    out.write(b"\n")
                self.assertEqual(await server.drain_world(root, task), 66)
                self.assertEqual(visits, ["Morb_00", "Water_10"])
                self.assertEqual(path.read_bytes(), original + frame(66))
                with self.assertRaises(RuntimeError):
                    await server.drain_world(root, task, timeout=.05)
            finally:
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await task
            self.assertNotIn(task, server._streams)

    async def test_empty_pause_drain_and_baseline_after_rollover(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            ready = asyncio.get_running_loop().create_future()
            task = asyncio.create_task(server.serve(
                root, 0, ready=ready.set_result, bounded_world=True, world_base=62,
                pause_empty=True))
            clients = []

            async def expect(name, value):
                for _ in range(100):
                    with suppress(PermissionError):
                        if (root / name).read_bytes() == value:
                            return
                    await asyncio.sleep(.01)
                self.fail("Unexpected value in " + name)

            try:
                address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
                await expect("paused.txt", b"0\n")
                first = await Client.connect(address)
                clients.append(first)
                await first.send(0)
                await expect("roster.txt", b"1\n")

                # A child exits at 63. Its successor appends to the same segment.
                path = root / "world-ring" / "0.txt"
                path.write_bytes(frame(63))
                self.assertEqual(await server.drain_world(root, task), 63)
                with path.open("ab") as out:
                    out.write(frame(64))
                self.assertEqual(await server.drain_world(root, task), 64)
                await first.close()
                await expect("paused.txt", b"1\n")

                next_path = path.with_name("1.txt")
                next_path.write_bytes(frame(65)[:-1])
                with self.assertRaises(RuntimeError):
                    await server.drain_world(root, task, timeout=.05)
                with next_path.open("ab") as out:
                    out.write(b"\n")
                self.assertEqual(await server.drain_world(root, task), 65)
                self.assertFalse(path.exists())

                fresh = await Client.connect(address, baseline=True)
                clients.append(fresh)
                self.assertEqual(await asyncio.wait_for(fresh.receive(), 2), "STATE 65 1 2 3 1 4 5 6")
                self.assertEqual(await asyncio.wait_for(fresh.receive(), 2), "WORLD 65 4 5 0 0")
                await fresh.send(0)
                await expect("paused.txt", b"0\n")
            finally:
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await task
                for peer in clients:
                    await peer.close()
            self.assertEqual((root / "paused.txt").read_bytes(), b"0\n")
            self.assertNotIn(task, server._streams)


if __name__ == "__main__":
    unittest.main()
