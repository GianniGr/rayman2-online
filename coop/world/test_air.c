/* x86 only. world.air_profiles.verify(src,scratch) generates the two
 * includes from private installed hooks and local retail data. Model the
 * surrounding actor table, time, AI operators, audio and combat sinks. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAYMAN2_REGRESS
#define C_AlwaysObjectType 65536
#define GAM_C_Always 16
#define E_EM_ModePlaying 1
enum {E_ti_KeyWord=0,E_ti_Function=3,E_ti_Procedure=4,E_ti_EndTree=8,E_ti_Real=13,
      E_ti_PersoRef=23,E_ti_ComportRef=28,E_ti_SoundEventRef=30};
enum {eKeyWord_If,eKeyWord_IfNot,eKeyWord_If2,eKeyWord_If4,eKeyWord_If8,eKeyWord_If16,eKeyWord_Else=9};
enum tdeFuncId_ {eFunc_LitPointsDair=102,eFunc_LitPointsDairMax,eFunc_AjouteEtLitPointsDair,
    eFunc_AjouteEtLitPointsDairMax,eFunc_EnleveEtLitPointsDair,eFunc_EnleveEtLitPointsDairMax};
enum tdeProcedureId_ {eProc_SetColliderType=232,eProc_SetColliderVector,eProc_SetColliderReal,
    eProc_FixePointsDair=378,eProc_FixePointsDairMax,eProc_InitPointsDair,eProc_InitPointsDairMax,
    eProc_AjoutePointsDair,eProc_AjoutePointsDairMax,eProc_EnlevePointsDair,eProc_EnlevePointsDairMax};
typedef struct tdstEngineObject_ tdstEngineObject;
typedef struct { tdstEngineObject *obj; } HIE_tdstSuperObject;
typedef HIE_tdstSuperObject SO;
typedef struct { long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
                 unsigned ucMiscFlags,ucHitPoints; SO *self; } Std,*MS_tdxHandleToStandardGame;
typedef struct { int dummy; } AI_tdstComport;
typedef struct { union { unsigned bits; long lValue; float xValue; short wValue; char cValue;
    tdstEngineObject *p_stEngObjValue; AI_tdstComport *pComport; } uParam;
    unsigned short uwNodeToSkip; unsigned char ucDepth,eType; } Node,AI_tdstNodeInterpret,AI_tdstGetSetParam;
typedef struct { AI_tdstComport table[46],*p_stCurrentComport; Node *rules[19]; unsigned count; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ulSize,ucNbDsgVar; AI_tdstDsgVarInfo *p_stDsgVarInfo; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; unsigned char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstDsgMem *p_stDsgMem; AI_tdstIntelligence *p_stIntelligence; } AI_tdstMind;
typedef struct { unsigned priority,type; float real; } Coll;
struct tdstEngineObject_ { Std *h_StandardGame; Coll *h_CollSet; AI_tdstMind *mind; };
static SO so[6],*gens[]={so,so,so},*gp_stDynamicWorld=so+4,*ultra;
static SO *oso_running_pickup,*oso_pickup_owner;
static uint64_t allocation=0x100000077ull;
uint64_t oso_air_serial(unsigned long rank,void *actor) { return actor==so+5 ? allocation : 0; }
static struct { SO *g_hMainActor; int eEngineMode; char *szLevelName; } g_stEngineStructure={so,1,"Whale_05"};
static struct { unsigned ulMaxNumberOfAlways; SO *d_stAlwaysSuperObject,**d_hAlwaysGenerator; }
    g_stAlways={3,so+1,gens};
static AI_tdstIntelligence ai[6],*g_p_stIntelligence;
static AI_tdstDsgVarInfo fields[2][115];
static AI_tdstDsgVar schemas[]={{523,115,fields[0]},{165,58,fields[1]}},*vars[]={schemas,schemas+1};
static AI_tdstDsgMem mem[6];
static AI_tdstMind minds[6];
static Std st[6];
static Coll col[6];
static tdstEngineObject obj[6];
static unsigned char data[6][523];
static unsigned long owners[]={31,32,33,34},GAM_g_ulEngineTrameNumber,oso_sim;
static uint64_t leases[]={1,0x100000001ull,3,4};
static unsigned active=3,fresh,dead,client,selected=2,revoke,deny,wrong,world_gate,sound[4];
static unsigned char g_ucNRule,g_ucIsInMacro,ucIsInSchedule,g_ucNewActionReturn,
    g_ucUseDefaultActionReturn,AI_g_ucProcedureActionReturn,gcGlobAleat;
static float AI_AIR_xPoints,AI_AIR_xPointsMax,dt;
static const char *model="MIC_LumsBulle";
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return leases[seat-1]; }
static SO *oso_player_actor(unsigned seat) { return (active&(1u<<(seat-1))) ? so+seat-1 : NULL; }
static int oso_mushroom_live(unsigned seat,SO *hero)
{
    return owners[seat-1] && leases[seat-1] && hero->obj->h_StandardGame->ucHitPoints &&
           !((fresh|dead)&(1u<<(seat-1)));
}
static void oso_type_label(char *label,long index,int type) { strcpy(label,model); }
static AI_tdstComport *oso_mushroom_table(AI_tdstIntelligence *a,unsigned n) { return a ? a->table : NULL; }
static AI_tdstMind *oso_mushroom_mind(tdstEngineObject *o) { return o ? o->mind : NULL; }
static int oso_mushroom_private(tdstEngineObject *o,tdstEngineObject *b) { return o->mind!=b->mind; }
static Std *oso_std(SO *s) { return s ? s->obj->h_StandardGame : NULL; }
static Node *fn_p_stIntelligenceEvalTreeEngine(SO *,Node *,Node *);
static Node *fn_p_stEvalTree(SO *,Node *,Node *);
static Node *g_p_stTreeMacro;
static int oso_death_source(SO *hero,int placement)
{
    return placement && hero==so+1 && g_p_stTreeMacro==ai[1].rules[0]+27;
}
#define AI_M_GetRules(a) ((a)->rules)
#define AI_M_GetNbRules(a) ((a)->count)
#define AI_M_GetNodeInterpret(p) (p)
#define AI_M_GetRuleN(a,n) ((a)->rules[n])
#define HIE_fn_hGetSuperObjectObject(p) ((p)->obj)
#define oso_seat() client
#define fn_xCollSetGetColliderReal(c,i) (((Coll *)(c))->real)
#define fn_ucCollSetGetColliderType(c) (((Coll *)(c))->type)
#define fn_ucCollSetGetColliderPriority(c) (((Coll *)(c))->priority)
/* The isolated air fixture has no Mine director. */
void oso_mine_loss_sub(void *a,void *b,void *n,unsigned amount,unsigned prior) {}
#include "oso_air.h"
#include "air_nodes.inc"

