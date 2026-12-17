"""Synthetic rules in these fixtures are never installed in a game tree."""
import unittest

from campaign.spectator_evidence import audit


START = b"VISIT 1 Helic_30\nEDGE 2 Helic_30 14 11 13 0 1 2\nAPPLIED 2 BOSS 77 17\n"
PHASE = b"EDGE 5 Helic_30 14 11 13 0 2 5\nPHASE 77 17 5\nAPPLIED 5 PHASE 77 17\n"
END = b"EDGE 7 Helic_30 19 8 9 0 1 4\nAPPLIED 7 END_BOSS 77 17\n"
RELEASE = b"RELEASE 8 77 17 1 1\n"
TRACE = START + PHASE + END + RELEASE
RULES = """Helic_30 14 11 13 0 1 2 BOSS 77
Helic_30 14 11 13 0 2 5 PHASE 77
Helic_30 19 8 9 0 1 4 END_BOSS 77
"""
LIFE = ["DEATH 2 2", "LIFE 9 0 0 1 1 2"]


def recording(*, late=False, release=9, count=40):
    data = []
    for t in range(1, count+1):
        dead = 2 if 3 <= t < release else 0
        owner = 0 if late and t < 3 else 2
        hp = 0 if dead else 10 if owner else -1
        data.extend([f"LIFE {t} {dead} 0", f"SCENE {t} 0", f"EGATE {t} 0",
                     f"OWNERS {t} 1 {owner} 0 0", f"STATE {t} 0 0 0 1 0 0 0",
                     f"WORLD {t} 12 {hp} 0 0"])
    return data


def check(trace=TRACE, life=LIFE, world=None, rules=RULES):
    return audit(trace, life, recording() if world is None else world, 2, rules)


class BossEvidence(unittest.TestCase):
    def test_return_requires_same_encounter_and_placement(self):
        for late in (False, True):
            result = check(world=recording(late=late), life=LIFE[1:] if late else LIFE)
            self.assertTrue(result["verified_release"])
            self.assertEqual(result["cause"], "late_join" if late else "death")
            self.assertEqual(result["phases"], [5])
            self.assertEqual((result["terminal"], result["release_tick"], result["placement"]),
                             (7, 8, 9))

    def test_terminal_requires_native_release_and_original_survivor(self):
        for bad in (b"", RELEASE.replace(b"17 1 1", b"17 2 1"),
                    RELEASE.replace(b"8 77", b"9 77"), RELEASE * 2):
            with self.assertRaises(ValueError):
                check(START + PHASE + END + bad)
        for old, new in (("SCENE 8 0", "SCENE 8 9"), ("OWNERS 8 1", "OWNERS 8 3"),
                         ("EGATE 8 0", "EGATE 8 1"), ("WORLD 8 12", "WORLD 8 0")):
            with self.assertRaisesRegex(ValueError, "original fighter"):
                check(world=[r.replace(old, new) for r in recording()])

    def test_late_join_between_terminal_and_release(self):
        world = [row for row in recording(late=True)]
        for t in range(3, 8):
            world = [row.replace(f"OWNERS {t} 1 2", f"OWNERS {t} 1 0")
                     .replace(f"WORLD {t} 12 0", f"WORLD {t} 12 -1")
                     .replace(f"LIFE {t} 2", f"LIFE {t} 0") for row in world]
        result = check(world=world, life=LIFE[1:])
        self.assertEqual(result["spectator_from"], 8)
        self.assertTrue(result["verified_release"])

    def test_reject_foreign_or_unreviewed_edges(self):
        for trace in [TRACE.replace(b"END_BOSS 77 17", b"END_BOSS 77 18"),
                      TRACE.replace(b"77 17", b"9001 17"),
                      TRACE.replace(b"PHASE 77 17", b"PHASE 77 18"),
                      TRACE.replace(b"19 8 9", b"18 8 9"),
                      TRACE.replace(b"14 11 13", b"13 11 13")]:
            with self.assertRaises(ValueError):
                check(trace)
        with self.assertRaises(ValueError):
            check(rules="")

    def test_missing_support_ownership_or_death(self):
        for life in [LIFE[1:], LIFE[:1], LIFE + LIFE[1:], [LIFE[0], "LIFE 9 0 0 1 0 2"],
                     [LIFE[0], "LIFE 9 0 0 2 2 2"], [LIFE[0], "LIFE 10 0 0 1 1 2"]]:
            with self.assertRaises(ValueError):
                check(life=life)
        for before, after in [("OWNERS 7 1 2", "OWNERS 7 1 3"), ("SCENE 9 0", "SCENE 9 6"),
                              ("WORLD 4 12 0", "WORLD 4 12 10"), ("WORLD 9 12 10", "WORLD 9 12 0"),
                              ("STATE 5", "STATE 6"), ("EGATE 9 0", "EGATE 9 1")]:
            with self.assertRaises(ValueError):
                check(world=[row.replace(before, after) for row in recording()])

    def test_wipe_and_interrupted_clock_cannot_supply_release(self):
        result = check(TRACE + b"BOUNDARY 40 WIPE Helic_30 0\n")
        self.assertTrue(result["wiped"])
        self.assertFalse(result["verified_release"])
        self.assertFalse(check(world=recording(count=37))["verified_release"])
        self.assertFalse(check(world=[r.replace("EGATE 4 0", "EGATE 4 1")
                                      for r in recording()])["verified_release"])

    def test_phase_and_actor_retirement_never_release(self):
        for suffix in (b"", b"RETIRED 6 14 11 13 45\n", b"REMOVED 6 14 11 13 4 45\n"):
            partial = START + PHASE + suffix
            self.assertFalse(check(partial, world=recording(release=99))["verified_release"])
            with self.assertRaisesRegex(ValueError, "early spectator release"):
                check(partial)
        with self.assertRaisesRegex(ValueError, "early spectator release"):
            check(world=recording(release=5))
