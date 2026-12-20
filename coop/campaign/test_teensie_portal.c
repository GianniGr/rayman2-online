/* Combined C11 fixture. Feed with campaign.teensie_portal_profiles --test.
 * The node layouts come from the installed images. The command stub models
 * the interpreter's branch/recipient callbacks, not playback or a level load. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_CustBitActorHasShadow=256,GAM_C_CustBitNoAI=65536,GAM_C_Active=4,
       GAM_C_Always=16,GAM_C_DesactivateAtAll=1,E_EM_ModePlaying=1,E_EM_ModeChangeLevel=2,
       GAM_C_AlwaysActive=64,GAM_C_CustBitUsesTransparencyZone=2097152,
       GAM_C_CustBitOutOfVisibility=2048,OSO_ENCOUNTER_DEFEATED=5 };
typedef struct { unsigned short uwNumOfA3dGENERAL,uwNumberOfFrames; } tdstAnim3d,*tdxHandleToState;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    union { int32_t lValue; unsigned long ulValue; struct Engine *p_stEngObjValue; void *pComport,*tdxstHandleToState;
            const char *szString; } uParam;
    int uwNodeToSkip,ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules,*p_stSchedule; int ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stPrevComport,*p_stCurrentComport,*table; void *p_stCurrentSchedule;
                 int count; void *p_stActionTable; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; int ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBufferInit,*p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstDsgMem *p_stDsgMem; AI_tdstIntelligence *p_stIntelligence,*p_stReflex; } AI_tdstMind;
typedef struct { int otObjectPersonalType,otObjectFamilyType,otObjectModelType,ucMiscFlags;
    unsigned long ulCustomBits;
    unsigned char ucHitPoints,ucSaveHitPoints;
    HIE_tdstSuperObject *h_SuperObject;
    int ucTransparencyZoneMin,ucTransparencyZoneMax;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; int angle; } POS_tdstCompletePosition;
typedef struct { MTH3D_tdstVector scale; void *card; int angle; } DNM_tdstDynamics;
typedef struct { void *state; int frequency; } Draw;
typedef struct Engine { Std *h_StandardGame; Draw *h_3dData; int *h_CollSet; DNM_tdstDynamics *h_Dynam;
                        AI_tdstMind *mind; } tdstEngineObject;
struct Super {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    POS_tdstCompletePosition *hGlobalMatrix,pose;
    unsigned long ulFlags;
    tdstEngineObject obj;
    AI_tdstIntelligence ai;
    AI_tdstDsgMem mem;
    AI_tdstMind brain;
    Std st;
    Draw draw;
    DNM_tdstDynamics dyn;
    int zone;
    char vars[523];
};
typedef struct {
    HIE_tdstSuperObject *world,*actor,*hero,*main;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    tdstEngineObject *recipient;
    Std *standard;
    Draw *draw;
    char *vars;
    unsigned long owner,connection;
    uint64_t lease;
    unsigned seat;
    long submap;
} OsoFade;
typedef struct {
    HIE_tdstSuperObject *hero,*controller,*world,*primary;
    tdstEngineObject *object;
    AI_tdstMind *mind,*base;
    AI_tdstComport *table,*actions,*reflex;
    uint64_t lease;
    unsigned long owner,connection;
    int seat;
} OsoStaged;
#define RAYMAN2_AI_WPGRAPHE_H
typedef void *WP_tdhWayPoint;
typedef struct GraphNode { struct GraphNode *next; WP_tdhWayPoint m_hWayPoint; } GraphNode,*WP_tdhGraphNode;
typedef struct { GraphNode *m_hListOfNode; } Graph,*WP_tdHandleOfGraph;
#define LST2_M_DynamicGetFirstElement(a) (*(a))
#define LST2_M_DynamicGetNextElement(a) ((a)->next)
#define POS_fn_vGetTranslationVectorReadOnly(mat) (&(mat)->pos)
#define MTH3D_M_vSubVector(out,a,b) ((out)->xX=(a)->xX-(b)->xX)
#define MTH3D_M_xSqrVector(d) ((d)->xX*(d)->xX)
#define fn_h3dDataGetFirstStateOfAction(d) ((d)->state)
#define fn_p_stGetAnimInState(a) ((tdxHandleToState)(a))
#define oso_party_paused() 0
#define oso_hero_terminal(h) (!(h)->st.ucHitPoints)
#define oso_campaign_live(n) live
#define oso_fresh_clones() fresh
#define oso_staged_connection(i) connections[(i)-1]
typedef int AI_tdstGetSetParam;
static struct {
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    int eEngineMode,xDemoMode,ucPreviousLevel,ucExitIdToQuitPrevLevel;
    long lSubMapNumber;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static struct { int active; } oso_world_preview;
static HIE_tdstSuperObject world,gate,heroes[4],camera,*gp_stDynamicWorld=&world,*bound[4];
static AI_tdstIntelligence *g_p_stIntelligence;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,oso_visit_started=1,oso_stage;
static int client,reconnecting,observed;
static unsigned live,fresh;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned long ids[4],connections[4];
static uint64_t leases[4];
static const char *personal,*level;
#define MTH_C_InfinitPlus 1e30f
#define HIE_fn_hGetSuperObjectObject(h) (&(h)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(h) ((h)->hGlobalMatrix)
#define M_GetMSHandle(h,t) ((h)->obj.h_##t)
#define POS_fn_p_stGetTranslationVector(mat) (&(mat)->pos)
#define fn_p_stDynamGetDynamics(h) (h)
#define DNM_M_p_stDynamicsGetScaleX(d) ((d)->scale.xX)
#define DNM_M_p_stDynamicsGetScaleY(d) ((d)->scale.xY)
#define DNM_M_p_stDynamicsGetScaleZ(d) ((d)->scale.xZ)
#define DNM_M_vDynamicsSetScale(d,a,b,c) ((d)->scale=(MTH3D_tdstVector){a,b,c})
#define DNM_M_vDynamicsSetChangeScale(d,x) ((void)0)
#define DNM_M_pDynamicsGetCurrentIdCard(d) ((d)->card)
#define DNM_fn_vChangeIdCard(d,c) ((d)->card=(c))
#define MEC_vImposeRotationMatrix(d,m) ((d)->angle=(m)->angle)
#define MEC_vInitTranslation(d,h,v) ((h)->pose.pos=*(v))
#define CS_fn_eGetPrivilegedActivationZone(t,c,i) (*(int *)(c))
#define CS_fn_vSetPrivilegedActivationZone(t,c,i,z) (*(int *)(c)=(z))
#define fn_h3dDataGetCurrentState(d) ((d)->state)
#define fn_hGetStateMechanicsIdCard(s) (s)
#define PLA_fn_bSetNewState(h,s,a,b,c) (((h)->draw.state=(s))!=NULL)
#define fn_v3dDataSetBrainComputationFrequency(d,f) ((d)->frequency=(f))
#define fn_vStandardGameSetCustomBits(st,b) ((st)->ulCustomBits=(b))
#define fn_vStandardGameSetHitPointsInit(st,v) ((st)->ucSaveHitPoints=(v))
#define oso_world_required() 1
#define oso_life_wiped() (!live)
#define oso_reconnecting() reconnecting
#define oso_scene_active() 0
#define oso_control_sequence() 0
#define oso_fade_paused() 0
#define oso_seat() client
#define oso_player_actor(i) bound[(i)-1]
#define oso_owner_id(i) ids[i]
#define oso_actor_generation(i) leases[(i)-1]
#define oso_direct_connection(i) connections[(i)-1]
#define oso_director_host() (!client && g_stEngineStructure.eEngineMode==E_EM_ModePlaying)
#define oso_director_map_equal(a,b) (!strcmp(a,b))
#define fn_szFindPersonalTypeNameOfPersonalType(id) personal
#define oso_type_label(buf,id,model) strcpy(buf,(model) ? "YAM_PastilleVer" : "pastille")
#define oso_std_camera_operand(n) ((n)->uParam.p_stEngObjValue==&camera.obj)
#define oso_ai_observe(actor,rule,label,seat) (observed=(seat))
#define getenv(key) (!strcmp(key,"OSO_EXPECT_MAP") ? level : "1")
static Std *oso_std(HIE_tdstSuperObject *h) { return h ? &h->st : NULL; }
static AI_tdstMind *oso_staged_mind(tdstEngineObject *o) { return o ? o->mind : NULL; }
static AI_tdstComport *oso_staged_table(AI_tdstIntelligence *a,int count)
{ return a && a->count==count ? a->table : NULL; }
static int fn_ucChangeComportIntell(AI_tdstIntelligence *a,AI_tdstComport *to)
{ a->p_stPrevComport=a->p_stCurrentComport; a->p_stCurrentComport=to; return 1; }
static int oso_fade_connected(OsoFade *s) { return s->connection && s->connection==connections[s->seat-1]; }
static int oso_eco_live(OsoFade *s)
{
    unsigned i=s->seat-1;
    return i<4 && (live&(1u<<i)) && s->hero==bound[i] && ids[i]==s->owner &&
           leases[i]==s->lease && s->standard->ucHitPoints && s->main==g_stEngineStructure.g_hMainActor;
}
static int oso_staged_live(OsoStaged *s)
{
    unsigned i=(unsigned)s->seat-1;
    return i<4 && ((live&~fresh)&(1u<<i)) && s->hero==bound[i] && ids[i]==s->owner &&
           leases[i]==s->lease && s->hero->st.ucHitPoints && s->primary==g_stEngineStructure.g_hMainActor;
}
enum BindFault { NORMAL, OWNER, LEASE, SOCKET, CONTACT, DANCE_LOCK, DANCE_RELEASE };
static enum BindFault race;
static int oso_fade_body(OsoFade *s,unsigned seat,unsigned eligible,int bind)
{
    unsigned i=seat-1;
    HIE_tdstSuperObject *h=bound[i];
    assert(bind);
    if (!(eligible&(1u<<i)) || !h || !h->st.ucHitPoints) return 0;
    if (race==OWNER) ids[i]++;
    if (race==LEASE) leases[i]+=UINT64_C(1)<<32;
    if (race==SOCKET) connections[i]++;
    s->hero=h; s->recipient=&h->obj; s->standard=&h->st; s->vars=h->vars;
    s->draw=&h->draw; s->lease=leases[i]; s->owner=ids[i]; s->seat=seat;
    return 1;
}
static int oso_fade_choose_except(OsoFade *s,unsigned long blocked_bits)
{
    float best=MTH_C_InfinitPlus;
    unsigned i;
    for (i=0;i<4;i++) {
        HIE_tdstSuperObject *h=bound[i];
        if (!h || (h->st.ulCustomBits&blocked_bits) || h->pose.pos.xX>=best ||
            !oso_fade_body(s,i+1,live&~fresh,1)) continue;
        best=h->pose.pos.xX;
    }
    return !!s->seat;
}
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,int *);
static HIE_tdstSuperObject *oso_ly_find(int,int,int,const char *);
#include "oso_teensie_escort.h"
#include "oso_teensie_portal.h"

static AI_tdstNodeInterpret trees[7][84],init[74];
static Rule rules[7][2];
static AI_tdstComport portal[7],actions[46];
static AI_tdstDsgVarInfo fields[]={{57,0,0},{0,7,0},{4,7,0},{8,5,0},{12,5,0},{16,5,0},
    {20,11,0},{32,9,0},{36,5,0},{40,7,0},{44,11,0},{56,0,0}},hero_fields[115];
static AI_tdstDsgVar schema={fields,58,12},*desc=&schema,base={hero_fields,523,115},*ray=&base;
static char initial[58];
static int animation,prior;
static const OsoTPProfile *p;
enum Fault { NONE, RANGE_ORIGIN, CENTER_ORIGIN, BAD_MOVE, SKIP_SAVE, WRONG_READ, WRONG_HP,
             AFTER_SAVE, WRONG_PAIR, BAD_CURSOR, BAD_LITERAL, BAD_AUTO, VETO };
static enum Fault fault;
static int scheduled,shrink,elapsed,asks,hp_writes;

static void load(void)
{
    int i,k;
    for (k=0;k<74;k++) init[k].ucDepth=4;
    init[73].eType=24;
    init[73].uParam.tdxstHandleToState=&animation;
    rules[0][0].p_stNodeInterpret=init;
    for (i=0;i<7;i++) {
        portal[i]=(AI_tdstComport){rules[i],NULL,(i==1 || i==2 || i==5) ? 2 : 1};
        rules[oso_tp_rules[i].phase-1][oso_tp_rules[i].rule-1].p_stNodeInterpret=trees[i];
        for (k=0;k<oso_tp_rules[i].count;k++) {
            AI_tdstNodeInterpret *n=trees[i]+k;
            unsigned arg;
            assert(scanf("%d%d%u",&n->ucDepth,&n->eType,&arg)==3);
            n->uwNodeToSkip=71;
            switch (n->eType) {
            case 20: n->uParam.szString=k==82 ? "raycap" : "mapmonde"; break;
            case 23: n->uParam.p_stEngObjValue=i==TP_TURN || i==TP_CAMERA ? &camera.obj : &heroes->obj; break;
            case 24: n->uParam.tdxstHandleToState=&animation; break;
            case 28: n->uParam.pComport=k==51 ? actions+10 :
                portal+(k==13 ? 1 : k==29 ? 6 : k==71 ? 2 : 5); break;
            default: n->uParam.lValue=(int32_t)arg;
            }
        }
    }
}

static void setup(unsigned index,unsigned mask)
{
    int i;
    float radius[2];
    oso_teensie_reset();
    race=NORMAL;
    fresh=0;
    p=oso_tp_profiles+index;
    personal=p->name;
    level=p->level;
    oso_tp=(OsoTP){0};
    gate=(HIE_tdstSuperObject){0};
    g_stEngineStructure.szLevelName=level;
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.ucPreviousLevel=22;
    g_stEngineStructure.ucExitIdToQuitPrevLevel=4;
    world.hFirstElementDyn=&gate;
    gate.st=(Std){p->uid-1,p->family,p->model,GAM_C_Active,0,0,0,&gate};
    gate.hFatherDyn=&world;
    gate.hGlobalMatrix=&gate.pose;
    gate.obj=(tdstEngineObject){&gate.st,&gate.draw,&gate.zone,&gate.dyn,&gate.brain};
    gate.brain=(AI_tdstMind){&gate.mem,&gate.ai,NULL};
    gate.ai=(AI_tdstIntelligence){portal,portal+6,portal,NULL,7};
    gate.mem=(AI_tdstDsgMem){&desc,initial,gate.vars};
    g_p_stIntelligence=&gate.ai;
    radius[0]=p->inner; radius[1]=p->outer;
    memcpy(initial,radius,8); memcpy(initial+8,&p->delay,4); memcpy(initial+12,&p->previous,4);
    initial[16]=1;
    memcpy(gate.vars,initial,58);
    radius[1]+=radius[0];
    memcpy(gate.vars,radius,8);
    hero_fields[9]=(AI_tdstDsgVarInfo){519,2,0};
    hero_fields[16].ulOffsetInDsgMem=515;
    hero_fields[57].ulOffsetInDsgMem=505;
    hero_fields[99].ulOffsetInDsgMem=491;
    for (i=0;i<4;i++) {
        HIE_tdstSuperObject *h=heroes+i;
        *h=(HIE_tdstSuperObject){0};
        bound[i]=(mask&(1u<<i)) ? h : NULL;
        leases[i]=((uint64_t)1<<34)+i; ids[i]=101+i; connections[i]=400+i;
        h->hFatherDyn=&world; h->hGlobalMatrix=&h->pose; h->pose.pos.xX=40.0f+i;
        h->obj=(tdstEngineObject){&h->st,&h->draw,&h->zone,&h->dyn,&h->brain};
        h->brain=(AI_tdstMind){&h->mem,&h->ai,NULL};
        h->ai=(AI_tdstIntelligence){actions,actions+1,actions,NULL,46};
        h->mem=(AI_tdstDsgMem){&ray,NULL,h->vars};
        h->st=(Std){0,0,0,GAM_C_Active,GAM_C_CustBitActorHasShadow,(unsigned char)(21+i),7,h};
        h->zone=1; h->draw.state=&prior; h->dyn.scale=(MTH3D_tdstVector){1,2,3};
    }
    live=mask;
    client=observed=reconnecting=scheduled=shrink=elapsed=asks=hp_writes=0;
    fault=NONE;
}

#define STEP(k) do { if (!oso_tp_step(actor,n+(k))) return; } while (0)
static void eval_portal(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n,int *out)
{
    HIE_tdstSuperObject *h=oso_tp.who.hero;
    int i,site=oso_tp.site;
    float d=h->pose.pos.xX;
    assert(actor==&gate && oso_tp_running && n!=trees[site]);
    *out=1;
    for (i=0;i<oso_tp_rules[site].count;i++) {
        assert(!n[i].uwNodeToSkip && trees[site][i].uwNodeToSkip==71);
        assert(n[i].eType || n[i].uParam.lValue!=12);
        if (n[i].eType==23) assert(n[i].uParam.p_stEngObjValue==
            (site==TP_CAMERA || (site==TP_TURN && i>=16) ? &camera.obj : &h->obj));
    }
    STEP(0);
    switch (site) {
    case TP_RANGE:
        oso_tp_sample(actor,actor,fault==RANGE_ORIGIN ? heroes : h,n+4,0,d);
        if (race==CONTACT) connections[oso_tp.who.seat-1]+=20;
        if (d<p->inner+p->outer) { STEP(6); STEP(12); fn_ucChangeComportIntell(&gate.ai,portal+1); }
        break;
    case TP_NEAR:
        STEP(13); oso_tp_sample(actor,actor,h,n+17,0,d); STEP(17);
        if (d>p->inner+p->outer) { STEP(28); fn_ucChangeComportIntell(&gate.ai,portal+6); }
        break;
    case TP_CENTER:
        STEP(9); assert(oso_tp_motion(actor,actor,n+10,165)); STEP(13);
        if (!scheduled || elapsed<p->delay || h->vars[519]==19) break;
        STEP(18); oso_tp_sample(actor,fault==CENTER_ORIGIN ? heroes : h,actor,n+30,1,d);
        if (!(d<p->inner)) break;
        STEP(32); STEP(38); h->st.ulCustomBits|=GAM_C_CustBitNoAI;
        STEP(43); h->st.ulCustomBits&=~256ul;
        STEP(53); h->draw.state=&animation;
        STEP(64); h->zone=2;
        STEP(70); fn_ucChangeComportIntell(&gate.ai,portal+2);
        break;
    case TP_TURN:
        assert(oso_tp_motion(actor,actor,n+1,165)); STEP(4);
        assert(oso_tp_motion(actor,h,n+7,166)); h->dyn.angle=120; STEP(14);
        break;
    case TP_SHRINK:
        STEP(9); STEP(18);
        if (shrink) {
            STEP(23); assert(oso_tp_motion(actor,h,n+26,173));
            h->dyn.scale=(MTH3D_tdstVector){.3f,.3f,.3f}; STEP(30);
            if (!oso_tp_motion(actor,fault==BAD_MOVE ? heroes : h,n+38,200)) return;
            h->pose.pos.xX=.5f;
        } else {
            STEP(39);
            g_stEngineStructure.ucPreviousLevel=p->previous;
            g_stEngineStructure.ucExitIdToQuitPrevLevel=1;
            STEP(42); STEP(69); gate.ulFlags|=2; STEP(72); h->ulFlags|=2;
            STEP(80); fn_ucChangeComportIntell(&gate.ai,portal+5);
        }
        break;
    case TP_CAMERA: STEP(5); STEP(10); break;
    case TP_EXIT:
        assert(oso_tp_motion(actor,h,n+3,200)); h->pose.pos.xX=0; STEP(3);
        if (elapsed<1000) break;
        STEP(8); h->st.ulCustomBits&=~65536ul;
        STEP(13); oso_tp_read(actor,n+17,fault==WRONG_READ ? &heroes->obj : &h->obj,h->st.ucHitPoints);
        if (fault!=SKIP_SAVE && oso_tp_hp(actor,n+17,fault==WRONG_HP ? &heroes->obj : &h->obj,h->st.ucHitPoints)) {
            h->st.ucSaveHitPoints=h->st.ucHitPoints;
            hp_writes++;
            oso_tp_saved(actor,n+17,&h->obj,h->st.ucHitPoints);
        }
        if (fault==AFTER_SAVE) connections[1]++;
        if (fault==WRONG_PAIR) g_stEngineStructure.ucPreviousLevel=33;
        STEP(17); STEP(81);
        if (oso_tp_allow(actor,n+(fault==BAD_CURSOR ? 82 : 83),fault!=BAD_AUTO,
                         n[fault==BAD_LITERAL ? 79 : 82].uParam.szString) && fault!=VETO) {
            asks++;
            g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
        }
        break;
    }
}
#undef STEP

static int run(int site)
{
    int out=0;
    g_ucNRule=oso_tp_rules[site].rule;
    return oso_tp_rule(&gate,&gate.ai,trees[site],&out,1);
}
static void frame(int first)
{
    g_stEngineStructure.stEngineTimer.ulTrameNumber++;
    oso_teensie_tick();
    oso_tp_tick();
    assert(run(first)==1 && run(first+1)==1);
}
static void approach(void)
{
    heroes[1].pose.pos.xX=1;
    assert(run(TP_RANGE)==1 && observed==2);
    heroes[0].pose.pos.xX=heroes[2].pose.pos.xX=0;
    scheduled=1; elapsed=p->delay;
    frame(TP_NEAR);
    assert(oso_tp.locked && oso_tp.who.seat==2 && !oso_tp_template_busy());
    shrink=1;
    frame(TP_TURN);
    assert(heroes[1].dyn.scale.xX==.3f && heroes[1].pose.pos.xX==.5f);
    shrink=0;
}
static void departed(void)
{
    frame(TP_TURN);
    elapsed=999;
    frame(TP_CAMERA);
    assert(!asks && !hp_writes && oso_tp_pair(&oso_tp));
    elapsed=1000;
}
static void restored(void)
{
    HIE_tdstSuperObject *h=heroes+1;
    assert(!asks && !oso_tp.who.seat && h->st.ulCustomBits==256 && h->zone==1 &&
           !h->ulFlags && h->st.ucSaveHitPoints==7 && h->dyn.angle==0 && h->draw.state==&prior &&
           h->dyn.scale.xX==1 && h->dyn.scale.xY==2 && h->dyn.scale.xZ==3 &&
           h->pose.pos.xX==1 && gate.ai.p_stCurrentComport==portal+6 && !gate.ulFlags);
    assert(heroes->st.ucSaveHitPoints==7 && heroes->st.ulCustomBits==256);
}

/* Same world, actors, relay generations and d1 pointer on both sides.
 * The detailed waits and movement branches are in test_teensie_escort.c. */
