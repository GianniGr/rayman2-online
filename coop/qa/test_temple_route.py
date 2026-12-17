"""Offline only: python -B -m unittest qa.test_temple_route."""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net.test_progress import world_snapshot
from qa import temple_route as route


OWNERS = "21 22 23 24"
LAST = 866
OFFSET = 10
SAVE = 639
ANCHOR = "368.935 -276.584 -475.056"


def position(t):
    # Independent reference track. The boss places P1 at WP7 on tick
    # 600; the actual checkpoint receipt belongs to P2, after settling.
    stops = [(0, route.START), (81, route.START), (115, route.DOORS[20]),
             (221, (0, -290, -75)), (252, (-12, -351, -103)),
             (287, (-67, -389, -125)), (324, (-157, -384, -142)),
             (369, (-251, -355, -171)), (390, (-273, -305, -190)),
             (418, (-219, -266, -203)), (457, (-132, -258, -242)),
             (515, (14, -269, -300)), (551, (128, -269, -346)),
             (580, route.DOORS[21]), (615, route.DOORS[22]), (639, route.MARKER)]
    for (a, start), (b, end) in zip(stops, stops[1:]):
        if t <= b:
            return tuple(x+(y-x)*(t-a)/(b-a) for x, y in zip(start, end))
    return route.MARKER


