"""Synthetic, disposable reader fixtures. No game, listener, or earned writes."""
import asyncio
from contextlib import contextmanager
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from qa import lake_controls as controls, lake_scene_view as view
from qa.test_lake_scene_view import draws, fixture, write


PORT = 49154
# Synthetic load with the 24/87/39 frame relative skew seen in 0ler4hyq,
# rounded to the fixture's two-tick send cadence.
FIRST = {1: 1510, 2: 1534, 3: 1598, 4: 1550}


class DirectRelay(unittest.TestCase):
    # Shape of a timed WGL connection: rejected startup, idle timeout,
    # JumpEdges, one coalesced idle send, transfer and final revocation.
    events = (
        "RECV 1 2 2 1 0 0 0 STALE",
        "COMMIT 2 2 2 1 0 0 0 STALE",
        "COMMIT 350000001 2 2 0 0 0 0 EXPIRED",
        "RECV 400000000 2 2 2 2 2217 2217 OK",
        "COMMIT 401000000 2 2 2 2 2217 2 OK",
        "RECV 420000000 2 2 3 22 2219 2218 OK",
        "COMMIT 421000000 2 2 3 22 2219 2 EDGE",
        "RECV 480000000 2 2 4 22 2222 2222 OK",
        "COMMIT 481000000 2 2 4 22 2222 2 OK",
        "RECV 540000000 2 2 5 0 2226 2225 OK",
        "COMMIT 541000000 2 2 5 0 2226 2 OK",
        "RECV 600000000 2 2 6 0 3930 3930 STALE",
        "COMMIT 601000000 2 2 6 0 3930 0 STALE",
        "RECV 610000000 2 2 7 0 3934 3930 STALE",
        "RECV 620000000 2 2 8 0 3934 3934 OK",
        "COMMIT 621000000 2 2 8 0 3934 2 OK",
        "RECV 700000000 2 2 9 0 5274 5274 OK",
        "COMMIT 701000000 2 2 9 0 5274 2 OK",
        "COMMIT 702000000 2 2 9 0 5274 0 STALE",
        "RECV 710000000 2 2 10 0 5274 5274 STALE",
        "COMMIT 711000000 2 2 10 0 5274 0 STALE",
    )

    def read(self, lines, last=5274):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            write(path/"relay.input.log", lines)
            return controls.receives(path, "1 2 3 4".split(), last)

    def test_press_and_stale_sources_survive_cleanup_without_new_acks(self):
        received, commits = self.read(self.events)
        self.assertEqual(received[2][3], (2218, 22, 2219))
        self.assertEqual(commits[2, 3], (2219, 2, 22))
        self.assertEqual(received[2][7], (3930, 0, 3934))
        self.assertEqual(commits[2, 9], (5274, 2, 0))
        self.assertEqual(set(commits), {(2, n) for n in (2, 3, 4, 5, 8, 9)})
        self.assertEqual(self.read(self.events+("COMMIT 721000000 2 2 0 0 5274 0 CLOSED",)),
                         (received, commits))

    def test_latched_press_over_jump_release_uses_original_sequence(self):
        lines = list(self.events)
        lines[7:9] = ["RECV 420500000 2 2 4 6 2219 2219 OK", "COMMIT 481000000 2 2 4 6 2222 2 OK"]
        lines[6], lines[7] = lines[7], lines[6]
        received, commits = self.read(lines)
        self.assertEqual((received[2][3][0], commits[2, 3], commits[2, 4]),
                         (2218, (2219, 2, 22), (2222, 2, 6)))
        lines[6] = lines[6].replace("4 6", "4 8")
        lines[8] = lines[8].replace("4 6", "4 8")
        with self.assertRaises(RuntimeError):
            self.read(lines)

    def test_missing_receipt_press_held_or_release_write(self):
        for i in (3, 4, 5, 6, 8, 10, 17):
            with self.subTest(drop=i), self.assertRaises(RuntimeError):
                self.read(self.events[:i]+self.events[i+1:])
        with self.assertRaises(RuntimeError):
            self.read(self.events[:9])

    def test_expiry_uses_one_windows_quantum_only_for_neutral(self):
        lines = list(self.events)
        for elapsed in (347958800, 334375000):
            lines[2] = f"COMMIT {1+elapsed} 2 2 0 0 0 0 EXPIRED"
            self.assertEqual(self.read(lines), self.read(self.events))
        lines[2] = "COMMIT 334375000 2 2 0 0 0 0 EXPIRED"
        with self.assertRaisesRegex(RuntimeError, "neutral cleanup"):
            self.read(lines)
        lines = list(self.events[:5]) + ["COMMIT 747958800 2 2 0 0 2218 0 EXPIRED"]
        with self.assertRaisesRegex(RuntimeError, "neutral cleanup"):
            self.read(lines)

    def test_native_idle_age_starts_on_first_read(self):
        def bind(mask=0, start=3, stop=17, gap=None, ack=3, expired=False):
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                frames, samples, keys, native = {}, {}, {}, []
                for t in range(1, stop+1):
                    read = t >= start and t != gap
                    frames[t] = dict(OWNERS="1234")
                    samples[t] = (1, 1) if read else (0, 0)
                    keys[t] = (mask if read else 0,)
                    if read:
                        age = 15 if expired and t == stop else min(14, t-start)
                        native.append(f"POLL {t} 1 1 1 {mask} {age} OK 0")
                    native.append(f"FRAME {t} {t}")
                write(root/"native.input.log", native)
                write(root/"relay.input.log", [
                    f"RECV 1 1 1 1 {mask} 1 1 OK", f"COMMIT 2 1 1 1 {mask} 1 1 OK",
                    f"RECV {stop} 1 1 2 0 {stop} {stop} OK", f"COMMIT {stop} 1 1 2 0 {stop} 1 OK"])
                row = SimpleNamespace(generation=1, sent={(6, 1): (mask, 1, 0), (6, 2): (0, stop, 1)},
                                      returned={1: ack})
                controls.bind(root, frames, keys, samples, {1: row})

        bind()
        for change in (dict(mask=1), dict(start=17, ack=17), dict(stop=18), dict(gap=16),
                       dict(ack=4), dict(expired=True)):
            with self.subTest(change=change), self.assertRaisesRegex(RuntimeError, "stale or unbound"):
                bind(**change)

    def test_neutral_exceptions_cannot_approve_bad_gameplay(self):
        for i, old, new in (
                (2, "350000001", "310000001"), (2, "EXPIRED", "CLOSED"), (2, "0 0 0 0", "0 1 0 0"),
                (4, "OK", "EDGE"), (5, "2218 OK", "2220 OK"), (5, "2218 OK", "2216 OK"),
                (5, "2218 OK", "2218 STALE"), (6, "2 EDGE", "3 EDGE"), (6, "22", "16"),
                (6, "421000000", "419000000"), (8, "OK", "EDGE"), (10, "2 OK", "0 STALE"),
                (11, "6 0", "6 1"), (12, "0 STALE", "2 OK"), (14, "8 0", "9 0"),
                (15, "2 2 8", "2 3 8"), (18, "9 0", "9 1"), (18, "0 STALE", "2 OK")):
            lines = list(self.events)
            self.assertIn(old, lines[i])
            lines[i] = lines[i].replace(old, new)
            with self.subTest(index=i, new=new), self.assertRaises(RuntimeError):
                self.read(lines)
        for last in (5273, 5275):
            with self.subTest(last=last), self.assertRaises(RuntimeError):
                self.read(self.events, last)
        with self.assertRaises(RuntimeError):
            self.read(self.events[:19]+self.events[18:])


