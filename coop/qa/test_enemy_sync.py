"""Synthetic wire and post-placement fixtures for the enemy readback checker."""
import json
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .enemy_sync import (check_enemy_sync, require_water_enemies, require_boss,
                             target_choice, check_target_log, guardian_targets)
else:
    from enemy_sync import (check_enemy_sync, require_water_enemies, require_boss,
                            target_choice, check_target_log, guardian_targets)


WORLD = (b"WORLD 31 5 -1 2 0 7,Pirate,Red-1,1,5,8,1.25,2,-3,3 "
         b"19,Guard,Blue_2,1,2,4,0,500000,2\n")
A = b"ENEMY 31 7 Pirate Red-1 1.25 2 -3\n"
B = b"ENEMY 31 19 Guard Blue_2 0 500000 2\n"


class EnemySyncTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.host = self.root / "world.txt"

    def check(self, host, *logs):
        self.host.write_bytes(host)
        clients = []
        for i, contents in enumerate(logs):
            path = self.root / str(i)
            path.write_bytes(contents)
            clients.append(path)
        return check_enemy_sync(self.host, clients)

    def test_detail_mixed_frames_four_clients_and_duplicate_rows(self):
        raw = b"STATE 31 0 1 2 1 3 4 5\n" + WORLD + WORLD.replace(b"\n", b"\r\n")
        report = self.check(raw, A+B+A, A, B+A, A)
        self.assertEqual(report["status"], "matched")
        self.assertEqual(report["checked_rows"], 7)
        self.assertEqual(report["matched_samples"], 6)
        self.assertEqual(report["unique_samples"], 2)
        self.assertEqual(report["common_samples"], 1)
        self.assertEqual(report["common_ticks"], 1)
        self.assertEqual(report["clients"][0]["duplicates"], 1)
        self.assertEqual(report["duplicate_world_ticks"], 1)
        self.assertEqual(report["world_entities"], 2)
        json.dumps(report, allow_nan=False)

    def test_disjoint_or_empty_is_not_a_pass(self):
        for logs in [(A, B), (A, b""), (A, A, b""), (B,)]:
            report = self.check(WORLD, *logs)
            self.assertEqual(report["status"], "no_common_samples")
            self.assertFalse(report["common_samples"])
        report = self.check(b"WORLD 20 1 2 0 1\n", b"", b"")
        self.assertEqual(report["status"], "no_evidence")
        self.assertIsNone(report["max_abs_error"])
        self.assertEqual(report["truncated_world_ticks"], 1)

    def test_track_motion_only_for_shared_ids_and_ticks(self):
        second = WORLD.replace(b"WORLD 31", b"WORLD 32").replace(b"1.25", b"2.25")
        moved = A.replace(b"ENEMY 31", b"ENEMY 32").replace(b"1.25", b"2.25")
        report = self.check(WORLD+second, A+B+moved, A+moved+moved)
        self.assertEqual(len(report["common_actors"]), 1)
        actor = report["common_actors"][0]
        self.assertEqual((actor["id"], actor["family"], actor["model"]), (7, "Pirate", "Red-1"))
        self.assertEqual((actor["common_ticks"], actor["max_distance"]), (2, 1.0))
        stationary = self.check(WORLD+second, A+moved, A)["common_actors"][0]
        self.assertEqual((stationary["common_ticks"], stationary["max_distance"]), (1, 0.0))
        self.assertEqual(self.check(WORLD, A)["common_actors"], [])

    def test_target_logs_cover_four_players_and_invalid_choices(self):
        prefix = "TARGET Water_10 124 86 crab "
        self.assertEqual(target_choice(prefix+"2 9 2 1")[4], 2)
        self.assertEqual(target_choice(prefix+"0 -1 -1 -1 -1 0")[4], 0)
        rows = [prefix+"4 100 9 4 1 1", prefix+"3 9 -1 1 1 3"]
        self.host.write_text("\n".join(rows)+"\n")
        self.assertEqual(check_target_log(self.host, 4),
                         dict(choices=2, full_roster=1, lookups=4, changes=1))
        with self.assertRaises(ValueError):
            check_target_log(self.host, 2)
        for data in ("4 9 8 1 1 2", "2 4 3 2 1 0", "1 -1 -1 -1 -1 1",
                     "0 -1 -1 -1 -1 2", "2 nan 3 4 5 1", "1 0 -2 -1 -1 0"):
            with self.assertRaises(ValueError):
                target_choice(prefix+data)

    def test_late_join_roster_metadata_precedes_first_snapshot(self):
        import asyncio
        from types import SimpleNamespace
        if __package__:
            from .late_boss import consume
        else:
            from late_boss import consume
        async def replay():
            reader = asyncio.StreamReader()
            reader.feed_data(b"ROSTER 7\nNAME 1 First\nNAME 2 Second\nNAME 3 Later\n"
                             b"LEVEL 1 Helic_30\nLIFE 740 4 0\nACTIVE 740 7\n"
                             b"EXTRA 740 4 1 2 3 0 12 0 0 0 0 0\nEGATE 740 0\n"
                             b"STATE 740 1 2 3 1 4 5 6\n"
                             b"WORLD 740 12 12 1 0 14,garde_tfeu,STN_fayagwod,46,45,45,1,2,3\n")
            reader.feed_eof()
            frames = {}
            await consume(SimpleNamespace(reader=reader),frames)
            return frames
        self.assertEqual(asyncio.run(replay()),{740:(7,4,0,0,4,0,45,45)})

    def test_late_boss_requires_spectator_state_on_every_peer(self):
        if __package__:
            from .late_boss import snapshot, verify
        else:
            from late_boss import snapshot, verify
        parts = {b"ACTIVE": [b"7"], b"LIFE": [b"4", b"0"],
                 b"EGATE": [b"0"], b"STATE": [b"0"]*7,
                 b"EXTRA": b"4 1 2 3 0 12 0 0 0 0 0".split(),
                 b"WORLD": b"12 12 1 0 14,garde_tfeu,STN_fayagwod,46,45,45,1,2,3".split()}
        good = snapshot(parts)
        self.assertEqual(good,(7,4,0,0,4,0,45,45))
        frames = [{i:good for i in range(41)} for _ in range(3)]
        self.assertEqual(verify(frames,0)["common_ticks"],40)
        for column, bad in enumerate((3,0,10,1,0,12,60,60)):
            row = list(good)
            row[column] = bad
            frames[2][4] = tuple(row)
            with self.assertRaises(RuntimeError):
                verify(frames,0)
            for peer in frames:
                peer[4] = tuple(row)
            with self.assertRaises(RuntimeError):
                verify(frames,0)
            for peer in frames:
                peer[4] = good

    def test_guardian_targeting_scope(self):
        intro="TARGET Helic_30 725 14 garde_tfeu 2 4 2 -1 -1 1 2 0\n"
        fight="TARGET Helic_30 728 14 garde_tfeu 1 1 2 -1 -1 5 3 2\n"
        self.host.write_text(intro)
        with self.assertRaises(ValueError):
            guardian_targets(self.host,True)
        self.host.write_text(intro+fight.replace("5 3 2","5 3 0"))
        with self.assertRaises(ValueError):
            guardian_targets(self.host,True)
        self.host.write_text(intro+fight)
        self.assertEqual(guardian_targets(self.host,True),dict(lookups=6,locked=5,main_reads=2))
        for bad in ("1 2 1","1 3 2","1 9 0","1 0 0"):
            with self.assertRaises(ValueError):
                target_choice(intro.replace("1 2 0",bad))

    def test_verified_health_requires_all_clients(self):
        full = A.rstrip() + b" 5 8\n"
        self.assertEqual(self.check(WORLD, full, full)["common_actors"][0]["health_tiers"], {"5/8":1})
        self.assertNotIn("health_ticks", self.check(WORLD, full, A)["common_actors"][0])
        for bad in (b" 4 8", b" 5 9", b" 5", b" 5 256", b" -1 8"):
            with self.assertRaises(ValueError):
                self.check(WORLD, full, full + A.rstrip() + bad + b"\n")

    def test_boss_route_requires_correct_identity_and_party_tier(self):
        for players, hp in ((2,45),(4,75)):
            actor = dict(id=16, family="Clark", model="SUN_Clarky",
                         health_tiers={f"{hp}/{hp}":20})
            audit = dict(clients=[{}]*players, common_actors=[actor])
            self.assertIs(require_boss(audit,players,"Morb_20"),actor)
            guardian = dict(actor,id=14,family="garde_tfeu",model="STN_fayagwod",max_distance=1)
            guardian["health_tiers"] = {"0/0":2, f"{hp}/{hp}":20}
            with self.assertRaises(ValueError):
                require_boss(dict(audit,common_actors=[dict(guardian,max_distance=0)]),players,"Helic_30")
            self.assertIs(require_boss(dict(audit,common_actors=[guardian]),players,"Helic_30"),guardian)
            with self.assertRaises(ValueError):
                require_boss(audit,players,"Helic_30")
            for key, bad in (("id",15), ("model","SDZ_Clarky"), ("family","clark_end"),
                             ("health_tiers",{"30/30":20}), ("health_tiers",{f"{hp}/{hp}":19})):
                with self.assertRaises(ValueError):
                    require_boss(dict(audit,common_actors=[dict(actor, **{key:bad})]),players,"Morb_20")

    def test_rhop_requires_post_movie_health_and_movement(self):
        for players, hp in ((2,36),(4,60)):
            actor = dict(id=20, family="Rhop", model="SUN_Rhop_MK1", max_distance=10,
                         tier_distance={f"{hp}/{hp}":5}, health_tiers={f"{hp}/{hp}":20})
            audit = dict(clients=[{}]*players, common_actors=[actor])
            self.assertIs(require_boss(audit,players,"Rhop_10"), actor)
            for key, bad in (("id",19), ("family","Rhop_Cine"), ("tier_distance",{"10/0":10}),
                             ("health_tiers",{"10/0":100, "24/24":20})):
                with self.assertRaises(ValueError):
                    require_boss(dict(audit,common_actors=[dict(actor, **{key:bad})]),players,"Rhop_10")

    def test_rhop_movie_movement_cannot_qualify_the_fight(self):
        for moving in (False, True):
            host, client = "", ""
            for tick in range(1,23):
                hp, maximum = (10,0) if tick<=2 else (36,36)
                x = tick if tick<=2 or moving else 10
                host += f"WORLD {tick} 5 5 1 0 20,Rhop,SUN_Rhop_MK1,110,{hp},{maximum},{x},0,0\n"
                client += f"ENEMY {tick} 20 Rhop SUN_Rhop_MK1 {x} 0 0 {hp} {maximum}\n"
            audit = self.check(host.encode(),client.encode(),client.encode())
            if moving:
                self.assertEqual(require_boss(audit,2,"Rhop_10")["tier_distance"]["36/36"],19)
            else:
                with self.assertRaises(ValueError):
                    require_boss(audit,2,"Rhop_10")

    def test_water_route_requires_both_moving_crabs_and_scaled_pirate(self):
        rows = [(86, "crab", "MIC_Krab", 8), (89, "crab", "MIC_Krab", 8),
                (24, "pirate_sbire", "FRH_sbire_gnak", 15)]
        host, client = "", ""
        for tick in range(1,21):
            host += f"WORLD {tick} 5 5 3 0"
            for uid, fam, mod, hp in rows:
                x = tick if uid != 24 else 0
                host += f" {uid},{fam},{mod},4,{hp},{hp},{x},0,0"
                client += f"ENEMY {tick} {uid} {fam} {mod} {x} 0 0 {hp} {hp}\n"
            host += "\n"
        report = self.check(host.encode(), *[client.encode()]*4)
        require_water_enemies(report, 4)
        for actor in report["common_actors"]:
            for field, value in (("health_tiers",{}), ("common_ticks",19), ("max_distance",0)):
                if field == "max_distance" and actor["id"] == 24:
                    continue
                old = actor[field]
                actor[field] = value
                with self.assertRaises(ValueError):
                    require_water_enemies(report, 4)
                actor[field] = old

    def test_different_ticks_never_match(self):
        next_world = WORLD.replace(b"WORLD 31", b"WORLD 32")
        next_a = A.replace(b"ENEMY 31", b"ENEMY 32")
        result = self.check(WORLD+next_world, A, next_a)
        self.assertEqual(result["common_samples"], 0)
        with self.assertRaisesRegex(ValueError, "missing WORLD tick"):
            self.check(WORLD, A, next_a)
        with self.assertRaisesRegex(ValueError, "enemy absent"):
            self.check(b"WORLD 31 5 5 0 1\n", A, A)

    def test_tolerates_float_round_trip_without_hiding_bad_duplicate(self):
        near = B.replace(b"0 500000", b"0.00001 500000.031")
        self.assertEqual(self.check(WORLD, B, near)["status"], "matched")
        for bad in [B.replace(b"500000", b"500001"),
                    B.replace(b"0 500000", b"0.01 500000"),
                    B.replace(b"500000 2", b"500000 -2")]:
            with self.assertRaisesRegex(ValueError, "mismatch"):
                self.check(WORLD, B, B+bad)

    def test_family_and_model_must_match_even_without_overlap(self):
        for bad in [A.replace(b"Pirate", b"pirate"), A.replace(b"Red-1", b"Red-2")]:
            with self.assertRaisesRegex(ValueError, "family/model"):
                self.check(WORLD, bad, B)

    def test_conflicting_ticks_or_invalid_frames(self):
        for host in [WORLD + WORLD.replace(b"1.25", b"1.5"), WORLD.rstrip(),
                     WORLD.replace(b"-3,3", b"-3,2"), WORLD.replace(b"19,", b"7,"),
                     WORLD.replace(b"1.25", b"NaN")]:
            with self.assertRaises(ValueError):
                self.check(host, A, A)
        for log in [A.rstrip(), A.replace(b"1.25", b"nan"), A.replace(b"2 -3", b"2"),
                    A.replace(b"31", b"0"), A.replace(b"7 ", b"1000001 "),
                    A.replace(b"Pirate", b"bad!"), b"VIEW 1 2 3\n"]:
            with self.assertRaises(ValueError):
                self.check(WORLD, log, A)

    def test_missing_and_reused_paths(self):
        self.host.write_bytes(WORLD)
        with self.assertRaises(FileNotFoundError):
            check_enemy_sync(self.host, [self.root / "missing"])
        with self.assertRaises(ValueError):
            check_enemy_sync(self.host, [])
        with self.assertRaises(ValueError):
            check_enemy_sync(self.host, [self.host, self.host])


if __name__ == "__main__":
    unittest.main()
