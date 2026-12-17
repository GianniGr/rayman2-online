/* Isolated host fixture. Real seat lifecycle; synthetic engine, inputs and
 * AI edges. Nothing here loads a level or executes a retail script. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "oso_seats.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { GAM_C_DesactivateAtAll=1, GAM_C_Activable=2, GAM_C_Active=4, GAM_C_Always=16,
       E_EM_ModePlaying=1, OSO_ENCOUNTER_DEFEATED=5, eDsgVarType_Boolean=0,
       eDsgVarType_Integer=5, OTI_ReinitTheMap=2 };
typedef struct { unsigned long ulOffsetInDsgMem; int eDsgVarTypeId,eSaveType,eInitType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { char *p_cDsgMemBuffer; AI_tdstDsgVar **p_p_stDsgVar; } AI_tdstDsgMem;
typedef struct { unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; unsigned long p_stCurrentComport; } AI_tdstIntelligence;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct {
    void *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
typedef struct {
    void *hFatherDyn,*hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
} HIE_tdstSuperObject;
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
typedef struct { union { short swKeyWord,swKey; } u_ElementUnion; } IPT_tdstKeyWordElement;
typedef struct {
    unsigned ulNumberOfKeyWordElement;
    IPT_tdstKeyWordElement *d_stKeyWordElementArray;
} IPT_tdstEntryElement;
typedef struct { const char *level; long actor,family,model; int reflex; unsigned long from,to; } OsoRule;
static HIE_tdstSuperObject world,other,adult,controller,runner,pool[4],*gp_stDynamicWorld=&world;
static struct {
    const char *szLevelName;
    int eEngineMode;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static AI_tdstScriptAI tables[]={{14},{3},{7}},*scripts[]={tables,tables+1,tables+2};
static AI_tdstIntelligence menu_ai={scripts,1},menu_reflex={scripts+1,3},race_ai={scripts+2,1};
static char buffer[100];
static AI_tdstDsgVarInfo fields[18];
static AI_tdstDsgVar layout={fields,100,18},*descriptor=&layout;
static AI_tdstDsgMem storage={buffer,&descriptor};
static AI_tdstMind menu_mind={&menu_ai,&menu_reflex,&storage},baby={&race_ai,NULL,NULL};
static Brain brains[]={{&menu_mind},{&baby}};
static OsoSeats seats;
static OsoSeatFrame frame;
static unsigned long owners[4];
static unsigned roster,dead,pending,terminal,combat=15;
static int host=1,client,paused,reconnecting,wiped,scene,oso_visit_started=1;
static int oso_cut,oso_outer,oso_entry_actor,oso_final_group,oso_stage;
static const char *expected_map="Bonux",*runner_label="MIC_Bebe_Bonux";
static int oso_seat(void) { return client; }
static const char *oso_level(void) { return "BONUX"; }
static int oso_director_host(void) { return host && !client; }
static int oso_director_map_equal(const char *a,const char *b) { return !_stricmp(a,b); }
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static void oso_type_label(char *name,long id,int kind)
{
    assert((kind==1 && (id==11 || id==12)) || (!kind && id==10));
    snprintf(name,16,"%s",!kind ? "bebe_globox" : id==11 ? "Levelbonux" : runner_label);
}
static int oso_comport_id(AI_tdstScriptAI *table,unsigned long value,unsigned long *rule)
{
    *rule=value;
    return value<=table->ulNbComport;
}
static void *oso_player_actor(int seat)
{
    return (roster&oso_seat_bit(seat)) ? oso_seat_actor(&seats,seat) : NULL;
}
static uint64_t oso_actor_generation(int seat)
{
    return oso_player_actor(seat) ? seats.slot[seat-1].lease : 0;
}
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static unsigned oso_actor_keys(int seat) { return seats.slot[seat-1].current; }
static unsigned primary_keys;
static unsigned long connection;
static unsigned long oso_bonus_sample(unsigned seat,unsigned *keys)
{
    *keys=seat==1 ? primary_keys : oso_actor_keys(seat);
    return connection;
}
static unsigned oso_campaign_live(unsigned active)
{
    unsigned mask=roster&combat&~(dead|pending|terminal);
    for (int i=0;i<4;i++) {
        Std *st=oso_std(oso_player_actor(i+1));
        if (!st || !st->ucHitPoints || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
            (active && !(st->ucMiscFlags&GAM_C_Active))) mask&=~(1u<<i);
    }
    return mask;
}
static int oso_scene_active(void) { return scene; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_party_paused(void) { return paused; }
static int oso_life_wiped(void) { return wiped; }
static unsigned oso_bound_key(void *entry)
{
    IPT_tdstEntryElement *e=entry;
    return oso_control_bit(e->d_stKeyWordElementArray[1].u_ElementUnion.swKey);
}
static const char *environment(const char *key)
{
    assert(!strcmp(key,"OSO_EXPECT_MAP"));
    return expected_map;
}
#define getenv environment
#define OSO_BONUS_RACE_TEST
#include "oso_bonus_race.h"
#undef getenv

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    HIE_tdstSuperObject *so=pool+seat-1;
    assert(ctx==&adult && lease && seat>=2 && seat<=4);
    *so=(HIE_tdstSuperObject){&world,so,{so,65534+seat,0,0,12,12,GAM_C_Active|GAM_C_Always,0},{NULL}};
    return so;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==&adult && actor==pool+seat-1);
}
static void join(unsigned mask,uint64_t fourth)
{
    roster=mask;
    frame.occupied=frame.ready=mask|1;
    for (unsigned i=0;i<4;i++) {
        owners[i]=(mask&(1u<<i)) ? 101+i : 0;
        frame.lease[i]=(frame.occupied&(1u<<i)) ? (i==3 ? fourth : i+1) : 0;
        frame.keys[i]=0;
    }
    ++frame.tick;
    assert(oso_seats_apply(&seats,&frame)==1);
}
static void input(unsigned primary,unsigned fourth)
{
    frame.keys[3]=fourth;
    ++frame.tick;
    assert(oso_seats_apply(&seats,&frame)==1);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    primary_keys=primary;
    oso_bonus_input();
}
static void edge(unsigned to)
{
    OsoRule rule={"Bonux",12,2,11,0,menu_ai.p_stCurrentComport,to};
    menu_ai.p_stCurrentComport=to;
    oso_bonus_edge(&controller,&rule);
}
static long button(void *actor,short scan,int just,long native)
{
    IPT_tdstKeyWordElement tokens[]={{{-4090}},{{scan}}}; /* signed 0xf006 */
    IPT_tdstEntryElement entry={2,tokens};
    return oso_bonus_button(actor,&entry,just,native);
}
static void start(void)
{
    oso_bonus_reset();
    connection=104;
    adult=(HIE_tdstSuperObject){&world,&adult,{&adult,0,0,0,12,12,6,0x1a000},{NULL}};
    controller=(HIE_tdstSuperObject){&world,&controller,{&controller,11,2,11,0,0,6,0},{brains}};
    runner=(HIE_tdstSuperObject){&world,&runner,{&runner,12,10,12,3,3,6,0},{brains+1}};
    g_stEngineStructure.szLevelName="bonux";
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.g_hMainActor=&adult;
    g_stEngineStructure.g_hNextMainActor=&runner;
    menu_ai.p_stCurrentComport=1;
    menu_reflex.p_stCurrentComport=3;
    memset(buffer,0,sizeof buffer);
    fields[1]=(AI_tdstDsgVarInfo){20,eDsgVarType_Integer,0,4};
    fields[17]=(AI_tdstDsgVarInfo){92,eDsgVarType_Boolean,0,2};
    join(15,4);
}
static void commit(void)
{
    oso_bonus_swap(&controller);
    adult.st.ucMiscFlags=0;
    edge(2);
    assert(oso_bonus_template(&adult)==&adult);
    assert(oso_bonus_stage(pool+1));
    g_stEngineStructure.g_hMainActor=&runner;
    g_stEngineStructure.g_hNextMainActor=NULL;
    assert(oso_bonus_template(&runner)==&adult && oso_bonus_shared_runner());
    menu_reflex.p_stCurrentComport=2;
    input(0,0);
}
static void swap_and_hold(void)
{
    start();
    host=0; oso_bonus_swap(&controller); host=1;
    tables[0].ulNbComport=13; oso_bonus_swap(&controller); tables[0].ulNbComport=14;
    runner_label="OLD_bebe_globox"; oso_bonus_swap(&controller); runner_label="MIC_Bebe_Bonux";
    runner.st.otObjectModelType=18; oso_bonus_swap(&controller); runner.st.otObjectModelType=12;
    controller.st.ucMiscFlags|=GAM_C_Always; oso_bonus_swap(&controller); controller.st.ucMiscFlags=6;
    oso_bonus_swap(pool+2);
    assert(!oso_bonus.world && !oso_bonus_stage(pool+2));
    g_stEngineStructure.g_hMainActor=&runner;
    assert(!oso_bonus_template(&runner)); /* unobserved swap must not clone */
    g_stEngineStructure.g_hMainActor=&adult;
    commit();
    for (int i=0;i<800;i++) {
        input(0,0);
        assert(oso_bonus_template(&runner)==seats.hero);
        for (int j=1;j<=3;j++) assert(oso_bonus_stage(pool+j) && oso_actor_generation(j+1)==(uint64_t)j+1);
    }
    assert(!oso_bonus_stage(&runner) && !oso_bonus_stage(&controller) && !oso_bonus_stage(&adult));
    pool[3].hFatherDyn=&other; assert(!oso_bonus_stage(pool+3)); pool[3].hFatherDyn=&world;
    gp_stDynamicWorld=&other; assert(!oso_bonus_stage(pool+3)); gp_stDynamicWorld=&world;
    join(1,0); assert(!oso_bonus_stage(pool+3));
    join(9,44); assert(oso_bonus_stage(pool+3) && oso_actor_generation(4)==44);
    client=2;
    assert(oso_bonus_template(&runner)==&adult && oso_bonus_stage(pool+3));
    assert(!button(&controller,1,1,0));
    client=0;
    g_stEngineStructure.szLevelName="Seat_11";
    assert(oso_bonus_template(&runner)==&runner && !oso_bonus_stage(pool+3));
    assert(button(&controller,1,1,1));
}
static void menu(void)
{
    input(4096,4096);
    assert(button(&controller,1,1,0));
    assert(!button(&runner,1,1,0) && !button(pool+3,1,1,0) && !button(&controller,0xe,1,0));
    edge(14);
    menu_reflex.p_stCurrentComport=1;
    input(4096,4096);
    assert(button(&controller,1,0,0) && !button(&controller,1,1,0));
    input(0,0);
    assert(!button(&controller,1,0,0));
    edge(13);
}
static int exit_ok(void) { return oso_bonus_map_request(&controller,"Mapmonde",1); }
static void primary_exit(void)
{
    start(); commit();
    input(0,4096); assert(!button(&controller,1,1,0));
    menu();
    buffer[20]=1;
    input(32,0); edge(10);
    assert(exit_ok() && oso_player_actor(1)==&adult);
    assert((oso_campaign_live(0)&1u) && !(oso_campaign_live(1)&1u));
    adult.st.ucHitPoints=0; assert(!exit_ok()); adult.st.ucHitPoints=12;
    adult.st.ucMiscFlags=6; assert(!exit_ok()); adult.st.ucMiscFlags=0;
    assert(exit_ok());
    owners[0]++; assert(!exit_ok());
    input(32,0); assert(!exit_ok());
}
static void sparse_exit(void)
{
    start(); commit();
    input(0,32); assert(!button(&controller,0x39,1,0));
    join(8,41);
    owners[0]=101;
    input(4096,4096); assert(!button(&controller,1,1,0));
    owners[0]=0;
    input(0,4096); assert(!button(&controller,1,1,0));
    input(0,0); input(0,32);
    assert(button(&controller,0x39,1,0));
    edge(3);
    input(0,8); assert(button(&controller,0xcb,0,0));
    edge(4);
    assert(button(&runner,0xcd,1,0) && !button(&runner,0xcb,1,0));
    input(0,8); assert(!button(&runner,0xcd,1,0));
    input(0,4); assert(button(&runner,0xcb,1,0) && !button(&runner,0xcd,1,0));
    menu();
    input(0,2); assert(button(&controller,0xd0,1,0));
    buffer[20]=1;
    input(0,32); assert(button(&controller,0x39,1,0) && !exit_ok());
    assert(oso_bonus_replay(&controller)==0);
    edge(10);
    assert(exit_ok() && !oso_bonus_map_request(&runner,"mapmonde",1));
    assert(!oso_bonus_map_request(&controller,"Mapmonde$1",1));
    assert(!oso_bonus_map_request(&controller,NULL,1) && !oso_bonus_map_request(&controller,"Mapmonde",0));
    buffer[20]=0; assert(!exit_ok()); buffer[20]=1;
    expected_map=NULL; assert(!exit_ok()); expected_map="Bonux";
    pending=8; assert(!exit_ok()); pending=0;
    terminal=8; assert(!exit_ok()); terminal=0;
    combat=7; assert(!exit_ok()); combat=15;
    paused=1; assert(!exit_ok()); paused=0;
    reconnecting=1; assert(!exit_ok()); reconnecting=0;
    wiped=1; assert(!exit_ok()); wiped=0;
    scene=1; assert(!exit_ok()); scene=0;
    g_stEngineStructure.eEngineMode=2; assert(!exit_ok()); g_stEngineStructure.eEngineMode=1;
    runner.st.ucHitPoints=0; assert(!exit_ok()); runner.st.ucHitPoints=3;
    assert(exit_ok());
    join(8,UINT64_C(0x100000029)); assert(!exit_ok());
    input(0,32); assert(!exit_ok()); /* same address, different lease */
    oso_bonus_reset();
    assert(!exit_ok() && !oso_bonus_stage(pool+3));
}
static void reconnect(void)
{
    start(); commit();
    join(8,41);
    input(0,0);
    input(0,4096); assert(button(&controller,1,1,0));
    connection=0;
    input(0,0);
    connection=105;
    input(0,4096); assert(!button(&controller,1,1,0));
    input(0,32); assert(!button(&controller,0x39,1,0));
    input(0,0);
    input(0,32); assert(button(&controller,0x39,1,0));
    join(10,41);
    input(0,0); input(0,32);
    assert(oso_bonus.driver==4 && button(&controller,0x39,1,0));
    connection=106;
    input(0,4096); assert(!button(&controller,1,1,0));
    input(0,0); menu();
    buffer[20]=1;
    input(0,32); edge(10); assert(exit_ok());
    connection=107;
    input(0,0); assert(!exit_ok());
}
static void replay(void)
{
    start(); commit();
    assert(oso_bonus_replay(&adult)==-1 && oso_bonus_replay(pool+1)==-1);
    input(32,0); assert(button(&controller,0x39,1,1));
    edge(3); edge(4);
    controller.st.ulCustomBits|=32;
    edge(12); edge(9); edge(6); edge(7); edge(6); edge(8); edge(6); edge(5);
    input(0,0); input(32,0);
    assert(!oso_bonus_replay(&controller)); /* missing native latch */
    buffer[92]=1;
    fields[17].eInitType=4; assert(!oso_bonus_replay(&controller)); fields[17].eInitType=2;
    fields[17].eSaveType=1; assert(!oso_bonus_replay(&controller)); fields[17].eSaveType=0;
    dead=1; assert(!oso_bonus_replay(&controller)); dead=0;
    assert(oso_bonus_replay(&controller)==1 && !oso_bonus_replay(&controller));
    assert(buffer[92]==1 && !dead && !pending && !exit_ok());
    /* DeadLoop keeps both fixed actors, clears the Always pool and re-runs
     * controller behavior 1. Its init-type-2 replay flag survives. */
    join(1,0);
    assert(oso_bonus_template(&runner)==&adult);
    join(15,55);
    menu_ai.p_stCurrentComport=1; menu_reflex.p_stCurrentComport=3;
    g_stEngineStructure.g_hNextMainActor=&runner;
    commit();
    assert(oso_bonus.replay_only && buffer[92]==1 && oso_bonus_stage(pool+3));
    edge(11); edge(4); edge(5);
    menu();
    input(32,0);
    buffer[92]=0; assert(!oso_bonus_replay(&controller)); buffer[92]=1;
    assert(oso_bonus_replay(&controller)==1 && !exit_ok());
    start(); commit();
    edge(13); buffer[20]=1; input(32,0); edge(10);
    assert(!exit_ok()); /* no 14 -> 13 */
}
int main(void)
{
    OsoSeatOps ops={&adult,spawn,drop};
    frame.session=frame.revision=1;
    assert(oso_seats_open(&seats,ops,&adult,1,1,1,1));
    swap_and_hold();
    primary_exit();
    sparse_exit();
    reconnect();
    replay();
    oso_seats_close(&seats);
    puts("P22 Bonux: fixed swap, staging, driver edges, native menu exit and replay passed");
    return 0;
}
