"""Admission must complete before assigning or reserving any new seat."""
from hashlib import sha256
import unittest
from unittest.mock import Mock

from net.server import LiveSeats, Peer


def fingerprint(name):
    return sha256(name).hexdigest().encode()


BUILD = fingerprint(b"kit")[:12]
DATA = fingerprint(b"levels")[:24]
CODE = BUILD + b"-" + DATA
JOIN = b"JOIN 1 " + CODE + b"\n"


class PackageAdmission(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.seats = LiveSeats(2, CODE.decode())
        self.peers = {}

    def open(self, *chunks):
        link = Mock()
        link.is_closing.return_value = False
        link.get_write_buffer_size.return_value = 0
        peer = Peer(self.peers, self.seats)
        peer.connection_made(link)
        self.addCleanup(peer.connection_lost, None)
        for chunk in chunks:
            peer.data_received(chunk)
        return peer

    async def test_invalid_host_never_downgrades(self):
        for code in ("", " ", CODE, CODE.decode().upper(), CODE.decode()+"\n"):
            with self.assertRaises(ValueError):
                LiveSeats(2, code)

    async def test_silent_legacy_and_pipelined_joins_cannot_occupy_seats(self):
        for greeting in (b"JOIN\n", JOIN.replace(b" 1 ", b" 2 "), JOIN+b"CLAIM\n",
                         JOIN.upper(), b"X"*114, b"RESUME "+fingerprint(b"proof")+b"\n"):
            peer = self.open(greeting)
            peer.link.write.assert_called_once_with(b"ERROR PROTOCOL\n")
            peer.link.close.assert_called_once()
            peer.connection_lost(None)
        self.assertEqual(self.seats.identities, [0]*4)
        self.assertFalse(self.peers or self.seats.waiting)

    async def test_partial_join_is_not_a_legacy_request(self):
        peer = self.open(JOIN[:3])
        peer.link.write.assert_not_called()
        self.assertFalse(self.peers)
        for byte in JOIN[3:]:
            peer.data_received(bytes([byte]))
        self.assertEqual(peer.slot, 1)
        self.assertEqual(self.seats.identities, [1,0,0,0])
        self.assertFalse(self.seats.waiting)
        self.assertEqual([cmd.args[0] for cmd in peer.link.write.call_args_list],
                         [b"COMPAT 1\n", b"ID 1\n"])

    async def test_mismatch_and_stale_proof_preserve_reservation(self):
        original = self.open(JOIN)
        original.data_received(b"CLAIM\n")
        self.peers.pop(original.slot)
        self.seats.release(original)
        hold = self.seats.held.copy()
        resume = b"RESUME "+original.token+b" 1 "+CODE+b"\r\n"
        for request, error in (
                (resume.replace(BUILD, fingerprint(b"other kit")[:12]), b"ERROR BUILD\n"),
                (resume.replace(DATA, fingerprint(b"other game")[:24]), b"ERROR DATA\n"),
                (resume.replace(original.token, fingerprint(b"other proof")), b"ERROR RESUME\n")):
            refused = self.open(request)
            refused.link.write.assert_called_with(error)
            refused.link.close.assert_called_once()
            self.assertEqual(hold, self.seats.held)
            self.assertFalse(self.peers)
        recovered = self.open(resume[:73], resume[73:])
        self.assertFalse(self.seats.held)
        self.assertEqual(recovered.slot, original.slot)
        self.assertNotEqual(recovered.token, original.token)
        self.assertEqual(self.seats.identities, [1,0,0,0])

    async def test_legacy_relay_has_no_package_ack(self):
        self.seats = LiveSeats(2)
        self.open(b"JOIN\n").link.write.assert_called_once_with(b"ID 1\n")
        self.open(JOIN).link.write.assert_called_once_with(b"FULL\n")
