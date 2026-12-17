"""Install after targeting.water_school.install(root), on a generated tree."""
from pathlib import Path


FILES_TO_EDIT = ("GAM/GameEng.c", "GAM/ia_dnm.c", "AI/Intell.c")


def instrument(name, data):
    if b"oso_mushroom" in data:
        raise ValueError(f"Existing or partial mushroom hook in {name}")
    nl = b"\r\n" if b"\r\n" in data else b"\n"

    def replace(src, before, after):
        anchor = before.replace(b"\n", nl)
        if src.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous {name} anchor {before[:60]!r}")
        return src.replace(anchor, after.replace(b"\n", nl))

    if name == "GAM/GameEng.c":
        anchor = b'#include "../oso_water_school.h"'
        return replace(data, anchor, anchor + b'\n#include "../oso_mushroom.h"')
    if name == "GAM/ia_dnm.c":
        # One native reaction, including its NoAI, distance and brain
        # counter checks. Mechanics still requires the original visibility.
        anchor = b"extern int oso_sector_controller_due(void *);"
        data = replace(data, anchor, anchor + b"\nextern int oso_mushroom_due(void *);")
        gate = b"if (oso_visible || oso_grapple_due(p_stSuperObj) || oso_sector_controller_due(p_stSuperObj))"
        return replace(data, gate, gate[:-1] + b" ||\n        oso_mushroom_due(p_stSuperObj))")
    if name != "AI/Intell.c":
        raise ValueError(name)

    # Keep the exported ABI and every ordinary/recursive evaluation unpinned.
    # The checked entry runs the very same interpreter, including OSO_OBSERVE.
    signature = b"""AI_tdstNodeInterpret *__cdecl fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *p_SuperObjPerso, AI_tdstNodeInterpret *p_stTree,
    AI_tdstGetSetParam *p_stValue)"""
    checked = signature[:-1].replace(b"fn_p_stIntelligenceEvalTreeEngine",
                                     b"oso_mushroom_eval") + b", void *oso_pin)"
    data = replace(data, signature + b"\n{", b"""extern int oso_mushroom_step(void *,AI_tdstNodeInterpret *);
extern int oso_mushroom_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                             AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
""" + checked + b";\n\n" + signature + b"""
{
    return oso_mushroom_eval(p_SuperObjPerso,p_stTree,p_stValue,NULL);
}

""" + checked + b"\n{")
    anchor = b"ComputeActionReturn:\n    ucDepthInit = p_stTree->ucDepth;"
    data = replace(data, anchor, b"""ComputeActionReturn:
    if (oso_pin && !oso_mushroom_step(oso_pin,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }
    ucDepthInit = p_stTree->ucDepth;""")
    anchor = b"""        p_stTree = fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, &stValue);
        ucReturn = (unsigned char)M_GetSetParam_ActionReturnValue(&stValue);"""
    return replace(data, anchor, b"""        {
            int oso_routed = 0;
            if (!cNRule && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries)
                oso_routed=oso_mushroom_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue);
            if (oso_routed<0) {
                M_Full_GetSetParam_ActionReturn(&stValue,C_TREE_FINISHED);
            } else if (!oso_routed) {
                p_stTree = fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, &stValue);
            }
        }
        ucReturn = (unsigned char)M_GetSetParam_ActionReturnValue(&stValue);""")


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = Path(__file__).with_name("oso_mushroom.h")
    dest = src / header.name
    if dest.exists():
        raise ValueError(f"Existing mushroom header in {src}")
    edits = {src/name: instrument(name, (src/name).read_bytes()) for name in FILES_TO_EDIT}
    edits[dest] = header.read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
