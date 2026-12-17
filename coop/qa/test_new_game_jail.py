"""Synthetic, offline native and wire clocks. No launches or archive writes."""
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest

from net import checkpoints as cp, server
from qa import new_game_checkpoint as proof, new_game_small as small
from qa.guide_guests import observe_votes


TRACE = """VISIT 1 Jail_20
EDGE 1 Jail_20 13 2 12 0 1 3
EDGE 3 Jail_20 15 13 14 0 6 4
AUTO 3 SCENE 15 131
EDGE 5 Jail_20 13 2 12 0 3 2
EDGE 130 Jail_20 15 13 14 0 4 2
AUTO 130 END_SCENE 15 131
EDGE 140 Jail_20 28 17 21 0 2 3
EDGE 155 Jail_20 1 0 0 0 41 39
EDGE 155 Jail_20 1 0 0 1 1 15
EDGE 180 Jail_20 18 13 14 0 1 3
EDGE 261 Jail_20 18 13 14 0 3 4
AUTO 261 SCENE 18 132
BOUNDARY 530 EXIT learn_10 0
"""


def ballot(folder, n):
    """Run the actual relay acceptance and marker paths, without a listener."""
    peers = {}
    seats = SimpleNamespace(identities=list(range(1, n+1))+[0]*(4-n),
                            snapshot=lambda: SimpleNamespace(ready=(1 << n)-1))
    for seat in range(1, n+1):
        peers[seat] = SimpleNamespace(slot=seat, seats=seats, peers=peers, scenes=True,
                                      link=SimpleNamespace(is_closing=lambda: False),
                                      lease=SimpleNamespace(generation=seat))
    scene = server.SceneVotes()
    scene.refresh(peers, seats)
    with (folder/"accepted.log").open("w") as log, observe_votes(log):
        for begin, token, name in ((3, 1, "Jail_10"), (133, 131, "Jail_20"),
                                   (391, 132, "Jail_20"), (531, 531, "Learn_10")):
            route = SimpleNamespace(first=token, record=f"LEVEL {token} {name}".encode())
            for t in range(begin, begin+120):
                scene.observe(b"SCENE", t, f"SCENE {t} {token}".encode(), route)
                scene.observe(b"STATE", t, b"", route)
                scene.observe(b"WORLD", t, b"", route)
                for seat, peer in peers.items():
                    peer.level_record = route.record
                    peer.sent_scene_tick = t
                    if t == begin+91+7*seat:
                        scene.vote(peer, t-1, token)
                marker = scene.marker(peers, seats, route)
            if token == 132:
                (folder/"jail_20/skip.txt").write_bytes((marker+"\n").encode())


