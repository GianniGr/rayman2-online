/* Standalone MSVC x86: python -B -m world.collapse_profiles --fixture.
 * The generated includes use the local retail inputs, kit and base.tar.
 * Mock the world, command effects and action slot, not the recipient,
 * If/Else dispatcher, elapsed test, Wait deadline or interpreter loop. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1, C_AlwaysObjectType=65536,
       HIE_C_ulActor=2, E_EM_ModePlaying=1, E_ti_KeyWord=0, E_vt_Perso=9 };
enum { eKeyWord_If,eKeyWord_IfNot,eKeyWord_If2,eKeyWord_If4,eKeyWord_If8,eKeyWord_If16,
       eKeyWord_Else=9 };
typedef struct Super HIE_tdstSuperObject;
typedef struct Engine tdstEngineObject;
typedef struct AI_tdstComport AI_tdstComport;
typedef union {
    uint32_t ulValue;
    long lValue;
    tdstEngineObject *p_stEngObjValue;
    AI_tdstComport *pComport;
} Param;
typedef struct { Param uParam; unsigned short uwNodeToSkip; unsigned char ucDepth,eType; } AI_tdstNodeInterpret;
typedef AI_tdstNodeInterpret Node;
typedef struct { Param uParam; int type; } AI_tdstGetSetParam;
typedef AI_tdstGetSetParam Value;
typedef struct { Node *p_stNodeInterpret; } Rule;
struct AI_tdstComport { Rule *p_stRules; unsigned ucNbRules; };
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport;
    Node *schedule;
} AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } Field;
typedef struct { Field *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    void *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
struct Engine { Brain *h_Brain; HIE_tdstSuperObject *so; };
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType,ucMiscFlags,ucHitPointsMax,ucHitPoints,platform;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { HIE_tdstSuperObject *link; int complex; } DNM_tdstDynamics;
struct Super {
    int ulTypeOfLinkedObject,superimposed,terminal;
    void *hGlobalMatrix;
    HIE_tdstSuperObject *hFatherDyn;
    tdstEngineObject obj;
    Std st;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai,reflex;
    AI_tdstDsgMem mem;
    DNM_tdstDynamics dyn;
    char vars[523];
    long d[60];
    int detach,intel,resp,reads,sounds;
};
typedef HIE_tdstSuperObject SO;
static SO world,pad,other,h[4],*bound[4],*gp_stDynamicWorld=&world;
static struct {
    SO *g_hMainActor;
    const char *szLevelName;
    int eEngineMode;
    struct { unsigned long ulCurrentTimerCount; } stEngineTimer;
} g_stEngineStructure;
static unsigned long GAM_g_ulEngineTrameNumber,owners[4];
static uint64_t leases[4];
static unsigned live,dead,oso_new_deaths,fresh;
static int client,g_ucIsInMacro,g_ucNRule,ucIsInSchedule,gcGlobAleat;
static AI_tdstIntelligence *g_p_stIntelligence;
static const char *label;
static Node *waiting;
static long deadline;
static int waitStarts;
static SO *oso_player_actor(unsigned s) { return bound[s-1]; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static uint64_t oso_actor_generation(unsigned s) { return leases[s-1]; }
static Std *oso_std(SO *a) { return a ? &a->st : NULL; }
static unsigned oso_dead_mask(void) { return dead; }
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_combat_roster(void) { return live; }
static int oso_hero_terminal(SO *a) { return a->terminal; }
static unsigned oso_fresh_clones(void) { return fresh; }
static int oso_seat(void) { return client; }
static DNM_tdstDynamics *oso_life_dyn(SO *a) { return &a->dyn; }
static int fn_ucStandardGameGetPlatFormType(Std *s) { return s->platform; }
static void oso_type_label(char *s,long id,int model) { assert(id==pad.st.otObjectModelType && model); strcpy(s,label); }
#define HIE_fn_hGetSuperObjectObject(a) (&(a)->obj)
#define HIE_fn_SO_bIsSuperimposed(a) ((a)->superimposed)
#define DNM_M_bDynamicsIsComplexSize(d) ((d)->complex)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->link)
#define M_GetSetParam_p_stEngineObjValue(v) ((v)->uParam.p_stEngObjValue)
#define M_GetSetParam_Type(v) ((v)->type)
#define M_GetSetParam_lValue(v) ((v)->uParam.lValue)
#define M_Full_GetSetParam_ActionReturn(v,x) (M_GetSetParam_lValue(v)=(x))
#define M_Full_GetSetParam_Integer(v,x) (M_GetSetParam_lValue(v)=(x))
#define M_eKeyWordIdInterpret(n) ((n)->uParam.lValue)
#define M_DepthInterpret(n) ((n)->ucDepth)
#define M_NodeToSkip(n) ((n)->uwNodeToSkip)
#define M_GetTypeInterpret(n) ((n)->eType)
#define M_IsTheEndOfTree(n) ((n)->eType==8)
#define M_EvalNextParameter(v) p_stTree=fn_p_stEvalTree(p_SuperObjPerso,p_stTree,v)
#define M_TestActionReturn(x,bit) ((x)&(bit))
#define AI_M_GetCurrentSchedule(ai) ((ai)->schedule)
#define AI_g_ulCurrentTimerCount g_stEngineStructure.stEngineTimer.ulCurrentTimerCount
#define fn_ucGetActionReturn(v,n,d) ((unsigned char)M_GetSetParam_lValue(v))
#define fn_vUnuseCurrentActionTableEntry(ai) (waiting=NULL)
#define fn_vUnuseAllRulesWhichHaveGreaterNumRule(ai,n) ((void)0)
#define fn_lGetActionParamlValue(i,a) deadline
#define fn_vSetActionParamlValue(i,a,x) (deadline=(long)(x))
static Node *fn_p_stDefaultActionInit(SO *a,Node *arg)
{
    assert(a==&pad && arg->eType==12);
    ++waitStarts;
    deadline=arg->uParam.lValue;
    return arg+1;
}
static struct { Node *(*p_fn_p_stEvalTypePtr)(SO *,Node *,Value *); } a_stTypeTable[40];
struct OsoCollapseRun;
extern struct OsoCollapseRun *oso_collapse_running;
Node *oso_collapse_node(SO *,Node *,Value *);
Node *fn_p_stEvalTree(SO *,Node *,Value *);
static Node *fn_p_stEvalOperator(SO *,Node *,Value *);
#include "collapse_native.inc"
#include "oso_collapse.h"

AI_tdstNodeInterpret *oso_air_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
    AI_tdstNodeInterpret *cursor,AI_tdstGetSetParam *value)
{
    (void)ai;
    return fn_p_stIntelligenceEvalTreeEngine(actor,cursor,value);
}

static const struct { int mode,kind,intel,rule,length; Node tree[182]; } retail[]={
#include "collapse_retail.inc"
};
static AI_tdstComport actions[46],responses[16],table[9];
static AI_tdstComport rumbleReflex[2];
static AI_tdstScriptAI rumbleTable={rumbleReflex,2},*rumblePtr=&rumbleTable;
static int mode;
static AI_tdstScriptAI acts={actions,46},refs={responses,16},platform={table,0},
    *actPtr=&acts,*refPtr=&refs,*platPtr=&platform;
static Field fields[9];
static AI_tdstDsgVar schema={NULL,523,115},board={fields,30,9},*heroSchema=&schema,*padSchema=&board;
static Rule rules[5];
static Node tree[182];
static int ident,events,itemBits,collapse,changed,tests,veto,expire,gen,positionReads;
static int ownerOfItem,itemValid,attempts;
static const OsoCollapsePlatform *profile;

static void support(int i,SO *a) { h[i].hFatherDyn=h[i].dyn.link=a; }
static SO *subject(Node *n)
{
    Value v={0};
    assert(fn_p_stEvalTree(&pad,n,&v)==n+1 && v.type==E_vt_Perso);
    return v.uParam.p_stEngObjValue->so;
}

static Node *fn_p_stEvalOperator(SO *a,Node *n,Value *v)
{
    long id=n->uParam.lValue;
    Node *next=fn_p_stSkipThisArgument(n);
    SO *who;
    assert(a==&pad);
    v->uParam.lValue=0;
    if (id==24) {
        if (n[1].eType==11) {
            assert(n[1].uParam.lValue==5 && n[2].uParam.lValue==174);
            itemBits|=1<<pad.d[5];
        } else {
            who=subject(n+1);
            if (n[2].eType==1) {
                assert(n[2].uParam.lValue==104);
                ++tests;
                /* Native complex mechanics test alone accepts stale dynamics. */
                v->uParam.lValue=!veto && who->dyn.link==a;
                if (expire==6) { support(1,&other); support(2,&pad); }
            } else if (n[2].uParam.lValue==302) {
                ++who->detach;
                who->hFatherDyn=&world;
                who->dyn.link=NULL;
                if (expire) {
                    if (expire==1) leases[1]^=UINT64_C(1)<<40;
                    if (expire==2) ++owners[1];
                    if (expire==3) dead|=2;
                    if (expire==4) bound[1]=NULL;
                    if (expire==5) ++GAM_g_ulEngineTrameNumber;
                    support(2,&pad);
                }
            } else {
                assert(n[2].uParam.lValue==115);
                ++who->sounds;
            }
        }
    } else if (id==12) {
        who=subject(n+1);
        assert(n[2].uParam.lValue==59);
        ++who->reads;
        v->uParam.lValue=who->d[59];
        if (expire==7) ++owners[1];
    } else if (id==11 && n[1].eType==2) {
        who=subject(n+2);
        who->d[n[3].uParam.lValue]=n[4].eType==16 ? n[7].uParam.lValue : n[4].uParam.lValue;
    } else if (id==11 && n[1].eType==11) {
        if (n[2].eType==3 && n[2].uParam.lValue==60) pad.d[n[1].uParam.lValue]=AI_g_ulCurrentTimerCount;
        if (n[2].eType==3 && n[2].uParam.lValue==66) {
            assert(subject(n+3)==&other);
            ++gen;
        }
        if (n[1].uParam.lValue==5) {
            Value tmp={0};
            assert(fn_p_stEvalTree(a,n+2,&tmp)==next);
            pad.d[5]=tmp.uParam.lValue;
        }
    }
    return next;
}

