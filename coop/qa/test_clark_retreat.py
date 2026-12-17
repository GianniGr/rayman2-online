"""Offline only: synthetic two-engine journals, real campaign/OSP2 seals."""
import asyncio
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import clark_retreat as probe


MAP, HUB = "Rodeo_40", "Mapmonde"
END, COUNT = 960, 1020
VEHICLE = "34 16 22 2 1 1 14 -2182 -18015 -8033 0 32767 0 -32767 0 0 0 12 30"
THX = "103,Gen_Cinematique,OLD_THX,78,0,0,-1644,-18318,-8055"


def write(path, lines):
    path.write_bytes(("\n".join(lines)+"\n").encode("ascii"))


def seal(root):
    meta = dict(version=1, mode="diagnostic-start", ticks=COUNT, retail=probe.HASHES,
                host="b"*64, rules=probe.digest(probe.RULES), files=probe.inventory(root))
    (root/"handoff.json").write_text(json.dumps(meta))


def campaign(root, entry, keys):
    (root/probe.DIAGNOSTIC).write_text("offline fixture")
    game = Campaign(root/"campaign.json", [MAP, HUB], MAP, dedicated=True)
    (root/"before").mkdir()
    probe.copy_campaign(root, root/"before")
    raw = world_snapshot(HUB, END, player=True, keys=keys)
    game.advance(HUB, entry, prepare=Progress.prepare_transfer(raw))
    for kind in ("entry", "exit"):
        (root/f"checkpoint-state.{kind}").write_bytes(raw)
    write(root/"exit-proof.txt", ["960 Rodeo_40 mapmonde 0"])
    write(root/"transition.txt", ["960 mapmonde"])
    write(root/"transition-entry.txt", ["960 60 1 0"])
    write(root/"host.log", ["CAMPAIGN 1 Rodeo_40 1", "Changing level Rodeo_40 -> Mapmonde",
                            "CAMPAIGN 2 Mapmonde 961", "Session complete"])
    write(root/"maps.txt", ["1 Rodeo_40", "961 Mapmonde"])
    write(root/"checkpoint.log", ["ENTRY Mapmonde PLAYER"])
    old = " ".join(map(str, world_padding()))
    new = " ".join(map(str, probe.values(raw)[7:]))
    write(root/"entry-update.log", ["ENTRY Mapmonde", "FLAGS 1 0 0 0 0 0 0 0", "CELLS 1 "+old,
                                   "APPLIED 1", "FLAGS 2 0 0 0 0 0 0 0", "CELLS 2 "+new])
    return old, new


