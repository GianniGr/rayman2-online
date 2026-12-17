"""Offline only: python -B -m unittest qa.test_ski_rescue"""
import asyncio
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock

from qa import ski_rescue as rescue, test_ski_entry as direct


def write(path, lines):
    path.write_text("\n".join(lines)+"\n", encoding="ascii")


def journals(folder):
    """Reuse the two independent projectile tracks and the r7 net/dock geometry."""
    fixture = direct.Evidence()
    fixture.path = folder
    frames = fixture.movie_journals()
    frames[66]["STATE"][2] = "-26.1"  # descent at a heartbeat
    trace = folder/"one.trace"
    events = []
    for row in trace.read_text().splitlines():
        _, stamp, *fields = row.split()
        t = int(stamp)
        if t in (24, 93):
            t += 1
        if t == 130:
            t = 133
        if t == 365:
            events += ["EDGE 365 Ski_10 1 0 0 0 2 10", "EDGE 365 Ski_10 1 0 0 1 4 14"]
        if 252 < t < 365:
            t += 21
        events.append(" ".join([row.split()[0], str(t), *fields]))
        if row.startswith("VISIT"):
            events.append("EDGE 1 Ski_10 21 12 15 0 1 3")
        if t == 146:
            events += ["EDGE 147 Ski_10 1 0 0 0 3 2", "EDGE 147 Ski_10 1 0 0 1 16 4"]
        if t == 185:
            events += ["EDGE 185 Ski_10 54 18 22 0 3 7", "EDGE 185 Ski_10 54 18 22 0 7 8",
                       "EDGE 186 Ski_10 57 25 33 0 1 2"]
        if t == 187:
            events.append("AUTO 187 SCENE 55 17")
    events += ["EDGE 366 Ski_10 1 0 0 0 10 2", "EDGE 366 Ski_10 1 0 0 1 14 4",
               "AUTO 366 END_SCENE 55 17", "EDGE 405 Ski_10 21 12 15 0 3 2"]
    write(trace, events)
    ai = folder/"one.trace.ai"
    ops = []

    def add(t, actor, rule, *calls):
        for name, value in calls:
            ops.append(f"Ski_10 {t} {actor} {rule} {name} {value}")

    for line in ai.read_text().splitlines():
        _, stamp, actor, rule, name, value = line.split()
        t = int(stamp)
        if t == 365:
            continue
        if 252 < t < 365:
            t += 21
        add(t, actor, rule, (name, value))
        if name == rescue.CHANGE and actor == "55":
            add(t, 55, 3, rescue.VALID, (rescue.BIT, 0))
    add(185, 54, 1, ("eProc_SetBooleanInArray", -1))
    add(185, 54, 2, (rescue.CHANGE, -1), rescue.SWITCH)
    for t in range(253, 274):
        add(t, 55, 3, *[rescue.VALID, (rescue.BIT, 0)]*2)
        add(t, 58, 1, (rescue.HELD, 0))
    add(365, 55, 3, rescue.WRITE, rescue.WRITE, ("eProc_ChangeComport", -1),
        ("eProc_ChangeComportReflex", -1), rescue.SWITCH)
    for uid, misses, extra in ((56, 13, [rescue.VALID, ("eProc_ActivateObject", -1),
                                        ("eCond_IsValidObject", 0), ("eProc_KillPerso", -1)]),
                               (57, 20, [("eProc_FixePositionPerso", -1)])):
        add(365, uid, 1, *rescue.MAIL, *[("eCond_Equal", 0)]*misses, ("eCond_Equal", 1), *extra)
    write(ai, sorted(ops, key=lambda s: int(s.split()[1])))
    write(folder/"one.interaction.log", [f"LEVEL {t} {t} Ski_10" for t in frames])
    write(folder/"one.movement.log", [f"MOVE1 {t} {i} {i+10} Ski_10 0 29439 0 767 1 11 0 0 0"
                                      for t in (184, 186, *range(188, 368)) for i in (2, 3, 4)])
    return frames


