"""Offline synthetic controls for python -B -m unittest qa.test_whale_entry."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
import unittest

from qa.whale_entry import compare, controls


class EntryTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix="oso-entry-test-")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "route.json").write_text('{"axis":49153,"walk":false}')

    def sample(self, name, delay=0, drift=0, bad_axis=False, success=False):
        folder = self.root / name
        folder.mkdir()
        dive = name == "dive"
        frames, movement, water, axis = {}, [], [], []
        for t in range(100, 721):
            p1 = controls(t-1, dive, False)[0]
            p2 = controls(t-1-delay, dive, False)[1]
            x = t / 10 + (drift if 300 <= t < 310 else 0)
            swimming = (success or not dive) and t >= 405
            z = -24 if t < 490 else -35
            frames[t] = [p1, p2, [0,0,-35 if dive and t > 520 else -17],
                         [x,0,z], [12,12], [0,69 if swimming else 215]]
            if t > 100:
                pos = frames[t-1][3]
                flags = 2 if (success or not dive) and t > 405 else 1
                movement.append(f"MOVE1 {t} 2 2 Whale_05 {p2} 65535 {p2} 0 {flags} 0 {pos[0]} 0 {pos[2]}")
            else:
                movement.append("MOVE1 100 2 2 Whale_05 0 65535 0 0 1 0 10 0 -15")
            for seat, mode, contact in ((1, dive and t >= 270, False), (2, swimming, 405 <= t <= 420)):
                s, g = int(mode), int(not mode)
                water.append(f"WATER1 {t} {seat} {s} {s} {int(contact)} {g} {g} {g} 1")
            angle = 0 if bad_axis and t == 320 else 49153
            axis.append(f"HEADING1 {t} 2 2 Whale_05 {p2} 2 {t} {angle} 0 -1")
        (folder / "peers.json").write_text(json.dumps([frames,frames]))
        for channel, data in [("movement",movement), ("life",water), ("heading",axis)]:
            (folder / f"synthetic.{channel}.log").write_text("\n".join(data))

    def check_pair(self, **changes):
        self.sample("ashore")
        self.sample("dive", **changes)
        with redirect_stdout(StringIO()):
            return compare(self.root)

    def test_divergence_after_contact_is_a_result(self):
        result = self.check_pair()
        self.assertTrue(result["exact_p2_inputs"])
        self.assertEqual(result["ashore"]["first_swim"], 405)
        self.assertIsNone(result["dive"]["first_swim"])
        self.assertEqual(result["dive"]["first_deep_ground"], 490)

    def test_regression_needs_both_dives(self):
        self.sample("ashore")
        self.sample("dive")
        with redirect_stdout(StringIO()), self.assertRaisesRegex(ValueError, "dive: P2"):
            compare(self.root, require_swim=True)

    def test_both_dives_verified(self):
        self.sample("ashore")
        self.sample("dive", success=True)
        (self.root / "dive/bank.log").write_text("BANK1 100 2 85 1\n")
        with redirect_stdout(StringIO()):
            result = compare(self.root, require_swim=True)
        self.assertEqual(result["dive"]["deep_swim_run"], 230)
        self.assertEqual(result["dive"]["bank_enabled"], 100)

    def test_reject_permission_after_contact(self):
        self.sample("ashore")
        (self.root / "ashore/bank.log").write_text("BANK1 420 2 85 1\n")
        with self.assertRaisesRegex(ValueError, "permission transfer"):
            compare(self.root)

    def test_equal_keys_do_not_prove_equal_camera(self):
        with self.assertRaisesRegex(ValueError, "axis"):
            self.check_pair(bad_axis=True)

    def test_reject_different_bank(self):
        with self.assertRaisesRegex(ValueError, "Unmatched"):
            self.check_pair(drift=2)

    def test_reject_delayed_jump_even_on_same_path(self):
        with self.assertRaisesRegex(ValueError, "Unmatched"):
            self.check_pair(delay=3)