typedef float MTH_tdxReal;
#define MTH_C_ONE 1.f
#define MTH_C_MinusONE -1.f
#define MTH_C_ZERO 0.f
#define MTH_M_xAdd(x,y) ((x)+(y))
#define MTH_M_xMul(x,y) ((x)*(y))
#define MTH_M_bGreater(x,y) ((x)>(y))
#define MTH_M_bLess(x,y) ((x)<(y))
#define MTH_M_bLessZero(x) ((x)<0)
#define M_eKeyWordIdInterpret(n) ((n)->uParam.lValue)
#define M_eProcedureIdInterpret M_eKeyWordIdInterpret
#define M_eFuncIdInterpret M_eKeyWordIdInterpret
#define M_GetSetParam_lValue M_eKeyWordIdInterpret
#define M_ReturnParam_lValue M_eKeyWordIdInterpret
#define M_GetSetParam_xValue(n) ((n)->uParam.xValue)
#define M_ReturnParam_xValue M_GetSetParam_xValue
#define AI_AIR_xReadReal(n) ((n)->eType==8 ? (n)->uParam.xValue : (float)(n)->uParam.lValue)
#define M_DepthInterpret(n) ((n)->ucDepth)
#define M_GetTypeInterpret(n) ((n)->eType)
#define M_IsTheEndOfTree(n) ((n)->eType==8)
#define M_NodeToSkip(n) ((n)->uwNodeToSkip)
#define M_Full_GetSetParam_ActionReturn(p,v) ((void)0)
#define M_EvalNextParameter(v) (p_stTree=fn_p_stEvalTree(p_SuperObjPerso,p_stTree,v))
#define fn_vGetUltraOperatorPerso(a,b,c) (*(c)=wrong ? so : ultra)
#define M_GetMSHandle(p,k) ((p)->obj->h_CollSet)
#define fn_vCollSetSetColliderPriority(c,v) (((Coll *)c)->priority=v)
#define fn_vCollSetSetColliderReal(c,i,v) (((Coll *)c)->real=v)
#define fn_vCollSetSetColliderType(c,v) (((Coll *)c)->type=v)
#define fn_vCollSetSetColliderVector(...) assert(0)
#define oso_rebound_field(...) ((void)oso_previous)
#define oso_charge_stale_write(...) 0
#define oso_charge_field(...) ((void)0)
#define oso_rhop_type(...) ((void)0)
#define oso_ai_observe(...) ((void)0)
#define oso_impact_field(...) ((void)0)
#define oso_impact_write(...) (!deny)
static void *oso_cask_running;
#define oso_cask_collider(...) (assert(0),0)
#define M_GetSuperObject(o) ((o)->h_StandardGame->self)
#define oso_combat_begin(...) (deny ? -1 : 0)
#define oso_operand_end(a,b,v,x) (x)
#define oso_combat_end(...) ((void)0)
#define oso_ri_event(...) ((void)0)
#define fn_ucStandardGameGetHitPoints(s) ((unsigned char)(s)->ucHitPoints)
#define fn_vStandardGameSetHitPoints(s,x) ((s)->ucHitPoints=(x))
#include "air_native.inc"

