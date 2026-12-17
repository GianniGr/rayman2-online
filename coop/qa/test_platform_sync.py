"""Regression cases for native moving platform readbacks."""
import tempfile
from pathlib import Path
import unittest
from qa.platform_sync import check_barrel, check_platforms


class PlatformTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        base = Path(temp.name)
        self.host = base/"host"
        self.clients = [base/"first", base/"second"]

    def capture(self, count=20, moving=True, rotating=True):
        lines, rows = [], []
        for tick in range(1, count+1):
            x = tick if moving else 0
            axes = "0,32767,0,-32767,0,0" if rotating and tick%2 else "32767,0,0,0,32767,0"
            lines.append(f"PLATFORM {tick} 1 98,{axes}\nWORLD {tick} 1 1 1 0 98,bridge,board,2,0,0,{x},0,0\n")
            rows.append(f"{tick} 98 {x} 0 0 {axes.replace(',', ' ')}\n")
        self.host.write_text("".join(lines))
        for client in self.clients:
            client.write_text("".join(rows * 2))

    def test_duplicates_are_not_ticks(self):
        self.capture()
        self.assertEqual(check_platforms(self.host, self.clients)[0]["ticks"], 20)
        self.capture(19)
        with self.assertRaises(ValueError):
            check_platforms(self.host, self.clients)

    def test_platform_passenger_tags(self):
        self.capture()
        tagged = self.host.read_text().replace("\nWORLD ", ",R5\nWORLD ")
        self.host.write_text(tagged)
        self.assertEqual(check_platforms(self.host, self.clients)[0]["ticks"], 20)
        for invalid in ("R16", "R05", "R-1", "R5,R2"):
            self.host.write_text(tagged.replace("R5", invalid, 1))
            with self.assertRaises(ValueError):
                check_platforms(self.host, self.clients)

    def test_requires_both_translation_and_rotation(self):
        for moving in (False, True):
            self.capture(moving=moving, rotating=not moving)
            with self.assertRaises(ValueError):
                check_platforms(self.host, self.clients)

    def test_mismatch_on_any_guest_rejected(self):
        for old, new in (("32767", "31000"), ("1 98 1 ", "1 98 0 "), ("1 98 1 ", "51 98 1 ")):
            self.capture()
            guest = self.clients[-1]
            guest.write_text(guest.read_text().replace(old, new, 1))
            with self.assertRaises(ValueError):
                check_platforms(self.host, self.clients)

    def test_missing_world(self):
        self.capture()
        self.host.write_text(self.host.read_text().replace("WORLD 1 ", "WORLD 34 ", 1))
        with self.assertRaises(ValueError):
            check_platforms(self.host, self.clients)

    def test_barrel_requires_matching_release_and_travel(self):
        for mode in ("match", "wrong-seat", "stationary", "missing-release"):
            host, guest = [], []
            for t in range(1, 26):
                tag = 1 if t <= 20 else 8
                x = 0 if tag==1 or mode=="stationary" else t-20
                host.append(f"WORLD {t} 1 1 1 0 23,tonneau_boum,BNT_TonneauFuse,2,0,0,{x},0,0,{tag<<4}\n")
                if mode=="missing-release" and tag==8:
                    continue
                if mode=="wrong-seat" and t==1:
                    tag = 3
                guest.append(f"CARRY {t} 23 {tag} tonneau_boum BNT_TonneauFuse {x} 0 0\n")
            self.host.write_text("".join(host))
            for path in self.clients:
                path.write_text("".join(guest))
            if mode=="match":
                self.assertEqual(check_barrel(self.host,self.clients)["released"],5)
            else:
                with self.assertRaises(ValueError):
                    check_barrel(self.host,self.clients)

    def test_returned_barrel_requires_its_own_throw(self):
        def capture(tags, skip=()):
            frames, samples = [], []
            for tick, tag in enumerate(tags, 1):
                if tick in skip:
                    continue
                x = tick if tag == 8 else 0
                frames.append(f"WORLD {tick} 1 1 1 0 23,tonneau_boum,BNT_TonneauFuse,2,0,0,{x},0,0,{tag<<4}\n")
                samples.append(f"CARRY {tick} 23 {tag} tonneau_boum BNT_TonneauFuse {x} 0 0\n")
            self.host.write_text("".join(frames))
            for client in self.clients:
                client.write_text("".join(samples))

        opening = [1]*20 + [8]*4
        route = opening + [2]*20 + [8]*4
        capture(route)
        self.assertEqual(check_barrel(self.host,self.clients)["first_release"], 21)
        self.assertEqual(check_barrel(self.host,self.clients,owner=2)["first_release"], 45)
        for tags in (opening + [2]*20, [2]*10 + [1]*5 + [2]*10 + [8]*4,
                     [2]*20 + [3]*2 + [8]*4):
            capture(tags)
            with self.assertRaises(ValueError):
                check_barrel(self.host,self.clients,owner=2)
        capture(route, skip=(45,))
        with self.assertRaises(ValueError):
            check_barrel(self.host,self.clients,owner=2)
