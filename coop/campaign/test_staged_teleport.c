/* Isolated C11 fixture. The command stub below models native dispatch;
 * it is not the game interpreter. No game, socket, save or level calls. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include "../actors/oso_driver_binding.h"

enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536,C_AlwaysObjectType=65536,OSO_ENCOUNTER_DEFEATED=5,
       E_ti_KeyWord=0,E_ti_PersoRef=23,eKeyWord_MainActor=12 };
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    union {
        union { long eKeyWordId; } uId;
        union { long lValue; struct Engine *p_stEngObjValue; void *pComport,*p_stModel;
                const char *szString; void *tdxstHandleToState; } uParam;
    };
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
} AI_tdstIntelligence;
typedef struct {
    void *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned char ucHitPoints,ucHitPointsMax,ucMiscFlags,ucSaveHitPoints;
    unsigned long ulCustomBits;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
typedef struct Engine { Brain *h_Brain; Std *h_StandardGame; } tdstEngineObject;
typedef struct { float x,y,z; } MTH3D_tdstVector;
#define MTH_C_InfinitPlus 3.402822E38f
#define POS_fn_vGetTranslationVectorReadOnly(pos) (pos)
#define MTH3D_M_vSubVector(out,a,b) (*(out)=(MTH3D_tdstVector){(a)->x-(b)->x,(a)->y-(b)->y,(a)->z-(b)->z})
#define MTH3D_M_xSqrVector(d) ((d)->x*(d)->x+(d)->y*(d)->y+(d)->z*(d)->z)
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    MTH3D_tdstVector *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
typedef struct { int executed; } AI_tdstGetSetParam;
static AI_tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
static HIE_tdstSuperObject root,global,camera,gate,heroes[4],*bound[4],*gp_stDynamicWorld;
static HIE_tdstSuperObject *generator[2],pool[2],model;
static struct {
    HIE_tdstSuperObject *d_stAlwaysSuperObject,**d_hAlwaysGenerator;
    unsigned long ulMaxNumberOfAlways;
} g_stAlways={pool,generator,2};
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    long lSubMapNumber;
    int xDemoMode,ucPreviousLevel,ucExitIdToQuitPrevLevel;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static AI_tdstIntelligence *g_p_stIntelligence;
static int host,client,paused,reconnect,registered,oso_visit_started,oso_stage;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned active,dead,terminal,fresh;
static unsigned long identities[4],connections[4];
static uint64_t leases[4];
static const char *personal,*expected;
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_director_host(void) { return host && !client; }
static int oso_seat(void) { return client; }
static int oso_life_wiped(void) { return !(active&~dead); }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnect; }
static int oso_scene_active(void) { return 0; }
static int oso_control_sequence(void) { return 0; }
static int oso_world_required(void) { return registered; }
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_fresh_clones(void) { return fresh; }
static void *oso_player_actor(int s) { assert(s>=1 && s<=4); return bound[s-1]; }
static unsigned long oso_owner_id(int i) { assert(i>=0 && i<4); return identities[i]; }
static uint64_t oso_actor_generation(int s) { assert(s>=1 && s<=4); return leases[s-1]; }
static unsigned oso_campaign_live(unsigned require_active)
{
    unsigned live=active&~dead&~terminal,i;
    assert(require_active);
    for (i=0;i<4;i++) {
        Std *st=oso_std(bound[i]);
        if (!st || st->otObjectFamilyType || st->otObjectModelType || !st->ucHitPoints ||
            !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
            !bound[i]->hGlobalMatrix) live&=~(1u<<i);
    }
    return live;
}
static HIE_tdstSuperObject *oso_credit_world(void) { return &global; }
static int oso_std_camera_operand(AI_tdstNodeInterpret *n)
{ return n->uParam.p_stEngObjValue==&camera.obj; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==gate.st.otObjectPersonalType ? personal : id==model.st.otObjectPersonalType ? "ALW_Rayseau1" : NULL; }
static void oso_type_label(char *label,long index,int is_model)
{ (void)index; strcpy(label,is_model ? "STH_teleport" : "Gen_STH"); }
static int fn_ucIsAlwaysGeneratedByMe(HIE_tdstSuperObject *so,HIE_tdstSuperObject *actor)
{ return so==pool && generator[0]==actor; }
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_CAMPAIGN")) return "1";
    if (!strcmp(key,"OSO_DIR")) return "fixture";
    assert(!strcmp(key,"OSO_EXPECT_MAP"));
    return expected;
}
static FILE *binding(const char *path,const char *mode)
{
    int i;
    FILE *f=tmpfile();
    assert(f && !strcmp(path,"fixture/drivers.txt") && !strcmp(mode,"rb"));
    fprintf(f,"%u",active);
    for (i=0;i<4;i++) fprintf(f," %lu",identities[i]);
    for (i=0;i<4;i++) fprintf(f," %lu",active&(1u<<i) ? connections[i] : 0ul);
    rewind(f);
    return f;
}
static unsigned range_seat;
static void oso_ai_observe(void *actor,unsigned rule,const char *name,int seat)
{
    assert(actor==&gate && rule==1 && !strcmp(name,"PORTAL_RANGE_SEAT") && seat>=1 && seat<=4);
    range_seat=(unsigned)seat;
}
#define getenv env
#define fopen binding
static int replay_ok;
static int oso_glob_replay(void) { return replay_ok; }
#include "oso_staged_teleport.h"
#undef fopen
#undef getenv

static const OsoStagedProfile *p;
static MTH3D_tdstVector origin,positions[4],child_pos;
static AI_tdstComport c[6],actions[46],reflex[16];
static AI_tdstScriptAI script={c,6},*table=&script,main_ai={actions,46},*a=&main_ai,
                       main_reflex={reflex,16},*b=&main_reflex;
static AI_tdstIntelligence ai,intels[4],responses[4];
static AI_tdstNodeInterpret init[5],entry[55],wait_rule[79],follow[37],prefix[26],choice[34],tail[13];
static Rule one={init},three={entry},five={wait_rule},four={follow},two[34];
static char initial[166],live[166],vars[4][523];
static AI_tdstDsgVarInfo fields[]={{165,0,0},{0,17,0},{4,7,0},{164,2,0},{163,2,0},
    {162,2,0},{161,2,0},{8,22,0},{56,5,0},{60,11,0},{72,5,0},{160,2,0},{76,9,0}};
static AI_tdstDsgVar schema={fields,166,13},*descriptor=&schema,ray={NULL,523,115},*ray_model=&ray;
static AI_tdstDsgMem memory={&descriptor,initial,live},hero_mem[4];
static AI_tdstMind mind={&script,&ai,NULL,&memory},hero_mind[4],kid;
static Brain brain={&mind},hero_brain[4],child_brain={&kid};
static int cadence,ground[4],complete,spawn_mode,skip_hp,steps,facing,moves,disrupt;

/* Relocate the signatures independently verified against the signed SNAs. */
static void load(AI_tdstNodeInterpret *n,const OsoStagedNode *spec)
{
    for (;;++spec,++n) {
        n->eType=spec->type;
        n->ucDepth=spec->depth;
        n->uwNodeToSkip=17;
        switch (spec->arg) {
        case ST_HERO: n->uParam.p_stEngObjValue=&heroes[0].obj; break;
        case ST_CAMERA: n->uParam.p_stEngObjValue=&camera.obj; break;
        case ST_WORLD: n->uParam.p_stEngObjValue=&global.obj; break;
        case ST_CHILD: n->uParam.p_stEngObjValue=&model.obj; break;
        case ST_MODEL: n->uParam.p_stModel=&kid; break;
        case ST_I2: n->uParam.pComport=c+1; break;
        case ST_I3: n->uParam.pComport=c+2; break;
        case ST_I4: n->uParam.pComport=c+3; break;
        case ST_I5: n->uParam.pComport=c+4; break;
        case ST_I6: n->uParam.pComport=c+5; break;
        case ST_H2: n->uParam.pComport=actions+1; break;
        case ST_H11: n->uParam.pComport=actions+10; break;
        case ST_R2: n->uParam.pComport=reflex+1; break;
        case ST_ACTION: n->uParam.tdxstHandleToState=actions; break;
        case ST_LEARN: n->uParam.szString="learn_10"; break;
        case ST_MAP: n->uParam.szString=p->destination; break;
        case ST_SELECTOR: n->uParam.lValue=p->selector; break;
        default: n->uParam.lValue=spec->arg;
        }
        if (!spec->depth) return;
    }
}

