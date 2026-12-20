"""Synthetic, in-memory records for the offline reader, never native evidence."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import razor_victory as razor


def fixture(contact=False, first=1):
    trace = """VISIT 1 Rhop_10
EDGE 1 Rhop_10 20 16 19 0 1 20
EDGE 1 Rhop_10 50 15 39 0 1 6
EDGE 1 Rhop_10 1 0 0 1 1 14
EDGE 2 Rhop_10 50 15 39 0 6 4
AUTO 2 SCENE 50 1
EDGE 4 Rhop_10 50 15 39 0 4 2
AUTO 4 END_SCENE 50 1
EDGE 4 Rhop_10 1 0 0 1 14 4
EDGE 5 Rhop_10 20 16 19 0 20 17
EDGE 6 Rhop_10 20 16 19 0 17 2
EDGE 7 Rhop_10 20 16 19 0 2 14
EDGE 8 Rhop_10 20 16 19 0 14 3
EDGE 9 Rhop_10 20 16 19 0 3 13
EDGE 10 Rhop_10 20 16 19 0 13 14
EDGE 11 Rhop_10 20 16 19 0 14 3
EDGE 12 Rhop_10 20 16 19 0 3 13
EDGE 13 Rhop_10 20 16 19 0 13 24
EDGE 15 Rhop_10 20 16 19 0 24 6
EDGE 17 Rhop_10 20 16 19 0 6 8
"""
    calls = ["Rhop_10 5 20 1 eProc_SetHitPoints -1", "Rhop_10 5 20 1 eProc_SetHitPointsMax -1",
             "Rhop_10 5 20 1 eFunc_ReseauWPLePlusProche -1", "Rhop_10 5 20 1 eProc_ChangeMyComport -1"]
    combat, impact, world = [], [], []
    hp = 10

    def hit(t, owner, amount):
        nonlocal hp
        prefix = f"Rhop_10 {t} 20 1 "
        if owner:
            calls.extend([prefix+"eCond_HitByCollider 1", prefix+"eFunc_GetColliderType -1"])
            if t < 16:
                calls.append(prefix+"eCond_Equal 0")
                phase = 2 if t == 7 else 13
                written = 6 if t == 7 else t-2
                delivered = t if t == 7 else t-1
                impact.extend([f"IMPACT Rhop_10 {delivered} 20 16 19 WRITE 100 0 1",
                               f"IMPACT Rhop_10 {t} 20 16 19 READ 100 0 1",
                               f"REBOUND {t} 20 {owner} 42 {t+100} {t+99} {written} {written} "
                               f"{delivered} {phase} {hp} {hp-amount}"])
            else:
                calls.append(prefix+"eFunc_GetColliderVector -1")
                for kind in ("WRITE", "READ", "SHELL"):
                    impact.append(f"IMPACT Rhop_10 {t} 20 16 19 {kind} 10 {owner} 1")
        if t < 16:
            calls.extend([prefix+"eProc_SubHitPoints -1", prefix+f"eCond_Greater {int(t == 13)}"])
        else:
            calls.extend([prefix+"eFunc_SubAndGetHitPoints -1", prefix+f"eCond_Lesser {int(hp == amount)}"])
        combat.append(f"COMBAT Rhop_10 {t} 20 Rhop 1 {hp} {hp-amount} {amount} {int(hp == amount)} {owner}")
        hp -= amount

    for t in range(1, 62):
        if t == 5:
            hp = 24
        if t in (7, 10, 13):
            hit(t, 2, 2)
        if t == 16:
            calls.extend(["Rhop_10 16 20 1 eProc_SetHitPoints -1", "Rhop_10 16 20 1 eProc_SetHitPointsMax -1"])
            hp = 18
        if t in range(18, 50, 4):
            trace += f"EDGE {t} Rhop_10 20 16 19 0 8 9\nEDGE {t} Rhop_10 20 16 19 1 1 2\n"
            trace += f"EDGE {t+1} Rhop_10 20 16 19 0 9 15\nEDGE {t+1} Rhop_10 20 16 19 1 2 4\n"
            if t < 46 or not contact:
                trace += f"EDGE {t+2} Rhop_10 20 16 19 0 15 10\nEDGE {t+2} Rhop_10 20 16 19 1 4 2\n"
                trace += f"EDGE {t+3} Rhop_10 20 16 19 0 10 8\nEDGE {t+3} Rhop_10 20 16 19 1 2 1\n"
        if t in range(19, 51, 4):
            hit(t, 0, 2)
        if contact and t in (48, 49):
            hit(t, 1, 1)
        if not contact and t == 51:
            trace += "EDGE 50 Rhop_10 20 16 19 0 8 9\nEDGE 50 Rhop_10 20 16 19 1 1 2\n"
            hit(t, 0, 2)
        tick = first+t-1
        token = 1 if 2 <= t < 4 else 2 if t >= 55 else 0
        entities = [f"20,Rhop,SUN_Rhop_MK1,14,{hp},{24 if t >= 5 else 0},1,2,3"]
        if t >= 53:
            entities.append("55,Gen_Cinematique,OLD_THX,14,0,0,0,1,2")
        world.append(f"LIFE {tick} 0 0\nSCENE {tick} {token}\nOWNERS {tick} 1 2 0 0\n"
                     f"STATE {tick} 0 0 0 1 0 0 0\n"
                     f"WORLD {tick} 12 12 {len(entities)} 0 {' '.join(entities)}\n")
    trace += f"""EDGE {49 if contact else 51} Rhop_10 20 16 19 0 {15 if contact else 9} 12
