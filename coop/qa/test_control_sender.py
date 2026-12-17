"""Exercise the diagnostic peers' input scheduler without a host or sockets."""
import asyncio
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

if __package__:
    from . import p2_combat_live as combat
else:
    import p2_combat_live as combat


def row(hp=9):
    return (0, 0, hp, 9, (16813, -3342, -18560), (16806, -3341, -18552))


class ControlSenderTests(unittest.IsolatedAsyncioTestCase):
    async def test_only_complete_target_world_wakes_after_publication(self):
        frames = {}
        published = []
        changed = SimpleNamespace(set=lambda: published.append(tuple(frames)))
        actor = "16,araignee,ARG_Araignee,14,9,9,16806,-3341,-18552"
        records = []
        for tick in range(1, 5):
            records.extend([f"ACTIVE {tick} {1 if tick == 1 else 3}",
                            f"STATE {tick} 1 2 3 1 16813 -3342 -18560"])
            if tick != 2:
                records.append(f"KEYS {tick} 0 0 0 0")
            entity = actor.replace("16,", "17,") if tick == 3 else actor
            records.append(f"WORLD {tick} 12 12 1 0 {entity}")
        client = SimpleNamespace(receive=AsyncMock(side_effect=[*records, EOFError]))
        await combat.receive(client, frames, combat.TARGETS["GLob_30"], updated=changed)
        self.assertEqual(published, [(4,)])
        self.assertEqual(frames, {4: row()})

    async def test_changed_masks_send_immediately_and_refresh_when_frames_stall(self):
        changed = asyncio.Event()
        frames = {}
        now = 0
        sent = [[], []]
        # Milliseconds on a virtual clock. Unchanged rows must not move
        # the 50 ms deadline. A burst should use the most recent row.
        schedule = iter([(5, [55]), (10, [56]), (48, [57]), (55, []),
                         (60, [58, 59]), (110, [])])

        async def advance(waiter, timeout):
            nonlocal now
            try:
                step = next(schedule, None)
                if step is None:
                    raise ConnectionError
                at, ticks = step
                deadline = now + timeout * 1000
                now = at
                if not ticks:
                    self.assertAlmostEqual(deadline, now)
                    raise asyncio.TimeoutError
                self.assertLess(now, deadline)
                for tick in ticks:
                    frames[tick] = row(0 if tick == 59 else 9)
                    changed.set()
                await waiter
            finally:
                waiter.close()

        def peer(seat):
            async def send(mask):
                sent[seat].append((now, mask))
            return SimpleNamespace(send_extended=send)

        clock = SimpleNamespace(time=lambda: now / 1000)
        timers = SimpleNamespace(get_running_loop=lambda: clock, gather=asyncio.gather,
                                 wait_for=advance, TimeoutError=asyncio.TimeoutError)
        with patch.object(combat, "asyncio", timers):
            await combat.controls([peer(0), peer(1)], frames, "GLob_30", True,
                                  defeat=True, updated=changed)
        self.assertEqual(sent[1], [(0, 0), (5, 2), (55, 2), (60, 0), (110, 0)])
        self.assertTrue(all(mask == 0 for _, mask in sent[0]))

    async def test_update_during_send_is_still_pending_at_next_wait(self):
        frames = {}
        observed = []
        sent = []

        class ObservedEvent(asyncio.Event):
            async def wait(self):
                observed.append(self.is_set())
                return await super().wait()

        changed = ObservedEvent()

        async def send(mask):
            sent.append(mask)
            if len(sent) == 1:
                frames[55] = row()
                changed.set()
            else:
                raise ConnectionError

        peers = [SimpleNamespace(send_extended=AsyncMock()), SimpleNamespace(send_extended=send)]
        await asyncio.wait_for(combat.controls(peers, frames, "GLob_30", True,
                                               defeat=True, updated=changed), 2)
        self.assertEqual(observed, [True])
        self.assertEqual(sent, [0, 2])
        self.assertFalse(changed.is_set())

    async def test_cancellation_interrupts_frame_wait(self):
        waiting = asyncio.Event()

        class ObservedEvent(asyncio.Event):
            async def wait(self):
                waiting.set()
                return await super().wait()

        peers = [SimpleNamespace(send_extended=AsyncMock()) for _ in range(2)]
        task = asyncio.create_task(combat.controls(peers, {}, "GLob_30", True,
                                                   defeat=True, updated=ObservedEvent()))
        try:
            await asyncio.wait_for(waiting.wait(), 2)
        finally:
            task.cancel()
            with self.assertRaises(asyncio.CancelledError):
                await asyncio.wait_for(task, 2)

    async def test_unsubscribed_route_retains_regular_polling(self):
        peers = [SimpleNamespace(send_extended=AsyncMock()) for _ in range(2)]
        sleep = AsyncMock(side_effect=[None, ConnectionError])
        timers = SimpleNamespace(get_running_loop=asyncio.get_running_loop,
                                 gather=asyncio.gather, sleep=sleep)
        with patch.object(combat, "asyncio", timers):
            await combat.controls(peers, {}, "Water_10", True)
        self.assertEqual([call.args for call in sleep.await_args_list], [(.05,), (.05,)])
        self.assertEqual([p.send_extended.await_count for p in peers], [2, 2])


if __name__ == "__main__":
    unittest.main()
