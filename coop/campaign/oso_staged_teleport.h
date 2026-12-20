/* GameEng.c, after oso_director.h. PC x86 Gen_STH, staged branch only.
 * python -B -m campaign.staged_profiles checks these records against retail.
 * Never install the copy into the behavior table: other actors share it. */
#ifndef OSO_STAGED_TELEPORT_H
#define OSO_STAGED_TELEPORT_H
#ifndef OSO_DRIVER_BINDING_H
#include "oso_driver_binding.h"
#endif

typedef struct {
    const char *level,*name,*destination;
    int uid,family,model,child,radius,previous,selector,rule;
} OsoStagedProfile;

static const OsoStagedProfile oso_staged_profiles[]={
    {"Water_10","STH_teleport_I1","water_20",38,24,33,16,5,160,165,22},
    {"Whale_00","DS1_STH_teleport_I1","whale_05",92,32,51,19,2,45,47,7},
    {"Whale_05","XAP_STH_teleport_I1","whale_10",21,14,20,15,35,45,50,8},
    {"Chase_10","FRG_STH_teleport_I1","chase_22",62,26,35,19,5,15,18,4},
    {"Bast_20","OLP_Teleport_Vers_Bast_22","bast_22",107,37,55,16,21,150,152,21},
    {"Earth_10","ZOR_TeleportEarth20","earth_20",30,19,23,11,4,95,100,15},
    {"Earth_20","TeleportEarth30","earth_30",64,21,32,11,5,100,103,16},
    {"Ile_10","VIM_STH_teleport_rayzo","mine_10",59,28,38,12,10,225,125,18},
    {"Nave_10","STH_teleport_I3","nave_15",142,26,32,15,4,80,180,23},
    {"Nave_15","DS1_STH_teleport_I1","nave_20",71,24,31,16,5,180,85,13},
    {"Cask_10","Teleport_FinDeMap","cask_30",47,22,31,13,5,70,75,12},
    {"Learn_30","JCP_STH_teleport_I1","learn_31",73,27,38,11,10,10,11,2},
    {"Learn_31","JCP_STH_teleport_I2","bast_20",56,26,36,14,6,11,150,20},
    {"Bast_22","OLP_FinDeMap","learn_60",34,23,27,15,50,152,220,28},
    {"Rodeo_10","OLP_Gendoor_FinDeMap","rodeo_40$01",18,12,17,10,15,55,60,9},
    {"Rodeo_40","OLP_Teleport_Sous_Map","rodeo_40$02",101,13,18,11,25,60,62,10},
    {"Rodeo_40","OLP_Gendoor_Fin","rodeo_60",19,13,18,11,16,62,65,11},
    {"GLob_10","DS1_STH_teleport_I1","glob_20",82,35,51,17,20,0,205,26},
};

/* Depth, node type, literal or relocated operand. Check through EndTree
 * in order, before copying. The I3 alternate (DSG6 != 0) is unreachable
 * on these profiles; it is deliberately not delegated. */
typedef struct { unsigned char depth,type; short arg; } OsoStagedNode;
enum {
    ST_HERO=-1,ST_CAMERA=-2,ST_WORLD=-3,ST_CHILD=-4,ST_MODEL=-5,
    ST_I2=-6,ST_I4=-7,ST_I5=-8,ST_I6=-9,ST_H2=-10,ST_H11=-11,
    ST_R2=-12,ST_ACTION=-13,ST_LEARN=-14,ST_SELECTOR=-15,ST_MAP=-16,ST_I3=-17
};
static const OsoStagedNode oso_staged_init[]={
    {1,4,88},{2,12,1},{1,4,69},{2,28,ST_I3},{0,8,0}
};
static const OsoStagedNode oso_staged_entry[]={
    {1,0,2},{2,1,6},{3,3,3},{4,0,12},{3,11,2},{1,0,8},
    {2,4,174},{3,12,28},{3,12,1},
    {2,2,11},{3,2,12},{4,23,ST_HERO},{4,11,16},{3,12,0},
    {2,2,11},{3,2,12},{4,23,ST_CAMERA},{4,11,0},{3,12,1},
    {2,0,0},{3,11,0},{2,0,8},
    {3,2,11},{4,2,12},{5,23,ST_WORLD},{5,11,58},{4,12,1},
    {2,0,0},{3,1,4},{4,11,6},{4,12,0},{2,0,8},
    {3,4,88},{4,12,1},{3,4,69},{4,28,ST_I5},{2,0,9},
    {3,2,11},{4,2,12},{5,23,ST_WORLD},{5,11,58},{4,12,1},
    {3,2,24},{4,23,ST_HERO},{4,4,72},{5,24,ST_ACTION},
    {3,4,67},{4,23,ST_HERO},{4,28,ST_H2},{3,4,68},{4,23,ST_HERO},{4,28,ST_R2},
    {3,4,69},{4,28,ST_I6},{0,8,0}
};
static const OsoStagedNode oso_staged_wait[]={
    {1,2,11},{2,2,12},{3,23,ST_CAMERA},{3,11,0},{2,12,1},
    {1,0,1},{2,11,0},{1,0,8},{2,4,69},{3,28,ST_I2},{1,0,9},
    {2,0,3},{3,1,1},{4,2,24},{5,0,12},{5,1,27},
    {4,1,4},{5,2,12},{6,23,ST_HERO},{6,11,9},{5,12,25},{2,0,8},
    {3,2,11},{4,11,12},{4,3,66},{5,23,ST_CHILD},{5,2,12},{6,0,12},{6,9,0},
    {3,0,0},{4,1,57},{5,11,12},{3,0,8},
    {4,2,11},{5,2,12},{6,23,ST_HERO},{6,11,16},{5,12,0},
    {4,2,11},{5,2,12},{6,23,ST_HERO},{6,11,9},{5,12,0},
    {4,2,11},{5,2,12},{6,23,ST_WORLD},{6,11,58},{5,12,1},
    {4,2,24},{5,11,12},{5,4,433},{6,2,24},{7,0,12},{7,3,163},
    {4,2,11},{5,2,12},{6,2,25},{7,35,ST_MODEL},{7,11,12},{6,11,0},{5,11,1},
    {4,2,11},{5,2,12},{6,2,25},{7,35,ST_MODEL},{7,11,12},{6,11,1},{5,12,0},
    {4,4,67},{5,23,ST_HERO},{5,28,ST_H11},{4,4,68},{5,23,ST_HERO},{5,28,ST_R2},
    {4,4,88},{5,12,1},{4,4,69},{5,28,ST_I4},{0,8,0}
};
static const OsoStagedNode oso_staged_follow[]={
    {1,2,11},{2,2,12},{3,23,ST_CAMERA},{3,11,0},{2,12,1},
    {1,2,11},{2,2,12},{3,23,ST_CAMERA},{3,11,1},{2,12,1},
    {1,0,0},{2,1,57},{3,11,12},{1,0,8},
    {2,2,24},{3,0,12},{3,4,157},{4,2,12},{5,11,12},{5,9,0},
    {2,0,3},{3,1,4},{4,2,12},{5,2,25},{6,35,ST_MODEL},{6,11,12},{5,11,4},
    {4,12,1},{2,0,8},{3,4,88},{4,12,1},{3,4,69},{4,28,ST_I2},
    {1,0,9},{2,4,69},{3,28,ST_I2},{0,8,0}
};
static const OsoStagedNode oso_staged_prefix[]={
    {1,4,343},{2,11,3},{2,11,4},{1,4,1},{2,23,ST_HERO},{2,3,43},{3,23,ST_HERO},
    {1,2,11},{2,2,12},{3,23,ST_CAMERA},{3,11,0},{2,12,1},
    {1,0,0},{2,1,4},{3,11,5},{3,12,3},{1,0,8},
    {2,4,351},{3,2,12},{4,23,ST_WORLD},{4,11,42},{3,12,960},{3,12,1},
    {2,4,86},{3,20,ST_LEARN},{0,8,0}
};
static const OsoStagedNode oso_staged_exit[]={
    {1,0,0},{2,1,4},{3,11,5},{3,12,ST_SELECTOR},{1,0,8},
    {2,4,86},{3,20,ST_MAP},{0,8,0}
};
/* Learn_30 #73 selects the same ride with a longer I2 r2. Its previous
 * byte is 10, so the Cask return-only (previous==70) writes must not run.
 * The native request is outside that inner If. */
