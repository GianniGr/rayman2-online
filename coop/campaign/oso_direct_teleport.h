/* GameEng.c via oso_director.h. Only the two-frame PC Gen_STH direct
 * path I1 -> I3 -> I5 -> I2. The interpreter still owns If2, the comparison,
 * all writes and ChangeMap. No actor, script node or global target swaps. */
#ifndef OSO_DIRECT_TELEPORT_H
#define OSO_DIRECT_TELEPORT_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef OSO_DRIVER_BINDING_H
#include "oso_driver_binding.h"
#endif

typedef struct {
    const char *level,*name,*destination;
    long uid,family,model;
    unsigned radius,previous,selector,rule;
} OsoDirectProfile;

static const OsoDirectProfile oso_direct_profiles[]={
    {"Seat_10","VIM_STH_teleport_I1","seat_11",42,27,33,5,40,41,6},
    {"Morb_10","DS1_STH_teleport_Fin","morb_20",111,34,48,7,120,215,27},
    {"Helic_10","JEZ_teleport_SortieHelic10","helic_20",56,23,32,3,105,110,17},
    {"Bast_10","JEZ_teleportVersCask10","cask_10",71,29,39,6,130,70,3},
    {"Vulca_10","OLD_STH_teleport_I1","vulca_20",90,26,40,3,135,137,19},
    {"Learn_40","JCP_STH_teleport_I1","ball",59,24,35,5,12,222,29}
};

/* PC node triples (type,depth,operand), checked against the installed images
 * by qa.direct_teleport_profiles. Negative operands are relocated bindings:
 * -1 Rayman, -2 StdCamer, -3 global, -4 selector, -5 literal. ComportRef
 * values are one-based indices. Do not compare the mutable skip cache. */
typedef struct { unsigned char type,depth; short arg; } OsoDirectNode;
static const OsoDirectNode oso_direct_init[]={
    {4,1,88},{12,2,1},{4,1,69},{28,2,3},{8,0,0}
};
static const OsoDirectNode oso_direct_entry[]={
    {0,1,2},{1,2,6},{3,3,3},{0,4,12},{11,3,2},{0,1,8},
    {4,2,174},{12,3,28},{12,3,1},
    {2,2,11},{2,3,12},{23,4,-1},{11,4,16},{12,3,0},
    {2,2,11},{2,3,12},{23,4,-2},{11,4,0},{12,3,1},
    {0,2,0},{11,3,0},{0,2,8},{2,3,11},{2,4,12},{23,5,-3},{11,5,58},{12,4,1},
    {0,2,0},{1,3,4},{11,4,6},{12,4,0},{0,2,8},
    {4,3,88},{12,4,1},{4,3,69},{28,4,5},{0,2,9}
};
static const OsoDirectNode oso_direct_branch[]={
    {2,1,11},{2,2,12},{23,3,-2},{11,3,0},{12,2,1},
    {0,1,1},{11,2,0},{0,1,8},{4,2,69},{28,3,2},{0,1,9}
};
static const OsoDirectNode oso_direct_save[]={
    {4,1,343},{11,2,3},{11,2,4},
    {4,1,1},{23,2,-1},{3,2,43},{23,3,-1},
    {2,1,11},{2,2,12},{23,3,-2},{11,3,0},{12,2,1},
    {0,1,0},{1,2,4},{11,3,5},{12,3,3},{0,1,8}
};
static const OsoDirectNode oso_direct_select[]={
    {0,1,0},{1,2,4},{11,3,5},{12,3,-4},{0,1,8}
};
/* Bast skips the inner previous==11 branch, but NOT the key 983 setter. */
static const OsoDirectNode oso_direct_bast[]={
    {0,2,0},{1,3,4},{11,4,3},{12,4,11},{0,2,8},
    {2,3,11},{2,4,12},{23,5,-3},{11,5,4},{12,4,5},
    {2,3,11},{2,4,12},{23,5,-3},{11,5,5},{3,4,249},{2,5,12},
    {23,6,-3},{11,6,42},{12,5,887},{12,5,891},
    {4,3,351},{2,4,12},{23,5,-3},{11,5,42},{12,4,1023},{12,4,0},
    {4,2,351},{2,3,12},{23,4,-3},{11,4,42},{12,3,983},{12,3,1}
};
static const OsoDirectNode oso_direct_exit[]={
    {4,2,86},{20,3,-5},{8,0,0}
};

