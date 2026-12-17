/* Synthetic native roster, Always pool, and SAI targets. No game files. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

#define E_EM_ModePlaying 1
#define E_EM_ModeChangeLevel 2
#define GAM_C_Active 4
#define GAM_C_Always 16
#define GAM_C_DesactivateAtAll 1
#define GAM_C_CustBitRayman 0x80000000ul
#define C_AlwaysObjectType 65536
#define OSO_CONTINUE 0

typedef struct Node HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned long ulCustomBits;
    unsigned char ucMiscFlags,ucHitPoints,ucHitPointsMax,ucHitPointsMaxMax;
    unsigned char ucSaveHitPoints,ucSaveHitPointsMax;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { int p_stMind; } Brain;
typedef struct { Std *h_StandardGame; Brain *h_Brain; int h_3dData; } tdstEngineObject;
struct Node {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    tdstEngineObject *obj;
    int superimposed,terminal;
};
typedef struct Reg {
    struct Reg *p_stNextEntry;
    void *p_vDataPointer;
    union { unsigned char ucCharData; uint64_t all; } uData;
    unsigned ucMemoryLevel,eFlags;
} Reg,*SAI_tdxHandleToListEntry;
static struct { Reg *p_stFirstEntry; } SAI_g_stInternalStructure;
static struct {
    unsigned long ulMaxNumberOfAlways;
    HIE_tdstSuperObject *d_stAlwaysSuperObject,**d_hAlwaysGenerator;
} g_stAlways;
static struct { char szLevelName[32]; int eEngineMode; } g_stEngineStructure;
static struct { unsigned roster,dead,pending; } oso_life;
typedef struct { unsigned long owner; unsigned hp,dead,returning; } Return;
static Return oso_returns[4];
static unsigned oso_new_deaths,client;
static unsigned long oso_sim,owners[4];
static uint64_t leases[4];
static HIE_tdstSuperObject *seats[4],*gp_stDynamicWorld,*gp_stInactiveDynamicWorld;
static unsigned oso_life_slot(void *so)
{
    unsigned i;
    for (i=0;i<4;i++) if (so==seats[i]) return 1u<<i;
    return 0;
}
static Std *oso_std(HIE_tdstSuperObject *so) { return so && so->obj ? so->obj->h_StandardGame : NULL; }
static unsigned oso_active_roster(void);
static unsigned oso_fresh_clones(void);
static int oso_seat(void) { return client; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static HIE_tdstSuperObject *oso_player_actor(unsigned seat) { return seats[seat-1]; }
static uint64_t oso_actor_generation(unsigned seat) { return leases[seat-1]; }
#define HIE_fn_hGetSuperObjectObject(so) ((so)->obj)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->superimposed)
#define oso_hero_terminal(so) ((so)->terminal)

static const char *fixture_env(const char *name);
#define getenv fixture_env
#include "oso_health_actors.h"
#undef getenv

static unsigned active,fresh;
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_fresh_clones(void) { return fresh; }
static const char *epoch,*expected;
static const char *fixture_env(const char *name)
{
    if (!strcmp(name,"OSO_HEALTH_EPOCH")) return epoch;
    if (!strcmp(name,"OSO_EXPECT_MAP")) return expected;
    if (!strcmp(name,"OSO_CAMPAIGN") || !strcmp(name,"OSO_HEALTH_TRANSFER")) return "1";
    return NULL;
}

/* Deliberately non-seat pool order; extra node is the cursor/runner. */
static HIE_tdstSuperObject roots[2],nodes[5],*generators[3];
static Std st[5];
static tdstEngineObject obj[5];
static Brain brains[5];
static Reg regs[5];
static unsigned char unrelated;
static const unsigned index_for_seat[4]={0,3,1,2};
static const OsoHealthTransfer entry={
    15,15,UINT64_MAX,{27,40,110,12},
    {{11,{27,40,110,12}},{22,{8,30,110,17}},{33,{19,40,110,0}},{44,{5,30,110,5}}}
};

static void seat_at(unsigned i,HIE_tdstSuperObject *so,uint64_t lease)
{
    seats[i]=so;
    leases[i]=lease;
}

