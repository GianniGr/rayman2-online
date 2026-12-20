/* GameEng.c after the director. PC Seat_10 #19/#20. One native passenger:
 * fixed Ray. The boarding guest can pilot through the native I26/#20 pad. */
#ifndef OSO_SEAT_DEPARTURE_H
#define OSO_SEAT_DEPARTURE_H
#include "oso_actor_io.h"
#include <stdlib.h>

/* PC (tag, depth, operand) spans audited by qa.seat_departure_profiles.
 * -1 Ray, -2 camera, -3 global, -4 Ray R14, -5 Ray I10, -6 release macro.
 * Positive comport operands index the local table, starting at one. */
typedef struct { int type,depth,arg; } OsoDepartureNode;
static const OsoDepartureNode oso_departure_gate[]={
    {0,2,0},{1,3,1},{11,4,3},{1,4,10},{0,5,11},{12,5,1},{23,5,-1},{0,2,8},
    {5,3,0},{12,4,1},{2,3,24},{11,4,8},{4,4,174},{12,5,28},{12,5,1},
    {2,3,11},{2,4,12},{23,5,-2},{11,5,0},{12,4,1},
    {2,3,11},{2,4,12},{23,5,-2},{11,5,1},{12,4,1},
    {2,3,24},{23,4,-1},{4,4,158},{0,5,11},{18,5,17},
    {2,3,11},{2,4,12},{23,5,-1},{11,5,19},{3,4,60},
    {2,3,11},{2,4,12},{23,5,-1},{11,5,8},{12,4,9},
    {4,3,68},{23,4,-1},{28,4,-4},{4,3,67},{23,4,-1},{28,4,-5},
    {2,3,24},{23,4,-1},{4,4,301},{0,5,11},{0,3,1},{11,4,3},{0,3,8},{5,4,1}
};
static const OsoDepartureNode oso_departure_progress[]={
    {4,3,351},{2,4,12},{23,5,-3},{11,5,42},{12,4,1173},{12,4,1}
};
static const OsoDepartureNode oso_departure_start[]={{4,3,69},{28,4,4},{8,0,0}};
static const OsoDepartureNode oso_departure_mount[]={
    {0,1,1},{1,2,75},{12,3,28},{0,1,8},
    {2,2,11},{2,3,12},{23,4,-1},{11,4,8},{12,3,10},
    {2,2,11},{2,3,12},{23,4,-1},{11,4,60},{0,3,11},
    {4,2,68},{23,3,-1},{28,3,-4},{4,2,67},{23,3,-1},{28,3,-5}
};
static const OsoDepartureNode oso_departure_go[]={
    {2,2,24},{11,3,8},{4,3,174},{12,4,29},{12,4,1},{4,2,69},{28,3,2},{8,0,0}
};
static const OsoDepartureNode oso_departure_stop[]={
    {0,1,2},{2,2,24},{11,3,8},{1,3,75},{12,4,31},{0,1,8}
};
static const OsoDepartureNode oso_departure_launch[]={{4,3,69},{28,4,3},{8,0,0}};
static const OsoDepartureNode oso_departure_eject[]={
    {2,2,11},{2,3,12},{23,4,-1},{11,4,8},{12,3,5},
    {2,2,11},{2,3,12},{23,4,-1},{11,4,26},{11,3,5},
    {2,2,11},{2,3,12},{23,4,-1},{11,4,27},{11,3,6},
    {2,2,11},{2,3,12},{23,4,-1},{11,4,28},{11,3,7},{2,2,24},{23,3,-1},{4,3,171}
};
static const OsoDepartureNode oso_departure_release[]={
    {4,2,200},{23,3,-1},{11,3,14},{4,2,67},{23,3,-1},{28,3,-5},
    {4,2,68},{23,3,-1},{28,3,-4},{39,2,-6},{8,0,0}
};
static const OsoDepartureNode oso_departure_unlink[]={
    {2,1,24},{23,2,-1},{4,2,302},{2,1,24},{23,2,-2},{4,2,334},{12,3,0}
};
static const OsoDepartureNode oso_departure_signal[]={{0,1,0},{1,2,75},{12,3,28},{0,1,8}};
static const OsoDepartureNode oso_departure_run[]={
    {0,2,0},{1,3,75},{12,4,29},{0,2,8},{4,3,69},{28,4,2},{8,0,0}
};
static const OsoDepartureNode oso_departure_end[]={{4,3,174},{12,4,31},{12,4,1}};
static const OsoDepartureNode oso_departure_finish[]={{4,3,69},{28,4,3}};

enum { OSO_DEP_IDLE, OSO_DEP_WAIT, OSO_DEP_RIDE, OSO_DEP_AIR, OSO_DEP_REFRESH, OSO_DEP_CRASH, OSO_DEP_EXIT };
/* Even 2746 units at 45 units/s exceeds 3600 steps at 60 Hz. Allow for
 * the 16-unit/s climb, mount and stable landing. Expiry only cancels. */
enum { OSO_DEP_LIMIT=10800, OSO_DEP_CRASH_LIMIT=600 };
extern AI_tdstNodeInterpret *g_p_stTreeMacro;
typedef struct {
    HIE_tdstSuperObject *actor;
    uint64_t lease;
    unsigned long owner,connection;
    unsigned char hp,maximum;
} OsoDepartureGuest;
typedef struct {
    OsoSeats *native;
    uint64_t session,revision,tick;
    HIE_tdstSuperObject *world,*ray,*chair,*support,*camera;
    tdstEngineObject *camera_object;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *rule,*free_link;
    OsoDepartureGuest guests[4];
    unsigned phase,initiator,mask,hero_edge,chair_edge,support_edge,linked,invalid;
    unsigned long frame;
    unsigned long input_frame,seq,impact;
    uint64_t applied;
    unsigned keys,press,armed,delegated,reset_pad,party,crash;
    unsigned piloted,vacant;
    unsigned long resumed;
    unsigned hurt,ride_hp;
    unsigned long exit_tick;
    OsoChairArrival landing;
} OsoDeparture;
static OsoDeparture oso_departure;
static FILE *oso_departure_trace;
static FILE *oso_departure_misses;
/* Interpreter fast path: after FrozenWait and after the actual unlink. */
void *oso_departure_site;

void oso_departure_reset(void)
{
    oso_departure_site=NULL;
    oso_departure=(OsoDeparture){0};
}

static void oso_departure_log(const char *event)
{
    OsoDeparture *s=&oso_departure;
    OsoDepartureGuest *g=s->guests+s->initiator;
    /* The campaign trace has a strict grammar. Keep receipts beside it. */
    if (!oso_departure_trace) {
        const char *trace=getenv("OSO_EVENT_TRACE");
        char path[4096];
        if (!trace || !*trace || strlen(trace)+sizeof ".seat">sizeof path) return;
        snprintf(path,sizeof path,"%s.seat",trace);
        oso_departure_trace=fopen(path,"a");
    }
    if (oso_departure_trace) {
        fprintf(oso_departure_trace,"SEAT10 %lu %s guest=%u owner=%lu lease=%llu socket=%lu fixed=1 mask=%u\n",
                g_stEngineStructure.stEngineTimer.ulTrameNumber,event,s->initiator+1,
                g->owner,(unsigned long long)g->lease,g->connection,s->mask);
        fflush(oso_departure_trace);
    }
}

void oso_departure_close(void)
{
    oso_departure_reset();
    if (oso_departure_trace) fclose(oso_departure_trace);
    oso_departure_trace=NULL;
    if (oso_departure_misses) fclose(oso_departure_misses);
    oso_departure_misses=NULL;
}

/* Only diagnose a fixed-Ray miss at #19. Seat 0 is the common gate.
 * Neither a miss nor an unbound hit is a receipt. Don't retry a query,
 * read a second roster, or inspect operands past a failed guard. */
