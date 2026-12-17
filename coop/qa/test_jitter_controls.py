"""Reproduce the delayed control checks with simulated native readbacks."""
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

if __package__:
    from . import rejoin_live as live
else:
    import rejoin_live as live


class JitterControls(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.logs = Path(tmp.name)
        self.build()

    def build(self, release=True):
        # Reverse the seats. Each input has one newer command in flight
        # before the return, except the trailing neutral heartbeat.
        self.proxies = []
        host = []
        masks = {1: [0, 0, 2, 2, 0, 0, 8, 8, 0, 0],
                 2: [0, 0, 1, 1, 0, 0, 4, 4, 0, 0] if release else
                    [0, 0, 1, 1, 0, 0, 4, 4, 4, 4]}
        for t in range(1, 36):
            seq = (t-5)//3 if (t-5)%3 == 0 and t>=8 else 0
            samples = f"1 {seq} 2 {seq}" if seq else "0 0 0 0"
            keys = f"{masks[1][seq-1]} {masks[2][seq-1]}" if seq else "0 0"
            host.extend((f"LIFE {t} 0 0", f"SCENE {t} 0", f"EGATE {t} 0",
                         f"SAMPLES {t} {samples} 0 0 0 0", f"KEYS {t} {keys} 0 0",
                         f"STATE {t} 1 2 3 1 4 5 6", f"WORLD {t} 12 12 0 0"))
        (self.logs / "host.world.log").write_text("\n".join(host)+"\n")
        for client, seat in ((1, 2), (2, 1)):
            delays = {d: dict(lines=100, min_ms=30, max_ms=65, max_observed_ms=67)
                      for d in ("host_to_client", "client_to_host")}
            timeline = [(b"LEVEL", 1)]
            self.proxies.append(SimpleNamespace(links=[dict(seat=seat, timed=True, delays=delays,
                                                           timeline=timeline)]))
            prediction, samples, history, corrections = [], [], [], []
            point = "1 2 3" if seat == 1 else "4 5 6"
            for seq, mask in enumerate(masks[seat], 1):
                source = seq*3
                t = source+5
                newest = min(seq+1, 10)
                prediction.append(f"SENT {seq} {mask} {source} {source} 1 {seat}")
                timeline.extend(((b"STATE", source), (b"WORLD", source), (b"INPUTT", seq, mask, source)))
                if seq > 1:
                    prediction.append(f"ACK {seq-1} {t-3} {source+1} {seq} 1 {seat}")
                    timeline.append((b"SAMPLE", t-3, seq-1))
                samples.append(f"SAMPLE {t} {seat} {seq}")
                history.append(f"HISTORY {seq} {t} {source} {source} {mask} 1 {seat} 1 {newest-seq}")
                corrections.append(f"CORRECTION 1 {t} {t} {seat} {seq} {mask} {mask} {newest} "
                                   f"{newest-seq} 0 {point} {point} {point}")
            prediction.append(f"ACK 10 35 35 10 1 {seat}")
            timeline.append((b"SAMPLE", 35, 10))
            for kind, data in (("prediction", prediction), ("sample", samples),
                               ("history", history), ("correction", corrections)):
                (self.logs / f"client-{client}.{kind}.log").write_text("\n".join(data)+"\n")

    def test_pulses_and_releases_match_issued_controls_by_guest(self):
        result = live.audit_jitter(self.logs, self.proxies)
        self.assertEqual(result["seats"][2]["client"], 1)
        self.assertEqual([p["mask"] for p in result["seats"][2]["pulses"]], [1, 4])
        self.assertEqual([p["mask"] for p in result["seats"][1]["pulses"]], [2, 8])
        self.assertEqual(result["seats"][1]["pulses"][0],
                         dict(mask=2, distinct=2, first=14, last=17, release=20,
                              source_age_ticks=[5, 5], newer_sent=1))
        self.assertEqual(result["history"][1]["controls"], 4)
        self.assertEqual(result["corrections"][2]["host_steering"], 4)

    def test_no_pass_without_final_release(self):
        self.build(release=False)
        with self.assertRaisesRegex(RuntimeError, "pulse or release"):
            live.audit_jitter(self.logs, self.proxies)

    def preview(self):
        for i, seat in ((1, 2), (2, 1)):
            path = self.logs / f"client-{i}.correction.log"
            original = path.read_text()
            path.write_text(original.replace(f"11 11 {seat} 2 0 0", f"11 11 {seat} 2 0 {i}"))
            (self.logs / f"client-{i}.preview.log").write_text(
                f"PREVIEW 1 11 11 {seat} 2 6 {i} 3 9 .01 .02\n"
                "PRESENT 1 11 .01 .02 1\nPRESENT 2 11 .01 .02 1\n")
        return self.logs / "client-1.preview.log"

    def test_require_grounded_lead_on_matching_camera_and_viewport(self):
        path = self.preview()
        data = live.audit_jitter(self.logs, self.proxies)
        live.require_preview(data)
        self.assertEqual(data["seats"][2]["preview"]["same_step_before_ack"], [1])
        path.write_text(path.read_text().replace("PRESENT 1 11 .01 .02 1\n", ""))
        with self.assertRaisesRegex(RuntimeError, "Missing pre-acknowledgement"):
            live.require_preview(live.audit_jitter(self.logs, self.proxies))

    def test_reject_bad_restore_and_stale_anchor(self):
        path = self.preview()
        original = path.read_text()
        path.write_text(original.replace("PRESENT 2 11 .01 .02 1", "PRESENT 2 11 .01 .02 0"))
        with self.assertRaisesRegex(RuntimeError, "restoration failed"):
            live.audit_jitter(self.logs, self.proxies)
        path.write_text(original.replace("2 6 1 3", "2 5 1 3"))
        with self.assertRaisesRegex(RuntimeError, "Unverified preview"):
            live.audit_jitter(self.logs, self.proxies)

    def test_neutral_after_second_pulse_cannot_confirm_first_release(self):
        self.preview()
        path = self.logs / "client-1.correction.log"
        original = path.read_text()
        for tick in (20, 23):
            original = original.replace(f"{tick} {tick} 2 {int((tick-5)/3)} 0 0",
                                        f"{tick} {tick} 2 {int((tick-5)/3)} 0 1")
        path.write_text(original)
        with self.assertRaisesRegex(RuntimeError, "Missing pre-acknowledgement"):
            live.require_preview(live.audit_jitter(self.logs, self.proxies))

    def test_no_pass_with_a_missing_proxy_receipt(self):
        self.proxies[0].links[0]["timeline"].remove((b"SAMPLE", 14, 3))
        with self.assertRaisesRegex(RuntimeError, "Unmatched native receipt"):
            live.audit_jitter(self.logs, self.proxies)

    def test_no_pass_with_a_reconnect_or_one_way_delay(self):
        link = self.proxies[0].links[0]
        self.proxies[0].links.append(link)
        with self.assertRaisesRegex(RuntimeError, "Connection changed"):
            live.audit_jitter(self.logs, self.proxies)
        self.proxies[0].links.pop()
        link["delays"]["client_to_host"]["max_observed_ms"] = 0
        with self.assertRaisesRegex(RuntimeError, "bidirectional"):
            live.audit_jitter(self.logs, self.proxies)

    def test_launcher_preserves_default_and_only_adds_steering_when_selected(self):
        with patch.object(live.sp, "CREATE_NO_WINDOW", 0, create=True), patch.object(live.sp, "Popen") as start:
            live.launch(self.logs/"base", 12345, {}, samples=True)
            script = (self.logs/"base/keys.txt").read_text()
            self.assertTrue(script.endswith("850 855 ENTER\n"))
            self.assertNotIn("OSO_HISTORY_LOG", start.call_args.kwargs["env"])
            live.launch(self.logs/"test", 12345, {}, jitter_logs=(self.logs, 2))
            self.assertEqual((self.logs/"test/keys.txt").read_text(),
                             script+"1600 1623 DOWN\n1740 1763 RIGHT\n")
            for kind in ("sample", "prediction", "history", "correction"):
                self.assertEqual(start.call_args.kwargs["env"][f"OSO_{kind.upper()}_LOG"],
                                 str(self.logs / f"client-2.{kind}.log"))


class ReconciliationReplay(unittest.TestCase):
    def setUp(self):
        # A quarter unit of server movement arrives after two unacknowledged
        # 1/8 unit walking steps. Anchor 4 has just retired. Only 5 and 6
        # remain, so the former absolute display point now leads by .09375.
        self.points = {3: ((5,0,0),(5,0,0)), 4: ((5.125,0,0),(5,0,0)),
                       5: ((5.125,0,0),(5,0,0)), 6: ((5.125,0,0),(5.25,0,0))}
        self.steps = {step:(2,) for step in self.points}

    def replay(self, previous, first, step, continuous=1):
        return live.replay_preview(self.points, self.steps, previous, 2, first, step, continuous)

    def test_server_travel_is_subtracted_exactly_once(self):
        a = self.replay(None,4,4,0)
        b = self.replay((2,4,*a),4,5)
        c = self.replay((2,5,*b),5,6)
        self.assertEqual((a,b,c), ((.0625,0),(.21875,0),(.171875,0)))

    def test_reversal_does_not_reuse_display_point(self):
        self.points[6] = ((4.875,0,0),(5,0,0))
        with self.assertRaisesRegex(RuntimeError, "reverses intended"):
            self.replay((2,5,.25,0),6,6)

    def test_brake_splits_only_the_remaining_distance(self):
        previous = (2, 5, .375, 0)
        self.assertEqual(live.replay_brake(self.points, self.steps, previous, 2, 6), (.0625, 0))
        for before, target in [((5.125,0,0),(5.5,0,0)), ((5.125,0,0),(4.9,0,0)),
                               ((5.125,0,0),(5.25,.25,0)), ((4.875,0,0),(5.25,0,0))]:
            self.points[6] = before, target
            with self.assertRaisesRegex(RuntimeError, "overshot"):
                live.replay_brake(self.points, self.steps, previous, 2, 6)

    def test_authoritative_or_local_discontinuity_forces_reset(self):
        for before, target in [((5.5,0,0),(5,0,0)), ((5,0,0),(5.7,0,0)),
                               ((5,0,.2),(5,0,0)), ((5,0,0),(5,0,.2))]:
            self.points[6] = before, target
            with self.assertRaisesRegex(RuntimeError, "discontinuity"):
                self.replay((2,5,.1,0),5,6)

    def test_history_cannot_cross_actor_reset_or_missing_display(self):
        for old in (None, (1,5,.1,0), (2,4,.1,0)):
            with self.assertRaisesRegex(RuntimeError, "prior visible point"):
                self.replay(old,5,6)
        self.steps[4] = (1,)
        with self.assertRaisesRegex(RuntimeError, "changed motion epoch"):
            self.replay((2,5,.1,0),5,6)

    def test_diagonal_limit_after_carry_and_rebase(self):
        self.points[6] = ((5.25,.25,0),(5,0,0))
        self.assertEqual(self.replay((2,5,.25,.25),6,6), (.25,.25))

    def test_journal_replay_detects_double_counted_host_movement(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        logs = Path(temp.name)
        (logs/"client-1.history.log").write_text(
            "HISTORY 1 101 100 2 0 2 1 1 0\nHISTORY 2 103 101 4 1 2 1 1 0\n")
        (logs/"client-1.correction.log").write_text(
            "CORRECTION 2 101 3 1 1 0 0 1 0 0 5 0 0 5 0 0 5 0 0\n"
            "CORRECTION 2 101 4 1 1 0 1 1 0 0 5.125 0 0 5 0 0 5 0 0\n"
            "CORRECTION 2 102 5 1 1 0 1 2 1 0 5.125 0 0 5 0 0 5 0 0\n"
            "CORRECTION 2 103 6 1 2 1 1 2 0 0 5.125 0 0 5.25 0 0 5.25 0 0\n"
            "CORRECTION 2 104 7 1 3 0 0 3 0 0 5.25 0 0 5.25 0 0 5.25 0 0\n")
        path = logs/"client-1.preview.log"
        path.write_text("PREVIEW 2 101 4 1 1 2 1 1 4 .0625 0 0\n"
                        "PRESENT 1 4 .0625 0 1\nPRESENT 2 4 .0625 0 1\n"
                        "PREVIEW 2 102 5 1 1 2 1 2 4 .21875 0 1\n"
                        "PREVIEW 2 103 6 1 2 4 1 2 5 .171875 0 1\n")
        row = SimpleNamespace(client=1,seat=1,sent={(2,1):(0,100,2),(2,2):(1,101,4)})
        pulses = [dict(mask=1,first=103,release=104)]
        proof = live.audit_preview(logs,row,pulses)
        self.assertEqual((proof["replayed"],proof["rebased"],proof["changed_receipts"],
                          proof["max_replay_error"]), (3,2,1,0.))
        live.require_preview(dict(seats={1:dict(preview=proof)}))
        path.write_text(path.read_text().replace(".171875", ".203125"))
        with self.assertRaisesRegex(RuntimeError, "Bad reconciliation"):
            live.audit_preview(logs,row,pulses)
        # A release before the server observes neutral. Its native coast
        # is deliberately different from the correct halfway offset.
        correction = logs/"client-1.correction.log"
        correction.write_text(correction.read_text().replace("CORRECTION 2 104 7",
            "CORRECTION 2 103 7 1 2 1 0 2 0 0 5.375 0 0 5.25 0 0 5.25 0 0\nCORRECTION 2 104 8"))
        moving = path.read_text().replace(".203125", ".171875")
        brake = ("BRAKE 2 103 7 1 2 4 .0859375 0\nPRESENT 1 7 .0859375 0 1\n"
                 "PRESENT 2 7 .0859375 0 1\n")
        path.write_text(moving+brake)
        self.assertEqual(live.audit_preview(logs,row,pulses)["brake_pairs"], 1)
        for invalid in [brake*2, brake.replace(".0859375", ".125"),
                        brake.replace("103 7", "103 8"), brake.replace("1 2 4", "1 2 3")]:
            path.write_text(moving+invalid)
            with self.assertRaises(RuntimeError):
                live.audit_preview(logs,row,pulses)


class OrderedDelay(unittest.IsolatedAsyncioTestCase):
    async def test_one_burst_spends_one_delay_budget_in_order(self):
        now = 0

        async def advance(seconds):
            nonlocal now
            now += seconds

        burst = [b"%d\n" % i for i in range(16)] + [b""]
        stats = {}
        reader = live.DelayedReader(SimpleNamespace(readline=AsyncMock(side_effect=burst)), stats, 0)
        with patch.object(live, "time", SimpleNamespace(monotonic=lambda: now)), \
                patch.object(live, "asyncio", SimpleNamespace(sleep=advance)):
            await reader.pump()
            self.assertEqual([await reader.readline() for _ in burst], burst)
        self.assertAlmostEqual(now, .065)
        self.assertEqual((stats["lines"], stats["min_ms"], stats["max_ms"]), (16, 30, 65))
        self.assertEqual(reader.queue.maxsize, 256)


if __name__ == "__main__":
    unittest.main()