static const OsoStagedNode oso_staged_forest[]={
    {1,0,0},{2,1,4},{3,11,5},{3,12,ST_SELECTOR},{1,0,8},
    {2,0,0},{3,1,4},{4,11,3},{4,12,70},{2,0,8},
    {3,2,11},{4,2,12},{5,23,ST_WORLD},{5,11,4},{4,12,7},
    {3,2,11},{4,2,12},{5,23,ST_WORLD},{5,11,5},{4,3,249},
    {5,2,12},{6,23,ST_WORLD},{6,11,42},{5,12,842},{5,12,848},
    {3,4,351},{4,2,12},{5,23,ST_WORLD},{5,11,42},{4,12,1023},{4,12,1},
    {2,4,86},{3,20,ST_MAP},{0,8,0}
};
static const OsoStagedNode oso_staged_tail[]={
    {1,2,11},{2,2,12},{3,23,ST_WORLD},{3,11,59},{2,12,1},
    {1,0,0},{2,1,4},{3,11,5},{3,12,0},{1,0,8},{2,4,139},{3,0,11},{0,8,0}
};

#ifdef RAYMAN2_REGRESS
/* Ile #59, Earth and Rodeo_40, only before the native I2 prefix. Never keep a second
 * copy of the owner's actor, child, map request or saved-HP receipt. */
typedef struct {
    AI_tdstIntelligence *ai;
    AI_tdstActionTable *actions;
    AI_tdstActionTableEntry *entries;
    AI_tdstDsgMem *mem;
    char *vars;
    AI_tdstNodeInterpret *init;
    int lost;
} OsoPrisonEntry;
#endif

typedef struct {
    const OsoStagedProfile *profile;
    HIE_tdstSuperObject *world,*controller,*primary,*hero,*child;
    tdstEngineObject *object,*camera,*global;
    AI_tdstMind *mind,*base;
    AI_tdstComport *table,*actions,*reflex;
    AI_tdstNodeInterpret *request;
    void *child_model;
    uint64_t lease;
    long submap;
    unsigned long owner,frame,connection;
    int seat,phase,prefix,consumed,reused,hp;
#ifdef RAYMAN2_REGRESS
    OsoPrisonEntry prison;
#endif
} OsoStaged;
static OsoStaged oso_staged;

#ifdef RAYMAN2_REGRESS
/* Only the unspawned Whale wait has a cancellation witness. Cleared with
 * the ordinary pin, never reconstructed from a controller's current AI. */
static struct {
    AI_tdstIntelligence *ai;
    AI_tdstActionTable *actions;
    AI_tdstActionTableEntry *entries;
    char *vars,*world,*camera;
    unsigned char camera0,closing;
    unsigned long deadline;
} oso_whale_wait;
static void oso_whale_wait_begin(OsoStaged *);
static void oso_whale_wait_confirm(OsoStaged *);
static int oso_whale_wait_cancel(OsoStaged *);
static int oso_whale_wait_closing(OsoStaged *);
#endif

/* The four copied rules contain no actions, macros, schedules or gotos.
 * This short-lived record exists only on their interpreter call stack. */
typedef struct {
    AI_tdstNodeInterpret *copy;
    HIE_tdstSuperObject *spawn;
    int generated,owned,next,failed,hp;
} OsoStagedRun;
static OsoStagedRun *oso_staged_run;
int oso_staged_running;

void oso_staged_reset(void)
{
    if (oso_staged_run) oso_staged_run->failed=1;
#ifdef RAYMAN2_REGRESS
    memset(&oso_whale_wait,0,sizeof oso_whale_wait);
#endif
    memset(&oso_staged,0,sizeof oso_staged);
}