static int oso_departure_reject(unsigned seat,const char *reason)
{
    if (!oso_departure_misses) {
        const char *trace=getenv("OSO_EVENT_TRACE"), *watch=getenv("OSO_AI_WATCH");
        char path[4096];
        if (!watch || !*watch || !trace || !*trace || strlen(trace)+sizeof ".chair">sizeof path)
            return 0;
        snprintf(path,sizeof path,"%s.chair",trace);
        oso_departure_misses=fopen(path,"a");
    }
    if (oso_departure_misses) {
        fprintf(oso_departure_misses,"MISS19 %lu %u %s\n",
                g_stEngineStructure.stEngineTimer.ulTrameNumber,seat,reason);
        fflush(oso_departure_misses);
    }
    return 0;
}

/* Preserve the first (innermost) failed predicate for this synchronous
 * attempt. Only contact consumes it; later rechecks have their own VETO. */
static const char *oso_departure_reason,*oso_departure_context;
static int oso_departure_failed(const char *reason)
{
    if (!oso_departure_reason) oso_departure_reason=reason;
    else if (!oso_departure_context) oso_departure_context=reason;
    return 0;
}
static void oso_departure_attempt(void)
{
    oso_departure_reason=oso_departure_context=NULL;
}
static int oso_departure_explain(unsigned seat)
{
    char reason[512];
    snprintf(reason,sizeof reason,"%s: %s",oso_departure_context ? oso_departure_context : "guard",
             oso_departure_reason ? oso_departure_reason : "binding");
    return oso_departure_reject(seat,reason);
}
#define OSO_DEP_TEST(expr) ((expr) ? 1 : oso_departure_failed(#expr))
#define OSO_DEP_DENY(expr) do { if (expr) return oso_departure_failed(#expr); } while (0)

static int oso_departure_ready(void)
{
    return OSO_DEP_TEST(gp_stDynamicWorld && oso_visit_started && oso_director_host()) &&
        OSO_DEP_TEST(oso_director_map_equal(g_stEngineStructure.szLevelName,"Seat_10")) &&
        OSO_DEP_TEST(!g_stEngineStructure.g_hNextMainActor && !g_stEngineStructure.xDemoMode) &&
        OSO_DEP_TEST(!oso_cut && !oso_outer && !oso_entry_actor && !oso_final_group) &&
        OSO_DEP_TEST(!oso_control_sequence() && !oso_scene_active() && !oso_life_wiped()) &&
        OSO_DEP_TEST(!oso_reconnecting() && !oso_party_paused()) && OSO_DEP_TEST(!GAM_g_bEngineFrozen) &&
        OSO_DEP_TEST(!GAM_g_bInGameMenu) && OSO_DEP_TEST(oso_world_required()) &&
        OSO_DEP_TEST(!oso_world_preview.active);
}

static AI_tdstMind *oso_departure_mind(HIE_tdstSuperObject *so)
{
    tdstEngineObject *o=HIE_fn_hGetSuperObjectObject(so);
    return o && o->h_Brain ? o->h_Brain->p_stMind : NULL;
}

static AI_tdstComport *oso_departure_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *table;
    return ai && ai->p_p_stScriptAI && (table=*ai->p_p_stScriptAI) &&
        table->ulNbComport==count ? table->p_stComport : NULL;
}

static int oso_departure_fixed(HIE_tdstSuperObject *so,int id,int family,int model)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    return OSO_DEP_TEST(st && st->h_SuperObject==so && st->otObjectPersonalType==id-1) &&
        OSO_DEP_TEST(st->otObjectFamilyType==family && st->otObjectModelType==model) &&
        OSO_DEP_TEST(!(st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll))) &&
        OSO_DEP_TEST(st->ucMiscFlags&GAM_C_Active) && OSO_DEP_TEST(so->hGlobalMatrix) &&
        OSO_DEP_TEST(!(st->ulCustomBits&GAM_C_CustBitNoAI));
}

static int oso_departure_free(HIE_tdstSuperObject *so)
{
    DNM_tdstDynamics *dyn=oso_life_dyn(so);
    return OSO_DEP_TEST(so->hFatherDyn==gp_stDynamicWorld) && OSO_DEP_TEST(!HIE_fn_SO_bIsSuperimposed(so)) &&
        OSO_DEP_TEST(dyn && DNM_M_bDynamicsIsComplexSize(dyn)) && OSO_DEP_TEST(!oso_rider_linked(dyn)) &&
        OSO_DEP_TEST(!DNM_M_bDynamicsIsSwim(dyn)) && OSO_DEP_TEST(!DNM_M_bDynamicsIsHanging(dyn)) &&
        OSO_DEP_TEST(!oso_has_interaction(so));
}

static int oso_departure_ray(OsoDeparture *s)
{
    MS_tdxHandleToStandardGame st;
    OSO_DEP_DENY(s->world!=gp_stDynamicWorld || s->ray!=g_stEngineStructure.g_hMainActor);
    OSO_DEP_DENY(!oso_departure_fixed(s->ray,1,0,0));
    OSO_DEP_DENY(oso_hero_terminal(s->ray) || (oso_campaign_deaths()&1u));
    st=oso_std(s->ray);
    return OSO_DEP_TEST(st->ucHitPoints && st->ucHitPoints<=st->ucHitPointsMax) &&
        OSO_DEP_TEST(!(oso_active_roster()&1u) || ((oso_campaign_live(1)&1u) && oso_player_actor(1)==s->ray));
}

/* Search from the current world, not a remembered controller or DSG address. */
static HIE_tdstSuperObject *oso_departure_find(long id)
{
    HIE_tdstSuperObject *found=NULL,*so;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (st && st->otObjectPersonalType==id-1) {
            if (found || so->hFatherDyn!=gp_stDynamicWorld) return NULL;
            found=so;
        }
    }
    return found;
}

static int oso_departure_nodes(AI_tdstNodeInterpret *n,const OsoDepartureNode *spec,
                               unsigned count,AI_tdstComport *table,void **refs)
{
    for (;count;--count,++n,++spec) {
        int arg=spec->arg;
        if (n->eType!=spec->type || n->ucDepth!=spec->depth) return 0;
        if (arg<0) {
            void *value=spec->type==28 ? (void *)n->uParam.pComport :
                        spec->type==39 ? (void *)n->uParam.p_stMacro : (void *)n->uParam.p_stEngObjValue;
            if (!refs[-arg] || value!=refs[-arg]) return 0;
        } else if (spec->type==28) {
            if (n->uParam.pComport!=table+arg-1) return 0;
        } else if (n->uParam.lValue!=arg) return 0;
    }
    return 1;
}

/* GAM/Objinit.c and Initeng.c: the PC Fix table stores engine objects,
 * not SuperObjects. Seat_10.gpt slot 1 is StdCamer. The viewport and the
 * dynamic world's immediate children are not authoritative for this slot. */
#if defined(WIN64)
typedef unsigned __int64 OsoDepartureFixAddress;
#else
typedef unsigned long OsoDepartureFixAddress;
#endif
extern unsigned long GAM_PC_g_ulNbFixObject;
extern OsoDepartureFixAddress GAM_PC_g_a_ulFixObject[21];

/* Resolve the two controller scripts and relocated fixed operands twice,
 * including the current AND initial Perso wrapper in #19 DSG8. */
