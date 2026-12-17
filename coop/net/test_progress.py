"""Run python -B -m unittest net.test_progress."""
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch
from .progress import Progress
from . import checkpoints as cp


def publish(scratch, tick):
    row = f"CP1 Water_10 {tick} 1.5 2 3 4 5 6\n".encode()
    state = struct.pack("<4s32sIIIiI", b"OSC1", b"Water_10", tick, 1, 0, 1, 1)
    state += struct.pack("<III", 44, 2, 9)
    fnv = 2166136261
    for byte in state:
        fnv = ((fnv ^ byte) * 16777619) & 0xFFFFFFFF
    state += struct.pack("<I", fnv)
    (scratch / "checkpoint.txt").write_bytes(row)
    (scratch / "checkpoint-state.bin").write_bytes(state)
    return row, state


def world_padding():
    # Keep wire and binary fixtures consistent. Keys 864/896 are rescues,
    # and key 672 would put a partial Morb_10 bundle in the starting World.
    # Word 34's high bit is now the reviewed Vulca_20 receipt (1120).
    return [0 if i in (20, 26, 27, 34) else 0x80000000 for i in range(45)]


def world_snapshot(level, tick, *, earned=False, player=False, legacy=False, boolean=0,
                   cage=False, second=False, retired=(), cage_count=0, field_50=0, keys=()):
    """Synthetic registered tuple with padding outside the reviewed award cells."""
    header = cp.HEADER.pack(b"OSP2" if player else b"OSC5", level.encode(), tick,
                            0, len(retired), 0 if player else -1, len(retired))
    header += b"".join(cp.ENTRY.pack(*item) for item in retired)
    model = 0 if player else 2
    fields = []
    for index, kind in ((6, 5), (20, 0), (45, 2), (46, 2), (49, 0), (50, 0), (67, 5)):
        value = {20:boolean,46:cage_count,50:field_50}.get(index,0)
        fields.append(cp.SCRIPT.pack(3, model, model, index, 4 if kind == 5 else 1, kind,
                                     0x5084, 1, 0, bytes([value])))
    if not legacy:
        for i, bits in enumerate(world_padding()):
            if i == 34 and earned:
                bits |= 64
            for key in keys:
                if (key-1)//32 == i:
                    bits |= 1 << ((key-1) % 32)
            if i == 26:
                bits |= (128 if cage else 0) | (256 if second else 0)
            fields.append(cp.SCRIPT.pack(3, model, model, 42, 4, 21, 0x5084, 1,
                                         i+1, struct.pack("<I", bits)))
    body = header + bytes(4 if player else 12) + struct.pack("<I", len(fields)) + b"".join(fields)
    return body + struct.pack("<I", cp.checksum(body))


