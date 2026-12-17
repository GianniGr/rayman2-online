/* GameEng.c after oso_colossus.h. One IVP journey per fixed instance.
 * SUN occupancy is instantaneous; its Wait belongs to the controller.
 * All native commands, macro calls and action cursors use the original tree. */
#ifndef OSO_EARTH_H
#define OSO_EARTH_H
#include <stdint.h>
#include <string.h>

typedef struct {
    const char *level,*name;
    int uid,family,model,mode,wait;
} OsoEarthProfile;
typedef struct { unsigned char depth,type; uint32_t arg; } OsoEarthNode;
#include "oso_earth_sites.h"

typedef struct {
    HIE_tdstSuperObject *hero;
    tdstEngineObject *object;
    MS_tdxHandleToStandardGame standard;
    DNM_tdstDynamics *dyn;
    AI_tdstIntelligence *intel,*reflex;
    char *vars;
    unsigned seat;
    unsigned long owner,connection;
    uint64_t lease;
} OsoEarthRider;
typedef struct {
    HIE_tdstSuperObject *world,*actor,*main;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    char *vars;
    long submap;
    OsoEarthRider rider;
} OsoEarthTrip;
typedef struct {
    OsoEarthTrip *trip;
    AI_tdstNodeInterpret *root,*call,*destination;
    const OsoEarthNode *site;
    unsigned rule,behavior;
    int detached;
} OsoEarthRun;
static OsoEarthTrip oso_earth_trips[3];
static OsoEarthRun *oso_earth_run;
HIE_tdstSuperObject *oso_earth_running;
extern AI_tdstNodeInterpret *g_p_stTreeMacro;

void oso_earth_reset(void)
{
    memset(oso_earth_trips,0,sizeof oso_earth_trips);
}

/* The Morb selector checks active seats, distinct actor, owner and full
 * generation. Also require the private memory used by SUN I4 after unlink. */
static int oso_earth_identity(OsoEarthTrip *t,unsigned seat,int bind)
{
    OsoEarthRider *p=&t->rider;
    HIE_tdstSuperObject *hero;
    DNM_tdstDynamics *dyn;
    tdstEngineObject *obj;
    AI_tdstMind *m,*base;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *schema;
    AI_tdstDsgVarInfo *fields;
    unsigned i;
    if (!seat || seat>4 || !t->world || t->world!=gp_stDynamicWorld ||
        t->submap!=g_stEngineStructure.lSubMapNumber || t->main!=g_stEngineStructure.g_hMainActor ||
        !(hero=oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones())) ||
        !(dyn=oso_life_dyn(hero)) || HIE_fn_SO_bIsSuperimposed(hero) ||
        !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !(m=oso_fade_mind(obj)) ||
        !(base=oso_fade_mind(HIE_fn_hGetSuperObjectObject(t->main))) ||
        !m->p_stAIModel || m->p_stAIModel!=base->p_stAIModel ||
        !oso_col_table(m->p_stIntelligence,46) || !oso_col_table(m->p_stReflex,16) ||
        oso_col_table(m->p_stIntelligence,46)!=oso_col_table(base->p_stIntelligence,46) ||
        oso_col_table(m->p_stReflex,16)!=oso_col_table(base->p_stReflex,16) ||
        !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer || !base->p_stDsgMem ||
        mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit || !mem->p_p_stDsgVar ||
        mem->p_p_stDsgVar!=base->p_stDsgMem->p_p_stDsgVar || !(schema=*mem->p_p_stDsgVar) ||
        schema->ucNbDsgVar!=115 || schema->ulSize!=523 || !(fields=schema->p_stDsgVarInfo)) return 0;
    for (i=0;i<sizeof oso_earth_fields/sizeof *oso_earth_fields;i++) {
        const unsigned short *spec=oso_earth_fields[i];
        AI_tdstDsgVarInfo *v=fields+spec[0];
        if (v->ulOffsetInDsgMem!=spec[1] || v->eDsgVarTypeId!=spec[2] || v->eSaveType) return 0;
    }
    for (i=1;i<=4;i++) if (i!=seat) {
        HIE_tdstSuperObject *peer=i==1 ? t->main : oso_player_actor(i);
        AI_tdstMind *other;
        if (!peer || !oso_std(peer)) continue;
        other=oso_fade_mind(HIE_fn_hGetSuperObjectObject(peer));
        if (dyn==oso_life_dyn(peer) || hero->hGlobalMatrix==peer->hGlobalMatrix ||
            (other && (m->p_stIntelligence==other->p_stIntelligence || m->p_stReflex==other->p_stReflex ||
             (other->p_stDsgMem && (mem->p_cDsgMemBuffer==other->p_stDsgMem->p_cDsgMemBuffer ||
                                   mem->p_cDsgMemBuffer==other->p_stDsgMem->p_cDsgMemBufferInit))))) return 0;
    }
    if (bind) {
        p->connection=oso_direct_connection(seat);
        if (!p->connection) return 0;
        p->seat=seat;
        p->owner=oso_owner_id(seat-1);
        p->lease=oso_actor_generation(seat);
        p->hero=hero;
        p->object=obj;
        p->standard=oso_std(hero);
        p->dyn=dyn;
        p->intel=m->p_stIntelligence;
        p->reflex=m->p_stReflex;
        p->vars=mem->p_cDsgMemBuffer;
    }
    return p->hero==hero && p->object==obj && p->standard==oso_std(hero) && p->dyn==dyn &&
        p->intel==m->p_stIntelligence && p->reflex==m->p_stReflex && p->vars==mem->p_cDsgMemBuffer &&
        p->owner==oso_owner_id(seat-1) && p->lease==oso_actor_generation(seat);
}

