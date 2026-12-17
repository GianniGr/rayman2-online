/* Isolated C11 fixture. A command stub supplies the observed branches of
 * the shared immediate rules. No engine, save system or level transition. */
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { void *p_stNode; unsigned char bUsed,ucNumRule; } AI_tdstActionTableEntry;
typedef struct {
    AI_tdstActionTableEntry *p_stEntry;
    unsigned char ucNbEntries,ucNbEntriesUsed,ucCurrentEntry;
} AI_tdstActionTable;
enum { GAM_C_CustBitNoAIWhenTooFar=0x80000 };
static int oso_cp_read_restore,oso_pending_finale,waiting,scripted,far;
int oso_online_save_lock;
static struct { int stage; } oso_cp_opening;
static int oso_scripted_entry(void) { return scripted; }
static int oso_encounter_waiting(void) { return waiting; }
static int fn_bStandardGameIsTooFar(void *st) { assert(st); return far; }
static unsigned oso_active_roster(void);
static unsigned oso_campaign_deaths(void);
static unsigned oso_hero_terminal(void *);
static void *oso_player_actor(int);
static void fn_vReinitComport(void *);
static void recovery_setup(void);
static void recovery_fault(int,int,void *);

enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536,C_AlwaysObjectType=65536,OSO_ENCOUNTER_DEFEATED=5,
       GLI_C_lIsNotGrided=8,E_ti_KeyWord=0,E_ti_PersoRef=23,eKeyWord_MainActor=12 };
typedef struct Super HIE_tdstSuperObject;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    union { int32_t lValue; float xValue; struct Engine *p_stEngObjValue;
            void *pComport; const char *szString; } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules,*p_stSchedule; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport,ucActionTableNbEntry; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
    void *p_stCurrentSchedule;
    AI_tdstActionTable *p_stActionTable;
    uintptr_t ulNoComportInit;
} AI_tdstIntelligence;
typedef struct {
    void *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { long lDrawMask; } Draw,*MS_tdxHandleTo3dData;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,ucSaveHitPoints;
    unsigned long ulCustomBits;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
typedef struct Engine { Brain *h_Brain; Std *h_StandardGame; Draw *h_3dData; } tdstEngineObject;
typedef struct { float x,y,z; } Vector;
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    Vector *hGlobalMatrix;
    long lDrawModeMask;
    float fTransparenceLevel;
    Std st;
    Draw draw;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstDsgMem mem;
    AI_tdstIntelligence ai;
    Vector pos;
    char vars[523];
};
typedef struct { int changed; } AI_tdstGetSetParam;
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define MTH_C_InfinitPlus FLT_MAX
static HIE_tdstSuperObject root,gates[2],heroes[4],*bound[4],*gp_stDynamicWorld;
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    int xDemoMode,ucPreviousLevel,ucExitIdToQuitPrevLevel;
    long lSubMapNumber;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static AI_tdstIntelligence *g_p_stIntelligence;
static int host,client,paused,reconnect,oso_visit_started,oso_stage,oso_collect;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned active,dead,terminal,fresh;
static unsigned long identities[4],connections[4];
static uint64_t leases[4];
static const char *expected,*campaign;
static int restores,observed;
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_director_host(void) { return host && !client; }
static int oso_seat(void) { return client; }
static int oso_life_wiped(void) { return active && !(active&~dead); }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnect; }
static int oso_scene_active(void) { return 0; }
static int oso_control_sequence(void) { return 0; }
static int oso_world_required(void) { return 1; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned long oso_owner_id(unsigned i) { assert(i<4); return identities[i]; }
static uint64_t oso_actor_generation(unsigned seat) { assert(seat && seat<=4); return leases[seat-1]; }
static unsigned long oso_direct_connection(unsigned seat) { return connections[seat-1]; }
static unsigned oso_campaign_live(unsigned require_active)
{ assert(require_active); return active&~dead&~terminal; }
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
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==80 ? "ARG_Transparence_Light_I1" : "ARG_Transparence_Light_I2"; }
static void PLA_fn_vUpdateTransparencyForModules(HIE_tdstSuperObject *hero)
{ assert(hero->fTransparenceLevel==231); ++restores; }
static void oso_ai_observe(void *actor,unsigned rule,const char *name,int seat)
{ assert((actor==gates || actor==gates+1) && rule==1 && name); observed=seat; }
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_EXPECT_MAP")) return expected;
    if (!strcmp(key,"OSO_CAMPAIGN")) return campaign;
    assert(!strcmp(key,"OSO_DIR"));
    return "fixture";
}
#define getenv env
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#include "oso_morb_fade.h"

