"""Offline route decisions and evidence joins. No host launches."""
import tempfile
import unittest
from pathlib import Path

from qa.switch_live import Pilot, observe


class SwitchTests(unittest.TestCase):
    def test_diagnostic_preserves_native_evaluation(self):
        from qa.install_switch_trace import ANCHOR, CALL, CODE, RESULT, instrument
        for nl in (b"\n",b"\r\n"):
            src = nl.join((ANCHOR,b"fn_p_stEvalTree(...);",b"case eCond_IsCustomBitSet:",
                           RESULT,b"case eCond_IsCurrentStateCustomBitSet:"))
            out = instrument(src)
            self.assertEqual(out.count(b"fn_p_stEvalTree"),1)
            self.assertLess(out.index(RESULT),out.index(b"oso_switch_trace(p_SuperObjPerso"))
            self.assertEqual(out.replace(CODE.replace(b"\n",nl),b"").replace(CALL.replace(b"\n",nl),b""),src)
            for bad in (out,src+RESULT,src.replace(RESULT,b"")):
                with self.assertRaises(ValueError):
                    instrument(bad)

    def test_different_camera_turns(self):
        # Tick 610 in campaign-r6knzadw and campaign-upwk3vwz. The
        # second heading already follows the inside line past the lip.
        target = (-19294.8, 3836.85, 12651.)
        for yaw, pose, expected in ((47155, (-19301.27,3811.82,12646.18), 8),
                                    (35343, (-19300.84,3820.58,12646.18), 1)):
            self.assertEqual(Pilot().commands(610,(1,1,0,0,pose,target),yaw), (0,expected))

    def test_inside_line_and_jamb(self):
        from world.door_passage import Approach, DOOR
        # switch-passage-dkw_3rh_ headed east before the lip. Steer
        # north now instead of waiting for the jump to begin.
        row=(0,8,0,0,(-19301.60,3821.25,12646.18),(-19294.8,3836.85,12651.))
        self.assertEqual(Pilot().commands(700,row,26234),(0,9))
        # switch-passage-g7cmcr_y reached the eastern jamb and kept
        # walking north at an unchanged position. Move west first.
        approach=Approach()
        row=(0,9,0,0,(-19304.0078,3837.42749,12646.1768),DOOR)
        approach(850,row,33132)
        approach(862,row,33132)
        self.assertEqual(approach(874,row,33132),(0,1))

    def test_jump_space_and_missing_pose(self):
        pilot = Pilot()
        row = (0,1,0,0,(0,0,0),(0,-10,4.8))
        self.assertEqual(pilot.commands(700,row,1),(0,16))
        self.assertEqual(pilot.commands(712,row,1),(0,32))
        self.assertEqual(pilot.commands(713,None,1),(0,0))
        self.assertEqual(pilot.commands(714,row,0),(0,0))
        self.assertEqual(pilot.commands(730,row,1),(0,0))

    def test_reserve_jump_on_final_approach(self):
        pilot = Pilot()
        pilot.jump = 628
        # At tick 711 in switch-ukv89w5z P2 was a step outside the
        # firing zone. A travel jump here carried P2 past the ledge.
        self.assertFalse(pilot.commands(711,(0,8,0,0,(0,0,0),(5,-14.3,4.8)),1)[1] & 16)
        self.assertEqual(pilot.commands(722,(0,9,0,0,(0,0,0),(1,-13.6,4.8)),1),(0,16))

    def test_collision_needs_launch_and_complete_snapshot(self):
        with tempfile.TemporaryDirectory() as tmp:
            d = Path(tmp)
            (d/"a.trace").write_text("EDGE 13 Morb_20 28 20 22 0 5 2\n")
            (d/"a.trace.ai").write_text("Morb_20 565 28 1 eCond_HitByCollider 1\n")
            (d/"b.trace").write_text("EDGE 565 Morb_20 28 20 22 0 2 3\n")
            (d/"b.trace.ai").write_text("Morb_20 565 28 1 eCond_HitByCollider 1\n")
            world = d/"session.world.log"
            masks = [(560,0),(561,16),(562,0),(563,32),(564,32),(565,32)]
            (d/"a.movement.log").write_text("".join(
                f"MOVE1 {t} 2 2 Morb_20 {m} 29439 {m} 0 0 0 0 0 0\n" for t,m in masks))
            (d/"a.interaction.log").write_text("".join(
                f"LEVEL {t+10} {t} Morb_20\n" for t,m in masks))
            data = "".join(f"KEYS {t+10} 0 {m} 0 0\nSTATE {t+10} 1 1 1 1 2 2 2\n"
                           f"WORLD {t+10} 9 9 1 0 28,interrupteur,OLD_interrupteu,14,0,0,1,1,1\n"
                           for t,m in masks)
            world.write_text(data)
            self.assertEqual(observe(d,world,True)["status"],"unconfirmed")
            (d/"shot.log").write_text("SHOT Morb_20 564 ALLOC 1 3 0 2 2 1 projectiles Alw_Projectile_\n")
            result = observe(d,world,True)
            self.assertEqual(result["status"],"collision_only")
            self.assertEqual(result["collider_ticks"],[565])
            self.assertEqual(result["actor_edges"],[])
            with (d/"a.trace.ai").open("a") as out:
                out.write("Morb_20 565 28 1 eCond_IsCustomBitSet 1\n"
                          "Morb_20 565 28 1 eCond_Not 0\nMorb_20 565 28 1 eCond_Et 0\n")
            blocked = observe(d,world,True)
            self.assertEqual(blocked["status"],"blocked")
            self.assertEqual(blocked["blocked_ticks"],[565])
            trace = d/"switch-bits.log"
            trace.write_text("SWBIT Morb_20 565 28 3 2 2 5 16 80 1\n")
            self.assertEqual(observe(d,world,True)["switch_bits"],[])  # multiple visits
            (d/"b.trace").unlink()
            bits, = observe(d,world,True)["switch_bits"]
            self.assertEqual((bits["target"],bits["bit"],bits["result"]),(3,5,1))
            trace.write_text("SWBIT Morb_20 565 28 3 2 2 5 8 80 1\n")
            with self.assertRaises(ValueError):
                observe(d,world,True)
            trace.unlink()
            (d/"impact.log").write_text("IMPACT Morb_20 565 28 20 22 SIGHT 1 2 1\n"
                                        "IMPACT Morb_20 565 30 20 22 SIGHT 1 2 1\n")
            ai = d/"a.trace.ai"
            ai.write_text(ai.read_text().replace("IsCustomBitSet 1","IsCustomBitSet 0")
                          .replace("Not 0","Not 1").replace("Et 0","Et 1"))
            passed = observe(d,world,True)
            self.assertEqual(passed["passed_ticks"],[565])
            self.assertEqual(passed["status"],"collision_only")
            hit, = passed["switch_impacts"]
            self.assertEqual((hit["tick"],hit["event"],hit["owner"],hit["verified"]),(565,"SIGHT",2,1))
            # A rotated file must match this native trace. Never combine it
            # with a stale session-wide file or borrow another visit's data.
            rotated = d/"a.impact.log"
            rotated.write_text("IMPACT Morb_20 565 28 20 22 SREAD 1 2 1\n")
            hit, = observe(d,world,True)["switch_impacts"]
            self.assertEqual(hit["event"],"SREAD")
            rotated.rename(d/"b.impact.log")
            self.assertEqual(observe(d,world,True)["switch_impacts"],[])
            (d/"a.trace").write_text("EDGE 565 Morb_20 28 20 22 0 2 3\n")
            self.assertEqual(observe(d,world,True)["status"],"candidate")
            world.write_text(data.replace("575 9 9 1 0", "575 9 9 1 1"))
            self.assertEqual(observe(d,world,True)["status"],"unconfirmed")
