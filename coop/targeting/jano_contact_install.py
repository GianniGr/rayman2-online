"""Install on a generated PC checkout after campaign/morb_fade_install.py."""
from pathlib import Path
import sys


def foutch_hooks(insert):
    insert("GAM/GameEng.c", b'#include "../oso_jano_contact.h"',
           b'#ifdef RAYMAN2_REGRESS\n#include "../oso_foutch_contact.h"\n#endif')
    insert("AI/Function.c", b"                    oso_jano_contact_spawn(p_SuperObjPerso,p_SuperObjPersoGenerated,p_stTree);",
           b"""#ifdef RAYMAN2_REGRESS
                    { extern void oso_foutch_child(void *,void *,void *);
                      oso_foutch_child(p_SuperObjPerso,p_SuperObjPersoGenerated,p_stTree); }
#endif""")
    insert("AI/Intell.c", b"ComputeActionReturn:", b"""#ifdef RAYMAN2_REGRESS
    {
        extern void *oso_foutch_running;
        extern int oso_foutch_step(AI_tdstNodeInterpret *);
        if (oso_foutch_running && oso_foutch_running==p_SuperObjPerso && !oso_foutch_step(p_stTree)) {
            M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
            return p_stTree;
        }
    }
#endif""")
    insert("AI/Intell.c", b"            if (!oso_routed && cNRule==1)\n"
           b"                oso_routed=oso_jano_contact_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,",
           b"""#ifdef RAYMAN2_REGRESS
            if (!oso_routed && cNRule==2) {
                extern int oso_foutch_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                            AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);
                oso_routed=oso_foutch_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                            ucIndTabAction>=ucTableNbEntries);
            }
#endif""", before=True)


def patch(src):
    """Validate all five translation units before writing any file."""
    edits = {}

    def insert(name, anchor, code, *, before=False):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_jano_contact" in edits[path]:
                raise ValueError(f"Existing Jano contact hook in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        if anchor not in data:
            anchor = anchor.replace(b"\n", nl)
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous Jano contact anchor in {name}: {anchor!r}")
        code = code.replace(b"\n", nl)
        edits[path] = data.replace(anchor, code + nl + anchor if before else anchor + nl + code)

    insert("GAM/GameEng.c", b'#include "../oso_morb_fade.h"', b'#include "../oso_jano_contact.h"')
    insert("GAM/Engine.c", b"        { extern void oso_morb_fade_reset(void); oso_morb_fade_reset(); }",
           b"        { extern void oso_jano_contact_reset(void); oso_jano_contact_reset(); }")
    insert("GAM/Always.c", b'#include "../oso_combat_pool.h"', b"""#define OSO_JANO_CONTACT_POOL
#include "../oso_jano_contact.h"
#undef OSO_JANO_CONTACT_POOL
extern void oso_jano_contact_forget(unsigned long);
extern void oso_jano_contact_reset(void);""")
    insert("GAM/Always.c", b"    oso_combat_reset();", b"    oso_jano_contact_reset();", before=True)
    insert("GAM/Always.c", b"    oso_forget_generator(ulRank);",
           b"    oso_jano_contact_forget(ulRank);", before=True)
    insert("GAM/Always.c", b"            oso_record_generator(i, h_stSuperObject, _hGenerator);",
           b"            oso_jano_contact_forget(i);", before=True)
    insert("AI/Function.c", b"extern int oso_morb_fade_running;", b"""extern int oso_jano_contact_running;
extern void oso_jano_contact_spawn(void *,void *,void *);
extern void oso_jano_contact_sample(void *,void *,void *,void *,float);""")
    insert("AI/Function.c",
           b"p_SuperObjPersoGenerated = fn_p_stAllocateAlways(otObjectModelType, gp_stDynamicWorld, p_SuperObjPerso, 0, &stMatrix);",
           b"                    oso_jano_contact_spawn(p_SuperObjPerso,p_SuperObjPersoGenerated,p_stTree);")
    insert("AI/Function.c",
           b'        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"PORTAL_CENTER_SEAT",seat);\n'
           b'        M_Full_GetSetParam_Float(p_stValue, seat ? MTH_fn_fSquareRootOpt(best) : MTH_C_InfinitPlus);',
           b"""        if (oso_jano_contact_running)
            oso_jano_contact_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,
                                    M_GetSetParam_xValue(p_stValue));""")
    insert("AI/Intell.c", b"extern int oso_morb_fade_running;", b"""extern int oso_jano_contact_running;
extern int oso_jano_contact_step(void *,AI_tdstNodeInterpret *);
extern int oso_jano_contact_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                 AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);""")
    insert("AI/Intell.c", b"ComputeActionReturn:", b"""    if (oso_jano_contact_running && !oso_jano_contact_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }""")
    insert("AI/Intell.c", b"            if (oso_routed<0) {", b"""            if (!oso_routed && cNRule==1)
                oso_routed=oso_jano_contact_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                                ucIndTabAction>=ucTableNbEntries);""", before=True)
    foutch_hooks(insert)
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_jano_contact.h"
    if header.exists():
        raise ValueError("Existing Jano contact header")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    fire = src / "oso_foutch_contact.h"
    if fire.exists():
        raise ValueError("Existing Foutch contact header")
    edits[fire] = Path(__file__).with_name(fire.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
