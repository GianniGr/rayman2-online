import unittest

from qa.guide_lead import audit


class Lead(unittest.TestCase):
    def setUp(self):
        self.events=[s.split() for s in (
            "EDGE 20 Learn_10 54 23 32 0 2 3",
            "EDGE 20 Learn_10 54 23 32 1 4 2",
            "EDGE 21 Learn_10 2 1 1 0 1 9",
            "DIALOGUE 120 BEGIN 54 33",
            "DIALOGUE 220 END 54 44")]
        self.frames=[]
        self.motion={}
        for t in range(1,270):
            held=5 if t<=21 or t>220 else 0
            sent=0 if 120<=t<=220 else 5
            xyz=[min(t,23)*.1+max(t-223,0)*.1,0.,0.]
            self.frames.append([t+500,"learn_10",int(120<=t<220),[xyz]*4,[held]*4,[sent]*4])
            if t>1:
                for seat in (2,3,4):
                    self.motion[t,seat]=["MOVE1",t,seat,str(seat),"Learn_10",held,29439,
                                         held,767,1,1,*self.frames[-2][3][seat-1]]

    def report(self):
        return audit(self.frames,self.events,self.motion)

    def test_native_movement_and_recovery(self):
        report=self.report()
        self.assertEqual([x["drift"] for x in report["players"]],[.2]*3)
        self.assertGreater(report["players"][0]["resumed"],720)
        self.motion[22,4][7]=5
        with self.assertRaisesRegex(RuntimeError,"P4 still walking"):
            self.report()

    def test_neutral_or_unmatched_is_not_proof(self):
        self.frames[60][5][1]=0
        with self.assertRaisesRegex(RuntimeError,"held movement"):
            self.report()
        self.frames[60][5][1]=5
        self.motion[110,3][3]="8"
        with self.assertRaisesRegex(RuntimeError,"replaced P3"):
            self.report()

    def test_no_recovery(self):
        for frame in self.frames[220:]:
            frame[4][1]=0
        with self.assertRaisesRegex(RuntimeError,"recovery on P2"):
            self.report()
