"""Offline OHP1 vectors and OSP3 campaign checks. No relay or engine."""
import hashlib
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from . import checkpoints as cp, health_transfer as hp, host
from .progress import Progress
from .test_progress import world_snapshot


# Same literal vector as checkpoint_state/test_health_transfer.c. P3 absent.
VECTOR = bytes.fromhex("""
    4f485031 0b09 0000 1032547698badcfe 1b1e6e0c
    50607080 1b1e6e0c
    04030201 01016e00
    00000000 00000000
    ffffffff 6e6e6e6e
    00000000
""")
EMPTY = (0, 0, 0, 0, 0)
BLOCK = hp.HealthBlock(11, 9, 0xfedcba9876543210, (27, 30, 110, 12),
                       ((0x80706050, 27, 30, 110, 12), (0x01020304, 1, 1, 110, 0),
                        EMPTY, (0xffffffff, 110, 110, 110, 110)))


def changed(data, offset, value):
    return data[:offset] + value + data[offset+len(value):]


class Codec(unittest.TestCase):
    def test_native_layout_and_all_mask_combinations(self):
        self.assertEqual(len(VECTOR), 56)
        self.assertEqual(hp.decode(VECTOR), BLOCK)
        self.assertEqual(hp.encode(BLOCK), VECTOR)
        for mask in range(16):
            rows = tuple((i + 1, *BLOCK.fixed) if mask & (1 << i) else EMPTY for i in range(4))
            for cont in range(16):
                block = hp.HealthBlock(mask, cont, 2**64 - 1, BLOCK.fixed, rows)
                if cont & ~mask:
                    with self.assertRaises(ValueError):
                        hp.encode(block)
                else:
                    self.assertEqual(hp.decode(hp.encode(block)), block)

    def test_invalid_layout_ownership_and_alias(self):
        for raw in (VECTOR[:-1], VECTOR + b"\0", VECTOR[1:]):
            with self.assertRaises(ValueError):
                hp.decode(raw)
        bad = [(0, b"OHP2"), (4, b"\x1b"), (4, b"\x0f"), (5, b"\x10"),
               (5, b"\x04"), (8, bytes(8)), (20, bytes(4)), (28, VECTOR[20:24]),
               (24, b"\x1a"), (27, b"\x1b")]
        for offset in (6, 7, *range(36, 44), *range(52, 56)):
            bad.append((offset, b"\x01"))
        for offset, value in bad:
            with self.subTest(offset=offset, value=value), self.assertRaises(ValueError):
                hp.decode(changed(VECTOR, offset, value))

    def test_adult_bounds_and_pack_widths(self):
        # Remove P1 so a bad fixed adult cannot fail solely on alias mismatch.
        block = BLOCK._replace(presence=10, continuation=8, rows=(EMPTY, *BLOCK.rows[1:]))
        raw = hp.encode(block)
        for offset in (16, 32, 48):
            for bad in ((0, 30, 110, 12), (1, 0, 110, 0), (31, 30, 110, 0),
                        (1, 111, 110, 0), (1, 30, 109, 0), (1, 30, 110, 31)):
                with self.subTest(offset=offset, bad=bad), self.assertRaises(ValueError):
                    hp.decode(changed(raw, offset, bytes(bad)))
        for bad in (block._replace(epoch=0), block._replace(epoch=2**64),
                    block._replace(rows=block.rows[:3]), block._replace(fixed=(1, 2, 110, -1)),
                    block._replace(rows=(*block.rows[:3], (2**32, 1, 1, 110, 0)))):
            with self.assertRaises(ValueError):
                hp.encode(bad)


def seal(body):
    return body + struct.pack("<I", cp.checksum(body))


def entry(block=VECTOR, keys=(), **kwargs):
    old = world_snapshot("Learn_10", 120, player=True, keys=keys, **kwargs)
    return seal(b"OSP3" + old[4:-4] + block)


