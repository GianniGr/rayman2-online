"""Exercise dedicated recovery without starting the native host or opening a port."""
import asyncio
from contextlib import redirect_stdout
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from . import campaign, checkpoints, host
from .progress import Progress
from .test_checkpoints import ledger
from .test_progress import publish, world_snapshot


class DedicatedRecovery(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.path = self.root/"party.json"
        self.levels = ("Morb_00","Water_10","Learn_10")
        self.game = self.open()
        self.mirror = Path(str(self.path)+".recovery")
        self.intent = Path(str(self.mirror)+".pending")

    def open(self):
        return campaign.Campaign(self.path,self.levels,dedicated=True)

    def contents(self):
        return {p.name:(p.stat().st_mtime_ns,p.read_bytes())
                for p in self.root.iterdir() if p.is_file()}

    def inspect(self):
        before = self.contents()
        cli = host.parse_args(["--campaign",str(self.path),"--recovery-check"])
        out=io.StringIO()
        with patch.object(host,"sessions",side_effect=AssertionError("launch")), redirect_stdout(out):
            try:
                asyncio.run(host.run(cli))
            finally:
                self.assertEqual(self.contents(),before)
        return json.loads(out.getvalue())

    def test_interrupted_before_or_after_json(self):
        previous=self.path.read_bytes()
        transfer=world_snapshot("Learn_10",120,player=True)
        prepare=Progress.prepare_transfer(transfer)
        replace=os.replace

        def fail_at(path):
            def fail(src,dst):
                if Path(dst)==path:
                    raise PermissionError("interrupt")
                return replace(src,dst)
            return patch("os.replace",side_effect=fail)

        with fail_at(self.path), self.assertRaises(PermissionError):
            self.game.advance("Learn_10",prepare=prepare)
        self.assertEqual(self.inspect()["revision"],1)
        self.assertEqual(self.path.read_bytes(),previous)
        self.path.unlink()
        with self.assertRaisesRegex(ValueError,"missing"):
            self.inspect()
        self.path.write_bytes(previous)
        game=self.open()
        game.confirm_recovery()
        self.assertFalse(self.intent.exists())
        with fail_at(self.mirror), self.assertRaises(PermissionError):
            game.advance("Learn_10",prepare=prepare)
        committed=self.path.read_bytes()
        self.assertNotEqual(committed,previous)
        self.assertEqual(self.inspect()["revision"],2)
        self.path.unlink()
        with self.assertRaisesRegex(ValueError,"missing"):
            self.inspect()
        self.path.write_bytes(committed)
        self.open().confirm_recovery()
        self.assertFalse(self.intent.exists())
        self.path.unlink()
        report=self.inspect()
        self.assertEqual((report["campaign"],report["selected"]),("committed mirror","entry"))
        self.assertFalse(self.path.exists())
        recovered=self.open()
        host.recovery_report(self.path,recovered)
        recovered.confirm_recovery()
        self.assertEqual(self.path.read_bytes(),committed)
        self.assertEqual(Progress.for_campaign(self.path,2).entry_data("Learn_10"),transfer)

    def test_no_automatic_rollback_or_new_game_over_remaining_companions(self):
        first=self.path.read_bytes()
        self.game.advance("Water_10")
        self.path.write_bytes(first)
        with self.assertRaisesRegex(ValueError,"differs"):
            self.inspect()
        self.path.unlink()
        self.mirror.unlink()
        Path(str(self.path)+"."+"a"*20+".osc.entry").write_bytes(b"remnant")
        with self.assertRaisesRegex(ValueError,"missing"):
            self.open()
        self.assertFalse(self.path.exists())

    def test_newest_complete_generation_and_corrupt_primary(self):
        self.game.advance("Water_10")
        slot=Progress.for_campaign(self.path,2)
        for t in (40,80):
            publish(self.root,t)
            self.assertEqual(slot.save(self.root,"Water_10"),t)
        older=slot.backup.read_bytes()
        newer=slot.path.read_bytes()
        slot.path.write_bytes(older)
        slot.backup.write_bytes(newer)
        self.assertEqual(self.inspect()["selected"],"backup")
        self.assertEqual(self.inspect()["tick"],80)
        self.assertEqual(slot.choice("Water_10",60)[1][0],40)
        slot.path.unlink()
        self.assertEqual(self.inspect()["tick"],80)
        slot.path.write_bytes(newer[:-1])
        self.assertEqual(self.inspect()["tick"],80)
        slot.backup.write_bytes(b"invalid")
        with self.assertRaisesRegex(ValueError,"No valid saved checkpoint"):
            self.inspect()

    def test_entry_reserve_and_pending_ledger_are_never_repaired_by_check(self):
        scratch=self.root/"scratch"
        scratch.mkdir()
        state=checkpoints.Checkpoints(scratch,self.game.level,campaign_path=self.path,
                                      campaign_id=self.game.campaign_id)
        state.departure.write_bytes(ledger())
        state.outgoing.write_bytes(world_snapshot("Water_10",120,player=True))
        transfer=state.change_map("Water_10",120)
        self.game.advance("Water_10",prepare=Progress.prepare_transfer(transfer,checkpoints=state))
        slot=Progress.for_campaign(self.path,2)
        slot.entry.write_bytes(transfer+b"corrupt")
        report=self.inspect()
        self.assertEqual((report["entry"],report["ledgers"],report["pending_ledger"]),("reserve",1,True))
        self.assertTrue(state.pending_ledger.exists())
        pending=state.pending_ledger.read_bytes()
        state.pending_ledger.write_bytes(pending[:-1])
        with self.assertRaisesRegex(ValueError,"pending collectible"):
            self.inspect()
        state.pending_ledger.write_bytes(pending)
        state.commit_departure()
        self.assertFalse(self.inspect()["pending_ledger"])
        actual,=self.root.glob("*.osl")
        actual.write_bytes(actual.read_bytes()[:-1])
        with self.assertRaisesRegex(ValueError,"Invalid collectible ledger"):
            self.inspect()

    def test_no_unrelated_mirror_and_no_inspection_created_files(self):
        mirror=self.mirror.read_bytes()
        self.path.unlink()
        self.mirror.write_bytes(mirror[:-1])
        with self.assertRaisesRegex(ValueError,"Invalid campaign recovery"):
            self.inspect()
        self.mirror.unlink()
        with self.assertRaisesRegex(ValueError,"No existing campaign"):
            self.inspect()
        self.assertEqual(self.contents(),{})

    def test_conflicting_same_tick_generations_require_investigation(self):
        import hashlib
        self.game.advance("Water_10")
        slot=Progress.for_campaign(self.path,2)
        row,state=publish(self.root,33)
        self.assertEqual(slot.save(self.root,"Water_10"),33)
        other=row.replace(b"1.5",b"1.6")+state
        slot.backup.write_bytes(hashlib.sha256(other).digest()+other)
        with self.assertRaisesRegex(ValueError,"Conflicting Water_10"):
            self.inspect()


if __name__=="__main__":
    unittest.main()
