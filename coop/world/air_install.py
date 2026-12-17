"""Install after the native interpreter and combat hooks."""
from pathlib import Path


def once(data, key, value):
    if data.count(key) != 1:
        raise ValueError(f"Missing/ambiguous air hook: {key!r}")
    return data.replace(key, value)


def operands(data, procedure):
    # Retain the engine's exact conversions, arithmetic, clamps and cursor.
    # Resolve storage at the operation, never swap the engine globals.
    start = b"/* 0x00470770 */" if procedure else b"/* 0x00475F90 */"
    end = b"/* 0x004708B0 */" if procedure else b"/* 0x00476130 */"
    before, body = data.split(start)
    body, after = body.split(end)
    if body.count(b"AI_AIR_xPoints") != (18 if procedure else 10):
        raise ValueError("Air operand count changed")
    body = body.replace(b"AI_AIR_xPointsMax", b"(*oso_max)").replace(b"AI_AIR_xPoints", b"(*oso_pts)")
    marker = b"    M_EvalNextParameter(&stParam);" if procedure else b"    switch (eFuncId)"
    setup = b"""    float *oso_pts=&AI_AIR_xPoints, *oso_max=&AI_AIR_xPointsMax;
    AI_tdstNodeInterpret *oso_site=p_stTree-1;
    float oso_before;
"""
    bind = b"""    oso_air_storage(p_SuperObjPerso,oso_site,&oso_pts,&oso_max);
    oso_before=*oso_pts;
"""
    body = once(body, marker, setup + (b"" if procedure else bind) + marker)
    if procedure:
        param = b"    xAirPoints = M_GetSetParam_xValue(&stParam);"
        body = once(body, param, param + b"\n" + bind)
        for line in (b"(*oso_pts) = xAirPoints;", b"(*oso_max) = xAirPoints;", b"(*oso_pts) = 0;"):
            body = once(body, line, line + b"""
            oso_air_done(p_SuperObjPerso,oso_site,oso_pts,oso_before,xAirPoints);""")
    else:
        marker = b"\n            (*oso_pts) = xValue;"
        body = once(body, marker, marker + b"""
            oso_air_done(p_SuperObjPerso,oso_site,oso_pts,oso_before,xNumberOfAirPoints);""")
    return before + b"""extern void oso_air_storage(void *,void *,float **,float **);
extern void oso_air_done(void *,void *,float *,float,float);
""" + start + body + end + after


def install(src):
    header = Path(__file__).with_name("oso_air.h")
    if (src/header.name).exists():
        raise ValueError("Air hooks already present")
    game, pool, ai, proc, func = (src/p for p in (
        "GAM/GameEng.c", "GAM/Always.c", "AI/Intell.c", "AI/Procedur.c", "AI/FuncRay2.c"))
    hook = b'#include "../oso_mushroom.h"'
    edits = {src/header.name: header.read_bytes(),
             game: once(game.read_bytes(), hook, hook+b'\n#include "../oso_air.h"'),
             pool: once(pool.read_bytes(), b"    oso_actor_teardown();",
                        b"    { extern void oso_air_reset(void); oso_air_reset(); }\n    oso_actor_teardown();")}
    key = b"extern void oso_pool_retired(unsigned long);"
    edits[pool] = once(edits[pool],key,key+b"""
uint64_t oso_air_serial(unsigned long rank,void *actor)
{
    if (rank>=sizeof oso_shots/sizeof *oso_shots || rank>=g_stAlways.ulMaxNumberOfAlways ||
        !g_stAlways.d_stAlwaysSuperObject || &g_stAlways.d_stAlwaysSuperObject[rank]!=actor) return 0;
    return oso_shots[rank].serial;
}""")
    raw = ai.read_bytes()
    # The ordinary rule dispatcher enters oso_collapse_rule, which chains
    # through oso_air_rule. Do not wrap the same interpreter call twice.
    key = b"    return p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);"
    raw = once(raw, key, b"""#ifdef RAYMAN2_REGRESS
    if (eKeyWordId==eKeyWord_MainActor && g_ucNRule<=2) {
        extern void oso_air_main(void *,void *,void *);
        AI_tdstNodeInterpret *next=p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso,p_stTree,p_stValue);
        oso_air_main(p_SuperObjPerso,p_stTree-1,M_GetSetParam_p_stEngineObjValue(p_stValue));
        return next;
    }
#endif
""" + key)
    key = b"    ucDepthInit = p_stTree->ucDepth;"
    edits[ai] = once(raw, key, b"""#ifdef RAYMAN2_REGRESS
    {
        extern void *oso_air_icon;
        extern AI_tdstNodeInterpret *oso_air_step(AI_tdstNodeInterpret *);
        if (p_SuperObjPerso==oso_air_icon && oso_air_icon && !(p_stTree=oso_air_step(p_stTree))) {
            M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
            return NULL;
        }
    }
#endif
""" + key)
    raw = operands(proc.read_bytes(), True)
    key = b"        if (!oso_impact_write(p_SuperObjPerso,hNewSuperObjPerso,hCollSet,"
    raw = once(raw, key, b"""        extern int oso_air_collider(void *,void *,void *,void *,int,int);
        if (ucPriority==255 && !oso_air_collider(p_SuperObjPerso,hNewSuperObjPerso,
            hCollSet,p_stTree,eProcedureId,0)) return p_stTree;
""" + key)
    for key in (b"fn_vCollSetSetColliderType(hCollSet, (unsigned char)stParam.uParam.cValue);",
                b"fn_vCollSetSetColliderReal(hCollSet, wIndex, M_ReturnParam_xValue(&stParam));"):
        raw = once(raw, key, key + b"""
            if (ucPriority==255) oso_air_collider(p_SuperObjPerso,hNewSuperObjPerso,
                hCollSet,p_stTree,eProcedureId,1);""")
    key = b"            (void) fn_ucSubHitPoints(oso_hp_object,ucValue);"
    edits[proc] = once(raw, key, b"""#ifdef RAYMAN2_REGRESS
            extern void oso_air_sub(void *,void *,void *,unsigned,unsigned);
            unsigned oso_hp_prior=oso_hp_actor ? oso_hp_object->h_StandardGame->ucHitPoints : 0;
#endif
""" + key + b"""
#ifdef RAYMAN2_REGRESS
            if (oso_hp_actor && ucValue==3)
                oso_air_sub(p_SuperObjPerso,oso_hp_actor,p_stTree,ucValue,oso_hp_prior);
#endif""")
    edits[func] = operands(func.read_bytes(), False)
    life = src/"oso_life.h"
    key = b"if (actor || oso_death_script) oso_death_mark(i,actor ? actor : oso_dying,actor!=NULL);"
    edits[life] = once(life.read_bytes(), key, b"""if (actor || oso_death_script) {
                extern void oso_air_mark(unsigned,void *,int);
                oso_death_mark(i,actor ? actor : oso_dying,actor!=NULL);
                oso_air_mark(i,actor ? actor : oso_dying,actor!=NULL);
            }""")
    for file, data in edits.items():
        file.write_bytes(data)
