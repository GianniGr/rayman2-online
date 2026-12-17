"""Offline unit vectors only; no host, recordings, save data or evidence output."""
from dataclasses import replace
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import whale_air as air


LEASE = (1 << 48)+2
SERIAL = (1 << 44)+7
LEASES = {1: 1, 2: LEASE}
TRACE = Path("unit.trace")


def frame(hp=12, dead=0, z=-40):
    return dict(OWNERS=["1", "2", "0", "0"], LIFE=["2" if dead else "0", str(dead)],
                WORLD=["12", str(hp)], STATE=["0", "0", "-40", "1", "25", "0", str(z)],
                KEYS=["0"]*12)


def row(t, op, a, b, c, *, level=air.BANK, seat=2, hero=65537):
    source, serial = 5, 0
    if op in air.ICON:
        rule, site = air.ICON[op]
    elif op == "P382_LUM":
        rule, site, source, serial = 2, 6, 65540, SERIAL
    else:
        rule, site, source = 1, 75 if op == "P5_TYPE55" else 27, hero
    return list(map(str, ("AIR1", level, t-1, t, seat, seat, LEASES[seat], hero, source,
                          serial, rule, site, op, a, b, c)))


def empty_air():
    lines, points = [], 300
    for t in range(1, 1251):
        after = max(0, air.f32(points+air.f32(-.24)))
        lines.append(row(t, "F106", points, -.24, after))
        if after < .1:
            lines += [row(t, "P234", 255, 0, 3), row(t, "P232", 255, 0, 55)]
        points = after
    return lines


