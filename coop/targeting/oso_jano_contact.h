/* Always.c owns the native pool and combat serials. An enemy allocation
 * has no player owner; never turn its intended victim into its shooter. */
#ifdef OSO_JANO_CONTACT_POOL
uint64_t oso_jano_contact_serial(unsigned long i,void *shot,void *generator)
{
    if (!shot || !generator || i>=sizeof oso_shots/sizeof *oso_shots ||
        i>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator || shot!=&g_stAlways.d_stAlwaysSuperObject[i] ||
        generator!=g_stAlways.d_hAlwaysGenerator[i] || oso_shots[i].seat ||
        oso_shots[i].parent) return 0;
    return oso_shots[i].serial;
}
#elif !defined(OSO_JANO_CONTACT_H)
#define OSO_JANO_CONTACT_H
/* GameEng.c after the director. See targeting.jano_contact_profiles. */
extern uint64_t oso_jano_contact_serial(unsigned long,void *,void *);

typedef struct {
    HIE_tdstSuperObject *world,*main,*boss,*shot,*hero;
    tdstEngineObject *recipient;
    void *collider;
    uint64_t serial,lease;
    unsigned long owner,connection;
    long submap;
    unsigned seat;
} OsoJanoContact;

typedef struct {
    OsoJanoContact *pin;
    HIE_tdstSuperObject *actor;
    AI_tdstNodeInterpret *tree,*copy;
    uint64_t serial;
    unsigned long frame;
    unsigned next;
    int sampled,failed;
} OsoJanoRun;

static OsoJanoContact oso_jano_contacts[1024];
static OsoJanoRun *oso_jano_run;
int oso_jano_contact_running;

void oso_jano_contact_forget(unsigned long i)
{
    if (i>=sizeof oso_jano_contacts/sizeof *oso_jano_contacts) return;
    if (oso_jano_run && oso_jano_run->pin==oso_jano_contacts+i) oso_jano_run->failed=1;
    oso_jano_contacts[i]=(OsoJanoContact){0};
}

void oso_jano_contact_reset(void)
{
    if (oso_jano_run) oso_jano_run->failed=1;
    memset(oso_jano_contacts,0,sizeof oso_jano_contacts);
}

static int oso_jano_host(void)
{
    const char *dir;
    return !oso_seat() && !strcmp(g_stEngineStructure.szLevelName,"Vulca_20") &&
        (dir=getenv("OSO_DIR")) && *dir;
}

static int oso_jano_ready(OsoJanoContact *s)
{
    MS_tdxHandleToStandardGame st;
    return s->world && s->world==gp_stDynamicWorld && s->main &&
        s->main==g_stEngineStructure.g_hMainActor && !g_stEngineStructure.g_hNextMainActor &&
        s->submap==g_stEngineStructure.lSubMapNumber && oso_jano_host() &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying && !g_stEngineStructure.xDemoMode &&
        !oso_scene_active() && oso_encounter_kind()!=OSO_SCRIPTED_PART &&
        !oso_party_paused() && !oso_life_wiped() && !oso_encounter_waiting() &&
        (st=oso_std(s->boss)) && st->h_SuperObject==s->boss &&
        st->otObjectPersonalType==40 && st->otObjectFamilyType==15 &&
        st->otObjectModelType==18 && oso_boss_identity(s->boss) &&
        (st->ucMiscFlags&GAM_C_Active) && !(st->ucMiscFlags&GAM_C_DesactivateAtAll) &&
        st->ucHitPoints<=st->ucHitPointsMax && (st->ucHitPoints || !st->ucHitPointsMax);
}

static int oso_jano_hero(OsoJanoContact *s)
{
    unsigned bit,i;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    if (!s->seat || s->seat>4 || !s->lease || !s->owner || !s->connection) return 0;
    bit=1u<<(s->seat-1);
    if (!(oso_active_roster()&oso_combat_roster()&bit) || (oso_fresh_clones()&bit) ||
        s->hero!=oso_player_actor(s->seat) || s->lease!=oso_actor_generation(s->seat) ||
        s->owner!=oso_owner_id(s->seat-1) || !oso_living_hero(s->hero,bit) ||
        !s->hero->hGlobalMatrix || HIE_fn_SO_bIsSuperimposed(s->hero) ||
        oso_shell_staged(s->hero) || oso_ski_staged(s->hero) ||
        !(st=oso_std(s->hero)) || st->h_SuperObject!=s->hero ||
        st->otObjectFamilyType || st->otObjectModelType || st->ucHitPoints>st->ucHitPointsMax ||
        (s->seat==1 ? s->hero!=s->main : s->hero==s->main || !(st->ucMiscFlags&GAM_C_Always)) ||
        !(obj=HIE_fn_hGetSuperObjectObject(s->hero)) || obj!=s->recipient ||
        !s->collider || obj->h_CollSet!=s->collider) return 0;
    for (i=1;i<=4;i++) if (i!=s->seat) {
        HIE_tdstSuperObject *other=i==1 ? s->main : oso_player_actor(i);
        if (s->owner==oso_owner_id(i-1) || other==s->hero ||
            (other && (obj=HIE_fn_hGetSuperObjectObject(other)) && obj->h_CollSet==s->collider))
            return 0;
    }
    return 1;
}

