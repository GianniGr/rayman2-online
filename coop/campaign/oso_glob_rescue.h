/* GameEng.c after the director. PC GLob_10. Evaluate the original trees:
 * Wait/WaitAction retain their real continuation pointers. Filter hero
 * operands and flower contact in the executing rule, never stored DSG or scripts. */
#ifndef OSO_GLOB_RESCUE_H
#define OSO_GLOB_RESCUE_H
#include <stdint.h>

typedef struct {
    int id,family,model;
    const char *name;
    unsigned behaviors,fields,bytes;
} OsoGlobActor;
typedef struct {
    int id,phase;
    unsigned rule,count,length;
    uint32_t signature;
    int xy;
} OsoGlobSite;
#include "oso_glob_sites.h"

typedef struct {
    HIE_tdstSuperObject *so;
    tdstEngineObject *object;
    char *vars;
    unsigned seat;
    unsigned long owner;
    uint64_t lease;
} OsoGlobHero;
typedef struct {
    HIE_tdstSuperObject *actor;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *nodes;
    const OsoGlobSite *site;
    OsoGlobHero body;
    unsigned reads,raised,saved,ignore_main;
} OsoGlobRun;
static OsoGlobRun *oso_glob_run;
void *oso_glob_running;
static struct {
    HIE_tdstSuperObject *world,*inactive,*gate,*thx,*speaker,*cine,*main;
    AI_tdstMind *movie;
    OsoGlobHero body;
    unsigned long token;
    unsigned answered;
    int started,replay,signal,consumed;
} oso_glob;

/* One native #27 d4. The pool readers check slot address, generator and
 * unowned serial; the allocation reader also checks the creation frame. */
extern uint64_t oso_bast_barrel_serial(unsigned long,void *,void *);
extern uint64_t oso_jano_contact_serial(unsigned long,void *,void *);
typedef struct {
    HIE_tdstSuperObject *world,*inactive,*main,*plant,*child;
    AI_tdstMind *mind;
    AI_tdstScriptAI *script;
    void *model,*point[2];
    unsigned long rank,connection,stamp;
    uint64_t serial;
    OsoGlobHero rider;
} OsoGlobFlower;
static OsoGlobFlower oso_flower;

#ifdef OSO_HAS_CHECKPOINT_HEALTH
static void oso_escort_reset(void);
#endif
static void oso_glob_reset(void)
{
#ifdef OSO_HAS_CHECKPOINT_HEALTH
    oso_escort_reset();
#endif
    oso_glob_capture=OSO_GLOB_UNKNOWN;
    memset(&oso_glob,0,sizeof oso_glob);
    oso_flower=(OsoGlobFlower){0};
}

static const OsoGlobActor *oso_glob_spec(int uid)
{
    unsigned i;
    for (i=0;i<sizeof oso_glob_actors/sizeof *oso_glob_actors;i++)
        if (oso_glob_actors[i].id==uid) return oso_glob_actors+i;
    return NULL;
}

static HIE_tdstSuperObject *oso_glob_find(int uid)
{
    const OsoGlobActor *p=oso_glob_spec(uid);
    return p ? oso_ly_find(uid,p->family,p->model,p->name) : NULL;
}

static int oso_glob_key(unsigned key)
{
    unsigned word;
    return oso_world_cell_value((key-1)/32,&word) ? (int)((word>>((key-1)%32))&1u) : -1;
}

static int oso_glob_level(void)
{
    return oso_director_map_equal(g_stEngineStructure.szLevelName,"GLob_10");
}

static int oso_glob_ready(void)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st=oso_std(main);
    return oso_glob_level() && oso_visit_started && oso_director_host() &&
        !oso_outer && !oso_entry_actor && !oso_final_group && oso_stage==OSO_ENCOUNTER_IDLE &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
        !oso_reconnecting() && !oso_life_wiped() && !g_stEngineStructure.g_hNextMainActor &&
        st && st->h_SuperObject==main && !st->otObjectPersonalType &&
        !st->otObjectFamilyType && !st->otObjectModelType && !(st->ucMiscFlags&GAM_C_Always);
}

static int oso_glob_visit(void)
{
    return oso_glob.world && oso_glob.world==gp_stDynamicWorld &&
           oso_glob.inactive==gp_stInactiveDynamicWorld &&
           oso_glob.main==g_stEngineStructure.g_hMainActor && oso_glob_level() &&
           oso_visit_started && oso_director_host();
}

static unsigned long oso_glob_prompt(void)
{
    return oso_glob.token && oso_cut==oso_glob.token && oso_cut==oso_scene_id() &&
        oso_movie_actor==74 && !oso_cut_group && !oso_scene_destination &&
        oso_glob_visit() ? oso_cut : 0;
}

static int oso_glob_body(OsoGlobHero *pin,unsigned seat,unsigned mask,int bind)
{
    HIE_tdstSuperObject *hero=oso_morb_hero(seat,mask),*main=g_stEngineStructure.g_hMainActor;
    AI_tdstMind *m,*base;
    tdstEngineObject *object;
    char *vars;
    if (!hero || !hero->hGlobalMatrix || !(object=HIE_fn_hGetSuperObjectObject(hero)) ||
        !(m=oso_mine_movie_mind(hero,46,0,0,115,523)) ||
        !(base=oso_mine_movie_mind(main,46,0,0,115,523)) ||
        !m->p_stAIModel || m->p_stAIModel!=base->p_stAIModel || !m->p_stReflex ||
        !base->p_stReflex || !m->p_stReflex->p_p_stScriptAI ||
        m->p_stReflex->p_p_stScriptAI!=base->p_stReflex->p_p_stScriptAI ||
        m->p_stIntelligence->p_p_stScriptAI!=base->p_stIntelligence->p_p_stScriptAI ||
        m->p_stDsgMem->p_p_stDsgVar!=base->p_stDsgMem->p_p_stDsgVar ||
        !(vars=m->p_stDsgMem->p_cDsgMemBuffer) ||
        (seat!=1 && (vars==base->p_stDsgMem->p_cDsgMemBuffer ||
                     m->p_stReflex==base->p_stReflex || m->p_stIntelligence==base->p_stIntelligence)))
        return 0;
    if (bind) *pin=(OsoGlobHero){hero,object,vars,seat,oso_owner_id(seat-1),oso_actor_generation(seat)};
    return pin->so==hero && pin->object==object && pin->vars==vars &&
           pin->owner==oso_owner_id(seat-1) && pin->lease==oso_actor_generation(seat);
}

static int oso_glob_current(void)
{
    return oso_glob_visit() && oso_glob.body.seat &&
        oso_glob_body(&oso_glob.body,oso_glob.body.seat,oso_campaign_live(0)&~oso_fresh_clones(),0);
}

/* F7 compares XY only. F3 and the fallback for positional reads use XYZ. */
static float oso_glob_square(HIE_tdstSuperObject *so,HIE_tdstSuperObject *hero,int xy)
{
    MTH3D_tdstVector delta;
    if (!xy) return oso_morb_square(so,hero);
    MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix),
                        POS_fn_vGetTranslationVectorReadOnly(so->hGlobalMatrix));
    MTH3D_M_vSetZofVector(&delta,0);
    return MTH3D_M_xSqrVector(&delta);
}

/* R4 is an eligibility filter, not an outcome. #46 still compares the
 * actual distance, the exact R4 pointer and IsValidObject(d0) itself. */
static int oso_glob_choose(HIE_tdstSuperObject *so,OsoGlobHero *pin,int require_r4,int xy)
{
    unsigned seat,mask=oso_campaign_live(1)&~oso_fresh_clones();
    float least=MTH_C_InfinitPlus;
    *pin=(OsoGlobHero){0};
    for (seat=1;seat<=4;seat++) {
        OsoGlobHero trial;
        float square;
        if (!oso_glob_body(&trial,seat,mask,1) || (require_r4 && !oso_reflex(trial.so,4))) continue;
        square=oso_glob_square(so,trial.so,xy);
        if (square>=0 && square<least) { least=square; *pin=trial; }
    }
    return pin->seat!=0;
}

