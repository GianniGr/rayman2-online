"""Replay the Rhop launcher with simulated host and guest processes only."""
from pathlib import Path
import os
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

if __package__:
    from .playtest_report import report
else:
    from playtest_report import report


class RhopLogs(unittest.TestCase):
    def launch(self, *args, missing=None):
        # The launcher starts work at module scope. Isolate its project root,
        # input files and evidence in a disposable tree before executing it.
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root / "qa").mkdir()
        (root / "menu").mkdir()
        (root / "menu/join.txt").write_text("120 125 ENTER\n# Type")
        script = root / "qa/campaign_live.py"
        script.write_bytes(Path(__file__).with_name(script.name).read_bytes())
        guests = []
        flags, enemies = Mock(), Mock()
        flags.check_flags.return_value = {}
        enemies.check_enemy_sync.return_value = {"status": "matched"}
        enemies.require_boss.return_value = {}

        def simulate(command, *, env, **kwargs):
            if command[2] == "net/host.py":
                self.assertNotIn("OSO_CAMERA_LOG", env)
                self.assertNotIn("OSO_APPLY_LOG", env)
                save = Path(command[command.index("--campaign") + 1])
                save.write_text('{"revision": 1, "level": "Rhop_10"}')
                logs = Path(command[command.index("--trace-dir") + 1])
                (logs / "session.world.log").write_text("STATE 7 1 2 3 1 4 5 6\nWORLD 7 11 12 0 0\n")
                host = Mock(stdout=["READY 12345"], returncode=0)
                host.communicate.return_value = ("", None)
                return host
            self.assertEqual(command[2], "runtime.py")
            keys = Path(command[command.index("--input") + 1])
            guests.append((env, keys.read_bytes()))
            Path(env["OSO_MENU_TRACE"]).touch()
            Path(command[5]).write_text(" mode=9 lvl=Rhop_10 \n" * 21)
            # Guest 1 wins seat 2. File naming must not assume join order.
            seat = 3 - len(guests)
            for name, row in (("OSO_CAMERA_LOG", f"CAMERA 1 7 {seat} 3 0 3 1 {seat}"),
                              ("OSO_APPLY_LOG", f"APPLY 7 {seat} {10+seat} {13-seat} 0 0 0 0 0")):
                if name in env and (len(guests), name) != missing:
                    Path(env[name]).write_text(row + "\n")
            job = Mock()
            job.wait.return_value = job.poll.return_value = 0
            return job

        with patch.dict(sys.modules, flag_sync=flags, enemy_sync=enemies), \
                patch.object(sys, "argv", [str(script), *args]), \
                patch.object(tempfile, "tempdir", str(root)), \
                patch.dict(os.environ, OSO_CAMERA_LOG="inherited", OSO_APPLY_LOG="inherited"), \
                patch("os.chdir"), patch("builtins.print"), \
                patch.object(subprocess, "Popen", side_effect=simulate), \
                patch.object(subprocess, "run", return_value=Mock(stdout=b"{}")) as compile_events:
            campaign = runpy.run_path(str(script))
        logs = campaign["evidence"] / "1"
        world = logs / "session.world.log"
        enemies.check_enemy_sync.assert_called_once_with(world, [logs / f"client-{i}.enemy.log" for i in (1, 2)])
        enemies.require_boss.assert_called_once_with({"status": "matched"}, 2, "Rhop_10")
        self.assertEqual([call.kwargs.get("channel", b"FLAGS") for call in flags.check_flags.call_args_list],
                         [b"FLAGS", b"CELLS"])
        compile_events.assert_called_once()
        self.assertEqual(len(guests), 2)
        return logs, guests

    def test_guest_paths_preserve_movie_inputs_and_existing_checks(self):
        default, regular = self.launch("--rhop")
        logs, traced = self.launch("--rhop", "--rhop-logs")
        self.assertFalse(list(default.glob("guest-*")))
        for i, ((before, old_keys), (after, new_keys)) in enumerate(zip(regular, traced), 1):
            self.assertEqual(new_keys, old_keys)
            self.assertTrue(new_keys.rstrip().endswith(b"850 855 ENTER"))
            self.assertEqual(after.keys() - before.keys(), {"OSO_CAMERA_LOG", "OSO_APPLY_LOG"})
            self.assertEqual(after["OSO_BOSS_APPLY_LOG"], str(logs / f"client-{i}.boss.log"))
            self.assertEqual(after["OSO_CAMERA_LOG"], str(logs / f"guest-{i}/camera.log"))
            self.assertEqual(after["OSO_APPLY_LOG"], str(logs / f"guest-{i}/apply.log"))
            observed = report(logs / f"guest-{i}", logs / "session.world.log")
            self.assertEqual(observed["camera_epochs"][0]["seat"], 3 - i)
            self.assertEqual(observed["apply_runs"][0]["local_hp"]["different_rows"], 0)

    def test_missing_second_guest_trace_fails_the_opt_in_run(self):
        with self.assertRaisesRegex(RuntimeError, r"guest-2.*apply\.log"):
            self.launch("--rhop", "--rhop-logs", missing=(2, "OSO_APPLY_LOG"))

    def test_rejects_unrelated_route(self):
        with self.assertRaisesRegex(SystemExit, "--rhop-logs requires --rhop"):
            self.launch("--boss", "--rhop-logs")


if __name__ == "__main__":
    unittest.main()