static HIE_tdstSuperObject npc,trigger;
static AI_tdstNodeInterpret escort_nodes[24][80];
static Rule escort_rules[24];
static AI_tdstComport behaviors[13],reflexes[16];
static AI_tdstIntelligence reflex;
static tdstAnim3d dance={164,115},idle={0,15},npc_action={1,10};
static GraphNode points[31];
static Graph graph={points},*network=&graph;
static const OsoTeensieProfile *escort;
static int repeat;

static HIE_tdstSuperObject *oso_ly_find(int uid,int fam,int model,const char *name)
{
    HIE_tdstSuperObject *so=uid==escort->npc.uid ? &npc : uid==escort->portal.uid ? &gate : &trigger;
    return so->st.otObjectPersonalType==uid-1 && so->st.otObjectFamilyType==fam &&
           so->st.otObjectModelType==model && name ? so : NULL;
}

static void load_escort(void)
{
    unsigned i,j;
    for (i=0;i<13;i++) {
        behaviors[i].p_stRules=escort_rules+oso_teensie_first[i];
        behaviors[i].ucNbRules=oso_teensie_first[i+1]-oso_teensie_first[i];
    }
    for (i=0;i<24;i++) {
        escort_rules[i].p_stNodeInterpret=escort_nodes[i];
        for (j=0;j<oso_teensie_rules[i].length;j++) {
            AI_tdstNodeInterpret *n=escort_nodes[i]+j;
            unsigned long v;
            assert(scanf("%d%d%lu",&n->ucDepth,&n->eType,&v)==3);
            n->uParam.ulValue=v;
            if (n->eType==28) n->uParam.pComport=behaviors+v-1;
            if (n->eType==23) n->uParam.p_stEngObjValue=v==1 ? &heroes->obj : &camera.obj;
            if (n->eType==24) n->uParam.tdxstHandleToState=v==2 ? &dance : v==3 ? &idle : &npc_action;
        }
    }
}

