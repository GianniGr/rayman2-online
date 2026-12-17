"""No engine launch. Validate movement, post-hit proof and false positives."""
import json
import asyncio
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest.mock import AsyncMock

if __package__:
    from .p2_combat_live import TARGETS, SPACE, defeat_evidence, spider_hit_tick, spider_defeat, close_spider, command, evidence, sample, water_pirate
else:
    from p2_combat_live import TARGETS, SPACE, defeat_evidence, spider_hit_tick, spider_defeat, close_spider, command, evidence, sample, water_pirate


from qa.projectile_heading import launch_yaw, expect_motion
from qa.guardian_input_audit import SendJournal, audit_report
from net.client import Client
from qa.p2_combat_live import (ANCHOR, WEST_ANCHOR, guardian_catch_evidence, guardian_loop,
                               guardian_track, guardian_track_evidence, guardian_takeoff, receive)


class SpiderVisitTests(unittest.IsolatedAsyncioTestCase):
    async def test_four_peer_capture_ignores_partially_active_frames(self):
        messages=[]
        for t,active in [(1,3),(2,7),(3,15)]:
            messages.extend([f"ACTIVE {t} {active}",f"KEYS {t} 0 32 0 0",f"STATE {t} 0 0 1 1 11 22 33",
                             f"WORLD {t} 12 12 1 0 16,araignee,ARG_Araignee,110,15,15,14,25,33"])
        peer=SimpleNamespace(receive=AsyncMock(side_effect=messages+[EOFError]))
        frames={}
        await receive(peer,frames,TARGETS["GLob_30"],active=15)
        self.assertEqual(list(frames),[3])

    async def test_only_destination_world_stops_defeat_probe(self):
        closed=asyncio.Event()
        destination="12,World,LevelMapmonde,78,0,0,0,0,0"
        messages=["WORLD 1 0 0 1 0 "+destination.replace("12,","112,"),
                  "WORLD 2 0 0 1 0 "+destination.replace("Mapmonde","MapmondeOther"),
                  "WORLD 3 0 0 1 0 "+destination,EOFError]
        peer=SimpleNamespace(receive=AsyncMock(side_effect=messages))
        await receive(peer,{},TARGETS["GLob_30"],stop_at_map=closed)
        self.assertTrue(closed.is_set())
        self.assertEqual(peer.receive.await_count,3)
        peer=SimpleNamespace(receive=AsyncMock(side_effect=messages))
        await receive(peer,{},TARGETS["GLob_30"])
        self.assertEqual(peer.receive.await_count,4)


class GuardianInputTests(unittest.IsolatedAsyncioTestCase):
    async def test_input_audit_keeps_wire_commands_and_excludes_secrets(self):
        messages=[]
        writer=SimpleNamespace(write=messages.append,is_closing=lambda:False,drain=AsyncMock())
        peer=Client(SimpleNamespace(at_eof=lambda:False),writer,1)
        peer.last[b"WORLD"]=100
        peer.token=b"PRIVATE_RESUME_TOKEN"
        journal=SendJournal(iter([11,12,13,14]).__next__)
        await journal.send(peer,18,101)
        writer.drain.side_effect=ConnectionError("private message")
        with self.assertRaises(ConnectionError):
            await journal.send(peer,2,102)
        self.assertEqual(messages,[b"INPUTX 1 18\n",b"INPUTX 2 2\n"])
        with tempfile.TemporaryDirectory() as work:
            path=Path(work)
            journal.save(path)
            self.assertEqual((path/"send.input.log").read_text().splitlines(),[
                f"GUARDIAN 1 {path.name} Helic_30 INPUTX","SEND 11 12 1 1 18 101 100 DRAIN",
                "SEND 13 14 1 2 2 102 100 FAILED"])

    async def test_only_wake_for_northern_frames_with_both_poses_and_hp(self):
        msgs=[]
        for t in (2149,2150,2151):
            msgs.extend((f"ACTIVE {t} 3",f"KEYS {t} 18 2 0 0",f"STATE {t} 1 2 3 1 4 5 6",
                         f"WORLD {t} {0 if t==2151 else 3} 12 1 0 14,garde_tfeu,STN_fayagwod,46,32,45,7,8,9"))
        frames={}
        updates=[]
        wake=SimpleNamespace(set=lambda:updates.append(next(reversed(frames))))
        peer=SimpleNamespace(receive=AsyncMock(side_effect=msgs+[EOFError]))
        await receive(peer,frames,TARGETS["Helic_30"],include_primary=True,party_hp=True,
                      updated=wake,wake_from=2150)
        self.assertEqual(updates,[2150,2151])
        self.assertEqual(frames[2149][4:],((4,5,6),(7,8,9),(1,2,3),[3,12]))
        self.assertEqual(frames[2151][7],[0,12])

    async def test_loop_alone_keeps_individual_clip_ids(self):
        messages=["ACTIVE 2218 3",f"KEYS 2218 2 2 0 0 0 0 0 0 {124*65536+10} {2*65536+3} 0 0",
                  "STATE 2218 17.5 4.9 -55.1 1 24.2 0.1 -55.1",
                  "WORLD 2218 6 12 1 0 14,garde_tfeu,STN_fayagwod,46,32,45,7,8,9"]
        for loop,length in ((True,9),(False,8)):
            frames={}
            peer=SimpleNamespace(receive=AsyncMock(side_effect=messages+[EOFError]))
            await receive(peer,frames,TARGETS["Helic_30"],include_primary=loop,party_hp=True)
            self.assertEqual(len(frames[2218]),length)
            if loop:
                self.assertEqual(frames[2218][8],(124,2))


class GuardianInputAuditTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path=Path(tmp.name)
        (self.path/"host.trace").write_text("VISIT 1 Helic_30\n")
        self.boundary={"tick":103}

    def capture(self,fault):
        host=[]
        peers={}
        sends=SendJournal(lambda:0)
        relay=[]
        polls=[]
        for index,t in enumerate((101,102,103,104),1):
            base=index*100
            keys=[0 if t in (102,104) else 18,18]
            host.extend((f"KEYS {t} {keys[0]} {keys[1]} 0 0",f"LIFE {t} 0 0",
                         f"OWNERS {t} 1 2 0 0",f"SCENE {t} 0",f"WORLD {t} 12 12 1 0"))
            peers[t]=keys+[45,45]
            for seat in (1,2):
                abnormal=t==102 and seat==1
                mask=0 if abnormal and fault=="OK" else 18
                sends.rows.append((base,base+1,seat,index,mask,t-1,t-1,"DRAIN"))
                relay.append(f"RECV {base+2} {seat} {seat} {index} {mask} {t-1} 0 OK")
                relay.append(f"COMMIT {base+3} {seat} {seat} {index} {mask} {t-1} 0 OK")
                reason=fault if abnormal else "OK"
                if reason=="RELEASE":
                    relay.append(f"COMMIT {base+4} 1 1 0 0 101 0 EXPIRED")
                if reason in ("OPEN","IO","INVALID","RELEASE"):
                    raw="0 0 0 1"
                elif reason=="EXPIRED":
                    raw="1 0 18 15"
                else:
                    raw=f"{index} 0 {mask} 0"
                if reason!="MISSING":
                    polls.append(f"POLL {base+5} {seat} {raw} {reason} {13 if reason=='OPEN' else 0}")
            polls.append(f"FRAME {base+8} {t}")
        sends.save(self.path)
        (self.path/"host.world.log").write_text("\n".join(host))
        (self.path/"peers.json").write_text(json.dumps([peers,peers]))
        (self.path/"relay.input.log").write_text("\n".join(relay))
        (self.path/"native.input.log").write_text("\n".join(polls))
        return audit_report(self.path,self.boundary,record=True)

    def test_isolated_asymmetry_requires_eligible_frames_in_the_same_visit(self):
        for reason,expected in (("OK","sender_zero"),("OPEN","mailbox_open"),("IO","mailbox_io"),
                                ("INVALID","mailbox_invalid"),("MISSING","missing_poll"),
                                ("RELEASE","relay_expired"),("EXPIRED","native_expired")):
            with self.subTest(reason=reason):
                report=self.capture(reason)
                self.assertTrue(report["available"],report)
                self.assertEqual((report["eligible_frames"],report["isolated_frames"]),(3,1))
                event,=report["events"]
                self.assertEqual((event["tick"],event["keys"]),(102,[0,18]))
                self.assertEqual(event["seats"][0]["classification"],expected)
                self.assertEqual(event["seats"][1]["classification"],"matched")
                self.assertEqual(event["seats"][1]["received_ns"],202)
                self.assertEqual(event["category"],"different_requests" if reason=="OK" else expected)
                self.assertEqual(report["recovered_open_by_seat"],{})
                if reason=="OPEN":
                    self.assertEqual(event["seats"][0]["last_published_command"]["send_ns"],200)
                before=(self.path/"input-audit.json").read_bytes()
                self.assertEqual(report,audit_report(self.path,self.boundary))
                self.assertEqual(before,(self.path/"input-audit.json").read_bytes())

    def test_recovered_native_open_keeps_its_final_status(self):
        self.capture("EXPIRED")
        path=self.path/"native.input.log"
        path.write_text(path.read_text().replace("EXPIRED 0","EXPIRED 13").replace("OK 0","OK 13"))
        report=audit_report(self.path,self.boundary,record=True)
        self.assertEqual(report["events"][0]["seats"][0]["classification"],"native_expired")
        self.assertEqual(report["recovered_open_by_seat"],{"1":3,"2":3})
        self.assertEqual(report["poll_observations"][0]["classification"],"matched")
        self.assertEqual(report["poll_observations"][0]["tick"],101)

    def test_disconnect_attempts_do_not_count_as_sends(self):
        self.capture("OPEN")
        path=self.path/"send.input.log"
        with path.open("a") as out:
            out.write("SEND 500 501 1 5 2 104 104 UNSENT\nSEND 501 502 2 5 2 104 104 UNSENT\n")
        report=audit_report(self.path,self.boundary,record=True)
        self.assertEqual((report["attempts"],report["sends"],report["unsent"]),(10,8,2))
        self.assertEqual(report["sends"],report["accepted"])

    def test_asymmetry_can_result_from_two_valid_different_sequences(self):
        self.capture("OK")
        path=self.path/"native.input.log"
        path.write_text(path.read_text().replace("205 2 2 0 18 0 OK","205 2 1 0 18 1 OK"))
        report=audit_report(self.path,self.boundary,record=True)
        self.assertEqual(report["asymmetry"],{"different_sequences":1})
        self.assertEqual(report["events"][0]["seats"][1]["source_tick"],100)

    def test_missing_and_mixed_captures_are_inconclusive(self):
        self.assertFalse(audit_report(self.path,self.boundary)["available"])
        self.capture("OPEN")
        native=self.path/"native.input.log"
        native.write_text(native.read_text().replace("OPEN","INVALID"))
        self.assertFalse(audit_report(self.path,self.boundary)["available"])
        send=self.path/"send.input.log"
        send.write_text(send.read_text().replace(self.path.name,"other-session"))
        self.assertFalse(audit_report(self.path,self.boundary,record=True)["available"])


class MotionEvidenceTests(unittest.TestCase):
    def test_shooter_velocity_and_reverse_clamp(self):
        for yaw, vx, vy, measured in [(101.5741,6.63114,-1.20480,87.52602),
                                      (40.38025,4.1226,6.1899,44.01902),
                                      (110.52795,0,0,110.52795)]:
            angle=launch_yaw(yaw,(0,0),(vx/60,vy/60))
            self.assertAlmostEqual(angle,measured,delta=.003)

    def test_reject_inherited_teammate_speed(self):
        with tempfile.TemporaryDirectory() as work:
            folder=Path(work)
            (folder/"p.world.log").write_text("".join(
                f"STATE {t} {t} 0 0 1 4 5 6\n" for t in range(4)))
            samples=[dict(level="Water_10",tick=t,p1=81,p2=110.528,mask=32,
                          target_bearings=[],p1_clip=6,heading=100.048) for t in range(1,4)]
            with self.assertRaisesRegex(ValueError,"launch mismatch"):
                expect_motion(folder,samples)


