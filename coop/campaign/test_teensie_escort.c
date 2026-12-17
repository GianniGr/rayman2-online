/* Isolated interpreter fixture; run via campaign.teensie_escort_profiles
 * --test EXE to supply the actual normalized PC rule stream on stdin. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_AlwaysActive=64,GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536,GAM_C_CustBitOutOfVisibility=2048,
       GAM_C_CustBitUsesTransparencyZone=2097152,OSO_ENCOUNTER_DEFEATED=5 };
typedef struct { unsigned short uwNumOfA3dGENERAL,uwNumberOfFrames; } tdstAnim3d,*tdxHandleToState;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    int otObjectPersonalType,ucMiscFlags,ucHitPoints,otObjectFamilyType,otObjectModelType;
    HIE_tdstSuperObject *h_SuperObject;
    unsigned long ulCustomBits;
    int ucTransparencyZoneMin,ucTransparencyZoneMax;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { float x; } MTH3D_tdstVector;
typedef struct { void *card; } DNM_tdstDynamics;
static DNM_tdstDynamics dyn[4];
#define fn_p_stDynamGetDynamics(h) ((DNM_tdstDynamics *)(h))
#define DNM_M_pDynamicsGetCurrentIdCard(d) ((d)->card)
#define DNM_fn_vChangeIdCard(d,c) ((d)->card=(c))
#define fn_hGetStateMechanicsIdCard(a) ((void *)(a))
#define MTH_C_InfinitPlus 1e30f
#define POS_fn_vGetTranslationVectorReadOnly(pos) (pos)
#define MTH3D_M_vSubVector(out,a,b) ((out)->x=(a)->x-(b)->x)
#define MTH3D_M_xSqrVector(d) ((d)->x*(d)->x)
typedef struct {
    union {
        unsigned long ulValue;
        struct Object *p_stEngObjValue;
        void *pComport;
        tdxHandleToState tdxstHandleToState;
    } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { unsigned ulOffsetInDsgMem; int eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; int ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBufferInit,*p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; int ucNbRules; void *p_stSchedule; } AI_tdstComport;
typedef struct {
    AI_tdstComport *table,*p_stPrevComport,*p_stCurrentComport;
    int count;
    void *p_stActionTable,*p_stCurrentSchedule;
} AI_tdstIntelligence;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct Object {
    AI_tdstMind *mind;
    tdxHandleToState *h_3dData;
    void *h_CollSet,*h_Dynam;
} tdstEngineObject;
struct Super {
    Std st;
    tdstEngineObject obj;
    MTH3D_tdstVector *hGlobalMatrix;
    HIE_tdstSuperObject *hFatherDyn;
};
typedef struct {
    HIE_tdstSuperObject *hero,*controller,*world,*primary;
    tdstEngineObject *object;
    AI_tdstMind *mind,*base;
    AI_tdstComport *table,*actions,*reflex;
    uint64_t lease;
    unsigned long owner,connection;
    int seat;
} OsoStaged;
#define RAYMAN2_AI_WPGRAPHE_H
typedef void *WP_tdhWayPoint;
typedef struct GraphNode { struct GraphNode *next; WP_tdhWayPoint m_hWayPoint; } GraphNode,*WP_tdhGraphNode;
typedef struct { GraphNode *m_hListOfNode; } Graph,*WP_tdHandleOfGraph;
#define LST2_M_DynamicGetFirstElement(a) (*(a))
#define LST2_M_DynamicGetNextElement(a) ((a)->next)
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define M_GetMSHandle(so,k) ((so)->obj.h_3dData)
#define fn_h3dDataGetCurrentState(x) (*(x))
#define fn_h3dDataGetFirstStateOfAction(x) (*(x))
#define fn_p_stGetAnimInState(x) (x)
#define fn_vStandardGameSetCustomBits(st,b) ((st)->ulCustomBits=(b))
typedef int AI_tdstGetSetParam;
static AI_tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
static HIE_tdstSuperObject world,npc,door,trigger,heroes[4],camera,*bound[4],*gp_stDynamicWorld=&world;
static struct {
    const char *szLevelName;
    int xDemoMode,lSubMapNumber;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static unsigned long ids[4],socket_id[4];
static uint64_t leases[4];
static unsigned fresh,dead,terminal;
static int host=1,client,reconnect,paused,oso_visit_started=1,oso_stage;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static AI_tdstIntelligence *g_p_stIntelligence;
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_director_host(void) { return host && !client; }
static int oso_seat(void) { return client; }
static int oso_life_wiped(void) { return dead==15; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnect; }
static int oso_scene_active(void) { return 0; }
static int oso_control_sequence(void) { return 0; }
static int oso_world_required(void) { return 1; }
static unsigned oso_fresh_clones(void) { return fresh; }
static int oso_hero_terminal(HIE_tdstSuperObject *so) { return !!(terminal&(1u<<(so-heroes))); }
static HIE_tdstSuperObject *oso_player_actor(int seat) { return bound[seat-1]; }
static unsigned long oso_owner_id(int i) { return ids[i]; }
static uint64_t oso_actor_generation(int seat) { return leases[seat-1]; }
static unsigned long oso_staged_connection(int seat) { return socket_id[seat-1]; }
static int oso_staged_live(OsoStaged *s)
{
    return s->hero==bound[s->seat-1] && s->hero->st.ucHitPoints &&
        !((fresh|dead|terminal)&(1u<<(s->seat-1))) && s->hero->hGlobalMatrix &&
        (s->hero->st.ucMiscFlags&GAM_C_Active);
}
static AI_tdstMind *oso_staged_mind(tdstEngineObject *o) { return o ? o->mind : NULL; }
static AI_tdstComport *oso_staged_table(AI_tdstIntelligence *a,int n)
{ return a && n==a->count ? a->table : NULL; }
static int oso_std_camera_operand(AI_tdstNodeInterpret *n)
{ return n->uParam.p_stEngObjValue==&camera.obj; }
static int PLA_fn_bSetNewState(HIE_tdstSuperObject *so,tdxHandleToState a,int f,int e,int skip)
{ assert(f && !e && skip); *so->obj.h_3dData=a; return 1; }
static int fn_ucChangeComportIntell(AI_tdstIntelligence *ai,AI_tdstComport *c)
{ ai->p_stPrevComport=ai->p_stCurrentComport; ai->p_stCurrentComport=c; return 1; }
static void oso_ai_observe(void *actor,int rule,const char *name,int seat)
{ assert(actor==&npc && rule==1 && name && seat>0 && seat<=4); }
static const char *env(const char *name)
{ return !strcmp(name,"OSO_EXPECT_MAP") ? g_stEngineStructure.szLevelName : "1"; }
static HIE_tdstSuperObject *oso_ly_find(int,int,int,const char *);
#define getenv env
#include "oso_teensie_escort.h"
#undef getenv

static const OsoTeensieProfile *p;
static AI_tdstNodeInterpret trees[24][80],original[24][80];
static AI_tdstComport table[13],actions[46],reflex[16];
static AI_tdstIntelligence ai,main_ai={actions,NULL,NULL,46,NULL,NULL},
    main_reflex={reflex,NULL,NULL,16,NULL,NULL};
static Rule rules[24];
static GraphNode points[31];
static Graph graph={points},*network=&graph;
static char initial[80],live[80],body[4][523];
static AI_tdstDsgVarInfo npc_fields[]={{0,9,0},{4,9,0},{8,17,0},{12,7,0},{16,7,0},
    {20,8,0},{44,2,0},{24,16,0},{28,11,0},{40,7,0}},hero_fields[115];
static AI_tdstDsgVar schema={npc_fields,45,10},*descriptor=&schema,
    ray={hero_fields,523,115},*ray_schema=&ray;
static AI_tdstDsgMem mem={&descriptor,initial,live},hero_mem[4];
static AI_tdstMind controller={&ai,NULL,&mem},minds[4];
static tdstAnim3d dance={164,115},idle={0,15},npc_action={1,10};
static tdxHandleToState pose[4];
static MTH3D_tdstVector pos[4],origin;
static int waits,complete,ground[4],arrived,activated,partial,reading,skip_activate;

static HIE_tdstSuperObject *oso_ly_find(int uid,int fam,int model,const char *name)
{
    HIE_tdstSuperObject *so=uid==p->npc.uid ? &npc : uid==p->portal.uid ? &door : &trigger;
    return so->st.otObjectPersonalType==uid-1 && so->st.otObjectFamilyType==fam &&
        so->st.otObjectModelType==model && name ? so : NULL;
}

static void load(void)
{
    int i,j;
    for (i=0;i<24;i++) {
        unsigned k;
        rules[i].p_stNodeInterpret=trees[i];
        for (k=0;k<oso_teensie_rules[i].length;k++) {
            AI_tdstNodeInterpret *n=&trees[i][k];
            unsigned z,t;
            unsigned long v;
            assert(scanf("%u %u %lu",&z,&t,&v)==3);
            n->ucDepth=(unsigned char)z;
            n->eType=(unsigned char)t;
            n->uwNodeToSkip=7;
            n->uParam.ulValue=v;
            if (t==28) n->uParam.pComport=table+v-1;
            if (t==23) n->uParam.p_stEngObjValue=v==1 ? &heroes->obj : &camera.obj;
            if (t==24) n->uParam.tdxstHandleToState=v==2 ? &dance : v==3 ? &idle : &npc_action;
        }
    }
    memcpy(original,trees,sizeof trees);
    for (j=0;j<13;j++) {
        table[j].p_stRules=rules+oso_teensie_first[j];
        table[j].ucNbRules=oso_teensie_first[j+1]-oso_teensie_first[j];
    }
}

static void setup(unsigned mask)
{
    HIE_tdstSuperObject *actors[]={&trigger,&npc,&door};
    const OsoTeensieId *cast[]={&p->trigger,&p->npc,&p->portal};
    float radii[]={(float)p->follow,(float)p->finish};
    void *seed=p->seed ? points+p->seed-1 : NULL;
    int i;
    oso_teensie_reset();
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.szLevelName=p->level;
    g_stEngineStructure.lSubMapNumber=0;
    g_p_stIntelligence=&ai;
    ai=(AI_tdstIntelligence){table,table,table,13,&ai,NULL};
    for (i=0;i<3;i++) {
        actors[i]->st=(Std){cast[i]->uid-1,GAM_C_Active,0,cast[i]->family,cast[i]->model,
            actors[i],0,0,0};
    }
    npc.st.ucMiscFlags|=p->misc;
    npc.st.ulCustomBits=p->flags;
    npc.st.ucTransparencyZoneMin=p->low;
    npc.st.ucTransparencyZoneMax=p->high;
    npc.obj.mind=&controller;
    npc.hFatherDyn=&world;
    npc.hGlobalMatrix=&origin;
    for (i=0;i<p->count;i++) points[i]=(GraphNode){i+1<p->count ? points+i+1 : NULL,points+i};
    memcpy(initial,actors,sizeof(void *));
    memcpy(initial+sizeof(void *),actors+2,sizeof(void *));
    memcpy(initial+2*sizeof(void *),&network,sizeof network);
    memcpy(initial+3*sizeof(void *),radii,sizeof radii);
    memcpy(initial+3*sizeof(void *)+8,&seed,sizeof seed);
    memcpy(live,initial,sizeof live);
    hero_fields[9]=(AI_tdstDsgVarInfo){519,2,0};
    hero_fields[16].ulOffsetInDsgMem=515;
    hero_fields[57].ulOffsetInDsgMem=505;
    hero_fields[99].ulOffsetInDsgMem=491;
    memset(body,0,sizeof body);
    for (i=0;i<4;i++) {
        bound[i]=mask&(1u<<i) ? heroes+i : NULL;
        heroes[i].st=(Std){i,GAM_C_Active,10,0,0,heroes+i,0,0,0};
        heroes[i].hGlobalMatrix=pos+i;
        pos[i].x=110.0f;
        hero_mem[i]=(AI_tdstDsgMem){&ray_schema,NULL,body[i]};
        minds[i]=(AI_tdstMind){&main_ai,&main_reflex,hero_mem+i};
        heroes[i].obj=(tdstEngineObject){minds+i,pose+i,heroes+i,dyn+i};
        pose[i]=&idle;
        body[i][515]=1;
        ground[i]=1;
        ids[i]=(unsigned long)(10+i);
        leases[i]=UINT64_C(0x100000001)+(unsigned)i;
        socket_id[i]=(unsigned long)(20+i);
    }
    fresh=dead=terminal=0;
    client=paused=reconnect=waits=complete=arrived=activated=partial=skip_activate=0;
    reading=-1;
}

static int operand(int index)
{
    AI_tdstNodeInterpret *n=oso_teensie_run.root+index;
    void *o=oso_teensie_ref(&npc,n);
    int i;
    assert(!oso_teensie_ref(&door,n));
    for (i=0;i<4;i++) if (o==&heroes[i].obj) return reading=i;
    abort();
}

/* The stub, not the adapter, owns all native successes, branches and waits.
 * Execute each body access through the indexed recipient hook. */
