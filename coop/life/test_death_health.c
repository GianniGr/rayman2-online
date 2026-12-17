/* Host-only synthetic engine boundary, real life decisions and P78 cache. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#include "../world/oso_respawn.h"

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitRayman=128, C_AlwaysObjectType=65536,
       E_EM_ModePlaying=1, E_EM_ModeChangeLevel=2 };
typedef int AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { unsigned ucNbRules; Rule *p_stRules; } AI_tdstComport;
typedef struct { unsigned ulNbComport; AI_tdstComport *p_stComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; } Mind;
typedef struct { Mind *p_stMind; } Brain;
typedef struct Node HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ulCustomBits,ucMiscFlags;
    uint8_t ucHitPoints,ucHitPointsMax,ucHitPointsMaxMax,ucSaveHitPoints,ucSaveHitPointsMax;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { Std *h_StandardGame; Brain *h_Brain; int h_3dData; } tdstEngineObject;
struct Node {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    tdstEngineObject *obj;
    int linked,terminal;
};
typedef struct Reg {
    struct Reg *p_stNextEntry;
    void *p_vDataPointer;
    unsigned ucMemoryLevel,eFlags;
    union { uint8_t ucCharData; } uData;
} Reg,*SAI_tdxHandleToListEntry;
static struct { Reg *p_stFirstEntry; } SAI_g_stInternalStructure;
static struct {
    unsigned ulMaxNumberOfAlways;
    HIE_tdstSuperObject *d_stAlwaysSuperObject,**d_hAlwaysGenerator;
} g_stAlways;
static struct {
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    int eEngineMode;
    char szNextLevelName[32];
} g_stEngineStructure;
static HIE_tdstSuperObject actors[4],*gp_stDynamicWorld,*gp_stInactiveDynamicWorld;
static AI_tdstIntelligence *g_p_stIntelligence;
AI_tdstNodeInterpret *g_p_stTreeMacro;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static OsoLife oso_life;
static OsoReturn oso_returns[4];
static unsigned long oso_sim,owners[4];
static unsigned oso_new_deaths,rides;
static int client,oso_death_script;
#define HIE_fn_hGetSuperObjectObject(so) ((so)->obj)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->linked)
#define oso_hero_terminal(so) ((so)->terminal)
#define oso_shell_active() (rides&1)
#define oso_ski_active() (rides&2)
#define oso_mine_active() (rides&4)
#define oso_bonus_shared_runner() (rides&8)
#define oso_shell_staged(so) (rides&16)
#define oso_ski_staged(so) (rides&32)
#define oso_mine_staged(so) (rides&64)
#define oso_bonus_stage(so) (rides&128)
static int oso_seat(void) { return client; }
static unsigned oso_fresh_clones(void);
static unsigned oso_active_roster(void);
static uint64_t oso_actor_generation(unsigned seat);
static HIE_tdstSuperObject *oso_player_actor(unsigned seat);
static int oso_life_wiped(void);
static const char *fixture_env(const char *key);
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static unsigned oso_life_slot(HIE_tdstSuperObject *so) { return 1u<<(so-actors); }
static Std *oso_std(HIE_tdstSuperObject *so) { return so && so->obj ? so->obj->h_StandardGame : NULL; }
static void fn_vStandardGameSetHitPoints(Std *s,uint8_t h) { s->ucHitPoints=h; }
#define getenv fixture_env
#include "../checkpoint_state/oso_health_actors.h"
#undef getenv
#define OSO_DEATH_HEALTH_FIXTURE 1
#include "oso_death_health.h"
#ifdef OSO_TEST_SURVIVORS
#include "../checkpoint_state/oso_survivors.h"
#endif

static HIE_tdstSuperObject roots[2],*generator[3];
static Std st[4];
static tdstEngineObject obj[4];
static Brain brain[4];
static Mind mind[4];
static AI_tdstIntelligence ai[4];
static AI_tdstComport actions[46];
static AI_tdstScriptAI scripts={46,actions},*script=&scripts;
static AI_tdstNodeInterpret nodes[64];
static Rule rule={nodes};
static uint64_t lease[4];
static unsigned active,fresh;
static const char *epoch;
static int oso_water_rumble(AI_tdstNodeInterpret *node,int frequency,int power)
{
    return node==nodes+30 && *node==frequency && node[1]==power;
}
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned oso_active_roster(void) { return active; }
static uint64_t oso_actor_generation(unsigned seat) { return active&(1u<<(seat-1)) ? lease[seat-1] : 0; }
static HIE_tdstSuperObject *oso_player_actor(unsigned seat)
{
    return active&(1u<<(seat-1)) ? &actors[seat-1] : NULL;
}
static int oso_life_wiped(void) { return active && active==oso_life.dead && !oso_life_waiting(&oso_life); }
static const char *fixture_env(const char *key)
{
    if (!strcmp(key,"OSO_HEALTH_EPOCH")) return epoch;
    if (!strcmp(key,"OSO_EXPECT_MAP")) return g_stEngineStructure.szLevelName;
    if (!strcmp(key,"OSO_CAMPAIGN") || !strcmp(key,"OSO_HEALTH_TRANSFER")) return "1";
    return NULL;
}

static void start(unsigned mask)
{
    static Reg regs[3];
    unsigned i;
    active=mask;
    client=oso_death_script=0;
    rides=fresh=oso_new_deaths=ucIsInSchedule=0;
    memset(nodes,0,sizeof nodes);
    epoch="18446744073709551615";
    oso_sim=10;
    oso_life=(OsoLife){0};
    oso_health_visit=(OsoHealthVisit){0};
    oso_death_reset();
    memset(oso_returns,0,sizeof oso_returns);
    gp_stDynamicWorld=roots;
    gp_stInactiveDynamicWorld=roots+1;
    roots[0].hFirstElementDyn=actors;
    g_stEngineStructure.g_hMainActor=actors;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName="Learn_10";
    g_stAlways.ulMaxNumberOfAlways=3;
    g_stAlways.d_stAlwaysSuperObject=actors+1;
    g_stAlways.d_hAlwaysGenerator=generator;
    SAI_g_stInternalStructure.p_stFirstEntry=regs;
    regs[0]=(Reg){regs+1,&st[0].ucHitPointsMax,1,0x1084,{0}};
    regs[1]=(Reg){regs+2,&st[0].ucHitPoints,1,0x1084,{0}};
    regs[2]=(Reg){NULL,&st[0].ucHitPointsMaxMax,1,0x1084,{0}};
    for (i=0;i<4;i++) {
        owners[i]=mask&(1u<<i) ? 50+i : 0;
        lease[i]=(UINT64_C(1)<<40)+i;
        actors[i]=(HIE_tdstSuperObject){roots,NULL,i==3 ? NULL : actors+i+1,&obj[i],0,0};
        st[i]=(Std){actors+i,i ? C_AlwaysObjectType+(int)i-1 : 0,0,0,GAM_C_CustBitRayman,
                    GAM_C_Active|(i ? GAM_C_Always : 0),(uint8_t)(9+i),30,110,12,30};
        if (i) generator[i-1]=actors;
        ai[i]=(AI_tdstIntelligence){&script,actions+1};
        mind[i].p_stIntelligence=ai+i;
        brain[i].p_stMind=mind+i;
        obj[i]=(tdstEngineObject){st+i,brain+i,1};
    }
    oso_life_presence(&oso_life,oso_returns,owners,mask);
}

static void source(unsigned i,unsigned behavior)
{
    g_p_stIntelligence=ai+i;
    ai[i].p_stCurrentComport=actions+behavior-1;
    *ai[i].p_stCurrentComport=(AI_tdstComport){1,&rule};
    g_ucNRule=1;
    g_ucIsInMacro=behavior!=15;
    g_p_stTreeMacro=nodes+(behavior==22 ? 32 : behavior==24 ? 41 : 27);
    actors[i].terminal=1;
}

static void mark(unsigned i,unsigned behavior,int placement)
{
    source(i,behavior);
    oso_death_script=!placement;
    oso_death_mark(i,actors+i,placement);
    oso_death_script=0;
    oso_new_deaths|=1u<<i;
}

static OsoDecision step(void)
{
    unsigned i,alive=active&~(oso_life.dead|oso_new_deaths);
    OsoLifeFrame f={active,oso_new_deaths,alive,alive,1};
    oso_sim++;
    for (i=0;i<4;i++) if ((active&~alive)&(1u<<i)) {
#ifdef OSO_TEST_SURVIVORS
        if (!i) oso_survivor_zero(actors+i);
#endif
        oso_death_zero(i,actors+i);
        st[i].ucHitPoints=0;
    }
    oso_new_deaths=0;
    return oso_life_step(&oso_life,f,(OsoCheckpoint){0});
}

static void single(unsigned i,unsigned behavior,int placement,uint8_t h,uint8_t b)
{
    OsoDecision d,old;
    OsoHealthRow row;
    OsoHealthTransfer entry;
    Std other;
    unsigned j,live=i ? 0 : 1;
    int zero;
    start((1u<<live)|(1u<<i));
    other=st[live];
    assert(oso_health_capture(&entry));
    oso_sim=0;
    assert(oso_health_prepare(&entry));
    oso_health_commit();
    mark(i,behavior,placement);
    /* A script may still write either byte before life runs. */
    st[i].ucHitPoints=h;
    st[i].ucSaveHitPoints=b;
    assert(!oso_death_row(i,&row,&zero));
    assert(step().action==OSO_SPECTATE);
    oso_health_observe();
    assert(oso_death_row(i,&row,&zero) && zero==!h && row.owner==owners[i]);
    assert(row.health.h==(h ? h : b) && row.health.b==b && !st[i].ucHitPoints);
    assert(!oso_death_wipe(entry.row,&j));
    for (j=0;j<OSO_RESPAWN_TICKS;j++) {
        oso_death_sync();
        d=step();
        assert(!st[i].ucHitPoints && st[i].ucSaveHitPoints==b);
    }
    assert(d.action==OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead==(1u<<i));
    /* First placement failed. No evidence consumed, retry has a new ticket. */
    old=d;
    assert(oso_life_commit(&oso_life,d,0,OSO_FREE_PLAY,0));
    d=step();
    assert(!oso_death_respawn(i,actors+i,old) && !st[i].ucHitPoints);
    assert(!oso_death_respawn(live,actors+live,d));
    assert(!oso_death_respawn(i,actors+live,d));
    actors[i].terminal=0;
    assert(oso_death_respawn(i,actors+i,d));
    assert(!oso_death_respawn(i,actors+i,d));
    assert(oso_life_commit(&oso_life,d,1,OSO_FREE_PLAY,0));
    assert(st[i].ucHitPoints==row.health.h && st[i].ucSaveHitPoints==b &&
           oso_returns[i].hp==row.health.h && !oso_returns[i].returning);
    assert(!memcmp(&other,st+live,sizeof other) && !oso_life.dead);
    st[i].ucHitPoints=2;
    oso_health_observe();
    assert(oso_health_pending() && st[i].ucHitPoints==2);
    if (i) {
        /* Verify fresh P78 rebind sees the post-recovery damage and real B. */
        oso_health_observe();
        ++oso_sim;
        ++lease[i];
        fresh=1u<<i;
        st[i].ucHitPoints=11;
        st[i].ucSaveHitPoints=8;
        assert(oso_health_pending() && st[i].ucHitPoints==2 && st[i].ucSaveHitPoints==b);
    }
}

