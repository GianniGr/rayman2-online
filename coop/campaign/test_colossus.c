/* Isolated C11 fixture. The command stub, not the routing policy, owns
 * the branch results, bit write, matrix operations and behavior edges. */
#include <assert.h>
#include <float.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536, OSO_ENCOUNTER_DEFEATED=5, E_ti_PersoRef=23 };
#define MTH_C_InfinitPlus FLT_MAX
typedef struct Super HIE_tdstSuperObject;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    union { int32_t lValue; float xValue; struct Engine *p_stEngObjValue; void *pComport; } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules,*p_stSchedule; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
    void *p_stCurrentSchedule;
} AI_tdstIntelligence;
typedef struct {
    void *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucMiscFlags,platform;
    unsigned long ulCustomBits;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
typedef struct Engine { AI_tdstMind *mind; HIE_tdstSuperObject *so; } tdstEngineObject;
typedef struct { HIE_tdstSuperObject *support; } DNM_tdstDynamics;
typedef struct { float x,y,z; } Vector;
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    Vector *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
    AI_tdstMind mind;
    AI_tdstDsgMem mem;
    AI_tdstIntelligence ai;
    DNM_tdstDynamics dyn;
    Vector pos;
    char vars[523],initial[523];
};
typedef struct { int changed; } AI_tdstGetSetParam;
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static HIE_tdstSuperObject heroes[4],*bound[4],*gp_stDynamicWorld;
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor,*h_StdCamCaracter;
    const char *szLevelName;
    int xDemoMode;
    long lSubMapNumber;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static AI_tdstIntelligence *g_p_stIntelligence;
static int host,client,paused,reconnect,scene,oso_visit_started,oso_stage,oso_collect;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned active,dead,terminal,fresh;
static unsigned long identities[4],connections[4];
static uint64_t leases[4];
static const char *expected_map,*campaign;
static int boarded,centered;
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static unsigned fn_ucStandardGameGetPlatFormType(Std *st) { return st->platform; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==69 ? "YAL_MIC_GeantVert_I2" : "YAL_MIC_TeteDuGeantVert_I3"; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_director_host(void) { return host && !client; }
static int oso_seat(void) { return client; }
static int oso_life_wiped(void) { return !(active&~dead); }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned oso_hero_terminal(HIE_tdstSuperObject *h)
{ return terminal&(1u<<(h-heroes)); }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnect; }
static int oso_scene_active(void) { return scene; }
static int oso_control_sequence(void) { return 0; }
static int oso_world_required(void) { return 1; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned long oso_owner_id(unsigned i) { return identities[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return leases[seat-1]; }
static unsigned long oso_direct_connection(unsigned seat) { return connections[seat-1]; }
static unsigned oso_active_roster(void) { return active; }
static int oso_fr_snapshot(unsigned long sockets[4])
{
    for (unsigned i=0;i<4;i++) {
        sockets[i]=(active&(1u<<i)) ? connections[i] : 0;
        if (!(active&(1u<<i))) continue;
        if (!sockets[i] || !identities[i] || sockets[i]<identities[i]) return 0;
        for (unsigned j=0;j<i;j++)
            if (sockets[i]==sockets[j]) return 0;
    }
    return 1;
}
static unsigned oso_campaign_live(unsigned require_active)
{ assert(require_active); return active&~dead&~terminal; }
static HIE_tdstSuperObject *oso_player_actor(unsigned seat) { return bound[seat-1]; }
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *h) { return &h->dyn; }
static HIE_tdstSuperObject *oso_live_support(unsigned seat)
{
    HIE_tdstSuperObject *h=bound[seat-1];
    return h && h->dyn.support==h->hFatherDyn ? h->dyn.support : NULL;
}
static AI_tdstMind *oso_fade_mind(tdstEngineObject *o) { return o->mind; }
static HIE_tdstSuperObject *oso_morb_hero(unsigned seat,unsigned live)
{
    unsigned i=seat-1;
    HIE_tdstSuperObject *h=bound[i];
    if (!(live&(1u<<i)) || !h || !identities[i] || !leases[i] || !h->st.ucHitPoints ||
        !(h->st.ucMiscFlags&GAM_C_Active) || !h->hGlobalMatrix ||
        ((seat==1)!=(h==g_stEngineStructure.g_hMainActor))) return NULL;
    return h;
}
static float oso_morb_square(HIE_tdstSuperObject *a,HIE_tdstSuperObject *h)
{
    float x=h->pos.x-a->pos.x,y=h->pos.y-a->pos.y,z=h->pos.z-a->pos.z;
    return x*x+y*y+z*z;
}
static void oso_ai_observe(void *,unsigned,const char *,int);
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_EXPECT_MAP")) return expected_map;
    if (!strcmp(key,"OSO_CAMPAIGN")) return campaign;
    assert(!strcmp(key,"OSO_DIR"));
    return "fixture";
}
#define getenv env
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#include "oso_colossus.h"

