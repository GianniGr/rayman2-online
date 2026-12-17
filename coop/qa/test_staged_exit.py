"""Offline control and journal checks; never open a socket or launch the game."""
import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path

from qa import staged_exit as staged
from qa.controls_live import Frame, IDLE


def frame(t, p2, mask=0):
    other = staged.forest.gate.CHECKPOINT
    return Frame(t, [other, p2, other, other], (0, mask, 0, 0), IDLE)


class ApproachTests(unittest.TestCase):
    def test_explicit_launch_only(self):
        self.assertTrue(staged.parse_args(["--record"]).record)
        self.assertFalse(staged.parse_args(["--audit", "capture"]).record)
        for args in ([], ["--record", "--audit", "capture"], ["--record", "--seat", "1"],
                     ["--record", "--level", "Learn_30"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                staged.parse_args(args)

    def test_no_input_until_settled_then_only_p2_and_release_in_range(self):
        pilot = staged.forest.Pilot(2)
        start = staged.forest.gate.CHECKPOINT
        for t in range(1, 100):
            command = pilot.step("learn_30", frame(t, start), t > 50, IDLE)
            if t < 50+staged.forest.hub.SETTLE:
                self.assertEqual(command, IDLE)
        self.assertEqual(command, (0, 4, 0, 0))
        for t in range(100, 120):
            self.assertEqual(pilot.step("learn_30", frame(t, (-181, 312, 26)), True, IDLE), IDLE)
        self.assertEqual(pilot.contact, 100)
        self.assertIsNone(pilot.arrival)
        with self.assertRaises(RuntimeError):
            staged.forest.course_control(pilot, {}, set())

    @unittest.skipUnless((staged.GATE/"frames.jsonl").exists(), "earned marker unavailable")
    def test_earned_four_seat_checkpoint_and_wrong_save_rejected(self):
        manifest, before = staged.forest.source_proof(staged.GATE)
        self.assertEqual((manifest["base"], manifest["marker_seat"]), (5043, 2))
        self.assertEqual(len(staged.forest.positions(before[3])), 4)
        with self.assertRaisesRegex(RuntimeError, "committed Learn_31"):
            staged.forest.committed(staged.GATE, before, 5043)

    def test_summary_is_not_a_pass(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            (folder/"summary.json").write_text('{"complete":true}')
            (folder/"start.json").write_text(json.dumps(
                dict(source=staged.GATE.name, seat=1, limit=staged.LIMIT)))
            with self.assertRaisesRegex(RuntimeError, "manifest"):
                staged.audit(folder)


class RideTests(unittest.TestCase):
    """Local engine ticks restart on arrival, wire ticks do not."""

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.path = self.folder/"01.trace"
        self.path.write_text("""VISIT 1 Learn_30
EDGE 1 Learn_30 73 27 38 0 1 3
EDGE 3 Learn_30 73 27 38 0 3 5
EDGE 7 Learn_30 73 27 38 0 5 4
EDGE 8 Learn_30 65541 0 11 0 1 3
EDGE 9 Learn_30 65541 0 11 0 3 2
EDGE 29 Learn_30 65541 0 11 0 2 3
EDGE 30 Learn_30 65541 0 11 0 3 9
EDGE 31 Learn_30 73 27 38 0 4 2
BOUNDARY 5075 EXIT learn_31 0
""")
        (self.folder/"02.trace").write_text("VISIT 1 Learn_31\nEDGE 1 Learn_31 73 17 22 0 1 2\n")
        (self.folder/"02.interaction.log").write_text("LEVEL 5076 1 Learn_31\n")
        events = ["3 73 1 eFunc_DistanceToPerso -1", "3 73 1 eCond_Lesser 1", "3 73 1 PORTAL_RANGE_SEAT 2",
                  "7 73 1 eCond_Ou 1", "7 73 1 eFunc_GenerateObject -1",
                  "7 73 1 eCond_Alw_IsMine 1", "7 73 1 eProc_ChangeComport -1",
                  "7 73 1 eProc_ChangeComportReflex -1"]
        events.extend(f"{i} 73 1 eCond_Alw_IsMine 1" for i in range(8, 32))
        events.extend(["31 73 1 eCond_Equal 1", "31 73 1 eProc_ChangeMyComport -1",
                       "32 73 1 eProc_SetUsedExitIdentifier -1", "32 73 1 eProc_SetHitPointsInit -1",
                       "32 73 2 eCond_Equal 1", "32 73 2 eCond_Equal 0", "32 73 2 eProc_ChangeMap -1"])
        self.ai = self.path.with_suffix(".trace.ai")
        self.ai.write_text("".join(f"Learn_30 {row}\n" for row in events))
        self.pool = self.path.with_suffix(".pool.log")
        self.moves = self.path.with_suffix(".movement.log")
        levels, moves, pool = [], [], ["END 1"]
        self.frames = {}
        self.visible = {5045, 5046}
        for local in range(1, 33):
            t = local+5043
            levels.append(f"LEVEL {t} {local} Learn_30")
            y = 311.5+max(0, local-7)*.4
            if local == 7:
                pool.append("SPAWN 2 17 4 rayman ARG_Rayseau")
            if local >= 7:
                pool.append(f"PLACE 2 17 0 -181 {y} 26")
            pool.append(f"FRAME 2 {t}")
            self.frames[t] = frame(t, (-181, y, 26))
            moves.append(f"MOVE1 {local} 2 4294967298 Learn_30 0 29439 0 767 1 0 -181 {y} 26")
        for path, rows in ((self.path.with_suffix(".interaction.log"), levels),
                           (self.pool, pool), (self.moves, moves)):
            path.write_text("\n".join(rows)+"\n")

    def proof(self):
        _, visit, boundary, clock = staged.forest.visits(self.folder, 5044, 5076)
        trigger = staged.forest.native_exit(visit, self.path, clock, self.frames, 2, self.visible)["trigger"]
        spawn, finish = staged.controller(visit, self.path, clock, self.frames, trigger)
        serial, actor, track = staged.child_track(self.path, visit, clock, spawn, finish)
        lease = staged.lease(self.path, self.frames, clock, 5044, finish)
        return trigger, spawn, finish, boundary, serial, actor, lease, staged.ride(self.frames, track)

    def test_native_clock_child_slot_and_64_bit_clone(self):
        self.assertEqual(self.proof(), (5046, 5050, 5074, 5075, 17, 65541, 4294967298, 17))
        for t in range(5051, 5075):
            self.frames[t] = frame(t, (-181, 311.5+(t-5051)*.4, 26))
        self.assertEqual(self.proof()[-1], 17)  # child updated after its controller

    def test_reject_bypass_loss_reuse_stale_clocks_and_wrong_map(self):
        for path, old, new in (
            (self.path, "0 5 4", "0 5 2"),
            (self.path, "65541 0 11 0 3 9", "65542 0 11 0 3 9"),
            (self.path, "0 3 9", "0 3 2"),
            (self.path, "0 2 3", "0 7 3"),
            (self.path, "EXIT learn_31", "TEST_EXIT learn_31"),
            (self.path, "EXIT learn_31", "EXIT cask_10"),
            (self.path.with_suffix(".interaction.log"), "LEVEL 5050 7", "LEVEL 5050 6"),
            (self.folder/"02.interaction.log", "5076", "5077"),
            (self.ai, "eCond_Lesser 1", "eCond_Lesser 0"),
            (self.ai, "PORTAL_RANGE_SEAT 2", "PORTAL_RANGE_SEAT 1"),
            (self.ai, "PORTAL_RANGE_SEAT 2", "UNRELATED 2"),
            (self.ai, "eCond_Ou 1", "eCond_Ou 0"),
            (self.ai, "eFunc_GenerateObject", "eFunc_GetHitPoints"),
            (self.ai, "31 73 1 eCond_Alw_IsMine 1", "31 73 1 eCond_Alw_IsMine 0"),
            (self.ai, "31 73 1 eCond_Equal 1", "31 73 1 eCond_Equal 0"),
            (self.ai, "eProc_SetHitPointsInit", "eProc_SetHitPoints"),
            (self.ai, "32 73 2 eCond_Equal 0", "32 73 2 eCond_Equal 1"),
            (self.ai, "32 73 2 eProc_ChangeMap", "32 73 3 eProc_ChangeMap"),
            (self.ai, "eProc_ChangeMap", "eProc_ChangeMapNoAutosave"),
            (self.pool, "FRAME 2 5058", "RETIRE 2 17\nFRAME 2 5058"),
            (self.pool, "FRAME 2 5058", "END 2\nFRAME 2 5058"),
            (self.pool, "FRAME 2 5058", "SPAWN 2 18 4 rayman ARG_Rayseau\nFRAME 2 5058"),
            (self.pool, "FRAME 2 5058", ""),
            (self.moves, "MOVE1 15 2 4294967298", "MOVE1 15 2 2"),
        ):
            with self.subTest(old=old, new=new):
                original = path.read_text()
                self.assertIn(old, original)
                try:
                    path.write_text(original.replace(old, new))
                    with self.assertRaises((RuntimeError, ValueError)):
                        self.proof()
                finally:
                    path.write_text(original)

    def test_visibility_unique_contact_and_actual_follow_are_required(self):
        self.visible.clear()
        with self.assertRaisesRegex(RuntimeError, "contact"):
            self.proof()
        self.visible.add(5046)
        self.frames[5046].xyz[0] = staged.forest.PORTAL
        with self.assertRaisesRegex(RuntimeError, "contact"):
            self.proof()
        self.frames[5046].xyz[0] = staged.forest.gate.CHECKPOINT
        self.frames[5066].xyz[1] = self.frames[5050].xyz[1]
        with self.assertRaisesRegex(RuntimeError, "detached"):
            self.proof()

    def test_controlled_travel_cannot_substitute_for_animation(self):
        self.frames[5066] = self.frames[5066]._replace(held=(0, 2, 0, 0))
        moves = self.moves.read_text()
        self.moves.write_text(moves.replace("MOVE1 23 2 4294967298 Learn_30 0 29439 0",
                                            "MOVE1 23 2 4294967298 Learn_30 2 29439 2"))
        with self.assertRaisesRegex(RuntimeError, "Manual input"):
            self.proof()


if __name__ == "__main__":
    unittest.main()
