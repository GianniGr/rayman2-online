import unittest
from unittest.mock import patch
from urllib.parse import parse_qs, urlsplit

import play


class GameReports(unittest.TestCase):
    def test_normal_setup_and_shutdown(self):
        for result in (0, 1, 2, 10, 11, -1, 0xffffffff, 0xc000013a, -1073741510):
            self.assertIsNone(play.crash_draft(result, "012345abcdef-private"))

    def test_only_public_build_and_exit_code(self):
        for code in (3, 0xc0000005, -1073741819, 0x80000003, 0xc0000409):
            url = play.crash_draft(code, "012345abcdef-private")
            parsed = urlsplit(url)
            self.assertEqual((parsed.scheme, parsed.netloc, parsed.path),
                             ("https", "github.com", "/GianniGr/rayman2-online/issues/new"))
            fields = parse_qs(parsed.query)
            self.assertEqual(fields["template"], ["crash-report.md"])
            self.assertEqual(fields["labels"], ["crash-report"])
            self.assertIn(f"0x{code & 0xffffffff:08X}", fields["title"][0])
            self.assertIn("012345abcdef", fields["body"][0])
            self.assertNotIn("private", url)
        self.assertIn("unknown", play.crash_draft(3, "C:/users/secret?x=26.0.0.1"))

    def test_windows_consent(self):
        with patch.object(play.os, "name", "nt"), patch.object(play.os, "startfile", create=True) as open_url, \
             patch("ctypes.windll", create=True) as win:
            ask = win.user32.MessageBoxW
            play.offer_game_report(0, "012345abcdef")
            play.offer_game_report(3, None)
            ask.assert_not_called()
            ask.return_value = 7
            play.offer_game_report(3, "012345abcdef")
            open_url.assert_not_called()
            ask.return_value = 6
            play.offer_game_report(3, "012345abcdef")
            open_url.assert_called_once_with(play.crash_draft(3, "012345abcdef"))
