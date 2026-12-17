"""Offline: python -B -m unittest -v qa.test_learn_reunion"""
import asyncio
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch

from net import server
from net.campaign import Campaign
from net.client import Client
from net.protocol import frame_key
from qa import learn_reunion as q


def script(pair=(2, 4)):
    events, ai = ["VISIT 1 Learn_10"], []

    def edge(t, actor, old, new, channel=0):
        fam, model = {49: (20, 29), 54: (23, 32), 79: (23, 32), 48: (20, 28), 50: (21, 30),
                      51: (20, 29), 53: (22, 31), 1: (0, 0)}[actor]
        events.append(f"EDGE {t} Learn_10 {actor} {fam} {model} {channel} {old} {new}")

    def call(t, actor, rule, *ops):
        for op, value in ops:
            ai.append(f"Learn_10 {t} {actor} {rule} {op} {value}")

    def receive(t, misses, *effects):
        call(t, 53, 1, *q.MAIL, *([q.NO]*misses), q.YES, *effects)

    edge(1, 49, 1, 6)
    events.append("APPLIED 1 SCENE 3 1")
    edge(1, 53, 1, 2)
    call(1, 17, 1, q.READ)
    edge(3, 49, 6, 4)
    edge(8, 49, 4, 2)
    events.append("APPLIED 8 END_SCENE 3 1")
    t = 10
    for actor, tag, count in ((54, 0xa0000000, 9), (79, 0xc0000000, 7)):
        for page in range(1, count+1):
            token = tag | (page << 24) | (t//10+1)
            edge(t, actor, 4, 11)
            events.append(f"DIALOGUE {t} {'BEGIN' if page == 1 else 'NEXT'} {actor} {token}")
            edge(t+8, actor, 11, 5 if page == count else 4)
            t += 10
        events.append(f"DIALOGUE {t-2} END {actor} {token}")
    edge(180, 51, 1, 3)
    edge(180, 48, 1, 2)
    edge(180, 50, 1, 2)
    edge(200, 51, 3, 5)
    edge(220, 51, 5, 4)
    events.append("AUTO 220 SCENE 51 18")
    call(180, 51, 4, q.READ, q.SWITCH)
    call(180, 50, 1, q.WRITE, q.READ, q.READ, ("eProc_ChangeAction", -1))
    call(198, 51, 1, ("eFunc_DistanceToWP", -1), ("eCond_Lesser", 1), q.GROUND,
         q.ON, q.PLACE, q.BIT_WRITE, q.BIT_WRITE, q.WAIT)
    call(200, 51, 1, q.WRITE, q.SWITCH)
    receive(200, 2, ("eProc_ChangeAction", -1))
    call(220, 51, 1, q.WRITE, q.PLACE, q.BIT_WRITE, q.SWITCH)
    receive(220, 0, ("eProc_ChangeAction", -1))
    call(225, 51, 2, (q.POLL, 0))
    for t in range(230, 310, 10):
        edge(t, 48, 2, 3)
        edge(t+6, 48, 3, 2)
        call(t, 51, 3, *q.CAPTION)
        call(t, 48, 1, *q.MAIL, q.YES, q.SWITCH, q.TEXT)
        call(t+6, 48, 2, q.DIFF, q.YES, q.SWITCH)
    copy = [q.PLACE, ("eFunc_GetPersoAbsolutePosition", -1)]
    waypoint = [q.PLACE, ("eFunc_GetWPAbsolutePosition", -1)]
    average = ("eProc_ForcePersoAveragePosition", -1)
    for t, misses, effects in (
            (311, 43, [("eCond_IsValidWayPoint", 1), *waypoint, average, ("eCond_IsValidObject", 1),
                       *waypoint, *copy]),
            (315, 44, [*copy, average, *copy]),
            (317, 1, [("eProc_DisplayShadow", -1), ("eProc_ChangeAction", -1), *copy]),
            (319, 45, [q.KILL])):
        call(t, 51, 3, *q.MATCH, ("eCond_IsPersoActive", 1), q.WRITE)
        receive(t, misses, *effects)
    call(320, 51, 3, q.TEXT, q.DIFF, *q.MATCH, *([q.NO]*4), q.YES, q.ON, ("eProc_ChangeComport", -1),
         ("eProc_ChangeComportReflex", -1), q.BIT_WRITE, q.BIT_WRITE, q.SWITCH)
    call(321, 51, 1, q.GRANT)
    call(321, 1, 1, q.RETURN)
    edge(320, 1, 2, 10)
    edge(320, 1, 4, 14, 1)
    edge(320, 51, 4, 2)
    edge(321, 1, 10, pair[0])
    edge(321, 1, 14, pair[1], 1)
    events.append("AUTO 321 END_SCENE 51 18")
    return "\n".join(events)+"\n", "\n".join(ai)+"\n"


class Proof(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def read(self, source, ai):
        trace = self.folder/"one.trace"
        trace.with_suffix(".trace.ai").write_text(ai)
        visit, = q.parse_trace(source.encode())
        proof = {}
        q.timeline(visit, proof)
        q.native(trace, proof, 450, visit)
        return proof

    def test_normal_paths(self):
        for pair in ((2, 4), (39, 15)):
            proof = self.read(*script(pair))
            self.assertEqual((proof["start"], proof["controller_end"], proof["release"]), (220, 320, 321))
            self.assertEqual(proof["proxy_receipts"], [200, 220, 311, 315, 317, 319])
        # Controller and Fix can run in order on one step. The actual
        # EndScene attachment is still mandatory on the reflex edge.
        trace, ai = script()
        grant, hero = ai.splitlines()[-2:]
        ai = ai.replace(grant+"\n"+hero, hero.replace("321", "320")+"\n"+grant)
        proof = self.read(trace.replace("321 ", "320 "), ai)
        self.assertEqual(proof["release"], proof["controller_end"])

    def test_no_release_on_controller_or_different_token(self):
        trace, ai = script()
        for old, new in (("AUTO 321 END_SCENE 51 18", ""), ("END_SCENE 51 18", "END_SCENE 51 19"),
                         ("1 14 4\n", "1 14 15\n"), ("SCENE 51 18", "SCENE 51 1"),
                         ("SCENE 51 18", "SCENE 51 19"),
                         ("51 20 29 0 3 5", "51 20 29 0 3 4"), ("48 20 28 0 2 3", "48 20 28 0 2 1")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                self.read(trace.replace(old, new), ai)
        pivot = trace.index("EDGE 321")
        with self.assertRaises(ValueError):
            self.read(trace[:pivot]+"AUTO 320 END_SCENE 51 18\n", ai)

    def test_edges_alone_or_wrong_mail_are_not_receipts(self):
        trace, ai = script()
        for old, new in (("CollideWithGround 1", "CollideWithGround 0"), ("DistanceToWP", "DistanceToPerso"),
                         ("FrozenWait", "Idle"), ("1 17 1 eFunc_GetBooleanInArray", "1 17 1 eProc_KillPerso"),
                         ("180 50 1 eFunc_GetBooleanInArray", "180 50 1 eFunc_GetHitPoints"),
                         ("200 51 1 eProc_SetHitPointsMax", "200 50 1 eProc_SetHitPointsMax"),
                         ("230 48 1 eFunc_TextAffiche", "230 48 1 eFunc_GetHitPoints"),
                         ("311 53 1 eFunc_GetWPAbsolutePosition", "311 53 1 eFunc_GetPersoAbsolutePosition"),
                         ("315 53 1 eProc_ForcePersoAveragePosition", "315 53 1 eProc_ChangeAction"),
                         ("317 53 1 eCond_Equal 0", "317 53 1 eCond_Equal 1"),
                         ("317 51 3 eProc_SetHitPointsMax", "317 50 3 eProc_SetHitPointsMax"),
                         ("317 53 1 eProc_FixePositionPerso", "318 53 1 eProc_FixePositionPerso"),
                         ("319 53 1 eCond_Equal 0\n", "319 53 1 eCond_Equal 1\n"),
                         ("eProc_KillPerso", "eProc_FixePositionPerso"), ("JustPressedBut 0", "JustPressedBut 1"),
                         ("ChangeMyComportAndMyReflex", "ChangeMyComport"),
                         ("320 51 3 eProc_ChangeComportReflex", "320 51 2 eProc_ChangeComportReflex"),
                         ("321 51 1 eProc_SetBooleanInArray", "321 50 1 eProc_SetBooleanInArray")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.read(trace, ai.replace(old, new, 1))

    def test_no_splicing_native_approach_across_ticks(self):
        trace, ai = script()
        # A stray write on the transition tick used to make an earlier
        # placement/lock pass look like a complete I5 dispatch.
        split = ai.replace("220 51 1", "219 51 1").replace(
            "219 51 1 eProc_ChangeMyComport",
            "220 51 1 eProc_SetHitPointsMax -1\nLearn_10 220 51 1 eProc_ChangeMyComport")
        with self.assertRaisesRegex(ValueError, "approach dispatch"):
            self.read(trace, split)
        with self.assertRaisesRegex(ValueError, "approach dispatch"):
            self.read(trace, ai.replace("198 51 1 eMetaAction", "199 51 1 eMetaAction"))

    def test_hover_catch_requires_fix_hands_and_paired_hang_climb_edges(self):
        hero = [(2, 0, 27, 5), (2, 1, 5, 3), (10, 0, 5, 38), (10, 1, 3, 14), (14, 0, 38, 33), (14, 1, 14, 6),
                (33, 0, 33, 34), (79, 0, 34, 2), (79, 1, 6, 4)]
        speed = ("eProc_ImposeSpeedXYZ", -1)
        catch = [("eCond_ZDMCollideWithGround", 1), ("eFunc_GetHandsCollidePoint", -1),
                 ("eCond_IsNullVector", 0), ("eFunc_GetCollisionVector", -1),
                 ("eProc_SetMechanicInertia", -1), ("eProc_SetMechanicSpeedLimit", -1), speed,
                 ("eProc_SetPersoAbsolutePosition", -1), ("eProc_SetActionReturn", -1), q.RETURN]
        ops = {(10, 1, 1): catch, (11, 1, 1): [speed, q.PLACE, ("eProc_SetZDMSizeSphere", -1), q.WAIT],
               (14, 1, 1): [q.WAIT, q.PLACE, speed, q.RETURN],
               (33, 1, 1): [("eProc_MecSetHangingLimit", -1), q.SWITCH],
               (79, 1, 1): [("eProc_MecSetHangingOff", -1), q.RETURN]}
        self.assertEqual(q.grab_receipt(hero, ops), (10, 33, 79))
        for bad in (hero[2:], hero[:3]+hero[4:], hero[:5]+[(15, 1, 14, 6)]+hero[6:], hero+hero):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                q.grab_receipt(bad, ops)
        for key in ops.copy():
            with self.subTest(key=key), patch.dict(ops, {key: []}), self.assertRaises(ValueError):
                q.grab_receipt(hero, ops)
        # A placement and even the paired edges do not establish hand contact.
        with patch.dict(ops, {(10, 1, 1): catch[2:], (9, 1, 1): catch[:2]}), self.assertRaises(ValueError):
            q.grab_receipt(hero, ops)
        with patch.dict(ops, {(10, 1, 1): catch+[q.PLACE]}), self.assertRaises(ValueError):
            q.grab_receipt(hero, ops)

    def test_south_lip_exception_is_local_horizontal_and_animated(self):
        proof = dict(shelf_grab=(10, 33, 79))
        before, snap, hang = (-67.84, 210.06, -1.35), (-67.8, 208.37, -1.35), (-67.8, 208.37, -1.92)
        frames = {}
        for t in range(9, 80):
            pos = before if t == 9 else snap if t == 10 else hang if t <= 33 else (-67.1, 207, -.15)
            clip = 22 if t <= 10 else 20 if t < 33 else 28
            frames[t] = dict(STATE=[*pos, 1, 0, 0, 0], EXTRA=[12]+[0]*10,
                             KEYS=[17]+[0]*7+[clip << 16]+[0]*3)
        q.shelf_step(frames, 10, proof)
        for t, pos in ((9, (-67.84, 212, -1.35)), (10, (-67.8, 208.37, -1.34)),
                       (10, q.POINT), (11, (-67, 208.37, -1.92)), (25, snap), (79, hang)):
            with self.subTest(t=t, pos=pos), patch.dict(frames[t], STATE=[*pos, 1, 0, 0, 0]), \
                    self.assertRaises(ValueError):
                q.shelf_step(frames, 10, proof)
        for t in (9, 10, 14, 33, 65):
            with self.subTest(t=t), patch.dict(frames[t], KEYS=[17]+[0]*11), self.assertRaises(ValueError):
                q.shelf_step(frames, 10, proof)
        for t in (9, 11, 33):
            with self.subTest(t=t), self.assertRaises(ValueError):
                q.shelf_step(frames, t, proof)

    def test_story_landing_joins_all_four_positions_before_first_guide(self):
        path = self.folder/"campaign.json"
        game = Campaign(path, [q.MAP], q.MAP, dedicated=True)
        recovery = json.dumps(q.host.recovery_report(path, game))
        (self.folder/"host.log").write_text(f"Campaign recovery {recovery}\nStarting Learn_10\n"
                                            "CAMPAIGN 1 Learn_10 1\nSession complete\n")
        final = self.folder/"final"
        final.mkdir()
        scenes = [(1, 1), (1488, 0), (1788, 0xa1000002)]
        xyz = ["29.3983669", "295.707764", "-7.26902151"]
        row = f"LANDING 1535 15 {' '.join(xyz)} LEARN\n"
        frame = dict(STATE=[*xyz, "1", *xyz], EXTRA=["12", *xyz, "30", "30", *xyz, "30", "30"], SCENE=["0"])

        def verify(text):
            (final/"checkpoint.log").write_text(text)
            return q.story(self.folder, "direct", None, {1535: frame, 1788: frame}, scenes)

        self.assertEqual(verify(row), ())
        for bad in (row.replace("1535", "1788"), row.replace("29.3983669", "30"), "RESTORE CP2\n"+row):
            with self.subTest(row=bad), self.assertRaises(ValueError):
                verify(bad)
        frame["EXTRA"][6] = "30"
        with self.assertRaisesRegex(ValueError, "party landing"):
            verify(row)

    def test_does_not_drive_p2_to_trigger_or_leave_the_shelf(self):
        pilot = q.Approach()
        pilot.guide = True
        pilot.route.index = next(i for i, row in enumerate(pilot.route.path) if row[0] == "tunnel")
        f = dict(STATE=[-66, 209, 0, 1, *q.POINT], EXTRA=[12]+[0]*10,
                 FLAGS=[0]*7, CELLS=[0]*45, SCENE=["0"])
        for key in (840, 1399):
            f["CELLS"][(key-1)//32] |= 1 << ((key-1) % 32)
        self.assertEqual(pilot.step(1, f), ((1, 0, 0, 0), 16385))
        f["STATE"][:3] = [-66, 208, 0]
        self.assertEqual(pilot.step(2, f)[0], q.IDLE)
        self.assertIsNone(pilot.movie)
        f.update(MOVIE=["18", "51", "3"], SCENE=["18"])
        pilot.step(3, f)
        self.assertEqual(pilot.step(30, f)[0], q.WALK)
        self.assertIsNone(pilot.release)
        del f["MOVIE"]
        f["SCENE"] = ["0"]
        self.assertEqual(pilot.step(100, f)[0], q.IDLE)
        self.assertEqual(pilot.step(127, f)[0], q.WALK)

    def test_approval_is_not_native_skip_or_release(self):
        (self.folder/"final").mkdir()
        consumed = self.folder/"final/skip-applied.txt"
        consumed.write_text("16 123 Learn_10 15\n")
        (self.folder/"approval").write_bytes(b"34 18 Learn_10 15 1 2 3 4\n")
        proof = self.folder/"audience"
        proof.write_bytes(b"34 18 Learn_10 15 1 2 3 4 1 2 3 4\n")
        scenes = [(1, 1), (8, 0), (10, 123), (20, 0), (30, 18), (80, 0)]
        accepted, statuses = [], [(1, 1, 15, 0)]
        ballots = {i: [] for i in q.SEATS}
        for t, token in ((10, 123), (30, 18)):
            statuses.extend((t+j, token, 15, mask) for j, mask in enumerate(q.VOTE_MASKS))
            for i in q.SEATS:
                ballots[i].append((t+i, token))
                accepted.append(f"ACCEPT {t+i} {t+i} {token} {i} {i} {i}\n")
        (self.folder/"accepted.log").write_text("".join(accepted))
        report = dict(token=18, controller_end=79)

        def verify(polls):
            q.approvals(self.folder, scenes, statuses, ballots, polls, report)

        verify({40})
        self.assertEqual(report["unanimous"], 34)
        with self.assertRaises(ValueError):
            verify({33})
        consumed.write_text("16 123 Learn_10 15\n35 18 Learn_10 15\n")
        with self.assertRaises(ValueError):
            verify({40})
        consumed.write_text("16 123 Learn_10 15\n")
        proof.write_bytes(b"34 18 Learn_10 15 1 2 3 4 1 5 3 4\n")
        with self.assertRaises(ValueError):
            verify({40})

    def test_fresh_authenticated_post_release_input(self):
        frames, sent, commits, polls = {}, {1: (0, 0), 34: (34, 2)}, {(1, 34): (34, 1, 2)}, {}
        for t in range(1, 170):
            seq = 0 if t == 1 or 10 <= t <= 100 else t
            key = 2 if 125 <= t < 142 else 0
            frames[t] = dict(SAMPLES=[int(bool(seq)), seq], KEYS=[key])
            if seq:
                sent[seq] = (t-1, key)
                commits[1, seq] = (t-1, 1, key)
                polls[t, 1] = (seq, 1, key)
        polls[10, 1] = (9, 1, 0)

        def verify(reads=None):
            q.samples(1, frames, sent, commits, polls, dict(start=10, release=100, arm=9), reads)

        verify()
        # A trace cut during an otherwise valid pulse cannot prove a return to idle.
        with patch.dict(frames, {t: frames[t] for t in range(1, 142)}, clear=True):
            with self.assertRaisesRegex(ValueError, "Incomplete handback pulse"):
                verify()
        for key, bad in (((100, 1), (1, 1, 2)), ((130, 1), (130, 2, 2)), ((127, 1), None)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                with patch.dict(polls, {key: bad}):
                    verify()
        # A delayed World still needs a recent QPC replacement of precisely
        # this sequence. A post-release poll cannot revive the lock challenge.
        with patch.dict(sent, {141: (124, 2)}), patch.dict(commits, {(1, 141): (131, 1, 2)}):
            with self.assertRaises(ValueError):
                verify()
            with self.assertRaises(ValueError):
                verify({(141, 1): 140})
            verify({(141, 1): 141})
            with patch.dict(commits, {(1, 141): (140, 1, 2)}), self.assertRaises(ValueError):
                verify({(141, 1): 141})
        sent[125] = (34, 2)
        with self.assertRaises(ValueError):
            verify({(125, 1): 125})

    def test_native_lifetime_uses_physical_commit_and_first_read(self):
        # Relay WORLD 8 is backlogged. Seq 14 physically replaces the
        # mailbox between native frames 20 and 21 and is read 15 times.
        prefix = "".join(f"FRAME {10*t} {t}\n" for t in range(1, 21))
        tail = "".join(f"POLL {10*t-1} 1 14 1 0 {t-21} OK 0\nFRAME {10*t} {t}\n" for t in range(21, 36))

        def read(text, ns=205):
            (self.folder/"native.input.log").write_text(prefix+text)
            return q.handback_reads(self.folder, 20, 36, {(1, 14): ns}, {(1, 14): (8, 1, 0)})

        self.assertEqual(read(tail), {(t, 1): 14 for t in range(21, 36)})
        for bad, ns in ((tail, 199), (tail, 210), (tail.replace("14 OK", "13 OK"), 205),
                        (tail+"POLL 359 1 14 1 0 15 OK 0\nFRAME 360 36\n", 205)):
            with self.subTest(ns=ns), self.assertRaisesRegex(ValueError, "handback age"):
                read(bad, ns)

    def test_late_turn_needs_steering_convergence_and_forward_momentum(self):
        # North pulse, with the actor still rotating from east. Final yaw
        # is 135 degrees plus a small turn; motion continues after key-up.
        frames = {}
        for t in range(1, 80):
            k = min(3, max(0, t-54))
            yaw = {52: 22352, 53: 23970}.get(t, 25408)
            x = .02*max(0, min(8, t-46)) + (0, .0577, .0915, .1085)[k]
            y = .007*max(0, min(8, t-46)) + (0, .0677, .1073, .1272)[k]
            frames[t] = dict(STATE=[x, y, 0, 1, 0, 0, 0], EXTRA=[12]+[0]*10,
                             KEYS=[2 if 43 <= t <= 54 else 0, 0, 0, 0, yaw])

        def check(last=54):
            return q.regained(frames, 0, 1, 1, 1, set(range(43, last+1)))

        self.assertTrue(check())
        self.assertFalse(check(53))
        for t, key, value in ((54, "KEYS", [2, 0, 0, 0, 65536]), (51, "KEYS", [0]*5),
                              (53, "KEYS", frames[52]["KEYS"]), (50, "STATE", frames[58]["STATE"]),
                              (55, "STATE", frames[54]["STATE"]), (58, "STATE", frames[30]["STATE"]),
                              (58, "STATE", [0, 2, 0, 1, 0, 0, 0])):
            with self.subTest(t=t), patch.dict(frames[t], {key: value}):
                self.assertFalse(check())

    def test_world_and_lease_join(self):
        trace = self.folder/"one.trace"
        report = self.read(*script())
        visit, = q.parse_trace(script()[0].encode())
        scenes = q.timeline(visit, report)
        frames, moves, headings = {}, [], []
        token = 0
        for t in range(1, 427):
            token = dict(scenes).get(t, token)
            distance = max(0, (198-t)*.4)
            where = q.POINT if t < 311 else q.EXIT if t < 315 else q.TURN if t < 317 else q.RETURN_POINT
            stride = min(20, max(0, t-345))*.06
            p1 = [where[0], where[1]+distance+stride, where[2]]
            p2 = [0, -stride, 0]
            data = dict(STATE=[*p1, 1, *p2], EXTRA=[12, stride, 0, 0, 30, 30, -stride, 0, 0, 30, 30],
                        WORLD=[30, 30, 0, 0], MAXHP=[30, 30], LIFE=[0]*5, EGATE=[0], OWNERS=q.OWNERS,
                        HEADING=[1], CELLS=[0]*45, SCENE=[token], KEYS=[0]*12, SAMPLES=[0]*8)
            if 220 <= t < 321:
                data["MOVIE"] = [18, 51, 220]
            for k, at in ((840, 111), (1399, 171), (1174, 176), (1092, 321)):
                if t >= at:
                    data["CELLS"][(k-1)//32] |= 1 << ((k-1) % 32)
            for i in q.SEATS:
                key = q.WALK[i-1] if 346 <= t <= 365 else int(i == 1 and 181 <= t < 198)
                if key:
                    data["SAMPLES"][2*i-2:2*i] = [i, t]
                    data["KEYS"][i-1] = key
                    headings.append(f"HEADING1 {t} {i} {i} Learn_10 {key} {i} {t} 16385 0 1\n")
                if i > 1:
                    xyz = q.pose(frames[t-1] if t > 1 else data)[i-1]
                    moves.append(f"MOVE1 {t} {i} {i} Learn_10 {key} 15 {key} 15 1 0 %g %g %g\n" % xyz)
            frames[t] = {k: list(map(str, v)) for k, v in data.items()}
        trace.with_suffix(".movement.log").write_text("".join(moves))
        heading = trace.with_suffix(".heading.log")
        heading.write_text("".join(headings))
        q.party(frames, scenes, report)
        q.movement(trace, frames, report)
        for t, key, value in ((187, "STATE", frames[191]["STATE"]), (205, "STATE", frames[191]["STATE"]),
                              (311, "STATE", frames[310]["STATE"]),
                              (315, "STATE", frames[311]["STATE"]), (317, "STATE", frames[315]["STATE"]),
                              (333, "STATE", frames[311]["STATE"]),
                              (220, "MOVIE", ["18", "51", "219"]), (321, "MOVIE", ["18", "51", "220"]),
                              (230, "SCENE", ["1"]), (230, "OWNERS", ["1", "2", "5", "4"]),
                              (233, "KEYS", ["1"]+["0"]*11), (322, "CELLS", frames[320]["CELLS"])):
            with self.subTest(t=t, key=key), self.assertRaises(ValueError):
                with patch.dict(frames[t], {key: value}):
                    q.party(frames, scenes, report)
        for k in (1092, 1095, 1133, 1188):
            with self.subTest(k=k), self.assertRaises(ValueError):
                cells = frames[1]["CELLS"].copy()
                cells[(k-1)//32] = str(1 << ((k-1) % 32))
                with patch.dict(frames[1], CELLS=cells):
                    q.party(frames, scenes, report)
        for old, new in (("346 1 1 Learn", "346 1 5 Learn"), ("4 346 16385", "4 345 16385")):
            heading.write_text("".join(headings).replace(old, new))
            with self.assertRaises(ValueError):
                q.movement(trace, frames, report)

    def test_native_p1_approach(self):
        trace = self.folder/"one.trace"
        log = trace.with_suffix(".interaction.log")
        grant = "CAGE_GRANT Learn_10 20 78 840 0 128 0 1\n"
        trace.with_suffix(".impact.log").write_text(
            "IMPACT Learn_10 19 78 27 36 CWRITE 10 1 1\nIMPACT Learn_10 20 78 27 36 CREAD 10 1 1\n")
        credit = trace.with_suffix(".credit.log")
        credit.write_text("YELLOW Learn_10 40 81 3 5 4\nCONTACT Learn_10 40 81 1 1 1 1 0 1\n"
                          "KEYBIT 1399 43 0 4194304\n")
        frames = {}
        for t in range(1, 81):
            cells = [0]*45
            cells[26], cells[43], cells[36] = (t >= 20)*128, (t >= 40)*4194304, (t >= 65)*2097152
            frames[t] = dict(KEYS=[32 if t == 12 else 0], CELLS=cells,
                             FLAGS=[0, 0, 255 if t < 40 else 0, int(t >= 20)])
        proof = dict(arm=77)
        for prior, sight in ((2, 1), (5, 0)):
            rule = f"CAGE_RULE Learn_10 20 78 {prior} 4 1 {sight}\n"
            log.write_text(rule+grant)
            chain = [(prior, 3), (3, 7), (7, 8), (8, 4)]
            visit = dict(rows=[(i, 20, (q.MAP, 78, 27, 36, 0, a, b)) for i, (a, b) in enumerate(chain, 1)])
            visit["rows"].extend([(5, 40, (q.MAP, 81, 9, 13, 0, 3, 2)),
                                  (6, 65, (q.MAP, 77, 27, 40, 0, 4, 3))])
            q.approach(trace, frames, visit, proof)
            self.assertEqual((proof["cage"], proof["lum"], proof["grille"]), (20, 40, 65))
        for late in (0, 32):
            with self.assertRaises(ValueError), patch.dict(frames[12], KEYS=[0]), patch.dict(frames[20], KEYS=[late]):
                q.approach(trace, frames, visit, proof)
        with self.assertRaises(ValueError), patch.dict(frames[21], FLAGS=[0, 0, 255, 0]):
            q.approach(trace, frames, visit, proof)
        with self.assertRaises(ValueError), patch.dict(visit, rows=visit["rows"][:1]+visit["rows"][2:]):
            q.approach(trace, frames, visit, proof)
        log.write_text(rule.replace("5 4 1", "5 4 2")+grant)
        with self.assertRaisesRegex(ValueError, "P1 cage reaction"):
            q.approach(trace, frames, visit, proof)
        log.write_text(rule+grant)
        credit.write_text(credit.read_text().replace("81 1 1", "81 1 2"))
        with self.assertRaises(RuntimeError):
            q.approach(trace, frames, visit, proof)


class PeerPackets(unittest.IsolatedAsyncioTestCase):
    async def replay(self, root, frames):
        # Only the host frame source is a fixture. Let the real relay produce
        # the roster, approvals, driver proof and recipient-specific SAMPLE.
        loop = asyncio.get_running_loop()
        # IsolatedAsyncioTestCase otherwise records a stack trace for every
        # packet callback, delaying the first timed heartbeat on Windows.
        loop.set_debug(False)
        ready = loop.create_future()
        route = Mock(first=1, record=b"LEVEL 1 Learn_10\n")
        relay = asyncio.create_task(server.serve(root, 0, capacity=4, route=route, ready=ready.set_result))
        clients, tasks, states = [], [], asyncio.Queue()

        def watch(client):
            receive = client._line

            async def observed():
                packet = await receive()
                if packet.startswith(b"VOTE "):
                    states.put_nowait((client.slot, int(packet.split()[-1])))
                return packet
            client._line = observed

        async def until(check):
            while not check():
                for task in [relay, *tasks]:
                    if task.done():
                        task.result()
                        self.fail("Short relay capture")
                await asyncio.sleep(.005)

        try:
            address = "127.0.0.1:%d" % await ready
            for _ in q.SEATS:
                clients.append(await Client.connect(address, claim=True))
                watch(clients[-1])
            tasks = [asyncio.create_task(q.stream(c, root, 9, None, None, work=root)) for c in clients]
            await until(lambda: (root/"roster.txt").read_bytes() == b"15\n")
            for t in range(1, 10):
                fields = dict(LIFE="0 0 0 0 0", FLAGS="0 0 255 0 0 0 0", CELLS=" ".join(["0"]*45),
                              MAXHP="30 30", SCENE="1" if t < 7 else "0", EGATE="0",
                              EXTRA="12 1 2 3 30 30 4 5 6 30 30", KEYS=" ".join(["0"]*12),
                              OWNERS="1 2 3 4", HEADING="1", SAMPLES="0 0 0 0 0 0 0 0")
                if t < 7:
                    fields["MOVIE"] = "1 51 1"
                if t == 9:
                    fields["SAMPLES"] = " ".join(f"{c.slot} {c.seq}" for c in clients)
                fields.update(STATE="1 2 3 1 4 5 6", WORLD="30 30 0 0")
                frames[t] = {k: v.split() for k, v in fields.items()}
                with (root/"world.txt").open("ab") as out:
                    for kind, body in fields.items():
                        packet = f"{kind} {t} {body}\n".encode()
                        self.assertTrue(frame_key(packet), packet)
                        out.write(packet)
                if t <= 5:
                    self.assertEqual(sorted([await states.get() for _ in q.SEATS]),
                                     [(i, q.VOTE_MASKS[t-1]) for i in q.SEATS])
                else:
                    await until(lambda: len((root/"identity.log").read_text().splitlines()) == 2*t)
                if t == 5:
                    await until(lambda: (root/"skip.txt").read_bytes().startswith(b"5 1 "))
                if t == 6:
                    await until(lambda: (root/"audience").exists() and all(
                        (root/f"input{c.slot}.txt").read_text().split() ==
                        [str(c.seq), "0", str(c.slot), str(q.AXIS)] for c in clients))
        finally:
            relay.cancel()
            await asyncio.gather(relay, return_exceptions=True)
            try:
                await asyncio.gather(*tasks)
            finally:
                await asyncio.gather(*(client.close() for client in clients))

    async def test_real_four_peer_projection_and_recorder(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, OSO_INPUT_AUDIT=tmp):
            root, frames = Path(tmp), {}
            with (root/"accepted.log").open("w") as log, q.observe_votes(log):
                await asyncio.wait_for(self.replay(root, frames), 10)
            commands = {t: (q.IDLE, q.AXIS) for t in (3, 6)}

            def read(i):
                return q.socket(root, i, frames, (), commands, 9)

            self.assertEqual((root/"audience").read_bytes(), b"5 1 Learn_10 15 1 2 3 4 1 2 3 4\n")
            received, _ = q.relay_inputs(root, q.OWNERS)
            for i in q.SEATS:
                votes, ballots, sent = read(i)
                self.assertEqual(votes, [(t, 1, 15, mask) for t, mask in enumerate(q.VOTE_MASKS, 1)])
                self.assertEqual(ballots, [(i+1, 1)])
                self.assertEqual(sent, {n: (src, key) for n, (src, key, _) in received[i].items()})
            rx = root/"p3.rx"
            original = rx.read_bytes()
            for old, new in ((b"MOVIE 4 1 51 1\n", b""), (b"51 1\n", b"51 2\n"),
                             (b"MOVIE 5 1 51", b"MOVIE 5 1 57"), (b"ACTIVE 2 15", b"ACTIVE 2 7"),
                             (b"STATE 7 ", b"MOVIE 7 1 51 1\nSTATE 7 "), (b"SAMPLE 9 ", b"SAMPLE 9 0"),
                             (b"GENERATIONS 1 2 3 4", b"GENERATIONS 1 2 5 4")):
                rx.write_bytes(original.replace(old, new, 1))
                with self.subTest(old=old), self.assertRaises(ValueError):
                    read(3)


if __name__ == "__main__":
    unittest.main()
