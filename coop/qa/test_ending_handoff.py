"""Offline only: python -B -m unittest qa.test_ending_handoff"""
from contextlib import contextmanager
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from net import host
from net.campaign import Campaign
from net.health_transfer import HealthBlock, encode
from net.progress import Progress
from net.test_health_transfer import seal as checksum
from net.test_progress import world_snapshot
from qa import ending_handoff as check
from qa import ending_handoff_live as live
from qa.test_bonus_finish import application


EXIT = 4663
ENTRY = (0, 0, 0)


def seal(folder, earned=False, version=1):
    info = dict(version=version, mode="ending-resume" if earned else "diagnostic-start",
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


def make_traces(folder, base, revision=None):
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
    revision = revision or (2 if base else 1)
    prefix = f"Resuming ending End_10 {base}\n" if base else ""
    (folder/"host.log").write_text(prefix+f"""Recording End_10 in C:/probe/a.trace
CAMPAIGN {revision} End_10 {base+1}
Changing level End_10 -> Staff_10
Recording Staff_10 in C:/probe/b.trace
CAMPAIGN {revision+1} Staff_10 {end+1}
Session complete
Recorded host world C:/probe/session.world.log
""")


def make_frames(folder, base, current=None):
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
        if current and t != end:
            common[:0] = [f"{kind} {t} {values}" for kind, values in current]
        if not current and t == base+1:
            host.extend([f"FLAGS {t} 0 0 255 0 0 0 0", f"CELLS {t}"+" 0"*45])
        if current and t >= end+2:
            pair.insert(0, f"MOVIE {t} {end+1} 17 {end+2}")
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
            self.assertNotIn("verified_earned_handoff", result)
            with self.assertRaisesRegex(ValueError, "predecessor"):
                check.earned_entry(origin)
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


class StoryHandoff(unittest.TestCase):
    """Disposable protocol fixtures only. Never invoke the recorder or a game."""
    base = 99000

    @classmethod
    def setUpClass(cls):
        scratch = tempfile.TemporaryDirectory()
        cls.addClassCleanup(scratch.cleanup)
        source = cls.source = Path(scratch.name)/"source"
        folder = cls.folder = Path(scratch.name)/"ending-resume"
        source.mkdir()
        folder.mkdir()
        levels = ["Jail_10", "Rhop_10", "End_10", "Staff_10"]
        game = Campaign(source/"campaign.json", levels, "Jail_10", dedicated=True)
        game.advance("Rhop_10")
        base, end = cls.base, cls.base+EXIT

        def transition(root, game, tick, target, group, epoch):
            fixed = (12, 30, 110, 12)
            rows = tuple((seat, *fixed) for seat in range(1, 5))
            block = encode(HealthBlock(15, 15, epoch, fixed, rows))
            data = checksum(b"OSP3"+world_snapshot(target, tick, player=True)[4:-4]+block)
            route = host.Route(game, story=True)
            route.resume_ending(root/"campaign.json", check.PERMISSION, 0)
            from net.test_completion import pair
            pair(route, tick)
            (root/"transition.txt").write_text(f"{tick} {target}\n")
            (root/"transition-entry.txt").write_text(f"{tick} 0 0 0\n")
            (root/"exit-proof.txt").write_text(f"{tick} {game.level} {target} {group}\n")
            (root/"checkpoint-state.exit").write_bytes(data)
            receipt = (root/"transition-entry.txt").read_bytes()
            host.next_map(root, route, check.PERMISSION)
            (root/"transition-entry.txt").write_bytes(receipt)
            route.prepare_entry = Progress.prepare_transfer(data)
            pair(route, tick+1)
            return data

        incoming = transition(source, game, base, "End_10", 0, 71)
        live.stage(source, folder)
        game = Campaign(folder/"campaign.json", levels, dedicated=True)
        outgoing = transition(folder, game, end, "Staff_10", 1, 72)
        final = folder/"final"
        final.mkdir()
        (folder/"checkpoint-state.entry").write_bytes(incoming)
        (final/"checkpoint-state.entry").write_bytes(outgoing)
        (final/"checkpoint.log").write_text("ENTRY end_10 PLAYER\nENTRY staff_10 PLAYER\n")
        lines = application("End_10", incoming)+application("Staff_10", outgoing)
        (final/"entry-update.log").write_text(lines)
        for level, tick, raw in (("End_10", base, incoming), ("Staff_10", end, outgoing)):
            env = dict(OSO_EXPECT_MAP=level, OSO_PLAYERS="4", OSO_HEALTH_TRANSFER="1",
                       OSO_TICK_BASE=str(tick), OSO_ENTRY="0 0 0", OSO_HEALTH_EPOCH="72",
                       OSO_HEALTH_ENTRY=f"{tick}:{raw[-4:][::-1].hex()}")
            if level == "Staff_10":
                env["OSO_CREDITS_ENTRY"] = f"{end} End_10 Staff_10 1 1"
            live.observe_launch(folder, env, level)
        make_traces(folder, base, 3)
        log = folder/"host.log"
        report = host.recovery_report(source/"campaign.json")
        log.write_text("Campaign recovery "+json.dumps(report, sort_keys=True)+
                       "\nOnline campaign End_10 visit 3 save campaign.json\n"+
                       log.read_text().replace("Recording End_10", "Starting End_10\nRecording End_10"))
        fields = [(row.split()[0], row.split(" ", 2)[2]) for row in lines.splitlines()[4:6]]
        make_frames(folder, base, fields)
        seal(folder, True, 2)

    @contextmanager
    def change(self, path, raw):
        prior = path.read_bytes()
        manifest = self.folder/"handoff.json"
        original = manifest.read_bytes()
        self.assertNotEqual(prior, raw)
        try:
            path.write_bytes(raw)
            seal(self.folder, True, 2)
            yield
        finally:
            path.write_bytes(prior)
            manifest.write_bytes(original)

    def test_complete_wire_and_inspection_only_journal_selection(self):
        source = self.source/"campaign.json.ending"
        target = self.folder/"campaign.json.ending"
        self.assertTrue(check.audit(self.folder, self.source)["verified_earned_handoff"])
        journal = host.StoryEnding.journal(source.read_bytes(), target.read_bytes())
        with self.change(source, journal), self.change(self.folder/"before"/source.name, journal):
            result = check.audit(self.folder, self.source)
            self.assertTrue(result["verified_earned_handoff"])
            self.assertEqual((result["departure"], result["movie_ticks"]), (self.base, 736))
            self.assertFalse(result["campaign_completion"])
            self.assertEqual(source.read_bytes(), journal)
        with self.change(target, journal):
            self.assertTrue(check.audit(self.folder, self.source)["verified_earned_handoff"])
            self.assertEqual(target.read_bytes(), journal)
        foreign = host.StoryEnding.journal(b"OSE2 99000 0 "+b"a"*64+b"\n", target.read_bytes())
        with self.change(target, foreign), self.assertRaisesRegex(ValueError, "journal predecessor"):
            check.audit(self.folder, self.source)

    def test_only_working_copy_normalizes_a_precommit_journal(self):
        source = self.source/"campaign.json.ending"
        selected = source.read_bytes()
        journal = host.StoryEnding.journal(selected, (self.folder/source.name).read_bytes())
        with self.change(source, journal), tempfile.TemporaryDirectory() as tmp:
            copy = Path(tmp)
            live.stage(self.source, copy)
            route = host.Route(check.committed(copy), story=True)
            self.assertEqual(route.resume_ending(copy/"campaign.json", check.PERMISSION, 0), self.base)
            self.assertEqual((copy/source.name).read_bytes(), selected)
            self.assertEqual((copy/"before"/source.name).read_bytes(), journal)
            self.assertEqual(source.read_bytes(), journal)

    def test_refuse_an_unearned_credits_child(self):
        env = dict(OSO_EXPECT_MAP="Staff_10", OSO_HEALTH_TRANSFER="1", OSO_PLAYERS="4",
                   OSO_TICK_BASE="103663", OSO_CREDITS_ENTRY="103663 End_10 Staff_10 1 0")
        with self.assertRaisesRegex(ValueError, "unearned credits child"):
            live.observe_launch(self.folder, env, "Staff_10")

    def test_source_must_be_the_actual_current_clean_entry(self):
        game, tick = check.earned_entry(self.source)
        slot = Progress.for_campaign(self.source/"campaign.json", game.revision)
        stamp = self.source/"campaign.json.ending"
        for path, raw in ((stamp, check.stamp(game, tick)), (stamp, stamp.read_bytes()[:-1]),
                          (self.source/"exit-proof.txt", b"99000 Jail_10 End_10 0\n"),
                          (self.source/"exit-proof.txt", b"99000 Rhop_10 End_10 1\n"),
                          (self.source/"exit-proof.txt", b"99000 Rhop_10\nEnd_10 0\n"),
                          (self.source/"transition-entry.txt", b"99000 0 1 0\n"),
                          (self.source/"transition.txt", b"99001 End_10\n"),
                          (slot.entry, b"wrong primary"),
                          (slot.entry_reserve, b"wrong generation"),
                          (self.source/"checkpoint-state.exit", b"wrong transfer")):
            with self.subTest(path=path), self.change(path, raw):
                with self.assertRaises(ValueError):
                    check.earned_entry(self.source)
                self.assertEqual(path.read_bytes(), raw)
        with tempfile.TemporaryDirectory() as tmp:
            copy = Path(tmp)/"source"
            shutil.copytree(self.source, copy)
            (copy/"checkpoint.txt").write_bytes(b"CP1 End_10 99011 1 2 3 4 5 6\n")
            (copy/"checkpoint-state.bin").write_bytes(world_snapshot("End_10", 99011))
            slot = Progress.for_campaign(copy/"campaign.json", game.revision)
            self.assertEqual(slot.save(copy, "End_10"), 99011)
            with self.assertRaisesRegex(ValueError, "clean primary"):
                check.earned_entry(copy)

    def test_refuse_diagnostic_source_before_capture(self):
        with patch.object(live, "run", side_effect=AssertionError("unexpected capture")), \
                patch.object(live, "digest", side_effect=AssertionError("unexpected host access")):
            with self.assertRaisesRegex(ValueError, "diagnostic source"):
                live.record(self.source.parent/"diagnostic-start")

    def test_resealed_wrong_departure_launch_application_and_generation(self):
        for name, old, new in (("launch.log", b"Staff_10 1 1", b"Staff_10 1 0"),
                               ("launch.log", b'"72"', b'"71"'),
                               ("launch.log", b"99000:", b"99001:"),
                               ("final/entry-update.log", b"APPLIED 1", b"APPLIED 0"),
                               ("final/checkpoint.log", b"ENTRY staff_10", b"REJECT staff_10"),
                               ("final/checkpoint-state.entry", b"OSP3", b"OSP2"),
                               ("before/exit-proof.txt", b"Rhop_10", b"Jail_10"),
                               ("campaign.json.ending", b"99000", b"99001")):
            path = self.folder/name
            with self.subTest(name=name), self.change(path, path.read_bytes().replace(old, new, 1)):
                with self.assertRaises(ValueError):
                    check.audit(self.folder, self.source)
        path = self.folder/"campaign.json.ending"
        moved = host.StoryEnding(99001, self.base+EXIT).pending(check.committed(self.folder))
        with self.change(path, moved), self.assertRaisesRegex(ValueError, "this departure"):
            check.audit(self.folder, self.source)

    def test_journal_needs_the_committed_member_and_checksum(self):
        source = self.source/"campaign.json.ending"
        target = self.folder/"campaign.json.ending"
        valid = host.StoryEnding.journal(source.read_bytes(), target.read_bytes())
        foreign = host.StoryEnding.journal(b"OSE2 99000 0 "+b"a"*64+b"\n", target.read_bytes())
        corrupt = valid[:6]+b"0"*64+valid[70:]
        for path, data in ((source, foreign), (source, corrupt), (target, corrupt),
                           (source, target.read_bytes()), (target, source.read_bytes())):
            with self.subTest(path=path), self.change(path, data):
                with self.assertRaises(ValueError):
                    check.audit(self.folder, self.source)
                self.assertEqual(path.read_bytes(), data)

    def test_v2_cannot_be_relabelled_as_an_archive(self):
        manifest = self.folder/"handoff.json"
        original = manifest.read_bytes()
        try:
            seal(self.folder, True)
            with self.assertRaisesRegex(ValueError, "invalid End_10 stamp"):
                check.audit(self.folder, self.source)
        finally:
            manifest.write_bytes(original)

    def test_all_four_peers_must_see_fresh_native_credits(self):
        movie = b"MOVIE 103665 103664 17 103665"
        for name in ("session.world.log", *(f"peer-{n}.log" for n in range(1, 5))):
            path = self.folder/name
            with self.subTest(name=name), self.change(path, path.read_bytes().replace(movie, movie[:-1]+b"4")):
                with self.assertRaisesRegex(ValueError, "movie|MOVIE"):
                    check.audit(self.folder, self.source)


if __name__ == "__main__":
    unittest.main()
