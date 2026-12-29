/* python -B -m world.rolling_fixture. Real x86 nodes, macro, dispatch loop,
 * operand evaluators, Wait and action table. Synthetic scene and effects. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma warning(push,0)
#include <windows.h>
#include "AI/AI_types.h"
#include "AI/AI_Struc.h"
#include "AI/StrIntel.h"
#include "AI/Action.h"
#include "AI/MetaAction.h"
#include "AI/DsgVarTable.h"
#include "AI/DsgMem.h"
#include "AI/ActTable.c"
#pragma warning(pop)
#undef assert
#define assert(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)

typedef AI_tdstNodeInterpret Node;
typedef AI_tdstGetSetParam Param;
typedef HIE_tdstSuperObject Actor;
typedef struct {
    Actor *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,platform;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct tdstEngineObject_ { Std *h_StandardGame; Brain *h_Brain; } tdstEngineObject;
typedef struct { Actor *support; int simple; } Dyn;
#define DNM_tdstDynamics Dyn
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       C_AlwaysObjectType=65536,E_EM_ModePlaying=2 };
static Actor actors[9],*pool=actors+4,*gen=actors+6,*world=actors+8,*gp_stDynamicWorld;
static Actor *generators[2];
static struct { unsigned ulMaxNumberOfAlways; Actor *d_stAlwaysSuperObject,**d_hAlwaysGenerator; }
    g_stAlways={2,actors+4,generators};
static struct {
    Actor *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    long lSubMapNumber,eEngineMode,xDemoMode;
    struct { unsigned long ulCurrentTimerCount; } stEngineTimer;
} engine;
#define g_stEngineStructure engine
#define NOW engine.stEngineTimer.ulCurrentTimerCount
static struct { struct { uint64_t lease; } slot[4]; } oso_native;
static unsigned long GAM_g_ulEngineTrameNumber,owners[4],connections[4];
static unsigned active,fresh,dead,client,oso_new_deaths,oso_source;
static Std st[8];
static Dyn dyn[8];
static tdstEngineObject obj[8];
static Brain brains[8];
static AI_tdstMind minds[8];
static AI_tdstIntelligence ai[8],reflex[4];
static AI_tdstActionTable actions[8];
static AI_tdstActionTableEntry entries[8][3];
static AI_tdstActionTable reflex_actions[4];
static AI_tdstActionTableEntry reflex_entries[4][3];
static AI_tdstDsgMem mem[8];
static char buffers[8][523];
static AI_tdstDsgVarInfo fields[115],gen_fields[7],child_fields[13];
static AI_tdstDsgVar vars[]={{NULL,fields,523,115},{NULL,gen_fields,28,7},{NULL,child_fields,68,13}};
static AI_tdstComport intel[46],responses[16],source[3],child[4];
static AI_tdstScriptAI scripts[]={{intel,46},{source,3},{child,4},{responses,16}};
static AI_tdstAIModel models[3];
static AI_tdstMacro macros[2];
static AI_tdstListOfMacro list={macros,2};
static Node calls[4][26],spawn[6],tree[109],zone[11];
static AI_tdstTreeInterpret root={tree},cursor={tree},rules[4],generator_rule={spawn};
unsigned char g_ucNRule,g_ucIsInMacro,ucIsInSchedule,bSomethingDone;
char gcGlobAleat;
AI_tdstIntelligence *g_p_stIntelligence;
Node *g_p_stTreeMacro;

#define HIE_fn_hGetSuperObjectObject(a) ((a)->hLinkedObject.p_stCharacter)
#define HIE_fn_SO_bIsSuperimposed(a) ((a)->ulFlags)
#define DNM_M_bDynamicsIsComplexSize(d) (!(d)->simple)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->support)
#define fn_h_StandardGameGetSuperObject(s) ((s)->h_SuperObject)
#define fn_ucStandardGameGetPlatFormType(s) ((s)->platform)
static Dyn *oso_life_dyn(Actor *a) { return dyn+(a-actors); }
#define oso_seat() client
#define oso_party_paused() 0
#define oso_scene_active() 0
#define oso_life_wiped() 0
#define oso_reconnecting() 0
#define oso_encounter_waiting() 0
#define oso_campaign_live(x) (active&~dead)
#define oso_dead_mask() dead
#define oso_active_roster() active
#define oso_fresh_clones() fresh
#define oso_owner_id(i) owners[i]
#define oso_actor_generation(i) oso_native.slot[(i)-1].lease
#define oso_direct_connection(i) connections[(i)-1]
#define getenv(key) "fixture"
static Std *oso_std(Actor *a) { return a ? st+(a-actors) : NULL; }
static Actor *oso_player_actor(unsigned s) { return (active&(1u<<(s-1))) ? actors+s-1 : NULL; }
#include "oso_combat_pool.h"
void oso_shot_trace(void *a,const char *event,unsigned long i,uint64_t serial,uint64_t parent,
                    unsigned seat,uint64_t lease,unsigned projectile)
{
    (void)a; (void)event; (void)i; (void)serial; (void)parent;
    (void)seat; (void)lease; (void)projectile;
}
unsigned oso_refresh_combat_owners(void) { return 0; }
int oso_generator_eligible(unsigned seat) { return seat>0; }
int oso_combat_projectile(void *actor) { (void)actor; return 0; }
#define OSO_BAST_BARREL_POOL
#include "oso_bast_barrel.h"
#include "oso_razor_rebound.h"
/* The rolling fixture never supplies an Astro_00 shell. */
int oso_astro_pose(Actor *a, Node *n)
{
    assert(a && n && engine.szLevelName && _stricmp(engine.szLevelName,"Astro_00"));
    return 0;
}
#include "helpers.inc"
#include <oso_rolling.h>

