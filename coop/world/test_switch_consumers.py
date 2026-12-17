"""Replay native switch reads in isolation, including stale guest frames."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from world.guest_passage import guest_reads
from world.install import hook_guest_switch, hook_switch_visibility
from world.learn30_gate import compare


class SwitchConsumers(unittest.TestCase):
    def test_learn30_live_and_restored_signals(self):
        with TemporaryDirectory() as work:
            world, host, guest, cells = [Path(work)/name for name in ("world", "host", "guest", "cells")]
            frames, reports, applied = [], [], []
            # Closed, in motion, completed. The separate key-only example
            # below represents a new visit and must not count as a hit.
            def sample(t, value, key, z, rule):
                words = [0]*45
                words[29] = 0x80000000 | key << 27
                line = f"CELLS {t} " + " ".join(map(str, words)) + "\n"
                applied.append(line)
                frames.append(f"STATE {t} 0 0 0 1 1 1 1\n" + line +
                              f"WORLD {t} 12 12 2 0 31,Cage,SUN_Grille_Cage,46,0,0,1,2,{z} "
                              f"32,interrupteur,OLD_interrupteu,10,0,0,4,5,6,{1+2*value}\n")
                reports.append(f"LEARN_GATE Learn_30 {t} 0 0 31 46 {rule} {key} 1 2 {z} "
                               f"32 10 {value} {key or value} 956 {key}\n")

            def write():
                world.write_text("".join(frames))
                host.write_text("".join(reports))
                guest.write_text("".join(reports).replace(" 0 0 31 46 ", " 3 19 31 14 ")
                                 .replace(" 32 10 ", " 32 142 "))
                cells.write_text("".join(applied))

            sample(7, 0, 0, 3, 2)
            sample(8, 1, 0, 4, 4)
            sample(9, 1, 1, 11, 3)
            write()
            self.assertEqual(compare(world, host, guest, cells),
                             dict(seat=3, epoch=19, active=3, key_set=1, key_only=0))
            for path, old, new in (
                    (world, " 2 0 31,", " 2 1 31,"), (world, "6,3\n", "6,1\n"),
                    (world, "OLD_interrupteu", "OLD_interrupteX"), (world, ",10,0,0,", ",26,0,0,"),
                    (guest, "9 3 19", "9 3 20"), (guest, "8 3 19", "8 4 19"),
                    (guest, "1 2 11", "1 2 3"), (guest, "14 3 1", "14 3 0"),
                    (host, "10 1 1", "10 0 1"), (guest, "142 1 1", "142 1 0"),
                    (cells, "2281701376", "2147483648"), (cells, "CELLS 9", "CELLS 6")):
                original = path.read_text()
                self.assertIn(old, original)
                path.write_text(original.replace(old, new))
                with self.subTest(old=old), self.assertRaises(ValueError):
                    compare(world, host, guest, cells)
                path.write_text(original)
            frames.clear()
            reports.clear()
            applied.clear()
            sample(1, 0, 1, 3, 2)
            write()
            self.assertEqual(compare(world, host, guest, cells)["key_only"], 1)
            guest.write_text(guest.read_text().replace("142 0 1", "142 1 1"))
            self.assertRaises(ValueError, compare, world, host, guest, cells)

    def test_guest_condition_hook(self):
        for nl in (b"\n",b"\r\n"):
            source=nl.join((b"case eCond_IsCustomBitSet:",
                            b"            *p_lValue = (long)((ulMask & ulCustomBits) != 0);",
                            b"case eCond_IsCurrentStateCustomBitSet:"))
            base=hook_switch_visibility(source)
            installed=hook_guest_switch(base)
            self.assertEqual(installed,hook_guest_switch(hook_switch_visibility(installed)))
            self.assertEqual(installed.count(b"oso_guest_switch_stale"),2)
            self.assertLess(installed.index(b"*p_lValue && oso_cage_visible"),
                            installed.index(b"*p_lValue && oso_guest_switch_stale"))
            self.assertRaises(SystemExit,hook_guest_switch,source)
            self.assertRaises(SystemExit,hook_guest_switch,
                              installed.replace(b"*p_lValue && oso_guest",b"oso_guest"))

    def test_complete_and_stale(self):
        with TemporaryDirectory() as work:
            logs=Path(work)
            (logs/"late.log").write_text("SWITCH_APPLY Morb_20 1035 3 28 6 1 0 1\n"
                                         "SWITCH_APPLY Morb_20 1057 3 28 6 1 1 1\n")
            path=logs/"late.rules.log.reads.log"
            sample=("SWITCH_READ Morb_20 1034 1 3 7 19 1 28 6 1 0 0\n"
                    "SWITCH_READ Morb_20 1035 3 3 7 20 4 28 6 1 1 1\n"
                    "SWITCH_READ Morb_20 1057 23 3 7 19 3 28 6 1 1 1\n")
            path.write_text(sample)
            rule=dict(seat=3,epoch=7,door=1058)
            self.assertEqual(guest_reads(logs,"late",813,rule),
                             dict(door_read=1057,activator_read=1035,blocked=1))
            for old,new in (("1035","1036"),(" 7 19 3"," 8 19 3"),(" 20 4"," 20 3"),
                            (" 28 6"," 27 6"),(" 1 0 0"," 1 0 1"),(" 6 1 1 1"," 5 1 1 1")):
                path.write_text(sample.replace(old,new))
                self.assertRaises(ValueError,guest_reads,logs,"late",813,rule)
            # The next valid switch snapshot can precede view placement.
            path.write_text(sample.replace("1057 23 3 7 19 3 28 6 1 1 1",
                                           "1058 23 3 7 19 3 28 6 1 1 1 1057"))
            world=logs/"host.world.log"
            frame="WORLD 1058 12 12 1 0 28,interrupteur,OLD_interrupteu,14,0,0,0,0,0,3\n"
            world.write_text(frame)
            self.assertEqual(guest_reads(logs,"late",813,rule)["previous_application"],{19:1057})
            for old,new in (("1058","1057"),("1 0 28","1 1 28"),("OLD_","XXX_"),
                            (",14,",",30,"),(",3\n",",1\n")):
                world.write_text(frame.replace(old,new))
                self.assertRaises(ValueError,guest_reads,logs,"late",813,rule)