static void setup(unsigned index,unsigned roster)
{
    int i;
    float radius;
    HIE_tdstSuperObject *seed=NULL;
    oso_staged_reset();
    p=oso_staged_profiles+index;
    personal=p->name;
    expected=g_stEngineStructure.szLevelName=p->level;
    g_stEngineStructure.lSubMapNumber=0x10000;
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.ucPreviousLevel=g_stEngineStructure.ucExitIdToQuitPrevLevel=0;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=61;
    gp_stDynamicWorld=&root;
    root.hFirstElementDyn=&gate;
    gate.hNextBrotherDyn=NULL;
    gate.hFatherDyn=&root;
    gate.hGlobalMatrix=&origin;
    gate.st=(Std){p->uid-1,p->family,p->model,0,0,GAM_C_Active,0,0,&gate};
    gate.obj=(tdstEngineObject){&brain,&gate.st};
    kid.p_stAIModel=&kid;
    model.st=(Std){p->child,0,p->child,0,0,GAM_C_Always,0,0,NULL};
    model.obj=(tdstEngineObject){&child_brain,&model.st};
    generator[0]=NULL;
    pool[0].st=(Std){65536,0,p->child,0,0,GAM_C_Always|GAM_C_Active,0,0,pool};
    pool[0].obj=(tdstEngineObject){&child_brain,&pool[0].st};
    pool[0].hGlobalMatrix=&child_pos;
    ai=(AI_tdstIntelligence){&table,c,c+2};
    g_p_stIntelligence=&ai;
    g_ucNRule=1;
    host=registered=oso_visit_started=1;
    dead=terminal=fresh=0;
    paused=reconnect=client=g_ucIsInMacro=ucIsInSchedule=0;
    cadence=complete=spawn_mode=skip_hp=steps=moves=disrupt=0;
    facing=-1;
    active=roster;
    memset(vars,0,sizeof vars);
    for (i=0;i<4;i++) {
        positions[i]=(MTH3D_tdstVector){100,0,0};
        ground[i]=0;
        vars[i][515]=1;
        intels[i]=(AI_tdstIntelligence){&a,actions,actions};
        responses[i]=(AI_tdstIntelligence){&b,reflex,reflex};
        hero_mem[i]=(AI_tdstDsgMem){&ray_model,NULL,vars[i]};
        hero_mind[i]=(AI_tdstMind){&ray,intels+i,responses+i,hero_mem+i};
        hero_brain[i].p_stMind=hero_mind+i;
        heroes[i].st=(Std){i ? 65536+i : 0,0,0,(unsigned char)(10+i),20,
            (unsigned char)(GAM_C_Active|(i ? GAM_C_Always : 0)),0,0,heroes+i};
        heroes[i].obj=(tdstEngineObject){hero_brain+i,&heroes[i].st};
        heroes[i].hGlobalMatrix=positions+i;
        bound[i]=(active&(1u<<i)) ? heroes+i : NULL;
        identities[i]=(unsigned long)(100+i);
        connections[i]=(unsigned long)(200+i);
        leases[i]=UINT64_C(0x100000001)+(unsigned)i;
    }
    memset(initial,0,sizeof initial);
    initial[0]=1;
    radius=(float)p->radius;
    memcpy(initial+4,&radius,sizeof radius);
    if (!strcmp(p->level,"Earth_20")) seed=&gate;
    memcpy(initial+76,&seed,sizeof seed);
    initial[165]=1;
    initial[164]=(char)p->previous;
    initial[163]=1;
    initial[162]=(char)p->selector;
    memcpy(live,initial,sizeof live);
    c[0]=(AI_tdstComport){&one,1};
    c[2]=(AI_tdstComport){&three,1};
    c[4]=(AI_tdstComport){&five,1};
    c[3]=(AI_tdstComport){&four,1};
    c[1]=(AI_tdstComport){two,34};
    two[0].p_stNodeInterpret=prefix;
    two[33].p_stNodeInterpret=tail;
    two[p->rule-1].p_stNodeInterpret=choice;
    load(init,oso_staged_init);
    load(entry,oso_staged_entry);
    load(wait_rule,oso_staged_wait);
    load(follow,oso_staged_follow);
    load(prefix,oso_staged_prefix);
    load(choice,p->rule==2 ? oso_staged_forest : oso_staged_exit);
    load(tail,oso_staged_tail);
}