static OsoJanoContact *oso_jano_slot(HIE_tdstSuperObject *shot)
{
    MS_tdxHandleToStandardGame st=oso_std(shot);
    unsigned long i;
    if (!st || st->otObjectFamilyType!=12 || st->otObjectModelType!=12 ||
        st->otObjectPersonalType<C_AlwaysObjectType || !(st->ucMiscFlags&GAM_C_Always))
        return NULL;
    i=st->otObjectPersonalType-C_AlwaysObjectType;
    return i<sizeof oso_jano_contacts/sizeof *oso_jano_contacts ? oso_jano_contacts+i : NULL;
}

/* GenerateObject has returned, but Jano has not yet written d5. Only I2
 * rule 1, immediately after the scoped linked Position read, can bind.
 * The following rule switches Jano to I3; don't require I2 at impact. */
void oso_jano_contact_spawn(void *generator,void *shot,void *next)
{
    OsoJanoContact *s;
    AI_tdstIntelligence *ai=g_p_stIntelligence;
    AI_tdstComport *c;
    tdstEngineObject *obj;
    unsigned i;
    if (!shot || generator!=oso_enemy.actor || !oso_enemy.spatial_only ||
        !oso_jano_host() || oso_jano_attack_phase(generator)!=2 ||
        !(s=oso_jano_slot(shot)) || s->shot) return;
    *s=(OsoJanoContact){0};
    s->world=gp_stDynamicWorld;
    s->main=g_stEngineStructure.g_hMainActor;
    s->submap=g_stEngineStructure.lSubMapNumber;
    s->boss=generator;
    s->shot=shot;
    s->hero=oso_enemy.target;
    if (!oso_jano_ready(s) || !s->hero || !oso_enemy.reads || !ai || g_ucNRule!=1 ||
        ucIsInSchedule || g_ucIsInMacro || !(obj=HIE_fn_hGetSuperObjectObject(s->boss)) ||
        !obj->h_Brain || !obj->h_Brain->p_stMind ||
        ai!=obj->h_Brain->p_stMind->p_stIntelligence ||
        !(c=ai->p_stCurrentComport) || c->ucNbRules!=2 || !c->p_stRules ||
        !c->p_stRules->p_stNodeInterpret || next!=c->p_stRules->p_stNodeInterpret+16 ||
        c->p_stRules->p_stNodeInterpret[3].eType!=E_ti_PersoRef ||
        c->p_stRules->p_stNodeInterpret[3].uParam.p_stEngObjValue!=
            HIE_fn_hGetSuperObjectObject(s->main)) return;
    for (i=1;i<=4;i++) if (s->hero==oso_player_actor(i)) {
        s->seat=i;
        s->owner=oso_owner_id(i-1);
        s->lease=oso_actor_generation(i);
        s->connection=oso_direct_connection(i);
        s->recipient=HIE_fn_hGetSuperObjectObject(s->hero);
        if (s->recipient) s->collider=s->recipient->h_CollSet;
        if (oso_jano_hero(s))
            s->serial=oso_jano_contact_serial((unsigned long)(s-oso_jano_contacts),shot,generator);
        return;
    }
}

/* I8 rule 2 is immediate: one native center-distance comparison and
 * three Ultra commands. No action table, macro or continuation. */
static const struct { unsigned char depth,type; long arg; } oso_jano_nodes[]={
    {1,0,0},{2,1,6},{3,3,10},{4,23,0},{3,13,0x400ccccd},{1,0,8},
    {2,2,24},{3,0,12},{3,4,233},{4,12,100},{4,12,0},{4,2,19},{5,9,2},{5,12,5},
    {2,2,24},{3,0,12},{3,4,232},{4,12,100},{4,12,0},
    {2,2,24},{3,0,12},{3,4,234},{4,12,100},{4,12,0},{4,13,0x40400000},{0,8,0}
};

