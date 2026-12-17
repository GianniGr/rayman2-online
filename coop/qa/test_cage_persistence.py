"""Synthetic evidence only. No native award or process is requested."""
from pathlib import Path
import tempfile
import unittest

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import test_first_cage
from qa.cage_persistence import verify


class CagePersistence(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.root = Path(private.name)
        capture = test_first_cage.FirstCage()
        capture.folder = self.root
        capture.rules = self.root/"run.interaction.log"
        capture.impacts = self.root/"run.impact.log"
        capture.frames = self.root/"frames.jsonl"
        capture.fixture()
        self.life = self.root/"run.life.log"
        self.life.write_text("CAGE_SAVE 8 CAGE 16\n")
        profile = self.root/"campaign.json"
        Campaign(profile,["Learn_10"],"Learn_10")
        self.slot = Progress.for_campaign(profile,1)
        (self.root/"checkpoint.txt").write_bytes(b"CP1 Learn_10 8 1 2 3 4 5 6\n")
        state = world_snapshot("Learn_10",8,cage=True,cage_count=1)
        (self.root/"checkpoint-state.bin").write_bytes(state)
        self.assertEqual(self.slot.save(self.root,"Learn_10"),8)
        self.world = self.root/"one.world.log"
        with self.world.open("w") as out:
            for tick in range(1,9):
                cells = world_padding()
                if tick>=7:
                    cells[26] |= 128
                out.write(f"STATE {tick} 1 2 3 1 4 5 6\nWORLD {tick} 10 10 0 0\n")
                out.write(f"FLAGS {tick} 0 0 0 {int(tick>=7)} 0 0 0\n")
                out.write(f"CELLS {tick} "+" ".join(map(str,cells))+"\n")

    def story(self):
        from functools import partial
        source = self.root/"original"
        source.mkdir()
        profile = source/"campaign.json"
        game = Campaign(profile,["Jail_10","Jail_20","Learn_10"],"Jail_10")
        game.advance("Jail_20")
        entry = world_snapshot("Learn_10",7551,player=True)
        game.advance("Learn_10",entry=(0,0,0),prepare=partial(Progress.prepare_entry,entry))
        copy = self.root/"campaign.json"
        copy.write_bytes(profile.read_bytes())
        self.slot = Progress.for_campaign(copy,3)
        self.slot.entry.write_bytes(Progress.for_campaign(profile,3).entry.read_bytes())
        self.assertEqual(self.slot.save(self.root,"Learn_10"),8)
        return source

    def test_real_route_shape_and_byte_exact_origin(self):
        source = self.story()
        self.assertEqual(verify(self.root)["revision"],3)
        self.assertTrue(verify(self.root,source)["source_matched"])
        changed = Progress.for_campaign(source/"campaign.json",3)
        changed.entry.write_bytes(world_snapshot("Learn_10",7552,player=True))
        with self.assertRaisesRegex(RuntimeError,"source visit"):
            verify(self.root,source)

    def test_absent_or_preowned_arrival_is_not_a_new_grant(self):
        self.story()
        self.slot.entry.write_bytes(world_snapshot("Learn_10",7551,player=True,cage=True))
        with self.assertRaisesRegex(RuntimeError,"transfer"):
            verify(self.root)
        self.slot.entry.write_bytes(b"damaged")
        with self.assertRaisesRegex(RuntimeError,"transfer"):
            verify(self.root)

    def test_dual_native_grants_and_distinct_rescue_labels(self):
        # Both reactions complete on native frame 16, before a shared save.
        rules = self.root/"run.interaction.log"
        impact = self.root/"run.impact.log"
        combined = []
        for row in rules.read_text().splitlines():
            combined.append(row)
            if row.startswith("CAGE_"):
                combined.append(row.replace(" 78 ", " 64 ").replace(
                    "840 1 129 0 1", "841 129 385 1 2"))
        rules.write_text("\n".join(combined)+"\n")
        impact.write_text(impact.read_text()+impact.read_text().replace(" 78 "," 64 "))
        self.life.write_text("CAGE_SAVE 8 CAGE 16\nCAGE2_SAVE 8 CAGE 16\n")
        self.world.write_text(self.world.read_text().replace(
            " 128 "," 384 ").replace("0 0 0 1 0 0 0\n","0 0 0 2 0 0 0\n"))
        (self.root/"checkpoint-state.bin").write_bytes(
            world_snapshot("Learn_10",8,cage=True,second=True,cage_count=2))
        source=self.story()
        for actor,key in ((78,840),(64,841)):
            proof=verify(self.root,source,actor=actor)
            self.assertEqual((proof["key"],proof["reserve"],proof["keys"]),(key,8,[840,841]))
        self.life.write_text("CAGE_SAVE 8 CAGE 16\n")
        with self.assertRaisesRegex(RuntimeError,"completed cage save"):
            verify(self.root,source,actor=64)

    def test_exact_native_receipt_and_reserve(self):
        primary = self.slot.path.read_bytes()
        self.assertEqual(verify(self.root)["checkpoint"],8)
        self.assertEqual(self.slot.path.read_bytes(),primary)

    def test_reject_forced_duplicate_or_unrelated_save(self):
        for row in ("CAGE_SAVE 8 TEST 16","CAGE_SAVE 8 CAGE 15","CAGE_SAVE 6 CAGE 16",
                    "CAGE_SAVE 8 CAGE 16\nCAGE_SAVE 8 CAGE 16"):
            self.life.write_text(row+"\n")
            with self.assertRaises(RuntimeError):
                verify(self.root)

    def test_reject_lost_host_bit_or_torn_reserve(self):
        original = self.world.read_text()
        self.world.write_text(original.replace(" 128 "," 0 ",1))
        with self.assertRaisesRegex(RuntimeError,"ownership"):
            verify(self.root)
        self.world.write_text(original)
        self.slot.earned.write_bytes(self.slot.earned.read_bytes()[:-1])
        with self.assertRaisesRegex(RuntimeError,"reserve"):
            verify(self.root)
