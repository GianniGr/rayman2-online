"""Loopback party, real transfer and wipe supervisor; simulate only the engine."""
import asyncio
import os
import unittest
from unittest.mock import patch

from . import host, test_wipe as vectors, test_wipe_session as sessions
from .client import Client


class HeldWipe(unittest.IsolatedAsyncioTestCase):
    asyncSetUp = sessions.WipeFlow.asyncSetUp
    frame = sessions.WipeFlow.frame
    publish = sessions.WipeFlow.publish
    ticket = sessions.WipeFlow.ticket

    async def party(self, count, lost, full=False, bad=None):
        self.args.players = self.args.capacity = count
        self.args.level = "Jail_20"
        ready = asyncio.get_running_loop().create_future()
        self.args.on_ready = ready.set_result
        clients = []
        mask = (1 << count) - 1
        remaining = mask ^ (1 << lost)
        ids = tuple(i+1 if i < count else 0 for i in range(4))

        def presence():
            return tuple(map(int, (self.box / "presence.txt").read_bytes().split()))

        def depart(env):
            self.assertEqual(presence(), (mask, *ids))
            self.epoch = int(env["OSO_HEALTH_EPOCH"])
            rows = tuple((owner, 24-i, 30, 110, 12) if owner else vectors.EMPTY
                         for i, owner in enumerate(ids))
            self.block = vectors.LIVE._replace(epoch=self.epoch, presence=mask, continuation=mask,
                                               rows=rows, fixed=rows[0][1:])
            self.frame(50)
            self.pair = vectors.snapshot(50, entry=True, block=self.block)
            (self.box / "checkpoint-state.exit").write_bytes(self.pair[1])
            (self.box / "transition.txt").write_bytes(b"50 Learn_10\n")
            (self.box / "transition-entry.txt").write_bytes(b"50 1 2 3\n")

        def die(env):
            self.assertEqual(env["OSO_ENTRY"], "1 2 3")
            self.assertEqual(int(env["OSO_HEALTH_EPOCH"]), self.epoch)
            if full:
                self.pair = self.publish(90)
            rows = tuple((owner, 9+i, 30, 110, 9+i) if owner else vectors.EMPTY
                         for i, owner in enumerate(ids))
            with (self.box / "world.txt").open("ab") as out:
                life = b"LIFE %d %d " + (b"0 0 0 0\n" if count > 2 else b"0\n")
                out.write(life % (120, remaining if bad == "living" else mask))
                actors = list(ids)
                if bad == "owner":
                    actors[lost] += 10
                if bad != "missing":
                    out.write(b"OWNERS 120 %d %d %d %d\n" % tuple(actors))
            self.frame(120)
            self.marker.write_bytes(b"120\n")
            self.proof.write_bytes(vectors.evidence(bytes.fromhex(env["OSO_WIPE_RUN"]), self.pair,
                                                    tick=120, mask=mask, zero=mask, rows=rows,
                                                    epoch=self.epoch))
            # The relay keeps accepting sockets during engine teardown. Wait
            # for a real reservation, not a manually rewritten presence file.
            clients[lost].writer.close()
            while presence()[0] == mask:
                yield None
            self.assertEqual(presence(), (remaining, *ids))

        def recover(env):
            raw = self.ticket(env, self.pair, 120)
            self.assertEqual(raw[88], mask)
            self.assertEqual(presence(), (remaining, *ids))
            if full:
                self.result.write_bytes(b"OK\n")
            self.ack.write_bytes(raw)
            self.frame(121)
            self.restart.set()
            while presence()[0] != mask:
                yield None
            self.assertEqual(presence(), (mask, *ids))
            drivers = tuple(map(int, (self.box / "drivers.txt").read_bytes().split()))
            self.assertGreater(drivers[5+lost], count)
            self.frame(125)

        def launch(command, *, env, **kwargs):
            step = (depart, die, recover)[len(self.launches)]
            self.launches.append(env)
            return sessions.Process(step(env))

        self.restart = asyncio.Event()
        clean = {k: v for k, v in os.environ.items() if not k.startswith("OSO_")}
        with patch.object(host, "ROOT", self.root), patch.dict(os.environ, clean, clear=True), \
                patch.object(host.subprocess, "Popen", launch):
            task = asyncio.create_task(host.session(self.box, self.args, self.closed))
            resumed = asyncio.create_task(self.restart.wait())
            try:
                address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
                for _ in range(count):
                    clients.append(await Client.connect(address, claim=True))
                    await clients[-1].send(0)
                done, _ = await asyncio.wait((task, resumed), timeout=4,
                                             return_when=asyncio.FIRST_COMPLETED)
                if task in done:
                    await task
                self.assertIn(resumed, done)
                fresh = await Client.connect(address, resume=clients[lost].token)
                clients.append(fresh)
                self.assertEqual(fresh.slot, lost+1)
                self.assertNotEqual(fresh.token, clients[lost].token)
                await fresh.send(0)
                await asyncio.wait_for(task, 4)
                self.assertEqual(len(self.launches), 3)
                self.assertEqual(host.recovery_report(self.save)["tick"], 90 if full else None)
            finally:
                task.cancel()
                resumed.cancel()
                await asyncio.gather(task, resumed, return_exceptions=True)
                await asyncio.gather(*(client.close() for client in clients))

    async def test_p2_drops_after_entry_wipe(self):
        await self.party(2, 1)

    async def test_p1_drops_after_checkpoint_wipe(self):
        await self.party(3, 0, full=True)

    async def test_p4_drops_after_checkpoint_wipe(self):
        await self.party(4, 3, full=True)

    async def test_missing_owners(self):
        with self.assertRaisesRegex(ValueError, "changed roster"):
            await self.party(2, 1, bad="missing")

    async def test_disagreeing_owners(self):
        with self.assertRaisesRegex(ValueError, "changed roster"):
            await self.party(3, 1, bad="owner")

    async def test_disagreeing_life(self):
        with self.assertRaisesRegex(ValueError, "changed roster"):
            await self.party(4, 2, bad="living")
