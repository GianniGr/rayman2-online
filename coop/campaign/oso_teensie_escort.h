/* GameEng.c after oso_staged_teleport.h. PC x86. Keep even the blocking
 * commands on the original trees: the action table caches NODE pointers. */
#ifndef OSO_TEENSIE_ESCORT_H
#define OSO_TEENSIE_ESCORT_H
#ifndef RAYMAN2_AI_WPGRAPHE_H
#include "AI/WPgraphe.h"
#endif

typedef struct { int uid,family,model; const char *name; } OsoTeensieId;
typedef struct {
    const char *level;
    OsoTeensieId trigger,npc,portal;
    int follow,finish,count,seed;
    unsigned long flags;
    int misc,low,high;
} OsoTeensieProfile;

/* Seed is a one-based node in d2, 0 means no initial waypoint. Seat's
 * trigger is a metal panel. Morb #47 shares the script but not the links. */
static const OsoTeensieProfile oso_teensie_profiles[]={
    {"Learn_60",{43,14,18,"OLP_Cage_Ptizetre"},{46,17,23,"OLP_Ptizetre"},
        {47,18,24,"OLP_Pastille"},15,6,2,0,0,10,20,30},
    {"Ski_60",{34,18,24,"DOT_Cageptizetre"},{35,19,25,"DOT_Ptizetre"},
        {33,17,23,"DOT_PastilleVersLaMapMonde"},25,10,2,1,2097153,10,40,60},
    {"Chase_22",{55,14,28,"FRG_CageLums_2"},{85,25,35,"FRG_Ptizetre_Fin"},
        {58,20,29,"FRG_PastilleVersLaMapMonde"},5,2,6,1,1,10,20,30},
    {"GLob_20",{55,26,33,"GRP_ARG_CageLums_I1"},{56,31,41,"GRP_ARG_Ptizetre_I2"},
        {35,24,31,"GRP_YAM_PastilleVersLaMapMonde_I2"},10,10,2,1,0,10,50,60},
    {"Whale_10",{19,14,18,"XAP_ARG_CageLums_I4"},{37,21,27,"XAP_ARG_Ptizetre_I1"},
        {38,22,28,"XAP_YAM_PastilleVersLaMapMonde_I1"},50,10,8,1,0,10,30,40},
    {"Cask_30",{98,16,31,"ZOR_CagePtizetre"},{99,32,47,"ZOR_PtizetreCask_30"},
        {69,30,43,"PorteMapMonde"},30,9,6,0,2097152,10,40,50},
    {"Nave_20",{96,22,30,"STH_ARG_CageLums_I1"},{161,28,37,"STH_ARG_Ptizetre_I1"},
        {153,27,35,"STH_YAM_PastilleVersLaMapMonde_I1"},10,5,2,0,2097152,10,40,50},
    {"Seat_11",{28,22,25,"VIM_STN_sparadrap_metal_plum_10"},{30,23,26,"VIM_ARG_Ptizetre_I1"},
        {41,26,33,"VIM_YAM_PastilleVersLaMapMonde"},12,4,31,0,0,74,20,30},
    {"Earth_30",{77,22,29,"ZOR_CagePtizetre"},{78,27,40,"ZOR_Ptizetre_Earth30"},
        {41,20,26,"SpiraleMapMonde"},20,10,2,1,2097152,10,40,50},
    {"Morb_20",{37,25,27,"XAP_ARG_CageLums_I1"},{36,24,26,"XAP_ARG_Ptizetre_I2"},
        {30,21,23,"DS1_YAM_PastilleVersLaMapMonde_I1"},40,10,2,2,0,10,30,40}
};

/* Length including EndTree and FNV over depth, type, normalized operand.
 * The offline verifier checks all 24 rules and the complete operand list. */
static const unsigned char oso_teensie_first[]={0,4,5,9,12,14,15,16,18,19,20,21,23,24};
static const struct { unsigned length; uint32_t hash; } oso_teensie_rules[]={
    {18,0x0c5cb8e9u},{13,0x90b04423u},{19,0x65124193u},{3,0x6a8ddc53u},
    {77,0xaefccaedu},{59,0x4e7215c5u},{40,0x96f24dd7u},{31,0x5fdf0958u},
    {22,0x0c480b0fu},{13,0x6ee3ec45u},{8,0xf3d74470u},{18,0x6ef34f29u},
    {14,0xe1193175u},{39,0xd19fa337u},{13,0x96ed9c3bu},{46,0x187218b5u},
    {33,0xc7f4eb39u},{14,0xcb7b5a28u},{62,0x3debac81u},{17,0x9802ad01u},
    {36,0x92afcd03u},{78,0x6b0a8dbdu},{3,0xb0904920u},{37,0xc1c84a27u}
};

