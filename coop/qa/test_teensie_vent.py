"""Offline V2, input clock and historical continuation checks."""
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import teensie_from_ly as route, teensie_vent as vent


class Vent(unittest.TestCase):
    def setUp(self):
        self.frames = {t: dict(OWNERS=list("1234"), KEYS=["0"]*4, SAMPLES=list("11913344"),
                               STATE=[0, 0, 0, 1, -101, 202, -22], EXTRA=[0]*10)
                       for t in (1, 2, 3)}
        self.frames[2]["SAMPLES"][2:4] = ["0", "0"]
        self.events = """V2 1 1 hero 2 4294967298 2 0 15 0 1 0
V2 1 1 grant 24 2 1 4294967298 2 9 0 1.5 1
V2 1 1 schedule 1 1 1 1
V2 2 2 think 24 2 1 4294967298 2 9 1 1.5 1
V2 2 2 hero 2 4294967298 2 0 15 1 1 0
V2 2 2 thought 24 2 1 4294967298 2 9 2 1.5 1
V2 2 2 dispatch 24 2 1 4294967298 2 9 3 1.5 1
V2 2 2 add 24 2 1 4294967298 2 9 1.5 1 0.025
V2 2 2 returned 24 2 1 4294967298 2 9 3 1.5 1
V2 2 2 schedule 0 0 0 0
V2 3 3 hero 2 4294967298 2 0 13 0 1 0
V2 3 3 schedule 0 0 0 0"""

    def replay(self, events=None, reason="STALE"):
        return vent.receipts((line.split() for line in (events or self.events).splitlines()),
                             self.frames, (1, 9, 3, 4), {(2, 2): 0}, {2: 2**32+2}, {(2, 2): reason})

    def test_idle_socket_is_not_an_active_command(self):
        for reason in ("STALE", "RELEASE"):
            self.assertEqual(self.replay(reason=reason), ({2: 24}, {2: reason}, []))
        for reason in ("OPEN", "EXPIRED", None):
            with self.assertRaises(ValueError):
                self.replay(reason=reason)
        self.frames[3]["SAMPLES"][2] = "8"
        with self.assertRaisesRegex(ValueError, "Unbounded"):
            self.replay()

    def test_require_exact_dispatch_and_identity(self):
        for old, new in (("9 1.5 1 0.025", "9 1.5 1 0.01"),
                         ("add 24", "add 26"), ("dispatch", "think"),
                         ("returned", "add"), ("2 9 0 1.5", "2 8 0 1.5"),
                         ("4294967298 2 9 3", "2 2 9 3"),
                         ("2 2 thought", "2 3 thought"), ("15 1 1 0", "13 1 1 0"),
                         ("schedule 1 1 1 1", "schedule 1 1 1 0")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.replay(self.events.replace(old, new, 1))

    def test_no_late_or_partial_consumption(self):
        lines = self.events.splitlines()
        later = lines[:3]+[lines[0].replace("1 1 hero", "2 2 hero"), lines[9]]
        later.extend(r.replace("V2 2 2 ", "V2 3 3 ", 1) for r in lines[3:10])
        with self.assertRaisesRegex(ValueError, "Stale"):
            self.replay("\n".join(later))
        with self.assertRaises(ValueError):
            self.replay("\n".join(lines[:7]+lines[8:]))
        self.frames[2]["SAMPLES"][2:4] = ["2", "7"]
        with self.assertRaisesRegex(ValueError, "active vent socket"):
            self.replay()


class InputClock(unittest.TestCase):
    def replay(self, *, status="STALE", elapsed=400000000, age=3, sent=0, applied=0, tail=8, active=0):
        # Idle P1 failed open after three polls. P2 was sampled, then
        # went neutral. P3 and P4 just keep their boot heartbeat.
        journal, relay, native, frames = {}, [], [], {}
        for s in range(1, 5):
            journal[s, 1] = (0, 0, 0)
            relay += [f"RECV 1 {s} {s} 1 0 0 0 STALE", f"COMMIT 1 {s} {s} 1 0 0 0 STALE"]
        for s in (1, 2):
            journal[s, 2] = (3, 0, 3)
            relay += [f"RECV 100 {s} {s} 2 0 3 3 OK", f"COMMIT 100 {s} {s} 2 0 3 {s} OK"]
        if status == "STALE":
            journal[2, 3] = (0, sent, 6)
            relay += ["RECV 200 2 2 3 0 6 0 STALE", "COMMIT 201 2 2 3 0 6 0 STALE"]
        else:
            relay.append(f"COMMIT {100+elapsed} 2 2 0 0 6 0 EXPIRED")
        journal[2, 4 if status == "STALE" else 3] = (0, 0, tail)
        for t in range(1, 9):
            ns = t*10 if t < 4 else 100+t*10 if t < 7 else 500000000
            f = frames[t] = dict(OWNERS=list("1234"), KEYS=["0"]*4, SAMPLES=["0"]*8)
            for s in range(1+(t == 1), 5):
                if t == 7 and s == 1:
                    fields = f"0 0 0 {age} OPEN 13"
                elif t >= 7 and s == 2:
                    fields = f"3 0 0 {t-7} OK 0" if status == "STALE" else f"0 0 0 {t-7} RELEASE 0"
                    f["KEYS"][1] = str(applied)
                elif t >= 4 and s <= 2:
                    fields = f"2 {s} 0 {t-4} OK 0"
                    f["SAMPLES"][2*s-2:2*s] = [str(s), "2"]
                else:
                    fields = f"1 0 0 {t-1-(s == 1)} OK 0"
                native.append(f"POLL {ns} {s} {fields}")
            native.append(f"FRAME {ns} {t}")
        frames[5]["KEYS"][1] = str(active)
        with patch.object(vent.astro_route, "rows", return_value=map(str.split, relay)), \
                patch.object(vent, "rows", return_value=map(str.split, native)):
            return vent.inputs(Path("."), frames, journal)

    def test_heartbeat_timeout_and_shutdown_race(self):
        self.assertEqual(self.replay()[7, 2], "STALE")
        self.assertEqual(self.replay(status="EXPIRED")[7, 2], "RELEASE")
        for kwargs in (dict(tail=7), dict(age=2), dict(sent=16), dict(applied=16), dict(active=16),
                       dict(status="EXPIRED", elapsed=300000000)):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                self.replay(**kwargs)


class PollOverlap(unittest.TestCase):
    def replay(self, *, commit=709, source=6, held=0, new=0, age=3, take=True, status="OK"):
        # T7: P1 at 700, P2 at 710. Log the old timed input once more
        # after a replacement whose actual read ordering isn't recorded.
        journal, relay, native, frames, overlaps = {}, [], [], {}, []
        for s in range(1, 5):
            journal[s, 1] = (0, 0, 0)
            relay += [f"RECV 1 {s} {s} 1 0 0 0 STALE", f"COMMIT 1 {s} {s} 1 0 0 0 STALE"]
        for s in range(1, 5):
            mask = held if s == 2 else 0
            journal[s, 2] = (3, mask, 3)
            relay += [f"RECV 350 {s} {s} 2 {mask} 3 3 OK", f"COMMIT 350 {s} {s} 2 {mask} 3 {s} OK"]
        gen = 2 if status == "OK" else 0
        journal[2, 3] = (source, new, source)
        relay += [f"RECV 650 2 2 3 {new} 6 {source} {status}", f"COMMIT {commit} 2 2 3 {new} 6 {gen} {status}"]
        for t in range(1, 9):
            f = frames[t] = dict(OWNERS=list("1234"), KEYS=["0"]*4, SAMPLES=["0"]*8)
            for s in range(1+(t == 1), 5):
                if t < 4:
                    q, g, key, a = 1, 0, 0, t-1-(s == 1)
                elif t == 8 and s == 2 and take:
                    q, g, key, a = 3, gen, new, 0
                else:
                    q, g, key, a = 2, s, held if s == 2 else 0, age if (t, s) == (7, 2) else t-4
                if g:
                    f["SAMPLES"][2*s-2:2*s] = [str(g), str(q)]
                f["KEYS"][s-1] = str(key)
                native.append(f"POLL {100*t+10*(s-1)} {s} {q} {g} {key} {a} OK 0")
            native.append(f"FRAME {100*t+40} {t}")
        with patch.object(vent.astro_route, "rows", return_value=map(str.split, relay)), \
                patch.object(vent, "rows", return_value=map(str.split, native)):
            gaps = vent.inputs(Path("."), frames, journal, overlaps=overlaps)
        self.assertNotIn((7, 2), gaps)
        return overlaps

    def test_only_one_bracketed_timed_idle_read(self):
        self.assertEqual(self.replay(), [dict(tick=7, seat=2, held=2, successor=3, commit_to_poll_ns=1)])
        self.assertEqual(self.replay(commit=711), [])  # ordinary read ahead of replacement
        for kwargs in (dict(commit=699), dict(commit=700), dict(commit=710), dict(take=False),
                       dict(age=2), dict(held=16), dict(new=16), dict(held=16, new=16),
                       dict(source=5), dict(source=0, status="STALE")):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                self.replay(**kwargs)


class Replay(unittest.TestCase):
    def test_ly_timed_idle_overlap_when_present(self):
        run = route.live.ROOT/"buildlogs/evidence/diagnostic-teensie-ly-1qpw7l9a"
        if not run.exists():
            self.skipTest("Revision 4 Ly recording unavailable")
        report = route.inspect(run)
        self.assertEqual(report["stage"], "no_owner", report["errors"])
        self.assertFalse(report["passed"] or report["earned"] or report["receipts"])
        self.assertEqual([peer["samples"] for peer in report["peers"].values()], [14996]*4)
        v = report["vent"]
        self.assertEqual(v["poll_overlaps"], [dict(tick=5932, seat=2, held=1996,
                                                   successor=1997, commit_to_poll_ns=176500)])
        self.assertEqual((v["sampled"], v["neutral"], v["lost_d9"]), (5650, {}, []))
        self.assertEqual(v["adds"], {24: 349, 26: 568, 27: 425, 38: 554, 39: 1415, 40: 99, 41: 2240})

    def test_real_ly_miss_when_present(self):
        run = route.live.ROOT/"buildlogs/evidence/diagnostic-teensie-ly-xalb1a68"
        if not run.exists():
            self.skipTest("Original Ly vent recording unavailable")
        report = route.inspect(run)
        self.assertEqual(report["stage"], "no_owner", report["errors"])
        self.assertFalse(report["passed"] or report["earned"] or report["receipts"])
        v = report["vent"]
        self.assertEqual(v["poll_overlaps"], [])
        self.assertEqual(v["adds"], {24: 1612, 26: 1365, 27: 812, 38: 1043, 39: 1120, 41: 612})
        self.assertEqual((v["sampled"], len(v["neutral"]), v["neutral"][5643]), (6554, 10, "RELEASE"))
        self.assertEqual(v["lost_d9"], [2433, 5283, 5644, 6519])
        self.assertTrue(any(uid == 41 and z1-z0 > 39 for uid, _, _, z0, z1 in v["spans"]))
        self.assertEqual((v["peak"][1], v["closest_bank"][1]), (10909, 11252))
