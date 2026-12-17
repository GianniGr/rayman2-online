"""Offline evidence-reader tests. No engine, game box, session or listener."""
import json
from pathlib import Path
import struct
import tempfile
import unittest

from net import checkpoints as cp
from qa import wipe_live as w


EPOCH = 0xfe00000000000001
OLD, NEW = bytes(range(16)), bytes(range(16, 32))
RAW = ((0, 30, 110, 9), (7, 30, 110, 12), (7, 30, 110, 7), (7, 30, 110, 0))
RECOVERED = ((9, 30, 110, 9), *RAW[1:])
ROW = b"CP2 Mine_10 267" + b" -86 92.5 41"*4 + b"\n"
WORLD = (0, 0, 255, 0, 1, 1, 0) + (0,)*32 + (12, 12) + (0,)*11
PLACED = b"""OHR1 PLACED Mine_10 1 754 1 1 1099511627777 1 267 WIPE -86 92.5 41 65536 6881281 9 30 110 9 9 30 110
OHR1 PLACED Mine_10 1 754 2 2 2 65539 267 WIPE -86 92.5 41 1 6881282 7 30 110 12 9 30 110
OHR1 PLACED Mine_10 1 754 3 3 3 65537 267 WIPE -86 92.5 41 2 6881283 7 30 110 7 9 30 110
OHR1 PLACED Mine_10 1 754 4 4 4 65538 267 WIPE -86 92.5 41 3 6881284 7 30 110 0 9 30 110
"""
RESTORE_KEYS = ["65536", "1", "2", "3", "6881281", "6881282", "6881283", "6881284"]
RESTORE_LEASES = {1: 1099511627777, 2: 2, 3: 3, 4: 4}


def receipt_rows(data):
    return [line.split(" ") for line in data.decode("ascii").splitlines()]


def seal(body):
    return body+struct.pack("<I", cp.checksum(body))


def snapshot():
    body = struct.pack("<4s32sIIIiII", b"OSC8", b"Mine_10", 267, 0, 0, -1, 0, 3)
    body += b"".join(struct.pack("<HBBQ", 0x1084, 1, 0, n) for n in (110, 30, 12))
    body += struct.pack("<III", 0, 0, 52)
    fields = [(6, 5, 0), (20, 0, 0), (45, 2, 0), (46, 2, 0), (49, 0, 0), (50, 0, 0), (67, 5, 0)]
    for (field, kind, cell), value in zip(fields+[(42, 21, i+1) for i in range(45)], WORLD):
        body += struct.pack("<IIIHHIHBBI", 3, 2, 2, field, 4 if kind in (5, 21) else 1,
                            kind, 0x5084, 1, cell, value)
    body += struct.pack("<I4sHHQ4B", 0, b"OHP1", 0xf0f, 0, EPOCH, 12, 30, 110, 12)
    return seal(body+b"".join(struct.pack("<I4B", i, 12, 30, 110, 12) for i in range(1, 5))+bytes(4))


def evidence(run, tag=b"OWE1"):
    data = struct.pack("<4s16sQ16sII4s32sBBBB4s", tag, run, EPOCH, b"Mine_10", 267, 753,
                       b"OSC8", w.sha256(ROW+snapshot()).digest(), 15, 1, 0, 0, bytes(4))
    return seal(data+b"".join(struct.pack("<I4B", seat, *r) for seat, r in enumerate(RECOVERED, 1)))


def journal(path, records):
    path.write_text("".join(json.dumps(r)+"\n" for r in records))


class Fixture(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="t57-offline-")
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.traces = [self.folder/name for name in ("a.trace", "b.trace")]
        self.anchor = w.osc8(ROW, snapshot())


class Receipts(Fixture):
    def setUp(self):
        super().setUp()
        self.src = self.folder/"wipe-evidence.bin"
        self.ack = self.folder/"wipe-applied.bin"
        self.events = self.folder/"events.jsonl"
        self.src.write_bytes(evidence(OLD))
        self.ack.write_bytes(evidence(NEW, b"OWD1"))
        (self.folder/"wipe.txt").write_bytes(b"753\r\n")
        (self.folder/"presence.txt").write_bytes(b"15 1 2 3 4\n")
        (self.folder/"restore-result.txt").write_bytes(b"OK\n")
        self.log = [["engine", "a.trace", str(EPOCH), "0", OLD.hex(), None],
                    ["wipe.txt"], ["wipe-evidence.bin"], ["presence.txt"],
                    ["engine", "b.trace", str(EPOCH), "753", NEW.hex(), self.ack.read_bytes().hex()],
                    ["wipe-applied.bin"], ["restore-result.txt"], ["restore-result.txt"], ["finish", True]]
        journal(self.events, self.log)

    def check(self, raw=RAW):
        return w.tickets(self.folder, self.traces, self.anchor, 753, raw)

    def test_real_zero_uses_baseline_positive_preserves_h(self):
        self.assertEqual(self.check(), RECOVERED)
        with self.assertRaises(ValueError):
            self.check(((9, 30, 110, 9), *RAW[1:]))
        with self.assertRaises(ValueError):
            self.check(((0, 30, 110, 0), *RAW[1:]))

    def test_coherently_resealed_corruption(self):
        for offset in (20, 28, 44, 48, 52, 56, 88, 89, 90, 91, 94, 96, 100, 103, 116, 127):
            for path, body in ((self.src, evidence(OLD)), (self.ack, evidence(NEW, b"OWD1"))):
                path.write_bytes(seal(body[:offset]+bytes([body[offset]^1])+body[offset+1:-4]))
            self.log[4][5] = self.ack.read_bytes().hex()
            journal(self.events, self.log)
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                self.check()

    def test_nonce_reuse_even_with_correct_echo(self):
        self.ack.write_bytes(evidence(OLD, b"OWD1"))
        self.log[4][4:] = [OLD.hex(), self.ack.read_bytes().hex()]
        journal(self.events, self.log)
        with self.assertRaises(ValueError):
            self.check()

    def test_wrong_issued_ticket(self):
        self.log[4][-1] = self.src.read_bytes().hex()
        journal(self.events, self.log)
        with self.assertRaisesRegex(ValueError, "child delta"):
            self.check()

    def test_ack_and_primary_are_both_required(self):
        path = self.folder/"restore-result.txt"
        for answer in (b"PREVIOUS\n", b"OK\r\n", b"FAIL\n"):
            path.write_bytes(answer)
            with self.assertRaises(ValueError):
                self.check()
        path.write_bytes(b"OK\n")
        self.ack.write_bytes(b"")
        with self.assertRaises(ValueError):
            self.check()

    def test_no_final_acceptance_or_rotated_presence(self):
        journal(self.events, self.log[:-1])
        with self.assertRaises(ValueError):
            self.check()
        journal(self.events, self.log)
        (self.folder/"presence.txt").write_bytes(b"15 1 2 4 3\n")
        with self.assertRaises(ValueError):
            self.check()

    def test_bad_safe_generation(self):
        data = snapshot()
        for offset in (36, 64, 96, 108, 120, 1564, 1573, 1584, 1588, 1622):
            changed = seal(data[:offset]+bytes([data[offset]^1])+data[offset+1:-4])
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                w.osc8(ROW, changed)
        self.anchor = w.osc8(ROW.replace(b"-86", b"-85", 1), data)
        with self.assertRaisesRegex(ValueError, "wipe-evidence"):
            self.check()