class Ledger(unittest.TestCase):
    def setUp(self):
        self.frames = {t: frame() for t in range(1, 1255)}
        self.start = row(1, "F106", 300, -.24, 299.76)

    def check(self, lines):
        return air.ledger(lines, air.BANK, LEASES, self.frames)

    def test_float_clamp_and_actor_separation(self):
        end = row(2, "P382_SURFACE", 299.76, 8, 300)
        p1 = row(2, "P382_SURFACE", 300, 8, 300, seat=1, hero=1)
        self.assertEqual(self.check([self.start, end, p1])[-2].c, 300)
        for i, bad in ((13, "300"), (14, "8.25"), (15, "307.808")):
            with self.subTest(i=i), self.assertRaises(ValueError):
                self.check([self.start, end[:i]+[bad]+end[i+1:]])
        with self.assertRaisesRegex(ValueError, "F62"):
            self.check([self.start, end, row(2, "P382_SURFACE", 300, 8.5, 300, seat=1, hero=1)])
        with self.assertRaisesRegex(ValueError, "Duplicate icon"):
            self.check([self.start, row(1, "P382_SURFACE", 299.76, 8, 300)])

    def test_map_overrides_and_fixed_step(self):
        for level, wrong in ((air.BANK, -.152), (air.CHASE, -.24)):
            for delta in (wrong, -.192, -.30):
                with self.subTest(level=level, delta=delta), self.assertRaisesRegex(ValueError, "F62"):
                    air.ledger([row(1, "F106", 300, delta, 300+delta, level=level)],
                               level, LEASES, self.frames)
        with self.assertRaisesRegex(ValueError, "F62"):
            self.check([row(1, "P382_SURFACE", 300, 10, 300)])

    def test_foreign_identity_clocks_sites_numbers_and_duplicates(self):
        for i, bad in enumerate(("AIR", air.CHASE, "1", "2", "3", "7", "2", "65538", "1",
                                 "8", "5", "197", "NOOP", "NaN", "inf", "300")):
            with self.subTest(i=i), self.assertRaises(ValueError):
                self.check([self.start[:i]+[bad]+self.start[i+1:]])
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.check([self.start, self.start])
        with self.assertRaisesRegex(ValueError, "low warning"):
            self.check([row(1, "F102_LOW", 300, 0, 300)])

    def test_handoff_only_at_proven_boundary(self):
        old = row(1, "F106", 300, -.152, 299.848, level=air.CHASE)
        new = row(3, "F106", 300, -.152, 299.848, level=air.CHASE, hero=65538)
        self.assertEqual(len(air.ledger([old, new], air.CHASE, LEASES, self.frames, 3)), 2)
        with self.assertRaisesRegex(ValueError, "identity"):
            air.ledger([old, new], air.CHASE, LEASES, self.frames, 4)
        self.frames[1]["LIFE"] = ["2", "10"]
        with self.assertRaisesRegex(ValueError, "dead"):
            self.check([row(2, "F106", 300, -.24, 299.76)])

    def test_priority_type_order_and_real_damage(self):
        before = empty_air()
        hit = row(1251, "P5_TYPE55", 12, -3, 9)
        with self.assertRaisesRegex(ValueError, "Unaccepted"):
            self.check(before+[hit])
        self.frames[1251] = frame(9)
        self.assertEqual(self.check(before+[hit])[-1].c, 9)
        for tail in ([], before[-2:-1], before[-1:], before[-2:][::-1],
                     [row(1250, "P234", 10, 0, 3), before[-1]],
                     [before[-2], row(1250, "P232", 255, 0, 50)]):
            with self.subTest(tail=tail), self.assertRaises(ValueError):
                self.check(before[:-2]+tail+[hit])
        with self.assertRaisesRegex(ValueError, "death mark"):
            self.check(before+[hit, row(1252, "P92_M58", 0, 0, 0)])

    def test_zero_mark_and_no_implicit_refill(self):
        self.frames[1250] = frame(3)
        self.frames[1251] = frame(0)
        self.frames[1252] = frame(0, 10)
        data = empty_air()+[row(1251, "P5_TYPE55", 3, -3, 0)]
        with self.assertRaisesRegex(ValueError, "zero mark"):
            self.check(data)
        data.append(row(1252, "P92_M58", 0, 0, 0))
        self.assertEqual(self.check(data+[row(1254, "P382_SURFACE", 0, 8, 8)])[-1].c, 8)
        with self.assertRaisesRegex(ValueError, "discontinuity"):
            self.check(data+[row(1254, "P382_SURFACE", 300, 8, 300)])

    def test_zero_published_on_placement_but_not_while_dead(self):
        empty = ["0"]*4+["2", "2", "0", "300"]+["0"]*8
        frames = {1: dict(frame(), AIRDATA=empty), 2: frame(0, 1), 3: dict(frame(9), AIRDATA=empty)}
        events = [air.Air(1, 2, 65537, 5, 0, "F106", .23, -.24, 0)]
        air.publications(frames, events)
        for tick, value in ((1, empty[4:]+["0"]*4), (2, empty), (3, None)):
            with patch.dict(frames[tick], AIRDATA=value), self.assertRaisesRegex(ValueError, "AIRDATA"):
                air.publications(frames, events)

    def test_ordinary_lum_double_grant_or_shared_credit(self):
        def credit(t, s=2):
            return row(t, "P382_LUM", 300, 50, 300, seat=s, hero=1 if s == 1 else 65537, level=air.CHASE)
        for i, new in ((9, "0"), (10, "1"), (11, "163"), (14, "51")):
            with self.subTest(i=i), self.assertRaisesRegex(ValueError, "bubble"):
                r = credit(1)
                r[i] = new
                air.ledger([r], air.CHASE, LEASES, self.frames)
        for s in (1, 2):
            with self.assertRaisesRegex(ValueError, "bubble"):
                air.ledger([credit(1), credit(2, s)], air.CHASE, LEASES, self.frames)

    def test_only_capped_early_bank_lum_can_be_ignored(self):
        ordinary = row(105, "P382_LUM", 300, 50, 300, seat=1, hero=1)
        ordinary[8], ordinary[10:12] = "65538", ["1", "131"]
        self.assertEqual(self.check([ordinary])[0].a, 300)
        for i, bad in ((8, "65540"), (11, "6"), (13, "275")):
            with self.subTest(i=i), self.assertRaisesRegex(ValueError, "bubble"):
                self.check([ordinary[:i]+[bad]+ordinary[i+1:]])


