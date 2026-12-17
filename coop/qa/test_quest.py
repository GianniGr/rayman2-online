"""Offline Clark loop checkpoint and transfer regressions."""
from pathlib import Path
import tempfile
import unittest

from net import checkpoints as cp
from net.campaign import Campaign
from net.host import recovery_report
from net.progress import Progress
from net.test_generated_lums import fixture
from net.test_progress import world_snapshot


LOCAL = {"Rodeo_40": {1101, 1102, 1171, 1172}, "Ski_10": {966, 1122, 1123},
         "Vulca_20": {1120}}
ALL = set.union(*LOCAL.values())
REVERSIBLE = {955, 956, 957, 958, 959, 962, 963, 994, 1023, 1133, *range(1174, 1186)}


def snapshot(level, tick, keys=(), *, entry=False):
    return fixture(b"OSP2" if entry else b"OSC5", keys=keys, level=level, tick=tick)


def capture(pair, tick, keys):
    row = f"CP1 {pair.level} {tick} 1 2 3 4 5 6\n".encode()
    state = snapshot(pair.level, tick, keys)
    pair.capture.write_bytes(row)
    pair.state.write_bytes(state)
    return state


class ClarkLoop(unittest.TestCase):
    def test_sources_only_and_no_unrelated_or_implicit_grants(self):
        self.assertFalse(cp.registered_awards(world_snapshot("Vulca_20", 1)))
        self.assertEqual(cp.registered_awards(world_snapshot("Vulca_20", 1, keys=ALL)), ALL)
        self.assertEqual({name: keys & ALL for name, keys in cp.LOCAL_AWARDS.items() if keys & ALL},
                         {name.lower(): keys for name, keys in LOCAL.items()})
        self.assertTrue(REVERSIBLE.isdisjoint(cp.PERMANENT_KEYS))
        for level in (*LOCAL, "Mapmonde", "Nego_10", "Chase_10", "Earth_10", "Vulca_10"):
            with self.subTest(level=level):
                local = LOCAL.get(level, set())
                seen = snapshot(level, 1, ALL | REVERSIBLE | {965, 976, 1119, 1121, 1189})
                self.assertEqual(cp.local_awards(level.upper(), seen), local)
                entry = snapshot(level, 1, entry=True)
                self.assertTrue(cp.retains_progress(level, snapshot(level, 2, local), entry, seen))
                self.assertFalse(cp.local_awards(level, snapshot(level, 2)))
                self.assertIsNone(cp.registered_awards(fixture(b"OSC5", keys=ALL, level=level, cells=44)))
        for level, cage in (("Rodeo_40", 867), ("Ski_10", 849)):
            self.assertEqual(cp.local_awards(level, snapshot(level, 1, ALL | {cage})),
                             LOCAL[level] | {cage})

    def test_each_local_bit_guards_generations_wipe_and_departure(self):
        for level, awards in LOCAL.items():
            for key in awards:
                with self.subTest(level=level, key=key), tempfile.TemporaryDirectory() as tmp:
                    root = Path(tmp)
                    slot = Progress(root/"visit.osc")
                    pair = cp.Checkpoints(root, level)
                    earlier = capture(pair, 10, set())
                    self.assertEqual(slot.save(root, level), 10)
                    self.assertFalse(slot.earned.exists())
                    earned = capture(pair, 20, {key})
                    self.assertEqual(slot.save(root, level), 20)
                    capture(pair, 30, ALL - {key})
                    self.assertIsNone(slot.save(root, level))
                    slot.path.write_bytes(b"torn")
                    slot = Progress(slot.path)
                    self.assertEqual(slot.candidate(level, 19)[2], earlier)
                    self.assertTrue(pair.prepare(31, fallback=slot))
                    self.assertEqual(pair.state.read_bytes(), earned)
                    pair.result.write_bytes(b"OK\n")
                    self.assertTrue(pair.finish())
                    pair.state.unlink()
                    target = "Ski_10" if level == "Vulca_20" else "Mapmonde"
                    pair.outgoing.write_bytes(snapshot(target, 40, ALL - {key}, entry=True))
                    with self.assertRaisesRegex(ValueError, "earned power"):
                        pair.change_map(target, 40, fallback=slot)
                    self.assertEqual(pair.level, level)
                    transfer = snapshot(target, 40, {key}, entry=True)
                    pair.outgoing.write_bytes(transfer)
                    self.assertEqual(pair.change_map(target, 40, fallback=slot), transfer)

    def test_entry_only_ownership_and_valid_clears(self):
        level = "Mapmonde"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            pair = cp.Checkpoints(root, level)
            slot = Progress(root/"visit.osc")
            entry = snapshot(level, 1, ALL | REVERSIBLE, entry=True)
            pair.entry.write_bytes(entry)
            for key in ALL:
                capture(pair, 5, ALL - {key})
                self.assertIsNone(slot.save(root, level))
            self.assertFalse(pair.prepare(6, fallback=slot))
            self.assertEqual(pair.entry.read_bytes(), entry)
            capture(pair, 7, ALL)
            self.assertEqual(slot.save(root, level), 7)
            self.assertFalse(slot.earned.exists())
            for key in ALL:
                pair.outgoing.write_bytes(snapshot("Ski_10", 8, ALL - {key}, entry=True))
                with self.assertRaisesRegex(ValueError, "earned power"):
                    pair.change_map("Ski_10", 8, fallback=slot)

    def test_native_rejection_and_disjoint_branches(self):
        level = "Rodeo_40"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            pair = cp.Checkpoints(root, level)
            slot = Progress(root/"visit.osc")
            for tick in (10, 20):
                capture(pair, tick, {1171})
                self.assertEqual(slot.save(root, level), tick)
            self.assertEqual(pair.request_resume(slot), 20)
            self.assertEqual(cp.registered_awards(pair.previous_state.read_bytes()), {1171})
            pair.result.write_bytes(b"PREVIOUS\n")
            self.assertTrue(pair.finish())
            self.assertEqual(slot.candidate(level, 21)[0], 10)
            other = Progress(root/"other.osc")
            capture(pair, 30, {1172})
            self.assertEqual(other.save(root, level), 30)
            slot.path.write_bytes(other.path.read_bytes())
            with self.assertRaisesRegex(ValueError, "Conflicting earned progress"):
                slot.choice(level, 31)

    def test_ordinary_ski_finish_and_alternate_hub_return(self):
        for level, target, keys in (("Ski_10", "Ski_60", {965}),
                                    ("Vulca_20", "Mapmonde", {966, 1122, 1119})):
            with self.subTest(level=level), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                pair = cp.Checkpoints(root, level)
                pair.entry.write_bytes(snapshot(level, 1, keys, entry=True))
                raw = snapshot(target, 2, keys, entry=True)
                pair.outgoing.write_bytes(raw)
                self.assertEqual(pair.change_map(target, 2, require_world=True), raw)
                self.assertEqual(cp.entry_awards(pair.entry, target), keys & ALL)

    def test_quick_exits_and_cold_branch_selection(self):
        # Synthetic transfers exercise conditional restart states, not
        # evidence that a specific path through the map was played.
        levels = ("Ski_10", "Rodeo_40", "Mapmonde", "Vulca_10", "Vulca_20",
                  "Rodeo_10", "Rodeo_60")
        route = (
            ("Mapmonde", {1101}, (60, 1, 1)),
            ("Ski_10", set(), None),
            ("Vulca_10", {966, 1122}, None),
            ("Vulca_20", set(), None),
            ("Mapmonde", set(), (135, 1, 2)),  # no cure
            ("Vulca_10", set(), None),
            ("Vulca_20", set(), None),
            ("Ski_10", {1120}, None),
            ("Mapmonde", {1123}, None),
            ("Rodeo_10", set(), None),
            ("Rodeo_40", set(), None),
            ("Mapmonde", {1102, 1171}, None),
            ("Rodeo_40", set(), None),
            ("Rodeo_60", {1172}, None),
        )
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            profile = root/"party.json"
            game = Campaign(profile, levels, "Rodeo_40", dedicated=True)
            pair = cp.Checkpoints(root/"scratch", game.level)
            slot = Progress.for_campaign(profile, game.revision)
            owned = {1095, 1112, 1143, 1008}
            for tick, (target, grant, incoming) in enumerate(route, 10):
                owned.update(grant)
                with self.subTest(target=target, tick=tick):
                    raw = snapshot(target, tick, owned, entry=True)
                    pair.outgoing.parent.mkdir(exist_ok=True)
                    pair.outgoing.write_bytes(raw)
                    transfer = pair.change_map(target, tick, fallback=slot, require_world=True)
                    self.assertTrue(game.advance(target, incoming, prepare=Progress.prepare_transfer(transfer)))
                    game = Campaign(profile, levels, dedicated=True)
                    slot = Progress.for_campaign(profile, game.revision)
                    slot.entry.unlink()
                    self.assertEqual(recovery_report(profile)["entry"], "reserve")
                    pair = cp.Checkpoints(root/f"restart-{tick}", target)
                    self.assertIsNone(pair.request_resume(slot))
                    self.assertEqual(pair.entry.read_bytes(), raw)
                    self.assertEqual(game.entry, incoming)
                    actual = cp.entry_awards(pair.entry, target)
                    self.assertEqual(actual, owned)
                    if target == "Ski_10":
                        self.assertIn(1101, actual)
                        self.assertEqual(1120 in actual and 1123 not in actual, tick == 17)
                    if target == "Rodeo_40":
                        self.assertIn(1123, actual)
                        self.assertEqual(1171 in actual, tick == 22)
                        self.assertNotIn(1172, actual)
            self.assertEqual(actual & ALL, ALL)


if __name__ == "__main__":
    unittest.main()
