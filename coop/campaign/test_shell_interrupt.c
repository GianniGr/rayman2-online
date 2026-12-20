/* Linked PC fixture: engine records, action table, rule loop, behavior switch,
 * setter, seats, mounted input route and exit proof. Synthetic world and inputs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "oso_actor_io.h"
#pragma warning(push,0)
#include "AI/AI_types.h"
#include "AI/AI_Struc.h"
#include "AI/StrIntel.h"
#include "AI/Action.h"
#include "AI/ActConst.h"
#include "AI/AI_Erm.h"
#include "AI/DsgVarTable.h"
#include "AI/DsgMem.h"
#include "AI/ActTable.c"
#pragma warning(pop)
#define check(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
typedef HIE_tdstSuperObject Actor;
typedef AI_tdstNodeInterpret Node;
typedef AI_tdstGetSetParam Param;
_Static_assert(sizeof(void *)==4 && sizeof(Node)==8 && sizeof(AI_tdstComport)==12,"PC x86");
typedef struct { const char *level; int actor,family,model,reflex; unsigned from,to; } OsoRule;
typedef struct {
    Actor *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct tdstEngineObject_ { Std *h_StandardGame; Brain *h_Brain; } tdstEngineObject;
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,OSO_ENCOUNTER_DEFEATED=5 };
static Actor actors[9], *hero=actors, *shell=actors+4,*ctrl=actors+5,*gp_stDynamicWorld=actors+8;
static Std st[8];
static Brain brains[8];
static tdstEngineObject objects[8];
static AI_tdstMind minds[8];
static AI_tdstIntelligence ai,motor,*g_p_stIntelligence;
static AI_tdstComport states[3],rides[21];
static AI_tdstScriptAI controller={states,3},vehicle={rides,21},*scripts=&controller,*rules=&vehicle;
static AI_tdstActionTable actions;
static AI_tdstActionTableEntry entries[2];
static AI_tdstDsgVarInfo fields[6],ride_fields[46];
static AI_tdstDsgVar vars={NULL,fields,15,6},ride_vars={NULL,ride_fields,190,46},*model=&vars,*desc=&ride_vars;
static char initial[15],live[15],mounted[190];
static AI_tdstDsgMem mem={&model,initial,live},ride_mem={&desc,NULL,mounted};
static Node range[16],dispatch[14],preamble,unused;
static AI_tdstTreeInterpret approach={range},selectors[8];
static unsigned char g_ucNRule,ucIsInSchedule,g_ucIsInMacro,bSomethingDone;
static struct {
    Actor *g_hMainActor,*g_hNextMainActor;
    const char *szLevelName;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static unsigned oso_stage,oso_visit_started=1,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static struct { int active; } oso_world_preview;
static unsigned roster,deaths,word,writes,requests,changes,measures,saves,approved;
static unsigned long owners[4];
static uint64_t serial=UINT64_C(0x100000000);
static OsoSeats seats;
static OsoInputAge input[4],oso_applied[4];
static float distance;
static int paused,client;
#define HIE_fn_hGetSuperObjectObject(a) ((a)->hLinkedObject.p_stCharacter)
#define HIE_fn_SO_bIsSuperimposed(a) 0
static Std *oso_std(Actor *a) { return a ? st+(a-actors) : NULL; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==13 ? "fhf_ObusKiVole" : id==34 ? "MIC_FinDeMap_Normale" : NULL; }
static Actor *oso_player_actor(unsigned s)
{ return roster&oso_seat_bit(s) ? oso_seat_actor(&seats,s) : NULL; }
static uint64_t oso_actor_generation(unsigned s)
{ return oso_player_actor(s) ? seats.slot[s-1].lease : 0; }
#define oso_campaign_deaths() deaths
#define oso_active_roster() roster
#define oso_combat_roster() roster
#define oso_owner_id(i) owners[i]
#define oso_director_host() (!client)
#define oso_director_map_equal(a,b) (!_stricmp(a,b))
#define oso_seat() client
#define oso_hero_terminal(a) 0
#define oso_scene_active() 0
#define oso_control_sequence() 0
#define oso_life_wiped() (roster && !(roster&~deaths))
#define oso_party_paused() paused
#define oso_reconnecting() 0
#define oso_world_required() 1
#define oso_credit_world() (actors+6)
#define oso_allow_map_request(a) 0
#define getenv(key) (!strcmp(key,"OSO_CAMPAIGN") ? "1" : "Astro_10")
static int oso_world_cell_value(unsigned index,unsigned *value)
{ check(index==31); *value=word; return 1; }
/* Ground and mechanics are outside this airborne scenario. */
typedef struct { MTH3D_tdstVector pos; void *sector; unsigned long tick; unsigned hp; } OsoStand;
#define DNM_tdstDynamics int
#define oso_life_dyn(a) ((int *)NULL)
#define oso_rider_linked(d) 0
#define oso_has_interaction(a) 0
#define oso_reflex(a,i) 0
#define SECT_hFatherSector gp_stDynamicWorld
#define SECT_fn_hResearchInWhatSectorIAm(root,p) ((void *)(p))
#define oso_cp_distance(a,b) 0.
static int oso_life_floor(Actor *actor,OsoStand *out) { (void)actor; *out=(OsoStand){0}; return 0; }
#define OSO_SHELL_IMPLEMENTATION
#include "oso_shell_ride.h"
#define OSO_ACTORS_IMPLEMENTATION
#include "oso_shell_exit.h"
#undef OSO_ACTORS_IMPLEMENTATION
#include "oso_shell_exit.h"
#if OSO_P217
#include "oso_shell_interrupt.h"
#endif

