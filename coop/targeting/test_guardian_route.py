"""Offline steering tests. No host, client, keyboard or network required."""
import asyncio
from contextlib import redirect_stderr
from io import StringIO
import json
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from targeting import guardian_route as route


def sample(x=44.5, y=-78, z=-55.1, hp=(9, 12)):
    return [18, 18, 45, 45, (49, -75, -55.1), (12, -77, -53), (x, y, z), hp]


class GuardianRouteTest(unittest.TestCase):
    def test_replay_uses_only_the_first_visits_rotated_impacts(self):
        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            (root/"a.trace").write_text("VISIT 1 Helic_30\nEDGE 1944 Helic_30 17 13 15 0 2 3\n"
                                        "EDGE 1966 Helic_30 17 13 15 0 3 5\nEDGE 1967 Helic_30 14 11 13 0 2 5\n")
            (root/"a.trace.ai").write_text("".join(f"Helic_30 1967 14 1 {call}\n" for call in (
                "eCond_IsCustomBitSet 1", "eFunc_GetHitPoints -1", "eProc_SubHitPoints -1",
                "eProc_ChangeMyComport -1")))
            (root/"combat.log").write_text("COMBAT Helic_30 1967 14 garde_tfeu 1 45 32 13 0 2\n")
            row = sample()
            row[5] = (*route.probe.ANCHOR, -53)
            frames = {1944: [2, 33]+row[2:], 1966: row, 1967: row[:2]+[32]+row[3:]}
            (root/"peers.json").write_text(json.dumps([frames, frames]))
            impacts = ("IMPACT Helic_30 1944 17 13 15 FALL 10 2 1\n"
                       "IMPACT Helic_30 1966 14 11 13 DROP 29 2 1\n")
            credit = [dict(actor=17, tick=1967, owner=2)]
            (root/"impact.log").write_text(impacts)
            self.assertEqual(route.replay(root, True)["credited_drops"], credit)
            (root/"b.impact.log").write_text(impacts)
            self.assertFalse(route.replay(root, True)["credited_drops"])
            (root/"a.impact.log").write_text(impacts.replace("DROP 29 2", "DROP 29 1"))
            self.assertFalse(route.replay(root, True)["credited_drops"])
            (root/"a.impact.log").write_text(impacts)
            report = route.replay(root, True)
            self.assertEqual(report["credited_drops"], credit)
            self.assertFalse(report["three_credited_hits"])
            self.assertIsNone(report["party_transfer"])

    def test_legacy_replay_keeps_damage_but_cannot_claim_player_health(self):
        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            trace = root/"first.trace"
            trace.write_text("VISIT 1 Helic_30\nEDGE 1900 Helic_30 17 13 15 0 2 3\n"
                             "EDGE 1919 Helic_30 17 13 15 0 3 5\nEDGE 1920 Helic_30 14 11 13 0 2 5\n")
            trace.with_suffix(".trace.ai").write_text("")
            (root/"combat.log").write_text("COMBAT Helic_30 1920 14 garde_tfeu 1 45 32 13 0 0\n")
            for width in (6, 7):
                row = sample(x=-13, y=4)[:width]
                row[5] = (*route.probe.ANCHOR, -53)
                hit = row[:2] + [32] + row[3:]
                rows = {1900: [2, 33]+row[2:], 1919: row, 1920: hit, 2500: hit}
                (root/"peers.json").write_text(json.dumps([rows, rows]))
                result = route.replay(root, measured=True)
                self.assertEqual(result["guardian_hits"], [(17, 1920, 32)])
                self.assertEqual(result["party_hp_ticks"], 0)
                self.assertFalse(result["crossing"]["clean_crossing"])
                self.assertIsNone(result["north_landing"])
                self.assertFalse(result["credited_drops"])
                with self.assertRaisesRegex(ValueError, "party HP"):
                    route.replay(root)

    def test_malformed_peers_fail_cleanly_without_overwriting_evidence(self):
        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            path = root/"peers.json"
            corrupt = ["{", "null", "[{},null]", '[{"1":[],"1":[]},{}]']
            for row in (None, sample()[:5], sample(hp=[3]), sample(hp=[True, 12]),
                        sample(x=float("nan")), sample()+[[2]], sample()[:6]+[[]]):
                corrupt.append(json.dumps([{"1":row}]*2))
            for payload in corrupt:
                path.write_text(payload)
                with redirect_stderr(StringIO()) as errors:
                    self.assertEqual(route.main(["--observed", str(root)]), 1)
                self.assertIn(str(root), errors.getvalue())
                self.assertEqual(path.read_text(), payload)
            self.assertEqual(list(root.iterdir()), [path])

    def test_recorded_return_lane_preserves_the_two_later_ground_presses(self):
        for stamp, pose, approach, press in (
                (3502, (-25.97, -81.79, -55.10), (-25.47, -82.19, -55.10), (-24.90, -82.63, -55.10)),
                (4236, (38.94, -87.45, -55.10), (39.84, -86.79, -55.10), (40.23, -86.51, -55.10))):
            def at(pos):
                return [2, 2, 19, 45, (10,-80,-55), (-35,-74,-53), pos, (3,12)]
            frames = {stamp: at(pose)}
            self.assertEqual(route.return_jump(stamp+5, at(approach), frames, 18), 2)
            self.assertEqual(route.return_jump(stamp+10, at(press), frames, 18), 18)
            self.assertEqual(route.return_jump(stamp-1, at(approach), frames, 18), 18)
            self.assertEqual(route.return_jump(stamp+5, at(approach), {}, 18), 18)
            self.assertEqual(route.return_jump(stamp+5, at(approach), {stamp: at(press)}, 18), 18)
            held = at(approach)
            held[0] = 18
            self.assertEqual(route.return_jump(stamp+5, held, frames, 18), 18)

    def test_lower_room_waits_for_landing_and_uses_actual_camera_motion(self):
        row = (0,0,6,45,(43.8,-16.5,-55.1),(47,-26,-53),(31.4,-6.3,-55.1),(3,30))
        frames = {4927: (2,33,19)+row[3:], 4968: row[:2]+(19,)+row[3:], 4969: row}
        self.assertEqual(route.lower_room(5028,row,frames),(0,0))
        landing = row[:4]+((43.8,-16.5,-45.7),)+row[5:]
        self.assertEqual(route.dodge_loop(5078,landing,frames),(8,0))
        self.assertEqual(route.lower_room(5234,row,frames),(8,8))
        self.assertEqual(route.lower_room(5234,row,{}),(0,0))
        self.assertEqual(route.lower_room(5234,row[:-1]+((0,30),),frames),(0,8))
        self.assertEqual(route.lower_room(5234,row[:-1]+((3,0),),frames),(8,0))
        self.assertEqual(route.lower_room(5234,row+((143,0),),frames),(0,8))
        self.assertEqual(route.lower_room(5234,row[:-1]+((0,0),),frames),(0,0))
        for missing in frames:
            broken = frames.copy()
            del broken[missing]
            self.assertEqual(route.lower_room(5234,row,broken),(0,0))
        for bad in ((32,33,19)+row[3:], (2,33,32)+row[3:]):
            self.assertEqual(route.lower_room(5234,row,{**frames,4927:bad}),(0,0))
        wrong_pad = row[:5]+((*route.probe.WEST_ANCHOR,-53),)+row[6:]
        self.assertEqual(route.lower_room(5234,row,{**frames,4969:wrong_pad}),(0,0))
        for t in range(5234,5250):
            frames[t]=(8,8)+row[2:6]+((31.4+.12*(t-5234),-6.3,-55.1),row[7])
        self.assertEqual(route.lower_room(5249,frames[5249],frames),(6,6))
        for bad in (frames[5240][:-1]+((0,30),), frames[5240]+((143,0),), row):
            self.assertEqual(route.lower_room(5249,frames[5249],{**frames,5240:bad}),(8,8))
        lower = row[:4]+((-4,-81,-91),row[5],(-3.7,-81.3,-91),row[7])
        self.assertEqual(route.lower_room(5500,lower,frames),(0,0))

    def test_lower_room_uses_moving_guest_when_primary_has_arrived(self):
        row = (0, 8, 6, 45, (43.8, -16.5, -55.1), (47, -26, -53), (-3.7, -81.3, -91), (3, 30))
        frames = {4927: (2,33,19)+row[3:], 4968: row[:2]+(19,)+row[3:], 4969: row}
        for t in range(5300, 5316):
            frames[t] = row[:4] + ((43.8+.12*(t-5300), -16.5, -55.1),) + row[5:]
        self.assertEqual(route.lower_room(5315, frames[5315], frames), (0, 6))
        del frames[5307]
        self.assertEqual(route.lower_room(5315, frames[5315], frames), (0, 8))

    def test_lower_room_centers_before_heading_south_and_corrects_lateral_miss(self):
        def at(pose):
            return (0, 0, 6, 45, pose, (47, -26, -53), (*route.OUTRO, -91), (3, 30))
        hit = at((44, -17, -38))
        frames = {4968: (0, 33, 19)+hit[3:], 4969: hit}
        for pose, mask in (((*route.MOUTH, -55.1), 9), ((*route.MOUTH, -66), 0),
                           ((5, -44, -62), 10), ((5, -55, -82), 10),
                           ((-5, -55, -82), 9), ((-4, -74, -91), 9),
                           ((-4, -81, -91), 0), ((-4, -74, -110), 0)):
            self.assertEqual(route.dodge_loop(5500, at(pose), frames), (0, mask), pose)

    def test_world_deactivation_requires_continuous_identified_transition(self):
        hit = dict(after=6,maximum=45)
        bits = [dict(frame=5026)]
        world = [f"WORLD {t} 3 12 1 0 14,garde_tfeu,STN_fayagwod,{46 if t<5017 else 43},6,45,47,-26,-53"
                 for t in range(4969,5027)]
        self.assertEqual(route.deactivation(world,4969,hit,bits),dict(frame=5017,hp=6,maximum=45))
        for malformed in (world[1:], world[:-1], world+world[-1:], world[:48]+world[49:],
                          world[:-1]+["WORLD 5026 3"],
                          [r.replace(",43,",",42,") for r in world],
                          [r.replace(",43,",",46,") for r in world],
                          [r.replace(",6,45,",",0,45,") for r in world],
                          [r.replace("1 0 14","1 1 14") for r in world],
                          [r.replace("STN_fayagwod","other") for r in world]):
            self.assertIsNone(route.deactivation(malformed,4969,hit,bits))

    def test_return_fireball_and_grounded_regroup_leave_p2_moving(self):
        pose = (-10.3, -93.2, -55.1)
        self.assertEqual(route.next_lap(pose, True), 18)
        self.assertEqual(route.next_lap(pose, False), 2)
        row = [2, 6, 19, 45, (-19.9, -85.6, -55.1), (-35, -74, -53),
               (-1.5, -98.5, -55.1), (6, 12)]
        self.assertEqual(route.regroup(row, 2), 0)
        for i, value in [(4, (-2.6,-96,-55.1)), (4, (-10,-93,-58)),
                         (5, (-14,-93,-53)), (6, (-1,-98,-54.4)), (7, (6,0))]:
            changed=row.copy()
            changed[i]=value
            self.assertEqual(route.regroup(changed,2), 2)
        self.assertEqual(route.regroup(row,18), 18)
        self.assertEqual(route.next_lap((-.7,-98,-55.1), True), 2)
        self.assertEqual(route.next_lap((-.7,-98,-55.1), False), 18)

    def test_return_dodge_and_lagging_player_lane_keep_jump_and_attack_timing(self):
        self.assertEqual(route.next_lap((-24.8, -82.9, -55.1), True), 18)
        self.assertEqual(route.next_lap((-24.8, -82.9, -55.1), False), 2)
        self.assertEqual(route.next_lap((-21, -85.6, -51), True), 2)
        for mask in (2, 18):
            self.assertEqual(route.south_lane((-16.5, -86.5, -55.1), mask), mask | 4)
            self.assertEqual(route.south_lane((-5.1, -89.9, -55.1), mask), mask | 4)
            self.assertEqual(route.south_lane((-5.1, -96.6, -55.1), mask), mask)
            self.assertEqual(route.south_lane((1, -101, -51), mask), mask | 8)
            self.assertEqual(route.south_lane((19, -96.4, -54), mask), mask)
            self.assertEqual(route.south_lane((34, -92, -54), mask), mask)
        for mask in (0, 1, 22, 33):
            self.assertEqual(route.south_lane((-5.1, -89.9, -55.1), mask), mask)

    def test_first_east_corrects_only_the_drifting_p2_and_keeps_p1_dodges(self):
        # Same-tick P2 positions from r2awrafy and gvkexmaf respectively.
        for tick, clean, drift, primary in (
                (1537, (60.06, -55.60), (61.94, -57.90), 2),
                (1620, (57.46, -42.70), (60.79, -44.81), 18),
                (1717, (52.54, -28.34), (57.15, -29.98), 2),
                (1781, (45.97, -20.64), (51.57, -21.54), 18)):
            for xy, guest in ((clean, 2), (drift, 10)):
                row = [2, 2, 45, 45, (*xy, -55.1), (55, -50, -53),
                       (49.1, -25.98, -55.1), (9, 12), (2, 2)]
                self.assertEqual(route.dodge_loop(tick, row, {tick: row}), (primary, guest))

    def test_first_east_releases_steering_on_line_and_only_corrects_ground_runs(self):
        row = [2, 10, 45, 45, (60.79, -44.81, -55.1), (52.69, -70.63, -53),
               (57.79, -47.48, -55.1), (9, 12)]
        for i, value in ((4, (58, -44.81, -55.1)), (4, (60.79, -44.81, -53)),
                         (4, (62, -60, -55.1)), (4, (46, -16, -55.1)),
                         (2, 32), (2, 19), (3, 46), (7, (0, 12)), (7, (9, 0))):
            changed = row.copy()
            changed[i] = value
            self.assertEqual(route.first_east(1620, changed, {}, (18, 2)), (18, 2))
        for tick in (1499, 1851, 4550):
            self.assertEqual(route.first_east(tick, row, {}, (18, 2)), (18, 2))
        for mask in (0, 18, 26):
            self.assertEqual(route.first_east(1620, row, {}, (18, mask)), (18, mask))

    def test_first_east_turn_and_fire_follow_the_guests_spring_ascent(self):
        turn = [2, 2, 45, 45, (36.61, -11.36, -44.70), (52.3044, -38.5647, -53),
                (41.39, -16.70, -55.1), (9, 12), (215, 7)]
        fire = [2, 1, 45, 45, (40.45, -13.63, -37.20), (49.357, -30.7354, -53),
                (35.34, -10.54, -42.04), (9, 12), (7, 0)]
        frames = {1868: turn, 1928: fire}
        self.assertEqual(route.dodge_loop(1868, turn, frames), (2, 1))
        self.assertEqual(route.dodge_loop(1928, fire, frames), (2, 33))
        for history in ({}, {1840: turn}, {1929: turn}, {1868: turn[:-1]},
                        {1868: turn[:-1] + [(7, 2)]},
                        {1868: turn[:4] + [(39.36, -14.02, -55.05)] + turn[5:]}):
            self.assertEqual(route.dodge_loop(1928, fire, history), (2, 2))

    def test_first_east_retargets_missed_pad_instead_of_firing_from_floor(self):
        turn = [2, 2, 45, 45, (42.35, -10.87, -55.1), (52.2351, -38.4455, -53),
                (41.32, -16.54, -55.1), (9, 12), (215, 2)]
        fire = [2, 1, 45, 45, (49, -15.53, -55.1), (49.363, -30.8494, -53),
                (34.65, -9.74, -40.34), (9, 12), (7, 2)]
        frames = {1870: turn, 1937: fire}
        self.assertEqual(route.original_loop(1870, turn, frames), (2, 1))
        self.assertEqual(route.dodge_loop(1870, turn, frames), (2, 8))
        self.assertEqual(route.original_loop(1937, fire, frames), (2, 33))
        self.assertEqual(route.dodge_loop(1937, fire, frames), (2, 10))
        rising = turn[:4] + [(38.8, -13.5, -52)] + turn[5:8] + [(215, 4)]
        self.assertEqual(route.dodge_loop(1870, rising, {1870: rising}), (2, 2))

    def test_north_correction_preserves_the_jump_sequence_and_p1_pause(self):
        # uvt5fgov: correct before takeoff, then trim if the glide is still inside.
        for tick, guest, pose, primary, expected in (
                (2250, 2, (22.39, -1.46, -55.1), (12.29, 6.44, -50.3), (18, 6)),
                (2302, 2, (14.23, -.84, -55.1), (6.91, 7.16, -55.1), (18, 18)),
                (2325, 2, (11.17, -.69, -51.08), (4.01, 7.29, -55.1), (18, 6)),
                (2335, 2, (9.86, -.63, -50.29), (3.41, 7.30, -55.1), (16, 22)),
                (2400, 18, (4.16, -.71, -53.86), (.14, 7.06, -55.1), (2, 22)),
                (2419, 18, (2.62, -.86, -55.12), (-2.49, 6.67, -52.9), (18, 18))):
            row = [18, guest, 32, 45, pose, (29.7, -1.8, -53), primary, (9, 12)]
            self.assertEqual(route.dodge_loop(tick, row, {tick: row}), expected)
            self.assertEqual(route.original_loop(tick, row, {tick: row})[1], expected[1] & ~4)

    def test_north_lane_straightens_and_leaves_close_pairs_and_clean_lines_alone(self):
        row = [18, 2, 32, 45, (22.39, -1.46, -55.1), (35.85, -7.42, -53),
               (12.29, 6.44, -50.3), (9, 12)]
        for i, value in ((2, 45), (2, 19), (3, 46), (7, (9, 0)), (7, (0, 12)),
                         (4, (22, -1.5, -54)), (4, (16.9, -1, -55.1)),
                         (6, (18, 4.5, -55.1))):
            changed = row.copy()
            changed[i] = value
            self.assertEqual(route.north_lane(2250, changed, (18, 2)), (18, 2))
        for mask in (0, 1, 18, 33):
            self.assertEqual(route.north_lane(2250, row, (16, mask)), (16, mask))
        for y, expected in ((2, 6), (3.3, 2)):
            held = [18, 6, 32, 45, (19, y, -55.1)] + row[5:]
            self.assertEqual(route.north_lane(2275, held, (18, 2)), (18, expected))
        for tick, pose, p1x in ((2250, (21.65, .36, -55.1), 12.54),
                                (2325, (10.84, 3.24, -50.66), 5.16),
                                (2400, (4.17, 4.55, -54.12), -.41),
                                (2500, (-6.8, 3.6, -50.9), -10.1)):
            clean = row[:4] + [pose, row[5], (p1x, 6, -55.1), row[7]]
            for mask in (2, 18):
                self.assertEqual(route.north_lane(tick, clean, (18, mask)), (18, mask))
        inside = row[:4] + [(-6.8, 1.5, -50.9), row[5], (-10.1, 4.7, -53.8), row[7]]
        self.assertEqual(route.north_lane(2500, inside, (18, 18)), (18, 22))

    def test_north_glide_distinguishes_inward_drift_from_the_historical_ascent(self):
        # Both recordings pass Y 4.05 during P1's pause. P2's direction differs.
        for start, end, mask in (
                ((9.645, 4.055, -50.224), (8.639, 4.052, -50.329), 22),  # 5unaauex
                ((8.217, 3.875, -50.783), (7.397, 4.044, -51.449), 18)):  # r2awrafy
            frames = {}
            for i in range(11):
                guest = tuple(a+(b-a)*i/10 for a, b in zip(start, end))
                frames[2350+i] = (16, 18, 32, 45, guest, (27.66, -.04, -53),
                                  (3.07, 7.26, -55.1), (9, 12), (0, 21))
            now = frames[2360]
            self.assertEqual(route.dodge_loop(2360, now, frames), (16, mask))
            self.assertEqual(route.dodge_loop(2360, now, frames, north_timing="early"), (16, 18))
            if mask == 22:
                for bad in (None, now[:8], (16, 2)+now[2:], now[:-1]+((0, 143),),
                            now[:7]+((9, 0), now[8]), now[:2]+(45,)+now[3:]):
                    history = frames.copy()
                    if bad:
                        history[2355] = bad
                    else:
                        del history[2355]
                    self.assertEqual(route.dodge_loop(2360, now, history), (16, 18))
                self.assertEqual(route.north_lane(2360, now, (16, 2), frames), (16, 2))
                self.assertEqual(route.north_lane(2360, now, (16, 33), frames), (16, 33))

    def test_glide_correction_stops_with_room_to_straighten_on_the_strip(self):
        for x, y, clip, expected in ((7, 4.6, 21, 22), (6.9, 4.65, 0, 22),
                                     (6.6, 4.8, 22, 22), (6.5, 4.91, 22, 18),
                                     (5.1, 4.35, 22, 18), (6.5, 4.35, 124, 18)):
            row = (18, 22, 32, 45, (x, y, -51.7), (25.77, .95, -53),
                   (2.61, 7.25, -55.1), (9, 12), (159, clip))
            self.assertEqual(route.dodge_loop(2380, row, {2380: row}), (18, expected))

    def test_north_guest_does_not_count_floor_height_or_a_fall_as_a_landing(self):
        def at(x, y, z, clip, mask=18, hp=12):
            return (18, mask, 32, 45, (x, y, z), (20, 3, -53), (-12, 4, -55.1),
                    (9, hp), (2, clip))
        failed = {t: at(20, 1, -55.1, 2, 6) for t in range(2247, 2294)}
        failed.update({2432: at(2.715, 3.62, -55.095, 22), 2453: at(2.5, 2.44, -56.42, 124),
                       2454: at(2.5, 2.44, -56.42, 143, hp=7), 2558: at(2.5, 2.44, -56.42, 0, hp=0)})
        self.assertEqual(route.north_guest(failed), dict(
            run_turn=2247, run_ticks=47, strip_height=dict(tick=2432, x=2.715, y=3.62),
            clip_143=2454, zero_hp=2558))
        frames = {2362: at(8.5, 4.05, -50.4, 21, 22)}
        for t, x, y in ((2416, 2.87, 4.66), (2565, -11.98, 2.29)):
            for k in range(t-3, t+3):
                frames[k] = at(x-.08*(k-t), y, -55.1+.067*max(0,t-k), 22 if k < t else 124)
        self.assertEqual(route.north_guest(frames), dict(
            glide_turn=2362, glide_ticks=1, strip_height=dict(tick=2416, x=2.87, y=4.66),
            strip_landing=2416, north_landing=2565))
        del frames[2417]
        self.assertNotIn("strip_landing", route.north_guest(frames))

    def test_bend_steering_uses_only_moving_p2_state_even_with_world_decoys(self):
        # A moving guardian, another Rayman model and P1 all cross the
        # correction window. Only STATE's second pose belongs to P2.
        for moving in (False, True):
            lines = []
            for t in range(2637, 2641):
                x = -18.17 + .13*(2640-t)
                lines.extend([f"ACTIVE {t} 3", f"KEYS {t} 18 2 0 0 0 0 0 0 5242880 131072",
                              f"STATE {t} {x} -2.4 -55.1 1 {x if moving else -18.17} -2.22 -55.1",
                              f"WORLD {t} 6 12 3 0 65539,rayman,YLT_RaymanModel,46,12,12,{x},-3,-55.1 "
                              f"31,Ray_Helic30,NIK_Ray_Helic30,43,0,0,{x},-4,-55.1 "
                              f"14,garde_tfeu,STN_fayagwod,46,32,45,{x},-2,-53"])
            stream = iter(lines)
            async def read():
                line = next(stream, None)
                if line is None:
                    raise EOFError
                return line
            frames = {}
            asyncio.run(route.probe.receive(route.SimpleNamespace(slot=2, receive=read), frames,
                                            route.probe.TARGETS["Helic_30"], include_primary=True, party_hp=True))
            row = frames[2640]
            self.assertEqual(row[4], (-18.17, -2.22, -55.1))
            self.assertEqual(route.north_bend(2640, row, frames, (18, 2)), (18, 6 if moving else 2))
            if moving:
                for bad in (None, row[:8], row[:7]+([6, 0], row[8]), row[:-1]+((2, 143),),
                            row[:4]+((-16, -2, -55.1),)+row[5:]):
                    history = frames.copy()
                    history[2638] = bad
                    self.assertEqual(route.north_bend(2640, row, history, (18, 2)), (18, 2))

    def test_guest_aligns_before_both_lips_without_changing_jump_or_fire(self):
        for tick, pose, clip, applied, requested, expected in (
                (2429, (3.40, 3.99, -55.1), 124, 18, 18, 22),  # tqjrfcjw
                (2448, (1.38, 3.75, -55.1), 2, 2, 2, 6),
                (2449, (1.22, 3.75, -55.1), 2, 6, 2, 2),
                (2584, (-11.53, 1.77, -55.1), 124, 18, 18, 22),  # a8pf_sd1
                (2640, (-18.17, -2.22, -55.1), 2, 2, 2, 6),
                (2656, (-20.20, -3.60, -55.1), 2, 6, 2, 2),
                (2681, (-22.14, -5.93, -56.37), 21, 18, 18, 18),
                (2690, (-24.5, -5.6, -51.4), 82, 18, 2, 6),
                (2416, (2.87, 4.66, -55.1), 124, 18, 18, 18),  # r2awrafy
                (2565, (-11.98, 2.29, -55.1), 124, 18, 18, 18),
                (2614, (-18.05, -.41, -55.1), 2, 2, 2, 2),
                (2678, (-26.06, -5.03, -50.25), 81, 2, 2, 2)):
            x, y, z = pose
            frames = {tick-i: (18, applied, 32, 45, (x+.1*i, y, z), (1, 6, -53),
                               (-23, -2, -52), (6, 12), (80, clip)) for i in range(4)}
            row = frames[tick]
            self.assertEqual(route.north_bend(tick, row, frames, (18, requested)), (18, expected))
            self.assertEqual(route.north_bend(tick, row, frames, (18, 33)), (18, 33))

    def test_guest_correction_continues_when_primary_stalls_or_dies(self):
        for tick, x, y, z, p1, hp in ((2496, -3.97, 2.01, -50.24, -2.67, 3),
                                    (2559, -9.09, 1.15, -53.69, -9.15, 0)):
            frames = {tick-i: (18, 18, 32, 45, (x+.08*i, y, z), (10, 5, -53),
                               (p1, 6.7, -51), (hp, 12), (127, 21)) for i in range(4)}
            row = frames[tick]
            self.assertEqual(route.north_lane(tick, row, (0, 18), frames), (0, 22))
            self.assertEqual(route.north_lane(tick, row, (0, 18), {tick: row}), (0, 18))

    def test_recovery_glide_times_from_primary_repress_not_guest_or_first_jump(self):
        def at(x, z, clip, held=2):
            return (held, 18, 32, 45, (12, 3, -52), (30, -2, -53), (x, 6.6, z), (6, 12), (clip, 127))
        frames = {2275: at(14.99, -54, 127), 2285: at(14.47, -55.1, 215)}
        for age in range(53):
            frames[2286+age] = at(14.38-.12*age, -55.1+min(4.8, .2*age),
                                  80 if age < 14 else 81, 18 if age < 27 else 2)
        for age, mask in ((39, 2), (51, 2), (52, 18)):
            t = 2286+age
            self.assertEqual(route.north_recovery(t, frames[t], frames, (18, 22)), (mask, 22))
        for missing in (2275, 2285, 2300):
            broken = frames.copy()
            del broken[missing]
            self.assertEqual(route.north_recovery(2325, frames[2325], broken, (18, 22)), (18, 22))

    def test_bend_dodge_only_advances_unprotected_primary(self):
        row = (2, 2, 32, 45, (-16, -.8, -55.1), (2, 6, -53), (-21.09, -.79, -55.1), (6, 12), (2, 2))
        self.assertEqual(route.north_recovery(2622, row, {2500: row}, (2, 6)), (18, 6))
        for frames in ({}, {2500: row[:7]+((9, 12), row[8])}):
            self.assertEqual(route.north_recovery(2622, row, frames, (2, 6)), (2, 6))

    def test_bend_progress_needs_a_real_lift_and_moving_guest_landing(self):
        def at(x, y, z, mask, clip):
            return (18, mask, 32, 45, (x, y, z), (-2, 6, -53), (-24, -3, -52),
                    (6, 12), (80, clip))
        frames = {2645+i: at(-22.32-.12*i, -2.78, -55.1+.2*max(i, 0),
                              2 if i < 0 else 18, 2 if i < 0 else 80) for i in range(-3, 5)}
        for i in range(-3, 3):
            frames[2762+i] = at(-32.05-.07*i, -9.16, -55.1-.067*min(i, 0), 18, 22 if i < 0 else 124)
        self.assertEqual(route.north_guest(frames), dict(bend_jump=2645, bend_landing=2762))
        frames[2645] = at(-22.14, -5.93, -56.37, 18, 21)
        frames[2761] = frames[2762]
        self.assertIsNone(route.north_guest(frames))

    def test_early_north_timing_is_trial_only_and_keeps_audited_probe_bounds(self):
        for timing in ("glide", "early"):
            def fake_probe():
                self.assertEqual(route.sys.argv[1:], ["--guardian-loop", "--input-audit"])
                for tick, guest, pose, primary, clip, early in (
                        (2226, 2, (25.41, -2, -55.1), (15.18, 5.64, -52.31), 124, 6),
                        (2293, 6, (17.32, 3.32, -55.1), (7.55, 7.03, -53.79), 2, 6),
                        (2226, 2, (25.17, -.98, -55.1), (15.5, 5.5, -53.5), 2, 2),
                        (2293, 6, (18.1, 4.7, -55.1), (7.55, 7.03, -53.79), 2, 2)):
                    row = (18, guest, 32, 45, pose, (35, -8, -53), primary, (9, 12), (21, clip))
                    self.assertEqual(route.probe.guardian_loop(tick, row, {tick: row}),
                                     (18, early if timing == "early" else 2))
                self.assertEqual(route.probe.SimpleNamespace(level="Helic_30", frames=3600).frames, 3600)
                return 1
            with patch.object(route.probe, "main", fake_probe):
                self.assertEqual(route.main(["--trial", "--north-timing", timing]), 1)
        with redirect_stderr(StringIO()), self.assertRaises(SystemExit):
            route.main(["--observed", "--north-timing", "early", "capture"])

    def test_western_dodge_only_changes_p1_in_the_measured_lane(self):
        approaching = (2, 2, 32, 45, (-53.1, -34.6, -55.1), (-38, -13, -53),
                       (-52.9, -34.2, -55.1), (6, 12))
        for t in (2975, 2982, 2994):
            self.assertEqual(route.western_dodge(t, approaching, (2, 33)), (18, 33))
        for t in (2974, 2995, 3010):
            self.assertEqual(route.western_dodge(t, approaching, (2, 2)), (2, 2))
        airborne = approaching[:6] + ((-53, -35, -53), (6, 12))
        self.assertEqual(route.western_dodge(2982, airborne, (2, 2)), (2, 2))
        self.assertEqual(route.western_dodge(2982, (18,) + airborne[1:], (2, 2)), (18, 2))
        self.assertEqual(route.western_dodge(2982, approaching[:-1]+((0, 12),), (2, 2)), (2, 2))

    def test_runway_brake_matches_both_r12_leads_but_not_historical_spacing(self):
        for t, px, gx, gy, gz, boss, applied, expected in (
                (2566, -14.32, -9.49, 2.11, -53.56, 8.22, 18, (16, 18)),  # 6y3o97vc
                (2549, -14.24, -8.72, 2.05, -52.76, 9.53, 22, (16, 22)),  # u0lt_yl2
                (2549, -14.27, -8.762, 2.117, -52.556, 9.466, 18, (16, 18)),  # i9lir7bq
                (2553, -14.22, -8.815, 2.023, -52.956, 9.348, 22, (16, 22)),  # q3scvyag
                (2545, -14.28, -10.41, 2.76, -53.89, 8.49, 18, (18, 18))):  # r2awrafy
            frames = {t-i: (18, applied, 32, 45, (gx+.075*i, gy, gz+.067*i), (boss, 7.4, -53),
                            (px+.13*i, 3, -55.1), (9, 12), (2, 22)) for i in range(4)}
            for timing in ("glide", "early"):
                self.assertEqual(route.dodge_loop(t, frames[t], frames, north_timing=timing), expected)
            for bad in (None, frames[t], frames[t][:7]+((9, 0), (2, 143))):
                broken = dict(frames)
                broken[t-1] = bad
                self.assertEqual(route.bend_spacing(t, frames[t], broken, (18, 22)), (18, 22))

    def test_runway_brake_carries_jump_only_until_gap_closes(self):
        def held(gx=-10, boss=7, key=16, clip=0, z=-55.1):
            return (key, 18, 32, 45, (gx, 1.8, -54.4), (boss, 7.5, -53),
                    (-14.65, 2.8, z), (9, 12), (clip, 22))
        for row, expected in ((held(), 16), (held(clip=159), 16), (held(clip=158), 16),
                              (held(-11.6), 18), (held(boss=5.3), 18),
                              (held(key=2), 18), (held(clip=128), 18), (held(z=-54), 18)):
            frames = {2575-i: held(row[4][0]+.08*i) for i in range(1, 4)}
            self.assertEqual(route.bend_spacing(2575, row, frames, (18, 22)), (expected, 22))
            self.assertEqual(route.bend_spacing(2575, row, frames, (2, 18)), (2, 18))
        crossing = (2, 2, 32, 45, (-53.1, -34.6, -55.1), (-38, -13, -53),
                    (-52.9, -34.2, -55.1), (9, 12), (2, 2))
        for brake, expected in ((held(), 18), (held(key=18), 2), (held(z=-54), 2)):
            self.assertEqual(route.western_dodge(3005, crossing, (2, 2), {2575: brake}), (expected, 2))

    def test_late_brake_survives_delivery_delay_and_releases_on_measured_spacing(self):
        # 6y3o97vc was already past guardian X 8.5 before P1 reached
        # the brake strip. Vary when the neutral stick actually arrives.
        for delay, release in ((1, 24), (2, 26), (4, 29)):
            frames = {}
            for i in range(-3, release+1):
                held = i >= delay
                x = -14.32-.137*min(i, delay)
                clip = (2, 159, 1, 158)[i-delay] if 0 <= i-delay < 4 else 0 if held else 2
                row = (16 if held else 18, 18, 32, 45,
                       (-9.49-.076*i, 2.11-.02*i, max(-55.1, -53.56-.067*i)),
                       (8.22-.1*i, 7.8, -53), (x, 2.91, -55.1), (6, 12), (clip, 22))
                t = 2566+i
                frames[t] = row
                if i >= 0:
                    expected = 16 if i < release else 18
                    self.assertEqual(route.bend_spacing(t, row, frames, (18, 18)), (expected, 18))

    def test_low_hp_return_from_brake_keeps_p1_grounded_then_dodges_after_landing(self):
        brake = (16, 18, 32, 45, (-10, 2, -54), (7, 7, -53), (-14.6, 2.8, -55.1),
                 (6, 12), (0, 22))
        bend = (2, 2, 32, 45, (-18.5, 0, -55.1), (0, 6, -53), (-21.1, -.8, -55.1),
                (6, 12), (2, 2))
        landing = (2, 10, 32, 45, (-46.4, -22.1, -55.1), (-28, -5, -53),
                   (-44.4, -19.65, -55.1), (3, 12), (215, 2))
        for key, jump, dodge in ((16, 2, 18), (18, 18, 2)):
            frames = {2500: bend, 2569: (key,)+brake[1:]}
            self.assertEqual(route.north_recovery(2642, bend, frames, (2, 6)), (jump, 6))
            self.assertEqual(route.western_dodge(2921, landing, (2, 10), frames), (dodge, 10))
            for bad in (landing[:7]+((6, 12), landing[8]), landing[:-1]+((128, 2),),
                        landing[:6]+((-44.4, -19.65, -54),)+landing[7:]):
                self.assertEqual(route.western_dodge(2921, bad, (2, 10), frames), (2, 10))

    def test_west_curve_uses_actual_guest_direction_when_the_rail_freezes(self):
        for t, x, y, dx, dy, mask, expected in (
                (2920, -46.816, -21.207, -.124, -.098, 2, 10),  # i9lir7bq
                (2960, -51.591, -25.312, -.124, -.098, 2, 8),   # q3scvyag
                (3000, -53.271, -37.083, -.003, -.158, 2, 2),  # r2awrafy
                (3000, -53.271, -37.083, -.018, -.157, 10, 10),
                (3100, -50.23, -52.32, .075, -.139, 2, 2),
                (3100, -50.23, -52.32, -.018, -.157, 10, 8)):
            frames = {t-i: (0, mask, 32, 45, (x-dx*i, y-dy*i, -55.104), (-38, -13, -53),
                            (-27.92, -5.46, -56), (0, 12), (0, 2)) for i in range(14)}
            row = frames[t]
            self.assertEqual(route.dodge_loop(t, row, frames), (0, expected))
            for requested in (1, 18, 33):
                self.assertEqual(route.west_lane(t, row, frames, (0, requested)), (0, requested))
            for invalid in (None, row, row[:7]+((0, 0), (0, 2)), row[:-1]+((0, 143),)):
                broken = dict(frames)
                broken[t-1] = invalid
                self.assertEqual(route.west_lane(t, row, broken, (0, 2)), (0, 2))

    def test_west_approach_reports_measured_press_and_guest_spring_rise(self):
        frames = {2628-i: (2 if i else 18, 2, 32, 45, (-20+.14*i, -1.44, -55.1),
                           (-.38, 6.18, -53), (-22.125+.13*i, -1.38, -55.1),
                           (6, 12), (2 if i else 80, 2)) for i in range(4)}
        for i in range(-1, 4):
            frames[3141+i] = (2, 1, 32, 45, (-46.94, -57.42, -55.248+.44*(i+1)),
                              (-53, -30, -53), (-47, -56, -55.1), (6, 12), (2, 159 if i < 0 else 4))
        report = route.west_approach(frames)
        self.assertEqual(report["p1_press"], dict(tick=2628, lead_x=2.12, guardian_x=-.38))
        self.assertEqual(report["p2_spring_lift"], 3141)
        del frames[3142]
        self.assertNotIn("p2_spring_lift", route.west_approach(frames))

    def test_frozen_axis_survives_short_alternating_applied_turns_only_while_moving(self):
        frames = {}
        for i in range(84):
            key = 10 if i < 14 or i//7 % 2 else 8
            frames[3044+i] = (0, key, 32, 45, (-52-.018*i, -36-.157*i, -55.1),
                              (-40, -18, -53), (-26, -4, -56), (0, 12), (143, 2))
        self.assertAlmostEqual(route.west_axis(3127, frames), -2.47, places=2)
        for bad in (None, frames[3099], frames[3100][:7]+((3, 12), (2, 2))):
            self.assertIsNone(route.west_axis(3127, {**frames, 3100: bad}))

    def test_western_turn_carries_measured_axis_through_delayed_lift_and_fire(self):
        def at(key, x, y, z, clip, hp=0):
            return (0, key, 32, 45, (x, y, z), (-57.34, -36.65, -53),
                    (-26.3, -4.3, -56.42), (hp, 12), (143, clip))
        for delay in (1, 3, 5):
            lip = 3203+delay
            frames = {lip-i: at(8, -47.37-.098*i, -57.4+.125*i, -55.1, 2) for i in range(17)}
            for i, mask in ((2, 8), (1, 8), (0, 4)):
                self.assertEqual(route.west_turn(lip-i, frames[lip-i], frames, (0, 1)), (0, mask))
            for i in range(1, delay+1):
                frames[lip+i] = at(4, -47.37+.05*i, -57.4-.03*i, -55.24, 159)
            lift = lip+delay+1
            for i in range(30):
                t = lift+i
                frames[t] = at(4 if i < 26 else 36, -47.37+.05*delay-.08*i, -57.4-.03*delay+.1*i,
                               -54.8+.45*i-.0028*i*i, 4 if i < 20 else 7 if i < 26 else 189)
            fire = lift+26
            for t, wanted, expected in ((lift, 1, 4), (fire-1, 33, 36), (fire, 33, 36),
                                        (fire+2, 18, 24), (fire+2, 2, 2)):
                self.assertEqual(route.west_turn(t, frames[t], frames, (0, wanted)), (0, expected))
            # Only the base controller can arm a western shot, after
            # the eastern HP loss and P2's own fire input.
            self.assertEqual(route.dodge_loop(fire-1, frames[fire-1], frames), (0, 2))
            east = (0, 33, 45, 45, (39, -14, -38), (*route.probe.ANCHOR, -53),
                    (40, -15, -38), (9, 12), (7, 189))
            history = {1966: east, 1967: east[:2]+(32,)+east[3:], **frames}
            self.assertEqual(route.dodge_loop(fire-1, frames[fire-1], history), (0, 36))
            report = route.west_approach(history)
            self.assertEqual(report["p2_spring_lift"], lift)
            self.assertEqual(report["p2_fire_press"]["tick"], fire)
            self.assertEqual(report["p2_fire_press"]["heading"], 129)
            for k, bad in ((lip-2, None), (lip-3, frames[lip-4]), (lift+1, None),
                           (lift+5, frames[lift+5][:-1]+((0, 143),))):
                broken = history.copy()
                broken[k] = bad
                self.assertEqual(route.west_turn(fire, frames[fire], broken, (0, 33)), (0, 33))

    def test_return_to_missed_spring_only_after_confirmed_grounded_retreat(self):
        frames = {t: (2, 1, 32, 45, (-47, -57.25 + .04*t, -55.1), (-53, -31, -53),
                      (-47, -56, -55.1), (3, 12)) for t in range(23)}
        now = frames[22]
        self.assertEqual(route.continuation(22, now, frames, (18, 1)), (18, 2))
        for missing in (0, 5, 21):
            trial = frames.copy()
            del trial[missing]
            self.assertEqual(route.continuation(22, now, trial, (18, 1)), (18, 1))
        frames[10] = now[:4] + ((-47, -57.4, -54.7),) + now[5:]
        self.assertEqual(route.continuation(22, now, frames, (18, 1)), (18, 1))
        self.assertEqual(route.continuation(22, now, frames, (18, 33)), (18, 33))
        self.assertEqual(route.continuation(22, (2, 1, 6) + now[3:], frames, (18, 33)), (0, 0))

    def test_living_party_exit_checks_actual_next_visit_and_both_peers(self):
        boundary = dict(event="EXIT", target="mapmonde", tick=7)
        visit = dict(boundary=boundary, controller_bits=[dict(frame=6)], retired=[])
        ending = dict(positive_hp_removal=5)
        hits = [dict(tick=t, after=hp) for t, hp in [(2, 32), (3, 19), (4, 6)]]
        arrival = {"8": [0, 0, 2, 2, [1, 2, 3], [4, 5, 6]]}
        calls = ["Helic_30 7 13 1 eProc_ChangeMap -1"]
        world = []
        for t in range(1, 9):
            body = ("14,garde_tfeu,STN_fayagwod,46,%d,45,1,1,1" % (58-t*13) if t <= 4 else
                    "12,World,LevelMapmonde,14,2,2,4,5,6" if t == 8 else "3,World,GlobalActorMode,46,0,0,0,0,0")
            world.extend([f"STATE {t} 0 0 0 1 1 2 3", f"OWNERS {t} 1 2 0 0", f"LIFE {t} 0 0",
                          f"WORLD {t} 3 12 1 0 {body}"])
        inputs = dict(visit=visit, destination="Mapmonde", ending=ending, arrivals=[arrival, arrival],
                      world=world, calls=calls, hits=hits)
        self.assertEqual(route.party_transfer(**inputs),
                         dict(exit_tick=7, arrival_tick=8, actor=13, destination="Mapmonde"))
        staged = [row.replace("WORLD 8 3 12","WORLD 8 0 0") for row in world] + ["MAXHP 8 0 0"]
        staged_inputs = dict(inputs,world=staged)
        self.assertIsNone(route.party_transfer(**staged_inputs))
        self.assertTrue(route.party_transfer(**staged_inputs,include_staged=True)["staged_arrival"])
        for invalid in [staged[:-1],staged[:-1]+["MAXHP 8 30 30"],
                        [s.replace("LIFE 8 0","LIFE 8 1") for s in staged],
                        [s.replace("WORLD 7 3 12","WORLD 7 0 0") for s in staged]]:
            self.assertIsNone(route.party_transfer(**dict(inputs,world=invalid),include_staged=True))
        tagged = {"8": arrival["8"] + [["11", "World", "LevelPoloc_30"]]}
        cinematic = dict(inputs, destination="Poloc_30",
                         visit=dict(visit, boundary=dict(boundary, target="poloc_30")),
                         arrivals=[tagged, tagged], calls=["Helic_30 7 27 1 eProc_ChangeMap -1"],
                         world=[row.replace("12,World,LevelMapmonde","11,World,LevelPoloc_30")
                                for row in world])
        self.assertEqual(route.party_transfer(**cinematic),
                         dict(exit_tick=7, arrival_tick=8, actor=27, destination="Poloc_30"))
        # The surveyed first Poloc_30 WORLD has no LevelPoloc_30 actor.
        cast = {"8": [0, 0, 0, 0, [1, 2, 3], [4, 5, 6], ["14", "cine_poloc2", "NIK_cine_poloc2"]]}
        published = dict(cinematic, arrivals=[cast, cast], world=[
            row.replace("11,World,LevelPoloc_30,14,2,2", "14,cine_poloc2,NIK_cine_poloc2,8,0,0")
            for row in cinematic["world"]])
        self.assertEqual(route.party_transfer(**published), route.party_transfer(**cinematic))
        for invalid in (["KEYS 8 0 1"]+published["world"],
                        ["OWNERS"]+published["world"],
                        [s.replace("STATE 7 0 0 0 1 1 2 3", "STATE 7 0 0 0 1") for s in published["world"]],
                        [s.replace("14,cine_poloc2", "13,cine_poloc2") for s in published["world"]],
                        [s.replace("WORLD 8 3 12", "WORLD 8 3 0") for s in published["world"]]):
            self.assertIsNone(route.party_transfer(**dict(published, world=invalid)))
        for field in ("destination", "visit", "arrivals", "calls", "world"):
            self.assertIsNone(route.party_transfer(**dict(cinematic, **{field: inputs[field]})))
        for request in ("27 1 eProc_ChangeMapNoAutosave", "31 1 eProc_ChangeMap", "27 2 eProc_ChangeMap"):
            self.assertIsNone(route.party_transfer(**dict(cinematic, calls=[f"Helic_30 7 {request} -1"])))
        for change in (dict(visit=dict(visit, boundary=dict(boundary, event="TEST_EXIT"))),
                       dict(visit=dict(visit, controller_bits=[])), dict(destination="Helic_30"),
                       dict(calls=[]), dict(calls=calls*2), dict(ending=dict(positive_hp_removal=None)),
                       dict(arrivals=[arrival, {}]), dict(world=world[1:]), dict(world=world+world)):
            self.assertIsNone(route.party_transfer(**dict(inputs, **change)))
        for old, new in (("LIFE 4 0", "LIFE 4 1"), ("WORLD 6 3", "WORLD 6 0"),
                         ("OWNERS 7 1 2", "OWNERS 7 1 3"), ("LevelMapmonde", "Other"),
                         (",4,5,6", ",4,5,7"), (",19,45", ",21,45")):
            broken = [row.replace(old,new) for row in world]
            self.assertIsNone(route.party_transfer(**dict(inputs, world=broken)))

    def test_replay_requires_real_release_playback_and_immediate_two_peer_poloc_arrival(self):
        from campaign import test_guardian_progress as fixture

        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            trace = fixture.RELEASED.replace(b"17 1 0\n", b"17 3 0\n")
            impacts = []
            peers = {}
            for actor, fall, contact, tick, before in ((17, 4, 5, 6, 45), (16, 8, 9, 9, 32), (17, 10, 11, 11, 19)):
                pos = trace.index(f"EDGE {tick} Helic_30 14".encode())
                trace = (trace[:pos] + f"EDGE {fall} Helic_30 {actor} 13 15 0 2 3\n"
                         f"EDGE {contact} Helic_30 {actor} 13 15 0 3 5\n".encode() + trace[pos:])
                impacts += [f"IMPACT Helic_30 {fall} {actor} 13 15 FALL 10 2 1",
                            f"IMPACT Helic_30 {contact} 14 11 13 DROP 29 2 1"]
                anchor = route.probe.ANCHOR if actor == 17 else route.probe.WEST_ANCHOR
                for t in range(fall, tick+1):
                    peers[t] = [0, 33 if t == fall else 0, before-13*(t == tick), 45,
                                (0, 0, 0), (*anchor, -53), (0, 0, 0), (10, 10)]
            outro = (b"EDGE 41 Helic_30 25 16 20 0 1 6\nEDGE 42 Helic_30 27 18 22 0 1 2\n"
                     b"EDGE 43 Helic_30 25 16 20 0 6 4\nEDGE 43 Helic_30 1 0 0 1 4 14\n"
                     b"AUTO 43 SCENE 25 99\nBOUNDARY 80 EXIT poloc_30 0\n")
            world = []
            for line in fixture.fade_world(key_tick=35).decode().splitlines():
                kind, stamp, *_ = line.split()
                t = int(stamp)
                if kind == "SCENE" and t >= 43:
                    line = f"SCENE {t} 99"
                if kind == "STATE" and 38 <= t <= 42:
                    world.append(f"KEYS {t} 0 9")
                    line = f"STATE {t} 31 -6 -55.1 1 -4 {-74.3-.1*(t-38)} -91"
                world.append(line)
            world += ["OWNERS 81 1 2 0 0", "LIFE 81 0 0", "KEYS 81 0 0", "STATE 81 0 0 0 1 1 2 3",
                      "WORLD 81 10 10 1 0 14,cine_poloc2,NIK_cine_poloc2,8,0,0,4,5,6"]
            arrival = {81: [0, 0, 0, 0, [1, 2, 3], [4, 5, 6], route.POLOC_CAST]}
            (root/"a.trace").write_bytes(trace+outro)
            (root/"a.trace.ai").write_text("\n".join(fixture.FADE + ["Helic_30 80 27 1 eProc_ChangeMap -1"]))
            (root/"combat.log").write_text("\n".join(fixture.THREE))
            (root/"impact.log").write_text("\n".join(impacts))
            (root/"peers.json").write_text(json.dumps([peers, peers]))
            (root/"session.world.log").write_text("\n".join(world))
            (root/"b.trace").write_bytes(b"VISIT 1 Poloc_30\n")
            (root/"guardian-arrivals.json").write_text(json.dumps([arrival, arrival]))
            result = route.replay(root, measured=True)
            self.assertTrue(result["three_credited_hits"])
            post = result["handback"]
            self.assertEqual(post["terminal"], 37, post)
            self.assertEqual(post["release"]["frame"], 38)
            self.assertIsNone(post["spectator_return"])
            self.assertEqual(post["approach"]["P2"]["first_direction"], 38)
            self.assertEqual(post["approach"]["P2"]["moving_under_input"], 39)
            self.assertEqual(post["approach"]["P2"]["shaft_bounds"], 38)
            self.assertEqual(post["approach"]["P2"]["lower_bounds"], 41)
            self.assertNotIn("shaft_bounds", post["approach"]["P1"])
            self.assertEqual(post["playback"], dict(frame=43, token=99))
            self.assertEqual(result["party_transfer"], dict(exit_tick=80, actor=27, arrival_tick=81,
                                                           destination="Poloc_30"))
            for name, old, new in (("a.trace", b"RELEASE 38 1159 17 3 0\n", b""),
                                   ("a.trace", b"80 EXIT", b"80 TEST_EXIT"),
                                   ("a.trace", b"AUTO 43 SCENE 25 99\n", b""),
                                   ("a.trace.ai", b"80 27", b"80 31"),
                                   ("session.world.log", b"EGATE 38 0", b"EGATE 38 1"),
                                   ("session.world.log", b"OWNERS 81 1 2", b"OWNERS 81 1 3"),
                                   ("b.trace", b"Poloc_30", b"Helic_30"),
                                   ("guardian-arrivals.json", b'"81"', b'"82"'),
                                   ("impact.log", b"DROP 29 2", b"DROP 29 1")):
                path = root/name
                saved = path.read_bytes()
                self.assertIn(old, saved)
                path.write_bytes(saved.replace(old, new, 1))
                denied = route.replay(root, measured=True)
                self.assertIsNone(denied["party_transfer"], name)
                self.assertEqual(denied["three_credited_hits"], name != "impact.log")
                path.write_bytes(saved)

    def test_solo_token_release_does_not_replace_native_spectator_placement(self):
        from campaign import test_guardian_progress as fixture

        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            world = root/"session.world.log"
            world.write_bytes(fixture.fade_world(dead_until=40, key_tick=35))
            (root/"a.trace").write_bytes(fixture.RELEASED)
            (root/"a.trace.ai").write_text("\n".join(fixture.FADE))
            (root/"combat.log").write_text("\n".join(fixture.THREE))
            hits = fixture.native()["confirmed_hits"]
            ending = dict(positive_hp_removal=35)
            for placement in ("", "LIFE 39 0 0 1 1 2", "LIFE 40 0 0 1 1 2"):
                (root/"a.life.log").write_text("DEATH 5 2\n"+placement)
                post = route.handback(root, world, hits, ending)
                self.assertEqual(post["release"]["fighters"], 1)
                self.assertEqual(bool(post["spectator_return"]), placement.startswith("LIFE 40"))
                self.assertFalse(post["scripted_exit"])

    def test_extended_receiver_records_real_destination_samples(self):
        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            def fake_probe():
                opts = route.probe.SimpleNamespace(level="Helic_30", frames=3600, trace_dir=root)
                self.assertEqual(opts.frames, 9000)
                for seat in (1, 2):
                    lines = iter(["ACTIVE 8 3", "KEYS 8 0 0", "STATE 8 0 0 0 1 1 2 3",
                                  "WORLD 8 3 12 1 0 12,World,LevelMapmonde,14,2,2,4,5,6",
                                  "ACTIVE 9 3", "KEYS 9 0 0", "STATE 9 0 0 0 1 1 2 3",
                                  "WORLD 9 3 12 1 0 11,World,LevelPoloc_30,14,2,2,4,5,6",
                                  "ACTIVE 10 3", "KEYS 10 0 0", "STATE 10 0 0 0 1 1 2 3",
                                  "WORLD 10 3 12 1 0 14,cine_poloc2,NIK_cine_poloc2,8,0,0,4,5,6"])
                    async def read():
                        line = next(lines, None)
                        if line is None:
                            raise EOFError
                        return line
                    peer = route.SimpleNamespace(slot=seat, receive=read)
                    asyncio.run(route.probe.receive(peer, {}, route.probe.TARGETS["Helic_30"], None))
                    self.assertEqual(route.probe.guardian_loop(1360, sample()), (0, 0))
                return 0
            with patch.object(route.probe, "main", fake_probe), patch.object(
                    route, "replay", return_value={"party_transfer": None}), patch("builtins.print"):
                self.assertEqual(route.main(["--trial", "--extended", "--require-exit"]), 1)
            arrivals = json.loads((root / "guardian-arrivals.json").read_text())
            self.assertEqual(arrivals[0], arrivals[1])
            self.assertEqual(arrivals[0]["8"], [0, 0, 2, 2, [1, 2, 3], [4, 5, 6]])
            self.assertEqual(arrivals[0]["9"], arrivals[0]["8"] + [["11", "World", "LevelPoloc_30"]])
            self.assertEqual(arrivals[0]["10"], [0, 0, 0, 0, [1, 2, 3], [4, 5, 6], list(route.POLOC_CAST)])
            self.assertEqual(route.read_peers(root/"guardian-arrivals.json", arrivals=True), arrivals)

    def test_extended_steering_survives_unpublication_but_stops_on_scene_or_stale_pose(self):
        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            def fake_probe():
                route.probe.SimpleNamespace(level="Helic_30", frames=3600, trace_dir=root)
                frames = {}
                subscriptions = []
                body = "14,garde_tfeu,STN_fayagwod,43,6,45,47,-26,-53"
                camera = "28,GenCamera,SUN_Cam_Distanc,14,0,0,-7,-43,-91"
                lines = []
                for t, actor, y in ((4968, body.replace("43,6,", "46,19,"), -16),
                                    (4969, body, -16), (5234, body, -16),
                                    (5235, camera, -62), (5236, camera, -62),
                                    (5237, camera, -62), (5238, camera, -62),
                                    (5239, camera, -81)):
                    lines.extend([f"SCENE {t} {int(t==5236)}", f"EGATE {t} {int(t==5237)}",
                                  f"ACTIVE {t} 3", f"KEYS {t} 0 {33 if t==4968 else 0} 0 0 0 0 0 0 0 0"])
                    if t != 5238:
                        x, z = (44, -55.1) if y == -16 else (-4, -91)
                        lines.append(f"STATE {t} 31 -6 -55.1 1 {x} {y} {z}")
                    lines.append(f"WORLD {t} 0 30 1 0 {actor}")
                stream = iter(lines)
                expected = iter([(0, 8), (0, 9), (0, 0), (0, 0), (0, 0), (0, 0)])
                async def read():
                    line = next(stream, None)
                    if line is None or line.startswith("SCENE 523") and not line.startswith("SCENE 5234"):
                        t = next(reversed(frames))
                        self.assertEqual(route.probe.guardian_loop(t, frames[t], frames), next(expected))
                    if line is None:
                        raise EOFError
                    return line
                peer = route.SimpleNamespace(slot=2, receive=read, writer=route.SimpleNamespace(write=subscriptions.append))
                asyncio.run(route.probe.receive(peer, frames, route.probe.TARGETS["Helic_30"], None,
                                                include_primary=True, party_hp=True))
                self.assertEqual(list(frames), [4968, 4969, 5234])
                self.assertEqual(subscriptions, [b"SCENES\nGATES\n"])
                return 0
            with patch.object(route.probe, "main", fake_probe), patch.object(
                    route, "replay", return_value={"party_transfer": None}), patch("builtins.print"):
                self.assertEqual(route.main(["--trial", "--extended", "--require-exit"]), 1)

    def test_native_countdown_and_removal_are_independent_of_kill_credit(self):
        hits = [dict(life=1, owner=0, tick=100*i, fall=100*i-20, damage_branch=True,
                     operands=dict(self_custom_bit=29, integer_equalities=[(i, 3, i == 3)]),
                     edge=(2, 7 if i == 3 else 5), before=58-13*i, after=45-13*i, maximum=45)
                for i in range(1, 4)]
        removal = dict(frame=350, actor=14, family=11, model=13, hp=6, maximum=45)
        visit = dict(rows=[], boundary=None, removed=[removal])
        calls = ["Helic_30 %d 14 3 eProc_SetTransparency -1" % t for t in range(302, 351, 2)]
        calls += ["Helic_30 350 14 4 eProc_KillPerso -1",
                  "Helic_30 350 14 4 eProc_SetBooleanInArray -1",
                  "Helic_30 350 14 4 eProc_KillPerso -1"]
        report = route.scripted_ending(hits, visit, calls)
        self.assertEqual(report, dict(counts=[1, 2, 3], third_branch=300,
                                      transparency_updates=25, positive_hp_removal=350))
        self.assertFalse(route.three_credited_hits(hits, []))
        for changes in [dict(removed=[]), dict(removed=[removal, removal]),
                        dict(removed=[dict(removal, hp=7)]), dict(removed=[dict(removal, actor=13)]),
                        dict(boundary=dict(tick=349, event="WIPE")),
                        dict(rows=[(0, 330, ("Helic_30", 14, 11, 13, 0, 7, 2))])]:
            report = route.scripted_ending(hits, dict(visit, **changes), calls)
            self.assertEqual(report["third_branch"], 300)
            self.assertIsNone(report["positive_hp_removal"])
        for wrong in [[], calls[1:], calls[:-1], calls[:-2], calls[:1]+calls,
                      calls[:-2]+calls[-2:][::-1], calls[:-1]+[calls[-1].replace("14", "13")]]:
            self.assertIsNone(route.scripted_ending(hits, visit, wrong)["positive_hp_removal"])
        for changes in [dict(operands=None), dict(damage_branch=False), dict(life=2),
                        dict(edge=(2, 5)), dict(after=0), dict(fall=200),
                        dict(operands=dict(self_custom_bit=29, integer_equalities=[(3, 3, False)]))]:
            bad = hits[:2] + [dict(hits[-1], **changes)]
            report = route.scripted_ending(bad, visit, calls)
            self.assertIsNone(report["third_branch"])
            self.assertIsNone(report["positive_hp_removal"])

    def test_western_turn_waits_for_spring_lip_and_preserves_a_turn_in_progress(self):
        approach = (2, 2, 32, 45, (-47.23, -56.89, -55.1), (-52.58, -28.66, -53),
                    (-48, -54, -55.1), (3, 12))
        frames = {3128: approach}
        self.assertEqual(route.continuation(3128, approach, frames, (18, 1)), (18, 2))
        late = approach[:5] + ((-55, -34, -53),) + approach[6:]
        self.assertEqual(route.continuation(3160, late, frames, (18, 1)), (18, 2))
        self.assertEqual(route.continuation(3160, late, frames, (18, 33)), (18, 33))
        for seat, pos in [(2, (-47, -57.13, -55.14)), (1, approach[4]), (2, (-47, -56, -54))]:
            row = (2, seat, 32, 45, pos) + approach[5:]
            self.assertEqual(route.continuation(3128, row, frames, (18, 1)), (18, 1))

    def test_return_milestones_require_actual_clips_and_stop_at_capture(self):
        hits = [dict(actor=16, fall=3208, tick=3243, after=19)]
        row = [18, 18, 32, 45, (-52, -51, -38), (-58, -38, -53), (-42, -63, -38), (3, 12)]
        frames = {3214: row + [(7, 189)], 3222: row + [(21, 210)], 3284: row + [(22, 143)]}
        frames[3460] = [2, 2, 19, 45, (-39, -68, -55.1), (-54, -60, -53),
                        (-26, -82, -55.1), (3, 12), (124, 124)]
        self.assertIsNone(route.western_return(frames, []))
        self.assertEqual(route.western_return(frames, hits), dict(
            P1=dict(turn=3214, glide=3222, south_floor=3460),
            P2=dict(turn=3214, glide=3222, clip_143=3284)))

    def test_western_shot_reverses_before_catch_then_rearms_only_on_real_loss(self):
        approach = (2, 33, 32, 45, (-53, -51, -37), (-58, -38.4, -53),
                    (-42, -63, -38), (3, 12))
        frames = {3214: approach}
        self.assertEqual(route.dodge_loop(3214, approach, frames), (18, 18))
        idle = (2, 1) + approach[2:]
        self.assertEqual(route.continuation(3214, idle, {3214: idle}, (2, 1)), (2, 1))
        frames[3242] = idle
        frames[3243] = (2, 2, 19, 45, (-52, -52, -38), (-57, -42, -53),
                        (-41, -64, -39), (3, 12))
        self.assertEqual(route.dodge_loop(3243, frames[3243], frames), (18, 18))
        east = (2, 2, 19, 45, (39, -13, -38), (45.4, -31, -53), (34, -9, -42), (3, 12))
        frames[4550] = east
        self.assertEqual(route.dodge_loop(4550, east, frames), (2, 33))
        self.assertEqual(route.dodge_loop(4550, east[:-1]+((3, 0),), frames), (2, 0))
        for missing in (3214, 3242, 3243):
            trial = frames.copy()
            del trial[missing]
            self.assertEqual(route.continuation(4550, east, trial, (2, 2)), (2, 2))

    def test_r2awrafy_return_turns_on_low_lift_and_fires_only_above_the_pad(self):
        shot = (2, 33, 32, 45, (-52, -52, -37), (-58, -38, -53), (-42, -64, -38), (6, 12), (6, 190))
        west = (18, 18, 32, 45, (-52, -52, -38), (-57.6, -41.47, -53), (-41, -66, -38), (6, 12), (21, 24))
        frames = {3211: shot, 3238: west, 3239: west[:2]+(19,)+west[3:]}
        approach = (2, 2, 19, 45, (48.26, -24.78, -55.1), (55.50, -50.78, -53),
                    (49.04, -25.88, -55.1), (3, 12), (2, 2))
        turn = (2, 2, 19, 45, (38.83, -14.10, -54.58), (52.324, -38.6234, -53),
                (41.11, -16.34, -55.1), (3, 12), (215, 4))
        rising = (2, 1, 19, 45, (39.30, -13.85, -43.29), (50.85, -34.4, -53),
                  (37.75, -12.85, -49.69), (3, 12), (4, 7))
        fire = (2, 1, 19, 45, (42.31, -15.98, -37.98), (49.3815, -30.8343, -53),
                (35.1, -10.1, -41.15), (3, 12), (7, 6))
        for tick, row, expected in ((4775, approach, (18, 2)), (4865, turn, (2, 1)),
                                    (4897, rising, (2, 1)), (4926, fire, (2, 33))):
            frames[tick] = row
            self.assertEqual(route.dodge_loop(tick, row, frames), expected)
        drift = approach[:4] + ((52, -24.78, -55.1),) + approach[5:]
        self.assertEqual(route.dodge_loop(4775, drift, frames), (18, 10))
        missed = fire[:4] + ((49, -15.53, -55.1),) + fire[5:]
        self.assertEqual(route.dodge_loop(4926, missed, frames), (2, 10))
        del frames[4897]
        self.assertEqual(route.dodge_loop(4926, fire, frames), (2, 2))
        del frames[3211]
        self.assertEqual(route.dodge_loop(4775, drift, frames), (2, 2))

    def test_regroup_leaves_lingering_fire_after_failed_dodge(self):
        shot = (2, 33, 32, 45, (-53,-51,-37), (-58,-38.4,-53), (-42,-63,-38), (6,12))
        landing = (2, 2, 19, 45, (-52,-52,-38), (-57,-42,-53), (-41,-64,-39), (6,12))
        wait = (2, 2, 19, 45, (-10.3,-93,-55.1), (-35,-74,-53), (-1.5,-98.5,-55.1), (3,12))
        frames = {3242: shot, 3243: landing, 3650: landing, 3750: wait}
        self.assertEqual(route.continuation(3809, wait, frames, (2,2))[0], 2)
        early = {**frames, 3440: landing, 3650: wait}
        self.assertEqual(route.continuation(3752, wait, early, (2,2))[0], 2)
        self.assertEqual(route.next_lap((-25.8, -82, -55.1), True), 18)
        self.assertEqual(route.next_lap((-25.8, -82, -55.1), False), 2)
        for tick, row, change in (
                (3809, wait, {3650: wait}), (3809, wait, {3750: None}),
                (3809, wait[:4] + ((-10.6,-93,-55.1),) + wait[5:], {}),
                (3809, wait[:-1] + ((0,12),), {}), (3900, wait, {})):
            trial = {k:v for k,v in {**frames, **change}.items() if v}
            self.assertEqual(route.continuation(tick, row, trial, (2,2))[0], 0)

    def test_low_hp_regroup_requires_earned_west_hit_and_moving_guest(self):
        # u0lt_yl2 had 3 HP *before* the return. There is no new HP
        # loss at 3750 to trigger the older escape.
        west = (18, 18, 19, 45, (-51.58, -53.75, -37.5), (-57.59, -41.4, -53),
                (-41.24, -65.16, -39.4), (3, 12), (21, 24))
        wait = (0, 6, 19, 45, (-10.478, -92.626, -55.1), (-29.227, -79.711, -53),
                (-1.256, -98.136, -55.1), (3, 12), (0, 2))
        frames = {3251: (2, 33, 32)+west[3:], 3290: west[:2]+(32,)+west[3:], 3291: west}
        for i in range(4):
            frames[3804-i] = wait[:4]+((-10.478-.117*i, -92.626+.107*i, -55.1),)+wait[5:]
        self.assertEqual(route.dodge_loop(3804, wait, frames), (16, 6))
        for k in (3251, 3290, 3291, 3802):
            history = frames.copy()
            del history[k]
            self.assertNotEqual(route.dodge_loop(3804, wait, history)[0], 16)
        for k, bad in ((3803, wait), (3802, wait[:-1]+((0, 143),)),
                       (3291, west[:7]+((6, 12), west[8])),
                       (3804, wait[:7]+((0, 12), wait[8])),
                       (3804, wait[:-1]+((128, 2),))):
            history = frames.copy()
            history[k] = bad
            self.assertNotEqual(route.dodge_loop(3804, history[3804], history)[0], 16)

    def test_regroup_glide_uses_applied_neutral_press_release_and_real_p1_lift(self):
        def at(age, key, z, clip):
            return (key, 6, 19, 45, (-10+.115*age, -93-.08*age, -55.1),
                    (-29+.1*age, -80, -53), (-1.26, -98.14, z), (3, 12), (clip, 2))
        # Command requested at 3804, applied three ticks later.
        frames = {3807+i: at(i, 0, -55.1, 0) for i in range(-4, 0)}
        for i in range(36):
            frames[3807+i] = at(i, 16 if i < 21 else 0, -55.1+min(.2*i, 4.9),
                                4 if i < 20 else 7 if i < 23 else 6)
        frames[3843] = at(36, 18, -50.2, 21)
        def command(age):
            t = 3807+age
            return route.regroup_dodge(t, frames[t], frames, frames[3804], 2)
        for age, expected in ((19, 16), (20, 0), (32, 0), (33, 18), (36, 18)):
            self.assertEqual(command(age), expected)
        for bad in (at(33, 16, -50.2, 6), at(33, 0, -55.1, 6), at(33, 0, -50.2, 127)):
            frames[3840] = bad
            self.assertNotEqual(command(33), 18)
        del frames[3820]
        self.assertNotEqual(command(35), 18)

    def test_south_runway_corrects_r13_drift_and_preserves_three_hit_jump_edges(self):
        for t, x, y, z, applied, clip, requested, expected in (
                (3881, -.97, -97.63, -55.1, 2, 2, 22, 18),
                (3953, 8.04, -99.44, -55.1, 2, 215, 2, 10),
                (4061, 22.0, -97.24, -51.2, 26, 82, 2, 10),
                (4100, 25.41, -96.49, -51.32, 22, 21, 22, 26),
                (4200, 35.19, -98.36, -55.1, 2, 0, 2, 10),
                (4223, 38.03, -98.81, -56.42, 2, 6, 2, 2),
                (4098, 24.12, -94.75, -50.24, 18, 21, 22, 22),
                (4176, 30.02, -93.41, -55.1, 18, 124, 18, 18),
                (4213, 34.02, -90.83, -55.1, 18, 2, 2, 2),
                (4260, 40.1, -86.59, -55.1, 2, 2, 18, 18)):
            frames = {t-i: (0, applied, 19, 45, (x-.1*i, y, z), (8, -98, -53),
                            (-1.26, -98.14, -55.1), (0, 12), (143, clip)) for i in range(4)}
            row = frames[t]
            self.assertEqual(route.south_runway(t, row, frames, requested), expected)
            self.assertEqual(route.south_runway(t, row, frames, 33), 33)
            frames[t-1] = row
            self.assertEqual(route.south_runway(t, row, frames, requested), requested)

    def test_third_spring_uses_return_line_and_distinguishes_pad_from_vertical_jump(self):
        for x, expected in ((50.8, 6), (51.97, 2), (53.3, 10)):
            frames = {4735-i: (2, 2, 19, 45, (x+.08*i, -30-.12*i, -55.1), (57, -56, -53),
                               (52.7, -31, -55.1), (3, 12), (2, 2)) for i in range(4)}
            self.assertEqual(route.east_spring(4735, frames[4735], frames, (2, 2), first=False),
                             (2, expected))
        hits = [dict(actor=16, fall=3208, tick=3239, after=19)]
        for speed in (.2, .44):
            frames = {4864+i: (2, 2, 19, 45, (38.94-.1*i, -14.21+.1*i, -55.03+speed*i),
                               (52, -38, -53), (41, -16, -55.1), (3, 12), (215, 4)) for i in range(4)}
            seen = route.western_return(frames, hits)["P2"]
            self.assertEqual(seen.get("east_lift"), 4864 if speed == .44 else None)
            self.assertNotIn("east_fire_request", seen)

    def test_return_fireball_before_eastern_glide(self):
        for x, primary, guest in [(38.6,2,2), (39.1,18,2), (40.2,18,18),
                                  (42.5,2,2), (43.3,26,26)]:
            pose = (x, -87.2 if x < 41 else -84.3, -55.1 if x < 41 else -50.5)
            self.assertEqual(route.next_lap(pose, True), primary)
            self.assertEqual(route.next_lap(pose, False), guest)

    def test_southern_return_steers_from_each_pose(self):
        for pose, expected in [((-23, -83, -48), 18), ((-1.1, -98, -55), 2),
                               ((0, -98, -55), 18), ((20, -96, -55), 18),
                               ((22, -96, -51), 2), ((25, -95, -51), 22),
                               ((44, -78, -55.1), 10), ((48, -75, -55), 18)]:
            self.assertEqual(route.next_lap(pose, False), expected)

    def test_extended_verdict_rejects_mixed_lives_gaps_and_wrong_credit(self):
        hits = [dict(actor=a, life=1, tick=t, fall=t-25, before=b, after=b-13, maximum=45)
                for a, t, b in ((17, 1965, 45), (16, 3243, 32), (17, 4567, 19))]
        credit = [dict(actor=h["actor"], tick=h["tick"], owner=2) for h in hits]
        self.assertTrue(route.three_credited_hits(hits, credit))
        for changed in [dict(life=2), dict(actor=16), dict(fall=3243), dict(after=0),
                        dict(before=32), dict(maximum=30)]:
            bad = hits[:2] + [{**hits[2], **changed}]
            self.assertFalse(route.three_credited_hits(bad, credit))
        self.assertFalse(route.three_credited_hits(hits[:2], credit[:2]))
        self.assertFalse(route.three_credited_hits(hits, credit[:2]))
        self.assertFalse(route.three_credited_hits(hits, credit[:2] + [dict(credit[2], owner=1)]))

    def test_extended_trial_records_empty_arrivals_and_independent_verdict(self):
        for code, hits, exit_required, expected in ((0, False, False, 1), (0, True, False, 0),
                                                    (1, True, False, 1), (0, True, True, 1)):
            with TemporaryDirectory() as temp:
                root = route.Path(temp)
                def fake_probe():
                    opts = route.probe.SimpleNamespace(level="Helic_30", frames=3600, trace_dir=root)
                    self.assertEqual(opts.frames, 9000 if exit_required else 5400)
                    self.assertEqual(route.probe.SimpleNamespace(level="Other", frames=3600).frames, 3600)
                    (root/"results.json").write_text('{"criterion":"two hits"}')
                    return code
                observed = dict(three_credited_hits=hits, party_transfer=None)
                with patch.object(route.probe, "main", fake_probe), patch.object(
                        route, "replay", return_value=observed) as replay, patch("builtins.print"):
                    opts = ["--trial", "--extended"] + (["--require-exit"] if exit_required else [])
                    self.assertEqual(route.main(opts), expected)
                    replay.assert_called_once_with(root, measured=True)
                self.assertIs(route.probe.SimpleNamespace, route.SimpleNamespace)
                self.assertIs(route.probe.asyncio, asyncio)
                self.assertEqual((root/"results.json").read_text(), '{"criterion":"two hits"}')
                self.assertEqual(json.loads((root/"guardian-arrivals.json").read_text()), [{}, {}])
                summary = json.loads((root/"guardian-route.json").read_text())
                self.assertEqual(summary["probe_exit_code"], code)
                self.assertEqual(summary["north_timing"], "glide")
                self.assertEqual(summary["passed"], expected == 0)
                self.assertEqual(summary["three_credited_hits"], hits)

    def test_interrupted_probe_keeps_partial_record_without_a_verdict_of_success(self):
        with TemporaryDirectory() as temp:
            root = route.Path(temp)
            def timeout():
                route.probe.SimpleNamespace(level="Helic_30", frames=3600, trace_dir=root)
                raise asyncio.TimeoutError()
            with patch.object(route.probe, "main", timeout), patch("builtins.print"):
                self.assertEqual(route.main(["--trial", "--extended", "--require-exit"]), 1)
            summary = json.loads((root/"guardian-route.json").read_text())
            self.assertFalse(summary["passed"])
            self.assertIn("TimeoutError", summary["probe_error"])
            self.assertIn("peers.json", summary["replay_error"])
            self.assertNotIn("three_credited_hits", summary)
            self.assertEqual(summary["arrival_samples"], [0, 0])

    def test_north_only_pauses_fast_grounded_primary_after_first_hit(self):
        row = [18, 18, 32, 45, (9.1, 4, -51), (29, 1, -53), (3.14, 7.25, -55.1), (9, 12)]
        for r in (row, tuple(row)):
            self.assertEqual(route.dodge_loop(2340, r), (16, 18))
            self.assertEqual(route.north_spacing(2340, r, (18, 33)), (16, 33))
            self.assertEqual(route.north_spacing(2375, r, (18, 33)), (18, 33))
        for index, value in [(0, 2), (2, 45), (4, (6, 4, -51)), (5, (26, 1, -53)),
                             (6, (3, 7, -54)), (6, (2, 7, -55.1)), (7, (9, 0))]:
            changed = row.copy()
            changed[index] = value
            self.assertEqual(route.north_spacing(2340, changed, (18, 2)), (18, 2))

    def test_ownership_needs_each_native_hop_for_both_hits(self):
        east = dict(actor=17, fall=1944, contact=1966, tick=1967, owner=2,
                    damage_branch=True, before=45, after=32)
        west = dict(actor=16, fall=3900, contact=3922, tick=3924, owner=2,
                    damage_branch=True, before=32, after=19)
        fall = "IMPACT Helic_30 1944 17 13 15 FALL 10 2 1"
        drop = "IMPACT Helic_30 1966 14 11 13 DROP 29 2 1"
        lines = [fall, drop, "IMPACT Helic_30 3900 16 13 15 FALL 10 2 1",
                 "IMPACT Helic_30 3922 14 11 13 DROP 29 2 1"]
        self.assertEqual(route.credited_drops([east, west], lines),
                         [dict(actor=17, tick=1967, owner=2), dict(actor=16, tick=3924, owner=2)])
        for bad in [[], [fall], [drop], [drop, fall], [fall, fall, drop], [fall, drop, drop],
                    [fall, drop[:-1] + "0"], [fall, drop.replace("29 2", "29 1")]]:
            self.assertFalse(route.credited_drops([east], bad))
        for changes in [dict(owner=0), dict(owner=1), dict(damage_branch=False),
                        dict(after=31), dict(tick=1969), dict(actor=16)]:
            self.assertFalse(route.credited_drops([{**east, **changes}], lines))

    def test_opening_gap_expiry_is_a_release_not_a_glide_request(self):
        # jogpa6ye: native press at 1029, relay zero at +10..12.
        # Vary delivery time and lose either seat independently.
        for press in (1029, 1032, 2317):
            frames = {}
            for age in range(-1, 32):
                z = -55.1+min(4.7, .2*max(0, age))
                clip = 215 if age < 0 else 80 if age < 14 else 82 if age < 24 else 81
                key = 18 if 0 <= age < 21 else 2
                row = [key, key, 45, 45, (19.51+.12*age, -97.88, z), (-8, -96, -53),
                       (21.39+.12*age, -96, z), (12, 12), (clip, clip)]
                t = press+age
                frames[t] = row
                if age == 10:
                    for keys, expected in (((0, 0), (2, 2)), ((18, 0), (18, 2)), ((0, 18), (2, 18))):
                        now = list(keys)+row[2:]
                        self.assertEqual(route.dodge_loop(t, now, {**frames, t: now}), expected)
                if 10 <= age < 21:
                    row[:2] = [0, 0] if age < 13 else [2, 2]
                if age in (10, 12, 15, 23, 26, 30):
                    self.assertEqual(route.dodge_loop(t, row, frames), (18, 18) if age == 30 else (2, 2))
            # A missed release window due to delayed delivery must not
            # turn a held Jump into proof of a helicopter press.
            held = {k: [18, 18]+v[2:] if k >= press else v for k, v in frames.items()}
            self.assertEqual(route.dodge_loop(t, held[t], held), (2, 2))
            self.assertIsNone(route.opening_progress(held))

    def test_glide_survives_relay_release_without_cancel_or_losing_steering(self):
        for key, clip, expected in ((0, 21, 2), (2, 22, 2), (18, 21, 18)):
            row = (key, 18, 45, 45, (21.61, -97.2, -52.4), (-4.9, -96.5, -53),
                   (23.58, -95.29, -52.4), (12, 12), (clip, 21))
            self.assertEqual(route.dodge_loop(1052, row, {1052: row}), (expected, 18))
            blank = (0, 0)+row[2:8]+((0, 0),)
            self.assertEqual(route.opening(1053, blank, {1052: row}, (22, 26)), (6, 10))
            self.assertEqual(route.opening(1052, row, {1052: row}, (33, 1)), (33, 1))
            north = row[:2]+(32,)+row[3:]
            self.assertEqual(route.opening(1052, north, {1052: north}, (18, 18)), (18, 18))

    def test_opening_progress_needs_actual_per_seat_motion_and_glide(self):
        frames = {}
        for age in range(-1, 14):
            z = -55.1+min(2.42, .2*max(0, age))
            clip = 215 if age < 0 else 80 if age < 13 else 21
            key = 2 if age < 0 else 0 if 10 <= age < 13 else 18
            frames[1029+age] = [key, key, 45, 45, (19.51+.11*age, -97.88, z),
                                (-8, -96, -53), (21.39+.11*age, -96, z), (12, 12), (clip, clip)]
        actual = dict(press=1029, release=1039, glide=1042, age=13, height=2.42)
        self.assertEqual(route.opening_progress(frames), dict(P1=actual, P2=actual))
        self.assertFalse(route.observed(frames)["clean_crossing"])
        for invalid in (None, frames[1031][:8], frames[1031][:2]+[32]+frames[1031][3:]):
            self.assertIsNone(route.opening_progress({**frames, 1031: invalid}))
        frames[1031][4] = frames[1030][4]
        self.assertEqual(route.opening_progress(frames), dict(P1=actual))
        frames[1042][8] = (80, 21)
        self.assertIsNone(route.opening_progress(frames))

    def test_restart_dodges_and_separated_lips_follow_poses_not_session_ticks(self):
        for offset in (1295, 2820, 4345):
            for local, gx, px, sx, expected in (
                    (855, -32.25, -.49, -2, (18, 18)),
                    (932, -20.74, 8.53, 10.11, (18, 18)),
                    (990, -13.25, 16.79, 19.1, (2, 18)),
                    (1006, -11.21, 18.96, 21.18, (18, 18))):
                t = offset+local
                frames = {t-i: (2, 2, 45, 45, (sx-.13*i, -99, -55.1), (gx, -85, -53),
                                (px-.13*i, -97, -55.1), (9, 12), (2, 2)) for i in (0, 1)}
                self.assertEqual(route.dodge_loop(t, frames[t], frames), expected)
                if local == 932:
                    hurt = frames[t][:-1]+((128, 2),)
                    self.assertEqual(route.dodge_loop(t, hurt, frames), (2, 18))
                    self.assertEqual(route.dodge_loop(t, frames[t], {}), (2, 2))

    def test_second_gap_corrects_only_measured_guest_drift(self):
        for t, x, y, held, expected in ((2426, 32.08, -94.42, 18, 26),
                                         (3980, 36.06, -92.34, 2, 10),
                                         (1176, 34.03, -92.15, 18, 2),
                                         (1200, 37.13, -89.98, 2, 2)):
            frames = {t-i: (0, held, 45, 45, (x-.14*i, y-.075*i, -55.1), (8, -97, -53),
                            (27.33, -93.55, -56.42), (4, 12), (143, 2)) for i in (0, 1)}
            self.assertEqual(route.dodge_loop(t, frames[t], frames), (0, expected))
            frames[t-1] = frames[t]
            self.assertEqual(route.dodge_loop(t, frames[t], frames)[1], 18 if x < 34 else 2)

    def test_second_gap_waits_for_guest_lift_and_keeps_diagonal(self):
        frames = {}
        for age in range(-1, 26):
            t = 1224+age
            clip = 2 if age < 0 else 80 if age < 14 else 82 if age < 24 else 81
            key = 2 if age < 0 else 18 if age < 18 else 0
            row = (2, key, 45, 45, (40.4+.12*age, -87.8+.08*age, -55.1+max(age, 0)*.18),
                   (17, -96, -53), (37, -88, -55.1), (9, 12), (2, clip))
            frames[t] = row
            if age in (22, 23, 24, 25):
                expected = 10 if age < 24 else 26
                self.assertEqual(route.opening(t, row, frames, (2, 26)), (2, expected))

    def test_restarted_landing_release_requires_first_lap_and_moving_primary(self):
        row = sample()+[(2, 2)]
        prev = sample(x=44.4)+[(2, 2)]
        self.assertEqual(route.takeoff(2660, row, (26, 18), {2659: prev}), (10, 18))
        for bad in (None, row, prev[:2]+[19]+prev[3:], prev[:-1]+[(143, 2)]):
            self.assertEqual(route.takeoff(2660, row, (26, 18), {2659: bad}), (26, 18))

    def test_only_pressed_p1_jump_changes(self):
        for p2 in (0, 1, 2, 18, 26, 33):
            self.assertEqual(route.takeoff(1360, sample(), (18, p2)), (2, p2))
            self.assertEqual(route.takeoff(1360, sample(), (26, p2)), (10, p2))
            for primary in (0, 1, 2, 10, 34, 50):
                self.assertEqual(route.takeoff(1360, sample(), (primary, p2)), (primary, p2))

    def test_airborne_dead_outside_lane_and_western_loop_keep_inputs(self):
        for row in (None, sample()[:7], sample(x=43.49), sample(x=45.5), sample(y=-81),
                    sample(y=-74), sample(z=-52), sample(z=-56), sample(hp=(0, 12)),
                    sample(hp=(9, 0))):
            self.assertEqual(route.takeoff(1360, row, (18, 2)), (18, 2))
        for tick in (1299, 1450, 2085, 2830):
            self.assertEqual(route.takeoff(tick, sample(), (18, 2)), (18, 2))

    def test_window_rejects_noncontinuous_or_already_released_ground_input(self):
        frames = {t: sample(x=43.5 + (t - 1358) / 7) for t in range(1300, 1399)}
        self.assertEqual(route.window(frames, 1398),
                         dict(release=1358, press=1372, contact=1398, lead=26))
        for altered in (None, sample(z=-52), sample(hp=(0, 12)), [2] + sample()[1:]):
            with self.assertRaises(ValueError):
                route.window({**frames, 1362: altered}, 1398)
        early = {t-58: row for t, row in frames.items() if t >= 1358}
        with self.assertRaisesRegex(ValueError, "grounded P1"):
            route.window(early, 1340)

    def test_trial_retains_audit_and_propagates_the_original_failure(self):
        def fake_probe():
            self.assertIs(route.probe.guardian_loop, route.dodge_loop)
            self.assertEqual(route.sys.argv[1:], ["--guardian-loop", "--input-audit"])
            return 1
        with patch.object(route.probe, "main", fake_probe):
            self.assertEqual(route.main(["--trial"]), 1)
        self.assertIs(route.probe.guardian_loop, route.original_loop)

    def test_observed_requires_an_actual_jump_landing_and_retained_health(self):
        frames = {t: sample(x=45.6 if t < 1420 else 52, z=-51 if 1375 < t < 1420 else -55.1)
                  for t in range(1370, 1461)}
        for t in range(1370, 1375):
            frames[t][0] = 2
        self.assertTrue(route.observed(frames)["clean_crossing"])
        for t, row in ((1374, sample()), (1401, sample(hp=(6, 12))), (1459, None)):
            trial = frames.copy()
            if row:
                trial[t] = row
            else:
                del trial[t]
            self.assertFalse(route.observed(trial)["clean_crossing"])
        for t in range(1420, 1461):
            frames[t][6] = (52, -75, -53)
        self.assertFalse(route.observed(frames)["clean_crossing"])

    def test_offline_never_calls_probe_entry(self):
        with patch.object(route.probe, "main") as main, patch.object(
                route, "replay", return_value={}) as replay, patch("builtins.print"):
            self.assertEqual(route.main(["capture"]), 0)
            replay.assert_called_once_with(route.Path("capture"), measured=False)
            main.assert_not_called()


if __name__ == "__main__":
    unittest.main()
