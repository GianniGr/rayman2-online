"""Disposable offline parser controls. No host, sockets or gameplay."""
from collections import defaultdict
import json
import math
from pathlib import Path
import struct
import tempfile
import unittest

from qa import plum_relocation as m
from qa.earned_drop import intersections, triangles
from qa.ski_profiles import Script, node


IDS = "11 12 13 14"
LINK, WARP, GATHER, END = 900, 1288, 1350, 1965
LAUNCH, LAND, TAKE = 1707, 1851, 1905


def line(a, b, k):
    return tuple(x+(y-x)*max(0, min(1, k)) for x, y in zip(a, b))


def route(course, k):
    lengths = [math.dist(a, b) for a, b in zip(course, course[1:])]
    left = sum(lengths)*k
    for a, b, length in zip(course, course[1:], lengths):
        if left <= length:
            return line(a, b, left/length)
        left -= length
    return course[-1]


def track(t):
    stone = (*m.SPAWN[:2], 42.02)
    if t < 156:
        p = line(m.SPAWN, stone, (t-1)/67)
        q = line(m.ROLL, (-279.35, -290.94, 51), (t-1)/104)
        if t > 105:
            q = line(q, (-280, -280, 43), (t-105)/51)
        jump = line(p, (-280, -280, 44), (t-86)/60)
        return [jump, jump, p, p], 119, q, 0
    if t < LINK:
        k = min(1, (t-156)/642)
        q = (*route(m.CHUTE[:-2]+((21.4, -84),), k), 43-507*k)
        a = (*q[:2], q[2]+.9)
        b = a if t <= 798 else (21.4, -84-.14*(t-798), -463.1+min((t-798)*.15, 3)-max(t-840, 0)*.26)
        return [a, b, stone, stone], 119, q, 3 if t <= 798 else 1
    if t < 936:
        a = line(m.LINK, (126.4, -134, -105.1), (t-LINK)/36)
        return [a]*4, 143, (126.4, -134, -106), 0
    k = min(1, (t-936)/261)
    q = (*route(m.BEND[:-2]+((144, -212.2),), k), -106-62*k)
    a = (*q[:2], q[2]+.9)
    b = a
    if 1197 < t < WARP:
        b = line(a, (129.9, -212.2, -169), (t-1197)/90)
        b = (*b[:2], b[2]+min(3, (t-1197)*.14, (1287-t)*.14))
    if t >= WARP:
        b = line(m.TARGET, m.PAD, (t-WARP)/45)
    if t >= GATHER:
        return [m.PAD]*4, None, None, 0
    return [a, b, a, a], 143, q, 15 if t <= 1197 else 13


