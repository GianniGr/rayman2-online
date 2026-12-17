"""In-memory survivor witnesses and optional read-only primary regressions."""
from collections import defaultdict
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from qa import razor_survivor as qa


ZERO = qa.flight.ZERO
BACK, STOP = 6301, 6316
M7 = "RAZOR_M7 5299 1 1 128 8"
RETURN = "RAZOR_RETURN 6301 1 1 40965 26 5 24"
ROOT = qa.live.ROOT/"buildlogs/evidence"


def visit():
    """One clean P1 return at a stationary P3; travel starts after placement."""
    r = SimpleNamespace(ledger=list(qa.flight.INTRO), last=STOP-1, living={}, frames={}, edges={},
                        peers=[SimpleNamespace(sent={})], ops=defaultdict(list),
                        seconds={}, axes={}, taps=[])
    r.ray = [(1, 1, 1, 14), (5007, 0, 1, 2), (5007, 1, 14, 4),
             (5195, 0, 2, 15), (5195, 1, 4, 2), (5195, 0, 15, 22), (5195, 1, 2, 1),
             (5299, 0, 22, 44), (5639, 0, 44, 45), (6303, 0, 2, 7)]
    r.ops[5299, 1] = [(1, "eProc_"+op, -1) for op in (
        "ChangeOneCustomBit", "ChangeOneCustomBit", "ActChangeSpoFlag", "ChangeMyComportAndMyReflex")]
    r.ops[5639, 1] = [(1, "eProc_ChangeMyComport", -1)]
    r.ops[5701, 1] = [(1, "eProc_PlayerIsDeadWithPlacement", -1)]
    for t in range(1, STOP):
        dead = int(5701 <= t < BACK)
        left = r.seconds[t] = (BACK-t+59)//60 if dead else 0
        x = max(0, t-BACK-2)*.1
        mask, gen, seq = 0, 0, 0
        if x:
            mask = gen = 1
            seq = 2200+(t-BACK-3)//3
            r.peers[0].sent[seq] = (6303+(seq-2200)*3, mask)
            r.axes[seq] = 32769
            r.taps.append(f"HEADING1 {t} 1 1 Rhop_10 1 1 {seq} 32769 -1 0")
            r.ops[t, 1] = [(1, "eCond_CollideWithGround", 1), (1, "eProc_ReadAnalogJoystick", -1)]
        if t == 5299:
            r.ledger.append(M7)
        if t == 5701:
            r.ledger.append("DEATH 5700 1")
        if t == BACK:
            r.ledger.extend(["RECOVER 6301 1 45 106 106", "OLD_HIT 6301 10",
                             "OLD_CONTACT 6301 0", RETURN, "LIFE 6301 0 0 4 4 2"])
        if t % 60 == 0 or t == 5701:
            r.ledger.append(f"LIFE {t} {dead} {left} 4 4 {dead}")
        health = (3 if t < 5195 else 0 if t < BACK else 30, 3, 6, 12)
        r.living[t] = {i: i for i in range(1, 5) if health[i-1]}
        r.frames[t] = qa.flight.Frame(
            None if 5299 <= t < BACK else ZERO, (210, 35, 201) if dead else (x, 120, 0),
            (10, 120, 0, 0, 120, 0, 5, 120, 0), health, (30,)*4, (mask, 0, 0, 0),
            (gen, seq)+(0,)*6, dead, None)
    return r


def recover(r):
    event = qa.life(r, STOP)
    result = qa.death_chain(r, STOP, r.seconds, event)
    result.update(qa.masks(event, result["m7"]))
    taps = qa.headings(r, r.taps, r.axes, event.back, STOP)
    qa.movement(r, event.back, STOP, taps, result)
    return result


