/* Isolated C11 fixture. Real seat allocation, presence and input history;
 * no game, generated headers, mailboxes or linked engine. */
#include <assert.h>
#include "oso_mine_ride.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

typedef struct {
    char level[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to;
} OsoRule;
typedef struct { unsigned ucDepth,eType; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,ucHitPointsMax,ulCustomBits;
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
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*model;
    AI_tdstDsgVarInfo fields[115];
    char bytes[523];
    int terminal;
} HIE_tdstSuperObject;
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=0x10000, E_ti_MacroRef=39,
       eDsgVarType_0To255=2, eDsgVarType_Integer=5, eDsgVarType_Perso=9 };
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static HIE_tdstSuperObject world,other,hero,ship,twin,guest[4],*gp_stDynamicWorld;
static AI_tdstIntelligence *g_p_stIntelligence;
static AI_tdstNodeInterpret board[22],back[3],*g_p_stTreeMacro;
static Tree launch[2],loss[2];
static unsigned g_ucNRule,ucIsInSchedule,g_ucIsInMacro;
static int host,oso_visit_started,scene,sequence,paused,reconnecting,reflex;
static unsigned roster,deaths,combat,spawned,dropped,fail;
static unsigned long owners[4],connections[4];
static OsoSeats seats;
static uint64_t serial;
static OsoInputAge inputs[4];
static const char *name;
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==18 ? name : NULL; }
static tdstEngineObject *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *a) { return &a->obj; }
static Std *oso_std(HIE_tdstSuperObject *a) { return &a->st; }
static int oso_director_host(void) { return host; }
static int oso_director_map_equal(const char *a,const char *b) { return !_stricmp(a,b); }
static int oso_scene_active(void) { return scene; }
static int oso_control_sequence(void) { return sequence; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return roster && (roster&deaths)==roster; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static int oso_reflex(void *p,int r) { return p==&hero && r==reflex; }
static HIE_tdstSuperObject *oso_player_actor(unsigned seat)
{
    return roster&oso_seat_bit(seat) ? oso_seat_actor(&seats,seat) : NULL;
}
static uint64_t oso_actor_generation(unsigned seat)
{
    return oso_player_actor(seat) ? seats.slot[seat-1].lease : 0;
}
static unsigned oso_campaign_live(unsigned active)
{
    unsigned live=roster&combat&~deaths;
    for (unsigned i=0;i<4;i++) {
        HIE_tdstSuperObject *a=oso_player_actor(i+1);
        if (!a || a->terminal || !a->st.ucHitPoints || a->st.otObjectFamilyType ||
            a->st.otObjectModelType || (a->st.ucMiscFlags&GAM_C_DesactivateAtAll) ||
            (active && !(a->st.ucMiscFlags&GAM_C_Active))) live&=~(1u<<i);
    }
    return live;
}
static int oso_comport_id(AI_tdstScriptAI *table,void *value,unsigned long *id)
{
    for (unsigned i=0;i<table->ulNbComport;i++)
        if (value==table->p_stComport+i) { *id=i+1; return 1; }
    return 0;
}
#define OSO_MINE_IMPLEMENTATION
#include "oso_mine_ride.h"

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    HIE_tdstSuperObject *a=guest+seat-1;
    assert(ctx==&hero && seat>=2 && seat<=4 && lease);
    if (seat==fail) return NULL;
    ++spawned;
    a->st=hero.st;
    a->st.h_SuperObject=a;
    a->st.otObjectPersonalType=65536+seat;
    a->st.ucMiscFlags=GAM_C_Active|GAM_C_Always;
    a->terminal=0;
    return a;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==&hero && actor==guest+seat-1);
    ++dropped;
}
static void presence(unsigned ready,unsigned seat,unsigned long owner)
{
    unsigned i=seat-1;
    oso_host_presence(&seats,i,owners[i],owner,ready,&serial);
    owners[i]=owner;
    roster=ready;
}
static void sample(unsigned seat,unsigned long gen,unsigned long seq,unsigned keys)
{
    inputs[seat-1]=(OsoInputAge){seq,gen,0,1,!!gen,1,keys,0};
}
static int route(void *actor)
{
    return oso_mine_route(actor,(int)oso_extra_seat(&seats,actor));
}
static int tick(HIE_tdstSuperObject *main)
{
    OsoSeatFrame frame;
    OsoInputAge applied[4]={0};
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_stEngineStructure.g_hMainActor=main;
    g_stEngineStructure.g_hNextMainActor=NULL;
    assert(oso_mine_template(&seats,main)==&hero);
    if (!seats.hero) {
        OsoSeatOps ops={&hero,spawn,drop};
        ++serial;
        assert(oso_seats_open(&seats,ops,&hero,1,serial,serial,1));
    }
    oso_actor_frame(&frame,&seats,roster|1u,0,&serial);
    int hold=oso_mine_prepare(&seats,&frame);
    for (unsigned i=1;i<4;i++) frame.keys[i]=inputs[i].raw;
    int result=oso_seats_apply(&seats,&frame);
    assert(result==(fail ? -2 : 1));
    if (result==1) {
        for (unsigned i=1;i<4;i++) {
            OsoSeat *p=seats.slot+i;
            if (p->actor && (frame.ready&(1u<<i)) && p->current==frame.keys[i])
                applied[i]=inputs[i];
            if (p->actor && p->restore_hp) {
                guest[i].st.ucHitPoints=p->restore_hp;
                guest[i].st.ucHitPointsMax=p->restore_max;
                p->restore_hp=p->restore_max=0;
            }
        }
        if (oso_mine_active()) oso_mine_applied(inputs,applied,connections);
    }
    return hold;
}
static void init(HIE_tdstSuperObject *a,long uid,long family,long model,
                 unsigned count,unsigned size,unsigned fields,unsigned current)
{
    *a=(HIE_tdstSuperObject){0};
    a->hFatherDyn=&world;
    a->st=(Std){uid-1,family,model,GAM_C_Active,12,30,0,a};
    a->obj.h_Brain=&a->brain;
    a->brain.p_stMind=&a->mind;
    a->mind=(AI_tdstMind){&a->ai,NULL,&a->mem};
    a->table=(AI_tdstScriptAI){a->actions,count};
    a->script=&a->table;
    a->ai=(AI_tdstIntelligence){&a->script,a->actions+current-1};
    a->vars=(AI_tdstDsgVar){a->fields,size,fields};
    a->model=&a->vars;
    a->mem=(AI_tdstDsgMem){&a->model,a->bytes};
}
static void start(unsigned mask)
{
    oso_mine_reset();
    oso_seats_close(&seats);
    memset(&g_stEngineStructure,0,sizeof g_stEngineStructure);
    strcpy(g_stEngineStructure.szLevelName,"mine_10");
    gp_stDynamicWorld=&world;
    host=oso_visit_started=1;
    paused=reconnecting=scene=sequence=0;
    roster=mask;
    combat=15;
    deaths=fail=dropped=spawned=0;
    init(&hero,1,0,0,46,523,115,11);
    init(&ship,19,14,18,8,87,20,1);
    world.hFirstElementDyn=&hero;
    hero.hNextBrotherDyn=&ship;
    hero.st.ulCustomBits=GAM_C_CustBitNoAI;
    hero.fields[9]=(AI_tdstDsgVarInfo){519,2};
    hero.bytes[519]=9;
    reflex=2;
    name="MIC_NefVolee";
    ship.st.ucHitPoints=90;
    ship.st.ucHitPointsMax=100;
    ship.fields[3]=(AI_tdstDsgVarInfo){12,9};
    ship.fields[10]=(AI_tdstDsgVarInfo){86,2};
    ship.fields[11]=(AI_tdstDsgVarInfo){85,2};
    ship.fields[17]=(AI_tdstDsgVarInfo){72,5};
    ship.bytes[86]=6;
    board[21]=back[2]=(AI_tdstNodeInterpret){1,39};
    launch[1].p_stNodeInterpret=board;
    loss[0].p_stNodeInterpret=back;
    ship.actions[0]=(AI_tdstComport){launch,2};
    ship.actions[5]=(AI_tdstComport){loss,2};
    g_p_stTreeMacro=board+21;
    g_p_stIntelligence=&ship.ai;
    ucIsInSchedule=0;
    g_ucNRule=2;
    g_ucIsInMacro=1;
    for (unsigned i=0;i<4;i++) {
        owners[i]=connections[i]=(roster&(1u<<i)) ? 101+i : 0;
        sample(i+1,connections[i],1,0);
    }
    assert(!tick(&hero) && !oso_mine_active() && route(&ship)==1);
}
static void edge(unsigned from,unsigned to)
{
    OsoRule r={"Mine_10",19,14,18,0,from,to};
    ship.ai.p_stCurrentComport=ship.actions+to-1;
    oso_mine_edge(&ship,&r);
}
static void queue(void)
{
    g_stEngineStructure.g_hNextMainActor=&ship;
    oso_mine_swap(&ship);
    assert(oso_mine.phase==OSO_MINE_QUEUED);
    ship.st.ucHitPoints=ship.st.ucHitPointsMax=60;
    ship.bytes[86]=0;
    edge(1,2);
    assert(oso_mine.phase==OSO_MINE_PENDING && !oso_mine_vehicle() && !oso_mine_pilot());
}
static void flight(void)
{
    start(15);
    uint64_t session=seats.session,lease=oso_actor_generation(2);
    guest[1].st.ucHitPoints=5;
    guest[1].st.ucHitPointsMax=21;
    scene=1;
    hero.bytes[519]=100;
    queue();
    assert(route(guest+1)==-1 && tick(&ship) && route(&ship)==1);
    assert(oso_mine_snapshot_pilot()==1 && !oso_mine_pilot());
    scene=0;
    sample(1,101,2,8);
    assert(tick(&ship) && oso_mine_vehicle()==&ship && oso_mine_pilot()==1);
    assert(route(&ship)==0 && route(&hero)==0 && route(&other)==0);
    for (unsigned i=1;i<4;i++) assert(route(guest+i)==-1 && oso_mine_staged(guest+i));
    inputs[0].age=15;
    assert(tick(&ship) && route(&ship)==1 && oso_mine_pilot()==1);
    sample(1,0,3,4); /* original native keyboard */
    assert(tick(&ship) && route(&ship)==0);
    connections[0]=110;
    assert(tick(&ship) && route(&ship)==1);
    sample(1,110,1,4);
    assert(tick(&ship) && route(&ship)==1);
    sample(1,110,2,0);
    assert(tick(&ship) && route(&ship)==1);
    sample(1,110,3,4);
    assert(tick(&ship) && route(&ship)==0);
    ship.st.ucHitPoints=54;
    ship.bytes[86]=6;
    for (int i=0;i<4;i++) {
        ship.st.ulCustomBits=1ul<<27;
        assert(route(&ship)==1 && !oso_mine_pilot() && !oso_mine.authorized);
        edge(2,3);
        assert(tick(&ship) && route(&ship)==1 && oso_mine_snapshot_pilot()==1);
        ship.st.ulCustomBits=0;
        edge(3,4);
        assert(tick(&ship) && !oso_mine.authorized && oso_mine_vehicle()==&ship);
        ++ship.bytes[85];
        edge(4,2);
        sample(1,110,4+i*4,0);
        assert(route(&ship)==1 && tick(&ship) && route(&ship)==1);
        sample(1,110,5+i*4,4);
        assert(tick(&ship) && route(&ship)==0);
        if (!i) {
            ship.st.ulCustomBits=1ul<<28;
            assert(route(&ship)==1);
            edge(2,7);
            assert(tick(&ship) && !oso_mine_pilot() && oso_mine_snapshot_pilot()==1);
            ship.st.ulCustomBits=0;
            edge(7,2);
            sample(1,110,6,0);
            assert(tick(&ship) && route(&ship)==1);
            sample(1,110,7,4);
            assert(tick(&ship) && route(&ship)==0);
        }
    }
    sequence=-1;
    assert(route(&ship)==1);
    ship.st.ucMiscFlags=0;
    assert(tick(&ship) && oso_mine_active() && route(guest+1)==-1);
    assert(seats.session==session && oso_actor_generation(2)==lease && spawned==3 && !dropped);
    assert(guest[1].st.ucHitPoints==5 && guest[1].st.ucHitPointsMax==21 &&
           hero.st.ucHitPoints==12 && hero.st.ucHitPointsMax==30);
}
static void takeover(void)
{
    start(15);
    queue();
    assert(tick(&ship) && route(&ship)==0);
    deaths=1;
    assert(route(&ship)==1);
    sample(2,102,2,32);
    assert(tick(&ship) && oso_mine_pilot()==2 && route(&ship)==1);
    sample(2,102,3,8);
    assert(tick(&ship) && route(&ship)==1);
    sample(2,102,4,0);
    assert(tick(&ship) && route(&ship)==1); /* old release edge */
    sample(2,102,5,8|32);
    assert(tick(&ship) && route(&ship)==2 && oso_seat_key(&seats,2,32)==1);
    deaths=0;
    assert(tick(&ship) && route(&ship)==2 && oso_seat_key(&seats,2,32)==2);
    inputs[1].age=15;
    assert(tick(&ship) && route(&ship)==1 && oso_mine_pilot()==2);
    sample(2,102,5,0);
    assert(tick(&ship) && route(&ship)==1); /* same seq, changed keys */
    sample(2,102,4,0);
    assert(tick(&ship) && route(&ship)==1);
    sample(2,102,6,0);
    inputs[1].sampled=0;
    assert(tick(&ship) && route(&ship)==1);
    sample(2,102,7,0);
    inputs[1].age=1;
    assert(tick(&ship) && route(&ship)==1);
    sample(2,102,8,0);
    assert(tick(&ship) && route(&ship)==2);
    connections[1]=115;
    assert(tick(&ship) && route(&ship)==1);
    sample(2,115,1,32);
    assert(tick(&ship) && route(&ship)==1);
    sample(2,115,2,0);
    assert(tick(&ship) && route(&ship)==1 && tick(&ship) && route(&ship)==2);
    paused=1;
    assert(route(&ship)==1);
    paused=0;
    reconnecting=1;
    assert(route(&ship)==1);
    reconnecting=0;
    guest[1].terminal=1;
    assert(route(&ship)==1);
    hero.st.ucHitPoints=0;
    combat=11;
    assert(tick(&ship) && oso_mine_pilot()==4);
    guest[3].st.ucHitPoints=31;
    assert(!oso_mine_snapshot_pilot() && route(&ship)==1);
    assert(tick(&ship) && !oso_mine_pilot());
}
static void sparse(void)
{
    start(4);
    uint64_t lease=oso_actor_generation(3);
    guest[2].st.ucHitPoints=3;
    guest[2].st.ucHitPointsMax=21;
    queue();
    assert(tick(&ship) && !oso_player_actor(1) && route(&ship)==3);
    sample(3,103,2,32);
    presence(12,4,104);
    fail=4;
    assert(tick(&ship) && route(&ship)==1);
    fail=0;
    assert(tick(&ship) && route(&ship)==3 && route(guest+3)==-1);
    guest[2].st.ucHitPoints=2;
    presence(8,3,103);
    connections[2]=0;
    assert(tick(&ship) && route(&ship)==1 && !oso_mine_pilot());
    presence(12,3,103);
    connections[2]=103;
    sample(3,103,3,0);
    assert(tick(&ship) && route(&ship)==1 && oso_actor_generation(3)==lease);
    assert(guest[2].st.ucHitPoints==2 && guest[2].st.ucHitPointsMax==21);
    assert(tick(&ship) && route(&ship)==1);
    connections[2]=107;
    sample(3,107,1,0);
    assert(tick(&ship) && route(&ship)==3);
    presence(12,3,109);
    connections[2]=109;
    sample(3,109,1,0);
    assert(tick(&ship) && route(&ship)==1 && oso_actor_generation(3)!=lease);
    assert(!oso_mine_pilot() && route(guest+2)==-1 && guest[2].st.ucHitPoints==12);
}
static void handback(unsigned seat,int early)
{
    start(seat==1 ? 3 : 6);
    queue();
    assert(tick(&ship) && oso_mine_pilot()==seat);
    ship.st.ucHitPoints=0;
    ship.bytes[86]=60;
    edge(2,5);
    assert(tick(&ship) && !oso_mine_pilot() && route(&ship)==1);
    edge(5,6);
    assert(tick(&ship) && oso_mine_snapshot_pilot()==seat);
    g_p_stTreeMacro=back+2;
    g_ucNRule=1;
    g_stEngineStructure.g_hNextMainActor=&hero;
    oso_mine_swap(&ship);
    assert(oso_mine.phase==OSO_MINE_RETURN && oso_mine_snapshot_pilot()==seat);
    assert(!oso_mine_vehicle() && !oso_mine_pilot() && route(&ship)==1);
    g_stEngineStructure.g_hNextMainActor=&other;
    assert(!oso_mine_snapshot_pilot());
    g_stEngineStructure.g_hNextMainActor=&hero;
    hero.st.ucHitPoints=seat==1 ? 0 : 9; /* native M5 penalty after queue */
    if (early) edge(6,8);
    assert(tick(&hero) && oso_mine.phase==OSO_MINE_LANDING);
    if (!early) edge(6,8);
    for (int i=0;i<20;i++) assert(tick(&hero) && route(guest+1)==-1);
    assert(oso_mine.phase==OSO_MINE_LANDING && oso_mine.pilot==seat &&
           !oso_mine_snapshot_pilot() && !oso_mine_pilot() && !dropped);
    oso_mine_reset();
    assert(!oso_mine_active() && route(guest+1)==2);
}
static void guards(void)
{
    for (int i=0;i<20;i++) {
        start(3);
        g_stEngineStructure.g_hNextMainActor=&ship;
        switch (i) {
        case 0: ship.st.otObjectFamilyType=13; break; /* Rodeo */
        case 1: ship.st.otObjectPersonalType=26; break; /* Ski */
        case 2: name="Other"; break;
        case 3: ship.st.h_SuperObject=&hero; break;
        case 4: ship.st.ucMiscFlags|=GAM_C_Always; break;
        case 5: ship.st.ulCustomBits=GAM_C_CustBitNoAI; break;
        case 6: hero.st.ulCustomBits=0; break;
        case 7: hero.bytes[519]=0; break;
        case 8: reflex=4; break;
        case 9: ship.vars.ulSize=86; break;
        case 10: ship.fields[10].ulOffsetInDsgMem=85; break;
        case 11: ship.fields[11].eDsgVarTypeId=5; break;
        case 12: ship.table.ulNbComport=7; break;
        case 13: ship.hFatherDyn=&other; break;
        case 14: twin=ship; ship.hNextBrotherDyn=&twin; break;
        case 15: g_p_stTreeMacro=board+20; break;
        case 16: g_ucNRule=1; break;
        case 17: g_p_stIntelligence=&hero.ai; break;
        case 18: g_stEngineStructure.g_hNextMainActor=&hero; break;
        case 19: hero.hNextBrotherDyn=NULL; break;
        }
        oso_mine_swap(&ship);
        assert(!oso_mine_active());
        edge(1,2);
        assert(tick(&ship) && route(&ship)==1 && !oso_mine_snapshot_pilot());
        assert(seats.hero==&hero && route(guest+1)==-1 && !dropped);
    }
    start(3);
    queue();
    assert(!tick(&hero) && !oso_mine_vehicle()); /* overwritten queue */
    start(3);
    queue();
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(tick(&ship) && !oso_mine_vehicle() && route(&ship)==1);
    start(3);
    queue();
    assert(tick(&ship) && route(&ship)==0);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(route(&ship)==1);
    assert(tick(&ship) && route(&ship)==0);
    g_stEngineStructure.g_hNextMainActor=&hero;
    oso_mine_swap(&ship); /* healthy ship cannot hand back */
    assert(oso_mine.phase==OSO_MINE_BLOCKED && !oso_mine_snapshot_pilot());
    start(3);
    queue();
    assert(tick(&ship));
    edge(2,6); /* no lethal edge */
    assert(oso_mine.phase==OSO_MINE_BLOCKED);
    for (int i=0;i<4;i++) {
        start(3);
        queue();
        assert(tick(&ship));
        if (!i) gp_stDynamicWorld=&other;
        else if (i==1) ++seats.revision;
        else if (i==2) ++seats.session;
        else oso_visit_started=0;
        assert(!oso_mine_active() && !oso_mine_template(&seats,&ship) && route(&ship)==1);
    }
    strcpy(g_stEngineStructure.szLevelName,"Ball");
    assert(oso_mine_template(&seats,&ship)==&ship && route(&ship)==0);
}
int main(void)
{
    flight();
    takeover();
    sparse();
    handback(1,1);
    handback(2,0);
    guards();
    oso_seats_close(&seats);
    puts("PASS Mine_10: native swaps, staged seats, pilot rearm, docks and loss handback");
    return 0;
}