static void setup_chain(unsigned index,int revisit)
{
    static AI_tdstDsgVarInfo info[]={{0,9,0},{4,9,0},{8,17,0},{12,7,0},{16,7,0},
        {20,8,0},{44,2,0},{24,16,0},{28,11,0},{40,7,0}};
    static AI_tdstDsgVar layout={info,45,10},*descriptor=&layout;
    static char cold[80];
    HIE_tdstSuperObject *links[]={&trigger,&gate};
    float radii[2];
    void *seed;
    int i;
    setup(index,14);
    repeat=revisit;
    escort=oso_teensie_profiles+index;
    assert(!strcmp(escort->level,p->level) && !strcmp(escort->portal.name,p->name) &&
           escort->portal.uid==p->uid && escort->portal.family==p->family && escort->portal.model==p->model);
    trigger.st=(Std){escort->trigger.uid-1,escort->trigger.family,escort->trigger.model,GAM_C_Active};
    npc=(HIE_tdstSuperObject){0};
    npc.st=(Std){escort->npc.uid-1,escort->npc.family,escort->npc.model,escort->misc|GAM_C_Active,
        escort->flags,0,0,&npc,escort->low,escort->high};
    npc.hFatherDyn=&world;
    npc.hGlobalMatrix=&npc.pose;
    npc.obj.mind=&npc.brain;
    npc.brain=(AI_tdstMind){&npc.mem,&npc.ai,NULL};
    npc.ai=(AI_tdstIntelligence){behaviors,behaviors,behaviors,NULL,13,&npc.ai};
    npc.mem=(AI_tdstDsgMem){&descriptor,cold,npc.vars};
    reflex.table=reflexes;
    reflex.count=16;
    heroes->brain.p_stReflex=&reflex;
    for (i=0;i<escort->count;i++) points[i]=(GraphNode){i+1<escort->count ? points+i+1 : NULL,points+i};
    seed=escort->seed ? points+escort->seed-1 : NULL;
    radii[0]=(float)escort->follow;
    radii[1]=(float)escort->finish;
    memcpy(cold,links,sizeof links);
    memcpy(cold+2*sizeof(void *),&network,sizeof network);
    memcpy(cold+3*sizeof(void *),radii,sizeof radii);
    memcpy(cold+3*sizeof(void *)+8,&seed,sizeof seed);
    memcpy(npc.vars,cold,sizeof cold);
    heroes[1].pose.pos.xX=1;
}

