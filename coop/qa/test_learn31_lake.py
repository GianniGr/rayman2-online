"""Offline checks for #38 restart, the lake controls and #56 evidence."""
import asyncio
import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from abilities.early_route import DOWN, JUMP, LEFT, RIGHT, UP
from qa import learn31_lake as lake
from qa.controls_live import Frame, IDLE, ROOT


LOGS = ROOT/"buildlogs/evidence"
P1 = LOGS/"learn31-route-l09_0c0r"
P2 = LOGS/"learn31-route-d252nowa"
MISS = LOGS/"learn31-route-6264lmao"
WEST = LOGS/"learn31-lake-lwp2mz20"
HIT = LOGS/"learn31-lake-j60lywen"
EXIT = LOGS/"learn31-lake-cen0b547"
BAST = LOGS/"survey-96z_z6v5/01797358111679658800-sf5_rp89.trace"


def sample(t, pos, mask=0, seat=1):
    held = tuple(mask if j == seat else 0 for j in range(1, 5))
    return Frame(t, (pos,)*4, held, (1,)*4)


def peer_world(folder, first, last):
    """Feed recorded socket fields through the pilot's guest, without a listener."""
    async def read():
        guest = lake.LakeGuest(None, None, 1)
        with next(folder.glob("session-*.world.log")).open("rb") as stream:
            for line in stream:
                kind, tick, _ = line.split(None, 2)
                if int(tick) > last:
                    break
                if int(tick) >= first and kind in (b"EXTRA", b"KEYS", b"EGATE", b"CREDIT", b"WORLD"):
                    guest.buffered.append(line)
                    await guest.receive()
        return guest.world
    return asyncio.run(read())


