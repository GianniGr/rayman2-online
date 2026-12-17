"""Disposable paired Story visits. No launcher, relay, or saved game inputs."""
from pathlib import Path
import tempfile
import unittest

from . import host
from .test_completion import LEVELS, dismiss, open_route, pair, transfer
from .test_health_transfer import BLOCK, VECTOR, seal
from .test_progress import world_snapshot


class BossCommit(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.path = self.root/"story.json"
        self.stamp = self.root/"story.json.ending"
        self.box = self.root/"scratch"
        self.box.mkdir()
        self.route = open_route(self.path)

    def departure(self, tick, target, group):
        pair(self.route, tick)
        (self.box/"transition.txt").write_text(f"{tick} {target}\n")
        (self.box/"transition-entry.txt").write_text(f"{tick} 1 2 3\n")
        (self.box/"exit-proof.txt").write_text(f"{tick} {self.route.level} {target} {group}\n")
        old = world_snapshot(target, tick, player=True, keys=(1112, 1113, 1114, 1115))
        raw = seal(b"OSP3"+old[4:-4]+VECTOR)
        (self.box/"checkpoint-state.exit").write_bytes(raw)
        return raw

    def change(self, tick, target, group):
        progress = self.route.progress
        checks = host.Checkpoints(self.box, self.route.level, campaign_path=self.path,
                                  campaign_id=progress.campaign_id)
        slot = host.Progress.for_campaign(self.path, progress.revision)
        checks.request_resume(slot)
        raw = self.departure(tick, target, group)
        self.assertEqual(host.next_map(self.box, self.route, host.STORY_CREDITS), tick)
        transfer = checks.change_map(target, tick, fallback=slot, require_world=True, health_epoch=BLOCK.epoch)
        self.assertEqual(raw, transfer)
        self.route.prepare_entry = host.Progress.prepare_transfer(transfer, checkpoints=checks)
        (self.box/"transition.txt").unlink()
        host.prepare_credits(self.box, {}, self.route)
        pair(self.route, tick+1)
        return raw

    def blocked(self, raw, *, story=True):
        self.stamp.write_bytes(raw)
        before = {p.name: p.read_bytes() for p in self.root.iterdir() if p.is_file()}
        read = host.Route(host.Campaign(self.path, None, inspect=True), story=story)
        self.assertEqual(read.resume_ending(self.path, host.STORY_CREDITS, 0, inspect=True), 0)
        self.assertIsNone(read.ending)
        self.route = host.Route(host.Campaign(self.path, LEVELS, dedicated=True), story=story)
        try:
            self.route.resume_ending(self.path, host.STORY_CREDITS, 0)
            self.change(10, "End_10", 0)
        except ValueError as exc:
            self.assertIn(".ending companion", str(exc))
            self.assertEqual(self.route.level, "Rhop_10" if story else "End_10")
            self.assertFalse(self.route.confirmed)
        else:
            cold = host.Route(host.Campaign(self.path, LEVELS, dedicated=True), story=story)
            cold.resume_ending(self.path, host.STORY_CREDITS, 0)
            self.fail(f"Committed {cold.level} r{cold.progress.revision}, "
                      f"live={self.route.ending}, cold={cold.ending}, first={cold.first}")
        self.assertEqual({p.name: p.read_bytes() for p in self.root.iterdir() if p.is_file()}, before)
        self.assertEqual(host.recovery_report(self.path)["level"], "Rhop_10")
        self.assertFalse(host.recovery_report(self.path)["completed"])

    def test_unrelated_file_cannot_silently_disable_pending_commit(self):
        self.blocked(b"unrelated user data")

    def test_saved_non_story_host_still_needs_storage_for_a_real_earned_exit(self):
        self.blocked(b"unrelated user data", story=False)

    def test_conflict_detected_when_continuous_story_first_reaches_boss(self):
        self.path = self.root/"earlier.json"
        game = host.Campaign(self.path, ("Astro_10", *LEVELS), "Astro_10", dedicated=True)
        self.route = host.Route(game, story=True)
        conflict = self.root/"earlier.json.ending"
        conflict.write_bytes(b"not an ending file")
        self.route.resume_ending(self.path, host.STORY_CREDITS, 0)
        with self.assertRaisesRegex(ValueError, "ending companion"):
            self.change(10, "Rhop_10", 0)
        self.assertEqual(self.route.level, "Rhop_10")
        self.assertFalse(self.route.confirmed)
        self.assertEqual(host.recovery_report(self.path)["level"], "Astro_10")
        self.assertEqual(conflict.read_bytes(), b"not an ending file")

    def test_interrupted_journal_from_another_visit_is_not_writable(self):
        other = self.box/"other.json"
        route = open_route(other)
        transfer(self.box, route, 10, "End_10", 0)
        first = (self.box/"other.json.ending").read_bytes()
        transfer(self.box, route, 24, "Staff_10", 1)
        journal = host.StoryEnding.journal(first, (self.box/"other.json.ending").read_bytes())
        self.blocked(journal)

    def test_truncated_journal_cannot_strand_ending(self):
        self.blocked(b"OSET1 "+b"a"*64+b"\nOSE2 10 ")

    def test_after_conflict_clears_only_the_new_paired_exit_counts(self):
        self.blocked(b"")
        self.stamp.unlink()  # remove the disposable obstruction, never repair it in the host
        self.route = open_route(self.path)
        self.assertIsNone(self.route.ending)
        incoming = self.change(10, "End_10", 0)
        self.route = open_route(self.path)
        self.assertEqual(self.route.ending, host.StoryEnding(10))
        self.assertEqual(host.Progress.for_campaign(self.path, 2).entry_data("End_10"), incoming)
        self.change(24, "Staff_10", 1)
        self.route = open_route(self.path)
        self.assertEqual(self.route.credits, (24, "End_10", "Staff_10", 1, 1))
        self.assertTrue(dismiss(self.box, self.route, self.path))
        self.assertTrue(host.recovery_report(self.path)["completed"])

    def test_team_wipe_beats_pending_boss_exit(self):
        before = self.path.read_bytes()
        checks = host.Checkpoints(self.box, self.route.level)
        self.departure(10, "End_10", 0)
        (self.box/"wipe.txt").write_text("10\n")
        self.assertFalse(host.finish_credits(self.box, self.route, host.STORY_CREDITS, self.path))
        self.assertFalse(checks.prepare(10))
        self.assertFalse(checks.outgoing.exists())
        self.assertFalse(self.stamp.exists())
        self.assertEqual(self.path.read_bytes(), before)
        self.assertIsNone(open_route(self.path).ending)

    def test_unpaired_exit_then_crash_stays_at_boss(self):
        self.departure(10, "End_10", 0)
        host.next_map(self.box, self.route, host.STORY_CREDITS)
        self.route.observe(b"STATE", 11, b"STATE 11 0 0 0 1 1 1 1\n")
        self.assertFalse(self.route.confirmed)
        self.assertFalse(self.stamp.exists())
        self.path.unlink()  # exercise committed-mirror selection on the last durable visit
        cold = host.Campaign(self.path, LEVELS, dedicated=True)
        self.assertEqual((cold.source, cold.level, cold.revision), ("committed mirror", "Rhop_10", 1))
        cold.confirm_recovery()
        self.assertIsNone(open_route(self.path).ending)