static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n,int *out)
{
    int b;
    if (actor==&gate) { eval_portal(actor,n,out); return; }
    assert(actor==&npc && n==oso_teensie_run.root);
    b=oso_teensie.phase;
    *out=1;
#define COMMAND(k) assert(oso_teensie_step(actor,n+(k)))
#define EDGE(k) fn_ucChangeComportIntell(&npc.ai,n[k].uParam.pComport)
    COMMAND(0);
    if (b==1 && g_ucNRule==1) {
        gate.st.ucMiscFlags=0;
        oso_teensie_portal(actor,&gate.obj,n+17,0);
    } else if (b==1 && g_ucNRule==3 && repeat) {
        COMMAND(14);
        gate.st.ucMiscFlags=GAM_C_Active;
        oso_teensie_portal(actor,&gate.obj,n+16,1);
        COMMAND(16);
    } else if (b==1 && g_ucNRule==4) EDGE(1);
    else if (b==2) {
        COMMAND(6);
        if (escort->seed) EDGE(35);
        else {
            memcpy(npc.vars+3*sizeof(void *)+8,&points->m_hWayPoint,sizeof(void *));
            EDGE(75);
        }
    } else if (b==8 && g_ucNRule==2) EDGE(12);
    else if (b==6) EDGE(11);
    else if (b==7) EDGE(44);
    else if (b==3) EDGE(34);
    else if (b==9 || b==13) {
        int lock=b==9;
        int i=oso_teensie.cast.seat-1;
        HIE_tdstSuperObject *h;
        assert(i>=0 && i<4);
        h=heroes+i;
        if (race==(lock ? DANCE_LOCK : DANCE_RELEASE)) connections[i]+=10;
        if (!oso_teensie_step(actor,n+(lock ? 30 : 8))) return;
        assert(oso_teensie_ref(actor,n+(lock ? 41 : 11))==&h->obj);
        h->draw.state=lock ? &dance : &idle;
        h->st.ulCustomBits=GAM_C_CustBitActorHasShadow|(lock ? GAM_C_CustBitNoAI : 0);
        h->vars[515]=h->vars[491]=(char)!lock;
        h->vars[505]=(char)lock;
        EDGE(lock ? 60 : 35);
    } else if (b==12) {
        COMMAND(17);
        gate.st.ucMiscFlags=GAM_C_Active;
        oso_teensie_portal(actor,&gate.obj,n+19,1);
        COMMAND(19);
    }
#undef EDGE
#undef COMMAND
}

