"""Verify sector installation in memory against setup.ps1's original engine."""
from pathlib import Path
import tarfile
import unittest

from world.sector_install import instrument, keep_active


BASE = Path(__file__).resolve().parents[1] / "base.tar"
ANCHOR = b"if (hActualSector != g_hSOCurrentMainSector)"
ALWAYS = b"M_ForEachAlwaysActiveCharacterNode("


@unittest.skipUnless(BASE.is_file(), "Run setup.ps1 to prepare the original engine archive")
class SectorInstallTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tarfile.open(BASE) as archive:
            def original(name):
                with archive.extractfile("Rayman2.exe/src/GAM/" + name) as stream:
                    return stream.read().replace(b"\r\n", b"\n")

            cls.source = original("GameEng.c")
            cls.moving = original("Actions/SectInfo.c")
            cls.entry = original("Objinit.c")

    def test_preserves_line_endings_and_one_shared_hierarchy_pass(self):
        for nl in (b"\n", b"\r\n"):
            with self.subTest(newline=nl):
                result = instrument(self.source.replace(b"\n", nl))
                self.assertNotRegex(result.replace(nl, b""), rb"[\r\n]")
                result = result.replace(nl, b"\n")
                include = b'#include "../oso_sector_union.h"'
                self.assertEqual(result.count(include), 1)
                # The earlier character, input and camera dispatch stays intact.
                guard = (b"            extern int oso_keep_occupied_platform(void *);\n"
                         b"            if (oso_keep_occupied_platform(hCharacter)) continue;\n")
                self.assertEqual(result.count(guard+b"            HIE_fn_vIsolate(hCharacter);"), 1)
                self.assertEqual(result.split(include, 1)[0].replace(guard,b""),
                                 self.source.split(b"void fn_vFillDynamicHierarchy(", 1)[0])
                self.assertEqual(result.count(ALWAYS), 1)
                fill = result.split(b"void fn_vFillDynamicHierarchy(", 1)[1].split(b"\n}", 1)[0]
                self.assertIn(ALWAYS, fill)
                # The always-active list must be outside any per-sector loop.
                prefix = fill.split(ALWAYS, 1)[0]
                self.assertIn(b"oso_sectors.root[oso_root]", prefix)
                self.assertIn(b"SECT_M_ForEachActivityNodeInActivityInteractionList(", prefix)
                self.assertEqual(prefix.count(b"{") - prefix.count(b"}"), 1)
                update = result.split(b"void fn_vUpdateDynamicHierarchy(void)", 1)[1].split(b"\n}", 1)[0]
                self.assertIn(b"oso_sector_changed(hActualSector)", update)
                calls = (b"oso_sector_reenter(", b"fn_vClearDynamicHierarchy(",
                         b"fn_vFillDynamicHierarchy(", b"fn_vDesinitInactivePerso(")
                for call in calls:
                    self.assertEqual(update.count(call), 1, call)
                positions = [update.index(call) for call in calls]
                self.assertEqual(positions, sorted(positions))

    def test_guest_observation_follows_placement_before_preview(self):
        anchor = b"        oso_view_apply();\n        oso_preview_begin(1);"
        for nl in (b"\n", b"\r\n"):
            src = (anchor+b"\n"+self.source).replace(b"\n",nl)
            result = instrument(src)
            expected = nl.join((b"        oso_view_apply();",
                                b"        oso_guest_rule_trace(oso_view_slot,oso_view_actors);",
                                b"        oso_preview_begin(1);"))
            self.assertIn(expected, result)
            self.assertEqual(result.count(b"oso_guest_rule_trace("), 1)
            for bad in (src+src[:len(anchor)],src.replace(b"oso_preview_begin(1)",b"oso_preview_begin(2)")):
                with self.assertRaises(ValueError):
                    instrument(bad)

    def test_rejects_reinstallation_missing_and_ambiguous_anchor(self):
        self.assertEqual(self.source.count(ANCHOR), 1)
        for nl in (b"\n", b"\r\n"):
            source = self.source.replace(b"\n", nl)
            for case, invalid in (
                ("patched", instrument(source)),
                ("missing", source.replace(ANCHOR, b"if (hActualSector)")),
                ("no isolation", source.replace(b"HIE_fn_vIsolate(hCharacter);", b"")),
                ("duplicate", source.replace(ANCHOR, ANCHOR + nl + b"    " + ANCHOR)),
            ):
                with self.subTest(newline=nl, case=case), self.assertRaises(ValueError):
                    instrument(invalid)

    def check_retention(self, original, moving, guards):
        for nl in (b"\n", b"\r\n"):
            with self.subTest(newline=nl, moving=moving):
                source = original.replace(b"\n", nl)
                result = keep_active(source, moving=moving)
                declaration = (b"extern int oso_sector_retained(void *);" + nl +
                               b"extern int oso_keep_occupied_platform(void *);" + nl)
                self.assertTrue(result.startswith(declaration))
                restored = result[len(declaration):]
                for anchor, guarded in guards:
                    self.assertEqual(source.count(anchor), 1)
                    self.assertEqual(restored.count(guarded), 1)
                    restored = restored.replace(guarded, anchor)
                    for replacement in (b"", anchor + nl + anchor):
                        with self.assertRaises(ValueError):
                            keep_active(source.replace(anchor, replacement), moving=moving)
                # All other control flow and original line endings must survive.
                self.assertEqual(restored, source)
                with self.assertRaises(ValueError):
                    keep_active(result, moving=moving)
                with self.assertRaises(ValueError):
                    keep_active(source, moving=not moving)

    def test_moving_actor_checks_both_native_and_secondary_coverage(self):
        self.check_retention(self.moving, True, [
            (b"(p_stSectInfo->hCurrentSector != g_hSOCurrentMainSector);",
             b"(p_stSectInfo->hCurrentSector != g_hSOCurrentMainSector "
             b"&& !oso_sector_retained(p_stSectInfo->hCurrentSector) "
             b"&& !oso_keep_occupied_platform(_hCharacter));")
        ])

    def test_main_entry_guards_both_neighbor_and_root_resets(self):
        guards = []
        for sector in (b"hListInActiveSector", b"hCurrentSector"):
            call = b"fn_vReInitActorsWhenSectorBecomesActive(" + sector + b");"
            guards.append((call, b"if (!oso_sector_retained(" + sector + b")) " + call))
        reset = b"fn_vInitOneObject(p_stTreatObject,OTI_WhenGoOutOfZone);"
        guards.append((reset, b"if (!oso_keep_occupied_platform(hTreatCharacter)) " + reset))
        self.check_retention(self.entry, False, guards)


if __name__ == "__main__":
    unittest.main()