typedef struct {
    const OsoDirectProfile *profile;
    HIE_tdstSuperObject *root,*controller,*primary,*hero;
    tdstEngineObject *fixed[3],*recipient;
    MS_tdxHandleToStandardGame standard;
    char *hero_vars;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *entry,*branch,*save,*request;
    unsigned long frame,owner,connection;
    uint64_t lease;
    unsigned seat,stage,refs,hp,word;
    int resumed,saved,writing,written;
    /* A cancellation receipt is never an authorization to continue. */
    unsigned retry,old_bit,pair,old_previous,old_exit;
    char old_d16;
    HIE_tdstSuperObject *pilot;
    void *actions,*slots;
    AI_tdstNodeInterpret *init;
} OsoDirectPin;
static OsoDirectPin oso_direct;
#include "oso_forest_direct.h"
/* Cheap interpreter fast path. Set only for a verified running controller. */
void *oso_direct_controller;

static void oso_direct_reset(void)
{
    oso_direct_controller=NULL;
    memset(&oso_direct,0,sizeof oso_direct);
    memset(&oso_forest,0,sizeof oso_forest);
}

static const OsoDirectProfile *oso_direct_scope(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    unsigned i;
    if (!st) return NULL;
    const unsigned base=sizeof oso_direct_profiles/sizeof *oso_direct_profiles;
    for (i=0;i<base+sizeof oso_forest_profiles/sizeof *oso_forest_profiles;i++) {
        const OsoDirectProfile *p=i<base ? oso_direct_profiles+i : oso_forest_profiles+(i-base);
        if (st->otObjectPersonalType==p->uid-1 &&
            oso_director_map_equal(g_stEngineStructure.szLevelName,p->level) && !oso_seat()) {
            const char *enabled=getenv("OSO_CAMPAIGN"),*dir=getenv("OSO_DIR");
            if (enabled && !strcmp(enabled,"1") && dir && *dir) return p;
        }
    }
    return NULL;
}

