"""Offline journals only. python -B -m unittest qa.test_mine_view"""
import asyncio
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import Mock, patch

from qa import mine_view as view
from qa.test_mine_board import fixture as arrival


WORLD = "session.world.log"


def write(path, lines):
    path.write_bytes("".join(line+"\n" for line in lines).encode("ascii"))


def ship_hp(t):
    return 60 if t < 50 else 42 if t < 110 else 0


def source(folder):
    wire = []
    for t in range(1, 121):
        x = t/4
        wire += [f"LIFE {t} 0 0 0 0 0", f"MAXHP {t} 30 31", f"SCENE {t} {9 if 4 <= t < 15 else 0}",
                 f"EXTRA {t} 12 3 0 0 13 32 4 0 0 14 33", f"OWNERS {t} 1 2 3 4",
                 f"KEYS {t} 0 0 0 0 1 2 3 4 0 0 0 0", f"EGATE {t} 0"]
        if t >= 15:
            wire.append(f"VEHICLE {t} 19 14 18 2 1 1 14 {x} -4 7 32767 0 0 0 32767 0 0 {ship_hp(t)} 60")
        elif t != 14:
            wire.append(f"VEHICLE {t}"+" 0"*19)
        wire += [f"SAMPLES {t} 0 0 0 0 0 0 0 0", f"STATE {t} {x} -4 7 1 2 0 0",
                 f"WORLD {t} 11 12 1 0 87,prop,rock,6,0,0,1,2,3"]
    write(folder/WORLD, wire)
    (folder/"handoff.json").write_text(json.dumps(dict(files=view.board.inventory(folder))))


def observers(folder, plan, stamps=None):
    (folder/"run.json").write_text(json.dumps(dict(plan, port=49163)))
    # Native connections need not follow launch order.
    for i, seat in enumerate((4, 1, 3, 2), 1):
        guest = folder/str(i)
        guest.mkdir(exist_ok=True)
        write(guest/"menu", ["0 OSO:JoinGame 1", "1 join-title 1", "2 OSO:Join 127.0.0.1 49163 OK"])
        write(guest/"commit.log", [f"COMMIT {t} {seat} Mine_10 0" for t in [4, *range(15, 121, 15)]])
        write(guest/"frames", [f"{n} hash mode=9 lvl=Mine_10 actor.matrix=ff" for n in range(1300, 1400)])
        write(guest/"gl.log", ["Frame 1370 context=00010001 dimensions=32x32"])
        bmp = bytearray(54)
        bmp[:2] = b"BM"
        struct.pack_into("<ii", bmp, 18, 32, 32)
        (guest/"shot-1370.bmp").write_bytes(bmp+bytes(range(256))*16)
        cameras = [f"CAMERA 5 10 {seat} 15 0 0 0 0"]
        poses, applied = [], []
        ticks = stamps(seat) if stamps else [t for t in range(20, 120) if t % 8 != seat]
        for t in ticks:
            for _ in range(2 if t == 40 else 1):
                n = len(poses)//4+1
                poses += [f"MINE_VIEW {t} {seat} 2 1 15 1 19 {t/4} -4 7 {ship_hp(t)} 60",
                          f"VIEW {n} {seat} 0 1 1 {t/4} -4 7 2 0 0",
                          f"VIEW_EXTRA {n} 3 3 0 0", f"VIEW_EXTRA {n} 4 4 0 0"]
                applied.append(f"APPLY {t} {seat} {10+seat} {11 if seat == 2 else 12} 1 1 1 0 0")
                cameras += [f"CAMERA 5 {t} {seat} 15 0 15 1 {seat}", f"MINE_CAMERA {t} {seat} {seat} 19"]
        write(guest/"view.log", poses)
        write(guest/"apply.log", applied)
        write(guest/"camera.log", cameras)


