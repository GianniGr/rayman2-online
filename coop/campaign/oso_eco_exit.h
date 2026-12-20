/* GameEng.c after oso_morb_fade.h and oso_colossus.h. ECO's I1 wait
 * stays on its real action table. I2-I5 here are immediate rules only.
 * See python -B -m campaign.eco_profiles for the installed PC identities. */
#ifndef OSO_ECO_EXIT_H
#define OSO_ECO_EXIT_H

typedef struct {
    const char *map,*name;
    int uid,family,model;
    float outer,inner;
    int first,alternate,lever; /* one-based I4 rules and switch UID */
} OsoEcoProfile;
static const OsoEcoProfile oso_eco_profiles[]={
    {"Boat01","ECO_au_revoir_rayman_I3",23,15,17,48,25,1,0,0},
    {"Boat02","ECO_au_revoir_rayman_I1",87,21,26,17,14,2,0,0},
    {"Plum_10","ECO_au_revoir_rayman_I3",221,16,54,8,6,7,0,0},
    {"Plum_10","ECO_au_revoir_rayman_I4",223,16,54,13.7f,13,3,0,0},
    {"Plum_10","ECO_au_revoir_rayman_I1",219,16,54,5,2,6,8,67},
    {"Plum_10","ECO_au_revoir_rayman_I2",220,16,54,5,5,4,5,68}
};
static const struct { int selector; const char *literal; } oso_eco_routes[]={
    {0,NULL},{1,"boat02"},{2,"astro_00"},{110,"plum_10$02"},{111,"plum_10$02$01"},
    {112,"plum_10$02$02"},{120,"plum_10$03"},{121,"plum_10$03$01"},{130,"plum_10$04"}
};
static const char *const oso_eco_levers[]={"YAL_STN_tour_nique_I1","YAL_STN_tour_nique_I2"};

/* PC depth, type, raw operand; negative tokens are relocated references. */
enum { ECO_I2=-2, ECO_I3=-3, ECO_I4=-4, ECO_I5=-5, ECO_HERO=-6, ECO_KEY=-7, ECO_MAP=-8 };
static const OsoFadeNode oso_eco_init[]={
    {1,5,0},{2,12,300},{1,4,341},{2,12,4},{1,2,11},{2,11,5},
    {2,2,1},{3,11,3},{3,11,2},{1,4,69},{2,28,ECO_I3},{0,8,0}
};
static const OsoFadeNode oso_eco_entry[]={
    {1,0,0},{2,1,6},{3,3,3},{4,0,12},{3,11,3},{1,0,8},
    {2,4,341},{3,12,1},{2,2,24},{3,0,12},{3,4,11},{4,12,1},
    {2,0,1},{3,1,75},{4,12,29},{2,0,8},{3,4,69},{4,28,ECO_I2},
    {2,0,9},{3,4,69},{4,28,ECO_I5},{0,8,0}
};
static const OsoFadeNode oso_eco_radial[]={
    {1,2,11},{2,11,6},{2,3,3},{3,0,12},
    {1,2,24},{2,0,12},{2,4,12},{3,2,2},{4,2,3},{5,2,1},
    {6,11,6},{6,11,2},{5,11,5},{4,12,255},
    {1,0,3},{2,1,6},{3,11,6},{3,11,2},{1,0,8},{2,4,69},{3,28,ECO_I4},{0,8,0}
};
static const OsoFadeNode oso_eco_plane[]={
    {1,2,11},{2,11,6},{2,3,31},{3,2,24},{4,23,ECO_HERO},{4,3,5},{5,0,11},
    {1,2,24},{2,0,12},{2,4,12},{3,2,2},{4,2,3},{5,2,1},
    {6,11,6},{6,11,2},{5,11,5},{4,12,255},
    {1,0,3},{2,1,6},{3,11,6},{3,11,2},{1,0,8},{2,0,0},{3,1,0},
    {4,1,49},{5,11,4},{4,2,24},{5,11,4},{5,1,75},{6,12,28},{2,0,8},
    {3,2,11},{4,11,0},{4,11,1},{2,4,69},{3,28,ECO_I4},{0,8,0}
};
static const OsoFadeNode oso_eco_retreat[]={
    {1,0,4},{2,1,7},{3,11,6},{3,11,3},{1,0,8},
    {2,2,24},{3,0,12},{3,4,12},{4,13,0x437f0000},
    {2,2,24},{3,0,12},{3,4,11},{4,12,0},{2,4,341},{3,12,4},
    {2,4,69},{3,28,ECO_I3},{0,8,0}
};
/* r1 saves HP unconditionally, even when a later rule matches. */
static const OsoFadeNode oso_eco_dispatch[]={
    {1,4,1},{2,23,ECO_HERO},{2,3,43},{3,23,ECO_HERO},
    {1,0,0},{2,1,4},{3,11,0},{3,12,ECO_KEY},{1,0,8},
    {2,4,86},{3,20,ECO_MAP},{0,8,0}
};