static AI_tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *so,AI_tdstNodeInterpret *cursor,AI_tdstGetSetParam *value)
{
    AI_tdstNodeInterpret *r=oso_teensie_run.root;
    int i,b=oso_teensie_phase(table,ai.p_stCurrentComport);
    assert(so==&npc);
    *value=1;
#define STEP(k) do { if (!oso_teensie_step(so,r+(k))) return cursor; } while (0)
#define EDGE(k) fn_ucChangeComportIntell(&ai,r[k].uParam.pComport)
    STEP(cursor-r);
    if (b==1 && g_ucNRule==1) {
        door.st.ucMiscFlags=0;
        oso_teensie_portal(so,&door.obj,r+17,0);
    } else if (b==1 && g_ucNRule==3 && ((trigger.st.ulCustomBits&(1ul<<27)) ||
               (trigger.st.ucMiscFlags&GAM_C_DesactivateAtAll))) {
        STEP(14);
        if (skip_activate) { STEP(16); return cursor; }
        door.st.ucMiscFlags=GAM_C_Active;
        oso_teensie_portal(so,&door.obj,r+16,1);
        STEP(16);
        ++activated;
    } else if (b==1 && g_ucNRule==4) EDGE(1);
    else if (b==2 && (trigger.st.ulCustomBits&(1ul<<27))) {
        if (cursor==r) {
            STEP(6);
            if (p->seed) { EDGE(35); return cursor; }
            operand(40);
        }
        if (waits) return cursor;
        memcpy(live+3*sizeof(void *)+8,&points->m_hWayPoint,sizeof(void *));
        EDGE(75);
    } else if (b==8 && g_ucNRule==2) EDGE(12);
    else if (b==6) EDGE(11);
    else if (b==7 && !waits) { operand(21); EDGE(44); }
    else if (b==3 && g_ucNRule==1) {
        if (!arrived) return cursor;
        if (pos[operand(11)].x<p->finish) EDGE(34);
        else operand(40);
    } else if (b==3 && g_ucNRule==2 && !arrived) EDGE(38);
    else if (b==4 && g_ucNRule==2 && arrived) EDGE(6);
    else if (b==4 && g_ucNRule==3 && pos[operand(3)].x>p->follow+1) EDGE(16);
    else if (b==5 && g_ucNRule==1) operand(4);
    else if (b==5 && g_ucNRule==2 && pos[operand(3)].x<p->follow-1) EDGE(37);
    else if (b==9) {
        if ((npc.st.ulCustomBits&2048) && !oso_teensie_visible(so,so,2048,r+11)) return cursor;
        assert(!oso_teensie_visible(so,so,2048,r+10) && !oso_teensie_visible(so,&door,2048,r+11));
        if (!ground[operand(15)] || body[operand(20)][519]==4 ||
            (heroes[operand(26)].st.ulCustomBits&65536)) return cursor;
        STEP(30);
        heroes[operand(31)].st.ulCustomBits|=65536;
        STEP(35);
        body[operand(37)][515]=0;
        pose[operand(41)]=&dance;
        if (partial) return cursor;
        body[operand(46)][491]=0;
        body[operand(51)][505]=1;
        EDGE(60);
    } else if (b==13) {
        assert(!oso_teensie_ref(so,r+2));
        if (!complete) return cursor;
        STEP(8);
        pose[operand(11)]=&idle;
        body[operand(16)][515]=1;
        heroes[operand(20)].st.ulCustomBits&=~65536ul;
        body[operand(26)][491]=1;
        body[operand(31)][505]=0;
        EDGE(35);
    } else if (b==12 && g_ucNRule==1) {
        STEP(17);
        if (skip_activate) { STEP(19); return cursor; }
        door.st.ucMiscFlags=GAM_C_Active;
        oso_teensie_portal(so,&door.obj,r+19,1);
        ++activated;
    }
    for (i=0;i<4;i++) assert(heroes[i].st.ucHitPoints<=10);
    return cursor;
#undef EDGE
#undef STEP
}