static int oso_earth_owned(OsoEarthTrip *t)
{
    return oso_earth_identity(t,t->rider.seat,0) &&
        t->rider.connection==oso_direct_connection(t->rider.seat);
}

/* #94 clears NoAI, but #48 can still be frozen outside the host camera.
 * Only the live #22 passenger may supply relevance for its d14 target.
 * I1 sets bits 7 and 16 before I2..4 poll the native collider. */
static int oso_earth_wall_due(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,unsigned live)
{
    OsoEarthTrip *t=&oso_earth_trips[0];
    unsigned seat=t->rider.seat;
    AI_tdstMind *m;
    AI_tdstComport *c,*current;
    tdstEngineObject *obj;
    if (st->otObjectPersonalType!=47 || st->otObjectFamilyType!=15 || st->otObjectModelType!=25 ||
        oso_seat() || seat<2 || seat>4 || !(live&(1u<<(seat-1))) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Earth_20") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || oso_world_preview.active ||
        oso_control_sequence() || st->h_SuperObject!=so || st->ulLastTrame!=GAM_g_ulEngineTrameNumber ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable|GAM_C_DesactivateAtAll|GAM_C_Always|
                          GAM_C_AlwaysActive|GAM_C_TooFar))!=(GAM_C_Active|GAM_C_Activable) ||
        fn_ucStandardGameGetPlatFormType(st)!=1 || st->ucTransparencyZoneMin!=70 ||
        st->ucTransparencyZoneMax!=80 || !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
        !obj->h_CollSet || obj->h_Dynam || !obj->h_3dData || !(m=oso_fade_mind(obj)) ||
        m->p_stReflex || !(c=oso_col_table(m->p_stIntelligence,5)) ||
        m->p_stIntelligence->p_stCurrentSchedule) return 0;
    current=m->p_stIntelligence->p_stCurrentComport;
    if (current==c) {
        if (st->ulCustomBits!=0x1802) return 0;
    } else if ((current!=c+1 && current!=c+2 && current!=c+3) || st->ulCustomBits!=0x9842) return 0;
    if (!t->actor || oso_live_support(seat)!=t->actor || !oso_earth_owned(t) ||
        !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(t->actor))) || m->p_stIntelligence!=t->ai ||
        !(c=oso_col_table(t->ai,9)) || c!=t->table || !oso_ly_link(m,14,60,so) ||
        m->p_stDsgMem->p_cDsgMemBuffer!=t->vars) return 0;
    current=t->ai->p_stCurrentComport;
    return (current==c+1 || current==c+8) && oso_morb_square(so,t->rider.hero)<70.f*70.f;
}