static int oso_direct_fields(AI_tdstDsgMem *mem,const OsoDirectProfile *p)
{
    static const unsigned offsets[]={165,0,4,164,163,162,161,8,56,60,72,160,76};
    static const unsigned types[]={0,17,7,2,2,2,2,22,5,11,5,2,9};
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    if (!mem || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=13 || model->ulSize!=166 || !(v=model->p_stDsgVarInfo)) return 0;
    for (i=0;i<13;i++)
        if (v[i].eSaveType || v[i].eDsgVarTypeId!=types[i] ||
            v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    for (i=0;i<2;i++) {
        const unsigned char *buf=(const unsigned char *)(i ? mem->p_cDsgMemBuffer :
                                                              mem->p_cDsgMemBufferInit);
        float radius;
        if (!buf || buf[165] || buf[161] || buf[164]!=p->previous ||
            buf[163]!=1 || buf[162]!=p->selector) return 0;
        memcpy(&radius,buf+4,sizeof radius);
        if (radius!=(float)p->radius) return 0;
    }
    return 1;
}

static int oso_direct_nodes(const OsoDirectPin *s,const AI_tdstNodeInterpret *n,
                            const OsoDirectNode *spec,unsigned count)
{
    unsigned i;
    for (i=0;i<count;i++,n++,spec++) {
        int arg=spec->arg;
        if (n->eType!=spec->type || n->ucDepth!=spec->depth) return 0;
        if (arg==-5) {
            if (!n->uParam.szString || strcmp(n->uParam.szString,s->profile->destination)) return 0;
        } else if (arg==-4) {
            if (n->uParam.lValue!=(long)s->profile->selector) return 0;
        } else if (arg<0) {
            if (n->uParam.p_stEngObjValue!=s->fixed[-arg-1]) return 0;
        } else if (spec->type==28) {
            if (n->uParam.pComport!=s->table+(arg-1)) return 0;
        } else if (n->uParam.lValue!=arg) return 0;
    }
    return 1;
}

/* Re-resolve every fixed record before using remembered pointers. The main
 * template need not be occupied, active or alive to identify the script. */
static int oso_prelude_gate(OsoDirectPin *);
static int oso_prelude_contact(OsoDirectPin *,float *);

/* World #21 can also recheck the *inactive execution context* of its
 * released Learn_40 pad before cancelling both. This grants no entry. */
static int oso_direct_layout(OsoDirectPin *s,int bind)
{
    const OsoDirectProfile *p=s->profile;
    HIE_tdstSuperObject *so,*actor=s->controller,*main=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *init,*entry,*branch,*save,*select,*request;
    const char *name;
    char label[16];
    int found=0;
    unsigned i;
    if (!actor || !p || !gp_stDynamicWorld || s->root!=gp_stDynamicWorld ||
        oso_direct_scope(actor)!=p || !main || main!=s->primary ||
        !(st=oso_std(main)) || st->h_SuperObject!=main || st->otObjectPersonalType ||
        st->otObjectFamilyType || st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always) ||
        !(st=oso_std(actor)) || st->h_SuperObject!=actor || actor->hFatherDyn!=s->root ||
        !actor->hGlobalMatrix || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
        !(name=fn_szFindPersonalTypeNameOfPersonalType(p->uid-1)) || strcmp(name,p->name)) return 0;
    oso_type_label(label,p->family,0);
    if (strcmp(label,"Gen_STH")) return 0;
    oso_type_label(label,p->model,1);
    if (strcmp(label,"STH_teleport")) return 0;
    for (so=s->root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        st=oso_std(so);
        if (!st) continue;
        if (st->otObjectPersonalType==p->uid-1) {
            if (so!=actor || found) return 0;
            found=1;
        }
    }
    obj=HIE_fn_hGetSuperObjectObject(actor);
    if (!found || !obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !oso_direct_fields(mind->p_stDsgMem,p) || !(ai=mind->p_stIntelligence) ||
        g_ucIsInMacro || ucIsInSchedule ||
        !ai->p_p_stScriptAI || !(script=*ai->p_p_stScriptAI) || script->ulNbComport!=6 ||
        !(c=script->p_stComport) || c[0].ucNbRules!=1 || c[1].ucNbRules!=34 ||
        c[2].ucNbRules!=1 || c[4].ucNbRules!=1 || !c[0].p_stRules || !c[1].p_stRules ||
        !c[2].p_stRules || !c[4].p_stRules ||
        !(init=c[0].p_stRules[0].p_stNodeInterpret) ||
        !(entry=c[2].p_stRules[0].p_stNodeInterpret) ||
        !(branch=c[4].p_stRules[0].p_stNodeInterpret) ||
        !(save=c[1].p_stRules[0].p_stNodeInterpret) ||
        !(select=c[1].p_stRules[p->rule-1].p_stNodeInterpret)) return 0;
    if (bind) { s->table=c; s->ai=ai; s->init=init; s->entry=entry; s->branch=branch; s->save=save; }
    if (s->init!=init) return 0;
    if (s->table!=c || s->ai!=ai || s->entry!=entry || s->branch!=branch || s->save!=save) return 0;
    for (i=0;i<3;i++) {
        if (!i) so=main;
        else if (i==2) so=oso_credit_world();
        /* #2 can leave the root's immediate children during a ride.
         * The standard handle must still match the relocated entry operand. */
        else so=g_stEngineStructure.h_StdCamCaracter;
        if (!so || !(st=oso_std(so)) || st->h_SuperObject!=so ||
            (i==1 && (st->ucMiscFlags&GAM_C_Always)) ||
            st->otObjectPersonalType!=(long)i || st->otObjectFamilyType!=(long)i ||
            st->otObjectModelType!=(long)i || !(obj=HIE_fn_hGetSuperObjectObject(so))) return 0;
        if (bind) s->fixed[i]=obj;
        if (s->fixed[i]!=obj) return 0;
    }
#define OSO_DIRECT_MATCH(at,spec) oso_direct_nodes(s,at,spec,sizeof(spec)/sizeof *(spec))
    if (!OSO_DIRECT_MATCH(init,oso_direct_init) || !OSO_DIRECT_MATCH(entry,oso_direct_entry) ||
        !OSO_DIRECT_MATCH(branch,oso_direct_branch) || !OSO_DIRECT_MATCH(save,oso_direct_save) ||
        !OSO_DIRECT_MATCH(select,oso_direct_select)) return 0;
    request=select+5;
    if (p->selector==70) {
        if (!OSO_DIRECT_MATCH(request,oso_direct_bast)) return 0;
        request+=32;
    } else if (p==oso_forest_profiles+1) {
        if (!OSO_DIRECT_MATCH(request,oso_forest_return)) return 0;
        request+=sizeof oso_forest_return/sizeof *oso_forest_return;
    }
    if (!OSO_DIRECT_MATCH(request,oso_direct_exit)) return 0;
#undef OSO_DIRECT_MATCH
    if (bind) s->request=request;
    return s->request==request;
}

