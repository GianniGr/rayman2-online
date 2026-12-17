"""Disposable continuation journals and optional read-only upstream replay. No engine."""
from dataclasses import replace
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.checkpoints import Checkpoints
from net.progress import Progress
from net.test_health_transfer import seal
from net.test_progress import world_padding, world_snapshot
from qa import teensie_from_ly as route, test_teensie_live as fixture
from qa.test_bonus_finish import application


def block(epoch):
    head = struct.pack("<4sHHQ4B", b"OHP1", 0xf0f, 0, epoch, 12, 30, 110, 12)
    return head+b"".join(struct.pack("<I4B", i, 12, 30, 110, 12) for i in range(1, 5))+bytes(4)


def entry(level, tick, epoch, keys):
    raw = world_snapshot(level, tick, player=True, earned=True, cage_count=len(keys), keys=keys)
    return seal(b"OSP3"+raw[4:-4]+block(epoch))


def make_origin(play):
    play.mkdir()
    game = Campaign(play/"campaign.json", ["Bast_22", "Learn_60"], "Bast_22", dedicated=True)
    raw = entry("Learn_60", 12523, 71, ())
    game.advance("Learn_60", (152, 1, 0), prepare=Progress.prepare_transfer(raw))
    _, hp = route.health_handoff.decode(raw, "Learn_60", 12523)
    return route.Origin(play, route.ly.companions(play), raw, hp,
                        dict(host="c"*64, exit=12523, epoch=71, source="fixture"))


def capture(root, source):
    """Reuse the actual base pilot fixture, substituting only the cold persistence context."""
    end, cp, epoch = fixture.END, fixture.CP, fixture.EPOCH
    labels = "1 2 3 4"
    incoming = application("Learn_60", source.entry)
    raw = entry("Raycap", end, epoch, (848,))

    def persist(run, logs):
        route.stage(source, run)
        game = Campaign(run/"campaign.json", ["Bast_22", "Learn_60", "Raycap"], dedicated=True)
        old = world_snapshot("Learn_60", cp, earned=True, cage_count=1, keys=(848,))
        scalars = b"".join(struct.pack("<HBBQ", 0x1084, 1, 0, n) for n in (110, 30, 12))
        state = seal(b"OSC8"+old[4:56]+struct.pack("<I", 3)+scalars+old[60:-4]+bytes(4)+block(epoch))
        placement = f"CP2 Learn_60 {cp}"+" 1 2 3"*4
        (run/"checkpoint.txt").write_bytes((placement+"\n").encode())
        (run/"checkpoint-state.bin").write_bytes(state)
        (run/"checkpoint-state.entry").write_bytes(source.entry)
        (run/"entry-update.log").write_text(incoming)
        if Progress.for_campaign(run/"campaign.json", 2).save(run, "Learn_60") != cp:
            raise ValueError("Invalid fixture OSC8")
        game.advance("Raycap", (220, 1, 7), prepare=Progress.prepare_transfer(raw))
        (run/"checkpoint-state.exit").write_bytes(raw)
        final = run/"final"
        final.mkdir()
        (final/"checkpoint-state.entry").write_bytes(raw)
        (final/"entry-update.log").write_text(incoming+application("Raycap", raw).replace(
            "FLAGS 2 0 0 0 0", "FLAGS 2 0 0 0 1"))
        logs["checkpoint.log"] = ["ENTRY Learn_60 PLAYER", f"CAPTURE {placement} CAGE"]
        logs["final/checkpoint.log"] = logs["checkpoint.log"]+["ENTRY Raycap PLAYER"]
        logs["checkpoint-state.log"] = [f"CAPTURE Learn_60 {cp} 0 0 0 -1",
                                        f"SAVED Learn_60 {cp} OSC8 3 0 0 52 {state[-4:][::-1].hex()}"]
        logs["final/checkpoint-state.log"] = logs["checkpoint-state.log"][:]
        logs["transition.txt"] = [f"{end} raycap"]
        logs["exit-proof.txt"] = [f"{end} Learn_60 raycap 0"]
        logs["transition-entry.txt"] = [f"{end} 220 1 7"]
        logs["host.log"] = ["CAMPAIGN 2 Learn_60 1", "Changing level Learn_60 -> Raycap",
                            f"CAMPAIGN 3 Raycap {end+1}"]
        logs["entries.log"] = [f"Learn_60 0 152 1 0 12523:{source.entry[-4:][::-1].hex()}",
                               f"Raycap {end} 220 1 7 {end}:{raw[-4:][::-1].hex()}"]
        logs["launch.log"] = [f"{level} {epoch} 1 15 {labels} {labels}" for level in ("Learn_60", "Raycap")]
        logs["survey.log"] = ["OHP1 ENTRY Learn_60 0 0 0 0 12 30 110 12",
                              *(f"OHP1 UNMATCHED Learn_60 0 {s} {s} {s} 0 0 0 0" for s in (2, 3, 4))]
        for t in (cp, end, 0):
            phase = "EXIT Learn_60" if t else "ENTRY Raycap"
            for s in range(5):
                if t or s != 1:
                    logs["survey.log"].append(f"OHP1 {phase} {t} {s} {s} {s} 12 30 110 12")

    def cells():
        words = world_padding()
        words[34] |= 64
        return words

    root.mkdir()
    with patch.multiple(fixture, persistence=persist, world_padding=cells, IDS=labels, LEASE=0):
        fixture.capture(root, revision=3)
    (root/route.live.MARKER).unlink()
    (root/route.DIAGNOSTIC).write_text(route.MARKER)
    (root/"route.json").write_text(json.dumps(route.plan_for(source, fixture.TICKS, 3, "d"*64)))
    names = "".join(f"NAME {s} Player {s}\n" for s in range(1, 5))
    for seat in range(1, 5):
        path = root/f"p{seat}.log"
        text = path.read_text().replace("LEVEL 1 Learn_60\n", names+"LEVEL 1 Learn_60 152 1 0\n")
        # The base fixture's generations are hard-coded to seat+10.
        path.write_text(text)
    for name in ("native.input.log", "relay.input.log", "host.world.log", "a.heading.log"):
        path = root/name
        lines = []
        for line in path.read_text().splitlines():
            r = line.split()
            fields = {"POLL": [4], "RECV": [3], "COMMIT": [3, 7], "SAMPLES": range(2, 10, 2),
                      "HEADING1": [6]}.get(r[0], ())
            for i in fields:
                if int(r[i]):
                    r[i] = str(int(r[i])-10)
            lines.append(" ".join(r))
        path.write_text("\n".join(lines)+"\n")
    (root/"handoff.json").write_text(json.dumps(route.inventory(root)))


