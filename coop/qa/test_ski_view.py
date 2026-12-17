"""Synthetic journals and mocked launch only. python -B -m unittest qa.test_ski_view"""
import asyncio
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import Mock, patch

from qa import ski_view as view


WORLD = "logs/session.world.log"


def write(path, lines):
    path.write_text("".join(line+"\n" for line in lines), encoding="ascii")


def capture(root, level="Ski_60", skier_step=.25, serpent_step=.25, observe=None):
    (root/"run.json").write_text(json.dumps(dict(level=level, players=4, ticks=120, port=49163)))
    (root/"logs").mkdir(exist_ok=True)
    skier, family, model, serpent = (36, 20, 26, 37) if level == "Ski_60" else (27, 14, 18, 21)
    wire = []
    for t in range(1, 121):
        x, y = t*skier_step, t*serpent_step
        wire += [f"LIFE {t} 0 0 0 0 0", f"SCENE {t} 0", f"MAXHP {t} 30 30",
                 f"EXTRA {t} 12 3 0 0 11 30 4 0 0 12 30"]
        if 9 <= t <= 112:
            # The skier has no HP; the first adult has 17/30.
            wire.append(f"VEHICLE {t} {skier} {family} {model} 2 1 76 14 {x} -4 7 "
                        "32767 0 0 0 32767 0 0 0 0")
        elif t != 8:  # no companion while SetMainActor is pending
            wire.append(f"VEHICLE {t}"+" 0"*19)
        wire += [f"OWNERS {t} 76 33 99 14", f"SAMPLES {t} 76 {t} 0 0 0 0 0 0",
                 f"KEYS {t} 0 0 0 0 1 2 3 4 0 0 0 0", f"EGATE {t} 0",
                 f"STATE {t} {x} -4 7 1 2 0 0",
                 f"WORLD {t} 17 10 2 0 87,prop,rock,6,0,0,1,2,3 "
                 f"{serpent},serpent_ski,MIC_NewSerpentS,46,0,0,{y},-12,6"]
    write(root/WORLD, wire)

    # Connection order differs from process order. One repeated render
    # and independent skipped ticks must not inflate shared coverage.
    for i, seat in enumerate((4, 1, 3, 2), 1):
        guest = root/str(i)
        guest.mkdir(exist_ok=True)
        write(guest/"menu", ["0 OSO:JoinGame 1", "1 join-title 1", "2 OSO:Join 127.0.0.1 49163 OK"])
        write(guest/"commit.log", [f"COMMIT {t} {seat} {level} 0" for t in range(15, 121, 15)])
        write(guest/"frames", [f"{n} hash mode=9 lvl={level} actor.matrix=ff" for n in range(100)])
        write(guest/"gl.log", ["Frame 1370 context=00010001 dimensions=32x32"])
        bmp = bytearray(54)
        bmp[:2] = b"BM"
        struct.pack_into("<ii", bmp, 18, 32, 32)
        (guest/"shot-1370.bmp").write_bytes(bmp+bytes(range(256))*16)
        epoch = seat+1
        poses, cameras = [], [f"CAMERA {epoch} 16 {seat} 15 0 0 0 0"]
        stamps = observe(seat) if observe else [t for t in range(20, 111) if t % 8 != seat]
        for t in stamps:
            for _ in range(2 if t == 40 else 1):
                x, y = t*skier_step, t*serpent_step
                n = len(poses)//4+1
                poses += [f"SKI_VIEW {t} {seat} 2 1 15 76 {skier} {x} -4 7 {serpent} {y} -12 6",
                          f"VIEW {n} {seat} 0 1 1 {x} -4 7 2 0 0",
                          f"VIEW_EXTRA {n} 3 3 0 0", f"VIEW_EXTRA {n} 4 4 0 0"]
                cameras += [f"CAMERA {epoch} {t} {seat} 15 0 15 1 {seat}",
                            f"SKI_CAMERA {t} {seat} {seat} {skier}"]
        write(guest/"view.log", poses+["DRAW 99 2"])
        write(guest/"camera.log", cameras+[f"CAMERA {epoch} 115 {seat} 15 0 15 1 {seat}"])


class SkiViewTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        capture(self.root)

    def reject(self, name, old, new, error):
        path = self.root/name
        original = path.read_text()
        self.assertIn(old, original)
        path.write_text(original.replace(old, new, 1))
        try:
            with self.assertRaisesRegex(ValueError, error):
                view.verify(self.root)
        finally:
            path.write_text(original)

    def test_both_profiles_same_tick_two_bodies_all_four_seats(self):
        for level in ("Ski_60", "Ski_10"):
            with self.subTest(level=level):
                capture(self.root, level)
                report = view.verify(self.root)
                self.assertEqual(report["level"], level)
                self.assertEqual(report["owners"], (76, 33, 99, 14))
                self.assertEqual(report["mounted_ticks"], 104)
                self.assertEqual(report["shared_ticks"], sum(t % 8 not in (1, 2, 3, 4)
                                                             for t in range(20, 111)))
                self.assertEqual(set(report["seats"]), {1, 2, 3, 4})
                for seat in report["seats"].values():
                    self.assertEqual(seat["passes"], seat["cameras"]+1)
                    self.assertEqual((seat["skier_error"], seat["serpent_error"]), (0, 0))
                self.assertGreater(min(report["travel"].values()), 15)

    def test_wire_requires_real_installed_main_and_stable_living_adults(self):
        v = "VEHICLE 40 36 20 26 2 1 76 14 10.0 -4 7 32767 0 0 0 32767 0 0 0 0\n"
        for old, new, reason in (
                (v, "", "Missing VEHICLE"),
                (v, v+v, "duplicate VEHICLE"),
                (v, "STATE 40 10 -4 7 1 2 0 0\n"+v, "after STATE"),
                (v, "VEHICLE 40"+" 0"*19+"\n", "interrupted ride"),
                (v, v.replace("36 20 26", "27 14 18"), "Wrong skier"),
                (v, v.replace("32767", "0"), "Invalid host row"),
                (v, v.replace("1 76 14", "2 33 13"), "pilot"),
                (v, v.replace("76 14", "33 14"), "owner"),
                (v, v.replace("76 14", "76 10"), "passenger"),
                ("OWNERS 40 76 33", "OWNERS 40 76 99", "owner"),
                ("LIFE 40 0", "LIFE 40 2", "adult"),
                ("WORLD 40 17", "WORLD 40 0", "adult"),
                ("SAMPLES 40 76 40 0 0", "SAMPLES 40 76 40 33 4", "passenger"),
                ("STATE 40 10.0", "STATE 40 10.5", "disagrees"),
                ("WORLD 40 17 10 2 0 87,", "WORLD 40 17 10 2 0 36,", "disagrees"),
                ("WORLD 40 17 10 2 0 87,", "WORLD 40 17 10 2 0 1,", "disagrees")):
            with self.subTest(new=new):
                self.reject(WORLD, old, new, reason)

    def test_serpent_requires_fixed_active_world_identity(self):
        row = "37,serpent_ski,MIC_NewSerpentS,46,0,0,10.0,-12,6"
        for old, new in (("37,", "21,"), ("serpent_ski", "serpent"), ("NewSerpent", "OtherSnake"),
                         (",46,", ",42,"), (",46,", ",62,"), (",46,", ",47,")):
            self.reject(WORLD, row, row.replace(old, new), "serpent")
        self.reject(WORLD, row, row.replace("10.0", "9.75"), "serpent differs")

    def test_rejects_bad_repeat_even_if_same_tick_has_a_good_readback(self):
        row = "SKI_VIEW 40 4 2 1 15 76 36 10.0 -4 7 37 10.0 -12 6"
        for old, new, reason in (
                ("40 4", "40 3", "identity"), ("2 1 15", "2 1 7", "identity"),
                ("1 15 76", "1 15 33", "identity"), ("36 ", "27 ", "identity"),
                ("37 ", "21 ", "identity"), ("10.0 -4", "9.75 -4", "skier differs"),
                ("10.0 -12", "9.75 -12", "serpent differs"), ("-4", "nan", "skier differs"),
                ("-12", "inf", "serpent differs")):
            with self.subTest(new=new):
                self.reject("1/view.log", row, row.replace(old, new), reason)
        self.reject("1/view.log", row+"\n", "", "Unpaired")
        self.reject("1/view.log", " 3 3 0 0\n", " 3 4 0 0\n", "adult target")

    def test_each_local_camera_pass_has_a_same_visit_readback(self):
        path = "1/camera.log"
        camera = "SKI_CAMERA 40 4 4 36"
        for bad in ("40 1 1 36", "40 4 1 36", "40 4 4 37", "41 4 4 36"):
            self.reject(path, camera, "SKI_CAMERA "+bad, "Unpaired")
        self.reject(path, camera+"\n", "", "Unpaired")
        self.reject(path, "CAMERA 5 40", "CAMERA 6 40", "Invalid P4 camera")
        self.reject(path, "40 4 15 0 15 1 4", "40 4 15 0 7 1 4", "local camera")
        self.reject(path, "CAMERA 5 40 4 15 0 15 1 4\n"+camera+"\n", "", "Unpaired")

    def test_no_credit_for_frozen_or_disjoint_or_repeated_observations(self):
        for args, reason in ((dict(skier_step=0), "skier travel"),
                             (dict(serpent_step=0), "serpent travel"),
                             (dict(observe=lambda s: [40]*40), "distinct"),
                             (dict(observe=lambda s: range(20, 60) if s == 4 else range(65, 110)),
                              "shared ski")):
            with self.subTest(reason=reason):
                capture(self.root, **args)
                with self.assertRaisesRegex(ValueError, reason):
                    view.verify(self.root)

    def test_real_graphical_join_and_unique_native_seats(self):
        self.reject("1/commit.log", "Ski_60 0", "Ski_10 0", "native seat")
        self.reject("1/commit.log", "Ski_60 0", "Ski_60 1", "reconnect")
        self.reject("1/gl.log", "32x32", "60x32", "WGL")
        with self.assertRaisesRegex(RuntimeError, "Join Game"):
            view.graphical_join(self.root/"1", 49164, 120, "Ski_60")
        p = self.root/"4/commit.log"
        p.write_bytes((self.root/"1/commit.log").read_bytes())
        with self.assertRaisesRegex(ValueError, "Duplicate native seat"):
            view.verify(self.root)