static void owner_at(unsigned i,unsigned long owner)
{
    owners[i]=oso_returns[i].owner=owner;
}

static void reset(const char *level,unsigned mask,int inactive)
{
    unsigned i;
    oso_health_visit=(OsoHealthVisit){0};
    oso_health_plan=(OsoHealthPlan){0};
    epoch="18446744073709551615";
    expected=level;
    strcpy(g_stEngineStructure.szLevelName,level);
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    client=oso_new_deaths=oso_life.pending=oso_life.dead=0;
    oso_sim=0;
    active=oso_life.roster=mask;
    fresh=mask & 14u;
    memset(roots,0,sizeof roots);
    memset(nodes,0,sizeof nodes);
    gp_stDynamicWorld=&roots[0];
    gp_stInactiveDynamicWorld=&roots[1];
    roots[inactive].hFirstElementDyn=&nodes[0];
    if (inactive) roots[0].hFirstElementDyn=&nodes[1];
    g_stAlways.ulMaxNumberOfAlways=3;
    g_stAlways.d_stAlwaysSuperObject=&nodes[1];
    g_stAlways.d_hAlwaysGenerator=generators;
    for (i=0;i<5;i++) {
        int clone=i>0 && i<4;
        st[i]=(Std){&nodes[i],clone ? C_AlwaysObjectType+(int)i-1 : 0,0,0,
                    GAM_C_CustBitRayman,GAM_C_Active,12,30,110,12,30};
        if (clone) {
            generators[i-1]=&nodes[0];
            st[i].ucMiscFlags|=GAM_C_Always;
        }
        brains[i].p_stMind=1;
        obj[i]=(tdstEngineObject){&st[i],&brains[i],1};
        nodes[i].obj=&obj[i];
        nodes[i].hFatherDyn=&roots[0];
        if (i<4) nodes[i].hNextBrotherDyn=&nodes[i+1];
    }
    if (inactive) {
        nodes[0].hFatherDyn=&roots[1];
        nodes[0].hNextBrotherDyn=NULL;
        st[0].ucMiscFlags=0;
    }
    st[4].otObjectPersonalType=34;
    st[4].otObjectFamilyType=9;
    st[4].otObjectModelType=14;
    st[4].ucHitPoints=st[4].ucHitPointsMax=0;
    for (i=0;i<4;i++) {
        int present=!!(mask & (1u<<i));
        oso_returns[i]=(Return){0,29,0,1};
        owner_at(i,present ? 11*(i+1) : 0);
        seat_at(i,present ? &nodes[index_for_seat[i]] : NULL,present ? 51+i : 0);
    }
    if (!_stricmp(level,"Mapmonde")) {
        if (mask & 1u) seats[0]=&nodes[4];
        for (i=1;i<4;i++) {
            st[i].otObjectFamilyType=9;
            st[i].otObjectModelType=14;
            st[i].ucHitPoints=st[i].ucHitPointsMax=0;
            generators[i-1]=&nodes[4];
        }
    }
    memset(regs,0,sizeof regs);
    for (i=0;i<5;i++) {
        regs[i].eFlags=0x1084;
        regs[i].ucMemoryLevel=1;
        regs[i].uData.all=UINT64_MAX;
        if (i<3) regs[i].p_stNextEntry=&regs[i+1];
    }
    SAI_g_stInternalStructure.p_stFirstEntry=regs;
    regs[0].p_vDataPointer=&st[0].ucHitPointsMaxMax;
    regs[1].p_vDataPointer=&unrelated;
    regs[2].p_vDataPointer=&st[0].ucHitPoints;
    regs[3].p_vDataPointer=&st[0].ucHitPointsMax;
}

static void check_hp(unsigned index,OsoHealth expected_hp)
{
    OsoHealth hp=oso_health_read(&st[index]);
    assert(!memcmp(&hp,&expected_hp,sizeof hp) && st[index].ucSaveHitPointsMax==30);
}