static int oso_departure_profile(OsoDeparture *s,void *next,int bind)
{
    AI_tdstMind *cm,*sm,*rm;
    AI_tdstComport *c,*b,*ri,*rr;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *f;
    AI_tdstNodeInterpret *gate,*mount,*stop,*launch,*signal,*run,*unlink;
    AI_tdstMacro *macro;
    HIE_tdstSuperObject *support,*camera,*global;
    MS_tdxHandleToStandardGame camera_std;
    tdstEngineObject *camera_object;
    const char *name;
    void *refs[7]={0};
    OSO_DEP_DENY(!oso_departure_ready());
    OSO_DEP_DENY(!oso_departure_ray(s));
    OSO_DEP_DENY(!oso_departure_free(s->ray));
    OSO_DEP_DENY(!oso_reflex(s->ray,4));
    OSO_DEP_DENY(g_ucNRule!=2 || g_ucIsInMacro || ucIsInSchedule);
    OSO_DEP_DENY(oso_departure_find(19)!=s->chair);
    OSO_DEP_DENY(!oso_departure_fixed(s->chair,19,13,18));
    OSO_DEP_DENY(!(support=oso_departure_find(20)));
    OSO_DEP_DENY(!oso_departure_fixed(support,20,13,19));
    OSO_DEP_DENY(!(name=fn_szFindPersonalTypeNameOfPersonalType(18)) || strcmp(name,"VIM_YLT_SiegeRusse_I2"));
    OSO_DEP_DENY(!(name=fn_szFindPersonalTypeNameOfPersonalType(19)) || strcmp(name,"VIM_BNT_SupportDuSiege_I1"));
    OSO_DEP_DENY((oso_std(support)->ulCustomBits & (15ul<<27)));
    OSO_DEP_DENY(!(cm=oso_departure_mind(s->chair)) || cm->p_stIntelligence!=g_p_stIntelligence);
    OSO_DEP_DENY(!(sm=oso_departure_mind(support)) || !(rm=oso_departure_mind(s->ray)));
    OSO_DEP_DENY(!(ri=oso_departure_table(rm->p_stIntelligence,46)));
    OSO_DEP_DENY(!(rr=oso_departure_table(rm->p_stReflex,16)));
    OSO_DEP_DENY((rm->p_stIntelligence->p_stCurrentComport!=ri+1 &&
                  rm->p_stIntelligence->p_stCurrentComport!=ri+41));
    OSO_DEP_DENY(!(c=oso_departure_table(cm->p_stIntelligence,5)));
    OSO_DEP_DENY(!(b=oso_departure_table(sm->p_stIntelligence,3)));
    OSO_DEP_DENY(cm->p_stIntelligence->p_stCurrentComport!=c);
    OSO_DEP_DENY(sm->p_stIntelligence->p_stCurrentComport!=b);
    OSO_DEP_DENY(c[0].ucNbRules!=2 || c[1].ucNbRules!=8 || c[2].ucNbRules!=1 ||
                 c[3].ucNbRules!=1 || c[4].ucNbRules!=1);
    OSO_DEP_DENY(b[0].ucNbRules!=1 || b[1].ucNbRules!=4 || b[2].ucNbRules);
    OSO_DEP_DENY(!c[0].p_stRules || !c[1].p_stRules || !c[2].p_stRules || !c[3].p_stRules ||
                 !b[0].p_stRules || !b[1].p_stRules);
    OSO_DEP_DENY(!(gate=c[0].p_stRules[1].p_stNodeInterpret) || next!=gate+40);
    OSO_DEP_DENY(!(mount=c[3].p_stRules[0].p_stNodeInterpret) ||
                 !(stop=c[1].p_stRules[0].p_stNodeInterpret) ||
                 !(launch=c[2].p_stRules[0].p_stNodeInterpret) ||
                 !(signal=b[0].p_stRules[0].p_stNodeInterpret) ||
                 !(run=b[1].p_stRules[0].p_stNodeInterpret));
    OSO_DEP_DENY(!(mem=cm->p_stDsgMem) || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar));
    OSO_DEP_DENY(vars->ulSize!=102 || vars->ucNbDsgVar!=17 || !(f=vars->p_stDsgVarInfo));
    OSO_DEP_DENY(f[3].ulOffsetInDsgMem!=101 || f[3].eDsgVarTypeId || f[3].eSaveType);
    OSO_DEP_DENY(f[8].ulOffsetInDsgMem!=24 || f[8].eDsgVarTypeId!=9 || f[8].eSaveType);
    for (int i=0;i<2;++i) {
        const char *buf=i ? mem->p_cDsgMemBuffer : mem->p_cDsgMemBufferInit;
        if (!buf || buf[101]) return oso_departure_failed(i ? "current DSG3" : "initial DSG3");
        if (memcmp(buf+24,&support,sizeof support))
            return oso_departure_failed(i ? "current DSG8" : "initial DSG8");
    }
    camera=g_stEngineStructure.h_StdCamCaracter;
    OSO_DEP_DENY(!camera);
    OSO_DEP_DENY(!(camera_std=oso_std(camera)) || camera_std->h_SuperObject!=camera);
    OSO_DEP_DENY(camera_std->otObjectPersonalType!=1 || camera_std->otObjectFamilyType!=1 ||
                 camera_std->otObjectModelType!=1 || (camera_std->ucMiscFlags&GAM_C_Always));
    camera_object=HIE_fn_hGetSuperObjectObject(camera);
    OSO_DEP_DENY(!camera_object || !camera_object->h_Cineinfo);
    OSO_DEP_DENY(GAM_PC_g_ulNbFixObject!=10 || GAM_PC_g_a_ulFixObject[1]!=(uintptr_t)camera_object);
    OSO_DEP_DENY(!bind && (s->camera!=camera || s->camera_object!=camera_object));
    global=oso_credit_world();
    OSO_DEP_DENY(!global);
    OSO_DEP_DENY(launch[46].eType!=39 || !(macro=launch[46].uParam.p_stMacro) ||
                 !macro->p_stInitTree || !(unlink=macro->p_stInitTree->p_stNodeInterpret));
    refs[1]=HIE_fn_hGetSuperObjectObject(s->ray);
    refs[2]=camera_object;
    refs[3]=HIE_fn_hGetSuperObjectObject(global);
    refs[4]=rr+13; refs[5]=ri+9; refs[6]=macro;
#define OSO_DEP_MATCH(at,table,key) (oso_departure_nodes(at,oso_departure_##key, \
    sizeof oso_departure_##key/sizeof(OsoDepartureNode),table,refs) || oso_departure_failed("span " #key))
    if (!OSO_DEP_MATCH(gate+33,c,gate) || !OSO_DEP_MATCH(gate+88,c,progress) ||
        !OSO_DEP_MATCH(gate+124,c,start) || !OSO_DEP_MATCH(mount+10,c,mount) ||
        !OSO_DEP_MATCH(mount+39,c,go) || !OSO_DEP_MATCH(stop,c,stop) ||
        !OSO_DEP_MATCH(stop+17,c,launch) || !OSO_DEP_MATCH(launch+5,c,eject) ||
        !OSO_DEP_MATCH(launch+37,c,release) || !OSO_DEP_MATCH(unlink,c,unlink) ||
        !OSO_DEP_MATCH(signal,b,signal) || !OSO_DEP_MATCH(signal+63,b,run) ||
        !OSO_DEP_MATCH(run+106,b,end) || !OSO_DEP_MATCH(run+119,b,finish)) return 0;
#undef OSO_DEP_MATCH
    if (bind) {
        s->camera=camera; s->camera_object=camera_object;
        s->support=support; s->ai=cm->p_stIntelligence; s->rule=gate; s->free_link=unlink;
    }
    return s->support==support && s->ai==cm->p_stIntelligence && s->rule==gate && s->free_link==unlink;
}

static int oso_departure_guest(OsoDeparture *s,unsigned i,int bind)
{
    OsoDepartureGuest *g=s->guests+i;
    HIE_tdstSuperObject *so=oso_player_actor(i+1);
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind;
    unsigned long id;
    unsigned long owner=oso_owner_id(i);
    uint64_t lease=oso_actor_generation(i+1);
    OSO_DEP_DENY(!so || so==s->ray || !owner || !lease);
    OSO_DEP_DENY(!(oso_campaign_live(1)&(1u<<i)));
    OSO_DEP_DENY(!s->native || s->native->slot[i].actor!=so || s->native->slot[i].lease!=lease);
    OSO_DEP_DENY(!(st=oso_std(so)) || st->h_SuperObject!=so || st->otObjectPersonalType<C_AlwaysObjectType);
    OSO_DEP_DENY(!(st->ucMiscFlags&GAM_C_Always));
    OSO_DEP_DENY((st->ulCustomBits&GAM_C_CustBitNoAI));
    OSO_DEP_DENY(st->ucHitPoints>st->ucHitPointsMax);
    OSO_DEP_DENY(!oso_departure_free(so));
    OSO_DEP_DENY(!(mind=oso_departure_mind(so)) || mind==oso_departure_mind(s->ray));
    OSO_DEP_DENY(!oso_departure_table(mind->p_stIntelligence,46));
    OSO_DEP_DENY(!oso_comport_id(*mind->p_stIntelligence->p_p_stScriptAI,mind->p_stIntelligence->p_stCurrentComport,&id) ||
                 !id);
    OSO_DEP_DENY(!oso_departure_table(mind->p_stReflex,16));
    OSO_DEP_DENY(!oso_comport_id(*mind->p_stReflex->p_p_stScriptAI,mind->p_stReflex->p_stCurrentComport,&id) ||
                 !id || id==14);
    for (unsigned j=0;j<4;j++) if (i!=j && (so==oso_player_actor(j+1) ||
            owner==oso_owner_id(j) || lease==oso_actor_generation(j+1))) return oso_departure_failed("alias");
    if (bind) { g->actor=so; g->lease=lease; g->owner=owner; }
    return g->actor==so && g->lease==lease && g->owner==owner;
}
#undef OSO_DEP_DENY
#undef OSO_DEP_TEST

