"""Disposable primary saves and four timed journals. No engine or listener."""
from collections import defaultdict
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.checkpoints import Checkpoints
from net.progress import Progress
from qa import teensie_cold as cold, test_teensie_from_ly as fixture


IDS = "1 2 3 4"
XYZ = "-0.145 5.261 2.304"


def save(folder):
    folder.mkdir()
    game = Campaign(folder/"campaign.json", ["Bast_22", "Learn_60", "Raycap"], "Bast_22", dedicated=True)
    old = fixture.entry("Learn_60", 12523, 71, ())
    game.advance("Learn_60", (152, 1, 0), prepare=Progress.prepare_transfer(old))
    raw = fixture.entry("Raycap", 11370, 72, (848,))
    game.advance("Raycap", (220, 1, 1), prepare=Progress.prepare_transfer(raw))
    (folder/"final").mkdir()
    (folder/"final/entry-update.log").write_text(fixture.application("Raycap", raw).replace(
        "FLAGS 2 0 0 0 0", "FLAGS 2 0 0 0 1"))
    (folder/"survey.log").write_text("SURVEY Raycap ENTRY\nCELL 26 32768\nCELL 34 64\nHEALTH 1 1 2 12 30 110\n")
    seal(folder)
    return dict(passed=True, diagnostic=True, earned=False, stage="transferred", arrival=11371,
                host=cold.digest(cold.live.HOST), epoch=72, rescue=dict(grant=10006),
                lineage=dict(campaign=game.campaign_id, rules=cold.digest(cold.ly.RULES), epoch=71,
                             source=cold.route.SOURCE, manifest=cold.route.MANIFEST),
                save=dict(revision=3, entry=[220, 1, 1], awards=[848, 1095],
                          entry_sha256=cold.digest(Progress.for_campaign(folder/"campaign.json", 3).entry)))


def seal(folder):
    (folder/"handoff.json").write_text(json.dumps(cold.inventory(folder)))


class Peer:
    def __init__(self, seat, lines):
        self.slot, self.seq, self.writer = seat, 0, self
        self.lines = iter(lines)
        self.sent = []

    def write(self, row):
        self.sent.append(row)

    async def drain(self):
        pass

    async def _line(self):
        line = next(self.lines, None)
        return (line+"\n").encode() if line else b""


