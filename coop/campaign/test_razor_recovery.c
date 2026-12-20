/* Isolated C11 fixture. Real P62, seat reconciliation, allocation rollback
 * and input history; model only the existing engine/level readers. */
#include <assert.h>
#include "../actors/oso_actor_io.h"
#include "../world/oso_respawn.h"

enum { GAM_C_CustBitNoMechanic=0x8000, GAM_C_CustBitNoAnimPlayer=0x2000,
       HIE_C_Flag_ulHidden=2, eProc_ChangeOneCustomBit=174, eProc_ActChangeSpoFlag=312 };
enum { GAM_C_Always=16, GAM_C_DesactivateAtAll=1, eDsgVarType_Boolean=0,
       eDsgVarType_Perso=9, E_ti_MetaAction=5, eMetaAction_FrozenWait=0, E_ti_Constant=12,
       E_ti_Operator=2, eOperator_Dot=12, E_ti_PersoRef=23, E_ti_DsgVarRef=11,
       eDsgVarType_0To255=2, E_ti_Procedure=4, E_ti_MacroRef=39, eProc_PlayerIsDeadWithPlacement=92 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    unsigned otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned char ucMiscFlags,ucHitPoints,ucHitPointsMax;
    unsigned ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
typedef struct Macro AI_tdstMacro;
typedef struct {
    int eType;
    struct { int eProcedureId,eCondId; void *hInputAction; } uId;
    union { AI_tdstMacro *p_stMacro; long lValue; void *p_stEngObjValue; } uParam;
    unsigned ucDepth;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
struct Macro { Rule *p_stInitTree,*p_stCurrentTree; };
typedef struct { unsigned ucNbRules; Rule *p_stRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stCurrentComport; } Intel;
typedef struct { char *p_cDsgMemBuffer; } Dsg;
typedef struct {
    unsigned count,from,to,rule;
    void *links[61];
    unsigned char mounted;
    Intel *p_stIntelligence;
    Dsg *p_stDsgMem;
    Intel *p_stReflex;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    Std st;
    AI_tdstMind mind;
    Brain brain;
    tdstEngineObject obj;
    int attached,linked,interaction,removed,reflex;
    unsigned long ulFlags;
};
typedef struct {
    const char *level;
    unsigned actor,family,model,reflex,from,to;
    unsigned group;
    char event[16],destination[16];
} OsoRule;
typedef struct { double xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; void *sector; unsigned long tick; unsigned hp; } OsoStand;
static AI_tdstNodeInterpret nodes[40],death[10],*g_p_stTreeMacro;
static Rule rule={nodes};
static Rule macro_tree={death};
static AI_tdstMacro death_macro={&macro_tree,&macro_tree};
static AI_tdstComport current={1,&rule};
static Intel intel={&current};
static Intel *g_p_stIntelligence=&intel;
static int ucIsInSchedule,g_ucIsInMacro,g_ucNRule=1;
static struct Actor root,inactive,a[56],guest[4];
static HIE_tdstSuperObject *gp_stDynamicWorld=&root,*gp_stInactiveDynamicWorld=&inactive;
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber,ulCurrentTimerCount; } stEngineTimer;
} g_stEngineStructure;
#define MAIN g_stEngineStructure.g_hMainActor
#define NEXT g_stEngineStructure.g_hNextMainActor
#define STEP g_stEngineStructure.stEngineTimer.ulTrameNumber
#define CLOCK_MS g_stEngineStructure.stEngineTimer.ulCurrentTimerCount
static unsigned oso_outer,oso_final_group,oso_entry_actor,oso_cut,oso_visit_started=1;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned host=1,wipe,mask,dead,spawned,dropped,fail,ground;
static unsigned long owner[4],generation[4];
static void *SECT_hFatherSector=&root,*sector;
static OsoSeats seats;
static FILE *oso_life_log;
static uint64_t serial;
static int oso_director_host(void) { return host; }
static int oso_life_wiped(void) { return wipe; }
static unsigned oso_scene_id(void) { return oso_cut; }
static int oso_control_sequence(void) { return !!oso_cut; }
static int oso_party_paused(void) { return 0; }
static int oso_reconnecting(void) { return 0; }
static int oso_encounter_waiting(void) { return 0; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return mask&~dead; }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned oso_active_roster(void) { return mask; }
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static void *oso_player_actor(unsigned seat)
{
    return mask&oso_seat_bit(seat) ? oso_seat_actor(&seats,seat) : NULL;
}
static uint64_t oso_actor_generation(unsigned seat)
{
    return oso_player_actor(seat) ? seats.slot[seat-1].lease : 0;
}
static Std *oso_std(struct Actor *so) { return &so->st; }
static int HIE_fn_SO_bIsSuperimposed(struct Actor *so) { return so->attached; }
static int oso_has_interaction(struct Actor *so) { return so->interaction; }
static struct Actor *oso_life_dyn(struct Actor *so) { return so; }
static int oso_rider_linked(struct Actor *so) { return so->linked; }
static int oso_reflex(struct Actor *so,int r) { return so->reflex==r; }
static int oso_hero_terminal(struct Actor *so) { return !so->st.ucHitPoints; }
static tdstEngineObject *HIE_fn_hGetSuperObjectObject(struct Actor *so) { return &so->obj; }
static struct Actor *oso_credit_world(void) { return a+3; }
static int oso_life_floor(struct Actor *so,OsoStand *s)
{
    *s=(OsoStand){{0},&root,STEP,so->st.ucHitPoints};
    return ground && !so->interaction && !so->attached && s->hp;
}
static void *SECT_fn_hResearchInWhatSectorIAm(void *parent,MTH3D_tdstVector *p)
{
    assert(parent && p);
    return sector;
}
static double oso_cp_distance(MTH3D_tdstVector x,MTH3D_tdstVector y)
{
    return (x.xX-y.xX)*(x.xX-y.xX)+(x.xY-y.xY)*(x.xY-y.xY)+(x.xZ-y.xZ)*(x.xZ-y.xZ);
}
static struct Actor *oso_mine_movie_find(unsigned id,unsigned family,unsigned model,int active)
{
    struct Actor *so=a+id;
    (void)active;
    return !so->removed && so->st.h_SuperObject==so && so->st.otObjectFamilyType==family &&
           so->st.otObjectModelType==model ? so : NULL;
}
static AI_tdstMind *oso_mine_movie_mind(struct Actor *so,unsigned count,unsigned from,
                                      unsigned to,unsigned fields,unsigned size)
{
    AI_tdstMind *m=&so->mind;
    assert((so==a+20 && fields==71 && size==359) || (so==a+51 && fields==120 && size==4147) ||
           (so==a+24 && fields==46 && size==190) ||
           ((so==a+1 || oso_extra_seat(&seats,so)) && fields==115 && size==523) ||
           (so==a+3 && fields==68 && size==770));
    return m->count==count && (!from || m->from==from) && (!to || m->to==to) ? m : NULL;
}
static int oso_mine_movie_link(AI_tdstMind *m,unsigned i,void *expected)
{
    return expected && m->links[i]==expected;
}
static int oso_mine_movie_rule(AI_tdstMind *m,unsigned r)
{
    return m->rule==r && m->p_stIntelligence==g_p_stIntelligence && !ucIsInSchedule && !g_ucIsInMacro;
}
static char world_data[770];
static Dsg world_mem={world_data};
static char c2_data[4147];
static Dsg c2_mem={c2_data};
static const char *oso_poloc_field(AI_tdstMind *m,unsigned i,unsigned type,size_t bytes)
{
    if (m==&a[51].mind && i==48 && type==23 && bytes<=28) return c2_data+2356;
    assert(m==&a[3].mind && i==29 && type==9 && bytes==sizeof(void *));
    return m->p_stDsgMem ? world_data+80 : NULL;
}
static void oso_ai_observe(void *actor,unsigned r,const char *op,int result)
{
    assert(actor==a+24 && r==1);
    assert(!strcmp(op,"RAZOR_LOSS_WAIT") ? result==500 : !strcmp(op,"RAZOR_NULL_P92"));
}
static int oso_mine_movie_byte(AI_tdstMind *m,unsigned i,unsigned type,unsigned offset,int value)
{
    if (m==&a[51].mind) return type==2 && i==14 && offset==4141 && value==24;
    if (m==&a[18].mind) return !type && !i && offset==4 && !value;
    if (m==&a[20].mind) return type==2 && i==34 && offset==350 && value==3;
    return !type && ((i==1 && offset==188 && value==1) || (i==17 && offset==185 && value==1) ||
                     (i==32 && offset==183 && value==m->mounted));
}
static unsigned long oso_rc_token(void);
#define OSO_RAZOR_MOVIE oso_rc_token
#include "oso_razor_recovery.h"
#undef OSO_RAZOR_MOVIE

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    struct Actor *so=guest+seat-1;
    assert(ctx==a+1 && MAIN==ctx && !NEXT && lease);
    assert(!oso_razor_recovery_active() || (ground && oso_rr.phase==OSO_RR_GROUND));
    if (seat==fail) return NULL;
    ++spawned;
    so->st=(Std){so,65536+seat,0,0,GAM_C_Always,30,30,0};
    so->hFatherDyn=&root;
    return so;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==a+1 && actor==guest+seat-1);
    ++dropped;
}
static void fixed(unsigned id,unsigned family,unsigned model,unsigned count)
{
    struct Actor *so=a+id;
    so->st=(Std){so,id-1,family,model,4,30,30,0};
    so->mind.count=count;
    so->mind.p_stIntelligence=&intel;
    so->brain.p_stMind=&so->mind;
    so->obj.h_Brain=&so->brain;
    so->hFatherDyn=&root;
}
static unsigned original_ready;
static OsoSeatFrame prepare(void)
{
    OsoSeatFrame f;
    ++STEP;
    assert(oso_razor_recovery_template(&seats,MAIN)==a+1);
    oso_actor_frame(&f,&seats,mask|1u,0,&serial);
    original_ready=f.ready;
    assert(oso_razor_recovery_prepare(&seats,&f,generation) || !oso_razor_recovery_active());
    assert(f.occupied==(mask|1u));
    for (unsigned i=0;i<4;i++) f.keys[i]=32;
    return f;
}
static void tick(void)
{
    OsoSeatFrame f=prepare();
    assert(oso_razor_recovery_apply(&seats,&f)==1);
    for (unsigned i=1;i<4;i++) {
        OsoSeat *p=seats.slot+i;
        if (p->actor && p->restore_hp) {
            guest[i].st.ucHitPoints=p->restore_hp;
            guest[i].st.ucHitPointsMax=p->restore_max;
            p->restore_hp=p->restore_max=0;
        }
    }
}
static void setup(unsigned roster)
{
    oso_razor_recovery_reset();
    memset(a,0,sizeof a);
    memset(guest,0,sizeof guest);
    seats=(OsoSeats){0};
    mask=roster;
    serial=1;
    dead=wipe=spawned=dropped=fail=ground=0;
    sector=&root;
    for (unsigned i=0;i<4;i++) generation[i]=owner[i]=mask&(1u<<i) ? 100+i : 0;
    fixed(1,0,0,46);
    fixed(3,2,2,2);
    a[3].mind.p_stDsgMem=&world_mem;
    memset(world_data,0,sizeof world_data);
    fixed(18,15,17,0);
    fixed(20,16,19,25);
    fixed(24,17,22,21);
    fixed(25,18,23,4);
    fixed(37,24,31,2);
    fixed(49,15,38,3);
    fixed(51,15,39,9);
    fixed(55,15,39,9);
    a[1].mind.to=2;
    a[1].reflex=4;
    a[3].mind.links[29]=root.hFirstElementDyn=a+18;
    a[20].mind.to=24;
    a[20].mind.links[60]=a+24;
    a[24].mind.to=1;
    a[51].mind.links[3]=a+1;
    a[51].mind.links[4]=a+37;
    a[51].mind.links[5]=a+49;
    a[51].mind.links[44]=a+20;
    a[51].mind.links[45]=a+24;
    a[51].mind.links[46]=a+25;
    nodes[8]=(AI_tdstNodeInterpret){4,{92},{NULL}};
    g_ucIsInMacro=0;
    g_stEngineStructure.szLevelName="Rhop_10";
    MAIN=a+1;
    NEXT=NULL;
    STEP=0;
    assert(oso_seats_open(&seats,(OsoSeatOps){a+1,spawn,drop},a+1,1,1,8,1));
    tick();
    spawned=0;
}
static void presence(unsigned i,unsigned long id,unsigned long gen)
{
    if (gen) mask|=1u<<i;
    else mask&=~(1u<<i);
    oso_host_presence(&seats,i,owner[i],id,mask,&serial);
    owner[i]=id;
    generation[i]=gen;
}
static void edge(unsigned id,unsigned from,unsigned to,unsigned r)
{
    Std *st=&a[id].st;
    OsoRule e={"Rhop_10",id,st->otObjectFamilyType,st->otObjectModelType,0,from,to};
    a[id].mind.from=from;
    a[id].mind.to=to;
    a[id].mind.rule=r;
    oso_razor_recovery_edge(a+id,&e,a[id].mind.count);
}
static void movie(void)
{
    edge(51,1,6,4);
    tick();
    a[1].st.ulCustomBits=0x12000;
    edge(51,6,4,1);
    tick();
    assert(oso_razor_recovery_active() && !oso_razor_recovery_staged(a+1));
}
static void queue(int skip)
{
    if (skip) {
        edge(51,4,8,2);
        tick();
        assert(!oso_razor_party_active() && oso_razor_recovery_active());
    }
    a[1].st.ulCustomBits=0;
    edge(51,skip ? 8 : 4,2,skip ? 2 : 3);
    a[51].mind.rule=4;
    oso_razor_recovery_activate(a+51,a+24);
    a[51].removed=1;
    tick();
    edge(24,1,21,2);
    a[24].mind.mounted=1;
    NEXT=a+24;
    edge(24,21,13,1);
    assert(!oso_razor_recovery_vehicle());
}
static void install(void)
{
    MAIN=NEXT;
    NEXT=NULL;
    tick();
}
static void fly(void)
{
    movie();
    queue(0);
    install();
    assert(oso_razor_recovery_vehicle()==a+24 && seats.hero==a+1);
}
static void dismount(void)
{
    edge(24,13,6,2);
    assert(!oso_razor_recovery_vehicle() && oso_razor_vehicle_main());
    tick();
    NEXT=a+1;
    a[24].mind.mounted=0;
    edge(24,6,7,2);
    install();
    assert(oso_rr.phase==OSO_RR_GROUND && !spawned && !oso_razor_vehicle_main());
}
static void crash(void)
{
    edge(24,13,12,3);
    assert(!oso_razor_recovery_vehicle() && oso_razor_vehicle_main());
    tick();
    NEXT=a+1;
    edge(24,12,20,1);
    install();
    ground=1;
    for (unsigned i=0;i<15;i++) tick();
    assert(oso_razor_recovery_active() && !spawned);
}
#define oso_shell_vehicle() NULL
#include "razor_flight_cases.inc"
#include "razor_movie_cases.inc"

