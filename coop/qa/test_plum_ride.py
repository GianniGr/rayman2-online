"""Offline only: python -B -m unittest qa.test_plum_ride"""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import plum_ride as plum


END = 327
OWNERS = "21 22 23 24"
OFFSET = 10


def track(t, toss, arm):
    """Approximate the archived neutral roll/catch, then synthetic flight and bounce."""
    x, y = -279.26, -277.78
    p = (x, y, max(42.02, 55.06-(t-1)*.2))
    if t < 167:
        ratio = (t-1)/165
        q = tuple(a+(b-a)*ratio for a, b in zip(plum.ROLL, (-280.24, -278.55, 45.26)))
    elif t < 213:
        q = x+.23, y, 43.58
    else:
        age = t-213
        y += (.15 if toss == "forward" else 0)*age
        y += {"downhill": .1, "reverse": -.1}.get(arm, 0)*max(0, t-289)
        q = (x, y, 43.58+.21*age-.004*age**2 if t < 264 else 44+.08*(t-264))
        p = (x, y, q[2]+.9 if t >= 264 else 42.02+max(0, min(t-219, 279-t))*.18)
    return p, q


def xyz(p):
    return " ".join(f"{n:.5f}" for n in p)


def fixture(folder, arm="downhill", toss="forward"):
    """Four complete journals with an offset between native EDGE and wire ticks."""
    folder.mkdir()
    files = {"a.trace": ["VISIT 1 Plum_10"], "a.trace.ai": [], "a.interaction.log": [],
             "a.movement.log": [], "a.heading.log": [], "a.life.log": [], "support.log": [],
             "session-test.world.log": [], "native.input.log": [], "relay.input.log": []}
    for t, uid, family, model, old, new, r1, r2 in (
            (1, 119, 14, 15, 1, 10, 1, 5), (69, 1, 0, 0, 41, 2, 1, 4),
            (166, 1, 0, 0, 2, 29, 4, 13), (167, 119, 14, 15, 10, 3, 5, 3),
            (213, 119, 14, 15, 3, 10, 3, 5), (214, 1, 0, 0, 29, 2, 13, 4)):
        base = f"EDGE {t+OFFSET} Plum_10 {uid} {family} {model}"
        files["a.trace"].extend([f"{base} 0 {old} {new}", f"{base} 1 {r1} {r2}"])
    files["a.trace.ai"].append("Plum_10 209 1 1 eCond_JustPressedBut 1")
    bots = [plum.Pilot(s, arm=arm, toss=toss, ticks=END) for s in plum.SEATS]
    for s in plum.SEATS:
        files[f"p{s}.log"] = [f"ID {s}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                              "ROSTER 15", "GENERATIONS "+OWNERS, "LEVEL 1 Plum_10"]
        files["relay.input.log"].append(f"RECV 1 {s} {20+s} 1 0 0 0 STALE")
    keys = [0]*4
    guest = "-279.26 -277.78 42.02"
    for t in range(1, END+1):
        p, q = track(t, toss, arm)
        files["a.interaction.log"].append(f"LEVEL {t} {t+OFFSET} Plum_10")
        clip = 134 if 166 <= t < 189 else 89 if 189 <= t < 199 else 0
        yaw = 1 if arm == "downhill" and t >= 285 else 32769
        shared = [f"CELLS {t} "+" ".join(["0"]*45), f"MAXHP {t} 30 30", f"SCENE {t} 0", f"EGATE {t} 0",
                  f"EXTRA {t} 12 {guest} 12 30 {guest} 12 30",
                  f"KEYS {t} "+" ".join(map(str, keys))+f" {yaw} 1 1 1 {clip<<16} 0 0 0"]
        pair = [f"STATE {t} {xyz(p)} 1 {guest}"]
        if not 167 <= t < 213:
            pair.append(f"PLATFORM {t} 1 119,32767,0,0,0,32767,0,R{int(t >= 264)}")
        if t >= 264:
            files["support.log"].append(f"SUPPORT {t+OFFSET} 0 119 1 0 3")
            files["a.trace.ai"].append(f"Plum_10 {t+OFFSET} 119 1 eCond_HierIsSonOfActor 1")
            if keys[0] & 32:
                files["a.trace.ai"].extend([f"Plum_10 {t+OFFSET} 119 1 eCond_CollideWithGround 0",
                                            f"Plum_10 {t+OFFSET} 119 1 eProc_ProposeAbsoluteSpeedXY -1"])
        pair.append(f"WORLD {t} 12 12 1 0 119,prune,BNT_ThePrune,46,0,0,"+xyz(q).replace(" ", ","))
        frame = {line.split()[0]: line.split()[2:] for line in shared+pair}
        frame["LIFE"] = ["0"]*5
        samples = []
        seq = (t-1)//3+1
        for s in plum.SEATS:
            k = keys[s-1]
            applied = seq if t > 3 else 0
            samples.extend([20+s, applied] if applied else [0, 0])
            if applied:
                files["native.input.log"].append(f"POLL {t} {s} {seq} {20+s} {k} 0 OK 0")
            ground = int(s > 1 or t <= 219 or t >= 264)
            files["a.life.log"].append(f"WATER1 {t} {s} 0 0 0 {ground} {ground} 1 1")
            if s > 1:
                files["a.movement.log"].append(f"MOVE1 {t} {s} {100+s} Plum_10 {k} 29439 {k} 767 1 0 {guest}")
            if k & 15:
                files["a.heading.log"].append(f"HEADING1 {t} {s} {100+s} Plum_10 {k} {20+s} {seq} 49153 0 -1")
            log = files[f"p{s}.log"]
            log.extend([f"LIFE {t} 0 0", *shared, f"ACTIVE {t} 15", f"SAMPLE {t} {applied}", *pair])
            if t % 3 == 0 and t < END:
                key = keys[s-1] = bots[s-1].command(t, frame)
                log.append(f"INPUTT {seq+1} {key} {t} 49153")
                files["relay.input.log"].extend([f"RECV {t} {s} {20+s} {seq+1} {key} {t} {t} OK",
                                                f"COMMIT {t} {s} {20+s} {seq+1} {key} {t} {20+s} OK"])
        files["session-test.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *shared, f"OWNERS {t} {OWNERS}",
                                               f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
        files["native.input.log"].append(f"FRAME {t} {t}")
    for name, lines in files.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")


class PlumTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.folder = self.root/"downhill"

    def journal(self, steer="downhill", toss="forward"):
        plan = dict(plum.settings(END, toss, steer, 0), host="a"*64)
        (self.root/"route.json").write_text(json.dumps(plan))
        (self.root/plum.MARKER).write_text("Private Plum_10 spawn diagnostic. No campaign credit.\n")
        for arm in plum.arms(plan):
            fixture(self.root/arm, arm, toss)

    def reject(self, name, old, new, error):
        path = self.folder/name
        text = path.read_text()
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1))
        try:
            with self.assertRaisesRegex(ValueError, error):
                plum.audit(self.root)
        finally:
            path.write_text(text)

    def test_comparison_separates_controls_from_motion(self):
        self.journal("all")
        report = plum.audit(self.root)
        trials = report["trials"]
        for arm, trial in trials.items():
            self.assertTrue(trial["peer_agreement"])
            self.assertEqual(trial["catch"], dict(hero=166, fruit=167))
            self.assertEqual(trial["toss_input"]["press"], 199)
            self.assertEqual(trial["departure"]["tick"], 213)
            self.assertEqual(trial["landing"]["tick"], 264)
            self.assertEqual(trial["steering"]["driver"], plum.ARMS[arm][0])
        self.assertEqual(trials["downhill"]["steering"]["facing"], 270)
        self.assertTrue(trials["downhill"]["steering"]["xy_proposal"])
        self.assertIsNone(trials["neutral"]["steering"]["pulse"])
        self.assertIn((289, [0, 34, 0, 0]), trials["p2"]["keys"])
        self.assertEqual([report["versus_idle"][arm]["delta_xy"] for arm in ("downhill", "reverse", "p2")],
                         [[0, .1], [0, -.1], [0, 0]])

    def test_vertical_toss_releases_before_second_jump(self):
        self.journal(toss="vertical")
        trial = plum.audit(self.root)["trials"]["downhill"]
        self.assertIn((199, [17, 0, 0, 0]), trial["keys"])
        self.assertIn((205, [0, 0, 0, 0]), trial["keys"])
        self.assertEqual(trial["jump"], 220)
        self.assertEqual(trial["support"][1]["ticks"], [[264, END]])
        self.assertEqual(trial["departure"]["delta9"][:2], [0, 0])

    def test_reject_foreign_inputs_and_stale_peer(self):
        self.journal()
        self.reject("p4.log", "SAMPLE 299 100", "SAMPLE 299 99", "P4 divergent SAMPLE")
        self.reject("p2.log", "INPUTT 67 0 198", "INPUTT 67 32 198", "P2 wrong command")
        self.reject("native.input.log", "POLL 199 1 67 21", "POLL 199 1 67 22", "unpolled")
        self.reject("relay.input.log", "COMMIT 198 1 21", "COMMIT 198 1 22", "lease")
        self.reject("a.heading.log", "49153 0 -1", "16385 0 1", "axis")
        self.reject("a.movement.log", "MOVE1 230 4 104", "MOVE1 230 4 105", "lease")
        self.reject("p3.log", "PLATFORM 271 1 119", "PLATFORM 271 1 118", "divergent PLATFORM")
        self.reject("session-test.world.log", "WORLD 275 12 12 1 0", "WORLD 275 12 12 1 1", "partial WORLD")

    def test_catch_release_and_partial_progress_are_independent(self):
        self.journal()
        self.reject("a.trace", "1 0 0 1 4 13", "1 0 0 1 4 12", "catch")
        self.reject("a.trace", "119 14 15 0 10 3", "119 14 15 0 5 3", "catch")
        self.reject("a.trace", "119 14 15 0 3 10", "119 14 15 0 4 10", "native #119 release")
        self.reject("a.trace", "119 14 15 1 3 5", "119 14 15 1 3 2", "native #119 release")
        self.reject("a.trace", "119 14 15", "119 14 16", "Wrong native")
        self.reject("a.trace", "EDGE 177", "BOUNDARY 177", "interrupted")
        for path in [self.folder/"session-test.world.log", *self.folder.glob("p?.log")]:
            path.write_text(path.read_text().replace(",R1\n", ",R2\n"))
        trial = plum.inspect(self.root)["trials"]["downhill"]
        self.assertFalse(trial["passed"])
        self.assertIn("landing", trial["errors"][0])
        self.assertIn("departure", trial)
        self.assertNotIn("steering", trial)

    def test_rider_bits_without_native_airtime_or_hierarchy(self):
        self.journal()
        life = self.folder/"a.life.log"
        ai = self.folder/"a.trace.ai"
        original = life.read_text()
        life.write_text(original.replace("1 0 0 0 0 0 1 1\n", "1 0 0 0 1 1 1 1\n"))
        with self.assertRaisesRegex(ValueError, "landing"):
            plum.audit(self.root)
        life.write_text(original)
        ai.write_text(ai.read_text().replace("eCond_HierIsSonOfActor 1", "eCond_HierIsSonOfActor 0"))
        with self.assertRaisesRegex(ValueError, "hierarchy"):
            plum.audit(self.root)

    def test_single_tick_dismount_between_commands_breaks_support(self):
        self.journal()
        for path in [self.folder/"session-test.world.log", *self.folder.glob("p?.log")]:
            tag = "PLATFORM 293 1 119,32767,0,0,0,32767,0,R1"
            path.write_text(path.read_text().replace(tag, tag[:-1]+"0"))
        with self.assertRaisesRegex(ValueError, "Lost P1 support"):
            plum.audit(self.root)

    def test_no_blind_timer_or_chase_while_held(self):
        bot = plum.Pilot(1, delay=12)
        f = dict(STATE=[0, 0, 42, 1, 0, 0, 42], EXTRA=[12, 0, 0, 42, 12, 30, 0, 0, 42, 12, 30],
                 SCENE=["0"], EGATE=["0"], LIFE=["0"]*5, MAXHP=[30, 30], KEYS=[0]*12,
                 WORLD=["12", "12", "1", "0", "119,prune,BNT_ThePrune,46,0,0,.2,0,43.58"])
        f["KEYS"][8] = 89 << 16
        self.assertEqual(bot.command(300, f), 0)
        f["KEYS"][8] = 134 << 16
        self.assertEqual(bot.command(303, f), 0)
        f["KEYS"][8] = 89 << 16
        self.assertEqual([bot.command(t, f) for t in (330, 339, 342, 345, 390)], [1, 33, 33, 0, 0])
        f["PLATFORM"] = ["1", "119,32767,0,0,0,32767,0,R0"]
        f["WORLD"][4] = "119,prune,BNT_ThePrune,46,0,0,0,4,43.58"
        self.assertEqual(bot.command(393, f), 1)
        self.assertEqual(bot.command(405, f), 17)
        f["EGATE"] = ["1"]
        self.assertEqual(bot.command(408, f), 0)

    def test_record_isolated_and_preserves_partial_failure_offline(self):
        async def fake(work, folder, ticks, pilot_type):
            self.assertEqual((plum.transport.MAP, plum.transport.AXIS), ("Plum_10", 49153))
            self.assertEqual(pilot_type(1).arm, "downhill")
            self.assertFalse(list(work.iterdir()))
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertFalse({"OSO_ENTRY", "OSO_TEST_LEVEL_NEXT", "OSO_TEST_CHECKPOINT",
                              "R2_REGRESS_INPUT"} & os.environ.keys())
            (work/"world.txt").write_text("partial")
            (work/"game.log").write_text("interrupted")
            raise RuntimeError("offline stop")

        with patch.object(plum, "ROOT", self.root), patch.object(plum, "layout"), \
                patch.object(plum, "host_hash", return_value="b"*64), \
                patch.object(plum.transport, "session", fake), \
                patch.dict(os.environ, OSO_ENTRY="bad", OSO_TEST_LEVEL_NEXT="1",
                           OSO_TEST_CHECKPOINT="4", R2_REGRESS_INPUT="1"):
            with self.assertRaisesRegex(RuntimeError, "offline stop"):
                plum.record()
        folder, = (self.root/"buildlogs/evidence").glob("diagnostic-plum-ride-*")
        self.assertTrue((folder/plum.MARKER).exists())
        self.assertEqual((folder/"downhill/game.log").read_text(), "interrupted")
        self.assertEqual((folder/"downhill/partial.world.log").read_text(), "partial")
        self.assertEqual(plum.transport.MAP, "Water_20")


if __name__ == "__main__":
    unittest.main()
