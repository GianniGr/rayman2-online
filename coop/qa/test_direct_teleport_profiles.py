"""python -B -m unittest qa.test_direct_teleport_profiles"""
from dataclasses import replace
from pathlib import Path
import shutil
import tempfile
import unittest

from campaign import direct_teleport_install as installer
from qa import direct_teleport_profiles as audit


class Retail(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (audit.ROOT / "patched/local.json").is_file():
            raise unittest.SkipTest("No configured PC installation")
        cls.base = audit.levels()
        if not (cls.base / "Fix.sna").is_file():
            raise unittest.SkipTest("PC level data unavailable")
        cls.specs = audit.runtime_specs()

    def test_exact_profiles_and_fixed_references(self):
        audit.verify(self.base)

    def test_selector_is_not_a_literal_search(self):
        profile = audit.PROFILES[0]
        data = audit.image(self.base, profile)
        with self.assertRaisesRegex(ValueError, "selector"):
            audit.check(data, replace(profile, rule=7), self.specs)
        with self.assertRaisesRegex(ValueError, "Wrong operand"):
            audit.check(data, replace(profile, destination="morb_20"), self.specs)

    def test_staged_or_redirected_operands(self):
        p = audit.PROFILES[3]
        data = audit.image(self.base, p)
        _, ptr = audit.cage_readers(data)
        mind = audit.actor(data, ptr, p.standard, p.uid, p.family, p.model, p.name)
        mem = ptr(mind + 12)
        table = ptr(ptr(ptr(mind)))
        save = ptr(ptr(table + 12))
        # Reject changes even when the destination and request are intact.
        for at in (ptr(mem+4)+165, ptr(mem+8)+165, ptr(mem+4)+161, ptr(mem+8)+164,
                   p.entry+3*8+6, p.entry+11*8, save+4*8, save+6*8, p.request-16):
            with self.subTest(offset=hex(at)):
                altered = data.copy()
                altered[at] ^= 1
                with self.assertRaises(ValueError):
                    audit.check(altered, p, self.specs)

    def test_helic_native_prerequisites(self):
        p = audit.PROFILES[2]
        data = audit.image(self.base, p)
        for at in (p.standard+38, 0x1138df+15*8, 0x111c1f+12*8):
            altered = data.copy()
            altered[at] ^= 1
            with self.assertRaises(ValueError):
                audit.check(altered, p, self.specs)


class Installer(unittest.TestCase):
    def test_disposable_post_campaign_tree_and_atomic_preflight(self):
        # Work only on private copies. Use the current kit director even when
        # the configured engine checkout was last installed from an older kit.
        original = audit.ROOT / "patched/Rayman2.exe/src"
        if not (original / "AI/Procedur.c").is_file():
            self.skipTest("No generated engine source")
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "Rayman2.exe/src"
            (src / "AI").mkdir(parents=True)
            for name in ("Function.c", "Intell.c", "Procedur.c"):
                shutil.copyfile(original / "AI" / name, src / "AI" / name)
            director = src / "oso_director.h"
            shutil.copyfile(audit.ROOT / "campaign" / director.name, director)
            if (src / "AI/Function.c").read_bytes().count(b"oso_direct_distance"):
                self.skipTest("Checkout already instrumented")
            proc = src / "AI/Procedur.c"
            raw = proc.read_bytes()
            proc.write_bytes(raw + b"\n            if (mounted<0) return p_stTree;\n")
            before = {f: f.read_bytes() for f in src.rglob("*") if f.is_file()}
            with self.assertRaisesRegex(ValueError, "ambiguous"):
                installer.install(tmp)
            self.assertEqual(before, {f: f.read_bytes() for f in src.rglob("*") if f.is_file()})
            proc.write_bytes(raw)
            installer.install(tmp)
            guard = director.read_bytes()
            self.assertLess(guard.index(b"!oso_direct_request("), guard.index(b"return oso_shell_exit_map("))
            self.assertEqual(proc.read_bytes().count(b"OSO_SCRIPT_ALLOWED(hPerso,3,0u)"), 1)
            function = (src / "AI/Function.c").read_bytes()
            self.assertNotIn(b"oso_direct_", function.split(b"fn_p_stDistanceToPerso(", 1)[0])
            self.assertNotIn(b"g_hMainActor =", (src / "oso_direct_teleport.h").read_bytes())
            with self.assertRaisesRegex(ValueError, "already installed"):
                installer.install(tmp)


if __name__ == "__main__":
    unittest.main()
