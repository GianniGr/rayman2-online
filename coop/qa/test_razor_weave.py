"""Pilot 10 offline regressions. Only synthetic frames and ordinary input packets."""
from io import BytesIO
import unittest

from qa import razor_live as live
from qa.test_razor_live import mounted


def casualty(dead=8):
    # 1yl87qxr 18384: P4 lost. 8gr74ny9 18051: P2 lost.
    data = mounted()
    data[b"LIFE"] = b"8 4".split() if dead == 8 else b"2 9".split()
    data[b"VEHICLE"] = (
        b"24 17 22 2 1 1 6 -60.9391937 16.2590961 -449.556396 -32767 0 0 0 -32767 0 0 30 30"
        if dead == 8 else
        b"24 17 22 2 1 1 12 -60.9391937 15.3924322 -449.556396 -32767 0 0 0 -32767 0 25034762 27 30"
    ).split()
    data[b"STATE"][:3] = data[b"VEHICLE"][7:10]
    data[b"WORLD"][:2] = [data[b"VEHICLE"][17], b"6" if dead == 8 else b"0"]
    data[b"EXTRA"][4] = b"6" if dead == 8 else b"3"
    data[b"EXTRA"][9] = b"0" if dead == 8 else b"3"
    if dead == 2:
        data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,14,3,3,-60.4717,-58.4623,-439.367,96"
    return data


def inputs(data, pilot, first=18366, seat=1):
    return [live.command(t, seat, data, pilot.revision, pilot)[0]
            for t in range(first, first+21, 3)]


class Weave(unittest.TestCase):
    def test_only_new_policy_turns_after_neutral_on_a_living_p1_mount(self):
        for dead, first in ((8, 18366), (2, 18033)):
            data = casualty(dead)
            for rev in (live.REARM, live.FLANK, live.SALVO):
                self.assertEqual(inputs(data, live.FlightPilot(rev), first), [0]*7)
            for seat in (2, 3, 4):
                self.assertEqual(inputs(data, live.FlightPilot(live.WEAVE), first, seat), [0]*7)
            self.assertEqual(inputs(data, live.FlightPilot(live.WEAVE), first),
                             [0]*6+[live.LEFT | live.DOWN])

    def test_requires_consistent_life_passengers_health_and_control(self):
        for field, index, value in (
                (b"LIFE", 0, b"0"), (b"LIFE", 0, b"9"), (b"ACTIVE", 0, b"7"),
                (b"VEHICLE", 4, b"2"), (b"VEHICLE", 5, b"9"), (b"VEHICLE", 6, b"14"),
                (b"VEHICLE", 6, b"12"), (b"VEHICLE", 6, b"0"), (b"EXTRA", 9, b"6"),
                (b"EXTRA", 4, b"0"), (b"WORLD", 1, b"0"), (b"WORLD", 0, b"0"),
                (b"STATE", 1, b"100"), (b"VEHICLE", 10, b"0"), (b"SCENE", 0, b"1")):
            with self.subTest(field=field, index=index, value=value):
                data = casualty()
                data[field][index] = value
                self.assertEqual(inputs(data, live.FlightPilot(live.WEAVE)), [0]*7)

    def test_missing_p1_sample_in_partial_ride_still_requires_fresh_neutral(self):
        data, pilot = casualty(), live.FlightPilot(live.WEAVE)
        pilot.observe(data, 6217)
        self.assertTrue(inputs(data, pilot)[-1])
        for t, seq, key in ((18387, 0, 0), (18390, 6217, 0), (18393, 6219, 6)):
            data[b"KEYS"][0] = b"%d" % key
            pilot.observe(data, seq)
            self.assertEqual(live.command(t, 1, data, live.WEAVE, pilot), (0, 1))
        data[b"KEYS"][0] = b"0"
        pilot.observe(data, 6220)
        self.assertEqual(live.command(18396, 1, data, live.WEAVE, pilot), (6, 1))

    def test_peer_rejects_old_straight_line_packet(self):
        stream = BytesIO(b"\n".join((b"ID 1", *live.HELLO, b"INPUTT 1 0 0 1",
                                     b"LEVEL 1 Rhop_10"))+b"\n")
        stream.name = "peer-1.log"
        peer = live.Peer(stream, 1, live.WEAVE)
        data = casualty()
        for seq, tick in enumerate(range(18366, 18384, 3), 2):
            peer.input(b"INPUTT %d 0 %d 1" % (seq, tick), tick, data)
        with self.assertRaisesRegex(ValueError, "unexpected P1 command at 18384"):
            peer.input(b"INPUTT 8 0 18384 1", 18384, data)

    def test_no_evasion_before_pursuit_threshold(self):
        data = mounted()
        data[b"VEHICLE"][7:16] = (
            b"-65.2107086 78.5250092 -439.189636 -10277 -1854 -31058 -11159 30752 1857").split()
        data[b"STATE"][:3] = data[b"VEHICLE"][7:10]
        data[b"WORLD"][-1] = b"25,boule_magique,OLD_boule_energ,46,3,3,-60.4717,-58.4623,-439.367,96"
        for hp in (17, 16):
            data[b"WORLD"][4] = b"20,Rhop,SUN_Rhop_MK1,110,%d,60,-33.3211,100.955,-464" % hp
            old, new = [inputs(data, live.FlightPilot(rev))[-1] for rev in (live.SALVO, live.WEAVE)]
            self.assertEqual(old == new, hp == 17)
            self.assertFalse(new & live.FIRE)