static const OsoStagedProfile *oso_staged_profile(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st=oso_std(actor);
    const char *option,*dir;
    unsigned i;
    if (!st || oso_seat()) return NULL;
    for (i=0;i<sizeof oso_staged_profiles/sizeof *oso_staged_profiles;++i) {
        const OsoStagedProfile *p=oso_staged_profiles+i;
        if (st->otObjectPersonalType!=p->uid-1 ||
            !oso_director_map_equal(g_stEngineStructure.szLevelName,p->level)) continue;
        option=getenv("OSO_CAMPAIGN");
        dir=getenv("OSO_DIR");
        return option && !strcmp(option,"1") && dir && *dir ? p : NULL;
    }
    return NULL;
}

/* Owner and actor lease can both survive a reserved-seat reconnect. Sample
 * the same relay record as delegated controls, only after real contact. */
static unsigned long oso_staged_connection(int seat)
{
    const char *dir=getenv("OSO_DIR");
    char path[4096];
    unsigned long owners[4],generations[4];
    FILE *f;
    int i,valid;
    if (!dir || !*dir || strlen(dir)+sizeof "/drivers.txt">sizeof path) return 0;
    snprintf(path,sizeof path,"%s/drivers.txt",dir);
    if (!(f=fopen(path,"rb"))) return 0;
    for (i=0;i<4;i++) owners[i]=oso_owner_id(i);
    valid=oso_driver_binding(f,oso_active_roster(),owners,generations);
    fclose(f);
    return valid ? generations[seat-1] : 0;
}

static AI_tdstMind *oso_staged_mind(tdstEngineObject *obj)
{
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

static AI_tdstComport *oso_staged_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *table;
    return ai && ai->p_p_stScriptAI && (table=*ai->p_p_stScriptAI) &&
           table->ulNbComport==count ? table->p_stComport : NULL;
}

static AI_tdstNodeInterpret *oso_staged_tree(AI_tdstComport *c,int behavior,int rule)
{
    AI_tdstComport *b=c+behavior-1;
    if (!b->p_stRules || b->ucNbRules!=(behavior==2 ? 34u : 1u)) return NULL;
    return b->p_stRules[rule-1].p_stNodeInterpret;
}

static int oso_staged_shape(OsoStaged *s,AI_tdstNodeInterpret *n,const OsoStagedNode *spec)
{
    const OsoStagedProfile *p=s->profile;
    if (!n) return 0;
    for (;;++spec,++n) {
        if (n->eType!=spec->type || n->ucDepth!=spec->depth) return 0;
        switch (spec->arg) {
        case ST_HERO:
            if (n->uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->primary)) return 0;
            break;
        case ST_CAMERA:
            if (!oso_std_camera_operand(n) || (s->camera && s->camera!=n->uParam.p_stEngObjValue)) return 0;
            s->camera=n->uParam.p_stEngObjValue;
            break;
        case ST_WORLD: if (n->uParam.p_stEngObjValue!=s->global) return 0; break;
        case ST_CHILD: {
            tdstEngineObject *obj=n->uParam.p_stEngObjValue;
            AI_tdstMind *m=oso_staged_mind(obj);
            MS_tdxHandleToStandardGame st;
            const char *name;
            if (!m || !m->p_stAIModel || !(st=obj->h_StandardGame) ||
                st->otObjectFamilyType || st->otObjectModelType!=p->child ||
                st->otObjectPersonalType!=p->child || !(st->ucMiscFlags&GAM_C_Always) ||
                !(name=fn_szFindPersonalTypeNameOfPersonalType(p->child)) || strcmp(name,"ALW_Rayseau1") ||
                (s->child_model && m->p_stAIModel!=s->child_model)) return 0;
            s->child_model=m->p_stAIModel;
            break;
        }
        case ST_MODEL: if (n->uParam.p_stModel!=s->child_model) return 0; break;
        case ST_I2: if (n->uParam.pComport!=s->table+1) return 0; break;
        case ST_I3: if (n->uParam.pComport!=s->table+2) return 0; break;
        case ST_I4: if (n->uParam.pComport!=s->table+3) return 0; break;
        case ST_I5: if (n->uParam.pComport!=s->table+4) return 0; break;
        case ST_I6: if (n->uParam.pComport!=s->table+5) return 0; break;
        case ST_H2: if (n->uParam.pComport!=s->actions+1) return 0; break;
        case ST_H11: if (n->uParam.pComport!=s->actions+10) return 0; break;
        case ST_R2: if (n->uParam.pComport!=s->reflex+1) return 0; break;
        case ST_ACTION: if (!n->uParam.tdxstHandleToState) return 0; break;
        case ST_LEARN: case ST_MAP:
            if (!n->uParam.szString || strcmp(n->uParam.szString,
                spec->arg==ST_MAP ? p->destination : "learn_10")) return 0;
            break;
        case ST_SELECTOR: if (n->uParam.lValue!=p->selector) return 0; break;
        default: if (!spec->depth) return 1;
            if (n->uParam.lValue!=spec->arg) return 0;
        }
    }
}

static int oso_staged_script(OsoStaged *s)
{
    AI_tdstComport *c=s->table;
    AI_tdstNodeInterpret *selected=oso_staged_tree(c,2,s->profile->rule);
    int forest=s->profile->rule==2;
    if (!oso_staged_shape(s,oso_staged_tree(c,1,1),oso_staged_init) ||
        !oso_staged_shape(s,oso_staged_tree(c,3,1),oso_staged_entry) ||
        !oso_staged_shape(s,oso_staged_tree(c,5,1),oso_staged_wait) ||
        !oso_staged_shape(s,oso_staged_tree(c,4,1),oso_staged_follow) ||
        !oso_staged_shape(s,oso_staged_tree(c,2,1),oso_staged_prefix) ||
        !oso_staged_shape(s,oso_staged_tree(c,2,34),oso_staged_tail) ||
        !oso_staged_shape(s,selected,forest ? oso_staged_forest : oso_staged_exit)) return 0;
    selected+=forest ? 31 : 5;
    if (s->request && s->request!=selected) return 0;
    s->request=selected;
    return 1;
}

