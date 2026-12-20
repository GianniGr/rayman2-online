"""Offline only. No game, listener, or modification of earned evidence."""
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from net.progress import Progress
from qa import lake_scene_view as view


def write(path, lines):
    path.write_text("".join(line+"\n" for line in lines), encoding="ascii")


def bitmap(ink, seed):
    data = bytearray(54)
    data[:2] = b"BM"
    pixels = bytearray((i+seed) % 256 for i in range(64*64*4))
    struct.pack_into("<I", data, 2, 54+len(pixels))
    struct.pack_into("<IIiiHHI", data, 10, 54, 40, 64, 64, 1, 32, 0)
    if ink:
        for y in range(56, 59):
            start = y*256+64
            pixels[start:start+128] = b"\x83\xe0\xff\xff"*32
    return data+pixels


def draws(seat, time, ticks):
    """Synthetic P63 traversals; the camera already runs I9 during entry."""
    for frame, t in enumerate(ticks, 1):
        locked = time.scene(t)
        state = 6 if t < time.begin else 4 if locked else 2
        token = time.token if locked else 0
        camera_i = 9 if t < time.release+2 else 1
        hero = 2 if t < time.begin+56 else 14 if locked else 4
        yield (f"PLAY {frame} 5 {t} {seat} Bast_20 {frame+3} {token} 102 {state} {hero} 2 0 "
               f"{t} 1 2 0 1 0 0 0 1 90 0 1 {camera_i}")
        if t % 3 == 0:
            yield f"CAST {frame} 103 36 51 0 114 {frame % 23} 90 0 1"
            yield f"DONE {frame} 1"
        else:
            yield f"DONE {frame} 0"


def fixture(guest, seat, time, frames):
    guest.mkdir()
    replay = time.first < time.arrival
    write(guest/"menu", ["1 OSO:JoinGame 0", "2 join-title 0", "3 OSO:Join 127.0.0.1 49154 OK",
                         "4 start-session 0"] + (["4 Learn_31 0", "5 campaign-level 0"] if replay else [])
          + ["5 Bast_20 0"])
    write(guest/"commit.log", [f"COMMIT {t} {seat} {time.level(t)} 0"
                               for t in frames if t == time.first or not t % 15])
    camera, applied, targets, votes, hud = [], [], [], [], ["VIEWPORT 1 800 600"]
    ordinal = 0
    for n, t in enumerate(frames, 1):
        applies = frames[t]
        health = view.hp(applies)
        count = applies["WORLD"][2]
        applied.append(f"APPLY {t} {seat} {health[seat-1]} {health[0 if seat == 2 else 1]} {count} 17 11 0 0")
        mode = "0 3 0" if time.scene(t) else f"15 1 {seat}"
        camera.append(f"CAMERA {4+int(t >= time.arrival)} {t} {seat} 15 0 {mode}")
        if time.scene(t):
            votes.append(f"PROMPT {t} {seat} {time.token} 15 0 0")
            hud.append(f"HUD {n} 0 -1 0 200 30 400 45 CANNOT SKIP")
        else:
            ordinal += 1
            s, e = applies["STATE"], applies["EXTRA"]
            targets += [f"VIEW {ordinal} {seat} 0 1 1 {' '.join(s[:3]+s[4:])}",
                        f"VIEW_EXTRA {ordinal} 3 {' '.join(e[1:4])}", f"VIEW_EXTRA {ordinal} 4 {' '.join(e[6:9])}"]
    for name, lines in (("camera", camera), ("apply", applied), ("view", targets),
                        ("vote", votes), ("hud", hud)):
        write(guest/(name+".log"), lines)
    for name in ("FLAGS", "CELLS"):
        write(guest/name, [f"{name} {t} {' '.join(f[name])}" for t, f in frames.items()])
    write(guest/"frames", [f"{n} hash mode=9 lvl={time.level(t)} actor.matrix=abcd" for n, t in enumerate(frames)])
    flips = [150, 820, 1010, 1300] if replay else [150, 300, 490, 780]
    write(guest/"gl.log", [f"Frame {n} context=00010001 dimensions=64x64" for n in flips])
    for n in flips:
        (guest/f"shot-{n:04d}.bmp").write_bytes(bitmap(n in flips[1:3], n))
    write(guest/"playback.log", draws(seat, time, range(time.arrival, time.last+1)))


