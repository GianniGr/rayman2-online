"""Offline fixtures only: no engine, sockets, save writes or evidence directories."""
import asyncio
import io
import json
from pathlib import Path
import unittest
from unittest.mock import AsyncMock, Mock, patch

from campaign.compile_events import parse_trace
from qa import sparse_hub as probe
from qa.hub_destination import ONWARD, REPLAY


EXIT = 1753
OWNERS = [11, 22, 33, 44]


def fixture(driver, door, *, stale=False, missing_ack=False, locked=False, skip_neutral=()):
    """One shared stream with a two-tick mailbox delay and a sparse native roster."""
    plan = list(probe.schedule(driver, door))
    sparse = [0]*(driver-1)+OWNERS[driver-1:]
    mask = sum(1 << i for i, owner in enumerate(sparse) if owner)
    leave = dict(seats=list(range(1, driver)), requested=300, observed=360, elapsed=1.1,
                 presence=[mask, *sparse])
    cells = [0]*45
    cells[26], cells[35], cells[43] = 384, 4096, 16252928
    if not locked:
        cells[(door.unlock-1)//32] |= 1 << ((door.unlock-1) % 32)
    rows, inputs, lines = [], [], []
    for t in range(1, EXIT+61):
        active, owners = (15, OWNERS) if t <= 300 else (mask, sparse)
        keys, samples = [0]*4, [0]*8
        acks = {str(i+1): 0 for i, owner in enumerate(owners) if owner}
        for start, duration, seat, key in plan:
            if start <= t-2 < start+duration:
                inputs.append(json.dumps([seat, t, t-2, key]))
                keys[seat-1] = key
                samples[2*seat-2:2*seat] = [99 if stale else owners[seat-1], t]
                acks[str(seat)] = 0 if missing_ack else t
        if 362 <= t < EXIT and not any(keys) and t not in skip_neutral and t % 3 == 0:
            inputs.append(json.dumps([driver, t, t-2, 0]))
            samples[2*driver-2:2*driver] = [owners[driver-1], t]
            acks[str(driver)] = t
        fraction = min(1., max(0., (t-1285)/100))
        main = [a+(b-a)*fraction for a, b in zip(ONWARD.position, door.position)]
        xyz = " ".join(map(str, main))
        target = ",".join(map(str, door.position))
        # The guest position is deliberately unrelated to the main matrix.
        parts = dict(STATE=f"{xyz} 1 1 2 3", LIFE="0", SCENE="0", EGATE="0",
                     EXTRA=f"{active & 12} 0 0 0 0 0 0 0 0 0 0", KEYS=" ".join(map(str, keys)),
                     CREDIT="0 0 -1" if t <= EXIT else "5 0 5",
                     WORLD=f"0 0 2 0 84,murfy,SDZ_MurfyMM,110,3,3,0,0,0 "
                           f"{door.marker},pastille,YAM_Pastille,110,0,0,{target}")
        if t != EXIT:
            parts.update(FLAGS="0 0 4 2 0 0 0" if t < 187 else "2 0 0 2 0 0 0",
                         CELLS=" ".join(map(str, cells)))
        digest = probe.fingerprint({k: v.split() for k, v in parts.items()})
        level, first = ("mapmonde", 1) if t <= EXIT else (door.level, EXIT+1)
        rows.append([t, level, first, active, owners, active, acks, digest])
        parts.update(OWNERS=" ".join(map(str, owners)), SAMPLES=" ".join(map(str, samples)), LIFE="0 0")
        world = parts.pop("WORLD")
        lines.extend(f"{k} {t} {v}\n" for k, v in parts.items())
        lines.append(f"WORLD {t} {world}\n")
    files = {"inputs.jsonl": "\n".join(inputs), "leave.json": json.dumps(leave)}
    with patch.object(Path, "read_text", lambda path: files[path.name]):
        return probe.wire(Path("capture"), rows, io.BytesIO("".join(lines).encode()), EXIT, driver, door, 187)


def timeline(door):
    # Native AI clock is deliberately different from the continuous wire clock.
    clock = {t: t+7 for t in range(1, EXIT+1)}
    edges = [(439, "84 28 33 0 3 4"), (872, "84 28 33 0 4 5")]
    if door == REPLAY:
        edges += [(1286, "35 9 14 0 2 3"), (1286, "34 12 13 0 2 3"),
                  (1380, "34 12 13 0 3 2"), (1386, "35 9 14 0 3 2")]
    edges += [(1662, "34 12 13 0 2 4"), (1665, f"{door.marker} 11 12 0 2 3"),
              (1727, "34 12 13 0 4 5")]
    trace = ["VISIT 1 Mapmonde"]+[f"EDGE {clock[t]} Mapmonde {key}" for t, key in edges]
    trace.append(f"BOUNDARY {EXIT} EXIT {door.level} 0")
    visit, = parse_trace(("\n".join(trace)+"\n").encode())
    events = ["Mapmonde 447 84 1 eFunc_TextAffiche -1"]
    events += [f"Mapmonde {clock[t]} 84 3 eCond_JustPressedBut 1" for t in (522, 592, 662, 732, 802, 872)]
    events += [f"Mapmonde {clock[1662]} 34 4 eCond_JustPressedBut 1",
               f"Mapmonde {clock[EXIT]} {door.marker} 1 eProc_ChangeMap -1"]
    return visit, events, clock


class SparseHub(unittest.TestCase):
    def test_claimed_departures_and_both_destinations(self):
        for driver, mask in ((2, 14), (3, 12), (4, 8)):
            for door in (REPLAY, ONWARD):
                with self.subTest(driver=driver, destination=door.level):
                    owners, positions, presses = fixture(driver, door)
                    self.assertEqual(sum(1 << i for i, v in enumerate(owners) if v), mask)
                    proof = probe.native(*timeline(door), positions, presses, door)
                    self.assertEqual(proof["jump"], 1662)
                    self.assertEqual(proof["confirmations"], [522, 592, 662, 732, 802, 872])
                    self.assertEqual(proof["up"], 1282 if door == REPLAY else None)

    def test_wrong_lease_ack_or_unlock(self):
        for change, error in ((dict(stale=True), "Unacknowledged"), (dict(missing_ack=True), "Unacknowledged"),
                              (dict(locked=True), "unlock")):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, error):
                fixture(3, REPLAY, **change)

    def test_idle_without_fresh_timed_samples_cannot_arm_or_rearm(self):
        # P4 is the sole guest here, so its first action is at 520 (no decoy).
        for missing in (range(360, 518), range(532, 592), range(1372, 1662)):
            with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, "neutral arming"):
                fixture(4, REPLAY, skip_neutral=missing)

    def test_reserved_is_not_voluntary_even_without_an_actor(self):
        for elapsed, owner in ((1.2, 11), (8.5, 0)):
            leave = dict(seats=[1], requested=300, observed=360, elapsed=elapsed, presence=[14, owner, 22, 33, 44])
            with patch.object(Path, "read_text", return_value=json.dumps(leave)), self.assertRaises(ValueError):
                probe.vacancy(Path("capture"), 2, [0, 22, 33, 44])

    def test_roster_rejects_replacement_reactivation_and_wrong_election(self):
        ids = [0, 0, 33, 44]
        for active, owners in ((12, [0, 0, 55, 44]), (13, [11, 0, 33, 44]), (14, [0, 22, 33, 44]), (8, ids)):
            with self.subTest(active=active), self.assertRaises(ValueError):
                probe.roster(1662, ids, active, 12, owners, OWNERS, 3)

    def test_unauthorized_space_jump_or_wrong_native_caller(self):
        _, positions, presses = fixture(2, REPLAY)
        visit, events, clock = timeline(REPLAY)
        for altered in ([events[0], "Mapmonde 459 84 3 eCond_JustPressedBut 1", *events[1:]],
                        events[:4]+events[5:], events[:-2]+events[-1:],
                        events[:-2]+["Mapmonde 1159 34 4 eCond_JustPressedBut 1", events[-1]],
                        events[:-1]+[events[-1].replace(" 13 ", " 14 ")], events+events[-1:]):
            with self.assertRaises(ValueError):
                probe.native(visit, altered, clock, positions, presses, REPLAY)

    def test_clone_motion_teleport_or_late_coast_cannot_prove_control(self):
        _, positions, presses = fixture(3, REPLAY)
        visit, events, clock = timeline(REPLAY)
        for wrong in ({**positions, 1000: REPLAY.position},
                      {t: ONWARD.position if t < 1380 else REPLAY.position for t in positions},
                      {t: ONWARD.position for t in positions}):
            with self.assertRaises(ValueError):
                probe.native(visit, events, clock, wrong, presses, REPLAY)
        for uid in (34, 35, 84, 13):
            incomplete = dict(visit, rows=[row for row in visit["rows"] if row[2][1] != uid])
            with self.assertRaises(ValueError):
                probe.native(incomplete, events, clock, positions, presses, REPLAY)

    def test_guard_requires_same_owner_marker_and_return(self):
        guard = """GUARD 1760 mode=9 active=8 combat=8 dead=0 deaths=0 live=0 allow=1 lock=0 autosave=1 literal=-
ACTOR seat=0 owner=0 bound=1 main=0 caller=1 id=13 family=11:pastille model=12:YAM_Pastille hp=0/0 flags=110 matrix=1 terminal=0
""" + "".join(f"ACTOR seat={s} owner=0 bound=0 main=0 caller=0 id=0 family=-1:- model=-1:- hp=0/0 flags=0 matrix=0 terminal=0\n"
              for s in (1, 2, 3)) + """ACTOR seat=4 owner=44 bound=1 main=0 caller=0 id=65537 family=9:Lums model=14:YAM_Lums hp=0/0 flags=126 matrix=1 terminal=0
RETURN 1760 mode=6 changing=1"""
        probe.check_guard(guard.splitlines(), 1760, [0, 0, 0, 44], REPLAY)
        for old, new in (("changing=1", "changing=0"), ("id=13", "id=14"), ("owner=44", "owner=45"),
                         ("allow=1", "allow=0"), ("combat=8", "combat=0"), ("id=65537", "id=35")):
            with self.subTest(field=old), self.assertRaises(ValueError):
                probe.check_guard(guard.replace(old, new).splitlines(), 1760, [0, 0, 0, 44], REPLAY)


