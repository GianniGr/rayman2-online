"""Synthetic native dialogue, local map frames and guest receipt checks."""
import unittest

from campaign.check_guide import THIRD_GUIDE, approach, conversations, unshared_prompts
from campaign.check_learn_hub import route, transfer
from campaign.compile_events import GUIDES, parse_trace


def sample():
    rows = ["VISIT 1 Learn_10"]
    frames = []

    def step(token=0):
        frames.append([100+len(frames),"Learn_10",token])
        return len(frames)

    for actor, (tag,_,count) in GUIDES.items():
        step()
        for ordinal in range(1,count+1):
            token=tag | ordinal<<24 | len(frames)
            tick=step(token)
            rows.extend([f"EDGE {tick} Learn_10 {actor} 23 32 0 4 11",
                         f"DIALOGUE {tick} {'BEGIN' if ordinal==1 else 'NEXT'} {actor} {token}"])
            if ordinal<count:
                rows.append(f"EDGE {step(token)} Learn_10 {actor} 23 32 0 11 4")
        end=step()
        rows.extend([f"EDGE {end} Learn_10 {actor} 23 32 0 11 5",
                     f"DIALOGUE {end} END {actor} {token}",
                     f"EDGE {end} Learn_10 {actor} 23 32 1 3 1",
                     f"EDGE {step()} Learn_10 1 0 0 0 2 37"])
    return rows,frames


def review(rows,frames):
    visit,=parse_trace("\n".join(rows).encode())
    return conversations(visit,frames)


