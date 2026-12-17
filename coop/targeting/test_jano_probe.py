from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from qa.combat_probe_jano import audit
from targeting import jano_probe as route


def riders(p1, p2, hp=(12, 12)):
    return dict(p1=p1, p2=p2, hp=hp)


class JanoSlide(unittest.TestCase):
    def test_r15_bank_riders_need_opposite_corrections(self):
        # v6a97_2k: nearly identical Y at 1775, but P1 is drifting low
        # and P2 high. P1's first recorded Right was not until 1805.
        before = riders((-363.4644, 364.5660, -169.2644), (-362.6076, 362.6162, -169.2154))
        bank = riders((-365.2116, 363.8727, -170.0431), (-364.2231, 362.9180, -169.7996))
        after = riders((-366.9512, 363.1772, -170.8179), (-365.8518, 363.1790, -170.3927))
        driver = route.SlideDriver()
        driver(1769, before)
        self.assertEqual(driver(1772, bank), [route.UP | route.RIGHT, route.UP])
        self.assertEqual(driver(1775, after), [route.UP | route.RIGHT, route.UP | route.LEFT])
        self.assertEqual(route.controls(1775, after, bank, 9), [route.UP] * 2)

    def test_r15_flat_recovery_turns_early_but_clear_line_keeps_right(self):
        # P1 at 1849 vs 7f3x8ll2 P2 at 1965. The latter is higher but
        # already shedding enough Y to clear the high side at X -452.
        before = riders((-409.9779, 352.1677, -188.0955), (-416.1492, 353.0195, -190.1448))
        now = riders((-411.9527, 352.1512, -188.7723), (-418.0743, 352.8874, -190.8128))
        self.assertEqual(route.controls(1849, now, before, 3),
                         [route.UP | route.LEFT, route.UP | route.RIGHT])
        self.assertEqual(route.controls(1849, now, before, 9), [route.UP | route.RIGHT] * 2)
        before = riders((-415.9031, 352.1932, -190.1204), (-412.6410, 362.1135, -186.6557))
        now = riders((-417.8806, 352.2436, -190.7929), (-414.6014, 362.1942, -187.1291))
        self.assertEqual(route.controls(1858, now, before, 3), [route.UP | route.LEFT | route.FIRE] * 2)

    def test_r15_jump_requests_stay_independent_after_the_bend(self):
        # Recorded press edges were 1895 for P1, 1906 and 1992 for P2.
        driver = route.SlideDriver()
        for tick, host, guest, presses in (
                (1892, (-440.047, 350.914, -197.489), (-433.589, 354.292, -194.748), [True, False]),
                (1905, (-448.291, 348.658, -198.012), (-440.249, 349.692, -197.903), [True, True]),
                (1929, (-453.342, 345.493, -200.251), (-453.528, 339.837, -199.165), [True, False]),
                (1989, (-453.694, 338.435, -233.566), (-487.679, 311.086, -222.750), [False, False]),
                (1991, (-453.831, 338.245, -235.233), (-488.757, 310.119, -223.306), [False, True])):
            with self.subTest(tick=tick):
                masks = driver(tick, riders(host, guest))
                self.assertEqual([bool(m & route.JUMP) for m in masks], presses)

    def test_r13_high_bank_needs_left_before_the_old_steering_window(self):
        # wu1rn2sj P1 at 1758..1764 vs P2 1833..1839 at the same X.
        # P2 has the higher Y but its line already clears the wall.
        before = riders((-364.427, 362.842, -169.894), (-364.300, 366.684, -169.284))
        bank = riders((-366.217, 363.129, -170.545), (-366.154, 366.526, -170.020))
        after = riders((-368.033, 363.430, -171.202), (-368.039, 366.386, -170.717))
        driver = route.SlideDriver()
        self.assertEqual(driver(1758, before), [route.UP] * 2)
        pulse = route.UP | route.FIRE
        self.assertEqual(driver(1761, bank), [pulse | route.LEFT, pulse])
        self.assertEqual(driver(1764, after), [pulse | route.LEFT, pulse])
        self.assertEqual(route.controls(1761, bank, before, 9), [pulse] * 2)
        self.assertEqual(route.controls(1761, riders(bank["p2"], bank["p1"]),
                                        riders(before["p2"], before["p1"]), 3),
                         [pulse, pulse | route.LEFT])

    def test_r13_clear_guest_keeps_both_takeoffs(self):
        # Observations just before native JUMP appeared at 1959
        # and 2050. The intervening free fall must release the first press.
        driver = route.SlideDriver()
        for tick, pose, jump in (
                (1953, (-438.348, 351.869, -196.758), False),
                (1956, (-440.045, 351.021, -197.460), True),
                (2021, (-479.557, 325.977, -212.536), False),
                (2047, (-495.809, 314.952, -222.734), False),
                (2048, (-496.415, 314.503, -222.918), True)):
            with self.subTest(tick=tick):
                mask = driver(tick, riders((-405.2, 366.77, -183.1), pose))[1]
                self.assertEqual(bool(mask & route.JUMP), jump)

    def test_correct_low_first_auto_launch_without_disturbing_clear_guest(self):
        # k96hka43: P1 left the slide on tick 1481. By X -244 the two
        # riders' lines were eight units apart and P1 missed the bank.
        driver = route.SlideDriver()
        driver(1435, riders((-170.459, 335.652, -113.007), (-155.603, 329.513, -106.585)))
        masks = driver(1438, riders((-172.267, 336.154, -113.782), (-157.262, 330.303, -107.375)))
        self.assertEqual(masks, [route.UP | route.RIGHT, route.UP])
        driver(1471, riders((-192.294, 340.523, -122.495), (-176.225, 338.098, -115.386)))
        masks = driver(1474, riders((-194.122, 340.828, -123.301), (-177.977, 338.727, -116.122)))
        self.assertEqual(masks, [route.UP | route.RIGHT | route.FIRE, route.UP | route.FIRE])
        driver(1495, riders((-207.124, 343.154, -125.133), (-190.322, 342.776, -121.345)))
        masks = driver(1498, riders((-209.251, 343.541, -125.377), (-192.096, 343.305, -122.102)))
        self.assertEqual(masks, [route.UP, route.UP])

    def test_second_auto_ramp_trims_high_heading_only_on_recovery_strip(self):
        # k21nifvl: P2's line would cross X -311 beyond Y 387.
        before = riders((-86.184, 252.387, -67.275), (-257.220, 368.694, -144.421))
        now = riders((-86.705, 254.158, -67.786), (-259.299, 369.429, -144.742))
        self.assertEqual(route.controls(3130, now, before, 3), [route.UP, route.UP | route.LEFT])
        self.assertEqual(route.controls(3130, now, before, 12), [route.UP, route.UP])
        # k96hka43 P2 carried the right heading for the second ramp.
        host = (-274.567, 355.348, -174.701)
        before = riders(host, (-258.897, 359.947, -145.799), (7, 12))
        now = riders(host, (-260.859, 360.254, -146.136), (7, 12))
        self.assertEqual(route.controls(1600, now, before, 3), [route.UP | route.FIRE] * 2)

    def test_guest_lines_up_before_losing_speed_at_first_lip(self):
        # 676apijy: the old guest press at 1923 was already over the drop.
        driver = route.SlideDriver()
        approach = riders((-406.28, 364.87, -184.06), (-438.91, 352.20, -196.82))
        takeoff = riders((-406.50, 364.62, -184.21), (-440.77, 351.75, -197.44))
        self.assertFalse(driver(1888, approach)[1] & route.JUMP)
        p1, p2 = driver(1891, takeoff)
        self.assertFalse(p1 & route.JUMP)
        self.assertEqual(p2, route.UP | route.LEFT | route.JUMP)
        self.assertEqual(driver(1891, takeoff), [p1, p2])

    def test_two_distinct_presses_before_the_oblique_lips(self):
        # faa6_p02 P1. The descent between the two runways must release jump.
        driver = route.SlideDriver()
        for tick, pose, jump in (
                (1843, (-437.96, 351.17, -196.87), False),
                (1846, (-439.59, 350.19, -197.59), True),
                (1875, (-455.50, 340.43, -200.98), False),
                (1918, (-483.25, 323.66, -214.50), False),
                (1937, (-494.67, 316.01, -222.34), False),
                (1940, (-496.16, 314.70, -222.84), True)):
            with self.subTest(tick=tick):
                masks = driver(tick, riders(pose, (-462.31, 339.86, -239.95),
                                            (12, 7 if tick < 1907 else 0)))
                self.assertEqual(bool(masks[0] & route.JUMP), jump)
                self.assertTrue(masks[0] & route.UP)
                if tick >= 1907:
                    self.assertEqual(masks[1], 0)

    def test_crystal_bend_and_fall_are_not_takeoffs(self):
        # k21nifvl: the premature jump at 1783 left both riders falling
        # through launch height at 1848 instead of sliding on the runway.
        driver = route.SlideDriver()
        driver(1780, riders((-393.14, 352.76, -182.06), (-388.03, 354.60, -179.91)))
        masks = driver(1783, riders((-394.88, 352.27, -182.71), (-389.78, 353.96, -180.65)))
        self.assertEqual(masks, [route.UP | route.RIGHT] * 2)
        driver(1845, riders((-438.46, 340.18, -197.68), (-431.08, 339.74, -194.49)))
        masks = driver(1848, riders((-440.63, 339.58, -199.44), (-433.21, 339.00, -196.11)))
        self.assertFalse(any(mask & route.JUMP for mask in masks))

    def test_second_lip_does_not_retrigger_on_a_stall(self):
        # 676apijy, ticks 4107 and 4120. Both are in the same height band.
        before = (-495.61, 314.76, -222.75)
        stalled = (-501.60, 310.15, -225.58)
        masks = route.controls(4107, riders(before, stalled))
        self.assertTrue(masks[0] & route.JUMP)
        self.assertFalse(masks[1] & route.JUMP)

    def test_south_turn_begins_before_the_divider(self):
        # _nbq3nfh: P1 lost speed at 2164. On restore P2 went even
        # farther west and stopped at 5649. Both need an earlier turn.
        driver = route.SlideDriver()
        driver(2137, riders((-578.858, 196.669, -274.243), (-574.098, 204.314, -270.923)))
        masks = driver(2140, riders((-579.670, 194.963, -274.965), (-574.956, 202.645, -271.660)))
        self.assertEqual(masks, [route.UP | route.LEFT] * 2)

    def test_restored_divider_retry_requires_a_measured_stall_and_releases(self):
        # _nbq3nfh relay ticks 5719..5734, native base 3472. P1 is
        # already past the divider and lining up for the ramp.
        before = riders((-583.643, 132.638, -292.747), (-592.889, 177.597, -279.663))
        stuck = riders((-583.469, 130.641, -292.821), (-592.887, 177.595, -279.664))
        self.assertFalse(route.controls(2250, stuck)[1] & route.JUMP)
        self.assertFalse(route.controls(2250, stuck, before, 9)[1] & route.JUMP)
        driver = route.SlideDriver()
        driver(2247, before)
        self.assertEqual(driver(2250, stuck),
                         [route.UP | route.RIGHT, route.UP | route.LEFT | route.JUMP])
        driver(2259, riders((-582.909, 124.666, -293.043), stuck["p2"]))
        released = driver(2262, riders((-582.711, 122.676, -293.117), stuck["p2"]))
        self.assertEqual(released[1], route.UP | route.LEFT)

    def test_automatic_ramp_preserves_the_clear_flight_and_corrects_both_wall_hits(self):
        # P2 carried X speed across the gap. P1 clipped the wall at
        # ticks 2462 and 5790, even with full speed on the second run.
        driver = route.SlideDriver()
        driver(2297, riders((-585.841, 152.846, -288.648), (-581.310, 103.986, -294.213)))
        clear = driver(2300, riders((-585.852, 151.874, -289.013), (-581.155, 101.985, -294.332)))
        self.assertEqual(clear[1], route.UP)
        driver(2419, riders((-581.664, 103.777, -294.159), (-571.287, 14.839, -313.496)))
        first = driver(2422, riders((-581.427, 102.505, -294.259), (-570.737, 12.920, -313.940)))
        self.assertEqual(first, [route.UP | route.RIGHT, route.UP])
        driver(3472, riders((-580.492, 74.198, -317.690), (-275.01, 237.27, -553.43), (0, 0)))
        spawn = (-70.01, 132.29, -28.24)
        driver(3473, riders(spawn, spawn, (30, 30)))
        stalled = (-592.885, 177.594, -279.666)
        driver(5762, riders((-580.570, 104.171, -294.339), stalled, (30, 30)))
        second = driver(5765, riders((-580.287, 102.195, -294.479), stalled, (30, 30)))
        self.assertEqual(second, [route.UP | route.RIGHT, route.UP | route.LEFT])

    def test_guest_turns_inland_before_running_off_continuous_north_bend(self):
        # _nbq3nfh P2 carried positive X velocity off the east edge at
        # Y 182. Begin bending west while still on the wide part.
        driver = route.SlideDriver()

        def guest(pose):
            return riders((-580.492, 74.198, -317.690), pose, (0, 12))

        driver(2992, guest((-295.164, 93.361, -446.351)))
        self.assertEqual(driver(2995, guest((-294.257, 95.067, -446.869))),
                         [0, route.UP | route.LEFT])
        driver(3133, guest((-270.535, 178.370, -476.166)))
        self.assertEqual(driver(3136, guest((-270.385, 180.252, -476.825))),
                         [0, route.UP | route.LEFT | route.FIRE])

    def test_r13_north_entry_trims_both_host_misses_but_not_restored_guest(self):
        # 7f3x8ll2: 2897..2900 and 6153..6156, before native slide
        # exits 2959 and 6213. P2 at 6222..6225 is already bending in.
        guest_before = (-337.3094, 29.0371, -422.9231)
        guest = (-335.7945, 30.2593, -423.3815)
        for age, before, now in (
                (2900, (-337.5254, 28.8747, -422.8594), (-335.9830, 30.0622, -423.3184)),
                (6156 - 3311, (-337.3253, 28.9087, -422.9026), (-335.7843, 30.0980, -423.3615))):
            with self.subTest(age=age):
                last, row = riders(before, guest_before), riders(now, guest)
                self.assertEqual(route.controls(age, row, last, 3),
                                 [route.UP | route.LEFT, route.UP])
                self.assertEqual(route.controls(age, row, last, 9), [route.UP] * 2)

    def test_r13_guest_ramp_accounts_for_the_leading_host_turn(self):
        # At 2438 P1 has rounded the bend. The guest's straight-line
        # estimate looked clear, but dx grew in flight and it hit at 2502.
        before = riders((-577.080, 31.285, -309.282), (-584.511, 115.684, -293.162))
        ramp = riders((-576.631, 29.359, -309.664), (-584.293, 113.848, -293.236))
        pulse = route.UP | route.FIRE
        self.assertEqual(route.controls(2438, ramp, before, 3), [pulse, pulse | route.RIGHT])
        self.assertEqual(route.controls(2438, ramp, before, 9), [pulse, pulse])
        self.assertEqual(route.controls(2438, dict(ramp, hp=(0, 12)), before, 3), [0, pulse])
        before = riders((-566.306, 8.102, -317.039), (-581.487, 88.702, -292.244))
        flight = riders((-565.029, 6.943, -317.904), (-581.118, 86.518, -292.066))
        self.assertEqual(route.controls(2480, flight, before, 3), [route.UP, route.UP | route.RIGHT])
        # On restore the host turned later. The guest crossed Y 67 at
        # X -579.13 despite even greater eastward speed, then reached 50.
        before = riders((-573.540, 23.973, -311.667), (-583.463, 85.710, -290.797))
        clear = riders((-572.955, 22.086, -312.109), (-583.019, 83.801, -290.714))
        self.assertEqual(route.controls(5700 - 3311, clear, before, 3), [route.UP] * 2)

    def test_wipe_restarts_stagger_even_if_zero_hp_tick_was_skipped(self):
        driver = route.SlideDriver()
        self.assertEqual(driver(0, None), (0, 0))
        driver(2178, riders((-467.01, 334.5, -241.71), (-448.53, 349.62, -235.79), (0, 7)))
        spawn = (-70.01, 132.29, -28.24)
        for age in (1, 90, 150, 245, 530, 685):
            with self.subTest(age=age):
                row = riders(spawn, spawn)
                self.assertEqual(driver(2180 + age, row), list(route.probe.controls(age, row)))

    def test_chase_keeps_guest_approach(self):
        row = riders((-321, 295, -514), (-320, 295, -514))
        self.assertEqual(route.controls(4100, row), [0, 1])

    def test_guest_finishes_chute_then_waits_at_linked_hero_trigger(self):
        # k96hka43: P1 was already dead. P2 remained against the wall
        # at actor 50 from tick 3287 to the end of the 9000-tick run.
        driver = route.SlideDriver()

        def guest(pose):
            return riders((-274.567, 355.348, -174.701), pose, (0, 18))

        driver(3275, guest((-320.304, 271.032, -507.730)))
        self.assertEqual(driver(3278, guest((-320.826, 272.938, -508.187))),
                         [0, route.UP | route.RIGHT])
        stopped = guest((-320.022, 273.597, -508.276))
        driver(3299, stopped)
        self.assertEqual(driver(3302, stopped), [0, 0])

    def test_shared_island_landing_turns_guest_toward_observed_boss_then_stops(self):
        # Hypothetical co-arrival at the retail destination. A forward
        # step north puts Jano southeast, three compass steps clockwise.
        driver = route.SlideDriver()
        pad = (-372.94, 334.34, -536.67)

        def island(guest):
            return dict(riders(pad, guest), boss="41,jano,OLD_jano_boss,46,0,0,-332.09,293.45,-536.63")

        self.assertEqual(driver(4000, island((-372.94, 334.34, -524.66))), [0, 0])
        self.assertEqual(driver(4050, island(pad)), [0, route.UP])
        self.assertEqual(driver(4056, island((-372.94, 334.94, -536.67))),
                         [0, route.DOWN | route.RIGHT])
        self.assertEqual(driver(4074, island((-371.44, 333.34, -536.67))), [0, 0])
        self.assertEqual(driver(4080, island((-375.94, 335.34, -536.67))), [0, 0])