class Controls(unittest.TestCase):
    def test_driver_is_bound_to_source_and_audit_replays_recorded_mode(self):
        opts = ["--route", str(P2)]
        self.assertTrue(lake.parse_args(opts+["--shelf-only"]).shelf_only)
        for invalid in ([], ["--direct"], opts+["--seat", "1"], opts+["--limit", "119"],
                        opts+["--limit", "12001"], opts+["--audit", "file"],
                        ["--audit", "file", "--shelf-only"]):
            with self.subTest(invalid=invalid), contextlib.redirect_stderr(io.StringIO()), \
                    self.assertRaises(SystemExit):
                lake.parse_args(invalid)
        with self.assertRaisesRegex(RuntimeError, "revision"):
            lake.Pilot(1, revision=99)

    @unittest.skipUnless((WEST/"frames.jsonl").exists(), "r17 P1 west capture unavailable")
    def test_p1_keeps_eastward_grab_and_can_escape_the_recorded_seam(self):
        pilot = lake.Pilot(1)
        with (WEST/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream)}
        commands = {}
        # After the first difference these are responses to old observations,
        # not evidence that the revised inputs moved P1.
        for t, row in rows.items():
            frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
            commands[t] = pilot.step(row["level"], frame, not row["scene"] and not row["gate"], row["pose"])
        change = next(t for t in rows if list(commands[t]) != rows[t]["sent"])
        self.assertEqual(change, 2330)
        self.assertEqual(rows[change]["held"][0], UP | RIGHT)
        self.assertGreater(rows[change]["xyz"][0][0]-rows[change-1]["xyz"][0][0], .08)
        self.assertEqual(rows[change]["sent"][0], LEFT)
        self.assertEqual(commands[change], (RIGHT, 0, 0, 0))
        self.assertEqual(pilot.reversals, [2419])
        self.assertEqual(pilot.west_drop, 2467)
        self.assertEqual([t for t, cmd in commands.items() if cmd[0] == DOWN], list(range(2467, 2479)))
        self.assertEqual((pilot.stop, pilot.reached), ("stalled_climb_lake_west", {"vines": 2330}))

    def test_vertical_correction_stops_on_height_and_applies_to_p1_since_v2(self):
        pos = (-174.91, 490.86, 16.07)
        for seat, revision in ((1, 1), (2, 1), (2, 2), (1, 2), (2, 3), (1, 3)):
            pilot = lake.Pilot(seat, revision=revision)
            pilot.leg += 1
            pilot.previous = pos
            pilot.climb(sample(10, pos, LEFT, seat), pos)
            mask = pilot.climb(sample(30, pos, LEFT, seat), pos)
            self.assertEqual(mask == DOWN, seat == 1 and revision >= 2)
            lower = (*pos[:2], 15.58)
            mask = pilot.climb(sample(37, lower, DOWN, seat), lower)
            self.assertIn(mask, (LEFT, RIGHT))
            self.assertFalse(pilot.reached)

    @unittest.skipUnless((HIT/"frames.jsonl").exists(), "r18 P1 overhang unavailable")
    def test_p1_brakes_before_hit_and_still_rejects_detachment(self):
        pilot = lake.Pilot(1)
        world = peer_world(HIT, 2772, 2814)
        with (HIT/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream)}
        changes = []
        for t, row in rows.items():
            pilot.observe(row, world.get(t, ()))
            frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
            command = pilot.step(row["level"], frame, not row["scene"] and not row["gate"], row["pose"])
            if list(command) != row["sent"]:
                changes.append(t)
                self.assertEqual(command, IDLE)
        self.assertEqual(changes, list(range(2797, 2814)))
        self.assertEqual((pilot.fish_wait, pilot.fish_release), (2797, None))
        self.assertEqual((rows[2813]["hp"][0], rows[2814]["hp"][0]), (30, 27))
        self.assertGreater(rows[2813]["xyz"][0][0]-rows[2812]["xyz"][0][0], .08)
        self.assertEqual(lake.piranha_height(world[2814]), 26.3925)
        self.assertEqual((pilot.stop, pilot.reached["overhang"]), ("lost_wall_arc", 2772))
        self.assertNotIn("arc", pilot.reached)

    @unittest.skipUnless((EXIT/"frames.jsonl").exists(), "r17 #31 cycle unavailable")
    def test_falling_fish_allows_steering_but_cannot_earn_arc(self):
        # Exercise only the decision at a stationary wall pose, using the
        # complete #31 cycle from P2. These are not new traversal frames.
        pilot = lake.Pilot(1)
        pilot.leg = next(i for i, p in enumerate(pilot.course) if p[0] == "arc")
        pilot.started, pilot.side = 2707, RIGHT
        pilot.previous = pos = (-150.058, 471.228, 26.086)
        world = peer_world(EXIT, 2708, 2809)
        for t in range(2708, 2810):
            pilot.observe(dict(level=lake.SOURCE, tick=t), world[t])
            command = pilot.step(lake.SOURCE, sample(t, pos), True, [30 << 16]*4)
            self.assertEqual(command, (LEFT, 0, 0, 0) if 2766 <= t < 2809 else IDLE)
        self.assertEqual((pilot.fish_wait, pilot.fish_release), (2708, 2766))
        self.assertEqual((pilot.stop, pilot.reached), ("stalled_climb_arc", {}))

    def test_missing_wrong_or_rising_fish_does_not_clear_crossing(self):
        pilot = lake.Pilot(1)
        pilot.leg = next(i for i, p in enumerate(pilot.course) if p[0] == "arc")
        pos = (-150, 471.2, 26)
        fish = b"31,piranha,MIC_PiranhaSaut,46,0,0,-146.661,470.396,"
        for t, actor in enumerate((fish+b"25", fish.replace(b"470.396", b"494.614")+b"0",
                                   fish.replace(b"31,", b"32,")+b"0", fish+b"21", fish+b"21.2"), 1):
            pilot.observe(dict(level=lake.SOURCE, tick=t), [b"30", b"30", b"1", b"0", actor])
            self.assertEqual(pilot.climb(sample(t, pos), pos), 0)
        self.assertIsNone(pilot.fish_release)

    def test_runup_waits_for_release_and_times_jump_from_echo(self):
        for seat in (1, 2):
            pilot = lake.Pilot(seat)
            pos = (-178.6, 499, 12.37)
            for t in range(1, 101):
                command = pilot.step(lake.SOURCE, sample(t, pos), t > 55, IDLE)
                self.assertEqual(command[seat-1], UP if t == 100 else 0)
                self.assertEqual(sum(command), command[seat-1])
            self.assertEqual((pilot.started, pilot.reached, pilot.target[0]), (100, {}, "vines"))
            for t in range(101, 125):
                p = (pos[0], pos[1]-.14*(t-100), pos[2])
                command = pilot.step(lake.SOURCE, sample(t, p, UP, seat), True, [2 << 16]*4)
                if command[seat-1] & JUMP:
                    break
            self.assertTrue(command[seat-1] & JUMP)
            self.assertTrue(496 < p[1] < 497)
            request = t
            for t in range(request+1, request+14):
                command = pilot.step(lake.SOURCE, sample(t, p, UP, seat), True, IDLE)
                if pilot.stop:
                    break
            self.assertEqual((command, pilot.stop), (IDLE, "unapplied_vines"))
            self.assertEqual(pilot.snapshot()["flights"]["vines"]["takeoff"], p)
            self.assertEqual(pilot.reached, {})

    @unittest.skipUnless((MISS/"frames.jsonl").exists(), "r17 onward miss unavailable")
    def test_r17_standing_jump_replaced_with_runup(self):
        with (MISS/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream) if r["tick"] >= 2117}
        pilot = lake.Pilot(1)
        for t in range(2117, 2178):
            row = rows[t]
            frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
            command = pilot.step(row["level"], frame, not row["scene"] and not row["gate"], row["pose"])
        self.assertTrue(rows[2177]["sent"][0] & JUMP)
        self.assertEqual(command, (UP, 0, 0, 0))
        self.assertEqual(pilot.jumps, {})
        self.assertGreater(rows[2216]["xyz"][0][1], 496)
        self.assertLess(rows[2246]["xyz"][0][2], 12.5)

    def test_shelf_needs_sixty_neutral_frames_before_optional_departure(self):
        for shelf_only in (True, False):
            pilot = lake.Pilot(2, shelf_only=shelf_only)
            pilot.leg = len(pilot.course)-1
            pilot.previous = pos = lake.lake.SHELF[1:]
            pilot.started = 1
            pilot.jumps["shelf"] = dict(request=1, applied=3, released=21)
            for t in range(60, 151):
                mask = 1 if t == 90 else 0
                self.assertEqual(pilot.step(lake.SOURCE, sample(t, pos, mask, 2), True, IDLE), IDLE)
                self.assertEqual(pilot.shelf is not None, t == 150)
            self.assertEqual(pilot.stop, "observation_end" if shelf_only else None)
            if not shelf_only:
                self.assertEqual(pilot.step(lake.SOURCE, sample(151, pos), True, IDLE), (0, 6, 0, 0))
            with self.assertRaisesRegex(RuntimeError, "supported lake shelf"):
                lake.crossing(pilot, {}, {}, set(), set(), {}, {})

    def test_contact_is_strict_3d_and_only_releases_input(self):
        pilot = lake.Pilot(1)
        pilot.started, pilot.shelf = 1, 70
        x, y, z = lake.PORTAL
        pilot.previous = (x-5, y-3, z-2)
        self.assertNotEqual(pilot.step(lake.SOURCE, sample(71, pilot.previous), True, IDLE), IDLE)
        self.assertEqual(pilot.step(lake.SOURCE, sample(72, (x-4, y-3, z-2)), True, IDLE), IDLE)
        self.assertEqual(pilot.step(lake.SOURCE, sample(73, (x, y, z)), False, IDLE), IDLE)
        self.assertEqual((pilot.contact, pilot.arrival, pilot.stop), (72, None, None))
        self.assertEqual(pilot.step(lake.SOURCE, sample(793, (x, y, z)), True, IDLE), IDLE)
        self.assertEqual(pilot.stop, "blocked_ride")

    def test_destination_waits_for_movie_without_requiring_encounter_gate(self):
        pilot = lake.Pilot(1)
        pilot.shelf, pilot.contact = 50, 100
        for t in range(201, 497):
            scene = 385 <= t < 450
            pilot.observe(dict(level=lake.TARGET, gate=0, scene=scene))
            command = pilot.step(lake.TARGET, sample(t, (18, 68, -60)), not scene, IDLE)
            self.assertEqual(command, IDLE if t < 496 else (1, 0, 0, 0))
        self.assertEqual((pilot.arrival, pilot.destination.release), (201, 450))