typedef struct {
    const OsoTeensieProfile *p;
    OsoStaged cast; /* reuse staged hero validation, not its teleport state */
    HIE_tdstSuperObject *trigger,*door;
    WP_tdHandleOfGraph graph;
    AI_tdstNodeInterpret *roots[24];
    tdxHandleToState dance,idle;
    AI_tdstMind *brain;
    void *anim,*coll,*dynam;
    DNM_tdstDynamics *dyn;
    char *body;
    char d16,d57,d99;
    long submap;
    int phase,disabled,started,locked,released,activated,repeating;
} OsoTeensie;
static OsoTeensie oso_teensie;
static struct {
    AI_tdstNodeInterpret *root;
    int rule,lock,release,failed;
} oso_teensie_run;
void *oso_teensie_running;

static const OsoTeensieProfile *oso_teensie_profile(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    unsigned i;
    const char *opt,*dir;
    if (!st || oso_seat()) return NULL;
    for (i=0;i<sizeof oso_teensie_profiles/sizeof *oso_teensie_profiles;i++) {
        const OsoTeensieProfile *p=oso_teensie_profiles+i;
        if (st->otObjectPersonalType!=p->npc.uid-1 ||
            !oso_director_map_equal(g_stEngineStructure.szLevelName,p->level)) continue;
        opt=getenv("OSO_CAMPAIGN");
        dir=getenv("OSO_DIR");
        return opt && !strcmp(opt,"1") && dir && *dir ? p : NULL;
    }
    return NULL;
}

static HIE_tdstSuperObject *oso_teensie_find(const OsoTeensieId *id)
{
    return oso_ly_find(id->uid,id->family,id->model,id->name);
}

static int oso_teensie_phase(AI_tdstComport *table,void *current)
{
    int i;
    for (i=0;i<13;i++) if (current==table+i) return i+1;
    return 0;
}

static int oso_teensie_shape(OsoTeensie *s,int phase,int rule)
{
    AI_tdstComport *b=s->cast.table+phase-1;
    AI_tdstNodeInterpret *root;
    unsigned i,index=oso_teensie_first[phase-1]+rule-1;
    uint32_t h=2166136261u;
    if (b->p_stSchedule || !b->p_stRules ||
        b->ucNbRules!=oso_teensie_first[phase]-oso_teensie_first[phase-1] ||
        rule<1 || rule>b->ucNbRules || !(root=b->p_stRules[rule-1].p_stNodeInterpret) ||
        (s->roots[index] && root!=s->roots[index])) return 0;
    for (i=0;i<oso_teensie_rules[index].length;i++) {
        AI_tdstNodeInterpret *n=root+i;
        uint32_t v=(uint32_t)n->uParam.ulValue;
        if (!n->ucDepth && i+1!=oso_teensie_rules[index].length) return 0;
        switch (n->eType) {
        case 23:
            if (n->uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(s->cast.primary)) v=1;
            else if (oso_std_camera_operand(n)) v=2;
            else return 0;
            break;
        case 28:
            v=oso_teensie_phase(s->cast.table,n->uParam.pComport);
            if (!v) return 0;
            break;
        case 24:
            if (!n->uParam.tdxstHandleToState) return 0;
            v=1;
            if ((phase==9 && i==43) || (phase==13 && i==13)) {
                tdxHandleToState *saved=phase==9 ? &s->dance : &s->idle;
                tdstAnim3d *clip=fn_p_stGetAnimInState(n->uParam.tdxstHandleToState);
                if (!clip || clip->uwNumOfA3dGENERAL!=(phase==9 ? 164 : 0) ||
                    clip->uwNumberOfFrames!=(phase==9 ? 115 : 15) ||
                    (*saved && *saved!=n->uParam.tdxstHandleToState)) return 0;
                *saved=n->uParam.tdxstHandleToState;
                v=phase==9 ? 2 : 3;
            }
            break;
        case 30: case 31: case 32:
            if (!v) return 0;
            v=1;
            break;
        }
        h=(h^n->ucDepth)*16777619u;
        h=(h^n->eType)*16777619u;
        h=(h^v)*16777619u;
    }
    s->roots[index]=root;
    return h==oso_teensie_rules[index].hash;
}