static AI_tdstNodeInterpret init[5],entry[15],plane[55];
static Rule rules[]={{init},{entry},{plane}};
static AI_tdstComport c[]={{rules,NULL,1},{rules+1,NULL,1},{rules+2,NULL,1}};
static AI_tdstScriptAI script={c,3,3},*table=&script;
static AI_tdstDsgVarInfo fields[115],alpha={0,7,0};
static AI_tdstDsgVar model={fields,523,115},*ray=&model;
static AI_tdstDsgVar fade={&alpha,4,1},*light=&fade;
static int if8,requests,attempts,hp_calls;
enum Fault { OK, NO_EDGE, WRONG_RANGE, OLD_ALPHA, WRONG_ORIGIN, LOST_BEFORE_DSG, NO_SETTER,
             WRONG_RECIPIENT, LOST_BEFORE_HP, LOST_AFTER_HP, LOST_AT_REQUEST, WRONG_HP, WRONG_BYTES,
             WRONG_SITE, WRONG_LITERAL, WRONG_AUTO, WRONG_BRANCH, WRONG_ACTOR, POLICY_VETO };
static enum Fault fault;

static void load(AI_tdstNodeInterpret *n,const OsoFadeNode *spec)
{
    for (;;n++,spec++) {
        n->uwNodeToSkip=77;
        n->ucDepth=spec->depth;
        n->eType=spec->type;
        switch (spec->arg) {
        case MF_I2: n->uParam.pComport=c+1; break;
        case MF_I3: n->uParam.pComport=c+2; break;
        case MF_HERO: n->uParam.p_stEngObjValue=&heroes[0].obj; break;
        case MF_GLOB: n->uParam.szString="glob_10"; break;
        case MF_MORB: n->uParam.szString="morb_10$01$00"; break;
        default: n->uParam.lValue=spec->arg; break;
        }
        if (!spec->depth) return;
    }
}

static void setup(unsigned mask)
{
    unsigned i;
    float initial=255;
    oso_morb_fade_reset();
    expected=g_stEngineStructure.szLevelName="Morb_00";
    campaign="1";
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=27;
    g_stEngineStructure.ucPreviousLevel=g_stEngineStructure.ucExitIdToQuitPrevLevel=0;
    g_stEngineStructure.lSubMapNumber=0;
    active=mask;
    host=oso_visit_started=g_ucNRule=if8=1;
    dead=terminal=fresh=client=paused=reconnect=oso_collect=g_ucIsInMacro=0;
    restores=observed=attempts=requests=hp_calls=0;
    fault=OK;
    gp_stDynamicWorld=&root;
    root.hFirstElementDyn=gates;
    fields[16]=(AI_tdstDsgVarInfo){515,0,0};
    for (i=0;i<6;i++) {
        HIE_tdstSuperObject *h=i<4 ? heroes+i : gates+(i-4);
        *h=(HIE_tdstSuperObject){0};
        h->hGlobalMatrix=&h->pos;
        h->hFatherDyn=&root;
        h->st.h_SuperObject=h;
        h->obj=(tdstEngineObject){&h->brain,&h->st,&h->draw};
        h->brain.p_stMind=&h->mind;
        h->mind=(AI_tdstMind){i<4 ? &model : &fade,&h->ai,NULL,&h->mem};
        h->mem=(AI_tdstDsgMem){i<4 ? &ray : &light,NULL,h->vars};
        h->st.ucMiscFlags=4;
        if (i<4) {
            h->st.otObjectPersonalType=i ? 65536+i : 0;
            h->st.ucHitPoints=10-i;
            h->st.ucHitPointsMax=15;
            h->st.ucSaveHitPoints=1;
            h->lDrawModeMask=h->draw.lDrawMask=0x18;
            h->fTransparenceLevel=231;
            h->vars[515]=1;
            h->pos.x=40;
            bound[i]=mask&(1u<<i) ? h : NULL;
            identities[i]=42+i;
            connections[i]=82+i;
            leases[i]=UINT64_C(0x100000008)+i;
        } else {
            h->st.otObjectPersonalType=76+i;
            h->st.otObjectFamilyType=26;
            h->st.otObjectModelType=35;
            h->st.ulCustomBits=0x80000;
            h->ai=(AI_tdstIntelligence){&table,c,c+1,NULL,NULL,0};
            memcpy(h->vars,&initial,4);
            if (i==4) h->hNextBrotherDyn=gates+1;
            else h->pos.x=100;
        }
    }
    load(init,oso_fade_init);
    load(entry,oso_fade_entry);
    load(plane,oso_fade_plane);
    recovery_setup();
}

