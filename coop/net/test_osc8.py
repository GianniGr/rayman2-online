"""OSC8 health, award and recovery fixtures independent of the native writer."""
import hashlib
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from net import checkpoints as cp, generated_lums as gl, health_transfer
from net.progress import Progress
from net.test_generated_lums import fixture, tag
from qa import checkpoint_live as qa, forest_lum, switch_reload


LEVEL = "Learn_30"
FIXED = ((34, 9, 21), 1)
DROPS = ((tag(1), 5), (tag(12), 1))
ROWS = (FIXED,) + DROPS
KEYS = {1, 2, 3, 4, 5, 7, 12, 842, 843}
EPOCH = 0xfedcba9876543210


def u32(n):
    return struct.pack("<I", n)


def seal(body):
    return body + u32(cp.checksum(body))


def pair(tick=90, level=LEVEL):
    return f"CP2 {level} {tick}".encode() + b" 1 2 3" * 4 + b"\n"


def block(fixed=(12, 30, 110, 17), epoch=EPOCH):
    return (struct.pack("<4sBBBBQ4B", b"OHP1", 9, 8, 0, 0, epoch, *fixed)
            + struct.pack("<I4B", 3, *fixed) + bytes(16)
            + struct.pack("<I4B", 73, 21, 40, 110, 18) + bytes(4))


def scalar(value, flags=0x1084, memory=1):
    return struct.pack("<HBB8s", flags, memory, 0, bytes([value]))