#ifdef RAYMAN2_REGRESS
/* #32 restores bit 1 after the beam. AI still runs, but its ExecuteAction
 * cannot finish without PLA. Inspect the actor's suspended rule, not the
 * interpreter globals (the ordinary animation pass precedes reaction). */
static int oso_glob_guard_animation(void *actor,const struct tdstAnim3d_ *anim)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleTo3dData data;
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    tdxHandleToState state;
    OsoGlobHero body;
    unsigned phase,node,step=0,frames,index;
    if (!anim) return 0;
    switch (anim->uwNumOfA3dGENERAL) {
    case 352: phase=4; node=4;  frames=23; break;
    case 385: phase=5; node=9;  frames=28; break;
    case 382: phase=6; node=14; frames=10; break;
    case 383: phase=6; node=14; frames=4;  step=1; break;
    case 384: phase=6; node=14; frames=11; step=2; break;
    default: return 0;
    }
    if (anim->uwNumberOfFrames!=frames || !(st=oso_std(so)) || st->otObjectPersonalType!=31 ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_TooFar|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (st->ulCustomBits&(GAM_C_CustBitOutOfVisibility|GAM_C_CustBitUnseenFrozenAnimPlayer|
         GAM_C_CustBitUnseenFrozen|GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitNoAI|GAM_C_CustBitSoundWhenInvisible))!=
        (GAM_C_CustBitOutOfVisibility|GAM_C_CustBitUnseenFrozenAnimPlayer) ||
        !st->ucHitPointsMax || st->ucHitPoints>st->ucHitPointsMax || (!st->ucHitPoints)!=(phase==5) ||
        !oso_glob_ready() || oso_cut || oso_scene_id() || so->hFatherDyn!=gp_stDynamicWorld ||
        !so->hGlobalMatrix || HIE_fn_SO_bIsHidden(so) || HIE_fn_SO_bIsSuperimposed(so) ||
        so!=oso_glob_find(32) || !(m=oso_mine_movie_mind(so,6,0,phase,6,29))) return 0;
    ai=m->p_stIntelligence;
    c=ai->p_stCurrentComport;
    if (ai->p_stCurrentSchedule || c->ucNbRules!=(phase==4 ? 1 : 3) || !c->p_stRules ||
        !(n=c->p_stRules[0].p_stNodeInterpret) || !ai->p_stActionTable ||
        !ai->p_stActionTable->p_stEntry || AI_M_ActionTableNbEntries(ai)!=3 ||
        (index=fn_ucIsRuleInActionTable(ai,1))>=3 || AI_M_ActionTableNumNode(ai,index)!=n+node ||
        n[node].eType!=5 || n[node].uParam.lValue!=1 || n[node+1].eType!=24 ||
        !(state=n[node+1].uParam.tdxstHandleToState) || !(data=M_GetMSHandle(so,3dData)) ||
        fn_h3dDataGetFirstStateOfAction(data)!=state) return 0;
    /* I6 keeps its first-state pointer as PLA advances 382 -> 383 -> 384.
     * I5 has already cleared Fightable and Sightable and has zero HP. */
    for (index=0;index<step;index++) if (!(state=fn_hGetNextStateInState(state))) return 0;
    return state==fn_h3dDataGetCurrentState(data) && state==fn_h3dDataGetWantedState(data) &&
        state->p_stAnim==anim && oso_glob_choose(so,&body,0,0) && body.seat!=1 &&
        oso_glob_square(so,body.so,0)<225.0f; /* #32 d0 wake radius, bounded in XYZ */
}
#endif

static int oso_glob_link(AI_tdstMind *m,unsigned i,unsigned offset,int id)
{
    return oso_ly_link(m,i,offset,oso_glob_find(id));
}

static int oso_glob_links(int id,AI_tdstMind *m)
{
    switch (id) {
    case 30: return oso_glob_link(m,2,8,23) && oso_glob_link(m,4,12,31) &&
                    oso_glob_link(m,6,20,35) && oso_ly_value(m,3,28,eDsgVarType_0To255,1);
    case 35: return oso_glob_link(m,2,8,36);
    case 29: return oso_glob_link(m,0,0,35) && oso_glob_link(m,1,4,32);
    case 46: return oso_glob_link(m,0,0,32) && oso_glob_link(m,1,4,74) && oso_glob_link(m,2,8,82);
    case 75: return oso_glob_link(m,1,0,35);
    default: return oso_glob_link(m,0,0,35);
    }
}

static int oso_glob_cast(AI_tdstMind *m)
{
    const char *f;
    const tdstArray *array;
    void *lum=oso_glob_find(79);
    unsigned i;
    if (!m || m!=oso_glob.movie || !oso_glob_visit() || !lum ||
        oso_glob.thx!=oso_glob_find(74) || oso_glob.gate!=oso_glob_find(46) ||
        oso_glob.cine!=oso_glob_find(75) || oso_glob.speaker!=oso_glob_find(73) ||
        !oso_ly_link(m,2,92,oso_glob.gate) || !oso_ly_link(m,3,96,oso_glob.main) ||
        !oso_ly_link(m,5,104,oso_glob.speaker) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,8) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1143)) return 0;
    f=oso_poloc_field(m,4,eDsgVarType_Perso,sizeof(void *));
    if (!f || f!=m->p_stDsgMem->p_cDsgMemBuffer+100 || memcmp(f,&(void *){0},sizeof(void *))) return 0;
    f=oso_poloc_field(m,0,eDsgVarType_PersoArray,offsetof(tdstArray,d_ArrayElement)+2*sizeof(void *));
    array=(const tdstArray *)f;
    if (!f || f!=m->p_stDsgMem->p_cDsgMemBuffer || array->eType!=eDsgVarType_Perso ||
        array->ucMaxSize!=20 || memcmp(array->d_ArrayElement,&oso_glob.cine,sizeof(void *)) ||
        memcmp(array->d_ArrayElement+1,&lum,sizeof(void *))) return 0;
    for (i=0;i<8;i++) if (!oso_ly_text(m,15,120,i,20346+(int)i)) return 0;
    return 1;
}

static int oso_glob_gate(int replay)
{
    HIE_tdstSuperObject *gate=oso_glob_find(46),*guard=oso_glob_find(32);
    AI_tdstMind *m;
    /* NoAI on #46 is an authored *result* on first clear. Require actual
     * retirement, not a missing pointer, zero HP or temporary deactivation. */
    return gate && guard && (oso_std(guard)->ucMiscFlags&GAM_C_DesactivateAtAll) &&
        (oso_std(gate)->ulCustomBits&GAM_C_CustBitAIUser1) &&
        (m=oso_mine_movie_mind(gate,3,1,replay ? 2 : 3,3,12)) && oso_glob_links(46,m);
}

/* Extra profile guard for staged #82 only. The staged controller already
 * checks active, NoAI clear, selector, child, animation and owner. */
static int oso_glob_replay(void)
{
    return oso_glob.replay && !oso_glob.started && oso_glob_visit() &&
        oso_glob.gate==oso_glob_find(46) && oso_glob_key(1143)==1 && oso_glob_gate(1);
}

/* Keep the exact Ray sites, including the unmodified cast equality tests.
 * Skip-cache writes must not invalidate an action resume. */
