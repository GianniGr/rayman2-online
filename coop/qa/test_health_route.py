"""Offline only. No engines, campaign writers or mutable archive fixtures."""
from dataclasses import replace
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import health_handoff as hp, health_route as route
from qa.test_health_handoff import ENTRY, EPOCH


FIXED = (27, 30, 110, 12)
GUESTS = ((2, 12, 30, 110, 12), (3, 8, 40, 110, 5), (4, 17, 50, 110, 15))
ZERO = (0,)*5
HUB = hp.Health(15, 15, EPOCH, FIXED, ((1, *FIXED), *GUESTS))
PLAY = hp.Health(14, 14, EPOCH, (27, 30, 110, 27), (ZERO, *GUESTS))
WORLD = (0x80000002, 9)


class Routing(unittest.TestCase):
    def test_direct_bonus_has_no_personal_awards(self):
        fixed = (28, 30, 110, 28)
        bonus = hp.Health(1, 1, EPOCH, fixed, ((1, *fixed), ZERO, ZERO, ZERO))
        route.continuity("Bonux", bonus, None)
        for bad in (replace(bonus, fixed=(3, 3, 110, 3)), replace(bonus, fixed=FIXED),
                    replace(bonus, fixed=(28, 30, 110, 12)),
                    replace(bonus, presence=15, continuation=15,
                            rows=tuple((s, *fixed) for s in range(1, 5)))):
            with self.assertRaises(ValueError):
                route.continuity("Bonux", bad, None)

    def test_unequal_chain_through_parked_hub(self):
        route.continuity("Jail_20", HUB, None)
        route.continuity("Learn_10", HUB, HUB)
        route.continuity("Mapmonde", PLAY, HUB)
        for bad in (replace(PLAY, fixed=FIXED), replace(PLAY, continuation=12), HUB,
                    replace(PLAY, rows=(ZERO, GUESTS[1], GUESTS[0], GUESTS[2])),
                    replace(PLAY, rows=(ZERO, (2, *PLAY.fixed), *GUESTS[1:]))):
            with self.assertRaises(ValueError):
                route.continuity("Mapmonde", bad, HUB)

    def test_inconclusive_default_full_equal_or_reset(self):
        for h in (12, 30, 26):
            with self.assertRaises(ValueError):
                route.continuity("Learn_10", replace(HUB, fixed=(h, 30, 110, 12)), HUB)
        equal = replace(HUB, rows=tuple((seat, *FIXED) for seat in range(1, 5)))
        with self.assertRaisesRegex(ValueError, "unequal"):
            route.continuity("Jail_20", equal, None)

    def test_supervisor_epoch_must_span_all_engine_visits(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            path = folder/"engines.jsonl"
            rows = [[s, EPOCH] for s in route.STORY]
            path.write_text("\n".join(map(json.dumps, rows)))
            self.assertEqual(route.listener(folder, route.STORY), EPOCH)
            for bad in (rows[:-1], rows+[rows[-1]], rows[:-1]+[["Learn_30", EPOCH-1]]):
                path.write_text("\n".join(map(json.dumps, bad)))
                with self.assertRaises(ValueError):
                    route.listener(folder, route.STORY)


class Capture(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)

    def test_full_socket_health_and_exact_level(self):
        rows = []
        for t in (1, 2, 3):
            rows.extend([f"LIFE {t} 0 0 0 0 0", f"OWNERS {t} 1 2 3 4",
                         f"MAXHP {t} 30 30", f"EXTRA {t} 12 0 0 0 8 40 0 0 0 17 50",
                         f"SCENE {t} 0", f"EGATE {t} 0", f"KEYS {t} 1 0 0 0",
                         f"STATE {t} 1 2 3 1 1 2 3", f"WORLD {t} 27 12 0 0"])
        (self.folder/"host.world.log").write_text("\n".join(rows)+"\n")
        for s in range(1, 5):
            peer = self.folder/f"peer-{s}.log"
            text = f"ID {s}\nLEVEL 1 Learn_30 0 1 1\n"
            for line in rows:
                kind, t, *_ = line.split()
                if kind == "LIFE":
                    line = f"LIFE {t} 0 0"
                elif kind == "OWNERS":
                    line = f"ACTIVE {t} 15"
                text += line+"\n"
            peer.write_text(text)
        levels = {1: ("learn_30", [0, 1, 1])}
        frames = route.wire(self.folder, levels, 3)
        self.assertEqual(frames[3].hc, ((27, 30), (12, 30), (8, 40), (17, 50)))
        for old, new in (("MAXHP 3 30 30", "MAXHP 3 30 40"), ("17 50", "17 40"),
                         ("ACTIVE 2 15", "ACTIVE 2 7"), ("LEVEL 1 Learn_30 0", "LEVEL 1 Learn_30 1"),
                         ("KEYS 2 1", "KEYS 2 0"), ("WORLD 2 27", "WORLD 2 12")):
            peer.write_text(text.replace(old, new))
            with self.subTest(old=old), self.assertRaises(ValueError):
                route.wire(self.folder, levels, 3)

    def cold(self):
        # Reuse T51's World section for the pre-AI receipt; no saved visit is written.
        values = {(r[3], r[8]): int.from_bytes(r[-1], "little")
                  for r in hp.SCRIPT.iter_unpack(ENTRY[64:1520])}
        flags = " ".join(str(values[i, 0]) for i in hp.FIELDS)
        cells = " ".join(str(values[42, i]) for i in range(1, 46))
        (self.folder/"entry-update.log").write_text(
            f"ENTRY Learn_30\nFLAGS 1 {flags}\nCELLS 1 {cells}\nAPPLIED 1\nFLAGS 2 {flags}\nCELLS 2 {cells}\n")
        (self.folder/"checkpoint.log").write_text("ENTRY Learn_30 PLAYER\n")
        (self.folder/"survey.log").write_text("OHP1 ENTRY Learn_30 0 0 0 0 27 30 110 27\n"+
            "".join(f"OHP1 UNMATCHED Learn_30 0 {s} {s} {s+10} 0 0 0 0\n" for s in route.GUESTS))
        meta = dict(level="Learn_30", previous="Mapmonde", entry_sha256="unused")
        frames = {t: hp.Frame(t, "learn_30", (1, 2, 3, 4), ((27, 30),)+((12, 30),)*3, WORLD, "")
                  for t in range(1, 65)}
        return frames, {987: (meta, Path("slot"), ENTRY, WORLD, PLAY)}

    def test_cold_recycled_owners_and_late_drift(self):
        frames, entries = self.cold()
        report, = route.post_load(self.folder, frames, entries, EPOCH+1, cold=True)
        self.assertEqual(report["checked"], [1, 64])
        self.assertEqual(report["native"]["entry"][3][0], "UNMATCHED")
        with self.assertRaisesRegex(ValueError, "epoch"):
            route.post_load(self.folder, frames, entries, EPOCH, cold=True)
        frames[63] = replace(frames[63], hc=((27, 30), (12, 30), (8, 40), (12, 30)))
        with self.assertRaisesRegex(ValueError, "Cold guest"):
            route.post_load(self.folder, frames, entries, EPOCH+1, cold=True)
        frames[63] = replace(frames[63], hc=((30, 30),)+((12, 30),)*3)
        with self.assertRaisesRegex(ValueError, "P1 tick 63"):
            route.post_load(self.folder, frames, entries, EPOCH+1, cold=True)

    def test_cold_rejects_reclaim_late_bind_wrong_world_or_restore(self):
        for name, old, new in (
                ("survey.log", "UNMATCHED Learn_30 0 2", "ENTRY Learn_30 0 2"),
                ("survey.log", "0 0 0 0\n", "8 40 110 5\n"),
                ("survey.log", "0 0 0 0\n", "0 0 0 0\nOHP1 BIND Learn_30 6 3 3 18 8 40 110 5\n"),
                ("survey.log", "0 0 0 0 27", "1 0 0 0 27"),
                ("entry-update.log", "2147483650", "2147483654"),
                ("checkpoint.log", "PLAYER", "PLAYER\nRESTORE CP2 Learn_30 987 WIPE")):
            frames, entries = self.cold()
            path = self.folder/name
            path.write_text(path.read_text().replace(old, new))
            with self.subTest(name=name, old=old), self.assertRaises(ValueError):
                route.post_load(self.folder, frames, entries, EPOCH+1, cold=True)

    def test_native_held_and_early_matched_rows(self):
        frames, entries = self.cold()
        visit = entries[987]
        start = replace(frames[1], hc=tuple(r[1:3] for r in HUB.rows))
        fixed = "OHP1 EXIT Mapmonde 1751 0 0 0 27 30 110 27\n"
        active = "OHP1 ENTRY Learn_30 0 0 0 0 27 30 110 27\n"
        for seat, *health in GUESTS:
            values = " ".join(map(str, health))
            fixed += f"OHP1 EXIT Mapmonde 1751 {seat} {seat} {seat+10} {values}\n"
            active += f"OHP1 ENTRY Learn_30 0 {seat} {seat} {seat+20} {values}\n"
        path = self.folder/"survey.log"
        path.write_text(fixed+active)
        self.assertEqual(route.native(self.folder, visit, start)["entry"][3][-1], GUESTS[1][1:])
        self.assertEqual(hp.compare(start, PLAY, EPOCH), [1, 2, 3, 4])
        with self.assertRaisesRegex(ValueError, "P4"):
            hp.compare(replace(start, hc=(*start.hc[:3], (17, 40))), PLAY, EPOCH)
        path.write_text(fixed+active.replace("ENTRY Learn_30 0 2", "HELD Learn_30 0 2"))
        with self.assertRaisesRegex(ValueError, "early binding"):
            route.native(self.folder, visit, start)
        meta = dict(level="Mapmonde", previous="Learn_10")
        update = self.folder/"entry-update.log"
        update.write_text(update.read_text().replace("Learn_30", "Mapmonde"))
        held = active.replace("Learn_30", "Mapmonde").replace("110 27", "110 12")
        for s in route.GUESTS:
            held = held.replace(f"ENTRY Mapmonde 0 {s}", f"HELD Mapmonde 0 {s}")
        path.write_text(fixed.replace("Mapmonde", "Learn_10").replace("110 27", "110 12")+
                        "OHP1 EXIT Learn_10 1751 1 1 11 27 30 110 12\n"+held)
        arrival = replace(start, level="mapmonde", hc=((0, 0),)*4)
        self.assertEqual(route.native(self.folder, (meta, None, ENTRY, WORLD, HUB), arrival)
                         ["entry"][4][0], "HELD")


class Archives(unittest.TestCase):
    @unittest.skipUnless((hp.EVIDENCE/"diagnostic-bonux-finish-w39r_k1y").exists(), "No Bonux capture")
    def test_real_wins_and_replay_are_still_legacy(self):
        folder = hp.EVIDENCE/"diagnostic-bonux-finish-w39r_k1y"
        result = route.race(folder/"race", folder/"reload")
        self.assertEqual([lap["win"] for lap in result["laps"]], [2035, 4845])
        self.assertEqual((result["reset"], result["exit_tick"]), (3515, 4967))
        with self.assertRaisesRegex(ValueError, "OSP3"):
            hp.decode(hp.committed(folder)[2], "Mapmonde", 4967)

    @unittest.skipUnless((hp.EVIDENCE/"hub-resume-0ip589qs").exists(), "No hub capture")
    def test_real_marker_reversal_and_guests(self):
        result = route.gameplay(hp.EVIDENCE/"hub-resume-0ip589qs", 1, 1751)
        self.assertEqual(result["jump"], 1663)
        self.assertTrue(result["p1_reversal"])
        self.assertEqual(len(result["moves"]), 5)

    @unittest.skipUnless((hp.EVIDENCE/"hub-resume-0ip589qs").exists(), "No hub capture")
    def test_supervisor_primary_and_wrong_revision(self):
        folder = hp.EVIDENCE/"hub-resume-0ip589qs"
        meta, _, _ = hp.committed(folder)
        receipt = route.host.recovery_report(folder/"campaign.json")
        with patch.object(route, "load", return_value=receipt):
            self.assertEqual(route.supervisor(folder, meta)["selected"], "entry")
            with self.assertRaises(ValueError):
                route.supervisor(folder, dict(meta, revision=meta["revision"]-1))
        with patch.object(route, "load", return_value=dict(receipt, entry="reserve")):
            with self.assertRaises(ValueError):
                route.supervisor(folder, meta)
