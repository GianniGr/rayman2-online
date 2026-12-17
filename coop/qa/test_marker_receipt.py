"""Synthetic proof of marker identity and movement, including a sparse party."""
from pathlib import Path
import tempfile
import unittest

from net.test_progress import world_snapshot
from qa.marker_receipt import verify


class MarkerReceipt(unittest.TestCase):
    def setUp(self):
        work=tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder=Path(work.name)
        row="CP2 Learn_10 100 100 10 5 102.5 10 5 102.5 10 5 101.4 10 5"
        (self.folder/"checkpoint.txt").write_text(row+"\n")
        (self.folder/"checkpoint-state.bin").write_bytes(world_snapshot("Learn_10",100))
        self.events=self.folder/"checkpoint.log"
        self.events.write_text("RESTORE CP1 Learn_10 90 0 10 5 0 10 5 WIPE\nCAPTURE "+row+" OVERLAP\n")
        self.life=self.folder/"life.log"
        self.life.write_text("MARKER_SAVE Learn_10 100 65 4 9 1 100 10 5 102.5 10 5\n")
        self.world=self.folder/"world.txt"
        with self.world.open("w") as stream:
            for t,x in enumerate((102.5,102.2,101.8,101.4),97):
                stream.write(f"LIFE {t} 0 0\nACTIVE {t} 9\nOWNERS {t} 11 0 0 12\n"
                             f"STATE {t} 100 10 5 0 0 0 0\n"
                             f"EXTRA {t} 8 0 0 0 0 0 {x} 10 5 12 30\n"
                             f"WORLD {t} 12 -1 1 0 65,GenCheckpoint,CHR_CheckP,14,0,0,100,10,5\n")

    def test_rotated_world_must_belong_to_one_visit(self):
        self.world.rename(self.folder/"session-first.world.log")
        self.assertEqual(verify(self.folder)["trigger"]["seat"],4)
        (self.folder/"session-other.world.log").touch()
        with self.assertRaisesRegex(RuntimeError,"single recorded host"):
            verify(self.folder)

    def test_arriving_fourth_player(self):
        result=verify(self.folder,rearmed=True)
        self.assertEqual(result["trigger"],dict(actor=65,seat=4,after_restore=True))
        self.assertEqual(result["mask"],9)
        self.assertTrue(result["registered_world"])

    def test_historical_contact_alone_cannot_show_first_visitor(self):
        self.life.unlink()
        self.assertIsNone(verify(self.folder)["trigger"])
        with self.assertRaisesRegex(RuntimeError,"rearmed"):
            verify(self.folder,rearmed=True)

    def test_wrong_owner_old_area_and_bad_evidence(self):
        for path,prior,new in (
                (self.events," 90 0 10"," 90 100 10"),
                (self.events,"OVERLAP","TEST"),
                (self.life,"65 4 9","65 1 9"),
                (self.life,"65 4 9","65 4 13"),
                (self.life,"65 4 9","66 4 9"),
                (self.life,"102.5","101.4"),
                (self.world,"OWNERS 98 11 0 0 12","OWNERS 98 11 0 0 99"),
                (self.world,"101.8","106.8"),
                (self.world,"LIFE 100 0","LIFE 100 8"),
                (self.world,"CHR_CheckP","Other")):
            with self.subTest(prior=prior,new=new):
                text=path.read_text()
                path.write_text(text.replace(prior,new))
                with self.assertRaises(RuntimeError):
                    verify(self.folder,rearmed=True)
                path.write_text(text)
