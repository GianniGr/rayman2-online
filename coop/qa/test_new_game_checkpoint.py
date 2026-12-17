"""Read-only regressions for the two recorded (overlapping) Story timelines."""
import json
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import new_game_checkpoint as proof


ROOT = Path(__file__).resolve().parents[1]/"buildlogs/evidence"
CHECKPOINT = ROOT/"new-game-esbjrodl"
SOURCE = ROOT/"upper-scene-lvgen_ta"


def changed(path, before, after):
    """Substitute one existing receipt in memory; never edit the evidence."""
    method = "read_bytes" if isinstance(before, bytes) else "read_text"
    original = getattr(Path, method)
    data = original(path)
    if before not in data:
        raise AssertionError(f"Missing test receipt in {path}")

    def read(self, *args, **kwargs):
        return data.replace(before, after, 1) if self == path else original(self, *args, **kwargs)

    return patch.object(Path, method, read)


class Labels(unittest.TestCase):
    def test_diagnostic_at_either_end_is_rejected_before_loading_saves(self):
        for pair in (("diagnostic-new-game", "hub"), ("fresh", "diagnostic-hub")):
            with self.subTest(pair=pair), self.assertRaisesRegex(ValueError, "Synthetic"):
                proof.audit(*pair)


@unittest.skipUnless(CHECKPOINT.exists() or SOURCE.exists(), "Local Story captures unavailable")
class RecordedChain(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.record = proof.handoff(CHECKPOINT, SOURCE)
        cls.learn = sorted(CHECKPOINT.glob("*.trace"))[-1]

    def test_real_chain_has_two_independent_watermarks(self):
        result = proof.audit(CHECKPOINT, SOURCE)
        self.assertTrue(result["new_game_checkpoint"] and result["restored"])
        self.assertFalse(result["uninterrupted"] or result.get("new_game") or result["synthetic"])
        self.assertEqual(result["original"]["starts"], [1, 123, 7466])
        self.assertEqual(result["original"]["shared_ticks"], 21326)
        self.assertEqual(result["first_cage"], 11286)
        self.assertEqual(result["p2_contacts"], {81: 13965, 23: 15137, 24: 15452, 47: 16412, 22: 19935})
        self.assertEqual((result["checkpoint"], result["rescue"], result["playback_tick"]),
                         (20449, 20955, 20957))
        self.assertLess(result["rescue"], result["original"]["shared_ticks"])
        self.assertEqual((result["path"], result["scene"], result["exit_tick"], result["arrival"]),
                         ("cinematic", 20451, 26520, 26521))
        self.assertEqual(result["save"], dict(revision=4, cages=[840, 841], lums=5, completion=1133))

    def test_manifest_staged_slot_and_actual_restore_are_independently_required(self):
        slot, = SOURCE.glob("campaign.json.*.osc")
        for path, before, after, message in (
                (SOURCE/"cage-start.json", proof.UPPER.encode(), b"0"*64, "inventory"),
                (slot, self.record[3], self.record[3][:-1], "Changed staged"),
                (SOURCE/"checkpoint-state.bin", self.record[2], self.record[2][:-1], "restore pair"),
                (SOURCE/"checkpoint.txt", b"20449", b"20448", "restore pair"),
                (SOURCE/"checkpoint.log", "RESTORE ", "REJECT ", "ambiguous"),
                (SOURCE/"checkpoint.log", "OPENING ", "ENTRY Learn_10 PLAYER\nOPENING ", "ambiguous")):
            with self.subTest(path=path, before=message), changed(path, before, after), \
                    self.assertRaisesRegex(ValueError, message):
                proof.handoff(CHECKPOINT, SOURCE)

    def test_no_marker_inference_from_proximity_or_saved_bytes(self):
        world, = CHECKPOINT.glob("*.world.log")
        history = proof.marker_receipt.frames(world, 20360, 20449)
        life = self.learn.with_suffix(".life.log").read_text().splitlines()
        receipt, = [r for r in life if r.startswith("MARKER_SAVE ")]
        for rows in ([], [receipt]*2, [receipt.replace("65 2", "65 1")],
                     [receipt.replace("15 0", "15 1")], [receipt.replace("21.7927361", "21.6927361")]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                proof.marker(rows, history, self.record)
        with self.assertRaisesRegex(ValueError, "landing"):
            proof.marker([receipt], {20449: history[20449]}, self.record)

    def test_wrong_owner_and_duplicate_native_grant(self):
        summary = json.loads((CHECKPOINT/"traversal.json").read_bytes())
        frames, _, visits, learn = proof.timeline(CHECKPOINT, summary, proof.ROUTE, 1)
        path, rows, clocks = learn
        grant, = [r for r in rows if r.startswith("CAGE_GRANT ")]
        with self.assertRaisesRegex(ValueError, "native cage grant"):
            proof.rescue((path, rows+[grant], clocks), visits[-1], frames, 11286, 78)
        with changed(path.with_suffix(".impact.log"), "3821 78 27 36 CREAD 10 2", "3821 78 27 36 CREAD 10 1"), \
                self.assertRaisesRegex(ValueError, "P2 impact"):
            proof.rescue(learn, visits[-1], frames, 11286, 78)

    def test_jail_departure_and_last_lum_contact_are_not_inferred_from_the_save(self):
        with changed(CHECKPOINT/"jail_20/exit-proof.txt", "7465", "7464"), \
                self.assertRaisesRegex(ValueError, "departure"):
            proof.fresh(CHECKPOINT, self.record)
        with changed(self.learn.with_suffix(".credit.log"), "12470 22 1 2", "12470 22 1 1"), \
                self.assertRaisesRegex((ValueError, RuntimeError), "contact"):
            proof.fresh(CHECKPOINT, self.record)

    def test_restart_requires_its_own_grant_vote_and_boundary(self):
        trace = sorted(SOURCE.glob("*.trace"))[0]
        for path, before, after in (
                (trace.with_suffix(".interaction.log"), "841 128 384 1 2", "841 128 384 0 1"),
                (SOURCE/"skip-applied.txt", "20451", "20450"),
                (SOURCE/"transition.txt", "mapmonde", "learn_10"),
                (SOURCE/"traversal.json", b"20451", b"20452")):
            with self.subTest(path=path), changed(path, before, after), \
                    self.assertRaises((ValueError, RuntimeError)):
                proof.restored(SOURCE, self.record)


if __name__ == "__main__":
    unittest.main()
