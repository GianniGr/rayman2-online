import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

from combat.facing import check_facing


class FacingTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.world = root / "host.world"
        self.guests = [(root / f"enemy{i}", root / f"turn{i}") for i in (1, 2)]
        world, enemies, turns = [], [], []
        for t in range(1,21):
            axis = "0,32767,0,-32767,0,0" if t>10 else "32767,0,0,0,32767,0"
            world.append(f"PLATFORM {t} 2 22,32767,0,0,0,32767,0,R3 14,{axis}\n")
            world.append(f"WORLD {t} 9 12 2 0 22,Lums,BNT_grappinable,14,0,0,4,5,6 "
                         f"14,garde_tfeu,STN_fayagwod,46,19,45,{t},2,3\n")
            enemies.append(f"ENEMY {t} 14 garde_tfeu STN_fayagwod {t} 2 3 19 45\n")
            turns.append(f"FACING {t} 14 garde_tfeu STN_fayagwod {axis.replace(',', ' ')}\n")
        self.world.write_bytes("".join(world).encode())
        for enemy, turn in self.guests:
            enemy.write_bytes("".join(enemies).encode())
            turn.write_bytes("".join(turns + turns[-1:]).encode())

    def test_paired_two_peer_rotation(self):
        self.assertEqual(check_facing(self.world, self.guests),
                         [dict(id=14, family="garde_tfeu", model="STN_fayagwod",
                               ticks=20, axis_change=32767)])

    def test_reject_divergent_facing_hp_or_identity(self):
        enemy, turn = self.guests[1]
        for path, old, new in ((turn, b"32767 0 0 0 32767 0", b"0 32767 0 -32767 0 0"),
                               (turn, b"32767 0 0 0 32767 0", b"32767 0 0 32767 0 0"),
                               (turn, b"STN_fayagwod", b"Other"),
                               (enemy, b"19 45", b"20 45"),
                               (self.world, b"0,R3 14,32767,0,0,0,32767,0\n",
                                b"0,R3 14,32767,0,0,0,32767,0,R0\n")):
            original = path.read_bytes()
            path.write_bytes(original.replace(old, new, 1))
            with self.assertRaises(ValueError):
                check_facing(self.world, self.guests)
            path.write_bytes(original)
        with self.assertRaises(ValueError):
            check_facing(self.world, [self.guests[0]]*2)
