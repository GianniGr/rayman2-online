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
LINK, WARP, GATHER, END = 900, 1288, 1350, 1650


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
            revision=m.REVISION):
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
    if revision == 2:
        ai(163, 119, 1, ("eCond_HierIsSonOfActor", 1))
    ai(880, 223, 1, "eMetaAction_FrozenWait", "eProc_SetBrainComputeFrequency", "eProc_ChangeMyComport")
    ai(895, 223, 1, distance, yes, "eProc_SetBrainComputeFrequency", "eProc_TransparentDisplay",
       ("eCond_IsCustomBitSet", 0), "eProc_ChangeMyComport", ("ECO_OWNER_SEAT", 2))
    for t in range(895, 901):
        ai(t, 223, 1, distance, "eProc_SetTransparency")
    ai(LINK, 223, 1, yes, "eProc_ChangeMyComport", "eProc_SetHitPointsInit", "eFunc_GetHitPoints",
       ("eCond_Equal", 0))
    ai(LINK, 223, 2, ("eCond_Equal", 0))
    ai(LINK, 223, 3, ("eCond_Equal", 1), "eProc_ChangeMap", ("ECO_EXIT_SEAT", 2))
    if revision == 2:
        ai(945, 143, 1, ("eCond_HierIsSonOfActor", 1))
    ai(WARP, 250, 1, distance, yes, ("eCond_Et", 0))
    ai(WARP, 250, 2, distance, yes, ("eCond_Not", 1), ("eCond_Et", 1),
       m.MOVE, "eProc_ChangeOneCustomBit", (m.POSITION, 2))
    ai(WARP+1, 247, 1, distance, yes, "eProc_ChangeComport", "eProc_ChangeComportReflex", "eProc_KillPerso")
    logs["game.log"].append("# level Plum_10")
    logs["maps.txt"].append("1 Plum_10")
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
        logs["a.interaction.log"].append(f"LEVEL {t} {t+10} Plum_10")
        sub = m.digest(0 if t < LINK else 0x20000)
        logs["game.log"].append(f"{t+100} aa mode=9 lvl=Plum_10 tmr.trame={m.digest(t+11)} eng.submap={sub}")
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
        data["WORLD"] = " ".join(["12", "12", str(len(items)), "0", *items])
        frame = {k: v.split() for k, v in data.items()}
        frame["LIFE"] = ["0"]*5
        seq = (t-1)//3+1
        samples = []
        for seat in m.SEATS:
            i = seat-1
            if revision == 2 and riders & (1 << i):
                logs["support.log"].append(f"SUPPORT {t+10} 0 {119 if t < LINK else 143} {seat} 0 11")
            lease, owner, key = 2**40+seat, 10+seat, keys[i]
            airborne = (seat == 2 and (799 <= t < LINK or 1198 <= t <= 1270 or WARP <= t < 1333)
                        or seat <= 2 and 110 <= t < 156)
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
            logs["a.life.log"].append(f"WATER1 {t} {seat} 0 0 0 {ground} 1")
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

    def test_no_credit_for_mismatched_native_receipts(self):
        for old, new, why in (("SEAT 2", "SEAT 1", "ECO"), ("eCond_Not 1", "eCond_Not 0", "latch"),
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
        self.reject("route.json", '"revision": 2', '"revision": 1', "wrong command")
        for value in ("true", "2.0", "3"):
            self.reject("route.json", '"revision": 2', '"revision": '+value, "Invalid plan")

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


class Geometry(unittest.TestCase):
    def test_retail_route_and_both_tunnel_heights(self):
        m.layout()
        data = m.mask_profiles.image(m.mask_profiles.levels(), m.MAP)
        w, p = m.cage_readers(data)
        meshes = (0x404d8, 0x41414, 0x41f40, 0x42350, 0x42760, 0x40f00, 0x41d38, 0x41108,
                  0x3f8a8, 0x3fbb4, 0x3fec0, 0x401cc, 0x3f59c, 0x3f498, 0x439a8, 0x43188,
                  0x43fc0, 0x446dc, 0x45b2c, 0x45924, 0x45a28, 0x47594)
        faces = [f for obj in meshes for f in triangles(data, p, obj) if f[2][2] > .45]

        def hits(x, y):
            return {i[0]: pt for _, i, pt in intersections(faces, (x, y, 60), (x, y, -500))}

        for path in (m.CHUTE, m.BEND):
            self.assertTrue(all(hits(x, y) for x, y in path))
        # Archived P2 damage point, chute lip, dismount stone and exit pad.
        for xy, element, material in (((-279.094, -268.653), 0x68548, 0x08000001),
                                      ((-280.17, -279.45), 0x5fe20, 0xc0001),
                                      ((-275.952179, -215.534348), 0x70fec, 0x08000001),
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
            script.field(15, 48, 7)
            for k in (4, 8):
                self.assertEqual(struct.unpack_from("<f", data, p(script.mem+k)+48)[0], radius)
            self.assertEqual(script.macro(17, (0x1971d3, 1)), 0x199a7b)
            self.assertEqual(script.macro(1, (0x19726b, 2)), 0x197f9b)
        self.assertEqual([node(data, 0x199a93+i*8) for i in range(4)],
                         [(3, 1, 7), (4, 3, 3), (5, 23, 0x1a22d0), (4, 11, 15)])
        self.assertEqual(node(data, 0x199b13), (3, 12, 650))
        self.assertEqual(node(data, 0x198093), (6, 23, 0x1a22d0))
        self.assertEqual(node(data, 0x1980db), (4, 4, 139))


if __name__ == "__main__":
    unittest.main()