static void store(void *p,float x) { memcpy(p,&x,4); }
static float load(void *p) { float x; memcpy(&x,p,4); return x; }
static float value(Node n) { return AI_AIR_xReadReal(&n); }
static Node *fn_p_stEvalTree(SO *actor,Node *n,Node *out)
{
    Node a,b;
    int op=n->uParam.lValue;
    Node *next=n+1;
    *out=(Node){0};
    switch (n->eType) {
    case 0:
        if (op==9) return fn_p_stSkipThenElseParameter(n,n);
        return fn_p_stIfKeyWord(actor,next,out);
    case 1:
        if (op==68) {
            out->uParam.lValue=next->uParam.p_stEngObjValue->mind->p_stIntelligence->p_stCurrentComport==
                next[1].uParam.pComport;
            return next+2;
        }
        next=fn_p_stEvalTree(actor,next,&a);
        next=fn_p_stEvalTree(actor,next,&b);
        switch (op) {
        case 0: out->uParam.lValue=value(a) && value(b); break;
        case 1: out->uParam.lValue=value(a) || value(b); break;
        case 4: out->uParam.lValue=value(a)==value(b); break;
        case 5: out->uParam.lValue=value(a)!=value(b); break;
        case 6: out->uParam.lValue=value(a)<value(b); break;
        case 7: out->uParam.lValue=value(a)>value(b); break;
        case 8: out->uParam.lValue=value(a)<=value(b); break;
        case 9: out->uParam.lValue=value(a)>=value(b); break;
        case 48: out->uParam.lValue=oso_sim>=value(a)+value(b); break;
        default: assert(0);
        }
        return next;
    case 2:
        if (op==24) {
            ultra=next->uParam.p_stEngObjValue->h_StandardGame->self;
            return fn_p_stEvalTree(actor,next+1,out);
        }
        if (op==12) {
            out->eType=8;
            out->uParam.xValue=next[1].uParam.lValue==60 ? (float)world_gate :
                load(next->uParam.p_stEngObjValue->mind->p_stDsgMem->p_cDsgMemBuffer+412);
            return next+2;
        }
        if (op==11) {
            int id=next->uParam.lValue;
            next=fn_p_stEvalTree(actor,next+1,&b);
            if (id==22) memcpy(data[4]+52,&b.uParam.lValue,4);
            else data[4][fields[1][id].ulOffsetInDsgMem]=(unsigned char)b.uParam.lValue;
            return next;
        }
        assert(op==2);
        next=fn_p_stEvalTree(actor,next,&a);
        next=fn_p_stEvalTree(actor,next,&b);
        out->eType=8; out->uParam.xValue=value(a)*value(b);
        return next;
    case 3:
        if (op>=102 && op<=107) return fn_p_stCode4PointsDair(actor,next,out);
        if (op==60) out->uParam.lValue=oso_sim;
        else if (op==62) { out->eType=8; out->uParam.xValue=dt; }
        else if (op==205) out->uParam.lValue=ultra->obj->h_CollSet->type;
        else if (op==19) {
            assert(next->uParam.lValue==207 && !next[1].uParam.lValue);
            out->uParam.lValue=(long)actor->obj->h_CollSet->real;
            return next+2;
        } else assert(0);
        return next;
    case 4:
        if (op==382) return fn_p_stCode4AirPointsProcedures(actor,next);
        if (op==115) { sound[ultra-so]++; return next+1; }
        assert(op==234 || op==232);
        return fn_p_stCollideCommunicationProc(actor,next);
    case 11:
        if (op==14) { out->eType=8; out->uParam.xValue=load(data[4]+24); }
        else if (op==22) memcpy(&out->uParam.lValue,data[4]+52,4);
        else out->uParam.lValue=data[4][fields[1][op].ulOffsetInDsgMem];
        return next;
    case 12: out->uParam.lValue=op; return next;
    case 13: out->eType=8; out->uParam.xValue=n->uParam.xValue; return next;
    default: assert(0); return NULL;
    }
}