def sockets(folder, frames, *, pilot=None, driver=1, delay=0):
    """Model one tick of delivery, the scene poll gap and a delayed fourth voter."""
    world, native, relay = [], [], []
    peers = {i: [f"ID {i}", "TIMED 1", "HEADING 1", "ROSTER 15", "GENERATIONS 1 2 3 4",
                 "LEVEL 1 Ski_10"] for i in range(1, 5)}
    status = {t+delay: mask for t, mask in ((187, 0), (190, 1), (193, 3), (196, 7), (269, 15))}
    sources = tuple(t+delay for t in (188, 191, 194, 267))
    write(folder/"accepted.log", [f"ACCEPT {t+1} {t} 17 {i} {i} {i}" for i, t in enumerate(sources, 1)])
    write(folder/"skip-applied.txt", [f"{273+delay} 17 Ski_10 15"])
    pilot = pilot or rescue.entry.Approach()
    mask = axis1 = 0
    for t, f in frames.items():
        source = (t-1)//3*3
        n = source//3+1
        local = t-delay
        f["SCENE"] = ["17" if 187 <= local < 366 else "0"]
        f["KEYS"][driver-1] = str(mask)
        f["WORLD"][2] = str(len(f["WORLD"])-4)
        f["EXTRA"] = "12 0 0 0 12 30 0 0 0 12 30".split()
        f["MAXHP"] = ["30", "30"]
        f["CELLS"] = ["0"]*45
        if local >= 185:
            f["CELLS"][26] = "524288"
        command, heading = pilot.command(t, f)
        samples = []
        shared = [f"{k} {t} {' '.join(f[k])}" for k in ("MAXHP", "SCENE", "EGATE", "EXTRA", "KEYS")]
        vehicle = [] if local == 405 and driver == 1 else [f"VEHICLE {t} {' '.join(f['VEHICLE'])}"]
        pair = [f"{k} {t} {' '.join(f[k])}" for k in ("STATE", "WORLD")]
        for i, peer in peers.items():
            key = mask if i == driver else 0
            gen = i if source else 0
            if t == source+1:
                status_code = "OK" if source else "STALE"
                stamp = source*100+i*2
                axis = f" {axis1}" if source and i == driver and axis1 else ""
                peer.append(f"INPUTT {n} {key} {source}{axis}")
                relay.extend([f"RECV {stamp} {i} {i} {n} {key} {source} {source} {status_code}",
                              f"COMMIT {stamp+1} {i} {i} {n} {key} {source} {gen} {status_code}"])
            if not (t == i == 1 or 187 < local <= 366):
                native.append(f"POLL {100*t-10+i} {i} {n} {gen} {key} {t-source-1} OK 0")
            seq = n if gen and not 187 <= local <= 366 else 0
            samples.extend([i if seq else 0, seq])
            peer.extend([f"LIFE {t} 0 0", *shared, f"ACTIVE {t} 15", *vehicle, f"SAMPLE {t} {seq}", *pair])
            if i == 2:
                peer.extend([f"LEASE {t} 1 2 3 4", f"DRIVERS {t} 15 1 2 3 4 1 2 3 4"])
            if t in status:
                peer.append(f"VOTE {t} 17 15 {status[t]}")
            if t == sources[i-1]:
                peer.append(f"SKIP {t} 17")
        world.extend([f"LIFE {t} 0 0 0 0 0", *shared, f"CELLS {t} {' '.join(f['CELLS'])}", *vehicle,
                      f"OWNERS {t} 1 2 3 4", f"SAMPLES {t} "+" ".join(map(str, samples)), *pair])
        native.append(f"FRAME {t*100} {t}")
        if t % 3 == 0:
            mask, axis1 = command[driver-1], heading
    for i, log in peers.items():
        write(folder/f"p{i}.log", log)
    write(folder/"session.world.log", world)
    write(folder/"native.input.log", native)
    write(folder/"relay.input.log", relay)