def journals(folder):
    """Five holds; every second guest step sent and echoed two ticks later."""
    logs = folder/"logs"
    logs.mkdir()
    time = view.Timeline(1, 1, 243, 612, 1, controls.TICKS)
    frames, relay, native, axes = {}, [], [], []
    sent = {s: [] for s in view.SEATS}
    samples = {s: [] for s in view.SEATS}
    x = [0.]*4
    for t in range(1, time.last+1):
        source = t-t%2-2
        seq = (source-630)//2+1
        masks, receipts = [], []
        for seat in view.SEATS:
            mask = next((key for s, key, flip, width in controls.PLAN if s == seat and
                         flip-FIRST[seat]+30 <= source < flip-FIRST[seat]+30+width), 0)
            masks.append(str(mask))
            receipts.extend([str(seat), str(seq)] if seq > 0 else ["0", "0"])
            if seq <= 0:
                continue
            if not t % 2:
                relay.extend([f"RECV {t} {seat} {seat} {seq} {mask} {source} {source} OK",
                              f"COMMIT {t} {seat} {seat} {seq} {mask} {source} {seat} OK"])
                sent[seat].extend([f"SENT {seq} {mask} {source} {source-30} 5 {seat}",
                                   f"ACK {seq} {t} {t-30} {seq} 5 {seat}"])
            samples[seat].append(f"SAMPLE {t} {seat} {seq}")
            native.append(f"POLL {t} {seat} {seq} {seat} {mask} {t%2} OK 0")
            if mask:
                x[seat-1] += .1 if mask == 1 else -.1
                axes.append(f"HEADING1 {t} {seat} {seat} Bast_20 {mask} {seat} {seq} 1 1 0")
        native.append(f"FRAME {t} {t}")
        frames[t] = dict(OWNERS="1 2 3 4".split(), STATE=f"{x[0]} 0 0 1 {x[1]} 0 0".split(),
                         EXTRA=f"12 {x[2]} 0 0 12 30 {x[3]} 0 0 12 30".split(), MAXHP=["30", "30"],
                         WORLD=["12", "12", "21", "0"], FLAGS="2 0 1 2 0 0 0".split(),
                         CELLS=["0"]*34+["37" if t > 612 else "5"]+["0"]*10,
                         KEYS=masks+["0"]*8, SAMPLES=receipts)
    write(logs/"relay.input.log", relay)
    write(logs/"native.input.log", native)
    write(logs/"test.heading.log", axes)
    for seat in view.SEATS:
        guest = folder/str(seat)
        fixture(guest, seat, time, frames)
        (guest/"keys").write_text(controls.keyboard(PORT, seat))
        write(logs/f"client-{seat}.sample.log", samples[seat])
        write(logs/f"client-{seat}.prediction.log", sent[seat])
        edges = []
        for driver, mask, flip, count in controls.PLAN:
            if driver == seat:
                step = flip-FIRST[seat]
                edges.extend([f"EDGE {step} 0 {mask} {step+30} 5 {seat}",
                              f"EDGE {step+count} {mask} 0 {step+30+count} 5 {seat}"])
        write(logs/f"client-{seat}.edge.log", edges)
        lines = []
        for line in draws(seat, time, frames):
            fields = line.split()
            if fields[0] == "PLAY":
                fields[12] = "1"
                fields[22:25] = map(str, view.pose(frames[int(fields[3])])[seat-1])
            lines.append(" ".join(fields))
        write(guest/"playback.log", lines)
        write(guest/"frames", [f"{i} hash mode=9 lvl=Menu" for i in range(FIRST[seat])] +
              [f"{FIRST[seat]+t-1} hash mode=9 lvl=Bast_20 actor.matrix=abcd" for t in frames])
        gl = []
        for path in list(guest.glob("shot-*.bmp")):
            flip = FIRST[seat]+int(path.stem.split("-")[1])
            gl.append(f"Frame {flip} context=00010001 dimensions=64x64")
            path.rename(guest/f"shot-{flip:04d}.bmp")
        write(guest/"gl.log", sorted(gl))
    return time, frames


