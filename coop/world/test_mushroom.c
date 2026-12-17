/* Standalone host/AI fixture. No game files, sockets or level loader. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
#ifndef _WIN32
#define __cdecl
#define _stricmp strcmp
#endif
enum {
    E_ti_KeyWord=0,E_ti_Condition=1,E_ti_Operator=2,E_ti_Procedure=4,E_ti_EndTree=8,
    E_ti_Field=9,E_ti_DsgVarRef=11,E_ti_Constant=12,E_ti_Real=13,E_ti_Vector=16,
    E_ti_PersoRef=23,E_ti_ActionRef=24,E_ti_ComportRef=28,
    eKeyWord_If=0,eKeyWord_Then=8,eKeyWord_Me=11,eOperator_Ultra=24,
    eOperator_Affect=11,eOperator_Dot=12,eOperator_VectorPlusVector=16,eField_Position=0,
    eCond_HierIsSonOfActor=104,eProc_FixePositionPerso=200,eProc_ChangeComport=67,
    eProc_ChangeComportReflex=68,eProc_ChangeActionForce=73,
    GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,GAM_C_TooFar=128,
    GAM_C_CustBitOutOfVisibility=0x800,GAM_C_CustBitUnseenFrozen=0x1000,
    GAM_C_CustBitNoAI=0x10000,GAM_C_CustBitProtection=0x10000000,
    OSO_FREE_PLAY=0,E_EM_ModePlaying=1,eDsgVarType_Float=7
};
typedef struct Actor HIE_tdstSuperObject;
typedef struct Object tdstEngineObject;
typedef struct Behavior AI_tdstComport;
typedef struct {
    union {
        long lValue;
        float xValue;
        tdstEngineObject *p_stEngObjValue;
        AI_tdstComport *pComport;
        void *tdxstHandleToState;
    } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
struct Behavior { Rule *rules; unsigned count; Rule *p_stSchedule; };
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport;
    unsigned *p_stActionTable;
    Rule *p_stCurrentSchedule;
} AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ucNbDsgVar,ulSize; AI_tdstDsgVarInfo *p_stDsgVarInfo; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    void *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
struct Object { Brain *h_Brain; unsigned effects; };
typedef struct { HIE_tdstSuperObject *support; int simple; } DNM_tdstDynamics;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,platform;
    HIE_tdstSuperObject *self;
    unsigned long ulCustomBits,ulLastTrame;
} Standard,*MS_tdxHandleToStandardGame;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn;
    Standard st;
    DNM_tdstDynamics dyn;
    tdstEngineObject *obj;
};
typedef int AI_tdstGetSetParam;
static struct {
    const char *szLevelName;
    unsigned eEngineMode;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure;
static HIE_tdstSuperObject *gp_stDynamicWorld;
static unsigned long GAM_g_ulEngineTrameNumber,owners[4];
static uint64_t leases[4];
static unsigned active,fresh,dead,oso_new_deaths,client,animation,condition;
static unsigned GAM_g_bEngineFrozen,GAM_g_bInGameMenu,paused,scene,scripted,encounter,wipe,reconnect,actions;
static FILE *oso_life_log;
static int host;
#define getenv(key) (host && (host==1 || !strcmp(key,"OSO_DIR")) ? "private" : NULL)
#define oso_seat() client
#define oso_party_paused() paused
#define oso_scene_active() scene
#define oso_scripted_entry() scripted
#define oso_encounter_kind() encounter
#define oso_team_wipe() wipe
#define oso_reconnecting() reconnect
#define oso_fresh_clones() fresh
#define oso_active_roster() active
#define oso_dead_mask() dead
#define oso_owner_id(i) owners[i]
#define oso_actor_generation(s) leases[(s)-1]
static HIE_tdstSuperObject *oso_player_actor(unsigned seat);
#define oso_std(a) (&(a)->st)
#define oso_life_dyn(a) (&(a)->dyn)
#define fn_h_StandardGameGetSuperObject(s) ((s)->self)
#define fn_ucStandardGameGetPlatFormType(s) ((s)->platform)
#define DNM_M_bDynamicsIsComplexSize(d) (!(d)->simple)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->support)
#define HIE_fn_hGetSuperObjectObject(a) ((a)->obj)
#define AI_M_GetNbRules(a) ((a)->p_stCurrentComport->count)
#define AI_M_GetRules(a) ((a)->p_stCurrentComport->rules)
#define AI_M_GetComportSchedule(c) ((c)->p_stSchedule)
#define AI_M_IsActionTableUsed(a) (*(a)->p_stActionTable!=0)
#define AI_M_GetRuleN(a,i) (AI_M_GetRules(a)+(i))
#define AI_M_GetNodeInterpret(r) ((r)->p_stNodeInterpret)
static void oso_type_label(char *name,long id,int model)
{
    int rodeo=!strcmp(g_stEngineStructure.szLevelName,"Rodeo_40");
    assert(id==(model ? (rodeo ? 37 : 16) : (rodeo ? 29 : 12)));
    snprintf(name,16,"%s",model ? "PHL_Actor_Model" : "champ_devi");
}
static HIE_tdstSuperObject *oso_live_support(unsigned seat)
{
    HIE_tdstSuperObject *a=oso_player_actor(seat);
    return a && !a->dyn.simple && a->hFatherDyn==a->dyn.support ? a->dyn.support : NULL;
}

#include "oso_mushroom.h"

static HIE_tdstSuperObject world,pad,hero[4];
static tdstEngineObject objects[5];
static Brain brains[5];
static AI_tdstMind minds[5];
static AI_tdstNodeInterpret root[41];
static Rule rule={root};
static AI_tdstComport intel[10],reflex[14],pad_ai[2]={{&rule,1,NULL},{0}};
static AI_tdstScriptAI tables[]={{intel,10},{reflex,14},{pad_ai,2}};
static AI_tdstScriptAI *scripts[]={tables,tables+1,tables+2};
static AI_tdstIntelligence ai[5],response[4];
static AI_tdstDsgVar vars={16,128,NULL},*schema=&vars;
static AI_tdstDsgVarInfo force_field={0,eDsgVarType_Float,0};
static AI_tdstDsgVar pad_vars={1,4,&force_field},*pad_schema=&pad_vars;
static float strength,read_strength;
static AI_tdstDsgMem pad_storage={&pad_schema,(char *)&strength};
static char buffers[4][128];
static AI_tdstDsgMem storage[4];
static HIE_tdstSuperObject *oso_player_actor(unsigned seat)
{
    return active&(1u<<(seat-1)) ? &hero[seat-1] : NULL;
}

enum Fault { OK,DETACH,DISCONNECT,REPLACE,RELEASE,REUSE,ALIAS,DEATH,NEW_FRAME,NEW_WORLD,NEW_MAP,REORDER,
             FALSE_CONDITION };
static enum Fault fault;
static int result;
static void attach(unsigned i)
{
    hero[i].dyn.support=hero[i].hFatherDyn=&pad;
}

/* Model the native engine's command boundaries. Observe the actual target
 * of each operand, including all three Dot writes and the final self action. */
