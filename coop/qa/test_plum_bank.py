"""Stopped archives only. A changed send is a prediction, never a new receipt."""
from collections import deque
import json
import os
from pathlib import Path
import unittest

from qa import plum_relocation as m
from qa.earned_drop import intersections, triangles


ROOT = Path(os.environ.get("T106_EVIDENCE", m.ROOT/"buildlogs/evidence"))
DROP = ROOT/"diagnostic-plum-relocation-6h8cexs6"
THROUGH = ROOT/"diagnostic-plum-relocation-r5gl5bsn"


def replay(folder, through):
    plan = json.loads((folder/"route.json").read_bytes())
    for seat in m.SEATS:
        original, candidate = [m.Pilot(seat, revision=r, skew=plan["skew"]) for r in (plan["revision"], 12)]
        edits = []
        last = 0
        for kind, *args in m.rows(folder/f"p{seat}.log", socket=True):
            if kind == "INPUTT" and args[2] != "0":
                seq, key, src, axis = map(int, args)
                m.require(src == last+3 == stamp and axis == m.AXIS and original.command(src, f) == key,
                          f"Unmatched P{seat} INPUTT {seq} at {src}")
                proposed = candidate.command(src, f)
                if key != proposed:
                    edits.append((src, key, proposed))
                last = src
                if last == through:
                    break
            elif kind in ("LIFE", "SCENE", "EGATE", "KEYS", "STATE", "PLATFORM", "WORLD", "MAXHP", "EXTRA"):
                if kind == "LIFE":
                    f = {}
                    stamp = int(args[0])
                m.require(int(args[0]) == stamp and kind not in f, f"Bad P{seat} frame at {stamp}")
                f[kind] = args[1:]
        m.require(last == through, f"Short P{seat} replay")
        yield seat, edits, candidate.events


