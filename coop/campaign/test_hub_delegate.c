/* Offline Mapmonde fixture: real seat durations, marker and World guard.
 * No game data, sockets, keyboard injection or campaign files. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../actors/oso_actor_io.h"

#define OSO_DIRECTOR_TEST
#define OSO_HUB_DELEGATE_FIXTURE
enum { E_EM_ModePlaying=1, E_EM_ModeChangeLevel=2, OSO_SCRIPTED_PART=1, OSO_BOSS_FIGHT=2 };
enum { GAM_C_Active=4, GAM_C_DesactivateAtAll=1, GAM_C_Always=16 };
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { MTH3D_tdstVector *hGlobalMatrix; Std data; void *hFatherDyn; } HIE_tdstSuperObject;
typedef struct { int dummy; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned long ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { MTH3D_tdstVector pos; void *sector; } OsoStand;
typedef int DNM_tdstDynamics;
static MTH3D_tdstVector pos;
static HIE_tdstSuperObject players[4], murfy={&pos,{83,28,33,3,3,78}},
    control={&pos,{33,12,13,0,0,110}}, marker={&pos,{13,11,12,0,0,110}};
static struct {
    int eEngineMode;
    char szLevelName[16];
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure={E_EM_ModePlaying,"Mapmonde",{0},players};
static OsoSeats native;
static OsoSeatFrame frame;
static unsigned long owners[4];
static unsigned roster,combat,dead,unlocked,missing,space=32,jump=16;
static int guest,local_first,paused,reconnecting,wiped,bad_label;
static void *terminal;
static const char *expected="Mapmonde";
static const char *test_env(const char *key)
{
    if (!strcmp(key,"OSO_DIR")) return ".";
    if (!strcmp(key,"OSO_CAMPAIGN")) return "1";
    if (!strcmp(key,"OSO_EXPECT_MAP")) return expected;
    if (!strcmp(key,"OSO_LOCAL_FIRST") && local_first) return "1";
    return NULL;
}
#define getenv test_env
static void oso_type_label(char *name,long id,int model)
{
    if (bad_label==id && model) strcpy(name,"wrong");
    else if (id==(model ? 14 : 9)) strcpy(name,model ? "YAM_Lums" : "Lums");
    else if (id==(model ? 13 : 12)) strcpy(name,model ? "JAC_RayMonde" : "RayMMonde");
    else if (id==(model ? 33 : 28)) strcpy(name,model ? "SDZ_MurfyMM" : "murfy");
    else if (id==(model ? 12 : 11)) strcpy(name,model ? "YAM_Pastille" : "pastille");
    else if (model && id==11) strcpy(name,"DS1_ZyvaEnvoieT");
    else strcpy(name,"other");
}
static Std *oso_std(HIE_tdstSuperObject *p) { return p ? &p->data : NULL; }
static int oso_seat(void) { return guest; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_combat_roster(void) { return combat & roster; }
static unsigned oso_dead_mask(void) { return dead; }
static unsigned long oso_owner_id(unsigned i) { assert(i<4); return owners[i]; }
static unsigned oso_hero_terminal(void *actor) { return actor==terminal ? 22u : 0u; }
static void *oso_player_actor(int seat)
{
    return (roster & oso_seat_bit(seat)) ? oso_seat_actor(&native,seat) : NULL;
}
static uint64_t oso_actor_generation(int seat) { return native.slot[seat-1].lease; }
static unsigned oso_actor_keys(int seat) { return native.slot[seat-1].current; }
static unsigned oso_bound_key(void *p) { return *(unsigned *)p; }
/* Exercise the same applied-sample and socket checks as Always.c. */
typedef int OSO_Pad;
static OsoInputAge samples[4];
static const OsoInputAge *oso_axis_sample(unsigned seat) { return samples+seat-1; }
static void oso_reset_pad(OSO_Pad *pad) { *pad=0; }
static FILE *oso_actor_file(const char *name,const char *mode) { (void)name; (void)mode; return NULL; }
static int oso_shell_active(void) { return 0; }
static void oso_shell_connection(unsigned i,unsigned long o,unsigned long g)
{ (void)i; (void)o; (void)g; assert(0); }
#ifndef _WIN32
#define _stricmp strcmp
#endif
#define OSO_SHELL_RIDE_H
#define oso_connected roster
#define oso_owners owners
#define oso_native native
#define oso_applied samples
#include "../actors/oso_driver_pad.h"
#undef oso_applied
#undef oso_native
#undef oso_owners
#undef oso_connected
int oso_world_cell_value(unsigned index,unsigned *value)
{
    if (index==31) { *value=unlocked; return 1; }
    assert(index==30); /* 961: marker 14 */
    *value=unlocked;
    return 1;
}