AI_tdstNodeInterpret *__cdecl oso_mushroom_eval(HIE_tdstSuperObject *actor,
    AI_tdstNodeInterpret *n,AI_tdstGetSetParam *value,void *pin)
{
    assert(actor==&pad && n!=root && n[0].uwNodeToSkip==0);
    assert(oso_mushroom_step(pin,n));
    assert(n[2].uParam.p_stEngObjValue->h_Brain);
    condition=(unsigned)(n[2].uParam.p_stEngObjValue-objects)+1;
    assert(condition>=2 && condition<=4 && oso_live_support(condition)==actor);
    if (fault==FALSE_CONDITION) return n+40;
    if (fault==DETACH) hero[condition-1].dyn.support=NULL;
    if (!oso_mushroom_step(pin,n+6)) return n+6;
    n[7].uParam.p_stEngObjValue->effects|=1;
    hero[condition-1].hFatherDyn=&world;
    hero[condition-1].dyn.support=NULL; /* FixePosition may detach. */
    attach(0); /* never retarget the remaining commands */
    switch (fault) {
    case DISCONNECT: active&=~2u; break; /* lease and owner retained */
    case REPLACE: ++owners[1]; break;
    case RELEASE: leases[1]+=UINT64_C(1)<<32; break;
    case REUSE: hero[1].obj=&objects[3]; break;
    case ALIAS: minds[1].p_stDsgMem=storage; break;
    case DEATH: oso_new_deaths|=2; break;
    case NEW_FRAME: ++GAM_g_ulEngineTrameNumber; break;
    case NEW_WORLD: gp_stDynamicWorld=&hero[3]; break;
    case NEW_MAP: g_stEngineStructure.szLevelName="Rodeo_40"; break;
    case REORDER: assert(!oso_mushroom_step(pin,n+19)); return n+19;
    default: break;
    }
    if (!oso_mushroom_step(pin,n+14)) return n+14;
    n[16].uParam.p_stEngObjValue->effects|=2;
    assert(oso_mushroom_step(pin,n+19));
    assert(n[26].eType==E_ti_DsgVarRef && !n[26].uParam.lValue);
    memcpy(&read_strength,actor->obj->h_Brain->p_stMind->p_stDsgMem->p_cDsgMemBuffer,sizeof read_strength);
    n[21].uParam.p_stEngObjValue->effects|=4;
    assert(oso_mushroom_step(pin,n+27));
    n[29].uParam.p_stEngObjValue->effects|=8;
    assert(oso_mushroom_step(pin,n+32));
    n[33].uParam.p_stEngObjValue->effects|=16;
    assert(oso_mushroom_step(pin,n+35));
    n[36].uParam.p_stEngObjValue->effects|=32;
    assert(oso_mushroom_step(pin,n+38));
    assert(n[39].uParam.tdxstHandleToState==&animation);
    ++animation;
    *value=16;
    return n+40;
}

