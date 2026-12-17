"""One normal drill plus deliberate failure classification in the offline test gate."""
import unittest
from unittest.mock import patch

from net import server
from qa.reconnect_stress import Failure, stress


class LeaseLifecycle(unittest.IsolatedAsyncioTestCase):
    async def test_complete_recovery_and_fresh_claim(self):
        run, = await stress(1)
        self.assertEqual(run["disconnected"], [1,4])
        self.assertEqual(run["resumed"], [4,1])
        self.assertEqual(run["hold_seconds"], 8)
        self.assertEqual(run["last_stage"], "expiry and fresh admission")

    async def test_old_channel_same_sequence_is_classified(self):
        send = server.Peer.send

        def faulty(peer,kind,tick,line):
            if kind==b"SAMPLES" and tick==3 and peer.slot==4:
                # Fault injection in this test only. The real relay should
                # reject an old receipt even with matching sequence and mask.
                peer.write(b"SAMPLE 3 3\n")
                return
            send(peer,kind,tick,line)

        with patch.object(server.Peer,"send",faulty):
            with self.assertRaises(Failure) as raised:
                await stress(1)
        self.assertEqual(raised.exception.details,
                         dict(stage="retired input and receipt isolation",
                              cause="wrong lease acknowledged",seat=4))
