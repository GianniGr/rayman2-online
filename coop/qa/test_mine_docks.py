"""Synthetic journals only: python -B -m unittest qa.test_mine_docks."""
from contextlib import redirect_stdout
from io import StringIO
import math
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import mine_docks as docks, test_mine_board as foot


EXIT, COUNT = 2400, 2412
ROUTE = ((23, 1200), (27, 1500), (26, 1800), (25, 2100))


def ship(p, yaw):
    a, b = round(math.cos(yaw)*32767), round(math.sin(yaw)*32767)
    return "19 14 18 2 1 1 14".split()+list(map(str, (*p, a, b, 0, -b, a, 0, 0, 60, 60)))


def fixture(folder):
    """Extend the four real-format socket transcripts through both engine clocks."""
    plan = foot.fixture(folder)
    plan.update(version=2, mission="docks", stage="control", target="Poloc_40", ticks=COUNT,
                watch=docks.WATCH, arrival_watch=docks.ARRIVAL_WATCH, target_sna=docks.mask_profiles.DIGESTS["Poloc_40"])
    game = Campaign(folder/"campaign.json", ["Mine_10", "Poloc_40"], dedicated=True)
    (folder/"before").mkdir()
    for name in ("campaign.json", "campaign.json.recovery"):
        shutil.copyfile(folder/name, folder/"before"/name)
    raw = world_snapshot("Poloc_40", EXIT, player=True, keys=(1116, 1117))
    game.advance("Poloc_40", (0, 1, 2), prepare=Progress.prepare_transfer(raw))
    for suffix in ("entry", "exit"):
        (folder/f"checkpoint-state.{suffix}").write_bytes(raw)
    files = {f.name: f.read_text().splitlines() for f in folder.glob("*.log")}
    files.update({"a.trace": (folder/"a.trace").read_text().splitlines(),
                  "a.trace.ai": (folder/"a.trace.ai").read_text().splitlines(),
                  "mine.log": [], "exit-proof.txt": ["2400 Mine_10 poloc_40 0"],
                  "transition.txt": ["2400 poloc_40"], "transition-entry.txt": ["2400 0 1 2"],
                  "host.log": ["CAMPAIGN 1 Mine_10 1", "Changing level Mine_10 -> Poloc_40",
                               "CAMPAIGN 2 Poloc_40 2401", "Session complete"],
                  "b.trace": ["VISIT 1 poloc_40", "EDGE 1 poloc_40 12 10 11 0 1 6",
                              "EDGE 3 poloc_40 12 10 11 0 6 4", "AUTO 3 SCENE 12 2401",
                              "EDGE 3 poloc_40 13 11 12 0 1 2"],
                  "b.interaction.log": [f"LEVEL {EXIT+i} {i} poloc_40" for i in range(1, COUNT-EXIT+1)],
                  "b.trace.ai": ["poloc_40 4 13 1 eProc_SetBooleanInArray -1"],
                  "skip-applied.txt": ["782 9 Mine_10 15"]})
    files["checkpoint.log"].append("ENTRY Poloc_40 PLAYER")
    trace, ai = files["a.trace"], files["a.trace.ai"]
    trace.insert(1, "EDGE 1 Mine_10 41 20 28 0 1 6")
    trace.extend(["AUTO 720 SCENE 38 9", "EDGE 721 Mine_10 44 20 33 0 1 2"])
    for a, b in ((725, 740), (750, 785), (786, 790), (791, 795), (796, 800)):
        trace.extend([f"EDGE {a} Mine_10 44 20 33 0 2 3", f"EDGE {b} Mine_10 44 20 33 0 3 2"])
    trace.extend(["EDGE 840 Mine_10 38 20 28 0 4 2", "EDGE 849 Mine_10 19 14 18 0 1 2",
                  "AUTO 850 END_SCENE 38 9", "EDGE 910 Mine_10 42 23 31 0 1 2"])
    ai.extend(["Mine_10 725 39 1 eProc_DesactivateObject -1", "Mine_10 775 44 1 eCond_PressedBut 0"])
    ai.extend(f"Mine_10 {t} 44 1 eCond_PressedBut 1" for t in (783, 788, 794, 799))
    ai.extend(["Mine_10 835 39 1 eProc_FixePositionPerso -1"]*2+
              ["Mine_10 835 39 1 eProc_ChangeOneCustomBit -1", "Mine_10 839 39 1 eProc_ActivateBut -1",
               "Mine_10 839 39 1 eProc_RelativeMovePerso -1", "Mine_10 841 38 1 eProc_SetBooleanInArray -1",
               "Mine_10 841 38 3 eProc_ActivateObject -1", "Mine_10 849 19 2 eProc_SetMainActor -1"])
    path = [(850, (-138, .36, 40)), (990, (-138, -50, 40))]
    for i, (uid, at) in enumerate(ROUTE):
        x, y, z = docks.DOCKS[uid]
        path.extend([(at, (x, y-28, z-10)), (at+12, (x, y, z-10)), (at+51, (x, y, z-10))])
        def edge(t, actor, old, new):
            ids = "14 18" if actor == 19 else "16 22"
            trace.append(f"EDGE {t} Mine_10 {actor} {ids} 0 {old} {new}")
        edge(at-45, uid, 1, 2)
        edge(at, uid, 2, 3)
        edge(at+1, 19, 2, 3)
        edge(at+12, 19, 3, 4)
        edge(at+13, uid, 3, 5)
        for n in range(5):
            edge(at+14+4*n, uid, 5, 6)
            edge(at+16+4*n, uid, 6, 5)
        edge(at+36, uid, 5, 4)
        edge(at+50, uid, 4, 7)
        edge(at+51, 19, 4, 2)
        files["mine.log"].append(f"DOCK1 Mine_10 {at+51} 19 {uid} {i} {i+1}")
    path.append((2310, (-150, 75, 38)))
    trace.extend(["EDGE 2312 Mine_10 41 20 28 0 6 4", "AUTO 2312 SCENE 41 10",
                  "EDGE 2313 Mine_10 46 21 29 0 1 2", "BOUNDARY 2400 EXIT poloc_40 0"])
    ballots = {752: 0, 755: 1, 758: 3, 761: 7, 781: 15}
    for seat in range(1, 5):
        files["accepted.log"].append(f"ACCEPT {list(ballots)[seat]-1} {list(ballots)[seat]-1} 9 {seat} {seat} {seat}")
    for name in ("session-test.world.log", *(f"p{s}.log" for s in range(1, 5))):
        files[name] = [f"SCENE {r.split()[1]} 9" if r.startswith("SCENE ") and int(r.split()[1]) >= 720
                       else r for r in files[name]]
    pilot = docks.Pilot()
    pilot.depart, pilot.inside, pilot.scene = 393, 720, (720, 9)
    mask = yaw = 0
    for t in range(750, COUNT+1):
        scene = 9 if t < 850 else 10 if 2312 <= t <= EXIT else 2401 if t >= 2403 else 0
        p = (-122, 30, 35)
        if 850 <= t <= 2311:
            (a, start), (b, stop) = next(((s, e) for s, e in zip(path, path[1:]) if t <= e[0]),
                                         (path[-2], path[-1]))
            p = tuple(round(u+(v-u)*min(1, (t-a)/(b-a)), 4) for u, v in zip(start, stop))
        f = foot.frame(t, p, mask, scene)
        if t >= 841:
            f["CELLS"][34] = str(int(f["CELLS"][34]) | 1 << 27 | (t >= EXIT) << 28 | (t >= EXIT+4) << 26)
        if t == EXIT+1:
            fields = [" ".join(f[k]) for k in ("FLAGS", "CELLS")]
            files["entry-update.log"] = ["ENTRY Poloc_40", "FLAGS 1 "+fields[0], "CELLS 1 "+" ".join(["0"]*45),
                                         "APPLIED 1", "FLAGS 2 "+fields[0], "CELLS 2 "+fields[1]]
        if 850 <= t <= 2311:
            yaw += (.01 if t < 990 else .035)*(bool(mask & 4)-bool(mask & 8))
            f["VEHICLE"] = ship(p, yaw)
            if t <= 2310 and not any(at <= t <= at+51 for _, at in ROUTE):
                ai.append(f"Mine_10 {t} 19 2 eProc_ReadAnalogJoystick -1")
                if t > 2151:
                    ai.extend([f"Mine_10 {t} 19 2 eCond_Equal 1", f"Mine_10 {t} 19 2 eProc_FixePositionPerso -1"])
            if t in (933, 960):
                ai.extend([f"Mine_10 {t} 19 2 eCond_PressedBut 1", f"Mine_10 {t} 19 2 eFunc_GenerateObject -1"])
            if any(t == at+51 for _, at in ROUTE):
                ai.extend([f"Mine_10 {t} 19 1 eProc_ChangeOneCustomBit -1",
                           f"Mine_10 {t} 19 1 eProc_ChangeMyComport -1"])
        seq = (t-1)//3+1
        sampled = 850 <= t <= 2311
        f["SAMPLES"] = ["1", str(seq)]+["0"]*6 if sampled else ["0"]*8
        command = pilot.step(t, f)
        def line(k):
            return f"{k} {t} "+" ".join(f[k])
        common = list(map(line, ("FLAGS", "CELLS", "MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS")))
        vehicle = [line("VEHICLE")] if "VEHICLE" in f else []
        pair = [line("STATE"), line("WORLD")]
        if t > 750:
            files["session-test.world.log"].extend([line("LIFE"), *common, line("OWNERS"), *vehicle,
                                                    line("SAMPLES"), *pair])
            if t <= EXIT:
                files["a.interaction.log"].append(f"LEVEL {t} {t} Mine_10")
            if sampled:
                files["native.input.log"].append(f"POLL {t} 1 {seq} 1 {mask} 0 OK 0")
            files["native.input.log"].append(f"FRAME {t} {t}")
        for s in range(1, 5):
            wire = files[f"p{s}.log"]
            if t == EXIT+1:
                wire.append("LEVEL 2401 Poloc_40 0 1 2")
            if t > 750:
                wire.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", *vehicle,
                             f"SAMPLE {t} {seq if sampled and s == 1 else 0}", *pair])
            if t in ballots:
                wire.append(f"VOTE {t} 9 15 {ballots[t]}")
            if t == list(ballots)[s]-1:
                wire.append(f"SKIP {t} 9")
            if t in (2312, 2403):
                wire.append(f"VOTE {t} {scene} 15 0")
            if t % 3 == 0 and t < COUNT:
                key = command if s == 1 else 0
                wire.append(f"INPUTT {seq+1} {key} {t}")
                files["relay.input.log"].extend([f"RECV {t} {s} {s} {seq+1} {key} {t} {t} OK",
                                                 f"COMMIT {t} {s} {s} {seq+1} {key} {t} {s} OK"])
        if t % 3 == 0:
            mask = command
    ai.extend("Mine_10 2310 42 1 "+value for value in ("eFunc_DistanceToWP -1", "eCond_Lesser 1",
              "eCond_Equal 1", "eProc_ChangeOneCustomBit -1", "eProc_KillPerso -1"))
    ai.extend("Mine_10 2400 46 1 "+value for value in
              ["eCond_Equal 0"]*7+["eCond_Equal 1", "eProc_SetBooleanInArray -1", "eProc_ChangeMap -1"])
    for name, lines in files.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")
    foot.seal(folder, plan)
    return plan


