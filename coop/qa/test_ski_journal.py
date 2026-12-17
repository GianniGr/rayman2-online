"""Offline SKI1 protocol examples, not evidence of an I14 landing."""
import json
from pathlib import Path
import tempfile
import unittest

from qa import ski_journal as journal, ski_landing as landing


class Journal(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.trace = self.root/"visit.trace"
        self.trace.touch()
        self.path = self.root/"visit.trace.ski.log"
        self.frames, self.water, self.life = {}, {}, []
        self.epochs = [(1, 2, 3, 4), (0, 2, 3, 4), (5, 2, 3, 4)]
        # Deliberately distinct from seat numbers and connection generations.
        self.leases = {1: 2**32+1, 2: 2**64-1, 3: 203, 4: 204}
        self.report = {"return": 86, "release": 110, "failover": 38, "rejoin": 71,
                       "actor_leases": self.leases}

    def example(self, resume=True):
        lines = []
        for t in range(1, 241):
            absent = resume and 38 <= t < 71
            pilot = 2 if resume and t >= 38 else 1
            active = 14 if absent else 15
            driver = pilot if 4 <= t < 110 else 0
            ready = 15 if t == 1 or t >= 110 else 3 if driver == 2 else 1
            phase = (t-1, t) if t <= 3 else (4, 4) if t < 86 else (4, 5) if t == 86 else (
                (6, 6) if t < 110 else (6, 0) if t == 110 else (0, 0))
            stable = t-98 if 99 <= t <= 110 else 0
            refresh = 14 if t == 110 else 0
            data = ["SKI1", t, "Ski_60", t, t, t, *phase, driver, active, ready,
                    t-1 if stable else 0, 7 if stable else 0, stable,
                    int(t == 110), refresh, 1, 14 if t == 1 else refresh, refresh, int(t < 110)]
            frame = self.frames[t] = dict(OWNERS=[], SAMPLES=[], VEHICLE=["36", "20", "26", "2",
                                                                        str(driver), str(driver)])
            for i, lease in self.leases.items():
                visible = i != 1 or not absent
                socket = 0 if not visible else 5 if i == 1 and resume and t >= 71 else i
                data.extend([i, socket, lease, lease if visible else 0, i if t < 110 else 0,
                             lease if t < 110 else 0, 7 if t >= 110 else 0,
                             0 if not visible else 7 if i == 1 or t >= 110 else 3])
                frame["OWNERS"].append(str(i if visible else 0))
                frame["SAMPLES"].extend([str(socket), str(t)] if visible and ready & 1 << (i-1)
                                        else ["0", "0"])
                if visible:
                    self.water[t, i] = landing.DRY
            if not t % 60:
                self.life.append((t, 15 if t >= 110 else 0, 15 if t >= 180 else 0))
            lines.append(" ".join(map(str, data))+"\n")
        self.path.write_bytes("".join(lines).encode())
        return journal.read(self.root, [self.trace], 240)

    def verify(self, steps):
        return journal.verify(steps, self.frames, self.epochs, self.report, (self.water, self.life))

    def test_reserved_template_and_live_generation(self):
        steps = self.example()
        self.assertEqual(self.verify(steps), dict(ticks=240, sector=7, refresh=110,
                                                  guests=14, connections=[5, 2, 3, 4]))
        for t, i, edit in [(1, 1, dict(lease=2**32-1)), (10, 3, dict(visible=0)),
                           (38, 0, dict(lease=0)), (40, 0, dict(visible=2**32+1)),
                           (45, 0, dict(owner=0)), (45, 0, dict(connection=1)),
                           (71, 0, dict(owner=5)), (72, 0, dict(connection=1)),
                           (75, 2, dict(boarding_owner=2)), (109, 3, dict(boarding_lease=203)),
                           (110, 0, dict(boarding_lease=2**32+1)), (240, 2, dict(connection=4))]:
            seats = list(steps[t].seats)
            seats[i] = seats[i]._replace(**edit)
            with self.subTest(t=t, edit=edit), self.assertRaisesRegex(ValueError, "owner"):
                self.verify({**steps, t: steps[t]._replace(seats=tuple(seats))})

    def test_uninterrupted_and_separate_host_receipts(self):
        self.epochs = self.epochs[:1]
        del self.report["failover"], self.report["rejoin"]
        steps = self.example(False)
        self.assertEqual(self.verify(steps)["connections"], [1, 2, 3, 4])
        for t, kind, i in [(48, "VEHICLE", 4), (55, "OWNERS", 2), (240, "SAMPLES", 6)]:
            row = self.frames[t][kind]
            old, row[i] = row[i], "5"
            with self.subTest(kind=kind), self.assertRaises(ValueError):
                self.verify(steps)
            row[i] = old

    def test_phase_support_and_actual_batch(self):
        steps = self.example()
        for t, edit in [(1, dict(after=0)), (3, dict(after=4)), (37, dict(ready=15)),
                        (38, dict(roster=15)), (71, dict(pilot=1)), (86, dict(after=6)),
                        (87, dict(before=5)), (98, dict(sector=7)), (100, dict(stable=3)),
                        (104, dict(sector=8)), (105, dict(contact=105)), (109, dict(paused=0)),
                        (110, dict(stable=1)), (110, dict(before=0)), (110, dict(batch=-1)),
                        (110, dict(refreshed=10)), (110, dict(applied=-2)),
                        (110, dict(allocated=6)), (110, dict(restored=0)),
                        (111, dict(allocated=14)), (210, dict(batch=1))]:
            with self.subTest(t=t, edit=edit), self.assertRaises(ValueError):
                self.verify({**steps, t: steps[t]._replace(**edit)})
        for t, i, sector in [(5, 2, 7), (110, 0, 8), (120, 2, 0), (231, 3, 0)]:
            seats = list(steps[t].seats)
            seats[i] = seats[i]._replace(sector=sector)
            with self.subTest(t=t, sector=sector), self.assertRaises(ValueError):
                self.verify({**steps, t: steps[t]._replace(seats=tuple(seats))})
        for t in (40, 100, 145):
            step = steps[t]
            seats = (step.seats[0]._replace(location=8), *step.seats[1:])
            with self.subTest(t=t), self.assertRaises(ValueError):
                self.verify({**steps, t: step._replace(seats=seats)})
        self.water[104, 1] = (0, 0, 1, 1, 1, 1, 1)
        with self.assertRaisesRegex(ValueError, "floor"):
            self.verify(steps)

    def test_strict_framing_and_clocks(self):
        self.example()
        raw = self.path.read_bytes()
        first, rest = raw.split(b"\n", 1)
        for bad in (b"", rest, first+b"\n"+raw, raw[:-1], raw+b"\n", first+b" 0\n"+rest,
                    raw.replace(b"Ski_60", b"Ski_10", 1), raw.replace(b" 1 1 1 ", b" 1 2 1 ", 1),
                    raw.replace(b" 1 1 1 ", b" +1 1 1 ", 1),
                    raw.replace(str(2**64-1).encode(), str(2**64).encode(), 1)):
            self.path.write_bytes(bad)
            with self.assertRaises(ValueError):
                journal.read(self.root, [self.trace], 240)
        self.path.write_bytes(raw)
        (self.root/"another.trace.ski.log").touch()
        with self.assertRaisesRegex(ValueError, "paired"):
            journal.read(self.root, [self.trace], 240)

    def test_route_or_explicit_flag_requires_native_file(self):
        route = dict(mode="direct", level="Ski_60", test="landing-1", ticks=240,
                     pilot=2, lead=10, host="a"*64, sna=landing.PROFILE.digest)
        plan = self.root/"route.json"
        plan.write_text(json.dumps(route))
        self.assertNotIn("ski_journal", landing.inspect(self.root)["errors"])
        self.assertIn("ski_journal", landing.inspect(self.root, journal=True)["errors"])
        plan.write_text(json.dumps(dict(route, ski_journal="SKI1")))
        self.assertIn("ski_journal", landing.inspect(self.root)["errors"])
        plan.write_text(json.dumps(dict(route, ski_journal="SKI2")))
        self.assertIn("route", landing.inspect(self.root)["errors"])


if __name__ == "__main__":
    unittest.main()