/* DSG12 is a SuperObject, unlike a type-23 script operand. Check both
 * instance buffers; a changed selector or direct branch cannot inherit. */
static int oso_staged_fields(OsoStaged *s,HIE_tdstSuperObject **child)
{
    static const unsigned offsets[]={165,0,4,164,163,162,161,8,56,60,72,160,76};
    static const unsigned types[]={0,17,7,2,2,2,2,22,5,11,5,2,9};
    AI_tdstDsgMem *mem=s->mind->p_stDsgMem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *v;
    /* Earth_20 seeds DSG12 with Me. I5 must still overwrite that value
     * with the result of its own GenerateObject before any ownership use. */
    HIE_tdstSuperObject *seed=!strcmp(s->profile->level,"Earth_20") ? s->controller : NULL;
    int i;
    if (!mem || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        vars->ulSize!=166 || vars->ucNbDsgVar!=13 || !(v=vars->p_stDsgVarInfo)) return 0;
    for (i=0;i<13;++i) if (v[i].eSaveType || v[i].eDsgVarTypeId!=types[i] ||
        v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    for (i=0;i<2;++i) {
        const unsigned char *b=(const unsigned char *)(i ? mem->p_cDsgMemBuffer : mem->p_cDsgMemBufferInit);
        float radius;
        uint32_t graph;
        if (!b || b[165]!=1 || b[164]!=s->profile->previous || b[163]!=1 ||
            b[162]!=s->profile->selector || b[161]) return 0;
        memcpy(&radius,b+4,sizeof radius);
        memcpy(&graph,b,sizeof graph);
        if (!graph || (i && memcmp(b,mem->p_cDsgMemBufferInit,sizeof graph)) ||
            radius!=s->profile->radius) return 0;
        memcpy(child,b+76,sizeof *child);
        if ((!i || s->phase==3) && *child!=seed) return 0;
    }
    return 1;
}

static int oso_staged_controller(OsoStaged *s)
{
    HIE_tdstSuperObject *so,*world;
    const OsoStagedProfile *p=s->profile;
    const char *name,*expected_level=getenv("OSO_EXPECT_MAP");
    MS_tdxHandleToStandardGame st;
    char label[16];
    int found=0;
    if (!p || !s->world || gp_stDynamicWorld!=s->world || !oso_director_host() ||
        (!strcmp(p->level,"GLob_10") && !oso_glob_replay()) ||
        s->submap!=g_stEngineStructure.lSubMapNumber ||
        !expected_level || !oso_director_map_equal(expected_level,p->level) ||
        !oso_visit_started || oso_stage==OSO_ENCOUNTER_DEFEATED || oso_life_wiped() ||
        oso_reconnecting() || oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_scene_active() || oso_control_sequence() || oso_world_preview.active ||
        g_stEngineStructure.xDemoMode || !oso_world_required() ||
        g_stEngineStructure.g_hNextMainActor || !s->primary ||
        s->primary!=g_stEngineStructure.g_hMainActor || !(st=oso_std(s->primary)) ||
        st->otObjectPersonalType || st->otObjectFamilyType || st->otObjectModelType ||
        st->h_SuperObject!=s->primary || (st->ucMiscFlags&GAM_C_Always) ||
        !(world=oso_credit_world()) || s->global!=HIE_fn_hGetSuperObjectObject(world)) return 0;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        st=oso_std(so);
        if (!st || st->otObjectPersonalType!=p->uid-1) continue;
        if (found || so!=s->controller || so->hFatherDyn!=s->world ||
            !so->hGlobalMatrix || st->h_SuperObject!=so || st->otObjectFamilyType!=p->family ||
            st->otObjectModelType!=p->model || !(st->ucMiscFlags&GAM_C_Active) ||
            (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            (st->ulCustomBits&GAM_C_CustBitNoAI) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(p->uid-1)) || strcmp(name,p->name) ||
            oso_staged_mind(HIE_fn_hGetSuperObjectObject(so))!=s->mind) return 0;
        found=1;
    }
    if (!found) return 0;
    oso_type_label(label,p->family,0);
    if (strcmp(label,"Gen_STH")) return 0;
    oso_type_label(label,p->model,1);
    if (strcmp(label,"STH_teleport")) return 0;
    return s->mind && s->table &&
        oso_staged_table(s->mind->p_stIntelligence,6)==s->table &&
        s->base && oso_staged_mind(HIE_fn_hGetSuperObjectObject(s->primary))==s->base &&
        s->actions && s->reflex && oso_staged_table(s->base->p_stIntelligence,46)==s->actions &&
        oso_staged_table(s->base->p_stReflex,16)==s->reflex;
}