static void setup(void)
{
    /* PC node tuples (depth, type, value) from Learn_30.sna 0xe2d8b. */
    static const unsigned char nodes[][3]={
        {1,0,0},{2,2,24},{3,23,0},{3,1,104},{4,0,11},{1,0,8},
        {2,4,200},{3,23,0},{3,2,16},{4,9,0},{4,16,0},{5,13,0},{5,13,0},{5,13,0},
        {2,2,11},{3,2,12},{4,23,0},{4,11,15},{3,13,0},
        {2,2,11},{3,2,12},{4,23,0},{4,11,11},{3,16,0},{4,13,0},{4,13,0},{4,11,0},
        {2,2,11},{3,2,12},{4,23,0},{4,11,8},{3,12,7},
        {2,4,67},{3,23,0},{3,28,0},{2,4,68},{3,23,0},{3,28,0},{2,4,73},{3,24,0},{0,8,0}
    };
    unsigned i;
    memset(root,0,sizeof root);
    for (i=0;i<41;++i) {
        root[i].ucDepth=nodes[i][0];
        root[i].eType=nodes[i][1];
        root[i].uParam.lValue=nodes[i][2];
        if (root[i].eType==23) root[i].uParam.p_stEngObjValue=objects;
    }
    root[0].uwNodeToSkip=40;
    root[13].uParam.xValue=2;
    root[34].uParam.pComport=intel+9;
    root[37].uParam.pComport=reflex+13;
    root[39].uParam.tdxstHandleToState=&animation;
    host=1;
    active=15;
    fresh=dead=oso_new_deaths=client=animation=condition=0;
    GAM_g_bEngineFrozen=GAM_g_bInGameMenu=paused=scene=scripted=encounter=wipe=reconnect=actions=0;
    result=0;
    fault=OK;
    gp_stDynamicWorld=&world;
    GAM_g_ulEngineTrameNumber=641;
    g_stEngineStructure.g_hMainActor=hero;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName="Learn_30";
    for (i=0;i<5;++i) {
        objects[i]=(tdstEngineObject){&brains[i],0};
        brains[i].p_stMind=&minds[i];
        minds[i].p_stIntelligence=&ai[i];
        if (i==4) break;
        hero[i]=(HIE_tdstSuperObject){&world,{0,0,0,4,10,0,&hero[i],0,0},{0},objects+i};
        owners[i]=i+1;
        leases[i]=100+i;
        ai[i]=(AI_tdstIntelligence){&scripts[0],intel+2,NULL,NULL};
        response[i]=(AI_tdstIntelligence){&scripts[1],reflex+2,NULL,NULL};
        storage[i]=(AI_tdstDsgMem){&schema,buffers[i]};
        minds[i]=(AI_tdstMind){&vars,&ai[i],&response[i],&storage[i]};
    }
    ai[4]=(AI_tdstIntelligence){&scripts[2],pad_ai,&actions,NULL};
    minds[4].p_stDsgMem=&pad_storage;
    strength=6;
    read_strength=0;
    pad=(HIE_tdstSuperObject){&world,{16,12,16,46,0,1,&pad,0,GAM_g_ulEngineTrameNumber},{0},objects+4};
}

