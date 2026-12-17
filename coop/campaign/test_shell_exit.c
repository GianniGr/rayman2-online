/* Isolated native-record fixture. No game, files, saves or transition calls. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       OSO_ENCOUNTER_DEFEATED=5, eDsgVarType_0To255=2, eDsgVarType_Float=7,
       eDsgVarType_Perso=9, E_ti_KeyWord=0, E_ti_Condition=1, E_ti_Operator=2,
       E_ti_Procedure=4, E_ti_EndTree=8, E_ti_DsgVarRef=11, E_ti_Constant=12,
       E_ti_String=20, E_ti_PersoRef=23, eKeyWord_If=0, eKeyWord_Then=8,
       eCond_Equal=4, eOperator_Dot=12, eProc_SetBooleanInArray=351, eProc_ChangeMap=86,
       eOperator_Affect=11, E_ti_Function=3, eFunc_DistanceToPerso=3, eCond_Lesser=6,
       eProc_ChangeMyComport=69, E_ti_ComportRef=28 };
typedef struct { char level[16]; long actor,family,model; int reflex,from,to; } OsoRule;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    int eType,ucDepth;
    union { int eKeyWordId,eCondId,eProcedureId,eOperatorId,eFuncId; } uId;
    union { long lValue; struct EngineObject *p_stEngObjValue; char *szString; void *pComport; } uParam;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct EngineObject { Brain *h_Brain; } tdstEngineObject;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    void *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static HIE_tdstSuperObject root,global,other,heroes[4];
static HIE_tdstSuperObject *gp_stDynamicWorld=&root,*bound[4];
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    void *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static unsigned oso_stage,oso_visit_started=1,g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned roster,combat,deaths,terminal;
static unsigned long owners[4];
static uint64_t leases[4];
static int host,registered,observed,wiped,paused,reconnecting,scene,locked,route,guest,fallback;
static const char *level,*controller_name,*shell_name;
static const char *env(const char *key);
#define getenv env
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_director_host(void);
static int oso_seat(void) { return guest; }
static int oso_allow_map_request(void *actor) { ++fallback; return !!actor; }
static int oso_life_wiped(void) { return wiped; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_scene_active(void) { return scene; }
static int oso_control_sequence(void) { return locked; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_combat_roster(void) { return combat; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static void *oso_player_actor(unsigned s) { assert(s && s<=4); return bound[s-1]; }
static unsigned long oso_owner_id(unsigned i) { assert(i<4); return owners[i]; }
static uint64_t oso_actor_generation(unsigned s) { assert(s && s<=4); return leases[s-1]; }
static int oso_hero_terminal(void *p) { return terminal && p==heroes+terminal-1; }
static int oso_world_required(void) { return observed; }
static HIE_tdstSuperObject *oso_credit_world(void) { return &global; }
static int oso_world_cell_value(unsigned index,unsigned *value);
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==34 ? controller_name : id==13 ? shell_name : NULL; }
typedef struct { int sampled; } OsoInputAge;
static OsoInputAge oso_applied[4];
static unsigned oso_shell_pilot(void);
static void *oso_shell_vehicle(void);
static int oso_shell_route(void *actor,unsigned extra,const OsoInputAge applied[4]);
static AI_tdstIntelligence *g_p_stIntelligence;
#define OSO_ACTORS_IMPLEMENTATION
#include "oso_shell_exit.h"
#undef OSO_ACTORS_IMPLEMENTATION
#include "oso_shell_exit.h"

static HIE_tdstSuperObject controller,shell,*vehicle;
static AI_tdstIntelligence ai;
static const char *expected;
static unsigned seat,word;
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_CAMPAIGN")) return "1";
    assert(!strcmp(key,"OSO_EXPECT_MAP"));
    return expected;
}
static int oso_director_host(void) { return host && expected && !strcmp(expected,level); }
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==31);
    if (!registered) return 0;
    *value=word;
    return 1;
}
static unsigned oso_shell_pilot(void) { return seat; }
static void *oso_shell_vehicle(void) { return vehicle; }
static int oso_shell_route(void *actor,unsigned extra,const OsoInputAge applied[4])
{ assert(actor==vehicle && !extra && applied==oso_applied); return route; }

static AI_tdstNodeInterpret nodes[14],contact[16];
static Tree rules[8],range={contact};
static AI_tdstComport behaviors[3];
static AI_tdstScriptAI script={behaviors,3},*table=&script;
enum { P=sizeof(void *) };
static char initial[P+11],live[P+11],destination[]="mapmonde";
static AI_tdstDsgVarInfo fields[6];
static AI_tdstDsgVar model={fields,sizeof live,6},*descriptor=&model;
static AI_tdstDsgMem memory={&descriptor,initial,live};
static AI_tdstMind mind={&ai,&memory},world_mind;
static Brain brain={&mind},world_brain={&world_mind};
static OsoRule start={"Astro_10",35,12,19,0,1,3},arrive={"Astro_10",35,12,19,0,3,2};

static void setup(unsigned pilot)
{
    /* PC records, with the pointer slot widened on a 64-bit fixture. */
    static const AI_tdstDsgVarInfo spec[6]={{0,9,0},{P,7,0},{P+10,2,0},
                                             {P+9,2,0},{P+8,2,0},{P+4,7,0}};
    static const int rule[14][3]={{0,1,0},{1,2,4},{11,3,2},{12,3,145},{0,1,8},
        {4,2,351},{2,3,12},{23,4,0},{11,4,42},{12,3,1005},{12,3,1},
        {4,2,86},{20,3,0},{8,0,0}};
    static const int approach_rule[16][3]={{2,1,11},{11,2,5},{3,2,3},{11,3,0},
        {0,1,0},{1,2,6},{11,3,5},{11,3,1},{0,1,8},{2,2,24},{23,3,0},{4,3,174},
        {12,4,17},{12,4,1},{4,2,69},{28,3,0}};
    unsigned i;
    float limit=12.0f,distance=11.5f;
    oso_shell_exit_reset();
    expected=level=g_stEngineStructure.szLevelName="Astro_10";
    guest=fallback=0;
    controller_name="MIC_FinDeMap_Normale";
    shell_name="fhf_ObusKiVole";
    gp_stDynamicWorld=&root;
    root.hFirstElementDyn=&controller;
    controller.hNextBrotherDyn=&shell;
    shell.hNextBrotherDyn=NULL;
    controller.hFatherDyn=shell.hFatherDyn=&root;
    controller.hGlobalMatrix=shell.hGlobalMatrix=&root;
    controller.st=(Std){34,12,19,3,3,6,&controller};
    shell.st=(Std){13,11,13,15,30,6,&shell};
    controller.obj.h_Brain=&brain;
    global.obj.h_Brain=&world_brain;
    vehicle=&shell;
    g_stEngineStructure.g_hMainActor=vehicle;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=57;
    host=registered=observed=1;
    wiped=paused=reconnecting=scene=locked=oso_world_preview.active=0;
    GAM_g_bEngineFrozen=GAM_g_bInGameMenu=0;
    oso_stage=g_ucIsInMacro=ucIsInSchedule=deaths=terminal=0;
    seat=pilot;
    route=pilot==1 ? 0 : (int)pilot;
    roster=combat=2u|(1u<<(pilot-1));
    for (i=0;i<4;i++) {
        bound[i]=(roster&(1u<<i)) ? heroes+i : NULL;
        heroes[i].st=(Std){i ? 65535L+i : 0L,0,0,5,12,i ? GAM_C_Always : 0,heroes+i};
        owners[i]=101+i;
        leases[i]=UINT64_C(0x100000001)+i;
    }
    word=0x80000800u;
    memcpy(fields,spec,sizeof fields);
    memcpy(initial,&vehicle,P);
    memcpy(initial+P,&limit,4);
    ((unsigned char *)initial)[P+10]=145;
    memcpy(live,initial,sizeof live);
    memcpy(live+P+4,&distance,4);
    model.ulSize=sizeof live;
    ai=(AI_tdstIntelligence){&table,behaviors+2,behaviors+1};
    g_p_stIntelligence=&ai;
    for (i=0;i<14;i++) {
        nodes[i].eType=rule[i][0];
        nodes[i].ucDepth=rule[i][1];
        nodes[i].uId.eKeyWordId=rule[i][2];
        nodes[i].uParam.lValue=rule[i][2];
    }
    nodes[7].uParam.p_stEngObjValue=&global.obj;
    nodes[12].uParam.szString=destination;
    for (i=0;i<16;i++) {
        contact[i].eType=approach_rule[i][0];
        contact[i].ucDepth=approach_rule[i][1];
        contact[i].uId.eKeyWordId=approach_rule[i][2];
        contact[i].uParam.lValue=approach_rule[i][2];
    }
    contact[15].uParam.pComport=behaviors+1;
    behaviors[2]=(AI_tdstComport){&range,1};
    behaviors[1]=(AI_tdstComport){rules,8};
    rules[1].p_stNodeInterpret=nodes;
    oso_shell_exit_edge(&controller,&start,oso_shell_exit_mounted);
}