class Staged(Fixture):
    @unittest.skipUnless(hasattr(w.host, "recovery"), "Requires r20 net modules")
    def test_real_p91_selection_and_passive_receipts(self):
        # Only private files, no host.session, no launcher, no network.
        from net.campaign import Campaign
        from net.progress import Progress
        save = self.folder/"campaign.json"
        campaign = Campaign(save, [w.MAP], w.MAP, dedicated=True)
        route = w.host.Route(campaign, story=True)
        route.confirmed = route.registered_world = True
        route.last_state = route.last_world = 753
        checks = cp.Checkpoints(self.folder, w.MAP, campaign_path=save, campaign_id=campaign.campaign_id)
        slot = Progress.for_campaign(save, 1)
        env = dict(OSO_CAMPAIGN="1", OSO_RESTART="1", OSO_HEALTH_TRANSFER="1",
                   OSO_EXPECT_MAP=w.MAP, OSO_HEALTH_EPOCH=str(EPOCH))
        sup = w.host.recovery.Supervisor(checks, route, env)
        with w.observe(self.folder):
            first = sup.start(env)
            a = w.host.engine_trace(first, self.folder, w.MAP, None, self.folder)
            self.assertEqual(first["OSO_HEALTH_RECEIPTS"], "1")
            health = self.folder/"health-receipts.log"
            prefix = (b"OHR1 MARK Mine_10 660 661 1 1 1 1 I22 1 M7 32 P79\n"
                      b"OHR1 RAW Mine_10 661 661 1 1 1 1 0 30 110 9\n")
            health.write_bytes(prefix)
            checks.capture.write_bytes(ROW)
            checks.state.write_bytes(snapshot())
            self.assertEqual(slot.save(self.folder, w.MAP), 267)
            (self.folder/"presence.txt").write_bytes(b"15 1 2 3 4\n")
            sup.marker.write_bytes(b"753\r\n")
            sup.proof.write_bytes(evidence(bytes.fromhex(first["OSO_WIPE_RUN"])))
            second = sup.restart(env, route, slot)
            b = w.host.engine_trace(second, self.folder, w.MAP, None, self.folder)
            self.assertEqual(second["OSO_HEALTH_RECEIPTS"], "1")
            health.write_bytes(prefix+PLACED)
            self.assertFalse(sup.confirmed())
            checks.result.write_bytes(b"OK\n")
            self.assertFalse(sup.confirmed())
            sup.ack.write_bytes(evidence(bytes.fromhex(second["OSO_WIPE_RUN"]), b"OWD1"))
            self.assertTrue(sup.confirmed())
            self.assertTrue(checks.finish())
        text = ROW.decode().strip()
        (self.folder/"checkpoint.log").write_text(f"CAPTURE {text} OVERLAP\nRESTORE {text} WIPE\n")
        label = f"Mine_10 267 OSC8 3 0 0 52 {self.anchor.checksum:08x}"
        (self.folder/"checkpoint-state.log").write_text(
            f"CAPTURE Mine_10 267 0 0 0 -1\nSAVED {label}\nRESTORE Mine_10 267 0 0 0 -1\nAPPLIED {label}\n")
        self.assertEqual(w.selected(self.folder), self.anchor)
        self.assertEqual(w.tickets(self.folder/"proof", (a, b), self.anchor, 753, RAW), RECOVERED)
        self.assertEqual(w.health_logs(self.folder, "a"*64, ["OHR1"], False),
                         (receipt_rows(prefix), receipt_rows(PLACED)))
        health.write_bytes(prefix+PLACED+b"\n")
        with self.assertRaisesRegex(ValueError, "Changed OHR1"):
            w.health_logs(self.folder, "a"*64, ["OHR1"], False)
        self.assertEqual(w.host.recovery_report(save)["selected"], "primary")
        self.assertFalse(sup.ack.exists() or sup.proof.exists() or checks.result.exists())
        slot.path.write_bytes(slot.path.read_bytes()[:-1])
        with self.assertRaises(ValueError):
            w.selected(self.folder)


def frame(pos, health, keys, seq, dead=0):
    points = [list(map(str, p)) for p in pos]
    h = list(map(str, health))
    return dict(OWNERS=["1", "2", "3", "4"],
                STATE=points[0]+["1"]+points[1], EXTRA=["12", *points[2], h[2], "30", *points[3], h[3], "30"],
                LIFE=[str(dead)]+["0"]*4, SCENE=["0"], EGATE=["0"], WORLD=h[:2], MAXHP=["30", "30"],
                KEYS=list(map(str, keys)), SAMPLES=[v for i in w.SEATS for v in (str(i), str(seq))])