static int oso_glob_shape(const OsoGlobSite *s,AI_tdstNodeInterpret *n)
{
    uint32_t sig=2166136261u;
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    void *ray=main ? HIE_fn_hGetSuperObjectObject(main) : NULL;
    unsigned i;
    if (!ray) return 0;
    for (i=0;i<s->length;i++) {
        unsigned t=n[i].eType;
        if (!n[i].ucDepth) return 0;
        sig=(sig^n[i].ucDepth)*16777619u;
        sig=(sig^t)*16777619u;
        sig=(sig^((t<=5 || t==9 || (t>=11 && t<=13)) ? (uint32_t)n[i].uParam.lValue :
                  (uint32_t)(t==23 && n[i].uParam.p_stEngObjValue==ray)))*16777619u;
    }
    return !n[i].ucDepth && n[i].eType==8 && sig==s->signature;
}

/* DotOperator, after the literal Ray has resolved, before GetDsgVar.
 * Both guards share the I2r2 beam and I6r1 melee predicates. MainActor
 * already follows the current enemy reaction. Read that same body's
 * recovery flag, without choosing again or retaining a target over Wait. */
void *oso_glob_attack_target(void *actor,void *origin,AI_tdstNodeInterpret *field)
{
    HIE_tdstSuperObject *so=actor,*target=oso_enemy.target;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    const OsoGlobSite *s;
    const char *recovery,*main_recovery;
    OsoGlobHero body;
    unsigned seat;
    int id;
    if (!so || so!=oso_enemy.actor || !oso_enemy.pirate || oso_enemy.spatial_only ||
        !origin || origin!=g_stEngineStructure.g_hMainActor || !target || target==origin ||
        (g_ucNRule!=1 && g_ucNRule!=2) || !oso_glob_ready() || oso_cut ||
        !(st=oso_std(so)) || ((id=st->otObjectPersonalType+1)!=31 && id!=32) ||
        so->hFatherDyn!=gp_stDynamicWorld || so!=oso_glob_find(id) ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) || !st->ucHitPoints ||
        st->ucHitPoints>st->ucHitPointsMax) return origin;
    s=oso_glob_attacks+(g_ucNRule==1);
    if (!(m=oso_mine_movie_mind(so,6,0,s->phase,6,29)) || !oso_ly_rule(m,s->rule) ||
        g_p_stIntelligence->p_stCurrentSchedule ||
        !(c=g_p_stIntelligence->p_stCurrentComport) || c->ucNbRules!=s->count || !c->p_stRules ||
        !(n=c->p_stRules[s->rule-1].p_stNodeInterpret) || field!=n+(s->phase==2 ? 8 : 9) ||
        !oso_glob_shape(s,n)) return origin;
    for (seat=2;seat<=4;seat++) if (oso_player_actor(seat)==target) {
        if (!oso_glob_body(&body,seat,oso_campaign_live(1)&~oso_fresh_clones(),1) ||
            body.so!=target) return origin;
        recovery=oso_poloc_field(body.object->h_Brain->p_stMind,78,eDsgVarType_Boolean,1);
        if (recovery!=body.vars+502) return origin;
        /* Diagnostic only: label the old and selected values in that order. */
        m=oso_mine_movie_mind(origin,46,0,0,115,523);
        main_recovery=m ? oso_poloc_field(m,78,eDsgVarType_Boolean,1) : NULL;
        if (main_recovery) oso_ai_observe(so,s->rule,
            *main_recovery ? (*recovery ? "SBIRE_D78_11" : "SBIRE_D78_10") :
                             (*recovery ? "SBIRE_D78_01" : "SBIRE_D78_00"),(int)seat);
        return target;
    }
    return origin;
}

static void *oso_flower_point(AI_tdstMind *m,unsigned i)
{
    const char *f=oso_poloc_field(m,i,eDsgVarType_WayPoint,sizeof(void *));
    void *wp=NULL;
    if (f && f==m->p_stDsgMem->p_cDsgMemBuffer+4*i) memcpy(&wp,f,sizeof wp);
    return wp;
}

/* F66, immediately after AllocateAlways and before native assignment to
 * d4. Authenticate the executing I4 (not I1's similar replay allocation),
 * the relocated template, both casts and the actual new pool occupant. */
void oso_glob_flower_spawn(void *actor,void *model,void *child,void *next)
{
    OsoGlobFlower f={0};
    tdstEngineObject *obj=model;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *plant,*source;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    const char *name;
    if (!child || !actor || !obj || !oso_glob_level() || !oso_glob_ready() ||
        oso_cut || oso_scene_id() || actor!=oso_glob_find(27) ||
        !(plant=oso_ly_mind(actor,4,5,17,2,4)) || !oso_ly_rule(plant,1) ||
        !oso_glob_links(27,plant)) return;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=1 || !c->p_stRules || !(n=c->p_stRules->p_stNodeInterpret) ||
        next!=n+20 || !oso_glob_shape(oso_glob_flowers,n) ||
        n[13].uParam.p_stEngObjValue!=obj || n[47].uParam.pComport!=c-1 ||
        !(st=obj->h_StandardGame) || st->otObjectPersonalType!=11 ||
        st->otObjectFamilyType!=11 || st->otObjectModelType!=11 || !(st->ucMiscFlags&GAM_C_Always) ||
        !(name=fn_szFindPersonalTypeNameOfPersonalType(11)) || strcmp(name,"ALW_Fleur") ||
        !obj->h_Brain || !(source=obj->h_Brain->p_stMind) || !(f.model=source->p_stAIModel) ||
        n[27].uParam.p_stModel!=f.model || n[34].uParam.p_stModel!=f.model ||
        !(f.point[0]=oso_flower_point(plant,1)) || !(f.point[1]=oso_flower_point(plant,2)) ||
        f.point[0]==f.point[1] || !(st=oso_std(child)) || st->otObjectPersonalType<C_AlwaysObjectType ||
        st->h_SuperObject!=child || st->otObjectFamilyType!=11 || st->otObjectModelType!=11 ||
        !(st->ucMiscFlags&GAM_C_Always)) return;
    f.rank=(unsigned long)(st->otObjectPersonalType-C_AlwaysObjectType);
    f.serial=oso_bast_barrel_serial(f.rank,child,actor);
    if (!f.serial || !(f.mind=oso_mine_movie_mind(child,8,0,0,9,60)) ||
        f.mind->p_stAIModel!=f.model || !source->p_stIntelligence || !source->p_stDsgMem ||
        f.mind->p_stIntelligence==source->p_stIntelligence || f.mind->p_stDsgMem==source->p_stDsgMem ||
        f.mind->p_stIntelligence->p_p_stScriptAI!=source->p_stIntelligence->p_p_stScriptAI ||
        f.mind->p_stDsgMem->p_p_stDsgVar!=source->p_stDsgMem->p_p_stDsgVar) return;
    f.script=*f.mind->p_stIntelligence->p_p_stScriptAI;
    f.world=gp_stDynamicWorld;
    f.inactive=gp_stInactiveDynamicWorld;
    f.main=g_stEngineStructure.g_hMainActor;
    f.plant=actor;
    f.child=child;
    oso_flower=f;
}

static int oso_flower_current(OsoGlobFlower *f)
{
    return f->serial && f->world==gp_stDynamicWorld && f->inactive==gp_stInactiveDynamicWorld &&
        f->main==g_stEngineStructure.g_hMainActor && oso_visit_started && oso_glob_level() &&
        oso_director_host() && oso_jano_contact_serial(f->rank,f->child,f->plant)==f->serial;
}

/* A brain may skip a poll. Also check the native parent and complex
 * dynamics after each host poll, before the next mechanics/AI pass. */
static int oso_flower_attached(OsoGlobFlower *f,unsigned live)
{
    unsigned seat=f->rider.seat;
    return seat && oso_glob_body(&f->rider,seat,live,0) && oso_live_support(seat)==f->child;
}