extern ACP_tdxBool __cdecl fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(
    HIE_tdstSuperObject *,unsigned char,unsigned char,HIE_tdstSuperObject *);

/* Cond.c, only AFTER the unmodified fixed-Ray test missed. No redirection
 * of any PersoRef, including later occurrences in the very same rule. */
int oso_departure_contact(void *actor,void *body,void *target,unsigned channel,void *next)
{
    OsoDeparture *s=&oso_departure;
    MS_tdxHandleToStandardGame st;
    if (!actor || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Seat_10") ||
        !(st=oso_std(actor)) || st->otObjectPersonalType!=18) return 0;
    if (actor!=body) return oso_departure_reject(0,"body");
    if (!s->native) return oso_departure_reject(0,"unprepared");
    if (target!=s->ray) return oso_departure_reject(0,"target");
    if (channel!=1) return oso_departure_reject(0,"channel");
    if (s->phase) return oso_departure_reject(0,"phase");
    if (s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber)
        return oso_departure_reject(0,"frame");
    if (s->tick!=s->native->tick) return oso_departure_reject(0,"batch");
    s->chair=actor;
    oso_departure_attempt();
    if (!oso_departure_profile(s,next,1)) return oso_departure_explain(0);
    for (unsigned i=1;i<4;i++) {
        if (!(s->mask&(1u<<i))) { oso_departure_reject(i+1,"mask"); continue; }
        if (oso_fresh_clones()&(1u<<i)) { oso_departure_reject(i+1,"fresh"); continue; }
        oso_departure_attempt();
        if (!oso_departure_guest(s,i,1)) { oso_departure_explain(i+1); continue; }
        if (!fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(s->chair,0,1,s->guests[i].actor)) {
            oso_departure_reject(i+1,"native-miss");
            continue;
        }
        if (!(s->guests[i].connection=oso_direct_connection(i+1)))
            return oso_departure_reject(i+1,"native-hit-unbound");
        s->initiator=i;
        s->phase=OSO_DEP_WAIT;
        oso_departure_site=s->rule+43;
        oso_departure_log("CONTACT");
        return 1;
    }
    return 0;
}

static int oso_departure_current(OsoDeparture *s)
{
    return !s->invalid && oso_departure_ready() && oso_departure_ray(s) &&
        s->native && s->native->hero==s->ray && s->native->local==1 &&
        s->native->session==s->session && s->native->revision==s->revision &&
        oso_departure_guest(s,s->initiator,0);
}

static int oso_departure_link(OsoDeparture *s)
{
    DNM_tdstDynamics *dyn=oso_life_dyn(s->ray);
    return s->hero_edge>=2 && oso_departure_find(19)==s->chair && oso_departure_find(20)==s->support &&
        oso_departure_fixed(s->chair,19,13,18) && oso_departure_fixed(s->support,20,13,19) &&
        (oso_std(s->support)->ulCustomBits&(1ul<<27)) && s->ray->hFatherDyn==s->chair &&
        dyn && DNM_M_bDynamicsIsComplexSize(dyn) && DNM_M_hDynamicsGetPlatformSO(dyn)==s->chair &&
        DNM_M_bDynamicsIsLockPlatform(dyn);
}

/* The pilot is still physically staged. Read the one mailbox poll only
 * after a complete batch; never put the pilot's keys on the clone. Require
 * a new neutral sample after boarding, a missed batch or invalid input. */
void oso_departure_inputs(const OsoSeatFrame *f,const OsoInputAge inputs[4])
{
    OsoDeparture *s=&oso_departure;
    unsigned i=s->initiator;
    const OsoInputAge *a;
    if (s->phase!=OSO_DEP_RIDE || !s->linked || s->applied==s->tick) return;
    if (s->applied+1!=s->tick) { s->armed=0; s->reset_pad=1; }
    s->press=0;
    if (!f || !inputs || !s->native || s->tick!=s->native->tick || f->tick!=s->tick ||
        f->session!=s->session || f->revision!=s->revision || f->lease[i]!=s->guests[i].lease ||
        !(f->occupied&~f->dead&~f->ready&s->mask&(1u<<i)) || s->native->slot[i].current ||
        (oso_fresh_clones()&s->mask) || !oso_departure_current(s)) goto invalid;
    a=inputs+i;
    if (!a->valid || !a->seen || !a->sampled || !a->seq || a->age>=15 ||
        (a->seq!=s->seq && a->age) ||
        a->generation!=s->guests[i].connection || a->raw!=f->keys[i] ||
        a->seq<s->seq || (a->seq==s->seq && a->raw!=s->keys)) goto invalid;
    if (!s->armed && (a->seq==s->seq || a->age || a->raw)) {
        s->seq=a->seq; s->keys=a->raw;
        goto invalid;
    }
    s->press=!!(a->raw&~s->keys&32u);
    /* A neutral boarding guest leaves native P1 in control. A fresh
     * steering/shot edge IN the ride claims this trip, never an approach
     * key or a fallback to another driver on release or packet expiry. */
    if (s->hero_edge==8 && s->chair_edge==2 && s->support_edge==1 &&
        (a->raw&~s->keys&44u)) s->delegated=1;
    s->seq=a->seq;
    s->keys=a->raw;
    s->armed=1;
    s->applied=s->tick;
    return;
invalid:
    s->armed=0;
    s->reset_pad=1;
}

/* Fix I26r1 Space (entry 11) and camera::ReadAnalogJoystick, then
 * #20 I2r3 FieldPadHorizontalAxis at BOTH the test and the multiplier. */
static int oso_departure_readers(OsoDeparture *s)
{
    AI_tdstMind *r=oso_departure_mind(s->ray),*b=oso_departure_mind(s->support);
    AI_tdstComport *ri,*bi;
    AI_tdstNodeInterpret *pilot,*bank;
    if (!r || !b || !s->camera || g_stEngineStructure.h_StdCamCaracter!=s->camera ||
        HIE_fn_hGetSuperObjectObject(s->camera)!=s->camera_object ||
        !(ri=oso_departure_table(r->p_stIntelligence,46)) ||
        !(bi=oso_departure_table(b->p_stIntelligence,3)) || !oso_reflex(s->ray,12) ||
        r->p_stIntelligence->p_stCurrentComport!=ri+25 || b->p_stIntelligence->p_stCurrentComport!=bi+1 ||
        ri[25].ucNbRules!=1 || !ri[25].p_stRules || bi[1].ucNbRules!=4 || !bi[1].p_stRules ||
        !(pilot=ri[25].p_stRules[0].p_stNodeInterpret) || !(bank=bi[1].p_stRules[2].p_stNodeInterpret))
        return 0;
#ifdef GAM_C_uwProcedureRumble
    /* PC RumbleSites.h: I26r1 may start with Rumble(40,1,0). The
     * delegated pad must still resolve both readers after a hit. */
    if (pilot[0].eType==4 && pilot[0].ucDepth==1 && pilot[0].uId.eProcedureId==GAM_C_uwProcedureRumble &&
        pilot[1].eType==12 && pilot[1].ucDepth==2 && pilot[1].uParam.lValue==40 &&
        pilot[2].eType==12 && pilot[2].ucDepth==2 && pilot[2].uParam.lValue==1 &&
        pilot[3].eType==12 && pilot[3].ucDepth==2 && !pilot[3].uParam.lValue) pilot+=4;
#endif
    return pilot[1].eType==1 && pilot[1].uParam.lValue==45 && pilot[2].eType==14 &&
        pilot[2].ucDepth==3 && pilot[35].eType==2 && pilot[35].uParam.lValue==24 &&
        IPT_g_hInputStructure.d_stEntryElementArray && IPT_g_hInputStructure.ulNumberOfEntryElement>11 &&
        pilot[2].uId.hInputAction==IPT_g_hInputStructure.d_stEntryElementArray+11 &&
        oso_bound_key(pilot[2].uId.hInputAction)==32 && pilot[36].eType==23 &&
        pilot[36].uParam.p_stEngObjValue==s->camera_object &&
        pilot[37].eType==4 && pilot[37].uParam.lValue==346 &&
        bank[86].eType==9 && bank[86].uParam.lValue==12 &&
        bank[93].eType==9 && bank[93].uParam.lValue==12;
}

