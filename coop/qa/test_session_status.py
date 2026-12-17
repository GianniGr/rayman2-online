"""Server operator status follows actual connections and never reports secrets."""
import asyncio
from contextlib import suppress
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import Mock

from net.client import Client
from net.server import SessionStatus, serve


class StatusChecks(unittest.TestCase):
    def test_disconnect_resume_replacement_and_pause(self):
        rows=[]
        status=SessionStatus(2,2,rows.append)
        peer=SimpleNamespace(link=Mock(),paused=False,last=10,token="PRIVATE",name="PRIVATE")
        peer.link.is_closing.return_value=False
        status.update({}, {}, 0, False, 10)
        status.update({1:peer}, {}, 0, False, 10)
        self.assertIn("P1 connecting",rows[-1])
        status.update({1:peer}, {}, 1, False, 10)
        self.assertIn("(1/2)",rows[-1])
        both={1:peer,2:peer}
        status.update(both, {}, 3, False, 10)
        self.assertIn("(2/2)",rows[-1])
        status.update(both, {}, 3, False, 10.1)
        self.assertEqual(len(rows),4)
        peer.paused=True
        status.update(both, {}, 3, True, 10.1)
        self.assertIn("Session paused",rows[-1])
        status.update({}, {2:"PRIVATE"}, 0, True, 10.2)
        self.assertIn("P2 reserved for reconnect",rows[-1])
        peer.paused=False
        status.update({2:peer}, {}, 2, False, 10.3)
        self.assertIn("P2 ready",rows[-1])
        status.update({2:peer}, {}, 2, False, 11)
        self.assertIn("P2 waiting for input",rows[-1])
        status.update({}, {}, 0, True, 20)
        self.assertIn("P2 open",rows[-1])
        self.assertNotIn("PRIVATE",str(rows))

    def test_console_error_is_local(self):
        report=Mock(side_effect=BrokenPipeError)
        status=SessionStatus(2,2,report)
        status.update({}, {}, 0, False, 10)
        status.update({}, {1:"token"}, 0, True, 11)
        report.assert_called_once()


class LiveConsole(unittest.IsolatedAsyncioTestCase):
    async def test_real_two_seat_relay(self):
        rows=[]
        async def expect(text):
            for _ in range(150):
                if rows and text in rows[-1]:
                    return
                await asyncio.sleep(.01)
            self.fail(str(rows))
        with TemporaryDirectory() as root:
            ready=asyncio.get_running_loop().create_future()
            task=asyncio.create_task(serve(root,0,ready=ready.set_result,status=SessionStatus(2,2,rows.append)))
            peers=[]
            try:
                address="127.0.0.1:%d" % await asyncio.wait_for(ready,3)
                for n in (1,2):
                    peers.append(await Client.connect(address))
                    await asyncio.gather(*(p.send(0) for p in peers))
                    await expect("(%d/2)" % n)
                await peers.pop().close()
                await expect("P2 open")
            finally:
                await asyncio.gather(*(p.close() for p in peers))
                task.cancel()
                with suppress(asyncio.CancelledError):
                    await task

