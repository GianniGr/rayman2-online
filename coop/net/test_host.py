"""Exercise the actual launcher and relay against a temporary runtime fixture."""
import asyncio
import json
import os
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

if __package__:
    from . import host, server
    from .client import Client
else:
    import host, server
    from client import Client


FIXTURE = r"""
from pathlib import Path
import os, sys, time
args = sys.argv
assert Path(args[2]).name == "Rayman2.exe"
assert os.getenv("OSO_PACE") == "1"
assert os.getenv("OSO_PLAYERS") == "2"
assert args[args.index("--level")+1] == "Morb_00"
assert Path(args[args.index("--input")+1]).read_bytes() == b""
folder = Path(os.environ["OSO_DIR"])
(folder/"world.txt").write_bytes(b"STATE 1 1 2 3 1 4 5 6\nWORLD 1 9 10 0 0\n")
end = time.monotonic() + 5
while not Path(os.environ["OSO_STOP"]).exists():
    if time.monotonic() > end:
        raise TimeoutError("Host did not request shutdown")
    time.sleep(.01)
(folder/"finished").touch()
"""


class CreditsTransfer(unittest.TestCase):
    """No map names or actor IDs in the supervisor imply victory."""
    edge = b"Movie 17 4 5 0 1 4 SCENE_TO_EXIT 71 ROLL\n"
    directive = b"# CREDITS movie 71 Roll\n"

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.rules = self.root / "reviewed.rules"
        self.rules.write_bytes(self.directive + self.edge)
        self.rule = host.credits_permission(self.rules)
        self.save = self.root / "party.json"
        self.pending = self.root / "party.json.ending"
        self.proof = self.root / "party.json.complete.json"
        self.levels = ["Origin", "Movie", "Roll"]
        self.transition = self.root / "transition.txt"
        self.natural = self.root / "exit-proof.txt"
        self.dismissal = self.root / "credits-dismissed.txt"
        self.finale = self.root / "campaign-complete.txt"
        self.env = {"OSO_CREDITS_ENTRY": "9 Movie Roll 71 1"}

    def start(self, level):
        self.route = host.Route(host.Campaign(self.save, self.levels, level))
        self.route.resume_ending(self.save, self.rule, 0)
        host.prepare_credits(self.root, self.env, self.route)
        self.assertNotIn("OSO_CREDITS_ENTRY", self.env)

    def pair(self, tick):
        self.route.observe(b"STATE", tick, b"STATE %d 0 0 0 1 1 1 1\n" % tick)
        self.route.observe(b"WORLD", tick, b"WORLD %d 5 5 0 0\n" % tick)

    def transfer(self, tick, target, group=None):
        self.pair(tick)
        self.transition.write_text(f"{tick} {target}\n")
        if group is not None:
            self.natural.write_text(f"{tick} {self.route.level.upper()} {target.lower()} {group}\n")
        self.assertEqual(host.next_map(self.root, self.route, self.rule), tick)
        self.transition.unlink()
        host.prepare_credits(self.root, self.env, self.route)
        self.assertFalse(self.natural.exists())

    def finish(self):
        return host.finish_credits(self.root, self.route, self.rule, self.save)

    def test_requires_exact_reviewed_permission(self):
        self.assertEqual(self.rule, ("movie", "roll", 71))
        self.rules.write_bytes(self.edge)
        self.assertIsNone(host.credits_permission(self.rules))
        for bad in (self.edge * 2, self.edge.replace(b" 71 ", b" 72 "), b"",
                    self.edge.replace(b"ROLL", b"OTHER"), self.directive + self.edge):
            self.rules.write_bytes(self.directive + bad)
            with self.assertRaises(ValueError):
                host.credits_permission(self.rules)

    def test_only_earned_dismissal_can_complete(self):
        self.start("Origin")
        self.transfer(10, "Movie", 0)
        self.transfer(24, "Roll", 71)
        self.assertEqual(self.env["OSO_CREDITS_ENTRY"], "24 Movie Roll 71 1")
        self.assertFalse(self.finish())
        self.pair(27)
        self.finale.write_text("27 Roll 71\n")
        for bad in (None, "27 Movie 71\n", "25 Roll 71\n", "27 Roll 72\n"):
            if bad:
                self.dismissal.write_text(bad)
            with self.assertRaises(ValueError):
                self.finish()
            self.assertFalse(self.proof.exists())
            self.assertIsNone(self.route.completion)
        self.dismissal.write_text("27 Roll 71\n")
        self.transition.write_text("27 Origin\n")
        with self.assertRaises(ValueError):
            self.finish()
        self.transition.unlink()
        self.assertTrue(self.finish())
        self.assertEqual(self.route.completion, b"COMPLETE 27 Roll 71\n")
        self.assertEqual(json.loads(self.proof.read_text()),
                         dict(revision=3, tick=27, level="Roll", group=71))

    def test_diagnostic_start_can_dismiss_but_not_complete(self):
        self.start("Movie")
        self.transfer(12, "Roll", 71)
        self.assertEqual(self.env["OSO_CREDITS_ENTRY"], "12 Movie Roll 71 0")
        self.pair(13)
        self.dismissal.write_text("13 Roll 71\n")
        self.finale.write_bytes(self.dismissal.read_bytes())
        with self.assertRaises(ValueError):
            self.finish()
        self.finale.unlink()
        self.assertTrue(self.finish())
        self.assertIsNone(self.route.completion)
        self.assertFalse(self.proof.exists())

    def test_wipe_cancels_even_matching_earned_dismissal(self):
        self.start("Origin")
        self.transfer(10, "Movie", 0)
        self.transfer(20, "Roll", 71)
        self.pair(35)
        self.assertTrue(self.pending.exists())
        self.finale.write_text("35 Roll 71\n")
        self.dismissal.write_bytes(self.finale.read_bytes())
        self.natural.write_text("35 Roll Movie 0\n")
        (self.root / "wipe.txt").write_text("35\n")
        self.assertFalse(self.finish())
        self.assertIsNone(self.route.credits)
        self.assertIsNone(self.route.natural_from)
        self.assertFalse(self.proof.exists())
        self.assertFalse(self.pending.exists())
        host.prepare_credits(self.root, self.env, self.route)
        self.assertNotIn("OSO_CREDITS_ENTRY", self.env)
        self.assertFalse(any(path.exists() for path in (self.finale, self.dismissal, self.natural)))

    def test_saved_host_restarts_before_ending_and_during_credits(self):
        self.start("Origin")
        self.transfer(10, "Movie", 0)
        self.route.observe(b"STATE", 11, b"STATE 11 0 0 0 1 1 1 1\n")
        self.assertFalse(self.pending.exists())
        self.route.observe(b"WORLD", 11, b"WORLD 11 5 5 0 0\n")
        first = self.pending.read_bytes()
        self.start("Origin")
        self.assertEqual((self.route.first, self.route.natural_from), (11, "Origin"))
        self.transfer(24, "Roll", 71)
        self.assertEqual(self.pending.read_bytes(), first)
        self.pair(25)
        self.assertNotEqual(self.pending.read_bytes(), first)
        slot = host.Progress.for_campaign(self.save, 3).path
        self.route = host.Route(host.Campaign(self.save, self.levels))
        self.assertEqual(self.route.resume_ending(self.save, self.rule, 0), 24)
        host.prepare_credits(self.root, self.env, self.route)
        self.assertEqual(self.env["OSO_CREDITS_ENTRY"], "24 Movie Roll 71 1")
        self.route = host.Route(host.Campaign(self.save, self.levels))
        self.assertEqual(self.route.resume_ending(self.save, self.rule, 29), 29)
        host.prepare_credits(self.root, self.env, self.route)
        self.assertEqual(self.env["OSO_CREDITS_ENTRY"], "29 Movie Roll 71 1")
        self.pair(31)
        self.dismissal.write_text("31 Roll 71\n")
        self.finale.write_bytes(self.dismissal.read_bytes())
        self.assertTrue(self.finish())
        self.assertEqual(self.route.completion, b"COMPLETE 31 Roll 71\n")
        self.assertFalse(self.pending.exists())
        self.assertEqual(host.Progress.for_campaign(self.save, 3).path, slot)
        self.start("Origin")
        self.assertIsNone(self.route.credits)

    def test_missing_corrupt_or_mismatched_evidence_never_grants_eligibility(self):
        self.start("Origin")
        self.transfer(10, "Movie", 0)
        self.pair(11)
        first = self.pending.read_bytes()
        self.pending.unlink()
        self.start("Origin")  # An older save can have identical visited levels.
        self.assertIsNone(self.route.natural_from)
        for data, rule, base in ((first[:-1], self.rule, 0), (first, None, 0),
                                  (first, ("movie", "roll", 72), 0), (first, self.rule, 8)):
            self.pending.write_bytes(data)
            self.assertEqual(self.route.resume_ending(self.save, rule, base), base)
            self.assertIsNone(self.route.natural_from)
            self.assertFalse(self.pending.exists())
        self.route.progress.advance("Origin")
        self.route.progress.advance("Movie")
        self.pending.write_bytes(first)  # Same level and previous map, later revision.
        self.start("Origin")
        self.assertIsNone(self.route.natural_from)
        self.assertFalse(self.pending.exists())
        self.save.unlink()
        host.Campaign(self.save, self.levels, "Origin").advance("Movie")
        self.pending.write_bytes(first)  # Same revision and level, different campaign ID.
        self.start("Origin")
        self.assertIsNone(self.route.natural_from)
        self.assertFalse(self.pending.exists())

    def test_forced_departure_cancels_previous_evidence(self):
        self.start("Origin")
        self.transfer(10, "Movie", 0)
        self.pair(11)
        self.assertTrue(self.pending.exists())
        self.transfer(20, "Roll")
        self.assertFalse(self.pending.exists())
        self.assertNotIn("OSO_CREDITS_ENTRY", self.env)

    def test_unrelated_companion_is_not_adopted_or_overwritten(self):
        self.pending.write_bytes(b"other user data")
        self.start("Origin")
        self.transfer(10, "Movie", 0)
        self.pair(11)
        self.assertEqual(self.pending.read_bytes(), b"other user data")
        self.start("Origin")
        self.assertIsNone(self.route.natural_from)

    def test_forced_predecessor_never_earns_on_restart(self):
        self.start("Origin")
        self.transfer(5, "Movie")  # TEST_EXIT has no natural proof.
        self.transfer(10, "Roll", 71)
        self.assertEqual(self.env["OSO_CREDITS_ENTRY"], "10 Movie Roll 71 0")
        self.pair(11)
        self.start("Origin")  # The save opens on Roll, without an earned entry.
        self.pair(12)
        self.assertEqual(self.route.level, "Roll")
        self.finale.write_text("12 Roll 71\n")
        with self.assertRaises(ValueError):
            self.finish()
        self.assertFalse(self.proof.exists())

    def test_bad_exit_evidence_never_arms_child(self):
        self.start("Movie")
        self.pair(9)
        self.transition.write_text("9 Roll\n")
        for row in ("8 Movie Roll 71", "9 Origin Roll 71", "9 Movie Origin 71", "9 Movie Roll 71 1"):
            self.natural.write_text(row + "\n")
            with self.assertRaises(ValueError):
                host.next_map(self.root, self.route, self.rule)
            self.assertEqual(self.route.level, "Movie")
        self.transfer(10, "Roll", 70)
        self.assertNotIn("OSO_CREDITS_ENTRY", self.env)
        self.assertIsNone(self.route.credits)

    def test_story_direct_or_wrong_predecessor_cannot_earn_credits(self):
        self.levels = ["Origin", "Rhop_10", "End_10", "Staff_10"]
        self.rule = host.credits_permission(host.ROOT / "campaign" / "reviewed.rules")
        for origin, group in (("End_10", None), ("Origin", 0), ("Rhop_10", None),
                              ("Rhop_10", 9001)):
            with self.subTest(origin=origin, group=group):
                self.save.unlink(missing_ok=True)
                self.start(origin)
                if origin != "End_10":
                    self.transfer(10, "End_10", group)
                    self.pair(11)
                    self.assertFalse(self.pending.exists())
                    self.start(origin)
                self.transfer(24, "Staff_10", 1)
                self.assertEqual(self.env["OSO_CREDITS_ENTRY"], "24 End_10 Staff_10 1 0")
                self.pair(25)
                self.dismissal.write_text("25 Staff_10 1\n")
                self.assertTrue(self.finish())
                self.assertIsNone(self.route.completion)
                self.assertFalse(self.proof.exists())

    def test_no_standalone_finale_on_story_ending_maps(self):
        for level in ("End_10", "Staff_10"):
            self.save.unlink(missing_ok=True)
            self.levels = [level]
            self.rule = None
            self.start(level)
            self.pair(10)
            self.finale.write_text(f"10 {level} 1\n")
            with self.assertRaises(ValueError):
                self.finish()
            self.assertIsNone(self.route.completion)
            self.assertFalse(self.proof.exists())


