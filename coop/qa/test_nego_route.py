"""Offline synthetic journals only. python -B -m unittest qa.test_nego_route"""
import asyncio
from contextlib import contextmanager
from io import StringIO
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, AsyncMock

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import nego_route as probe


END = 64
FRAMES = END+60
MAP = "Nego_10"
HUB = "Mapmonde"


def entry(root, *, door=10, keys=(), repeat=False):
    game = Campaign(root/"campaign.json", [HUB, MAP], HUB, dedicated=True)
    data = world_snapshot(MAP, 300, player=True, keys=keys, boolean=int(repeat))
    game.advance(MAP, (0, door, 0), prepare=Progress.prepare_transfer(data))
    return game, data


def seal(root):
    meta = dict(version=1, mode="from-entry", frames=FRAMES, vote_at=20,
                retail=probe.HASHES, host="a"*64, rules=probe.digest(probe.RULES),
                files=probe.inventory(root))
    (root/"handoff.json").write_text(json.dumps(meta))


def fixture(root):
    """A first visit to the Water door with an unrelated prior unlock."""
    (root/probe.DIAGNOSTIC).write_text("fixture")
    game, initial = entry(root, keys=(1010,))
    (root/"before").mkdir()
    probe.copy_campaign(root, root/"before")
    (root/"before/checkpoint-state.entry").write_bytes(initial)
    saved = world_snapshot(HUB, END, player=True, keys=(1010,), boolean=1)
    game.advance(HUB, (160, 1, 0), prepare=Progress.prepare_transfer(saved))
    for kind in ("entry", "exit"):
        (root/f"checkpoint-state.{kind}").write_bytes(saved)
    (root/"exit-proof.txt").write_text("64 Nego_10 mapmonde 0\n")
    (root/"transition.txt").write_text("64 mapmonde\n")
    (root/"transition-entry.txt").write_text("64 160 1 0\n")
    (root/"host.log").write_text("CAMPAIGN 2 Nego_10 1\nChanging level Nego_10 -> Mapmonde\n"
                                 "CAMPAIGN 3 Mapmonde 65\nSession complete\n")
    (root/"checkpoint.log").write_text("ENTRY Nego_10 PLAYER\nENTRY Mapmonde PLAYER\n")
    cells = " ".join(map(str, probe.values(initial)[7:]))
    (root/"entry-update.log").write_text("".join(
        f"ENTRY {name}\nFLAGS 1 0 0 0 0 0 0 0\nCELLS 1 {cells}\nAPPLIED 1\n"
        f"FLAGS 2 0 {flag} 0 0 0 0 0\nCELLS 2 {cells}\n" for flag, name in enumerate((MAP, HUB))))
    for prefix, base, stop, name in (("a", 0, END, MAP), ("b", END, FRAMES, HUB)):
        (root/f"{prefix}.interaction.log").write_text("".join(
            f"LEVEL {t} {t-base} {name}\n" for t in range(base+1, stop+1)))
    (root/"b.trace").write_text("VISIT 1 Mapmonde\nEDGE 2 Mapmonde 12 2 11 0 1 2\n")
    trace = ["VISIT 1 nego_10", "EDGE 1 nego_10 1 0 0 1 1 14", "EDGE 2 nego_10 12 10 11 0 1 4",
             "EDGE 2 nego_10 13 11 12 0 1 2", "EDGE 2 nego_10 22 15 17 0 1 2",
             *(f"EDGE 2 nego_10 {i} 12 13 0 1 2" for i in (14, 20, 23, 24)),
             "EDGE 4 nego_10 18 12 14 0 1 6", "EDGE 6 nego_10 18 12 14 0 6 4", "AUTO 6 SCENE 18 1"]
    ai = []

    def calls(t, actor, rule, *nodes):
        for node in nodes:
            name, _, result = node.partition(":")
            ai.append(f"nego_10 {t} {actor} {rule} {name} {result or '-1'}")

    for a in range(10, 50, 5):
        trace.extend([f"EDGE {a} nego_10 24 12 13 0 2 3", f"EDGE {a+2} nego_10 24 12 13 0 3 2"])
        calls(a, 24, 1, "eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax",
              "eCond_Equal:1", "eProc_ChangeMyComport")
        for t in range(a, a+3):
            calls(t, 24, 1, "eCond_IsNullVector:1", "eFunc_TextAffiche")
            if t == a+2:
                calls(t, 24, 2, "eCond_Different:1", "eCond_Equal:1", "eProc_ChangeMyComport")
            else:
                calls(t, 24, 2, "eCond_Different:0")
    (root/"a.trace").write_text("\n".join(trace+["BOUNDARY 64 EXIT mapmonde 0"])+"\n")
    for t in range(7, END+1):
        calls(t, 18, 2, f"eCond_JustPressedBut:{int(t == 25)}")
    count = ["eFunc_GetNumberOfBooleanInArray"]*2+["eProc_GetUsedExitIdentifier"]
    mail = ["eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax"]
    tests = ["eCond_Equal:0"]*3+["eCond_Equal:1"]
    calls(4, 12, 1, "eFunc_DistanceToPerso", "eCond_Lesser:1", *count, *tests, "eCond_Lesser:1")
    for t, misses in ((25, 3), (64, 13)):
        calls(t, 13, 1, *mail, *(["eCond_Equal:0"]*misses), "eCond_Equal:1", *count, *tests,
              "eCond_GreaterOrEqual:0", "eProc_IntToText", "eCond_Equal:0",
              "eProc_FormateTexte", "eProc_FormateTexte")
    calls(64, 13, 1, "eProc_KillPerso")
    calls(64, 22, 1, *mail, *(["eCond_Equal:0"]*16), "eCond_Equal:1", "eProc_SetHitPointsInit",
          "eFunc_GetHitPoints", *tests, "eProc_SetUsedExitIdentifier", "eFunc_GetBooleanInArray",
          "eProc_ChangeMap")
    ai.sort(key=lambda line: int(line.split()[1]))
    (root/"a.trace.ai").write_text("\n".join(ai)+"\n")
    wire, host = [], []
    for t in range(1, FRAMES+1):
        if t in (1, 65):
            wire.append("LEVEL 1 Nego_10 0 10 0" if t == 1 else "LEVEL 65 Mapmonde 160 1 0")
        state = [] if t == END else [f"FLAGS {t} 0 {int(t>END)} 0 0 0 0 0", f"CELLS {t} {cells}"]
        hp, cap = (12, 30) if t <= END else (0, 0)
        actors = "0 0" if t <= END else "1 0 12,World,LevelMapmonde,78,0,0,0,0,0"
        common = [*state, f"MAXHP {t} {cap} {cap}", f"SCENE {t} {int(6<=t<=END)}", f"EGATE {t} 0",
                  f"EXTRA {t} 12 1 2 3 {hp} {cap} 1 2 3 {hp} {cap}", f"KEYS {t} 0 0 0 0"]
        pair = [f"STATE {t} 1 2 3 1 1 2 3", f"WORLD {t} {hp} {hp} {actors}"]
        host.extend([f"LIFE {t} 0 0 0 0 0", *common, f"OWNERS {t} 1 2 3 4", *pair])
        wire.extend([f"LIFE {t} 0 0", *common, f"ACTIVE {t} 15", *pair])
        if t in (6, 64):
            wire.append(f"VOTE {t} 1 15 0")
        if 20 <= t <= 23:
            wire.append(f"VOTE {t} 1 15 {2**(t-19)-1}")
    (root/"session.world.log").write_text("\n".join(host)+"\n")
    for seat in range(1, 5):
        header = [f"ID {seat}", "ROSTER 15", *(f"NAME {i} Player {i}" for i in range(1, 5)),
                  "GENERATIONS 1 2 3 4"]
        (root/f"peer-{seat}.log").write_text("\n".join(header+wire)+"\n")
    (root/"sent.log").write_text("".join(f"SKIP {i} {19+i} 1\n" for i in range(1, 5)))
    (root/"accepted.log").write_text("".join(f"ACCEPT {19+i} {19+i} 1 {i} {i} {i}\n" for i in range(1, 5)))
    (root/"movie-skip-applied.txt").write_text("24 1 nego_10 15\n")
    seal(root)


