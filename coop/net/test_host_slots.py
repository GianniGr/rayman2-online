"""Offline save menu tests. Run python -B -m unittest net.test_host_slots."""
import hashlib
import os
from pathlib import Path
import stat
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from . import host_slots as slots
from .campaign import Campaign
from .progress import Progress
from .test_completion import credits, dismiss
from .test_progress import publish, world_snapshot


class HostSlots(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name) / "coop-saves"
        self.path = self.folder / "story.json"
        self.mirror = self.folder / "story.json.recovery"

    def seed(self, slot=1, level="Jail_20"):
        return Campaign(slots.slot_path(self.folder,slot), [level,"Learn_10"],
                        level, dedicated=True)

    def snapshot(self):
        return {p.name:(p.stat().st_mtime_ns,p.read_bytes())
                for p in self.folder.iterdir() if p.is_file()}

    def blocked(self):
        self.assertEqual(slots.describe(self.path), {"State":"unreadable"})
        self.assertEqual(slots.slot_labels(self.folder)[0],"1 CHECK SAVE")
        self.assertEqual(slots.slot_rows(self.folder)[0][1],"CANNOT READ CO-OP SAVE")
        with self.assertRaises(ValueError):
            slots.select_slot(self.folder,1)

    def test_fixed_names_and_read_only_empty_menu(self):
        self.assertEqual(slots.slot_labels(self.folder),["1 NEW GAME","2 NEW GAME","3 NEW GAME"])
        for i,name in enumerate(("story.json","story2.json","story3.json"),1):
            self.assertEqual(slots.select_slot(self.folder,i),self.folder/name)
        for bad in (0,-1,4,True,False,None,1.0,"2","../solo"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                slots.select_slot(self.folder,bad)
        self.assertFalse(self.folder.exists())

    def test_three_independent_slots_and_bounded_labels(self):
        self.seed()
        self.seed(2,"A23456789012345")
        self.seed(3,"Water_10")
        before=self.snapshot()
        labels=slots.slot_labels(self.folder)
        self.assertEqual(slots.slot_rows(self.folder)[0][1],"MAP START")
        self.assertEqual(labels,["1 THE JAIL","2 A23456789012345","3 WATER AND ICE"])
        self.assertTrue(all(s.isascii() and s.isprintable() and len(s)<=27 for s in labels))
        self.assertEqual(slots.select_slot(self.folder,1),self.path)
        self.assertEqual(before,self.snapshot())

    def test_committed_mirror_is_not_repaired_by_the_menu(self):
        self.seed()
        self.path.unlink()
        before=self.snapshot()
        self.assertEqual(slots.slot_labels(self.folder)[0],"1 THE JAIL")
        self.assertEqual(slots.select_slot(self.folder,1),self.path)
        self.assertEqual(before,self.snapshot())
        self.mirror.write_bytes(self.mirror.read_bytes()[:-1])
        self.blocked()

    def test_completed_story_is_read_only_even_after_a_stale_choice_or_crash(self):
        route = credits(self.folder, self.path)
        pending = self.folder/"story.json.ending"
        stamp = pending.read_bytes()
        self.assertEqual(slots.slot_labels(self.folder)[0], "1 CREDITS")
        self.assertEqual(slots.select_slot(self.folder, 1), self.path)
        self.assertTrue(dismiss(self.folder, route, self.path))
        pending.write_bytes(stamp)
        self.path.unlink()
        before = self.snapshot()
        row = slots.slot_rows(self.folder)[0]
        self.assertEqual(slots.describe(self.path)["State"], "complete")
        self.assertEqual(row, ("1 STORY COMPLETE", "CHOOSE ANOTHER SAVE"))
        for line in row:
            self.assertRegex(line, r"^[A-Z0-9 -]{1,30}$")
        with self.assertRaisesRegex(ValueError, "complete"):
            slots.select_slot(self.folder, 1)
        self.assertEqual(slots.select_slot(self.folder, 2), self.folder/"story2.json")
        self.assertEqual(self.snapshot(), before)
        (self.folder/"story.json.complete.json").write_bytes(b"partial")
        self.blocked()
        pending.unlink()
        (self.folder/"story.json.complete.json").write_bytes(
            b'{"revision":3,"level":"Staff_10","group":1,"tick":35}')
        self.blocked()

    def test_stale_menu_choice_rechecks_before_launch(self):
        self.assertEqual(slots.slot_labels(self.folder)[0],"1 NEW GAME")
        self.seed(2)
        self.path.write_bytes(b'{"level":')
        before=self.snapshot()
        with self.assertRaises(ValueError):
            slots.select_slot(self.folder,1)
        self.assertEqual(slots.slot_labels(self.folder),
                         ["1 CHECK SAVE","2 THE JAIL","3 NEW GAME"])
        self.assertEqual(before,self.snapshot())

    def test_empty_lock_is_harmless_but_orphans_are_not(self):
        self.folder.mkdir()
        (self.folder/"story.json.host.lock").touch()
        (self.folder/"other-party.json").write_text("unrelated")
        self.assertEqual(slots.select_slot(self.folder,1),self.path)
        for suffix in ("a"*20+".osc.entry","b"*24+".osl","recovery.pending","ending",
                       "complete.json","old","partial.osc.bak"):
            with self.subTest(suffix=suffix):
                orphan=self.folder/("story.json."+suffix)
                orphan.write_bytes(b"partial")
                before=self.snapshot()
                self.blocked()
                self.assertEqual(before,self.snapshot())
                orphan.unlink()
        (self.folder/"coop-saves").mkdir()
        self.blocked()

    def test_conflicting_mirror_and_failed_reads(self):
        game=self.seed()
        with patch.object(slots.host,"recovery_report",side_effect=PermissionError()):
            self.blocked()
        old=self.path.read_bytes()
        game.advance("Learn_10")
        self.path.write_bytes(old)
        before=self.snapshot()
        self.blocked()
        self.assertEqual(before,self.snapshot())

    def test_recovery_report_conflicting_checkpoint_and_backup(self):
        self.seed(level="Water_10")
        slot=Progress.for_campaign(self.path,1)
        row,state=publish(self.folder,20)
        self.assertEqual(slot.save(self.folder,"Water_10"),20)
        altered=row.replace(b"1.5",b"1.6")+state
        slot.backup.write_bytes(hashlib.sha256(altered).digest()+altered)
        self.blocked()
        slot.backup.write_bytes(slot.path.read_bytes())
        slot.path.write_bytes(b"broken")
        before=self.snapshot()
        self.assertEqual(slots.slot_rows(self.folder)[0],("1 WATER AND ICE","CHECKPOINT"))
        self.assertEqual(before,self.snapshot())
        slot.backup.unlink()
        self.blocked()

    def test_broken_transfer_requires_reserve(self):
        game=self.seed()
        transfer=world_snapshot("Learn_10",120,player=True)
        game.advance("Learn_10",prepare=Progress.prepare_transfer(transfer))
        current=Progress.for_campaign(self.path,2)
        current.entry.write_bytes(b"partial")
        before=self.snapshot()
        self.assertEqual(slots.slot_rows(self.folder)[0][1],"MAP ENTRY - 3% LUMS")
        self.assertEqual(slots.select_slot(self.folder,1),self.path)
        self.assertEqual(before,self.snapshot())
        current.entry_reserve.unlink()
        self.blocked()

    def test_legacy_map_only_save_and_broken_unsealed_entry(self):
        Campaign(self.path,["Jail_10"],"Jail_10")
        self.assertEqual(slots.slot_rows(self.folder)[0],("1 STORMY SEAS","MAP START - 0% LUMS"))
        Progress.for_campaign(self.path,1).entry.write_bytes(b"partial")
        self.blocked()

    def test_menu_glyphs_and_fractional_progress(self):
        for level in set(slots._TITLES.values()):
            label, detail = slots.menu_row(2, dict(State="continue", Level=level,
                                                   Resume="CHECKPOINT", Lums=6))
            self.assertRegex(label, r"^2 [A-Z0-9 -]{1,17}$")
            self.assertEqual(detail, "CHECKPOINT - 0.6% LUMS")

    def test_reject_directory_in_place_of_lock(self):
        self.seed()
        (self.folder/"story.json.host.lock").mkdir()
        self.blocked()

    def test_links_and_junctions_even_on_hosts_without_link_privileges(self):
        self.seed()
        real=Path.lstat
        for target,mode,attrs in ((self.path,stat.S_IFLNK,0),
                                  (self.mirror,stat.S_IFREG,stat.FILE_ATTRIBUTE_REPARSE_POINT),
                                  (self.folder,stat.S_IFDIR,stat.FILE_ATTRIBUTE_REPARSE_POINT),
                                  (self.folder.parent,stat.S_IFDIR,stat.FILE_ATTRIBUTE_REPARSE_POINT)):
            def fake(path):
                if path==target:
                    return SimpleNamespace(st_mode=mode,st_file_attributes=attrs)
                return real(path)
            with self.subTest(target=target), patch.object(Path,"lstat",fake):
                self.blocked()

    def test_real_hard_link_does_not_alias_another_slot(self):
        self.seed(2)
        try:
            os.link(self.folder/"story2.json",self.path)
        except OSError as exc:
            self.skipTest(str(exc))
        self.blocked()


if __name__=="__main__":
    unittest.main()