static int run(int phase,int rule,int resume)
{
    int value=0;
    AI_tdstNodeInterpret *r=table[phase-1].p_stRules[rule-1].p_stNodeInterpret;
    int result;
    assert(ai.p_stCurrentComport==table+phase-1);
    g_ucNRule=rule;
    result=oso_teensie_rule(&npc,&ai,r+(resume<0 ? 0 : resume),&value,resume<0);
    assert(!oso_teensie_running);
    if (result==1) assert(value);
    return result;
}
#define PLAY(b,j) assert(run(b,j,-1)==1)
static void begin(void)
{
    PLAY(1,1);
    assert(oso_teensie_handoff(&door,NULL,NULL,NULL)==-1 && !activated);
    PLAY(1,2);
    assert(run(1,2,0)==1);
    PLAY(1,3);
}
static void rescue(int i)
{
    begin();
    PLAY(1,4);
    PLAY(2,1);
    assert(!oso_teensie.cast.seat);
    trigger.st.ulCustomBits|=1ul<<27;
    waits=1;
    PLAY(2,1);
    assert(oso_teensie.cast.seat==i+1 && !activated);
    if (p->seed) {
        PLAY(8,1);
        assert(run(8,1,3)==1);
        PLAY(8,2);
        PLAY(6,1);
        PLAY(7,1);
        waits=0;
        assert(run(7,1,12)==1);
    } else {
        waits=0;
        assert(run(2,1,46)==1);
    }
    assert(reading==i);
}
static void ready(int i)
{
    pos[i].x=1;
    rescue(i);
    arrived=1;
    PLAY(3,1);
}
static void lock(int i)
{
    ready(i);
    PLAY(9,1);
    PLAY(13,1);
    assert(oso_teensie.locked && pose[i]==&dance && body[i][505] && !body[i][515] &&
           (heroes[i].st.ulCustomBits&65536) && !activated);
}

