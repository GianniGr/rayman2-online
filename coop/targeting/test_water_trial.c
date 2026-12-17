/* Water_10 trial safety fixture. Synthetic actor tables, no game data. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
#define GAM_C_Active 4
#define GAM_C_Always 8
#define GAM_C_DesactivateAtAll 1
#define GAM_C_CustBitNoAI 65536
#define OSO_FREE_PLAY 0
typedef struct {float xX,xY,xZ;} MTH3D_tdstVector;
#define GAM_C_uwProcedureRumble 514
enum {E_ti_KeyWord, E_ti_Condition, E_ti_Operator, E_ti_Function, E_ti_Procedure,E_ti_Constant=12};
enum {eKeyWord_If=0,eKeyWord_Else=9,eOperator_Affect=11,eFunc_GetHitPoints=43,
      eFunc_GetNumberOfBooleanInArray=249,eProc_SetBooleanInArray=351,eProc_PlayerIsDead=79};
typedef struct {
    union {int eOperatorId,eFuncId,eProcedureId,eKeyWordId;} uId;
    union {int lValue;} uParam;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct {AI_tdstNodeInterpret *p_stNodeInterpret;} Tree;
typedef struct {Tree *rules;unsigned count;} AI_tdstComport;
#define AI_M_GetRules(ai) ((ai)->p_stCurrentComport->rules)
#define AI_M_GetNbRules(ai) ((ai)->p_stCurrentComport->count)
#define AI_M_GetRuleN(ai,i) (AI_M_GetRules(ai)+(i))
#define AI_M_GetNodeInterpret(t) ((t)->p_stNodeInterpret)
typedef struct {unsigned ulNbComport; AI_tdstComport *p_stComport;} AI_tdstScriptAI;
typedef struct {AI_tdstScriptAI **p_p_stScriptAI; AI_tdstComport *p_stCurrentComport;} AI_tdstIntelligence;
typedef struct {AI_tdstIntelligence *p_stIntelligence;} Mind;
typedef struct {Mind *p_stMind;} Brain;
typedef struct {int priority, type, real0;} Collider, *MS_tdxHandleToCollSet;
typedef struct {Brain *h_Brain; Collider *h_CollSet;} tdstEngineObject;
typedef struct Actor {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucMiscFlags,ulCustomBits;
    MTH3D_tdstVector *hGlobalMatrix;
    struct Actor *sector;
    tdstEngineObject *object;
    unsigned ucHitPointsMax,reflex;
} Actor, HIE_tdstSuperObject, *MS_tdxHandleToStandardGame;
static Actor actors[5],world,*gp_stDynamicWorld=&world;
static uint64_t generation[4]={1,2,3,4};
static unsigned long GAM_g_ulEngineTrameNumber=525;
static int client, online=1, enabled=1, pause, lock, scene;
static unsigned roster=15, participants=15, oso_new_deaths;
static struct {unsigned dead,ticks[4];} oso_life;
static struct {char szLevelName[16]; Actor *g_hMainActor;} g_stEngineStructure={"Water_10",actors+1};
static unsigned fresh,oso_death_pose[4];
static unsigned long owners[4]={14,15,16,17};
static struct {unsigned hp;} oso_returns[4];
static Mind *reset_mind;
static unsigned oso_fresh_clones(void) { return fresh; }
#define oso_owner_id(i) owners[i]
#define oso_reflex(h,n) ((h)->reflex==(n))
#define fn_vStandardGameSetHitPoints(h,n) ((h)->ucHitPoints=(n))
#define fn_vReinitDesignerVariablesWithFlags(m,f) (reset_mind=(m))
static FILE *oso_life_log;
static Actor *oso_player_actor(int seat) { assert(seat>=1 && seat<=4); return actors+seat; }
#define oso_std(o) (o)
#define oso_death_clip(h) 144u
#define oso_seat() client
#define oso_impact_online() online
#define oso_active_roster() roster
#define oso_combat_roster() participants
#define oso_life_enabled() enabled
#define oso_party_paused() pause
#define oso_scene_active() scene
#define oso_scripted_entry() 0
#define oso_encounter_kind() lock
#define oso_actor_generation(seat) generation[(seat)-1]
#define oso_stand_valid(p) ((p) && (p)->xZ > -100000 && (p)->xZ < 100000)
#define HIE_fn_hGetSuperObjectObject(a) ((a)->object)
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) ((a)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(v) (v)
#define GAM_fn_hGetCurrentSector(a) ((a)->sector)
#define MTH_M_bLess(v,w) ((v)<(w))
#define MTH_M_xLongToReal(v) (v)
#define fn_ucCollSetGetColliderPriority(c) ((c)->priority)
#define fn_ucCollSetGetColliderType(c) ((c)->type)
#define fn_xCollSetGetColliderReal(c,i) ((c)->real0)
#define fn_vCollSetSetColliderPriority(c,v) ((c)->priority=(v))
#define fn_vCollSetSetColliderType(c,v) ((c)->type=(v))
#define fn_vCollSetSetColliderReal(c,i,v) ((c)->real0=(v))
static unsigned writes;
static int oso_impact_write(Actor *source,Actor *hero,Collider *c,unsigned before,unsigned priority)
{
    assert(source==actors && hero>=actors+1 && hero<actors+5);
    assert(c==hero->object->h_CollSet && before<=10 && priority==10);
    writes++;
    return 1;
}
#include "oso_water_school.h"

static void rumble(AI_tdstNodeInterpret *nodes,int frequency,int power)
{
    nodes[0].eType=E_ti_Procedure;
    nodes[0].uId.eProcedureId=GAM_C_uwProcedureRumble;
    nodes[1].eType=nodes[2].eType=nodes[3].eType=E_ti_Constant;
    nodes[1].uParam.lValue=frequency;
    nodes[2].uParam.lValue=power;
    nodes[3].uParam.lValue=1;
}

int main(void)
{
    AI_tdstComport actions[22]={{0}};
    AI_tdstScriptAI table={22,actions}, *script=&table;
    AI_tdstIntelligence ai[5];
    tdstEngineObject obj[5];
    MTH3D_tdstVector pos[5]={{-136.91319f,-240.8918f,-77.80854f}};
    Collider coll[5]={{0}};
    Mind minds[5]; Brain brain[5];
    float surface=pos[0].xZ-0.5f;
    unsigned i;
    for (i=0;i<5;i++) {
        ai[i]=(AI_tdstIntelligence){&script,actions+1};
        minds[i].p_stIntelligence=&ai[i]; brain[i].p_stMind=&minds[i];
        obj[i]=(tdstEngineObject){&brain[i],&coll[i]};
        actors[i]=(Actor){0,0,0,12,4,0,&pos[i],&world,&obj[i],12,1};
        if (i) pos[i].xZ=surface-0.1f;
    }
    actors[0].otObjectPersonalType=40;
    actors[0].otObjectFamilyType=25;
    actors[0].otObjectModelType=34;
    assert(oso_water_school(actors,surface+1,1)==1);
    actors[0].otObjectPersonalType=72;
    assert(oso_water_school(actors,surface,1)==1);
    actors[0].otObjectPersonalType=40;
    for (client=1;client<=4;client++) assert(!oso_water_school(actors,surface,1));
    client=0;
    online=0; roster=0; assert(oso_water_school(actors,surface,1)==1);
    online=1; roster=15;
    enabled=0; assert(oso_water_school(actors,surface,1)==1); enabled=1;
    scene=1; assert(!oso_water_school(actors,surface,1)); scene=0;
    lock=1; assert(!oso_water_school(actors,surface,1)); lock=0;
    pause=1; assert(!oso_water_school(actors,surface,1)); pause=0;
    roster=14; participants=13; oso_new_deaths=4; oso_life.dead=8;
    assert(!oso_water_school(actors,surface,0) && !writes);
    roster=participants=15; oso_new_deaths=oso_life.dead=0;
    pos[1].xZ=surface; actors[3].sector=actors; coll[4].priority=11;
    assert(!oso_water_school(actors,surface,0) && writes==1);
    assert(!coll[1].priority && !coll[3].priority && coll[4].priority==11);
    assert(coll[2].priority==10 && coll[2].type==50 && coll[2].real0==2);
    assert(oso_water_pending(actors+2,NULL) && !oso_water_pending(actors+1,NULL));
    assert(!oso_water_pending(actors+2,&ai[2])); /* not AI22 */
    ai[2].p_stCurrentComport=actions+21;
    assert(!oso_water_pending(actors+2,&ai[1]) && oso_water_pending(actors+2,&ai[2]));
    coll[4].priority=0;
    assert(!oso_water_school(actors,surface,0) && writes==2);
    assert(!oso_water_school(actors,surface,0) && writes==2); /* overlap */
    generation[3]++; oso_water_update();
    assert(!oso_water_pending(actors+4,NULL));
    oso_life.dead=2; oso_water_update(); assert(!oso_water_pending(actors+2,NULL));
    pos[4].xZ=surface+2;
    assert(!oso_water_school(actors,surface,0) && writes==2);
    oso_life.dead=0; ai[2].p_stCurrentComport=actions+1;
    assert(!oso_water_school(actors,surface,0) && writes==3); /* repeated fall */
    GAM_g_ulEngineTrameNumber+=13; oso_water_update();
    assert(!oso_water_pending(actors+2,NULL));
    assert(!oso_water_school(actors,surface,0) && writes==4);
    oso_water_reset();
    assert(!oso_water_pending(actors+2,NULL));
    assert(!oso_water_school(actors,surface,0) && writes==5);
    gp_stDynamicWorld=actors; /* scene teardown and reused actor addresses */
    oso_water_update();
    assert(!oso_water_pending(actors+2,NULL));
    gp_stDynamicWorld=&world;
    assert(!oso_water_pending(actors+2,NULL));
    actors[2].ulCustomBits=GAM_C_CustBitNoAI;
    assert(!oso_water_school(actors,surface,0) && writes==5);
    actors[2].ulCustomBits=0;
    actors[2].ucMiscFlags=GAM_C_DesactivateAtAll;
    assert(!oso_water_school(actors,surface,0) && writes==5);
    for (i=0;i<5;i++) assert(!actors[i].ulCustomBits && actors[i].ucHitPoints==12);
    {
        AI_tdstNodeInterpret damage[147]={0},end[37]={0},power[3]={0},clear[1]={0},death[18]={0};
        AI_tdstNodeInterpret vibration[22]={0};
        Tree reaction={damage},terminal={end};
        actions[14]=(AI_tdstComport){&reaction,1};
        actions[21]=(AI_tdstComport){&terminal,1};
        damage[126].ucDepth=damage[146].ucDepth=2;
        end[30].ucDepth=end[32].ucDepth=3;
        power[0].eType=E_ti_Operator; power[0].uId.eOperatorId=eOperator_Affect;
        power[2].eType=E_ti_Function; power[2].uId.eFuncId=eFunc_GetNumberOfBooleanInArray;
        clear[0].eType=E_ti_Procedure; clear[0].uId.eProcedureId=eProc_SetBooleanInArray;
        death[0].uId.eKeyWordId=eKeyWord_If;
        death[1].eType=E_ti_Function; death[1].uId.eFuncId=eFunc_GetHitPoints;
        death[16].eType=E_ti_Procedure; death[16].uId.eProcedureId=eProc_PlayerIsDead;
        death[17].uId.eKeyWordId=eKeyWord_Else;
        oso_water_reset();
        actors[2].ucMiscFlags=4;
        pos[1].xZ=pos[2].xZ=pos[4].xZ=surface-0.1f;
        actors[1].ucHitPoints=1; actors[2].ucHitPoints=2;
        assert(!oso_water_school(actors,surface,0) && writes==8);
        for (i=1;i<=4;i++) {
            if (i==3) continue;
            assert(coll[i].real0==2 && coll[i].type==50);
            assert(actors[i].ucHitPoints==(i==4 ? 12 : i));
            ai[i].p_stCurrentComport=actions+14;
            actors[i].ucHitPoints=i==4 ? 10 : 0; /* native SubHitPoints */
            if (i==4) {
                assert(!oso_water_macro(actors+i,ai+i,damage+126,power));
                assert(oso_water_macro(actors+i,ai+i,damage+146,clear)==clear);
            } else {
                coll[i].type=52;
                assert(oso_water_macro(actors+i,ai+i,damage+146,clear)==clear);
                coll[i].type=50; coll[i].real0=1;
                assert(oso_water_macro(actors+i,ai+i,damage+146,clear)==clear);
                coll[i].real0=2;
                assert(oso_water_macro(actors+i,ai+i,damage+126,clear)==clear);
                assert(!oso_water_macro(actors+i,ai+i,damage+146,clear));
            }
            ai[i].p_stCurrentComport=actions+21;
            assert(oso_water_macro(actors+i,ai+i,end+32,death)==death);
            assert(oso_water_pending(actors+i,ai+i));
            assert(oso_water_macro(actors+i,ai+i,end+30,death)==death);
        }
        assert(oso_water_macro(actors+4,ai+4,end+32,death)==death);
        GAM_g_ulEngineTrameNumber+=260;
        oso_water_update();
        assert(!oso_water_pending(actors+4,NULL));
        assert(oso_water_pending(actors+1,NULL) && oso_water_pending(actors+2,NULL));
        assert(oso_water_macro(actors+1,ai+2,end+32,death)==death);
        assert(oso_water_macro(actors+3,ai+3,end+32,death)==death);
        death[16].uId.eProcedureId=0;
        assert(oso_water_macro(actors+1,ai+1,end+32,death)==death);
        death[16].uId.eProcedureId=eProc_PlayerIsDead;
        client=1; assert(oso_water_macro(actors+1,ai+1,end+32,death)==death); client=0;
        for (i=1;i<=2;i++)
            assert(oso_water_macro(actors+i,ai+i,end+32,death)==death+16);
        /* A fresh clone copied P1's exact death behavior. Existing heroes
           and presentation peers must never enter the staging path. */
        assert(oso_water_template.hero==actors+1);
        actors[3].ucMiscFlags|=GAM_C_Always;
        fresh=4;
        oso_water_arrivals(); /* control script instead of AI22 */
        assert(!oso_life.dead && !reset_mind);
        ai[3].p_stCurrentComport=actions+21;
        client=2; oso_water_arrivals(); client=0;
        assert(!oso_life.dead && !reset_mind);
        fresh=0; oso_water_arrivals();
        assert(!oso_life.dead && !reset_mind);
        fresh=4; oso_returns[2].hp=7;
        oso_water_arrivals(); fresh=0;
        assert(oso_life.dead==4 && !oso_life.ticks[2] && !actors[3].ucHitPoints);
        assert(reset_mind==minds+3 && oso_death_pose[2]==144);
        oso_water_update(); /* no certified survivor yet */
        assert(oso_water_joins[2].hero==actors+3 && oso_life.dead==4);
        assert(!actors[3].ucHitPoints && !actors[1].ucHitPoints);
        /* Simulate a successful native placement with full health. */
        oso_life.dead=0; actors[3].ucHitPoints=12; actors[3].reflex=4;
        ai[3].p_stCurrentComport=actions+1;
        oso_water_update();
        assert(!oso_water_joins[2].hero && actors[3].ucHitPoints==7);
        ai[3].p_stCurrentComport=actions+21; actors[3].reflex=1;
        fresh=4; oso_life.dead=4; oso_life.ticks[2]=198;
        oso_water_arrivals(); fresh=0;
        assert(oso_life.dead==4 && oso_life.ticks[2]==198 && oso_water_joins[2].hp==12);
        owners[2]++; oso_water_update();
        assert(!oso_water_joins[2].hero && !actors[3].ucHitPoints);
        actors[3].ucHitPoints=12; oso_life.dead=0;
        ai[3].p_stCurrentComport=actions+1;
        /* RumbleSites.h shifts the terminal call and its macro independently. */
        memcpy(vibration+4,death,sizeof death);
        rumble(vibration,30,0);
        assert(oso_water_macro(actors+1,ai+1,end+32,vibration)==vibration+20);
        rumble(end+30,45,2);
        end[36].ucDepth=3;
        assert(oso_water_macro(actors+1,ai+1,end+32,death)==death);
        assert(oso_water_macro(actors+1,ai+1,end+36,death)==death+16);
        assert(oso_water_macro(actors+2,ai+2,end+36,vibration)==vibration+20);
        vibration[1].uParam.lValue=31;
        assert(oso_water_macro(actors+2,ai+2,end+36,vibration)==vibration);
        end[31].uParam.lValue=44;
        assert(oso_water_macro(actors+1,ai+1,end+36,death)==death);
        end[31].uParam.lValue=45;
        generation[1]++;
        assert(oso_water_macro(actors+2,ai+2,end+36,death)==death);
        oso_new_deaths=1;
        assert(oso_water_macro(actors+1,ai+1,end+36,death)==death);
        oso_water_update();
        assert(!oso_water_pending(actors+1,NULL) && !oso_water_pending(actors+2,NULL));
        assert(!actors[1].ucHitPoints && !actors[2].ucHitPoints &&
               actors[3].ucHitPoints==12 && actors[4].ucHitPoints==10);
    }
    puts("Water trial eligibility, overlap, lease, camera guards and rearming passed");
    return 0;
}