class CombatEvidenceTests(unittest.TestCase):
    def setUp(self):
        directory=tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path=Path(directory.name)
        self.input=self.path/"peer.movement.log"
        self.input.write_text("MOVE1 156 2 2 Water_10 32 29439 32 767 0 1 11 22 33\n")
        self.hit=self.path/"combat.log"
        self.hit.write_text("COMBAT Water_10 170 86 crab 1 5 4 1 0 2\n")
        self.level="Water_10"
        self.parts={"STATE":"0 0 1 1 11 22 33".split(), "ACTIVE":["3"],
                    "KEYS":"0 32 0 0 0 0 0 0".split(),
                    "WORLD":"12 12 1 0 86,crab,MIC_Krab,110,5,5,14,25,33".split()}
        self.row=sample(self.parts,TARGETS[self.level])
        self.rows={156:self.row,171:(0,0,4,*self.row[3:])}

    def report(self):
        return evidence(self.path,[self.rows,self.rows.copy()],self.level)

    def test_guardian_catch_needs_eight_peer_confirmed_steps_toward_p2(self):
        trace=self.path/"host.trace"
        host=self.path/"host.world.log"
        log=self.path/"target.log"
        peers=self.path/"peers.json"
        edge="VISIT 1 Helic_30\nEDGE 10 Helic_30 14 11 13 0 2 6\n"
        trace.write_text(edge)
        targets="".join(f"TARGET Helic_30 {t} 14 garde_tfeu 2 400 100 -1 -1 2 2 0\n"
                        for t in range(10,18))
        log.write_text(targets)
        def capture(seat,dead=False,damage=False):
            x=2
            lines=[]
            rows={}
            for t in range(9,18):
                if t>=10:
                    x+=((12 if seat==2 else -18)-x)/15
                rows[t]=[0,33,45,45,[12,0,0],[x,0,0]]
                hp=[0 if dead else 9,9 if damage and t==17 else 12]
                if damage:
                    rows[t].extend(([-18,0,0],hp))
                lines.extend((f"STATE {t} -18 0 0 1 12 0 0",
                              f"WORLD {t} {hp[0]} {hp[1]} 1 0 14,garde_tfeu,STN_fayagwod,46,45,45,{x},0,0",
                              f"LIFE {t} {int(dead)} 0",f"OWNERS {t} 1 2 0 0",
                              f"SCENE {t} 0",f"KEYS {t} 0 33 0 0 0 0 0 0"))
            host.write_text("\n".join(lines))
            peers.write_text(json.dumps([rows,rows]))
            return guardian_catch_evidence(self.path,damage)
        self.assertTrue(capture(2)["passed"])
        self.assertEqual(capture(1)["reason"],"motion followed P1")
        log.write_text(targets.replace(" 400 "," -1 "))
        self.assertFalse(capture(2)["passed"])
        self.assertTrue(capture(2,dead=True)["passed"])
        self.assertEqual(capture(1,dead=True)["reason"],"motion followed P1")
        log.write_text(targets.split("TARGET Helic_30 17")[0])
        self.assertFalse(capture(2)["passed"])
        log.write_text(targets)
        for bad in (edge.replace("14 11","15 11"),edge+"BOUNDARY 14 WIPE Helic_30 0\n",
                    edge+"EDGE 15 Helic_30 14 11 13 0 6 2\n"):
            trace.write_text(bad)
            self.assertFalse(capture(2)["passed"])
        trace.write_text(edge)
        copies=json.loads(peers.read_text())
        del copies[1]["11"]
        peers.write_text(json.dumps(copies))
        with self.assertRaisesRegex(ValueError,"divergent peer"):
            guardian_catch_evidence(self.path)
        watch=self.path/"host.trace.ai"
        harm=self.path/"hurt.log"
        incoming=self.path/"incoming.log"
        sequence="".join(f"Helic_30 17 14 1 {op}\n" for op in (
            "eFunc_DistanceToPerso -1","eCond_Lesser 1","eProc_SetColliderType -1",
            "COLLIDER_TYPE 52","eProc_SetColliderVector -1","COLLIDER_VECTOR 0"))
        writes="INCOMING Helic_30 17 2 255 14 garde_tfeu STN_fayagwod 0 0 1\n"*2
        hurt="HURT Helic_30 17 2 12 9 65537 rayman YLT_RaymanModel\n"
        watch.write_text(sequence)
        incoming.write_text(writes)
        harm.write_text(hurt)
        log.write_text(targets.replace(" 100 "," 8 "))
        self.assertTrue(capture(2,damage=True)["passed"])
        for bad in (writes.replace(" 2 255"," 1 255"),writes*2,"",
                    writes+"INCOMING Helic_30 17 2 10 65539 boule_feu Alw_Feu_model 0 0 1\n"):
            incoming.write_text(bad)
            proof=capture(2,damage=True)
            self.assertTrue(proof["motion_passed"])
            self.assertFalse(proof["passed"])
        incoming.write_text(writes)
        for bad in ("",sequence.replace("TYPE 52","TYPE 51"),sequence.replace("Lesser 1","Lesser 0")):
            watch.write_text(bad)
            self.assertFalse(capture(2,damage=True)["passed"])
        watch.write_text(sequence)
        for bad in ("",hurt*2,hurt.replace(" 12 9 "," 12 8 "),hurt.replace("17 2 ","17 1 ")):
            harm.write_text(bad)
            self.assertFalse(capture(2,damage=True)["passed"])

    def guardian_death_capture(self,overlap=False):
        trace=self.path/"native.trace"
        trace.write_text("VISIT 1 Helic_30\nEDGE 10 Helic_30 14 11 13 0 2 6\n")
        # Native P2 DEATH precedes published LIFE and HP by one tick.
        contact=25
        collateral=contact+24 if overlap else None
        final=contact+104
        events=[]
        calls=[]
        world=[]
        targets=[]
        rows={}
        x=4
        for t in range(9,final+1):
            gap=(12-x)**2
            if overlap and t>contact:
                if t<=collateral:
                    targets.append(f"TARGET Helic_30 {t} 14 garde_tfeu 1 {8 if t==collateral else 200} -1 -1 -1 2 2 0")
                else:
                    targets.append(f"TARGET Helic_30 {t} 14 garde_tfeu 0 -1 -1 -1 -1 0 0 0")
            elif t>=10:
                targets.append(f"TARGET Helic_30 {t} 14 garde_tfeu 2 400 {gap} -1 -1 2 2 0")
                x+=(12-x)/15
            if t==contact or t==collateral or (not overlap and t>contact):
                seat=1 if t==collateral else 2
                events.extend([f"INCOMING Helic_30 {t} {seat} 255 14 garde_tfeu STN_fayagwod 0 0 1"]*2)
                calls.extend(f"Helic_30 {t} 14 1 {op}" for op in (
                    "eFunc_DistanceToPerso -1","eCond_Lesser 1","eProc_SetColliderType -1",
                    "COLLIDER_TYPE 52","eProc_SetColliderVector -1","COLLIDER_VECTOR 0"))
            if t==contact:
                events.append(f"INCOMING Helic_30 {t} 2 255 65537 rayman YLT_RaymanModel 2 1 1")
            if t==collateral:
                events.append(f"INCOMING Helic_30 {t} 1 255 1 rayman YLT_RaymanModel 1 1 1")
                (self.path/"hurt.log").write_text(f"HURT Helic_30 {t} 1 9 6 1 rayman YLT_RaymanModel\n")
            caught=overlap and t>=collateral
            p1_hp=6 if caught else 9
            p1_clip=143*65536+1+(t-collateral)//2 if caught else 0
            hp=0 if t==final else 12
            clip=143*65536+min(49,1+(t-contact)//2) if contact<=t<final-1 else 0
            rows[t]=[0,64,45,45,[12,0,0],[x,0,0],[-18,0,0],[p1_hp,hp]]
            world.extend((f"STATE {t} -18 0 0 1 12 0 0",
                          f"WORLD {t} {p1_hp} {hp} 1 0 14,garde_tfeu,STN_fayagwod,46,45,45,{x},0,0",
                          f"LIFE {t} {2 if t==final else 0} 0",f"OWNERS {t} 1 2 0 0",
                          f"SCENE {t} 0",f"KEYS {t} 0 64 0 0 0 0 0 0 {p1_clip} {clip}"))
        (self.path/"native.trace.ai").write_text("\n".join(calls))
        (self.path/"target.log").write_text("\n".join(targets))
        (self.path/"peers.json").write_text(json.dumps([rows,rows]))
        (self.path/"incoming.log").write_text("\n".join(events))
        (self.path/"native.life.log").write_text("DEATH 128 2\n")
        (self.path/"native.world.log").write_text("\n".join(world))
        return events,world

    def test_guardian_capture_needs_independent_reflex_and_death(self):
        events,world=self.guardian_death_capture()
        incoming=self.path/"incoming.log"
        native=self.path/"native.life.log"
        host=self.path/"native.world.log"
        def verify():
            return guardian_catch_evidence(self.path,death=True)["passed"]
        self.assertTrue(verify())
        self.assertFalse(guardian_catch_evidence(self.path,damage=True)["passed"])
        self.assertTrue(guardian_catch_evidence(self.path)["passed"])
        for bad in ("","DEATH 128 1","DEATH 127 2","DEATH 128 2\nDEATH 128 2"):
            native.write_text(bad)
            self.assertFalse(verify())
        native.write_text("DEATH 128 2\n")
        for bad in (events[:2]+events[3:],events+["INCOMING Helic_30 90 2 10 65539 boule_feu Alw_Feu_model 0 0 1"]):
            incoming.write_text("\n".join(bad))
            self.assertFalse(verify())
        incoming.write_text("\n".join(events))
        self.assertTrue(verify())
        for good,bad in (("LIFE 129 2","LIFE 129 1"),("WORLD 129 9 0","WORLD 129 9 12"),
                         ("9371651","9371653"),("9371697","0")):
            host.write_text("\n".join(world).replace(good,bad))
            self.assertFalse(verify())
        host.write_text("\n".join(world))
        self.assertTrue(verify())
        (self.path/"hurt.log").write_text("HURT Helic_30 78 2 12 0 65537 rayman YLT_RaymanModel\n")
        self.assertFalse(verify())

    def test_guardian_capture_distinguishes_missing_read_from_retarget(self):
        self.guardian_death_capture()
        log=self.path/"target.log"
        targets=log.read_text().splitlines()
        # A missing read interrupts the branch, but isn't a switch to P1.
        targets[26-10]="TARGET Helic_30 26 14 garde_tfeu 0 -1 -1 -1 -1 0 0 0"
        targets[27-10]="TARGET Helic_30 27 14 garde_tfeu 1 200 -1 -1 -1 0 2 0"
        log.write_text("\n".join(targets))
        proof=guardian_catch_evidence(self.path,death=True)
        self.assertFalse(proof["passed"])
        self.assertEqual(proof["tick"],26)
        self.assertNotIn("retarget_tick",proof)
        targets[28-10]="TARGET Helic_30 28 14 garde_tfeu 1 180 -1 -1 -1 2 2 0"
        log.write_text("\n".join(targets))
        proof=guardian_catch_evidence(self.path,death=True)
        self.assertFalse(proof["passed"])
        self.assertEqual((proof["tick"],proof["retarget_tick"],proof["retarget_seat"]),(26,28,1))
        self.assertNotIn("p1_capture_tick",proof)
        self.assertNotIn("p1_hp_tick",proof)

    def test_guardian_retarget_and_overlapping_capture_reject_real_p2_death(self):
        # gyxx92xm, relative to contact: retarget +1, P1 capture and
        # damage +24, native P2 death +103 and publication +104.
        self.guardian_death_capture(overlap=True)
        proof=guardian_catch_evidence(self.path,death=True)
        self.assertTrue(proof["motion_passed"])
        self.assertFalse(proof["passed"])
        self.assertEqual((proof["tick"],proof["retarget_tick"],proof["retarget_seat"]),(26,26,1))
        self.assertEqual((proof["p1_capture_tick"],proof["p1_hp_tick"]),(49,49))
        self.assertIn("retargeted P1 at tick 26",proof["reason"])
        self.assertIn("P1 capture clip 143 at tick 49",proof["reason"])
        self.assertIn("P1 HP 9 to 6 at tick 49",proof["reason"])

    def test_guardian_peer_divergence_is_not_host_collateral_damage(self):
        self.guardian_death_capture()
        peers=self.path/"peers.json"
        copies=json.loads(peers.read_text())
        copies[1]["49"][7][0]=6
        peers.write_text(json.dumps(copies))
        proof=guardian_catch_evidence(self.path,death=True)
        self.assertFalse(proof["passed"])
        self.assertEqual(proof["tick"],49)
        self.assertNotIn("p1_hp_tick",proof)
        self.assertNotIn("retarget_tick",proof)

    def test_guardian_requires_a_real_fall_and_matching_proximity_branch(self):
        row=(2,33,45,45,(0,0,0),(*ANCHOR,-53))
        self.assertEqual(guardian_track(600,row),(0,0))
        self.assertEqual(guardian_track(940,row),(18,18))
        self.assertEqual(guardian_track(1600,row),(2,1))
        turning=(*row[:5],(ANCHOR[0]+17,ANCHOR[1],-53))
        self.assertEqual(guardian_track(1600,turning),(2,1))
        for gap,mask in ((12.2,1),(10.5,33),(9,33),(8.2,1)):
            pose=(*row[:5],(ANCHOR[0]+gap,ANCHOR[1],-53))
            for tick in (1600,1620):
                self.assertEqual(guardian_track(tick,pose),(2,mask))
        distant=(*row[:5],(0,0,-53))
        self.assertEqual(guardian_track(1600,distant),(2,2))
        def jump(x,y):
            return guardian_track(1200,(*distant[:4],(x,y,-52),distant[5]))
        self.assertEqual(jump(21,-96),(18,18))
        self.assertEqual(jump(22.5,-95),(2,2))
        self.assertEqual(jump(25,-94),(22,22))
        self.assertEqual(jump(44,-82),(26,26))
        self.assertEqual(jump(44,-77),(18,18))
        rows={960:row,1080:row,1081:(2,1,32,*row[3:])}
        trace=self.path/"test.trace"
        watch=self.path/"test.trace.ai"
        contact="VISIT 1 Helic_30\nEDGE 1045 Helic_30 17 13 15 0 2 3\nEDGE 1080 Helic_30 17 13 15 0 3 5\n"
        edges=contact+"EDGE 1081 Helic_30 14 11 13 0 2 5\n"
        combat="COMBAT Helic_30 1081 14 garde_tfeu 1 45 32 13 0 0\n"
        self.hit.write_text(combat)
        calls=("Helic_30 1045 17 1 eCond_HitByCollider 1\n"
               "Helic_30 1080 17 2 eFunc_DistanceXYToPerso -1\n"
               "Helic_30 1080 17 2 eCond_Lesser 1\n"
               "Helic_30 1080 17 2 eProc_ChangeOneCustomBit -1\n"
               "Helic_30 1080 17 2 eProc_SetActionReturn -1\n"
               "Helic_30 1080 17 2 eProc_ChangeMyComport -1\n")
        def proof(e=edges,c=calls):
            trace.write_text(e)
            watch.write_text(c)
            return guardian_track_evidence(self.path,[rows,rows.copy()])["passed"]
        self.assertTrue(proof())
        with self.assertRaisesRegex(ValueError,"fresh guardian"):
            proof(edges.replace("VISIT 1 ","VISIT 2 "))
        with self.assertRaisesRegex(ValueError,"Ambiguous guardian"):
            proof(edges+edges)
        self.assertFalse(proof(contact))
        observed=guardian_track_evidence(self.path,[rows,rows.copy()])
        self.assertEqual(observed["object_contact"],1080)
        self.assertEqual(observed["guardian_hits"],[])
        for bad in ("15 11 13 0 2 5","14 11 14 0 2 5","14 11 13 1 2 5",
                    "14 11 13 0 1 5","14 11 13 0 2 6"):
            self.assertFalse(proof(edges.replace("14 11 13 0 2 5",bad)))
        for text in ("",combat*2,combat.replace("13 0 0","11 0 0"),combat.replace("1081","1082")):
            self.hit.write_text(text)
            self.assertFalse(proof())
        self.hit.write_text(combat)
        self.assertFalse(proof(c=calls.replace("ChangeOneCustomBit","SetActionReturn")))
        self.assertFalse(proof(edges.replace("3 5","3 6")))
        self.assertFalse(proof(c=calls.replace("Lesser 1","Lesser 0")))
        self.assertFalse(proof(c=calls.replace("HitByCollider 1","HitByCollider 0")))
        self.assertFalse(proof(c=calls.replace("17 2","16 2")))
        self.assertFalse(proof(edges+"BOUNDARY 1060 WIPE Helic_30 0\n"))
        self.assertFalse(proof(edges+"BOUNDARY 1080 WIPE Helic_30 0\n"))
        self.assertTrue(proof())
        missing=rows.copy()
        del missing[1081]
        self.assertFalse(guardian_track_evidence(self.path,[rows,missing])["passed"])
        mismatched=rows.copy()
        mismatched[1081]=row
        with self.assertRaisesRegex(ValueError,"Divergent guardian"):
            guardian_track_evidence(self.path,[rows,mismatched])
        rows[1080]=(2,1,*row[2:])
        rows[960]=(2,1,*row[2:])
        self.assertFalse(proof())
        rows[960]=(33,33,*row[2:])
        with self.assertRaisesRegex(ValueError,"P1 shooting"):
            proof()
        rows[960]=row
        rows[1080]=distant
        self.assertFalse(proof())

    def test_guardian_loop_first_legal_grounded_jump_on_each_lane(self):
        far=(23,0,-55.1)
        def pose(x,clip,mask=2,z=-55.1,hp=6):
            return (mask,2,32,45,far,(0,0,-53),(x,5,z),[hp,12],(clip,2))
        # ma3gm8_x left clip 124 at X 17.2. The old press at X 16.3
        # left only four ticks of rise before the next fireballs.
        rows={2221:pose(17.3,124),2222:pose(17.2,0),2223:pose(17,2),2224:pose(16.9,2),
              2225:pose(16.8,80,18,-54.7),2226:pose(16.7,80,18,-54.5),
              2268:pose(11.4,81,18,-51),2279:pose(9.9,81,2,-51)}
        def run(t):
            return guardian_loop(t,rows[t],rows)
        self.assertEqual(run(2221),(2,2))
        for t in range(2222,2227):
            self.assertEqual(run(t),(18,2))
        self.assertEqual(run(2268),(2,2))
        self.assertEqual(run(2279),(18,2))
        for bad in (pose(20,0),pose(17.2,0,z=-53),pose(17.2,0,hp=0),pose(17.2,127)):
            self.assertNotEqual(guardian_loop(2222,bad,{2221:rows[2221],2222:bad}),(18,2))
        self.assertEqual(guardian_loop(2222,rows[2222],{2222:rows[2222]}),(2,2))
        rows[2221]=pose(17.3,124,hp=0)
        self.assertEqual(run(2222),(2,2))
        # A late landing on the second lane must not trigger P1.
        def other(x,clip):
            return (2,2,32,45,(x,3,-55.1),(0,0,-53),far,[6,12],(2,clip))
        rows={2221:other(17.1,124),2222:other(17,2)}
        self.assertEqual(run(2221),(2,2))
        self.assertEqual(run(2222),(2,18))

    def test_guardian_impact_releases_jump_before_the_second_press(self):
        def sample(clip,z,held):
            return (held,2,32,45,(25,1,-55.1),(0,0,-53),(14.7,5.6,z),[3,12],(clip,2))
        rows={2287:sample(127,-54,18)}
        for t in range(2288,2292):
            rows[t]=sample(8,-54.3-(t-2288)*.25,2)
        for t in range(2292,2297):
            rows[t]=sample(215,-55.1,2)
        rows[2297]=sample(80,-55.1,18)
        for t in range(2287,2296):
            self.assertEqual(guardian_loop(t,rows[t],rows),(2,2))
        for t in (2296,2297):
            self.assertEqual(guardian_loop(t,rows[t],rows),(18,2))
        # A normal landing and the teammate's animation remain independent.
        rows[2287]=sample(82,-54,18)
        self.assertEqual(guardian_loop(2293,rows[2293],rows),(18,2))
        rows[2287]=sample(127,-54,18)
        for t in range(2293,2297):
            rows[t]=sample(1,-55.1,2)
        self.assertEqual(guardian_loop(2295,rows[2295],rows),(2,2))
        self.assertEqual(guardian_loop(2296,rows[2296],rows),(18,2))
        # Five floor samples split across a second descent cannot arm Jump.
        rows[2294]=sample(8,-55.1,2)
        rows[2297]=sample(2,-55.1,2)
        self.assertEqual(guardian_loop(2297,rows[2297],rows),(2,2))
        rows[2298]=sample(8,-54.4,2)
        self.assertEqual(guardian_loop(2298,rows[2298],rows),(2,2))

    def test_guardian_loop_independent_takeoff_and_life(self):
        # Replay a short section of the second gap. P1 took off at
        # 2394 and reached X -4 at +21. P2 here takes off later.
        rows={}
        for t in range(2393,2440):
            p1=(-4.27,6.46,-51.34) if t>2394 else (-1.54,6.92,-55.1)
            p2=(-4.74,3.92,-50.44) if t>2406 else (-.96,4.34,-55.1)
            rows[t]=(18 if 2394<=t<2407 or t>=2415 else 2,18 if 2406<=t<2421 else 2,
                     32,45,p2,(0,0,-53),p1,[3,12])
        self.assertEqual(guardian_takeoff(rows,2415,0),21)
        self.assertEqual(guardian_takeoff(rows,2415,1),9)
        self.assertEqual(guardian_loop(2415,rows[2415],rows),(2,18))
        self.assertEqual(guardian_loop(2421,rows[2421],rows),(2,2))
        self.assertEqual(guardian_loop(2422,rows[2422],rows),(18,2))
        self.assertEqual(guardian_loop(2434,rows[2434],rows),(18,18))
        rows[2421]=(*rows[2421][:7],[0,12])
        self.assertEqual(guardian_loop(2421,rows[2421],rows),(0,2))
        self.assertIsNone(guardian_takeoff(rows,2422,0))
        self.assertEqual(guardian_takeoff(rows,2422,1),16)

    def test_guardian_loop_second_shot_requires_east_loss(self):
        west=(2,1,32,45,(-55,-52,-39),(WEST_ANCHOR[0]+9,WEST_ANCHOR[1],-53),
              (-55,-52,-39),[3,12])
        east=(*west[:2],45,45,(42,-15,-44),(*ANCHOR,-53),*west[6:])
        rows={1950:(2,33,*east[2:]),1988:east,1989:(2,1,32,*east[3:]),2980:west}
        self.assertEqual(guardian_loop(2980,west,rows),(2,33))
        for missing in (1950,1988,1989):
            stale=rows.copy()
            del stale[missing]
            self.assertEqual(guardian_loop(2980,west,stale),(2,2))
        self.assertEqual(guardian_loop(2980,(*west[:7],[3,0]),rows),(2,0))
        self.assertEqual(guardian_loop(2980,(*west[:7],[0,12]),rows),(0,33))
        rows[1989]=(2,1,32,44,*east[4:])
        self.assertEqual(guardian_loop(2980,west,rows),(2,2))

    def test_guardian_loop_resume_and_two_hits_in_one_life(self):
        def pose(x,y,z,anchor,gap,hp=45):
            return (2,33,hp,45,(x,y,z),(anchor[0]+gap,anchor[1],-53),(x,y,z))
        east=pose(39,-13,-39,ANCHOR,9.5)
        glide=pose(41,-14,-41,ANCHOR,8.9)
        west=pose(-55,-52,-39,WEST_ANCHOR,9,32)
        self.assertEqual(guardian_loop(1940,east),(2,33))
        self.assertEqual(guardian_loop(1960,glide),(18,18))
        delayed=pose(24.7,-5.1,-49.9,ANCHOR,12,32)
        self.assertEqual(guardian_loop(2230,(*delayed[:6],(15.6,5.4,-55.1))),(18,2))
        self.assertEqual(guardian_loop(2530,pose(-4.7,6.4,-52.6,ANCHOR,40,32)),(18,18))
        for x,mask in ((-21,2),(-23.7,18),(-25,2),(-27.1,18),(-36,2)):
            self.assertEqual(guardian_loop(2620,pose(x,-4,-55,ANCHOR,50,32)),(mask,mask))
        self.assertEqual(guardian_loop(2770,pose(-38,-13.8,-55,ANCHOR,50,32)),(18,2))
        self.assertEqual(guardian_loop(2790,pose(-40.3,-16,-55,ANCHOR,50,32)),(2,2))
        self.assertEqual(guardian_loop(1510,pose(60,-63,-55,ANCHOR,40)),(6,2))
        self.assertEqual(guardian_loop(1620,pose(57,-44,-55,ANCHOR,25)),(18,2))
        spring=pose(46.8,-21.1,-55.1,ANCHOR,25)
        p1_lane=(*spring[:6],(50.8,-28.3,-55.1))
        self.assertEqual(guardian_loop(1777,p1_lane),(2,2))
        self.assertEqual(guardian_loop(1780,p1_lane),(18,2))
        self.assertEqual(guardian_loop(1780,spring),(2,2))
        self.assertEqual(guardian_loop(1798,p1_lane),(2,2))
        self.assertEqual(guardian_loop(2980,west),(2,33))
        rows={1940:east,1976:pose(42,-15,-44,ANCHOR,5),
              1977:pose(42,-15,-45,ANCHOR,5,32),2980:west,
              3019:pose(-55,-52,-44,WEST_ANCHOR,5,32),
              3020:pose(-55,-52,-45,WEST_ANCHOR,5,19)}
        (self.path/"host.trace").write_text(
            "VISIT 1 Helic_30\nEDGE 1956 Helic_30 17 13 15 0 2 3\n"
            "EDGE 1976 Helic_30 17 13 15 0 3 5\nEDGE 1977 Helic_30 14 11 13 0 2 5\n"
            "EDGE 2990 Helic_30 16 13 15 0 2 3\nEDGE 3020 Helic_30 16 13 15 0 3 5\n"
            "EDGE 3020 Helic_30 14 11 13 0 3 5\n")
        (self.path/"host.trace.ai").write_text("")
        native=("COMBAT Helic_30 1977 14 garde_tfeu 1 45 32 13 0 0\n"
                "COMBAT Helic_30 3020 14 garde_tfeu 1 32 19 13 0 0\n")
        self.hit.write_text(native)
        frames=[rows,rows.copy()]
        result=guardian_track_evidence(self.path,frames,True)
        self.assertTrue(result["passed"])
        self.assertEqual([r["tick"] for r in result["guardian_hits"]],[1977,3020])
        self.assertIsNone(result["object_contact"])
        self.assertFalse(guardian_track_evidence(self.path,frames)["passed"])
        self.hit.write_text(native.replace("1 32 19","2 32 19"))
        self.assertFalse(guardian_track_evidence(self.path,frames,True)["passed"])

    def test_guardian_two_tick_delay_requires_next_native_check(self):
        # 72gl7jf_ recorded the last false bit check at 1991, no calls at
        # 1992, then the positive check and the native subtraction at 1993.
        pose=(2,1,45,45,(39,-15,-44),(ANCHOR[0]+5,ANCHOR[1],-53))
        rows={1960:(2,33,*pose[2:]),1991:pose,1992:pose,1993:(2,1,32,*pose[3:])}
        (self.path/"host.trace").write_text(
            "VISIT 1 Helic_30\nEDGE 1968 Helic_30 17 13 15 0 2 3\n"
            "EDGE 1991 Helic_30 17 13 15 0 3 5\nEDGE 1993 Helic_30 14 11 13 0 2 5\n")
        self.hit.write_text("COMBAT Helic_30 1993 14 garde_tfeu 1 45 32 13 0 0\n")
        calls=("Helic_30 1991 14 1 eCond_IsCustomBitSet 0\n"
               "Helic_30 1993 14 1 eCond_IsCustomBitSet 1\n"
               "Helic_30 1993 14 1 eFunc_GetHitPoints -1\n"
               "Helic_30 1993 14 1 eProc_SubHitPoints -1\n"
               "Helic_30 1993 14 1 eProc_ChangeMyComport -1\n")
        def replay(text,loop=True):
            (self.path/"host.trace.ai").write_text(text)
            report=guardian_track_evidence(self.path,[rows,rows.copy()],loop)
            self.assertFalse(report["passed"])  # one hit, guardian watched
            return report["guardian_hits"]
        report,=replay(calls)
        self.assertTrue(report["damage_branch"])
        self.assertEqual(report["world_ticks"],(1992,1993))
        self.assertFalse(replay(calls,False))
        for bad in (calls.replace("BitSet 0","BitSet 1"),calls.replace("BitSet 1","BitSet 0"),
                    calls.replace("SubHitPoints","SetHitPoints"),calls.replace("14 1","15 1"),
                    calls+"Helic_30 1992 14 2 eCond_Lesser 0\n"):
            self.assertFalse(replay(bad))
        rows[1991]=(2,1,44,*pose[3:])
        self.assertFalse(replay(calls))

    def test_require_matched_decrease_with_verified_input(self):
        self.assertTrue(self.report()["passed"])
        self.assertEqual(self.report()["verified_hits"][0]["world_ticks"],[156,171])
        self.hit.write_text("COMBAT Water_10 190 86 crab 1 5 4 1 0 2\n")
        self.assertFalse(self.report()["passed"])
        self.hit.write_text("COMBAT Water_10 170 86 crab 1 5 4 1 0 2\n")
        self.input.write_text("MOVE1 156 2 2 Water_10 32 29439 0 767 0 1 11 22 33\n")
        self.assertFalse(self.report()["passed"])

    def test_reject_ambiguous_source_and_wrong_target(self):
        for event in ("86 crab 1 5 4 1 0 0","86 crab 1 5 4 1 0 1","89 crab 1 5 4 1 0 2"):
            self.hit.write_text(f"COMBAT Water_10 170 {event}\n")
            self.assertFalse(self.report()["passed"])
        self.hit.write_text("")
        (self.path/"impact.log").write_text("IMPACT Water_10 170 86 5 3 READ 10 2 1\n")
        self.assertFalse(self.report()["passed"])

    def test_reject_tier_change_divergence_and_p1_inputs(self):
        self.rows[171]=(0,0,4,4,*self.row[4:])
        self.assertFalse(self.report()["passed"])
        with self.assertRaises(ValueError):
            evidence(self.path,[self.rows,{156:self.rows[171]}],self.level)
        self.rows[156]=(1,*self.row[1:])
        with self.assertRaises(ValueError):
            self.report()

    def test_transient_projectile_child_and_slot_reuse_are_not_extra_launches(self):
        path=self.path/"shot.log"
        path.write_text("SHOT Water_10 10 ALLOC 1 4 0 2 17 0 projectiles shot\n"
                        "SHOT Water_10 11 MARK 1 4 0 2 17 1 _ _\n"
                        "SHOT Water_10 12 ALLOC 2 5 4 2 17 1 effect puff\n"
                        "SHOT Water_10 13 RELEASE 1 4 0 2 17 1 _ _\n"
                        "SHOT Water_10 14 ALLOC 1 6 0 0 0 1 projectiles native\n"
                        "SHOT Water_10 15 EXPIRE 2 5 4 2 17 1 _ _\n"
                        "SHOT Water_10 16 RELEASE 2 5 4 2 0 1 _ _\n")
        report=self.report()["attribution"]
        self.assertEqual((report["allocations"],report["p2_projectiles"],report["p2_children"]),(3,1,1))
        for bad in ("SHOT Water_10 17 ALLOC 5 7 4 2 17 1 effect puff\n",
                    "SHOT Water_10 17 RELEASE 1 6 0 2 17 1 _ _\n"):
            original=path.read_text()
            path.write_text(original+bad)
            with self.assertRaises(ValueError):
                self.report()
            path.write_text(original)

    def test_verified_response_requires_consumption_and_matching_native_actor_cycle(self):
        self.rows[171]=self.row
        self.hit.write_text("")
        path=self.path/"peer.trace"
        events="EDGE 156 Water_10 86 28 39 0 2 3\nEDGE 171 Water_10 86 28 39 0 3 2\n"
        path.write_text(events)
        impact=self.path/"impact.log"
        messages=("IMPACT Water_10 156 86 28 39 WRITE 10 2 1\n"
                  "IMPACT Water_10 156 86 28 39 READ 10 2 1\n")
        impact.write_text(messages)
        report=self.report()
        self.assertEqual(len(report["verified_reactions"]),1)
        self.assertFalse(report["passed"])  # no HP damage
        for bad in (events.replace("86","89"),events.splitlines()[0],
                    events.replace("156","157"),events.replace("2 3","2 1")):
            path.write_text(bad)
            self.assertFalse(self.report()["verified_reactions"])
        path.write_text(events)
        for bad in (messages.replace("2 1","1 1"),messages.splitlines()[1],messages.replace("READ","WRITE")):
            impact.write_text(bad)
            self.assertFalse(self.report()["verified_reactions"])

    def test_rotated_impacts_require_the_same_visit_for_a_reaction(self):
        events="EDGE 156 Water_10 86 28 39 0 2 3\nEDGE 171 Water_10 86 28 39 0 3 2\n"
        messages=("IMPACT Water_10 156 86 28 39 WRITE 10 2 1\n"
                  "IMPACT Water_10 156 86 28 39 READ 10 2 1\n")
        (self.path/"a.trace").write_text(events)
        (self.path/"b.trace").write_text("")
        (self.path/"b.impact.log").write_text(messages)
        (self.path/"impact.log").write_text(messages)  # stale legacy capture
        self.assertFalse(self.report()["verified_reactions"])
        (self.path/"b.trace").write_text(events)
        report=self.report()
        self.assertEqual(len(report["impacts"]),2)
        self.assertEqual(len(report["verified_reactions"]),1)

    def test_recorded_spider_direction_stop_band_and_jump_timing(self):
        row=(0,0,9,9,(16813.1367,-3342.10669,-18560),(16806.4,-3341.01,-18552.4))
        self.assertEqual(close_spider(55,row),2)
        self.assertEqual(close_spider(98,(*row[:4],(16809,-3342,-18560),row[5])),0)
        self.assertEqual(close_spider(130,row),16)
        self.assertEqual(close_spider(147,row),SPACE)
        self.assertEqual(close_spider(147,None),0)
        self.assertEqual(close_spider(147,(0,0,0,*row[3:])),0)

    def test_water_pirate_waits_for_real_descent_and_approaches_the_landing(self):
        ledge=(-127.673,-194.029,-62.91)
        floor=(-133.5,-208.16,-72.7734)
        start=(-144.24,-211.3,-74.41)
        beach=(-141.37,-202.79,-73.93)
        self.assertEqual(water_pirate(145,(0,0,9,9,start,ledge)),4)
        self.assertEqual(water_pirate(705,(0,0,9,9,beach,ledge)),1)
        self.assertEqual(water_pirate(705,(0,0,9,9,(-138,-203,-73),ledge)),0)
        self.assertEqual(water_pirate(705,(0,0,9,9,beach,floor)),9)
        self.assertTrue(water_pirate(720,(0,0,9,9,(-136,-207,-73),floor))&SPACE)

    def test_process_serial_reset_requires_a_second_visit_and_native_menu(self):
        path=self.path/"shot.log"
        menu="SHOT Menu 1 ALLOC 0 1 0 0 0 0 popolopoi_menu ARG_CurseurMenu\n"
        shot="SHOT Water_10 105 ALLOC 1 2 0 2 17 1 projectiles shot\n"
        path.write_text(menu+shot+menu)
        (self.path/"first.trace").write_text("VISIT 1 Water_10\n")
        with self.assertRaises(ValueError):
            self.report()
        (self.path/"second.trace").write_text("VISIT 200 Mapmonde\n")
        result=self.report()["attribution"]
        self.assertEqual((result["processes"],result["p2_projectiles"]),(2,1))
        path.write_text(menu+shot+shot)
        with self.assertRaises(ValueError):
            self.report()

    def test_scaled_pirate_needs_idle_guests_and_matching_samples_on_every_peer(self):
        self.hit.write_text("COMBAT Water_10 170 24 pirate_sbire 1 15 14 1 0 2\n")
        movements=self.input.read_text()+"".join(
            f"MOVE1 156 {n} {n} Water_10 0 29439 0 767 0 1 11 22 33\n" for n in (3,4))
        self.input.write_text(movements)
        scale=self.path/"scaling.log"
        line="SCALE Water_10 2 24 pirate_sbire FRH_sbire_gnak 4 6 6 6 15 15 0 0\n"
        scale.write_text(line)
        rows={156:(0,32,15,15,*self.row[4:]),171:(0,0,14,15,*self.row[4:])}
        frames=[rows.copy() for _ in range(4)]
        def capture():
            return evidence(self.path,frames,self.level,pirate=True)
        self.assertTrue(capture()["passed"])
        del frames[3][171]
        self.assertFalse(capture()["passed"])
        frames[3][171]=rows[156]
        with self.assertRaisesRegex(ValueError,"Divergent"):
            capture()
        frames[3][171]=rows[171]
        scale.write_text(line.replace(" 4 6 "," 3 6 "))
        self.assertFalse(capture()["passed"])
        scale.write_text(line)
        self.input.write_text(movements.replace("4 4 Water_10 0","4 4 Water_10 32"))
        with self.assertRaisesRegex(ValueError,"non-idle"):
            capture()

    def test_early_return_keeps_contact_boundary_and_remaining_hp(self):
        (self.path/"a.trace").write_text("VISIT 1 GLob_30\n"
            "EDGE 2680 GLob_30 42 15 23 0 2 3\nEDGE 2849 GLob_30 42 15 23 0 3 6\n"
            "BOUNDARY 2912 EXIT mapmonde 0\n")
        (self.path/"b.trace").write_text("VISIT 1 Mapmonde\n")
        frames=[{2912:(0,0,2,15,*self.row[4:])} for _ in range(4)]
        report=defeat_evidence(self.path,frames,evidence(self.path,frames,"GLob_30"))
        self.assertFalse(report["verified"])
        self.assertIn("Mapmonde",report["reason"])
        self.assertEqual(report["boundary"]["tick"],2912)
        self.assertEqual(report["portal_contact"],2680)
        self.assertEqual(report["last_pool"],(2,15))
        self.assertIsNone(report["reward"])

    def test_defeat_requires_live_final_damage_unique_lease_and_reward(self):
        target="GLob_30"
        actor=["16","araignee","ARG_Araignee"]
        self.input.write_text("MOVE1 156 2 17 GLob_30 32 29439 32 767 0 1 11 22 33\n"
                              "MOVE1 171 2 17 GLob_30 0 29439 0 767 0 1 11 22 33\n")
        self.hit.write_text("COMBAT GLob_30 171 16 araignee 1 1 0 1 1 2\n")
        impact=self.path/"impact.log"
        impact.write_text("IMPACT GLob_30 170 16 11 15 WRITE 10 2 1\n"
                          "IMPACT GLob_30 171 16 11 15 READ 10 2 1\n"
                          "IMPACT GLob_30 171 16 11 15 OPERAND 10 2 1\n")
        world=self.path/"a.world.log"
        world.write_text("LIFE 171 0 0\nWORLD 171 12 7 0 0\n")
        kills=self.path/"a.kill.log"
        reward="KILL GLob_30 171 16 1 2 17 2 1 1\n"
        kills.write_text(reward)
        rows={156:(0,32,1,9,*self.row[4:]),171:(0,0,0,9,*self.row[4:])}
        frames=[rows,rows.copy()]
        def confirmed():
            result=evidence(self.path,frames,target)
            self.assertEqual(result["actor"],actor)
            return defeat_evidence(self.path,frames,result)["verified"]
        self.assertTrue(confirmed())
        (self.path/"a.trace").write_text("VISIT 1 GLob_30\n")
        impact=impact.rename(self.path/"a.impact.log")
        self.assertTrue(confirmed())
        for wrong in ("",reward*2,reward.replace(" 17 2 "," 18 2 "),
                      reward.replace(" 2 17 "," 1 17 "),reward.replace(" 171 "," 170 "),
                      reward.replace(" 17 2 "," 17 1 "),reward.rstrip()):
            kills.write_text(wrong)
            self.assertFalse(confirmed())
        kills.write_text(reward)
        world.write_text("LIFE 171 2 0\nWORLD 171 12 0 0 0\n")
        self.assertFalse(confirmed())
        world.write_text("LIFE 171 0 0\nWORLD 171 12 7 0 0\n")
        impact.write_text("")
        self.assertFalse(confirmed())

    def test_defeat_controller_does_not_attack_after_zero_hp(self):
        self.assertEqual(spider_defeat(360,(0,0,0,9,*self.row[4:])),0)
        self.assertEqual(spider_defeat(122,self.row),close_spider(122,self.row))
        approach=(0,2,9,9,(16809.7,-3341,-18560),(16806.6,-3341,-18560))
        self.assertEqual(close_spider(83,approach),0)
        self.assertEqual(spider_defeat(83,approach),2)
        self.assertEqual(spider_defeat(87,(*approach[:4],(16809.2,-3341,-18560),approach[5])),0)
        self.assertFalse(any(spider_defeat(t,approach)&SPACE for t in range(280)))
        settled=(*approach[:4],(16808.6,-3341,-18560),approach[5])
        self.assertTrue(spider_defeat(324,settled)&SPACE)
        self.assertFalse(spider_defeat(324,(*settled[:5],(16806.6,-3341,-18558)))&SPACE)
        self.assertTrue(spider_defeat(360,self.row)&SPACE)

    def test_defeat_replays_portal_knockback_without_steering_toward_exit(self):
        # P2 and actor 16 as observed in the first defeat capture.
        near=(0,64,8,9,(16810.99,-3341.89,-18560.17),(16805.2,-3341.16,-18560.2))
        airborne=(0,96,8,9,(16814.53,-3342.32,-18556.32),(16805.3,-3341.18,-18560.2))
        by_portal=(0,64,7,9,(16818.08,-3342.96,-18559.42),(16812.6,-3341.52,-18559.7))
        for tick,row,hit in [(425,near,304),(475,airborne,304),(600,by_portal,526)]:
            self.assertEqual(spider_defeat(tick,row,hit),2)
        # Keep the original close approach and stop backing up before
        # the first recorded hit. Momentum can continue after release.
        close=(0,97,9,9,(16808.49,-3341.74,-18558.65),(16803.6,-3341.04,-18560.3))
        self.assertEqual(spider_defeat(300,close)&15,0)
        self.assertEqual(spider_defeat(600,(0,0,0,9,*by_portal[4:]),526),0)

    def test_defeat_times_jumps_and_shots_from_observed_hp_only(self):
        before=(0,97,9,9,(16808.49,-3341.74,-18560.2),(16803.6,-3341.04,-18560.3))
        after=(0,64,8,*before[3:])
        hit=spider_hit_tick(304,after,before,None)
        self.assertEqual(hit,304)
        self.assertEqual(spider_hit_tick(305,after,after,hit),304)
        self.assertIsNone(spider_hit_tick(306,before,after,hit))
        self.assertIsNone(spider_hit_tick(307,(0,0,6,6,*before[4:]),after,hit))
        self.assertIsNone(spider_hit_tick(308,None,after,hit))
        jumps=[age for age in range(178) if spider_defeat(hit+age,after,hit)&16]
        self.assertEqual(jumps,list(range(36,50))+list(range(108,122)))
        self.assertFalse(any(spider_defeat(hit+age,after,hit)&SPACE for age in range(178)))
        self.assertTrue(spider_defeat(hit+178,after,hit)&SPACE)
        self.assertFalse(spider_defeat(hit+192,after,hit)&SPACE)
        self.assertTrue(spider_defeat(hit+214,after,hit)&SPACE)

    def test_defeat_repeat_dodge_clears_delayed_counter(self):
        # t3t5p74d: after damage at 1130, jump input took nine ticks
        # to appear on the peer. The +132 strike caught P2 15 ticks up.
        hit=1130
        floor=(0,64,4,9,(16808.26,-3342.18,-18560.32),(16804.1,-3341.15,-18560.3))
        starts=[age for age in range(178) if spider_defeat(hit+age,floor,hit)&16
                and not spider_defeat(hit+age-1,floor,hit)&16]
        self.assertEqual(len(starts),2)
        self.assertGreaterEqual(starts[1]-starts[0],72)
        # Recorded clean jump at 1043: between 18 and 22 ticks up,
        # P2 already cleared the spider by 3.44 to 4.0 units.
        self.assertIn(132-(starts[1]+9),range(18,23))
        self.assertFalse(any(spider_defeat(hit+a,floor,hit)&SPACE for a in range(178)))
        self.assertTrue(spider_defeat(hit+178,floor,hit)&SPACE)

        # If the first jump itself was delayed, don't press in midair.
        falling=(*floor[:4],(16808.27,-3342.18,-18559.55),floor[5])
        self.assertFalse(spider_defeat(hit+104,falling,hit)&16)
        self.assertTrue(spider_defeat(hit+107,floor,hit)&16)
        rising=(0,80,*falling[2:])
        self.assertTrue(spider_defeat(hit+106,rising,hit)&16)

    def test_recorded_counterattacks_now_fall_in_the_high_part_of_a_jump(self):
        # Original P2 height above takeoff at ages after the corresponding
        # projectile hit. Use the recorded jump rise with the revised delay.
        row=(0,64,8,9,(16808.52,-3341.79,-18560.3),(16803.6,-3341.04,-18560.3))
        # Peer Z relative to each hit, from 32 ticks before contact
        # through contact in four-tick increments. Only the ground
        # attack now triggers firing. The first early counter in
        # _zyzfor_ landed at +66, 12 ticks into the late jump.
        for hit,old_start,heights in (
                (342,24,(4.32,4.57,4.68,4.66,4.47,4.11,3.56,2.84,2.43)), # 2u2yta19
                (542,24,(4.23,4.52,4.67,4.66,4.48,4.12,3.58,2.86,2.46)),
                (740,24,(3.76,4.24,4.39,4.42,4.29,3.99,3.50,2.84,2.23))):
            first=next(age for age in range(90) if spider_defeat(hit+age,row,hit)&16)
            delay=first-old_start
            self.assertIn(delay,range(0,33,4))
            self.assertGreater(heights[-1-delay//4],heights[-1]+1.5)
            self.assertTrue(spider_defeat(hit+first+72,row,hit)&16)

    def test_require_identity_and_use_normal_inputs(self):
        self.assertEqual(self.row,(0,32,5,5,(11,22,33),(14,25,33)))
        self.assertIsNone(sample(self.parts,TARGETS["Helic_30"]))
        self.assertEqual(command(145,self.row,self.level,False),SPACE)
        self.assertEqual(command(145,None,self.level,True),0)
        self.assertEqual(command(730,self.row,"Helic_30",True),0)
        self.assertTrue(command(735,self.row,"Helic_30",True)&SPACE)
        self.assertTrue(command(90,self.row,"GLob_30",True)&16)
        self.assertTrue(command(109,self.row,"GLob_30",True)&SPACE)
        self.assertFalse(command(109,self.row,"GLob_30",False)&15)


if __name__=="__main__":
    unittest.main()