/* PC air programs only. Skip unrelated primary HUD/control work. Use
 * installed native If/skip routines, instruction cursors and air handlers. */
static Node *fn_p_stIntelligenceEvalTreeEngine(SO *actor,Node *n,Node *value)
{
    if (actor==so+5) {
        unsigned offset=n==lum131 ? 131 : n==lum163 ? 163 : n==lum196 ? 196 : 6;
        oso_running_pickup=actor; oso_pickup_owner=so+selected-1;
        oso_air_main(actor,n+3,obj+selected-1);
        if (revoke==1) leases[selected-1]+=0x100000000ull;
        if (revoke==2) allocation+=0x100000000ull;
        if (revoke==3) oso_pickup_owner=so;
        return fn_p_stCode4AirPointsProcedures(actor,n+offset+1);
    }
    if (n==first) n+=118;
    while (n && n->eType!=8 && n!=first+201 && n!=warning+20 && n!=warning+46) {
        if (oso_air_icon==actor && !(n=oso_air_step(n))) break;
        if (n==first+201) break;
        n=fn_p_stEvalTree(actor,n,value);
    }
    return n;
}

static void rule(unsigned index,unsigned number,Node *tree)
{
    Node result;
    g_p_stIntelligence=ai+index; g_ucNRule=(unsigned char)number;
    ai[index].rules[number-1]=tree;
    oso_air_rule(so+index,ai+index,tree,&result);
    assert(!oso_air_run && !oso_air_icon);
}
static void tick(unsigned elapsed)
{
    dt=(float)elapsed; oso_sim+=elapsed; ++GAM_g_ulEngineTrameNumber;
    rule(4,1,first);
}
static float read_air(unsigned i)
{
    float p,m;
    assert(oso_air_read(i+1,owners[i],leases[i],&p,&m) && m==300);
    return p;
}
static void relocate(Node *tree)
{
    unsigned i;
    for (i=0;tree[i].eType!=8;++i) {
        if (tree[i].eType==23 && tree[i].uParam.bits==0x1a22d0) tree[i].uParam.p_stEngObjValue=obj;
        if (tree[i].eType==28) tree[i].uParam.pComport=ai[0].table+43;
    }
}
static void prepare(void)
{
    unsigned i;
    _putenv("OSO_DIR=."); _putenv("OSO_PLAYERS=4"); _putenv("OSO_AIR_LOG=air.log");
    remove("air.log");
    for (i=0;i<6;++i) {
        so[i].obj=obj+i;
        st[i]=(Std){i && i!=4 ? 65535+i : i,0,0,i && i!=4 ? GAM_C_Always : 0,12,so+i};
        obj[i]=(tdstEngineObject){st+i,col+i,minds+i};
        minds[i]=(AI_tdstMind){mem+i,ai+i};
        mem[i]=(AI_tdstDsgMem){vars+(i==4),data[i]};
        ai[i].p_stCurrentComport=ai[i].table+1;
        ai[i].count=19;
    }
    st[4].otObjectFamilyType=st[4].otObjectModelType=4;
    st[5].otObjectFamilyType=9;
    fields[0][91]=(AI_tdstDsgVarInfo){412,7}; fields[0][68]=(AI_tdstDsgVarInfo){324,5};
    fields[1][14]=(AI_tdstDsgVarInfo){24,7}; fields[1][22]=(AI_tdstDsgVarInfo){52,5};
    fields[1][33].ulOffsetInDsgMem=154; fields[1][42].ulOffsetInDsgMem=145; fields[1][43].ulOffsetInDsgMem=144;
    store(data[4]+24,0.012f);
    relocate(first); relocate(warning);
    g_p_stIntelligence=ai+4; g_ucNRule=1; ai[4].rules[0]=init;
    fn_p_stCode4AirPointsProcedures(so+4,init+10);
    fn_p_stCode4AirPointsProcedures(so+4,init+12);
    assert(oso_air_ready==3 && AI_AIR_xPoints==300 && AI_AIR_xPointsMax==300);
}

