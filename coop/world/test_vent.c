/* python -B -m world.vent_profiles --fixture. Synthetic actor graph,
 * retail node inputs, installed PC operators/conditions/stream setters. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#pragma warning(push,0)
#include <windows.h>
#define D_AI_VariableDefine
#include "AI/AI_types.h"
#include "AI/AI_Struc.h"
#include "AI/Intell.h"
#include "AI/StrIntel.h"
#include "AI/Action.h"
#include "AI/MetaAction.h"
#include "AI/DsgVarTable.h"
#include "AI/DsgMem.h"
#include "AI/EnumFild.h"
#include "MEC/dnmdynam.h"
#include "MEC/DNMSurSt.h"
#include "MEC/DNMRepor.h"
#include "oso_actor_io.h"
#include "oso_driver_binding.h"
#pragma warning(pop)
#undef assert
#define assert(x) do { if (!(x)) { fprintf(stderr,"vent:%d: %s\n",__LINE__,#x); exit(1); } } while (0)
typedef HIE_tdstSuperObject Actor;
typedef AI_tdstNodeInterpret Node;
typedef AI_tdstGetSetParam Param;
typedef struct {
    Actor *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct tdstEngineObject_ { Std *h_StandardGame; Brain *h_Brain; DNM_tdstDynamics *dyn; } tdstEngineObject;
typedef struct {
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence intel[2];
    AI_tdstActionTable tables[2];
    AI_tdstActionTableEntry entries[2][3];
    AI_tdstDsgMem dsg;
    struct { char data[524]; } vars,initial;
} OsoClone;
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,GAM_C_TooFar=128,
       GAM_C_CustBitNoAI=0x10000,GAM_C_CustBitNoMechanic=0x8000,GAM_C_CustBitProtection=0x1000000,
       GAM_C_CustBitNoAIWhenTooFar=0x80000,GAM_C_CustBitAIUser1=0x8000000,
       C_AlwaysObjectType=65536,E_EM_ModePlaying=2 };
static Actor actors[15],*ctrl=actors+4,*fans=actors+5,*gp_stDynamicWorld=actors+13,
             *gp_stInactiveDynamicWorld=actors+14;
static struct { unsigned ulMaxNumberOfAlways; Actor *d_stAlwaysSuperObject; } g_stAlways={3,actors+1};
static struct {
    Actor *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    long lSubMapNumber,eEngineMode,xDemoMode;
} engine={actors,NULL,"Learn_60",0,2};
#define g_stEngineStructure engine
static unsigned long GAM_g_ulEngineTrameNumber=100,owners[]={1,2,3,4},connections[]={1,8,7,6};
static uint64_t leases[]={1,2,3,4};
static unsigned active=15,dead,fresh,oso_new_deaths,client,paused,scene;
static OsoClone oso_clones[13];
static Std st[13];
static tdstEngineObject obj[13];
static DNM_tdstDynamics dyn[4];
static MTH3D_tdstVector pos[13];
static POS_tdstCompletePosition matrices[13];
static AI_tdstDsgVarInfo fields[115],cf[2],vf[19];
static AI_tdstDsgVar vars[]={{NULL,fields,523,115},{NULL,cf,105,2},{NULL,vf,99,19}};
static AI_tdstComport intel[46],responses[16],control[2],wind[8];
static AI_tdstScriptAI scripts[]={{intel,46},{control,2},{wind,8},{responses,16}};
static AI_tdstAIModel models[3];
static AI_tdstTreeInterpret rules[8];
static const char *names[50];
static Std *oso_std(Actor *a) { return a ? st+(a-actors) : NULL; }
static Actor *oso_player_actor(unsigned s) { return (active&(1u<<(s-1))) ? actors+s-1 : NULL; }
#define HIE_fn_hGetSuperObjectObject(a) ((a)->hLinkedObject.p_stCharacter)
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) (matrices+((a)-actors))
#define HIE_fn_SO_bIsSuperimposed(a) ((a)->ulFlags)
#define M_ObjectGetPersonalType(o) ((o)->h_StandardGame->otObjectPersonalType)
#define fn_h_StandardGameGetSuperObject(s) ((s)->h_SuperObject)
#define fn_szFindPersonalTypeNameOfPersonalType(i) names[i]
#define oso_life_dyn(a) (HIE_fn_hGetSuperObjectObject(a)->dyn)
#define oso_seat() client
#define oso_party_paused() paused
#define oso_scene_active() scene
#define oso_life_wiped() 0
#define oso_reconnecting() 0
#define oso_encounter_waiting() 0
#define oso_combat_roster() active
#define oso_campaign_deaths() (dead|oso_new_deaths)
#define oso_hero_terminal(a) 0
#define oso_dead_mask() dead
#define oso_active_roster() active
#define oso_fresh_clones() fresh
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
#define oso_actor_generation(i) leases[(i)-1]
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
unsigned long oso_vent_tick(void) { return GAM_g_ulEngineTrameNumber+7; }
static unsigned keys[]={0,20,0,0};
static OsoInputAge oso_applied[4];
static DNM_tdstReport reports[4];
static int crossing;
#define oso_actor_keys(seat) keys[(seat)-1]
static const char *test_env(const char *key)
{ return strcmp(key,"OSO_DIR")==0 ? "fixture" : getenv(key); }
#define getenv(key) test_env(key)
#include "vent_nodes.inc"
#include "vent_helpers.inc"
#define oso_direct_connection(i) (crossing ? oso_direct_connection(i) : connections[(i)-1])
#define fn_pstGetDNMReport(a) (&reports[(Actor *)(a)-actors])
static const float *volume(Actor *a) { return crossing ? cross_boxes[a-fans] : boxes[a-fans]; }

/* PC boxes have identity basis; isolate the engine-facing hit primitive. */
static int fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(Actor *a,unsigned mod,unsigned no,Actor *b)
{
    unsigned i;
    const float *box=volume(a);
    assert(a>=fans && a<fans+8 && !mod && no==1 && b>=actors && b<ctrl);
    for (i=0;i<3;i++) {
        float delta=(&pos[b-actors].xX)[i]-box[i];
        if (delta<box[3+i] || delta>box[6+i]) return 0;
    }
    return !!(oso_std(b)->ucMiscFlags&GAM_C_Active);
}
unsigned char g_ucUseDefaultActionReturn,g_ucNewActionReturn;
Actor *g_hCurrentSuperObjPerso;
#include <oso_vent.h>
/* Vertical component only, upright orthonormal reference. */
#define MEC_fn_vInvertMatrix(a,b,c) ((void)0)
#define POS_fn_vRotateVector(a,b,c) ((void)0)
#include "vent_mec.inc"

