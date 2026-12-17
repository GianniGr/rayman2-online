/* Isolated C11 fixture. Use patched/Rayman2.exe/include as a system
 * include directory for the PC enums. No engine objects are linked. */
#include <assert.h>
#include "oso_actor_io.h"
#include <AI/EnumType.h>
#include <AI/EnumKey.h>
#include <AI/EnumCond.h>
#include <AI/EnumProc.h>
#include <AI/EnumFild.h>
#include <AI/EnumVar.h>

typedef struct {
    union { long lValue; void *p_stEngObjValue; } uParam;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    void *p_stCurrentComport,*p_stPrevComport;
} AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer,*p_cDsgMemBufferInit; } AI_tdstDsgMem;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,ucHitPointsMax;
    void *h_SuperObject;
} Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct Actor {
    struct Actor *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    Std st;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstScriptAI table,*script;
    AI_tdstComport actions[46];
    Tree rules[2];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*model;
    AI_tdstDsgVarInfo fields[115];
    char bytes[523],initial[523];
} HIE_tdstSuperObject;
typedef struct {
    char level[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to;
} OsoRule;
typedef int OsoStand;
typedef struct { void *hero; unsigned stable; OsoStand floor; } OsoShellRide;
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1, OSO_ENCOUNTER_DEFEATED=3 };
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber,ulCurrentTimerCount; } stEngineTimer;
    int transferring;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static HIE_tdstSuperObject hero,guest,skier,snake,world,twin,*gp_stDynamicWorld;
