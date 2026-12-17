"""Check two independent, current guest collision reports on an occupied support."""
import tempfile
import unittest
from pathlib import Path

from qa.passenger_replay import death_window, interrupt, verify


class PassengerReplay(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.logs = Path(work.name)
        self.positions = {tick:(tick,2,3) for tick in range(81,101)}

    def capture(self, flags=3, rebase=0, offset=0, seat=2, duplicates=False):
        for i in range(2):
            slot = seat if i else 1
            prefix = self.logs/f"guest-{i}"
            prefix.with_suffix(".commit").write_text(
                f"COMMIT 90 {slot} Plum_10 0\nCOMMIT 120 {slot} Plum_10 0\n")
            trace, poses = [], []
            for tick in self.positions:
                history = f"{tick} 2 3 {tick+offset} 2 3" if rebase else "0 0 0 0 0 0"
                trace.append(f"RIDE {tick} {slot} 119 2 2 {rebase} {history}\n")
                contact = 81 if duplicates else tick
                trace.append(f"SUPPORT {tick} {slot} 119 2 {contact} {flags}\n")
                poses.append(f"{tick} 119 {tick} 2 3 32767 0 0 0 32767 0\n")
            prefix.with_suffix(".log").write_text("".join(trace))
            prefix.with_suffix(".platform").write_text("".join(poses))
        return verify(self.logs,self.positions,set(self.positions))

    def test_native_contacts_are_distinct_and_not_locked(self):
        self.assertEqual(self.capture()["common"],20)
        for invalid in [dict(flags=1),dict(flags=2),dict(flags=7),dict(duplicates=True),dict(seat=1)]:
            with self.subTest(invalid=invalid), self.assertRaises(RuntimeError):
                self.capture(**invalid)

    def test_dynamic_support_requires_both_matrices(self):
        self.assertEqual(self.capture(flags=11,rebase=1)["seats"][2]["rebased"],20)
        with self.assertRaises(RuntimeError):
            self.capture(flags=11)
        with self.assertRaises(RuntimeError):
            self.capture(flags=11,rebase=1,offset=1)

    def test_requires_an_explicit_death_release(self):
        frames = {tick:[f"LIFE {tick} 2 10".encode(),f"WORLD {tick} 12 0 0 0".encode(),
                        f"MAXHP {tick} 30 30".encode()] for tick in range(101,701)}
        frames[701] = [b"LIFE 701 0 0",b"WORLD 701 12 30 0 0",b"MAXHP 701 30 30"]
        riding = set(self.positions)
        with self.assertRaises(RuntimeError):
            death_window(frames,riding)
        frames[101].append(b"PLATFORM 101 1 119,32767,0,0,0,32767,0,R0")
        self.assertEqual(death_window(frames,riding),(101,701))
        frames[500][1] = b"WORLD 500 12 12 0 0"
        with self.assertRaises(RuntimeError):
            death_window(frames,riding)

    def test_early_detach_and_no_relinks(self):
        self.capture()
        for i in range(2):
            with (self.logs/f"guest-{i}.commit").open("a") as out:
                out.write(f"COMMIT 705 {i+1} Plum_10 0\n")
            with (self.logs/f"guest-{i}.log").open("a") as out:
                for t in range(101,701,5):
                    out.write(f"SPECTATOR {t} {i+1} 2 {119 if t==101 else 0} 1 0\n")
        def replay():
            return verify(self.logs,self.positions,set(self.positions),(101,701))
        self.assertEqual(replay()["seats"][1]["spectator_ticks"],120)
        guest = self.logs/"guest-1.log"
        original = guest.read_text()
        for bad in ("106 2 2 0 1 1","106 2 2 0 0 0","106 2 2 119 1 0","106 1 2 0 1 0"):
            guest.write_text(original.replace("106 2 2 0 1 0",bad))
            with self.subTest(bad=bad), self.assertRaises(RuntimeError):
                replay()

    def test_interruption_needs_two_fresh_exclusions(self):
        self.capture()
        frames = {t:[f"STATE {t}",f"WORLD {t}"] for t in range(81,114)}
        kept, riding = interrupt(frames,set(range(81,113)),113)
        self.assertEqual(riding,set(self.positions))
        self.assertEqual(kept,{t:frames[t] for t in riding|{113}})
        with self.assertRaises(RuntimeError):
            interrupt(frames,riding,113)
        for i in range(2):
            with (self.logs/f"guest-{i}.commit").open("a") as out:
                out.write(f"COMMIT 715 {i+1} Plum_10 0\n")
            with (self.logs/f"guest-{i}.log").open("a") as out:
                out.write(f"SPECTATOR 113 {i+1} 2 119 0 1\n"*2)
                for t in range(118,713,5):
                    out.write(f"SPECTATOR {t} {i+1} 2 {119 if t==118 else 0} 1 0\n")
        def replay():
            return verify(self.logs,self.positions,riding,(113,713),gap=True)
        self.assertEqual(replay()["seats"][1]["detached"],118)
        guest = self.logs/"guest-1.log"
        original = guest.read_text()
        for bad in ("118 2 2 119 0 1","118 2 2 0 1 0","118 1 2 119 1 0",
                    "122 2 2 119 1 0","113 2 2 119 1 0"):
            guest.write_text(original.replace("118 2 2 119 1 0",bad))
            with self.subTest(bad=bad), self.assertRaises(RuntimeError):
                replay()
