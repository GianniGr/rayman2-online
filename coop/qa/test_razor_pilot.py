"""Disposable P162 mailboxes and a short mounted portion of the flight reader."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace as NS
import unittest

from qa import razor_flight as flight, razor_pilot as pilot


READ = (3, "eProc_ReadAnalogJoystick", -1)
ABS = (3, "eFunc_AbsoluteValue", -1)
LOW = [ABS, (3, "eCond_Greater", 0)]
TURN = [READ, *LOW, ABS, (3, "eCond_Greater", 1), (3, "eFunc_GetDeltaT", -1),
        (3, "eProc_RotatePersoAroundYwithOffset", -1), (3, "eProc_RotatePersoAroundZwithOffset", -1)]
STILL = [READ, *LOW, *LOW]


def fixture(folder):
    """Source 9 first read on 11. No newer P1 write until 27."""
    peers = [NS(sent={}) for _ in range(4)]
    frames, ops = {}, {(3, 24): [(2, "eProc_SetMainActor", -1)]}
    relay, native = [], []
    current = {}
    basis = 0
    for t in range(1, 32):
        if t % 3 == 1:
            for seat in range(1, 5):
                seq = 1+t//3
                keys = {4: 4, 5: 4, 9: 36, 11: 36}.get(seq, 0) if seat == 1 else 0
                peers[seat-1].sent[seq] = t-1, keys
                tag, status = (seat, "OK") if t > 1 else (0, "STALE")
                relay.append(f"RECV {t*100+seat} {seat} {seat} {seq} {keys} {t-1} {t-1} {status}")
                if seat == 1 and seq in (5, 6, 7, 8):
                    continue  # RECV is not a write
                when = {4: 11, 9: 27}.get(seq, t) if seat == 1 else t
                relay.append(f"COMMIT {when*100+10+seat} {seat} {seat} {seq} {keys} {t-1} {tag} {status}")
                current[when, seat] = seq, tag, keys
        for seat in range(1, 5):
            if (t, seat) in current:
                current[seat] = t, *current[t, seat]
            start, seq, gen, mask = current[seat]
            age = min(15, t-start)
            status = "EXPIRED" if age == 15 else "OK"
            native.append(f"POLL {t*100+20+seat} {seat} {seq} {gen} {mask} {age} {status} 0")
            if seat != 1:
                continue
            turning = t in (11, 25, 31)
            basis += turning
            if t >= 4:
                ops[t, 24] = TURN if turning else STILL
            vehicle = flight.live.MOUNT + [b"0"]*5 + [str(basis).encode()] + [b"0"]*6
            frames[t] = NS(vehicle=vehicle if t >= 4 else None, keys=(0 if t == 26 else mask, 0, 0, 0),
                           samples=(0, 0) if t == 26 else (gen, seq))
        native.append(f"FRAME {t*100+30} {t}")
    relay.sort(key=lambda line: int(line.split()[1]))
    for name, rows in (("native.input", native), ("relay.input", relay)):
        (folder/f"{name}.log").write_text("\n".join(rows)+"\n", encoding="ascii")
    (folder/"charge.log").write_text("CHARGE Rhop_10 31 ALLOC 25 3 19 31 1 1 1 1 0 0\n")
    return NS(plan={"pilot": 9}, folder=folder, frames=frames, ops=ops, peers=peers, last=31,
              shots=["SHOT Rhop_10 31 ALLOC 3 19 0 0 0 1 faisceau SUN_basic"],
              visit={"rows": [(1, 31, ("Rhop_10", 65540, 6, 12, 0, 1, 4))]}, hits={}, edges={})


class Pilot(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.r = fixture(self.folder)

    def check(self, measured=True):
        ride = dict(board=3, installed=4, last_flight=31, travel=1, passengers=14)
        flight.pilot(self.r, ride, [], [], 2, shared=True, input_audit=measured)
        return ride

    def mutate(self, name, old, new, error):
        path = self.folder/(name+".log")
        original = path.read_text()
        self.assertIn(old, original)
        path.write_text(original.replace(old, new, 1))
        try:
            with self.assertRaisesRegex(ValueError, error):
                self.check()
        finally:
            path.write_text(original)

    def test_two_clocks_expiry_held_suppression_and_rearm(self):
        ride = self.check()
        self.assertEqual((ride["neutral"], ride["directional_sample"]), (7, 11))
        proof = ride["input_audit"]
        self.assertEqual(ride["timing"]["source_over_15"], [dict(tick=25, seq=4, source=9, committed=9,
                                                        first_poll=11, age=14)])
        self.assertEqual(proof["gaps"], [dict(start=26, missing=[[26, "EXPIRED", 4]],
                                              neutral=28, resumed=31)])
        self.assertEqual(proof["launches"], [31])
        self.assertTrue(proof["verified"])
        # Sidecars alone never switch an archival audit to the new rule.
        with self.assertRaisesRegex(ValueError, "missing or stale pilot sample at 25"):
            self.check(False)

    def test_cli_fails_closed_without_both_streams(self):
        for name in ("native.input.log", "relay.input.log"):
            path = self.folder/name
            path.rename(self.folder/"hidden")
            with redirect_stdout(StringIO()) as out:
                self.assertEqual(flight.main(["--require-input-audit", str(self.folder)]), 1)
            result = json.loads(out.getvalue())
            self.assertEqual(result["missing"], ["missing "+name])
            self.assertFalse(result["flight_verified"] or result["victory"])
            (self.folder/"hidden").rename(path)

    def test_receive_commit_and_clock_tampering(self):
        for old, new, reason in [
                ("RECV 1001 1 1 4 4 9 9", "RECV 1001 1 1 4 4 9 8", "RECV"),
                ("RECV 1001", "RECV 700", "QPC"),
                ("RECV 1001 1 1", "RECV 1001 1 2", "generation"),
                ("COMMIT 1111", "COMMIT 1121", "latest COMMIT"),
                ("COMMIT 1111", "COMMIT 1122", "latest COMMIT"),
                ("COMMIT 1111 1 1 4 4 9 1 OK", "COMMIT 1111 1 1 4 0 9 0 STALE", "COMMIT"),
                ("COMMIT 1111 1 1 4 4 9", "COMMIT 1111 1 1 4 4 11", "relay WORLD"),
                ("COMMIT 1111 1 1 4 4 9 1 OK\n", "", "latest COMMIT"),
                ("COMMIT 1111 1 1 4 4 9 1 OK\n", "COMMIT 1111 1 1 4 4 9 1 OK\n"
                 "COMMIT 1112 1 1 4 4 9 1 OK\n", "COMMIT"),
                ("COMMIT 3114 4 4 11 0 30 4 OK\n", "COMMIT 3114 4 4 11 0 30 4 OK", "torn")]:
            with self.subTest(old=old, new=new):
                self.mutate("relay.input", old, new, reason)

    def test_closed_frames_all_polls_and_age(self):
        for old, new, reason in [
                ("FRAME 2530 25", "FRAME 2530 24", "FRAME"),
                ("FRAME 3130 31\n", "", "short FRAME"),
                ("POLL 2521 1 4 1 4 14 OK 0\n", "", "mounted POLLs"),
                ("POLL 2521 1 4 1 4 14 OK 0", "POLL 2521 1 4 1 4 13 OK 0", "native age"),
                ("POLL 2621 1 4 1 4 15 EXPIRED 0", "POLL 2621 1 4 1 4 14 OK 0", "native age"),
                ("15 EXPIRED 0", "15 OK 0", "invalid P1 POLL"),
                ("POLL 2521 1 4 1 4", "POLL 2521 1 3 1 0", "latest COMMIT"),
                ("POLL 2521", "POLL 2520 1 3 1 0 14 OK 0\nPOLL 2521", "latest COMMIT"),
                ("POLL 2521", "POLL 2520 1 0 0 0 14 INVALID 0\nPOLL 2521", "invalid P1 POLL")]:
            with self.subTest(old=old, new=new):
                self.mutate("native.input", old, new, reason)

    def test_open_failure_and_successful_retry(self):
        p = self.folder/"native.input.log"
        p.write_text(p.read_text().replace("15 EXPIRED 0", "15 OPEN 13").replace(
            "2621 1 4 1 4", "2621 1 0 0 0").replace("14 OK 0", "14 OK 13"))
        self.assertEqual(self.check()["input_audit"]["gaps"][0]["missing"], [[26, "OPEN", 4]])
        self.mutate("native.input", "OPEN 13", "OPEN 2", "invalid P1 OPEN")

    def test_source_limit_and_generationless_stale_retirement(self):
        # A late write can be brand new in the mailbox and still fail
        # the wire bound. The server then retires the *same* sequence.
        relay = [f"RECV 470{s} {s} {s} 1 4 47 3 OK" for s in range(1, 5)]
        relay.extend(f"COMMIT 471{s} {s} {s} 1 4 47 {s} OK" for s in range(1, 5))
        relay.append("COMMIT 4911 1 1 1 0 49 0 STALE")
        native = [f"FRAME {t*100} {t}" for t in range(1, 48)]
        for t in (48, 49, 50):
            for seat in range(1, 5):
                data = "0 0 0" if t == 50 and seat == 1 else f"{seat} 4 {t-48}"
                native.append(f"POLL {100*t-10+seat} {seat} 1 {data} OK 0")
            native.append(f"FRAME {100*t} {t}")
        for name, rows in (("native.input", native), ("relay.input", relay)):
            (self.folder/f"{name}.log").write_text("\n".join(rows)+"\n")
        for p in self.r.peers:
            p.sent = {1: (3, 4)}
        self.r.last = 50
        self.r.frames[48] = self.r.frames[49] = NS(keys=(4,), samples=(1, 1))
        self.r.frames[50] = NS(keys=(0,), samples=(0, 0))
        self.assertEqual(pilot.timing(self.r, 48, 48)[1]["max_source_age"], 45)
        with self.assertRaisesRegex(ValueError, "stale P1 source at 49"):
            pilot.timing(self.r, 48, 50)
        polls, timing = pilot.timing(self.r, 50, 50)
        self.assertEqual((timing["silent_ticks"], polls[50].write.reason), (1, "STALE"))
        self.r.frames[50].samples = (1, 1)
        with self.assertRaisesRegex(ValueError, "POLL/SAMPLES/KEYS"):
            pilot.timing(self.r, 50, 50)

    def test_a_repeated_read_is_not_a_fresh_neutral(self):
        # Same-frame second read: age 1 despite a zero-age earlier read.
        p = self.folder/"native.input.log"
        p.write_text(p.read_text().replace("POLL 2822", "POLL 2821 1 10 1 0 1 OK 0\nPOLL 2822")
                     .replace("POLL 2821 1 10 1 0 0", "POLL 2820 1 10 1 0 0"))
        with self.assertRaisesRegex(ValueError, "before rearm"):
            self.check()

    def test_repeat_receipt_needs_the_entire_poll_chain(self):
        path = self.folder/"native.input.log"
        original = path.read_text()
        single = "POLL 2821 1 10 1 0 0 OK 0"
        first = "POLL 2819 1 10 1 0 0 OK 0"
        last = "POLL 2821 1 10 1 0 1 OK 0"
        marker = (0, "RAZOR_NEUTRAL_REPEAT", 10)
        self.r.ops[28, 24] = [marker, *STILL]
        with self.assertRaisesRegex(ValueError, "unbacked repeated neutral"):
            self.check()
        for middle in ("", "POLL 2820 1 10 1 0 1 OK 13\n"):
            path.write_text(original.replace(single, first+"\n"+middle+last))
            polls, _ = pilot.timing(self.r, 4, 31)
            self.assertTrue(polls[28].repeat)
            self.assertEqual((polls[28].age, polls[28].first), (1, 28))
            self.assertFalse(polls[29].repeat)
            proof = self.check()["input_audit"]
            self.assertEqual(proof["gaps"][0]["neutral"], 28)
            self.assertEqual(proof["gaps"][0]["resumed"], 31)
            self.assertEqual(proof["launches"], [31])
            self.assertTrue(proof["verified"])
        self.mutate("native.input", "POLL 2820 1 10 1 0 1 OK 13",
                    "POLL 2820 1 0 0 0 1 OPEN 13", "unbacked repeated neutral")
        for ops in ([marker, marker, *STILL], [*STILL, marker],
                    [(1, marker[1], 10), *STILL], [(0, marker[1], 11), *STILL]):
            self.r.ops[28, 24] = ops
            with self.assertRaisesRegex(ValueError, "unbacked repeated neutral"):
                self.check()
        self.r.ops[28, 24] = [marker, *TURN]
        self.r.frames[28].vehicle[12] = b"99"
        with self.assertRaisesRegex(ValueError, "before rearm"):
            self.check()

    def test_repeat_receipt_cannot_cross_frame_or_back_held_input(self):
        marker = "RAZOR_NEUTRAL_REPEAT"
        for t, seq in ((26, 4), (27, 9), (29, 10), (31, 11)):
            self.r.ops[t, 24] = [(0, marker, seq), *self.r.ops[t, 24]]
            with self.assertRaisesRegex(ValueError, "unbacked repeated neutral"):
                self.check()
            self.r.ops[t, 24] = self.r.ops[t, 24][1:]

    def test_receipt_must_be_live_from_recv_not_commit(self):
        self.r.ops[28, 24] = [(0, "RAZOR_NEUTRAL_REPEAT", 10), *STILL]
        native = self.folder/"native.input.log"
        native.write_text(native.read_text().replace("POLL 2821 1 10 1 0 0 OK 0",
                          "POLL 2820 1 10 1 0 0 OK 0\nPOLL 2821 1 10 1 0 1 OK 0"))
        # RECV 2801, COMMIT 2811: cross 350 ms at the second POLL only.
        for path in (native, self.folder/"relay.input.log"):
            lines = []
            for line in path.read_text().splitlines():
                kind, ns, tail = line.split(" ", 2)
                if int(ns) >= 2821:
                    ns = str(int(ns)+350_000_000-20)
                lines.append(f"{kind} {ns} {tail}\n")
            path.write_text("".join(lines))
        with self.assertRaisesRegex(ValueError, "unbacked repeated neutral"):
            self.check()

    def test_no_fabricated_public_sample_or_keys(self):
        self.r.frames[26].samples = (1, 4)
        with self.assertRaisesRegex(ValueError, "POLL/SAMPLES/KEYS"):
            self.check()
        self.r.frames[26].samples = (0, 0)
        self.r.frames[27].keys = (0, 0, 0, 0)
        with self.assertRaisesRegex(ValueError, "POLL/SAMPLES/KEYS"):
            self.check()

    def test_silence_held_and_swallowed_neutral_cannot_turn(self):
        for t in (26, 27, 28):
            with self.subTest(t=t):
                self.r.ops[t, 24] = TURN
                pose = self.r.frames[t].vehicle
                pose[12] = b"99"
                with self.assertRaisesRegex(ValueError, "before rearm"):
                    self.check()
                self.r.ops[t, 24] = STILL
                with self.assertRaisesRegex(ValueError, "before rearm"):
                    self.check()
                pose[12] = b"2"
        self.r.ops[31, 24] = STILL
        with self.assertRaisesRegex(ValueError, "unresolved pilot gap"):
            self.check()

    def test_charge_requires_actual_authorized_edge_and_pool_identity(self):
        self.mutate("charge", "25 3 19 31", "25 3 20 31", "unpaired #25")
        self.mutate("charge", "1 1 1 1 0 0", "1 1 1 2 0 0", "unpaired #25")
        path = self.folder/"charge.log"
        self.r.shots = [self.r.shots[0].replace("31", "27")]
        self.r.visit["rows"][0] = (1, 27, self.r.visit["rows"][0][2])
        path.write_text(path.read_text().replace("31", "27"))
        with self.assertRaisesRegex(ValueError, "authorized FIRE"):
            self.check()
        path.write_text("CHARGE Rhop_10 27 I9_R2 20 0 0 0 0 0 0 0 0 0\n")
        with self.assertRaisesRegex(ValueError, "unwitnessed #25"):
            self.check()

    def test_off_mount_age_is_replayed_before_boarding(self):
        self.mutate("native.input", "POLL 321 1 1 0 0 2", "POLL 321 1 1 0 0 0", "native age")
        self.mutate("native.input", "POLL 321 1 1 0 0 2", "POLL 321 1 2 1 0 0", "unresolved off-mount")

    def test_scan_cannot_hide_a_superseding_write_with_identical_keys(self):
        self.mutate("relay.input", "COMMIT 1312", "COMMIT 1311 1 1 5 4 12 1 OK\nCOMMIT 1312",
                    "latest COMMIT")
        self.mutate("relay.input", "COMMIT 2812", "COMMIT 2812 1 1 0 0 27 0 EXPIRED\nCOMMIT 2813",
                    "timeout")


class RecordedPilot(unittest.TestCase):
    def test_r25_mask_six_clean_clocks_are_not_driven_flight(self):
        folder = flight.live.ROOT/"buildlogs/evidence/diagnostic-razor-1yl87qxr"
        if not folder.is_dir():
            self.skipTest("local R25 pair 1 recording absent")
        out = flight.audit(folder, input_audit=True)
        self.assertEqual(out.get("shared_ticks"), 18759, out["missing"])
        clocks = out["flight"]["timing"]
        self.assertEqual((clocks["first"], clocks["last"], clocks["mounted"],
                          clocks["measured_sequences"]), (18364, 18632, 269, 89))
        self.assertEqual((clocks["max_source_age"], clocks["max_native_age"]), (8, 5))
        self.assertEqual((clocks["passenger_masks"], clocks["dead_masks"]), ([6], [8]))
        self.assertEqual(clocks["analog_reads"], 269)
        self.assertFalse(any(clocks[k] for k in ("silent_ticks", "directional_ticks", "fire_ticks",
                                                  "rotation_calls", "basis_changes")))
        self.assertEqual([x["tick"] for x in clocks["outside_mount_unmatched"]], [9335, 9763])
        self.assertIn("no directional P1 input on the mounted interval", out["missing"])
        self.assertIn("non-neutral, damaged or released #51 lock at 10806", out["missing"])
        self.assertFalse(any(out[k] for k in ("mounted_pilot_verified", "flight_verified", "shared_verified",
                                              "loss_verified", "handback_verified", "victory", "campaign_completion")))


if __name__ == "__main__":
    unittest.main()
