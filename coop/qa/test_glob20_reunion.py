"""Offline only: python -B -m unittest qa.test_glob20_reunion"""
from collections import defaultdict
from contextlib import contextmanager
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import glob20_reunion as route


OPEN, END, LAST = 318, 963, 1080


def xyz(p):
    return " ".join(f"{n:.3f}" for n in p)


def position(t):
    if t <= 90:
        return route.PATH[0]
    if t < OPEN:
        i, n = divmod(t-90, 30)
        return tuple(a+(b-a)*n/30 for a, b in zip(route.PATH[i], route.PATH[i+1]))
    x, y, z = position(OPEN-1)
    return x, y, z+max(0, 3-abs(t-1010)*.18)


def fixture(root, scripted=False):
    """Disposable text journals only; no entry blobs or engine callbacks."""
    data = defaultdict(list)
    plan = dict(mode="direct", level="GLob_20", players=4, ticks=LAST, axis=16385,
                watch=route.WATCH, host="a"*64, sna=route.DIGEST)
    data["route.json"].append(json.dumps(plan))
    data[route.DIRECT].append(route.SCOPE)
    data["fresh.txt"].append("GLob_20 a.trace")
    data["a.trace"] = [
        "VISIT 1 GLob_20", "EDGE 3 GLob_20 63 35 47 0 1 3",
        "EDGE 318 GLob_20 63 35 47 0 3 4", "AUTO 318 SCENE 63 1",
        "EDGE 319 GLob_20 66 38 50 0 1 2",
        "EDGE 962 GLob_20 1 0 0 0 2 10", "EDGE 962 GLob_20 63 35 47 0 4 2",
        "EDGE 963 GLob_20 1 0 0 0 10 2", "EDGE 963 GLob_20 31 23 29 0 1 2",
        "G20_RETURN 963 1 4 2", "AUTO 963 END_SCENE 63 1"]
    if scripted:
        data["a.trace"][2:2] = ["EDGE 5 GLob_20 41 20 34 0 4 2", "ENTRY 5 BEGIN 41",
                               "EDGE 315 GLob_20 41 20 34 0 2 3", "ENTRY 315 END 41"]

    def ai(t, uid, r, *calls):
        for call in calls:
            data["a.trace.ai"].append(f"GLob_20 {t} {uid} {r} {call}")

    ai(318, 63, 1, "eFunc_DistanceToWP -1", "eCond_Lesser 1", "eCond_CollideWithGround 1",
       "eProc_ActivateObject -1", "eProc_ChangeMyComport -1")
    for t, misses, action in ((321, 0, "ChangeAction"), (700, 3, "FixePositionPerso"), (790, 2, "ChangeAction")):
        ai(t, 63, 3, "eFunc_TextAffiche -1", "eProc_SetHitPointsMax -1")
        ai(t+1, 66, 1, "eFunc_GetHitPointsMax -1", "eCond_Different 1", "eProc_SetHitPointsMax -1",
           *(["eCond_Equal 0"]*misses), "eCond_Equal 1", f"eProc_{action} -1")
    ai(962, 63, 3, "eFunc_TextAffiche -1", "eProc_SetHitPointsMax -1", "eFunc_TextAffiche -1",
       "eProc_ActivateObject -1", "eProc_ChangeComport -1", "eProc_ChangeMyComport -1")
    ai(963, 63, 2, "eProc_SetBooleanInArray -1", "eProc_DesactivateObject -1")
    ai(963, 63, 6, "eProc_ActivateObject -1")
    relay = data["relay.input.log"]
    for i in route.SEATS:
        data[f"p{i}.log"] = [f"ID {i}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1", "ROSTER 15",
                             "GENERATIONS 1 2 3 4", "LEVEL 1 GLob_20"]
        relay.append(f"RECV 1 {i} {i} 1 0 0 0 STALE")
        relay.append(f"COMMIT 1 {i} {i} 1 0 0 0 STALE")
    pilot = route.Pilot()
    mask = 0
    spawn = xyz(route.PATH[0])

    def guest(t):
        if not scripted:
            return xyz(position(t))
        x, y, z = route.PATH[0]
        return xyz((x, y, z+max(0, 3-abs(t-1010)*.18)))

    for t in range(1, LAST+1):
        data["a.interaction.log"].append(f"LEVEL {t} {t} GLob_20")
        data["a.life.log"].append(f"LIFE {t} 0")
        active = OPEN <= t < END
        seq = (t-1)//3+1
        shown = seq if t > 3 and not OPEN <= t <= END else 0
        cells = ["0"]*45
        if t >= END:
            cells[34] = str(1 << 20)
        common = [f"CELLS {t} "+" ".join(cells), f"MAXHP {t} 30 30", f"SCENE {t} {int(active)}",
                  f"EGATE {t} 0", f"EXTRA {t} 12 {spawn} 12 30 {spawn} 12 30",
                  f"KEYS {t} 0 {mask if shown else 0} 0 0 0 0 0 0 0 0 0 0"]
        primary = xyz(position(min(t+65, OPEN-1))) if scripted else spawn
        end = ([f"MOVIE {t} 1 63 318"] if active else []) + [
            f"STATE {t} {primary} 1 {guest(t)}", f"WORLD {t} 12 12 0 0"]
        f = {line.split()[0]: line.split()[2:] for line in common+end}
        f["LIFE"] = ["0"]*5
        next_mask = pilot.command(t, f) if t % 3 == 0 else mask
        samples = []
        if mask and shown:
            data["a.movement.log"].append(f"MOVE1 {t} 2 22 GLob_20 {mask} 29439 {mask} 767 1 0 {guest(t-1)}")
        for i in route.SEATS:
            log = data[f"p{i}.log"]
            log.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", f"SAMPLE {t} {shown}", *end])
            samples.extend([str(i if shown else 0), str(shown)])
            if t <= OPEN or t > END:
                data["native.input.log"].append(
                    f"POLL {10*t} {i} {seq} {i if t > 3 else 0} {mask if i == 2 else 0} 0 OK 0")
            if t % 3 == 0 and t < LAST:
                key = next_mask if i == 2 else 0
                log.append(f"INPUTT {seq+1} {key} {t}"+(" 16385" if i == 2 else ""))
                relay.append(f"RECV {10*t+2*i-1} {i} {i} {seq+1} {key} {t} {t} OK")
                relay.append(f"COMMIT {10*t+2*i} {i} {i} {seq+1} {key} {t} {i} OK")
        data["native.input.log"].append(f"FRAME {10*t} {t}")
        data["a.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} 1 2 3 4",
                                    f"SAMPLES {t} "+" ".join(samples), *end])
        mask = next_mask
    for name, lines in data.items():
        (root/name).write_text("\n".join(lines)+"\n")


class ReunionTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        fixture(cls.folder)

    @contextmanager
    def altered(self, name, old, new):
        path = self.folder/name
        original = path.read_text()
        self.assertIn(old, original)
        try:
            path.write_text(original.replace(old, new, 1))
            yield
        finally:
            path.write_text(original)

    def rejects(self, name, old, new, why):
        with self.subTest(name=name, old=old), self.altered(name, old, new):
            with self.assertRaisesRegex(ValueError, why):
                route.audit(self.folder)

    def test_normal_and_reverse_control_order(self):
        result = route.audit(self.folder)
        self.assertEqual((result["visitor"], result["sockets"], result["actor_lease"]), (2, 4, 22))
        self.assertEqual(result["proxy"], [(322, 1), (701, 4), (791, 3)])
        self.assertEqual(result["jump"], 994)
        old = "EDGE 962 GLob_20 63 35 47 0 4 2\nEDGE 963 GLob_20 1 0 0 0 10 2"
        new = "EDGE 962 GLob_20 1 0 0 0 10 39\nEDGE 962 GLob_20 63 35 47 0 4 2"
        with self.altered("a.trace", old, new), self.altered("a.trace", "G20_RETURN 963 1 4 2", "G20_RETURN 963 1 4 39"):
            self.assertEqual(route.audit(self.folder)["control"], 39)

    def test_first_gate_and_actual_proxy(self):
        self.rejects("a.trace.ai", "CollideWithGround 1", "CollideWithGround 0", "C27")
        self.rejects("a.trace.ai", "701 66 1 eCond_Equal 0", "701 66 1 eCond_Equal 1", "#66")
        self.rejects("a.trace.ai", "791 66 1 eProc_ChangeAction", "791 66 1 eProc_KillPerso", "#66")
        self.rejects("a.trace.ai", "962 63 3 eProc_SetHitPointsMax", "962 63 3 eProc_KillPerso", "I4r3")
        self.rejects("a.trace.ai", "963 63 6 eProc_ActivateObject", "963 63 5 eProc_ActivateObject", "I2r6")
        self.rejects("a.trace", "G20_RETURN 963 1 4 2\n", "", "G20_RETURN")
        self.rejects("a.trace", "AUTO 318 SCENE 63 1\n", "", "I3")

    def test_no_other_visitor_or_restore(self):
        spawn = xyz(route.PATH[0])
        self.rejects("a.world.log", "STATE 317 "+spawn, "STATE 317 "+xyz(route.TARGET), "isolated")
        self.rejects("a.world.log", "STATE 160 "+spawn, "STATE 160 "+xyz(route.PATH[1]), "P1 moved")
        self.rejects("a.world.log", "KEYS 200 0 ", "KEYS 200 1 ", "Competing")
        self.rejects("a.world.log", "CELLS 1 "+"0 "*35, "CELLS 1 "+"0 "*34+"1048576 ", "1109")
        self.rejects("a.world.log", "LIFE 318 0", "LIFE 318 2", "party")
        with patch.object(route.host, "session", side_effect=AssertionError):
            marker = self.folder/"checkpoint.log"
            try:
                marker.write_text("ENTRY GLob_20 PLAYER\n")
                self.assertFalse(route.inspect(self.folder)["passed"])
            finally:
                marker.unlink()

    def test_delivery_and_handback(self):
        self.rejects("p4.log", "MOVIE 506 1 63 318", "MOVIE 506 1 63 319", "P4 MOVIE")
        self.rejects("p1.log", "INPUTT 31 0 90", "INPUTT 31 1 90", "P1 send")
        self.rejects("p2.log", "INPUTT 31 1 90 16385", "INPUTT 31 1 90 1", "P2 send")
        self.rejects("a.movement.log", "MOVE1 994 2 22", "MOVE1 994 2 23", "actor lease")
        self.rejects("native.input.log", "POLL 9940 2 332 2", "POLL 9940 2 332 1", "poll disagrees")
        self.rejects("a.world.log", "MOVIE 450 1 63 318", "MOVIE 450 1 63 319", "pairing")
        self.rejects("a.world.log", "SCENE 963 0", "SCENE 963 1", "pairing")
        with self.altered("p2.log", "SAMPLE 964 322", "SAMPLE 964 0"):
            self.rejects("a.world.log", "SAMPLES 964 1 322 2 322", "SAMPLES 964 1 322 0 0", "Missing P2 sample")

    def test_native_entry_can_move_a_neutral_p1(self):
        with tempfile.TemporaryDirectory() as tmp:
            fixture(Path(tmp), scripted=True)
            report = route.inspect(tmp)
            self.assertFalse(report["passed"])
            self.assertIn("#41 release", report["missing"][0])
            self.assertLess(report["p1"]["distance"], 5)
            self.assertIn("P1 not parked", report["pilot"]["blocked"])
            self.assertNotIn("visitor", report)
            self.assertEqual((report["jump"], report["sockets"]), (994, 4))

    def test_controls_require_physical_response(self):
        with self.altered("a.world.log", "STATE 1010 "+xyz(route.PATH[0])+" 1 "+xyz(position(1010)),
                          "STATE 1010 "+xyz(route.PATH[0])+" 1 "+xyz(position(994))):
            with self.assertRaisesRegex(ValueError, "jump and landing"):
                route.audit(self.folder)

    def test_stalled_without_a_grant_or_skip(self):
        f = route.host_frames(self.folder)
        pilot = route.Pilot()
        self.assertEqual(pilot.command(90, f[90]), 1)  # South, away from d3.
        self.assertEqual(pilot.command(453, f[90]), 0)
        self.assertIn("waypoint 1", pilot.stop)
        pilot = route.Pilot()
        self.assertEqual(pilot.command(90, f[END]), 0)
        self.assertIn("already owned", pilot.stop)
        pilot = route.Pilot()
        self.assertEqual(pilot.command(320, f[320]), 0)
        self.assertEqual(pilot.command(323, f[323]), 0)
        self.assertIsNone(pilot.stop)

    def test_record_sanitizes_private_launch_without_running(self):
        async def fake(work, folder, ticks):
            self.assertFalse(set(os.environ) & {"OSO_ENTRY", "OSO_TEST_LEVEL_NEXT", "R2_RUN_BOX"})
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertFalse(any(work.iterdir()))
            trace = route.host.engine_trace(dict(OSO_CAMPAIGN="1"), work, route.MAP,
                                            route.host.ROOT/"campaign/reviewed.rules", folder)
            self.assertEqual((folder/"fresh.txt").read_text().split(), [route.MAP, trace.name])

        with patch.object(route, "session", fake), patch.object(route, "profile"), \
                patch.object(route, "host_hash", return_value="b"*64), \
                patch.dict(os.environ, OSO_ENTRY="1", OSO_TEST_LEVEL_NEXT="1", R2_RUN_BOX="x"), \
                patch.object(tempfile, "tempdir", str(self.folder)):
            folder = route.record(240)
            self.assertFalse((folder/"checkpoint-state.entry").exists())


if __name__ == "__main__":
    unittest.main()
