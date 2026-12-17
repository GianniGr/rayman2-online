"""Synthetic traversal checks. No process, installation or level files needed."""
import asyncio
from copy import deepcopy
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from abilities import early_route as route
from abilities import early_route_resume as resume
from net.campaign import Campaign
from qa.controls_live import Frame


START=(711.15,133.24,455.48)


def opening():
    pilot=route.Pilot()
    pilot.command("jail_10",1,START)
    pilot.command("jail_20",5,START)
    for _ in range(35):
        assert pilot.command("jail_20",0,START)==0
    return pilot


class Approach(unittest.TestCase):
    def test_fixed_lums_need_an_exact_contact_and_shared_ordinal(self):
        key24=1<<21
        both=route.LUM_BIT|key24
        samples={1:[255,0,0],2:[0,route.LUM_BIT,0],3:[1,both,0],4:[1,both,0]}
        events=["YELLOW Learn_10 2 81 3 5 4","CONTACT Learn_10 2 81 1 2 1 1 0 1",
                "KEYBIT 1399 43 0 4194304","YELLOW Learn_10 3 24 3 4 3",
                "CONTACT Learn_10 3 24 1 2 1 2 0 2",f"KEYBIT 1398 43 4194304 {both}"]
        self.assertEqual(route.fixed_lum_contacts(events,samples),{81:2,24:3})
        for bad in (events[:-1],events+events[-1:],events[:4]+[events[4].replace("1 2 1","1 1 1")]+events[5:]):
            with self.assertRaises(RuntimeError):
                route.fixed_lum_contacts(bad,samples)
        for changed in ([0,both,0],[1,both|1,0],[1,key24,0]):
            with self.assertRaises(RuntimeError):
                route.fixed_lum_contacts(events,{**samples,4:changed})

    def test_fixed_lum_detour_requires_ownership_then_returns_to_rim(self):
        pilot=route.Pilot(learn_entry=True,revision=19,p2_rescue=True,second_cage=True)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="south_shelf")
        path.heading=0.
        _,key,pos,_=route.LUM_DETOURS["south_shelf"]
        path.step(pilot,pos,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        self.assertEqual(pilot.best["lum47"],0.)
        self.assertNotIn(47,path.detoured)
        path.step(pilot,pos,[1,128],[1,route.LUM_BIT|1<<((key-1)%32),route.GATE_BIT])
        self.assertIn(47,path.detoured)
        self.assertEqual(path.path[path.index][0],"north_rim")

    def test_revision20_keeps_detour_command_then_rejoins_shelf_once(self):
        _,key,pos,limit=route.LUM_DETOURS["south_shelf"]
        for timed_out in (False,True):
            commands=[]
            for revision,target in ((19,"north_rim"),(20,"north_shelf"),(21,"north_shelf")):
                pilot=route.Pilot(learn_entry=True,revision=revision,p2_rescue=True,second_cage=True)
                path=pilot.lum.downstream
                self.assertIs(path.path,route.SecondRoute.shaft)
                path.index=next(i for i,row in enumerate(path.path) if row[0]=="south_shelf")
                path.heading=0.
                lum=[0,route.LUM_BIT,route.GATE_BIT]
                def step():
                    return pilot.lum.step(pilot,pos,0,[1,128],lum)
                step()
                self.assertNotIn(47,path.detoured)
                if timed_out:
                    path.age=limit-1
                else:
                    lum[1]|=1<<((key-1)%32)
                path.settled=2
                commands.append(step())
                self.assertIn(47,path.detoured)
                self.assertEqual(path.path[path.index][0],target)
                if revision>=20:
                    self.assertEqual((path.age,path.air,path.settled,path.progress),(0,0,0,None))
                    step()
                    self.assertEqual(path.age,1)
                    self.assertIsNotNone(path.progress)
            self.assertTrue(commands[0])
            self.assertEqual(len(set(commands)),1)
        with self.assertRaisesRegex(RuntimeError,"version"):
            route.Pilot(revision=route.FIVE_LUM_REVISION+1)

    def test_second_cage_retry_reorients_between_airborne_attempts(self):
        def attack(revision,elapsed,pos,reward=(1,128)):
            pilot=route.Pilot(revision=revision,p2_rescue=True,second_cage=True)
            path=pilot.lum.downstream
            path.index=len(path.path)-1
            path.attack=10
            path.age=path.attack+elapsed-1
            return path.step(pilot,pos,reward,[4,16252928,route.GATE_BIT])
        missed=(30.53,109.61,25.38)
        self.assertEqual(attack(21,291,missed),0)
        self.assertEqual(attack(22,291,missed),route.LEFT)
        self.assertEqual(attack(22,291,(31.2,110.1,25.36)),0)
        self.assertEqual(attack(22,291,(30.53,109.61,28.5)),0)
        self.assertEqual(attack(22,301,missed),route.UP)
        self.assertEqual(attack(22,316,missed),route.JUMP)
        self.assertEqual(attack(22,291,missed,(2,384)),0)
        self.assertEqual(attack(23,301,(30.46,109.43,25.85)),0)
        self.assertEqual(attack(23,305,missed),route.LEFT)
        self.assertEqual(attack(23,311,(30.96,109.6,25.38)),0)
        self.assertEqual(attack(23,317,missed),route.UP)
        self.assertEqual(attack(23,340,missed),route.JUMP)
        self.assertEqual(attack(23,305,missed,(2,384)),0)

    def test_continuous_cage_entry_keeps_the_diagonal_on_a_short_jump(self):
        for revision,x,course in ((22,30.05,route.UP),(23,30.05,route.UP|route.LEFT),
                                  (23,30.37,route.UP)):
            pilot=route.Pilot(revision=revision,p2_rescue=True,second_cage=True)
            path=pilot.lum.downstream
            path.index=len(path.path)-1
            for dx in (0,.23):
                mask=path.step(pilot,(x+dx,112.44,26.01),(1,128),[4,16252928,route.GATE_BIT])
                self.assertEqual(mask,course|route.FIRE)

    def shelf_hover(self,revision,heading=-5.722):
        pilot=route.Pilot(learn_entry=True,revision=revision,p2_rescue=True,second_cage=True)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="south_shelf")
        path.detoured.add(47)
        path.heading=heading
        path.glide_start=41
        path.age=107
        def step(pos):
            return path.step(pilot,pos,[1,128],[3,15204352,route.GATE_BIT])
        return path,step

    def test_shelf_camera_turn_and_stationary_hang_keep_revision20_replay(self):
        # traversal-q3j4leqf: the camera turned during the last part of
        # the glide. The old diagonal eventually steered away from the lip.
        old,legacy=self.shelf_hover(20)
        new,current=self.shelf_hover(21)
        before=(-67.593,214.747,2.665)
        self.assertEqual(legacy(before),current(before))
        self.assertFalse(new.shelf_axis)
        hover=(-67.593,214.499,2.465)
        self.assertEqual(legacy(hover),26)
        self.assertEqual(current(hover),route.UP|route.JUMP)
        self.assertFalse(old.shelf_axis)
        self.assertTrue(new.shelf_axis)
        old.age=new.age=169
        snap=(-64.50,208.75,-1.53)
        hang=(-64.50,208.75,-1.91)
        self.assertEqual(current(snap),route.UP|route.JUMP)
        self.assertEqual(legacy(snap),26)
        self.assertIn(route.FIRE,[legacy(hang) for _ in range(55)])
        self.assertEqual([current(hang) for _ in range(55)],
                         [route.UP|route.JUMP]*25+[route.UP]*30)
        self.assertEqual(new.path[new.index][0],"south_shelf")

    def test_shelf_mantle_still_requires_a_stable_landing(self):
        # five-lum-restored-_rtwzvb6: other side of the same ledge.
        path,step=self.shelf_hover(21,-1.069)
        self.assertEqual(step((-67.01,214.46,2.25)),route.UP|route.JUMP)
        path.age=196
        self.assertEqual(step((-67.04,208.76,-1.92)),route.UP)
        for i in range(1,24):
            step((-67.04+i*.03,208.76-i*.06,-1.92+i*.08))
        self.assertEqual(path.path[path.index][0],"south_shelf")
        for _ in range(3):
            step((-66.35,207.39,-.08))
        self.assertEqual(path.path[path.index][0],"tunnel")
        self.assertEqual(step((-66.35,207.39,-.15)),route.UP)

    def test_shelf_missed_grab_retries_once_without_repeating_lum_detour(self):
        path,step=self.shelf_hover(21)
        shelf=path.index
        fall=(-63.28,209.34,-4.04)
        self.assertEqual(step(fall),0)
        self.assertEqual(path.path[path.index][0],"north_shelf")
        self.assertEqual((path.age,path.air,path.glide_start,path.progress),(0,0,None,None))
        self.assertIn(47,path.detoured)
        path.index=shelf
        self.assertFalse(step((-70,225,-.9))&route.JUMP)
        self.assertTrue(step((-68,221.9,-.9))&route.JUMP)
        path.age=180
        step(fall)
        self.assertEqual(path.index,shelf)

    def test_restored_p2_retries_cage_and_walks_outside_before_reentering_marker(self):
        pilot=route.Pilot(learn_entry=True,revision=20,p2_rescue=True,second_cage=True,restored=True)
        path=pilot.lum.downstream
        def step(pos,word=route.LUM_BIT,scene=0):
            return pilot.controls("learn_10",scene,[pos]*4,reward=[1,128],lum=[0,word,0])
        self.assertEqual(step(route.CAGE_GRILLE,0,123),(0,)*4)
        self.assertEqual(step((-15,293,-9),0),(0,route.UP|route.LEFT,0,0))
        x,y,z=route.CAGE_GRILLE
        # Keep moving to avoid the independent stationary-prompt retry.
        shots=[step((x+.03*i,y,z))[1]&route.FIRE for i in range(50)]
        self.assertEqual(shots,[route.FIRE]*7+[0]*35+[route.FIRE]*7+[0])
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="checkpoint")
        x,y,z=route.CHECKPOINT
        self.assertEqual(step((x,y,z)),(0,route.UP,0,0))
        self.assertEqual(step((x,y-2.6,z)),(0,route.DOWN,0,0))
        for _ in range(25):
            self.assertEqual(step((x,y,z)),(0,)*4)
        self.assertEqual(path.path[path.index][0],"second_cage")

    def test_resume_requires_native_repeat_and_distinct_new_grant_on_wire_clock(self):
        rows=[f"LEVEL {t+3811} {t+1500} Learn_10" for t in range(1,51)]
        clocks=resume.level_clocks(rows,3812,3861)
        events=["CAGE_RULE Learn_10 1505 78 2 4 2 1","CAGE_REPEAT Learn_10 1505 78 840 1",
                "CAGE_RULE Learn_10 1520 64 5 4 2 0","CAGE_GRANT Learn_10 1520 64 841 128 384 1 2"]
        rewards={t:([1,128] if t<3831 else [2,384]) for t in clocks.values()}
        self.assertEqual(resume.cage_contacts(events,clocks,rewards,True),(3816,3831))
        for bad in (events[1:],events[2:],events[:-1],events+events[1:2],
                    [events[0].replace("2 4","3 4"),*events[1:]],
                    [events[0],events[1].replace("1505","1504"),*events[2:]],
                    events[:3]+[events[3].replace("1 2","2 3")]):
            with self.assertRaises(RuntimeError):
                resume.cage_contacts(bad,clocks,rewards,True)
        for tick,value in ((3816,[2,128]),(3831,[3,384]),(3861,[2,128])):
            with self.assertRaises(RuntimeError):
                resume.cage_contacts(events,clocks,{**rewards,tick:value},True)
        with self.assertRaises(RuntimeError):
            resume.level_clocks(rows[:5]+rows[6:],3812,3861)

    def test_camera_diagnostic_is_opt_in(self):
        pivot=(15.75,302.50)
        self.assertEqual(route.around_camera((22,301),route.FIRST_CAGE,pivot),route.DOWN|route.LEFT)
        self.assertEqual(route.around_camera((16,306),route.FIRST_CAGE,pivot),route.LEFT)
        self.assertEqual(route.around_camera((0,300),route.FIRST_CAGE,pivot),route.UP)
        with self.assertRaises(RuntimeError):
            route.Pilot(camera_bypass=True)
        self.assertFalse(route.Pilot(p2_rescue=True).camera_bypass)

    def test_all_guides_need_typed_pages_votes_and_movement(self):
        from campaign.compile_events import GUIDES
        guides=[]
        frames=[]
        votes=[]
        for actor in (54,79,63):
            tag,_,count=GUIDES[actor]
            start=len(frames)+1
            tokens=[tag | i<<24 | i for i in range(1,count+1)]
            guides.append(dict(actor=actor,begin=start,end=start+count,tokens=tokens,tagged=True))
            votes.extend(tokens)
            for scene in tokens+[0,0]:
                pos=(0,0,0) if len(frames)<start+count else (3,0,0)
                frames.append([len(frames)+1,"learn_10",scene,[pos]*4,
                               [0,0 if scene else 1,0,0],[0]*4])
        peers=[votes[:] for _ in range(4)]
        self.assertEqual([g["pages"] for g in route.guide_votes(guides,peers,frames,True)],[9,7,3])
        with self.assertRaises(RuntimeError):
            route.guide_votes(guides,peers,frames,False)
        self.assertIsNone(route.guide_votes(guides,peers,frames,False,False)[-1]["movement"])
        peers[-1].pop(11)
        with self.assertRaises(RuntimeError):
            route.guide_votes(guides,peers,frames,True)

    def test_second_route_requires_grille_evidence_and_unbroken_descent(self):
        player=route.Pilot(learn_entry=True,second_cage=True)
        downstream=player.lum.downstream
        x,y,z=route.CAGE_GRILLE
        before=(x,y,z+.3)
        below=(x,y,z-2.1)
        closed=[0,route.LUM_BIT,0]
        opened=[0,route.LUM_BIT,route.GATE_BIT]
        downstream.step(player,below,[1,128],closed)
        self.assertEqual(downstream.index,0)
        downstream.step(player,before,[1,128],opened)
        downstream.step(player,below,[1,128],opened)
        self.assertEqual(downstream.index,1)
        frames=[[i+1,"learn_10",0,[(x,y,z+.3-.4*i)]*4,[0]*4,[0]*4] for i in range(9)]
        self.assertEqual(route.gate_passage(frames,1,2,9),7)
        for delta in ((x+10,y,z-1),below):
            bad=deepcopy(frames)
            bad[2][3][1]=delta
            with self.assertRaises(RuntimeError):
                route.gate_passage(bad,1,2,9)
        downstream.step(player,below,[1,128],[0,0,0])
        self.assertEqual(player.stop,"lost previous rescue ownership")

    def test_second_receipt_preserves_first_and_both_counter_edges(self):
        ticks=[[t,[[255,0] if t<40 else [0,128] if t<80 else [1,384]]*4] for t in range(1,121)]
        def replay():
            return route.reward_receipt(map(json.dumps,ticks),allow_second=True)
        proof=replay()
        self.assertEqual((proof["grant"],proof["after"],proof["second"],proof["final"]),(40,0,80,1))
        for malformed in ([1,256],[0,384],[1,128]):
            ticks[79][1]=[malformed]*4
            with self.assertRaises(RuntimeError):
                replay()

    def test_revision4_bank_requires_stable_landing_and_retries_sideways_slide(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=4)
        downstream=pilot.lum.downstream
        self.assertEqual(route.Pilot(second_cage=True,revision=3).lum.downstream.path[2][0],
                         "river_bend")
        downstream.index=2
        downstream.heading=0.
        def jump(pos):
            return bool(downstream.step(pilot,pos,[1,128],[0,route.LUM_BIT,route.GATE_BIT])&
                        route.JUMP)
        origin=downstream.path[2][1]
        x,y,z=origin
        for i in range(5):
            jump((x,y,z+.25*i))
        self.assertEqual(downstream.index,2)
        for _ in range(4):
            jump(origin)
        self.assertEqual(downstream.index,3)
        self.assertTrue(jump(origin))
        downstream.air=0
        downstream.progress=None
        jumps=[jump((x+.1*(-1)**i,y,z+1.9)) for i in range(45)]
        self.assertTrue(any(jumps))
        self.assertEqual(downstream.still,0)

    def test_river_requires_consecutive_matching_grounded_samples(self):
        frames=[(t,"learn_10",0,[None,[t,0,0]],[0,1],None) for t in range(1,8)]
        rows=[f"MOVE1 {t} 2 3 Learn_10 1 31 1 0 1 1 {t-1} 0 0".split()
              for t in range(2,8)]
        goals=[("bridge",(2,0,0),1.2),("bank",(5,0,0),1.2)]
        def verify(samples):
            return route.river_passage(frames,samples,2,goals)
        self.assertEqual(verify(rows),{"bridge":2,"bank":5})
        with self.assertRaisesRegex(RuntimeError,"Missing P2"):
            verify(rows[:2]+rows[3:])
        for field,value,error in ((3,"4","actor"),(7,"2","Unmatched"),
                                  (9,"0","waypoint"),(11,"13","Unmatched")):
            altered=[r.copy() for r in rows]
            altered[1][field]=value
            with self.assertRaisesRegex(RuntimeError,error):
                verify(altered)

    def test_third_guide_requires_isolated_entry_and_resumed_motion(self):
        guides=[dict(actor=54),dict(actor=79,release=20),dict(actor=63,release=55,movement=70)]
        status=dict(start_frame=40,seats=[dict(seat=1,owner=1,in_range=None),
                                          dict(seat=2,owner=2,in_range=39)])
        self.assertEqual(route.check_guide_guest(status,guides)["owner"],2)
        with self.assertRaisesRegex(RuntimeError,"start"):
            route.check_guide_guest(dict(status,start_frame=None),guides)
        with self.assertRaisesRegex(RuntimeError,"control"):
            route.check_guide_guest(status,guides[:2]+[dict(guides[2],movement=None)])
        status["seats"][0]["in_range"]=38
        with self.assertRaisesRegex(RuntimeError,"Ambiguous"):
            route.check_guide_guest(status,guides)

    def test_grab_requires_hover_and_unbroken_mantle_to_stable_ground(self):
        states={10:(0,22),11:(0,22),12:(0,20)}
        states.update({t:(4,28) for t in range(13,40)})
        states.update({t:(1,217) for t in range(40,43)})
        self.assertTrue(route.south_grab(states,10))
        bank=dict(states)
        bank[10]=bank[11]=(0,82)
        self.assertFalse(route.south_grab(bank,10))
        self.assertTrue(route.ledge_grab(bank,10,82))
        self.assertFalse(route.ledge_grab(states,10,82))
        for t in (10,12,15,28,40,42):
            bad=states.copy()
            del bad[t]
            self.assertFalse(route.south_grab(bad,10))

    def test_running_takeoff_delays_hover_and_wall_jump_releases_between_taps(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=9)
        path=pilot.lum.downstream
        path.heading=0.
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="south_shelf")
        def step(p):
            return path.step(pilot,p,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        for i in range(15):
            self.assertFalse(step((-70,225-i*.2,-.9)) & route.JUMP)
        taps=[bool(step((-70,222-i*.12,2))&route.JUMP) for i in range(40)]
        self.assertEqual(taps,[True]*30+[False]*7+[True]*3)
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="checkpoint")
        path.age=0
        self.assertEqual([step((21.4,152,-8)) for i in range(42)],
                         ([route.JUMP]*6+[0]*15)*2)

    def test_tunnel_pilot_waits_for_stable_takeoff_then_presses_twice(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=7)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="takeoff")
        path.heading=0.
        origin=path.path[path.index][1]
        def step(p):
            return path.step(pilot,p,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        for i in range(5):
            step((*origin[:2],origin[2]+.12*i))
        self.assertEqual(path.path[path.index][0],"takeoff")
        for _ in range(4):
            step(origin)
        self.assertEqual(path.path[path.index][0],"south_shelf")
        # Advance through the air so the independent stuck-input recovery
        # (which taps Fire after 45 stationary frames) does not activate.
        taps=[bool(step((origin[0],origin[1]-.12*i,origin[2]))&route.JUMP)
              for i in range(110)]
        self.assertEqual(taps,[True]*17+[False]*7+[True]*84+[False]*2)
        self.assertIsNone(pilot.stop)

    def test_open_floor_heading_survives_sideways_slide_at_entrance(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=16)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="shaft_mouth")
        path.course=route.UP
        def walk(pos):
            return path.step(pilot,pos,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        for i in range(20):
            walk((21.45,164-.15*i,-8.1))
        heading=path.entry_heading
        self.assertIsNotNone(heading)
        for i in range(20):
            walk((26-.15*i,156.4,-8.1))
        self.assertEqual(path.entry_heading,heading)
        self.assertEqual(walk((21.45,156.4,-8.1)),0)
        self.assertEqual(walk((21.45,155,-8.1)),route.UP)

    def test_side_entry_turns_on_foot_before_starting_wall_jumps(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=15)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="wall_jump")
        path.heading=1.1
        def walk(pos):
            return path.step(pilot,pos,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        masks=[walk((21.85,154.94,-8.02)) for _ in range(40)]
        self.assertTrue(all(mask in route.COMPASS for mask in masks))
        self.assertGreater(len(set(masks)),1)
        self.assertEqual(walk((21.45,152,-8.1)),0)
        self.assertEqual(walk((21.45,152,-8.1)),route.JUMP)

    def test_upper_lip_adjusts_after_camera_turn_and_waits_at_marker(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=14)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="checkpoint")
        def walk(pos):
            return path.step(pilot,pos,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        path.course=route.UP
        for i in range(9):
            self.assertEqual(walk((21.39,152+.1*i,22)),route.UP)
        self.assertEqual(walk((21.39,152.9,22)),route.DOWN)
        for _ in range(24):
            self.assertEqual(walk(route.CHECKPOINT),0)
        self.assertEqual(path.path[path.index][0],"checkpoint")
        self.assertEqual(walk(route.CHECKPOINT),0)
        self.assertEqual(path.path[path.index][0],"second_cage")

    def test_shaft_landing_needs_shared_motion_and_release_before_stable_feet(self):
        frames=[]
        rows=[]
        for t in range(1,35):
            point=[21.5,152,min(22,t-9)]
            held=16 if t in (3,10) else 0
            if frames:
                pos=frames[-1][3][1]
                rows.append(f"MOVE1 {t} 2 7 Learn_10 {held} 0 {held} 767 {int(t>=32)} 0".split()
                            +list(map(str,pos)))
            frames.append([t,"learn_10",0,[[],point],[0,held],[]])
        events=[(2,1),(31,0)]
        self.assertEqual(route.shaft_landing(frames,rows,events,7)["landing"],32)
        for bad in (rows[:-1],rows[:4]+rows[5:]):
            with self.assertRaises(RuntimeError):
                route.shaft_landing(frames,bad,events,7)
        with self.assertRaisesRegex(RuntimeError,"No stable"):
            route.shaft_landing(frames,rows,events[:1],7)
        frames[15][3][1][2]+=5
        with self.assertRaisesRegex(RuntimeError,"Unmatched"):
            route.shaft_landing(frames,rows,events,7)

    def test_shaft_alignment_requires_flat_motion_and_exact_grab_jump(self):
        state={10:(0,6,0),11:(0,0,0),22:(0,20,16),23:(0,4,16)}
        state.update({k:(0,20,0) for k in range(12,22)})
        def accepted(y=153.14,z=20.36,write=1):
            return route.shaft_alignment(10,(21.31,151.42,20.36),(21.43,y,z),state,{9:write})
        self.assertTrue(accepted())
        self.assertFalse(accepted(z=20.4))
        self.assertFalse(accepted(y=153.4))
        self.assertFalse(accepted(write=0))
        for key in (10,11,12,18,22,23):
            row=state.pop(key)
            self.assertFalse(accepted())
            state[key]=row
        state.update({8:(0,6,0),9:(0,0,0),10:(0,8,0),11:(0,8,0)})
        self.assertTrue(accepted())
        state.pop(9)
        self.assertFalse(accepted())

    def test_shaft_contact_rejects_transfers_skipped_releases_and_wrong_flags(self):
        rows=[s.split() for s in ("SHAFT 110 2 7 1 2 5 1","SHAFT 120 2 7 2 2 1 1",
                                  "SHAFT 130 2 7 2 1 2 0")]
        self.assertEqual(route.shaft_contacts(rows,100,7),[(110,1),(130,0)])
        for field,value in ((1,"109"),(2,"1"),(3,"9"),(4,"1"),(6,"0"),(7,"0")):
            bad=deepcopy(rows)
            bad[1][field]=value
            with self.assertRaises(RuntimeError):
                route.shaft_contacts(bad,100,7)
        with self.assertRaises(RuntimeError):
            route.shaft_contacts([],100,7)

    def test_shaft_counts_native_edges_for_the_same_guest_only(self):
        with tempfile.TemporaryDirectory() as name:
            folder=Path(name)
            log=folder/"test.movement.log"
            def sample(t,keys,x=21.4,owner=2):
                return f"MOVE1 {t} 2 {owner} Learn_10 0 0 {keys} 767 1 4 {x} 152 -7.5\n"
            rows=[sample(9,0),sample(10,16),sample(11,16),sample(12,0),sample(13,16),
                  sample(14,0,50),sample(15,16)]
            log.write_text("".join(rows))
            self.assertEqual(route.shaft_attempt(folder,8,2),
                             dict(first=10,last=13,presses=2,peak=-7.5))
            log.write_text("".join(rows[:2]+rows[3:]))
            with self.assertRaisesRegex(RuntimeError,"Missing shaft step"):
                route.shaft_attempt(folder,8,2)
            log.write_text("".join(rows+[sample(16,0,owner=5)]))
            with self.assertRaisesRegex(RuntimeError,"Changed shaft actor"):
                route.shaft_attempt(folder,8,2)

    def test_third_guide_launch_uses_the_matching_actor_and_tick(self):
        frame=[300,"learn_10",0,[(100,0,0),(0,0,0)]]
        row="WORLD 300 12 -1 51 0 63,murfy,SDZ_MurfyAOJ,46,3,3,3,4,0"
        flight=[row.replace("300",str(t)) for t in range(300,461)]
        self.assertEqual(route.guide_flight(flight,frame,460),
                         dict(to_host=round((97**2+16)**.5,3),to_guest=5,arrival=5,prompt_delay=160))
        for rows in ([row,row],[row.replace("300","3000")],[row.replace("murfy","wrong")],
                     [row,flight[1].replace(",3,4,0",",100,4,0"),*flight[2:]],
                     [row.replace(",4,0",",nan,0")]):
            with self.assertRaises(RuntimeError):
                route.guide_flight(rows,frame,460)

    def test_shaft_approach_leaves_the_trigger_only_after_three_pages(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=12)
        path=pilot.lum.downstream
        path.index=next(i for i,row in enumerate(path.path) if row[0]=="last_guide")
        path.heading=2.3
        path.air=45
        def page(n):
            token=(0xe0000000|(n<<24)|n) if n else 0
            return pilot.lum.step(pilot,(17,190,-8),token,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
        self.assertEqual(page(1),0)
        with self.assertRaisesRegex(RuntimeError,"Skipped"):
            page(3)
        with self.assertRaisesRegex(RuntimeError,"Early"):
            page(0)
        for n in (1,2,2,3,3,0):
            self.assertEqual(page(n),0)
        self.assertEqual(path.path[path.index][0],"shaft_mouth")
        self.assertIsNone(path.heading)
        self.assertEqual(path.air,0)

    def test_only_the_distant_guide_gets_extra_flight_time(self):
        def wait(revision,name,age):
            pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=revision)
            path=pilot.lum.downstream
            path.index=next(i for i,row in enumerate(path.path) if row[0]==name)
            path.age=age
            path.step(pilot,(17,191,-8),[1,128],[0,route.LUM_BIT,route.GATE_BIT])
            return pilot.stop
        self.assertIsNone(wait(11,"last_guide",1500))
        self.assertEqual(wait(10,"last_guide",1500),"approach limit at last_guide")
        self.assertEqual(wait(11,"last_guide",3600),"approach limit at last_guide")
        self.assertEqual(wait(11,"checkpoint",1500),"approach limit at checkpoint")

    def test_far_bank_slide_retries_jump_only_when_forward_progress_stops(self):
        def attempts(revision,walk):
            pilot=route.Pilot(learn_entry=True,p2_rescue=True,second_cage=True,revision=revision)
            path=pilot.lum.downstream
            path.index=next(i for i,row in enumerate(path.path) if row[0]=="last_guide")
            path.heading=-2.65
            result=[]
            for t in range(125):
                p=(-44+t*.13,212,-8) if walk else (-44,212+.05*t,-8)
                mask=path.step(pilot,p,[1,128],[0,route.LUM_BIT,route.GATE_BIT])
                result.append(bool(mask & route.JUMP))
            return [i for i,held in enumerate(result) if held and not (i and result[i-1])]
        self.assertEqual(attempts(6,False),[32,102])
        self.assertEqual(attempts(6,True),[])
        self.assertEqual(attempts(5,False),[])

    def test_grille_rejects_missing_rows_teleports_and_late_crossing(self):
        with tempfile.TemporaryDirectory() as name:
            path=Path(name)/"host.world.log"
            def line(t,x):
                return f"WORLD {t} 1 1 1 0 77,Cage,SUN_Grille_Cage,46,0,0,{x},291.354,-10.824\n"
            rows=[line(t,-23.5+.05*t) for t in range(1,80)]
            path.write_text("".join(rows))
            self.assertEqual(route.grille_motion(path,1,65,79),3.9)
            for tick in (15,80):
                with self.assertRaises(RuntimeError):
                    route.grille_motion(path,1,tick,79)
            for alt in ("",line(25,-15),line(25,-23.5),line(25,float("nan"))):
                path.write_text("".join(rows[:24]+[alt]+rows[25:]))
                with self.assertRaises(RuntimeError):
                    route.grille_motion(path,1,65,79)

    def test_lum_contact_requires_p2_and_one_confirmed_native_key(self):
        events=["YELLOW Learn_10 6369 81 3 5 4","CONTACT Learn_10 6369 81 1 2 1 1 0 1",
                "KEYBIT 1399 43 0 4194304"]
        route.lum_contact(events,6369,2)
        for rows,tick,seat in ((events,6369,1),(events,6368,2),(events[:-1],6369,2),
                               (events+[events[1]],6369,2)):
            with self.assertRaises(RuntimeError):
                route.lum_contact(rows,tick,seat)

    def test_scene_stays_neutral_without_spending_movement_budget(self):
        pilot=route.Pilot(learn_entry=True,second_cage=True)
        for _ in range(2100):
            self.assertEqual(pilot.lum.step(pilot,route.CAGE_LUM,0xc1000001,None,None),0)
        self.assertIsNone(pilot.stop)
        self.assertEqual(pilot.lum.elapsed,0)

    def test_post_rescue_requires_shared_award_and_uses_same_driver(self):
        xyz=[(21,300,-7),(-20,291,-9),route.FIRST_CAGE,route.FIRST_CAGE]
        for cells in (0,128):
            pilot=route.Pilot(learn_entry=True,p2_rescue=True,cage_lum=True)
            pilot.p2_active=True
            pilot.attack=1
            pilot.elapsed=275
            keys=pilot.controls("learn_10",0,xyz,reward=[int(bool(cells)),cells],lum=[255,0,0])
            if cells:
                self.assertEqual(keys,(0,route.UP|route.LEFT|route.JUMP,0,0))
                self.assertIsNone(pilot.stop)
                self.assertEqual(pilot.controls("learn_10",0,xyz,reward=[1,128],
                                 lum=[0,route.LUM_BIT,0]),(0,0,0,0))
            else:
                self.assertEqual(keys,(0,0,0,0))
                self.assertIsNotNone(pilot.stop)

    def test_lum_receipt_requires_its_own_increment_and_distinct_grille(self):
        data={t:[255,0,0] if t<15 else [0,route.LUM_BIT,0] for t in range(1,51)}
        self.assertIsNone(route.lum_receipt(data,10)["grille"])
        data[16][2]=route.GATE_BIT
        self.assertEqual(route.lum_receipt(data,10)["grille"],16)
        for change in ({14:[255,0,route.GATE_BIT]}, {17:[1,route.LUM_BIT,0]},
                       {15:[0,0,0]}, {15:[255,route.LUM_BIT,0]}):
            with self.assertRaises(RuntimeError):
                route.lum_receipt({**data,**change},10)

    def test_p2_only_after_verified_guide_release(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True)
        xyz=[(20,300,-7),(29,296,-7),route.FIRST_CAGE,route.FIRST_CAGE]
        def step(scene=0):
            return pilot.controls("learn_10",scene,xyz)
        idle=(0,)*4
        self.assertEqual(step(1),idle)
        for _ in range(35):
            self.assertEqual(step(),idle)
        self.assertEqual(step(),(5,0,0,0))
        for page in range(1,10):
            token=0xa0000000 | page << 24 | (page+1)
            self.assertEqual(step(token),idle)
            self.assertEqual(step(token),idle)
        xyz[0]=route.FIRST_CAGE
        for _ in range(35):
            self.assertEqual(step(),idle)
        self.assertEqual(step(),(0,5,0,0))
        self.assertIsNone(pilot.attack)
        xyz[1]=(-14,291,-7)
        self.assertEqual(step(),(0,5|route.FIRE,0,0))
        self.assertTrue(all(not (a or c or d) for a,b,c,d in (step() for _ in range(280))))
        self.assertEqual(pilot.stop,"first cage attempt complete")

    def test_p2_refuses_early_release_skipped_pages_and_mirroring(self):
        xyz=[(21,300,-7)]*4
        for scene in (0,0xa3000004):
            pilot=route.Pilot(learn_entry=True,p2_rescue=True)
            pilot.controls("learn_10",1,xyz)
            pilot.controls("learn_10",0,xyz)
            pilot.controls("learn_10",0xa1000002,xyz)
            with self.assertRaises(RuntimeError):
                pilot.controls("learn_10",scene,xyz)
        with self.assertRaises(RuntimeError):
            pilot.controls("learn_10",0,xyz,True)

    def test_guest_steers_from_its_own_heading_in_all_quadrants(self):
        for change,expected in (((1,0),route.DOWN),((0,-1),route.RIGHT),
                                ((-1,0),route.UP),((0,1),route.LEFT)):
            pilot=route.Pilot(learn_entry=True,p2_rescue=True)
            pilot.course=route.UP
            x,y,z=route.FIRST_CAGE
            pilot.steer_guest((x+15-change[0],y-change[1],z),12)
            self.assertEqual(pilot.steer_guest((x+15,y,z),32),expected)

    def test_guest_keeps_productive_heading_at_water_exit(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True)
        pilot.course=route.DOWN
        # Observed P2 motion just before the old driver turned back into
        # the water. A real stall here gets one bounded jump, then release.
        pilot.steer_guest((18.1,302.2,-7.11),140)
        bank=(15.81,303.20,-7.10)
        self.assertEqual(pilot.steer_guest(bank,160),route.DOWN)
        for age in range(161,182):
            self.assertEqual(pilot.steer_guest(bank,age),route.DOWN)
        for age in range(182,198):
            self.assertEqual(pilot.steer_guest(bank,age),route.DOWN|route.JUMP)
        self.assertEqual(pilot.steer_guest(bank,198),route.DOWN)
        pilot.steer_guest((10,303,-7),199)
        self.assertIsNone(pilot.bank_progress)

    def test_require_a_single_shared_counter_and_ownership_edge(self):
        samples=[[t,[[255,0] if t<41 else [0,128] for _ in range(4)]] for t in range(1,82)]
        def replay():
            return route.reward_receipt(map(json.dumps,samples))
        self.assertEqual(replay()["grant"],41)
        samples[40][1][2]=[255,0]
        with self.assertRaises(RuntimeError):
            replay()
        samples[40][1]=[[1,128]]*4
        with self.assertRaises(RuntimeError):
            replay()
        del samples[40]
        with self.assertRaises(RuntimeError):
            replay()

    def test_steer_by_displacement_after_camera_change(self):
        pilot=route.Pilot(learn_entry=True)
        pilot.steer((21,291,-7),0)
        self.assertEqual(pilot.steer((21,293,-7),16),route.UP|route.LEFT)
        self.assertEqual(pilot.steer((19,293,-7),32),route.UP)
        self.assertEqual(pilot.steer((19,291,-7),48),route.UP|route.RIGHT)
        self.assertEqual(pilot.steer((19,291,-7),64),route.UP|route.RIGHT)

    def test_party_arrival_and_nine_prompts(self):
        start=80
        pages=list(range(7,25,2))
        votes=[[start]+[start+i for i in pages] for _ in range(4)]
        events=[["APPLIED","3","END_SCENE","3",str(start)]]
        for i in pages:
            events.append(["DIALOGUE",str(i+1),"BEGIN" if i==7 else "NEXT","54",str(start+i)])
            events.append(["EDGE",str(i+1),"Learn_10","54","23","32","0","4","11"])
        events.extend([["DIALOGUE","26","END","54",str(start+23)],
                       ["EDGE","26","Learn_10","54","23","32","0","11","5"],
                       ["EDGE","26","Learn_10","54","23","32","1","3","1"]])
        frames=[]
        for i in range(28):
            scene=start if i<2 else start+7+(i-7)//2*2 if 7<=i<25 else 0
            seat=(2 if i==27 else 0,0,0)
            pos=[seat]+([(15,0,0)]*3 if i<5 else [(0,0,0)]*3)
            frames.append([start+i,"learn_10",scene,pos,[int(i==27),0,0,0],[0]*4])
        self.assertEqual(route.tutorial(frames,events,votes)["votes"],36)
        later=events+[["DIALOGUE","27","BEGIN","79","451"]]
        self.assertEqual(route.tutorial(frames,later,[v+[451] for v in votes])["pages"],9)
        with self.assertRaises(RuntimeError):
            route.tutorial(frames,later,[v[:-1]+[451] for v in votes])
        p2=deepcopy(frames)
        for f in p2[25:]:
            f[3][0],f[3][1]=f[3][1],f[3][0]
            f[4][0],f[4][1]=f[4][1],f[4][0]
        self.assertEqual(route.tutorial(p2,events,votes,True)["votes"],36)
        p2[-1][4][3]=1
        with self.assertRaises(RuntimeError):
            route.tutorial(p2,events,votes,True)
        with self.assertRaises(RuntimeError):
            route.tutorial(frames,events[:-1],votes)
        with self.assertRaises(RuntimeError):
            route.tutorial(frames,events,votes[:3]+[votes[3][:-1]])
        frames[11][5][1]=32
        with self.assertRaises(RuntimeError):
            route.tutorial(frames,events,votes)
        frames[11][5][1]=0
        for f in frames[5:7]:
            f[3][-1]=(15,0,0)
        with self.assertRaises(RuntimeError):
            route.tutorial(frames,events,votes)

    def test_release_and_blocked_grille(self):
        pilot=opening()
        held=[pilot.command("jail_20",0,START) for _ in range(231)]
        self.assertEqual(held[:26],[1]*10+[33]*16)
        self.assertEqual(held[26:230],[1]*204)
        self.assertEqual(pilot.stop,"still at the grille")
        self.assertEqual(held[-1],0)

    def test_correct_during_approach(self):
        pilot=opening()
        for _ in range(26):
            pilot.command("jail_20",0,START)
        self.assertEqual(pilot.command("jail_20",0,(709.8,136,455)),9)
        self.assertEqual(pilot.command("jail_20",0,(711.1,138,455)),1)
        self.assertEqual(pilot.command("jail_20",0,(709,142,454)),1)

    def test_no_motion_between_visits_or_during_a_scene(self):
        pilot=opening()
        self.assertEqual(pilot.command("jail_20",0,(701,155,450)),1)
        self.assertEqual(pilot.command("jail_20",0,route.PIPE_END),0)
        for _ in range(100):
            self.assertEqual(pilot.command("learn_10",0,START),0)
        for _ in range(4):
            self.assertEqual(pilot.command("learn_10",115,START),0)
        for _ in range(35):
            self.assertEqual(pilot.command("learn_10",0,START),0)
        self.assertEqual(pilot.command("learn_10",0,(30.29,295.23,-7.3)),1)
        self.assertEqual(pilot.command("learn_10",0,(20,300,-7.3)),5)
        self.assertEqual(pilot.command("learn_10",0,(-14,291,-7.3)),33)
        with self.assertRaisesRegex(RuntimeError,"Unexpected visit"):
            pilot.command("jail_20",0,START)


class Capture(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder=Path(temp.name)
        self.logs=self.folder/"frames.jsonl"

    def test_p2_receipt_joins_controller_native_and_party_evidence(self):
        pilot=route.Pilot(learn_entry=True,p2_rescue=True)
        tokens=[0xa0000000 | page << 24 | (page+1) for page in range(1,10)]
        events=["VISIT 1 Learn_10", "APPLIED 3 END_SCENE 3 1"]
        for i,token in enumerate(tokens):
            events.extend([f"DIALOGUE {50+i} {'NEXT' if i else 'BEGIN'} 54 {token}",
                           f"EDGE {50+i} Learn_10 54 23 32 0 4 11"])
        events.extend([f"DIALOGUE 59 END 54 {tokens[-1]}", "EDGE 59 Learn_10 54 23 32 0 11 5",
                       "EDGE 59 Learn_10 54 23 32 1 3 1"])
        events.extend(f"EDGE 130 Learn_10 78 27 36 0 {a} {b}"
                      for a,b in ((5,3),(3,7),(7,8),(8,4)))
        (self.folder/"party.trace").write_text("\n".join(events)+"\n")
        timeline=[f"LEVEL {t} {t} Learn_10" for t in range(1,171)]
        timeline.extend(["CAGE_RULE Learn_10 130 78 5 4 2 0",
                         "CAGE_GRANT Learn_10 130 78 840 0 128 0 1"])
        (self.folder/"party.interaction.log").write_text("\n".join(timeline)+"\n")
        (self.folder/"party.impact.log").write_text(
            "IMPACT Learn_10 129 78 27 36 CWRITE 10 2 1\n"
            "IMPACT Learn_10 130 78 27 36 CREAD 10 2 1\n")
        frames,rewards=[],[]
        held=(0,)*4
        for t in range(1,171):
            scene=1 if t<3 else tokens[t-50] if 50<=t<59 else 0
            p1=(20,300,-7)
            p2=(40,300,-7) if t<5 else p1 if t<98 else (-14,291,-7)
            xyz=(p1,p2,p2,p2)
            sent=pilot.controls("learn_10",scene,xyz)
            frames.append([t,"learn_10",scene,xyz,held,sent])
            held=sent
            rewards.append([t,[[0,0] if t<130 else [1,128]]*4])
        self.logs.write_text("\n".join(map(json.dumps,frames)))
        (self.folder/"rewards.jsonl").write_text("\n".join(map(json.dumps,rewards)))
        summary=dict(learn_entry=True,p2_rescue=True,follow=False,shared_ticks=170,
                     votes=[tokens]*4,dialogue=False,revision=3)
        (self.folder/"traversal.json").write_text(json.dumps(summary))
        proof=route.verify_p2_rescue(self.folder)
        self.assertEqual(proof["host"]["grant"],130)
        self.assertEqual(proof["tutorial"]["release"],59)
        frames[-1][-1]=(0,0,0,1)
        self.logs.write_text("\n".join(map(json.dumps,frames)))
        with self.assertRaises(RuntimeError):
            route.verify_p2_rescue(self.folder)

    def replay(self,diverge=False,restored=False):
        async def run():
            trial=route.Traversal(None,[])
            args=SimpleNamespace(port=5555)
            targets=[]
            def connect(addr,claim):
                client=SimpleNamespace(slot=len(targets)+1,send_extended=AsyncMock(),
                                       writer=SimpleNamespace(write=Mock(),drain=AsyncMock()))
                targets.append(client)
                return client
            tick=3811 if restored else 0
            trial.ticks=lambda: (tick,)*4
            async def wait(predicate,*_):
                nonlocal tick
                if predicate():
                    return
                tick+=1
                if restored:
                    for peer in trial.peers:
                        frame=Frame(tick,((-15,293,-9),)*4,trial.inputs,(0,)*4)
                        peer.samples[tick]=("learn_10",123 if tick>3814 else 0,frame)
                        peer.rewards[tick]=(1,128) if tick<3814 else (2,384)
                        peer.lum_receipts[tick]=(255,0,0)
                    self.assertTrue(predicate())
                    return
                level="jail_10" if tick<=10 else "jail_20" if tick<=100 else "learn_10"
                scene=1 if tick<=6 else 11 if 13<=tick<=20 else 101 if 103<=tick<=110 else 0
                pos=START if tick<=75 else route.PIPE_END if tick<=100 else (
                    (30-(tick-145)*.2,295,-7.3) if tick<=180 else (-14,291.5,-7))
                for seat,peer in enumerate(trial.peers,1):
                    frame=Frame(tick,(pos,)*4,trial.inputs,(0,)*4)
                    peer.samples[tick]=(level,scene if not (diverge and seat==4 and tick==90) else 22,frame)
                self.assertTrue(predicate())
            trial.wait=wait
            def peer(client,level):
                return SimpleNamespace(client=client,samples={},votes=[1,11,101],
                                       receive=asyncio.Event().wait)
            with patch.object(route.Client,"connect",AsyncMock(side_effect=connect)), \
                    patch.object(route,"StoryPeer",peer):
                try:
                    summary=await trial.drive(args,self.folder,False,learn_entry=restored,
                                              p2_rescue=restored,second_cage=restored,
                                              five_lums=restored,resume=3811 if restored else 0)
                finally:
                    for task in trial.tasks:
                        task.cancel()
                    await asyncio.gather(*trial.tasks,return_exceptions=True)
            (self.folder/"traversal.json").write_text(json.dumps(summary))
            if restored:
                self.assertEqual(summary["revision"],route.FIVE_LUM_REVISION)
                self.assertEqual((summary["resume"],summary["rescue"],summary["shared_ticks"]),
                                 (3811,3814,4033))
                rewards=route.read_receipts(self.folder/"rewards.jsonl")
                lums=route.read_receipts(self.folder/"lum.jsonl")
                self.assertEqual(list(rewards),list(range(3812,4034)))
                self.assertEqual(list(lums),list(rewards))
                resume.replay(self.folder,summary,rewards,lums)
                frames=list(map(json.loads,self.logs.read_text().splitlines()))
                self.assertEqual(frames[0][-1],[0,route.UP|route.LEFT,0,0])
                self.assertTrue(all(not any(f[-1]) for f in frames[2:]))
                frames[0][-1][2]=route.FIRE
                self.logs.write_text("\n".join(map(json.dumps,frames)))
                with self.assertRaisesRegex(RuntimeError,"Altered restored pilot"):
                    resume.replay(self.folder,summary,rewards,lums)
                return
            self.assertEqual(summary["stop"],"first cage attempt complete")
            self.assertTrue(any(call.args==(33,) for call in targets[0].send_extended.await_args_list))
            for other in targets[1:]:
                self.assertTrue(all(call.args==(0,) for call in other.send_extended.await_args_list))
        asyncio.run(run())

    def test_fourth_socket_disagreement_fails_before_exit(self):
        with self.assertRaisesRegex(RuntimeError,"Party disagreement at 90"):
            self.replay(True)

    def test_four_peer_restart_begins_after_cp2_and_observes_second_scene(self):
        self.replay(restored=True)

    def test_proof_uses_wire_boundary_and_local_scene_edges(self):
        self.replay()
        maps=["Jail_10","Jail_20","Learn_10"]
        campaign=Campaign(self.folder/"campaign.json",maps,maps[0])
        campaign.advance(maps[1])
        campaign.advance(maps[2])
        (self.folder/"1.trace").write_text("VISIT 1 Jail_10\nBOUNDARY 10 EXIT jail_20 0\n")
        jail=self.folder/"2.trace"
        script=("VISIT 1 Jail_20\nAUTO 10 END_SCENE 15 11\n"
                "EDGE 60 Jail_20 28 17 21 0 2 3\nEDGE 71 Jail_20 18 13 14 0 3 4\n"
                "BOUNDARY 100 EXIT learn_10 0\n")
        jail.write_text(script)
        intro=("VISIT 1 Learn_10\nAPPLIED 1 SCENE 3 101\n"
               "EDGE 11 Learn_10 49 20 29 0 4 2\nAPPLIED 11 END_SCENE 3 101\n")
        learn=self.folder/"3.trace"
        learn.write_text(intro)
        with patch("builtins.print"):
            receipt=route.verify(self.folder)
            self.assertEqual((receipt["grille"],receipt["pipe"],receipt["saved"]),(70,76,"Learn_10"))
            for bad in (intro.replace(" 49 "," 48 "),intro.replace("3 101","3 100"),
                        intro.replace(" 11 "," 10 "),intro.replace("END_SCENE","SCENE")):
                learn.write_text(bad)
                with self.assertRaises(RuntimeError):
                    route.verify(self.folder)
            learn.write_text(intro)
            for bad in (script.replace(" EXIT "," TEST_EXIT "),script.replace("EDGE 60","EDGE 30"),
                        script.replace(" 18 13 14 "," 19 13 14 "),script.replace("BOUNDARY 100","BOUNDARY 90")):
                jail.write_text(bad)
                with self.assertRaises((ValueError,RuntimeError)):
                    route.verify(self.folder)


if __name__=="__main__":
    unittest.main()
