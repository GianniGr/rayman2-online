"""Synthetic Bonux receipts and native traces only. No sockets or engine."""
import json
import tempfile
import unittest
from pathlib import Path

from campaign.compile_events import parse_trace
from net.campaign import Campaign
from qa import bonus_live as bonus


OWNERS = (11, 22, 33, 44)
INTRO = 51
STROKES = list(range(780, 924, 12))
MENU, RELEASE, CHOICE, CONFIRM, EXIT = 924, 936, 955, 981, 982
PRESSES = [(INTRO, 32, 9)] + [(t, (8, 4)[i % 2], 6) for i, t in enumerate(STROKES)]
PRESSES += [(MENU, 4096, RELEASE-MENU), (CHOICE, 2, 9), (CONFIRM, 32, 2)]


def snapshot(t):
    key = next((k for start, k, duration in PRESSES if start <= t < start+duration), 0)
    level, first = ("Bonux", 1) if t <= EXIT else ("Mapmonde$0$0", EXIT+1)
    hp = 12 if t <= EXIT else 0
    main = 12 if t == 1 else 3 if t <= EXIT else 0
    x = max(0, min(t, MENU)-STROKES[0]) / 20
    parts = dict(ACTIVE="15", LIFE="0", SCENE="0", EGATE="0", STATE=f"{x} 1 1 1 5 6 7",
                 EXTRA=f"12 1 2 3 {hp} {hp} 4 5 6 {hp} {hp}", KEYS=f"{key} 0 0 0",
                 WORLD=f"{main} {hp} 0 0")
    return [t, level, first, 15, OWNERS, {k: v.split() for k, v in parts.items()}]


def local(t):
    # Native AI frames are not wire ticks and reset in Mapmonde.
    return t+7 if t <= EXIT else t-EXIT


def trace():
    edges = [(1, "12 2 11 1 1 3"), (1, "12 2 11 0 1 2"), (2, "12 2 11 1 3 2"),
             (INTRO, "12 2 11 0 2 3"), (STROKES[0], "12 2 11 0 3 4"),
             (STROKES[0]+1, "13 10 12 0 1 4"), (STROKES[0]+2, "13 10 12 0 4 2"),
             (MENU, "12 2 11 0 4 14"), (MENU, "12 2 11 1 2 1"),
             (RELEASE, "12 2 11 0 14 13"), (CONFIRM, "12 2 11 0 13 10")]
    return ("VISIT 1 Bonux\n" + "".join(f"EDGE {local(t)} Bonux {edge}\n" for t, edge in edges)
            + f"BOUNDARY {EXIT} EXIT Mapmonde 0\n")


def events():
    calls = [(1, "12 2 eProc_SetMainActor -1"), (INTRO, "12 1 eCond_JustPressedBut 1"),
             (STROKES[0], "12 1 eCond_PressedBut 1")]
    calls += [(t, "13 1 eCond_JustPressedBut 1") for t in STROKES[2:]]
    calls += [(MENU, "12 1 eCond_JustPressedBut 1"), (RELEASE-1, "12 1 eCond_PressedBut 1"),
              (RELEASE, "12 1 eCond_PressedBut 0"), (CHOICE, "12 2 eCond_JustPressedBut 1"),
              (CONFIRM, "12 1 eCond_JustPressedBut 1"), (EXIT, "12 1 eProc_ChangeMap -1")]
    return [f"Bonux {local(t)} {call}" for t, call in calls]


class SharedRace(unittest.TestCase):
    def setUp(self):
        self.probe = bonus.Probe()

    def advance(self, last):
        for t in range(self.probe.tick+1, last+1):
            self.probe.observe([snapshot(t) for _ in range(4)])

    def test_four_equal_peers_required(self):
        rows = [snapshot(1) for _ in range(4)]
        with self.assertRaisesRegex(ValueError, "Peer disagreement"):
            self.probe.observe(rows[:3])
        rows[3][-1]["EXTRA"][9] = "11"
        with self.assertRaisesRegex(ValueError, "Peer disagreement"):
            self.probe.observe(rows)

    def test_survival_staging_and_seat_identity(self):
        for field, index, value in (("ACTIVE", 0, "7"), ("LIFE", 0, "4"), ("WORLD", 1, "0"),
                                    ("EXTRA", 4, "11"), ("EXTRA", 9, "3"), ("EXTRA", 8, "-30"),
                                    ("STATE", 4, "10"), ("WORLD", 0, "12"), ("KEYS", 2, "32")):
            with self.subTest(field=field, index=index):
                probe = bonus.Probe()
                probe.accept(snapshot(1))
                row = snapshot(2)
                row[-1][field][index] = value
                with self.assertRaises(ValueError):
                    probe.accept(row)
        self.advance(1)
        row = snapshot(2)
        row[4] = (11, 33, 22, 44)
        with self.assertRaisesRegex(ValueError, "replaced seat"):
            self.probe.accept(row)

    def test_wait_for_echo_then_require_release(self):
        self.advance(48)
        self.assertEqual(self.probe.command, 32)
        self.advance(INTRO-1)
        self.assertFalse(self.probe.pulses)
        self.advance(RELEASE-1)
        self.assertEqual(self.probe.command, 0)
        self.assertIsNone(self.probe.release)
        row = snapshot(RELEASE)
        row[-1]["KEYS"][0] = "2"
        with self.assertRaisesRegex(ValueError, "P1 echo"):
            self.probe.accept(row)

    def test_no_departure_after_navigation_alone(self):
        self.advance(CONFIRM-1)
        row = snapshot(EXIT+1)
        row[0] = row[2] = CONFIRM
        with self.assertRaisesRegex(ValueError, "before menu confirmation"):
            self.probe.accept(row)

    def test_same_party_across_transfer(self):
        self.advance(EXIT)
        row = snapshot(EXIT+1)
        row[4] = (11, 22, 33, 55)
        with self.assertRaisesRegex(ValueError, "replaced seat"):
            self.probe.accept(row)


