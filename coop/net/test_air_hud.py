"""Offline relay negotiation, filtering, framing and recovery tests."""
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock

from net import server


EMPTY = b" 0 0 0 0"
READINGS = b" 1 1 299 300 2 2 0 300" + EMPTY + b" 4 4 49 300"
HELLO = b"ROSTER\nGENERATIONS\nACTIVE\nHEALTH\nSCENES\nGATES\nTIMED\n"


def lines(peer, prefix):
    return [c.args[0] for c in peer.link.write.call_args_list if c.args[0].startswith(prefix)]


class AirRelay(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.stream = server.Stream(Path(temp.name)/"world.txt")
        self.baseline = server.LiveBaseline()
        self.peers = {}
        self.seats = server.LiveSeats(4)

    def connect(self, *, token=None, ready=True, opt=True):
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        p = server.Peer(self.peers, self.seats, self.baseline, self.stream)
        p.connection_made(link)
        p.data_received(b"RESUME "+token+b"\n" if token else b"JOIN\n")
        p.data_received(b"CLAIM\n"+HELLO)
        if opt:
            p.data_received(b"AIRH")
            p.data_received(b"UD 1\r\nAIRHUD 1\n")
        if ready:
            p.data_received(b"INPUTT 1 0 0\n")
        return p

    def append(self, raw):
        with self.stream.path.open("ab") as f:
            f.write(raw)
        for row in self.stream.poll():
            self.baseline.observe(*row)
            for peer in self.peers.values():
                peer.send(*row)

    def frame(self, tick, *, air=READINGS, owners=b"1 2 3 4", dead=0):
        raw = b"" if air is None else b"AIRDATA %d"%tick + air + b"\n"
        if owners:
            raw += b"OWNERS %d "%tick + owners + b"\n"
        if dead is not None:
            raw += b"LIFE %d %d 0\n" % (tick, dead)
        self.append(raw + b"STATE %d 1 2 3 1 4 5 6\nWORLD %d 3 3 0 0\n" % (tick,tick))

    def test_bounds(self):
        def key(group):
            return server.frame_key(b"AIRDATA 4294967295 " + group + EMPTY*3 + b"\r\n")
        self.assertEqual(key(b"1 4294967295 0 300"), (b"AIRDATA", 4294967295))
        for bad in (b"1 0 1 300", b"0 1 1 300", b"2 1 1 300", b"1 1 -1 300",
                    b"1 1 300 300", b"1 1 299 301", b"1 1 0 0", b"1 1 1.2 300",
                    b"1 1 nan 300", b"1 1 1", b"1 1 1 300 0", b"1 1 0 300 ",
                    b"1 4294967296 0 300", b"1 1 0 +300", b"1 1 1 4294967596"):
            self.assertIsNone(key(bad), bad)
        self.assertIsNone(server.frame_key(b"AIRDATA 1" + READINGS.replace(b"2 2", b"1 2") + b"\n"))
        self.assertIsNone(server.frame_key(b"AIR 1 2 2 2 10 300\n"))

    async def test_only_own_seat_legacy_and_no_upload(self):
        a, b, c, d = (self.connect(opt=i!=1) for i in range(1,5))
        self.assertFalse(lines(a, b"AIR"))
        self.assertEqual(lines(b, b"AIR"), [b"AIRHUD 1 2 2\n"])
        b.data_received(b"AIR 1 2 2 2 299 300\nAIRDATA 1"+READINGS+b"\n")
        self.assertEqual((b.seq, b.mask), (1, 0))
        self.frame(1)
        self.assertFalse(lines(a,b"AIR") or lines(c,b"AIR "))
        self.assertEqual(lines(b,b"AIR "), [b"AIR 1 2 2 2 0 300\n"])
        self.assertEqual(lines(d,b"AIR "), [b"AIR 1 4 4 4 49 300\n"])
        self.assertEqual(lines(d,b"")[-3:], [b"AIR 1 4 4 4 49 300\n",
                         b"STATE 1 1 2 3 1 4 5 6\n", b"WORLD 1 3 3 0 0\n"])
        self.assertFalse(any(lines(p,b"AIRDATA") for p in (a,b,c,d)))

    async def test_resume_rejects_old_baseline_and_replacement(self):
        p = self.connect()
        self.frame(1)
        self.seats.release(self.peers.pop(1))
        resumed = self.connect(token=p.token)
        resumed.data_received(b"BASELINE\n")
        self.assertEqual(lines(resumed,b"AIR"), [b"AIRHUD 1 1 2\n"])
        self.assertTrue(lines(resumed,b"WORLD 1 "))
        self.frame(2, air=b" 1 2 75 300"+EMPTY*3)
        self.assertEqual(lines(resumed,b"AIR "), [b"AIR 2 1 1 2 75 300\n"])
        resumed.data_received(b"LEAVE\n")
        self.seats.release(self.peers.pop(1))
        replacement = self.connect()
        replacement.data_received(b"BASELINE\n")
        self.frame(3, air=b" 1 3 75 300"+EMPTY*3, owners=b"3 0 0 0")
        self.assertFalse(lines(replacement,b"AIR "))
        self.frame(4, air=b" 3 3 198 300"+EMPTY*3, owners=b"3 0 0 0")
        self.assertEqual(lines(replacement,b"AIR "), [b"AIR 4 1 3 3 198 300\n"])

    async def test_live_and_staged_boundaries(self):
        p = self.connect(ready=False)
        self.frame(1)
        p.data_received(b"INPUTT 1 0 0\n")
        self.frame(2, dead=1)
        self.frame(3, dead=None)
        self.frame(4, owners=None)
        self.frame(5, owners=b"0 2 3 4")
        self.frame(6, air=None)
        self.stream.movie_context = (1,0,1,"Whale_05")
        self.append(b"AIRDATA 7"+READINGS+b"\n")
        self.stream.movie_context = (1,6,7,"Whale_10")
        self.frame(7, air=None)
        self.baseline.route = SimpleNamespace(first=9,record=b"LEVEL 9 Whale_10\n")
        self.frame(8)
        self.frame(9)
        self.assertFalse(lines(p,b"AIR "))
        p.level_record = self.baseline.route.record
        self.frame(10)
        self.assertEqual(lines(p,b"AIR "), [b"AIR 10 1 1 1 299 300\n"])
