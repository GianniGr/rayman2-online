"""Synthetic fixtures only. No campaign IDs in this file are release data."""
import csv
import io
import hashlib
import unittest

if __package__:
    from .compile_events import compile_events, check_applied, worksheet, read_labels, COLUMNS
else:
    from compile_events import compile_events, check_applied, worksheet, read_labels, COLUMNS


TRACE = b"".join(("EDGE %d Sample 7 8 9 0 %d %d\n" % (i, i, i+1)).encode("ascii")
                 for i in range(6))
DIGEST = hashlib.sha256(TRACE).hexdigest()


def labels(*names):
    return "".join("%s %d %s 4\n" % (DIGEST, i, name)
                   for i, name in enumerate(names, 1) if name)


GUARDIAN_START = b"""VISIT 1 Helic_30
EDGE 1 Helic_30 30 16 20 0 1 6
APPLIED 1 SCENE 2 1
EDGE 3 Helic_30 30 16 20 0 6 4
EDGE 631 Helic_30 30 16 20 0 4 2
APPLIED 631 END_SCENE 2 1
EDGE 631 Helic_30 1 0 0 1 14 4
EDGE 727 Helic_30 14 11 13 0 1 2
GUARDIAN 727 BEGIN 1159 2
"""
GUARDIAN_HITS = b"""EDGE 1969 Helic_30 14 11 13 0 2 5
EDGE 1976 Helic_30 13 2 12 0 4 5
EDGE 2151 Helic_30 14 11 13 0 5 3
EDGE 3239 Helic_30 14 11 13 0 3 5
EDGE 3439 Helic_30 14 11 13 0 5 3
EDGE 3467 Helic_30 14 11 13 0 3 2
EDGE 4969 Helic_30 14 11 13 0 2 7
"""
DEACTIVATED = b"GUARDIAN 5017 DEACTIVATED 1159 2\n"
STOP = b"CONTROL_BIT 5026 13 2 12 17\n"
GUARDIAN_END = b"GUARDIAN 5026 END 1159 2\n"
GUARDIAN_RELEASE = b"RELEASE 5029 1159 2 3 0\n"
GUARDIAN = GUARDIAN_START + GUARDIAN_HITS + DEACTIVATED + STOP + GUARDIAN_END + GUARDIAN_RELEASE


class GuardianContract(unittest.TestCase):
    def test_receipts_are_not_rule_evidence(self):
        rules, report = compile_events([GUARDIAN])
        visit, = report["visits"]
        self.assertEqual(rules, "")
        self.assertEqual(visit["applied"], 2)
        self.assertEqual(visit["guardian"], [
            dict(frame=t,event=e,group=1159,token=2)
            for t,e in [(727,"BEGIN"),(5017,"DEACTIVATED"),(5026,"END")]])
        self.assertEqual(visit["releases"], [dict(frame=5029,group=1159,token=2,fighters=3,phases=0)])
        self.assertEqual({int(r[1]) for r in worksheet([GUARDIAN])},
                         {i for i,r in enumerate(GUARDIAN.splitlines(),1) if r.startswith(b"EDGE ")})
        intro = "Helic_30 30 16 20 0 1 6 SCENE 2\nHelic_30 30 16 20 0 4 2 END_SCENE 2\n"
        self.assertEqual(check_applied([GUARDIAN],intro)["applied"],2)
        with self.assertRaises(ValueError):
            check_applied([GUARDIAN],intro+"Helic_30 14 11 13 0 1 2 BOSS 9001\n")
        with self.assertRaises(ValueError):
            compile_events([GUARDIAN],require_final=True)

    def test_partial_wipes_and_restarts_do_not_complete_the_fight(self):
        partial = GUARDIAN_START + GUARDIAN_HITS
        for suffix in (b"", DEACTIVATED, DEACTIVATED+STOP, DEACTIVATED+STOP+GUARDIAN_END):
            raw = partial + suffix + b"BOUNDARY 5030 WIPE Helic_30 0\n" + GUARDIAN
            first, second = compile_events([raw])[1]["visits"]
            self.assertFalse(first["releases"])
            self.assertEqual(len(second["releases"]),1)
        for raw in (partial+b"VISIT 1 Helic_30\n"+DEACTIVATED,
                    partial+b"BOUNDARY 5000 WIPE Helic_30 0\n"+DEACTIVATED,
                    GUARDIAN+b"BOUNDARY 5028 EXIT Mapmonde 0\n"):
            with self.assertRaises(ValueError):
                compile_events([raw])

    def test_reject_unbound_or_mixed_encounters(self):
        for old,new in ((b"VISIT 1 Helic_30\n",b""), (b"Helic_30",b"Helic_31"),
                        (b"0 6 4",b"0 5 4"), (b"END_SCENE 2 1",b"END_SCENE 2 4"),
                        (b"631 Helic_30 1 0",b"632 Helic_30 1 0"),
                        (b"1 14 4",b"0 14 4"), (b"0 1 2\nGUARDIAN",b"0 3 2\nGUARDIAN"),
                        (b"727 BEGIN",b"728 BEGIN"), (b"1159 2",b"1159 1"),
                        (b"1159 2",b"9001 2"), (b"DEACTIVATED 1159 2",b"DEACTIVATED 1159 3"),
                        (b"END 1159 2",b"END 1159 0"), (b"BEGIN",b"UNKNOWN"),
                        (b"GUARDIAN 727",b"APPLIED 727 BOSS 9001 3\nGUARDIAN 727"),
                        (b"EDGE 1976",b"APPLIED 1969 BOSS 9001 9\nEDGE 1976"),
                        (b"EDGE 1976",b"APPLIED 1969 GATHER 4 2\nEDGE 1976")):
            with self.subTest(old=old,new=new), self.assertRaises(ValueError):
                compile_events([GUARDIAN.replace(old,new)])

    def test_exact_reaction_chain_and_controller_shutdown(self):
        for old,new in ((b"0 2 5",b"0 2 7"), (b"0 3 5",b"0 3 4"),
                        (b"0 2 7",b"0 2 5"), (b"0 5 3",b"0 4 3"),
                        (b"3239 Helic_30 14 11",b"3239 Helic_30 14 12"),
                        (b"0 4 5",b"0 3 5"), (b"5017 DEACTIVATED",b"4969 DEACTIVATED"),
                        (DEACTIVATED,b""), (DEACTIVATED,DEACTIVATED*2),
                        (DEACTIVATED,b"EDGE 5000 Helic_30 14 11 13 0 7 2\n"+DEACTIVATED),
                        (STOP,b""), (STOP,STOP*2), (STOP,STOP.replace(b"5026",b"5017")),
                        (STOP,STOP+b"EDGE 5026 Helic_30 13 2 12 0 5 6\n"),
                        (GUARDIAN_END,b""), (GUARDIAN_END,GUARDIAN_END*2),
                        (GUARDIAN_RELEASE,GUARDIAN_RELEASE*2),
                        (b"5029 1159 2 3 0",b"5029 1159 3 3 0"),
                        (b"5029 1159 2 3 0",b"5029 1159 2 0 0"),
                        (b"5029 1159 2 3 0",b"5029 1159 2 3 1"),
                        (b"5029 1159 2 3 0",b"5029 9001 2 3 0")):
            with self.subTest(old=old,new=new), self.assertRaises(ValueError):
                compile_events([GUARDIAN.replace(old,new)])