class Survivor(unittest.TestCase):
    def test_selective_clear_and_actual_grounded_travel(self):
        r = visit()
        result = recover(r)
        self.assertEqual((result["custom_xor"], result["spo_xor"]), (0xa000, 2))
        self.assertEqual((result["support_seat"], result["support_tick"]), (3, BACK))
        self.assertAlmostEqual(result["witness"]["net_xy"], 1.2)
        self.assertEqual(result["witness"]["first"], 6304)
        r.ledger[r.ledger.index(M7)] = M7[:-1]+"10"
        r.ledger[r.ledger.index(RETURN)] = RETURN[:-2]+"26"
        self.assertEqual(recover(r)["spo_xor"], 0)

    def test_forged_receipts_or_partial_commit(self):
        r = visit()
        for old, new in [
                (M7, ""), (RETURN, ""), (RETURN, RETURN+"\n"+RETURN),
                (M7, M7.replace("5299", "5300")), (M7, M7.replace("128", "32896")),
                (M7, M7.replace("128", "-1")), (M7, M7.replace("128", "4294967296")),
                (M7, M7.replace("1 1", "2 1")), (RETURN, RETURN.replace("1 1 40965", "1 2 40965")),
                (RETURN, RETURN.replace("40965", "8197")), (RETURN, RETURN.replace(" 5 ", " 7 ")),
                (RETURN, RETURN[:-2]+"26"), (RETURN, RETURN[:-2]+"16"),
                ("DEATH 5700 1", "DEATH 5701 1"), ("DEATH 5700 1", "DEATH 5700 15"),
                ("RECOVER 6301 1 45 106 106", "RECOVER 6301 1 45 106 107"),
                ("OLD_CONTACT 6301 0", ""), ("LIFE 6301 0 0 4 4 2", "LIFE 6301 0 0 4 4 1"),
                ("LIFE 6301 0 0 4 4 2", "LIFE 6301 0 0 2 2 2")]:
            i = r.ledger.index(old)
            rows = r.ledger[:i]+new.splitlines()+r.ledger[i+1:]
            with self.subTest(edit=new), patch.object(r, "ledger", rows), self.assertRaises(ValueError):
                recover(r)

    def test_wrong_edges_p92_and_countdown(self):
        r = visit()
        for i in (6, 7, 8):
            with patch.object(r, "ray", r.ray[:i]+r.ray[i+1:]), self.assertRaises(ValueError):
                recover(r)
        for site in ((5299, 1), (5639, 1), (5701, 1)):
            with patch.dict(r.ops, {site: []}), self.assertRaises(ValueError):
                recover(r)
        with patch.dict(r.seconds, {5801: 0}), self.assertRaises(ValueError):
            recover(r)
        for t, change in [(5299, dict(vehicle=ZERO)), (5801, dict(dead=0)),
                          (BACK, dict(health=(1, 3, 6, 12))), (BACK, dict(xyz=(2, 120, 0))),
                          (6310, dict(vehicle=None)), (6310, dict(vehicle=qa.live.MOUNT))]:
            with self.subTest(t=t), patch.dict(r.frames, {t: r.frames[t]._replace(**change)}), \
                    self.assertRaises(ValueError):
                recover(r)

    def test_native_taps_are_not_just_keys(self):
        r = visit()
        for new in ("6304 1 1 Other 1 1 2200 32769 -1 0", "6304 1 1 Rhop_10 1 1 2200 32769 0 1",
                    "6304 1 1 Rhop_10 1 1 2200 32769 nan 0", "6304 1 1 Rhop_10 1 1 2200 1 1 0",
                    "6304 1 2 Rhop_10 1 1 2200 32769 -1 0", "6304 1 1 Rhop_10 1 2 2200 32769 -1 0",
                    "6304 1 1 Rhop_10 0 1 2200 32769 -1 0", "6304 1 1 Rhop_10 1 1 2201 32769 -1 0"):
            with self.subTest(tap=new), patch.object(r, "taps", ["HEADING1 "+new]+r.taps[1:]), \
                    self.assertRaises(ValueError):
                recover(r)
        with patch.object(r, "taps", r.taps[:1]*12), self.assertRaises(ValueError):
            recover(r)
        with patch.dict(r.peers[0].sent, {2200: (6300, 1)}), self.assertRaises(ValueError):
            recover(r)

    def test_no_credit_for_placement_knockback_vertical_or_jitter(self):
        r = visit()
        for dx, dz in ((0, 0), (0, .1), (.001, 0), (-.1, 0), (2, 0)):
            poses = {t: r.frames[t]._replace(xyz=(dx*(t-BACK), 120, dz*(t-BACK)))
                     for t in range(BACK+1, STOP)}
            with self.subTest(dx=dx, dz=dz), patch.dict(r.frames, poses), self.assertRaises(ValueError):
                recover(r)
        for op in (("eCond_CollideWithGround", 0), ("eCond_IsZDMCollideWithGround", 1),
                   ("eProc_ProposeAbsoluteSpeedXY", -1), ("eCond_CollideWithNothing", 1)):
            rows = [(1, *op), (1, qa.READ, -1)]
            with patch.dict(r.ops, {(6310, 1): rows}), self.assertRaises(ValueError):
                recover(r)

    def test_mount_is_not_a_survivor(self):
        r = visit()
        r.ride = []
        r.scenes = dict.fromkeys(r.frames, 0)
        r.visit = dict(removed=[], retired=[])
        with patch.object(qa.flight, "mounted_flags", return_value=[]) as flags:
            qa.on_foot(r, STOP)
            flags.return_value = [(6302, 0, 1)]
            with self.assertRaises(ValueError):
                qa.on_foot(r, STOP)
            flags.return_value = []
            r.ops[6302, 24] = [(1, "eProc_SetMainActor", -1)]
            with self.assertRaises(ValueError):
                qa.on_foot(r, STOP)


