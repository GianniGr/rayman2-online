"""Pair 39. Install after FRH and existing collider guards. Both roles share source."""
from hashlib import sha256

HOST = b"#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n"
GAME, POOL, FUNC, INTEL, PROC = "GAM/GameEng.c", "GAM/Always.c", "AI/Function.c", "AI/Intell.c", "AI/Procedur.c"
UNITS = GAME, POOL, FUNC, INTEL, PROC
BODY = b'/* Host GameEng.c after the P528 helpers. No changes to AI data or pool ownership. */\n#include "AI/List.h"\nextern uint64_t oso_hatch_live(unsigned long,void *,void *);\n\ntypedef struct {\n    HIE_tdstSuperObject *actor,*generator,*world,*ray;\n    AI_tdstMind *mind;\n    AI_tdstAIModel *model;\n    uint64_t serial,parent;\n    unsigned long visit;\n    long submap;\n} OsoHatchSpawn;\nstatic OsoHatchSpawn oso_hatch_slots[1024];\n\n/* PC depth, type and operand, ignoring relocated addresses and cached skips.\n * Bind both GenerateObject templates and the casts separately. */\nstatic int oso_hatch_shape(AI_tdstNodeInterpret *t,unsigned count,uint32_t expected)\n{\n    uint32_t h=2166136261u;\n    if (!t) return 0;\n    for (unsigned i=0;i<count;i++) {\n        unsigned kind=t[i].eType;\n        if ((!t[i].ucDepth)!=(i+1==count) || (kind==8)!=(i+1==count)) return 0;\n        h=(h^t[i].ucDepth)*16777619u;\n        h=(h^kind)*16777619u;\n        if (kind!=23 && kind!=24 && kind!=28 && kind!=30 && kind!=32 && kind!=35)\n            h^=(uint32_t)t[i].uParam.lValue;\n        h*=16777619u;\n    }\n    return h==expected;\n}\n\nstatic AI_tdstNodeInterpret *oso_hatch_rule(AI_tdstMind *m,unsigned count,unsigned phase,\n                                            unsigned rules,unsigned rule)\n{\n    AI_tdstIntelligence *ai;\n    AI_tdstScriptAI *table;\n    AI_tdstComport *c;\n    if (!m || !m->p_stAIModel || !(ai=m->p_stIntelligence) ||\n        ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||\n        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=count ||\n        !(c=table->p_stComport) || ai->p_stCurrentComport!=c+phase-1) return NULL;\n    c+=phase-1;\n    if (c->ucNbRules!=rules || c->p_stSchedule || !c->p_stRules) return NULL;\n    return c->p_stRules[rule-1].p_stNodeInterpret;\n}\n\nstatic int oso_hatch_host(void)\n{\n    return !strcmp(g_stEngineStructure.szLevelName,"Bast_20") && oso_frh_play() &&\n           g_p_stIntelligence && !ucIsInSchedule && !g_ucIsInMacro;\n}\n\n/* Numeric IDs are only authoritative for unique fixed actors. Include the\n * inactive root in the census, while requiring the actual participant live. */\nstatic int oso_hatch_unique(HIE_tdstSuperObject *actor,long id)\n{\n    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};\n    int seen=0;\n    if (!roots[0] || !roots[1] || roots[0]==roots[1] || actor->hFatherDyn!=roots[0]) return 0;\n    for (unsigned r=0;r<2;r++) {\n        long left=roots[r]->lNumberOfElementsDyn;\n        HIE_tdstSuperObject *prev=NULL;\n        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {\n            MS_tdxHandleToStandardGame st;\n            if (left<=0 || so->hFatherDyn!=roots[r] || so->hPrevBrotherDyn!=prev) return 0;\n            --left;\n            prev=so;\n            st=oso_std(so);\n            if (!st || st->otObjectPersonalType!=id-1) continue;\n            if (so!=actor || seen) return 0;\n            seen=1;\n        }\n        if (left || roots[r]->hLastElementDyn!=prev) return 0;\n    }\n    return seen;\n}\n\nstatic int oso_hatch_index(HIE_tdstSuperObject *so,int family,int model)\n{\n    MS_tdxHandleToStandardGame st=oso_std(so);\n    if (!st || st->h_SuperObject!=so || !so->hGlobalMatrix ||\n        st->otObjectFamilyType!=family || st->otObjectModelType!=model ||\n        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=(GAM_C_Always|GAM_C_Active) ||\n        st->otObjectPersonalType<C_AlwaysObjectType ||\n        st->otObjectPersonalType>=C_AlwaysObjectType+1024) return -1;\n    return st->otObjectPersonalType-C_AlwaysObjectType;\n}\n\nstatic OsoHatchSpawn *oso_hatch_current(HIE_tdstSuperObject *actor,int flash)\n{\n    int i=flash ? oso_hatch_index(actor,10,10) : oso_hatch_index(actor,11,14);\n    OsoHatchSpawn *s;\n    if (i<0) return NULL;\n    s=oso_hatch_slots+i;\n    if (!s->serial || s->actor!=actor || (!!s->parent)!=flash ||\n        s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor ||\n        s->submap!=g_stEngineStructure.lSubMapNumber || s->visit!=oso_scene_visit() ||\n        s->serial!=oso_hatch_live(i,actor,s->generator) ||\n        s->mind!=oso_bast_mind(HIE_fn_hGetSuperObjectObject(actor)) ||\n        s->model!=s->mind->p_stAIModel || s->mind->p_stIntelligence!=g_p_stIntelligence) return NULL;\n    return s;\n}\n\n/* Observe only the actual return of AllocateAlways in GenerateObject. The\n * barrel kills itself after creating Flash; retain its proven serial at birth,\n * never follow its address after release. Multiple throws can overlap. */\nvoid oso_hatch_spawn(HIE_tdstSuperObject *actor,tdstEngineObject *model,HIE_tdstSuperObject *child,\n                     AI_tdstNodeInterpret *next,uint64_t before)\n{\n    int i;\n    OsoHatchSpawn s={0},*parent;\n    AI_tdstNodeInterpret *t;\n    AI_tdstMind *prototype;\n    MS_tdxHandleToStandardGame st;\n    if (!child || !actor || !model || !oso_hatch_host()) return;\n    if ((i=oso_hatch_index(child,11,14))>=0) {\n        OsoBastBarrel r={0};\n        r.pirate=actor;\n        r.child=child;\n        r.model=model;\n        r.tree=oso_bast_script(actor,g_p_stIntelligence);\n        if (!r.tree || next!=r.tree+32 || !oso_frh_ray(actor,0) || !oso_hatch_unique(actor,53) ||\n            !(s.serial=oso_bast_allocation(&r))) return;\n    } else if ((i=oso_hatch_index(child,10,10))>=0) {\n        if (g_ucNRule!=3 || !(parent=oso_hatch_current(actor,0)) ||\n            !(t=oso_hatch_rule(parent->mind,2,2,4,3)) || !oso_hatch_shape(t,33,0x5cd95aa3u) ||\n            next!=t+19 || t[17].uParam.p_stEngObjValue!=model ||\n            !(st=model->h_StandardGame) || st->otObjectPersonalType!=10 ||\n            st->otObjectFamilyType!=10 || st->otObjectModelType!=10 || !(st->ucMiscFlags&GAM_C_Always) ||\n            !(prototype=oso_bast_mind(model)) || !prototype->p_stAIModel ||\n            t[26].uParam.p_stModel!=prototype->p_stAIModel ||\n            !(s.serial=oso_bast_barrel_serial(i,child,actor))) return;\n        s.parent=parent->serial;\n    } else return;\n    if (s.serial<=before || s.parent>before ||\n        !(s.mind=oso_bast_mind(HIE_fn_hGetSuperObjectObject(child))) ||\n        !(s.model=s.mind->p_stAIModel) || !(prototype=oso_bast_mind(model)) ||\n        s.model!=prototype->p_stAIModel || s.mind==prototype ||\n        s.mind->p_stDsgMem==prototype->p_stDsgMem) return;\n    s.actor=child;\n    s.generator=actor;\n    s.world=gp_stDynamicWorld;\n    s.ray=g_stEngineStructure.g_hMainActor;\n    s.visit=oso_scene_visit();\n    s.submap=g_stEngineStructure.lSubMapNumber;\n    oso_hatch_slots[i]=s;\n}\n\ntypedef struct {\n    HIE_tdstSuperObject *flash,*panel,*contacts[10];\n    AI_tdstNodeInterpret *tree;\n    tdstList *list;\n    void *collider,*original;\n    OsoChargePilot clones[3];\n    uint64_t serial;\n    unsigned long frame;\n    unsigned count,seats,step;\n    AI_tdstGetSetParam values[3];\n} OsoHatchReport;\nstatic OsoHatchReport oso_hatch;\n\nvoid oso_hatch_end(void) { oso_hatch.flash=NULL; }\nvoid oso_hatch_reset(void)\n{\n    oso_hatch_end();\n    memset(oso_hatch_slots,0,sizeof oso_hatch_slots);\n}\n\nstatic int oso_hatch_panel(HIE_tdstSuperObject *so)\n{\n    MS_tdxHandleToStandardGame st=oso_std(so);\n    return st && st->otObjectPersonalType==43 && st->otObjectFamilyType==16 &&\n        st->otObjectModelType==22 && so->hFatherDyn==gp_stDynamicWorld &&\n        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))==GAM_C_Active &&\n        !(st->ulCustomBits&GAM_C_CustBitAIUser1) && so->hGlobalMatrix &&\n        !HIE_fn_SO_bIsSuperimposed(so) && M_GetMSHandle(so,CollSet) && oso_scenery_bound(so) &&\n        oso_hatch_unique(so,44) &&\n        oso_hatch_shape(oso_hatch_rule(oso_bast_mind(HIE_fn_hGetSuperObjectObject(so)),3,2,1,1),\n                        30,0xd13e3949u);\n}\n\nstatic char *oso_hatch_data(OsoHatchSpawn *s,tdstList *list)\n{\n    static const unsigned offsets[]={0,76,4,8,12,16,20,32},types[]={7,0,9,5,9,9,11,10};\n    AI_tdstDsgVarInfo *v=oso_bast_fields(s->mind,77,8);\n    HIE_tdstSuperObject *ray;\n    char *d;\n    if (!v || !list) return NULL;\n    for (unsigned i=0;i<8;i++) if (v[i].ulOffsetInDsgMem!=offsets[i] ||\n        (unsigned)v[i].eDsgVarTypeId!=types[i] || v[i].eSaveType) return NULL;\n    d=s->mind->p_stDsgMem->p_cDsgMemBuffer;\n    memcpy(&ray,d+4,sizeof ray);\n    return d[76]==1 && ray==s->ray && list==(tdstList *)(d+32) && list->ucMaxSize==10 &&\n           list->ucNbElt<=10 ? d : NULL;\n}\n\n/* Called directly after the native, bounded ZDE walk. The sole eligible\n * secondary recipient is the first non-hero the single-player head rule\n * would have chosen. No search past an unrelated actor, even another panel. */\nvoid oso_hatch_list(HIE_tdstSuperObject *actor,tdstList *list,AI_tdstNodeInterpret *next,\n                    int kind,int zone,unsigned mask)\n{\n    OsoHatchSpawn *s;\n    OsoHatchReport r={0};\n    unsigned skip,seen=0;\n    oso_hatch_end();\n    if (kind || zone!=1 || mask!=1 || !oso_hatch_host() || g_ucNRule!=1 ||\n        !(s=oso_hatch_current(actor,1)) || !oso_hatch_data(s,list) ||\n        !(r.tree=oso_hatch_rule(s->mind,4,4,1,1)) || !oso_hatch_shape(r.tree,129,0x045b3da4u) ||\n        next!=r.tree+57 || list->ucNbElt<2) return;\n    skip=list->d_TabElt[0]==s->ray;\n    r.count=list->ucNbElt-skip;\n    if (r.count<2) return;\n    memcpy(r.contacts,list->d_TabElt+skip,r.count*sizeof *r.contacts);\n    for (unsigned i=0;i<list->ucNbElt;i++) {\n        HIE_tdstSuperObject *so=list->d_TabElt[i];\n        int seat;\n        if (!so || so==actor) return;\n        for (unsigned j=0;j<i;j++) if (so==list->d_TabElt[j]) return;\n        if (r.panel) {\n            if (oso_std(so) && oso_std(so)->otObjectPersonalType==43) return;\n            continue;\n        }\n        if (so==s->ray) continue;\n        for (seat=2;seat<=4;seat++) if (so==oso_player_actor(seat)) break;\n        if (seat>4) {\n            if (!seen || !oso_hatch_panel(so)) return;\n            r.panel=so;\n            r.collider=M_GetMSHandle(so,CollSet);\n            continue;\n        }\n        if (!oso_frh_pilot(seat,&r.clones[seat-2]) || r.clones[seat-2].hero!=so) return;\n        seen|=1u<<(seat-2);\n    }\n    if (!r.panel || !(r.original=M_GetMSHandle(r.contacts[0],CollSet)) ||\n        r.original==r.collider || r.collider==M_GetMSHandle(actor,CollSet)) return;\n    for (int seat=1;seat<=4;seat++) {\n        HIE_tdstSuperObject *hero=oso_player_actor(seat);\n        if (hero && (!oso_std(hero) || hero==r.panel || r.collider==M_GetMSHandle(hero,CollSet))) return;\n    }\n    r.seats=seen;\n    r.flash=actor;\n    r.serial=s->serial;\n    r.frame=GAM_g_ulEngineTrameNumber;\n    r.list=list;\n    oso_hatch=r;\n}\n\nextern void oso_hatch_deliver(HIE_tdstSuperObject *,HIE_tdstSuperObject *,AI_tdstNodeInterpret *,\n                              AI_tdstGetSetParam *);\n\n/* Every callback is after an accepted original write, including its hooks.\n * Consume the evidence before reusing the PC write block. */\nvoid oso_hatch_field(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *dest,void *collider,\n                     AI_tdstNodeInterpret *next,int proc,unsigned priority,int index,\n                     AI_tdstGetSetParam *value)\n{\n    static const unsigned ends[]={110,116,122};\n    OsoHatchReport *r=&oso_hatch;\n    OsoHatchSpawn *s;\n    HIE_tdstSuperObject *d5;\n    char *data;\n    if (!r->flash) return;\n    if (actor!=r->flash || dest!=r->contacts[0] || collider!=r->original ||\n        priority!=100 || proc!=232+(int)r->step || index!=(r->step ? 0 : -1) ||\n        next!=r->tree+ends[r->step] || r->frame!=GAM_g_ulEngineTrameNumber ||\n        !oso_hatch_host() || g_ucNRule!=1 || !(s=oso_hatch_current(actor,1)) ||\n        s->serial!=r->serial || oso_hatch_rule(s->mind,4,4,1,1)!=r->tree ||\n        !(data=oso_hatch_data(s,r->list)) || r->list->ucNbElt!=r->count ||\n        memcmp(r->contacts,r->list->d_TabElt,r->count*sizeof *r->contacts)) goto discard;\n    memcpy(&d5,data+16,sizeof d5);\n    if (d5!=dest || (!r->step && value->uParam.cValue!=5) ||\n        (r->step==1 && memcmp(data+20,value->uParam.a_xVectorValue,12)) ||\n        (r->step==2 && (value->eType!=E_vt_Float || value->uParam.xValue!=5.0f))) goto discard;\n    r->values[r->step++]=*value;\n    if (r->step!=3) return;\n    oso_hatch_end();\n    for (unsigned i=0;i<3;i++) if ((r->seats&(1u<<i)) && !oso_frh_same(&r->clones[i])) return;\n    if (oso_hatch_panel(r->panel) && M_GetMSHandle(r->panel,CollSet)==r->collider &&\n        oso_hatch_shape(r->tree,129,0x045b3da4u))\n        oso_hatch_deliver(actor,r->panel,r->tree,r->values);\n    return;\ndiscard:\n    oso_hatch_end();\n}\n'