/* Hold the identity, not the physical support, across I8. A death or
 * reconnect between two AI turns must retire a reservation as well. */
static void oso_earth_tick(void)
{
    unsigned i;
    for (i=0;i<3;i++) {
        OsoEarthTrip *t=oso_earth_trips+i;
        if (t->rider.seat && (!oso_director_map_equal(g_stEngineStructure.szLevelName,"Earth_20") ||
            oso_reconnecting() || oso_life_wiped() || !oso_earth_owned(t))) memset(t,0,sizeof *t);
    }
}

static int oso_earth_choose(OsoEarthTrip *t)
{
    unsigned seat;
    memset(&t->rider,0,sizeof t->rider);
    for (seat=1;seat<=4;seat++)
        if (oso_live_support(seat)==t->actor && oso_earth_identity(t,seat,1)) return 1;
    return 0;
}

/* Only an original rider in free flight can still receive the dismount
 * flag cleanup. Never edit a new mount's passenger, even on arrival. */
static int oso_earth_free(OsoEarthTrip *t)
{
    OsoEarthRider *p=&t->rider;
    return p->hero->hFatherDyn==t->world && !oso_rider_linked(p->dyn);
}

static int oso_earth_cleanup(OsoEarthTrip *t)
{
    return oso_earth_owned(t) &&
        (oso_live_support(t->rider.seat)==t->actor || oso_earth_free(t));
}

/* Relocations: 23/1 is Fix Ray; 23/0 is the unrelated F66 template.
 * 28/1..10 = this controller, 110/134/214 = Ray I10/I34/R14.
 * Compare in order through EndTree; uwNodeToSkip is a live engine cache. */
static int oso_earth_shape(OsoEarthTrip *t,AI_tdstNodeInterpret *n,const OsoEarthNode *s,
                           AI_tdstMacro *macros)
{
    tdstEngineObject *main=HIE_fn_hGetSuperObjectObject(t->main);
    AI_tdstMind *m=oso_fade_mind(main);
    AI_tdstComport *c;
    if (!n || !m) return 0;
    for (;;n++,s++) {
        unsigned v=s->arg;
        if (n->ucDepth!=s->depth || n->eType!=s->type) return 0;
        switch (s->type) {
        case 23:
            if (!n->uParam.p_stEngObjValue || (n->uParam.p_stEngObjValue==main)!=(v==1)) return 0;
            break;
        case 28:
            c=v<100 ? t->table : v<200 ? oso_col_table(m->p_stIntelligence,46) :
                                         oso_col_table(m->p_stReflex,16);
            if (!c || n->uParam.pComport!=c+v%100-1) return 0;
            break;
        case 30: case 35:
            if (!n->uParam.lValue) return 0;
            break;
        case 39:
            if (!macros || n->uParam.p_stMacro!=macros+v) return 0;
            break;
        default:
            if ((uint32_t)n->uParam.lValue!=v) return 0;
        }
        if (!s->depth) return 1;
    }
}

static int oso_earth_selector(AI_tdstDsgMem *mem,const OsoEarthProfile *p)
{
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    int ivp=p->family==14;
    if (!mem || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=(ivp ? 16u : 8u) || model->ulSize!=(ivp ? 69u : 50u) ||
        !(v=model->p_stDsgVarInfo) || v->ulOffsetInDsgMem!=(ivp ? 0u : 49u) ||
        v->eDsgVarTypeId!=(ivp ? 5u : 2u) || v->eSaveType ||
        (!ivp && (v[1].ulOffsetInDsgMem || v[1].eDsgVarTypeId!=5 || v[1].eSaveType))) return 0;
    for (i=0;i<2;i++) {
        char *buf=i ? mem->p_cDsgMemBuffer : mem->p_cDsgMemBufferInit;
        int32_t first;
        if (!buf) return 0;
        memcpy(&first,buf,4);
        if (first!=(ivp ? p->mode : p->wait) || (!ivp && buf[49]!=p->mode)) return 0;
    }
    return 1;
}

