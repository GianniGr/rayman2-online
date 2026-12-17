"""Offline evidence fixtures for interrupted holds, removal and doorway passage."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from world.door_passage import Approach, DOOR, verify_passage
from world.puzzle_replay import verify_death, verify_guests, verify_leave


class PuzzleReplay(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.logs = Path(work.name)
        self.world = self.logs / "host.world.log"
        self.times = self.logs / "host.interaction.log"
        self.trace = self.logs / "host.trace"
        self.guests = ("guest-1", "guest-2")

    def reject(self, path, old, new, verify):
        text = path.read_text()
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1))
        with self.subTest(old=old), self.assertRaises(ValueError):
            verify()
        path.write_text(text)

    def barrel(self, seat):
        self.times.write_text("".join(f"LEVEL {t} {t} Cask_30\n" for t in range(1,351)))
        (self.logs/"host.puzzle").write_text(f"PUZZLE Cask_30 301 23 ABANDON {seat} 40\n")
        self.trace.write_text("EDGE 308 Cask_30 23 15 20 1 2 5\nEDGE 308 Cask_30 23 15 20 0 4 7\n"
                              "EDGE 320 Cask_30 23 15 20 0 5 6\n")
        samples, poses = [], []
        for t in range(1,351):
            owner = 2 if seat==1 or t<301 else 0 if t<330 else 7
            dead = 0 if seat==2 or t<120 else 2 if t<300 else 3
            samples.append(f"OWNERS {t} 1 {owner} 3 4\nLIFE {t} {dead} 0 0 0 0\n")
            tag = seat if t < (300 if seat==1 else 301) else 8
            flags = 40 if 301<=t<308 else 46
            x = 1 if t<308 else 6
            actor = f"23,tonneau_boum,BNT_TonneauFuse,{flags},0,0,{x},0,0,{tag<<4}"
            samples.append(f"WORLD {t} 12 12 1 0 {actor}\n")
            if flags==46 and t>=260:
                poses.append(f"CARRY {t} 23 {tag} tonneau_boum BNT_TonneauFuse {x} 0 0\n")
        self.world.write_text("".join(samples))
        for i,name in enumerate(self.guests,3):
            (self.logs/f"{name}.puzzle").write_text(f"PUZZLE Cask_30 302 23 STORE {i} 40\n"
                                                    f"PUZZLE Cask_30 309 23 REUSE {i} 46\n")
            (self.logs/f"{name}.carry").write_text("".join(poses))

    def test_disconnect_and_replacement(self):
        self.barrel(2)
        verify = lambda: verify_leave(self.logs)
        self.assertEqual(verify()["new_lease"], 7)
        self.reject(self.world, "OWNERS 330 1 7", "OWNERS 330 1 2", verify)
        self.reject(self.world, "OWNERS 275 1 2", "OWNERS 275 1 0", verify)
        self.reject(self.world, "WORLD 335 12 12 1 0", "WORLD 335 12 12 1 1", verify)
        self.reject(self.trace, "1 2 5", "1 1 5", verify)

    def test_clean_throw_requires_reset_contact_and_continuous_calls(self):
        from world.barrel_route import ROUTE_TARGETS, verify_route
        self.times.write_text("".join(f"LEVEL {t} {t} Cask_30\n" for t in range(1,111)))
        self.trace.write_text("VISIT 1 Cask_30\n" + "".join(
            f"EDGE {t} Cask_30 23 15 20 {edge}\n" for t,edge in (
                (11,"1 1 5"), (11,"0 2 7"), (19,"0 7 5"), (51,"0 5 6"),
                (54,"1 5 6"), (60,"0 6 4"), (60,"1 6 2"), (91,"0 4 2"), (91,"1 2 1"))))
        ai = self.logs/"host.trace.ai"
        ai.write_text("Cask_30 54 23 1 eCond_CollidePersoZDENoWithPersoZDENo 1\n" + "".join(
            f"Cask_30 {t} 23 1 eProc_SetPersoAtModulePosition -1\n" for t in range(60,90)) +
            "Cask_30 90 23 1 eCond_HitByCollider 1\nCask_30 90 23 1 eFunc_GetColliderVector -1\n"
            "Cask_30 90 23 1 eProc_ImposeSpeed -1\n")
        (self.logs/"host.movement.log").write_text("MOVE1 76 2 2 Cask_30 32 255 32\n")
        self.world.write_text("".join(f"OWNERS {t} 1 2 3 4\nLIFE {t} 0 0 0 0 0\n"
                                      f"KEYS {t} 0 {32 if t==76 else 0} 0 0\nSTATE {t} 1 1 1 1 0 0 0\n"
                                      f"WORLD {t} 12 12 1 0 23,tonneau_boum,BNT_TonneauFuse,46,0,0,"
                                      f"{max(0,t-90)},0,1,{32 if 60<=t<90 else 128}\n"
                                      for t in range(54,103)))
        identity = ROUTE_TARGETS["Cask_30"].split(":")
        verify = lambda: verify_route(self.logs,"Cask_30",identity,allow_clean=True)
        self.assertIsNone(verify()["verified_p2_post_copies"])
        with self.assertRaises(ValueError):
            verify_route(self.logs,"Cask_30",identity)
        self.reject(ai, "eProc_SetPersoAtModulePosition", "eProc_None", verify)
        self.reject(ai, "eCond_CollidePersoZDENoWithPersoZDENo 1", "eCond_None 0", verify)
        self.reject(ai, "eCond_HitByCollider 1", "eCond_HitByCollider 0", verify)
        self.reject(self.trace, "0 2 7", "0 4 7", verify)
        self.reject(self.world, "0,0,1,32", "0,0,1,16", verify)

    def test_death_and_guest_cycles(self):
        self.barrel(1)
        verify = lambda: verify_death(self.logs, self.guests)
        self.assertEqual(verify()["guests"][3]["cycles"], [(302,309)])
        self.reject(self.world, "LIFE 300 3", "LIFE 300 2", verify)
        self.reject(self.world, "OWNERS 309 1 2 3 4", "OWNERS 309 1 2 3 5", verify)
        self.reject(self.logs/"guest-2.puzzle", "309 23", "306 23", verify)
        self.reject(self.logs/"guest-1.carry", "309 23 8", "309 23 1", verify)

    def test_panel_removal_requires_dead_fixed_actor(self):
        self.world.write_text("OWNERS 83 1 2 3 4\nWORLD 83 12 12 1 0 "
                              "23,sparadrap_metal,STN_sparadrap_m,11,0,0,1,1,1\n")
        path = self.logs/"guest.puzzle"
        path.write_text("PUZZLE Bast_22 83 23 REMOVE 3 11\n")
        verify = lambda: verify_guests(self.logs,[path],"Bast_22")
        self.assertEqual(verify()[3]["removed"], {23:83})
        self.reject(self.world, "11,0,0", "14,0,0", verify)
        self.reject(self.world, "STN_sparadrap_m", "other", verify)
        self.reject(path, "REMOVE", "REUSE", verify)

    def test_feedback_never_attacks_after_switch(self):
        pilot = Approach()
        row = (0,1,0,0,(DOOR[0]+5, DOOR[1]-7, DOOR[2]),DOOR)
        self.assertEqual(pilot(960,row,32769), (0,0))
        self.assertEqual(pilot(971,row,32769), (0,0))
        self.assertEqual(pilot(972,row,32769), (0,1))
        self.assertEqual(pilot(984,row,32769), (0,5))
        self.assertEqual(pilot(1020,None,0), (0,0))

    def test_paired_readbacks_bracket_passage_while_separated(self):
        from qa.switch_guests import verify
        result = dict(activations=[dict(tick=40, wire_tick=50, before=0, after=1)], door_edges=[42])
        proof = dict(hit=50, crossing=70, beyond=86)
        frames = []
        for t in range(40,95):
            frames.append(f"STATE {t} 1 1 1 1 0 0 0\nLIFE {t} 0 0 0 0 0\nOWNERS {t} 1 2 3 4\n"
                          f"EXTRA {t} 12 50 0 0 12 30 55 0 0 10 30\n"
                          f"WORLD {t} 12 12 1 0 28,interrupteur,OLD_interrupteu,14,0,0,0,0,0,{1 if t<50 else 3}\n")
        self.world.write_text("".join(frames))
        for seat in (3,4):
            path = self.logs/f"guest-{seat-2}.log"
            path.write_text("".join(f"SWITCH_APPLY Morb_20 {t} {seat} 28 6 {int(t>=50)} {int(t>50)} {int(t>=50)}\n"
                                    for t in range(40,95)))
        verify_both = lambda: verify(self.logs, result, proof)
        self.assertEqual(verify_both()["separated"]["minimum_xy"], {3:50, 4:55})
        original = self.world.read_text()
        for before, after in (("EXTRA 73 12 50", "EXTRA 73 12 10"), ("LIFE 67 0", "LIFE 67 4"),
                              ("OWNERS 80 1 2 3", "OWNERS 80 1 2 7"), ("EXTRA 84 12", "EXTRA 84 4"),
                              ("EXTRA 56 12 50", "EXTRA 56 12 nan")):
            with self.subTest(before=before), self.assertRaises(RuntimeError):
                self.world.write_text(original.replace(before,after))
                verify_both()
        self.world.write_text(original)
        # A guest can repeat cached snapshots. Repetitions cannot fill a gap.
        original = path.read_text().splitlines(keepends=True)
        path.write_text("".join(original[:31] + original[30:31]*10 + original[37:]))
        with self.assertRaisesRegex(RuntimeError, "around passage"):
            verify_both()

    def test_separated_late_join_without_instrumentation(self):
        from qa.switch_guests import verify_late_readback
        result = dict(activations=[dict(tick=40, wire_tick=50, before=0, after=1)], door_edges=[42])
        self.world.write_text("".join(f"OWNERS {t} 1 2 {3 if t>=60 else 0} 0\n"
                                      f"STATE {t} 1 1 1 1 0 0 0\nLIFE {t} 0 0 0 0 0\n"
                                      f"EXTRA {t} {4 if t>=60 else 0} 22 0 0 12 30 0 0 0 0 0\n"
                                      f"WORLD {t} 12 12 1 0 28,interrupteur,OLD_interrupteu,14,0,0,0,0,0,3\n"
                                      for t in range(50,81)))
        (self.logs/"late.commit").write_text("COMMIT 60 3 Morb_20 0\n")
        path = self.logs/"late.log"
        path.write_text("".join(f"SWITCH_APPLY Morb_20 {t} 3 28 6 1 {int(t>61)} 1\n" for t in range(61,81)))
        check = lambda: verify_late_readback(self.logs, result)
        self.assertEqual(check()["samples"],20)
        self.reject(path, "61 3 28 6 1 0 1", "61 3 28 6 0 0 0", check)
        original = self.world.read_text()
        self.world.write_text(original.replace("WORLD 55 12 12 1 0", "WORLD 55 12 12 1 1"))
        with self.assertRaisesRegex(RuntimeError, "Lost active switch"):
            check()
        self.world.write_text(original)
        self.world.write_text(self.world.read_text().replace("EXTRA 66 4 22", "EXTRA 66 4 10"))
        with self.assertRaisesRegex(RuntimeError, "nearby P3"):
            check()

    def test_passage_requires_controlled_crossing(self):
        result = dict(activations=[dict(tick=40, wire_tick=50, before=0, after=1)], door_edges=[42])
        verify = lambda: verify_passage(self.logs,result)
        self.times.write_text("".join(f"LEVEL {t} {t-10} Morb_20\n" for t in range(50,91)))
        movement = self.logs/"host.movement.log"
        movement.write_text("".join(f"MOVE1 {t-10} 2 6 Morb_20 1 255 1\n" for t in range(50,91)))
        self.world.write_text("".join(f"STATE {t} 0 0 0 1 -19305.5 {3838.27+(t-70)*.25:.2f} 12646.3\n"
                                      f"KEYS {t} 0 1\nLIFE {t} 0 0 0\nSCENE {t} 0\nOWNERS {t} 1 6 3 4\n"
                                      f"WORLD {t} 12 12 2 0 28,interrupteur,OLD_interrupteu,14,0,0,0,0,0,3 "
                                      "19,porte,OLD_porte,46,0,0,-19305.5,3838.27,12646.3\n"
                                      for t in range(50,91)))
        self.assertEqual(verify()["crossing"], 70)
        self.reject(self.world, "SCENE 66 0", "SCENE 66 1", verify)
        self.reject(self.world, "STATE 70 0 0 0 1 -19305.5", "STATE 70 0 0 0 1 -19300.5", verify)
        self.reject(self.world, "OWNERS 78 1 6", "OWNERS 78 1 9", verify)
        self.reject(movement, "MOVE1 60 2 6 Morb_20 1", "MOVE1 60 2 6 Morb_20 0", verify)
        movement.write_text(movement.read_text().replace("MOVE1 43 2 6 Morb_20 1 255 1", "MOVE1 43 2 6 Morb_20 17 255 17"))
        self.reject(self.world, "KEYS 53 0 1", "KEYS 53 0 17", verify)