static void success(int i)
{
    unsigned long owner=0,connection=0;
    uint64_t lease=0;
    int j=(i+1)%4;
    setup(15);
    pos[i].x=1;
    rescue(i);
    pos[j].x=0;
    PLAY(3,1);
    PLAY(3,2);
    pos[i].x=(float)p->follow+1;
    PLAY(4,3);
    ++pos[i].x;
    PLAY(4,3);
    PLAY(5,1);
    pos[i].x=(float)p->follow-1;
    PLAY(5,2);
    --pos[i].x;
    PLAY(5,2);
    arrived=1;
    PLAY(4,2);
    pos[i].x=(float)p->finish;
    PLAY(3,1);
    assert(reading==i);
    pos[i].x=1;
    PLAY(3,1);
    if (i) npc.st.ulCustomBits|=2048;
    ground[i]=0;
    PLAY(9,1);
    ground[i]=1;
    body[i][519]=4;
    PLAY(9,1);
    body[i][519]=0;
    heroes[i].st.ulCustomBits|=65536;
    PLAY(9,1);
    heroes[i].st.ulCustomBits=0;
    PLAY(9,1);
    assert(oso_teensie_template_busy()==!i && pose[i]==&dance && pose[j]==&idle);
    paused=1;
    oso_teensie_tick();
    assert(run(13,1,-1)<0 && oso_teensie.locked);
    paused=0;
    PLAY(13,1);
    assert(!activated && oso_teensie.locked);
    complete=1;
    PLAY(13,1);
    assert(!oso_teensie.locked && !activated && pose[i]==&idle && body[i][515] &&
           body[i][491] && !body[i][505] && !heroes[i].st.ulCustomBits && !body[j][491]);
    skip_activate=1;
    assert(run(12,1,-1)<0);
    assert(!activated && oso_teensie_handoff(&door,NULL,NULL,NULL)==-1);
    skip_activate=0;
    PLAY(12,1);
    assert(activated==1 && oso_teensie_handoff(&door,&owner,&lease,&connection)==i+1);
    assert(owner==ids[i] && lease==leases[i] && connection==socket_id[i]);
    assert(!oso_teensie_handoff(&trigger,NULL,NULL,NULL));
    assert(run(12,1,33)==0 && !run(12,2,-1));
    ++socket_id[i];
    assert(!oso_teensie_handoff(&door,&owner,&lease,&connection));
    assert(!owner && !lease && !connection && !oso_teensie.cast.seat);
}