static int try_play(int phase,int rule)
{
    int result,out=0;
    AI_tdstNodeInterpret *tree=behaviors[phase-1].p_stRules[rule-1].p_stNodeInterpret;
    assert(npc.ai.p_stCurrentComport==behaviors+phase-1);
    g_ucNRule=rule;
    g_p_stIntelligence=&npc.ai;
    result=oso_teensie_rule(&npc,&npc.ai,tree,&out,1);
    if (result==1) assert(out);
    g_p_stIntelligence=&gate.ai;
    return result;
}

static void play(int phase,int rule) { assert(try_play(phase,rule)==1); }

static void dance_ready(unsigned index)
{
    setup_chain(index,0);
    play(1,1); play(1,2); play(1,3); play(1,4); play(2,1);
    assert(oso_teensie.cast.seat==2);
    if (escort->seed) { play(8,1); play(8,2); play(6,1); play(7,1); }
    heroes[2].pose.pos.xX=0;
    play(3,1);
}

static void activate(unsigned index)
{
    dance_ready(index);
    play(9,1);
    /* Even an unexpected active flag cannot bypass pending I13/I12. */
    gate.st.ucMiscFlags=GAM_C_Active;
    assert(oso_teensie.locked && run(TP_RANGE)<0 && !oso_tp.who.seat);
    gate.st.ucMiscFlags=0;
    play(13,1); play(12,1);
    assert(oso_teensie.activated==12 && !oso_teensie.locked);
    npc.st.ucMiscFlags=0;
    observed=0;
}