/* PC DSG offsets. The isolated fixture also accommodates wide pointers. */
static int oso_teensie_fields(OsoTeensie *s)
{
    static const unsigned offsets[]={0,4,8,12,16,20,44,24,28,40};
    static const unsigned types[]={9,9,17,7,7,8,2,16,11,7};
    AI_tdstDsgMem *mem=s->cast.mind->p_stDsgMem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *v;
    const char *cold,*now;
    WP_tdhGraphNode node;
    WP_tdhWayPoint initial,point;
    WP_tdHandleOfGraph graph;
    HIE_tdstSuperObject *d0,*d1;
    float radii[2];
    int i,match=0;
    if (!mem || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        vars->ulSize!=45 || vars->ucNbDsgVar!=10 || !(v=vars->p_stDsgVarInfo) ||
        !(cold=mem->p_cDsgMemBufferInit) || !(now=mem->p_cDsgMemBuffer)) return 0;
    for (i=0;i<10;i++) if (v[i].eSaveType || (unsigned)v[i].eDsgVarTypeId!=types[i] ||
        v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    memcpy(&d0,now,sizeof d0);
    memcpy(&d1,now+sizeof d0,sizeof d1);
    memcpy(&graph,now+2*sizeof d0,sizeof graph);
    memcpy(radii,now+3*sizeof d0,sizeof radii);
    memcpy(&initial,cold+3*sizeof d0+8,sizeof initial);
    memcpy(&point,now+3*sizeof d0+8,sizeof point);
    if (memcmp(cold,&s->trigger,sizeof d0) || (d0!=s->trigger && (d0 || s->phase==2)) ||
        d1!=s->door || memcmp(now+sizeof d0,cold+sizeof d0,2*sizeof d0+8) ||
        radii[0]!=s->p->follow || radii[1]!=s->p->finish || !graph ||
        (s->graph && s->graph!=graph) || (s->phase==1 && initial!=point) ||
        (!s->p->seed && initial) || (!point && (s->phase==4 || s->phase==5 ||
            s->phase==6 || s->phase==7 || s->phase==8))) return 0;
    node=LST2_M_DynamicGetFirstElement(&graph->m_hListOfNode);
    for (i=1;i<=s->p->count;i++) {
        if (!node || !node->m_hWayPoint ||
            (i==s->p->seed && initial!=node->m_hWayPoint)) return 0;
        if (point==node->m_hWayPoint) match++;
        node=LST2_M_DynamicGetNextElement(node);
    }
    s->graph=graph;
    return !node && match==!!point;
}

static int oso_teensie_scope(OsoTeensie *s)
{
    const char *expected=getenv("OSO_EXPECT_MAP");
    OsoStaged *c=&s->cast;
    MS_tdxHandleToStandardGame st,ray;
    return s->p && c->world && gp_stDynamicWorld==c->world && oso_director_host() &&
        s->submap==g_stEngineStructure.lSubMapNumber &&
        expected && oso_director_map_equal(expected,s->p->level) &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,s->p->level) &&
        oso_visit_started && oso_stage!=OSO_ENCOUNTER_DEFEATED && !oso_life_wiped() &&
        !oso_reconnecting() && !g_stEngineStructure.xDemoMode && oso_world_required() &&
        !g_stEngineStructure.g_hNextMainActor && c->primary &&
        c->primary==g_stEngineStructure.g_hMainActor && (ray=oso_std(c->primary)) &&
        !ray->otObjectPersonalType && !ray->otObjectFamilyType && !ray->otObjectModelType &&
        ray->h_SuperObject==c->primary && !(ray->ucMiscFlags&GAM_C_Always) &&
        oso_staged_mind(HIE_fn_hGetSuperObjectObject(c->primary))==c->base &&
        c->controller==oso_teensie_find(&s->p->npc) && (st=oso_std(c->controller)) &&
        c->controller->hFatherDyn==c->world && c->controller->hGlobalMatrix &&
        (st->ucMiscFlags&(GAM_C_DesactivateAtAll|GAM_C_Active|GAM_C_AlwaysActive))==
            (GAM_C_Active|(s->p->misc&GAM_C_AlwaysActive)) &&
        !(st->ulCustomBits&GAM_C_CustBitNoAI) &&
        !((st->ulCustomBits^s->p->flags)&GAM_C_CustBitUsesTransparencyZone) &&
        st->ucTransparencyZoneMin==s->p->low && st->ucTransparencyZoneMax==s->p->high &&
        oso_staged_mind(HIE_fn_hGetSuperObjectObject(c->controller))==c->mind &&
        oso_staged_table(c->mind->p_stIntelligence,13)==c->table &&
        s->door && s->door==oso_teensie_find(&s->p->portal) &&
        s->trigger && s->trigger==oso_teensie_find(&s->p->trigger) && oso_teensie_fields(s);
}

