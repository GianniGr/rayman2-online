"""Synthetic host observations. Run python -B -m unittest coop3.test_objects."""
import json
import unittest

from coop3.objects import Objects


LIFT = (10, 4)
BOX = (11, 6)
NPC = (12, 1)
WALL = (13, 1)
LAVA = (14, 3)
ZERO = (0, 0, 0)
MAP = {
    10: (4, "platform", ZERO, 0),
    11: (6, "prop", ZERO, 0),
    12: (1, "npc", ZERO, 0),
    13: (1, "breakable", ZERO, 2),
    14: (3, "hazard", ZERO, 3),
    15: (2, "prop", ZERO, 0),
    16: (1, "platform", ZERO, 0),
}
PLAYERS = {1: (8, (1, 0, 0)), 2: (9, (8, 0, 0)), 4: (1, ZERO)}
ROSTER = {s: pair[0] for s, pair in PLAYERS.items()}


def cmd(s, n, verb, ref=BOX):
    return (3, 5, s, ROSTER[s], n, verb, *ref)


class TestObjects(unittest.TestCase):
    def setUp(self):
        self.world = Objects(3, 5, MAP)

    def step(self, tick, players=PLAYERS, lift=ZERO, **kwargs):
        return self.world.step(tick, players, {LIFT: lift, (16, 1): ZERO}, **kwargs)

    def row(self, ref):
        return self.world.snapshot()["actors"][str(ref[0])]

    def test_riders_and_grip(self):
        out = self.step(1, lift=(0, 0, 2), supports={1: LIFT, 4: LIFT},
                        nearby=[(1, BOX)], requests=[cmd(1, 1, "grab")])
        self.assertEqual(out["rides"], {1: [0, 0, 2], 4: [0, 0, 2]})
        self.assertEqual(self.row(LIFT)["riders"], 9)
        self.assertEqual(self.row(BOX)["at"], [1, 0, 2])
        out = self.step(2, lift=(0, 0, 1), supports={4: LIFT})
        self.assertEqual(out["rides"], {4: [0, 0, -1]})
        self.assertEqual(self.row(BOX)["at"], [1, 0, 0])

    def test_first_valid_grab_and_throw(self):
        out = self.step(1, nearby=[(1, BOX), (2, BOX), (2, (15, 2))],
                        requests=[None, cmd(4, 1, "grab"), cmd(1, 1, "grab", (11, 5)),
                                  cmd(2, 1, "grab"), cmd(1, 2, "grab"),
                                  cmd(2, 2, "grab", (15, 2))])
        self.assertEqual(out["accepted"], [(2, 1)])
        self.assertEqual(self.row(BOX)["owner"], 2)
        out = self.step(2, nearby=[(1, BOX)], impulses={2: (2, 0, 1)},
                        requests=[cmd(1, 3, "throw"), cmd(2, 3, "throw"),
                                  cmd(2, 3, "throw"), cmd(1, 4, "grab")])
        self.assertEqual(out["throws"], [(BOX, 2, [8, 0, 0], [2, 0, 1])])
        self.assertEqual(self.row(BOX)["owner"], 0)
        self.step(3, loose={BOX: (10, 0, 1)})
        self.assertEqual(self.row(BOX)["at"], [10, 0, 1])

    def test_death_disconnect_and_reused_seat(self):
        self.step(1, nearby=[(1, BOX), (2, NPC)], supports={2: LIFT},
                  requests=[cmd(1, 1, "grab"), cmd(2, 1, "talk")])
        self.step(2, players={2: (10, ZERO)}, nearby=[(2, NPC)],
                  requests=[cmd(2, 2, "talk")])
        self.assertEqual(self.row(BOX)["owner"], 0)
        self.assertEqual(self.row(NPC)["owner"], 0)
        self.assertEqual(self.row(LIFT)["riders"], 0)
        self.step(3, players={1: PLAYERS[1]}, nearby=[(1, BOX)],
                  requests=[cmd(1, 1, "grab")])
        self.assertEqual(self.row(BOX)["owner"], 0)

    def test_dialogue_and_paused_controls(self):
        near = [(1, NPC), (2, NPC)]
        out = self.step(1, nearby=near, enabled=2,
                        requests=[cmd(1, 1, "talk", NPC), cmd(2, 1, "talk", NPC)])
        self.assertEqual(out["accepted"], [(2, 1)])
        self.step(2, nearby=near, requests=[cmd(1, 2, "end", NPC), cmd(1, 3, "talk", NPC)])
        self.assertEqual(self.row(NPC)["owner"], 2)
        self.step(3, nearby=[(1, NPC)], requests=[cmd(1, 4, "talk", NPC)])
        self.assertEqual(self.row(NPC)["owner"], 1)
        self.step(4, nearby=near, requests=[cmd(1, 5, "end", NPC)])
        self.assertEqual(self.row(NPC)["owner"], 0)

    def test_damage_cooldowns_and_atomic_tick(self):
        contacts = [(1, LAVA), (1, LAVA), (4, LAVA)]
        out = self.step(1, damage={WALL: 1}, touches=contacts)
        self.assertEqual(out["hits"], [(1, LAVA), (4, LAVA)])
        self.assertEqual(out["broken"], [])
        before = self.world.snapshot()
        with self.assertRaises(ValueError):
            self.step(2, damage={WALL: 5}, touches=[(2, (14, 2))])
        self.assertEqual(before, self.world.snapshot())
        out = self.step(2, damage={WALL: 5}, touches=contacts)
        self.assertEqual(out["broken"], [WALL])
        self.assertEqual(out["hits"], [])
        out = self.step(4, damage={WALL: 1}, touches=contacts)
        self.assertEqual(out["broken"], [])
        self.assertEqual(out["hits"], [(1, LAVA), (4, LAVA)])

    def test_snapshot_round_trip_and_replay(self):
        self.step(1, nearby=[(1, BOX)], requests=[cmd(1, 1, "grab")],
                  touches=[(1, LAVA)], damage={WALL: 2})
        frame = json.loads(json.dumps(self.world.snapshot()))
        peer = Objects(3, 5, MAP)
        peer.restore(frame, ROSTER)
        self.assertEqual(peer.snapshot(), frame)
        with self.assertRaises(ValueError):
            peer.restore(frame, ROSTER)
        frame["actors"]["11"]["owner"] = 0
        out = peer.step(2, PLAYERS, {LIFT: ZERO, (16, 1): ZERO},
                        requests=[cmd(1, 1, "drop")], touches=[(1, LAVA)], damage={WALL: 2})
        self.assertEqual((out["accepted"], out["hits"], out["broken"]), ([], [], []))
        self.assertEqual(peer.snapshot()["actors"]["11"]["owner"], 1)

    def test_corrupt_snapshot_rejected_atomically(self):
        self.step(1, supports={1: LIFT}, nearby=[(1, BOX)],
                  requests=[cmd(1, 1, "grab")])
        before = self.world.snapshot()
        for corrupt in (
            lambda f: f.update(revision=6),
            lambda f: f.update(session=4),
            lambda f: f["players"].update({"1": 9}),
            lambda f: f["sequence"].update({"1": [8, 0]}),
            lambda f: f["actors"].pop("11"),
            lambda f: f["actors"]["11"].update(spawn=7),
            lambda f: f["actors"]["11"].update(at=[0, float("nan"), 0]),
            lambda f: f["actors"]["12"].update(owner=3),
            lambda f: f["actors"]["13"].update(hp=True),
            lambda f: f["actors"]["14"].update(last=[3, 0, 0, 0]),
            lambda f: f["actors"]["15"].update(owner=1),
            lambda f: f["actors"]["16"].update(riders=1),
        ):
            frame = self.world.snapshot()
            frame["tick"] = 2
            corrupt(frame)
            with self.assertRaises(ValueError):
                self.world.restore(frame, ROSTER)
            self.assertEqual(self.world.snapshot(), before)


if __name__ == "__main__":
    unittest.main()