static void approach(void)
{
    g_ucNRule=1;
    oso_shell_exit_edge(&controller,&arrive,oso_shell_exit_mounted);
    g_ucNRule=2;
}

static int unlock(void)
{
    int result=oso_shell_exit_before(&controller,nodes+11,&world_mind,42,1004,1);
    assert(result!=0);
    return result==1;
}

static void wrote(void)
{
    assert(unlock());
    word|=0x1000u; /* simulated engine setter, never performed by the guard */
    oso_shell_exit_written(1);
}

static int request(void)
{
    int result=oso_shell_exit_map(&controller,nodes+13,1,destination);
    assert(!fallback);
    return result;
}

int main(void)
{
    unsigned i;
    float outside=12.0f;
    HIE_tdstSuperObject *wrong=&other;
    for (i=1;i<=4;i++) {
        setup(i);
        if (i==2) word|=0x1000u; /* a revisit still needs a successful native write */
        approach();
        wrote();
        assert(request() && !request() && word==0x80001800u);
    }
    setup(4); approach();
    assert(!oso_shell_exit_before(&shell,nodes+11,&world_mind,42,999,1));
    assert(oso_shell_exit_before(&shell,nodes+11,&world_mind,42,1004,1)==-1);
    assert(!unlock());
    setup(4); guest=1;
    assert(oso_shell_exit_map(&shell,NULL,0,NULL) && fallback==1);
    setup(4); g_stEngineStructure.szLevelName="Rodeo_10";
    assert(!oso_shell_exit_before(&controller,NULL,NULL,42,1004,1));
    assert(oso_shell_exit_map(&controller,NULL,0,NULL) && fallback==1);
    setup(4); oso_shell_exit_reset(); approach(); assert(!unlock());
    setup(4); g_ucNRule=2; assert(!unlock());
    setup(4); approach(); word|=0x1000u; assert(!request());
    setup(4); approach(); assert(unlock()); oso_shell_exit_written(0); word|=0x1000u; assert(!request());
    setup(4); approach(); assert(unlock()); oso_shell_exit_written(1); assert(!request());
    setup(4); approach(); assert(unlock()); assert(!unlock());
    setup(4); approach(); assert(!oso_shell_exit_unlock(&controller,nodes+10,&world_mind,42,1004,1,oso_shell_exit_mounted));
    setup(4); approach(); assert(!oso_shell_exit_unlock(&controller,nodes+11,&mind,42,1004,1,oso_shell_exit_mounted));
    setup(4); approach(); assert(!oso_shell_exit_unlock(&controller,nodes+11,&world_mind,42,1005,1,oso_shell_exit_mounted));
    setup(4); approach(); assert(!oso_shell_exit_unlock(&controller,nodes+11,&world_mind,43,1004,1,oso_shell_exit_mounted));
    setup(4); approach(); assert(!oso_shell_exit_unlock(&controller,nodes+11,&world_mind,42,1004,0,oso_shell_exit_mounted));

#define REJECT(change) do { setup(4); approach(); change; assert(!unlock() && word==0x80000800u); } while (0)
    REJECT(host=0);
    REJECT(level=expected="Astro_00");
    REJECT(expected=NULL);
    REJECT(wiped=1);
    REJECT(paused=1);
    REJECT(reconnecting=1);
    REJECT(oso_stage=OSO_ENCOUNTER_DEFEATED);
    REJECT(oso_world_preview.active=1);
    REJECT(observed=0);
    REJECT(registered=0);
    REJECT(g_stEngineStructure.g_hNextMainActor=heroes);
    REJECT(g_stEngineStructure.g_hMainActor=heroes);
    REJECT(g_stEngineStructure.stEngineTimer.ulTrameNumber++);
    REJECT(gp_stDynamicWorld=&other);
    REJECT(controller_name="MIC_FinDeMap_Simple");
    REJECT(shell_name=NULL);
    REJECT(controller.st.otObjectModelType++);
    REJECT(controller.st.otObjectFamilyType++);
    REJECT(shell.st.otObjectPersonalType++);
    REJECT(shell.st.otObjectModelType++);
    REJECT(shell.st.ucMiscFlags|=GAM_C_Always);
    REJECT(controller.st.ucMiscFlags|=GAM_C_DesactivateAtAll);
    REJECT(controller.hNextBrotherDyn=NULL);
    REJECT(other=controller; other.hNextBrotherDyn=NULL; shell.hNextBrotherDyn=&other);
    REJECT(vehicle=&other);
    REJECT(route=1);
    REJECT(seat=0);
    REJECT(seat=5);
    REJECT(seat=2; route=2);
    REJECT(owners[3]++);
    REJECT(leases[3]+=UINT64_C(0x100000000));
    REJECT(bound[3]=heroes+1);
    REJECT(bound[3]=NULL);
    REJECT(roster=2);
    REJECT(combat=2);
    REJECT(deaths=8);
    REJECT(heroes[3].st.ucHitPoints=0);
    REJECT(terminal=4);
    REJECT(memcpy(initial,&wrong,P));
    REJECT(memcpy(live,&wrong,P));
    REJECT(memcpy(live+P+4,&outside,4));
    REJECT(live[P+10]=30);
    REJECT(fields[0].eDsgVarTypeId=5);
    REJECT(fields[5].ulOffsetInDsgMem++);
    REJECT(model.ulSize--);
    REJECT(ai.p_stPrevComport=behaviors);
    REJECT(ai.p_stCurrentComport=behaviors+2);
    REJECT(contact[3].uParam.lValue=1);
    REJECT(contact[15].uParam.pComport=behaviors);
    REJECT(g_p_stIntelligence=NULL);
    REJECT(g_ucNRule=1);
    REJECT(g_ucIsInMacro=1);
    REJECT(nodes[7].uParam.p_stEngObjValue=&controller.obj);
    REJECT(nodes[9].uParam.lValue=1004);
    REJECT(nodes[10].ucDepth=2);
    REJECT(nodes[11].uId.eProcedureId=87);
    REJECT(nodes[12].uParam.szString="mapmonde$1");
#undef REJECT
    setup(4); approach(); wrote(); assert(!oso_shell_exit_request(&shell,nodes+13,1,destination,oso_shell_exit_mounted));
    setup(4); approach(); wrote(); assert(!oso_shell_exit_request(&controller,nodes+13,0,destination,oso_shell_exit_mounted));
    setup(4); approach(); wrote(); assert(!oso_shell_exit_request(&controller,nodes+13,1,"Menu",oso_shell_exit_mounted));
    setup(4); approach(); wrote(); assert(!oso_shell_exit_request(&controller,nodes+12,1,destination,oso_shell_exit_mounted));
    setup(4); approach(); wrote(); assert(!oso_shell_exit_request(&controller,nodes+13,1,destination,NULL));
    setup(4); approach(); wrote(); word^=1; assert(!request());
    setup(4); approach(); wrote(); registered=0; assert(!request());
    setup(4); approach(); wrote(); route=1; assert(!request());
    setup(4); approach(); wrote(); owners[3]++; assert(!request());
    setup(4); approach(); wrote(); deaths=8; assert(!request());
    setup(4); approach(); wrote(); oso_shell_exit_reset(); assert(!request());
    return 0;
}
