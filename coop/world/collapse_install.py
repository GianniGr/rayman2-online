"""Install after the rule adapters. Only wrap the ordinary rules-engine call."""
from pathlib import Path


DISPATCH = b"    return a_stTypeTable[M_GetTypeInterpret(p_stTree)].p_fn_p_stEvalTypePtr("
HOOK = b"""#ifdef RAYMAN2_REGRESS
    if (oso_collapse_running) {
        AI_tdstNodeInterpret *next=oso_collapse_node(p_SuperObjPerso,p_stTree,p_stValue);
        if (next) return next;
    }
#endif
"""


def instrument(name, data):
    if b"oso_collapse" in data:
        raise ValueError(f"{name}: existing or partial timed collapse hook")
    nl = b"\r\n" if b"\r\n" in data else b"\n"

    def replace(before, after):
        nonlocal data
        anchor = before.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {before!r}")
        data = data.replace(anchor, after.replace(b"\n", nl))

    if name == "GAM/GameEng.c":
        anchor = b'#include "../oso_colossus.h"'
        replace(anchor, anchor + b'\n#include "AI/ActConst.h"\n#include "../oso_collapse.h"')
    elif name == "AI/Intell.c":
        anchor = b"extern int oso_colossus_running;"
        replace(anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
extern struct OsoCollapseRun *oso_collapse_running;
extern AI_tdstNodeInterpret *oso_collapse_node(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,
                                              AI_tdstGetSetParam *);
extern AI_tdstNodeInterpret *oso_collapse_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                              AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);
#endif""")
        # Both operator subjects and procedure arguments use this dispatcher.
        replace(DISPATCH, HOOK + DISPATCH)
        anchor = b"""            } else if (!oso_routed) {
                p_stTree = fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, &stValue);"""
        replace(anchor, b"""            } else if (!oso_routed) {
#ifdef RAYMAN2_REGRESS
                p_stTree=oso_collapse_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                            ucIndTabAction<ucTableNbEntries);
#else
                p_stTree = fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTree, &stValue);
#endif""")
    else:
        raise ValueError(name)
    return data


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = src / "oso_collapse.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits = {src/name: instrument(name, (src/name).read_bytes())
             for name in ("GAM/GameEng.c", "AI/Intell.c")}
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