#define M_GetEngineObject(a) HIE_fn_hGetSuperObjectObject(a)
#define M_GetSuperObject(o) ((o)->h_StandardGame->h_SuperObject)
#undef AI_M_stGetMindOfSuperObj
#define AI_M_stGetMindOfSuperObj(a) (M_GetEngineObject(a)->h_Brain->p_stMind)
#define AI_M_GetSetParam_p_stSupObjValue M_GetSetParam_p_stSupObjValue
#define oso_ai_watch 0
#define oso_ai_observe(a,b,c,d) ((void)0)
#define OSO_OBSERVE(a,b,c) ((void)0)
#define oso_launch_reference(a,b,c) (b)
#define oso_aim_position(a,b) (b)
#define oso_grapple_anchor(a,b,c) (b)
#define oso_grapple_gate(a,b) (b)
#define oso_jano_position(a,b) (b)
#define oso_whale_origin(a,b) (b)
#define oso_guardian_collider(a,b,c,d,e) (b)
#define oso_clark_collider(a,b,c,d,e) (b)
#define oso_rhop_axis(a,b) (b)
#define oso_projectile_direction(a,b,c) (b)
#define oso_clark_zone(a,b,c,d) (c)
#define oso_clark_detected(a,b,c) ((void)0)
#define oso_water_school(a,b,c) (c)
#define fn_ucAtLeastOnePersoInZdd(a,b,c) 0
#define fn_bIsCharacterTWODetectedByCharacterOne(a,b) 0
#define MS_tdxHandleToDynam DNM_tdstDynamics *
#define M_GetMSHandle(a,t) oso_life_dyn(a)
#define fn_p_stDynamGetDynamics(d) (d)
#define DNM_fn_vSetHangingLimit(a,b) assert(0)
static float AI_DAT_xGlobalMecReal0,AI_DAT_xGlobalMecReal1;
Node *AI_g_a_p_stLoopInit[50],*AI_g_a_p_stLoopTree[50];
long AI_g_a_lLoopCpt[50];
static unsigned activations,deactivations,procedure_mask;
int oso_departure_contact(void *a,void *b,void *c,unsigned d,void *e) { return 0; }
/* The vent maps have neither Bast gunners nor Clark's grab. */
void *oso_gunner_read(void *a,void *node,void *native) { return native; }
void *oso_gunner_state(void *a,void *node,void *native) { return native; }
int oso_cs_stale_grab(Actor *a,Actor *b,Actor *c,Node *n) { return 0; }
void *oso_cs_face(void *a,void *b,Node *n) { return b; }
void fn_vOperatorGetDsgVar(unsigned char id,unsigned char idx,Actor *a,Param *v)
{ fn_ucGetDsgVar(id,idx,AI_M_stGetMindOfSuperObj(a),v); }
void fn_vOperatorGetField(tdeFieldId f,Actor *a,Param *v)
{ assert(!f); M_Full_GetSetParam_p_stVertex(v,&pos[a-actors]); }
/* No unrelated adapters or suspended actions in the selected rules. */
void *oso_foutch_running;
int oso_foutch_step(Node *n) { (void)n; assert(0); return 0; }
static void *oso_ball_running,*oso_teensie_running,*oso_tp_running,*oso_jano_contact_running;
static void *oso_eco_running,*oso_colossus_running,*oso_morb_fade_running,*oso_staged_running;
static void *oso_departure_site,*oso_prelude_world,*oso_direct_controller,*oso_cask_running;
static void *oso_plum_key_running,*oso_whale_running,*oso_bast_barrel_running;
/* The installed evaluator also observes Plum's relocation transaction.
 * No such transaction may be active during a Learn_60 vent pass. */
#define oso_pr_run 0
#define oso_pr_step(actor,node) 0
static void *oso_carmen_running;
static int oso_carmen_step(Node *node) { (void)node; assert(0); return 0; }
static void *oso_pr_zone(void *a,void *b,void *c,unsigned channel,void *tree) { return NULL; }
static void *oso_bast10_running,*oso_finish_controller,*oso_finish_proxy;
#define oso_teensie_ref(a,b) NULL
#define oso_grapple_link(a,b) (b)
#define oso_barrel_target(a,b) (b)
#define oso_bast10_ref(a,b,c) (c)
#define oso_direct_ref(a,b,c) (c)
#define oso_prelude_ref(a,b,c) (c)
#define oso_ball_ref(a,b,c) (c)
#define oso_plum_key_ref(a,b,c) (c)
#define oso_cask_ref(a,b) (b)
void *oso_finish_ref(void *a,void *b,void *c) { assert(0);return c; }
void *oso_guardian_player_ref(void *a,void *b,void *c) { (void)a; (void)b; return c; }
/* The installed comparison dispatcher also visits the GLob_20 gate.
   No reunion controller is installed in this Learn_60 actor graph. */
int oso_razor_launch_gate(void *a,void *b,void *c) { return 0; }
long oso_g20_compare(void *a,void *b,void *c,long native) { return native; }
void oso_ski_water_read(void *a,void *b,void *c,MTH3D_tdstVector *value) { }
unsigned char fn_ucGetFunctionUltraOperator(enum tdeFuncId_ id) { assert(id==51 || id==54);return 1; }
unsigned char fn_ucGetConditionUltraOperator(enum tdeCondId_ id) { assert(id==27);return 1; }
int oso_g20_ground(void *a,void *b,void *c,long *d) { return 0; }
int oso_mine_board_ground(void *a,void *b,void *c,long *d) { return 0; }
void oso_lm_ground(void *a,void *b,void *c,long d) {}
int oso_finish_ground(void *a,void *b,void *c,int d) { assert(0);return d; }
void *oso_axel_origin(void *a,void *b,void *c) { return c; }
void *oso_vulca_ref(void *a,void *b,void *c) { return c; }
void *oso_axel_ref(void *a,void *b,void *c) { return c; }
void *oso_glob_attack_target(void *a,void *b,Node *n) { return b; }
void *oso_air_icon;
Node *oso_air_step(Node *n) { assert(0);return n; }
#define oso_ball_step(a,b) 1
#define oso_teensie_step(a,b) 1
#define oso_tp_step(a,b) 1
#define oso_jano_contact_step(a,b) 1
#define oso_eco_step(a,b) 1
#define oso_colossus_step(a,b) 1
#define oso_morb_fade_step(a,b) 1
#define oso_staged_step(a,b) 1
#define oso_mushroom_step(a,b) 1
#define oso_departure_step(a,b) 1
#define oso_prelude_step(a,b) 1
#define oso_direct_step(a,b) 1
#define oso_plum_key_skip(a,b) 0
#define oso_skip_death_display(a,b,c) 0
#define oso_water_pending(a,b) 0
#define oso_cask_step(a) 0
#define oso_whale_command(a,b,c) (b)
#define oso_bast_barrel_position(a,b,c) NULL
typedef int OsoMineDockSample;
#define oso_mine_dock_begin(a,b,c) 0
#define oso_mine_dock_end(a) ((void)(a))
#define fn_vUnuseCurrentActionTableEntry(a) assert(0)
#define fn_vUnuseAllRulesWhichHaveGreaterNumRule(a,b) assert(0)
#define fn_vOperatorSetField(a,b,c) assert(0)
#define fn_ucGetTreeNbParam(n) 0
#define M_TEST_TRUNCATED(p,e,a,b) (void)fn_ucIsThereFloatIfYesConvertItToInteger(p)
#define AI_FUNC_xReadReal(v) ((v)->eType==8 ? (v)->uParam.xValue : (float)(v)->uParam.lValue)
#include "vent_math.inc"
int oso_astro_pose(Actor *a,Node *n) { return 0; }
#include "vent_native.inc"