class Controls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        cls.time, cls.frames = journals(cls.root)
        run = dict(mode=controls.MODE, port=PORT, build="oso1"+("-"+"0"*24)*3,
                   source=view.SOURCE.name, world=view.WORLD_SHA, entry=view.ENTRY_SHA)
        (cls.root/"run.json").write_text(json.dumps(run))
        cls.result = view.verify_windows(cls.root, run, cls.time, cls.frames, view.TRIGGER)

    def audit(self):
        return controls.controls(self.root, self.result, self.frames)

    @contextmanager
    def change(self, name, old, new):
        path = self.root/name
        good = path.read_text()
        self.assertIn(old, good)
        try:
            path.write_text(good.replace(old, new, 1))
            yield
        finally:
            path.write_text(good)

    def test_strict_four_windows_then_controls(self):
        with patch.object(view, "recording") as earned, \
                patch.object(view, "restart_timeline", return_value=(self.time, self.frames)) as restart:
            result = controls.verify(self.root)
        earned.assert_called_once_with()
        restart.assert_called_once_with(self.root, controls=True, ticks=controls.TICKS)
        self.assertEqual(result["native_release"], "observed")
        self.assertEqual(result["guest_input_control"], "observed")
        self.assertFalse(result["live_p2_trigger"])
        self.assertEqual([m["seat"] for m in result["moves"]], [1, 1, 2, 3, 4])
        self.assertEqual(result["moves"][0]["ticks"], [722, 757])
        self.assertEqual(result["moves"][-1]["release_seq"], 330)
        self.assertTrue(all(move["neutral"] >= 45 for move in result["moves"]))

    def test_ordinary_restart_or_missing_cast_never_promoted(self):
        with self.change("run.json", controls.MODE, "restart"), self.assertRaisesRegex(RuntimeError, "restart"):
            controls.verify(self.root)
        with patch.object(view, "recording"), patch.object(view, "restart_timeline",
                return_value=(self.time, self.frames)), self.change("4/playback.log", "102 4 14 2 1", "102 6 14 2 1"), \
                self.assertRaises(RuntimeError):
            controls.verify(self.root)

    def test_unbound_keys_samples_axes_or_viewport(self):
        for name, old, new in (
                ("1/keys", "2200 2235 UP", "2200 2235 DOWN"),
                ("logs/client-1.edge.log", "690 0 1 720", "690 0 1 614"),
                ("logs/client-1.edge.log", "726 1 0", "725 1 0"),
                ("logs/client-1.edge.log", "720 5 1", "720 4 1"),
                ("logs/client-1.prediction.log", "SENT 46 1 720 690", "SENT 46 1 720 689"),
                ("logs/client-1.sample.log", "SAMPLE 722 1 46", "SAMPLE 722 2 46"),
                ("logs/client-1.prediction.log", "ACK 64 758 728 64 5 1\n", ""),
                ("logs/relay.input.log", "COMMIT 722 1 1", "COMMIT 722 1 2"),
                ("logs/relay.input.log", "RECV 722 1 1 46 1 720 720", "RECV 722 1 1 46 1 720 710"),
                ("logs/native.input.log", "POLL 722 1 46 1 1", "POLL 722 1 45 1 1"),
                ("logs/test.heading.log", "722 1 1 Bast_20", "722 1 2 Bast_20"),
                ("4/playback.log", "1000 4 Bast_20 1003 0 102 2 4 2 1", "1000 4 Bast_20 1003 0 102 2 4 2 0")):
            with self.subTest(name=name, old=old), self.change(name, old, new), \
                    self.assertRaises((ValueError, RuntimeError)):
                self.audit()

    def test_missing_steering_stale_sample_and_competing_driver(self):
        with self.change("logs/test.heading.log", (self.root/"logs/test.heading.log").read_text(),
                         "HEADING1 722 1 1 Bast_20 1 1 46 1 1 0\n"), self.assertRaisesRegex(RuntimeError, "steering"):
            self.audit()
        for name, field, value in (("SAMPLES", 1, "45"), ("KEYS", 2, "1"), ("STATE", 4, "1")):
            f = self.frames[722]
            values = f[name].copy()
            values[field] = value
            with self.subTest(name=name), patch.dict(f, {name: values}), self.assertRaises((RuntimeError, ValueError)):
                self.audit()

    def test_same_direction_drift_and_missing_neutral_return(self):
        changed = {}
        for t in range(820, self.time.last+1):
            frame = self.frames[t]
            state = frame["STATE"].copy()
            state[0] = str(7.2-float(state[0]))
            changed[t] = dict(frame, STATE=state)
        with patch.dict(self.frames, changed), patch.object(controls, "local_draws", side_effect=lambda g, s, r:
                {t: view.pose(f)[s-1] for t, f in self.frames.items() if t >= r}), \
                self.assertRaisesRegex(RuntimeError, "opposing"):
            self.audit()
        with patch.dict(self.result["shared_native_release"], first=675), self.assertRaisesRegex(RuntimeError, "edge"):
            self.audit()

    def test_motion_outside_the_held_window_is_not_local_control(self):
        original = controls.local_draws

        def frozen(guest, seat, ready):
            poses = original(guest, seat, ready)
            if seat == 3:
                for t in range(1052, 1082):
                    poses[t] = poses[1051]
            return poses

        with patch.object(controls, "local_draws", frozen), self.assertRaisesRegex(RuntimeError, "static local"):
            self.audit()

    def test_runtime_arguments_and_journals_are_private(self):
        async def fake(folder, work, packets, *, ticks):
            self.assertIsNone(packets)
            self.assertEqual(ticks, 1620)
            self.assertEqual(os.environ["OSO_INPUT_AUDIT"], str(folder/"logs"))
            for seat in view.SEATS:
                view.launch(folder/str(seat), work, PORT, False, ticks=ticks)

        with tempfile.TemporaryDirectory() as tmp, patch.object(view, "session", fake), \
                patch.object(view.subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(view.subprocess, "Popen") as start:
            folder = Path(tmp)
            asyncio.run(controls.session(folder, folder))
            self.assertEqual(start.call_count, 4)
            for i, call in enumerate(start.call_args_list, 1):
                cmd, = call.args
                env = call.kwargs["env"]
                path = Path(cmd[cmd.index("--input")+1])
                self.assertEqual(path, folder/str(i)/"keys")
                self.assertEqual(path.read_text(), controls.keyboard(PORT, i))
                connect = 850+120*(i-1)
                self.assertIn(f"{connect} {connect+5} ENTER\n", path.read_text())
                self.assertEqual(env["OSO_CAPTURE_AT"].split(",")[-1], "2370")
                self.assertEqual(cmd[cmd.index("--frames")+1], "3620")
                self.assertIn("runtime.py", cmd)
                self.assertIn("--gl3", cmd)
                self.assertFalse(env["OSO_INPUT_AUDIT"])
                for key in ("edge", "prediction", "sample"):
                    self.assertEqual(Path(env[f"OSO_{key.upper()}_LOG"]), folder/"logs"/f"client-{i}.{key}.log")


if __name__ == "__main__":
    unittest.main()