/* Unrelated adapters have no active actor in this fixture. */
static void *oso_island_running;
#define oso_island_main(a,b) NULL
static void *oso_teensie_running,*oso_direct_controller,*oso_finish_controller,*oso_finish_proxy;
static void *oso_whale_running,*oso_bast10_running;
static void *oso_cask_running;
static void *oso_carmen_running;
static int oso_carmen_step(Node *node) { (void)node; assert(0); return 0; }
static void oso_carmen_contact(Actor *so,Node *node) { (void)so; (void)node; }
static struct OsoPrRun *oso_pr_run;
static int oso_pr_step(void *actor,Node *node) { (void)actor; (void)node; assert(0); return 0; }
static int oso_cask_step(void *node) { (void)node; assert(0); return 0; }
static void *oso_cask_ref(void *node,void *ref) { (void)node; assert(0); return ref; }
void *oso_air_icon;
void oso_air_main(void *actor,void *node,void *hero)
{ (void)actor; (void)node; (void)hero; }
Node *oso_air_step(Node *tree_node) { assert(0); return tree_node; }
#define oso_whale_main(a,b) NULL
#define oso_whale_command(a,b,c) (b)
#define oso_bast10_ref(a,b,c) (c)
static void *oso_prelude_world,*oso_plum_key_running,*oso_departure_site;
void *oso_foutch_running;
int oso_foutch_step(Node *n) { (void)n; assert(0); return 0; }
static int oso_ball_running,oso_tp_running,oso_ai_watch,oso_jano_contact_running;
static int oso_colossus_running,oso_eco_running,oso_morb_fade_running,oso_staged_running;
#define oso_ai_observe(a,b,c,d) ((void)0)
#define oso_teensie_ref(a,b) NULL
#define oso_grapple_link(a,b) (b)
#define oso_barrel_target(a,b) (b)
#define oso_direct_ref(a,b,c) (c)
#define oso_prelude_ref(a,b,c) (c)
#define oso_ball_ref(a,b,c) (c)
#define oso_plum_key_ref(a,b,c) (c)
#define oso_water_macro(a,b,c,d) (d)
#define oso_wipe_charge_macro(a,b,c) ((void)0)
#define oso_wipe_charge_return(a,b,c,d,e) ((void)(d))
#define oso_ri_event(a,b,c,d,e,f) ((void)0)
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
#define OSO_OBSERVE(a,b,c) ((void)0)
#define OSO_ROLLING_MACRO
#undef M_AIFatalError
#define M_AIFatalError(x) assert(0)
void *oso_finish_ref(void *a,void *b,void *c) { (void)a; (void)b; return c; }
/* No Guardian scene is active in the rolling interpreter fixture. */
void *oso_vulca_ref(void *a,void *b,void *c) { return c; }
void *oso_axel_ref(void *a,void *b,void *c) { (void)a; (void)b; return c; }
void *oso_guardian_player_ref(void *a,void *b,void *c) { (void)a; (void)b; return c; }
void oso_prelude_wait(void *a,void *b,long t) { (void)a; assert(b==tree+40 && t==50); }
void oso_mine_loss_wait(void *a,void *b,long t) { oso_prelude_wait(a,b,t); }
void oso_manual_crash_wait(void *a,void *b,long t) { oso_prelude_wait(a,b,t); }
void oso_razor_wait(void *a,long t) { (void)a; assert(t==50); }
void oso_rf_wait(void *a,void *node,long t) { oso_prelude_wait(a,node,t); }
void oso_razor_recovery_wait(void *a,void *node,long t)
{ (void)a; (void)node; assert(t==50); }
static long fn_lGetActionParamlValue(unsigned char n,Actor *a)
{
    long v;
    AI_tdstActionTable *t=ai[a-actors].p_stActionTable;
    assert(!n);
    memcpy(&v,t->p_stEntry[t->ucCurrentEntry].a_ucActionParamBlob,sizeof v);
    return v;
}
static void fn_vSetActionParamlValue(unsigned char n,Actor *a,long v)
{
    AI_tdstActionTable *t=ai[a-actors].p_stActionTable;
    assert(!n);
    memcpy(t->p_stEntry[t->ucCurrentEntry].a_ucActionParamBlob,&v,sizeof v);
}
static unsigned waits,side,effects[4],tests[4],fault;
Node *fn_p_stDefaultActionInit(Actor *a,Node *n)
{
    assert(n==tree+39);
    waits++;
    fn_vSetActionParamlValue(0,a,n->uParam.lValue);
    return n+1;
}
tdp_fn_p_stMetaActionInitFunctionPtr fn_p_fn_pGetMetaActionInitFunctionPtr(enum tdeMetaActionId_ id)
{ assert(!id); return fn_p_stFrozenWaitInit; }
tdp_fn_ucMetaActionFunctionPtr fn_p_fn_pGetMetaActionFunctionPtr(enum tdeMetaActionId_ id)
{ assert(!id); return fn_ucFrozenWait; }
#pragma warning(push)
#pragma warning(disable: 4244 4702)
#include "native.inc"
#pragma warning(pop)