static int oso_staged_live(OsoStaged *s)
{
    AI_tdstMind *m;
    AI_tdstDsgMem *mem,*src;
    MS_tdxHandleToStandardGame st;
    unsigned bit;
    int i;
    if (s->seat<1 || s->seat>4) return 0;
    bit=1u<<(s->seat-1);
    if (!s->hero || !s->owner || !s->lease || oso_player_actor(s->seat)!=s->hero ||
        oso_actor_generation(s->seat)!=s->lease || oso_owner_id(s->seat-1)!=s->owner ||
        !(bit&oso_campaign_live(1)&~oso_fresh_clones()) || !(st=oso_std(s->hero)) ||
        st->h_SuperObject!=s->hero || !st->ucHitPointsMax || st->ucHitPoints>st->ucHitPointsMax ||
        HIE_fn_hGetSuperObjectObject(s->hero)!=s->object ||
        !(m=oso_staged_mind(s->object)) || !m->p_stAIModel || m->p_stAIModel!=s->base->p_stAIModel ||
        !(mem=m->p_stDsgMem) || !(src=s->base->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || mem->p_p_stDsgVar!=src->p_p_stDsgVar ||
        !*mem->p_p_stDsgVar || (*mem->p_p_stDsgVar)->ucNbDsgVar!=115 ||
        oso_staged_table(m->p_stIntelligence,46)!=s->actions ||
        oso_staged_table(m->p_stReflex,16)!=s->reflex) return 0;
    for (i=1;i<=4;++i) if (s->seat!=i && oso_player_actor(i)==s->hero) return 0;
    if (s->seat==1) return s->hero==s->primary;
    return s->hero!=s->primary && (st->ucMiscFlags&GAM_C_Always) && st->otObjectPersonalType>=C_AlwaysObjectType &&
        m->p_stIntelligence!=s->base->p_stIntelligence && m->p_stReflex!=s->base->p_stReflex &&
        mem->p_cDsgMemBuffer!=src->p_cDsgMemBuffer;
}

/* Election supplies only an operand. The original If2 and strict <
 * DistanceToPerso comparison decide whether an owner is ever pinned. */
static int oso_staged_choose(OsoStaged *s)
{
    OsoStaged best={0};
    float limit=MTH_C_InfinitPlus;
    int seat;
    for (seat=1;seat<=4;++seat) {
        MTH3D_tdstVector delta;
        float d;
        s->seat=seat;
        s->hero=oso_player_actor(seat);
        s->owner=oso_owner_id(seat-1);
        s->lease=oso_actor_generation(seat);
        if (!s->hero) continue;
        s->object=HIE_fn_hGetSuperObjectObject(s->hero);
        if (!oso_staged_live(s)) continue;
        MTH3D_M_vSubVector(&delta,
            POS_fn_vGetTranslationVectorReadOnly(s->hero->hGlobalMatrix),
            POS_fn_vGetTranslationVectorReadOnly(s->controller->hGlobalMatrix));
        d=MTH3D_M_xSqrVector(&delta);
        if (d>=0 && d<limit) { limit=d; best=*s; }
    }
    *s=best;
    return best.seat!=0;
}

/* Called after a successful Always allocation, even with pool logging off.
 * Reuse by the same generator must never masquerade as the original child. */
void oso_staged_allocated(void *child,void *creator)
{
    OsoStagedRun *r=oso_staged_run;
    if (!child || creator!=oso_staged.controller) return;
    if (oso_staged.child==child) oso_staged.reused=1;
    if (r && r->generated && !r->owned) {
        if (r->spawn) r->failed=1;
        r->spawn=child;
    }
}

/* -1 invalid, 0 genuinely lost, 1 still ours. Only I4 may use loss,
 * and only by executing its own Alw_IsMine false branch. */
static int oso_staged_owned(OsoStaged *s,HIE_tdstSuperObject *link)
{
    unsigned long i;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    if (!s->child || s->reused || (link && link!=s->child) ||
        !g_stAlways.d_stAlwaysSuperObject || !g_stAlways.d_hAlwaysGenerator) return -1;
    for (i=0;i<g_stAlways.ulMaxNumberOfAlways;++i)
        if (&g_stAlways.d_stAlwaysSuperObject[i]==s->child) break;
    if (i==g_stAlways.ulMaxNumberOfAlways) return -1;
    if (g_stAlways.d_hAlwaysGenerator[i]!=s->controller) return 0;
    if (!link || !(st=oso_std(link)) || st->h_SuperObject!=link ||
        st->otObjectPersonalType!=(long)(C_AlwaysObjectType+i) ||
        st->otObjectFamilyType || st->otObjectModelType!=s->profile->child ||
        !link->hGlobalMatrix || !(m=oso_staged_mind(HIE_fn_hGetSuperObjectObject(link))) ||
        m->p_stAIModel!=s->child_model || !fn_ucIsAlwaysGeneratedByMe(link,s->controller)) return -1;
    return 1;
}

#ifdef RAYMAN2_REGRESS
#include "AI/StrIntel.h"
/* Shared, read-only driver and idle-table checks defined later in GameEng. */
static int oso_fr_snapshot(unsigned long generations[4]);
static int oso_fr_idle(AI_tdstIntelligence *ai);
static int oso_fr_permitted(void);

/* Rodeo_40 #101 and #19 share the behavior table, not the pin. The
 * controller, selector, submap and private action/link checks still apply. */
static int oso_staged_retry_through_i2(const OsoStagedProfile *p)
{
    return (p->uid==30 && !strcmp(p->level,"Earth_10")) ||
           (p->uid==64 && !strcmp(p->level,"Earth_20")) ||
           ((p->uid==101 || p->uid==19) && !strcmp(p->level,"Rodeo_40"));
}

/* I3[6] is reached only on an actual native range hit. Capture before it
 * sets bit 28. I1 doesn't clear this bit or the I5-generated DSG12 link. */
static void oso_prison_entry(OsoStaged *s)
{
    AI_tdstIntelligence *ai=s->mind->p_stIntelligence;
    AI_tdstDsgMem *mem=s->mind->p_stDsgMem;
    if (s->seat<2 || s->seat>4 || (!oso_staged_retry_through_i2(s->profile) &&
        (s->profile->uid!=59 || strcmp(s->profile->level,"Ile_10"))) ||
        (oso_std(s->controller)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        (uintptr_t)ai->ulNoComportInit!=(uintptr_t)s->table || !oso_fr_idle(ai) ||
        (*ai->p_p_stScriptAI)->ucActionTableNbEntry!=3 ||
        mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit) return;
    s->prison=(OsoPrisonEntry){ai,ai->p_stActionTable,ai->p_stActionTable->p_stEntry,
        mem,mem->p_cDsgMemBuffer,oso_staged_tree(s->table,1,1),0};
}

static int oso_prison_pending(OsoStaged *s)
{
    return s->prison.ai && (s->phase==5 || s->phase==4 ||
        (s->phase==2 && oso_staged_retry_through_i2(s->profile))) && !s->prefix && !s->consumed &&
        !s->hp && !s->reused && s->connection && s->lease && s->owner &&
        s->world==gp_stDynamicWorld && s->submap==g_stEngineStructure.lSubMapNumber &&
        s->primary==g_stEngineStructure.g_hMainActor && !g_stEngineStructure.g_hNextMainActor &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,s->profile->level) &&
        !oso_seat() && !oso_life_wiped();
}

/* ReinitComport resets every entry. Reject aliases, including an overlapping
 * action array or a shared mutable link buffer. */
static int oso_prison_separate(OsoStaged *s,HIE_tdstSuperObject *so)
{
    AI_tdstMind *m;
    if (!so || so==s->controller || !oso_std(so) ||
        !(m=oso_staged_mind(HIE_fn_hGetSuperObjectObject(so)))) return 1;
    if (m==s->mind || (m->p_stDsgMem && m->p_stDsgMem->p_cDsgMemBuffer==s->prison.vars)) return 0;
    for (int i=0;i<2;i++) {
        AI_tdstIntelligence *ai=i ? m->p_stReflex : m->p_stIntelligence;
        AI_tdstActionTable *a;
        uintptr_t x,y;
        if (!ai || !(a=ai->p_stActionTable)) continue;
        if (ai==s->prison.ai || a==s->prison.actions) return 0;
        if (!a->p_stEntry || !a->ucNbEntries) continue;
        x=(uintptr_t)s->prison.entries;
        y=(uintptr_t)a->p_stEntry;
        if (x<=y ? y-x<3*sizeof *a->p_stEntry : x-y<a->ucNbEntries*sizeof *a->p_stEntry) return 0;
    }
    return 1;
}

/* Poll is outside hierarchy traversal. Presence can lag drivers by one
 * poll; an incomplete binding proves neither ownership nor departure.
 * A detached clone may already have been freed. Never follow s->hero. */
static void oso_prison_poll(OsoStaged *s)
{
    unsigned long gen[4];
    unsigned bit=1u<<(s->seat-1);
    OsoPrisonEntry *p=&s->prison;
    AI_tdstIntelligence *ai=p->ai;
    HIE_tdstSuperObject *link=NULL,*other,*seed=NULL;
    MS_tdxHandleToStandardGame st;
    int owned=0;
    if (oso_staged_run || oso_staged_running || oso_party_paused() || oso_reconnecting() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu) return;
    /* A respawn must not erase a witnessed death while the relay file is
     * unavailable. Still require a complete binding before any mutation. */
    if (oso_campaign_deaths()&bit) p->lost=1;
    if (!oso_fr_snapshot(gen)) return;
    if (!(oso_active_roster()&bit) || gen[s->seat-1]!=s->connection ||
        oso_owner_id(s->seat-1)!=s->owner ||
        (oso_actor_generation(s->seat) && oso_actor_generation(s->seat)!=s->lease)) p->lost=1;
    if (!p->lost || !(oso_campaign_live(1)&~oso_fresh_clones()&~bit)) return;
    if (!oso_fr_permitted() || !oso_staged_controller(s) ||
        oso_staged_profile(s->controller)!=s->profile || s->mind->p_stIntelligence!=ai ||
        s->mind->p_stDsgMem!=p->mem || p->mem->p_cDsgMemBuffer!=p->vars ||
        p->mem->p_cDsgMemBufferInit==p->vars ||
        (uintptr_t)ai->ulNoComportInit!=(uintptr_t)s->table ||
        ai->p_stCurrentComport!=s->table+s->phase-1 ||
        ai->p_stPrevComport!=s->table+(s->phase==5 ? 2 : s->phase==4 ? 4 : 3) ||
        ai->p_stActionTable!=p->actions || p->actions->p_stEntry!=p->entries ||
        (*ai->p_p_stScriptAI)->ucActionTableNbEntry!=3 || !oso_fr_idle(ai) ||
        !oso_staged_script(s) || oso_staged_tree(s->table,1,1)!=p->init ||
        !oso_staged_fields(s,&link) || !(st=oso_std(s->controller)) ||
        !(st->ulCustomBits&GAM_C_CustBitAIUser1)) goto reject;
    for (other=s->world->hFirstElementDyn;other;other=other->hNextBrotherDyn)
        if (!oso_prison_separate(s,other)) goto reject;
    if (!oso_prison_separate(s,s->primary)) goto reject;
    for (int i=1;i<=4;i++) if (!oso_prison_separate(s,oso_player_actor(i))) goto reject;
    /* #64 I5 can still hold Me, or NULL after a failed allocation.
     * Restore the validated cold value even if F66 cleared the link. */
    memcpy(&seed,p->mem->p_cDsgMemBufferInit+76,sizeof seed);
    if (s->phase==5) {
        if ((link && link!=seed) || s->child) goto reject;
    } else {
        owned=oso_staged_owned(s,link);
        if (owned<0) goto reject;
    }
    if (owned) fn_vKillEngineObjectOrAlwaysByPointer(HIE_fn_hGetSuperObjectObject(link));
    if (link!=seed) memcpy(p->vars+76,&seed,sizeof seed);
    fn_vStandardGameSetCustomBits(st,st->ulCustomBits&~GAM_C_CustBitAIUser1);
    fn_vReinitComport(ai); /* I1 -> I3; only the real If2 may choose another entrant */
reject:
    oso_staged_reset();
}
#endif

/* Called after polling, including reconnect frames when actor AI is skipped.
 * Never reelect in I5/I4/I2. A new run needs a fresh native I3 entry. */
static void oso_staged_tick(void)
{
    OsoStaged *s=&oso_staged;
#ifdef RAYMAN2_REGRESS
    if (oso_prison_pending(s)) { oso_prison_poll(s); return; }
#endif
    if (s->phase && (oso_reconnecting() || oso_life_wiped() || s->consumed ||
        s->submap!=g_stEngineStructure.lSubMapNumber ||
        gp_stDynamicWorld!=s->world || s->primary!=g_stEngineStructure.g_hMainActor ||
        g_stEngineStructure.g_hNextMainActor)) oso_staged_reset();
#ifdef RAYMAN2_REGRESS
    /* A prospective departure cannot be confirmed until actor sync. */
    else if (oso_whale_wait.closing) {
        if (oso_whale_wait.deadline!=g_stEngineStructure.stEngineTimer.ulTrameNumber)
            oso_staged_reset();
    }
#endif
    else if (s->phase && !oso_staged_live(s)) {
#ifdef RAYMAN2_REGRESS
        if (s->phase==5 && oso_whale_wait.ai && oso_whale_wait_cancel(s)) return;
#endif
        oso_staged_reset();
    }
}

/* Observe the actual native setter, including its recipient. A skipped
 * setter with the same old saved HP does not authorize an exit. */
void oso_staged_saved(void *object,unsigned hp)
{
    OsoStaged *s=&oso_staged;
    OsoStagedRun *r=oso_staged_run;
    if (!r || r->failed || s->phase!=2 || !r->hp) return;
    if (s->hp || object!=s->object || !oso_staged_live(s) ||
        hp!=oso_std(s->hero)->ucHitPoints || hp!=oso_std(s->hero)->ucSaveHitPoints) r->failed=1;
    else s->hp=(int)hp;
}

/* Before each command of the private immediate rule. Branch evidence is
 * taken from actual dispatch, never from time, proximity or a guessed flag. */
int oso_staged_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoStaged *s=&oso_staged;
    OsoStagedRun *r=oso_staged_run;
    HIE_tdstSuperObject *link;
    AI_tdstMind *m;
    int mine;
    if (!r || r->failed) return 0;
    if (actor!=s->controller) return 1;
    if (g_p_stIntelligence!=s->mind->p_stIntelligence || g_ucNRule!=1 ||
        ucIsInSchedule || g_ucIsInMacro || !oso_staged_live(s) ||
        gp_stDynamicWorld!=s->world || g_stEngineStructure.g_hMainActor!=s->primary ||
        g_stEngineStructure.g_hNextMainActor || !oso_staged_fields(s,&link)) goto fail;
    switch (s->phase) {
    case 3:
        if (node==r->copy+6 && !(s->connection=oso_staged_connection(s->seat))) goto fail;
#ifdef RAYMAN2_REGRESS
        if (node==r->copy+6) oso_whale_wait_begin(s);
        if (node==r->copy+6) oso_prison_entry(s);
        if (node==r->copy+34 && oso_whale_wait.ai) oso_whale_wait_confirm(s);
#endif
        if (node==r->copy+34 && s->connection &&
            (oso_std(actor)->ulCustomBits&(1ul<<27))) r->next=5;
        if (node==r->copy+37) goto fail;
        break;
    case 5:
        if (node==r->copy+8) goto fail; /* Unless DSG0: direct exit */
#ifdef RAYMAN2_REGRESS
        /* Even an unsuccessful F66 attempt is outside the rollback. */
        if (node==r->copy+22) oso_whale_wait.ai=NULL;
#endif
        if (node==r->copy+22) r->generated=1;
        if (node==r->copy+29 && (!r->generated || link!=r->spawn)) goto fail;
        if (node==r->copy+33) {
            if (!r->generated || !r->spawn || link!=r->spawn) goto fail;
            s->child=link;
            r->owned=1;
        }
        if (r->owned && oso_staged_owned(s,link)!=1) goto fail;
        if (node==r->copy+76) {
            m=oso_staged_mind(s->object);
            if (!r->owned || m->p_stIntelligence->p_stCurrentComport!=s->actions+10 ||
                m->p_stReflex->p_stCurrentComport!=s->reflex+1) goto fail;
            r->next=4;
        }
        break;
    case 4:
        mine=oso_staged_owned(s,link);
        if (mine<0) goto fail;
        if (node==r->copy+14) r->owned=1;
        if (r->owned && !mine) goto fail;
        if (node==r->copy+31 && r->owned) r->next=2; /* native If4 child.DSG4==1 */
        if (node==r->copy+34 && !mine && !r->owned) r->next=2;
        break;
    case 2:
        if (node==r->copy+3) r->hp=1;
        if (node==r->copy+7 && !s->hp) goto fail;
        if (node==r->copy+17) goto fail;
        break;
    }
    return 1;
fail:
    r->failed=1;
    return 0;
}

