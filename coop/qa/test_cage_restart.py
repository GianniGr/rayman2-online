"""Exercise the input selection and receipt without launching a game."""
from pathlib import Path
import tempfile
import unittest

from net.progress import Progress
from net.test_progress import world_snapshot
from qa import cage_restart, test_cage_persistence


class Restart(unittest.TestCase):
    def setUp(self):
        fixture=test_cage_persistence.CagePersistence()
        self.addCleanup(fixture.doCleanups)
        fixture.setUp()
        fixture.story()
        self.source=fixture.root
        self.slot=fixture.slot
        self.slot.backup.write_bytes(self.slot.path.read_bytes())
        work=tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder=Path(work.name)

    def test_isolated_earned_even_with_both_generations(self):
        cage_restart.stage(self.source,self.folder,4,True)
        replay=Progress.for_campaign(self.folder/"campaign.json",3)
        self.assertFalse(replay.path.exists() or replay.backup.exists())
        self.assertEqual(self.slot.entry.read_bytes(),replay.entry.read_bytes())
        record=cage_restart.evidence(self.source,self.folder,4,True)
        self.assertEqual(record,replay.candidate("Learn_10",0xffffffff))
        self.assertEqual(record[0],8)
        # Native acknowledgement can reseed an ordinary slot after launch.
        replay.path.write_bytes(record[-1])
        self.assertEqual(cage_restart.evidence(self.source,self.folder,4,True),record)
        with self.assertRaisesRegex(RuntimeError,"initial cage"):
            cage_restart.evidence(self.source,self.folder,2,True)
        with self.assertRaisesRegex(RuntimeError,"initial cage"):
            cage_restart.evidence(self.source,self.folder,4,False)
        (self.folder/cage_restart.START).unlink()
        with self.assertRaisesRegex(RuntimeError,"inventory"):
            cage_restart.evidence(self.source,self.folder,4,True)

    def test_native_receipt_rejects_mismatched_cage_or_duplicate_apply(self):
        state=world_snapshot("Learn_10",8,cage=True,cage_count=1,retired=((78,27,36),))
        rows=["RESTORE Learn_10 8 1 0 1 -1",
              f"APPLIED Learn_10 8 OSC5 0 0 0 52 {state[-4:][::-1].hex()}",
              "ITEM Learn_10 8 78"]
        cage_restart.native_receipt(state,rows)
        for bad in (rows+rows,rows[:-1],rows[:-1]+["ITEM Learn_10 8 64"]):
            with self.assertRaisesRegex(RuntimeError,"state mismatch"):
                cage_restart.native_receipt(state,bad)

    def test_existing_two_guest_primary_and_tamper(self):
        cage_restart.stage(self.source,self.folder)
        (self.folder/cage_restart.START).unlink()
        self.assertEqual(cage_restart.evidence(self.source,self.folder,2,False)[0],8)
        (self.folder/self.slot.earned.name).write_bytes(b"corrupt")
        with self.assertRaisesRegex(RuntimeError,"earned reserve"):
            cage_restart.evidence(self.source,self.folder,2,False)

    def test_no_stale_generations_and_no_fake_reserve(self):
        with self.assertRaisesRegex(RuntimeError,"two or four"):
            cage_restart.stage(self.source,self.folder,5,True)
        stale=self.folder/self.slot.backup.name
        stale.write_bytes(self.slot.backup.read_bytes())
        with self.assertRaisesRegex(RuntimeError,"empty"):
            cage_restart.stage(self.source,self.folder,4,True)
        stale.unlink()
        self.slot.earned.write_bytes(b"tamper")
        with self.assertRaisesRegex(RuntimeError,"selected"):
            cage_restart.stage(self.source,self.folder,4,True)


if __name__=="__main__":
    unittest.main()