static int target(AI_tdstNodeInterpret *n)
{
    int i;
    assert(n->eType==23 && !n->uwNodeToSkip);
    for (i=0;i<4;i++) if (n->uParam.p_stEngObjValue==&heroes[i].obj) return i;
    abort();
}

static void change(AI_tdstNodeInterpret *n)
{
    ai.p_stPrevComport=ai.p_stCurrentComport;
    ai.p_stCurrentComport=n->uParam.pComport;
}

/* Model the native branch and return points using the actual rewritten
 * operands. Only the fixture interpreter changes behaviors, moves or HP. */
static AI_tdstNodeInterpret *fn_p_stIntelligenceEvalTreeEngine(
    HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n,AI_tdstGetSetParam *value)
{
    HIE_tdstSuperObject *link;
    int i;
    assert(actor==&gate && oso_staged_running && g_stEngineStructure.g_hMainActor==heroes);
    assert(n!=entry && n!=wait_rule && n!=follow && n!=prefix);
    value->executed=1;
    steps++;
#define STEP(index) do { if (!oso_staged_step(actor,n+(index))) return n+(index); } while (0)
    STEP(0);
    if (ai.p_stCurrentComport==c+2) {
        i=target(n+3);
        if ((cadence&1) || !(sqrtf(MTH3D_M_xSqrVector(positions+i))<(float)p->radius)) return n+54;
        STEP(6);
        gate.st.ulCustomBits|=1ul<<27;
        STEP(9);
        vars[target(n+11)][515]=0;
        assert(n[16].uParam.p_stEngObjValue==&camera.obj && n[24].uParam.p_stEngObjValue==&global.obj);
        STEP(34);
        change(n+35);
    } else if (ai.p_stCurrentComport==c+4) {
        STEP(5);
        STEP(11);
        if ((cadence&3) || (!ground[target(n+14)] && vars[target(n+18)][519]!=25)) return n+78;
        STEP(22);
        assert(n[25].uParam.p_stEngObjValue==&model.obj);
        link=spawn_mode==1 ? NULL : pool;
        if (link) {
            child_pos=positions[target(n+27)];
            generator[0]=spawn_mode==2 ? &global : actor;
            if (spawn_mode!=3) oso_staged_allocated(link,actor);
        }
        memcpy(live+76,&link,sizeof link);
        STEP(29);
        if (!fn_ucIsAlwaysGeneratedByMe(link,actor)) return n+78;
        STEP(33);
        vars[target(n+35)][515]=0;
        STEP(38);
        vars[target(n+40)][519]=0;
        STEP(48);
        facing=target(n+52);
        STEP(68);
        intels[target(n+69)].p_stCurrentComport=n[70].uParam.pComport;
        if (disrupt) leases[target(n+69)]++;
        STEP(71);
        responses[target(n+72)].p_stCurrentComport=n[73].uParam.pComport;
        STEP(76);
        change(n+77);
    } else if (ai.p_stCurrentComport==c+3) {
        STEP(10);
        memcpy(&link,live+76,sizeof link);
        if (fn_ucIsAlwaysGeneratedByMe(link,actor)) {
            STEP(14);
            positions[target(n+15)]=child_pos;
            moves++;
            STEP(20);
            if ((cadence&3) || !complete) return n+36;
            STEP(31);
            change(n+32);
        } else {
            STEP(34);
            change(n+35);
        }
    } else {
        assert(ai.p_stCurrentComport==c+1);
        g_stEngineStructure.ucPreviousLevel=(unsigned char)live[164];
        g_stEngineStructure.ucExitIdToQuitPrevLevel=live[163];
        STEP(3);
        i=target(n+4);
        if (!skip_hp) {
            heroes[i].st.ucSaveHitPoints=heroes[target(n+6)].st.ucHitPoints;
            oso_staged_saved(&heroes[i].obj,heroes[i].st.ucSaveHitPoints);
        }
        STEP(7);
        STEP(12);
    }
#undef STEP
    return n;
}

