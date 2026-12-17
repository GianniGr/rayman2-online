"""Synthetic single-visit records, no native launch or encounter rules."""
import unittest

from campaign.compile_events import parse_trace
from qa.boss_evidence import audit, guardian_operands, guardian_reactions


TRACE=b"""VISIT 1 Helic_30
EDGE 1 Helic_30 30 16 20 0 1 6
APPLIED 1 SCENE 2 1
EDGE 2 Helic_30 30 16 20 0 4 2
APPLIED 2 END_SCENE 2 1
EDGE 2 Helic_30 1 0 0 1 14 4
EDGE 4 Helic_30 14 11 13 0 1 2
"""
RETIRED=b"RETIRED 6 14 11 13 30\n"
EXIT=b"BOUNDARY 7 EXIT Next 0\n"
CALLS="""Helic_30 3 14 1 eProc_SetHitPoints -1
Helic_30 3 14 1 eProc_SetHitPointsMax -1
Helic_30 4 14 1 eFunc_ReseauWPLePlusProche -1
Helic_30 4 14 1 eProc_ChangeMyComport -1
Helic_30 7 13 1 eProc_ChangeMap -1
"""
WORLD=b"".join(
    (f"SCENE {t} {int(t==1)}\nSTATE {t} 0 0 0 1 0 0 0\n"
     f"WORLD {t} 12 12 1 0 14,garde_tfeu,STN_fayagwod,14,{hp},{0 if t<3 else 30},1,2,3\n").encode()
    for t,hp in enumerate((0,0,30,30,5,0,0),1))


def report(trace=TRACE,calls=CALLS,world=WORLD):
    return audit(parse_trace(trace)[0],calls.splitlines(),world.splitlines(True))


class BossEvidenceTests(unittest.TestCase):
    def test_self_bit_and_integer_operands_are_observations(self):
        calls=[("1","SELF_CUSTOM_MASK","268435456"),("1","eCond_IsCustomBitSet","1"),
               ("1","eFunc_GetHitPoints","-1"),("1","eProc_SubHitPoints","-1"),
               ("1","INTEGER_EQ_LEFT","1"),("1","INTEGER_EQ_RIGHT","3"),
               ("1","eCond_Equal","0"),("1","eProc_ChangeMyComport","-1")]
        observed=guardian_operands(calls)
        self.assertEqual(observed["self_custom_bit"],29)
        self.assertEqual(observed["integer_equalities"],[(1,3,False)])
        self.assertIsNone(guardian_operands(calls[1:]))
        self.assertIsNone(guardian_operands([("1","SELF_CUSTOM_MASK","3")]+calls[1:]))
        self.assertIsNone(guardian_operands(calls[:-1]))
        self.assertFalse(guardian_operands(calls[:6]+[("1","eCond_Equal","1")]+calls[7:])["integer_equalities"])

    def test_controller_and_complete_progress_samples_are_separate_from_victory(self):
        def world(index,omit=None):
            result=[]
            for line in WORLD.splitlines(True):
                if line.startswith(b"WORLD "):
                    tick=int(line.split()[1])
                    words=[0]*45
                    if tick>=5:
                        words[index]=64
                    if tick!=omit:
                        result.append((f"CELLS {tick} "+" ".join(map(str,words))+"\n").encode())
                result.append(line)
            return b"".join(result)
        trace=TRACE+b"EDGE 5 Helic_30 13 2 12 0 4 5\nEDGE 6 Helic_30 13 2 12 1 4 5\n"
        result=report(trace,world=world(36))
        self.assertEqual(result["guardian_controller"],[(5,4,5)])
        self.assertEqual(result["candidate_bit_1159"]["changes"],[(5,True)])
        self.assertFalse(result["review_retirement_and_exit"])
        self.assertFalse(report(trace,world=world(35))["candidate_bit_1159"]["changes"])
        self.assertIsNone(report(trace,world=world(36,4))["candidate_bit_1159"])

    def test_guardian_consecutive_living_pool_and_exact_controller(self):
        for source,dest in ((2,5),(3,5),(4,7)):
            edge=f"EDGE 5 Helic_30 14 11 13 0 {source} {dest}\n".encode()
            next_edge=f"EDGE 7 Helic_30 14 11 13 0 {dest} 3\n".encode()
            visit=parse_trace(TRACE+edge+next_edge)[0]
            pools={4:(45,45),5:(32,45),7:(32,45)}
            hit,=guardian_reactions(visit,pools)
            self.assertEqual(hit["world_ticks"],(4,5))
            self.assertEqual(hit["following"],dict(tick=7,edge=(dest,3)))
            for bad in ({3:(45,45),5:(32,45)}, {4:(45,45),6:(32,45)},
                        {4:(45,45),5:(32,32)}, {4:(13,45),5:(0,45)},
                        {4:(45,45),5:(31,45)}, {4:(45,44),5:(32,44)}):
                self.assertEqual(guardian_reactions(visit,bad),[])
            self.assertIsNone(guardian_reactions(visit,{4:(45,45),5:(32,45)})[0]["following"])

    def test_partial_capture_is_setup_only(self):
        result=report()
        self.assertEqual((result["handoff"],result["pool"],result["activation"]),(2,3,4))
        self.assertEqual(result["damaged_samples"],1)
        self.assertFalse(result["review_retirement_and_exit"])

    def test_require_exact_identity_handoff_and_native_calls(self):
        for trace in (TRACE.replace(b"14 4",b"14 2"),
                      TRACE.replace(b"11 13",b"11 15"),TRACE+b"APPLIED 4 BOSS 9001 2\n"):
            with self.assertRaises(ValueError):
                report(trace)
        for calls in (CALLS.replace("3 14","3 15"),CALLS.replace("SetHitPointsMax","GetHitPointsMax")):
            with self.assertRaises(ValueError):
                report(calls=calls)
        for bad in (WORLD.replace(b"STN_fayagwod",b"STN_other"),
                    WORLD.replace(b"WORLD 3 ",b"WORLD 4 "),WORLD.replace(b"14,30,30",b"1,30,30")):
            with self.assertRaises(ValueError):
                report(world=bad)

    def test_retirement_and_exit_are_only_a_review_candidate(self):
        good=TRACE+RETIRED+EXIT
        self.assertTrue(report(good)["review_retirement_and_exit"])
        for trace in (TRACE+EXIT,TRACE+RETIRED,good.replace(b"EXIT",b"TEST_EXIT"),
                      good.replace(b"EXIT Next",b"WIPE Helic_30"),
                      good.replace(b"RETIRED 6 14",b"RETIRED 6 15"),
                      good.replace(b"13 30",b"13 45")):
            self.assertFalse(report(trace)["review_retirement_and_exit"])
        self.assertFalse(report(good,CALLS.replace("ChangeMap","KillPerso"))["review_retirement_and_exit"])
        extra="Helic_30 7 9 2 eProc_ChangeMap -1\n"
        self.assertFalse(report(good,CALLS+extra)["review_retirement_and_exit"])
        self.assertFalse(report(good,world=WORLD.replace(b"14,0,30",b"14,30,30"))["review_retirement_and_exit"])