/* Stub unrelated director services, not the hub guard. */
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
#define HIE_fn_hGetSuperObjectGlobalMatrix(p) ((p)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(p) (p)
#define SECT_fn_hResearchInWhatSectorIAm(root,p) NULL
#define gp_stDynamicWorld NULL
#define oso_boss_identity(p) 0
#define oso_coord(v) 1
#define oso_reflex(p,id) 0
#define oso_life_dyn(p) NULL
#define DNM_M_bDynamicsIsComplexSize(d) 0
#define DNM_M_hDynamicsGetPlatformSO(d) 0
#define DNM_M_bDynamicsIsLockPlatform(d) 0
#define oso_view_place(p,v) 0
#define oso_return_to_support(p,v) 0
#define oso_encounter_begin(k,t) 0
#define oso_encounter_finish(k,t) 0
#define oso_scene_begin(t) 0
#define oso_scene_finish(t) 0
static int oso_life_floor(void *p,OsoStand *s) { (void)p; *s=(OsoStand){0}; return 0; }
int oso_campaign_page_vote(unsigned long token) { (void)token; return 0; }
#include "oso_director.h"
#include "oso_hub_delegate.h"

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    (void)ctx;
    assert(lease && seat>=2 && seat<=4);
    return players+seat-1;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    (void)ctx;
    assert(actor==players+seat-1);
}
static void start(unsigned active)
{
    OsoSeatOps ops={NULL,spawn,drop};
    oso_seats_close(&native);
    oso_director_reset();
    oso_hub_delegate_reset();
    assert(oso_seats_open(&native,ops,players,1,1,1,1));
    frame=(OsoSeatFrame){1,1,0,{1,2,3,4},15,15};
    roster=active;
    combat=15;
    dead=unlocked=missing=0;
    terminal=NULL;
    for (unsigned i=0;i<4;i++) {
        /* Deliberately allocate in reverse order. */
        players[i]=(HIE_tdstSuperObject){&pos,{i ? 65539L-i : 34,9,14,0,0,i ? 126 : 110}};
        owners[i]=(active & (1u<<i)) ? i+1 : 0;
        oso_socket_generation[i]=i+1;
    }
}
static void step(unsigned p2,unsigned p3,unsigned p4)
{
    ++frame.tick;
    frame.keys[1]=p2;
    frame.keys[2]=p3;
    frame.keys[3]=p4;
    assert(oso_seats_apply(&native,&frame)==1);
    for (unsigned i=0;i<4;i++) {
        samples[i]=(OsoInputAge){.seq=(unsigned long)frame.tick,.generation=oso_socket_generation[i],
            .age=(missing&(1u<<i)) ? 15 : 0,.seen=1,.sampled=1,.valid=1,.raw=frame.keys[i]};
    }
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_hub_delegate_tick();
}
static void select_marker(void)
{
    OsoRule edge={"Mapmonde","","",14,11,12,0,2,3,0};
    oso_hub_marker_edge(&marker,&edge);
}
static void authority(void)
{
    start(15);
    step(0,0,0);
    step(63,0,0);
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,0));
    assert(oso_hub_button(&murfy,&space,1) && oso_hub_button(&control,&jump,1));
    select_marker();
    unlocked=1;
    assert(oso_hub_delegate_request() && oso_hub_map_request(&marker));
    roster=14; /* P1 still owns the reservation. */
    step(0,0,0);
    step(63,0,0);
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,1));
    assert(!oso_hub_button(&control,&jump,1));
    assert(oso_hub_map_request(&marker) && !oso_hub_delegate_request());
    roster=15;
    step(0,0,0);
    assert(!oso_hub_delegate_request()); /* Reconnection does not resurrect A. */
    assert(oso_hub_button(&control,&jump,1) && oso_hub_delegate_request());
    roster=14;
    owners[0]=0;
    step(1,0,0);
    step(32,0,0);
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,0));
    missing=2;
    step(0,0,0);
    missing=0;
    step(32,0,0);
    assert(oso_seat_key(&native,2,32)==1 && !oso_hub_button(&murfy,&space,0));
    step(0,0,0);
    step(1,32,32);
    assert(oso_hub_cursor_seat(players)==2 && !oso_hub_cursor_seat(players+1));
    assert(!oso_hub_button(&murfy,&space,1)); /* ignore native and other seats */
    owners[0]=9;
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&control,&jump,1));
}
static void conditions(void)
{
    start(12);
    step(0,0,0);
    roster=14;
    owners[1]=2;
    step(32,32,0);
    assert(oso_hub_cursor_seat(players)==3); /* lower arrival cannot preempt */
    assert(oso_hub_button(&murfy,&space,0) && !oso_hub_button(&control,&jump,0));
    assert(!oso_hub_button(&control,&space,0) && oso_hub_button(&murfy,&jump,1));
    assert(!oso_hub_button(&marker,&space,0) && oso_hub_button(players,&space,1));
    bad_label=33;
    assert(!oso_hub_button(&murfy,&space,0));
    bad_label=0;
    ++murfy.data.otObjectPersonalType;
    assert(!oso_hub_button(&murfy,&space,0));
    --murfy.data.otObjectPersonalType;
    step(0,32,16);
    assert(!oso_hub_button(&murfy,&space,1) && !oso_hub_button(&control,&jump,0));
    step(0,0,0);
    assert(!oso_hub_button(&murfy,&space,0));
    step(0,16,0);
    assert(!oso_hub_button(&murfy,&space,0));
    bad_label=13;
    assert(!oso_hub_button(&control,&jump,0));
    bad_label=0;
    assert(oso_hub_button(&control,&jump,0));
    step(0,16,0);
    assert(!oso_hub_button(&control,&jump,1));
    assert(oso_hub_delegate_request() && !oso_hub_map_request(&marker)); /* no marker */
    select_marker();
    assert(!oso_hub_map_request(&marker)); /* locked World cell */
    unlocked=1;
    for (int i=0;i<88;++i) step(0,0,0);
    assert(oso_hub_delegate_request() && oso_hub_map_request(&marker));
    roster=10; /* The other original marker owners are still present. */
    assert(oso_hub_map_request(&marker) && !oso_hub_delegate_request());
    step(16,0,0);
    assert(!oso_hub_button(&control,&jump,0) && !oso_hub_delegate_request());
    step(0,0,0);
    assert(!oso_hub_delegate_request());
    step(16,0,0);
    assert(oso_hub_button(&control,&jump,0) && oso_hub_delegate_request());
}
static void stale(void)
{
    for (int change=0;change<6;++change) {
        start(10);
        step(0,0,0);
        step(16,0,0);
        assert(oso_hub_button(&control,&jump,0));
        select_marker();
        unlocked=1;
        switch (change) {
        case 0: ++owners[1]; break;
        case 1: frame.lease[1]+=UINT64_C(1)<<32; step(16,0,0); break;
        case 2: terminal=players+1; break;
        case 3: dead=2; break;
        case 4: combat=8; break;
        case 5: owners[0]=1; roster|=1; break;
        }
        assert(oso_hub_map_request(&marker) && !oso_hub_delegate_request());
        assert(!oso_hub_cursor_seat(players));
        step(0,0,0);
        assert(!oso_hub_delegate_request());
    }
}
static void edge(HIE_tdstSuperObject *actor,int from,int to)
{
    AI_tdstComport states[6]={{0}};
    AI_tdstScriptAI table={states,6}, *ptr=&table;
    AI_tdstIntelligence ai={&ptr,states+to-1};
    oso_director_change(actor,0,&ai,states+from-1);
}
static void input(unsigned seat,unsigned key)
{
    frame.keys[0]=seat==1 ? key : 0;
    step(seat==2 ? key : 0,seat==3 ? key : 0,seat==4 ? key : 0);
}
/* hub-resume-5dik2q6y: #34 Jump and 2->4, #14 2->3, #34 4->5.
 * After that #34 dies. Only #14 retries ChangeMap; never call the button
 * hook again to simulate a controller that no longer exists. */
