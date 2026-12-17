"""Offline checks for disposable progress controls. No game installation needed."""
from pathlib import Path
import json
import tempfile
import unittest

if __package__:
    from . import grapple_live as grapple, progress_reload as reload_probe
    from .checkpoint_live import world_fields
else:
    import grapple_live as grapple
    import progress_reload as reload_probe
    from checkpoint_live import world_fields
from net.campaign import Campaign
from net.checkpoints import HEADER, checksum
from net.progress import Progress
from qa import grapple_persistence as persistence


def sample(tick, words):
    return (f"FLAGS {tick} 0 0 255 0 0 0 0\n"
            f"CELLS {tick} " + " ".join(map(str, words)) + "\n")


class ProgressControls(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory(prefix="oso-intro-")
        self.addCleanup(private.cleanup)
        self.root = Path(private.name)
        self.profile = self.root / "campaign.json"
        self.native = [0] * 45
        self.native[32:34] = [12, 12]
        self.changed = self.native.copy()
        self.changed[34] = 64

    def test_synthetic_profile_changes_one_bit_and_preserves_existing_file(self):
        grapple.stage_grapple_control(self.profile)
        before = self.profile.read_bytes()
        entry, = self.root.glob("*.osc.entry")
        fields = world_fields(entry.read_bytes())
        self.assertEqual(len(fields), 52)
        values = {k: int.from_bytes(v[-1], "little") for k, v in fields.items()}
        self.assertEqual([values[key] for key in reload_probe.FLAGS], [0, 0, 255, 0, 0, 0, 0])
        self.assertEqual([values[key] for key in reload_probe.WORDS], self.changed)
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            grapple.stage_grapple_control(self.profile)
        self.assertEqual(self.profile.read_bytes(), before)

    def test_pre_actor_readback_and_live_bit_retention(self):
        path = self.root / "entry-update.log"
        trace = "ENTRY Learn_40\n" + sample(1, self.native) + "APPLIED 1\n" + sample(2, self.changed)
        path.write_text(trace)
        world = self.root / "test.world.log"
        rows = "STATE 1 0 0 0 1 0 0 0\nWORLD 1 12 12 0 0\n" + sample(1, self.changed)
        world.write_text(rows)
        grapple.verify_grapple_control(self.root)
        path.write_text(trace.replace("12 12 64", "12 12 65"))
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            grapple.verify_grapple_control(self.root)
        path.write_text(trace)
        world.write_text(rows + "STATE 2 0 0 0 1 0 0 0\nWORLD 2 12 12 0 0\n" + sample(2, self.native))
        with self.assertRaises((ValueError, RuntimeError, AssertionError)):
            grapple.verify_grapple_control(self.root)

    def test_synthetic_grapple_slot_and_independent_peer_checks(self):
        # Exercise only staging and readback. The command separately requires
        # grapple_unlock.audit before accepting a real rescue recording.
        grapple.stage_grapple_control(self.profile)
        entry, = self.root.glob("*.osc.entry")
        original = entry.read_bytes()
        payload = (HEADER.pack(b"OSC5", b"Bast_22", 40, 0, 0, -1, 0) +
                   bytes(8) + original[HEADER.size:-4])
        payload += checksum(payload).to_bytes(4, "little")
        record = "CP1 Bast_22 40 1 2 3 1 2 3"
        origin = self.root / "profile"
        origin.mkdir()
        profile = origin / "campaign.json"
        state = Campaign(profile, ["Bast_22"], "Bast_22")
        slot = Progress.for_campaign(profile, state.revision)
        (origin / "checkpoint.txt").write_bytes((record + "\n").encode())
        (origin / "checkpoint-state.bin").write_bytes(payload)
        self.assertEqual(slot.save(origin, "Bast_22"), 40)
        saved = slot.path.read_bytes()
        world = self.root / "source.world.log"
        row = "STATE 40 1 2 3 1 1 2 3\nWORLD 40 12 12 0 0\n"
        for i, (words, award) in enumerate(((self.changed, 41), (self.native, 39))):
            root = self.root / f"bad{i}"
            root.mkdir()
            world.write_text(row + sample(40, words))
            with self.assertRaises(RuntimeError):
                persistence.stage(self.root, root, award)
        world.write_text(row + sample(40, self.changed))
        private = self.root / "private"
        private.mkdir()
        copy, tick, values = persistence.stage(self.root, private, 39)
        self.assertEqual((copy.read_bytes(), tick, slot.path.read_bytes()), (profile.read_bytes(), 40, saved))
        run = private / "host"
        (run / "logs").mkdir(parents=True)
        (run / "checkpoint.log").write_text(f"RESTORE {record} WIPE\n")
        digest = int.from_bytes(payload[-4:], "little")
        (run / "checkpoint-state.log").write_text(f"APPLIED Bast_22 40 OSC5 0 0 0 52 {digest:08x}\n")
        (private / "survey.log").write_text("SURVEY Bast_22 RESTORED\n" + "".join(
            f"FIELD 1 0 3 World GlobalActorMode {k} 0 128 {v}\n"
            for k, v in zip(reload_probe.FLAGS, values)) +
            "".join(f"CELL {i} {v}\n" for i, v in enumerate(self.changed)))
        rows = "".join(f"STATE {t} 1 2 3 1 1 2 3\nWORLD {t} 12 12 0 0\n" +
                       sample(t, self.changed) for t in range(41, 161))
        (run / "logs" / "replay.world.log").write_text(rows)
        for seat in (1, 2):
            for channel in ("flags", "cells"):
                (run / f"{seat}.{channel}").write_text("".join(
                    r for r in rows.splitlines(True) if r.startswith(channel.upper())))
        self.assertEqual(persistence.verify(private, tick, values), 120)
        peer = run / "2.cells"
        peer.write_text(peer.read_text().replace("12 12 64", "12 12 0"))
        with self.assertRaisesRegex(RuntimeError, "P2 progress mismatch"):
            persistence.verify(private, tick, values)

    def test_replay_requires_boss_activity_after_cinematic(self):
        trace = self.root / "movie.trace"
        trace.write_text("VISIT 1 Rhop_10\nEDGE 1 Rhop_10 20 16 19 0 1 20\n"
                         "EDGE 1 Rhop_10 50 15 39 0 1 6\n"
                         "EDGE 1 Rhop_10 1 0 0 1 1 14\nEDGE 3 Rhop_10 50 15 39 0 6 4\n"
                         "AUTO 3 SCENE 50 6834\nEDGE 7 Rhop_10 50 15 39 0 4 2\n"
                         "AUTO 7 END_SCENE 50 6834\nEDGE 7 Rhop_10 1 0 0 1 14 4\n")
        scenes = {6833+t: (6834 if 3 <= t < 7 else 0,) for t in range(1, 41)}
        world = self.root / "test.world.log"
        with self.assertRaisesRegex(RuntimeError, "No sustained live Rhop"):
            reload_probe.replay_events(self.root, world, scenes, 6833, True)
        with trace.open("a") as out:
            out.write("EDGE 8 Rhop_10 20 16 19 0 20 17\nEDGE 10 Rhop_10 20 16 19 0 17 2\n")
        rows = "".join(f"WORLD {t} 12 12 1 0 20,Rhop,SUN_Rhop_MK1,110,36,36,1,1,1\n"
                       for t in scenes)
        world.write_text(rows)
        with self.assertRaisesRegex(RuntimeError, "Missing player positions"):
            reload_probe.replay_events(self.root, world, scenes, 6833, True)
        world.write_text(rows + "".join(f"STATE {t} 1 61 1 1 1 62 1\n" for t in scenes))
        result = reload_probe.replay_events(self.root, world, scenes, 6833, True)
        self.assertEqual(result["live_boss_ticks"], 31)

    def test_skipped_intro_rejects_stranded_players_even_with_a_live_boss(self):
        trace = self.root / "skip.trace"
        trace.write_text("VISIT 1 Rhop_10\nEDGE 1 Rhop_10 20 16 19 0 1 20\n"
                         "EDGE 1 Rhop_10 1 0 0 1 1 14\nEDGE 7 Rhop_10 1 0 0 1 14 3\n"
                         "EDGE 14 Rhop_10 20 16 19 0 20 17\nEDGE 21 Rhop_10 1 0 0 1 3 1\n"
                         "EDGE 21 Rhop_10 1 0 0 1 1 4\nEDGE 84 Rhop_10 20 16 19 0 17 2\n")
        scenes = {6833+t: (0,) for t in range(1, 145)}
        world = self.root / "test.world.log"
        arena, spawn = "1.75 175.39 -0.78", "214.04 35.47 194"
        for first, second in ((arena, arena), (arena, spawn), (spawn, arena), (spawn, spawn)):
            world.write_text("".join(
                f"STATE {t} {first} 1 {second}\n"
                f"WORLD {t} 12 12 1 0 20,Rhop,SUN_Rhop_MK1,110,36,36,11,83,0\n"
                for t in scenes))
            if first == second == arena:
                replay = reload_probe.replay_events(self.root, world, scenes, 6833, True)
                self.assertEqual(replay["hero_reflex_return"], 21)
            else:
                with self.assertRaisesRegex(RuntimeError, "outside the Rhop arena"):
                    reload_probe.replay_events(self.root, world, scenes, 6833, True)

    def test_landing_must_match_native_player_and_published_positions(self):
        target, spawn = (1.75, 175.39, -0.78), (214, 35, 198)
        events = ["LANDING 32 3 1.75 175.39 -0.78 RESTORE"]
        positions = {6864: (target, spawn), 6865: (target, target)}
        self.assertEqual(reload_probe.verify_landing(events, positions, 6833), 6865)
        for wrong in ([], events * 2, [events[0].replace("RESTORE", "OPENING")]):
            with self.assertRaises(RuntimeError):
                reload_probe.verify_landing(wrong, positions, 6833)
        for tick, pair in ((6864, (spawn, spawn)), (6865, (target, spawn))):
            with self.assertRaises(RuntimeError):
                reload_probe.verify_landing(events, {**positions, tick: pair}, 6833)

    def test_expiry_needs_observer_in_arena_with_control(self):
        cp = "CP1 Rhop_10 5050 1 176 -0.78 1 176 -0.78"
        (self.root / "checkpoint.log").write_text(
            f"CAPTURE {cp} TEST\nPREVIEW {cp} WORLD\nRESTORE {cp} WIPE\n")
        (self.root / "result.json").write_text(json.dumps(dict(
            level="Rhop_10", case="expire", activation=5082, checkpoint=5050, restore_tick=5701)))
        (self.root / "a.trace").write_text("VISIT 1 Rhop_10\nBOUNDARY 5700 WIPE Rhop_10 0\n")
        (self.root / "b.trace").write_text("VISIT 1 Rhop_10\nEDGE 84 Rhop_10 20 16 19 0 17 2\n")
        observer = {t: [2, 0, 0, 0, 12, 30] for t in range(5701, 5821)}
        (self.root / "samples.json").write_text(json.dumps(dict(observer=observer)))
        cells = [0] * 45
        cells[35] = 1 << 23
        rows = ""
        for t in [5050, *observer]:
            owners = "1 0" if t == 5050 else "0 2"
            pursuit = t >= 5784
            actor = f"1 0 20,Rhop,SUN_Rhop_MK1,110,24,24,{(t-5784)/4},83,0" if pursuit else "0 0"
            rows += (f"STATE {t} 1 176 -0.78 1 1 176 -0.78\nWORLD {t} 12 30 {actor}\n"
                     f"SCENE {t} 0\nOWNERS {t} {owners} 0 0\n" + sample(t, cells))
        world = self.root / "lease.world.log"
        world.write_text(rows)
        result = reload_probe.verify_lease_expiry(self.root)
        self.assertEqual((result["fight_reentry"], result["first_fight_tick"], result["boss_hp"],
                          result["live_boss_ticks"], result["boss_displacement"]),
                         (84, 5784, [24, 24], 30, 7.25))
        first = "WORLD 5784 12 30 1 0 20,Rhop,SUN_Rhop_MK1,110,24,24,0.0,83,0"
        for old, new in (("SCENE 5703 0", "SCENE 5703 5701"),
                         ("OWNERS 5720 0 2", "OWNERS 5720 3 2"),
                           ("1 1 176 -0.78", "1 214 35 194"),
                           (first, "WORLD 5784 12 30 0 0"),
                           (first, first.replace("24,24", "0,24")),
                           (first, first.replace("24,24", "36,36")),
                           (first, first.replace("110,24", "78,24")),
                           (first, first.replace("20,Rhop", "21,Rhop")),
                           (first, first.replace("0.0,83", "0.0,-83")),
                           (first, first.replace("12 30", "12 29")),
                           (first, first + "\n" + first),
                           ("WORLD 5813 12 30 1 0 20,Rhop,SUN_Rhop_MK1,110,24,24,7.25,83,0",
                            "WORLD 5813 12 30 0 0")):
            with self.subTest(change=new):
                self.assertIn(old, rows)
                world.write_text(rows.replace(old, new))
                with self.assertRaises(RuntimeError):
                    reload_probe.verify_lease_expiry(self.root)

        frozen = rows
        for i in range(1, 30):
            frozen = frozen.replace(f"24,24,{i/4},83", "24,24,0.0,83")
        world.write_text(frozen)
        with self.assertRaisesRegex(RuntimeError, "did not move"):
            reload_probe.verify_lease_expiry(self.root)
        world.write_text(rows)
        (self.root / "b.trace").write_text("VISIT 1 Rhop_10\nEDGE 84 Rhop_10 20 16 19 0 17 3\n")
        with self.assertRaisesRegex(RuntimeError, "Missing native combat"):
            reload_probe.verify_lease_expiry(self.root)

    def test_expiry_requires_every_observer_in_arena_and_scaled_boss(self):
        cp = "CP1 Rhop_10 5050 1 176 -0.78 1 176 -0.78"
        (self.root / "checkpoint.log").write_text(
            f"CAPTURE {cp} TEST\nPREVIEW {cp} WORLD\nRESTORE {cp} WIPE\n")
        (self.root / "a.trace").write_text("VISIT 1 Rhop_10\nBOUNDARY 5700 WIPE Rhop_10 0\n")
        (self.root / "b.trace").write_text("VISIT 1 Rhop_10\nEDGE 84 Rhop_10 20 16 19 0 17 2\n")
        cells = [0] * 45
        cells[35] = 1 << 23
        world = self.root / "lease.world.log"
        for slots, maximum in (((4,), 24), ((3, 4), 36), ((2, 3, 4), 48)):
            mask = sum(1 << (s-1) for s in slots)
            (self.root / "result.json").write_text(json.dumps(dict(
                level="Rhop_10", case="expire", activation=5082, checkpoint=5050,
                restore_tick=5701, observer_slots=slots)))
            observer = {t: [mask, 0, 0, 0, 12] + [10+s for s in slots] for t in range(5701, 5821)}
            peers = {"observer" if not i else f"observer{s}": observer for i, s in enumerate(slots)}
            (self.root / "samples.json").write_text(json.dumps(peers))
            owners = " ".join(str(s) if s in slots else "0" for s in (1, 2, 3, 4))
            extra = " ".join(f"1 176 -0.78 {10+s} 30" if s in slots else "0 0 0 0 0" for s in (3, 4))
            rows = ("STATE 5050 1 176 -0.78 0 0 0 0\nWORLD 5050 12 -1 0 0\n"
                    "SCENE 5050 0\nOWNERS 5050 1 0 0 0\n" + sample(5050, cells))
            for t in observer:
                state = "1 1 176 -0.78" if 2 in slots else "0 0 0 0"
                rows += (f"STATE {t} 1 176 -0.78 {state}\nEXTRA {t} {mask & 12} {extra}\n"
                         f"WORLD {t} 12 {12 if 2 in slots else -1} 1 0 "
                         f"20,Rhop,SUN_Rhop_MK1,110,{maximum},{maximum},{(t-5784)/4},83,0\n"
                         f"SCENE {t} 0\nOWNERS {t} {owners}\n" + sample(t, cells))
            world.write_text(rows)
            result = reload_probe.verify_lease_expiry(self.root)
            self.assertEqual(result["boss_hp"], [maximum, maximum])
            self.assertEqual(tuple(result["observer_positions"]), slots)
            if slots == (2, 3, 4):
                trio_rows, trio_peers = rows, peers
            for old, new in (("1 176 -0.78 14 30", "1 25 -0.78 14 30"),
                             ("1 176 -0.78 14 30", "1 176 -0.78 0 30"),
                             (f"110,{maximum},{maximum},", "110,60,60,")):
                world.write_text(rows.replace(old, new))
                with self.assertRaises(RuntimeError):
                    reload_probe.verify_lease_expiry(self.root)

        # On Helic_30 the same trio inherits a solo position and
        # the native movie can replay, but it must release before pursuit.
        checkpoint = cp.replace("Rhop_10", "Helic_30")
        (self.root / "checkpoint.log").write_text(f"CAPTURE {checkpoint} TEST\nRESTORE {checkpoint} WIPE\n")
        (self.root / "a.trace").write_text("VISIT 1 Helic_30\nBOUNDARY 5700 WIPE Helic_30 0\n")
        (self.root / "b.trace").write_text(
            "VISIT 1 Helic_30\nAPPLIED 1 SCENE 2 5701\nAPPLIED 2 END_SCENE 2 5701\n"
            "EDGE 84 Helic_30 14 11 13 0 1 2\nAPPLIED 84 BOSS 9001 5702\n")
        (self.root / "result.json").write_text(json.dumps(dict(
            level="Helic_30", case="expire", activation=5082, checkpoint=5050,
            restore_tick=5701, observer_slots=[2, 3, 4])))
        (self.root / "samples.json").write_text(json.dumps(trio_peers))
        guardian_rows = trio_rows.replace("SCENE 5701 0", "SCENE 5701 5701").replace(
            "20,Rhop,SUN_Rhop_MK1,110,48,48,", "14,garde_tfeu,STN_fayagwod,46,60,60,")
        world.write_text(guardian_rows)
        result = reload_probe.verify_lease_expiry(self.root)
        self.assertEqual((result["scene_release"], result["boss_hp"]), (2, [60, 60]))
        for wrong in ("FLAGS 5701 1", "CELLS 5701 1"):
            world.write_text(guardian_rows.replace(wrong[:-1] + "0", wrong))
            with self.assertRaisesRegex(RuntimeError, "World fields"):
                reload_probe.verify_lease_expiry(self.root)
        world.write_text(guardian_rows)
        del trio_peers["observer4"]
        (self.root / "samples.json").write_text(json.dumps(trio_peers))
        with self.assertRaisesRegex(RuntimeError, "Missing recorded observer"):
            reload_probe.verify_lease_expiry(self.root)


if __name__ == "__main__":
    unittest.main()
