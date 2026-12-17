"""Offline evidence checks. No executable, socket or graphical session required."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import wgl_checkpoint as qa


class WGLCheckpoint(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder = Path(private.name)
        self.spawn = (1, 2, 3, 4, 5, 6)
        self.ticks = range(921, 951)
        self.states = {t: self.spawn for t in self.ticks}
        self.view = self.folder/"view.log"
        self.view.write_text("VIEW 1 2 0 1 1 1 2 3 4 5 6\n")
        self.log = self.folder/"correction.log"
        self.log.write_text("".join(
            f"CORRECTION 1 {t} 1 2 5 0 0 5 0 0 4 5 6 4 5 6 4 5 6\n"
            for t in self.ticks))

    def test_save_notice_is_visible_and_not_replayed(self):
        labels = self.folder/"hud.log"
        line = "HUD %d 0 -1 0 310 51 300 32 CHECKPOINT SAVED\n"
        data = "VIEWPORT 1 1024 768\n" + "".join(line % k for k in range(6))
        labels.write_text(data)
        self.assertEqual(qa.saved_hud(self.folder, False), 6)
        with self.assertRaisesRegex(RuntimeError, "Restored checkpoint"):
            qa.saved_hud(self.folder, True)
        labels.write_text(data.replace("310 51", "999 51"))
        with self.assertRaisesRegex(RuntimeError, "Clipped"):
            qa.saved_hud(self.folder, False)
        labels.write_text("VIEWPORT 1 1024 768\n")
        self.assertEqual(qa.saved_hud(self.folder, True), 0)
        with self.assertRaisesRegex(RuntimeError, "No persistent"):
            qa.saved_hud(self.folder, False)

    def test_guest_two_local_transform(self):
        self.assertEqual(qa.actor(self.folder, 2, self.spawn, self.states),
                         (921, 0, set(self.ticks)))
        self.log.write_text(self.log.read_text().replace("4 5 6\n", "5 5 6\n", 1))
        with self.assertRaisesRegex(RuntimeError, "Actor differs"):
            qa.actor(self.folder, 2, self.spawn, self.states)

    def test_later_movement_is_reported_separately(self):
        self.states[921] = (1, 2, 3, 4, 5, 7)
        self.log.write_text(self.log.read_text().replace("4 5 6 4 5 6\n", "4 5 7 4 5 7\n", 1))
        self.assertEqual(qa.actor(self.folder, 2, self.spawn, self.states)[1], 1)

    def test_requires_both_view_targets_and_seat(self):
        with self.assertRaisesRegex(RuntimeError, "both players"):
            qa.actor(self.folder, 1, self.spawn, self.states)
        with self.assertRaisesRegex(RuntimeError, "placement differed"):
            qa.actor(self.folder, 2, (0, 2, 3, 4, 5, 6), self.states)
        self.view.write_text("VIEW 1 2 0 1 0 1 2 3 4 5 6\n")
        with self.assertRaisesRegex(RuntimeError, "both players"):
            qa.actor(self.folder, 2, self.spawn, self.states)

    def test_reject_stale_guest_actor(self):
        del self.states[921]
        with self.assertRaisesRegex(RuntimeError, "outside restored"):
            qa.actor(self.folder, 2, self.spawn, self.states)

    def test_paired_first_host_positions(self):
        path = self.folder/"world"
        valid = "STATE 921 1 2 3 1 4 5 6\n"
        path.write_text(valid)
        self.assertEqual(qa.positions(path, 920), {921: self.spawn})
        for bad in [valid + valid, valid.replace("921", "920"), valid.replace("921", "922"),
                    valid.replace("3 1 4", "3 0 4")]:
            path.write_text(bad)
            with self.assertRaises(RuntimeError):
                qa.positions(path, 920)

    def test_previous_is_not_a_primary_ack(self):
        (self.folder/"capture").mkdir()
        (self.folder/"restore").mkdir()
        (self.folder/"capture/checkpoint-state.log").write_text("CAPTURE Water_10 920 1\n")
        (self.folder/"restore/host.txt").write_text(
            "Resuming host checkpoint Water_10 920\nCheckpoint Water_10 restored previous\n")
        row = b"CP1 Water_10 920 1 2 3 4 5 6"
        with patch.object(qa, "checkpoint", return_value=(row, b"")):
            with self.assertRaisesRegex(RuntimeError, "primary acknowledgement"):
                qa.verify(self.folder)

    def test_host_opening_overwrites_successful_first_tick(self):
        states = {t: self.spawn for t in range(921,981)}
        qa.continuity(states, self.spawn, 921)
        states[922] = (5,4,3,4,5,6)
        with self.assertRaisesRegex(RuntimeError, "drift at tick 922"):
            qa.continuity(states, self.spawn, 921)

    def test_host_extra_seats_and_absent_owners(self):
        world = self.folder/"world"
        pair = "STATE 921 1 2 3 1 4 5 6\n"
        for count in (3,4):
            high = count==4
            owners = "OWNERS 921 42 13 27 " + ("35" if high else "0") + "\n"
            extra = ("EXTRA 921 12 7 8 9 10 12 10 11 12 10 12\n" if high else
                     "EXTRA 921 4 7 8 9 10 12 0 0 0 0 0\n")
            world.write_text(extra+owners+pair)
            self.assertEqual(qa.positions(world,920,count)[921], tuple(range(1,3*count+1)))
            for invalid in (owners+pair, extra+pair, extra+owners.replace("27","13")+pair,
                            extra+owners.replace("27","0")+pair):
                world.write_text(invalid)
                with self.assertRaises(RuntimeError):
                    qa.positions(world,920,count)

    def test_local_readback_for_extra_seats(self):
        for seat in (3,4):
            saved = tuple(range(1,3*seat+1))
            positions = {t:saved for t in self.ticks}
            view = f"VIEW 1 {seat} 0 1 1 1 2 3 4 5 6\nVIEW_EXTRA 1 3 7 8 9\n"
            if seat==4:
                view += "VIEW_EXTRA 1 4 10 11 12\n"
            xyz = " ".join(map(str,saved[-3:]))
            self.view.write_text(view)
            self.log.write_text("".join(
                f"CORRECTION 1 {t} 1 {seat} 5 0 0 5 0 0 {xyz} {xyz} {xyz}\n"
                for t in self.ticks))
            self.assertEqual(qa.actor(self.folder,seat,saved,positions)[1],0)
            self.view.write_text(view.split("VIEW_EXTRA")[0])
            with self.assertRaisesRegex(RuntimeError, "Missing guest extra"):
                qa.actor(self.folder,seat,saved,positions)

    def test_local_hp_requires_matching_authoritative_tick_for_all_seats(self):
        world = self.folder/"world"
        world.write_text("".join(
            f"EXTRA {t} 12 7 8 9 8 12 10 11 12 9 12\n"
            f"OWNERS {t} 23 43 29 99\nSTATE {t} 1 2 3 1 4 5 6\nWORLD {t} 6 7 0 0\n"
            for t in range(921,1121)))
        guests = [self.folder/str(i) for i in range(1,5)]
        for seat,guest in enumerate(reversed(guests),1):
            guest.mkdir()
            (guest/"apply.log").write_text("".join(
                f"APPLY {t} {seat} {5+seat} 7 0 0 0 0 0\n" for t in range(921,1121)))
        self.assertEqual(len(qa.party_hp(world,guests,921)),200)
        hp = guests[0]/"apply.log"
        hp.write_text("".join(hp.read_text().splitlines(keepends=True)[1:]))
        with self.assertRaisesRegex(RuntimeError, "199/200"):
            qa.party_hp(world,guests,921)
        (guests[0]/"apply.log").write_text("APPLY 921 4 8 7 0 0 0 0 0\n")
        with self.assertRaisesRegex(RuntimeError,"guest HP"):
            qa.party_hp(world,guests,921)

    def test_tutorial_capture_and_restart_require_native_release(self):
        from net.test_progress import world_snapshot
        capture = self.folder/"capture"
        restore = self.folder/"restore"
        capture.mkdir()
        restore.mkdir()
        (self.folder/"level.txt").write_text("Learn_10")
        row = "CP1 Learn_10 1700 1 2 3 4 5 6"
        (capture/"checkpoint.txt").write_text(row+"\n")
        (capture/"checkpoint-state.bin").write_bytes(world_snapshot("Learn_10",1700))
        (capture/"checkpoint.log").write_text("CAPTURE "+row+" TEST\n")
        (capture/"checkpoint-state.log").write_text(
            "CAPTURE Learn_10 1700 0 0 0 -1\nSAVED Learn_10 1700 OSC5 0 0 0 52 abcd\n")
        (restore/"checkpoint-state.log").write_text(
            "RESTORE Learn_10 1700 0 0 0 -1\nAPPLIED Learn_10 1700 OSC5 0 0 0 52 abcd\n")
        (restore/"checkpoint.log").write_text("RESTORE "+row+" WIPE\n")
        (restore/"host.txt").write_text(
            "Resuming host checkpoint Learn_10 1700\nCheckpoint Learn_10 restored\n")
        self.assertEqual(qa.checkpoint(self.folder,"Learn_10")[0].decode().strip(), row)
        with self.assertRaisesRegex(RuntimeError, "Missing tutorial handoff"):
            qa.verify(self.folder)

    def test_tutorial_guest_runs_past_hidden_intro(self):
        with patch.object(qa.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(qa.subprocess, "Popen") as start:
            qa.launch(self.folder/"1", 31760, {}, True, "Learn_10")
        command = start.call_args.args[0]
        self.assertEqual(command[command.index("--frames")+1], "3550")
        self.assertEqual(start.call_args.kwargs["env"]["OSO_CAPTURE_AT"], "2900")

    def test_larger_party_gets_longer_post_intro_sampling(self):
        for level in qa.CHECKPOINTS:
            pair_host, pair_guest = qa.frame_budget(level,True,2)
            for count in (3,4):
                host, guest = qa.frame_budget(level,True,count)
                self.assertGreater(host,pair_host)
                self.assertGreater(guest,pair_guest)
                self.assertGreater(guest-host,1200)

    def test_guest_options(self):
        guest = self.folder/"1"
        with patch.object(qa.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(qa.subprocess, "Popen") as start:
            qa.launch(guest, 31760, {}, True)
        self.assertIn("--gl3", start.call_args.args[0])
        env = start.call_args.kwargs["env"]
        for key in ("GL", "CORRECTION", "VIEW", "APPLY", "COMMIT"):
            self.assertEqual(env[f"OSO_{key}_LOG"], str(guest/(key.lower()+".log")))
        for key in ("FLAGS", "CELLS", "CREDIT"):
            self.assertEqual(env[f"OSO_CLIENT_{key}_LOG"], str(guest/key))
        keys = (guest/"keys").read_text()
        self.assertIn("720 722 0x04", keys)
        self.assertIn("760 762 0x0b", keys)
        self.assertNotIn("720 722 0x03", keys)
