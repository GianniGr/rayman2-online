"""Offline Bast_22 resupply checks. No sockets, saves or host."""
import unittest

from qa.controls_live import Frame
from qa.grapple_resupply import PANELS, PanelTracker, Pilot


def snapshot(active,detail=32):
    barrel=f"21,tonneau_boum,BNT_TonneauFuse,14,0,0,186.087,-63.4737,-47.4556,{detail}"
    panels=[f"{uid},sparadrap_metal,STN_sparadrap_m,{14 if uid in active else 11},0,0,0,0,0"
            for uid in PANELS]
    return ["12","12","4","0",barrel,*panels]


def frame(t,x,y,angle):
    yaw=round((angle+90)*65536/360)%65536+1
    return Frame(t,((x,y,-48.5),)*4,(0,)*4,(0,yaw,0,0))


class FollowerTests(unittest.TestCase):
    def begin(self,active):
        self.tracker=PanelTracker()
        self.pilot=Pilot(19)
        self.active=active
        self.tracker.update(1,snapshot((19,22),128))
        self.pilot.follow(frame(1,184.49,-10.95,85.7),self.tracker)
        self.tracker.update(380,snapshot(active,128))
        self.assertEqual(self.pilot.follow(frame(380,185.6,-62,282),self.tracker),0)
        self.assertEqual(self.pilot.phase,"pickup")

    def steer(self,t,x,y,heading,detail=32):
        self.tracker.update(t,snapshot(self.active,detail))
        return self.pilot.follow(frame(t,x,y,heading),self.tracker)

    def test_exact_tick_and_positive_retirement(self):
        tracker=PanelTracker()
        tracker.update(30,snapshot((19,22)))
        tracker.update(31,snapshot((22,)))
        self.assertEqual(tracker.at(30)[0],(22,19))
        self.assertEqual(tracker.at(31)[0],(22,))
        self.assertEqual(tracker.at(29),(None,None))
        for flags in (8,9,13):
            fields=snapshot((22,))
            fields[-1]=fields[-1].replace(",11,",f",{flags},")
            tracker.update(32,fields)
            self.assertIsNone(tracker.at(32)[0])
            self.assertIsNone(tracker.recent(32))

    def test_no_assumed_carry_or_fallback_target(self):
        for active,detail in (((22,),16),((22,),128),((22,19),32),((),32)):
            self.begin(active)
            self.assertEqual(self.steer(492,185.6,-62,282,detail),0)
            self.assertTrue(self.pilot.reason)
        self.begin((22,))
        self.tracker.update(493,snapshot((22,)))
        self.assertEqual(self.pilot.follow(frame(492,185.6,-62,282),self.tracker),0)
        self.assertTrue(self.pilot.reason)
        for mode in ("missing","duplicate","wrong","legacy"):
            self.begin((22,))
            fields=snapshot((22,))
            if mode=="missing":
                del fields[4]
            elif mode=="duplicate":
                fields.append(fields[4])
            elif mode=="wrong":
                fields[4]=fields[4].replace("BNT_","OTHER_")
            else:
                fields[4]=fields[4][:-3]
            fields[2]=str(len(fields)-4)
            self.tracker.update(492,fields)
            self.assertEqual(self.pilot.follow(frame(492,185.6,-62,282),self.tracker),0)
            self.assertIn("carry",self.pilot.reason)

    def test_only_22_left_corrects_straight_north(self):
        # tmbp_uxi's previous approach and its observed mask-6 yaw ramp,
        # as sparse control inputs, not evidence of another throw.
        for delay in range(1,7):
            self.begin((22,))
            self.assertEqual(self.steer(492,185.6,-62,282),4)
            self.assertEqual(self.pilot.target,22)
            self.steer(1138,184.01,-17.44,85.7)
            self.steer(1139,184.01,-17.37,85.7)
            self.assertEqual(self.steer(1200,184.36,-12.59,85.7),6)
            headings=[85.7]*(delay-1)+[90.8,97.2,103.7,109.5,114.6,118.8]
            for i,angle in enumerate(headings,1):
                mask=self.steer(1200+i,184.36,-12.59+.079*i,angle)
                self.assertEqual(mask,0 if i==len(headings) else 6)
            t=1200+len(headings)
            self.assertEqual(self.steer(t+45,184,-11.3,124.9),32)
            self.assertEqual(self.steer(t+53,184,-11.3,124.9),0)
            self.assertEqual(self.pilot.reason,"Completed the third throw input")

    def test_front_panel_pivot_and_loss_during_settle(self):
        for fault in ("none","carrier","panel","facing"):
            self.begin((23,))
            self.steer(492,185.6,-62,282)
            self.assertEqual(self.pilot.target,23)
            self.assertEqual(self.steer(1070,183.48,-21.96,85.7),6)
            self.assertEqual(self.steer(1140,181,-17.4,131),6)
            self.assertEqual(self.steer(1145,180.8,-17.1,131),5)
            self.assertEqual(self.steer(1182,181.4,-14.5,48),4)
            self.assertEqual(self.steer(1189,181.6,-14,67.2),4)
            self.assertEqual(self.steer(1193,181.7,-13.7,81),0)
            if fault=="panel":
                self.active=(19,)
            mask=self.steer(1238,181.8,-13.4,48 if fault=="facing" else 81,
                            128 if fault=="carrier" else 32)
            self.assertEqual(mask,32 if fault=="none" else 0)
            self.assertEqual(bool(self.pilot.reason),fault!="none")
