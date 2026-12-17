"""Offline matrix checks: synthetic wire, movement, and mocked process boundaries."""
import asyncio
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

from qa import map_matrix as matrix


def simulate(ticks=300, change=None, drive="normal", kind=matrix.Probe):
    """Simulate a 3-tick relay delay. No sockets, game data or host required."""
    probe = kind("Test_00", ticks)
    delayed = [matrix.IDLE] * 3
    xyz = [[0., 0., 0.] for _ in range(4)]
    for t in range(1, ticks + 1):
        delayed.append(probe.inputs)
        held = delayed.pop(0)
        for i, mask in enumerate(held):
            if mask:
                if drive == "normal" or (drive == "solo_only" and not all(held)):
                    xyz[i][int(mask > 2)] += .02 if mask in (1, 4) else -.02
                elif drive == "shared":
                    xyz[i][0] += .02
                elif drive == "gravity":
                    xyz[i][2] -= .1
                elif drive == "warp":
                    xyz[i][0] += 3.
                elif drive == "party":
                    for seat in xyz:
                        seat[0] += .02
        parts = dict(ACTIVE=["15"], SCENE=["0"], EGATE=["0"], LIFE=["0"],
                     KEYS=list(map(str, held)), WORLD=["10", "10", "0", "0"],
                     STATE=list(map(str, [*xyz[0], 1, *xyz[1]])),
                     EXTRA=list(map(str, [12, *xyz[2], 10, 10, *xyz[3], 10, 10])))
        row = [t, "Test_00", 1, 15, (1, 2, 3, 4), parts]
        if change:
            change(t, row)
        if not probe.observe([row] * 4):
            break
    return probe.result()


