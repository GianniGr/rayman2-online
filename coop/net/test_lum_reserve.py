"""Offline recovery of fixed yellow Lums without a local rescue."""
from pathlib import Path
import tempfile
import unittest

from . import checkpoints as cp, wipe
from .campaign import Campaign
from .progress import Progress
from .test_generated_lums import fixture
from .test_osc8 import FIXED, LEVEL, pair, snapshot


class LumReserve(unittest.TestCase):
    def test_spending_after_last_pickup_cannot_restore_previous_charges(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            checks = cp.Checkpoints(root, LEVEL)
            slot = Progress(root / "visit.osc")
            for tick, keys in ((90, {7, 962, 963}), (91, {7, 963}), (92, {7})):
                state = snapshot((FIXED,), keys, tick=tick, remaining=49)
                checks.capture.write_bytes(pair(tick))
                checks.state.write_bytes(state)
                self.assertEqual(slot.save(root, LEVEL), tick)
            slot.path.write_bytes(b"torn")
            cold = Progress(slot.path)
            self.assertEqual(cold.candidate(LEVEL, 91)[0], 91)
            selected = cold.candidate(LEVEL, 92)
            self.assertEqual(selected[0], 92)
            self.assertEqual(selected[2], state)
            self.assertEqual(cold.candidate(LEVEL, 92, {selected[3][:32]})[0], 91)

    def test_vehicle_revisit_keeps_second_five_and_spent_charge(self):
        level = "Mine_10"
        first = (((31, 9, 24), 5),)
        both = first + (((32, 9, 24), 5),)
        initial = set(range(746, 751)) | {962, 963}
        spent = set(range(741, 751))
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            path = root / "story.json"
            game = Campaign(path, (level, "Mapmonde"), level)
            checks = cp.Checkpoints(root, level, campaign_path=path, campaign_id=game.campaign_id)
            ledger = fixture(b"OSL2", first, level=level, remaining=45)
            checks.departure.write_bytes(ledger)
            for tick, target in ((90, "Mapmonde"), (100, level)):
                checks.outgoing.write_bytes(fixture(b"OSP2", keys=initial, level=target, tick=tick))
                transfer = checks.change_map(target, tick, require_world=True)
                game.advance(target, prepare=Progress.prepare_transfer(transfer, checkpoints=checks))
                checks.commit_departure()
            slot = Progress.for_campaign(path, game.revision)
            self.assertEqual(slot.revisit, ledger)
            for tick, rows, keys in ((110, first, initial), (120, both, spent)):
                state = snapshot(rows, keys, level=level, tick=tick, remaining=50-5*len(rows))
                checks.capture.write_bytes(pair(tick, level))
                checks.state.write_bytes(state)
                self.assertEqual(slot.save(root, level), tick)
            slot.path.write_bytes(b"torn")
            cold = Progress.for_campaign(path, game.revision)
            self.assertEqual(cold.candidate(level, 119)[0], 110)
            fresh = cp.Checkpoints(root / "cold", level, campaign_path=path, campaign_id=game.campaign_id)
            self.assertTrue(fresh.prepare(130, fallback=cold))
            safe = wipe.selected(fresh, cold.entry_data(level), 130)
            self.assertEqual((safe.tick, safe.word & 6), (120, 0))
            self.assertEqual(fresh.state.read_bytes(), state)
            self.assertEqual(fresh.revisit.read_bytes(), ledger)

    def test_reserve_needs_both_verified_receipt_and_registered_world(self):
        for expected, raw in (
                (False, fixture(b"OSC5", keys={7, 962, 963})),
                (False, fixture(b"OSC7", (FIXED,), cells=0, remaining=49)),
                (True, fixture(b"OSC7", (FIXED,), keys={7}, remaining=49))):
            with self.subTest(magic=raw[:4], expected=expected), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                checks = cp.Checkpoints(root, LEVEL)
                slot = Progress(root / "visit.osc")
                checks.capture.write_bytes(pair())
                checks.state.write_bytes(raw)
                self.assertEqual(slot.save(root, LEVEL), 90)
                slot.path.unlink()
                record = Progress(slot.path).candidate(LEVEL, 90)
                if expected:
                    self.assertIsNotNone(record)
                    self.assertEqual(record[2], raw)
                else:
                    self.assertIsNone(record)
