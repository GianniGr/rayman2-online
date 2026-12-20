"""Charge-only recovery. Real checkpoint and wipe readers, no game or network."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from . import checkpoints as cp, progress, test_wipe as vectors
from .progress import Progress
from .test_generated_lums import fixture
from .test_osc8 import pair, snapshot


class ChargeReserve(unittest.TestCase):
    level = "Rhop_10"  # No local awards or fixed yellow Lum profiles.

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.slot = Progress(self.root / "visit.osc")
        self.checks = cp.Checkpoints(self.root, self.level)

    def save(self, tick, keys, *, level=None):
        level = level or self.level
        state = snapshot((), keys, tick=tick, level=level)
        self.checks.capture.write_bytes(pair(tick, level))
        self.checks.state.write_bytes(state)
        self.assertEqual(self.slot.save(self.root, level), tick)
        return state

    def test_spend_refill_and_last_copy(self):
        self.save(10, {962, 963})
        for tick, keys in ((20, {962}), (30, {963}), (40, set()), (50, {962, 963})):
            with self.subTest(tick=tick):
                state = self.save(tick, keys)
                self.slot.path.write_bytes(b"torn")
                cold = Progress(self.slot.path)
                label, record = cold.choice(self.level, tick)
                self.assertEqual((label, record[0]), ("earned", tick))
                self.assertEqual(record[2], state)
                self.assertEqual(cold.candidate(self.level, tick-1)[0], tick-10)
                self.assertEqual(cold.candidate(self.level, tick, {record[3][:32]})[0], tick-10)
        self.slot.backup.unlink()
        remaining = Progress(self.slot.path).candidate(self.level, 50)
        self.assertIsNotNone(remaining)
        self.assertEqual(remaining[2], state)
        other = Progress(self.root / "other.osc")
        other.earned.write_bytes(self.slot.earned.read_bytes())
        self.assertIsNone(other.candidate(self.level, 50))
        self.slot.earned.write_bytes(self.slot.earned.read_bytes()[:-1])
        self.assertIsNone(Progress(self.slot.path).candidate(self.level, 50))

    def test_no_source_same_mask_bad_or_rejected_source(self):
        self.save(10, {962, 963})
        self.save(20, {962, 963, 964})
        self.assertFalse(self.slot.earned.exists())
        self.slot.rejected.add(self.slot.path.read_bytes()[:32])
        self.slot.backup.write_bytes(b"torn")
        self.save(30, set())
        self.assertFalse(self.slot.earned.exists())
        self.checks.capture.write_bytes(pair(40, self.level))
        self.checks.state.write_bytes(snapshot((), {962}, tick=40, level=self.level)[:-1])
        self.assertIsNone(self.slot.save(self.root, self.level))
        self.assertFalse(self.slot.earned.exists())

    def test_unmarked_ordinary_checkpoint_is_not_an_earned_fallback(self):
        self.save(10, set())
        self.slot.earned.write_bytes(self.slot._seal(self.slot.earned, self.slot.path.read_bytes()))
        self.slot.path.unlink()
        self.assertIsNone(self.slot.candidate(self.level, 10))

    def interrupt_reserve(self):
        self.save(10, {962, 963})
        replace = progress._replace
        def locked(path, raw):
            if path == self.slot.earned:
                raise PermissionError("sharing violation")
            return replace(path, raw)
        with patch.object(progress, "_replace", locked), self.assertRaises(PermissionError):
            self.save(20, {963})
        self.assertEqual(self.slot.choice(self.level, 20)[1][0], 20)
        self.assertFalse(self.slot.earned.exists())
        self.slot = Progress(self.slot.path)
        return self.checks.state.read_bytes()

    def test_retry_after_primary_only_publication(self):
        spent = self.interrupt_reserve()
        backup = self.slot.backup.read_bytes()
        self.assertEqual(self.slot.save(self.root, self.level), 20)
        self.assertEqual(self.slot.backup.read_bytes(), backup)
        with patch.object(progress, "_replace", side_effect=AssertionError("repeated write")):
            self.assertEqual(self.slot.save(self.root, self.level), 20)
        self.slot.path.write_bytes(b"torn")
        self.assertEqual(Progress(self.slot.path).candidate(self.level, 20)[2], spent)

    def test_retry_before_unchanged_rotation_preserves_actual_change(self):
        spent = self.interrupt_reserve()
        self.save(30, {963, 964})
        self.slot.path.unlink()
        self.slot.backup.unlink()
        self.assertEqual(Progress(self.slot.path).candidate(self.level, 30)[2], spent)

    def test_rejected_backup_cannot_authorize_repair(self):
        self.interrupt_reserve()
        self.slot.rejected.add(self.slot.backup.read_bytes()[:32])
        self.assertEqual(self.slot.save(self.root, self.level), 20)
        self.assertFalse(self.slot.earned.exists())

    def test_retry_cannot_overwrite_a_later_change(self):
        self.interrupt_reserve()
        empty = self.save(30, set())
        self.slot.path.unlink()
        self.assertEqual(Progress(self.slot.path).candidate(self.level, 30)[2], empty)

    def test_permanent_award_supersedes_charge_only_fallback(self):
        level = "Learn_10"
        self.save(10, {962, 963}, level=level)
        self.save(20, set(), level=level)
        self.slot.path.unlink()
        self.slot.backup.unlink()
        self.assertIsNotNone(self.slot.candidate(level, 20))
        protected = self.save(30, {840}, level=level)
        self.slot.path.unlink()
        self.assertEqual(Progress(self.slot.path).candidate(level, 30)[2], protected)

    def test_unregistered_source_cannot_establish_a_change(self):
        self.checks.capture.write_bytes(pair(10, self.level))
        self.checks.state.write_bytes(fixture(b"OSC5", level=self.level, tick=10, cells=0))
        self.assertEqual(self.slot.save(self.root, self.level), 10)
        self.save(20, {962, 963})
        self.assertFalse(self.slot.earned.exists())

    def test_rejected_permanent_reserve_survives_charge_only_branch(self):
        level = "Learn_10"
        self.save(10, {962, 963}, level=level)
        protected = self.save(20, {840, 962}, level=level)
        saved = self.slot.earned.read_bytes()
        self.slot.rejected.add(self.slot.path.read_bytes()[:32])
        self.save(30, set(), level=level)
        self.assertEqual(self.slot.earned.read_bytes(), saved)
        self.assertEqual(Progress(self.slot.path).candidate(level, 30)[2], protected)


class ChargeWipe(unittest.TestCase):
    def setUp(self):
        self.session = vectors.Session()
        self.addCleanup(self.session.doCleanups)
        self.session.setUp()

    def torn(self, *, first=False):
        s = self.session
        if not first:
            s.capture(vectors.snapshot(175, bits=6))
            self.assertEqual(s.slot.save(s.work, vectors.LEVEL), 175)
        latest = vectors.snapshot(200, bits=2)
        s.capture(latest)
        self.assertEqual(s.slot.save(s.work, vectors.LEVEL), 200)
        s.slot.path.write_bytes(b"torn")
        s.checks.state.unlink()
        s.sup.proof.write_bytes(vectors.evidence(s.run, latest, start=2, steps=(4, 0)))
        return latest

    def test_cold_first_change_requires_new_listener_and_exact_state(self):
        s = self.session
        for epoch, writer, bits in ((2, 3, 0), (vectors.EPOCH, vectors.EPOCH, 0), (2, 2, 6)):
            s.slot.cold_epoch = epoch
            s.capture(vectors.snapshot(55, bits=bits, block=vectors.LIVE._replace(epoch=writer)))
            self.assertEqual(s.slot.save(s.work, vectors.LEVEL), 55)
            self.assertFalse(s.slot.earned.exists())
            s.slot.path.unlink()

    def test_cold_first_change_retry_uses_listener_not_entry_clock(self):
        s = self.session
        s.slot.cold_epoch = 2
        block = vectors.LIVE._replace(epoch=2)
        spent = vectors.snapshot(55, bits=0, block=block)
        s.capture(spent)
        replace = progress._replace
        def busy(path, data):
            if path == s.slot.earned:
                raise PermissionError("busy reserve")
            return replace(path, data)
        with patch.object(progress, "_replace", busy), self.assertRaises(PermissionError):
            s.slot.save(s.work, vectors.LEVEL)
        s.capture(vectors.snapshot(82, bits=0, block=block))
        self.assertEqual(s.slot.save(s.work, vectors.LEVEL), 82)
        s.slot.path.unlink()
        s.slot.backup.unlink()
        self.assertEqual(Progress.for_campaign(s.profile, 2).candidate(vectors.LEVEL, 82)[1:3], spent)

    def test_verified_entry_to_first_spend(self):
        s = self.session
        latest = self.torn(first=True)
        self.assertEqual(s.slot.choice(vectors.LEVEL, 200)[0], "earned")
        self.assertEqual(s.slot.candidate(vectors.LEVEL, 200)[2], latest[1])

    def test_entry_not_earlier_or_not_bound_does_not_authorize_a_reserve(self):
        s = self.session
        s.capture(vectors.snapshot(120, bits=0))
        self.assertEqual(s.slot.save(s.work, vectors.LEVEL), 120)
        self.assertFalse(s.slot.earned.exists())
        loose = Progress(s.root / "loose.osc")
        s.capture(vectors.snapshot(200, bits=0))
        self.assertEqual(loose.save(s.work, vectors.LEVEL), 200)
        self.assertFalse(loose.earned.exists())

    def test_proof_bound_to_exact_newer_charge_only_pair(self):
        s = self.session
        latest = self.torn()
        before = s.durable()
        ticket = bytes.fromhex(s.restart()["OSO_WIPE_DELTA"])
        self.assertEqual(ticket[56:88], s.checks.pending)
        self.assertEqual(ticket[90:94], bytes((2, 2, 4, 0)))
        self.assertEqual((s.checks.restore.read_bytes(), s.checks.state.read_bytes()), latest)
        self.assertFalse(s.checks.previous.exists())
        self.assertEqual(s.durable(), before)

    def test_backup_proof_cannot_authorize_new_generation(self):
        s = self.session
        self.torn()
        s.sup.proof.write_bytes(vectors.evidence(s.run, vectors.snapshot(175)))
        with self.assertRaisesRegex(ValueError, "generation"):
            s.restart()
        self.assertIsNone(s.sup.pending)