static const OsoEarthNode *oso_earth_site(int ivp,unsigned behavior,unsigned rule)
{
    if (ivp) {
        switch (behavior) {
        case 2: return rule==1 ? ivp_2_1 : rule==2 ? ivp_2_2 : ivp_2_3;
        case 6: return ivp_6_1;
        case 7: return ivp_7_1;
        case 8: return rule==1 ? ivp_8_1 : ivp_8_2;
        }
    } else {
        switch (behavior) {
        case 2: return sun_2_1;
        case 4: return sun_4_1;
        case 5: return sun_5_1;
        case 6: return sun_6_1;
        case 10: return sun_10_1;
        }
    }
    return NULL;
}

/* Skip only a passenger command or the guarded branch, never the platform
 * reset, drop edge, native Else, or the remainder of the destination macro. */
static AI_tdstNodeInterpret *oso_earth_skip(AI_tdstGetSetParam *value,AI_tdstNodeInterpret *next)
{
    M_Full_GetSetParam_ActionReturn(value,C_ACTION_ENGINE_CONTINUE);
    return next;
}

/* Intell.c, only while the matching original rule is on the stack. NULL
 * delegates to the original evaluator, including the native support test.
 * On empty support return false for precisely Ultra(HierIsSonOfActor(Me)). */
AI_tdstNodeInterpret *oso_earth_eval(AI_tdstNodeInterpret *node,AI_tdstGetSetParam *value)
{
    OsoEarthRun *r=oso_earth_run;
    OsoEarthTrip *t=r->trip;
    OsoEarthRider *p=&t->rider;
    const OsoEarthNode *s=r->site;
    AI_tdstNodeInterpret *n=r->root;
    if (g_ucIsInMacro) {
        if (g_ucIsInMacro!=1 || !r->call || g_p_stTreeMacro!=r->call) return NULL;
        n=r->destination;
        s=ivp_0_1;
    }
    if (s==sun_2_1 || s==sun_5_1 || s==sun_6_1 || s==sun_10_1 || s==sun_4_1) {
        if (node==n+(s==sun_4_1 ? 29 : 1) && !oso_earth_choose(t)) goto absent;
        if (s==sun_5_1 && node==n+6 && (!oso_earth_owned(t) || oso_live_support(p->seat)!=t->actor))
            return oso_earth_skip(value,n+56);
        if (s==sun_4_1) {
            if (node==n+45) {
                if (!oso_earth_owned(t) || oso_live_support(p->seat)!=t->actor)
                    return oso_earth_skip(value,n+103);
                r->detached=1;
            }
            if (node==n+48 || node==n+50 || node==n+55 || node==n+58 || node==n+62 ||
                node==n+67 || node==n+72 || node==n+77 || node==n+82 || node==n+85) {
                if (!r->detached || !oso_earth_identity(t,p->seat,0) || !oso_earth_free(t) ||
                    ((node==n+48 || node==n+82 || node==n+85) &&
                     p->connection!=oso_direct_connection(p->seat)))
                    return oso_earth_skip(value,n+103);
            }
        }
    } else if (s==ivp_6_1 || s==ivp_8_2) {
        int board=s==ivp_6_1;
        if (node==n+(board ? 1 : 2)) {
            if (board ? !oso_earth_choose(t) : !p->seat || oso_live_support(p->seat)!=t->actor)
                goto absent;
        }
        if (node==n+(board ? 8 : 11) && (!oso_earth_owned(t) || oso_live_support(p->seat)!=t->actor))
            return oso_earth_skip(value,n+(board ? 33 : 28));
        if ((board ? node==n+16 || node==n+24 : node==n+19) && !oso_earth_cleanup(t))
            return oso_earth_skip(value,n+(board ? 33 : 28));
    } else if (s==ivp_2_2) {
        if ((node==n || node==n+11 || node==n+16) && !oso_earth_cleanup(t))
            return oso_earth_skip(value,n+21);
        if (node==n+6 && oso_live_support(p->seat)!=t->actor) goto absent;
    } else if (s==ivp_2_3 && node==n+3) {
        if (!oso_earth_owned(t) || oso_live_support(p->seat)!=t->actor || p->vars[502])
            return oso_earth_skip(value,n+12);
    } else if (s==ivp_7_1 && node==n+6) {
        if (!oso_earth_owned(t) || oso_live_support(p->seat)!=t->actor)
            return oso_earth_skip(value,n+9);
    } else if (s==ivp_8_1 && node==n+2 && !p->seat) {
        return oso_earth_skip(value,n+19);
    } else if ((s==ivp_2_1 && node==n+34) || (s==ivp_8_1 && node==n+8) ||
               (s==ivp_0_1 && node==n+35)) {
        if (!oso_earth_cleanup(t)) return oso_earth_skip(value,node+5);
    }
    /* Whole signature was checked at entry. Do not touch Me, F66's
     * template, or any reference outside this exact tree. */
    if ((node->eType==23 || (node->eType==0 && node->uParam.lValue==12)) && p->seat) {
        unsigned i;
        for (i=0;s[i].depth;i++) if (node==n+i &&
            ((s[i].type==23 && s[i].arg==1) || (s[i].type==0 && s[i].arg==12))) {
            M_GetSetParam_p_stEngineObjValue(value)=p->object;
            M_GetSetParam_Type(value)=E_vt_Perso;
            return node+1;
        }
    }
    return NULL;
absent:
    M_Full_GetSetParam_Integer(value,0);
    return node+4;
}