def fixture():
    plan = dict(mode="direct", level="Water_20", players=4, ticks=LAST, axis=16385,
                watch=route.WATCH, host="a"*64, sna=route.SHA)
    cp = f"CP2 Water_20 {SAVE} "+" ".join([ANCHOR]*4)
    files = {"route.json": [json.dumps(plan)], "checkpoint.txt": [cp],
             "checkpoint.log": ["CAPTURE "+cp+" OVERLAP"], "a.trace": ["VISIT 1 Water_20"],
             "a.trace.ai": [], "a.interaction.log": [], "a.movement.log": [], "a.heading.log": [],
             "a.life.log": [], "session-test.world.log": [], "native.input.log": [], "relay.input.log": []}
    for seat in route.SEATS:
        files[f"p{seat}.log"] = [f"ID {seat}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                                 "ROSTER 15", "GENERATIONS "+OWNERS, "LEVEL 1 Water_20"]
        files["relay.input.log"].append(f"RECV 1 {seat} {20+seat} 1 0 0 0 STALE")
    for tick, edge in [(2, "13 2 12 0 1 3"), (14, "1 0 0 1 1 4"), (600, "23 13 16 0 1 6"),
                       (605, "23 13 16 0 6 7"), (615, "23 13 16 0 7 8"), (700, "1 0 0 0 10 2"),
                       (700, "1 0 0 1 14 4"), (842, "23 13 16 0 8 3")]:
        files["a.trace"].append(f"EDGE {tick+OFFSET} Water_20 {edge}")
    files["a.trace"].append("TEMPLE 852 BEGIN 1158 15")
    for tick, actor in [(81, 20), (551, 21), (594, 22)]:
        for node in ("eFunc_DistanceToPerso -1", "eCond_Lesser 1"):
            files["a.trace.ai"].append(f"Water_20 {tick+OFFSET} {actor} 1 {node}")
    files["a.trace.ai"].extend(["Water_20 610 23 1 eProc_FixePositionPerso -1",
                                "Water_20 611 30 1 eCond_CollidePersoZDDNoWithPerso 1",
                                "Water_20 710 23 1 eProc_ChangeComport -1",
                                "Water_20 710 23 1 eProc_ChangeComportReflex -1"])
    pilots = [route.Pilot(s) for s in route.SEATS]
    keys = [0]*4
    prev = None
    for t in range(1, LAST+1):
        files["a.interaction.log"].append(f"LEVEL {t} {t+OFFSET} Water_20")
        # All riders traverse the final door before the primary placement.
        xyz = [" ".join(f"{n:.5f}" for n in position(t+20))]*4
        if t >= 600:
            xyz[0] = "368.69 -276.45 -474.90"
        common = [f"CELLS {t} "+" ".join(str(0 if i == 27 else 2**31) for i in range(45)),
                  f"MAXHP {t} 30 30", f"SCENE {t} 0", f"EGATE {t} 0",
                  f"EXTRA {t} 12 {xyz[2]} 12 30 {xyz[3]} 12 30",
                  f"KEYS {t} "+" ".join(map(str, keys))+" 1 2 3 4 0 0 0 0"]
        actors = ["20,porte_eau,MIC_Porto,14,3,3,0,-80,-19"]
        if t >= 590:
            flags = 6 if t >= 600 else 2
            actors.extend([f"23,garde_tfeu,STN_ouodeugwod,{flags},3,3,487,-277,-438",
                           "38,ice,STN_Aglagla,6,3,3,516,-277,-411",
                           "30,GenCheckpoint,CHR_CheckP,14,0,0,368.935,-276.584,-475.056"])
        pair = [f"STATE {t} {xyz[0]} 1 {xyz[1]}", f"WORLD {t} 12 12 {len(actors)} 0 "+" ".join(actors)]
        frame = {line.split()[0]: line.split()[2:] for line in common+pair}
        frame["LIFE"] = ["0"]*5
        seq = (t-1)//3+1
        samples = []
        for seat in route.SEATS:
            i = seat-1
            key = keys[i]
            applied = seq if t > 3 else 0
            samples.extend([20+seat, applied] if applied else [0, 0])
            if applied:
                files["native.input.log"].append(f"POLL {t} {seat} {seq} {20+seat} {key} 0 OK 0")
            files["a.life.log"].append(f"WATER1 {t} {seat} 0 0 0 1 1 1 1")
            if seat > 1 and prev:
                files["a.movement.log"].append(
                    f"MOVE1 {t} {seat} {100+seat} Water_20 {key} 29439 {key} 767 1 0 {prev[i]}")
            if key:
                files["a.heading.log"].append(
                    f"HEADING1 {t} {seat} {100+seat} Water_20 {key} {20+seat} {seq} 16385 0 1")
            lines = files[f"p{seat}.log"]
            lines.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", f"SAMPLE {t} {applied}", *pair])
            if t % 3 == 0 and t < LAST:
                keys[i] = pilots[i].command(t, frame)
                lines.append(f"INPUTT {seq+1} {keys[i]} {t} 16385")
                files["relay.input.log"].extend([
                    f"RECV {t} {seat} {20+seat} {seq+1} {keys[i]} {t} {t} OK",
                    f"COMMIT {t} {seat} {20+seat} {seq+1} {keys[i]} {t} {20+seat} OK"])
        files["session-test.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} {OWNERS}",
                                               f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
        files["native.input.log"].append(f"FRAME {t} {t}")
        if t == SAVE:
            files["a.life.log"].append(f"MARKER_SAVE Water_20 {t} 30 2 15 0 {ANCHOR} {ANCHOR}")
        prev = xyz
    return {name: "\n".join(lines)+"\n" for name, lines in files.items()}


class TempleTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = fixture()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        for name, content in self.files.items():
            (self.folder/name).write_text(content, encoding="ascii")
        (self.folder/"checkpoint-state.bin").write_bytes(world_snapshot("Water_20", SAVE))

    def reject(self, name, before, after, error):
        self.assertIn(before, self.files[name])
        path = self.folder/name
        path.write_text(self.files[name].replace(before, after, 1))
        try:
            with self.assertRaisesRegex(ValueError, error):
                route.audit(self.folder)
        finally:
            path.write_text(self.files[name])

    def test_native_intro_and_distinct_overlap_owner(self):
        report = route.audit(self.folder)
        self.assertEqual(report["intro"], dict(start=600, complete=842, hero_return=[700]))
        self.assertEqual(report["marker_zone"], [601])
        self.assertEqual(report["temple_events"], [(842, "BEGIN", 15)])
        self.assertEqual(report["checkpoint"]["owner"], 22)
        self.assertEqual(report["actor_leases"][1], 101)
        self.assertEqual([s["first"]["state"] for s in report["actors"][23]],
                         ["absent", "inactive", "active"])
        self.assertEqual(report["placements"][0]["p1_to_wp7"], 0)
        self.assertEqual(report["world_keys"][1158], [(1, False)])

    def test_no_credit_for_hint_only_stale_placement_or_wrong_hero(self):
        self.reject("a.trace", "23 13 16 0 8 3", "13 2 12 0 2 5", "guardian")
        self.reject("a.trace.ai", "610 23", "611 23", "placement")
        self.reject("a.trace", "1 0 0 1 14 4", "1 0 0 1 14 5", "return")
        self.reject("a.trace", "23 13 16 0 1 6", "23 13 15 0 1 6", "Wrong actor")
        self.reject("a.trace", "852 BEGIN 1158 15", "852 BEGIN 1158 7", "observer")
        self.reject("a.interaction.log", "LEVEL 500 510", "LEVEL 500 509", "clock")

    def test_missing_and_precleared_are_not_clear(self):
        row = next(l for l in self.files["session-test.world.log"].splitlines() if l.startswith("CELLS 1 "))
        bad = row.split()
        bad[38] = str(2**31 + 32)
        for replacement in ("", " ".join(bad)+"\n"):
            self.reject("session-test.world.log", row+"\n", replacement, "1158")
        (self.folder/"checkpoint-state.bin").write_bytes(world_snapshot("Water_20", SAVE, keys=(1158,)))
        with self.assertRaisesRegex(ValueError, "saved World"):
            route.audit(self.folder)

    def test_owned_inputs_and_contacts(self):
        self.reject("p4.log", "ACTIVE 410 15", "ACTIVE 410 7", "ACTIVE")
        self.reject("p3.log", "INPUTT 2 0 3 16385", "INPUTT 2 1 3 16385", "command")
        self.reject("native.input.log", "POLL 301 2 101 22", "POLL 301 2 101 21", "unpolled")
        self.reject("relay.input.log", "COMMIT 300 2 22", "COMMIT 300 2 21", "lease")
        self.reject("a.heading.log", "HEADING1 100 1 101", "HEADING1 100 1 102", "lease")
        self.reject("a.movement.log", "MOVE1 150 3 103", "MOVE1 150 3 999", "lease")
        self.reject("a.life.log", "WATER1 100 4 0 0 0 1 1 1 1\n", "", "contact")

    def test_checkpoint_proximity_is_not_a_receipt(self):
        self.reject("a.life.log", f"MARKER_SAVE Water_20 {SAVE} 30 2 15 0 {ANCHOR} {ANCHOR}\n", "", "owned marker")
        self.reject("a.life.log", f"{SAVE} 30 2 15", f"{SAVE} 31 2 15", "identity")
        self.reject("a.life.log", "WATER1 638 2 0 0 0 1 1", "WATER1 638 2 0 0 0 0 0", "movement")
        self.reject("checkpoint.log", "OVERLAP", "TEST", "forced")
        (self.folder/"checkpoint.txt").unlink()
        report = route.inspect(self.folder)
        self.assertFalse(report["passed"])
        self.assertEqual(report["intro"]["complete"], 842)

    def test_inactive_or_absent_body_cannot_prove_intro_even_with_all_peers(self):
        body = "23,garde_tfeu,STN_ouodeugwod,6,3,3"
        for replacement in ("23,garde_tfeu,STN_ouodeugwod,3,3,3", "24,garde_tfeu,STN_ouodeugwod,6,3,3"):
            for name in ("session-test.world.log", "p1.log", "p2.log", "p3.log", "p4.log"):
                (self.folder/name).write_text(self.files[name].replace(body, replacement, 1))
            report = route.inspect(self.folder)
            self.assertTrue(report["peer_agreement"] and report["slide"])
            self.assertIn("guardian at 600", report["errors"][0])
            self.assertFalse(report["passed"])

    def test_pilot_heading_release_and_gap(self):
        pilot = route.Pilot(1)
        frame = dict(STATE=[*route.START, 1, *route.START], EXTRA=[12, *route.START, 10, 30, *route.START, 10, 30],
                     MAXHP=[30, 30], WORLD=[10, 10], SCENE=["0"], EGATE=["0"], LIFE=["0"]*5)
        self.assertEqual(pilot.command(57, frame), 0)
        self.assertEqual(pilot.command(60, frame), 1)
        frame["STATE"][:3] = (-.5, -210, -51)
        self.assertEqual(pilot.command(300, frame), 17)
        self.assertEqual(pilot.command(315, frame), 1)
        frame["SCENE"] = ["5"]
        self.assertEqual(pilot.command(318, frame), 0)
        frame["SCENE"] = ["0"]
        frame["STATE"][:3] = route.WP7
        self.assertEqual(pilot.command(600, frame), 0)

    def test_private_entry_and_preservation_without_launch(self):
        async def fake(work, folder, ticks):
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertEqual(os.environ["OSO_WATER_TRACE"], "1")
            self.assertEqual(os.environ["OSO_INPUT_AUDIT"], str(folder))
            self.assertFalse({"OSO_TEST_LEVEL_NEXT", "OSO_ENTRY", "R2_RUN_BOX", "R2_REGRESS_OUT"} & os.environ.keys())
            (work/"checkpoint.txt").write_text("diagnostic")
            (work/"checkpoint-state.bin").write_bytes(b"opaque")

        with patch.object(route, "ROOT", self.folder), patch.object(route, "host_hash", return_value="b"*64), \
                patch.object(route, "layout", return_value={}), patch.object(route, "session", fake), \
                patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="1", OSO_ENTRY="1", R2_RUN_BOX="x", R2_REGRESS_OUT="x"):
            folder = route.record(900)
        self.assertEqual((folder/"checkpoint-state.bin").read_bytes(), b"opaque")
        self.assertEqual((folder/"checkpoint.txt").read_text(), "diagnostic")
        self.assertEqual(json.loads((folder/"route.json").read_text())["mode"], "direct")
        self.assertFalse(list(folder.glob("campaign*")))


if __name__ == "__main__":
    unittest.main()