int main(void)
{
    Node out,copy[99];
    float p,m;
    assert(sizeof(Node)==8 && sizeof(void *)==4);
    prepare();
    assert(!oso_air_read(2,32,leases[1],&p,&m));
    assert(oso_air_fragment(copy,first,1,obj));
    first[143].uParam.bits=56;
    assert(!oso_air_fragment(copy,first,1,obj));
    first[143].uParam.bits=55;
    store(data[1]+412,.55f); store(data[0]+412,.5499f);
    tick(5000);
    assert(read_air(1)==240 && read_air(0)==300 && !data[4][154]);
    fn_p_stCode4PointsDair(so+4,hud+14,&out);
    assert(value(out)==300);
    world_gate=1; tick(1000); world_gate=0;
    ai[1].p_stCurrentComport=ai[0].table+43; tick(1000); ai[1].p_stCurrentComport=ai[1].table;
    assert(read_air(1)==240);
    store(data[1]+412,0); tick(40); assert(read_air(1)==260 && sound[1]==2);
    memset(sound,0,sizeof sound);
    store(data[1]+412,1); active=7; store(data[2]+412,1); tick(10000);
    assert(read_air(1)==140 && read_air(2)==180);
    revoke=2; rule(5,2,Whale_05); revoke=3; rule(5,2,Whale_05); revoke=0;
    assert(read_air(1)==140 && read_air(0)==300);
    rule(5,2,Whale_05); assert(read_air(1)==190 && read_air(2)==180 && read_air(0)==300);
    ++allocation; selected=3; rule(5,2,Whale_10); assert(read_air(2)==230 && read_air(1)==190);
    model="Alw_Lums_Model"; rule(5,1,lum131); assert(read_air(2)==280);
    model="CHR_lums_basic"; rule(5,1,lum163); assert(read_air(2)==300);
    selected=2; rule(5,1,lum196); assert(read_air(1)==240);
    model="MIC_LumsBulle";
    puts("PASS native debit, gate, surface, two swimmers, bubble and other P382, clamp, P1 HUD");
    tick(17000); assert(read_air(1)==36 && read_air(2)==96);
    rule(4,5,warning);
    assert(sound[1]==1 && !sound[2] && !data[4][144] && !data[4][154]);
    tick(3001);
    assert(read_air(1)==0 && col[1].priority==255 && col[1].type==55 && col[1].real==3);
    assert(!col[0].priority && !col[2].priority && st[0].ucHitPoints==12 && st[1].ucHitPoints==12);
    g_p_stIntelligence=ai+1; ai[1].p_stCurrentComport=ai[1].table+14; ai[1].rules[0]=damage;
    memcpy(data[1]+324,&col[1].type,4);
    st[1].ucHitPoints=3; deny=1;
    fn_p_stSubHitPoints(so+1,damage+77,obj+1); assert(st[1].ucHitPoints==3);
    deny=0; fn_p_stSubHitPoints(so+1,damage+77,obj+1);
    assert(!st[1].ucHitPoints && st[0].ucHitPoints==12 && st[2].ucHitPoints==12);
    assert(oso_air_rows[1].zero55);
    ai[1].p_stCurrentComport=ai[1].table+44; ai[1].rules[0]=dying; g_p_stTreeMacro=dying+27;
    oso_air_mark(1,so+1,1); oso_air_mark(1,so+1,1);
    assert(!oso_air_rows[1].zero55);
    col[1]=(Coll){0}; tick(100); assert(!col[1].priority);
    st[1].ucHitPoints=12; dead=2; rule(5,2,Whale_05); tick(10);
    assert(!oso_air_read(2,32,leases[1],&p,&m) && AI_AIR_xPoints==300);
    dead=0; assert(read_air(1)==0);
    wrong=1; tick(100); wrong=0; assert(!col[0].priority && !col[1].priority);
    deny=1; tick(100); deny=0; assert(!col[1].priority);
    rule(5,2,Whale_05); assert(read_air(1)==50);
    puts("PASS low latch, collider target/impact denial, accepted native self P5, zero and dead exclusion");
    store(data[0]+412,1); tick(1000); assert(read_air(0)==288 && AI_AIR_xPoints==288 && read_air(1)==38);
    revoke=1; rule(5,2,Whale_05); revoke=0;
    assert(!oso_air_read(2,32,leases[1],&p,&m) && oso_air_rows[1].points==38 && read_air(0)==288);
    fresh=2; tick(1000); assert(!oso_air_read(2,32,leases[1],&p,&m));
    fresh=0; tick(1000); assert(read_air(1)==288 && read_air(0)==264);
    owners[1]=80; assert(!oso_air_read(2,32,leases[1],&p,&m));
    tick(2000); assert(read_air(1)==276);
    {
        SO controller;
        Std global={2,2,2};
        tdstEngineObject control={&global};
        controller.obj=&control;
        g_ucNRule=7;
        fn_p_stCode4AirPointsProcedures(&controller,world+44);
        fn_p_stCode4AirPointsProcedures(&controller,world+46);
        assert(read_air(0)==300 && read_air(1)==276);
    }
    active=6; tick(1000); assert(read_air(1)==264 && AI_AIR_xPoints==300);
    obj[1].h_CollSet=col; tick(1000); obj[1].h_CollSet=col+1; assert(read_air(1)==264);
    client=1; assert(!oso_air_read(2,80,leases[1],&p,&m));
    client=0; oso_air_reset(); assert(!oso_air_read(2,80,leases[1],&p,&m));
    puts("PASS P1 native swim, sparse roster, replacement owner, high lease bits, private collider, reset");
    return 0;
}