class Story(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        sockets(self.path, journals(self.path))
        rescue.Campaign(self.path/"campaign.json", ["Ski_10"], "Ski_10", dedicated=True)
        write(self.path/rescue.DIAGNOSTIC, [rescue.SCOPE])
        self.plan = dict(mode=rescue.MODE, level="Ski_10", entry_revision=7, ticks=405, players=4,
                         watch=rescue.WATCH, host="a"*64, rules=rescue.digest(rescue.RULES),
                         sna=rescue.PROFILE.digest)
        self.seal()

    def seal(self):
        self.plan["files"] = rescue.inventory(self.path)
        (self.path/"handoff.json").write_text(json.dumps(self.plan))

    def corrupt(self, name, old, new, error):
        with self.subTest(file=name, before=old):
            path = self.path/name
            original = path.read_text()
            self.assertIn(old, original)
            try:
                path.write_text(original.replace(old, new, 1))
                self.seal()  # re-hash so a semantic failure is required
                result = rescue.inspect(self.path)
                self.assertFalse(result["passed"])
                self.assertRegex(result["error"], error)
            finally:
                path.write_text(original)

    def test_story_through_gate_no_mount_required(self):
        result = rescue.audit(self.path)
        self.assertEqual(result["scene"], (187, 366, 17))
        self.assertEqual(result["votes"], dict(sources=[188, 191, 194, 267], unanimous=269, applied=273))
        self.assertEqual(result["signals"], {"99": 365, "98": 365})
        self.assertEqual([r["ack"] for r in result["replies"]], list(range(276, 337, 12)))
        self.assertEqual(result["entry"]["tow"]["hit"], 405)
        self.assertNotIn("prompt", result["entry"]["reached"])
        self.assertFalse(rescue.entry.inspect(self.path)["passed"])
        self.plan["mode"] = "direct"
        self.seal()
        self.assertFalse(rescue.inspect(self.path)["passed"])

    def test_native_authority_and_hero_order(self):
        self.corrupt("one.trace.ai", "365 56 1 eProc_KillPerso", "365 56 1 eProc_ActivateObject",
                     "Missing #56 action 99")
        for old, new, error in (
                ("54 18 22 0 7 8", "54 18 22 0 7 6", "award"),
                ("SCENE 55 17", "SCENE 74 17", "Unpaired"),
                ("END_SCENE 55 17", "END_SCENE 55 18", "Unpaired"),
                ("55 23 31 0 4 2", "55 23 31 0 4 8", "captions"),
                ("366 Ski_10 1 0 0 0 10 2", "366 Ski_10 57 25 33 0 10 2", "hero"),
                ("1 0 0 1 14 4", "1 0 0 1 14 5", "dispatch"),
                ("EDGE 366 Ski_10 1 0 0 1 14 4\nAUTO 366 END_SCENE 55 17",
                 "AUTO 366 END_SCENE 55 17\nEDGE 366 Ski_10 1 0 0 1 14 4", "dispatch"),
                ("405 Ski_10 21 12 15 0 3 2", "405 Ski_10 21 12 15 0 1 2", "gate")):
            self.corrupt("one.trace", old, new, error)

    def test_same_tick_answer_and_signal_keep_native_order(self):
        ai = self.path/"one.trace.ai"
        ai.write_text(ai.read_text().replace("275 58 2", "274 58 2"))
        self.seal()
        self.assertEqual(rescue.audit(self.path)["replies"][0]["signal"], 274)
        answer = "Ski_10 274 58 1 eCond_PressedBut 1"
        signal = "Ski_10 274 58 2 eProc_ChangeOneCustomBit -1"
        self.corrupt("one.trace.ai", answer+"\n"+signal, signal+"\n"+answer, "ordered")

    def test_replies_tail_and_predicates(self):
        for old, new, error in (
                ("274 58 1 eCond_PressedBut 1", "274 58 1 eCond_PressedBut 0", "answers"),
                ("275 58 2", "275 58 1", "signal"),
                ("276 55 3 eCond_IsCustomBitSet 1",
                 "276 55 3 eCond_IsCustomBitSet 0\nSki_10 276 55 3 eCond_IsValidObject 1\n"
                 "Ski_10 276 55 3 eCond_IsCustomBitSet 1", "acknowledgments"),
                ("276 55 3 eCond_IsCustomBitSet 0", "276 55 3 eCond_IsCustomBitSet 1", "ambiguous"),
                ("365 55 3 eProc_SetHitPointsMax", "365 55 3 eProc_SetHitPoints", "tail"),
                ("365 56 1 eCond_Equal 0", "365 56 1 eCond_Equal 1", "action 99"),
                ("365 57 1 eProc_FixePositionPerso", "365 57 1 eProc_KillPerso", "action 98"),
                ("405 21 1 eCond_SeePerso 1", "405 21 1 eCond_SeePerso 0", "sight")):
            self.corrupt("one.trace.ai", old, new, error)
        self.corrupt("shot.log", "386 ALLOC 3 8 0 1 1", "386 ALLOC 3 8 0 1 9", "lifetime")

    def test_audience_and_suppression(self):
        for name, old, new, error in (
                ("accepted.log", "17 4 4 4", "17 4 4 3", "P4"),
                ("accepted.log", "ACCEPT 268", "ACCEPT 270", "P4"),
                ("p2.log", "VOTE 269 17 15 15", "VOTE 269 17 15 7", "P2"),
                ("p3.log", "SKIP 194 17", "SKIP 194 18", "P3"),
                ("p4.log", "SKIP 267 17\n", "", "P4"),
                ("skip-applied.txt", "273 17", "272 17", "approval"),
                ("p2.log", "SCENE 275 17", "SCENE 275 0", "Divergent SCENE"),
                ("p2.log", "DRIVERS 300 15 1 2 3 4 1 2 3 4", "DRIVERS 300 15 1 2 3 4 1 5 3 4", "driver"),
                ("one.movement.log", "367 3 13", "367 3 19", "Replaced"),
                ("one.movement.log", "245 3 13", "245 3 19", "Displaced"),
                ("one.movement.log", "290 4 14", "291 4 14", "missing P4"),
                ("one.movement.log", "350 2 12 Ski_10 0 29439 0", "350 2 12 Ski_10 0 29439 1", "Unexpected"),
                ("session.world.log", "SCENE 276 17", "SCENE 276 0", "SCENE"),
                ("session.world.log", "KEYS 274 0 ", "KEYS 274 32 ", "shared"),
                ("session.world.log", "SAMPLES 300 0 0", "SAMPLES 300 1 100", "Exposed"),
                ("session.world.log", "OWNERS 301 1 2 3 4", "OWNERS 301 1 2 3 9", "party"),
                ("native.input.log", "FRAME 30000 300", "POLL 29999 1 100 1 0 2 OK 0\nFRAME 30000 300",
                 "Unexpected native poll"),
                ("native.input.log", "POLL 36691 1 123 1", "POLL 36691 1 122 1", "disagrees")):
            self.corrupt(name, old, new, error)

    def test_stream_votes_once_after_blocked_poll_without_gameplay_input(self):
        for seat in (1, 4):
            lines = (self.path/f"p{seat}.log").read_text().encode("ascii").splitlines(keepends=True)
            inbound = [line for line in lines if not line.startswith((b"ID ", b"SKIP ", b"INPUTT "))]
            (self.path/f"p{seat}.log").unlink()
            writer = Mock(drain=AsyncMock())
            peer = SimpleNamespace(slot=seat, seq=0, writer=writer,
                                   reader=Mock(readline=AsyncMock(side_effect=inbound+[b""])))
            asyncio.run(rescue.entry.stream(peer, self.path, 405, rescue.PROFILE, "neutral",
                                            ballot=rescue.ballot))
            sends = [c.args[0] for c in writer.write.call_args_list]
            self.assertEqual(sends[0], rescue.ride.SUBSCRIBE+b"VOTES\n")
            self.assertEqual([s for s in sends if s.startswith(b"SKIP")],
                             [b"SKIP 188 17\n" if seat == 1 else b"SKIP 267 17\n"])
            self.assertEqual([s for s in sends if s.startswith(b"INPUTT")],
                             [s for s in lines if s.startswith(b"INPUTT")])


if __name__ == "__main__":
    unittest.main()