class Continuation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)/"run"
        cls.source = make_origin(Path(tmp.name)/"play")
        capture(cls.root, cls.source)

    def verify(self):
        report = {}
        route.verify(self.root, self.source, report)
        return report

    def reject(self, name, old, new, reason):
        path = self.root/name
        data = path.read_bytes()
        text = path.read_text()
        self.assertIn(old, text)
        try:
            path.write_text(text.replace(old, new, 1))
            with self.assertRaisesRegex(ValueError, reason):
                self.verify()
        finally:
            path.write_bytes(data)

    def test_complete_replay_and_inventory(self):
        with patch.object(route, "origin", return_value=self.source), \
                patch.object(route, "capture", side_effect=AssertionError("unexpected record")):
            result = route.audit(self.root)
            self.assertTrue(result["passed"] and result["diagnostic"])
            self.assertFalse(result["earned"])
            self.assertFalse(result["same_build"])
            self.assertEqual((result["lineage"]["host"], result["host"]), ("c"*64, "d"*64))
            self.assertEqual(result["rescue"]["grant"], fixture.GRANT)
            self.assertEqual(result["save"]["awards"], [848, 1095])
            self.assertEqual(result["save"]["revision"], 3)
            self.assertEqual(result["arrival"], fixture.END+1)
            self.assertEqual(result["peers"][4]["through"], fixture.TICKS)
            path = self.root/"extra"
            path.touch()
            try:
                with self.assertRaisesRegex(ValueError, "inventory"):
                    route.audit(self.root)
            finally:
                path.unlink()
        self.assertFalse(route.live.inspect(self.root)["passed"])

    def test_lineage_and_listener(self):
        self.reject("route.json", "diagnostic-ly-entry", "direct", "plan")
        self.reject("entries.log", "12523:", "12524:", "OSP3")
        self.reject("host.log", "CAMPAIGN 2", "CAMPAIGN 1", "supervisor")
        self.reject("launch.log", str(fixture.EPOCH), "71", "listener")
        self.reject("survey.log", "UNMATCHED Learn_60 0 3", "ENTRY Learn_60 0 3", "inherited")
        self.reject("survey.log", "ENTRY Learn_60 0 0 0 0 12", "ENTRY Learn_60 0 0 0 0 11", "fixed health")
        self.reject("survey.log", "EXIT Learn_60 603 2 2 2", "EXIT Learn_60 603 2 2 4", "health exit")
        self.reject("survey.log", "ENTRY Raycap 0 4 4 4 12", "ENTRY Raycap 0 4 4 4 10", "Raycap early")
        self.reject("p4.log", "Player 3", "Player 4", "labels")
        self.reject("p3.log", "152 1 0", "152 1 1", "LEVEL")

    def test_promoted_health_requires_unchanged_final_pair(self):
        frames = route.live.host_frames(self.root)
        end = fixture.END
        data = [r for r in route.rows(self.root/"survey.log") if r[0] == "OHP1"][4:]
        block = route.health_handoff.health((self.root/"checkpoint-state.exit").read_bytes()[-60:-4])
        def check():
            route.health(data, frames, [fixture.CP], {end: block}, end, block.epoch, {})
        for r in data:
            if r[3] == str(end):
                r[3] = str(end-1)
        with self.assertRaisesRegex(ValueError, "health exit"):
            check()
        for k in ("FLAGS", "CELLS"):
            frames[end].pop(k)
        check()
        for name, value in (("OWNERS", ["1","2","3","5"]), ("LIFE", ["0","0","0","1","0"])):
            with patch.dict(frames[end], {name: value}), self.assertRaisesRegex(ValueError, "promoted EXIT"):
                check()
        data[-5][3] = str(end-2)
        with self.assertRaisesRegex(ValueError, "health exit"):
            check()

    def test_partial_route_keeps_peer_proof_without_awarding_exit(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)/"miss"
            capture(root, self.source)
            for name in ("b.trace", "transition.txt"):
                (root/name).unlink()
            ticks = 450
            (root/"route.json").write_text(json.dumps(route.plan_for(self.source, ticks, 3, "d"*64)))
            for name in ("host.world.log", "native.input.log", "relay.input.log", "a.trace", "a.trace.ai",
                         "a.interaction.log", "p1.log", "p2.log", "p3.log", "p4.log"):
                path = root/name
                keep = []
                for r in route.rows(path):
                    if r[0] == "INPUTT":
                        if int(r[3]) == ticks:
                            break
                    else:
                        clock = int(r[2] if r[0].startswith("CAGE_") else r[1])
                        if clock > ticks or name == "relay.input.log" and clock == ticks:
                            break
                    keep.append(" ".join(r))
                path.write_text("\n".join(keep)+"\n")
            (root/"handoff.json").write_text(json.dumps(route.inventory(root)))
            with patch.object(route, "origin", return_value=self.source):
                result = route.inspect(root)
            self.assertFalse(result["passed"] or result["earned"])
            self.assertTrue(result["grapple_1095"])
            self.assertEqual(result["peers"][4]["through"], ticks)
            self.assertIn("receipt", result["errors"][0])

    def test_world_and_persistence(self):
        self.reject("checkpoint.log", "ENTRY Learn_60", "RESTORE Learn_60", "application")
        self.reject("final/checkpoint-state.log", "SAVED Learn_60", "APPLIED Learn_60", "OSC8")
        self.reject("entry-update.log", "APPLIED 1", "APPLIED 0", "application")
        self.reject("final/entry-update.log", "ENTRY Raycap", "ENTRY Mapmonde", "application")
        self.reject("a.interaction.log", "848 0 32768", "848 0 16384", "World award")
        self.reject("a.life.log", "603 CAGE", "603 TEST", "legitimate")
        self.reject("a.trace.ai", "TEENSIE_OWNER 2", "TEENSIE_OWNER 1", "receipt")
        self.reject("transition-entry.txt", "220 1 7", "220 0 7", "220")
        for t, name in ((25, "host.world.log"), (950, "host.world.log"), (251, "p2.log")):
            row = next(r for r in route.rows(self.root/name) if r[:2] == ["CELLS", str(t)])
            old = " ".join(row)
            row[36] = "0"
            self.reject(name, old, " ".join(row), "grapple|divergent")
        for suffix in ("*.earned", "initial/*.entry.reserve", "final/checkpoint-state.entry",
                       "checkpoint-state.entry", "campaign.json.recovery"):
            path, = self.root.glob(suffix)
            data = path.read_bytes()
            try:
                path.write_bytes(data[:-1])
                with self.assertRaises(ValueError):
                    self.verify()
            finally:
                path.write_bytes(data)


