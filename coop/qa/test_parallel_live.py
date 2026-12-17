"""Exercise the headless queue without launching any native processes."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import tempfile
import threading
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from qa import parallel_live as live


class ParallelLive(unittest.TestCase):
    def setUp(self):
        work=tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.folder=Path(work.name)

    def test_isolated_results_and_both_exit_and_receipt_required(self):
        def fake(command, *, stdout, env, **kwargs):
            self.assertNotIn("OSO_TEST_CHECKPOINT",env)
            self.assertNotIn("R2_RUN_BOX",env)
            self.assertIn("qa.sparse_live",command)
            self.assertIn("--extra-leases",command)
            stdout.write(f"Sparse evidence: {live.ROOT / 'buildlogs' / 'evidence' / 'test'}\n".encode())
            stdout.write(line)
            return SimpleNamespace(returncode=code)
        for i,(code,line,want) in enumerate(((0,b"PASS sparse seats\n",True),
                (1,b"PASS sparse seats\n",False),(0,b"PASS controls\n",False))):
            folder=self.folder/str(i)
            folder.mkdir()
            with patch.dict(live.os.environ,OSO_TEST_CHECKPOINT="80",R2_RUN_BOX="shared"),\
                    patch.object(live.subprocess,"run",fake):
                result=live.execute("seats",folder)
            self.assertEqual(result["passed"],want)
            self.assertEqual(result["evidence"],[str(Path("buildlogs/evidence/test"))])

    def test_parallel_failure_does_not_drop_active_or_queued_checks(self):
        barrier=threading.Barrier(2)
        def fake(name,folder):
            if name in ("boss","seats"):
                barrier.wait(timeout=5)
            if name=="boss":
                raise OSError("probe failed")
            return dict(passed=True)
        with patch.object(live,"execute",fake),redirect_stdout(StringIO()):
            self.assertFalse(live.run(["boss","seats","combat"],2,self.folder))
        report=json.loads((self.folder/"result.json").read_text())
        self.assertFalse(report["passed"])
        self.assertIn("probe failed",report["results"]["boss"]["error"])
        for name in ("seats","combat"):
            self.assertTrue(report["results"][name]["passed"])

    def test_reject_duplicate_log_and_invalid_parallelism_before_launch(self):
        with patch.object(live,"execute") as launch:
            for names,jobs in (([],1),(["boss","boss"],2),(["boss"],0),(["boss"],7)):
                with self.assertRaises(ValueError):
                    live.run(names,jobs,self.folder)
            launch.assert_not_called()

    def test_retry_uses_only_known_commands_and_keeps_unfinished_cases(self):
        path=self.folder/"result.json"
        requested={k:live.CASES[k][0] for k in ("guardian","falls","combat")}
        report=dict(requested=requested,results={"guardian":{"passed":False},"falls":{"passed":True}})
        path.write_text(json.dumps(report))
        self.assertEqual(live.retry_names(path),["guardian","combat"])
        requested["combat"]="different command"
        path.write_text(json.dumps(report))
        with self.assertRaises(ValueError):
            live.retry_names(path)
        path.write_text(json.dumps(dict(requested=["A","B","C","D"],
                results={"A":{"status":"scripted"},"B":{"status":"responsive"},
                         "C":{"status":"incomplete"}})))
        self.assertEqual(live.retry_names(path,matrix=True),["A","C","D"])

    def test_host_change_invalidates_successes_and_requeues_whole_batch(self):
        exe=self.folder/"host"
        exe.write_bytes(b"before")
        def fake(name,folder):
            exe.write_bytes(b"after")
            return dict(passed=True)
        with patch.object(live,"execute",fake),redirect_stdout(StringIO()):
            self.assertFalse(live.run(["seats","guardian"],1,self.folder,exe))
        self.assertEqual(live.retry_names(self.folder/"result.json"),["seats","guardian"])