def hooks(raw):
    yield GAME, b'#include "../oso_bast_gunner.h"\n', BODY
    yield POOL, b'#undef OSO_BAST_BARREL_POOL\n', b"""uint64_t oso_hatch_live(unsigned long i,void *actor,void *generator)
{
    const OsoShotOwner *entry;
    if (i>=sizeof oso_shots/sizeof *oso_shots || i>=g_stAlways.ulMaxNumberOfAlways ||
        !g_stAlways.d_stAlwaysSuperObject || !g_stAlways.d_hAlwaysGenerator ||
        actor!=&g_stAlways.d_stAlwaysSuperObject[i] || generator!=g_stAlways.d_hAlwaysGenerator[i]) return 0;
    entry=&oso_shots[i];
    return entry->seat || entry->lease || entry->parent || entry->actor || entry->creator ||
           entry->generator ? 0 : entry->serial;
}
"""
    yield POOL, b"    memset(oso_shots, 0, sizeof oso_shots);\n", b"""    { extern void oso_hatch_reset(void); oso_hatch_reset(); }
"""
    yield FUNC, b"                    p_SuperObjPersoGenerated = fn_p_stAllocateAlways(otObjectModelType, gp_stDynamicWorld, p_SuperObjPerso, 0, &stMatrix);\n", b"""                    { extern void oso_hatch_spawn(HIE_tdstSuperObject *,tdstEngineObject *,
                          HIE_tdstSuperObject *,AI_tdstNodeInterpret *,uint64_t);
                      oso_hatch_spawn(p_SuperObjPerso,p_stEngineObject,p_SuperObjPersoGenerated,
                                      p_stTree,oso_rolling_epoch); }
"""
    # This boundary encloses the default dispatch of Flash I4 (no continuation).
    yield INTEL, b"""                p_stTree=oso_frh_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                            ucIndTabAction<ucTableNbEntries);
""", b"""                { extern void oso_hatch_end(void); oso_hatch_end(); }
"""
    yield PROC, b"            fn_vAffectZdeInList(p_stList, p_SuperObjPerso, iZdx, xIndex, xMask);\n", b"""            { extern void oso_hatch_list(HIE_tdstSuperObject *,tdstList *,AI_tdstNodeInterpret *,int,int,unsigned);
              oso_hatch_list(p_SuperObjPerso,p_stList,p_stTree,iZdx,xIndex,xMask); }
"""
    # Preserve the original setter path byte-for-byte, just observe successful
    # fields. Use its exact guarded block again, with each original next node.
    anchor = b"    if (hCollSet && ucPriority >= fn_ucCollSetGetColliderPriority(hCollSet))\n"
    end = b"    return p_stTree;\n}\n\n/* 0x00469C70 */"
    block = raw[raw.index(anchor):raw.index(end, raw.index(anchor))]
    if sha256(block).hexdigest() != "9dd58cdd4db5992cf698b1b7ba99b18a83a80b6c4e3954bd7e2e4cc3a11cfcb4":
        raise ValueError("Unreviewed PC report guards")
    yield PROC, block[:-6], b"""        { extern void oso_hatch_field(HIE_tdstSuperObject *,HIE_tdstSuperObject *,void *,
              AI_tdstNodeInterpret *,int,unsigned,int,AI_tdstGetSetParam *);
          oso_hatch_field(p_SuperObjPerso,hNewSuperObjPerso,hCollSet,p_stTree,eProcedureId,
                          ucPriority,wIndex,&stParam); }
"""
    yield PROC, b"/* 0x00469B30 */\n", b"""/* Flash I4 +88..121. Recompute only the recipient-dependent vector.
 * The type, real, priorities and indices come from the verified original.
 * Preserve Normalize's small-vector convention from AI/FuncRay2.c. */
void oso_hatch_deliver(HIE_tdstSuperObject *p_SuperObjPerso,HIE_tdstSuperObject *hNewSuperObjPerso,
                       AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *values)
{
    void *hCollSet=M_GetMSHandle(hNewSuperObjPerso,CollSet);
    MTH3D_tdstVector v;
    static const unsigned ends[]={110,116,122};
    MTH3D_M_vSubVector(&v,POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix),
                       POS_fn_vGetTranslationVectorReadOnly(p_SuperObjPerso->hGlobalMatrix));
    if (!isfinite(v.xX) || !isfinite(v.xY) || !isfinite(v.xZ)) return;
    if (!(MTH_M_bEqualWithEpsilon(v.xX,MTH_C_ZERO,1.0e-9f) &&
          MTH_M_bEqualWithEpsilon(v.xY,MTH_C_ZERO,1.0e-9f) &&
          MTH_M_bEqualWithEpsilon(v.xZ,MTH_C_ZERO,1.0e-9f))) {
        MTH3D_M_vNormalizeVector(&v,&v);
    }
    MTH3D_M_vMulScalarVector(&v,(float)tree[100].uParam.lValue,&v);
    v.xZ=(float)tree[104].uParam.lValue;
    if (!isfinite(v.xX) || !isfinite(v.xY)) return;
    for (unsigned i=0;i<3;i++) {
        AI_tdstNodeInterpret *p_stTree=tree+ends[i];
        AI_tdstGetSetParam stParam=values[i];
        enum tdeProcedureId_ eProcedureId=M_eProcedureIdInterpret(p_stTree-(i ? 4 : 3));
        unsigned char ucPriority=(unsigned char)p_stTree[i ? -3 : -2].uParam.lValue;
        short wIndex=i ? (short)p_stTree[-2].uParam.lValue : -1;
        if (i==1) memcpy(stParam.uParam.a_xVectorValue,&v,sizeof v);
""" + block.replace(b"return p_stTree;", b"return;") + b"""    }
}
"""


