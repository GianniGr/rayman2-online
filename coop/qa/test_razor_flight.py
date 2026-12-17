"""Disposable single-visit P89 wire and native fixtures; no game required."""
from contextlib import redirect_stdout
from copy import copy
from io import BytesIO, StringIO
import json
from pathlib import Path
import tempfile
import unittest

from qa import razor_flight as flight, test_razor_intermission as c2


QUEUE, STOP, RELEASE, DEATH = 5464, 5494, 5507, 5527
EVENTS = dict(start=5382, play=5383, reactivate=5457, ready=5489)


def insert(path, extra, stamp=1):
    rows = []
    for row in path.read_text().splitlines():
        p = row.split()
        if int(p[stamp]) >= 5387:
            p[stamp] = str(int(p[stamp])+(67 if int(p[stamp]) == 5387 else 69))
        rows.append(" ".join(p))
    rows.extend(extra)
    rows.sort(key=lambda row: int(row.split()[stamp]) if not row.startswith("VISIT") else 0)
    path.write_text("\n".join(rows)+"\n")


def playback(native, last):
    """Expand the short T50 I4 fixture by 69 ticks, including plan 19's ack."""
    watch = []
    flushes = []

    def step(index, advancing, *ops):
        t = 5387+len(flushes)
        watch.extend(f"Rhop_10 {t} 51 3 {op}" for op in ops)
        flushes.append(f"C2 0 3 0 0 0 {index} {'110 2' if advancing else '0 0'} 1 1")

    for i in range(22):
        step(i, True, "eFunc_TextAffiche -1", "eCond_Different 1", "eKeyWord_Break -1", "eCond_Equal 0")
        if i == 19:
            step(i, True, "eCond_IsValidObject 1", "eCond_IsCustomBitSet 1", "eProc_ChangeOneCustomBit -1")
        step(i+1, True, "eCond_Alw_IsMine 0", "eCond_Lesser 1")
        step(i+1, False, "eFunc_TextAffiche -1")
    watch.extend(f"Rhop_10 {t} 51 1 eMetaAction_FrozenWait -1" for t in (5455, 5456, 5457))
    watch.append("Rhop_10 5460 20 1 eMetaAction_FrozenWait -1")
    frames = {}
    for row in native.read_text().splitlines():
        _, _, stamp, body = row.split(" ", 3)
        frames.setdefault(int(stamp), []).append(body)
    seq = 0
    with native.open("wb") as stream:
        for t in range(1, last+1):
            if t < 5387:
                bodies = frames[t]
            elif t < 5454:
                bodies = frames[5386][-5:-1]+[flushes[t-5387]]
            else:
                if t == 5454:
                    bodies = frames[5387].copy()
                elif t in (5455, 5456):
                    cursor, wait = (46, 30) if t == 5455 else (50, 10)
                    bodies = [f"EVENT WAIT 51 51 1 -1 46 0 0 1 1 2 0 {cursor} 104 {wait}"]+frames[5387][-5:]
                else:
                    bodies = frames[min(t-69, 5500)].copy()
                    if t == 5460:
                        bodies.insert(-5, "EVENT WAIT 20 20 1 -1 110 18 24 1 1 6 2 75 -1 2")
                fields = bodies[-1].split()
                fields[6] = "22"
                bodies[-1] = " ".join(fields)
            for body in bodies:
                if body.startswith("FRAME "):
                    body = f"FRAME {t} "+body.split(" ", 2)[2]
                seq += 1
                stream.write(f"OSRI1 {seq} {t} {body}\n".encode())
    return watch