/* Interrupt the same first clear on both sides of d1 activation. A changed
 * socket keeps the actor, owner and full lease, even within a native rule. */
static void interrupted(unsigned index)
{
    int k;
    for (k=0;k<3;k++) {
        activate(index);
        if (!k) heroes[1].st.ucHitPoints=0;
        if (k==1) {
            oso_teensie_presence(12,ids);
            oso_tp_presence(12,ids);
            bound[1]=NULL;
            live=12;
        }
        if (k==2) connections[1]+=10;
        oso_teensie_tick();
        assert(!oso_teensie.cast.seat && oso_teensie.activated==12);
        /* P3 replaces P2. Its socket changes just after DistanceToPerso.
         * The new socket must not inherit that sample or reserve I2. */
        race=CONTACT;
        assert(run(TP_RANGE)<0 && !oso_tp.who.seat && !observed);
        assert(gate.ai.p_stCurrentComport==portal+6 && !asks && !hp_writes);
        race=NORMAL;
        heroes[2].pose.pos.xX=40;
        heroes[3].pose.pos.xX=0;
        assert(run(TP_RANGE)==1 && observed==4);
        scheduled=1; elapsed=p->delay;
        frame(TP_NEAR); departed(); frame(TP_CAMERA);
        assert(asks==1 && hp_writes==1 && heroes[3].st.ucSaveHitPoints==24 &&
               heroes[2].st.ucSaveHitPoints==7 && heroes[1].st.ucSaveHitPoints==7);
    }
    for (k=0;k<4;k++) {
        dance_ready(index);
        if (k) play(9,1);
        if (k<2) {
            int phase=k ? 13 : 9;
            race=k ? DANCE_RELEASE : DANCE_LOCK;
            assert(try_play(phase,1)<0 && !oso_teensie.cast.seat);
            assert(heroes[1].draw.state==(k ? (void *)&idle : (void *)&prior));
            assert(!heroes[1].vars[515] && !heroes[1].vars[491] && !heroes[1].vars[505]);
            race=NORMAL;
            assert(try_play(phase,1)<0);
        } else {
            if (k==2) heroes[1].st.ucHitPoints=0; /* during dance */
            else {
                play(13,1); /* disconnect after release, before d1 */
                oso_teensie_presence(12,ids);
                bound[1]=NULL;
                live=12;
            }
            oso_teensie_tick();
            assert(try_play(k==2 ? 13 : 12,1)<0);
        }
        assert(!oso_teensie.locked && !oso_teensie.released && !oso_teensie.activated &&
               !(gate.st.ucMiscFlags&GAM_C_Active) && heroes[1].st.ulCustomBits==256);
        assert(oso_teensie_handoff(&gate,NULL,NULL,NULL)<0 && !asks && !hp_writes);
        play(3,1); play(9,1);
        assert(oso_teensie.cast.seat==3 && oso_teensie.locked && heroes[2].draw.state==&dance);
        play(13,1); play(12,1);
        assert(oso_teensie.activated==12 && run(TP_RANGE)==1 && observed==3);
        scheduled=1; elapsed=p->delay;
        frame(TP_NEAR); departed(); frame(TP_CAMERA);
        assert(asks==1 && hp_writes==1 && heroes[2].st.ucSaveHitPoints==23 &&
               heroes[1].st.ucSaveHitPoints==7);
    }
}