class JanoRetail(unittest.TestCase):
    def test_linked_chute_and_fireball_contact_are_separate_from_boss_aim(self):
        from qa.grapple_script import matches, read_level
        from targeting import check_jano

        config = route.probe.ROOT / "patched/local.json"
        if not config.is_file():
            self.skipTest("local game path not configured")
        base = Path(json.loads(config.read_text(encoding="utf-8-sig"))["gog"]).parent / "Data/World/Levels"
        if not (base / check_jano.NAME).is_file():
            self.skipTest("retail level not installed")
        data = read_level(base, check_jano.NAME, check_jano.KNOWN)
        check_jano.verify(data)
        linked, main = (23, 0x1A22D8), (0, 12)
        # Actor 50 checks the linked hero, then sets its position at WP 0.
        for at in (0xD42CB, 0xD442B):
            matches(data, at, (3, 10), linked, (11, 1))
        for at in (0xD45DF, 0xD4C37):
            matches(data, at, (4, 200), linked, (3, 18), (11, 0))

        # Jano I2 generates Alw_Feu (0x7e51424) and sets DSG 5 to 13.
        # Its own I1 selects I8, whose second rule tests the linked hero
        # within 2.2 units and writes vector/type/real to MainActor.
        matches(data, 0xCF263, (2, 11), (2, 12), (2, 25), (35, 0x790211C),
                (11, 10), (11, 5), (12, 13))
        matches(data, 0xC6E5B, (1, 4), (11, 5), (12, 13), (0, 8))
        matches(data, 0xC6ECB, (4, 69), (28, 0x7902314))
        self.assertEqual(struct.unpack_from("<3I", data, 0xC6B17), (0x7903374, 0, 2))
        self.assertEqual(struct.unpack_from("<I", data, 0xC7B7B)[0], 0x79033DC)
        matches(data, 0xC7BDF, (0, 0), (1, 6), (3, 10), linked, (13, 0x400CCCCD), (0, 8),
                (2, 24), main, (4, 233), (12, 100), (12, 0), (2, 19), (9, 2), (12, 5),
                (2, 24), main, (4, 232), (12, 100), (12, 0),
                (2, 24), main, (4, 234), (12, 100), (12, 0), (13, 0x40400000))


