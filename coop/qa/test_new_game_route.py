"""Use the uninterrupted r12 rescue without mistaking playback for an exit."""
import json
import unittest

from qa import new_game_route as route


RUN = route.ROOT/"buildlogs/evidence/new-game-i84vozys"
STALL = RUN.parent/"new-game-wyj2to02"
RESTORED = RUN.parent/"upper-scene-lvgen_ta"


class DialogueReceipts(unittest.TestCase):
    @unittest.skipUnless((STALL/"01797432613776250300-o24shsyx.trace.ai").exists(), "Missing stalled AI log")
    def test_six_accepted_presses_but_only_three_replies(self):
        with self.assertRaisesRegex(ValueError, "acknowledgments"):
            route.dialogue(STALL/"01797432613776250300-o24shsyx.trace", 13003, 25002)

    @unittest.skipUnless((RESTORED/"01797431111972915100-ojwdvrx_.trace.ai").exists(), "Missing restored AI log")
    def test_acknowledgment_before_each_following_prompt(self):
        result = route.dialogue(RESTORED/"01797431111972915100-ojwdvrx_.trace", 2039, 7602)
        self.assertEqual(result["consumed"], [4388, 5205, 5272, 5339, 5404, 5469])


@unittest.skipUnless((RUN/"traversal.json").is_file(), "Local r12 journal unavailable")
class ContinuousRescue(unittest.TestCase):
    def test_leader_only_recording_cannot_claim_a_party_slide(self):
        with self.assertRaisesRegex(ValueError, "four-seat slide"):
            route.audit(RUN, require_slide=True)

    def test_two_native_breaks_do_not_prove_a_hub_visit(self):
        with self.assertRaisesRegex(ValueError, "uninterrupted New Game"):
            route.audit(RUN)
        summary = json.loads((RUN/"traversal.json").read_bytes())
        frames, starts, visits, learn = route.proof.timeline(RUN, summary, route.proof.ROUTE, 1)
        self.assertEqual(starts, [1, 123, 7524])
        self.assertFalse(route.hub.route(visits)["hub_visit"])
        for actor, grant in ((78, 11437), (64, 20863)):
            self.assertEqual(len(route.proof.rescue(learn, visits[-1], frames, grant, actor, shared=True)), 2)
        path, rows, clocks = learn
        repeat = next(r for r in rows if r.startswith("CAGE_GRANT "))
        for bad in (rows+[repeat], [r.replace("CAGE_GRANT ", "CAGE_REPEAT ", 1) for r in rows]):
            with self.assertRaisesRegex(ValueError, "shared grant order"):
                route.proof.rescue((path, bad, clocks), visits[-1], frames, 20863, 64, shared=True)
        rewards, lums = (route.early.read_receipts(RUN/name) for name in ("rewards.jsonl", "lum.jsonl"))
        route.controls(frames, summary, rewards, lums)
        frames[summary["rescue"]+1][-1][2] = route.early.FIRE
        with self.assertRaisesRegex(ValueError, "controls at 20865"):
            route.controls(frames, summary, rewards, lums)
