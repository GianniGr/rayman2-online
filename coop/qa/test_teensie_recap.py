"""Disposable protocol fixtures. No listener, game, or retained evidence required."""
from collections import defaultdict
from contextlib import redirect_stdout
from io import StringIO
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from net import test_progress
from net.campaign import Campaign
from net.checkpoints import Checkpoints
from net.progress import Progress
from qa import teensie_recap as recap, test_teensie_cold as fixture
from qa import test_teensie_from_ly as saves
from qa.test_bonus_finish import application


EXIT = 723
IDS = "1 2 3 4"
GUEST = "-0.145 5.261 2.304"
CURSOR = "-18.252 -18.284 -8.219"


def snapshot(*args, **kwargs):
    """Keep the one-cage route's pre-counter sentinel in both disposable OSP3 entries."""
    raw = test_progress.world_snapshot(*args, **kwargs, field_50=1)
    field = recap.checkpoints.SCRIPT.pack(3, 0, 0, 45, 1, 2, 0x5084, 1, 0, bytes(4))
    return saves.seal(raw[:-4].replace(field, field[:-4]+b"\xff\0\0\0", 1))


def applied(level, raw):
    return application(level, raw).replace("FLAGS 2 0 0 0 0 0 0 0", "FLAGS 2 0 0 255 1 0 1 0")


def traces(src, dst):
    src.write_text("VISIT 1 Raycap\nEDGE 1 Raycap 12 10 11 0 1 2\nEDGE 2 Raycap 12 10 11 0 2 3\n"
                   "EDGE 52 Raycap 12 10 11 0 3 4\nEDGE 184 Raycap 65540 7 7 0 1 4\n"
                   "EDGE 607 Raycap 65541 5 5 0 1 2\nBOUNDARY 723 EXIT mapmonde 0\n")
    dst.write_text("VISIT 1 Mapmonde\nEDGE 2 Mapmonde 12 2 11 0 1 2\n"
                   "EDGE 4 Mapmonde 13 11 12 0 1 2\nEDGE 4 Mapmonde 15 11 12 0 1 2\n"
                   "EDGE 93 Mapmonde 83 3 32 0 1 3\nEDGE 93 Mapmonde 83 3 32 0 3 4\n")
    calls = []
    for t in range(2, EXIT+1):
        calls.append(f"Raycap {t} 12 1 eProc_LaunchAGO -1")
        if t == 2:
            calls.append("Raycap 2 12 1 eProc_GetUsedExitIdentifier -1")
        if t in (2, 52):
            calls.append(f"Raycap {t} 12 1 eProc_ChangeMyComport -1")
        if t == 184:
            calls.extend("Raycap 184 12 4 eProc_"+op+" -1" for op in
                         ["IntToText"]*2+["FormateTexte"]*2+["JffTxt_Affiche"])
            calls.extend(["Raycap 184 12 6 eFunc_GenerateObject -1", "Raycap 184 12 6 eCond_Alw_IsMine 1"])
        if t >= 185:
            calls.append(f"Raycap {t} 12 7 eProc_JffTxt_Affiche -1")
            calls.append(f"Raycap {t} 12 8 eCond_PressedBut {int(t == EXIT)}")
    calls.extend("Raycap 723 12 8 "+op for op in
                 ("eCond_Equal 1", "eCond_Et 1", "eProc_GetUsedExitIdentifier -1", "eProc_SetUsedExitIdentifier -1",
                  "eProc_SetHitPointsInit -1", "eFunc_GetHitPoints -1", "eCond_Ou 0", "eProc_ChangeMap -1"))
    src.with_suffix(".trace.ai").write_text("\n".join(calls)+"\n")
    dst.with_suffix(".trace.ai").write_text(
        "Mapmonde 2 12 1 eProc_GetUsedExitIdentifier -1\nMapmonde 2 12 1 eProc_SetUsedExitIdentifier -1\n"
        "Mapmonde 2 12 1 eProc_SetBooleanInArray -1\nMapmonde 3 15 1 eFunc_GetBooleanInArray -1\n"
        "Mapmonde 3 15 1 eCond_Equal 1\nMapmonde 3 15 1 eCond_Equal 1\nMapmonde 3 15 1 eCond_Et 1\n"
        "Mapmonde 3 15 1 eProc_SetBooleanInArray -1\n")
    src.with_suffix(".pool.log").write_text(
        "SPAWN 2 2 3 alphabet CHG_TexteMenu\nSPAWN 2 3 4 projectiles Alw_Projectile_\n")
    dst.with_suffix(".pool.log").write_text("SPAWN 2 2 3 fleche MIC_fleche_help\n")
    (src.parent/"shot.log").write_text(
        "SHOT Raycap 184 ALLOC 3 2 0 0 0 0 alphabet CHG_TexteMenu\n"
        "SHOT Raycap 607 ALLOC 4 3 0 2 2 1 projectiles Alw_Projectile_\n"
        "SHOT Mapmonde 4 ALLOC 3 2 0 1 1 0 fleche MIC_fleche_help\n")


