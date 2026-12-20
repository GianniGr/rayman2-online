"""Offline gameplay evidence checks. Only disposable synthetic captures are edited."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import lake_controls as controls, lake_scene_view as view, private_live
from qa.test_lake_controls import FIRST, PORT, journals
from qa.test_lake_scene_view import bitmap, write


class PromptWindow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        cls.time, cls.frames = journals(cls.root)
        cls.manifest = dict(mode=controls.MODE, port=PORT, build="oso1"+("-"+"0"*24)*3,
                            source=view.SOURCE.name, world=view.WORLD_SHA, entry=view.ENTRY_SHA,
                            prompt_window_ms=2000)
        (cls.root/"run.json").write_text(json.dumps(cls.manifest))
        for seat, first in FIRST.items():
            guest = cls.root/str(seat)
            # Arbitrary draw count, deliberately unrelated to a frame-rate conversion.
            for name in ("hud.log", "vote.log"):
                path = guest/name
                write(path, [line for line in path.read_text().splitlines() if int(line.split()[1]) < 357])
            gl = guest/"gl.log"
            write(gl, gl.read_text().splitlines() + [
                f"CaptureHUD {first+n} {n+1}" for n in (150, 300, 490, 780)])
            (guest/f"shot-{first+490:04d}.bmp").write_bytes(bitmap(False, 490))

    def test_strict_playback_and_controls_continue_after_vote_pixels_end(self):
        with patch.object(view, "recording"), patch.object(view, "restart_timeline",
                return_value=(self.time, self.frames)):
            result = controls.verify(self.root)
        self.assertEqual(result["shared_prompt_overlap"]["ticks"], 57)
        self.assertEqual(result["shared_playback"], dict(ticks=369, first=243, last=611))
        self.assertEqual(result["shared_native_release"]["first"], 614)
        self.assertEqual(result["guest_input_control"], "observed")
        for seat, info in result["seats"].items():
            self.assertEqual(info["prompt"], [243, 356])
            self.assertEqual(info["wgl"]["locked"], [FIRST[seat]+300])
            self.assertEqual(info["wgl"]["expired"], [FIRST[seat]+490])

    def test_historical_capture_still_needs_full_draw_tail(self):
        self.assertFalse(view.run_fields(dict(self.manifest, prompt_window_ms=1999)))
        self.assertFalse(view.run_fields(dict(self.manifest, prompt_window_ms=2000.0)))
        with self.assertRaisesRegex(RuntimeError, "prompt clock"):
            view.camera(self.root/"1", 1, 1, self.time, self.frames)

    def test_damaged_late_receipts_and_restarted_prompt_fail(self):
        guest = self.root/"1"
        for name, old, new, error in (
                ("hud.log", "CANNOT SKIP", "SKIP ENTER TO VOTE 0 OF 4", "HUD"),
                ("hud.log", "HUD 350 ", "HUD 349 ", "HUD"),
                ("hud.log", "HUD 356 ", "HUD 500 2 12 30 12 12 120 18 Guest\nHUD 356 ", "nameplate"),
                ("vote.log", "PROMPT 350 ", "PROMPT 349 ", "unpaired prompt"),
                ("camera.log", "5 490 1 15 0 0 3 0", "5 490 1 15 0 15 1 1", "during scene"),
                ("apply.log", "APPLY 490 1 ", "APPLY 489 1 ", "APPLY"),
                ("CELLS", "490 0 ", "490 1 ", "CELLS"),
                ("playback.log", "5 490 1 Bast_20 493 1 102 4", "5 490 1 Bast_20 493 1 102 6", "#102 I4")):
            path = guest/name
            good = path.read_text()
            with self.subTest(name=name, old=old):
                self.assertTrue(old in good, old)
                try:
                    path.write_text(good.replace(old, new, 1))
                    with self.assertRaisesRegex(RuntimeError, error):
                        view.verify_windows(self.root, self.manifest, self.time, self.frames, view.TRIGGER)
                finally:
                    path.write_text(good)
        hud, vote = guest/"hud.log", guest/"vote.log"
        lines, prompts = hud.read_text(), vote.read_text()
        try:
            hud.write_text(lines+lines.splitlines()[-1].replace("HUD 356 ", "HUD 490 ")+"\n")
            vote.write_text(prompts+prompts.splitlines()[-1].replace("PROMPT 356 ", "PROMPT 490 ")+"\n")
            with self.assertRaisesRegex(RuntimeError, "discontinuous"):
                view.verify_windows(self.root, self.manifest, self.time, self.frames, view.TRIGGER)
        finally:
            hud.write_text(lines)
            vote.write_text(prompts)

    def test_stale_pixels_and_missing_ordinal_fail_without_playback_claim(self):
        guest = self.root/"1"
        for path, replacement, error in (
                (guest/f"shot-{FIRST[1]+490:04d}.bmp", bitmap(True, 490), "Backbuffer"),
                (guest/"gl.log", b"", "CaptureHUD")):
            good = path.read_bytes()
            try:
                path.write_bytes(replacement)
                with self.assertRaisesRegex(RuntimeError, error):
                    view.verify_windows(self.root, self.manifest, self.time, self.frames, view.TRIGGER,
                                        receipt_only=True)
            finally:
                path.write_bytes(good)


class PrivateSmoke(unittest.TestCase):
    def test_only_fresh_enter_cadence_changes(self):
        join = private_live.join_keys(PORT)
        self.assertEqual(private_live.story_keys(PORT, 1, True), join+"".join(
            f"{n} {n+4} ENTER\n" for n in range(1290, 2800, 160)))
        for seat, up in ((1, 7470), (2, 7680)):
            script = private_live.story_keys(PORT, seat, False)
            self.assertTrue(script.startswith(join))
            presses = script[len(join):].splitlines()
            self.assertEqual(presses.pop(), f"{up} {up+35} UP")
            self.assertEqual(presses, [f"{n} {n+4} ENTER" for n in range(970, 2800, 80)])

    def test_both_guests_still_need_rendered_unanimity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for seat in (1, 2):
                guest = root/str(seat)
                guest.mkdir()
                write(guest/"hud.log", ["HUD 1 0 -1 0 200 30 400 45 SKIP ENTER TO VOTE 0 OF 2",
                                        "HUD 34 0 -1 0 200 30 400 45 SKIP VOTED 2 OF 2"])
            self.assertEqual(private_live.verify_vote_hud(root)["2"]["confirmed"], 1)
            path = root/"2/hud.log"
            path.write_text(path.read_text().replace("VOTED 2", "VOTED 1"))
            with self.assertRaisesRegex(RuntimeError, "unanimous"):
                private_live.verify_vote_hud(root)
