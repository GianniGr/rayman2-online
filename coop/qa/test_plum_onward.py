"""Offline pair 5 replay, journal mutations and hypothetical control responses."""
import math
import os
from pathlib import Path
import unittest
from unittest.mock import patch

from qa import plum_relocation as m
from qa.earned_drop import intersections, triangles


ARCHIVE = Path(os.environ.get("T106_EVIDENCE", Path(__file__).resolve().parents[1]/"buildlogs/evidence"))/"diagnostic-plum-relocation-r5gl5bsn"


class PairFive(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.trace, = ARCHIVE.glob("*.trace")
        cls.frames = m.host_frames(ARCHIVE)
        cls.points = {t: m.pose(f) for t, f in cls.frames.items()}
        cls.keys = {t: tuple(map(int, f["KEYS"][:4])) for t, f in cls.frames.items()}
        cls.report = m.inspect(ARCHIVE)
        cls.samples = m.inputs(cls.trace, cls.frames, cls.keys, cls.report)

    def test_receipts_do_not_override_failed_walks(self):
        r = self.report
        self.assertEqual("6a82ce08923ddb6cd87361b43803bfbd2f19cec7e25ceb9a6c02d06709ecf3ef", r["host"])
        self.assertEqual(r["errors"], ["ValueError: P1 did not independently walk; P4 did not independently walk"])
        self.assertFalse(r["passed"])
        self.assertTrue(r["peer_agreement"])
        self.assertEqual(r["eco"]["pins"], [4239])
        self.assertEqual(r["ride143"]["all_four"], [4402, 5987])
        self.assertEqual(r["ride143"]["remaining"], [5988, 6216])
        self.assertEqual(r["cage"]["sight"], 5596)
        self.assertFalse(r["cage"]["rescue"])
        self.assertEqual(r["relocation"], dict(controller=250, owner=2, target=247, warp=6173,
                                               placed=6217, apparition=6241))
        self.assertEqual([r["controls"][s]["passed"] for s in m.SEATS], [False, True, True, False])
        self.assertEqual(r["key"], dict(actor=46, owner=2, take=6900, held=6900,
                                        presses=[6593, 6629], stationary_through=7200))

    def test_reject_forgeries_in_native_channels(self):
        original = m.rows
        for target, new, why in (
                ("CAGE_RULE Plum_10 5596 51 6 2 0 1", "CAGE_RULE Plum_10 5596 51 6 2 1 1", "cage"),
                ("CAGE_RULE Plum_10 5596 51 6 2 0 1", "", "cage"),
                ("CAGE_RULE Plum_10 5596 51 6 2 0 1", "CAGE_GRANT Plum_10 5596 51 886 0 2097152 0 1", "probe"),
                ("EDGE 5596 plum_10 51 25 30 0 6 2", "EDGE 5596 plum_10 51 25 30 0 6 3", "cage"),
                ("Plum_10 4239 223 1 ECO_OWNER_SEAT 2", "Plum_10 4239 223 1 ECO_OWNER_SEAT 1", "ECO"),
                ("Plum_10 4239 223 1 eProc_SetTransparency -1", "", "ECO"),
                ("plum_10 6173 250 2 eProc_ChangePersoSighting -1", "", "P200"),
                ("EDGE 6241 plum_10 1 0 0 1 4 14", "", "post-gather"),
                ("SUPPORT 5596 0 143 4 0 11", "", "pre-step support")):
            def mutate(path):
                for row in original(path):
                    if row == target.split():
                        if new:
                            yield new.split()
                    else:
                        yield row
            with self.subTest(row=target, new=new), patch.object(m, "rows", mutate):
                with self.assertRaisesRegex(ValueError, why):
                    m.native(self.trace, self.frames, self.report.copy())

    def test_key_and_cage_cannot_be_inferred_from_world_alone(self):
        r = self.report
        events = r["pilot"]["events"]
        for t, tag in ((6899, 101), (6900, 29), (7120, 32)):
            frame = self.frames[t]
            world = [x.rsplit(",", 1)[0]+","+str(tag) if x.startswith("46,") else x for x in frame["WORLD"]]
            with self.subTest(t=t), patch.dict(frame, WORLD=world), self.assertRaises(ValueError):
                m.key_contact(self.frames, self.points, self.keys, events, *self.samples, r.copy())
        with patch.dict(r["key_lifetime"], bits=[]), self.assertRaisesRegex(ValueError, "lifetime"):
            m.key_contact(self.frames, self.points, self.keys, events, *self.samples, r.copy())
        cells = list(self.frames[5596]["CELLS"])
        cells[27] = str(0x200000)
        with patch.dict(self.frames[5596], CELLS=cells), self.assertRaisesRegex(ValueError, "rescue"):
            m.native(self.trace, self.frames, r.copy())

    def test_rev8_identical_prefix_and_failed_walk_stops_before_run(self):
        for seat in m.SEATS:
            old, new = (m.Pilot(seat, revision=v) for v in (7, 8))
            for t in range(3, 6255, 3):
                self.assertEqual(old.command(t, self.frames[t]), new.command(t, self.frames[t]))
            self.assertEqual(new.events["release"], 6249)
            for t in range(6255, 6502, 3):
                key = new.command(t, self.frames[t])
            self.assertEqual(key, 0)
            self.assertEqual(new.events["stop"], 6501)

    def test_rev8_walk_windows_and_neutral_tail(self):
        # A controlled response for each seat, not gameplay footage. Four
        # different motions with different delays and no passive displacement.
        release = 6249
        schedule = [(3, 1, 0, 1), (2, 10, m.D, -m.D), (4, 5, -m.D, m.D), (1, 8, 1, 0)]
        bots = [m.Pilot(s, revision=8) for s in m.SEATS]
        for bot in bots:
            bot.events.update(warp=6174, release=release)
            bot.last = self.points[release]
        points = self.points.copy()
        keys, steps, axes, floor = {}, {}, set(), {}
        for t in range(release+1, 6502):
            pos = list(points[t-1])
            masks = [0]*4
            for j, (s, mask, dx, dy) in enumerate(schedule):
                age = t-release-54*j
                if 8 <= age < (26 if s in (1, 4) else 23):
                    masks[s-1] = mask
                    axes.add((t, s))
                    x, y, z = pos[s-1]
                    pos[s-1] = (x+.072*dx, y+.072*dy, z)
                floor[t, s] = True
                if s > 1:
                    steps[t, s] = (1, points[t-1][s-1])
            keys[t], points[t] = masks, pos
            if t % 3 == 0:
                a, b, c, d = [list(map(str, q)) for q in pos]
                frame = dict(self.frames[t], STATE=a+["1"]+b, EXTRA=["12"]+c+["12", "30"]+d+["12", "30"])
                actual = [bot.command(t, frame) for bot in bots]
                if t < 6501:
                    self.assertEqual(actual, [mask if 6 <= t-release-54*j < (24 if s in (1, 4) else 21)
                                              else 0 for s, mask, j in ((1, 8, 3), (2, 10, 1), (3, 1, 0), (4, 5, 2))])
        self.assertTrue(actual[1] & m.RIGHT)
        self.assertFalse(any("stop" in bot.events for bot in bots))
        self.assertEqual(m.probes(points, keys, release, steps, axes, floor, {"revision": 8}), [])
        self.assertTrue(m.probes(points, keys, release, steps, set(), floor, {"revision": 8}))

    def test_retail_carry_corridor_and_brake(self):
        m.layout()
        data = m.mask_profiles.image(m.mask_profiles.levels(), m.MAP)
        w, p = m.cage_readers(data)
        faces = [f for obj in (0x47cb0, 0x481c4, 0x47fbc) for f in triangles(data, p, obj)]

        def surface(x, y):
            _, (elem, _), hit = min(intersections(faces, (x, y, -70), (x, y, -120)))
            self.assertIn(elem, (0xd7780, 0xd769c, 0xd53f4))
            self.assertEqual(w(p(p(elem)+12)), 0x40001)
            return hit

        for y in (-239.61, -238.46, -237.31):
            samples = [surface(261+i/10, y) for i in range(131)]
            self.assertTrue(all(-.06 < b[2]-a[2] < .001 for a, b in zip(samples, samples[1:])))
            self.assertAlmostEqual(samples[-1][2], m.EAST[2], places=2)
        # Feed the archived key and #55 positions until the new command.
        bot = m.Pilot(2, revision=8)
        bot.events.update(release=6249, warp=6174)
        # Enter just after the separately checked walk gate, on the
        # recorded run-up. The first polling step is at release+RUN+3.
        for t in range(6504, 7048, 3):
            cmd = bot.command(t, self.frames[t])
            if 6900 <= t < 7047:
                self.assertEqual(cmd, 0)
        self.assertEqual(bot.events["held46"], 6900)
        self.assertEqual(bot.events["carry46"], 7047)
        self.assertEqual(cmd, m.RIGHT)
        # Synthetic walk at 0.105 units/tick on the installed collision
        # surface. A real run must supply all input, step and floor logs.
        frames, points = self.frames.copy(), self.points.copy()
        keys, steps, axes, ground = {}, {}, set(), set()
        for t in range(7048, 7201):
            old = points[t-1][1]
            x, y, z = surface(old[0]+(.105 if cmd else 0), old[1])
            points[t] = list(points[t-1])
            points[t][1] = (x, y, z)
            world = list(frames[t]["WORLD"])
            idx, = [j for j, entry in enumerate(world) if entry.startswith("46,")]
            world[idx] = f"46,boule_magique,SUN_magic_key,14,0,0,{x},{y},{z+1.6},45"
            frames[t] = dict(frames[t], WORLD=world, STATE=frames[t]["STATE"][:4]+list(map(str, (x, y, z))))
            keys[t] = [0, cmd, 0, 0]
            steps[t, 2] = (1, old)
            ground.add(t)
            if cmd:
                axes.add((t, 2))
            if t % 3 == 0:
                cmd = bot.command(t, frames[t])
        args = frames, points, keys, bot.events, steps, axes
        result = {}
        m.carry_east(*args, ground, result)
        self.assertLess(math.dist(result["east"]["end"], m.EAST), .6)
        # Splice the hypothetical tail onto the actual grounded approach.
        # Check the take-to-carry seam as well as the east stop in isolation.
        before, headings, floor, held = self.samples
        combined = dict(self.report, revision=8)
        m.key_contact(frames, points, {**self.keys, **keys}, bot.events, {**before, **steps},
                      headings | axes, floor, {u for u in held if u <= 7047} | ground, combined)
        self.assertEqual(combined["key"]["stationary_through"], 7047)
        self.assertEqual(combined["east"], result["east"])
        with self.assertRaisesRegex(ValueError, "carry"):
            m.carry_east(*args, ground-{7100}, {})
        with self.assertRaisesRegex(ValueError, "earned"):
            m.carry_east(*args[:-1], set(), ground, {})
        with patch.dict(keys, {7100: [0, m.FIRE, 0, 0]}), self.assertRaisesRegex(ValueError, "carry"):
            m.carry_east(*args, ground, {})
