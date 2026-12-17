"""Offline VEHICLE wire, relay and reconnect fixtures."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, call

if __package__:
    from . import server
    from .protocol import frame_key
else:
    import server
    from protocol import frame_key


RIDE = (b"VEHICLE %d 14 11 13 2 4 4294967295 7 -1.5 2e-3 0 "
        b"0 -32767 0 32767 0 0 4294967295 0 255\n")
INACTIVE = b"VEHICLE %d" + b" 0" * 19 + b"\n"
STATE = b"STATE %d 1 2 3 1 4 5 6\n"
WORLD = b"WORLD %d 10 5 0 0\n"


class VehicleWire(unittest.TestCase):
    def test_rhop_mounted_normal_flight_only(self):
        row = (RIDE % 81).replace(b"14 11 13", b"24 17 22").replace(b"0 255\n", b"12 30\n")
        self.assertEqual(frame_key(row), (b"VEHICLE", 81))
        for bad in (row.replace(b"24 17", b"52 17"), row.replace(b"22 2 4", b"22 3 4"),
                    row.replace(b"12 30", b"0 30"), row.replace(b"12 30", b"12 111"),
                    row.replace(b"2 4 4294967295 7", b"2 0 0 0")):
            self.assertIsNone(frame_key(bad))

    def test_ship_stays_installed_through_zero_hp(self):
        ship = (RIDE % 23).replace(b"14 11 13", b"19 14 18")
        for hp in (0, 6, 54, 60):
            self.assertEqual(frame_key(ship.replace(b"0 255\n", b"%d 60\n" % hp)), (b"VEHICLE", 23))
        self.assertIsNone(frame_key(ship))
        record = ship.replace(b"0 255\n", b"0 60\n")
        for other in (b"1 0 0 0", b"2 0 0 0", b"3 4 4294967295 7"):
            self.assertIsNone(frame_key(record.replace(b"2 4 4294967295 7", other)))

    def test_skiers_only_when_driven_and_distinct_from_serpents(self):
        for profile in (b"27 14 18", b"36 20 26"):
            record = (RIDE % 72).replace(b"14 11 13", profile)
            self.assertEqual(frame_key(record), (b"VEHICLE", 72))
            for other in (b"1 0 0 0", b"2 0 0 0", b"3 4 4294967295 7"):
                self.assertIsNone(frame_key(record.replace(b"2 4 4294967295 7", other)))
        for invalid in (b"21 12 15", b"37 21 27", b"27 20 26", b"36 14 18"):
            self.assertIsNone(frame_key((RIDE % 72).replace(b"14 11 13", invalid)))

    def test_profiles_and_occupants(self):
        for profile in (b"14 11 13", b"19 13 18", b"34 16 22", b"15 11 14",
                        b"23 15 21", b"17 12 16"):
            for occupants in (b"1 0 0 0", b"2 1 1 14", b"2 2 42 13", b"2 3 1 11",
                              b"2 4 4294967295 7", b"3 4 7 0", b"3 0 0 0"):
                row = (b"VEHICLE 9 " + profile + b" " + occupants
                       + b" 1 2 3 32767 0 0 0 32767 0 0 255 255\r\n")
                self.assertEqual(frame_key(row), (b"VEHICLE", 9), row)
        self.assertEqual(frame_key(RIDE % 1), (b"VEHICLE", 1))

    def test_invalid_profiles_phases_and_occupants(self):
        for header in (b"19 11 13 2 4 1 0", b"14 13 18 2 4 1 0", b"0 0 0 1 0 0 0",
                       b"14 11 13 0 0 0 0", b"14 11 13 4 0 0 0",
                       b"14 11 13 1 1 1 0", b"14 11 13 1 0 0 1",
                       b"14 11 13 2 0 0 0", b"14 11 13 2 5 1 0",
                       b"14 11 13 2 1 0 0", b"14 11 13 2 1 4294967296 0",
                       b"14 11 13 2 1 1 1", b"14 11 13 2 4 1 16",
                       b"14 11 13 3 0 1 0", b"14 11 13 3 1 0 0",
                       b"14 11 13 3 0 0 2", b"14 11 13 3 4 1 8"):
            row = (RIDE % 1).replace(b"14 11 13 2 4 4294967295 7", header)
            self.assertIsNone(frame_key(row), row)

    def test_inactive_requires_every_field_zero(self):
        self.assertEqual(frame_key(INACTIVE % 7), (b"VEHICLE", 7))
        for i in range(19):
            fields = [b"0"] * 19
            fields[i] = b"1"
            row = b"VEHICLE 7 " + b" ".join(fields) + b"\n"
            self.assertIsNone(frame_key(row), row)

    def test_framing_and_numeric_bounds(self):
        row = RIDE % 1
        for bad in (row[:-1], row[:-5] + b"\n", row[:-1] + b" 0\n", RIDE % 0):
            self.assertIsNone(frame_key(bad), bad)
        for i, bad in ((0, b"14.0"), (5, b"-1"), (6, b"+7"), (7, b"nan"),
                       (8, b"1e500"), (9, b"inf"), (10, b"-32768"), (15, b"32768"),
                       (11, b"0.0"), (16, b"4294967296"), (16, b"0xff"),
                       (17, b"-1"), (18, b"256")):
            parts = row.split()
            parts[i + 2] = bad
            self.assertIsNone(frame_key(b" ".join(parts) + b"\n"), (i, bad))

    def test_bad_geometry_or_hp_cannot_be_a_reconnect_pose(self):
        row = RIDE % 2
        for bad in (row.replace(b"-1.5", b"1e20"), row.replace(b"0 255\n", b"12 10\n"),
                    row.replace(b"32767 0 0 429", b"0 -32767 0 429"),
                    row.replace(b"-32767", b"-10")):
            self.assertIsNone(frame_key(bad), bad)


class VehicleRelay(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.stream = server.Stream(Path(temp.name) / "world.txt")
        self.baseline = server.LiveBaseline()

    def peer(self, *commands):
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        peer = server.Peer({}, server.Party(), self.baseline, self.stream)
        peer.connection_made(link)
        link.write.reset_mock()
        for command in commands:
            peer.data_received(command)
        return peer

    def publish(self, data, *peers):
        with self.stream.path.open("ab") as out:
            out.write(data)
        for row in self.stream.poll():
            self.baseline.observe(*row)
            for peer in peers:
                peer.send(*row)

    def test_opt_in_host_only_and_same_tick(self):
        guest = self.peer(b"VEH", b"ICLE\r\nVEHICLE\n")
        legacy = self.peer(b"EXTRA\n", INACTIVE % 1)
        self.publish(STATE % 1 + RIDE % 1 + RIDE % 2 + STATE % 3 + RIDE % 4, guest, legacy)
        self.assertEqual(guest.link.write.call_args_list, [call(STATE % 1), call(STATE % 3)])
        self.publish(INACTIVE % 4 + STATE % 4 + WORLD % 4, guest, legacy)
        common = [call(STATE % 4), call(WORLD % 4)]
        prefix = [call(STATE % 1), call(STATE % 3)]
        self.assertEqual(guest.link.write.call_args_list, prefix + [call(RIDE % 4)] + common)
        self.assertEqual(legacy.link.write.call_args_list, prefix + common)

    def test_baseline_replays_only_complete_subscribed_snapshot(self):
        self.publish(RIDE % 1 + STATE % 1 + WORLD % 1 + INACTIVE % 2 + STATE % 2)
        guest = self.peer(b"VEHICLE\nBASELINE\nBASELINE\n")
        legacy = self.peer(b"BASELINE\n")
        pair = [call(STATE % 1), call(WORLD % 1)]
        self.assertEqual(guest.link.write.call_args_list, [call(RIDE % 1)] + pair)
        self.assertEqual(legacy.link.write.call_args_list, pair)
        self.publish(WORLD % 2)
        guest = self.peer(b"VEHICLE\nBASELINE\n")
        self.assertEqual(guest.link.write.call_args_list,
                         [call(INACTIVE % 2), call(STATE % 2), call(WORLD % 2)])
        self.publish(STATE % 3 + WORLD % 3)
        guest = self.peer(b"VEHICLE\nBASELINE\n")
        self.assertEqual(guest.link.write.call_args_list, [call(STATE % 3), call(WORLD % 3)])

    def test_map_bound_live_and_baseline(self):
        route = self.baseline.route = Mock()
        guest = self.peer(b"VEHICLE\n")
        for tick, (level, profile) in enumerate((
                (b"Rodeo_40", b"34 16 22"), (b"Rodeo_60", b"15 11 14"),
                (b"Whale_05", b"23 15 21"), (b"Ile_10", b"17 12 16"),
                (b"Astro_00", b"14 11 13"), (b"Astro_10", b"14 11 13"),
                (b"Rodeo_10", b"19 13 18")), 1):
            route.first = tick
            route.record = b"LEVEL %d %s 1 1 1\n" % (tick, level)
            self.assertFalse(self.peer(b"VEHICLE\nBASELINE\n").link.write.called)
            guest.level_record = route.record
            row = (RIDE % tick).replace(b"14 11 13", profile)
            pair = [call(STATE % tick), call(WORLD % tick)]
            guest.link.write.reset_mock()
            self.publish(row + STATE % tick + WORLD % tick, guest)
            self.assertEqual(guest.link.write.call_args_list, [call(row)] + pair)
            replay = self.peer(b"VEHICLE\nBASELINE\n")
            self.assertEqual(replay.link.write.call_args_list, [call(route.record), call(row)] + pair)
        route.first = 8
        guest.level_record = route.record = b"LEVEL 8 Rodeo_60\n"
        guest.link.write.reset_mock()
        guest.send(b"VEHICLE", 7, (RIDE % 7).replace(b"14 11 13", b"15 11 14"))
        self.publish(RIDE % 8 + STATE % 8 + WORLD % 8, guest)
        self.assertEqual(guest.link.write.call_args_list, [call(STATE % 8), call(WORLD % 8)])
        replay = self.peer(b"VEHICLE\nBASELINE\n")
        self.assertNotIn(call(RIDE % 8), replay.link.write.call_args_list)

    def test_split_companion_cannot_cross_astro_visit(self):
        self.stream.movie_context = (1, 0, 1, "Astro_00")
        self.publish(RIDE % 12)
        self.stream.movie_context = (1, 11, 12, "Astro_10")
        guest = self.peer(b"VEHICLE\n")
        self.publish(STATE % 12 + WORLD % 12, guest)
        self.assertEqual(guest.link.write.call_args_list, [call(STATE % 12), call(WORLD % 12)])
        self.assertNotIn(call(RIDE % 12), self.peer(b"VEHICLE\nBASELINE\n").link.write.call_args_list)


if __name__ == "__main__":
    unittest.main()
