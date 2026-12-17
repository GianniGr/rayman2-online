/* Isolated C11 fixture: run the real pin/dispatch/expiry hooks with a
 * synchronous interpreter stub. No game files, process or relay needed. */
#include <assert.h>
#include <float.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       C_AlwaysObjectType=65536,E_ti_PersoRef=23,E_EM_ModePlaying=2,OSO_SCRIPTED_PART=3 };
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    union { long lValue; struct Engine *p_stEngObjValue; } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules,*p_stSchedule; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { unsigned priority,writes; float real; } Mail;
typedef struct Engine {
    Brain *h_Brain;
    Mail *h_CollSet;
    HIE_tdstSuperObject *actor;
    float center;
} tdstEngineObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags;
} Std,*MS_tdxHandleToStandardGame;
struct Super {
    Std st;
    int hGlobalMatrix,hidden,staged,terminal;
    tdstEngineObject obj;
    Mail mail;
};
typedef struct { int finished; } AI_tdstGetSetParam;
static struct {
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    int eEngineMode,xDemoMode,lSubMapNumber;
} g_stEngineStructure;
static HIE_tdstSuperObject root,boss,pool[2],heroes[5],*players[4],*gp_stDynamicWorld;
static void *generators[2];
static struct {
    unsigned long ulMaxNumberOfAlways;
    HIE_tdstSuperObject *d_stAlwaysSuperObject;
    void **d_hAlwaysGenerator;
} g_stAlways={2,pool,generators};
static struct { uint64_t serial,parent; unsigned seat; } oso_shots[2];
static struct { HIE_tdstSuperObject *actor,*target; unsigned reads,spatial_only; } oso_enemy;
static unsigned long GAM_g_ulEngineTrameNumber,owners[4],connections[4];
static uint64_t leases[4];
static unsigned active,fighters,fresh,dead,oso_new_deaths;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,phase,client,scene;
static AI_tdstIntelligence *g_p_stIntelligence;
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->hidden)
#define MTH_C_InfinitPlus FLT_MAX
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static unsigned oso_dead_mask(void) { return dead; }
unsigned oso_hero_terminal(void *so) { return ((HIE_tdstSuperObject *)so)->terminal; }
#define OSO_COMBAT_TARGETING 1
#include "oso_eligible.h"
static int oso_seat(void) { return client; }
static int oso_scene_active(void) { return scene; }
static int oso_encounter_kind(void) { return 0; }
static int oso_party_paused(void) { return 0; }
static int oso_life_wiped(void) { return 0; }
static int oso_encounter_waiting(void) { return 0; }
static int oso_boss_identity(void *actor) { return actor==&boss; }
static int oso_jano_attack_phase(void *actor) { return actor==&boss ? phase : 0; }
static unsigned oso_combat_roster(void) { return fighters; }
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_fresh_clones(void) { return fresh; }
static int oso_shell_staged(HIE_tdstSuperObject *so) { return so->staged; }
static int oso_ski_staged(HIE_tdstSuperObject *so) { (void)so; return 0; }
static HIE_tdstSuperObject *oso_player_actor(unsigned seat) { return players[seat-1]; }
static uint64_t oso_actor_generation(unsigned seat) { return leases[seat-1]; }
static unsigned long oso_owner_id(unsigned index) { return owners[index]; }
static unsigned long oso_direct_connection(unsigned seat) { return connections[seat-1]; }
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#define getenv(key) "fixture"
#define OSO_JANO_CONTACT_POOL
#include "oso_jano_contact.h"
#undef OSO_JANO_CONTACT_POOL
#include "oso_jano_contact.h"

static AI_tdstNodeInterpret attack[17],hit[26],original[26];
static Rule launch[]={{attack},{NULL}},rules[]={{NULL},{hit}};
static AI_tdstComport behaviors[9],fire={launch,NULL,2};
static AI_tdstScriptAI script={behaviors,9},*table=&script;
static AI_tdstIntelligence ai={&table,behaviors+7},jano={NULL,&fire};
static AI_tdstDsgVarInfo fields[12];
static AI_tdstDsgVar model={fields,66,12},*schema=&model;
static char vars[66];
static AI_tdstDsgMem mem={&schema,vars};
static AI_tdstMind mind={&ai,NULL,&mem},boss_mind={&jano,NULL,NULL};
static Brain brain={&mind},boss_brain={&boss_mind};
static int reads;
enum Fault { OK, WRONG_QUERY, NO_QUERY, CHANGED_SOCKET, REPLACED, FREE_SLOT, LOST_AFTER_VECTOR,
             NEW_SERIAL, OUT_OF_ORDER, TEARDOWN, NEW_WORLD, NEXT_FRAME };
static enum Fault fault;