unsigned char fn_ucSetDsgVar(unsigned char id,unsigned char idx,AI_tdstMind *m,Param *v)
{
    char *p=M_GetDsgVarAddr(m,id);
    assert(m!=&oso_clones->mind && !idx);
    switch (M_GetDsgVarType(m,id)) {
    case 0:case 2:return fn_ucSetDsgVarBoolean(p,idx,v);
    case 7:return fn_ucSetDsgVarFloat(p,idx,v);
    case 11:return fn_ucSetDsgVarVector(p,idx,v);
    default:assert(0); return 0;
    }
}
unsigned char fn_ucGetDsgVar(unsigned char id,unsigned char idx,AI_tdstMind *m,Param *v)
{
    char *p=M_GetDsgVarAddr(m,id);
    switch (M_GetDsgVarType(m,id)) {
    case 0: return fn_ucGetDsgVarBoolean(p,idx,v);
    case 2: return fn_ucGetDsgVar0To255(p,idx,v);
    case 7: return fn_ucGetDsgVarFloat(p,idx,v);
    case 9: return fn_ucGetDsgVarPerso(p,idx,v);
    case 11:return fn_ucGetDsgVarVector(p,idx,v);
    case 18:assert(idx<8);return fn_ucGetDsgVarPerso(p+8+idx*4,0,v);
    default:assert(0); return 0;
    }
}
unsigned char fn_ucGetProcedureUltraOperator(enum tdeProcedureId_ id) { return 1; }
static Node *control_proc(Actor *a,Node *n)
{
    Param v;
    unsigned id=n[-1].uParam.ulValue;
    assert(a==ctrl);
    if (id==174) {
        assert(n->uParam.lValue==28);
        oso_std(a)->ulCustomBits=n[1].uParam.lValue ? GAM_C_CustBitAIUser1 : 0;
        return n+2;
    }
    assert(id==84 || id==85);
    n=fn_p_stEvalTree(a,n,&v);
    if (id==84) {
        assert(M_GetSetParam_p_stSupObjValue(&v)==fans+activations);
        st[5+activations++].ucMiscFlags|=GAM_C_Active;
    } else {
        assert(M_GetSetParam_p_stSupObjValue(&v)==fans+deactivations);
        st[5+deactivations++].ucMiscFlags&=~GAM_C_Active;
    }
    return n;
}
AI_tdp_fn_p_stProcedureFunctionPtr fn_p_fn_pGetProcedureFunctionPtr(enum tdeProcedureId_ id)
{
    switch (id) {
    case 76:return fn_p_stLoopKeyWord;
    case 77:return fn_p_stEndLoopKeyWord;
    case 84:case 85:case 174:return control_proc;
    case 263:return fn_p_SetMechanicRealParameter;
    case 274:return fn_p_SetMechanicVectorParameter;
    case 250:case 260:procedure_mask|=id==250 ? 8 : 16;return fn_p_SetMechanicOption;
    case 275:case 277:procedure_mask|=id==275 ? 4 : 1;return fn_p_SetMechanicRealParameter;
    case 276:procedure_mask|=2;return fn_p_SetMechanicVectorParameter;
    default:assert(0);return NULL;
    }
}

/* Small leaf harness: selected opcode dispatch, fixed world coordinates,
 * no sector/animation/render simulation. The adapter supplies the trees. */
Node *fn_p_stEvalTree(Actor *a,Node *n,Param *v)
{
    Param x;
    long yes=0;
    unsigned id=n->uParam.ulValue;
    switch (n->eType) {
    case 0:
        if (id==11) { M_Full_GetSetParam_Perso(v,a); return n+1; }
        if (id==9) return fn_p_stElseKeyWord(a,n+1,v);
        assert(id<=1); return fn_p_stIfKeyWord(a,n+1,v);
    case 1:
        if (id<=1) n=fn_p_stBooleanCondition(a,n+1,&yes);
        else if (id>=4 && id<=9) n=fn_p_stComparisonCondition(a,n+1,&yes);
        else if (id==27) n=fn_p_stReportOnSurfaceCondition(a,n+1,&yes);
        else if (id==10) n=fn_p_stZDDCondition(a,n+1,&yes);
        else if (id==75) {
            Actor *target;
            fn_vGetUltraOperatorPerso(1,a,&target);
            yes=!!(oso_std(target)->ulCustomBits&GAM_C_CustBitAIUser1); n+=2;
        }
        else { assert(id==49); n=fn_p_stEvalTree(a,n+1,&x); yes=!!x.uParam.p_stEngObjValue; }
        M_Full_GetSetParam_Integer(v,yes);return n;
    case 2:
        if (id==24) return fn_p_stUltraOperator(a,n+1,v);
        if (id==12) return fn_p_stDotOperator(a,n+1,(long *)v);
        if (id>=13 && id<=15) return fn_p_stVectorDotOperator(a,n+1,v);
        if (id==17 || id==18) return fn_p_stVectorOperator(a,n+1,v);
        if (id==26) return fn_p_stArrayOperator(a,n+1,v);
        if (id<=3) return fn_p_stScalarOperator(a,n+1,v);
        assert(id==11 || id==8 || id==9);
        return fn_p_stAffectOperator(a,n+1,v);
    case 3:
        if (id==177) {
            const float *b=volume(a);
            MTH3D_tdstVector size={b[6]-b[3],b[7]-b[4],b[8]-b[5]};
            assert(n[1].uParam.lValue==1);
            M_Full_GetSetParam_p_stVertex(v,&size);
            return n+2;
        }
        if (id==36) return fn_p_stMathTernarReal(a,n+1,v);
        if (id==51) return fn_p_stLocalToGlobal(a,n+1,v);
        if (id==54) return fn_p_stGlobalToLocal(a,n+1,v);
        if (id==31) return fn_p_stMathAbsoluteValue(a,n+1,v);
        assert(id==7);
        n=fn_p_stEvalTree(a,n+1,&x);
        {
            MTH3D_tdstVector q=pos[M_GetSetParam_p_stSupObjValue(&x)-actors],r=pos[a-actors];
            M_Full_GetSetParam_Float(v,hypotf(q.xX-r.xX,q.xY-r.xY));
        }
        return n;
    case 4:return fn_p_stEvalProcedure(a,n,v);
    case 9:fn_vOperatorGetField(id,a,v);return n+1;
    case 11:return fn_p_stEvalDsgVarRef(a,n,v);
    case 12:return fn_p_stEvalConstant(a,n,v);
    case 13:return fn_p_stEvalReal(a,n,v);
    case 16:return fn_p_stEvalVector(a,n,v);
    case 23:return fn_p_stEvalPersoRef(a,n,v);
    default:assert(0);return NULL;
    }
}

