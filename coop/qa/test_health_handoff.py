"""Offline evidence fixtures: python -B -m unittest qa.test_health_handoff."""
from hashlib import sha256
import json
from pathlib import Path
import struct
import tempfile
import unittest

from net.checkpoints import checksum
from net.test_progress import world_snapshot
from qa import health_handoff as qa


EPOCH = 0xfedcba9876543210
# Distinct H, C and B; sparse P3. Only P4 has guest continuation.
BLOCK = bytes.fromhex("""
    4f485031 0b09 0000 1032547698badcfe 1b1e6e0c
    01000000 1b1e6e0c
    02000000 08286e00
    00000000 00000000
    ffffffff 11326e0f
    00000000
""")
OLD = world_snapshot("Learn_10", 2, player=True, keys=(962,), cage_count=9)


def signed(body):
    return body+struct.pack("<I", checksum(body))


ENTRY = signed(b"OSP3"+OLD[4:-4]+BLOCK)


def changed(raw, offset, data):
    return raw[:offset]+data+raw[offset+len(data):]


class EntryTest(unittest.TestCase):
    def test_strict_separation(self):
        world, block = qa.decode(ENTRY, "learn_10", 2)
        self.assertEqual(world, (0x80000002, 9))
        self.assertEqual((block.epoch, block.fixed), (EPOCH, (27, 30, 110, 12)))
        self.assertEqual(block.rows[3], (0xffffffff, 17, 50, 110, 15))
        self.assertEqual(qa.decode(OLD, "Learn_10", 2, legacy=True), (world, None))
        for bad in (OLD, ENTRY[:-1], ENTRY+b"\0", changed(ENTRY, 1552, b"\7")):
            with self.assertRaises(ValueError):
                qa.decode(bad, "Learn_10", 2)
        with self.assertRaises(ValueError):
            qa.decode(ENTRY, "Learn_10", 1)
        with self.assertRaises(ValueError):
            qa.decode(ENTRY, "Learn_30", 2)

    def test_resealed_corruption(self):
        bad = [(40, b"\1"), (56, b"\1"), (60, b"\x33"), (64, b"\4"), (64+28, ENTRY[64:92]),
               (64+28+24, b"\2"), (64+22, b"\0"), (64+28*7+23, b"\0"), (64+28*8+23, b"\1")]
        bad += [(1520+at, value) for at, value in (
            (0, b"OHP2"), (4, b"\x1b"), (5, b"\x0d"), (6, b"\1"), (7, b"\1"), (8, bytes(8)),
            (20, bytes(4)), (28, BLOCK[20:24]), (27, b"\x1b"), (36, b"\1"), (43, b"\1"),
            (48, b"\0"), (49, b"\x10"), (50, b"\x6d"), (51, b"\x33"), (52, b"\1"), (55, b"\1"))]
        for offset, value in bad:
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                qa.decode(signed(changed(ENTRY[:-4], offset, value)), "Learn_10", 2)

    def test_absent_p1_no_promotion(self):
        raw = changed(changed(BLOCK, 4, b"\x0a\x08"), 20, bytes(8))
        block = qa.health(raw)
        sparse = qa.Frame(3, "learn_10", (0, 2, 0, 0xffffffff), (None, (1, 30), None, (17, 50)), None, "")
        self.assertEqual(qa.compare(sparse, block, EPOCH), [4])
        self.assertEqual(qa.compare(sparse, block, EPOCH+1), [])
        empty = BLOCK[:4]+bytes(4)+BLOCK[8:20]+bytes(36)
        self.assertEqual(qa.health(empty).fixed, block.fixed)