async def journals(run, src, dst, world):
    logs = defaultdict(list)
    wire = {s: ["TIMED 1", "ROSTER 15", *(f"NAME {i} Player {i}" for i in recap.SEATS),
                "GENERATIONS "+IDS, "HEADING 1", "LEVEL 1 Raycap 220 1 1"] for s in recap.SEATS}
    for t in range(1, 841):
        hub = t > EXIT
        local = t-EXIT if hub else t
        name, trace = ("Mapmonde", dst) if hub else ("Raycap", src)
        if hub and local == 1:
            for peer in wire.values():
                peer.append("LEVEL 724 Mapmonde 220 1 1")
        # A stale neutral heartbeat between engines, never an owned sample.
        if t == EXIT+1:
            for s in recap.SEATS:
                wire[s].append("TIMEOUT")
        seq = (t-1)//3+1+int(hub)
        stamp = (t-1)//3*3
        keys = [1 << i if 90+60*i <= stamp < 120+60*i else 0 for i in range(4)]
        if 600 <= stamp < 660:
            keys[1] = 32
        if stamp == 720:
            keys[0] = 32
        if not (t-1) % 3:
            for s in recap.SEATS:
                for n in ([seq-1, seq] if t == EXIT+1 else [seq]):
                    owned = stamp > 0 and not (t == EXIT+1 and n == seq)
                    status = "OK" if owned else "STALE"
                    now = 7231 if t == 721 else 10*t
                    logs["relay.input.log"].extend([
                        f"RECV {now} {s} {s} {n} {keys[s-1]} {stamp} {stamp if owned else 0} {status}",
                        f"COMMIT {now} {s} {s} {n} {keys[s-1]} {stamp} {s if owned else 0} {status}"])
        logs[trace.stem+".interaction.log"].append(f"LEVEL {t} {local} {name}")
        if not local % 60:
            logs[trace.stem+".life.log"].append(f"LIFE {local} 0 0 0 0 0")
        xyz, h, cap = (CURSOR, 0, 0) if hub else (GUEST, 12, 30)
        actors = "1 0 12,Gen_NIK,NIK_Gen_Raycap,78,3,3,0,1,1"
        if hub:
            actors = (f"{3 if local == 1 else 4} 0 1,rayman,YLT_RaymanModel,40,12,30,1,1,1 "
                      "12,World,LevelMapmonde,78,0,0,0,0,0 15,pastille,YAM_Pastille,78,0,0,1,1,1")
            if local >= 2:
                status = 14 if local == 2 else 46 if local < 93 else 43
                actors += f" 83,Gen_YAM,YAM_GenCompteur,{status},3,3,1,1,1"
        if t == 725:
            world[36] |= 2147483648
        if t == 726:
            world[37] |= 8
        if hub and local == 93:
            world[0], world[2] = 1, 0
        if t in (721, 722):  # confirmation reaches the native mailbox on frame 723
            seq -= 1
            keys[0] = 0
        channels = dict(CREDIT="0 0 -1")
        if t != EXIT:
            channels.update(FLAGS=" ".join(map(str, world[:7])), CELLS=" ".join(map(str, world[7:])))
        channels.update(MAXHP=f"{cap} {cap}", SCENE="0", EGATE="0", EXTRA=f"12 {xyz} {h} {cap} {xyz} {h} {cap}",
                        KEYS=" ".join(map(str, keys))+" 0 0 0 0 1 1 1 1", STATE=f"{xyz} 1 {xyz}",
                        WORLD=f"{h} {h} {actors}")
        samples = []
        for s in recap.SEATS:
            gen, sample = (s, seq) if local > 3 else (0, 0)
            samples.extend([gen, sample])
            k = keys[s-1]
            if local > 1 or s > 1:
                logs["native.input.log"].append(f"POLL {10*t+5} {s} {seq} {gen} {k} {(local-1)%3} OK 0")
            if s > 1:
                logs[trace.stem+".movement.log"].append(f"MOVE1 {local} {s} {s} {name} {k} 29439 {k} 767 0 1 {xyz}")
                if k & 15:
                    logs[trace.stem+".heading.log"].append(f"HEADING1 {t} {s} {s} Raycap {k} {s} {seq} 16385 0 1")
            wire[s].extend([f"LIFE {t} 0 0", f"ACTIVE {t} 15", f"SAMPLE {t} {sample}"])
            wire[s].extend(f"{ch} {t} {v}" for ch, v in channels.items())
        logs["native.input.log"].append(f"FRAME {10*t+6} {t}")
        logs["session.world.log"].extend([f"OWNERS {t} {IDS}", f"HEADING {t} 1", f"LIFE {t} 0 0 0 0 0",
                                          f"SAMPLES {t} "+" ".join(map(str, samples))])
        logs["session.world.log"].extend(f"{ch} {t} {v}" for ch, v in channels.items())
    for name, lines in logs.items():
        (run/name).write_text("\n".join(lines)+"\n")

    class Peer(fixture.Peer):
        async def _line(self):
            line = await super()._line()
            if line == b"TIMEOUT\n":
                raise recap.route.asyncio.TimeoutError
            return line

    for s, lines in wire.items():
        peer = Peer(s, lines)
        await recap.astro_route.stream(peer, run, True)
        if peer.sent != [recap.live.SUBSCRIBE]+[line for line in (run/f"p{s}.log").read_bytes().splitlines(True)
                                                if line.startswith(b"INPUTT ")]:
            raise AssertionError("Wrong pilot wire")