enum { ECO_COUNT=sizeof oso_eco_profiles/sizeof *oso_eco_profiles };
typedef struct {
    OsoFade who; /* shared private hero storage, roster, lease and socket checks */
    const OsoEcoProfile *profile;
    AI_tdstMind *mind;
    void *model;
    AI_tdstScriptAI *script;
    MS_tdxHandleToStandardGame controller;
    AI_tdstNodeInterpret *trees[9];
    HIE_tdstSuperObject *lever;
    char *initial,*vars;
    int route,phase,rule;
    unsigned long frame;
    float distance;
    unsigned hp;
    /* Boat01 #23 and Boat02 #87. Bound at the authenticated I3 -> I2 edge, never
     * reconstructed from an ownerless I2 or retained across a drop. */
    AI_tdstNodeInterpret *init;
    AI_tdstActionTable *actions;
    AI_tdstActionTableEntry *entries;
    AI_tdstDsgMem *memory;
    tdstEngineObject *object;
    MS_tdxHandleTo3dData draw;
    int polling;
    unsigned retired;
} OsoEco;
static OsoEco oso_eco_pins[ECO_COUNT];
typedef struct {
    OsoEco *pin;
    AI_tdstNodeInterpret *copy;
    unsigned long frame;
    int at,phase,rule,sampled,display,read,saving,consumed,failed;
    float distance;
} OsoEcoRun;
static OsoEcoRun *oso_eco_run;
int oso_eco_running;

void oso_eco_reset(void)
{
    if (oso_eco_run) oso_eco_run->failed=1;
    memset(oso_eco_pins,0,sizeof oso_eco_pins);
}

static int oso_eco_index(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st=oso_std(actor);
    int i;
    for (i=0;i<ECO_COUNT;i++) {
        const OsoEcoProfile *p=oso_eco_profiles+i;
        const char *dir,*opt;
        if (actor && actor==oso_eco_pins[i].who.actor) return i;
        if (!st || st->otObjectPersonalType!=p->uid-1 ||
            !oso_director_map_equal(g_stEngineStructure.szLevelName,p->map) || oso_seat()) continue;
        dir=getenv("OSO_DIR");
        opt=getenv("OSO_CAMPAIGN");
        if (dir && *dir && opt && !strcmp(opt,"1")) return i;
    }
    return -1;
}

static int oso_eco_shape(OsoFade *s,AI_tdstNodeInterpret *n,const OsoFadeNode *spec,int rule)
{
    if (!n) return 0;
    for (;;n++,spec++) {
        if (n->ucDepth!=spec->depth || n->eType!=spec->type) return 0;
        switch (spec->arg) {
        case ECO_I2: case ECO_I3: case ECO_I4: case ECO_I5:
            if (n->uParam.pComport!=s->table+(-spec->arg-1)) return 0;
            break;
        case ECO_HERO:
            if (n->uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->main)) return 0;
            break;
        case ECO_KEY: if (n->uParam.lValue!=oso_eco_routes[rule].selector) return 0; break;
        case ECO_MAP:
            if (!n->uParam.szString || strcmp(n->uParam.szString,oso_eco_routes[rule].literal)) return 0;
            break;
        default:
            if (n->uParam.lValue!=spec->arg) return 0;
            if (!spec->depth) return 1;
        }
    }
}

/* Type-9 d4 holds a SuperObject, not a literal engine object. */
enum { ECO_SPAN=16+sizeof(void *), ECO_DISTANCE=ECO_SPAN+4 };
static float oso_eco_float(const char *buf,int offset)
{
    float x;
    memcpy(&x,buf+offset,sizeof x);
    return x;
}

static int oso_eco_fields(OsoEco *g,AI_tdstDsgMem *mem,int bind)
{
    static const unsigned offsets[]={0,4,8,12,16,ECO_SPAN,ECO_DISTANCE},types[]={5,5,7,7,9,7,7};
    const OsoEcoProfile *p=g->profile;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    int i;
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_cDsgMemBufferInit ||
        mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit || !mem->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=7 || model->ulSize!=ECO_DISTANCE+4 ||
        !(v=model->p_stDsgVarInfo)) return 0;
    for (i=0;i<7;i++) if (v[i].eSaveType || v[i].eDsgVarTypeId!=types[i] ||
        v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    if (bind) {
        g->initial=mem->p_cDsgMemBufferInit;
        g->vars=mem->p_cDsgMemBuffer;
    }
    if (mem->p_cDsgMemBufferInit!=g->initial || mem->p_cDsgMemBuffer!=g->vars) return 0;
    for (i=0;i<2;i++) {
        const char *b=i ? g->vars : g->initial;
        int32_t keys[2];
        memcpy(keys,b,sizeof keys);
        if (keys[0]!=oso_eco_routes[i ? g->route : p->first].selector ||
            keys[1]!=oso_eco_routes[p->alternate].selector || oso_eco_float(b,8)!=p->inner ||
            oso_eco_float(b,12)!=p->outer || memcmp(b+16,&g->lever,sizeof g->lever)) return 0;
    }
    return oso_eco_float(g->initial,ECO_SPAN)==100 && oso_eco_float(g->initial,ECO_DISTANCE)==100 &&
        oso_eco_float(g->vars,ECO_SPAN)==(float)(p->outer-p->inner);
}