/* Other map-specific routers decline. Use the actual engine dispatch loop,
 * including the same-traversal BeginComport restart and the setter body. */
#define oso_guide_watch_ai(...)
int oso_clark_defer(void *a,void *n) { return 0; }
void *oso_clark_wall_tree(void *a,void *n) { return n; }
#define oso_mushroom_rule(...) 0
int oso_astro_dead_rule(Actor *a,AI_tdstIntelligence *i,Node *n,Param *p) { return 0; }
int oso_manual_rule(Actor *a,AI_tdstIntelligence *i,Node *n,Param *p) { return 0; }
#define oso_staged_rule(...) 0
#define oso_morb_fade_rule(...) 0
#define oso_colossus_rule(...) 0
#define oso_eco_rule(...) 0
#define oso_jano_contact_rule(...) 0
#define oso_glob_rule(...) 0
#define oso_bast_barrel_rule(...) 0
#define oso_teensie_rule(...) 0
#define oso_tp_rule(...) 0
#define oso_ball_rule(...) 0
#define oso_prelude_rule(...) 1
#define oso_earth_rule(...) 0
#define oso_pr_rule(...) 0
#define OBSERVER(name) void name(void *a,void *n,void *m,unsigned i,unsigned long b,int s) {}
#define GUARD(name) int name(void *a,void *n,void *m,unsigned i,unsigned long b,int s) { return 0; }
OBSERVER(oso_temple_fight_before)
OBSERVER(oso_clark_written)
OBSERVER(oso_jano_written)
GUARD(oso_direct_unlock)
GUARD(oso_finish_unlock)
GUARD(oso_ball_unlock)
void oso_temple_fight_written(void *a,void *n,int s) {}
void oso_direct_written(int s) { check(0); }
void oso_finish_written(int s) { check(0); }
void oso_ball_written(int s) { check(0); }
#undef AI_M_stGetMindOfSuperObj
#define AI_M_stGetMindOfSuperObj(a) (HIE_fn_hGetSuperObjectObject(a)->h_Brain->p_stMind)
void fn_vOnAIErm_M_UpdateLastError(unsigned short id,char *text) { check(0); }
Node *fn_p_stOperatorGetPerso(Actor *a,Node *n,Actor **owner)
{ check(a==ctrl && n==dispatch+7 && n->uParam.p_stEngObjValue==objects+6); *owner=actors+6; return n+1; }
Node *fn_p_stEvalTree(Actor *a,Node *n,Param *out)
{ check(a==ctrl && n->eType==E_ti_Constant); M_Full_GetSetParam_Integer(out,n->uParam.lValue); return n+1; }
unsigned char fn_ucGetDsgVar(unsigned char id,unsigned char pos,AI_tdstMind *m,Param *v)
{ check(id==42 && pos==31 && m==minds+6); M_Full_GetSetParam_Integer(v,word); return C_VALID_GET; }
unsigned char fn_ucSetDsgVar(unsigned char id,unsigned char pos,AI_tdstMind *m,Param *v)
{ check(id==42 && pos==31 && m==minds+6); word=M_GetSetParam_lValue(v); ++writes; return C_VALID_SET; }
#pragma warning(push)
#pragma warning(disable:4244) /* stock M_vEvalNextVarId narrows the variable ordinal */
#include "native.inc"
#pragma warning(pop)

