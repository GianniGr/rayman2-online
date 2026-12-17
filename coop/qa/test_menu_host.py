"""Supervisor tests use private control directories and no retail game data."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch, Mock

from net import menu_host as mh

CODE="0123456789ab-"+"abcd"*6


class Hosting(unittest.TestCase):
    def setUp(self):
        work=tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root=Path(work.name).resolve()
        self.ip=["192.168.10.1","127.0.0.1"]
        self.menu=mh.MenuHost(self.root,self.root/"menu",CODE,self.ip)
        self.box=self.menu.folder

    def request(self,n,cmd):
        (self.box/f"request{n}.txt").write_text(cmd)
        self.menu.tick()

    def test_idle_joins_and_bad_requests_cannot_start_a_host(self):
        with patch.object(mh,"select_slot") as select:
            self.menu.tick()
            self.assertEqual((self.box/"slot1.txt").read_text(),"1 NEW GAME\nSTART A NEW CO-OP STORY\n")
            for n,cmd in enumerate(("9 0 2","1 2 3","1 1 extra","1 127.0.0.1","1 0","2 1 1","2 1 5"),1):
                self.request(n,cmd)
                self.assertIn("CHECK",(self.box/f"reply{n}.txt").read_text())
            select.assert_not_called()
        self.assertIsNone(self.menu.process)
        self.assertFalse((self.root/"coop-saves").exists())

    def test_selected_slot_hidden_launch_cancel_rehost_and_exit(self):
        process=Mock()
        process.poll.return_value=None
        with patch.object(subprocess,"Popen",return_value=process) as start,\
             patch.object(subprocess,"CREATE_NO_WINDOW",0x8000000,create=True),\
             patch.object(mh,"ServerJob") as job:
            self.request(1,"2 1 4")
            cmd=start.call_args.args[0]
            self.assertEqual(cmd[cmd.index("--ip")+1],"127.0.0.1")
            self.assertEqual(cmd[cmd.index("--capacity")+1],"4")
            self.assertEqual(Path(cmd[cmd.index("--campaign")+1]),self.root/"coop-saves/story2.json")
            self.assertEqual(start.call_args.kwargs["creationflags"],0x8000000)
            self.menu.log.write_bytes(b"Not READY 12\nREADY 28")
            self.menu.tick()
            self.assertFalse((self.box/"reply1.txt").exists())
            self.menu.log.write_bytes(b"READY 28772\r\n")
            self.menu.tick()
            self.assertEqual((self.box/"reply1.txt").read_text(),"READY 28772\n")
            self.request(2,"0 1 4")
            self.assertTrue((self.box/"stop1").is_file())
            self.assertIsNone(self.menu.process)
            self.request(3,"1 0 3")
            cmd=start.call_args.args[0]
            self.assertEqual(cmd[cmd.index("--capacity")+1],"3")
            self.assertFalse((self.box/"reply3.txt").exists())
            self.assertEqual(start.call_count,2)
            self.menu.close()
            self.assertEqual(job.return_value.close.call_count,2)
            self.assertTrue((self.box/"stop3").is_file())

    @unittest.skipUnless(os.name=="nt","Windows process containment")
    def test_job_shutdown_reaps_only_owned_child(self):
        proc=subprocess.Popen([sys.executable,"-c","import time; time.sleep(20)"],
                              creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            job=mh.ServerJob(proc)
            self.assertIsNone(proc.poll())
            job.close()
            # A Windows job may report exit status zero on handle close.
            # Waiting for the sleeping child to exit promptly is the proof.
            proc.wait(timeout=3)
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=3)
