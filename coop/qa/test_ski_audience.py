"""Offline only: python -B -m unittest qa.test_ski_audience"""
import asyncio
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from qa import ski_audience as audience, test_ski_rescue as story
from qa.test_ski_rescue import write


def journals(folder):
    """Keep the original two projectile tracks, but extend subtitle 174."""
    frames = story.journals(folder)
    story.sockets(folder, frames)
    trace = folder/"one.trace"
    events = []
    for line in trace.read_text().splitlines():
        row = line.split()
        t = int(row[1])
        if row[0] == "EDGE" and row[3] == "58" and t > 285:
            row[1] = str(342 if t == 291 else 343+(t-297)//12*4+(3 if row[-1] == "2" else 0))
        events.append(" ".join(row))
    write(trace, events)
    ai = folder/"one.trace.ai"
    ops = [r for r in ai.read_text().splitlines() if not 285 <= int(r.split()[1]) < 365]
    for t in range(286, 340):
        ops += [f"Ski_10 {t} 55 3 eCond_IsValidObject 1", f"Ski_10 {t} 55 3 eCond_IsCustomBitSet 0"]*2
        ops.append(f"Ski_10 {t} 58 1 eCond_PressedBut 0")
    for t in range(340, 357, 4):
        ops += [f"Ski_10 {t} 58 1 eCond_PressedBut 1",
                f"Ski_10 {t+1} 58 2 eProc_ChangeOneCustomBit -1",
                f"Ski_10 {t+2} 55 3 eCond_IsValidObject 1",
                f"Ski_10 {t+2} 55 3 eCond_IsCustomBitSet 1",
                f"Ski_10 {t+2} 55 3 eProc_ChangeOneCustomBit -1",
                f"Ski_10 {t+2} 55 3 eCond_IsValidObject 1",
                f"Ski_10 {t+2} 55 3 eCond_IsCustomBitSet 0"]
    write(ai, sorted(ops, key=lambda s: int(s.split()[1])))
    movement = folder/"one.movement.log"
    write(movement, [r for r in movement.read_text().splitlines()
                     if not (279 <= int(r.split()[1]) < 316 and r.split()[2] == "4")])


def sockets(folder):
    """One real-clock-shaped gap. P4 keeps owner 4 and actor lease 14; socket 5 starts at seq 1."""
    sources = (321, 322, 323, 338)
    status = {279: "7 0", 321: "15 1", 322: "15 3", 323: "15 7", 338: "15 15"}
    for i in range(5):
        path = folder/(f"p{i}.log" if i else "session.world.log")
        lines, fresh = [], ["ID 4", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15", "GENERATIONS 1 2 3 5",
                            "HEADING 1", "LEVEL 1 Ski_10"]
        for line in path.read_text().splitlines():
            row = line.split()
            kind = row[0]
            t = int(row[3] if kind == "INPUTT" else row[1])
            away = 279 <= t < 316
            if away and i == 4:
                continue
            out = fresh if i == 4 and t >= 316 else lines
            if away and kind in ("ACTIVE", "OWNERS", "EXTRA"):
                line = dict(ACTIVE=f"ACTIVE {t} 7", OWNERS=f"OWNERS {t} 1 2 3 0",
                            EXTRA=f"EXTRA {t} 4 0 0 0 12 30 0 0 0 0 0")[kind]
            if kind == "DRIVERS" and t >= 279:
                line = f"DRIVERS {t} 7 1 2 3 4 1 2 3 0" if away else f"DRIVERS {t} 15 1 2 3 4 1 2 3 5"
            if kind == "INPUTT" and i == 4 and t >= 316:
                line = f"INPUTT {int(row[1])-105} 0 {t}"
            if kind == "SAMPLES" and t > 366:
                line = " ".join([*row[:-2], "5", str(int(row[-1])-105)])
            if kind == "SAMPLE" and i == 4 and t > 366:
                line = f"SAMPLE {t} {int(row[-1])-105}"
            if kind == "LEASE":
                continue
            if kind == "INPUTT" and t:
                # The recorder sends its heartbeat while processing WORLD,
                # before reading the next relay status.
                index = len(out)
                while out[index-1].split()[0] in ("VOTE", "SKIP", "ROSTER", "GENERATIONS"):
                    index -= 1
                out.insert(index, line)
            else:
                out.append(line)
            if kind == "DRIVERS" and t == 315:
                out.append("RESUME_AT 315")
            if i and kind == ("DRIVERS" if i == 2 else "WORLD"):
                if t == 278:
                    out.extend(["CLOSE 278"] if i == 4 else ["GENERATIONS 1 2 3 0", "ROSTER 7"])
                if t == 315:
                    out.extend(["GENERATIONS 1 2 3 5", "ROSTER 15", "VOTE 315 17 15 0"])
                if t == 316 and i == 4:
                    out.append("VOTE 316 17 15 0")
                if t == sources[i-1]:
                    out.append(f"SKIP {t} 17")
                if t in status:
                    out.append(f"VOTE {t} 17 {status[t]}")
        write(path, lines)
        if i == 4:
            write(folder/"p4-return.log", fresh)
    relay = folder/"relay.input.log"
    events = ["COMMIT 27890 4 4 0 0 278 0 CLOSED", "RECV 31520 4 5 1 0 315 0 STALE",
              "COMMIT 31521 4 5 1 0 315 0 STALE"]
    for line in relay.read_text().splitlines():
        row = line.split()
        if row[2] == "4" and int(row[6]) >= 279:
            if int(row[6]) <= 315:
                continue
            row[3], row[4] = "5", str(int(row[4])-105)
            if row[0] == "COMMIT":
                row[7] = "5"
        events.append(" ".join(row))
    write(relay, sorted(events, key=lambda s: int(s.split()[1])))
    native = folder/"native.input.log"
    events = []
    for line in native.read_text().splitlines():
        row = line.split()
        if row[0] == "POLL" and row[2] == "4" and int(row[1]) > 36600:
            row[3], row[4] = str(int(row[3])-105), "5"
        events.append(" ".join(row))
    write(native, events)
    accepted = folder/"accepted.log"
    write(accepted, accepted.read_text().splitlines()+[
        f"ACCEPT {t} {t} 17 {i} {5 if i == 4 else i} {i}" for i, t in enumerate(sources, 1)])
    write(folder/"skip-applied.txt", ["273 17 Ski_10 15", "339 17 Ski_10 15"])
    reset = "0 0 - 0 0 0 0 0"
    markers = ["skip.txt "+reset]
    for t, gen in ((269, 4), (338, 5)):
        decision = f"{t} 17 Ski_10 15 1 2 3 4"
        markers += [f"ski-vote.txt {decision} 1 2 3 {gen}", "skip.txt "+decision]
        if gen == 4:
            markers.append("drivers.txt 7 1 2 3 4 1 2 3 0")
        markers += ["ski-vote.txt "+reset, "skip.txt "+reset]
        if gen == 4:
            markers.append("drivers.txt 15 1 2 3 4 1 2 3 5")
    write(folder/"markers.log", markers+["skip.txt "+reset, "drivers.txt 0 0 0 0 0 0 0 0 0"])


class Audience(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        journals(self.path)
        sockets(self.path)
        audience.Campaign(self.path/"campaign.json", ["Ski_10"], "Ski_10", dedicated=True)
        write(self.path/audience.DIAGNOSTIC, [audience.SCOPE])
        self.seal()

    def seal(self):
        plan = dict(mode=audience.MODE, level="Ski_10", entry_revision=7, ticks=405, players=4,
                    watch=audience.rescue.WATCH, host="a"*64, rules=audience.digest(audience.RULES),
                    sna=audience.PROFILE.digest, files=audience.inventory(self.path))
        (self.path/"handoff.json").write_text(json.dumps(plan))

    def reject(self, name, old, new, error):
        with self.subTest(file=name, before=old):
            path = self.path/name
            original = path.read_text()
            self.assertIn(old, original)
            try:
                path.write_text(original.replace(old, new, 1))
                self.seal()
                result = audience.inspect(self.path)
                self.assertFalse(result["passed"])
                self.assertRegex(result["error"], error)
            finally:
                path.write_text(original)

    def test_reserved_guest_and_second_approval_through_gate(self):
        result = audience.audit(self.path)
        self.assertEqual((result["absent"], result["restored"]), (279, 316))
        self.assertEqual([v["unanimous"] for v in result["votes"]], [269, 338])
        self.assertEqual([r["answer"] for r in result["replies"]], [274, 340, 344, 348, 352, 356])
        self.assertEqual((result["scene"], result["start"]), ((187, 366, 17), 405))
        self.assertFalse(audience.rescue.inspect(self.path)["passed"])
        write(self.path/"untracked", ["tamper"])
        self.assertFalse(audience.inspect(self.path)["passed"])

    def test_stale_vote_proof_or_native_progress(self):
        for case in (
                ("p3.log", "VOTE 279 17 7 0", "VOTE 279 17 7 7", "socket votes"),
                ("p1.log", "VOTE 315 17 15 0", "VOTE 315 17 15 7", "fresh audience"),
                ("p2.log", "SKIP 322 17\n", "", "socket votes"),
                ("p4-return.log", "VOTE 316 17 15 0\n", "", "resumed P4 zero"),
                ("p4-return.log", "SKIP 338 17", "SKIP 267 17", "Unpaired"),
                ("accepted.log", "338 338 17 4 5 4", "338 338 17 4 4 4", "P4 approval"),
                ("accepted.log", "321 321 17 1 1 1", "321 188 17 1 1 1", "P1 approval"),
                ("markers.log", "338 17 Ski_10 15 1 2 3 4 1 2 3 5",
                 "338 17 Ski_10 15 1 2 3 4 1 2 3 4", "publication"),
                ("markers.log", "ski-vote.txt 0 0 - 0 0 0 0 0\n", "", "publication"),
                ("skip-applied.txt", "339 17", "319 17", "native reapproval"),
                ("one.trace.ai", "300 58 1 eCond_PressedBut 0", "300 58 1 eCond_PressedBut 1", "answers"),
                ("one.trace.ai", "335 55 3 eCond_IsCustomBitSet 0", "335 55 3 eCond_IsCustomBitSet 1",
                 "minority hold"),
                ("one.trace.ai", "317 58 1 eCond_PressedBut 0", "317 58 1 eCond_Equal 0", "minority hold"),
                ("one.trace.ai", "310 58 1 eCond_PressedBut 0", "310 58 1 eCond_Equal 0", "interrupted"),
                ("one.trace", "END_SCENE 55 17", "END_SCENE 55 18", "Unpaired")):
            self.reject(*case)

    def test_only_committed_markers_count(self):
        async def replay():
            path = self.path/"ski-vote.txt"
            proof = "338 17 Ski_10 15 1 2 3 4 1 2 3 5"
            with (self.path/"publications.log").open("x") as log, audience.observe_markers(log):
                publish = audience.server.publish
                await publish(self.path/"drivers.txt", "15 1 2 3 4 1 2 3 4", None)
                self.assertFalse(await publish(path, "old", None, guard=lambda: False))
                self.assertTrue(await publish(path, proof, None))
                self.assertEqual(path.read_text().strip(), proof)
                await publish(self.path/"drivers.txt", "7 1 2 3 4 1 2 3 0", None)
                await publish(path, audience.server.NO_SKIP, None)
            self.assertEqual((self.path/"publications.log").read_text().splitlines(), [
                "ski-vote.txt "+proof, "drivers.txt 7 1 2 3 4 1 2 3 0", "ski-vote.txt 0 0 - 0 0 0 0 0"])

        asyncio.run(replay())

    def test_no_replacement_or_disguised_disconnect(self):
        for case in (
                ("p2.log", "DRIVERS 316 15 1 2 3 4", "DRIVERS 316 15 1 2 3 5", "reservation"),
                ("p1.log", "GENERATIONS 1 2 3 5", "GENERATIONS 1 2 3 4", "socket epochs"),
                ("p4-return.log", "SAMPLE 368 18", "SAMPLE 368 123", "Divergent"),
                ("p4-return.log", "SCENE 321 17", "SCENE 321 0", "Divergent"),
                ("p4.log", "CLOSE 278", "CLOSE 278\nSKIP 278 17", "reserved close"),
                ("one.movement.log", "MOVE1 319 4 14", "MOVE1 319 4 15", "native lease"),
                ("session.world.log", "OWNERS 300 1 2 3 0", "OWNERS 300 1 2 3 4", "reservation"),
                ("session.world.log", "KEYS 300 0 ", "KEYS 300 32 ", "vacant party"),
                ("relay.input.log", "278 0 CLOSED", "278 0 EXPIRED", "relay release"),
                ("relay.input.log", "31520 4 5 1", "31520 4 4 1", "Foreign socket"),
                ("native.input.log", "FRAME 32000 320", "POLL 31999 4 2 5 0 1 OK 0\nFRAME 32000 320",
                 "Unexpected native poll"),
                ("native.input.log", "36694 4 18 5", "36694 4 18 4", "disagrees")):
            self.reject(*case)

    def test_live_disconnect_resume_and_revote_from_replayed_worlds(self):
        async def replay():
            live = audience.Audience(self.path)

            def peer(name, slot, token):
                path = self.path/name
                data = path.read_bytes().splitlines()
                path.unlink()
                inbound = [r+b"\n" for r in data if not r.startswith(
                    (b"ID ", b"INPUTT ", b"SKIP ", b"CLOSE ", b"DRIVERS ", b"RESUME_AT "))]
                writer = Mock(drain=AsyncMock(), wait_closed=AsyncMock())
                writer.get_extra_info.return_value = ("127.0.0.1", 9999)
                client = audience.Client(Mock(readline=AsyncMock(side_effect=inbound+[b""])), writer, slot)
                client.token = token
                return client

            old = peer("p4.log", 4, b"a"*64)
            new = peer("p4-return.log", 4, b"b"*64)
            observer = peer("p2.log", 2, b"c"*64)
            host = peer("p1.log", 1, b"d"*64)
            write(self.path/"drivers.txt", ["7 1 2 3 4 1 2 3 0"])
            with patch.object(audience.Client, "connect", AsyncMock(return_value=new)) as connect:
                await asyncio.gather(*(live.play(p, self.path, 405, audience.PROFILE, "neutral")
                                       for p in (observer, old, host)))
                connect.assert_awaited_once_with("127.0.0.1:9999", resume=b"a"*64)
            self.assertEqual(live.request, 315)
            for p, expected in ((old, [267]), (new, [338]), (observer, [191, 322]), (host, [188, 321])):
                sends = [c.args[0] for c in p.writer.write.call_args_list]
                self.assertEqual([s for s in sends if s.startswith(b"SKIP")],
                                 [f"SKIP {t} 17\n".encode() for t in expected])
            for p in (old, new):
                p.writer.close.assert_called_once()
            for name in ("p4.log", "p4-return.log"):
                self.assertNotRegex((self.path/name).read_text(), "[ab]{64}")
            self.assertTrue((self.path/"p4.log").read_text().endswith("CLOSE 278\n"))

        asyncio.run(replay())


if __name__ == "__main__":
    unittest.main()