class Nego(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    @contextmanager
    def changed(self, name, old, new):
        path = self.root/name
        raw = path.read_bytes()
        self.assertIn(old, raw)
        try:
            path.write_bytes(raw.replace(old, new, 1))
            seal(self.root)
            yield
        finally:
            path.write_bytes(raw)

    def test_ranges_and_door_keys_are_independent(self):
        words = [0]*45
        for key in (1, 800, 801, 1008, 1012, 1200, 1201, 1400, 1401):
            words[(key-1)//32] |= 1 << ((key-1) % 32)
        bits, keys = probe.progress(words)
        self.assertEqual((bin(bits).count("1"), keys), (4, [1012, 1008]))

    def test_entry_prerequisites(self):
        for i, (door, minimum, key, *_) in enumerate(probe.unlock.DOORS):
            base = self.root/str(i)
            base.mkdir()
            entry(base, door=door, repeat=True)
            _, _, movie, selected = probe.source(base)
            self.assertEqual((movie, selected[1:3]), (15, (minimum, key)))
        # Count fixture padding independently of the selector under test.
        # Only the two retail ranges contribute to the first 100-Lum door.
        padding = world_padding()
        owned = {k for k in range(1, 1401) if (k <= 800 or k >= 1201)
                 and padding[(k-1)//32] & (1 << ((k-1) % 32))}
        extra = [k for k in range(1, 801) if k not in owned][:100-len(owned)]
        self.assertEqual(len(owned.union(extra)), 100)
        edge = self.root/"99"
        edge.mkdir()
        entry(edge, keys=extra[:-1])
        self.assertEqual(probe.source(edge)[2], 18)
        for i, (door, keys) in enumerate(((0, ()), (10, (1008,)), (10, extra))):
            base = self.root/f"bad-{i}"
            base.mkdir()
            entry(base, door=door, keys=keys)
            with self.assertRaises(ValueError):
                probe.source(base)

    def test_control_has_no_key_read_or_shortfall_credit(self):
        # The *same* literal Mapmonde is requested without a matching selector.
        failed = ["eCond_Equal:0"]
        counts = ["eFunc_GetNumberOfBooleanInArray"]*2+["eProc_GetUsedExitIdentifier"]
        mail = ["eFunc_GetHitPointsMax", "eCond_Different:1", "eProc_SetHitPointsMax"]
        calls = {
            (4, 12, 1): ["eFunc_DistanceToPerso", "eCond_Lesser:1"]+counts+failed*4+["eCond_Lesser:0"],
            (25, 13, 1): mail+failed*3+["eCond_Equal:1"]+counts+failed*4+["eProc_ChangeAction"],
            (64, 22, 1): mail+failed*16+["eCond_Equal:1", "eProc_SetHitPointsInit",
                                          "eFunc_GetHitPoints"]+failed*4+["eProc_ChangeMap"],
        }
        report = dict(movie=17, writes=[], entry_reads=[(4, 12, 1), (25, 13, 1)], answers=[],
                      requests=[(64, 22, 1, "eProc_ChangeMap", "-1")])
        for log in ("sent.log", "accepted.log"):
            (self.root/log).touch()
        probe.ballots(self.root, 0, [6], report)
        probe.decisions(calls, report, None, 6, [(333, 45, 50)], 64)
        self.assertIsNone(report["key_read"])
        with self.assertRaises(ValueError):
            probe.decisions(calls, report, probe.unlock.DOORS[-1], 6, [(333, 45, 50)], 64)
        calls[64, 22, 1].insert(-1, "eFunc_GetBooleanInArray")
        with self.assertRaises(ValueError):
            probe.decisions(calls, report, None, 6, [(333, 45, 50)], 64)

    def test_real_wire_vote_once_on_paired_movie_only(self):
        async def exercise():
            reader = asyncio.StreamReader()
            reader.feed_data(b"LEVEL 1 Nego_10 0 10 0\nVOTE 6 1 15 1\nSCENE 7 1\nWORLD 7\n"
                             b"SCENE 8 1\nWORLD 8\nVOTE 8 1 15 1\nSCENE 9 1\nWORLD 9\n")
            reader.feed_eof()
            writer, sent = Mock(drain=AsyncMock()), StringIO()
            await probe.peer(reader, writer, b"ID 2\n", self.root, 2, 8, sent)
            writer.write.assert_called_once_with(b"SKIP 8 1\n")
            self.assertEqual(sent.getvalue(), "SKIP 2 8 1\n")
        asyncio.run(exercise())

    def test_only_hub_avatars_have_zero_health(self):
        fixture(self.root)
        # Demand a host-side rejection, independent of the later peer comparison.
        for old, new, error in (
                (b"WORLD 64 12 12", b"WORLD 64 0 12", "Nego health at 64"),
                (b"EXTRA 64 12 1 2 3 12 30", b"EXTRA 64 12 1 2 3 0 0", "Nego health at 64"),
                (b"WORLD 65 0 0", b"WORLD 65 0 -1", "Mapmonde health at 65"),
                (b"MAXHP 65 0 0", b"MAXHP 65 30 0", "Mapmonde health at 65"),
                (b"EXTRA 124 12 1 2 3 0 0 1 2 3 0 0", b"EXTRA 124 12 1 2 3 0 0 1 2 3 12 30",
                 "Mapmonde health at 124"),
                (b"12,World,LevelMapmonde,", b"12,World,WrongLevel,", "Mapmonde controller at 65"),
                (b"LIFE 65 0 0 0 0 0", b"LIFE 65 0 0 0 0 1", "Lost seat"),
                (b"OWNERS 65 1 2 3 4", b"OWNERS 65 1 2 3 0", "Lost seat")):
            with self.subTest(old=old), self.changed("session.world.log", old, new), \
                    self.assertRaisesRegex(ValueError, error):
                probe.audit(self.root)

    def test_receipt_and_resealed_corruption(self):
        fixture(self.root)
        report = probe.audit(self.root)
        self.assertTrue(report["insufficient"])
        self.assertEqual((report["movie"], report["speaker"], report["key_read"], report["arrival"]),
                         (18, 24, 1008, 65))
        self.assertEqual(report["captions"][-2:], [(336, 40, 42), (339, 45, 47)])
        self.assertEqual(report["votes"], [6, 20, 21, 22, 23])
        for name, old, new in (
                ("a.trace", b"24 12 13 0 2 3", b"23 12 13 0 2 3"),
                ("a.trace", b"EXIT mapmonde", b"TEST_EXIT mapmonde"),
                ("a.trace.ai", b"18 2 eCond_JustPressedBut 1", b"24 1 eCond_PressedBut 1"),
                ("a.trace.ai", b"11 24 1 eFunc_TextAffiche", b"11 23 1 eFunc_TextAffiche"),
                ("a.trace.ai", b"12 24 2 eCond_Equal 1", b"12 24 2 eCond_Equal 0"),
                ("a.trace.ai", b"eCond_GreaterOrEqual 0", b"eCond_GreaterOrEqual 1"),
                ("a.trace.ai", b"22 1 eFunc_GetBooleanInArray", b"22 1 eProc_SetBooleanInArray"),
                ("a.trace.ai", b"22 1 eProc_ChangeMap", b"13 1 eProc_ChangeMap"),
                ("a.trace.ai", b"64 22 1 eCond_Equal 0", b"64 22 1 eCond_Equal 1"),
                ("accepted.log", b"1 4 4 4", b"1 4 3 4"),
                ("movie-skip-applied.txt", b"24 1", b"22 1"),
                ("peer-4.log", b"VOTE 22 1 15 7", b"VOTE 22 1 15 3"),
                ("peer-3.log", b"Nego_10 0 10 0", b"Nego_10 0 21 0"),
                ("peer-2.log", b"Mapmonde 160", b"Mapmonde 195"),
                ("peer-4.log", b"WORLD 65 0 0", b"WORLD 65 0 12"),
                ("session.world.log", b"OWNERS 21 1 2 3 4", b"OWNERS 21 1 2 3 5"),
                ("transition-entry.txt", b"160", b"195"),
                ("entry-update.log", b"APPLIED 1", b"APPLIED 0"),
                ("checkpoint-state.exit", b"OSP2", b"OSC5")):
            with self.subTest(name=name, old=old), self.changed(name, old, new), self.assertRaises(ValueError):
                probe.audit(self.root)


if __name__ == "__main__":
    unittest.main()