static void apply(const OsoHealthTransfer *data)
{
    assert(oso_health_prepare(data));
    assert(st[0].ucHitPoints==12 && regs[0].uData.all==UINT64_MAX);
    oso_health_commit();
    check_hp(0,data->fixed);
    assert(regs[0].uData.ucCharData==data->fixed.l && regs[2].uData.ucCharData==data->fixed.h &&
           regs[3].uData.ucCharData==data->fixed.c && regs[1].uData.all==UINT64_MAX);
    assert((regs[2].uData.all>>8)==(UINT64_MAX>>8));
    assert(oso_health_pending());
}

static void reject(void)
{
    Std before[5];
    Return cache[4];
    OsoHealthTransfer out=entry;
    memcpy(before,st,sizeof st);
    memcpy(cache,oso_returns,sizeof cache);
    assert(!oso_health_prepare(&entry));
    oso_health_commit();
    assert(!oso_health_capture(&out));
    assert(!memcmp(&out,&entry,sizeof out) && !memcmp(st,before,sizeof st) &&
           !memcmp(cache,oso_returns,sizeof cache) && !oso_health_visit.epoch &&
           regs[0].uData.all==UINT64_MAX && regs[2].uData.all==UINT64_MAX &&
           regs[3].uData.all==UINT64_MAX);
}

static void test_rejections(void)
{
    const char *bad[]={NULL,"","0","000","-1","+1"," 7","7 ","0x1","123a","18446744073709551616"};
    unsigned i;
    OsoHealthTransfer in=entry;
    reset("Learn_10",15,0);
    for (i=0;i<sizeof bad/sizeof *bad;i++) {
        epoch=bad[i];
        reject();
    }
    assert(oso_health_epoch("4294967297")==UINT64_C(4294967297));
    assert(oso_health_epoch("18446744073709551615")==UINT64_MAX);
    reset("Learn_10",15,0);
    in.row[0].health.b=13;
    assert(!oso_health_prepare(&in));
    oso_sim=1;
    assert(!oso_health_prepare(&entry));
    oso_sim=0;
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    assert(!oso_health_prepare(&entry));
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    expected="Other"; reject(); expected="Learn_10";
    client=1; reject(); client=0;
    regs[2].p_stNextEntry=NULL; reject(); regs[2].p_stNextEntry=&regs[3];
    regs[3].p_stNextEntry=&regs[4]; regs[4].p_vDataPointer=regs[0].p_vDataPointer; reject();
    regs[3].p_stNextEntry=NULL;
    regs[0].ucMemoryLevel=0; reject(); regs[0].ucMemoryLevel=1;
    regs[2].eFlags=0x1080; reject(); regs[2].eFlags=0x1084;
    st[4].otObjectPersonalType=0; reject(); st[4].otObjectPersonalType=34;
    st[0].ulCustomBits=0; reject(); st[0].ulCustomBits=GAM_C_CustBitRayman;
    st[0].ucSaveHitPointsMax=40; reject(); st[0].ucSaveHitPointsMax=30;
    st[0].h_SuperObject=&nodes[1]; reject(); st[0].h_SuperObject=&nodes[0];
    st[0].ucHitPoints=0; reject(); st[0].ucHitPoints=12;
    st[2].ucSaveHitPoints=31; reject(); st[2].ucSaveHitPoints=12;
    st[2].otObjectFamilyType=10; reject(); st[2].otObjectFamilyType=0;
    nodes[2].terminal=1; reject(); nodes[2].terminal=0;
    nodes[2].superimposed=1; reject(); nodes[2].superimposed=0;
    generators[1]=&nodes[4]; reject(); generators[1]=&nodes[0];
    g_stAlways.ulMaxNumberOfAlways=1; reject(); g_stAlways.ulMaxNumberOfAlways=3;
    seats[3]=seats[1]; reject(); seats[3]=&nodes[2];
    leases[3]=0; reject(); leases[3]=leases[1]; reject(); leases[3]=54;
    owner_at(3,22); reject(); owner_at(3,0); reject(); owner_at(3,44);
    oso_returns[3].owner=1; reject(); oso_returns[3].owner=44;
    oso_life.dead=2; reject(); oso_life.dead=0;
    oso_new_deaths=4; reject(); oso_new_deaths=0;
    oso_life.pending=3; reject(); oso_life.pending=0;
    apply(&entry);
}