static HIE_tdstSuperObject *body(AI_tdstNodeInterpret *n)
{
    assert(n->eType==23 && n->uParam.p_stEngObjValue);
    return n->uParam.p_stEngObjValue->h_StandardGame->h_SuperObject;
}

/* Deliberately separate command dispatch from the policy. Local Y here is
 * -world Z, so the global-Y sign and the native test can disagree. */
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *gate,AI_tdstNodeInterpret *n,
                                             AI_tdstGetSetParam *value)
{
    HIE_tdstSuperObject *h=NULL;
    int entering=gate->ai.p_stCurrentComport==c+1,at,i,ok;
    unsigned hp;
    float y,a;
    const char *literal;
    char copy[32];
    assert(oso_morb_fade_running && n!=entry && n!=plane);
    for (i=0;i<(entering ? 15 : 55);i++) assert(!n[i].uwNodeToSkip);
#define STEP(k) do { recovery_fault(entering,k,h); if (!oso_morb_fade_step(gate,n+(k))) return; } while (0)
    STEP(0);
    if (entering) {
        h=body(n+3);
        float distance=sqrtf(oso_morb_square(gate,h));
        oso_morb_fade_sample(gate,gate,fault==WRONG_RANGE ? heroes : h,n+4,0,distance);
        if (!(distance<n[4].uParam.xValue)) return;
        STEP(6);
        STEP(8);
        assert(body(n+9)==h);
        h->draw.lDrawMask=h->lDrawModeMask&=~8L;
        STEP(12);
        if (fault!=NO_EDGE) {
            gate->ai.p_stPrevComport=c+1;
            gate->ai.p_stCurrentComport=n[13].uParam.pComport;
            value->changed=1;
        }
        return;
    }
    h=body(n+6);
    assert(n[8].eType==0 && n[8].uParam.lValue==11 && body(n+13)==h && body(n+17)==h &&
           body(n+27)==h && body(n+36)==h && body(n+38)==h);
    y=gate->pos.z-h->pos.z;
    if (fault!=OLD_ALPHA) {
        oso_morb_fade_sample(gate,fault==WRONG_ORIGIN ? gate : h,gate,n+9,1,y);
        a=fminf(255,fmaxf(0,-36*y));
        memcpy(gate->vars,&a,4);
    } else memcpy(&a,gate->vars,4);
    STEP(12);
    h->draw.lDrawMask=h->lDrawModeMask&=~8L;
    STEP(16);
    h->fTransparenceLevel=a;
    STEP(20);
    if (!(a<n[23].uParam.xValue)) return;
    if (fault==LOST_BEFORE_DSG) ++leases[h-heroes];
    STEP(25);
    h->vars[515]=0;
    STEP(30);
    if (!if8 || !(a<=0)) return;
    if (fault==LOST_BEFORE_HP) ++connections[h-heroes];
    STEP(35);
    recovery_fault(0,36,h);
    hp=h->st.ucHitPoints;
    if (fault!=NO_SETTER && oso_morb_fade_hp(gate,n+39,
        fault==WRONG_RECIPIENT ? &heroes->obj : &h->obj,hp)) {
        ++hp_calls;
        recovery_fault(0,37,h);
        h->st.ucSaveHitPoints=hp;
        oso_morb_fade_saved(gate,n+39,&h->obj,hp);
    }
    if (fault==LOST_AFTER_HP) ++identities[h-heroes];
    STEP(39);
    at=gate->st.ulCustomBits&(1ul<<29) ? 43 : 49;
    STEP(at);
    g_stEngineStructure.ucPreviousLevel=n[at+1].uParam.lValue;
    g_stEngineStructure.ucExitIdToQuitPrevLevel=n[at+2].uParam.lValue;
    at+=3;
    STEP(at);
    if (fault==WRONG_HP) h->st.ucHitPoints--;
    if (fault==LOST_AT_REQUEST) leases[h-heroes]+=UINT64_C(1)<<32;
    if (fault==WRONG_BRANCH) gate->st.ulCustomBits^=1ul<<29;
    if (fault==WRONG_BYTES) g_stEngineStructure.ucPreviousLevel=0;
    literal=n[at+1].uParam.szString;
    strcpy(copy,literal);
    ++attempts;
    ok=oso_morb_fade_allow(fault==WRONG_ACTOR ? heroes : gate,n+at+(fault==WRONG_SITE ? 1 : 2),
                           fault!=WRONG_AUTO,fault==WRONG_LITERAL ? copy : literal);
    if (ok && fault!=POLICY_VETO) {
        assert(!strcmp(literal,at==46 ? "glob_10" : "morb_10$01$00"));
        ++requests;
        host=0; /* native cross-map request leaves playing mode */
        if (at==46) assert(oso_morb_fade_step(gate,n+48));
    }
#undef STEP
}

