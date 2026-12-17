"""Offline only: python -B -m unittest qa.test_ski_dock"""
import asyncio
from copy import deepcopy
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock

from qa import ski_dock as dock, ski_rescue as rescue, test_ski_rescue as story
from qa.test_ski_rescue import write


def fixture(folder):
    """Two HP, two P2 shots. Delay the shared captions to fit the second flight."""
    original = story.journals(folder)
    frames = {}
    for t in range(1, 472):
        f = frames[t] = deepcopy(original[t-66 if t >= 251 else min(t, 184)])
        point = f["STATE"][:3] if t < 151 else ["8.8", "-18.3", "-27.75"]
        f["STATE"] = ["-56", "12", "-23", "1", *point]
        clip = 21 << 16 if t in (67, 68) else int(f["KEYS"][8]) if t < 151 else 1
        f["KEYS"] = ["0"]*4+["1"]*4+["131073", str(clip), "1", "1"]
        hp = 2 if t < 197 else 1 if t < 251 else 0
        f["WORLD"][5] = f"54,Cage,ARG_CageLums,46,{hp},0,8.71073,-32.0649,-27.0276"
        f["WORLD"].append("83,Gen_MIC,MIC_SuperCage,14,3,3,6.84845,-19.9045,-27.9582")
    story.sockets(folder, frames, pilot=dock.Approach(), driver=2, delay=66)
    moves, heads = [], []
    for t, f in frames.items():
        prev = frames[max(t-1, 1)]
        for i in (2, 3, 4):
            mask = f["KEYS"][i-1]
            clip = prev["KEYS"][7+i]
            ground = int(i != 2 or not (25 < t <= 146))
            point = " ".join(map(str, dock.pose(prev)[i-1]))
            moves.append(f"MOVE1 {t} {i} {i+10} Ski_10 {mask} 29439 {mask} 767 {ground} {clip} {point}")
        if t in (67, 133):
            heads.append(f"HEADING1 {t} 2 12 Ski_10 {f['KEYS'][1]} 2 {(t-1)//3+1} 16385 0 1")
    write(folder/"one.movement.log", moves)
    write(folder/"one.heading.log", heads)
    write(folder/"one.interaction.log", [f"LEVEL {t} {t} Ski_10" for t in frames])
    trace = folder/"one.trace"
    events = ["EDGE 70 Ski_10 83 19 42 0 1 2", "EDGE 150 Ski_10 54 18 22 0 6 2"]
    for row in dock.rows(trace):
        t = int(row[1])
        if t == 405 or 1 < t < 147 and row[3] in ("1", "54"):
            continue
        if t >= 185:
            row[1] = str(t+66)
        events.append(" ".join(row))
    write(trace, sorted(events, key=lambda s: int(s.split()[1])))
    ai = folder/"one.trace.ai"
    ops = []
    for row in dock.rows(ai):
        t = int(row[1])
        if t == 405 or row[2] in ("83", "1") or row[4] == "eCond_HitByCollider":
            continue
        if t >= 185:
            row[1] = str(t+66)
        ops.append(" ".join(row))
    for t in range(148, 251):
        ops.extend(f"Ski_10 {t} 83 2 {op}" for op in (
            "eFunc_DistanceToPerso -1", "eCond_Lesser 0", "eCond_Et 0",
            "eFunc_DistanceToPerso -1", "eCond_Lesser 1", "eCond_CollideWithGround 1",
            "eCond_Et 1", "eCond_IsInComport 1", "SKI_DOCK_SEAT 2", "eCond_Et 1"))
        if t == 148:
            ops.extend(f"Ski_10 {t} 83 2 {op}" for op in ("eCond_IsCustomBitSet 1",
                       "eProc_ChangeManyCustomBits -1", "eProc_ForceActivationZDE -1"))
        else:
            ops.append(f"Ski_10 {t} 83 2 eCond_IsCustomBitSet 0")
    shots, pool, impacts = [], [], []
    for n, launch in enumerate((173, 227)):
        end, hit = launch+22, launch+24
        ops.extend(f"Ski_10 {hit} 54 3 {op}" for op in (
            "eCond_HitByCollider 1", "eFunc_SubAndGetHitPoints -1", "eFunc_Int -1",
            "eFunc_GetColliderReal -1", f"eCond_Greater {1-n}"))
        impacts.extend([f"IMPACT Ski_10 {end} 54 18 22 CWRITE 10 2 1"]*3 +
                       [f"IMPACT Ski_10 {hit} 54 18 22 CREAD 10 2 1"])
        shots.extend([f"SHOT Ski_10 {launch} ALLOC 3 {n+7} 0 2 12 1 projectiles Alw_Projectile_",
                      f"SHOT Ski_10 {end} RELEASE 3 {n+7} 0 2 12 1 _ _"])
        pool.append(f"SPAWN 2 {n+4} 3 projectiles Alw_Projectile_")
        for t in range(launch, end):
            pool.extend([f"PLACE 2 {n+4} 0 8.8 {-20-.4*(t-launch)} -27.2", f"FRAME 2 {t}"])
        pool.extend([f"RETIRE 2 {n+4}", f"FRAME 2 {end}"])
    write(ai, sorted(ops, key=lambda s: int(s.split()[1])))
    write(folder/"one.impact.log", impacts)
    write(folder/"one.pool.log", pool)
    write(folder/"shot.log", shots)