static int oso_teensie_begin(OsoTeensie *s,const OsoTeensieProfile *p,
    HIE_tdstSuperObject *so,AI_tdstMind *m,AI_tdstComport *table)
{
    OsoStaged *c=&s->cast;
    int i,j;
    s->p=p;
    s->phase=1;
    s->submap=g_stEngineStructure.lSubMapNumber;
    c->controller=so;
    c->mind=m;
    c->table=table;
    c->world=gp_stDynamicWorld;
    c->primary=g_stEngineStructure.g_hMainActor;
    s->trigger=oso_teensie_find(&p->trigger);
    s->door=oso_teensie_find(&p->portal);
    if (!c->primary || m->p_stReflex ||
        !(c->base=oso_staged_mind(HIE_fn_hGetSuperObjectObject(c->primary))) ||
        !(c->actions=oso_staged_table(c->base->p_stIntelligence,46)) ||
        !(c->reflex=oso_staged_table(c->base->p_stReflex,16)) || !oso_teensie_scope(s)) return 0;
    for (i=1;i<=13;i++)
        for (j=1;j<=oso_teensie_first[i]-oso_teensie_first[i-1];j++)
            if (!oso_teensie_shape(s,i,j)) return 0;
    return 1;
}

static char *oso_teensie_body(OsoStaged *c)
{
    static const unsigned index[]={9,16,57,99},offset[]={519,515,505,491};
    AI_tdstMind *m;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    unsigned i;
    if (!c->hero || c->seat<1 || c->seat>4 || !c->owner || !c->lease ||
        c->world!=gp_stDynamicWorld || c->hero!=oso_player_actor(c->seat) ||
        c->owner!=oso_owner_id(c->seat-1) || c->lease!=oso_actor_generation(c->seat) ||
        (oso_fresh_clones()&(1u<<(c->seat-1))) || !oso_std(c->hero) ||
        oso_std(c->hero)->h_SuperObject!=c->hero ||
        HIE_fn_hGetSuperObjectObject(c->hero)!=c->object || !c->object ||
        !c->object->h_3dData || !c->object->h_CollSet || !c->object->h_Dynam ||
        !fn_p_stDynamGetDynamics(c->object->h_Dynam) ||
        !(m=oso_staged_mind(c->object)) || !(mem=m->p_stDsgMem) ||
        !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=115 ||
        vars->ulSize!=523 || !vars->p_stDsgVarInfo) return NULL;
    for (i=0;i<4;i++) {
        AI_tdstDsgVarInfo *v=vars->p_stDsgVarInfo+index[i];
        if (v->ulOffsetInDsgMem!=offset[i] || (unsigned)v->eDsgVarTypeId!=(i ? 0u : 2u)) return NULL;
        if ((int)i+1!=c->seat) {
            HIE_tdstSuperObject *peer=i ? oso_player_actor(i+1) : c->primary;
            tdstEngineObject *o=peer ? HIE_fn_hGetSuperObjectObject(peer) : NULL;
            AI_tdstMind *other=oso_staged_mind(o);
            if (o && (o==c->object || o->h_3dData==c->object->h_3dData ||
                (o->h_Dynam && fn_p_stDynamGetDynamics(o->h_Dynam)==
                    fn_p_stDynamGetDynamics(c->object->h_Dynam)) || o->h_CollSet==c->object->h_CollSet ||
                (other && other->p_stDsgMem &&
                 other->p_stDsgMem->p_cDsgMemBuffer==mem->p_cDsgMemBuffer))) return NULL;
        }
    }
    return mem->p_cDsgMemBuffer;
}