class AnalysisTests(unittest.TestCase):
    def test_idle_only_detects_guest_damage_even_in_a_movie(self):
        def movie(t, row):
            row[-1]["SCENE"] = ["14"]
            row[-1]["EXTRA"][8] = str(500-t)
            if t >= 322:
                row[-1]["EXTRA"][9] = "8"
        result = simulate(420, movie, kind=matrix.IdleProbe)
        self.assertEqual(result["reason"], "idle_damage")
        self.assertEqual(result["seats"][3]["first_damage"], 322)
        self.assertEqual(result["seats"][3]["min_z"], 80)
        self.assertEqual(result["neutral_ticks"], 420)
        self.assertEqual(simulate(kind=matrix.IdleProbe)["status"], "idle_observed")

    def test_balanced_durations_and_long_intro(self):
        self.assertEqual(matrix.DEFAULT_TICKS, 522)
        for duration, rounds in ((300, 2), (420, 3), (521, 3), (522, 4), (600, 4), (3600, 31)):
            masks = [set() for _ in range(4)]

            def capture(t, row):
                held = row[-1]["KEYS"][:4]
                if held.count("0") == 3:
                    for seat, mask in enumerate(held):
                        if mask != "0":
                            masks[seat].add(int(mask))
            result = simulate(duration, capture)
            self.assertEqual(result["status"], "responsive")
            self.assertEqual([s["trials"] for s in result["seats"]], [rounds] * 4)
            if rounds >= 4:
                self.assertEqual(masks, [{1, 2, 4, 8}] * 4)

        def intro(t, row):
            if t <= 3078:
                row[-1]["SCENE"] = ["27"]
        result = simulate(3600, intro)
        self.assertEqual(result["status"], "responsive")
        self.assertEqual(result["releases"][0]["start"], 3079)
        self.assertEqual([s["trials"] for s in result["seats"]], [4] * 4)

    def test_all_seats_have_independent_trials_and_release(self):
        for ticks in (300, 420, 600):
            result = simulate(ticks)
            self.assertEqual(result["status"], "responsive")
            self.assertEqual(result["owned_ticks"], ticks)
            self.assertEqual(result["agreed_ticks"], ticks)
            # Even an awkward budget must allow a full final release after lag.
            self.assertGreaterEqual(result["end_neutral"], 7)
            for seat in result["seats"]:
                self.assertGreaterEqual(seat["echoes"], 2)
                self.assertTrue(seat["moved"])
                self.assertEqual(seat["idle_xy"], 0)

    def test_distinct_common_ticks_are_separate_from_solo_motion(self):
        result = simulate(drive="stationary")
        distinct = result["simultaneous"]
        self.assertEqual(distinct["masks"], (1, 2, 4, 8))
        self.assertTrue(distinct["confirmed"])
        self.assertEqual(distinct["common_ticks"], 15)
        first, last = distinct["ticks"]
        self.assertEqual(last - first + 1, distinct["longest"])
        self.assertTrue(all(s["trials"] == 2 and not s["moved"] for s in result["seats"]))
        self.assertEqual(result["status"], "incomplete")

    def test_echo_is_not_simultaneous_motion(self):
        for drive in ("solo_only", "shared", "normal"):
            result = simulate(drive=drive)
            distinct = result["simultaneous"]
            self.assertTrue(distinct["confirmed"])
            self.assertTrue(all(s["moved"] for s in result["seats"]))
            physical = distinct["physical"]
            self.assertEqual(physical["distinct_motion"], drive == "normal")
            self.assertEqual(physical["common_moving_steps"], 0 if drive == "solo_only" else 14)
            self.assertEqual(len(physical["separation_xy"]), 6)
            for seat in physical["seats"]:
                self.assertEqual(seat["xy"], 0 if drive == "solo_only" else .28)
                self.assertEqual(seat["relative_xy"], .56 if drive == "normal" else 0)
            if drive == "solo_only":
                self.assertTrue(all(a == b for a, b in physical["separation_xy"].values()))

    def test_solo_proofs_do_not_cover_missing_or_fragmented_distinct_echoes(self):
        for fragmented in (False, True):
            def drop_fourth(t, row):
                keys = row[-1]["KEYS"]
                if all(map(int, keys)) and (not fragmented or t % 6 == 0):
                    keys[3] = "0"
            result = simulate(change=drop_fourth)
            self.assertTrue(all(s["moved"] for s in result["seats"]))
            distinct = result["simultaneous"]
            self.assertFalse(distinct["confirmed"])
            self.assertEqual(result["status"], "incomplete")
            if fragmented:
                self.assertGreater(distinct["common_ticks"], 10)
                self.assertLess(distinct["longest"], 6)
            else:
                self.assertEqual(distinct["common_ticks"], 0)

    def test_no_credit_for_gravity_warp_drift_or_party_motion(self):
        for drive in ("gravity", "warp", "stationary", "party"):
            result = simulate(drive=drive)
            self.assertEqual(result["status"], "incomplete", drive)
            self.assertTrue(all(s["echoes"] and not s["moved"] for s in result["seats"]))

    def test_wrong_seat_echo_then_loss(self):
        def swap(t, row):
            if t > 165:
                keys = row[-1]["KEYS"]
                keys[0], keys[1] = keys[1], keys[0]
        result = simulate(change=swap)
        self.assertEqual(result["status"], "failed")
        self.assertIn("lost_control", result["seats"][0])
        self.assertNotIn("lost_control", result["seats"][2])
        miss = next(m for m in result["misses"] if m["masks"][0] and not m["masks"][1])
        self.assertEqual((miss["reason"], miss["primed"], miss["longest_echo"]),
                         ("no_echo", True, 0))

    def test_miss_diagnostics_distinguish_priming_short_and_lost_tail(self):
        def change(t, row):
            keys = row[-1]["KEYS"]
            if t == 46:
                keys[1] = "2"
            if 85 <= t <= 92 or t == 120:
                keys[:] = ["0"] * 4
        result = simulate(change=change)
        self.assertNotEqual(result["status"], "responsive")
        misses = result["misses"]
        self.assertEqual([m["reason"] for m in misses], ["unprimed", "short_echo", "echo_lost"])
        self.assertEqual(misses[0]["neutral_ticks"], 0)
        self.assertEqual(misses[1]["longest_echo"], 7)
        self.assertEqual((misses[2]["ticks"], misses[2]["longest_echo"], misses[2]["tail_echo"]),
                         ([103, 120], 14, 0))

    def test_scene_gate_and_release(self):
        def scripted(t, row):
            row[-1]["SCENE"] = ["7" if t < 100 else "9"]
        result = simulate(change=scripted)
        self.assertEqual((result["status"], result["scenes"], result["scene_ticks"]),
                         ("scripted", 2, 300))
        gated = simulate(change=lambda t, r: r[-1].update(EGATE=["1"]))
        self.assertEqual((gated["status"], gated["gate_ticks"]), ("scripted", 300))

        def cutscene(t, row):
            if 63 <= t <= 90:
                row[-1]["SCENE"] = ["11"]
        released = simulate(420, cutscene)
        self.assertEqual(released["scene_ticks"], 28)
        self.assertEqual(released["status"], "responsive")
        self.assertGreater(released["seats"][0]["ticks"][0], 90)

    def test_late_scene_or_gate_requires_fresh_motion_and_distinct_proof(self):
        for lock in ("SCENE", "EGATE"):
            for loss in ("motion", "distinct", None):
                def change(t, row):
                    parts = row[-1]
                    if 280 <= t <= 300:
                        parts[lock] = ["1"]
                    if t > 300 and loss == "motion":
                        parts["EXTRA"][6:9] = ["0"] * 3  # only P4 frozen
                    if t > 300 and loss == "distinct" and all(map(int, parts["KEYS"])):
                        parts["KEYS"][3] = "0"
                result = simulate(522, change)
                release, = result["releases"]
                self.assertEqual(release["start"], 301)
                self.assertEqual(result["status"], "responsive" if loss is None else "incomplete")
                self.assertTrue(all(s["ticks"][0] > 300 for s in result["seats"]))
                if loss == "motion":
                    self.assertEqual(result["reason"], "missing_motion")
                    self.assertEqual(release["moved"], [1, 2, 3])
                if loss == "distinct":
                    self.assertEqual(result["reason"], "missing_distinct_echo")
                    self.assertEqual(result["simultaneous"]["common_ticks"], 0)
                    self.assertIsNone(result["simultaneous"]["physical"])
                else:
                    self.assertGreater(result["simultaneous"]["ticks"][0], 300)

    def test_second_release_does_not_hide_an_earlier_failed_release(self):
        def change(t, row):
            if t <= 20 or 301 <= t <= 310:
                row[-1]["EGATE"] = ["1"]
            if t <= 300:
                row[-1]["STATE"][:3] = ["0"] * 3
        result = simulate(600, change)
        self.assertEqual(result["status"], "incomplete")
        self.assertEqual([r["reason"] for r in result["releases"]], ["missing_motion", None])
        self.assertTrue(all(s["moved"] for s in result["seats"]))

    def test_still_locked_short_release_and_boundary_are_distinct(self):
        for last, reason in ((522, "still_locked"), (337, "insufficient_release_budget"),
                             (336, None)):
            def scene(t, row):
                if 300 <= t <= last:
                    row[-1]["SCENE"] = ["42"]
            result = simulate(522, scene)
            self.assertEqual(result["reason"], reason)
            if reason:
                self.assertFalse(any(s["moved"] for s in result["seats"]))
                self.assertFalse(result["simultaneous"]["confirmed"])

        def transition(t, row):
            if 290 <= t < 300:
                row[-1]["SCENE"] = ["10"]
            if t == 300:
                row[1:3] = ["Next_10", 300]
        result = simulate(522, transition)
        self.assertEqual((result["status"], result["reason"]), ("incomplete", "boundary"))
        self.assertEqual(result["boundary"], [300, "Next_10"])
        self.assertEqual(result["agreed_ticks"], 299)

    def test_matching_incomplete_or_malformed_world_is_not_agreement(self):
        for world, reason in ((["8", "9", "0", "1"], "truncated_world"),
                              (["8", "9", "1", "0"], "invalid_world"),
                              (["8", "9", "1", "0", "bogus"], "invalid_world"),
                              (["8", "9"], "invalid_world")):
            def change(t, row):
                if t == 290:
                    row[-1]["WORLD"] = world
            result = simulate(change=change)
            self.assertEqual((result["status"], result["reason"]), ("incomplete", reason))
            self.assertEqual(result["agreed_ticks"], 289)

    def test_death_edges_even_inside_scene(self):
        def change(t, row):
            row[-1]["SCENE"] = ["8"]
            if t in (10, 11, 12, 21):
                row[-1]["LIFE"] = ["10"]
        result = simulate(change=change)
        self.assertEqual(result["status"], "failed")
        self.assertEqual([s["deaths"] for s in result["seats"]], [0, 2, 0, 2])
        self.assertEqual(result["seats"][3]["dead_ticks"], 4)

    def test_active_loss_or_lease_rotation_cannot_recover_to_green(self):
        def change(t, row):
            if t == 70:
                row[-1]["ACTIVE"] = ["11"]
            if t == 100:
                row[4] = (1, 5, 3, 4)
        result = simulate(change=change)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["owned_ticks"], 298)
        self.assertEqual([s["ownership_lost_ticks"] for s in result["seats"]], [0, 1, 1, 0])

    def test_missing_data_gap_or_transition_never_stitched(self):
        for change in (lambda r: r[-1].pop("LIFE"),
                       lambda r: r.__setitem__(0, 292),
                       lambda r: r.__setitem__(1, "Next_10")):
            result = simulate(change=lambda t, r: change(r) if t == 290 else None)
            self.assertEqual(result["status"], "incomplete")
            self.assertEqual(result["agreed_ticks"], 289)

    def test_identical_positions_but_world_diverges(self):
        probe = matrix.Probe("Test_00", 300)
        a = (1, "Test_00", 1, 15, (1, 2, 3, 4), {"WORLD": ["8", "9", "0", "0"]})
        b = a[:-1] + ({"WORLD": ["8", "8", "0", "0"]},)
        with self.assertRaisesRegex(ValueError, "disagreement"):
            probe.observe([a, a, b, a])
        self.assertEqual(probe.result()["divergence"]["records"], ["WORLD"])
        diff = probe.result()["divergence"]["differences"]["WORLD"]
        self.assertEqual(diff, dict(index=1, by_peer=["9", "9", "8", "9"]))

    def test_divergence_identifies_metadata_and_missing_record(self):
        probe = matrix.Probe("Test_00", 300)
        a = (1, "Test_00", 1, 15, (1, 2, 3, 4), {"ACTIVE": ["15"]})
        b = (2, "Other", 2, 11, (1, 2, 5, 4), {})
        with self.assertRaisesRegex(ValueError, "disagreement"):
            probe.observe([a, b, a, a])
        diff = probe.result()["divergence"]["differences"]
        self.assertEqual(set(diff), {"ACTIVE", "GENERATIONS", "LEVEL", "LEVEL_TICK", "ROSTER", "TICK"})
        self.assertEqual(diff["GENERATIONS"], dict(index=2, by_peer=["3", "5", "3", "3"]))