/* R20: I13 -> I15, then I15 -> I12 -> I20 in one dispatch. Distinguish
 * the native null-position callback from a wrong-type or missing link. */
enum CrashCase {
    NORMAL, AFTER_INSTALL, DEFERRED, NO_WAIT, WRONG_CURSOR, WRONG_DELAY, EARLY, NOT_NULL,
    NO_FIELD, WRONG_WORLD, WRONG_FIELD, OWNER_CHANGED, LEASE_CHANGED, LOCAL_CHANGED,
    QUEUED, UNMOUNTED, ZERO_HP, WRONG_FROM, UNCOMMITTED, SCHEDULE, WRONG_NEXT,
    UNEQUAL, WRONG_TYPE, WRONG_RAY, REPEATED_WAIT, ROSTER_CHANGED, CRASH_CASES
};
static void default_crash(enum CrashCase fault)
{
    HIE_tdstSuperObject *checkpoint=a+18;
    int ok=fault<=DEFERRED;
    setup(fault==DEFERRED ? 10 : 15);
    fly();
    if (fault==DEFERRED) presence(2,202,202);
    edge(24,13,15,2);
    tick();
    edge(24,15,12,1);
    NEXT=a+1;
    edge(24,12,20,1);
    assert(oso_rr.phase==OSO_RR_SWAP);
    nodes[0].eType=E_ti_MetaAction;
    nodes[0].uParam.lValue=eMetaAction_FrozenWait;
    nodes[1].eType=E_ti_Constant;
    nodes[1].uParam.lValue=500;
    nodes[5]=(AI_tdstNodeInterpret){E_ti_PersoRef,{0},{.p_stEngObjValue=&a[1].obj},4};
    for (unsigned i=9;i<=12;i+=3) {
        nodes[i]=(AI_tdstNodeInterpret){E_ti_Operator,{0},{.lValue=eOperator_Dot},3};
        nodes[i+1]=(AI_tdstNodeInterpret){E_ti_PersoRef,{0},{.p_stEngObjValue=&a[3].obj},4};
        nodes[i+2]=(AI_tdstNodeInterpret){E_ti_DsgVarRef,{0},{.lValue=29},4};
    }
    CLOCK_MS=2000;
    if (fault!=NO_WAIT && fault!=AFTER_INSTALL)
        oso_razor_recovery_wait(a+24,nodes+(fault==WRONG_CURSOR ? 3 : 2),fault==WRONG_DELAY ? 499 : 500);
    install();
    if (fault==AFTER_INSTALL || fault==REPEATED_WAIT) oso_razor_recovery_wait(a+24,nodes+2,500);
    a[1].st.ucHitPoints=4;
    for (unsigned i=0;i<32;i++) tick();
    assert(oso_rr.phase==OSO_RR_WAIT && !oso_rr.loss && !spawned);
    CLOCK_MS+=fault==EARLY ? 499 : 500;
    if (fault==NOT_NULL) memcpy(world_data+80,&checkpoint,sizeof checkpoint);
    if (fault==NO_FIELD) a[3].mind.p_stDsgMem=NULL;
    if (fault==WRONG_WORLD) nodes[13].uParam.p_stEngObjValue=&a[18].obj;
    if (fault==WRONG_FIELD) nodes[11].uParam.lValue=30;
    if (fault==OWNER_CHANGED) owner[3]++;
    if (fault==LEASE_CHANGED) seats.slot[2].lease++;
    if (fault==LOCAL_CHANGED) seats.localLease++;
    if (fault==QUEUED) NEXT=a+24;
    if (fault==UNMOUNTED) a[24].mind.mounted=0;
    if (fault==ZERO_HP) a[1].st.ucHitPoints=0;
    if (fault==WRONG_FROM) a[24].mind.from=15;
    if (fault==UNCOMMITTED) oso_rr.committed=0;
    if (fault==SCHEDULE) ucIsInSchedule=1;
    if (fault==WRONG_RAY) nodes[5].uParam.p_stEngObjValue=&guest[3].obj;
    if (fault==ROSTER_CHANGED) mask=7;
    assert(!oso_razor_recovery_native_loss(a+18,nodes+15,NULL,NULL,1));
    assert(oso_rr.phase==OSO_RR_WAIT);
    assert(oso_razor_recovery_native_loss(a+24,nodes+(fault==WRONG_NEXT ? 14 : 15),NULL,
               fault==UNEQUAL ? &a[18].obj : NULL,fault!=WRONG_TYPE)==ok);
    ucIsInSchedule=0;
    assert(oso_rr.phase==(ok ? OSO_RR_END : OSO_RR_BLOCKED));
    assert(oso_rr.loss==(ok ? STEP : 0) && !oso_razor_recovery_physical());
    assert(oso_razor_recovery_loss_present()==(fault==DEFERRED ? 4u : 0u));
    assert(!oso_razor_recovery_native_loss(a+24,nodes+15,NULL,NULL,1));
}