def windows(root, time, frames):
    run = dict(port=49154, mode="replay" if time.first < time.arrival else "restart",
               build="oso1"+("-"+"0"*24)*3, source=view.SOURCE.name, world=view.WORLD_SHA, entry=view.ENTRY_SHA)
    (root/"run.json").write_text(json.dumps(run))
    for i, seat in enumerate((4, 2, 3, 1), 1):
        fixture(root/str(i), seat, time, frames)


class Windows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        time = view.Timeline(3367, 3887, 4129, 4498, 3887, 4876)
        frames = {t: dict(STATE=["1", "2", "3", "1", str(t), "5", "6"],
                          EXTRA="12 7 8 9 13 30 10 11 12 14 30".split(), MAXHP=["30", "30"],
                          WORLD=["11", "12", "21", "0"], FLAGS="2 0 1 2 0 0 0".split(),
                          CELLS=["0"]*34+["37" if t > 4498 else "5"]+["0"]*10)
                  for t in range(3367, 4877)}
        cls.source = time, frames, []
        windows(cls.root, time, frames)

    def test_four_distinct_windows_and_release_not_a_cast_verdict(self):
        result = view.verify(self.root, self.source, receipt_only=True)
        self.assertEqual(result["local_cast_and_camera_playback"], "unmeasured")
        self.assertEqual(result["native_release"], "unmeasured")
        self.assertNotIn("playback", result["seats"][4])
        self.assertEqual(result["shared"]["released"]["first"], 4498)

    def test_four_windows_playback_and_native_release_not_input(self):
        result = view.verify(self.root, self.source)
        self.assertEqual(set(result["seats"]), {1, 2, 3, 4})
        self.assertEqual(result["shared"]["overlap"]["ticks"], 57)
        self.assertEqual(result["seats"][4]["wgl"]["vote"], [820, 1010])
        self.assertEqual(result["local_cast_and_camera_playback"], "observed")
        self.assertEqual(result["shared_playback"], dict(ticks=369, first=4129, last=4497))
        self.assertEqual(result["shared_native_release"]["first"], 4500)
        for seat in result["seats"].values():
            self.assertEqual(seat["playback"]["distinct_cast_poses"], 23)
            self.assertEqual(seat["playback"]["cast_ticks"], 123)
            self.assertEqual([a["tick"] for a in seat["playback"]["cast_examples"]], [4131, 4134, 4137])
        self.assertEqual(result["guest_input_control"], "untested")
        self.assertFalse(result["live_p2_trigger"])

    def test_guest_launch_environments_are_private(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(view.subprocess, "Popen") as launch, \
                patch.object(view.subprocess, "CREATE_NO_WINDOW", 0, create=True):
            root = Path(tmp)
            for i in view.SEATS:
                guest = root/str(i)
                view.launch(guest, root, 49154, i % 2 == 0)
                self.assertEqual(launch.call_args.kwargs["env"]["OSO_SCENE_RECEIPT"], str(guest/"playback.log"))

    def test_missing_or_truncated_window_cannot_be_promoted_from_receipts(self):
        path = self.root/"4"/"playback.log"
        good = path.read_bytes()
        try:
            path.unlink()
            with self.assertRaisesRegex(RuntimeError, "P1 missing OSO_SCENE_RECEIPT"):
                view.verify(self.root, self.source)
            path.write_bytes(good.rsplit(b"DONE ", 1)[0])
            with self.assertRaisesRegex(ValueError, "scene receipt"):
                view.verify(self.root, self.source)
            receipt = view.verify(self.root, self.source, receipt_only=True)
            self.assertEqual(receipt["local_cast_and_camera_playback"], "unmeasured")
        finally:
            path.write_bytes(good)

    def test_each_draw_must_match_one_audited_pass(self):
        time, frames, _ = self.source
        path = self.root/"1"/"playback.log"
        good = path.read_text()
        for old, new, error in (
                ("5 3887 4 Bast_20", "5 3887 2 Bast_20", "identity"),
                ("5 3887 4 Bast_20", "4 3887 4 Bast_20", "identity"),
                ("5 3887 4 Bast_20", "5 3886 4 Bast_20", "identity"),
                ("3887 102 4", "1 102 4", "token"),
                ("0 102 2", "3887 102 2", "token"),
                ("3887 102 4", "3887 106 4", "scene receipt"),
                ("5 4212 4", "5 4211 4", "unpaired")):
            with self.subTest(old=old, new=new), tempfile.TemporaryDirectory() as tmp:
                sample = Path(tmp)/"draws"
                sample.write_text(good.replace(old, new, 1))
                with self.assertRaisesRegex((RuntimeError, ValueError), error):
                    view.playback(sample, 4, 5, time, set(frames), list(frames))

    def test_lock_alone_static_unknown_or_wrong_cast_and_unreleased_movie(self):
        time, frames, _ = self.source
        for change, error in (
                ({"state": 6}, "#102 I4"), ({"state": 0}, "#102 I4"),
                ({"camera_i": 1}, "camera #2 I9"), ({"camera_x": 1}, "static movie"),
                ({"axis_y": 0}, "viewport basis"),
                ({"native": 1}, "coverage"), ({"anim": 1}, "#103 animation"),
                ({"clip": -1, "anim": -1}, "#103 animation"),
                ({"family": 37}, "#103 animation"), ({"slot": 4}, "#103 animation"),
                ({"slot": 3}, "extra avatar"), ({"after": 4}, "outside lock"),
                ({"after": 0}, "native release"), ({"after_camera": 9}, "native release"),
                ({"after_hero": 14}, "native release")):
            with self.subTest(change=change), tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp)/"draws"
                lines = []
                for line in draws(4, time, range(time.arrival, time.last+1)):
                    fields = line.split()
                    if fields[0] == "PLAY":
                        tick = int(fields[3])
                        indices = {"native": 6}
                        if time.scene(tick):
                            indices.update(state=9, camera_i=25, camera_x=13, axis_y=17)
                        elif tick >= time.release:
                            indices.update(after=9, after_camera=25, after_hero=10)
                    elif fields[0] == "CAST" and time.scene(tick):
                        indices = dict(anim=7, clip=6, family=3, slot=5)
                    else:
                        indices = {}
                    for name, value in change.items():
                        if name in indices:
                            fields[indices[name]] = str(value)
                    lines.append(" ".join(fields))
                write(path, lines)
                with self.assertRaisesRegex(RuntimeError, error):
                    view.playback(path, 4, 5, time, set(frames), list(frames))

    def test_controller_leaves_active_root_before_camera_return(self):
        time, frames, _ = self.source
        ticks = list(range(time.arrival, time.last+1))
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"draws"
            for gap in (False, True):
                lines = []
                for line in draws(4, time, ticks):
                    fields = line.split()
                    if fields[0] == "PLAY":
                        tick = int(fields[3])
                        if tick > time.release or (gap and tick == time.release-1):
                            fields[9] = "0"
                    lines.append(" ".join(fields))
                write(path, lines)
                if gap:
                    with self.assertRaisesRegex(RuntimeError, "native release edge"):
                        view.playback(path, 4, 5, time, set(frames), ticks)
                else:
                    report, _, released = view.playback(path, 4, 5, time, set(frames), ticks)
                    self.assertEqual(report["controller_release"], time.release)
                    self.assertEqual(min(released), time.release+2)

    def test_repeated_draws_and_unpaired_cast_samples_cannot_supply_motion(self):
        time, frames, _ = self.source
        # Plenty of animated draws, but just one corroborated tick with #103.
        ticks = [t for t in frames if t >= time.arrival and (t % 3 or t == 4200)]
        ticks += [4200]*60
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"draws"
            write(path, draws(4, time, sorted(ticks)))
            with self.assertRaisesRegex(RuntimeError, "#103 animation"):
                view.playback(path, 4, 5, time, set(frames), ticks)
            with self.assertRaisesRegex(RuntimeError, "#103 animation"):
                view.playback(self.root/"1"/"playback.log", 4, 5, time, set(ticks), list(frames))

    def test_disjoint_viewport_samples_do_not_prove_shared_playback(self):
        time, frames, _ = self.source
        path = self.root/"2"/"playback.log"
        good = path.read_bytes()
        try:
            for i in (0, 1):
                guest = self.root/str(i+1)
                ticks = [t for t in frames if t >= time.arrival and t % 2 == i]
                write(guest/"playback.log", draws((4, 2)[i], time, ticks))
            with self.assertRaisesRegex(RuntimeError, "shared native movie"):
                view.verify(self.root, self.source)
        finally:
            write(self.root/"1"/"playback.log", draws(4, time, range(time.arrival, time.last+1)))
            path.write_bytes(good)

    def test_one_wrong_window_defeats_other_three(self):
        for name, old, new, error in (
                ("menu", "campaign-level", "campaign-retry", "load sequence"),
                ("commit.log", "3885 4 Learn_31", "3885 4 Bast_20", "commit"),
                ("commit.log", "3900 4 Bast_20 0", "3900 4 Bast_20 1", "commit"),
                ("camera.log", "5 4129 4 15 0 0 3 0", "5 4129 4 15 0 15 1 4", "during scene"),
                ("camera.log", "5 4498 4 15 0 15 1 4", "5 4498 4 15 0 0 3 0", "local camera"),
                ("camera.log", "5 4212 4", "6 4212 4", "epoch"),
                ("apply.log", "4140 4 14", "4140 4 11", "APPLY"),
                ("view.log", "3 3697 5 6", "3 3696 5 6", "targets"),
                ("vote.log", "4140 4 3887", "4140 4 1", "token"),
                ("vote.log", "4140 4 3887 15", "4140 4 3887 7", "token"),
                ("hud.log", "CANNOT SKIP", "SKIP ENTER TO VOTE 0 OF 4", "HUD"),
                ("hud.log", "HUD 800 ", "HUD 800 1 12 30 12 12 120 18 Guest\nHUD 800 ", "nameplate"),
                ("CELLS", "4499 0", "4499 1", "CELLS"),
                ("frames", "820 hash mode=9 lvl=Bast_20", "820 hash mode=9 lvl=Learn_31", "map sequence"),
                ("gl.log", "Frame 820 ", "Frame 821 ", "flip")):
            path = self.root/"1"/name
            good = path.read_text()
            with self.subTest(name=name, old=old):
                self.assertIn(old, good)
                try:
                    path.write_text(good.replace(old, new, 1))
                    with self.assertRaisesRegex(RuntimeError, error):
                        view.verify(self.root, self.source)
                finally:
                    path.write_text(good)

    def test_loading_swaps_do_not_advance_hud(self):
        guest = self.root/"1"
        log = guest/"gl.log"
        original = log.read_text()
        # Backbuffer n was drawn after HUD n-24; extra swaps occurred at load.
        mapped = "".join(f"CaptureHUD {n} {n-24}\n" for n in (150, 820, 1010, 1300))
        try:
            log.write_text(original+mapped)
            view.verify(self.root, self.source)
            for bad, reason in ((mapped.replace("820 796", "820 710"), "Backbuffer"),
                                (mapped.replace("CaptureHUD 820 796\n", ""), "Unpaired"),
                                (mapped+mapped, "reversed")):
                log.write_text(original+bad)
                with self.assertRaisesRegex(RuntimeError, reason):
                    view.verify(self.root, self.source)
        finally:
            log.write_text(original)

    def test_no_vote_no_pixels_static_movie_or_stale_overlay(self):
        for name, replacement, error in (
                ("vote.log", b"", "HUD/token"),
                ("shot-0820.bmp", bitmap(False, 820), "on-screen vote"),
                ("shot-1010.bmp", bitmap(True, 820), "WGL transfer"),
                ("shot-1300.bmp", bitmap(True, 1300), "Stale vote"),
                ("shot-1300.bmp", b"BM", "Malformed")):
            path = self.root/"1"/name
            good = path.read_bytes()
            with self.subTest(error=error):
                try:
                    path.write_bytes(replacement)
                    with self.assertRaisesRegex(RuntimeError, error):
                        view.verify(self.root, self.source)
                finally:
                    path.write_bytes(good)

    def test_duplicate_seat_and_disjoint_reads(self):
        with patch.object(view, "joined", return_value=(4, 3367)), self.assertRaisesRegex(RuntimeError, "Duplicate"):
            view.verify(self.root, self.source)
        time, frames, _ = self.source
        for edge in (3697, 4129, 4186, 4498):
            seen = set(frames)-set(range(edge, edge+23))
            with self.subTest(edge=edge), self.assertRaisesRegex(RuntimeError, "coverage"):
                view.coverage(seen, time)


