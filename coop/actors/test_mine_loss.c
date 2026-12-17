/* Isolated C11 fixture with the real ride adapter and PC enums.
 * Add patched/Rayman2.exe/include to the system include path. */
#include <assert.h>
#include "oso_actor_io.h"
#include <AI/EnumAct.h>
#include <AI/EnumCond.h>
#include <AI/EnumFild.h>
#include <AI/EnumFunc.h>
#include <AI/EnumKey.h>
#include <AI/EnumOper.h>
#include <AI/EnumProc.h>
#include <AI/EnumVar.h>
#include <AI/AI_Struc.h>
#include <AI/EnumType.h>
#if !defined(_MSC_VER) && !defined(__cdecl)
#define __cdecl
#endif

typedef struct AI_tdstNodeInterpret_ {
    union { long lValue; void *p_stEngObjValue; struct AI_tdstMacro_ *p_stMacro; } uParam;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct AI_tdstMacro_ { Tree *p_stInitTree,*p_stCurrentTree; } AI_tdstMacro;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct AI_tdstScriptAI_ { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    void *p_stCurrentComport,*p_stPrevComport;
} AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    AI_tdstAIModel *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,ucHitPointsMax,ulCustomBits;
    void *h_SuperObject;
} Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct { Brain *h_Brain; Std *h_StandardGame; } tdstEngineObject;
typedef struct Actor {
    struct Actor *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    Std st;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstAIModel model;
    AI_tdstScriptAI table,*script;
    AI_tdstComport actions[46];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*schema;
    AI_tdstDsgVarInfo fields[115];
    char bytes[770];
} HIE_tdstSuperObject;
typedef struct {
    char level[16]; long actor,family,model; int reflex; unsigned long from,to;
} OsoRule;
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536, OSO_ENCOUNTER_DEFEATED=3 };
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber,ulCurrentTimerCount; } stEngineTimer;
} g_stEngineStructure;
#define FRAME g_stEngineStructure.stEngineTimer.ulTrameNumber
#define NOW g_stEngineStructure.stEngineTimer.ulCurrentTimerCount
static struct { int active; } oso_world_preview;
static HIE_tdstSuperObject root,inactive,hero,guest,ship,global,cp,other;
static HIE_tdstSuperObject *gp_stDynamicWorld,*gp_stInactiveDynamicWorld,*registered;
static AI_tdstIntelligence *g_p_stIntelligence;
AI_tdstNodeInterpret *g_p_stTreeMacro;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule,oso_visit_started,oso_stage;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,paused,scene,host,reconnecting;
static unsigned roster,combat,dead,word;
static unsigned long owner[4];
static OsoSeats seats;
static const char *expected;
static const char *expect_map(const char *key) { assert(!strcmp(key,"OSO_EXPECT_MAP")); return expected; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==18 ? "MIC_NefVolee" : NULL; }
static void *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *a) { return &a->obj; }
static Std *oso_std(HIE_tdstSuperObject *a) { return a ? &a->st : NULL; }
static int oso_director_host(void) { return host; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_world_required(void) { return registered!=NULL; }
static HIE_tdstSuperObject *oso_credit_world(void) { return registered; }
static int oso_world_cell_value(unsigned index,unsigned *v)
{ assert(index==30); *v=word; return registered==&global; }
static int oso_scene_active(void) { return scene; }
static int oso_party_paused(void) { return paused; }
static int oso_control_sequence(void) { return 0; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_encounter_waiting(void) { return 0; }
static int oso_life_wiped(void) { return roster && (roster&dead)==roster; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_combat_roster(void) { return combat; }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned oso_campaign_live(unsigned active)
{ (void)active; return roster&combat&~dead&~(hero.st.ucHitPoints ? 0u : 1u); }
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static void *oso_player_actor(unsigned seat)
{ return roster&oso_seat_bit(seat) ? oso_seat_actor(&seats,seat) : NULL; }
static uint64_t oso_actor_generation(unsigned seat) { return seats.slot[seat-1].lease; }
static int oso_reflex(void *actor,int r) { return actor==&hero && r==2; }
static int oso_comport_id(AI_tdstScriptAI *t,void *value,unsigned long *id)
{
    for (unsigned i=0;i<t->ulNbComport;++i)
        if (value==(AI_tdstComport *)t->p_stComport+i) { *id=i+1; return 1; }
    return 0;
}
static void oso_ai_observe(void *actor,unsigned rule,const char *event,int value)
{ (void)actor; (void)rule; (void)event; (void)value; }
#define OSO_MINE_IMPLEMENTATION
#include "oso_mine_ride.h"
#define getenv expect_map
#include "oso_mine_loss.h"
#undef getenv

static AI_tdstNodeInterpret damage[2],body[6],hand[6],death[18],hit;
static Tree flight[2],fall[2],delay,trees[12];
static AI_tdstMacro macros[12];
static AI_tdstListOfMacro list;

static void init(HIE_tdstSuperObject *a,long uid,long family,long model,
                 unsigned count,unsigned size,unsigned fields,unsigned current)
{
    *a=(HIE_tdstSuperObject){0};
    a->hFatherDyn=&root;
    a->st=(Std){uid-1,family,model,GAM_C_Active,10,30,0,a};
    a->obj=(tdstEngineObject){&a->brain,&a->st};
    a->brain.p_stMind=&a->mind;
    a->mind=(AI_tdstMind){&a->model,&a->ai,NULL,&a->mem};
    a->table=(AI_tdstScriptAI){a->actions,count};
    a->script=&a->table;
    a->ai=(AI_tdstIntelligence){&a->script,a->actions+current-1,NULL};
    a->vars=(AI_tdstDsgVar){a->fields,size,fields};
    a->schema=&a->vars;
    a->mem=(AI_tdstDsgMem){&a->schema,a->bytes};
}

static void setup(unsigned seat,unsigned hp,unsigned keys)
{
    /* PC depth, tag and operand values from qa.mine_loss_profiles. */
    static const AI_tdstNodeInterpret i8[]={
        {{0},1,5},{{200},2,12},{{0},1,0},{{7},2,1},{{43},3,3},{{0},4,23},
        {{0},3,13},{{8},1,0},{{92},2,4},{{12},3,2},{{0},4,23},{{29},4,11},
        {{12},3,2},{{0},4,23},{{29},4,11},{{9},1,0},{{79},2,4},{{0},0,8}
    };
    static const AI_tdstNodeInterpret i6[]={
        {{0},1,5},{{1000},2,12},{{0},1,39},{{5},1,4},{{0},2,23},{{3},2,12}
    };
    static const AI_tdstNodeInterpret m5[]={
        {{200},1,4},{{0},2,23},{{0},2,9},{{83},1,4},{{0},2,23},{{0},0,8}
    };
    OsoMineRide *s=&oso_mine;
    HIE_tdstSuperObject *target=&cp,*ray=&hero;
    unsigned i=seat-1;
    oso_mine_loss_reset();
    oso_mine_reset();
    seats=(OsoSeats){0};
    memset(&g_stEngineStructure,0,sizeof g_stEngineStructure);
    expected="Mine_10";
    strcpy(g_stEngineStructure.szLevelName,expected);
    FRAME=100;
    NOW=23000;
    g_stEngineStructure.g_hMainActor=&ship;
    host=oso_visit_started=1;
    dead=paused=scene=reconnecting=oso_world_preview.active=oso_stage=ucIsInSchedule=0;
    GAM_g_bEngineFrozen=GAM_g_bInGameMenu=0;
    init(&hero,1,0,0,46,523,115,11);
    init(&ship,19,14,18,8,87,20,2);
    init(&guest,65537,0,0,46,523,115,2);
    init(&global,3,2,2,2,770,68,1);
    init(&cp,seat%2 ? 34 : 37,18,26,6,33,9,3);
    registered=&global;
    gp_stDynamicWorld=&root;
    gp_stInactiveDynamicWorld=&inactive;
    root.hFirstElementDyn=&ship;
    ship.hNextBrotherDyn=&global;
    global.hNextBrotherDyn=&hero;
    hero.hNextBrotherDyn=&guest;
    inactive.hFirstElementDyn=&cp;
    cp.hFatherDyn=&inactive;
    guest.st.ucMiscFlags|=GAM_C_Always;
    hero.st.ulCustomBits=GAM_C_CustBitNoAI;
    hero.st.ucHitPoints=hp;
    hero.fields[9]=(AI_tdstDsgVarInfo){519,2};
    hero.bytes[519]=100;
    cp.fields[0]=(AI_tdstDsgVarInfo){0,9};
    memcpy(cp.bytes,&ray,sizeof ray);
    global.fields[29]=(AI_tdstDsgVarInfo){80,9};
    memcpy(global.bytes+80,&target,sizeof target);
    word=0x80000001u|(keys<<1);
    ship.fields[3]=(AI_tdstDsgVarInfo){12,9};
    ship.fields[10]=(AI_tdstDsgVarInfo){86,2};
    ship.fields[11]=(AI_tdstDsgVarInfo){85,2};
    ship.fields[17]=(AI_tdstDsgVarInfo){72,5};
    ship.st.ucHitPointsMax=ship.bytes[86]=60;
    ship.st.ucHitPoints=0;
    memcpy(ship.bytes+72,&NOW,4);
    memcpy(hand,m5,sizeof m5);
    memcpy(body,i6,sizeof i6);
    memcpy(death,i8,sizeof i8);
    hand[1].uParam.p_stEngObjValue=hand[4].uParam.p_stEngObjValue=&hero.obj;
    body[4].uParam.p_stEngObjValue=death[5].uParam.p_stEngObjValue=&hero.obj;
    death[10].uParam.p_stEngObjValue=death[13].uParam.p_stEngObjValue=&global.obj;
    list=(AI_tdstListOfMacro){macros,12};
    ship.model.p_stListOfMacro=&list;
    damage[1]=(AI_tdstNodeInterpret){{0},1,39};
    damage[1].uParam.p_stMacro=macros+10;
    body[2].uParam.p_stMacro=macros+5;
    trees[5].p_stNodeInterpret=hand;
    trees[10].p_stNodeInterpret=&hit;
    macros[5]=(AI_tdstMacro){trees+5,trees+5};
    macros[10]=(AI_tdstMacro){trees+10,trees+10};
    flight[1].p_stNodeInterpret=damage;
    fall[0].p_stNodeInterpret=body;
    delay.p_stNodeInterpret=death;
    ship.actions[1]=(AI_tdstComport){flight,2};
    ship.actions[5]=(AI_tdstComport){fall,2};
    ship.actions[7]=(AI_tdstComport){&delay,1};
    s->native=&seats;
    seats.local=1;
    seats.slot[0].actor=seats.hero=seats.ops.context=s->hero=&hero;
    if (i) seats.slot[i].actor=&guest;
    s->world=&root;
    s->ship=&ship;
    s->session=seats.session=101;
    s->revision=seats.revision=7;
    s->ticket=seats.tick=90;
    s->phase=OSO_MINE_RIDING;
    s->frame=FRAME;
    s->behavior=2;
    s->pilot=s->authorized=seat;
    roster=combat=oso_seat_bit(seat);
    s->connection[i]=s->owner[i]=owner[i]=119;
    s->lease[i]=seats.slot[i].lease=201;
    g_p_stIntelligence=&ship.ai;
    g_ucNRule=2;
    g_ucIsInMacro=1;
    g_p_stTreeMacro=damage+1;
}

static void edge(unsigned from,unsigned to)
{
    OsoRule r={"Mine_10",19,14,18,0,from,to};
    ship.ai.p_stPrevComport=ship.actions+from-1;
    ship.ai.p_stCurrentComport=ship.actions+to-1;
    oso_mine_edge(&ship,&r);
    oso_mine_loss_edge(&ship,&r);
}

static void fall_wait(void)
{
    edge(2,5);
    assert(!oso_mine.authorized && !oso_mine_pilot());
    g_ucNRule=1;
    g_ucIsInMacro=0;
    g_p_stTreeMacro=NULL;
    edge(5,6);
    oso_mine_loss_wait(&ship,body+2,1000);
}

static void resume_fall(void)
{
    NOW+=1000;
    FRAME+=60;
    oso_mine.frame=FRAME;
    oso_mine.ticket=++seats.tick;
    g_ucIsInMacro=1;
    g_p_stTreeMacro=body+2;
    g_stEngineStructure.g_hNextMainActor=&hero;
}

static void crash(void)
{
    fall_wait();
    resume_fall();
}

static void swap(void *cursor)
{
    oso_mine_swap(&ship);
    oso_mine_loss_swap(&ship,cursor);
    g_ucIsInMacro=0;
    g_p_stTreeMacro=NULL;
    /* The native procedure runs after P83 and before I6r2. */
    hero.st.ucHitPoints=hero.st.ucHitPoints>3 ? hero.st.ucHitPoints-3 : 0;
    if (word&4u) word&=~4u;
    else if (word&2u) word^=6u;
    g_ucNRule=2;
}

static void install(void)
{
    ++FRAME;
    NOW+=16;
    g_stEngineStructure.g_hMainActor=&hero;
    g_stEngineStructure.g_hNextMainActor=NULL;
    assert(oso_mine_template(&seats,&hero)==&hero);
}

static void delay_start(void)
{
    edge(6,8);
    g_ucNRule=1;
    oso_mine_loss_wait(&ship,death+2,200);
}

static void armed(unsigned seat,unsigned hp,unsigned keys,int early_install)
{
    setup(seat,hp,keys);
    crash();
    swap(hand+5);
    assert(oso_mine_loss.state==OSO_ML_SWAP && !dead);
    if (early_install) install();
    delay_start();
    unsigned long start=NOW;
    if (!early_install) install();
    assert(oso_mine.phase==OSO_MINE_LANDING && oso_mine_loss.state==OSO_ML_WAIT8);
    NOW=start+200;
    FRAME+=12;
}

static int placement(void)
{
    return oso_mine_native_loss(&ship,death+15,1,&cp.obj,&cp.obj);
}
static int plain(void)
{
    return oso_mine_native_loss(&ship,death+17,0,NULL,NULL);
}

/* P2 piloting with P3 aboard. Use actual reservation/removal/reallocation
 * instead of mutating the proof. A returning owner gets a different clone. */
static HIE_tdstSuperObject returned;
static uint64_t serial=300;
static void transit_drop(void *ctx,unsigned seat,void *actor)
{
    HIE_tdstSuperObject *prev=seat==2 ? &hero : &guest;
    assert(ctx==&hero && prev->hNextBrotherDyn==actor);
    prev->hNextBrotherDyn=((HIE_tdstSuperObject *)actor)->hNextBrotherDyn;
    ((HIE_tdstSuperObject *)actor)->hFatherDyn=NULL;
}

static void *transit_spawn(void *ctx,unsigned seat,uint64_t lease)
{
    assert(ctx==&hero && lease && (seat==2 || seat==3));
    init(&returned,65540,0,0,46,523,115,2);
    returned.st.ucMiscFlags|=GAM_C_Always;
    returned.hNextBrotherDyn=hero.hNextBrotherDyn;
    hero.hNextBrotherDyn=&returned;
    return &returned;
}

static void transit_frame(unsigned seat,unsigned long generation)
{
    unsigned i=seat-1;
    OsoSeatFrame f;
    unsigned long gen[4]={0,119,120,0};
    gen[i]=generation;
    ++FRAME;
    assert(oso_mine_template(&seats,g_stEngineStructure.g_hMainActor)==&hero);
    if (generation) roster|=1u<<i;
    else roster&=~(1u<<i);
    combat=roster;
    oso_host_presence(&seats,i,owner[i],owner[i],roster,&serial);
    oso_actor_frame(&f,&seats,roster|1u,0,&serial);
    assert(oso_mine_prepare(&seats,&f) && !(f.ready&6));
    assert(oso_seats_apply(&seats,&f)==1);
    oso_mine_applied(NULL,NULL,gen);
    assert(!oso_mine_pilot() && !oso_mine.authorized && oso_mine.pilot==2);
    assert(oso_mine_route(&ship,0)==1);
}

enum { DOWN, LOST, BACK, FAST, NEW_OWNER, BAD_LEASE, LOST_WITNESS, LATE_WITNESS,
       STALE_SOCKET, WRONG_CURSOR, REPLACED_WITNESS, ROTATED_WITNESS, DEAD_WITNESS,
       SOCKET_ONLY, ZERO_ONLY, END_CASES };

static int transit(unsigned hp,unsigned seat,int late,int path)
{
    int ok;
    setup(2,hp,1);
    init(&other,65538,0,0,46,523,115,2);
    other.st.ucMiscFlags|=GAM_C_Always;
    guest.hNextBrotherDyn=&other;
    owner[0]=owner[3]=0;
    seats.ops.spawn=transit_spawn;
    seats.ops.drop=transit_drop;
    seats.localLease=seats.slot[0].lease=200;
    seats.slot[2].actor=&other;
    seats.slot[2].lease=oso_mine.lease[2]=202;
    owner[2]=oso_mine.owner[2]=oso_mine.connection[2]=120;
    roster=combat=6;
    if (path==LATE_WITNESS) oso_mine.lease[2]=oso_mine.owner[2]=0;
    fall_wait();
    assert(oso_mine_loss.state==OSO_ML_WAIT6);
    if (late) {
        resume_fall();
        swap(hand+5);
        delay_start();
        install();
    }
    if (path==DOWN || path==ZERO_ONLY) {
        if (path==DOWN) dead=oso_seat_bit(seat);
        oso_std(oso_player_actor(seat))->ucHitPoints=0;
        transit_frame(seat,owner[seat-1]);
    } else if (path==FAST) {
        transit_frame(seat,130);
    } else if (path==SOCKET_ONLY) {
        ++oso_mine.connection[1]; /* No applied generation. */
    } else {
        transit_frame(seat,0);
        assert(!oso_player_actor(seat) && seats.reserved[seat-1]==199+seat);
        if (path==BACK || path==STALE_SOCKET) {
            transit_frame(seat,path==BACK ? 130 : owner[seat-1]);
            assert(oso_player_actor(seat)==&returned && oso_mine_staged(&returned));
        }
        if (path==NEW_OWNER) owner[1]++;
        if (path==BAD_LEASE) ++seats.reserved[1];
        if (path==LOST_WITNESS) hero.hNextBrotherDyn=NULL;
        if (path==REPLACED_WITNESS) owner[2]++;
        if (path==ROTATED_WITNESS) ++oso_mine.connection[2];
        if (path==DEAD_WITNESS) dead=4;
    }
    if (!late) {
        resume_fall();
        swap(hand+5);
        delay_start();
        install();
    }
    NOW+=200;
    FRAME+=12;
    assert(oso_mine.phase==OSO_MINE_LANDING && oso_mine.pilot==2 &&
           !oso_mine_pilot() && !oso_mine_snapshot_pilot() && !oso_mine.authorized);
    ok=path==WRONG_CURSOR ? oso_mine_native_loss(&ship,death+16,0,NULL,NULL) :
       hp>3 ? placement() : plain();
    assert(!placement() && !plain());
    return ok;
}

static int transit_cases(void)
{
    int failed=0,rejected=0,invalid=0;
    for (unsigned hp=3;hp<=4;hp++) for (int late=0;late<=1;late++) {
        for (unsigned seat=2;seat<=3;seat++) for (int path=DOWN;path<=FAST;path++) {
            if (!transit(hp,seat,late,path)) {
                printf("MISS P%u %s during I%d -> P%d\n",seat,
                       path==DOWN ? "down" : path==LOST ? "lost" : path==BACK ? "back" : "fast",
                       late ? 8 : 6,hp>3 ? 92 : 79);
                ++failed;
            }
        }
        for (int path=NEW_OWNER;path<END_CASES;path++) {
            if (transit(hp,2,late,path)) {
                printf("UNEXPECTED path %d during I%d -> P%d\n",path,late ? 8 : 6,hp>3 ? 92 : 79);
                ++invalid;
            } else ++rejected;
        }
    }
    printf("Mine transit: %d/32 callbacks accepted, %d/%d invalid attempts rejected\n",
           32-failed,rejected,rejected+invalid);
    return failed+invalid;
}

int main(void)
{
    AI_tdstNodeInterpret copy[18];
    for (unsigned seat=1;seat<=4;seat++) for (unsigned keys=0;keys<4;keys++)
        for (unsigned hp=1;hp<=5;hp++) {
            armed(seat,hp,keys,keys%2);
            assert(oso_mine_loss.holder==(seat==1 ? &hero : &guest));
            assert(!dead && !oso_mine_native_loss(&hero,death+17,0,NULL,NULL));
            assert(!oso_mine_native_loss(&guest,death+15,1,&cp.obj,&cp.obj));
            assert(!oso_mine_native_loss(&other,death+17,0,NULL,NULL));
            assert(hp>3 ? placement() : plain());
            assert(!plain() && !placement() && !oso_mine_loss.state);
            assert(hero.st.ucHitPoints==(hp>3 ? hp-3 : 0) && guest.st.ucHitPoints==10);
            assert(word==(0x80000001u|(keys==3 ? 2u : keys==1 ? 4u : 0u)));
        }
    armed(3,10,1,0);
    roster=combat=5;
    assert(placement()); /* passenger P1 does not become pilot */
    armed(1,3,0,0);
    assert(!placement() && !plain());
    armed(4,4,0,0);
    assert(!plain() && !placement());
    armed(2,3,0,0);
    assert(!oso_mine_native_loss(&ship,death+17,0,&cp.obj,NULL));
    armed(2,10,3,0);
    assert(!oso_mine_native_loss(&ship,death+15,1,&cp.obj,&other.obj) && !placement());
    armed(2,10,3,0);
    assert(!oso_mine_native_loss(&ship,death+15,1,NULL,&cp.obj));
    armed(2,10,3,0);
    assert(!oso_mine_native_loss(&ship,death+15,1,&cp,&cp));
    armed(2,10,3,0);
    memcpy(copy,death,sizeof copy);
    assert(!oso_mine_native_loss(&ship,copy+15,1,&cp.obj,&cp.obj));
    armed(2,10,3,0);
    delay.p_stNodeInterpret=copy;
    assert(!oso_mine_native_loss(&ship,copy+15,1,&cp.obj,&cp.obj));
    armed(1,3,3,0);
    assert(!oso_mine_native_loss(&ship,death+16,0,NULL,NULL));
    armed(1,3,0,0);
    owner[0]++;
    assert(!plain()); /* the native zero-HP exception cannot override ownership */
    armed(1,2,0,0);
    dead=1;
    roster=combat=5;
    assert(!plain());
    setup(3,9,1);
    crash();
    swap(hand+5);
    delay_start();
    NOW+=200;
    assert(!placement()); /* still queued */
    setup(3,9,1);
    crash();
    swap(hand+5);
    ++hero.st.ucHitPoints;
    delay_start();
    assert(!oso_mine_loss.state);
    setup(3,9,1);
    crash();
    swap(hand+5);
    word^=2;
    delay_start();
    assert(!oso_mine_loss.state);
    setup(3,9,1);
    crash();
    swap(hand+5);
    edge(6,8);
    g_ucNRule=1;
    oso_mine_loss_wait(&ship,death+2,199);
    assert(!oso_mine_loss.state);
    setup(3,9,1);
    crash();
    swap(hand+4);
    assert(!oso_mine_loss.state);
#define NO_SWAP(change) do { setup(3,9,0); crash(); change; swap(hand+5); assert(!oso_mine_loss.state); } while (0)
    NO_SWAP(--NOW);
    NO_SWAP(NOW=5);
    NO_SWAP(oso_mine.ticket--);
    NO_SWAP(g_p_stTreeMacro=body+1);
    NO_SWAP(g_ucIsInMacro=0);
    NO_SWAP(body[2].uParam.p_stMacro=macros+4);
    NO_SWAP(hand[4].uParam.p_stEngObjValue=&guest.obj);
    NO_SWAP(body[5].uParam.lValue=2);
    NO_SWAP(g_stEngineStructure.g_hNextMainActor=&guest);
    NO_SWAP(oso_mine_loss_reset());
#undef NO_SWAP
#define NO_ARM(change) do { setup(3,9,0); change; crash(); assert(!oso_mine_loss.state); } while (0)
    NO_ARM(ship.bytes[72]++);
    NO_ARM(ship.bytes[86]=54);
    NO_ARM(ship.st.ucHitPoints=6);
    NO_ARM(g_p_stTreeMacro=damage);
    NO_ARM(g_ucNRule=1);
    NO_ARM(oso_mine.pilot=0);
    NO_ARM(body[1].uParam.lValue=999);
    NO_ARM(guest.st.ucHitPoints=0);
    NO_ARM(guest.st.h_SuperObject=&hero);
    NO_ARM(oso_mine.owner[2]=0);
#undef NO_ARM
#define REJECT(change) do { armed(3,7,3,0); change; assert(!placement() && !placement()); } while (0)
    REJECT(--NOW);
    REJECT(NOW=1);
    REJECT(FRAME=1);
    REJECT(oso_mine.swap++);
    REJECT(g_stEngineStructure.g_hMainActor=&guest);
    REJECT(g_stEngineStructure.g_hNextMainActor=&ship);
    REJECT(oso_mine_reset());
    REJECT(oso_mine_loss_reset());
    REJECT(oso_visit_started=0);
    REJECT(oso_world_preview.active=1);
    REJECT(registered=&other);
    REJECT(gp_stDynamicWorld=&other);
    REJECT(gp_stInactiveDynamicWorld=&other);
    REJECT(root.hFirstElementDyn=&global);
    REJECT(guest.hFatherDyn=NULL);
    REJECT(hero.hNextBrotherDyn=NULL);
    REJECT(inactive.hFirstElementDyn=NULL);
    REJECT(other=ship; guest.hNextBrotherDyn=&other);
    REJECT(cp.st.otObjectPersonalType=37);
    REJECT(cp.st.otObjectModelType=27);
    REJECT(memset(cp.bytes,0,sizeof(void *)));
    REJECT(memset(global.bytes+80,0,sizeof(void *)));
    REJECT(global.fields[29].eDsgVarTypeId=5);
    REJECT(global.fields[29].ulOffsetInDsgMem=769);
    REJECT(word^=4);
    REJECT(hero.st.ucHitPoints=0);
    REJECT(guest.st.ucHitPoints=0);
    REJECT(oso_mine.pilot=1);
    REJECT(seats.session++);
    REJECT(seats.revision++);
    REJECT(seats.slot[2].lease++);
    REJECT(owner[2]++);
    REJECT(seats.slot[2].actor=&hero);
    REJECT(oso_mine.connection[2]++);
    REJECT(oso_mine.vacant=4);
    REJECT(roster=1);
    REJECT(combat=1);
    REJECT(dead=4);
    REJECT(oso_stage=OSO_ENCOUNTER_DEFEATED);
    REJECT(expected="Ski_60");
    REJECT(strcpy(g_stEngineStructure.szLevelName,"Mine_20"));
    REJECT(host=0);
    REJECT(paused=1);
    REJECT(reconnecting=1);
    REJECT(scene=1);
    REJECT(g_p_stIntelligence=&hero.ai);
    REJECT(g_ucNRule=2);
    REJECT(g_ucIsInMacro=1);
    REJECT(ucIsInSchedule=1);
    REJECT(ship.ai.p_stPrevComport=ship.actions);
    REJECT(ship.actions[7].ucNbRules=2);
    REJECT(death[5].uParam.p_stEngObjValue=&guest.obj);
    REJECT(death[8].uParam.lValue=79);
    REJECT(death[10].uParam.p_stEngObjValue=&hero.obj);
    REJECT(death[14].uParam.lValue=28);
    REJECT(death[16].ucDepth=1);
    REJECT(edge(8,2));
#undef REJECT
    puts("Mine_10: verified delayed P92/P79, guest ownership, timing and one-shot fallback");
    return transit_cases()!=0;
}