async def offline(work, run, ticks, restart):
    """Exercise the real staging, supervision observers and socket pilot offline."""
    if not restart or ticks != 360 or "OSO_TEST_LEVEL_NEXT" in os.environ:
        raise AssertionError("Wrong listener options")
    game, raw, recovery = cold.slot(run)
    folder = run.parent/cold.SOURCE
    slot = Progress.for_campaign(run/"campaign.json", 3)
    cp = Checkpoints(work, "Raycap", campaign_path=run/"campaign.json", campaign_id=game.campaign_id)
    if cp.request_resume(slot) is not None or (work/"restore.txt").exists():
        raise AssertionError("Unexpected checkpoint")
    print("Campaign recovery", json.dumps(recovery, sort_keys=True))
    print("Online campaign Raycap visit 3 save", run/"campaign.json")
    print("Waiting for 4 active player(s) on 127.0.0.1\nREADY 51234\nStarting Raycap")
    env = dict(OSO_HEALTH_EPOCH="73", OSO_HEALTH_TRANSFER="1", OSO_ENTRY="220 1 1")
    cp.prepare_health_entry(env, slot.entry_data("Raycap"))
    (work/"drivers.txt").write_text(f"15 {IDS} {IDS}")
    trace = cold.route.host.engine_trace(env, work, "Raycap", None, run)
    print("CAMPAIGN 3 Raycap 1")
    (work/"game.log").touch()
    (work/"maps.txt").write_text("1 Raycap\n")
    (work/"checkpoint.log").write_text("ENTRY Raycap PLAYER\n")
    (work/"entry-update.log").write_bytes((folder/"final/entry-update.log").read_bytes())
    Path(env["OSO_SAVE_SURVEY"]).write_text("OHP1 ENTRY Raycap 0 0 0 0 12 30 110 12\n"+"".join(
        f"OHP1 UNMATCHED Raycap 0 {s} {s} {s} 0 0 0 0\n" for s in (2, 3, 4))+(folder/"survey.log").read_text())
    trace.write_text("VISIT 1 Raycap\nEDGE 1 Raycap 12 10 11 0 1 2\n"
                     "EDGE 2 Raycap 12 10 11 0 2 3\nEDGE 52 Raycap 12 10 11 0 3 4\n")
    trace.with_suffix(".trace.ai").touch()
    Path(env["OSO_SHOT_LOG"]).write_text(
        "SHOT Menu 1 ALLOC 0 1 0 0 0 0 popolopoi_menu ARG_CurseurMenu\n"
        "SHOT Menu 61 RELEASE 0 1 0 0 0 0 _ _\n"
        "SHOT Raycap 184 ALLOC 3 2 0 0 0 0 alphabet CHG_TexteMenu\n")
    logs = defaultdict(list)
    wire = {}
    for s in cold.SEATS:
        wire[s] = ["TIMED 1", "ROSTER 15", *(f"NAME {i} Player {i}" for i in cold.SEATS),
                   "GENERATIONS "+IDS, "HEADING 1", "LEVEL 1 Raycap 220 1 1"]
    world = cold.ly.world_values(raw)
    for t in range(ticks+1):
        seq = t//3+1
        keys = [1 << i if 90+60*i <= t < 120+60*i else 0 for i in range(4)]
        if t < ticks and not t % 3:
            for s in cold.SEATS:
                status = "OK" if t else "STALE"
                logs["relay.input.log"].extend([
                    f"RECV {10*t+2} {s} {s} {seq} {keys[s-1]} {t} {t} {status}",
                    f"COMMIT {10*t+2} {s} {s} {seq} {keys[s-1]} {t} {s if t else 0} {status}"])
        if t == ticks:
            break
        n = t+1
        logs[trace.stem+".interaction.log"].append(f"LEVEL {n} {n} Raycap")
        if not n % 60:
            logs[trace.stem+".life.log"].append(f"LIFE {n} 0 0 0 0 0")
        channels = dict(CREDIT="0 0 -1", FLAGS=" ".join(map(str, world[:7])),
                        CELLS=" ".join(map(str, world[7:])), MAXHP="30 30", SCENE="0", EGATE="0",
                        EXTRA=f"12 {XYZ} 12 30 {XYZ} 12 30", KEYS=" ".join(map(str, keys))+" 0 0 0 0 1 1 1 1",
                        STATE=f"{XYZ} 1 {XYZ}", WORLD="12 12 1 0 12,Gen_NIK,NIK_Gen_Raycap,78,3,3,0,1,1")
        samples = []
        for s in cold.SEATS:
            gen, sample = (s, seq) if seq > 1 else (0, 0)
            samples.extend([gen, sample])
            k = keys[s-1]
            if n > 1 or s > 1:
                logs["native.input.log"].append(f"POLL {10*t+5} {s} {seq} {gen} {k} {t%3} OK 0")
            if s > 1:
                logs[trace.stem+".movement.log"].append(f"MOVE1 {n} {s} {s} Raycap {k} 29439 {k} 767 0 1 {XYZ}")
            wire[s].extend([f"LIFE {n} 0 0", f"ACTIVE {n} 15", f"SAMPLE {n} {sample}"])
            wire[s].extend(f"{ch} {n} {v}" for ch, v in channels.items())
        logs["native.input.log"].append(f"FRAME {10*t+6} {n}")
        logs["session.world.log"].extend([f"OWNERS {n} {IDS}", f"HEADING {n} 1", f"LIFE {n} 0 0 0 0 0",
                                          f"SAMPLES {n} "+" ".join(map(str, samples))])
        logs["session.world.log"].extend(f"{ch} {n} {v}" for ch, v in channels.items())
    for name, lines in logs.items():
        (run/name).write_text("\n".join(lines)+"\n")
    for s in cold.SEATS:
        peer = Peer(s, wire[s])
        await cold.astro_route.stream(peer, run, restart)
        if peer.sent != [cold.live.SUBSCRIBE]+[line for line in (run/f"p{s}.log").read_bytes().splitlines(True)
                                              if line.startswith(b"INPUTT ")]:
            raise AssertionError("Different timed wire and journal")
    print("Session complete\nRecorded host world", run/"session.world.log")


