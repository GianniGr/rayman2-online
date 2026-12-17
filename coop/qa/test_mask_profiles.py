"""python -B -m unittest qa.test_mask_profiles"""
from dataclasses import replace
import hashlib
import struct
import unittest

from net.test_progress import world_snapshot
from qa import mask_profiles as masks


class SavedMasks(unittest.TestCase):
    def test_independent_bits_ignore_grapple_and_other_scene_flags(self):
        for key in (1112, 1113, 1114, 1115):
            with self.subTest(key=key):
                raw = world_snapshot("Raycap", 68, player=True, earned=True,
                                     keys=(1110, 1111, key, 1116, 1117, 1159, 1189))
                self.assertEqual(masks.saved("raycap", raw)["masks"], [key])

    def test_checkpoint_slot_requires_both_hash_and_bound_level(self):
        # Include the cure explicitly to exercise a non-mask high bit.
        state = world_snapshot("Poloc_40", 71, keys=(1112, 1113, 1114, 1115, 1120))
        body = b"CP1 Poloc_40 71 1 2 3 4 5 6\n" + state
        slot = hashlib.sha256(body).digest() + body
        self.assertEqual(masks.saved("Poloc_40", slot),
                         dict(level="Poloc_40", tick=71, cell34=0x87800000,
                              masks=[1112, 1113, 1114, 1115]))
        with self.assertRaises(ValueError):
            masks.saved("Poloc_30", slot)
        with self.assertRaises(ValueError):
            masks.saved("Poloc_40", bytes(32) + body)

    def test_unavailable_world_is_not_an_empty_inventory(self):
        raw = world_snapshot("Raycap", 8, player=True)
        self.assertEqual(masks.saved("Raycap", raw)["masks"], [])
        for bad in (raw[:-1], world_snapshot("Raycap", 8, player=True, legacy=True),
                    world_snapshot("Poloc_10", 8, player=True, keys=(1112,))):
            with self.assertRaises(ValueError):
                masks.saved("Raycap", bad)


class Playback(unittest.TestCase):
    def test_same_visit_and_actor_required_even_for_shared_models(self):
        lines = []
        for scene, controller, partner in (
                ("poloc_10", "12 10 11", "15 12 14"),
                ("poloc_20", "13 10 12", "14 11 13"),
                ("poloc_30", "13 10 12", "14 11 13"),
                ("poloc_40", "12 10 11", "13 11 12")):
            lines.extend([f"VISIT 1 {scene}", f"EDGE 1 {scene} {controller} 0 1 6",
                          f"EDGE 3 {scene} {controller} 0 6 4",
                          f"AUTO 3 SCENE {controller.split()[0]} 1",
                          f"EDGE 3 {scene} {partner} 0 1 2"])
        masks.survey(lines)
        for bad in (lines[:-1], lines[:-1] + ["VISIT 1 poloc_40", lines[-1]],
                    lines[:-2] + ["AUTO 4 SCENE 12 1", lines[-1]],
                    lines[:-2] + ["AUTO 3 SCENE 13 1", lines[-1]]):
            with self.assertRaises(ValueError):
                masks.survey(bad)


class InstalledMasks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (masks.ROOT / "patched/local.json").is_file():
            raise unittest.SkipTest("No configured PC installation")
        cls.base = masks.levels()
        if not (cls.base / "Fix.sna").is_file():
            raise unittest.SkipTest("PC level data unavailable")

    def test_supported_scripts_and_icon_pairs(self):
        masks.verify(self.base)

    def test_other_literal_in_same_model_is_not_this_scenes_award(self):
        first, second = masks.MASKS[:2]
        data = masks.image(self.base, second.scene)
        with self.assertRaisesRegex(ValueError, "DSG 49"):
            masks.scene_script(data, replace(second, key=first.key,
                                            signal=first.signal, signal_node=first.signal_node,
                                            key_node=first.key_node))

    def test_controller_cannot_substitute_for_missing_partner_write(self):
        mask = masks.MASKS[2]
        data = masks.image(self.base, mask.scene)
        # In memory only: redirect Poloc_30's signal 56 write to the boss bit.
        struct.pack_into("<I", data, 0x44e97, 1159)
        with self.assertRaisesRegex(ValueError, "script node"):
            masks.scene_script(data, mask)


if __name__ == "__main__":
    unittest.main()