enum ReturnCase {
    CLEAN, HIDDEN_BEFORE, RETRY, OLD_MECHANIC, OLD_ANIM, WRONG_BIT, BAD_CURSOR, NO_EDGE,
    NOT_MAIN, NO_P92, BAD_P92, BAD_ARGS, OLD_OWNER, OLD_LEASE, VACANT, NOT_COMMITTED,
    STALE_VISIT, RIDE, PENDING, MOVIE, WRONG_BEHAVIOR, WRONG_REFLEX, NO_HP, MISSING_FLAG,
    GUEST, RETURN_CASES
};
static void survivor(enum ReturnCase fault)
{
    AI_tdstNodeInterpret body[47]={0};
    Rule entry={body};
    AI_tdstMacro m7={&entry,&entry};
    struct Actor *ray=a+1;
    OsoLife life={0};
    OsoLifeFrame frame={15,1,12,12,1};
    OsoDecision d;
    unsigned long before=0x80000010ul;
    int ok=fault<=RETRY;
    setup(15);
    life.roster=mask;
    a[51].mind.to=1;
    ray->st.ucHitPoints=0;
    ray->reflex=1;
    ray->mind.to=22;
    ray->ulFlags=8|(fault==HIDDEN_BEFORE ? 2 : 0);
    if (fault==OLD_MECHANIC) before|=0x8000;
    if (fault==OLD_ANIM) before|=0x2000;
    ray->st.ulCustomBits=before;
    assert(oso_razor_recovery_physical()==(fault!=OLD_ANIM));
    g_ucIsInMacro=1;
    g_p_stTreeMacro=nodes+32;
    nodes[32]=(AI_tdstNodeInterpret){39,{0},{&m7},3};
    body[38]=(AI_tdstNodeInterpret){4,{174}};
    body[41]=(AI_tdstNodeInterpret){4,{312}};
    for (int i=39;i<=43;i++) if (i!=41)
        body[i]=(AI_tdstNodeInterpret){12,{0},{.lValue=i==39 ? (fault==WRONG_BIT ? 17 : 14) : 1}};
    ray->st.ulCustomBits|=0x8000;
    oso_razor_death_bit(fault==NOT_MAIN ? guest+1 : ray,body+(fault==BAD_CURSOR ? 37 : 38),before);
    ray->st.ulCustomBits|=0x2000;
    ray->ulFlags|=2;
    if (fault!=NO_EDGE) edge(1,22,44,1);
    assert(!oso_razor_recovery_physical());
    observe(-1,0,0);
    tick();
    edge(1,44,45,1);
    tick();
    g_p_stTreeMacro=nodes+27;
    nodes[27]=(AI_tdstNodeInterpret){39,{0},{&death_macro}};
    death[6]=(AI_tdstNodeInterpret){4,{92}};
    if (fault!=NO_P92)
        assert(!oso_razor_recovery_native_loss(ray,death+(fault==BAD_P92 ? 8 : 9),
                                               &ray->obj,NULL,fault!=BAD_ARGS));
    g_ucIsInMacro=0;
    assert(!oso_razor_recovery_active() && !oso_rr.loss);
    d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    assert(d.action==OSO_SPECTATE && life.dead==1);
    dead=life.dead;
    frame.deaths=0;
    for (unsigned i=0;i<OSO_RESPAWN_TICKS;i++) {
        if (fault==VACANT && i==2) presence(0,100,0);
        if (fault==VACANT && i==3) presence(0,100,150);
        tick();
        d=oso_life_step(&life,frame,(OsoCheckpoint){0});
        assert(oso_rr_death_held(ray) && !ray->st.ucHitPoints);
    }
    if (fault==RETRY) {
        assert(oso_life_commit(&life,d,0,OSO_FREE_PLAY,0) && life.dead==1);
        tick();
        assert(oso_rr_death_held(ray) && !oso_razor_recovery_physical());
        d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    }
    assert(d.action==OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead==1 && d.follow==4);
    /* Model only the already-successful placement and life-owned HP write. */
    ray->mind.from=fault==WRONG_BEHAVIOR ? 22 : 45;
    ray->mind.to=2;
    ray->reflex=fault==WRONG_REFLEX ? 3 : 4;
    ray->st.ucHitPoints=fault==NO_HP ? 0 : 17;
    ray->st.ulCustomBits|=0x400;
    ray->ulFlags|=0x40;
    if (fault==OLD_OWNER) owner[0]++;
    if (fault==OLD_LEASE) seats.slot[0].lease++;
    if (fault==NOT_COMMITTED) oso_rr.committed=0;
    if (fault==STALE_VISIT) seats.session++;
    if (fault==RIDE) a[24].mind.mounted=1;
    if (fault==PENDING) NEXT=a+24;
    if (fault==MOVIE) a[51].mind.to=6;
    if (fault==MISSING_FLAG) ray->ulFlags&=~2ul;
    assert(oso_life_commit(&life,d,1,OSO_FREE_PLAY,0));
    dead=life.dead;
    oso_razor_death_return(0,fault==GUEST ? guest+1 : ray);
    assert(oso_rr.returned==(ok ? STEP : 0));
    assert(ray->st.ulCustomBits==(0x80000410ul|(ok ? 0 : 0xa000)));
    assert(ray->ulFlags==(0x48ul|((ok && fault!=HIDDEN_BEFORE) || fault==MISSING_FLAG ? 0 : 2)));
    assert(ray->st.ucHitPoints==(fault==NO_HP ? 0 : 17) && ray->st.ucHitPointsMax==30);
    assert(guest[1].st.ucHitPoints==30 && !guest[1].st.ulCustomBits);
    assert(oso_razor_recovery_physical()==ok && !oso_razor_recovery_vehicle());
    observe(ok ? 0 : -1,0,0);
    assert(!oso_rr.death[0].st && !oso_rr.phase && !oso_razor_party.phase);
    ray->st.ulCustomBits|=0xa000;
    ray->ulFlags|=2;
    oso_razor_death_return(0,ray);
    assert(oso_rr_death_held(ray)); /* No replay. */
    nodes[32]=(AI_tdstNodeInterpret){0};
}