static int run(void)
{
    AI_tdstNodeInterpret saved[41];
    int handled;
    memcpy(saved,root,sizeof root);
    handled=oso_mushroom_rule(&pad,ai+4,root,&result);
    assert(!memcmp(saved,root,sizeof root));
    assert(!objects[0].effects && !objects[4].effects);
    return handled;
}

static void rodeo(long id,float force)
{
    setup();
    g_stEngineStructure.szLevelName="Rodeo_40";
    pad.st.otObjectPersonalType=id-1;
    pad.st.otObjectFamilyType=29;
    pad.st.otObjectModelType=37;
    strength=force;
}

static void test_rodeo(void)
{
    unsigned i;
    for (i=1;i<4;++i) {
        rodeo(61,13);
        attach(i);
        assert(run()==1 && condition==i+1 && objects[i].effects==63 && read_strength==13);
        rodeo(63,5);
        attach(i);
        assert(run()==1 && condition==i+1 && objects[i].effects==63 && read_strength==5);
    }
    rodeo(61,13);
    attach(0); attach(1);
    assert(!run() && !condition);
    rodeo(61,13);
    attach(1);
    fault=DISCONNECT;
    assert(run()==1 && !animation && objects[1].effects==1);
    rodeo(62,13); attach(1); assert(!run());
    rodeo(61,5); attach(1); assert(!run());
    rodeo(63,13); attach(1); assert(!run());
    rodeo(63,5); attach(1);
    g_stEngineStructure.szLevelName="Learn_30"; assert(!run());
    g_stEngineStructure.szLevelName="Rodeo_40";
    pad.st.otObjectFamilyType=12; assert(!run());
    pad.st.otObjectFamilyType=29; pad.st.otObjectModelType=16; assert(!run());
    pad.st.otObjectModelType=37; pad.st.platform=0; assert(!run());
    pad.st.platform=1; force_field.eDsgVarTypeId=5; assert(!run());
    force_field.eDsgVarTypeId=eDsgVarType_Float;
    root[2].eType=E_ti_KeyWord; root[2].uParam.lValue=12; assert(!run());
}

static void unseen(void)
{
    pad.st.ucMiscFlags=14;
    pad.st.ulCustomBits=0x89200|GAM_C_CustBitOutOfVisibility;
}

