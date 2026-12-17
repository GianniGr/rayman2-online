"""Offline only: python -B -m unittest qa.test_ending_handoff"""
from contextlib import contextmanager
import json
from pathlib import Path
import shutil
import tempfile
import unittest

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import ending_handoff as check


EXIT = 4663
ENTRY = (0, 0, 0)


def seal(folder, earned=False):
    info = dict(version=1, mode="ending-resume" if earned else "diagnostic-start",
                host_sha256="b"*64, rules_sha256=check.digest(check.RULES), files=check.inventory(folder))
    (folder/"handoff.json").write_text(json.dumps(info), encoding="ascii")


def make_save(folder, base):
    folder.mkdir()
    before = folder/"before"
    before.mkdir()
    path = folder/"campaign.json"
    game = Campaign(path, ["Jail_10", "End_10", "Staff_10"],
                    "Jail_10" if base else "End_10", dedicated=True)
    if base:
        incoming = world_snapshot("End_10", base, player=True)
        game.advance("End_10", ENTRY, prepare=Progress.prepare_transfer(incoming))
        (folder/"campaign.json.ending").write_bytes(check.stamp(game, base))
        source = folder.parent/"source"
        shutil.copytree(folder, source)
    else:
        (folder/check.DIAGNOSTIC).write_text("direct start")
    for file in folder.glob("campaign.json*"):
        if ".osc." not in file.name:
            shutil.copyfile(file, before/file.name)
    end = base+EXIT
    outgoing = world_snapshot("Staff_10", end, player=True)
    (folder/"checkpoint-state.exit").write_bytes(outgoing)
    game.advance("Staff_10", ENTRY, prepare=Progress.prepare_transfer(outgoing))
    if base:
        (folder/"campaign.json.ending").write_bytes(check.stamp(game, end))
    (folder/"transition.txt").write_text(f"{end} staff_10\n")
    (folder/"transition-entry.txt").write_text(f"{end} 0 0 0\n")
    (folder/"exit-proof.txt").write_text(f"{end} end_10 staff_10 1\n")


def make_traces(folder, base):
    end = base+EXIT
    (folder/"a.trace").write_text(f"""VISIT 1 end_10
EDGE 1 end_10 12 10 11 0 1 5
APPLIED 1 SCENE_TO_EXIT 1 {base+1}
EDGE 1 end_10 13 11 12 0 1 2
EDGE 1 end_10 1 0 0 1 1 14
EDGE 2 end_10 12 10 11 0 5 4
EDGE 4632 end_10 13 11 12 0 2 3
BOUNDARY {end} EXIT staff_10 0
""")
    (folder/"b.trace").write_text(f"""VISIT 1 staff_10
EDGE 1 staff_10 1 0 0 1 1 14
EDGE 1 staff_10 17 12 16 0 1 6
EDGE 2 staff_10 17 12 16 0 6 4
AUTO 2 SCENE 17 {end+1}
""")
    for name, pause, count in (("a", 1, EXIT), ("b", 2, check.FRAMES-EXIT)):
        text = f"PAUSE {pause} 1 0\n"
        text += "".join(f"LIFE {t} 0 0 0 0 0\n" for t in range(60, count+1, 60))
        (folder/f"{name}.life.log").write_text(text)
    revision = 2 if base else 1
    prefix = f"Resuming ending End_10 {base}\n" if base else ""
    (folder/"host.log").write_text(prefix+f"""Recording End_10 in C:/probe/a.trace
CAMPAIGN {revision} End_10 {base+1}
Changing level End_10 -> Staff_10
Recording Staff_10 in C:/probe/b.trace
CAMPAIGN {revision+1} Staff_10 {end+1}
Session complete
Recorded host world C:/probe/session.world.log
""")


def make_frames(folder, base):
    host, wire = [], []
    for t in range(base+1, base+check.FRAMES+1):
        end = base+EXIT
        if t == base+1:
            wire.append(f"LEVEL {t} End_10" + (" 0 0 0" if base else ""))
        if t == end+1:
            wire.append(f"LEVEL {t} Staff_10 0 0 0")
        scene = base+1 if t <= end else (0 if t == end+1 else end+1)
        actor = "12,Gen_Cinematique,THX_Spielberg" if t <= end else "17,Gen_Cinematique,OLD_THX"
        common = [f"MAXHP {t} 30 30", f"SCENE {t} {scene}", f"EGATE {t} 0",
                  f"EXTRA {t} 12 1 2 3 12 30 1 2 3 12 30",
                  f"KEYS {t} 0 0 0 0 1 1 1 1 6881281 6881281 6881281 6881281"]
        pair = [f"STATE {t} 1 2 3 1 1 2 3", f"WORLD {t} 12 12 1 0 {actor},78,0,0,0,0,0"]
        if t == base+1:
            host.extend([f"FLAGS {t} 0 0 255 0 0 0 0", f"CELLS {t}"+" 0"*45])
        host.extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} 1 2 3 4", *pair])
        wire.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", *pair])
    (folder/"session.world.log").write_bytes(("\n".join(host)+"\n").encode())
    names = [f"NAME {n} Player {n}" for n in range(1, 5)]
    body = "\n".join(["ROSTER 15", *names, "GENERATIONS 1 2 3 4", *wire])+"\n"
    for seat in range(1, 5):
        (folder/f"peer-{seat}.log").write_bytes(f"ID {seat}\n".encode()+body.encode())