/* The director never emits edges for clones. Exercise three overlapping
 * losses; corrupt only P3's proof and require P2/P4 to remain independent. */
enum GuestCase { GOOD, PREHIDDEN, BAD_M7, PREHELD, BAD_PAIR, OTHER_ME, BAD_M58,
                 LOST_HOLD, CHANGED_OWNER, CHANGED_LEASE, NEW_MIND, C2, MOUNTED,
                 WRONG_RETURN, NO_HEALTH, SUBSTITUTED, GUEST_CASES };
static void guest_survivors(enum GuestCase fault)
{
    AI_tdstNodeInterpret body[47]={0};
    Rule entry={body};
    AI_tdstMacro m7={&entry,&entry};
    OsoLife life={0};
    OsoLifeFrame frame={15,14,1,1,1};
    OsoDecision d;
    setup(15);
    a[51].mind.to=1;
    life.roster=mask;
    g_ucIsInMacro=1;
    g_p_stTreeMacro=nodes+32;
    nodes[32]=(AI_tdstNodeInterpret){39,{0},{&m7},3};
    body[38]=(AI_tdstNodeInterpret){4,{174}};
    body[41]=(AI_tdstNodeInterpret){4,{312}};
    for (int j=39;j<=43;j++) if (j!=41)
        body[j]=(AI_tdstNodeInterpret){12,{0},{.lValue=j==39 ? 14 : 1}};
    for (unsigned i=1;i<4;i++) {
        struct Actor *p=guest+i;
        unsigned long before=0x80000802ul | (i==2 && fault==PREHELD ? 0x2000 : 0);
        p->mind.count=46;
        p->mind.p_stIntelligence=&intel;
        p->mind.to=22;
        p->reflex=1;
        p->st.ucHitPoints=0;
        p->st.ulCustomBits=before|0x8000;
        p->ulFlags=8|(i==2 && fault==PREHIDDEN ? 2 : 0);
        oso_razor_death_bit(p,body+(i==2 && fault==BAD_M7 ? 37 : 38),before);
        p->st.ulCustomBits|=0x2000;
        p->ulFlags|=2;
        p->mind.from=i==2 && fault==BAD_PAIR ? 24 : 22;
        p->mind.to=44;
    }
    tick();
    for (unsigned i=1;i<4;i++) {
        guest[i].mind.from=44;
        guest[i].mind.to=45;
    }
    tick();
    g_p_stTreeMacro=nodes+27;
    nodes[27]=(AI_tdstNodeInterpret){39,{0},{&death_macro}};
    death[6]=(AI_tdstNodeInterpret){4,{92}};
    for (unsigned i=1;i<4;i++) {
        assert(!oso_razor_recovery_native_loss(guest+i,death+(i==2 && fault==BAD_M58 ? 8 : 9),
               i==2 && fault==OTHER_ME ? &a[1].obj : &guest[i].obj,NULL,1));
    }
    g_ucIsInMacro=0;
    d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    assert(d.action==OSO_SPECTATE && life.dead==14 && !oso_rr.loss);
    dead=life.dead;
    frame.deaths=0;
    for (unsigned t=0;t<OSO_RESPAWN_TICKS;t++) {
        if (fault==LOST_HOLD && t==5) guest[2].ulFlags&=~2ul;
        tick();
        guest[2].ulFlags|=2;
        d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    }
    for (unsigned i=1;i<4;i++) {
        struct Actor *p=guest+i;
        int ok=i!=2 || fault<=PREHIDDEN;
        assert(d.action==OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead==(1u<<i) && d.follow==1);
        assert(oso_rr_death_held(p));
        if (i==2 && fault==GOOD) {
            assert(oso_life_commit(&life,d,0,OSO_FREE_PLAY,0) && life.dead==12);
            tick();
            d=oso_life_step(&life,frame,(OsoCheckpoint){0});
            assert(d.dead==8 && oso_rr_death_held(p)); /* Round-robin retries. */
            assert(oso_life_commit(&life,d,0,OSO_FREE_PLAY,0));
            tick();
            d=oso_life_step(&life,frame,(OsoCheckpoint){0});
            assert(d.dead==4);
        }
        p->mind.from=45;
        p->mind.to=2;
        p->reflex=4;
        p->st.ucHitPoints=30;
        p->st.ulCustomBits|=0x400;
        if (i==2) {
            if (fault==CHANGED_OWNER) owner[i]++;
            if (fault==CHANGED_LEASE) seats.slot[i].lease+=100;
            if (fault==NEW_MIND) oso_rr.death[i].mind=&a[1].mind;
            if (fault==C2) a[51].mind.to=6;
            if (fault==MOUNTED) a[24].mind.mounted=1;
            if (fault==WRONG_RETURN) p->mind.from=22;
            if (fault==NO_HEALTH) p->st.ucHitPoints=0;
        }
        assert(oso_life_commit(&life,d,1,OSO_FREE_PLAY,0));
        dead=life.dead;
        oso_razor_death_return(i,i==2 && fault==SUBSTITUTED ? guest+3 : p);
        assert(!oso_rr.death[i].st && !oso_rr.returned && !oso_rr.return_owner && !oso_rr.return_lease);
        assert(p->st.ulCustomBits==(0x80000c02ul|(ok ? 0 : 0xa000)));
        assert(p->ulFlags==(ok && (i!=2 || fault!=PREHIDDEN) ? 8u : 10u));
        assert(p->st.ucHitPoints==(i==2 && fault==NO_HEALTH ? 0 : 30));
        assert(!a[1].st.ulCustomBits && !a[1].ulFlags);
        a[51].mind.to=1;
        a[24].mind.mounted=0;
        tick();
        d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    }
    assert(d.action==OSO_CONTINUE && !life.dead);
    if (fault==GOOD) {
        /* A second P3 loss must be able to run the same M7 again. Life
         * requires its actual notification even when every hero has 0 HP. */
        struct Actor *p=guest+2;
        unsigned long before=p->st.ulCustomBits;
        OsoCheckpoint cp={1,OSO_CP_ALL};
        frame=(OsoLifeFrame){15,11,0,0,1};
        d=oso_life_step(&life,frame,cp);
        assert(life.dead==11 && d.action==OSO_SPECTATE);
        dead=life.dead;
        frame.deaths=0;
        for (unsigned t=0;t<=OSO_RESPAWN_TICKS;t++)
            assert(oso_life_step(&life,frame,cp).action==OSO_SPECTATE);
        p->mind.to=22;
        p->reflex=1;
        p->st.ucHitPoints=0;
        p->st.ulCustomBits|=0x8000;
        g_ucIsInMacro=1;
        g_p_stTreeMacro=nodes+32;
        oso_razor_death_bit(p,body+38,before);
        p->st.ulCustomBits|=0x2000;
        p->ulFlags|=2;
        p->mind.from=22;
        p->mind.to=44;
        tick();
        p->mind.from=44;
        p->mind.to=45;
        tick();
        g_p_stTreeMacro=nodes+27;
        assert(!oso_razor_recovery_native_loss(p,death+9,&p->obj,NULL,1));
        assert(oso_rr.death[2].marked && !oso_rr.loss && life.dead==11);
        g_ucIsInMacro=0;
        frame.deaths=4; /* Model the normal P92 -> oso_life_mark after the observer. */
        d=oso_life_step(&life,frame,cp);
        assert(d.action==OSO_RESTORE_CHECKPOINT && d.dead==15 && d.checkpoint==1);
    }
    nodes[32]=(AI_tdstNodeInterpret){0};
}

