import re
import tempfile
import unittest
from pathlib import Path

if __package__:
    from .hub_pad_probe import COLUMNS, SOURCE, START, TRACE, inject, prepare
else:
    from hub_pad_probe import COLUMNS, SOURCE, START, TRACE, inject, prepare


@unittest.skipUnless(SOURCE.exists(), "needs the generated host source")
class PadProbe(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.target = Path(scratch.name) / "Procedur.c"
        self.original = SOURCE.read_bytes()

    def test_only_observes_existing_polls(self):
        self.target.write_bytes(self.original)
        prepare(self.target)
        result = self.target.read_bytes()
        for token in (b"IPT_fn_bIsValidated(", b"oso_control_heading(", b"oso_record_axis("):
            self.assertEqual(self.original.count(token), result.count(token))
        for bit in (1, 2, 4, 8):
            self.assertEqual(result.count(b"qa_validated |= %du;" % bit), 1)
        self.assertEqual(len(re.findall(r"%[\d.l]*[gud]", TRACE)), len(COLUMNS.split()) - 1)
        self.assertEqual(SOURCE.read_bytes(), self.original)
        with self.assertRaises(ValueError):
            prepare(self.target)
        self.assertEqual(self.target.read_bytes(), result)

    def test_reject_drift_without_writing(self):
        for edited in (self.original.replace(START.rstrip(), b"other_reader"),
                       self.original.replace(b"iMovementPlane == 0", b"iMovementPlane == 1")):
            with self.assertRaises(ValueError):
                inject(edited)
            self.target.write_bytes(edited)
            with self.assertRaises(ValueError):
                prepare(self.target)
            self.assertEqual(self.target.read_bytes(), edited)

    def test_reject_shared_source_and_wrong_name(self):
        with self.assertRaisesRegex(ValueError, "disposable"):
            prepare(SOURCE)
        with self.assertRaisesRegex(ValueError, "disposable"):
            prepare(self.target.with_name("Other.c"))