static HIE_tdstSuperObject world,head,body,camera;
static void oso_ai_observe(void *actor,unsigned rule,const char *name,int seat)
{
    assert(actor==&head && rule==1);
    if (!strcmp(name,"COLOSSUS_BOARD_SEAT")) boarded=seat;
    else { assert(!strcmp(name,"COLOSSUS_CENTER_SEAT")); centered=seat; }
}

static AI_tdstNodeInterpret board[28],follow[11],center[41],stop[18];
static Rule rules[]={{board},{follow},{center},{stop}};
static AI_tdstComport c[]={{rules,NULL,1},{rules+1,NULL,1},{rules+2,NULL,1}},b[6];
static AI_tdstScriptAI script={c,3},*table=&script,receiver={b,6},*bt=&receiver;
static AI_tdstDsgVarInfo fields[115],link[]={{0,9,0},{sizeof(void *),11,0}};
static AI_tdstDsgVar model={fields,523,115},*ray=&model;
static AI_tdstDsgVar platform={link,sizeof(void *)+12,2},*schema=&platform;
static int if16,follows,aligns,moves,writes,reads;
enum Fault { OK, NO_BIT, NO_EDGE, LOST_BEFORE_BIT, LOST_BEFORE_ALIGN, LOST_BEFORE_MOVE,
             RELEASE_BEFORE_MOVE, SKIP_CAMERA, WRONG_SITE, NO_RELEASE };
static enum Fault fault;

static void load(AI_tdstNodeInterpret *n,const OsoColNode *spec)
{
    for (;;n++,spec++) {
        n->uwNodeToSkip=77;
        n->ucDepth=spec->depth;
        n->eType=spec->type;
        switch (spec->arg) {
        case COL_I2: n->uParam.pComport=c+1; break;
        case COL_I3: n->uParam.pComport=c+2; break;
        case COL_BODY_I6: n->uParam.pComport=b+5; break;
        case COL_MAIN: n->uParam.p_stEngObjValue=&heroes[0].obj; break;
        case COL_CAMERA: n->uParam.p_stEngObjValue=&camera.obj; break;
        default: n->uParam.lValue=spec->arg; break;
        }
        if (!spec->depth) return;
    }
}