class GuideAudit(unittest.TestCase):
    def test_split_party_approach_is_not_a_native_camera_lock(self):
        visit,=parse_trace(b"VISIT 1 Learn_10\nEDGE 2 Learn_10 63 23 32 0 1 2\n")
        frames=[[i,"Learn_10",0,[(0,0,0),THIRD_GUIDE,(0,0,0),(0,0,0)]]
                for i in range(101,105)]
        owners={i:[11,12 if i<104 else 19,0,0] for i in range(101,105)}
        status=approach(visit,frames,owners)
        self.assertEqual(status["wait_frame"],2)
        self.assertIsNone(status["start_frame"])
        self.assertEqual([(r["owner"],r["in_range"]) for r in status["seats"]],
                         [(11,None),(12,102),(19,104)])
        owners[104][0]=19
        with self.assertRaisesRegex(ValueError,"owner"):
            approach(visit,frames,owners)

    def test_strict_hub_handoff_compares_native_and_four_peer_timeline(self):
        begin=(b"VISIT 1 Learn_10\nEDGE 1 Learn_10 73 26 39 0 1 4\n"
               b"EDGE 2 Learn_10 73 26 39 0 4 2\n"
               b"EDGE 3 Learn_10 57 20 29 0 6 4\nAUTO 3 SCENE 57 44\n")
        portal=(b"VISIT 1 Learn_10\nEDGE 1 Learn_10 83 30 43 0 7 2\n"
                b"EDGE 2 Learn_10 83 30 43 0 2 3\nEDGE 3 Learn_10 83 30 43 0 3 6\n")
        end=(b"BOUNDARY 104 EXIT mapmonde 0\nVISIT 1 MapMonde\nEDGE 1 MapMonde 11 2 3 0 1 2\n")
        frames=[[i,"Learn_10" if i<=104 else "MapMonde",44 if 103<=i<=104 else 0,
                 [[0,0,0] for _ in range(4)],[0]*4,[0]*4] for i in range(101,107)]
        def verify(path):
            return transfer(parse_trace(path+end),frames,dict(shared_ticks=106))
        self.assertEqual(verify(begin)["path"],"cinematic")
        for actor in (67,69):
            with self.assertRaisesRegex(ValueError,"success branch"):
                verify(begin.replace(b" 57 ",b" %d "%actor))
        repeat=begin.replace(b" 57 ",b" 68 ").replace(b" 4 2\n",b" 3 2\n").replace(b" 1 4\n",b" 1 3\n")
        self.assertTrue(transfer(parse_trace(repeat+end),frames,
                                 dict(shared_ticks=106,synthetic=True))["synthetic"])
        frames[4][2]=44
        with self.assertRaisesRegex(ValueError,"persisted"):
            verify(repeat)
        frames[4][2]=0
        resumed=begin.replace(b" 3 Learn_10",b" 1534 Learn_10").replace(
            b"AUTO 3 SCENE",b"AUTO 1534 SCENE")
        clock=["LEVEL 101 1532 Learn_10","LEVEL 103 1534 Learn_10"]
        def replay(mapping):
            return transfer(parse_trace(resumed+end),frames,dict(shared_ticks=106),mapping)
        self.assertEqual(replay(clock)["scene"],44)
        with self.assertRaisesRegex(ValueError,"missing LEVEL"):
            replay(clock[:1])
        with self.assertRaisesRegex(ValueError,"ambiguous LEVEL"):
            replay(clock+clock)
        frames[3][5][1]=1
        with self.assertRaisesRegex(ValueError,"leaked"):
            verify(begin)
        frames[3][5][1]=0
        frames[3][2]=frames[2][2]=0
        with self.assertRaisesRegex(ValueError,"shared"):
            verify(begin)
        self.assertEqual(verify(portal)["path"],"portal")
        with self.assertRaisesRegex(ValueError,"unconfirmed"):
            verify(portal.replace(b" 7 2",b" 4 2"))
        frames[4][1]="Menu"
        with self.assertRaisesRegex(ValueError,"wire"):
            verify(portal)
        frames[4][1]="MapMonde"
        frames[4][3].pop()
        with self.assertRaisesRegex(ValueError,"four-seat"):
            verify(portal)

    def test_controller_first_requires_its_gate_and_same_frame_hero(self):
        rows=["VISIT 1 Learn_10", "EDGE 3 Learn_10 73 26 39 0 1 4",
              "EDGE 19 Learn_10 73 26 39 0 4 2", "EDGE 20 Learn_10 68 20 29 0 1 6",
              "EDGE 23 Learn_10 68 20 29 0 6 4", "EDGE 23 Learn_10 1 0 0 1 4 14",
              "AUTO 23 SCENE 68 33", "EDGE 80 Learn_10 1 0 0 1 14 4",
              "AUTO 80 END_SCENE 68 33"]
        def verify(lines):
            return route(parse_trace("\n".join(lines).encode()))
        self.assertEqual(verify(rows)["playback"],[dict(tick=23,actor=68,shared=True)])
        self.assertFalse(verify(rows)["hub_visit"])
        for i,old,new in ((1,"73","74"),(2,"4 2","4 5"),(3,"68","67"),
                          (4,"23 ","22 "),(4,"29","28"),(5,"14","2"),(6,"68","49")):
            bad=rows[:]
            bad[i]=bad[i].replace(old,new)
            with self.assertRaises(ValueError):
                verify(bad)

    def test_native_prompt_without_scene_is_reported_separately(self):
        rows,_=sample()
        rows.append("EDGE 100 Learn_10 79 23 32 0 4 11")
        visit,=parse_trace("\n".join(rows).encode())
        self.assertEqual(unshared_prompts(visit),[(79,100)])

    def test_native_ending_or_portal_is_not_proof_of_hub_arrival(self):
        begin=(b"VISIT 1 Learn_10\nEDGE 12 Learn_10 73 26 39 0 4 2\n"
               b"EDGE 17 Learn_10 67 20 29 0 6 4\nAUTO 17 SCENE 67 7\n"
               b"EDGE 127 Learn_10 67 20 29 0 4 2\nAUTO 127 END_SCENE 67 7\n")
        status=route(parse_trace(begin))
        self.assertEqual(status["gate"],[(12,4)])
        self.assertEqual(status["playback"],[dict(tick=17,actor=67,shared=True)])
        self.assertFalse(status["hub_visit"])
        self.assertIsNone(status["exit_tick"])
        portal=b"VISIT 1 Learn_10\nEDGE 29 Learn_10 83 30 43 0 3 6\n"
        self.assertEqual(route(parse_trace(portal))["portal"],[29])
        self.assertFalse(route(parse_trace(portal))["hub_visit"])
        for path in (begin,portal):
            exit_event=path+b"BOUNDARY 140 EXIT mapmonde 0\n"
            self.assertEqual(route(parse_trace(exit_event))["exit_tick"],140)
            self.assertFalse(route(parse_trace(exit_event))["hub_visit"])
            next_visit=exit_event+b"VISIT 1 MapMonde\nEDGE 2 MapMonde 3 9 10 0 1 2\n"
            self.assertTrue(route(parse_trace(next_visit))["hub_visit"])

    def test_native_authority_and_release_for_each_speaker(self):
        result=review(*sample())
        self.assertEqual([(r["actor"],r["pages"]) for r in result],[(54,9),(79,7),(63,3)])
        for row in result:
            self.assertTrue(row["tagged"])
            self.assertEqual(row["hero_movement_edge"],row["end"]+1)
            self.assertEqual(len(row["tokens"]),row["pages"])

    def test_cross_actor_completion_rejected_even_with_matching_edge(self):
        rows,frames=sample()
        idx=next(i for i,r in enumerate(rows) if " END 79 " in r)
        for i in [idx-1,idx]:
            rows[i]=rows[i].replace(" 79 "," 63 ")
        with self.assertRaisesRegex(ValueError,"identity"):
            review(rows,frames)

    def test_matching_foreign_token_and_wire_frame_still_rejected(self):
        rows,frames=sample()
        idx=next(i for i,r in enumerate(rows) if " NEXT 79 " in r)
        old=int(rows[idx].split()[-1])
        new=(old & 0x1fffffff) | GUIDES[54][0]
        rows[idx]=rows[idx].replace(str(old),str(new))
        for frame in frames:
            if frame[2]==old:
                frame[2]=new
        with self.assertRaisesRegex(ValueError,"token"):
            review(rows,frames)

    def test_wrong_ordinal_or_zero_serial(self):
        for token in (0xc3000007,0xc1000000):
            rows,frames=sample()
            idx=next(i for i,r in enumerate(rows) if " BEGIN 79 " in r)
            rows[idx]=rows[idx].rsplit(" ",1)[0]+f" {token}"
            with self.assertRaisesRegex(ValueError,"token"):
                review(rows,frames)

    def test_lost_release_or_reflex_rejected(self):
        rows,frames=sample()
        with self.assertRaisesRegex(ValueError,"incomplete"):
            review(rows[:-3],frames)
        with self.assertRaisesRegex(ValueError,"reflex"):
            review(rows[:-2],frames)

    def test_stale_scene_after_guide(self):
        rows,frames=sample()
        frames[-2][2]=frames[-3][2]
        with self.assertRaisesRegex(ValueError,"release"):
            review(rows,frames)