static void oso_glob_flower_tick(void)
{
    OsoGlobFlower *f=&oso_flower;
    if (!f->child) return;
    if (!oso_flower_current(f)) *f=(OsoGlobFlower){0};
    else if (f->rider.seat && (!oso_glob_ready() || oso_cut || oso_scene_id() ||
             !oso_flower_attached(f,oso_campaign_live(1)&~oso_fresh_clones())))
        f->rider=(OsoGlobHero){0};
}

/* Validate the native return link and both waypoint copies only after
 * I4 has executed its assignments. Never follow a stale pooled mind. */
static int oso_flower_wait(OsoGlobFlower *f,AI_tdstNodeInterpret *tree)
{
    HIE_tdstSuperObject *so=f->child;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m,*plant;
    AI_tdstComport *c;
    if (!oso_flower_current(f) || !oso_glob_ready() || oso_cut || oso_scene_id() ||
        so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix || !(st=oso_std(so)) ||
        st->h_SuperObject!=so || st->otObjectPersonalType!=(long)(C_AlwaysObjectType+f->rank) ||
        st->otObjectFamilyType!=11 || st->otObjectModelType!=11 ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=(GAM_C_Always|GAM_C_Active) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_mine_movie_mind(so,8,0,3,9,60)) || m!=f->mind || m->p_stAIModel!=f->model ||
        !oso_ly_rule(m,1) || *g_p_stIntelligence->p_p_stScriptAI!=f->script ||
        g_p_stIntelligence->p_stCurrentSchedule) return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    return (g_p_stIntelligence->p_stPrevComport==c+4 || g_p_stIntelligence->p_stPrevComport==c+3) &&
        c->ucNbRules==1 && c->p_stRules && tree==c->p_stRules->p_stNodeInterpret &&
        oso_glob_shape(oso_glob_flowers+1,tree) && tree[57].uParam.pComport==c-1 &&
        oso_poloc_field(m,6,eDsgVarType_Float,4)==m->p_stDsgMem->p_cDsgMemBuffer+48 &&
        oso_poloc_field(m,8,eDsgVarType_Integer,4)==m->p_stDsgMem->p_cDsgMemBuffer+56 &&
        f->plant==oso_glob_find(27) && (plant=oso_mine_movie_mind(f->plant,4,0,3,5,17)) &&
        oso_ly_link(plant,4,12,so) && oso_flower_point(plant,1)==f->point[0] &&
        oso_flower_point(plant,2)==f->point[1] && oso_flower_point(m,0)==f->point[0] &&
        oso_flower_point(m,1)==f->point[1];
}

/* Only n25 of the original I3r1. Keep live P1's native path. For a new rider,
 * let native C104 fail on the unoccupied Ray once: n59..61 must refresh
 * d8 to this sample's engine time before a guest can own the next read.
 * Neither elapsed time nor the angle nor the outgoing phase is emulated. */
static void *oso_flower_operand(OsoGlobRun *r)
{
    OsoGlobFlower *f=&oso_flower;
    DNM_tdstDynamics *dyn;
    unsigned seat,live;
    unsigned long connection;
    if (r->actor!=f->child || !oso_flower_wait(f,r->nodes)) goto clear;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    dyn=oso_life_dyn(f->main);
    if (f->main->hFatherDyn==f->child || (dyn && DNM_M_bDynamicsIsComplexSize(dyn) &&
        DNM_M_hDynamicsGetPlatformSO(dyn)==f->child)) {
        if (live&1u) goto clear;
        r->ignore_main=1;
    }
    if (oso_flower_attached(f,live) && f->connection==oso_direct_connection(f->rider.seat) &&
        GAM_g_ulAccumulatedTime>=f->stamp &&
        !memcmp(f->mind->p_stDsgMem->p_cDsgMemBuffer+56,&f->stamp,4)) return f->rider.object;
    for (seat=2;seat<=4;seat++) {
        OsoGlobHero trial;
        if (oso_glob_body(&trial,seat,live,1) && oso_live_support(seat)==f->child &&
            (connection=oso_direct_connection(seat))) {
            f->rider=trial;
            f->connection=connection;
            f->stamp=GAM_g_ulAccumulatedTime;
            return NULL;
        }
    }
clear:
    f->rider=(OsoGlobHero){0};
    return NULL;
}

/* P1's native template survives a disconnect. A death can also precede
 * mechanical detach. C104 accepts that stale link even when n25 correctly
 * returns literal Ray for an empty poll or a new guest's first sample.
 * Veto only that Ray, after resolving Me; a selected guest still needs
 * the engine's own contact test. The mark lives for this evaluation only. */
int oso_glob_flower_ignore_main(void *actor,void *subject,void *next)
{
    OsoGlobRun *r=oso_glob_run;
    return r && r->ignore_main && r->site==oso_glob_flowers+1 && r->reads==1 &&
        actor==r->actor && actor==oso_flower.child && subject==oso_flower.main &&
        next==r->nodes+28 && r->ai==g_p_stIntelligence && g_ucNRule==1 &&
        !g_ucIsInMacro && !ucIsInSchedule && oso_flower_current(&oso_flower);
}

/* Route diagnostics only. A retired guard can also have been restored
 * from a checkpoint. Do not require a second kill, or feed a log event
 * back into IsValidObject, the switch, the grille or the finish. */
void oso_glob_retired(void *actor,void *next,void *object)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int id;
    if (!so || !oso_glob_level() || !oso_director_host() || !(st=oso_std(so)) ||
        ((id=st->otObjectPersonalType+1)!=31 && id!=32) || so!=oso_glob_find(id) ||
        object!=HIE_fn_hGetSuperObjectObject(so) || !(st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !(m=oso_mine_movie_mind(so,6,0,5,6,29)) || !oso_ly_rule(m,3)) return;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules==3 && c->p_stRules && (n=c->p_stRules[2].p_stNodeInterpret) &&
        next==n+2 && n->eType==4 && n->uParam.lValue==139 && n[1].eType==0 &&
        n[1].uParam.lValue==11 && !n[2].ucDepth)
        oso_ai_observe(so,3,"GLOB_GUARD_RETIRED",id);
}

static void oso_glob_route_bit(HIE_tdstSuperObject *so,void *next)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int id,k;
    if (!st || ((id=st->otObjectPersonalType+1)!=23 && id!=36) ||
        !oso_director_host() || so!=oso_glob_find(id)) return;
    m=id==23 ? oso_ly_mind(so,7,8,23,1,5) : oso_ly_mind(so,5,8,45,2,4);
    if (!oso_ly_rule(m,1) || (id==36 && !oso_glob_link(m,1,4,23))) return;
    c=g_p_stIntelligence->p_stCurrentComport;
    k=id==23 ? 7 : 8;
    if (c->ucNbRules==1 && c->p_stRules && (n=c->p_stRules[0].p_stNodeInterpret) &&
        next==n+k+3 && n[k].eType==4 && n[k].uParam.lValue==174 &&
        n[k+1].eType==12 && n[k+1].uParam.lValue==28 && n[k+2].eType==12 &&
        n[k+2].uParam.lValue==1 && (oso_std(so)->ulCustomBits&GAM_C_CustBitAIUser1))
    {
        if (id==23) oso_glob_capture=OSO_GLOB_CLOSED;
        oso_ai_observe(so,1,id==23 ? "GLOB_SWITCH_HIT" : "GLOB_CAGE_OPEN",28);
    }
}

/* P174, after the engine setter. Require both native predicate reads and
 * the branch-specific bit-28 rise. #46 follows with self NoAI on I3, or
 * clears #82 NoAI on I2. Never infer this edge from a loaded World word. */
void oso_glob_bit(void *actor,void *target,void *next,unsigned long before,unsigned long after)
{
    OsoGlobRun *r=oso_glob_run;
    if (!actor || actor!=target || (before&GAM_C_CustBitAIUser1) ||
        (before^after)!=GAM_C_CustBitAIUser1 || !oso_glob_level()) return;
    if (!r) { oso_glob_route_bit(actor,next); return; }
    if (r->site->id!=46 || actor!=r->actor || r->reads!=2 ||
        oso_std(r->actor)->ulCustomBits!=after || next!=r->nodes+(r->site->phase==3 ? 17 : 20) ||
        r->ai!=g_p_stIntelligence || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        !oso_glob_gate(r->site->phase==2)) return;
    r->raised=1;
}