static int oso_direct_script(OsoDirectPin *s,int bind)
{
    return oso_direct_layout(s,bind) && s->ai==g_p_stIntelligence && oso_prelude_gate(s);
}

static int oso_direct_playing(OsoDirectPin *s)
{
    const char *expected=getenv("OSO_EXPECT_MAP");
    return s->profile && expected && oso_director_map_equal(expected,s->profile->level) &&
        oso_director_host() && oso_visit_started && !g_stEngineStructure.g_hNextMainActor &&
        !g_stEngineStructure.xDemoMode && oso_stage!=OSO_ENCOUNTER_DEFEATED &&
        !oso_life_wiped() && !oso_reconnecting() && !oso_party_paused() &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_scene_active() &&
        !oso_control_sequence() && oso_world_required() && !oso_world_preview.active;
}

static int oso_direct_ready(OsoDirectPin *s)
{
    return oso_direct_playing(s) && oso_direct_script(s,0);
}

/* A disconnect can preserve both the owner and the native actor lease.
 * Bind the relay's socket generation too, but read only on real contact
 * and at commit points, never in the map's ordinary distance loop. */
static int oso_direct_drivers(unsigned long generations[4])
{
    const char *dir=getenv("OSO_DIR");
    char path[4096];
    unsigned long owners[4];
    unsigned i;
    FILE *f;
    int ok;
    if (!dir || !*dir || strlen(dir)+sizeof "/drivers.txt">sizeof path) return 0;
    snprintf(path,sizeof path,"%s/drivers.txt",dir);
    if (!(f=fopen(path,"rb"))) return 0;
    for (i=0;i<4;i++) owners[i]=oso_owner_id(i);
    ok=oso_driver_binding(f,oso_active_roster(),owners,generations);
    return fclose(f)==0 && ok;
}

static unsigned long oso_direct_connection(unsigned seat)
{
    unsigned long generations[4];
    return oso_direct_drivers(generations) ? generations[seat-1] : 0;
}

#ifdef OSO_DEATH_HEALTH
static unsigned oso_departure_seat(void);
static int oso_departure_passenger(HIE_tdstSuperObject *primary);
#endif

/* Presence, not the retained slot or a reserved identity, authorizes a
 * contact. Guest copies must have private hero memory for the DSG16 write. */