class Cold(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)/cold.SOURCE
        binary = Path(tmp.name)/"fixture.bin"
        binary.write_bytes(b"fixture")
        with patch.object(cold.live, "HOST", binary):
            cls.report = save(cls.folder)
            for mock in (patch.object(cold, "MANIFEST", cold.digest(cls.folder/"handoff.json")),
                         patch.object(cold.route, "audit", return_value=cls.report)):
                mock.start()
                cls.addClassCleanup(mock.stop)
            with patch.object(cold.astro_route, "session", offline), redirect_stdout(StringIO()), \
                    patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="Raycap"):
                cls.run_dir = cold.record(cls.folder)

    def reject(self, name, old, new, error):
        path, = self.run_dir.glob(name)
        original = path.read_bytes()
        self.assertIn(old, original)
        try:
            path.write_bytes(original.replace(old, new, 1))
            seal(self.run_dir)
            with self.assertRaisesRegex(ValueError, error):
                cold.audit(self.run_dir)
        finally:
            path.write_bytes(original)
            seal(self.run_dir)

    def test_complete_replay_is_offline(self):
        with patch.object(cold.route, "capture", side_effect=AssertionError("unexpected launch")):
            result = cold.audit(self.run_dir)
        self.assertTrue(result["passed"] and result["diagnostic"])
        self.assertFalse(result["earned"] or result["campaign_credit"])
        self.assertEqual(result["awards"], [848, 1095])
        self.assertEqual(result["campaign"], self.report["lineage"]["campaign"])
        self.assertEqual(result["owners"], [1, 2, 3, 4])
        self.assertEqual([p["held"] for p in result["peers"].values()], [30]*4)
        self.assertEqual(result["unmatched"], [2, 3, 4])
        self.assertEqual(cold.digest(self.folder/"handoff.json"), cold.MANIFEST)
        self.assertEqual(cold.inventory(self.folder), cold.route.read(self.folder/"handoff.json"))

    def test_gate_precedes_staging_and_replays_on_audit(self):
        with patch.object(cold.route, "audit", side_effect=ValueError("incomplete upstream")), \
                patch.object(cold.route, "capture") as launch, patch.object(tempfile, "mkdtemp") as create:
            for func, path in ((cold.record, self.folder), (cold.audit, self.run_dir)):
                with self.assertRaisesRegex(ValueError, "incomplete upstream"):
                    func(path)
            create.assert_not_called()
            launch.assert_not_called()
        with patch.object(cold, "MANIFEST", "0"*64), patch.object(cold.route, "audit") as audit:
            with self.assertRaisesRegex(ValueError, "retained"):
                cold.record(self.folder)
            audit.assert_not_called()
        with patch.dict(self.report, passed=False):
            with self.assertRaisesRegex(ValueError, "Unproven"):
                cold.record(self.folder)

    def test_campaign_and_listener(self):
        self.reject("initial/campaign.json", b"Raycap", b"Bonux", "pre-launch")
        self.reject("campaign.json.recovery", b"Raycap", b"Bonux", "companions")
        reserve = Progress.for_campaign(self.run_dir/"campaign.json", 3).entry_reserve
        self.reject(reserve.name, b"OSP3", b"OSP2", "companions")
        self.reject("route.json", b"11370", b"11371", "linkage")
        self.reject("entries.log", b"11370:", b"11369:", "OSP3")
        self.reject("host.log", b"CAMPAIGN 3 Raycap 1", b"CAMPAIGN 3 Raycap 11371", "supervisor")
        for prior in (b"71", b"72"):
            self.reject("launch.log", b"73", prior, "listener")
        self.reject("survey.log", b"UNMATCHED Raycap 0 4", b"ENTRY Raycap 0 4", "guest HP")
        self.reject("survey.log", b"12 30 110", b"10 30 110", "fixed health")
        self.reject("survey.log", b"CELL 26 32768", b"CELL 26 0", "health survey")
        self.reject("final/entry-update.log", b"APPLIED 1", b"APPLIED 0", "final native")
        self.reject("*.trace", b"EDGE 52", b"EDGE 51", "opening")

    def test_control_chain_and_world(self):
        self.reject("shot.log", b"alphabet CHG_TexteMenu", b"projectiles Alw_Projectile_", "pool activity")
        self.reject("p4.log", b"NAME 4 Player 4", b"NAME 4 Player 3", "names")
        self.reject("p4.log", b"LEVEL 1 Raycap 220 1 1", b"LEVEL 1 Raycap 220 1 7", "LEVEL")
        self.reject("p2.log", b"INPUTT 51 2 150", b"INPUTT 51 32 150", "timed command")
        self.reject("p3.log", b"ACTIVE 150 15", b"ACTIVE 150 11", "divergent")
        self.reject("p1.log", b"DRIVERS 1 15", b"DRIVERS 1 14", "driver")
        self.reject("p4.log", b"SAMPLE 271 91", b"SAMPLE 271 90", "SAMPLE")
        self.reject("p2.log", b"FLAGS 211 0 0 0 1", b"FLAGS 211 0 0 0 0", "divergent")
        self.reject("p3.log", b"MAXHP 300 30 30", b"MAXHP 300 30 29", "divergent")
        self.reject("relay.input.log", b"RECV 2702 4 4", b"RECV 2702 4 3", "relay owner")
        self.reject("native.input.log", b"POLL 2705 4 91 4 8", b"POLL 2705 4 91 4 0", "poll disagrees")
        self.reject("native.input.log", b"POLL 2705 4 ", b"POLL 2705 3 ", "polling order")
        self.reject("*.movement.log", b"MOVE1 271 4 4", b"MOVE1 271 4 2", "lease")
        self.reject("*.world.log", b"OWNERS 190 1 2 3 4", b"OWNERS 190 1 2 3 3", "party")
        self.reject("*.world.log", b"WORLD 290 12 12", b"WORLD 290 12 10", "party HP")
        self.reject("*.world.log", b" 32768 0 ", b" 0 0 ", "Changed World")
        self.reject("*.world.log", b" 64 2147483648", b" 0 2147483648", "Changed World")

    def test_inventory_and_forced_restore(self):
        extra = self.run_dir/"restore.txt"
        try:
            extra.touch()
            with self.assertRaisesRegex(ValueError, "inventory"):
                cold.audit(self.run_dir)
            seal(self.run_dir)
            with self.assertRaisesRegex(ValueError, "restore"):
                cold.audit(self.run_dir)
        finally:
            extra.unlink()
            seal(self.run_dir)


if __name__ == "__main__":
    unittest.main()