static void setup(unsigned mask)
{
    unsigned i;
    HIE_tdstSuperObject *link_body=&body;
    oso_colossus_reset();
    expected_map=g_stEngineStructure.szLevelName="Plum_10";
    campaign="1";
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.h_StdCamCaracter=&camera;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=27;
    g_stEngineStructure.lSubMapNumber=2;
    active=mask;
    host=oso_visit_started=g_ucNRule=if16=1;
    dead=terminal=fresh=client=paused=reconnect=scene=oso_collect=g_ucIsInMacro=0;
    boarded=centered=follows=aligns=moves=writes=reads=0;
    fault=OK;
    gp_stDynamicWorld=&world;
    world.hFirstElementDyn=&head;
    fields[9]=(AI_tdstDsgVarInfo){519,2,0};
    for (i=0;i<7;i++) {
        HIE_tdstSuperObject *h=i<4 ? heroes+i : i==4 ? &head : i==5 ? &body : &camera;
        *h=(HIE_tdstSuperObject){0};
        h->hGlobalMatrix=&h->pos;
        h->hFatherDyn=&world;
        h->st.h_SuperObject=h;
        h->obj=(tdstEngineObject){&h->mind,h};
        h->mind=(AI_tdstMind){&model,&h->ai,NULL,&h->mem};
        h->mem=(AI_tdstDsgMem){i<4 ? &ray : &schema,h->initial,h->vars};
        h->st.ucMiscFlags=4;
        if (i<4) {
            h->st.otObjectPersonalType=i ? 65536+i : 0;
            h->st.ucHitPoints=10-i;
            bound[i]=mask&(1u<<i) ? h : NULL;
            identities[i]=42+i;
            connections[i]=82+i;
            leases[i]=UINT64_C(0x100000008)+i;
        }
    }
    head.hNextBrotherDyn=&body;
    head.st=(Std){70,27,35,3,4,1,0x252,&head};
    body.st=(Std){69,27,34,3,4,0,0x52,&body};
    camera.st=(Std){1,1,1,0,4,0,0,&camera};
    camera.pos=(Vector){10,20,30};
    head.ai=(AI_tdstIntelligence){&table,c,c,NULL};
    body.ai=(AI_tdstIntelligence){&bt,b+1,b+2,NULL};
    for (i=0;i<6;i++) b[i]=(AI_tdstComport){rules+3,NULL,i==0 ? 3 : i==1 ? 2 : 1};
    memcpy(head.initial,&link_body,sizeof link_body);
    memcpy(head.vars,&link_body,sizeof link_body);
    load(board,oso_col_board);
    load(follow,oso_col_follow);
    load(center,oso_col_center);
    load(stop,oso_col_stop);
}

static HIE_tdstSuperObject *subject(AI_tdstNodeInterpret *n)
{
    assert(n->eType==23 && n->uParam.p_stEngObjValue);
    return n->uParam.p_stEngObjValue->so;
}

static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n,
                                             AI_tdstGetSetParam *value)
{
    HIE_tdstSuperObject *h;
    Vector sample;
    float dx,dy,dz;
    int boarding=head.ai.p_stCurrentComport==c,i;
    char *scratch=head.vars+sizeof(void *);
    assert(oso_colossus_running && actor==&head && n!=board && n!=center && subject(n+6)==&camera);
    for (i=0;i<(boarding ? 28 : 41);i++) assert(!n[i].uwNodeToSkip);
#define STEP(k) do { if (!oso_colossus_step(actor,n+(k))) return; } while (0)
    if (fault!=SKIP_CAMERA) STEP(0);
    if (boarding) {
        ++follows;
        STEP(3);
        memcpy(scratch,&camera.pos,sizeof camera.pos);
        STEP(8);
        assert(n[8].uParam.lValue==5 && n[12].uParam.lValue==104);
        if (!if16) return;
        h=subject(n+11);
        assert(subject(n+16)==h && n[17].uParam.lValue==9);
        ++reads;
        if (h->dyn.support!=actor || h->mem.p_cDsgMemBuffer[519]) return;
        if (fault==LOST_BEFORE_BIT) ++connections[h-heroes];
        STEP(20);
        assert(n[23].uParam.lValue==28 && n[24].uParam.lValue==1);
        if (fault!=NO_BIT) { body.st.ulCustomBits|=1ul<<27; ++writes; }
        STEP(25);
        if (fault==NO_EDGE) return;
        head.ai.p_stPrevComport=c;
        head.ai.p_stCurrentComport=n[26].uParam.pComport;
    } else {
        memcpy(&sample,scratch,sizeof sample);
        dx=sample.x-camera.pos.x;
        dy=sample.y-camera.pos.y;
        dz=sample.z-camera.pos.z;
        if (!(dx*dx+dy*dy+dz*dz>n[8].uParam.xValue*n[8].uParam.xValue)) return;
        if (n[10].eType==4) {
            assert((dead || oso_col_pin.lost==COL_LEFT) && !n[14].ucDepth);
            if (!dead) assert(!oso_col_pin.hero && !oso_col_pin.recipient && !oso_col_pin.vars);
            STEP(10);
            assert(n[10].uParam.lValue==88 && n[11].uParam.lValue==1);
            STEP(12);
            assert(n[12].uParam.lValue==69 && n[13].uParam.pComport==c+1);
            head.ai.p_stPrevComport=c+2;
            head.ai.p_stCurrentComport=n[13].uParam.pComport;
            value->changed=1;
            return;
        }
        h=subject(n+11);
        if (fault==LOST_BEFORE_ALIGN) ++leases[h-heroes];
        STEP(10);
        ++aligns;
        STEP(14);
        assert(h==subject(n+19));
        sample=h->pos;
        STEP(22);
        sample.x=0;
        STEP(26);
        sample.y=0;
        memcpy(scratch,&sample,sizeof sample);
        if (fault==LOST_BEFORE_MOVE) ++connections[h-heroes];
        if (fault==RELEASE_BEFORE_MOVE) h->dyn.support=NULL;
        STEP(fault==WRONG_SITE ? 31 : 30);
        assert(h==subject(n+31));
        h->pos=sample;
        ++moves;
        STEP(36);
        STEP(38);
        if (fault==NO_RELEASE) return;
        head.ai.p_stPrevComport=c+2;
        head.ai.p_stCurrentComport=n[39].uParam.pComport;
    }
    value->changed=1;
#undef STEP
}

