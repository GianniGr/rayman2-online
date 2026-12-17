"""First actor-update observations must cover exactly one complete entry."""
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .pickup_transfer import check_first_update
else:
    from pickup_transfer import check_first_update


class FirstUpdateTests(unittest.TestCase):
    def test_save_replay_requires_actual_paired_boundary(self):
        from qa.pickup_recovery import replay_interrupted_pair
        boundary = [f"{kind} {tick} 1 2 3 1 4 5 6\n".encode()
                    for tick in (970, 971) for kind in ("STATE", "WORLD")]
        for bad in (boundary[:-1], boundary + boundary[-1:], boundary[2:] + boundary[:2],
                    [*boundary[:2], boundary[3], boundary[2]]):
            with self.assertRaisesRegex(RuntimeError, "boundary pair"):
                replay_interrupted_pair(b"", b"", bad, ".json")

    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.path = Path(scratch.name) / "entry-update.log"
        self.saved = {key: (bytes(4),) for key in [6, 20, 45, 46, 49, 50, 67]}
        self.saved.update({f"42[{i}]": ((32 if i == 5 else 0).to_bytes(4, "little"),)
                           for i in range(45)})

    @staticmethod
    def trace(early):
        start = "FLAGS 1 0 0 255 0 0 0 0\nCELLS 1" + " 0" * 45
        after = [0] * 45
        if early:
            after[5] = 32
        return (f"ENTRY Morb_00\n{start}\nAPPLIED {int(early)}\n"
                f"FLAGS 2 0 0 {0 if early else 255} 0 0 0 0\n"
                f"CELLS 2 {' '.join(map(str, after))}\n")

    def test_control_and_replay(self):
        for early in (False, True):
            self.path.write_text(self.trace(early))
            result = check_first_update(self.path, self.saved, early)
            self.assertEqual(result["matches_entry"], early)
            self.assertEqual(result["fields"], 52)

    def test_default_requires_pre_actor_replay(self):
        self.path.write_text(self.trace(True))
        self.assertTrue(check_first_update(self.path, self.saved)["matches_entry"])
        self.path.write_text(self.trace(False))
        with self.assertRaises(RuntimeError):
            check_first_update(self.path, self.saved)

    def test_reject_duplicate_partial_or_unrelated_changes(self):
        good = self.trace(True)
        for bad in (good * 2, good[:-3] + "\n", good[:-2] + "1\n",
                    good.replace("APPLIED 1", "APPLIED 0"),
                    good.replace("FLAGS 1 0 0 255", "FLAGS 1 0 0 0")):
            self.path.write_text(bad)
            with self.assertRaises(RuntimeError):
                check_first_update(self.path, self.saved, True)


if __name__ == "__main__":
    unittest.main()
