"""T71/T90/T97/T127 journals, PC geometry and optional raw replay. No engine."""
import asyncio
from collections import defaultdict
from dataclasses import replace
import json
import math
import os
from pathlib import Path
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from abilities.early_route import DOWN, LEFT, RIGHT, UP
from net.campaign import Campaign
from net.progress import Progress
from net.test_health_transfer import seal
from net.test_progress import world_padding, world_snapshot
from qa import teensie_live as live
from qa.test_bonus_finish import application


IDS = "11 12 13 14"
LEASE = 2**40
EPOCH = 2**63+77
GRANT, CP, LOCK, RELEASE = 600, 603, 650, 765
NEAR, CENTER, SHRINK, END = 768, 810, 831, 891
TICKS = END+90


def text(values):
    return " ".join(map(str, values))


def controllers(logs):
    trace, ai = logs["a.trace"], logs["a.trace.ai"]
    trace.append("VISIT 1 Learn_60")

    def call(t, actor, rule, *nodes):
        for node in nodes:
            ai.append(f"Learn_60 {t} {actor} {rule} {node}"+("" if " " in node else " -1"))

    def edge(t, actor, a, b, rule=1):
        call(t, actor, rule, "eProc_ChangeMyComport")
        trace.append(f"EDGE {t} Learn_60 {actor} {text(live.CAST[actor])} 0 {a} {b}")

    call(1, 46, 1, "eProc_DesactivateObject")
    call(1, 46, 2, "eMetaAction_FrozenWait")
    edge(1, 43, 1, 2)
    edge(2, 43, 2, 6, 2)
    edge(3, 46, 1, 2, 4)
    edge(530, 43, 6, 2)
    call(GRANT, 43, 3, "eCond_HitByCollider 1")
    edge(GRANT, 43, 2, 3, 3)
    edge(GRANT, 43, 3, 7, 3)
    call(GRANT, 43, 1, "eProc_SetBooleanInArray")
    edge(GRANT, 43, 7, 8, 2)
    edge(GRANT, 43, 8, 4, 2)
    call(601, 46, 1, "eCond_IsCustomBitSet 1", "TEENSIE_OWNER 2", "eCond_IsValidWayPoint 0",
         "eCond_Et 0", "eMetaAction_ExecuteAction")
    call(610, 46, 1, "eMetaAction_ExecuteAction", "eFunc_ReseauWPLePlusProche",
         "eCond_IsValidWayPoint 1", "eFunc_NetworkBuildOrderedPath", "eProc_SendMusicRequest")
    edge(610, 46, 2, 3)
    edge(611, 46, 3, 4, 2)
    call(648, 46, 2, "eCond_CollisionWP 1")
    edge(648, 46, 4, 3, 2)
    bit, action = "eProc_ChangeOneCustomBit", "eProc_ChangeAction"
    call(649, 46, 1, "eFunc_DistanceToPerso", "eCond_Lesser 1", bit, bit,
         "eProc_SetBrainComputeFrequency", "eProc_SendMusicRequest", "eProc_ImposeAbsoluteSpeed",
         "eProc_ChangeActionForce", "eProc_SetActionReturn")
    edge(649, 46, 3, 9)
    call(LOCK, 46, 1, "eCond_Ou 1", "eCond_CollideWithGround 1", "eCond_Equal 0", "eCond_Not 1",
         "eCond_Et 1", "eCond_IsCustomBitSet 0", bit, action, bit, action)
    edge(LOCK, 46, 9, 13)
    call(LOCK, 46, 1, "TEENSIE_LOCK 2")
    for t in range(LOCK+1, RELEASE):
        call(t, 46, 1, "eCond_CheckActionEnd 0")
    call(RELEASE, 46, 1, "eCond_CheckActionEnd 1", "eProc_ChangeActionForce", action, bit)
    edge(RELEASE, 46, 13, 12)
    call(RELEASE, 46, 1, "TEENSIE_RELEASE 2", "eProc_ActivateObject", "TEENSIE_D1 2")
    call(765, 47, 1, "eProc_ActChangeSpoFlag", bit, "eProc_ActChangeSpoFlag", "eMetaAction_FrozenWait")
    call(766, 47, 1, "eCond_Et 0", "eProc_TransparentDisplay", "eProc_SetTransparency", "eFunc_GetTime",
         bit, "eProc_SetBrainComputeFrequency", "eProc_SetActionReturn")
    edge(766, 47, 1, 7)
    sound, ago = "eProc_SendSoundRequest", "eProc_LaunchAGO"
    call(767, 47, 1, "eFunc_DistanceToPerso", "eCond_Lesser 0")
    call(NEAR, 47, 1, "eFunc_DistanceToPerso", "eCond_Lesser 1",
         "eProc_SetBrainComputeFrequency", sound, sound)
    edge(NEAR, 47, 7, 2)
    call(NEAR, 47, 1, "PORTAL_RANGE_SEAT 2")
    for t in range(NEAR, CENTER+1):
        call(t, 47, 1, ago, "eFunc_DistanceToPerso", "eCond_Greater 0")
        call(t, 47, 2, "eProc_RotatePersoAroundZ", "eFunc_GetDeltaT")
        if t % 2 == 0:
            passed = int(t == CENTER)
            call(t, 47, 2, "eCond_IsTimeElapsed 1", "eCond_Different 1",
                 "eFunc_DistanceToPersoCenter", f"eCond_Lesser {passed}", f"eCond_Et {passed}")
    call(CENTER, 47, 2, bit, "eFunc_GetTime", bit, bit, "eCond_IsInComport 0", action,
         bit, sound, "eProc_ForceDesactivationZDM", "eProc_SetActionReturn")
    edge(CENTER, 47, 2, 3, 2)
    call(CENTER, 47, 2, "PORTAL_CENTER_SEAT 2")
    for t in range(CENTER+1, SHRINK+1):
        call(t, 47, 1, "eProc_RotatePersoAroundZ", "eFunc_GetDeltaT", "eProc_RotatePersoAroundVector",
             "eFunc_VecteurGlobalToLocal", "eFunc_GetPersoBanking", "eFunc_GetDeltaT", "eCond_Lesser 0")
        call(t, 47, 2, ago, "eFunc_Real", "eFunc_GetElapsedTime", f"eCond_Greater {int(t < SHRINK)}")
        if t < SHRINK:
            call(t, 47, 2, "eProc_ZoomPerso", "eProc_FixePositionPerso", "eFunc_VectorCombination")
    call(SHRINK, 47, 2, "eProc_SetUsedExitIdentifier", "eCond_IsValidObject 0", ago, ago, ago,
         bit, "eProc_ActChangeSpoFlag", "eProc_ActChangeSpoFlag", "eFunc_GetTime")
    edge(SHRINK, 47, 3, 6, 2)
    for t in range(SHRINK, END+1):
        call(t, 47, 1, "eCond_Lesser 0")
        call(t, 47, 2, "eProc_FixePositionPerso", f"eCond_IsTimeElapsed {int(t == END)}")
    call(END, 47, 2, bit, "eProc_SetHitPointsInit", "eFunc_GetHitPoints",
         *(["eCond_Equal 0"]*8), "eProc_ChangeMap")
    trace.append(f"BOUNDARY {END} EXIT raycap 0")
    logs["b.trace"] = ["VISIT 1 Raycap", "EDGE 1 Raycap 12 10 11 0 1 2",
                       "EDGE 2 Raycap 12 10 11 0 2 3", "EDGE 52 Raycap 12 10 11 0 3 4"]
    logs["b.trace.ai"] = []