class ReceiptParsing(unittest.IsolatedAsyncioTestCase):
    async def test_recipient_sample_and_roster_do_not_split_snapshot(self):
        reader = asyncio.StreamReader()
        reader.feed_data(b"TIMED 1\nROSTER 8\nGENERATIONS 0 0 0 44\nLEVEL 1 Mapmonde 3 1 1\n"
                         b"ACTIVE 1662 8\nSAMPLE 1662 395\nKEYS 1662 0 0 0 16\n"
                         b"STATE 1662 1 2 3 1 1 2 3\nWORLD 1662 0 0 0 0\n")
        writer = Mock(drain=AsyncMock())
        peer = probe.Peer(reader, writer, 4)
        log = io.StringIO()
        with self.assertRaises(ValueError):
            await peer.submit(1, 32, log)
        await peer.negotiate()
        self.assertIn(b"TIMED\nSAMPLES\n", writer.write.call_args.args[0])
        tick, level, _, roster, ids, parts = await peer.snapshot()
        self.assertEqual((tick, level, roster, ids, peer.sample), (1662, "Mapmonde", 8, (0, 0, 0, 44), (1662, 395)))
        self.assertEqual(parts["KEYS"], ["0", "0", "0", "16"])
        for source in (0, 1663):
            with self.assertRaises(ValueError):
                await peer.submit(source, 0, log)
        await peer.submit(tick, 0, log)
        writer.write.assert_called_with(b"INPUTT 1 0 1662\n")
        self.assertEqual(json.loads(log.getvalue()), [4, 1, 1662, 0])

    async def test_no_timed_ack_no_driver(self):
        reader = asyncio.StreamReader()
        reader.feed_data(b"TIMED 0\n")
        peer = probe.Peer(reader, Mock(drain=AsyncMock()), 2)
        with self.assertRaisesRegex(ValueError, "TIMED negotiation"):
            await peer.negotiate()


if __name__ == "__main__":
    unittest.main()
