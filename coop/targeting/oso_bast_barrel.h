/* Always.c, after oso_combat_pool.h. Enemy allocations have a serial but
 * no player owner. Neither a reused slot nor an earlier throw is evidence. */
#ifdef OSO_BAST_BARREL_POOL
uint64_t oso_bast_barrel_epoch(void) { return oso_shot_serial; }

uint64_t oso_bast_barrel_serial(unsigned long i,void *child,void *pirate)
{
    const OsoShotOwner *entry;
    if (!child || !pirate || i>=sizeof oso_shots/sizeof *oso_shots ||
        i>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator || child!=&g_stAlways.d_stAlwaysSuperObject[i] ||
        pirate!=g_stAlways.d_hAlwaysGenerator[i]) return 0;
    entry=&oso_shots[i];
    if (entry->allocated!=GAM_g_ulEngineTrameNumber || entry->seat || entry->parent ||
        entry->lease || entry->actor || entry->creator || entry->generator) return 0;
    return entry->serial;
}
#elif !defined(OSO_BAST_BARREL_H)
#define OSO_BAST_BARREL_H
/* GameEng.c. PC Bast_20 #53, I12 rule 1. See bast_barrel_profiles.py.
 * The native interpreter still runs the original tree, including the wait,
 * allocation, IsValidObject, both setters and all subsequent commands. */
extern uint64_t oso_bast_barrel_epoch(void);
extern uint64_t oso_bast_barrel_serial(unsigned long,void *,void *);

typedef struct {
    HIE_tdstSuperObject *pirate,*main,*hero,*world,*child;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *tree;
    tdstEngineObject *model;
    uint64_t lease,epoch,serial;
    unsigned long frame,owner,connection;
    long submap;
    unsigned seat;
    int attempted;
} OsoBastBarrel;

static OsoBastBarrel *oso_bast_throw;
int oso_bast_barrel_running;

/* PC nodes +0..51. Pointer operands are compared after relocation. The
 * runtime caches skip lengths in the tree, notably on action resumption. */
static const struct { unsigned char depth,type; long arg; } oso_bast_nodes[]={
    {1,2,11},{2,11,28},{2,3,2},{3,23,0},{1,0,3},{2,1,0},{3,1,6},{4,3,31},
    {5,11,28},{4,13,0x41000000},{3,1,7},{4,3,14},{5,23,0},{4,11,19},
    {1,0,8},{2,4,174},{3,12,2},{3,12,1},{2,5,1},{3,24,0},
    {2,2,11},{3,11,37},{3,3,66},{4,23,0},{4,2,16},{5,3,210},{6,18,20},
    {5,3,53},{6,16,0},{7,13,0},{7,13,0},{7,13,0x3f000000},
    {2,0,0},{3,1,49},{4,11,37},{2,0,8},
    {3,2,11},{4,2,12},{5,2,25},{6,35,0},{6,11,37},{5,11,0},
    {4,2,12},{5,11,1},{5,9,0},
    {3,2,11},{4,2,12},{5,2,25},{6,35,0},{6,11,37},{5,11,1},{4,12,1}
};

static AI_tdstMind *oso_bast_mind(tdstEngineObject *obj)
{
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

static AI_tdstDsgVarInfo *oso_bast_fields(AI_tdstMind *m,unsigned size,unsigned count)
{
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    if (!m || !m->p_stAIModel || !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        mem->p_p_stDsgVar!=&m->p_stAIModel->p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        vars->ulSize!=size || vars->ucNbDsgVar!=count) return NULL;
    return vars->p_stDsgVarInfo;
}

static AI_tdstNodeInterpret *oso_bast_script(HIE_tdstSuperObject *pirate,AI_tdstIntelligence *ai)
{
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *t;
    unsigned i;
    if (!pirate || pirate!=oso_enemy.actor || !oso_enemy.pirate || oso_enemy.spatial_only ||
        !(st=oso_std(pirate)) || st->h_SuperObject!=pirate || st->otObjectPersonalType!=52 ||
        st->otObjectFamilyType!=18 || st->otObjectModelType!=38 ||
        strcmp(g_stEngineStructure.szLevelName,"Bast_20") || !pirate->hGlobalMatrix ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        HIE_fn_SO_bIsSuperimposed(pirate) || st->ucHitPoints>st->ucHitPointsMax ||
        (!st->ucHitPoints && st->ucHitPointsMax) || oso_enemy_aim_mode(pirate)!=1 ||
        !ai || ai!=g_p_stIntelligence || g_ucNRule!=1 || ucIsInSchedule || g_ucIsInMacro ||
        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(pirate))) || ai!=m->p_stIntelligence ||
        !m->p_stAIModel || ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=17 || !(c=table->p_stComport) ||
        ai->p_stCurrentComport!=c+11 || c[11].p_stSchedule || c[11].ucNbRules!=1 ||
        !c[11].p_stRules || !(t=c[11].p_stRules->p_stNodeInterpret)) return NULL;
    for (i=0;i<sizeof oso_bast_nodes/sizeof *oso_bast_nodes;i++) {
        AI_tdstNodeInterpret *n=t+i;
        if (n->eType!=oso_bast_nodes[i].type || n->ucDepth!=oso_bast_nodes[i].depth ||
            (n->eType!=23 && n->eType!=24 && n->eType!=35 && n->uParam.lValue!=oso_bast_nodes[i].arg))
            return NULL;
    }
    if (!g_stEngineStructure.g_hMainActor || !t[3].uParam.p_stEngObjValue ||
        t[3].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
        t[12].uParam.p_stEngObjValue!=t[3].uParam.p_stEngObjValue) return NULL;
    return t;
}