class NativeProof(unittest.TestCase):
    def setUp(self):
        self.probe = bonus.Probe()
        self.clock = {t: local(t) for t in range(1, EXIT+2)}
        for t in self.clock:
            self.probe.accept(snapshot(t))

    def verify(self, source, ai):
        visit, = parse_trace(source.encode())
        return bonus.native(self.probe, visit, ai, self.clock)

    def test_require_exact_native_branch_and_timing(self):
        for old, new in (("12 2 11 0 2 3", "12 2 11 0 2 11"), ("13 10 12", "13 10 18"),
                         ("1 2 1\n", "1 2 3\n"), ("0 13 10", "0 13 1"),
                         (f"EDGE {local(RELEASE)} ", f"EDGE {local(RELEASE-1)} "),
                         ("EXIT Mapmonde", "TEST_EXIT Mapmonde"), ("EXIT Mapmonde", "EXIT Water_10")):
            with self.subTest(change=new), self.assertRaises(ValueError):
                self.verify(trace().replace(old, new), events())

    def test_same_frame_change_requires_confirmation_first(self):
        source = trace().replace(f"BOUNDARY {EXIT}", f"BOUNDARY {CONFIRM}")
        self.probe.arrival = CONFIRM+1
        ai = events()
        ai[-1] = f"Bonux {local(CONFIRM)} 12 1 eProc_ChangeMap -1"
        self.assertEqual(self.verify(source, ai)["exit_tick"], CONFIRM)
        ai[-2], ai[-1] = ai[-1], ai[-2]
        with self.assertRaisesRegex(ValueError, "before native confirmation"):
            self.verify(source, ai)

    def test_no_echo_only_or_synthetic_exit(self):
        ai = events()
        for altered in (ai[1:], ai[:1]+ai[2:], [line for line in ai if " 13 " not in line],
                        ai[:-3]+ai[-2:], ai[:-2]+[ai[-3]]+ai[-2:], ai[:-2]+ai[-1:],
                        ai[:-1]+[ai[-1].replace("ChangeMap", "ChangeMapNoAutosave")],
                        ai[:-1]+[ai[-1].replace("12 1", "13 1")],
                        ai[:-1]+[f"Bonux {local(EXIT)} 12 1 eProc_PlayerIsDead -1", ai[-1]]):
            with self.subTest(events=altered), self.assertRaises(ValueError):
                self.verify(trace(), altered)

    def test_button_hits_require_motion(self):
        self.probe.positions = dict.fromkeys(self.probe.positions, (0, 0, 0))
        with self.assertRaisesRegex(ValueError, "did not move"):
            self.verify(trace(), events())

    def test_complete_offline_capture_and_host_crosscheck(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            campaign = Campaign(folder/"campaign.json", ["Bonux", "Mapmonde"], "Bonux")
            campaign.advance("Mapmonde")
            (folder/"1.trace").write_text(trace())
            (folder/"2.trace").write_text("VISIT 1 Mapmonde\n")
            (folder/"1.trace.ai").write_text("\n".join(events()))
            world = folder/"session.world.log"
            with (folder/"receipts.jsonl").open("w") as receipts, world.open("w") as host, \
                    (folder/"1.interaction.log").open("w") as src, (folder/"2.interaction.log").open("w") as dst:
                for t in range(1, EXIT+61):
                    row = snapshot(t)
                    receipts.write(json.dumps(row)+"\n")
                    level = row[1].split("$")[0]
                    (src if t <= EXIT else dst).write(f"LEVEL {t} {local(t)} {level}\n")
                    host.write(f"OWNERS {t} 11 22 33 44\n")
                    parts = row[-1]
                    del parts["ACTIVE"]
                    parts["LIFE"] += ["0"]*4
                    for kind, fields in parts.items():
                        host.write(f"{kind} {t} {' '.join(fields)}\n")
            report = bonus.audit(folder)
            self.assertEqual(report["strokes"], STROKES)
            self.assertEqual((report["release"], report["choice"], report["option"]), (RELEASE, CHOICE, 1))
            self.assertEqual((report["arrival"], report["shared_ticks"]), (EXIT+1, EXIT+60))
            world.write_text(world.read_text().replace(f"KEYS {CHOICE} 2 ", f"KEYS {CHOICE} 0 "))
            with self.assertRaisesRegex(ValueError, "Host and peers disagree"):
                bonus.audit(folder)


if __name__ == "__main__":
    unittest.main()