static int oso_teensie_same(OsoTeensie *s)
{
    tdstEngineObject *o=s->cast.object;
    return s->body && s->body==oso_teensie_body(&s->cast) &&
        oso_staged_mind(o)==s->brain && o->h_3dData==s->anim &&
        o->h_CollSet==s->coll && o->h_Dynam==s->dynam &&
        fn_p_stDynamGetDynamics(o->h_Dynam)==s->dyn;
}

static int oso_teensie_live(OsoTeensie *s)
{
    return oso_teensie_same(s) && oso_staged_live(&s->cast);
}

static float oso_teensie_distance(OsoStaged *c)
{
    MTH3D_tdstVector delta;
    MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(c->hero->hGlobalMatrix),
        POS_fn_vGetTranslationVectorReadOnly(c->controller->hGlobalMatrix));
    return MTH3D_M_xSqrVector(&delta);
}

static int oso_teensie_choose(OsoTeensie *s)
{
    OsoStaged c=s->cast,best={0};
    float limit=MTH_C_InfinitPlus;
    int seat;
    for (seat=1;seat<=4;seat++) {
        float distance;
        c.seat=seat;
        c.hero=oso_player_actor(seat);
        c.owner=oso_owner_id(seat-1);
        c.lease=oso_actor_generation(seat);
        if (!c.hero) continue;
        c.object=HIE_fn_hGetSuperObjectObject(c.hero);
        if (!oso_staged_live(&c) || !oso_teensie_body(&c) ||
            (oso_std(c.hero)->ulCustomBits&GAM_C_CustBitNoAI)) continue;
        distance=oso_teensie_distance(&c);
        if (distance>=0 && distance<limit) { limit=distance; best=c; }
    }
    if (!best.seat || !(best.connection=oso_staged_connection(best.seat))) return 0;
    s->cast=best;
    s->body=oso_teensie_body(&best);
    s->brain=oso_staged_mind(best.object);
    s->anim=best.object->h_3dData;
    s->coll=best.object->h_CollSet;
    s->dynam=best.object->h_Dynam;
    s->dyn=fn_p_stDynamGetDynamics(best.object->h_Dynam);
    oso_ai_observe(best.controller,g_ucNRule,"TEENSIE_OWNER",best.seat);
    return 1;
}

static int oso_teensie_held(OsoTeensie *s)
{
    return (oso_std(s->cast.hero)->ulCustomBits&GAM_C_CustBitNoAI) &&
        !s->body[515] && !s->body[491] && s->body[505]==1;
}

/* Abort only our own lock, before presence can remove the slot. Death is
 * not a reason to run an idle animation over a terminal hero. A recycled
 * address, different owner/lease or fresh clone is never a cleanup target. */
static void oso_teensie_loss(OsoTeensie *s)
{
    OsoStaged *c=&s->cast;
    if (s->locked && oso_teensie_same(s)) {
        MS_tdxHandleToStandardGame st=oso_std(c->hero);
        if (!s->body[515]) s->body[515]=s->d16;
        if (!s->body[491]) s->body[491]=s->d99;
        if (s->body[505]==1) s->body[505]=s->d57;
        fn_vStandardGameSetCustomBits(st,st->ulCustomBits&~GAM_C_CustBitNoAI);
        if (st->ucHitPoints && !oso_hero_terminal(c->hero) &&
            fn_h3dDataGetCurrentState(M_GetMSHandle(c->hero,3dData))==s->dance &&
            PLA_fn_bSetNewState(c->hero,s->idle,1,0,1)) {
            void *card=fn_hGetStateMechanicsIdCard(s->idle);
            if (card!=DNM_M_pDynamicsGetCurrentIdCard(s->dyn)) DNM_fn_vChangeIdCard(s->dyn,card);
        }
    }
    s->locked=s->released=0;
    s->body=NULL;
    c->seat=0;
    c->hero=NULL;
    c->object=NULL;
    c->lease=c->owner=c->connection=0;
}

void oso_teensie_reset(void)
{
    oso_teensie_loss(&oso_teensie);
    memset(&oso_teensie,0,sizeof oso_teensie);
    oso_teensie_run.failed=1;
}