async def offline(work, run, ticks, restart):
    if not restart or ticks != 840 or "OSO_TEST_LEVEL_NEXT" in os.environ:
        raise AssertionError("Unexpected launch options")
    before, incoming, info = recap.cold.slot(run)
    origin = run.parent/recap.SOURCE
    campaign = Campaign(run/"campaign.json", ["Bast_22", "Learn_60", "Raycap", "Mapmonde"], dedicated=True)
    cp = Checkpoints(work, "Raycap", campaign_path=run/"campaign.json", campaign_id=before.campaign_id)
    slot = Progress.for_campaign(run/"campaign.json", 3)
    if cp.request_resume(slot) is not None:
        raise AssertionError("Unexpected checkpoint")
    print("Campaign recovery", recap.json.dumps(info, sort_keys=True))
    print("Online campaign Raycap visit 3 save", run/"campaign.json")
    print("Waiting for 4 active player(s) on 127.0.0.1\nREADY 51234\nStarting Raycap")
    (work/"drivers.txt").write_text(f"15 {IDS} {IDS}")

    def launch(level, base, raw, revision, count):
        env = dict(OSO_HEALTH_EPOCH="73", OSO_HEALTH_TRANSFER="1", OSO_ENTRY="220 1 1", OSO_TICK_BASE=str(base))
        cp.prepare_health_entry(env, raw)
        path = recap.route.host.engine_trace(env, work, level, None, run)
        if env["OSO_AI_WATCH"] != "12,15":
            raise AssertionError("Missing native watch")
        print("CAMPAIGN", revision, level, base+1)
        (work/"game.log").write_text(f"# level {level}\n"+"".join(
            f"{t} hash mode={6 if t == EXIT else 9} lvl={level}\n" for t in range(count+1)))
        for name, text in (("maps.txt", f"{base+1} {level}\n"), ("checkpoint.log", f"ENTRY {level} PLAYER\n"),
                           ("entry-update.log", applied(level, raw))):
            with (work/name).open("a") as out:
                out.write(text)
        return path

    src = launch("Raycap", 0, incoming, 3, EXIT)
    raw = saves.entry("Mapmonde", EXIT, 73, (848,))
    (work/"checkpoint-state.exit").write_bytes(raw)
    (work/"transition.txt").write_text("723 mapmonde\n")
    (work/"transition-entry.txt").write_text("723 220 1 1\n")
    (work/"exit-proof.txt").write_text("723 Raycap mapmonde 0\n")
    recap.route.preserve(work, run)
    for name in recap.astro_route.EXIT_FILES[:3]:
        (work/name).unlink()
    cp.change_map("Mapmonde", EXIT, fallback=slot, require_world=True, health_epoch=73)
    campaign.advance("Mapmonde", (220, 1, 1), prepare=Progress.prepare_transfer(raw))
    print("Changing level Raycap -> Mapmonde")
    dst = launch("Mapmonde", EXIT, raw, 4, ticks-EXIT)
    body = (origin/"survey.log").read_text()
    (run/"survey.log").write_text(
        "OHP1 ENTRY Raycap 0 0 0 0 12 30 110 12\n"+
        "".join(f"OHP1 UNMATCHED Raycap 0 {s} {s} {s} 0 0 0 0\n" for s in (2, 3, 4))+
        body+body.replace("ENTRY", "DEPARTURE")+
        "".join(f"OHP1 EXIT Raycap 722 {s} {s} {s} 12 30 110 12\n" for s in range(5))+
        "OHP1 ENTRY Mapmonde 0 0 0 0 12 30 110 12\n"+
        "".join(f"OHP1 HELD Mapmonde 0 {s} {s} {s} 12 30 110 12\n" for s in (2, 3, 4))+
        "SURVEY Mapmonde ENTRY\nCELL 26 32768\nCELL 34 64\n")
    traces(src, dst)
    await journals(run, src, dst, list(recap.ly.world_values(raw)))
    print("Session complete\nRecorded host world", run/"session.world.log")


