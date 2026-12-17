"""Offline only: python -B -m unittest qa.test_mine_board."""
import asyncio
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import mine_board as mine


CP = "-85.88 93 41.21"
COUNT = 750


def frame(t, p, mask=0, scene=0):
    return dict(STATE=[*map(str, p), "1", *CP.split()],
                EXTRA=f"12 {CP} 12 30 {CP} 12 30".split(),
                WORLD="12 12 1 0 37,GenCheckpoint,CHR_CheckP,14,0,0,-85.88,93,41.21".split(),
                MAXHP=["30", "30"], LIFE=["0"]*5, SCENE=[str(scene)], EGATE=["0"],
                KEYS=[str(mask)]+["0"]*11, OWNERS=["1", "2", "3", "4"],
                FLAGS=["0"]*7, CELLS=list(map(str, world_padding())))


def seal(folder, plan):
    meta = dict(plan, files=mine.inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(meta))


def fixture(folder, *, synthetic=False, probe=False):
    """Direct visit with an independently specified path and native contacts."""
    plan = dict(version=1, mode="diagnostic-start", level="Mine_10", players=4, stage="arrival",
                ticks=COUNT, delay=60, host="a"*64, rules=mine.digest(mine.RULES),
                route=mine.PROBE if probe else mine.ROUTE, watch=mine.WATCH, sna=mine.mask_profiles.DIGESTS["Mine_10"])
    (folder/mine.DIAGNOSTIC).write_text("direct")
    cp = "CP2 Mine_10 350 "+" ".join([CP]*4)
    if not synthetic:
        Campaign(folder/"campaign.json", ["Mine_10"], "Mine_10", dedicated=True)
        (folder/"checkpoint.txt").write_text(cp+"\n")
        (folder/"checkpoint-state.bin").write_bytes(world_snapshot("Mine_10", 350))
        Progress.for_campaign(folder/"campaign.json", 1).save(folder, "Mine_10")
    files = {"checkpoint.log": ["CAPTURE "+cp+" OVERLAP"], "accepted.log": [],
             "a.trace": ["VISIT 1 Mine_10", "EDGE 1 Mine_10 49 23 34 0 1 2",
                         "EDGE 2 Mine_10 35 19 27 0 1 4", "EDGE 2 Mine_10 37 18 26 0 1 2",
                         "EDGE 9 Mine_10 35 19 27 0 4 2", "ENTRY 9 BEGIN 35",
                         "EDGE 256 Mine_10 1 0 0 0 11 10", "EDGE 256 Mine_10 1 0 0 1 14 4",
                         "ENTRY 256 END 35", "EDGE 314 Mine_10 37 18 26 0 2 3"],
             "a.trace.ai": ["Mine_10 242 37 1 eCond_CollidePersoZDDNoWithPerso 1",
                            "Mine_10 242 37 1 eProc_SaveSoundEventInSlotMemory -1",
                            "Mine_10 242 37 1 eProc_ChangeOneCustomBit -1",
                            *(f"Mine_10 {t} 37 1 eMetaAction_FrozenWait -1" for t in (242, 254, 266, 278, 290, 302, 314)),
                            "Mine_10 314 37 1 eProc_ChangeOneCustomBit -1",
                            "Mine_10 314 37 1 eProc_SetBrainComputeFrequency -1",
                            "Mine_10 314 37 1 eProc_ChangeMyComport -1"],
             "a.life.log": [f"MARKER_SAVE Mine_10 350 37 1 15 0 {CP} {CP}"],
             "a.interaction.log": [], "a.heading.log": [], "relay.input.log": [],
             "native.input.log": [], "session-test.world.log": []}
    if synthetic:
        plan.update(mode=mine.SYNTHETIC, synthetic_grapple_bit=1095)
        (folder/mine.MARK).write_text(mine.SCOPE+"\n")
        (folder/"checkpoint-state.entry").write_bytes(mine.control_entry())
        native = [0]*32+[12, 12]+[0]*11
        powered = [0]*32+[12, 12, 64]+[0]*10
        files["entry-update.log"] = ["ENTRY Mine_10", "FLAGS 1 0 0 255 0 0 0 0",
                                     "CELLS 1 "+" ".join(map(str, native)), "APPLIED 1",
                                     "FLAGS 2 0 0 255 0 0 0 0", "CELLS 2 "+" ".join(map(str, powered))]
        files["checkpoint.log"].insert(0, "ENTRY Mine_10 PLAYER")
    if synthetic or probe:
        files["a.trace"].append("EDGE 475 Mine_10 65540 5 5 0 1 2")
        files["a.trace.ai"].append("Mine_10 475 1 1 eFunc_GenerateObject -1")
        files["shot.log"] = ["SHOT Mine_10 475 ALLOC 3 2 0 1 13 1 projectiles Alw_Projectile_",
                             "SHOT Mine_10 535 RELEASE 3 2 0 1 13 1 _ _"]
        pool = files["a.pool.log"] = ["SPAWN 2 4 3 projectiles Alw_Projectile_"]
        for i in range(20):
            pool.extend([f"PLACE 2 4 0 {-77+i*.3} {95-i*.35} {47.5+i*.25}", f"FRAME 2 {475+i}"])
    if synthetic:
        files["a.trace"].extend([
            "EDGE 495 Mine_10 65540 5 5 0 2 4",
            "EDGE 495 Mine_10 1 0 0 0 3 8", "EDGE 495 Mine_10 1 0 0 1 3 8",
            "EDGE 495 Mine_10 65540 5 5 0 4 3", "EDGE 500 Mine_10 21 9 20 1 1 2",
            "EDGE 536 Mine_10 1 0 0 0 8 25", "EDGE 536 Mine_10 1 0 0 1 8 16"])
        files["a.trace.ai"].append("Mine_10 500 21 2 eCond_HitByCollider 1")
        files["a.impact.log"] = ["IMPACT Mine_10 495 21 9 20 GWRITE 10 1 1",
                                 "IMPACT Mine_10 500 21 9 20 GREAD 10 1 1"]
    if not probe:
        files["a.trace"].extend(["EDGE 641 Mine_10 38 20 28 0 1 3", "EDGE 720 Mine_10 38 20 28 0 3 4"])
        files["a.trace.ai"].extend(["Mine_10 719 49 1 eCond_CollideWithGround 1",
                                    "Mine_10 720 38 1 eFunc_DistanceToWP -1",
                                    "Mine_10 720 38 1 eCond_Lesser 1",
                                    "Mine_10 720 38 1 eProc_ChangeMyComport -1"])
    for seat in mine.SEATS:
        files[f"p{seat}.log"] = [f"ID {seat}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1", "ROSTER 15",
                                 "GENERATIONS 1 2 3 4", "LEVEL 1 Mine_10"]
        files["relay.input.log"].append(f"RECV 1 {seat} {seat} 1 0 0 0 STALE")
    pilot = mine.pilot_for(plan)
    mask = 0
    for t in range(1, COUNT+1):
        files["a.interaction.log"].append(f"LEVEL {t} {t} Mine_10")
        airborne = (synthetic or probe) and 445 <= t < 550
        files["a.life.log"].append(f"WATER1 {t} 1 0 0 0 {int(not airborne)} 1 1 1")
        # A compact trajectory; #38 only tests distance every fourth step.
        bank = ((450, (-81, 100, 42)), (475, (-78, 97, 46.5)), (495, (-76, 94, 45)),
                (509, (-70, 87, 42)), (534, (-69, 82, 54.5)), (550, (-69.7, 77.5, 59.1)),
                (558, (-67.7, 72.3, 58.4)), (565, (-67, 68, 61.8)), (570, (-69, 63.3, 62)),
                (581, (-77.4, 47.4, 52)), (586, (-80, 44.8, 50.6))) if synthetic else (
                # The direct fixture exercises #38 independently of the #21 path.
                (450, (-84, 96, 42)), (490, (-70, 80, 51)), (525, (-66, 54, 52)), (555, (-84, 44, 51)))
        path = ((393, mine.MARKER), (432, (-84, 102, 43)), *bank,
                (596, (-84, 28, 44)), (625, (-73, -20, 44)), (650, (-73, -37, 42)),
                (680, (-117, -38, 39)), (700, (-125, -6, 37)), (718, (-122, 28, 35)),
                (720, (-122, 30, 35)), (COUNT, (-122, 30, 35)))
        if probe:
            path = (*path[:2], (450, (-81, 100, 42)), (475, (-78, 97, 46.5)), (490, (-77, 96, 46)),
                    (550, (-81, 100, 41)), (COUNT, (-81, 100, 41)))
        (a, start), (b, end) = next((x, y) for x, y in zip(path, path[1:]) if t <= y[0])
        p = tuple(x+max(0., (t-a)/(b-a))*(y-x) for x, y in zip(start, end))
        f = frame(t, p, mask)
        if synthetic:
            f["FLAGS"] = "0 0 255 0 1 1 0".split()
            f["CELLS"] = list(map(str, powered))
        if synthetic or probe:
            f["KEYS"][4] = "8193"
            f["WORLD"][2] = "2"
            f["WORLD"].append("21,Lums,BNT_grappinable,14,0,0,-70.2247,86.9393,53.7275")
            if synthetic and 495 <= t < 535:
                f["KEYS"][8] = str((66 if t < 530 else 65) << 16)
        seq = (t-1)//3+1
        applied = seq if t > 3 else 0
        f["SAMPLES"] = [str(x) for seat in mine.SEATS for x in (seat if applied else 0, applied)]
        if mask:
            files["a.heading.log"].append(f"HEADING1 {t} 1 13 Mine_10 {mask} 1 {seq} 16385 0 1")
        command = pilot.step(t, f)
        common = [f"{k} {t} "+" ".join(f[k]) for k in ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS")]
        pair = [f"{k} {t} "+" ".join(f[k]) for k in ("STATE", "WORLD")]
        files["session-test.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} 1 2 3 4",
                                                 f"SAMPLES {t} "+" ".join(f["SAMPLES"]), *pair])
        for seat in mine.SEATS:
            wire = files[f"p{seat}.log"]
            wire.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", f"SAMPLE {t} {applied}", *pair])
            if applied:
                files["native.input.log"].append(f"POLL {t} {seat} {seq} {seat} {mask if seat == 1 else 0} 0 OK 0")
            if t % 3 == 0 and t < COUNT:
                k = command if seat == 1 else 0
                wire.append(f"INPUTT {seq+1} {k} {t}"+(" 16385" if k else ""))
                files["relay.input.log"].extend([f"RECV {t} {seat} {seat} {seq+1} {k} {t} {t} OK",
                                                 f"COMMIT {t} {seat} {seat} {seq+1} {k} {t} {seat} OK"])
            if t == 362 and not synthetic:
                wire.append("SAVED 350 Mine_10")
        files["native.input.log"].append(f"FRAME {t} {t}")
        if t % 3 == 0:
            mask = command
    for name, lines in files.items():
        (folder/name).write_text("".join(line+"\n" for line in lines), encoding="ascii")
    seal(folder, plan)
    return plan


