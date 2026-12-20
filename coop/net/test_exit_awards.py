"""Offline relay stream -> native departure validation -> cold campaign entry."""
from pathlib import Path
import tempfile
import unittest

from . import checkpoints as cp, host, server
from .test_generated_lums import fixture
from .test_health_transfer import BLOCK, VECTOR, seal


def frame(tick, keys=None, yellow=-1):
    rows = [f"CREDIT {tick} {int(yellow > 0)} 0 {yellow}"]
    if keys is not None:
        words = [0] * 45
        for key in keys:
            words[(key - 1) // 32] |= 1 << ((key - 1) % 32)
        rows += [f"FLAGS {tick} 0 0 0 0 0 0 0", f"CELLS {tick} " + " ".join(map(str, words))]
    rows += [f"STATE {tick} 0 0 0 1 1 1 1", f"WORLD {tick} 27 1 0 0"]
    return ("\n".join(rows) + "\n").encode()


def osp3(target, keys):
    old = fixture(b"OSP2", keys=keys, level=target)
    return seal(b"OSP3" + old[4:-4] + VECTOR)


class ExitAwards(unittest.TestCase):
    def visit(self, source, target, frames, base=0):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        root = Path(work.name)
        path = root / "story.json"
        game = host.Campaign(path, (source, target), source)
        route = host.Route(game)
        checks = cp.Checkpoints(root, source, campaign_path=path, campaign_id=game.campaign_id)
        stream = server.Stream(root / "world.txt")
        stream.path.write_bytes(frame(1, ()) + frames)
        for row in stream.poll():
            route.observe(*row)
        self.assertTrue(stream.at_end() and route.registered_world)
        (root / "transition.txt").write_text(f"90 {target}\n")
        (root / "exit-proof.txt").write_text(f"90 {source} {target} 0\n")
        options = dict(**route.departure_options(base),
                       fallback=host.Progress.for_campaign(path, game.revision), health_epoch=BLOCK.epoch)
        self.assertEqual(host.next_map(root, route), 90)
        return path, route, checks, options

    def test_published_after_last_save_cannot_disappear(self):
        for source, target, key in (("Poloc_10", "Raycap", 1112), ("Poloc_20", "Raycap", 1113),
                                    ("Poloc_30", "Raycap", 1114), ("Poloc_40", "Raycap", 1115),
                                    ("GLob_10", "GLob_20", 1143), ("Learn_10", "Learn_30", 840),
                                    ("Nave_15", "Nave_20", 896)):
            with self.subTest(source=source):
                # The last ModeChangeLevel frame can close both registrations.
                path, route, checks, options = self.visit(source, target, frame(89, {key}) + frame(90))
                before = path.read_bytes()
                stale = osp3(target, {key - 1})
                self.assertTrue(cp.valid_entry(stale, target, 90, health_epoch=BLOCK.epoch))
                checks.outgoing.write_bytes(stale)
                with self.assertRaisesRegex(ValueError, "published.*" + str(key)):
                    checks.change_map(target, 90, **options)
                self.assertEqual(checks.level, source)
                self.assertEqual(checks.outgoing.read_bytes(), stale)
                self.assertEqual(path.read_bytes(), before)
                self.assertIsNone(checks.staged)

    def test_equal_credit_substitution_on_exit_tick(self):
        # Two different one-unit actors: Learn_10 #22 owns 1397, #23 owns 1396.
        path, route, checks, options = self.visit("Learn_10", "Learn_30", frame(90, {1397}, 1))
        ledger = fixture(b"OSL2", [((23, 9, 19), 1)], level="Learn_10", remaining=4)
        checks.departure.write_bytes(ledger)
        checks.outgoing.write_bytes(osp3(route.level, {1396}))
        with self.assertRaisesRegex(ValueError, "published.*1397"):
            checks.change_map(route.level, 90, **options)
        self.assertEqual(checks.departure.read_bytes(), ledger)

    def test_exact_native_transfer_and_late_writes_survive_cold_resume(self):
        # Globox's shot key is independent of clearable grille 958. Its
        # closing message may add 978 after the last host publication.
        path, route, checks, options = self.visit("GLob_10", "GLob_20",
                                                 frame(89, {958, 1143}) + frame(90))
        expected = osp3(route.level, {1143, 978})
        checks.outgoing.write_bytes(expected)
        accepted = checks.change_map(route.level, 90, **options)
        route.prepare_entry = host.Progress.prepare_transfer(accepted, checkpoints=checks)
        route.observe(b"STATE", 91, b"STATE 91 0 0 0 1 1 1 1\n")
        route.observe(b"WORLD", 91, b"WORLD 91 27 1 0 0\n")
        self.assertIsNone(route.departure_options(90)["published_cells"])
        cold = host.Campaign(path, ("GLob_10", "GLob_20"))
        self.assertEqual(cold.level, "GLob_20")
        slot = host.Progress.for_campaign(path, cold.revision)
        slot.entry.unlink()
        fresh = cp.Checkpoints(path.parent / "cold", cold.level)
        self.assertIsNone(fresh.request_resume(slot))
        self.assertEqual(fresh.entry.read_bytes(), expected)

    def test_no_inference_from_pre_wipe_stale_or_unpaired_rows(self):
        incomplete = frame(90, {1115}).replace(b"FLAGS 90", b"FLAGS 89")
        for frames, base in ((frame(89, {1115}) + frame(90), 89),
                             (frame(88, {1115}) + frame(90), 0), (incomplete, 0),
                             (frame(90, {1114, 962, 963}), 0)):
            with self.subTest(base=base, rows=frames):
                _, route, checks, options = self.visit("Poloc_40", "Raycap", frames, base)
                expected = osp3(route.level, ())
                checks.outgoing.write_bytes(expected)
                self.assertEqual(checks.change_map(route.level, 90, **options), expected)