static Node *primary(Actor *a,Node *n,Param *v)
{
    (void)a;
    v->uParam.p_stEngObjValue=obj;
    M_GetSetParam_Type(v)=E_vt_Perso;
    return n;
}
AI_tdp_fn_p_stKeyWordFunctionPtr fn_p_fn_pGetKeyWordFunctionPtr(enum tdeKeyWordId_ id)
{
    if (!id) return fn_p_stIfKeyWord;
    if (id==9) return fn_p_stElseKeyWord;
    assert(id==12);
    return primary;
}
static unsigned recipient(Actor *a,Node *n)
{
    Param v;
    assert(fn_p_stEvalTree(a,n,&v)==n+1 && M_GetSetParam_Type(&v)==E_vt_Perso);
    assert(v.uParam.p_stEngObjValue>=obj && v.uParam.p_stEngObjValue<obj+4);
    return (unsigned)(v.uParam.p_stEngObjValue-obj);
}
static void ride(unsigned i,Actor *a) { actors[i].hFatherDyn=dyn[i].support=a; }
enum { DETACH=1,OWNER,LEASE,RECONNECT,LOST,DEATH,ALIAS,REUSE };
Node *fn_p_stEvalTree(Actor *a,Node *n,Param *v)
{
    unsigned i;
    if (n==tree+41) {
        /* Side collision uses the actual literal, collider uses native MAIN. */
        assert(!oso_rolling_running && obj+recipient(a,tree+60)==tree[60].uParam.p_stEngObjValue &&
               !recipient(a,tree+92));
        side++;
        M_Full_GetSetParam_ActionReturn(v,C_TREE_FINISHED);
        return tree+108;
    }
    if (n->eType==23) return fn_p_stEvalPersoRef(a,n,v);
    if (!n->eType) return fn_p_stEvalKeyWord(a,n,v);
    if (n->eType==5) return fn_p_stEvalMetaAction(a,n,v);
    if (n==tree+1) {
        i=recipient(a,n+1);
        tests[i]++;
        M_GetSetParam_lValue(v)=dyn[i].support==a;
        if (fault==DETACH) ride(i,NULL);
        return tree+5;
    }
    M_Full_GetSetParam_ActionReturn(v,C_ACTION_ENGINE_CONTINUE);
    if (n==tree+6) {
        i=recipient(a,n+1);
        assert(!recipient(a,tree+60) && !recipient(a,tree+46) && !recipient(a,zone+2));
        assert(n[7].uParam.xValue==1 && !effects[i]);
        effects[i]=1;
        ride(i,NULL); /* FixePosition severs both support links */
        ride(3,a);    /* a different seat now looks eligible */
        switch (fault) {
        case OWNER: owners[i]++; break;
        case LEASE: oso_native.slot[i].lease+=1ull<<32; break;
        case RECONNECT: connections[i]++; break;
        case LOST: active&=~(1u<<i); break;
        case DEATH: oso_new_deaths|=1u<<i; break;
        case ALIAS: mem[i].p_cDsgMemBuffer=buffers[0]; break;
        case REUSE: oso_record_generator(0,pool,gen); break;
        }
        return tree+14;
    }
    if (n==tree+14 || n==tree+19 || n==tree+27) {
        i=recipient(a,n+2);
        int id=n[3].uParam.lValue;
        long offset=fields[id].ulOffsetInDsgMem;
        if (id==11) {
            for (int j=0;j<3;j++) memcpy(buffers[i]+offset+4*j,&n[5+j].uParam.xValue,4);
        } else memcpy(buffers[i]+offset,&n[4].uParam.lValue,4);
        effects[i]|=id==15 ? 2 : id==11 ? 4 : 8;
        return n+(id==11 ? 8 : 5);
    }
    assert(n==tree+32 || n==tree+35);
    i=recipient(a,n+1);
    assert(fn_ucChangeComportIntell(n==tree+32 ? ai+i : reflex+i,n[2].uParam.pComport));
    effects[i]|=n==tree+32 ? 16 : 32;
    return n+3;
}