class Recap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        root = Path(temp.name)
        cls.source = root/recap.SOURCE
        binary = root/"dummy.bin"
        binary.write_bytes(b"fixture")
        with patch.object(recap.live, "HOST", binary), patch.object(test_progress, "world_padding", return_value=[0]*45), \
                patch.object(saves, "world_snapshot", snapshot), patch.object(saves, "application", applied):
            report = fixture.save(cls.source)
            for mock in (patch.object(recap.cold, "MANIFEST", recap.digest(cls.source/"handoff.json")),
                         patch.object(recap.route, "audit", return_value=report)):
                mock.start()
                cls.addClassCleanup(mock.stop)
            with patch.object(recap.astro_route, "session", offline), redirect_stdout(StringIO()), \
                    patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="Mapmonde"):
                cls.folder = recap.record(cls.source)
        cls.src, cls.dst = sorted(cls.folder.glob("*.trace"))

    def reject(self, name, old, new, error):
        path = self.folder/name
        original = path.read_bytes()
        self.assertTrue(old in original, f"Missing fixture token: {old!r} in {path.name}")
        try:
            path.write_bytes(original.replace(old, new, 1))
            fixture.seal(self.folder)
            with self.assertRaisesRegex(ValueError, error):
                recap.audit(self.folder)
        finally:
            path.write_bytes(original)
            fixture.seal(self.folder)

    def test_roundtrip_is_diagnostic(self):
        with patch.object(recap.route, "capture", side_effect=AssertionError("unexpected launch")):
            report = recap.audit(self.folder)
        self.assertTrue(report["passed"] and report["diagnostic"])
        self.assertFalse(report["campaign_credit"] or report["earned"])
        self.assertEqual(report["save"]["revision"], 4)
        self.assertEqual(report["save"]["awards"], [848, 1095])
        self.assertEqual(report["live_only"], {"960": 725, "964": 726})
        self.assertEqual(report["hub_counter"], dict(actor=83, tick=816, local=93, world6=[0, 1], world45=[255, 0]))
        raw = (self.folder/"final/checkpoint-state.entry").read_bytes()
        self.assertEqual(recap.ly.world_values(raw)[:7], (0, 0, 255, 1, 0, 1, 0))
        self.assertEqual(report["peers"][1]["action"], [723, 723])
        self.assertEqual(report["peers"][2]["action"], [601, 660])
        self.assertEqual(recap.inventory(self.source), recap.route.read(self.source/"handoff.json"))

    def test_source_checked_before_staging_and_on_replay(self):
        with patch.object(recap.route, "audit", side_effect=ValueError("broken chain")), \
                patch.object(tempfile, "mkdtemp") as create, patch.object(recap.route, "capture") as launch:
            for func, path in ((recap.record, self.source), (recap.audit, self.folder)):
                with self.assertRaisesRegex(ValueError, "broken chain"):
                    func(path)
            create.assert_not_called()
            launch.assert_not_called()
        self.reject("route.json", b"11370", b"11371", "linkage")
        self.reject("initial/campaign.json", b"Raycap", b"Bonux", "pre-launch")
        self.reject("launch.log", b"73", b"72", "listener")
        self.reject("entries.log", b"723:", b"722:", "identity")
        self.reject("host.log", b"CAMPAIGN 4 Mapmonde 724", b"CAMPAIGN 4 Mapmonde 1", "supervisor")

    def test_inputs_and_peers(self):
        self.reject("p1.log", b"INPUTT 241 32 720", b"INPUTT 241 0 720", "timed command")
        self.reject("relay.input.log", b"RECV 7231 1 1", b"RECV 7231 1 4", "relay owner")
        self.reject("native.input.log", b"POLL 7235 1 241 1 32", b"POLL 7235 1 241 1 0", "poll disagrees")
        self.reject("p2.log", b"ACTIVE 606 15", b"ACTIVE 606 13", "divergent")
        self.reject("p3.log", b"LEVEL 724 Mapmonde", b"LEVEL 725 Mapmonde", "LEVEL")
        self.reject("p4.log", b"SAMPLE 730 245", b"SAMPLE 730 244", "SAMPLE")
        self.reject(self.src.with_suffix(".heading.log"), b"HEADING1 211 3 3", b"HEADING1 211 3 2", "heading")
        self.reject(self.src.with_suffix(".movement.log"), b"MOVE1 607 2 2", b"MOVE1 607 2 1", "movement")
        self.reject(self.dst.with_suffix(".movement.log"), b"MOVE1 3 4 4", b"MOVE1 3 4 3", "movement")
        self.reject("shot.log", b"0 2 2 1 projectiles", b"0 1 1 1 projectiles", "guest action")

    def test_real_tally_and_branch_required(self):
        ai = self.src.with_suffix(".trace.ai")
        self.reject(ai, b"184 12 4 eProc_IntToText", b"184 12 3 eProc_IntToText", "r4")
        self.reject(ai, b"607 12 8 eCond_PressedBut 0", b"607 12 8 eCond_PressedBut 1", "premature")
        self.reject(ai, b"723 12 8 eCond_PressedBut 1", b"723 12 8 eCond_PressedBut 0", "confirmation")
        self.reject(ai, b"eProc_SetUsedExitIdentifier", b"eProc_GetTime", "r8")
        self.reject(ai, b"eProc_ChangeMap", b"eProc_LaunchAGO", "branch")
        self.reject(self.src, b"EXIT mapmonde", b"EXIT bonux", "EXIT")
        self.reject("game.log", b"mode=6", b"mode=9", "engine mode")
        self.reject("exit-proof.txt", b"mapmonde 0", b"mapmonde 1", "Exit differs")
        self.reject("transition-entry.txt", b"220 1 1", b"220 1 0", "Exit differs")

    def test_entry_and_live_unlocks_are_distinct(self):
        reserve = Progress.for_campaign(self.folder/"campaign.json", 4).entry_reserve
        self.reject(reserve, b"OSP3", b"OSP2", "unpaired")
        self.reject("campaign.json.recovery", b"Mapmonde", b"Raycap", "recovery")
        self.reject("final/checkpoint-state.entry", b"OSP3", b"OSP2", "native transfer")
        self.reject("final/entry-update.log", b"ENTRY Mapmonde", b"ENTRY Raycap", "application")
        self.reject("survey.log", b"HELD Mapmonde 0 3", b"ENTRY Mapmonde 0 3", "survey")
        self.reject("survey.log", b"EXIT Raycap 722 4", b"EXIT Raycap 723 4", "survey")
        self.reject("session.world.log", b" 32768 0 ", b" 0 0 ", "progression")
        self.reject("session.world.log", b" 2147483648 8 ", b" 2147483648 9 ", "progression")
        self.reject("session.world.log", b"YLT_RaymanModel,40,12", b"YLT_RaymanModel,40,10", "hub hero")
        self.reject(self.dst.with_suffix(".trace.ai"), b"3 15 1 eProc_SetBooleanInArray",
                    b"3 15 1 eFunc_GetBooleanInArray", "r1")
        self.reject(self.dst, b"4 Mapmonde 15", b"4 Mapmonde 14", "marker")

    def test_counter_needs_the_native_branch_and_actor(self):
        self.reject(self.dst, b"93 Mapmonde 83 3 32 0 1 3", b"92 Mapmonde 83 3 32 0 1 3", "counter")
        self.reject(self.dst, b"83 3 32 0 3 4", b"83 3 32 0 3 2", "counter")
        self.reject(self.dst, b"83 3 32 0 3 4", b"84 3 32 0 3 4", "counter")
        self.reject(self.dst, b"EDGE 93 Mapmonde 83 3 32 0 3 4",
                    b"EDGE 93 Mapmonde 84 28 33 0 1 2\nEDGE 93 Mapmonde 83 3 32 0 3 4", "counter")
        self.reject(self.dst.with_suffix(".interaction.log"), b"LEVEL 816 93", b"LEVEL 816 94", "clock")
        self.reject("session.world.log", b"YAM_GenCompteur,43", b"YAM_GenCompteur,46", "counter actor")
        self.reject("session.world.log", b"YAM_GenCompteur,46", b"YAM_GenCompteur,43", "counter actor")
        world = self.folder/"session.world.log"
        last = next(r for r in world.read_bytes().splitlines() if r.startswith(b"WORLD 840 "))
        self.reject(world, last, last.replace(b"GenCompteur,43", b"GenCompteur,46"), "counter actor")

    def test_counter_is_atomic_and_peer_visible(self):
        for old, new in ((b"815 0 0 255 1", b"815 1 0 0 1"),   # early
                         (b"816 1 0 0 1", b"816 0 0 255 1"),   # late
                         (b"816 1 0 0 1", b"816 1 0 255 1"),   # partial
                         (b"816 1 0 0 1", b"816 2 0 0 1"),     # wrong total
                         (b"816 1 0 0 1", b"816 1 0 0 0"),     # lost cage
                         (b"840 1 0 0 1", b"840 0 0 255 1")):  # reverted
            with self.subTest(change=new):
                self.reject("session.world.log", b"FLAGS "+old, b"FLAGS "+new, "progression")
        self.reject("p4.log", b"FLAGS 816 1 0 0 1", b"FLAGS 816 0 0 255 1", "divergent FLAGS")

    def test_inventory(self):
        for name in ("restore.txt", "final/transition.txt", "failure.txt", "campaign.json.extra"):
            path = self.folder/name
            try:
                path.touch()
                with self.assertRaisesRegex(ValueError, "inventory"):
                    recap.audit(self.folder)
                fixture.seal(self.folder)
                with self.assertRaisesRegex(ValueError, "receipts"):
                    recap.audit(self.folder)
            finally:
                path.unlink()
                fixture.seal(self.folder)


if __name__ == "__main__":
    unittest.main()
