"""Synthetic, disposable offline journals. No host, game process or installed save."""
from collections import defaultdict
from contextlib import contextmanager
import asyncio
import json
import math
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import glob_rescue as glob


END = 300
LAST = END+90


def native_logs():
    edges = [
        "VISIT 1 GLob_10", "EDGE 1 GLob_10 30 18 29 0 1 2", "EDGE 1 GLob_10 36 25 34 0 1 2",
        "EDGE 2 GLob_10 31 21 30 0 1 3", "EDGE 2 GLob_10 37 18 35 0 1 4",
        "EDGE 9 GLob_10 37 18 35 0 4 2", "ENTRY 9 BEGIN 37",
        "EDGE 12 GLob_10 1 0 0 1 2 4", "ENTRY 12 END 37", "EDGE 14 GLob_10 23 16 22 0 1 5",
        "EDGE 26 GLob_10 31 21 30 0 3 5", "EDGE 60 GLob_10 30 18 29 0 2 8",
        "EDGE 61 GLob_10 36 25 34 0 2 4", "EDGE 65 GLob_10 36 25 34 0 4 3",
        "EDGE 66 GLob_10 35 24 33 0 1 2", "EDGE 102 GLob_10 35 24 33 0 2 4",
        "EDGE 130 GLob_10 32 21 30 0 1 3", "EDGE 132 GLob_10 46 27 39 0 1 3",
        "EDGE 133 GLob_10 74 31 47 0 1 6", "EDGE 133 GLob_10 73 31 46 0 1 2",
        "EDGE 133 GLob_10 75 32 48 0 1 2", "EDGE 161 GLob_10 32 21 30 0 3 5",
        "EDGE 169 GLob_10 74 31 47 0 6 4", "AUTO 169 SCENE 74 1"]
    calls = []

    def op(t, uid, *items, rule=1):
        for item in items:
            name, result = (item, -1) if isinstance(item, str) else item
            calls.append((t, f"GLob_10 {t} {uid} {rule} {name} {result}"))

    change, action = "eProc_ChangeOneCustomBit", "eProc_ChangeMyComport"
    read = ("eCond_IsCustomBitSet", 1)
    op(60, 23, ("eCond_HitByCollider", 1), "eProc_ChangeAction", change, ("GLOB_SWITCH_HIT", 28))
    op(61, 36, read, action)
    op(65, 36, change, ("GLOB_CAGE_OPEN", 28), "eProc_SetBooleanInArray", action)
    op(66, 35, read, action)
    op(132, 46, "eFunc_GetBooleanInArray", action)
    op(161, 32, ("eCond_HitByCollider", 1))
    op(165, 32, "eProc_KillPerso", ("GLOB_GUARD_RETIRED", 32), rule=3)
    op(166, 46, "eFunc_DistanceToPerso", ("eCond_Lesser", 1), ("eCond_IsInReflexComport", 1),
       ("eCond_Et", 1), ("eCond_IsValidObject", 0), change, change, ("GLOB_FIRST_SEAT", 2))
    op(169, 74, read, ("eCond_IsCurrentStateCustomBitSet", 0), "eProc_ChangeAction", change, change, action)
    op(170, 74, ("eCond_JustPressedBut", 0), rule=2)
    for i in range(10):
        at = 174+10*i
        edges.extend([f"EDGE {at} GLob_10 73 31 46 0 2 3", f"EDGE {at+8} GLob_10 73 31 46 0 3 2"])
        op(at, 73, action, "eFunc_TextAffiche")
        if i in (7, 8):
            if i == 7:
                op(at+1, 73, ("eCond_PressedBut", 0))
            op(at+6, 73, ("eCond_PressedBut", 1))
            op(at+7, 73, change, rule=2)
            op(at+8, 74, read, change, rule=3)
    edges.extend(["EDGE 299 GLob_10 74 31 47 0 4 2", "AUTO 299 END_SCENE 74 1",
                  "BOUNDARY 300 EXIT glob_20 0"])
    op(299, 74, "eProc_SetHitPointsMax", ("GLOB_SIGNAL_99", 75), action, rule=3)
    op(299, 74, "eProc_SetBooleanInArray")
    for i, t in enumerate([172, 182, 192, 222, 232, 236, 242, 265, END]):
        if i < 8:
            op(t-1, 74, "eProc_SetHitPointsMax", rule=3)
        op(t, 75, "eFunc_GetHitPointsMax", ("eCond_Different", 1), "eProc_SetHitPointsMax",
           *([("eCond_Equal", 0)]*i), ("eCond_Equal", 1))
        if i == 0:
            op(t, 75, ("eCond_IsValidObject", 1), "eProc_KillPerso")
        if i < 8:
            op(t, 75, "eProc_ChangeAction")
    op(END, 75, "eProc_SetBooleanInArray", "eProc_SetBooleanInArray", "eProc_SetHitPointsInit",
       "eFunc_GetHitPoints", "eProc_ChangeMap", ("GLOB_NATIVE_REQUEST_SEAT", 2))
    return edges, [row for _, row in sorted(calls, key=lambda pair: pair[0])]


def text(items):
    return " ".join(map(str, items))