static int oso_direct_measure(OsoDirectPin *s,unsigned seat,float *distance,
                              float radius,int connect)
{
    unsigned bit=1u<<(seat-1),i;
    unsigned long owner=oso_owner_id(seat-1);
    uint64_t lease=oso_actor_generation(seat);
    HIE_tdstSuperObject *hero=oso_player_actor(seat);
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj,*main=s->fixed[0];
    AI_tdstDsgMem *mem,*primary;
    AI_tdstDsgVar *model;
    MTH3D_tdstVector delta;
    float square,d;
    unsigned passenger=0;
    HIE_tdstSuperObject *pilot=hero;
#ifdef OSO_DEATH_HEALTH
    /* Only the running #19 trip can split the authenticated seat from
     * the body tested by #42. Never measure a staged clone on that trip.
     * Defer the full link and socket checks until the real radius hits. */
    if (s==&oso_direct && s->profile==oso_direct_profiles)
        passenger=oso_departure_seat();
    if (passenger && (seat!=passenger || !s->primary || !s->primary->hGlobalMatrix)) return 0;
#endif
    if (!owner || !lease || !hero || !(oso_campaign_live(1)&bit) || (oso_fresh_clones()&bit) ||
        !(st=oso_std(hero)) || st->h_SuperObject!=hero || !st->ucHitPointsMax ||
        st->ucHitPoints>st->ucHitPointsMax || !(obj=HIE_fn_hGetSuperObjectObject(hero)) ||
        !obj->h_Brain || !obj->h_Brain->p_stMind || !(mem=obj->h_Brain->p_stMind->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || !main->h_Brain || !main->h_Brain->p_stMind ||
        !(primary=main->h_Brain->p_stMind->p_stDsgMem) ||
        !mem->p_p_stDsgVar || !primary->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model!=*primary->p_p_stDsgVar ||
        model->ucNbDsgVar<=16 || model->ulSize<=515 || !model->p_stDsgVarInfo ||
        model->p_stDsgVarInfo[16].ulOffsetInDsgMem!=515 ||
        model->p_stDsgVarInfo[16].eDsgVarTypeId || model->p_stDsgVarInfo[16].eSaveType ||
        (seat==1 ? hero!=s->primary : hero==s->primary || obj==main ||
            !(st->ucMiscFlags&GAM_C_Always) || st->otObjectPersonalType<C_AlwaysObjectType ||
            mem->p_cDsgMemBuffer==primary->p_cDsgMemBuffer)) return 0;
    for (i=1;i<=4;i++) if (i!=seat && (hero==oso_player_actor(i) ||
        owner==oso_owner_id(i-1))) return 0;
    /* Keep all original pilot checks, including private DSG memory.
     * Distance, DSG16 and both HP operands belong to the passenger.
     * The owner, lease and connection still belong to the pilot. */
    if (passenger && seat!=1) {
        hero=s->primary;
        obj=main;
        mem=primary;
        if (!(st=oso_std(hero)) || !mem->p_cDsgMemBuffer) return 0;
    }
    MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix),
        POS_fn_vGetTranslationVectorReadOnly(s->controller->hGlobalMatrix));
    square=MTH3D_M_xSqrVector(&delta);
    if (!(square>=0 && square<radius*radius)) return 0;
    d=MTH_fn_fSquareRootOpt(square);
    if (!(d>=0 && d<radius)) return 0;
#ifdef OSO_DEATH_HEALTH
    if (passenger && !oso_departure_passenger(hero)) return 0;
#endif
    if (!distance) return s->pilot==pilot && s->hero==hero && s->recipient==obj && s->standard==st &&
                          s->hero_vars==mem->p_cDsgMemBuffer && s->lease==lease &&
                          s->owner==owner && (!s->saved || s->hp==st->ucHitPoints);
    /* A failed atomic read cannot give a competing guest P1's priority. */
    if (connect && !(s->connection=oso_direct_connection(seat))) return -1;
    *distance=d;
    s->pilot=pilot; s->hero=hero; s->recipient=obj; s->seat=seat; s->owner=owner; s->lease=lease;
    s->standard=st; s->hero_vars=mem->p_cDsgMemBuffer;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

static int oso_direct_contact(OsoDirectPin *s,unsigned seat,float *distance)
{
    return oso_direct_measure(s,seat,distance,(float)s->profile->radius,1);
}

static int oso_direct_current(OsoDirectPin *s,unsigned stage)
{
    unsigned prev=stage==3 ? 1 : stage==5 ? 3 : 5;
    return s->seat && s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        oso_direct_ready(s) && s->ai->p_stCurrentComport==s->table+(stage-1) &&
        s->ai->p_stPrevComport==s->table+(prev-1) &&
        (stage==3 || (oso_std(s->controller)->ulCustomBits&(1ul<<27))) &&
        oso_direct_contact(s,s->seat,NULL);
}