static AI_tdstIntelligence *g_p_stIntelligence;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,oso_visit_started,oso_stage;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,paused,scene,host,registered;
static unsigned roster,dead;
static unsigned terminal;
static unsigned oso_hero_terminal(void *actor) { return actor==&hero ? terminal : 0; }
static unsigned oso_dead_mask(void) { return dead; }
static void oso_ai_observe(void *actor,unsigned rule,const char *event,int value)
{ (void)actor; (void)rule; (void)event; (void)value; }
static unsigned long owner[4];
static OsoSeats seats;
static const char *expected;
static const char *expect_map(const char *key) { assert(!strcmp(key,"OSO_EXPECT_MAP")); return expected; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{
    return id==35 ? "MIC_Ski_Rayman" : "MIC_Ski_Serpent";
}
static void *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *a) { return &a->obj; }
static Std *oso_std(HIE_tdstSuperObject *a) { return &a->st; }
static int oso_director_host(void) { return host && !g_stEngineStructure.transferring; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_world_required(void) { return registered; }
static int oso_scene_active(void) { return scene; }
static int oso_party_paused(void) { return paused; }
static int oso_control_sequence(void) { return 0; }
static int oso_reconnecting(void) { return 0; }
static int oso_encounter_waiting(void) { return 0; }
static int oso_life_wiped(void) { return roster && (roster&dead)==roster; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return roster&~dead; }
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static void *oso_player_actor(unsigned seat)
{
    return roster&oso_seat_bit(seat) ? oso_seat_actor(&seats,seat) : NULL;
}
static uint64_t oso_actor_generation(unsigned seat) { return seats.slot[seat-1].lease; }
static int oso_reflex(void *actor,int r) { return actor==&hero && r==2; }
static int oso_shell_floor(OsoShellRide *s) { (void)s; return 0; }
static int oso_shell_release(OsoSeats *s,OsoSeatFrame *f) { (void)s; (void)f; return 0; }
static int oso_comport_id(AI_tdstScriptAI *t,void *value,unsigned long *id)
{
    for (unsigned i=0;i<t->ulNbComport;++i)
        if (value==(AI_tdstComport *)t->p_stComport+i) { *id=i+1; return 1; }
    return 0;
}
#define OSO_SKI_IMPLEMENTATION
#include "oso_ski_ride.h"
#define getenv expect_map
#include "oso_ski_loss.h"
#undef getenv

static AI_tdstNodeInterpret hand[77],timeout[9];
static void init(HIE_tdstSuperObject *a,long uid,long family,long model,
                 unsigned count,unsigned size,unsigned fields,unsigned current)
{
    *a=(HIE_tdstSuperObject){0};
    a->hFatherDyn=&world;
    a->st=(Std){uid-1,family,model,GAM_C_Active,10,30,a};
    a->obj.h_Brain=&a->brain;
    a->brain.p_stMind=&a->mind;
    a->mind=(AI_tdstMind){&a->ai,&a->mem};
    a->table=(AI_tdstScriptAI){a->actions,count};
    a->script=&a->table;
    a->ai=(AI_tdstIntelligence){&a->script,a->actions+current-1,NULL};
    a->vars=(AI_tdstDsgVar){a->fields,size,fields};
    a->model=&a->vars;
    a->mem=(AI_tdstDsgMem){&a->model,a->bytes,a->initial};
}

static void setup(unsigned seat)
{
    /* PC node values independent of the enums used in the adapter. */
    static const AI_tdstNodeInterpret rule[]={
        {{0},1,0},{{0},2,1},{{0},3,11},{{48},3,1},{{15},4,11},
        {{10000},4,12},{{8},1,0},{{79},2,4},{{0},0,8}
    };
    OsoSkiRide *s=&oso_ski;
    unsigned i=seat-1;
    oso_ski_reset();
    oso_ski_loss_reset();
    seats=(OsoSeats){0};
    memset(&g_stEngineStructure,0,sizeof g_stEngineStructure);
    expected="Ski_60";
    strcpy(g_stEngineStructure.szLevelName,expected);
    g_stEngineStructure.stEngineTimer.ulTrameNumber=100;
    g_stEngineStructure.g_hMainActor=&skier;
    g_stEngineStructure.g_hNextMainActor=&hero;
    host=registered=oso_visit_started=1;
    dead=terminal=0;
    paused=scene=oso_world_preview.active=oso_stage=g_ucIsInMacro=ucIsInSchedule=0;
    GAM_g_bEngineFrozen=GAM_g_bInGameMenu=0;
    init(&hero,1,0,0,46,523,115,11);
    init(&skier,36,20,26,14,59,15,11);
    init(&snake,37,21,27,6,83,17,4);
    init(&guest,65537,0,0,46,523,115,2);
    guest.st.ucMiscFlags|=GAM_C_Always;
    gp_stDynamicWorld=&world;
    world.hFirstElementDyn=&skier;
    skier.hNextBrotherDyn=&snake;
    hero.fields[9]=(AI_tdstDsgVarInfo){519,2};
    hero.bytes[519]=100;
    skier.fields[0]=(AI_tdstDsgVarInfo){0,9};
    snake.fields[0]=(AI_tdstDsgVarInfo){82,0};
    snake.fields[3]=(AI_tdstDsgVarInfo){4,9};
    snake.fields[15]=(AI_tdstDsgVarInfo){64,5};
    snake.bytes[82]=1;
    s->serpent=&snake;
    s->skier=s->expected=&skier;
    memcpy(skier.bytes,&s->serpent,sizeof s->serpent);
    memcpy(snake.bytes+4,&s->skier,sizeof s->skier);
    memcpy(snake.initial,snake.bytes,83);
    hand[10]=(AI_tdstNodeInterpret){{83},1,4};
    hand[11]=(AI_tdstNodeInterpret){{0},2,23};
    hand[11].uParam.p_stEngObjValue=&hero.obj;
    hand[12]=(AI_tdstNodeInterpret){{200},1,4};
    hand[13]=hand[11];
    hand[14]=(AI_tdstNodeInterpret){{0},2,9};
    memcpy(timeout,rule,sizeof rule);
    skier.actions[10]=(AI_tdstComport){skier.rules,2};
    skier.rules[1].p_stNodeInterpret=hand;
    snake.actions[2]=(AI_tdstComport){snake.rules,2};
    snake.rules[1].p_stNodeInterpret=timeout;
    s->native=&seats;
    seats.local=1;
    seats.slot[0].actor=seats.hero=seats.ops.context=s->hero=&hero;
    seats.slot[2].actor=&guest;
    s->world=&world;
    s->profile=60;
    s->session=seats.session=101;
    s->revision=seats.revision=7;
    s->ticket=seats.tick=90;
    s->phase=OSO_SKI_RIDING;
    s->frame=100;
    s->pilot=seat;
    roster=oso_seat_bit(seat);
    s->owner[i]=owner[i]=119;
    s->lease[i]=seats.slot[i].lease=201;
    g_p_stIntelligence=&skier.ai;
    g_ucNRule=2;
}

static void handback(void)
{
    oso_ski_swap(&skier);
    oso_ski_loss_swap(&skier,hand+12);
    assert(!oso_ski_pilot() && oso_ski.phase==OSO_SKI_RETURN);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_stEngineStructure.g_hMainActor=&hero;
    g_stEngineStructure.g_hNextMainActor=NULL;
    assert(oso_ski_main(&seats,&hero)==&hero && oso_ski.phase==OSO_SKI_LANDING);
    hero.ai.p_stCurrentComport=hero.actions+2;
}
static void timer(unsigned from)
{
    OsoRule r={"Ski_60",37,21,27,0,from,3};
    uint32_t start=23000;
    snake.ai.p_stPrevComport=snake.actions+from-1;
    snake.ai.p_stCurrentComport=snake.actions+2;
    memcpy(snake.bytes+64,&start,sizeof start);
    g_p_stIntelligence=&snake.ai;
    g_ucNRule=1;
    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount=start;
    oso_ski_edge(&snake,&r);
    oso_ski_loss_edge(&snake,&r);
    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount=start+10000;
    g_ucNRule=2;
}
static void armed(unsigned seat)
{
    setup(seat);
    handback();
    timer(5);
    assert(oso_ski_loss.timed);
}

/* The procedure bridge must retain the actual caller on fallback. */
static void *normal;
static int dispatch(void *actor,void *next,int placement)
{
    normal=NULL;
    if (!placement && oso_ski_native_loss(actor,next)) return 1;
    normal=actor;
    return 0;
}
static void fallen(int notify)
{
    OsoRule fall={"Ski_60",1,0,0,0,15,22};
    setup(1);
    roster=15;
    handback();
    oso_ski_loss_edge(&hero,&fall);
    terminal=22;
    timer(5);
    assert(oso_ski_loss.timed && oso_ski_loss.fall);
    if (notify) assert(!dispatch(&hero,NULL,0) && normal==&hero);
    dead=1;
    hero.st.ucHitPoints=0;
}
int main(void)
{
    AI_tdstNodeInterpret copy[9];
    OsoRule remount={"Ski_60",37,21,27,0,3,2};
    fallen(1);
    assert(dispatch(&snake,timeout+8,0));
    assert(!dispatch(&snake,timeout+8,0));
    fallen(0);
    assert(!dispatch(&snake,timeout+8,0));
    fallen(1);
    seats.slot[0].lease++;
    assert(!dispatch(&snake,timeout+8,0));
    fallen(1);
    terminal=0;
    assert(!dispatch(&snake,timeout+8,0));
    fallen(1);
    dead=0;
    assert(!dispatch(&snake,timeout+8,0));
    for (unsigned seat=1;seat<=3;seat+=2) {
        armed(seat);
        assert(oso_ski_loss.holder==(seat==1 ? &hero : &guest));
        assert(!dispatch(&hero,timeout+8,0) && normal==&hero);
        assert(!dispatch(&guest,timeout+8,0) && normal==&guest);
        assert(!dispatch(&skier,timeout+8,0) && normal==&skier);
        assert(!dispatch(&snake,timeout+8,1) && normal==&snake);
        assert(dispatch(&snake,timeout+8,0) && !normal);
        assert(!dispatch(&snake,timeout+8,0) && normal==&snake);
    }
    setup(1);
    timer(5);
    assert(!dispatch(&snake,timeout+8,0));
    setup(1);
    handback();
    timer(1);
    assert(!dispatch(&snake,timeout+8,0));
    setup(1);
    oso_ski_swap(&skier);
    oso_ski_loss_swap(&skier,hand+12);
    assert(oso_ski_loss.seat==1);
    timer(5); /* still queued; no confirmed main promotion */
    assert(!oso_ski_loss.seat && !dispatch(&snake,timeout+8,0));
    setup(1);
    oso_ski_swap(&skier);
    oso_ski_loss_swap(&skier,hand+11);
    assert(!oso_ski_loss.seat);
    setup(1);
    hand[11].uParam.p_stEngObjValue=&guest.obj;
    handback();
    timer(5);
    assert(!dispatch(&snake,timeout+8,0));
    for (unsigned i=9;i<=14;i+=5) {
        setup(1);
        skier.ai.p_stCurrentComport=skier.actions+i-1;
        handback();
        assert(!oso_ski_loss.seat);
    }
    setup(1);
    hero.bytes[519]=99;
    handback();
    assert(!oso_ski_loss.seat);
    armed(1);
    memcpy(copy,timeout,sizeof copy);
    assert(!dispatch(&snake,copy+8,0) && !dispatch(&snake,timeout+8,0));
#define REJECT(change) do { armed(3); change; assert(!dispatch(&snake,timeout+8,0)); } while (0)
    REJECT(--g_stEngineStructure.stEngineTimer.ulCurrentTimerCount);
    REJECT(g_stEngineStructure.stEngineTimer.ulCurrentTimerCount=1);
    REJECT(snake.bytes[64]++);
    REJECT(snake.bytes[82]=0);
    REJECT(snake.initial[82]=0);
    REJECT(snake.fields[15].eDsgVarTypeId=7);
    REJECT(memset(snake.bytes+4,0,sizeof(void *)));
    REJECT(memset(snake.initial+4,0,sizeof(void *)));
    REJECT(memset(skier.bytes,0,sizeof(void *)));
    REJECT(g_p_stIntelligence=&skier.ai);
    REJECT(g_ucNRule=1);
    REJECT(ucIsInSchedule=1);
    REJECT(g_ucIsInMacro=1);
    REJECT(snake.ai.p_stPrevComport=snake.actions);
    REJECT(timeout[5].uParam.lValue=9000);
    REJECT(timeout[7].uParam.lValue=92);
    REJECT(timeout[6].ucDepth=2);
    REJECT(timeout[8].eType=4);
    REJECT(oso_ski_loss_edge(&snake,&remount));
    REJECT(g_stEngineStructure.g_hNextMainActor=&skier);
    REJECT(g_stEngineStructure.g_hMainActor=&guest);
    REJECT(g_stEngineStructure.transferring=1);
    REJECT(oso_world_preview.active=1);
    REJECT(registered=0);
    REJECT(expected="Ski_10");
    REJECT(strcpy(g_stEngineStructure.szLevelName,"Ski_10"));
    REJECT(gp_stDynamicWorld=&twin);
    REJECT(twin=snake; snake.hNextBrotherDyn=&twin);
    REJECT(host=0);
    REJECT(oso_visit_started=0);
    REJECT(paused=1);
    REJECT(oso_stage=OSO_ENCOUNTER_DEFEATED);
    REJECT(oso_ski_reset());
    REJECT(seats.session++);
    REJECT(seats.revision++);
    REJECT(oso_ski.pilot=1);
    REJECT(guest.st.h_SuperObject=&hero);
    REJECT(guest.st.ucHitPoints=0);
    REJECT(owner[2]++);
    REJECT(seats.slot[2].lease++);
    REJECT(twin=guest; twin.st.h_SuperObject=&twin; seats.slot[2].actor=&twin);
    REJECT(dead=4);
#undef REJECT
    puts("Ski_60 native loss: exact handback, timeout, identity and ordinary fallback passed");
    return 0;
}