def cells(t):
    words = world_padding()
    for k, since in ((958, 65), (1143, 299), (978, END)):
        if t >= since:
            words[(k-1)//32] |= 1 << ((k-1) % 32)
    return text(words)


def escort(t):
    points = [(66, glob.GLOBOX), (80, (16730, -3313, -18552)), (105, (16728, -3375, -18582)),
              (133, (16783, -3393, -18568)), (160, glob.FINISH)]
    for (a, start), (b, stop) in zip(points, points[1:]):
        if t <= b:
            return tuple(round(x+(y-x)*max(0, t-a)/(b-a), 3) for x, y in zip(start, stop))
    return glob.FINISH


def world(t):
    records = []
    if t <= END:
        for uid, dead in ((31, 30), (32, 165)):
            state = "14,6" if t < dead else "11,0"
            records.append(f"{uid},pirate_sbire,ARG_SimpleSbire,{state},6,0,0,0")
        if t <= 170:
            position = ",".join(map(str, escort(t)))
            records.append("35,globox,ARG_Fast_Globox,78,0,0,"+position)
    return text([12, 12, len(records), 0, *records])


def journal(root, origin=None):
    logs = defaultdict(list)
    logs["a.trace"], logs["a.trace.ai"] = native_logs()
    logs["b.trace"] = ["VISIT 1 GLob_20", "EDGE 1 GLob_20 63 35 47 0 1 3"]
    logs["a.impact.log"] = ["IMPACT GLob_10 25 31 21 30 WRITE 10 2 1",
                            "IMPACT GLob_10 26 31 21 30 READ 10 2 1",
                            "IMPACT GLob_10 160 32 21 30 WRITE 10 2 1",
                            "IMPACT GLob_10 161 32 21 30 READ 10 2 1"]
    logs["shot.log"] = ["SHOT GLob_10 39 ALLOC 3 15 0 2 2 1 projectiles Alw_Projectile_"]
    logs["a.pool.log"] = ["SPAWN 2 89 3 projectiles Alw_Projectile_"]
    for t in range(39, 60):
        xyz = text(round(a+(t-39)*(b-a)/20, 3) for a, b in zip(glob.RANGE, glob.SWITCH))
        logs["a.pool.log"].extend([f"PLACE 2 89 0 {xyz}", f"FRAME 2 {t}"])
    logs["a.pool.log"].extend(["RETIRE 2 89", "FRAME 2 60"])
    logs["dialogue.log"] = ["249 1 GLob_10 15"]
    for seat in range(1, 5):
        logs["accepted.log"].append(f"ACCEPT {244+seat} {244+seat} 1 {seat} {seat} {seat}")
        logs[f"p{seat}.log"] = [f"ID {seat}", "TIMED 1", "HEADING 1", "INPUTT 1 0 0", "ROSTER 15",
                                "GENERATIONS 1 2 3 4", "LEVEL 1 GLob_10"+(" 210 1 6" if origin else "")]
    masks = [0]*4
    for t in range(1, LAST+1):
        stem, level, local = ("a", "GLob_10", t) if t <= END else ("b", "GLob_20", t-END)
        logs[stem+".interaction.log"].append(f"LEVEL {t} {local} {level}")
        logs[stem+".life.log"].append(f"LIFE {t} 0")
        if t < 38:
            ratio, points = (t-1)/37, zip(glob.SPAWN, glob.RANGE)
        elif t <= 80:
            ratio, points = max(0, (t-64)/16), zip(glob.RANGE, escort(80))
        else:
            ratio, points = 1, zip(glob.RANGE, escort(t))
        pos = text(round(a+ratio*(b-a), 3) for a, b in points)
        if masks[1]:
            logs["a.movement.log"].append(
                f"MOVE1 {t} 2 2 GLob_10 {masks[1]} 29439 {masks[1]} 767 1 0 {prev}")
        prev = pos
        frame = dict(CREDIT="0 0 -1", FLAGS="0 0 0 0 0 0 0", CELLS=cells(t), MAXHP="30 30",
                     SCENE=int(169 <= t < 299), EGATE=0, EXTRA="12 1 2 3 12 30 1 2 3 12 30",
                     KEYS=text(masks+[0]*8), STATE="1 2 3 1 "+pos, WORLD=world(t))
        samples = []
        for seat in range(1, 5):
            peer = logs[f"p{seat}.log"]
            if t == END+1:
                peer.append(f"LEVEL {t} GLob_20 0 1 7")
            seq = (t-1)//3+1
            sample = seq if local > 3 else 0
            samples.extend([seat, sample] if sample else [0, 0])
            if sample:
                logs["native.input.log"].append(f"POLL {t} {seat} {seq} {seat} {masks[seat-1]} 0 OK 0")
            peer.append(f"LIFE {t} 0 0")
            for k, v in frame.items():
                if k == "STATE":
                    peer.extend([f"ACTIVE {t} 15", f"SAMPLE {t} {sample}"])
                peer.append(f"{k} {t} {v}")
            if t % 3 == 0 and t < LAST:
                mask = 32 if t in (21, 36, 45, 156) else 1 if 12 <= t < 36 or 66 <= t < 156 else 0
                key = masks[seat-1] = mask if seat == 2 else 0
                peer.append(f"INPUTT {seq+1} {key} {t} 16385")
                logs["relay.input.log"].extend([f"RECV {t} {seat} {seat} {seq+1} {key} {t} {t} OK",
                                               f"COMMIT {t} {seat} {seat} {seq+1} {key} {t} {seat} OK"])
            if t == 244+seat:
                peer.append(f"SKIP {t} 1")
            if 244 <= t <= 248:
                peer.append(f"VOTE {t} 1 15 {(1 << (t-244))-1}")
        logs["native.input.log"].append(f"FRAME {t} {t}")
        logs["session.world.log"].extend([f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} {text(samples)}", f"LIFE {t} 0 0 0 0 0"])
        logs["session.world.log"].extend(f"{k} {t} {v}" for k, v in frame.items())
    for name, lines in logs.items():
        (root/name).write_text("\n".join(lines)+"\n")
    # Disposable OSP2 fixture; no installed profile or running supervisor.
    final = root/"final"
    final.mkdir()
    (root/"initial").mkdir()
    if origin:
        game = Campaign(root/"campaign.json", ["Jail_10", "GLob_30", "GLob_10", "GLob_20"],
                        "Jail_10", dedicated=True)
        game.advance("GLob_30", (0, 1, 5))
        prior = world_snapshot("GLob_10", 123, player=True)
        game.advance("GLob_10", (210, 1, 6), prepare=Progress.prepare_transfer(prior))
        glob.copy_campaign(root, origin)
        (origin/"exit-proof.txt").write_text("123 GLob_30 GLob_10 0\n")
        (origin/"transition-entry.txt").write_text("123 210 1 6\n")
        (origin/"transition.txt").write_text("123 glob_10\n")
        (origin/"checkpoint-state.exit").write_bytes(prior)
        (origin/"a.trace").write_text("VISIT 1 GLob_30\nBOUNDARY 123 EXIT glob_10 0\n")
        (origin/"a.trace.ai").write_text("GLob_30 123 46 1 eProc_ChangeMap -1\n")
        (root/"checkpoint-state.entry").write_bytes(prior)
    else:
        game = Campaign(root/"campaign.json", ["GLob_10", "GLob_20"], "GLob_10", dedicated=True)
        (root/glob.DIRECT).write_text("Synthetic diagnostic\n")
    glob.copy_campaign(root, root/"initial")
    raw = world_snapshot("GLob_20", END, player=True, keys=(958, 978, 1143))
    game.advance("GLob_20", (0, 1, 7), prepare=Progress.prepare_transfer(raw))
    (root/"checkpoint-state.exit").write_bytes(raw)
    (root/"exit-proof.txt").write_text("300 GLob_10 glob_20 0\n")
    (root/"transition-entry.txt").write_text("300 0 1 7\n")
    (root/"transition.txt").write_text("300 glob_20\n")
    (final/"checkpoint-state.entry").write_bytes(raw)
    (final/"checkpoint.log").write_text(("ENTRY GLob_10 PLAYER\n" if origin else "")+"ENTRY GLob_20 PLAYER\n")
    incoming = (f"ENTRY GLob_10\nFLAGS 1 0 0 0 0 0 0 0\nCELLS 1 {cells(1)}\nAPPLIED 1\n"
                f"FLAGS 2 0 0 0 0 0 0 0\nCELLS 2 {cells(1)}\n") if origin else ""
    (final/"entry-update.log").write_text(
        incoming+f"ENTRY GLob_20\nFLAGS 1 0 0 0 0 0 0 0\nCELLS 1 {cells(1)}\nAPPLIED 1\n"
        f"FLAGS 2 0 0 0 0 0 0 0\nCELLS 2 {cells(END)}\n")
    seal(root)


def seal(root):
    meta = dict(mode="direct" if (root/glob.DIRECT).exists() else "entry", budget=LAST,
                watch=glob.WATCH, files=glob.inventory(root), host="b"*64,
                rules=glob.digest(glob.RULES), sna=glob.DIGESTS[glob.SNA], fix=glob.KNOWN["Fix.sna"])
    (root/"handoff.json").write_text(json.dumps(meta))


class RescueApproach(unittest.TestCase):
    def frame(self, point, clip=2):
        return dict(STATE=["0", "0", "0", "1", *map(str, point)],
                    WORLD=["12", "12", "1", "0",
                           "31,pirate_sbire,ARG_SimpleSbire,46,15,15,16779.1,-3271.56,-18550.5"],
                    EXTRA="12 0 0 0 12 30 0 0 0 12 30".split(), MAXHP=["30", "30"],
                    SCENE=["0"], EGATE=["0"], LIFE=["0", "0"], CELLS=cells(1).split(),
                    KEYS=["0"]*9+[str(clip << 16), "0", "0"])

    def test_no_xy_completion_or_fire_during_n_ugw_8_fall(self):
        pilot = glob.Pilot()
        pilot.leg = 2
        # Last supported position is on the wrong side of the beam.
        key = pilot.command(576, self.frame((16752.1719, -3268.82104, -18551.3535)))
        self.assertTrue(key & glob.UP)
        self.assertFalse(key & (glob.JUMP | glob.FIRE))
        self.assertEqual(pilot.command(645, self.frame((16757.0449, -3266.41724, -18568.9805), 125)), 0)
        self.assertEqual(pilot.stop, "below rescue deck")
        self.assertEqual(pilot.command(648, self.frame(glob.EAST)), 0)
        self.assertEqual(pilot.reached, [])

    def test_attack_on_beam_and_retrace_before_laser(self):
        pilot = glob.Pilot()
        for i, p in enumerate(glob.APPROACH[:2]):
            pilot.command(300+i*90, self.frame(p))
        mid = (16757, -3272.33, -18552.68)
        key = pilot.command(510, self.frame(mid))
        self.assertTrue(key & glob.FIRE)
        self.assertFalse(key & glob.JUMP)
        self.assertFalse(pilot.command(525, self.frame(mid)) & glob.FIRE)
        self.assertEqual(pilot.phase, "approach")
        pilot.command(630, self.frame(glob.EAST))
        self.assertEqual(pilot.phase, "pirate")
        pilot = glob.Pilot()
        pilot.phase = "escort"
        for i, p in enumerate(glob.RETURN):
            key = pilot.command(900+i*120, self.frame(p))
            self.assertEqual(key, 0)
        self.assertEqual(pilot.command(1400, self.frame(glob.RETURN[-1])), glob.UP)

    def test_switch_approach_starts_pulse_on_pad_and_checks_height(self):
        pilot = glob.Pilot(revision=1)
        pilot.phase = "switch"
        self.assertFalse(pilot.command(900, self.frame(glob.EAST)) & (glob.FIRE | glob.JUMP))
        pilot.command(954, self.frame(glob.RAMP))
        self.assertTrue(pilot.command(1002, self.frame(glob.PAD)) & glob.JUMP)
        self.assertEqual(pilot.command(1020, self.frame(glob.PAD)), glob.FIRE)
        high = (*glob.PAD[:2], glob.RANGE[2]+5.6)
        self.assertFalse(pilot.command(1023, self.frame(high)) & glob.FIRE)
        self.assertEqual(pilot.phase, "switch")

    def test_close_at_east_instead_of_waiting_for_more_beams(self):
        old, pilot = glob.Pilot(1), glob.Pilot()
        for driver in old, pilot:
            driver.leg, driver.volley = 2, 519
        # 6hlg4nlm, second hit during the approach, then the last shared
        # observation. Subsequent positions are controller probes.
        f = self.frame((16773.498, -3271.27075, -18550.0137))
        plank = self.frame((16770, -3271.5, -18550.8))
        plank["WORLD"][-1] = plank["WORLD"][-1].replace(",15,15,", ",14,15,")
        pilot.command(684, plank)
        plank["WORLD"][-1] = plank["WORLD"][-1].replace(",14,15,", ",13,15,")
        pilot.command(687, plank)
        f["WORLD"] = plank["WORLD"]
        self.assertEqual(old.command(705, f), 0)
        self.assertEqual(pilot.command(705, f), 4)
        self.assertEqual(pilot.phase, "pirate")
        for t, x in ((711, 16774.12), (717, 16775.25)):
            step = self.frame((x, -3271.25, -18550))
            step["WORLD"] = plank["WORLD"]
            self.assertEqual(pilot.command(t, step), 4)
        near = self.frame((16775.9, -3271.5, -18550.1))
        near["WORLD"] = plank["WORLD"]
        self.assertEqual(pilot.command(720, near), 0)
        self.assertEqual(pilot.command(726, near), glob.JUMP)
        self.assertEqual(pilot.command(741, near), 0)
        self.assertEqual(pilot.command(747, near), glob.FIRE)
        near["WORLD"][-1] = near["WORLD"][-1].replace(",13,15,", ",12,15,")
        self.assertEqual(pilot.command(756, near), 0)
        self.assertEqual(pilot.command(783, near), 0)
        knocked = self.frame((16772.39, -3266.91, -18550.22))
        knocked["WORLD"] = near["WORLD"]
        self.assertEqual(pilot.command(795, knocked), 5)
        self.assertEqual(pilot.command(816, near), glob.FIRE)
        self.assertEqual(pilot.command(852, near), glob.FIRE)
        self.assertEqual(pilot.command(1932, near), glob.FIRE)
        self.assertIsNone(pilot.stop)
        self.assertEqual(pilot.command(3708, near), 0)
        self.assertEqual(pilot.stop, "stalled pirate")

    def test_guard_closes_then_waits_for_retirement_and_scene(self):
        pilot = glob.Pilot()
        pilot.phase, pilot.leg = "escort", len(glob.RAIN_TRAIL)-1
        f = self.frame((*glob.RAIN_TRAIL[-1], -18567.7))
        f["WORLD"] = f["WORLD"][:4]
        self.assertEqual(pilot.command(4200, f), 0)
        self.assertEqual(pilot.phase, "guard")
        self.assertEqual(pilot.command(4203, f), 0)
        guard = "32,pirate_sbire,ARG_SimpleSbire,46,15,15,16815.13,-3407.2,-18567.87"
        f["WORLD"].append(guard)
        self.assertEqual(pilot.command(4206, f), glob.UP | glob.FIRE)
        f["STATE"][4:] = list(map(str, glob.FINISH))
        self.assertEqual(pilot.command(4236, f), glob.FIRE)
        f["WORLD"][-1] = guard.replace(",46,15,", ",46,0,")
        self.assertEqual(pilot.command(4272, f), 0)
        self.assertEqual(pilot.phase, "guard")
        f["WORLD"][-1] = guard.replace(",46,15,", ",11,0,")
        self.assertEqual(pilot.command(4275, f), 0)
        self.assertEqual(pilot.phase, "finish")
        self.assertEqual(pilot.command(4278, f), 0)
        f["SCENE"] = ["1"]
        self.assertEqual(pilot.command(4281, f), 0)
        self.assertEqual(pilot.stop, "movie")

    def test_switch_requires_retirement_heading_volume_and_release(self):
        pilot = glob.Pilot()
        pilot.phase = "pirate"
        f = self.frame(glob.RAMP)
        f["WORLD"][-1] = f["WORLD"][-1].replace(",46,15,", ",46,0,")
        self.assertEqual(pilot.command(1200, f), 0)
        self.assertEqual(pilot.phase, "pirate")
        f["WORLD"][-1] = f["WORLD"][-1].replace(",46,0,", ",11,0,")
        pilot.command(1203, f)
        pilot.command(1206, f)
        self.assertEqual((pilot.phase, pilot.leg), ("switch", 1))
        f["STATE"][4:] = list(map(str, glob.PAD))
        f["KEYS"][5] = "16385"  # east
        self.assertEqual(pilot.command(1209, f), 9)
        self.assertIsNone(pilot.aiming)
        f["KEYS"][5] = "57345"  # southwest
        self.assertEqual(pilot.command(1212, f), 0)
        self.assertEqual(pilot.command(1236, f), glob.FIRE)
        f["KEYS"][5] = "16385"
        self.assertEqual(pilot.command(1239, f), 0)
        f["KEYS"][5] = "57345"
        self.assertEqual(pilot.command(1326, f), 0)
        self.assertEqual(pilot.command(1332, f), glob.JUMP)
        high = dict(f, STATE=f["STATE"][:-1]+[str(glob.RANGE[2]+5.6)])
        self.assertFalse(pilot.command(1350, high) & glob.FIRE)
        self.assertIsNone(pilot.aiming)
        self.assertEqual(pilot.phase, "switch")
        f["CELLS"] = cells(65).split()
        self.assertEqual(pilot.command(1353, f), 0)
        self.assertEqual((pilot.phase, pilot.leg), ("escort", 0))

    def test_revision_two_wait_for_globox_and_ride(self):
        for leg, obstacle, z in ((6, glob.LASER, -18552), (11, glob.PLANT, -18582),
                                 (19, glob.FLAME[:2], -18569)):
            pilot = glob.Pilot(2)
            pilot.phase, pilot.leg = "escort", leg
            f = self.frame((*glob.TRAIL[leg], z))
            pilot.command(3000, f)
            self.assertIsNone(pilot.waiting)
            npc = "35,globox,ARG_Fast_Globox,110,0,0,"
            f["WORLD"].append(npc+",".join(map(str, glob.GLOBOX)))
            self.assertEqual(pilot.command(3300, f), 0)
            self.assertIsNone(pilot.waiting)
            f["WORLD"][-1] = npc+",".join(map(str, (*obstacle, z)))
            self.assertEqual(pilot.command(3303, f), 0)
            self.assertEqual(pilot.command(3660, f), 0)
            self.assertEqual(pilot.leg, leg)
            pilot.command(3663, f)
            self.assertEqual(pilot.leg, leg+1)
        pilot = glob.Pilot(2)
        pilot.phase, pilot.leg = "escort", 12
        bank = self.frame((*glob.BOARD[:2], -18581.83))
        self.assertEqual(pilot.command(3900, bank), 0)
        self.assertEqual(pilot.command(3909, bank), glob.JUMP)
        for t in (3930, 4014, 4080):
            self.assertEqual(pilot.command(t, self.frame(glob.BOARD)), 0)
            self.assertEqual(pilot.leg, 12)
        mid = tuple((a+b)/2 for a, b in zip(glob.BOARD, glob.LAND))
        self.assertEqual(pilot.command(4302, self.frame(mid)), 0)
        self.assertEqual(pilot.leg, 13)
        self.assertEqual(pilot.command(4500, self.frame(glob.LAND)), 0)
        self.assertEqual(pilot.leg, 14)
        self.assertTrue(pilot.command(4503, self.frame(glob.LAND)) & 15)
        pilot.leg = 13
        self.assertEqual(pilot.command(4512, self.frame((*glob.LAND[:2], -18589.95))), 0)
        self.assertEqual(pilot.stop, "lost flower")

    def test_east_bank_clearance_and_independent_glide_edge(self):
        pilot = glob.Pilot(4)
        pilot.phase, pilot.leg, pilot.waiting = "escort", 12, 4653
        lead = (*glob.LEAD, -18581.75)
        self.assertEqual(pilot.command(5193, self.frame(lead)), 4)
        bank = (*glob.PAD_EAST, -18581.75)
        self.assertEqual(pilot.command(5220, self.frame(bank)), 0)
        self.assertEqual(pilot.command(5226, self.frame(bank)), glob.JUMP)
        def airborne(t, above, held, clip=4):
            f = self.frame((*glob.PAD_EAST, glob.BOARD[2]+above), clip)
            f["KEYS"][1] = str(held)
            return pilot.command(t, f)
        self.assertEqual(airborne(5235, -1.5, glob.JUMP), glob.JUMP)
        self.assertEqual(airborne(5244, .1, glob.JUMP), 0)
        self.assertEqual(airborne(5250, .4, 0), glob.RIGHT)
        self.assertEqual(airborne(5259, 1, glob.RIGHT), glob.RIGHT | glob.JUMP)
        self.assertEqual(airborne(5262, 1, glob.RIGHT | glob.JUMP, 21), glob.RIGHT)
        self.assertIsNone(pilot.perched)
        self.assertEqual(pilot.leg, 12)

    def test_lead_beyond_globox_brake_then_wait_for_actual_ride(self):
        npc = "35,globox,ARG_Fast_Globox,78,0,0,"
        for point, stopped in (
                ((16728.209, -3373.05981, -18582.2344), (16730.1, -3370.05, -18582.4)),
                ((16728.1484, -3373.04565, -18582.248), (16730.1, -3369.63, -18582.3))):
            self.assertLess(math.dist(point, stopped), 4)
            self.assertGreater(math.dist(stopped[:2], glob.PLANT), 5)
            self.assertGreater(math.dist(stopped, (*glob.LEAD, -18581.8)), 4)
            old, pilot = glob.Pilot(2), glob.Pilot(3)
            f = self.frame(point)
            f["WORLD"].append(npc+",".join(map(str, stopped)))
            for driver in old, pilot:
                driver.phase, driver.leg = "escort", 11
            self.assertEqual(old.command(4800, f), 0)
            self.assertIsNone(old.waiting)
            self.assertTrue(pilot.command(4800, f) & 4)
        pilot.command(4851, self.frame((*glob.BEND, -18581.7)))
        self.assertEqual(pilot.leg, 12)
        bank = self.frame((*glob.LEAD, -18581.8))
        self.assertEqual(pilot.command(4860, bank), 0)
        bank["WORLD"].append(f["WORLD"][-1])
        self.assertEqual(pilot.command(4863, bank), 0)
        self.assertIsNone(pilot.waiting)
        bank["WORLD"][-1] = npc+"16729.78,-3375.15,-18581.85"
        self.assertEqual(pilot.command(5580, bank), 0)
        self.assertEqual(pilot.command(6117, bank), 0)
        launch = pilot.command(6120, bank)
        self.assertTrue(launch & glob.JUMP)
        self.assertTrue(launch & 8)  # west toward the flower
        bank["STATE"][4:] = list(map(str, (*glob.BOARD[:2], -18581.8)))
        self.assertEqual(pilot.command(6210, bank), 0)
        self.assertEqual(pilot.command(6228, bank), glob.JUMP)
        for t in (6252, 6336, 6444):
            self.assertEqual(pilot.command(t, self.frame(glob.BOARD)), 0)
            self.assertEqual(pilot.leg, 12)
        mid = tuple((a+b)/2 for a, b in zip(glob.BOARD, glob.LAND))
        self.assertEqual(pilot.command(6600, self.frame(mid)), 0)
        self.assertEqual(pilot.leg, 13)
        self.assertEqual(pilot.command(6801, self.frame((*glob.LAND[:2], -18578.8))), 0)
        self.assertEqual(pilot.leg, 13)
        pilot.command(6810, self.frame(glob.LAND))
        self.assertEqual(pilot.leg, 14)

    def test_still_burning_or_missing_flame_cannot_start_bridge(self):
        pilot = glob.Pilot()
        pilot.phase, pilot.leg = "escort", 19
        f = self.frame((*glob.FIRE_BANK, -18569))
        f["WORLD"].append("35,globox,ARG_Fast_Globox,78,0,0,16785.85,-3390.17,-18568.45")
        flame = "28,flamme,MIC_FlammeGlobo,14,0,0,16794.7,-3389.89,-18569.6"
        f["WORLD"].append(flame)
        for t in (8100, 8460, 8640):
            self.assertEqual(pilot.command(t, f), 0)
        f["WORLD"].pop()
        self.assertEqual(pilot.command(8652, f), 0)
        self.assertEqual(pilot.leg, 19)
        f["WORLD"].append(flame.replace(",14,", ",43,"))
        self.assertEqual(pilot.command(8655, f), 0)
        self.assertEqual(pilot.leg, 20)
        pilot.command(8700, self.frame((*glob.RAIN_TRAIL[20], -18569.6)))
        self.assertEqual(pilot.command(8703, self.frame((16793, -3387.5, -18569.6))), 6)
        self.assertEqual(pilot.command(8706, self.frame((16794, -3389, -18581))), 0)
        self.assertEqual(pilot.stop, "below far bank")

    @unittest.skipUnless((glob.ROOT/"patched/local.json").is_file(), "needs local PC level")
    def test_installed_rain_and_bridge(self):
        from campaign.glob_profiles import nodes
        from qa.earned_drop import cage_readers, intersections, triangles
        data = glob.read_level(glob.levels(), glob.SNA, glob.DIGESTS)
        _, ptr = cage_readers(data)
        nodes(data, 0xeb28b+8, (1, 6), (3, 7), (0, 12), (13, 0x40800000))
        nodes(data, 0xeacc3+30*8, (1, 7), (3, 3), (0, 12), (13, 0x40800000))
        nodes(data, 0xe3fd3+16, (1, 6), (3, 7), (11, 0), (13, 0x40a00000),
              (1, 6), (3, 7), (0, 12), (13, 0x40c00000))
        nodes(data, 0xe45fb+16, (1, 6), (3, 3), (11, 0), (13, 0x41400000),
              (1, 6), (3, 3), (0, 12), (13, 0x41200000))
        self.assertEqual(data[0x7165:0x7165+15], b"MIC_FlammeGlobo")
        faces = [f for ipo in (0x388dc, 0x389e0, 0x39304, 0x3a13c, 0x39e30, 0x3a448)
                 for f in triangles(data, ptr, ipo) if f[2][2] > .75]

        def support(x, y, z):
            return next(intersections(faces, (x, y, z+4), (x, y, z-5)), None)

        self.assertIsNone(support(16796, -3389, -18570))
        self.assertEqual(support(16796, -3386.6, -18570)[1][0], 0x70158)
        for path, z in ((glob.RAIN_TRAIL[10:12]+(glob.LEAD, glob.BOARD), -18582),
                        (glob.RAIN_TRAIL[13:]+(glob.GUARD,), -18570)):
            for a, b in zip(path, path[1:]):
                dx, dy = b[0]-a[0], b[1]-a[1]
                length = math.hypot(dx, dy)
                steps = math.ceil(length*5)
                for i in range(steps+1):
                    for off in (-.8, 0, .8):
                        x = a[0]+dx*i/steps-dy*off/length
                        y = a[1]+dy*i/steps+dx*off/length
                        self.assertIsNotNone(support(x, y, z), (x, y))

    @unittest.skipUnless((glob.ROOT/"patched/local.json").is_file(), "needs local PC level")
    def test_installed_route_has_support_both_ways(self):
        from campaign.glob_profiles import CAST, Script, nodes
        from qa.earned_drop import cage_readers, intersections, triangles
        data = glob.read_level(glob.levels(), glob.SNA, glob.DIGESTS)
        _, ptr = cage_readers(data)
        for uid in (31, 32):
            st, fam, model, name, count, fields, size = CAST[uid]
            script = Script(data, (st, uid, fam, model, name), count, size, fields)
            # The close and ranged branches both read real collider hits.
            threshold = ((3, 7), (0, 12), (13, 0x40700000))  # XY, MainActor, 3.75
            nodes(data, script.rule(2)+16, (1, 6), *threshold)
            nodes(data, script.rule(2)+72, (4, 69), (28, script.target(6)))
            nodes(data, script.rule(6, 2)+8, (1, 7), *threshold)
            nodes(data, script.rule(6, 2)+64, (4, 69), (28, script.target(2)))
            macro = script.macro(2, (script.rule(2, 3), 1), (script.rule(6, 3), 1))
            nodes(data, macro, (0, 0), (1, 66), (0, 8))
        ipos = (0x34bec, 0x35614, 0x37388, 0x3707c, 0x3789c, 0x36e74, 0x3748c, 0x36140, 0x3603c, 0x33cb0)
        faces = [f for ipo in ipos for f in triangles(data, ptr, ipo) if f[2][2] > .75]

        def support(x, y):
            return min(intersections(faces, (x, y, -18545), (x, y, -18556)), default=None)

        self.assertIsNone(support(16757.0449, -3266.41724))
        path = glob.APPROACH+(glob.RAMP, glob.PAD)+glob.ESCORT[:7]
        previous = None
        for a, b in zip(path, path[1:]):
            steps = math.ceil(math.dist(a[:2], b[:2])*10)
            for i in range(steps+1):
                x, y = (u+(v-u)*i/steps for u, v in zip(a[:2], b[:2]))
                hit = support(x, y)
                self.assertIsNotNone(hit, (x, y))
                if 16742.5 < x < 16771:
                    self.assertEqual(hit[1][0], 0x5c888)
                    for offset in (-.8, .8):
                        self.assertEqual(support(x, y+offset)[1][0], 0x5c888)
                z = hit[2][2]
                if previous is not None:
                    self.assertLess(abs(previous-z), .9)
                previous = z
        # Approaches inside I6 and the bend back toward the switch ramp.
        for ipo, path in ((0x36e74, (glob.EAST, (16776, -3271.5), glob.RAMP)),
                          (0x3a448, (glob.TRAIL[-1], glob.FINISH))):
            deck = [f for f in triangles(data, ptr, ipo) if f[2][2] > .75]
            z = -18550 if ipo == 0x36e74 else -18568
            for a, b in zip(path, path[1:]):
                for i in range(101):
                    x, y = (u+(v-u)*i/100 for u, v in zip(a[:2], b[:2]))
                    self.assertTrue(list(intersections(deck, (x, y, z+1), (x, y, z-1.5))), (x, y))

    def test_no_timeout_write_after_interrupted_party(self):
        class Peer:
            slot, seq = 1, 0

            async def _line(self):
                row = next(self.lines)
                if row is None:
                    raise asyncio.TimeoutError()
                return row

            def write(self, data):
                pass

            async def drain(self):
                pass

        peer = Peer()
        peer.writer = peer
        peer.lines = iter([b"LEVEL 1 GLob_10\n", b"LIFE 1 2 10\n", b"SCENE 1 0\n",
                           b"WORLD 1 12 0 0 0\n", None, b""])
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            asyncio.run(glob.stream(peer, root, root, 18000))
            self.assertTrue((root/"stop").exists())
            self.assertEqual(peer.seq, 1)
            self.assertTrue((root/"p1.log").read_bytes().endswith(b"WORLD 1 12 0 0 0\n"))


class FirstRescue(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        journal(cls.root)

    @contextmanager
    def altered(self, name, old, new):
        path = self.root/name
        original = path.read_text()
        self.assertIn(old, original)
        try:
            path.write_text(original.replace(old, new, 1))
            seal(self.root)  # exercise semantics even under a fresh inventory
            yield
        finally:
            path.write_text(original)
            seal(self.root)

    def test_complete_replay_of_raw_journals_is_still_diagnostic(self):
        with patch.object(glob.Pilot, "command", side_effect=AssertionError("pilot replay")):
            result = glob.audit(self.root)
        self.assertFalse(result["earned"])
        self.assertEqual(result["native"]["answers"], [250, 260])
        self.assertEqual(result["switch_flight"]["launch"], 39)
        self.assertEqual(result["arrival"], 301)
        with self.assertRaisesRegex(ValueError, "Direct launch"):
            glob.audit(self.root, self.root)

    def test_story_claim_requires_external_origin_and_prior_exit(self):
        with tempfile.TemporaryDirectory() as work, tempfile.TemporaryDirectory() as source:
            root, prior = Path(work), Path(source)
            journal(root, prior)
            self.assertFalse(glob.audit(root)["earned"])
            self.assertTrue(glob.audit(root, prior)["earned"])
            (prior/"a.trace.ai").write_text("GLob_30 123 42 1 eProc_ChangeMap -1\n")
            with self.assertRaisesRegex(ValueError, "prior #46"):
                glob.audit(root, prior)
            (prior/"a.trace").write_text("VISIT 1 GLob_30\nBOUNDARY 123 TEST_EXIT glob_10 0\n")
            with self.assertRaisesRegex(ValueError, "prior native EXIT"):
                glob.audit(root, prior)

    def test_native_dispatch_is_not_the_request_marker(self):
        for old, new in (("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"),
                         ("eProc_SetHitPointsInit", "eProc_SetHitPoints"),
                         ("300 75 1 eProc_SetBooleanInArray", "300 74 1 eProc_SetBooleanInArray"),
                         ("GLOB_NATIVE_REQUEST_SEAT 2", "GLOB_NATIVE_REQUEST_SEAT 1"),
                         ("GLOB_SIGNAL_99 75", "GLOB_SIGNAL_99 79"),
                         ("265 75 1 eProc_ChangeAction", "265 75 1 eProc_ChangeActionForce"),
                         ("241 74 3 eProc_SetHitPointsMax", "241 74 3 eProc_SetHitPoints"),
                         ("300 75 1 eCond_Equal 0", "300 75 1 eCond_Equal 1"),
                         ("eProc_ChangeMap -1\nGLob_10 300 75 1 GLOB_NATIVE_REQUEST_SEAT 2",
                          "GLOB_NATIVE_REQUEST_SEAT 2\nGLob_10 300 75 1 eProc_ChangeMap -1")):
            with self.subTest(old=old), self.altered("a.trace.ai", old, new):
                self.assertFalse(glob.inspect(self.root)["passed"])

    def test_reject_bypasses_and_bad_votes(self):
        for name, old, new in (
                ("a.trace.ai", "GLOB_FIRST_SEAT", "GLOB_REPLAY_SEAT"),
                ("a.trace.ai", "eCond_HitByCollider 1", "eCond_HitByCollider 0"),
                ("a.trace.ai", "eCond_IsInReflexComport 1", "eCond_IsInReflexComport 0"),
                ("a.trace.ai", "eCond_IsValidObject 0", "eCond_IsValidObject 1"),
                ("a.trace.ai", "eProc_KillPerso", "eProc_DesactivateObject"),
                ("a.trace.ai", "eCond_JustPressedBut 0", "eCond_JustPressedBut 1"),
                ("a.trace.ai", "250 73 1 eCond_PressedBut 1", "245 73 1 eCond_PressedBut 0"),
                ("a.trace", "35 24 33 0 1 2", "35 24 33 0 1 3"),
                ("a.trace", "46 27 39 0 1 3", "46 27 39 0 1 2"),
                ("a.trace", "EDGE 130 GLob_10", "EDGE 120 GLob_10 82 35 51 0 3 2\nEDGE 130 GLob_10"),
                ("a.trace", "AUTO 169 SCENE 74 1", "AUTO 169 SCENE 74 2"),
                ("a.impact.log", "32 21 30 READ 10 2", "32 21 30 READ 10 1"),
                ("a.impact.log", "31 21 30 WRITE 10 2", "31 21 30 WRITE 10 1"),
                ("a.pool.log", "SPAWN 2 89 3", "SPAWN 2 89 4"),
                ("a.pool.log", "FRAME 2 50", "FRAME 2 51"),
                ("a.movement.log", "MOVE1 47 2 2", "MOVE1 47 2 3"),
                ("shot.log", "0 2 2 1", "0 2 3 1"),
                ("accepted.log", "1 4 4 4", "1 4 5 4"),
                ("dialogue.log", "249", "250"),
                ("p3.log", "VOTE 248 1 15 15", "VOTE 248 1 15 7"),
                ("p4.log", "LEVEL 301 GLob_20", "LEVEL 301 GLob_30"),
                ("session.world.log", "16728.0,-3375.0,-18582.0", "0,0,0"),
                ("native.input.log", "POLL 47 2 16 2 32", "POLL 47 2 16 2 0"),
                ("session.world.log", "CELLS 1 "+cells(1), "CELLS 1 "+cells(END)),
                ("session.world.log", "CELLS 65 "+cells(65), "CELLS 65 "+cells(1)),
                ("session.world.log", "CELLS 301 "+cells(END), "CELLS 301 "+cells(299)),
                ("final/entry-update.log", "APPLIED 1", "APPLIED 0"),
                ("transition.txt", "300 glob_20", "299 glob_20")):
            with self.subTest(name=name, old=old), self.altered(name, old, new):
                with self.assertRaises(ValueError):
                    glob.audit(self.root)

    def test_partial_diagnostic_keeps_observations(self):
        for replacement in ("", "BOUNDARY 300 TEST_EXIT glob_20 0\n"):
            with self.altered("a.trace", "BOUNDARY 300 EXIT glob_20 0\n", replacement):
                report = glob.inspect(self.root)
                self.assertEqual(report["native"]["dispatch"], END)
                self.assertEqual(report["status"], "partial diagnostic")
                self.assertFalse(report["passed"] or report["earned"])

    def test_receipts_cannot_replace_transfer_or_native_calls(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            journal(root)
            (root/"checkpoint-state.exit").unlink()
            seal(root)
            report = glob.inspect(root)
            self.assertEqual(report["native"]["dispatch"], END)
            self.assertIn("checkpoint-state.exit", report["incomplete"])
            self.assertFalse(report["passed"] or report["earned"])
            path = root/"a.trace.ai"
            path.write_text("".join(line for line in path.read_text().splitlines(True) if " GLOB_" in line))
            seal(root)
            report = glob.inspect(root)
            self.assertEqual(len(report["observed"]), 6)
            self.assertNotIn("native", report)
            self.assertFalse(report["passed"] or report["earned"])

    def test_only_complete_current_negative_wait_opens_ballot(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"prompt"
            path.write_bytes(b"GLob_10 2 73 1 eCond_PressedBut 0\nGLob_10 30 74 2 eCond_JustPressedBut 0\n"
                             b"GLob_10 31 73 1 eCond_PressedBut 0")
            wait = glob.Wait()
            self.assertFalse(wait.pending(path, 31))
            with path.open("ab") as stream:
                stream.write(b"\n")
            self.assertFalse(wait.pending(path, 30))
            self.assertTrue(wait.pending(path, 31))

    def test_pilot_needs_retirement_and_cage_before_escort(self):
        f = glob.host_frames(self.root)[46]
        pilot = glob.Pilot(revision=1)
        pilot.phase = "pirate"
        f["WORLD"] = ["12", "12", "1", "0", "31,pirate_sbire,ARG_SimpleSbire,14,0,6,0,0,0"]
        self.assertEqual(pilot.command(100, f), 0)
        f["WORLD"] = ["12", "12", "0", "0"]
        pilot.command(103, f)
        self.assertEqual(pilot.phase, "pirate")
        f["WORLD"] = world(46).split()
        pilot.command(106, f)
        self.assertEqual(pilot.phase, "switch")
        self.assertEqual(pilot.command(124, f), glob.FIRE)
        f["CELLS"] = cells(65).split()
        pilot.command(127, f)
        self.assertEqual(pilot.phase, "escort")
        f["SCENE"] = ["1"]
        self.assertEqual(pilot.command(130, f), 0)
        self.assertEqual(pilot.stop, "movie")


if __name__ == "__main__":
    unittest.main()
