"""Offline socket and engine journal fixtures. python -B -m unittest qa.test_rodeo_mushroom"""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from qa import rodeo_mushroom as probe


START = (-2238.82, -17989.94, -8029.99)
LOW = (-2200.2383, -18014.8965, -8033.6973)
HIGH = (-2199.9612, -18020.6484, -8019.7676)
FIRST, SECOND = 336, 438
OFFSET = 19  # AI / MUSHROOM use the local clock, MOVE1 uses wire ticks.
OWNERS = "21 22 23 24"


def lerp(a, b, fraction):
    return tuple(x+(y-x)*fraction for x, y in zip(a, b))


def trajectory(t, upper):
    ramp = (-2218.58, -17989.71, LOW[2])
    turn = (LOW[0], LOW[1]+8, LOW[2])
    if t <= 45:
        return START
    if t <= 150:
        return lerp(START, ramp, (t-45)/105)
    if t <= 255:
        return lerp(ramp, turn, (t-150)/105)
    if t < FIRST:
        a = max(0, t-279)/56
        return (*lerp(turn, LOW, min(1, (t-255)/51))[:2], LOW[2]+2*a+14*a*(1-a))
    if upper and t >= SECOND:
        n = t-SECOND+1
        return (*HIGH[:2], HIGH[2]+2+17*n/60-n*(n-1)/360)
    n = t-FIRST+1
    point = lerp(LOW, HIGH, min(1, max(0, (n-30)/50))) if upper else LOW
    return (*point[:2], LOW[2]+2+25*n/60-n*(n-1)/360)


def capture(seat=2, upper=False, wait=0, upper_wait=0, revision=probe.PILOT_REVISION, pending=False):
    """Four complete subscriptions. Owner, native lease and sequence differ."""
    actor = 63 if upper else 61
    end = (SECOND if upper else FIRST)+wait+upper_wait+54
    first, second = FIRST+wait, SECOND+wait+upper_wait
    if pending:
        end = (second if upper else first)-1
    plan = dict(mode="direct", level="Rodeo_40", ticks=end, seat=seat, actor=actor,
                host="a"*64, sna=probe.SHA)
    if revision != 1:
        plan["pilot_revision"] = revision
    files = {"route.json": [json.dumps(plan)], "a.trace": ["VISIT 1 Rodeo_40"],
             "a.trace.ai": [], "a.interaction.log": [], "a.movement.log": [],
             "a.heading.log": [], "a.life.log": ["LIFE 60 0 0 0 0 0"], "a.world.log": [],
             "native.input.log": []}
    for slot in range(1, 5):
        files[f"p{slot}.log"] = [f"ID {slot}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                                 "ROSTER 15", f"GENERATIONS {OWNERS}", "LEVEL 1 Rodeo_40"]
    pilot = probe.Approach(seat, actor, revision)
    key = 0
    previous = START
    for t in range(1, end+1):
        # A waiting pad holds the last descending position until its
        # first AI pass. Keep the two rides independently variable.
        motion = t-min(wait, max(0, t-FIRST+1))
        motion -= min(upper_wait, max(0, motion-SECOND+1))
        point = trajectory(motion, upper)
        local, seq = t+OFFSET, (t-1)//3+1
        files["a.interaction.log"].append(f"LEVEL {t} {local} Rodeo_40")
        event = {first: 61, second: 63}.get(t)
        if event:
            prefix = f"Rodeo_40 {local} {event} 1 "
            files["a.trace.ai"].extend(prefix+node for node in (
                "eCond_HierIsSonOfActor 1", "eProc_FixePositionPerso -1", "eProc_ChangeComport -1",
                "eProc_ChangeComportReflex -1", "eProc_ChangeActionForce -1"))
            if seat == 1:
                files["a.trace"].extend([f"EDGE {local} Rodeo_40 1 0 0 0 3 10",
                                         f"EDGE {local} Rodeo_40 1 0 0 1 3 14"])
            else:
                files["a.life.log"].append(f"MUSHROOM{event} {local} {seat} {20+seat} {2**32+seat} 8")
        xyz = [" ".join(f"{v:.5f}" for v in (point if s == seat else START))
               for s in range(1, 5)]
        keys = [key if s == seat else 0 for s in range(1, 5)]
        common = [f"EXTRA {t} 12 {xyz[2]} 12 30 {xyz[3]} 12 30", f"MAXHP {t} 30 30",
                  f"SCENE {t} 0", f"EGATE {t} 0", f"KEYS {t} "+" ".join(map(str, keys))+" 1 2 3 4 0 0 0 0"]
        m = 1 << (seat-1)
        pad = f"PLATFORM {t} 2 61,32767,0,0,0,32767,0,R{m if motion == FIRST-1 else 0} " \
              f"63,0,32448,-4560,-32767,0,0,R{m if motion == SECOND-1 else 0}"
        world = (f"WORLD {t} 12 12 2 0 61,champ_devi,PHL_Actor_Model,142,0,0,-2200.24,-18014.9,-8033.7 "
                 "63,champ_devi,PHL_Actor_Model,174,0,0,-2199.96,-18020.6,-8019.77")
        pair = [f"STATE {t} {xyz[0]} 1 {xyz[1]}", pad, world]
        if t % 3 == 0 and t < end:
            frame = {l.split()[0]: l.split()[2:] for l in common+pair}
            new = pilot.command(t, frame)
        samples = []
        for s in range(1, 5):
            applied = seq if t > 3 else 0
            samples.extend([20+s, applied] if applied else [0, 0])
            if applied:
                files["native.input.log"].append(f"POLL {t} {s} {seq} {20+s} {keys[s-1]} 0 OK 0")
            if s > 1:
                before = previous if s == seat else START
                flags = 1
                if s == seat and (FIRST <= t <= first or SECOND+wait <= t <= second):
                    flags = 24 if t in (FIRST, SECOND+wait) else 25
                if event and s == seat:
                    pad_point = LOW if event == 61 else HIGH
                    before = (*pad_point[:2], pad_point[2]+2)
                location = " ".join(map(str, before))
                files["a.movement.log"].append(
                    f"MOVE1 {t} {s} {2**32+s} Rodeo_40 {keys[s-1]} 29439 {keys[s-1]} 767 {flags} 1 {location}")
            if s == seat and key & 15:
                files["a.heading.log"].append(
                    f"HEADING1 {t} {s} {2**32+s} Rodeo_40 {key} {20+s} {seq} 16385 0 1")
            peer = files[f"p{s}.log"]
            peer.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", f"SAMPLE {t} {applied}", *pair])
            if t % 3 == 0 and t < end:
                peer.append(f"INPUTT {seq+1} {new if s == seat else 0} {t}"+(" 16385" if s == seat else ""))
        files["a.world.log"].extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} {OWNERS}",
                                     f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
        if t % 3 == 0 and t < end:
            key = new
        previous = point
        files["native.input.log"].append(f"FRAME {t} {t}")
    return {name: "\n".join(lines)+"\n" for name, lines in files.items()}


class MushroomTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = capture()

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)

    def write(self, files):
        for name, contents in files.items():
            (self.folder/name).write_text(contents, encoding="ascii")

    def reject(self, name, before, after, error):
        self.assertIn(before, self.files[name])
        self.write({**self.files, name: self.files[name].replace(before, after, 1)})
        with self.assertRaisesRegex(ValueError, error):
            probe.audit(self.folder)

    def test_lower_guest_and_upper_chain(self):
        for seat in (2, 3, 4):
            with self.subTest(seat=seat):
                self.write(self.files if seat == 2 else capture(seat, True))
                report = probe.audit(self.folder)
                self.assertEqual(report["actor_leases"][seat], 2**32+seat)
                self.assertEqual(report["owner"], 20+seat)
                self.assertEqual([(r["tick"], r["recipient"]) for r in report["launches"]],
                                 [(FIRST, seat)] if seat == 2 else [(FIRST, seat), (SECOND, seat)])

    def test_primary_uses_edges_without_guest_dispatch(self):
        files = capture(1)
        self.write(files)
        self.assertEqual(probe.audit(self.folder)["pins"], [])
        self.write({"a.trace": files["a.trace"].replace("3 14", "3 13")})
        with self.assertRaisesRegex(ValueError, "P1 behavior"):
            probe.audit(self.folder)

    def test_unversioned_r13_wait_is_measured_from_acquisition(self):
        self.write(capture(wait=72, revision=1))
        result = probe.audit(self.folder)
        self.assertEqual(result["pilot_revision"], 1)
        launch, = result["launches"]
        self.assertEqual((launch["landing_tick"], launch["rider_ticks"], launch["tick"]),
                         (FIRST-1, 73, FIRST+72))
        self.assertAlmostEqual(launch["placement_step"], .41654, places=3)
        self.assertAlmostEqual(launch["rise"], 5.91113, places=3)

    def test_wait_must_be_continuous_exclusive_and_physically_attached(self):
        files = capture(wait=72)
        self.write(files)
        self.assertTrue(probe.audit(self.folder)["passed"])
        for replacement in ("R0", "R6"):
            # Change every peer as well: there is consensus, but no proof.
            tag = "PLATFORM 367 2 61,32767,0,0,0,32767,0,R2"
            self.write({name: text.replace(tag, tag[:-2]+replacement) for name, text in files.items()})
            with self.assertRaisesRegex(ValueError, "Interrupted|exclusive"):
                probe.audit(self.folder)
        self.write(files)
        row = "MOVE1 367 2 4294967298 Rodeo_40 0 29439 0 767 25"
        self.assertIn(row, files["a.movement.log"])
        self.write({"a.movement.log": files["a.movement.log"].replace(row, row[:-2]+"8")})
        with self.assertRaisesRegex(ValueError, "hierarchy/dynamics"):
            probe.audit(self.folder)

    def test_upper_transfers_before_cap_height_and_holds_through_wait(self):
        self.write(capture(upper=True, wait=72, upper_wait=90))
        result = probe.audit(self.folder)
        low, high = result["launches"]
        self.assertTrue(16 < result["transfer"]-low["tick"] < 30)
        self.assertEqual(high["landing_tick"], SECOND+72-1)
        self.assertEqual(high["rider_ticks"], 91)
        self.assertAlmostEqual(high["placement_step"], 17/60, places=4)
        frames = probe.host_frames(self.folder)
        self.assertTrue(all(frames[t]["KEYS"][1] == "0" for t in
                            range(high["landing_tick"], high["tick"]+17)))

    def test_guest_landed_without_upper_ai_is_still_a_failure(self):
        files = capture(upper=True, wait=70, upper_wait=90, revision=2, pending=True)
        first = SECOND+70-1
        last = first+90
        self.write(files)
        result = probe.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertEqual(result["pilot_revision"], 2)
        self.assertEqual([r["actor"] for r in result["launches"]], [61])
        self.assertEqual(result["pending_ride"], dict(actor=63, seat=2, landing_tick=first,
                         last_tick=last, rider_ticks=91, landing_xy_error=0, ride_flags=[(first, 174)],
                         attachment_checks=0))
        with self.assertRaisesRegex(ValueError, "no launch.*0 attachment checks"):
            probe.audit(self.folder)

        # A check at landing precedes integration; only the next one
        # can observe the ride. False conditions cannot count as launches.
        checks = "".join(f"Rodeo_40 {t+OFFSET} 63 1 eCond_HierIsSonOfActor 0\n"
                         for t in (first, first+1))
        self.write({"a.trace.ai": files["a.trace.ai"]+checks})
        with self.assertRaisesRegex(ValueError, "no launch.*1 attachment check"):
            probe.audit(self.folder)
        row = f"MOVE1 {last} 2 4294967298 Rodeo_40 0 29439 0 767 25"
        self.assertIn(row, files["a.movement.log"])
        self.write({"a.movement.log": files["a.movement.log"].replace(row, row[:-2]+"8")})
        result = probe.inspect(self.folder)
        self.assertNotIn("pending_ride", result)
        self.assertIn("hierarchy/dynamics", result["error"])

    def test_upper_miss_is_distinct_from_a_pending_ride(self):
        files = capture(upper=True, upper_wait=90, pending=True)
        self.write({name: text.replace("0,R2\nWORLD", "0,R0\nWORLD") for name, text in files.items()})
        result = probe.inspect(self.folder)
        self.assertFalse(result["passed"])
        self.assertNotIn("pending_ride", result)
        self.assertEqual(result["error"], "No platform contact on 63")

    def test_guest_pin_requires_local_clock_owner_generation_and_all_commands(self):
        for wrong in ("336 2 22 4294967298 8", "355 3 22 4294967298 8", "355 2 23 4294967298 8",
                      "355 2 22 22 8", "355 2 22 4294967298 7", ""):
            with self.subTest(wrong=wrong):
                self.reject("a.life.log", "MUSHROOM61 355 2 22 4294967298 8\n",
                            "MUSHROOM61 "+wrong+"\n" if wrong else "", "recipient")
        self.reject("a.movement.log", "MOVE1 336 2 4294967298", "MOVE1 336 2 4294967400", "lease")
        self.reject("a.movement.log", "-18014.8965 -8031.6973", "-18014.8965 -8033.6973", "placement")
        self.reject("native.input.log", "POLL 336 2 112 22", "POLL 336 2 112 23", "poll")
        self.reject("a.trace", "VISIT 1 Rodeo_40", "VISIT 1 Rodeo_40\nEDGE 355 Rodeo_40 1 0 0 0 3 10",
                    "P1 behavior")

    def test_socket_receipt_and_host_agreement(self):
        self.reject("p4.log", "ACTIVE 335 15", "ACTIVE 335 7", "ACTIVE")
        self.reject("p1.log", "SAMPLE 336 112", "SAMPLE 336 113", "SAMPLE")
        self.reject("p3.log", "INPUTT 4 0 9", "INPUTT 4 4 9", "command")
        self.reject("p2.log", "PLATFORM 335 2 61", "PLATFORM 335 2 60", "PLATFORM")
        self.reject("a.world.log", "OWNERS 335 21 22", "OWNERS 335 21 99", "owner")
        self.reject("a.heading.log", "16385 0 1", "16385 1 0", "axis")
        self.reject("a.trace.ai", "ChangeComportReflex", "ChangeComport", "Partial")
        self.reject("a.interaction.log", "LEVEL 336 355", "LEVEL 336 354", "clock")

    def test_rider_landing_and_independent_response(self):
        self.write(self.files)
        frames = probe.host_frames(self.folder)
        hits = probe.riders(frames)
        jumps = list(range(280, 298))
        steps = {(FIRST, 2): (24, (*LOW[:2], LOW[2]+2))}

        def verify():
            return probe.launch(frames, 2, 61, FIRST, hits, jumps, steps)

        self.assertGreater(verify()["rise"], 5.9)
        for mask in (1, 3, 4, 0):
            hits = [(FIRST-1, 61, mask)]
            with self.assertRaisesRegex(ValueError, "exclusive"):
                verify()
        hits = [(FIRST-1, 63, 2)]
        with self.assertRaisesRegex(ValueError, "exclusive"):
            verify()
        hits = [(FIRST-1, 61, 2)]
        jumps.append(FIRST-2)
        with self.assertRaisesRegex(ValueError, "Manual"):
            verify()
        jumps.pop()
        frames[FIRST]["STATE"][2] = "-8010"
        with self.assertRaisesRegex(ValueError, "recipient"):
            verify()
        frames[FIRST]["STATE"][2] = str(START[2])
        old = frames[FIRST-4]["STATE"][6]
        frames[FIRST-4]["STATE"][6] = frames[FIRST-1]["STATE"][6]
        with self.assertRaisesRegex(ValueError, "descending"):
            verify()
        frames[FIRST-4]["STATE"][6] = old
        for dz in (-.35, 0, .25, .411, .65, 4):
            for n in range(1, 17):
                frames[FIRST+n]["STATE"][6] = str(LOW[2]+2+25/60+n*dz)
            with self.assertRaisesRegex(ValueError, "impulse"):
                verify()

    def test_steering_waits_then_walks_east_and_turns_south(self):
        pilot = probe.Approach(2, 61)

        def command(t, point=START, scene=0, gate=0):
            return pilot.command(t, dict(SCENE=[str(scene)], EGATE=[str(gate)], WORLD=["12", "12"],
                                         MAXHP=[30, 30], KEYS=[0]*12, STATE=[*START, 1, *point],
                                         EXTRA=[12, *START, 12, 30, *START, 12, 30]))

        for t in range(3, 60, 3):
            self.assertEqual(command(t, scene=1), 0)
        self.assertEqual(command(60, gate=1), 0)
        for t in range(63, 105, 3):
            self.assertEqual(command(t), 0)
        self.assertEqual(command(105), 4)
        self.assertEqual(command(210, (-2218.58, -17989.71, LOW[2])), 5)
        self.assertEqual(command(312, (LOW[0], LOW[1]+8, LOW[2])), 1)
        self.assertEqual(command(336, (LOW[0], LOW[1]+4, LOW[2])), 17)
        self.assertEqual(command(357, (*LOW[:2], LOW[2]+4)), 0)
        self.assertEqual(command(381, (*LOW[:2], LOW[2]+2)), 0)

    def test_r13_coast_and_transfer_commands(self):
        # Observed offsets, not a resimulation of the changed controls.
        samples = [(492, .505, 1.617, 3.148), (495, .527, 1.225, 3.625),
                   (534, .506, -.481, 2.393), (537, .535, -.514, 1.737),
                   (609, .535, -.514, 1.737), (612, 0, 0, 3.233),
                   (630, 0, 0, 9.583), (633, 0, 0, 10.467)]
        for revision, expected in ((1, [1, 9, 0, 0, 0, 0, 0, 0]), (2, [1, 0, 0, 0, 0, 0, 0, 1])):
            pilot = probe.Approach(2, 63, revision)
            pilot.ready, pilot.start, pilot.ramp, pilot.turn, pilot.jump = 45, 162, 282, 441, 474
            commands = []
            for t, dx, dy, dz in samples:
                point = LOW[0]+dx, LOW[1]+dy, LOW[2]+dz
                frame = dict(SCENE=["0"], EGATE=["0"], WORLD=["12", "12"], MAXHP=[30, 30],
                             KEYS=[0]*12, STATE=[*START, 1, *point],
                             EXTRA=[12, *START, 12, 30, *START, 12, 30],
                             PLATFORM=["1", f"61,32767,0,0,0,32767,0,R{2 if 537 <= t <= 609 else 0}"])
                commands.append(pilot.command(t, frame))
            self.assertEqual(commands, expected)

    def test_r13_guest_cross_track_correction_preserves_v2_and_primary(self):
        # a6iin943 offsets from 63, sampled before and during the late
        # diagonal. Replay the same observations, not a simulated flight.
        samples = [(666, -.706, 3.373, 2.952), (669, -.745, 2.996, 3.235),
                   (681, -.897, 1.455, 3.869), (684, -.924, 1.074, 3.902)]
        for seat, revision, expected in ((2, 2, [1, 5]), (1, 3, [1, 5]), (2, 3, [5, 4])):
            pilot = probe.Approach(seat, 63, revision)
            pilot.ready, pilot.start, pilot.ramp, pilot.turn = 45, 162, 285, 444
            pilot.jump, pilot.transfer = 477, 633
            commands = []
            for t, dx, dy, dz in samples:
                point = HIGH[0]+dx, HIGH[1]+dy, HIGH[2]+dz
                p1, p2 = (point, START) if seat == 1 else (START, point)
                frame = dict(SCENE=["0"], EGATE=["0"], WORLD=["12", "12"], MAXHP=[30, 30],
                             KEYS=[0]*12, STATE=[*p1, 1, *p2], EXTRA=[12, *START, 12, 30, *START, 12, 30])
                commands.append(pilot.command(t, frame))
            self.assertEqual(commands[1::2], expected)

    def test_record_private_direct_only(self):
        async def fake_session(work, folder, ticks, seat, actor):
            self.assertTrue(work.is_dir())
            self.assertNotEqual(work, folder)
            self.assertEqual(Path(os.environ["OSO_PROFILE"]).parent, work)
            self.assertFalse(any(k.startswith(("OSO_TEST_", "R2_REGRESS_")) for k in os.environ))
            self.assertEqual(os.environ["OSO_AI_WATCH"], "1,61,63")
            self.assertEqual((ticks, seat, actor), (900, 2, 61))

        (self.folder/"patched").mkdir()
        (self.folder/"patched/local.json").write_text('{"gog":"dummy.exe"}')
        with patch.object(probe, "ROOT", self.folder), patch.object(probe, "layout", return_value=probe.SHA), \
                patch.object(probe, "host_hash", return_value="a"*64), patch.object(probe, "session", fake_session), \
                patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="yes", R2_REGRESS_CHEAT="yes"):
            folder = probe.record(900, 2, 61)
        plan = json.loads((folder/"route.json").read_text())
        self.assertEqual((plan["mode"], plan["pilot_revision"]), ("direct", 3))
        self.assertTrue((folder/"DIAGNOSTIC-DIRECT.txt").is_file())
        self.assertFalse(list(folder.glob("campaign*")))


if __name__ == "__main__":
    unittest.main()
