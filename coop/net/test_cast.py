"""In-memory relay checks for the shared MOVIE/WORLD cast subscription."""
import unittest
from unittest.mock import Mock

from net import server
from net.protocol import frame_key


COUNCIL = b"56,ptizetre_cine,SDZ_Pitizetre_C,110,0,0,1,2,3"
SWITCH = b"17,x,y,6,0,0,1,2,3"
POSE = str((413 << 16) + 359).encode()


class SharedCast(unittest.IsolatedAsyncioTestCase):
    def viewer(self, subscriptions):
        self.route = Mock(record=b"LEVEL 1 Learn_10\n", first=1)
        seats, peers = server.LiveSeats(2), {}
        self.peer = server.Peer(peers, seats, server.LiveBaseline(self.route))
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        self.peer.connection_made(link)
        self.peer.data_received(b"JOIN\n")
        self.peer.data_received(b"INPUT 1 0\nSCENES\nMOVIES\nWREF\n" + subscriptions)
        self.peer.level_record = self.route.record
        seats.skip.refresh(peers, seats)

    def publish(self, tick, pose=POSE):
        sent = []
        self.peer.write = sent.append
        for line in (b"SCENE %d 1\n" % tick, b"OWNERS %d 1 0 0 0\n" % tick,
                     b"MOVIE %d 1 51 1 CAST 1 50,21495809\r\n" % tick,
                     b"STATE %d 1 2 3 1 4 5 6\n" % tick,
                     b"WORLD %d 3 3 2 0 %s,%s %s,7\r\n" % (tick, COUNCIL, pose, SWITCH)):
            key = frame_key(line)
            self.assertIsNotNone(key)
            self.peer.seats.skip.observe(*key, line, self.route)
            self.peer.send(*key, line)
        scene, movie, state, world = sent
        self.assertEqual(scene, b"SCENE %d 1\n" % tick)
        self.assertTrue(state.startswith(b"STATE "))
        self.assertIn(b" CAST ", self.peer.seats.skip.movie.line)
        return movie, world

    async def test_subscriptions(self):
        for details in (False, True):
            for cast in (False, True):
                with self.subTest(details=details, cast=cast):
                    self.viewer(b"CAST1\n" * cast + b"DETAILS\n" * details)
                    movie, world = self.publish(1)
                    self.assertEqual(movie, b"MOVIE 1 1 51 1" + b" CAST 1 50,21495809" * cast + b"\r\n")
                    self.assertEqual(world, b"WORLD 1 3 3 2 0 " + COUNCIL + (b"," + POSE) * (cast and details)
                                     + b" " + SWITCH + b",7" * details + b"\r\n")

    async def test_upgrade_cannot_reference_the_old_filtered_world(self):
        self.viewer(b"DETAILS\nCAST1 1\n")
        self.publish(1)
        movie, world = self.publish(2, b"65536")
        self.assertNotIn(b" CAST ", movie)
        self.assertEqual(world, b"WREF 2 1 3 3 2 0 . .\r\n")
        self.peer.data_received(b"CA")
        self.assertIsNotNone(self.peer.reference_base)
        self.peer.data_received(b"ST1\r\n")
        self.assertIsNone(self.peer.reference_base)
        movie, world = self.publish(3)
        self.assertIn(b" CAST ", movie)
        self.assertTrue(world.startswith(b"WORLD "))
        self.assertIn(POSE, world)
        self.assertEqual(self.publish(4)[1], b"WREF 4 3 3 3 2 0 . .\r\n")
        self.assertEqual(self.publish(5, b"65536")[1], b"WREF 5 4 3 3 2 0 " + COUNCIL + b",65536 .\r\n")

    def test_preserve_every_interaction_byte(self):
        for value in range(256):
            detail = str(value).encode()
            line = b"WORLD 1 3 3 2 0 %s,%s %s,%s\n" % (COUNCIL, POSE, SWITCH, detail)
            expected = (value != 0 and value >> 4 in (0, 1, 2, 3, 4, 6, 8)
                        and value & 3 != 2 and value & 12 != 8)
            self.assertEqual(bool(frame_key(line)), expected, value)
            if expected:
                self.assertEqual(server.legacy_world(line, True), line.replace(b"," + POSE, b""))
                self.assertEqual(server.legacy_world(line), b"WORLD 1 3 3 2 0 %s %s\n" % (COUNCIL, SWITCH))

    def test_reject_out_of_profile_world_details(self):
        line = b"WORLD 1 3 3 1 0 %s,%s\n" % (COUNCIL, POSE)
        for bad in (b"256", b"65535", b"65537", b"0" + POSE, str(int(POSE) + 1).encode(), b"99999999"):
            self.assertIsNone(frame_key(line.replace(POSE, bad)), bad)
        for old, new in ((b"56,", b"55,"), (b"110,", b"111,"), (b"_cine", b"_bad"), (b"SDZ", b"ABC")):
            self.assertIsNone(frame_key(line.replace(old, new)), old)
