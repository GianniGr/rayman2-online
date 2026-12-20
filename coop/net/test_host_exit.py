"""No sockets or children. Exercise session, relay, on-disk recovery and transport cleanup."""
import asyncio
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from . import host, server
from .test_wipe import LEVEL, LIVE, snapshot


class Link:
    def __init__(self):
        self.data = bytearray()
        self.fin = self.closed = self.aborted = False

    def write(self, data):
        self.data.extend(data)

    def get_write_buffer_size(self):
        return 0

    def is_closing(self):
        return self.closed

    def can_write_eof(self):
        return True

    def write_eof(self):
        self.fin = True

    def close(self):
        self.closed = True

    def abort(self):
        self.aborted = self.closed = True


class Child:
    def __init__(self, events):
        self.events = iter(events)
        self.returncode = None

    def poll(self):
        if self.returncode is None:
            self.returncode = next(self.events, 0)
        return self.returncode


class HostExit(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parents[1])
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.box = self.root / "host"
        self.box.mkdir()
        self.save = self.root / "party.json"
        exe = self.root / "patched/build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.touch()
        (self.root / "runtime.py").touch()
        (self.root / "patched/local.json").write_text(json.dumps({"gog": str(self.root / "stub")}))
        for level in ("Jail_20", LEVEL):
            (self.root / "Data/World/Levels" / level).mkdir(parents=True)
        rules = self.root / "rules"
        rules.write_bytes(b"# synthetic\n")
        self.args = SimpleNamespace(bind="127.0.0.1", port=0, players=2, frames=500,
                                    rules=rules, campaign=self.save, level=LEVEL,
                                    on_ready=self.join)
        self.stop = asyncio.Event()
        self.links = [Link(), Link()]
        self.listener_closed = False
        self.stall = self.locked = False
        self.launches = []

    async def create_server(self, factory, *args, **kwargs):
        self.factory = factory
        self.peers = [factory(), factory()]

        def close():
            self.listener_closed = True

        async def wait_closed():
            # Python 3.12 waits for outstanding buffered writes after close().
            if self.stall and not self.links[1].aborted:
                await asyncio.Future()

        sock = SimpleNamespace(getsockname=lambda: ("127.0.0.1", 12345))
        return SimpleNamespace(sockets=[sock], close=close, wait_closed=wait_closed)

    def join(self, port):
        for peer, link in zip(self.peers, self.links):
            peer.connection_made(link)
            peer.data_received(b"JOIN\n")
            peer.data_received(b"SAVED\nPAUSE\nINPUT 1 4\n")

    def drop(self):
        self.links[1].close()
        self.peers[1].connection_lost(None)

    def frame(self, tick, *, partial=False):
        path = self.box / "world.txt"
        if self.args.frames is None:
            path = self.box / "world-ring" / f"{(tick - 1) // 64}.txt"
        with path.open("ab") as file:
            file.write(b"STATE %d 1 2 3 1 4 5 6\n" % tick)
            if not partial:
                file.write(b"WORLD %d 4 5 0 0\n" % tick)

    def publish(self, tick, *, torn=False):
        row, state = snapshot(tick, block=self.block)
        (self.box / "checkpoint-state.bin").write_bytes(state)
        if not torn:
            (self.box / "checkpoint.txt").write_bytes(row)
        return row + state

    async def play(self, *steps):
        def launch(command, *, env, **kwargs):
            self.assertNotIn("--sound", command)
            self.assertEqual(env["SDL_AUDIO_DRIVER"], "dummy")
            self.assertEqual(env["SDL_AUDIODRIVER"], "dummy")
            index = len(self.launches)
            self.assertLess(index, len(steps))
            self.launches.append(env["OSO_EXPECT_MAP"])
            self.block = LIVE._replace(epoch=int(env["OSO_HEALTH_EPOCH"]))
            return Child(steps[index]())

        publish = server.publish

        async def write(path, *args, **kwargs):
            if self.locked and self.listener_closed and path.name == "paused.txt":
                raise PermissionError("shutdown mailbox busy")
            return await publish(path, *args, **kwargs)

        loop = asyncio.get_running_loop()
        with patch.object(host, "ROOT", self.root), patch.object(host.subprocess, "Popen", launch), \
                patch.object(loop, "create_server", self.create_server), patch.object(server, "publish", write), \
                patch.dict(os.environ, {"SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}, clear=True):
            await asyncio.wait_for(host.session(self.box, self.args, self.stop), 4)

    def check_closed(self):
        self.assertTrue(self.listener_closed)
        self.assertTrue(self.links[0].fin)
        self.assertTrue(all(link.closed for link in self.links))
        self.assertFalse(server._streams)

    def seed(self):
        game = host.Campaign(self.save, (LEVEL,), LEVEL)
        self.slot = host.Progress.for_campaign(self.save, game.revision)
        self.block = LIVE
        self.publish(10)
        self.assertEqual(self.slot.save(self.box, LEVEL), 10)
        self.before = self.slot.path.read_bytes()

    async def exit_case(self, code, stop, *, torn=False):
        self.seed()

        def ordinary():
            (self.box / "restore-result.txt").write_bytes(b"OK\n")
            self.frame(11)
            yield None
            self.assertIn(b"WORLD 11 ", self.links[0].data)
            self.new = self.publish(12, torn=torn)
            if not code:
                self.frame(12)
            if stop:
                self.stop.set()
            yield code

        caught = None
        try:
            await self.play(ordinary)
        except RuntimeError as error:
            caught = str(error)
        self.check_closed()
        self.assertEqual(self.launches, [LEVEL])
        report = host.recovery_report(self.save)
        if code or torn:
            self.assertEqual(report["tick"], 10)
            self.assertEqual(self.slot.path.read_bytes(), self.before)
            self.assertFalse(self.slot.backup.exists())
            self.assertNotIn(b"SAVED 12 ", self.links[0].data)
        else:
            self.assertEqual(report["tick"], 12)
            self.assertEqual(self.slot.path.read_bytes()[32:], self.new)
            self.assertEqual(self.slot.backup.read_bytes(), self.before)
        self.assertEqual(caught, f"Game launcher exited with code {code}" if code else None)

    async def test_crash(self):
        await self.exit_case(3, False)

    async def test_crash_racing_stop(self):
        await self.exit_case(3, True)

    async def test_clean_stop_flushes_pair(self):
        await self.exit_case(0, True)

    async def test_torn_checkpoint_preserves_prior(self):
        await self.exit_case(0, True, torn=True)

    async def test_shutdown_mailbox_failure_closes_guests(self):
        self.locked = True
        await self.exit_case(3, False)

    async def test_stalled_guest_cannot_hold_shutdown(self):
        self.stall = True
        await self.exit_case(3, False)
        self.assertTrue(self.links[1].aborted)

    async def test_persistent_empty_pause_rejoin_and_announced_save_survives_crash(self):
        self.args.frames = None
        self.args.persistent = True

        def run():
            self.frame(1)
            yield None
            self.drop()
            self.links[0].close()
            self.peers[0].connection_lost(None)
            yield None
            self.assertEqual((self.box / "paused.txt").read_bytes(), b"1\n")
            guest = self.factory()
            link = Link()
            self.links.append(link)
            guest.connection_made(link)
            guest.data_received(b"JOIN\n")
            guest.data_received(b"TIMED\nSAVED\nPAUSE\nINPUT 1 0\n")
            yield None
            self.assertEqual((self.box / "paused.txt").read_bytes(), b"0\n")
            self.frame(2)
            self.committed = self.publish(2)
            for seq in range(2, 32):
                guest.data_received(b"INPUT %d 0\n" % seq)
                yield None
                if b"SAVED 2 Learn_10\n" in link.data:
                    break
            self.assertIn(b"WORLD 2 ", link.data)
            self.assertEqual(link.data.count(b"SAVED 2 Learn_10\n"), 1)
            self.publish(3, torn=True)
            yield 3

        with self.assertRaisesRegex(RuntimeError, "code 3"):
            await self.play(run)
        self.assertTrue(self.links[-1].fin and self.links[-1].closed)
        self.assertNotIn(b"SAVED 3 ", self.links[-1].data)
        self.assertEqual(host.recovery_report(self.save)["tick"], 2)
        slot = host.Progress.for_campaign(self.save, 1)
        self.assertEqual(slot.path.read_bytes()[32:], self.committed)

    async def test_guest_drop_during_play(self):
        def run():
            self.frame(1)
            self.peers[1].data_received(b"INPUTX 2 32768\n")
            yield None
            self.drop()
            self.frame(2)
            yield None
            self.assertEqual((self.box / "input2.txt").read_bytes(), b"0 0\n")
            self.assertEqual((self.box / "paused.txt").read_bytes(), b"0\n")
            self.assertEqual((self.box / "roster.txt").read_bytes(), b"1\n")
            self.assertIn(b"WORLD 2 ", self.links[0].data)
            self.publish(3)
            self.frame(3)
            yield 0

        await self.play(run)
        self.check_closed()
        self.assertEqual(host.recovery_report(self.save)["tick"], 3)

    async def transition(self, partial):
        self.args.level = "Jail_20"

        def depart():
            self.frame(20)
            self.entry = snapshot(20, entry=True, block=self.block)[1]
            (self.box / "checkpoint-state.exit").write_bytes(self.entry)
            (self.box / "transition.txt").write_bytes(b"20 Learn_10\n")
            self.drop()
            yield 0

        def arrive():
            self.assertEqual((self.box / "drivers.txt").read_bytes().split()[0], b"1")
            self.assertEqual((self.box / "input2.txt").read_bytes(), b"0 0\n")
            self.frame(21, partial=partial)
            yield None
            self.assertIn(b"STATE 21 ", self.links[0].data)
            yield 3

        with self.assertRaisesRegex(RuntimeError, "code 3"):
            await self.play(depart, arrive)
        self.check_closed()
        self.assertEqual(self.launches, ["Jail_20", LEVEL])
        report = host.recovery_report(self.save)
        self.assertEqual((report["level"], report["revision"]),
                         ("Jail_20", 1) if partial else (LEVEL, 2))
        if not partial:
            self.assertEqual(host.Progress.for_campaign(self.save, 2).entry_data(LEVEL), self.entry)

    async def test_destination_crash_before_pair(self):
        await self.transition(True)

    async def test_destination_crash_after_pair(self):
        await self.transition(False)


class PeriodicSave(unittest.IsolatedAsyncioTestCase):
    """Exercise a real relay and disk slots with a controlled storage delay."""

    async def test_input_during_save(self):
        import threading
        case = HostExit()
        case.setUp()
        self.addCleanup(case.doCleanups)
        loop = asyncio.get_running_loop()
        game_thread = threading.get_ident()
        published = threading.Event()
        saved = []
        original_save = host.Progress.save
        original_publish = server.publish

        async def watch(path, *args, **kwargs):
            written = await original_publish(path, *args, **kwargs)
            if written and path.name == "input2.txt" and args[:2] == (2, 8):
                self.assertEqual(path.read_bytes(), b"2 8\n")
                self.assertNotIn(b"SAVED ", case.links[0].data)
                published.set()
            return written

        def delayed(slot, folder, level):
            saved.append((threading.get_ident(), level))
            if len(saved) == 1:
                loop.call_soon_threadsafe(case.peers[1].data_received, b"INPUT 2 8\n")
                if not published.wait(1):
                    raise AssertionError("checkpoint blocked P2 input publication")
            return original_save(slot, folder, level)

        def engine():
            # SAVED requires the receiving client to track playable WORLDs.
            # Leave P2 in legacy mode to observe its raw two-field mailbox.
            case.peers[0].data_received(b"TIMED\n")
            case.frame(1)
            case.first = case.publish(1)
            for _ in range(40):
                yield None
                if b"SAVED 1 Learn_10\n" in case.links[0].data:
                    break
            self.assertTrue(published.is_set())
            self.assertEqual(case.links[0].data.count(b"SAVED 1 Learn_10\n"), 1)
            self.assertNotIn(b"SAVED ", case.links[1].data)
            case.frame(2)
            case.second = case.publish(2)
            yield 0

        with patch.object(host.Progress, "save", delayed), patch.object(server, "publish", watch):
            await case.play(engine)
        case.check_closed()
        self.assertNotEqual(saved[0][0], game_thread)
        self.assertEqual(saved[-1], (game_thread, LEVEL))
        slot = host.Progress.for_campaign(case.save, 1)
        self.assertEqual(slot.path.read_bytes()[32:], case.second)
        self.assertEqual(slot.backup.read_bytes()[32:], case.first)
        self.assertEqual(host.recovery_report(case.save)["tick"], 2)

    async def test_save_cancellation_drains(self):
        from concurrent.futures import ThreadPoolExecutor
        import threading
        loop = asyncio.get_running_loop()
        for error in (None, PermissionError("file in use")):
            entered = asyncio.Event()
            release = threading.Event()
            finished = threading.Event()

            def save(folder, level):
                loop.call_soon_threadsafe(entered.set)
                try:
                    if not release.wait(3):
                        raise AssertionError("save never released")
                    if error:
                        raise error
                    return 35
                finally:
                    finished.set()

            with ThreadPoolExecutor(max_workers=1) as pool:
                task = asyncio.create_task(host.periodic_save(pool, SimpleNamespace(save=save), "box", LEVEL))
                try:
                    await asyncio.wait_for(entered.wait(), 2)
                    for _ in range(2):
                        task.cancel()
                        await asyncio.sleep(0)
                        self.assertFalse(task.done())
                finally:
                    release.set()
                if error:
                    with self.assertRaisesRegex(RuntimeError, "during cancellation") as caught:
                        await task
                    self.assertIs(caught.exception.__cause__, error)
                else:
                    with self.assertRaises(asyncio.CancelledError):
                        await task
                self.assertTrue(finished.is_set())

    async def test_incomplete_and_repaired_generations(self):
        from concurrent.futures import ThreadPoolExecutor
        with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(max_workers=1) as pool:
            folder = Path(tmp)
            slots = [host.Progress(folder / label / "visit.osc") for label in ("sync", "async")]
            for slot in slots:
                slot.path.parent.mkdir()
            for tick, torn, expected in ((10, False, 10), (10, False, 10), (12, True, None),
                                         (12, False, 12), (11, False, None), (12, False, 12)):
                row, state = snapshot(tick, block=LIVE)
                (folder / "checkpoint-state.bin").write_bytes(state)
                if not torn:
                    (folder / "checkpoint.txt").write_bytes(row)
                self.assertEqual(slots[0].save(folder, LEVEL), expected)
                self.assertEqual(await host.periodic_save(pool, slots[1], folder, LEVEL), expected)
                self.assertEqual(*[{p.name:p.read_bytes() for p in s.path.parent.iterdir()} for s in slots])
                if tick == 11:
                    for slot in slots:
                        slot.path.write_bytes(b"partial")

    async def test_busy_slot_retries_only_while_live(self):
        import threading
        supervisor = threading.get_ident()
        save = host.Progress.save
        for fail_final in (False, True):
            case = HostExit()
            case.setUp()
            self.addCleanup(case.doCleanups)
            calls = []

            def busy(slot, folder, level):
                final = threading.get_ident() == supervisor
                calls.append(final)
                if len(calls) == 1 or (final and fail_final):
                    raise PermissionError("locked checkpoint")
                return save(slot, folder, level)

            def engine():
                case.peers[0].data_received(b"TIMED\n")
                case.frame(1)
                case.first = case.publish(1)
                for _ in range(50):
                    yield None
                    if len(calls) < 2:
                        self.assertNotIn(b"SAVED ", case.links[0].data)
                    if b"SAVED 1 Learn_10\n" in case.links[0].data:
                        break
                self.assertEqual(case.links[0].data.count(b"SAVED 1 Learn_10\n"), 1)
                case.frame(2)
                case.second = case.publish(2)
                yield 0

            with patch.object(host.Progress, "save", busy):
                if fail_final:
                    with self.assertRaisesRegex(PermissionError, "locked checkpoint"):
                        await case.play(engine)
                else:
                    await case.play(engine)
            case.check_closed()
            self.assertEqual(calls, [False, False, True])
            self.assertNotIn(b"SAVED 2 ", case.links[0].data)
            slot = host.Progress.for_campaign(case.save, 1)
            self.assertEqual(slot.path.read_bytes()[32:], case.first if fail_final else case.second)
            self.assertEqual(host.recovery_report(case.save)["tick"], 1 if fail_final else 2)