def fixture(folder, base=0):
    make_save(folder, base)
    make_traces(folder, base)
    make_frames(folder, base)
    seal(folder, bool(base))


class EndingHandoff(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.root = Path(cls.temp.name)/"diagnostic-start"
        fixture(cls.root)

    @contextmanager
    def changed(self, name, old, new, *, reseal=True):
        path = self.root/name
        raw = path.read_bytes()
        manifest = self.root/"handoff.json"
        original = manifest.read_bytes()
        self.assertIn(old, raw)
        try:
            path.write_bytes(raw.replace(old, new, 1))
            if reseal:
                seal(self.root)
            yield
        finally:
            path.write_bytes(raw)
            manifest.write_bytes(original)

    def test_diagnostic_full_transfer(self):
        result = check.audit(self.root)
        self.assertEqual((result["revision"], result["credits"], result["agreed_ticks"]), (2, 4664, 5400))
        self.assertFalse(result["earned_entry"] or result["campaign_completion"])
        with self.assertRaisesRegex(ValueError, "branch"):
            check.audit(self.root, self.root)

    def test_prior_visit_required_and_bound_for_resume(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder, origin = Path(tmp)/"ending-resume", Path(tmp)/"source"
            fixture(folder, 99000)
            with self.assertRaisesRegex(ValueError, "branch"):
                check.audit(folder)
            result = check.audit(folder, origin)
            self.assertTrue(result["earned_entry"])
            self.assertFalse(result["campaign_completion"])
            self.assertEqual(result["exit"], 99000+EXIT)
            stamp = origin/"campaign.json.ending"
            bad = stamp.read_bytes().replace(b"99000", b"99001")
            stamp.write_bytes(bad)
            with self.assertRaisesRegex(ValueError, "unbound End_10"):
                check.audit(folder, origin)
            self.assertEqual(stamp.read_bytes(), bad)

    def test_exit_and_commit_require_independent_evidence(self):
        for file, old, new, error in [
                ("exit-proof.txt", b"staff_10 1", b"staff_10 0", "reviewed exit"),
                ("transition.txt", b"4663 ", b"4662 ", "transition"),
                ("transition-entry.txt", b"0 0 0", b"0 1 0", "native entry"),
                ("checkpoint-state.exit", b"OSP2", b"OSP1", "World differs"),
                ("host.log", b"CAMPAIGN 2 Staff_10 4664", b"CAMPAIGN 2 Staff_10 4665", "confirmation"),
                ("a.trace", b" EXIT ", b" TEST_EXIT ", "boundary"),
                ("a.trace", b"4632", b"4631", "late ending"),
                ("b.trace", b"17 4664", b"17 1", "movie tokens"),
                ("a.life.log", b"LIFE 60 ", b"DEATH 59 4\nLIFE 60 ", "native death")]:
            with self.subTest(file=file), self.changed(file, old, new):
                with self.assertRaisesRegex(ValueError, error):
                    check.audit(self.root)

    def test_wire_cannot_omit_a_guest_or_an_intermediate_frame(self):
        for file, old, new in [
                ("peer-2.log", b"ID 2", b"ID 3"),
                ("peer-3.log", b"GENERATIONS 1 2 3 4", b"GENERATIONS 1 2 5 4"),
                ("peer-4.log", b"ACTIVE 3 15", b"ACTIVE 3 7"),
                ("peer-1.log", b"LIFE 14 0 0\n", b""),
                ("peer-4.log", b"EXTRA 32 12 1 2 3 12", b"EXTRA 32 12 1 2 3 8"),
                ("peer-3.log", b"LEVEL 4664 Staff_10", b"LEVEL 4664 End_10"),
                ("peer-2.log", b"SCENE 4664 0", b"SCENE 4664 1"),
                ("peer-1.log", b"WORLD 5400 ", b"WORLD 5401 ")]:
            with self.subTest(file=file, record=old), self.changed(file, old, new):
                with self.assertRaises(ValueError):
                    check.audit(self.root)

    def test_raw_host_damage_or_missing_receipts(self):
        for old, new, error in [
                (b"WORLD 7 12 12", b"WORLD 7 12 8", "HP or LIFE"),
                (b"EXTRA 8 12 1 2 3 12 30 1 2 3 12", b"EXTRA 8 12 1 2 3 12 30 1 2 3 0", "HP or LIFE"),
                (b"OWNERS 21 1 2 3 4", b"OWNERS 21 1 2 3 5", "lost seat"),
                (b"SCENE 2 1\n", b"SCENE 2 1\nSCENE 2 1\n", "duplicate"),
                (b"STATE 4 1 2 3 1 1 2 3\n", b"", "incomplete"),
                (b"KEYS 4 0 0 0 0", b"KEYS 4 0 0 1 0", "non-neutral"),
                (b"12,Gen_Cinematique", b"13,Gen_Cinematique", "controller")]:
            with self.subTest(old=old), self.changed("session.world.log", old, new):
                with self.assertRaisesRegex(ValueError, error):
                    check.audit(self.root)

    def test_no_promotion_from_summary_or_tampered_capture(self):
        with self.changed("host.log", b"complete", b"missing", reseal=False):
            with self.assertRaisesRegex(ValueError, "inventory"):
                check.audit(self.root)
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp)/"result.json").write_text('{"players":4, "matched_ticks":5400}')
            with self.assertRaises(FileNotFoundError):
                check.audit(tmp)


if __name__ == "__main__":
    unittest.main()
