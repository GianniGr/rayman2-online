"""In-memory protocol and interpreter examples. No host, sockets, saves or captures."""
import asyncio
from copy import deepcopy
from dataclasses import replace
from io import BytesIO
from unittest import TestCase
from unittest.mock import AsyncMock, Mock

from qa import rodeo_departure as d


def trace(skip=False, cleanup=False):
    s = """VISIT 1 Rodeo_60
EDGE 1 Rodeo_60 62 22 29 0 1 3
EDGE 48 Rodeo_60 15 11 14 0 16 3
EDGE 128 Rodeo_60 15 11 14 0 3 5
EDGE 550 Rodeo_60 15 11 14 0 5 11
EDGE 600 Rodeo_60 15 11 14 0 11 18
EDGE 627 Rodeo_60 15 11 14 0 18 6
EDGE 1000 Rodeo_60 62 22 29 0 3 4
AUTO 1000 SCENE 62 81
"""
    if skip:
        s += "EDGE 1040 Rodeo_60 62 22 29 0 4 6\nRODEO_EXIT 1100 62 81 20123 1\n"
    else:
        if cleanup:
            s += "EDGE 1099 Rodeo_60 62 22 29 0 4 2\n"
        s += "RODEO_EXIT 1100 61 81 20125 1\n"
    return (s+"BOUNDARY 1100 EXIT Raycap 0\n").encode()


def interpreter(skip=False, cleanup=False, sent=1099):
    data = []

    def calls(t, uid, r, *nodes):
        for node in nodes:
            name, _, result = node.partition(":")
            data.append(["Rodeo_60", str(t), str(uid), str(r), name, result or "-1"])

    calls(600, 15, 1, "eProc_SetMainActor")
    calls(720, 15, 2, "eProc_ReadAnalogJoystick", "eProc_RotatePersoAroundZ")
    calls(1000, 62, 1, "eFunc_DistanceToWP", "eCond_Lesser:1", "eCond_CollideWithGround:1",
          "eProc_ActivateObject", "eProc_DesactivateObject", "eProc_ChangeMyComport")
    if skip:
        calls(1040, 62, 2, "eCond_JustPressedBut:1", "eCond_IsTimeElapsed:1", "eProc_ChangeMyComport")
        calls(1100, 62, 2, "eFunc_TextAffiche", "eProc_SetHitPointsInit", "eFunc_GetHitPoints",
              "eProc_SetUsedExitIdentifier", "eProc_ChangeMap")
    else:
        calls(sent, 62, 3, "eFunc_TextAffiche", "eProc_SetHitPointsMax")
        if cleanup:
            calls(sent, 62, 3, "eFunc_TextAffiche", "eProc_KillPerso", "eProc_ActivateObject",
                  "eProc_ChangeMyComport")
        calls(1100, 61, 1, "eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax",
              "eCond_Equal:0", "eCond_Equal:0", "eCond_Equal:1", "eProc_DesactivateObject",
              "eProc_ChangeOneCustomBit", "eProc_SetUsedExitIdentifier", "eProc_SetHitPointsInit",
              "eFunc_GetHitPoints", "eProc_ChangeMap")
    return data


def frame(pos, token="0"):
    return dict(STATE=[*map(str, pos), "1", "0", "0", "0"], OWNERS=["1", "2", "3", "4"],
                LIFE=["0"]*5, EXTRA="12 0 0 0 12 30 0 0 0 12 30".split(), MAXHP=["30", "30"],
                KEYS=["0"]*12, SAMPLES=["0"]*8, SCENE=[token], EGATE=["0"], WORLD=["12", "12", "1", "0"],
                FLAGS=["0"]*7, CELLS=["0"]*45)


def vehicle(f, mounted=True):
    head = "15 11 14 2 1 1 14" if mounted else "15 11 14 1 0 0 0"
    f["VEHICLE"] = head.split()+f["STATE"][:3]+"0 32767 0 -32767 0 0 0 12 30".split()


def ride():
    frames = {}
    for t in range(1, 1161):
        part = max(0, min(1, (t-627)/372))
        p = (9+334*part-max(0, min(80, 300-t))*.15, 8+3*part, -30+81*part)
        f = frames[t] = frame(p, "81" if 1000 <= t <= 1100 else "0")
        if 600 <= t < 1000:
            vehicle(f, t > 600)
        if 220 <= t < 300 or 710 <= t < 725:
            f["KEYS"][0] = "4"
    return frames


