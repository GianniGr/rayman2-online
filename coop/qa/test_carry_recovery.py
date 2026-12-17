"""Offline P2 reservation and replacement across a native barrel reset."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from qa.puzzle_capture import capture
from world.puzzle_replay import verify_recovery


class CarryRecovery(unittest.TestCase):
    def replay(self, mode="RESUME", owner=2, *, stale=None, contact=95, decision=2):
        with TemporaryDirectory() as work:
            root = Path(work)
            logs = root/"capture"
            logs.mkdir()
            stub = root/"fixture"
            stub.write_bytes(b"offline fixture")
            with capture(logs, "carry-"+mode.lower(), exe=stub):
                (logs/"connection.log").write_text(f"{mode} 2 38\n")
                (logs/"host.puzzle").write_text("PUZZLE Cask_30 40 23 ABANDON 2 40\n")
                (logs/"dispenser.log").write_text("RESET Cask_30 48 23 4\n"
                                                  f"RETAKE Cask_30 115 23 {decision}\n")
                (logs/"host.trace").write_text("VISIT 1 Cask_30\n" + "".join(
                    f"EDGE {t} Cask_30 23 15 20 {edge}\n" for t,edge in (
                        (48,"1 2 5"), (48,"0 4 7"), (56,"0 7 5"), (88,"0 5 6"),
                        (90,"1 5 6"), (115,"0 6 4"), (115,"1 6 2"), (152,"0 4 2"), (152,"1 2 1"))))
                (logs/"host.trace.ai").write_text(
                    f"Cask_30 {contact} 23 1 eCond_CollidePersoZDENoWithPersoZDENo 1\n" +
                    "".join(f"Cask_30 {t} 23 1 eProc_SetPersoAtModulePosition -1\n"
                            for t in range(115,151)) +
                    "Cask_30 151 23 1 eCond_HitByCollider 1\n"
                    "Cask_30 151 23 1 eFunc_GetColliderVector -1\nCask_30 151 23 1 eProc_ImposeSpeed -1\n")
                (logs/"host.movement.log").write_text(f"MOVE1 130 2 {owner} Cask_30 32 255 32\n")
                (logs/"host.interaction.log").write_text(
                    "".join(f"LEVEL {t} {t} Cask_30\n" for t in range(1,164)))
                with (logs/"host.world.log").open("w") as out:
                    for t in range(1,164):
                        seat = 2 if t<40 else 0 if t<85 else owner
                        held = t<40 or t==stale or 115<=t<151
                        out.write(f"OWNERS {t} 1 {seat} 0 0\nLIFE {t} 0 0\n"
                                  f"STATE {t} 0 0 0 {int(bool(seat))} 0 0 0\n"
                                  f"KEYS {t} 0 {32 if t==130 else 0} 0 0\n"
                                  f"WORLD {t} 12 12 1 0 23,tonneau_boum,BNT_TonneauFuse,"
                                  f"{40 if 40<=t<48 else 46},0,0,{max(0,t-151)},0,1,{32 if held else 128}\n")
            return verify_recovery(logs)

    def test_reserved_and_replaced(self):
        for mode, owner in (("RESUME",2), ("LEAVE",7)):
            with self.subTest(mode=mode):
                proof = self.replay(mode,owner)
                self.assertEqual(proof["new_lease"],owner)
                self.assertEqual(proof["recovered_throw"]["release"],151)

    def test_mismatched_identity(self):
        self.assertRaises(ValueError,self.replay,"LEAVE",2)
        self.assertRaises(ValueError,self.replay,"RESUME",7)

    def test_no_inheritance_before_contact(self):
        self.assertRaises(ValueError,self.replay,stale=100)
        self.assertRaises(ValueError,self.replay,contact=35)
        self.assertRaises(ValueError,self.replay,decision=1)
