"""Native checkpoint boundary and same-folder engine restart tests."""
import asyncio
from functools import partial
import hashlib
import json
import os
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

if __package__:
    from . import checkpoints as cp, host
    from .campaign import Campaign
    from .client import Client
else:
    import checkpoints as cp
    import host
    from campaign import Campaign
    from client import Client

RECORD = b"CP1 Morb_00 90 1 2.5 3 -0.5 1e-2 2\r\n"


def sidecar(level=b"Morb_00", tick=90, count=1):
    raw = struct.pack("<4s32sIIIiI", b"OSC1", level, tick, 1, 0, 1, count)
    raw += struct.pack("<III", 42, 4, 99)
    return raw + struct.pack("<I", cp.checksum(raw))


def ledger(level=b"Morb_00", tick=120, ids=(14, 26), yellow=1):
    head = cp.HEADER.pack(b"OSL1", level, tick, len(ids)-1, 1, yellow, len(ids))
    body = head + b"".join(cp.ENTRY.pack(i, 2, 8) for i in ids)
    return body + struct.pack("<I", cp.checksum(body))


class Revisit(unittest.TestCase):
    def test_invalid_persistent_departure_never_advances_or_clears_the_current_visit(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            profile = root / "story.json"
            game = Campaign(profile, ("Morb_00", "Water_10"))
            pair = cp.Checkpoints(root, game.level, campaign_path=profile,
                                  campaign_id=game.campaign_id)
            pair.capture.write_bytes(RECORD)
            pair.state.write_bytes(sidecar())
            for broken in (ledger(tick=121), ledger(level=b"Other"), ledger()[:-1],
                           ledger(ids=(14, 14)), bytes(cp.MAX_LEDGER + 1)):
                pair.departure.write_bytes(broken)
                with self.assertRaises(ValueError):
                    pair.change_map("Water_10", 120)
                self.assertEqual(pair.level, "Morb_00")
                self.assertEqual(pair.capture.read_bytes(), RECORD)
                self.assertEqual(pair.state.read_bytes(), sidecar())
                self.assertEqual(pair.departure.read_bytes(), broken)

    def test_promoted_ledger_replays_once_after_interrupted_cleanup(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "story.json"
            levels = ("Morb_00", "Water_10")
            game = Campaign(path, levels)
            def open_visit():
                return cp.Checkpoints(root, game.level, campaign_path=path,
                                      campaign_id=game.campaign_id)
            pair = open_visit()
            pair.departure.write_bytes(ledger())
            entry = pair.change_map("Water_10", 120)
            game.advance("Water_10", prepare=partial(host.Progress.prepare_entry, entry,
                                                       checkpoints=pair))
            pending = pair.pending_ledger
            unlink = Path.unlink
            def interrupt(file, *args, **kwargs):
                if file == pending:
                    raise PermissionError("ledger promoted, cleanup interrupted")
                return unlink(file, *args, **kwargs)
            with patch.object(Path, "unlink", interrupt), self.assertRaises(PermissionError):
                pair.commit_departure()
            committed, = root.glob("*.osl")
            original = committed.read_bytes()
            self.assertTrue(pending.exists())
            self.assertEqual(open_visit().level, "Water_10")
            self.assertFalse(pending.exists())
            self.assertEqual(committed.read_bytes(), original)
            game.advance("Morb_00")
            self.assertEqual(open_visit().revisit.read_bytes(), ledger())

    def test_ledger_staging_failure_preserves_previous_visit_and_cannot_leak_entry(self):
        from .test_progress import world_snapshot
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "story.json"
            levels = ("Morb_00", "Water_10")
            game = Campaign(path, levels)
            def open_visit():
                return cp.Checkpoints(root, game.level, campaign_path=path,
                                      campaign_id=game.campaign_id)
            pair = open_visit()
            pair.departure.write_bytes(ledger())
            entry = pair.change_map("Water_10", 120)
            game.advance("Water_10", prepare=partial(host.Progress.prepare_entry, entry,
                                                       checkpoints=pair))
            pair.commit_departure()
            game.advance("Morb_00")
            pair = open_visit()
            self.assertEqual(pair.revisit.read_bytes(), ledger())
            old_json = path.read_bytes()
            old_slot, = root.glob("*.osl")
            old_ledger = old_slot.read_bytes()
            pair.departure.write_bytes(ledger(tick=200, ids=(14, 26, 77), yellow=2))
            pair.outgoing.write_bytes(world_snapshot("Water_10", 200, player=True, earned=True))
            entry = pair.change_map("Water_10", 200)
            with patch.object(cp, "replace_bytes", side_effect=OSError("pending ledger disk full")):
                with self.assertRaisesRegex(OSError, "pending ledger"):
                    game.advance("Water_10", prepare=partial(host.Progress.prepare_entry, entry,
                                                               checkpoints=pair))
            self.assertEqual(path.read_bytes(), old_json)
            self.assertEqual(old_slot.read_bytes(), old_ledger)
            self.assertEqual(Campaign(path, levels).level, "Morb_00")
            self.assertEqual(game.revision, 3)
            pair = open_visit()
            self.assertEqual(pair.revisit.read_bytes(), ledger())
            # Same next revision, new run with no unlock and no new pickups.
            pair.departure.write_bytes(ledger(tick=201))
            pair.outgoing.write_bytes(world_snapshot("Water_10", 201, player=True))
            retry = pair.change_map("Water_10", 201)
            game.advance("Water_10", prepare=partial(host.Progress.prepare_entry, retry,
                                                       checkpoints=pair))
            open_visit()
            self.assertEqual(host.Progress.for_campaign(path, 4).entry.read_bytes(), retry)
            game.advance("Morb_00")
            self.assertEqual(open_visit().revisit.read_bytes(), ledger(tick=201))

    def test_story_ledger_recovery_and_retry_are_bound_to_the_confirmed_visit(self):
        for outcome in ("restart", "failed_promotion", "retry_empty", "retry_changed", "corrupt"):
            with self.subTest(outcome=outcome), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                profile = root / "story.json"
                levels = ("Morb_00", "Water_10")
                game = Campaign(profile, levels)

                def open_host(name):
                    folder = root / name
                    folder.mkdir()
                    state = Campaign(profile, levels)
                    return cp.Checkpoints(folder, state.level, campaign_path=profile,
                                          campaign_id=state.campaign_id)

                def depart(pair, delta):
                    if delta:
                        pair.departure.write_bytes(delta)
                    entry = pair.change_map("Water_10", 120)
                    game.advance("Water_10", prepare=partial(host.Progress.prepare_entry, entry,
                                                              checkpoints=pair))

                pair = open_host("initial")
                expected = ledger()
                if outcome.startswith("retry"):
                    replace = os.replace
                    def interrupt(src, dst):
                        if dst == profile:
                            raise PermissionError("interrupted JSON write")
                        replace(src, dst)
                    with patch("os.replace", side_effect=interrupt), self.assertRaises(PermissionError):
                        depart(pair, expected)
                    self.assertTrue(pair.pending_ledger.exists())
                    with self.assertRaisesRegex(ValueError, "Uncommitted"):
                        pair.commit_departure()
                    pair = open_host("retry")
                    self.assertEqual(pair.level, "Morb_00")
                    self.assertFalse(pair.revisit.exists())
                    expected = None if outcome == "retry_empty" else ledger(ids=(15, 27))
                depart(pair, expected)
                if outcome == "failed_promotion":
                    with patch("os.replace", side_effect=PermissionError("busy")), self.assertRaises(PermissionError):
                        pair.commit_departure()
                    self.assertTrue(pair.pending_ledger.exists())
                if outcome == "corrupt":
                    pair.pending_ledger.write_bytes(b"truncated")
                    with self.assertRaisesRegex(ValueError, "Invalid pending"):
                        open_host("corrupt")
                    self.assertFalse(list(root.glob("*.osl")))
                    continue
                # Restart between campaign publication and the periodic save.
                confirmed = open_host("recovery")
                self.assertEqual(confirmed.level, "Water_10")
                self.assertFalse(list(root.glob("*.osl.pending")))
                game.advance("Morb_00")
                revisit = open_host("revisit")
                self.assertEqual(revisit.revisit.read_bytes() if revisit.revisit.exists() else None,
                                 expected)
                if expected:
                    prior = profile.read_bytes()
                    with self.assertRaisesRegex(ValueError, "lose committed"):
                        depart(revisit, ledger(ids=(99,), yellow=-1))
                    self.assertEqual(profile.read_bytes(), prior)

    def test_only_confirmed_bundles_can_exceed_the_actor_count(self):
        for level, uid in ((b"Bast_09", 14), (b"Bast_10", 57)):
            raw = ledger(level, ids=(uid, 99), yellow=5)
            self.assertTrue(cp.ledger_items(raw, level.decode().lower()))
            for wrong in (ledger(level, ids=(uid + 1, 99), yellow=5),
                          ledger(level, ids=(uid, 99), yellow=6),
                          ledger(level, ids=(uid, 99), yellow=1),
                          ledger(level, ids=(uid,), yellow=5)):
                self.assertIsNone(cp.ledger_items(wrong, level.decode()))
        self.assertIsNone(cp.ledger_items(ledger(ids=(14, 99), yellow=5), "Morb_00"))

    def test_confirmed_departure_survives_restart_but_never_campaign_recreation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "host.json"
            maps = ["Morb_00", "Water_10"]
            campaign = Campaign(path, maps)
            def open_visit(name, game):
                folder = root / name
                folder.mkdir()
                return cp.Checkpoints(folder, game.level, campaign_path=path,
                                      campaign_id=game.campaign_id)
            pair = open_visit("one", campaign)
            pair.departure.write_bytes(ledger())
            pair.change_map("Water_10", 120)
            self.assertFalse(pair.revisit.exists())
            self.assertFalse(open_visit("unconfirmed", Campaign(path, maps)).revisit.exists())
            campaign.advance("Water_10")
            pair.commit_departure()
            campaign.advance("Morb_00")
            again = open_visit("restart", Campaign(path, maps))
            self.assertEqual(again.revisit.read_bytes(), ledger())
            self.assertFalse(again.prepare(999))
            self.assertEqual(again.revisit.read_bytes(), ledger())
            self.assertFalse(again.restore.exists())
            again.departure.write_bytes(ledger(ids=(26,), yellow=-1))
            again.change_map("Water_10", 120)
            with self.assertRaises(ValueError):
                again.commit_departure()
            self.assertEqual(open_visit("unchanged", campaign).revisit.read_bytes(), ledger())
            path.unlink()
            new = Campaign(path, maps)
            self.assertNotEqual(new.campaign_id, campaign.campaign_id)
            self.assertFalse(open_visit("recreated", new).revisit.exists())
            [saved] = root.glob("*.osl")
            saved.write_bytes(saved.read_bytes()[:-1])
            self.assertFalse(open_visit("corrupt", campaign).revisit.exists())

    def test_temporary_visit_accepts_only_complete_matching_ledger(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for raw in (ledger(tick=121), ledger(level=b"Other"), ledger()[:-1],
                        ledger(ids=(14, 14)), ledger(yellow=2), sidecar(), ledger()):
                pair = cp.Checkpoints(root, "Morb_00")
                pair.departure.write_bytes(raw)
                pair.change_map("Water_10", 120)
                pair.commit_departure()
                pair.change_map("Morb_00", 180)
                self.assertEqual(pair.revisit.exists(), raw == ledger())
                self.assertFalse(pair.restore.exists())


class GuardianMasks(unittest.TestCase):
    scenes = (("Poloc_10", 1112), ("Poloc_20", 1113), ("Poloc_30", 1114), ("Poloc_40", 1115))

    def capture(self, pair, tick, keys):
        from .test_progress import world_snapshot
        row = f"CP1 {pair.level} {tick} 1 2 3 4 5 6\n".encode()
        state = world_snapshot(pair.level, tick, keys=keys)
        self.assertTrue(cp.validate(row, state, pair.level, tick))
        pair.capture.write_bytes(row)
        pair.state.write_bytes(state)
        return state

    def test_only_the_configured_poloc_key_is_local_and_no_visit_forces_it(self):
        from .test_progress import world_snapshot
        all_keys = (1110, 1111, 1112, 1113, 1114, 1115, 1116, 1117, 1159, 1189)
        for scene, key in self.scenes:
            with self.subTest(scene=scene), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                state = world_snapshot(scene, 1, keys=all_keys)
                self.assertEqual(cp.local_awards(scene.upper(), state), {key})
                self.assertEqual(cp.registered_awards(state), {1112, 1113, 1114, 1115})
                pair = cp.Checkpoints(root, scene)
                slot = host.Progress(root / "visit.osc")
                # The scene may be entered or left before any mask has been observed.
                self.capture(pair, 2, (1117, 1159))
                self.assertEqual(slot.save(root, scene), 2)
                self.assertFalse(slot.earned.exists())
                outgoing = world_snapshot("Raycap", 3, player=True)
                pair.outgoing.write_bytes(outgoing)
                self.assertEqual(pair.change_map("Raycap", 3, fallback=slot), outgoing)
                self.assertEqual(pair.entry.read_bytes(), outgoing)

    def test_earned_mask_survives_wipe_and_departure_without_invalidating_earlier_save(self):
        from .test_progress import world_snapshot
        for scene, key in self.scenes:
            with self.subTest(scene=scene), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                profile = root / "story.json"
                game = Campaign(profile, (scene, "Raycap"), scene)
                pair = cp.Checkpoints(root, scene, campaign_path=profile, campaign_id=game.campaign_id)
                slot = host.Progress.for_campaign(profile, game.revision)
                before = self.capture(pair, 10, (1095,))
                self.assertEqual(slot.save(root, scene), 10)
                earned = self.capture(pair, 20, (1095, key))
                self.assertEqual(slot.save(root, scene), 20)
                self.capture(pair, 30, (1095,))
                self.assertIsNone(slot.save(root, scene))
                slot.path.write_bytes(b"torn")
                # The pre-award generation is still valid at its original boundary.
                self.assertEqual(slot.candidate(scene, 19)[2], before)
                self.assertEqual(host.recovery_report(profile)["selected"], "earned")
                self.assertTrue(pair.prepare(31, fallback=slot))
                self.assertEqual(pair.state.read_bytes(), earned)
                pair.result.write_bytes(b"OK\n")
                self.assertTrue(pair.finish())
                pair.state.unlink()
                pair.outgoing.write_bytes(world_snapshot("Raycap", 40, player=True, keys=(1095,)))
                with self.assertRaisesRegex(ValueError, "earned power"):
                    pair.change_map("Raycap", 40, fallback=slot)
                self.assertEqual(pair.level, scene)
                valid = world_snapshot("Raycap", 40, player=True, keys=(1095, key))
                pair.outgoing.write_bytes(valid)
                self.assertEqual(pair.change_map("Raycap", 40, fallback=slot), valid)

    def test_mask_first_seen_on_exit_protects_committed_entry_progress_and_recovery(self):
        from .test_progress import world_snapshot
        for scene, key in self.scenes:
            with self.subTest(scene=scene), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                profile = root / "story.json"
                game = Campaign(profile, (scene, "Raycap", "Mapmonde"), scene)
                pair = cp.Checkpoints(root, scene, campaign_path=profile, campaign_id=game.campaign_id)
                others = (840, 1095) + tuple(k for _, k in self.scenes if k != key)
                owned = others + (key,)
                # No position checkpoint in the movie. Commit the actual outgoing
                # OSP2 via the host's campaign path, then reopen in fresh scratch.
                entry = world_snapshot("Raycap", 40, player=True, keys=owned)
                pair.outgoing.write_bytes(entry)
                transfer = pair.change_map("Raycap", 40, require_world=True)
                game.advance("Raycap", prepare=host.Progress.prepare_transfer(transfer, checkpoints=pair))
                slot = host.Progress.for_campaign(profile, game.revision)
                slot.entry.unlink()
                self.assertEqual(host.recovery_report(profile)["entry"], "reserve")
                fresh = cp.Checkpoints(root / "fresh", game.level, campaign_path=profile,
                                       campaign_id=game.campaign_id)
                self.assertIsNone(fresh.request_resume(slot))
                self.assertEqual(fresh.entry.read_bytes(), entry)
                self.capture(fresh, 50, others)
                self.assertIsNone(slot.save(fresh.capture.parent, game.level))
                self.assertFalse(slot.path.exists())
                valid = self.capture(fresh, 60, owned)
                self.assertEqual(slot.save(fresh.capture.parent, game.level), 60)
                # A newer, correctly sealed pre-guard primary loses just this mask.
                stale = self.capture(fresh, 70, others)
                body = fresh.capture.read_bytes() + stale
                slot.backup.write_bytes(slot.path.read_bytes())
                slot.path.write_bytes(hashlib.sha256(body).digest() + body)
                self.assertEqual(host.recovery_report(profile)["selected"], "backup")
                reopened = host.Progress.for_campaign(profile, game.revision)
                self.assertEqual(fresh.request_resume(reopened), 60)
                self.assertEqual(fresh.state.read_bytes(), valid)
                fresh.outgoing.write_bytes(world_snapshot("Mapmonde", 80, player=True, keys=others))
                with self.assertRaisesRegex(ValueError, "earned power"):
                    fresh.change_map("Mapmonde", 80, fallback=reopened)
                self.assertEqual(fresh.entry.read_bytes(), entry)
                onward = world_snapshot("Mapmonde", 80, player=True, keys=owned)
                fresh.outgoing.write_bytes(onward)
                self.assertEqual(fresh.change_map("Mapmonde", 80, fallback=reopened), onward)


class Boundary(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.pair = cp.Checkpoints(self.folder, "Morb_00")
        self.pair.capture.write_bytes(RECORD)
        self.pair.state.write_bytes(sidecar())

    def test_repeated_wipes(self):
        self.assertEqual(cp.checksum(b"hello"), 0x4f9f2cab)
        for boundary in (120, 420):
            self.assertTrue(self.pair.prepare(boundary))
            self.assertEqual(self.pair.restore.read_bytes(), RECORD)
            self.pair.result.write_bytes(b"OK\r\n")
            self.assertTrue(self.pair.finish())
            self.assertFalse(self.pair.restore.exists())

    def test_map_or_session_change_forgets_checkpoint(self):
        self.assertTrue(self.pair.prepare(120))
        self.pair.change_map("Other_00")
        self.assertEqual(list(self.folder.iterdir()), [])
        self.pair.capture.write_bytes(RECORD)
        self.pair.state.write_bytes(sidecar())
        new = cp.Checkpoints(self.folder, "Morb_00")
        self.assertFalse(new.prepare(120))

    def test_missing_or_failed_confirmation(self):
        for result in (None, b"FAIL\n"):
            self.pair.capture.write_bytes(RECORD)
            self.pair.state.write_bytes(sidecar())
            self.assertTrue(self.pair.prepare(120))
            if result:
                self.pair.result.write_bytes(result)
            self.assertFalse(self.pair.finish())
            self.assertFalse(self.pair.prepare(240))

    def test_reject_incomplete_or_stale_pair(self):
        for state in (None, sidecar()[:-1], sidecar()+b"x", sidecar(tick=87),
                      sidecar(level=b"Morb_01"), sidecar(count=2), bytes(8000),
                      sidecar()[:-4]+bytes(4)):
            self.pair.capture.write_bytes(RECORD)
            self.pair.state.unlink(missing_ok=True)
            if state is not None:
                self.pair.state.write_bytes(state)
            self.pair.restore.write_bytes(b"old")
            self.assertFalse(self.pair.prepare(120))
            self.assertFalse(self.pair.restore.exists())

    def test_ledger_bounds_even_with_correct_checksum(self):
        for lums, yellow, ids in ((2, 0, [1]), (0, 1001, []), (1, 0, [1, 1]),
                                  (1, 0, [0]), (1, 0, [65537])):
            raw = cp.HEADER.pack(b"OSC1", b"Morb_00", 90, lums, 0, yellow, len(ids))
            raw += b"".join(cp.ENTRY.pack(i, 0, 0) for i in ids)
            state = raw + struct.pack("<I", cp.checksum(raw))
            self.assertFalse(cp.validate(RECORD, state, "Morb_00", 120))

    def test_reject_bad_record(self):
        for record in (RECORD.replace(b"1e-2", b"1e999"), RECORD.replace(b"1e-2", b"NaN"),
                       RECORD.replace(b"1e-2", b"1000001"), RECORD[:-2], RECORD+RECORD,
                       RECORD.replace(b"Morb_00", b"Morb_01"), b"0"*513):
            self.pair.capture.write_bytes(record)
            self.pair.state.write_bytes(sidecar())
            self.assertFalse(self.pair.prepare(120))
        self.assertFalse(cp.validate(RECORD, sidecar(), "Morb_00", 89))


@unittest.skipUnless(os.name == "nt", "Windows launcher")
class WipeLauncher(unittest.IsolatedAsyncioTestCase):
    async def test_supervisor_restores_only_after_wipe(self):
        # A controlled subprocess stands in for the engine. The real supervisor
        # and its transient environment must perform two clean restart cycles.
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            box = root / "data"
            box.mkdir()
            exe = root / "patched/build/Release/Rayman2.exe"
            exe.parent.mkdir(parents=True)
            exe.touch()
            for name in ("Morb_00", "Other"):
                (root / "Data/World/Levels" / name).mkdir(parents=True)
            (root / "patched/local.json").write_text(json.dumps({"gog": str(root / "test.exe")}))
            code = """
from pathlib import Path
import os
folder = Path(os.environ["OSO_DIR"])
assert os.environ["OSO_EXPECT_MAP"] == "Morb_00"
base = int(os.getenv("OSO_TICK_BASE", "0"))
tick = base + 120
with (folder/"world.txt").open("ab") as out:
    out.write(b"STATE %d 1 2 3 1 4 5 6\\nWORLD %d 4 5 0 0\\n" % (tick, tick))
if base == 0:
    assert not (folder/"restore.txt").exists()
    (folder/"checkpoint.txt").write_bytes(RECORD)
    (folder/"checkpoint-state.bin").write_bytes(STATE)
    (folder/"wipe.txt").write_text("120")
    (folder/"transition.txt").write_text("120 Other")
    (folder/"transition-entry.txt").write_text("120 1 2 3")
    (folder/"campaign-complete.txt").write_text("120 Morb_00 7\\n")
    (folder/"collectibles.exit").write_bytes(LEDGER)
    (folder/"checkpoint-state.exit").write_bytes(ENTRY)
else:
    assert not os.getenv("OSO_TEST_CHECKPOINT")
    assert not (folder/"transition.txt").exists()
    for path in ("transition-entry.txt", "campaign-complete.txt", "collectibles.exit",
                 "checkpoint-state.exit", "collectibles.entry", "checkpoint-state.entry"):
        assert not (folder/path).exists()
    assert (folder/"restore.txt").read_bytes() == RECORD
    (folder/"restore-result.txt").write_text("OK")
    if base == 120:
        (folder/"wipe.txt").write_text("240")
    else:
        assert base == 240
        (folder/"restored-twice").touch()
"""
            entry = cp.HEADER.pack(b"OSP1", b"Other", 120, 0, 0, 0, 0)
            entry += struct.pack("<I", 1) + cp.SCALAR.pack(0x1084, 0, 0, b"\x05")
            entry += struct.pack("<I", cp.checksum(entry))
            (root/"runtime.py").write_text("RECORD=%r\nSTATE=%r\nLEDGER=%r\nENTRY=%r\n" %
                                          (RECORD, sidecar(), ledger(), entry) + code)
            # A bounded session with an ephemeral loopback port. Persistent
            # supplies the ready callback, but session() runs just once.
            args = SimpleNamespace(bind="127.0.0.1", port=0, players=2,
                                   frames=500, persistent=True, campaign=root / "host.json",
                                   rules=host.ROOT / "campaign/reviewed.rules")
            async def run():
                peers = []
                task = asyncio.create_task(host.session(box, args, asyncio.Event()))
                try:
                    while not args.port:
                        if task.done():
                            await task
                            self.fail("Supervisor exited before ready")
                        await asyncio.sleep(.01)
                    for _ in range(2):
                        peer = await Client.connect("127.0.0.1:%d" % args.port)
                        peers.append(peer)
                        await peer.send(0)
                    for tick in (120, 240, 360):
                        for peer in peers:
                            self.assertEqual(await peer.receive(), "STATE %d 1 2 3 1 4 5 6" % tick)
                            self.assertEqual(await peer.receive(), "WORLD %d 4 5 0 0" % tick)
                    await task
                finally:
                    task.cancel()
                    await asyncio.gather(task, return_exceptions=True)
                    for peer in peers:
                        await peer.close()

            with patch.object(host, "ROOT", root), \
                 patch.dict(os.environ, OSO_TICK_BASE="999", OSO_TEST_CHECKPOINT="1"):
                await asyncio.wait_for(run(), 15)
            self.assertTrue((box/"restored-twice").exists())
            self.assertFalse((box/"restore.txt").exists())
            game = Campaign(args.campaign, ["Morb_00", "Other"])
            self.assertEqual((game.level, game.revision), ("Morb_00", 1))
            self.assertFalse((root / "host.json.complete.json").exists())
            self.assertFalse(list(root.glob("*.osl")))


if __name__ == "__main__":
    unittest.main(verbosity=2)