class Evidence(unittest.TestCase):
    @unittest.skipUnless((HIT/"frames.jsonl").exists(), "r18 P1 overhang unavailable")
    def test_revision_two_reaudits_as_physical_wall_loss(self):
        with contextlib.redirect_stdout(io.StringIO()):
            proof = lake.audit(HIT)
        self.assertEqual((proof["complete"], proof["shelf_complete"], proof["stop"], proof["last_tick"],
                          proof["last_clip"], proof["reached"]["overhang"], proof["reversals"]),
                         (False, False, "lost_wall_arc", 2814, 127, 2772, [2402]))
        self.assertNotIn("arc", proof["reached"])
        self.assertIsNone(proof["west_drop"])
        self.assertNotIn("fish_wait", proof)

    @unittest.skipUnless((WEST/"frames.jsonl").exists(), "r17 P1 west capture unavailable")
    def test_original_p1_stall_reaudits_at_same_wire_tick(self):
        with contextlib.redirect_stdout(io.StringIO()):
            proof = lake.audit(WEST)
        self.assertEqual((proof["complete"], proof["stop"], proof["last_tick"], proof["reversals"]),
                         (False, "stalled_climb_lake_west", 2551, [2342, 2419]))
        self.assertNotIn("west_drop", proof)

    @unittest.skipUnless((EXIT/"frames.jsonl").exists(), "r17 P2 exit unavailable")
    def test_original_p2_earned_exit_and_controls_reaudit(self):
        with contextlib.redirect_stdout(io.StringIO()):
            proof = lake.audit(EXIT)
        self.assertTrue(proof["complete"] and proof["shelf_complete"])
        self.assertEqual((proof["shelf"], proof["exit"]["seat"], proof["exit"]["trigger"],
                          proof["exit_tick"], proof["arrival"], proof["revision"]),
                         (3618, 2, 3697, 3886, 3887, 7))
        self.assertEqual([m["seat"] for m in proof["moves"]], [1, 1, 2, 3, 4])
        self.assertNotIn("west_drop", proof)

    @unittest.skipUnless((MISS/"frames.jsonl").exists(), "r17 onward miss unavailable")
    def test_partial_marker_window_binds_all_four_leases_and_commands(self):
        # Replay an existing neutral window at #38 in isolation, not as a restore.
        with (MISS/"frames.jsonl").open() as stream:
            rows = {r["tick"]: r for r in map(json.loads, stream) if 2120 <= r["tick"] <= 2159}
        with tempfile.TemporaryDirectory() as work, \
                patch.multiple(lake.exit30, SOURCE=lake.SOURCE, TARGET=lake.TARGET):
            folder = Path(work)
            world = folder/"session-window.world.log"
            with next(MISS.glob("session-*.world.log")).open("rb") as stream:
                data = b"".join(line for line in stream if int(line.split(None, 2)[1]) in rows)
            world.write_bytes(data)
            with (MISS/"inputs.jsonl").open() as stream:
                (folder/"inputs.jsonl").write_text("".join(
                    line for line in stream if json.loads(line)[2] in ("TIMED", "HEADING")))

            def replay():
                result = {}
                pilot = lake.Pilot(1)
                lake.replay(folder, rows, dict(limit=len(rows)), pilot, [], {}, None, None, result)
                return pilot.stop, result["owners"]

            self.assertEqual(replay(), ("limit", (1, 2, 3, 4)))
            world.write_bytes(data.replace(b"OWNERS 2150 1 2 3 4", b"OWNERS 2150 1 2 3 5"))
            with self.assertRaisesRegex(RuntimeError, "Lost owner"):
                replay()
            world.write_bytes(data)
            rows[2141]["sent"][0] = UP
            with self.assertRaisesRegex(RuntimeError, "pilot command"):
                replay()

    @unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (P1, P2)), "r17 earned sources unavailable")
    def test_real_markers_bind_seat_layout_and_first_shared_world(self):
        for source, seat, tick, count, checksum in (
                (P1, 1, 2213, 3, "6f683d2c"), (P2, 2, 2124, 0, "d3048c77")):
            with self.subTest(seat=seat), contextlib.redirect_stdout(io.StringIO()):
                start, before = lake.source_proof(source)
                self.assertEqual((start["seat"], start["base"], start["revision"]),
                                 (seat, tick, 3 if seat == 1 else 1))
                record = before[3]
                lines = lake.applied_lines(record[2])
                self.assertEqual(len(lines), 2+count)
                self.assertEqual(lines[1], f"APPLIED Learn_31 {tick} OSC5 3 0 0 52 {checksum}")
                with (source/"frames.jsonl").open() as stream:
                    marker = next(r for r in map(json.loads, stream) if r["tick"] == tick)
                # The published CP2 regroups all four; the live marker
                # positions leave three seats at the original spawn.
                row = dict(marker, tick=tick+1, held=IDLE)
                with self.assertRaisesRegex(RuntimeError, "roster"):
                    lake.first_frame(row, record)
                row["xyz"] = tuple(map(tuple, lake.exit30.positions(record)))
                lake.first_frame(row, record)
                row["cells"][0] ^= 64
                with self.assertRaisesRegex(RuntimeError, "World"):
                    lake.first_frame(row, record)
                with self.assertRaisesRegex(RuntimeError, "committed Bast_20"):
                    lake.committed(source, before, tick, marker["cells"])

    def test_diagnostic_and_incomplete_sources_cannot_be_staged(self):
        with tempfile.TemporaryDirectory() as work:
            copy = Path(work)
            with self.assertRaisesRegex(RuntimeError, "Diagnostic"):
                lake.stage(LOGS/"diagnostic-learn31-route-fnliyjcx", copy)
            with patch.object(lake.lake, "audit", return_value=dict(mode="earned", complete=False)), \
                    self.assertRaisesRegex(RuntimeError, "Incomplete earned"):
                lake.stage(MISS, copy)
            self.assertFalse(list(copy.iterdir()))

    @unittest.skipUnless(BAST.exists(), "Bast_20 survey unavailable")
    def test_real_movie_outlasts_entry(self):
        visit, = lake.parse_trace(BAST.read_bytes())
        with self.assertRaisesRegex(RuntimeError, "movie release"):
            lake.opening(visit, 300)
        self.assertEqual(lake.opening(visit, 612), dict(entry_end=300, scene_end=612))

    def test_bound_portal_rejects_wrong_owner_child_loss_and_other_selector(self):
        # Isolated rule observations only; never produce a campaign or a capture.
        pilot = lake.Pilot(2)
        pilot.shelf, pilot.contact = 101, 106
        x, y, z = lake.PORTAL
        frames = {t: Frame(t, [(0, 0, 0), (x-6.9+.2*(t-101), y, z), (0, 0, 0), (0, 0, 0)],
                           (0, 4, 0, 0), IDLE) for t in range(101, 115)}
        clock = {t: t-100 for t in frames}
        rows = [(0, local, (lake.SOURCE, 56, 26, 36, 0, old, new))
                for local, old, new in ((1, 1, 3), (7, 3, 5), (9, 5, 4), (13, 4, 2))]
        rows.insert(3, (0, 12, (lake.SOURCE, 65540, 0, 14, 0, 3, 9)))
        visit = dict(rows=rows, boundary=dict(tick=114))
        calls = [
            "7 56 1 eFunc_DistanceToPerso -1", "7 56 1 eCond_Lesser 1", "7 56 1 PORTAL_RANGE_SEAT 2",
            "9 56 1 eFunc_GenerateObject -1", "9 56 1 eCond_Alw_IsMine 1",
            *(f"{t} 56 1 {node}" for t in range(10, 14) for node in
              ("eCond_Alw_IsMine 1", "eProc_SetPersoAbsolutePosition -1")),
            "13 56 1 eCond_Equal 1", "14 56 1 eProc_SetUsedExitIdentifier -1",
            "14 56 20 eCond_Equal 1", "14 56 20 eProc_ChangeMap -1"]
        raw = "".join("Learn_31 "+line+"\n" for line in calls)

        def verify(text):
            with patch.object(Path, "open", return_value=io.StringIO(text)):
                return lake.native_exit(visit, Path("a.trace"), clock, frames, pilot, {106, 107},
                                        set(frames), set(frames))

        self.assertEqual(verify(raw)["trigger"], 107)
        for old, new in (("SEAT 2", "SEAT 1"), ("IsMine 1", "IsMine 0"), ("56 20", "56 3"),
                         ("13 56 1 eCond_Equal 1", "13 56 1 eCond_Equal 0")):
            with self.subTest(old=old), self.assertRaises(RuntimeError):
                verify(raw.replace(old, new))
        rows.pop(3)
        with self.assertRaisesRegex(RuntimeError, "child"):
            verify(raw)


if __name__ == "__main__":
    unittest.main()
