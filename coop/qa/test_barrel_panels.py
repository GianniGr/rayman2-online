"""Replay a synthetic four-seat host, without a game install or stored captures."""
from pathlib import Path
import tempfile
import unittest

from world.barrel_panels import award_timeline, verify, verify_panels


def fixture(instrumented=False):
    # One fresh throw into panel 23. The two logs intentionally number the same
    # allocation differently. Slot 7 is the common key while that object lives.
    trace = """VISIT 1 Bast_22
EDGE 1 Bast_22 23 14 18 0 1 2
EDGE 4 Bast_22 21 16 20 0 6 4
EDGE 4 Bast_22 21 16 20 1 6 2
EDGE 40 Bast_22 21 16 20 0 4 2
EDGE 40 Bast_22 21 16 20 1 2 1
EDGE 48 Bast_22 65544 10 10 0 1 4
EDGE 57 Bast_22 23 14 18 0 2 3
"""
    ai = ["Bast_22 2 21 1 eCond_CollidePersoZDENoWithPersoZDENo 1"]
    if instrumented:
        ai.append("Bast_22 2 21 0 BARREL_TOUCH 2")
    for t in range(4, 39):
        ai.append(f"Bast_22 {t} 21 1 eProc_SetPersoAtModulePosition -1")
        if instrumented:
            ai.append(f"Bast_22 {t} 21 0 BARREL_COPY 2")
    ai.extend("""Bast_22 39 21 1 eCond_HitByCollider 1
Bast_22 39 21 1 eFunc_GetColliderVector -1
Bast_22 39 21 1 eProc_ImposeSpeed -1
Bast_22 46 21 1 eCond_CollideWithNothing 1
Bast_22 47 21 1 eCond_CollideWithNothing 0
Bast_22 47 21 1 eFunc_GenerateObject -1
Bast_22 47 21 1 eCond_Alw_IsMine 1
Bast_22 47 21 1 eProc_DesactivateObject -1""".splitlines())
    world, moves, pool, visit = [], [], [], []
    for t in range(1, 58):
        visit.append(f"LEVEL {t} {t} Bast_22")
        key = 32 if t == 14 else 0
        x = 183.259 + max(0, min(7, t - 39)) * 3 / 7
        z = -30.1191 if t == 47 else -45.1191
        carrier = 0 if t < 4 else 32 if t < 39 else 128
        barrel = f"21,tonneau_boum,BNT_TonneauFuse,{8 if t == 47 else 14},0,0,{x:.4f},5.00989,{z},{carrier}"
        panel = "23,sparadrap_metal,STN_sparadrap_m,14,0,0,186.259,5.00989,-45.1191"
        hero = "183.259 5 -47"
        world.extend((f"STATE {t} 0 0 0 1 {hero}", f"EXTRA {t} 12 0 0 0 12 30 0 0 0 12 30",
                      f"KEYS {t} 0 {key} 0 0", f"OWNERS {t} 1 2 3 4", f"LIFE {t} 0 0 0 0 0",
                      f"WORLD {t} 12 12 2 0 {barrel} {panel}"))
        moves.append(f"MOVE1 {t} 2 2 Bast_22 {key} 29439 {key} 767 1 7 {hero}")
        if t == 47:
            pool.extend(("SPAWN 2 1 7 Flash Alw_Explosion_m", "PLACE 2 1 0 186.259 5.00989 -45.1191"))
        pool.append(f"FRAME 2 {t}")
    files = {"host.trace.ai": ai, "host.interaction.log": visit, "host.pool.log": pool,
             "session.world.log": world, "host.movement.log": moves}
    return {"host.trace": trace, "shot.log": "SHOT Bast_22 47 ALLOC 7 9 0 0 0 0 Flash Alw_Explosion_m\n",
            **{name: "\n".join(lines) + "\n" for name, lines in files.items()}}