static void test_dispatch(void)
{
    unsigned i;
    AI_tdstNodeInterpret saved[41];
    for (i=1;i<4;++i) {
        rodeo(63,5);
        unseen();
        memcpy(saved,root,sizeof root);
        assert(!oso_mushroom_due(NULL) && !oso_mushroom_due(&pad));
        hero[i].hFatherDyn=&pad;
        assert(!oso_mushroom_due(&pad));
        hero[i].hFatherDyn=&world;
        hero[i].dyn.support=&pad;
        assert(!oso_mushroom_due(&pad));
        attach(i);
        assert(oso_mushroom_due(&pad));
        assert(!condition && !animation && !result && !objects[i].effects &&
               !memcmp(saved,root,sizeof root) && pad.st.ucMiscFlags==14 && pad.st.ulCustomBits==0x89a00);
        /* Admission does not bypass a false native condition or consume
         * the next turn. Only the interpreter can dispatch the commands. */
        fault=FALSE_CONDITION;
        assert(run()==1 && condition==i+1 && !animation && !result && !objects[i].effects);
        ++GAM_g_ulEngineTrameNumber;
        assert(!oso_mushroom_due(&pad));
        pad.st.ulLastTrame=GAM_g_ulEngineTrameNumber;
        fault=OK;
        assert(oso_mushroom_due(&pad) && run()==1 && objects[i].effects==63 && read_strength==5);
        assert(!oso_mushroom_due(&pad) && animation==1);
    }
    rodeo(63,5); unseen(); attach(1);
    assert(oso_mushroom_due(&pad));
    active=13; /* reservation retains owner and lease between query and rule */
    assert(!run() && !condition && !oso_mushroom_due(&pad));
    active=15;
    assert(oso_mushroom_due(&pad));
    attach(0);
    assert(!oso_mushroom_due(&pad) && !run() && !condition);

    rodeo(63,5); unseen(); attach(1);
#define BLOCK(field,value,restore) do { \
    (field)=(value); assert(!oso_mushroom_due(&pad)); \
    (field)=(restore); assert(oso_mushroom_due(&pad)); \
} while (0)
    BLOCK(host,0,1);
    BLOCK(host,2,1);
    BLOCK(client,2,0);
    BLOCK(GAM_g_bEngineFrozen,1,0);
    BLOCK(GAM_g_bInGameMenu,1,0);
    BLOCK(paused,1,0);
    BLOCK(scene,1,0);
    BLOCK(scripted,1,0);
    BLOCK(encounter,1,0);
    BLOCK(wipe,1,0);
    BLOCK(reconnect,1,0);
    BLOCK(g_stEngineStructure.eEngineMode,0,E_EM_ModePlaying);
    BLOCK(g_stEngineStructure.szLevelName,"Learn_30","Rodeo_40");
    BLOCK(pad.st.otObjectPersonalType,61,62);
    BLOCK(pad.st.otObjectModelType,16,37);
    BLOCK(pad.st.self,hero,&pad);
    BLOCK(pad.st.platform,0,1);
    BLOCK(pad.st.ucMiscFlags,142,14);
    BLOCK(pad.st.ucMiscFlags,0,14);
    BLOCK(pad.st.ucMiscFlags,14|GAM_C_Always,14);
    BLOCK(pad.st.ucMiscFlags,14|GAM_C_DesactivateAtAll,14);
    BLOCK(pad.st.ulCustomBits,0x89200,0x89a00);
    BLOCK(pad.st.ulCustomBits,GAM_C_CustBitOutOfVisibility,0x89a00);
    BLOCK(pad.st.ulCustomBits,0x89a00|GAM_C_CustBitNoAI,0x89a00);
    BLOCK(pad.st.ulCustomBits,0x89a00|GAM_C_CustBitProtection,0x89a00);
    BLOCK(pad.hFatherDyn,hero,&world);
    BLOCK(strength,13,5);
    BLOCK(root[38].eType,E_ti_EndTree,E_ti_Procedure);
    BLOCK(minds[4].p_stReflex,response,NULL);
    BLOCK(ai[4].p_stCurrentComport,pad_ai+1,pad_ai);
    BLOCK(ai[4].p_stCurrentSchedule,&rule,NULL);
    BLOCK(pad_ai[0].p_stSchedule,&rule,NULL);
    BLOCK(ai[4].p_stActionTable,NULL,&actions);
    BLOCK(actions,1,0);
    BLOCK(owners[1],0,2);
    BLOCK(leases[1],0,101);
    BLOCK(dead,2,0);
    BLOCK(oso_new_deaths,2,0);
    BLOCK(fresh,2,0);
    BLOCK(hero[1].st.ucHitPoints,0,10);
    BLOCK(hero[1].dyn.simple,1,0);
    BLOCK(storage[1].p_cDsgMemBuffer,buffers[0],buffers[1]);