static void setup(void)
{
    unsigned i,j;
    Node *trees[]={boot,gate,init,next,enter,leave,apply,horizontal};
    unsigned offsets[]={98,97,0,4,16,20,24,96,28,40,52,64,68,72,76,80,84,88,92};
    unsigned kinds[]={2,2,7,11,7,9,9,2,11,11,11,7,7,7,7,7,7,7,7};
    for (i=0;i<8;i++) {
        rules[i].p_stNodeInterpret=trees[i];
        for (j=0;trees[i][j].ucDepth;j++) {
            Node *n=trees[i]+j;
            if (n->eType==23) n->uParam.p_stEngObjValue=obj;
            if (n->eType==28) n->uParam.pComport=(i<2 ? control : wind)+n->uParam.ulValue-1;
        }
    }
    control[0]=(AI_tdstComport){rules,NULL,1};
    control[1]=(AI_tdstComport){rules+1,NULL,1};
    wind[0]=(AI_tdstComport){rules+2,NULL,2};
    wind[1]=(AI_tdstComport){rules+4,NULL,1};
    wind[4]=(AI_tdstComport){rules+7,NULL,1};
    wind[5]=(AI_tdstComport){rules+5,NULL,2};
    fields[9]=(AI_tdstDsgVarInfo){519,2};
    fields[14]=(AI_tdstDsgVarInfo){516,0};
    fields[21]=(AI_tdstDsgVarInfo){64,7};
    cf[0]=(AI_tdstDsgVarInfo){0,18};
    cf[1]=(AI_tdstDsgVarInfo){104,2};
    for (i=0;i<19;i++) vf[i]=(AI_tdstDsgVarInfo){offsets[i],kinds[i]};
    for (i=0;i<3;i++) {
        models[i].p_stDsgVar=vars+i;
        models[i].p_stScriptAIIntell=scripts+i;
    }
    models->p_stScriptAIReflex=scripts+3;
    gp_stDynamicWorld->hFirstElementDyn=ctrl;
    for (i=0;i<13;i++) {
        OsoClone *c=oso_clones+i;
        AI_tdstAIModel *model=models+(i<4 ? 0 : i==4 ? 1 : 2);
        c->brain.p_stMind=&c->mind;
        c->mind=(AI_tdstMind){model,c->intel,i<4 ? c->intel+1 : NULL,&c->dsg};
        c->dsg=(AI_tdstDsgMem){&model->p_stDsgVar,c->initial.data,c->vars.data};
        c->intel->p_p_stScriptAI=&model->p_stScriptAIIntell;
        c->intel->p_stCurrentComport=i<4 ? intel+4 : i==4 ? control+1 : wind+1;
        for (j=0;j<2;j++) {
            c->intel[j].p_stActionTable=c->tables+j;
            c->tables[j].p_stEntry=c->entries[j];
            c->tables[j].ucNbEntries=3;
        }
        c->intel[1].p_p_stScriptAI=&model->p_stScriptAIReflex;
        actors[i].hLinkedObject.p_stCharacter=obj+i;
        actors[i].ulTypeOfLinkedObject=HIE_C_ulActor;
        MTH3D_M_vSetIdentityMatrix(&matrices[i].stRotationMatrix);
        actors[i].hGlobalMatrix=matrices+i;
        actors[i].hFatherDyn=gp_stDynamicWorld;
        if (i>=4 && i<12) actors[i].hNextBrotherDyn=actors+i+1;
        obj[i]=(tdstEngineObject){st+i,&c->brain,i<4 ? dyn+i : NULL};
        if (i<4) {
            st[i]=(Std){actors+i,i ? C_AlwaysObjectType+i-1 : 0,0,0,10,10,i ? 20 : 4};
            DNM_M_pstGetBaseBlock(dyn+i)->ulEndFlags=DNM_C_AdvancedSize;
            DNM_M_vDynamicsSetOnGround(dyn+i,1);
            c->vars.data[516]=1;
        } else if (i==4) {
            st[i]=(Std){ctrl,24,16,20,3,3,4};
            names[24]="OLP_Vent_Vertical_I3";
            c->initial.data[0]=9;
            c->initial.data[4]=8;
            for (j=0;j<8;j++) {
                Actor *link=fans+j;
                memcpy(c->initial.data+8+4*j,&link,4);
            }
            memcpy(c->vars.data,c->initial.data,105);
        } else {
            const float *b=boxes[i-5];
            float *f=(float *)c->initial.data;
            Param result;
            st[i]=(Std){actors+i,oso_vents[i-5].uid-1,15,19,0,0,0,GAM_C_CustBitNoAIWhenTooFar};
            names[st[i].otObjectPersonalType]=oso_vents[i-5].name;
            memcpy(pos+i,b,12);
            f[0]=b[9];f[3]=1;f[4]=90;
            memcpy(c->initial.data+20,&engine.g_hMainActor,4);
            memcpy(c->initial.data+24,&engine.g_hMainActor,4);
            c->initial.data[97]=(char)b[10];c->initial.data[98]=3;
            memcpy(c->vars.data,c->initial.data,99);
            /* I1 after wait, skipping the unrelated sound event. */
            assert(fn_p_stEvalTree(actors+i,init+2,&result)==init+6);
            assert(fn_p_stIntelligenceEvalTreeEngine(actors+i,init+8,&result)==init+73);
        }
    }
}
static int run(Actor *a,Node *n)
{
    Param v;
    g_ucNRule=n==apply ? 2 : 1;
    g_p_stIntelligence=AI_M_stGetMindOfSuperObj(a)->p_stIntelligence;
    return oso_vent_rule(a,g_p_stIntelligence,n,&v);
}
static void use(unsigned i,float speed,float factor)
{
    MTH3D_tdstVector delta;
    DNM_tdstDynamics prior=dyn[i];
    oso_vent_stage(actors+i,1);
    assert(oso_clones[i].vars.data[516]==!speed);
    oso_vent_stage(actors+i,2);
    assert(oso_clones[i].vars.data[516]==1);
    oso_vent_stage(actors+i,3);
    if (speed) {
        assert(DNM_M_bDynamicsIsStream(dyn+i) && !DNM_M_bDynamicsIsOnGround(dyn+i));
        MEC_fn_vComputeStream(&delta,dyn+i,1.f/60,0);
        assert(!delta.xX && !delta.xY && fabsf(delta.xZ-speed*factor/60)<.00001f);
        /* Model the mechanic reporting a landing. */
        DNM_M_vDynamicsSetOnGround(dyn+i,1);
    } else assert(!DNM_M_bDynamicsIsStream(dyn+i));
    oso_vent_stage(actors+i,4);
    assert(!memcmp(&prior,dyn+i,sizeof prior));
}