static int oso_eco_controller(OsoEco *g,int bind)
{
    const OsoEcoProfile *p=g->profile;
    OsoFade *s=&g->who;
    const char *name,*expected=getenv("OSO_EXPECT_MAP");
    HIE_tdstSuperObject *so,*lever=NULL;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    int i,found=0,k=p->lever ? 4 : 1;
    static const unsigned counts[]={1,2,1,12,2};
    if (!oso_director_host() || !expected || !oso_director_map_equal(expected,p->map) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,p->map) || !oso_visit_started ||
        !oso_world_required() || oso_world_preview.active || oso_stage==OSO_ENCOUNTER_DEFEATED ||
        oso_collect==2 || oso_life_wiped() || oso_reconnecting() || oso_scene_active() ||
        oso_control_sequence() || g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        !s->world || s->world!=gp_stDynamicWorld || s->submap!=g_stEngineStructure.lSubMapNumber ||
        s->main!=g_stEngineStructure.g_hMainActor || !(st=oso_std(s->main)) ||
        st->h_SuperObject!=s->main || st->otObjectPersonalType || st->otObjectFamilyType ||
        st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always)) return 0;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        if (!(st=oso_std(so))) continue;
        if (p->lever && st->otObjectPersonalType==p->lever-1) {
            if (lever || st->h_SuperObject!=so || so->hFatherDyn!=s->world ||
                st->otObjectFamilyType!=26 || st->otObjectModelType!=33 || (st->ucMiscFlags&GAM_C_Always) ||
                !(name=fn_szFindPersonalTypeNameOfPersonalType(p->lever-1)) ||
                strcmp(name,oso_eco_levers[p->lever-67])) return 0;
            lever=so;
        }
        if (st->otObjectPersonalType!=p->uid-1) continue;
        if (found || so!=s->actor || st->h_SuperObject!=so || so->hFatherDyn!=s->world ||
            !so->hGlobalMatrix || st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
            !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            (st->ulCustomBits&GAM_C_CustBitNoAI) || !!(st->ulCustomBits&(1ul<<28))!=!!p->lever ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(p->uid-1)) || strcmp(name,p->name)) return 0;
        found=1;
    }
    if (!found || (!!p->lever!=!!lever) || !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(s->actor))) ||
        !m->p_stAIModel ||
        m->p_stReflex || !s->ai || s->ai!=m->p_stIntelligence || s->ai->p_stCurrentSchedule ||
        !s->ai->p_p_stScriptAI || !(script=*s->ai->p_p_stScriptAI) || script->ulNbComport!=5 ||
        !(c=script->p_stComport)) return 0;
    for (i=0;i<5;i++) if (c[i].ucNbRules!=counts[i] || !c[i].p_stRules || c[i].p_stSchedule) return 0;
    if (bind) {
        s->table=c;
        g->lever=lever;
        g->mind=m;
        g->model=m->p_stAIModel;
        g->script=script;
        g->controller=oso_std(s->actor);
        s->entry=c[2].p_stRules->p_stNodeInterpret;
        s->plane=c[k].p_stRules->p_stNodeInterpret;
        g->trees[0]=c[k].p_stRules[1].p_stNodeInterpret;
        for (i=1;i<=8;i++) g->trees[i]=c[3].p_stRules[i-1].p_stNodeInterpret;
    }
    if (s->table!=c || g->mind!=m || g->lever!=lever || g->model!=m->p_stAIModel ||
        g->controller!=oso_std(s->actor) || g->script!=script ||
        s->entry!=c[2].p_stRules->p_stNodeInterpret || s->plane!=c[k].p_stRules->p_stNodeInterpret ||
        g->trees[0]!=c[k].p_stRules[1].p_stNodeInterpret || !oso_eco_fields(g,m->p_stDsgMem,bind) ||
        !oso_eco_shape(s,c->p_stRules->p_stNodeInterpret,oso_eco_init,0) ||
        !oso_eco_shape(s,s->entry,oso_eco_entry,0) ||
        !oso_eco_shape(s,s->plane,p->lever ? oso_eco_plane : oso_eco_radial,0) ||
        !oso_eco_shape(s,g->trees[0],oso_eco_retreat,0)) return 0;
    for (i=1;i<=8;i++) if (g->trees[i]!=c[3].p_stRules[i-1].p_stNodeInterpret ||
        !oso_eco_shape(s,g->trees[i],oso_eco_dispatch+(i==1 ? 0 : 4),i)) return 0;
    return 1;
}

static int oso_eco_mode(OsoEco *g)
{
    OsoFade *s=&g->who;
    AI_tdstComport *prev=s->ai->p_stPrevComport;
    if (s->ai->p_stCurrentComport!=s->table+g->phase-1) return 0;
    if (g->phase==3) return prev==s->table || prev==s->table+(g->profile->lever ? 4 : 1);
    if (g->phase==4) return prev==s->table+(g->profile->lever ? 4 : 1);
    return prev==s->table+2;
}