int main(void)
{
    OsoSeatFrame f;
    uint64_t lease;
    void *checkpoint;
    for (int fault=0;fault<RETURN_CASES;fault++) survivor(fault);
    for (int fault=0;fault<GUEST_CASES;fault++) guest_survivors(fault);
    movie_cases();
    flight_roundtrip();
    for (int fault=0;fault<CRASH_CASES;fault++) default_crash(fault);
    for (unsigned roster=3;roster<=15;roster=roster*2+1) {
        setup(roster);
        assert(oso_razor_recovery_physical());
        NEXT=a+24;
        assert(!oso_razor_recovery_physical());
        NEXT=NULL;
        a[24].mind.mounted=1;
        assert(!oso_razor_recovery_physical());
        a[24].mind.mounted=0;
        f=prepare();
        assert(!oso_razor_recovery_physical());
        assert(oso_razor_recovery_apply(&seats,&f)==1 && oso_razor_recovery_physical());
        fly();
        assert(!oso_razor_recovery_physical());
        for (unsigned i=1;i<4;i++) {
            assert(!!oso_razor_recovery_staged(guest+i)==!!(roster&(1u<<i)));
            assert(!seats.slot[i].current);
        }
        oso_razor_recovery_pilot_lost();
        assert(oso_razor_recovery_vehicle()==a+24 && !spawned && !dropped);
        a[20].mind.to=12;
        oso_razor_recovery_activate(a+20,a+55);
        assert(!oso_razor_recovery_vehicle());
        edge(55,1,6,4);
        MAIN=a+1;
        ground=1;
        for (unsigned i=0;i<14;i++) tick();
        assert(!oso_razor_recovery_physical());
        assert(!spawned && oso_razor_recovery_staged(guest+1));
        g_stEngineStructure.szLevelName="End_10";
        assert(oso_razor_recovery_template(&seats,MAIN)==MAIN && !oso_razor_recovery_active());
    }
    setup(14);
    movie();
    queue(1);
    install();
    assert(oso_razor_recovery_vehicle()==a+24 && !oso_player_actor(1));
    guest[2].linked=1;
    guest[3].attached=1;
    dead=2;
    tick();
    assert(!oso_razor_recovery_staged(guest+1) && !oso_razor_recovery_staged(guest+2) &&
           !oso_razor_recovery_staged(guest+3));
    setup(3);
    movie();
    edge(51,4,8,1); /* wrong rule */
    presence(2,202,202);
    tick();
    assert(!spawned && !seats.slot[2].actor && oso_razor_recovery_staged(guest+1));
    lease=seats.slot[2].lease;
    MAIN=a+24;
    tick();
    assert(!oso_razor_recovery_vehicle() && lease==seats.slot[2].lease);
    f=prepare();
    f.lease[2]++;
    assert(!oso_razor_recovery_apply(&seats,&f) && !spawned);
    setup(3);
    movie();
    queue(0);
    STEP++;
    install();
    assert(!oso_razor_recovery_vehicle() && oso_razor_recovery_staged(guest+1));
    setup(3);
    fly();
    a[24].mind.mounted=0;
    tick();
    a[24].mind.mounted=1;
    tick();
    assert(!oso_razor_recovery_vehicle() && oso_razor_recovery_staged(guest+1));
    seats.revision++;
    assert(!oso_razor_recovery_active());
    setup(7);
    movie();
    guest[1].st.ucHitPoints=7;
    guest[1].st.ucHitPointsMax=21;
    guest[2].st.ucHitPoints=9;
    lease=seats.slot[1].lease;
    presence(1,101,0);
    presence(3,203,203);
    tick();
    assert(!spawned && dropped==1 && seats.reserved[1]==lease && !seats.slot[3].actor);
    presence(1,101,101); /* same socket cannot recover */
    queue(0);
    install();
    dismount();
    ground=1;
    sector=&inactive;
    for (unsigned i=0;i<12;i++) tick();
    assert(!spawned);
    sector=&root;
    for (unsigned i=0;i<11;i++) tick();
    assert(!spawned);
    guest[2].interaction=1;
    tick();
    assert(!spawned && dropped==1);
    guest[2].interaction=0;
    fail=4;
    f=prepare();
    assert(oso_razor_recovery_apply(&seats,&f)==-2 && oso_razor_recovery_active());
    assert(!oso_razor_recovery_physical());
    assert(seats.slot[2].restore_hp==9 && !seats.slot[1].actor);
    fail=0;
    tick();
    assert(!oso_razor_recovery_active() && !seats.slot[1].actor && seats.slot[3].actor);
    assert(oso_razor_recovery_physical());
    assert(guest[2].st.ucHitPoints==9 && guest[3].st.ucHitPoints==30);
    presence(1,101,301);
    for (unsigned i=0;i<12;i++) tick();
    assert(seats.slot[1].actor && seats.slot[1].lease==lease &&
           guest[1].st.ucHitPoints==7 && guest[1].st.ucHitPointsMax==21);
    setup(3);
    fly();
    guest[1].st.ucHitPoints=4;
    presence(1,101,0);
    tick();
    presence(1,402,402);
    tick();
    dismount();
    ground=1;
    for (unsigned i=0;i<12;i++) tick();
    assert(!oso_razor_recovery_active() && guest[1].st.ucHitPoints==30);
    setup(3);
    fly();
    crash();
    checkpoint=&a[18].obj;
    assert(!oso_razor_recovery_native_loss(a+24,nodes+14,checkpoint,checkpoint,1));
    assert(!oso_razor_recovery_native_loss(a+24,nodes+15,checkpoint,checkpoint,1));
    setup(3);
    fly();
    presence(2,202,202);
    crash();
    assert(!oso_razor_recovery_loss_present());
    assert(oso_razor_recovery_native_loss(a+24,nodes+15,checkpoint,checkpoint,1));
    assert(oso_razor_recovery_loss_present()==4);
    assert(!oso_razor_recovery_native_loss(a+24,nodes+15,checkpoint,checkpoint,1));
    wipe=1;
    assert(!oso_razor_recovery_vehicle());
    setup(14);
    fly();
    crash();
    a[1].st.ucHitPoints=0;
    edge(24,20,19,1);
    tick();
    assert(oso_rr.phase==OSO_RR_WAIT && !oso_razor_recovery_loss_present());
    edge(1,44,45,1);
    g_ucIsInMacro=1;
    g_p_stTreeMacro=nodes+27;
    nodes[27]=(AI_tdstNodeInterpret){39,{0},{&death_macro}};
    death[6]=(AI_tdstNodeInterpret){4,{92},{NULL}};
    assert(oso_razor_recovery_native_loss(a+1,death+9,&a[1].obj,NULL,1));
    assert(!oso_razor_recovery_native_loss(a+1,death+9,&a[1].obj,NULL,1));
    setup(9);
    {
        OsoRule e={"Rhop_10",18,15,17,1,1,3};
        a[18].reflex=3;
        oso_razor_recovery_edge(a+18,&e,3);
    }
    assert(oso_razor_recovery_active() && !oso_razor_recovery_vehicle());
    NEXT=a+24;
    a[24].mind.mounted=1;
    edge(24,1,13,2);
    install();
    assert(oso_razor_recovery_vehicle()==a+24 && oso_razor_recovery_staged(guest+3));
    gp_stDynamicWorld=&inactive;
    assert(!oso_razor_recovery_active() && !oso_razor_recovery_vehicle());
    return 0;
}
