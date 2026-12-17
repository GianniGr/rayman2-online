"""Synthetic progression records, including a scaled pool and a stopped party."""
import unittest

from campaign.guardian_progress import audit
from qa.test_boss_evidence import TRACE, CALLS


EDGES = (b"EDGE 6 Helic_30 14 11 13 0 2 5\n"
         b"EDGE 7 Helic_30 13 2 12 0 4 5\n"
         b"EDGE 7 Helic_30 14 11 13 0 5 3\n"
         b"EDGE 8 Helic_30 14 11 13 0 3 2\n"
         b"EDGE 9 Helic_30 14 11 13 0 2 5\n")
OPEN = TRACE + EDGES
LOCK = TRACE + b"APPLIED 4 BOSS 77 17\n" + EDGES
END = b"EDGE 10 Helic_30 19 8 9 0 1 4\nAPPLIED 10 END_BOSS 77 17\n"
RELEASE = b"RELEASE 11 77 17 1 0\n"
EXIT = b"BOUNDARY 80 EXIT Next 0\n"
WIPE = b"BOUNDARY 80 WIPE Helic_30 0\n"
RULES = "Helic_30 14 11 13 0 1 2 BOSS 77\nHelic_30 19 8 9 0 1 4 END_BOSS 77\n"
COMBAT = ["COMBAT Helic_30 6 14 garde_tfeu 1 45 32 13 0 2",
          "COMBAT Helic_30 9 14 garde_tfeu 1 32 19 13 0 2"]
LIFE = ["DEATH 5 2", "LIFE 23 0 0 1 1 2"]


def hit(t, n):
    return [f"Helic_30 {t} 14 1 {node}" for node in (
        "SELF_CUSTOM_MASK 268435456", "eCond_IsCustomBitSet 1", "eFunc_GetHitPoints -1",
        "eProc_SubHitPoints -1", f"INTEGER_EQ_LEFT {n}", "INTEGER_EQ_RIGHT 3",
        f"eCond_Equal {int(n==3)}", "eProc_ChangeMyComport -1")]


AI = CALLS.splitlines()[:-1] + hit(6, 1) + hit(9, 2)
REQUEST = ["Helic_30 80 13 1 eProc_ChangeMap -1"]
THIRD = b"EDGE 10 Helic_30 14 11 13 0 5 2\nEDGE 11 Helic_30 14 11 13 0 2 7\n"
STOP = b"CONTROL_BIT 37 13 2 12 17\n"
THREE = COMBAT + ["COMBAT Helic_30 11 14 garde_tfeu 1 19 6 13 0 2"]
FADE = AI + hit(11,3) + [f"Helic_30 {t} 14 3 eProc_SetTransparency -1" for t in range(11,36)]
FADE += ["Helic_30 35 14 4 eProc_KillPerso -1", "Helic_30 35 14 4 eProc_SetBooleanInArray -1",
         "Helic_30 35 14 4 eProc_KillPerso -1"]
NATIVE = TRACE.replace(b"EDGE 2 Helic_30 30", b"EDGE 1 Helic_30 30 16 20 0 6 4\nEDGE 2 Helic_30 30")
BEGIN = NATIVE + b"GUARDIAN 4 BEGIN 1159 17\n"
DEACTIVATED = BEGIN + EDGES + THIRD + b"GUARDIAN 35 DEACTIVATED 1159 17\n"
TERMINAL = DEACTIVATED + STOP + b"GUARDIAN 37 END 1159 17\n"
RELEASED = TERMINAL + b"RELEASE 38 1159 17 1 0\n"


def recording(*, stopped=False, dead_until=0, retired=False, third=False, count=80):
    rows = []
    for t in range(1, count + 1):
        cap = 0 if t < 3 else 30 if t < 5 else 45
        hp = cap if t < 6 else 32 if t < 9 else 19
        if retired and t >= 12:
            hp = 0
        if third and t >= 11:
            hp = 6
        entity = f"14,garde_tfeu,STN_fayagwod,46,{hp},{cap},1,2,3"
        objects = "0 0" if third and t >= 13 else "1 0 " + entity
        dead = 2 if 6 <= t < dead_until or stopped and t >= 15 else 0
        p1, p2 = (0 if stopped and t >= 12 else 10), (0 if dead else 10)
        rows.extend([f"LIFE {t} {dead} 0", f"SCENE {t} {int(t==1)}", f"EGATE {t} 0",
                     f"OWNERS {t} 1 2 0 0", f"STATE {t} 0 0 0 1 0 0 0",
                     f"WORLD {t} {p1} {p2} {objects}"])
    return ("\n".join(rows) + "\n").encode()