static int oso_eco_live(OsoFade *s)
{
    unsigned i;
    if (!oso_fade_live(s)) return 0;
    for (i=1;i<=4;i++) if (i!=s->seat) {
        HIE_tdstSuperObject *peer=i==1 ? s->main : oso_player_actor(i);
        tdstEngineObject *o;
        if (peer && (o=HIE_fn_hGetSuperObjectObject(peer)) &&
            (o==s->recipient || o->h_3dData==s->draw || o->h_StandardGame==s->standard)) return 0;
    }
    return 1;
}

/* Never change a behavior or write a selector. Native retreat owns its
 * own reset. Undo a cancelled display only on the same untouched body.
 * A same-map link reinitializes P1, but not a faded guest. */
static void oso_eco_drop(OsoEco *g,int consumed)
{
    OsoFade *s=&g->who;
    if (s->displayed && oso_director_host() && !oso_reconnecting() && !oso_life_wiped() &&
        !g_stEngineStructure.g_hNextMainActor &&
        (s->submap==g_stEngineStructure.lSubMapNumber || (consumed && s->seat!=1)) &&
        oso_eco_live(s) && oso_fade_connected(s) && s->hero->fTransparenceLevel==s->last &&
        !(s->hero->lDrawModeMask&GLI_C_lIsNotGrided) && !(s->draw->lDrawMask&GLI_C_lIsNotGrided)) {
        s->hero->lDrawModeMask|=s->mask&GLI_C_lIsNotGrided;
        s->draw->lDrawMask|=s->draw_mask&GLI_C_lIsNotGrided;
        s->hero->fTransparenceLevel=s->before;
        PLA_fn_vUpdateTransparencyForModules(s->hero);
    }
    *g=(OsoEco){0};
}

static int oso_eco_intact(OsoEco *g)
{
    OsoFade *s=&g->who;
    return s->seat && oso_eco_controller(g,0) && oso_eco_mode(g) && oso_eco_live(s) &&
        s->displayed && !(s->hero->lDrawModeMask&GLI_C_lIsNotGrided) &&
        !(s->draw->lDrawMask&GLI_C_lIsNotGrided) && s->hero->fTransparenceLevel==s->last;
}

static int oso_eco_owned(OsoEco *g)
{
    return oso_eco_intact(g) && oso_fade_connected(&g->who);
}

/* Only the two verified radial Boat exits have this recovery history.
 * The controller, script and both DSG buffers are checked separately. */
static int oso_eco_boat(const OsoEco *g)
{
    return (g==oso_eco_pins && g->profile==oso_eco_profiles && g->route==1) ||
           (g==oso_eco_pins+1 && g->profile==oso_eco_profiles+1 && g->route==2);
}

/* fn_vReinitComport clears all three action entries. Reuse the read-only
 * overlap checks, never Morb's tickets, signals or behavior indices. */
static int oso_eco_private(OsoEco *g,int bind)
{
    OsoFade *s=&g->who;
    OsoFadeRecovery view={0};
    HIE_tdstSuperObject *so;
    unsigned i,seat=g->retired ? g->retired : s->seat;
    if (!oso_eco_boat(g) || g->phase!=2 || g->rule!=1 ||
        g->hp || (!g->retired && !s->displayed) || seat<2 || seat>4 ||
        !s->owner || !s->connection || !s->lease || !oso_fr_permitted() || oso_fade_paused() ||
        (uintptr_t)s->ai->ulNoComportInit!=(uintptr_t)s->table ||
        g->script->ucActionTableNbEntry!=3 || !oso_fr_idle(s->ai)) return 0;
    if (bind) {
        g->init=s->table->p_stRules->p_stNodeInterpret;
        g->actions=s->ai->p_stActionTable;
        g->entries=g->actions->p_stEntry;
        g->memory=g->mind->p_stDsgMem;
        g->object=HIE_fn_hGetSuperObjectObject(s->actor);
        g->draw=g->object->h_3dData;
    }
    if (!g->init || g->init!=s->table->p_stRules->p_stNodeInterpret ||
        (g->init->uwNodeToSkip && g->init->uwNodeToSkip!=2) ||
        s->ai->p_stActionTable!=g->actions || g->actions->p_stEntry!=g->entries ||
        g->memory!=g->mind->p_stDsgMem || g->object!=HIE_fn_hGetSuperObjectObject(s->actor) ||
        !g->draw || g->object->h_3dData!=g->draw) return 0;
    view.gate.actor=s->actor;
    view.gate.ai=s->ai;
    view.gate.alpha=g->vars;
    view.mind=g->mind;
    view.actions=g->actions;
    view.entries=g->entries;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn)
        if (!oso_fr_other(&view,so)) return 0;
    for (i=1;i<=4;i++) {
        tdstEngineObject *o;
        so=i==1 ? s->main : oso_player_actor(i);
        if (so && (so==s->actor || !oso_fr_other(&view,so) ||
            !(o=HIE_fn_hGetSuperObjectObject(so)) || o->h_3dData==g->draw)) return 0;
    }
    return 1;
}

static int oso_eco_band(OsoEco *g)
{
    OsoFade *s=&g->who;
    return g->init && oso_eco_boat(g) && s->seat>=2 && s->seat<=4 && g->phase==2 && g->rule==1 &&
        g->frame+1==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        g->distance>g->profile->inner && g->distance<g->profile->outer && s->last>0 && s->last<255 &&
        oso_eco_intact(g) && g->distance==oso_eco_float(g->vars,ECO_DISTANCE);
}