def journal(folder, frozen=None, coupled=False, extra_step=None, wrong_pad=False, dropped=None,
            revision=m.REVISION, held=45, unnumbered=False):
    """Deliberately offset local clock and use distinct 64-bit actor leases."""
    logs = defaultdict(list)
    logs["a.trace"] = ["VISIT 11 Plum_10", "EDGE 890 Plum_10 223 16 54 0 1 3",
                       "EDGE 905 Plum_10 223 16 54 0 3 2", "EDGE 910 Plum_10 223 16 54 0 2 4",
                       "PLACED 910 15 15", "PLUM_PLACED 1360 250 247 2 13 13"]

    def ai(t, uid, rule, *calls):
        for call in calls:
            op, value = call if isinstance(call, tuple) else (call, -1)
            logs["a.trace.ai"].append(f"Plum_10 {t+10} {uid} {rule} {op} {value}")

    distance, yes = "eFunc_DistanceToPerso", ("eCond_Lesser", 1)
    if revision >= 2:
        ai(163, 119, 1, ("PLUM_DISTANCE_SEAT", 2))
        ai(163, 119, 1, ("eCond_HierIsSonOfActor", 1))
    if revision >= 4:
        ai(182, 119, 1, "eProc_ProposeAbsoluteSpeedXY")
    ai(880, 223, 1, "eMetaAction_FrozenWait", "eProc_SetBrainComputeFrequency", "eProc_ChangeMyComport")
    ai(895, 223, 1, distance, yes, "eProc_SetBrainComputeFrequency", "eProc_TransparentDisplay",
       ("eCond_IsCustomBitSet", 0), "eProc_ChangeMyComport", ("ECO_OWNER_SEAT", 2))
    for t in range(895, 901):
        ai(t, 223, 1, distance, "eProc_SetTransparency")
    ai(LINK, 223, 1, yes, "eProc_ChangeMyComport", "eProc_SetHitPointsInit", "eFunc_GetHitPoints",
       ("eCond_Equal", 0))
    ai(LINK, 223, 2, ("eCond_Equal", 0))
    ai(LINK, 223, 3, ("eCond_Equal", 1), "eProc_ChangeMap", ("ECO_EXIT_SEAT", 2))
    if revision >= 2:
        ai(945, 143, 1, ("eCond_HierIsSonOfActor", 1))
        ai(945, 143, 3, ("PLUM_FADE_SEAT", 2))
    if revision >= 4:
        ai(962, 143, 1, "eProc_ProposeAbsoluteSpeedXY")
    ai(WARP, 250, 1, distance, yes, ("eCond_Et", 0))
    ai(WARP, 250, 2, distance, yes, ("eCond_Not", 1), ("eCond_Et", 1),
       m.MOVE, "eProc_ChangeOneCustomBit", (m.POSITION, 2))
    ai(WARP+1, 247, 1, distance, yes, "eProc_ChangeComport", "eProc_ChangeComportReflex", "eProc_KillPerso")
    if revision >= 3:
        logs["a.trace"].extend([f"EDGE {TAKE+10} Plum_10 46 23 28 0 5 4",
                                f"EDGE {TAKE+10} Plum_10 46 23 28 1 1 2"])
    logs["game.log"].append("# level Plum_10")
    logs["maps.txt"].append("1 Plum_10")
    if unnumbered:
        logs["maps.txt"].append(f"{LINK} plum_10")
    logs["drivers-3.txt"].append(f"15 {IDS} {IDS}")
    logs[m.MARKER].append("Parser fixture only")
    logs["route.json"].append(json.dumps(m.manifest(END, 0, "a"*64, revision)))
    bots = {s: m.Pilot(s, revision=revision) for s in m.SEATS}
    for s in m.SEATS:
        logs[f"p{s}.log"] = [f"ID {s}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1", "ROSTER 15",
                             "GENERATIONS "+IDS, "LEVEL 1 Plum_10"]
        logs["relay.input.log"].append(f"RECV 0 {s} {10+s} 1 0 0 0 STALE")
    for s in m.SEATS:
        logs["relay.input.log"].append(f"COMMIT 1 {s} {10+s} 1 0 0 0 STALE")
    keys, shifts = [0]*4, [0.]*4
    previous, riders = [m.SPAWN]*4, 0
    for t in range(1, END+1):
        linked = unnumbered and t >= LINK
        level = "plum_10" if linked else "Plum_10"
        local = t-LINK+1 if linked else t
        logs["a.interaction.log"].append(f"LEVEL {t} {t+10} {level}")
        sub = m.digest(0 if unnumbered or t < LINK else 0x20000)
        logs["game.log"].append(f"{t+100} aa mode=9 lvl={level} tmr.trame={m.digest(t+11)} eng.submap={sub}")
        pos, uid, q, mask = track(t)
        if t == dropped:
            mask &= ~2
        if t == extra_step:
            pos[1] = (pos[1][0], pos[1][1]+10, pos[1][2])
        if t == WARP and wrong_pad:
            pos[1] = (m.TARGET[0]+1.5, *m.TARGET[1:])
        if t > GATHER:
            for i, (k, dx, dy) in enumerate(m.PROBES):
                if keys[i] == k and i+1 != frozen:
                    shifts[i] += .08
                pos[i] = (m.PAD[0]+shifts[i]*dx, m.PAD[1]+shifts[i]*dy, m.PAD[2])
            if coupled:
                pos[2] = pos[0]
            if revision >= 3 and t > 1626:
                lip = (235.6, -238.4, -69.81)
                pos[1] = line(pos[1], lip, (t-1626)/(LAUNCH-1626))
                if t > LAUNCH:
                    x = min(261.15, lip[0]+(t-LAUNCH)*.14)
                    z = -69.81+min(3, (t-LAUNCH)*.12)-min(11.2, max(t-LAUNCH-36, 0)*11.2/(LAND-LAUNCH-36))
                    pos[1] = (x, -238.4, z+2.6*max(0, min(1, (x-257)/2.7)))
        a, b, c, d = [" ".join(map(str, point)) for point in pos]
        data = dict(MAXHP="30 30", SCENE="0", EGATE="0", CELLS=" ".join(["0"]*45),
                    CREDIT="0 0 -1", FLAGS="0 0 255 0 1 1 0",
                    KEYS=" ".join(map(str, keys+[0]*8)), STATE=f"{a} 1 {b}", EXTRA=f"12 {c} 12 30 {d} 12 30")
        items = []
        if uid:
            data["PLATFORM"] = f"1 {uid},32767,0,0,0,32767,0,R{mask}"
            items.append(f"{uid},prune,BNT_ThePrune,14,0,0,"+",".join(map(str, q)))
        if 1250 <= t <= WARP:
            items.append("250,Gen_Xap,XAP_Plum_telepo,14,0,0,127.306,-212.295,-169.332")
        if revision >= 3 and t >= GATHER:
            items.append("46,boule_magique,SUN_magic_key,14,0,0,261.23,-238.41,"+
                         ("-74.70,101" if t < TAKE else f"-73.1,{held}"))
        data["WORLD"] = " ".join(["12", "12", str(len(items)), "0", *items])
        frame = {k: v.split() for k, v in data.items()}
        frame["LIFE"] = ["0"]*5
        seq = (t-1)//3+1
        samples = []
        for seat in m.SEATS:
            i = seat-1
            if revision >= 2 and riders & (1 << i):
                logs["support.log"].append(f"SUPPORT {t+10} 0 {119 if t < LINK else 143} {seat} 0 11")
            lease, owner, key = 2**40+seat, 10+seat, keys[i]
            airborne = (seat == 2 and (799 <= t < LINK or 1198 <= t <= 1270 or WARP <= t < 1333)
                        or seat <= 2 and 110 <= t < 156
                        or revision >= 3 and seat == 2 and LAUNCH < t < LAND)
            applied = seq if t > 3 else 0
            samples.extend([owner, seq] if applied else [0, 0])
            if applied:
                logs["native.input.log"].append(f"POLL {10*t} {seat} {seq} {owner} {key} 0 OK 0")
            elif t > 1 or seat != 1:
                logs["native.input.log"].append(f"POLL {10*t} {seat} 1 0 0 0 OK 0")
            if seat > 1:
                flags = 25 if riders & (1 << i) else int(not airborne)
                logs["a.movement.log"].append(f"MOVE1 {t} {seat} {lease} Plum_10 {key} 29439 {key} "
                                              f"767 {flags} 0 "+" ".join(map(str, previous[i])))
            if key & 15:
                logs["a.heading.log"].append(f"HEADING1 {t} {seat} {lease} Plum_10 {key} {owner} {seq} 49153 0 -1")
            ground = "0 0 0" if airborne else "1 1 1"
            if revision >= 3 and seat == 2 and t >= TAKE:
                ground = "1 1 0"
            logs["a.life.log"].append(f"WATER1 {local} {seat} 0 0 0 {ground} 1")
            peer = logs[f"p{seat}.log"]
            peer.extend([f"LIFE {t} 0 0", f"ACTIVE {t} 15", f"SAMPLE {t} {applied}"])
            peer.extend(f"{k} {t} {v}" for k, v in data.items())
            if t % 3 == 0 and t < END:
                cmd = keys[i] = bots[seat].command(t, frame)
                peer.append(f"INPUTT {seq+1} {cmd} {t} 49153")
                logs["relay.input.log"].extend([f"RECV {10*t+1} {seat} {owner} {seq+1} {cmd} {t} {t} OK",
                                               f"COMMIT {10*t+1} {seat} {owner} {seq+1} {cmd} {t} {owner} OK"])
        previous, riders = pos, mask
        logs["native.input.log"].append(f"FRAME {10*t} {t}")
        logs["host.world.log"].extend([f"LIFE {t} 0 0 0 0 0", f"OWNERS {t} {IDS}", f"HEADING {t} 1",
                                       f"SAMPLES {t} "+" ".join(map(str, samples))])
        logs["host.world.log"].extend(f"{k} {t} {v}" for k, v in data.items())
    for name, lines in logs.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")