static Node *dispatch(SO *a,Node *n,Value *v)
{
    long id=n->uParam.lValue;
    Value x={0},y={0};
    Node *next=fn_p_stSkipThisArgument(n);
    SO *who;
    assert(a==&pad);
    assert(++attempts<500);
    v->uParam.lValue=0;
    switch (n->eType) {
    case 0:
        if (id==9) return fn_p_stElseKeyWord(a,n+1,v);
        if (id!=12) return fn_p_stIfKeyWord(a,n+1,v);
        v->uParam.p_stEngObjValue=&h[0].obj;
        v->type=E_vt_Perso;
        break;
    case 23:
        v->uParam=n->uParam;
        v->type=E_vt_Perso;
        break;
    case 1:
        if (id==48) return fn_p_stTimeCondition(a,n+1,&v->uParam.lValue);
        if (id==49) {
            assert(fn_p_stEvalTree(a,n+1,&x)==next);
            itemValid=x.uParam.lValue!=0;
            v->uParam.lValue=itemValid;
            break;
        }
        assert(id==1 || id==4);
        assert(fn_p_stEvalTree(a,fn_p_stEvalTree(a,n+1,&x),&y)==next);
        v->uParam.lValue=id==1 ? (x.uParam.lValue || y.uParam.lValue) : x.uParam.lValue==y.uParam.lValue;
        break;
    case 2: return fn_p_stEvalOperator(a,n,v);
    case 4:
        if (id==67 || id==68) {
            who=subject(n+1);
            if (id==67) { assert(n[2].uParam.pComport==actions+9); ++who->intel; }
            else { assert(n[2].uParam.pComport==responses+13); ++who->resp; }
        }
        if (id==69 || id==71) changed=(int)(n[1].uParam.pComport-table)+1;
        if (id==71) assert(mode && (n[2].uParam.pComport==rumbleReflex ||
                                    n[2].uParam.pComport==rumbleReflex+1));
        if (id==344) { ++events; pad.d[6]=ident; }
        if (id==333 && !n[1].uParam.lValue) ++collapse;
        if (id==503 && n[2].uParam.lValue==12) {
            assert(subject(n+3)==&h[ownerOfItem]);
            ++positionReads;
        }
        break;
    case 5:
        assert(!id);
        if (!waiting) {
            waiting=n;
            assert(fn_p_stFrozenWaitInit(a,n+1)==next);
        }
        assert(waiting==n);
        v->uParam.lValue=fn_ucFrozenWait(a);
        break;
    case 11: v->uParam.lValue=pad.d[id]; break;
    case 12: v->uParam.lValue=id; break;
    default: assert(0);
    }
    return next;
}