/* The relay publishes drivers before presence. If the close races this
 * frame's actor sync, accept ONLY the exact prospective vacancy row as
 * reason to block I2 for one traversal. It does not authorize a reset. */
static int oso_eco_retire(OsoEco *g)
{
    OsoFade *s=&g->who;
    unsigned long owners[4],generations[4];
    unsigned i;
    int ok;
    extern FILE *oso_open_driver_snapshot(void);
    FILE *f;
    if (!oso_eco_band(g) || !oso_eco_private(g,0)) return 0;
    for (i=0;i<4;i++) owners[i]=oso_owner_id(i);
    owners[s->seat-1]=0;
    if (!(f=oso_open_driver_snapshot())) return 0;
    ok=oso_driver_binding(f,oso_active_roster()&~(1u<<(s->seat-1)),owners,generations);
    if (fclose(f) || !ok) return 0;
    g->retired=s->seat;
    s->seat=s->displayed=0;
    s->hero=NULL;
    s->recipient=NULL;
    s->standard=NULL;
    s->draw=NULL;
    s->vars=NULL;
    return 1;
}

static void oso_eco_tick(void)
{
    int i;
    for (i=0;i<ECO_COUNT;i++) {
        OsoEco *g=oso_eco_pins+i;
        OsoFade *s=&g->who;
        unsigned long generations[4];
        g->polling=0;
        if (g->retired) {
            if (g->retired<=4 && (oso_active_roster()&(1u<<(g->retired-1))) &&
                oso_owner_id(g->retired-1)==s->owner && oso_actor_generation(g->retired)==s->lease &&
                g->frame+2==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
                oso_eco_controller(g,0) && oso_eco_mode(g) && oso_eco_private(g,0))
                g->polling=1;
            else *g=(OsoEco){0};
            continue;
        }
        /* drivers.txt may already show a departure or JOIN while presence
         * still describes the prior bodies. Defer that read to sync only
         * for a complete in-band Boat traversal. A changed socket vetoes. */
        if (oso_eco_band(g)) {
            if (!oso_eco_private(g,0)) g->init=NULL;
            else if (oso_fr_snapshot(generations) && generations[s->seat-1]!=s->connection) {
                *g=(OsoEco){0};
                continue;
            } else {
                g->polling=1;
                continue;
            }
        }
        /* r2 and I4 must follow r1 synchronously, never across ticks. */
        if (g->who.seat && (g->phase==4 || g->rule!=1 || !oso_eco_owned(g))) oso_eco_drop(g,0);
    }
}

/* GameEng.c after actor, life and checkpoint sync, outside the interpreter.
 * The old body may already be gone. Only a full, unreserved vacancy can
 * consume this one-step witness. Never select a successor here. */
static void oso_eco_boat_sync(OsoEco *g)
{
    OsoFade *s=&g->who;
    unsigned long generations[4];
    unsigned seat=g->retired ? g->retired : s->seat,i,live;
    int survivor=0;
    AI_tdstIntelligence *ai;
    if (!g->polling) return;
    g->polling=0;
    if (oso_eco_run || oso_eco_running || !seat || seat>4 ||
        g->frame+(g->retired ? 2 : 1)!=g_stEngineStructure.stEngineTimer.ulTrameNumber) goto revoke;
    if (!oso_fr_snapshot(generations)) {
        if (oso_eco_retire(g)) return;
        goto revoke;
    }
    if (oso_active_roster()&(1u<<(seat-1))) {
        if (!g->retired && generations[seat-1]==s->connection && oso_eco_intact(g)) return;
        goto revoke;
    }
    if (!g->init || generations[seat-1] || oso_owner_id(seat-1) ||
        oso_player_actor(seat) || oso_actor_generation(seat) ||
        !oso_eco_controller(g,0) || !oso_eco_mode(g) || !oso_eco_private(g,0) ||
        g->distance!=oso_eco_float(g->vars,ECO_DISTANCE) ||
        ((g->controller->ulCustomBits&GAM_C_CustBitNoAIWhenTooFar) &&
         fn_bStandardGameIsTooFar(g->controller))) goto revoke;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    for (i=1;i<=4;i++) {
        OsoFade candidate={0};
        if (oso_owner_id(i-1)==s->owner || oso_owner_id(i-1)==s->connection ||
            generations[i-1]==s->connection || generations[i-1]==s->owner ||
            oso_actor_generation(i)==s->lease) goto revoke;
        candidate.main=s->main;
        candidate.world=s->world;
        if (generations[i-1] && oso_fade_body(&candidate,i,live,1) && oso_eco_live(&candidate))
            survivor=1;
    }
    if (!survivor) goto revoke;
    ai=s->ai;
    *g=(OsoEco){0};
    fn_vReinitComport(ai); /* native I1: wait 300, frequency 4, d5, I3 */
    return;
revoke:
    *g=(OsoEco){0};
}