static int oso_bast_ready(OsoBastBarrel *r)
{
    const char *dir;
    MS_tdxHandleToStandardGame st;
    unsigned i,bit=1u<<(r->seat-1);
    if (oso_seat() || !(dir=getenv("OSO_DIR")) || !*dir ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || !r->main || r->main!=g_stEngineStructure.g_hMainActor ||
        !r->world || r->world!=gp_stDynamicWorld || r->submap!=g_stEngineStructure.lSubMapNumber ||
        r->frame!=GAM_g_ulEngineTrameNumber || oso_scene_active() ||
        oso_encounter_kind()==OSO_SCRIPTED_PART || oso_encounter_waiting() ||
        oso_party_paused() || oso_life_wiped() || oso_reconnecting() ||
        !r->owner || !r->lease || r->owner!=oso_owner_id(r->seat-1) ||
        r->lease!=oso_actor_generation(r->seat) || r->hero!=oso_player_actor(r->seat) ||
        r->hero!=oso_enemy.target || r->hero==r->main || !(bit&oso_active_roster()&oso_combat_roster()) ||
        (bit&oso_fresh_clones()) || !oso_living_hero(r->hero,bit) || !r->hero->hGlobalMatrix ||
        HIE_fn_SO_bIsSuperimposed(r->hero) || oso_shell_staged(r->hero) ||
        oso_ski_staged(r->hero) || oso_mine_staged(r->hero) ||
        oso_razor_recovery_staged(r->hero) ||
        !(st=oso_std(r->hero)) || st->h_SuperObject!=r->hero ||
        st->otObjectFamilyType || st->otObjectModelType || st->otObjectPersonalType<C_AlwaysObjectType ||
        !(st->ucMiscFlags&GAM_C_Always) || st->ucHitPoints>st->ucHitPointsMax) return 0;
    for (i=1;i<=4;i++) if (i!=r->seat &&
        (oso_owner_id(i-1)==r->owner || oso_player_actor(i)==r->hero)) return 0;
    return 1;
}

static uint64_t oso_bast_allocation(OsoBastBarrel *r)
{
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *model,*child;
    AI_tdstDsgVarInfo *v;
    if (!r->child || !r->model || r->model!=r->tree[23].uParam.p_stEngObjValue ||
        !(st=r->model->h_StandardGame) || st->otObjectPersonalType!=14 ||
        st->otObjectFamilyType!=11 || st->otObjectModelType!=14 || !(st->ucMiscFlags&GAM_C_Always) ||
        !(model=oso_bast_mind(r->model)) || !model->p_stAIModel ||
        r->tree[39].uParam.p_stModel!=model->p_stAIModel ||
        r->tree[48].uParam.p_stModel!=model->p_stAIModel ||
        !(st=oso_std(r->child)) || st->h_SuperObject!=r->child || !r->child->hGlobalMatrix ||
        st->otObjectFamilyType!=11 || st->otObjectModelType!=14 ||
        st->otObjectPersonalType<C_AlwaysObjectType || !(st->ucMiscFlags&GAM_C_Always) ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !(child=oso_bast_mind(HIE_fn_hGetSuperObjectObject(r->child))) ||
        child==model || child->p_stAIModel!=model->p_stAIModel ||
        child->p_stDsgMem==model->p_stDsgMem ||
        !(v=oso_bast_fields(child,21,4)) || v[0].ulOffsetInDsgMem || v[0].eDsgVarTypeId!=11 ||
        v[0].eSaveType || v[1].ulOffsetInDsgMem!=20 || v[1].eDsgVarTypeId || v[1].eSaveType)
        return 0;
    return oso_bast_barrel_serial(st->otObjectPersonalType-C_AlwaysObjectType,r->child,r->pirate);
}

