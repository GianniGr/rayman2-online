"""Synthetic Bonux clocks, peer echoes, AI and transfer receipts. No engine."""
import asyncio
from copy import deepcopy
import json
from pathlib import Path
import shutil
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import bonus_finish as bonus
from qa.checkpoint_live import world_fields


START, WIN, READY, REPLAY = 775, 1175, 1250, 1865
RESET, RUN, FINISH = REPLAY+1, 1917, 2330
MENU, RELEASE, CHOICE, EXIT = 2390, 2400, 2416, 2440
BASE = 1 << 31  # unrelated key in the same word
OWNERS = (11, 22, 33, 44)


def local(t):
    return t+7 if t < RESET else t-RESET+1


def controls():
    keys = dict.fromkeys(range(EXIT+1), 0)
    for t, key, count in ((51, 32, 8), (REPLAY, 32, 1), (RUN, 32, 12),
                          (MENU, 4096, 10), (CHOICE, 2, 8), (EXIT, 32, 1)):
        keys.update(dict.fromkeys(range(t, t+count), key))
    for begin, marker in ((START, WIN), (RUN+12, FINISH)):
        for t in range(begin, marker):
            keys[t] = (8, 4)[(t-begin)//3 % 2]
    return keys


def snapshot(t, keys, award, reload=False):
    hub = reload or t > EXIT
    hp = 0 if hub else 28 if not award and t >= RESET else 12
    maximum = 0 if hub else 30
    main = 0 if hub else 12 if t == 1 else 3
    x = 0 if hub else max(0, min(t, WIN)-START) / 5 if t < RESET else max(0, min(t, FINISH)-RUN) / 5
    k = 0 if hub else keys[t]
    parts = dict(ACTIVE="15", LIFE="0", SCENE="0", EGATE="0", STATE=f"{x} 1 1 1 5 6 7",
                 EXTRA=f"12 1 2 3 {hp} {maximum} 4 5 6 {hp} {maximum}", KEYS=f"{k} 0 0 0",
                 WORLD=f"{main} {hp} 0 0")
    parts = {k: v.split() for k, v in parts.items()}
    if hub or t not in (REPLAY, EXIT):
        parts["CELLS"] = [str(BASE)]*45
        parts["CELLS"][30] = str(BASE | (6 if award and (hub or t >= WIN) else 0))
    parts["WORLD"] = parts.pop("WORLD")
    return [t, "Mapmonde$0$0" if hub else "Bonux", EXIT+1 if hub and not reload else 1,
            15, OWNERS, parts]


def traces(folder, keys, award):
    edges = [(1, "12 2 11 1 1 3"), (1, "12 2 11 0 1 2"), (2, "12 2 11 1 3 2"),
             (51, "12 2 11 0 2 3"), (START, "12 2 11 0 3 4"), (START+43, "13 10 12 0 1 4"),
             (WIN, "12 2 11 0 4 12"), (WIN+5, "12 2 11 0 12 9"), (WIN+10, "12 2 11 0 9 6"),
             (WIN+20, f"12 2 11 0 6 {8 if award else 7}"), (WIN+40, f"12 2 11 0 {8 if award else 7} 6"),
             (READY, "12 2 11 0 6 5"), (RESET, "12 2 11 1 1 3"), (RESET, "12 2 11 0 1 2"),
             (RESET+1, "12 2 11 1 3 2"), (RUN, "12 2 11 0 2 11"), (RUN, "12 2 11 0 11 4"),
             (RUN+43, "13 10 12 0 1 4"), (FINISH, "12 2 11 0 4 5"), (MENU, "12 2 11 0 5 14"),
             (MENU, "12 2 11 1 2 1"), (RELEASE, "12 2 11 0 14 13"), (EXIT, "12 2 11 0 13 10")]
    src = folder/"1.trace"
    src.write_text("VISIT 8 Bonux\n"+"".join(f"EDGE {local(t)} Bonux {s}\n" for t, s in edges)
                   +f"BOUNDARY {EXIT} EXIT mapmonde 0\n")
    events = [(1, "12 2 eProc_SetMainActor -1"), (51, "12 1 eCond_JustPressedBut 1"),
              (START, "12 1 eCond_PressedBut 1"), (REPLAY, "12 1 eCond_IsTimeElapsed 1"),
              (REPLAY, "12 1 eCond_JustPressedBut 1"),
              (REPLAY, "12 1 eProc_PlayerIsDead -1"), (RESET, "12 2 eProc_SetMainActor -1"),
              (RUN, "12 1 eCond_JustPressedBut 1"), (RUN, "12 1 eCond_PressedBut 1"),
              (MENU, "12 1 eCond_JustPressedBut 1"), (RELEASE-1, "12 1 eCond_PressedBut 1"),
              (RELEASE, "12 1 eCond_PressedBut 0"), (CHOICE, "12 2 eCond_JustPressedBut 1"),
              (EXIT, "12 1 eCond_JustPressedBut 1"), (EXIT, "12 1 eProc_SetHitPointsInit -1"),
              (EXIT, "12 1 eProc_ChangeMap -1")]
    for begin, marker in ((START, WIN), (RUN, FINISH)):
        for t in range(begin+44, marker):
            if keys[t] != keys[t-1]:
                events.extend([(t, "13 1 eCond_JustPressedBut 1"), (t, "13 1 eFunc_MinimumReal -1")])
        events.extend([(marker, "13 1 eProc_ChangeOneCustomBit -1"),
                       (marker, "12 1 eCond_IsCustomBitSet 1")])
    events.extend([(WIN, "12 1 eProc_SetBooleanInArray -1")]*2 if award else
                  [(WIN, "12 1 eProc_AddHitPoints -1")])
    src.with_suffix(".trace.ai").write_text("".join(
        f"Bonux {local(t)} {s}\n" for t, s in sorted(events, key=lambda e: e[0])))
    with src.with_suffix(".interaction.log").open("w") as stream:
        for t in range(1, EXIT+1):
            stream.write(f"LEVEL {t} {local(t)} Bonux\n")
    return src


def application(level, raw):
    fields = world_fields(raw)
    cells = " ".join(str(int.from_bytes(fields[f"42[{i}]"][-1], "little")) for i in range(45))
    return (f"ENTRY {level}\nFLAGS 1 0 0 0 0 0 0 0\nCELLS 1"+" 0"*45+
            f"\nAPPLIED 1\nFLAGS 2 0 0 0 0 0 0 0\nCELLS 2 {cells}\n")


def capture(root, award, existing=()):
    path = root/"campaign.json"
    game = Campaign(path, ["Bonux", "Mapmonde", "Learn_10"], "Learn_10" if award else "Bonux",
                    dedicated=True)
    entry = (80 if award else 0, 0, 0)
    if award:
        incoming = world_snapshot("Bonux", 340, player=True, keys=existing)
        game.advance("Bonux", entry, prepare=Progress.prepare_transfer(incoming))
        (root/"source").mkdir()
        for file in root.glob("campaign.json*"):
            shutil.copyfile(file, root/"source"/file.name)
    raw = world_snapshot("Mapmonde", EXIT, player=True, keys=(962, 963) if award else ())
    game.advance("Mapmonde", entry, prepare=Progress.prepare_transfer(raw))
    keys = controls()
    for reload in (False, True):
        run = root/("reload" if reload else "race")
        run.mkdir()
        if not reload:
            traces(run, keys, award)
            (run/"survey.log").write_text("SURVEY Bonux ENTRY\nHEALTH 3 1 0 12 30 30\n"
                                          "SURVEY Bonux DEPARTURE\nHEALTH 3 1 0 28 30 30\n")
        (run/"2.trace").write_text("VISIT 1 Mapmonde\n")
        (run/"checkpoint-state.entry").write_bytes(raw)
        start = application("Bonux", incoming) if award and not reload else ""
        (run/"entry-update.log").write_text(start+application("Mapmonde", raw))
        base = 0 if reload else EXIT
        with (run/"2.interaction.log").open("w") as clock, (run/"receipts.jsonl").open("w") as rows, \
                (run/"session.world.log").open("w") as host:
            for t in range(1, base+61):
                row = snapshot(t, keys, award, reload)
                if existing and not reload and t < WIN:
                    row[-1]["CELLS"][30] = str(BASE | sum(1 << ((k-1)%32) for k in existing))
                rows.write(json.dumps(row)+"\n")
                if t > base:
                    clock.write(f"LEVEL {t} {t-base} Mapmonde\n")
                host.write(f"OWNERS {t} 11 22 33 44\n")
                if t <= base:
                    host.write(f"MAXHP {t} {30 if t == 1 else 3} 30\n")
                del row[-1]["ACTIVE"]
                row[-1]["LIFE"] += ["0"]*4
                for kind, values in row[-1].items():
                    host.write(f"{kind} {t} {' '.join(values)}\n")


class SharedRace(unittest.TestCase):
    def test_pilot_follows_delayed_echoes_and_waits_for_native_results(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            trace = root/"live.trace"
            trace.touch()
            keys, commands, peers = {0: 0}, [0, 0, 0, 0], []
            arrival = None

            class Peer:
                token = "claimed"
                tick = 0
                pending = 0

                def __init__(self):
                    peers.append(self)
                    self.slot = len(peers)
                    self.writer = self

                def write(self, data):
                    self.subscribed = data

                async def drain(self):
                    pass

                close = drain

                async def send_extended(self, mask):
                    commands[self.slot-1] = mask

                async def snapshot(self):
                    nonlocal arrival
                    self.tick += 1
                    t = self.tick
                    if self.slot == 1:
                        keys[t], self.pending = self.pending, commands[0]
                        if t in (850, 930, 1730):
                            edge = {850: "4 12", 930: "6 5", 1730: "4 5"}[t]
                            with trace.open("a") as out:
                                out.write(f"EDGE {t} Bonux 12 2 11 0 {edge}\n")
                        if t > 1730 and keys[t] == 32 and not arrival:
                            arrival = t+1
                    if arrival and t >= arrival:
                        row = snapshot(t, keys, False, True)
                        row[2] = arrival
                        return row
                    return snapshot(t, keys, True)

            async def connect(*args, **kw):
                return Peer()

            with patch.object(bonus.MatrixClient, "connect", connect):
                asyncio.run(bonus.play(None, SimpleNamespace(port=1), root, False))
            self.assertEqual(len(peers), 4)
            self.assertTrue(all(b"CELLS\n" in peer.subscribed for peer in peers))
            presses = [(t, key) for t, key in keys.items() if key and key != keys[t-1]]
            other = [(t, key) for t, key in presses if key not in (4, 8)]
            self.assertEqual([k for _, k in other], [32, 32, 32, 4096, 2, 32])
            self.assertGreater(other[1][0], 930+540)
            self.assertGreater(other[3][0], 1730)
            for begin, marker in ((other[0][0], 850), (other[2][0], 1730)):
                moves = [k for t, k in presses if begin <= t <= marker and k in (4, 8)]
                self.assertGreater(len(moves), 20)
                self.assertEqual(moves, ([8, 4]*len(moves))[:len(moves)])

    def test_require_four_matching_parked_guests_and_owners(self):
        keys = controls()
        rows = [snapshot(1, keys, False) for _ in range(4)]
        probe = bonus.Probe()
        with self.assertRaisesRegex(ValueError, "Peer disagreement"):
            probe.observe(rows[:3])
        rows[-1][-1]["CELLS"][30] = "6"
        with self.assertRaisesRegex(ValueError, "Peer disagreement"):
            probe.observe(rows)
        for kind, index, value in (("ACTIVE", 0, "7"), ("LIFE", 0, "2"), ("KEYS", 2, "8"),
                                   ("EXTRA", 4, "11"), ("STATE", 4, "100"), ("WORLD", 0, "12")):
            probe = bonus.Probe()
            probe.accept(rows[0])
            row = snapshot(2, keys, False)
            row[-1][kind][index] = value
            with self.subTest(field=kind), self.assertRaises(ValueError):
                probe.accept(row)
        probe = bonus.Probe()
        probe.accept(rows[0])
        row = snapshot(2, keys, False)
        row[4] = (11, 22, 33, 55)
        with self.assertRaisesRegex(ValueError, "replaced"):
            probe.accept(row)

    def test_only_one_synchronized_guest_heal_on_replay(self):
        keys = controls()
        keys[RESET] = 32  # r12 still echoes Space at local frame 1
        probe = bonus.Probe()
        for t in range(1, REPLAY+1):
            probe.accept(snapshot(t, keys, False))
        for t, values in ((RESET, (28, 12, 28)), (RESET, (27,)*3), (RESET, (11,)*3),
                          (RESET+1, (12,)*3), (RESET+1, (30,)*3)):
            if t == RESET+1 and probe.rebuilt_at is None:
                probe.accept(snapshot(RESET, keys, False))
            row = snapshot(t, keys, False)
            parts = row[-1]
            parts["WORLD"][1], parts["EXTRA"][4], parts["EXTRA"][9] = map(str, values)
            with self.subTest(t=t, hp=values), self.assertRaisesRegex(ValueError, "guest HP"):
                # Invalid samples must each be tested against a clean prefix.
                deepcopy(probe).accept(row)
        probe.accept(snapshot(RESET+1, keys, False))
        self.assertEqual(probe.rebuilt_at, RESET)

    def test_direct_hp_path_does_not_claim_persistent_keys_or_hp(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            capture(root, False)
            report = bonus.audit(root)
            self.assertEqual(report["grant"], ("add",))
            self.assertEqual(report["persisted_new_keys"], [])
            self.assertEqual(report["hp_persistence"], "unproven")
            self.assertEqual(report["adult_hp"], {"ENTRY": 12, "DEPARTURE": 28})
            self.assertEqual(report["hp_change_through_replay"], 16)
            self.assertEqual(report["guest_hp"], (12,)*3)
            self.assertEqual(report["guest_hp_after_replay"], (28,)*3)
            self.assertEqual(report["guest_hp_change_tick"], RESET)
            self.assertEqual([lap["win"] for lap in report["laps"]], [WIN, FINISH])
            self.assertEqual(report["reset"], RESET)
            log = root/"race/session.world.log"
            log.write_text(log.read_text().replace(f"KEYS {CHOICE} 2 ", f"KEYS {CHOICE} 0 "))
            with self.assertRaisesRegex(ValueError, "Host and peers disagree"):
                bonus.audit(root)

    def test_keys_require_real_delta_bound_entry_and_fresh_application(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            capture(root, True)
            report = bonus.audit(root)
            self.assertEqual(report["persisted_new_keys"], [962, 963])
            self.assertIsNone(report["guest_hp_change_tick"])
            self.assertEqual(report["world_42_cell_30"], [BASE, BASE+6])
            for path, old, new in (("reload/entry-update.log", "APPLIED 1", "APPLIED 0"),
                                   ("race/entry-update.log", str(BASE+6), str(BASE)),
                                   ("reload/receipts.jsonl", str(BASE+6), str(BASE))):
                file = root/path
                original = file.read_text()
                file.write_text(original.replace(old, new))
                with self.subTest(path=path), self.assertRaises(ValueError):
                    bonus.audit(root)
                file.write_text(original)
            entry = Progress.for_campaign(root/"campaign.json", 3).entry
            entry.write_bytes(world_snapshot("Mapmonde", EXIT-1, player=True, keys=(962, 963)))
            with self.assertRaisesRegex(ValueError, "primary"):
                bonus.audit(root)

    def test_preexisting_key_not_credited_and_no_early_award(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            capture(root, True, existing=(962,))
            self.assertEqual(bonus.audit(root)["persisted_new_keys"], [963])
            for name in ("receipts.jsonl", "session.world.log"):
                file = root/"race"/name
                rows = file.read_text().splitlines()
                for i, line in enumerate(rows):
                    if line.startswith((f"[{WIN-1},", f"CELLS {WIN-1} ")):
                        rows[i] = line.replace(str(BASE+2), str(BASE+6))
                file.write_text("\n".join(rows)+"\n")
            with self.assertRaisesRegex(ValueError, "Premature"):
                bonus.audit(root)


class NativeProof(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        keys = controls()
        self.src = traces(Path(tmp.name), keys, False)
        self.probe = bonus.Probe()
        for t in range(1, EXIT+2):
            self.probe.accept(snapshot(t, keys, False))

    def test_reject_loss_fake_replay_missing_or_duplicate_award(self):
        for suffix, old, new in ((".trace", "0 4 12", "0 4 5"), (".trace", "0 2 11", "0 2 3"),
                                 (".trace", "EXIT mapmonde", "TEST_EXIT mapmonde"),
                                 (".trace", "13 10 12", "13 10 18"),
                                 (".trace.ai", f"{local(FINISH)} 12 1 eCond_IsCustomBitSet 1",
                                  f"{local(FINISH)} 12 1 eCond_IsCustomBitSet 0"),
                                 (".trace.ai", "PlayerIsDead", "PlayerIsDeadWithPlacement"),
                                 (".trace.ai", "IsTimeElapsed 1", "IsTimeElapsed 0"),
                                 (".trace.ai", "eProc_AddHitPoints", "eProc_LaunchAGO"),
                                 (".trace.ai", "eFunc_MinimumReal", "eFunc_GetDeltaT"),
                                 (".trace.ai", "eProc_ChangeMap", "eProc_ChangeMapNoAutosave"),
                                 (".trace.ai", "eProc_SetHitPointsInit",
                                  f"eProc_AddHitPoints -1\nBonux {local(EXIT)} 12 1 eProc_SetHitPointsInit"),
                                 (".interaction.log", f"LEVEL {RESET} 1 ", f"LEVEL {RESET} 2 ")):
            path = self.src.with_suffix(suffix)
            original = path.read_text()
            self.assertIn(old, original)
            path.write_text(original.replace(old, new))
            with self.subTest(change=new), self.assertRaises(ValueError):
                bonus.native(self.probe, self.src, 0)
            path.write_text(original)

    def test_rebuild_must_match_exact_native_grant_and_reset(self):
        for tick, hp in ((RESET, 30), (RESET-1, 28), (RESET+1, 28)):
            self.probe.rebuilt_at, self.probe.rebuilt_hp = tick, (hp,)*3
            with self.subTest(tick=tick, hp=hp), self.assertRaisesRegex(ValueError, "native replay award"):
                bonus.native(self.probe, self.src, 0)
        traces(self.src.parent, controls(), True)
        self.probe.rebuilt_at = RESET
        with self.assertRaisesRegex(ValueError, "native replay award"):
            bonus.native(self.probe, self.src, 80)

    def test_interrupted_hold_requires_explicit_native_rejection(self):
        baseline = bonus.native(self.probe, self.src, 0)
        path = self.src.with_suffix(".trace.ai")
        original = path.read_text()
        # Split an already accepted Right and Left. The runner continues
        # to decelerate on the restored echoes, then accepts the opposite.
        updated = original
        for t in (START+60, RUN+63):
            self.probe.keys[t+1] = 0
            before = f"Bonux {local(t+3)} 13 1 eCond_JustPressedBut 1"
            idle = "".join(f"Bonux {local(u)} 13 1 {node}\n" for u in (t+1, t+2)
                           for node in ("eCond_JustPressedBut 0", "eFunc_MaximumReal -1"))
            updated = updated.replace(before, idle+before)
        path.write_text(updated)
        report = bonus.native(self.probe, self.src, 0)
        for i, t in enumerate((START+60, RUN+63)):
            lap = report["laps"][i]
            self.assertEqual(lap["accepted"], baseline["laps"][i]["accepted"])
            self.assertEqual(lap["strokes"], baseline["laps"][i]["strokes"])
            self.assertEqual(lap["arrow_edges"], lap["strokes"]+1)
            self.assertEqual(lap["restored_holds"], [dict(previous=t, neutral=[t+1, t+1],
                                                          resumed=t+2, next_stroke=t+3)])
        for bad in (original, updated.replace("eFunc_MaximumReal", "eFunc_GetDeltaT"),
                    updated.replace("eCond_JustPressedBut 0", "eCond_JustPressedBut 1"),
                    updated.replace("eCond_JustPressedBut 0", "eCond_Equal 0")):
            path.write_text(bad)
            with self.assertRaises(ValueError):
                bonus.native(self.probe, self.src, 0)

    def test_no_credit_for_repeated_accepted_direction_or_long_dropout(self):
        keys = {1: 8, 2: 0, 3: 8, 4: 4}
        with self.assertRaisesRegex(ValueError, "Non-alternating native"):
            bonus.race_strokes(keys, [(1, 8), (3, 8), (4, 4)], 5, {1, 3, 4}, {2, 3})
        keys = dict.fromkeys(range(1, 19), 0)
        keys.update({1: 8, 17: 8, 18: 4})
        with self.assertRaisesRegex(ValueError, "Non-alternating race"):
            bonus.race_strokes(keys, [(1, 8), (17, 8), (18, 4)], 19, {1, 18}, set(range(2, 18)))

    def test_no_pass_on_echoes_without_motion_or_alternation(self):
        self.probe.keys[START] = 4
        with self.assertRaisesRegex(ValueError, "alternating"):
            bonus.native(self.probe, self.src, 0)
        self.probe.keys[START] = 8
        self.probe.positions = dict.fromkeys(self.probe.positions, (0, 0, 0))
        with self.assertRaisesRegex(ValueError, "motion"):
            bonus.native(self.probe, self.src, 0)


if __name__ == "__main__":
    unittest.main()
