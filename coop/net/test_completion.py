"""Offline Story receipts, including interruptions at both native handoffs."""
import asyncio
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from . import campaign, host
from .test_progress import world_snapshot


LEVELS = ("Rhop_10", "End_10", "Staff_10")


def open_route(path, checkpoint=0):
    game = campaign.Campaign(path, LEVELS, LEVELS[0], dedicated=True)
    route = host.Route(game, story=True)
    route.resume_ending(path, host.STORY_CREDITS, checkpoint)
    return route


def pair(route, tick):
    route.observe(b"STATE", tick, b"STATE %d 0 0 0 1 1 1 1\n" % tick)
    route.observe(b"WORLD", tick, b"WORLD %d 5 5 0 0\n" % tick)


def transfer(folder, route, tick, target, group):
    pair(route, tick)
    transition = folder / "transition.txt"
    transition.write_text(f"{tick} {target}\n")
    (folder / "transition-entry.txt").write_text(f"{tick} 1 2 3\n")
    (folder / "exit-proof.txt").write_text(f"{tick} {route.level} {target} {group}\n")
    host.next_map(folder, route, host.STORY_CREDITS)
    transition.unlink()
    host.prepare_credits(folder, {}, route)
    route.prepare_entry = host.Progress.prepare_transfer(world_snapshot(target, tick, player=True))
    pair(route, tick + 1)


def credits(folder, path):
    route = open_route(path)
    transfer(folder, route, 10, "End_10", 0)
    transfer(folder, route, 24, "Staff_10", 1)
    return route


def dismiss(folder, route, path):
    pair(route, 35)
    for name in ("credits-dismissed.txt", "campaign-complete.txt"):
        (folder / name).write_text("35 Staff_10 1\n")
    return host.finish_credits(folder, route, host.STORY_CREDITS, path)