class SourceTest(unittest.TestCase):
    def test_real_audit_rejects_unmounted_recording_before_launch(self):
        with tempfile.TemporaryDirectory() as work, patch.object(view.wgl, "launch") as launch:
            folder = Path(work)
            arrival(folder)
            with self.assertRaisesRegex(ValueError, "boarding and installation"):
                view.record(folder)
            (folder/"p4.log").write_text("ID 4\n")
            with self.assertRaisesRegex(ValueError, "changed evidence"):
                view.recording(folder)
            launch.assert_not_called()

    def test_raw_world_and_success_summary_are_not_a_source(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            source(folder)
            (folder/"result.json").write_text('{"passed":true,"verified":["launch"]}')
            with self.assertRaises(ValueError):
                view.recording(folder)


class MineViewTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.board = self.root/"board"
        self.board.mkdir()
        source(self.board)
        # Isolate observer tests from the approach/movie/ballot journals.
        audit = patch.object(view.board, "audit", return_value=dict(
            verified=["dialogue", "launch"], arrival=4, launch=dict(installed=15)))
        self.audit = audit.start()
        self.addCleanup(audit.stop)
        self.plan, self.packets, self.ride = view.recording(self.board)
        observers(self.root, self.plan)

    def verify(self):
        return view.verify(self.root, self.board)

    def reject(self, name, old, new, error):
        path = self.root/name
        data = path.read_bytes()
        self.assertIn(old.encode(), data)
        with self.subTest(name=name, old=old, new=new):
            try:
                path.write_bytes(data.replace(old.encode(), new.encode(), 1))
                with self.assertRaisesRegex(ValueError, error):
                    self.verify()
            finally:
                path.write_bytes(data)

    def test_exact_recorded_window_and_distinct_shared_camera_passes(self):
        raw = (self.board/WORLD).read_bytes()
        self.assertEqual(b"".join(self.packets), raw[raw.index(b"LIFE 4 "):])
        self.assertEqual(view.MineReplay(4).record, b"LEVEL 4 Mine_10\n")
        with patch.object(view.wgl, "launch", side_effect=AssertionError("not offline")):
            result = self.verify()
        self.assertEqual(self.audit.call_count, 2)
        self.assertEqual(result["owners"], [1, 2, 3, 4])
        self.assertEqual(result["adult_hp"], (11, 12, 13, 14))
        self.assertEqual(result["adult_maxhp"], (30, 31, 32, 33))
        self.assertEqual(result["mounted_ticks"], 106)
        common = [t for t in range(20, 120) if t % 8 not in (1, 2, 3, 4)]
        self.assertEqual(result["shared_ticks"], len(common))
        self.assertEqual(result["shared_crash_ticks"], sum(t >= 110 for t in common))
        self.assertEqual(set(result["seats"]), {1, 2, 3, 4})
        for seat in result["seats"].values():
            self.assertEqual(seat["passes"], seat["cameras"]+1)
            self.assertEqual(seat["ship_error"], 0)
        self.assertGreater(result["travel"], 15)

    def test_dialogue_source_must_still_prove_native_launch_before_crash(self):
        self.audit.side_effect = lambda _: dict(verified=["dialogue"], arrival=4,
                                                dialogue=dict(release=15, answers=[6, 7, 8, 9]))
        write(self.board/"a.interaction.log", [f"LEVEL {t} {t} Mine_10" for t in range(1, 121)])
        write(self.board/"a.life.log", [])
        write(self.board/"a.trace", ["VISIT 1 Mine_10", "EDGE 12 Mine_10 38 20 28 0 4 2",
                                     "EDGE 14 Mine_10 19 14 18 0 1 2"])
        calls = ["5 39 1 DesactivateObject", "10 39 1 FixePositionPerso", "10 39 1 FixePositionPerso",
                 "10 39 1 ChangeOneCustomBit", "11 39 1 ActivateBut", "11 39 1 RelativeMovePerso",
                 "13 38 1 SetBooleanInArray", "13 38 3 ActivateObject", "14 19 2 SetMainActor"]
        wire = []
        for line in (self.board/WORLD).read_text().splitlines():
            if line.startswith("LIFE "):
                t = int(line.split()[1])
                cells = [0]*45
                if t >= 13:
                    cells[34] = 1 << 27
                wire.append(f"CELLS {t} "+" ".join(map(str, cells)))
            wire.append(line)
        write(self.board/WORLD, wire)
        for events in (calls, calls[:-1]):
            write(self.board/"a.trace.ai", [f"Mine_10 {head} eProc_{node} -1"
                                           for head, node in (c.rsplit(" ", 1) for c in events)])
            (self.board/"handoff.json").write_text(json.dumps(dict(files=view.board.inventory(self.board))))
            if events == calls:
                plan, _, ride = view.recording(self.board)
                self.assertEqual((plan["installed"], ride[110].ship_hp), (15, 0))
            else:
                with self.assertRaisesRegex(ValueError, "SetMainActor"):
                    view.recording(self.board)

    def test_host_mount_owners_adults_and_ship(self):
        path = "board/"+WORLD
        v = "VEHICLE 40 19 14 18 2 1 1 14 10.0 -4 7 32767 0 0 0 32767 0 0 60 60\n"
        for old, new, reason in (
                (v, "", "mounted VEHICLE"),
                (v, v+v, "duplicate VEHICLE"),
                (v, "STATE 40 10 -4 7 1 2 0 0\n"+v, "after STATE"),
                (v, "VEHICLE 40"+" 0"*19+"\n", "mounted VEHICLE"),
                (v, v.replace("19 14 18", "19 13 18"), "mounted VEHICLE"),
                (v, v.replace("19 14 18", "27 14 18"), "mounted VEHICLE"),
                (v, v.replace("32767", "0"), "Invalid host row"),
                (v, v.replace("1 1 14", "2 2 13"), "pilot"),
                (v, v.replace("1 1 14", "1 2 14"), "owner"),
                (v, v.replace("1 1 14", "1 1 10"), "passenger"),
                (v, v.replace("60 60", "0 60"), "ship HP"),
                (v, v.replace("60 60", "61 61"), "Invalid host row"),
                ("KEYS 110 0", "KEYS 110 4", "ship HP"),
                ("OWNERS 15 1 2", "OWNERS 15 1 1", "owner"),
                ("OWNERS 40 1 2", "OWNERS 40 1 5", "owner"),
                ("SAMPLES 40 0 0 0 0", "SAMPLES 40 0 0 2 8", "passenger"),
                ("LIFE 40 0", "LIFE 40 2", "adult"),
                ("WORLD 40 11", "WORLD 40 0", "adult"),
                ("WORLD 40 11", "WORLD 40 12", "adult"),
                ("MAXHP 40 30", "MAXHP 40 60", "adult"),
                ("EXTRA 40 12 3 0 0 13", "EXTRA 40 12 3 0 0 12", "adult"),
                ("STATE 40 10.0", "STATE 40 10.5", "disagrees"),
                ("WORLD 40 11 12 1 0 87,", "WORLD 40 11 12 1 0 19,", "disagrees"),
                ("WORLD 40 11 12 1 0 87,", "WORLD 40 11 12 1 1 87,", "incomplete"),
                ("WORLD 40 11 12 1 0 87,", "WORLD 40 11 12 1 0 88,", "source changed")):
            self.reject(path, old, new, reason)

    def test_all_repeats_must_match_ship_adult_targets_and_applied_hp(self):
        row = "MINE_VIEW 40 4 2 1 15 1 19 10.0 -4 7 60 60"
        for old, new, reason in (
                ("40 4", "40 3", "identity"), ("2 1 15", "2 2 15", "identity"),
                ("15 1 19", "7 1 19", "identity"), ("15 1 19", "15 2 19", "identity"),
                ("19 ", "27 ", "identity"), ("10.0", "9.75", "position"),
                ("-4", "nan", "position"), ("60 60", "11 30", "ship HP")):
            self.reject("1/view.log", row, row.replace(old, new), reason)
        self.reject("1/view.log", row+"\n", "", "MINE_VIEW")
        self.reject("1/view.log", " 3 3 0 0\n", " 3 4 0 0\n", "adult target")
        self.reject("1/view.log", " 0 1 1 ", " 0 0 1 ", "placement")
        self.reject("1/view.log", "27.5 -4 7 0 60", "27.5 -4 7 1 60", "ship HP")
        self.reject("1/apply.log", "APPLY 40 4 14", "APPLY 40 4 60", "adult HP")
        self.reject("4/apply.log", "APPLY 40 2 12 11", "APPLY 40 2 12 12", "adult HP")
        self.reject("1/apply.log", "APPLY 40 4 14 12 1 1 1 0 0\n", "", "Unpaired")

    def test_local_camera_borrows_ship_on_every_pass(self):
        camera = "MINE_CAMERA 40 4 4 19"
        for bad in ("40 1 1 19", "40 4 1 19", "40 4 4 27", "41 4 4 19"):
            self.reject("1/camera.log", camera, "MINE_CAMERA "+bad, "Unpaired")
        self.reject("1/camera.log", camera+"\n", "", "Unpaired")
        self.reject("1/camera.log", "CAMERA 5 40", "CAMERA 6 40", "Invalid P4 camera")
        self.reject("1/camera.log", "40 4 15 0 15 1 4", "40 4 15 0 7 1 4", "local camera")
        self.reject("1/camera.log", "CAMERA 5 40 4 15 0 15 1 4\n"+camera+"\n", "", "Unpaired")

    def test_distinct_observers_commits_framebuffer_and_source_binding(self):
        self.reject("run.json", self.plan["world_sha256"], "0"*64, "source or window")
        self.reject("1/commit.log", "Mine_10 0", "Mine_10 1", "reconnect")
        self.reject("1/commit.log", "COMMIT 4 4", "COMMIT 3 4", "outside mounted")
        self.reject("1/gl.log", "32x32", "60x32", "WGL")
        self.reject("1/frames", "1370 hash mode=9", "1370 hash mode=8", "gameplay")
        (self.root/"4/commit.log").write_bytes((self.root/"1/commit.log").read_bytes())
        with self.assertRaisesRegex(ValueError, "Duplicate native seat"):
            self.verify()

    def test_no_frozen_disjoint_or_repeat_only_credit(self):
        frozen = {t: r._replace(targets=self.ride[15].targets) for t, r in self.ride.items()}
        with self.assertRaisesRegex(ValueError, "travel"):
            view.travel(frozen, frozen)
        for stamps, reason in ((lambda s: [40]*40, "distinct"),
                               (lambda s: range(20, 60) if s == 4 else range(65, 110), "shared")):
            observers(self.root, self.plan, stamps)
            with self.assertRaisesRegex(ValueError, reason):
                self.verify()

    def test_replay_never_rewrites_owners_to_fit_observers(self):
        async def relay(work, port, *, ready, route, capacity):
            self.assertEqual((route.record, port, capacity), (b"LEVEL 4 Mine_10\n", 0, 4))
            (work/"presence.txt").write_text("15 1 2 3 5")
            ready(49163)
            await asyncio.Event().wait()

        with tempfile.TemporaryDirectory() as work, tempfile.TemporaryDirectory() as out, \
                patch.object(view.server, "serve", relay), patch.object(view.host, "stop_engine"), \
                patch.object(view.wgl, "launch", return_value=Mock(**{"poll.return_value": None})) as launch:
            with self.assertRaisesRegex(ValueError, "Relay owners changed"):
                asyncio.run(view.replay(Path(work), Path(out), self.plan, self.packets))
            self.assertEqual(launch.call_count, 4)
            self.assertFalse((Path(work)/"world.txt").exists())


if __name__ == "__main__":
    unittest.main()
