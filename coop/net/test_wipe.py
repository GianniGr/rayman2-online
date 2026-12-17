"""P82 offline vectors against the installed readers, with no reader substitutions."""
import hashlib
from pathlib import Path
import struct
import tempfile
import unittest

from . import checkpoints as cp, health_transfer as hp, wipe
from .campaign import Campaign
from .host import Route
from .progress import Progress
from .test_progress import world_snapshot

LEVEL = "Learn_10"
EPOCH = 0xfedcba9876543210
EMPTY = (0,) * 5
LIVE = hp.HealthBlock(9, 9, EPOCH, (27, 30, 110, 12),
                      ((13, 27, 30, 110, 12), EMPTY, EMPTY, (19, 26, 40, 110, 25)))
DEAD = ((13, 15, 30, 110, 15), EMPTY, EMPTY, (19, 7, 40, 110, 31))
ENV = dict(OSO_CAMPAIGN="1", OSO_RESTART="1", OSO_HEALTH_TRANSFER="1",
           OSO_HEALTH_EPOCH=str(EPOCH), OSO_EXPECT_MAP=LEVEL, OSO_TICK_BASE="120",
           OSO_ENTRY="1 2 3", OSO_WIPE_DELTA="inherited", oso_wipe_run="inherited")


def snapshot(tick, *, entry=False, block=LIVE, bits=6, keys=()):
    keys = set(keys) | {k for k, mask in ((962, 2), (963, 4)) if bits & mask}
    old = world_snapshot(LEVEL, tick, player=entry, keys=keys, cage_count=9)
    if entry:
        return b"", wipe.seal(b"OSP3" + old[4:-4] + hp.encode(block))
    row = f"CP2 {LEVEL} {tick} 1 2 3 4 5 6 7 8 9 10 11 12\r\n".encode()
    scalars = b"".join(cp.SCALAR.pack(0x1084, 1, 0, bytes([v]))
                       for v in (88, *reversed(block.fixed[:3])))
    state = wipe.seal(b"OSC8" + old[4:56] + struct.pack("<I", 4) + scalars +
                      old[60:-4] + bytes(4) + hp.encode(block))
    assert cp.validate(row, state, LEVEL, tick)
    return row, state


def evidence(run, pair, *, tick=350, mask=9, zero=1, start=6, steps=(2, 4), rows=DEAD, epoch=EPOCH):
    row, state = pair
    head = wipe.HEADER.pack(b"OWE1", run, epoch, LEVEL.encode(), cp.HEADER.unpack_from(state)[2],
                            tick, state[:4], hashlib.sha256(row + state).digest(),
                            mask, zero, start, len(steps), bytes(steps))
    return wipe.seal(head + b"".join(wipe.ROW.pack(*r) for r in rows))


def presence(rows):
    mask = sum(1 << i for i, row in enumerate(rows) if row[0])
    return (" ".join(map(str, (mask, *(r[0] for r in rows)))) + "\n").encode()


class Proof(unittest.TestCase):
    def test_loss_graph_all_masks_and_unrelated_bits(self):
        run = bytes(range(16))
        for start, chains in ((6, ((), (2,), (2, 4), (2, 4, 0), (0,))),
                              (2, ((), (4,), (0,))), (4, ((), (0,))), (0, ((),))):
            for mask in range(1, 16):
                rows = tuple((13+i, 27, 30, 110, 12) if mask & (1 << i) else EMPTY
                             for i in range(4))
                dead = tuple((r[0], 19-i, 30, 110, 10) if r[0] else EMPTY
                             for i, r in enumerate(rows))
                block = LIVE._replace(presence=mask, continuation=mask, rows=rows)
                pair = snapshot(120, entry=True, block=block, bits=start)
                base = wipe.Safe(b"OSP3", 120, hashlib.sha256(pair[1]).digest(),
                                 0xfffffff9 | start, block)
                for chain in chains:
                    raw = evidence(run, pair, rows=dead, mask=mask, zero=0, start=start, steps=chain)
                    word, plan = wipe.verify(raw, run, EPOCH, LEVEL, 350, base, presence(dead))
                    self.assertEqual(word, 0xfffffff9 | (chain[-1] if chain else start))
                    self.assertEqual(plan.rows, dead)
                    self.assertEqual(plan.fixed, dead[0][1:] if mask & 1 else LIVE.fixed)

    def test_resealed_bad_fields(self):
        run = bytes(range(16))
        pair = snapshot(200)
        safe = wipe.Safe(b"OSC8", 200, hashlib.sha256(b"".join(pair)).digest(), 6, LIVE)
        good = evidence(run, pair)
        broken = [good[:-1], good+b"x", good[:-1]+bytes([good[-1]^1])]
        for offset, value in ((0, 0), (5, 0), (20, 0), (28, 0), (44, 0), (48, 0),
                              (52, 0), (56, good[56]^1), (88, 0), (88, 1), (89, 3),
                              (90, 2), (91, 4), (92, 4), (93, 6), (93, 2), (94, 1), (95, 1),
                              (96, 14), (100, 0), (101, 31), (102, 109), (103, 14),
                              (104, 7), (120, 13), (124, 41), (127, 41)):
            broken.append(wipe.seal(good[:offset]+bytes([value])+good[offset+1:-4]))
        for index, raw in enumerate(broken):
            with self.subTest(index=index), self.assertRaises(ValueError):
                wipe.verify(raw, run, EPOCH, LEVEL, 350, safe, presence(DEAD))
        for block in (LIVE._replace(epoch=1), LIVE._replace(continuation=1)):
            with self.assertRaises(ValueError):
                wipe.verify(good, run, EPOCH, LEVEL, 350, safe._replace(health=block), presence(DEAD))