class Gameplay(Fixture):
    def test_only_pinned_r20_without_any_receipts_is_a_control(self):
        digest = next(iter(w.R20_HOSTS))
        start = self.folder/"DIAGNOSTIC-START.txt"
        start.write_text(f"Mine_10 party {digest}\n")
        self.assertEqual(w.health_logs(self.folder, digest, [], True), (None, None))
        with self.assertRaisesRegex(ValueError, "OHR1"):
            w.audit(self.folder)
        for header in ("a"*64, "a"*64+" OHR1", digest+" OHR1"):
            start.write_text(f"Mine_10 party {header}\n")
            with self.subTest(header=header), self.assertRaisesRegex(ValueError, "r20 control"):
                w.audit(self.folder, r20_control=True)
        start.write_text(f"Mine_10 party {digest}\n")
        (self.folder/"proof").mkdir()
        for name in (w.HEALTH_LOG, w.BEFORE_RESTART, w.AT_ACK):
            path = self.folder/name
            path.write_bytes(b"")
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "r20 control"):
                w.audit(self.folder, r20_control=True)
            path.unlink()

    def test_ohr1_complete_lines_and_child_boundary(self):
        (self.folder/"proof").mkdir()
        prefix = b"OHR1 RAW Mine_10 664 664 4 4 4 65539 7 30 110 12\n"
        parts = {w.BEFORE_RESTART: prefix, w.HEALTH_LOG: prefix+PLACED, w.AT_ACK: prefix+PLACED}
        (self.folder/"DIAGNOSTIC-START.txt").write_text(f"Mine_10 party {'a'*64} OHR1\n")
        for name, body in parts.items():
            (self.folder/name).write_bytes(body)
        for missing in parts:
            (self.folder/missing).unlink()
            with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, "Missing OHR1"):
                w.audit(self.folder)
            (self.folder/missing).write_bytes(parts[missing])
        self.assertEqual(w.health_logs(self.folder, "a"*64, ["OHR1", "BANK2"], False),
                         (receipt_rows(prefix), receipt_rows(PLACED)))
        for header in (["BANK2"], ["OHR1", "BANK3"], ["OHR1", "BANK2", "extra"]):
            with self.subTest(header=header), self.assertRaisesRegex(ValueError, "OHR1"):
                w.health_logs(self.folder, "a"*64, header, False)
        for old, data in ((prefix, prefix+PLACED[:-1]), (prefix, prefix), (b"", PLACED),
                          (prefix[:-1], prefix+PLACED), (prefix, prefix.replace(b" 7 ", b" 8 ")+PLACED)):
            (self.folder/w.BEFORE_RESTART).write_bytes(old)
            (self.folder/w.AT_ACK).write_bytes(data)
            (self.folder/w.HEALTH_LOG).write_bytes(data)
            with self.subTest(old=old, size=len(data)), self.assertRaises(ValueError):
                w.health_logs(self.folder, "a"*64, ["OHR1"], False)

    def test_opening_jump_follows_position_on_different_send_ticks(self):
        # Two standing starts. Waiting for the old 1.65 gate missed support
        # on both. The guests must stay parked throughout each solo pulse.
        for mode, send, before, launch in (
                ("unequal", 480, (-78.059, 95.114, 39.912), (-77.554, 95.189, 39.831)),
                ("mixed", 477, (-78.091, 95.005, 39.901), (-77.645, 95.136, 39.840))):
            pilot = w.Pilot(mode)

            def step(t, point):
                return pilot.step(t, frame([point]*4, [12]*4, w.IDLE, t))

            step(393, w.MARKER)
            self.assertFalse(step(send-3, before)[0] & w.JUMP)
            for age in range(0, 63, 3):
                key, *guests = step(send+age, launch)
                self.assertEqual(guests, [0]*3)
                self.assertEqual(bool(key & w.JUMP), age < 18)
                self.assertEqual(bool(key & w.FIRE), 9 <= age < 60)
                self.assertEqual(key & 15, w.steer(launch, w.LIP[2]))

    def test_west_run_up_sends_jump_before_losing_support(self):
        # Party P4's last approach, then the equivalent run-up for P1 after
        # a solo placement. Only multiples of three can issue a timed input.
        pilot = w.Pilot("unequal")

        def step(t, point, mask=0):
            return pilot.step(t, frame([point]*4, [12]*4, w.IDLE, t, mask))

        self.assertEqual(step(393, w.MARKER)[1:], (0, 0, 0))
        step(666, w.MARKER, 1)
        step(1266, (-98.69, 90.13, 41.01))
        step(1440, w.MARKER)
        before = step(1497, (-78.07, 94.84, 39.87))
        self.assertFalse(any(key & w.JUMP for key in before))
        launch = step(1500, (-77.55, 94.89, 39.78))
        self.assertTrue(all(key & w.JUMP and not key & w.FIRE for key in launch))
        self.assertTrue(all(key & w.FIRE for key in step(1509, (-76.18, 94.89, 39.35))))
        self.assertEqual([w.budget(mode) for mode in ("party", "unequal", "mixed")], [1800, 2880, 4140])

    def test_stale_receive_and_duplicate_commit_are_rejected(self):
        path = self.folder/"relay.input.log"
        initial = "RECV 1 1 1 1 4 84 84 OK\nCOMMIT 2 1 1 1 4 125 1 OK\n"
        for data in (initial+"COMMIT 3 1 1 1 0 130 0 STALE\n", "RECV 1 1 1 1 4 3905 3747 STALE\n"):
            path.write_text(data)
            with self.assertRaisesRegex(ValueError, "Invalid (relay commit|timed receive)"):
                w.relay_inputs(self.folder, w.OWNERS)

    def test_per_recipient_life_and_native_sample(self):
        # A tiny P2 feed. At 5 the local HUD must report P2's 8, not P1's 3.
        path = self.folder/"p2.log"
        data = ["ID 2", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15", "GENERATIONS 1 2 3 4",
                "HEADING 1", "LEVEL 1 Mine_10"]
        frames = {}
        for t in range(1, 7):
            seq = 2 if t == 4 else 0
            f = frame(self.anchor.positions, [12]*4, w.IDLE, seq)
            f.update(CREDIT=["0", "0", "-1"], FLAGS=list(map(str, WORLD[:7])),
                     CELLS=list(map(str, WORLD[7:])), VEHICLE=["0"]*19)
            f["SAMPLES"] = ["0", "0", "2" if seq else "0", str(seq), "0", "0", "0", "0"]
            if t == 5:
                f["LIFE"] = ["3", "3", "8", "0", "0"]
            frames[t] = f
            peer = dict(f, ACTIVE=["15"], SAMPLE=[str(seq)], LIFE=["3", "8"] if t == 5 else ["0", "0"])
            for kind in "LIFE CREDIT FLAGS CELLS MAXHP SCENE EGATE EXTRA KEYS ACTIVE VEHICLE SAMPLE STATE WORLD".split():
                data.append(" ".join([kind, str(t), *peer[kind]]))
            if t == 2:
                data.append("SAVED 2 Mine_10")
            if t == 3:
                data.append("INPUTT 2 0 3")
        raw = "\n".join(data)+"\n"
        path.write_text(raw)
        polls = {(4, 2): (2, 2, 0)}
        relay = ({2: {1: (0, 0, 0), 2: (3, 0, 3)}}, {(2, 2): (3, 2, 0)})

        def verify():
            w.socket(self.folder, 2, frames, {0: w.IDLE, 3: w.IDLE}, polls, relay, 2, 6)

        verify()
        for wrong in (raw.replace("LIFE 5 3 8", "LIFE 5 3 3"), raw.replace("SAMPLE 4 2", "SAMPLE 4 0"),
                      raw.replace("SAVED 2", "SAVED 1"), raw.replace("ACTIVE 6 15", "ACTIVE 6 13")):
            path.write_text(wrong)
            with self.assertRaises(ValueError):
                verify()
        path.write_text(raw)
        # A matching neutral sample from the previous engine is still stale.
        with self.assertRaisesRegex(ValueError, "unmatched native"):
            w.socket(self.folder, 2, frames, {0: w.IDLE, 3: w.IDLE}, polls, relay, 2, 3)
        relay[1][2, 2] = (4, 2, 0)
        with self.assertRaisesRegex(ValueError, "stale relay"):
            w.socket(self.folder, 2, frames, {0: w.IDLE, 3: w.IDLE}, polls, relay, 2, 3)
        relay[1][2, 2] = (3, 2, 0)
        polls.clear()
        with self.assertRaisesRegex(ValueError, "unmatched native"):
            verify()

    def test_reset_after_wipe_and_post_restore_motion(self):
        pilot = w.Pilot("party")
        trace = self.traces[1]
        survey = trace.with_suffix(".survey.log")
        survey.write_text("".join(f"OHP1 ENTRY Mine_10 1 {s} {s} {s} {v[0]} 30 110 {v[3]}\n"
                                  for s, v in zip((0, 2, 3, 4), RECOVERED)) +
                          "SURVEY Mine_10 RESTORED\n" +
                          "".join(f"CELL {i} {v}\n" for i, v in enumerate(WORLD[7:])) +
                          "".join(f"HEALTH {i+1} 1 {i} 9 30 110\n" for i in range(3)))
        points = list(self.anchor.positions)
        pilot.step(753, frame(points, [0]*4, w.IDLE, 0, 15))
        frames = dict.fromkeys(range(1, 754))
        heading = []
        keys = w.IDLE
        for t in range(754, 1300):
            for i, mask in enumerate(keys):
                if mask:
                    self.assertEqual(mask, 4)
                    points[i] = (points[i][0]+.03, *points[i][1:])
                    lease = RESTORE_LEASES[i+1]
                    heading.append(f"HEADING1 {t-753} {i+1} {lease} Mine_10 4 {i+1} {t} 16385 0 1\n")
            frames[t] = frame(points, [9, 7, 7, 7], keys, t)
            keys = pilot.step(t, frames[t])
        trace.with_suffix(".heading.log").write_text("".join(heading))
        frames[754]["KEYS"].extend(RESTORE_KEYS)

        def verify():
            return w.placement(trace, frames, self.anchor, 753, RECOVERED, receipts=receipt_rows(PLACED))

        self.assertEqual(len(verify()), 4)
        frames[754]["KEYS"][8] = "6881282"
        with self.assertRaisesRegex(ValueError, "PLACED pose"):
            verify()
        frames[754]["KEYS"][8] = "6881281"
        frames[754]["EXTRA"][1] = "-85.9"
        with self.assertRaisesRegex(ValueError, "first-frame"):
            verify()
        frames[754]["EXTRA"][1] = "-86"
        frames[1280]["WORLD"][0] = "30"
        with self.assertRaisesRegex(ValueError, "health"):
            verify()
        frames[1280]["WORLD"][0] = "9"
        original = survey.read_text()
        survey.write_text(original.replace("CELL 30 0", "CELL 30 2"))
        with self.assertRaisesRegex(ValueError, "post-commit"):
            verify()
        survey.write_text(original.replace("ENTRY Mine_10 1 3", "HELD Mine_10 1 3"))
        with self.assertRaisesRegex(ValueError, "commit"):
            verify()

    def test_post_sector_readback_all_fields_and_wire(self):
        f = frame(self.anchor.positions, [9, 7, 7, 7], w.IDLE, 0)
        f["KEYS"].extend(RESTORE_KEYS)

        def verify(log):
            w.placed_receipts(log, 754, f, self.anchor, RESTORE_LEASES, RECOVERED)

        good = receipt_rows(PLACED)
        verify(good)
        for log in (good[1:], good+good[:1], [good[0], good[1], good[1], good[3]], good[::-1]):
            with self.assertRaises(ValueError):
                verify(log)
        for seat, index, wrong in (
                (1, 7, "1"), (1, 8, "65540"), (1, 19, "12"), (2, 2, "Learn_10"), (2, 3, "754"),
                (2, 4, "1"), (2, 6, "3"), (2, 7, "4294967298"), (2, 8, "65537"), (2, 8, "65536"),
                (2, 9, "754"), (2, 10, "PREVIOUS"), (2, 10, "PRIMARY"), (2, 11, "-86.001"),
                (2, 12, "nan"), (2, 13, "41.0"), (2, 14, "2"), (2, 15, "6881283"), (2, 16, "9"),
                (2, 17, "29"), (2, 18, "111"), (2, 19, "7"), (2, 20, "7"), (3, 21, "29"), (4, 22, "-1")):
            log = receipt_rows(PLACED)
            log[seat-1][index] = wrong
            with self.subTest(seat=seat, field=index, wrong=wrong), self.assertRaises(ValueError):
                verify(log)
        for index, wrong in ((4, "0"), (4, "65537"), (8, "0"), (8, "65536"), (8, "4294967297")):
            log = receipt_rows(PLACED)
            f["KEYS"][index] = log[0][14 if index == 4 else 15] = wrong
            with self.subTest(key=index, wrong=wrong), self.assertRaises(ValueError):
                verify(log)
            f["KEYS"][index] = RESTORE_KEYS[index-4]
        f["EXTRA"][4] = "9"
        with self.assertRaisesRegex(ValueError, "PLACED health"):
            verify(good)

    def falls(self, solos, *, long_zero=False, clip147=False):
        # Isolated reader vectors: P1-only survivor returns, then staggered deaths.
        trace = self.traces[0]
        records = [f"OHP1 EXIT Mine_10 267 {s} {s} {s} 12 30 110 12\n" for s in range(5)]
        heading, frames, edges, ai, life = [], {}, [], [], []
        for n in range(solos+1):
            base = n*1000
            solo = n < solos
            seats = (1,) if solo else w.SEATS
            ticks = [base+660+i for i in seats]
            old, after = (12, 7, 2)[n], (7, 2, 0)[n]
            edges.append(f"EDGE {base+560} Mine_10 1 0 0 0 15 22\n")
            ai.append(f"Mine_10 {base+560} 1 1 eProc_SubHitPoints -1\n")
            if long_zero and not after:
                offset = base + (66 if clip147 else 0)
                turn, finish, ticks[0] = offset+865, offset+1205, offset+1267
                edges.extend((f"EDGE {turn} Mine_10 1 0 0 0 22 44\n",
                              f"EDGE {finish} Mine_10 1 0 0 0 44 45\n"))
                for step in range(base+560, ticks[0]+1):
                    ai.append(f"Mine_10 {step} 1 1 eProc_SetHitPoints -1\n")
                    if clip147 and step in (base+827, turn):
                        ai.append(f"Mine_10 {step} 1 1 eCond_CheckActionEnd 1\n")
                        if step == base+827:
                            ai.append(f"Mine_10 {step} 1 1 eFunc_GetHitPoints -1\n")
                    if step == turn:
                        ai.extend([f"Mine_10 {step} 1 1 eFunc_GetHitPoints -1\n"]*2)
                    if step in (turn, finish):
                        ai.append(f"Mine_10 {step} 1 1 eProc_SetHitPoints -1\n")
                ai.append(f"Mine_10 {ticks[0]} 1 1 eProc_FixePositionPerso -1\n")
            else:
                ai.append(f"Mine_10 {ticks[0]} 1 1 eFunc_GetHitPoints -1\n")
            ai.append(f"Mine_10 {ticks[0]} 1 1 eProc_PlayerIsDeadWithPlacement -1\n")
            for t, i in sorted(zip(ticks, seats)):
                h = after if i == 1 else 7
                phase = "DEATH_POSITIVE" if h else "DEATH_ZERO"
                baseline = 15 if long_zero and not h else 12
                records.append(f"OHP1 {phase} Mine_10 {t} {i} {i} {i} {h} 30 110 {baseline}\n")
                life.append(["DEATH", str(t-1), str(1 << (i-1))])
            if solo:
                records.append(f"OHP1 PLACEMENT Mine_10 {base+1261} 1 1 1 {after} 30 110 12\n")
                life.extend([["RECOVER", str(base+1261), "1", "22", "106", "106"],
                             ["LIFE", str(base+1261), "0", "0", "14", "14", "2"]])
            else:
                life.append(["LIFE", str(max(ticks)), "15", "0", "0", "0", "4"])
            for age in range(267, 1267 if solo else max(ticks)-base+90):
                t = base+age
                x = -86 + min(12, max(0, age-400)*.12)
                y = 92.5 + min(3, max(0, age-400)*.05) - min(7.5, max(0, age-500)*.125)
                z = 41 + max(0, 3-abs(age-510)*.2) - min(3, max(0, age-530)*.1)
                keys = 4 if 400 <= age < 480 else 17 if 480 <= age < 500 else 0
                health, masks, points, timers = [old, 12, 12, 12], [0]*4, list(self.anchor.positions), [0]*4
                dead = 0
                for i, d in enumerate(ticks):
                    if not solo or age < 1261:
                        points[i] = (x, y, z)
                    masks[i] = keys
                    if age >= 560:
                        health[i] = 7 if i else after
                    if t >= d and (not solo or age < 1261):
                        dead |= 1 << i
                        health[i] = 0
                        timers[i] = max(0, 10-(t-d)//60)
                    if keys:
                        heading.append(f"HEADING1 {t} {i+1} {i+1} Mine_10 {keys} {i+1} {t} 16385 0 1\n")
                frames[t] = frame(points, health, masks, t, dead)
                if clip147 and not after and 560 <= age < 931:
                    clip = next(c for until, c in ((628, 147), (662, 145), (827, 146), (931, 143)) if age < until)
                    frames[t]["KEYS"].extend(["0"]*4 + [str((clip << 16)+1)] + ["0"]*3)
                if dead != 15:
                    frames[t]["LIFE"][1:] = map(str, timers)
        trace.write_text("".join(edges))
        trace.with_suffix(".survey.log").write_text("".join(records))
        trace.with_suffix(".trace.ai").write_text("".join(ai))
        trace.with_suffix(".heading.log").write_text("".join(heading))
        return trace, life, frames, ticks

    def test_solo_placement_and_mixed_zero(self):
        for count, mode in ((1, "unequal"), (2, "mixed")):
            trace, life, frames, ticks = self.falls(count)
            args = trace, life, frames, self.anchor, ticks[-1]+89, mode
            raw, returns, final = w.deaths(*args)
            self.assertEqual(final, ticks)
            self.assertEqual(raw[0], (2 if count == 1 else 0, 30, 110, 12))
            self.assertEqual([r["placement"] for r in returns], [1261, 2261][:count])
            frames[1261]["WORLD"][0] = "30"
            with self.assertRaisesRegex(ValueError, "survivor placement"):
                w.deaths(*args)
            frames[1261]["WORLD"][0] = "7"
            frames[661]["LIFE"][1] = "0"
            with self.assertRaisesRegex(ValueError, "spectator clocks"):
                w.deaths(*args)

    def test_staggered_team_native_proof(self):
        trace, life, frames, ticks = self.falls(0)
        survey = trace.with_suffix(".survey.log")
        records = survey.read_text().splitlines(keepends=True)

        def verify():
            return w.deaths(trace, life, frames, self.anchor, 753, "party")

        self.assertEqual(verify(), (((7, 30, 110, 12),)*4, [], ticks))
        for bad in ("".join(records[:-1]), "".join(records).replace("664 4 4 4", "664 4 4 4294967300"),
                    "".join(records).replace("663 3 3 3 7", "663 3 3 3 12"),
                    "".join(records).replace("DEATH_POSITIVE", "DEATH_ZERO")):
            survey.write_text(bad)
            with self.assertRaises(ValueError):
                verify()
        survey.write_text("".join(records))
        life[-2][-1] = "15"
        with self.assertRaises(ValueError):
            verify()

    def test_every_fall_including_solos_and_true_zero(self):
        trace, life, frames, ticks = self.falls(2)
        ai = trace.with_suffix(".trace.ai")
        ai.write_text(ai.read_text().replace("2661 1 1 eProc_PlayerIsDeadWithPlacement",
                                             "2661 1 1 eProc_PlayerIsDead"))
        log = []
        for t, seat, actor, site, opcode, h in (
                (661, 1, 1, 32, 92, 7), (1661, 1, 1, 32, 92, 2), (2661, 1, 1, 32, 79, 0),
                (2662, 2, 65538, 36, 92, 7), (2663, 3, 65537, 36, 79, 7), (2664, 4, 65539, 36, 92, 7)):
            identity = f"{t} {seat} {seat} {seat} {actor}"
            log.append(f"OHR1 MARK Mine_10 {t-1} {identity} I22 1 M7 {site} P{opcode}".split())
            log.append(f"OHR1 RAW Mine_10 {t} {identity} {h} 30 110 12".split())

        def verify(data):
            return w.deaths(trace, life, frames, self.anchor, 2753, "mixed", receipts=data)

        values, rounds, actual = verify(log)
        self.assertEqual((values[0], len(rounds), actual), ((0, 30, 110, 12), 2, ticks))
        for bad in (log[2:], log[1:], log+log[-2:], log[:-1], [log[1], log[0], *log[2:]]):
            with self.assertRaisesRegex(ValueError, "OHR1"):
                verify(bad)
        for n, index, wrong in (
                (0, 8, "2"), (1, 12, "7"), (4, 13, "P92"), (5, 9, "12"), (6, 0, "OHR2"),
                (6, 2, "Learn_30"), (6, 3, "2662"), (6, 4, "2661"), (6, 5, "3"), (6, 6, "1"),
                (6, 7, "4294967298"), (6, 8, "65536"), (6, 9, "I24"), (6, 10, "2"), (6, 11, "M58"),
                (6, 12, "41"), (6, 13, "P80"), (7, 3, "2661"), (7, 4, "2663"), (7, 6, "3"),
                (7, 7, "1"), (7, 8, "65541"), (7, 9, "0"), (7, 10, "31"), (7, 11, "109"), (7, 12, "11")):
            bad = [row[:] for row in log]
            bad[n][index] = wrong
            with self.subTest(row=n, index=index), self.assertRaisesRegex(ValueError, "OHR1"):
                verify(bad)
        log[8][8] = log[9][8] = "65538"
        with self.assertRaisesRegex(ValueError, "actor"):
            verify(log)

    def test_simultaneous_notices_before_post_ai_samples(self):
        frames = {664: {"OWNERS": ["1", "2", "3", "4"]}}
        life = [["DEATH", "663", "4"], ["DEATH", "663", "2"]]
        records = [("DEATH_POSITIVE", 664, 2, 18446744073709551615, (7, 30, 110, 12)),
                   ("DEATH_POSITIVE", 664, 3, 3, (7, 30, 110, 7))]
        log = receipt_rows(b"""OHR1 MARK Mine_10 663 664 3 3 3 65537 I22 1 M7 32 P92
OHR1 MARK Mine_10 663 664 2 2 18446744073709551615 65538 I22 1 M7 36 P79
OHR1 RAW Mine_10 664 664 2 2 18446744073709551615 65538 7 30 110 12
OHR1 RAW Mine_10 664 664 3 3 3 65537 7 30 110 7
""")
        w.death_receipts(log, records, life, frames, {}, set())
        for order in ((1, 0, 2, 3), (0, 3, 1, 2), (0, 1, 3, 2)):
            with self.assertRaisesRegex(ValueError, "binding"):
                w.death_receipts([log[i] for i in order], records, life, frames, {}, set())
        frames[664]["OWNERS"][1] = "3"
        with self.assertRaisesRegex(ValueError, "binding"):
            w.death_receipts(log, records, life, frames, {}, set())

    def zero_receipts(self, death):
        log = []
        for t, seat, h in ((661, 1, 7), (1661, 1, 2), (2662, 2, 7), (2663, 3, 7), (2664, 4, 7), (death, 1, 0)):
            identity = f"{t} {seat} {seat} {seat} {1 if seat == 1 else 65535+seat}"
            site = "I45 1 M58 27 P92" if t == death else "I22 1 M7 32 P92"
            log.append(f"OHR1 MARK Mine_10 {t-1} {identity} {site}".split())
            log.append(f"OHR1 RAW Mine_10 {t} {identity} {h} 30 110 {15 if not h else 12}".split())
        return log

    def test_long_zero_requires_its_own_i45_site_and_edges(self):
        trace, life, frames, ticks = self.falls(2, long_zero=True)
        log = self.zero_receipts(3267)

        def verify():
            return w.deaths(trace, life, frames, self.anchor, 3356, "mixed", receipts=log)

        values, _, final = verify()
        self.assertEqual((values[0], final), ((0, 30, 110, 15), [3267, 2662, 2663, 2664]))
        for wrong in ("I22 1 M7 32 P92", "I45 1 M58 27 P79", "I45 1 M58 26 P92"):
            log[-2][9:] = wrong.split()
            with self.assertRaisesRegex(ValueError, "I45 site"):
                verify()
        log[-2][9:] = "I45 1 M58 27 P92".split()
        edges = trace.read_text()
        for bad in (edges.replace("22 44", "22 24"), edges.replace("44 45", "44 22"),
                    edges.replace("3205", "3206"), edges.replace("2865", "2866")):
            trace.write_text(bad)
            with self.assertRaisesRegex(ValueError, "I45 zero tail"):
                verify()
        trace.write_text(edges.replace("3205", "2864"))
        with self.assertRaisesRegex(ValueError, "Out-of-order Mine transitions"):
            verify()
        trace.write_text(edges)
        path = trace.with_suffix(".trace.ai")
        data = path.read_text()
        for bad in (data.replace("2865 1 1 eFunc_GetHitPoints", "2865 1 2 eFunc_GetHitPoints", 1),
                    data.replace("2600 1 1 eProc_SetHitPoints", "2600 1 1 eProc_None"),
                    data.replace("Mine_10 3205 1 1 eProc_SetHitPoints -1\n", "", 1),
                    data.replace("eProc_FixePositionPerso", "eFunc_GetHitPoints"),
                    data.replace("3267 1 1 eProc_PlayerIsDeadWithPlacement", "3267 1 1 eProc_PlayerIsDead"),
                    data.replace("Mine_10 661 1 1 eFunc_GetHitPoints -1\n", "")):
            path.write_text(bad)
            with self.assertRaisesRegex(ValueError, "Unbound"):
                verify()
        path.write_text(data)
        frames[2620]["WORLD"][0] = "1"
        with self.assertRaisesRegex(ValueError, "unproven pre-zero fall"):
            verify()

    def test_extended_zero_needs_clip_action_ends_and_continuous_zero(self):
        trace, life, frames, ticks = self.falls(2, long_zero=True, clip147=True)
        log = self.zero_receipts(3333)

        def verify():
            return w.deaths(trace, life, frames, self.anchor, ticks[0]+89, "mixed", receipts=log)

        self.assertEqual(verify()[0][0], (0, 30, 110, 15))
        log[-2][-1] = "P79"
        with self.assertRaisesRegex(ValueError, "I45 site"):
            verify()
        log[-2][-1] = "P92"
        path = trace.with_suffix(".trace.ai")
        original = path.read_text()
        for event in ("2827 1 1 eCond_CheckActionEnd", "2931 1 1 eCond_CheckActionEnd",
                      "2827 1 1 eFunc_GetHitPoints", "2900 1 1 eProc_SetHitPoints"):
            path.write_text(original.replace(event, event.replace(" 1 1 ", " 1 2 ")))
            with self.subTest(event=event), self.assertRaisesRegex(ValueError, "Unbound"):
                verify()
        path.write_text(original)
        for t in (2560, 2628, 2662, 2827):
            original_clip = frames[t]["KEYS"][8]
            frames[t]["KEYS"][8] = "0"
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "I45"):
                verify()
            frames[t]["KEYS"][8] = original_clip
        frames[3300]["WORLD"][0] = "1"
        with self.assertRaisesRegex(ValueError, "unproven pre-zero fall"):
            verify()

    def test_walk_off_and_off_target_jump_still_fail(self):
        trace, life, frames, ticks = self.falls(0)
        # P4 has input, HP, native notice and LIFE evidence in both cases.
        for t in range(480, 560):
            frames[t]["EXTRA"][8] = "41" if t < 530 else str(41-(t-530)*.1)
        with self.assertRaisesRegex(ValueError, "P4 failed bank jump"):
            w.deaths(trace, life, frames, self.anchor, ticks[-1]+89, "party")
        trace, life, frames, ticks = self.falls(0)
        for t in range(500, ticks[-1]):
            frames[t]["EXTRA"][7] = "95.5"
        with self.assertRaisesRegex(ValueError, "P4 failed bank jump"):
            w.deaths(trace, life, frames, self.anchor, ticks[-1]+89, "party")

    def test_regular_death_stays_in_i22_with_a_prior_read(self):
        trace, life, frames, ticks = self.falls(0)
        args = trace, life, frames, self.anchor, ticks[-1]+89, "party"
        edges = trace.read_text()
        trace.write_text(edges+"EDGE 590 Mine_10 1 0 0 0 22 44\n")
        with self.assertRaisesRegex(ValueError, "left I22"):
            w.deaths(*args)
        trace.write_text(edges)
        path = trace.with_suffix(".trace.ai")
        hit, read, death = path.read_text().splitlines(keepends=True)
        path.write_text(hit+death+read)
        with self.assertRaisesRegex(ValueError, "Unbound"):
            w.deaths(*args)


