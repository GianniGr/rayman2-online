"""Synthetic fixtures only. Run python -B -m unittest coop3.test_story."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from coop3.story import Story


ENTRY = b"\x00\x80\xff"
NEXT = b"\x0a\x01\x00"
FIRST = b"\x00\xffprivate\x00"
INITIAL = dict(yellow=0, masks=[], powers=[], story={}, quests={})
EARNED = dict(yellow=5, masks=["m1"], powers=["p1"],
              story={"gate": True}, quests={"task": 2})


def accepted(level, entry, native, world, facts, finished):
    return world.startswith(level.encode("ascii")) and native != b"invalid"


class CampaignTests(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.host = self.new()
        self.initial = self.host.start("A", ENTRY, 1, native=FIRST, world=b"A1",
                                       facts=INITIAL)

    def new(self, session=9, validate=accepted):
        return Story(self.root, {"A", "B"}, {("A", "B", NEXT)}, {"B"},
                     session, 1, validate=validate)

    def save(self):
        self.host.observe(9, 1, 2, **EARNED)
        return self.host.checkpoint(9, 1, 2, native=b"new", world=b"A2")

    def test_party_progress_restart(self):
        saved = self.save()
        self.assertEqual(self.host.checkpoint(9, 1, 2, native=b"new", world=b"A2"), saved)
        other = self.new(12)
        restored = other.resume(1)
        self.assertEqual(restored, saved)
        restored["facts"]["powers"].clear()
        state = other.snapshot()
        self.assertEqual(state["powers"], ["p1"])
        self.assertEqual(state["session"], 12)
        self.assertNotIn("native", state)
        self.assertNotIn("world", state)
        state["quests"].clear()
        self.assertEqual(other.snapshot()["quests"], {"task": 2})
        self.assertEqual(self.new().resume(1)["facts"], EARNED)

    def test_wipe_preempts_exit_and_discards_unsaved_state(self):
        self.host.observe(9, 1, 2, **EARNED)
        self.assertEqual(self.host.wipe(9, 1, 2, 2), self.initial)
        self.assertEqual(self.host.snapshot()["yellow"], 0)
        with self.assertRaises(ValueError):
            self.host.exit(9, 1, 2, "B", NEXT, 3, native=b"exit", world=b"B1")
        self.host.observe(9, 2, 3, **EARNED)
        self.assertEqual(self.host.snapshot()["yellow"], 5)

    def test_reject_stale_and_invalid_samples(self):
        self.save()
        before = self.host.snapshot()
        for stamp in [(8, 1, 3), (9, 2, 3), (9, True, 3), (9, 1, 2)]:
            with self.assertRaises(ValueError):
                self.host.observe(*stamp, **EARNED)
        for changes in (dict(yellow=True), dict(yellow=1001), dict(yellow=4),
                        dict(masks=[]), dict(powers=["p1", "p1"]), dict(quests={"k": []})):
            with self.assertRaises(ValueError):
                self.host.observe(9, 1, 3, **dict(EARNED, **changes))
        self.assertEqual(self.host.snapshot(), before)

    def test_exit_then_terminal_event(self):
        self.host.observe(9, 1, 2, **EARNED)
        with self.assertRaises(ValueError):
            self.host.finish(9, 1, 2, native=b"end", world=b"A2")
        for entry, world in [(ENTRY, b"B1"), (NEXT, b"A2")]:
            with self.assertRaises(ValueError):
                self.host.exit(9, 1, 2, "B", entry, 2, native=b"exit", world=world)
        target = self.host.exit(9, 1, 2, "B", NEXT, 2, native=b"exit", world=b"B1")
        self.assertEqual(target["entry"], NEXT)
        self.assertEqual(self.new().resume(1), target)
        self.assertEqual(self.host.wipe(9, 2, 3, 3), target)
        self.host.observe(9, 3, 4, **dict(EARNED, quests={"task": 3}))
        self.host.finish(9, 3, 4, native=b"end", world=b"B2")
        resumed = self.new(10)
        self.assertTrue(resumed.resume(1)["finished"])
        self.assertEqual(resumed.snapshot()["quests"], {"task": 3})
        with self.assertRaises(ValueError):
            resumed.observe(10, 1, 2, **EARNED)

    def test_corruption_and_repair(self):
        self.save()
        (self.root / "coop3-story-0.osc").write_bytes(b"partial")
        fresh = self.new()
        self.assertEqual(fresh.resume(1), self.initial)
        self.assertTrue(fresh.recovered)
        fresh.observe(9, 1, 2, **EARNED)
        fixed = fresh.checkpoint(9, 1, 2, native=b"repaired", world=b"A2")
        self.assertEqual(self.new().resume(1), fixed)
        for path in self.root.glob("coop3-story-*.osc"):
            path.write_bytes(b"broken")
        with self.assertRaises(ValueError):
            self.new().resume(1)
        with self.assertRaises(ValueError):
            self.new().start("A", ENTRY, 1, native=FIRST, world=b"A1", facts=INITIAL)

    def test_validator_failure_and_personal_slot_isolation(self):
        personal = self.root / "personal.sav"
        personal.write_bytes(FIRST)
        self.save()
        older = self.new(validate=lambda a, b, native, *rest: native == FIRST)
        self.assertEqual(older.resume(1)["native"], FIRST)
        self.assertTrue(older.recovered)
        with self.assertRaises(FileExistsError):
            self.new().start("A", ENTRY, 1, native=FIRST, world=b"A1", facts=INITIAL)
        self.assertEqual(personal.read_bytes(), FIRST)

    def test_failed_replace_does_not_publish_exit(self):
        self.save()
        with patch("coop3.story.os.replace", side_effect=OSError("disk full")):
            with self.assertRaises(OSError):
                self.host.exit(9, 1, 2, "B", NEXT, 2, native=b"exit", world=b"B1")
        self.assertEqual(self.host.snapshot()["revision"], 1)
        self.assertEqual(self.new().resume(1)["world"], b"A2")
        self.assertEqual(len(list(self.root.iterdir())), 2)
