"""Install after the normal campaign, movement and checkpoint adapters."""
from pathlib import Path


def install(root):
    src = root / "Rayman2.exe/src"
    header = src / "oso_plum_relocation.h"
    if header.exists():
        raise ValueError("Plum relocation already installed")
    edits = {}

    def insert(name, anchor, code, before=False):
        path = src / name
        data = edits.get(path, path.read_bytes())
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        marker, extra = (s.encode("ascii").replace(b"\n", nl) for s in (anchor, code))
        if data.count(marker) != 1:
            raise ValueError(f"Missing or ambiguous Plum site {name}: {anchor!r}")
        edits[path] = data.replace(marker, extra+nl+marker if before else marker+nl+extra)

    insert("GAM/GameEng.c", '#include "../oso_eco_exit.h"', '#include "../oso_plum_relocation.h"')
    insert("GAM/GameEng.c", "static void oso_native_step(HIE_tdstSuperObject *hCharacter);",
           "static int oso_pr_held(HIE_tdstSuperObject *actor);")
    insert("GAM/GameEng.c", "    M_GetMSHandle(hCharacter, StandardGame)->ulLastTrame = ulTrameNow;",
           "    if (oso_pr_held(hCharacter)) return;")
    insert("GAM/GameEng.c", "        oso_eco_sync();", "        oso_pr_descent_tick();")
    insert("GAM/GameEng.c", "        if (!oso_encounter_waiting() && !oso_life_wiped()) oso_director_flush();",
           "        oso_pr_flush();", before=True)
    insert("GAM/Engine.c", "        { extern void oso_eco_reset(void); oso_eco_reset(); }",
           "        { extern void oso_pr_reset(void); oso_pr_reset(); }")
    insert("AI/Intell.c", "extern int oso_eco_running;", """extern struct OsoPrRun *oso_pr_run;
extern int oso_pr_step(void *,AI_tdstNodeInterpret *);
extern int oso_pr_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                       AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);""")
    insert("AI/Intell.c", "ComputeActionReturn:", """    if (oso_pr_run && !oso_pr_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }""")
    insert("AI/Intell.c", "            if (oso_routed<0) {", """            if (!oso_routed)
                oso_routed=oso_pr_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                       ucIndTabAction>=ucTableNbEntries);""", before=True)
    insert("AI/Function.c", "extern int oso_eco_running;", """extern struct OsoPrRun *oso_pr_run;
extern void oso_pr_sample(void *,void *,void *,void *,float);""")
    insert("AI/Function.c", "        if (oso_morb_fade_running) {", """        if (oso_pr_run)
            oso_pr_sample(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,
                          M_GetSetParam_xValue(p_stValue));""", before=True)
    call = "        MEC_vInitTranslation( p_stDynamics, hPerso, p_stVector ) ;"
    insert("AI/Procedur.c", call, """        extern struct OsoPrRun *oso_pr_run;
        extern int oso_pr_move(void *,void *,void *,void *,void *,int);
        if (oso_pr_run && !oso_pr_move(p_SuperObjPerso,hPerso,p_stTree,p_stDynamics,p_stVector,0))
            return p_stTree;""", before=True)
    insert("AI/Procedur.c", call, """        if (oso_pr_run)
            oso_pr_move(p_SuperObjPerso,hPerso,p_stTree,p_stDynamics,p_stVector,1);""")
    insert("AI/Cond.c", "                oso_clark_detected(p_SuperObjPerso,hCharacter2,*p_lValue!=0);",
           """                if (!*p_lValue) {
                    extern void *oso_pr_zone(void *,void *,void *,unsigned,void *);
                    HIE_tdstSuperObject *guest=oso_pr_zone(p_SuperObjPerso,hCharacter1,hCharacter2,
                                                           ucChannelNumber,p_stTree);
                    if (guest) *p_lValue=(long)fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(
                        hCharacter1,ucModuleOrCharacter,ucChannelNumber,guest);
                }""")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)