def fixture(folder, loss, vehicles=True, unowned=False):
    _, native = c2.fixture(folder)
    last = DEATH+89 if loss else 5569
    ride = ["EDGE 5464 Rhop_10 24 17 22 0 1 13", "EDGE 5464 Rhop_10 24 17 22 1 1 3"]
    ai = playback(native, last)+["Rhop_10 5464 24 2 eProc_SetMainActor -1",
                                 "Rhop_10 5465 1 1 eProc_ChangeMyComport -1"]
    ai += [f"Rhop_10 {t} 24 3 eProc_ReadAnalogJoystick -1" for t in range(QUEUE+1, STOP)]
    for t in range(5470, 5473):
        ai += [f"Rhop_10 {t} 24 3 {op}" for op in ("eFunc_AbsoluteValue -1", "eCond_Greater 0",
                                                  "eFunc_AbsoluteValue -1", "eCond_Greater 1")]
    life = ["PAUSE 3 1 0", "PAUSE 5007 0 0", "PAUSE 5382 1 0"]
    if loss or unowned:
        ride += ["EDGE 5494 Rhop_10 24 17 22 0 13 12", "EDGE 5494 Rhop_10 24 17 22 0 12 20"]
        ai += ["Rhop_10 5494 24 1 eProc_SetMainActor -1", "Rhop_10 5495 24 1 eMetaAction_FrozenWait -1",
               "Rhop_10 5527 24 1 eProc_PlayerIsDeadWithPlacement -1"]
    if loss:
        ride.append(f"BOUNDARY {last} WIPE Rhop_10 0")
        life += ["DEATH 5526 15", "LIFE 5527 15 0 0 0 4"]
        (folder/"wipe.txt").write_text(f"{last}\n")
    elif unowned:
        ai += ["Rhop_10 5528 24 1 eMetaAction_FrozenWait -1",
               "Rhop_10 5560 24 1 eProc_PlayerIsDeadWithPlacement -1"]
        life += ["UNOWNED 5526", "UNOWNED 5559"]
    else:
        ride += ["EDGE 5494 Rhop_10 24 17 22 0 13 6", "EDGE 5495 Rhop_10 24 17 22 0 6 5",
                 "EDGE 5496 Rhop_10 1 0 0 0 10 2", "EDGE 5496 Rhop_10 1 0 0 1 2 4"]
        ai += ["Rhop_10 5495 24 2 eProc_SetMainActor -1"]
        life += ["PAUSE 5507 0 0"]
    route = folder/"route.json"
    route.write_text(json.dumps(dict(json.loads(route.read_bytes()), frames=last)))
    insert(folder/"scaling.log", [], 2)
    insert(folder/"a.trace", ride)
    watch = folder/"a.trace.ai"
    watch.write_text(watch.read_text().replace("Rhop_10 5388 51 6", "Rhop_10 5388 51 4 eProc_ActivateObject -1\n"
                     "Rhop_10 5388 51 5 eProc_ActivateObject -1\nRhop_10 5388 51 6"))
    insert(watch, ai)
    life.extend(f"LIFE {t} 0 0 0 0 0" for t in range(60, DEATH if loss else last+1, 60))
    life.sort(key=lambda s: int(s.split()[1]))
    (folder/"a.life.log").write_text("\n".join(life)+"\n")
    (folder/"a.movement.log").write_text("".join(
        f"MOVE1 {t} {seat} {seat} Rhop_10 0 29439 0 767 0 0 2 177 -0.78\n"
        for t in ([5382] if loss or unowned else [5382, RELEASE+1]) for seat in (2, 3, 4)))
    with (folder/"a.interaction.log").open("w") as stream:
        for t in range(1, last+1):
            if t == QUEUE or not (loss or unowned) and t == STOP+1:
                change = "0 1" if t == QUEUE else "1 0"
                stream.write(f"BOOL {t} Rhop_10:24:obus:MIC_Obus_Comple 32 {change} 0\n")
            stream.write(f"LEVEL {t} {t} Rhop_10\n")
    # Keep T50's actual opening, peer commands and C2 visibility gap.
    for path in [folder/"host.world.log", *sorted(folder.glob("peer-*.log"))]:
        seat = int(path.stem[-1]) if path.name.startswith("peer") else 0
        data = path.read_bytes()
        cutoff = data.index(b"LIFE 5383 ")
        with path.open("wb") as stream:
            prefix = data[:cutoff]
            if vehicles:
                for t in (5013, 5381):
                    sample = (b"SAMPLE %d " if seat else b"SAMPLES %d ") % t
                    prefix = prefix.replace(sample, b"VEHICLE %d" % t+b" 0"*19+b"\n"+sample)
            stream.write(prefix)
            for t in range(5383, last+1):
                dead = loss and t >= DEATH
                released = not (loss or unowned) and t >= RELEASE
                hp = 0 if dead else 12
                seq = 1+(t-1)//3
                x = min(STOP, t)-QUEUE
                mask = 8 if vehicles and 5470 <= t <= 5472 else 0
                rows = [f"LIFE {t} {15 if dead else 0} 0"+("" if seat else " 0 0 0"),
                        f"MAXHP {t} 30 30", f"SCENE {t} 0", f"EGATE {t} 0",
                        f"EXTRA {t} 12 2 177 -0.78 {hp} 30 2 177 -0.78 {hp} 30",
                        f"KEYS {t} {mask} 0 0 0 1 1 1 1",
                        f"ACTIVE {t} 15" if seat else f"OWNERS {t} 1 2 3 4"]
                if vehicles and QUEUE < t < STOP:
                    rows.append(f"VEHICLE {t} 24 17 22 2 1 1 14 {x} 7 -449 32767 0 0 0 32767 0 42 11 30")
                elif vehicles and released:
                    rows.append(f"VEHICLE {t}"+" 0"*19)
                if seat:
                    rows.append(f"SAMPLE {t} {seq if released or seat == 1 and not dead else 0}")
                else:
                    samples = [f"{i} {seq}" if released or i == 1 and not dead else "0 0" for i in range(1, 5)]
                    rows.append(f"SAMPLES {t} "+" ".join(samples))
                rows.append(f"STATE {t} {x} 7 -449 1 2 177 -0.78")
                actors = [f"49,Gen_Cinematique,THX_BlaBla,{46 if t < 5454 else 40},0,0,0,0,0",
                          f"51,Gen_Cinematique,OLD_THX,{46 if t < 5457 else 43},0,0,0,0,0"]
                if t <= 5384:
                    actors.append(f"20,Rhop,SUN_Rhop_MK1,{110 if t == 5383 else 104},54,60,2,83,0")
                if t >= EVENTS["reactivate"]:
                    pool = "54,60" if t < 5460 else "18,24" if t == 5460 else "45,60"
                    actors.append(f"20,Rhop,SUN_Rhop_MK1,110,{pool},2,83,0")
                if t == QUEUE:
                    actors.append("24,obus,MIC_Obus_Comple,14,12,30,0,7,-449")
                if t == STOP+(1 if loss or unowned else 2):
                    actors.append("24,obus,MIC_Obus_Comple,110,11,30,30,7,-449")
                rows.append(" ".join([f"WORLD {t} {hp} {hp} {len(actors)} 0", *actors]))
                if seat and t % 3 == 0:
                    rows.append(f"INPUTT {seq+1} {8 if vehicles and seat == 1 and t == 5469 else 0} {t} 1")
                stream.write(("\n".join(rows)+"\n").encode())