/* The native evaluator chooses the branch and priority. Read operands
 * from the private tree so a stray MainActor or a mixed payload is visible. */
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *shot,
    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value)
{
    unsigned offsets[]={6,14,19};
    tdstEngineObject *target;
    unsigned i;
    float d;
    assert(oso_jano_contact_running && tree!=hit);
    if (!oso_jano_contact_step(shot,tree)) return;
    assert(tree[3].eType==23 && tree[2].uParam.lValue==10);
    target=tree[3].uParam.p_stEngObjValue;
    reads++;
    d=target->center;
    if (fault!=NO_QUERY)
        oso_jano_contact_sample(shot,shot,fault==WRONG_QUERY ? heroes : target->actor,tree+4,d);
    if (fault==CHANGED_SOCKET) connections[1]++;
    if (fault==REPLACED) players[1]=heroes+4;
    if (fault==NEW_SERIAL) oso_shots[0].serial++;
    if (fault==TEARDOWN) oso_jano_contact_reset();
    if (fault==NEW_WORLD) gp_stDynamicWorld=&boss;
    if (fault==NEXT_FRAME) GAM_g_ulEngineTrameNumber++;
    if (fault==OUT_OF_ORDER) offsets[0]=14;
    if (d<2.2f) for (i=0;i<3;i++) {
        AI_tdstNodeInterpret *n=tree+offsets[i];
        Mail *mail;
        if (!oso_jano_contact_step(shot,n)) return;
        assert(n[1].eType==23 && n[1].uParam.p_stEngObjValue==target);
        assert(n[3].uParam.lValue==100 && !n[4].uParam.lValue);
        mail=n[1].uParam.p_stEngObjValue->h_CollSet;
        if (mail->priority<=100) {
            mail->priority=100;
            mail->writes++;
            if (!i) assert(n[2].uParam.lValue==233 && n[5].uParam.lValue==19 &&
                          n[6].uParam.lValue==2 && n[7].uParam.lValue==5);
            if (i==1) assert(n[2].uParam.lValue==232);
            if (i==2) {
                assert(n[2].uParam.lValue==234 && n[5].uParam.lValue==0x40400000);
                mail->real=3;
            }
        }
        if (fault==FREE_SLOT) oso_jano_contact_forget(0);
        if (fault==LOST_AFTER_VECTOR) connections[1]++;
    }
    value->finished=1;
}

static void setup(void)
{
    unsigned i;
    oso_jano_contact_reset();
    gp_stDynamicWorld=&root;
    g_stEngineStructure.szLevelName="Vulca_20";
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    boss.st=(Std){&boss,40,15,18,0,0,GAM_C_Active};
    boss.obj.h_Brain=&boss_brain;
    attack[3].eType=23;
    attack[3].uParam.p_stEngObjValue=&heroes->obj;
    behaviors[7]=(AI_tdstComport){rules,NULL,2};
    ai.p_stCurrentComport=behaviors+7;
    fields[5]=(AI_tdstDsgVarInfo){64,2,0};
    vars[64]=13;
    memset(heroes,0,sizeof heroes);
    memset(oso_shots,0,sizeof oso_shots);
    for (i=0;i<5;i++) {
        HIE_tdstSuperObject *h=heroes+i;
        h->hGlobalMatrix=1;
        h->st=(Std){h,i ? C_AlwaysObjectType+10+(long)i : 0,0,0,12,12,
                    GAM_C_Active|(i ? GAM_C_Always : 0)};
        h->obj.h_CollSet=&h->mail;
        h->obj.actor=h;
        if (i<4) {
            players[i]=h;
            leases[i]=UINT64_C(0x100000001)+i;
            owners[i]=connections[i]=i+10;
        }
    }
    for (i=0;i<2;i++) {
        pool[i].st=(Std){pool+i,C_AlwaysObjectType+(long)i,12,12,0,0,GAM_C_Active|GAM_C_Always};
        pool[i].hGlobalMatrix=1;
        pool[i].obj.h_Brain=&brain;
        generators[i]=&boss;
        oso_shots[i].serial=UINT64_C(0x200000001)+i;
    }
    for (i=0;i<26;i++) {
        hit[i].eType=oso_jano_nodes[i].type;
        hit[i].ucDepth=oso_jano_nodes[i].depth;
        hit[i].uParam.lValue=oso_jano_nodes[i].arg;
        hit[i].uwNodeToSkip=77;
    }
    hit[3].uParam.p_stEngObjValue=&heroes->obj;
    memcpy(original,hit,sizeof hit);
    active=fighters=15;
    fresh=dead=oso_new_deaths=0;
    scene=client=reads=0;
    fault=OK;
    oso_enemy.actor=&boss;
    oso_enemy.reads=oso_enemy.spatial_only=1;
}