/* Deliberately isolated MECBase vertical path: no obstacles, pitch,
 * imposed Z, slow mode or platform. Recompute from the preceding speed,
 * not the observed unpowered descent on every frame. */
static void column(int powered)
{
    DNM_tdstDynamics *d=dyn+1,prior=*d;
    MTH3D_tdstVector saved=pos[1],*v=DNM_M_pDynamicsGetPreviousSpeed(d);
    MTH3D_tdstVector *now=POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetCurrentMatrix(d));
    MTH3D_tdstVector *prev=POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetPreviousMatrix(d));
    const float dt=1.f/60;
    Param result;
    int step,up=0;
    pos[1]=(MTH3D_tdstVector){-100.551476f,203.592194f,-31.4080524f}; /* 5300 */
    v->xZ=-4;
    DNM_M_vDynamicsSetOnGround(d,0);
    for (step=1;step<=180;step++) {
        float vz=v->xZ;
        GAM_g_ulEngineTrameNumber++;
        if (powered) assert(run(fans,enter)==-1);
        oso_vent_stage(actors+1,1);
        memcpy(oso_clones[1].vars.data+64,&vz,4);
        fn_p_stIntelligenceEvalTreeEngine(actors+1,hover,&result);
        assert(result.uParam.lValue==C_TREE_FINISHED && oso_clones[1].vars.data[519]==15);
        assert(DNM_M_xDynamicsGetGravityFactor(d)==(vz<.1f ? 4 : 25));
        assert(DNM_M_pDynamicsGetMaxSpeed(d)->xZ==4);
        oso_vent_stage(actors+1,2);
        oso_vent_stage(actors+1,3);
        assert(!!DNM_M_bDynamicsIsStream(d)==powered);
        *prev=*now=(MTH3D_tdstVector){0};
        MEC_fn_vGravitySpeed(d,dt);
        if (powered) {
            float beforeZ=now->xZ;
            oso_vent_added(dyn,beforeZ); /* P1 cannot attest a P2 grant */
            MEC_fn_vAddStream(d,dt,0);
            oso_vent_added(d,beforeZ);
        }
        MEC_fn_vSpeedLimit(d,dt,NULL,NULL);
        MEC_fn_vComputeSpeed(d,dt);
        MEC_fn_vComputeInertiaTranslation(d,dt);
        if (v->xZ>0 && !up) up=step;
        pos[1].xZ+=now->xZ;
        MTH3D_M_vNullVector(DNM_M_pDynamicsGetStreamSpeed(d));
        oso_vent_stage(actors+1,4);
        assert(!DNM_M_bDynamicsIsStream(d) && !DNM_M_pDynamicsGetStreamSpeed(d)->xZ);
    }
    printf("column 180 steps powered=%d first positive=%d z=%.5f vz=%.5f\n",powered,up,pos[1].xZ,v->xZ);
    if (powered) assert(up==3 && pos[1].xZ>-20 && v->xZ>3.99f);
    else assert(!up && pos[1].xZ<-43 && v->xZ<-3.99f);
    pos[1]=saved;
    *d=prior;
}
static void drivers(const char *text)
{
    FILE *f=fopen("fixture/drivers.txt","wb");
    assert(f && fputs(text,f)>=0 && !fclose(f));
}

static void sample(unsigned i,const char *text)
{
    FILE *f=fopen("fixture/input.txt","w+b");
    assert(f && fputs(text,f)>=0);
    rewind(f);
    keys[i]=oso_mailbox_keys(&oso_applied[i],f);
    assert(!fclose(f));
}

/* Original PC I1 size and cut; independent per-actor DSG buffers. */
static void cross_setup(void)
{
    unsigned i;
    const unsigned ids[]={23,33,38,17};
    const char *labels[]={"JEZ_GenWind_Mod_01","JEZ_GenWind_Mod_03",
                          "JEZ_GenWind_transition","JEZ_GenWind_Mod_01"};
    crossing=1;
    oso_vent_reset();
    gp_stDynamicWorld->hFirstElementDyn=fans;
    fans[3].hNextBrotherDyn=NULL;
    for (i=0;i<4;i++) {
        Param result;
        OsoClone *c=oso_clones+5+i;
        const float *b=cross_boxes[i];
        char *data=c->initial.data;
        st[5+i]=(Std){fans+i,ids[i]-1,i<3 ? 16 : 14,i<3 ? 21 : 16,0,0,GAM_C_Active};
        names[ids[i]-1]=labels[i];
        memcpy(pos+5+i,b,12);
        memcpy(data,b+9,20);
        data[97]=(char)b[14];data[98]=2;
        memcpy(c->vars.data,data,99);
        assert(fn_p_stEvalTree(fans+i,init+2,&result)==init+6);
        assert(fn_p_stIntelligenceEvalTreeEngine(fans+i,init+8,&result)==init+73);
        c->intel->p_stCurrentComport=wind+1;
        DNM_M_vDynamicsSetOnGround(dyn+i,0);
        st[i].ulCustomBits=0;
        oso_clones[i].vars.data[519]=15;
    }
    active=2; /* only P2; the native P1 template still exists */
    drivers("2 1 2 3 4 0 8 0 0");
    sample(1,"31 0 8");
    assert(oso_vent_sample(2)==8 && oso_direct_connection(2)==8);
}

static void cross_dispatch(unsigned i,float x,float y)
{
    DNM_tdstDynamics *d=dyn+i,prior=*d;
    MTH3D_tdstVector *now=POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetCurrentMatrix(d));
    char *vars=oso_clones[i].vars.data;
    char before=vars[516];
    oso_vent_stage(actors+i,1);
    assert(vars[516]==before);
    oso_vent_stage(actors+i,2);
    oso_vent_stage(actors+i,3);
    assert(vars[516]==before);
    if (x || y) {
        assert(DNM_M_bDynamicsIsStream(d) && DNM_M_xDynamicsGetStreamPriority(d)==1);
        *now=(MTH3D_tdstVector){0};
        MEC_fn_vAddStream(d,1.f/60,0);
        assert(fabsf(now->xX-x/60)<.00001f && fabsf(now->xY-y/60)<.00001f && !now->xZ);
        *now=(MTH3D_tdstVector){0};
        MTH3D_M_vNullVector(DNM_M_pDynamicsGetStreamSpeed(d));
    } else assert(!DNM_M_bDynamicsIsStream(d));
    oso_vent_stage(actors+i,4);
    assert(!memcmp(&prior,d,sizeof prior));
}