def check(trace=OPEN, calls=AI, world=None, combat=COMBAT, seat=None, rules=RULES):
    return audit(trace, calls, world or recording(), combat, LIFE, rules, seat)


def fade_world(dead_until=0, key_tick=None):
    rows = []
    for row in recording(third=True,dead_until=dead_until).splitlines(keepends=True):
        fields = row.split()
        tick = int(fields[1])
        if fields[0] == b"WORLD":
            if key_tick is not None:
                words = [b"0"]*45
                words[36] = b"64" if tick >= key_tick else b"0"
                rows.append(b"CELLS %d "%tick + b" ".join(words) + b"\n")
            if tick >= 13:
                flags = 46 if tick < 35 else 43
                row = b" ".join(fields[:4])+b" 1 0 14,garde_tfeu,STN_fayagwod,%d,6,45,1,2,3\n"%flags
        rows.append(row)
    return b"".join(rows)


def native(trace=RELEASED, world=None, calls=FADE, combat=THREE, seat=None,
           life=("DEATH 5 2", "LIFE 40 0 0 1 1 2")):
    if world is None:
        world = fade_world(dead_until=40,key_tick=35)
    return audit(trace,calls,world,combat,life,"",seat)


class GuardianProgress(unittest.TestCase):
    def test_native_terminal_release_and_return_are_separate(self):
        for trace, terminal in [(BEGIN+EDGES,None),(DEACTIVATED,None),(TERMINAL,37)]:
            report = native(trace)
            self.assertEqual(report["terminal"],terminal)
            self.assertIsNone(report["release"])
            self.assertFalse(report["verified_spectator_return"])
        report = native(seat=2)
        self.assertEqual((report["activation"],report["group"],report["token"]),(4,1159,17))
        self.assertEqual((report["terminal"],report["release"]["frame"]),(37,38))
        self.assertEqual(report["outcome"],"released_in_visit")
        self.assertEqual(report["phases"],[])
        self.assertTrue(report["verified_spectator_return"])
        self.assertEqual(report["spectator"]["placement"],40)
        self.assertFalse(report["aftermath"]["scripted_exit"])
        self.assertFalse(native(RELEASED+WIPE,seat=2)["verified_spectator_return"])
        self.assertFalse(native(RELEASED+b"BOUNDARY 60 EXIT Next 0\n",seat=2)["verified_spectator_return"])
        self.assertFalse(native(RELEASED+b"BOUNDARY 80 TEST_EXIT Next 0\n",seat=2)["verified_spectator_return"])

    def test_native_receipts_require_independent_world_key_hp_and_script(self):
        world = fade_world(key_tick=35)
        for bad in [fade_world(),fade_world(key_tick=1),fade_world(key_tick=34),fade_world(key_tick=36),
                    world.replace(b"CELLS 35 ",b"CELLS 34 "),
                    world.replace(b"CELLS 36 0 ",b"CELLS 36 -1 "),
                    world.replace(b"43,6,45",b"46,6,45",1),
                    world.replace(b"43,6,45",b"43,0,45",1),
                    world.replace(b"46,19,45",b"46,20,45",1),
                    world.replace(b"46,6,45",b"43,6,45",1)]:
            with self.assertRaises(ValueError):
                native(world=bad)
        for calls,combat in [(FADE[:-1],THREE),(FADE,THREE[:-1]),(FADE,THREE+THREE[:1]),
                             ([r.replace("INTEGER_EQ_LEFT 2","INTEGER_EQ_LEFT 1") for r in FADE],THREE)]:
            with self.assertRaises(ValueError):
                native(calls=calls,combat=combat)
        with self.assertRaises(ValueError):
            native(RELEASED.replace(b"RELEASE 38",b"RELEASE 81"))

    def test_native_fighter_and_placement_provenance(self):
        world = fade_world(dead_until=40,key_tick=35)
        for old,new in [(b"OWNERS 38 1",b"OWNERS 38 3"),(b"OWNERS 15 1",b"OWNERS 15 3"),
                        (b"EGATE 38 0",b"EGATE 38 1"),(b"WORLD 38 10",b"WORLD 38 0")]:
            with self.assertRaisesRegex(ValueError,"original fighter"):
                native(world=world.replace(old,new))
        for life in [[],["DEATH 5 2"],["LIFE 40 0 0 1 1 2"],
                     ["DEATH 5 2","LIFE 40 0 0 1 0 2"],["DEATH 5 2","LIFE 41 0 0 1 1 2"]]:
            with self.assertRaises(ValueError):
                native(seat=2,life=life)
        with self.assertRaisesRegex(ValueError,"early spectator"):
            native(seat=2,world=fade_world(dead_until=38,key_tick=35))
        late = world
        for t in range(1,6):
            late = late.replace(f"OWNERS {t} 1 2".encode(),f"OWNERS {t} 1 0".encode())
            late = late.replace(f"WORLD {t} 10 10".encode(),f"WORLD {t} 10 -1".encode())
        report = native(seat=2,world=late,life=["LIFE 40 0 0 1 1 2"])
        self.assertEqual(report["spectator"]["cause"],"late_join")
        self.assertTrue(report["verified_spectator_return"])

    def test_native_rescale_and_saturated_third_drop_still_need_actual_shutdown(self):
        rows = []
        for row in fade_world(key_tick=35).splitlines(keepends=True):
            kind, tick, *_ = row.split()
            if int(tick) >= 10:
                if kind == b"OWNERS":
                    row = row.replace(b" 1 2 0 0", b" 1 0 0 0")
                if kind == b"WORLD":
                    row = row.replace(b" 10 10 1 0 ",b" 10 -1 1 0 ")
                    row = row.replace(b",19,45,",b",13,30,").replace(b",6,45,",b",0,30,")
            rows.append(row)
        world = b"".join(rows)
        combat = COMBAT + ["COMBAT Helic_30 11 14 garde_tfeu 1 13 0 13 1 1"]
        report = native(world=world,combat=combat)
        self.assertEqual(report["confirmed_hits"][-1]["after"],0)
        self.assertEqual(report["terminal"],37)
        self.assertIsNone(native(DEACTIVATED,world,combat=combat)["terminal"])
        with self.assertRaises(ValueError):
            native(world=world,combat=THREE)

    def test_same_script_without_guardian_receipts_has_no_native_release(self):
        for tag,group in [(b"",None),(b"APPLIED 4 BOSS 9001 17\n",9001)]:
            report = native(NATIVE+tag+EDGES+THIRD+STOP)
            self.assertTrue(report["aftermath"]["script_finished"])
            self.assertEqual(report["group"],group)
            self.assertIsNone(report["terminal"])
            self.assertIsNone(report["release"])
            self.assertFalse(report["guardian"])

    def test_native_fade_and_lower_cinematic_are_different_steps(self):
        prefix = OPEN + THIRD + STOP
        calls, combat, world = FADE, THREE, fade_world()
        data = world.splitlines(keepends=True)
        report = check(prefix,calls,world,combat)["aftermath"]
        self.assertEqual(report["deactivated"],35)
        self.assertTrue(report["script_finished"])
        self.assertIsNone(report["playback"])
        self.assertFalse(report["scripted_exit"])
        for incorrect in (calls[:-1],calls[:-2]+calls[-1:],calls[:-4]+calls[-3:]):
            self.assertFalse(check(prefix,incorrect,world,combat)["aftermath"]["script_finished"])
        trace = (prefix + b"EDGE 41 Helic_30 25 16 20 0 1 6\nEDGE 42 Helic_30 27 18 22 0 1 2\n"
                 b"EDGE 43 Helic_30 25 16 20 0 6 4\nEDGE 43 Helic_30 1 0 0 1 4 14\n"
                 b"AUTO 43 SCENE 25 99\nBOUNDARY 80 EXIT poloc_30 0\n")
        request = ["Helic_30 80 27 1 eProc_ChangeMap -1"]
        for i,row in enumerate(data):
            if row.startswith(b"SCENE ") and int(row.split()[1])>=43:
                data[i] = row[:-2]+b"99\n"
        world = b"".join(data)
        self.assertTrue(check(trace,calls+request,world,combat)["aftermath"]["scripted_exit"])
        for bad in (trace.replace(b"poloc_30",b"Mapmonde"), trace.replace(b"EXIT",b"TEST_EXIT"),
                    trace.replace(b"27 18 22",b"31 18 22")):
            self.assertFalse(check(bad,calls+request,world,combat)["aftermath"]["scripted_exit"])
        for bad in (trace.replace(b"EDGE 43 Helic_30 25",b"EDGE 42 Helic_30 25"),
                    trace.replace(b"25 16 20 0 1 6",b"30 16 20 0 1 6"),
                    trace.replace(b"CONTROL_BIT 37 13 2 12 17\n",b"")):
            with self.assertRaisesRegex(ValueError,"invalid playback"):
                check(bad,calls+request,world,combat)

    def test_scaled_double_hit_then_stopped_party(self):
        report = check(world=recording(stopped=True), seat=2)
        self.assertEqual(report["repeated_damage_pairs"], [(6, 9)])
        self.assertEqual(report["confirmed_hits"][1]["comparisons"], [(2, 3, False)])
        self.assertEqual(report["outcome"], "stopped_party")
        self.assertEqual(report["final"]["no_healthy_stationary_frames"], 66)
        self.assertEqual(report["final"]["dead"], 2)
        self.assertIsNone(report["boundary"])
        self.assertIsNone(report["release"])
        self.assertFalse(report["verified_spectator_return"])
        self.assertEqual(check(OPEN + WIPE, world=recording(stopped=True))["outcome"], "wipe")

    def test_stationary_short_or_living_party_is_inconclusive(self):
        self.assertEqual(check()["outcome"], "bounded")
        self.assertEqual(check(world=recording(stopped=True, count=73))["outcome"], "bounded")
        moved = recording(stopped=True).replace(b"STATE 75 0", b"STATE 75 1")
        self.assertEqual(check(world=moved)["outcome"], "bounded")

    def test_repeated_damage_requires_native_and_continuous_same_life(self):
        for combat in [[], COMBAT[:1], COMBAT + COMBAT[1:],
                       [COMBAT[0], COMBAT[1].replace("1 32", "2 32")]]:
            result = check(combat=combat)
            self.assertEqual(len(result["reactions"]), 2)
            self.assertFalse(result["repeated_damage_pairs"])
        calls = [row.replace("268435456", "1") for row in AI]
        self.assertFalse(check(calls=calls)["confirmed_hits"])
        reset = recording().replace(b"WORLD 7 10 10 1 0 14,garde_tfeu,STN_fayagwod,46,32",
                                    b"WORLD 7 10 10 1 0 14,garde_tfeu,STN_fayagwod,46,45")
        report = check(world=reset)
        self.assertEqual(len(report["confirmed_hits"]), 2)
        self.assertFalse(report["repeated_damage_pairs"])

    def test_hypothetical_third_comparison_and_positive_removal_are_review_only(self):
        trace = (OPEN + b"EDGE 10 Helic_30 14 11 13 0 5 2\nEDGE 11 Helic_30 14 11 13 0 2 7\n"
                 b"REMOVED 13 14 11 13 6 45\nCONTROL_BIT 14 13 2 12 17\n" + EXIT)
        world = recording(third=True)
        combat = COMBAT + ["COMBAT Helic_30 11 14 garde_tfeu 1 19 6 13 0 2"]
        # A distinct fixed actor may own the exit after the controller stops.
        calls = AI + hit(11, 3) + ["Helic_30 80 21 1 eProc_ChangeMap -1"]
        report = check(trace, calls, world, combat)
        self.assertTrue(report["review_positive_removal_and_exit"])
        self.assertFalse(report["review_retirement_and_exit"])
        self.assertFalse(report["verified_spectator_return"])
        self.assertIsNone(report["terminal"])
        self.assertEqual(report["repeated_damage_pairs"], [(6, 9), (9, 11)])
        for bad in (trace.replace(b" 6 45", b" 7 45"), trace.replace(b"EXIT", b"TEST_EXIT"),
                    trace.replace(b"CONTROL_BIT 14 13 2 12 17\n", b"")):
            self.assertFalse(check(bad, calls, world, combat)["review_positive_removal_and_exit"])
        self.assertFalse(check(trace, AI + hit(11, 3), world, combat)["review_positive_removal_and_exit"])

    def test_natural_exit_retirement_and_controller_bit_never_imply_return(self):
        ended = OPEN + b"CONTROL_BIT 11 13 2 12 17\nRETIRED 12 14 11 13 45\n"
        world = recording(retired=True)
        result = check(ended + EXIT, AI + REQUEST, world)
        self.assertEqual(result["outcome"], "natural_exit")
        self.assertTrue(result["review_retirement_and_exit"])
        self.assertIsNone(result["terminal"])
        self.assertFalse(result["verified_spectator_return"])
        self.assertFalse(check(ended + EXIT, AI, world)["review_retirement_and_exit"])
        forced = check(ended + EXIT.replace(b"EXIT", b"TEST_EXIT"), AI + REQUEST, world)
        self.assertEqual(forced["outcome"], "forced_exit")
        self.assertFalse(forced["review_retirement_and_exit"])

    def test_reviewed_release_needs_supported_return(self):
        completed = LOCK + END + RELEASE
        world = recording(dead_until=23)
        report = check(completed, world=world, seat=2)
        self.assertEqual(report["outcome"], "released_in_visit")
        self.assertEqual(report["spectator"]["placement"], 23)
        self.assertTrue(report["verified_spectator_return"])
        self.assertFalse(check(completed + WIPE, world=world, seat=2)["verified_spectator_return"])
        self.assertFalse(check(completed + EXIT.replace(b"EXIT", b"TEST_EXIT"),
                               world=world, seat=2)["verified_spectator_return"])
        with self.assertRaisesRegex(ValueError, "original fighter"):
            check(completed, world=world.replace(b"OWNERS 11 1", b"OWNERS 11 3"))
        with self.assertRaisesRegex(ValueError, "unreviewed"):
            check(completed, world=world, rules="")
        with self.assertRaisesRegex(ValueError, "early spectator"):
            check(LOCK + END, world=world, seat=2)

    def test_diagnostic_lock_and_same_tick_exit_keep_no_return_credit(self):
        diagnostic = LOCK.replace(b"BOSS 77", b"BOSS 9001")
        result = check(diagnostic, world=recording(dead_until=100), seat=2)
        self.assertEqual(result["group"], 9001)
        self.assertFalse(result["verified_spectator_return"])
        outgoing = LOCK + END + RELEASE + b"BOUNDARY 11 EXIT Next 0\n"
        result = check(outgoing, world=recording(dead_until=23), seat=2)
        self.assertEqual(result["final"]["last"], 11)
        self.assertEqual(result["outcome"], "natural_exit")
        self.assertFalse(result["verified_spectator_return"])

    def test_reject_ambiguous_or_incomplete_capture(self):
        for bad in [OPEN + TRACE, OPEN.replace(b"VISIT 1", b"VISIT 4"),
                    OPEN + b"RETIRED 90 14 11 13 45\n", OPEN + b"BOUNDARY 81 EXIT Next 0\n"]:
            with self.assertRaises(ValueError):
                check(bad)
        for left, right in [(b"OWNERS 15 1 2", b"OWNERS 15 1 1"),
                            (b"SCENE 10 0", b"SCENE 10 1"), (b"WORLD 50", b"WORLD 51"),
                            (b"STN_fayagwod", b"STN_other")]:
            with self.assertRaises(ValueError):
                check(world=recording().replace(left, right))
