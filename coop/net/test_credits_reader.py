"""External save readers must not abort an already committed credits visit."""
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from . import host
from .test_completion import credits, dismiss, open_route, transfer


@unittest.skipUnless(os.name == "nt", "Windows sharing semantics")
class CreditsReader(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.path = self.root/"story.json"
        self.stamp = self.root/"story.json.ending"

    def staff(self, *, damage=False):
        route = open_route(self.path)
        transfer(self.root, route, 10, "End_10", 0)
        replace = os.replace
        readers = []

        def lock_after_swap(src, dst):
            replace(src, dst)
            if Path(dst) == self.path:
                self.assertTrue(self.stamp.read_bytes().startswith(b"OSET1 "))
                if damage:
                    self.stamp.write_bytes(self.stamp.read_bytes()[:-1])
                readers.append(self.stamp.open("rb"))

        try:
            with patch.object(os, "replace", lock_after_swap):
                transfer(self.root, route, 24, "Staff_10", 1)
            self.assertEqual(len(readers), 1)
            self.assertTrue(route.confirmed)
            self.assertIsNone(route.completion)
            self.assertFalse(host.recovery_report(self.path)["completed"])
        finally:
            for reader in readers:
                reader.close()

    def test_journal_still_selects_credits_after_locked_compaction(self):
        self.staff()
        self.assertTrue(self.stamp.read_bytes().startswith(b"OSET1 "))
        with self.stamp.open("rb"):
            resumed = open_route(self.path)
            self.assertEqual(resumed.ending, host.StoryEnding(10, 24))
            self.assertTrue(dismiss(self.root, resumed, self.path))
        self.assertTrue(host.recovery_report(self.path)["completed"])

    def test_locked_pre_swap_retry_must_discard_staff_candidate(self):
        route = open_route(self.path)
        transfer(self.root, route, 10, "End_10", 0)
        replace = os.replace

        def interrupt(src, dst):
            if Path(dst) == self.path:
                raise InterruptedError
            replace(src, dst)

        with patch.object(os, "replace", interrupt), self.assertRaises(InterruptedError):
            transfer(self.root, route, 24, "Staff_10", 1)
        with self.stamp.open("rb"), self.assertRaises(PermissionError):
            open_route(self.path)
        resumed = open_route(self.path)
        self.assertEqual(resumed.ending, host.StoryEnding(10))
        self.assertIsNone(resumed.credits)

    def test_torn_journal_cannot_substitute_for_locked_compaction(self):
        with self.assertRaises(PermissionError):
            self.staff(damage=True)
        self.assertIsNone(open_route(self.path).credits)
        self.assertFalse(host.recovery_report(self.path)["completed"])

    def test_locked_cleanup_does_not_cancel_party_notification(self):
        route = credits(self.root, self.path)
        with self.stamp.open("rb") as reader:
            self.assertTrue(dismiss(self.root, route, self.path))
            self.assertEqual(route.completion, b"COMPLETE 35 Staff_10 1\n")
            self.assertIsNone(route.credits)
            self.assertEqual(reader.read(), self.stamp.read_bytes())
        self.assertTrue(host.recovery_report(self.path)["completed"])

    def test_unpublished_completion_still_fails_and_keeps_credits(self):
        route = credits(self.root, self.path)
        with self.stamp.open("rb"), patch.object(host, "replace_bytes", side_effect=PermissionError):
            with self.assertRaises(PermissionError):
                dismiss(self.root, route, self.path)
        self.assertIsNone(route.completion)
        self.assertFalse(host.recovery_report(self.path)["completed"])
        self.assertEqual(open_route(self.path).ending, host.StoryEnding(10, 24))