static void crosswind(void)
{
    unsigned i;
    Param result;
#ifndef OSO_CROSSWIND_BEFORE
    Actor *fan=fans+3;
    char *v=oso_clones[1].vars.data;
#endif
    cross_setup();
    for (i=0;i<4;i++) {
        const float *b=cross_boxes[i];
        DNM_tdstDynamics primary=*dyn;
        char saved[99],*data=oso_clones[5+i].vars.data;
        engine.szLevelName=i<3 ? "Helic_10" : "Helic_20";
        memcpy(saved,data,99);
        pos[0]=(MTH3D_tdstVector){-5000,0,0};
        pos[1]=(MTH3D_tdstVector){b[0]+(b[3]+b[6])*.5f,b[1]+(b[4]+b[7])*.5f,b[2]+(b[5]+b[8])*.5f};
        /* The native I2 cannot even enter I5 with only P2 in ZDD1. */
        assert(!run(fans+i,enter));
        assert(fn_p_stIntelligenceEvalTreeEngine(fans+i,enter,&result)==enter+46);
        assert(!memcmp(saved,data,99) && !memcmp(&primary,dyn,sizeof primary) && !g_hCurrentSuperObjPerso);
        GAM_g_ulEngineTrameNumber++;
#ifdef OSO_CROSSWIND_BEFORE
        cross_dispatch(1,0,0);
#else
        cross_dispatch(1,b[9]*b[10],b[9]*b[11]);
#endif
        cross_dispatch(1,0,0);
        /* Exact unmodified P1 I5 control at the same pose. */
        pos[0]=pos[1];
        assert(fn_p_stEvalTree(fans+i,enter+27,&result)==enter+31);
        assert(fn_p_stIntelligenceEvalTreeEngine(fans+i,horizontal,&result)==horizontal+165);
        assert(DNM_M_bDynamicsIsStream(dyn) && DNM_M_xDynamicsGetStreamFactor(dyn)==1 &&
               DNM_M_pDynamicsGetStreamSpeed(dyn)->xX==b[9]*b[10] &&
               DNM_M_pDynamicsGetStreamSpeed(dyn)->xY==b[9]*b[11]);
        *dyn=primary;
    }
#ifdef OSO_CROSSWIND_BEFORE
    puts("BEFORE: P2 alone zero native stream in 4/4 ZDD1 centers; same-pose stock P1 +5X/+9X/+7X/-18Y");
#else
    puts("PASS P2 alone 4/4 from I2, fresh neutral, next-frame MEC +5X/+9X/+7X/-18Y per second; same-pose P1 controls");
    active=15;
    drivers("15 1 2 3 4 1 8 7 6");
    sample(2,"15 16 7"); sample(3,"100 0 6");
    pos[2]=pos[3]=pos[1];
    oso_clones[8].intel->p_stCurrentComport=wind+4;
    oso_clones[2].vars.data[519]=25;
    oso_clones[3].vars.data[519]=18;
    /* P1 also in range. Leave the actual I5 to run exactly once. */
    assert(!run(fan,horizontal) && !DNM_M_bDynamicsIsStream(dyn));
    assert(fn_p_stIntelligenceEvalTreeEngine(fan,horizontal,&result)==horizontal+165);
    assert(DNM_M_pDynamicsGetStreamSpeed(dyn)->xY==-18);
    cross_dispatch(1,0,-18);cross_dispatch(2,0,-18);cross_dispatch(3,0,-18);
    assert(DNM_M_pDynamicsGetStreamSpeed(dyn)->xY==-18);
    puts("PASS shared I5 P1 plus concurrent P2/P3/P4; retail C27 and d9=15,25,18");
    engine.szLevelName="Helic_10";
    pos[1]=(MTH3D_tdstVector){365,75,43};
    pos[2]=(MTH3D_tdstVector){100,75,43};
    pos[3]=(MTH3D_tdstVector){440,75,43};
    assert(!run(fans,enter) && !run(fans+2,enter));
    cross_dispatch(1,7,0);cross_dispatch(2,5,0);cross_dispatch(3,7,0);
    assert(!run(fans+2,enter) && !run(fans,enter));
    cross_dispatch(1,5,0);cross_dispatch(2,5,0);cross_dispatch(3,7,0);
    puts("PASS Helic_10 #23/#38 overlap, both orders, last native setter per guest, no stacking");
    pos[1]=pos[0];
    engine.szLevelName="Helic_20";
    active=2;
    drivers("2 1 2 3 4 0 8 0 0");
    for (i=0;i<=26;i++) {
        v[519]=(char)i;
        assert(!run(fan,horizontal));
        cross_dispatch(1,0,(i>=11 && i<=18) || i==25 ? -18.f : 0.f);
    }
    v[519]=15;
#define CROSS_DENY(change,undo) do { change; assert(!run(fan,horizontal)); undo; cross_dispatch(1,0,0); } while (0)
    CROSS_DENY(client=1,client=0);
    CROSS_DENY(scene=1,scene=0);
    CROSS_DENY(fresh=2,fresh=0);
    CROSS_DENY(dead=2,dead=0);
    CROSS_DENY(oso_new_deaths=2,oso_new_deaths=0);
    CROSS_DENY(reports[1].m_ulCurrSurfaceState=1,reports[1].m_ulCurrSurfaceState=0);
    CROSS_DENY(horizontal[21].uParam.p_stEngObjValue=obj+1,horizontal[21].uParam.p_stEngObjValue=obj);
    CROSS_DENY(oso_clones[8].vars.data[24]^=1,oso_clones[8].vars.data[24]^=1);
    CROSS_DENY(oso_clones[8].vars.data[79]^=1,oso_clones[8].vars.data[79]^=1);
    CROSS_DENY(oso_clones[8].tables->ucNbEntriesUsed=1,oso_clones[8].tables->ucNbEntriesUsed=0);
    CROSS_DENY(engine.szLevelName="Helic_10",engine.szLevelName="Helic_20");
    CROSS_DENY(keys[1]=16,keys[1]=0);
    CROSS_DENY(st[8].ucMiscFlags=0,st[8].ucMiscFlags=4);
    CROSS_DENY(fan->ulTypeOfLinkedObject=0,fan->ulTypeOfLinkedObject=HIE_C_ulActor);
    st[1].ulCustomBits=GAM_C_CustBitAIUser1;
    CROSS_DENY(pos[1].xX+=100,pos[1].xX-=100);
    st[1].ulCustomBits=0;
#define CROSS_LOSE(change,undo) do { assert(!run(fan,horizontal) && oso_vent_grants[1].hero.so); \
    change; cross_dispatch(1,0,0); undo; } while (0)
    CROSS_LOSE(v[519]=19,v[519]=15);
    CROSS_LOSE(leases[1]^=1ull<<48,leases[1]=2);
    CROSS_LOSE(dead=2,dead=0);
    CROSS_LOSE(reports[1].m_ulCurrSurfaceState=1,reports[1].m_ulCurrSurfaceState=0);
    CROSS_LOSE(GAM_g_ulEngineTrameNumber+=2,(void)0);
    CROSS_LOSE(oso_vent_reset(),(void)0);
    CROSS_LOSE(pos[1].xX+=100,pos[1].xX-=100);
    CROSS_LOSE(DNM_M_pDynamicsGetStreamSpeed(dyn+1)->xX=1,DNM_M_pDynamicsGetStreamSpeed(dyn+1)->xX=0);
    CROSS_LOSE(drivers("2 1 2"),drivers("2 1 2 3 4 0 8 0 0"));
    assert(!run(fan,horizontal) && oso_vent_grants[1].hero.so);
    oso_vent_stage(actors+1,1);
    v[516]=0; /* mimic an independent Think write */
    oso_vent_stage(actors+1,2);
    assert(!v[516]);
    v[516]=1;
    sample(1,"0 0");
    oso_vent_stage(actors+1,3);
    assert(!DNM_M_bDynamicsIsStream(dyn+1) && !oso_vent_grants[1].hero.so);
    puts("PASS d9 sweep, contact/ground, source/lease, scene/death, schedule, frame expiry and reset");
    sample(1,"32 16 8");
    for (i=0;i<14;i++) sample(1,"32 16 8");
    assert(oso_applied[1].age==14 && !run(fan,horizontal));
    sample(1,"32 16 8");
    assert(!keys[1] && oso_applied[1].age==15);
    cross_dispatch(1,0,0);
    assert(!run(fan,horizontal));cross_dispatch(1,0,0);
    sample(1,"33 16 8@1");
    assert(!keys[1] && !run(fan,horizontal));cross_dispatch(1,0,0);
    sample(1,"34 16 8");
    assert(!run(fan,horizontal) && oso_vent_grants[1].hero.so);
    oso_vent_stage(actors+1,1);oso_vent_stage(actors+1,2);
    drivers("0 1 2 3 4 0 0 0 0"); /* relay drops before roster update */
    oso_vent_stage(actors+1,3);
    assert(!DNM_M_bDynamicsIsStream(dyn+1) && !oso_vent_grants[1].hero.so);
    active=0;
    assert(!run(fan,horizontal));
    active=2;
    drivers("2 1 2 3 4 0 9 0 0"); /* same owner, lease, address; different socket */
    assert(!run(fan,horizontal));cross_dispatch(1,0,0);
    sample(1,"35 16 9");
    assert(!run(fan,horizontal));cross_dispatch(1,0,-18);
    {
        OsoSeats seats={0};
        OsoInputAge input=oso_applied[1];
        seats.local=1;seats.hero=actors;seats.slot[1]=(OsoSeat){actors+1,leases[1],16,16};
        assert(!run(fan,horizontal) && oso_vent_grants[1].hero.so);
        assert(oso_recovered_input(&seats,2,actors+1,&input,oso_applied+1));
        keys[1]=seats.slot[1].current;
        cross_dispatch(1,0,0);
        oso_applied[1]=input;
        sample(1,"35 16 9");
        assert(!keys[1] && !run(fan,horizontal));cross_dispatch(1,0,0);
        sample(1,"36 0 9");
        assert(!run(fan,horizontal));cross_dispatch(1,0,-18);
    }
    puts("PASS age 14->15, wall timeout, held disconnect during Think, same-lease rejoin, respawn discards old mail; fresh neutral resumes");
