"""Replay the second dispenser cycle without an engine or external logs."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from world.sparse_carry import verify_retake


class DispenserReplay(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.logs = Path(work.name)
        self.host = {t: {23: (6, 128 if t < 967 else 32)} for t in range(1, 997)}
        self.calls = [(947, "eCond_CollidePersoZDENoWithPersoZDENo", "1")]
        self.calls += [(t, "eProc_SetPersoAtModulePosition", "-1") for t in range(967, 997)]
        self.edges = [(901,1,1,5), (901,0,2,7), (941,0,5,6), (967,0,6,4), (967,1,6,2)]
        self.audit = self.logs / "dispenser.log"
        self.audit.write_text("RESET Cask_30 241 23 4\nRETAKE Cask_30 664 23 2\n"
                              "RESET Cask_30 901 23 2\nRETAKE Cask_30 967 23 2\n")

    def verify(self):
        return verify_retake(self.logs, self.host, self.calls, self.edges, 241,
                             dict(take=664, release=781))

    def test_confirmed_second_take(self):
        self.assertEqual(self.verify()["take"], 967)

    def test_old_contact(self):
        self.calls[0] = (644, *self.calls[0][1:])
        self.assertRaises(ValueError, self.verify)

    def test_incomplete_reset(self):
        del self.edges[0]
        self.assertRaises(ValueError, self.verify)

    def test_stale_wire_owner(self):
        self.host[919][23] = (6, 32)
        self.assertRaises(ValueError, self.verify)

    def test_wrong_live_decision(self):
        self.audit.write_text(self.audit.read_text().replace("RETAKE", "STALE", 1))
        self.assertRaises(ValueError, self.verify)