class WireTests(unittest.IsolatedAsyncioTestCase):
    async def test_heartbeat_and_command_edges_before_next_snapshot(self):
        class FakePeer:
            def __init__(self):
                self.sent = []
                self.heartbeat = asyncio.Event()

            async def send_extended(self, mask):
                self.sent.append(mask)
                if len(self.sent) >= 2:
                    self.heartbeat.set()

            async def snapshot(self):
                await self.heartbeat.wait()
                return self.sent[-1]

        probe = Mock(inputs=matrix.IDLE)
        received = []

        def observe(group):
            received.append(tuple(group))
            probe.inputs = matrix.DIRECTIONS if len(received) == 1 else matrix.IDLE
            return len(received) < 3

        probe.observe.side_effect = observe
        clients = [FakePeer() for _ in range(4)]
        await asyncio.wait_for(matrix.drive_clients(clients, probe), 2)
        self.assertEqual(received, [matrix.IDLE, matrix.DIRECTIONS, matrix.IDLE])
        self.assertTrue(all(c.sent[:2] == [0, 0] for c in clients))

    async def test_real_client_validation_and_recipient_countdowns(self):
        peers = []
        for slot in range(1, 5):
            data = (b"ROSTER 15\nNAME 1 Guest\nGENERATIONS 1 2 3 4\nLEVEL 1 Test_00\n"
                    b"LIFE 1 15 %d\nSCENE 1 0\nEGATE 1 0\nEXTRA 1 12 0 0 0 8 10 0 0 0 9 10\n"
                    b"KEYS 1 0 0 0 0\nACTIVE 1 15\nSTATE 1 0 0 0 1 0 0 0\nWORLD 1 8 8 0 0\n"
                    b"WORLD 1 8 8 0 0\n" % slot)
            reader = asyncio.StreamReader()
            reader.feed_data(data)
            reader.feed_eof()
            peers.append(matrix.MatrixClient(reader, Mock(), slot))
        probe = matrix.Probe("Test_00", 300)
        self.assertTrue(probe.observe(await asyncio.gather(*(p.snapshot() for p in peers))))
        self.assertEqual(probe.data["owned_ticks"], 1)
        self.assertEqual([s["deaths"] for s in probe.result()["seats"]], [1, 1, 1, 1])
        with self.assertRaisesRegex(ValueError, "stale"):
            await peers[0].snapshot()


