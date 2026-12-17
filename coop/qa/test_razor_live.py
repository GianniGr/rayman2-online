"""Offline only. Synthetic logs live in disposable directories, never evidence."""
import asyncio
from contextlib import ExitStack, redirect_stdout
from io import BytesIO, StringIO
import json
import math
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from combat import rhop_progress
from qa import razor_live as live


START = """VISIT 1 Rhop_10
EDGE 1 Rhop_10 20 16 19 0 1 20
EDGE 1 Rhop_10 50 15 39 0 1 6
EDGE 1 Rhop_10 1 0 0 1 1 14
EDGE 3 Rhop_10 50 15 39 0 6 4
AUTO 3 SCENE 50 1
EDGE 5007 Rhop_10 50 15 39 0 4 2
AUTO 5007 END_SCENE 50 1
EDGE 5007 Rhop_10 1 0 0 1 14 4
EDGE 5012 Rhop_10 20 16 19 0 20 17
EDGE 5082 Rhop_10 20 16 19 0 17 2
EDGE 5168 Rhop_10 20 16 19 0 2 19
EDGE 5172 Rhop_10 65541 13 15 0 1 3
"""
HANDOFF = """EDGE 5220 Rhop_10 20 16 19 0 19 14
EDGE 5230 Rhop_10 20 16 19 0 14 3
EDGE 5240 Rhop_10 20 16 19 0 3 13
EDGE 5300 Rhop_10 20 16 19 0 13 14
EDGE 5310 Rhop_10 20 16 19 0 14 3
EDGE 5320 Rhop_10 20 16 19 0 3 13
EDGE 5380 Rhop_10 20 16 19 0 13 24
EDGE 5390 Rhop_10 20 16 19 0 24 6
EDGE 5420 Rhop_10 20 16 19 0 6 8
"""


def fixture(transition=True):
    calls = []

    def watch(t, *ops):
        for op in ops:
            calls.append(f"Rhop_10 {t} 20 1 {op}" + ("" if " " in op else " -1"))

    watch(5012, "eProc_SetHitPoints", "eProc_SetHitPointsMax",
          "eFunc_ReseauWPLePlusProche", "eProc_ChangeMyComport")
    watch(5082, "eFunc_DistanceToWP", "eProc_ChangeMyComport", "eCond_HitByCollider 0")
    watch(5172, "eFunc_GenerateObject", "eCond_IsValidObject 1")
    combat, impact = [], []
    pools = {5011: (10, 0), 5012: (24, 24)}
    hp = 60
    for t in range(5013, 5501):
        if transition and t in (5220, 5300, 5380):
            watch(t, "eCond_HitByCollider 1", "eFunc_GetColliderType", "eCond_Equal 0")
            phase = 19 if t == 5220 else 13
            impact.extend([f"IMPACT Rhop_10 {t-1} 20 16 19 WRITE 100 0 1",
                           f"IMPACT Rhop_10 {t} 20 16 19 READ 100 0 1",
                           f"REBOUND {t} 20 4 4 {t} {t-2} {t-6} {t-5} {t-1} {phase} {hp} {hp-2}"])
            watch(t, "eProc_SubHitPoints", f"eCond_Greater {int(t == 5380)}")
            combat.append(f"COMBAT Rhop_10 {t} 20 Rhop 3 {hp} {hp-2} 2 0 4")
            hp -= 2
        if transition and t == 5391:
            watch(t, "eProc_SetHitPoints", "eProc_SetHitPointsMax")
            pools[t] = (18, 24)
            hp = 45
        else:
            pools[t] = (hp, 60)
    trace = START + (HANDOFF if transition else "")
    return dict(visit=live.parse_trace(trace.encode())[0], calls=calls, pools=pools,
                setup=dict(activation=5012, pool=5012, actor=20, paired=5500, collider_checks=1),
                combat=combat, impact=impact, scenes=dict.fromkeys(pools, 0),
                living=dict.fromkeys(pools, {seat: seat for seat in live.SEATS}),
                positions={5013: (1, 114, 0), 5082: (11, 83, 0)},
                peers=[SimpleNamespace(fire=[5210, 5290, 5370]) for _ in live.SEATS])


def frame(t, hp, maximum):
    y = 114 if t < 5082 else 83
    return {b"SCENE": [b"1" if 3 <= t < 5007 else b"0"], b"EGATE": [b"0"],
            b"STATE": b"2 177 -0.78 1 2 177 -0.78".split(),
            b"EXTRA": b"12 2 177 -0.78 12 30 2 177 -0.78 12 30".split(),
            b"LIFE": [b"0"]*5, b"ACTIVE": [b"15"], b"MAXHP": [b"30", b"30"],
            b"KEYS": [b"0"]*4 + [b"1"]*4,
            b"OWNERS": b"1 2 3 4".split(),
            b"WORLD": [b"12", b"12", b"1", b"0",
                       b"20,Rhop,SUN_Rhop_MK1,110,%d,%d,2,%d,0" % (hp, maximum, y)]}


def mounted():
    data = frame(16428, 45, 60)
    data[b"VEHICLE"] = b"24 17 22 2 1 1 14 -61 15 -449 -32767 0 0 0 -32767 0 25034758 6 30".split()
    data[b"STATE"][:3] = data[b"VEHICLE"][7:10]
    data[b"WORLD"][4:] = [
        b"20,Rhop,SUN_Rhop_MK1,110,45,60,-66,131,-458",
        b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-37,132,-435",
        b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-94,130,-435",
        b"25,boule_magique,OLD_boule_energ,14,3,3,-234.644,96.8199,-439.538,96"]
    return data


def approach(delay, pickup=(-234.644, 96.8199, -439.538), revision=live.FLIGHT):
    """Approximate input lag/turning only, never evidence of a pickup or hit."""
    from qa.test_astro_route import Model, add

    data, pilot, plane = mounted(), live.FlightPilot(revision), Model()
    plane.i, plane.j, plane.k = (-1, 0, 0), (0, -1, 0), (0, 0, 1)
    plane.p = (-60.93919, 7.592465, -448.0564)
    carried = False
    pending = [0]*delay
    for t in range(16410, 17850):
        coords = [s.encode() for s in plane.vehicle()[7:16]]
        pos = tuple(map(float, coords[:3]))
        carried |= math.dist(pos, pickup) < 8
        energy = coords[:3] if carried else [str(x).encode() for x in pickup]
        data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,14,3,3,"+b",".join(energy)
        if t % 3 == 0:
            data[b"VEHICLE"][7:16] = coords
            data[b"STATE"][:3] = coords[:3]
            mask = live.command(t, 1, data, revision, pilot)[0]
        yield t, pos, mask
        pending.append(mask)
        # #24 advances 13/30 units per step; the Astro fixture uses 11/30.
        plane.p = add(plane.p, plane.j, -2/30)
        plane.step(pending.pop(0) & 15)