static void oso_eco_sync(void)
{
    oso_eco_boat_sync(oso_eco_pins);
    oso_eco_boat_sync(oso_eco_pins+1);
}

static int oso_eco_current(OsoEcoRun *r)
{
    OsoEco *g=r->pin;
    OsoFade *s=&g->who;
    MS_tdxHandleToStandardGame st;
    return !r->failed && !r->consumed && !oso_fade_paused() && !oso_reconnecting() &&
        g->phase==r->phase && g->rule==r->rule && g_ucNRule==r->rule && !ucIsInSchedule &&
        !g_ucIsInMacro && g_p_stIntelligence==s->ai && !g_stEngineStructure.g_hNextMainActor &&
        r->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        s->submap==g_stEngineStructure.lSubMapNumber && (st=oso_std(s->actor)) &&
        st==g->controller && st->h_SuperObject==s->actor && (st->ucMiscFlags&GAM_C_Active) &&
        !(st->ucMiscFlags&GAM_C_DesactivateAtAll) && !(st->ulCustomBits&GAM_C_CustBitNoAI) &&
        !!(st->ulCustomBits&(1ul<<28))==!!g->profile->lever &&
        oso_eco_live(s) && oso_eco_mode(g) && oso_eco_fields(g,g->mind->p_stDsgMem,0);
}

/* Observe the actual native operands, including the reversed local Y pair. */
void oso_eco_sample(void *actor,void *origin,void *target,void *next,int axis,float d)
{
    OsoEcoRun *r=oso_eco_run;
    OsoFade *s;
    if (!r) return;
    s=&r->pin->who;
    if (r->at || r->sampled || r->rule!=1 || r->phase==4 || actor!=s->actor ||
        !oso_eco_current(r) || !(d>-MTH_C_InfinitPlus && d<MTH_C_InfinitPlus) ||
        (r->phase==5 ? !axis || next!=r->copy+7 || origin!=s->hero || target!=actor :
         axis || next!=r->copy+4 || origin!=actor || target!=s->hero || d<0)) r->failed=1;
    else {
        r->distance=d<0 ? -d : d;
        r->sampled=1;
    }
}

/* After parameter evaluation, before either native display side effect. */
int oso_eco_display(void *actor,void *hero,void *next,int procedure)
{
    OsoEcoRun *r=oso_eco_run;
    OsoFade *s;
    int at;
    if (!r) return 1;
    s=&r->pin->who;
    at=r->at;
    if (actor==s->actor && hero==s->hero && oso_eco_current(r) && oso_fade_connected(s) &&
        ((r->phase==3 && at==8 && !r->display && procedure==11 && next==r->copy+12) ||
         (r->rule==2 && r->phase!=4 && at==5 && !r->display && procedure==12 && next==r->copy+9) ||
         (r->rule==2 && r->phase!=4 && at==9 && r->display==1 && procedure==11 && next==r->copy+13) ||
         (r->rule==1 && (r->phase==2 || r->phase==5) && at==(r->phase==2 ? 4 : 7) &&
          !r->display && procedure==12 && next==r->copy+at+10))) {
        ++r->display;
        return 1;
    }
    r->failed=1;
    return 0;
}

void oso_eco_read(void *actor,void *next,void *object,long hp)
{
    OsoEcoRun *r=oso_eco_run;
    if (!r) return;
    if (r->phase!=4 || r->rule!=1 || r->at || r->read || next!=r->copy+4 ||
        actor!=r->pin->who.actor || object!=r->pin->who.recipient || !oso_eco_current(r) ||
        hp!=(long)r->pin->who.standard->ucHitPoints) r->failed=1;
    else r->read=(int)hp;
}

int oso_eco_hp(void *actor,void *next,void *object,long hp)
{
    OsoEcoRun *r=oso_eco_run;
    if (!r) return oso_eco_index(actor)<0;
    if (!r->read || r->saving || r->at || hp!=r->read || next!=r->copy+4 ||
        actor!=r->pin->who.actor || object!=r->pin->who.recipient || !oso_eco_current(r) ||
        !oso_eco_owned(r->pin) || hp!=(long)r->pin->who.standard->ucHitPoints) {
        r->failed=1;
        return 0;
    }
    r->saving=1;
    return 1;
}

void oso_eco_saved(void *actor,void *next,void *object,unsigned hp)
{
    OsoEcoRun *r=oso_eco_run;
    if (!r) return;
    if (!r->saving || r->pin->hp || r->at || hp!=(unsigned)r->read || next!=r->copy+4 ||
        actor!=r->pin->who.actor || object!=r->pin->who.recipient || !oso_eco_current(r) ||
        hp!=r->pin->who.standard->ucSaveHitPoints) r->failed=1;
    else r->pin->hp=hp;
}

static int oso_eco_switched(OsoEco *g)
{
    MS_tdxHandleToStandardGame st=g->lever ? oso_std(g->lever) : NULL;
    return st && !(st->ucMiscFlags&GAM_C_DesactivateAtAll) && (st->ulCustomBits&(1ul<<27));
}