#undef BLOCK
    assert(!condition && !result && !animation);
    rodeo(61,13); unseen(); attach(1); assert(oso_mushroom_due(&pad));
    setup(); unseen(); attach(1); assert(oso_mushroom_due(&pad));
}

int main(void)
{
    unsigned i,j;
    setup();
    assert(!run()); /* r9 z9x8yxsr: side contact */
    hero[1].hFatherDyn=&pad;
    assert(!run());
    hero[1].hFatherDyn=&world;
    hero[1].dyn.support=&pad;
    assert(!run());
    attach(0);
    assert(!run()); /* r9 z6u9l_wn: P1 native */
    attach(1);
    assert(!run() && !condition);
    for (i=1;i<4;++i) {
        setup();
        attach(i);
        assert(run()==1 && condition==i+1 && result==16 && animation==1 && read_strength==6);
        for (j=0;j<4;++j) assert(objects[j].effects==(i==j ? 63u : 0u));
        assert(!run() && animation==1);
    }
    setup();
    attach(1); attach(3);
    assert(run()==1 && condition==2 && !objects[3].effects);
    setup();
    attach(0); active=14;
    assert(run()==-1); /* vacant template */
    attach(2);
    assert(run()==1 && condition==3);
    for (i=DETACH;i<=REORDER;++i) {
        setup();
        attach(1); attach(2);
        fault=(enum Fault)i;
        assert(run()==1 && condition==2 && !result && !animation);
        assert(objects[1].effects==(i==DETACH ? 0u : 1u));
        assert(!objects[2].effects && !objects[3].effects);
    }
    setup();
    attach(1);
    active=13; assert(!run());
    active=15; fresh=2; assert(!run());
    fresh=0; dead=2; assert(!run());
    dead=0; oso_new_deaths=2; assert(!run());
    oso_new_deaths=0; owners[1]=0; assert(!run());
    owners[1]=2; leases[1]=0; assert(!run());
    leases[1]=101; storage[1].p_cDsgMemBuffer=buffers[0]; assert(!run());
    storage[1].p_cDsgMemBuffer=buffers[1]; minds[1].p_stReflex=response; assert(!run());
    setup();
    attach(1);
    host=0; assert(!run());
    host=2; assert(!run()); /* OSO_DIR without a multiplayer host */
    host=1; client=2; assert(!run());
    client=0; g_stEngineStructure.szLevelName="Learn_10"; assert(!run());
    g_stEngineStructure.szLevelName="Learn_30"; ++pad.st.otObjectPersonalType; assert(!run());
    --pad.st.otObjectPersonalType; ai[4].p_stCurrentComport=pad_ai+1; assert(!run());
    ai[4].p_stCurrentComport=pad_ai;
    assert(!oso_mushroom_rule(&pad,ai+4,root+6,&result));
    for (i=0;i<41;++i) {
        AI_tdstNodeInterpret saved=root[i];
        if (root[i].eType==23) root[i].uParam.p_stEngObjValue=objects+1;
        else root[i].eType=255;
        assert(!run());
        root[i]=saved;
    }
    root[22].uParam.lValue=12; assert(!run());
    root[22].uParam.lValue=11; root[37].uParam.pComport=reflex+12; assert(!run());
    test_rodeo();
    test_dispatch();
    puts("Learn_30 17 and Rodeo_40 61/63 mushroom fixtures passed");
    return 0;
}
