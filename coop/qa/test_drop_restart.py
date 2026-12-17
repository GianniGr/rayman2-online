"""Offline vectors for the two independent #24 continuations. No host."""
import contextlib
import io
import json
import math
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net import test_osc8 as osc
from qa import drop_restart as d
from qa.controls_live import Frame


SOURCE = d.ROOT/"buildlogs/evidence/earned-drop-0c9hxssc"
GATE = SOURCE.parent/"learn30-gate-pq0bng2d"


def fixture(taken, *, omit_item=False, cages=3):
    """In-memory OSC8 codec vector, never a launch or checkpoint file."""
    items = tuple(sorted(d.FIXED))
    keys = {7, 8, 840, 841, 843, 956}
    if taken:
        keys.add(12)
        if not omit_item:
            items += (d.GENERATED,)
    state = osc.snapshot(items, keys, remaining=50-len(items))
    for key, value in ((45, 2+int(taken)), (46, cages)):
        field = d.cp.SCRIPT.pack(3, 2, 4, key, 1, 2, 0x5084, 1, 0, bytes(4))
        state = state.replace(field, field[:-4]+osc.u32(value))
    return 90, osc.pair(), osc.seal(state[:-4]), None


class Provenance(unittest.TestCase):
    def test_source_audit_cannot_be_replaced_by_summary(self):
        with tempfile.TemporaryDirectory() as root:
            source = Path(root)/"earned-drop-a"
            source.mkdir()
            (source/"summary.json").write_text('{"complete":true}')
            folder = Path(root)/"drop-restart-b"
            folder.mkdir()
            (folder/"start.json").write_text(json.dumps(dict(source=source.name)))
            with patch.object(d.earned, "audit", return_value={"complete": False}) as audit:
                with self.assertRaisesRegex(RuntimeError, "Incomplete earned"):
                    d.audit(folder)
                audit.assert_called_once_with(source.resolve())
            (folder/"start.json").write_text('{"source":"../earned-drop-a"}')
            with self.assertRaisesRegex(RuntimeError, "Invalid"):
                d.audit(folder)

    def test_no_direct_override_or_forced_checkpoint(self):
        for args in (["--direct"], ["--checkpoint", "a", "--seat", "1"],
                     ["--audit", "a", "--checkpoint", "b"], ["--checkpoint", "a", "--limit", "3"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                d.parse_args(args)

    def test_key_only_or_wrong_capture_phase_is_not_a_generated_item(self):
        before, after = fixture(False), fixture(True)
        d.validate_pair(before, False)
        d.validate_pair(after, True)
        self.assertIn("ITEM Learn_30 90 2147483660", d.state_lines(after[2]))
        for record, taken in ((after, False), (before, True), (fixture(True, omit_item=True), True),
                              (fixture(True, cages=4), True)):
            with self.subTest(taken=taken), self.assertRaises(RuntimeError):
                d.validate_pair(record, taken)

    def test_cold_native_restore_requires_ack_checksum_and_tagged_item_in_both_logs(self):
        record = fixture(True)
        _, row, state, _ = record
        folder, previous = Path("cold"), Path("replay")
        initial = folder/"initial"
        files = {previous/"checkpoint-state.entry": b"entry", initial/"restore-result.txt": b"OK\n",
                 initial/"restore.txt": row}
        for path in (initial, folder, folder/"final"):
            files[path/"checkpoint.txt"] = row
            files[path/"checkpoint-state.bin"] = state
            files[path/"checkpoint-state.entry"] = b"entry"
        for path in (folder, folder/"final"):
            files[path/"checkpoint.log"] = "OPENING Learn_30 RELEASE\nRESTORE "+row.decode().strip()+" WIPE\n"
            files[path/"checkpoint-state.log"] = (
                "RESTORE Learn_30 90 3 3 0 3\n"
                f"APPLIED Learn_30 90 OSC8 5 1 1 52 {state[-4:][::-1].hex()}\n"
                "ITEM Learn_30 90 23\nITEM Learn_30 90 34\nITEM Learn_30 90 2147483660\n")
        # Isolate native receipt validation from slot selection. No files are staged.
        def read(path):
            return files[path]

        with patch.object(d, "saved", return_value=record), patch.object(d.Progress, "for_campaign"), \
                patch.object(d.route, "hashes", return_value={}), patch.object(Path, "exists", lambda p: p in files), \
                patch.object(Path, "read_bytes", read), patch.object(Path, "read_text", read):
            self.assertEqual(d.restored(folder, previous, record, True), record)
            release, restore = files[folder/"checkpoint.log"].splitlines(keepends=True)
            for bad in (release, restore, release*2+restore, restore+release,
                        release.replace("Learn_30", "Learn_10")+restore):
                with patch.dict(files, {folder/"checkpoint.log": bad}), self.assertRaises(RuntimeError):
                    d.restored(folder, previous, record, True)
            with patch.dict(files, {p/"checkpoint.log": restore for p in (folder, folder/"final")}):
                self.assertEqual(d.restored(folder, previous, record, True, gated=False), record)
            for path, bad in ((initial/"restore-result.txt", b"PREVIOUS\n"), (initial/"restore.txt", b""),
                              (folder/"checkpoint.log", "ENTRY Learn_30 PLAYER\n"),
                              (folder/"checkpoint-state.log", files[folder/"checkpoint-state.log"].replace("OSC8", "OSC7")),
                              (folder/"final/checkpoint-state.log", files[folder/"checkpoint-state.log"].replace("2147483660", "12"))):
                original, files[path] = files[path], bad
                with self.subTest(path=path), self.assertRaises(RuntimeError):
                    d.restored(folder, previous, record, True)
                files[path] = original

    def test_release_requires_completed_native_branch_and_first_wire_frame(self):
        def hero(t, a, b):
            return (0, t, (d.MAP, 1, 0, 0, 1, a, b))
        def portal(t, a, b):
            return (0, t, (d.MAP, 75, 28, 39, 0, a, b))
        full = [hero(1, 1, 14), portal(3, 1, 4), hero(184, 14, 5), hero(184, 5, 3),
                portal(185, 4, 7), hero(220, 3, 1), hero(220, 1, 4)]
        fall = [hero(1, 1, 14), hero(4, 14, 3), hero(8, 3, 1), hero(8, 1, 4)]
        d.opening(dict(rows=full), 220)
        d.opening(dict(rows=fall), 8)
        for rows, t in ((full, 185), (full, 221), (full[:4]+full[5:], 220),
                        (full[:2]+fall[1:], 8), (fall[:-1], 8)):
            with self.assertRaises(RuntimeError):
                d.opening(dict(rows=rows), t)

    @unittest.skipUnless((SOURCE/"frames.jsonl").exists(), "R20 source unavailable")
    def test_archived_pre_contact_generation_and_original_pool_serial(self):
        start, before = d.source_proof(SOURCE)
        self.assertEqual((start["base"], start["original_contact"]), (4953, 4982))
        self.assertEqual(d.inventory(before[2])[2], [2, 0, 2])
        with (SOURCE/"frames.jsonl").open() as stream:
            samples = {r["tick"]: r for r in map(json.loads, stream)}
        pool, = SOURCE.glob("*.pool.log")
        self.assertEqual(d.physical(pool, samples, 4953, {"tick": 4982}), 22)


class Regeneration(unittest.TestCase):
    def setUp(self):
        self.wire = {t: 4953+t for t in range(1, 100)}
        self.visit = dict(rows=[(1, 3, (d.MAP, 24, 17, 22, 0, 1, 4))])
        self.rules = ["CAGE_RULE Learn_30 3 24 1 4 0 0", "CAGE_RULE Learn_30 4 52 1 2 0 0"]
        self.ai = ["eFunc_GetBooleanInArray"]*2+["eFunc_GenerateObject", "eProc_ChangeMyComport"]
        self.glum = "GLUM Learn_30 33 1 17 1 24 843 12 1 48 47 2 3 3 3".split()
        self.before, self.after = [d.inventory(fixture(x)[2]) for x in (False, True)]

    def branch(self, cold=False):
        calls = (f"Learn_30 3 24 1 {name} -1".split() for name in self.ai)
        return d.owned_branch(self.visit, map(str.split, self.rules), calls, self.wire, cold)

    def test_owned_branch_needs_both_probes_and_only_one_generation(self):
        self.assertEqual(self.branch(), 4956)
        with self.assertRaises(RuntimeError):
            self.branch(True)
        self.ai.remove("eFunc_GenerateObject")
        self.assertEqual(self.branch(True), 4956)
        with self.assertRaises(RuntimeError):
            self.branch()
        self.ai.pop(0)
        with self.assertRaises(RuntimeError):
            self.branch(True)

    def test_no_rescue_even_if_the_counter_was_rolled_back(self):
        for row in ("CAGE_REPEAT Learn_30 3 24 843 3", "CAGE_GRANT Learn_30 3 24 843 384 1408 2 3",
                    "CAGE_RULE Learn_30 3 24 2 3 1 1"):
            self.rules.append(row)
            with self.assertRaisesRegex(RuntimeError, "rescue"):
                self.branch()
            self.rules.pop()
        self.visit["rows"].append((2, 4, (d.MAP, 24, 17, 22, 0, 3, 7)))
        with self.assertRaisesRegex(RuntimeError, "second break"):
            self.branch()

    def samples(self, cold=False):
        return {t: dict(zip(("flags", "cells", "credit"), map(list, self.after if cold or t >= 4986 else self.before)))
                for t in self.wire.values()}

    def test_wire_clock_owner_and_all_glum_deltas(self):
        samples = self.samples()

        def verify(events):
            return d.credits(events, samples, self.wire, self.before, 17, self.branch(), False)

        self.assertEqual(verify([self.glum]), dict(tick=4986, serial=1, key=12, lease=17))
        for i, bad in enumerate("CONTACT Learn_31 32 2 19 0 52 842 1 5 49 48 3 4 4 4".split()):
            with self.subTest(field=i), self.assertRaises(RuntimeError):
                verify([self.glum[:i]+[bad]+self.glum[i+1:]])
        for events in ([], [self.glum]*2):
            with self.assertRaises(RuntimeError):
                verify(events)

    def test_first_frame_and_tail_cannot_hide_credit_or_world_drift(self):
        for cold in (False, True):
            samples = self.samples(cold)

            def verify(events):
                return d.credits(events, samples, self.wire, self.after if cold else self.before, 17, 4956, cold)

            events = [] if cold else [self.glum]
            verify(events)
            if cold:
                with self.assertRaisesRegex(RuntimeError, "Second credit"):
                    verify([self.glum])
            for t, key, i in ((4954, "cells", 0), (4986, "flags", 3), (5001, "cells", 26),
                              (5031, "cells", 36), (5052, "credit", 2)):
                samples[t][key][i] ^= 2048
                with self.assertRaisesRegex(RuntimeError, "World or CREDIT"):
                    verify(events)
                samples[t][key][i] ^= 2048

    def test_independent_pool_serial_must_retire_at_the_player_on_the_contact_tick(self):
        samples = {t: dict(xyz=[(-140, 184, 25)]*4) for t in range(101, 108)}
        log = ["FRAME 2 102", "SPAWN 2 1 5 Lums Alw_Lums_Model", "PLACE 2 1 0 -141 178 30",
               "FRAME 2 103", "FRAME 2 104", "PLACE 2 1 0 -140 183 26", "FRAME 2 105",
               "RETIRE 2 1", "FRAME 2 106", "FRAME 2 107"]
        with tempfile.TemporaryDirectory() as root:
            path = Path(root)/"a.pool.log"

            def verify(lines, contact=106):
                path.write_text("\n".join(lines)+"\n")
                return d.physical(path, samples, 103, dict(tick=contact) if contact else None)

            self.assertEqual(verify(log), 1)
            self.assertIsNone(verify([s for s in log if s.startswith("FRAME")], None))
            for bad, contact in ((log, None), (log, 105), (log[:-1], 106), (log[:5]+log[6:], 106),
                                 (log[:2]+["PLACE 2 1 0 -97 270 3"]+log[3:], 106)):
                with self.assertRaises(RuntimeError):
                    verify(bad, contact)


class Routes(unittest.TestCase):
    def test_no_movement_before_contact_and_no_lost_key(self):
        pilot = d.Pilot(False)
        cells = [0]*45
        cells[26] = 1408
        for t in range(4954, 5030):
            cells[0] = 192 if t < 4986 else 2240
            pilot.observe(dict(tick=t, cells=cells))
            frame = Frame(t, [(0, 0, 0)]*4, d.IDLE, [1]*4)
            self.assertEqual(pilot.step(d.LEVEL, frame, True, [0]*4), d.IDLE)
        cells[0] = 192
        for p in (pilot, d.Pilot(True)):
            with self.assertRaisesRegex(RuntimeError, "Lost generated"):
                p.observe(dict(tick=5030, cells=cells))

    @unittest.skipUnless((SOURCE/"frames.jsonl").exists(), "archived crossings unavailable")
    def test_cold_controller_on_archived_crossings_stops_comparison_before_switch_fire(self):
        pilot = d.Pilot(True)
        with (SOURCE/"frames.jsonl").open() as stream:
            for row in map(json.loads, stream):
                t = row["tick"]
                if t < 2157-d.hub.SETTLE:
                    continue
                frame = Frame(t, row["xyz"], tuple(row["held"]), row["yaw"])
                if not pilot.contact:
                    pilot.contact = t
                command = pilot.step(d.LEVEL, frame, True, row["pose"])
                if pilot.crossing == 9:
                    break
                if t >= 2157:
                    self.assertEqual(list(command), row["sent"], t)
        self.assertEqual(pilot.landings, [2372, 2568, 2733, 2855, 2989, 3091, 3222, 3350, 3486])
        self.assertIsNone(pilot.arrived)

    @unittest.skipUnless((GATE/"frames.jsonl").exists() and (d.ROOT/"patched/local.json").exists(),
                         "P2 control or retail data unavailable")
    def test_contour_from_archived_p2_turn_has_rearmable_support(self):
        # Sensitivity vector, not a native marker receipt. The usual direct
        # approach on this slope cannot use a stationary prior after restore.
        with (GATE/"frames.jsonl").open() as stream:
            row = next(r for r in map(json.loads, stream) if r["tick"] == 2046)
        e = d.earned
        name = "Learn_30/Learn_30.sna"
        data = e.read_level(e.levels(), name, {name: e.LEVELS[d.MAP]})
        _, ptr = e.cage_readers(data)
        faces = [f for f in e.triangles(data, ptr, 0x33a74) if f[2][2] > .75]
        for delay in (1, 2, 3, 4):
            for speed in (.14, .16, .18):
                pilot = d.Pilot(False)
                pilot.floor, pilot.leg_start, pilot.leg = 1692, 2046, 6
                x, y, _ = row["xyz"][1]
                yaw = e.facing(row["yaw"][1])
                pending, path = [row["held"][1]]*(delay-1)+[6], []
                for t in range(2047, 2260):
                    _, _, pos = min(e.intersections(faces, (x, y, 1), (x, y, -9)))
                    self.assertGreater(math.dist(pos[:2], (-31.57, 220.59)), 1.4)
                    path.append(pos)
                    command = pilot.east_step(Frame(t, [pos]*4, d.IDLE, [1]*4), pos, 2, 0)
                    if pilot.arrived:
                        break
                    pending.append(command[1])
                    target = d.route.COMPASS.index(pending.pop(0))*45-90
                    yaw = (yaw+.21*((target-yaw+180)%360-180))%360
                    x += speed*math.cos(math.radians(yaw))
                    y += speed*math.sin(math.radians(yaw))
                self.assertEqual(pilot.arrived, t)
                self.assertTrue(any(1 <= math.dist(a[:2], pos[:2]) <= 2 and abs(a[2]-pos[2]) < .15
                                    and math.dist(a, d.gate.EAST_MARKER) > 1.5 for a in path[-15:-3]))


if __name__ == "__main__":
    unittest.main()