/* Intell.c, fn_p_stEvalTree. The result is a Perso (engine object), not
 * a SuperObject. Don't redirect comparisons, KillPerso or assignments to
 * d3. The installed no-proxy equality must continue to be Ray == Ray. */
void *oso_glob_operand(void *actor,AI_tdstNodeInterpret *node)
{
    OsoGlobRun *r=oso_glob_run;
    const OsoGlobSite *s;
    uintptr_t delta;
    unsigned k;
    int literal,main;
    if (!r || r->actor!=actor || r->ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule ||
        g_ucNRule!=r->site->rule) return NULL;
    s=r->site;
    delta=(uintptr_t)node-(uintptr_t)r->nodes;
    if (delta>=s->length*sizeof *node || delta%sizeof *node) return NULL;
    k=(unsigned)(delta/sizeof *node);
    main=node->eType==0 && node->uParam.lValue==12;
    literal=node->eType==23 && node->uParam.p_stEngObjValue==
        HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)g_stEngineStructure.g_hMainActor);
    if (s==oso_glob_flowers+1) {
        if (k!=25 || !literal || r->reads) return NULL;
        ++r->reads;
        return oso_flower_operand(r);
    }
    if (s->id==74) {
        if (node->eType==11 && node->uParam.lValue==3) {
            if (s->phase==6 ? !(k==86 || k==95 || k==101 || k==105 || k==110) :
                !(k==218 || k==226 || k==231 || k==1023 || k==1038 || k==1043)) return NULL;
        } else if (!literal || (s->phase==6 ? k==77 || k==117 :
                   k==189 || k==195 || k==994 || k==1000)) return NULL;
    } else if (!main && !literal) return NULL;
    ++r->reads;
    return r->body.object;
}

/* Native P6 writes the signal into #75's maximum HP. Observe the actual
 * write under the existing combat guard, not just /e1499: in a plan. */
void oso_glob_signal(void *actor,void *next,void *object,unsigned value)
{
    OsoGlobRun *r=oso_glob_run;
    if (value==99 && r && r->actor==actor && actor==oso_glob.thx &&
        r->site->phase==4 && next==r->nodes+870 && oso_glob_prompt() &&
        oso_glob_cast(oso_glob.movie) && oso_ly_rule(oso_glob.movie,3) &&
        oso_ly_link(oso_glob.movie,65,2444,oso_glob.cine) &&
        oso_ly_value(oso_glob.movie,96,2520,eDsgVarType_Integer,99) &&
        object==HIE_fn_hGetSuperObjectObject(oso_glob.cine) &&
        oso_std(oso_glob.cine)->ucHitPointsMax==99) {
        oso_glob.signal=1;
        oso_ai_observe(actor,3,"GLOB_SIGNAL_99",75);
    }
}

void oso_glob_saved(void *actor,void *next,void *object,unsigned hp)
{
    OsoGlobRun *r=oso_glob_run;
    if (r && r->site->id==75 && actor==r->actor && next==r->nodes+111 &&
        r->reads==2 && object==r->body.object && hp && hp==oso_std(r->body.so)->ucHitPoints &&
        hp==oso_std(r->body.so)->ucSaveHitPoints) r->saved=hp;
}

/* After the two native writes and the ordinary map guards. Diagnostic
 * only: no synthetic receipt, authorization, destination or state repair. */
void oso_glob_request(void *actor,void *next,const char *literal)
{
    OsoGlobRun *r=oso_glob_run;
    AI_tdstMind *m;
    if (!r || actor!=r->actor || r->site->id!=75 || next!=r->nodes+113 ||
        !literal || literal!=r->nodes[112].uParam.szString || strcmp(literal,"glob_20") ||
        !oso_glob.signal || oso_glob.consumed || !r->saved ||
        !oso_glob_visit() || actor!=oso_glob.cine || actor!=oso_glob_find(75) ||
        !(m=oso_ly_mind(actor,2,2,5,1,2)) || !oso_ly_rule(m,1) ||
        !oso_ly_value(m,0,4,eDsgVarType_0To255,99) ||
        oso_glob_key(1143)!=1 || oso_glob_key(978)!=1 ||
        r->saved!=oso_std(r->body.so)->ucSaveHitPoints || r->saved!=oso_std(r->body.so)->ucHitPoints) return;
    oso_glob.consumed=1;
    oso_ai_observe(actor,1,"GLOB_NATIVE_REQUEST_SEAT",(int)r->body.seat);
}

static int oso_glob_edge(void *actor,OsoRule *r,unsigned long count)
{
    AI_tdstMind *m;
    if (!oso_director_map_equal(r->level,"GLob_10")) return 0;
    if (r->reflex) return !!oso_glob_prompt();
    if (r->actor!=74) return 0;
    if (!actor || count!=9 || r->family!=31 || r->model!=47 || r->group || r->event[0] ||
        r->destination[0] || actor!=oso_glob_find(74) ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to))) return 1;
    if (r->from==1 && r->to==6 && oso_ly_rule(m,4) && !oso_glob.token) {
        oso_glob.thx=actor;
        oso_glob.movie=m;
        oso_glob.speaker=oso_glob_find(73);
        oso_glob.cine=oso_glob_find(75);
        return 1;
    }
    if (actor!=oso_glob.thx || m!=oso_glob.movie || !oso_glob_visit()) return 1;
    if (r->from==6 && r->to==4 && oso_ly_rule(m,1) && oso_glob_run &&
        oso_glob_run->actor==actor && oso_glob_run->site->phase==6 &&
        oso_glob.started && oso_glob_current() && oso_glob_cast(m) &&
        oso_glob_gate(0) && oso_glob_key(1143)==0 && !oso_cut && !oso_movie_actor &&
        !oso_scene_destination && !oso_scene_id() && oso_glob_ready() &&
        (oso_std(oso_glob.body.so)->ulCustomBits&0x12000ul)==0x12000ul) {
        oso_movie_actor=74;
        memcpy(r->event,"SCENE",sizeof "SCENE");
        oso_dispatch(r);
        if (oso_cut && oso_cut==oso_scene_id()) oso_glob.token=oso_cut;
        else oso_movie_actor=0;
    } else if (r->from==4 && r->to==2 && oso_ly_rule(m,3) && oso_glob_prompt()) {
        memcpy(r->event,"END_SCENE",sizeof "END_SCENE");
        oso_dispatch(r);
        if (!oso_cut) { oso_movie_actor=0; oso_glob.token=0; }
    }
    return 1;
}

long oso_glob_button(void *actor,void *entry,void *next,int just,long native)
{
    unsigned long token=oso_glob_prompt();
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    unsigned page=oso_glob.answered+7;
    if (!token || !actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=(just ? 20u : 21u) ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+(just ? 20 : 21)) return native;
    if (just) return actor==oso_glob.thx ? 0 : native;
    if (actor!=oso_glob.speaker) return native;
    if (page>8 || !oso_glob_ready() || !oso_glob_current() ||
        oso_glob_key(1143)!=0 || oso_glob.thx!=oso_glob_find(74) ||
        oso_glob.movie!=oso_ly_mind(oso_glob.thx,9,120,4147,6,4) ||
        !oso_glob_cast(oso_glob.movie) || !oso_ly_value(oso_glob.movie,83,4128,eDsgVarType_0To255,6) ||
        !(m=oso_ly_mind(actor,3,15,1026,2,3)) || !oso_ly_rule(m,1) ||
        !oso_ly_value(m,8,1025,eDsgVarType_0To255,page) ||
        !oso_ly_value(m,9,1024,eDsgVarType_Boolean,1) || !oso_ly_text(m,0,0,page,250+(int)page))
        return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+39 || n[37].eType!=1 || n[37].uId.eCondId!=eCond_PressedBut ||
        n[38].eType!=14 || n[38].uId.hInputAction!=entry || !oso_campaign_page_vote(token)) return 0;
    ++oso_glob.answered;
    return 1;
}

