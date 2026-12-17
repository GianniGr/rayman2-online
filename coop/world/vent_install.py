"""Install after the existing actor and native rule hooks."""
from pathlib import Path


def install(src):
    header = Path(__file__).with_name("oso_vent.h")
    if (src / header.name).exists():
        raise ValueError("Existing vent adapter")
    edits = {src / header.name: header.read_bytes()}

    def splice(name, anchor, code):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_vent_" in edits[path]:
                raise ValueError(f"{name}: partial vent install")
        raw = edits[path]
        if raw.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {anchor!r}")
        edits[path] = raw.replace(anchor, code.replace(b"\n", b"\r\n" if b"\r\n" in raw else b"\n"))

    anchor = b'#include "../oso_teensie_portal.h"'
    splice("GAM/GameEng.c", anchor, anchor + b'\n#include "../oso_vent.h"')
    for when in (b"begin", b"end"):
        anchor = b"        oso_guide_watch_" + when + b"();"
        splice("GAM/GameEng.c", anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
        oso_vent_%s();
#endif""" % when)
    anchor = b"    oso_actor_teardown();"
    splice("GAM/Always.c", anchor, b"""#ifdef RAYMAN2_REGRESS
    { extern void oso_vent_reset(void); oso_vent_reset(); }
#endif
""" + anchor)
    anchor = b'#include "../oso_actors.h"'
    splice("GAM/Always.c", anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
unsigned long oso_vent_tick(void) { return oso_steps; }
/* TIMED sample actually applied to this guest. Neutral is valid; a
 * missing/expired mail record or a previous socket is not. */
unsigned long oso_vent_sample(unsigned seat)
{
    const OsoInputAge *a;
    if (seat<2 || seat>4) return 0;
    a=&oso_applied[seat-1];
    return a->valid && a->seen && a->sampled && a->seq && a->age<15 &&
        a->raw==oso_actor_keys((int)seat) ? a->generation : 0;
}
int oso_vent_clone(unsigned seat,HIE_tdstSuperObject *so)
{
    unsigned long rank;
    struct tdstEngineObject_ *obj;
    OsoClone *c;
    if (seat<2 || seat>4 || !so || so!=oso_player_actor(seat) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_StandardGame ||
        !(g_stAlways.d_stAlwaysSuperObject)) return 0;
    rank=M_ObjectGetPersonalType(obj)-C_AlwaysObjectType;
    c=oso_clones+seat-1;
    return rank<g_stAlways.ulMaxNumberOfAlways && so==g_stAlways.d_stAlwaysSuperObject+rank &&
        obj->h_Brain==&c->brain && c->brain.p_stMind==&c->mind && c->mind.p_stDsgMem==&c->dsg &&
        c->dsg.p_cDsgMemBuffer==c->vars.data && c->dsg.p_cDsgMemBufferInit==c->initial.data &&
        c->mind.p_stIntelligence==c->intel && c->mind.p_stReflex==c->intel+1 &&
        c->intel[0].p_stActionTable==c->tables && c->intel[1].p_stActionTable==c->tables+1 &&
        c->tables[0].p_stEntry==c->entries[0] && c->tables[1].p_stEntry==c->entries[1];
}
#endif""")
    anchor = b"            if (oso_routed<0) {"
    splice("AI/Intell.c", anchor, b"""#ifdef RAYMAN2_REGRESS
            if (!oso_routed && ucIndTabAction>=ucTableNbEntries && cNRule<=1) {
                extern int oso_vent_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                         AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
                oso_routed=oso_vent_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue);
            }
#endif
""" + anchor)
    # Each projection survives at most one actual guest reaction. Do not
    # widen visibility, brain, mechanic, or identity-card dispatch gates.
    anchor = b"extern void oso_guide_watch_stage(void *,const char *);"
    splice("GAM/ia_dnm.c", anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
extern void oso_vent_stage(HIE_tdstSuperObject *,unsigned);
extern void oso_vent_seen(HIE_tdstSuperObject *,unsigned);
#endif""")
    for i, marker in enumerate((b'    oso_guide_watch_stage(p_stSuperObj,"react");',
                                b'            oso_guide_watch_stage(p_stSuperObj,"think");')):
        splice("GAM/ia_dnm.c", marker, marker + b"""
#ifdef RAYMAN2_REGRESS
    oso_vent_seen(p_stSuperObj,%d);
#endif""" % i)
    for anchor, stage, before in (
        (b"    if (!fn_bDoReflexPerso(p_stSuperObj))", 1, True),
        (b"                fn_bDoIntelligencePerso(p_stSuperObj);", 2, False),
        (b'        oso_guide_watch_stage(p_stSuperObj,"dispatch");', 3, True),
        (b'        oso_guide_watch_stage(p_stSuperObj,"returned");', 4, False),
    ):
        if stage == 2:
            data = edits[src / "GAM/ia_dnm.c"]
            anchor += b"\r\n    }" if b"\r\n" in data else b"\n    }"
        hook = b"#ifdef RAYMAN2_REGRESS\n%soso_vent_stage(p_stSuperObj,%d);\n#endif" % (
            b"    " if stage <= 2 else b"        ", stage)
        line = anchor.replace(b"\r\n", b"\n")
        splice("GAM/ia_dnm.c", anchor, hook + b"\n" + line if before else line + b"\n" + hook)
    # Keep the existing priority-one conditional intact (one unbraced statement).
    anchor = b"                MEC_RT_fn_vAddStream(p_stDynamic, M_xGetFrameLength(g_stEngineStructure.stEngineTimer), 0  );"
    splice("MEC/MECBase.c", anchor, b"""            {
#ifdef RAYMAN2_REGRESS
                extern void oso_vent_added(DNM_tdstDynamics *,float);
                extern int oso_vent_tracing;
                float beforeZ=oso_vent_tracing ?
                    POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetCurrentMatrix(p_stDynamic))->xZ : 0.f;
#endif
""" + anchor + b"""
#ifdef RAYMAN2_REGRESS
                if (oso_vent_tracing) oso_vent_added(p_stDynamic,beforeZ);
#endif
            }""")
    for path, data in edits.items():
        path.write_bytes(data)