static void enter(unsigned active,unsigned driver,int early_drop)
{
    start(active);
    unlocked=1;
    input(driver,0);
    input(driver,16);
    assert(oso_hub_button(&control,&jump,driver==1));
    edge(&control,2,4);
    if (early_drop) {
        roster&=~oso_seat_bit(driver);
        input(driver,0);
    }
    edge(&marker,2,3);
    edge(&control,4,5);
}
static void retry_entry(void)
{
    /* Two, three and four players, including holes and a lone successor. */
    const unsigned cases[][3]={{9,1,4},{13,1,3},{15,1,2},{10,2,4},{14,2,3},{12,3,4}};
    for (unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        unsigned driver=cases[i][1],next=cases[i][2];
        enter(cases[i][0],driver,i%2);
        roster&=~oso_seat_bit(driver);
        owners[driver-1]=0;
        input(next,16);
        assert(oso_hub_map_request(&marker) && !oso_allow_map_request(&marker));
        input(next,16);
        assert(!oso_allow_map_request(&marker)); /* held across handoff */
        missing=oso_seat_bit(next);
        input(next,0);
        missing=0;
        input(next,16);
        assert(!oso_allow_map_request(&marker)); /* expiry is not a release */
        input(next,0);
        input(next,32);
        assert(!oso_allow_map_request(&marker)); /* Murfy is not Jump */
        input(next,0);
        input(next,16);
        for (int k=0;k<24;k++) input(next,0);
        assert(oso_allow_map_request(&marker)); /* short pulse between retries */
        g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
        assert(!oso_allow_map_request(&marker));
        g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    }
}
static void returns(void)
{
    enter(9,1,0);
    roster=8; /* P1 reservation blocks P4 input, even on a retry. */
    input(4,0);
    assert(!oso_allow_map_request(&marker));
    input(4,0);
    input(4,16);
    assert(!oso_allow_map_request(&marker));
    roster=9;
    oso_socket_generation[0]=5;
    input(1,16);
    assert(!oso_allow_map_request(&marker));
    input(1,0);
    input(1,16);
    assert(oso_allow_map_request(&marker));

    /* A quick RESUME may keep both the lease and the active mask. */
    enter(10,2,0);
    oso_socket_generation[1]=5;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_hub_delegate_tick(); /* still reading the previous socket's sample */
    assert(!oso_allow_map_request(&marker));
    input(2,16);
    assert(!oso_allow_map_request(&marker));
    input(2,0);
    input(2,16);
    oso_socket_generation[1]=6;
    input(2,16);
    assert(!oso_allow_map_request(&marker)); /* lost confirmation between retries */
    input(2,0);
    input(2,16);
    owners[1]=oso_socket_generation[1]=7;
    frame.lease[1]+=UINT64_C(1)<<32;
    input(2,16);
    assert(!oso_allow_map_request(&marker)); /* recycled clone address */
    input(2,0);
    input(2,16);
    roster=2;
    assert(!oso_allow_map_request(&marker)); /* nobody from the marker edge */
    roster=10;
    assert(oso_allow_map_request(&marker)); /* original P4 still represents the party */

    /* A transient loss of the mailbox is not a change of owner. */
    enter(5,1,0);
    missing=1;
    input(1,0);
    assert(!oso_allow_map_request(&marker));
    missing=0;
    input(1,0);
    assert(oso_allow_map_request(&marker));
}
static void wrong_entry(void)
{
    HIE_tdstSuperObject other=marker;
    other.data.otObjectPersonalType=14; /* marker 15, key 964 */
    for (int bad=0;bad<6;bad++) {
        start(10);
        unlocked=9;
        input(2,0);
        input(2,16);
        assert(oso_hub_button(&control,&jump,0));
        if (bad==0) input(2,0); /* old poll */
        if (bad==1) edge(&marker,2,3);
        edge(&control,2,4);
        if (bad!=1) edge(&marker,2,3);
        edge(&other,2,3);
        if (bad!=2) edge(&control,4,5);
        roster=8;
        input(4,0);
        assert(!oso_allow_map_request(&marker));
        input(4,0);
        input(4,16);
        assert(!oso_allow_map_request(&other)); /* concurrent Pastille */
        if (bad==3) unlocked=8;
        if (bad==4) {
            edge(&marker,3,2);
            edge(&marker,2,3);
        }
        if (bad==5) dead=8;
        assert(!oso_allow_map_request(&marker));
    }
}
static void cursor_return(void)
{
    start(12);
    input(3,0);
    input(3,1);
    assert(oso_hub_cursor_seat(players)==3);
    oso_socket_generation[2]=5;
    input(3,33);
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,0));
    input(3,0);
    input(3,32);
    assert(oso_hub_cursor_seat(players)==3 && oso_hub_button(&murfy,&space,0));
    roster=8;
    input(4,1);
    assert(!oso_hub_cursor_seat(players));
    input(4,0);
    roster=12;
    oso_socket_generation[2]=6;
    input(4,1);
    assert(oso_hub_cursor_seat(players)==4); /* returning P3 cannot preempt */
}
static void exclusions(void)
{
    for (int bad=0;bad<10;++bad) {
        start(10);
        switch (bad) {
        case 0: owners[1]=0; break;
        case 1: players[1].data.otObjectPersonalType=65539; break;
        case 2: players[1].data.otObjectPersonalType=34; break;
        case 3: players[1].data.ucHitPoints=1; break;
        case 4: players[1].data.ucHitPointsMax=12; break;
        case 5: players[1].data.ucMiscFlags&=~GAM_C_Active; break;
        case 6: players[1].data.ucMiscFlags|=GAM_C_DesactivateAtAll; break;
        case 7: players[1].hGlobalMatrix=NULL; break;
        case 8: players[1].data.otObjectModelType=13; break;
        case 9: players[1].data.ucMiscFlags&=~GAM_C_Always; break;
        }
        step(0,0,0);
        assert(oso_hub_cursor_seat(players)==4);
    }
    start(8);
    step(0,0,0);
    step(0,0,32);
    assert(oso_hub_cursor_seat(players)==4 && oso_hub_button(&murfy,&space,0));
    paused=1; assert(!oso_hub_button(&murfy,&space,1)); paused=0;
    reconnecting=1; assert(!oso_hub_cursor_seat(players)); reconnecting=0;
    wiped=1; assert(!oso_hub_button(&murfy,&space,1)); wiped=0;
    guest=4; assert(!oso_hub_cursor_seat(players) && oso_hub_button(&murfy,&space,1)); guest=0;
    local_first=1; assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,0)); local_first=0;
    expected="Learn_10";
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,0));
    expected="Mapmonde";
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    assert(!oso_hub_cursor_seat(players));
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    bad_label=14;
    assert(!oso_hub_cursor_seat(players));
    bad_label=0;
    step(0,0,0);
    ++players[0].data.otObjectPersonalType;
    assert(!oso_hub_cursor_seat(players));
    start(14);
    step(0,0,0);
    oso_hub_delegate_reset();
    assert(!oso_hub_cursor_seat(players));
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    expected="Learn_10";
    step(32,0,0);
    assert(!oso_hub_cursor_seat(players) && !oso_hub_button(&murfy,&space,0));
}
static void council(void)
{
    const unsigned ids[]={19,24,29,30}, selectors[]={10,21,33,40};
    HIE_tdstSuperObject gate={&pos,{11,10,11,3,3,46}}, route={&pos,{21,15,17,3,0,46}};
    void *choices[4];
    expected="Mapmonde";
    strcpy(g_stEngineStructure.szLevelName,expected);
    for (unsigned j=0;j<4;j++) for (unsigned driver=1;driver<=4;driver++) {
        unsigned bit=1u<<(driver-1), key=960+selectors[j]-1;
        marker.data.otObjectPersonalType=ids[j]-1;
        start(bit);
        input(driver,0);
        input(driver,16);
        assert(oso_hub_button(&control,&jump,driver==1));
        edge(&control,2,4);
        edge(&marker,2,3);
        edge(&control,4,5);
        unlocked=0x70e0000u; /* unrelated bits cannot open the marker */
        assert(!oso_allow_map_request(&marker));
        unlocked=1u<<(key%32);
        assert(oso_allow_map_request(&marker));
        dead=bit;
        assert(!oso_allow_map_request(&marker));
    }

    expected="Nego_10";
    strcpy(g_stEngineStructure.szLevelName,expected);
    for (unsigned active=1;active<=15;active++) {
        start(active);
        input(1,0);
        for (unsigned i=0;i<4;i++) players[i].data=(Std){i ? 65535+i : 0,0,0,12,30,46};
        assert(!oso_portal_choices(&gate,&gate,players,choices,0));
        edge(&gate,1,4);
        assert(!oso_portal_choices(&gate,&gate,players,choices,1));
        assert(!oso_portal_choices(&gate,players,&gate,choices,0));
        assert(oso_portal_choices(&gate,&gate,players,choices,0));
        for (unsigned i=0;i<4;i++) assert(choices[i]==((active&(1u<<i)) ? &players[i] : NULL));
        assert(oso_allow_map_request(&route));
        assert(oso_allow_map_request(players)==(int)(active&1u));
        dead=active;
        assert(!oso_allow_map_request(&route));
        assert(oso_portal_choices(&gate,&gate,players,choices,0));
        for (unsigned i=0;i<4;i++) assert(!choices[i]);
        dead=0;
        edge(&gate,4,2);
        assert(!oso_portal_choices(&gate,&gate,players,choices,0));
    }
    edge(&gate,1,4);
    owners[0]=0;
    players[1].data.ucHitPoints=0;
    terminal=&players[2];
    combat=7;
    assert(oso_portal_choices(&gate,&gate,players,choices,0));
    for (unsigned i=0;i<4;i++) assert(!choices[i]);
    combat=15;
    assert(oso_portal_choices(&gate,&gate,players,choices,0) && choices[3]==players+3);
    reconnecting=1;
    assert(oso_portal_choices(&gate,&gate,players,choices,0) && !choices[3]);
    reconnecting=0;
    oso_director_reset();
    assert(!oso_portal_choices(&gate,&gate,players,choices,0));
    puts("Council: 4 markers x 4 drivers, all nonempty parties, range and controller ownership passed");
}
int main(void)
{
    (void)oso_borrowed_pad;
    authority();
    conditions();
    stale();
    retry_entry();
    returns();
    wrong_entry();
    cursor_return();
    exclusions();
    council();
    puts("Hub delegate: lease, handoff, IPT edges, stale requests and native retries passed");
    return 0;
}
