"""Synthetic controls for a four-seat Jail_20 descent, before the shared exit."""
import unittest

from abilities.jail_route import slide_report


class SlideEvidence(unittest.TestCase):
    def setUp(self):
        self.frames=[]
        self.motion={}
        for t in range(101):
            point=[711.15-317.93*t/100,133.24+188.06*t/100,455.48-179.55*t/100]
            self.frames.append([t,"jail_20",0,[point[:] for _ in range(4)],[1]*4,[1]*4])
            for seat in (2,3,4):
                self.motion[t,seat]=(seat+10,1,29439,1,tuple(point))

    def status(self):
        return [r["status"] for r in slide_report(self.frames,self.motion,0,100)]

    def test_controlled_displacement_not_a_shared_exit(self):
        self.assertEqual(self.status(),["reached pipe end"]*4)
        for t,_,_,positions,held,sent in self.frames:
            held[2]=sent[2]=0
            self.motion[t,3]=(13,0,29439,0,positions[2])
        self.assertEqual(self.status()[2],"neutral input, steering untested")
        # A scripted repositioning while holding a key also fails.
        for t,_,_,positions,held,sent in self.frames:
            if t==90:
                positions[1]=[600,200,440]
                self.motion[t,2]=(12,1,29439,1,positions[1])
        self.assertEqual(self.status()[1],"discontinuous position")

    def test_readback_and_generation_must_belong_to_same_seat(self):
        row=self.motion[55,4]
        self.motion[55,4]=(*row[:3],0,row[4])
        self.assertEqual(self.status()[3],"input mismatch")
        self.motion[55,4]=(18,*row[1:])
        with self.assertRaisesRegex(ValueError,"P4 native"):
            self.status()
        del self.motion[55,4]
        with self.assertRaisesRegex(ValueError,"Missing P4"):
            self.status()

    def test_followers_reach_pipe_after_leader(self):
        # A pause at the grille can stagger arrivals. P1's scripted exit
        # motion must neither count as a teleport nor truncate the others.
        for t in range(101,126):
            self.frames.append([t,"jail_20",0,[[0,0,0] for _ in range(4)],[1]*4,[1]*4])
        for t,_,_,positions,_,_ in self.frames:
            p=self.frames[min(t,max(45,t-25))][3][0]
            for seat in (2,3,4):
                positions[seat-1]=p[:]
                self.motion[t,seat]=(seat+10,1,29439,1,tuple(p))
        report=slide_report(self.frames,self.motion,0,125)
        self.assertEqual([r["status"] for r in report],["reached pipe end"]*4)
        self.assertEqual([r["arrival"]-report[0]["arrival"] for r in report],[0,25,25,25])

    def test_later_regroup_cannot_complete_a_partial_descent(self):
        self.frames.append([101,"learn_10",0,[[393.22,321.3,275.93]]*4,[1]*4,[1]*4])
        for t,_,_,positions,held,sent in self.frames[91:101]:
            positions[3]=self.frames[90][3][3]
            self.motion[t,4]=(14,1,29439,1,positions[3])
        self.assertEqual(self.status()[3],"pipe end not reached")
        self.frames[8][2]=123
        with self.assertRaisesRegex(ValueError,"Incomplete"):
            self.status()