class RazorEvidence(unittest.TestCase):
    """Replay the native fixture's OSRV1 line against the supervisor only."""
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.receipt = self.root / "razor-victory.txt"
        self.tmp = self.receipt.with_suffix(".tmp")
        self.env = {"OSO_RAZOR_NONCE": "inherited", "OSO_TICK_BASE": "1000"}

    def launch(self, route=None, trace=True):
        if route is None:
            route = host.Route(campaign.Campaign(None, LEVELS, "Rhop_10"), story=True)
            route.stage(1001, "Rhop_10", None)
        path = host.engine_trace(self.env, self.root, route.level, None, self.root if trace else None)
        host.prepare_razor(self.root, self.env, route, path)
        return route

    @staticmethod
    def raw(visit):
        return (f"OSRV1 {visit.nonce} Rhop_10 End_10 {visit.first} {visit.first+59} "
                "4 8 10 24 1 9 0 9 2 45 46 47 48 8 49 50 60\n").encode("ascii")

    def boundary(self, route, group=0, gap=None):
        tick = route.razor.first + 59
        for t in range(route.razor.first, tick+1):
            if t != gap:
                pair(route, t)
        (self.root / "transition.txt").write_text(f"{tick} end_10\n")
        if group is not None:
            (self.root / "exit-proof.txt").write_text(f"{tick} RHOP_10 End_10 {group}\n")
        with patch("builtins.print") as output:
            self.assertEqual(host.next_map(self.root, route, host.STORY_CREDITS), tick)
        self.assertIsNone(route.razor)
        self.assertIsNone(route.completion)
        self.assertIsNone(route.credits)
        self.assertEqual(route.ending, host.StoryEnding(tick) if group == 0 else None)
        return output

    def test_wipe_rotates_nonce_tick_base_and_visit_trace(self):
        route = self.launch()
        first = route.razor
        self.assertRegex(first.nonce, r"^[0-9a-f]{32}$")
        self.assertEqual(self.env["OSO_RAZOR_NONCE"], first.nonce)
        for t in range(1001, 1031):
            pair(route, t)
        self.receipt.write_bytes(self.raw(first))
        self.tmp.write_bytes(b"partial")
        wipe = self.root / "wipe.txt"
        wipe.write_text("1030\n")
        self.assertFalse(host.finish_credits(self.root, route, host.STORY_CREDITS))
        wipe.unlink()
        self.env["OSO_TICK_BASE"] = "1030"
        self.launch(route)
        current = route.razor
        self.assertFalse(self.tmp.exists() or self.receipt.exists())
        self.assertNotEqual(first.nonce, current.nonce)
        self.assertEqual((route.first, current.first), (1001, 1031))
        self.assertNotEqual(first.trace, current.trace)
        raw = self.raw(current)
        self.receipt.write_bytes(raw)
        self.boundary(route).assert_called_once_with("Verified OSRV1 combat Rhop_10 -> End_10",
                                                      1090, flush=True)
        self.assertFalse(self.receipt.exists())
        self.assertFalse(first.trace.with_suffix(".victory.log").exists())
        self.assertEqual(current.trace.with_suffix(".victory.log").read_bytes(), raw)
        host.prepare_razor(self.root, self.env, route, None)
        self.assertNotIn("OSO_RAZOR_NONCE", self.env)
        self.assertIsNone(route.razor)

    def test_branch_accounting_canonical_bytes_and_engine_binding(self):
        visit = self.launch().razor
        raw = self.raw(visit)
        self.assertTrue(visit.matches(raw, 1060))
        for pool in (b"36 1 14 0 9 1", b"36 1 13 1 15 1", b"48 1 17 2 15 1",
                     b"60 1 22 1 15 1", b"24 1 8 3 9 1"):
            self.assertTrue(visit.matches(raw.replace(b"24 1 9 0 9 2", pool), 1060))
        self.assertFalse(visit.matches(raw, 1061))
        for bad in (raw[:-1], raw + raw, raw.replace(b"\n", b"\r\n"), raw.replace(b" ", b"  ", 1),
                    raw.replace(b"OSRV1", b"OSRV2"), raw.replace(b" 10 ", b" 010 "),
                    raw.replace(b"Rhop_10", b"rhop_10"), raw.replace(b"End_10", b"Staff_10"),
                    raw.replace(b"1001", b"1002").replace(b" 60\n", b" 59\n"),
                    raw.replace(b"24 1 9 0 9 2", b"24 1 1 16 9 2"),
                    raw.replace(b"24 1 9 0 9 2", b"24 1 0 18 15 1")):
            with self.subTest(bad=bad):
                self.assertFalse(visit.matches(bad, 1060))
        for index, value in ((4, 1002), (5, 1059), (6, 2), (7, 6), (8, 7), (9, 25),
                             (10, 0), (11, 8), (12, 1), (13, 15), (14, 1), (15, 17),
                             (16, 44), (17, 45), (18, 46), (19, 0), (19, 2**32),
                             (20, 47), (21, 60), (22, 59)):
            with self.subTest(index=index, value=value):
                fields = raw.split()
                fields[index] = str(value).encode()
                self.assertFalse(visit.matches(b" ".join(fields) + b"\n", 1060))

    def test_ineligible_launch_drops_inherited_challenge(self):
        for key, value in (("OSO_TEST_LEVEL_NEXT", "End_10"), ("OSO_TICK_BASE", "999")):
            with self.subTest(key=key), patch.dict(self.env, {key: value}):
                self.assertIsNone(self.launch(trace=False).razor)
                self.assertNotIn("OSO_RAZOR_NONCE", self.env)
        self.tmp.mkdir()  # Cannot clear a previous writer's staging path.
        self.assertIsNone(self.launch(trace=False).razor)
        self.assertNotIn("OSO_RAZOR_NONCE", self.env)

    def test_unverified_optional_evidence_does_not_block_or_upgrade_story(self):
        for case in ("missing", "partial", "stale", "oversize", "ambiguous", "gap", "forced",
                     "group", "wipe", "archive_error"):
            with self.subTest(case=case):
                route = self.launch()
                raw = self.raw(route.razor)
                if case != "missing":
                    self.receipt.write_bytes({"partial": raw[:-1], "oversize": b"x"*4096,
                                              "stale": self.raw(route.razor._replace(nonce="a"*32))}
                                             .get(case, raw))
                if case == "ambiguous":
                    self.tmp.write_bytes(raw)
                if case == "wipe":
                    (self.root / "wipe.txt").touch()
                if case == "archive_error":
                    route.razor.trace.with_suffix(".victory.log").mkdir()
                (self.root / "exit-proof.txt").unlink(missing_ok=True)
                group = {"forced": None, "group": 1}.get(case, 0)
                self.boundary(route, group, gap=1010 if case == "gap" else None).assert_not_called()
                self.assertFalse(any(p.is_file() for p in self.root.glob("*.victory.log")))
                (self.root / "wipe.txt").unlink(missing_ok=True)

    def test_trace_is_optional_and_a_torn_transition_never_certifies(self):
        route = self.launch(trace=False)
        self.receipt.write_bytes(self.raw(route.razor))
        self.boundary(route).assert_called_once()
        self.assertFalse(list(self.root.glob("*.victory.log")))
        route = self.launch()
        self.receipt.write_bytes(self.raw(route.razor))
        (self.root / "transition-entry.txt").write_text("1059 1 2 3\n")
        with self.assertRaisesRegex(ValueError, "Invalid map entry"):
            self.boundary(route)
        self.assertFalse(list(self.root.glob("*.victory.log")))