void oso_teensie_presence(unsigned ready,const unsigned long owners[4])
{
    OsoStaged *c=&oso_teensie.cast;
    if (c->seat && (!(ready&(1u<<(c->seat-1))) || owners[c->seat-1]!=c->owner))
        oso_teensie_loss(&oso_teensie);
}

int oso_teensie_template_busy(void)
{
    return oso_teensie.locked && oso_teensie.cast.seat==1;
}

static void oso_teensie_tick(void)
{
    OsoTeensie *s=&oso_teensie;
    OsoStaged *c=&s->cast;
    if (!c->seat) return;
    if (c->world!=gp_stDynamicWorld || s->submap!=g_stEngineStructure.lSubMapNumber ||
        !oso_teensie_live(s) || oso_reconnecting() ||
        oso_life_wiped() || c->primary!=g_stEngineStructure.g_hMainActor ||
        g_stEngineStructure.g_hNextMainActor ||
        c->connection!=oso_staged_connection(c->seat) ||
        (!s->activated && (!oso_teensie_scope(s) ||
            c->mind->p_stIntelligence->p_stCurrentComport!=c->table+s->phase-1 ||
            (s->locked && (!oso_teensie_held(s) || oso_scene_active() || oso_control_sequence())))))
        oso_teensie_loss(s);
}

/* A dead NPC need not remain on the active list after native activation. */
int oso_teensie_handoff(void *portal,unsigned long *owner,uint64_t *lease,unsigned long *connection)
{
    OsoTeensie *s=&oso_teensie;
    OsoStaged *c=&s->cast;
    if (owner) *owner=0;
    if (lease) *lease=0;
    if (connection) *connection=0;
    if (!portal || portal!=s->door || !s->p || c->world!=gp_stDynamicWorld ||
        s->submap!=g_stEngineStructure.lSubMapNumber ||
        !oso_director_host() || !oso_director_map_equal(g_stEngineStructure.szLevelName,s->p->level) ||
        portal!=oso_teensie_find(&s->p->portal)) return 0;
    if (!s->activated) return -1;
    if (s->activated!=12 || !c->seat) return 0;
    if (!oso_teensie_live(s) || oso_reconnecting() || !c->connection ||
        c->connection!=oso_staged_connection(c->seat)) {
        /* Don't let an old preference revive after a transient seat loss. */
        oso_teensie_loss(s);
        return 0;
    }
    if (owner) *owner=c->owner;
    if (lease) *lease=c->lease;
    if (connection) *connection=c->connection;
    return c->seat;
}

static int oso_teensie_context(void *actor)
{
    return actor && actor==oso_teensie_running && !oso_teensie_run.failed &&
        g_p_stIntelligence==oso_teensie.cast.mind->p_stIntelligence &&
        g_ucNRule==oso_teensie_run.rule && !g_ucIsInMacro && !ucIsInSchedule;
}

/* Shared model, original tree: check exact indexed operands. Camera #2 in
 * I13 stays literal. No MainActor swap, table mutation or general Dot hook. */
void *oso_teensie_ref(void *actor,AI_tdstNodeInterpret *node)
{
    OsoTeensie *s=&oso_teensie;
    AI_tdstNodeInterpret *r=oso_teensie_run.root;
    int rule=oso_teensie_run.rule,match=0;
    if (!oso_teensie_context(actor)) return NULL;
    switch (s->phase) {
    case 2: match=node==r+40; break;
    case 3: match=rule==1 && (node==r+11 || node==r+40); break;
    case 4: match=rule==3 && node==r+3; break;
    case 5: match=node==r+(rule==1 ? 4 : 3); break;
    case 7: match=node==r+21; break;
    case 9:
        match=node==r+15 || node==r+20 || node==r+26 || node==r+31 ||
              node==r+37 || node==r+41 || node==r+46 || node==r+51;
        break;
    case 13:
        match=node==r+11 || node==r+16 || node==r+20 || node==r+26 || node==r+31;
        break;
    }
    return match ? s->cast.object : NULL;
}

/* As for a cage's own visibility test, only admit the bound nearby
 * guest's interest. I9 still tests the real grounded/d9/NoAI predicates. */