def script(root, release):
    for prefix, base, stop, name in (("a", 0, END, MAP), ("b", END, COUNT, HUB)):
        write(root/f"{prefix}.interaction.log", [f"LEVEL {t} {t-base} {name}" for t in range(base+1, stop+1)])
    write(root/"b.trace", ["VISIT 1 Mapmonde", "EDGE 2 Mapmonde 12 2 11 0 1 2"])
    trace = ["VISIT 1 Rodeo_40", "EDGE 9 Rodeo_40 36 17 23 0 4 2", "ENTRY 9 BEGIN 36",
             "EDGE 118 Rodeo_40 1 0 0 1 14 4", "ENTRY 118 END 36",
             "EDGE 180 Rodeo_40 34 16 22 0 5 11", "EDGE 186 Rodeo_40 34 16 22 0 11 18",
             "EDGE 187 Rodeo_40 34 16 22 0 18 6", "EDGE 727 Rodeo_40 34 16 22 0 6 7",
             "EDGE 819 Rodeo_40 101 13 18 0 1 3", "EDGE 825 Rodeo_40 101 13 18 0 3 5",
             "EDGE 830 Rodeo_40 101 13 18 0 5 4", "EDGE 840 Rodeo_40 101 13 18 0 4 2",
             "PLACED 841 15 15", "EDGE 843 Rodeo_40 109 41 53 0 1 2",
             "EDGE 845 Rodeo_40 103 37 49 0 1 6", "EDGE 845 Rodeo_40 102 37 48 0 1 2",
             "EDGE 845 Rodeo_40 106 38 50 0 1 2", "EDGE 845 Rodeo_40 107 39 51 0 1 2",
             "EDGE 850 Rodeo_40 103 37 49 0 6 4", "AUTO 850 SCENE 103 1"]
    ai = []

    def calls(t, actor, rule, *nodes):
        for node in nodes:
            name, _, result = node.partition(":")
            ai.append(f"Rodeo_40 {t} {actor} {rule} {name} {result or '-1'}")

    calls(186, 34, 1, "eProc_SetMainActor")
    calls(727, 34, 2, "eCond_JustPressedBut:1", "eProc_SetMainActor")
    calls(825, 101, 1, "eFunc_DistanceToPerso", "eCond_Lesser:1", "PORTAL_RANGE_SEAT:1")
    calls(830, 101, 1, "eFunc_GenerateObject", "eCond_Alw_IsMine:1")
    calls(840, 101, 1, "eCond_Alw_IsMine:1", "eCond_Equal:1")
    calls(841, 101, 1, "eProc_SetUsedExitIdentifier")
    calls(841, 101, 10, "eCond_Equal:1", "eProc_ChangeMap")
    calls(844, 109, 1, "eFunc_GetBooleanInArray")
    calls(844, 109, 5, "eCond_IsValidObject:1", "eProc_ChangeOneCustomBit")
    calls(844, 109, 6, "eProc_KillPerso")
    calls(850, 103, 1, "eCond_IsCustomBitSet:1")
    mail = ["eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax"]
    for t in range(850, release):
        calls(t, 103, 2, "eCond_JustPressedBut:0")
    for i in range(12):
        t = 860+7*i
        trace.extend([f"EDGE {t} Rodeo_40 102 37 48 0 2 3", f"EDGE {t+5} Rodeo_40 102 37 48 0 3 2"])
        calls(t, 102, 1, *mail, "eProc_ChangeMyComport", "eFunc_TextAffiche")
        if 4 <= i < 9:
            calls(t+1, 102, 2, "eCond_Different:1", *(["eCond_Equal:0"]*4), "eCond_Equal:1")
            calls(t+2, 102, 1, "eCond_PressedBut:1")
            calls(t+3, 102, 2, "eCond_Different:1", *(["eCond_Equal:0"]*3), "eCond_Equal:1",
                  "eProc_ChangeOneCustomBit")
            calls(t+4, 103, 3, "eCond_IsCustomBitSet:1", "eProc_ChangeOneCustomBit")
        calls(t+5, 102, 2, "eCond_Different:1", "eCond_Equal:1", "eProc_ChangeMyComport")
    calls(959, 103, 3, "eProc_SetHitPointsMax")
    if release <= END:
        trace.extend(["EDGE 959 Rodeo_40 103 37 49 0 4 2", "AUTO 959 END_SCENE 103 1"])
        calls(959, 103, 1, "eProc_SetBooleanInArray")
    calls(960, 107, 1, *mail, *(["eCond_Equal:0"]*22), "eCond_Equal:1", "eCond_IsValidObject:1",
          "eProc_ActivateObject", "eProc_SetHitPointsInit", "eFunc_GetHitPoints",
          "eProc_SetUsedExitIdentifier", "eProc_SetBooleanInArray", "eProc_ChangeMap")
    write(root/"a.trace", trace+["BOUNDARY 960 EXIT mapmonde 0"])
    write(root/"a.trace.ai", sorted(ai, key=lambda s: int(s.split()[1])))