class Bank(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = m.host_frames(DROP)
        cls.trace = min(DROP.glob("*.trace"))
        cls.ops = [(int(t), int(u), int(r), op, int(v))
                   for _, t, u, r, op, v in m.rows(cls.trace.with_suffix(".trace.ai"))
                   if u in ("223", "143")]

    def test_native_chain_and_first_kill(self):
        f = self.frames
        self.assertEqual([r for r in m.rows(self.trace) if r[0].endswith("PLACED")],
                         [["PLACED", "4269", "15", "15"]])
        self.assertEqual([op for t, u, _, op, v in self.ops if t == 4269 and op.startswith("ECO_") and v == 2],
                         ["ECO_OWNER_SEAT", "ECO_EXIT_SEAT"])
        self.assertTrue(all(m.rider_mask(f[t], 143) == 15 for t in range(4432, 4931)))
        self.assertEqual([r[4] for r in m.rows(DROP/"support.log") if r[:4] == ["SUPPORT", "4931", "0", "143"]],
                         ["1", "2", "3", "4"])
        calls = [(t, op, v) for t, u, r, op, v in self.ops if u == 143 and r == 1]
        self.assertEqual(m.spans(t for t, op, _ in calls if 4829 <= t <= 4875 and
                                 op == "eProc_ProposeAbsoluteSpeedXY"), [[4830, 4841], [4864, 4875]])
        self.assertIn((4874, "eCond_CollideWithWall", 1), calls)
        self.assertIn((4874, "eCond_CmtIdentifierContainsMask", 0), calls)
        self.assertEqual([(op, v) for t, op, v in calls if t == 4931 and op in
                          ("eCond_CollideWithGround", "eCond_CmtIdentifierContainsMask",
                           "eProc_HierFreeFather", "eProc_KillPerso")],
                         [("eCond_CollideWithGround", 1), ("eCond_CmtIdentifierContainsMask", 1),
                          ("eProc_HierFreeFather", -1), ("eProc_KillPerso", -1)])
        self.assertIsNone(m.fruit(f[4931], 143))
        self.assertEqual([m.hp(f[t])[1] for t in (4931, 4954, 5058)], [15, 10, 0])
        self.assertEqual(f[5060]["LIFE"][0], "15")

    def test_contact_faces(self):
        data = m.mask_profiles.image(m.mask_profiles.levels(), m.MAP)
        w, p = m.cage_readers(data)
        faces = list(triangles(data, p, 0x43188))
        for t, face, mask in ((4828, (0x8ad88, 4), 0x800), (4873, (0x8b020, 9), 0x800),
                              (4892, (0x8b020, 4), 0x800), (4930, (0x8b234, 1), 0x100)):
            x, y, z = m.fruit(self.frames[t], 143)
            (_, found, hit), = intersections(faces, (x, y, z), (x, y, z-2))
            self.assertEqual(found, face)
            self.assertEqual(w(p(p(found[0])+12)) >> 16, mask)
            nz = next(n[2] for index, _, n in faces if index == found)
            self.assertTrue(.55 < (z-hit[2])*nz < .75)

    def test_socket_changes_and_good_line(self):
        for seat, edits, events in replay(DROP, 7797):
            self.assertEqual(edits, [(4818, 5, 4), (4821, 5, 4), (4824, 5, 4)] if seat == 1 else [])
            self.assertEqual([events[k] for k in ("free119", "link", "full143", "lost", "stop")],
                             [4197, 4269, 4434, 4932, 5058])
            self.assertNotIn("exit143", events)
            self.assertNotIn("warp", events)
        for seat, edits, events in replay(THROUGH, 6249):
            self.assertEqual(edits, [], seat)
            self.assertEqual([events[k] for k in ("exit143", "free143", "warp", "release")],
                             [5985, 5988, 6174, 6249])

    def test_observed_input_window_and_unrelated_fence(self):
        history = {s: deque() for s in m.SEATS}
        received, writes = m.relay_inputs(DROP, self.frames[1]["OWNERS"], writes=history)
        polls = m.mailboxes(DROP, len(self.frames), complete=True)
        headings = {int(row[1]): row for row in m.rows(self.trace.with_suffix(".heading.log")) if row[2] == "1"}
        for seq, src, first, last in ((1645, 4818, 4819, 4822), (1646, 4821, 4823, 4825),
                                     (1647, 4824, 4826, 4828)):
            self.assertEqual(received[1][seq][:2], (src, 5))
            self.assertEqual(writes[1, seq][1:], (1, 5))
            for t in range(first, last+1):
                self.assertEqual(polls[t, 1], (seq, 1, 5))
                self.assertEqual(self.frames[t]["SAMPLES"][:2], ["1", str(seq)])
                self.assertEqual(headings[t][5:9], ["5", "1", str(seq), str(m.AXIS)])
        # A local match cannot certify the complete timeline.
        with self.assertRaisesRegex(ValueError, "P1 poll disagrees with relay at 3467"):
            m.mailboxes(DROP, len(self.frames), complete=True, writes=history)

    def test_reject_wipe_and_eco_poll_gap(self):
        with self.assertRaisesRegex(ValueError, "Party wipe and checkpoint restore"):
            m.audit(DROP)
        eco = [(t, r, op, v) for t, u, r, op, v in self.ops if u == 223]
        edges = [(int(r[1]), *map(int, r[3:])) for r in m.rows(self.trace) if r[0] == "EDGE" and r[3] == "223"]
        self.assertEqual([t for t, _, op, _ in eco if op == "eFunc_DistanceToPerso"][:3], [4204, 4208, 4233])
        for t in range(4209, 4230):
            self.assertTrue(any(x.startswith("223,Gen_YAL,ECO_au_revoir_r,142,")
                                for x in self.frames[t]["WORLD"][4:]))
            self.assertTrue(all(sum(abs(a-b) for a, b in zip(p, m.ECO)) > 26
                                for p in m.pose(self.frames[t-1])[:2]))
        with self.assertRaisesRegex(ValueError, "cadence"):
            m.instant_link(eco, edges, 4269, self.frames)

    def test_correction_needs_approach_and_room(self):
        q = m.fruit(self.frames[4818], 143)
        past = m.fruit(self.frames[4815], 143)
        for prior in (None, q, m.ROLL, (*past[:2], q[2]-.1), (past[0], q[1]+.3, past[2])):
            self.assertEqual(m.shoulder143(3, q, prior, 5), 5)
        self.assertEqual(m.shoulder143(4, q, past, 5), 5)
        self.assertEqual(m.shoulder143(3, q, past, 6), 6)
        for dx, dy in ((5, 0), (0, 2)):
            def offset(p):
                return p[0]+dx, p[1]+dy, p[2]
            self.assertEqual(m.shoulder143(3, offset(q), offset(past), 5), 5)

    def test_lost_support_latches_neutral(self):
        f = self.frames[4818]
        for bad in (dict(f, EXTRA=[*f["EXTRA"][:6], "0", *f["EXTRA"][7:]]),
                    dict(f, PLATFORM=["1", f["PLATFORM"][1].replace("R15", "R7")]),
                    dict(f, WORLD=f["WORLD"][:4]), self.frames[4854]):
            bot = m.Pilot(1, revision=12)
            for t in range(3, 4818, 3):
                bot.command(t, self.frames[t])
            self.assertEqual(bot.command(4818, bad), 0)
            self.assertTrue("lost" in bot.events or "stop" in bot.events)
            self.assertEqual(bot.command(4821, self.frames[4821]), 0)
            self.assertNotIn("exit143", bot.events)
