import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from targeting.whale_live import audit


class WhaleCapture(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)
        targets, world, movement = [], [], []
        stream = {}
        for t in range(23, 1101):
            mask = 1 if 488 <= t < 696 else 9 if 696 <= t < 726 else 0
            x = min(30, max(0, t - 488) / 8)
            hp = 12 if t < 1004 else 9
            stream[t] = [0, mask, 0, 0, [x, 0, 0], [31, 0, 0], [0, 0, 0], [12, hp]]
            world.append(f"WORLD {t} 12 {hp} 0 0")
            movement.append(f"MOVE1 {t} 2 2 Whale_10 {mask} 9 {mask} 0 2 0 {x} 0 0")
        for t in range(961, 1004, 2):
            for actor in (20, 21):
                reads = "5 1 4" if t == 1003 and actor == 20 else "2 1 1"
                targets.append(f"TARGET Whale_10 {t} {actor} piranha 2 960 1 -1 -1 {reads}")
        (self.path / "peers.json").write_text(json.dumps([stream, stream]))
        for name, rows in (("run.movement", movement), ("run.world", world), ("target", targets),
                           ("incoming", ["INCOMING Whale_10 1003 2 10 20 piranha MIC_PiranhaGobe 0 0 1"] * 3 +
                            ["INCOMING Whale_10 1004 2 255 65537 rayman YLT_RaymanModel 2 1 1"]),
                           ("hurt", ["HURT Whale_10 1004 2 12 9 65537 rayman YLT_RaymanModel"])):
            (self.path / (name + ".log")).write_text("\n".join(rows) + "\n")

    def test_consumed_hit(self):
        result = audit(self.path)
        self.assertEqual((result["p2_first_tick"], result["contact"], result["hurt"]), (23, 1003, 1004))

    def test_swim_without_a_bite(self):
        (self.path / "hurt.log").unlink()
        self.assertNotIn("hurt", audit(self.path, swim_only=True))
        with self.assertRaises(ValueError):
            audit(self.path)

    def test_rebuilt_hero(self):
        for name in ("incoming", "hurt"):
            path = self.path / (name + ".log")
            path.write_text(path.read_text().replace("65537", "65538"))
        self.assertEqual(audit(self.path)["hero"], 65538)

    def test_bad_evidence(self):
        for name, before, after in (
                ("run.movement", "MOVE1 500 2", "MOVE1 500 1"),
                ("run.movement", "MOVE1 436 2 2", "MOVE1 436 2 3"),
                ("run.world", "1004 12 9", "1004 12 12"),
                ("incoming", "10 20", "10 21"),
                ("incoming", "65537", "65538"),
                ("incoming", "1004 2 255", "1002 2 255"),
                ("target", "5 1 4", "2 1 1"),
                ("hurt", "1004 2", "1004 1")):
            path = self.path / (name + ".log")
            raw = path.read_text()
            path.write_text(raw.replace(before, after, 1))
            with self.subTest(name=name), self.assertRaises(ValueError):
                audit(self.path)
            path.write_text(raw)