static void setup(const OsoCollapsePlatform *a,int uid)
{
    static const char *const names[]={"MIC_PasserelleM","STN_varappe","STN_planches","STN_filetGI"};
    static const int counts[]={6,6,9,4};
    int i;
    profile=a;
    label=names[a->kind];
    live=15;
    dead=oso_new_deaths=fresh=0;
    ident=events=itemBits=collapse=changed=tests=veto=expire=gen=positionReads=itemValid=0;
    waiting=NULL;
    waitStarts=0;
    ownerOfItem=1;
    client=ucIsInSchedule=g_ucIsInMacro=gcGlobAleat=0;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName=a->level;
    g_stEngineStructure.g_hMainActor=h;
    AI_g_ulCurrentTimerCount=100;
    memset(&pad,0,sizeof pad);
    memset(h,0,sizeof h);
    platform.ulNbComport=counts[a->kind];
    for (i=-1;i<4;i++) {
        SO *s=i<0 ? &pad : h+i;
        s->ulTypeOfLinkedObject=HIE_C_ulActor;
        s->hGlobalMatrix=s;
        s->obj=(tdstEngineObject){&s->brain,s};
        s->brain.p_stMind=&s->mind;
        s->mind=(AI_tdstMind){&schema,&s->ai,&s->reflex,&s->mem};
        s->mem=(AI_tdstDsgMem){i<0 ? &padSchema : &heroSchema,NULL,s->vars};
        s->ai.p_p_stScriptAI=i<0 ? &platPtr : &actPtr;
        s->reflex.p_p_stScriptAI=i<0 ? &rumblePtr : &refPtr;
        s->st=(Std){0,0,0,GAM_C_Active,10,10,0,s};
        if (i<0) continue;
        bound[i]=s;
        if (i) { s->st.ucMiscFlags|=GAM_C_Always; s->st.otObjectPersonalType=C_AlwaysObjectType+i; }
        owners[i]=33+i;
        leases[i]=UINT64_C(0x11100000000)+i;
        s->dyn.complex=1;
        s->d[26]=s->d[27]=s->d[28]=s->d[15]=9;
        s->d[59]=i+1;
        support(i,&other);
    }
    other.obj.so=&other;
    pad.hFatherDyn=&world;
    pad.st.otObjectPersonalType=uid-1;
    pad.st.otObjectFamilyType=a->family;
    pad.st.otObjectModelType=a->model;
    pad.st.platform=1;
    fields[3].ulOffsetInDsgMem=28;
    pad.vars[28]=1;
    g_p_stIntelligence=&pad.ai;
}

