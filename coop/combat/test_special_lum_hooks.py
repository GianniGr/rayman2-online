"""Installer anchor and receipt regressions, entirely offline."""
from pathlib import Path
import tempfile
import unittest

from combat.install import hp_functions, procedures, special_lum_hooks
from combat.test_hooks import EXPRESSIONS, PROCEDURES
from world.special_lum_profiles import receipt


class SpecialLumHooks(unittest.TestCase):
    def test_expression_redirect_and_post_set_witness_are_narrow(self):
        for nl in (b"\n", b"\r\n"):
            case = b"case eFunc_GetHitPointsMax:\n        lValue = (long)fn_ucGetHitPointsMax(p_stObject);\n"
            expr = hp_functions((case + EXPRESSIONS).replace(b"\n", nl))
            proc = procedures(PROCEDURES.replace(b"\n", nl))
            hp, fn = special_lum_hooks(proc, expr)
            self.assertEqual(fn.count(b"fn_ucGetHitPointsMax("), expr.count(b"fn_ucGetHitPointsMax("))
            self.assertEqual(fn.count(b"p_stObject = oso_special_lum_max("), 1)
            self.assertLess(fn.index(b"p_stObject = oso_special_lum_max("), fn.index(b"fn_ucGetHitPointsMax("))
            start = hp.index(b"if (!oso_special_lum_allow(")
            sites = (b"oso_hp_token = oso_combat_begin(", b"if (oso_hp_token >= 0)",
                     b"fn_vSetHitPoints(oso_hp_object,ucValue);", b"oso_special_lum_set(p_SuperObjPerso,",
                     b"oso_razor_set(p_SuperObjPerso,", b"oso_combat_end(oso_hp_actor,")
            order = [hp.index(s, start) for s in sites]
            self.assertEqual(order, sorted(order))
            self.assertEqual(hp.count(b"fn_vSetHitPoints("), 1)
            self.assertNotIn(b"\n", (hp + fn).replace(nl, b""))
            for bad in ((hp, fn), (proc, expr*2), (proc, expr.replace(b"case ", b"other ")),
                        (proc.replace(b"if (oso_hp_token >= 0)", b"if (1)"), expr)):
                with self.assertRaises(ValueError):
                    special_lum_hooks(*bad)

    def test_no_inferred_heal_from_contact_and_no_yellow(self):
        claim = "SPECIAL Morb_00 71 106 4 12345 1014 16 2097168 7 15 15 0 255\n"
        contact = "CONTACT Morb_00 71 106 1 4 1 2 0 1\n"
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "credit.log"
            path.write_text(claim + contact)
            self.assertEqual(receipt(path), (71, 4, 7, 15))
            for bad in (contact, claim, claim*2 + contact, claim + contact.replace("1 4 1", "1 3 1"),
                        claim.replace("2097168", "2097169") + contact,
                        claim.replace("7 15 15", "7 13 15") + contact,
                        claim + contact + "YELLOW Morb_00 71 106 3 10 9\n"):
                path.write_text(bad)
                with self.assertRaises(ValueError):
                    receipt(path)