def east():
    """P1 pose and separated hand targets at the ummap73n breakaway (20100)."""
    data = mounted()
    data[b"VEHICLE"] = (b"24 17 22 2 1 1 14 -53.8134308 60.0730934 -439.888184 "
                        b"-8464 -5930 31095 -26026 -17019 -10330 25034762 3 30").split()
    data[b"STATE"][:3] = data[b"VEHICLE"][7:10]
    data[b"WORLD"][4:] = [
        b"20,Rhop,SUN_Rhop_MK1,110,43,60,-33.3211,100.955,-456.783",
        b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-32.8823,72.3676,-432.632",
        b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-33.9366,129.42,-433.488",
        b"25,boule_magique,OLD_boule_energ,46,3,3,-53.8134,60.0731,-439.888,96"]
    return data


def passes(data, delay, revision=live.REPEAT, steps=1800, pickup=None, held=live.DOWN):
    """Closed-loop geometry only: caller supplies #20, optional five-press restocks."""
    from qa.test_astro_route import Model, add

    pilot, plane = live.FlightPilot(revision), Model()
    plane.p, plane.i, plane.k = live.basis(data[b"VEHICLE"])
    plane.j = tuple(int(v)/32767 for v in data[b"VEHICLE"][13:16])
    plane.y = -100 if held == live.DOWN else 0
    pending = [held]*delay
    pilot.previous, pilot.start = 20097, 18564
    remaining, mask = 5, 0
    for t in range(20100, 20100+steps):
        if t % 3 == 0:
            coords = [s.encode() for s in plane.vehicle()[7:16]]
            pos = tuple(map(float, coords[:3]))
            data[b"VEHICLE"][7:16] = coords
            data[b"STATE"][:3] = coords[:3]
            if not remaining and math.dist(pos, pickup) < 8:
                remaining = 5
            energy = coords[:3] if remaining else [str(x).encode() for x in pickup]
            data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,46,3,3,"+b",".join(energy)
            previous = mask
            mask = live.command(t, 1, data, revision, pilot)[0]
            pressed = bool(mask & live.FIRE and not previous & live.FIRE)
            if pickup and pressed:
                remaining -= 1
            yield t, pos, mask, pilot.retreat, pressed
        pending.append(mask)
        plane.p = add(plane.p, plane.j, -2/30)
        plane.step(pending.pop(0) & 15)


def south_gap():
    """Last good steering basis, P1 SAMPLE 0 at pmyw5jkj tick 19287."""
    data = mounted()
    data[b"VEHICLE"] = (b"24 17 22 2 1 1 14 -61.2854691 -7.41699314 -439.834686 "
                        b"-2494 -1207 32650 10972 30812 1977 25034760 3 30").split()
    data[b"STATE"][:3] = data[b"VEHICLE"][7:10]
    data[b"WORLD"][4:] = [
        b"20,Rhop,SUN_Rhop_MK1,78,43,60,-66.0298,131.037,-464",
        b"21,gen_shoot_zde,OLD_shoot_zde,14,0,0,-37.3858,131.563,-444.77",
        b"22,gen_shoot_zde,OLD_shoot_zde,14,0,0,-94.6311,130.325,-448.679",
        b"25,boule_magique,OLD_boule_energ,46,3,3,-60.4717,-58.4623,-439.367,96"]
    return data