class TestProgress(unittest.TestCase):
    def test_map_reset_cages_share_high_word_without_losing_other_maps(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            pair = cp.Checkpoints(root, "Nave_15")
            slot = Progress(root/"visit.osc")
            pair.entry.write_bytes(world_snapshot(pair.level,9,player=True,keys=(886,)))
            for tick, keys, expected in ((10,(886,895),10), (11,(886,895,896),11),
                                         (12,(895,896),None), (13,(886,896),None)):
                pair.capture.write_bytes(f"CP1 {pair.level} {tick} 1 2 3 4 5 6\n".encode())
                pair.state.write_bytes(world_snapshot(pair.level,tick,keys=keys))
                self.assertEqual(slot.save(root,pair.level),expected)
            slot.path.unlink()
            slot.backup.unlink()
            saved = slot.candidate(pair.level,13)
            self.assertEqual(saved[0],11)
            self.assertEqual(cp.registered_awards(saved[2]),{886,895,896})
            self.assertEqual(cp.local_awards(pair.level,saved[2]),{895,896})

    def test_fixed_cage_profiles_require_correct_native_key_and_actor(self):
        for level, actors in cp.CAGE_PROFILES.items():
            row = f"CP1 {level} 9 1 2 3 4 5 6\n".encode()
            for item, key in actors.items():
                with self.subTest(level=level, key=key):
                    saved = world_snapshot(level, 9, keys=(key,), retired=(item,))
                    self.assertTrue(cp.validate(row, saved, level, 9))
                    self.assertEqual(cp.local_awards(level, saved), {key})
                    wrong = world_snapshot(level, 9, keys=(key+32,), retired=(item,))
                    self.assertFalse(cp.validate(row, wrong, level, 9))
                    bad = world_snapshot(level, 9, keys=(key,), retired=((item[0],item[1],0),))
                    self.assertFalse(cp.validate(row, bad, level, 9))
                    raw = cp.HEADER.pack(b"OSL1",level.encode(),10,0,1,-1,1) + cp.ENTRY.pack(*item)
                    ledger = raw + struct.pack("<I",cp.checksum(raw))
                    self.assertEqual(cp.ledger_items(ledger,level),{item})
                    self.assertEqual(cp.cage_receipts(level,ledger),{key})
                    with self.assertRaisesRegex(ValueError,str(key)):
                        cp.require_cage_flags(level,ledger,wrong)
                    cp.require_cage_flags(level,ledger,saved)

    def test_cross_cell_reserve_and_prior_map_cage_on_restart(self):
        from .campaign import Campaign
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            level = "Chase_10"
            profile = root / "story.json"
            game = Campaign(profile, (level, "Morb_10"), level)
            pair = cp.Checkpoints(root,level,campaign_path=profile,campaign_id=game.campaign_id)
            slot = Progress.for_campaign(profile,game.revision)
            # Key 857 is in cell 26. The earlier map's 913 is in cell 28.
            raw = cp.HEADER.pack(b"OSL1",b"Morb_10",5,0,1,-1,1)+cp.ENTRY.pack(78,26,38)
            pair.staged = ("Morb_10",raw+struct.pack("<I",cp.checksum(raw)))
            pair.commit_departure()
            for tick, keys, expected in ((10,(913,857),10),(12,(913,857,858),12),(14,(913,858),None)):
                pair.capture.write_bytes(f"CP1 {level} {tick} 1 2 3 4 5 6\n".encode())
                pair.state.write_bytes(world_snapshot(level,tick,keys=keys))
                self.assertEqual(slot.save(root,level),expected)
            slot.path.unlink()
            slot.backup.unlink()
            self.assertEqual(pair.request_resume(slot),12)
            self.assertEqual(cp.registered_awards(pair.state.read_bytes()),{857,858,913})
            slot.earned.unlink()
            with self.assertRaisesRegex(ValueError,"913"):
                pair.request_resume(slot)

    def test_pre_array_cage_restores_retirement_only(self):
        row = b"CP1 Morb_10 17 1 2 3 4 5 6\n"
        raw = cp.HEADER.pack(b"OSC1",b"Morb_10",17,0,1,-1,1)+cp.ENTRY.pack(78,26,38)
        saved = raw + struct.pack("<I",cp.checksum(raw))
        self.assertTrue(cp.validate(row,saved,"Morb_10",17))
        self.assertFalse(cp.cage_receipts("Morb_10",saved))
        self.assertIsNone(cp.registered_awards(saved))
        old = world_snapshot("Morb_10",17,legacy=True,retired=((78,26,38),))
        self.assertTrue(cp.validate(row,old,"Morb_10",17))
        self.assertFalse(cp.cage_receipts("Morb_10",old))
        self.assertIsNone(cp.registered_awards(old))
        # A partial array or the wrong seven scalars cannot use the legacy path.
        bad = bytearray(old[:-4])
        pos = cp.HEADER.size + cp.ENTRY.size + 12
        struct.pack_into("<I",bad,pos,8)
        bad += cp.SCRIPT.pack(3,2,2,42,4,21,0x5084,1,29,bytes(4))
        self.assertFalse(cp.validate(row,bad+struct.pack("<I",cp.checksum(bad)),"Morb_10",17))
        bad = bytearray(old[:-4])
        struct.pack_into("<H",bad,pos+4+12,7)
        self.assertFalse(cp.validate(row,bad+struct.pack("<I",cp.checksum(bad)),"Morb_10",17))
        modern = world_snapshot("Morb_10",17,retired=((78,26,38),))
        self.assertFalse(cp.validate(row,modern,"Morb_10",17))

    def test_learn_cage_retirement_requires_registered_ownership(self):
        row = b"CP1 Learn_10 1700 1 2 3 4 5 6\n"
        for item, bit, count, valid in (
                ((78,27,36),True,1,True), ((78,27,36),False,1,False),
                ((78,27,36),True,0,True), ((78,27,40),True,1,False),
                ((77,27,40),False,0,True)):
            with self.subTest(item=item, bit=bit, count=count):
                state = world_snapshot("Learn_10",1700,cage=bit,retired=(item,),cage_count=count)
                self.assertEqual(cp.validate(row,state,"Learn_10",1700),valid)
        # A confirmed grant precedes retirement and byte counters can wrap.
        early = world_snapshot("Learn_10",1700,cage=True)
        self.assertTrue(cp.validate(row,early,"Learn_10",1700))
        self.assertEqual(cp.registered_awards(early),{840})

    def test_two_distinct_cage_keys_survive_rotation_and_return(self):
        for first in (True,False):
            with self.subTest(first=first), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                pair = cp.Checkpoints(root,"Learn_10")
                slot = Progress(root/"one.osc")
                for tick,one,two,expected in ((10,first,not first,10),(20,True,True,20),
                                               (30,not first,first,None)):
                    pair.capture.write_bytes(f"CP1 Learn_10 {tick} 1 2 3 4 5 6\n".encode())
                    pair.state.write_bytes(world_snapshot(pair.level,tick,cage=one,second=two))
                    self.assertEqual(slot.save(root,pair.level),expected)
                slot.path.unlink()
                recovered = slot.candidate(pair.level,30)
                self.assertEqual(recovered[0],20)
                self.assertEqual(cp.registered_awards(recovered[2]),{840,841})
                missing = world_snapshot(pair.level,25,cage=True,retired=((64,27,36),))
                self.assertFalse(cp.validate(b"CP1 Learn_10 25 1 2 3 4 5 6\n",missing,pair.level,25))
                owned = world_snapshot(pair.level,25,second=True,retired=((64,27,36),))
                self.assertTrue(cp.validate(b"CP1 Learn_10 25 1 2 3 4 5 6\n",owned,pair.level,25))
                raw = cp.HEADER.pack(b"OSL1",b"Learn_10",40,0,2,-1,2)
                raw += cp.ENTRY.pack(64,27,36)+cp.ENTRY.pack(78,27,36)
                raw += struct.pack("<I",cp.checksum(raw))
                self.assertEqual(cp.cage_receipts(pair.level,raw),{840,841})
                with self.assertRaisesRegex(ValueError,"841"):
                    cp.require_cage_flags(pair.level,raw,missing)
                cp.require_cage_flags(pair.level,raw,recovered[2])

    def test_cage_reserve_precedes_old_checkpoint_and_survives_death(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            pair = cp.Checkpoints(folder,"Learn_10")
            slot = Progress(folder/"visit.osc")
            pair.entry.write_bytes(world_snapshot(pair.level,1500,earned=True,player=True))
            for tick, cage, expected in ((1700,False,1700),(1750,True,1750),(1760,False,None)):
                pair.capture.write_bytes(f"CP1 Learn_10 {tick} 1 2 3 4 5 6\n".encode())
                pair.state.write_bytes(world_snapshot(pair.level,tick,earned=True,cage=cage))
                self.assertEqual(slot.save(folder,pair.level),expected)
            slot.path.write_bytes(b"damaged")
            self.assertTrue(pair.prepare(1790,fallback=slot))
            self.assertEqual(cp.registered_awards(pair.state.read_bytes()), {840,1095})
            self.assertEqual(pair.restore.read_bytes().split()[2],b"1750")
            pair.result.write_bytes(b"OK\n")
            self.assertTrue(pair.finish())
            slot.entry.unlink()
            fresh = cp.Checkpoints(folder/"fresh",pair.level)
            self.assertEqual(fresh.request_resume(Progress(slot.path)),1750)
            self.assertEqual(cp.registered_awards(fresh.state.read_bytes()),{840,1095})
            fresh.outgoing.write_bytes(world_snapshot("Bast_22",1900,earned=True,player=True))
            with self.assertRaisesRegex(ValueError,"World transfer"):
                fresh.change_map("Bast_22",1900,fallback=slot)

    def test_ledger_requires_cage_flag_on_departure_revisit_and_restart(self):
        from .campaign import Campaign
        from functools import partial
        def ledger(item=(78,27,36), cages=1):
            raw = cp.HEADER.pack(b"OSL1",b"Learn_10",1800,1-cages,cages,-1,1)
            raw += cp.ENTRY.pack(*item)
            return raw + struct.pack("<I",cp.checksum(raw))
        self.assertIsNone(cp.ledger_items(ledger(cages=0),"Learn_10"))
        self.assertIsNone(cp.ledger_items(ledger((78,27,40)),"Learn_10"))
        self.assertEqual(cp.ledger_items(ledger(),"Learn_10"),{(78,27,36)})
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            profile = root/"story.json"
            levels = ("Learn_10","Bast_22")
            game = Campaign(profile,levels,levels[0])
            def open_visit(name):
                return cp.Checkpoints(root/name,game.level,campaign_path=profile,
                                      campaign_id=game.campaign_id)
            pair = open_visit("initial")
            pair.departure.parent.mkdir(exist_ok=True)
            pair.departure.write_bytes(ledger())
            pair.outgoing.write_bytes(world_snapshot(levels[1],1800,player=True,earned=True))
            with self.assertRaisesRegex(ValueError,"840"):
                pair.change_map(levels[1],1800)
            self.assertEqual(pair.level,levels[0])
            self.assertEqual(pair.departure.read_bytes(),ledger())
            pair.outgoing.write_bytes(world_snapshot(levels[1],1800,player=True,earned=True,cage=True))
            outgoing = pair.change_map(levels[1],1800)
            game.advance(levels[1],prepare=partial(Progress.prepare_entry,outgoing,checkpoints=pair))
            pair.commit_departure()
            # Simulate lost scratch transfer and try to return with only the grapple.
            pair.entry.unlink()
            pair.outgoing.write_bytes(world_snapshot(levels[0],2000,player=True,earned=True))
            with self.assertRaisesRegex(ValueError,"840"):
                pair.change_map(levels[0],2000)
            pair.outgoing.write_bytes(world_snapshot(levels[0],2000,player=True,earned=True,cage=True))
            outgoing = pair.change_map(levels[0],2000)
            game.advance(levels[0],prepare=partial(Progress.prepare_entry,outgoing,checkpoints=pair))
            slot = Progress.for_campaign(profile,game.revision)
            fresh = open_visit("return")
            self.assertIsNone(fresh.request_resume(slot))
            self.assertEqual(fresh.revisit.read_bytes(),ledger())
            self.assertEqual(cp.registered_awards(fresh.entry.read_bytes()), {840,1095})
            slot.entry.unlink()
            slot.entry_reserve.unlink()
            with self.assertRaisesRegex(ValueError,"840"):
                open_visit("damaged").request_resume(slot)

    def test_revisit_complete_checkpoint_must_retain_prior_credited_cage(self):
        import hashlib
        from .campaign import Campaign
        from .host import recovery_report
        level = "Learn_10"
        actor = (78, 27, 36)
        data = cp.HEADER.pack(b"OSL1", level.encode(), 90, 0, 1, -1, 1)
        data += cp.ENTRY.pack(*actor)
        ledger = data + struct.pack("<I", cp.checksum(data))
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            profile = root / "story.json"
            game = Campaign(profile, (level, "Bast_22"), level)
            pair = cp.Checkpoints(root, level, campaign_path=profile, campaign_id=game.campaign_id)
            pair.staged = (level, ledger)
            pair.commit_departure()
            game.advance("Bast_22")
            game.advance(level)
            pair = cp.Checkpoints(root, level, campaign_path=profile, campaign_id=game.campaign_id)
            slot = Progress.for_campaign(profile, game.revision)
            self.assertEqual(pair.revisit.read_bytes(), ledger)
            def capture(tick, *, retired=(), large=False):
                row = f"CP1 {level} {tick} 1 2 3 4 5 6".encode()
                if large:
                    row = row.replace(b"CP1", b"CP2") + b" 7 8 9 10 11 12"
                row += b"\n"
                state = world_snapshot(level, tick, cage=True, cage_count=1, retired=retired)
                self.assertTrue(cp.validate(row, state, level, tick))
                pair.capture.write_bytes(row)
                pair.state.write_bytes(state)
                return hashlib.sha256(row + state).digest() + row + state

            # Even a complete World tuple with 840 held cannot stand in for
            # this campaign's independently recorded actor retirement.
            stale = capture(122)
            self.assertIsNone(slot.save(root, level))
            self.assertFalse(pair.prepare(123))
            self.assertEqual(pair.revisit.read_bytes(), ledger)
            self.assertFalse(pair.restore.exists())
            good = capture(120, retired=(actor,), large=True)
            self.assertEqual(slot.save(root, level), 120)
            slot.backup.write_bytes(good)
            slot.path.write_bytes(stale)
            slot = Progress.for_campaign(profile, game.revision)
            self.assertEqual(slot.choice(level, 123)[0], "backup")
            self.assertEqual(recovery_report(profile)["selected"], "backup")
            self.assertEqual(slot.path.read_bytes(), stale)
            capture(124, retired=((77, 27, 40),))
            self.assertTrue(pair.prepare(125, fallback=slot))
            self.assertEqual(pair.restore.read_bytes().split()[:3], [b"CP2", b"Learn_10", b"120"])
            self.assertEqual(pair.pending, good[:32])
            # A reduced party can save again without dropping owned items.
            capture(129, retired=(actor,))
            self.assertEqual(slot.save(root, level), 129)
            slot.backup.write_bytes(stale)
            slot.earned.unlink(missing_ok=True)
            self.assertEqual(pair.request_resume(slot), 129)
            self.assertFalse(pair.previous.exists())
            self.assertEqual(pair.restore.read_bytes().split()[0], b"CP1")
            pair.outgoing.write_bytes(world_snapshot("Bast_22", 140, player=True, cage=True))
            with self.assertRaisesRegex(ValueError, "committed collectibles"):
                pair.change_map("Bast_22", 140, fallback=slot)
            self.assertEqual(pair.revisit.read_bytes(), ledger)

    def test_independent_unlocks_survive_through_other_maps(self):
        with tempfile.TemporaryDirectory() as work:
            entry = Path(work)/"entry"
            for level in ("Learn_10","Bast_22","Water_10"):
                entry.write_bytes(world_snapshot(level,5,player=True,cage=True,earned=True,cage_count=255))
                for cage, grapple in ((True,False),(False,True),(False,False),(True,True)):
                    item = world_snapshot(level,8,cage=cage,earned=grapple,cage_count=0,boolean=1)
                    self.assertEqual(cp.retains_progress(level,item,entry),cage and grapple)

    def test_missing_position_and_entry_recover_exact_visit_after_wipe(self):
        from functools import partial
        from .campaign import Campaign
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            game = Campaign(root/"story.json", ("Bast_22", "Learn_10"), "Bast_22")
            entry = world_snapshot("Learn_10", 40, earned=True, player=True, boolean=1)
            game.advance("Learn_10", prepare=partial(Progress.prepare_entry, entry))
            slot = Progress.for_campaign(root/"story.json", 2)
            pair = cp.Checkpoints(root/"play", game.level)
            self.assertIsNone(pair.request_resume(slot))
            pair.capture.write_bytes(b"CP2 Learn_10 70 1 2 3 4 5 6 7 8 9 10 11 12\n")
            pair.state.write_bytes(world_snapshot(game.level, 70, earned=True))
            self.assertEqual(slot.save(root/"play", game.level), 70)
            slot.path.write_bytes(b"truncated")
            slot.entry.unlink()
            fresh = cp.Checkpoints(root/"fresh", game.level)
            reopened = Progress.for_campaign(root/"story.json", 2)
            self.assertIsNone(fresh.request_resume(reopened))
            self.assertFalse(fresh.restore.exists())
            self.assertEqual(fresh.entry.read_bytes(), entry)
            fresh.entry.unlink()
            fresh.capture.write_bytes(b"CP1 Learn_10 10 1 2 3 4 5 6\n")
            fresh.state.write_bytes(world_snapshot(game.level, 10))
            self.assertFalse(fresh.prepare(11, fallback=reopened))
            self.assertEqual(fresh.entry.read_bytes(), entry)
            fresh.entry.unlink()
            fresh.outgoing.write_bytes(world_snapshot("Bast_22", 20, player=True))
            with self.assertRaisesRegex(ValueError, "earned power"):
                fresh.change_map("Bast_22", 20, fallback=reopened)
            self.assertEqual(fresh.level, "Learn_10")
            self.assertIsNone(reopened.save(root/"fresh", game.level))
            self.assertEqual(slot.entry.read_bytes(), entry)
            game.advance("Bast_22")
            game.advance("Learn_10")
            other = Progress.for_campaign(root/"story.json", 4)
            other.entry_reserve.write_bytes(slot.entry_reserve.read_bytes())
            self.assertIsNone(other.entry_data(game.level))
            self.assertIsNone(other.resume(root/"other", game.level))
            self.assertFalse((root/"other/checkpoint-state.entry").exists())

    def test_earned_recovery_obeys_boundary_rejection_and_campaign_identity(self):
        from .campaign import Campaign
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            profile = root/"story.json"
            game = Campaign(profile, ("Bast_22", "Other"), "Bast_22")
            slot = Progress.for_campaign(profile, 1)
            pair = cp.Checkpoints(root, game.level)
            for tick in (10, 20):
                row = f"CP1 Bast_22 {tick} 1 2 3 4 5 6\n".encode()
                state = world_snapshot(game.level, tick, earned=tick==20)
                pair.capture.write_bytes(row)
                pair.state.write_bytes(state)
                self.assertEqual(slot.save(root, game.level), tick)
                self.assertEqual(slot.earned.exists(), tick==20)
            slot.path.write_bytes(b"lost")
            slot = Progress.for_campaign(profile, 1)
            self.assertEqual(slot.candidate(game.level, 19)[0], 10)
            recovered = slot.candidate(game.level, 20)
            self.assertEqual(recovered[:3], (20, row, state))
            self.assertEqual(slot.candidate(game.level, 30, {recovered[3][:32]})[0], 10)
            fresh = cp.Checkpoints(root/"fresh", game.level)
            self.assertEqual(fresh.request_resume(slot), 20)
            self.assertEqual(fresh.state.read_bytes(), state)
            self.assertEqual(fresh.previous.read_bytes().split()[2], b"10")
            fresh.result.write_bytes(b"OK\n")
            self.assertTrue(fresh.finish())
            self.assertEqual(slot.save(root/"fresh", game.level), 20)
            self.assertEqual(slot.path.read_bytes(), recovered[3])
            profile.unlink()
            Campaign(profile, ("Bast_22", "Other"), "Bast_22")
            other = Progress.for_campaign(profile, 1)
            other.earned.write_bytes(slot.earned.read_bytes())
            self.assertIsNone(other.candidate(game.level, 30))
            slot.path.unlink()
            slot.earned.write_bytes(slot.earned.read_bytes()[:-1])
            self.assertEqual(slot.candidate(game.level, 30)[0], 10)

    def test_corrupt_primary_transfer_and_mirror_repair_each_other(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            slot = Progress(root/"visit.osc")
            pair = cp.Checkpoints(root, "Learn_10")
            entry = world_snapshot(pair.level, 10, player=True, earned=True)
            pair.entry.write_bytes(entry)
            self.assertIsNone(slot.save(root, pair.level))
            mirror = slot.entry_reserve.read_bytes()
            for damaged in (slot.entry, slot.entry_reserve):
                damaged.write_bytes(b"partial")
                self.assertEqual(slot.entry_data(pair.level), entry)
                self.assertIsNone(slot.save(root, pair.level))
                self.assertEqual(slot.entry.read_bytes(), entry)
                self.assertEqual(slot.entry_reserve.read_bytes(), mirror)

    def test_weighted_checkpoint_cannot_lose_or_reassign_awards_on_exit(self):
        from .campaign import Campaign
        def encode(tick, magic, award_id=44, model=9, weight=1):
            body = cp.HEADER.pack(magic, b"Water_10", tick, 1, 0, weight, 1)
            body += cp.ENTRY.pack(award_id, 2, model)
            if magic == b"OSC7":
                body += struct.pack("<IIII", 0, 0, 0, 1)
                body += cp.SCRIPT.pack(3, 1, 2, 45, 1, 2, 0x5084, 1, 0, b"\x0a")
            body += bytes((weight,3,43,50,50-weight))
            return body + struct.pack("<I", cp.checksum(body))

        prior = encode(50, b"OSL2")
        self.assertTrue(cp.retains_ledger(encode(10, b"OSC7"), prior))
        for change in (dict(model=10), dict(award_id=45), dict(weight=5)):
            self.assertFalse(cp.retains_ledger(encode(10, b"OSC7", **change), prior))
        # OSC retired IDs may include uncredited actors. Those cannot
        # substitute for the original campaign's contact counters.
        prior_raw = cp.HEADER.pack(b"OSL1", b"Water_10", 50, 1, 0, -1, 1) + cp.ENTRY.pack(44,2,9)
        state_raw = cp.HEADER.pack(b"OSC1", b"Water_10", 10, 0, 0, -1, 1) + cp.ENTRY.pack(44,2,9)
        self.assertFalse(cp.retains_ledger(state_raw, prior_raw))

        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            profile = root/"story.json"
            game = Campaign(profile, ("Water_10", "Learn_10"), "Water_10")
            slot = Progress.for_campaign(profile, 1)
            pair = cp.Checkpoints(root, game.level, campaign_path=profile, campaign_id=game.campaign_id)
            pair.capture.write_bytes(b"CP1 Water_10 90 1 2 3 4 5 6\n")
            pair.state.write_bytes(encode(90,b"OSC7"))
            self.assertEqual(slot.save(root, game.level), 90)
            pair.capture.write_bytes(b"CP1 Water_10 91 1 2 3 4 5 6\n")
            pair.state.write_bytes(encode(91,b"OSC7",award_id=45))
            self.assertIsNone(slot.save(root, game.level))
            pair.state.write_bytes(b"torn")
            for bad in (None, dict(model=10), dict(award_id=45), dict(weight=5)):
                if bad:
                    pair.departure.write_bytes(encode(100,b"OSL2",**bad))
                with self.assertRaisesRegex(ValueError, "yellow awards"):
                    pair.change_map("Learn_10", 100, fallback=slot)
                self.assertEqual(pair.level, "Water_10")
                self.assertEqual(slot.candidate(pair.level, 100)[0], 90)
            pair.departure.write_bytes(encode(100,b"OSL2"))
            pair.change_map("Learn_10", 100, fallback=slot)
            self.assertEqual(pair.staged[0], "Water_10")

    def test_grapple_earned_in_bast_survives_torn_capture_transfer_and_legacy_primary(self):
        import hashlib
        from functools import partial
        from .campaign import Campaign
        levels = ("Bast_22", "Learn_40", "Other")
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            path = root / "story.json"
            game = Campaign(path, levels, levels[0])
            pair = cp.Checkpoints(root, game.level, campaign_path=path, campaign_id=game.campaign_id)
            slot = Progress.for_campaign(path, 1)
            def capture(tick, earned):
                row = f"CP1 {pair.level} {tick} 1 2 3 4 5 6\n".encode()
                state = world_snapshot(pair.level, tick, earned=earned)
                self.assertIs(cp.registered_progress(state), earned)
                pair.capture.write_bytes(row)
                pair.state.write_bytes(state)
                return row, state
            capture(10, False)
            self.assertEqual(slot.save(root, game.level), 10)
            earned = capture(20, True)
            self.assertEqual(slot.save(root, game.level), 20)
            capture(30, False)
            self.assertIsNone(slot.save(root, game.level))
            self.assertTrue(pair.prepare(31, fallback=slot))
            self.assertEqual(pair.state.read_bytes(), earned[1])
            pair.result.write_bytes(b"OK\n")
            self.assertTrue(pair.finish())
            pair.state.write_bytes(earned[1][:-1])
            pair.outgoing.write_bytes(world_snapshot(levels[1], 40, player=True))
            with self.assertRaisesRegex(ValueError, "earned power"):
                pair.change_map(levels[1], 40, fallback=slot)
            self.assertEqual(game.revision, 1)
            self.assertEqual(pair.level, levels[0])
            pair.outgoing.write_bytes(world_snapshot(levels[1], 40, player=True, earned=True))
            entry = pair.change_map(levels[1], 40, fallback=slot)
            game.advance(levels[1], prepare=partial(Progress.prepare_entry, entry, checkpoints=pair))
            slot = Progress.for_campaign(path, 2)
            capture(50, True)
            self.assertEqual(slot.save(root, game.level), 50)
            row, state = capture(60, False)
            self.assertIsNone(slot.save(root, game.level))
            pair.outgoing.write_bytes(world_snapshot(levels[2], 70, player=True))
            with self.assertRaisesRegex(ValueError, "earned power"):
                pair.change_map(levels[2], 70, fallback=slot)
            # A pre-fix primary can be checksum-valid while missing the power.
            slot.backup.write_bytes(slot.path.read_bytes())
            slot.path.write_bytes(hashlib.sha256(row + state).digest() + row + state)
            fresh = cp.Checkpoints(root / "rejoin", game.level)
            self.assertEqual(fresh.request_resume(Progress.for_campaign(path, 2)), 50)
            self.assertTrue(cp.registered_progress(fresh.state.read_bytes()))
            self.assertEqual(fresh.entry.read_bytes(), entry)

    def test_chapter_exit_uses_final_transfer_and_returns_to_original_ledger(self):
        """Synthetic map chain. No route, quest or new award is inferred from visiting."""
        import hashlib
        import json
        from . import host
        levels=("GLob_30","Mapmonde","Learn_10","Bast_22")
        with tempfile.TemporaryDirectory() as work:
            root=Path(work)
            profile=root/"story.json"
            game=host.Campaign(profile,levels,levels[0])
            route=host.Route(game)
            pair=cp.Checkpoints(root,game.level,campaign_path=profile,campaign_id=game.campaign_id)

            def snapshot(t):
                route.observe(b"STATE",t,b"STATE %d 0 0 0 1 1 1 1\n" % t)
                route.observe(b"WORLD",t,b"WORLD %d 5 5 0 0\n" % t)

            # The last published FLAGS precedes a final live change to field 50.
            snapshot(4)
            route.observe(b"FLAGS",4,b"FLAGS 4 0 0 0 0 0 0 0\n")
            route.observe(b"CELLS",4,b"CELLS 4"+b" 0"*45+b"\n")
            self.assertTrue(route.registered_world)
            ledger=None
            for visit,target in enumerate(("Mapmonde","Learn_10","Mapmonde",
                                           "Bast_22","Mapmonde","Learn_10"),2):
                t=visit*10
                snapshot(t)
                slot=Progress.for_campaign(profile,game.revision)
                entry=world_snapshot(target,t,player=True,field_50=1,cage=visit>=4,
                                     cage_count=int(visit>=4),earned=visit>=6)
                if game.level=="Learn_10":
                    raw=cp.HEADER.pack(b"OSL1",b"Learn_10",t,0,1,-1,1)+cp.ENTRY.pack(78,27,36)
                    ledger=raw+struct.pack("<I",cp.checksum(raw))
                    pair.departure.write_bytes(ledger)
                pair.outgoing.write_bytes(entry)
                (root/"transition.txt").write_text(f"{t} {target}\n")
                values=(visit,7,9,visit*23,visit*47)
                (root/"transition-entry.txt").write_text(" ".join(map(str,(t,*values)))+"\n")
                (root/"exit-proof.txt").write_text(f"{t} {game.level} {target} 0\n")
                require_world=route.registered_world
                self.assertEqual(host.next_map(root,route),t)
                self.assertFalse(route.registered_world)
                transfer=pair.change_map(target,t,require_world=require_world,fallback=slot)
                route.prepare_entry=Progress.prepare_transfer(transfer,checkpoints=pair)
                self.assertEqual(game.revision,visit-1)
                snapshot(t+1)
                pair.commit_departure()
                loaded=host.Campaign(profile,levels)
                self.assertEqual((loaded.revision,loaded.level,loaded.entry),(visit,target,values))
                self.assertEqual(json.loads(profile.read_bytes())["entry_sha256"],
                                 hashlib.sha256(entry).hexdigest())
                fresh=cp.Checkpoints(root/str(visit),target,campaign_path=profile,
                                     campaign_id=game.campaign_id)
                self.assertIsNone(fresh.request_resume(Progress.for_campaign(profile,visit)))
                self.assertEqual(fresh.entry.read_bytes(),entry)
                if target=="Learn_10" and visit==7:
                    self.assertEqual(fresh.revisit.read_bytes(),ledger)
                    self.assertEqual(cp.registered_awards(entry),{840,1095})
                else:
                    self.assertFalse(fresh.revisit.exists())
            self.assertEqual(game.visited,levels)

    def test_first_exit_cannot_silently_discard_observed_world(self):
        from . import host
        with tempfile.TemporaryDirectory() as work:
            root=Path(work)
            path=root/"story.json"
            game=host.Campaign(path,("GLob_30","Mapmonde"),"GLob_30")
            route=host.Route(game)
            pair=cp.Checkpoints(root,game.level,campaign_path=path,campaign_id=game.campaign_id)
            before=path.read_bytes()
            route.observe(b"CELLS",9,b"CELLS 9"+b" 0"*45+b"\n")
            route.observe(b"FLAGS",10,b"FLAGS 10 0 0 0 0 0 0 0\n")
            self.assertFalse(route.registered_world)
            route.observe(b"CELLS",10,b"CELLS 10"+b" 0"*45+b"\n")
            self.assertTrue(route.registered_world)
            for bad in (None,b"",world_snapshot("Mapmonde",11,player=True,legacy=True),
                        world_snapshot("Mapmonde",10,player=True),
                        world_snapshot("GLob_30",11,player=True)):
                if bad is not None:
                    pair.outgoing.write_bytes(bad)
                with self.assertRaisesRegex(ValueError,"World transfer"):
                    pair.change_map("Mapmonde",11,require_world=route.registered_world)
                self.assertEqual(pair.level,"GLob_30")
                self.assertEqual(path.read_bytes(),before)
            pair.outgoing.unlink()
            route.stage(12,"Mapmonde",None)
            route.observe(b"CELLS",10,b"")
            self.assertFalse(route.registered_world)
            self.assertIsNone(pair.change_map("Mapmonde",11,require_world=route.registered_world))

    def test_old_route_migrates_only_on_next_commit_and_detects_branch_swap(self):
        import json
        from functools import partial
        from .campaign import Campaign
        with tempfile.TemporaryDirectory() as work:
            root=Path(work)
            path=root/"story.json"
            levels=("Jail_10","Jail_20","Learn_10","Mapmonde")
            game=Campaign(path,levels,levels[0])
            game.advance("Jail_20")
            old=world_snapshot("Learn_10",13,player=True)
            game.advance("Learn_10",prepare=partial(Progress.prepare_entry,old))
            raw=path.read_bytes()
            self.assertNotIn("entry_sha256",json.loads(raw))
            game=Campaign(path,levels)
            self.assertEqual(Progress.for_campaign(path,3).entry_data(game.level),old)
            self.assertEqual(path.read_bytes(),raw)
            expected=world_snapshot("Mapmonde",30,player=True,field_50=1)
            other=world_snapshot("Mapmonde",30,player=True)
            game.advance("Mapmonde",prepare=Progress.prepare_transfer(expected))
            slot=Progress.for_campaign(path,4)
            slot.entry.write_bytes(other)
            self.assertEqual(slot.entry_data(game.level,repair=True),expected)
            self.assertEqual(slot.entry.read_bytes(),expected)
            slot.entry_reserve.write_bytes(slot._seal(slot.entry_reserve,other))
            self.assertEqual(slot.entry_data(game.level,repair=True),expected)
            slot.entry.write_bytes(other)
            self.assertEqual(slot.entry_data(game.level),expected)
            slot.entry_reserve.unlink()
            for lost in (False,True):
                if lost:
                    slot.entry.unlink()
                with self.assertRaisesRegex(ValueError,"committed World transfer"):
                    slot.resume(root/"restart",game.level)
                self.assertFalse((root/"restart/checkpoint-state.entry").exists())

    def test_story_commits_entry_before_json_and_retries_without_stale_unlock(self):
        import os
        from . import host
        for retry in ("earned", "locked", "absent"):
            with self.subTest(retry=retry), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                profile = root / "story.json"
                levels = ("Bast_22", "Learn_40")
                route = host.Route(host.Campaign(profile, levels, levels[0]))
                pair = cp.Checkpoints(root, levels[0])
                previous = profile.read_bytes()
                transfer = world_snapshot(levels[1], 40, player=True, earned=True)
                pair.outgoing.write_bytes(transfer)
                route.stage(41, levels[1], (1, 2, 3))
                route.prepare_entry = Progress.prepare_transfer(pair.change_map(levels[1], 40))
                route.observe(b"STATE", 41, b"STATE 41 0 0 0 1 0 0 0")
                self.assertEqual(list(root.glob("*.osc.entry")), [])
                replace = os.replace
                def fail_json(src, dst):
                    if dst == profile:
                        self.assertEqual(profile.read_bytes(), previous)
                        entry, = root.glob("*.osc.entry")
                        self.assertEqual(entry.read_bytes(), transfer)
                        raise PermissionError("interrupted JSON commit")
                    replace(src, dst)
                with patch("os.replace", side_effect=fail_json), self.assertRaises(PermissionError):
                    route.observe(b"WORLD", 41, b"")
                self.assertEqual(profile.read_bytes(), previous)
                self.assertEqual(route.progress.revision, 1)
                self.assertFalse(route.confirmed)
                after = None if retry == "absent" else world_snapshot(
                    levels[1], 40, player=True, earned=retry == "earned")
                route.prepare_entry = Progress.prepare_transfer(after)
                route.observe(b"WORLD", 41, b"")
                # Simulate immediate shutdown without any periodic slot.save().
                reopened = host.Campaign(profile, levels)
                self.assertEqual((reopened.level, reopened.revision), (levels[1], 2))
                slot = Progress.for_campaign(profile, reopened.revision)
                fresh = cp.Checkpoints(root / "restart", reopened.level)
                self.assertIsNone(fresh.request_resume(slot))
                self.assertEqual(fresh.entry.read_bytes() if fresh.entry.exists() else None, after)

    def test_complete_entry_protects_first_checkpoint_and_quick_exit(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            slot = Progress(root / "visit.osc")
            pair = cp.Checkpoints(root, "Learn_40")
            transfer = world_snapshot(pair.level, 1, earned=True, player=True)
            pair.entry.write_bytes(transfer)
            pair.capture.write_bytes(b"CP1 Learn_40 2 1 2 3 4 5 6\n")
            pair.state.write_bytes(world_snapshot(pair.level, 2, legacy=True))
            self.assertIsNone(slot.save(root, pair.level))
            self.assertFalse(slot.path.exists())
            self.assertEqual(slot.entry.read_bytes(), transfer)
            self.assertFalse(pair.prepare(3, fallback=slot))
            self.assertFalse(pair.restore.exists())
            self.assertEqual(pair.entry.read_bytes(), transfer)
            target = "Learn_50"
            for bad in (b"", world_snapshot(target, 4, player=True, legacy=True)):
                pair.outgoing.write_bytes(bad)
                with self.assertRaisesRegex(ValueError, "World transfer"):
                    pair.change_map(target, 4)
                self.assertEqual(pair.level, "Learn_40")
                self.assertEqual(pair.entry.read_bytes(), transfer)
            next_entry = world_snapshot(target, 4, earned=True, player=True)
            pair.outgoing.write_bytes(next_entry)
            pair.change_map(target, 4)
            self.assertEqual(pair.entry.read_bytes(), next_entry)

    def test_wipe_ignores_stale_or_conflicting_checkpoint_and_rejects_mixed_identity(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            slot = Progress(root / "visit.osc")
            pair = cp.Checkpoints(root, "Bast_22")
            row = b"CP1 Bast_22 20 1 2 3 4 5 6\n"
            earned = world_snapshot(pair.level, 20, earned=True)
            pair.capture.write_bytes(row)
            pair.state.write_bytes(earned)
            self.assertEqual(slot.save(root, pair.level), 20)
            for tick in (19, 20):
                pair.capture.write_bytes(row.replace(b" 20 ", f" {tick} ".encode()))
                pair.state.write_bytes(world_snapshot(pair.level, tick))
                self.assertIsNone(slot.save(root, pair.level))
                self.assertTrue(pair.prepare(30, fallback=slot))
                self.assertEqual(pair.state.read_bytes(), earned)
                pair.result.write_bytes(b"OK\n")
                self.assertTrue(pair.finish())
            body = bytearray(world_snapshot(pair.level, 21, earned=True)[:-4])
            # One scalar with a different family from the World array.
            struct.pack_into("<I", body, cp.HEADER.size + 16 + 4, 99)
            pair.capture.write_bytes(row.replace(b" 20 ", b" 21 "))
            pair.state.write_bytes(body + struct.pack("<I", cp.checksum(body)))
            self.assertIsNone(slot.save(root, pair.level))
            self.assertFalse(slot.backup.exists())
            self.assertEqual(slot.candidate(pair.level, 30)[2], earned)

    def test_registered_world_survives_wipe_transfer_reconnect_and_fresh_host(self):
        from .campaign import Campaign
        from qa.checkpoint_live import world_fields
        for earned in (False, True):
            with self.subTest(earned=earned), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                profile = root / "campaign.json"
                levels = ["Bast_22", "Learn_40"]
                current = Campaign(profile, levels, levels[0])
                slot = Progress.for_campaign(profile, current.revision)
                scratch = root / "host"
                scratch.mkdir()
                session = cp.Checkpoints(scratch, current.level)
                row = b"CP2 Bast_22 90 1 2 3 4 5 6 7 8 9 10 11 12\n"
                state = world_snapshot(current.level, 90, earned=earned)
                session.capture.write_bytes(row)
                session.state.write_bytes(state)
                for _ in range(2):
                    self.assertEqual(slot.save(scratch, current.level), 90)
                self.assertFalse(slot.backup.exists())
                original = slot.path.read_bytes()
                # The older format remains readable. A new, incomplete
                # publication must not replace this visit's complete tuple.
                late = row.replace(b" 90 ", b" 95 ")
                legacy = world_snapshot(current.level, 95, legacy=True)
                self.assertTrue(cp.validate(late, legacy, current.level, 95))
                session.capture.write_bytes(late)
                session.state.write_bytes(legacy)
                self.assertIsNone(slot.save(scratch, current.level))
                self.assertTrue(session.prepare(100, fallback=slot))
                self.assertEqual(session.restore.read_bytes(), row)
                self.assertEqual(session.state.read_bytes(), state)
                session.result.write_bytes(b"OK\n")
                self.assertTrue(session.finish())
                self.assertEqual(original, slot.path.read_bytes())
                self.assertFalse(slot.backup.exists())
                target = levels[1]
                transfer = world_snapshot(target, 110, earned=earned, player=True)
                for broken in (transfer[:-2], world_snapshot(target, 110, player=True, legacy=True),
                               world_snapshot(target, 110, player=True, boolean=2)):
                    session.outgoing.write_bytes(broken)
                    with self.assertRaisesRegex(ValueError, "World transfer"):
                        session.change_map(target, 110)
                    self.assertEqual(session.level, current.level)
                    self.assertEqual(session.state.read_bytes(), state)
                session.outgoing.write_bytes(transfer)
                session.change_map(target, 110)
                self.assertTrue(current.advance(target))
                next_slot = Progress.for_campaign(profile, current.revision)
                self.assertIsNone(next_slot.save(scratch, target))
                for visit in ("reopened", "again"):
                    reopened = Campaign(profile, levels)
                    new = Progress.for_campaign(profile, reopened.revision)
                    fresh = cp.Checkpoints(root / visit, reopened.level)
                    self.assertIsNone(fresh.request_resume(new))
                    self.assertEqual(fresh.entry.read_bytes(), transfer)
                    fields = world_fields(fresh.entry.read_bytes())
                    self.assertEqual(int.from_bytes(fields["42[34]"][-1], "little"),
                                     64 if earned else 0)
                    self.assertEqual(len(fields), 52)
                self.assertEqual(original, slot.path.read_bytes())

    def test_registration_guard_does_not_change_legacy_maps_or_freeze_values(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            slot = Progress(root / "test.osc")
            for tick, legacy, earned in ((1, True, False), (2, True, False),
                                         (3, False, True), (4, False, False)):
                row = f"CP1 B {tick} 1 2 3 4 5 6\n".encode()
                (root/"checkpoint.txt").write_bytes(row)
                data = world_snapshot("B", tick, earned=earned, legacy=legacy)
                (root/"checkpoint-state.bin").write_bytes(data)
                self.assertEqual(slot.save(root, "B"), tick)
                self.assertEqual(cp.registered_world(data), not legacy)
            self.assertFalse(cp.validate(row, world_snapshot("B", 4, boolean=2), "B", 4))
            self.assertFalse(cp.valid_entry(world_snapshot("B", 4, player=True, boolean=255), "B"))
            self.assertEqual(slot.resume(root/"recovered", "B"), 4)
            self.assertEqual((root/"recovered/checkpoint-state.bin").read_bytes(), data)

    def test_guest_observed_array_change_must_survive_on_both_sides(self):
        from qa.flag_sync import check_pickup_cell
        with tempfile.TemporaryDirectory() as work:
            host, guest = (Path(work) / name for name in ("host", "guest"))
            frames = []
            with host.open("w") as out:
                for tick in range(1, 21):
                    cells = [0] * 45
                    cells[5] = 32 if tick >= 11 else 0
                    frame = f"CELLS {tick} " + " ".join(map(str, cells)) + "\n"
                    frames.append(frame)
                    out.write(frame + f"STATE {tick} 0\nWORLD {tick} 0\n")
            guest.write_text("".join(frames))
            self.assertEqual(check_pickup_cell(host, 11, [guest])["common_after"], 10)
            guest.write_text("".join(frames[1:]))
            with self.assertRaises(ValueError):
                check_pickup_cell(host, 11, [guest])
            with self.assertRaises(ValueError):
                check_pickup_cell(host, 12)

    def test_guest_integer_array_rejects_missing_or_changed_elements(self):
        from qa.flag_sync import check_flags
        with tempfile.TemporaryDirectory() as work:
            host, guest = (Path(work) / name for name in ("host", "guest"))
            frame = b"CELLS 11 " + b" ".join([b"4294967295"] * 45) + b"\n"
            host.write_bytes(frame + b"STATE 11 0\nWORLD 11 0\n")
            guest.write_bytes(frame)
            self.assertEqual(check_flags(host, [guest], 1, channel=b"CELLS")["common_ticks"], 1)
            for bad in (frame.replace(b" 4294967295", b"", 1), frame.replace(b"4294967295", b"42", 1),
                        frame.replace(b"4294967295", b"4294967296", 1), frame + frame):
                guest.write_bytes(bad)
                with self.assertRaises(ValueError):
                    check_flags(host, [guest], 1, channel=b"CELLS")

    def test_world_integer_array_requires_complete_registered_binding(self):
        from qa.checkpoint_live import world_fields
        def cell(element, **kw):
            return cp.SCRIPT.pack(kw.get("uid", 3), 0, kw.get("model", 0), kw.get("index", 42),
                                  4, kw.get("kind", 21), kw.get("flags", 0x5084),
                                  kw.get("memory", 1), element, struct.pack("<I", 0x80000000 + element))
        def encode(entries, *, player=True):
            header = cp.HEADER.pack(b"OSP2" if player else b"OSC5", b"Water_10", 90, 0, 0, 0, 0)
            body = header + bytes(4 if player else 12)
            body += struct.pack("<I", len(entries)) + b"".join(entries)
            return body + struct.pack("<I", cp.checksum(body))
        good = [cell(i) for i in range(1, 46)]
        row = b"CP1 Water_10 90 1 2 3 4 5 6\n"
        self.assertTrue(cp.valid_entry(encode(good), "Water_10", 90))
        self.assertTrue(cp.validate(row, encode(good, player=False), "Water_10", 90))
        parsed = world_fields(encode(good))
        self.assertEqual(len(parsed), 45)
        self.assertEqual(parsed["42[44]"][-1], struct.pack("<I", 0x8000002d))
        for last in (b"", cell(44), cell(46), cell(0), cell(45, memory=0), cell(45, index=43),
                     cell(45, kind=5), cell(45, flags=0x5080), cell(45, uid=4), cell(45, model=3)):
            entries = good[:-1] + ([last] if last else [])
            self.assertFalse(cp.valid_entry(encode(entries), "Water_10", 90))
            self.assertFalse(cp.validate(row, encode(entries, player=False), "Water_10", 90))

    def test_dynamic_awards_are_bound_to_actual_checkpoint_and_ledger_items(self):
        def encode(magic, ids=(14, 99, 103), weights=(1, 0, 5), yellow=6, marker=(3, 43, 40, 34)):
            body = cp.HEADER.pack(magic, b"Dynamic", 90, 2, 1, yellow, len(ids))
            body += b"".join(cp.ENTRY.pack(uid, 1, 2) for uid in ids)
            if magic == b"OSC7":
                body += struct.pack("<IIII", 0, 0, 0, 1)
                body += cp.SCRIPT.pack(3, 1, 2, 45, 1, 2, 0x5084, 1, 0, b"\x0a")
            body += bytes(weights) + bytes(marker)
            return body + struct.pack("<I", cp.checksum(body))

        def verify(expected, **changes):
            row = b"CP1 Dynamic 90 1 2 3 4 5 6\n"
            self.assertEqual(cp.validate(row, encode(b"OSC7", **changes), "Dynamic", 90), expected)
            self.assertEqual(bool(cp.ledger_items(encode(b"OSL2", **changes), "Dynamic", 90)), expected)
        verify(True)
        for bad in ((1, 0, 1), (3, 0, 3), (1, 5), (), (1, 5, 0, 0)):
            verify(False, weights=bad)
        verify(False, weights=(1, 1, 1), yellow=3, marker=(3, 43, 40, 37))
        verify(False, ids=(1, 1, 3))
        verify(False, marker=(3, 43, 40, 35))
        verify(False, marker=(4, 43, 40, 34))
        with tempfile.TemporaryDirectory() as work:
            pair = cp.Checkpoints(Path(work), "Dynamic")
            pair.staged = ("Dynamic", encode(b"OSL2"))
            pair.commit_departure()
            pair.staged = ("Dynamic", encode(b"OSL2", ids=(103, 99, 14), weights=(5, 0, 1)))
            pair.commit_departure()
            pair.staged = ("Dynamic", encode(b"OSL2", weights=(5, 0, 1)))
            with self.assertRaises(ValueError):
                pair.commit_departure()

    def test_guest_lum_reaction_requires_both_sides_of_the_increment(self):
        from qa.flag_sync import check_pickup
        with tempfile.TemporaryDirectory() as tmp:
            host, first, second, events = (Path(tmp) / s for s in ("world", "one", "two", "credit"))
            events.write_text("YELLOW Water_10 62 44 3 50 49\nCONTACT Water_10 62 44 1 2 1 1 0 1\n"
                              "VAR 3 45 1 128 255 0\n")
            flags = b"FLAGS 1 11 1 255 0 0 1 42\nFLAGS 2 11 1 0 0 0 1 42\n"
            host.write_bytes(flags + b"STATE 1 0\nWORLD 1 0\nSTATE 2 0\nWORLD 2 0\n"
                            + b"CREDIT 1 0 0 -1\nCREDIT 2 1 0 1\n")
            first.write_bytes(flags)
            second.write_bytes(flags)
            self.assertEqual(check_pickup(host, [first, second], events, 1)["after"], 0)
            second.write_bytes(flags.splitlines(keepends=True)[1])
            with self.assertRaises(ValueError):
                check_pickup(host, [first, second], events, 1)

    def test_weighted_checkpoint_keeps_the_native_submap_counter(self):
        row = b"CP1 Bast_10 90 1 2 3 4 5 6\n"
        def verify(marker, yellow=5):
            body = cp.HEADER.pack(b"OSC6", b"Bast_10", 90, 1, 0, yellow, 1)
            body += cp.ENTRY.pack(57, 1, 2) + struct.pack("<IIII", 0, 0, 0, 1)
            body += cp.SCRIPT.pack(3, 1, 2, 45, 1, 2, 0x5084, 1, 0, b"\x0a")
            body += bytes(marker)
            state = body + struct.pack("<I", cp.checksum(body))
            return cp.validate(row, state, "Bast_10", 90)
        self.assertTrue(verify([3, 43, 50, 40]))
        for marker in ([3, 42, 50, 40], [4, 43, 50, 40], [3, 43, 50, 46], [3, 43, 0, 0]):
            self.assertFalse(verify(marker))
        self.assertFalse(verify([3, 43, 50, 40], -1))

    def test_guest_readback_requires_shared_tick_and_exact_fields(self):
        from qa.flag_sync import check_flags
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            host, first, second = (root / name for name in ("host", "one", "two"))
            flags = b"FLAGS 1 11 1 255 0 0 1 42\n"
            pair = b"STATE 1 0 0 0 1 0 0 0\nWORLD 1 3 3 0 0\n"
            host.write_bytes(flags + pair)
            first.write_bytes(flags)
            second.write_bytes(flags)
            self.assertEqual(check_flags(host, [first, second], 1)["common_ticks"], 1)
            for bad in (b"", flags+flags, flags.replace(b" 42", b" 41"),
                        flags.replace(b" 255", b" 256"), flags.replace(b"FLAGS 1", b"FLAGS 2")):
                second.write_bytes(bad)
                with self.assertRaises(ValueError):
                    check_flags(host, [first, second], 1)
            host.write_bytes(flags)
            with self.assertRaises(ValueError):
                check_flags(host, [first], 1)

    def test_campaign_slot_survives_file_replacement_but_not_new_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "campaign.json"
            original = b'{"campaign_id":"0123456789abcdef0123456789abcdef"}'
            path.write_bytes(original)
            publish(root, 700)
            self.assertEqual(Progress.for_campaign(path, 1).save(root, "Water_10"), 700)
            replacement = root / "copy.json"
            replacement.write_bytes(original)
            replacement.replace(path)
            self.assertEqual(Progress.for_campaign(path, 1).resume(root / "again", "Water_10"), 700)
            self.assertIsNone(Progress.for_campaign(path, 2).resume(root / "next", "Water_10"))
            path.write_bytes(original.replace(b"012345", b"411111"))
            self.assertIsNone(Progress.for_campaign(path, 1).resume(root / "other", "Water_10"))

    def test_exact_typed_fields_and_player_entry(self):
        def signed(body):
            return body + struct.pack("<I", cp.checksum(body))

        def field(index=6, width=2, kind=4, uid=3, flags=0x5084, value=b"\x19"):
            return cp.SCRIPT.pack(uid, 0, 0, index, width, kind, flags, 0, 0, value)

        def make(player, *fields):
            magic = b"OSP2" if player else b"OSC5"
            body = cp.HEADER.pack(magic, b"B", 12, 0, 0, 0, 0)
            body += bytes(4 if player else 12)
            return signed(body + struct.pack("<I", len(fields)) + b"".join(fields))

        row = b"CP1 B 12 1 2 3 4 5 6\n"
        quest, mask, counter = field(1, 1, 0, value=b"\1"), field(), field(8, 4, 6, flags=0x5208)
        checkpoint = make(False, quest, mask, counter)
        entry = make(True, quest, mask)
        self.assertTrue(cp.validate(row, checkpoint, "B", 12))
        self.assertTrue(cp.valid_entry(entry, "B", 12))
        for bad in ((), (quest, quest), (field(width=1),), (field(kind=7),),
                    (field(value=b"\0\0\x01"),), (field(flags=0x5044),), (field(uid=0),)):
            self.assertFalse(cp.validate(row, make(False, *bad), "B", 12))
            self.assertFalse(cp.valid_entry(make(True, *bad), "B", 12))
        self.assertFalse(cp.valid_entry(make(True, counter), "B", 12))
        self.assertFalse(cp.valid_entry(make(True, field(uid=4)), "B", 12))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "campaign.osc")
            pair = cp.Checkpoints(root, "A")
            pair.outgoing.write_bytes(entry)
            pair.change_map("B", 12)
            pair.capture.write_bytes(row)
            pair.state.write_bytes(checkpoint)
            self.assertEqual(slot.save(root, "B"), 12)
            fresh = cp.Checkpoints(root / "new", "B")
            self.assertEqual(fresh.request_resume(slot), 12)
            self.assertEqual(fresh.entry.read_bytes(), entry)
            self.assertEqual(fresh.state.read_bytes(), checkpoint)

    def test_native_fallback_protects_the_last_good_generation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "campaign.osc")
            first, state = publish(root, 10)
            self.assertEqual(slot.save(root, "Water_10"), 10)
            second, _ = publish(root, 20)
            self.assertEqual(slot.save(root, "Water_10"), 20)
            scratch = root / "new"
            pair = cp.Checkpoints(scratch, "Water_10")
            self.assertEqual(pair.request_resume(slot), 20)
            self.assertEqual(pair.restore.read_bytes(), second)
            self.assertEqual(pair.previous.read_bytes(), first)
            self.assertEqual(pair.previous_state.read_bytes(), state)
            pair.result.write_bytes(b"PREVIOUS\n")
            self.assertTrue(pair.finish())
            self.assertFalse(pair.previous.exists())
            self.assertFalse(pair.previous_state.exists())
            self.assertIsNone(slot.save(scratch, pair.level))
            self.assertTrue(pair.prepare(21, fallback=slot))
            self.assertEqual(pair.restore.read_bytes(), first)
            self.assertFalse(pair.previous.exists())
            pair.result.write_bytes(b"OK\n")
            self.assertTrue(pair.finish())
            publish(scratch, 30)
            self.assertEqual(slot.save(scratch, pair.level), 30)
            slot.path.write_bytes(b"damaged")
            self.assertEqual(Progress(slot.path).resume(root / "final", pair.level), 10)

    def test_rejection_does_not_discard_a_later_capture(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "campaign.osc")
            pair = cp.Checkpoints(root, "Water_10")
            publish(root, 10)
            self.assertEqual(slot.save(root, pair.level), 10)
            self.assertTrue(pair.prepare(20, fallback=slot))
            fresh, state = publish(root, 25)
            pair.result.write_bytes(b"FAIL\n")
            self.assertFalse(pair.finish())
            self.assertEqual(pair.capture.read_bytes(), fresh)
            self.assertEqual(pair.state.read_bytes(), state)
            self.assertEqual(slot.save(root, pair.level), 25)

    def test_map_entry_staged_alongside_full_restore(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "campaign.osc")
            pair = cp.Checkpoints(root, "Water_10")
            header = cp.HEADER.pack(b"OSP1", b"Water_10", 5, 0, 0, 0, 0)
            data = (header + struct.pack("<I", 3)
                    + cp.SCALAR.pack(0x8084, 0, 5, b"\x20")
                    + cp.SCALAR.pack(0x2084, 0, 0, b"\x33\x01")
                    + cp.SCALAR.pack(0x1084, 0, 0, b"\x0f"))
            entry = data + struct.pack("<I", cp.checksum(data))
            pair.entry.write_bytes(entry)
            first, _ = publish(root, 10)
            self.assertEqual(slot.save(root, pair.level), 10)
            fresh = cp.Checkpoints(root / "new", pair.level)
            self.assertEqual(fresh.request_resume(slot), 10)
            self.assertEqual(fresh.restore.read_bytes(), first)
            self.assertEqual(fresh.entry.read_bytes(), entry)
            fresh.result.write_bytes(b"FAIL\n")
            self.assertFalse(fresh.finish())
            self.assertFalse(fresh.prepare(11, fallback=slot))
            self.assertEqual(fresh.entry.read_bytes(), entry)
            fresh.change_map("Other")
            self.assertFalse(fresh.entry.exists())

    def test_explicit_native_rejection_uses_previous_committed_pair(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "campaign.osc")
            pair = cp.Checkpoints(root, "Water_10")
            first, _ = publish(root, 10)
            self.assertEqual(slot.save(root, "Water_10"), 10)
            publish(root, 20)
            self.assertEqual(slot.save(root, "Water_10"), 20)
            self.assertTrue(pair.prepare(21, fallback=slot))
            pair.result.write_bytes(b"FAIL\n")
            self.assertFalse(pair.finish())
            self.assertTrue(pair.prepare(22, fallback=slot))
            self.assertEqual(pair.restore.read_bytes(), first)
            pair.change_map("Water_10")
            self.assertEqual(pair.rejected, set())

    def test_version_four_actor_binding_validation(self):
        row = b"CP1 B 12 1 2 3 4 5 6\n"
        head = cp.HEADER.pack(b"OSC4", b"B", 12, 0, 0, 0, 0)
        variable = cp.SCALAR.pack(0x1080, 1, 0, b"\x01")
        removed = cp.ENEMY.pack(17, 1, 2, 0, 256 + 5)
        link = cp.BINDING.pack(19, 3, 5, 6, 1, 4, 0)

        def verify(slot=variable, enemy=removed, bindings=(link,)):
            body = head + struct.pack("<I", 1) + slot
            body += struct.pack("<I", 1) + enemy
            body += struct.pack("<I", len(bindings)) + b"".join(bindings)
            state = body + struct.pack("<I", cp.checksum(body))
            return cp.validate(row, state, "B", 12)

        self.assertTrue(verify())
        self.assertTrue(verify(bindings=()))
        self.assertFalse(verify(bindings=(link, link)))
        self.assertFalse(verify(bindings=(cp.BINDING.pack(19, 3, 5, 6, 1, 4, 9),)))
        self.assertFalse(verify(enemy=cp.ENEMY.pack(17, 1, 2, 2, 261)))
        self.assertFalse(verify(slot=cp.SCALAR.pack(0x1040, 1, 0, b"")))
        self.assertFalse(verify(slot=cp.SCALAR.pack(0x2080, 1, 0, b"")))

    def test_enemy_fraction_and_cross_map_registration(self):
        def signed(payload):
            return payload + struct.pack("<I", cp.checksum(payload))

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            pair = cp.Checkpoints(root, "A")
            slot = Progress(root / "B.osc")
            header = cp.HEADER.pack(b"OSP1", b"B", 10, 0, 0, 0, 0)
            entry = signed(header + struct.pack("<I", 1) + cp.SCALAR.pack(0x1084, 0, 0, b"\x05"))
            pair.outgoing.write_bytes(entry)
            pair.change_map("B", 11)
            self.assertFalse(pair.entry.exists())
            pair.outgoing.write_bytes(entry)
            pair.change_map("B", 10)
            self.assertEqual(pair.entry.read_bytes(), entry)
            self.assertIsNone(slot.save(root, "B"))
            self.assertIsNone(slot.resume(root / "new", "B"))
            self.assertEqual((root / "new/checkpoint-state.entry").read_bytes(), entry)
            for flags, memory in ((0x1208, 0), (0x1084, 1)):
                raw = signed(header + struct.pack("<I", 1) + cp.SCALAR.pack(flags, memory, 0, b""))
                self.assertFalse(cp.valid_entry(raw, "B"))
            row = b"CP1 B 12 1 2 3 4 5 6\n"
            base = cp.HEADER.pack(b"OSC3", b"B", 12, 0, 0, 0, 0)
            mob = cp.ENEMY.pack(17, 1, 2, 3, 5)
            dead = cp.ENEMY.pack(18, 1, 2, 0, 5)
            for second, ok in ((dead, True), (mob, False), (dead[:-1], False),
                               (cp.ENEMY.pack(18, 1, 2, 7, 5), False)):
                state = signed(base + struct.pack("<II", 0, 2) + mob + second)
                self.assertEqual(cp.validate(row, state, "B", 12), ok)
                pair.capture.write_bytes(row)
                pair.state.write_bytes(state)
                self.assertEqual(slot.save(root, "B"), 12 if ok else None)

    def test_four_seats_native_flags_and_torn_publication(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "campaign.osc")
            pair = cp.Checkpoints(root, "Water_10")
            row = b"CP2 Water_10 920 1 2 3 4 5 6 7 8 9 10 11 12\n"
            header = cp.HEADER.pack(b"OSC2", b"Water_10", 920, 1, 0, 3, 1)
            header += cp.ENTRY.pack(44, 2, 9) + struct.pack("<I", 2)
            flag = cp.SCALAR.pack(0x8084, 1, 3, b"\x08")
            counter = cp.SCALAR.pack(0x3208, 0, 0, b"\x03")

            def checked(payload):
                return payload + struct.pack("<I", cp.checksum(payload))

            state = checked(header + flag + counter)
            self.assertTrue(cp.validate(row, state, "Water_10", 920))
            self.assertFalse(cp.validate(row.replace(b"12", b"nan"), state, "Water_10", 920))
            self.assertFalse(cp.validate(row.replace(b"CP2", b"CP1"), state, "Water_10", 920))
            pair.capture.write_bytes(row)
            pair.state.write_bytes(state)
            self.assertEqual(slot.save(root, "Water_10"), 920)
            for bad in (b"", cp.SCALAR.pack(0x7084, 0, 0, b"x"),
                        cp.SCALAR.pack(0x5084, 0, 0, b"x"),
                        cp.SCALAR.pack(0x8084, 0, 3, b"\x10"),
                        cp.SCALAR.pack(0x1084, 0, 0, b"\x00\x01")):
                damaged = checked(header + bad + counter)
                self.assertFalse(cp.validate(row, damaged, "Water_10", 920))
                pair.state.write_bytes(damaged)
                self.assertIsNone(slot.save(root, "Water_10"))
            self.assertFalse(pair.prepare(919, fallback=slot))
            self.assertTrue(pair.prepare(930, fallback=slot))
            self.assertEqual(pair.restore.read_bytes(), row)
            self.assertEqual(pair.state.read_bytes(), state)
            pair.result.write_bytes(b"OK")
            self.assertTrue(pair.finish())
            publish(root, 910)
            self.assertIsNone(slot.save(root, "Water_10"))
            self.assertEqual(slot.resume(root, "Water_10"), 920)

    def test_map_revision_isolation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "campaign.json"
            path.write_bytes(b"{}")
            publish(root, 700)
            self.assertEqual(Progress.for_campaign(path, 1).save(root, "Water_10"), 700)
            self.assertIsNone(Progress.for_campaign(path, 3).resume(root / "next", "Water_10"))
            self.assertEqual(Progress.for_campaign(path, 1).resume(root / "again", "Water_10"), 700)

    def test_roundtrip(self):
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp)
            dst = src / "fresh"
            slot = Progress(src / "saves" / "Water_10.osc")
            row, state = publish(src, 920)
            self.assertEqual(slot.save(src, "Water_10"), 920)
            self.assertIsNone(slot.resume(dst, "Morb_00"))
            self.assertFalse(dst.exists())
            publish(src, 950)
            self.assertEqual(slot.save(src, "Water_10"), 950)
            self.assertEqual(slot.save(src, "Water_10"), 950)
            self.assertEqual(slot.resume(dst, "Water_10"), 950)
            slot.path.write_bytes(b"damaged")
            self.assertEqual(slot.resume(dst, "Water_10"), 920)
            self.assertEqual((dst / "restore.txt").read_bytes(), row)
            self.assertEqual((dst / "checkpoint.txt").read_bytes(), row)
            self.assertEqual((dst / "checkpoint-state.bin").read_bytes(), state)
            slot.backup.write_bytes(b"damaged")
            self.assertIsNone(slot.resume(src / "empty", "Water_10"))
            self.assertFalse((src / "empty").exists())

    def test_invalid_or_failed_publication(self):
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp)
            slot = Progress(src / "slot")
            _, state = publish(src, 920)
            self.assertEqual(slot.save(src, "Water_10"), 920)
            publish(src, 930)
            fresh = (src / "checkpoint-state.bin").read_bytes()
            damaged = fresh[:-1] + bytes([fresh[-1] ^ 1])
            for bad in (state, fresh[:-1], fresh + b"\0", damaged):
                (src / "checkpoint-state.bin").write_bytes(bad)
                self.assertIsNone(slot.save(src, "Water_10"))
            row, _ = publish(src, 930)
            (src / "checkpoint.txt").write_bytes(row.replace(b"1.5", b"nan"))
            self.assertIsNone(slot.save(src, "Water_10"))
            publish(src, 930)
            with patch("os.replace", side_effect=OSError("disk")):
                with self.assertRaises(OSError):
                    slot.save(src, "Water_10")
            self.assertEqual(slot.resume(src / "fresh", "Water_10"), 920)


if __name__ == "__main__":
    unittest.main()
