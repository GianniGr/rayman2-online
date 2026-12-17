"""Verify the comparison used after a local pair of native builds."""
from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
import unittest
from unittest.mock import patch

from qa import peer_check


class CompareBuilds(unittest.TestCase):
    def compare(self, *values):
        output = StringIO()
        with patch.object(peer_check, "fingerprint", side_effect=values) as identify, \
                redirect_stdout(output), redirect_stderr(output):
            status = peer_check.main(["local"])
        self.assertEqual(["host", "guest"], [c.args[0] for c in identify.call_args_list])
        return status, output.getvalue()

    def test_matched_pair(self):
        code = "oso1" + ("-" + "0"*24)*3
        self.assertEqual(self.compare(code, code)[0], 0)

    def test_each_component_must_match(self):
        parts = ["0"*24]*3
        for i, label in enumerate(peer_check.GROUPS):
            changed = parts.copy()
            changed[i] = "1"*24
            status, text = self.compare("oso1-" + "-".join(parts), "oso1-" + "-".join(changed))
            self.assertEqual(status, 1)
            self.assertIn("Different " + label, text)

    def test_stale_guest_is_not_a_pass(self):
        status, text = self.compare("oso1" + ("-" + "0"*24)*3, peer_check.CheckError("Stale guest"))
        self.assertEqual(status, 2)
        self.assertIn("Stale guest", text)
