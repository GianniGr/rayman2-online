"""Installer checks using minimal synthetic source, independent of game files."""
from pathlib import Path
import tempfile
import unittest

from targeting.water_school import FILES_TO_EDIT, install, instrument


BEFORE = {
    "GAM/GameEng.c": b'#include "../oso_combat.h"\n        oso_life_sync_roster();\n        oso_life_tick();',
    "GAM/Always.c": b"    oso_combat_reset();\n",
    "GAM/ia_dnm.c": b"if (oso_visible && hStdGame\n    && !(flags & GAM_C_CustBitNoMechanic))",
    "AI/Cond.c": (b"    MTH_tdxReal        xParam1, xParam2;\n\n    M_EvalNextTwoParameter();\n"
                  b"        *p_lValue = MTH_M_bLess(xParam1, xParam2);"),
    "AI/Intell.c": (b"    fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTreeMacro, p_stValue);\n"
                    b"ComputeActionReturn:\n    ucDepthInit = p_stTree->ucDepth;\n"
                    b"    p_stTree = fn_p_stEvalTree(p_SuperObjPerso, p_stTree, p_stValue);\n"
                    b"    ucActionReturn = fn_ucGetActionReturn(p_stValue,p_stTree,ucDepthInit);"),
}


class SchoolHooks(unittest.TestCase):
    def test_require_exact_anchors(self):
        self.assertEqual(set(FILES_TO_EDIT), set(BEFORE))
        for nl in (b"\n", b"\r\n"):
            for name, template in BEFORE.items():
                source = template.replace(b"\n", nl)
                patched = instrument(name, source)
                self.assertNotIn(b"\n", patched.replace(nl, b""))
                for bad in (b"", source * 2, patched):
                    with self.assertRaises(ValueError):
                        instrument(name, bad)

    def test_same_native_predicate_and_hero_action_dispatch(self):
        code = instrument("AI/Cond.c", BEFORE["AI/Cond.c"])
        self.assertEqual(code.count(b"M_EvalNextTwoParameter()"), 1)
        self.assertEqual(code.count(b"= MTH_M_bLess("), 1)
        self.assertIn(b"==eOperator_GetVectorZ", code)
        for i in (0, 1):
            self.assertIn(f"M_ucVarIdInterpret(oso_water_args+{i+1})=={i}".encode(), code)
        self.assertIn(b"oso_water_school(p_SuperObjPerso,(float)xParam2,*p_lValue)", code)
        code = instrument("AI/Intell.c", BEFORE["AI/Intell.c"])
        self.assertIn(b"ucDepthInit==1 && g_ucNRule==1 && !g_ucIsInMacro", code)
        self.assertIn(b"oso_water_pending(p_SuperObjPerso,g_p_stIntelligence)", code)
        self.assertIn(b"p_stTree-oso_camera==103 || p_stTree-oso_camera==127", code)
        self.assertIn(b"M_IsTheEndOfTree(p_stTree+1)", code)
        self.assertIn(b"g_ucNRule==1 && g_ucIsInMacro==1", code)
        self.assertIn(b"p_stTreeMacro==AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(p_stMacro))", code)
        self.assertIn(b"p_stTreeMacro=oso_water_macro(", code)
        self.assertLess(code.index(b"p_stTreeMacro=oso_water_macro("),
                        code.index(b"fn_p_stIntelligenceEvalTreeEngine("))
        self.assertEqual(code.count(b"fn_p_stIntelligenceEvalTreeEngine("), 1)
        self.assertIn(b"M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED)", code)
        self.assertEqual(code.count(b"fn_p_stEvalTree("), 1)
        self.assertLess(code.index(b"fn_p_stSkipThisArgument"), code.index(b"fn_ucGetActionReturn"))
        self.assertNotIn(b"CAM_fn_", code)

    def test_no_retail_data_and_no_partial_install(self):
        with tempfile.TemporaryDirectory() as folder:
            src = Path(folder) / "Rayman2.exe/src"
            for name, data in BEFORE.items():
                (src/name).parent.mkdir(parents=True, exist_ok=True)
                (src/name).write_bytes(data)
            final = FILES_TO_EDIT[-1]
            (src/final).write_bytes(b"unknown")
            with self.assertRaises(ValueError):
                install(folder)
            self.assertFalse((src/"oso_water_school.h").exists())
            for name in FILES_TO_EDIT[:-1]:
                self.assertEqual((src/name).read_bytes(), BEFORE[name])
            (src/final).write_bytes(BEFORE[final])
            install(folder)
            self.assertTrue((src/"oso_water_school.h").is_file())
            engine = (src/"GAM/GameEng.c").read_bytes()
            self.assertLess(engine.index(b"oso_life_sync_roster();"), engine.index(b"oso_water_arrivals();"))
            self.assertLess(engine.index(b"oso_water_arrivals();"), engine.index(b"oso_life_tick();"))
            self.assertLess(engine.index(b"oso_life_tick();"), engine.index(b"oso_water_update();"))
            self.assertIn(b"oso_water_reset();", (src/"GAM/Always.c").read_bytes())
            self.assertIn(b"!oso_water_pending(p_stSuperObj,NULL)", (src/"GAM/ia_dnm.c").read_bytes())
            with self.assertRaises(ValueError):
                install(folder)


if __name__ == "__main__":
    unittest.main()