class Archives(unittest.TestCase):
    @unittest.skipUnless((w.survey.EVIDENCE/"diagnostic-wipe-el85_a5c").exists(), "No local r21 party")
    def test_r21_party_still_replays_all_sockets(self):
        result = w.audit(w.survey.EVIDENCE/"diagnostic-wipe-el85_a5c")
        self.assertEqual((result["evidence"], result["receipt_pairs"], result["deaths"], result["restored"]),
                         ("OHR1", 4, [666, 724, 724, 723], 814))

    @unittest.skipUnless(all((w.survey.EVIDENCE/("diagnostic-wipe-"+name)).exists()
                             for name in ("lep6axsw", "b7o50blo")), "No local r21 missed jumps")
    def test_r21_walk_offs_fail_and_new_pulse_precedes_loss_of_support(self):
        for suffix, mode, old, new in (("lep6axsw", "unequal", 489, 480), ("b7o50blo", "mixed", 486, 477)):
            folder = w.survey.EVIDENCE/("diagnostic-wipe-"+suffix)
            with self.assertRaisesRegex(ValueError, "P1 failed bank jump"):
                w.audit(folder)
            frames = w.host_frames(folder)
            sends = {int(r[3]): (r[1], int(r[2])) for r in w.rows(folder/"p1.log") if r[0] == "INPUTT"}
            self.assertEqual(min(t for t, (_, k) in sends.items() if k & w.JUMP), old)
            pilot = w.Pilot(mode)
            # Compare only the unchanged prefix and the first changed send.
            for t in range(1, new+1):
                key = pilot.step(t, frames[t])[0]
                if t % 3 == 0 and t < new:
                    self.assertEqual(key, sends[t][1])
            self.assertTrue(key & w.JUMP)
            # The original sample in this slot was still running (clip 2).
            at = next(t for t in range(new+1, old) if frames[t]["SAMPLES"][1] == sends[new][0])
            self.assertEqual(int(frames[at]["KEYS"][8]) >> 16, 2)
            self.assertLess(w.math.dist(w.pose(frames[at])[0][:2], w.LIP[1]), 3)

    @unittest.skipUnless((w.survey.EVIDENCE/"diagnostic-wipe-ot5p3s6z").exists(), "No local r20 control")
    def test_r20_party_control_never_qualifies_as_ohr1(self):
        folder = w.survey.EVIDENCE/"diagnostic-wipe-ot5p3s6z"
        with self.assertRaisesRegex(ValueError, "OHR1"):
            w.audit(folder)
        result = w.audit(folder, r20_control=True)
        self.assertEqual(result["evidence"], "r20-control-only")
        self.assertFalse(result["native_health"] or result["campaign_credit"])
        self.assertEqual((result["checkpoint"], result["deaths"], result["restored"]),
                         (267, [668, 686, 686, 685], 776))
        frames = w.host_frames(folder)
        first = sorted(folder.glob("*.trace"))[0]
        applied = w.headings(first, frames, 0, {})[2]
        args = frames, 2, 267, 686, result["pre_zero"][1], applied
        with self.assertRaisesRegex(ValueError, "P2 failed bank jump"):
            w.fall(*args)
        self.assertEqual(w.fall(*args, r20_control=True), 582)
        frames[582]["KEYS"][9] = "0"
        with self.assertRaisesRegex(ValueError, "failed bank jump"):
            w.fall(*args, r20_control=True)

    @unittest.skipUnless((w.survey.EVIDENCE/"diagnostic-wipe-38feafar").exists(), "No local unequal journal")
    def test_unequal_repeat_stale_commit_fails_even_as_control(self):
        folder = w.survey.EVIDENCE/"diagnostic-wipe-38feafar"
        with self.assertRaisesRegex(ValueError, "OHR1"):
            w.audit(folder)
        with self.assertRaisesRegex(ValueError, "Invalid relay commit"):
            w.audit(folder, r20_control=True)

    @unittest.skipUnless((w.survey.EVIDENCE/"diagnostic-wipe-po38rh1z").exists(), "No local mixed journal")
    def test_mixed_tail_does_not_replace_restart_or_relay_proof(self):
        folder = w.survey.EVIDENCE/"diagnostic-wipe-po38rh1z"
        with self.assertRaisesRegex(ValueError, "OHR1"):
            w.audit(folder)
        with self.assertRaisesRegex(ValueError, "restart headings"):
            w.audit(folder, r20_control=True)
        with self.assertRaisesRegex(ValueError, "Invalid relay commit"):
            w.relay_inputs(folder, w.OWNERS)

    @unittest.skipUnless((w.survey.EVIDENCE/"diagnostic-mine-2jur7fii").exists(), "No local archives")
    def test_recorded_negative_controls(self):
        self.assertEqual(w.archives()["verified_wipes"], 0)
        setup, = (w.survey.EVIDENCE/"ability-jl3m93cc").glob("*.trace")
        with self.assertRaisesRegex(ValueError, "setup"):
            w.life_log(setup)
        for name in ("diagnostic-mine-2jur7fii", "traversal-nrgq795r", "astro-route-5_wo0nqu"):
            with self.subTest(name=name), self.assertRaises((ValueError, FileNotFoundError)):
                w.audit(w.survey.EVIDENCE/name)


if __name__ == "__main__":
    unittest.main()