def project(units, reverse=False):
    result = dict(units)
    if not reverse and any(b"oso_hatch_" in units[k] for k in UNITS):
        raise ValueError("Duplicate hatch hook")
    # Resolve anchors against the original guarded block in either direction.
    proc = units[PROC]
    if reverse:
        start = proc.index(b"/* 0x00469B30 */\n")
        a = proc.index(HOST+b"/* Flash I4 +88", start)
        b = proc.index(b"AI_tdstNodeInterpret *__cdecl fn_p_stCollideCommunicationProc(", a)
        proc = proc[:a]+proc[b:]
        a = proc.index(HOST+b"        { extern void oso_hatch_field(")
        proc = proc[:a]+proc[proc.index(b"#endif\n",a)+7:]
    for name, anchor, code in hooks(proc):
        old, new = anchor, anchor + HOST + code + b"#endif\n"
        if reverse:
            old, new = new, old
        if result[name].count(old) != 1:
            raise ValueError((name, old[:80]))
        result[name] = result[name].replace(old, new)
    if reverse and any(b"oso_hatch_" in result[k] for k in UNITS):
        raise ValueError("Unexpected hatch remnants")
    return result


def install(src):
    units = {n:(src/n).read_bytes() for n in UNITS}
    after = project(units)
    if project(after, reverse=True) != units:
        raise ValueError("Unreversible hatch edit")
    for name, raw in after.items():
        (src/name).write_bytes(raw)