class Dock(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        fixture(self.path)
        rescue.Campaign(self.path/"campaign.json", ["Ski_10"], "Ski_10", dedicated=True)
        write(self.path/rescue.DIAGNOSTIC, [dock.SCOPE])
        self.seal()

    def seal(self):
        plan = dict(mode=dock.MODE, level="Ski_10", entry_revision=7, ticks=471, players=4,
                    watch=rescue.WATCH, host="a"*64, rules=rescue.digest(rescue.RULES),
                    sna=rescue.PROFILE.digest, files=rescue.inventory(self.path))
        (self.path/"handoff.json").write_text(json.dumps(plan))

    def corrupt(self, name, old, new, error):
        with self.subTest(file=name, before=old):
            path = self.path/name
            data = path.read_text()
            self.assertIn(old, data)
            try:
                path.write_text(data.replace(old, new, 1))
                self.seal()
                result = dock.inspect(self.path)
                self.assertFalse(result["passed"])
                self.assertRegex(result["error"], error)
            finally:
                path.write_text(data)

    def test_guest_break_and_release(self):
        result = dock.audit(self.path)
        self.assertEqual(result["entry"]["unlocks"], [148])
        self.assertEqual(result["award"], {"key": 852, "tick": 251})
        self.assertEqual([s["hit"] for s in result["entry"]["shots"]], [197, 251])
        self.assertEqual(result["scene"], (253, 432, 17))
        self.assertEqual(result["signals"], {"99": 431, "98": 431})
        self.assertFalse(rescue.inspect(self.path)["passed"])

    def test_live_socket_replay(self):
        for seat in (1, 2):
            path = self.path/f"p{seat}.log"
            lines = path.read_text().encode("ascii").splitlines(keepends=True)
            inbound = [r for r in lines if not r.startswith((b"ID ", b"INPUTT ", b"SKIP ", b"LEASE ", b"DRIVERS "))]
            path.unlink()
            write(self.path/"leases.txt", ["1 2 3 4"])
            write(self.path/"drivers.txt", ["15 1 2 3 4 1 2 3 4"])
            writer = Mock(drain=AsyncMock())
            peer = SimpleNamespace(slot=seat, seq=0, writer=writer,
                                   reader=Mock(readline=AsyncMock(side_effect=inbound+[b""])))
            asyncio.run(dock.entry.stream(peer, self.path, 471, rescue.PROFILE, "neutral",
                                         pilot_factory=dock.Approach, heading_seat=2,
                                         ballot=rescue.ballot, work=self.path))
            sends = [c.args[0] for c in writer.write.call_args_list][1:]
            self.assertEqual(sends, [r for r in lines if r.startswith((b"INPUTT ", b"SKIP "))])
            self.assertEqual(any(b" 32 " in r and r.endswith(b" 16385\n") for r in sends), seat == 2)

    def test_contact_and_identity(self):
        for name, old, new, error in (
                ("one.trace.ai", "SKI_DOCK_SEAT 2", "SKI_DOCK_SEAT 1", "dock seat"),
                ("one.trace.ai", "148 83 2 eCond_CollideWithGround 1", "148 83 2 eCond_CollideWithGround 0", "predicate"),
                ("one.trace.ai", "148 83 2 eCond_IsInComport 1", "148 83 2 eCond_IsInComport 0", "predicate"),
                ("one.trace.ai", "eProc_ForceActivationZDE", "eProc_ForceDesactivationZDE", "predicate"),
                ("one.trace", "EDGE 70", "FORCE 70", "forced"),
                ("one.trace", "54 18 22 0 7 8", "54 18 22 0 7 6", "award"),
                ("one.impact.log", "CWRITE 10 2", "CWRITE 10 1", "material"),
                ("one.impact.log", "CREAD 10 2", "CREAD 11 2", "material"),
                ("one.impact.log", "249 54", "244 54", "writes"),
                ("one.trace.ai", "197 54 3 eCond_Greater 1", "197 54 3 eCond_Greater 0", "damage"),
                ("shot.log", "7 0 2 12", "7 0 2 2", "lease"),
                ("shot.log", "8 0 2 12", "8 0 1 12", "owner"),
                ("shot.log", "249 RELEASE", "248 RELEASE", "lifetime"),
                ("one.pool.log", "8.8 -20.4", "8.8 -30.4", "travel"),
                ("one.pool.log", "FRAME 2 249", "FRAME 2 250", "travel"),
                ("one.movement.log", "MOVE1 173 2 12", "MOVE1 173 2 13", "movement"),
                ("one.heading.log", "16385 0 1", "0 0 1", "heading")):
            self.corrupt(name, old, new, error)

    def test_audience_release_and_award(self):
        for name, old, new, error in (
                ("session.world.log", "524288", "0", "852"),
                ("session.world.log", "KEYS 175 0 ", "KEYS 175 32 ", "party"),
                ("one.trace", "END_SCENE 55 17", "END_SCENE 55 18", "Unpaired"),
                ("p2.log", " 162 16385", " 162 16384", "command"),
                ("p4.log", "SCENE 300 17", "SCENE 300 0", "Divergent"),
                ("accepted.log", "17 4 4 4", "17 4 4 9", "P4"),
                ("one.trace.ai", "431 57 1 eProc_FixePositionPerso", "431 57 1 eProc_KillPerso", "98")):
            self.corrupt(name, old, new, error)


if __name__ == "__main__":
    unittest.main()