/* Zero preserves ordinary native input. One is an isolated neutral pad.
 * The support consumes the saved axis, never a second set of buttons. */
unsigned oso_departure_route(void *actor,unsigned *keys,unsigned *press,unsigned *reset)
{
    OsoDeparture *s=&oso_departure;
    unsigned i=s->initiator;
    if (s->phase!=OSO_DEP_RIDE || !s->linked || s->chair_edge!=2 || s->hero_edge!=8 ||
        s->support_edge>1 || (actor!=s->ray && actor!=s->support)) return 0;
    if (!s->delegated) {
        OsoDepartureGuest *p=s->guests;
        if ((s->party&1u) && oso_departure_current(s) && s->tick==s->native->tick &&
            s->input_frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            p->actor==oso_player_actor(1) &&
            p->owner && p->owner==oso_owner_id(0) && p->lease && p->lease==oso_actor_generation(1) &&
            p->connection && p->connection==oso_direct_connection(1)) return 0;
    }
    *keys=*press=0;
    *reset=1;
    if (!s->delegated || !s->support_edge) return 1; /* no driver or #20 still entering I2 */
    if (!s->armed || s->applied!=s->tick || s->input_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_departure_current(s) || s->tick!=s->native->tick ||
        (oso_fresh_clones()&s->mask) || !oso_departure_link(s) || !oso_departure_readers(s) ||
        s->guests[i].connection!=oso_direct_connection(i+1)) {
        s->armed=0;
        s->reset_pad=1;
        return 1;
    }
    *reset=s->reset_pad;
    s->reset_pad=0;
    if (actor==s->ray) {
        *keys=s->keys&44u;
        *press=s->press;
        if ((*keys&12u) || *press) s->piloted=1;
        s->press=0;
    }
    return i+1;
}

/* #19 I1r2 FrozenWait(1) suspends the rule. The interpreter removes the
 * completed wait from its action table BEFORE evaluating node 43. Veto
 * here, before #20 bit 28 or any other boarding effect, never mid-write. */
int oso_departure_step(void *actor,void *node)
{
    OsoDeparture *s=&oso_departure;
    unsigned i=s->initiator;
    if (!node || node!=oso_departure_site) return 1;
    if (s->phase==OSO_DEP_WAIT) {
        if (actor!=s->chair || !oso_departure_current(s) || s->tick!=s->native->tick ||
            s->frame+1!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
            !oso_departure_profile(s,s->rule+40,0) || (oso_fresh_clones()&(1u<<i)) ||
            s->guests[i].connection!=oso_direct_connection(i+1) ||
            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(s->chair,0,1,s->guests[i].actor)) {
            oso_departure_log("VETO");
            oso_departure_reset();
            return 0;
        }
        for (unsigned j=1;j<4;j++) if (j!=i && (s->mask&(1u<<j)) &&
            ((oso_fresh_clones()&(1u<<j)) || !oso_departure_guest(s,j,1) ||
             !(s->guests[j].connection=oso_direct_connection(j+1)))) s->mask&=~(1u<<j);
        s->party=oso_active_roster();
        /* The fixed actor retains its local lease even with an empty
         * seat. This identifies the template, never a player or driver. */
        s->vacant=!(s->party&1u);
        s->guests[0].actor=s->ray;
        s->guests[0].lease=s->native->localLease;
        s->guests[0].owner=oso_owner_id(0);
        if (!s->vacant) s->guests[0].connection=oso_direct_connection(1);
        s->phase=OSO_DEP_RIDE;
        s->reset_pad=1;
        oso_departure_site=s->free_link+3;
        oso_departure_log("COMMIT");
    } else {
        /* Success macro only. The damage macro also frees Ray's platform. */
        if (actor!=s->chair || g_p_stIntelligence!=s->ai || g_ucNRule!=1 ||
            g_ucIsInMacro!=1 || ucIsInSchedule || s->phase!=OSO_DEP_RIDE ||
            !s->linked || s->chair_edge!=3 || s->support_edge!=2 || s->hero_edge!=10 ||
            !oso_departure_current(s) || !oso_departure_free(s->ray)) s->invalid=1;
        else {
            s->phase=OSO_DEP_AIR;
            oso_departure_log("UNLINK");
        }
        oso_departure_site=NULL;
    }
    return 1;
}

/* Independent native edge streams: a traversal may run the passenger in
 * the same step or the next. No assumed travel duration or frame of impact. */
typedef struct { int reflex; unsigned from,to; } OsoDepartureEdge;
static const OsoDepartureEdge oso_departure_path[]={
    {1,4,14},{0,2,10},{0,10,11},{1,14,2},
    {1,2,14},{0,11,10},{0,10,26},{1,14,12},
    {0,26,10},{1,12,14},{0,10,4},{1,14,5},{0,4,27},
    {0,27,3},{1,5,3},{0,3,41},{1,3,1},{0,41,2},{1,1,4}
};
enum { OSO_DEP_LANDED=sizeof oso_departure_path/sizeof *oso_departure_path };

/* #19 I2r2: IfNot CollideWithNothing -> fixed Ray collider 52 ->
 * damage macro. The same macro is reachable from a different HP test:
 * require the actual caller, and both of its final controller edges. */
static int oso_departure_damage(OsoDeparture *s)
{
    static const OsoDepartureNode caller[]={
        {0,1,1},{1,2,29},{0,1,8},{2,2,24},{23,3,-1},{4,3,232},{12,4,255},{12,4,52}
    };
    static const OsoDepartureNode free_ray[]={{2,1,24},{23,2,-1},{4,2,302}};
    static const OsoDepartureNode stop_support[]={{4,1,67},{11,2,8},{28,2,3}};
    static const OsoDepartureNode crash[]={{4,1,69},{28,2,5}};
    void *refs[]={NULL,HIE_fn_hGetSuperObjectObject(s->ray)};
    AI_tdstComport *c=oso_departure_table(s->ai,5),*b;
    AI_tdstMind *m=oso_departure_mind(s->support);
    AI_tdstNodeInterpret *n,*d;
    AI_tdstMacro *macro;
    if (!c || !m || !(b=oso_departure_table(m->p_stIntelligence,3)) ||
        !oso_std(s->support) || (oso_std(s->support)->ulCustomBits&(1ul<<30)) ||
        !s->linked || s->hero_edge!=8 || s->chair_edge!=2 ||
        g_p_stIntelligence!=s->ai || g_ucNRule!=2 || g_ucIsInMacro!=1 || ucIsInSchedule ||
        c[1].ucNbRules!=8 || !c[1].p_stRules || !(n=c[1].p_stRules[1].p_stNodeInterpret) ||
        g_p_stTreeMacro!=n+8 || n[8].eType!=39 || n[8].ucDepth!=2 || n[9].eType!=8 ||
        !(macro=n[8].uParam.p_stMacro) ||
        !macro->p_stInitTree || !(d=macro->p_stInitTree->p_stNodeInterpret) || d==s->free_link)
        return 0;
    return oso_departure_nodes(n,caller,8,c,refs) && oso_departure_nodes(d,free_ray,3,c,refs) &&
        oso_departure_nodes(d+39,stop_support,3,b,refs) && oso_departure_nodes(d+42,crash,2,c,refs) &&
        d[44].eType==8;
}