static void spawn(unsigned index,unsigned seat)
{
    phase=2;
    g_ucNRule=1;
    g_p_stIntelligence=&jano;
    oso_enemy.target=players[seat-1];
    vars[64]=0;
    oso_jano_contact_spawn(&boss,pool+index,attack+16);
    vars[64]=13;
    oso_enemy.target=NULL;
    phase=3;
    g_ucNRule=2;
    g_p_stIntelligence=&ai;
}

static int run(unsigned index)
{
    AI_tdstGetSetParam value={0};
    int result=oso_jano_contact_rule(pool+index,&ai,hit,&value,1);
    assert(!oso_jano_contact_running && !oso_jano_run);
    assert(result!=1 || value.finished);
    return result;
}

static void veto(void)
{
    assert(run(0)==-1 && !heroes[0].mail.writes && !heroes[1].mail.writes && !heroes[4].mail.writes);
}

int main(void)
{
    unsigned i;
    setup();
    spawn(0,2);
    spawn(1,4);
    heroes[1].obj.center=2.2f;
    assert(run(0)==1 && reads==1 && !heroes[0].mail.writes && !heroes[1].mail.writes);
    heroes[1].obj.center=2.19f;
    heroes[3].mail.priority=101;
    assert(run(1)==1 && !heroes[3].mail.writes);
    heroes[3].mail.priority=0;
    dead=1;
    assert(run(1)==1 && heroes[3].mail.writes==3 && run(0)==1 && heroes[1].mail.writes==3);
    assert(heroes[1].mail.real==3 && !heroes[0].mail.writes && !memcmp(original,hit,sizeof hit));
    setup(); spawn(0,1); assert(run(0)==1 && heroes[0].mail.writes==3);
    setup(); active=fighters=4; players[0]=players[1]=players[3]=NULL;
    spawn(0,3); assert(run(0)==1 && heroes[2].mail.writes==3);
    setup(); spawn(0,2);
    {
        AI_tdstGetSetParam value={0};
        assert(oso_jano_contact_rule(pool,&ai,hit+6,&value,0)==-1 && !reads);
    }
    vars[64]=7; assert(!run(0)); vars[64]=13;
    ai.p_stCurrentComport=behaviors+6; assert(!run(0)); ai.p_stCurrentComport=behaviors+7;
    g_ucNRule=1; assert(!run(0)); g_ucNRule=2;
    hit[23].uParam.lValue=1; veto(); assert(!reads);
    setup(); client=1; spawn(0,2); assert(!run(0));
    setup(); g_stEngineStructure.szLevelName="Vulca_10"; spawn(0,2); assert(!run(0));
    setup(); oso_enemy.reads=0; spawn(0,2); veto();
    setup(); spawn(0,2); oso_shots[0].seat=2; veto();
    setup(); spawn(0,2); oso_shots[0].parent=1; veto();
    setup(); spawn(0,2); generators[0]=pool+1; veto();
    setup(); spawn(0,2); oso_shots[0].serial+=UINT64_C(0x100000000); veto();
    setup(); spawn(0,2); oso_jano_contact_forget(0); veto();
    setup(); spawn(0,2); oso_jano_contact_reset(); veto();
    setup(); spawn(0,2); fighters=13; veto(); fighters=15; veto();
    setup(); spawn(0,2); active=13; veto();
    setup(); spawn(0,2); fresh=2; veto();
    setup(); spawn(0,2); dead=2; veto();
    setup(); spawn(0,2); oso_new_deaths=2; veto();
    setup(); spawn(0,2); heroes[1].terminal=22; veto();
    setup(); spawn(0,2); heroes[1].st.ucHitPoints=0; veto();
    setup(); spawn(0,2); heroes[1].staged=1; veto();
    setup(); spawn(0,2); heroes[1].obj.h_CollSet=&heroes[0].mail; veto();
    setup(); spawn(0,2); leases[1]++; veto();
    setup(); spawn(0,2); owners[1]++; veto();
    setup(); spawn(0,2); connections[1]++; veto(); assert(!reads);
    setup(); spawn(0,2); scene=1; veto();
    setup(); spawn(0,2); boss.st.ucHitPointsMax=1; veto();
    setup(); spawn(0,2); g_stEngineStructure.g_hNextMainActor=heroes+2; veto();
    for (i=WRONG_QUERY;i<=NEXT_FRAME;i++) {
        setup(); spawn(0,2); fault=(enum Fault)i;
        if (fault==FREE_SLOT || fault==LOST_AFTER_VECTOR) {
            assert(run(0)==-1 && heroes[1].mail.writes==1 && !heroes[0].mail.writes);
            oso_jano_contact_forget(0);
            oso_shots[0].serial++;
            fault=OK;
            spawn(0,3);
            assert(run(0)==1 && heroes[2].mail.writes==3 && heroes[1].mail.writes==1);
        } else veto();
    }
    puts("PASS Jano I8/R2 scoped contact, native branch, authority, serial reuse and teardown");
    return 0;
}