class StoryCompletion(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.path = self.root / "story.json"
        self.pending = self.root / "story.json.ending"
        self.proof = self.root / "story.json.complete.json"

    def test_resume_both_handoffs_and_publish_before_notification(self):
        route = open_route(self.path)
        transfer(self.root, route, 10, "End_10", 0)
        route = open_route(self.path, 13)
        self.assertEqual((route.first, route.natural_from), (14, "Rhop_10"))
        transfer(self.root, route, 24, "Staff_10", 1)
        before = self.path.read_bytes()
        pending = self.pending.read_bytes()
        self.assertFalse(host.recovery_report(self.path)["completed"])
        route = open_route(self.path, 29)
        env = {}
        host.prepare_credits(self.root, env, route)
        self.assertEqual(env["OSO_CREDITS_ENTRY"], "29 End_10 Staff_10 1 1")
        with patch.object(host, "replace_bytes", side_effect=PermissionError), self.assertRaises(PermissionError):
            dismiss(self.root, route, self.path)
        self.assertFalse(self.proof.exists())
        self.assertIsNone(route.completion)
        self.assertEqual(self.pending.read_bytes(), pending)
        self.assertTrue(dismiss(self.root, route, self.path))
        self.assertEqual(route.completion, b"COMPLETE 35 Staff_10 1\n")
        self.assertFalse(self.pending.exists())
        self.assertEqual(before, self.path.read_bytes())
        self.pending.write_bytes(pending)  # Crash after receipt replace, before cleanup.
        report = host.recovery_report(self.path)
        self.assertEqual((report["selected"], report["completed"]), ("complete", True))
        proof = report["completion"]
        self.assertEqual(proof, json.loads(self.proof.read_bytes()))
        self.assertEqual((proof["departure"], proof["credits"], proof["tick"]), (10, 24, 35))
        self.assertEqual(proof["campaign_id"], route.progress.campaign_id)
        self.assertEqual(proof["entry_sha256"], json.loads(before)["entry_sha256"])
        self.assertEqual(proof["snapshot_sha256"], hashlib.sha256(before).hexdigest())
        self.assertEqual(self.pending.read_bytes(), pending)

    def test_legacy_pending_is_still_usable_but_old_completion_cannot_award(self):
        route = open_route(self.path)
        transfer(self.root, route, 10, "End_10", 0)
        self.pending.write_bytes(route.ending_stamp(10))
        route = open_route(self.path)
        self.assertEqual(route.first, 11)
        transfer(self.root, route, 24, "Staff_10", 1)
        self.pending.write_bytes(route.ending_stamp(24))
        self.proof.write_text('{"revision":3,"level":"Staff_10","group":1,"tick":35}')
        self.assertFalse(host.recovery_report(self.path)["completed"])
        route = open_route(self.path)
        self.assertEqual(route.first, 25)
        self.assertTrue(dismiss(self.root, route, self.path))
        self.assertTrue(host.recovery_report(self.path)["completed"])

    def test_legacy_credits_with_unknown_predecessor_allow_dismissal_only(self):
        route = open_route(self.path)
        for target in ("End_10", "Rhop_10", "End_10", "Staff_10"):
            route.progress.advance(target)
        self.pending.write_bytes(route.ending_stamp(24))
        route = open_route(self.path)
        self.assertEqual(route.credits, (24, "End_10", "Staff_10", 1, 0))
        pair(route, 35)
        (self.root / "credits-dismissed.txt").write_text("35 Staff_10 1\n")
        self.assertTrue(host.finish_credits(self.root, route, host.STORY_CREDITS, self.path))
        self.assertFalse(self.proof.exists())
        self.assertIsNone(route.completion)

    def test_completed_visit_with_checkpoint_and_reserve(self):
        route = credits(self.root, self.path)
        slot = host.Progress.for_campaign(self.path, 3)
        (self.root / "checkpoint.txt").write_bytes(b"CP1 Staff_10 30 1 2 3 4 5 6\n")
        (self.root / "checkpoint-state.bin").write_bytes(world_snapshot("Staff_10", 30))
        self.assertEqual(slot.save(self.root, "Staff_10"), 30)
        dismiss(self.root, route, self.path)
        slot.entry.unlink()
        report = host.recovery_report(self.path)
        self.assertEqual((report["selected"], report["tick"], report["entry"]),
                         ("complete", None, "reserve"))
        self.assertFalse(slot.entry.exists())
        slot.entry_reserve.unlink()
        with self.assertRaises(ValueError):
            host.recovery_report(self.path)

    def test_invalid_or_misplaced_receipts_cannot_finish_a_visit(self):
        route = credits(self.root, self.path)
        dismiss(self.root, route, self.path)
        raw = self.proof.read_bytes()
        original = json.loads(raw)
        for field, value in (("revision", 4), ("campaign_id", "a"*32), ("level", "End_10"),
                             ("previous", "Rhop_10"), ("group", True), ("tick", 24),
                             ("tick", 0x100000000), ("departure", 24), ("credits", 23),
                             ("origin", "Jail_10"), ("entry_sha256", "0"*64),
                             ("snapshot_sha256", "1"*64), ("extra", 1)):
            with self.subTest(field=field, value=value):
                proof = dict(original)
                del proof["sha256"]
                proof[field] = value
                proof["sha256"] = campaign._digest(proof)
                self.proof.write_text(json.dumps(proof))
                with self.assertRaises(ValueError):
                    host.recovery_report(self.path)
        for bad in (raw[:-1], raw.replace(b'"tick": 35', b'"tick": 36'),
                    b'{"group":1,' + raw[1:], b" " * 2049, b"[]"):
            self.proof.write_bytes(bad)
            with self.assertRaises(ValueError):
                host.recovery_report(self.path)
            self.assertEqual(self.proof.read_bytes(), bad)
        other = self.root / "story2.json"
        credits(self.root, other)
        (self.root / "story2.json.complete.json").write_bytes(raw)
        with self.assertRaises(ValueError):
            host.recovery_report(other)

    def test_same_id_and_revision_different_transfer(self):
        route = open_route(self.path)
        transfer(self.root, route, 10, "End_10", 0)
        old = self.path.read_bytes()
        mirror = self.root / "story.json.recovery"
        old_mirror = mirror.read_bytes()
        transfer(self.root, route, 24, "Staff_10", 1)
        pending = self.pending.read_bytes()
        dismiss(self.root, route, self.path)
        self.path.write_bytes(old)
        mirror.write_bytes(old_mirror)
        other = open_route(self.path)
        other.progress.advance("Staff_10", (1, 2, 3), prepare=host.Progress.prepare_transfer(
            world_snapshot("Staff_10", 24, player=True, boolean=1)))
        self.pending.write_bytes(pending)
        self.assertIsNone(open_route(self.path).credits)
        with self.assertRaises(ValueError):
            host.recovery_report(self.path)

    def test_completed_host_returns_before_relay_or_engine(self):
        route = credits(self.root, self.path)
        dismiss(self.root, route, self.path)
        checkout = self.root / "patched"
        exe = checkout / "build/Release/Rayman2.exe"
        exe.parent.mkdir(parents=True)
        exe.touch()
        (self.root / "runtime.py").touch()
        (checkout / "local.json").write_text(json.dumps({"gog": str(self.root / "fixture")}))
        args = host.parse_args(["--story", "--campaign", str(self.path)])
        async def launch():
            await host.sessions(args, asyncio.Event())

        with patch.object(host, "ROOT", self.root), patch.object(host, "installed_levels", return_value=LEVELS), \
                patch.object(host, "serve", side_effect=AssertionError("relay")), \
                patch.object(host.subprocess, "Popen", side_effect=AssertionError("engine")):
            asyncio.run(launch())


if __name__ == "__main__":
    unittest.main()