/* A crash always requires the original party. For the live guest-piloted
 * trip only, P1 can leave while the original fixed actor keeps riding.
 * The entire staged guest roster must still be present and unchanged. */
static int oso_departure_identities(OsoDeparture *s,int riding)
{
    unsigned party=s->party;
    unsigned long resumed=0;
    if (riding && s->piloted && s->delegated) {
        OsoDepartureGuest *p=s->guests;
        if (!s->native || !p->lease || p->lease!=s->native->localLease ||
            s->native->slot[0].actor!=s->ray || s->native->slot[0].lease!=p->lease) return 0;
        if (s->vacant) {
            if (oso_player_actor(1) || oso_actor_generation(1) ||
                (oso_owner_id(0) && oso_owner_id(0)!=p->owner)) return 0;
            party&=~1u;
        } else if (s->resumed) {
            party|=1u;
            resumed=s->resumed;
        }
    }
    if (s->invalid || !s->world || s->world!=gp_stDynamicWorld ||
        s->ray!=g_stEngineStructure.g_hMainActor || !oso_departure_fixed(s->ray,1,0,0) ||
        !s->native || s->native->hero!=s->ray || s->native->local!=1 ||
        s->native->session!=s->session || s->native->revision!=s->revision ||
        s->native->tick!=s->tick || party!=oso_active_roster() || (party&14u)!=s->mask ||
        (s->phase==OSO_DEP_CRASH &&
         g_stEngineStructure.stEngineTimer.ulTrameNumber-s->impact>OSO_DEP_CRASH_LIMIT) ||
        !(s->mask&(1u<<s->initiator)) || (party&oso_campaign_deaths()) ||
        (party&oso_fresh_clones()) || (party&oso_combat_roster())!=party) return 0;
    for (unsigned i=0;i<4;i++) if (party&(1u<<i)) {
        OsoDepartureGuest *g=s->guests+i;
        unsigned long socket=!i && resumed ? resumed : g->connection;
        if (!g->actor || g->actor!=oso_player_actor(i+1) || !g->lease ||
            g->lease!=oso_actor_generation(i+1) || !g->owner || g->owner!=oso_owner_id(i) ||
            !socket || socket!=oso_direct_connection(i+1) ||
            (i && !oso_departure_guest(s,i,0))) return 0;
    }
    return 1;
}

static int oso_departure_party(OsoDeparture *s)
{
    return oso_departure_ready() && oso_departure_identities(s,0);
}

/* R12r1 macro at node 7 changes BOTH behaviors, then I15r1's DSG9=21
 * branch returns to the chair for DSG68<50. Only the complete same-step
 * excursion with actual HP loss can resume. Never advance the launch path. */
static int oso_departure_hurt(OsoDeparture *s,AI_tdstMind *m,int reflex,unsigned from,unsigned to)
{
    static const OsoDepartureEdge path[]={{0,26,15},{1,12,14},{0,15,26},{1,14,12}};
    static const OsoDepartureNode hit[]={
        {0,1,2},{1,2,66},{0,1,8},{0,2,1},{1,3,0},{11,4,78},{1,4,6},{3,5,205},
        {12,5,50},{0,2,8},{2,3,11},{11,4,78},{12,4,1},{4,3,71},{28,4,-1},{28,4,-2},{8,0,0}
    };
    static const OsoDepartureNode resume[]={
        {0,1,0},{1,2,4},{11,3,9},{12,3,21},{0,1,8},{2,2,24},{11,3,60},{4,3,174},
        {12,4,28},{12,4,1},{0,2,0},{1,3,6},{11,4,68},{12,4,50},{0,2,8},
        {4,3,71},{28,4,-3},{28,4,-4}
    };
    const OsoDepartureEdge *e=path+s->hurt;
    AI_tdstComport *ri=oso_departure_table(m->p_stIntelligence,46);
    AI_tdstComport *rr=oso_departure_table(m->p_stReflex,16);
    AI_tdstNodeInterpret *caller,*body;
    AI_tdstMacro *macro;
    void *refs[5]={NULL};
    if (s->hurt>=4 || reflex!=e->reflex || from!=e->from || to!=e->to ||
        !ri || !rr || g_ucNRule!=1 || ucIsInSchedule || s->chair_edge!=2 || s->support_edge!=1 ||
        s->input_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !s->linked || !oso_departure_link(s) || !oso_departure_ready() || !oso_departure_identities(s,1) ||
        (oso_std(s->support)->ulCustomBits&(1ul<<30))) return 0;
    refs[1]=ri+14; refs[2]=rr+13; refs[3]=ri+25; refs[4]=rr+11;
    if (s->hurt<2) {
        if (g_p_stIntelligence!=m->p_stReflex || g_ucIsInMacro!=1 ||
            rr[11].ucNbRules!=1 || !rr[11].p_stRules || !(caller=rr[11].p_stRules[0].p_stNodeInterpret) ||
            g_p_stTreeMacro!=caller+7 || caller[7].eType!=39 || caller[7].ucDepth!=1 ||
            !(macro=caller[7].uParam.p_stMacro) || !macro->p_stInitTree ||
            !(body=macro->p_stInitTree->p_stNodeInterpret) ||
            !oso_departure_nodes(body,hit,17,ri,refs)) return 0;
    } else if (g_p_stIntelligence!=m->p_stIntelligence || g_ucIsInMacro ||
               ri[14].ucNbRules!=1 || !ri[14].p_stRules || !(body=ri[14].p_stRules[0].p_stNodeInterpret) ||
               !oso_departure_nodes(body+183,resume,18,ri,refs)) return 0;
    if (++s->hurt==4) {
        unsigned hp=oso_std(s->ray)->ucHitPoints;
        if (!hp || hp>=s->ride_hp || !oso_departure_current(s)) return 0;
        s->ride_hp=hp;
        s->hurt=0;
    }
    return 1;
}

#ifdef OSO_DEATH_HEALTH
/* Only while the tracked chair is running. An occupied P1 keeps native
 * priority. Otherwise the boarding guest must have actually routed input;
 * a held identity, a neutral approach or a mailbox claim is insufficient. */
static unsigned oso_departure_seat(void)
{
    OsoDeparture *s=&oso_departure;
    if (s->phase!=OSO_DEP_RIDE && s->phase!=OSO_DEP_EXIT) return 0;
    return oso_active_roster()&1u ? 1u : s->initiator+1;
}

static int oso_departure_passenger(HIE_tdstSuperObject *primary)
{
    OsoDeparture *s=&oso_departure;
    AI_tdstMind *m;
    AI_tdstComport *ri;
    HIE_tdstSuperObject *child;
    if (primary!=s->ray || !s->linked || s->hurt ||
        s->hero_edge!=8 || s->chair_edge!=2 || s->support_edge!=1 ||
        (s->phase==OSO_DEP_RIDE && s->input_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber) ||
        (!(oso_active_roster()&1u) && (!s->vacant || !s->piloted || !s->delegated ||
            !s->armed || s->applied!=s->tick)) ||
        !oso_departure_identities(s,1) || !oso_departure_ray(s) || !oso_departure_link(s) ||
        (oso_std(s->support)->ulCustomBits&(1ul<<30)) ||
        GAM_PC_g_ulNbFixObject!=10 ||
        GAM_PC_g_a_ulFixObject[0]!=(uintptr_t)HIE_fn_hGetSuperObjectObject(s->ray) ||
        !(m=oso_departure_mind(s->ray)) || !(ri=oso_departure_table(m->p_stIntelligence,46)) ||
        m->p_stIntelligence->p_stCurrentComport!=ri+25 || !oso_reflex(s->ray,12)) return 0;
    for (child=s->chair->hFirstElementDyn;child;child=child->hNextBrotherDyn)
        if (child==s->ray) return 1;
    return 0;
}