static void combined(unsigned index)
{
    int k;
    activate(index);
    heroes[1].pose.pos.xX=p->inner+p->outer;
    assert(run(TP_RANGE)==1 && !oso_tp.who.seat && !observed);
    heroes[1].pose.pos.xX=1;
    assert(run(TP_RANGE)==1 && observed==2);
    heroes[1].pose.pos.xX=35;
    assert(run(TP_NEAR)==1 && !oso_tp.who.seat);
    approach();
    assert(oso_tp.who.owner==ids[1] && oso_tp.who.lease==leases[1] &&
           oso_tp.who.connection==connections[1]);
    departed(); frame(TP_CAMERA);
    assert(asks==1 && hp_writes==1 && heroes[1].st.ucSaveHitPoints==22 && heroes[2].st.ucSaveHitPoints==7);
    setup_chain(index,1);
    heroes[2].pose.pos.xX=0;
    play(1,1); play(1,2); play(1,3);
    assert(oso_teensie.activated==1 && run(TP_RANGE)==1 && observed==3);
    for (k=OWNER;k<=CONTACT;k++) {
        activate(index);
        race=(enum BindFault)k;
        assert(run(TP_RANGE)<0 && !oso_tp.who.seat && !observed && !asks);
        race=NORMAL;
        oso_teensie_tick();
        assert(!oso_teensie.cast.seat && run(TP_RANGE)==1 && observed==3);
    }
    for (k=0;k<6;k++) {
        activate(index); approach(); departed();
        if (k==0) ids[1]++;
        if (k==1) leases[1]+=UINT64_C(1)<<32;
        if (k==2) connections[1]++;
        if (k==3) live&=~2u;
        if (k==4) {
            oso_teensie_presence(12,ids);
            oso_tp_presence(12,ids);
            bound[1]=NULL;
        }
        if (k==5) fresh=2;
        oso_teensie_tick(); oso_tp_tick();
        assert(!oso_teensie.cast.seat && !oso_tp.who.seat && !asks && !hp_writes);
        assert(gate.ai.p_stCurrentComport==portal+6 && !gate.ulFlags &&
               g_stEngineStructure.ucPreviousLevel==22 && g_stEngineStructure.ucExitIdToQuitPrevLevel==4);
        if (k>=2 && k!=5) assert(heroes[1].st.ulCustomBits==256 && !heroes[1].ulFlags);
        else assert(heroes[1].ulFlags&2); /* stale lease gets no cleanup writes */
        assert(run(TP_EXIT)<0 && !asks);
        assert(run(TP_RANGE)==1 && observed==3);
        frame(TP_NEAR); departed(); frame(TP_CAMERA);
        assert(asks==1 && hp_writes==1 && heroes[2].st.ucSaveHitPoints==23);
    }
}