def fixture(folder, cold=False):
    """Make a whole private capture; never read or write an installed save."""
    meta = dict(level="Learn_10", previous="Jail_20", revision=2, version=1,
                visited=["Jail_20", "Learn_10"], entry=[0, 0, 0], campaign_id="a"*32,
                entry_sha256=sha256(ENTRY).hexdigest())
    meta["sha256"] = sha256(json.dumps(meta, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
    raw = json.dumps(meta, indent=2).encode()
    tag = sha256(repr(("a"*32, 2)).encode()+raw).hexdigest()[:20]
    name = f"campaign.json.{tag}.osc.entry"
    for key, data in (("campaign.json", raw), (name, ENTRY)):
        (folder/key).write_bytes(data)
        spare = key+(".recovery" if key == "campaign.json" else ".reserve")
        seal = key if key == "campaign.json" else spare
        (folder/spare).write_bytes(sha256((seal+"\0").encode()+data).digest()+data)
    if not cold:
        (folder/"checkpoint-state.exit").write_bytes(ENTRY)
        (folder/"exit-proof.txt").write_text("2 Jail_20 learn_10 0\n")
        (folder/"transition.txt").write_text("2 learn_10\n")
        (folder/"transition-entry.txt").write_text("2 0 0 0\n")
    (folder/"checkpoint-state.entry").write_bytes(ENTRY)
    (folder/"checkpoint.log").write_text("ENTRY Learn_10 PLAYER\n")
    frames, lines = [], []
    for tick in range(1, 3 if cold else 5):
        leaving = not cold and tick <= 2
        level = "Jail_20" if leaving else "Learn_10"
        frames.append(json.dumps([tick, level]))
        hp2, cap2 = (8, 40) if leaving else (12, 30)
        hp4, cap4 = (12, 30) if cold else (17, 50)
        lines += [f"LIFE {tick} 0 0 0 0 0", f"OWNERS {tick} 1 2 0 4294967295",
                  f"EXTRA {tick} 8 0 0 0 0 0 1 2 3 {hp4} {cap4}", f"MAXHP {tick} 30 {cap2}"]
        if cold or tick != 2:
            # Charge decreases from both bits to just key 962 at departure.
            words = [0]*45
            words[30] = 0x80000006 if leaving else 0x80000002
            lines += [f"FLAGS {tick} 0 0 0 9 0 0 0", f"CELLS {tick} "+" ".join(map(str, words))]
        lines.append(f"WORLD {tick} 27 {hp2} 0 0")
    (folder/"host.world.log").write_text("\n".join(lines)+"\n")
    (folder/"frames.jsonl").write_text("\n".join(frames)+"\n")
    return name


class AuditTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.play = Path(work.name)
        self.cold = self.play/"cold"
        self.cold.mkdir()
        self.primary = fixture(self.play)
        fixture(self.cold, cold=True)

    def test_exact_capture_and_entry_restart(self):
        before = {p: p.read_bytes() for p in self.play.rglob("*") if p.is_file()}
        report = qa.audit(self.play, EPOCH, self.cold)
        self.assertEqual(report["departure"], [1, 2, 4])
        self.assertEqual(report["continuous"], [1, 4])
        self.assertEqual(report["nondefault"], [1, 4])
        self.assertEqual(report["restart"]["compared"], [1])
        self.assertEqual(before, {p: p.read_bytes() for p in self.play.rglob("*") if p.is_file()})
        with self.assertRaises(ValueError):
            qa.audit(self.play, EPOCH-1)

    def test_replaced_owner_cannot_claim_guest_row(self):
        path = self.play/"host.world.log"
        text = path.read_text()
        for t in (3, 4):
            text = text.replace(f"OWNERS {t} 1 2 0 4294967295", f"OWNERS {t} 1 2 0 5")
            text = text.replace(f"EXTRA {t} 8 0 0 0 0 0 1 2 3 17 50", f"EXTRA {t} 8 0 0 0 0 0 1 2 3 12 30")
        path.write_text(text)
        self.assertEqual(qa.audit(self.play, EPOCH)["continuous"], [1])

    def test_native_baseline_and_cold_unmatched(self):
        fixed = "OHP1 ENTRY Learn_10 0 0 0 0 27 30 110 12\n"
        second = "OHP1 UNMATCHED Learn_10 0 2 2 12 0 0 0 0\n"
        fourth = "OHP1 ENTRY Learn_10 0 4 4294967295 14 17 50 110 15\n"
        exit_rows = (
            "OHP1 EXIT Jail_20 2 0 0 0 27 30 110 12\n"
            "OHP1 EXIT Jail_20 2 1 1 1 27 30 110 12\n"
            "OHP1 EXIT Jail_20 2 2 2 2 8 40 110 0\n"
            "OHP1 EXIT Jail_20 2 4 4294967295 4 17 50 110 15\n")
        survey = self.play/"survey.log"
        cold = self.cold/"survey.log"
        survey.write_text(exit_rows+fixed+second+fourth)
        cold.write_text(fixed+second+"OHP1 UNMATCHED Learn_10 0 4 4294967295 14 0 0 0 0\n")
        self.assertEqual(qa.audit(self.play, EPOCH, self.cold)["survey"]["entry"][4][-1][-1], 15)
        checkpoint = "SURVEY Jail_20 CAPTURE\n" + exit_rows.replace("27 30", "12 30")
        survey.write_text(checkpoint+"SURVEY Jail_20 DEPARTURE\n"+exit_rows+fixed+second+fourth)
        self.assertEqual(qa.audit(self.play, EPOCH)["survey"]["exit"][0][-1][0], 27)
        survey.write_text("SURVEY Jail_20 CAPTURE\n"+exit_rows+fixed+second+fourth)
        with self.assertRaisesRegex(ValueError, "missing rows"):
            qa.audit(self.play, EPOCH)
        survey.write_text(exit_rows+fixed+second+fourth)
        cold.write_text(fixed+second+fourth)
        with self.assertRaisesRegex(ValueError, "Unmatched P4"):
            qa.audit(self.play, EPOCH, self.cold)
        for bad in (fourth.replace("110 15", "110 17"), fourth+fourth, fourth.replace("10 0 4", "10 1 4")):
            survey.write_text(exit_rows+fixed+second+bad)
            with self.assertRaises(ValueError):
                qa.audit(self.play, EPOCH)

    def test_detect_resets_and_bad_frames(self):
        for cold, old, new in (
                (False, "WORLD 2 27", "WORLD 2 12"), (False, "WORLD 3 27", "WORLD 3 12"),
                (False, "WORLD 4 27", "WORLD 4 30"), (False, "MAXHP 4 30", "MAXHP 4 40"),
                (False, "1 2 3 17 50\nMAXHP 3", "1 2 3 17 40\nMAXHP 3"),
                (False, "LIFE 2 0", "LIFE 2 8"), (False, "EXTRA 3 8", "EXTRA 3 4"),
                (False, "OWNERS 2 1 2", "OWNERS 2 1 9"), (False, "2147483650", "2147483654"),
                (False, "MAXHP 2", "MAXHP 2 30 40\nMAXHP 2"), (False, "MAXHP 3 30 30\n", ""),
                (True, "WORLD 1 27", "WORLD 1 30"), (True, "WORLD 2 27", "WORLD 2 12")):
            path = (self.cold if cold else self.play)/"host.world.log"
            original = path.read_text()
            with self.subTest(cold=cold, old=old), self.assertRaises(ValueError):
                path.write_text(original.replace(old, new))
                qa.audit(self.play, EPOCH, self.cold)
            path.write_text(original)

    def test_no_repair_or_osc_overlay(self):
        for path in (self.play/self.primary, self.play/(self.primary+".reserve"), self.play/"campaign.json.recovery",
                     self.play/"checkpoint-state.exit", self.play/"checkpoint-state.entry",
                     self.cold/"checkpoint-state.entry", self.cold/"checkpoint.log"):
            original = path.read_bytes()
            damaged = original+b"RESTORE CP2 Learn_10 3\n"
            path.write_bytes(damaged)
            with self.subTest(path=path), self.assertRaises(ValueError):
                qa.audit(self.play, EPOCH, self.cold)
            self.assertEqual(path.read_bytes(), damaged)
            path.write_bytes(original)
        (self.play/"wipe.txt").write_text("2")
        with self.assertRaises(ValueError):
            qa.audit(self.play, EPOCH)

    def test_contradictory_native_receipts(self):
        state = self.cold/"checkpoint-state.log"
        state.write_text("APPLIED Learn_10 500 OSC5 4 0 0 52 e8e4a7bb\n")
        with self.assertRaisesRegex(ValueError, "Full checkpoint"):
            qa.audit(self.play, EPOCH, self.cold)
        (self.play/"entry-update.log").write_text("ENTRY Learn_10\nFLAGS 1\nCELLS 1\nAPPLIED 0\n")
        with self.assertRaisesRegex(ValueError, "Early application"):
            qa.audit(self.play, EPOCH)

    def test_socket_cap_disagreement(self):
        host = (self.play/"host.world.log").read_text().splitlines()
        for seat in (1, 2, 4):
            lines = [f"ID {seat}", "LEVEL 1 Jail_20"]
            for line in host:
                kind, tick, *_ = line.split()
                if line.startswith("LIFE 3 "):
                    lines.append("LEVEL 3 Learn_10 0 0 0")
                if kind in ("LIFE", "MAXHP", "EXTRA", "WORLD"):
                    lines.append(line)
                elif kind == "OWNERS":
                    lines.append(f"ACTIVE {tick} 11")
            (self.play/f"peer-{seat}.log").write_text("\n".join(lines)+"\n")
        self.assertEqual(qa.audit(self.play, EPOCH)["frames"][2]["peers"], "all H/C")
        path = self.play/"peer-4.log"
        path.write_text(path.read_text().replace("MAXHP 3 30 30", "MAXHP 3 40 30"))
        with self.assertRaisesRegex(ValueError, "P4 MAXHP"):
            qa.audit(self.play, EPOCH)