static void test_playable(void)
{
    unsigned i;
    uint8_t bytes[OSO_HEALTH_BYTES];
    OsoHealthTransfer out,roundtrip;
    reset("Learn_30",15,0);
    apply(&entry);
    for (i=0;i<4;i++) {
        check_hp(index_for_seat[i],entry.row[i].health);
        assert(!oso_returns[i].returning && oso_returns[i].hp==entry.row[i].health.h);
    }
    st[3].ucHitPoints=4;
    st[3].ucSaveHitPoints=3;
    st[0].ucHitPoints=24;
    assert(!oso_health_prepare(&entry));
    oso_health_commit();
    assert(oso_health_pending() && st[3].ucHitPoints==4 && st[0].ucHitPoints==24);
    ++oso_sim;
    oso_health_observe();
    fresh=2;
    st[3].ucHitPoints=24;
    st[3].ucSaveHitPoints=12;
    assert(oso_health_pending());
    assert(st[3].ucHitPoints==4 && st[3].ucSaveHitPoints==3);
    st[3].ucHitPoints=2;
    assert(oso_health_pending() && st[3].ucHitPoints==2);
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    assert(oso_health_capture(&out));
    assert(out.presence==15 && out.continuation==15 && out.epoch==UINT64_MAX);
    assert(out.fixed.h==24 && out.fixed.b==12 && out.row[0].health.h==24);
    assert(out.row[1].health.h==2 && out.row[1].health.b==3);
    assert(oso_health_encode(bytes,sizeof bytes,&out));
    assert(oso_health_decode(&roundtrip,bytes,sizeof bytes));
    reset("Learn_31",10,0);
    apply(&roundtrip);
    check_hp(3,out.row[1].health);
    check_hp(2,out.row[3].health);
    assert(oso_health_capture(&out) && out.presence==10 && !out.row[0].owner &&
           !out.row[2].owner && out.fixed.h==24 && out.row[1].health.h==2);
}

static void test_observer_preview(void)
{
    OsoHealthTransfer solo={1,1,UINT64_MAX,{27,40,110,12},{{11,{27,40,110,12}}}};
    uint8_t raw[OSO_HEALTH_BYTES];
    unsigned mask;
    assert(oso_health_encode(raw,sizeof raw,&solo));
    for (mask=0;mask<=15;mask++) {
        reset("Rhop_10",mask,0);
        assert(oso_health_observer_preview(raw,sizeof raw,5674,5050)==(mask && !(mask&1)));
        assert(!oso_health_visit.epoch && !oso_health_plan.next.epoch && st[0].ucHitPoints==12);
    }
    reset("Rhop_10",14,0);
    assert(!oso_health_observer_preview(raw,sizeof raw,5050,5050));
    assert(!oso_health_observer_preview(raw,sizeof raw,5049,5050));
    assert(!oso_health_observer_preview(raw,sizeof raw,UINT64_MAX,5050));
    assert(!oso_health_observer_preview(raw,sizeof raw-1,5674,5050));
    owner_at(0,11);
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
    owner_at(0,0);
    owner_at(1,11);
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
    reset("Learn_30",14,0);
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
    reset("Rhop_10",14,0);
    epoch="4294967295";
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
    reset("Rhop_10",14,0);
    oso_sim=1;
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
    oso_sim=0;
    solo.continuation=0;
    assert(oso_health_encode(raw,sizeof raw,&solo));
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
    assert(oso_health_encode(raw,sizeof raw,&entry));
    assert(!oso_health_observer_preview(raw,sizeof raw,5674,5050));
}