@unittest.skipUnless((view.SOURCE/"start.json").is_file(), "Private lake ancestry unavailable")
class Earned(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.time, cls.frames, cls.packets = view.recording()

    def test_earned_packets_and_exact_map_boundary(self):
        self.assertEqual(self.time, view.Timeline(3367, 3887, 4129, 4498, 3887, 4876))
        self.assertEqual(len(self.packets), 1510)
        self.assertIn(b"".join(self.packets), view.one_file(view.SOURCE, "*.world.log").read_bytes())
        route = view.Transfer()
        for tick, expected in ((3886, b"LEVEL 3367 Learn_31 10 1 2\n"), (3887, b"LEVEL 3887 Bast_20 11 1 2\n")):
            route.observe(b"LIFE", tick, self.packets[tick-3367].splitlines()[0])
            self.assertEqual(route.record, expected)

    def test_host_token_gap_early_word_and_gate_rejected(self):
        trace = sorted(view.SOURCE.glob("*.trace"))[1]
        for t, key, values in ((4211, "SCENE", ["0"]), (4498, "SCENE", ["3887"]),
                               (4201, "EGATE", ["1"]), (4497, "CELLS", self.frames[4499]["CELLS"])):
            with self.subTest(t=t), patch.dict(self.frames[t], {key: values}), self.assertRaises(RuntimeError):
                view.opening(trace, self.frames, 3887)

    def test_private_cold_entry_uses_actual_checkpoint_selector(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            view.stage(folder)
            work = folder/"work"
            work.mkdir()
            save = folder/"campaign.json"
            game, entry, _, _ = view.hub.saved(folder)
            slot = Progress.for_campaign(save, 7)
            cp = view.host.Checkpoints(work, game.level, campaign_path=save, campaign_id=game.campaign_id)
            self.assertIsNone(cp.request_resume(slot))
            self.assertEqual((work/"checkpoint-state.entry").read_bytes(), entry)
            self.assertFalse((work/"restore.txt").exists())
            view.campaign_files(folder)
            slot.entry.write_bytes(entry[:-1])
            with self.assertRaisesRegex(RuntimeError, "campaign files"):
                view.campaign_files(folder)

    def test_restart_requires_fresh_clock_and_exact_application(self):
        # Isolated parser fixture derived from the arrival, not a replay or a live restart.
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            view.stage(folder)
            logs = folder/"logs"
            logs.mkdir()
            entry = view.hub.saved(folder)[1]
            (folder/"checkpoint-state.entry").write_bytes(entry)
            write(folder/"checkpoint.log", ["ENTRY Bast_20 PLAYER"])
            write(folder/"host.txt", ["CAMPAIGN 7 Bast_20 1", "Session complete"])
            native = [l for l in (view.SOURCE/"final/game.log").read_text().splitlines()
                      if " mode=9 lvl=Bast_20 " in l]
            write(folder/"game.log", native+[native[-1]]*(1200-len(native)))
            trace = sorted(view.SOURCE.glob("*.trace"))[1].read_text()
            # #106 describes entry, not playback. No entry edges are needed here.
            write(logs/"test.trace", [l.replace(" 102 3887", " 102 1") for l in trace.splitlines()
                                      if not l.startswith("ENTRY ") and "Bast_20 106 " not in l])
            write(logs/"test.interaction.log", [f"LEVEL {t} {t} Bast_20" for t in range(1, 1201)])
            journal = logs/"test.world.log"
            with journal.open("w") as out:
                for t in range(1, 1201):
                    f = self.frames[3886+min(t, 630)].copy()
                    f["SCENE"] = ["1" if 243 <= t < 612 else "0"]
                    for kind, body in f.items():
                        print(kind, t, *body, file=out)
                        if kind == "OWNERS" and 243 <= t < 612:
                            print("MOVIE", t, 1, 102, 243, file=out)
            clock, frames = view.restart_timeline(folder)
            self.assertEqual(clock, view.Timeline(1, 1, 243, 612, 1, 1200))
            windows(folder, clock, frames)
            result = view.verify(folder, (self.time, self.frames, self.packets))
            self.assertEqual(result["observed_maps"], ["Bast_20"])
            self.assertEqual(result["shared_playback"]["first"], 243)
            self.assertEqual(result["shared_native_release"]["first"], 614)
            valid = journal.read_text()
            journal.write_text(valid.replace("MOVIE 243 1 102 243\n", ""))
            with self.assertRaisesRegex(RuntimeError, "native movie at 243"):
                view.restart_timeline(folder)
            journal.write_text(valid)
            write(folder/"checkpoint.log", ["REJECT Bast_20 PLAYER", "ENTRY Bast_20 PLAYER"])
            with self.assertRaisesRegex(RuntimeError, "fallback"):
                view.restart_timeline(folder)
            write(folder/"checkpoint.log", ["ENTRY Bast_20 PLAYER"])
            (logs/"test.trace").write_text(trace)
            with self.assertRaisesRegex(RuntimeError, "token"):
                view.restart_timeline(folder)


if __name__ == "__main__":
    unittest.main()