def pair():
    """Recycle the fixed barrel and pool slot, with P2 hurt but alive on the return."""
    files = fixture()
    files["host.trace"] = files["host.trace"].replace(
        "EDGE 4 Bast_22 21 16 20 0", "EDGE 1 Bast_22 22 14 18 0 1 2\nEDGE 4 Bast_22 21 16 20 0"
    ).replace("EDGE 57 Bast_22 23 14 18 0 2 3\n", """EDGE 48 Bast_22 21 16 20 1 1 5
EDGE 48 Bast_22 21 16 20 0 2 7
EDGE 56 Bast_22 21 16 20 0 7 5
EDGE 57 Bast_22 23 14 18 0 2 3
EDGE 79 Bast_22 21 16 20 0 5 6
EDGE 300 Bast_22 21 16 20 1 5 6
EDGE 304 Bast_22 21 16 20 0 6 4
EDGE 304 Bast_22 21 16 20 1 6 2
EDGE 520 Bast_22 21 16 20 0 4 2
EDGE 520 Bast_22 21 16 20 1 2 1
EDGE 528 Bast_22 65544 10 10 0 1 4
EDGE 537 Bast_22 22 14 18 0 2 3
""")
    files["shot.log"] += """SHOT Bast_22 79 RELEASE 7 9 0 0 0 0 _ _
SHOT Bast_22 527 ALLOC 7 10 0 0 0 0 Flash Alw_Explosion_m
"""
    ai = files["host.trace.ai"].splitlines()
    for row in ai.copy():
        fields = row.split()
        tick = int(fields[1])
        if tick == 4:
            ai.extend(f"Bast_22 {t} 21 1 eProc_SetPersoAtModulePosition -1" for t in range(304, 484))
        fields[1] = str(tick + (300 if tick == 2 else 480))
        ai.append(" ".join(fields))
    files["host.trace.ai"] = "\n".join(ai) + "\n"
    world = files["session.world.log"].splitlines()[:46 * 6]
    moves = files["host.movement.log"].splitlines()[:46]
    previous = "183.259 5 -47"
    for t in range(47, 538):
        key = 32 if t == 494 else 0
        back = min(1, max(0, (t - 57) / 243))
        carry = min(1, max(0, (t - 304) / 190))
        x, y, z = (183.259 + 2.828 * back - 16.412 * carry, 5 - 68.47 * back + 72.12914 * carry,
                   -47 - .45 * back + 3.7039 * carry)
        hero = f"{x} {y} {z}"
        if t == 47:
            pos = "186.259,5.00989,-30.1191"
        elif t < 304:
            roll = min(1, max(0, (t - 56) / 23))
            pos = f"{188.411 - 2.324 * roll},-63.4799,{-45.6712 - 1.7844 * roll}"
        else:
            pos = f"{x + min(7, max(0, t - 519)) * 3 / 7},{y},{z + (17 if t == 527 else 2)}"
        flags = 8 if t in (47, 527) else 14
        carrier = 32 if 304 <= t < 519 else 128
        world.extend((f"STATE {t} 0 0 0 1 {hero}", f"EXTRA {t} 12 0 0 0 12 30 0 0 0 12 30",
                      f"KEYS {t} 0 {key} 0 0", f"OWNERS {t} 1 2 3 4", f"LIFE {t} 0 0 0 0 0",
                      f"WORLD {t} 12 7 4 0 21,tonneau_boum,BNT_TonneauFuse,{flags},0,0,{pos},{carrier} "
                      "20,Cage,SUN_Tono_Genera,14,0,0,186.911,-63.4799,-45.6974 "
                      "23,sparadrap_metal,STN_sparadrap_m,14,0,0,186.259,5.00989,-45.1191 "
                      "22,sparadrap_metal,STN_sparadrap_m,14,0,0,172.675,8.65914,-41.7461"))
        moves.append(f"MOVE1 {t} 2 2 Bast_22 {key} 29439 {key} 767 1 7 {previous}")
        previous = hero
    files["session.world.log"] = "\n".join(world) + "\n"
    files["host.movement.log"] = "\n".join(moves) + "\n"
    files["host.interaction.log"] += "".join(f"LEVEL {t} {t} Bast_22\n" for t in range(58, 538))
    pool = "".join(f"FRAME 2 {t}\n" for t in range(58, 538))
    files["host.pool.log"] += pool.replace("FRAME 2 79", "RETIRE 2 1\nFRAME 2 79").replace(
        "FRAME 2 527", "SPAWN 2 2 7 Flash Alw_Explosion_m\nPLACE 2 2 0 172.675 8.65914 -41.7461\nFRAME 2 527")
    return files