static int run(unsigned index)
{
    HIE_tdstSuperObject *g=gates+index;
    AI_tdstGetSetParam value={0};
    AI_tdstNodeInterpret *tree=g->ai.p_stCurrentComport->p_stRules->p_stNodeInterpret;
    int result;
    g_p_stIntelligence=&g->ai;
    result=oso_morb_fade_rule(g,&g->ai,tree,&value,1);
    assert(!oso_morb_fade_running && entry[3].eType==0 && plane[6].eType==0 &&
           plane[27].uParam.p_stEngObjValue==&heroes[0].obj && plane[30].uwNodeToSkip==77);
    return result;
}

static void ready(void)
{
    setup(10);
    heroes[0].pos.x=0; /* vacant template */
    heroes[1].pos.x=11;
    heroes[3].pos=(Vector){0,1,3};
    assert(run(0)==1 && observed==4 && gates[0].ai.p_stCurrentComport==c+2);
    assert(run(0)==1 && heroes[3].fTransparenceLevel==108 && !requests);
    assert(heroes[0].fTransparenceLevel==231 && heroes[0].vars[515] && heroes[0].st.ucSaveHitPoints==1);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    heroes[3].pos.z=-1;
}

static int base_cases(void)
{
    int i;
    OsoFade gate={0};
    setup(6);
    gate.actor=gates;
    gate.main=heroes;
    heroes[1].pos.x=0;
    heroes[1].st.ulCustomBits=GAM_C_CustBitNoAI;
    assert(oso_fade_choose_except(&gate,GAM_C_CustBitNoAI) && gate.seat==3);
    assert(oso_fade_choose(&gate) && gate.seat==2);
    for (i=0;i<2;i++) {
        setup(1);
        heroes[0].pos.x=gates[i].pos.x;
        assert(run(i)==1 && observed==1 && run(i)==1 && requests==1 && hp_calls==1);
        assert(heroes[0].st.ucSaveHitPoints==10 && g_stEngineStructure.ucPreviousLevel==118 &&
               g_stEngineStructure.ucExitIdToQuitPrevLevel==1 && run(i)<0 && requests==1);
        setup(5);
        dead=1;
        heroes[0].pos.x=heroes[2].pos.x=gates[i].pos.x;
        assert(run(i)==1 && observed==3);
        gates[i].st.ulCustomBits|=1ul<<29; /* read at dispatch, not entry */
        assert(run(i)==1 && observed==3 && requests==1 && g_stEngineStructure.ucPreviousLevel==210);
        assert(heroes[2].st.ucSaveHitPoints==8 && heroes[0].st.ucSaveHitPoints==1);
    }
    setup(15);
    heroes[1].pos.x=heroes[2].pos.x=heroes[3].pos.x=1;
    assert(run(0)==1 && observed==2);
    heroes[0].pos.x=0;
    heroes[1].pos=(Vector){30,1,8}; /* no radial retreat branch in I3 */
    assert(run(0)==1 && heroes[1].fTransparenceLevel==255 && heroes[1].vars[515]);
    heroes[1].pos.z=250.0f/36;
    assert(run(0)==1 && heroes[1].fTransparenceLevel==250 && heroes[1].vars[515]);
    heroes[1].pos.z=6;
    assert(run(0)==1 && heroes[1].fTransparenceLevel==216 && !heroes[1].vars[515]);
    heroes[1].pos.z=0;
    if8=0;
    for (i=0;i<16;i++) {
        ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        assert(run(0)==1 && heroes[1].fTransparenceLevel==0 && !hp_calls && !attempts);
    }
    if8=1;
    assert(run(0)==1 && requests==1 && observed==2);
    setup(2); heroes[1].pos=(Vector){0,12,16};
    assert(run(0)==1 && gates[0].ai.p_stCurrentComport==c+1 && !observed);
    heroes[1].pos.z=15;
    assert(run(0)==1 && observed==2);
    setup(0); assert(run(0)<0 && !requests);
    setup(2); heroes[1].pos.x=1; fresh=2; assert(run(0)<0);
    fresh=0; terminal=2; assert(run(0)<0);
    terminal=0; connections[1]=0; assert(run(0)<0 && heroes[1].lDrawModeMask==0x18);
    setup(2); heroes[1].pos.x=1; heroes[1].mem.p_cDsgMemBuffer=heroes[0].vars; assert(run(0)<0);
    setup(2); heroes[1].pos.x=1; fault=NO_EDGE; assert(run(0)<0 && restores==1);
    setup(2); heroes[1].pos.x=1; fault=WRONG_RANGE; assert(run(0)<0 && !restores && !observed);
    setup(2); gates[0].ai.p_stCurrentComport=c+2; gates[0].ai.p_stPrevComport=c+1;
    assert(run(0)<0 && !requests); /* unowned I3 */
    ready(); ++identities[3]; assert(run(0)<0 && !restores); --identities[3]; assert(run(0)<0);
    ready(); leases[3]+=UINT64_C(1)<<32; assert(run(0)<0 && !restores);
    ready(); ++connections[3]; assert(run(0)<0 && !restores);
    ready(); bound[3]=heroes+2; assert(run(0)<0 && !restores);
    ready(); active=2; oso_morb_fade_tick(); active=10; assert(run(0)<0 && !restores);
    ready(); dead=8; oso_morb_fade_tick(); dead=0; assert(run(0)<0 && !restores);
    ready(); paused=1; oso_morb_fade_tick(); assert(run(0)<0 && !hp_calls && !restores);
    paused=0; assert(run(0)==1 && requests==1 && observed==4);
    ready(); paused=1; ++connections[3]; oso_morb_fade_tick(); paused=0;
    --connections[3]; assert(run(0)<0 && !requests && !restores);
    ready(); heroes[3].st.ucHitPoints=0; assert(run(0)<0 && !restores);
    ready(); reconnect=1; oso_morb_fade_tick(); reconnect=0; assert(run(0)<0 && !restores);
    ready(); fault=POLICY_VETO; assert(run(0)==1 && !requests && restores==1 && run(0)<0);
    ready(); gates[0].st.ulCustomBits|=GAM_C_CustBitNoAI; oso_morb_fade_tick();
    assert(restores==1 && heroes[3].lDrawModeMask==0x18 && run(0)<0 && !requests);
    gates[0].st.ulCustomBits=0x80000;
    assert(run(0)<0); /* no fabricated I3->I2 transition */
    gates[0].ai.p_stCurrentComport=c+1; gates[0].ai.p_stPrevComport=c;
    assert(run(0)==1 && run(0)==1 && requests==1); /* fresh native entry */
    ready(); oso_morb_fade_reset(); assert(run(0)<0 && !requests);
    ready(); ++g_stEngineStructure.lSubMapNumber; assert(run(0)<0);
    ready(); plane[7].uParam.lValue=4; assert(run(0)<0);
    ready(); plane[30].uParam.lValue=0; assert(run(0)<0);
    ready(); plane[36].uParam.p_stEngObjValue=&heroes[2].obj; assert(run(0)<0);
    ready(); plane[53].uParam.szString="morb_10"; assert(run(0)<0);
    ready(); gates[0].st.otObjectFamilyType=27; assert(run(0)<0);
    ready(); expected="Morb_10"; assert(run(0)<0);
    ready(); g_ucIsInMacro=1; assert(run(0)<0);
    ready(); assert(!oso_morb_fade_allow(gates,plane+54,1,"morb_10$01$00") && run(0)<0);
    for (i=OLD_ALPHA;i<=WRONG_ACTOR;i++) {
        ready();
        fault=(enum Fault)i;
        heroes[3].st.ucSaveHitPoints=heroes[3].st.ucHitPoints;
        assert(run(0)<0 && !requests && run(0)<0);
        if (i<=LOST_BEFORE_HP) assert(!hp_calls);
        if (i<=LOST_AFTER_HP) assert(!g_stEngineStructure.ucPreviousLevel && !attempts);
    }
    setup(10);
    heroes[1].pos=(Vector){1,0,5};
    heroes[3].pos=(Vector){99,0,6};
    assert(run(0)==1 && run(1)==1 && run(1)==1 && run(0)==1);
    assert(heroes[1].fTransparenceLevel==180 && heroes[3].fTransparenceLevel==216);
    dead=2; oso_morb_fade_tick(); heroes[3].pos.z=-2;
    assert(run(0)<0 && run(1)==1 && requests==1 && observed==4);
    setup(1); client=1; assert(run(0)==0 && oso_morb_fade_allow(gates,NULL,0,NULL));
    client=0; campaign="0"; assert(run(0)==0);
    campaign="1"; g_stEngineStructure.szLevelName="GLob_30"; assert(run(0)==0);
    g_stEngineStructure.szLevelName="Morb_00"; gates[0].st.otObjectPersonalType=82;
    assert(run(0)==0 && oso_morb_fade_allow(gates,NULL,1,NULL));
    return 0;
}

#include "fade_recovery_cases.inc"
