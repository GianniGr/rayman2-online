"""Install after the existing PC macro hooks."""
from pathlib import Path


def splices(src):
    header = Path(__file__).with_name("oso_plum_expiry.h")
    if (src / header.name).exists():
        raise ValueError("Existing Plum expiry adapter")
    edits = {src / header.name: header.read_bytes()}

    def after(name, anchor, code):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_plum_expiry" in edits[path]:
                raise ValueError(f"{name}: partial Plum expiry install")
        raw = edits[path]
        if raw.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {anchor!r}")
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        edits[path] = raw.replace(anchor, anchor + code.replace(b"\n", nl))

    after("GAM/GameEng.c", b'#include "../oso_vent.h"', b'\n#include "../oso_plum_expiry.h"')
    after("AI/Intell.c", b"AI_tdstNodeInterpret *g_p_stTreeMacro;", b"""
#ifdef RAYMAN2_REGRESS
#define OSO_PLUM_EXPIRY
extern int oso_plum_expiry(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstNodeInterpret *,int);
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
    return edits


def install(src):
    for path, data in splices(src).items():
        path.write_bytes(data)
