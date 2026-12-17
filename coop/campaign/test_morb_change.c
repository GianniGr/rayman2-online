/* Isolated interpreter-record fixture. No engine, save system or arrival stub. */
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536, C_AlwaysObjectType=65536, OSO_ENCOUNTER_DEFEATED=5,
       eDsgVarType_Integer=5, eDsgVarType_Vector=11, eDsgVarType_Float=7,
       E_ti_KeyWord=0, E_ti_Condition=1, E_ti_Operator=2, E_ti_Function=3,
       E_ti_Procedure=4, E_ti_EndTree=8, E_ti_DsgVarRef=11, E_ti_Constant=12,
       E_ti_String=20, E_ti_ComportRef=28, eKeyWord_If=0, eKeyWord_Then=8,
       eKeyWord_MainActor=12, eOperator_Affect=11, eFunc_DistanceToPerso=3,
       eCond_Equal=4, eCond_Lesser=6, eProc_ChangeMyComport=69, eProc_ChangeMap=86 };
typedef struct { int actor,family,model,reflex,from,to; } OsoRule;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    int eType,ucDepth;
    union { long lValue; void *pComport; const char *szString; } uParam;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport,*p_stPrevComport;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct { float x,y,z; } MTH3D_tdstVector;
#define MTH_C_InfinitPlus FLT_MAX
#define MTH_fn_fSquareRootOpt sqrtf
#define POS_fn_vGetTranslationVectorReadOnly(m) (m)
#define MTH3D_M_xSqrVector(v) ((v)->x*(v)->x+(v)->y*(v)->y+(v)->z*(v)->z)
static void MTH3D_M_vSubVector(MTH3D_tdstVector *v,MTH3D_tdstVector *a,MTH3D_tdstVector *b)
{ *v=(MTH3D_tdstVector){a->x-b->x,a->y-b->y,a->z-b->z}; }
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,ulCustomBits;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    MTH3D_tdstVector *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static HIE_tdstSuperObject root,controller,other,heroes[4],*bound[4],*gp_stDynamicWorld;
static MTH3D_tdstVector pos[4],origin;
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    void *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    long lSubMapNumber;
    int xDemoMode;
} g_stEngineStructure;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule,oso_stage,oso_collect,live,fresh;
static unsigned long owners[4];
static uint64_t leases[4];
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,guest,paused,scene,wiped,hold;
static int observed;
static const char *expected,*campaign,*name;
static AI_tdstIntelligence ai,*g_p_stIntelligence;
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_EXPECT_MAP")) return expected;
    if (!strcmp(key,"OSO_CAMPAIGN")) return campaign;
    assert(!strcmp(key,"OSO_DIR"));
    return "fixture";
}
#define getenv env
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_seat(void) { return guest; }
static int oso_director_host(void) { return !guest && expected && !strcmp(expected,g_stEngineStructure.szLevelName); }
static int oso_life_wiped(void) { return wiped; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return hold; }
static int oso_scene_active(void) { return scene; }
static int oso_control_sequence(void) { return 0; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static unsigned oso_fresh_clones(void) { return fresh; }
static void *oso_player_actor(unsigned s) { assert(s && s<=4); return bound[s-1]; }
static unsigned long oso_owner_id(unsigned i) { assert(i<4); return owners[i]; }
static uint64_t oso_actor_generation(unsigned s) { assert(s && s<=4); return leases[s-1]; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ assert(id==controller.st.otObjectPersonalType); return name; }
static void oso_ai_observe(void *actor,unsigned rule,const char *node,int value)
{ assert(actor==&controller && rule==g_ucNRule && node); observed=value; }
#include "oso_morb_change.h"

static AI_tdstNodeInterpret approach[12],dispatch[8];
static Tree first={approach},rules[7];
static AI_tdstComport c[2]={{&first,1},{rules,7}};
static AI_tdstScriptAI script={c,2},*table=&script;
static AI_tdstDsgVarInfo fields[]={{0,5,0},{4,5,0},{8,11,0},{20,7,0}};
static AI_tdstDsgVar model={fields,24,4},*descriptor=&model;
static char initial[24],buffer[24];
static AI_tdstDsgMem memory={&descriptor,initial,buffer};
static AI_tdstMind mind={&ai,&memory};
static Brain brain={&mind};
static OsoRule edge;
static unsigned rule;
static const char *literal;

static void setup(unsigned id,unsigned mask)
{
    static const char *names[]={"DS1_Change_Map_I1","DS1_Change_Map_I2","DS1_Change_Map_I3"};
    static const char *dest[]={"morb_10$02$00","morb_10$03$01","morb_10$03$00"};
    static const unsigned branches[]={4,7,6};
    static const int32_t params[][2]={{20,5},{31,5},{30,5}};
    static const AI_tdstNodeInterpret a[]={
        {2,1,{11}},{11,2,{3}},{3,2,{3}},{0,3,{12}},{0,1,{0}},{1,2,{6}},
        {11,3,{3}},{11,3,{1}},{0,1,{8}},{4,2,{69}},{28,3,{0}},{8,0,{0}}};
    static const AI_tdstNodeInterpret b[]={
        {0,1,{0}},{1,2,{4}},{11,3,{0}},{12,3,{0}},{0,1,{8}},{4,2,{86}},{20,3,{0}},{8,0,{0}}};
    unsigned i,index=id-128;
    assert(index<3);
    oso_morb_reset();
    expected=g_stEngineStructure.szLevelName="Morb_10";
    campaign="1";
    name=names[index];
    literal=dest[index];
    rule=branches[index];
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.lSubMapNumber=0x10000;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=123;
    gp_stDynamicWorld=&root;
    root.hFirstElementDyn=&controller;
    controller.hFatherDyn=&root;
    controller.hNextBrotherDyn=NULL;
    controller.hGlobalMatrix=&origin;
    controller.obj.h_Brain=&brain;
    controller.st=(Std){id-1,35,51,3,3,6,0,&controller};
    edge=(OsoRule){(int)id,35,51,0,1,2};
    memcpy(approach,a,sizeof a);
    memcpy(dispatch,b,sizeof b);
    approach[10].uParam.pComport=c+1;
    dispatch[3].uParam.lValue=params[index][0];
    dispatch[6].uParam.szString=literal;
    memset(rules,0,sizeof rules);
    rules[rule-1].p_stNodeInterpret=dispatch;
    memcpy(initial,params[index],8);
    memcpy(buffer,initial,sizeof buffer);
    ai=(AI_tdstIntelligence){&table,c,c};
    g_p_stIntelligence=&ai;
    g_ucNRule=1;
    guest=paused=scene=wiped=hold=GAM_g_bEngineFrozen=GAM_g_bInGameMenu=0;
    g_ucIsInMacro=ucIsInSchedule=oso_stage=oso_collect=fresh=0;
    observed=-1;
    live=mask;
    for (i=0;i<4;i++) {
        pos[i]=(MTH3D_tdstVector){20,0,0};
        heroes[i].hGlobalMatrix=pos+i;
        heroes[i].st=(Std){i ? 65535L+i : 0L,0,0,7-i,10,4|(i ? 16 : 0),0,heroes+i};
        bound[i]=mask&(1u<<i) ? heroes+i : NULL;
        owners[i]=101+i;
        leases[i]=UINT64_C(0x100000001)+i;
    }
}

static float sample(void)
{
    float d;
    assert(oso_morb_distance(&controller,&controller,heroes,approach+4,&d));
    memcpy(buffer+20,&d,4); /* I1's native assignment */
    return d;
}

static void change(void)
{
    ai.p_stCurrentComport=c+1;
    oso_morb_edge(&controller,&edge);
    g_ucNRule=rule;
}

static int request(void) { return oso_morb_request(&controller,dispatch+7,1,literal); }

static void ready(void)
{
    setup(129,10);
    pos[1].x=3;
    pos[3].y=1; pos[3].x=0;
    assert(sample()==1 && observed==4);
    change();
}

int main(void)
{
    unsigned id;
    float d=99;
    char copy[]="morb_10$03$01";
    for (id=128;id<=130;id++) {
        setup(id,1); pos[0].x=2;
        assert(sample()==2 && observed==1);
        change();
        assert(request() && observed==1 && !request());
        assert(!oso_collect && g_stEngineStructure.lSubMapNumber==0x10000 && pos[0].x==2);
        setup(id,3); pos[1].x=4;
        assert(sample()==4 && observed==2);
        change();
        assert(request() && observed==2 && pos[0].x==20 && heroes[0].st.ucHitPoints==7);
        setup(id,5); live=4; pos[0].x=0; pos[2].x=2;
        assert(sample()==2 && observed==3);
        change();
        assert(request() && observed==3);
    }
    setup(128,15); pos[0].x=4; pos[1].x=pos[2].x=pos[3].x=2;
    assert(sample()==2 && observed==2);
    change(); pos[0].x=1;
    assert(request() && observed==2); /* no nearest-player reselection */
    setup(129,10); pos[0].x=0; pos[1].x=6;
    assert(sample()==6 && !observed);
    pos[1]=(MTH3D_tdstVector){0,3,4};
    assert(sample()==5 && !observed);
    change(); assert(!request());
    setup(130,0); pos[0].x=0; assert(sample()==FLT_MAX);
    setup(130,2); pos[1].x=NAN; assert(sample()==FLT_MAX);
    pos[1].x=1; fresh=2; assert(sample()==FLT_MAX);
    fresh=0; owners[1]=0; assert(sample()==FLT_MAX);
    owners[1]=102; leases[1]=0; assert(sample()==FLT_MAX);
    setup(129,10); pos[3].x=1; assert(sample()==1);
    ++owners[3]; change(); assert(!request());
    ready(); ++owners[3]; assert(!request()); --owners[3]; assert(!request());
    ready(); owners[1]=owners[3]; assert(!request());
    ready(); leases[3]+=UINT64_C(1)<<32; assert(!request());
    ready(); leases[1]=leases[3]; assert(!request());
    ready(); bound[3]=NULL; assert(!request());
    ready(); live=2; assert(!request());
    ready(); other=heroes[3]; other.st.h_SuperObject=&other; bound[3]=&other; assert(!request());
    ready(); pos[3].y=5; assert(!request());
    ready(); ++g_stEngineStructure.stEngineTimer.ulTrameNumber; assert(!request());
    ready(); ++g_stEngineStructure.lSubMapNumber; assert(!request());
    ready(); oso_collect=2; assert(!request() && oso_collect==2);
    ready(); hold=1; assert(!request());
    ready(); wiped=1; assert(!request());
    ready(); oso_morb_reset(); assert(!request());
    ready(); ++g_ucNRule; assert(!request());
    ready(); assert(!oso_morb_request(&controller,dispatch+7,0,literal) && !request());
    ready(); assert(!oso_morb_request(&controller,dispatch+6,1,literal));
    ready(); assert(!oso_morb_request(&controller,dispatch+7,1,copy));
    ready(); dispatch[6].uParam.szString=literal="morb_10$03$00"; assert(!request());
    ready(); buffer[0]=30; assert(!request());
    ready(); memset(buffer+20,0,4); assert(!request());
    ready(); controller.st.otObjectModelType++; assert(!request());
    ready(); controller.st.otObjectPersonalType++; assert(!request());
    ready(); g_p_stIntelligence=NULL; assert(!request());
    setup(129,2); pos[1].x=2; assert(sample()==2);
    ai.p_stCurrentComport=c+1; g_ucNRule=rule; assert(!request()); /* no edge */
    setup(129,2); pos[1].x=2; assert(sample()==2);
    edge.reflex=1; change(); assert(!request());
    setup(129,2); pos[1].x=2;
    controller.st.ulCustomBits=GAM_C_CustBitNoAI; assert(sample()==FLT_MAX);
    controller.st.ulCustomBits=0; approach[5].uParam.lValue=4; assert(sample()==FLT_MAX);
    setup(128,1); other=controller; controller.hNextBrotherDyn=&other; assert(sample()==FLT_MAX);
    setup(128,1); expected="Morb_00"; assert(sample()==FLT_MAX);
    setup(128,1);
    assert(!oso_morb_distance(&controller,&controller,heroes,approach+5,&d) && d==99);
    assert(!oso_morb_distance(&controller,heroes,&controller,approach+4,&d));
    g_p_stIntelligence=NULL;
    assert(!oso_morb_distance(&controller,&controller,heroes,approach+4,&d) && d==99);
    g_p_stIntelligence=&ai;
    g_ucIsInMacro=1;
    assert(!oso_morb_distance(&controller,&controller,heroes,approach+4,&d) && d==99);
    g_ucIsInMacro=0;
    guest=1;
    assert(!oso_morb_distance(&controller,&controller,heroes,approach+4,&d) && request());
    guest=0; campaign="0";
    assert(!oso_morb_distance(&controller,&controller,heroes,approach+4,&d) && request());
    campaign="1"; controller.st.otObjectPersonalType=110;
    assert(!oso_morb_distance(&controller,&controller,heroes,approach+4,&d) && request());
    return 0;
}