static int run(void)
{
    AI_tdstGetSetParam value={0};
    AI_tdstNodeInterpret *tree=head.ai.p_stCurrentComport->p_stRules->p_stNodeInterpret;
    AI_tdstNodeInterpret original[41];
    size_t bytes=tree==board ? sizeof board : tree==center ? sizeof center : sizeof follow;
    int result;
    memcpy(original,tree,bytes);
    g_p_stIntelligence=&head.ai;
    result=oso_colossus_rule(&head,&head.ai,tree,&value,1);
    assert(!oso_colossus_running && !oso_col_run && !memcmp(original,tree,bytes));
    return result;
}

static void ride(unsigned index)
{
    heroes[index].dyn.support=heroes[index].hFatherDyn=&head;
    heroes[index].pos=(Vector){1,2,3};
}

static void ready(void)
{
    setup(15);
    ride(1);
    heroes[0].vars[519]=8;
    assert(run()==1 && writes==1 && boarded==2 && head.ai.p_stCurrentComport==c+2);
    assert(run()==1 && !aligns); /* same native turn */
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    ride(3);
    heroes[3].pos.x=0;
    camera.pos.z+=6;
}

int main(void)
{
    int i;
    setup(3); dead=1; ride(1);
    assert(run()==1 && boarded==2);
    camera.pos.z+=6;
    assert(run()==1 && centered==2 && moves==1 && run()==0);
    for (i=0;i<3;i++) {
        setup(3); ride(0); ride(1);
        assert(run()==1 && boarded==1 && writes==1);
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        if (i==1) {
            terminal=1;
            oso_colossus_tick();
            assert(run()<0 && !moves);
        }
        dead=1;
        heroes[0].dyn.support=NULL;
        heroes[0].hFatherDyn=&world;
        camera.pos.z+=5;
        if (i!=2) oso_colossus_tick();
        run();
        assert(head.ai.p_stCurrentComport==c+2 && !aligns && !moves);
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        camera.pos.z+=1;
        oso_colossus_tick();
        run();
        if (head.ai.p_stCurrentComport!=c+1) return 70;
        assert(!centered && !aligns && !moves && writes==1);
        assert(oso_live_support(2)==&head && heroes[1].pos.y==2);
        assert(!oso_col_pin.seat && run()==0); /* native I2 follows #70 */
    }
    setup(3); ride(0); ride(1); assert(run()==1 && boarded==1);
    dead=1; ++connections[0]; camera.pos.z+=6;
    assert(run()<0 && head.ai.p_stCurrentComport==c+2 && !moves);
    setup(15);
    assert(run()==1 && follows==1 && !writes && !reads);
    heroes[1].hFatherDyn=&head;
    assert(run()==1 && !writes && !reads);
    heroes[1].dyn.support=&head;
    heroes[1].hFatherDyn=&world;
    assert(run()==1 && !writes && !reads);
    ride(1);
    if16=0;
    for (i=0;i<20;i++) {
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        assert(run()==1 && !writes && !reads && !oso_col_pin.seat);
    }
    if16=1;
    heroes[1].vars[519]=7;
    assert(run()==1 && reads==1 && !writes && !oso_col_pin.seat);
    heroes[1].vars[519]=0;
    heroes[0].vars[519]=7;
    ride(2);
    assert(run()==1 && boarded==2 && writes==1 && body.st.ulCustomBits==0x8000052);
    assert(body.ai.p_stCurrentComport==b+2 && head.st.ulCustomBits==0x252);
    ride(0);
    heroes[0].pos.x=0;
    heroes[1].vars[519]=8; /* I3 does not reevaluate DSG9 */
    camera.pos.x+=3;
    camera.pos.y+=4;
    assert(run()==1 && !aligns && !moves);
    camera.pos.z+=1;
    oso_colossus_tick();
    assert(run()==1 && centered==2 && aligns==1 && moves==1 && !oso_col_pin.seat);
    assert(!heroes[1].pos.x && !heroes[1].pos.y && heroes[1].pos.z==3 &&
           heroes[0].pos.y==2 && heroes[2].pos.y==2);
    world.hFirstElementDyn=NULL;
    assert(run()==0); /* native I2 still owns invalid body cleanup */
    rules[1].p_stNodeInterpret=center;
    assert(run()<0 && moves==1);
    rules[1].p_stNodeInterpret=follow;
    head.ai.p_stCurrentComport=c+2;
    assert(run()<0 && moves==1);
    setup(1); ride(0); assert(run()==1 && boarded==1);
    camera.pos.x+=7; assert(run()==1 && centered==1);
    setup(10); ride(3); assert(run()==1 && boarded==4);
    setup(15); ride(1); dead=2; assert(run()==1 && !writes);
    dead=0; terminal=2; assert(run()==1 && !writes);
    terminal=0; fresh=2; assert(run()==1 && !writes);
    fresh=0; connections[1]=0; assert(run()==1 && !writes);
    connections[1]=2; heroes[1].mem.p_cDsgMemBuffer=heroes[0].vars; assert(run()==1 && !writes);
    heroes[1].mem.p_cDsgMemBuffer=heroes[2].vars; assert(run()==1 && !writes);
    heroes[1].mem.p_cDsgMemBuffer=heroes[1].vars;
    fields[9].eDsgVarTypeId=0; assert(run()==1 && !writes);
    setup(3); ride(1); board[16].uParam.p_stEngObjValue=&camera.obj; assert(run()<0 && !writes);
    setup(3); ride(1); board[8].uParam.lValue=4; assert(run()<0 && !writes);
    setup(3); ride(1); board[23].uParam.lValue=29; assert(run()<0 && !writes);
    setup(3); ride(1); memset(head.initial,0,sizeof(void *)); assert(run()<0 && !writes);
    setup(3); ride(1); memset(head.vars,0,sizeof(void *)); assert(run()<0 && !writes);
    setup(3); ride(1); head.st.platform=0; assert(run()<0 && !writes);
    setup(3); ride(1); body.st.otObjectModelType=35; assert(run()<0 && !writes);
    setup(3); ride(1); body.st.ulCustomBits|=1ul<<27; assert(run()<0 && !writes);
    setup(3); ride(1); fault=NO_BIT; assert(run()<0 && !boarded);
    setup(3); ride(1); fault=NO_EDGE; assert(run()<0 && !boarded && writes==1);
    setup(3); ride(1); fault=LOST_BEFORE_BIT; assert(run()<0 && !writes);
    /* A confirmed vacancy is different from losing only a support,
     * pointer, lease or input sample. Never promote the other rider. */
    ready(); active=13; bound[1]=NULL; leases[1]=0;
    oso_colossus_tick();
    assert(run()==1 && run()==0 && !aligns && !moves && !centered && writes==1);
    ready(); connections[1]=100;
    assert(run()==1 && run()==0 && !aligns && !moves && !centered);
    ready(); connections[1]=80; assert(run()<0 && !aligns && !moves);
    ready(); connections[1]=100; oso_colossus_tick(); connections[1]=83;
    assert(run()<0 && !moves && !aligns);
    ready(); connections[1]=100; fresh=15;
    assert(run()<0 && !moves && !aligns);
    ready(); connections[1]=100; oso_colossus_tick(); head.vars[sizeof(void *)]^=1;
    assert(run()<0 && !moves && !aligns);
    ready(); connections[1]=100; oso_colossus_tick(); body.st.ulCustomBits&=~(1ul<<27);
    assert(run()<0 && !moves && !aligns);
    ready(); connections[1]=0; heroes[1].dyn.support=NULL; oso_colossus_tick();
    connections[1]=83; ride(1);
    assert(run()<0 && !moves && !aligns);
    ready(); ++identities[1]; assert(run()<0 && !moves);
    ready(); leases[1]+=UINT64_C(1)<<32; assert(run()<0 && !moves);
    ready(); ++connections[1]; assert(run()<0 && !moves);
    ready(); bound[1]=heroes+3; assert(run()<0 && !moves);
    ready(); dead=2; oso_colossus_tick(); dead=0; assert(run()<0 && !moves);
    ready(); active=13; oso_colossus_tick(); active=15; assert(run()<0 && !moves);
    ready(); heroes[1].dyn.support=&body; oso_colossus_tick(); ride(1); assert(run()<0 && !moves);
    ready(); heroes[1].hFatherDyn=&world; assert(run()<0 && !moves);
    ready(); heroes[1].st.ucHitPoints=0; assert(run()<0 && !moves);
    ready(); heroes[1].mem.p_cDsgMemBuffer=heroes[1].initial; assert(run()<0 && !moves);
    ready(); reconnect=1; oso_colossus_tick(); reconnect=0; assert(run()<0 && !moves);
    ready(); scene=1; oso_colossus_tick(); scene=0; assert(run()<0 && !moves);
    ready(); paused=1; oso_colossus_tick(); assert(run()<0 && !moves);
    paused=0; assert(run()==1 && centered==2);
    ready(); paused=1; ++connections[1]; oso_colossus_tick(); paused=0;
    --connections[1]; assert(run()<0 && !moves);
    ready(); oso_colossus_reset(); assert(run()<0 && !moves);
    ready(); ++g_stEngineStructure.lSubMapNumber; assert(run()<0 && !moves);
    ready(); expected_map="Plum_00"; assert(run()<0 && !moves);
    ready(); g_stEngineStructure.g_hNextMainActor=heroes+1; assert(run()<0 && !moves);
    ready(); head.ai.p_stPrevComport=c+1; assert(run()<0 && !moves);
    ready(); head.vars[sizeof(void *)]^=1; assert(run()<0 && !moves);
    ready(); body.st.ulCustomBits&=~(1ul<<27); assert(run()<0 && !moves);
    ready(); head.st.ulCustomBits|=GAM_C_CustBitNoAI; assert(run()<0 && !moves);
    ready(); center[6].uParam.p_stEngObjValue=&heroes[0].obj; assert(run()<0 && !moves);
    ready(); center[8].uParam.xValue=4; assert(run()<0 && !moves);
    ready(); center[31].ucDepth=4; assert(run()<0 && !moves);
    ready(); stop[2].uParam.lValue=27; assert(run()<0 && !moves);
    ready(); g_ucIsInMacro=1; assert(run()<0 && !moves);
    for (i=LOST_BEFORE_ALIGN;i<=WRONG_SITE;i++) {
        ready(); fault=(enum Fault)i;
        assert(run()<0 && !moves && !centered && run()<0 && !oso_col_pin.seat);
    }
    ready(); fault=NO_RELEASE; assert(run()<0 && moves==1 && run()<0 && moves==1);
    setup(3); client=1; assert(run()==0);
    client=0; campaign="0"; assert(run()==0);
    campaign="1"; g_stEngineStructure.szLevelName="Plum_00"; assert(run()==0);
    g_stEngineStructure.szLevelName="Plum_10"; head.st.otObjectPersonalType=69; assert(run()==0);
    return 0;
}
