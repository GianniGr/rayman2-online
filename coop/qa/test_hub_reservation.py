"""In-memory reservation, peer and native fixtures. No host or sockets."""
import asyncio
import unittest
from unittest.mock import AsyncMock, Mock, patch

from campaign.compile_events import parse_trace
from qa import hub_reservation as probe
from qa.hub_destination import ONWARD, REPLAY


ORIGINAL = [1, 2, 3, 4]
AWAY = [0, 2, 3, 4]
BACK = [5, 2, 3, 4]


def links(case):
    # Expiry deliberately occurs at 50 Hz, not at a fixed 480-frame offset.
    returning = case == "resume"
    resolved = 814 if returning else 910
    record = dict(case=case, drop=510, resolved=resolved)
    if returning:
        record.update(joined=812, rotated=True)
    else:
        record.update(expired_rejected=True)
    rows = []
    boundary = resolved+995
    for t in range(1, boundary+61):
        ids = ORIGINAL if t <= 510 else BACK if returning and t >= 811 else AWAY
        active = 15 if t <= 510 or returning and t >= 815 else 14
        ack = dict.fromkeys("1234" if t <= 510 or returning and t >= 812 else "234", 0)
        presence = elapsed = None
        if t >= 510:
            elapsed = (t-510)/50
            presence = [15, *ORIGINAL] if t == 510 else [14, *ORIGINAL]
            if t >= resolved:
                presence = [15, *ORIGINAL] if returning else [14, *AWAY]
        level, first = ("mapmonde", 1) if t <= boundary else ("learn_10", boundary+1)
        rows.append([t, level, first, 15 if ids[0] else 14, ids[:], active, ack, None, elapsed, presence])
    return rows, record


def capture(case):
    rows, record = links(case)
    handoff = record["resolved"]
    boundary = len(rows)-60
    plan = list(probe.schedule(case, handoff))
    frames, commands = [], []
    cells = [0]*45
    cells[26], cells[29], cells[35], cells[43] = 384, 2147483648, 4096, 16252928
    for t, row in enumerate(rows, 1):
        ids, active, ack = row[4:7]
        owners = ORIGINAL if active == 15 or t == 511 else AWAY
        keys, samples = [0]*4, [0]*8
        source = t-2
        for seat in range(1, 5):
            if source < 1 or t > boundary or (seat == 1 and (t > 510 and (case == "expire" or t < 817))):
                continue
            key = probe.sparse.command(plan, source, seat)
            if key or t % 3 == 0:
                # The resumed client reuses sequence numbers from the first connection.
                seq = t-812 if seat == 1 and t > 510 else t
                commands.append((seat, seq, source, key))
                keys[seat-1] = key
                samples[2*seat-2:2*seat] = [ids[seat-1], seq]
                ack[str(seat)] = seq
        fraction = min(1., max(0., (t-handoff-545)/100))
        main = [a+(b-a)*fraction for a, b in zip(ONWARD.position, REPLAY.position)]
        state = " ".join(map(str, main))+" 1 4 5 6"
        parts = dict(LIFE="0", EGATE="0", SCENE="0", STATE=state, EXTRA="12 1 2 3 0 0 4 5 6 0 0",
                     KEYS=" ".join(map(str, keys)), CREDIT="0 0 -1" if t <= boundary else "5 0 5",
                     WORLD="0 0 2 0 84,murfy,SDZ_MurfyMM,110,3,3,0,0,0 "
                           "13,pastille,YAM_Pastille,110,0,0,-4.54568,-17.853,-7.85975")
        if t != boundary:
            parts.update(FLAGS="0 0 4 2 0 0 0" if t < 187 else "2 0 0 2 0 0 0",
                         CELLS=" ".join(map(str, cells)))
        row[7] = probe.sparse.fingerprint({k: v.split() for k, v in parts.items()})
        parts.update(OWNERS=" ".join(map(str, owners)), SAMPLES=" ".join(map(str, samples)))
        frames.append({k.encode(): v.encode().split() for k, v in parts.items()})
    return rows, frames, record, boundary, 187, commands


def script(record):
    base = record["resolved"]
    end = base+995
    clock = {t: t+9 for t in range(1, end+1)}
    edges = [(439, "84 28 33 0 3 4"), (base+427, "84 28 33 0 4 5"),
             (base+546, "35 9 14 0 2 3"), (base+546, "34 12 13 0 2 3"),
             (base+640, "34 12 13 0 3 2"), (base+646, "35 9 14 0 3 2"),
             (base+902, "34 12 13 0 2 4"), (base+905, "13 11 12 0 2 3"),
             (base+915, "14 11 12 0 2 3"), (base+965, "34 12 13 0 4 5")]
    trace = ["VISIT 1 Mapmonde"]+[f"EDGE {clock[t]} Mapmonde {key}" for t, key in edges]
    trace.append(f"BOUNDARY {end} EXIT Learn_10 0")
    visit, = parse_trace(("\n".join(trace)+"\n").encode())
    events = ["Mapmonde 449 84 1 eFunc_TextAffiche -1"]
    for t in (462, 572, 612, 652, 762, base+77, base+147, base+217, base+287, base+357, base+427, base+902):
        actor = "34 4" if t in (762, base+902) else "84 3"
        value = int(t == 462 or t > base+77)
        events.append(f"Mapmonde {clock[t]} {actor} eCond_JustPressedBut {value}")
    events.append(f"Mapmonde {clock[end]} 13 1 eProc_ChangeMap -1")
    return visit, events, clock


