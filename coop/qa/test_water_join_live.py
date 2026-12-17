import asyncio
import unittest
from unittest.mock import Mock, patch

from qa import water_join_live as join


class LateWaterJoinTest(unittest.TestCase):
    def setUp(self):
        self.life = [line.split() for line in (
            "SCHOOL 521 1 HIT 2", "SCHOOL 521 1 CAMERA 143",
            "WATER_JOIN 575 4 WAIT 30", "WATER_JOIN 575 4 READY 30",
            "DEATH 624 1", "SCHOOL 625 1 CLEAR 105")]
        self.frames = {t: dict(hp=[10 if t<625 else 0,12,12,30],dead=int(t>=625),
                               EXTRA=[0]*10+[30], KEYS=[0,0,0,16 if 842<=t<856 else 0],
                               xyz=[(0,0,-12),(0,0,0),(0,0,0),(0,0,4 if 852<=t<880 else 0)])
                       for t in range(575,999)}
        self.meta = dict(end=998,jump=842,low_hp=False)

    def run_audit(self):
        with patch.object(join, "records",side_effect=[self.life,[["OWNERS","575",1,2,3,4]]]), \
                patch.object(join,"read_frames",return_value=self.frames):
            return join.audit(None,self.meta)

    def test_arrives_during_real_reaction_and_moves(self):
        self.assertEqual(self.run_audit()["ready"],575)
        self.life.append(["HP_SETUP","420","1","1"])
        self.meta["low_hp"]=True
        self.frames[575]["hp"][0]=0
        self.assertEqual(self.run_audit()["jump_height"],4)

    def test_rejects_delayed_or_missing_placement(self):
        self.life[3][1]="615"
        with self.assertRaises(RuntimeError):
            self.run_audit()
        del self.life[3]
        with self.assertRaises(RuntimeError):
            self.run_audit()

    def test_rejects_inherited_injury_fall_or_missing_controls(self):
        for t,k,v in [(575,"hp",[10,12,12,10]),(583,"xyz",[(0,0,-12)]*1+[(0,0,0)]*2+[(0,0,-12)]),
                      (601,"dead",8),(701,"dead",0),(850,"KEYS",[0,0,0,0])]:
            with self.subTest(tick=t):
                old=self.frames[t][k]
                self.frames[t][k]=v
                with self.assertRaises(RuntimeError):
                    self.run_audit()
                self.frames[t][k]=old


class ReservedWaterJoinTest(unittest.TestCase):
    def setUp(self):
        self.life = [line.split() for line in (
            "SCHOOL 521 1 HIT 2", "SCHOOL 521 1 CAMERA 143",
            "DEATH 624 1", "SCHOOL 625 1 CLEAR 105", "VACANT 681 HOLD 106 544",
            "VACANT 864 RETURN 106 544", "RECOVER 1408 1 22 106 106")]
        self.trace = [["VISIT", "1", "Water_10"]]
        self.frames = {}
        for t in range(670, 1621):
            ticks = 1225-t if t<682 else 1408-t if 865<=t<1408 else 0
            z1 = -4 if t<1408 else 4 if 1485<=t<=1510 else 0
            z2 = 4 if 720<=t<=750 else 0
            self.frames[t] = dict(
                LIFE=[str(int(ticks>0)), str((ticks+59)//60), "0", "0", "0"],
                STATE=["0", "0", str(z1), "1", "0", "0", str(z2)],
                WORLD=["30" if t>=1408 else "0", "12", "0", "0"],
                OWNERS=["0" if 682<=t<865 else "1", "2", "3", "4"],
                KEYS=["16" if 1470<=t<1484 else "0", "16" if 707<=t<721 else "0", "0", "0"],
                SCENE=["0"], EXTRA="12 0 0 0 12 30 0 0 0 12 30".split())
        self.meta = dict(resume=True, end=1620, jumps=[707,1470],
                         resume_life=[[t,*map(int,self.frames[t]["LIFE"][:2])] for t in range(867,1465)])

    def run_audit(self):
        world = ([k,str(t),*v] for t,f in self.frames.items() for k,v in f.items())
        with patch.object(join, "records", side_effect=[self.life,world,self.trace]):
            return join.audit_replacement(None, self.meta)

    def test_retains_exact_remaining_ticks(self):
        self.assertEqual(self.run_audit(), dict(vacant=682, resumed=865, remaining=544,
                                                returned=1408, jump_heights=[4.,4.]))

    def test_rejects_replacement_owner(self):
        for t in range(865,1621):
            self.frames[t]["OWNERS"][0] = "5"
        with self.assertRaisesRegex(RuntimeError, "owner"):
            self.run_audit()

    def test_rejects_reset_lost_or_spent_time(self):
        for held,returned in ((600,600),(544,600),(544,0),(544,361),(544,543)):
            self.life[4][-1], self.life[5][-1] = str(held), str(returned)
            with self.subTest(held=held, returned=returned), self.assertRaises(RuntimeError):
                self.run_audit()

    def test_rejects_early_health_lost_spectator_and_unsafe_placement(self):
        for t,key,i,value in ((865,"LIFE",0,"0"), (891,"LIFE",1,"10"),
                              (1407,"WORLD",0,"30"), (1408,"STATE",0,"9"),
                              (1410,"WORLD",0,"12"), (1450,"EXTRA",4,"10")):
            row = self.frames[t][key]
            old, row[i] = row[i], value
            with self.subTest(tick=t,key=key), self.assertRaises(RuntimeError):
                self.run_audit()
            row[i] = old

    def test_rejects_late_recovery_or_camera_takeover(self):
        self.life[-1][1] = "1409"
        with self.assertRaises(RuntimeError):
            self.run_audit()
        self.life[-1][1] = "1408"
        self.trace.append("EDGE 1050 0 2 0 0 0 1 9".split())
        with self.assertRaises(RuntimeError):
            self.run_audit()

    def test_rejects_partial_or_wrong_client_countdown(self):
        rows = self.meta["resume_life"]
        for bad in ([], rows[:5], rows[50:], rows[:5]+rows[6:], [[867,1,1]]+rows[1:]):
            self.meta["resume_life"] = bad
            with self.assertRaises(RuntimeError):
                self.run_audit()


class PrimaryClientTest(unittest.IsolatedAsyncioTestCase):
    async def test_resumed_socket_subscribes_and_retains_recipient_countdowns(self):
        reader = asyncio.StreamReader()
        peer = join.PrimaryClient(reader, Mock(), 1)
        peer.token = b"b"*64
        with patch.object(join.PrimaryClient, "connect", return_value=peer), patch.object(join, "Observer"):
            await join.EmptyPrimary(None, []).connect_primary(b"a"*64)
        self.assertIn(b"ROSTER", peer.writer.write.call_args.args[0].splitlines())
        reader.feed_data(b"ROSTER 15\nNAME 1 Player 1\nLEVEL 865 Water_10\n"
                         b"NAME 2 Player 2\nLIFE 865 1 10\nACTIVE 865 15\nLIFE 1408 0 0\n")
        for _ in range(3):
            await peer.receive()
        self.assertEqual(peer.life, [[865,1,10],[1408,0,0]])
        reader.feed_data(b"LIFE 1408 1 9\n")
        with self.assertRaises(ValueError):
            await peer.receive()
        self.assertEqual(peer.life, [[865,1,10],[1408,0,0]])