class Service(unittest.IsolatedAsyncioTestCase):
    def test_submap_boundary_requires_final_pair_and_survives_restart(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            levels = ("Morb_00", "Water_10")
            save = root / "host.json"
            route = host.Route(host.Campaign(save, levels))
            marker = root / "transition.txt"
            entry = root / "transition-entry.txt"
            marker.write_text("19 Water_10")
            entry.write_text("19 1 2 3 65535 400")
            for kind, tick in ((b"STATE", 18), (b"WORLD", 18), (b"STATE", 19)):
                route.observe(kind, tick, b"STATE 18 0 0 0 1 0 0 0")
                with self.assertRaises(ValueError):
                    host.next_map(root, route)
                self.assertTrue(entry.exists())
            route.observe(b"WORLD", 19, b"")
            for record in ("18 1 2 3", "19 1 2 3 4", "19 1 2 3 65536 0", "19 1 2 3 0 -1"):
                entry.write_text(record)
                with self.assertRaises(ValueError):
                    host.next_map(root, route)
            entry.write_text("19 1 2 3 65535 400")
            self.assertEqual(host.next_map(root, route), 19)
            route.observe(b"STATE", 20, b"STATE 20 0 0 0 1 0 0 0")
            self.assertEqual(host.Campaign(save, levels).level, "Morb_00")
            route.observe(b"WORLD", 20, b"")
            self.assertEqual(route.record, b"LEVEL 20 Water_10 1 2 3 65535 400\n")
            self.assertEqual(host.Campaign(save, levels).entry, (1, 2, 3, 65535, 400))

    def test_long_session_and_explicit_test_limits(self):
        long_run = SimpleNamespace(persistent=True, frames=None)
        self.assertEqual(host.frame_budget(SimpleNamespace()),(False,18000))
        self.assertEqual(host.frame_budget(long_run),(True,5184000))
        self.assertEqual(host.frame_budget(long_run,100000),(True,5184000))
        self.assertEqual(host.frame_budget(long_run,0xffffffff-30),(True,30))
        with self.assertRaises(ValueError):
            host.frame_budget(long_run,0xffffffff)
        limited=SimpleNamespace(persistent=True,frames=1100)
        self.assertEqual(host.frame_budget(limited,100),(False,1100))
        with self.assertRaises(ValueError):
            host.frame_budget(limited,0xffffffff-100)
    def test_trace_per_engine_and_rule_marker(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            args = SimpleNamespace(trace_dir=root/"evidence", rules=root/"reviewed.txt")
            with self.assertRaises(FileNotFoundError):
                host.campaign_options(args)
            args.rules.touch()
            with self.assertRaises(ValueError):
                host.campaign_options(args)
            args.rules.write_bytes(b"fixture\n")
            rules, trace_dir = host.campaign_options(args)
            env = {}
            first = host.engine_trace(env, root, "Morb_00", rules, trace_dir)
            first.write_bytes(b"VISIT 1 Morb_00\n")
            second = host.engine_trace(env, root, "Morb_00", rules, trace_dir)
            self.assertNotEqual(first, second)
            self.assertEqual(first.read_bytes(), b"VISIT 1 Morb_00\n")
            self.assertEqual(env["OSO_EVENT_TRACE"], str(second))
            self.assertEqual(env["OSO_CAMPAIGN_RULES"], str(rules))
            self.assertEqual(set(trace_dir.glob("*.trace")), {first,second})
            for name in ("KILL","MOVEMENT","CREDIT","LIFE","INTERACTION","PICKUP"):
                self.assertEqual(Path(env["OSO_"+name+"_LOG"]).parent, trace_dir)
            marker = root/"campaign-rules-error.txt"
            host.check_campaign_rules(marker)
            marker.touch()
            with self.assertRaises(RuntimeError):
                host.check_campaign_rules(marker)

    def test_no_capture_by_default(self):
        env = {}
        self.assertEqual(host.campaign_options(SimpleNamespace()), (None,None))
        self.assertIsNone(host.engine_trace(env, Path("."), "Morb_00", None, None))
        self.assertNotIn("OSO_EVENT_TRACE", env)
        self.assertNotIn("OSO_CAMPAIGN_RULES", env)

    def test_world_trace_is_opt_in_and_unique(self):
        self.assertEqual(host.configured_world(None), {})
        with self.assertRaises(ValueError):
            host.campaign_options(SimpleNamespace(record_world=True))
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            self.assertIsNone(host.save_world_trace(root,root))
            (root/"world.txt").write_bytes(b"WORLD 1 4 5 0 0\n")
            first=host.save_world_trace(root,root)
            second=host.save_world_trace(root,root)
            self.assertNotEqual(first,second)
            self.assertEqual(first.read_bytes(),b"WORLD 1 4 5 0 0\n")

    def test_completion_requires_matching_final_world(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            marker = root / "campaign-complete.txt"
            save = root / "save.json"
            route = SimpleNamespace(level="Morb_00", confirmed=True, first=1,
                                    last_state=17, last_world=17,
                                    progress=SimpleNamespace(revision=3))
            for bad in (b"18 Morb_00 1\n", b"17 Other 5\n",
                        b"17 Morb_00 0\n", b"17 Morb_00 1000000000\n"):
                marker.write_bytes(bad)
                with self.assertRaises(ValueError):
                    host.complete_campaign(marker, route, save)
            marker.write_bytes(b"17 Morb_00 9\n")
            host.complete_campaign(marker, route, save)
            self.assertEqual(route.completion, b"COMPLETE 17 Morb_00 9\n")
            proof = json.loads((root / "save.json.complete.json").read_text())
            self.assertEqual(proof, dict(revision=3, tick=17, level="Morb_00", group=9))

    async def test_persistent_rollover(self):
        closed = asyncio.Event()
        calls = []

        async def fake(folder, args, event):
            self.assertTrue(folder.is_dir())
            self.assertFalse((folder / "world.txt").exists())
            (folder / "world.txt").touch()
            calls.append(folder)
            if len(calls) == 2:
                event.set()

        with patch.object(host, "session", fake):
            await asyncio.wait_for(host.sessions(SimpleNamespace(persistent=True), closed), 4)
        self.assertEqual(len(calls), 2)
        self.assertFalse(any(folder.exists() for folder in calls))

    async def test_single_session_and_failed_launch(self):
        closed = asyncio.Event()
        with patch.object(host, "session") as launch:
            await host.sessions(SimpleNamespace(), closed)
            launch.assert_awaited_once()
            launch.side_effect = RuntimeError("launch failed")
            with self.assertRaises(RuntimeError):
                await host.sessions(SimpleNamespace(persistent=True), closed)
            self.assertEqual(launch.await_count, 2)

    async def test_four_seat_ready_mask_and_cleanup(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            roster = root / "roster.txt"
            ready = asyncio.get_running_loop().create_future()
            task = asyncio.create_task(server.serve(root, 0, capacity=4, ready=ready.set_result))
            clients = []

            async def expect(mask):
                for _ in range(100):
                    if roster.read_bytes() == b"%d\n" % mask:
                        return
                    await asyncio.sleep(.01)
                self.fail("Unexpected native ready mask")

            try:
                address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
                for seat in range(1, 5):
                    clients.append(await Client.connect(address))
                    self.assertEqual(clients[-1].slot, seat)
                await expect(0)
                await clients[2].send(7)
                await clients[3].send(0)
                await expect(12)
                self.assertEqual(host.active(root, 4), 2)
                await clients[2].close()
                await expect(8)
                self.assertEqual((root / "input3.txt").read_bytes(), b"0 0\n")
                clients.append(await Client.connect(address))
                self.assertEqual(clients[-1].slot, 3)
                await expect(8)
                await clients[-1].send(2)
                await expect(12)
            finally:
                task.cancel()
                try:
                    await task
                except asyncio.CancelledError:
                    pass
                for client in clients:
                    await client.close()
            self.assertEqual(roster.read_bytes(), b"0\n")
            self.assertEqual(host.active(root, 4), 0)


@unittest.skipUnless(os.name == "nt", "Windows launcher")
class Launcher(unittest.IsolatedAsyncioTestCase):
    async def test_real_clients_and_orderly_shutdown(self):
        with tempfile.TemporaryDirectory() as test:
            root = Path(test)
            sandbox = root / "data"
            sandbox.mkdir()
            exe = root / "patched/build/Release/Rayman2.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            (root / "runtime.py").write_text(FIXTURE, encoding="ascii")
            ready = asyncio.get_running_loop().create_future()
            def start(*args):
                return server.serve(*args, ready=ready.set_result)

            args = SimpleNamespace(bind="127.0.0.1", port=0, players=2, frames=60)
            closed = asyncio.Event()
            players = []
            with patch.object(host, "ROOT", root), patch.object(host, "serve", start):
                task = asyncio.create_task(host.session(sandbox, args, closed))
                try:
                    address = "127.0.0.1:%d" % await asyncio.wait_for(ready, 3)
                    players.append(await Client.connect(address))
                    await players[0].send(1)
                    await asyncio.sleep(.15)
                    self.assertFalse((sandbox / "world.txt").exists())
                    players.append(await Client.connect(address))
                    await players[0].send(1)
                    await players[1].send(2)
                    for player in players:
                        self.assertEqual(await asyncio.wait_for(player.receive(), 3),
                                         "STATE 1 1 2 3 1 4 5 6")
                        self.assertEqual(await asyncio.wait_for(player.receive(), 3),
                                         "WORLD 1 9 10 0 0")
                finally:
                    closed.set()
                    await asyncio.wait_for(task, 12)
                    for player in players:
                        await player.close()
            self.assertTrue((sandbox / "finished").exists())
            self.assertEqual(host.active(sandbox), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
