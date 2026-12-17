"""Both diagnostic encounters must observe the real AI edge before a late join."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest.mock import AsyncMock, patch

from qa.boss_lease_live import (Client, activation, check_owners, check_progress, exercise, guardian_recovery,
                                guardian_retarget, join_observers, lease_frame, observer_recovery)
from qa.enemy_sync import TEST_ENCOUNTERS, guardian_rules


class EncounterProbeTests(unittest.TestCase):
    def test_registered_world_before_during_and_after_hold(self):
        with tempfile.TemporaryDirectory() as work:
            world = Path(work)/"test.world.log"
            for case, slots in (("resume", (2,)), ("resume", (4,)), ("expire", (2, 3, 4))):
                report = dict(cut=12, hold_ticks=[13, 16], case=case, checkpoint=1,
                              observer_slots=slots, resume_tick=17, restore_tick=19)
                # Exercise a legitimate change during hold, then a rollback
                # on expiry. A resumed lease keeps its current World.
                for bit in (0, 64):
                    host = {}
                    records = []
                    for t in range(1, 139):
                        value = bit ^ (64 if t >= 14 and (case == "resume" or t < 19) else 0)
                        cells = (0,)*34 + (value,) + (0,)*10
                        host[t] = (0,)*7 + cells
                        records.append(f"STATE {t} 1 2 3 0 0 0 0\nWORLD {t} 12 0 0 0\n"
                                       f"FLAGS {t} 0 0 0 0 0 0 0\nCELLS {t} {' '.join(map(str,cells))}\n")
                    world.write_text("".join(records))
                    peers = {"owner": {t: host[t] for t in range(1, 13)}}
                    for i, seat in enumerate(slots):
                        name = f"observer{seat}" if i else "observer"
                        peers[name] = {str(t): list(host[t]) for t in range(3, 139)}
                    if case == "resume":
                        peers["resumed"] = {t: host[t] for t in range(17, 57)}
                    result = check_progress(world, report, peers)
                    self.assertEqual((result["fields"], result["joined_ticks"], result["held_ticks"]),
                                     (52, 10, 4))
                    target = "resumed" if case == "resume" else name
                    for who, tick in (("owner", 1), (name, "15"),
                                      (target, 17 if case == "resume" else "19")):
                        old = peers[who].pop(tick)
                        with self.assertRaises(RuntimeError):
                            check_progress(world, report, peers)
                        peers[who][tick] = list(old)
                        peers[who][tick][41] ^= 64
                        with self.assertRaises(RuntimeError):
                            check_progress(world, report, peers)
                        peers[who][tick] = old
                    if case == "expire":
                        # Agreement between all current players cannot prove
                        # that the host restored the checkpoint itself.
                        records[18] = records[17].replace(" 18 ", " 19 ")
                        world.write_text("".join(records))
                        for who in ("observer", "observer3", "observer4"):
                            peers[who]["19"] = host[18]
                        with self.assertRaisesRegex(RuntimeError, "Wipe changed"):
                            check_progress(world, report, peers)

    def test_guardian_awaits_scene_release_and_scaled_pursuit(self):
        events = ["APPLIED 1 SCENE 2 110", "APPLIED 5 END_SCENE 2 110",
                  "EDGE 7 Helic_30 14 11 13 0 1 2", "APPLIED 7 BOSS 9001 111"]
        with tempfile.TemporaryDirectory() as work:
            world = Path(work)/"test.world.log"
            for slots, maximum in (((2,), 30), ((4,), 30), ((3, 4), 45), ((2, 3, 4), 60)):
                report = dict(restore_tick=110, observer_slots=slots)
                positions = {t: {s: (1, 2, 3) for s in slots} for t in range(110, 147)}
                rows = "".join(f"STATE {t} 1 2 3 0 0 0 0\nSCENE {t} {110 if t < 114 else 0}\n"
                               f"WORLD {t} 12 -1 1 0 14,garde_tfeu,STN_fayagwod,46,"
                               f"{maximum},{maximum},{(t-116)/5},3,4\n" for t in positions)
                world.write_text(rows)
                result = guardian_recovery(world, events, report, positions, 9001)
                self.assertEqual((result["scene_release"], result["first_fight_tick"],
                                  result["boss_hp"]), (5, 116, [maximum, maximum]))
                for bad in (events[:1]+events[2:], events[:2], events[:-1]):
                    with self.assertRaises(RuntimeError):
                        guardian_recovery(world, bad, report, positions, 9001)
                for old, new in (("SCENE 116 0", "SCENE 116 110"),
                                 (f"46,{maximum},{maximum}", "46,15,15")):
                    world.write_text(rows.replace(old, new))
                    with self.assertRaises(RuntimeError):
                        guardian_recovery(world, events, report, positions, 9001)

    def test_guardian_must_read_recovered_player_after_restart(self):
        first = "TARGET Helic_30 750 14 garde_tfeu 1 36 -1 -1 -1 3 3 2\n"
        intro = "TARGET Helic_30 632 14 garde_tfeu 2 -1 36 -1 -1 0 2 0\n"
        read = "TARGET Helic_30 729 14 garde_tfeu 2 -1 36 -1 -1 3 3 2\n"
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"target.log"
            path.write_text(first + intro + read)
            self.assertEqual(guardian_retarget(path, (2,), 727), {2: 2})
            for replay in ("", first, read.replace("3 3 2", "3 3 0"),
                           read.replace("729", "757"), read.replace("3 3 2", "3 1 2"),
                           read.replace("-1 36", "49 36")):
                path.write_text(first + intro + replay)
                with self.assertRaises(RuntimeError):
                    guardian_retarget(path, (2,), 727)

    def test_extra_expiry_matches_host_and_every_observer(self):
        with tempfile.TemporaryDirectory() as work:
            world = Path(work)/"test.world.log"
            for slots in ((4,), (3,), (3, 4), (2, 4), (2, 3, 4)):
                mask = sum(1 << (s-1) for s in slots)
                report = dict(restore_tick=107, observer_slots=slots)
                frames = {"observer" if not i else f"observer{s}":
                          {t: [mask, 0, 0, 0, 12] + [10+j for j in slots] for t in (107, 108)}
                          for i, s in enumerate(slots)}
                extra = " ".join(f"{s} 12 13 {10+s} 30" if s in slots else "0 0 0 0 0" for s in (3, 4))
                owners = " ".join(str(s+20) if s in slots else "0" for s in (1, 2, 3, 4))
                rows = "".join(f"STATE {t} 1 12 13 1 2 12 13\nWORLD {t} 12 12 0 0\n"
                               f"OWNERS {t} {owners}\nEXTRA {t} {mask & 12} {extra}\n" for t in (107, 108))
                world.write_text(rows)
                self.assertEqual(observer_recovery(world, report, frames, 2)[107],
                                 {s: (s, 12, 13) for s in slots})
                for old, new in (("EXTRA 107 ", "EXTRA 101 "), ("OWNERS 108 0", "OWNERS 108 9"),
                                 (f"EXTRA 108 {mask & 12}", "EXTRA 108 0")):
                    world.write_text(rows.replace(old, new))
                    with self.assertRaises(RuntimeError):
                        observer_recovery(world, report, frames, 2)
                world.write_text(rows)
                frames[list(frames)[-1]][108][-1] = 0
                with self.assertRaises(RuntimeError):
                    observer_recovery(world, report, frames, 2)

    def test_sparse_ownership_has_no_other_players(self):
        for seat in (3, 4):
            report = dict(cut=10, hold_ticks=[12, 14], case="resume", resume_tick=15,
                          observer_slot=seat)
            pair = tuple(9 if s == 1 else 4 if s == seat else 0 for s in range(1, 5))
            solo = (0,) + pair[1:]
            owners = dict(enumerate([pair, pair, solo, solo, solo, pair, pair], 10))
            self.assertEqual(check_owners(owners, report), 7)
            for tick, changed in ((10, (9, 4, 0, 0)), (10, (9, 0, 4, 5)), (13, pair),
                                  (14, (0, 4, 0, 0)), (15, (8,) + pair[1:])):
                with self.assertRaises(RuntimeError):
                    check_owners({**owners, tick: changed}, report)

    def test_spectator_hp_comes_from_the_requested_seat(self):
        parts = {b"ACTIVE": [b"3"], b"LIFE": [b"2", b"0"], b"EGATE": [b"0"],
                 b"WORLD": [b"30", b"0"], b"STATE": []}
        self.assertEqual(lease_frame(parts, 2), (3, 2, 0, 0, 30, 0))
        parts[b"WORLD"] = [b"30", b"-1"]
        for seat, bit, hp_index in ((3, 4, 4), (4, 8, 9)):
            parts[b"ACTIVE"] = [str(1 | bit).encode()]
            parts[b"LIFE"] = [str(bit).encode(), b"0"]
            self.assertIsNone(lease_frame(parts, seat))
            extra = [str(bit).encode()] + [b"0"] * 10
            row = {**parts, b"EXTRA": extra}
            extra[hp_index+1] = b"30"
            self.assertEqual(lease_frame(row, seat), (1 | bit, bit, 0, 0, 30, 0))
            extra[hp_index] = b"12"
            self.assertEqual(lease_frame(row, seat)[5], 12)
            extra[0] = b"12"
            with self.assertRaises(RuntimeError):
                lease_frame(row, seat)

    def test_disconnect_keeps_observer_and_resume_keeps_fighter(self):
        pair, solo = (9, 4, 0, 0), (0, 4, 0, 0)
        for case in ("resume", "expire"):
            report = dict(cut=10, hold_ticks=[12, 14], case=case, resume_tick=15, restore_tick=16)
            owners = dict(enumerate([pair, pair, solo, solo, solo] +
                                    ([pair] if case == "resume" else [solo])*3, 10))
            self.assertEqual(check_owners(owners, report), 8)
            for tick, changed in ((13, pair), (14, (0, 5, 0, 0)), (16, (8, 4, 0, 0))):
                with self.assertRaises(RuntimeError):
                    check_owners({**owners, tick: changed}, report)
            del owners[11]
            with self.assertRaises(RuntimeError):
                check_owners(owners, report)

    def test_edge_must_match_map_tick_and_event(self):
        for level, (edge, checkpoint) in TEST_ENCOUNTERS.items():
            t = checkpoint + 20
            start = f"EDGE {t} {level} {edge}"
            applied = f"APPLIED {t} BOSS 9001 2"
            self.assertEqual(activation([start, applied], level), t)
            for other in (applied.replace("BOSS", "PHASE"), applied.replace(str(t), str(t+1)),
                          applied.replace("9001", "1"), applied[:-1]+"0"):
                with self.assertRaises(RuntimeError):
                    activation([start, other, start, applied], level)
            self.assertIsNone(activation([start.replace(level, "Another"), applied], level))
            self.assertIsNone(activation([start[:-1]+"3", applied], level))
            self.assertIsNone(activation([start], level))

    def test_independent_locks_stay_in_private_rules(self):
        with tempfile.TemporaryDirectory() as work, redirect_stdout(StringIO()):
            root = Path(work)
            base = root / "campaign" / "reviewed.rules"
            base.parent.mkdir()
            base.write_text("Helic_30 30 16 20 0 1 6 SCENE 2\n")
            original = base.read_bytes()
            for level, (edge, _) in TEST_ENCOUNTERS.items():
                test = guardian_rules(root, root, level).read_text().splitlines()
                self.assertEqual(len(test), 2)
                self.assertEqual(test[-1], f"{level} {edge} BOSS 9001")
                self.assertEqual(base.read_bytes(), original)
            base.write_text("Rhop_10 20 16 19 0 17 2 PHASE 1\n")
            with self.assertRaises(ValueError):
                guardian_rules(root, root, "Rhop_10")


class SparseSeatTests(unittest.IsolatedAsyncioTestCase):
    async def test_fillers_leave_without_controls_or_claim(self):
        for slot in (2, 3, 4):
            peers = [SimpleNamespace(slot=i, leave=AsyncMock()) for i in range(2, slot+1)]
            with patch.object(Client, "connect", side_effect=peers) as connect:
                self.assertIs((await join_observers("localhost", (slot,)))[slot], peers[-1])
                self.assertEqual(connect.await_count, slot-1)
                for args, kwargs in connect.await_args_list:
                    self.assertEqual((args, kwargs), (("localhost",), {}))
            peers[-1].leave.assert_not_awaited()
            for p in peers[:-1]:
                p.leave.assert_awaited_once()

    async def test_failed_join_releases_lower_seats(self):
        first = SimpleNamespace(slot=2, leave=AsyncMock())
        with patch.object(Client, "connect", side_effect=[first, ConnectionRefusedError()]):
            with self.assertRaises(ConnectionRefusedError):
                await join_observers("localhost", (2, 3))
        first.leave.assert_awaited_once()
        with self.assertRaisesRegex(RuntimeError, "distinct observers"):
            await exercise(None, None, True, "Rhop_10", [4, 4])