static void selectRule(int intel)
{
    unsigned i,j;
    for (i=0;i<sizeof retail/sizeof *retail;++i) {
        if (retail[i].mode!=mode || retail[i].kind!=profile->kind || retail[i].intel!=intel) continue;
        assert(!waiting);
        memcpy(tree,retail[i].tree,sizeof tree);
        for (j=0;j<(unsigned)retail[i].length;++j) {
            Node *n=tree+j;
            unsigned x=n->uParam.ulValue;
            if (n->eType==23) n->uParam.p_stEngObjValue=x ? &h[0].obj : &other.obj;
            if (n->eType==28) n->uParam.pComport=x==10 ? actions+9 : x==14 ? responses+13 :
                x>=101 ? rumbleReflex+(x-101) : table+(x-1);
        }
        g_ucNRule=retail[i].rule;
        pad.ai.p_stCurrentComport=table+(intel-1);
        table[intel-1]=(AI_tdstComport){rules,g_ucNRule==4 ? 5 : intel==4 ? 2 : 1};
        rules[g_ucNRule-1].p_stNodeInterpret=tree;
        return;
    }
    assert(0);
}

static int matches(Node *cursor,int resume)
{
    OsoCollapseRun p={0};
    p.actor=&pad;
    p.ai=&pad.ai;
    return oso_collapse_match(&p,cursor,resume);
}

