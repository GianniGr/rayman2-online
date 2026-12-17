from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from combat.hit_sources import audit


REBOUND = "REBOUND 7436 20 3 9 107 101 7410 7411 7435 19 60 58"


class HitSources(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.write("combat", "COMBAT GLob_30 12 16 araignee 1 1 0 1 1 3")
        self.write("visit.impact", "IMPACT GLob_30 12 16 11 15 OPERAND 10 3 1")
        self.source = "SOURCE GLob_30 12 16 11 15 3 9 1 10 1 0"

    def write(self, name, line):
        (self.root / (name + ".log")).write_bytes((line + "\n").encode())

    def test_legacy_kill_does_not_establish_direct_scalar_path(self):
        self.write("visit.kill", "KILL GLob_30 12 16 1 3 9 1 1 1")
        hit, = audit(self.root)
        self.assertEqual((hit["source"], hit["kill"]), ("unknown", "direct"))
        self.write("source", self.source)
        hit, = audit(self.root)
        self.assertEqual((hit["source"], hit["kill"]), ("direct", "direct"))

    def test_nonlethal_generated(self):
        self.write("combat", "COMBAT GLob_30 12 16 araignee 1 2 1 1 0 3")
        self.write("source", "SOURCE GLob_30 12 16 11 15 3 9 2 10 2 1")
        hit, = audit(self.root)
        self.assertEqual((hit["source"], hit["kill"]), ("generated", None))

    def test_return_is_not_a_scalar_source(self):
        self.write("combat", "COMBAT GLob_30 12 16 araignee 1 1 0 1 1 3\n"
                   "COMBAT Rhop_10 7436 20 Rhop 1 60 58 2 0 3")
        self.write("source", self.source + "\nSOURCE Rhop_10 7436 20 16 19 3 9 2 100 60 58")
        self.write("rhop.impact", "IMPACT Rhop_10 7435 20 16 19 WRITE 100 0 1\n"
                   "IMPACT Rhop_10 7436 20 16 19 READ 100 0 1\n" + REBOUND)
        hit, = audit(self.root)
        self.assertEqual((hit["map"], hit["source"]), ("GLob_30", "direct"))
        # A conflicting operand, even in a different rotation, cannot
        # turn the shell's self-subtraction into a verified scalar hit.
        self.write("other.impact", "IMPACT Rhop_10 7436 20 16 19 OPERAND 100 3 1")
        self.assertEqual(list(audit(self.root)), [hit])

    def test_rebound_is_validated_only_in_impact_streams(self):
        for field, value in ((1, "7437"), (2, "21"), (3, "0"), (3, "5"), (4, "0"),
                             (4, str(2**64)), (5, "101"), (6, "-1"), (7, "7409"),
                             (8, "7435"), (9, "7437"), (10, "15"), (11, "61"), (12, "058")):
            row = REBOUND.split()
            row[field] = value
            self.write("rhop.impact", " ".join(row))
            with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                list(audit(self.root))
        for raw in (REBOUND, REBOUND + "\r\n", REBOUND + " 1\n", REBOUND.rsplit(" ", 1)[0] + "\n"):
            (self.root / "rhop.impact.log").write_bytes(raw.encode())
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                list(audit(self.root))
        self.write("rhop.impact", REBOUND)
        self.write("source", REBOUND)
        with self.assertRaises(ValueError):
            list(audit(self.root))

    def test_ambiguous_or_mismatched(self):
        for field in range(4, 12):
            row = self.source.split()
            row[field] = "0" if int(row[field]) else "1"
            self.write("source", " ".join(row))
            self.assertFalse(list(audit(self.root)))
        self.write("source", self.source + "\n" + self.source)
        self.assertFalse(list(audit(self.root)))
        self.write("source", self.source)
        self.write("visit.kill", "KILL GLob_30 12 16 1 3 10 1 1 1")
        self.assertFalse(list(audit(self.root)))

    def test_rejected_operands_and_other_visits(self):
        self.write("source", self.source)
        self.write("visit.impact", "IMPACT GLob_30 12 16 11 15 OPERAND 10 3 0")
        self.assertFalse(list(audit(self.root)))
        self.write("visit.impact", "IMPACT GLob_30 12 16 11 15 OPERAND 10 3 1")
        self.write("second.impact", "IMPACT GLob_30 12 16 11 15 OPERAND 10 3 1")
        self.assertFalse(list(audit(self.root)))