@unittest.skipUnless(getattr(cp, "health_transfer", None) is hp, "requires P77 reader splices")
class Supervisor(unittest.TestCase):
    def test_world_and_reversible_charge(self):
        for charge in ((), (962,), (963,), (962, 963)):
            keys = {7, 840, 1095, *charge}
            old = world_snapshot("Learn_10", 120, player=True, keys=keys)
            raw = entry(keys=keys)
            self.assertTrue(cp.valid_entry(raw, "learn_10", 120))
            self.assertEqual(cp._world_scripts(raw), cp._world_scripts(old))
            self.assertEqual(cp.entry_awards(raw, "Learn_10", keys | {962, 963}), keys)
            self.assertTrue(cp.retains_progress("Learn_10", entry(keys={7, 840, 1095}), raw))
            for lost in (7, 840, 1095):
                self.assertFalse(cp.retains_progress("Learn_10", entry(keys=keys - {lost}), raw))

    def test_strict_envelope_and_complete_world(self):
        raw = entry()
        self.assertFalse(cp.valid_entry(raw, "Learn_30", 120))
        self.assertFalse(cp.valid_entry(raw, "Learn_10", 119))
        self.assertEqual(len(raw), 1580)
        self.assertEqual(raw[1520:1576], VECTOR)
        self.assertFalse(cp.valid_entry(changed(raw, 1520+8, b"\x02"), "Learn_10"))
        start = cp.HEADER.size + 8
        end = len(raw) - 60
        first = raw[start:start+cp.SCRIPT.size]
        body = raw[:-4]
        invalid = [body[:-1], body + b"\0", body[:-56], b"OSP2" + body[4:],
                   entry(legacy=True)[:-4], body[:-56] + changed(VECTOR, 52, b"\x01"),
                   changed(body, start + cp.SCRIPT.size, first),
                   changed(body, start + 12, b"\x07"),  # valid width, wrong registration
                   changed(body, start + 22, b"\0"),    # wrong World memory level
                   changed(body, end - 2*cp.SCRIPT.size, raw[end-cp.SCRIPT.size:end]),
                   body[:start-4] + struct.pack("<I", 53) + body[start:end] +
                   changed(first, 12, b"\x07") + VECTOR]
        for memory in (0, 1):
            invalid.append(body[:start-8] + struct.pack("<I", 1) +
                           cp.SCALAR.pack(0x1084, memory, 0, b"\x1b") + body[start-4:])
        for i, malformed in enumerate(invalid):
            with self.subTest(case=i):
                self.assertFalse(cp.valid_entry(seal(malformed), "Learn_10", 120))

    def test_legacy_and_full_checkpoint_boundaries(self):
        header = cp.HEADER.pack(b"OSP1", b"Learn_10", 120, 0, 0, 0, 0)
        old = seal(header + struct.pack("<I", 1) + cp.SCALAR.pack(0x1084, 0, 0, b"\x01"))
        for raw in (old, world_snapshot("Learn_10", 120, player=True, legacy=True),
                    world_snapshot("Learn_10", 120, player=True)):
            self.assertTrue(cp.valid_entry(raw, "Learn_10", 120, health_epoch=1))
            self.assertFalse(cp.valid_entry(seal(raw[:-4] + VECTOR), "Learn_10"))
        row = b"CP1 Learn_10 120 1 2 3 4 5 6\n"
        full = world_snapshot("Learn_10", 120)
        self.assertTrue(cp.validate(row, full, "Learn_10", 120))
        self.assertFalse(cp.validate(row, seal(full[:-4] + VECTOR), "Learn_10", 120))
        self.assertFalse(cp.validate(row, entry(), "Learn_10", 120))

    def test_reject_stale_exit_before_changing_scratch(self):
        with tempfile.TemporaryDirectory() as work:
            pair = cp.Checkpoints(work, "Jail_20")
            original = world_snapshot(pair.level, 1, player=True)
            pair.entry.write_bytes(original)
            for bad in (None, world_snapshot("Learn_10", 120, player=True), entry()):
                if bad:
                    pair.outgoing.write_bytes(bad)
                with self.assertRaises(ValueError):
                    pair.change_map("Learn_10", 120, health_epoch=1)
                self.assertEqual(pair.level, "Jail_20")
                self.assertEqual(pair.entry.read_bytes(), original)
                if bad:
                    self.assertEqual(pair.outgoing.read_bytes(), bad)
            self.assertEqual(pair.change_map("Learn_10", 120, require_world=True,
                                             health_epoch=BLOCK.epoch), entry())
            self.assertEqual(pair.entry.read_bytes(), entry())

    def test_cold_visit_keeps_exact_committed_health_and_reserve(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "party.json"
            maps = ["Jail_20", "Learn_10"]
            game = host.Campaign(path, maps, maps[0])
            raw = entry()
            game.advance(maps[1], prepare=Progress.prepare_transfer(raw))
            slot = Progress.for_campaign(path, game.revision)
            self.assertEqual(slot.entry_sha256, hashlib.sha256(raw).hexdigest())
            other = entry(hp.encode(BLOCK._replace(epoch=1)))
            slot.entry.write_bytes(other)  # independently valid, different visit bytes
            with patch.dict(os.environ, OSO_HEALTH_EPOCH="1"):
                self.assertEqual(slot.entry_data(maps[1]), raw)
                slot.stage_entry(work, maps[1])
                self.assertEqual((Path(work)/"checkpoint-state.entry").read_bytes(), raw)
            slot.entry_reserve.write_bytes(slot.entry_reserve.read_bytes()[:-1])
            with self.assertRaisesRegex(ValueError, "committed World transfer"):
                slot.entry_data(maps[1])

    def test_listener_epoch_overrides_parent_for_story_and_diagnostic(self):
        root = Path("scratch")
        with patch.dict(os.environ, OSO_HEALTH_EPOCH="77"), \
                patch.object(host.secrets, "randbelow", side_effect=[0, 2**64 - 2]) as rng:
            for argv, expected in (([], "1"), (["--story"], str(2**64 - 1))):
                env = host.engine_environment(host.parse_args(argv), root, root/"stop", 4)
                self.assertEqual(env["OSO_HEALTH_EPOCH"], expected)
                self.assertEqual(os.environ["OSO_HEALTH_EPOCH"], "77")
            self.assertEqual(rng.call_count, 2)
            rng.assert_called_with(2**64 - 1)

    def test_wipe_keeps_boundary_but_full_checkpoint_supersedes_entry(self):
        with tempfile.TemporaryDirectory() as work:
            pair = cp.Checkpoints(work, "Learn_10")
            raw = entry()
            pair.entry.write_bytes(raw)
            env = {"OSO_TICK_BASE": "900"}
            pair.prepare_health_entry(env, raw)
            self.assertEqual(env["OSO_HEALTH_ENTRY"], f"120:{raw[-4:][::-1].hex()}")
            self.assertEqual(env["OSO_TICK_BASE"], "900")
            pair.requested = True
            pair.prepare_health_entry(env, raw)
            self.assertNotIn("OSO_HEALTH_ENTRY", env)
            pair.requested = False
            pair.entry.write_bytes(entry(hp.encode(BLOCK._replace(epoch=7))))
            with self.assertRaisesRegex(ValueError, "Mismatched health entry"):
                pair.prepare_health_entry(env, raw)
            self.assertNotIn("OSO_HEALTH_ENTRY", env)
