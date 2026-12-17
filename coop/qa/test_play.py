"""Playtest logging is opt-in and separate from regression input."""
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from play import client_environment


class ClientPlaytest(unittest.TestCase):
    def test_normal_client_inherits_no_instrumentation(self):
        with patch.dict(os.environ, {"R2_REGRESS_OUT":"bad", "OSO_CAMERA_LOG":"old",
                                     "OSO_APPLY_LOG":"old", "OSO_TEST_LEVEL_NEXT":"bad"}):
            env = client_environment("Guest", False, {})
        self.assertEqual({k for k in env if k.startswith(("OSO_", "R2_REGRESS_"))}, {"OSO_PROFILE", "OSO_AIR_HUD"})
        self.assertEqual(env["OSO_AIR_HUD"], "1")

    def test_clients_have_distinct_absolute_paths_without_forcing_input(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work) / "test session"
            installs = []
            for _ in range(2):
                with patch.dict(os.environ, LOCALAPPDATA=work, OSO_DEMO_WINDOW="1"):
                    env = client_environment("Guest", True, {"OSO_SWITCHES":"checked"}, root)
                self.assertEqual(env["OSO_SWITCHES"], "checked")
                self.assertNotIn("OSO_DEMO_WINDOW", env)
                self.assertEqual(Path(env["OSO_SETTINGS"]), Path(work)/"RayTogether/Rayman2/Guest.ini")
                self.assertNotIn("R2_REGRESS_OUT", env)
                folder = Path(env["OSO_CAMERA_LOG"]).parent
                self.assertTrue(folder.is_absolute() and folder.is_dir())
                self.assertEqual(folder.parent, root.resolve())
                self.assertEqual(folder / "apply.log", Path(env["OSO_APPLY_LOG"]))
                installs.append(folder)
            self.assertNotEqual(*installs)