class Flight(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.landing, cls.crash = Path(tmp.name)/"landing", Path(tmp.name)/"loss"
        for path in (cls.landing, cls.crash):
            path.mkdir()
            fixture(path, path == cls.crash)

    def test_native_flight_and_physical_release(self):
        result = flight.audit(self.landing)
        self.assertTrue(result["flight_verified"], result["missing"])
        self.assertTrue(result["handback_verified"] and result["native_second_arena"])
        self.assertTrue(result["host_mount_observed"] and result["native_mount_verified"])
        self.assertFalse(result["loss_verified"] or result["victory"] or result["campaign_completion"])
        self.assertEqual([x["frame"] for x in result["verified_returns"]], [5220, 5300, 5380])
        self.assertEqual((result["phase_change"], result["native"]["events"]["ready"]), (5382, 5489))
        f = result["flight"]
        self.assertEqual((f["installed"], f["pilot"], f["directional_sample"], f["release"]),
                         (5465, 1, 5470, RELEASE))

    def test_crash_requires_shared_ledger_and_boundary(self):
        result = flight.audit(self.crash)
        self.assertTrue(result["flight_verified"], result["missing"])
        self.assertTrue(result["loss_verified"])
        self.assertFalse(result["handback_verified"])
        self.assertEqual((result["flight"]["ray_main"], result["flight"]["loss"],
                          result["flight"]["wipe"]), (5495, DEATH, DEATH+89))
        self.reject(self.crash, "a.life.log", b"DEATH 5526 15", b"DEATH 5526 1", "DEATH/LIFE")
        self.reject(self.crash, "a.trace.ai", b"PlayerIsDeadWithPlacement", b"PlayerIsDead", "P92")
        self.reject(self.crash, "wipe.txt", b"5616", b"5615", "WIPE")

    def test_paired_placement_calls_without_death_are_a_live_fault(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            fixture(path, False, unowned=True)
            result = flight.audit(path)
            self.assertTrue(result["mounted_pilot_verified"], result["missing"])
            self.assertFalse(result["flight_verified"] or result["loss_verified"] or result["handback_verified"])
            fault = result["recovery_fault"]
            self.assertEqual((fault["unowned"], fault["held_through"]), (2, 5569))
            self.assertTrue(fault["paired_24_placement_calls"])
            self.reject(path, "a.life.log", b"UNOWNED 5526", b"DEATH 5526 15", "DEATH/LIFE")
            self.reject(path, "a.movement.log", b"MOVE1 5382 4", b"MOVE1 5530 4", "borrowed pad")

    def test_default_placement_needs_actual_wait_and_accepted_null_operands(self):
        r = flight.recording(self.crash)
        r.death = DEATH
        out = {}
        args = flight.pilot(r, out, *flight.host_mount(r, EVENTS, out))
        flight.outcome(r, *args, out)
        self.assertIsNone(out["default_placement"])
        wait = (1, "RAZOR_LOSS_WAIT", 500)
        match = (1, "RAZOR_NULL_P92", 1)
        started = r.ops[STOP+1, 24]
        ended = r.ops[DEATH, 24]
        started.append(wait)
        ended.append(match)
        flight.outcome(r, *args, out)
        self.assertEqual(out["default_placement"], dict(wait=STOP+1, milliseconds=500, accepted=DEATH))
        for key, bad in [((STOP+1, 24), started[:-1]), ((STOP+1, 24), started[::-1]),
                         ((STOP+1, 24), started[:-1]+[(1, "RAZOR_LOSS_WAIT", 499)]),
                         ((DEATH, 24), ended+[match]), ((DEATH, 24), ended[::-1]),
                         ((DEATH, 24), ended[:-1]+[(1, "RAZOR_NULL_P92", 0)]),
                         ((STOP, 1), [wait]), ((DEATH-1, 24), [match])]:
            with self.subTest(key=key, bad=bad):
                altered = copy(r)
                altered.ops = r.ops.copy()
                altered.ops[key] = bad
                with self.assertRaises(ValueError):
                    flight.outcome(altered, *args, out.copy())

    def test_ray_death_branch_needs_zero_and_actual_transition(self):
        r = flight.recording(self.crash)
        r.death = DEATH
        r.ops[DEATH, 1] = r.ops.pop((DEATH, 24))
        r.ride.append((DEATH-1, 0, 20, 19))
        out = {}
        args = flight.pilot(r, out, *flight.host_mount(r, EVENTS, out))
        with self.assertRaisesRegex(ValueError, "I44"):
            flight.outcome(r, *args, out)
        r.ray.append((DEATH-1, 0, 44, 45))
        with self.assertRaisesRegex(ValueError, "zero-HP"):
            flight.outcome(r, *args, out)
        r.frames[DEATH-1] = r.frames[DEATH-1]._replace(health=(0, 12, 12, 12))
        self.assertIsNone(flight.outcome(r, *args, out))
        self.assertEqual(out["callback"], 1)

    def reject(self, folder, name, old, new, reason):
        path = folder/name
        raw = path.read_bytes()
        self.assertIn(old, raw)
        try:
            path.write_bytes(raw.replace(old, new, 1))
            result = flight.audit(folder)
            self.assertTrue(result["partial"])
            self.assertFalse(result["flight_verified"])
            self.assertIn(reason, " ".join(result["missing"]))
        finally:
            path.write_bytes(raw)

    def test_corrupt_socket_and_native_evidence(self):
        self.reject(self.landing, "peer-4.log", b"VEHICLE 5470 24", b"VEHICLE 5470 52", "VEHICLE")
        self.reject(self.landing, "a.trace", b"5464 Rhop_10 24 17 22", b"5464 Rhop_10 52 31 40", "boarding")
        self.reject(self.landing, "a.interaction.log", b":24:obus:", b":52:obus:", "mounted flag")
        self.reject(self.landing, "a.trace.ai", b"5464 24 2 eProc_SetMainActor",
                    b"5464 24 1 eProc_SetMainActor", "main queue")
        self.reject(self.landing, "a.movement.log", b"MOVE1 5508", b"MOVE1 5469", "borrowed pad")
        self.reject(self.landing, "intermission.log", b"891 1501 0", b"891 1502 0", "DEACTIVATE")
        self.reject(self.landing, "intermission.log", b"6 2 36 -1 18", b"6 2 36 -1 24", "SET")
        self.reject(self.landing, "shot.log", b"ALLOC 4 5220", b"ALLOC 4 5221", "allocation")

    def test_silence_pilot_rearm_staging_and_late_release(self):
        r = flight.recording(self.landing)
        r.death = None
        v = r.frames[5469].vehicle
        for t, change, reason in [
                (5381, dict(vehicle=None), "preboarding"), (QUEUE, dict(shell=None), "boarding body"),
                (5383, dict(samples=(1, 1795, 2, 1795, 0, 0, 0, 0)), "staged"),
                (5465, dict(vehicle=None), "pilot"), (5469, dict(vehicle=flight.ZERO), "pilot"),
                (5469, dict(vehicle=v[:4]+[b"3", b"3", b"11"]+v[7:]), "pilot"),
                (5469, dict(vehicle=v[:5]+[b"2"]+v[6:]), "pilot"),
                (5469, dict(vehicle=v[:6]+[b"6"]+v[7:]), "pilot"),
                (5471, dict(xyz=(0, 0, 0)), "pose"), (5465, dict(keys=(8, 0, 0, 0)), "neutral"),
                (5472, dict(samples=(1, 1824, 2, 1824, 0, 0, 0, 0)), "staged"),
                (5497, dict(vehicle=flight.ZERO), "release"), (5507, dict(vehicle=None), "release"),
                (5499, dict(xyz=(0, 1, 0)), "unstable"), (5496, dict(shell=None), "displaced")]:
            with self.subTest(t=t, change=change):
                bad = copy(r)
                bad.frames = r.frames.copy()
                bad.frames[t] = r.frames[t]._replace(**change)
                out = {}
                with self.assertRaisesRegex(ValueError, reason):
                    args = flight.pilot(bad, out, *flight.host_mount(bad, EVENTS, out))
                    release = flight.outcome(bad, *args, out)
                    flight.party(bad, EVENTS, out["last_flight"], release)
        for t in (5470, 5471, 5472):
            r.ops[t, 24] = [(3, "eProc_ReadAnalogJoystick", -1)]
        with self.assertRaisesRegex(ValueError, "axis tests"):
            out = {}
            flight.pilot(r, out, *flight.host_mount(r, EVENTS, out))

    def test_native_reset_without_vehicle_is_partial(self):
        with tempfile.TemporaryDirectory() as tmp:
            fixture(Path(tmp), False, vehicles=False)
            with redirect_stdout(StringIO()) as stdout:
                self.assertEqual(flight.main([tmp]), 1)
            result = json.loads(stdout.getvalue())
            self.assertTrue(result["native_second_arena"], result["missing"])
            self.assertFalse(result["mounted_pilot_verified"] or result["flight_verified"])
            self.assertIn("no Rhop VEHICLE", result["missing"][0])

    def test_repeat_replay_rejects_archived_fire_at_collapsed_hands(self):
        from qa.test_razor_live import mounted

        live = flight.live
        data = mounted()
        data[b"WORLD"][5:] = [
            b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-61,95,-448",
            b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-61,95,-448",
            b"25,boule_magique,OLD_boule_energ,46,3,3,-61,15,-449,96"]
        hello = b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"))+b"\n"
        for revision in (5, 6):
            stream = BytesIO(hello)
            stream.name = "peer-1.log"
            peer = flight.Peer(stream, 1, revision)
            for i, t in enumerate(range(16410, 16428, 3), 2):
                peer.input(b"INPUTT %d 0 %d 1" % (i, t), t, data)
            archived = b"INPUTT 8 32 16428 1"
            if revision == 5:
                peer.input(archived, 16428, data)
            else:
                with self.assertRaisesRegex(ValueError, "unexpected P1 command"):
                    peer.input(archived, 16428, data)
                self.assertIsNone(peer.flight.pulse)

    def test_pilot_five_needs_rotation_and_changed_basis_not_just_thresholds(self):
        before = flight.live.MOUNT + b"0 0 0 -32767 0 0 0 -32767 0 42 3 30".split()
        after = flight.live.MOUNT + b"0 1 0 -32767 0 0 0 -32759 -720 42 3 30".split()
        high = [(3, "eFunc_AbsoluteValue", -1), (3, "eCond_Greater", 1)]
        low = [high[0], (3, "eCond_Greater", 0)]
        delta = (3, "eFunc_GetDeltaT", -1)
        pitch = high + [(3, "eProc_RotatePersoAroundXwithOffset", -1), delta]
        turn = high + [delta, (3, "eProc_RotatePersoAroundYwithOffset", -1),
                       (3, "eProc_RotatePersoAroundZwithOffset", -1)]
        self.assertEqual(flight.axis_effects(7, pitch+turn, before, after), (True, True))
        self.assertEqual(flight.axis_effects(7, low+turn, before, after), (False, True))
        for ops, pose, error in ((pitch+low, before, "basis"), (high+low, after, "pitch"),
                                 (low+turn[:-1], after, "bank"), (pitch, after, "horizontal")):
            with self.subTest(error=error), self.assertRaisesRegex(ValueError, error):
                flight.axis_effects(7, ops, before, pose)

    def test_r20_pilot_five_steers_but_still_flying_at_budget(self):
        path = flight.live.ROOT/"buildlogs/evidence/diagnostic-razor-ummap73n"
        if not path.exists():
            self.skipTest("local r20 pilot 5 recording absent")
        result = flight.audit(path)
        self.assertEqual(result["missing"], ["recording ends in flight; no handback or loss"])
        self.assertEqual(result["peer_vehicle_rows"], [17435]*4)
        self.assertTrue(result["mounted_pilot_verified"] and result["native_second_arena"])
        ride = result["flight"]
        self.assertEqual((ride["board"], ride["installed"], ride["neutral"], ride["directional_sample"]),
                         (18561, 18562, 18567, 18587))
        self.assertEqual((ride["mounted_ticks"], ride["analog_reads"], ride["directional_ticks"],
                          ride["pitch_ticks"], ride["turn_ticks"], ride["rotation_ticks"]),
                         (11439, 11439, 10641, 10554, 369, 10604))
        self.assertEqual(ride["final_hold"], dict(start=20185, end=30000, mask=2))
        self.assertEqual(ride["fire_presses"], [19292, 19315, 19340, 19365, 19391,
                                                20006, 20030, 20055, 20078])
        self.assertEqual(result["native"]["falls"], [dict(start=19347, from_intel=8, transition=19395)])
        self.assertIsNone(result["life"]["crash"])
        self.assertFalse(any(result[k] for k in ("loss_verified", "handback_verified",
                                                 "flight_verified", "victory", "campaign_completion")))

    def test_r19_plan_advance_is_not_completion(self):
        path = flight.live.ROOT/"buildlogs/evidence/diagnostic-razor-dvu0djrt"
        if not path.exists():
            self.skipTest("local r19 recording absent")
        result = flight.audit(path)
        self.assertEqual([x["frame"] for x in result["verified_returns"]], [6944, 10944, 11798])
        self.assertEqual(result["phase_change"], 12034)
        self.assertEqual(result["native"]["events"]["deactivate"], 13028)
        self.assertEqual(result["native"]["paired"], 20000)
        self.assertEqual(len(result["observed"]["plan_advances"]), 20)
        self.assertEqual([x["off"] for x in result["native"]["sector_gaps"]], [14681, 15650])
        self.assertFalse(result["native_second_arena"] or result["flight_verified"])
        self.assertIn("missing native finish_call", result["missing"][0])
        self.assertEqual(result["vehicle_rows"], 0)

    def test_r20_host_mount_and_unowned_tail_are_not_verified_flight(self):
        path = flight.live.ROOT/"buildlogs/evidence/diagnostic-razor-yj0bt8py"
        if not path.exists():
            self.skipTest("local r20 recording absent")
        with redirect_stdout(StringIO()) as stdout:
            self.assertEqual(flight.main([str(path)]), 1)
        result = json.loads(stdout.getvalue())
        self.assertTrue(result["native_second_arena"] and result["host_mount_observed"], result["missing"])
        self.assertEqual(result["peer_vehicle_rows"], [0]*4)
        self.assertEqual(result["vehicle_rows"], 4111)
        ride = result["flight"]
        self.assertEqual((ride["board"], ride["installed"], ride["last_flight"], ride["mounted_ticks"]),
                         (16409, 16410, 16676, 267))
        self.assertEqual((ride["main_calls"], ride["analog_reads"], ride["directional_ticks"]), ([], 0, 0))
        fault = result["recovery_fault"]
        self.assertEqual((fault["crash"], fault["displaced_body"], fault["ray_hp"]), (16681, 16682, 4))
        self.assertEqual((fault["unowned"], fault["first_unowned"], fault["last_unowned"],
                          fault["held_through"]), (403, 16713, 29979, 30000))
        self.assertFalse(fault["paired_24_placement_calls"])
        self.assertFalse(any(result[k] for k in ("native_mount_verified", "mounted_pilot_verified",
                                                 "loss_verified", "handback_verified", "flight_verified")))


if __name__ == "__main__":
    unittest.main()