static void wipes(void)
{
    OsoHealthRow out[4],before[4];
    unsigned mask=99;
    start(15);
    st[1].ucHitPointsMax=40;
    mark(0,22,0);
    mark(1,45,1);
    st[1].ucHitPoints=0;
    st[1].ucSaveHitPoints=27;
    mark(2,24,1);
    assert(step().action==OSO_SPECTATE);
    mark(3,15,0);
    st[3].ucHitPoints=0;
    st[3].ucSaveHitPoints=8;
    assert(step().action==OSO_WAIT_FOR_CHECKPOINT);
    assert(oso_death_wipe(out,&mask) && mask==10);
    assert(out[0].health.h==9 && out[1].health.h==27 && out[1].health.c==40 && out[2].health.h==11 &&
           out[3].health.h==8 && out[3].health.b==8 && out[3].owner==53);
    assert(!st[0].ucHitPoints && !st[1].ucHitPoints && !st[2].ucHitPoints && !st[3].ucHitPoints);
    memset(out,0xa5,sizeof out);
    memcpy(before,out,sizeof out);
    mask=99;
    lease[3]^=UINT64_C(1)<<45;
    assert(!oso_death_wipe(out,&mask) && !memcmp(out,before,sizeof out) && mask==99);
    /* An exit in the last damage frame must not discard an earlier
     * casualty or the last player's verified pre-zero placement HP. */
    start(3);
    mark(0,22,0);
    step();
    mark(1,45,1);
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    step();
    assert(oso_death_wipe(out,&mask) && !mask && out[0].health.h==9 && out[1].health.h==10);
    start(3);
    mark(0,22,0);
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    mark(1,45,1);
    step();
    assert(!oso_death_wipe(out,&mask));
    start(10);
    mark(1,22,1);
    mark(3,22,0);
    step();
    assert(oso_death_wipe(out,&mask) && !mask && !out[0].owner && !out[2].health.h &&
           out[1].owner==51 && out[3].owner==53 && st[0].ucHitPoints==9);
    oso_death_reset();
    assert(!oso_death_wipe(out,&mask));
}

