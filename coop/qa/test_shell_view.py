"""Offline synthetic journals and mocked launch only. python -B -m unittest qa.test_shell_view"""
import asyncio
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import Mock, patch

from qa import shell_view as view


def write(path, lines):
    path.write_text("".join(line+"\n" for line in lines), encoding="ascii")


def capture(root, players=2, step=.25):
    (root/"run.json").write_text(json.dumps(dict(level="Astro_10", players=players,
                                                ticks=120, port=49163)))
    (root/"logs").mkdir(exist_ok=True)
    mask = (1 << players)-1
    owners = " ".join(str(n if i < players else 0) for i, n in enumerate((76, 33, 99, 14)))
    host = []
    for t in range(1, 121):
        x = step*t
        host += [f"LIFE {t} 0 0" + (" 0 0 0" if players > 2 else ""),
                 f"SCENE {t} 0", f"MAXHP {t} 30 30"]
        if players > 2:
            p4 = "4 0 0 12 30" if players == 4 else "0 0 0 0 0"
            host.append(f"EXTRA {t} {mask-3} 3 0 0 12 30 {p4}")
        header = "1 0 0 0" if t < 3 else f"2 1 76 {mask-1}"
        host += [f"VEHICLE {t} 14 11 13 {header} {x} -4 7 32767 0 0 0 32767 0 0 12 30",
                 f"OWNERS {t} {owners}", f"EGATE {t} 0", f"STATE {t} {x} -4 7 1 2 0 0",
                 f"WORLD {t} 12 12 0 0"]
    write(root/"logs/session.world.log", host)
    # The first process need not win P1. Clients skip different snapshots and
    # sometimes draw a snapshot twice while waiting for the next pair.
    for i, seat in enumerate(range(players, 0, -1), 1):
        guest = root/str(i)
        guest.mkdir(exist_ok=True)
        write(guest/"menu", ["0 OSO:JoinGame 1", "1 join-title 1", "2 OSO:Join 127.0.0.1 49163 OK"])
        write(guest/"commit.log", [f"COMMIT {t} {seat} Astro_10 0" for t in range(15, 121, 15)])
        write(guest/"frames", [f"{n} hash mode=9 lvl=Astro_10 actor.matrix=ff" for n in range(100)])
        write(guest/"gl.log", ["Frame 1370 context=00010001 dimensions=32x32"])
        bmp = bytearray(54)
        bmp[:2] = b"BM"
        struct.pack_into("<ii", bmp, 18, 32, 32)
        (guest/"shot-1370.bmp").write_bytes(bmp+bytes(range(256))*16)
        poses, cameras = [], []
        for t in range(20, 111):
            if t % 8 == seat:
                continue
            for _ in range(2 if t == 40 else 1):
                poses += [f"SHELL_VIEW {t} {seat} 2 1 {mask} 76 {step*t} -4 7",
                          f"VIEW {len(poses)+1} {seat} 0 1 1 {step*t} -4 7 2 0 0"]
                cameras += [f"CAMERA 4 {t} {seat} {mask} 0 {mask} 1 {seat}",
                            f"SHELL_CAMERA {t} {seat} {seat} 14"]
        write(guest/"view.log", poses)
        write(guest/"camera.log", cameras)


class ShellViewTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        capture(self.root)

    def reject_edit(self, name, old, new, error):
        path = self.root/name
        original = path.read_text()
        self.assertIn(old, original)
        path.write_text(original.replace(old, new, 1))
        try:
            with self.assertRaisesRegex(ValueError, error):
                view.verify(self.root)
        finally:
            path.write_text(original)

    def test_pilot_and_passengers_have_overlapping_moving_views(self):
        for n in (2, 3, 4):
            with self.subTest(players=n):
                capture(self.root, n)
                result = view.verify(self.root)
                self.assertEqual(set(result["seats"]), set(range(1, n+1)))
                self.assertEqual(result["shared_ticks"],
                                 sum(t % 8 not in range(1, n+1) for t in range(20, 111)))
                self.assertEqual(result["seats"][2]["peak_error"], 0)
                self.assertGreater(result["travel"], 15)

    def test_requires_exact_host_pair_and_identity(self):
        world = "logs/session.world.log"
        for before, after, reason in (
                ("VEHICLE 40 ", "VEHICLE 39 ", "Unexpected VEHICLE"),
                ("VEHICLE 40 ", "STATE 40 10 -4 7 1 2 0 0\nVEHICLE 40 ", "before STATE"),
                ("VEHICLE 40 14 11 13", "VEHICLE 40 19 13 18", "Astro shell"),
                ("VEHICLE 40 14 11 13 2 1 76 2", "VEHICLE 40 14 11 13 2 1 33 2", "owner"),
                ("VEHICLE 40 14 11 13 2 1 76 2", "VEHICLE 40 14 11 13 2 1 76 0", "passengers"),
                ("OWNERS 40 76 33", "OWNERS 40 76 54", "owner"),
                ("LIFE 40 0", "LIFE 40 2", "disabled rider"),
                ("STATE 40 10.0", "STATE 40 9.75", "disagrees"),
                ("WORLD 40 12", "WORLD 40 11", "disagrees"),
                ("WORLD 40 12 12 0 0", "WORLD 40 12 12 0 1", "Incomplete host pair"),
                ("WORLD 120 12 12 0 0\n", "", "incomplete host flight")):
            with self.subTest(before=before, after=after):
                self.reject_edit(world, before, after, reason)

    def test_remount_needs_a_full_wipe_and_fresh_overlapping_views(self):
        with self.assertRaisesRegex(ValueError, "No confirmed remount"):
            view.verify(self.root, require_remount=True)
        path = self.root/"logs/session.world.log"
        host = []
        for line in path.read_text().splitlines():
            kind, tick, *fields = line.split()
            if kind == "VEHICLE" and tick in ("52", "53", "54", "55"):
                if tick == "53":
                    fields = ["0"]*19
                else:
                    fields[3:7] = ["3" if tick == "52" else "1", "0", "0", "0"]
                line = " ".join([kind, tick, *fields])
            host.append(line.replace("LIFE 53 0 0", "LIFE 53 3 0"))
        write(path, host)
        for i in ("1", "2"):
            for name in ("camera.log", "view.log"):
                p = self.root/i/name
                write(p, [r for r in p.read_text().splitlines()
                          if not 52 <= int(r.split()[2 if r.startswith("CAMERA ") else 1]) <= 55])
        report = view.verify(self.root, require_remount=True)
        self.assertEqual([f["mount"] for f in report["flights"]], [3, 56])
        self.reject_edit("logs/session.world.log", "LIFE 53 3 0", "LIFE 53 0 0", "remount")
        self.reject_edit("logs/session.world.log", "LIFE 53 3 0", "LIFE 53 2 0", "release")
        p = self.root/"1/camera.log"
        write(p, [r for r in p.read_text().splitlines()
                  if int(r.split()[2 if r.startswith("CAMERA ") else 1]) < 67])
        with self.assertRaisesRegex(ValueError, "shared shell camera ticks from 56"):
            view.verify(self.root, require_remount=True)

    def test_even_one_bad_repeat_or_cross_tick_readback_fails(self):
        for bad in ("40 2 2 1 3 76 9.75", "40 2 2 1 3 76 nan", "40 2 2 1 3 76 inf",
                    "40 1 2 1 3 76 10.0", "40 2 1 1 3 76 10.0", "40 2 2 2 3 76 10.0",
                    "40 2 2 1 2 76 10.0", "40 2 2 1 3 33 10.0", "41 2 2 1 3 76 10.0"):
            with self.subTest(bad=bad):
                self.reject_edit("1/view.log", "40 2 2 1 3 76 10.0", bad, "P2 shell")

    def test_local_camera_must_borrow_the_same_shell(self):
        for bad in ("40 1 1 14", "40 2 1 14", "40 2 2 19", "41 2 2 14"):
            with self.subTest(bad=bad):
                self.reject_edit("1/camera.log", "SHELL_CAMERA 40 2 2 14",
                                 "SHELL_CAMERA "+bad, "Unpaired")
        self.reject_edit("1/camera.log", "SHELL_CAMERA 40 2 2 14\n", "", "missed shell")
        self.reject_edit("1/camera.log", "CAMERA 4 40 2 3 0 3", "CAMERA 4 40 2 3 0 1",
                         "Invalid P2 local")
        self.reject_edit("1/view.log", "SHELL_VIEW 38 2 2 1 3 76 9.5 -4 7\n", "", "Unpaired")

    def test_no_credit_for_stationary_or_disjoint_views(self):
        capture(self.root, step=0)
        with self.assertRaisesRegex(ValueError, "travel"):
            view.verify(self.root)
        capture(self.root)
        for i in (1, 2):
            path = self.root/str(i)/"camera.log"
            lines = path.read_text().splitlines()
            write(path, [line for line in lines
                         if (int(line.split()[2 if line.startswith("CAMERA ") else 1]) < 65) == (i == 1)])
        with self.assertRaisesRegex(ValueError, "shared"):
            view.verify(self.root)

    def test_no_credit_for_repeated_single_tick(self):
        write(self.root/"1/camera.log", ["CAMERA 4 40 2 3 0 3 1 2", "SHELL_CAMERA 40 2 2 14"]*80)
        with self.assertRaisesRegex(ValueError, "Insufficient"):
            view.verify(self.root)

    def test_requires_menu_native_seat_map_and_wgl_output(self):
        self.reject_edit("1/commit.log", "Astro_10 0", "Rodeo_10 0", "native seat")
        self.reject_edit("1/commit.log", "Astro_10 0", "Astro_10 1", "reconnect")
        self.reject_edit("1/gl.log", "32x32", "60x32", "WGL")
        with self.assertRaisesRegex(RuntimeError, "Join Game"):
            view.graphical_join(self.root/"1", 49164, 120)
        path = self.root/"1/shot-1370.bmp"
        path.write_bytes(path.read_bytes()[:54]+bytes(4096))
        with self.assertRaisesRegex(ValueError, "blank WGL"):
            view.verify(self.root)