int oso_teensie_visible(void *actor,void *target,unsigned long mask,void *next)
{
    OsoTeensie *s=&oso_teensie;
    return actor==target && mask==GAM_C_CustBitOutOfVisibility &&
        oso_teensie_context(actor) && s->phase==9 && next==oso_teensie_run.root+11 &&
        s->cast.seat>1 && oso_teensie_live(s) &&
        oso_teensie_distance(&s->cast)<s->p->finish*s->p->finish;
}

/* Only actual successful calls inside the engine's world guard count. */
void oso_teensie_portal(void *actor,void *object,void *next,int active)
{
    OsoTeensie *s=&oso_teensie;
    AI_tdstNodeInterpret *r=oso_teensie_run.root;
    MS_tdxHandleToStandardGame st;
    if (!oso_teensie_context(actor) || object!=HIE_fn_hGetSuperObjectObject(s->door) ||
        !(st=oso_std(s->door)) || !!(st->ucMiscFlags&GAM_C_Active)!=active) return;
    if (!active && s->phase==1 && g_ucNRule==1 && next==r+17) s->disabled=1;
    if (!s->disabled || !active) return;
    if (s->phase==1 && g_ucNRule==3 && next==r+16) s->activated=1;
    if (s->phase==12 && g_ucNRule==1 && next==r+19 && s->released &&
        !s->locked && oso_teensie_live(s) && s->cast.connection &&
        s->cast.connection==oso_staged_connection(s->cast.seat)) {
        s->activated=12;
        oso_ai_observe(actor,1,"TEENSIE_D1",s->cast.seat);
    }
}

int oso_teensie_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoTeensie *s=&oso_teensie;
    OsoStaged *c=&s->cast;
    AI_tdstNodeInterpret *r=oso_teensie_run.root;
    if (actor!=oso_teensie_running) return 1;
    if (!oso_teensie_context(actor) || (c->seat && !oso_teensie_live(s))) goto reject;
    /* A world-guard veto must not fall through to Kill(Me) or Wait. */
    if (s->phase==1 && g_ucNRule==3) {
        if (node==r+14) s->repeating=1;
        if (node==r+16 && s->repeating && !s->activated) goto reject;
    }
    if (s->phase==2 && node==r+6) {
        /* Dispatch of the Then, not an awake cage, proves d0.bit28. */
        if (!c->seat && !oso_teensie_choose(s)) goto reject;
        s->started=1;
    }
    /* A reserved seat can change sockets while the native If is running.
     * Recheck before either write sequence, while loss can still undo I9. */
    if (((s->phase==9 && node==r+30) || (s->phase==13 && node==r+8)) &&
        (!c->connection || c->connection!=oso_staged_connection(c->seat))) goto reject;
    if (s->phase==9 && node==r+30) {
        if (!oso_teensie_live(s) || s->locked || s->body[519]==4 ||
            (oso_std(c->hero)->ulCustomBits&GAM_C_CustBitNoAI)) goto reject;
        s->d16=s->body[515];
        s->d57=s->body[505];
        s->d99=s->body[491];
        s->locked=oso_teensie_run.lock=1;
    }
    if (s->phase==13 && node==r+8) {
        if (!s->locked || !oso_teensie_held(s)) goto reject;
        oso_teensie_run.release=1;
    }
    if (s->phase==12 && g_ucNRule==1) {
        if (node==r+17 && (!s->released || s->locked ||
            !oso_teensie_live(s) || !oso_teensie_fields(s) ||
            !c->connection || c->connection!=oso_staged_connection(c->seat))) goto reject;
        if (node==r+19 && !s->activated) {
            oso_teensie_run.failed=1;
            return 0;
        }
    }
    return 1;
reject:
    oso_teensie_run.failed=1;
    return 0;
}

/* Never substitute a different body in I13, or grant I12 on interruption.
 * Re-run the native end-of-path range and dance predicates after a loss. */
static int oso_teensie_retry(OsoTeensie *s)
{
    AI_tdstIntelligence *ai=s->cast.mind->p_stIntelligence;
    if (!s->started || !ai->p_stActionTable ||
        !fn_ucChangeComportIntell(ai,s->cast.table+2)) return -1;
    s->phase=3;
    return -1;
}