class RunnerTests(unittest.TestCase):
    def test_installed_only_and_case_insensitive(self):
        names = ("Morb_00", "Water_10")
        self.assertEqual(matrix.select_levels(names, None), list(names))
        self.assertEqual(matrix.select_levels(names, ["water_10"]), ["Water_10"])
        for bad in ([], ["Other"], ["Morb_00", "morb_00"], ["../Water_10"]):
            with self.assertRaises(ValueError):
                matrix.select_levels(names, bad)

    def test_private_host_command(self):
        with patch.dict(os.environ, {"OSO_TEST_DEATH": "1", "R2_RUN_BOX": "shared",
                                     "R2_REGRESS_FAKE": "1", "APPDATA": "real"}):
            args, env = matrix.launch(Path("private"), "Water_10")
            self.assertEqual(os.environ["APPDATA"], "real")
        self.assertFalse(any(k.startswith(("OSO_", "R2_")) for k in env))
        self.assertEqual(env["APPDATA"], "private")
        for flag, value in (("--bind", "127.0.0.1"), ("--port", "0"), ("--players", "4"),
                            ("--capacity", "4"), ("--level", "Water_10"),
                            ("--campaign", str(Path("private/story.json")))):
            self.assertEqual(args[args.index(flag) + 1], value)

    def test_timeout_keeps_failure_log_and_stops_private_host(self):
        async def stalled(*args):
            await asyncio.Event().wait()

        with tempfile.TemporaryDirectory() as tmp, \
                patch.object(matrix, "exercise", stalled), \
                patch.object(subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(subprocess, "Popen") as start:
            start.return_value.wait.return_value = 0
            result = matrix.execute("Test_00", 300, .01, Path(tmp))
            self.assertEqual(result["status"], "failed")
            self.assertIn("TimeoutError", (Path(tmp) / result["log"]).read_text())
            start.return_value.wait.assert_called_once_with(timeout=25)
            self.assertFalse(Path(start.call_args.kwargs["env"]["USERPROFILE"]).exists())

    def test_shutdown_only_targets_own_process_tree(self):
        host = Mock(pid=123)
        host.poll.return_value = None
        host.wait.side_effect = [subprocess.TimeoutExpired("host", 25), 1]
        with patch.object(subprocess, "CREATE_NO_WINDOW", 0, create=True), \
                patch.object(subprocess, "run") as kill:
            with self.assertRaises(subprocess.TimeoutExpired):
                matrix.shutdown(host, Mock())
            self.assertEqual(kill.call_args.args[0], ["taskkill.exe", "/PID", "123", "/T", "/F"])

    def test_fresh_reports_and_nonresponsive_cases_not_counted(self):
        def fake(level, *args):
            if level == "Error":
                raise RuntimeError("offline worker error")
            return dict(status=level)

        with tempfile.TemporaryDirectory() as tmp, patch.object(matrix, "execute", fake), \
                contextlib.redirect_stdout(io.StringIO()):
            base = Path(tmp)
            names = ["responsive", "incomplete", "scripted", "Error"]
            for _ in range(2):
                self.assertFalse(matrix.run(names, 300, 3, 90, base))
            paths = list(base.glob("map-matrix-*/result.json"))
            self.assertEqual(len(paths), 2)
            for path in paths:
                report = json.loads(path.read_text())
                self.assertEqual(report["counts"],
                                 dict(responsive=1, incomplete=1, scripted=1, failed=1))
                self.assertIn("no campaign", report["scope"])


if __name__ == "__main__":
    unittest.main()