/* 0 native, 1 evaluated, -1 finish this rule. Reserve the exact UIDs
 * before checking their profiles so drift cannot expose literal P1 writes. */
int oso_earth_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                   AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int start)
{
    static const unsigned char rules[]={1,3,3,3,2,1,1,2,1};
    MS_tdxHandleToStandardGame st,primary;
    const OsoEarthProfile *profile=NULL;
    const char *name,*dir,*expected;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstMacro *macros=NULL;
    OsoEarthRun r={0};
    OsoEarthTrip local={0},*t=&local;
    unsigned i,count;
    int ivp;
    if (!actor || oso_seat() || !(st=oso_std(actor)) || st->otObjectPersonalType<21 ||
        st->otObjectPersonalType>72 || (!oso_director_map_equal(g_stEngineStructure.szLevelName,"Earth_20") &&
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Earth_30"))) return 0;
    for (i=0;i<sizeof oso_earth_profiles/sizeof *oso_earth_profiles;i++) {
        const OsoEarthProfile *p=oso_earth_profiles+i;
        if (st->otObjectPersonalType==p->uid-1 && oso_director_map_equal(g_stEngineStructure.szLevelName,p->level)) {
            profile=p;
            break;
        }
    }
    if (!profile || !(dir=getenv("OSO_DIR")) || !*dir) return 0;
    ivp=profile->family==14;
    if (ivp) t=oso_earth_trips+(profile->uid-22);
    count=ivp ? 9 : 10;
    expected=getenv("OSO_EXPECT_MAP");
    if (oso_earth_run || !tree || !ai || ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule ||
        (expected && *expected && !oso_director_map_equal(expected,profile->level)) ||
        !gp_stDynamicWorld || actor->hFatherDyn!=gp_stDynamicWorld || !actor->hGlobalMatrix ||
        st->h_SuperObject!=actor || st->otObjectFamilyType!=profile->family ||
        st->otObjectModelType!=profile->model || fn_ucStandardGameGetPlatFormType(st)!=1 ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(name=fn_szFindPersonalTypeNameOfPersonalType(profile->uid-1)) || strcmp(name,profile->name) ||
        !(m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(actor))) || !m->p_stAIModel ||
        m->p_stIntelligence!=ai || m->p_stReflex || ai->p_stCurrentSchedule ||
        !(c=oso_col_table(ai,count)) || *ai->p_p_stScriptAI!=m->p_stAIModel->p_stScriptAIIntell ||
        !oso_earth_selector(m->p_stDsgMem,profile)) goto reject;
    for (i=0;i<count && ai->p_stCurrentComport!=c+i;i++) {}
    if (i==count || c[i].ucNbRules!=(ivp ? rules[i] : 1u) || !g_ucNRule || g_ucNRule>c[i].ucNbRules ||
        !c[i].p_stRules || c[i].p_stSchedule) goto reject;
    r.rule=g_ucNRule;
    r.behavior=i+1;
    r.root=c[i].p_stRules[r.rule-1].p_stNodeInterpret;
    r.site=oso_earth_site(ivp,r.behavior,r.rule);
    if (!r.site) {
        if (ivp && (i==0 || i==4)) memset(t,0,sizeof *t);
        return 0;
    }
    if (oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu) return -1;
    if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || !g_stEngineStructure.g_hMainActor ||
        !(primary=oso_std(g_stEngineStructure.g_hMainActor)) || primary->otObjectPersonalType ||
        primary->otObjectFamilyType || primary->otObjectModelType || (primary->ucMiscFlags&GAM_C_Always) ||
        primary->h_SuperObject!=g_stEngineStructure.g_hMainActor ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        oso_world_preview.active || oso_life_wiped() || oso_reconnecting() ||
        oso_scene_active() || oso_control_sequence() || !r.root ||
        (!start && r.site!=sun_2_1) || tree!=r.root+(start ? 0 : 6) ||
        (!ivp && i==3 && profile->mode!=1) ||
        (!ivp && (i==4 || i==5 || i==9) && profile->mode!=2)) goto reject;
    if (t->rider.seat && (t->actor!=actor || t->ai!=ai || t->table!=c ||
        t->vars!=m->p_stDsgMem->p_cDsgMemBuffer || !oso_earth_owned(t))) memset(t,0,sizeof *t);
    t->actor=actor;
    t->world=gp_stDynamicWorld;
    t->submap=g_stEngineStructure.lSubMapNumber;
    t->main=g_stEngineStructure.g_hMainActor;
    t->ai=ai;
    t->table=c;
    t->vars=m->p_stDsgMem->p_cDsgMemBuffer;
    r.trip=t;
    if (r.site==ivp_2_1 || r.site==ivp_8_1) {
        AI_tdstListOfMacro *list=m->p_stAIModel->p_stListOfMacro;
        if (!list || list->ucNbMacro!=2 || !(macros=list->p_stMacro) ||
            !macros[1].p_stInitTree || !macros[1].p_stCurrentTree ||
            !(r.destination=macros[1].p_stInitTree->p_stNodeInterpret) ||
            !oso_earth_shape(t,r.destination,ivp_0_1,macros)) goto reject;
        if (r.site==ivp_8_1 && (!macros->p_stInitTree || !macros->p_stCurrentTree ||
            !oso_earth_shape(t,macros->p_stInitTree->p_stNodeInterpret,ivp_0_0,macros))) goto reject;
        r.call=r.root+(r.site==ivp_8_1);
    }
    if (!oso_earth_shape(t,r.root,r.site,macros)) goto reject;
    oso_earth_run=&r;
    oso_earth_running=actor;
    fn_p_stIntelligenceEvalTreeEngine(actor,tree,value);
    oso_earth_running=NULL;
    oso_earth_run=NULL;
    if (r.site==ivp_7_1 || (r.site==ivp_6_1 && ai->p_stCurrentComport!=c+1))
        memset(t,0,sizeof *t);
    return 1;
reject:
    memset(t,0,sizeof *t);
    return -1;
}
#endif