static void test_owner_proof(void)
{
    OsoHealthTransfer data=entry;
    reset("Learn_10",15,0);
    epoch="4294967295"; /* same low word; new listener */
    apply(&entry);
    assert(st[1].ucHitPoints==12 && st[2].ucHitPoints==12 && st[3].ucHitPoints==12);
    assert(oso_returns[2].hp==29 && oso_returns[2].returning);
    reset("Learn_10",15,0);
    owner_at(1,33); owner_at(2,22);
    data.continuation=7;
    apply(&data);
    assert(st[1].ucHitPoints==12 && st[2].ucHitPoints==12 && st[3].ucHitPoints==12);
    reset("Learn_10",3,0);
    owner_at(1,77);
    apply(&entry);
    assert(st[3].ucHitPoints==12);
    reset("Learn_10",1,0);
    owner_at(1,22); /* held seat */
    apply(&entry);
    owner_at(1,0); /* expiry */
    assert(oso_health_pending());
    active=oso_life.roster=3;
    owner_at(1,22);
    seat_at(1,&nodes[3],64);
    fresh=2;
    assert(oso_health_pending() && st[3].ucHitPoints==12);
}

static void test_pending(void)
{
    OsoHealthTransfer out;
    reset("Learn_10",1,0);
    owner_at(1,22);
    apply(&entry);
    ++oso_sim;
    active=oso_life.roster=3;
    seat_at(1,&nodes[3],64);
    fresh=2;
    assert(oso_health_pending());
    check_hp(3,entry.row[1].health);

    reset("Learn_10",11,0);
    seat_at(1,NULL,0); seat_at(3,NULL,0);
    apply(&entry);
    ++oso_sim;
    seat_at(1,&nodes[3],61); seat_at(3,&nodes[2],63);
    fresh=10;
    epoch="5"; assert(!oso_health_pending()); epoch="18446744073709551615";
    fresh=2; assert(!oso_health_pending()); /* seat 4 is not fresh */
    fresh=10;
    generators[1]=NULL;
    assert(!oso_health_pending() && st[3].ucHitPoints==12 && oso_returns[1].hp==29);
    generators[1]=&nodes[0];
    assert(oso_health_pending());
    check_hp(3,entry.row[1].health);
    check_hp(2,entry.row[3].health);
    st[3].ucHitPoints=1;
    st[3].ucSaveHitPoints=7;
    ++oso_sim;
    oso_health_observe();
    active=oso_life.roster=9;
    seat_at(1,NULL,0);
    fresh=0;
    assert(oso_health_pending() && oso_health_capture(&out));
    assert(out.row[1].health.h==1 && out.row[1].health.b==7);
    active=oso_life.roster=11;
    seat_at(1,&nodes[3],61);
    fresh=2;
    st[3].ucHitPoints=30;
    assert(oso_health_pending() && st[3].ucHitPoints==1);
    oso_new_deaths=2;
    ++oso_sim;
    oso_health_observe();
    oso_new_deaths=0;
    st[3].ucHitPoints=0;
    assert(oso_health_pending() && !st[3].ucHitPoints);
}

static void test_refresh(void)
{
    reset("Raycap",3,0);
    apply(&entry);
    st[0].ucSaveHitPoints=36;
    st[3].ucHitPoints=3;
    st[3].ucSaveHitPoints=20;
    ++oso_sim;
    oso_health_observe();
    /* Refresh copied the adult's B alongside the guest's own H/C. */
    st[3].ucSaveHitPoints=st[0].ucSaveHitPoints;
    fresh=2;
    assert(oso_health_pending() && st[3].ucSaveHitPoints==20 && st[3].ucHitPoints==3);
    ++oso_sim;
    oso_health_observe();
    fresh=0;
    assert(oso_health_pending());
    st[3].ucHitPoints=1;
    ++oso_sim; /* no post-step observation */
    fresh=2;
    assert(!oso_health_pending() && st[3].ucHitPoints==1);
}

