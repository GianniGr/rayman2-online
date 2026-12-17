/* Isolated C11 fixture. Use the actual pool recorder and eligibility helper;
 * stub only the engine, native rule dispatch and external seat services. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       C_AlwaysObjectType=65536,E_EM_ModePlaying=2,OSO_SCRIPTED_PART=3 };
typedef struct Super HIE_tdstSuperObject;
typedef struct Model Model;
typedef struct {
    union { long lValue; struct Engine *p_stEngObjValue; Model *p_stModel; } uParam;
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
struct Model { AI_tdstScriptAI *p_stScriptAIIntell; AI_tdstDsgVar *p_stDsgVar; };
typedef struct {
    Model *p_stAIModel;
    AI_tdstIntelligence *p_stIntelligence;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectFamilyType,otObjectModelType,otObjectPersonalType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags;
} Std,*MS_tdxHandleToStandardGame;
typedef struct Engine { Brain *h_Brain; Std *h_StandardGame; } tdstEngineObject;
struct Super {
    Std st;
    tdstEngineObject obj;
    int hGlobalMatrix,hidden,staged,terminal;
};
typedef struct { int returned; } AI_tdstGetSetParam;
static struct {
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    int eEngineMode,xDemoMode,lSubMapNumber;
} g_stEngineStructure;
static HIE_tdstSuperObject root,pirate,pool[2],heroes[4],*players[4],*gp_stDynamicWorld;
static HIE_tdstSuperObject *generators[2];
static struct {
    unsigned long ulMaxNumberOfAlways;
    HIE_tdstSuperObject *d_stAlwaysSuperObject,**d_hAlwaysGenerator;
} g_stAlways={2,pool,generators};
static struct { struct { uint64_t lease; } slot[4]; } oso_native;
static struct { HIE_tdstSuperObject *actor,*target; unsigned reads,pirate,spatial_only; } oso_enemy;
static unsigned long GAM_g_ulEngineTrameNumber,owners[4],connections[4];
static unsigned active,fighters,fresh,dead,oso_new_deaths;
static int g_ucNRule,g_ucIsInMacro,ucIsInSchedule,client,scene,oso_source;
static AI_tdstIntelligence *g_p_stIntelligence;
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->hidden)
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
static int oso_reconnecting(void) { return 0; }
static int oso_enemy_aim_mode(void *actor) { return actor==&pirate; }
static unsigned oso_combat_roster(void) { return fighters; }
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_fresh_clones(void) { return fresh; }
static int oso_shell_staged(HIE_tdstSuperObject *h) { return h->staged==1; }
static int oso_ski_staged(HIE_tdstSuperObject *h) { return h->staged==2; }
static int oso_mine_staged(HIE_tdstSuperObject *h) { return h->staged==3; }
static int oso_razor_recovery_staged(HIE_tdstSuperObject *h) { return h->staged==4; }
static HIE_tdstSuperObject *oso_player_actor(int seat) { return players[seat-1]; }
static uint64_t oso_actor_generation(unsigned seat) { return oso_native.slot[seat-1].lease; }
static unsigned long oso_owner_id(unsigned index) { return owners[index]; }
static unsigned long oso_direct_connection(unsigned seat) { return connections[seat-1]; }
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#include "../combat/oso_combat_pool.h"
void oso_shot_trace(void *a,const char *event,unsigned long i,uint64_t serial,uint64_t parent,
                    unsigned seat,uint64_t lease,unsigned projectile)
{
    (void)a; (void)event; (void)i; (void)serial; (void)parent;
    (void)seat; (void)lease; (void)projectile;
}
unsigned oso_refresh_combat_owners(void) { return 0; }
int oso_generator_eligible(unsigned seat) { return seat>0; }
int oso_combat_projectile(void *actor) { return actor==pool; }
#define getenv(key) "fixture"
#define OSO_BAST_BARREL_POOL
#include "oso_bast_barrel.h"
#undef OSO_BAST_BARREL_POOL
#include "oso_bast_barrel.h"

static AI_tdstNodeInterpret tree[106],copy[106];
static Rule rule={tree};
static AI_tdstComport behaviors[17];
static AI_tdstScriptAI table={behaviors,17};
static AI_tdstDsgVarInfo fields[60],barrel_fields[4];
static AI_tdstDsgVar vars={fields,267,60},barrel_vars={barrel_fields,21,4};
static Model model={&table,&vars},barrel_model={NULL,&barrel_vars};
static AI_tdstIntelligence ai={&model.p_stScriptAIIntell,behaviors+11};
static char data[267],payload[21];
static AI_tdstDsgMem mem={&model.p_stDsgVar,data},barrel_mem={&barrel_model.p_stDsgVar,payload};
static AI_tdstMind mind={&model,&ai,&mem},prototype={&barrel_model,NULL,NULL},
                   instance={&barrel_model,NULL,&barrel_mem};
static Brain brain={&mind},template_brain={&prototype},child_brain={&instance};
static Std template_std={NULL,11,14,14,0,0,GAM_C_Always};
static tdstEngineObject barrel={&template_brain,&template_std};
static HIE_tdstSuperObject *result;
static int calls;
static enum Fault {
    OK, WAIT, FAILED, NO_SPAWN, PRIOR, WRONG_TEMPLATE, WRONG_SITE, FOREIGN, PLAYER, CLONE,
    RELEASE, REUSE, STALE, SWITCH, BAD_SLOT, BAD_CHILD, WRONG_CAST, BAD_SCHEMA, BAD_SOURCE,
    BAD_D37, WRONG_DEST, OTHER_RHS, OTHER_ACTOR, WRONG_AI, MACRO, SCHEDULE, NEXT_FRAME,
    NEXT_WORLD, NEXT_MAIN, NEXT_SCENE, OWNER, LEASE, SOCKET, DROPPED, NEW_SELECTION,
    TERMINAL, DEATH, NESTED, DOUBLE, END
} fault;

static void store(unsigned off,HIE_tdstSuperObject *so) { memcpy(data+off,&so,sizeof so); }

static void allocate(HIE_tdstSuperObject *generator)
{
    generators[0]=generator;
    oso_record_generator(0,pool,generator);
}

static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *actor,
    AI_tdstNodeInterpret *start,AI_tdstGetSetParam *value)
{
    HIE_tdstSuperObject *dest=pool,*source;
    AI_tdstNodeInterpret *next=tree+45;
    assert(oso_bast_barrel_running && actor==&pirate && (start==tree || start==tree+18));
    ++calls;
    value->returned=19;
    if (fault==WAIT) return;
    if (fault!=PRIOR && fault!=FAILED) {
        oso_source=fault==CLONE;
        allocate(fault==FOREIGN ? &root : fault==PLAYER ? heroes : actor);
        oso_source=0;
    }
    if (fault!=NO_SPAWN)
        oso_bast_barrel_spawn(actor,fault==WRONG_TEMPLATE ? &pirate.obj : &barrel,
                              fault==FAILED ? NULL : pool,tree+(fault==WRONG_SITE ? 31 : 32));
    store(140,pool);
    switch (fault) {
    case RELEASE: oso_forget_generator(0); break;
    case REUSE: oso_forget_generator(0); allocate(actor); break;
    case STALE: --oso_shots[0].allocated; break;
    case SWITCH: generators[0]=&root; break;
    case BAD_SLOT: pool->st.otObjectPersonalType++; break;
    case BAD_CHILD: pool->st.otObjectModelType++; break;
    case WRONG_CAST: instance.p_stAIModel=&model; break;
    case BAD_SCHEMA: fields[37].ulOffsetInDsgMem++; break;
    case BAD_SOURCE: store(4,heroes+2); break;
    case BAD_D37: store(140,pool+1); break;
    case WRONG_DEST: dest=pool+1; break;
    case OTHER_RHS: next=tree+52; break;
    case OTHER_ACTOR: actor=&root; break;
    case WRONG_AI: g_p_stIntelligence=NULL; break;
    case MACRO: g_ucIsInMacro=1; break;
    case SCHEDULE: ucIsInSchedule=1; break;
    case NEXT_FRAME: ++GAM_g_ulEngineTrameNumber; break;
    case NEXT_WORLD: gp_stDynamicWorld=&pirate; break;
    case NEXT_MAIN: g_stEngineStructure.g_hNextMainActor=heroes+3; break;
    case NEXT_SCENE: scene=1; break;
    case OWNER: ++owners[1]; break;
    case LEASE: oso_native.slot[1].lease+=UINT64_C(1)<<32; break;
    case SOCKET: ++connections[1]; break;
    case DROPPED: players[1]=NULL; break;
    case NEW_SELECTION: oso_enemy.target=heroes+3; break;
    case TERMINAL: heroes[1].terminal=1; break;
    case DEATH: oso_new_deaths=2; break;
    case NESTED: assert(!oso_bast_barrel_rule(actor,&ai,tree,value,1)); break;
    case DOUBLE: oso_bast_barrel_spawn(actor,&barrel,pool,tree+32); break;
    default: break;
    }
    result=oso_bast_barrel_position(actor,dest,next);
    assert(!oso_bast_barrel_position(&pirate,pool,tree+45));
    memcpy(&source,data+4,sizeof source);
    assert(source==(fault==BAD_SOURCE ? heroes+2 : heroes));
    if (fault==OK) {
        assert(oso_generator_matches(0,&pirate) && generators[0]==&pirate);
        assert(!oso_damage_generator(pool,0) && !oso_direct_owner(pool,0));
    }
}

static void setup(unsigned seat)
{
    unsigned i;
    fault=OK;
    calls=client=scene=g_ucIsInMacro=ucIsInSchedule=0;
    g_ucNRule=1;
    result=NULL;
    g_stEngineStructure.szLevelName="Bast_20";
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.g_hNextMainActor=NULL;
    gp_stDynamicWorld=&root;
    GAM_g_ulEngineTrameNumber=100;
    active=fighters=15;
    dead=fresh=oso_new_deaths=0;
    memset(heroes,0,sizeof heroes);
    for (i=0;i<4;i++) {
        heroes[i].hGlobalMatrix=1;
        heroes[i].st=(Std){heroes+i,0,0,i ? C_AlwaysObjectType+10+(long)i : 0,
                           12,12,GAM_C_Active|(i ? GAM_C_Always : 0)};
        players[i]=heroes+i;
        oso_native.slot[i].lease=UINT64_C(0x100000001)+i;
        owners[i]=connections[i]=10+i;
    }
    pirate.st=(Std){&pirate,18,38,52,0,0,GAM_C_Active};
    pirate.hGlobalMatrix=pool->hGlobalMatrix=1;
    pirate.obj=(tdstEngineObject){&brain,&pirate.st};
    pool->st=(Std){pool,11,14,C_AlwaysObjectType,0,0,GAM_C_Active|GAM_C_Always};
    pool->obj=(tdstEngineObject){&child_brain,&pool->st};
    instance.p_stAIModel=&barrel_model;
    memset(oso_shots,0,sizeof oso_shots);
    oso_enemy.actor=&pirate;
    oso_enemy.target=heroes+seat-1;
    oso_enemy.pirate=1;
    oso_enemy.reads=oso_enemy.spatial_only=0;
    g_p_stIntelligence=&ai;
    ai.p_stCurrentComport=behaviors+11;
    behaviors[11]=(AI_tdstComport){&rule,NULL,1};
    fields[1]=(AI_tdstDsgVarInfo){4,9,0};
    fields[37]=(AI_tdstDsgVarInfo){140,9,0};
    barrel_fields[0]=(AI_tdstDsgVarInfo){0,11,0};
    barrel_fields[1]=(AI_tdstDsgVarInfo){20,0,0};
    store(4,heroes);
    store(140,NULL);
    for (i=0;i<52;i++)
        tree[i]=(AI_tdstNodeInterpret){{oso_bast_nodes[i].arg},0,oso_bast_nodes[i].depth,
                                       oso_bast_nodes[i].type};
    tree[18].uwNodeToSkip=2;
    tree[3].uParam.p_stEngObjValue=tree[12].uParam.p_stEngObjValue=&heroes->obj;
    tree[23].uParam.p_stEngObjValue=&barrel;
    tree[39].uParam.p_stModel=tree[48].uParam.p_stModel=&barrel_model;
}

static void check(unsigned start,int scoped,HIE_tdstSuperObject *expected)
{
    AI_tdstGetSetParam value={0};
    memcpy(copy,tree,sizeof copy);
    assert(oso_bast_barrel_rule(&pirate,&ai,tree+start,&value,!start)==scoped);
    assert(calls==scoped && value.returned==19*scoped && result==expected);
    assert(oso_enemy.reads==(expected!=NULL) && !memcmp(copy,tree,sizeof copy));
    assert(!oso_bast_barrel_running && !oso_bast_throw);
    assert(!oso_bast_barrel_position(&pirate,pool,tree+45));
}

int main(void)
{
    unsigned i;
    oso_shot_serial=UINT64_C(0x300000000);
    for (i=2;i<=4;i++) {
        setup(i);
        check(0,1,heroes+i-1);
        setup(i);
        players[0]=NULL;
        owners[0]=0;
        active=fighters=1u<<(i-1);
        check(18,1,heroes+i-1);
    }
    for (i=WAIT;i<END;i++) {
        setup(2);
        fault=(enum Fault)i;
        if (fault==PRIOR) allocate(&pirate);
        check(18,1,NULL);
    }
    setup(1); check(0,0,NULL);
    setup(2); check(36,0,NULL);
#define REJECT(change) do { setup(2); change; check(0,0,NULL); } while (0)
    REJECT(client=1);
    REJECT(g_stEngineStructure.szLevelName="Bast_22");
    REJECT(pirate.st.otObjectPersonalType=51);
    REJECT(pirate.st.otObjectFamilyType=17);
    REJECT(pirate.st.otObjectModelType=37);
    REJECT(oso_enemy.actor=&root);
    REJECT(oso_enemy.spatial_only=1);
    REJECT(ai.p_stCurrentComport=behaviors+13);
    REJECT(g_ucNRule=2);
    REJECT(behaviors[11].p_stSchedule=&rule);
    REJECT(tree[12].uParam.p_stEngObjValue=&heroes[2].obj);
    REJECT(tree[0].eType=8);
    REJECT(tree[33].uParam.lValue=57);
    REJECT(tree[41].uParam.lValue=1);
    REJECT(tree[43].uParam.lValue=37);
    REJECT(tree[44].uParam.lValue=2);
    REJECT(tree[42].ucDepth=3);
    REJECT(owners[1]=0);
    REJECT(owners[1]=owners[2]);
    REJECT(players[2]=players[1]);
    REJECT(oso_native.slot[1].lease=0);
    REJECT(dead=2);
    REJECT(fresh=2);
    REJECT(active=13);
    REJECT(fighters=13);
    REJECT(heroes[1].st.ucHitPoints=0);
    REJECT(heroes[1].st.ucMiscFlags|=GAM_C_DesactivateAtAll);
    REJECT(heroes[1].hidden=1);
    for (i=1;i<=4;i++) REJECT(heroes[1].staged=(int)i);
    setup(2); connections[1]=0; check(0,1,NULL);
    setup(2); tree[39].uParam.p_stModel=&model; check(0,1,NULL);
    setup(2); barrel_fields[0].eDsgVarTypeId=9; check(0,1,NULL);
    puts("PASS Bast_20 #53 scoped throw, native allocation and live-seat guards");
    return 0;
}