static void node(Node *n,unsigned char depth,unsigned char kind,long value)
{ *n=(Node){0}; n->ucDepth=depth; n->eType=kind; n->uParam.lValue=value; }
static void setup(unsigned level,unsigned source_uid)
{
    const OsoRollingProfile *p=oso_rolling_profiles+level;
    memset(oso_rolling_pool,0,sizeof oso_rolling_pool);
    memset(actors,0,sizeof actors);
    memset(entries,0,sizeof entries);
    memset(buffers,0xa5,sizeof buffers);
    memset(effects,0,sizeof effects);
    memset(tests,0,sizeof tests);
    memset(dyn,0,sizeof dyn);
    engine.szLevelName=p->level;
    engine.eEngineMode=E_EM_ModePlaying;
    engine.g_hMainActor=actors;
    gp_stDynamicWorld=world;
    g_ucNRule=1;
    g_ucUseDefaultActionReturn=1;
    g_ucNewActionReturn=C_ACTION_ENGINE_NOTDEFINED;
    NOW=100;
    GAM_g_ulEngineTrameNumber=20;
    active=15;
    side=waits=fault=fresh=dead=oso_new_deaths=client=0;
    for (int i=0;i<3;i++) {
        models[i].p_stScriptAIIntell=scripts+i;
        models[i].p_stDsgVar=vars+i;
    }
    models[0].p_stScriptAIReflex=scripts+3;
    models[2].p_stListOfMacro=&list;
    for (int i=0;i<8;i++) {
        AI_tdstAIModel *m=models+(i<4 ? 0 : i==6 ? 1 : 2);
        st[i]=(Std){actors+i,C_AlwaysObjectType+i,0,0,5,5,GAM_C_Active|GAM_C_Always,1};
        if (i>=4) {
            st[i].otObjectPersonalType-=4;
            st[i].otObjectFamilyType=p->family;
            st[i].otObjectModelType=p->model;
            actors[i].hFatherDyn=world;
        } else {
            owners[i]=10+i;
            connections[i]=20+i;
            oso_native.slot[i].lease=30+i;
            reflex[i].p_p_stScriptAI=&m->p_stScriptAIReflex;
            reflex[i].p_stCurrentComport=responses;
            reflex[i].p_stActionTable=reflex_actions+i;
            reflex_actions[i]=(AI_tdstActionTable){reflex_entries[i],3};
        }
        actors[i].ulTypeOfLinkedObject=HIE_C_ulActor;
        actors[i].hLinkedObject.p_stCharacter=obj+i;
        actors[i].hGlobalMatrix=world;
        obj[i]=(tdstEngineObject){st+i,brains+i};
        brains[i].p_stMind=minds+i;
        minds[i]=(AI_tdstMind){m,ai+i,i<4 ? reflex+i : NULL,mem+i};
        ai[i].p_p_stScriptAI=&m->p_stScriptAIIntell;
        ai[i].p_stCurrentComport=m->p_stScriptAIIntell->p_stComport;
        ai[i].p_stActionTable=actions+i;
        actions[i]=(AI_tdstActionTable){entries[i],3};
        mem[i]=(AI_tdstDsgMem){&m->p_stDsgVar,NULL,buffers[i]};
    }
    st[0].otObjectPersonalType=0;
    st[0].ucMiscFlags=GAM_C_Active;
    st[6]=(Std){gen,(long)source_uid-1,p->source_family,p->source_model,0,0,GAM_C_Active};
    st[7].h_SuperObject=NULL;
    st[7].otObjectPersonalType=p->uid-1;
    fields[8]=(AI_tdstDsgVarInfo){28,5};
    fields[11]=(AI_tdstDsgVarInfo){32,11};
    fields[15]=(AI_tdstDsgVarInfo){48,7};
    gen_fields[5]=(AI_tdstDsgVarInfo){20,9};
    macros[1]=(AI_tdstMacro){&root,&cursor};
    cursor.p_stNodeInterpret=tree;
    for (int i=0;i<109;i++) {
        node(tree+i,oso_rolling_nodes[i].depth,oso_rolling_nodes[i].type,oso_rolling_nodes[i].arg);
        if (tree[i].eType==23) tree[i].uParam.p_stEngObjValue=obj;
    }
    tree[34].uParam.pComport=intel+9;
    tree[37].uParam.pComport=responses+13;
    zone[2]=tree[16];
    for (int i=0;i<4;i++) {
        rules[i].p_stNodeInterpret=calls[i];
        child[i]=(AI_tdstComport){rules+i,NULL,(unsigned char)(i==3 ? 2 : 1)};
        for (int j=0;j<23;j++) node(calls[i]+j,1,2,11);
        node(calls[i]+(i ? 0 : 23),1,39,(long)(macros+1));
        if (i) node(calls[i]+1,1,39,(long)macros);
    }
    source[2]=(AI_tdstComport){&generator_rule,NULL,1};
    ai[6].p_stCurrentComport=source+2;
    node(spawn,1,2,11); node(spawn+1,2,11,5); node(spawn+2,2,3,66);
    node(spawn+3,3,23,(long)(obj+7)); node(spawn+4,3,9,0);
}