class Diagnostic(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(work.cleanup)
        cls.folder = Path(work.name)
        cls.plan = fixture(cls.folder)

    def change(self, name, old, new, *, reseal=True):
        path = self.folder/name
        raw = path.read_bytes()
        if old is None:
            path.unlink()
        else:
            self.assertIn(old, raw)
            path.write_bytes(raw.replace(old, new))
        try:
            if reseal:
                foot.seal(self.folder, self.plan)
            return docks.inspect(self.folder)
        finally:
            path.write_bytes(raw)
            foot.seal(self.folder, self.plan)

    def test_complete_replay_and_counter_visibility(self):
        with patch.object(docks.board.host, "session", side_effect=AssertionError("not offline")):
            result = docks.audit(self.folder)
        self.assertFalse(result["campaign_credit"])
        self.assertEqual([d["uid"] for d in result["legs"]], [23, 27, 26, 25, 42])
        self.assertEqual(result["handoff"], dict(exit=2400, arrival=2401, scene=2403, grant=2404))
        self.assertEqual(result["d11"][-1], (2151, 25, 3, 4))
        indirect = self.change("mine.log", None, None)
        self.assertTrue(indirect["passed"], indirect.get("error"))
        self.assertIsNone(indirect["d11"])

    def test_reject_proximity_repeats_and_bad_counters(self):
        for name, old, new in (("a.trace", b"25 16 22", b"23 16 22"),
                               ("a.trace", b"26 16 22 0 4 7", b"26 16 22 0 4 5"),
                               ("a.trace", b"2151 Mine_10 19 14 18 0 4 2", b"2151 Mine_10 19 14 18 0 4 7"),
                               ("mine.log", b"19 27 1 2", b"19 27 1 3"),
                               ("mine.log", b"19 26 2 3", b"19 27 2 3")):
            with self.subTest(old=old):
                result = self.change(name, old, new)
                self.assertFalse(result["passed"])
                self.assertEqual(result["verified"][-1], "control")

    def test_native_finish_and_durable_transfer(self):
        for name, old, new, stage in (
                ("a.trace.ai", b"42 1 eCond_Equal 1", b"42 1 eCond_Equal 0", "docks"),
                ("a.trace.ai", b"19 2 eCond_Equal 1", b"19 2 eCond_Equal 0", "docks"),
                ("a.trace.ai", b"42 1 eProc_KillPerso", b"42 1 eProc_ActivateObject", "docks"),
                ("a.trace.ai", b"46 1 eProc_ChangeMap", b"39 1 eProc_ChangeMap", "finish"),
                ("a.trace", b"SCENE 41 10", b"SCENE 41 9", "finish"),
                ("a.trace", b" EXIT ", b" TEST_EXIT ", None),
                ("exit-proof.txt", b"poloc_40", b"raycap", "outro"),
                ("checkpoint-state.entry", b"OSP2", b"OSP1", "outro"),
                ("b.trace.ai", b"4 13 1", b"4 12 1", "outro"),
                ("b.interaction.log", b"2401 1 ", b"2401 2401 ", "outro")):
            with self.subTest(old=old):
                result = self.change(name, old, new)
                self.assertFalse(result["passed"])
                if stage:
                    self.assertEqual(result["verified"][-1], stage)

    def test_bound_inputs_and_peer_level(self):
        for name, old, new in (("native.input.log", b"POLL 1090 1 364 1", b"POLL 1090 1 364 2"),
                               ("p2.log", b"INPUTT 401 0 1200", b"INPUTT 401 8 1200"),
                               ("p3.log", b"LEVEL 2401 Poloc_40", b"LEVEL 2401 Raycap"),
                               ("p4.log", b"ACTIVE 1660 15", b"ACTIVE 1660 7")):
            with self.subTest(name=name):
                result = self.change(name, old, new)
                self.assertFalse(result["passed"])
                self.assertEqual(result["verified"], [])
        self.assertIn("changed evidence", self.change("mine.log", None, None, reseal=False)["error"])

    def test_incomplete_preserves_observations(self):
        result = self.change("a.trace", b"25 16 22 0 4 7", b"25 16 22 0 4 6")
        self.assertFalse(result["passed"])
        self.assertEqual([d["uid"] for d in result["docks"]], [23, 27, 26])
        self.assertIn(25, result["closest"])
        self.assertEqual(result["trigger_kills"], [2310])


class Steering(unittest.TestCase):
    def test_interrupted_recorder_seals_partial_files_without_launch(self):
        async def interrupted(work, folder, plan):
            self.assertEqual(plan["watch"], docks.WATCH)
            self.assertIs(docks.board.Pilot, docks.Pilot)
            (work/"checkpoint-state.exit").write_bytes(b"partial")
            (work/"game.log").write_text("interrupted")
            raise RuntimeError("offline stop")

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with patch.object(docks.board, "ROOT", root), patch.object(docks.board, "EXE", docks.RULES), \
                    patch.object(docks.board, "layout"), patch.object(docks, "layout"), \
                    patch.object(docks.board, "session", interrupted), redirect_stdout(StringIO()):
                path = docks.record(750, 60)
            result = docks.inspect(path)
            self.assertFalse(result["passed"])
            self.assertIn("offline stop", result["interrupted"])
            self.assertEqual((path/"checkpoint-state.exit").read_bytes(), b"partial")
            self.assertEqual((path/"game.log").read_text(), "interrupted")

    def test_budget_ends_at_boarding(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            plan = foot.fixture(folder)
            plan.update(version=2, mission="docks", stage="control", target="Poloc_40", watch=docks.WATCH,
                        arrival_watch=docks.ARRIVAL_WATCH, target_sna=docks.mask_profiles.DIGESTS["Poloc_40"])
            foot.seal(folder, plan)
            result = docks.inspect(folder)
            self.assertEqual(result["verified"], ["inputs", "approach", "arrival"])
            self.assertEqual(result["arrival"], 720)
            self.assertFalse(result["passed"])

    def test_local_basis_pitch_and_automatic_hold(self):
        v = ship((0, 0, 40), 0)
        self.assertEqual(docks.steer(v, (100, 0, 40)), 4)
        self.assertEqual(docks.steer(v, (-100, 0, 40)), 8)
        self.assertEqual(docks.steer(v, (0, -100, 50)), 2)
        self.assertEqual(docks.steer(v, (0, -100, 10)), 1)
        pilot = docks.Pilot()
        pilot.pulse, pilot.scene, pilot.installed = 10, (1, 9), 2
        p = docks.berth(23)
        f = dict(foot.frame(150, p), VEHICLE=ship(p, 0), SAMPLE=["34"])
        for t in range(150, 200):
            self.assertEqual(pilot.step(t, f), 0)
        self.assertEqual(pilot.dwells, {23: 168})
        f["VEHICLE"] = ship((45, -320, 20), 0)
        self.assertTrue(pilot.step(200, f) & 15)
        f["SCENE"] = ["10"]
        self.assertEqual(pilot.step(201, f), 0)


if __name__ == "__main__":
    unittest.main()