class Source(unittest.TestCase):
    def test_reject_substitute_before_launch(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(route, "capture") as launch:
            fake = Path(tmp)/route.SOURCE
            fake.mkdir()
            (fake/"handoff.json").write_text("{}")
            with self.assertRaisesRegex(ValueError, "original"):
                route.record(fake, 9000)
            launch.assert_not_called()
            self.assertEqual(list(Path(tmp).iterdir()), [fake])

    def test_cold_staging_and_listener_options_without_engine(self):
        seen = []

        async def offline(work, run, ticks, restart):
            self.assertTrue(restart)
            self.assertEqual(ticks, 12000)
            self.assertNotIn("OSO_TEST_LEVEL_NEXT", os.environ)
            self.assertEqual(os.environ["OSO_INPUT_AUDIT"], str(run))
            slot = Progress.for_campaign(run/"campaign.json", 2)
            cp = Checkpoints(work, "Learn_60", campaign_path=run/"campaign.json",
                             campaign_id=route.committed(run).campaign_id)
            self.assertIsNone(cp.request_resume(slot))
            self.assertFalse((work/"restore.txt").exists())
            self.assertEqual((work/"checkpoint-state.entry").read_bytes(), source.entry)
            env = dict(OSO_HEALTH_TRANSFER="1", OSO_HEALTH_EPOCH="88", OSO_ENTRY="152 1 0")
            cp.prepare_health_entry(env, slot.entry_data("Learn_60"))
            (work/"drivers.txt").write_text("15 1 2 3 4 1 2 3 4")
            route.host.engine_trace(env, work, "Learn_60", None, run)
            self.assertEqual(env["OSO_HEALTH_EPOCH"], "88")
            self.assertEqual(env["OSO_AI_WATCH"], plan["watch"])
            self.assertEqual(env["OSO_ENTRY_TRACE"], "1")
            self.assertEqual(env["OSO_PROFILE"], str(work/"profile"))
            seen.append(env["OSO_HEALTH_ENTRY"])

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = make_origin(root/"play")
            plan = route.plan_for(source, 12000, route.live.REVISION, "d"*64)
            run = root/"run"
            run.mkdir()
            route.stage(source, run)
            with patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="Raycap"), \
                    patch.object(route.astro_route, "session", offline):
                route.capture(run, plan)
            self.assertEqual(seen, ["12523:"+source.entry[-4:][::-1].hex()])
            self.assertEqual(source.files, route.ly.companions(source.play))
            self.assertEqual(source.files, route.ly.companions(run/"initial"))
            other = replace(source, files={})
            run2 = root/"changed"
            run2.mkdir()
            with self.assertRaisesRegex(ValueError, "staging"):
                route.stage(other, run2)

    def test_real_ly_chain_when_present(self):
        folder = route.live.ROOT/"buildlogs/evidence"/route.SOURCE
        if not folder.is_dir():
            self.skipTest("Original Ly recording unavailable")
        source = route.origin(folder)
        self.assertEqual(source.lineage["grant"], 9933)
        self.assertEqual(source.lineage["exit"], 12523)
        with tempfile.TemporaryDirectory() as tmp:
            route.stage(source, Path(tmp))
            self.assertEqual(source.files, route.ly.companions(Path(tmp)))
            self.assertEqual(source.files, route.ly.companions(source.play))


if __name__ == "__main__":
    unittest.main()