/* #25 sets UnseenFrozen in I1r2, not in its initial bits. I4 must poll
 * the native collider itself. I4 clears the freeze for the fall; I2
 * freezes again before I3r1 restores the arc.
 * d6 excludes the unlinked variant; I3r1 sets d10 on completion. */
static int oso_glob_mast_due(HIE_tdstSuperObject *so)
{
    AI_tdstMind *m=oso_ly_mind(so,4,11,35,1,4);
    if (!m) m=oso_ly_mind(so,4,11,35,2,3);
    return m && oso_ly_value(m,6,34,eDsgVarType_Boolean,0) &&
           oso_ly_value(m,10,32,eDsgVarType_Boolean,0);
}

/* Permit ordinary AI near a live guest, not mechanics, animation,
 * activation, collider creation or retirement. */
int oso_glob_due(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    OsoGlobHero body;
    int id;
    if (!oso_glob_level() || !(st=oso_std(so)) ||
        ((id=st->otObjectPersonalType+1)!=25 && id!=27 && id!=31) ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_TooFar|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (st->ulCustomBits&(GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility|GAM_C_CustBitNoAI))!=
        (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility) ||
        !oso_glob_ready() || oso_cut || so!=oso_glob_find(id) || !so->hGlobalMatrix ||
        !oso_glob_choose(so,&body,0,id!=25) || body.seat==1) return 0;
    if (id==25) return oso_glob_square(so,body.so,0)<400.0f && oso_glob_mast_due(so);
    return oso_glob_square(so,body.so,1)<(id==27 ? 36.0f : 900.0f);
}

static void oso_glob_evaluate(OsoGlobRun *run,AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value)
{
    oso_glob_run=run;
    oso_glob_running=run->actor;
    fn_p_stIntelligenceEvalTreeEngine(run->actor,tree,value);
    oso_glob_running=NULL;
    oso_glob_run=NULL;
}

#ifdef OSO_HAS_CHECKPOINT_HEALTH
/* GLob_10 OSC8 records the cage award, but no escort path or fire state.
 * Keep the two initialization rules together until the selected saved World
 * has been applied. Do not initialize a second time on a backup attempt. */
static struct {
    HIE_tdstSuperObject *cage,*friend_actor,*switch_actor,*heroes[4];
    AI_tdstMind *cage_mind,*friend_mind;
    AI_tdstIntelligence *cage_ai,*friend_ai;
    AI_tdstComport *cage_initial,*friend_initial;
    AI_tdstNodeInterpret *trees[2];
    unsigned rules,mask;
    unsigned long owner[4];
    uint64_t allocation[4];
    uint64_t generation[4];
    int lost;
} oso_escort;

static void oso_escort_reset(void) { memset(&oso_escort,0,sizeof oso_escort); }

static int oso_escort_active(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    return st && st->h_SuperObject==so && so->hFatherDyn==gp_stDynamicWorld &&
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))==GAM_C_Active &&
        !(st->ulCustomBits&GAM_C_CustBitNoAI);
}

static int oso_escort_cast(void)
{
    AI_tdstMind *cage,*escort;
    return oso_escort.cage && oso_escort.cage==oso_glob_find(36) &&
        oso_escort.friend_actor && oso_escort.friend_actor==oso_glob_find(35) &&
        oso_escort.switch_actor && oso_escort.switch_actor==oso_glob_find(23) &&
        oso_escort_active(oso_escort.cage) && oso_escort_active(oso_escort.friend_actor) &&
        (cage=oso_mine_movie_mind(oso_escort.cage,5,0,1,8,45)) &&
        (escort=oso_mine_movie_mind(oso_escort.friend_actor,17,0,1,27,130)) &&
        cage==oso_escort.cage_mind && escort==oso_escort.friend_mind &&
        cage->p_stIntelligence && cage->p_stIntelligence==oso_escort.cage_ai &&
        escort->p_stIntelligence && escort->p_stIntelligence==oso_escort.friend_ai &&
        !oso_escort.cage_ai->p_stCurrentSchedule && !oso_escort.friend_ai->p_stCurrentSchedule &&
        oso_escort.cage_initial && oso_escort.friend_initial &&
        oso_escort.cage_ai->p_stCurrentComport==oso_escort.cage_initial &&
        oso_escort.friend_ai->p_stCurrentComport==oso_escort.friend_initial &&
        !oso_escort.cage_initial->p_stSchedule && !oso_escort.friend_initial->p_stSchedule &&
        oso_escort.cage_initial->ucNbRules==2 && oso_escort.cage_initial->p_stRules &&
        oso_escort.trees[0] && oso_escort.trees[1] && oso_escort.trees[0]!=oso_escort.trees[1] &&
        oso_escort.cage_initial->p_stRules[0].p_stNodeInterpret==oso_escort.trees[0] &&
        oso_escort.cage_initial->p_stRules[1].p_stNodeInterpret==oso_escort.trees[1] &&
        oso_glob_link(cage,1,4,23) && oso_glob_links(35,escort) &&
        oso_ly_value(cage,0,0,eDsgVarType_Integer,958);
}

static int oso_escort_same(void)
{
    unsigned i;
    if (oso_escort.lost || !oso_cp_open_same() || !oso_escort_cast() ||
        !oso_cp_roster(oso_escort.heroes,oso_escort.mask) ||
        oso_escort.mask!=(oso_active_roster()&15u)) return 0;
    for (i=0;i<4;i++) if (oso_escort.mask&(1u<<i)) {
        if (i && (!oso_escort.allocation[i] ||
            oso_escort.allocation[i]!=oso_clone_allocation(i+1))) return 0;
        if (!oso_escort.owner[i] || !oso_escort.generation[i] ||
            oso_escort.owner[i]!=oso_owner_id(i) ||
            oso_escort.generation[i]!=oso_actor_generation(i+1)) return 0;
    }
    return 1;
}

static int oso_escort_hold(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                           AI_tdstNodeInterpret *tree,int start)
{
    AI_tdstMind *m;
    AI_tdstComport *c;
    unsigned i;
    if (!oso_cp_opening.stage || oso_cp_opening.status!=oso_cp_glob_status) return 0;
    m=oso_mine_movie_mind(so,5,0,1,8,45);
    if (m && ai && ai==m->p_stReflex && ai!=m->p_stIntelligence) return 0;
    if (!oso_glob_level() || !oso_director_host() || !ai || !tree ||
        ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule ||
        !start || g_ucNRule<1 || g_ucNRule>2 || so!=oso_glob_find(36) ||
        !(m=oso_mine_movie_mind(so,5,0,1,8,45)) || m->p_stIntelligence!=ai ||
        ai->p_stCurrentSchedule || !oso_glob_link(m,1,4,23) ||
        !oso_ly_value(m,0,0,eDsgVarType_Integer,958) ||
        !(c=ai->p_stCurrentComport) || c->ucNbRules!=2 || !c->p_stRules || c->p_stSchedule ||
        c->p_stRules[g_ucNRule-1].p_stNodeInterpret!=tree ||
        (oso_escort.cage && oso_escort.cage!=so)) {
        oso_escort.lost=1;
        return 0;
    }
    if (!oso_escort.cage) {
        oso_escort.cage=so;
        oso_escort.cage_mind=m;
        oso_escort.cage_ai=ai;
        oso_escort.cage_initial=c;
        oso_escort.trees[0]=c->p_stRules[0].p_stNodeInterpret;
        oso_escort.trees[1]=c->p_stRules[1].p_stNodeInterpret;
        oso_escort.friend_actor=oso_glob_find(35);
        oso_escort.friend_mind=oso_mine_movie_mind(oso_escort.friend_actor,17,0,1,27,130);
        oso_escort.switch_actor=oso_glob_find(23);
        if (oso_escort.friend_mind && (oso_escort.friend_ai=oso_escort.friend_mind->p_stIntelligence))
            oso_escort.friend_initial=oso_escort.friend_ai->p_stCurrentComport;
        oso_escort.mask=oso_active_roster()&15u;
        for (i=0;i<4;i++) if (oso_escort.mask&(1u<<i)) {
            oso_escort.heroes[i]=oso_player_actor(i+1);
            oso_escort.owner[i]=oso_owner_id(i);
            if (i) oso_escort.allocation[i]=oso_clone_allocation(i+1);
            oso_escort.generation[i]=oso_actor_generation(i+1);
        }
    }
    if (!oso_escort_same()) oso_escort.lost=1;
    oso_escort.rules|=1u<<(g_ucNRule-1);
    return 1;
}