class Reservation(unittest.TestCase):
    def test_return_and_expiry_replay(self):
        for case in ("resume", "expire"):
            with self.subTest(case=case):
                data = capture(case)
                base = data[2]["resolved"]
                owners, positions, accepted, rejected = probe.controls(*data)
                self.assertEqual(owners, ORIGINAL if case == "resume" else AWAY)
                self.assertEqual([p[0] for p in rejected], [572, 612, 652, 692, 762, base+77])
                proof = probe.native(*script(data[2]), positions, accepted, rejected)
                self.assertEqual(proof["confirmations"], [462]+[base+147+70*i for i in range(5)])
                self.assertEqual((proof["up"], proof["jump"], proof["exit_tick"]),
                                 (base+542, base+902, base+995))

    def test_actor_absence_alone_cannot_prove_hold(self):
        for case in ("resume", "expire"):
            rows, record = links(case)
            rows[571][9] = [14, *AWAY]
            with self.assertRaisesRegex(ValueError, "retained"):
                probe.reservation(rows, record)

    def test_unrotated_replaced_or_unverified_resume(self):
        for field in ("token", "generation", "identity", "guest"):
            rows, record = links("resume")
            if field == "token":
                record["rotated"] = False
            elif field == "generation":
                rows[record["resolved"]+29][4][0] = 1
            elif field == "identity":
                rows[999][9] = [15, *BACK]
            else:
                rows[999][4][2] = 7
            with self.subTest(field=field), self.assertRaises(ValueError):
                probe.reservation(rows, record)

    def test_expiry_needs_real_deadline_and_ticket_rejection(self):
        for field in ("early", "gap", "ticket"):
            rows, record = links("expire")
            if field == "early":
                rows[909][8] = 7.99
            elif field == "gap":
                for row in rows[510:909]:
                    row[8] *= .8
            else:
                record["expired_rejected"] = False
            with self.subTest(field=field), self.assertRaises(ValueError):
                probe.reservation(rows, record)

    def test_native_owner_and_transport_generation_are_not_interchangeable(self):
        data = capture("resume")
        frames = data[1]
        first = data[2]["resolved"]+147
        for field, new in ((b"OWNERS", b"5"), (b"SAMPLES", b"1")):
            with self.subTest(field=field):
                frames[first-1][field][0] = new
                with self.assertRaises(ValueError):
                    probe.controls(*data)
                frames[first-1][field][0] = b"1" if field == b"OWNERS" else b"5"

    def test_missing_hand_off_neutral_or_guest_receipt(self):
        data = capture("expire")
        rows, _, record = data[:3]
        rows[571][6]["2"] = 0
        with self.assertRaisesRegex(ValueError, "Unacknowledged"):
            probe.controls(*data)
        rows[571][6]["2"] = 572
        for row in rows[record["resolved"]:record["resolved"]+139]:
            row[6]["2"] = 0
        with self.assertRaisesRegex(ValueError, "neutral"):
            probe.controls(*data)

    def test_hold_requires_explicit_native_rejection_and_stationary_main(self):
        data = capture("expire")
        _, positions, accepted, rejected = probe.controls(*data)
        visit, events, clock = script(data[2])
        for changed in (events[:2]+events[3:], events[:2]+[events[2][:-1]+"1"]+events[3:],
                        events[:-1]+[events[-1].replace(" 13 ", " 14 ")]):
            with self.assertRaises(ValueError):
                probe.native(visit, changed, clock, positions, accepted, rejected)
        positions[700] = REPLAY.position
        with self.assertRaisesRegex(ValueError, "without authority"):
            probe.native(visit, events, clock, positions, accepted, rejected)


class Handshake(unittest.IsolatedAsyncioTestCase):
    async def test_level_can_arrive_before_subscription(self):
        reader = asyncio.StreamReader()
        reader.feed_data(b"LEVEL 1 Mapmonde 3 1 1\nSTATE 811 1 2 3 0 4 5 6\nWORLD 811 0 0 0 0\n"
                         b"TIMED 1\nGENERATIONS 5 2 3 4\nROSTER 15\nACTIVE 812 14\nSAMPLE 812 0\n"
                         b"STATE 812 1 2 3 1 4 5 6\nWORLD 812 0 0 0 0\n")
        writer = Mock(drain=AsyncMock(), is_closing=Mock(return_value=False))
        peer = probe.sparse.Peer(reader, writer, 1)
        peer.token = b"b"*64
        row = await probe.resume(peer, b"a"*64)
        self.assertEqual(row[:5], (812, "Mapmonde", 1, 15, (5, 2, 3, 4)))
        self.assertTrue(peer.timed)
        self.assertEqual(peer.sample, (812, 0))
        with self.assertRaisesRegex(ValueError, "rotation"):
            await probe.resume(peer, peer.token)

    async def test_expired_ticket_needs_protocol_refusal_not_a_dead_listener(self):
        with patch.object(probe.sparse.Peer, "connect", new_callable=AsyncMock) as connect:
            connect.side_effect = ConnectionRefusedError("All player slots are occupied")
            await probe.expired("unused", b"a"*64)
            connect.side_effect = ConnectionRefusedError("listener gone")
            with self.assertRaises(ConnectionRefusedError):
                await probe.expired("unused", b"a"*64)
            connect.side_effect = None
            with self.assertRaisesRegex(ValueError, "was accepted"):
                await probe.expired("unused", b"a"*64)
