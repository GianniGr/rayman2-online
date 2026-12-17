"""Offline Bast_22 approach regressions. No host or recording directory required."""
import asyncio
import contextlib
import io
import math
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

if __package__:
    from .controls_live import Frame
    from .grapple_resupply import AllPanels, Approach, g
    from .grapple_unlock import FIRST_PANEL
else:
    from controls_live import Frame
    from grapple_resupply import AllPanels, Approach, g
    from grapple_unlock import FIRST_PANEL

from net import server


# Sparse P2 observations from rescue-85gh_pr1. No tick interpolation is
# needed to recognize the corner, fall, landing or first contact.
POSITIONS={
    183:(70.36,-70.48,-4.86), 250:(97.82,-85.44,-16.52),
    536:(146.39,-85.44,-21.38), 595:(153.13,-92.53,-24.37),
    700:(150.98,-110.35,-27.92), 784:(147.49,-122.72,-27.93),
    900:(147.49,-122.86,-27.93), 1030:(157.06,-115.68,-27.93),
    1048:(158.99,-115.59,-28.62), 1100:(159.66,-113.81,-40.04),
    1125:(158.78,-111.69,-46.96), 1150:(158.86,-111.39,-46.96),
    1195:(156.92,-106.77,-46.96), 1263:(158.51,-96.32,-46.96),
    1420:(181.68,-91.35,-47.09), 1540:(183.15,-73.09,-47.70),
    1565:(184.12,-70.62,-47.80), 1675:(184.14,-70.51,-47.80),
    2000:(180.63,-47.66,-48.79), 2450:(179.63,-17.37,-48.94),
    2500:(181.54,-14.20,-48.61), 2550:(181.59,-13.90,-48.60),
}
HELD="21,tonneau_boum,BNT_TonneauFuse,14,0,0,184.256,-70.7197,-46.2275,32"


def through(end):
    pilot=Approach(FIRST_PANEL)
    for t,pos in POSITIONS.items():
        if t<=end:
            pilot.command(t,pos)
    return pilot


