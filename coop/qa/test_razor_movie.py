"""Disposable P140 movie/ride fixtures only. No engine or recording directories."""
from contextlib import contextmanager, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import razor_flight as flight, razor_intermission as ri, razor_restart as restart
from qa import test_razor_flight as ride


P, E, Q = 5383, 5454, 5457
OPEN = "AUTO 5383 SCENE 51 9\n"
CLOSE = "AUTO 5457 END_SCENE 51 9\n"


def fixture(folder):
    """Move the P89 synthetic mount up to restoration, while #20 is still I24."""
    with patch.object(ride, "QUEUE", Q):
        ride.fixture(folder, False)
    trace = folder/"a.trace"
    text = trace.read_text().replace("EDGE 5464 Rhop_10 24", "EDGE 5457 Rhop_10 24")
    text = text.replace("EDGE 5012 ", "EDGE 5007 Rhop_10 1 0 0 0 10 2\nEDGE 5012 ")
    text = text.replace("EDGE 5384 ", OPEN+"EDGE 5384 ")
    text = text.replace("EDGE 5454 Rhop_10 51", "EDGE 5454 Rhop_10 1 0 0 0 2 10\n"
                        "EDGE 5454 Rhop_10 1 0 0 1 4 14\nEDGE 5454 Rhop_10 51")
    text = text.replace("EDGE 5459 Rhop_10 20 16 19 0 24 6\n",
                        "EDGE 5455 Rhop_10 1 0 0 0 10 2\nEDGE 5455 Rhop_10 1 0 0 1 14 4\n"
                        "EDGE 5457 Rhop_10 1 0 0 1 4 2\nEDGE 5457 Rhop_10 1 0 0 0 2 10\n")
    trace.write_text(text.replace("EDGE 5489 Rhop_10 20 16 19 0", CLOSE+
                     "EDGE 5459 Rhop_10 20 16 19 0 24 6\nEDGE 5489 Rhop_10 20 16 19 0"))
    watch = folder/"a.trace.ai"
    calls = watch.read_text().replace("5464 24 2", "5457 24 2").splitlines()
    for site, names in [
            ("5382 18 1", ["ActivateObject"]),
            ("5383 51 1", ["ChangeOneCustomBit"]*2),
            ("5454 51 3", ["ActivateObject", "ChangeComport", "ChangeComportReflex"]+["ChangeOneCustomBit"]*2),
            ("5455 1 1", ["ChangeMyComportAndMyReflex"]),
            ("5457 24 2", ["ChangeComportReflex", "ChangeComport"])]:
        calls[:0] = [f"Rhop_10 {site} eProc_{op} -1" for op in names]
    for t in range(5470, 5473):
        calls += [f"Rhop_10 {t} 24 3 {op} -1" for op in (
            "eFunc_GetDeltaT", "eProc_RotatePersoAroundYwithOffset", "eProc_RotatePersoAroundZwithOffset")]
    calls.sort(key=lambda line: int(line.split()[1]))
    watch.write_text("\n".join(calls)+"\n")
    path = folder/"intermission.log"
    data = path.read_bytes()
    for t in range(P, Q):
        data = data.replace(b"FRAME %d 0 0 " % t, b"FRAME %d 9 51 " % t)
    path.write_bytes(data.replace(b"5383 BODY 51 1 1 1 0 1 15 39 46 0 ",
                                  b"5383 BODY 51 1 1 1 0 1 15 39 46 134217728 "))
    for path in [folder/"host.world.log", *folder.glob("peer-*.log")]:
        rows = path.read_bytes().splitlines(True)
        for i, line in enumerate(rows):
            if line.startswith((b"SAMPLE ", b"SAMPLES ", b"SCENE ")):
                kind, stamp, body = line.split(maxsplit=2)
                t = int(stamp)
                if kind == b"SCENE":
                    if P <= t < Q:
                        rows[i] = b"SCENE %d 9\n" % t
                elif 3 <= t < 5007 or P <= t < Q:
                    rows[i] = kind+b" "+stamp+b" 0"*len(body.split())+b"\n"
        data = b"".join(rows).replace(b",30,7,-449", b",37,7,-449")
        path.write_bytes(data.replace(b"13 7 -449 32767", b"13 7 -449 32766"))


