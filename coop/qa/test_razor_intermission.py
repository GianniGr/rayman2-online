"""Disposable wire fixtures and read-only regression checks for the OSRI1 audit."""
from contextlib import redirect_stdout
from copy import copy
from io import BytesIO, StringIO
import json
from pathlib import Path
import tempfile
import unittest

from qa import razor_intermission as ri, test_razor_live as wire


TRACE = """EDGE 5380 Rhop_10 20 16 19 1 2 3
EDGE 5381 Rhop_10 20 16 19 1 3 2
EDGE 5382 Rhop_10 20 16 19 0 13 24
EDGE 5382 Rhop_10 51 15 39 0 1 6
EDGE 5383 Rhop_10 51 15 39 0 6 4
EDGE 5384 Rhop_10 49 15 38 0 1 2
EDGE 5385 Rhop_10 49 15 38 0 2 3
EDGE 5386 Rhop_10 49 15 38 0 3 2
EDGE 5387 Rhop_10 51 15 39 0 4 2
EDGE 5387 Rhop_10 49 15 38 0 2 1
EDGE 5387 Rhop_10 49 15 38 0 1 2
EDGE 5390 Rhop_10 20 16 19 0 24 6
EDGE 5420 Rhop_10 20 16 19 0 6 8
EDGE 5420 Rhop_10 20 16 19 1 2 1
"""
WATCH = """Rhop_10 5380 20 1 eProc_ChangeMyComportReflex -1
Rhop_10 5380 20 1 eMetaAction_ExecuteAction -1
Rhop_10 5382 20 1 eProc_ChangeMyComport -1
Rhop_10 5382 20 1 eMetaAction_FrozenWait -1
Rhop_10 5382 51 4 eProc_ChangeMyComport -1
Rhop_10 5383 51 1 eProc_ActivateObject -1
Rhop_10 5383 51 1 eProc_ChangeMyComport -1
Rhop_10 5384 51 3 eProc_DesactivateObject -1
Rhop_10 5384 49 1 eProc_ChangeMyComport -1
Rhop_10 5385 49 1 eProc_ChangeMyComport -1
Rhop_10 5386 49 2 eProc_ChangeMyComport -1
Rhop_10 5387 51 3 eFunc_TextAffiche -1
Rhop_10 5387 51 3 eCond_Different 1
Rhop_10 5387 51 3 eKeyWord_Break -1
Rhop_10 5387 51 3 eCond_Equal 1
Rhop_10 5387 51 3 eProc_ChangeOneCustomBit -1
Rhop_10 5387 51 3 eProc_SetActionReturn -1
Rhop_10 5387 51 3 eProc_ChangeMyComport -1
Rhop_10 5387 49 1 eProc_SetHitPointsMax -1
Rhop_10 5387 49 1 eProc_ChangeMyComport -1
Rhop_10 5387 49 1 eProc_DesactivateObject -1
Rhop_10 5387 49 1 eProc_SetHitPointsMax -1
Rhop_10 5387 49 1 eProc_ChangeMyComport -1
Rhop_10 5388 51 3 eProc_ActivateObject -1
Rhop_10 5388 51 6 eProc_KillPerso -1
Rhop_10 5390 20 1 eProc_ChangeMyComport -1
Rhop_10 5420 20 2 eProc_ChangeMyComportAndMyReflex -1
"""
EVENTS = {
    5012: ["SET 20 20 1 -1 110 24 0 1 1 20 2 18 -1 24",
           "MAX 20 20 1 -1 110 24 24 1 1 20 2 21 -1 24"],
    5382: ["WAIT 20 20 1 -1 110 54 60 1 1 24 2 19 -1 100",
           "FORCED_ON 0 51 0 8 14 0 0 0 1 0 0 -1 -1 0",
           "ACTIVATE 18 51 1 8 14 0 0 1 1 0 2 5 -1 1",
           "CHANGE_CALL 51 51 4 -1 14 0 0 1 1 1 0 25 0 69"],
    5383: ["FORCED_ON 0 49 0 8 14 0 0 0 1 0 0 -1 -1 0",
           "ACTIVATE 51 49 1 8 14 0 0 1 1 6 0 54 0 1",
           "CHANGE_CALL 51 51 1 -1 46 0 0 1 1 6 0 159 0 69"],
    5384: ["FORCED_OFF 0 20 0 110 104 54 60 0 1 0 0 -1 -1 0",
           "DEACTIVATE 51 20 3 110 104 54 60 1 1 4 0 891 1501 0",
           "CHANGE_CALL 49 49 1 -1 46 0 0 1 1 1 1 26 -1 69"],
    5385: ["CLEAR 0 20 0 104 104 54 60 0 1 0 0 -1 -1 0",
           "CHANGE_CALL 49 49 1 -1 46 0 0 1 1 2 1 64 -1 69"],
    5386: ["CHANGE_CALL 49 49 2 -1 46 0 0 1 1 3 1 14 -1 69"],
    5387: ["CHANGE_CALL 51 51 3 -1 46 0 0 1 1 4 0 940 104 69",
           "MAX 49 49 1 -1 46 0 0 1 1 2 1 40 -1 0",
           "CHANGE_CALL 49 49 1 -1 46 0 0 1 1 2 1 45 -1 69",
           "FORCED_OFF 0 49 0 46 40 0 0 0 1 0 0 -1 -1 0",
           "DEACTIVATE 49 49 1 46 40 0 0 1 1 1 1 47 -1 0",
           "MAX 49 49 1 -1 40 0 0 1 1 1 1 21 -1 0",
           "CHANGE_CALL 49 49 1 -1 40 0 0 1 1 1 1 26 -1 69"],
    5388: ["FORCED_ON 0 20 0 104 110 54 60 0 1 0 0 -1 -1 0",
           "ACTIVATE 51 20 3 104 110 54 60 1 1 2 0 6 104 1",
           "KILL_CALL 51 51 6 -1 46 0 0 1 1 2 0 22 104 139",
           "KILLED 0 51 0 46 43 0 0 0 1 0 0 -1 -1 3"],
    5390: ["CHANGE_CALL 20 20 1 -1 110 54 60 1 1 24 2 21 -1 69"],
    5391: ["SET 20 20 1 -1 110 18 60 1 1 6 2 36 -1 18",
           "MAX 20 20 1 -1 110 18 24 1 1 6 2 39 -1 24"],
}