class Recording(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(work.cleanup)
        cls.folder = Path(work.name)
        cls.plan = fixture(cls.folder)

    def test_arrival_without_adapter(self):
        with patch.object(mine.host, "session", side_effect=AssertionError("not offline")):
            result = mine.audit(self.folder)
        self.assertEqual(result["verified"], ["approach", "arrival"])
        self.assertEqual(result["arrival"], 720)
        self.assertEqual(result["marker_37"], dict(contact=242, completed=314))
        self.assertEqual(result["committed_37"], dict(tick=350, seat=1, owner=1))
        self.assertFalse(result["campaign_credit"])
        self.assertIsNone(result["pilot"]["scene"])
        self.assertFalse(mine.inspect(self.folder, synthetic_grapple=True)["diagnostic_passed"])

    def test_archived_low_shot_is_observed_but_rejected(self):
        source = mine.ROOT/"buildlogs/evidence/diagnostic-mine-2jur7fii"
        if not source.is_dir():
            self.skipTest("Mine low-bank recording not installed")
        result = mine.inspect(source)
        self.assertFalse(result["passed"])
        self.assertEqual(result["world_keys"][1095], [(1, False)])
        self.assertEqual(result["pilot"]["jump"], 486)
        attempt = result["swing_attempt"]
        self.assertEqual((attempt["first_jump"], attempt["first_space"], attempt["first_clip"]), (487, 496, None))
        self.assertEqual(attempt["shot"]["launch"], 502)
        self.assertGreater(attempt["shot"]["pitch_to_21"], 54)
        self.assertEqual(attempt["shot"]["closest"], (8.9394, 545))
        self.assertIn(["DEATH", "663", "1"], result["life_events"])
        self.assertIn("Native death", result["error"])

    def test_r19_verified_wait_then_locked_before_any_jump(self):
        source = mine.ROOT/"buildlogs/evidence/diagnostic-mine-lo_gh8u5"
        if not source.is_dir():
            self.skipTest("Mine r19 recording not installed")
        result = mine.inspect(source)
        self.assertFalse(result["passed"] or result["campaign_credit"])
        self.assertEqual(result["verified"], ["approach"], result.get("error"))
        self.assertEqual(result["marker_37"], dict(contact=242, completed=314))
        self.assertEqual(result["committed_37"], dict(tick=267, seat=1, owner=1))
        self.assertEqual(result["driven"], 95)
        self.assertEqual(result["pilot"]["blocked"], (493, "World 1095 clear"))
        self.assertIn("Blocked at #21", result["error"])
        self.assertEqual(result["swing_attempt"], dict(world_1095=[(1, False)], first_jump=None,
                                                      first_space=None, first_clip=None))
        # Replay only the common input prefix. Subsequent r19 poses are
        # not observations of the new jump.
        frames = mine.host_frames(source)
        pilot = mine.pilot_for(dict(stage="arrival", route=mine.PROBE))
        sent = {int(r[3]): int(r[2]) for r in mine.rows(source/"p1.log", socket=True) if r[0] == "INPUTT"}
        for t in range(1, 490):
            mask = pilot.step(t, frames[t])
            if t % 3 == 0:
                self.assertEqual(mask, sent[t] if t < 489 else 5 | mine.JUMP)
        self.assertEqual(pilot.jump, 489)
        self.assertEqual(sent[489], 5)

    def reject(self, name, old, new, error, reseal=True):
        path = self.folder/name
        raw = path.read_bytes()
        self.assertIn(old, raw)
        try:
            path.write_bytes(raw.replace(old, new, 1))
            if reseal:
                seal(self.folder, self.plan)
            with self.assertRaisesRegex(ValueError, error):
                mine.audit(self.folder)
        finally:
            path.write_bytes(raw)
            seal(self.folder, self.plan)

    def test_no_proximity_only_or_injected_progress(self):
        self.reject("a.trace", b"38 20 28 0 3 4", b"38 20 28 0 3 5", "#38")
        self.reject("a.trace.ai", b"eCond_Lesser 1", b"eCond_Lesser 0", "range trigger")
        self.reject("a.trace.ai", b"WithPerso 1", b"WithPerso 0", "#37")
        self.reject("checkpoint.log", b"OVERLAP", b"TEST", "forced")
        self.reject("a.interaction.log", b"LEVEL 10 10", b"LEVEL 10 11", "clock")

    def test_marker_requires_a_single_contact_and_complete_native_wait(self):
        self.reject("a.trace.ai", b"278 37 1 eMetaAction", b"279 37 1 eMetaAction", "#37")
        self.reject("a.trace.ai", b"314 37 1 eProc_ChangeOneCustomBit", b"314 37 1 eProc_Other", "#37")
        self.reject("a.trace.ai", b"266 37 1 eMetaAction_FrozenWait -1",
                    b"266 37 1 eCond_CollidePersoZDDNoWithPerso 1", "#37")
        self.reject("a.trace", b"EDGE 314 Mine_10 37", b"EDGE 315 Mine_10 37", "#37")

    def test_audit_replays_peer_commands_and_applied_samples(self):
        self.reject("p2.log", b"ACTIVE 409 15", b"ACTIVE 409 7", "changed evidence", False)
        self.reject("p2.log", b"ACTIVE 409 15", b"ACTIVE 409 7", "divergent ACTIVE")
        self.reject("p3.log", b"SAMPLE 409 137", b"SAMPLE 409 135", "divergent SAMPLE")
        self.reject("p4.log", b"INPUTT 2 0 3", b"INPUTT 2 1 3", "timed command")
        self.reject("native.input.log", b"POLL 409 1 137 1", b"POLL 409 1 137 3", "unbound")
        self.reject("p4.log", b"SAVED 350", b"SAVED 349", "SAVED")


class GrappleControl(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)

    def test_locked_or_absent_target_brakes_and_never_arms(self):
        for missing in ("key", "actor", "cells"):
            pilot = mine.Pilot("arrival")
            pilot.depart, pilot.leg = 393, 2
            f = frame(450, (-81, 100, 42))
            if missing != "actor":
                f["WORLD"].append("21,Lums,BNT_grappinable,14,0,0,-70.2247,86.9393,53.7275")
            if missing == "cells":
                del f["CELLS"]
            elif missing == "actor":
                f["CELLS"][34] = "64"
            self.assertEqual(pilot.step(450, f), 0)
            self.assertTrue(pilot.blocked)
            self.assertIsNone(pilot.jump)

    def test_echo_then_angle_then_rising_far_side(self):
        pilot = mine.Pilot("arrival")
        pilot.depart, pilot.leg = 393, 2

        def step(t, p, mask=0, clip=0, yaw=8193):
            f = frame(t, p, mask)
            f["WORLD"].append("21,Lums,BNT_grappinable,14,0,0,-70.2247,86.9393,53.7275")
            f["CELLS"][34] = "64"
            f["KEYS"][4] = str(yaw)
            f["KEYS"][8] = str(clip << 16)
            return pilot.step(t, f)

        self.assertTrue(step(450, (-81, 100, 42)) & mine.JUMP)
        step(455, (-81, 100, 42), mine.JUMP)
        self.assertFalse(step(473, (-79, 98, 45)) & mine.FIRE)
        self.assertFalse(step(476, (-74.7, 94.88, 42.47)) & mine.FIRE)
        self.assertFalse(step(477, (-78, 97, 46.5), yaw=32769) & mine.FIRE)
        self.assertFalse(step(479, (-78, 97, 46.5)) & mine.FIRE)
        self.assertFalse(step(480, (-78, 97, 46.5), mine.JUMP) & mine.FIRE)
        self.assertTrue(step(483, (-78, 97, 46.5)) & mine.FIRE)
        step(485, (-78, 97, 46.5), mine.FIRE)
        self.assertFalse(step(495, (-76, 94, 45)) & mine.FIRE)
        step(500, (-75, 93, 44), clip=66)
        step(515, (-70, 87, 42), clip=66)
        self.assertFalse(step(540, (-70, 82, 47), clip=66) & mine.JUMP)
        self.assertFalse(step(585, (-70, 89, 55), clip=65) & mine.JUMP)
        self.assertFalse(step(588, (-70, 82, 55), clip=0) & mine.JUMP)
        self.assertFalse(step(591, (-70, 82, 55), mine.JUMP, clip=65) & mine.JUMP)
        self.assertFalse(step(593, (-70, 82, 55), clip=65) & mine.JUMP)
        self.assertTrue(step(594, (-70, 82, 55), clip=65) & mine.JUMP)
        self.assertEqual(pilot.release, 594)
        step(620, (-69.7, 77.5, 58.8), clip=99)
        self.assertNotIn("swing", pilot.reached)

    def test_locked_probe_turns_back_and_cannot_pass_even_after_a_close_shot(self):
        plan = fixture(self.folder, probe=True)
        result = mine.inspect(self.folder)
        self.assertEqual(result["verified"], ["approach"], result.get("error"))
        self.assertFalse(result["passed"] or result["campaign_credit"])
        self.assertEqual(result["air_shot"]["launch"], 475)
        self.assertLess(result["swing_attempt"]["shot"]["closest"][0], 3)
        self.assertIsNone(result["pilot"]["swing"])
        self.assertIsNone(result["pilot"]["release"])
        self.assertIn("World 1095 clear", result["error"])
        sent = {int(r[3]): int(r[2]) for r in mine.rows(self.folder/"p1.log", socket=True) if r[0] == "INPUTT"}
        self.assertEqual([t for t, mask in sent.items() if mask & mine.FIRE], [468, 471, 474, 477])
        self.assertEqual(sent[480], 10)
        self.assertFalse(any(mask for t, mask in sent.items() if t >= 516))
        # An altered lease cannot supply even the ordinary shot evidence.
        shot = self.folder/"shot.log"
        raw = shot.read_bytes()
        shot.write_bytes(raw.replace(b"0 1 13 1", b"0 1 14 1"))
        seal(self.folder, plan)
        self.assertIn("Unbound P1 shot", mine.inspect(self.folder)["error"])
        shot.write_bytes(raw.replace(b"SHOT Mine_10 535", b"SHOT Mine_10 490 ALLOC 3 3 0 1 13 1 _ _\nSHOT Mine_10 535"))
        seal(self.folder, plan)
        self.assertIn("projectile lifetime", mine.inspect(self.folder)["error"])
        with patch.object(mine, "layout", side_effect=AssertionError("not offline")), \
                self.assertRaisesRegex(ValueError, "locked direct"):
            mine.record("arrival", 750, 600, probe_shot=True, synthetic_grapple=True)

    def test_control_is_opt_in_unsaved_and_bound_to_native_tether(self):
        plan = fixture(self.folder, synthetic=True)
        with patch.object(mine, "Campaign", side_effect=AssertionError("opened campaign")), \
                patch.object(mine.Progress, "for_campaign", side_effect=AssertionError("opened slot")):
            result = mine.inspect(self.folder, synthetic_grapple=True)
        self.assertTrue(result["diagnostic_passed"], result.get("error"))
        self.assertFalse(result["passed"] or result["verified"] or result["campaign_credit"])
        self.assertEqual(result["diagnostic_verified"], ["approach", "arrival"])
        self.assertEqual(result["grapple"]["attached"], 495)
        self.assertEqual(result["grapple"]["release"], 535)
        self.assertIsNone(result["committed_37"])
        with self.assertRaisesRegex(ValueError, "Synthetic"):
            mine.audit(self.folder)
        for name, old, new, error in (
                ("entry-update.log", b"12 12 64", b"12 12 65", "only World 1095"),
                ("entry-update.log", b"APPLIED 1", b"APPLIED 0", "only World 1095"),
                ("checkpoint-state.entry", b"Mine_10", b"Mine_11", "synthetic grapple entry"),
                ("shot.log", b"0 1 13 1", b"0 2 13 1", "Unbound P1 shot"),
                ("a.impact.log", b"GREAD 10 1 1", b"GREAD 10 1 0", "acknowledgement"),
                ("a.trace.ai", b"HitByCollider 1", b"HitByCollider 0", "linked native grapple"),
                ("a.trace", b"0 8 25", b"0 8 26", "release jump"),
                ("p3.log", b"12 12 64", b"12 12 0", "divergent CELLS")):
            with self.subTest(name=name, old=old):
                path = self.folder/name
                raw = path.read_bytes()
                self.assertIn(old, raw)
                path.write_bytes(raw.replace(old, new, 1))
                seal(self.folder, plan)
                result = mine.inspect(self.folder, synthetic_grapple=True)
                self.assertFalse(result["diagnostic_passed"] or result["passed"])
                self.assertIn(error, result["error"])
                path.write_bytes(raw)
        # A relabelled manifest and stripped marker cannot convert this to direct evidence.
        plan.update(mode="diagnostic-start")
        del plan["synthetic_grapple_bit"]
        for name in (mine.MARK, "checkpoint-state.entry", "entry-update.log"):
            (self.folder/name).unlink()
            seal(self.folder, plan)
            with self.assertRaisesRegex(ValueError, "Synthetic|Unexpected 1095"):
                mine.audit(self.folder)

    def test_private_recorder_stages_after_listen_before_claim_without_a_save(self):
        peers, roots = [], []
        done = None

        async def host(work, args, closed):
            nonlocal done
            done = asyncio.Event()
            self.assertIsNone(args.campaign)
            self.assertEqual((args.bind, args.level, args.players, args.capacity), ("127.0.0.1", "Mine_10", 4, 4))
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertFalse({"OSO_ENTRY", "OSO_TEST_LEVEL_NEXT", "OSO_TEST_CHECKPOINT",
                              "OSO_TEST_LATE_ENTRY", "R2_REGRESS_CHEAT"} & os.environ.keys())
            self.assertFalse(list(work.iterdir()))
            roots.append(work)
            args.port = 1234
            await asyncio.wait_for(done.wait(), 2)

        async def connect(address, *, claim):
            self.assertTrue(claim)
            self.assertEqual(address, "127.0.0.1:1234")
            root, = roots
            path, = root.iterdir()
            self.assertEqual(path.name, "checkpoint-state.entry")
            entry = path.read_bytes()
            self.assertTrue(mine.cp.valid_entry(entry, "Mine_10", 1))
            self.assertEqual(mine.cp.registered_awards(entry), {1095})
            fields = mine.world_fields(entry)
            self.assertEqual(len(fields), 52)
            self.assertEqual([int.from_bytes(fields[k][-1], "little") for k in mine.FLAGS+mine.WORDS],
                             [0, 0, 255, 0, 0, 0, 0]+[0]*32+[12, 12, 64]+[0]*10)
            peer = SimpleNamespace(slot=len(peers)+1, token=True, close=AsyncMock())
            peers.append(peer)
            return peer

        async def stream(peer, folder, plan):
            if peer.slot == 4:
                done.set()

        with patch.object(mine, "ROOT", self.folder), patch.object(mine, "layout"), \
                patch.object(mine, "EXE", Path(__file__)), patch.object(mine.host, "session", host), \
                patch.object(mine.host, "campaign_writer", side_effect=AssertionError("writer")), \
                patch.object(mine.Client, "connect", connect), patch.object(mine, "stream", stream), \
                patch.dict(os.environ, OSO_ENTRY="x", OSO_TEST_LEVEL_NEXT="1", OSO_TEST_CHECKPOINT="10",
                           OSO_TEST_LATE_ENTRY="1", R2_REGRESS_CHEAT="yes"):
            folder = mine.record("arrival", 3000, 600, synthetic_grapple=True)
            self.assertEqual(os.environ["OSO_ENTRY"], "x")
        self.assertEqual(len(peers), 4)
        self.assertFalse(roots[0].exists())
        self.assertFalse(list(folder.glob("campaign.json*")))
        self.assertTrue((folder/mine.MARK).exists())
        self.assertFalse(mine.inspect(folder)["passed"])


class Boarding(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)
        votes = [(tick, 9, 15, mask) for tick, mask in zip((10, 12, 14, 16, 42), mine.VOTE_MASKS)]
        peers = {s: dict(votes=votes, decision=(votes[s][0]-1, 9)) for s in mine.SEATS}
        (self.folder/"accepted.log").write_text("".join(
            f"ACCEPT {t} {t-1} 9 {s} {s} {s}\n" for s, (t, *_) in enumerate(votes[1:], 1)))
        (self.folder/"skip-applied.txt").write_text("43 9 Mine_10 15\n")
        edges = {38: [(10, 0, 3, 4), (70, 0, 4, 2)], 19: [(73, 0, 1, 2)], 44: [(2, 0, 1, 2)]}
        for a, b in ((11, 16), (18, 45), (46, 49), (50, 53), (54, 57)):
            edges[44].extend([(a, 0, 2, 3), (b, 0, 3, 2)])
        self.report = dict(arrival=10, movies=[(10, "SCENE", 9), (74, "END_SCENE", 9)], peers=peers, edges=edges)
        self.calls = {(44, 1, mine.HELD, 0): [20, 30, 40, 43], (44, 1, mine.HELD, 1): [44, 48, 52, 56],
                      (39, 1, "eProc_DesactivateObject", -1): [11, 69],
                      (39, 1, "eProc_FixePositionPerso", -1): [67, 67],
                      (39, 1, "eProc_ChangeOneCustomBit", -1): [67],
                      (39, 1, "eProc_ActivateBut", -1): [69], (39, 1, "eProc_RelativeMovePerso", -1): [69],
                      (38, 1, "eProc_SetBooleanInArray", -1): [71], (38, 3, "eProc_ActivateObject", -1): [71],
                      (19, 2, "eProc_SetMainActor", -1): [73], (19, 2, mine.HELD, 1): [151, 174],
                      (19, 2, "eFunc_GenerateObject", -1): [151, 174],
                      (19, 2, "eProc_ReadAnalogJoystick", -1): list(range(74, 221, 2))}
        self.pilot = mine.Pilot("control")
        self.pilot.depart = 1
        self.frames = {}
        yaw = mask = 0
        for t in range(1, 221):
            p = mine.BOARD if t < 74 else (-140, 10-t*.3, 40)
            f = self.frames[t] = frame(t, p, mask, 9 if 10 <= t < 74 else 0)
            if t >= 71:
                f["CELLS"][34] = str(1 << 27)
            if t >= 74:
                yaw += .01*((mask == 4)-(mask == 8))
                x, y = round(math.cos(yaw)*32767), round(math.sin(yaw)*32767)
                f["VEHICLE"] = ["19", "14", "18", "2", "1", "1", "14", *f["STATE"][:3],
                                *map(str, (x, y, 0, -y, x, 0)), "0", "60", "60"]
                f["SAMPLES"] = ["1", str(t)]+["0"]*6
            command = self.pilot.step(t, f)
            if t % 3 == 0:
                mask = command

    def dialogue(self):
        mine.dialogue(self.folder, self.frames, self.calls, self.report)

    def test_p4_socket_waits_for_current_ballot_and_stays_neutral(self):
        # Feed a local byte stream only. No listener, relay or native process.
        async def replay():
            reader = asyncio.StreamReader()
            sent = []

            async def drain():
                pass

            peer = SimpleNamespace(slot=4, seq=0, _line=reader.readline,
                                   writer=SimpleNamespace(write=sent.append, drain=drain))
            for t in range(1, 481):
                p = mine.MARKER if t < 420 else mine.BOARD
                f = frame(t, p, scene=9 if t >= 420 else 0)
                for kind in ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "STATE", "EXTRA", "WORLD"):
                    reader.feed_data(f"{kind} {t} {' '.join(f[kind])}\n".encode())
                if t in (422, 450):
                    reader.feed_data(f"VOTE {t} 9 15 7\n".encode())
            reader.feed_eof()
            await mine.stream(peer, self.folder, dict(stage="control", ticks=480, delay=30))
            return sent

        sent = asyncio.run(replay())
        self.assertEqual([s for s in sent if s.startswith(b"SKIP")], [b"SKIP 450 9\n"])
        self.assertTrue(all(s.split()[2] == b"0" for s in sent if s.startswith(b"INPUTT")))
        self.assertIn(b"SKIP 450 9\n", (self.folder/"p4.log").read_bytes())

    def test_only_current_unanimous_ballot_and_distinct_waits(self):
        self.dialogue()
        self.assertEqual(self.report["dialogue"]["answers"], [44, 48, 52, 56])
        self.assertFalse(mine.ballot("control", 4, self.pilot, (16, 9, 15, 7), 39, 9, 30))
        self.assertTrue(mine.ballot("control", 4, self.pilot, (16, 9, 15, 7), 40, 9, 30))
        self.assertFalse(mine.ballot("arrival", 4, self.pilot, (16, 9, 15, 7), 40, 9, 30))
        with patch.dict(self.calls, {(44, 1, mine.HELD, 1): [44, 44, 52, 56]}):
            with self.assertRaisesRegex(ValueError, "outside"):
                self.dialogue()
        with patch.dict(self.calls, {(38, 2, "eCond_JustPressedBut", 1): [50]}):
            with self.assertRaisesRegex(ValueError, "Skipped"):
                self.dialogue()
        self.report["peers"][4]["decision"] = (15, 9)
        with self.assertRaisesRegex(ValueError, "reassigned"):
            self.dialogue()

    def test_native_launch_and_applied_control(self):
        self.dialogue()
        mine.launch(self.frames, self.calls, self.report)
        mine.control(self.frames, self.pilot, self.calls, self.report)
        self.assertEqual(self.report["launch"]["installed"], 74)
        with patch.dict(self.calls, {(19, 2, "eFunc_GenerateObject", -1): [151]}):
            with self.assertRaisesRegex(ValueError, "fire"):
                mine.control(self.frames, self.pilot, self.calls, self.report)
        for t, f in self.frames.items():
            if t >= 74:
                f["VEHICLE"][13:16] = ["0", "32767", "0"]
        with self.assertRaisesRegex(ValueError, "steering"):
            mine.control(self.frames, self.pilot, self.calls, self.report)
        self.frames[74]["VEHICLE"][2] = "17"
        with self.assertRaisesRegex(ValueError, "installed ship"):
            mine.launch(self.frames, self.calls, self.report)


if __name__ == "__main__":
    unittest.main()
