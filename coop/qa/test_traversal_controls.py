import unittest

from qa.traversal_controls import audit


class TraversalControls(unittest.TestCase):
    def setUp(self):
        self.motion=[]
        self.axis=[]
        for t,(key,mode) in enumerate(((0,1),(17,1),(1,0),(2,2)),1):
            self.motion.append(f"MOVE1 {t} 2 3 Test {key} 31 {key} 0 {mode} 1 4 5 {t}".split())
            self.axis.append(f"HEADING1 {t} 2 3 Test {key} 7 {t} 1 1 0".split())
        self.life=[x.split() for x in ("SWIM 1 2 0 0 1","SWIM 4 2 1 1 1","SWIM 1 1 1 1 1")]

    def check_run(self):
        return audit(self.motion,self.axis,self.life,"test",2,1,4)

    def test_idle_jump_air_swim(self):
        r=self.check_run()
        self.assertEqual(r["flags"],{1:2,0:1,2:1})
        self.assertEqual(r["water_samples"],{"contact_only":1,"controller_or_swim_mode":1})
        self.assertEqual(r["jump_edges"],[2])
        self.assertEqual(r["joystick_steps"],4)
        self.assertEqual(r["distinct_axes"],1)
        launch,=r["airborne"]
        self.assertEqual((launch["takeoff"],launch["first_air"],launch["exit_flags"]),(2,3,2))
        self.assertEqual(launch["jump_edges"],[2])

    def test_second_press_and_incomplete_descent(self):
        self.motion[3][9]="0"
        self.motion[3][5]=self.motion[3][7]=self.axis[3][5]="17"
        launch,=self.check_run()["airborne"]
        self.assertEqual(launch["jump_edges"],[2,4])
        self.assertEqual(launch["rise"],2)
        self.assertIsNone(launch["exit_flags"])
        self.assertIsNone(launch["exit_tick"])

    def test_ledge_handoff_measures_following_floor(self):
        for i in (0,1):
            self.motion[i][9]="4"
            self.motion[i][10]=str(28<<16)
        self.motion[2][9]="1"
        ledge,=self.check_run()["hanging"]
        self.assertEqual((ledge["steps"],ledge["rise"],ledge["grounded_after"]),(2,1,1))
        self.assertEqual(ledge["jump_edges"],[2])
        self.assertEqual(ledge["clips"],[28])
        self.motion[3][9]="4"
        last=self.check_run()["hanging"][-1]
        self.assertIsNone(last["exit_xyz"])
        self.assertEqual(last["grounded_after"],0)

    def test_wrong_axis_seat_or_command(self):
        self.axis[3][8]="32769"
        with self.assertRaisesRegex(RuntimeError,"heading mismatch"): self.check_run()
        self.motion[3][7]="1"
        with self.assertRaisesRegex(RuntimeError,"input mismatch"): self.check_run()
        self.motion[3][3]="8"
        with self.assertRaisesRegex(RuntimeError,"Changed actor"): self.check_run()