/* #42 requests seat_11 while #1 is still #19's passenger. Only the
 * consumed, successful direct pin and the real ChangeMap return can arm
 * this read-only exception. Recheck the live hierarchy again at capture. */
static int oso_departure_mounted(OsoDeparture *s)
{
    OsoDirectPin *d=&oso_direct;
    unsigned seat=oso_departure_seat();
    OsoDepartureGuest *driver;
    if (!seat || seat>4) return 0;
    driver=s->guests+seat-1;
    if (g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Seat_10") ||
        !oso_director_map_equal(g_stEngineStructure.szNextLevelName,"seat_11") ||
        g_stEngineStructure.ucPreviousLevel!=40 || g_stEngineStructure.ucExitIdToQuitPrevLevel!=1 ||
        g_stEngineStructure.g_hNextMainActor || oso_seat() || !oso_visit_started ||
        d->profile!=oso_direct_profiles || d->stage || oso_direct_controller || !d->resumed ||
        !d->saved || d->refs!=3 || d->seat!=seat || d->frame!=s->input_frame ||
        d->root!=s->world || d->primary!=s->ray || d->hero!=s->ray ||
        d->owner!=driver->owner || d->lease!=driver->lease ||
        d->connection!=(seat==1 && s->resumed ? s->resumed : driver->connection) ||
        !oso_departure_passenger(d->hero) ||
        d->standard!=oso_std(s->ray) || d->standard->ucHitPoints!=d->hp ||
        d->standard->ucSaveHitPoints!=d->hp || d->recipient!=HIE_fn_hGetSuperObjectObject(s->ray)) return 0;
    return 1;
}

static void oso_departure_requested(void *caller)
{
    OsoDeparture *s=&oso_departure;
    if (s->phase==OSO_DEP_EXIT) { s->invalid=1; return; }
    if (s->phase!=OSO_DEP_RIDE || !caller || caller!=oso_direct.controller ||
        g_p_stIntelligence!=oso_direct.ai || g_ucNRule!=6 || g_ucIsInMacro || ucIsInSchedule ||
        s->input_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_cp_previous || !oso_departure_mounted(s)) return;
    s->phase=OSO_DEP_EXIT;
    s->exit_tick=oso_cp_previous+1;
    oso_departure_site=NULL;
}

static HIE_tdstSuperObject *oso_departure_export(const char *target,unsigned long tick)
{
    OsoDeparture *s=&oso_departure;
    if (s->phase!=OSO_DEP_EXIT || !s->exit_tick) return NULL;
    if (tick!=s->exit_tick || tick!=oso_cp_previous || !target ||
        !oso_director_map_equal(target,"seat_11") || !oso_departure_mounted(s)) {
        s->invalid=1;
        return NULL;
    }
    s->exit_tick=0;
    return s->ray;
}
#endif

static const OsoDepartureEdge oso_departure_fall[]={
    {0,26,15},{1,12,14},{1,14,2},{0,15,22},{1,2,1}
};
enum { OSO_DEP_FALLEN=sizeof oso_departure_fall/sizeof *oso_departure_fall };

/* Called only at the two real native death procedures, after operands.
 * The collision, terminal pose and elapsed time cannot start a wipe. */
int oso_departure_native_loss(void *actor,void *next,int placement,void *a,void *b)
{
    static const OsoDepartureNode branch[]={
        {0,1,0},{3,2,43},{0,3,11},{0,1,8},{0,2,0},{1,3,49},{2,4,12},{23,5,-1},{11,5,29},
        {0,2,8},{4,3,92},{2,4,12},{23,5,-1},{11,5,29},{0,4,13},{0,2,9},{4,3,79},{0,1,9}
    };
    void *refs[2]={0};
    HIE_tdstSuperObject *global,*marker;
    OsoDeparture *s=&oso_departure;
    AI_tdstMind *m;
    AI_tdstComport *ri;
    AI_tdstNodeInterpret *root,*site,*death;
    AI_tdstMacro *macro;
    int match=0;
    if (s->phase!=OSO_DEP_CRASH || actor!=s->ray) return 0;
    if (s->crash!=OSO_DEP_FALLEN || !oso_departure_party(s) || oso_hero_terminal(actor)!=22 ||
        !(m=oso_departure_mind(s->ray)) || m->p_stIntelligence!=g_p_stIntelligence ||
        g_ucNRule!=1 || g_ucIsInMacro!=1 || ucIsInSchedule ||
        !(ri=oso_departure_table(m->p_stIntelligence,46)) || ri[21].ucNbRules!=1 ||
        !ri[21].p_stRules || !(root=ri[21].p_stRules[0].p_stNodeInterpret)) goto done;
    site=root+32;
#ifdef RAYMAN2_REGRESS
    if (oso_water_rumble(root+30,45,2)) site+=4;
#endif
    if (site!=g_p_stTreeMacro || site->eType!=39 || site->ucDepth!=3 || !(macro=site->uParam.p_stMacro) ||
        !macro->p_stInitTree || !(death=macro->p_stInitTree->p_stNodeInterpret)) goto done;
#ifdef RAYMAN2_REGRESS
    if (oso_water_rumble(death,30,0)) death+=4;
#endif
    if (!(global=oso_credit_world()) || !(refs[1]=HIE_fn_hGetSuperObjectObject(global)) ||
        !oso_departure_nodes(death,branch,18,ri,refs) || !oso_std(s->ray)->ucHitPoints ||
        next!=death+(placement ? 15 : 17) || b) goto done;
    if (placement) {
        /* World.d29, Nobody. Preserve normal checkpoint capture only for
         * the actual fixed Seat_10 checkpoint, never an arbitrary target. */
        extern void oso_cp_placement(void *,void *);
        if (!a || !(marker=oso_departure_find(41)) || !oso_departure_fixed(marker,41,26,32) ||
            a!=HIE_fn_hGetSuperObjectObject(marker)) goto done;
        oso_cp_placement(actor,marker);
    } else if (a) goto done;
    match=1;
done:
    oso_departure_log("CANCEL");
    oso_departure_reset();
    return match;
}

void oso_departure_change(void *actor,int reflex,void *intel,void *old)
{
    OsoDeparture *s=&oso_departure;
    AI_tdstIntelligence *ai=intel;
    AI_tdstScriptAI *table;
    unsigned long from,to;
    if (s->phase<OSO_DEP_RIDE || s->invalid ||
        (actor!=s->ray && actor!=s->chair && actor!=s->support)) return;
    AI_tdstMind *mind=oso_departure_mind(actor);
    if (!mind || !ai || ai!=(reflex ? mind->p_stReflex : mind->p_stIntelligence) ||
        !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        !oso_comport_id(table,old,&from) || !oso_comport_id(table,ai->p_stCurrentComport,&to))
        goto fail;
    if (s->phase==OSO_DEP_EXIT) goto fail;
    if (s->phase==OSO_DEP_RIDE && s->hero_edge==8 && (s->hurt ||
        (actor==s->ray && !reflex && from==26 && to==15))) {
        if (actor!=s->ray || !oso_departure_hurt(s,mind,reflex,from,to)) goto fail;
    } else if (s->phase==OSO_DEP_CRASH) {
        const OsoDepartureEdge *e=oso_departure_fall+s->crash;
        if (actor!=s->ray || s->crash>=OSO_DEP_FALLEN || reflex!=e->reflex ||
            from!=e->from || to!=e->to) goto fail;
        ++s->crash;
    } else if (s->phase==OSO_DEP_RIDE && !reflex && actor==s->support &&
               s->support_edge==1 && from==2 && to==3 && oso_departure_damage(s)) {
        if (!oso_departure_current(s) || !oso_departure_party(s)) goto fail;
        /* Disarm the success macro before #19 changes its own comport. */
        oso_departure_site=NULL;
        s->support_edge=3;
    } else if (s->support_edge==3) {
        if (actor!=s->chair || reflex || ai!=s->ai || from!=2 || to!=5 ||
            !oso_departure_damage(s)) goto fail;
        s->impact=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->phase=OSO_DEP_CRASH;
    } else if (actor==s->ray) {
        const OsoDepartureEdge *e=oso_departure_path+s->hero_edge;
        if (s->hero_edge>=OSO_DEP_LANDED || reflex!=e->reflex ||
            (from!=e->from && !(s->hero_edge==1 && from==42)) || to!=e->to ||
            (s->hero_edge==8 && s->chair_edge!=3) ||
            (s->hero_edge>=10 && s->phase!=OSO_DEP_AIR)) goto fail;
        s->hero_edge++;
    } else if (actor==s->chair) {
        if (reflex || ai!=s->ai ||
            !((!s->chair_edge && from==1 && to==4 && s->hero_edge>=4) ||
              (s->chair_edge==1 && from==4 && to==2 && s->hero_edge==6) ||
              (s->chair_edge==2 && from==2 && to==3 && s->hero_edge==8 && s->support_edge==2)))
            goto fail;
        ++s->chair_edge;
    } else {
        unsigned bit=s->support_edge ? 31 : 29;
        if (reflex || s->support_edge>=2 || from!=s->support_edge+1 || to!=from+1 ||
            s->chair_edge!=2 || !(oso_std(s->support)->ulCustomBits&(1ul<<(bit-1)))) goto fail;
        ++s->support_edge;
    }
    return;
fail:
    s->invalid=1;
}

