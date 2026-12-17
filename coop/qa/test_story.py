"""Online campaign entry, continuity and single-writer behavior."""
import asyncio
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net import host


class SharedStory(unittest.IsolatedAsyncioTestCase):
    def test_guest_receipt_requires_post_restore_both_seats_and_host_ack(self):
        from qa.story_receipt import receipt
        fresh, resume = self.root / "fresh", self.root / "resume"
        fresh.mkdir()
        (fresh / "host.txt").write_text("Build abc\nCAMPAIGN 1 Jail_10 1\n"
            "Changing level Jail_10 -> Jail_20\nCAMPAIGN 2 Jail_20 199\n")
        for seat in (1, 2):
            folder = resume / str(seat)
            folder.mkdir(parents=True)
            hp = "9 10" if seat == 1 else "10 9"
            (folder / "apply.log").write_text("".join(
                f"APPLY {tick} {seat} {hp} 2 2 2 0 0\n" for tick in range(501, 701)))
        intro = "Build abc\nOnline campaign Jail_20 visit 2 save story.json\n"
        host_log = resume / "host.txt"
        host_log.write_text(intro + "CAMPAIGN 2 Jail_20 1\n")
        self.assertIsNone(receipt(self.root)["checkpoint"])
        with self.assertRaisesRegex(ValueError, "primary"):
            receipt(self.root, True)
        resume_pair = "Resuming host checkpoint Jail_20 500\nCAMPAIGN 2 Jail_20 501\n"
        for ack in ("", "Checkpoint Jail_20 unconfirmed\n", "Checkpoint Jail_20 restored previous\n"):
            host_log.write_text(intro + resume_pair + ack)
            with self.assertRaisesRegex(ValueError, "primary"):
                receipt(self.root, True)
        host_log.write_text(intro + resume_pair + "Checkpoint Jail_20 restored\n")
        self.assertEqual(receipt(self.root, True)["shared_hp_ticks"], 200)
        with (resume / "1/apply.log").open("a") as out:
            out.write("APPLY 500 1 9 10 2 2 2 0 0\n")
        with self.assertRaisesRegex(ValueError, "Stale"):
            receipt(self.root, True)

    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.root = Path(private.name)
        self.path = self.root / "shared" / "party.json"
        self.maps = ("Jail_10","Jail_20","Learn_10","Morb_00")

    def test_story_and_diagnostic_modes(self):
        args = host.parse_args(["--story"])
        self.assertEqual((args.level,args.capacity,args.players,args.persistent),
                         ("Jail_10",4,2,True))
        self.assertEqual(args.campaign,host.ROOT/"coop-saves"/"story.json")
        self.assertEqual(host.frame_budget(args),(True,host.LONG_LEVEL_FRAMES))
        limited=host.parse_args(["--story","--frames","900","--players","1",
                                 "--capacity","2","--campaign",str(self.path)])
        self.assertEqual((limited.players,limited.capacity,limited.campaign),(1,2,self.path))
        self.assertEqual(host.frame_budget(limited),(False,900))
        self.assertFalse(limited.persistent)
        demo=host.parse_args([])
        self.assertEqual((demo.capacity,demo.players,demo.level,demo.campaign),(2,2,None,None))
        self.assertEqual(host.frame_budget(demo),(False,18000))

    def test_story_ignores_diagnostic_environment(self):
        with patch.dict(os.environ, {"OSO_TEST_LEVEL_NEXT":"Staff_10","OSO_TEST_DEATH":"1",
                                     "R2_REGRESS_ADVSET":"1","OSO_CAMPAIGN_RULES":"fixture",
                                     "OSO_PLAYERS":"1","SYSTEMROOT":"untouched"}):
            args = host.parse_args(["--story"])
            env = host.engine_environment(args,self.root,self.root/"stop",4)
            for name in ("OSO_TEST_LEVEL_NEXT","OSO_TEST_DEATH","R2_REGRESS_ADVSET","OSO_CAMPAIGN_RULES"):
                self.assertNotIn(name,env)
            self.assertEqual(env["OSO_PLAYERS"],"4")
            self.assertEqual(env["SYSTEMROOT"],"untouched")
            self.assertEqual(host.engine_environment(host.parse_args([]),self.root,
                                                    self.root/"stop",2)["OSO_TEST_DEATH"],"1")

    def test_fresh_entry_is_only_replaced_by_a_confirmed_destination(self):
        args=host.parse_args(["--story","--campaign",str(self.path)])
        def resume():
            return host.Campaign(args.campaign,self.maps,args.level)
        route=host.Route(resume())
        self.assertEqual(route.level,"Jail_10")
        def state(t):
            route.observe(b"STATE",t,f"STATE {t} 0 0 0 1 0 0 0".encode("ascii"))
        state(6255)
        route.observe(b"WORLD",6255,b"")
        (self.root/"transition.txt").write_text("6255 jail_20\n")
        (self.root/"transition-entry.txt").write_text("6255 1 2 3 4 5\n")
        (self.root/"exit-proof.txt").write_text("6255 Jail_10 jail_20 0\n")
        host.next_map(self.root,route)
        state(6256)
        self.assertEqual(resume().level,"Jail_10")
        route.observe(b"WORLD",6256,b"")
        restarted=resume()
        self.assertEqual((restarted.level,restarted.previous,restarted.entry,restarted.revision),
                         ("Jail_20","Jail_10",(1,2,3,4,5),2))

    def test_single_writer_survives_atomic_replace_and_releases_on_error(self):
        with self.assertRaisesRegex(ValueError,"interrupted"):
            with host.campaign_writer(self.path):
                story=host.Campaign(self.path,self.maps,"Jail_10")
                story.advance("Jail_20")
                with self.assertRaisesRegex(RuntimeError,"Cannot lock"):
                    with host.campaign_writer(self.path):
                        self.fail("Second host obtained the same save")
                with host.campaign_writer(self.root/"another.json"):
                    self.assertEqual(story.revision,2)
                raise ValueError("interrupted")
        with host.campaign_writer(self.path):
            self.assertEqual(host.Campaign(self.path,self.maps).level,"Jail_20")

    async def test_completion_does_not_reopen_the_credits(self):
        with patch.object(host,"session",return_value="complete") as launch:
            await asyncio.wait_for(host.sessions(host.parse_args(["--story"]),asyncio.Event()),2)
            launch.assert_awaited_once()