class Bubble(unittest.TestCase):
    def setUp(self):
        self.frames = {t: frame() for t in range(1, 5)}
        self.water = {(2, s): [1, 1] for s in (1, 2)}
        self.grant = air.Air(3, 2, 65538, 65540, SERIAL, "P382_LUM", 150, 50, 200)
        self.logs = {
            "shot.log": [f"SHOT Whale_10 2 ALLOC 3 {SERIAL} 0 0 0 0 Lums MIC_LumsBulle",
                         f"SHOT Whale_10 3 RELEASE 3 {SERIAL} 0 0 0 0 _ _"],
            "unit.trace.ai": ["Whale_10 2 18 1 eFunc_GenerateObject -1"],
            "unit.pool.log": ["FRAME 2 1", "SPAWN 2 89 3 Lums MIC_LumsBulle",
                              "PLACE 2 89 0 24 0 -40", "FRAME 2 2", "RETIRE 2 89", "FRAME 2 3", "FRAME 2 4"]}

    def check(self):
        with patch.object(air, "rows", lambda p: (r.split() for r in self.logs[p.name])):
            return air.bubble(TRACE, self.frames, self.water, [self.grant])

    def test_serial_is_not_the_pool_sequence_or_uid(self):
        self.assertEqual(self.check(), [(3, 65540, SERIAL, 150, 200)])
        self.grant = replace(self.grant, serial=89)
        with self.assertRaisesRegex(ValueError, "allocation"):
            self.check()

    def test_no_credit_even_at_close_range_or_with_live_bubble(self):
        with patch.object(air, "rows", lambda p: (r.split() for r in self.logs[p.name])):
            with self.assertRaisesRegex(ValueError, "No native.*1.00 at 2"):
                air.bubble(TRACE, self.frames, self.water, [])
            self.logs["shot.log"].pop()
            self.logs["unit.pool.log"].pop(4)
            with self.assertRaisesRegex(ValueError, "No native.*spawn 2"):
                air.bubble(TRACE, self.frames, self.water, [])
            with self.assertRaisesRegex(ValueError, "release"):
                self.check()

    def test_retired_wrong_spawn_or_other_swimmer(self):
        for name, i, old, bad in (("unit.trace.ai", 0, "18", "19"),
                                  ("unit.pool.log", 2, "24", "17"),
                                  ("unit.pool.log", 4, "89", "88"),
                                  ("shot.log", 0, "MIC_LumsBulle", "Alw_Lums_Model"),
                                  ("shot.log", 1, "10 3", "10 2")):
            log = self.logs[name]
            with self.subTest(name=name, old=old), patch.dict(self.logs, {
                    name: log[:i]+[log[i].replace(old, bad)]+log[i+1:]}), self.assertRaises(ValueError):
                self.check()
        self.water[2, 1] = [0, 0]
        with self.assertRaisesRegex(ValueError, "contact"):
            self.check()

    def test_pool_overlap_and_duplicate_retirement(self):
        pool = self.logs["unit.pool.log"]
        for at, row in ((2, "SPAWN 2 90 3 goutte PHL_Baleine_Bou"), (5, "RETIRE 2 89")):
            with patch.dict(self.logs, {"unit.pool.log": pool[:at]+[row]+pool[at:]}), \
                    self.assertRaises(ValueError):
                self.check()