EDGE 53 Rhop_10 55 15 39 0 1 6
EDGE 55 Rhop_10 55 15 39 0 6 4
AUTO 55 SCENE 55 2
EDGE 57 Rhop_10 61 35 44 0 1 2
BOUNDARY {tick} EXIT end_10 0
"""
    calls.extend([f"Rhop_10 {49 if contact else 51} 20 1 eProc_ChangeMyComportAndMyReflex -1",
                  "Rhop_10 52 20 1 eProc_ActivateObject -1", "Rhop_10 53 55 1 eProc_ChangeMyComport -1",
                  "Rhop_10 55 55 1 eProc_ChangeMyComport -1", "Rhop_10 57 61 1 eProc_ChangeMyComport -1",
                  "Rhop_10 58 61 1 eMetaAction_FrozenWait -1",
                  "Rhop_10 61 61 1 eProc_ChangeMap -1"])
    return dict(trace=trace, calls=calls, combat=combat, impact=impact, world="".join(world), first=first,
                proof=f"{tick} Rhop_10 end_10 0\n", transition=f"{tick} End_10\n")


def check(trace, world, **rest):
    # These pre-C2 unit cases have a continuously active, unscaled shell.
    # Isolate the preexisting damage/ending controls with NO inactive frames.
    # The unmocked gate below must reject this old fixture as a full proof.
    with patch("qa.razor_roundtrip.verify", return_value=range(0)):
        return razor.audit(razor.encounter(trace.encode()), world=world.encode().splitlines(True), **rest)


class ClosedCharge(unittest.TestCase):
    def test_one_unread_cycle(self):
        # Relative clocks, no receipt or capture files.
        b = razor.Beam(2, 9, 8, 12, 4, 88, 80, 100, 3, 2)
        t = 1411
        queued = {100: b[:8]}
        hits = {1409: (1, 5, 3, 2, 0, 0), t: (1, 3, 2, 1, 0, 2)}
        changes = {156: [(15, 10)], 222: [(10, 8)], 1201: [(8, 9)], 1409: [(9, 15)]}
        reflex = {222: [(2, 1)], 1201: [(1, 2)], 1409: [(2, 4)]}
        self.assertTrue(razor.beam_age(b, t, queued, hits))
        razor.verify_closed_cycle(b, t, changes, reflex)
        self.assertFalse(razor.beam_age(b, t, {}, hits))
        for i in range(8):
            stamp = list(b[:8])
            stamp[i] += 1
            self.assertFalse(razor.beam_age(b, t, {100: tuple(stamp)}, hits))
        for bad in ({t: hits[t]}, {**hits, 1409: (1, 5, 3, 2, 0, 2)},
                    {**hits, 260: hits[1409]}, {1407: hits[1409], t: hits[t]}):
            self.assertFalse(razor.beam_age(b, t, queued, bad))
        for bad in ({**changes, 500: [(8, 21)]}, {**changes, 222: []},
                    {**changes, 1201: [(21, 9)]}):
            with self.assertRaises(ValueError):
                razor.verify_closed_cycle(b, t, bad, reflex)
        with self.assertRaises(ValueError):
            razor.verify_closed_cycle(b, t, changes, {**reflex, 222: []})
        with self.assertRaises(ValueError):
            razor.verify_closed_cycle(b, t, {**changes, 1201: [], 900: [(8, 9)]},
                                      {**reflex, 1201: [], 900: [(1, 2)]})


class RazorVictory(unittest.TestCase):
    def test_isolated_beam_requires_native_delivery_and_live_owner(self):
        combat = ["COMBAT Rhop_10 60 20 Rhop 1 4 3 1 0 3"]
        write = "IMPACT Rhop_10 58 20 16 19 WRITE 100 0 1"
        read = "IMPACT Rhop_10 60 20 16 19 READ 100 0 1"
        beam = "BEAM Rhop_10 60 20 3 33 42 43 7 110 50 58 4 3"
        impact = [write]*4+[read, beam]
        shots = ["SHOT Rhop_10 50 ALLOC 7 110 0 0 0 1 faisceau SUN_basic",
                 "SHOT Rhop_10 58 RELEASE 7 110 0 0 0 0 _ _"]
        living = {k: {3: 33} for k in range(50, 61)}
        scenes = dict.fromkeys(living, 0)

        def fragment(events=impact, pool=shots, losses=combat):
            return razor.damage_rows(losses, events, 60, 10, 20, pool)[1][60]

        rows = fragment()
        b = razor.beam_contact(rows)
        razor.verify_beam_life(b, 60, living, scenes)
        ops = [("eCond_HitByCollider", 1), ("eFunc_GetColliderType", -1),
               ("eFunc_GetColliderVector", -1), ("eFunc_SubAndGetHitPoints", -1),
               ("eCond_Lesser", 0)]
        hit = (1, 4, 3, 1, 0, 3)
        self.assertEqual(razor.arena_site(60, hit, rows, ops, [], living[60]), (15, 4, 100, 1))
        with self.assertRaises(ValueError):
            razor.arena_site(60, hit, rows, ops, [], {3: 34})
        with self.assertRaises(ValueError):
            razor.verify_beam_life(b, 60, {**living, 55: {3: 34}}, scenes)
        with self.assertRaises(ValueError):
            razor.verify_beam_life(b, 60, living, {**scenes, 59: 1})
        for bad in (impact[:-1], impact[1:], [write]+impact, impact+[beam], impact[:-2]+[beam],
                    impact[:-2]+[read.replace("100", "10"), beam],
                    impact[:-1]+[beam.replace(" 58 ", " 57 ")],
                    impact[:-1]+[beam.replace(" 33 42 ", " 33 0 ")]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                fragment(bad)
        for bad in (None, [], shots[:1], [shots[0].replace("SUN_basic", "other"), shots[1]],
                    [shots[0], shots[1].replace("58", "57")],
                    [shots[0], shots[0].replace("110", "111"), shots[1]]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                fragment(pool=bad)
        with self.assertRaises(ValueError):
            fragment(losses=[combat[0][:-1]+"0"])

    def test_outro_shutdown_requires_defeated_phase12_and_playing_controller(self):
        from qa.razor_intermission import Event, event_check
        phases = {(20, 0): 12, (55, 0): 4}
        off = Event("DEACTIVATE", 55, 20, 3, 110, 104, 0, 60, 1, 1, 4, 0, 891, 1501, 0)
        event_check(56, off, phases.copy())
        for bad in (off._replace(hp=1), off._replace(cursor=903), off._replace(signal=1502)):
            with self.assertRaises(ValueError):
                event_check(56, bad, phases.copy())
        for key, value in (((20, 0), 24), ((55, 0), 6)):
            with self.assertRaises(ValueError):
                event_check(56, off, {**phases, key: value})

    def test_old_flat_fixture_cannot_certify_a_native_roundtrip(self):
        f = fixture()
        visit = razor.encounter(f.pop("trace").encode())
        world = f.pop("world").encode().splitlines(True)
        with self.assertRaisesRegex(ValueError, "missing native C2 evidence"):
            razor.audit(visit, world=world, **f)

    def test_native_returns_then_reflex_or_fall_on_local_clock(self):
        for contact in (True, False):
            f = fixture(contact, first=61)
            self.assertTrue(check(**f)["victory"])
            # A non-damaging, evasive read is not a missing damage proof.
            f["impact"][:0] = ["IMPACT Rhop_10 6 20 16 19 WRITE 100 0 1",
                               "IMPACT Rhop_10 6 20 16 19 READ 100 0 1"]
            self.assertTrue(check(**f)["victory"])

    def test_owned_priority_ten_contacts_only_in_second_arena(self):
        f = fixture(True)
        for i, t in enumerate((7, 10, 13)):
            impact = f["impact"].copy()
            impact[3*i:3*i+3] = [f"IMPACT Rhop_10 {t} 20 16 19 {event} 10 2 1"
                                  for event in ("READ", "SHELL")]
            with self.subTest(tick=t), self.assertRaisesRegex(ValueError, f"unverified contact at {t}.*missing REBOUND"):
                check(**dict(f, impact=impact))
        # Phase 15, reflex 4 still requires a matching priority-10 pair.
        self.assertTrue(check(**f)["victory"])
        for event in ("READ", "SHELL"):
            impact = [line.replace(f"{event} 10 1 1", f"{event} 100 1 1") for line in f["impact"]]
            with self.subTest(event=event), self.assertRaisesRegex(ValueError, "unverified contact at 48"):
                check(**dict(f, impact=impact))

    def test_rebound_must_match_native_mailbox_combat_and_ai(self):
        f = fixture(True)
        impact = f["impact"]
        write, read, proof = impact[3:6]
        for replacement in ([write, read], [write, proof], [read, proof],
                            [write, proof, read], [write, read, proof, proof],
                            [write, write, read, proof], [write, read, read, proof],
                            [write, read, proof, read], [write, read, proof, read.replace("READ", "SHELL")],
                            [write, read, proof+" 1"], [write, read, proof[:-3]],
                            [write, read, proof+"\r"], [write, read, proof.replace(" 42 ", " +42 ")]):
            with self.subTest(rows=replacement), self.assertRaises(ValueError):
                check(**dict(f, impact=impact[:3]+replacement+impact[6:]))
        for key, old, new in (("impact", "WRITE 100 0 1", "WRITE 100 0 0"),
                              ("impact", "READ 100 0 1", "READ 100 0 0"),
                              ("impact", "READ 100 0 1", "READ 100 2 1"),
                              ("impact", "READ 100 0 1", "READ 10 2 1"),
                              ("impact", "9 20 16 19 WRITE", "10 20 16 19 WRITE"),
                              ("calls", "eCond_Equal 0", "eCond_Equal 1"),
                              ("calls", "eFunc_GetColliderType", "eFunc_GetColliderVector"),
                              ("combat", "22 20 2 0 2", "22 20 2 0 1"),
                              ("combat", "22 20 2 0 2", "22 20 2 0 0")):
            with self.subTest(new=new), self.assertRaises(ValueError):
                check(**dict(f, **{key: [row.replace(old, new) for row in f[key]]}))

    def test_rebound_fields_and_shared_allocation_namespace(self):
        f = fixture()
        # Second read: 10 20 2 42 110 109 8 8 9 13 22 20. First used 107 and 106.
        for index, values in ((1, [9, 11, 71]), (2, [19]), (3, [0, 1, 5]),
                              (4, [0, -1, 2**64]), (5, [0, 107, 106, 109, 2**64]),
                              (6, [0, 106, 107, 110]), (7, [0, 6, 9]),
                              (8, [7, 9]), (9, [8, 11]), (10, [2, 14, 15, 19]),
                              (11, [24]), (12, [19])):
            for value in values:
                impact = f["impact"].copy()
                row = impact[5].split()
                row[index] = str(value)
                impact[5] = " ".join(row)
                with self.subTest(row=impact[5]), self.assertRaises(ValueError):
                    check(**dict(f, impact=impact))

    def test_recorded_allocations_must_survive_to_their_own_delivery(self):
        f = fixture()
        shots = ["SHOT Menu 100 ALLOC 0 1 0 0 0 0 popolopoi_menu ARG_CurseurMenu"]
        for t in (7, 10, 13):
            written = max(t-2, 6)
            delivered = max(t-1, 7)
            shots.extend([f"SHOT Rhop_10 {written} ALLOC 9 {t+99} 0 0 0 0 Bombe Alw_Bombe_Model",
                          f"SHOT Rhop_10 {written} ALLOC 8 {t+100} 0 2 42 1 projectiles Alw_Projectile_",
                          f"SHOT Rhop_10 {written} RELEASE 8 {t+100} 0 2 42 1 _ _",
                          f"SHOT Rhop_10 {delivered} RELEASE 9 {t+99} 0 0 0 0 _ _"])
        self.assertTrue(check(**f, shots=shots)["victory"])
        for old, new in (("9 109 0 0 0 0 Bombe", "9 109 0 0 0 0 Flash"),
                         ("8 110 0 2 42", "8 110 1 2 42"),
                         ("8 110 0 2 42", "8 110 0 1 42"),
                         ("8 110 0 2 42", "8 110 0 2 41"),
                         ("9 RELEASE 9 109", "8 RELEASE 9 109"),
                         ("ALLOC 8 110", "ALLOC 9 110"),
                         ("ALLOC 8 110", "ALLOC 8 111")):
            with self.subTest(new=new), self.assertRaises(ValueError):
                check(**f, shots=[row.replace(old, new) for row in shots])

    def test_terminal_branches_and_distinct_clocks(self):
        for contact, branch, first in ((True, 15, 1), (False, 9, 61)):
            report = check(**fixture(contact, first))
            self.assertTrue(report["victory"])
            self.assertEqual(report["terminal"]["branch"], branch)
            self.assertEqual((report["playback"], report["departure"], report["exit_tick"]), (55, 61, first+60))
            self.assertFalse(report["campaign_completion"])

    def test_trace_alone_wipe_test_exit_and_pursuit_lock_fail(self):
        f = fixture()
        for old, new in (("BOUNDARY 61 EXIT end_10 0\n", ""), (" EXIT ", " TEST_EXIT "),
                         ("EXIT end_10", "WIPE Rhop_10"), ("EXIT end_10", "EXIT Staff_10"),
                         ("EDGE 7 ", "APPLIED 6 BOSS 9001 8\nEDGE 7 "),
                         ("EDGE 7 ", "VISIT 7 Rhop_10\nEDGE 7 ")):
            with self.subTest(new=new), self.assertRaises(ValueError):
                check(**dict(f, trace=f["trace"].replace(old, new)))

    def test_combat_cannot_be_inferred_from_pool_or_script(self):
        f = fixture(True)
        for key in ("combat", "impact", "calls"):
            for i, line in enumerate(f[key]):
                with self.subTest(line=line), self.assertRaises(ValueError):
                    check(**dict(f, **{key: f[key][:i]+f[key][i+1:]}))
        for key, old, new in (("combat", "19 20 Rhop 1", "19 20 Rhop 2"),
                              ("combat", "18 16 2 0 0", "18 16 2 0 1"),
                              ("impact", "SHELL 10 1 1", "SHELL 10 2 1"),
                              ("calls", "eCond_Lesser 1", "eCond_Lesser 0"),
                              ("calls", "eCond_Greater 1", "eCond_Greater 0")):
            with self.subTest(new=new), self.assertRaises(ValueError):
                check(**dict(f, **{key: [row.replace(old, new) for row in f[key]]}))

    def test_controller_initialization_is_not_playback(self):
        f = fixture()
        for key, old, new in (("trace", "55 15 39 0 1 6", "55 15 39 0 1 3"),
                              ("trace", "EDGE 57", "EDGE 56 Rhop_10 55 15 39 0 4 8\nEDGE 57"),
                              ("world", "SCENE 60 2", "SCENE 60 3"),
                              ("world", "SCENE 61 2", "SCENE 61 0"),
                              ("trace", "AUTO 55 SCENE 55 2\n", ""),
                              ("trace", "61 35 44", "62 35 44"),
                              ("world", "SCENE 56 2", "SCENE 56 0"),
                              ("world", "OWNERS 7 1 2", "OWNERS 7 1 0"),
                              ("world", "LIFE 61 0 0", "LIFE 61 3 0"),
                              ("world", "55,Gen_Cinematique", "50,Gen_Cinematique"),
                              ("world", "WORLD 20 12 12 1 0", "WORLD 20 12 12 1 1"),
                              ("world", "WORLD 60 12 12 2 0 20,Rhop,SUN_Rhop_MK1,14,0,",
                               "WORLD 60 12 12 2 0 20,Rhop,SUN_Rhop_MK1,14,1,")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                check(**dict(f, **{key: f[key].replace(old, new)}))

    def test_no_spliced_or_stale_departure(self):
        f = fixture()
        for change in (dict(proof=""), dict(proof="61 Rhop_10 End_10 1"),
                       dict(transition="60 End_10"), dict(transition="61 Staff_10"),
                       dict(world=f["world"]+"SCENE 62 0\n"), dict(world=f["world"][:-1]),
                       dict(calls=["Rhop_10 1 61 1 eProc_ChangeMap -1"]+f["calls"]),
                       dict(calls=f["calls"][:-1]+["Rhop_10 61 55 1 eProc_ChangeMap -1"])):
            with self.subTest(key=next(iter(change))), self.assertRaises(ValueError):
                check(**dict(f, **change))

    def test_incomplete_installed_survey_fails_cli_when_available(self):
        path = Path(__file__).resolve().parents[1] / "buildlogs/evidence/survey-9e6wlqfp"
        if not path.is_dir():
            self.skipTest("local incomplete survey not present")
        output = StringIO()
        with redirect_stdout(output):
            self.assertEqual(razor.main([str(path)]), 1)
        self.assertFalse(json.loads(output.getvalue())["victory"])


if __name__ == "__main__":
    unittest.main()
