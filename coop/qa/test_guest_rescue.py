import tempfile
import unittest
from pathlib import Path

from qa.guest_rescue import progression, verify


class GuestRescue(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder = Path(private.name)
        logs = self.folder / "logs"
        logs.mkdir()
        self.world = logs / "session.world.log"
        self.guest = self.folder / "1"
        self.guest.mkdir()
        wire, flags, cells = [], [], []
        for t in range(10, 26):
            array = [0] * 45
            array[26] = 128
            f = f"FLAGS {t} 0 0 0 1 0 0 0\n"
            c = f"CELLS {t} " + " ".join(map(str, array)) + "\n"
            wire.extend([f"STATE {t} 0 0 0 1 0 0 0\n",
                         f"OWNERS {t} 1 2 {7 if t >= 12 else 0} 0\n",
                         f"WORLD {t} 12 12 1 0 78,Cage,ARG_CageLums,11,0,0,1,1,1\n", f, c])
            if t >= 12:
                flags.append(f)
                cells.append(c)
        self.world.write_text("".join(wire))
        (self.guest / "FLAGS").write_text("".join(flags))
        (self.guest / "CELLS").write_text("".join(cells))
        (self.guest / "commit.log").write_text("COMMIT 12 3 Learn_10 0\n")

    def test_readback_does_not_infer_retirement(self):
        result = verify(self.folder, late=True)
        self.assertEqual(result["guests"][3]["retirements"], [])
        with self.assertRaises(ValueError):
            verify(self.folder, visual=True)
        with self.assertRaises(ValueError):
            verify(self.folder, actor=64)

    def test_owned_recovery_and_world_retirement(self):
        owned = self.guest / "owned.log"
        owned.write_text("OWNED_GUEST Learn_10 14 3 1 78 840 1 10 11\n")
        guest = verify(self.folder, visual=True, late=True)["guests"][3]
        self.assertTrue(guest["retirements"][0]["dormant"])
        owned.write_text("")
        (self.guest / "retired.log").write_text("RETIRED Learn_10 15 3 1 78 Cage ARG_CageLums 11 14 11\n")
        guest = verify(self.folder, visual=True)["guests"][3]
        self.assertFalse(guest["retirements"][0]["dormant"])

    def test_flat_recording(self):
        for filename, suffix in (("commit.log", "commit.log"), ("FLAGS", "flags.log"), ("CELLS", "cells.log")):
            (self.folder / ("peer." + suffix)).write_bytes((self.guest / filename).read_bytes())
        self.assertEqual(verify(self.folder, ["peer"])["guests"][3]["samples"], 14)

    def test_restored_grille_requires_live_guest_and_same_host_pose(self):
        for path in (self.world,self.guest/"CELLS"):
            lines=[]
            for line in path.read_text().splitlines():
                row=line.split()
                if row[0]=="CELLS":
                    row[38]=str(1<<21)
                    row[45]=str(1<<22)
                if row[0]=="WORLD":
                    row[6]="77,Cage,SUN_Grille_Cage,46,0,0,-13.4362,291.354,-10.824"
                lines.append(" ".join(row))
            path.write_text("\n".join(lines)+"\n")
        puzzle=self.guest/"puzzle.log"
        lines=[f"GRILLE Learn_10 {t} 3 1 77 14 -13.4362 291.354 -10.824\n" for t in range(12,26)]
        puzzle.write_text("".join(lines))
        proof=verify(self.folder,actor=81,grille=True,late=True)
        self.assertEqual(proof["guests"][3]["grille"]["samples"],14)
        for alt in (lines[:9],lines*0,[s.replace("-13.4362","-23.5") for s in lines],
                    [s.replace(" 3 1 77"," 4 1 77") for s in lines],
                    [lines[0].replace(" 3 1 77"," 3 4 77")]+lines[1:]):
            puzzle.write_text("".join(alt))
            with self.assertRaises(ValueError):
                verify(self.folder,actor=81,grille=True)

    def test_three_distinct_owned_objects_in_one_visit(self):
        for path in (self.world,self.guest/"CELLS"):
            lines=[]
            for line in path.read_text().splitlines():
                row=line.split()
                if row[0]=="CELLS":
                    row[28]="384"
                    row[45]=str(1<<22)
                lines.append(" ".join(row))
            path.write_text("\n".join(lines)+"\n")
        (self.guest/"owned.log").write_text("".join(
            f"OWNED_GUEST Learn_10 14 3 1 {actor} {key} 1 10 11\n"
            for actor,key in ((78,840),(81,1399),(64,841))))
        self.assertEqual([x["key"] for x in progression(self.folder,visual=True)],[840,1399,841])
        (self.guest/"owned.log").write_text("OWNED_GUEST Learn_10 14 3 1 78 840 1 10 11\n")
        with self.assertRaises(ValueError):
            progression(self.folder,visual=True)

    def test_wrong_lease_key_epoch_or_unrelated_world(self):
        owned = self.guest / "owned.log"
        owned.write_text("OWNED_GUEST Learn_10 14 3 1 78 840 1 10 11\n")
        for path, old, new in ((self.world, "OWNERS 15 1 2 7", "OWNERS 15 1 2 8"),
                               (self.guest / "CELLS", "128", "256"),
                               (self.guest / "FLAGS", "0 1 0", "0 2 0"),
                               (owned, "840", "841"), (owned, "3 1 78", "3 0 78"),
                               (owned, "10 11", "10 14"), (owned, "14 3", "14 2")):
            with self.subTest(old=old):
                original = path.read_text()
                path.write_text(original.replace(old, new))
                with self.assertRaises(ValueError):
                    verify(self.folder, visual=True, late=True)
                path.write_text(original)
