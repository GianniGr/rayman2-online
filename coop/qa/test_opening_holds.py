"""python -B -m unittest qa.test_opening_holds"""
import json
from pathlib import Path
import tempfile
import unittest

from qa.opening_holds import audit, inspect_map


# Recorded edge shapes, independent of the diagnostic's allowlist.
TRACES = {
    "Jail_10": """VISIT 1 Jail_10
EDGE 1 Jail_10 15 12 14 0 1 6
EDGE 1 Jail_10 1 0 0 1 1 14
EDGE 3 Jail_10 15 12 14 0 6 4
AUTO 3 SCENE 15 91
""",
    "End_10": """VISIT 1 end_10
EDGE 1 end_10 12 10 11 0 1 5
APPLIED 1 SCENE_TO_EXIT 1 91
EDGE 1 end_10 1 0 0 1 1 14
EDGE 2 end_10 12 10 11 0 5 4
""",
    "Staff_10": """VISIT 1 staff_10
EDGE 1 staff_10 1 0 0 1 1 14
EDGE 1 staff_10 17 12 16 0 1 6
EDGE 2 staff_10 17 12 16 0 6 4
AUTO 2 SCENE 17 91
""",
    "Raycap": """VISIT 1 Raycap
EDGE 1 Raycap 12 10 11 0 1 2
EDGE 2 Raycap 12 10 11 0 2 3
EDGE 52 Raycap 12 10 11 0 3 4
""",
}
CONTROLLERS = {
    "Jail_10": (3, "15,Gen_Cinematique,OLD_THX"),
    "End_10": (1, "12,Gen_Cinematique,THX_Spielberg"),
    "Staff_10": (2, "17,Gen_Cinematique,OLD_THX"),
    "Raycap": (0, "12,Gen_NIK,NIK_Gen_Raycap"),
}
TICKS = 601


def frame(name, t):
    start, controller = CONTROLLERS[name]
    return (f"LIFE {t} 0 0 0 0 0\n"
            f"EXTRA {t} 12 1 2 3 12 30 1 2 3 12 30\n"
            f"SCENE {t} {91 if start and t >= start else 0}\n"
            f"MAXHP {t} 30 30\n"
            f"OWNERS {t} 1 2 3 4\n"
            f"KEYS {t} 0 0 0 0 1 1 1 1 6881281 6881281 6881281 6881281\n"
            f"EGATE {t} 0\n"
            f"STATE {t} 1 2 3 1 1 2 3\n"
            f"WORLD {t} 12 12 1 0 {controller},78,0,0,1,2,3\n")


def summary(name):
    start = CONTROLLERS[name][0]
    return dict(agreed_ticks=TICKS, owned_ticks=TICKS, neutral_ticks=TICKS,
                generations=[1, 2, 3, 4], scenes=int(bool(start)),
                scene_ticks=TICKS-start+1 if start else 0, gate_ticks=0,
                status="idle_observed", reason=None, releases=[], end_neutral=0,
                seats=[dict(seat=i, trials=0, echoes=0, moved=False, deaths=0, dead_ticks=0,
                            ownership_lost_ticks=0, start_z=3., min_z=3., last_z=3., last_hp=12)
                       for i in range(1, 5)])