class Proof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        journal(cls.root)

    def reject(self, name, old, new, error):
        path = self.root/name
        before = path.read_bytes()
        self.assertIn(old.encode(), before)
        try:
            path.write_bytes(before.replace(old.encode(), new.encode(), 1))
            with self.assertRaisesRegex(ValueError, error):
                m.audit(self.root)
        finally:
            path.write_bytes(before)

    def test_receipt_and_independent_releases(self):
        result = m.audit(self.root)
        self.assertEqual(result["relocation"], dict(controller=250, owner=2, target=247, warp=WARP,
                                                   apparition=WARP+1, placed=GATHER))
        self.assertEqual(result["eco"]["literal"], "plum_10$02")
        self.assertEqual(set(result["controls"]), set(m.SEATS))
        self.assertTrue(result["peer_agreement"])
        self.assertEqual(result["key"]["owner"], 2)
        self.assertEqual(result["key"]["take"], TAKE)

    def test_no_credit_for_mismatched_native_receipts(self):
        for old, new, why in (("ECO_OWNER_SEAT 2", "ECO_OWNER_SEAT 1", "ECO"), ("eCond_Not 1", "eCond_Not 0", "latch"),
                              ("PLUM_POSITION_SEAT 2", "PLUM_POSITION_SEAT 1", "initiator"),
                              ("250 2 eProc_Fixe", "251 2 eProc_Fixe", "P200"),
                              ("eProc_KillPerso", "eProc_Nothing", "apparition")):
            with self.subTest(old=old):
                self.reject("a.trace.ai", old, new, why)
        for new in ("250 248 2 13 13", "250 247 2 13 9", "250 247 2 9 9", "251 247 2 13 13"):
            self.reject("a.trace", "250 247 2 13 13", new, "masks")
        self.reject("a.trace", "PLUM_PLACED 1360", "PLUM_PLACED 1299", "same-step")
        self.reject("a.trace", "PLACED 910", "PLACED 909", "Reordered")
        self.reject("a.trace", "PLUM_PLACED 1360", "PLUM_PLACED 1360 250 247 2 13 13\nPLUM_PLACED 1360", "masks")
        self.reject("a.trace.ai", "250 2 PLUM_POSITION_SEAT", "250 1 PLUM_POSITION_SEAT", "initiator")
        self.reject("a.trace.ai", "PLUM_POSITION_SEAT", "NO_RECEIPT", "receipts")
        self.reject("a.interaction.log", "LEVEL 1288 1298", "LEVEL 1288 1297", "duplicate")
        self.reject("a.interaction.log", "LEVEL 1288", "BOOL 1298 Plum_10:251:Gen_Xap:XAP 0 1 0 0\nLEVEL 1288",
                    "latch")
        self.reject("game.log", "eng.submap="+m.digest(0x20000), "eng.submap="+m.digest(0), "submap")

    def test_authenticated_seats(self):
        self.reject("a.movement.log", "1287 2 1099511627778", "1287 2 1099511627779", "lease")
        self.reject("a.heading.log", "49153 0 -1", "49153 0 1", "heading")
        self.reject("drivers-3.txt", "15 11", "13 11", "owner")
        self.reject("p4.log", "WORLD 1288 12", "WORLD 1288 11", "divergent")
        self.reject("p2.log", "1197 49153", "1197 49154", "wrong command")
        self.reject("native.input.log", "POLL 12870 2 429 12", "POLL 12870 2 429 11", "poll disagrees")
        self.reject("native.input.log", "POLL 12870 2 429", "POLL 12870 2 428", "poll disagrees")
        self.reject("native.input.log", "POLL 12870 2 429", "POLL 12870 2 429 12 0 0 OK 0\nPOLL 12870 2 429",
                    "Duplicate native poll")
        self.reject("relay.input.log", "COMMIT 12871 2 12", "COMMIT 12871 2 14", "relay owner")
        self.reject("p3.log", "GENERATIONS "+IDS, "GENERATIONS 11 12 16 14", "GENERATIONS")
        self.reject("a.life.log", "WATER1 1349 2", "WATER1 1349 1", "ground journal")

    def test_native_rider_and_clock_required(self):
        self.reject("support.log", "SUPPORT 173 0 119 2", "SUPPORT 163 0 119 2", "rider link")
        self.reject("a.trace.ai", "143 1 eCond_HierIsSonOfActor 1",
                    "143 1 eCond_HierIsSonOfActor 0", "rider link")
        self.reject("a.trace.ai", "Plum_10 173 119", "Plum_10 173 119 3 eProc_KillPerso -1\nPlum_10 173 119",
                    "reset on #119")

    def test_revision_bound_to_all_sockets(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            journal(root, revision=1)
            result = m.audit(root)
            self.assertEqual(result["helper"]["events"]["jump1"], result["pilot"]["events"]["jump2"]+3)
            self.assertFalse((root/"support.log").exists())
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            journal(root, revision=2)
            result = m.audit(root)
            self.assertNotIn("key", result)
            self.assertEqual(result["calls"][0], (163, 119, 1, "PLUM_DISTANCE_SEAT", 2))
        for revision in (3, 4, 5):
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                journal(root, revision=revision)
                self.assertEqual(m.audit(root)["key"]["take"], TAKE)
        for value in ("1", "2", "3", "4", "5"):
            self.reject("route.json", '"revision": 6', '"revision": '+value, "wrong command")
        for value in ("true", "6.0", "8"):
            self.reject("route.json", '"revision": 6', '"revision": '+value, "Invalid plan")

    def test_native_recoil_on_both_fruits(self):
        for uid in (119, 143):
            self.reject("a.trace.ai", f"{uid} 1 eProc_ProposeAbsoluteSpeedXY",
                        f"{uid} 1 eProc_ImposeAbsoluteSpeedXY", f"recoil after P1 fire on #{uid}")
        # Local 960 = wire 950, before the first #143 pulse.
        self.reject("a.trace.ai", "972 143 1 eProc_Propose", "960 143 1 eProc_Propose", "recoil")

    def test_p136_is_not_a_placement_receipt(self):
        for bad in ("119 1 PLUM_DISTANCE_SEAT 3", "119 1 PLUM_DISTANCE_SEAT 1",
                    "119 2 PLUM_DISTANCE_SEAT 2", "223 1 PLUM_DISTANCE_SEAT 2"):
            self.reject("a.trace.ai", "119 1 PLUM_DISTANCE_SEAT 2", bad, "Unbound P136")
        self.reject("a.trace.ai", "173 119 1 PLUM_DISTANCE", "166 119 1 PLUM_DISTANCE", "Unbound P136")
        self.reject("a.trace.ai", "PLUM_DISTANCE_SEAT", "PLUM_OTHER_SEAT", "receipts")
        self.reject("a.trace.ai", "PLUM_FADE_SEAT", "NOT_A_GUARD", "protected P2")

    def test_key_needs_native_take_and_guest_hold(self):
        self.reject("a.trace", "46 23 28 1 1 2", "46 23 28 1 1 3", "native #46")
        self.reject("a.trace", "46 23 28 0 5 4", "74 23 28 0 5 4", "native #46")
        self.reject("a.life.log", "WATER1 1707 2 0 0 0 1", "WATER1 1707 2 0 0 0 0", "run-up")
        self.reject("a.life.log", "WATER1 1965 2 0 0 0 1", "WATER1 1965 2 0 0 0 0", "settled P2")
        self.reject("a.life.log", "WATER1 1965 2 0 0 0 1 1 0", "WATER1 1965 2 0 0 0 1 1 1", "settled P2")
        # A P1 module copy or P2 carrier without the held pose cannot pass.
        for bits in (29, 32):
            with self.subTest(bits=bits), tempfile.TemporaryDirectory() as tmp:
                journal(Path(tmp), held=bits)
                with self.assertRaisesRegex(ValueError, "settled P2"):
                    m.audit(Path(tmp))

    def test_no_stale_floor_or_inert_guest(self):
        self.reject("a.life.log", "WATER1 1349 2 0 0 0 1", "WATER1 1349 2 0 0 0 0", "floor")
        for options, message in ((dict(frozen=3), "P3 did not independently walk"),
                                 (dict(coupled=True), "P1 did not independently walk"),
                                 (dict(dropped=1001), "joint #143 support"),
                                 (dict(wrong_pad=True), "source or arrival"),
                                 (dict(extra_step=455), "discontinuity")):
            with self.subTest(options=options), tempfile.TemporaryDirectory() as tmp:
                journal(Path(tmp), **options)
                with self.assertRaisesRegex(ValueError, message):
                    m.audit(tmp)

    def test_no_restore_or_saved_verdict(self):
        bogus = self.root/"diagnostic.json"
        bogus.write_text('{"passed":true}')
        self.addCleanup(bogus.unlink)
        self.reject("a.trace", "VISIT 11 Plum_10", "VISIT 11 Plum_10\nVISIT 12 Plum_10", "transition")
        self.reject("a.interaction.log", "LEVEL 1 11", "PROBE Plum_10 11 1 2 3\nLEVEL 1 11", "probe")
        self.reject("maps.txt", "1 Plum_10", "1 Plum_10\n900 Plum_10$02", "Mixed map")
        self.reject("a.life.log", "WATER1 1349 2", "DEATH 1349 2\nWATER1 1349 2", "life interrupted")
        cp = self.root/"checkpoint.log"
        cp.write_text("RESTORE CP2 Plum_10\n")
        self.addCleanup(cp.unlink)
        self.assertFalse(m.inspect(self.root)["passed"])
        self.assertEqual(bogus.read_text(), '{"passed":true}')

    def test_native_life_clock_restarts_only_at_verified_case_change(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            journal(root, unnumbered=True)
            life = root/"a.life.log"
            engine = root/"game.log"
            interaction = root/"a.interaction.log"
            self.reject("a.life.log", f"WATER1 {LINK} 1", "WATER1 1 1", "ground journal")
            wake = "CAGE_RULE Plum_10 1010 51 1 6 0 0\n"
            interaction.write_text(interaction.read_text().replace("LEVEL 1000 ", wake+"LEVEL 1000 "))
            with self.assertRaisesRegex(ValueError, "Unbound cage"):
                m.audit(root)
            trace = root/"a.trace"
            trace.write_text(trace.read_text().replace("PLUM_PLACED", "EDGE 1010 plum_10 51 25 30 0 1 2\n"
                                                       "EDGE 1010 plum_10 51 25 30 0 2 6\nPLUM_PLACED"))
            result = m.audit(root)
            self.assertEqual(result["life_clock_restart"], LINK)
            self.assertEqual(result["key"]["take"], TAKE)
            self.assertEqual(result["drop_observations"]["boarding"][:2], [936, 936])
            valid = engine.read_text()
            engine.write_text(valid.replace("lvl=plum_10", "lvl=Plum_10", 1))
            with self.assertRaisesRegex(ValueError, "unexpected submap"):
                m.audit(root)
            engine.write_text(valid)
            life.write_bytes((self.root/"a.life.log").read_bytes())
            with self.assertRaisesRegex(ValueError, "ground journal"):
                m.audit(root)
            (root/"checkpoint.log").write_text("RESTORE CP2 Plum_10 80 WIPE\n")
            failed = m.inspect(root)
            self.assertFalse(failed["passed"])
            self.assertIn("Party wipe", failed["errors"][0])
            self.assertEqual(failed["drop_observations"]["link"], LINK)


class Boarding(unittest.TestCase):
    def test_r22_low_bounce_and_early_braking(self):
        # R22 P2 Y and #119 Y from the opening, before changing the controls.
        samples = [(81, -277.781, -295.363), (84, -277.781, -294.992),
                   (105, -279.201, -290.938), (108, -279.600, -290.254),
                   (114, -280.388, -288.892), (120, -280.958, -287.536),
                   (123, -281.107, -286.861), (141, -281.086, -282.964),
                   (144, -280.909, -282.416)]

        def replay(seat, revision, tail=()):
            pilot = m.Pilot(seat, revision=revision)
            sent = {}
            for t, y, fy in [*samples, *tail]:
                a = ["-280", str(y), "45"]
                frame = dict(STATE=a+["1"]+a, EXTRA=["12"]+a+["12", "30"]+a+["12", "30"],
                             WORLD=["12", "12", "1", "0", f"119,prune,BNT_ThePrune,46,0,0,-280,{fy},43"],
                             PLATFORM=["1", "119,32767,0,0,0,32767,0,R0"],
                             MAXHP=["30", "30"], SCENE=["0"], EGATE=["0"], LIFE=["0"]*5)
                sent[t] = pilot.command(t, frame)
            return sent

        self.assertEqual(replay(1, 1)[105], m.DOWN)
        self.assertEqual(replay(2, 1)[144], 0)
        for seat in (1, 2):
            self.assertEqual(list(replay(seat, 2).values()), [2, 2, 18, 18, 16, 0, 1, 1, 1])
            # Hypothetical continuations: coast early if already closing,
            # otherwise release by the low bounce. Never chase from below.
            for y, expected in ((-280.3, 0), (-280.7, m.UP)):
                sent = replay(seat, 2, [(147, y, -281.87), (156, -280.4, -280.35), (162, -280.3, -279.27)])
                self.assertEqual([sent[t] for t in (147, 156, 162)], [expected, 0, 0])
        for seat in (3, 4):
            self.assertFalse(any(replay(seat, 2).values()))
        # l1k8h0g8: both turn on release even when still inside the old
        # launch tolerance. Steering latches off before the rising cap.
        for seat in (1, 2):
            sent = replay(seat, 3, [(150, -279.94, -281.323), (153, -279.8, -280.899)])
            self.assertEqual([sent[t] for t in (105, 114, 120, 150, 153)], [18, 16, 1, 0, 0])

    def test_correct_drift_before_the_first_kill_strip(self):
        # Counterfactual commands on #119's observed 645/648 descent.
        q = (-258.135, -176.832, -7.93346)
        _, target = m.ahead(m.CHUTE, 7, q)
        self.assertEqual(m.aim(target, q), m.LEFT | m.DOWN)
        self.assertEqual(m.counteraim(m.CHUTE3, 7, q, (-258.819, -177.390, -7.9443)), (7, m.DOWN))

    def test_brake_before_bank_and_recover_on_rebound(self):
        # me1uhykh WORLD 645, 660, 726: same poses and yaw, different commands.
        for leg, q, prev, yaw, old, new in (
                (7, (-262.48, -170.595), (-263.17, -171.285), 57345, 6, 4),
                (7, (-259.036, -167.151), (-259.722, -167.837), 57345, 6, 5),
                (9, (-244.669, -155.973), (-245.221, -155.616), 41544, 4, 6)):
            self.assertEqual(m.counteraim(m.CHUTE3, leg, q, prev)[1], old)
            self.assertEqual(m.bankaim(119, leg, q, prev, yaw)[1], new)
        # #143 runs east, south, then west: counter lateral drift with
        # the correct sign even when the channel doubles back.
        for leg, q, prev, yaw, expected in (
                (2, (150, -132), (150, -132.33), 49153, m.LEFT | m.UP),
                (6, (196, -170), (195.67, -170), 32769, m.UP | m.RIGHT),
                (11, (155, -214), (155, -213.67), 16385, m.RIGHT | m.DOWN)):
            self.assertEqual(m.bankaim(143, leg, q, prev, yaw)[1], expected)

    def test_first_bend_needs_an_upstream_brake(self):
        # Both recordings at 213, then 7jjnx_q9 at 540 and 630. The
        # old forward-only aim cannot cancel the inherited +X speed.
        for leg, q, prev, yaw, old in (
                (2, (-278.091, -268.937), (-278.469, -269.627), 65262, m.DOWN),
                (2, (-277.214, -268.911), (-277.687, -269.594), 65220, m.DOWN),
                (5, (-277.654, -196.229), (-278.331, -196.907), 65288, m.DOWN),
                (7, (-257.211, -175.580), (-257.899, -176.268), 58648, m.DOWN | m.LEFT)):
            self.assertEqual(m.bankaim(119, leg, q, prev, yaw)[1], old)
            self.assertEqual(m.chuteaim(leg, q, prev, yaw)[1], m.DOWN | m.RIGHT)
        # At the same height, turn east on a good diagonal but brake an inside
        # line. Do not select the entry lane again on the return loop.
        for x, expected in ((-262, m.LEFT), (-254, m.DOWN | m.RIGHT)):
            self.assertEqual(m.chuteaim(7, (x, -172), (x-.69, -172.69), 1)[1], expected)
        args = 37, (10, -20), (9.5, -19.5), 1
        self.assertEqual(m.chuteaim(*args), m.bankaim(119, *args))

    def test_high_bank_before_the_falls(self):
        # jx85ixhq, original three-tick observations. Avoid adding +X
        # before the 1452 slope kick, even if P1 has begun turning.
        for leg, q, prev, yaw, old, new in (
                (17, (-156.55, -73.778), (-156.4, -74.4584), 6, m.DOWN | m.LEFT, m.DOWN),
                (18, (-156.963, -71.0336), (-156.946, -71.7236), 61533, m.DOWN, m.DOWN | m.RIGHT),
                (18, (-150.746, -59.5325), (-150.839, -60.2225), 8102, m.DOWN, m.DOWN | m.RIGHT),
                (18, (-151.157, -58.1525), (-150.856, -58.8425), 6202, m.DOWN | m.LEFT, m.DOWN)):
            self.assertEqual(m.chuteaim(leg, q, prev, yaw)[1], old)
            self.assertEqual(m.chuteaim(leg, q, prev, yaw, high_bank=True)[1], new)
        # Correct in both directions. Brake northward drift on exit and
        # leave the return loop to its own waypoints.
        for x, dx, correction in ((-154, .5, m.RIGHT), (-158, -.5, m.LEFT)):
            args = 18, (x, -58), (x-dx, -58.69), 1
            self.assertEqual(m.chuteaim(*args, high_bank=True)[1], m.DOWN | correction)
        args = 21, (-128, -34), (-128.69, -34.6), 49153
        self.assertEqual(m.chuteaim(*args, high_bank=True)[1], m.LEFT | m.UP)
        for args in ((7, (-262, -172), (-262.69, -172.69), 1),
                     (37, (10, -20), (9.5, -19.5), 1)):
            self.assertEqual(m.chuteaim(*args, high_bank=True), m.chuteaim(*args))

    def test_last_lip_waits_for_support_and_clearance(self):
        # xlybj1ni #119. Only the first sample actually had both riders.
        # Project the two seats onto later cap samples for command tests.
        def frame(q, mask=3):
            x, y, z = q
            a = list(map(str, (x, y, z+.9)))
            b = list(map(str, (x-.073, y+.139, z+.894)))
            return dict(STATE=a+["1"]+b, EXTRA=["12"]+a+["12", "30"]+a+["12", "30"],
                        WORLD=["6", "12", "1", "0", f"119,prune,BNT_ThePrune,46,0,0,{x},{y},{z}"],
                        PLATFORM=["1", f"119,32767,0,0,0,32767,0,R{mask}"], KEYS=["0"]*12,
                        MAXHP=["30", "30"], SCENE=["0"], EGATE=["0"], LIFE=["0"]*5)

        def pilot(seat, revision=7):
            bot = m.Pilot(seat, revision=revision)
            bot.events["ride119"] = 162
            bot.legs[119] = 40
            return bot

        start = frame((19.727, -83.266, -462.417))
        end = (25.1388, -98.1317, -469.096)
        self.assertEqual(pilot(2, 6).command(4146, start), m.JUMP | m.DOWN)
        bots = [pilot(s) for s in m.SEATS]
        for t, f in ((4146, start), (4194, frame((21.123, -94.1159, -466.223))),
                     (4209, frame((24.474, -97.4669, -468.461)))):
            self.assertFalse(any(bot.command(t, f) for bot in bots))
        for t, first, second in ((4212, m.JUMP, m.JUMP | m.LEFT), (4221, m.JUMP, m.LEFT),
                                 (4227, 0, m.LEFT), (4248, m.JUMP, m.LEFT)):
            self.assertEqual([bot.command(t, frame(end)) for bot in bots], [first, second, 0, 0])
        for t, q, mask, why in ((4212, end, 1, "lost"), (4269, end, 3, "stop"),
                               (4236, (25.6848, -102.88, -476.884), 3, "stop")):
            bot = pilot(2)
            bot.command(4146, start)
            self.assertEqual(bot.command(t, frame(q, mask)), 0)
            self.assertEqual(bot.events[why], t)
            self.assertNotIn("exit119", bot.events)

    def test_link_descent_uses_actual_cap_and_rider_bits(self):
        def frame(x, mask, dz=4):
            a = list(map(str, m.LINK))
            return dict(STATE=a+["1"]+a, EXTRA=["12"]+a+["12", "30"]+a+["12", "30"],
                        WORLD=["12", "12", "1", "0",
                               f"143,prune,BNT_ThePrune,14,0,0,{x},-133.993,{m.LINK[2]-dz}"],
                        PLATFORM=["1", f"143,32767,0,0,0,32767,0,R{mask}"], KEYS=["0"]*12,
                        MAXHP=["30", "30"], SCENE=["0"], EGATE=["0"], LIFE=["0"]*5)

        for seat in m.SEATS:
            bot = m.Pilot(seat)
            bot.events["exit119"] = LINK-36
            self.assertEqual(bot.command(LINK, frame(126.401, 0)), 0)
            self.assertEqual(bot.command(LINK+3, frame(126.7, 1)), m.RIGHT if seat == 2 else 0)
            self.assertEqual(bot.command(LINK+6, frame(127, 1, .7)), 0)
            self.assertNotIn("ride143", bot.events)
            self.assertEqual(bot.command(LINK+9, frame(127, 3, .9)), 0)
            self.assertEqual(bot.events["ride143"], LINK+9)
            self.assertEqual(bot.command(LINK+27, frame(127, 1)), 0)
            self.assertEqual(bot.events["lost"], LINK+27)
        bot = m.Pilot(2)
        bot.events["exit119"] = LINK-36
        bot.command(LINK, frame(126.401, 0))
        self.assertEqual(bot.command(LINK+3, frame(131, 0)), 0)
        self.assertEqual(bot.command(LINK+213, frame(127, 0)), 0)
        self.assertIn("stop", bot.events)


class Geometry(unittest.TestCase):
    def test_retail_route_and_both_tunnel_heights(self):
        m.layout()
        data = m.mask_profiles.image(m.mask_profiles.levels(), m.MAP)
        w, p = m.cage_readers(data)
        meshes = (0x404d8, 0x41414, 0x41f40, 0x42350, 0x42760, 0x40f00, 0x41d38, 0x41108,
                  0x3f8a8, 0x3fbb4, 0x3fec0, 0x401cc, 0x3f59c, 0x3f498, 0x439a8, 0x43188,
                  0x43fc0, 0x446dc, 0x45b2c, 0x45924, 0x45a28, 0x47594, 0x47cb0, 0x480c0,
                  0x481c4, 0x483cc)
        faces = [f for obj in meshes for f in triangles(data, p, obj) if f[2][2] > .45]

        def hits(x, y):
            return {i[0]: pt for _, i, pt in intersections(faces, (x, y, 60), (x, y, -500))}

        for path in (m.CHUTE, m.BEND, m.CHUTE3, m.BEND3, m.CHUTE4):
            self.assertTrue(all(hits(x, y) for x, y in path))
        # PC collision identifier is the second ushort. Check the actual
        # strips, not just vertices (a chord could cut across a corner).
        strips = (0x718c0, 0x76294, 0x7a5e4, 0x8b234, 0x99604, 0xa08b4)
        dangerous = [f for f in faces if f[0][0] in strips]
        self.assertEqual({f[0][0] for f in dangerous}, set(strips))
        self.assertTrue(all(w(p(p(e)+12)) >> 16 == 0x100 for e in strips))
        self.assertIn(0x7a5e4, hits(-144, -50))
        for path in (m.CHUTE3, m.BEND3, m.CHUTE4):
            for a, b in zip(path, path[1:]):
                for step in range(41):
                    xy = line(a, b, step/40)
                    self.assertFalse(any(intersections(dangerous, (*xy, 60), (*xy, -500))), xy)
        # Archived P2 damage point, chute lip, dismount stone and exit pad.
        _, face, hit = min(intersections(dangerous, (-225.811, -169.031, 60), (-225.811, -169.031, -500)))
        self.assertEqual(face, (0x718c0, 1))
        self.assertAlmostEqual(hit[2], -27.541, places=3)
        _, face, hit = min(intersections(dangerous, (-148.199, -53.879, 60), (-148.199, -53.879, -500)))
        self.assertEqual(face, (0x7a5e4, 1))
        self.assertAlmostEqual(hit[2], -102.017, places=3)
        self.assertAlmostEqual(hits(*m.LINK[:2])[0x936f0][2], -124.29, places=2)
        self.assertEqual(data[0x27ccd+51], 26)  # #223 ucTooFarLimit
        self.assertTrue(w(0x27ccd+36) & 0x80000)  # NoAIWhenTooFar
        self.assertAlmostEqual(hits(17.996, -91.272)[0x50848][2], -468.51, places=2)
        self.assertAlmostEqual(hits(25.139, -98.132)[0x4f720][2], -480.36, delta=.05)
        for xy, element, material in (((-279.094, -268.653), 0x68548, 0x08000001),
                                      ((-280.17, -279.45), 0x5fe20, 0xc0001),
                                      ((-275.952179, -215.534348), 0x70fec, 0x08000001),
                                      ((-246.965, -167.678), 0x718c0, 0x01000001),
                                       ((-247.100021, -168.687988), 0x718c0, 0x01000001),
                                       ((-151.209, -57.9244), 0x79fac, 0x08000001),
                                       ((-154, -54), 0x79c28, 0x10010001),
                                      ((236, -238.4), 0xd71c8, 0x40001),
                                      ((253, -238.4), 0xd53f4, 0x40001),
                                      (m.BALL[:2], 0xd7780, 0x40001),
                                      (m.CHUTE[-1], 0x4f720, 0x40001),
                                      (m.BEND[-1], 0xb0a70, 0x40001),
                                      (m.PAD[:2], 0xcc524, 0x40001)):
            self.assertIn(element, hits(*xy))
            self.assertEqual(w(p(p(element)+12)), material)
        self.assertLess(math.dist(hits(*m.PAD[:2])[0xcc524], m.PAD), .02)
        self.assertAlmostEqual(hits(*m.BEND[-1])[0xb0a70][2], -167.41, places=1)
        for elem, uid in ((0xaf630, 250), (0xafbb8, 251)):
            self.assertLess(math.dist(hits(129, -212.2)[elem], m.SOURCE[uid]), 2)

        # R5 checks distance to literal Ray, not the set of linked riders.
        for st, uid, name, radius in ((0x19509, 119, "I3", 60), (0x1cf39, 143, "I4", 35)):
            actor = st, uid, 14, 15, "YAL_BNT_ThePrune_"+name
            script = Script(data, actor, 10, 143, 34)
            script.field(16, 52, 11)
            script.field(15, 48, 7)
            for k in (4, 8):
                self.assertEqual(struct.unpack_from("<f", data, p(script.mem+k)+48)[0], radius)
                for cap in struct.unpack_from("<2f", data, p(script.mem+k)+52):
                    self.assertAlmostEqual(cap, 13.8 if uid == 119 else 6.7, places=5)
            self.assertEqual(script.macro(17, (0x1971d3, 1)), 0x199a7b)
            self.assertEqual(script.macro(1, (0x19726b, 2)), 0x197f9b)
            self.assertEqual(script.macro(8, (script.rule(10)+8, 1), (script.rule(5)+8, 1)), 0x1988a7)
        self.assertEqual([node(data, 0x1988d7+i*8) for i in range(3)],
                         [(3, 1, 65), (4, 3, 196), (4, 17, 0x100)])
        self.assertEqual(node(data, 0x1989a7), (5, 23, 0x1a22d0))
        self.assertEqual(node(data, 0x198a07), (3, 4, 139))
        self.assertEqual([node(data, 0x199a93+i*8) for i in range(4)],
                         [(3, 1, 7), (4, 3, 3), (5, 23, 0x1a22d0), (4, 11, 15)])
        self.assertEqual(node(data, 0x199b13), (3, 12, 650))
        self.assertEqual(node(data, 0x198093), (6, 23, 0x1a22d0))
        self.assertEqual(node(data, 0x1980db), (4, 4, 139))


if __name__ == "__main__":
    unittest.main()
