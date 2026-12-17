"""Replay the revision-10 Morb_10 journals in place. No recorder or game."""
import unittest
from unittest.mock import patch

from qa import astro_route, morb_submap as route


class WallDeparture(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = route.ROOT/"buildlogs/evidence/diagnostic-morb-i__z2yej"
        cls.other = cls.folder.with_name("diagnostic-morb-iq25b9xi")
        if not cls.folder.is_dir():
            raise unittest.SkipTest("Pair 7 recording not installed")
        cls.report = route.audit(cls.folder)
        cls.trace, = cls.folder.glob("*.trace")
        cls.frames = {t: f for t, f in route.host_frames(cls.folder).items() if 1899 <= t <= 2386}
        cls.points = {t: route.pose(f) for t, f in cls.frames.items()}
        cls.moves = {int(r[1]): r for r in route.rows(cls.trace.with_suffix(".movement.log"))
                     if r[0] == "MOVE1" and r[2] == "2" and 1900 <= int(r[1]) <= 2386}

    def test_native_link_and_recovery(self):
        r = self.report
        self.assertTrue(r["peer_agreement"])
        self.assertEqual((r["ticks"], r["revision"], r["errors"]), (9000, 10, []))
        self.assertEqual(r["departures"], [(1580, 22), (1772, 21), (2385, 20)])
        self.assertEqual(r["press_sources"][2384], 2382)
        self.assertEqual(r["decks"][20]["linked_steps"], 485)
        self.assertEqual(r["barrel_ai"][20]["through"], 2385)
        self.assertEqual(r["passage"]["wall_contact"], 2508)
        self.assertEqual(r["bridge_landings"]["shore"]["settled"], 6087)
        self.assertEqual(r["attempts"], [(6645, 128)])
        self.assertEqual(r["calls"], [(6776, 128, 1, "MORB_RANGE_SEAT", 2),
                                     (6776, 128, 4, "eProc_ChangeMap", -1),
                                     (6776, 128, 4, "MORB_REQUEST_SEAT", 2)])
        self.assertEqual(r["placements"], [[6776, 15, 15]])
        self.assertEqual(r["submaps"], [(1, 0), (6776, 0x20000)])
        self.assertEqual([r["controls"][i]["start"] for i in range(1, 5)], [6909, 6961, 7015, 7069])

    def replay(self, **changes):
        # Replay the complete #20 native support interval, including the
        # first free step. Reuse only independently decoded host/AI fields.
        r = {k: self.report[k] for k in ("revision", "barrel_ai", "entrance", "press_sources")}
        r.update(decks={20: dict(self.report["decks"][20])}, ferry_latch=[], **changes)
        with patch.object(route, "rows", return_value=self.moves.values()):
            route.movement(self.trace, self.frames, self.points, 2387, r)
        self.assertEqual(r["departures"], [(2385, 20)])

    def test_support_and_lease(self):
        self.replay()
        # A small quantization residual is legal; a half-lift is not.
        with patch.dict(self.moves, {2385: self.moves[2385][:13]+["13337.24"]}):
            self.replay()
        for t, col, bad in ((2384, 9, "24"), (2384, 13, "13337.31"), (2385, 3, "7"),
                            (2385, 5, "10"), (2385, 7, "10"), (2385, 6, "10"),
                            (2385, 9, "25"), (2385, 10, "262146"), (2385, 12, "4925.61"),
                            (2385, 11, "-13795.70"), (2385, 13, "13337.33"), (2386, 9, "24")):
            row = self.moves[t].copy()
            row[col] = bad
            with self.subTest(t=t, col=col), patch.dict(self.moves, {t: row}), self.assertRaises(ValueError):
                self.replay()
        for t in (2180, 2384, 2386):
            with self.subTest(missing=t), patch.dict(self.moves), self.assertRaises(ValueError):
                del self.moves[t]
                self.replay()
        for t, rider in ((2384, "R0"), (2385, "R2"), (2385, None), (2386, "R2")):
            platforms = self.frames[t]["PLATFORM"]
            values = [v if not v.startswith("20,") else v[:-2]+rider for v in platforms
                      if rider or not v.startswith("20,")]
            with self.subTest(t=t, rider=rider), patch.dict(self.frames[t], PLATFORM=values), \
                    self.assertRaises(ValueError):
                self.replay()

    def test_idle_jump_not_an_animation_allowlist(self):
        for changes in (dict(revision=9), dict(entrance=[]), dict(press_sources={2384: 2383}),
                        dict(barrel_ai={20: {"through": 2384}})):
            with self.subTest(changes=changes), self.assertRaisesRegex(ValueError, "at 2385"):
                self.replay(**changes)
        for t, key, col, bad in ((2382, "SAMPLES", 3, "0"), (2383, "KEYS", 1, "16"),
                                 (2384, "SAMPLES", 2, "3"), (2385, "SAMPLES", 3, "0"),
                                 (2384, "KEYS", 9, str(80*65536+1)),
                                 (2384, "KEYS", 9, str(4*65536+2)), (2385, "KEYS", 9, "0")):
            values = self.frames[t][key].copy()
            values[col] = bad
            # Keep the following MOVE1 animation consistent with altered KEYS.
            row = self.moves[t+1].copy()
            if col == 9:
                row[10] = bad
            with self.subTest(t=t, bad=bad), patch.dict(self.frames[t], {key: values}), \
                    patch.dict(self.moves, {t+1: row}), self.assertRaises(ValueError):
                self.replay()
        with patch.dict(self.points, {2386: self.points[2385]}), self.assertRaisesRegex(ValueError, "at 2385"):
            self.replay()

    def test_corrupted_native_poll_fails_full_audit(self):
        read = astro_route.rows

        def altered(path, *args, **kwargs):
            for row in read(path, *args, **kwargs):
                if row[0] == "POLL" and row[2:7] == ["2", "856", "2", "26", "1"]:
                    row[5] = "10"
                yield row

        with patch.object(astro_route, "rows", altered):
            r = route.inspect(self.folder)
        self.assertFalse(r["passed"])
        self.assertIn("ValueError: P2 unbound input at 2385", r["errors"])
        self.assertIn("ValueError: P2 poll disagrees with relay at 2385", r["errors"])
        self.assertNotIn("controls", r)

    def test_other_pair7_placement_cannot_override_gaps(self):
        if not self.other.is_dir():
            self.skipTest("Pair 7 negative control not installed")
        r = route.inspect(self.other)
        self.assertFalse(r["passed"])
        self.assertEqual(r["placements"], [[6801, 15, 15]])
        self.assertEqual(r["errors"], ["ValueError: P2 poll disagrees with relay at 2779",
                                       "ValueError: Unbound bridge sample at 4621"])
        self.assertEqual(r["bridge_sample_gaps"], [4621, 6152])
        self.assertNotIn("controls", r)