class SharedMovie(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        fixture(cls.folder)
        cls.trace = (cls.folder/"a.trace").read_text()

    def window(self, trace):
        visit, = ri.parse_trace(trace.encode())
        return ri.movie_window(visit, shared_required=True)

    def test_strict_cli_and_installed_control(self):
        with redirect_stdout(StringIO()) as stdout:
            status = ri.main(["--shared-required", str(self.folder)])
        out = json.loads(stdout.getvalue())
        self.assertEqual(status, 0, out["missing"])
        self.assertTrue(out["shared_verified"] and out["handback_verified"])
        self.assertFalse(out["victory"] or out["campaign_completion"])
        self.assertEqual(out["observed"]["left_playback"], E)
        self.assertEqual(out["observed"]["movie"], dict(play=P, finish=E, ray_return=E+1,
                                                       board=Q, token=9, via=None))
        f = out["flight"]
        self.assertEqual((f["queued"], f["installed"], f["pilot"], f["owner"], f["passengers"]),
                         (Q, Q+1, 1, 1, 14))
        self.assertTrue(Q+1 < f["neutral"] < f["directional_sample"] == 5470 < f["release"])

    def test_via_wait(self):
        text = self.trace.replace("EDGE 5457 Rhop_10 1 0 0 1",
                                  "EDGE 5457 Rhop_10 24 17 22 0 1 21\nEDGE 5457 Rhop_10 1 0 0 1")
        self.assertEqual(self.window(text.replace("22 0 1 13", "22 0 21 13"))["via"], Q)

    def test_native_landing_overlaps_scene_start(self):
        def hero(t, *edges):
            return "".join(f"EDGE {t} Rhop_10 1 0 0 {edge}\n" for edge in edges)
        text = self.trace
        for marker, extra in [
                ("EDGE 5382 Rhop_10 51", hero(P-1, "0 2 3", "1 4 3")),
                ("EDGE 5383 Rhop_10 51", hero(P, "0 3 41", "1 3 1", "0 41 37", "1 1 4")),
                ("EDGE 5457 Rhop_10 1 0 0 1", hero(E+1, "0 2 37")+hero(E+2, "0 37 2"))]:
            text = text.replace(marker, extra+marker)
        text = text.replace(hero(E,"0 2 10"), hero(E,"0 37 10"))
        self.assertEqual(self.window(text)["survivor"], P-2)
        settled = text.replace(hero(P,"0 41 37"), hero(P,"0 41 2")).replace(
            hero(E,"0 37 10"), hero(E,"0 2 10")).replace(hero(E+1,"0 2 37")+hero(E+2,"0 37 2"), "")
        self.assertEqual(self.window(settled)["survivor"], P-2)
        with self.assertRaises(ValueError):
            self.window(settled.replace(hero(P,"0 41 2"), hero(P,"0 41 37")))
        for edge in (hero(P-1,"1 4 3"), hero(P,"0 41 37"), hero(E+2,"0 37 2")):
            with self.assertRaises(ValueError):
                self.window(text.replace(edge, ""))

    def test_no_early_late_open_reused_or_skipped_token(self):
        text = self.trace
        skip = text.replace("EDGE 5385 ", "EDGE 5385 Rhop_10 51 15 39 0 4 8\nEDGE 5385 ")
        with self.assertRaisesRegex(ValueError, "skip"):
            self.window(skip.replace("51 15 39 0 4 2", "51 15 39 0 8 2"))
        for old, new in [(CLOSE, ""), (CLOSE, CLOSE*2), ("SCENE 51 9", "SCENE 51 1"),
                         (CLOSE, CLOSE.replace("51 9", "51 8")), ("EDGE 5382 Rhop_10 51", "EDGE 5381 Rhop_10 51"),
                         ("EDGE 5455 Rhop_10 1 0 0 1", "EDGE 5456 Rhop_10 1 0 0 1"),
                         ("EDGE 5457 Rhop_10 24 17 22 0", "EDGE 5458 Rhop_10 24 17 22 0"),
                         ("EDGE 5007 Rhop_10 1 0 0 0 10 2", "EDGE 5007 Rhop_10 1 0 0 0 10 3")]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.window(text.replace(old, new))
        for edge in ("EDGE 5454 Rhop_10 51 15 39 0 4 2\n", "EDGE 5455 Rhop_10 1 0 0 1 14 4\n"):
            with self.assertRaises(ValueError):
                self.window(text.replace(CLOSE, "").replace(edge, edge+CLOSE.replace("5457", edge.split()[1])))
        with self.assertRaises(ValueError):
            self.window(text.replace("5457", "23458").split("EDGE 5459 ")[0])

    def test_legacy_is_not_shared(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            ride.fixture(path, False)
            self.assertTrue(ri.audit(path)["intermission_verified"])
            result = ri.audit(path, shared_required=True)
            self.assertFalse(result["intermission_verified"] or result["shared_verified"])
            self.assertIn("historical zero-token", " ".join(result["missing"]))

    @contextmanager
    def edit(self, name, old, new):
        path = self.folder/name
        original = path.read_bytes()
        self.assertIn(old, original)
        try:
            path.write_bytes(original.replace(old, new, 1))
            yield
        finally:
            path.write_bytes(original)

    def test_tagged_visit_never_falls_back_to_native_only(self):
        for name, old, new, reason in [
                ("peer-4.log", b"SCENE 5456 9", b"SCENE 5456 0", "SCENE"),
                ("intermission.log", b"FRAME 5454 9 51", b"FRAME 5454 0 0", "movie"),
                ("intermission.log", b"FRAME 5455 9 51", b"FRAME 5455 9 55", "movie"),
                ("intermission.log", b"FRAME 5457 0 0", b"FRAME 5457 9 51", "movie"),
                ("intermission.log", b"134217728 ", b"0 ", "self bit"),
                ("a.trace.ai", b"5457 51 4 eProc_Activate", b"5457 51 5 eProc_Activate", "activation"),
                ("a.trace.ai", b"5454 51 3 eProc_ChangeOneCustomBit", b"5454 51 3 OTHER", "Ray lock"),
                ("a.trace.ai", b"5457 24 2 eProc_SetMainActor", b"5457 24 1 eProc_SetMainActor", "queue"),
                ("a.interaction.log", b" 32 0 1 0", b" 31 0 1 0", "mounted"),
                ("a.movement.log", b"MOVE1 5508", b"MOVE1 5458", "borrowed"),
                ("a.trace.ai", b"5470 24 3 eProc_RotatePersoAroundZ", b"5470 24 3 OTHER", "bank/yaw")]:
            with self.subTest(name=name, old=old), self.edit(name, old, new):
                out = ri.audit(self.folder)
                self.assertFalse(out["shared_verified"] or out["intermission_verified"])
                self.assertIn(reason, " ".join(out["missing"]))

    def test_coherent_wire_forgery(self):
        r = flight.recording(self.folder)
        h = ri.timeline(r)
        ri.rebounds(r, h)
        for t, change in [(P, dict(keys=(0, 0, 0, 1))), (E, dict(samples=(1, 1)+(0,)*6)),
                          (Q-1, dict(vehicle=flight.ZERO))]:
            with self.subTest(t=t), patch.dict(r.frames, {t: r.frames[t]._replace(**change)}):
                with self.assertRaisesRegex(ValueError, "#51 lock"):
                    ri.check_timeline(r, h)
        for t in (P-1, P, E, Q-1, Q, Q+1):
            with self.subTest(t=t), patch.dict(r.scenes, {t: 0 if r.scenes[t] else 9}):
                with self.assertRaisesRegex(ValueError, "unexpected scene"):
                    ri.check_timeline(r, h)
        events = dict(ride.EVENTS, reactivate=Q)
        v = r.frames[Q+1].vehicle
        for t, change in [(Q, dict(vehicle=flight.ZERO)), (Q+1, dict(vehicle=None)),
                          (Q+1, dict(vehicle=v[:4]+[b"3", b"3", b"11"]+v[7:])),
                          (Q+1, dict(vehicle=v[:4]+[b"4", b"4", b"7"]+v[7:])),
                          (Q+1, dict(guests=(0,)*9)), (Q+1, dict(health=(12, 12, 12, 11))),
                          (5470, dict(vehicle=r.frames[5469].vehicle[:7]+r.frames[5470].vehicle[7:10]+v[10:])),
                          (5470, dict(samples=(2, 1824)+(0,)*6))]:
            with self.subTest(t=t, change=change), patch.dict(r.frames, {t: r.frames[t]._replace(**change)}):
                out = {}
                with self.assertRaises(ValueError):
                    flight.pilot(r, out, *flight.host_mount(r, events, out), shared=True)

    def test_second_process_uses_socket_clock_and_new_intro_only(self):
        base = 19252
        scenes = {1: 0, 2: 0, 3: base+1}
        frames = [ri.Frame(base+t, scenes[t], 50 if t == 3 else 0, 0, 1) for t in scenes]

        def verify(rows):
            groups = [(i, [], f) for i, f in enumerate(rows, 1)]
            with patch.object(restart, "groups", return_value=groups):
                restart.restart_movie(self.folder/"intermission.log", base, 3, scenes)

        verify(frames)
        for edit in (dict(tick=3), dict(scene=1), dict(movie=51), dict(skip=1)):
            with self.subTest(edit=edit), self.assertRaises(ValueError):
                verify(frames[:2]+[frames[2]._replace(**edit)])


if __name__ == "__main__":
    unittest.main()