/* Each candidate owns its placement plan. This only reads serialized
 * fields; the regular actor, World, health and wipe checks still follow. */
static int oso_escort_bit(const OsoSaved *data,unsigned key)
{
    unsigned i;
    int found=-1;
    for (i=0;i<data->scripts;i++) {
        const OsoScriptField *s=data->script+i;
        uint32_t word;
        if (s->id!=3 || s->index!=42 || s->element!=1u+(key-1u)/32u) continue;
        if (found!=-1 || s->family!=2 || s->model!=2 || s->width!=4 || s->memory!=1 || s->flags!=0x5084 ||
            s->type!=eDsgVarType_IntegerArray) return -1;
        memcpy(&word,s->value,sizeof word);
        found=(int)((word>>((key-1u)%32u))&1u);
    }
    return found;
}

static int oso_replay_56(void)
{
    HIE_tdstSuperObject *roots[2],*so;
    int i,found=0;
    roots[0]=gp_stDynamicWorld;
    roots[1]=gp_stInactiveDynamicWorld;
    for (i=0;i<2;i++) {
        if (!roots[i]) return 0;
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            MTH3D_tdstVector a;
            if (!st || st->otObjectPersonalType!=55) continue;
            if (found || st->h_SuperObject!=so || so->hFatherDyn!=roots[i] ||
                st->otObjectFamilyType!=29 || st->otObjectModelType!=41 ||
                (st->ucMiscFlags&GAM_C_Always) || (i && (st->ucMiscFlags&GAM_C_Active)) ||
                !so->hGlobalMatrix) return 0;
            a=*POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);
            if (a.xX!=16730.6211f || a.xY!=-3356.79907f || a.xZ!=-18582.457f) return 0;
            found=1;
        }
    }
    return found;
}

static int oso_replay_76(void)
{
    HIE_tdstSuperObject *so=oso_ly_find(76,29,41,"DS1_CHR_CheckP_I2");
    MTH3D_tdstVector a;
    if (!so || !so->hGlobalMatrix) return 0;
    a=*POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);
    return a.xX==16807.25f && a.xY==-3390.75195f && a.xZ==-18568.5234f;
}

/* Fixed GLob_10 Lum IDs in World key order, 271 through 285. Preserve native ordering,
 * health, counters, retired actors and World; never synthesize an item. */
static int oso_replay_ledger(const OsoSaved *d,unsigned uid)
{
    static const unsigned ids[]={51,52,53,54,39,40,41,42,43,44,58,59,60,61,62};
    unsigned n=d->h.count,i,j,seen=0;
    if ((uid!=56 && uid!=76) || !oso_director_host() || !oso_glob_level() ||
        !oso_replay_76() || n>15 ||
        (uid==56 && !oso_replay_56()) ||
        !oso_saved_osc8(d) || d->h.lums!=n || d->h.cages ||
        (n && d->h.yellow!=(int)n) || !oso_osc8_awards(d) || d->scripts!=52 ||
        d->enemies!=1 || d->enemy[0].id!=31 || d->enemy[0].family!=21 ||
        d->enemy[0].model!=30 || d->enemy[0].hp || !(d->enemy[0].max_hp&OSO_REMOVED) ||
        (d->health[4]&3)!=3 || d->health[4]>15 || d->health[5]!=d->health[4] ||
        oso_escort_bit(d,958)!=1 || oso_escort_bit(d,1143)!=0) return 0;
    for (i=0;i<n;i++) {
        if (d->items[i].family!=9 || d->items[i].model!=37 || d->awards[i]!=1) return 0;
        for (j=0;j<15 && ids[j]!=d->items[i].id;j++) {}
        if (j==15 || (seen&(1u<<j))) return 0;
        seen|=1u<<j;
    }
    /* The other submaps share W43. Their bits affect the count but
     * never turn into new local pickups or a minimum for this marker. */
    {
        unsigned remaining=50;
        for (j=251;j<=300;j++) {
            int owned=oso_escort_bit(d,j);
            if (owned<0) return 0;
            if (j>=271 && j<=285 && owned!=(int)((seen>>(j-271))&1u)) return 0;
            remaining-=(unsigned)owned;
        }
        if (n) return d->yellow_counter[3]==remaining;
        /* OSC8 has no counter bytes for zero awards. Validate the real
         * initialized World slot separately without writing a baseline. */
#ifdef OSO_CREDIT_H
        {
            OsoCreditVars vars;
            HIE_tdstSuperObject *world=oso_credit_world();
            MS_tdxHandleToStandardGame st=oso_std(world);
            if (!st || st->otObjectPersonalType!=2 || (st->ucMiscFlags&GAM_C_Always)) return 0;
            oso_credit_vars(world,&vars);
            return vars.type[43]==eDsgVarType__128To127 && vars.width[43]==1 &&
                   !vars.save[43] && vars.values[43]==remaining &&
                   vars.type[45]==eDsgVarType_0To255 && vars.save[45]==128;
        }
#else
        return 0;
#endif
    }
}

static int oso_replay_capture(const OsoSaved *d,unsigned uid)
{
    /* Held health survives departure. Contact still requires live P2. */
    unsigned live=oso_active_roster();
    return (live&3u)==3u && (d->health[4]&live)==live && oso_replay_ledger(d,uid);
}

static int oso_replay_restore(const OsoSaved *d,const MTH3D_tdstVector *p,int cp2,unsigned nearby)
{
    unsigned uid=nearby==4 ? 76 : 56;
    /* CP1 stores only the live pair even with held guest health.
     * CP2 requires upper-seat health and both serialized support slots. */
    return (!nearby || nearby==4) && (!cp2 || (d->health[4]&12u)) &&
           oso_replay_shape(uid,p,cp2) && oso_replay_ledger(d,uid);
}