#endif
}

int main(void)
{
    unsigned i;
    DNM_tdstDynamics primary;
    char copy[99],*p2=oso_clones[1].vars.data,*fan=oso_clones[5].vars.data;
    g_ucNewActionReturn=C_ACTION_ENGINE_NOTDEFINED;
    g_ucUseDefaultActionReturn=1;
    setup();
    oso_vent_begin();
    oso_vent_seen(ctrl,0);
    oso_vent_seen(ctrl,1);
    oso_vent_stage(ctrl,1);
    oso_vent_end();
    oso_vent_begin();
    assert(sizeof(Node)==8 && eProc_SetMechanicStream==260 && eProc_SetMechanicStreamFactor==277 &&
           eProc_SetMechanicStreamSpeed==276 && eProc_SetMechanicOnGround==250 &&
           eProc_SetMechanicStreamPriority==275 && eFunc_LitDimensionZDD==177 &&
           eFunc_DistanceXYToPerso==7 && eFunc_AbsoluteVector==51 && eFunc_TernInf==36 &&
           eProc_SetMechanicSpeedMax==274 && eProc_SetMechanicGravityFactor==263 &&
           eCond_PressedBut==44 && eCond_ReleasedBut==46 && eKeyWord_IfNot==1 &&
           eProc_ChangeMyComportAndMyReflex==71);
    primary=dyn[0];
    pos[0]=pos[1]=(MTH3D_tdstVector){-100.134598f,203.271194f,-29.8636284f}; /* T97 5264 */
    assert(!run(ctrl,gate) && !activations);
    p2[519]=15;
    active=1;assert(!run(ctrl,gate));active=15;
    client=1;assert(!run(ctrl,gate));client=0;
    engine.szLevelName="Helic_10";assert(!run(ctrl,gate));engine.szLevelName="Learn_60";
    gate[6].uParam.p_stEngObjValue=obj+1;assert(!run(ctrl,gate));gate[6].uParam.p_stEngObjValue=obj;
    oso_clones[4].vars.data[9]^=1;assert(!run(ctrl,gate));oso_clones[4].vars.data[9]^=1;
    assert(run(ctrl,gate)==1 && activations==8 && !AI_g_iNumLoop && !AI_g_a_p_stLoopTree[0]);
    active=1;assert(run(fans,enter)==-1);active=15;
    st[4].ulCustomBits=0;assert(run(fans,enter)==-1);st[4].ulCustomBits=GAM_C_CustBitAIUser1;
    assert(run(ctrl,gate)==1 && activations==8 && gate[6].uParam.p_stEngObjValue==obj);
    memcpy(copy,fan,99);
    assert(run(fans,enter)==-1 && procedure_mask==31);
    assert(!memcmp(copy,fan,99) && !memcmp(&primary,dyn,sizeof primary) && oso_clones->vars.data[516]);
    GAM_g_ulEngineTrameNumber++;
    use(1,1.5f,1);
    use(1,0,0);
    puts("PASS T97 pose, native gate loop x8, C10/Ultra/d14, P277/276/275/250/260, +0.025 stream term, no P1 write");
    column(0);
    column(1);
    /* A real ZDD1 point in #33's far corner still fails I6's F7 < d10.x. */
    pos[1]=(MTH3D_tdstVector){-83,212,20};
    assert(fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(fans+3,0,1,actors+1));
    assert(run(fans+3,enter)==-1);
    use(1,0,0);
    pos[1]=pos[0];
    oso_clones[2].vars.data[519]=oso_clones[3].vars.data[519]=15;
    pos[2]=pos[1];pos[2].xZ=pos[5].xZ+20;
    pos[3]=pos[6];
    oso_clones[5].intel->p_stCurrentComport=wind+5;
    assert(run(fans,leave)==-1 && run(fans,apply)==-1 && run(fans+1,enter)==-1);
    use(3,1,1);use(2,1.5f,12.47f/20);use(1,1.5f,1);
    oso_clones[5].intel->p_stCurrentComport=wind+1;
    active=9;
    for (i=0;i<8;i++) {
        const float *b=boxes[i];
        pos[3]=(MTH3D_tdstVector){b[0]+b[3]+7,b[1]+b[4]+7,b[2]+b[5]+1};
        GAM_g_ulEngineTrameNumber++;
        assert(run(fans+i,enter)==-1);
        use(3,b[9],1);
    }
    puts("PASS simultaneous P2/P3/P4, private falloff, I6, sparse P4 in all eight volumes");
    active=3;
    oso_clones->vars.data[519]=15;
    assert(!run(ctrl,gate) && !run(fans,enter));
    use(1,1.5f,1);
    oso_clones->vars.data[519]=0;
    active=1;assert(!run(fans,enter));active=3;
#define REJECT(change,undo) do { GAM_g_ulEngineTrameNumber++; change; run(fans,enter); undo; use(1,0,0); } while (0)
    REJECT(fresh=2,fresh=0);
    REJECT(dead=2,dead=0);
    REJECT(oso_new_deaths=2,oso_new_deaths=0);
    REJECT(st[1].ucHitPoints=0,st[1].ucHitPoints=10);
    REJECT(st[1].ulCustomBits=GAM_C_CustBitNoMechanic,st[1].ulCustomBits=0);
    REJECT(actors[1].ulTypeOfLinkedObject=0,actors[1].ulTypeOfLinkedObject=HIE_C_ulActor);
    REJECT(st[1].h_SuperObject=actors,st[1].h_SuperObject=actors+1);
    REJECT(obj[1].dyn=dyn,obj[1].dyn=dyn+1);
    REJECT(obj[1].h_Brain=obj->h_Brain,obj[1].h_Brain=&oso_clones[1].brain);
    REJECT(oso_clones[1].tables->p_stEntry=oso_clones->entries[0],
           oso_clones[1].tables->p_stEntry=oso_clones[1].entries[0]);
    REJECT(leases[1]=leases[0],leases[1]=2);
    REJECT(owners[1]=owners[0],owners[1]=2);
    REJECT(connections[1]=0,connections[1]=8);
    REJECT(st[5].ucMiscFlags|=128,st[5].ucMiscFlags=4);
    REJECT(st[5].ucMiscFlags=0,st[5].ucMiscFlags=4);
    REJECT(st[5].ulCustomBits|=GAM_C_CustBitNoAI,st[5].ulCustomBits=GAM_C_CustBitNoAIWhenTooFar);
    REJECT(st[4].ulCustomBits=0,st[4].ulCustomBits=GAM_C_CustBitAIUser1);
    REJECT(st[5].otObjectFamilyType++,st[5].otObjectFamilyType--);
    REJECT(fan[98]=2,fan[98]=3);
    REJECT(fan[24]^=1,fan[24]^=1);
    REJECT(fan[55]^=1,fan[55]^=1);
    REJECT(fan[71]^=1,fan[71]^=1);
    REJECT(oso_clones[5].tables->ucNbEntriesUsed=1,oso_clones[5].tables->ucNbEntriesUsed=0);
    REJECT(DNM_M_pDynamicsGetStreamSpeed(dyn+1)->xX=1,DNM_M_pDynamicsGetStreamSpeed(dyn+1)->xX=0);
    REJECT(apply[97].uParam.p_stEngObjValue=obj+2,apply[97].uParam.p_stEngObjValue=obj);
    REJECT(enter[4].uParam.lValue=2,enter[4].uParam.lValue=1);
    REJECT(p2[519]=14,p2[519]=15);
    st[1].ulCustomBits=GAM_C_CustBitAIUser1;
    REJECT(pos[1].xZ+=40,pos[1].xZ-=40);
    REJECT(g_ucIsInMacro=1,g_ucIsInMacro=0);
    REJECT(ucIsInSchedule=1,ucIsInSchedule=0);
#define REVOKE(change,undo) do { GAM_g_ulEngineTrameNumber++; assert(run(fans,enter)==-1); \
    assert(oso_vent_grants[1].hero.so); change; use(1,0,0); undo; } while (0)
    REVOKE(leases[1]^=1ull<<48,leases[1]=2);
    REVOKE(owners[1]++,owners[1]--);
    REVOKE(connections[1]++,connections[1]--);
    REVOKE(active=1,active=3);
    REVOKE(scene=1,scene=0);
    REVOKE(paused=1,paused=0);
    REVOKE(engine.lSubMapNumber++,engine.lSubMapNumber--);
    REVOKE(GAM_g_ulEngineTrameNumber+=2,(void)0);
    REVOKE(pos[1].xX+=30,pos[1].xX-=30);
    REVOKE(st[5].ucMiscFlags=0,st[5].ucMiscFlags=4);
    REVOKE(p2[519]=0,p2[519]=15);
    REVOKE(oso_vent_reset(),(void)0);
    oso_vent_begin();
    assert(run(fans,enter)==-1);
    oso_vent_stage(actors+1,1);assert(!p2[516]);
    oso_vent_stage(actors+1,2);assert(p2[516]);
    connections[1]++;
    oso_vent_stage(actors+1,3);
    assert(!DNM_M_bDynamicsIsStream(dyn+1));
    GAM_g_ulEngineTrameNumber++;
    assert(run(fans,enter)==-1);
    oso_vent_stage(actors+1,1);
    oso_vent_stage(actors+1,2);
    GAM_g_ulEngineTrameNumber++;
    oso_vent_stage(actors+1,3);
    assert(!DNM_M_bDynamicsIsStream(dyn+1));
    assert(run(fans,enter)==-1);
    p2[519]=0;
    assert(!run(ctrl,gate));
    {
        Param result;
        fn_p_stIntelligenceEvalTreeEngine(ctrl,gate,&result);
        assert(deactivations==8 && !st[4].ulCustomBits && !AI_g_iNumLoop);
    }
    p2[519]=15;
    use(1,0,0);
    puts("PASS F7 corner veto, skipped mechanics, native gate close x8, pending grant cancelled");
    oso_vent_end();
    puts("PASS P1 native priority and solo, bad identities/scripts/links, revocation including high lease bits and socket rotation");
    crosswind();
    return 0;
}