def fixture(folder):
    wire.capture(folder)
    with (folder/"a.life.log").open("w") as stream:
        stream.write("PAUSE 3 1 0\n")
        for t in range(60, 5501, 60):
            if t == 5040:
                stream.write("PAUSE 5007 0 0\n")
            stream.write(f"LIFE {t} 0 0 0 0 0\n")
    wire_pools = wire.fixture()["pools"]
    plan = folder/"route.json"
    plan.write_text(json.dumps(dict(json.loads(plan.read_bytes()), host_sha256="a"*64)))
    trace = wire.START.replace("EDGE 3 ", "EDGE 1 Rhop_10 18 15 17 1 1 2\nEDGE 3 ")
    trace += wire.HANDOFF.split("EDGE 5380")[0] + TRACE
    (folder/"a.trace").write_text(trace)
    ai = folder/"a.trace.ai"
    calls = sorted(ai.read_text().splitlines()+WATCH.splitlines(), key=lambda s: int(s.split()[1]))
    ai.write_text("\n".join(calls)+"\n")
    (folder/"scaling.log").write_text("SCALE Rhop_10 5013 20 Rhop SUN_Rhop_MK1 4 24 24 24 60 60 0 0\n"
                                      "SCALE Rhop_10 5392 20 Rhop SUN_Rhop_MK1 4 24 18 24 45 60 0 0\n")
    # All five WORLD streams show only the bodies under the dynamic root.
    for path in [folder/"host.world.log", *folder.glob("peer-*.log")]:
        rows = path.read_bytes().splitlines(True)
        for i, row in enumerate(rows):
            if row.startswith(b"WORLD "):
                t = int(row.split()[1])
                if t == 5384:
                    rows[i] = row.replace(b",110,", b",104,")
                if 5385 <= t < 5388:
                    rows[i] = b"WORLD %d 12 12 0 0\n" % t
                if t >= 5382:
                    actors = rows[i].split()[6:]
                    if t >= 5383:
                        actors.append(b"49,Gen_Cinematique,THX_BlaBla,%d,0,0,0,0,0" %
                                      (46 if t < 5387 else 40))
                    actors.append(b"51,Gen_Cinematique,OLD_THX,%d,0,0,0,0,0" %
                                  (46 if t < 5388 else 43))
                    rows[i] = b"WORLD %d 12 12 %d 0 " % (t, len(actors))+b" ".join(actors)+b"\n"
        path.write_bytes(b"".join(rows))

    r = ri.recording(folder)
    out = []
    phase = {(20, 0): 1, (20, 1): 2, (49, 0): 1, (51, 0): 1}
    hits = 0
    for t in range(1, 5501):
        def emit(s):
            out.append(f"OSRI1 {len(out)+1} {t} {s}\n")

        hp, maximum = wire_pools.get(t, (10, 0))
        if t in (5220, 5300, 5380):
            hits += 1
            cursor = 107 if t == 5220 else 117
            emit(f"EVENT SUB 20 20 1 -1 110 {hp} 60 1 1 {phase[20, 0]} 2 {cursor} -1 2")
            emit(f"LOSS 3 {hp+2} {hp} 2 0 4 2 1")
        if t == 5382:
            emit("EVENT CHANGE_CALL 20 20 1 -1 110 54 60 1 1 13 2 133 -1 69")
        for event in EVENTS.get(t, []):
            if t not in (5382, 5387):
                emit("EVENT "+event)
        for i, edge in enumerate(r.edges.get(t, [])):
            if t == 5387:
                for event in (EVENTS[t][:1], EVENTS[t][1:3], EVENTS[t][3:])[i]:
                    emit("EVENT "+event)
            emit("EDGE "+" ".join(map(str, edge)))
            phase[edge.id, edge.reflex] = edge.new
            if t == 5382 and edge.id == 20:
                for event in EVENTS[t]:
                    emit("EVENT "+event)
        emit(f"FRAME {t} {r.scenes[t]} {50 if r.scenes[t] else 0} 0 1")
        flags = 104 if 5384 <= t < 5388 else 110
        root = 2 if 5385 <= t < 5388 else 1
        tracker = f"3 {hp}" if t >= 5012 else "0 -1"
        emit(f"BODY 20 1 {root} 1 0 1 16 19 {flags} 0 2 {hp} {maximum} "
             f"{phase[20, 0]} 25 {phase[20, 1]} 4 {tracker}")
        speaker = 46 if 5383 <= t < 5387 else 40
        controller = 40 if t < 5382 else 46 if t < 5388 else 43
        emit(f"BODY 49 1 {1 if t >= 5383 else 2} 1 0 1 15 38 {speaker} 0 2 0 0 {phase[49, 0]} 3 1 1 0 -1")
        emit(f"BODY 51 1 1 1 0 1 15 39 {controller} 0 3 0 0 {phase[51, 0]} 9 0 0 0 -1")
        # 1501 is observed at dispatch, not necessarily still present at flush.
        emit(f"C2 {int(t < 5382)} {hits if t < 5391 else 0} 0 0 0 0 "
             f"{104 if t >= 5387 else 0} {int(t >= 5387)} 1 1")
    path = folder/"intermission.log"
    path.write_bytes("".join(out).encode("ascii"))
    return r, path