def recovery(delay, steps=2400, samples=None, targets=None, revision=live.REARM):
    """Model the disarmed driver and five-press restocks, not native hits."""
    from qa.test_astro_route import Model, add

    data, pilot, plane = south_gap(), live.FlightPilot(revision), Model()
    plane.p, plane.i, plane.k = live.basis(data[b"VEHICLE"])
    plane.j = tuple(int(v)/32767 for v in data[b"VEHICLE"][13:16])
    pilot.previous, pilot.start, pilot.ack = 19284, 18192, 6469
    pickup = data[b"WORLD"][-1]
    target = tuple(map(float, pickup.split(b",")[6:9]))
    east_targets = east()[b"WORLD"][4:7]
    sent = {6469: 0, 6470: live.UP}
    armed, last, remaining, mask = False, 6469, 0, 0
    for t in range(19287, 19287+steps):
        coords = [s.encode() for s in plane.vehicle()[7:16]]
        pos = tuple(map(float, coords[:3]))
        seq = 0 if t == 19287 else max(last, 6471+(t-19287-delay)//3)
        if samples and t in samples:
            seq = samples[t]
        keys = sent.get(seq, 0)
        applied = keys if armed and seq else 0
        if not seq:
            armed = False
        elif seq > last:
            last = seq
            armed |= not keys
        data[b"KEYS"][0] = str(keys).encode()
        pilot.observe(data, seq)
        if not remaining and math.dist(pos, target) < 8:
            remaining = 5
        if t % 3 == 0:
            data[b"VEHICLE"][7:16] = coords
            data[b"STATE"][:3] = coords[:3]
            # Optional transfer after I9, at the relative offsets observed
            # in ummap73n. No claim that this recording would do the same.
            if targets:
                data[b"WORLD"][4:7] = targets[t]
            elif t >= 19614:
                data[b"WORLD"][4:7] = east_targets
                if t < 19691:
                    data[b"WORLD"][6] = east_targets[1].replace(b"21,", b"22,", 1)
            data[b"WORLD"][-1] = (pickup.rsplit(b",", 4)[0]+b","+b",".join(coords[:3])
                                  if remaining else pickup)
            prior = mask
            mask = live.command(t, 1, data, revision, pilot)[0]
            sent[6471+(t-19287)//3] = mask
            if mask & live.FIRE and not prior & live.FIRE:
                remaining -= 1
        yield t, pos, mask, applied
        plane.p = add(plane.p, plane.j, -2/30)
        plane.step(applied & 15)


def capture(folder):
    f = fixture()
    shots = []
    for t in (5220, 5300, 5380):
        shots.extend([f"SHOT Rhop_10 {t-20} ALLOC 3 {t-2} 0 0 0 0 Bombe Alw_Bombe_Model",
                      f"SHOT Rhop_10 {t-8} ALLOC 4 {t} 0 4 4 1 projectiles Alw_Projectile_",
                      f"SHOT Rhop_10 {t-6} RELEASE 4 {t} 0 4 4 1 _ _",
                      f"SHOT Rhop_10 {t-1} RELEASE 3 {t-2} 0 0 0 0 _ _"])
    (folder/"shot.log").write_text("\n".join(shots)+"\n")
    (folder/"route.json").write_text(json.dumps(dict(level="Rhop_10", players=4, frames=5500, pilot=live.PILOT,
                                                   rules_sha256=live.digest(live.RULES))))
    (folder/"a.trace").write_text(START+HANDOFF)
    (folder/"a.life.log").write_text("PAUSE 3 1 0\nPAUSE 5007 0 0\n")
    for name, key in (("a.trace.ai", "calls"), ("combat.log", "combat"),
                      ("a.impact.log", "impact"), ("impact.log", "impact")):
        (folder/name).write_bytes(("\n".join(f[key])+"\n").encode("ascii"))
    with ExitStack() as stack:
        host = stack.enter_context((folder/"host.world.log").open("wb"))
        streams = {}
        for seat in live.SEATS:
            streams[seat] = stack.enter_context((folder/f"peer-{seat}.log").open("wb"))
            streams[seat].write(b"\n".join((b"ID %d" % seat, *live.HELLO,
                                           b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"))+b"\n")
        seq, held = 1, [b"0"]*4
        for t in range(1, 5501):
            data = frame(t, *f["pools"].get(t, (10, 0)))
            data[b"KEYS"][:4] = held
            data[b"SAMPLES"] = (b"1 %d 2 %d 3 %d 4 %d" % ((seq,)*4)).split() if t > 3 else [b"0"]*8
            rows = {k: k+b" %d " % t+b" ".join(v)+b"\n" for k, v in data.items()}
            host.writelines(rows[k] for k in live.SHARED)
            rows[b"LIFE"] = b"LIFE %d 0 0\n" % t
            rows[b"OWNERS"] = b"ACTIVE %d 15\n" % t
            rows[b"SAMPLES"] = b"SAMPLE %d %d\n" % (t, seq if t > 3 else 0)
            block = b"".join(rows[k] for k in live.SHARED)
            for stream in streams.values():
                stream.write(block)
            if t % 3 == 0:
                seq += 1
                held = []
                for seat, stream in streams.items():
                    row = live.packet(seq, t, seat, data)
                    stream.write(row)
                    held.append(row.split()[2])


class RazorLive(unittest.TestCase):
    def test_control_uses_negotiated_heading_and_staggered_pulses(self):
        data = frame(5082, 60, 60)
        mask, heading = live.command(5082, 1, data)
        self.assertEqual((mask, heading), (live.UP | live.FIRE, 16385))
        self.assertFalse(live.command(5082, 2, data)[0] & live.FIRE)
        self.assertTrue(live.command(5090, 2, data)[0] & live.FIRE)
        data[b"STATE"][1] = b"116"
        self.assertFalse(live.command(5082, 1, data)[0] & live.UP)
        self.assertTrue(live.command(5082, 2, data)[0] & live.UP)
        data[b"LIFE"][0] = b"2"
        self.assertEqual(live.command(5082, 2, data)[0], 0)
        data[b"EXTRA"][8] = b"194"
        self.assertEqual(live.command(5082, 4, data)[0], 0)
        for t, hp, cap in ((300, 60, 60), (5012, 24, 24), (5380, 54, 60), (5392, 45, 60)):
            self.assertEqual(live.command(t, 1, frame(t, hp, cap))[0], 0)

    def test_turn_out_of_stale_focus_then_resume_aimed_pulses(self):
        data = frame(6702, 60, 60)
        data[b"STATE"] = b"1.6 121.8 -0.78 1 1.1 123.1 -0.78".split()
        data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,60,60,-38.4476,128.251,-0.49"
        data[b"KEYS"] = b"97 65 64 64 17742 12536 52616 53571".split()
        old, heading = live.command(6702, 1, data, pilot=1)
        self.assertEqual(old, live.UP | live.FOCUS | live.FIRE)
        self.assertEqual(live.command(6702, 1, data), (live.UP, heading))
        data[b"KEYS"][4] = b"47600"  # now facing west, slightly north
        self.assertEqual(live.command(6702, 1, data), (old, heading))
        self.assertEqual(live.command(6702, 2, data)[0], live.UP)
        data[b"KEYS"][4] = b"0"
        self.assertEqual(live.command(6702, 1, data)[0], live.UP)

    def test_isolation_revisions_remove_only_late_support_fire(self):
        for seat in live.SEATS:
            for pilot, cutoff in ((3, 5106), (4, 5075), (live.FLIGHT, 5075),
                                  (live.REPEAT, 5075), (live.REARM, 5075), (live.FLANK, 5075),
                                  (live.SALVO, 5075)):
                fired = []
                for tick in range(5013, 5350, 3):
                    data = frame(tick, 60, 60)
                    mask, heading = live.command(tick, seat, data, pilot=2)
                    if seat != 3 and tick >= cutoff:
                        mask &= ~live.FIRE
                    actual = live.command(tick, seat, data, pilot)
                    self.assertEqual(actual, (mask, heading))
                    if actual[0] & live.FIRE:
                        fired.append(tick)
                self.assertLess(min(fired), 5075)
                self.assertEqual(max(fired) >= 5106, seat == 3)
                self.assertEqual(live.command(5340, seat, frame(5340, 54, 60), pilot), (0, 1))

    def test_flank_separates_low_hp_p1_from_p3_without_firing(self):
        # ipw0_3qb: P1 and P3 remained within one unit through beam contact.
        data = frame(9300, 56, 60)
        data[b"STATE"] = b"0.126821488 116.807076 -0.781462193 1 11.893939 120.141182 -0.781463921".split()
        data[b"EXTRA"] = b"12 0.959011137 116.54039 -0.781462371 3 30 -8.2369566 113.042099 -0.781457782 3 30".split()
        data[b"WORLD"][:2] = [b"3", b"3"]
        data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,56,60,23.3159,89.628,-0.490875"
        data[b"KEYS"] = b"64 64 64 64 9102 4732 8748 10634 14 12 11206663 10".split()
        old = b"INPUTT 3134 64 9300 23752\n"
        self.assertEqual(live.packet(3134, 9300, 1, data, live.REARM), old)
        for seat in (2, 3, 4):
            self.assertEqual(live.command(9300, seat, data, live.FLANK),
                             live.command(9300, seat, data, live.REARM))
        for hp in (b"3", b"6"):
            data[b"WORLD"][0] = hp
            mask, heading = live.command(9300, 1, data, live.FLANK)
            self.assertEqual(mask, live.UP)
            self.assertTrue(32769 < heading < 49153)  # UP travels northeast
        # The strict replay must reject even a valid revision-7 INPUTT here.
        hello = b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"))+b"\n"
        stream = BytesIO(hello)
        stream.name = "peer-1.log"
        peer = live.Peer(stream, 1, live.FLANK)
        with self.assertRaisesRegex(ValueError, "unexpected P1 command"):
            peer.input(b"INPUTT 2 64 9300 23752", 9300, data)
        data[b"WORLD"][0] = b"9"
        self.assertEqual(live.packet(3134, 9300, 1, data, live.FLANK), old)

    def test_flank_stops_at_live_waypoint_and_respects_first_arena_guards(self):
        data = frame(7887, 58, 60)
        data[b"WORLD"][0] = b"6"
        data[b"STATE"][:2] = [b"18", b"120"]
        self.assertEqual(live.command(7887, 1, data, live.FLANK), (0, 1))
        data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,58,60,2,160,0"
        self.assertEqual(live.command(7887, 1, data, live.FLANK), (live.UP, 1))
        for key, index, value in ((b"SCENE", 0, b"1"), (b"LIFE", 0, b"1"), (b"EGATE", 0, b"1"),
                                  (b"WORLD", 0, b"0"), (b"STATE", 2, b"194"),
                                  (b"WORLD", 4, b"20,Rhop,SUN_Rhop_MK1,110,54,60,2,160,0")):
            changed = {k: v.copy() for k, v in data.items()}
            changed[key][index] = value
            self.assertEqual(live.command(7887, 1, changed, live.FLANK), (0, 1))
        for tick, y in ((5049, b"120"), (7887, b"188")):
            data[b"STATE"][1] = y
            self.assertEqual(live.command(tick, 1, data, live.FLANK),
                             live.command(tick, 1, data, live.REARM))

    def test_flight_rearms_only_on_published_p1_and_turns_to_live_pickup(self):
        data, pilot = mounted(), live.FlightPilot()

        def keys(t, seat=1):
            return live.command(t, seat, data, live.FLIGHT, pilot)[0]

        for t in range(16410, 16428, 3):
            self.assertEqual(keys(t), 0)
        self.assertTrue(keys(16428) & live.LEFT)
        for seat in (2, 3, 4):
            self.assertEqual(keys(16428, seat), 0)
        self.assertEqual(live.command(16428, 1, data, 4), (0, 1))
        data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,14,3,3,-5,50,-400"
        self.assertEqual(keys(16431), live.RIGHT | live.DOWN)
        vehicle = data.pop(b"VEHICLE")
        self.assertEqual(keys(16434), 0)
        data[b"VEHICLE"] = vehicle
        self.assertEqual(keys(16437), 0)
        for t in range(16440, 16455, 3):
            keys(t)
        self.assertEqual(keys(16455), live.RIGHT | live.DOWN)
        for field, value in ((0, b"52"), (4, b"2"), (5, b"3"), (6, b"0"),
                             (7, b"0"), (10, b"0"), (17, b"0")):
            data[b"VEHICLE"] = vehicle.copy()
            data[b"VEHICLE"][field] = value
            with self.subTest(field=field):
                self.assertEqual(keys(16458), 0)

    def test_charge_requires_collection_and_aim_then_releases_and_changes_hand(self):
        data, pilot = mounted(), live.FlightPilot()
        data[b"WORLD"][5] = b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-61,95,-448"
        for t in range(16410, 16431, 3):
            self.assertFalse(live.command(t, 1, data, live.FLIGHT, pilot)[0] & live.FIRE)
        data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,14,3,3,-61,15,-449,96"
        keys = [live.command(t, 1, data, live.FLIGHT, pilot)[0] for t in range(16431, 16461, 3)]
        self.assertEqual([i for i, k in enumerate(keys) if k & live.FIRE], [0, 1])
        self.assertTrue(keys[-1] & live.LEFT)
        data[b"WORLD"][6] = b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-61,100,-448"
        self.assertTrue(live.command(16461, 1, data, live.FLIGHT, pilot)[0] & live.FIRE)
        # A dangerous approach to the hull turns out instead of flying
        # straight ahead even if the remaining hand is aligned.
        data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,45,60,-66,60,-458"
        self.assertTrue(live.command(16464, 1, data, live.FLIGHT, pilot)[0] & live.DOWN)

    def test_closed_loop_takes_the_elbow_and_returns_for_firing_passes(self):
        for pickup in ((-234.644, 96.8199, -439.538), (-60.47, -58.46, -439.37)):
            for delay in range(1, 7):
                with self.subTest(pickup=pickup, delay=delay):
                    path = list(approach(delay, pickup))
                    collected = next(t for t, pos, _ in path if math.dist(pos, pickup) < 8)
                    fired = [t for t, _, k in path if k & live.FIRE]
                    self.assertGreater(min(fired), collected)
                    self.assertGreater(max(fired)-min(fired), 24)
                    # The west pickup is behind a wall from the launch pad.
                    # Both passes must cross the west tube mouth, not cut
                    # through the corner. Neutral r20 hit the hull at 16677.
                    if pickup[0] < -132:
                        crossings = [(t, y) for t, (x, y, z), _ in path if abs(x+132) < 1]
                        self.assertTrue(min(crossings)[0] < collected < max(crossings)[0])
                        self.assertTrue(all(84 < y < 123 for _, y in crossings))
                    self.assertGreater(min(math.dist(pos, (-66, 131, -458))
                                           for _, pos, _ in path), 15)

    def test_repeat_breaks_out_and_reacquires_after_restocks(self):
        # Model only. A mask or modeled turn cannot establish delivery.
        center = (-33.3211, 100.955, -456.783)
        for delay in range(1, 9):
            for pickup in (None, (-60.4717, -58.4623, -439.367), (-234.644, 96.8199, -439.538)):
                with self.subTest(delay=delay, pickup=pickup):
                    path = list(passes(east(), delay, steps=3000, pickup=pickup))
                    self.assertTrue(path[0][3])
                    self.assertGreater(max(math.dist(p, center) for _, p, *_ in path[:100]), 69)
                    self.assertGreater(min(math.dist(p, center) for _, p, *_ in path), 15)
                    presses = [t for t, _, mask, retreat, pressed in path
                               if mask & live.FIRE and not retreat and pressed]
                    self.assertLess(presses[0]-20100, 360)
                    self.assertTrue(all(b-a >= 24 for a, b in zip(presses, presses[1:])))
                    self.assertGreaterEqual(len(presses), 10)
                    if pickup:
                        self.assertTrue(any(presses[4] < t < presses[5] and math.dist(pos, pickup) < 8
                                            for t, pos, *_ in path))
                        initial = list(approach(delay, pickup, live.REPEAT))
                        collected = next(t for t, p, _ in initial if math.dist(p, pickup) < 8)
                        self.assertGreater(next(t for t, _, m in initial if m & live.FIRE), collected)
                    else:
                        self.assertGreaterEqual(sum(a[3] and not b[3] for a, b in zip(path, path[1:])), 6)
                        self.assertLess(path[-1][0]-presses[-1], 500)

    def test_repeat_preserves_observed_mount_and_rearm_guards(self):
        data, pilot = east(), live.FlightPilot(live.REPEAT)
        for t in range(20082, 20100, 3):
            self.assertEqual(live.command(t, 1, data, live.REPEAT, pilot), (0, 1))
        for seat in (2, 3, 4):
            self.assertEqual(live.command(20100, seat, data, live.REPEAT, pilot), (0, 1))
        self.assertTrue(live.command(20100, 1, data, live.REPEAT, pilot)[0] & 15)
        self.assertTrue(pilot.retreat)
        data[b"VEHICLE"][5] = b"2"
        self.assertEqual(live.command(20103, 1, data, live.REPEAT, pilot), (0, 1))
        data[b"VEHICLE"][5] = b"1"
        self.assertEqual(live.command(20106, 1, data, live.REPEAT, pilot), (0, 1))
        self.assertFalse(pilot.retreat)
        self.assertIsNone(pilot.hand)

    def test_salvo_reserves_charges_and_rejects_the_archived_third_press(self):
        # ddv6qdi1, first two opposing bearings and the old third press.
        data = mounted()
        data[b"WORLD"][4:7] = [
            b"20,Rhop,SUN_Rhop_MK1,110,45,60,-66.0298,131.037,-458.726",
            b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-37.4443,131.564,-434.574",
            b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-94.4916,130.335,-435.434"]
        poses = {
            18771: b"-59.0657196 29.5174446 -439.053314 1831 -282 32715 -7790 -31827 162",
            18795: b"-58.7238312 38.7789192 -438.993744 1831 -282 32715 12736 -30175 -972",
            18819: b"-60.3745918 49.8332024 -438.822449 1414 -516 32732 -8831 -31554 -116"}
        stream = BytesIO(b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"))+b"\n")
        stream.name = "peer-1.log"
        peer = live.Peer(stream, 1, live.SALVO)
        old = live.FlightPilot(live.REARM)
        for t in range(18753, 18820, 3):
            if t in poses or t == 18753:
                data[b"VEHICLE"][7:16] = poses.get(t, poses[18771]).split()
                data[b"STATE"][:3] = data[b"VEHICLE"][7:10]
                data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,46,3,3,"+b",".join(data[b"STATE"][:3])
            row = live.packet(len(peer.sent)+1, t, 1, data, live.REARM, old).strip()
            if t < 18819:
                peer.input(row, t, data)
        self.assertEqual([t for t, m in peer.sent.values() if m & live.FIRE],
                         [18771, 18774, 18795, 18798])
        self.assertEqual(row.split()[2], b"32")
        with self.assertRaisesRegex(ValueError, "unexpected P1 command at 18819"):
            peer.input(row, 18819, data)

    def test_salvo_breaks_away_before_south_restock(self):
        # 31v4tc96, 30594. Step the published pose with input lag, switch
        # to the observed lowered targets and freeze. No hit simulation.
        south = (-60.4717, -58.4623, -439.367)
        for delay in range(1, 9):
            with self.subTest(delay=delay):
                data = east()
                data[b"VEHICLE"][7:16] = (
                    b"-160.469101 110.843605 -440.026642 -180 727 32758 -32359 5147 -292").split()
                data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,15,60,-33.3211,100.955,-456.783"
                path = []
                for row in passes(data, delay, live.SALVO, steps=1100, pickup=south, held=0):
                    path.append(row)
                    if row[0] == 20100+195:
                        data[b"WORLD"][4:7] = [
                            b"20,Rhop,SUN_Rhop_MK1,110,13,60,-33.3211,100.955,-464",
                            b"21,gen_shoot_zde,OLD_shoot_zde,46,0,0,-32.884,72.3672,-443.151",
                            b"22,gen_shoot_zde,OLD_shoot_zde,46,0,0,-33.9423,129.43,-448.639"]
                presses = [t for t, _, _, _, edge in path if edge]
                self.assertEqual(sum(t <= 20100+195 for t in presses), 2)
                self.assertGreaterEqual(len(presses), 5)
                self.assertTrue(all(b-a >= 24 for a, b in zip(presses, presses[1:])))
                self.assertTrue(any(out and presses[1] < t < presses[4] for t, _, _, out, _ in path))
                self.assertGreater(min(p[1] for t, p, *_ in path if t <= 20100+435), 38)
                self.assertTrue(any(t > presses[4] and math.dist(p, south) < 8 for t, p, *_ in path))
                self.assertTrue(any(x < -58 and 2 < y < 6 for _, (x, y, z), *_ in path))

    def test_south_gap_waits_for_a_new_neutral_not_held_keys(self):
        data = south_gap()
        for revision in (live.REPEAT, live.REARM, live.FLANK, live.SALVO):
            pilot = live.FlightPilot(revision)
            for t in range(19266, 19287, 3):
                pilot.observe(data, 6469)
                mask = live.command(t, 1, data, revision, pilot)[0]
            self.assertEqual(mask, live.UP)
            pilot.observe(data, 0)
            self.assertEqual(live.command(19287, 1, data, revision, pilot)[0],
                             live.UP if revision == 6 else 0)
            if revision == 6:
                continue
            pilot.observe(data, 6469)  # previous neutral repeated
            self.assertEqual(live.command(19290, 1, data, revision, pilot), (0, 1))
            data[b"KEYS"][0] = b"1"
            pilot.observe(data, 6470)  # UP already in flight
            self.assertEqual(live.command(19293, 1, data, revision, pilot), (0, 1))
            data[b"KEYS"][0] = b"0"
            pilot.observe(data, 6472)  # a skipped seq is fine
            self.assertEqual(live.command(19296, 1, data, revision, pilot), (live.UP, 1))

    def test_south_gap_between_sends_is_replayed_before_next_command(self):
        data = south_gap()
        hello = b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"))+b"\n"
        stream = BytesIO(hello)
        stream.name = "peer-1.log"
        peer = live.Peer(stream, 1, live.REARM)
        for t in range(19266, 19294):
            # Only the between-command sample is lost. After it, the old
            # UP still arrives before the neutral sent in response.
            seq = 0 if t == 19266 or t == 19285 else len(peer.sent)
            data[b"SAMPLES"] = [b"1" if seq else b"0", str(seq).encode()]+[b"0"]*6
            data[b"KEYS"][0] = str(peer.sent[seq][1] if seq else 0).encode()
            rows = {k: b"%s %d " % (k, t)+b" ".join(v)+b"\n" for k, v in data.items()}
            block = (b"LIFE %d 0 0\n" % t + b"".join(rows[k] for k in live.SHARED[1:6]) +
                     b"ACTIVE %d 15\n" % t + rows[b"VEHICLE"] + b"SAMPLE %d %d\n" % (t, seq)
                     + rows[b"STATE"] + rows[b"WORLD"])
            if t % 3 == 0:
                mask = live.UP if t == 19284 or t >= 19290 else 0
                block += b"INPUTT %d %d %d 1\n" % (len(peer.sent)+1, mask, t)
            offset = stream.tell()
            stream.write(block)
            stream.seek(offset)
            peer.check(t, rows, data)
        self.assertEqual([peer.mounted[t] for t in (19285, 19286, 19288, 19291)], [0, 1, 0, 1])

    def test_south_gap_recovers_for_two_modeled_attack_cycles(self):
        target = (-60.4717, -58.4623, -439.367)
        for delay in range(1, 9):
            with self.subTest(delay=delay):
                path = list(recovery(delay))
                self.assertEqual(path[0][2], 0)
                self.assertTrue(any(a & 15 for *_, a in path[:20]))
                self.assertGreater(min(p[1] for _, p, *_ in path), -75)
                presses = [t for (_, _, k, _), (t, _, m, _) in zip(path, path[1:])
                           if m & live.FIRE and not k & live.FIRE]
                self.assertGreaterEqual(len(presses), 10)
                self.assertTrue(all(b-a >= 24 for a, b in zip(presses, presses[1:])))
                self.assertGreaterEqual(presses[0], 19691)
                self.assertTrue(any(t < 19530 and math.dist(p, target) < 8 for t, p, *_ in path))
                self.assertTrue(any(presses[4] < t < presses[5] and math.dist(p, target) < 8
                                    for t, p, *_ in path))

    @unittest.skipUnless(os.name == "nt", "record CLI requires Windows")
    def test_flight_cli_selects_rearm_and_watch(self):
        with patch.object(live, "record", return_value="offline") as record, \
                patch.object(live, "audit", return_value={}), redirect_stdout(StringIO()):
            self.assertEqual(live.main(["--record", "--pilot-flight"]), 0)
        record.assert_called_once_with(30000, 7)
        with patch.object(live, "record", return_value="offline") as record, \
                patch.object(live, "audit", return_value={}), redirect_stdout(StringIO()):
            self.assertEqual(live.main(["--record", "--pilot-flank"]), 0)
        record.assert_called_once_with(30000, 8)
        with patch.object(live, "record", return_value="offline") as record, \
                patch.object(live, "audit", return_value=dict(victory=False)), redirect_stdout(StringIO()):
            self.assertEqual(live.main(["--record", "--pilot-salvo", "--frames", "44000",
                                        "--require-departure"]), 1)
        record.assert_called_once_with(44000, 9)
        for revision in (6, 7, 8, 9):
            self.assertEqual(live.environment(Path("work"), Path("logs"), revision),
                             live.environment(Path("work"), Path("logs"), 5))

    def test_flight_wire_replays_vehicle_before_sample_and_rejects_splices(self):
        data = mounted()
        data[b"SAMPLES"] = [b"0"]*8
        rows = {k: k+b" 16410 "+b" ".join(v)+b"\n" for k, v in data.items()}
        hello = b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"))+b"\n"
        block = (hello + b"LIFE 16410 0 0\n" +
                 b"".join(rows[k] for k in live.SHARED[1:6]) +
                 b"ACTIVE 16410 15\n" + rows[b"VEHICLE"] + b"SAMPLE 16410 0\n" +
                 rows[b"STATE"] + rows[b"WORLD"] + b"INPUTT 2 0 16410 1\n")

        def replay(raw):
            stream = BytesIO(raw)
            stream.name = "peer-1.log"
            p = live.Peer(stream, 1, live.FLIGHT)
            p.check(16410, rows, data)
            return p

        peer = replay(block)
        self.assertEqual(peer.mounted, {16410: 0})
        self.assertEqual(peer.vehicles, 1)
        for bad in (block.replace(rows[b"VEHICLE"], b""), block.replace(b"24 17 22", b"52 17 22"),
                    block.replace(b"INPUTT 2 0", b"INPUTT 2 4")):
            with self.assertRaises(ValueError):
                replay(bad)

    def test_fire_edges_and_hold_do_not_bridge_publication_gaps(self):
        masks = {3: 0, 4: 32, 5: 32, 7: 32, 8: 0, 9: 34, 11: 34, 12: 34}
        self.assertEqual(live.mounted_inputs(masks),
                         dict(fire_presses=[4, 9], final_hold=dict(start=11, end=12, mask=34)))

    def test_r20_pilot_five_fall_and_unowned_debit_are_distinct(self):
        folder = live.ROOT/"buildlogs/evidence/diagnostic-razor-ummap73n"
        if not folder.exists():
            self.skipTest("local r20 pilot 5 recording absent")
        result = live.audit(folder)
        self.assertTrue(result["arena_verified"])
        self.assertEqual(result["peer_vehicle_rows"], [17435]*4)
        arena = result["second_arena"]
        self.assertEqual((arena["first_vehicle"], arena["last_vehicle"], arena["fire_ticks"],
                          len(arena["fire_presses"])), (18562, 30000, 50, 9))
        self.assertEqual(result["intermission"]["falls"], [dict(start=19347, from_intel=8, transition=19395)])
        self.assertEqual(arena["boss_losses"], [dict(frame=19411, life=1, before=45, after=43,
                                                    damage=2, defeated=0, owner=0, cause=0, same=1)])
        self.assertFalse(result["victory"] or result["departure"] or result["campaign_completion"])

    def test_physical_isolation_requires_early_retirement_and_all_native_flights(self):
        trace = START.replace("EDGE 5082", "".join(
            f"EDGE {5030+i} Rhop_10 {65537+i} 5 5 0 1 2\n" for i in live.SEATS) + "EDGE 5082")
        visit, = live.parse_trace(trace.encode())
        rows = [f"SHOT Rhop_10 {5030+i} ALLOC {i} {i} 0 {i} {i} 1 projectiles Alw_Projectile_"
                for i in live.SEATS]
        rows.extend(f"SHOT Rhop_10 {5167+i} RELEASE {i} {i} 0 {i} {i} 1 _ _" for i in (1, 2, 4))
        rows.append("SHOT Rhop_10 5172 ALLOC 4 5 0 0 0 0 Bombe Alw_Bombe_Model")
        self.assertEqual(live.verify_isolation(visit, rows),
                         dict(first_bomb=5172, last_other_release=5171, launches=[1]*4))
        for bad in (None, rows[1:], rows[:-1], rows[:6]+rows[7:],
                    rows[:6]+[rows[6].replace("5171", "5172")]+rows[7:],
                    rows[:6]+[rows[6].replace("RELEASE", "EXPIRE")]+rows[7:],
                    rows[:6]+[rows[6].replace("RELEASE 4", "RELEASE 1")]+rows[7:],
                    rows+[rows[0].replace("5031 ALLOC 1 1", "5180 ALLOC 1 6")]):
            with self.subTest(rows=bad), self.assertRaises(ValueError):
                live.verify_isolation(visit, bad)

    def test_leap_splits_lane_and_edge_recovery_takes_precedence(self):
        data = frame(5352, 60, 60)
        data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,60,60,2,110,19.1"
        data[b"STATE"] = b"2 145 -0.78 1 2 145 -0.78".split()
        left, right = [live.command(5352, seat, data) for seat in (1, 2)]
        self.assertEqual((left[0], right[0]), (live.UP, live.UP))
        self.assertLess(left[1], 49153)
        self.assertGreater(right[1], 49153)
        data[b"STATE"][1] = b"188"
        self.assertEqual(live.command(5352, 1, data), (live.UP, 16385))

    def test_ownerless_native_return_never_counts_as_a_player_hit(self):
        f = fixture()
        f["combat"][0] = "COMBAT Rhop_10 5220 20 Rhop 3 60 58 2 0 0"
        del f["impact"][2]
        with self.assertRaisesRegex(ValueError, "unverified contact at 5220: COMBAT owner=0"):
            live.first_arena(**f)
        # A nearby fire pulse and a nonzero COMBAT field still cannot
        # substitute for the missing two-recipient proof.
        f["combat"][0] = "COMBAT Rhop_10 5220 20 Rhop 3 60 58 2 0 4"
        with self.assertRaisesRegex(ValueError, "unverified contact at 5220"):
            live.first_arena(**f)

    def test_owned_priority_ten_pair_cannot_earn_first_arena_reset(self):
        f = fixture()
        f["impact"][6:] = ["IMPACT Rhop_10 5380 20 16 19 READ 10 4 1",
                           "IMPACT Rhop_10 5380 20 16 19 SHELL 10 4 1"]
        with self.assertRaisesRegex(ValueError, "unverified contact at 5380.*missing REBOUND"):
            live.first_arena(**f)

    def test_return_needs_continuous_shooter_and_fire_before_reflection(self):
        f = fixture()
        report = live.first_arena(**f)
        self.assertEqual(report["contacts"][0]["rebound"]["written"], 5214)
        self.assertEqual(report["arena"], 5391)
        for change in (dict(peers=f["peers"][:3]+[SimpleNamespace(fire=[5219, 5290, 5370])]),
                       dict(living={**f["living"], 5216: {1: 1, 2: 2, 3: 3}}),
                       dict(living={**f["living"], 5216: {4: 5}}),
                       dict(scenes={**f["scenes"], 5217: 1}),
                       dict(impact=f["impact"][:2]+f["impact"][3:]),
                       dict(combat=[f["combat"][0][:-1]+"0", *f["combat"][1:]])):
            with self.subTest(field=next(iter(change))), self.assertRaises(ValueError):
                live.first_arena(**dict(f, **change))
        # A diagnostic can end in arena two, but a REBOUND cannot originate there.
        f["combat"].append("COMBAT Rhop_10 5440 20 Rhop 3 45 43 2 0 4")
        f["impact"].extend(["IMPACT Rhop_10 5439 20 16 19 WRITE 100 0 1",
                            "IMPACT Rhop_10 5440 20 16 19 READ 100 0 1",
                            "REBOUND 5440 20 4 4 6000 5999 5430 5431 5439 19 45 43"])
        with self.assertRaisesRegex(ValueError, "REBOUND"):
            live.first_arena(**f)

    def test_native_response_is_not_a_hit_or_an_exit(self):
        f = fixture(False)
        report = live.first_arena(**f)
        self.assertEqual(report["volley_frames"], [5172])
        self.assertEqual(report["contacts"], [])
        self.assertIsNone(report["arena"])
        self.assertIsNone(report["departure"])
        for change in (dict(calls=f["calls"][:-1]),
                       dict(visit=live.parse_trace(START.replace("65541", "41").encode())[0]),
                       dict(positions=dict.fromkeys(f["positions"], (2, 83, 0)))):
            with self.subTest(field=next(iter(change))), self.assertRaises(ValueError):
                live.first_arena(**dict(f, **change))

    def test_earned_reset_distinct_from_damage_and_terminal(self):
        f = fixture()
        report = live.first_arena(**f)
        self.assertEqual([r["hp"] for r in report["contacts"]], [58, 56, 54])
        self.assertEqual((report["third_branch"], report["handoff_edge"], report["arena"],
                          report["ready"]), (5380, 5390, 5391, 5420))
        self.assertIsNone(report["terminal"])
        self.assertIsNone(report["departure"])
        for key, old, new in (("calls", "eCond_Greater 1", "eCond_Greater 0"),
                              ("impact", "REBOUND 5300 20 4", "REBOUND 5300 20 2"),
                              ("combat", "5300 20 Rhop 3", "5300 20 Rhop 4")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                live.first_arena(**dict(f, **{key: [r.replace(old, new) for r in f[key]]}))
        for change in (dict(combat=f["combat"][:2]), dict(impact=[]),
                       dict(calls=f["calls"][:-2]), dict(living={5220: {1, 2, 3}}),
                       dict(peers=[SimpleNamespace(fire=[])]*4),
                       dict(pools={**f["pools"], 5392: (54, 60)}),
                       dict(visit=live.parse_trace((START+HANDOFF).replace("13 24", "13 6").encode())[0])):
            with self.subTest(field=next(iter(change))), self.assertRaises(ValueError):
                live.first_arena(**dict(f, **change))

    def test_phase_24_pool_gap_is_not_bridged_by_later_reactivation(self):
        f = fixture()
        del f["pools"][5382]
        for status in ("absent", "inactive"):
            with self.assertRaisesRegex(ValueError, rf"5382: actor 20 {status}, phase 24 since 5380, "
                                                    "3 verified rebounds, next active=5383, reset=5391"):
                live.first_arena(**f)
            f["positions"][5382] = (2, 157, 0)

    def test_four_complete_streams_and_no_shortcuts(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            capture(folder)
            output = StringIO()
            with patch.object(live, "record", side_effect=AssertionError), redirect_stdout(output):
                self.assertEqual(live.main(["--capture", tmp, "--require-departure"]), 1)
            report = json.loads(output.getvalue())
            self.assertEqual((report["shared_ticks"], report["arena"]), (5500, 5391))
            self.assertEqual(report["contacts"][2]["rebound"]["phase"], 13)
            self.assertEqual(report["pilot"], live.PILOT)
            self.assertTrue(all(report["fire_ticks"]))
            self.assertFalse(report["victory"])
            self.assertFalse(report["arena_verified"])
            with redirect_stdout(StringIO()):
                self.assertEqual(live.main(["--capture", tmp, "--require-arena"]), 1)
            for name, old, new in (("peer-4.log", b"ACTIVE 42 15", b"ACTIVE 42 7"),
                                   ("route.json", b'"pilot": 2', b'"pilot": 5'),
                                   ("route.json", b'"pilot": 2', b'"pilot": 4'),
                                   ("peer-3.log", b"SAMPLE 10 4", b"SAMPLE 10 3"),
                                   ("peer-1.log", b"INPUTT 2 0 3", b"INPUTT 2 32 3"),
                                   ("peer-2.log", b"LEVEL 1 Rhop_10", b"LEVEL 1 End_10"),
                                   ("host.world.log", b"OWNERS 7 1 2 3 4", b"OWNERS 7 1 2 3 5"),
                                   ("a.impact.log", b"REBOUND 5220", b"REBOUND 5221"),
                                   ("shot.log", b"5220 0 4 4 1", b"5220 0 4 5 1"),
                                   ("a.trace", b"AUTO 3 SCENE 50 1", b""),
                                   ("a.trace", b"EDGE 5082", b"APPLIED 5012 BOSS 9001 8\nEDGE 5082"),
                                   ("a.trace", b"5007 END_SCENE", b"5006 END_SCENE")):
                path = folder/name
                original = path.read_bytes()
                self.assertIn(old, original)
                path.write_bytes(original.replace(old, new, 1))
                with self.subTest(old=old), self.assertRaises(ValueError):
                    live.audit(folder)
                path.write_bytes(original)
            (folder/"skip-applied.txt").touch()
            with self.assertRaisesRegex(ValueError, "skip-applied"):
                live.audit(folder)

    def test_private_environment_and_byte_exact_receipts(self):
        with tempfile.TemporaryDirectory() as tmp:
            work, logs = Path(tmp)/"work", Path(tmp)/"logs"
            work.mkdir()
            logs.mkdir()
            with patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="End_10", OSO_PROFILE="shared",
                            OSO_CAMPAIGN_RULES="test.rules", R2_REGRESS_ADVSET="1"):
                env = live.environment(work, logs)
            self.assertEqual(env["OSO_PROFILE"], str(work/"profile"))
            self.assertEqual(env["OSO_AI_WATCH"], "18,20,49,51,55,61")
            self.assertEqual(env["OSO_RAZOR_INTERMISSION_LOG"], str(logs/"intermission.log"))
            flight = live.environment(work, logs, live.FLIGHT)
            self.assertEqual(flight["OSO_CHARGE_LOG"], str(logs/"charge.log"))
            self.assertEqual(flight["OSO_AI_WATCH"], "1,18,20,24,49,51,55,61")
            self.assertEqual(env["OSO_COMBAT_LOG"], str(logs/"combat.log"))
            self.assertFalse({"OSO_TEST_LEVEL_NEXT", "OSO_CAMPAIGN_RULES", "R2_REGRESS_ADVSET"} & env.keys())
            (logs/"a.trace").touch()
            (logs/"a.impact.log").write_bytes(b"IMPACT original\r\n")
            originals = {"exit-proof.txt": b"7777 Rhop_10 end_10 0\r\n",
                         "transition.txt": b"7777 end_10\n", "checkpoint-state.exit": b"\x00\xff"}
            for name, data in originals.items():
                (work/name).write_bytes(data)
            live.preserve(work, logs)
            self.assertEqual((logs/"impact.log").read_bytes(), b"IMPACT original\r\n")
            for name, data in originals.items():
                self.assertEqual((logs/name).read_bytes(), data)
                self.assertEqual((work/name).read_bytes(), data)

    def test_one_engine_only_after_native_boundary(self):
        # In-memory sockets and a fake supervisor: no process or listener.
        class Writer(BytesIO):
            async def drain(self):
                pass

            async def wait_closed(self):
                pass

        sockets = []

        async def connect(address, port):
            self.assertEqual((address, port), ("127.0.0.1", 12345))
            reader, writer = asyncio.StreamReader(), Writer()
            sockets.append((reader, writer))
            reader.feed_data(b"\n".join((b"ID %d" % len(sockets), *live.HELLO,
                                         b"LEVEL 1 Rhop_10", b"WORLD 1 12 12 0 0"))+b"\n")
            return reader, writer

        async def drain(root, relay):
            self.assertEqual(len(sockets), 4)
            for reader, writer in sockets:
                self.assertEqual(writer.getvalue(), b"JOIN\n"+live.SUBSCRIBE+b"INPUTT 1 0 0 1\n")
                reader.feed_eof()
            return 1

        async def supervisor(work, args, closed):
            self.assertEqual((args.level, args.players, args.capacity, args.campaign),
                             ("Rhop_10", 4, 4, None))
            args.port = 12345
            while len(sockets) < 4 or any(b"INPUTT" not in w.getvalue() for _, w in sockets):
                await asyncio.sleep(.001)
            (work/"transition.txt").write_bytes(b"1 end_10\n")
            await live.host.drain_world(work, None)
            self.fail("supervisor would consume transition and start a second engine")

        with tempfile.TemporaryDirectory() as tmp, patch.object(live.host, "session", supervisor), \
                patch.object(live.host, "drain_world", drain), patch.object(asyncio, "open_connection", connect):
            work, logs = Path(tmp)/"work", Path(tmp)/"logs"
            work.mkdir()
            logs.mkdir()
            asyncio.run(asyncio.wait_for(live.session(work, logs, 5500), 3))
            live.preserve(work, logs)
            self.assertEqual((logs/"transition.txt").read_bytes(), b"1 end_10\n")
            self.assertFalse((logs/"exit-proof.txt").exists())
            for seat in live.SEATS:
                self.assertTrue((logs/f"peer-{seat}.log").read_bytes().endswith(b"WORLD 1 12 12 0 0\n"))

    def test_historical_inputs_replay_but_unowned_damage_is_rejected(self):
        for suffix, tick in (("ez7xwzno", 6746), ("zvtcyq_e", 7436), ("xrromda2", 8306)):
            with self.subTest(capture=suffix):
                folder = live.ROOT/f"buildlogs/evidence/diagnostic-razor-{suffix}"
                if not folder.exists():
                    self.skipTest("local historical capture absent")
                reason = rf"unverified contact at {tick}: COMBAT owner=0, .*'READ', 100, 0, 1.*missing REBOUND"
                with self.assertRaisesRegex(ValueError, reason):
                    live.audit(folder)

    def test_pilot_three_verified_returns_stop_at_inactive_shell(self):
        folder = live.ROOT/"buildlogs/evidence/diagnostic-razor-a5svf0jd"
        if not folder.exists():
            self.skipTest("local pilot 3 capture absent")
        with self.assertRaisesRegex(ValueError, "9510: actor 20 inactive, phase 24 since 9508, "
                                                "3 verified rebounds, next active=None, reset=None"):
            live.audit(folder)
        visit, = live.parse_trace(live.one_file(folder, "*.trace").read_bytes())
        with self.assertRaisesRegex(ValueError, "P1 shot 48 released at 5189, first bomb at 5172"):
            live.verify_isolation(visit, (folder/"shot.log").read_text().splitlines())

    def test_r20_native_arena_is_not_flight_control_damage_or_victory(self):
        folder = live.ROOT/"buildlogs/evidence/diagnostic-razor-yj0bt8py"
        if not folder.exists():
            self.skipTest("local r20 capture absent")
        output = StringIO()
        with patch.object(live, "record", side_effect=AssertionError), redirect_stdout(output):
            self.assertEqual(live.main(["--capture", str(folder), "--require-arena"]), 0)
        r = json.loads(output.getvalue())
        self.assertEqual([c["frame"] for c in r["contacts"]], [6051, 6899, 8615])
        self.assertEqual((r["shared_ticks"], r["third_branch"], r["handoff_edge"],
                          r["arena"], r["ready"]), (30000, 8851, 16410, 16410, 16411))
        events = r["intermission"]["events"]
        self.assertEqual((events["deactivate"], events["end"], events["reactivate"]),
                         (8853, 16405, 16409))
        self.assertEqual(r["second_arena"], dict(first_vehicle=16410, last_vehicle=16676,
                                                 vehicle_ticks=267, direction_ticks=0, fire_ticks=0,
                                                 boss_losses=[]))
        self.assertFalse(r["victory"] or r["campaign_completion"] or r["departure"])

    def test_real_survey_cannot_substitute_for_four_peers(self):
        folder = live.ROOT/"buildlogs/evidence/survey-9e6wlqfp"
        if not folder.exists():
            self.skipTest("local historical survey absent")
        self.assertEqual(rhop_progress.inspect(folder)["activation"], 5012)
        with self.assertRaises((ValueError, FileNotFoundError)):
            live.audit(folder)


if __name__ == "__main__":
    unittest.main()