TEMPLE_START = b"""VISIT 1 Water_20
EDGE 2 Water_20 13 2 12 0 1 3
EDGE 14 Water_20 1 0 0 1 2 4
EDGE 50 Water_20 38 10 22 0 2 6
EDGE 51 Water_20 23 13 16 0 1 6
EDGE 60 Water_20 23 13 16 0 6 7
EDGE 70 Water_20 23 13 16 0 7 8
EDGE 80 Water_20 1 0 0 0 21 2
EDGE 80 Water_20 1 0 0 1 2 4
EDGE 90 Water_20 23 13 16 0 8 3
EDGE 90 Water_20 13 2 12 0 3 4
TEMPLE 90 BEGIN 1158 11
"""
TEMPLE_DROP = b"""EDGE 100 Water_20 23 13 16 0 3 4
EDGE 101 Water_20 38 10 22 0 6 1
EDGE 103 Water_20 38 10 22 0 1 5
EDGE 103 Water_20 23 13 16 0 4 3
EDGE 103 Water_20 23 13 16 0 3 9
TEMPLE 103 CONTACT 1158 9
"""
TEMPLE_FADE = b"""EDGE 105 Water_20 38 10 22 0 5 3
EDGE 106 Water_20 23 13 16 0 9 2
EDGE 240 Water_20 23 13 16 0 2 5
EDGE 271 Water_20 1 0 0 0 21 2
EDGE 271 Water_20 1 0 0 1 2 4
TEMPLE 271 KEY 1158 9
TEMPLE 271 DEACTIVATED 1158 9
"""
TEMPLE_END = b"TEMPLE 273 END 1158 8\n"
TEMPLE = TEMPLE_START + TEMPLE_DROP + TEMPLE_FADE + TEMPLE_END