static int oso_eco_finish(OsoEco *g)
{
    return g->distance<g->profile->inner && g->distance==oso_eco_float(g->vars,ECO_DISTANCE) &&
        g->who.last==0 && g->who.hero->fTransparenceLevel==0 &&
        g->route==(oso_eco_switched(g) ? g->profile->alternate : g->profile->first);
}

static int oso_eco_receipt(OsoEco *g)
{
    return g->hp && g->hp==g->who.standard->ucHitPoints && g->hp==g->who.standard->ucSaveHitPoints;
}

/* Only permit commands actually reached by the interpreter. If4 and If8
 * remain native conditionals, including on #220 (d5 == 0). */
int oso_eco_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoEcoRun *r=oso_eco_run;
    OsoEco *g;
    OsoFade *s;
    int prev,at,fade,offset;
    if (!r) return 1;
    g=r->pin;
    s=&g->who;
    if (actor!=s->actor || !oso_eco_current(r)) goto fail;
    prev=r->at;
    for (at=0;at<37 && node!=r->copy+at;at++) {}
    if (at==37) goto fail;
    r->at=at;
    if (at==0 && prev==-1 && (r->phase!=4 || (oso_eco_finish(g) &&
        (r->rule==1 || oso_eco_receipt(g))))) return 1;
    if (r->phase==3) {
        if (at==6 && prev==0 && r->sampled && r->distance<g->profile->outer &&
            oso_fade_connected(s)) return 1;
        if (at==8 && prev==6) {
            s->before=s->last=s->hero->fTransparenceLevel;
            s->mask=s->hero->lDrawModeMask;
            s->draw_mask=s->draw->lDrawMask;
            s->displayed=1;
            return 1;
        }
        if (at==12 && prev==8 && r->display==1 && !(s->hero->lDrawModeMask&GLI_C_lIsNotGrided)) return 1;
        if (at==(g->profile->lever ? 19 : 16) && prev==12 && oso_fade_connected(s)) return 1;
    } else if (r->phase==4) {
        offset=r->rule==1 ? 4 : 0;
        if (!oso_eco_receipt(g) || !oso_eco_finish(g)) goto fail;
        if (at==4 && offset && prev==0) return 1;
        if (at==offset+5 && prev==offset && r->rule==g->route) return 1;
    } else if (r->rule==2) {
        if (g->distance!=oso_eco_float(g->vars,ECO_DISTANCE) || !(g->distance>g->profile->outer)) goto fail;
        if (at==5 && prev==0) return 1;
        if (at==9 && prev==5 && r->display==1 && s->hero->fTransparenceLevel==255) {
            s->last=255;
            return 1;
        }
        if (at==13 && prev==9 && r->display==2 && (s->hero->lDrawModeMask&GLI_C_lIsNotGrided) &&
            (s->draw->lDrawMask&GLI_C_lIsNotGrided)) return 1;
        if (at==15 && prev==13 && oso_fade_connected(s)) return 1;
    } else {
        fade=r->phase==5 ? 7 : 4;
        if (!r->sampled || r->distance!=oso_eco_float(g->vars,ECO_DISTANCE)) goto fail;
        if (at==fade && prev==0) return 1;
        if (at==fade+10 && prev==fade && r->display==1) {
            s->last=s->hero->fTransparenceLevel;
            if (s->last>=0 && s->last<=255) return 1;
        }
        if (!(r->distance<g->profile->inner) || s->last!=0) goto fail;
        if (r->phase==2 && at==19 && prev==14 && oso_fade_connected(s)) return 1;
        if (r->phase==5) {
            if (at==22 && prev==17) return 1;
            if (at==31 && prev==22 && oso_eco_switched(g) && oso_fade_connected(s)) {
                g->route=g->profile->alternate; /* expect the native d0=d1 write */
                return 1;
            }
            if (at==34 && prev==(oso_eco_switched(g) ? 31 : 22) && oso_fade_connected(s)) return 1;
        }
    }
fail:
    r->failed=1;
    return 0;
}

int oso_eco_allow(void *actor,void *next,int autosave,const char *literal)
{
    OsoEcoRun *r=oso_eco_run;
    OsoEco *g;
    int index=oso_eco_index(actor),ok,at;
    if (!r) {
        if (index<0) return 1;
        oso_eco_drop(oso_eco_pins+index,0);
        return 0;
    }
    g=r->pin;
    at=r->rule==1 ? 9 : 5;
    ok=index>=0 && g==oso_eco_pins+index && actor==g->who.actor && autosave==1 &&
        r->phase==4 && r->rule==g->route && r->at==at && next==r->copy+at+2 &&
        oso_eco_current(r) && oso_eco_owned(g) && oso_eco_receipt(g) && oso_eco_finish(g) &&
        literal==g->trees[g->route][at+1].uParam.szString;
    r->consumed=1;
    if (!ok) r->failed=1;
    oso_ai_observe(g->who.actor,g_ucNRule,"ECO_EXIT_SEAT",ok ? (int)g->who.seat : 0);
    return ok;
}

/* Native changes restart the rule loop immediately. Carry proof across
 * r1 -> r2 and I4 r1 -> selected rule only within this very traversal. */
