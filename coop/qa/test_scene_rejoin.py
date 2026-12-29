"""In-memory checks: no engine, sockets, checkout or installed data."""
from io import BytesIO
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

from net import server
from net.protocol import frame_key
from view import bast_playback_profiles


class SceneRejoin(unittest.TestCase):
    def test_dead_seat_gets_same_movie_then_release_before_respawn(self):
        route = SimpleNamespace(record=b"LEVEL 10 Bast_20\n", first=10)
        peers, seats = {}, server.LiveSeats(2)
        for _ in range(2):
            peer = server.Peer(peers, seats, server.LiveBaseline(route))
            peer.link = Mock()
            peer.link.is_closing.return_value = False
            peer.link.get_write_buffer_size.return_value = 0
            peer.admit()
            peer.data_received(b"ROSTER\nACTIVE\nSCENES\nMOVIES\nINPUT 1 0\n")
            peer.level_record = route.record
        self.assertEqual(seats.skip.refresh(peers, seats), 3)

        def send(*lines):
            for line in lines:
                key = frame_key(line)
                self.assertIsNotNone(key)
                seats.skip.observe(*key, line, route)
                for peer in peers.values():
                    peer.send(*key, line)

        def wire(peer):
            return b"".join(call.args[0] for call in peer.link.write.call_args_list)

        for dead in (1, 2):
            for peer in peers.values():
                peer.link.write.reset_mock()
            tick = 30 * dead
            token = 10 + dead
            life = b"LIFE %d %d 5\n" % (tick, dead)
            scene = b"SCENE %d %d\n" % (tick, token)
            movie = b"MOVIE %d %d 102 %d\n" % (tick, token, tick)
            send(life, scene, b"OWNERS %d 1 2 0 0\n" % tick, movie,
                 b"STATE %d 1 2 3 1 4 5 6\n" % tick)
            for peer in peers.values():
                self.assertNotIn(movie, wire(peer))
            send(b"WORLD %d 3 3 0 0\n" % tick)
            self.assertEqual(wire(peers[1]), wire(peers[2]))
            self.assertIn(life + scene + b"ACTIVE %d 3\n" % tick + movie, wire(peers[dead]))
            seats.skip.vote(peers[dead], tick, token)
            self.assertIn((dead, peers[dead].lease.generation), seats.skip.votes)
            for t, mask in ((tick + 1, dead), (tick + 2, 0)):
                send(b"LIFE %d %d %d\n" % (t, mask, 5 if mask else 0), b"SCENE %d 0\n" % t,
                     b"OWNERS %d 1 2 0 0\n" % t, b"STATE %d 1 2 3 1 4 5 6\n" % t,
                     b"WORLD %d 3 3 0 0\n" % t)
            for peer in peers.values():
                self.assertEqual(wire(peer).count(b"MOVIE "), 1)
                self.assertLess(wire(peer).index(b"SCENE %d 0\n" % (tick + 1)),
                                wire(peer).index(b"LIFE %d 0 0\n" % (tick + 2)))
            self.assertFalse(seats.skip.votes)
            self.assertIsNone(seats.skip.movie)

    def test_bast_installer_checks_both_comparison_results(self):
        src = Path("fixture/Rayman2.exe/src")
        cond, game = src / "AI/Cond.c", src / "GAM/GameEng.c"
        compare = b"        *p_lValue = MTH_M_bLess(xParam1, xParam2);"
        files = {game: b'#include "../oso_director.h"\n',
                 cond: b"AI_tdstNodeInterpret *oso_water_args=p_stTree;\r\n" + compare + b"\r\n"}
        header = Path(bast_playback_profiles.__file__).with_name("oso_bast_playback.h")
        files[header] = header.read_bytes()
        self.assertIn(b"long oso_bast_playback_compare(", files[header])
        with patch.object(Path, "read_bytes", lambda p: files[p]), \
                patch.object(Path, "write_bytes", lambda p, data: files.update({p: data})), \
                patch.object(Path, "open", lambda p, mode: BytesIO() if mode == "xb" else
                             self.fail("unexpected file access")):
            bast_playback_profiles.install(Path("fixture"))
            with self.assertRaises(ValueError):
                bast_playback_profiles.install(Path("fixture"))
        hook = files[cond].split(compare, 1)[1]
        self.assertNotIn(b"!*p_lValue", hook)
        self.assertEqual(hook.count(b"*p_lValue=oso_bast_playback_compare("), 1)
        self.assertIn(b"xParam1,xParam2,*p_lValue);", hook)
        self.assertIn(b'xParam2==7.5f', hook)
        self.assertEqual(files[game].count(b'#include "../oso_bast_playback.h"'), 1)


if __name__ == "__main__":
    unittest.main()