static void refused(void)
{
    OsoHealthRow row={99,{1,2,3,4}};
    int zero=7;
    assert(!oso_death_row(1,&row,&zero) && row.owner==99 && row.health.b==4 && zero==7);
}

static void negatives(void)
{
    unsigned n;
    for (n=1;n<=128;n*=2) {
        start(3);
        rides=n;
        mark(1,22,1);
        rides=0;
        step();
        refused();
    }
    for (n=0;n<18;n++) {
        start(3);
        source(1,22);
        switch (n) {
        case 0: client=1; break;
        case 1: g_p_stIntelligence=ai; break;
        case 2: g_p_stTreeMacro++; break;
        case 3: g_stEngineStructure.szLevelName="Bonux"; break;
        case 4: generator[0]=actors+2; break;
        case 5: owners[1]=owners[0]; break;
        case 6: st[1].ucHitPoints=st[1].ucSaveHitPoints=0; break;
        case 7: st[1].ucHitPoints=31; break;
        case 8: st[1].ucSaveHitPoints=31; break;
        case 9: st[1].ucHitPointsMaxMax=111; break;
        case 10: st[1].otObjectModelType=1; break;
        case 11: actors[1].linked=1; break;
        case 12: lease[1]=0; break;
        case 13: g_stEngineStructure.szLevelName="Mapmonde"; break;
        case 14: ucIsInSchedule=1; break;
        case 15: fresh=2; break;
        case 16: g_stEngineStructure.szLevelName="Rhop_10"; break;
        default: break; /* Unflagged notify, e.g. test injection. */
        }
        oso_death_mark(1,actors+1,n!=17);
        oso_new_deaths=2;
        step();
        refused();
    }
    for (n=0;n<11;n++) {
        start(3);
        mark(1,22,1);
        if (n==0) ++oso_sim;
        if (n==1) lease[1]++;
        step();
        switch (n) {
        case 2: ++owners[1]; oso_returns[1].owner=owners[1]; break;
        case 3: epoch="123"; break;
        case 4: gp_stDynamicWorld=roots+1; break;
        case 5: st[1].ucHitPointsMax=40; break;
        case 6: st[1].ucSaveHitPoints=16; break;
        case 7: st[1].ucHitPoints=1; break;
        case 8: lease[1]^=UINT64_C(1)<<47; break;
        case 9: active=1; oso_life_presence(&oso_life,oso_returns,owners,active); break;
        case 10: fresh=2; break; /* Rebuilt at the same address AND lease. */
        }
        oso_death_sync();
        if (n==9) {
            active=3;
            oso_life_presence(&oso_life,oso_returns,owners,active);
        }
        refused();
        step();
        refused();
    }
    start(1);
    assert(oso_life_begin(&oso_life,OSO_BOSS_FIGHT,9));
    active=3;
    owners[1]=51;
    oso_life_presence(&oso_life,oso_returns,owners,active);
    step(); /* Spectator zero, no native call. */
    assert(oso_life_participants(&oso_life,active)==1 && oso_life.dead==2);
    assert(oso_life_finish(&oso_life,OSO_BOSS_FIGHT,9));
    refused();
}

static void low_hp(void)
{
    int zero=0;
    OsoHealthRow row;
    start(3);
    nodes[30]=45;
    nodes[31]=2;
    source(1,22);
    st[1].ucHitPoints=0;
    st[1].ucSaveHitPoints=16;
    assert(!oso_life.dead);
    g_p_stTreeMacro=nodes+36;
    oso_death_script=1;
    oso_death_mark(1,actors+1,0);
    oso_death_script=0;
    oso_new_deaths=2;
    step();
    assert(oso_death_row(1,&row,&zero) && zero && row.health.h==16 && row.health.b==16);
}

int main(void)
{
    single(1,22,1,7,18);
    single(2,24,0,5,0);
    single(3,15,1,0,8);
    single(1,45,1,0,27);
    single(0,22,0,12,12);
    low_hp();
    wipes();
    negatives();
    puts("P81 death health checks passed");
    return 0;
}