class OpeningHolds(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.batch = dict(scope="Neutral four-peer opening diagnostic only; no movement or campaign credit.",
                          idle=True, host_sha256="b"*64, ticks=TICKS, requested=list(TRACES),
                          results={name: summary(name) for name in TRACES})

    def write(self, name):
        folder = self.root/name
        folder.mkdir(exist_ok=True)
        (folder/"opening.trace").write_text(TRACES[name], encoding="ascii")
        # Native host logs extend past the last agreed tick during disconnect.
        text = "".join(frame(name, t) for t in range(1, TICKS+1))
        (folder/"session.world.log").write_text(text + f"LIFE {TICKS+1} 14 0 10 10 10\n", encoding="ascii")

    def case(self, name):
        return inspect_map(self.root, name, self.batch["results"][name], TICKS)

    def save(self):
        path = self.root/"result.json"
        path.write_text(json.dumps(self.batch), encoding="utf-8")
        return path

    def test_complete_batch_and_short_or_non_idle(self):
        for name in TRACES:
            self.write(name)
        result = audit(self.save())
        self.assertEqual(result["status"], "passed", result)
        self.assertEqual(result["maps"]["Raycap"]["scene_token"], 0)
        self.assertEqual(result["maps"]["End_10"]["world_ticks"], TICKS)
        self.batch["idle"] = False
        self.assertIn("mode", audit(self.save())["problems"])
        self.batch.update(idle=True, ticks=599)
        self.assertEqual(audit(self.save())["status"], "failed")

    def test_missing_is_not_a_fall_or_success(self):
        self.assertEqual(audit(self.root)["status"], "missing")
        self.write("End_10")
        result = audit(self.save())
        self.assertEqual(result["status"], "missing")
        self.assertEqual(result["maps"]["Staff_10"]["missing"], ["*.trace", "*.world.log"])
        self.assertFalse(result["problems"])
        (self.root/"End_10"/"other.trace").write_text("", encoding="ascii")
        self.assertEqual(self.case("End_10")["status"], "failed")

    def test_peer_disagreement_and_ownership_loss(self):
        name = "End_10"
        self.write(name)
        data = self.batch["results"][name]
        data.update(agreed_ticks=600, neutral_ticks=600, owned_ticks=600,
                    generations=[1, 2, 2, 4], divergence={"ticks": [601, 601, 601, 602]})
        data["seats"][2]["ownership_lost_ticks"] = 1
        issues = self.case(name)["problems"]
        for key in ("agreed_ticks", "owned_ticks", "neutral_ticks", "generations", "divergence",
                    "P3.ownership_lost_ticks"):
            self.assertIn(key, issues)

    def test_real_controller_order_and_event(self):
        for name, old, new in [
                ("Jail_10", "15 12 14 0 6 4", "15 12 16 0 6 4"),
                ("Staff_10", "AUTO 2 SCENE 17 91", "AUTO 2 SCENE 17 0"),
                ("Staff_10", "AUTO 2 SCENE 17 91", "AUTO 2 SCENE 15 91"),
                ("End_10", "SCENE_TO_EXIT 1", "SCENE_TO_EXIT 2"),
                ("End_10", "1 0 0 1 1 14", "1 0 0 1 1 4"),
                ("Raycap", "EDGE 52", "EDGE 51"),
                ("Raycap", "0 3 4", "0 3 4\nAUTO 52 SCENE 12 91"),
                ("Jail_10", "AUTO 3 SCENE 15 91", "AUTO 3 SCENE 15 91\nEDGE 600 Jail_10 15 12 14 0 4 2")]:
            with self.subTest(name=name, change=new):
                folder = self.root/name
                folder.mkdir(exist_ok=True)
                (folder/"opening.trace").write_text(TRACES[name].replace(old, new), encoding="ascii")
                self.assertIn("*.trace", self.case(name)["problems"])

    def test_neutral_raw_frames_must_stay_complete_and_paired(self):
        name = "Jail_10"
        self.write(name)
        path = self.root/name/"session.world.log"
        original = path.read_text(encoding="ascii")
        for old, new, issue in [
                ("SCENE 3 91", "SCENE 3 0", "scene_token"),
                ("SCENE 601 91", "SCENE 601 92", "scene_token"),
                ("WORLD 4 12 12 1 0", "WORLD 4 12 12 1 1", "truncated_world"),
                ("0 15,Gen_Cinematique,OLD_THX", "0 15,Gen_Cinematique,THX_Spielberg", "controller_identity"),
                ("STATE 5 1 2 3 1", "STATE 5 1 2 3 0", "missing_player"),
                ("KEYS 4 0 0 0 0", "KEYS 4 0 0 0 1", "non_neutral"),
                ("OWNERS 7 1 2 3 4", "OWNERS 7 1 2 3 5", "ownership"),
                ("EGATE 4 0", "EGATE 4 1", "encounter_gate"),
                ("LIFE 9 0", "LIFE 9 4", "life"),
                ("WORLD 54 12 12", "WORLD 54 12 8", "P2_hp"),
                ("EXTRA 4 12 1 2 3 12", "EXTRA 4 12 1 2 3 0", "P3_hp"),
                ("SCENE 3 91\n", "", "*.world.log"),
                ("SCENE 3 91\n", "SCENE 3 91\nSCENE 3 91\n", "*.world.log"),
                (frame(name, 19), "", "*.world.log"),
                (frame(name, 601), "", "*.world.log"),
                ("STATE 4 1", "STATE 4 nan", "*.world.log")]:
            with self.subTest(change=new):
                self.assertIn(old, original)
                path.write_text(original.replace(old, new, 1), encoding="ascii")
                self.assertIn(issue, self.case(name)["problems"])

    def test_prelock_tolerance_only_then_exact_xyz(self):
        name = "Jail_10"
        self.write(name)
        path = self.root/name/"session.world.log"
        original = path.read_text(encoding="ascii")
        # A small offset before lock is permitted if the guest stays there.
        prelock = original.replace(" 1 2 3 1 1 2 3\n", " 1 2 3 1 1.01 2 3\n")
        prelock = prelock.replace("STATE 1 1 2 3 1 1.01", "STATE 1 1 2 3 1 1")
        path.write_text(prelock, encoding="ascii")
        self.assertEqual(self.case(name)["status"], "passed")
        path.write_text(prelock.replace("STATE 2 1 2 3 1 1.01", "STATE 2 1 2 3 1 1"), encoding="ascii")
        self.assertEqual(self.case(name)["problems"]["P2_xyz"], 3)
        text = original.replace("STATE 2 1 2 3 1 1", "STATE 2 1 2 3 1 1.2")
        text = text.replace("EXTRA 4 12 1 2 3", "EXTRA 4 12 1 2.00001 3")
        text = text.replace("EXTRA 601 12 1 2 3 12 30 1 2 3", "EXTRA 601 12 1 2 3 12 30 1 2 2.999")
        path.write_text(text, encoding="ascii")
        issues = self.case(name)["problems"]
        self.assertEqual([issues[f"P{i}_xyz"] for i in (2, 3, 4)], [2, 4, 601])

    def test_raycap_has_no_movie_grace_period(self):
        self.write("Raycap")
        path = self.root/"Raycap"/"session.world.log"
        text = path.read_text(encoding="ascii").replace("SCENE 2 0", "SCENE 2 91")
        text = text.replace("STATE 2 1 2 3 1 1", "STATE 2 1 2 3 1 1.001")
        path.write_text(text, encoding="ascii")
        issues = self.case("Raycap")["problems"]
        self.assertEqual((issues["P2_xyz"], issues["scene_token"]), (2, 2))

    def test_recorded_negative_control_if_available(self):
        folder = Path(__file__).resolve().parents[1]/"buildlogs"/"map-matrix-hlj8jym6"
        if not folder.exists():
            self.skipTest("local pre-fix recording unavailable")
        result = audit(folder)
        self.assertEqual(result["status"], "failed")
        self.assertFalse(result["missing"])
        for name, deaths in {"Jail_10": [416, 417, 416], "End_10": [415, 414, 417],
                             "Staff_10": [417, 416, 416], "Raycap": [416, 415, 416]}.items():
            case = result["maps"][name]
            self.assertEqual(case["world_ticks"], 600)
            self.assertEqual(case["scene_token"], 0 if name == "Raycap" else 1)
            self.assertEqual(case["seats"][0]["last_hp"], 12)
            guests = case["seats"][1:]
            self.assertEqual([s["first_dead"] for s in guests], deaths)
            self.assertTrue(all(234 < s["max_drift"] < 238 for s in guests))
            self.assertTrue(all(case["problems"][f"P{i}_xyz"] == 8 for i in (2, 3, 4)))


if __name__ == "__main__":
    unittest.main()
