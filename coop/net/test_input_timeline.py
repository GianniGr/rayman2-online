"""The latest submitted controls can be newer than a host snapshot in flight."""
import asyncio
from contextlib import suppress
from io import StringIO
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, call, patch

if __package__:
    from . import server
else:
    import server


class InputTimeline(unittest.TestCase):
    def test_sample_record_requires_four_complete_bounded_pairs(self):
        suffix = b" 0 0 0 0 0 0\n"
        self.assertEqual(server.frame_key(b"SAMPLES 1 4294967295 2147483647" + suffix),
                         (b"SAMPLES", 1))
        for pair in (b"0 1", b"1 0", b"1", b"1 2 3", b"1 +1",
                     b"4294967296 1", b"1 2147483648"):
            self.assertIsNone(server.frame_key(b"SAMPLES 1 " + pair + suffix), pair)

    def test_same_tick_heartbeats_do_not_rewrite_delayed_host_keys(self):
        transport = Mock()
        transport.is_closing.return_value = False
        transport.get_write_buffer_size.return_value = 0
        peer = server.Peer({}, server.Party())
        peer.connection_made(transport)
        peer.data_received(b"TIMED\nKEYS\nINPUTT 1 0 0\n")
        peer.send(b"STATE", 40, b"STATE 40 1 2 3 1 4 5 6\n")
        peer.send(b"WORLD", 40, b"WORLD 40 4 5 0 0\n")
        transport.write.reset_mock()

        # Two indistinguishable held masks reference the same playable tick.
        # The engine sampled right before the release reached the relay.
        peer.data_received(b"INPUTT 2 8 40\nINPUTT 3 8 40\n")
        self.assertEqual((peer.seq, peer.mask, peer.input_tick), (3, 8, 40))
        peer.data_received(b"INPUTT 4 0 40\n")
        keys = b"KEYS 41 8 0 0 0\n"
        state = b"STATE 41 2 2 3 1 4 5 6\n"
        world = b"WORLD 41 4 5 0 0\n"
        peer.send(b"KEYS", 41, keys)
        peer.send(b"STATE", 41, state)
        self.assertEqual((peer.seq, peer.mask, peer.world_tick), (4, 0, 40))

        # A further change between STATE and WORLD still references tick 40.
        peer.data_received(b"INPUTT 5 16 40\n")
        peer.send(b"WORLD", 41, world)
        self.assertEqual((peer.seq, peer.mask, peer.input_tick, peer.world_tick), (5, 16, 40, 41))
        self.assertEqual(transport.write.call_args_list, [call(keys), call(state), call(world)])