def fixture(folder, n):
    for i, (name, first, last) in enumerate(zip(proof.ROUTE, (1, 131, 531), (130, 530, 660))):
        (folder/f"{i}.interaction.log").write_text("".join(
            f"LEVEL {t} {t-first+1} {name}\n" for t in range(first, last+1)))
        if i == 2:
            break
        box = folder/name.lower()
        box.mkdir()
        target = proof.ROUTE[i+1]
        (box/"transition.txt").write_text(f"{last} {target.lower()}")
        (box/"exit-proof.txt").write_text(f"{last} {name} {target.lower()} 0")
        raw = cp.HEADER.pack(b"OSP1", target.encode(), last, 0, 0, 0, 0)
        raw += (1).to_bytes(4, "little")+cp.SCALAR.pack(0x1084, 0, 0, b"\x05")
        (box/"checkpoint-state.exit").write_bytes(raw+cp.checksum(raw).to_bytes(4, "little"))
    (folder/"0.trace").write_text("VISIT 1 Jail_10\nEDGE 3 Jail_10 15 12 14 0 6 4\n"
                                  "AUTO 3 SCENE 15 1\nBOUNDARY 130 EXIT jail_20 0\n")
    (folder/"1.trace").write_text(TRACE)
    (folder/"1.trace.ai").write_text("Jail_20 398 18 2 eCond_JustPressedBut 0\n"
                                     "Jail_20 400 13 1 eProc_ChangeMap -1\n")
    (folder/"2.trace").write_text("VISIT 1 Learn_10\nEDGE 1 Learn_10 3 1 1 0 6 4\n"
                                  "APPLIED 1 SCENE 3 531\nEDGE 130 Learn_10 3 1 1 0 4 2\n"
                                  "APPLIED 130 END_SCENE 3 531\n")
    mask = (1 << n)-1
    owners = " ".join(map(str, list(range(1, n+1))+[0]*(4-n)))
    box = folder/"jail_20"
    (box/"transition-entry.txt").write_text("530 0 0 0")
    (box/"checkpoint.log").write_text("ENTRY Jail_20 PLAYER\n")
    ballot(folder, n)
    applied = [f"122 1 Jail_10 {mask}", f"252 131 Jail_20 {mask}", f"651 531 Learn_10 {mask}"]
    for i, dest in enumerate((folder/"jail_10", box, folder), 1):
        (dest/"skip-applied.txt").write_text("\n".join(applied[:i])+"\n")
    with (folder/"frames.jsonl").open("w") as frames, (folder/"1.movement.log").open("w") as moves, \
            (folder/"session.world.log").open("w") as host:
        for t in range(1, 661):
            name = "jail_10" if t < 131 else "jail_20" if t < 531 else "learn_10"
            scene = (1 if 3 <= t < 131 else 131 if 133 <= t < 260 else
                     132 if 391 <= t < 531 else 531 if 531 <= t < 660 else 0)
            keys = [1 if 260 <= t < 391 else 0]*n
            if t == 269:
                keys[0] |= 32
            xyz = [393.22, 321.3, 275.93+2*max(0, 390-t)]
            frames.write(json.dumps([t, name, scene, [xyz]*n, keys, keys])+"\n")
            if 260 <= t < 391:
                for seat in range(2, n+1):
                    moves.write(f"MOVE1 {t-130} {seat} {seat} Jail_20 1 15 1 0 0 0 393.22 321.3 {xyz[2]}\n")
            host.write(f"OWNERS {t} {owners}\nSCENE {t} {scene}\nLIFE {t} 0 0\n")
            if t != 530:
                host.write(f"FLAGS {t} 0 0 255 0 0 0 0\nCELLS {t}"+" 0"*45+"\n")
            host.write(f"STATE {t} 1 2 3 1 4 5 6\nWORLD {t} 12 12 0 0\n")
    return dict(shared_ticks=660, party_slide=n == 4, jail_departure=18,
                votes=[[1, 131, 132, 531] for _ in range(n)])