int oso_teensie_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int at_start)
{
    const OsoTeensieProfile *p=oso_teensie_profile(so);
    OsoTeensie *s=&oso_teensie;
    OsoStaged *c=&s->cast;
    AI_tdstMind *m;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *root;
    int phase,next,rule=g_ucNRule;
    if (!p) return 0;
    if (oso_teensie_running || !tree || !ai || !rule || g_ucIsInMacro || ucIsInSchedule ||
        g_p_stIntelligence!=ai || ai->p_stCurrentSchedule ||
        !(m=oso_staged_mind(HIE_fn_hGetSuperObjectObject(so))) || ai!=m->p_stIntelligence ||
        !(table=oso_staged_table(ai,13)) ||
        !(phase=oso_teensie_phase(table,ai->p_stCurrentComport))) return -1;
    if (phase==10 || phase==11) return 0; /* NPC departure */
    if (oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_world_preview.active || oso_reconnecting()) return -1;
    if (phase==1 && rule==1 && at_start) {
        oso_teensie_reset();
        if (!oso_teensie_begin(s,p,so,m,table)) {
            oso_teensie_reset();
            return -1;
        }
    }
    if (s->p!=p || c->controller!=so || c->mind!=m || c->table!=table || phase!=s->phase ||
        !oso_teensie_scope(s) || !oso_teensie_shape(s,phase,rule)) goto reject;
    root=s->roots[oso_teensie_first[phase-1]+rule-1];
    if (at_start ? tree!=root : !(phase==1 && rule==2 && tree==root) &&
        !(phase==2 && s->started && (tree==root+46 || tree==root+48)) &&
        !(phase==7 && (tree==root+12 || tree==root+24 || tree==root+26)) &&
        !(phase==8 && rule==1 && tree==root+3) &&
        !(phase==12 && rule==1 && s->activated==12 && tree==root+33)) goto reject;
    if (s->activated) return phase==12 ? 0 : -1;
    if (s->repeating && phase==1 && rule==4) return -1;
    if (!s->disabled && !(phase==1 && rule==1)) return -1;
    if (phase!=1 && (oso_scene_active() || oso_control_sequence())) return -1;
    if (c->seat && (!oso_teensie_live(s) || !c->connection ||
        c->connection!=oso_staged_connection(c->seat) ||
        (s->locked && !oso_teensie_held(s)))) oso_teensie_loss(s);
    if (!c->seat && (phase==9 || phase==13 || phase==12)) return oso_teensie_retry(s);
    if (phase!=1 && phase!=2 && !s->started) return -1;
    if (s->started && !c->seat && !oso_teensie_choose(s)) return -1;
    if ((phase==13 && !s->locked) || (phase==12 && (!s->released || rule!=1))) return -1;
    memset(&oso_teensie_run,0,sizeof oso_teensie_run);
    oso_teensie_run.root=root;
    oso_teensie_run.rule=rule;
    oso_teensie_running=so;
    fn_p_stIntelligenceEvalTreeEngine(so,tree,value);
    oso_teensie_running=NULL;
    if (oso_teensie_run.failed) {
        if (phase==12 && s->released && oso_teensie_live(s)) return -1;
        goto reject;
    }
    if (s->activated) return 1;
    next=oso_teensie_phase(table,ai->p_stCurrentComport);
    if (!next || (next!=phase && ai->p_stPrevComport!=table+phase-1)) goto reject;
    s->phase=next;
    if (oso_teensie_run.lock || (phase==9 && next==13)) {
        if (!oso_teensie_run.lock || next!=13 || !oso_teensie_live(s) ||
            !oso_teensie_held(s) ||
            fn_h3dDataGetFirstStateOfAction(M_GetMSHandle(c->hero,3dData))!=s->dance) goto reject;
        oso_ai_observe(so,1,"TEENSIE_LOCK",c->seat);
    }
    if (oso_teensie_run.release || (phase==13 && next==12)) {
        if (!oso_teensie_run.release || next!=12 || !oso_teensie_live(s) ||
            fn_h3dDataGetFirstStateOfAction(M_GetMSHandle(c->hero,3dData))!=s->idle ||
            (oso_std(c->hero)->ulCustomBits&GAM_C_CustBitNoAI) ||
            s->body[515]!=1 || s->body[491]!=1 || s->body[505]) goto reject;
        s->locked=0;
        s->released=1;
        oso_ai_observe(so,1,"TEENSIE_RELEASE",c->seat);
    }
    return 1;
reject:
    oso_teensie_loss(s);
    return -1;
}
#endif