static int oso_staged_eval(OsoStaged *s,AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value)
{
    AI_tdstNodeInterpret copy[79];
    OsoStagedRun run={0};
    AI_tdstIntelligence *ai=s->mind->p_stIntelligence;
    unsigned i;
    for (i=0;i<sizeof copy/sizeof *copy;++i) {
        copy[i]=tree[i];
        copy[i].uwNodeToSkip=0;
        if (!copy[i].ucDepth) break;
        if ((copy[i].eType==E_ti_KeyWord && copy[i].uId.eKeyWordId==eKeyWord_MainActor) ||
            (copy[i].eType==E_ti_PersoRef &&
             copy[i].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(s->primary))) {
            copy[i].eType=E_ti_PersoRef;
            copy[i].uParam.p_stEngObjValue=s->object;
        }
    }
    run.copy=copy;
    oso_staged_run=&run;
    oso_staged_running=1;
    fn_p_stIntelligenceEvalTreeEngine(s->controller,copy,value);
    oso_staged_running=0;
    oso_staged_run=NULL;
    if (run.failed || !oso_staged_live(s)) goto fail;
    if (run.next) {
        if (ai->p_stPrevComport!=s->table+s->phase-1 ||
            ai->p_stCurrentComport!=s->table+run.next-1) goto fail;
        if (s->phase==3 && run.next==5)
            oso_ai_observe(s->controller,1,"PORTAL_RANGE_SEAT",s->seat);
        s->phase=run.next;
    } else if (ai->p_stCurrentComport!=s->table+s->phase-1 || (run.owned && s->phase==5)) {
        goto fail;
    } else if (s->phase==3) {
        oso_staged_reset(); /* If2 skipped or the comparison failed */
    } else if (s->phase==2) {
        if (!run.hp || !s->hp) goto fail;
        s->prefix=1;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    }
    return 1;
fail:
    oso_staged_reset();
    return -1;
}