int oso_departure_staged(void *actor)
{
    OsoDeparture *s=&oso_departure;
    if (s->phase!=OSO_DEP_RIDE && s->phase!=OSO_DEP_AIR && s->phase!=OSO_DEP_CRASH &&
        s->phase!=OSO_DEP_EXIT) return 0;
    for (unsigned i=1;i<4;i++) if ((s->mask&(1u<<i)) && actor==s->guests[i].actor) {
        /* Crash eligibility is checked across the whole party at prepare
         * and again at the death call. Don't poll every socket per actor. */
        if ((s->phase!=OSO_DEP_EXIT &&
             (s->phase==OSO_DEP_CRASH ? !oso_departure_ready() : !oso_departure_current(s))) ||
            !s->native || s->tick!=s->native->tick ||
            (oso_fresh_clones()&s->mask)) s->invalid=1;
        return !s->invalid && oso_departure_guest(s,i,0);
    }
    return 0;
}

/* Always.c, at the same pre-apply boundary as Seat_11. Only the original
 * live participants may be staged; a replacement never inherits a trip. */
unsigned oso_departure_prepare(OsoSeats *n,const OsoSeatFrame *f)
{
    OsoDeparture *s=&oso_departure;
    unsigned live=f->occupied & f->ready & ~f->dead & 14u;
    if (!s->phase && !oso_director_map_equal(g_stEngineStructure.szLevelName,"Seat_10"))
        return oso_chair_prepare(n,f);
    if (n->local!=1 || n->hero!=g_stEngineStructure.g_hMainActor || !n->hero ||
        f->session!=n->session || f->revision!=n->revision || f->tick!=n->tick+1) goto cancel;
    if (!s->phase) {
        s->world=gp_stDynamicWorld; s->ray=n->hero; s->native=n;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->session=n->session; s->revision=n->revision; s->tick=f->tick; s->mask=live;
        return 0;
    }
    if (s->phase==OSO_DEP_CRASH) {
        if (s->native!=n || !oso_departure_party(s) || live!=s->mask ||
            g_stEngineStructure.stEngineTimer.ulTrameNumber-s->frame>OSO_DEP_LIMIT) goto cancel;
        for (unsigned i=0;i<4;i++) if ((s->party&(1u<<i)) && f->lease[i]!=s->guests[i].lease)
            goto cancel;
        s->tick=f->tick;
        return s->mask;
    }
    if (s->native!=n || s->tick!=n->tick || !oso_departure_current(s) ||
        !(live&(1u<<s->initiator)) || f->lease[s->initiator]!=s->guests[s->initiator].lease)
        goto cancel;
    s->tick=f->tick;
    s->mask&=live;
    if (s->phase==OSO_DEP_WAIT) return 0;
    if (s->phase==OSO_DEP_REFRESH || s->phase==OSO_DEP_EXIT ||
        g_stEngineStructure.stEngineTimer.ulTrameNumber-s->frame>OSO_DEP_LIMIT) goto cancel;
    for (unsigned i=1;i<4;i++) if (s->mask&(1u<<i)) {
        OsoDepartureGuest *g=s->guests+i;
        if (f->lease[i]!=g->lease || !oso_departure_guest(s,i,0) ||
            g->connection!=oso_direct_connection(i+1)) {
            if (i==s->initiator) goto cancel;
            s->mask&=~(1u<<i);
        }
    }
    if (s->phase==OSO_DEP_RIDE) {
        if (s->hurt || s->support_edge==3 || !oso_departure_link(s)) goto cancel;
        /* Only an observed vacancy followed by the same owner and native
         * lease can authenticate a rotated P1 socket. Never rebind a guest. */
        if (!(oso_active_roster()&1u)) {
            s->vacant=1;
            s->resumed=0;
        } else if (s->vacant && s->guests[0].owner && s->guests[0].owner==oso_owner_id(0) &&
                   s->guests[0].lease==oso_actor_generation(1) && oso_player_actor(1)==s->ray &&
                   (s->resumed=oso_direct_connection(1))) s->vacant=0;
        s->ride_hp=oso_std(s->ray)->ucHitPoints;
        s->input_frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        if (!s->linked) { s->linked=1; oso_departure_log("RIDER"); }
        return s->mask;
    }
    if (!oso_departure_free(s->ray)) goto cancel;
    s->landing.main=s->ray;
    if (s->hero_edge!=OSO_DEP_LANDED || !oso_chair_floor(&s->landing)) return s->mask;
    for (unsigned i=1;i<4;i++) if (s->mask&(1u<<i)) {
        OsoDepartureGuest *g=s->guests+i;
        MS_tdxHandleToStandardGame st=oso_std(g->actor);
        g->hp=st->ucHitPoints; g->maximum=st->ucHitPointsMax;
        oso_seat_refresh(n,i,g->hp,g->maximum);
    }
    s->phase=OSO_DEP_REFRESH;
    return 0;
cancel:
    /* A pending wait can still resume. Keep its exact veto site armed. */
    if (s->phase==OSO_DEP_WAIT) s->invalid=1;
    else {
        if (s->phase) oso_departure_log("CANCEL");
        oso_departure_reset();
    }
    return 0;
}

/* A refresh request isn't a handback. Require the actual new pool entries,
 * the same leases, HP restoration and the current grounded Ray template. */
static void oso_departure_applied(void)
{
    OsoDeparture *s=&oso_departure;
    int ok=1;
    if (s->phase!=OSO_DEP_REFRESH) return;
    if (!oso_departure_ready() || !oso_departure_ray(s) || s->native->tick!=s->tick ||
        s->native->session!=s->session || s->native->revision!=s->revision ||
        (s->mask&oso_fresh_clones())!=s->mask) ok=0;
    for (unsigned i=1;ok && i<4;i++) if (s->mask&(1u<<i)) {
        OsoDepartureGuest *g=s->guests+i;
        MS_tdxHandleToStandardGame st;
        AI_tdstIntelligence *ai;
        AI_tdstComport *table;
        g->actor=oso_player_actor(i+1);
        ok=oso_departure_guest(s,i,0) && g->connection==oso_direct_connection(i+1) &&
            (st=oso_std(g->actor)) && st->ucHitPoints==g->hp && st->ucHitPointsMax==g->maximum &&
            !s->native->slot[i].restore_hp && oso_reflex(g->actor,4) &&
            (ai=oso_departure_mind(g->actor)->p_stIntelligence) &&
            (table=oso_departure_table(ai,46)) && ai->p_stCurrentComport==table+1 &&
            oso_cp_distance(s->landing.floor.pos,
                *POS_fn_p_stGetTranslationVector(g->actor->hGlobalMatrix))<=.0025;
    }
    oso_departure_log(ok ? "HANDBACK" : "CANCEL");
    oso_departure_reset();
}
#endif