static void loss(void)
{
    unsigned long replacement[]={10,201,12,13};
    int k;
    for (k=0;k<6;k++) {
        setup(6);
        lock(1);
        heroes[1].st.ulCustomBits|=32;
        switch (k) {
        case 0: heroes[1].st.ucHitPoints=0; break;
        case 1: oso_teensie_presence(4,ids); bound[1]=NULL; break;
        case 2: ++socket_id[1]; break;
        case 3: reconnect=1; break;
        case 4: terminal=2; break;
        case 5: oso_teensie_presence(6,replacement); break;
        }
        oso_teensie_tick();
        assert(!oso_teensie.locked && !activated && heroes[1].st.ulCustomBits==32 &&
               body[1][515] && !body[1][491] && !body[1][505]);
        assert(pose[1]==((k==0 || k==4) ? &dance : &idle));
        reconnect=0;
        assert(run(13,1,-1)<0 && !activated);
        pos[1].x=130;
        PLAY(3,1);
        assert(reading==2);
        pos[2].x=1;
        PLAY(3,1);
        PLAY(9,1);
        complete=1;
        PLAY(13,1);
        PLAY(12,1);
        assert(oso_teensie_handoff(&door,NULL,NULL,NULL)==3);
    }
    for (k=0;k<4;k++) {
        setup(6);
        lock(1);
        if (k==0) leases[1]+=UINT64_C(1)<<32;
        if (k==1) ids[1]++;
        if (k==2) fresh=2;
        if (k==3) heroes[1].obj.h_3dData=pose+2;
        oso_teensie_tick();
        assert(!oso_teensie.locked && !activated && body[1][505] &&
               heroes[1].st.ulCustomBits==65536 && !heroes[2].st.ulCustomBits);
    }
    setup(2);
    ready(1);
    partial=1;
    assert(run(9,1,-1)<0 && !activated && !heroes[1].st.ulCustomBits &&
           body[1][515] && pose[1]==&idle);
    setup(1);
    lock(0);
    oso_teensie_reset();
    assert(!oso_teensie_template_busy() && !heroes[0].st.ulCustomBits && !activated);
}

