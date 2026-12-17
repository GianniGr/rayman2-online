"""Offline checks for four simultaneous arrivals on a shared campaign clock."""
import unittest
from qa.party_arrival import landing


class Arrival(unittest.TestCase):
    def setUp(self):
        self.rows=[]
        for i in range(300):
            xyz=[[min(20,max(0,i-83)),12,-7] for _ in range(4)]
            keys=[int(74<=i<130) for _ in range(4)]
            self.rows.append([7000+i,"learn_10",0,xyz,keys,keys])
        self.life=[["LIFE",str(t),"0"] for t in range(60,301,60)]

    def check_run(self):
        return landing(self.rows,self.life,7083,7221)

    def test_require_controls_at_handoff(self):
        self.assertEqual(self.check_run()["first_movement"],[7084]*4)
        for f in self.rows[:83]:
            f[5][2]=0
        with self.assertRaisesRegex(RuntimeError,"concurrent"):
            self.check_run()

    def test_no_player_left_falling_or_missing_input(self):
        self.rows[110][3][3][2]=-35
        with self.assertRaisesRegex(RuntimeError,"below"):
            self.check_run()
        self.rows[110][3][3][2]=-7
        for f in self.rows:
            f[4]=f[4][:3]+[0]
        with self.assertRaisesRegex(RuntimeError,"P4"):
            self.check_run()

    def test_native_death_and_missing_evidence(self):
        self.life.append(["DEATH","266","8"])
        with self.assertRaisesRegex(RuntimeError,"death"):
            self.check_run()
        self.life=self.life[:2]
        with self.assertRaisesRegex(RuntimeError,"coverage"):
            self.check_run()