def fixture(root, *, release=961, entry=(60, 1, 0), keys=(1101,)):
    old, new = campaign(root, entry, keys)
    script(root, release)
    write(root/"accepted.log", [f"ACCEPT {850+i} {850+i} 1 {i} {i} {i}" for i in range(1, 5)])
    write(root/"approval.txt", ["889 1 Rodeo_40 15"])
    host, relay, native = [], [], []
    peers = {i: [f"ID {i}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 15", "GENERATIONS 1 2 3 4",
                 "HEADING 1", "LEVEL 1 Rodeo_40"] for i in range(1, 5)}

    def command(t):
        return 16 if t == 726 else 4 if 156 <= t < 825 else 0

    # Compressed travel, for continuity checks only. This is not a map simulation.
    points = [(1, probe.SPAWN), (186, (-2182, -18015, -8033)),
              (727, (-1692, -18196, -8038)), (825, (-1632, -18220, -8045))]
    positions = {}
    for (a, p), (b, q) in zip(points, points[1:]):
        for t in range(a, b):
            positions[t] = " ".join(f"{x+(y-x)*(t-a)/(b-a):.3f}" for x, y in zip(p, q))

    for t in range(1, COUNT+1):
        hub = t > END
        source = (t-1)//3*3
        seq = 1+source//3 if source and source != END else 0
        key = command(source)
        health, cap = (0, 0) if hub else (12, 30)
        pos = positions.get(t, "-1632 -18220 -8045" if t < 841 else "-1643 -18275 -8050")
        actors = "12,World,LevelMapmonde,78,0,0,0,0,0" if hub else THX
        common = [] if t == END else [f"FLAGS {t} 0 0 0 0 0 0 0", f"CELLS {t} {new if t>=release else old}"]
        common += [f"MAXHP {t} {cap} {cap}", f"SCENE {t} {int(850<=t<release)}", f"EGATE {t} 0",
                   f"EXTRA {t} 12 {pos} {health} {cap} {pos} {health} {cap}", f"KEYS {t} {key}"+" 0"*11]
        riding = 186 < t <= 727
        vehicle = [f"VEHICLE {t} "+VEHICLE.replace("-2182 -18015 -8033", pos)] if riding else []
        if t == 186:
            vehicle = [f"VEHICLE {t} "+VEHICLE.replace("2 1 1 14 ", "1 0 0 0 ")]
        pair = [f"STATE {t} {pos} 1 {pos}", f"WORLD {t} {health} {health} 1 0 {actors}"]
        samples = " ".join("0 0" if riding and i > 1 else f"{i if seq else 0} {seq}" for i in peers)
        host.extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} 1 2 3 4", *vehicle,
                     f"SAMPLES {t} {samples}", *pair])
        for i, peer in peers.items():
            if t == END+1:
                peer.append("LEVEL 961 Mapmonde 60 1 0")
            sample = 0 if riding and i > 1 else seq
            peer.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", *vehicle, f"SAMPLE {t} {sample}", *pair])
            if t == 850+i:
                peer.append(f"SKIP {t} 1")
            if seq:
                native.append(f"POLL {t} {i} {seq} {i} {key if i==1 else 0} 0 OK 0")
            if t % 3 == 0 and t < COUNT:
                mask = command(t) if i == 1 else 0
                n = 1+t//3
                peer.append(f"INPUTT {n} {mask} {t} 16385")
                if t != END:
                    relay.extend([f"RECV {t} {i} {i} {n} {mask} {t} {t} OK",
                                  f"COMMIT {t} {i} {i} {n} {mask} {t} {i} OK"])
            if 850 <= t <= 854:
                peer.append(f"VOTE {t} 1 15 {2**(t-850)-1}")
            if t == END and release > END:
                peer.append("VOTE 960 1 15 0")
        native.append(f"FRAME {t} {t}")
    for i, lines in peers.items():
        write(root/f"p{i}.log", lines)
    write(root/"session.world.log", host)
    write(root/"native.input.log", native)
    write(root/"relay.input.log", relay)
    seal(root)


