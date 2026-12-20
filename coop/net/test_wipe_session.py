"""Real host session, loopback listener and disk slots; only Popen is simulated."""
import asyncio
import hashlib
import json
import os
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from . import checkpoints as cp, host, wipe
from .client import Client
from .progress import Progress
from .test_wipe import DEAD, EMPTY, LEVEL, LIVE, evidence, snapshot


class Process:
    """Each yield allows one normal host poll, including relay and save checks."""
    def __init__(self, events):
        self.events = iter(events or ())
        self.returncode = None

    def poll(self):
        if self.returncode is None:
            self.returncode = next(self.events, 0)
        return self.returncode


class WipeFlow(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.box = self.root / "host"
        self.box.mkdir()
        self.save = self.root / "party.json"
        self.closed = asyncio.Event()
        exe = self.root / "patched/build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.touch()
        (self.root / "runtime.py").touch()
        for name in (LEVEL, "Jail_20", "Mapmonde", "Bonux", "Morb_00"):
            (self.root / "Data/World/Levels" / name).mkdir(parents=True)
        (self.root / "patched/local.json").write_text(json.dumps({"gog": str(self.root / "test.exe")}))
        rules = self.root / "rules"
        rules.write_bytes(b"# synthetic\n")
        self.args = SimpleNamespace(bind="127.0.0.1", port=0, players=1, frames=500,
                                    rules=rules, campaign=self.save, level=LEVEL)
        self.launches = []
        self.proof = self.box / "wipe-evidence.bin"
        self.ack = self.box / "wipe-applied.bin"
        self.result = self.box / "restore-result.txt"
        self.restore = self.box / "restore.txt"
        self.marker = self.box / "wipe.txt"

    async def play(self, *steps, **extra):
        ready = asyncio.get_running_loop().create_future()
        self.args.on_ready = ready.set_result

        def launch(command, *, env, **kwargs):
            number = len(self.launches)
            self.launches.append(env)
            self.assertLess(number, len(steps), "unexpected retry")
            self.assertEqual(command[1], "-B")
            self.assertFalse(any(k.startswith("OSO_WIPE_") and v == "stale" for k, v in env.items()))
            self.assertEqual(int(command[command.index("--frames")+1]),
                             self.args.frames - int(env.get("OSO_TICK_BASE", 0)) + self.initial)
            self.epoch = int(env["OSO_HEALTH_EPOCH"])
            mask, owner, *others = map(int, (self.box / "presence.txt").read_bytes().split())
            self.assertEqual((mask, bool(owner), others), (1, True, [0, 0, 0]))
            self.block = LIVE._replace(epoch=self.epoch, presence=1, continuation=1,
                                       rows=((owner, *LIVE.fixed), EMPTY, EMPTY, EMPTY))
            self.dead = ((owner, *DEAD[0][1:]), EMPTY, EMPTY, EMPTY)
            return Process(steps[number](env))

        self.initial = getattr(self, "initial", 0)
        clean = {k: v for k, v in os.environ.items() if not k.startswith("OSO_")}
        clean.update(OSO_WIPE_RUN="stale", OSO_WIPE_DELTA="stale", OSO_WIPE_EXTRA="stale", **extra)
        with patch.object(host, "ROOT", self.root), patch.dict(os.environ, clean, clear=True), \
                patch.object(host.subprocess, "Popen", launch):
            task = asyncio.create_task(host.session(self.box, self.args, self.closed))
            client = None
            try:
                await asyncio.wait((task, ready), timeout=5, return_when=asyncio.FIRST_COMPLETED)
                if task.done():
                    await task
                self.assertTrue(ready.done())
                client = await Client.connect("127.0.0.1:%d" % ready.result())
                await client.send(0)
                await asyncio.wait_for(task, 8)
                self.assertEqual(len(self.launches), len(steps))
            finally:
                task.cancel()
                await asyncio.gather(task, return_exceptions=True)
                if client:
                    await client.close()

    def frame(self, tick):
        with (self.box / "world.txt").open("ab") as out:
            out.write(b"STATE %d 1 2 3 1 4 5 6\nWORLD %d 4 5 0 0\n" % (tick, tick))

    def publish(self, tick):
        pair = snapshot(tick, block=self.block)
        (self.box / "checkpoint.txt").write_bytes(pair[0])
        (self.box / "checkpoint-state.bin").write_bytes(pair[1])
        return pair

    def die(self, env, pair, tick, steps=(2, 4)):
        self.frame(tick)
        self.marker.write_bytes(b"%d\r\n" % tick)
        self.proof.write_bytes(evidence(bytes.fromhex(env["OSO_WIPE_RUN"]), pair, tick=tick,
                                        steps=steps, mask=1, rows=self.dead, epoch=self.epoch))

    def ticket(self, env, pair, tick):
        raw = bytes.fromhex(env["OSO_WIPE_DELTA"])
        self.assertEqual(raw[:4], b"OWD1")
        self.assertEqual(raw[4:20].hex(), env["OSO_WIPE_RUN"])
        self.assertEqual(struct.unpack_from("<I", raw, 48)[0], tick)
        self.assertEqual(raw[52:56], pair[1][:4])
        self.assertEqual(raw[56:88], hashlib.sha256(b"".join(pair)).digest())
        self.assertEqual(raw, wipe.seal(raw[:-4]))
        self.assertEqual(env["OSO_TICK_BASE"], str(tick))
        for name in ("wipe.txt", "transition.txt", "transition-entry.txt", "checkpoint-state.exit",
                     "collectibles.exit", "campaign-complete.txt", "wipe-evidence.bin",
                     "wipe-applied.bin", "restore-previous.txt", "checkpoint-state.previous"):
            self.assertFalse((self.box / name).exists(), name)
        return raw

    def full(self, env):
        self.assertNotIn("OSO_WIPE_DELTA", env)
        self.pair = self.publish(90)
        self.die(env, self.pair, 120)

    async def test_staged_entry_then_full_then_unarmed_same_listener(self):
        self.args.level = "Jail_20"
        self.args.trace_dir = self.root / "trace"

        def depart(env):
            self.frame(50)
            self.entry = snapshot(50, entry=True, block=self.block)
            (self.box / "checkpoint-state.exit").write_bytes(self.entry[1])
            (self.box / "transition.txt").write_bytes(b"50 Learn_10\n")
            (self.box / "transition-entry.txt").write_bytes(b"50 1 2 3\n")

        def arrive(env):
            self.assertEqual(env["OSO_ENTRY"], "1 2 3")
            self.assertNotIn("OSO_WIPE_DELTA", env)
            self.die(env, self.entry, 100)
            for name in ("transition.txt", "transition-entry.txt", "checkpoint-state.exit",
                         "collectibles.exit", "campaign-complete.txt"):
                (self.box / name).write_bytes(b"discard")

        def entry_child(env):
            raw = self.ticket(env, self.entry, 100)
            self.assertEqual(env["OSO_HEALTH_ENTRY"], "50:" + self.entry[1][-4:][::-1].hex())
            self.assertFalse(self.restore.exists())
            self.pair = self.publish(120)
            self.slot = Progress.for_campaign(self.save, 2)
            self.die(env, self.pair, 150)
            yield None
            self.assertFalse(self.slot.path.exists(), "saved before entry acknowledgement")
            self.ack.write_bytes(raw)
            yield None
            self.assertTrue(self.slot.path.exists(), "poll did not resume persistence")

        def full_child(env):
            raw = self.ticket(env, self.pair, 150)
            self.assertNotIn("OSO_HEALTH_ENTRY", env)
            self.assertEqual(self.restore.read_bytes(), self.pair[0])
            self.result.write_bytes(b"OK\n")
            yield None
            self.assertTrue(self.restore.exists(), "consumed OK before the matching OWD1")
            self.ack.write_bytes(raw)
            self.frame(200)
            self.marker.write_bytes(b"200")

        def ordinary(env):
            self.assertNotIn("OSO_WIPE_DELTA", env)
            self.assertEqual(self.restore.read_bytes(), self.pair[0])
            self.result.write_bytes(b"OK\n")
            self.frame(210)

        await self.play(depart, arrive, entry_child, full_child, ordinary)
        self.assertEqual(len({e["OSO_WIPE_RUN"] for e in self.launches}), 5)
        self.assertEqual(len({e["OSO_EVENT_TRACE"] for e in self.launches}), 5)
        self.assertEqual(len({e["OSO_HEALTH_EPOCH"] for e in self.launches}), 1)
        self.assertEqual(self.slot.entry_data(LEVEL), self.entry[1])
        self.assertEqual(host.recovery_report(self.save)["tick"], 120)
        self.assertEqual(json.loads(self.save.read_bytes())["revision"], 2)

    async def test_repeated_memory_only_wipe_after_unarmed_map_start(self):
        self.args.campaign = None

        def unarmed(env):
            self.frame(20)
            self.marker.write_bytes(b"20")

        def again(env):
            self.ack.write_bytes(self.ticket(env, self.pair, 120))
            self.result.write_bytes(b"OK\n")
            self.die(env, self.pair, 210, (2, 4, 0))

        def last(env):
            raw = self.ticket(env, self.pair, 210)
            self.assertEqual(raw[91:95], bytes((3, 2, 4, 0)))
            self.ack.write_bytes(raw)
            self.result.write_bytes(b"OK\n")
            self.frame(215)

        await self.play(unarmed, self.full, again, last)
        self.assertEqual(len({e["OSO_WIPE_RUN"] for e in self.launches}), 4)
        self.assertFalse(self.save.exists())

    async def test_first_spend_after_cold_entry_survives_torn_primary(self):
        campaign = host.Campaign(self.save, ("Jail_20", LEVEL), "Jail_20")
        entry = snapshot(6969, entry=True)[1]
        campaign.advance(LEVEL, entry=(1, 2, 3), prepare=Progress.prepare_transfer(entry))

        def resume(env):
            self.assertNotIn("OSO_TICK_BASE", env)
            self.assertNotIn("OSO_WIPE_DELTA", env)
            self.assertEqual(env["OSO_HEALTH_ENTRY"], "6969:" + entry[-4:][::-1].hex())
            self.assertNotEqual(self.epoch, LIVE.epoch)
            self.frame(1)
            self.pair = snapshot(55, bits=2, block=self.block)
            (self.box / "checkpoint.txt").write_bytes(self.pair[0])
            (self.box / "checkpoint-state.bin").write_bytes(self.pair[1])
            self.frame(55)

        await self.play(resume)
        slot = Progress.for_campaign(self.save, campaign.revision)
        self.assertEqual(slot.path.read_bytes()[32:], b"".join(self.pair))
        slot.path.write_bytes(b"torn")
        report = host.recovery_report(self.save)
        self.assertEqual((report["selected"], report["tick"]), ("earned", 55))
        self.assertEqual(slot.candidate(LEVEL, 55)[1:3], self.pair)
        self.assertEqual(slot.entry_data(LEVEL), entry)

    async def test_cold_osc8_ordinary_rejection_no_delta(self):
        game = host.Campaign(self.save, (LEVEL,), LEVEL)
        slot = Progress.for_campaign(self.save, game.revision)
        self.block = LIVE
        self.initial = 90
        row, state = self.publish(self.initial)
        slot.save(self.box, LEVEL)

        def cold(env):
            self.assertEqual(self.restore.read_bytes(), row)
            self.assertNotIn("OSO_WIPE_DELTA", env)
            self.assertEqual(env["OSO_TICK_BASE"], "90")
            self.result.write_bytes(b"FAIL\n")
            self.frame(130)
            self.marker.write_bytes(b"130")

        def rollback(env):
            self.assertNotIn("OSO_WIPE_DELTA", env)
            self.assertFalse(self.restore.exists())
            self.frame(150)

        await self.play(cold, rollback)
        self.assertEqual(slot.path.read_bytes()[32:], row + state)

    async def test_hub_rollback_without_wipe_environment(self):
        self.args.level = "Mapmonde"

        def first(env):
            self.frame(12)
            self.marker.write_bytes(b"12")

        await self.play(first, lambda env: self.frame(16))
        for env in self.launches:
            self.assertFalse(any(k.startswith("OSO_WIPE_") for k in env))

    async def test_demo_has_no_recovery_environment(self):
        self.args.level = self.args.rules = self.args.campaign = None
        await self.play(lambda env: self.frame(10))
        self.assertFalse(any(k.startswith("OSO_WIPE_") for k in self.launches[0]))

    async def test_injected_visit_stays_unarmed(self):
        def first(env):
            self.frame(12)
            self.marker.write_bytes(b"12")

        await self.play(first, lambda env: self.frame(16), OSO_TEST_DEATH="1", OSO_TEST_WIPE="1")
        for env in self.launches:
            self.assertNotIn("OSO_WIPE_RUN", env)

    async def test_empty_proof_never_downgrades(self):
        def damaged(env):
            self.full(env)
            self.proof.write_bytes(b"")

        with self.assertRaisesRegex(ValueError, "evidence length"):
            await self.play(damaged)
        self.assertEqual(len(self.launches), 1)

    async def test_proof_without_marker_cannot_be_a_transition(self):
        def torn(env):
            self.full(env)
            self.marker.unlink()
            (self.box / "transition.txt").write_bytes(b"120 Jail_20\n")

        with self.assertRaisesRegex(ValueError, "outside a supervised wipe"):
            await self.play(torn)

    async def test_budget_exhausted_does_not_prepare_recovery(self):
        self.args.frames = 120
        await self.play(self.full)
        self.assertFalse(self.restore.exists())

    async def test_launcher_failure_before_wipe_handling(self):
        def failed(env):
            self.full(env)
            yield 3

        with self.assertRaisesRegex(RuntimeError, "code 3"):
            await self.play(failed)
        self.assertFalse(self.restore.exists())

    async def test_final_drain_needs_ack_even_with_ok(self):
        def missing(env):
            self.result.write_bytes(b"OK\n")
            self.publish(140)
            self.frame(150)

        with self.assertRaisesRegex(ValueError, "missing application"):
            await self.play(self.full, missing)
        self.assertTrue(self.restore.exists())
        self.assertEqual(host.recovery_report(self.save)["tick"], 90)

    async def test_stop_with_pending_pair_cannot_save(self):
        def stopping(env):
            self.result.write_bytes(b"OK\n")
            self.publish(140)
            yield None
            self.closed.set()

        with self.assertRaisesRegex(ValueError, "missing application"):
            await self.play(self.full, stopping)
        self.assertTrue(self.restore.exists())
        self.assertEqual(host.recovery_report(self.save)["tick"], 90)

    async def test_failed_ticket_process_cannot_flush_on_stop(self):
        def failed(env):
            self.result.write_bytes(b"OK\n")
            self.ack.write_bytes(bytes.fromhex(env["OSO_WIPE_DELTA"]))
            self.publish(140)
            self.closed.set()
            yield 3

        with self.assertRaisesRegex(RuntimeError, "code 3"):
            await self.play(self.full, failed)
        self.assertEqual(host.recovery_report(self.save)["tick"], 90)

    async def test_wrong_ack_during_poll_fails_before_finish(self):
        def wrong(env):
            self.ack.write_bytes(bytes(wipe.SIZE))
            self.result.write_bytes(b"OK\n")
            yield None

        with self.assertRaisesRegex(ValueError, "wrong application"):
            await self.play(self.full, wrong)
        self.assertTrue(self.restore.exists())

    async def test_previous_is_not_a_valid_ticket_ack(self):
        def rejected(env):
            self.ack.write_bytes(bytes.fromhex(env["OSO_WIPE_DELTA"]))
            self.result.write_bytes(b"PREVIOUS\n")
            self.frame(150)

        with self.assertRaisesRegex(ValueError, "pair not committed"):
            await self.play(self.full, rejected)
        self.assertTrue(self.restore.exists())

    async def test_failed_finish_after_ack_is_fatal(self):
        def acknowledged(env):
            self.ack.write_bytes(bytes.fromhex(env["OSO_WIPE_DELTA"]))
            self.result.write_bytes(b"OK\n")
            self.publish(140)
            self.frame(150)

        original = cp.Checkpoints.finish
        def fail_requested(checks):
            return False if checks.requested else original(checks)

        with patch.object(cp.Checkpoints, "finish", fail_requested), \
                self.assertRaisesRegex(ValueError, "checkpoint restore failed"):
            await self.play(self.full, acknowledged)
        self.assertEqual(host.recovery_report(self.save)["tick"], 90)