class JanoCapture(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        boss = "41,jano,OLD_jano_boss,46,0,0,5,0,0"
        stream = {}
        world, targets = [], []
        for t in (103, 105):
            stream[t] = dict(p1=[0, 0, 0], p2=[4, 0, 0], hp=[12, 12],
                             keys=[0, 1], boss=boss)
            world.extend([f"KEYS {t} 0 1 0 0", f"STATE {t} 0 0 0 1 4 0 0",
                          f"WORLD {t} 12 12 1 0 {boss}"])
            targets.append(f"TARGET Vulca_20 {t} 41 jano 2 25 1 -1 -1 1 2 0")
        (self.path / "peers.json").write_text(json.dumps([stream, stream]))
        (self.path / "run.world.log").write_text("\n".join(world))
        (self.path / "target.log").write_text("\n".join(targets))
        (self.path / "run.trace").write_text(
            "VISIT 1 Vulca_20\nEDGE 100 Vulca_20 41 15 18 0 12 7\n"
            "EDGE 104 Vulca_20 41 15 18 0 7 2\nEDGE 105 Vulca_20 41 15 18 0 2 3\n")
        (self.path / "run.trace.ai").write_text(
            "Vulca_20 103 41 1 eFunc_GetAngleAroundZToPerso -1\n"
            "Vulca_20 103 41 1 eProc_RotatePersoAroundZ -1\n"
            "Vulca_20 105 41 1 eFunc_GenerateObject -1\n"
            "Vulca_20 105 41 1 eProc_ChangePersoAnySighting -1\n")

    def test_guest_attack(self):
        self.assertEqual(audit(self.path)["attacks"],
                         [dict(turn=103, placement=105, seats=[2, 2])])

    def test_guest_at_actor_50_is_not_a_landing(self):
        for name, tick in (("wu1rn2sj", 3361), ("7f3x8ll2", 6632), ("v6a97_2k", 3300)):
            with self.subTest(name=name):
                folder = route.probe.ROOT / f"buildlogs/evidence/p04-jano-{name}"
                if not folder.is_dir():
                    self.skipTest("Jano journals not installed")
                result = route.audit(folder)
                self.assertEqual(result["shared"], 9000)
                self.assertEqual(result["chute_ticks"], [None, tick])
                self.assertIsNone(result["paired_chute_tick"])
                self.assertEqual(result["island_ticks"], [None, None])
                self.assertIsNone(result["paired_arena_tick"])
                self.assertEqual(result["boss_ticks"], 0)
                self.assertEqual(result["attacks"], [])

    def test_chute_watch_survives_relaunch_and_setters_do_not_prove_transfer(self):
        watched = route.watch_chute(lambda env: env["OSO_AI_WATCH"])
        env = {"OSO_AI_WATCH": "41,17,61,104"}
        for _ in range(2):
            self.assertEqual(watched(env), "41,17,61,104,50")
        (self.path / "run.offset").write_text("90")
        (self.path / "run.trace.ai").write_text(
            "Vulca_20 13 50 1 eProc_FixePositionPerso -1\n" * 2 +
            "Vulca_20 14 50 1 eProc_FixePositionPerso -1\n"  # not shared
            "Vulca_20 15 41 1 eProc_FixePositionPerso -1\n"
            "Vulca_20 15 50 1 eFunc_DistanceToPersoCenter -1\n")
        result = route.audit(self.path)
        self.assertEqual(result["chute_setter_ticks"], [103])
        self.assertIsNone(result["paired_chute_tick"])
        self.assertIsNone(result["paired_arena_tick"])

    def test_arena_needs_two_live_landings_after_separate_presses(self):
        # Condensed fixture: real r13 P2 presses, then the native waypoint
        # and a hypothetical shared landing inside the island rim.
        first = (-441.668, 350.170, -198.141)
        second = (-497.479, 313.568, -223.275)
        above = (-372.94, 334.34, -524.66)
        pad = (-372.94, 334.34, -536.67)
        guest = (-380, 337, -536.67)
        path = [
            (first, first, 1, 1), (first, first, 21, 21),
            (second, second, 5, 5), (second, second, 21, 21),
            (route.CHUTE, route.CHUTE, 1, 1), (above, above, 0, 0),
            (pad, guest, 0, 0), (pad, guest, 0, 0)]

        def capture(frames, dead=None, missing=None):
            stream, world = {}, []
            for t, (host, peer, k1, k2) in enumerate(frames, 96):
                xy = " ".join(map(str, host))
                uv = " ".join(map(str, peer))
                hp = 0 if t == dead else 12
                stream[t] = dict(p1=host, p2=peer, keys=[k1, k2], hp=[12, hp], boss=None)
                world.extend([f"KEYS {t} {k1} {k2}", f"STATE {t} {xy} 1 {uv}",
                              f"WORLD {t} 12 {hp} 0 0"])
            right = dict(stream)
            right.pop(missing, None)
            (self.path / "peers.json").write_text(json.dumps([stream, right]))
            (self.path / "run.world.log").write_text("\n".join(world))
            return route.audit(self.path)

        result = capture(path)
        self.assertEqual(result["chute_ticks"], [100, 100])
        self.assertEqual(result["paired_chute_tick"], 100)
        self.assertIsNone(capture(path, dead=100)["paired_chute_tick"])
        split = capture(path[:4] + [(route.CHUTE, second, 1, 1), (above, route.CHUTE, 0, 1)])
        self.assertEqual(split["chute_ticks"], [100, 101])
        self.assertIsNone(split["paired_chute_tick"])
        self.assertEqual(result["island_ticks"], [103, 103])
        self.assertEqual(result["paired_arena_tick"], 103)
        self.assertIsNone(capture(path[:-1])["paired_arena_tick"])
        self.assertIsNone(capture(path, dead=103)["paired_arena_tick"])
        self.assertIsNone(capture(path, missing=100)["paired_arena_tick"])
        self.assertIsNone(capture(path[:2] + [(second, second, 5, 21)] +
                                  path[3:])["paired_arena_tick"])
        outside = (-383, 328, -536.67)  # inside the bounding box, beyond the bevel
        self.assertEqual(capture(path[:6] + [(pad, outside, 0, 0)] * 2)["island_ticks"],
                         [103, None])
        with self.assertRaisesRegex(ValueError, "Unexpected input"):
            capture([(first, first, 1, 128)] + path[1:])
        # A native restart may omit the zero-HP row and keep relay ticks contiguous.
        (self.path / "run.offset").write_text("100")
        self.assertIsNone(capture(path)["paired_arena_tick"])

    def test_route_cli_requires_arrival_even_when_attack_verify_passes(self):
        output = StringIO()
        with patch("sys.argv", ["jano_probe", "--capture", str(self.path)]), redirect_stdout(output):
            with self.assertRaisesRegex(SystemExit, "Missing shared first-island"):
                route.main()
        self.assertIs(route.probe.audit, audit)
        self.assertIsNone(json.loads(output.getvalue())["paired_arena_tick"])

    def test_route_cli_rejects_reads_without_native_placement(self):
        path = self.path / "run.trace.ai"
        path.write_text(path.read_text().replace("GenerateObject", "ChangeAction"))
        output = StringIO()
        original = route.probe.controls
        with patch("sys.argv", ["jano_probe", "--capture", str(self.path)]), redirect_stdout(output):
            with self.assertRaisesRegex(SystemExit, "Missing paired P2"):
                route.main()
        self.assertIs(route.probe.controls, original)
        result = json.loads(output.getvalue())
        self.assertEqual(result["paired_reads"], 2)
        self.assertEqual(result["attacks"], [])

    def test_native_ticks_restart_but_peer_ticks_continue(self):
        (self.path / "target.log").rename(self.path / "run.target.log")
        (self.path / "run.offset").write_text("90")
        for name in ("run.target.log", "run.trace", "run.trace.ai"):
            path = self.path / name
            text = path.read_text()
            for tick in (100, 103, 104, 105):
                text = text.replace(f" {tick} ", f" {tick - 90} ")
            path.write_text(text)
        self.assertEqual(audit(self.path)["attacks"],
                         [dict(turn=103, placement=105, seats=[2, 2])])
        (self.path / "run.offset").write_text("91")
        self.assertEqual(audit(self.path)["attacks"], [])

    def test_no_stitching_or_selection_only(self):
        for name, old, new in (("run.trace", "EDGE 105", "VISIT 105 Vulca_20\nEDGE 105"),
                               ("run.trace", "0 7 2", "1 7 2"),
                               ("target.log", "1 2 0", "0 2 0"),
                               ("target.log", "2 25 1", "2 -1 1"),
                               ("run.trace.ai", "ChangePersoAnySighting", "ChangeAction")):
            path = self.path / name
            text = path.read_text()
            path.write_text(text.replace(old, new, 1))
            with self.subTest(name=name, old=old):
                self.assertEqual(audit(self.path)["attacks"], [])
            path.write_text(text)

    def test_invalid_evidence(self):
        for name, old, new in (("target.log", "2 25 1", "2 1 25"),
                               ("run.world.log", "12 12", "12 9"),
                               ("peers.json", "12, 12", "12, 9")):
            path = self.path / name
            text = path.read_text()
            path.write_text(text.replace(old, new, 1))
            with self.subTest(name=name), self.assertRaises(ValueError):
                audit(self.path)
            path.write_text(text)
