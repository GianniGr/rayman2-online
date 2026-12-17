"""Power loss and Windows sharing conflicts at the two Story map commits."""
import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from . import host
from .test_completion import LEVELS, open_route, pair, transfer
from .test_progress import world_snapshot


class Interrupted(OSError):
    pass


class EndingCommit(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.path = self.root / "story.json"
        self.stamp = self.root / "story.json.ending"
        self.route = open_route(self.path)

    def end(self):
        transfer(self.root, self.route, 10, "End_10", 0)

    def staff(self):
        transfer(self.root, self.route, 24, "Staff_10", 1)

    def interrupt(self, transition, *, after):
        replace = os.replace

        def swap(src, dst):
            if Path(dst) != self.path:
                return replace(src, dst)
            if after:
                replace(src, dst)
            raise Interrupted

        with patch.object(os, "replace", swap), self.assertRaises(Interrupted):
            transition()
        self.assertFalse(self.route.confirmed)
        self.assertIsNone(self.route.completion)

    def resume(self, level, base, ending, checkpoint=0):
        progress = host.Campaign(self.path, LEVELS, dedicated=True)
        self.assertEqual(progress.level, level)
        before = {p.name: p.read_bytes() for p in self.root.iterdir()}
        self.assertFalse(host.recovery_report(self.path, progress)["completed"])
        inspected = host.Route(progress, story=True)
        self.assertEqual(inspected.resume_ending(self.path, host.STORY_CREDITS, checkpoint,
                                                inspect=True), base)
        self.assertEqual(inspected.ending, ending)
        self.assertEqual(before, {p.name: p.read_bytes() for p in self.root.iterdir()})
        progress.confirm_recovery()
        self.route = open_route(self.path, checkpoint)
        self.assertEqual((self.route.first, self.route.ending), (base+1, ending))
        self.assertIsNone(self.route.completion)
        self.assertFalse((self.root / "story.json.complete.json").exists())
        env = {}
        host.prepare_credits(self.root, env, self.route)
        if ending:
            self.assertEqual(self.stamp.read_bytes(), ending.pending(progress))
            entry = world_snapshot(level, ending.credits or ending.departure, player=True)
            self.assertEqual(json.loads(progress.snapshot)["entry_sha256"], hashlib.sha256(entry).hexdigest())
            self.assertEqual(host.Progress.for_campaign(self.path, progress.revision).entry_data(level), entry)
        if level == "Staff_10":
            self.assertEqual(env["OSO_CREDITS_ENTRY"], f"{base} End_10 Staff_10 1 1")
        else:
            self.assertNotIn("OSO_CREDITS_ENTRY", env)

    @unittest.skipUnless(os.name == "nt", "Windows open file denies replacement")
    def test_open_stamp_cannot_strand_credits(self):
        self.end()
        with self.stamp.open("rb") as reader, self.assertRaises(PermissionError):
            self.staff()
        self.resume("End_10", 10, host.StoryEnding(10))
        self.staff()
        self.resume("Staff_10", 24, host.StoryEnding(10, 24))

    def test_failure_to_publish_first_stamp_keeps_boss(self):
        with patch.object(host, "replace_bytes", side_effect=PermissionError), self.assertRaises(PermissionError):
            self.end()
        self.resume("Rhop_10", 0, None)

    def test_interrupted_before_ending_swap_does_not_authorize_departure(self):
        self.interrupt(self.end, after=False)
        self.resume("Rhop_10", 0, None)
        self.assertFalse(self.stamp.exists())

    def test_interrupted_after_ending_swap(self):
        self.interrupt(self.end, after=True)
        self.resume("End_10", 10, host.StoryEnding(10))

    def test_interrupted_before_credits_swap_retry_cannot_inherit_credits(self):
        self.end()
        self.interrupt(self.staff, after=False)
        self.resume("End_10", 10, host.StoryEnding(10))
        # Same target, transfer and tick, but wrong group this time.
        transfer(self.root, self.route, 24, "Staff_10", 2)
        self.assertFalse(self.stamp.exists())
        self.assertIsNone(open_route(self.path).credits)

    def test_interrupted_after_credits_swap(self):
        self.end()
        self.interrupt(self.staff, after=True)
        self.resume("Staff_10", 24, host.StoryEnding(10, 24))

    def test_legacy_ending_then_interrupted_credits_with_later_checkpoint(self):
        self.end()
        self.stamp.write_bytes(self.route.ending_stamp(10))
        self.route = open_route(self.path, 13)
        self.interrupt(self.staff, after=True)
        self.resume("Staff_10", 29, host.StoryEnding(10, 24), 29)

    def test_unmatched_and_corrupt_journals_are_not_evidence(self):
        self.end()
        self.interrupt(self.staff, after=True)
        raw = self.stamp.read_bytes()
        for bad in (raw[:-1], raw + raw, raw.replace(b" 24 ", b" 25 "), raw[1:]):
            self.stamp.write_bytes(bad)
            self.assertIsNone(open_route(self.path).credits)
        other = self.root / "other.json"
        other_route = open_route(other)
        transfer(self.root, other_route, 10, "End_10", 0)
        transfer(self.root, other_route, 24, "Staff_10", 1)
        (self.root / "other.json.ending").write_bytes(raw)
        self.assertIsNone(open_route(other).credits)

    def test_new_stamp_waits_for_destination_pair_and_valid_world(self):
        self.end()
        old = self.stamp.read_bytes()
        pair(self.route, 24)
        (self.root / "transition.txt").write_text("24 Staff_10\n")
        (self.root / "exit-proof.txt").write_text("24 End_10 Staff_10 1\n")
        host.next_map(self.root, self.route, host.STORY_CREDITS)
        self.route.prepare_entry = host.Progress.prepare_transfer(b"bad")
        self.route.observe(b"STATE", 25, b"STATE 25 0 0 0 1 0 0 0\n")
        self.assertEqual(self.stamp.read_bytes(), old)
        with self.assertRaisesRegex(ValueError, "Invalid campaign transfer"):
            self.route.observe(b"WORLD", 25, b"WORLD 25 5 5 0 0\n")
        self.assertEqual(self.stamp.read_bytes(), old)
        self.resume("End_10", 10, host.StoryEnding(10))