/* Intell.c, after the native rule/action lookup. 0 passes through to the
 * next adapter, 1 already evaluated, -1 finishes just this rule. */
int oso_staged_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int at_start)
{
    OsoStaged *s=&oso_staged;
    const OsoStagedProfile *p=oso_staged_profile(actor);
    AI_tdstMind *mind;
    AI_tdstComport *c;
    HIE_tdstSuperObject *world,*link;
    int from;
    if (!p) {
        if (actor && actor==s->controller) goto reject;
        return 0;
    }
    mind=oso_staged_mind(HIE_fn_hGetSuperObjectObject(actor));
    if (!mind || !ai || ai!=mind->p_stIntelligence) return 0;
    /* Rodeo_40 has two instances sharing one behavior table. A second
     * controller may initialize, but must not replace an in-flight owner. */
    if (s->phase && s->controller!=actor) {
        c=oso_staged_table(ai,6);
        return c && ai->p_stCurrentComport==c ? 0 : -1;
    }
    if (oso_staged_run || !at_start || !tree || g_p_stIntelligence!=ai ||
        !g_ucNRule || g_ucNRule>34 || g_ucIsInMacro || ucIsInSchedule ||
        !(c=oso_staged_table(ai,6))) goto reject;
    if (ai->p_stCurrentComport==c) { oso_staged_reset(); return 0; }
    if (ai->p_stCurrentComport==c+2) {
        oso_staged_reset();
        s->phase=3;
        s->profile=p;
        s->submap=g_stEngineStructure.lSubMapNumber;
        s->controller=actor;
        s->world=gp_stDynamicWorld;
        s->mind=mind;
        s->table=c;
        s->primary=g_stEngineStructure.g_hMainActor;
        if (!s->primary || !(world=oso_credit_world()) ||
            !(s->base=oso_staged_mind(HIE_fn_hGetSuperObjectObject(s->primary)))) goto reject;
        s->global=HIE_fn_hGetSuperObjectObject(world);
        s->actions=oso_staged_table(s->base->p_stIntelligence,46);
        s->reflex=oso_staged_table(s->base->p_stReflex,16);
    }
    if (!s->phase || s->controller!=actor || p!=s->profile || c!=s->table ||
        mind!=s->mind || ai->p_stCurrentComport!=c+s->phase-1 ||
        (s->phase!=2 && g_ucNRule!=1) ||
        tree!=oso_staged_tree(c,s->phase,g_ucNRule)) goto reject;
    from=s->phase==3 ? 1 : s->phase==5 ? 3 : s->phase==4 ? 5 : 4;
    if (ai->p_stPrevComport!=c+from-1) goto reject;
#ifdef RAYMAN2_REGRESS
    /* Actor/roster sync runs after polling. A departure can first become
     * visible here. I5 has one immediate rule, so stop this turn on reset. */
    if (s->phase==5 && oso_whale_wait.ai && !oso_staged_live(s) &&
        oso_whale_wait_cancel(s)) return -1;
    if (oso_whale_wait.closing) goto reject;
    /* A rejected I2 r1 finishes only one rule. If the driver disappeared
     * between poll and r1, drain r2..34 without losing the pre-prefix pin. */
    if (s->phase==2 && g_ucNRule>1 && oso_prison_pending(s)) return -1;
#endif
    if (s->phase==2 && g_ucNRule>1) {
        /* Other selectors and the unconditional World59 tail stay native,
         * including after ChangeMap leaves ModePlaying in this traversal. */
        if (!s->prefix || s->consumed<0 || s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
            !oso_staged_fields(s,&link)) goto reject;
        if (g_ucNRule==p->rule && (!oso_staged_live(s) || !oso_staged_script(s))) goto reject;
        return 0;
    }
    if (s->consumed || s->prefix || !oso_staged_controller(s) ||
        !oso_staged_fields(s,&link) || !oso_staged_script(s)) goto reject;
#ifdef RAYMAN2_REGRESS
    if (oso_prison_pending(s) && s->prison.lost) return -1;
#endif
    if (s->phase==3) {
        if (!oso_staged_choose(s)) goto reject;
    } else {
        unsigned long connection=0;
        if (oso_staged_live(s) && s->connection) {
            connection=oso_staged_connection(s->seat);
#ifdef RAYMAN2_REGRESS
            if (!connection && s->phase==5 && oso_whale_wait.ai && !link &&
                oso_whale_wait_closing(s)) return -1;
#endif
        }
        if (!connection || s->connection!=connection) {
#ifdef RAYMAN2_REGRESS
            /* Keep the entry witness until the next poll outside traversal. */
            if (oso_prison_pending(s)) return -1;
#endif
            goto reject;
        }
    }
    return oso_staged_eval(s,tree,value);
reject:
    oso_staged_reset();
    return -1;
}