class Proof(TestCase):
    def test_listener_and_health_at_the_handoff(self):
        frames = {t: frame((0, 0, 0)) for t in (1099, 1100, 1101)}
        for f in frames.values():
            f["WORLD"][0] = "9"
        rows = tuple((i, 9 if i == 1 else 12, 30, 110, 9) for i in range(1, 5))
        observed = d.health_handoff.Health(15, 15, 287, rows[0][1:], rows)
        self.assertEqual(d.continuity(observed, 287, frames, 1100)[:4], (9, 12, 12, 12))
        for bad in (dict(epoch=123), dict(continuation=7), dict(fixed=(9, 30, 110, 12)),
                    dict(rows=rows[:2]+rows[:1:-1])):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                d.continuity(replace(observed, **bad), 287, frames, 1100)
        frames[1101]["WORLD"][0] = "12"
        with self.assertRaises(ValueError):
            d.continuity(observed, 287, frames, 1100)

    def test_delivery_and_cleanup(self):
        for skip, cleanup, sent in ((False, False, 1100), (False, False, 1099),
                                    (False, True, 1099), (True, False, 1099)):
            with self.subTest(skip=skip, cleanup=cleanup, sent=sent):
                proof = d.playback(trace(skip, cleanup), skip)
                self.assertEqual((proof["start"], proof["token"], proof["tick"]), (1000, 81, 1100))
                self.assertEqual(d.native(interpreter(skip, cleanup, sent), proof), {720})

    def test_no_arm_only_handback_forcing_or_wrong_identity(self):
        for old, new in ((b"15 11 14", b"15 11 13"), (b"5 11\n", b"5 4\n"),
                         (b"18 6\n", b"18 7\n"), (b"22 29", b"22 28"),
                         (b"3 4\n", b"3 5\n"), (b"AUTO 1000 SCENE 62 81\n", b""),
                         (b"RODEO_EXIT", b"AUTO 1000 END_SCENE 62 81\nRODEO_EXIT"),
                         (b"61 81 20125", b"61 82 20125"), (b"20125 1", b"20125 2"),
                         (b"1100 61", b"1099 61"), (b"1100 61", b"1100 62"),
                         (b"EXIT Raycap", b"TEST_EXIT Raycap"), (b"EXIT Raycap", b"WIPE Rodeo_60"),
                         (b"Raycap 0", b"Raycap 1"), (b"Raycap", b"Mapmonde")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                d.playback(trace().replace(old, new), False)
        for skip in (False, True):
            with self.assertRaises(ValueError):
                d.playback(trace(skip), not skip)
        with self.assertRaises(ValueError):
            d.playback(trace(True).replace(b"4 6\n", b"4 2\n"), True)

    def test_receipt_without_native_calls_fails(self):
        for skip in (False, True):
            proof = d.playback(trace(skip, not skip), skip)
            for i, row in enumerate(interpreter(skip, not skip)):
                if row[1] == "720":
                    continue
                with self.subTest(skip=skip, call=row), self.assertRaises(ValueError):
                    records = interpreter(skip, not skip)
                    del records[i]
                    d.native(records, proof)
        proof = d.playback(trace(), False)
        with self.assertRaises(ValueError):
            d.native(interpreter(sent=1098), proof)
        records = interpreter(sent=1100)
        records[-2], records[-3] = records[-3], records[-2]
        with self.assertRaises(ValueError):
            d.native(records, proof)

    def test_mounted_continuity_scene_and_neutrality(self):
        proof = d.playback(trace(), False)
        frames = ride()
        self.assertEqual(d.timeline(frames, proof, range(710, 725))["turns"], 15)
        for t, key, i, bad in ((600, "VEHICLE", 3, "2"), (700, "VEHICLE", 4, "2"),
                               (701, "VEHICLE", 5, "17"), (702, "VEHICLE", 6, "6"),
                               (800, "VEHICLE", 17, "8"), (850, "SAMPLES", 3, "12"),
                               (920, "LIFE", 0, "4"), (1001, "SCENE", 0, "0"),
                               (1099, "KEYS", 0, "1"), (1100, "SCENE", 0, "0"),
                               (1100, "OWNERS", 0, "9"), (1101, "SCENE", 0, "81")):
            with self.subTest(t=t, key=key), self.assertRaises(ValueError):
                changed = deepcopy(frames[t])
                changed[key][i] = bad
                d.timeline({**frames, t: changed}, proof, range(710, 725))
        with self.assertRaises(ValueError):
            d.timeline(frames, proof, set())
        vehicle(frames[1030])
        with self.assertRaises(ValueError):
            d.timeline(frames, proof, range(710, 725))

    def test_vote_requires_a_live_alternate_gate_and_all_current_leases(self):
        proof = d.playback(trace(True), True)
        frames = ride()
        with self.assertRaisesRegex(ValueError, "1188"):
            d.timeline(frames, proof, range(710, 725))
        frames[1040]["CELLS"][37] = "8"
        d.timeline(frames, proof, range(710, 725))
        broadcasts = [1000, 1002, 1004, 1006, 1008]
        observations = [(broadcasts, t-1) for t in broadcasts[1:]]
        receipts = [f"ACCEPT {t} {t-1} 81 {seat} {seat} {seat}".split()
                    for seat, t in enumerate(broadcasts[1:], 1)]
        marker = ["1039 81 Rodeo_60 15".split()]
        self.assertEqual(d.approvals(proof, observations, receipts, marker), broadcasts)
        for bad in (None, [], marker*2, ["1038 81 Rodeo_60 15".split()],
                    ["1039 81 Rodeo_60 7".split()], ["1039 82 Rodeo_60 15".split()]):
            with self.subTest(marker=bad), self.assertRaises(ValueError):
                d.approvals(proof, observations, receipts, bad)
        for i in range(1, 7):
            foreign = deepcopy(receipts)
            foreign[2][i] = "90"
            with self.subTest(field=i), self.assertRaises(ValueError):
                d.approvals(proof, observations, foreign, marker)
        with self.assertRaises(ValueError):
            d.approvals(proof, observations, receipts[:3], marker)
        with self.assertRaises(ValueError):
            d.approvals(proof, observations[:3]+[(broadcasts[:4], 1007)], receipts, marker)
        plain = d.playback(trace(), False)
        self.assertEqual(d.approvals(plain, [([1000], None)]*4, [], None), [])
        with self.assertRaises(ValueError):
            d.approvals(plain, [([1000], None)]*4, [], marker)


class Inputs(TestCase):
    @staticmethod
    def foot(driver, t, p, shell, clip):
        f = frame((*p, -30.34))
        vehicle(f, False)
        f["VEHICLE"][7:9] = list(map(str, shell))
        f["VEHICLE"][16] = str((clip << 16) | 1 if clip else 0)
        return driver.command(t, f)

    def test_pair3_settled_shell_is_not_charging(self):
        # Rounded P1 socket observations from diagnostic-rodeo60-7fnvfa83.
        driver = d.Pilot()
        parked = (-1.115, 39.751)
        foot = self.foot
        self.assertEqual(foot(driver, 120, (.041, -3.439), parked, 305), 0)
        self.assertEqual(foot(driver, 189, (6.754, 1.376), parked, 297), 0)
        for t in (195, 543):
            self.assertEqual(foot(driver, t, (6.754, 1.376), parked, 297), 10)  # northwest
        self.assertEqual(foot(driver, 570, (7.287, 4.26), parked, 304), 8)
        self.assertEqual(foot(driver, 600, (7.565, 9), (-1.114, 39.734), 298), 9)
        self.assertEqual(foot(driver, 651, (8.046, 17.071), (.472, 34.345), 0), 9)
        self.assertEqual(foot(driver, 684, (5.929, 21.118), (2.332, 29.805), 298), 5)
        self.assertEqual(foot(driver, 702, (5.082, 23.477), (3.397, 27.301), 0), 5)
        self.assertEqual(foot(driver, 714, (4.233, 24.731), (-1.146, 41.772), 310), 0)
        self.assertEqual(foot(driver, 840, (.09, 39.136), (-1.144, 41.605), 306), 0)

    def test_retreat_latches_until_native_fatigue(self):
        for tired in (299, 300, 302, 301):
            driver = d.Pilot()
            foot = self.foot
            self.assertEqual(foot(driver, 300, (-4, 3), (-1, 39), 298), 0)
            self.assertEqual(foot(driver, 492, (-4, 3), (-4, 13.2), 298), 0)
            self.assertEqual(foot(driver, 495, (-4, 3), (-4, 12.8), 298), 4)
            self.assertEqual(foot(driver, 510, (-2, 3), (-4, 12.9), 298), 4)
            # Neither a long clock nor clip loss is permission to turn back.
            for t, clip in ((723, 298), (726, 0), (729, 309)):
                self.assertEqual(foot(driver, t, (25, 9), (20, 9), clip), 4)
            self.assertEqual(foot(driver, 732, (25, 9), (20, 9), tired), 8)
            self.assertEqual(foot(driver, 735, (25, 9), (20, 9), 0), 8)
            self.assertEqual(foot(driver, 762, (22, 9), (21.8, 9), tired), 0)
            self.assertEqual(foot(driver, 765, (22, 9), (21, 9), 315), 0)

    def test_ramp_contact_approaches(self):
        # Consecutive P1 decisions near each deflection in eccdmyhr.
        # Replay observations, not the route that changed inputs might take.
        previous = 0
        for t, pos, basis, turn in (
                (1035, (71.254, 8.943, 4.480), "-18487 -910 -27039", d.RIGHT),
                (1038, (71.725, 8.967, 5.205), "-18207 -910 -27228", d.RIGHT),
                (1062, (75.170, 8.161, 10.579), "-22916 -5369 -22797", d.LEFT),
                (1065, (75.716, 8.334, 11.381), "-20566 -7292 -24444", d.LEFT),
                (1074, (77.161, 8.876, 13.592), "-18279 -4798 -26768", d.LEFT),
                (1077, (77.628, 9.006, 14.309), "-18009 -4799 -26950", d.LEFT)):
            if t != previous+3:
                driver = d.Pilot()
            previous = t
            f = frame(pos)
            vehicle(f)
            f["VEHICLE"][13:16] = basis.split()
            self.assertEqual(driver.command(t, f), turn, t)

    def test_ramp_crossing_and_wall_margin(self):
        uphill = "-17825 0 -27492"
        # Hold low past #17, cross, straighten out by #16, then stay
        # clear of both the upper wall and #21. Each is a fresh heading.
        for x, y, basis, turn in ((70, 7.5, uphill, 0), (72, 7.5, uphill, d.LEFT),
                                  (75, 8.6, "-16527 -12275 -25490", 0),
                                  (79.5, 11.3, "-17218 -8481 -26555", d.RIGHT),
                                  (81.8, 11.95, uphill, 0), (81.8, 12.4, uphill, d.RIGHT),
                                  (81.8, 11.3, uphill, d.LEFT), (92, 11.1, uphill, 0)):
            with self.subTest(x=x, y=y):
                f = frame((x, y, (x-57.2)*1.54-17.2))
                vehicle(f)
                f["VEHICLE"][13:16] = basis.split()
                self.assertEqual(d.Pilot().command(999, f), turn)

    def test_plateau_contacts(self):
        # Frozen P1 observations in 9fi5sumx: #19 grazes, then the
        # premature return to center after #42 that led straight into #45.
        for t, pos, basis, turn in (
                (1446, (144.281, 11.668, 47.410), "-32751 -167 -996", d.LEFT),
                (1449, (144.993, 11.667, 47.428), "-32766 246 -45", d.LEFT),
                (1587, (178.429, 4.685, 47.320), "-32764 244 352", d.RIGHT),
                (1590, (179.171, 4.694, 47.320), "-32694 -2164 249", d.RIGHT)):
            f = frame(pos)
            vehicle(f)
            f["VEHICLE"][13:16] = basis.split()
            self.assertEqual(d.Pilot().command(t, f), turn, t)

    def test_round_low_side_then_enter_bridge(self):
        # A steep diagonal past the base of #45. At the same heading the
        # pilot must settle on the approach, then unwind before the lip.
        for x, y, basis, turn in (
                (187, -1.4, "-32051 6813 0", d.RIGHT),
                (189.4, -2.7, "-28377 16383 0", d.LEFT),
                (195, -5.1, "-32747 -1144 0", d.LEFT),
                (200, -3.6, "-25101 -21062 0", d.LEFT),
                (204, 1.45, "-15383 -28932 0", 0),
                (205.6, 4.5, "-15383 -28932 0", d.RIGHT),
                (206.7, 6.8, "-15383 -28932 0", d.RIGHT),
                (218, 9.2, "-32767 0 0", 0)):
            with self.subTest(x=x, y=y):
                f = frame((x, y, 47.32))
                vehicle(f)
                f["VEHICLE"][13:16] = basis.split()
                self.assertEqual(d.Pilot().command(1710, f), turn)

    def test_lane_sides_coast_and_lock(self):
        driver = d.Pilot()
        for t, x, y, expected in ((700, 40, 6, d.LEFT), (703, 40, 13, d.RIGHT),
                                  (706, 220, 9.2, 0), (709, 338, 8, 0)):
            f = frame((x, y, 51))
            vehicle(f)
            self.assertEqual(driver.command(t, f), expected)
        f = frame((40, 6, 51), "81")
        vehicle(f)
        self.assertEqual(driver.command(712, f), 0)
        f["SCENE"] = ["0"]
        self.assertEqual(driver.command(715, f), 0)

    def test_no_vote_until_current_scene_and_real_eligibility(self):
        for vote in (True, False):
            peer = Mock(slot=3, seq=0)
            peer.writer.drain = AsyncMock()
            lines = ["LEVEL 1 Rodeo_60", "VOTE 1000 81 15 3"]
            for t in range(1001, 1005):
                f = frame((0, 0, 0), "82" if t == 1002 else "81")
                if t != 1001:
                    f["CELLS"][37] = "8"
                lines.append(f"ACTIVE {t} 15")
                lines.extend(f"{k} {t} {' '.join(f[k])}" for k in ("LIFE", "KEYS", "SCENE", "CELLS", "WORLD"))
            peer._line = AsyncMock(side_effect=[(s+"\n").encode() for s in lines]+[b""])
            folder = Mock()
            folder.__truediv__ = Mock(return_value=Mock(open=Mock(return_value=BytesIO())))
            asyncio.run(d.stream(peer, folder, 1005, vote))
            writes = [c.args[0] for c in peer.writer.write.call_args_list[1:]]
            self.assertEqual(writes, [b"INPUTT 1 0 0\n", b"INPUTT 2 0 1002 16385\n"]+
                             ([b"SKIP 1003 81\n"] if vote else []))

    def test_guest_projection_and_lease(self):
        # A tiny wire-only example, independent of the longer native trace.
        proof = dict(board=4, start=5, tick=6, track=20125, token=81)
        frames = {t: frame((0, 0, 0), "81" if t in (5, 6) else "0") for t in range(1, 8)}
        lines = ["ID 4", "INPUTT 1 0 0", "TIMED 1", "HEADING 1", "ROSTER 15",
                 "GENERATIONS 1 2 3 4", "LEVEL 1 Rodeo_60"]
        frames[4]["SAMPLES"][-2:] = ["4", "2"]
        for t, f in frames.items():
            if t == 7:
                lines.append("LEVEL 7 Raycap 65 1 0")
            lines.append(f"LIFE {t} 0 0")
            lines.extend(f"{k} {t} {' '.join(f[k])}" for k in
                         ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS"))
            lines.extend([f"ACTIVE {t} 15", f"SAMPLE {t} {2 if t == 4 else 0}",
                          f"STATE {t} 0 0 0 1 0 0 0", f"WORLD {t} 12 12 1 0"])
            if t in (3, 6):
                lines.append(f"INPUTT {t//3+1} 0 {t} 16385")
            if t == 5:
                lines.append("VOTE 5 81 15 0")

        def verify(text, lease=4):
            return d.socket(iter(s.split() for s in text.splitlines()), 4, frames, proof,
                            {(4, 2): (3, 0, 3)}, {(4, 4): (2, lease, 0)})

        text = "\n".join(lines)
        self.assertEqual(verify(text), ([5], None))
        with self.assertRaises(ValueError):
            verify(text, 3)
        for old, new in (("ACTIVE 6 15", "ACTIVE 6 7"), ("SCENE 6 81", "SCENE 6 0"),
                         ("65 1 0", "65 2 0"), ("INPUTT 2 0", "INPUTT 2 4"),
                         ("SAMPLE 4 2", "SAMPLE 4 0"), ("VOTE 5 81", "VOTE 5 82")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(text.replace(old, new))