class IsolatedLaunchTest(unittest.TestCase):
    def test_private_loopback_profiles_and_receipt_paths(self):
        profiles = []

        async def host(work, args, closed):
            self.assertEqual((str(args.bind), args.port, args.level, args.campaign),
                             ("127.0.0.1", 0, "Ski_60", None))
            self.assertEqual((args.players, args.capacity, args.record_world), (4, 4, True))
            self.assertNotIn("OSO_TEST_DEATH", os.environ)
            profiles.append(Path(os.environ["OSO_PROFILE"]))
            args.port = 49389

        def launch(command, *, env, **kwargs):
            self.assertIn("--gl3", command)
            self.assertFalse({"OSO_TEST_DEATH", "R2_RUN_BOX", "R2_REGRESS_OUT"} & env.keys())
            profiles.append(Path(env["OSO_PROFILE"]))
            profiles[-1].write_text("private")
            for key in ("OSO_VIEW_LOG", "OSO_CAMERA_LOG"):
                Path(env[key]).write_text("receipt")
            return Mock(returncode=0, **{"poll.return_value": 0})

        with tempfile.TemporaryDirectory() as output, tempfile.TemporaryDirectory() as tmp, \
                patch.dict(os.environ, OSO_PROFILE="shared", OSO_TEST_DEATH="1",
                           R2_RUN_BOX="shared", R2_REGRESS_OUT="shared"), \
                patch.object(view.host, "session", host), \
                patch.object(view.wgl.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(view.wgl.subprocess, "Popen", launch):
            asyncio.run(view.session(Path(output), Path(tmp), 240))
            self.assertEqual(os.environ["OSO_PROFILE"], "shared")
            self.assertEqual(len(set(profiles)), 5)
            self.assertTrue(all(Path(tmp) in p.parents for p in profiles))
            self.assertFalse(list(Path(output).rglob("*profile*")))
            for name in ("camera.log", "view.log"):
                self.assertEqual(len(list(Path(output).glob("*/"+name))), 4)


if __name__ == "__main__":
    unittest.main()