class Clark(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def test_pilot(self):
        pilot = probe.Pilot()
        f = dict(STATE=[*probe.SPAWN, 1, 0, 0, 0], EXTRA="12 0 0 0 12 30 0 0 0 12 30".split(),
                 SCENE=["0"], EGATE=["0"], LIFE=["0"], WORLD=["12", "12", "0", "0"], MAXHP=["30", "30"])
        self.assertEqual(pilot.command(100, f), 0)
        self.assertEqual(pilot.command(156, f), 4)
        f["STATE"][:3] = [-2195, -18011, -8033]
        f["WORLD"].append("34,obus,MIC_Obus_Comple,14,0,0,-2182,-18015,-8033")
        pilot.command(300, f)
        self.assertEqual(pilot.phase, "kite")
        self.assertTrue(pilot.command(705, f) & 4)
        f["VEHICLE"] = VEHICLE.split()
        self.assertEqual(pilot.command(720, f), 4)
        for t, (x, y) in enumerate(probe.COURSE, 1):
            f["STATE"][:2] = [x, y-18000]
            mask = pilot.command(720+30*t, f)
        self.assertTrue(mask & 16)
        del f["VEHICLE"]
        f["STATE"][:3] = [-1621, -18222, -8045]
        self.assertEqual(pilot.command(2001, f), 0)
        f["STATE"][:3] = [-1642, -18275, -8055]
        self.assertEqual(pilot.command(2004, f), 1)
        f["SCENE"] = ["1"]
        self.assertEqual(pilot.command(2007, f), 0)

    def test_stream_ballot_after_complete_world(self):
        for i in range(1, 5):
            peer = Mock(slot=i, seq=0)
            peer.writer.drain = AsyncMock()
            status = f"VOTE 250 1 15 {2**(i-1)-1}"
            lines = ["LEVEL 1 Rodeo_40", status]
            for t in (251, 252, 253):
                actor = THX if t > 251 else THX.replace("103,", "104,")
                lines.extend([f"LIFE {t} 0 0", f"SCENE {t} 1", f"ACTIVE {t} 15",
                              f"KEYS {t} 0 0 0 0", f"CELLS {t}"+" 0"*45, f"WORLD {t} 12 12 1 0 {actor}"])
            peer._line = AsyncMock(side_effect=[(s+"\n").encode() for s in lines]+[b""])
            asyncio.run(probe.stream(peer, self.root, COUNT))
            self.assertEqual([c.args[0] for c in peer.writer.write.call_args_list[1:]],
                             [b"INPUTT 1 0 0\n", b"SKIP 252 1\n", b"INPUTT 2 0 252 16385\n"])

    def test_both_release_orders(self):
        for end in (959, 961):
            root = self.root/str(end)
            root.mkdir()
            fixture(root, release=end)
            result = probe.audit(root)
            self.assertEqual(result["answers"], [890, 897, 904, 911, 918])
            self.assertEqual(result["votes"], [850, 851, 852, 853, 854])
            self.assertEqual((result["entry"], result["arrival"], result["earned"]), ((60, 1, 0), 961, False))

    def test_wrong_committed_data(self):
        for i, options in enumerate((dict(entry=(62, 1, 0)), dict(entry=(60, 1, 1)),
                                     dict(keys=()), dict(keys=(1101, 1123)), dict(keys=(1102,)))):
            root = self.root/str(i)
            root.mkdir()
            fixture(root, **options)
            with self.subTest(options=options), self.assertRaisesRegex(ValueError, "committed|quest"):
                probe.audit(root)

    def test_resealed_mutations(self):
        fixture(self.root)
        for name, old, new, error in (
                ("a.trace", "103 37 49 0 6 4", "103 37 48 0 6 4", "Wrong actor"),
                ("a.trace", "PLACED 841 15 15", "PLACED 841 15 7", "placement"),
                ("a.trace", "34 16 22 0 6 7", "34 16 22 0 6 12", "jump"),
                ("a.trace", "EXIT mapmonde", "EXIT rodeo_60", "retreat"),
                ("a.trace.ai", "PORTAL_RANGE_SEAT 1", "PORTAL_RANGE_SEAT 2", "Unowned"),
                ("a.trace.ai", "109 5 eProc_Change", "109 4 eProc_Change", "selector"),
                ("a.trace.ai", "JustPressedBut 0", "JustPressedBut 1", "skip"),
                ("a.trace.ai", "890 102 1 eCond_PressedBut 1", "890 102 1 eCond_PressedBut 0", "five"),
                ("a.trace.ai", "890 102 1 eCond_PressedBut 1", "890 105 1 eCond_PressedBut 1", "Return"),
                ("a.trace.ai", "892 103 3 eCond_IsCustomBitSet 1", "892 103 3 eCond_IsCustomBitSet 0", "acknowledgment"),
                ("a.trace.ai", "959 103 3 eProc_SetHitPointsMax", "959 103 3 eProc_GetHitPointsMax", "signal"),
                ("a.trace.ai", "960 107 1 eCond_Equal 0", "960 107 1 eCond_Equal 1", "signal 99"),
                ("a.trace.ai", "107 1 eProc_ChangeMap", "101 1 eProc_ChangeMap", "requester"),
                ("a.trace.ai", "107 1 eProc_SetBooleanInArray", "107 1 eProc_GetBooleanInArray", "signal 99"),
                ("transition-entry.txt", "60 1 0", "60 0 0", "transition-entry"),
                ("entry-update.log", "APPLIED 1", "APPLIED 0", "Unapplied"),
                ("checkpoint.log", "PLAYER", "RESTORE", "restore"),
                ("session.world.log", "CELLS 1 "+" ".join(map(str, world_padding())),
                 "CELLS 1 "+" ".join(str(4096 if i == 34 else v) for i, v in enumerate(world_padding())), "progress"),
                ("session.world.log", "STATE 500 -", "STATE 500 ", "Discontinuous"),
                ("p3.log", "SKIP 853 1", "SKIP 853 2", "vote"),
                ("p4.log", "VOTE 854 1 15 15", "VOTE 854 1 15 7", "vote"),
                ("p1.log", "LEVEL 961 Mapmonde 60", "LEVEL 961 Mapmonde 62", "LEVEL"),
                ("p2.log", "WORLD 961 0 0", "WORLD 961 0 1", "WORLD"),
                ("native.input.log", "POLL 157 1 53 1 4", "POLL 157 1 53 1 0", "input"),
                ("accepted.log", "854 854 1 4 4 4", "854 854 1 4 3 4", "ballot"),
                ("approval.txt", "889 1", "890 1", "approval")):
            path = self.root/name
            raw = path.read_bytes()
            with self.subTest(name=name, old=old):
                self.assertIn(old.encode(), raw)
                try:
                    path.write_bytes(raw.replace(old.encode(), new.encode(), 1))
                    seal(self.root)
                    with self.assertRaisesRegex(ValueError, error):
                        probe.audit(self.root)
                finally:
                    path.write_bytes(raw)


if __name__ == "__main__":
    unittest.main()