static int run(void)
{
    AI_tdstGetSetParam value={0};
    AI_tdstNodeInterpret *n=ai.p_stCurrentComport->p_stRules->p_stNodeInterpret;
    int result;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_ucNRule=1;
    result=oso_staged_rule(&gate,&ai,n,&value,1);
    assert(!oso_staged_running && !oso_staged_run);
    if (result>0) assert(value.executed);
    assert(entry[3].eType==0 && entry[11].uParam.p_stEngObjValue==&heroes[0].obj &&
           wait_rule[14].eType==0 && wait_rule[69].uParam.p_stEngObjValue==&heroes[0].obj &&
           follow[15].eType==0 && prefix[4].uParam.p_stEngObjValue==&heroes[0].obj);
    return result;
}

static void start(unsigned profile,int i)
{
    setup(profile,15);
    range_seat=0;
    positions[i].x=0.25f;
    assert(run()==1 && oso_staged.phase==5 && oso_staged.seat==i+1 && vars[i][515]==0);
    assert(range_seat==(unsigned)i+1);
    ground[i]=1;
}
static void animate(void)
{
    start(0,1);
    assert(run()==1 && oso_staged.phase==4);
}
static void dispatch(void)
{
    AI_tdstGetSetParam unused={0};
    assert(run()==1 && oso_staged.prefix);
    g_ucNRule=p->rule;
    assert(oso_staged_rule(&gate,&ai,choice,&unused,1)==0);
}
static int request(void)
{ return oso_staged_allow(&gate,choice+(p->rule==2 ? 33 : 7),1,p->destination); }
static void ready(void)
{
    animate();
    complete=1;
    assert(run()==1 && oso_staged.phase==2);
    dispatch();
}

