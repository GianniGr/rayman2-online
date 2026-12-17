"""Offline checks for guide evidence. No game or relay is started."""
from pathlib import Path
import tempfile
import unittest

from qa.guide_guests import cameras, captions, corrections, hud, keyboard, pages, voters


class GuideGuests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.scenes = {99:0,190:0}
        self.events = []
        self.owners = {}
        self.votes, self.native, self.rendered, self.prompts = [], [], [], []
        for n in range(1,10):
            token = 0xa0000000 | n<<24 | (n+1)
            t = 90+10*n
            self.events.append(dict(frame=t,actor=54,token=token,event="NEXT" if n>1 else "BEGIN"))
            for k in range(t,t+10):
                self.scenes[k] = token
                self.owners[k] = (21,22,0,0)
            for s in (1,2):
                self.votes.append(f"ACCEPT {t+s+1} {t+s} {token} {s} {20+s} {20+s}\n")
            self.native.append(f"{t+4} {token} Learn_10 3\n")
            self.rendered.append(f"HUD {t} 0 -1 0 84 80 300 30 PAGE {n} ENTER TO VOTE 0 OF 2\n")
            self.rendered.append(f"HUD {t+3} 0 -1 0 84 80 300 30 PAGE {n} VOTED 2 OF 2\n")
            self.prompts.append(f"PROMPT {t} 1 {token} 3 0 {n}\n")
            self.prompts.append(f"PROMPT {t+3} 1 {token} 3 3 {n}\n")
        self.events.append(dict(frame=190,actor=54,token=token,event="END"))
        self.visit = dict(level="Learn_10",boundary=None, dialogue=self.events)
        self.intervals = pages(self.visit,self.scenes)

    def approvals(self):
        (self.root/"accepted.log").write_text("".join(self.votes))
        (self.root/"skip-applied.txt").write_text("".join(self.native))
        return voters(self.root,self.intervals,self.owners)

    def display(self, binding=True):
        (self.root/"hud.log").write_text("".join(self.rendered))
        if binding:
            (self.root/"vote.log").write_text("".join(self.prompts))
        return hud(self.root,1,self.intervals)

    def test_graphical_capture(self):
        self.assertEqual(self.approvals(),18)
        self.assertEqual(self.display(False),dict(pages=9,tick_bound=False,voted_pages=9))
        self.assertEqual(self.display(),dict(pages=9,tick_bound=True,voted_pages=9))

    def test_second_guide_restarts_ordinals_but_not_approvals_or_handles(self):
        ticks = [100+10*n for n in range(9)]
        receipts = [f"CAPTION {t} 1 {self.scenes[t]} 3 {505+i} 1\n" for i,t in enumerate(ticks)]
        for n in range(1,8):
            token=0xc0000000 | n<<24 | (10+n)
            t=190+10*n
            self.events.append(dict(frame=t,actor=79,token=token,event="NEXT" if n>1 else "BEGIN"))
            for k in range(t,t+10):
                self.scenes[k]=token
                self.owners[k]=(21,22,0,0)
            for s in (1,2):
                self.votes.append(f"ACCEPT {t+s+1} {t+s} {token} {s} {20+s} {20+s}\n")
            self.native.append(f"{t+4} {token} Learn_10 3\n")
            for offset,action,mask in ((0,"ENTER TO VOTE 0",0),(3,"VOTED 2",3)):
                self.rendered.append(f"HUD {t+offset} 0 -1 0 84 80 300 30 PAGE {n} {action} OF 2\n")
                self.prompts.append(f"PROMPT {t+offset} 1 {token} 3 {mask} {n}\n")
            receipts.append(f"CAPTION {t} 1 {token} 3 {514+n} 1\n")
        self.events.append(dict(frame=270,actor=79,token=token,event="END"))
        self.scenes[199]=self.scenes[270]=0
        self.intervals=pages(self.visit,self.scenes)
        self.assertEqual(self.approvals(),32)
        self.assertEqual(self.display()["voted_pages"],16)
        path=self.root/"caption.log"
        path.write_text("".join(receipts))
        args=self.root,1,self.intervals,set(self.scenes)
        self.assertEqual(captions(*args)["caption_pages"],16)
        path.write_text("".join(receipts).replace(" 515 1"," 505 1"))
        with self.assertRaisesRegex(RuntimeError,"mismatched"):
            captions(*args)
        self.prompts[18]=self.prompts[18].replace(str(self.scenes[200]),str(self.scenes[100]))
        with self.assertRaisesRegex(RuntimeError,"Stale guest"):
            self.display()

    def test_stale_vote_for_right_page(self):
        self.votes[3] = self.votes[3].replace("113 112","113 109")
        with self.assertRaisesRegex(RuntimeError,"Stale"):
            self.approvals()

    def test_reassigned_voter(self):
        self.votes[3] = self.votes[3].replace("2 22 22","2 23 22")
        with self.assertRaisesRegex(RuntimeError,"reassigned"):
            self.approvals()

    def test_one_seat_missing(self):
        self.votes.pop(11)
        with self.assertRaisesRegex(RuntimeError,"unanimous"):
            self.approvals()

    def test_approval_after_release(self):
        self.native[-1] = self.native[-1].replace("184 ","190 ")
        with self.assertRaisesRegex(RuntimeError,"unanimous"):
            self.approvals()

    def test_stale_scene(self):
        self.scenes[125] = self.scenes[110]
        with self.assertRaisesRegex(RuntimeError,"discontinuous"):
            pages(self.visit,self.scenes)

    def test_no_release(self):
        self.scenes[190] = self.scenes[189]
        with self.assertRaisesRegex(RuntimeError,"release"):
            pages(self.visit,self.scenes)

    def test_guest_draw_from_old_visit(self):
        self.prompts[6] = self.prompts[6].replace("130 ","128 ")
        with self.assertRaisesRegex(RuntimeError,"Stale guest"):
            self.display()

    def test_partial_guest_missing_page(self):
        del self.rendered[4:6]
        with self.assertRaisesRegex(RuntimeError,"skipped"):
            self.display(False)

    def test_return_requires_same_camera_epoch(self):
        rows = [f"CAMERA 5 {t} 1 3 0 0 3 0\n" for t in range(100,190,10)]
        for epoch in (5,6):
            (self.root/"camera.log").write_text("".join(rows)+f"CAMERA {epoch} 190 1 3 0 3 1 1\n")
            args = self.root,1,self.scenes,self.intervals,set(self.scenes)
            if epoch==5:
                self.assertEqual(cameras(*args),{190})
            else:
                with self.assertRaisesRegex(RuntimeError,"recovery"):
                    cameras(*args)

    def test_caption_receipt_rejects_missing_stale_or_failed_draws(self):
        path = self.root/"caption.log"
        args = self.root,2,self.intervals,set(self.scenes)
        rows = [f"CAPTION {t} 2 {token} 3 {504+n} 1\n"
                for n,(token,(t,_)) in enumerate(self.intervals.items(),1)]
        path.write_text("".join(rows))
        self.assertEqual(captions(*args),dict(caption_pages=9,language=3))
        for bad in (rows[1:], [rows[0].replace("505","506")]+rows[1:],
                    [rows[0].replace("100 ","99 ")]+rows[1:],
                    [rows[0].replace("505 1","505 0")]+rows[1:]):
            path.write_text("".join(bad))
            with self.assertRaises(RuntimeError):
                captions(*args)

    def test_readback_binds_actor_to_matching_motion(self):
        (self.root/"correction.log").write_text(
            "CORRECTION 4 200 70 1 42 1 1 42 0 0 1 2 3 1 2 4 1 2 4\n")
        states = {200:(1,2,4,0,0,0)}
        self.assertEqual(corrections(self.root,1,states,{200:(1,0)},{200}),{200})
        with self.assertRaisesRegex(RuntimeError,"Stale correction"):
            corrections(self.root,1,states,{200:(0,0)},{200})

    def test_normal_input_on_one_hero_only(self):
        one,two = (keyboard(24580, moving, 2620) for moving in (True,False))
        self.assertIn("2620 3840 UP\n",one)
        self.assertNotIn(" UP\n", two)
        self.assertNotIn(" LEFT\n",two)
        for script in (one,two):
            self.assertIn("850 855 ENTER",script)
            self.assertGreater(script.count(" ENTER\n"),12)
            self.assertNotIn("SPACE",script)


if __name__=="__main__":
    unittest.main()