static void oso_direct_edge(void *actor,const OsoRule *r)
{
    OsoDirectPin *s=&oso_direct;
    const OsoDirectProfile *p;
    if (r->reflex || !(p=oso_direct_scope(actor))) return;
    if (r->actor==p->uid && r->family==p->family && r->model==p->model && g_ucNRule==1) {
        if (r->from==1 && r->to==3) {
            oso_direct_reset();
            s->profile=p; s->controller=actor; s->root=gp_stDynamicWorld;
            s->primary=g_stEngineStructure.g_hMainActor;
            if (oso_direct_script(s,1) && s->ai->p_stCurrentComport==s->table+2 &&
                s->ai->p_stPrevComport==s->table) {
                s->stage=3;
                oso_direct_controller=actor;
                return;
            }
        } else if (actor==s->controller && p==s->profile && s->stage==r->from &&
                   ((r->from==3 && r->to==5) || (r->from==5 && r->to==2 && s->resumed)) &&
                   s->refs==1 && oso_direct_current(s,(unsigned)r->to)) {
            s->stage=(unsigned)r->to;
            /* I3 SetActionReturn(1) stops after ChangeMyComport. I5's
             * unmodified ChangeMyComport restarts I2 on the same tick. */
            if (s->stage==5) s->frame++;
            return;
        }
    }
    s->stage=0;
}

/* Called after the real MainActor operand was evaluated. No change to
 * If2 cadence, other range sites or center-distance queries. */
int oso_direct_distance(void *actor,void *origin,void *target,void *next,float *distance)
{
    OsoDirectPin *s=&oso_direct;
    unsigned seat;
    if (!actor || actor!=oso_direct_controller || next!=s->entry+4) return 0;
    *distance=MTH_C_InfinitPlus;
    if (origin!=actor || target!=s->primary || s->stage!=3 || s->seat || g_ucNRule!=1 ||
        !oso_direct_ready(s) || s->ai->p_stCurrentComport!=s->table+2 ||
        s->ai->p_stPrevComport!=s->table) return 1;
    s->old_bit=oso_std(s->controller)->ulCustomBits&(1ul<<27);
    if (oso_prelude_contact(s,distance)) return 1;
    for (seat=1;seat<=4;seat++) if (oso_direct_contact(s,seat,distance)) break;
    if (s->seat) s->old_d16=s->hero_vars[515];
    return 1;
}

/* Stop an interrupted traversal before any later native side effects.
 * The final I2 bookkeeping rule may still execute after an accepted exit. */
int oso_direct_step(void *actor,void *node)
{
    OsoDirectPin *s=&oso_direct;
    if (!actor || actor!=oso_direct_controller || g_p_stIntelligence!=s->ai) return 1;
    if (s->stage==3 && !s->seat && g_ucNRule==1 && node==s->entry &&
        s->ai->p_stCurrentComport==s->table+2) return 1;
    if (s->stage && oso_direct_current(s,s->stage)) {
        if (s->stage==2 && g_ucNRule==1 && node==s->save && s->refs==1) {
            s->pair=1;
            s->old_previous=g_stEngineStructure.ucPreviousLevel;
            s->old_exit=g_stEngineStructure.ucExitIdToQuitPrevLevel;
        }
        if (s->stage==2 && oso_forest_active(s) &&
            g_ucNRule==s->profile->rule && !oso_forest_step(s,node)) {
            s->stage=0;
            return 0;
        }
        if (s->stage!=5 || s->resumed) return 1;
        if (g_ucNRule==1 && node==s->branch && s->connection==oso_direct_connection(s->seat)) {
            s->resumed=1;
            return 1;
        }
    }
    /* Only the untouched I5 entry can lose a frame or an entrant between
     * I3 and dispatch. The rule hook will authenticate a subsequent poll. */
    if (s->stage==5 && !s->resumed && g_ucNRule==1 && node==s->branch &&
        !g_ucIsInMacro && !ucIsInSchedule && !oso_forest_active(s)) s->retry=5;
    s->stage=0;
    return 0;
}

/* Three evaluated fixed operands only: DSG16, SetHitPointsInit recipient
 * and GetHitPoints source. Never save a guest's health onto the template. */
void *oso_direct_ref(void *actor,void *node,void *value)
{
    OsoDirectPin *s=&oso_direct;
    if (!actor || actor!=oso_direct_controller || value!=s->fixed[0] || g_ucNRule!=1 ||
        (node!=s->entry+11 && node!=s->save+4 && node!=s->save+6)) return value;
    if (s->refs<3 && node==(s->refs==0 ? s->entry+11 : s->save+(s->refs==1 ? 4 : 6)) &&
        s->stage==(s->refs ? 2u : 3u) && oso_direct_current(s,s->stage)) {
        s->refs++;
        return s->recipient;
    }
    s->stage=0;
    return value;
}