/* Model the checked I3 distance outcome and I2 selector. Stop at map permission. */
Node *fn_p_stIntelligenceEvalTreeEngine(Actor *a,Node *n,Param *out)
{
    check(a==ctrl && g_p_stIntelligence==&ai);
    M_Full_GetSetParam_ActionReturn(out,C_TREE_FINISHED);
    if (n==range) {
        float limit;
        memcpy(&limit,live+4,4);
        memcpy(live+8,&distance,4);
        ++measures;
        if (distance<limit) {
            OsoRule edge={"Astro_10",35,12,19,0,3,2};
            check(fn_ucChangeComportIntell(&ai,n[15].uParam.pComport));
            ++changes;
            oso_shell_exit_edge(ctrl,&edge,oso_shell_exit_mounted);
            M_Full_GetSetParam_ActionReturn(out,C_ACTION_CHANGE_COMPORT);
        }
    } else if (n==&preamble) ++saves;
    else if (n==dispatch && (unsigned char)live[14]==n[3].uParam.lValue) {
        check(fn_p_stSetBooleanInArray(ctrl,n+6)==n+11);
        ++requests;
        approved+=oso_shell_exit_map(ctrl,n+13,1,n[12].uParam.szString);
    }
    return n;
}

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{ check(ctx==hero && seat>=2 && seat<=4 && lease); return actors+seat-1; }
static void drop(void *ctx,unsigned seat,void *a) { check(ctx==hero && a==actors+seat-1); }
static void sample(unsigned seat,unsigned gen,unsigned seq,unsigned keys)
{ input[seat-1]=(OsoInputAge){seq,gen,0,1,1,1,keys,0}; }
static void tick(Actor *main)
{
    OsoSeatFrame f;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_stEngineStructure.g_hMainActor=main;
    check(oso_shell_main(&seats,main)==hero);
    oso_actor_frame(&f,&seats,roster|1,0,&serial);
    oso_shell_prepare(&seats,&f);
    memset(oso_applied,0,sizeof oso_applied);
    for (unsigned i=1;i<4;i++) if (roster&(1u<<i)) f.keys[i]=input[i].raw;
    oso_shell_inputs(&f,input,input);
    check(oso_seats_apply(&seats,&f)==1);
    for (unsigned i=1;i<4;i++) if ((f.ready&(1u<<i)) && seats.slot[i].current==f.keys[i])
        oso_applied[i]=input[i];
}
static void flight(unsigned mask)
{
    OsoRule open={"Astro_10",35,12,19,0,1,3},arm={"Astro_10",14,11,13,0,1,21},
            fly={"Astro_10",14,11,13,0,21,13};
    float limit=12.f;
    oso_seats_close(&seats);
    oso_shell_reset();
    oso_shell_exit_reset();
    roster=mask;
    client=paused=deaths=changes=measures=requests=writes=approved=saves=0;
    word=0x80000800;
    g_stEngineStructure.szLevelName="Astro_10";
    g_stEngineStructure.stEngineTimer.ulTrameNumber=0;
    for (unsigned i=0;i<8;i++) {
        actors[i].hFatherDyn=gp_stDynamicWorld;
        actors[i].hGlobalMatrix=(void *)actors;
        actors[i].hLinkedObject.p_stCharacter=objects+i;
        objects[i]=(tdstEngineObject){st+i,brains+i};
        brains[i].p_stMind=minds+i;
        st[i]=(Std){actors+i,0,0,0,10,30,GAM_C_Active|(i && i<4 ? GAM_C_Always : 0)};
    }
    gp_stDynamicWorld->hFirstElementDyn=ctrl;
    ctrl->hNextBrotherDyn=shell;
    st[4]=(Std){shell,13,11,13,10,30,GAM_C_Active};
    st[5]=(Std){ctrl,34,12,19,3,3,GAM_C_Active};
    ride_fields[32].ulOffsetInDsgMem=183;
    ride_fields[32].eDsgVarTypeId=eDsgVarType_Boolean;
    mounted[183]=0;
    memcpy(initial,&shell,4);
    memcpy(initial+4,&limit,4);
    initial[14]=(char)145;
    memcpy(live,initial,15);
    minds[4].p_stIntelligence=&motor; minds[4].p_stDsgMem=&ride_mem;
    minds[5].p_stIntelligence=&ai; minds[5].p_stDsgMem=&mem;
    motor.p_p_stScriptAI=&rules; motor.p_stCurrentComport=rides;
    actions.ucNbEntries=2; actions.p_stEntry=entries;
    ai.p_p_stScriptAI=&scripts; ai.p_stActionTable=&actions;
    ai.p_stCurrentComport=states;
    states[2]=(AI_tdstComport){&approach,NULL,1};
    states[1]=(AI_tdstComport){selectors,NULL,8};
    for (unsigned i=0;i<8;i++) selectors[i].p_stNodeInterpret=i==0 ? &preamble : i==1 ? dispatch : &unused;
    for (unsigned i=0;i<4;i++) {
        owners[i]=(mask&(1u<<i)) ? 101+i : 0;
        sample(i+1,owners[i],1,1u<<i);
    }
    ++serial;
    check(oso_seats_open(&seats,(OsoSeatOps){hero,spawn,drop},hero,1,serial,serial,1));
    tick(hero);
    check(fn_ucChangeComportIntell(&ai,states+2));
    oso_shell_exit_edge(ctrl,&open,oso_shell_exit_mounted);
    motor.p_stCurrentComport=rides+20;
    oso_shell_edge(shell,&arm);
    tick(hero);
    motor.p_stCurrentComport=rides+12;
    oso_shell_edge(shell,&fly);
    mounted[183]=1;
    st[0].ucMiscFlags=0;
    tick(shell);
    check(oso_shell_vehicle()==shell);
}
static void evaluate(float metres)
{
    distance=metres;
    fn_ucIntelligenceRulesEngine(ctrl,&ai);
}
static void leave(unsigned seat)
{
    roster&=~oso_seat_bit(seat);
    oso_host_presence(&seats,seat-1,owners[seat-1],owners[seat-1],roster,&serial);
}
static void mailbox(unsigned seat,const char *record)
{
    FILE *f=fopen("sample.txt","w+b");
    check(f && fputs(record,f)>=0);
    rewind(f);
    oso_mailbox_keys(input+seat-1,f);
    check(!ferror(f));
    fclose(f);
}
static unsigned pilot(void)
{
    void *main=NULL;
    unsigned seat=oso_shell_exit_mounted(&main);
    check(main==shell);
    return seat;
}
static void success(unsigned seat)
{
    check(pilot()==seat && !writes && !approved);
    evaluate(11.f);
    check(writes==1 && word==0x80001800 && changes==1 && approved==1 && saves==1 && requests==1);
    check(!oso_shell_exit_map(ctrl,dispatch+13,1,dispatch[12].uParam.szString));
}
static void interrupted_socket(void)
{
    flight(15);
    leave(1);
    tick(shell);
    check(!oso_player_actor(1) && pilot()==2);
    evaluate(13.f);
    leave(2);
    mailbox(3,""); /* no usable poll on the first guest succession frame */
    tick(shell);
    check(!oso_player_actor(2) && oso_shell_pilot()==3 && !pilot());
    evaluate(11.9f);
    check(!writes && !approved);
    mailbox(3,"7 4 103\n");
    tick(shell);
    check(pilot()==3 && oso_seat_key(&seats,3,4)==1);
#if OSO_P217
    check(!changes && !requests && !saves && measures==1);
    success(3);
    puts("PASS x86 P1 -> P2 -> P3 socket losses, missing poll -> authorized P3 exit");
#else
    evaluate(11.f);
    check(changes==1 && measures==2 && !approved && !writes && requests==2);
    puts("BASELINE x86 P1 -> P2 -> P3 missing poll: fresh P3 stranded in I2, 2 denials");
#endif
}
int main(void)
{
#include "retail.inc"
    flight(15);
    success(1);
    interrupted_socket();
    flight(14);
    check(!oso_player_actor(1) && pilot()==2);
    evaluate(12.f);
    check(!changes && measures==1);
    /* P2 loses eligibility after seat apply but before #35 runs. */
    deaths=2;
    check(!pilot());
    evaluate(11.9f);
    check(!writes && !approved);
    tick(shell);
    check(pilot()==3 && oso_seat_key(&seats,3,4)==1);
#if !OSO_P217
    for (int i=0;i<4;i++) { evaluate(11.f); tick(shell); }
    printf("BASELINE x86 P1 absent P2 loss -> P%u: I%u, range=%u changes=%u requests=%u writes=%u approved=%u\n",
           pilot(),(unsigned)((AI_tdstComport *)ai.p_stCurrentComport-states+1),
           measures,changes,requests,writes,approved);
    check(ai.p_stCurrentComport==states+1 && measures==2 && changes==1 && requests==5 && !writes && !approved);
    return 17;
#else
    check(!changes && !saves && !requests && ai.p_stCurrentComport==states+2);
    success(3);
    puts("PASS x86 P1 absent, P2 loss -> P3, single native write and map permission");
    flight(12);
    leave(3);
    mailbox(4,"8 2 103\n"); /* foreign generation cannot authorize P4 */
    tick(shell);
    check(oso_shell_pilot()==4 && !pilot());
    evaluate(10.f);
    mailbox(4,"9 2 104\n");
    tick(shell);
    evaluate(12.5f);
    check(pilot()==4 && measures==1 && !changes && !requests && !writes);
    success(4);
    puts("PASS x86 P3 -> P4, foreign generation rejected; fresh range required after retreat");
    flight(6);
    paused=1;
    evaluate(11.f);
    check(!changes && !measures);
    paused=0;
    tick(shell);
    success(2);
    flight(6);
    input[1].age=15;
    tick(shell);
    check(!pilot() && oso_shell_pilot()==2);
    g_ucNRule=1;
    g_p_stIntelligence=&ai;
    check(!oso_shell_interrupt(shell,range) && !oso_shell_interrupt(ctrl,range+1));
    client=1; check(!oso_shell_interrupt(ctrl,range)); client=0;
    g_ucIsInMacro=1; check(!oso_shell_interrupt(ctrl,range)); g_ucIsInMacro=0;
    ucIsInSchedule=1; check(!oso_shell_interrupt(ctrl,range)); ucIsInSchedule=0;
    g_stEngineStructure.szLevelName="Astro_00";
    check(!oso_shell_interrupt(ctrl,range));
    g_stEngineStructure.szLevelName="Astro_10";
    check(oso_shell_interrupt(ctrl,range));
    evaluate(11.f);
    check(!changes && !writes);
    sample(2,102,2,0);
    tick(shell);
    success(2);
    puts("PASS x86 retained P2, pause/expiry, actor/site/client/macro/schedule/map isolation");
    flight(6);
    leave(2);
    leave(3);
    tick(shell);
    evaluate(11.f);
    check(!pilot() && !changes && !writes);
    roster=4;
    oso_host_presence(&seats,2,103,103,roster,&serial);
    check(!oso_shell_connection(3,103,103) && oso_shell_connection(3,103,109));
    tick(shell); /* rebuild the reserved clone */
    tick(shell); /* old socket still cannot drive */
    check(!pilot());
    evaluate(10.f);
    check(!changes && !writes);
    sample(3,109,1,8);
    tick(shell);
    success(3);
    puts("PASS x86 reserved guest: stale socket refused, rotated P3 resumes and exits");
    flight(14);
    OsoRule crash={"Astro_10",14,11,13,0,13,12},loss={"Astro_10",14,11,13,0,12,20};
    motor.p_stCurrentComport=rides+11;
    oso_shell_edge(shell,&crash);
    evaluate(10.f);
    check(!pilot() && !changes && !writes);
    g_stEngineStructure.g_hNextMainActor=hero;
    motor.p_stCurrentComport=rides+19;
    oso_shell_edge(shell,&loss);
    g_stEngineStructure.g_hNextMainActor=NULL;
    for (int i=0;i<33;i++) tick(hero);
    check(!oso_shell_vehicle() && oso_shell_native_loss(shell) && !oso_shell_native_loss(ctrl));
    check(!approved && !writes);
    puts("PASS x86 crash handback and delayed loss, no exit");
    return 0;
#endif
}