class TempleContract(unittest.TestCase):
    def test_passive_receipts_are_never_rules_or_release(self):
        rules, report = compile_events([TEMPLE])
        visit, = report["visits"]
        self.assertEqual((rules, visit["applied"], visit["releases"]), ("", 0, []))
        self.assertEqual(visit["temple"], [
            dict(frame=t, event=e, key=1158, survivors=mask) for t, e, mask in
            [(90, "BEGIN", 11), (103, "CONTACT", 9), (271, "KEY", 9),
             (271, "DEACTIVATED", 9), (273, "END", 8)]])
        self.assertEqual({int(r[1]) for r in worksheet([TEMPLE])},
                         {i for i, row in enumerate(TEMPLE.splitlines(), 1) if row.startswith(b"EDGE ")})
        with self.assertRaises(ValueError):
            check_applied([TEMPLE], "Water_20 23 13 16 0 8 3 BOSS 1158\n")
        with self.assertRaises(ValueError):
            compile_events([TEMPLE], hashlib.sha256(TEMPLE).hexdigest()+" 12 GATHER 1158")
        with self.assertRaises(ValueError):
            compile_events([TEMPLE], require_final=True)

    def test_partial_diagnostics_and_independent_visits(self):
        for i, row in enumerate(TEMPLE.splitlines(), 1):
            if row.startswith(b"TEMPLE "):
                partial = b"\n".join(TEMPLE.splitlines()[:i])+b"\n"
                visit, = compile_events([partial])[1]["visits"]
                self.assertEqual(visit["temple"][-1]["event"], row.split()[2].decode())
        miss = (TEMPLE_START + b"EDGE 100 Water_20 38 10 22 0 6 1\n"
                b"EDGE 105 Water_20 38 10 22 0 1 4\nBOUNDARY 107 WIPE Water_20 0\n")
        first, second = compile_events([miss + TEMPLE.replace(b"Water_20", b"water_20")])[1]["visits"]
        self.assertEqual([r["event"] for r in first["temple"]], ["BEGIN"])
        self.assertEqual(second["temple"][-1]["event"], "END")
        self.assertFalse(first["releases"] or second["releases"])
        for split in (TEMPLE_START, TEMPLE_START + TEMPLE_DROP):
            with self.assertRaises(ValueError):
                compile_events([split+b"VISIT 1 Water_20\n"+TEMPLE[len(split):]])

    def test_independent_arming_and_same_frame_contact(self):
        arm = b"EDGE 50 Water_20 38 10 22 0 2 6\n"
        later = TEMPLE.replace(arm, b"").replace(b"EDGE 101", arm.replace(b"50", b"101")+b"EDGE 101")
        self.assertEqual(compile_events([later])[1]["visits"][0]["temple"][-1]["event"], "END")
        # Both rows are emitted together after all of the step's edges.
        start = TEMPLE_START.split(b"TEMPLE")[0]
        same = (start + b"EDGE 90 Water_20 38 10 22 0 6 1\nEDGE 90 Water_20 38 10 22 0 1 5\n"
                b"TEMPLE 90 BEGIN 1158 11\nTEMPLE 90 CONTACT 1158 11\n")
        self.assertEqual(len(compile_events([same])[1]["visits"][0]["temple"]), 2)

    def test_native_control_and_post_kill_survivors(self):
        # A reflex edge does not require the engine to log an unchanged intelligence.
        reflex_only = b"".join(row for row in TEMPLE.splitlines(keepends=True)
                               if not row.endswith(b" 0 21 2\n"))
        self.assertEqual(compile_events([reflex_only])[1]["visits"][0]["temple"][-1]["event"], "END")
        lost = TEMPLE.replace(TEMPLE_END, b"EDGE 272 Water_20 1 0 0 1 4 14\n"+TEMPLE_END)
        self.assertEqual(compile_events([lost])[1]["visits"][0]["temple"][-1]["survivors"], 8)
        with self.assertRaises(ValueError):
            compile_events([lost.replace(b"END 1158 8", b"END 1158 9")])

    def test_reject_invalid_records_or_mixed_encounters(self):
        for old, new in (
                (b"VISIT 1 Water_20\n", b""), (b"VISIT 1 ", b"VISIT 2 "),
                (b"Water_20", b"Water_21"), (b"EDGE 103 Water_20", b"EDGE 103 Helic_30"),
                (b"1158", b"1159"), (b"BEGIN", b"START"), (b"BEGIN 1158 11", b"BEGIN 1158 10"),
                (b"CONTACT 1158 9", b"CONTACT 1158 13"), (b"KEY 1158 9", b"KEY 1158 11"),
                (b"DEACTIVATED 1158 9", b"DEACTIVATED 1158 1"), (b"END 1158 8", b"END 1158 0"),
                (b"END 1158 8", b"END 1158 16"), (b"END 1158 8", b"END 1158 08"),
                (b"END 1158 8", b"END 1158 8 1"), (b"273 END", b"272 END"),
                (b"273 END", b"4294967296 END"), (b"271 DEACTIVATED", b"272 DEACTIVATED"),
                (b"TEMPLE 103 CONTACT 1158 9\n", b""), (b"TEMPLE 271 KEY 1158 9\n", b""),
                (b"TEMPLE 271 DEACTIVATED 1158 9\n", b""), (TEMPLE_END, TEMPLE_END*2),
                (b"TEMPLE 271 DEACTIVATED", b"PLACED 271 9 9\nTEMPLE 271 DEACTIVATED"),
                (b"TEMPLE 90", b"APPLIED 90 BOSS 1158 2\nTEMPLE 90"),
                (b"EDGE 101", b"APPLIED 100 SCRIPT 90 2\nEDGE 101"),
                (b"EDGE 101", b"EDGE 90 Water_20 39 5 7 0 1 2\nEDGE 101"),
                (b"TEMPLE 271 KEY", b"REMOVED 271 23 13 16 3 3\nTEMPLE 271 KEY"),
                (TEMPLE_END, b"RETIRED 272 23 13 16 3\n"+TEMPLE_END),
                (TEMPLE_END, b"EDGE 272 Water_20 37 16 21 0 6 4\nAUTO 272 SCENE 37 4\n"+TEMPLE_END),
                (TEMPLE_END, b"EDGE 272 Water_20 40 2 7 0 4 2\nENTRY 272 BEGIN 40\n"+TEMPLE_END),
                (TEMPLE_END, b"BOUNDARY 272 WIPE Water_20 0\n"+TEMPLE_END)):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                compile_events([TEMPLE.replace(old, new)])
        for suffix in (b"RELEASE 273 1158 8 8 0\n", b"BOUNDARY 272 EXIT Poloc_10 0\n",
                       b"BOUNDARY 274 FINALE Water_20 1158\n", b"EDGE 274 Water_20 23 13 16 0 5 3\n"):
            with self.subTest(suffix=suffix), self.assertRaises(ValueError):
                compile_events([TEMPLE+suffix])

    def test_reject_missing_or_discontinuous_native_evidence(self):
        for old, new in (
                (b"13 2 12 0 1 3", b"13 2 12 0 1 2"), (b"13 2 12", b"13 2 11"),
                (b"13 2 12 0 3 4", b"13 2 12 0 1 3"),
                (b"23 13 16", b"23 13 17"), (b"38 10 22", b"38 11 22"),
                (b"23 13 16 0 1 6", b"23 13 16 1 1 6"),
                (b"0 6 7", b"0 6 8"), (b"0 7 8", b"0 6 8"), (b"0 8 3", b"0 8 4"),
                (b"EDGE 80 Water_20 1 0 0 1 2 4\n", b""),
                (b"80 Water_20 1 0 0 0 21 2", b"80 Water_20 1 0 0 0 21 3"),
                (b"80 Water_20 1", b"90 Water_20 1"), (b"90 BEGIN", b"91 BEGIN"),
                (b"0 2 6", b"0 2 1"), (b"0 6 1", b"0 2 1"), (b"0 1 5", b"0 1 4"),
                (b"103 CONTACT", b"104 CONTACT"), (b"0 4 3", b"0 4 9"),
                (b"0 3 9", b"0 3 4"), (b"0 5 3", b"0 1 3"), (b"0 9 2", b"0 9 5"),
                (b"EDGE 105 Water_20 38 10 22 0 5 3\n", b""),
                (b"EDGE 240 Water_20 23 13 16 0 2 5\n", b""),
                (b"271 Water_20 1", b"270 Water_20 1"),
                (b"271 Water_20 1 0 0 1 2 4", b"271 Water_20 1 0 0 1 14 4"),
                (b"271 Water_20 1 0 0 1 2 4", b"271 Water_20 2 0 0 1 2 4")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                compile_events([TEMPLE.replace(old, new)])


class EventCompiler(unittest.TestCase):
    def test_page_token_roundtrips_unsigned_scene_and_vote(self):
        from net.protocol import frame_key, SKIP
        for token in [0xffffffff] + [0xa0000000 | page << 24 | 0xffffff for page in range(1,32)]:
            self.assertEqual(frame_key(f"SCENE 123 {token}\n".encode()), (b"SCENE",123))
            vote = SKIP.fullmatch(f"SKIP 123 {token}".encode())
            self.assertIsNotNone(vote)
            self.assertEqual(int(vote[2]),token)
        self.assertIsNone(frame_key(b"SCENE 123 4294967296\n"))

    def test_learn_guide_pages_rotate_without_dropping_the_scene(self):
        from campaign.compile_events import parse_trace
        from campaign.survey import verify_scene_stream
        raw = (b"VISIT 1 Learn_10\nEDGE 1 Learn_10 54 23 32 0 4 11\nDIALOGUE 1 BEGIN 54 20\n"
               b"EDGE 2 Learn_10 54 23 32 0 11 4\n"
               b"EDGE 3 Learn_10 54 23 32 0 4 11\nDIALOGUE 3 NEXT 54 21\n"
               b"EDGE 4 Learn_10 54 23 32 0 11 5\nDIALOGUE 4 END 54 21\n")
        stream = [(line+"\n").encode() for t, token in enumerate((20, 20, 21, 0), 101)
                  for line in (f"SCENE {t} {token}", f"STATE {t} 0 0 0 1 0 0 0", f"WORLD {t} 10 10 0 0")]
        visit, = parse_trace(raw)
        report = verify_scene_stream(visit, 101, stream)
        self.assertEqual((report["cinematic"], report["native_open"]), (3, False))
        self.assertEqual([r["event"] for r in visit["dialogue"]], ["BEGIN", "NEXT", "END"])
        self.assertEqual(compile_events([raw])[0], "")
        for old, new in ((b"54 23 32", b"54 23 33"), (b"Learn_10", b"Learn_20"),
                         (b"NEXT 54 21", b"NEXT 54 20"), (b"11 4", b"11 5"),
                         (b"END 54 21", b"END 54 20"), (b"11 5", b"11 4")):
            with self.assertRaises(ValueError):
                parse_trace(raw.replace(old,new))
        for t, wrong in ((102, 0), (103, 20), (104, 21)):
            bad = [f"SCENE {t} {wrong}\n".encode() if row.startswith(f"SCENE {t} ".encode())
                   else row for row in stream]
            with self.assertRaisesRegex(ValueError, "scene snapshot mismatch"):
                verify_scene_stream(visit, 101, bad)

    def test_outro_closes_before_script_release(self):
        start = b"EDGE 1 Sample 7 8 9 0 0 1\nAPPLIED 1 SCRIPT 4 10\n"
        terminal = b"EDGE 3 Sample 7 8 9 0 1 2\nAPPLIED 3 END_SCRIPT 4 10\n"
        release = b"RELEASE 5 4 10 8 0\n"
        for opening, closing in [
                (b"EDGE 2 Sample 55 18 42 0 6 4\nAUTO 2 SCENE 55 11\n",
                 b"EDGE 4 Sample 55 18 42 0 4 7\nAUTO 4 END_SCENE 55 11\n"),
                (b"EDGE 2 Sample 55 18 42 0 4 2\nENTRY 2 BEGIN 55\n",
                 b"EDGE 4 Sample 55 18 42 0 2 7\nENTRY 4 END 55\n"),
                (b"EDGE 2 Sample 55 18 42 0 6 4\nAPPLIED 2 SCENE 8 11\n",
                 b"EDGE 4 Sample 55 18 42 0 4 7\nAPPLIED 4 END_SCENE 8 11\n")]:
            with self.assertRaisesRegex(ValueError, "release"):
                compile_events([start + opening + terminal + release])
            _, report = compile_events([start + opening + terminal + closing + release])
            self.assertEqual(report["visits"][0]["releases"],
                             [dict(frame=5, group=4, token=10, fighters=8, phases=0)])

    def test_map_scene_requires_exact_natural_destination(self):
        raw=b"EDGE 1 Sample 1 2 3 0 1 5\nBOUNDARY 90 EXIT Next 0\n"
        rule,_=compile_events([raw],hashlib.sha256(raw).hexdigest()+" 1 SCENE_TO_EXIT 8")
        self.assertEqual(rule,"Sample 1 2 3 0 1 5 SCENE_TO_EXIT 8 next\n")
        actual=raw.replace(b"BOUNDARY",b"APPLIED 1 SCENE_TO_EXIT 8 34\nBOUNDARY")
        self.assertEqual(check_applied([actual],rule)["boundaries"],{"EXIT":1})
        for bad in [actual.replace(b"EXIT Next",b"TEST_EXIT Next"),
                    actual.replace(b"Next",b"Other"),actual.split(b"BOUNDARY")[0]]:
            with self.assertRaises(ValueError):
                check_applied([bad],rule)
        with self.assertRaises(ValueError):
            compile_events([TRACE],labels("SCENE_TO_EXIT"))

    def test_scan_leaves_unobserved_maps_explicit(self):
        rules, report = compile_events([TRACE], expected=["Sample", "Missing"])
        self.assertEqual(rules, "")
        self.assertEqual(report["untraced"], ["Missing"])
        self.assertEqual(report["without_rules"], ["Missing", "Sample"])
        self.assertEqual(report["visits"][0]["sha256"], DIGEST)

    def test_nested_scene_and_explicit_finale(self):
        review = labels("BOSS", "PHASE", "SCENE", "END_SCENE", "END_BOSS", "FINALE")
        rules, report = compile_events([TRACE], review)
        self.assertEqual(len(rules.splitlines()), 6)
        self.assertIn("Sample 7 8 9 0 5 6 FINALE 4\n", rules)
        self.assertEqual(report["reviewed_finales"], [("Sample", 4)])
        self.assertFalse(report["verified_finales"])
        with self.assertRaisesRegex(ValueError, "no verified finale"):
            compile_events([TRACE], review, require_final=True)
        raw = TRACE + b"BOUNDARY 200 FINALE Sample 4\n"
        committed = review.replace(DIGEST, hashlib.sha256(raw).hexdigest())
        self.assertEqual(compile_events([raw], committed, require_final=True)[0], rules)
        _, report = compile_events([raw], committed)
        self.assertEqual(report["verified_finales"], [("Sample", 4)])

    def test_credits_are_never_ai_terminal_proof(self):
        names = ("BOSS", "END_BOSS", "FINALE")
        rules, _ = compile_events([TRACE], labels(*names))
        actual = b"".join(line + b"\n" + f"APPLIED {i} {name} 4 91\n".encode()
                          for i, (line, name) in enumerate(zip(TRACE.splitlines(), names)))
        actual += b"RELEASE 2 4 91 1 0\n"
        actual += b"EDGE 3 Sample 55 18 42 0 6 4\nAUTO 3 SCENE 55 92\nCREDITS 500 55 92 15\n"
        for event in ("FINALE Sample 4", "DISMISS Sample 0"):
            raw = actual + f"BOUNDARY 500 {event}\n".encode()
            review = "".join(f"{hashlib.sha256(raw).hexdigest()} {2*i+1} {name} 4\n"
                             for i, name in enumerate(names))
            with self.assertRaisesRegex(ValueError, "credits cannot verify"):
                check_applied([raw], rules, True)
            with self.assertRaisesRegex(ValueError, "credits cannot verify"):
                compile_events([raw], review, require_final=True)

    def test_reject_incomplete_or_unmatched(self):
        for review in (labels("BOSS"), labels("SCRIPT", "END_BOSS"),
                       labels("PHASE"), labels("FINALE"), labels("SCENE"),
                       labels("SCRIPT", "END_SCRIPT", "SCENE", "FINALE", "END_SCENE")):
            with self.assertRaises(ValueError):
                compile_events([TRACE], review)
        with self.assertRaises(ValueError):
            compile_events([TRACE], labels("BOSS", "END_BOSS"), require_final=True)

    def test_reject_drift_and_unreviewed_repeat(self):
        review = labels("SCRIPT", "END_SCRIPT")
        changed = TRACE.replace(b" 7 ", b" 8 ")
        with self.assertRaises(ValueError):
            compile_events([changed], review)
        repeat = TRACE.replace(b"EDGE 5 ", b"EDGE 8 ")
        with self.assertRaises(ValueError):
            compile_events([TRACE, repeat], review)
        with self.assertRaises(ValueError):
            compile_events([TRACE + TRACE])

    def test_reject_invalid_or_derived_evidence(self):
        for raw in (b"", b"PHASE 1 1 2\n", b"EDGE 8 X 1 2 3 2 4 5\n",
                    b"EDGE 8 X 1 2 3 0 2 2\n", b"EDGE 1 Menu 1 2 3 0 4 5\n"):
            with self.assertRaises(ValueError):
                compile_events([raw])


class CaptureWorkflow(unittest.TestCase):
    def test_return_portal_checks_native_contact_owner_and_destination(self):
        import tempfile
        from pathlib import Path
        from campaign.survey import portal_exit
        with tempfile.TemporaryDirectory() as work:
            folder=Path(work)
            trace=("VISIT 1 GLob_30\nEDGE 12 GLob_30 42 15 23 0 2 3\n"
                   "EDGE 20 GLob_30 42 15 23 0 3 6\nBOUNDARY 25 EXIT mapmonde 0\n")
            calls=("GLob_30 12 42 2 eFunc_DistanceToPersoCenter -1\n"
                   "GLob_30 12 42 0 PORTAL_CENTER_SEAT 2\n"
                   "GLob_30 12 42 2 eCond_Lesser 1\nGLob_30 12 42 2 eCond_Et 1\n"
                   "GLob_30 25 42 2 eProc_ChangeMap -1\n")
            world="".join(f"LIFE {t} 0 0\nOWNERS {t} 1 2 0 0\nSTATE {t} 1 2 3 1 4 5 6\n"
                          f"WORLD {t} 12 12 1 0 42,pastille,YAM_PastilleVer,46,0,0,1,1,1\n"
                          for t in (12,25,26))
            files={"1.trace":trace,"2.trace":"VISIT 1 Mapmonde\nEDGE 1 Mapmonde 3 2 2 0 1 2\n",
                   "1.trace.ai":calls,"host.world.log":world}
            for name,text in files.items():
                (folder/name).write_text(text)
            self.assertEqual(portal_exit(folder)["seat"],2)
            for name,old,new in [("1.trace"," EXIT "," TEST_EXIT "),("2.trace","Mapmonde","Other"),
                                 ("1.trace.ai","CENTER","RANGE"),("1.trace.ai","Lesser 1","Lesser 0"),
                                 ("1.trace.ai","25 42","25 43"),("host.world.log","LIFE 12 0","LIFE 12 2"),
                                 ("host.world.log","OWNERS 26 1 2","OWNERS 26 1 3")]:
                (folder/name).write_text(files[name].replace(old,new))
                self.assertIsNone(portal_exit(folder))
                (folder/name).write_text(files[name])

    def labels(self, raw, rows):
        stream = io.StringIO()
        out = csv.writer(stream)
        out.writerow(COLUMNS)
        out.writerows(rows)
        stream.seek(0)
        return read_labels([raw], stream)

    def test_multivisit_and_review(self):
        raw = b"VISIT 0 Sample\r\n" + TRACE + b"VISIT 0 Sample\n" + TRACE
        rows = list(worksheet([raw]))
        self.assertEqual(len(rows), 12)
        self.assertEqual(rows[6][1:4], ("9", "2", "0"))
        self.assertEqual(rows[6][-3], "2")
        for i in [0, 6]:
            rows[i] = rows[i][:-2] + ("BOSS", "9")
            rows[i+1] = rows[i+1][:-2] + ("END_BOSS", "9")
        labels_text = self.labels(raw, reversed(rows))
        rules, report = compile_events([raw], labels_text)
        self.assertEqual(len(report["visits"]), 2)
        self.assertEqual(len(rules.splitlines()), 2)
        with self.assertRaises(ValueError):
            self.labels(raw, rows[:-1])
        with self.assertRaises(ValueError):
            self.labels(raw, rows + rows[:1])
        rows[0] = rows[0][:4] + ("Wrong",) + rows[0][5:]
        with self.assertRaises(ValueError):
            self.labels(raw, rows)

    def test_boundaries_and_empty_maps(self):
        _, report = compile_events([b"VISIT 0 Sample\n"], expected=["Sample"])
        self.assertEqual(report["untraced"], ["Sample"])
        with self.assertRaises(ValueError):
            compile_events([b"VISIT 0 Other\n" + TRACE])
        with self.assertRaises(ValueError):
            compile_events([TRACE + b"VISIT 0 Other\nAPPLIED 0 SCENE 1 4\n"])
        with self.assertRaises(ValueError):
            compile_events([TRACE + b"APPLIED 5 SCENE 1 4\nAPPLIED 5 SCENE 1 5\n"])

    def test_diagnostics_are_independent_evidence(self):
        names = ["BOSS", "PHASE", "SCENE", "END_SCENE", "END_BOSS", "FINALE"]
        rules, _ = compile_events([TRACE], labels(*names))
        actual = b"VISIT 0 Sample\n"
        for i, line in enumerate(TRACE.splitlines()):
            actual += line + b"\n"
            if i == 1:
                actual += b"PHASE 4 91 2\n"
            token = 92 if i in (2, 3) else 91
            actual += ("APPLIED %d %s 4 %d\n" % (i, names[i], token)).encode("ascii")
            if names[i] == "END_BOSS":
                actual += b"RELEASE 4 4 91 1 1\n"
        with self.assertRaisesRegex(ValueError,"without native completion"):
            check_applied([actual],rules,True)
        actual += b"BOUNDARY 200 FINALE Sample 4\n"
        self.assertEqual(compile_events([actual])[0], "")
        self.assertEqual(check_applied([actual], rules, True)["applied"], 6)
        release = b"RELEASE 4 4 91 1 1\n"
        for bad in (b"", release * 2, b"RELEASE 3 4 91 1 1\n", b"RELEASE 4 4 91 1 0\n",
                    b"RELEASE 4 4 91 0 1\n", b"RELEASE 4 4 91 16 1\n", b"RELEASE 4 4 92 1 1\n"):
            with self.assertRaises(ValueError):
                check_applied([actual.replace(release, bad)], rules)
        for altered in [actual.replace(b"END_SCENE 4 92", b"END_SCENE 4 91"),
                        actual.replace(b"FINALE 4 91", b"FINALE 4 92"),
                        actual.replace(b"APPLIED 1 PHASE 4 91\n", b""),
                        actual.replace(b"APPLIED 0 BOSS", b"APPLIED 1 BOSS"),
                        actual.replace(b"APPLIED 0 BOSS", b"APPLIED 0 SCRIPT"),
                        actual.replace(b"SCENE 4 92", b"SCENE 4 91"),
                        actual.replace(b"PHASE 4 91 2", b"PHASE 4 91 3"),
                        actual.replace(b"PHASE 4 91 2", b"PHASE 5 91 2"),
                        actual.replace(b"FINALE Sample 4", b"WIPE Sample 0"),
                        actual.replace(b"FINALE Sample 4", b"FINALE Sample 8"),
                        actual + b"BOUNDARY 201 EXIT Other 0\n"]:
            with self.assertRaises(ValueError):
                check_applied([altered], rules)
        with self.assertRaises(ValueError):
            check_applied([actual], rules + "Other 1 0 0 0 0 1 GATHER 2\n")

    def test_case_aliases_and_regroup_proof(self):
        rules, _ = compile_events([TRACE], labels("GATHER"))
        raw = (b"EDGE 1 SAMPLE 7 8 9 0 0 1\nAPPLIED 1 GATHER 4 1\n"
               b"PLACED 1 10 10\nBOUNDARY 135 EXIT Next 0\n")
        self.assertEqual(check_applied([raw],rules)["boundaries"],{"EXIT":1})
        _, report = compile_events([raw.replace(b" EXIT ",b" TEST_EXIT ")])
        self.assertEqual(report["visits"][0]["boundary"]["event"],"TEST_EXIT")
        for bad in [raw.replace(b"10 10",b"10 2"),raw.replace(b"10 10",b"10 14"),
                    raw.replace(b"PLACED 1",b"PLACED 2"),raw.replace(b"EXIT Next",b"EXIT Sample")]:
            with self.assertRaises(ValueError):
                check_applied([bad],rules)
        with self.assertRaises(ValueError):
            check_applied([raw],rules+rules.lower().replace("gather","GATHER"))
        with self.assertRaises(ValueError):
            compile_events([TRACE,TRACE.replace(b"Sample",b"sample")],labels("GATHER"))

    def test_interrupted_replay_cannot_supply_a_missing_rule(self):
        rules, _ = compile_events([TRACE],labels("BOSS","END_BOSS"))
        start = b"EDGE 1 SAMPLE 7 8 9 0 0 1\nAPPLIED 1 BOSS 4 10\n"
        interrupted = start + b"BOUNDARY 3 WIPE SAMPLE 0\n"
        success = start + b"EDGE 4 SAMPLE 7 8 9 0 1 2\nAPPLIED 4 END_BOSS 4 10\n"
        success += b"RELEASE 4 4 10 1 0\n"
        with self.assertRaisesRegex(ValueError,"never exercised"):
            check_applied([interrupted],rules)
        report = check_applied([interrupted,success],rules)
        self.assertEqual((report["applied"],report["canceled_by_wipe"]),(2,1))
        _, report = compile_events([success],expected=["Sample"])
        self.assertFalse(report["untraced"])
        with self.assertRaisesRegex(ValueError,"wiped visit"):
            compile_events([interrupted],hashlib.sha256(interrupted).hexdigest()+" 1 BOSS 4")


class EntrySurvey(unittest.TestCase):
    def test_map_scene_ends_before_next_visit(self):
        from campaign.survey import verify_scene_batch
        scene=dict(level="First",rows=[(2,1,None)],applied={2:("SCENE_TO_EXIT",4,19)},
                   boundary=dict(event="EXIT",target="Next"))
        other=dict(level="Next",rows=[],applied={},boundary=None)
        lines=[]
        for tick, token in [(60,0),(61,19),(62,19),(63,0)]:
            lines += [b"SCENE %d %d\n"%(tick,token),b"STATE %d 0 0 0 1 1 2 3\n"%tick,
                      b"WORLD %d 10 10 0 0\n"%tick]
        names={1:"Menu",61:"first",63:"Next"}
        runs=verify_scene_batch([scene,other],names,lines)
        self.assertEqual([s["cinematic"] for s in runs],[2,0])
        lines[-3]=b"SCENE 63 19\n"
        with self.assertRaises(ValueError):
            verify_scene_batch([scene,other],names,lines)

    def test_scene_dispatch_and_snapshot_agreement(self):
        from campaign.survey import verify_scene_stream
        visit=dict(rows=[(1,1,None),(3,3,None)],applied={1:("SCENE",1,7),3:("END_SCENE",1,7)},boundary=None)
        lines=[]
        for tick, scene in [(61,7),(62,7),(63,0)]:
            lines += [b"SCENE %d %d\n"%(tick,scene),b"STATE %d 0 0 0 1 1 2 3\n"%tick,
                      b"WORLD %d 10 10 0 0\n"%tick]
        self.assertEqual(verify_scene_stream(visit,61,lines),dict(paired=3,cinematic=2))
        for bad in [lines[:-1], lines[:3]+lines[6:],lines[:3]+[b"SCENE 62 0\n"]+lines[4:]]:
            with self.assertRaises(ValueError):
                verify_scene_stream(visit,61,bad)

    def test_shared_movie_receipts(self):
        from campaign.compile_events import parse_trace
        from campaign.survey import verify_scene_stream
        start = b"VISIT 1 Other\nEDGE 1 Other 55 18 42 0 6 4\nAUTO 1 SCENE 55 23\n"
        end = b"EDGE 3 Other 55 18 42 0 4 2\nAUTO 3 END_SCENE 55 23\n"
        lines=[]
        for tick, scene in [(61,23),(62,23),(63,0)]:
            lines += [b"SCENE %d %d\n"%(tick,scene),b"STATE %d 0 0 0 1 1 2 3\n"%tick,
                      b"WORLD %d 10 10 0 0\n"%tick]
        self.assertTrue(verify_scene_stream(parse_trace(start)[0],61,lines[:6])["native_open"])
        for close in [end,end.replace(b"55 18 42 0 4 2",b"1 0 0 1 14 4")]:
            visit=parse_trace(start+close)[0]
            self.assertFalse(visit["applied"])
            self.assertEqual(verify_scene_stream(visit,61,lines),
                             dict(paired=3,cinematic=2,native_edges=2,native_open=False))
            self.assertEqual(compile_events([start+close])[0],"")
        for raw in [start.replace(b"6 4",b"1 6"),start+end.replace(b"55 23",b"55 22"),
                    start+end.replace(b"55 18",b"56 18"),start+end.replace(b"3 END",b"4 END")]:
            with self.assertRaises(ValueError):
                parse_trace(raw)

    def test_razor_outro_holds_until_flash_exit(self):
        from campaign.compile_events import parse_trace
        start = (b"VISIT 1 Rhop_10\nEDGE 30 Rhop_10 20 16 19 0 9 12\n"
                 b"EDGE 32 Rhop_10 55 15 39 0 1 6\nEDGE 36 Rhop_10 55 15 39 0 6 4\n"
                 b"AUTO 36 SCENE 55 7\n")
        flash = b"EDGE 110 Rhop_10 61 35 44 0 1 2\n"
        end = b"BOUNDARY 145 EXIT End_10 0\n"
        for branch in (b"9", b"15"):
            visit, = parse_trace(start.replace(b" 9 12", b" "+branch+b" 12")+flash+end)
            self.assertEqual(list(visit["automatic"].values()), [("SCENE",55,7)])
            self.assertFalse(visit["applied"])
        self.assertIsNone(parse_trace(start)[0]["boundary"])
        self.assertEqual(parse_trace(start+b"BOUNDARY 40 WIPE Rhop_10 0\n")[0]["boundary"]["event"],"WIPE")
        for invalid in (start.replace(b"9 12",b"9 8"), start.replace(b"1 6\n",b"1 3\n"),
                        start+end, start+flash.replace(b"35 44",b"35 43")+end,
                        start+b"EDGE 40 Rhop_10 55 15 39 0 4 8\n"+flash+end,
                        start+b"EDGE 40 Rhop_10 1 0 0 1 14 4\nAUTO 40 END_SCENE 55 7\n",
                        start+flash+end.replace(b"End_10",b"Staff_10"),
                        start+flash+end.replace(b"EXIT",b"TEST_EXIT")):
            with self.subTest(raw=invalid), self.assertRaises(ValueError):
                parse_trace(invalid)

    def test_ski_rescue_only_closes_on_hero_after_captions(self):
        from campaign.compile_events import parse_trace
        begin = (b"VISIT 1 Ski_10\nEDGE 1 Ski_10 55 23 31 0 1 6\n"
                 b"EDGE 1424 Ski_10 54 18 22 0 3 7\nEDGE 1424 Ski_10 54 18 22 0 7 8\n"
                 b"EDGE 1425 Ski_10 57 25 33 0 1 2\nEDGE 1426 Ski_10 55 23 31 0 6 4\n"
                 b"AUTO 1426 SCENE 55 1\n")
        pages = b"".join(b"EDGE %d Ski_10 58 23 34 0 2 3\nEDGE %d Ski_10 58 23 34 0 3 2\n"
                         % (t,t+50) for t in range(1500,2700,100))
        end = (b"EDGE 3409 Ski_10 1 0 0 0 2 10\nEDGE 3409 Ski_10 1 0 0 1 4 14\n"
               b"EDGE 3409 Ski_10 55 23 31 0 4 2\n")
        cleanup = b"EDGE 3409 Ski_10 58 23 34 0 2 1\nEDGE 3409 Ski_10 58 23 34 0 1 2\n"
        release = b"EDGE 3409 Ski_10 1 0 0 0 10 2\nEDGE 3409 Ski_10 1 0 0 1 14 4\n"
        close = b"AUTO 3409 END_SCENE 55 1\n"
        for extra in (b"", cleanup):
            self.assertEqual(list(parse_trace(begin+pages+end+extra+release+close)[0]["automatic"].values()),
                             [("SCENE",55,1), ("END_SCENE",55,1)])
        for bad in (begin.replace(b"54 18 22", b"54 18 23"), begin+pages+end+close,
                    begin+pages.split(b"\n",2)[2]+end+release+close,
                    begin+pages+end+cleanup+cleanup+release+close,
                    begin+pages+end+release.replace(b"1 0 0 1", b"2 0 0 1")+close):
            with self.assertRaises(ValueError):
                parse_trace(bad)

    def test_ski_clear_selector_and_real_handback(self):
        from campaign.compile_events import parse_trace
        start = (b"VISIT 1 Ski_10\nEDGE 10 Ski_10 72 29 38 0 1 2\n"
                 b"EDGE 11 Ski_10 68 23 31 0 1 3\nEDGE 12 Ski_10 69 25 33 0 1 2\n"
                 b"EDGE 13 Ski_10 68 23 31 0 3 4\nAUTO 13 SCENE 68 8\n")
        skip = b"EDGE 30 Ski_10 68 23 31 0 4 8\n"
        end = (b"EDGE 40 Ski_10 1 0 0 0 2 10\nEDGE 40 Ski_10 1 0 0 1 4 14\n"
               b"EDGE 40 Ski_10 68 23 31 0 4 2\n")
        release = b"EDGE 41 Ski_10 1 0 0 0 10 2\nEDGE 41 Ski_10 1 0 0 1 14 4\n"
        close = b"AUTO 41 END_SCENE 68 8\n"
        for raw in (start+end, start+skip+end.replace(b"31 0 4 2", b"31 0 8 2")):
            self.assertEqual(list(parse_trace(raw+release+close)[0]["automatic"].values()),
                             [("SCENE",68,8), ("END_SCENE",68,8)])
        for raw in (start.replace(b"72 29 38", b"72 29 39"), start.replace(b"0 3 4", b"0 9 4"),
                    start+skip+b"AUTO 30 END_SCENE 68 8\n", start+skip+end+release+close,
                    start+end+b"AUTO 40 END_SCENE 68 8\n",
                    start+end+release.replace(b"1 0 0 1", b"2 0 0 1")+close,
                    start+end+release+close.replace(b"68 8", b"68 9")):
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                parse_trace(raw)

    def test_ski_movie_requires_landing_proxy_and_hero_handback(self):
        from campaign.compile_events import parse_trace
        start = (b"VISIT 1 Ski_60\nEDGE 1641 Ski_60 46 27 34 0 1 3\n"
                 b"EDGE 2271 Ski_60 36 20 26 0 4 13\nEDGE 2271 Ski_60 36 20 26 0 13 14\n"
                 b"EDGE 2310 Ski_60 1 0 0 0 11 10\nEDGE 2311 Ski_60 1 0 0 0 10 3\n"
                 b"EDGE 2311 Ski_60 1 0 0 1 2 3\nEDGE 2311 Ski_60 47 28 35 0 1 2\n"
                 b"EDGE 2312 Ski_60 46 27 34 0 3 4\nAUTO 2312 SCENE 46 1\n")
        end = (b"EDGE 3447 Ski_60 1 0 0 0 3 10\nEDGE 3447 Ski_60 1 0 0 1 3 14\n"
               b"EDGE 3447 Ski_60 46 27 34 0 4 2\nEDGE 3447 Ski_60 48 27 36 0 2 1\n"
               b"EDGE 3447 Ski_60 1 0 0 0 10 2\nEDGE 3447 Ski_60 1 0 0 1 14 4\n"
               b"AUTO 3447 END_SCENE 46 1\n")
        skip = b"EDGE 3000 Ski_60 46 27 34 0 4 8\n"
        for raw in (start+end, start+skip+end.replace(b"34 0 4 2", b"34 0 8 2")):
            self.assertEqual(list(parse_trace(raw)[0]["automatic"].values()),
                             [("SCENE",46,1), ("END_SCENE",46,1)])
        for bad in (start.replace(b"Ski_60", b"Ski_10"), start.replace(b"47 28 35",b"47 28 34"),
                    start.replace(b"0 13 14",b"0 9 14"), start+skip+end,
                    start+end.replace(b"34 0 4 2",b"34 0 8 2"),
                    start+end.replace(b"1 0 0 1 14 4",b"2 0 0 1 14 4"),
                    start+end.split(b"EDGE 3447 Ski_60 48")[0]+b"AUTO 3447 END_SCENE 46 1\n"):
            with self.assertRaises(ValueError):
                parse_trace(bad)

    def test_entry_records_require_matching_handoff(self):
        begin=b"EDGE 9 Entry 52 5 7 0 4 2\nENTRY 9 BEGIN 52\n"
        end=b"EDGE 197 Entry 52 5 7 0 2 3\nENTRY 197 END 52\n"
        for close in [end,end.replace(b"52 5 7 0 2 3",b"1 0 0 1 14 4")]:
            rules,report=compile_events([begin+close])
            self.assertEqual(rules,"")
            self.assertEqual(report["visits"][0]["entries"],[(9,"BEGIN",52),(197,"END",52)])
        for raw in [begin+begin,begin+end.replace(b"END 52",b"END 53"),end]:
            with self.assertRaises(ValueError):
                compile_events([raw])
        nested=begin+b"EDGE 15 Entry 77 9 10 0 6 4\nAUTO 15 SCENE 77 3\n"
        hero=end.replace(b"52 5 7 0 2 3",b"1 0 0 1 14 4")
        _,report=compile_events([nested+hero+b"AUTO 197 END_SCENE 77 3\n"])
        self.assertEqual(report["visits"][0]["automatic"],2)
        with self.assertRaises(ValueError):
            compile_events([nested+b"BOUNDARY 15 FINALE Entry 9\n"])

    def test_retirement_is_only_diagnostic(self):
        raw=TRACE+b"RETIRED 6 7 8 9 30\n"
        rules,report=compile_events([raw])
        self.assertEqual(rules,"")
        self.assertEqual(report["visits"][0]["retired"],
                         [dict(frame=6,actor=7,family=8,model=9,maximum=30)])
        for bad in [raw.replace(b"9 30",b"9 0"),raw.replace(b"RETIRED 6",b"RETIRED 4")]:
            with self.assertRaises(ValueError):
                compile_events([bad])
        with self.assertRaises(ValueError):
            compile_events([raw],require_final=True)

    def test_guardian_removal_and_controller_write_do_not_issue_rules(self):
        raw=(b"VISIT 1 Helic_30\nEDGE 12 Helic_30 13 2 12 0 4 5\n"
             b"REMOVED 90 14 11 13 6 45\nCONTROL_BIT 91 13 2 12 17\n")
        rules,report=compile_events([raw])
        self.assertEqual(rules,"")
        visit=report["visits"][0]
        self.assertEqual(visit["retired"],[])
        self.assertEqual(visit["removed"],[dict(frame=90,actor=14,family=11,model=13,hp=6,maximum=45)])
        self.assertEqual(visit["controller_bits"],[dict(frame=91,actor=13,family=2,model=12,bit=17)])
        for bad in (raw.replace(b" 6 45",b" 0 45"),raw.replace(b" 6 45",b" 46 45"),
                    raw.replace(b" 17\n",b" 18\n"),raw.replace(b" 0 4 5",b" 1 4 5"),
                    raw.replace(b" 91 ",b" 89 "),raw.replace(b"Helic_30",b"Wrong"),
                    raw.replace(b"CONTROL_BIT",b"EDGE 90 Helic_30 13 2 12 0 5 6\nCONTROL_BIT")):
            with self.assertRaises(ValueError):
                compile_events([bad])

    def test_scoped_credits_boundary(self):
        begin=b"EDGE 2 Other 55 18 42 0 6 4\nAUTO 2 SCENE 55 23\n"
        receipt=b"CREDITS 500 55 23 15\n"
        for event,group in [("DISMISS",0),("FINALE",4)]:
            end=f"BOUNDARY 500 {event} Other {group}\n".encode()
            rules,report=compile_events([begin+receipt+end])
            self.assertFalse(rules)
            self.assertEqual(report["visits"][0]["credits"],dict(tick=500,caller=15))
            for bad in [begin+end,receipt+end,begin+receipt,
                        begin+receipt.replace(b" 23 ",b" 24 ")+end,
                        begin+receipt+end.replace(b"500",b"501")]:
                with self.assertRaises(ValueError):
                    compile_events([bad])

    def test_batch_boundary_preserves_every_entry(self):
        from campaign.survey import entry_batches
        maps=["Astro_00","Astro_10","Ball"]+["Map%d"%i for i in range(66)]
        batches=list(entry_batches(maps))
        self.assertEqual(sum(batches,[]),maps)
        self.assertEqual(batches[0][:3],["Astro_00","Astro_10","Ball"])
        self.assertEqual(list(map(len,batches)),[23,23,23])
        self.assertTrue(all(0<len(b)<=23 for b in batches))

    def test_pair_requires_matching_valid_records(self):
        from campaign.survey import snapshots
        lines=[b"STATE 1 0 0 0 1 2 3 4\n",b"WORLD 2 1 2 0 0\n",
               b"STATE 3 0 0 0 0 2 3 4\n",b"WORLD 3 1 2 0 0\n",
               b"STATE 4 0 0 0 1 2 3 4\n",b"SCENE 4 0\n",b"WORLD 4 1 2 0 0\n",
               b"WORLD 4 1 2 0 0\n"]
        rows=list(snapshots(lines,{1:"First",4:"Next"}))
        self.assertEqual([x[:3] for x in rows],[("First",2,False),("First",3,False),
                                                ("Next",4,True),("Next",4,False)])