static int oso_escort_plan(const OsoSaved *data,OsoEscortPlan *plan)
{
    HIE_tdstSuperObject *marker;
    MTH3D_tdstVector anchor;
    OsoStand floor={0};
    unsigned i,nearby=0;
    int freed;
    if (!oso_glob_level() || !oso_saved_osc8(data)) return 1;
    if (!plan || !plan->pos || !plan->heroes || !plan->heroes[0] || !oso_director_host() ||
        oso_cp_opening.status!=oso_cp_glob_status || oso_cp_opening.stage ||
        oso_cp_glob_status()!=1 || !oso_escort_same() ||
        !oso_cp_roster(plan->heroes,oso_escort.mask) ||
        !oso_escort.cage || oso_escort.rules!=3 || oso_escort.cage!=oso_glob_find(36) ||
        !oso_mine_movie_mind(oso_escort.cage,5,0,1,8,45) ||
        !oso_mine_movie_mind(oso_glob_find(35),17,0,1,27,130) ||
        !(marker=oso_ly_find(76,29,41,"DS1_CHR_CheckP_I2")) || !marker->hGlobalMatrix)
        return 0;
    anchor=*POS_fn_p_stGetTranslationVector(marker->hGlobalMatrix);
    if (!oso_cp_valid(anchor)) return 0;
    for (i=0;i<4;i++) {
        if (!oso_cp_valid(plan->pos[i])) return 0;
        if (oso_cp_distance(anchor,plan->pos[i])<=3.5*3.5) nearby++;
    }
    freed=oso_escort_bit(data,958);
    if (oso_escort_bit(data,1143)!=0) return 0;
    if (!freed && !nearby) return oso_escort_ordinary(plan->pos,plan->cp2);
    /* A mixture of saved locations is ambiguous. Never move a split
     * party, or a save lacking the cage award, into the bridge hazard. */
    if (freed!=1 || !oso_replay_restore(data,plan->pos,plan->cp2,nearby) ||
        !oso_life_floor(plan->heroes[0],&floor) || !oso_cp_target(floor.pos) ||
        !floor.sector || floor.sector!=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&floor.pos))
        return 0;
    plan->origin=floor.pos;
    plan->replay=1;
    return 1;
}

#endif
/* 0 pass through, -1 leave this poll pending, 1 evaluated once. */
int oso_glob_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                  AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int start)
{
    MS_tdxHandleToStandardGame st;
    const OsoGlobActor *p;
    const OsoGlobSite *s;
    AI_tdstMind *m;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    OsoGlobRun run={0};
    unsigned i;
    int id,phase=0;
#ifdef OSO_HAS_CHECKPOINT_HEALTH
    if (oso_cp_opening.stage && oso_cp_opening.status==oso_cp_glob_status && so &&
        (so==oso_escort.cage || ((st=oso_std(so)) && st->otObjectPersonalType==35)) &&
        oso_escort_hold(so,ai,tree,start)) return -1;
#endif
    if (so && so==oso_flower.child) {
        if (!start || !tree || !ai || ai!=g_p_stIntelligence || oso_glob_run ||
            !oso_flower_wait(&oso_flower,tree)) {
            oso_flower.rider=(OsoGlobHero){0};
            return 0;
        }
        c=ai->p_stCurrentComport;
        run.actor=so;
        run.ai=ai;
        run.nodes=tree;
        run.site=oso_glob_flowers+1;
        oso_glob_evaluate(&run,tree,value);
        if (run.reads!=1 || !oso_flower_current(&oso_flower) || ai->p_stCurrentComport!=c)
            oso_flower.rider=(OsoGlobHero){0};
        return 1;
    }
    if (!oso_glob_level() || !so || !(st=oso_std(so)) || !(p=oso_glob_spec(st->otObjectPersonalType+1)) ||
        !oso_director_host() || !ai || !tree || ai!=g_p_stIntelligence || !g_ucNRule ||
        ucIsInSchedule || g_ucIsInMacro || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        !(c=table->p_stComport) || !ai->p_stCurrentComport) return 0;
    id=p->id;
    for (i=0;i<sizeof oso_glob_sites/sizeof *oso_glob_sites;i++) {
        s=oso_glob_sites+i;
        if (s->id!=id || g_ucNRule!=s->rule) continue;
        phase=s->phase<0 ? -s->phase : s->phase;
        if (table->ulNbComport==(s->phase<0 ? 4u : p->behaviors) &&
            ai->p_stCurrentComport==c+phase-1) break;
    }
    if (i==sizeof oso_glob_sites/sizeof *oso_glob_sites) return 0;
    if (id==75 && st->ucHitPointsMax!=99) return 0;
    if (id==74 && !oso_glob.started) return 0; /* waiting for the real gate */
    if (id<46 && (oso_cut || !oso_glob_ready())) return 0;
    if (oso_glob_run || !oso_glob_ready() || !so->hGlobalMatrix || so!=oso_glob_find(id) ||
        so->hFatherDyn!=gp_stDynamicWorld ||
        (ai->p_stCurrentSchedule && !(id==35 && phase==17)) ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_mine_movie_mind(so,p->behaviors,0,0,p->fields,p->bytes)) ||
        ai!=(s->phase<0 ? m->p_stReflex : m->p_stIntelligence)) return -1;
    c+=phase-1;
    if (c->ucNbRules!=s->count || !c->p_stRules ||
        !(run.nodes=c->p_stRules[s->rule-1].p_stNodeInterpret) || !oso_glob_shape(s,run.nodes) ||
        (start ? tree!=run.nodes : ((uintptr_t)tree-(uintptr_t)run.nodes>=sizeof *tree*s->length ||
                                   ((uintptr_t)tree-(uintptr_t)run.nodes)%sizeof *tree || tree->eType!=5))) return -1;
    if (id!=74 && !oso_glob_links(id,m)) return -1;
    if (id<46) {
        if (!oso_glob_choose(so,&run.body,0,s->xy)) return -1;
    } else if (id==46) {
        AI_tdstScriptAI *ref;
        AI_tdstMind *hero;
        if (!start || oso_cut || oso_scene_id() || ai->p_stPrevComport!=table->p_stComport ||
            oso_glob_key(1143)!=(phase==2) ||
            !oso_glob_choose(so,&run.body,1,0)) return -1;
        hero=run.body.object->h_Brain->p_stMind;
        if (!hero->p_stReflex->p_p_stScriptAI || !(ref=*hero->p_stReflex->p_p_stScriptAI) ||
            ref->ulNbComport!=16 || !ref->p_stComport ||
            tree[8].uParam.pComport!=(AI_tdstComport *)ref->p_stComport+3 ||
            (phase==3 && (st->ulCustomBits&GAM_C_CustBitAIUser1))) return -1;
    } else if (id==74) {
        if (!oso_glob_cast(m) || !oso_glob_gate(0) || (!oso_glob.signal && oso_glob_key(1143)!=0) ||
            (phase==4 ? !oso_glob_prompt() : !!oso_cut)) return -1;
        /* The body that passed both native #46 predicates owns the cast.
         * Never redirect an action resume or release to a recycled seat. */
        if (!oso_glob_current()) return -1;
        run.body=oso_glob.body;
    } else {
        /* I2r6 of #74 may already have cleared #46 bit 28. The real P6
         * sender is the handoff; do not make teardown order a new gate. */
        if (!oso_glob_visit() || so!=oso_glob.cine || !oso_glob.started || !oso_glob.signal ||
            oso_glob.consumed || !start || ai->p_stPrevComport!=c-1) return -1;
        if (oso_glob_current()) run.body=oso_glob.body;
        else if (!oso_glob_choose(so,&run.body,0,0)) return -1; /* HP only */
    }
    run.site=s;
    run.actor=so;
    run.ai=ai;
    oso_glob_evaluate(&run,tree,value);
    if (id==46 && run.raised && oso_glob_gate(phase==2) && oso_glob_key(1143)==(phase==2) &&
        (phase==3 ? (st->ulCustomBits&GAM_C_CustBitNoAI)!=0 :
                    !(oso_std(oso_glob_find(82))->ulCustomBits&GAM_C_CustBitNoAI))) {
        oso_glob.world=gp_stDynamicWorld;
        oso_glob.inactive=gp_stInactiveDynamicWorld;
        oso_glob.main=g_stEngineStructure.g_hMainActor;
        oso_glob.gate=so;
        oso_glob.body=run.body;
        oso_glob.started=phase==3;
        oso_glob.replay=phase==2;
        oso_ai_observe(so,1,phase==3 ? "GLOB_FIRST_SEAT" : "GLOB_REPLAY_SEAT",(int)run.body.seat);
    }
    return 1;
}
#endif