class FirstClear(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.summary = fixture(self.folder, 4)

    def audit(self, n=4):
        frames, _, visits, _ = proof.timeline(self.folder, self.summary, proof.ROUTE, 1, players=n)
        return frames, visits[1]["departure"]

    def reject(self, name, before, after):
        path = self.folder/name
        raw = path.read_bytes()
        self.assertIn(before.encode(), raw)
        with self.subTest(name=name, after=after[:60]):
            path.write_bytes(raw.replace(before.encode(), after.encode(), 1))
            try:
                with self.assertRaises(ValueError):
                    self.audit()
            finally:
                path.write_bytes(raw)

    def test_pre_lock_party_and_seamless_handoff(self):
        self.assertEqual(self.audit()[1], dict(start=391, token=132, approval=510, exit=530,
                                              skipped=False, arrivals=[388]*4))
        self.reject("1.movement.log", "MOVE1 251 4 4", "MOVE1 251 4 8")
        self.reject("1.movement.log", "251 3 3 Jail_20 1 15 1", "251 3 3 Jail_20 1 15 0")
        self.reject("1.trace", "261 SCENE 18 132", "261 SCENE 18 131")
        self.reject("1.trace", "18 13 14 0 1 3", "18 13 14 0 1 9")
        self.reject("1.trace", "BOUNDARY", "EDGE 399 Jail_20 18 13 14 0 4 8\nBOUNDARY")
        self.reject("1.interaction.log", "LEVEL 530 400", "LEVEL 530 530")
        self.reject("jail_20/transition-entry.txt", "530 0 0 0", "530 1 0 0")
        self.reject("jail_20/exit-proof.txt", "learn_10 0", "learn_10 18")
        self.reject("frames.jsonl", '[531, "learn_10", 531', '[531, "learn_10", 132')
        self.reject("frames.jsonl", '[490, "jail_20", 132', '[490, "jail_20", 0')
        self.reject("session.world.log", "SCENE 530 132", "SCENE 530 0")
        self.reject("session.world.log", "OWNERS 510 1 2 3 4", "OWNERS 510 1 2 3 5")

    def test_post_lock_arrival_cannot_complete_party(self):
        rows = list(map(json.loads, (self.folder/"frames.jsonl").read_text().splitlines()))
        # P4 remains outside the radius through the final free tick, then reaches
        # the waypoint at lock. Native samples are still within the readback tolerance.
        for row in rows[386:390]:
            row[3][3][2] = 282.43
        (self.folder/"frames.jsonl").write_text("\n".join(map(json.dumps, rows)))
        with self.assertRaisesRegex(ValueError, "pre-lock"):
            self.audit()
        self.summary["party_slide"] = False
        self.assertEqual(self.audit()[1]["arrivals"], [388])

    def test_missing_scene_cannot_downgrade_new_capture(self):
        (self.folder/"1.trace").write_text(TRACE.replace("AUTO 261 SCENE 18 132\n", ""))
        path = self.folder/"frames.jsonl"
        path.write_text(path.read_text().replace('"jail_20", 132,', '"jail_20", 0,'))
        for peer in self.summary["votes"]:
            peer.remove(132)
        with self.assertRaisesRegex(ValueError, "Missing shared"):
            self.audit()

    def test_votes_do_not_authorize_first_clear_skip(self):
        self.reject("1.trace.ai", "400 13", "399 13")
        self.reject("1.trace.ai", "400 13", "400 18")
        self.reject("1.trace.ai", "ChangeMap", "ChangeMapNoAutosave")
        self.reject("1.trace.ai", "JustPressedBut 0", "JustPressedBut 1")
        self.reject("1.trace.ai", "Jail_20 398", "Jail_20 300 13 1 eProc_ChangeMap -1\nJail_20 398")
        for word, value in ((34, 2), (37, 8)):
            self.reject("session.world.log", "CELLS 529"+" 0"*(word+1), "CELLS 529"+" 0"*word+f" {value}")
        for bad in ("508 132 Jail_20 15 1 2 3 4", "510 131 Jail_20 15 1 2 3 4",
                    "510 132 Jail_20 7 1 2 3 0", "510 132 Jail_20 15 1 2 3 6"):
            self.reject("jail_20/skip.txt", "510 132 Jail_20 15 1 2 3 4", bad)
        for name in ("skip-applied.txt", "jail_20/skip-applied.txt"):
            self.reject(name, "252 131 Jail_20 15", "252 131 Jail_20 15\n510 132 Jail_20 15")
        for bad in ("511 509 132 4 4 4", "510 509 132 4 5 4", "510 508 132 4 4 4",
                    "510 509 132 4 4 2", "510 509 132 3 3 3"):
            self.reject("accepted.log", "510 509 132 4 4 4", bad)
        self.summary["votes"][2].remove(132)
        with self.assertRaisesRegex(ValueError, "votes"):
            self.audit()

    def test_small_seats_still_need_every_socket_vote_and_other_application(self):
        for n in (2, 3):
            with tempfile.TemporaryDirectory() as temp:
                self.folder = Path(temp)
                self.summary = fixture(self.folder, n)
                frames, result = self.audit(n)
                written = {s: [(t+90+s*7, token) for t, token in zip((3, 133, 391, 531), (1, 131, 132, 531))]
                           for s in range(1, n+1)}
                small.votes(self.folder, frames, n, written, result)
                with self.assertRaisesRegex(ValueError, "votes"):
                    small.votes(self.folder, frames, n, {**written, n: written[n][:2]+written[n][3:]}, result)
                log = self.folder/"skip-applied.txt"
                log.write_text(log.read_text().replace("651 531", "510 132"))
                with self.assertRaisesRegex(ValueError, "native vote"):
                    small.votes(self.folder, frames, n, written, result)