class MeasuredInputs(unittest.IsolatedAsyncioTestCase):
    """Run the actual relay parser and mailboxes without an engine."""
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.stream = server.Stream(self.root / "world.txt")
        self.route = SimpleNamespace(first=1, record=None)
        self.baseline = server.LiveBaseline(self.route)
        self.seats = server.LiveSeats(4)
        self.peers = {}
        self.previous = {}

    def connect(self, *, measured=True, token=None, audit=None, lock=None):
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        peer = server.Peer(self.peers, self.seats, self.baseline, self.stream, audit=audit,
                           input_lock=lock, input_wakeup=asyncio.Event() if lock else None)
        peer.connection_made(link)
        peer.data_received(b"RESUME " + token + b"\n" if token else b"JOIN\n")
        if measured:
            peer.data_received(b"CLAIM\nTIMED\nSAMPLES\r\nINPUTT 1 0 0\n")
        else:
            peer.data_received(b"INPUT 1 8\n")
        link.write.reset_mock()
        return peer

    async def mailbox(self, peer, expected, *, released=False):
        path = self.root / f"input{peer.slot}.txt"
        self.previous[peer.slot] = await peer.publish_input(
            path, self.previous.get(peer.slot), released)
        self.assertEqual(path.read_bytes(), expected + b"\n")

    def host(self, tick, pairs=None, *, owner=None, keys=None, extra=b""):
        with self.stream.path.open("ab") as out:
            out.write(extra)
            if pairs is not None:
                data = [b"%d %d" % pairs.get(i, (0, 0)) for i in range(1, 5)]
                out.write(b"SAMPLES %d " % tick + b" ".join(data) + b"\n")
            if owner is not None:
                ids = owner if isinstance(owner, tuple) else (owner, 0, 0, 0)
                out.write(b"OWNERS %d %d %d %d %d\n" % ((tick,) + ids))
            if keys is not None:
                out.write(b"KEYS %d %d %d %d %d\n" % ((tick,) + keys))
            out.write(b"STATE %d 1 2 3 1 4 5 6\nWORLD %d 4 5 0 0\n" % (tick, tick))
        for row in self.stream.poll():
            self.baseline.observe(*row)
            for peer in self.peers.values():
                peer.send(*row)

    def samples(self, peer, *expected):
        rows = [write.args[0] for write in peer.link.write.call_args_list]
        self.assertEqual([row for row in rows if row.startswith(b"SAMPLE")],
                         [b"SAMPLE %d %d\n" % item for item in expected])
        peer.link.write.reset_mock()

    def edge_peer(self, measured=True):
        clock = SimpleNamespace(now=30.)
        timer = patch.object(server, "time", SimpleNamespace(monotonic=lambda: clock.now))
        timer.start()
        self.addCleanup(timer.stop)
        peer = self.connect(measured=measured)
        peer.data_received(b"TIMED\nJUMPEDGES\r\n")
        self.host(1, {}, owner=1, keys=(0, 0, 0, 0))
        return peer, clock

    async def test_heading_needs_negotiation_and_current_host_support(self):
        peer = self.connect()
        self.host(1, {})
        peer.data_received(b"INPUTT 2 4 1 1\n")
        self.assertEqual(peer.seq,1)
        peer.data_received(b"HEADING\nHEADING\r\n")
        self.assertEqual(peer.link.write.call_args_list.count(call(b"HEADING 1\n")),1)
        peer.data_received(b"INPUTT 2 4 1 65536\n")
        await self.mailbox(peer,b"2 4 1")
        self.host(2, {}, extra=b"HEADING 2 1\n")
        peer.data_received(b"INPUTT 3 0 2 65536\n")
        await self.mailbox(peer,b"3 0 1 65536")
        for invalid in (b"0", b"65537", b"-1", b"999999", b"1 2"):
            peer.data_received(b"INPUTT 4 8 2 "+invalid+b"\n")
        self.assertEqual(peer.seq,3)
        self.host(3, {}, extra=b"HEADING 3 0\n")
        peer.data_received(b"INPUTT 4 8 3 32768\n")
        await self.mailbox(peer,b"4 8 1")
        self.host(4, {}, extra=b"HEADING 4 1\n")
        peer.data_received(b"INPUTT 5 4 4\n")
        await self.mailbox(peer,b"5 4 1")
        peer.data_received(b"INPUTT 6 32768 4 4096\n")
        await self.mailbox(peer,b"6 0")
        peer.data_received(b"INPUTT 7 8 3 4096\n")
        await self.mailbox(peer,b"7 0")

    async def test_heading_uses_original_press_then_independent_release(self):
        peer, _ = self.edge_peer()
        peer.data_received(b"HEADING\n")
        self.host(2, {}, owner=1, keys=(0,0,0,0), extra=b"HEADING 2 1\n")
        peer.data_received(b"INPUTT 2 18 2 1\nINPUTT 3 2 2 65536\n")
        await self.mailbox(peer,b"2 18 1 1")
        self.host(3, {1:(1,2)}, owner=1, keys=(18,0,0,0), extra=b"HEADING 3 1\n")
        await self.mailbox(peer,b"3 2 1 65536")
        self.samples(peer,(1,0),(2,0),(3,2))
        await self.mailbox(peer,b"0 0",released=True)
        self.route.first = 4
        await self.mailbox(peer,b"3 0")

    async def test_coalesced_jump_released_after_exact_paired_sample_only(self):
        peer, _ = self.edge_peer()
        peer.data_received(b"INPUTT 2 18 1\nINPUTT 3 2 1\n")
        await self.mailbox(peer, b"2 18 1")
        self.assertEqual((peer.seq, peer.mask), (3, 2))
        self.host(2, {1: (1, 2)}, owner=1, keys=(18, 0, 0, 0))
        await self.mailbox(peer, b"3 2 1")
        self.host(3, {1: (1, 3)}, owner=1, keys=(2, 0, 0, 0))
        self.samples(peer, (1, 0), (2, 2), (3, 3))

    async def test_jump_and_release_wake_writer_before_next_periodic_poll(self):
        # A recorded P1 loss sent 249 (press) and 250 (release) from
        # frame 502. Frames 503 through 505 all still reported 248.
        peer, _ = self.edge_peer()
        wake = peer.input_wakeup = asyncio.Event()
        self.host(501, {}, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 248 0 501\n")
        self.assertFalse(wake.is_set())
        await self.mailbox(peer, b"248 0 1")
        self.host(502, {1: (1, 248)}, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 249 16 502\nINPUTT 250 0 502\n")
        self.assertTrue(wake.is_set())
        wake.clear()
        await self.mailbox(peer, b"249 16 1")
        for tick in (503, 504):
            self.host(tick, {1: (1, 248)}, owner=1, keys=(0, 0, 0, 0))
            self.assertFalse(wake.is_set())
        self.host(505, {1: (1, 249)}, owner=1, keys=(16, 0, 0, 0))
        self.assertTrue(wake.is_set())
        wake.clear()
        await self.mailbox(peer, b"250 0 1")
        self.host(506, {1: (1, 250)}, owner=1, keys=(0, 0, 0, 0))
        self.assertFalse(wake.is_set())
        peer.data_received(b"INPUTT 251 8 506\n")
        self.assertFalse(wake.is_set())

    async def test_sparse_fourth_player_without_diagnostic_subscription(self):
        for _ in range(3):
            self.connect(measured=False)
        peer = self.connect(measured=False)
        peer.data_received(b"TIMED\nJUMPEDGES\n")
        for slot in (1, 2, 3):
            self.seats.release(self.peers.pop(slot))
        self.host(1, {}, owner=(0, 0, 0, 4), keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 2 16 1\nINPUTT 3 0 1\n")
        await self.mailbox(peer, b"2 16 4")
        self.host(2, {4: (4, 2)}, owner=(0, 0, 0, 4), keys=(0, 0, 0, 16))
        await self.mailbox(peer, b"3 0 4")
        self.samples(peer)

    async def test_older_hosts_and_clients_keep_latest_input(self):
        peer = self.connect()
        self.host(1, {}, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 2 16 1\nINPUTT 3 0 1\n")
        await self.mailbox(peer, b"3 0 1")
        peer.data_received(b"JUMPEDGES\n")
        self.stream.base = 1
        self.host(2, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 4 16 2\nINPUTT 5 0 2\n")
        await self.mailbox(peer, b"5 0")

    async def queued_press(self):
        # campaign-yeydh_nl P1. Three queued ticks 553..555 still read 273
        # after 274 and its immediate release 275 were sent from tick 552.
        peer, clock = self.edge_peer()
        self.host(552, {}, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 273 0 552\n")
        await self.mailbox(peer, b"273 0 1")
        peer.data_received(b"INPUTT 274 16 552\nINPUTT 275 0 552\n")
        await self.mailbox(peer, b"274 16 1")
        return peer, clock

    async def test_verified_older_samples_do_not_consume_the_jump(self):
        peer, clock = await self.queued_press()
        for tick in range(553,556):
            clock.now += .002
            self.host(tick, {1:(1,273)}, owner=1, keys=(0,0,0,0))
        await self.mailbox(peer, b"274 16 1")
        self.host(556, {1:(1,274)}, owner=1, keys=(16,0,0,0))
        await self.mailbox(peer, b"275 0 1")
        self.assertIsNone(peer.edges.pending)

    async def test_backlog_never_refreshes_the_deadline(self):
        peer, clock = await self.queued_press()
        until = peer.edges.pending.deadline
        for tick in range(553,560):
            self.host(tick, {1:(1,273)}, owner=1, keys=(0,0,0,0))
        clock.now = until - .001
        await self.mailbox(peer, b"274 16 1")
        clock.now = until
        await self.mailbox(peer, b"275 0 1")

    async def test_foreign_or_unpublished_sample_breaks_backlog(self):
        peer, _ = await self.queued_press()
        self.host(553, {1:(99,273)}, owner=1, keys=(0,0,0,0))
        for tick in (554,555):
            self.host(tick, {1:(1,273)}, owner=1, keys=(0,0,0,0))
        await self.mailbox(peer, b"275 0 1")
        peer.data_received(b"INPUTT 278 16 555\nINPUTT 279 0 555\n")
        await self.mailbox(peer, b"278 16 1")
        for tick in (556,557,558):
            self.host(tick, {1:(1,277)}, owner=1, keys=(0,0,0,0))
        await self.mailbox(peer, b"279 0 1")

    async def test_pin_expires_on_time_or_three_ticks_even_with_stale_receipts(self):
        peer, clock = self.edge_peer()
        peer.data_received(b"INPUTT 2 16 1\nINPUTT 3 0 1\n")
        await self.mailbox(peer, b"2 16 1")
        clock.now += .051
        await self.mailbox(peer, b"3 0 1")
        peer.data_received(b"INPUTT 4 16 1\nINPUTT 5 0 1\n")
        await self.mailbox(peer, b"4 16 1")
        self.host(2, {1: (99, 4)}, owner=1, keys=(16, 0, 0, 0))
        await self.mailbox(peer, b"4 16 1")
        self.host(3, {1: (1, 4)}, owner=1, keys=(0, 0, 0, 0))
        await self.mailbox(peer, b"4 16 1")
        self.host(4, {}, owner=1, keys=(0, 0, 0, 0))
        await self.mailbox(peer, b"5 0 1")

    async def test_cancel_on_new_direction_charge_pause_expiry_and_stale_tick(self):
        peer, _ = self.edge_peer()
        peer.data_received(b"INPUTT 2 48 1\nINPUTT 3 0 1\n")
        await self.mailbox(peer, b"3 0 1")
        peer.data_received(b"INPUTT 4 17 1\nINPUTT 5 4 1\n")
        await self.mailbox(peer, b"5 4 1")
        peer.data_received(b"INPUTT 6 16 1\nINPUTT 7 32768 1\n")
        await self.mailbox(peer, b"7 0")
        peer.data_received(b"INPUTT 8 16 1\nINPUTT 9 2 20\n")
        await self.mailbox(peer, b"9 0")
        peer.data_received(b"INPUTT 10 16 1\nINPUTT 11 0 1\n")
        await self.mailbox(peer, b"0 0", released=True)
        self.assertIsNone(peer.edges.pending)

    async def test_cancel_on_loss_of_actor_or_current_map(self):
        peer, _ = self.edge_peer()
        peer.data_received(b"INPUTT 2 16 1\nINPUTT 3 0 1\n")
        self.host(2, {}, owner=9, keys=(0, 0, 0, 0))
        await self.mailbox(peer, b"3 0")
        self.host(3, {}, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 4 16 3\nINPUTT 5 0 3\n")
        self.route.first = 4
        await self.mailbox(peer, b"5 0")
        self.host(4, {}, owner=1, keys=(0, 0, 0, 0))
        peer.data_received(b"INPUTT 6 16 4\nINPUTT 7 0 4\n")
        self.stream.base = 4
        await self.mailbox(peer, b"7 0")

    async def test_cancel_on_death_scene_or_encounter_wait(self):
        peer, _ = self.edge_peer()
        for i, record in enumerate((b"LIFE %d 1 4\n", b"SCENE %d 7\n", b"EGATE %d 1\n")):
            tick = 2*i + 1
            peer.data_received(b"INPUTT %d 16 %d\nINPUTT %d 0 %d\n" % (tick+1,tick,tick+2,tick))
            self.assertIsNotNone(peer.edges.pending)
            self.host(tick+1, {}, owner=1, keys=(0, 0, 0, 0), extra=record % (tick+1))
            await self.mailbox(peer, b"%d 0 1" % (tick+2))
            self.host(tick+2, {}, owner=1, keys=(0, 0, 0, 0))

    async def test_new_action_during_windows_file_retry_supersedes_jump(self):
        peer, _ = self.edge_peer()
        await self.mailbox(peer, b"1 0")
        peer.data_received(b"INPUTT 2 16 1\nINPUTT 3 0 1\n")

        def busy(*args):
            peer.data_received(b"INPUTT 4 32 1\n")
            raise PermissionError

        with patch.object(Path, "replace", busy):
            await self.mailbox(peer, b"1 0")
        self.assertNotIn(2, peer.published_inputs)
        await self.mailbox(peer, b"4 32 1")

    async def test_busy_first_seat_does_not_starve_timed_heartbeat(self):
        first = self.connect(measured=False)
        second = self.connect()
        second.data_received(b"HEADING\n")
        self.host(621, {}, extra=b"HEADING 621 1\n")
        second.data_received(b"INPUTT 369 513 621 49153\n")
        await self.mailbox(first, b"1 8")
        await self.mailbox(second, b"369 513 2 49153")
        self.host(624, {}, extra=b"HEADING 624 1\n")
        first.data_received(b"INPUTX 2 513\n")
        second.data_received(b"INPUTT 370 513 624 49153\n")
        paths = {i: self.root / f"input{i}.txt" for i in self.peers}
        replace = Path.replace

        def busy(src, dst):
            if dst == paths[1]:
                raise PermissionError
            return replace(src, dst)

        with patch.object(Path, "replace", busy):
            self.assertTrue(await server.poll_inputs(self.seats, self.peers, paths, self.previous))
        self.assertEqual(paths[1].read_bytes(), b"1 8\n")
        self.assertEqual(paths[2].read_bytes(), b"370 513 2 49153\n")
        self.host(627, {2: (2, 370)})
        self.samples(second, (621, 0), (624, 0), (627, 370))
        first.data_received(b"INPUTX 3 0\n")
        self.assertFalse(await server.poll_inputs(self.seats, self.peers, paths, self.previous))
        self.assertEqual(paths[1].read_bytes(), b"3 0\n")

    async def test_busy_expiry_rechecks_heartbeat_and_real_drop_waits_for_clear(self):
        peer, clock = self.edge_peer()
        path = self.root / "input1.txt"
        await self.mailbox(peer, b"1 0")

        async def poll():
            return await server.poll_inputs(self.seats, self.peers, {1: path}, self.previous)

        peer.data_received(b"INPUTT 2 1 1\n")
        await poll()
        clock.now += server.RELEASE_AFTER + .001
        with patch.object(Path, "replace", side_effect=PermissionError):
            self.assertTrue(await poll())
        peer.data_received(b"INPUTT 3 1 1\n")
        self.assertFalse(await poll())
        self.assertEqual(path.read_bytes(), b"3 1 1\n")

        # A failed active write is not a heartbeat or a sample receipt.
        peer.data_received(b"INPUTT 4 2 1\n")
        with patch.object(Path, "replace", side_effect=PermissionError):
            self.assertTrue(await poll())
        clock.now += server.RELEASE_AFTER + .001
        self.assertFalse(await poll())
        self.assertEqual(path.read_bytes(), b"0 0\n")
        self.assertNotIn(4, peer.published_inputs)
        self.assertIn(1, self.peers)

        peer.data_received(b"INPUTT 5 1 1\n")
        await poll()
        def abort():
            peer.link.is_closing.return_value = True

        peer.link.abort.side_effect = abort
        clock.now += server.DROP_AFTER + .001
        with patch.object(Path, "replace", side_effect=PermissionError):
            self.assertTrue(await poll())
        peer.link.abort.assert_called_once()
        self.assertIn(1, self.peers)
        self.assertFalse(await poll())
        self.assertEqual(path.read_bytes(), b"0 0\n")
        self.assertNotIn(1, self.peers)

    async def test_stalled_staging_never_publishes_or_acknowledges_expired_command(self):
        clock = SimpleNamespace(now=30.)
        path = self.root / "input1.txt"
        audit = StringIO()
        write = Path.write_bytes

        def delayed(tmp, data):
            result = write(tmp, data)
            if data == b"7290 1 1\n":
                clock.now += .4407516
            return result

        with patch.object(server, "time", SimpleNamespace(monotonic=lambda: clock.now)):
            peer = self.connect(audit=audit)
            self.host(21774, {})
            peer.data_received(b"INPUTT 7289 1 21774\n")
            await self.mailbox(peer, b"7289 1 1")
            peer.data_received(b"INPUTT 7290 1 21774\n")
            with patch.object(Path, "write_bytes", delayed):
                await server.poll_inputs(self.seats, self.peers, {1: path}, self.previous)
            self.assertEqual(path.read_bytes(), b"0 0\n")
            self.assertTrue(peer.released)
            self.assertNotIn(7290, peer.published_inputs)
            self.assertEqual([r.split()[4] for r in audit.getvalue().splitlines()
                              if r.startswith("COMMIT ")], ["7289", "0"])
            self.host(21777, {1: (1, 7290)})
            peer.data_received(b"INPUTT 7291 1 21777\n")
            await self.mailbox(peer, b"7291 1 1")
            self.host(21779, {1: (1, 7291)})
            self.samples(peer, (21774, 0), (21777, 0), (21779, 7291))

    @unittest.skipUnless(os.name == "nt", "Windows mailbox byte locks")
    async def test_recovery_hint_ends_on_stale_close_or_timeout_before_seat_reuse(self):
        import msvcrt
        clock = SimpleNamespace(now=30.)
        path = self.root / "input1.txt"

        async def poll():
            return await server.poll_inputs(self.seats, self.peers, {1: path}, self.previous)

        def hint(expected):
            probe.seek(5)
            if expected:
                with self.assertRaises(PermissionError):
                    msvcrt.locking(probe.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                msvcrt.locking(probe.fileno(), msvcrt.LK_NBLCK, 1)
                msvcrt.locking(probe.fileno(), msvcrt.LK_UNLCK, 1)

        with patch.object(server, "time", SimpleNamespace(monotonic=lambda: clock.now)), \
                (self.root/"input.sync").open("w+b", buffering=0) as lock, \
                (self.root/"input.sync").open("r+b", buffering=0) as probe:
            peer = self.connect(lock=lock)
            self.host(1, {})
            peer.data_received(b"INPUTT 2 4 1\n")
            await self.mailbox(peer, b"2 4 1")
            clock.now += .4
            await poll()
            peer.data_received(b"INPUTT 3 4 1\n")
            hint(True)
            peer.data_received(b"INPUTT 4 0 0\n")
            hint(False)
            peer.data_received(b"INPUTT 5 4 1\n")
            hint(True)
            peer.link.is_closing.return_value = True
            peer.connection_lost(None)
            hint(False)
            await poll()
            resumed = self.connect(token=peer.token, lock=lock)
            self.host(2, {})
            resumed.data_received(b"INPUTT 2 4 2\n")
            hint(False)
            await self.mailbox(resumed, b"2 4 2")
            clock.now += .4
            await poll()
            resumed.data_received(b"INPUTT 3 4 2\n")
            peer.connection_lost(None)  # A late old callback cannot unlock the new lease.
            hint(True)
            resumed.link.abort.side_effect = lambda: setattr(resumed.link.is_closing, "return_value", True)
            clock.now += server.DROP_AFTER
            await poll()
            hint(False)
            self.assertNotIn(1, self.peers)
            clock.now += server.HOLD_SECONDS
            fresh = self.connect(lock=lock)
            self.assertEqual(fresh.slot, 1)
            self.assertGreater(fresh.lease.generation, resumed.lease.generation)
            self.assertFalse(fresh.published_inputs or fresh.fence.pending)
            self.assertEqual(path.read_bytes(), b"0 0\n")
            self.host(3, {1: (2, 2)})
            # Even its own idle startup release cannot turn the previous
            # occupant's last native read into this socket's recovery.
            clock.now += .4
            await poll()
            self.assertTrue(fresh.released)
            fresh.data_received(b"INPUTT 2 4 3\n")
            hint(False)
            self.samples(fresh, (3, 0))
            await poll()
            self.assertEqual(self.previous[1], (2, 4, fresh.lease.generation))

    async def test_stalled_rename_clears_on_same_pass_and_cannot_supply_a_receipt(self):
        peer, clock = self.edge_peer()
        path = self.root / "input1.txt"
        await self.mailbox(peer, b"1 0")
        peer.data_received(b"INPUTT 2 4 1\n")
        replace = Path.replace
        writes = []

        def delayed(tmp, dest):
            writes.append(tmp.read_bytes())
            if len(writes) == 1:
                clock.now += .441
            return replace(tmp, dest)

        with patch.object(Path, "replace", delayed):
            await server.poll_inputs(self.seats, self.peers, {1: path}, self.previous)
        self.assertEqual(writes, [b"2 4 1\n", b"0 0\n"])
        self.assertNotIn(2, peer.published_inputs)
        self.host(2, {1: (1, 2)})
        self.samples(peer, (1, 0), (2, 0))

    async def test_clock_tag_follows_retained_press_and_safety_zero_has_no_receipt(self):
        peer, clock = self.edge_peer()
        peer.fence = Mock(pending=False)
        peer.fence.supports_clock.return_value = True
        with patch.object(server, "audit_ns", side_effect=[1000, 2000, 3000, 4000]):
            peer.data_received(b"INPUTT 2 20 1\nINPUTT 3 4 1\n")
            await self.mailbox(peer, b"2 20 1@1000")
            clock.now += .051
            await self.mailbox(peer, b"3 4 1@2000")
            peer.data_received(b"INPUTT 4 0 0\n")
            await self.mailbox(peer, b"4 0")
            self.host(2, {1: (1, 4)})
            peer.data_received(b"INPUTT 5 0 2\n")
            await self.mailbox(peer, b"5 0 1@4000")
            self.host(3, {1: (1, 5)})
            self.samples(peer, (1, 0), (2, 0), (3, 5))

    async def test_whale_world_stall_releases_both_seats_until_new_heartbeat(self):
        # hho_7cnw: the relay saw sequence 263 at WORLD 318, then no
        # heartbeat for 1043 ms. Few simulated frames do not extend a lease.
        clock = SimpleNamespace(now=30.)
        audit = StringIO()
        with patch.object(server, "time", SimpleNamespace(monotonic=lambda: clock.now)):
            first = self.connect(measured=False, audit=audit)
            second = self.connect(audit=audit)
            second.data_received(b"HEADING\n")
            paths = {i: self.root / f"input{i}.txt" for i in self.peers}
            written = {i: (0, 0) for i in self.peers}

            async def poll(elapsed, p1, p2):
                clock.now = 30. + elapsed
                await server.poll_inputs(self.seats, self.peers, paths, written)
                self.assertEqual([paths[i].read_bytes() for i in (1, 2)], [p1, p2])

            self.host(318, {}, extra=b"HEADING 318 1\n")
            first.data_received(b"INPUTX 263 1\n")
            second.data_received(b"INPUTT 263 1 318 49153\n")
            await poll(.003, b"263 1\n", b"263 1 2 49153\n")
            self.host(319, {2: (2, 263)}, extra=b"HEADING 319 1\n")
            await poll(.349, b"263 1\n", b"263 1 2 49153\n")
            await poll(.433, b"0 0\n", b"0 0\n")
            self.host(321, {})
            await poll(1.017, b"0 0\n", b"0 0\n")
            self.host(328, {}, extra=b"HEADING 328 1\n")
            clock.now = 31.043
            first.data_received(b"INPUTX 264 1\n")
            second.data_received(b"INPUTT 264 1 321 49153\n")
            await poll(1.050, b"264 1\n", b"264 1 2 49153\n")
            self.samples(second, (318, 0), (319, 263), (321, 0), (328, 0))
            self.host(337, {2: (2, 264)})
            self.samples(second, (337, 264))
            self.assertEqual(audit.getvalue().count(" EXPIRED\n"), 2)

    async def test_loopback_timed_recovery_wakes_writer_without_a_jump_or_mask_change(self):
        # Morb_10 4621: a host stall expired P2's 1584. The next valid
        # command reached the parser before the poll, but not the mailbox.
        clock = SimpleNamespace(now=30.)
        timer = patch.object(server, "time", SimpleNamespace(monotonic=lambda: clock.now))
        timer.start()
        self.addCleanup(timer.stop)
        self.connect(measured=False)
        wake = asyncio.Event()
        listener = await asyncio.get_running_loop().create_server(
            lambda: server.Peer(self.peers, self.seats, self.baseline, self.stream, wake),
            "127.0.0.1", 0)
        self.addAsyncCleanup(listener.wait_closed)
        self.addCleanup(listener.close)
        reader, writer = await asyncio.open_connection(*listener.sockets[0].getsockname())
        self.addAsyncCleanup(writer.wait_closed)
        self.addCleanup(writer.close)

        async def exchange(data, marker):
            writer.write(data)
            await writer.drain()
            return await asyncio.wait_for(reader.readuntil(marker), 2)

        await exchange(b"JOIN\n", b"ID 2\n")
        await exchange(b"TIMED\nSAMPLES\nHEADING\nINPUTT 1 0 0\nROSTER\n", b"NAME 2 Player 2\n")
        paths = {i: self.root / f"input{i}.txt" for i in self.peers}
        written = {i: (0, 0) for i in paths}

        async def poll(expected):
            await server.poll_inputs(self.seats, self.peers, paths, written)
            self.assertEqual(paths[2].read_bytes(), expected)

        self.host(4614, {}, extra=b"HEADING 4614 1\n")
        await exchange(b"INPUTT 1584 1 4614 16385\nNAME First\n", b"NAME 2 First\n")
        await poll(b"1584 1 2 16385\n")
        self.assertFalse(wake.is_set())
        self.host(4617, {2: (2, 1584)}, extra=b"HEADING 4617 1\n")
        clock.now += 1.004
        await poll(b"0 0\n")
        self.host(4620, {}, extra=b"HEADING 4620 1\n")
        reply = await exchange(b"INPUTT 1584 1 4617 16385\nNAME Repeat\n", b"NAME 2 Repeat\n")
        self.assertIn(b"SAMPLE 4620 0\n", reply)
        self.assertFalse(wake.is_set())
        await poll(b"0 0\n")
        clock.now += .020
        await exchange(b"INPUTT 1585 1 4617 16385\nNAME Fresh\n", b"NAME 2 Fresh\n")
        self.assertTrue(wake.is_set())
        self.assertNotIn(1585, self.peers[2].published_inputs)
        wake.clear()
        await poll(b"1585 1 2 16385\n")
        self.host(4621, {2: (2, 1585)}, extra=b"HEADING 4621 1\n")
        reply = await exchange(b"INPUTT 1586 1 4620 16385\nNAME Next\n", b"NAME 2 Next\n")
        self.assertIn(b"SAMPLE 4621 1585\n", reply)
        self.assertFalse(wake.is_set())
        clock.now += .351
        await poll(b"0 0\n")
        await exchange(b"INPUTT 1587 1 4617 16385\nNAME Stale\n", b"NAME 2 Stale\n")
        self.assertFalse(wake.is_set())
        await poll(b"1587 0\n")

    async def test_permanent_mailbox_failure_is_bounded_even_with_fresh_input(self):
        peer = self.connect(measured=False)
        path = self.root / "input1.txt"
        with patch.object(Path, "replace", side_effect=PermissionError):
            for seq in range(2, server.PUBLISH_ATTEMPTS + 1):
                peer.data_received(b"INPUTX %d 1\n" % seq)
                self.assertIsNone(await peer.publish_input(path, None, False))
            with self.assertRaises(PermissionError):
                await peer.publish_input(path, None, False)

    async def test_loopback_pause_and_transfer_cancel_inflight_jump(self):
        # Freeze the relay clock only. Cancellation must not depend on the
        # 50 ms deadline or the speed of a particular Windows machine.
        timer = patch.object(server, "time", SimpleNamespace(monotonic=lambda: 30.))
        timer.start()
        self.addCleanup(timer.stop)
        listener = await asyncio.get_running_loop().create_server(
            lambda: server.Peer(self.peers, self.seats, self.baseline, self.stream),
            "127.0.0.1", 0)
        self.addAsyncCleanup(listener.wait_closed)
        self.addCleanup(listener.close)
        reader, writer = await asyncio.open_connection(*listener.sockets[0].getsockname())
        self.addAsyncCleanup(writer.wait_closed)
        self.addCleanup(writer.close)

        async def exchange(data, marker):
            # A NAME echo after INPUTT proves TCP parsing reached that command.
            writer.write(data)
            await writer.drain()
            return await asyncio.wait_for(reader.readuntil(marker), 2)

        await exchange(b"JOIN\n", b"ID 1\n")
        await exchange(b"TIMED\nJUMPEDGES\nSAMPLES\nINPUTT 1 0 0\nROSTER\n",
                       b"NAME 1 Player 1\n")
        peer = self.peers[1]
        await self.mailbox(peer, b"1 0")
        self.host(1, {}, owner=1, keys=(0, 0, 0, 0))
        await exchange(b"INPUTT 2 16 1\nINPUTT 3 0 1\nNAME First\n", b"NAME 1 First\n")
        commit = server.publish

        async def interrupted(path, *status, guard, **kwargs):
            self.assertTrue(guard())
            if status[0] == 2:
                await exchange(b"INPUTT 4 32768 1\nNAME Pause\n", b"NAME 1 Pause\n")
            else:
                self.assertEqual(status, (5, 16, 1))
                self.route.first = 2
                # The route change alone must cancel publication, even if the
                # client has not submitted a heartbeat for the new map.
                await exchange(b"NAME Transfer\n", b"NAME 1 Transfer\n")
            self.assertFalse(guard())
            return await commit(path, *status, guard=guard, **kwargs)

        with patch.object(server, "publish", interrupted):
            await self.mailbox(peer, b"1 0")
        self.assertTrue(peer.paused)
        await self.mailbox(peer, b"4 0")
        await exchange(b"INPUTT 5 16 1\nINPUTT 6 0 1\nNAME Second\n", b"NAME 1 Second\n")
        with patch.object(server, "publish", interrupted):
            await self.mailbox(peer, b"4 0")
        await self.mailbox(peer, b"6 0")
        self.assertFalse(peer.published_inputs)

        # A stale receipt cannot ACK the cancelled command. A fresh tap can
        # be delivered normally in the new map, followed by its release.
        self.host(2, {1: (1, 5)}, owner=1, keys=(0, 0, 0, 0))
        reply = await exchange(b"INPUTT 7 16 2\nINPUTT 8 0 2\nNAME Third\n", b"NAME 1 Third\n")
        self.assertIn(b"SAMPLE 2 0\n", reply)
        await self.mailbox(peer, b"7 16 1")
        self.host(3, {1: (1, 7)}, owner=1, keys=(16, 0, 0, 0))
        reply = await exchange(b"NAME Final\n", b"NAME 1 Final\n")
        self.assertIn(b"SAMPLE 3 7\n", reply)
        await self.mailbox(peer, b"8 0 1")

    async def test_only_host_sampled_mailbox_sequence_reaches_its_subscriber(self):
        legacy = self.connect(measured=False)
        self.connect(measured=False)
        self.connect(measured=False)
        peer = self.connect()
        self.host(10)  # Legacy host. Neither mailbox may have a third field.
        peer.data_received(b"INPUTT 2 8 10\n")
        await self.mailbox(peer, b"2 8")
        self.host(11, {})
        self.samples(peer, (11, 0))
        await self.mailbox(legacy, b"1 8")
        peer.data_received(b"INPUTT 3 8 11\nINPUTT 4 8 11\n")
        await self.mailbox(peer, b"4 8 4")
        peer.data_received(b"INPUTT 5 0 11\nSAMPLE 12 5\n")
        await self.mailbox(peer, b"5 0 4")
        self.host(12, {1: (1, 1), 4: (4, 3)})  # Skipped before publication.
        self.host(13, {4: (4, 4)})  # Delayed report of the previous command.
        self.host(14, {4: (4, 4)})  # One held command can span several ticks.
        self.host(15, {4: (4, 5)})
        self.host(16, {4: (4, 4)})  # Cannot move acknowledgements backwards.
        self.samples(peer, (12, 0), (13, 4), (14, 4), (15, 5), (16, 0))
        self.samples(legacy)

    async def test_audit_separates_raw_commands_from_paused_stale_and_expired_writes(self):
        audit = StringIO()
        peer = self.connect(audit=audit)
        self.host(10, {})
        peer.data_received(b"NAME Private\nINPUTT 2 18 10\nINPUTT 3 2 10\n")
        await self.mailbox(peer, b"3 2 1")
        await self.mailbox(peer, b"3 2 1")  # Not another write.
        peer.data_received(b"INPUTT 4 32768 10\n")
        await self.mailbox(peer, b"4 0")
        peer.data_received(b"INPUTT 5 18 5\n")
        await self.mailbox(peer, b"5 0")
        await self.mailbox(peer, b"0 0", released=True)
        rows = [line.split() for line in audit.getvalue().splitlines()]
        self.assertEqual([" ".join([r[0], *r[2:]]) for r in rows], [
            "RECV 1 1 1 0 0 0 STALE",
            "RECV 1 1 2 18 10 10 OK", "RECV 1 1 3 2 10 10 OK",
            "COMMIT 1 1 3 2 10 1 OK",
            "RECV 1 1 4 32768 10 10 PAUSE", "COMMIT 1 1 4 0 10 0 PAUSE",
            "RECV 1 1 5 18 10 5 STALE", "COMMIT 1 1 5 0 10 0 STALE",
            "COMMIT 1 1 0 0 10 0 EXPIRED"])
        times = [int(r[1]) for r in rows]
        self.assertGreater(times[0], 0)
        self.assertEqual(times, sorted(times))
        self.assertNotIn(peer.token.decode(), audit.getvalue())

    async def test_legacy_audit_uses_latest_complete_host_world_without_subscribing(self):
        audit = StringIO()
        peer = self.connect(measured=False, audit=audit)
        self.host(1025, {})
        peer.data_received(b"INPUTX 2 18\n")
        await self.mailbox(peer, b"2 18")
        receipt, commit = audit.getvalue().splitlines()[-2:]
        self.assertEqual(receipt.split()[2:], "1 1 2 18 1025 0 OK".split())
        self.assertEqual(commit.split()[2:], "1 1 2 18 1025 0 OK".split())
        self.assertFalse(peer.timed or peer.samples or peer.playable)

    async def test_from_legacy_peers_to_two_real_mailboxes_with_no_audit_on_wire(self):
        ready = asyncio.get_running_loop().create_future()
        clients = []
        with patch.dict(os.environ, OSO_INPUT_AUDIT=str(self.root)):
            task = asyncio.create_task(server.serve(self.root, 0, ready=ready.set_result))
            try:
                port = await asyncio.wait_for(ready, 3)
                for seat in (1, 2):
                    reader, writer = await asyncio.open_connection("127.0.0.1", port)
                    clients.append(writer)
                    writer.write(b"JOIN\n")
                    self.assertEqual(await asyncio.wait_for(reader.readline(), 2), b"ID %d\n" % seat)
                    writer.write(b"INPUTX 1 18\n")
                    await writer.drain()
                for _ in range(100):
                    with suppress(PermissionError):
                        if all((self.root / f"input{s}.txt").read_bytes() == b"1 18\n" for s in (1, 2)):
                            break
                    await asyncio.sleep(.01)
                else:
                    self.fail("Both legacy commands must be delivered")
                for client in clients:
                    client.write(b"ROSTER\n")
                self.assertEqual(await asyncio.wait_for(reader.readline(), 2), b"ROSTER 3\n")
            finally:
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await task
                for client in clients:
                    client.close()
                    await client.wait_closed()
        rows = [line.split() for line in (self.root / "relay.input.log").read_text().splitlines()]
        self.assertEqual(len(rows), 4)
        for seat in ("1", "2"):
            self.assertEqual([[r[0], *r[2:]] for r in rows if r[2] == seat],
                             [[event, seat, seat, "1", "18", "0", "0", "OK"]
                              for event in ("RECV", "COMMIT")])

    async def test_input_arriving_during_atomic_publish_cannot_claim_earlier_sample(self):
        peer = self.connect()
        self.host(1, {})
        peer.data_received(b"INPUTT 2 8 1\n")
        real_publish = server.publish

        async def delayed(path, *status, **kwargs):
            peer.data_received(b"INPUTT 3 8 1\n")
            return await real_publish(path, *status, **kwargs)

        with patch.object(server, "publish", delayed):
            await self.mailbox(peer, b"2 8 1")
        self.host(2, {1: (1, 3)})
        self.host(3, {1: (1, 2)})
        self.samples(peer, (1, 0), (2, 0), (3, 2))

    async def test_resume_rotates_input_lease_despite_same_actor_and_sequence(self):
        audit = StringIO()
        old = self.connect(audit=audit)
        self.host(1, {})
        old.data_received(b"INPUTT 2 8 1\n")
        await self.mailbox(old, b"2 8 1")
        self.host(2, {1: (1, 2)})
        old.link.is_closing.return_value = True
        await self.mailbox(old, b"0 0", released=True)
        self.seats.release(old)
        del self.peers[old.slot]
        peer = self.connect(token=old.token, audit=audit)
        self.assertEqual(self.seats.identities[0], 1)
        self.assertEqual(peer.lease.generation, 2)
        peer.data_received(b"BASELINE\n")
        self.samples(peer, (2, 0))
        peer.data_received(b"INPUTT 2 8 2\n")
        await self.mailbox(peer, b"2 8 2")
        self.host(3, {1: (1, 2)})
        self.host(4, {1: (2, 2)})
        self.samples(peer, (3, 0), (4, 2))
        commits = [line.split()[2:] for line in audit.getvalue().splitlines() if line.startswith("COMMIT ")]
        self.assertEqual(commits, ["1 1 2 8 1 1 OK".split(), "1 1 0 0 2 0 CLOSED".split(),
                                   "1 2 2 8 2 2 OK".split()])
        for token in (old.token, peer.token):
            self.assertNotIn(token.decode(), audit.getvalue())

    async def test_lost_actor_invalidates_history_even_if_same_owner_returns(self):
        peer = self.connect()
        self.host(1, {}, owner=1)
        peer.data_received(b"INPUTT 2 8 1\n")
        await self.mailbox(peer, b"2 8 1")
        self.host(2, {1: (1, 2)}, owner=99)
        await self.mailbox(peer, b"2 0")
        self.host(3, {1: (1, 2)}, owner=1)
        peer.data_received(b"INPUTT 3 8 3\n")
        await self.mailbox(peer, b"3 8 1")
        self.host(4, {1: (1, 3)}, owner=1)
        self.samples(peer, (1, 0), (2, 0), (3, 0), (4, 3))

    async def test_neutralization_transfer_and_wipe_invalidate_samples(self):
        peer = self.connect()
        self.host(1, {})
        peer.data_received(b"INPUTT 2 8 2\n")  # Future tick.
        await self.mailbox(peer, b"2 0")
        peer.data_received(b"INPUTT 3 32768 1\n")
        await self.mailbox(peer, b"3 0")
        peer.data_received(b"INPUTT 4 16 1\n")
        await self.mailbox(peer, b"4 16 1")
        self.host(2, {1: (1, 2)})
        self.host(3, {1: (1, 3)})
        self.route.first = 4
        await self.mailbox(peer, b"4 0")
        self.host(4, {1: (1, 4)})
        peer.data_received(b"INPUTT 5 0 4\n")
        await self.mailbox(peer, b"5 0 1")
        self.host(5, {1: (1, 5)})
        self.stream.base = 5
        await self.mailbox(peer, b"5 0")
        self.host(6, {1: (1, 5)})
        self.samples(peer, (1, 0), (2, 0), (3, 0), (4, 0), (5, 5), (6, 0))


if __name__ == "__main__":
    unittest.main()