def persistence(root, logs):
    game = Campaign(root/"campaign.json", ["Learn_60", "Raycap"], "Learn_60", dedicated=True)
    for name in ("initial", "final"):
        (root/name).mkdir()
    for name in ("campaign.json", "campaign.json.recovery"):
        (root/"initial"/name).write_bytes((root/name).read_bytes())
    block = struct.pack("<4sHHQ4B", b"OHP1", 0xf0f, 0, EPOCH, 12, 30, 110, 12)
    block += b"".join(struct.pack("<I4B", i, 12, 30, 110, 12) for i in range(11, 15))+bytes(4)
    old = world_snapshot("Learn_60", CP, cage_count=1, keys=(848,))
    scalars = b"".join(struct.pack("<HBBQ", 0x1084, 1, 0, n) for n in (110, 30, 12))
    state = seal(b"OSC8"+old[4:56]+struct.pack("<I", 3)+scalars+old[60:-4]+bytes(4)+block)
    cp = f"CP2 Learn_60 {CP}"+" 1 2 3"*4
    (root/"checkpoint.txt").write_bytes((cp+"\n").encode())
    (root/"checkpoint-state.bin").write_bytes(state)
    slot = Progress.for_campaign(root/"campaign.json", 1)
    if slot.save(root, "Learn_60") != CP:
        raise ValueError("Bad fixture checkpoint")
    logs["checkpoint.log"] = [f"CAPTURE {cp} CAGE"]
    old = world_snapshot("Raycap", END, player=True, keys=(848,), cage_count=1)
    raw = seal(b"OSP3"+old[4:-4]+block)
    game.advance("Raycap", (220, 1, 7), prepare=Progress.prepare_transfer(raw))
    (root/"checkpoint-state.exit").write_bytes(raw)
    (root/"final/checkpoint-state.entry").write_bytes(raw)
    (root/"final/entry-update.log").write_text(application("Raycap", raw).replace(
        "FLAGS 2 0 0 0 0", "FLAGS 2 0 0 0 1"))
    logs["final/checkpoint.log"] = ["ENTRY Raycap PLAYER"]
    logs["transition.txt"] = [f"{END} raycap"]
    logs["transition-entry.txt"] = [f"{END} 220 1 7"]
    logs["exit-proof.txt"] = [f"{END} Learn_60 raycap 0"]
    for level in ("Learn_60", "Raycap"):
        logs["launch.log"].append(f"{level} {EPOCH} 1 15 {IDS} {IDS}")
    for phase, level, t in (("EXIT", "Learn_60", CP), ("EXIT", "Learn_60", END), ("ENTRY", "Raycap", 0)):
        for seat in range(5):
            if not t and seat == 1:
                continue
            owner, lease = (10+seat, LEASE+seat) if seat else (0, 0)
            logs["survey.log"].append(f"OHP1 {phase} {level} {t} {seat} {owner} {lease} 12 30 110 12")


def trajectory(single_column=False, revision=live.REVISION):
    anchors = [(0, live.SPAWN), (60, live.SPAWN)]
    anchors.extend((72+12*i, p) for i, p in enumerate(live.TUNNEL))
    # Time-compressed journal vectors only. The glide-rate test below uses
    # the measured r20 descent rate instead.
    if single_column:
        anchors.append((240, (1, 216, -32)))
    else:
        anchors.extend([(120, (1.65, 216.79, 212)), (132, (.25, 225.5, 200)),
                        (156, (.25, 225.5, 160)), (168, (0, 215, 140)), (240, (0, 215, -32))])
    anchors.extend((255+15*i, p) for i, p in enumerate(live.LOWER))
    if revision >= 3:
        anchors.extend([(381, live.RUN), (408, (-100.5, 203.7, -30.5))])
        if revision >= 4:
            anchors.append((423, live.AIMS[0]))
            for aim, (entry, z, top) in zip(live.AIMS[1:], (
                    (429, -11, 441), (450, 16, 462), (468, 32, 480), (488, 58, 501), (508, 87, 519))):
                anchors.extend([(entry, (*aim[:2], z)), (top, aim)])
        else:
            anchors.extend((429+18*i, aim) for i, (_, _, _, aim) in enumerate(live.VENTS))
    else:
        anchors.extend((390+30*i, p) for i, p in enumerate(live.WINDS))
    if revision >= 4:
        anchors.extend([(533, live.FLANK), (537, live.LAND), (546, live.FIRING), (549, live.FIRING),
                        (579, (-129, 179.5, 116))])
    else:
        anchors.extend([(546, live.BANK), (561, live.STAND), (579, (-130, 178, 116))])
    anchors.extend([(600, live.PATH[0]), (645, live.DANCE), (777, live.DANCE),
                    (CENTER, live.PORTAL), (END, live.PORTAL)])
    for (a, start), (b, stop) in zip(anchors, anchors[1:]):
        for t in range(a+1, b+1):
            yield tuple(round(x+(y-x)*(t-a)/(b-a), 5) for x, y in zip(start, stop))
    for _ in range(TICKS-END):
        yield (0, 5, 2)