class ApproachTests(unittest.TestCase):
    def test_late_diagonal_and_east_drift(self):
        # 7m0lyz4y kept 9 through tick 599, then held 8 to y=-130.42.
        pilot=through(536)
        self.assertEqual(pilot.command(595,(153.141,-92.618,-24.398)),8)
        self.assertEqual(pilot.command(700,(153.897,-110.479,-27.916)),10)
        self.assertEqual(pilot.command(785,(154.19,-122.74,-27.93)),10)
        self.assertEqual(pilot.command(825,(153.87,-130.25,-27.93)),0)
        self.assertIn("corner",pilot.reason)
        self.assertEqual(pilot.command(2545,(147.45,-83.57,-21.49)),0)

    def test_correct_east_drift_with_delayed_inputs(self):
        # Local kinematic sensitivity check, not a simulator of the game.
        # Start on 7m0lyz4y's east branch at 650. Vary camera drift and
        # input delay, including the turn inertia of a running character.
        for delay in range(1,5):
            for drift in (-.10,-.05,0,.05):
                with self.subTest(delay=delay,drift=drift):
                    pilot=through(595)
                    x,y=154.207,-102.145
                    vx,vy=0,-.178
                    queue=[8]*delay
                    for t in range(650,870):
                        mask=pilot.command(t,(x,y,-27.931))
                        if mask==0:
                            break
                        queue.append(mask)
                        angle=drift+{8:0,10:-math.pi/4,9:math.pi/4}[queue.pop(0)]
                        vx=.74*vx+.26*.16*math.sin(angle)
                        vy=.74*vy-.26*.16*math.cos(angle)
                        x,y=x+vx,y+vy
                    self.assertIsNone(pilot.reason)
                    self.assertLess(math.hypot(x-147.49,y+122.86),.55)
                    self.assertEqual(pilot.command(t+110,(x,y,-27.931)),5)

    def test_wait_for_descent_and_lower_landing(self):
        pilot=through(900)
        # Even with x past the usual turn, stay diagonal on the upper floor.
        self.assertEqual(pilot.command(1048,(159,-115.6,-27.93)),5)
        self.assertEqual(pilot.command(1055,POSITIONS[1048]),4)
        self.assertEqual(pilot.command(1125,(158.8,-111.6,-44)),4)
        self.assertEqual(pilot.command(1130,POSITIONS[1125]),0)
        self.assertEqual(pilot.command(1155,POSITIONS[1150]),6)
        self.assertEqual(pilot.command(1156,(158,-111,-50.5)),0)
        self.assertIn("footing",pilot.reason)

    def test_lip_turn_clears_the_ledge_even_with_next_tick_input(self):
        pilot=through(900)
        # u3sliqkl: north was requested at 1018 and applied at 1019.
        self.assertEqual(pilot.command(1018,(158.908,-115.629,-28.606)),5)
        self.assertEqual(pilot.command(1019,(158.989,-115.593,-28.670)),4)
        # 1cgomvhk: a longer delay carried P2 farther east on diagonal.
        pilot=through(900)
        self.assertEqual(pilot.command(1022,(158.961,-115.607,-28.557)),5)
        self.assertEqual(pilot.command(1023,(159.045,-115.584,-28.643)),4)
        self.assertEqual(pilot.command(1029,(159.567,-115.402,-29.395)),4)
        self.assertEqual(pilot.command(1033,(159.567,-115.402,-29.395)),4)
        self.assertEqual(pilot.command(1092,(158.795,-111.686,-46.957)),0)
        self.assertEqual(pilot.phase,"land")

    def test_delayed_turn_stays_in_measured_pre_input_window(self):
        # _v7xez3j ticks 1042..1049, all still on 5. Stop at the last
        # observation before the delayed edge; don't extrapolate physics.
        diagonal=[(158.825,-115.637,-28.467),(158.905,-115.617,-28.531),
                  (158.986,-115.596,-28.606),(159.069,-115.573,-28.693),
                  (159.153,-115.548,-28.790),(159.240,-115.520,-28.898),
                  (159.328,-115.490,-29.018),(159.418,-115.459,-29.149)]
        for delay in range(1,7):
            with self.subTest(delay=delay):
                pilot=through(900)
                request=next(i for i,point in enumerate(diagonal)
                             if pilot.command(1042+i,point)==4)
                x,y,z=diagonal[request+delay-1]
                self.assertTrue(158.985<=x<=159.418 and -115.597<=y<=-115.458
                                and -29.15<=z<=-28.606)

    def test_one_bounded_east_release_after_sustained_hang(self):
        hang=(158.778,-115.571,-29.712)
        for release in (False,True):
            pilot=through(1048)
            self.assertEqual(pilot.command(1055,hang),4)
            self.assertEqual(pilot.command(1094,hang),4)
            self.assertEqual(pilot.command(1095,hang),1)
            if not release:
                self.assertEqual(pilot.command(1120,hang),0)
                self.assertIn("ledge release",pilot.reason)
                continue
            # Measured 4ov8hmji drop, with five ticks of input delay.
            self.assertEqual(pilot.command(1100,hang),1)
            self.assertEqual(pilot.command(1105,(158.806,-115.602,-29.865)),1)
            self.assertEqual(pilot.command(1111,(158.901,-115.669,-30.415)),4)
            # Even a second stall cannot trigger another east pulse.
            self.assertEqual(pilot.command(1120,hang),4)
            self.assertEqual(pilot.command(1160,hang),4)
            self.assertEqual(pilot.command(1232,hang),0)
            self.assertIn("landing",pilot.reason)

    def test_south_face_stops_for_take_but_still_requires_p2(self):
        for held in (True,False):
            pilot=through(1540)
            point=(185.68,-71.79,-47.75)
            self.assertEqual(pilot.command(1560,point),5)
            self.assertEqual(pilot.command(1570,point),0)
            self.assertEqual(pilot.phase,"pickup")
            pilot.update(1680,["12","12","1","0",HELD if held else HELD.replace(",32",",16")])
            self.assertEqual(pilot.command(1680,point),4 if held else 0)
            self.assertEqual(bool(pilot.reason),not held)

    def test_first_barrel_requires_current_p2_carry(self):
        for actor in (None,HELD.replace(",32",",16"),HELD.replace("21,","20,"),
                      HELD.replace(",14,",",11,"),HELD[:-3]):
            with self.subTest(actor=actor):
                pilot=through(1565)
                self.assertEqual(pilot.phase,"pickup")
                pilot.update(1675,["12","12","1","0",actor] if actor else ["12","12","0","0"])
                self.assertEqual(pilot.command(1675,POSITIONS[1675]),0)
                self.assertIn("barrel 21",pilot.reason)
        pilot=through(1565)
        pilot.update(1675,["12","12","1","0",HELD])
        self.assertEqual(pilot.command(1675,POSITIONS[1675]),4)
        self.assertEqual(pilot.command(2540,POSITIONS[2550]),0)
        self.assertIn("barrel 21",pilot.reason)

    def test_correct_east_drift_before_the_old_timed_turn(self):
        pilot=through(1565)
        # rtiy1fm3: 4 continued east. The old 305-tick turn to 5 then
        # ran off at (189.04,-43.63). These are uncorrected host poses.
        for t,x,y,mask in ((1676,184.19,-69.91,4),(1800,184.68,-62.17,4),
                           (1828,184.83,-59.96,6),(1981,185.62,-47.95,6),
                           (2000,186.20,-46.64,6),(2049,188.89,-43.72,0)):
            pilot.update(t,["12","12","1","0",HELD])
            self.assertEqual(pilot.command(t,(x,y,-49)),mask,t)
        self.assertIn("lane",pilot.reason)

    def test_first_carry_with_variable_heading_and_delayed_edges(self):
        # Kinematic sensitivity only: the observed 86-degree straight
        # and 95..124-degree curving branches, with a north-west correction.
        for drift in (True,False):
            for delay in range(1,7):
                with self.subTest(drift=drift,delay=delay):
                    pilot=through(1565)
                    x,y=184.19,-69.91
                    vx=vy=0.
                    queue=[0]*delay
                    phases=[]
                    for t in range(1675,2750):
                        pilot.update(t,["12","12","1","0",HELD])
                        mask=pilot.command(t,(x,y,-48.5))
                        if not phases or phases[-1]!=pilot.phase:
                            phases.append(pilot.phase)
                        self.assertTrue(178<x<186,(t,x,y))
                        if mask==32:
                            break
                        queue.append(mask)
                        applied=queue.pop(0)
                        north=86 if drift else min(124,95+.04*(t-1675))
                        angle=math.radians({0:0,4:north,5:48,6:132}[applied])
                        speed=.079 if applied else 0
                        vx=.78*vx+.22*speed*math.cos(angle)
                        vy=.78*vy+.22*speed*math.sin(angle)
                        x,y=x+vx,y+vy
                    self.assertEqual(phases,["carry","lineup","pivot","settle","throw"])
                    self.assertTrue(180.5<x<182.5 and -15.5<y<-12,(x,y))

    def test_lost_carrier_during_final_aim_cancels_the_throw(self):
        pilot=through(1565)
        for t in (1675,2450,2500,2506):
            pilot.update(t,["12","12","1","0",HELD])
            pilot.command(t,POSITIONS[min(t,2500)])
        self.assertEqual(pilot.phase,"settle")
        pilot.update(2551,["12","12","1","0",HELD.replace(",32",",128")])
        self.assertEqual(pilot.command(2551,POSITIONS[2550]),0)
        self.assertIn("barrel 21",pilot.reason)

    def test_first_throw_and_handoff_to_existing_return_driver(self):
        peers=[SimpleNamespace(frames={},client=SimpleNamespace(send_extended=AsyncMock()))
               for _ in range(4)]
        # Exercise the relay projection: passing host rows straight to the
        # callback hid the missing DETAILS subscription in 1cgomvhk.
        party=server.Party()
        party.join()
        relay=server.Peer({},party)
        wire=[]
        relay.connection_made(SimpleNamespace(write=wire.append,is_closing=lambda:False,
                                              get_write_buffer_size=lambda:0))
        peers[1].client.writer=SimpleNamespace(write=relay.data_received,drain=AsyncMock())
        session=AllPanels(None,peers)
        session.leg=AsyncMock(return_value=False)
        report=dict(route=[(n,m,0,0) for n,m in FIRST_PANEL],trials=[],seat=2)
        tick=182
        session.ticks=lambda: (tick,)*4

        def sample(t):
            point=POSITIONS[max(k for k in POSITIONS if k<=max(t,183))]
            for peer in peers:
                peer.frames[t]=Frame(t,(point,)*4,session.inputs,(0,)*4)
            if t>=1591:
                relay.send(b"STATE",t,f"STATE {t} 0 0 0 1 184 -70 -48\n".encode())
                relay.send(b"WORLD",t,f"WORLD {t} 12 12 1 0 {HELD}\n".encode())
                self.assertEqual(server.frame_key(wire[-1]),(b"WORLD",t))
                peers[1].on_world(t,wire[-1].decode().split()[2:])

        async def advance(predicate,*args):
            nonlocal tick
            tick+=1
            sample(tick)
            self.assertTrue(predicate())

        async def rest(commands,count,seconds):
            self.assertEqual(commands,(0,)*4)
            for _ in range(count):
                await advance(lambda: True)
            return [peers[1].frames[tick]]

        sample(tick)
        session.wait,session.hold=advance,rest
        with patch.object(g.Grapple,"play",new_callable=AsyncMock) as join,contextlib.redirect_stdout(io.StringIO()):
            asyncio.run(session.play("",report))
        self.assertTrue(all(not mask for _,mask,*_ in join.await_args.args[1]["route"]))
        self.assertEqual(report["approach"]["phase"],"released")
        self.assertNotIn("returns",report)
        session.leg.assert_awaited_once_with(report,22)
        self.assertEqual([p.client.send_extended.await_count for p in peers if p!=peers[1]],[0,0,0])
        throws=[s for s in report["trials"] if s["masks"]==[32,0,0]]
        self.assertEqual(len(throws),1)
        self.assertGreater(throws[0]["start"],2500)
        self.assertEqual(throws[0]["end"]-throws[0]["start"]+1,8)
        self.assertEqual(report["route"],[(s["end"]-s["start"]+1,*s["masks"]) for s in report["trials"]])


if __name__=="__main__":
    unittest.main()
