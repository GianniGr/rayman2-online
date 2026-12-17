"""Offline only: python -B -m unittest qa.test_bonus_view"""
import asyncio
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import Mock, patch

from qa import bonus_view as view


def write(path, lines):
    path.write_text("".join(line+"\n" for line in lines), encoding="ascii")


def capture(root, step=.125):
    logs = root/"logs"
    logs.mkdir(exist_ok=True)
    (root/"run.json").write_text(json.dumps(dict(level="Bonux", port=49870, players=4, ticks=120)))
    # Native AI clock deliberately differs from the publication clock.
    write(logs/"race.trace", ["VISIT 1 Bonux", "EDGE 8 Bonux 12 2 11 0 1 2",
                              "EDGE 18 Bonux 12 2 11 0 2 3", "EDGE 27 Bonux 12 2 11 0 3 4",
                              "EDGE 33 Bonux 13 10 12 0 1 4"])
    write(logs/"race.interaction.log", [f"LEVEL {t} {t+7} Bonux" for t in range(1, 121)])
    events = ["Bonux 8 12 2 eProc_SetMainActor -1"]
    keys = {11: 32, 20: 8, 30: 4, 40: 8, 50: 4, 60: 8}
    for t in (30, 40, 50, 60):
        events += [f"Bonux {t+7} 13 1 eCond_JustPressedBut 1",
                   f"Bonux {t+7} 13 1 eFunc_MinimumReal -1"]
    write(logs/"race.trace.ai", events)
    cast = ["15,Pirate_lunette,MIC_LunetteBonu,14,3,3,1,2,3",
            "21,ludiv,MIC_LudiBonux,46,3,3,3,2,1"]
    baby = "13,bebe_globox,MIC_Bebe_Bonux,14,3,3,178,-122,-55"
    host, xyz = [], {}
    for t in range(1, 121):
        xyz[t] = "308 -115 -35" if t == 1 else f"{178+step*max(0,t-30)} -122 -55"
        entities = (cast+[baby]) if t == 1 else cast[::(-1)**t]
        host += [f"LIFE {t} 0 0 0 0 0", f"SCENE {t} 0", f"MAXHP {t} {30 if t == 1 else 3} 30",
                 f"EXTRA {t} 12 309 -115 -35 12 30 310 -115 -35 12 30",
                 f"OWNERS {t} 11 22 33 44", f"SAMPLES {t} 11 {t} 22 {t} 33 {t} 44 {t}",
                 f"KEYS {t} {keys.get(t,0)} 0 0 0 0 0 0 0 0 0 0 0", f"EGATE {t} 0",
                 f"STATE {t} {xyz[t]} 1 308 -115 -35",
                 f"WORLD {t} {12 if t == 1 else 3} 12 {len(entities)} 0 "+" ".join(entities)]
    write(logs/"session.world.log", host)
    for i, seat in enumerate((4, 1, 3, 2), 1):
        guest = root/str(i)
        guest.mkdir(exist_ok=True)
        write(guest/"menu", ["0 OSO:JoinGame 1", "1 join-title 1", "2 OSO:Join 127.0.0.1 49870 OK"])
        write(guest/"commit.log", [f"COMMIT {t} {seat} Bonux 0" for t in (1, 15, 30, 45, 60, 75, 90, 105)])
        write(guest/"frames", [f"{n} hash mode=9 lvl=Bonux actor.matrix=abcd" for n in range(90)])
        write(guest/"gl.log", ["Frame 2060 context=00010001 dimensions=32x32"])
        bmp = bytearray(54)
        bmp[:2] = b"BM"
        struct.pack_into("<ii", bmp, 18, 32, 32)
        (guest/"shot-2060.bmp").write_bytes(bmp+bytes(range(256))*16)
        # Host already switched; first guest pass only queues promotion.
        apply = [f"APPLY 9 {seat} 12 12 2 2 2 0 0"]
        camera = [f"CAMERA 5 9 {seat} 15 0 0 0 0"]
        for t in range(10, 117):
            if t % 10 == seat:
                continue
            for _ in range(2 if t == 50 else 1):
                apply += [f"BONUS_VIEW {t} {seat} 13 12 {xyz[t]}", f"APPLY {t} {seat} 3 12 2 2 2 0 0"]
                camera += [f"CAMERA 5 {t} {seat} 15 0 0 0 0", f"BONUS_CAMERA {t} {seat} 13 {xyz[t]}"]
        write(guest/"apply.log", apply)
        write(guest/"camera.log", camera)


class BonusViewTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        capture(self.root)

    def reject_edit(self, name, old, new, error):
        path = self.root/name
        original = path.read_text()
        self.assertIn(old, original)
        try:
            path.write_text(original.replace(old, new, 1))
            with self.assertRaisesRegex(ValueError, error):
                view.verify(self.root)
        finally:
            path.write_text(original)

    def test_four_graphical_seats_share_moving_native_main(self):
        with patch.object(view.subprocess, "Popen", side_effect=AssertionError("offline")):
            report = view.verify(self.root)
        self.assertEqual(set(report["seats"]), {1, 2, 3, 4})
        self.assertEqual(report["moving_ticks"], sum(t % 10 not in view.SEATS for t in range(31, 117)))
        self.assertEqual(report["accepted_strokes"], 4)
        self.assertGreater(report["travel"], 9)
        for stats in report["seats"].values():
            self.assertEqual(stats["adult_hp"], 12)
            self.assertEqual(stats["peak_error"], 0)
            self.assertEqual(stats["passes"], stats["paired_ticks"]+1)

    def test_host_substitution_cast_and_roster(self):
        for old, new, reason in (
                ("STATE 50 ", "STATE 51 ", "duplicate STATE"),
                ("WORLD 50 3 12 2 0", "WORLD 50 3 12 2 1", "partial WORLD"),
                ("WORLD 50 3 12 2 0", "WORLD 50 3 12 3 0 13,bebe_globox,MIC_Bebe_Bonux,14,3,3,1,2,3",
                 "shared runner"),
                ("MIC_Bebe_Bonux", "OLD_bebe_globox", "pre-swap"),
                ("MIC_LudiBonux,46", "MIC_LudiBonux,62", "cast"),
                ("MIC_LunetteBonu", "OLD_LunetteBonu", "cast"),
                ("STATE 2 178.0", "STATE 2 308", "switch"),
                ("STATE 50 180.5", "STATE 50 308", "discontinuity"),
                ("MAXHP 50 3", "MAXHP 50 30", "shared runner"),
                ("OWNERS 50 11", "OWNERS 50 55", "Seat loss"),
                ("EXTRA 50 12 309", "EXTRA 50 12 311", "Adult guest"),
                ("LIFE 50 0", "LIFE 50 4", "Seat loss")):
            with self.subTest(old=old, new=new):
                self.reject_edit("logs/session.world.log", old, new, reason)

    def test_native_clock_and_accepted_driver_strokes_required(self):
        self.reject_edit("logs/race.trace", "13 10 12", "13 10 18", "native race")
        self.reject_edit("logs/race.interaction.log", "LEVEL 51 58", "LEVEL 51 57", "clock")
        self.reject_edit("logs/race.trace.ai", "8 12 2 eProc", "9 12 2 eProc", "substitution")
        self.reject_edit("logs/race.trace.ai", "eFunc_MinimumReal", "eFunc_Other", "accepted")
        self.reject_edit("logs/session.world.log", "KEYS 50 4 0", "KEYS 50 0 4", "accepted")

    def test_even_one_bad_repeat_fails(self):
        for file, prefix in (("apply", "BONUS_VIEW 50 4 13 12"), ("camera", "BONUS_CAMERA 50 4 13")):
            for coords in ("308 -115 -35", "180.375 -122 -55", "nan -122 -55", "180.5 -122 inf"):
                with self.subTest(file=file, coords=coords):
                    self.reject_edit(f"1/{file}.log", prefix+" 180.5 -122 -55",
                                     prefix+" "+coords, "differs from STATE")
        self.reject_edit("2/apply.log", "50 1 13 12", "50 1 13 3", "parked adult")
        self.reject_edit("1/apply.log", "50 4 13 12", "50 4 18 12", "BONUS_VIEW")
        self.reject_edit("1/apply.log", "BONUS_VIEW 50 4 13 12 180.5 -122 -55\n", "", "correction")
        self.reject_edit("1/apply.log", "APPLY 50 4 3", "APPLY 50 4 12", "correction")

    def test_native_pass_must_be_paired_per_step(self):
        for bad in ("49 4 13", "50 2 13", "50 4 18"):
            self.reject_edit("1/camera.log", "BONUS_CAMERA 50 4 13", "BONUS_CAMERA "+bad, "Unpaired")
        self.reject_edit("1/camera.log", "CAMERA 5 50 4 15 0 0 0 0", "CAMERA 5 50 4 15 0 8 1 4",
                         "Invalid P4 camera")
        self.reject_edit("1/camera.log", "CAMERA 5 50", "CAMERA 6 50", "Invalid P4 camera")
        self.reject_edit("1/camera.log", "BONUS_CAMERA 50 4 13 180.5 -122 -55\n", "", "camera")
        self.reject_edit("1/camera.log", "CAMERA 5 50 4 15 0 0 0 0\nBONUS_CAMERA 50 4 13 180.5 -122 -55\n",
                         "", "Unpaired")

    def test_swap_jump_idle_and_disjoint_movement_do_not_count(self):
        for step, reason in ((0, "moving runner"), (.02, "travel")):
            capture(self.root, step)
            with self.assertRaisesRegex(ValueError, reason):
                view.verify(self.root)
        capture(self.root)
        for i in ("1", "2"):
            for name in ("camera.log", "apply.log"):
                path = self.root/i/name
                lines = path.read_text().splitlines()
                write(path, [line for line in lines
                             if (int(line.split()[2 if line.startswith("CAMERA ") else 1]) < 72) == (i == "1")])
        with self.assertRaisesRegex(ValueError, "shared moving"):
            view.verify(self.root)

    def test_requires_native_menu_commits_and_wgl(self):
        self.reject_edit("1/commit.log", "Bonux 0", "Bonux 1", "reconnect")
        self.reject_edit("1/commit.log", "Bonux 0", "Menu 0", "map")
        self.reject_edit("1/gl.log", "32x32", "60x32", "WGL")
        with self.assertRaisesRegex(RuntimeError, "Join Game"):
            view.graphical_join(self.root/"1", 49871, 120)
        path = self.root/"1/shot-2060.bmp"
        path.write_bytes(path.read_bytes()[:54]+bytes(4096))
        with self.assertRaisesRegex(ValueError, "blank"):
            view.verify(self.root)

    def test_four_processes_cannot_reuse_one_seat(self):
        for name in ("commit.log", "apply.log", "camera.log"):
            (self.root/"4"/name).write_bytes((self.root/"1"/name).read_bytes())
        with self.assertRaisesRegex(ValueError, "Duplicate native seat"):
            view.verify(self.root)