/* Additional veto before oso_script_exit_map, ahead of the existing authorization.
 * Consume on rejection too. Never request a map or write a progression bit. */
int oso_staged_allow(void *actor,void *next,int autosave,const char *literal)
{
    OsoStaged *s=&oso_staged;
    const OsoStagedProfile *p=oso_staged_profile(actor);
    HIE_tdstSuperObject *link;
    int ok;
    if (!p && (!s->controller || actor!=s->controller) &&
        (!s->request || next!=s->request+2)) return 1;
    ok=p && s->profile==p && s->phase==2 && s->controller==actor && s->prefix &&
        !s->consumed && !oso_staged_run && autosave==1 && literal &&
        s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        !ucIsInSchedule && !g_ucIsInMacro && g_ucNRule==p->rule &&
        oso_staged_controller(s) && oso_staged_live(s) && oso_staged_fields(s,&link) &&
        s->connection && s->connection==oso_staged_connection(s->seat) &&
        s->hp==oso_std(s->hero)->ucHitPoints && s->hp==oso_std(s->hero)->ucSaveHitPoints &&
        !s->reused && (!link || link==s->child) && oso_staged_script(s) &&
        g_p_stIntelligence==s->mind->p_stIntelligence &&
        g_p_stIntelligence->p_stPrevComport==s->table+3 &&
        g_p_stIntelligence->p_stCurrentComport==s->table+1 &&
        g_stEngineStructure.ucPreviousLevel==p->previous &&
        g_stEngineStructure.ucExitIdToQuitPrevLevel==1 &&
        next==s->request+2 && literal==s->request[1].uParam.szString;
    s->consumed=ok ? 1 : -1;
    return ok;
}
#endif