static uint64_t allocate(unsigned i)
{
    uint64_t epoch=oso_bast_barrel_epoch();
    g_p_stIntelligence=ai+6;
    generators[i]=gen;
    oso_record_generator(i,pool+i,gen);
    return epoch;
}
static void generate(unsigned i)
{
    uint64_t epoch=allocate(i);
    oso_rolling_spawn(gen,obj+7,pool+i,spawn+5,epoch);
    assert(oso_rolling_pool[i].serial==epoch+1);
}
static void run(unsigned slot,unsigned behavior,int pending)
{
    Param v;
    Actor *a=pool+slot;
    Node *call=calls[behavior]+(behavior ? 0 : 23);
    g_p_stIntelligence=ai+4+slot;
    g_p_stIntelligence->p_stCurrentComport=child+behavior;
    Node *result=fn_p_stEvalMacro(a,call,&v);
    assert(result==call+!pending && !g_ucIsInMacro && !g_p_stTreeMacro && !oso_rolling_running);
    assert(M_GetSetParam_ActionReturnValue(&v)==(pending ? C_ACTION_ENGINE_STOP : C_ACTION_ENGINE_CONTINUE));
    assert(actions[4+slot].ucNbEntriesUsed==pending);
    if (pending) assert(entries[4+slot][0].p_stNode==call && cursor.p_stNodeInterpret==tree);
    GAM_g_ulEngineTrameNumber++;
}
static void launched(unsigned i)
{
    static const float vector[]={0,0,6};
    long zero=0,seven=7;
    assert(tests[i]==1 && effects[i]==63 && ai[i].p_stCurrentComport==intel+9 &&
        reflex[i].p_stCurrentComport==responses+13 && !memcmp(buffers[i]+28,&seven,4) &&
        !memcmp(buffers[i]+32,vector,12) && !memcmp(buffers[i]+48,&zero,4));
}
int main(void)
{
    assert(sizeof(void *)==4 && sizeof(Node)==8);
    for (int l=0;l<5;l++) for (int j=0;oso_rolling_profiles[l].sources[j];j++) {
        for (unsigned b=0;b<4;b++) {
            setup(l,oso_rolling_profiles[l].sources[j]);
            generate(0);
            ride(1,pool);
            run(0,b,1);
            launched(1);
            assert(fn_lGetActionParamlValue(0,pool)==150);
            active&=~2u; owners[1]++; connections[1]++;
            NOW=149; run(0,b,1);
            NOW=150; run(0,b,0);
            launched(1);
            assert(!side && waits==1 && !effects[0] && !effects[2] && !effects[3]);
            assert(!memcmp(buffers[0],buffers[2],523) && ai[0].p_stCurrentComport==intel);
        }
    }
    puts("PASS 12 generators x I1-I4; P2-only MAIN + literals, detached writes, native Wait 50, lost owner");
    setup(0,24); generate(0); generate(1);
    ride(1,pool); ride(2,pool+1);
    run(0,1,1); NOW=110; run(1,1,1);
    NOW=150; run(0,1,0); run(1,1,1); NOW=160; run(1,1,0);
    launched(1); launched(2); assert(waits==2 && !effects[0] && !effects[3]);
    setup(0,25); generate(0); ride(1,pool); ride(0,pool); run(0,0,1);
    launched(0); assert(!effects[1]);
    setup(0,25); generate(0); ride(1,pool); ride(2,pool); run(0,0,1);
    launched(1); assert(!effects[2]);
    setup(1,43); active=2; generate(0); ride(1,pool); run(0,1,1);
    launched(1); assert(!effects[0]);
    puts("PASS interleaved same-model timers, P1 priority, guest ties and vacant P1");
    for (unsigned f=DETACH;f<=REUSE;f++) {
        setup(0,24); generate(0); ride(1,pool); fault=f;
        run(0,2,0);
        assert(!waits && !effects[0] && effects[1]==(unsigned)(f!=DETACH) && !effects[3]);
    }
    for (int f=0;f<3;f++) {
        setup(0,24); generate(0); ride(1,pool); run(0,3,1);
        oso_forget_generator(0);
        if (f==1) allocate(0);
        if (f==2) generate(0);
        ride(2,pool); NOW=101; run(0,3,0);
        assert(waits==1 && !tests[2] && !effects[0] && !effects[2]);
        if (f==2) { run(0,3,1); launched(2); }
    }
    puts("PASS detach, owner/64-bit lease/socket/death/DSG/serial loss, retirement and same-slot reuse");
    for (int f=0;f<30;f++) {
        setup(0,24);
        uint64_t epoch=allocate(0);
        switch (f) {
        case 0: actors[1].hFatherDyn=pool; break;
        case 1: dyn[1].support=pool; break;
        case 2: st[6].otObjectPersonalType=26; break;
        case 3: st[7].otObjectPersonalType++; break;
        case 4: spawn[1].uParam.lValue=4; break;
        case 5: spawn[2].uParam.lValue=65; break;
        case 6: epoch++; break;
        case 7: generators[0]=pool+1; break;
        case 8: st[4].otObjectPersonalType++; break;
        case 9: tree[39].uParam.lValue=51; break;
        case 10: tree[60].uParam.p_stEngObjValue=obj+1; break;
        case 11: tree[37].uParam.pComport=responses+12; break;
        case 12: client=1; break;
        case 13: fresh=2; break;
        case 14: dead=2; break;
        case 15: mem[1].p_cDsgMemBuffer=buffers[0]; break;
        case 16: connections[1]=0; break;
        case 17: dyn[1].simple=1; break;
        case 18: ai[6].p_stCurrentComport=source; break;
        case 19: oso_shots[0].seat=2; break;
        case 20: break;
        case 21: break;
        case 22: actions[1].p_stEntry=entries[0]; break;
        case 23: reflex[1].p_stActionTable=actions; break;
        case 24: oso_record_generator(0,pool,gen); break;
        case 25: break;
        case 26: owners[1]=owners[0]; break;
        case 27: oso_native.slot[1].lease=oso_native.slot[0].lease; break;
        case 28: g_ucNRule=2; break;
        case 29: break;
        }
        if (f>1) ride(1,pool);
        oso_rolling_spawn(gen,obj+7,pool,spawn+(f==20 ? 4 : 5),epoch);
        if (f==21) oso_record_generator(0,pool,gen);
        if (f==25) engine.szLevelName="Chase_10";
        if (f==29) g_ucNRule=2;
        run(0,2,0);
        assert(!waits && !tests[1] && !effects[0] && !effects[1] && side==1);
    }
    setup(0,24); generate(0); dyn[0].support=pool; run(0,2,0);
    assert(!effects[0] && !waits);
    puts("PASS negative identity, script, support and side-branch controls");
    return 0;
}