class LaunchTest(unittest.TestCase):
    def test_mock_loopback_and_private_profiles(self):
        profiles = []

        async def host(work, args, closed):
            self.assertEqual((str(args.bind), args.port, args.level, args.campaign),
                             ("127.0.0.1", 0, "Bonux", None))
            self.assertEqual((args.players, args.capacity), (4, 4))
            self.assertTrue(args.record_world)
            self.assertNotIn("OSO_TEST_DEATH", os.environ)
            self.assertEqual(os.environ["OSO_AI_WATCH"], "12,13")
            profiles.append(Path(os.environ["OSO_PROFILE"]))
            args.port = 49870

        def fake(command, *, env, **kwargs):
            self.assertIn("--gl3", command)
            self.assertIn("client/build/Release/Rayman2.exe", command)
            self.assertFalse({"OSO_TEST_DEATH", "R2_RUN_BOX", "R2_REGRESS_OUT", "OSO_AI_WATCH"} & env.keys())
            profiles.append(Path(env["OSO_PROFILE"]))
            keys = Path(command[command.index("--input")+1]).read_text()
            self.assertTrue(keys.startswith(view.join_keys(49870)))
            for button in (" SPACE\n", " RIGHT\n", " LEFT\n"):
                self.assertIn(button, keys)
            for name in ("GL", "APPLY", "CAMERA", "COMMIT"):
                self.assertEqual(Path(env[f"OSO_{name}_LOG"]).name, name.lower()+".log")
            return Mock(returncode=0, **{"poll.return_value": 0})

        with tempfile.TemporaryDirectory() as output, tempfile.TemporaryDirectory() as tmp, \
                patch.dict(os.environ, OSO_PROFILE="shared", OSO_TEST_DEATH="1",
                           R2_RUN_BOX="shared", R2_REGRESS_OUT="shared"), \
                patch.object(view.host, "session", host), \
                patch.object(view.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(view.subprocess, "Popen", fake):
            asyncio.run(view.session(Path(output), Path(tmp)))
            self.assertEqual(os.environ["OSO_PROFILE"], "shared")
            self.assertEqual(len(set(profiles)), 5)
            self.assertTrue(all(Path(tmp) in p.parents for p in profiles))


if __name__ == "__main__":
    unittest.main()