/* Function.c: actual GenerateObject result, before d37 receives it. */
void oso_bast_barrel_spawn(void *actor,void *model,void *child,void *next)
{
    OsoBastBarrel *r=oso_bast_throw;
    if (!r) return;
    r->serial=0;
    if (r->attempted) return;
    r->attempted=1;
    if (actor!=r->pirate || next!=r->tree+32 || !child || !oso_bast_ready(r) ||
        oso_bast_script(r->pirate,r->ai)!=r->tree) return;
    r->child=child;
    r->model=model;
    r->serial=oso_bast_allocation(r);
    if (r->serial<=r->epoch || !(r->connection=oso_direct_connection(r->seat))) r->serial=0;
}

/* Operator.c: only after plain Affect has resolved its destination and
 * evaluated its vector RHS. Return NULL to keep the original value. */
void *oso_bast_barrel_position(void *actor,void *dest,void *next)
{
    OsoBastBarrel *r=oso_bast_throw;
    AI_tdstMind *m;
    AI_tdstDsgVarInfo *v;
    HIE_tdstSuperObject *source,*child;
    uint64_t serial;
    if (!r || !(serial=r->serial)) return NULL;
    r->serial=0;
    if (actor!=r->pirate || dest!=r->child || next!=r->tree+45 || !oso_bast_ready(r) ||
        oso_bast_script(r->pirate,r->ai)!=r->tree || oso_bast_allocation(r)!=serial ||
        !(m=oso_bast_mind(HIE_fn_hGetSuperObjectObject(r->pirate))) ||
        !(v=oso_bast_fields(m,267,60)) || v[1].ulOffsetInDsgMem!=4 || v[1].eDsgVarTypeId!=9 ||
        v[1].eSaveType || v[37].ulOffsetInDsgMem!=140 || v[37].eDsgVarTypeId!=9 ||
        v[37].eSaveType) return NULL;
    memcpy(&source,m->p_stDsgMem->p_cDsgMemBuffer+4,sizeof source);
    memcpy(&child,m->p_stDsgMem->p_cDsgMemBuffer+140,sizeof child);
    if (source!=r->main || child!=dest || r->connection!=oso_direct_connection(r->seat)) return NULL;
    ++oso_enemy.reads;
    return r->hero;
}

/* Intell.c: scope lives on the stack for one dispatch. A continuation
 * may start at the throw animation (+18), never at a later assignment. */
int oso_bast_barrel_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                         AI_tdstNodeInterpret *start,AI_tdstGetSetParam *value,int at_start)
{
    OsoBastBarrel run={0};
    if (oso_bast_throw) {
        oso_bast_throw->attempted=1;
        oso_bast_throw->serial=0;
        return 0;
    }
    if (actor!=oso_enemy.actor || !oso_enemy.target ||
        oso_enemy.target==g_stEngineStructure.g_hMainActor ||
        !(run.tree=oso_bast_script(actor,ai)) || start!=run.tree+(at_start ? 0 : 18)) return 0;
    run.pirate=actor;
    run.ai=ai;
    run.hero=oso_enemy.target;
    run.main=g_stEngineStructure.g_hMainActor;
    run.world=gp_stDynamicWorld;
    run.frame=GAM_g_ulEngineTrameNumber;
    run.submap=g_stEngineStructure.lSubMapNumber;
    for (run.seat=2;run.seat<=4;run.seat++) if (run.hero==oso_player_actor(run.seat)) break;
    if (run.seat>4) return 0;
    run.owner=oso_owner_id(run.seat-1);
    run.lease=oso_actor_generation(run.seat);
    if (!oso_bast_ready(&run)) return 0;
    run.epoch=oso_bast_barrel_epoch();
    oso_bast_throw=&run;
    oso_bast_barrel_running=1;
    fn_p_stIntelligenceEvalTreeEngine(actor,start,value);
    oso_bast_barrel_running=0;
    oso_bast_throw=NULL;
    return 1;
}
#endif
