import tempfile
import unittest
from pathlib import Path

if __package__:
    from .kill_counter import read_counts
else:
    from kill_counter import read_counts


class KillCounterTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.log = Path(temp.name) / "kills.log"
        self.first = b"KILL Water_10 12 33 1 4 19 2 1 1\n"
        self.second = b"KILL Water_10 31 33 2 4 19 1 2 2\n"

    def test_partial_and_replayed_rows(self):
        self.assertEqual(read_counts(self.log), {})
        self.log.write_bytes(self.first * 2 + self.second[:-1])
        self.assertEqual(read_counts(self.log), {(4, 19): 1})
        with self.log.open("ab") as out:
            out.write(b"\n" + self.first + self.second)
        self.assertEqual(read_counts(self.log), {(4, 19): 2})

    def test_replacement_and_missed_record(self):
        self.log.write_bytes(self.second + b"KILL Water_10 60 33 3 4 21 1 3 1\n")
        self.assertEqual(read_counts(self.log), {(4, 19): 2, (4, 21): 1})

    def test_conflicts_and_invalid_records(self):
        for row in [self.first.replace(b" 19 ", b" 23 "),
                    self.first.replace(b" 4 ", b" 0 "), b"KILL bad\n"]:
            self.log.write_bytes(self.first + row)
            with self.assertRaises(ValueError):
                read_counts(self.log)
