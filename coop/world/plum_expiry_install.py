"""Install after the existing PC macro hooks."""
from pathlib import Path


def splices(src):
    edits = {}
    for name in ("oso_plum_expiry.h", "oso_plum_steer.h"):
        if (src / name).exists():
            raise ValueError(f"Existing Plum adapter: {name}")
        edits[src / name] = Path(__file__).with_name(name).read_bytes()

    def after(name, anchor, code):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_plum_expiry" in edits[path] or b"oso_plum_steer" in edits[path]:
                raise ValueError(f"{name}: partial Plum install")
        raw = edits[path]
        if raw.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {anchor!r}")
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        edits[path] = raw.replace(anchor, anchor + code.replace(b"\n", nl))

    after("GAM/GameEng.c", b'#include "../oso_vent.h"',
          b'\n#include "../oso_plum_expiry.h"\n#include "../oso_plum_steer.h"')
    after("AI/Intell.c", b"AI_tdstNodeInterpret *g_p_stTreeMacro;", b"""
#ifdef RAYMAN2_REGRESS
#define OSO_PLUM_EXPIRY
extern int oso_plum_expiry(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstNodeInterpret *,int);
#define OSO_PLUM_STEER
extern AI_tdstNodeInterpret *oso_plum_steer(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#endif""")
    # NULL follows the existing finished-macro path, including cursor cleanup
    # and continuation of the caller. Never touch a resumed action.
    after("AI/Intell.c",
          b"p_stTreeMacro=oso_water_macro(p_SuperObjPerso,g_p_stIntelligence,p_stTree,p_stTreeMacro);",
          b"""
#ifdef OSO_PLUM_EXPIRY
    if (g_ucIsInMacro==1 && !ucIsInSchedule && g_ucNRule<=3 && !(gcGlobAleat&1) &&
        ucIndTabAction>=AI_M_ActionTableNbEntries(g_p_stIntelligence) &&
        oso_plum_expiry(p_SuperObjPerso,p_stTree,p_stTreeMacro,gcGlobAleat))
        p_stTreeMacro=NULL;
#endif""")
    # The unmodified M0 and M8 have returned. Probe only a top-level If d22.
    after("AI/Intell.c", b"ucDepthInit = p_stTree->ucDepth;", b"""
#ifdef OSO_PLUM_STEER
    if (ucDepthInit==1 && !oso_pin && !g_ucIsInMacro && !ucIsInSchedule && g_ucNRule==1 &&
        !p_stTree->eType && !p_stTree->uParam.lValue && p_stTree[1].eType==11 &&
        p_stTree[1].uParam.lValue==22) {
        AI_tdstNodeInterpret *end=oso_plum_steer(p_SuperObjPerso,p_stTree,p_stValue);
        if (end) return end;
    }
#endif""")
    return edits


def install(src):
    for path, data in splices(src).items():
        path.write_bytes(data)