static AI_tdstNodeInterpret *oso_jano_variant(HIE_tdstSuperObject *shot,AI_tdstIntelligence *ai)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(shot);
    AI_tdstMind *mind;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *v;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) || mind->p_stReflex ||
        !ai || ai!=mind->p_stIntelligence || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport!=9 || !(c=table->p_stComport) || ai->p_stCurrentComport!=c+7 ||
        c[7].p_stSchedule || c[7].ucNbRules!=2 || !c[7].p_stRules ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ulSize!=66 || vars->ucNbDsgVar!=12 ||
        !(v=vars->p_stDsgVarInfo) || v[5].ulOffsetInDsgMem!=64 ||
        v[5].eDsgVarTypeId!=2 || v[5].eSaveType || mem->p_cDsgMemBuffer[64]!=13) return NULL;
    return c[7].p_stRules[1].p_stNodeInterpret;
}

/* Called at the interpreter's statement boundary. Native If chooses
 * whether +6 is ever reached. A miss does not consume the allocation. */
int oso_jano_contact_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoJanoRun *r=oso_jano_run;
    OsoJanoContact *s;
    MS_tdxHandleToStandardGame st;
    if (!r || r->actor!=actor) return 1;
    s=r->pin;
    if (r->failed || actor!=s->shot || r->serial!=s->serial || !s->serial ||
        r->frame!=GAM_g_ulEngineTrameNumber || g_ucNRule!=2 || ucIsInSchedule || g_ucIsInMacro ||
        r->next>=25 || node!=r->copy+r->next || (r->next && !r->sampled) ||
        s->serial!=oso_jano_contact_serial((unsigned long)(s-oso_jano_contacts),actor,s->boss) ||
        !oso_jano_ready(s) || !oso_jano_hero(s) || s!=oso_jano_slot(actor) ||
        !(st=oso_std(s->shot)) || st->h_SuperObject!=actor || !s->shot->hGlobalMatrix ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        r->tree!=oso_jano_variant(actor,g_p_stIntelligence) ||
        s->connection!=oso_direct_connection(s->seat)) {
        r->failed=1;
        return 0;
    }
    r->next=r->next==0 ? 6 : r->next==6 ? 14 : r->next==14 ? 19 : 25;
    return 1;
}

void oso_jano_contact_sample(void *actor,void *origin,void *target,void *next,float distance)
{
    OsoJanoRun *r=oso_jano_run;
    if (!r || r->actor!=actor) return;
    if (r->next!=6 || r->sampled || actor!=r->pin->shot || origin!=actor ||
        target!=r->pin->hero || next!=r->copy+4 || !(distance>=0 && distance<MTH_C_InfinitPlus))
        r->failed=1;
    else r->sampled=1;
}

/* 0: ordinary native rule; -1: finish only this contact; 1: evaluated.
 * Never let a revoked lease fall back to the original MainActor writes. */
int oso_jano_contact_rule(HIE_tdstSuperObject *shot,AI_tdstIntelligence *ai,
                          AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int at_start)
{
    AI_tdstNodeInterpret copy[sizeof oso_jano_nodes/sizeof *oso_jano_nodes],*expected;
    OsoJanoContact *s;
    OsoJanoRun run={0};
    unsigned i;
    if (g_ucNRule!=2 || !(s=oso_jano_slot(shot)) || (!s->shot && !oso_jano_host()) ||
        !(expected=oso_jano_variant(shot,ai))) return 0;
    if (!at_start || tree!=expected || !s->serial || s->shot!=shot || oso_jano_run ||
        ai!=g_p_stIntelligence || !s->main || s->main!=g_stEngineStructure.g_hMainActor ||
        !s->world || s->world!=gp_stDynamicWorld) return -1;
    for (i=0;i<sizeof copy/sizeof *copy;i++) {
        if (tree[i].ucDepth!=oso_jano_nodes[i].depth || tree[i].eType!=oso_jano_nodes[i].type ||
            (i==3 ? tree[i].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->main) :
             tree[i].uParam.lValue!=oso_jano_nodes[i].arg)) return -1;
        copy[i]=tree[i];
        copy[i].uwNodeToSkip=0;
        if (i==3 || i==7 || i==15 || i==20) {
            copy[i].eType=E_ti_PersoRef;
            copy[i].uParam.p_stEngObjValue=s->recipient;
        }
    }
    run.pin=s;
    run.actor=shot;
    run.serial=s->serial;
    run.frame=GAM_g_ulEngineTrameNumber;
    run.tree=tree;
    run.copy=copy;
    oso_jano_run=&run;
    oso_jano_contact_running=1;
    fn_p_stIntelligenceEvalTreeEngine(shot,copy,value);
    oso_jano_contact_running=0;
    oso_jano_run=NULL;
    if (run.failed || !run.sampled || (run.next!=6 && run.next!=25)) {
        if (s->serial==run.serial) s->serial=0;
        return -1;
    }
    return 1;
}
#endif
