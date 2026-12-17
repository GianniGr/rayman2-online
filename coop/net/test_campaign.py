"""Campaign checkpoint tests use only temporary files and fixture level names."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

if __package__:
    from . import campaign
else:
    import campaign


LEVELS = ("Morb_00", "Morb_10", "Boat01", "GLob_10")


class Checkpoint(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.path = self.root / "host" / "campaign.json"

    def test_initial_save_and_resume(self):
        state = campaign.Campaign(self.path, iter(LEVELS), "mOrb_00")
        self.assertEqual((state.level, state.previous, state.revision), ("Morb_00", None, 1))
        self.assertEqual(state.visited, ("Morb_00",))
        self.assertTrue(self.path.is_file())
        self.assertEqual(campaign.Campaign(self.path, LEVELS, "Boat01").level, "Morb_00")
        self.assertTrue(state.advance("MORB_10"))
        self.assertTrue(state.advance("glob_10"))
        self.assertTrue(state.advance("morb_10"))
        self.assertFalse(state.advance("Morb_10"))
        reopened = campaign.Campaign(self.path, LEVELS)
        self.assertEqual((reopened.level, reopened.previous, reopened.revision),
                         ("Morb_10", "GLob_10", 4))
        self.assertEqual(reopened.visited, ("Morb_00", "Morb_10", "GLob_10"))

    def test_entry_persistence_validation_and_reset(self):
        state = campaign.Campaign(self.path, LEVELS)
        self.assertIsNone(state.entry)
        state.advance("Boat01", entry=(0, 130, 255))
        resumed = campaign.Campaign(self.path, LEVELS)
        self.assertEqual(resumed.entry, (0, 130, 255))
        before = self.path.read_bytes()
        for value in ((), (3, 5), (1, 2, 3, 4), (True, 1, 2), (-1, 2, 3),
                      (0, 1, 256), (1, 2, 3.0), "abc"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                resumed.advance("GLob_10", entry=value)
        self.assertEqual(before, self.path.read_bytes())
        self.assertFalse(resumed.advance("Boat01"))
        self.assertEqual(resumed.entry, (0, 130, 255))
        resumed.advance("GLob_10")
        self.assertIsNone(campaign.Campaign(self.path, LEVELS).entry)

    def test_visit_identity_and_lazy_migration(self):
        state = campaign.Campaign(self.path, LEVELS)
        old = state.campaign_id
        state.advance("Boat01")
        self.assertEqual(campaign.Campaign(self.path, LEVELS).campaign_id, old)
        data = json.loads(self.path.read_text())
        del data["sha256"], data["campaign_id"]
        data["sha256"] = campaign._digest(data)
        self.path.write_text(json.dumps(data))
        original = self.path.read_bytes()
        legacy = campaign.Campaign(self.path, LEVELS)
        self.assertEqual(self.path.read_bytes(), original)
        self.assertNotEqual(legacy.campaign_id, old)
        legacy.advance("Morb_00")
        self.assertEqual(campaign.Campaign(self.path, LEVELS).campaign_id, legacy.campaign_id)
        self.path.unlink()
        self.assertNotEqual(campaign.Campaign(self.path, LEVELS).campaign_id, legacy.campaign_id)

    def test_memory_only(self):
        state = campaign.Campaign(None, LEVELS)
        state.advance("boat01")
        self.assertEqual((state.level, state.previous, state.revision), ("Boat01", "Morb_00", 2))
        with self.assertRaises(AttributeError):
            state.level = "Morb_10"

    def test_reject_paths_and_unknown_levels(self):
        state = campaign.Campaign(self.path, LEVELS)
        before = self.path.read_bytes()
        for value in ("", "Menu", ".", "..", "Morb_00/../Morb_10", "Boat01.txt",
                      "Morb_10:stream", "C:\\Boat01", "\\\\host\\share", "Boat01\x00",
                      "Morb_10\n", "Con", "PRN", "AUX", "-1", "x" * 32, None, 1, []):
            with self.subTest(value=value), self.assertRaises(ValueError):
                state.advance(value)
        self.assertEqual(state.revision, 1)
        self.assertEqual(before, self.path.read_bytes())
        self.assertEqual([self.path], list(self.path.parent.iterdir()))
        with self.assertRaises(ValueError):
            campaign.Campaign(None, LEVELS + ("morb_00",))
        with self.assertRaises(ValueError):
            campaign.Campaign(None, LEVELS + ("../unsafe",))

    def test_direct_directories_only(self):
        for level in (*LEVELS, "skip.me", "skip me", "mEnU", "x" * 16, "skip-me"):
            (self.root / level).mkdir()
        (self.root / LEVELS[0] / "nested").mkdir()
        (self.root / "readme").touch()
        self.assertEqual(campaign.installed_levels(self.root), tuple(sorted(LEVELS, key=str.casefold)))

    def test_failed_replace_does_not_advance(self):
        state = campaign.Campaign(self.path, LEVELS)
        previous_bytes = self.path.read_bytes()
        with patch.object(campaign.os, "replace", side_effect=PermissionError("busy")):
            with self.assertRaises(PermissionError):
                state.advance("Boat01")
        self.assertEqual((state.level, state.previous, state.revision), ("Morb_00", None, 1))
        self.assertEqual(previous_bytes, self.path.read_bytes())
        self.assertEqual([self.path], list(self.path.parent.iterdir()))
        state.advance("Boat01")
        self.assertEqual(campaign.Campaign(self.path, LEVELS).level, "Boat01")

    def test_corruption_preserved_and_reported(self):
        state = campaign.Campaign(self.path, LEVELS)
        state.advance("Boat01")
        saved = self.path.read_bytes()
        for bad in (b"", b"[]", b"{", b"\xff", b"{} " * 22000,
                    saved.replace(b"Boat01", b"Morb_10"), b'{"revision":7,' + saved[1:]):
            self.path.write_bytes(bad)
            with self.assertRaises(ValueError):
                campaign.Campaign(self.path, LEVELS)
            self.assertEqual(self.path.read_bytes(), bad)
        self.path.write_bytes(saved)
        with self.assertRaises(ValueError):
            campaign.Campaign(self.path, ("Boat01",))
        self.assertEqual(self.path.read_bytes(), saved)

    def test_semantics_even_with_valid_checksum(self):
        state = campaign.Campaign(self.path, LEVELS)
        state.advance("Boat01")
        saved = json.loads(self.path.read_text())
        del saved["sha256"]
        for k, v in (("visited", ["Morb_00", "morb_00"]), ("previous", "Boat01"),
                     ("previous", None), ("visited", ["Boat01"]), ("level", "../../x"),
                     ("revision", 0), ("revision", True), ("version", 2), ("entry", [1, 256, 3]),
                     ("campaign_id", "../"), ("campaign_id", None),
                     ("entry_sha256", None), ("entry_sha256", "z"*64), ("entry_sha256", "a"*63)):
            data = dict(saved, **{k: v})
            data["sha256"] = campaign._digest(data)
            self.path.write_text(json.dumps(data))
            with self.subTest(field=k, value=v), self.assertRaises(ValueError):
                campaign.Campaign(self.path, LEVELS)


if __name__ == "__main__":
    unittest.main(verbosity=2)