int oso_eco_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                 AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int at_start)
{
    AI_tdstNodeInterpret copy[37],*source;
    AI_tdstComport *c;
    AI_tdstScriptAI *script;
    OsoEcoRun run={0};
    int i,index=oso_eco_index(actor);
    OsoEco *g;
    OsoFade *s;
    if (index<0) return 0;
    if (oso_eco_run) { oso_eco_run->failed=1; return -1; }
    g=oso_eco_pins+index;
    s=&g->who;
    if (!ai || !tree || !ai->p_p_stScriptAI || !(script=*ai->p_p_stScriptAI) ||
        script->ulNbComport!=5 || !(c=script->p_stComport) || g_p_stIntelligence!=ai ||
        g_ucIsInMacro || ucIsInSchedule || !g_ucNRule) goto reject;
    if (g->retired) {
        if (at_start && s->actor==actor && s->ai==ai && oso_eco_controller(g,0) &&
            oso_eco_mode(g) && g->frame+1==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            ((g_ucNRule==1 && tree==s->plane) || (g_ucNRule==2 && tree==g->trees[0])))
            return -1;
        goto reject;
    }
    if (ai->p_stCurrentComport==c) {
        oso_eco_drop(g,0);
        return 0; /* native 300 ms wait, frequency, d5 and I3 */
    }
    if (!at_start) goto reject;
    run.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (ai->p_stCurrentComport==c+2) {
        oso_eco_drop(g,0);
        g->profile=oso_eco_profiles+index;
        g->route=g->profile->first;
        g->phase=3;
        g->rule=1;
        s->actor=actor;
        s->ai=ai;
        s->main=g_stEngineStructure.g_hMainActor;
        s->world=gp_stDynamicWorld;
        s->submap=g_stEngineStructure.lSubMapNumber;
        if (oso_fade_paused() || !oso_eco_controller(g,1) || !oso_eco_mode(g) ||
            !oso_fade_choose(s) || !(s->connection=oso_direct_connection(s->seat))) goto reject;
        source=s->entry;
    } else {
        if (s->actor!=actor || s->ai!=ai) goto reject;
        if (!oso_eco_owned(g)) {
            if (g_ucNRule==1 && tree==s->plane && oso_eco_retire(g)) return -1;
            goto reject;
        }
        if ((g->phase==4 || g->rule!=1) && run.frame!=g->frame) goto reject;
        if (oso_fade_paused()) {
            if (g->phase!=4 && g->rule==1) return -1;
            goto reject;
        }
        source=g->phase==4 ? g->trees[g->rule] : g->rule==2 ? g->trees[0] : s->plane;
    }
    run.pin=g;
    run.phase=g->phase;
    run.rule=g->rule;
    run.at=-1;
    run.copy=copy;
    if (tree!=source || !oso_eco_current(&run)) goto reject;
    for (i=0;i<37;i++) {
        copy[i]=tree[i];
        copy[i].uwNodeToSkip=0;
        if (!copy[i].ucDepth) break;
        if (copy[i].eType==E_ti_PersoRef ||
            (copy[i].eType==E_ti_KeyWord && copy[i].uParam.lValue==eKeyWord_MainActor)) {
            copy[i].eType=E_ti_PersoRef;
            copy[i].uParam.p_stEngObjValue=s->recipient;
        }
    }
    oso_eco_run=&run;
    oso_eco_running=1;
    fn_p_stIntelligenceEvalTreeEngine(actor,copy,value);
    oso_eco_running=0;
    oso_eco_run=NULL;
    if (run.failed) goto reject;
    if (run.consumed) {
        oso_eco_drop(g,1);
        return 1;
    }
    if (run.phase==3) {
        if (run.at==0 && run.sampled && oso_eco_current(&run)) { oso_eco_drop(g,0); return 1; }
        if (run.at!=(g->profile->lever ? 19 : 16)) goto reject;
        g->phase=g->profile->lever ? 5 : 2;
        if (!oso_eco_owned(g)) goto reject;
        if (!oso_eco_private(g,1)) g->init=NULL;
        oso_ai_observe(actor,1,"ECO_OWNER_SEAT",(int)s->seat);
    } else if (run.phase==4) {
        if (run.rule>=g->route || run.at!=(run.rule==1 ? 4 : 0) || !oso_eco_current(&run) ||
            !oso_eco_receipt(g)) goto reject;
        ++g->rule;
    } else if (run.rule==2) {
        if (run.at==15 && ai->p_stPrevComport==c+run.phase-1 && ai->p_stCurrentComport==c+2) {
            oso_ai_observe(actor,2,"ECO_RETREAT_SEAT",(int)s->seat);
            *g=(OsoEco){0};
        } else if (!run.at && oso_eco_current(&run)) g->rule=1;
        else goto reject;
    } else {
        g->frame=run.frame;
        g->distance=run.distance;
        if (run.at==(run.phase==5 ? 17 : 14) && oso_eco_current(&run)) g->rule=2;
        else if (run.at==(run.phase==5 ? 34 : 19)) {
            g->phase=4;
            if (!oso_eco_owned(g) || !oso_eco_finish(g)) goto reject;
        } else goto reject;
    }
    return 1;
reject:
    oso_eco_drop(g,0);
    return -1;
}
#endif