int main(void)
{
    unsigned i;
    int k;
    load();
    load_escort();
    for (i=0;i<sizeof oso_tp_profiles/sizeof *oso_tp_profiles;i++) {
        interrupted(i);
        combined(i);
        setup(i,14); approach(); departed(); frame(TP_CAMERA);
        assert(asks==1 && hp_writes==1 && heroes[1].st.ucSaveHitPoints==22 && heroes->st.ucSaveHitPoints==7);
        assert(g_stEngineStructure.ucPreviousLevel==p->previous && g_stEngineStructure.ucExitIdToQuitPrevLevel==1);
        assert(!oso_tp_allow(&gate,NULL,1,"raycap") && run(TP_EXIT)<0);
        assert(trees[TP_EXIT][14].uParam.p_stEngObjValue==&heroes->obj);
        setup(i,15);
        heroes[1].pose.pos.xX=p->inner+p->outer;
        assert(run(TP_RANGE)==1 && !observed);
        heroes[1].pose.pos.xX=p->inner;
        assert(run(TP_RANGE)==1 && observed==2);
        scheduled=1; elapsed=p->delay;
        frame(TP_NEAR); assert(!oso_tp.locked);
        heroes[1].pose.pos.xX=1; heroes[2].pose.pos.xX=0;
        heroes[1].vars[519]=19;
        frame(TP_NEAR); assert(!oso_tp.locked);
        heroes[1].vars[519]=0; scheduled=0;
        frame(TP_NEAR); assert(!oso_tp.locked);
        heroes[1].pose.pos.xX=30;
        assert(run(TP_NEAR)==1 && !oso_tp.who.seat);
        assert(run(TP_RANGE)==1 && observed==3);
    }
    setup(0,15); approach(); departed(); oso_tp_presence(13,ids); restored();
    assert(g_stEngineStructure.ucPreviousLevel==22 && g_stEngineStructure.ucExitIdToQuitPrevLevel==4);
    assert(run(TP_EXIT)<0 && !oso_tp_hp(&gate,NULL,&heroes->obj,21));
    leases[1]++; ids[1]++; assert(run(TP_RANGE)==1 && observed==1);
    frame(TP_NEAR); assert(oso_tp_template_busy()); oso_tp_reset(); assert(!oso_tp_template_busy());
    setup(0,15); approach(); reconnecting=1; oso_tp_tick(); restored();
    setup(0,15); approach(); connections[1]++; oso_tp_tick(); restored();
    setup(0,15); approach(); assert(run(TP_TURN)==1);
    leases[1]++; assert(run(TP_SHRINK)<0 && !asks && !oso_tp.who.seat);
    setup(0,15); approach(); g_stEngineStructure.g_hNextMainActor=&gate; oso_tp_tick();
    assert(!oso_tp.who.seat && !heroes[1].ulFlags && heroes[1].st.ulCustomBits==256);
    setup(0,15); approach(); departed(); live&=~2u; oso_tp_tick();
    assert(!oso_tp.who.seat && !heroes[1].ulFlags && heroes[1].st.ulCustomBits==256);
    for (k=0;k<3;k++) {
        setup(0,15); approach(); departed();
        if (!k) leases[1]++;
        if (k==1) ids[1]++;
        if (k==2) bound[1]=heroes+3;
        heroes[1].st.ulCustomBits=12345; heroes[1].draw.state=&gate;
        oso_tp_tick();
        assert(!oso_tp.who.seat && heroes[1].st.ulCustomBits==12345 && heroes[1].draw.state==&gate);
        assert(run(TP_CAMERA)<0 && !asks);
    }
    for (k=SKIP_SAVE;k<=VETO;k++) {
        setup(0,15); approach(); departed(); fault=(enum Fault)k;
        assert(run(TP_CAMERA)==1 && run(TP_EXIT)<0);
        restored();
        assert(g_stEngineStructure.ucPreviousLevel==(fault==WRONG_PAIR ? 33 : 22));
    }
    setup(0,15); approach(); fault=BAD_MOVE; shrink=1;
    assert(run(TP_TURN)==1 && run(TP_SHRINK)<0); restored();
    setup(0,2); fault=RANGE_ORIGIN; assert(run(TP_RANGE)<0);
    setup(0,2); heroes[1].pose.pos.xX=1; assert(run(TP_RANGE)==1);
    fault=CENTER_ORIGIN; scheduled=1; assert(run(TP_NEAR)==1 && run(TP_CENTER)<0);
    setup(0,0); assert(run(TP_RANGE)<0);
    setup(0,2); gate.st.ulCustomBits=65536; assert(run(TP_RANGE)<0);
    setup(0,2); gate.vars[12]=1; assert(run(TP_RANGE)<0);
    setup(0,2); gate.st.otObjectModelType++; assert(run(TP_RANGE)<0);
    setup(0,2); trees[TP_CENTER][24].uParam.lValue=20; assert(run(TP_RANGE)<0);
    trees[TP_CENTER][24].uParam.lValue=19;
    setup(0,2); trees[TP_CENTER][56].uParam.tdxstHandleToState=&prior; assert(run(TP_RANGE)<0);
    trees[TP_CENTER][56].uParam.tdxstHandleToState=&animation;
    setup(0,2); heroes[1].obj.h_Dynam=&heroes->dyn; assert(run(TP_RANGE)<0);
    setup(0,2); gate.ai.p_stCurrentComport=portal; assert(run(TP_RANGE)==0);
    setup(0,2); client=1; assert(run(TP_RANGE)==0);
    setup(0,2); g_stEngineStructure.szLevelName="Learn_10";
    assert(run(TP_RANGE)==0 && oso_tp_allow(&gate,NULL,1,"raycap"));
    puts("PASS ten paired escort/portal profiles: handoff, bind races, retreat, rearm and dispatch");
    return 0;
}