static void controls(void)
{
    int i;
    for (i=0;i<2;i++) {
        setup(0);
        if (i) trigger.st.ucMiscFlags|=GAM_C_DesactivateAtAll;
        else trigger.st.ulCustomBits|=1ul<<27;
        begin();
        assert(activated==1 && !oso_teensie.cast.seat && !oso_teensie_handoff(&door,NULL,NULL,NULL));
    }
    setup(15);
    trigger.st.ulCustomBits|=1ul<<27;
    PLAY(1,1);
    PLAY(1,2);
    skip_activate=1;
    assert(run(1,3,-1)<0 && run(1,4,-1)<0 && !activated);
    setup(15);
    fresh=1; dead=2; terminal=4;
    ready(3);
    assert(run(9,1,1)<0 && !activated);
    setup(3);
    pos[0].x=0;
    heroes[0].st.ucHitPoints=0;
    lock(1);
    trees[23][31].uParam.p_stEngObjValue=&camera.obj;
    assert(run(13,1,-1)<0 && !heroes[1].st.ulCustomBits && !activated);
    memcpy(trees,original,sizeof trees);
    setup(2);
    client=1;
    assert(!run(1,1,-1));
    client=0;
    npc.st.otObjectPersonalType=46;
    assert(!run(1,1,-1));
    setup(2);
    npc.st.otObjectModelType++;
    assert(run(1,1,-1)<0);
    setup(2);
    live[sizeof(void *)]^=1;
    assert(run(1,1,-1)<0);
    setup(2);
    live[3*sizeof(void *)]^=1;
    assert(run(1,1,-1)<0);
    setup(2);
    live[3*sizeof(void *)+8]^=1;
    assert(run(1,1,-1)<0);
    setup(2);
    trees[18][28].uParam.ulValue=18;
    assert(run(1,1,-1)<0);
    memcpy(trees,original,sizeof trees);
    setup(2);
    lock(1);
    ai.p_stCurrentComport=table+11;
    oso_teensie_tick();
    assert(!heroes[1].st.ulCustomBits && run(12,1,-1)<0 && !activated);
}

int main(int argc,char **argv)
{
    unsigned i;
    assert(argc==2);
    for (i=0;i<sizeof oso_teensie_profiles/sizeof *oso_teensie_profiles;i++)
        if (!strcmp(argv[1],oso_teensie_profiles[i].level)) p=oso_teensie_profiles+i;
    assert(p);
    load();
    for (i=0;i<4;i++) success((int)i);
    loss();
    controls();
    assert(!memcmp(trees,original,sizeof trees));
    printf("PASS %s escort, waits, lock/release, activation, interruption and repeat\n",p->level);
    return 0;
}