class Intermission(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        cls.r, cls.path = fixture(cls.folder)
        cls.h = ri.timeline(cls.r)
        ri.rebounds(cls.r, cls.h)
        cls.samples = {}
        with cls.path.open("rb") as stream:
            for group in ri.groups(stream):
                if group[0] >= 5012:
                    cls.samples[group[0]] = group

    def test_shortcut_to_finish_is_not_a_complete_round_trip(self):
        result = ri.audit(self.folder)
        self.assertFalse(result["intermission_verified"])
        self.assertEqual(result["missing"], ["incomplete 22-plan C2 playback"])
        self.assertFalse(result["victory"] or result["campaign_completion"])
        self.assertEqual(result["observed"]["playback_ticks"], 4)
        native = result["native"]
        self.assertEqual(native["off_ticks"], 4)
        self.assertEqual(native["events"]["reactivate"], 5388)
        self.assertEqual(native["events"]["ready"], 5420)
        self.assertEqual([x["after"] for x in native["losses"]], [58, 56, 54])
        self.assertTrue(any(x["root"] == 2 and not x["published"] for x in native["membership"]))
        with self.assertRaisesRegex(ValueError, "unverified C2|unexplained pool assignment"):
            ri.live.audit(self.folder)

    def test_strict_framing(self):
        raw = self.path.read_bytes()
        for a, b in ((b"OSRI1 1 ", b"OSRI1 2 "), (b"OSRI1 1 1 ", b"OSRI1 1 2 "),
                     (b"FRAME 1 ", b"FRAME 01 "), (b"BODY 20 ", b"BODY 49 "),
                     (b"FRAME ", b"FRAME  "), (b"\n", b"\r\n"), (b"EDGE ", b"OTHER ")):
            with self.subTest(edit=b), self.assertRaises(ValueError):
                next(ri.groups(BytesIO(raw.replace(a, b, 1))))
        for end in (b"", b"OSRI1 1 1 FRAME 1 0 0 0 1\n", b"OSRI1 1 1 FRAME 1 0 0 0 1"):
            with self.assertRaises(ValueError):
                list(ri.groups(BytesIO(end)))

    def reject(self, t, fn, reason):
        audit = ri.Intermission(self.r, self.h, {})
        audit.mark("gate_R2", 1)
        for k in range(5012, t):
            audit.sample(*self.samples[k])
        sample = list(self.samples[t])
        sample[1] = sample[1].copy()
        fn(sample)
        with self.assertRaisesRegex(ValueError, reason):
            audit.sample(*sample)

    def test_identity_life_and_visibility(self):
        for index, fields, reason in [
                (2, dict(tick=5386), "global"), (2, dict(skip=1), "skip"), (2, dict(scan=0), "scan"),
                (3, dict(matches=2), "BODY"), (3, dict(same=0), "BODY"), (3, dict(root=0), "BODY"),
                (3, dict(depth=2, parent=18), "BODY"), (3, dict(init=5), "policy"),
                (3, dict(hp=52), "raw shell"), (3, dict(life=4), "tracker"),
                (3, dict(life=0, tracked=-1), "tracker"), (3, dict(flags=110), "flags/root"),
                (3, dict(intel=0), "phase"), (3, dict(reflex=3), "phase"),
                (4, dict(model=39), "BODY"), (5, dict(same=0), "BODY"),
                (6, dict(shell=0), "links"), (6, dict(speaker=-1), "links"),
                (6, dict(hits=2), "D34"), (6, dict(gate=1), "gate")]:
            with self.subTest(index=index, edit=fields):
                self.reject(5385, lambda s: s.__setitem__(index, s[index]._replace(**fields)), reason)
        self.reject(5384, lambda s: s.__setitem__(3, s[3]._replace(flags=72)), "WORLD/BODY")
        self.reject(5392, lambda s: s.__setitem__(3, s[3]._replace(hp=18, maximum=24)), "WORLD/BODY")

    def test_ordered_native_dispatch_and_loss(self):
        for t, index, fields, reason in [
                (5220, 1, dict(owner=3), "LOSS"), (5220, 1, dict(cause=0), "LOSS"),
                (5220, 1, dict(life=4), "LOSS"), (5220, 1, dict(same=0), "LOSS"),
                (5220, 0, dict(arg=1), "subtraction"), (5382, 1, dict(count=24), "EDGE"),
                (5382, 2, dict(arg=101), "wait"), (5384, 1, dict(cursor=863), "unbound"),
                (5384, 1, dict(signal=1502), "unbound"), (5384, 1, dict(source=0), "identity"),
                (5384, 1, dict(caller=55), "identity"), (5384, 1, dict(before=104), "unbound"),
                (5387, 0, dict(signal=1501), "finish"), (5388, 1, dict(cursor=-1), "unbound"),
                (5391, 0, dict(arg=19), "SET")]:
            with self.subTest(frame=t, edit=fields):
                self.reject(t, lambda s: s[1].__setitem__(index, s[1][index]._replace(**fields)), reason)
        self.reject(5220, lambda s: s[1].pop(1), "LOSS")
        self.reject(5384, lambda s: s[1].pop(0), "unbound")
        self.reject(5385, lambda s: s[1].pop(0), "hierarchy")
        self.reject(5391, lambda s: s[1].reverse(), "out-of-order")
        for op in ("KILLED", "INIT", "RETIRED"):
            event = ri.Event(op, 0, 20, 0, 104, 104, 54, 60, 0, 1, 0, 0, -1, -1, 2)
            self.reject(5385, lambda s: s[1].append(event), op)

    def test_advance_needs_signal_dispatch_increment_and_reset(self):
        r = copy(self.r)
        r.ops = {(1, 51): [(3, "eFunc_TextAffiche", -1), (3, "eCond_Different", 1),
                           (3, "eKeyWord_Break", -1), (3, "eCond_Equal", 0)],
                 (2, 51): [(3, "eCond_Alw_IsMine", 1), (3, "eProc_KillPerso", -1),
                           (3, "eCond_Lesser", 1)],
                 (3, 51): [(3, "eFunc_TextAffiche", -1)]}
        start = self.samples[5385][-1]._replace(signal=110, finish=2)
        step = start._replace(index=1)
        settled = step._replace(signal=0, finish=0)
        for rows, reason in [
                ([start._replace(signal=104)], "D96/D110"),
                ([start._replace(finish=0)], "D96/D110"),
                ([step], "unbound"),
                ([settled], "D83"),
                ([start, start], "increment"),
                ([start, step._replace(index=2)], "increment"),
                ([start, settled], "lost"),
                ([start, step, step], "unsettled"),
                ([start, step, settled._replace(index=0)], "unsettled")]:
            with self.subTest(rows=rows), self.assertRaisesRegex(ValueError, reason):
                advances = []
                for t, c in enumerate(rows, 1):
                    ri.check_plan(r, t, c, advances)
        advances = []
        for t, c in enumerate((start, step, settled), 1):
            ri.check_plan(r, t, c, advances)
        self.assertEqual(advances[0]["settled"], 3)
        with self.assertRaisesRegex(ValueError, "unbound"):
            ri.check_plan(r, 4, step, advances)

    def test_cleanup_kill_and_reset_are_independent_receipts(self):
        self.reject(5387, lambda s: s[1].pop(5), "forced operation")
        self.reject(5387, lambda s: s[1].pop(7), "#49 cleanup")
        self.reject(5387, lambda s: s.__setitem__(6, s[6]._replace(signal=0)), "104 finish")
        self.reject(5388, lambda s: s[1].pop(0), "unbound")
        self.reject(5388, lambda s: s[1].__setitem__(1, s[1][1]._replace(signal=0)), "unbound")
        self.reject(5388, lambda s: s[1].pop(), "shutdown")
        self.reject(5388, lambda s: s[1].__setitem__(3, s[1][3]._replace(arg=2)), "controller kill")
        self.reject(5391, lambda s: s.__setitem__(6, s[6]._replace(hits=3)), "D34")
        self.reject(5392, lambda s: s.__setitem__(6, s[6]._replace(finish=0)), "stale")

    def test_second_arena_d34_needs_both_tests_wait_and_delayed_edges(self):
        wait = (3, "eMetaAction_ExecuteAction", -1)
        bit = (3, "eCond_IsCustomBitSet", 1)
        start = [(3, op, -1) for op in ("eProc_FixePositionPerso", "eFunc_GetModuleAbsolutePosition",
                                        "eFunc_VecteurLocalToGlobal")]*2 + [
            bit, bit, (3, "eCond_Et", 1), (3, "eCond_IsCustomBitSet", 0),
            (3, "eProc_SendSoundRequest", -1), (3, "eCond_IsCustomBitSet", 0),
            (3, "eFunc_GenerateObject", -1), (3, "eCond_IsValidObject", 1),
            (3, "eProc_ChangeOneCustomBit", -1), (3, "eFunc_GetTime", -1), wait]
        end = [wait] + [(3, op, -1) for op in (
            "eProc_SendSoundRequest", "eProc_ChangeAction", "eProc_SetMechanicGravityFactor",
            "eProc_ImposeSpeed", "eProc_SetActionReturn", "eProc_ChangeMyComportAndMyReflex")]
        edges = [ri.Edge(20, 0, 8, 9, 25, 1), ri.Edge(20, 1, 1, 2, 4, 1)]

        def replay(first=start, hold=(wait,), finish=end, changes=edges, count=1):
            r = copy(self.r)
            r.ops = {**r.ops, (5421, 20): first, (5422, 20): list(hold), (5423, 20): finish}
            r.edges = {**r.edges, 5423: changes}
            audit = ri.Intermission(r, self.h, {})
            audit.mark("gate_R2", 1)
            for t in range(5012, 5421):
                audit.sample(*self.samples[t])
            for t in (5421, 5422, 5423):
                group = list(self.samples[t])
                group[-1] = group[-1]._replace(hits=count if t == 5421 else 1)
                if t == 5423:
                    group[1] = changes
                    group[3] = group[3]._replace(intel=9, reflex=2 if len(changes) == 2 else 1)
                audit.sample(*group)
            audit.finish()
            return audit.out

        out = replay()
        self.assertEqual(out["falls"], [dict(start=5421, from_intel=8, transition=5423)])
        self.assertEqual([x["frame"] for x in out["losses"]], [5220, 5300, 5380])
        for change in (dict(first=[]), dict(first=start[:6]+start[7:]), dict(first=start[:-1]),
                       dict(first=start[:9]+start[-2:]), dict(first=start[:14]+start[15:]),
                       dict(hold=()), dict(finish=end[:-1]), dict(changes=edges[:1]),
                       dict(count=0), dict(count=2)):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "D34"):
                replay(**change)

    def test_world_cannot_hide_restoration_or_replay_an_inactive_copy(self):
        for t, row in [(5385, (104, 54, 60)), (5388, None), (5391, None), (5392, (110, 18, 24))]:
            r = copy(self.r)
            r.world = dict(self.r.world)
            r.world[t] = dict(r.world[t])
            if row is None:
                del r.world[t][20]
            else:
                r.world[t][20] = row
            result = dict(observed=ri.timeline(r), missing=[])
            ri.inspect_native(r, self.path, result)
            with self.subTest(t=t):
                self.assertIn("WORLD", result["missing"][0])
                self.assertIn(str(t), result["missing"][0])

    def test_only_a_later_correlated_ride_death_can_explain_wipe(self):
        from qa import test_razor_flight as ride
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            ride.fixture(folder, True)
            report = ri.audit(folder)
            self.assertTrue(report["intermission_verified"], report["missing"])
            self.assertEqual(report["native"]["paired"], ride.DEATH+89)
            self.assertEqual(report["life"]["death"], ride.DEATH)
            self.assertFalse(report["victory"] or report["campaign_completion"])
            r = ri.recording(folder)
            h = ri.timeline(r)
            ri.rebounds(r, h)
            self.assertEqual(report["life"]["crash"], ride.STOP)
            for old, new, reason in [
                    ("PAUSE 5382 1 0", "PAUSE 5383 1 0", "pause"),
                    ("PAUSE 5382 1 0", None, "pause"),
                    ("LIFE 5400 0 0 0 0 0", None, "periodic"),
                    ("LIFE 5400 0 0 0 0 0", "LIFE 5400 0 0 15 15 0", "paused LIFE"),
                    ("DEATH 5526 15", "DEATH 5525 15", "DEATH/LIFE"),
                    ("DEATH 5526 15", "UNOWNED 5526", "UNOWNED"),
                    ("LIFE 5527 15 0 0 0 4", None, "DEATH/LIFE")]:
                bad = copy(r)
                bad.ledger = [new if row == old else row for row in r.ledger if row != old or new]
                with self.subTest(old=old, new=new), self.assertRaisesRegex(ValueError, reason):
                    ri.check_life(bad, h)
            r.ops.pop((ride.DEATH, 24))
            with self.assertRaisesRegex(ValueError, "P92"):
                ri.check_life(r, h)

    def test_advance_cannot_replace_finish_or_reactivation(self):
        for t, signal, finish, reason in [(5383, 110, 2, "advance"), (5385, 110, 1, "finish"),
                                          (5385, 0, 2, "advance"), (5385, 110, 3, "links"),
                                          (5387, 110, 2, "finish"), (5387, 104, 0, "finish")]:
            with self.subTest(frame=t, signal=signal, finish=finish):
                self.reject(t, lambda s: s.__setitem__(6, s[6]._replace(signal=signal, finish=finish)),
                            reason)
        # A normal 4->2 plus a live-looking BODY cannot replace the I2r3 call.
        self.reject(5388, lambda s: s[1].__delitem__(slice(0, 2)), "controller kill")

    def test_sector_absence_requires_both_events_and_immediate_reinsertion(self):
        def leave(sample):
            for i in (4, 5):
                sample[i] = sample[i]._replace(root=2, flags=42)
                sample[1].append(ri.Event("SECTOR_OFF", 0, sample[i].id, 0, 46, 42,
                                          0, 0, 0, 1, 0, 0, -1, -1, 0))

        def partial(sample):
            leave(sample)
            sample[1].pop()

        for mutate, reason in [(partial, "sector SECTOR_OFF"), (leave, "sector INSERT")]:
            audit = ri.Intermission(self.r, self.h, {})
            audit.off = 5384
            sample = list(self.samples[5385])
            sample[1] = []
            mutate(sample)
            with self.assertRaisesRegex(ValueError, reason):
                audit.sector_gap(5385, sample[1], sample[4], sample[5])
                audit.sector_gap(5386, [], *self.samples[5386][4:6])

    def test_bad_dispatch_never_resyncs_or_hides_later_observations(self):
        raw = self.path.read_bytes()
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"bad.log"
            path.write_bytes(raw.replace(b"891 1501 0\n", b"891 1502 0\n"))
            report = dict(observed=ri.timeline(self.r), missing=[])
            ri.inspect_native(self.r, path, report)
            self.assertIn("unbound #51 DEACTIVATE", report["missing"][0])
            self.assertNotIn("reactivate", report["native"]["events"])
            events = report["observed"]["osri1_shell_events"]
            self.assertIn((5388, "ACTIVATE"), [(e["frame"], e["op"]) for e in events])
            # A clean EOF on a C2 row can still be one complete flush short.
            path.write_bytes(b"".join(raw.splitlines(True)[:-5]))
            with self.assertRaisesRegex(ValueError, "ends at 5499, WORLD at 5500"):
                ri.inspect_native(self.r, path, dict(observed=ri.timeline(self.r), missing=[]))

    def test_no_native_substitute_for_rebound_or_wire(self):
        r = copy(self.r)
        r.impact = [s for s in r.impact if not s.startswith("REBOUND 5300 ")]
        with self.assertRaisesRegex(ValueError, "missing REBOUND"):
            ri.rebounds(r, self.h)
        r = copy(self.r)
        r.peers = [copy(p) for p in r.peers]
        r.peers[3].fire = []
        with self.assertRaisesRegex(ValueError, "shooter input"):
            ri.rebounds(r, self.h)
        missing = self.folder/"missing.osri1"
        with redirect_stdout(StringIO()) as output:
            self.assertEqual(ri.main([str(self.folder), "--sidecar", str(missing)]), 1)
        self.assertFalse(json.loads(output.getvalue())["intermission_verified"])

    def test_r19_advances_through_eof_without_reactivation(self):
        folder = ri.live.ROOT/"buildlogs/evidence/diagnostic-razor-dvu0djrt"
        if not folder.exists():
            self.skipTest("local R19 capture absent")
        with redirect_stdout(StringIO()) as output:
            self.assertEqual(ri.main([str(folder)]), 1)
        result = json.loads(output.getvalue())
        self.assertFalse(result["intermission_verified"] or result["victory"])
        self.assertEqual(result["missing"][0], "missing native finish_call through 20000")
        self.assertIn("reactivation", " ".join(result["missing"]))
        self.assertEqual([x["frame"] for x in result["verified_returns"]], [6944, 10944, 11798])
        native, h = result["native"], result["observed"]
        self.assertEqual((native["paired"], h["open_playback_window"], native["open_off_window"]),
                         (20000, 6974, 6973))
        self.assertNotIn("reactivate", native["events"])
        self.assertNotIn("off_ticks", native)
        self.assertEqual(native["sector_gaps"], [dict(off=14681, insert=14682),
                                                 dict(off=15650, insert=15651)])
        self.assertEqual(native["membership"][-1], dict(first=14344, last=20000, ticks=5657,
                         root=2, flags=72, hp=54, maximum=60, intel=24, reflex=2, life=1, published=False))
        advances = h["plan_advances"]
        self.assertEqual([a["index"] for a in advances], list(range(20)))
        self.assertEqual(sum(a["last"]-a["first"]+1 for a in advances), 41)
        self.assertEqual(advances[0]["first"], 13498)
        self.assertEqual(advances[-1], dict(first=19683, ack=19684, increment=19685, last=19685,
                                            settled=19686, index=19, signal=110, d110=2))
        self.assertEqual(native["dialogue_pages"][-1]["index"], 20)

    def test_r20_full_restoration_and_unowned_crash(self):
        folder = ri.live.ROOT/"buildlogs/evidence/diagnostic-razor-yj0bt8py"
        if not folder.exists():
            self.skipTest("local R20 capture absent")
        result = ri.audit(folder)
        self.assertTrue(result["intermission_verified"], result["missing"])
        self.assertFalse(result["victory"] or result["campaign_completion"])
        self.assertEqual(result["life"], dict(pause=8851, release=None, crash=16681,
                                             death=None, unowned=403, first_unowned=16713))
        native, h = result["native"], result["observed"]
        self.assertEqual([x["frame"] for x in result["verified_returns"]], [6051, 6899, 8615])
        self.assertEqual((native["paired"], h["playback_ticks"], native["off_ticks"]),
                         (30000, 7553, 7556))
        self.assertEqual([a["index"] for a in h["plan_advances"]], list(range(22)))
        self.assertEqual(h["plan_advances"][-1]["settled"], 16280)
        self.assertEqual([(x["first"], x["root"], x["hp"], x["published"])
                          for x in native["membership"]],
                         [(8851, 1, 54, True), (8853, 1, 54, True), (10169, 2, 54, False),
                          (16409, 1, 54, True), (16410, 1, 18, True)])
        for key, t in dict(deactivate=8853, end=16405, speaker_off=16405, speaker_reset=16405,
                           wait30=16406, wait10=16408, reactivate=16409, controller_killed=16409,
                           handoff=16410, reset_max=16410, ready=16411).items():
            self.assertEqual(native["events"][key], t, key)

    def test_real_archives_do_not_gain_evidence(self):
        base = ri.live.ROOT/"buildlogs/evidence"
        path = base/"diagnostic-razor-a5svf0jd"
        if not path.exists():
            self.skipTest("local R17 capture absent")
        report = ri.audit(path)
        self.assertFalse(report["intermission_verified"])
        self.assertIsNone(report["native"])
        self.assertEqual([x["frame"] for x in report["verified_returns"]], [6598, 7444, 9272])
        h = report["observed"]
        self.assertEqual((h["phase24"], h["playback"], h["open_playback_window"]), (9508, 9509, 2492))
        self.assertIsNone(h["playback_ticks"])
        self.assertEqual([(x["status"], x["ticks"]) for x in h["world"]],
                         [("active", 2), ("inactive", 1316), ("absent", 1175)])
        self.assertIsNone(h["phase8"])
        prior = base/"diagnostic-razor-xrromda2"
        if prior.exists():
            rejected = ri.audit(prior)
            self.assertEqual(rejected["verified_returns"], [])
            self.assertIn("missing REBOUND", " ".join(rejected["missing"]))


if __name__ == "__main__":
    unittest.main()