class Session(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.work = self.root / "scratch"
        self.work.mkdir()
        self.profile = self.root / "campaign.json"
        self.entry = snapshot(120, entry=True)
        campaign = Campaign(self.profile, ("Jail_20", LEVEL), "Jail_20")
        campaign.advance(LEVEL, entry=(1, 2, 3), prepare=Progress.prepare_transfer(self.entry[1]))
        self.route = Route(campaign)
        self.route.stage(121, LEVEL, campaign.entry)
        self.route.confirmed = self.route.registered_world = True
        self.route.last_world = self.route.last_state = 350
        self.slot = Progress.for_campaign(self.profile, campaign.revision)
        self.checks = cp.Checkpoints(self.work, LEVEL, campaign_path=self.profile,
                                     campaign_id=campaign.campaign_id)
        self.slot.stage_entry(self.work, LEVEL)
        self.sup = wipe.Supervisor(self.checks, self.route, ENV)
        self.sup.proof.write_bytes(b"stale")
        child = self.sup.start(ENV)
        self.assertNotIn("OSO_WIPE_DELTA", child)
        self.assertNotIn("oso_wipe_run", child)
        self.assertFalse(self.sup.proof.exists())
        self.run = bytes.fromhex(child["OSO_WIPE_RUN"])
        (self.work/"presence.txt").write_bytes(presence(DEAD))
        self.sup.marker.write_bytes(b"350\r\n")
        self.sup.proof.write_bytes(evidence(self.run, self.entry))

    def capture(self, pair):
        self.checks.capture.write_bytes(pair[0])
        self.checks.state.write_bytes(pair[1])
        self.sup.proof.write_bytes(evidence(self.run, pair))

    def restart(self):
        return self.sup.restart(ENV, self.route, self.slot)

    def durable(self):
        return {p.name: p.read_bytes() for p in self.root.iterdir() if p.is_file()}

    def submap(self, proof_level):
        row, state = snapshot(200)
        name = LEVEL.encode()
        # A same-map link changes only the native spelling at publication.
        pair = (row.replace(name, name.lower()),
                wipe.seal(state[:4]+name.lower()+state[4+len(name):-4]))
        self.capture(pair)
        self.assertEqual(self.slot.save(self.work, LEVEL), 200)
        raw = self.sup.proof.read_bytes()
        self.sup.proof.write_bytes(wipe.seal(raw[:28]+proof_level.ljust(16,b"\0")+raw[44:-4]))
        return pair

    def test_submap_case_keeps_exact_pair_and_ticket(self):
        pair = self.submap(LEVEL.lower().encode())
        before = self.durable()
        raw = bytes.fromhex(self.restart()["OSO_WIPE_DELTA"])
        self.assertEqual(raw[28:44], pair[1][4:20])
        self.assertEqual(raw[56:88], hashlib.sha256(b"".join(pair)).digest())
        self.assertEqual((self.checks.restore.read_bytes(), self.checks.state.read_bytes()), pair)
        self.assertEqual(self.durable(), before)

    def test_submap_ticket_must_use_exact_saved_spelling(self):
        self.submap(LEVEL.encode())
        with self.assertRaisesRegex(ValueError, "wrong launch"):
            self.restart()

    def test_submap_does_not_authorize_another_map(self):
        self.submap(b"learn_30")
        with self.assertRaisesRegex(ValueError, "wrong launch"):
            self.restart()

    def test_entry_only_and_second_wipe(self):
        before = self.durable()
        for name in ("transition.txt", "transition-entry.txt", "checkpoint-state.exit",
                     "collectibles.exit", "campaign-complete.txt"):
            (self.work/name).write_bytes(b"uncommitted")
        child = self.restart()
        raw = bytes.fromhex(child["OSO_WIPE_DELTA"])
        self.assertEqual((raw[:4], raw[4:20].hex()), (b"OWD1", child["OSO_WIPE_RUN"]))
        self.assertEqual(struct.unpack_from("<II", raw, 44), (120, 350))
        self.assertEqual(child["OSO_TICK_BASE"], "350")
        self.assertEqual(ENV["OSO_WIPE_DELTA"], "inherited")
        self.assertEqual({p.name for p in self.work.iterdir()}, {"presence.txt", "checkpoint-state.entry"})
        self.assertEqual(self.checks.entry.read_bytes(), self.entry[1])
        self.assertFalse(self.sup.confirmed())
        self.sup.ack.write_bytes(raw)
        self.assertTrue(self.sup.confirmed())
        self.route.last_state = self.route.last_world = 500
        self.sup.marker.write_bytes(b"500\n")
        self.sup.proof.write_bytes(evidence(raw[4:20], self.entry, tick=500, steps=(2, 4, 0)))
        next_child = self.restart()
        self.assertNotEqual(child["OSO_WIPE_RUN"], next_child["OSO_WIPE_RUN"])
        self.assertEqual(self.durable(), before)
        self.sup.ack.write_bytes(raw)
        with self.assertRaises(ValueError):
            self.sup.confirmed()

    def test_full_keeps_earned_and_placement_untouched(self):
        for tick in (175, 200):
            pair = snapshot(tick, keys=(840,))
            self.capture(pair)
            self.assertEqual(self.slot.save(self.work, LEVEL), tick)
        self.assertTrue(self.slot.earned.exists())
        before = self.durable()
        child = self.restart()
        self.assertEqual(self.durable(), before)
        self.assertFalse(self.checks.previous.exists())
        self.assertEqual(self.checks.restore.read_bytes(), pair[0])
        self.assertEqual(self.checks.state.read_bytes(), pair[1])
        self.sup.ack.write_bytes(bytes.fromhex(child["OSO_WIPE_DELTA"]))
        self.checks.result.write_bytes(b"PREVIOUS\n")
        with self.assertRaises(ValueError):
            self.sup.confirmed()

    def test_backup_selected_as_primary_only_with_exact_proof(self):
        pair = snapshot(175)
        self.capture(pair)
        self.slot.save(self.work, LEVEL)
        self.capture(snapshot(200))
        self.slot.save(self.work, LEVEL)
        self.slot.path.write_bytes(b"torn")
        self.checks.state.unlink()
        self.sup.proof.write_bytes(evidence(self.run, pair))
        before = self.durable()
        child = self.restart()
        self.assertEqual(self.durable(), before)
        self.assertEqual(self.checks.state.read_bytes(), pair[1])
        self.sup.ack.write_bytes(bytes.fromhex(child["OSO_WIPE_DELTA"]))
        self.checks.result.write_bytes(b"OK\n")
        self.assertTrue(self.sup.confirmed())
        self.assertTrue(self.checks.finish())

    def test_no_retarget_to_other_placement_same_tick(self):
        pair = snapshot(220)
        self.capture(pair)
        self.checks.capture.write_bytes(pair[0].replace(b" 12\r", b" 13\r"))
        with self.assertRaisesRegex(ValueError, "generation"):
            self.restart()
        self.assertFalse(self.sup.proof.exists())
        self.assertIsNone(self.sup.pending)
        with self.assertRaises(ValueError):
            self.restart()

    def test_rejected_primary_cannot_authorize_backup(self):
        for t in (180, 190):
            self.capture(snapshot(t))
            self.slot.save(self.work, LEVEL)
        self.checks.rejected.add(self.slot.path.read_bytes()[:32])
        with self.assertRaisesRegex(ValueError, "generation"):
            self.restart()

    def test_disjoint_generations_are_not_combined(self):
        for path, key in ((self.slot.path, 840), (self.slot.backup, 841)):
            body = b"".join(snapshot(210+key-840, keys=(key,)))
            path.write_bytes(hashlib.sha256(body).digest()+body)
        before = self.durable()
        with self.assertRaisesRegex(ValueError, "Conflicting"):
            self.restart()
        self.assertEqual(self.durable(), before)

    def test_stale_visit(self):
        self.route.first += 1
        with self.assertRaises(ValueError):
            self.restart()

    def test_replayed_launch(self):
        self.sup.proof.write_bytes(evidence(bytes(16), self.entry))
        with self.assertRaises(ValueError):
            self.restart()

    def test_partial_final_frame(self):
        self.route.last_world -= 1
        with self.assertRaises(ValueError):
            self.restart()

    def test_replacement(self):
        (self.work/"presence.txt").write_bytes(b"9 13 0 0 20\n")
        with self.assertRaises(ValueError):
            self.restart()

    def test_missing_proof(self):
        self.sup.proof.unlink()
        with self.assertRaises(FileNotFoundError):
            self.restart()

    def test_wrong_ledger(self):
        self.checks.revisit.write_bytes(b"foreign")
        with self.assertRaises(ValueError):
            self.restart()

    def test_no_death_frame_as_checkpoint(self):
        self.capture(snapshot(350))
        with self.assertRaises(ValueError):
            self.restart()