static void run(void)
{
    Value value;
    Node *start=waiting ? waiting : tree,*end;
    OsoCollapseRun outer={0};
    if (!matches(start,waiting!=NULL)) {
        fprintf(stderr,"%s #%d I%d r%d cursor %d rejected\n",profile->level,
                pad.st.otObjectPersonalType+1,(int)(pad.ai.p_stCurrentComport-table)+1,
                g_ucNRule,(int)(start-tree));
        abort();
    }
    oso_collapse_running=&outer;
    ++GAM_g_ulEngineTrameNumber;
    attempts=0;
    end=oso_collapse_rule(&pad,&pad.ai,start,&value,waiting!=NULL);
    assert(oso_collapse_running==&outer);
    oso_collapse_running=NULL;
    assert(end>=tree && end<tree+182);
    assert(waiting ? value.uParam.lValue==C_ACTION_ENGINE_STOP : end->eType==8);
}

static void results(int seat,int impulse)
{
    int i;
    for (i=0;i<4;++i) {
        int hit=i+1==seat;
        assert(h[i].detach==hit && h[i].intel==hit && h[i].resp==hit);
        assert(h[i].d[8]==(hit ? (impulse ? 7 : 2) : 0));
        assert(h[i].d[26]==(hit && !impulse ? 0 : 9));
        assert(h[i].d[27]==h[i].d[26] && h[i].d[28]==h[i].d[26]);
        assert(h[i].d[10]==(hit && impulse) && h[i].d[11]==(hit && impulse ? 0x3f800000 : 0));
    }
}

static void takeover(const OsoCollapsePlatform *a,int uid,int next)
{
    setup(a,uid);
    support(1,&pad);
    selectRule(a->kind==OC_BRIDGE ? 6 : 2);
    run();
    assert(tests==1);
    if (a->kind==OC_WALL) {
        assert(waiting==tree+13 && deadline==600);
        AI_g_ulCurrentTimerCount=599;
        run();
        assert(!changed && waiting);
        AI_g_ulCurrentTimerCount=600;
        run();
        assert(changed==3 && !waiting && waitStarts==1);
        selectRule(4);
    } else if (a->kind==OC_PLANK) {
        assert(changed==7);
        selectRule(7);
        run();
        assert(changed==6 && !h[1].d[15] && h[0].d[15]==9 && pad.d[6]==100);
        selectRule(5);
    } else if (a->kind==OC_BRIDGE) {
        assert(changed==3 && pad.d[3]==100);
        selectRule(3);
        pad.d[2]=2000;
        AI_g_ulCurrentTimerCount=2099;
        run();
        assert(!gen && !collapse && tests==1);
        AI_g_ulCurrentTimerCount=2100;
    } else {
        assert(changed==4 && pad.d[1]==100);
        selectRule(4);
        pad.d[0]=5000;
        AI_g_ulCurrentTimerCount=5099;
        run();
        assert(!waiting && !collapse);
        AI_g_ulCurrentTimerCount=5100;
        run();
        assert(waiting==tree+23 && deadline==5300);
        AI_g_ulCurrentTimerCount=5299;
        run();
        assert(waiting && tests==1);
        AI_g_ulCurrentTimerCount=5300;
    }
    support(1,&other);
    h[1].dyn.link=&pad; /* stale P2 dynamics */
    if (next) support(next-1,&pad);
    run();
    assert(tests==2);
    results(next,0);
    if (a->kind==OC_BRIDGE) assert(collapse==1 && gen==1 && changed==5);
    if (a->kind==OC_NET) assert(collapse==1 && changed==3 && waitStarts==1 && !waiting);
    if (a->kind==OC_PLANK) assert(events==1 && itemBits==(next ? 1<<next : 0));
}