class BarrelPanelTests(unittest.TestCase):
    def replay(self, files, panel=23):
        with tempfile.TemporaryDirectory() as directory:
            for name, contents in files.items():
                (Path(directory) / name).write_text(contents, encoding="ascii")
            return verify_panels(directory, panel) if isinstance(panel, tuple) else verify(directory, panel)

    def test_two_distinct_throws_in_one_visit(self):
        files = pair()
        result = self.replay(files, (23, 22))
        self.assertEqual([hit["press"] for hit in result["hits"]], [14, 494])
        self.assertEqual(result["returns"], [dict(generator=20, respawn=48, ready=79, next_contact=302)])
        with self.assertRaisesRegex(ValueError, "distinct"):
            self.replay(files, (23, 23))
        with self.assertRaisesRegex(ValueError, "ordered"):
            self.replay(files, (22, 23))

    def test_two_replays_alone_cannot_prove_reuse(self):
        original = pair()
        for name, old, new, error in (
            ("host.trace", "EDGE 48 Bast_22 21 16 20 0 2 7", "EDGE 48 Bast_22 21 16 20 0 2 5", "generator"),
            ("host.trace", "EDGE 57", "VISIT 2 Bast_22\nEDGE 57", "visit"),
            ("host.trace", "22 14 18 0 2 3", "22 14 18 0 2 4", "activation"),
            ("host.trace.ai", "Bast_22 310 21 1 eProc_SetPersoAtModulePosition", "Bast_22 310 21 1 None", "module"),
            ("session.world.log", "188.411,-63.4799", "187.911,-63.4799", "outlet"),
            ("session.world.log", "20,Cage,SUN_Tono_Genera", "20,Cage,Other", "identity"),
            ("session.world.log", "WORLD 110 12 7", "WORLD 110 12 0", "WORLD"),
            ("session.world.log", "OWNERS 112 1 2", "OWNERS 112 1 5", "lease"),
            ("host.movement.log", "MOVE1 494 2 2 Bast_22 32", "MOVE1 494 2 2 Bast_22 0", "input"),
            ("shot.log", "ALLOC 7 10", "ALLOC 7 9", "generations"),
            ("shot.log", "RELEASE 7 9", "RELEASE 8 9", "retirement"),
            ("host.pool.log", "PLACE 2 2 0 172.675", "PLACE 2 2 0 180.675", "displaced"),
        ):
            with self.subTest(field=old):
                files = original.copy()
                self.assertIn(old, files[name])
                files[name] = files[name].replace(old, new)
                with self.assertRaisesRegex(ValueError, error):
                    self.replay(files, (23, 22))

    def test_clean_and_instrumented_have_distinct_evidence(self):
        clean = self.replay(fixture())
        self.assertEqual((clean["world_carrier"], clean["module_calls"], clean["press"],
                          clean["release"], clean["impact"], clean["activation"]), (2, 35, 14, 39, 47, 57))
        self.assertIsNone(clean["verified_p2_post_copies"])
        self.assertEqual(self.replay(fixture(True))["verified_p2_post_copies"], 35)
        with self.assertRaisesRegex(ValueError, "activation"):
            self.replay(fixture(), 22)

    def test_reject_incomplete_or_conflicting_evidence(self):
        for name, old, new, error in (
            ("host.trace", "23 14 18 0 2 3", "23 14 18 1 2 3", "activation"),
            ("host.trace", "65544", "65545", "blast behavior"),
            ("host.trace.ai", "BARREL_TOUCH 2", "BARREL_TOUCH 1", "BARREL_TOUCH"),
            ("host.trace.ai", "BARREL_COPY 2", "BARREL_COPY 3", "BARREL_COPY"),
            ("host.trace.ai", "eProc_SetPersoAtModulePosition", "eProc_None", "module calls"),
            ("host.trace.ai", "eProc_ImposeSpeed", "eProc_None", "native throw"),
            ("host.trace.ai", "eCond_CollideWithNothing 0", "eCond_CollideWithNothing 1", "barrel events"),
            ("host.trace.ai", "eFunc_GenerateObject", "eProc_None", "barrel events"),
            ("host.movement.log", "32 29439 32", "32 29439 0", "input"),
            ("host.movement.log", "MOVE1 14 2 2", "MOVE1 14 2 1", "input"),
            ("session.world.log", "KEYS 14 0 32", "KEYS 14 32 0", "input"),
            ("session.world.log", "OWNERS 21 1 2", "OWNERS 21 1 5", "lease"),
            ("session.world.log", "LIFE 22 0", "LIFE 22 2", "lease"),
            ("session.world.log", "-45.1191,32 ", "-45.1191,16 ", "carrier"),
            ("session.world.log", "BNT_TonneauFuse", "BNT_other", "identity"),
            ("session.world.log", "WORLD 6 12 12 2 0", "WORLD 6 12 12 2 1", "Incomplete WORLD"),
            ("session.world.log", "183.6876", "190.6876", "flight"),
            ("session.world.log", "186.259,5.00989", "180.259,5.00989", "panel pose"),
            ("host.interaction.log", "LEVEL 23 23", "LEVEL 24 23", "host frames"),
            ("shot.log", "ALLOC 7", "ALLOC 8", "allocation"),
            ("host.pool.log", "PLACE 2 1 0 186.259", "PLACE 2 1 0 184.259", "displaced"),
            ("host.pool.log", "FRAME 2 50", "RETIRE 2 1\nFRAME 2 50", "retired"),
            ("host.pool.log", "FRAME 2 51", "SPAWN 2 2 8 Flash Alw_Explosion_m\n"
             "PLACE 2 2 0 186 5 -45\nFRAME 2 51", "competing"),
        ):
            with self.subTest(file=name, before=old):
                files = fixture(True)
                self.assertIn(old, files[name])
                files[name] = files[name].replace(old, new)
                with self.assertRaisesRegex(ValueError, error):
                    self.replay(files)

    def test_matching_explosion_and_native_edge_still_require_overlap(self):
        files = fixture()
        # Move the hero, entire flight and blast six units below the panel.
        for name in ("session.world.log", "host.pool.log", "host.movement.log"):
            files[name] = files[name].replace("5 -47", "5 -53").replace("-45.1191,", "-51.1191,")
        files["host.pool.log"] = files["host.pool.log"].replace("-45.1191", "-51.1191")
        with self.assertRaisesRegex(ValueError, "out of panel range"):
            self.replay(files)

    def test_world_removals_and_ly_write_are_separate_from_hits(self):
        hits = [dict(panel=p, activation=t) for p, t in ((19, 3), (22, 6), (23, 9))]
        edges = [(1, 48, 32, 38, 0, 1, 2)]
        calls = ("Bast_22 13 45 1 eCond_IsCustomBitSet 1\n"
                 "Bast_22 16 45 1 eProc_SetBooleanInArray -1\n")
        world = []
        for t in range(1, 17):
            entries = [f"{h['panel']},sparadrap_metal,STN_sparadrap_m,"
                       f"{11 if t >= h['activation'] + 2 else 14},0,0,1,1,1" for h in hits]
            world.append(f"WORLD {t} 12 12 3 0 " + " ".join(entries))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            trace = path / "test.trace"
            actual = path / "session.world.log"
            actual.write_text("\n".join(world) + "\n")
            ai = path / "test.trace.ai"
            ai.write_text(calls)

            def proof():
                return award_timeline(trace, edges, hits, 12, 14, 16)

            self.assertEqual(proof()["retired"], {19: 5, 22: 8, 23: 11})
            for bad_calls in (calls.replace("16 45", "15 45"), calls.replace("45", "48"),
                              calls.replace("BitSet 1", "BitSet 0"), calls + calls):
                ai.write_text(bad_calls)
                with self.assertRaises(ValueError):
                    proof()
            ai.write_text(calls)
            actual.write_text("\n".join(world).replace("_m,11,", "_m,14,") + "\n")
            with self.assertRaisesRegex(ValueError, "retirement"):
                proof()


if __name__ == "__main__":
    unittest.main()