def capture(root, single_column=False, revision=live.REVISION, no_hover=False, unfinished=False):
    logs = defaultdict(list)
    if unfinished:
        ticks = 522
        logs["a.trace"] = ["VISIT 1 Learn_60"]
        logs["a.trace.ai"] = []
        logs["launch.log"] = [f"Learn_60 {EPOCH} 1 15 {IDS} {IDS}"]
    else:
        ticks = TICKS
        controllers(logs)
        persistence(root, logs)
    (root/live.MARKER).touch()
    (root/"route.json").write_text(json.dumps(live.manifest(ticks, "c"*64, revision)))
    logs["shot.log"] = [f"SHOT Learn_60 580 ALLOC 3 17 0 2 {LEASE+2} 1 projectiles Alw_Projectile_",
                        f"SHOT Learn_60 599 RELEASE 3 17 0 2 {LEASE+2} 1 _ _"]
    logs["a.impact.log"] = ["IMPACT Learn_60 599 43 14 18 CWRITE 10 2 1"]*3+[
        "IMPACT Learn_60 600 43 14 18 CREAD 10 2 1"]
    logs["a.life.log"] = ["PAUSE 1 1 0", "RESCUE_SAVE 603 CAGE 600 Learn_60 43 848"]
    logs["b.life.log"] = ["PAUSE 1 1 0"]
    reactions = {1: "1 2 0 0", 2: "2 6 0 0", 530: "6 2 0 1", 600: "2 4 2 1"}
    for s in live.SEATS:
        logs[f"p{s}.log"] = [f"ID {s}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                             "ROSTER 15", "GENERATIONS "+IDS, "LEVEL 1 Learn_60"]
    pilot, key, prev = live.Pilot(revision), 0, live.SPAWN
    for t, p in enumerate(trajectory(single_column, revision), 1):
        if t > ticks:
            break
        src = t <= END
        prefix, level, local = ("a", "Learn_60", t) if src else ("b", "Raycap", t-END)
        interaction = logs[prefix+".interaction.log"]
        interaction.append(f"LEVEL {t} {local} {level}")
        if t in reactions:
            interaction.append(f"CAGE_RULE Learn_60 {t} 43 {reactions[t]}")
        if t == GRANT:
            interaction.append("CAGE_GRANT Learn_60 600 43 848 0 32768 0 1")
        if not src:
            key = 0
        cells = world_padding()
        if t >= GRANT:
            cells[26] |= 32768
        anim = (164 << 16)+t-LOCK+1 if LOCK <= t < RELEASE else 1
        if revision >= 3 and 382 <= t <= 408:
            anim = (81 << 16)+1
        if revision >= 3 and not no_hover and 409 <= t < (537 if revision >= 4 else 546):
            anim = ((21 if t < 417 else 22) << 16)+1
        yaw = 8193 if 549 <= t < 580 else 0
        idle = text(live.SPAWN if src else p)
        world = "12 12 0 0" if src else "12 12 1 0 12,Gen_NIK,NIK_Gen_Raycap,78,3,3,0,1,1"
        f = dict(CREDIT="0 0 -1", FLAGS=f"0 0 0 {int(t >= GRANT)} 0 0 0", CELLS=text(cells),
                 MAXHP="30 30", SCENE="0", EGATE="0", EXTRA=f"12 {idle} 12 30 {idle} 12 30",
                 KEYS=f"0 {key} 0 0 0 {yaw} 0 0 1 {anim} 1 1", STATE=f"{idle} 1 {text(p)}", WORLD=world)
        send = t % 3 == 0 and t < ticks
        socket = {k: v.split() for k, v in f.items()}
        socket["LIFE"] = ["0", "0"]
        mask = pilot.command(t, socket) if send and src else 0
        samples = []
        for s in live.SEATS:
            peer = logs[f"p{s}.log"]
            if t == END+1:
                peer.append(f"LEVEL {t} Raycap 220 1 7")
            seq, gen, applied = (t-1)//3+1, s+10, key if s == 2 else 0
            sample = seq if local > 3 else 0
            samples.extend([gen, seq] if sample else [0, 0])
            if sample:
                logs["native.input.log"].append(f"POLL {t} {s} {seq} {gen} {applied} 0 OK 0")
            if src and s != 1 and not (s == 2 and (LOCK < t < RELEASE or t > CENTER)):
                pos = text(prev) if s == 2 else idle
                ground = int(s != 2 or not (382 < t <= 537 or 550 < t < 599))
                logs["a.movement.log"].append(
                    f"MOVE1 {t} {s} {LEASE+s} Learn_60 {applied} 29439 {applied} 767 {ground} 0 {pos}")
            if applied & 15 and t <= CENTER:
                logs["a.heading.log"].append(
                    f"HEADING1 {t} {s} {LEASE+s} Learn_60 {applied} {gen} {seq} 16385 0 1")
            peer.append(f"LIFE {t} 0 0")
            for name, value in f.items():
                if name == "STATE":
                    peer.extend([f"ACTIVE {t} 15", f"SAMPLE {t} {sample}"])
                peer.append(f"{name} {t} {value}")
            if s == t == 1:
                peer.append(f"DRIVERS 1 15 {IDS} {IDS}")
            if send:
                requested = mask if s == 2 else 0
                peer.append(f"INPUTT {seq+1} {requested} {t} 16385")
                logs["relay.input.log"].extend([
                    f"RECV {t} {s} {gen} {seq+1} {requested} {t} {t} OK",
                    f"COMMIT {t} {s} {gen} {seq+1} {requested} {t} {gen} OK"])
        if send:
            key = mask
        prev = p
        logs["native.input.log"].append(f"FRAME {t} {t}")
        logs["host.world.log"].extend([f"OWNERS {t} {IDS}", f"SAMPLES {t} {text(samples)}", f"LIFE {t} 0 0 0 0 0"])
        logs["host.world.log"].extend(f"{k} {t} {v}" for k, v in f.items())
    if unfinished:
        logs["a.life.log"] = ["PAUSE 1 1 0"]
        for name in ("shot.log", "a.impact.log", "b.life.log"):
            del logs[name]
    for name, lines in logs.items():
        (root/name).write_text("".join(line+"\n" for line in lines), encoding="ascii")


def glide_frame(x, y, z):
    return dict(SCENE=["0"], EGATE=["0"], LIFE=["0", "0"], WORLD=["12", "12"],
                MAXHP=["30", "30"], EXTRA=["12"]*11, KEYS=["0"]*12, STATE=[0, 0, 0, 1, x, y, z])


class EscortStartup(unittest.TestCase):
    def test_only_exact_wait_reentry_before_first_walk(self):
        begin = ["eProc_ChangeCurrentObjectTable", "eProc_SetCapabilities", live.ACTION,
                 live.SPEED, live.CHANGE]
        def prefix(t):
            return [(t, 1, op, -1) for op in begin] + [
                (t, 1, "eCond_IsValidObject", 1), (t, 1, "eProc_DesactivateObject", -1),
                (t, 2, "eMetaAction_FrozenWait", -1)]
        tail = [(4671, 2, "eCond_IsValidObject", 1), (4671, 2, "eCond_Equal", 0),
                (4671, 2, "eCond_Et", 0), (4671, 3, "eCond_IsValidObject", 1),
                (4671, 3, "eCond_Not", 0), (4671, 3, live.CUSTOM, 0),
                (4671, 3, "eCond_Ou", 0), (4671, 4, live.EDGE, -1)]
        first, second = prefix(4663), prefix(4671)
        live.escort_start(first+second+tail, 4671, 10007)
        for bad in (prefix(4664)+second, first[:-1]+second, first+second[1:],
                    first+second+second, second+first, first+second[::-1]):
            with self.assertRaises(ValueError):
                live.escort_start(bad+tail, 4671, 10007)


class Shaft(unittest.TestCase):
    def test_r20_raw_replay_and_first_changed_command(self):
        root = live.ROOT/"buildlogs/evidence/diagnostic-teensie-mnvdpcna"
        if not root.is_dir():
            self.skipTest("r20 diagnostic unavailable")
        result = live.inspect(root)
        self.assertFalse(result["passed"] or result["earned"])
        self.assertEqual((result["revision"], result["phase"], result["stage"]), (1, "shaft", "no_owner"))
        self.assertEqual(result["first_world"], {16: 388, 65: 388})
        self.assertEqual(result["edges"], {43: [], 46: [], 47: []})
        self.assertEqual(result["shaft"].keys(), {212})
        frames = live.host_frames(root)
        old, new = live.Pilot(1), live.Pilot()
        commands = {0: (0, 0)}
        for t in range(3, len(frames), 3):
            commands[t] = (2, old.command(t, frames[t]))
            if t < 636:
                self.assertEqual(new.command(t, frames[t]), commands[t][1])
        self.assertEqual(commands[636][1], live.JUMP)
        self.assertEqual(new.command(636, frames[636]), DOWN | live.JUMP)
        polls = live.mailboxes(root, len(frames), complete=True)
        commits = live.relay_samples(root, frames[1]["OWNERS"])
        for seat in live.SEATS:
            peer = live.peer_check(root, seat, frames, {1: ["1", live.MAP]}, commands,
                                   polls, commits, None, None)
            self.assertEqual((peer["through"], peer["samples"], peer["directional"]),
                             (9600, 9596, 494 if seat == 2 else 0))
        movement, = root.glob("*.movement.log")
        flags = live.changes((int(r[1]), int(r[9]) & 1) for r in live.rows(movement)
                             if r[0] == "MOVE1" and r[2] == "2")
        self.assertEqual(flags[-2:], [(464, 0), (1038, 1)])
        self.assertTrue(all(f["KEYS"][1] == "16" for t, f in frames.items() if t >= 1036))

    def test_stalled_on_beam_releases_and_reengages(self):
        pilot = live.Pilot()
        stuck = glide_frame(1.6467, 216.804, 185.23454)
        keys = [pilot.command(t, stuck) for t in range(1038, 1101, 3)]
        self.assertTrue(all(k & DOWN for k in keys))
        self.assertEqual([held for _, held in live.changes(enumerate(bool(k & live.JUMP) for k in keys))],
                         [True, False, True])
        self.assertEqual(pilot.phase, "shaft")

    def test_signed_shaft_faces_and_sector_chain(self):
        from qa.astro_route import add
        from qa.earned_drop import intersections, triangles
        from qa.mask_profiles import levels
        from qa.test_astro_route import clearance
        name = "Learn_60/Learn_60.sna"
        if not (live.ROOT/"patched/local.json").exists() or not (levels()/name).exists():
            self.skipTest("Learn_60 unavailable")
        data = live.read_level(levels(), name, {name: live.LEVELS[live.MAP]})
        word, ptr = live.cage_readers(data)

        def links(s, offset):
            head = cursor = ptr(s+4)+offset
            result = []
            for _ in range(word(head+8)):
                node = ptr(cursor)+(4 if offset == 36 else 0)  # graphics LOD/mode word
                result.append(ptr(node))
                cursor = node+4
            return result

        tube, shaft, bend, hall, vents = 0x21264, 0x2146c, 0x22ac4, 0x22ccc, 0x223a8
        for src, dst in ((tube, shaft), (shaft, bend), (bend, hall), (hall, vents)):
            self.assertIn(dst, links(src, 48))  # collision
            self.assertIn(src, links(dst, 48))
        self.assertNotIn(vents, links(shaft, 60))  # one-hop activity
        self.assertNotIn(vents, links(bend, 60))
        self.assertIn(vents, links(hall, 60))
        self.assertIn(0x22ed4, links(vents, 36))  # virtual wind graphics, not floor
        self.assertNotIn(0x22ed4, links(vents, 48))
        for std in (0xb325, 0xba65, 0xca65):
            self.assertEqual(ptr(ptr(ptr(ptr(std+12)+4)+32)), vents)

        # All shaft collision IPOs and its two neighbors. Children of
        # 21980 are local, translated planes; other vertices are global.
        faces = []
        for ipo in (0x21368, 0x21570, *range(0x2187c, 0x223a8, 0x104), 0x22bc8):
            self.assertEqual((word(ipo), word(ipo+48)), (32, 0x14))
            parent = ptr(ipo+28)
            self.assertIn(parent, (tube, shaft, 0x21980, bend))
            for identity, tri, normal in triangles(data, ptr, ipo):
                if parent == 0x21980:
                    matrix = ptr(ipo+36)
                    self.assertEqual(struct.unpack_from("<9f", data, matrix+16), (1, 0, 0, 0, 1, 0, 0, 0, 1))
                    origin = struct.unpack_from("<3f", data, matrix+4)
                    tri = tuple(add(v, origin, 1) for v in tri)
                faces.append((identity, tri, normal))
        self.assertEqual(len(faces), 310)
        x, y = 1.64670491, 216.803955
        _, face, point = min(intersections(faces, (x, y, 212), (x, y, -40)))
        self.assertEqual(face, (0x31ec8, 14))
        self.assertAlmostEqual(point[2], 185.16, places=2)
        _, face, point = min(intersections(faces, (0, 215, 160), (0, 215, -40)))
        self.assertEqual(face, (0x2b044, 2))
        self.assertAlmostEqual(point[2], -32.01, places=2)
        lower = [f for ipo in (0x21570, 0x21980, 0x22bc8, 0x22dd0, 0x226b4)
                 for f in triangles(data, ptr, ipo) if f[2][2] > .75]
        for x, y, z in live.LOWER:
            _, _, floor = min(intersections(lower, (x, y, -20), (x, y, -40)))
            self.assertLess(abs(floor[2]-z), .5)

        # Lagged kinematic sensitivity check, not an engine simulation.
        # Sample the path every ~1 vertical unit, including the turns.
        boxes = [(tri, [(min(a)-3, max(a)+3) for a in zip(*tri)]) for _, tri, _ in faces]
        for delay, speed in ((1, .08), (6, .07), (12, .09)):
            pilot = live.Pilot()
            x, y, vx, vy = 1.64585, 216.79047, 0., 0.
            sent, key = {}, live.JUMP
            for tick in range(633, 4400):
                z = 212.06731-(tick-633)/15
                if tick % 3 == 0:
                    sent[tick+delay] = pilot.command(tick, glide_frame(x, y, z))
                    if pilot.phase == "lower":
                        break
                    self.assertTrue(sent[tick+delay] & live.JUMP)
                if tick % 15 == 0 and z > -28:
                    q = (x, y, z)
                    for tri, box in boxes:
                        if all(lo <= v <= hi for v, (lo, hi) in zip(q, box)):
                            self.assertGreater(clearance(q, tri), 2., (delay, tick, q))
                key = sent.get(tick, key)
                dx = bool(key & LEFT)-bool(key & RIGHT)
                dy = bool(key & DOWN)-bool(key & UP)
                scale = speed/max(1., math.hypot(dx, dy))
                vx += .14*(dx*scale-vx)
                vy += .14*(dy*scale-vy)
                x, y = x+vx, y+vy
            self.assertEqual(pilot.phase, "lower")
            self.assertLess(math.dist((x, y), (0, 215)), 1.5)

    def test_child_receipts_after_environment_filtering(self):
        observed = []

        async def offline(work, folder, plan):
            self.assertEqual(os.environ["OSO_INPUT_AUDIT"], str(folder))
            (work/"drivers.txt").write_text(f"15 {IDS} {IDS}")
            for level in (live.MAP, live.TARGET):
                # Exercise host filtering before each process, without a listener.
                child = live.host.engine_environment(SimpleNamespace(story=True), work, work/"stop", 4)
                self.assertNotIn("OSO_INPUT_AUDIT", child)
                epoch = child["OSO_HEALTH_EPOCH"]
                child["OSO_HEALTH_TRANSFER"] = "1"
                live.host.engine_trace(child, work, level, None, folder)
                self.assertEqual(child["OSO_HEALTH_EPOCH"], epoch)
                self.assertEqual(child["OSO_PROFILE"], str(work/"profile"))
                self.assertEqual(child["OSO_INPUT_AUDIT"], str(folder))
                self.assertEqual(child["OSO_AI_WATCH"], "24,25,42,43,46,47" if level == live.MAP else "43,46,47")
                self.assertEqual(child["OSO_SHOT_LOG"], str(folder/"shot.log"))
                self.assertEqual(child["OSO_SAVE_SURVEY"], str(folder/"survey.log"))
                if vent_log and level == live.MAP:
                    self.assertEqual(child["OSO_VENT_LOG"], str(folder/"host.vent.log"))
                else:
                    self.assertNotIn("OSO_VENT_LOG", child)
                self.assertEqual((child["OSO_ENTRY_TRACE"], child["OSO_MAP_LOG"]), ("1", "1"))
                self.assertNotIn("OSO_TEST_LEVEL_NEXT", child)
                observed.append(level)

        with tempfile.TemporaryDirectory() as tmp, patch.object(live, "ROOT", Path(tmp)), \
                patch.dict(os.environ, OSO_TEST_LEVEL_NEXT="Raycap", OSO_AI_WATCH="1"), \
                patch.object(live, "layout"), patch.object(live, "host_hash", return_value="b"*64), \
                patch.object(live.host, "engine_trace") as trace, patch.object(live.boat_exit, "session", offline):
            trace.side_effect = lambda env, box, level, rules, folder: folder/"host.trace"
            for vent_log in (False, True):
                self.assertFalse(live.record(900, vent_log)["passed"])
            self.assertEqual(observed, [live.MAP, live.TARGET]*2)
            self.assertEqual(trace.call_count, 4)


class Updraft(unittest.TestCase):
    def test_r20_wind_replay_and_new_launch(self):
        root = live.ROOT/"buildlogs/evidence/diagnostic-teensie-i8r5fr6u"
        if not root.is_dir():
            self.skipTest("T90 r20 diagnostic unavailable")
        result = live.inspect(root)
        self.assertFalse(result["passed"] or result["earned"])
        self.assertEqual((result["revision"], result["phase"], result["stage"]), (2, "wind", "no_owner"))
        self.assertEqual(result["shaft"][-31][0], 4282)
        self.assertEqual(result["edges"][46], [(4676, 1, 2)])
        wind = result["updraft"]
        self.assertEqual(wind["edges"], [(4681, 25, 0, 1, 2)])
        self.assertEqual(wind["last_active"], 4685)
        self.assertEqual((wind["last_world"], wind["first_inside"], wind["ticks_inside"]), (4897, 5270, 3721))
        self.assertEqual((wind["hover_ticks"], wind["first_presses"]), (0, [5300, 5375, 5451]))
        frames = live.host_frames(root)
        old, new = live.Pilot(2), live.Pilot()
        commands = {0: (0, 0)}
        for t in range(3, len(frames), 3):
            commands[t] = (2, old.command(t, frames[t]))
            if t < 5046:
                self.assertEqual(new.command(t, frames[t]), commands[t][1])
        self.assertEqual(commands[5046][1], DOWN | RIGHT | live.JUMP)
        self.assertEqual(new.command(5046, frames[5046]), DOWN | RIGHT)
        polls = live.mailboxes(root, len(frames), complete=True)
        commits = live.relay_samples(root, frames[1]["OWNERS"])
        for seat in live.SEATS:
            peer = live.peer_check(root, seat, frames, {1: ["1", live.MAP]}, commands,
                                   polls, commits, None, None)
            self.assertEqual((peer["through"], peer["samples"], peer["directional"]),
                             (9600, 9596, 1887 if seat == 2 else 0))
        clips = live.changes((t, int(f["KEYS"][9]) >> 16) for t, f in frames.items()
                             if t >= 5046 and int(f["KEYS"][9]) >> 16 in (21, 22, 23))
        self.assertEqual(clips, [(5075, 21), (5106, 22), (5150, 23)])
        movement, = root.glob("*.movement.log")
        ground = [int(r[9]) & 1 for r in live.rows(movement)
                  if r[0] == "MOVE1" and r[2] == "2" and int(r[1]) >= 5300
                  and int(r[5]) & live.JUMP and not int(frames[int(r[1])-1]["KEYS"][1]) & live.JUMP]
        self.assertEqual(ground, [1]*58)
        # Feed the measured grounded run and jump back to the controller.
        # Actual T90 never released in flight here. Model only a key-up
        # acknowledgement on that same arc, not an engine response.
        for t in range(5298, 5328, 3):
            key = new.command(t, frames[t])
            self.assertEqual(bool(key & live.JUMP), t < 5316)
        self.assertFalse(new.repressed)
        released = dict(frames[5328], KEYS=frames[5328]["KEYS"][:])
        released["KEYS"][1] = "0"
        self.assertEqual(new.command(5328, released), live.JUMP)

    def test_release_held_glide_and_supported_retry(self):
        pilot = live.Pilot()
        pilot.phase = "wind"

        def jump(t, p, clip, held):
            f = glide_frame(*p)
            f["KEYS"][1] = str(live.JUMP if held else 0)
            f["KEYS"][9] = str((clip << 16)+1)
            return bool(pilot.command(t, f) & live.JUMP)

        self.assertFalse(jump(60, live.RUN, 215, True))
        self.assertTrue(jump(63, live.RUN, 215, False))
        self.assertTrue(jump(69, live.RUN, 4, True))
        arc = (-100, 203, -31)
        self.assertTrue(jump(81, arc, 7, True))
        self.assertFalse(jump(84, arc, 7, True))
        self.assertFalse(jump(90, arc, 6, False))
        self.assertTrue(jump(93, arc, 6, False))
        for t in range(96, 201, 3):
            self.assertTrue(jump(t, arc, 21 if t < 126 else 22, True))
        self.assertFalse(jump(201, live.RUN, 123, True))
        self.assertTrue(jump(207, live.RUN, 3, False))

    def test_signed_controller_recipients_boxes_and_floor(self):
        from qa.earned_drop import intersections, triangles
        from qa.mask_profiles import levels, nodes
        from world.lum_inventory import actors, Script
        name = "Learn_60/Learn_60.sna"
        if not (live.ROOT/"patched/local.json").exists() or not (levels()/name).exists():
            self.skipTest("Learn_60 unavailable")
        fix = live.read_level(levels(), "Fix.sna")
        word, ptr = live.cage_readers(fix)
        wrapper, ray = word(0x2e4+12), word(ptr(0x2e4+12)+4)+8
        self.assertEqual((wrapper, ray), (0x21515a0, 0x1a22d8))
        nodes(fix, 0x6c6469, (1, 45), (14, 0x199114))  # JustPressed(Jump)
        for address in (0x6c63c5, 0x6b48a5):
            nodes(fix, address, (2, 11), (11, 9), (12, 15))

        data = live.read_level(levels(), name, {name: live.LEVELS[live.MAP]})
        w, p = live.cage_readers(data)
        roster, labels = actors(data)
        by_id = {a.uid: a for a in roster}
        controller = Script(data, by_id[25])
        self.assertEqual(labels[by_id[25].model], "OLP_Vent_Vertical")
        gate = controller.rule(2)
        nodes(data, gate+4*8, (1, 4), (2, 12), (23, ray), (11, 9), (12, 15),
              (0, 8), (0, 1), (1, 75), (12, 28), (0, 8), (4, 76), (12, 8))
        for i, operation in ((22, 84), (45, 85)):
            nodes(data, gate+i*8, (4, operation), (2, 26), (11, 0), (11, 1))
        self.assertEqual(w(controller.buf+4), 8)
        bounds = {}
        for i, uid in enumerate((24, 26, 27, 33, 38, 39, 40, 41)):
            actor = by_id[uid]
            self.assertEqual(labels[actor.model], "SUN_GenWind_Mod")
            so = p(controller.buf+8+4*i)
            self.assertEqual(so, p(actor.std+12))
            s = Script(data, actor)
            self.assertEqual((data[s.buf+98], w(s.buf+20), w(s.buf+24)), (3, wrapper, wrapper))
            nodes(data, s.rule(2)+2*8, (1, 10), (0, 11), (12, 1), (11, 5),
                  (2, 24), (11, 6), (1, 75), (12, 28))
            self.assertEqual(p(s.rule(2)+45*8), s.table+5*12)
            nodes(data, s.rule(6, 2)+27*8, (2, 24), (11, 5), (4, 276), (2, 18), (11, 8), (11, 2))
            nodes(data, s.rule(6, 2)+41*8, (2, 24), (11, 5), (4, 260), (12, 1))
            matrix = p(so+36)
            self.assertEqual(w(matrix), 2)  # translation
            origin = struct.unpack_from("<3f", data, matrix+4)
            geo = p(p(p(p(p(so+4)+20)))+4)  # collSet -> ZDD1
            self.assertEqual((w(geo+44), w(p(geo+16)) & 65535), (0x10002, 8))
            self.assertEqual(w(p(p(p(geo+20)))), 0x10000)  # indexed corners 0,1
            bounds[uid] = [tuple(a+b for a, b in zip(origin, struct.unpack_from("<3f", data, p(geo)+k)))
                           for k in (0, 12)]
        for i, (uid, lo, hi, aim) in enumerate(live.VENTS):
            self.assertTrue(live.inside(aim, i))
            self.assertTrue(live.inside(live.AIMS[i], i))
            for measured, anchor in zip(bounds[uid], (lo, hi)):
                self.assertLess(math.dist(measured, anchor), .001)
        self.assertLess(bounds[26][1][2]-bounds[38][0][2], .18)
        # A continuous approach from the actual T90 wind turn needs no jump.
        faces = list(triangles(data, p, 0x226b4))
        floor = None
        for i in range(321):
            x, y = (a+(b-a)*i/320 for a, b in zip((-71.783287, 187.034409), live.RUN))
            _, face, point = min(intersections(faces, (x, y, -25), (x, y, -40)))
            if floor:
                self.assertLess(math.dist(floor, point), .11)
            floor = point
        self.assertEqual(face, (0x44090, 7))
        self.assertAlmostEqual(floor[2], live.RUN[2], places=2)
        self.assertTrue(live.inside(floor))

    def test_lagged_transfers_assuming_lift_only_in_boxes(self):
        # Sensitivity check through the last vent only. The positive rate
        # is hypothetical; the terminal glide loss is measured in i8r5fr6u.
        for delay, speed in ((1, .081), (3, .082), (6, .079), (9, .078)):
            pilot = live.Pilot(3)
            pilot.phase = "wind"
            x, y, z = live.CORE
            vx = vy = 0.
            sent, key, entered = {}, live.JUMP, []
            for t in range(60, 4500):
                if t % 3 == 0:
                    sent[t+delay] = pilot.command(t, glide_frame(x, y, z))
                    if pilot.phase == "glide":
                        break
                    self.assertTrue(sent[t+delay] & live.JUMP)
                zone = next((i for i in range(len(live.VENTS)) if live.inside((x, y, z), i)), None)
                if zone is not None and (not entered or zone != entered[-1]):
                    entered.append(zone)
                key = sent.get(t, key)
                dx = bool(key & LEFT)-bool(key & RIGHT)
                dy = bool(key & DOWN)-bool(key & UP)
                scale = speed/max(1., math.hypot(dx, dy))
                vx += .14*(dx*scale-vx)
                vy += .14*(dy*scale-vy)
                x, y = x+vx, y+vy
                z += .066 if zone is not None else -1/15
            self.assertEqual(entered, list(range(len(live.VENTS))))
            self.assertEqual(pilot.phase, "glide")


class Upper(unittest.TestCase):
    def test_r22_two_tick_timeout_and_first_changed_command(self):
        root = live.ROOT/"buildlogs/evidence/diagnostic-teensie-7c4y7m3y"
        if not root.is_dir():
            self.skipTest("T97 r22 diagnostic unavailable")
        result = live.inspect(root)
        self.assertFalse(result["passed"] or result["earned"])
        self.assertEqual((result["revision"], result["phase"], result["stage"]), (3, "wind", "no_owner"))
        self.assertEqual(result["high"], (69.0716705, 7722))
        self.assertEqual(result["updraft"]["first_presses"], [5219, 5247, 8040, 8066])
        self.assertEqual(result["updraft"]["zdd_checks"], [0, 725])
        frames = live.host_frames(root)
        old, new = live.Pilot(3), live.Pilot()
        commands, revised = {0: (0, 0)}, {}
        for t in range(3, len(frames), 3):
            commands[t] = 2, old.command(t, frames[t])
            revised[t] = new.command(t, frames[t])
        self.assertEqual(next(t for t, key in revised.items() if key != commands[t][1]), 5331)
        self.assertEqual((commands[5331][1], revised[5331]), (UP | RIGHT | live.JUMP, UP | RIGHT))
        self.assertTrue(all(not revised[t] & live.JUMP for t in range(5331, 7851, 3)))
        self.assertTrue(all(commands[t][1] & live.JUMP for t in range(5244, 8007, 3)))
        self.assertEqual([int(frames[t]["KEYS"][9]) >> 16 for t in (7838, 7839, 7840, 7852)],
                         [22, 22, 23, 8])
        path, = root.glob("*.trace")
        flight = live.flight(root, path, frames, commands)
        self.assertEqual([flight["peers"][s]["samples"] for s in live.SEATS], [9595, 9595, 9593, 9593])
        self.assertEqual(flight["unsampled"][-2:], [(7838, True), (7840, False)])
        self.assertEqual(flight["grapple"], [(1, False)])
        self.assertEqual([(leg["uid"], leg["rise"]) for leg in flight["climbs"]],
                         [(24, 5328), (26, 5788), (27, 6570), (38, 7242)])

    def test_ly_feedback_shaft_recovery_and_hook_window(self):
        root = live.ROOT/"buildlogs/evidence/diagnostic-teensie-ly-xalb1a68"
        if not (root/"handoff.json").exists():
            self.skipTest("T97 Ly continuation unavailable")
        frames = live.host_frames(root)
        pilot = live.Pilot()
        revised = {t: pilot.command(t, frames[t]) for t in range(3, len(frames), 3)}
        self.assertTrue(all(not key & live.FIRE for key in revised.values()))
        self.assertEqual((revised[531], revised[534]), (UP | live.JUMP, UP))
        self.assertEqual(int(frames[546]["KEYS"][9]) >> 16, 8)
        # Respond only to an acknowledged release. Reuse the measured
        # position, yaw, clip and World; these are not new engine frames.
        released = lambda f: dict(f, KEYS=[f["KEYS"][0], str(int(f["KEYS"][1]) & ~live.JUMP),
                                           *f["KEYS"][2:]])
        shaft = live.Pilot()
        for t in range(3, 546, 3):
            shaft.command(t, frames[t])
        self.assertTrue(shaft.command(546, released(frames[546])) & live.JUMP)
        self.assertTrue(revised[2388] & live.JUMP)
        self.assertTrue(all(not revised[t] & live.JUMP for t in range(2391, 2445, 3)))
        self.assertEqual([i for t, phase, i, _ in pilot.reached if phase == "wind" and 7104 <= t < 10842],
                         [1, 2, 3, 4, 5])
        self.assertEqual([i for t, phase, i, _ in pilot.reached if phase == "wind" and 11247 <= t < 11361],
                         [4])
        glide = live.Pilot(4)
        glide.phase, glide.leg = "wind", 5
        shots = [t for t in range(10842, 11046, 3) if glide.command(t, released(frames[t])) & live.FIRE]
        self.assertEqual(shots, [10959, 10962, 10965, 10968])
        self.assertIsNone(glide.swing)

    def test_upper_reversal_with_delay_and_neutral_gap(self):
        # Sensitivity only, not a game simulation. Start inside #38 at
        # the r22 rest pose. Include gravity, the speed cap, attenuation,
        # compass inertia and the two neutral ticks. Assume toggle stays on.
        rates = {38: (33.7173, 18.9), 39: (67.6398, 17.6), 41: (117.905, 21.6)}
        for delay, speed in ((1, .081), (3, .082), (6, .079), (9, .078)):
            pilot = live.Pilot()
            pilot.phase, pilot.leg = "wind", 3
            x, y, z = -106.705719, 203.254196, 65.384
            vx, vy, vz = 0., 0., 4.
            sent, key, entered = {}, 0, {}
            for t in range(7662, 9600):
                if t % 3 == 0:
                    frame = glide_frame(x, y, z)
                    frame["KEYS"][9] = str((22 << 16)+1)
                    sent[t+delay] = pilot.command(t, frame)
                    self.assertFalse(sent[t+delay] & live.JUMP)
                    if pilot.phase == "glide":
                        break
                lift = 0
                for i in range(3, 6):
                    if live.inside((x, y, z), i):
                        uid = live.VENTS[i][0]
                        base, cut = rates[uid]
                        lift = cut/max(z-base, cut)
                        entered.setdefault(uid, z)
                key = sent.get(t, key)
                applied = 0 if t in (7838, 7839) else key
                dx = bool(applied & LEFT)-bool(applied & RIGHT)
                dy = bool(applied & DOWN)-bool(applied & UP)
                scale = speed/max(1., math.hypot(dx, dy))
                vx += .08*(dx*scale-vx)
                vy += .08*(dy*scale-vy)
                vz = min(4, max(-4, vz+lift-25/60))
                x, y, z = x+vx, y+vy, z+vz/60
            self.assertEqual(list(entered), [38, 39, 41])
            self.assertGreater(entered[39], 56)
            self.assertGreater(entered[41], 83)
            self.assertEqual(pilot.phase, "glide")

    def test_recover_from_closed_clip_without_pulsing_at_loop_seams(self):
        pilot = live.Pilot()
        pilot.phase, pilot.leg = "wind", 4
        for t, clip, held, jump in [(7839, 22, 0, False), (7842, 23, 20, False), (7851, 0, 4, False),
                                    (7854, 8, 4, True), (7857, 8, 20, True), (7860, 21, 20, False),
                                    (7890, 0, 4, False), (7893, 22, 4, False)]:
            frame = glide_frame(-98, 199, 61)
            frame["KEYS"][1], frame["KEYS"][9] = str(held), str(clip << 16)
            self.assertEqual(bool(pilot.command(t, frame) & live.JUMP), jump)

    def test_signed_side_entry_arch_and_cage_line(self):
        from qa.earned_drop import intersections, triangles
        from qa.mask_profiles import levels, nodes
        from qa.test_astro_route import clearance
        name = "Learn_60/Learn_60.sna"
        if not (live.ROOT/"patched/local.json").exists() or not (levels()/name).exists():
            self.skipTest("Learn_60 unavailable")
        fix = live.read_level(levels(), "Fix.sna")
        nodes(fix, 0x6b491d, (1, 46), (14, 0x199114), (0, 8), (2, 11), (11, 46), (12, 1))
        data = live.read_level(levels(), name, {name: live.LEVELS[live.MAP]})
        _, p = live.cage_readers(data)
        faces = list(triangles(data, p, 0x224ac))
        self.assertEqual(p(0x224ac+28), 0x223a8)
        for target in (live.LAND, live.FIRING, live.PATH[0], live.DANCE, live.PORTAL):
            x, y = target[:2]
            _, face, q = min(intersections(faces, (x, y, 111), (x, y, 109)))
            self.assertEqual(face[0], 0x3c81c)
            self.assertAlmostEqual(q[2], 110, delta=.15)
        self.assertTrue(list(intersections(faces, (-120, 199, 118), (-128.7, 179, 112))))
        self.assertTrue(list(intersections(faces, (-132, 176, 115), live.CAGE)))
        above = lambda q, h: (*q[:2], h)
        for a, b in ((above(live.ANCHOR, 119), live.FLANK), (live.FLANK, above(live.LAND, 113)),
                     (above(live.LAND, 111.5), above(live.FIRING, 111.5)),
                     (above(live.FIRING, 115), live.CAGE),
                     (above(live.FIRING, 111.5), above(live.PATH[0], 111.5)),
                     (above(live.PATH[0], 111.5), above(live.DANCE, 111.5))):
            self.assertFalse(list(intersections(faces, a, b)))
            for i in range(21):
                pos = tuple(x+(y-x)*i/20 for x, y in zip(a, b))
                self.assertGreater(min(clearance(pos, tri) for _, tri, _ in faces), 1.3)

    def test_only_real_unlock_and_live_anchor_can_request_hook(self):
        f = glide_frame(-108, 207, 120)
        f["KEYS"][9] = str((22 << 16)+1)
        f["KEYS"][5] = "57345"
        f["CELLS"] = ["0"]*45
        anchor = "42,Lums,BNT_grappinable,14,0,0,-119.898,199.224,123.539"
        pilot = live.Pilot(4)
        pilot.phase = "glide"
        for tick, cell, actor, fire in ((60, "0", anchor, False), (63, "64", anchor.replace("14,", "0,"), False),
                                        (66, "64", anchor.replace("119.", "114."), False),
                                        (69, "64", anchor, True)):
            f["CELLS"][34] = cell
            f["WORLD"] = ["12", "12", "1", "0", actor]
            self.assertEqual(bool(pilot.command(tick, f) & live.FIRE), fire)
        f["KEYS"][9] = str((65 << 16)+1)
        f["STATE"][4:] = [-118, 200, 113]
        self.assertFalse(pilot.command(102, f) & live.JUMP)
        f["STATE"][4:] = [-124, 195, 123]
        self.assertTrue(pilot.command(144, f) & live.JUMP)


class Hook(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = live.ROOT/"buildlogs/evidence/diagnostic-teensie-ly-1qpw7l9a"
        if not (root/"handoff.json").exists():
            raise unittest.SkipTest("Revision 4 Ly continuation unavailable")
        cls.frames = live.host_frames(root)

    def test_four_recoveries_on_recorded_feedback(self):
        # Compare responses on the same poses. After the first difference
        # these are proposed commands, not new applications or game states.
        old, new = live.Pilot(4), live.Pilot()
        ticks = range(3, len(self.frames), 3)
        actual = {t: old.command(t, self.frames[t]) for t in ticks}
        proposed = {t: new.command(t, self.frames[t]) for t in ticks}
        self.assertEqual(next(t for t in ticks if actual[t] != proposed[t]), 9330)
        starts = [9264, 11088, 12906, 14733]
        self.assertEqual([t for t in ticks if actual[t] & live.FIRE],
                         [s+i for s in starts for i in range(0, 12, 3)])
        self.assertEqual([t for t in ticks if proposed[t] & live.FIRE],
                         [s+j+i for s in starts for j in (0, 66) for i in range(0, 12, 3)])
        self.assertIsNone(new.swing)
        self.assertIsNone(new.detach)
        self.assertFalse(any(proposed[t] & live.JUMP for t in ticks if t >= 9168))
        turns = [t for t, phase, leg, _ in new.reached if phase == "wind" and leg == 5 and t > 9168]
        self.assertEqual(turns, [9408, 11232, 13050, 14877])
        for t in turns:
            self.assertEqual(proposed[t], DOWN | LEFT)
            self.assertGreater(live.pose(self.frames[t])[1][2], 113)

    def test_no_retry_without_released_recovered_aim_and_observed_fire(self):
        for change in ("unapplied", "held", "jump", "seam", "attack", "locked", "missing", "steep", "yaw"):
            pilot = live.Pilot()
            pilot.phase = "glide"
            for t in range(9264, 9345, 3):
                f = self.frames[t]
                k = f["KEYS"].copy()
                if change == "unapplied":
                    k[1] = str(int(k[1]) & ~live.FIRE)
                if t >= 9330:
                    if change in ("held", "jump"):
                        k[1] = str(live.FIRE if change == "held" else live.JUMP)
                    if change in ("seam", "attack"):
                        k[9] = str(0 if change == "seam" else 210 << 16)
                    if change == "locked":
                        f = dict(f, CELLS=["0"]*45)
                    if change == "missing":
                        f = dict(f, WORLD=f["WORLD"][:4])
                    if change == "steep":
                        f = dict(f, STATE=[*f["STATE"][:6], 118])
                    if change == "yaw":
                        k[5] = "0"
                key = pilot.command(t, dict(f, KEYS=k))
                self.assertEqual(bool(key & live.FIRE), t < 9276, (t, change))
            self.assertFalse(pilot.retried)

    def test_release_requires_applied_shot_and_rising_far_side(self):
        # Response vectors only, retaining the actual unlock and #42.
        for applied in (False, True):
            pilot = live.Pilot()
            pilot.phase = "glide"
            self.assertTrue(pilot.command(9264, self.frames[9264]) & live.FIRE)
            if applied:
                pilot.command(9267, self.frames[9267])

            def sample(t, clip, xyz, held=0):
                f = self.frames[t]
                k = f["KEYS"].copy()
                k[1], k[9] = str(held), str(clip << 16)
                return pilot.command(t, dict(f, KEYS=k, STATE=[*f["STATE"][:4], *xyz]))

            for t, clip, point, held in ((9306, 66, (-112, 204, 121), 0),
                                         (9330, 66, (-120, 199, 114), 0),
                                         (9342, 65, (-118, 195, 123), 0),
                                         (9345, 65, (-124, 195, 122.8), 0),
                                         (9348, 65, (-124, 195, 123), live.JUMP)):
                self.assertFalse(sample(t, clip, point, held) & (live.FIRE | live.JUMP))
            key = sample(9351, 65, (-124, 195, 123.5))
            self.assertEqual(bool(key & live.JUMP), applied)
            if not applied:
                self.assertIsNone(pilot.swing)
                continue
            self.assertEqual((pilot.swing, pilot.detach), (9306, 9351))
            self.assertFalse(sample(9366, 99, (-126, 193, 126), live.JUMP) & live.JUMP)
            self.assertTrue(sample(9387, 100, (-129, 190, 126)) & live.JUMP)
            self.assertFalse(sample(9390, 21, (-129, 190, 126), live.JUMP) & live.JUMP)
            self.assertFalse(sample(9393, 22, (-130, 189, 125)) & live.JUMP)
            self.assertEqual(pilot.aim, live.FLANK)
            sample(9510, 22, live.FLANK)
            self.assertEqual(pilot.aim, live.LAND)
            sample(9570, 22, live.LAND)
            self.assertEqual(pilot.phase, "glide")
            sample(9573, 3, live.LAND)
            self.assertEqual((pilot.phase, pilot.aim), ("cage", live.FIRING))


class Transfer(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        capture(cls.root)

    def reject(self, name, old, new, reason):
        path = self.root/name
        raw = path.read_bytes()
        before = path.read_text()
        self.assertIn(old, before)
        try:
            path.write_text(before.replace(old, new, 1))
            with self.assertRaisesRegex(ValueError, reason):
                live.audit(self.root)
        finally:
            path.write_bytes(raw)

    def test_full_diagnostic_only(self):
        result = live.audit(self.root)
        self.assertTrue(result["diagnostic"])
        self.assertFalse(result["earned"])
        self.assertEqual(result["arrival"], END+1)
        self.assertEqual(result["motion"]["leases"][2], LEASE+2)
        self.assertEqual(result["motion"]["updraft"], (382, 409, 415))
        self.assertEqual([a["uid"] for a in result["motion"]["climbs"]], [24, 26, 27, 38, 39, 41])
        self.assertEqual(result["rescue"]["contacts"][0]["fire"], 571)
        self.assertEqual(result["save"]["checkpoint"], CP)
        self.assertEqual(result["peers"][4]["through"], TICKS)

    def test_wrong_shaft_despite_complete_synthetic_rescue(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture(Path(tmp), single_column=True)
            with self.assertRaisesRegex(ValueError, "shaft approach"):
                live.audit(Path(tmp))
        self.reject("route.json", '"revision": 5', '"revision": 4', "diagnostic manifest")
        self.reject("route.json", '"revision": 5', '"revision": 6', "pilot revision")

    def test_t90_still_replays_and_requires_both_lanes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            capture(root, revision=2)
            self.assertTrue(live.audit(root)["passed"])
            (root/"route.json").write_text(json.dumps(live.manifest(TICKS, "c"*64, 1)))
            with self.assertRaisesRegex(ValueError, "wrong timed command"):
                live.audit(root)
        with tempfile.TemporaryDirectory() as tmp:
            capture(Path(tmp), single_column=True, revision=2)
            with self.assertRaisesRegex(ValueError, "shaft approach"):
                live.audit(Path(tmp))

    def test_t97_still_replays(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture(Path(tmp), revision=3)
            self.assertEqual(live.audit(Path(tmp))["motion"]["updraft"], (382, 409, 418))

    def test_unauthenticated_prefix_is_not_flight_evidence(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            capture(root, unfinished=True)
            result = live.inspect(root)
            self.assertEqual(result["stage"], "no_owner")
            self.assertIn("P2 receipt", result["errors"][0])
            self.assertFalse(result["passed"] or result["earned"])
            self.assertEqual(len(result["flight"]["climbs"]), 6)
            for name, old, new in (("p4.log", "INPUTT 2 0 3", "INPUTT 2 4 3"),
                                   ("a.movement.log", f"MOVE1 471 2 {LEASE+2}", "MOVE1 471 2 2"),
                                   ("native.input.log", "POLL 471 2 157 12", "POLL 471 2 157 13")):
                path = root/name
                original = path.read_bytes()
                self.assertIn(old.encode(), original)
                path.write_bytes(original.replace(old.encode(), new.encode(), 1))
                result = live.inspect(root)
                self.assertNotIn("flight", result)
                self.assertFalse(result["passed"] or result["earned"])
                path.write_bytes(original)

    def test_reject_grounded_upper_passage_or_missing_cage_footing(self):
        path = self.root/"a.movement.log"
        original = path.read_bytes()
        try:
            for start, stop, flag, reason in ((413, 413, "1", "helicopter lift"),
                                              (480, 503, "1", "vent climbs"), (537, 601, "0", "footing")):
                rows = [r.split() for r in original.decode().splitlines()]
                for r in rows:
                    if r[2] == "2" and start <= int(r[1]) <= stop:
                        r[9] = flag
                path.write_text("".join(text(r)+"\n" for r in rows))
                with self.assertRaisesRegex(ValueError, reason):
                    live.audit(self.root)
        finally:
            path.write_bytes(original)

    def test_no_lift_despite_complete_synthetic_rescue(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture(Path(tmp), no_hover=True)
            with self.assertRaisesRegex(ValueError, "helicopter lift"):
                live.audit(Path(tmp))

    def test_controller_watch_is_diagnostic_and_map_scoped(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"source.trace"
            path.with_suffix(".trace.ai").write_text(
                "Learn_60 1 25 1 eCond_Equal 0\nLearn_60 2 25 1 eCond_Equal 0\n"
                "Learn_60 3 25 1 eCond_Equal 1\nLearn_60 3 25 1 eProc_ActivateObject -1\n"
                "Learn_60 4 24 1 eCond_CollidePersoZDDNoWithPerso 1\n"
                "Learn_60 4 24 2 eProc_SetMechanicStreamSpeed -1\n")
            frames = {t: glide_frame(-100, 203, -30) for t in range(1, 5)}
            frames[2]["KEYS"][9] = str((22 << 16)+1)
            report = dict(revision=3, updraft={})
            visit = dict(applied=[], releases=[], rows=[])
            with patch.object(live.boat_exit, "visit", return_value=visit), \
                    self.assertRaisesRegex(ValueError, "P2 receipt"):
                live.native(path, 4, report, frames)
            self.assertEqual(report["stage"], "no_owner")
            self.assertEqual(report["updraft"]["gate_checks"], [2, 1])
            self.assertEqual(report["updraft"]["gate_during_hover"], [1, 0])
            self.assertEqual(report["updraft"]["zdd_checks"], [0, 1])
            self.assertEqual(report["updraft"]["stream_speed"], 1)
            with self.assertRaisesRegex(ValueError, "Foreign actor"):
                live.watched(path, live.MAP, 4, 2)
            path.with_suffix(".trace.ai").write_text("Learn_60 1 42 1 eFunc_DistanceToPerso -1\n")
            self.assertEqual(live.watched(path, live.MAP, 4, 5), [(1, 42, 1, live.DIST, -1)])
            with self.assertRaisesRegex(ValueError, "Foreign actor"):
                live.watched(path, live.MAP, 4, 4)
            path.with_suffix(".trace.ai").write_text("Raycap 1 42 1 eCond_Equal 0\n")
            with self.assertRaisesRegex(ValueError, "Foreign actor"):
                live.watched(path, live.TARGET, 4, 5)

    def test_socket_private_life_and_neutral_companions(self):
        raw = (self.root/"p2.log").read_text().splitlines()
        lines = [s for s in raw if s.startswith("LEVEL 1 ") or s.split()[1] == "60"
                 and s.split()[0] in live.SHARED | {"CELLS"}]
        for seat in (2, 3):
            writer = Mock(drain=AsyncMock())
            peer = SimpleNamespace(slot=seat, seq=0, writer=writer,
                                   _line=AsyncMock(side_effect=[(s+"\n").encode() for s in lines]+[b""]))
            with tempfile.TemporaryDirectory() as tmp:
                asyncio.run(live.stream(peer, Path(tmp), Path(tmp), dict(ticks=90, revision=live.REVISION)))
            key = live.steer(live.SPAWN, live.TUNNEL[0]) if seat == 2 else 0
            self.assertEqual(writer.write.call_args.args[0], f"INPUTT 2 {key} 60 16385\n".encode())

    def test_no_owner_keeps_route_diagnostics(self):
        self.reject("a.trace.ai", "TEENSIE_OWNER 2", "TEENSIE_OWNER 3", "receipt")
        path = self.root/"a.trace.ai"
        raw = path.read_bytes()
        try:
            path.write_bytes(b"")
            result = live.inspect(self.root)
            self.assertFalse(result["passed"] or result["earned"])
            self.assertEqual(result["stage"], "no_owner")
            self.assertLess(result["closest"][46][0], 2)
        finally:
            path.write_bytes(raw)

    def test_physical_rescue(self):
        self.reject("a.interaction.log", "43 2 4 2 1", "43 2 4 0 1", "Unowned")
        self.reject("a.impact.log", "CREAD 10 2", "CREAD 10 3", "collider")
        self.reject("shot.log", f"0 2 {LEASE+2}", "0 2 2", "projectile")
        self.reject("a.interaction.log", "848 0 32768", "848 0 16384", "World award")
        self.reject("a.life.log", "603 CAGE", "603 TEST", "legitimate")
        self.reject("a.trace", "43 14 18 0 3 7", "43 14 18 0 3 8", "edge|break")

    def test_retirement_must_match_native_contact_and_ledger(self):
        cp = live.checkpoints
        ledger = seal(cp.HEADER.pack(b"OSL1", b"Learn_60", 3, 0, 1, -1, 1)+cp.ENTRY.pack(43, 14, 18))
        frames = {t: {"CREDIT": [0, int(t >= 2), -1]} for t in (1, 2, 3)}
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"source.trace"
            contact = path.with_suffix(".credit.log")
            contact.write_text("CONTACT Learn_60 2 43 2 2 1 0 1 -1\n")
            live.credits(path, frames, 3, 2, ledger)
            with self.assertRaisesRegex(ValueError, "ledger"):
                live.credits(path, frames, 3, 2, None)
            with self.assertRaisesRegex(ValueError, "contact"):
                live.credits(path, frames, 3, 3, ledger)
            contact.unlink()
            with self.assertRaisesRegex(ValueError, "CREDIT"):
                live.credits(path, frames, 3, 2, ledger)

    def test_dance_and_dispatch(self):
        for old, new, why in [
                ("eCond_CollisionWP 1", "eCond_CollisionWP 0", "CollisionWP"),
                ("eCond_CollideWithGround 1", "eCond_CollideWithGround 0", "TEENSIE_LOCK"),
                ("eCond_CheckActionEnd 1", "eCond_CheckActionEnd 0", "completion"),
                ("700 46 1 eCond_CheckActionEnd 0", "700 46 1 eProc_ChangeOneCustomBit -1", "completion"),
                ("TEENSIE_RELEASE 2", "TEENSIE_RELEASE 1", "receipt"),
                ("TEENSIE_D1 2", "TEENSIE_D1 3", "receipt"),
                ("PORTAL_RANGE_SEAT 2", "PORTAL_RANGE_SEAT 1", "receipt"),
                ("eCond_Greater 0", "eCond_Greater 1", "Greater"),
                ("eFunc_DistanceToPersoCenter", "eFunc_DistanceToPerso", "Center"),
                ("PORTAL_CENTER_SEAT 2", "PORTAL_CENTER_SEAT 4", "receipt"),
                ("eProc_ZoomPerso", "eProc_ChangeAction", "Zoom"),
                ("891 47 2 eCond_IsTimeElapsed 1", "891 47 2 eCond_IsTimeElapsed 0", "Elapsed"),
                ("891 47 2 eProc_ChangeOneCustomBit", "891 47 2 eProc_ChangeAction", "CustomBit"),
                ("eFunc_GetHitPoints", "eFunc_GetHitPointsMax", "HitPoints"),
                ("891 47 2 eCond_Equal 0", "891 47 2 eCond_Equal 1", "Equal"),
                ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave", "receipt")]:
            with self.subTest(old=old):
                self.reject("a.trace.ai", old, new, why)
        self.reject("a.trace", "EXIT raycap 0", "EXIT raycap 1", "terminal group|EXIT")
        self.reject("a.trace", "47 18 24 0 2 3", "47 18 24 0 2 7", "portal path")

    def test_ownership_and_wire(self):
        self.reject("p1.log", "DRIVERS 1 15 11 12", "DRIVERS 1 15 11 19", "binding")
        self.reject("a.movement.log", f"MOVE1 800 2 {LEASE+2}", "MOVE1 800 2 2", "lease")
        self.reject("a.heading.log", "16385 0 1", "16385 1 0", "heading")
        self.reject("p3.log", "INPUTT 2 0 3", "INPUTT 2 1 3", "command")
        self.reject("native.input.log", "POLL 601 2 201 12", "POLL 601 2 201 13", "sample")
        self.reject("relay.input.log", "RECV 3 1", "RECV 3 1 11 999 1 3 3 OK\n"
                    "COMMIT 3 1 11 999 1 3 11 OK\nRECV 3 1", "Unsent")
        self.reject("host.world.log", str((164 << 16)+55), "1", "dance")
        self.reject("p4.log", "LEVEL 892 Raycap", "LEVEL 892 Mapmonde", "LEVEL")

    def test_consistent_but_unsaved_p2_hp(self):
        # Even internally consistent native rows and visible H/C cannot
        # substitute for the dispatch writing H into P2's restart byte.
        _, block = live.health_handoff.decode((self.root/"checkpoint-state.exit").read_bytes(), "Raycap", END)
        p2 = (*block.rows[1][:4], 3)
        unsaved = replace(block, rows=(block.rows[0], p2, *block.rows[2:]))
        frames = live.host_frames(self.root)
        with tempfile.TemporaryDirectory() as tmp:
            lines = (self.root/"survey.log").read_text().splitlines()
            for i, line in enumerate(lines):
                if " 2 12 " in line and " 603 " not in line:
                    lines[i] = line.rsplit(" ", 1)[0]+" 3"
            (Path(tmp)/"survey.log").write_text("\n".join(lines)+"\n")
            with self.assertRaisesRegex(ValueError, "restart HP"):
                live.health_receipts(Path(tmp), frames, END, EPOCH, {}, {CP: block, END: unsaved}, {CP})

    def test_save_and_arrival(self):
        self.reject("route.json", '"direct"', '"earned"', "diagnostic manifest")
        self.reject("transition-entry.txt", "220 1 7", "220 0 7", "220")
        self.reject("checkpoint.log", " CAGE", " TEST", "forced")
        self.reject("survey.log", f"891 2 12 {LEASE+2}", "891 2 12 2", "health exit")
        self.reject("survey.log", "ENTRY Raycap 0 2", "ENTRY Raycap 1 2", "early health")
        self.reject("launch.log", str(EPOCH), "7", "epoch")
        self.reject("final/entry-update.log", "APPLIED 1", "APPLIED 0", "application")
        self.reject("b.trace", "52 Raycap 12", "51 Raycap 12", "opening")
        self.reject("final/checkpoint.log", "ENTRY Raycap", "RESTORE Raycap", "PLAYER")
        for suffix in ("*.earned", "*.entry.reserve", "final/checkpoint-state.entry"):
            path, = self.root.glob(suffix)
            data = path.read_bytes()
            try:
                path.write_bytes(data[:-1])
                self.assertFalse(live.inspect(self.root)["passed"])
            finally:
                path.write_bytes(data)


if __name__ == "__main__":
    unittest.main()