static void test_parked(void)
{
    OsoHealthTransfer win={0},hub={0};
    Std cursors[4];
    Return cache[4];
    reset("Bonux",15,1);
    apply(&entry);
    st[0].ucHitPoints=40; /* actual native win */
    ++oso_sim;
    oso_health_observe();
    fresh=14;
    leases[1]=81; leases[2]=82; leases[3]=83;
    st[1].ucHitPoints=st[2].ucHitPoints=st[3].ucHitPoints=30;
    assert(oso_health_pending());
    check_hp(3,entry.row[1].health);
    check_hp(1,entry.row[2].health);
    check_hp(2,entry.row[3].health);
    st[0].ucSaveHitPoints=40;
    st[1].ucHitPoints=30; /* template copies cannot pay the guests */
    assert(oso_health_capture(&win) && win.fixed.h==40 && win.fixed.b==40 &&
           win.row[0].health.b==40 && win.row[2].health.h==19);
    reset("Mapmonde",15,1);
    win.fixed.b=win.row[0].health.b=12;
    memcpy(cursors,&st[1],sizeof cursors);
    memcpy(cache,oso_returns,sizeof cache);
    apply(&win);
    st[0].ucSaveHitPoints=st[0].ucHitPoints;
    ++oso_sim;
    oso_health_observe();
    assert(oso_health_pending() && oso_health_capture(&hub));
    assert(!memcmp(cursors,&st[1],sizeof cursors) && !memcmp(cache,oso_returns,sizeof cache));
    assert(hub.presence==14 && hub.fixed.h==40 && hub.fixed.b==40 && hub.row[2].health.b==0);
    reset("Learn_30",15,0);
    apply(&hub);
    check_hp(3,entry.row[1].health);
    check_hp(1,entry.row[2].health);
    check_hp(2,entry.row[3].health);
    reset("Mapmonde",15,1);
    epoch="123";
    apply(&win);
    assert(oso_health_capture(&hub) && !hub.presence && hub.fixed.h==40);
    reset("Bonux",14,1);
    apply(&entry);
    st[0].ucHitPoints=37;
    assert(oso_health_capture(&win) && win.presence==14 && win.fixed.h==37 &&
           win.row[1].health.h==8);
}

static void test_seat10_export(void)
{
    unsigned char *table[3],bytes[OSO_HEALTH_BYTES];
    OsoHealthTransfer out,roundtrip;
    reset("Seat_10",15,0);
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    fresh=0;
    st[0].ucHitPoints=st[0].ucSaveHitPoints=9;
    st[3].ucHitPoints=7;
    roots[0].hFirstElementDyn=nodes+1;
    nodes[0].hNextBrotherDyn=NULL;
    nodes[0].hFatherDyn=nodes+4;
    nodes[4].hFirstElementDyn=nodes;
    /* No generic checkpoint/observation privilege for a nested #1. */
    assert(!oso_health_registered(table) && !oso_health_clone_shape(1,nodes));
    assert(!oso_health_capture(&out) && !oso_health_capture_for(&out,nodes+4));
    assert(oso_health_capture_for(&out,nodes));
    assert(out.presence==15 && out.fixed.h==9 && out.fixed.b==9 && out.row[0].health.h==9);
    assert(out.row[1].health.h==7 && out.row[1].health.b==12 && out.row[2].health.h==12);
    assert(oso_health_encode(bytes,sizeof bytes,&out));
    assert(oso_health_decode(&roundtrip,bytes,sizeof bytes));
    assert(nodes[0].hFatherDyn==nodes+4 && regs[0].uData.all==UINT64_MAX);
    generators[2]=nodes+4; assert(!oso_health_capture_for(&out,nodes)); generators[2]=nodes;
    regs[2].eFlags=0; assert(!oso_health_capture_for(&out,nodes)); regs[2].eFlags=0x1084;
    regs[1].p_vDataPointer=&st[0].ucHitPoints;
    assert(!oso_health_capture_for(&out,nodes)); regs[1].p_vDataPointer=&unrelated;
    nodes[3].hFatherDyn=nodes+4; assert(!oso_health_capture_for(&out,nodes)); nodes[3].hFatherDyn=roots;
    oso_new_deaths=4; assert(!oso_health_capture_for(&out,nodes)); oso_new_deaths=0;
    st[4].otObjectPersonalType=0; assert(!oso_health_capture_for(&out,nodes));
    reset("Seat_11",15,0);
    apply(&roundtrip);
    assert(st[0].ucHitPoints==9 && st[3].ucHitPoints==7 && st[3].ucSaveHitPoints==12);
}

int main(void)
{
    test_seat10_export();
    test_rejections();
    test_playable();
    test_owner_proof();
    test_observer_preview();
    test_pending();
    test_refresh();
    test_parked();
    puts("P78 native health actor fixtures passed");
    return 0;
}