class IsolatedLaunchTest(unittest.TestCase):
    def test_loopback_and_disposable_profiles(self):
        profiles = []

        async def host(work, args, closed):
            self.assertEqual((str(args.bind), args.port, args.level, args.campaign),
                             ("127.0.0.1", 0, "Astro_10", None))
            self.assertEqual((args.players, args.capacity), (2, 2))
            self.assertNotIn("OSO_TEST_DEATH", os.environ)
            profiles.append(Path(os.environ["OSO_PROFILE"]))
            args.port = 49389

        def launch(command, *, env, **kwargs):
            self.assertIn("--gl3", command)
            self.assertIn("client/build/Release/Rayman2.exe", command)
            self.assertFalse({"OSO_TEST_DEATH", "R2_RUN_BOX", "R2_REGRESS_OUT"} & env.keys())
            profiles.append(Path(env["OSO_PROFILE"]))
            profiles[-1].write_text("private")
            Path(env["OSO_CAMERA_LOG"]).write_text("camera")
            return Mock(returncode=0, **{"poll.return_value": 0})

        with tempfile.TemporaryDirectory() as output, tempfile.TemporaryDirectory() as tmp, \
                patch.dict(os.environ, OSO_PROFILE="shared", OSO_TEST_DEATH="1",
                           R2_RUN_BOX="shared", R2_REGRESS_OUT="shared"), \
                patch.object(view.host, "session", host), \
                patch.object(view.wgl.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(view.wgl.subprocess, "Popen", launch):
            asyncio.run(view.session(Path(output), Path(tmp), 2, 360))
            self.assertEqual(os.environ["OSO_PROFILE"], "shared")
            self.assertEqual(len(set(profiles)), 3)
            self.assertTrue(all(Path(tmp) in p.parents for p in profiles))
            self.assertFalse(list(Path(output).rglob("*profile*")))
            self.assertEqual(len(list(Path(output).glob("*/camera.log"))), 2)


if __name__ == "__main__":
    unittest.main()