class Recovery(unittest.TestCase):
    def setUp(self):
        self.hit = air.Air(10, 2, 65537, 65537, 0, "P5_TYPE55", 12, -3, 9)
        self.ai = ["Whale_05 10 65537 1 eProc_SubHitPoints -1",
                   "Whale_05 115 65537 1 eFunc_GetHitPoints -1",
                   "Whale_05 115 65537 1 eProc_PlayerIsDeadWithPlacement -1"]

    def test_opcodes_do_not_classify_zero(self):
        lines = [r.split() for r in self.ai]
        self.assertTrue(air.death_call(lines, [self.hit], 115, []))
        with self.assertRaisesRegex(ValueError, "read"):
            air.death_call(lines[::2], [self.hit], 115, [])
        zero = replace(self.hit, a=3, c=0)
        with self.assertRaisesRegex(ValueError, "zero-HP"):
            air.death_call(lines, [zero], 115, [])
        self.assertTrue(air.death_call(lines, [zero], 115, [replace(zero, t=115, op="P92_M58")]))

    def test_permission_rearmed_only_on_first_step_after_placement(self):
        initial = "BANK1 100 2 85 1".split()
        resumed = "BANK1 716 2 85 1".split()
        air.bank_permissions([initial, resumed], 99, 715)
        for bad in ([initial], [initial, resumed, resumed], [initial, "BANK1 715 2 85 1".split()],
                    [initial, "BANK1 716 1 85 1".split()], [resumed, initial]):
            with self.assertRaisesRegex(ValueError, "permission"):
                air.bank_permissions(bad, 99, 715)

    def test_checkpoint_requires_return_walk_overlap_and_prior_ground(self):
        frames = {t: frame(9) for t in range(716, 801)}
        f = frames[800]
        f["STATE"][4] = "26.1"
        f["WORLD"] += ["0", "0", "54,GenCheckpoint,CHR_CheckP,14,0,0,27,0,-40"]
        f["KEYS"][1] = "8"
        water = {(t, 2): [0, 0, 0, 1] for t in frames}
        marker = "Whale_05 800 54 2 3 0 27 0 -40 25 0 -40".split()
        args = frames, water, [(114, 2)]
        air.bank_marker(marker, *args)
        for i, bad in enumerate(("Whale_10", "740", "55", "1", "15", "1",
                                 "28", "nan", "0", "24.9", "1", "-41")):
            with self.subTest(i=i), self.assertRaisesRegex(ValueError, "MARKER_SAVE"):
                air.bank_marker(marker[:i]+[bad]+marker[i+1:], *args)
        water[800, 2][3] = 0
        with self.assertRaisesRegex(ValueError, "support"):
            air.bank_marker(marker, *args)

    def test_placement_requires_pre_zero_proof_and_600_dead_ticks(self):
        frames = {}
        for t in range(1, 846):
            dead = 115 <= t < 715
            f = frame(0 if dead else 12 if t < 10 else 9, (715-t+59)//60 if dead else 0)
            if 11 <= t < 115:
                f["KEYS"][9] = str(143 << 16)
            if 715 <= t < 790:
                f["STATE"][4] = "0"
            if 790 <= t < 818:
                f["KEYS"][1] = "8"
            frames[t] = f
        views = [f"DEATH_VIEW {t} 2 22 {i}" for t in range(11, 116)
                 for i in ((0, 5) if t == 115 else (0, 5, 127))]
        logs = {"unit.trace.ai": self.ai,
                "unit.life.log": views+["RECOVER 715 2 22 144 144", "OLD_CONTACT 715 0"],
                "hurt.log": ["HURT Whale_05 10 2 12 9 65537 rayman YLT_RaymanModel"],
                "incoming.log": ["INCOMING Whale_05 10 2 255 5 icones ARG_IconeGestio 0 0 1"]*2,
                "survey.log": [f"OHP1 DEATH_POSITIVE Whale_05 115 2 2 {LEASE} 9 30 110 12",
                               f"OHP1 PLACEMENT Whale_05 715 2 2 {LEASE} 9 30 110 12"]}
        events = [replace(self.hit, op="P234"), replace(self.hit, op="P232"), self.hit]
        args = (TRACE, frames, events, [(114, 2)], {115: [2, 10, 1, 1, 1], 715: [0, 0, 1, 1, 2]}, LEASE)
        with patch.object(air, "rows", lambda p: (r.split() for r in logs[p.name])):
            self.assertEqual(air.drowning(*args)["returned_hp"], 9)
            with patch.dict(logs, {"unit.life.log": views+["RECOVER 715 2 22 106 106"]}):
                self.assertEqual(air.drowning(*args)["returned"], 715)
            with patch.dict(logs, {"unit.life.log": views+["RECOVER 715 2 22 107 107"]}), \
                    self.assertRaisesRegex(ValueError, "recovery"):
                air.drowning(*args)
            with patch.dict(logs, {"survey.log": []}), self.assertRaisesRegex(ValueError, "pre-zero"):
                air.drowning(*args)
            with patch.dict(logs, {"hurt.log": []}), self.assertRaisesRegex(ValueError, "hurt"):
                air.drowning(*args)
            with patch.dict(logs, {"unit.life.log": logs["unit.life.log"][1:]}), \
                    self.assertRaisesRegex(ValueError, "I22"):
                air.drowning(*args)
            with patch.dict(logs, {"unit.life.log": views+["RECOVER 715 2 22 144 106"]}), \
                    self.assertRaisesRegex(ValueError, "recovery"):
                air.drowning(*args)
            frames[714]["LIFE"] = ["0", "0"]
            with self.assertRaisesRegex(ValueError, "HP/LIFE"):
                air.drowning(*args)


class Pilot(unittest.TestCase):
    def test_isolate_control_and_native_log_paths(self):
        inherited = dict(OSO_TEST_DEATH="2", R2_REGRESS_OUT="old", OSO_DIR="old",
                         OSO_PROFILE="old", OSO_AIR_LOG="old", OSO_AI_WATCH="1")
        with patch.dict(air.os.environ, inherited):
            env = air.environment(air.CHASE, Path("box"), Path("capture"))
        self.assertFalse({"OSO_TEST_DEATH", "R2_REGRESS_OUT", "OSO_DIR"} & env.keys())
        self.assertEqual(env["OSO_AI_WATCH"], "18")
        self.assertEqual(Path(env["OSO_PROFILE"]), Path("box/profile"))
        self.assertEqual(Path(env["OSO_AIR_LOG"]), Path("capture/air.log"))

    def test_dry_safety_and_dive_release(self):
        a, b = [air.Pilot(air.BANK, seat) for seat in (1, 2)]
        self.assertTrue(all(a.step(t, {}) == air.IDLE for t in range(1, air.END[air.BANK]+1)))
        self.assertEqual(b.step(335, frame()), (17, air.AXIS))
        self.assertEqual(b.step(615, frame()), (17, 16385))
        self.assertEqual(b.step(753, frame(z=-24.4)), air.IDLE)
        self.assertEqual(b.step(940, frame()), (513, air.AXIS))
        self.assertEqual(b.step(1090, frame(z=-44)), air.IDLE)
        self.assertEqual(b.step(3000, frame(0, 1)), air.IDLE)
        self.assertEqual(b.step(3080, frame(9)), (8, air.AXIS))

    def test_chase_steers_from_socket_bearing_and_depth(self):
        p = air.Pilot(air.CHASE, 2, legacy=True)
        f = frame()
        f["STATE"][4:] = ["15760", "0", "-3620"]
        f["WORLD"] += ["1", "0", "18,baleine,CHR_Baleine_a_b,46,0,0,15780,0,-3640"]
        self.assertEqual(p.step(810, f), (513, 32769))
        f["STATE"][4:] = ["15780", "-10", "-3650"]
        self.assertEqual(p.step(811, f), (17, air.AXIS))

    def test_intercept_does_not_follow_whale_down_or_chase_past_drop(self):
        p = air.Pilot(air.CHASE, 2)
        f = frame()
        f["STATE"][4:] = ["15750", "0", "-3612"]
        f["WORLD"] += ["1", "0", "18,baleine,CHR_Baleine_a_b,46,0,0,15787.4,0,-3643.8"]
        self.assertEqual(p.step(775, f), (1, 32769))
        delayed = air.Pilot(air.CHASE, 2)
        self.assertEqual(delayed.step(775, f), (1, 32769))
        f["WORLD"][-1] = "18,baleine,CHR_Baleine_a_b,46,0,0,15800,-12,-3670"
        self.assertEqual(delayed.step(840, f), (513, 32769))
        f["STATE"][4:] = ["15763", "0", "-3620"]
        self.assertEqual(p.step(810, f), (513, 32769))
        f["STATE"][4] = "15760"
        self.assertEqual(p.step(811, f), (513, 32769))
        f["STATE"][4:] = ["15774", "0", "-3635"]
        self.assertEqual(p.step(950, f), (1, 32769))
        f["STATE"][6] = "-3645"
        self.assertEqual(p.step(960, f), (17, 32769))
        f["STATE"][4:] = ["15781", "0", "-3638"]
        self.assertEqual(p.step(980, f), air.IDLE)


class Wire(unittest.TestCase):
    """Exercise the socket reader at a bank input edge, without opening a socket."""
    def setUp(self):
        self.frames, self.logs, self.commits, self.polls = {}, {}, {}, {}
        self.recv = {s: {} for s in range(1, 5)}
        for t in (105, 106):
            f = frame()
            f.update(MAXHP=["30", "30"], SCENE=["0"], EGATE=["0"], SAMPLES=["0"]*8)
            if t == 106:
                f["KEYS"][1] = "1"
                f["SAMPLES"][:4] = ["1", "2", "2", "2"]
            self.frames[t] = f
        for s in (1, 2):
            k = s-1
            lines = [f"ID {s}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 3", "NAME 1 Player 1",
                     "NAME 2 Player 2", "GENERATIONS 1 2 0 0", "HEADING 1", "LEVEL 1 Whale_05"]
            self.recv[s] = {1: (0, 0, 0), 2: (105, k, 105)}
            self.commits[s, 2] = 105, s, k
            self.polls[106, s] = 2, s, k
            for t, f in self.frames.items():
                for kind in ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "ACTIVE", "SAMPLE", "STATE", "WORLD"):
                    value = {"ACTIVE": ["3"], "SAMPLE": ["0" if t == 105 else "2"]}.get(kind, f.get(kind))
                    lines.append(f"{kind} {t} "+" ".join(value))
                if t == 105:
                    lines.append("INPUTT 2 1 105 49153" if k else "INPUTT 2 0 105")
            self.logs[f"p{s}.log"] = lines

    def replay(self):
        with patch.object(air, "relay_inputs", return_value=(self.recv, self.commits)), \
                patch.object(air, "mailboxes", return_value=self.polls), \
                patch.object(air, "rows", lambda p, socket: (r.split() for r in self.logs[p.name])):
            return air.sockets(Path("."), air.BANK, self.frames)

    def test_sent_committed_polled_and_acknowledged(self):
        self.assertEqual(self.replay()[106, 2], 49153)
        self.polls[106, 2] = (2, 1, 1)
        with self.assertRaisesRegex(ValueError, "unbound"):
            self.replay()

    def test_live_idle_poll_cannot_disappear_from_both_logs(self):
        self.frames[106]["SAMPLES"][:2] = ["0", "0"]
        lines = self.logs["p1.log"]
        lines[lines.index("SAMPLE 106 2")] = "SAMPLE 106 0"
        with self.assertRaisesRegex(ValueError, "native reply"):
            self.replay()

    def test_foreign_axis_divergent_peer_and_missing_commit(self):
        lines = self.logs["p2.log"]
        for old, new in (("105 49153", "105 16385"), ("SAMPLE 106 2", "SAMPLE 106 0"),
                         ("WORLD 106 12 12", "WORLD 106 12 9")):
            with self.subTest(old=old), patch.dict(self.logs, {
                    "p2.log": [r.replace(old, new) for r in lines]}), self.assertRaises(ValueError):
                self.replay()
        del self.commits[2, 2]
        with self.assertRaisesRegex(ValueError, "Uncommitted"):
            self.replay()
