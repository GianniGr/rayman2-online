"""The refactor report is advisory. Never apply supplied patches."""
import unittest
from pathlib import Path
import tempfile
from qa.rebase_check import compare, diff_regions, probe, regions


class NativeDiff(unittest.TestCase):
    def test_base_lines_insert_delete_and_context(self):
        base = b"one\ntwo\nthree\nfour\nfive\nsix\n"
        spans = regions(base, base.replace(b"two", b"2"))
        self.assertEqual(spans, [(2, 2)])
        edits = diff_regions("diff --git a/a b/a\n--- a/a\n+++ b/a\n"
                             "@@ -1,6 +1,6 @@\n one\n two\n three\n four\n-five\n+new\n six\n")
        self.assertEqual(compare("a", spans, edits), "same file")
        self.assertEqual(compare("a", [(5, 5)], edits), "overlap")
        self.assertEqual(compare("b", spans, edits), "untouched")
        edits = diff_regions("diff --git a/a b/a\n@@ -1,0 +2 @@\n+added\n")
        self.assertEqual(compare("a", spans, edits), "overlap")
        self.assertEqual(compare("a", [(3,4)], edits), "same file")
        self.assertEqual(regions(base, b"start\n"+base), [(0,1)])

    def test_move_removal_and_unparseable_paths(self):
        edits=diff_regions("diff --git a/old file.c b/new file.c\nrename from old file.c\n"
                           "rename to new file.c\ndiff --git a/del.c b/del.c\ndeleted file mode 100644\n")
        self.assertEqual(compare("old file.c", [], edits), "moved to new file.c")
        self.assertEqual(compare("del.c", [], edits), "removed")
        for text in ("", "diff --git old new\n", "diff --git \"a/a\" \"b/a\"\n"):
            with self.assertRaises(ValueError):
                diff_regions(text)

    def test_missing_source_is_reported_without_writes(self):
        with tempfile.TemporaryDirectory() as work:
            folder=Path(work)
            self.assertTrue(probe(folder, {"CMakeLists.txt"}, "host").startswith("missing "))
            self.assertFalse(list(folder.iterdir()))