static void suite(void)
{
    unsigned i,j;
    /* The projectile can enter I5 directly. A chain enters I7 first. */
    for (i=0;i<sizeof oso_impact_platforms/sizeof *oso_impact_platforms;++i) {
        const OsoCollapsePlatform *impact=oso_impact_platforms+i;
        for (j=0;impact->ids[j];++j) {
            setup(impact,impact->ids[j]);
            selectRule(5);
            assert(!matches(tree,0)); /* wrong d3 */
            pad.vars[28]=0;
            pad.st.platform=0;
            assert(!matches(tree,0));
            pad.st.platform=1;
            support(2,&pad);
            run();
            results(3,0);
            assert(itemBits==8 && events==1);
            setup(impact,impact->ids[j]);
            pad.vars[28]=0;
            selectRule(2);
            assert(!matches(tree,0));
            selectRule(7);
            support(1,&pad);
            run();
            assert(changed==6 && !h[1].d[15] && h[0].d[15]==9 && pad.d[6]==100);
            support(1,&other);
            selectRule(5);
            run();
            results(0,0);
            assert(!itemBits && events==1);
        }
    }
    int ids[]={85,15,75,14};
    const OsoCollapsePlatform *a=oso_collapse_platforms;
    for (i=0;i<sizeof oso_collapse_platforms/sizeof *a;++i) {
        for (j=0;a[i].ids[j];++j) {
            takeover(a+i,a[i].ids[j],3);
            takeover(a+i,a[i].ids[j],0);
        }
        takeover(a+i,a[i].ids[0],1);
        takeover(a+i,a[i].ids[0],4);
    }
    for (i=0;i<4;i++) {
        setup(a+3,24);
        selectRule(5);
        ident=ids[i];
        support(1,&pad);
        if (i==1) h[1].d[59]=0;
        run();
        results(2,i<3);
        assert(events==1 && h[1].reads==(i==1 ? 1 : 2) && !h[0].reads);
        assert(itemBits==(i==1 ? 0 : 4) && positionReads==(i<3 ? 4 : 0));
        assert(h[1].sounds==(i<3));
    }
    setup(a+3,24);
    selectRule(5);
    ident=85;
    run();
    results(0,0);
    assert(collapse==1 && events==1 && !itemBits);
    selectRule(7);
    run();
    assert(changed==6 && h[0].d[15]==9 && pad.d[6]==100);
    for (i=0;i<16;++i) {
        setup(a,103);
        selectRule(6);
        support(1,&pad);
        switch (i) {
        case 0: h[1].dyn.link=&other; break;
        case 1: h[1].hFatherDyn=&other; break;
        case 2: dead=2; break;
        case 3: oso_new_deaths=2; break;
        case 4: fresh=2; break;
        case 5: owners[1]=owners[2]; break;
        case 6: leases[1]=leases[2]; break;
        case 7: h[1].mem.p_cDsgMemBuffer=h[0].vars; break;
        case 8: h[1].mind.p_stReflex=&h[2].reflex; break;
        case 9: veto=1; break;
        case 10: h[1].superimposed=1; break;
        case 11: h[1].dyn.complex=0; break;
        case 12: live=13; break;
        case 13: h[1].st.ucHitPoints=0; break;
        case 14: h[1].st.ucMiscFlags&=~GAM_C_Active; break;
        case 15: h[1].terminal=1; break;
        }
        run();
        assert(!changed && !pad.d[3]);
    }
    for (i=1;i<=5;++i) {
        setup(a,103);
        selectRule(3);
        support(1,&pad);
        expire=i;
        run();
        assert(h[1].detach==1 && !h[1].intel && !h[1].d[8]);
        assert(!h[0].detach && !h[0].d[8] && !h[2].detach && !h[2].d[8]);
        assert(collapse==1 && gen==1 && changed==5);
    }
    setup(a,103);
    selectRule(3);
    support(1,&pad);
    gcGlobAleat=1;
    run();
    results(0,0);
    assert(!tests && !gen && !changed && !collapse);
    setup(a,103);
    selectRule(3);
    h[0].dyn.link=&pad; /* P1 would pass native dynamics despite a different parent. */
    run();
    results(0,0);
    assert(collapse==1 && gen==1 && changed==5);
    setup(a,103);
    selectRule(3);
    support(1,&pad);
    expire=6; /* P2 loses support between the test and HierFreeFather. */
    run();
    results(0,0);
    assert(collapse==1 && gen==1 && changed==5);
    setup(a+3,24);
    selectRule(5);
    support(1,&pad);
    expire=7; /* No stale d5 write after the validity test. */
    pad.d[5]=1;
    run();
    results(0,0);
    assert(!itemBits && h[1].reads==1 && !h[0].reads && events==1);
    setup(a+1,27);
    selectRule(4);
    bound[0]=NULL;
    live=14;
    support(1,&pad);
    run();
    results(2,0);
    setup(a+3,24);
    selectRule(5);
    assert(matches(tree,0));
    tree[30].uParam.lValue=86;
    assert(!matches(tree,0));
    tree[30].uParam.lValue=85;
    tree[50].uParam.p_stEngObjValue=&other.obj;
    assert(!matches(tree,0));
    selectRule(5);
    tree[66].uParam.pComport=actions+9;
    assert(!matches(tree,0));
    selectRule(5);
    assert(!matches(tree+1,0) && !matches(tree,1));
    client=1; assert(!matches(tree,0)); client=0;
    g_ucIsInMacro=1; assert(!matches(tree,0)); g_ucIsInMacro=0;
    ucIsInSchedule=1; assert(!matches(tree,0)); ucIsInSchedule=0;
    pad.vars[28]=0; assert(!matches(tree,0)); pad.vars[28]=1;
    pad.st.otObjectPersonalType=20; assert(!matches(tree,0)); pad.st.otObjectPersonalType=23;
    pad.st.ucMiscFlags|=GAM_C_Always; assert(!matches(tree,0)); pad.st.ucMiscFlags=GAM_C_Active;
    g_stEngineStructure.szLevelName="Chase_10"; assert(!matches(tree,0));
    setup(a+6,47);
    selectRule(4);
    assert(matches(tree+23,1) && !matches(tree+25,1));
    tree[24].uParam.lValue=199;
    assert(!matches(tree+23,1));
    setup(a,103);
    selectRule(3);
    support(1,&pad); support(2,&pad);
    run();
    results(2,0);
    assert(h[2].hFatherDyn==&pad && collapse==1);
    printf("PASS x86 collapse (%s): 88 supports, takeover/empty, stale links, native veto, Wait cursors, item & impulse branches, lease loss, scope negatives\n",
           mode ? "rumble" : "retail");
}

int main(void)
{
    unsigned i;
    _Static_assert(sizeof(void *)==4 && sizeof(Node)==8,"x86 PC fixture required");
    _putenv_s("OSO_DIR","fixture");
    for (i=0;i<40;++i) a_stTypeTable[i].p_fn_p_stEvalTypePtr=dispatch;
    for (mode=0;mode<2;++mode) suite();
    return 0;
}