/* I2 is synchronous, but the relay may publish a different generation
 * between checks. Never rewind inside its 34-rule interpreter loop. */
static int oso_direct_commit(OsoDirectPin *s)
{
    if (oso_direct_current(s,2)) {
        if (s->connection==oso_direct_connection(s->seat)) return 1;
    } else {
        /* Never turn a malformed rule or changed HP into a retry. */
        if (!s->seat || s->seat>4 || !oso_direct_playing(s) || !oso_direct_layout(s,0) ||
            s->ai!=g_p_stIntelligence || s->ai->p_stCurrentComport!=s->table+1 ||
            s->ai->p_stPrevComport!=s->table+4 ||
            /* On #42 the pilot may be a guest while the body is fixed Ray.
             * Losing contact or HP alone must never mimic a lost pilot. */
            (oso_player_actor(s->seat)==s->pilot && oso_actor_generation(s->seat)==s->lease &&
             (s->pilot==s->hero || s->connection==oso_direct_connection(s->seat)) &&
             oso_owner_id(s->seat-1)==s->owner &&
             (oso_campaign_live(1)&~oso_fresh_clones()&(1u<<(s->seat-1))))) return 0;
    }
    if (s->pair && !oso_forest_active(s)) s->retry=2;
    return 0;
}

int oso_direct_hp(void *actor,void *next,void *recipient,long hp)
{
    OsoDirectPin *s=&oso_direct;
    if (!actor || actor!=oso_direct_controller) return 1;
    if (s->stage==2 && !s->saved && s->refs==3 && g_ucNRule==1 && next==s->save+7 &&
        recipient==s->recipient && oso_direct_commit(s) &&
        hp==(long)oso_std(s->hero)->ucHitPoints) {
        s->hp=(unsigned)hp;
        s->saved=1;
        return 1;
    }
    s->stage=0;
    return 0;
}

static int oso_direct_dispatch(OsoDirectPin *s)
{
    return s->stage==2 && s->saved && g_ucNRule==s->profile->rule &&
        oso_direct_commit(s) &&
        oso_std(s->hero)->ucSaveHitPoints==s->hp &&
        g_stEngineStructure.ucPreviousLevel==s->profile->previous &&
        g_stEngineStructure.ucExitIdToQuitPrevLevel==1;
}

int oso_direct_unlock(void *actor,void *next,void *target,unsigned array,unsigned long index,int state)
{
    OsoDirectPin *s=&oso_direct;
    if (!actor || actor!=oso_direct_controller) return 0;
    if (oso_forest_active(s))
        return oso_forest_unlock(s,next,target,array,index,state);
    if (s->stage==2 && s->profile->selector==70 && next==s->request &&
        array==42 && index==982 && state==1 && !s->writing && !s->written &&
        oso_direct_dispatch(s) &&
        s->fixed[2]->h_Brain && target==s->fixed[2]->h_Brain->p_stMind &&
        oso_world_cell_value(982/32,&s->word)) {
        s->writing=1;
        return 1;
    }
    s->stage=0;
    return -1;
}

void oso_direct_written(int success)
{
    if (oso_forest_active(&oso_direct)) {
        oso_forest_written(&oso_direct,success);
        return;
    }
    oso_direct.written=oso_direct.writing && success;
    oso_direct.writing=0;
    if (!oso_direct.written) oso_direct.stage=0;
}

/* Additional veto only. The existing map policy and save lock still run. */
static int oso_direct_request(void *actor,void *next,int autosave,const char *literal)
{
    OsoDirectPin *s=&oso_direct;
    unsigned word;
    int ok;
    if ((!actor || actor!=s->controller) && (!s->request || next!=s->request+2) &&
        !oso_direct_scope(actor)) return 1;
    ok=actor && actor==oso_direct_controller && autosave==1 && s->stage==2 &&
       next==s->request+2 && oso_direct_dispatch(s) && literal==s->request[1].uParam.szString &&
       (oso_forest_active(s) ? oso_forest_complete(s) : s->profile->selector!=70 ||
        (s->written && oso_world_cell_value(982/32,&word) &&
        word==(s->word|(1u<<(982%32)))));
    s->stage=0;
    if (ok) oso_direct_controller=NULL;
    return ok;
}
#endif