class Controller(unittest.TestCase):
    def test_true_gate_must_follow_earned_i24(self):
        action = (1, "eMetaAction_ExecuteAction", -1)
        r = SimpleNamespace(returns={100: SimpleNamespace(phase=4)}, ops={
            (100, 20): [(1, "eProc_SubHitPoints", -1), (1, "eCond_Greater", 1),
                        (1, "eProc_ChangeMyComportReflex", -1), action],
            (101, 20): [action],
            (102, 20): [action, qa.P69, (1, "eCond_Lesser", 0)],
            (103, 20): [(1, "eCond_Lesser", 1), (1, "eCond_IsInComport", 0), qa.WAIT]})
        out = {}
        qa.gate(r, 102, 100, 103, out)
        self.assertEqual(out["false_comparisons"], 1)
        for t, ops in ((101, []), (102, [qa.P69]), (103, [qa.WAIT]),
                       (103, [(1, "eCond_Lesser", 0), (1, "eCond_IsInComport", 0), qa.WAIT]),
                       (103, [(1, "eCond_Lesser", 1), (1, "eCond_IsInComport", 1), qa.WAIT])):
            with patch.dict(r.ops, {(t, 20): ops}), self.assertRaises(ValueError):
                qa.gate(r, 102, 100, 103, {})

    def test_hold_and_dispatch_order_are_independent_of_edge(self):
        f = visit().frames[BACK]
        r = SimpleNamespace(frames={6399: f, 6400: f._replace(vehicle=None), 6401: f._replace(vehicle=None)},
                            ledger=qa.flight.INTRO+["PAUSE 6400 1 0"], living={6400: {1}, 6401: {1}},
                            calls=["Rhop_10 6400 20 1 eMetaAction_FrozenWait -1",
                                   "Rhop_10 6400 18 1 eProc_ActivateObject -1",
                                   "Rhop_10 6400 51 4 eProc_ChangeMyComport -1"],
                            ops={(6400, 18): [(1, "eProc_ActivateObject", -1),
                                              (1, "eProc_DesactivateObject", -1)],
                                 (6400, 51): [(4, qa.CHANGE, -1)], (6401, 51): [qa.P69],
                                 (6401, 20): [qa.WAIT]})
        marks = dict(wait=6400, controller_on=6400, start=6400, speaker_on=6401, play=6401)
        qa.activation(r, 6400, 6401, marks)
        for mark in marks:
            with patch.dict(marks, {mark: 6399}), self.assertRaises(ValueError):
                qa.activation(r, 6400, 6401, marks)
        with patch.object(r, "calls", r.calls[::-1]), self.assertRaises(ValueError):
            qa.activation(r, 6400, 6401, marks)
        with patch.dict(r.frames, {6400: f}), self.assertRaises(ValueError):
            qa.activation(r, 6400, 6401, marks)


class Primary(unittest.TestCase):
    def primary(self, suffix):
        folder = ROOT/("diagnostic-razor-"+suffix)
        if not folder.is_dir():
            self.skipTest(f"primary unavailable: {folder}")
        return folder

    def test_recorded_stall(self):
        folder = self.primary("ipw0_3qb")
        self.assertIn("recording", qa.audit(folder, host_sha256="0"*64)["missing"])
        out = qa.audit(folder, host_sha256="8c05ad239e7c1bae82929a6d9bb76e736558cc645e2ee6e7dd3ff26066cb0f93")
        self.assertFalse(out["verified"] or out["receipts_verified"] or out["mobility_verified"]
                         or out["c2_reached"], out)
        self.assertEqual(set(out["missing"]), {"receipts", "mobility", "c2"}, out)
        info = out["recovery"]
        self.assertEqual((info["m7"], info["p92"], info["returned"]), (9703, 10105, 10705))
        self.assertEqual((info["support_seat"], info["support_tick"]), (3, 10658))
        self.assertEqual((info["directional_heading_ticks"], info["ground_ticks"],
                          info["physical_ticks"], info["max_xy_from_placement"]), (445, 0, 0, 0))
        self.assertEqual(info["collide_with_nothing_true"], 38213)
        self.assertEqual(out["c2"]["returns"], [6889, 9298, 11405])
        self.assertEqual(out["c2"]["false_comparisons"], 18405)

    def test_one_large_xy_jump_is_not_mobility(self):
        out = qa.audit(self.primary("1aysicrr"))
        self.assertFalse(out["mobility_verified"] or out["c2_reached"], out)
        info = out["recovery"]
        self.assertGreater(info["max_xy_from_placement"], 8)
        self.assertEqual((info["directional_heading_ticks"], info["physical_ticks"],
                          info["ground_ticks"], info["witness"]), (171, 0, 0, None))

    def test_actual_c2_without_p1_return(self):
        out = qa.audit(self.primary("pmyw5jkj"))
        self.assertTrue(out["c2_reached"], out)
        self.assertEqual((out["c2"]["start"], out["c2"]["play"]), (10633, 10634))
        self.assertFalse(out["verified"] or out["receipts_verified"] or out["mobility_verified"])


if __name__ == "__main__":
    unittest.main()