def snapshot(rows=ROWS, keys=KEYS, *, level=LEVEL, tick=90, yellow=None, remaining=43,
             health=None, scalars=None, cells=45, fields=7, local=b"", cages=0):
    # One unrelated registration of the same type, and one local binding.
    if scalars is None:
        scalars = [scalar(n) for n in (30, 7, 12, 110)]
    scalars = [scalar(91, 0x1204, 0)] + scalars
    weights = bytes(w for _, w in rows)
    if yellow is None:
        yellow = sum(weights)
    raw = struct.pack("<4s32sIIIiI", b"OSC8", level.encode(), tick, len(rows)-cages,
                      cages, yellow, len(rows))
    raw += b"".join(struct.pack("<III", *item) for item, _ in rows)
    raw += u32(len(scalars)) + b"".join(scalars)
    raw += u32(1) + struct.pack("<IIIHH", 23, 1, 3, 2, 5)
    raw += u32(1) + struct.pack("<IIIHHII", 20, 1, 2, 3, 1, 1, 0)
    scripts = []
    for index, kind in [(6, 5), (20, 0), (45, 2), (46, 2), (49, 0), (50, 0), (67, 5)][:fields]:
        scripts.append(struct.pack("<IIIHHIHBB4s", 3, 2, 4, index, 4 if kind == 5 else 1,
                                   kind, 0x5084, 1, 0, bytes(4)))
    words = [0]*45
    for key in keys:
        words[(key-1)//32] |= 1 << ((key-1)%32)
    for i, word in enumerate(words[:cells], 1):
        scripts.append(struct.pack("<IIIHHIHBB4s", 3, 2, 4, 42, 4, 21, 0x5084, 1, i, u32(word)))
    if local:
        scripts.append(local)
    raw += u32(len(scripts)) + b"".join(scripts)
    raw += weights + (bytes((3, 43, remaining+yellow, remaining)) if yellow > 0 else bytes(4))
    return seal(raw + (block() if health is None else health))


def valid(raw):
    return cp.validate(pair(), raw, LEVEL, 90)


class Wire(unittest.TestCase):
    def test_exact_legacy_body_and_byte_offsets(self):
        raw = snapshot()
        old = seal(b"OSC7" + raw[4:-60])
        self.assertTrue(valid(old))
        self.assertTrue(valid(raw))
        self.assertTrue(cp.validate(b"CP1 Learn_30 90 1 2 3 4 5 6\n", raw, LEVEL, 90))
        self.assertFalse(cp.validate(pair(), raw, LEVEL, 89))
        self.assertFalse(cp.validate(pair(89), raw, LEVEL, 90))
        self.assertFalse(cp.validate(pair(), raw, "Learn_31", 90))
        self.assertEqual(raw[-67:-60], bytes((1, 5, 1, 3, 43, 50, 43)))
        self.assertEqual(health_transfer.decode(raw[-60:-4]).epoch, EPOCH)
        self.assertEqual(qa.world_fields(raw), qa.world_fields(old))
        self.assertEqual(cp._world_scripts(raw), cp._world_scripts(old))
        self.assertEqual(cp.registered_awards(raw, gl.WORLD_KEYS), KEYS)
        self.assertEqual(cp.local_awards(LEVEL, raw), {842, 843})
        self.assertEqual(cp.weighted_items(raw), set(ROWS))
        self.assertEqual(cp.ledger_awards(raw), cp.ledger_awards(old))
        self.assertFalse(cp.valid_entry(raw, LEVEL))
        self.assertIsNone(cp.ledger_items(raw, LEVEL))

    def test_integrity_order_and_rechecksummed_health(self):
        raw = snapshot()
        for bad in (raw[:-1], raw+b"\0", seal(raw[:-60]), seal(raw[:-61]+raw[-60:-4]),
                    seal(raw[:-60]+block()*2), seal(raw[:-60]+block()+b"\0"),
                    seal(b"OSC7"+raw[4:-4]), seal(raw[:-67]+block()+raw[-67:-60]),
                    raw[:-60]+block(epoch=42)+raw[-4:]):
            self.assertFalse(valid(bad))
        for index, value in ((0, 0), (4, 25), (5, 10), (6, 1), (7, 1), (16, 0), (17, 1),
                             (18, 109), (19, 31), (20, 0), (24, 13), (28, 1), (44, 3),
                             (48, 41), (52, 1), (55, 1)):
            with self.subTest(offset=index):
                bad = bytearray(block())
                bad[index] = value
                self.assertFalse(valid(snapshot(health=bad)))
        self.assertFalse(valid(snapshot(health=block(epoch=0))))

    def test_distinct_scalars_no_fixed_ordinals_or_restart_scalar(self):
        hp = block((30, 30, 110, 0))
        self.assertFalse(valid(snapshot(health=hp)))
        self.assertTrue(valid(snapshot(health=hp, scalars=[scalar(v) for v in (30, 110, 30)])))
        for hp in ((11, 30, 110, 17), (12, 40, 110, 0)):
            self.assertFalse(valid(snapshot(health=block(hp))))
        for extra in ([], [scalar(12, memory=0)], [scalar(12, flags=0x1204)]):
            self.assertFalse(valid(snapshot(scalars=[scalar(110), scalar(30)]+extra)))
        self.assertTrue(valid(snapshot(health=block((12, 30, 110, 0)))))
        self.assertFalse(valid(snapshot(fields=6)))
        self.assertFalse(valid(snapshot(cells=0, rows=(), keys=())))
        self.assertFalse(valid(snapshot(cells=44)))

    def test_no_yellow_still_requires_full_zero_trailer(self):
        for yellow in (-1, 0):
            for rows in ((), (((24, 17, 22), 0),)):
                raw = snapshot(rows, {843}, yellow=yellow, cages=len(rows))
                self.assertTrue(valid(raw))
                self.assertFalse(cp.weighted_items(raw))
                self.assertEqual(qa.award_marker(raw), bytes(4))
                for i in range(-64-len(rows), -60):
                    self.assertFalse(valid(seal(raw[:i]+b"\1"+raw[i+1:-4])))
                self.assertFalse(valid(seal(raw[:-64]+raw[-60:-4])))
                self.assertFalse(valid(seal(b"OSC7"+raw[4:-60])))
            self.assertFalse(valid(snapshot(((tag(1), 0),), yellow=yellow)))
        self.assertFalse(valid(snapshot((((24, 17, 22), 0),), (), cages=1)))
        self.assertFalse(valid(snapshot((), (), yellow=-2)))

    def test_weight_ownership_and_marker_rejection(self):
        for key in KEYS:
            with self.subTest(missing=key):
                self.assertFalse(valid(snapshot(keys=KEYS-{key})))
        for bad in (snapshot(remaining=42), snapshot(rows=ROWS[::-1]),
                    snapshot(rows=(FIXED, (tag(1), 1), (tag(12), 5))),
                    snapshot(rows=(((34, 9, 22), 1),) + DROPS), snapshot(yellow=5),
                    snapshot(rows=(((24, 17, 22), 1),) + DROPS)):
            self.assertFalse(valid(bad))
        raw = snapshot()
        for i in range(-67, -60):
            self.assertFalse(valid(seal(raw[:i]+b"\0"+raw[i+1:-4])))

    def test_qa_parsers_and_rejected_generation(self):
        basic = snapshot((FIXED,), {7}, remaining=49)
        self.assertTrue(valid(basic))
        forest_lum.award(basic, b"OSC8")
        local = struct.pack("<IIIHHIHBB4s", 28, 20, 22, 6, 1, 0, 0, 0, 0, b"\1")
        level, tick = switch_reload.LEVEL, switch_reload.SAVE_AT
        switch = snapshot((), (), level=level, tick=tick, local=local)
        self.assertEqual(switch_reload.switch_record(pair(tick, level), switch), (28, 20, 22, 6))
        with tempfile.TemporaryDirectory() as work, patch.object(qa, "LEVEL", LEVEL):
            root = Path(work)
            slot = Progress(root/"visit.osc")
            qa.publish_rejected(root, slot, pair().decode().strip(), snapshot())
            raw = slot.candidate(LEVEL, 91)[2]
            self.assertEqual(cp.weighted_items(raw), set(ROWS))
            self.assertEqual(raw[-60:-4], block())


class Provenance(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.slot = Progress(self.root/"visit.osc")
        self.cp = cp.Checkpoints(self.root, LEVEL)

    def save(self, tick, raw):
        self.cp.capture.write_bytes(pair(tick))
        self.cp.state.write_bytes(raw)
        return self.slot.save(self.root, LEVEL)

    def test_full_pair_rejection_and_previous_never_mix_health(self):
        first = snapshot(health=block(epoch=11))
        second = snapshot(tick=100, health=block(epoch=22))
        self.assertEqual(self.save(90, first), 90)
        self.assertEqual(self.save(100, second), 100)
        fresh = cp.Checkpoints(self.root/"cold", LEVEL)
        slot = Progress(self.slot.path)
        self.assertEqual(fresh.request_resume(slot), 100)
        self.assertEqual(fresh.state.read_bytes(), second)
        self.assertEqual(fresh.previous_state.read_bytes(), first)
        digest = hashlib.sha256(pair(100)+second).digest()
        self.assertEqual(fresh.pending, digest)
        fresh.result.write_bytes(b"PREVIOUS\n")
        self.assertTrue(fresh.finish())
        self.assertEqual(slot.rejected, {digest})
        self.assertEqual(slot.candidate(LEVEL, 100)[2], first)
        self.assertEqual(Progress(slot.path).candidate(LEVEL, 100)[2], second)

    def test_health_only_change_cannot_borrow_digest_or_tick(self):
        self.assertEqual(self.save(90, snapshot()), 90)
        changed = snapshot(health=block(epoch=123))
        self.assertIsNone(self.save(90, changed))
        body = pair()+changed
        self.slot.backup.write_bytes(self.slot.path.read_bytes()[:32]+body)
        self.assertEqual(self.slot.choice(LEVEL, 90)[0], "primary")
        self.slot.backup.write_bytes(hashlib.sha256(body).digest()+body)
        with self.assertRaisesRegex(ValueError, "Conflicting"):
            self.slot.choice(LEVEL, 90)

    def test_new_generation_may_spend_charge_but_not_erase_a_weight(self):
        first = snapshot(keys=KEYS | {962, 963})
        self.assertEqual(self.save(90, first), 90)
        self.assertIsNone(self.save(91, snapshot(DROPS, tick=91)))
        spent = snapshot(tick=92, health=block((12, 30, 110, 3)))
        self.assertEqual(self.save(92, spent), 92)
        self.assertEqual(self.slot.candidate(LEVEL, 91)[2], first)
        self.assertEqual(self.slot.candidate(LEVEL, 92)[2], spent)
        self.assertFalse(cp.registered_awards(spent, {962, 963}))

    def test_revisit_earned_reserve_and_wipe(self):
        ledger = fixture(b"OSL2", ROWS, remaining=43)
        self.assertTrue(cp.ledger_items(ledger, LEVEL))
        self.assertIsNone(cp.ledger_items(seal(ledger[:-4]+block()), LEVEL))
        self.slot.revisit = ledger
        lost = snapshot(DROPS)
        self.assertTrue(valid(lost))
        self.assertIsNone(self.save(90, lost))
        raw = snapshot()
        self.assertEqual(self.save(90, raw), 90)
        self.slot.path.write_bytes(b"torn")
        source, record = self.slot.choice(LEVEL, 90)
        self.assertEqual((source, record[2]), ("earned", raw))
        self.cp.outgoing.write_bytes(b"discard")
        self.cp.departure.write_bytes(ledger)
        self.assertIsNone(self.save(100, snapshot(DROPS, tick=100)))
        self.assertTrue(self.cp.prepare(101, fallback=self.slot))
        self.assertEqual(self.cp.state.read_bytes(), raw)
        self.assertFalse(self.cp.outgoing.exists())
        self.assertFalse(self.cp.departure.exists())

    def test_departure_requires_matching_ledger_and_world(self):
        story = self.root/"campaign.json"
        story.write_bytes(b"{}")
        manager = cp.Checkpoints(self.root, LEVEL, campaign_path=story, campaign_id="a"*32)
        raw = snapshot()
        manager.capture.write_bytes(pair())
        manager.state.write_bytes(raw)
        target = "Learn_31"
        manager.outgoing.write_bytes(fixture(b"OSP2", keys=KEYS, level=target))
        manager.departure.write_bytes(fixture(b"OSL2", DROPS, remaining=43))
        with self.assertRaisesRegex(ValueError, "checkpoint yellow awards"):
            manager.change_map(target, 90)
        self.assertEqual(manager.state.read_bytes(), raw)
        ledger = fixture(b"OSL2", ROWS, remaining=43)
        manager.departure.write_bytes(ledger)
        manager.change_map(target, 90)
        manager.commit_departure()
        self.assertEqual(cp.read_ledger(story, manager.identity, LEVEL), ledger)