int main(void)
{
    unsigned i;
    HIE_tdstSuperObject *other=pool+1;
    AI_tdstGetSetParam unused={0};
    for (i=0;i<sizeof oso_staged_profiles/sizeof *oso_staged_profiles;i++) {
        int who=(int)(i%4);
        if (!strcmp(oso_staged_profiles[i].level,"GLob_10")) {
            HIE_tdstSuperObject cine={0};
            cine.st.otObjectPersonalType=74; /* #75 owns the first-clear request. */
            setup(i,15);
            assert(p->uid==82 && p->selector==205 && p->rule==26);
            positions[who].x=0.25f;
            assert(run()<0 && !oso_staged.phase && !steps && !request());
            assert(oso_staged_allow(&cine,tail+12,1,"glob_20"));
            replay_ok=1;
            start(i,who);
            replay_ok=0;
            assert(run()<0 && !generator[0]);
            replay_ok=1;
        }
        start(i,who);
        assert(run()==1 && oso_staged.phase==4 && facing==who);
        assert(child_pos.x==0.25f && intels[who].p_stCurrentComport==actions+10 &&
               responses[who].p_stCurrentComport==reflex+1);
        complete=1;
        assert(run()==1 && oso_staged.phase==2);
        dispatch();
        assert(heroes[who].st.ucSaveHitPoints==10+who && request() && !request());
    }
    assert(replay_ok);
    replay_ok=0;
    start(15,2);
    {
        HIE_tdstSuperObject second=gate;
        second.st.otObjectPersonalType=18;
        assert(oso_staged_rule(&second,&ai,entry,&unused,1)<0);
        assert(oso_staged.controller==&gate && oso_staged.seat==3);
    }
    assert(run()==1 && oso_staged.phase==4);
    complete=1;
    assert(run()==1 && oso_staged.phase==2);
    dispatch();
    g_stEngineStructure.lSubMapNumber=0x20000;
    assert(!request());
    oso_staged_tick();
    assert(!oso_staged.phase);
    /* If2 and strict radius, dead template, dead and vacant slots. */
    setup(0,15); positions[1].x=5;
    assert(run()==1 && !oso_staged.phase && !gate.st.ulCustomBits);
    positions[1].x=4; cadence=1;
    assert(run()==1 && !oso_staged.phase && vars[1][515]);
    setup(0,15); positions[0].x=0; dead=1; terminal=2; fresh=4;
    positions[1].x=1; positions[2].x=2;
    assert(run()==1 && !oso_staged.phase);
    positions[3].x=4;
    assert(run()==1 && oso_staged.seat==4 && vars[0][515]);
    setup(0,15);
    for (i=0;i<4;i++) positions[i].x=1;
    assert(run()==1 && oso_staged.seat==1);
    setup(0,10); positions[0].x=0; positions[1].x=2; positions[3].x=1;
    assert(run()==1 && oso_staged.seat==4 && vars[0][515]);
    /* Distant entrant stays pinned. P1 or another survivor cannot supply
     * the ground test, swimming state, child origin, facing, motion or HP. */
    positions[3].x=38; positions[1].x=0;
    ground[0]=ground[1]=1; vars[0][519]=25;
    assert(run()==1 && oso_staged.phase==5 && !generator[0]);
    vars[3][519]=25; cadence=2;
    assert(run()==1 && !generator[0]);
    cadence=0; spawn_mode=1;
    assert(run()==1 && oso_staged.phase==5 && vars[3][519]==25);
    spawn_mode=2;
    assert(run()==1 && oso_staged.phase==5 && vars[3][519]==25);
    spawn_mode=0;
    assert(run()==1 && oso_staged.phase==4 && facing==3 && child_pos.x==38);
    assert(vars[0][519]==25 && !vars[3][519] && intels[0].p_stCurrentComport==actions);
    child_pos.x=56;
    assert(run()==1 && moves==1 && positions[3].x==56 && positions[1].x==0);
    complete=1; cadence=1;
    assert(run()==1 && oso_staged.phase==4);
    cadence=0;
    assert(run()==1 && oso_staged.phase==2);
    dispatch();
    assert(!heroes[0].st.ucSaveHitPoints && heroes[3].st.ucSaveHitPoints==13 && request());
    /* Loss is native only after a real owned child. No replacement can
     * donate its done flag, even in the same pool slot. */
    animate(); generator[0]=NULL;
    assert(run()==1 && oso_staged.phase==2 && !moves);
    dispatch(); assert(request());
    animate(); memcpy(live+76,&other,sizeof other);
    assert(run()<0 && !moves && !request());
    animate(); oso_staged_allocated(pool,&gate); complete=1;
    assert(run()<0 && !moves);
    start(0,1); spawn_mode=3; assert(run()<0 && !moves);
    start(0,1); disrupt=1; assert(run()<0 && responses[1].p_stCurrentComport==reflex);
    start(0,1); dead=2; assert(run()<0 && !generator[0]);
    start(0,1); reconnect=1; oso_staged_tick(); reconnect=0;
    assert(run()<0 && !generator[0]);
    animate(); leases[1]+=UINT64_C(0x100000000); assert(run()<0 && !moves);
    animate(); connections[1]++; assert(run()<0 && !moves);
    animate(); identities[1]++; assert(run()<0 && !moves);
    animate(); bound[1]=NULL; assert(run()<0 && !moves);
    animate(); g_stEngineStructure.g_hNextMainActor=&camera; assert(run()<0);
    animate(); oso_staged_reset(); assert(run()<0 && !request());
    /* Scope, exact controller, unavailable or altered script. */
    setup(0,0); assert(run()<0 && !steps);
    setup(0,3); client=1; assert(run()==0 && request());
    setup(0,3); g_stEngineStructure.szLevelName="Seat_10"; assert(run()==0 && request());
    setup(0,3); gate.st.ulCustomBits=GAM_C_CustBitNoAI; assert(run()<0 && !steps);
    setup(0,3); gate.st.otObjectModelType++; assert(run()<0);
    setup(0,3); personal="other"; assert(run()<0);
    setup(0,3); gate.hNextBrotherDyn=&global; global.st.otObjectPersonalType=37; assert(run()<0);
    setup(0,3); live[165]=0; assert(run()<0);
    setup(0,3); live[161]=1; assert(run()<0);
    setup(0,3); wait_rule[18].uParam.p_stEngObjValue=&camera.obj; assert(run()<0);
    setup(0,3); follow[24].uParam.p_stModel=NULL; assert(run()<0);
    setup(0,3); wait_rule[70].uParam.pComport=actions; assert(run()<0);
    setup(0,3); entry[0].eType=8; assert(run()<0);
    setup(0,3); choice[5].ucDepth++; assert(run()<0);
    setup(0,3); ai.p_stCurrentComport=c+1; ai.p_stPrevComport=c+3; assert(run()<0 && !request());
    setup(0,3); assert(oso_staged_rule(&gate,&ai,entry,&unused,0)<0);
    setup(0,3); positions[1].x=0; hero_mem[1].p_cDsgMemBuffer=vars[0];
    assert(run()==1 && !oso_staged.phase);
    /* Reject stale, duplicate, foreign or mismatched ChangeMap sites. */
    animate(); complete=1; assert(run()==1);
    skip_hp=1; heroes[1].st.ucSaveHitPoints=11; assert(run()<0 && !request());
    ready(); assert(!oso_staged_allow(&gate,choice+6,1,p->destination) && !request());
    ready(); assert(!oso_staged_allow(&global,choice+7,1,p->destination));
    ready(); assert(!oso_staged_allow(&gate,choice+7,0,p->destination));
    ready(); assert(!oso_staged_allow(&gate,choice+7,1,"other"));
    ready(); choice[6].uParam.szString="other"; assert(!request());
    ready(); g_ucNRule++; assert(!request());
    ready(); g_stEngineStructure.ucPreviousLevel++; assert(!request());
    ready(); g_stEngineStructure.ucExitIdToQuitPrevLevel=0; assert(!request());
    ready(); g_stEngineStructure.stEngineTimer.ulTrameNumber++; assert(!request());
    ready(); heroes[1].st.ucSaveHitPoints=0; assert(!request());
    ready(); connections[1]++; assert(!request());
    ready(); live[162]=3; assert(!request());
    ready(); terminal=2; assert(!request());
    ready(); expected=NULL; assert(!request());
    ready(); registered=0; assert(!request());
    ready(); g_ucIsInMacro=1; assert(!request());
    setup(11,3); choice[8].uParam.lValue=10; assert(run()<0);
    setup(11,3); choice[24].uParam.lValue=843; assert(run()<0);
    start(11,1); assert(run()==1); complete=1; assert(run()==1);
    dispatch(); assert(!oso_staged_allow(&gate,choice+7,1,p->destination));
    start(12,1); assert(run()==1); complete=1; assert(run()==1);
    dispatch(); assert(!oso_staged_allow(&gate,choice+33,1,p->destination));
    start(12,1); assert(run()==1); complete=1; assert(run()==1);
    dispatch(); global.st.otObjectPersonalType=86;
    assert(oso_staged_allow(&global,tail+12,1,"cask_10"));
    assert(!oso_staged_allow(&global,choice+7,1,p->destination));
    printf("staged teleport: %u profiles, native-record fixture passed\n",
           (unsigned)(sizeof oso_staged_profiles/sizeof *oso_staged_profiles));
    return 0;
}
