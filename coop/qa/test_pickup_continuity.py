"""Replay pickup retirement evidence without a game process or a campaign save."""
from pathlib import Path
import tempfile
import unittest

from world.pickup_continuity import contacts, verify


class PickupContinuity(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.logs = Path(private.name)
        (self.logs/"visit.trace").write_text("VISIT 1 Learn_10\n")
        (self.logs/"visit.interaction.log").write_text("LEVEL 91 5 Learn_10\n")
        (self.logs/"visit.credit.log").write_text("CONTACT Learn_10 5 35 2 2 1 0 1 -1\n")
        (self.logs/"visit.pickup.log").write_text("TAKEN_OR_DEAD Learn_10 5 35 Cage 2 0 5\n")
        (self.logs/"session.world.log").write_text("".join(
            f"OWNERS {t} 1 2 {7 if t>=95 else 0} 0\nCREDIT {t} 0 {int(t>=91)} -1\n"
            f"WORLD {t} 12 12 1 0 35,Cage,ARG_CageLums,{9 if t>=91 else 14},0,0,1,1,1\n"
            for t in range(90,110)))
        (self.logs/"a.retired.log").write_text("RETIRED Learn_10 95 3 2 35 Cage ARG_CageLums 9 10 9\n")
        (self.logs/"a.counts.log").write_text("".join(f"CREDIT {t} 0 1 -1\n" for t in range(95,110)))

    def check(self):
        return verify(self.logs,35,["a"],late=True)

    def test_idle_slot_and_native_culled_cage_retirement(self):
        proof = self.check()
        self.assertEqual(proof["contact"]["wire"],91)
        self.assertEqual(proof["guests"][3],dict(tick=95,lease=7,dormant=True,samples=15))
        self.assertEqual(contacts(self.logs)[0]["counts"],(0,1,-1))

    def test_map_exit_reuses_id_without_extending_the_removal(self):
        with (self.logs/"visit.trace").open("a") as out:
            out.write("BOUNDARY 109 EXIT Other_10 0\n")
        with (self.logs/"visit.interaction.log").open("a") as out:
            out.write("LEVEL 109 23 Learn_10\n")
        with (self.logs/"session.world.log").open("a") as out:
            out.write("CREDIT 110 0 0 -1\nWORLD 110 12 12 1 0 35,Cage,SUN_Tono_Genera,14,0,0,1,1,1\n")
        result = self.check()
        self.assertEqual(result["through"],109)
        self.assertEqual(result["next_frame"]["same_id"],[["Cage","SUN_Tono_Genera","14"]])

    def test_unrelated_objects_old_leases_and_false_awards(self):
        for name, old, new in (("session.world.log", "ARG_CageLums", "SUN_Tono_Genera"),
                               ("session.world.log", "OWNERS 91 1 2 0", "OWNERS 91 1 2 7"),
                               ("session.world.log", "OWNERS 98 1 2 7", "OWNERS 98 1 2 8"),
                               ("session.world.log", "WORLD 99 12 12 1 0", "WORLD 99 12 12 1 1"),
                               ("a.retired.log", "9 10 9", "9 10 10"),
                               ("a.retired.log", "95 3 2", "95 3 0"),
                               ("a.counts.log", "CREDIT 97 0 1 -1", "CREDIT 97 0 1 1"),
                               ("visit.credit.log", "35 2 2", "35 1 2"),
                               ("visit.pickup.log", "Cage 2 0 5", "Cage 2 0 0")):
            path = self.logs/name
            data = path.read_text()
            self.assertIn(old,data)
            path.write_text(data.replace(old,new,1))
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.check()
            path.write_text(data)
