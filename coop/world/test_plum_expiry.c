/* world.plum_expiry_fixture: actual EvalMacro, F61, support/identity
 * helpers and PC macro images. Synthetic actors, clock and tree sink. */
#include <stdio.h>
#include <stdint.h>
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
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
typedef HIE_tdstSuperObject Actor;
typedef AI_tdstNodeInterpret Node;
typedef AI_tdstGetSetParam Param;
typedef struct {
    Actor *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,platform;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct tdstEngineObject_ { Std *h_StandardGame; Brain *h_Brain; } tdstEngineObject;
typedef struct {
    Brain brain;
    AI_tdstMind mind;
    AI_tdstDsgMem dsg;
    struct { char data[523]; } vars;
} OsoClone;
typedef struct { Actor *support; int simple; } Dyn;
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,C_AlwaysObjectType=65536 };
static Actor a[7],*fruit=a+4,*gp_stDynamicWorld=a+6,*gen[1]={a+5};
static Std st[6];
static tdstEngineObject obj[6];
static Dyn dyn[4];
static OsoClone oso_clones[4];
static struct { unsigned ulMaxNumberOfAlways; Actor *d_stAlwaysSuperObject,**d_hAlwaysGenerator; }
    g_stAlways={1,a+4,gen};
static struct { Actor *g_hMainActor,*g_hNextMainActor; const char *szLevelName; int xDemoMode; }
    engine={a,NULL,"Plum_10"};
static struct {
    unsigned session,local;
    Actor *hero;
    struct { Actor *actor; uint64_t lease; } slot[4];
    uint64_t reserved[4];
    unsigned seen;
    uint64_t localLease,tick;
} oso_native={1,1,a};
static unsigned long owners[4]={1,2,3,4},now,elapsed;
static unsigned active=15,combat=15,dead,fresh,oso_new_deaths,terminal,client,oso_presence_seen=1;
static int observed,delegated;
static char buf[143],cold[143];
static AI_tdstDsgVarInfo fields[34];
static AI_tdstDsgVar vars={NULL,fields,143,34};
static AI_tdstAIModel model;
static AI_tdstDsgMem mem={&model.p_stDsgVar,cold,buf};
static AI_tdstIntelligence ai;
static AI_tdstMind mind={&model,NULL,&ai,&mem};
static Brain brain={&mind};
static AI_tdstActionTableEntry entry[1];
static AI_tdstActionTable actions={entry,1};
static AI_tdstComport table[8];
static AI_tdstScriptAI script={table,8};
static AI_tdstMacro macros[21];
static AI_tdstListOfMacro list={macros,21};
static Node arm[24],fade[43],calls[6],*fade_call;
static AI_tdstTreeInterpret init[2]={{arm},{fade}},cursor[2],rules[6];
unsigned char g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
char gcGlobAleat;
AI_tdstIntelligence *g_p_stIntelligence=&ai;
Node *g_p_stTreeMacro;

#define g_stEngineStructure engine
#define GAM_g_ulAccumulatedTime now
#define AI_FUNC_ulCurrentTimerCount now
#define HIE_fn_hGetSuperObjectObject(p) ((p)->hLinkedObject.p_stCharacter)
#define HIE_fn_SO_bIsSuperimposed(p) ((p)->ulFlags)
#define fn_ucStandardGameGetPlatFormType(s) ((s)->platform)
#define DNM_tdstDynamics Dyn
#define DNM_M_bDynamicsIsComplexSize(d) (!(d)->simple)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->support)
static Dyn *oso_life_dyn(Actor *p) { return dyn+(p-a); }
static Actor *oso_player_actor(unsigned s) { return active&(1u<<(s-1)) ? oso_native.slot[s-1].actor : NULL; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
#define oso_actor_generation(i) oso_native.slot[(i)-1].lease
#define oso_seat() client
#define oso_active_roster() active
#define oso_combat_roster() combat
#define oso_campaign_deaths() dead
#define oso_dead_mask() dead
#define oso_fresh_clones() fresh
#define oso_hero_terminal(h) (terminal&(1u<<((h)-a)))
#define oso_life_wiped() 0
#define oso_impact_online() 1
#define OSO_ACTORS_IMPLEMENTATION
#include "oso_plum_presence.h"
#include "oso_driver_binding.h"
#include "helpers.inc"
static void oso_ai_observe(void *actor,unsigned rule,const char *label,int seat)
{
    CHECK(actor==fruit && rule==g_ucNRule);
    observed=!strcmp(label,"PLUM_DISTANCE_SEAT") ? seat : -seat;
}
#include <oso_plum_expiry.h>
#define oso_water_macro(a,b,c,d) (d)
#define oso_wipe_charge_macro(a,b,c) ((void)0)
#define oso_wipe_charge_return(a,b,c,d,e) ((void)(d))
#define OSO_PLUM_EXPIRY
#include "macro.inc"
#include "time.inc"
Node *fn_p_stEvalTree(Actor *actor,Node *n,Param *out)
{
    CHECK(actor==fruit && n==fade+6 && n->uParam.lValue==21);
    memcpy(&out->uParam.ulValue,buf+80,4);
    return n+1;
}
Node *fn_p_stIntelligenceEvalTreeEngine(Actor *actor,Node *n,Param *out)
{
    CHECK(actor==fruit && (n==arm || n==fade));
    delegated++;
    if (n==fade) {
        CHECK(fn_p_stTimeFunction(actor,n+6,out)==n+7);
        elapsed=out->uParam.ulValue;
    }
    M_Full_GetSetParam_ActionReturn(out,C_TREE_FINISHED);
    return n;
}
static void node(Node *n,int depth,int type,long arg)
{
    n->ucDepth=(unsigned char)depth;
    n->eType=(unsigned char)type;
    n->uParam.lValue=arg;
}
static void phase(unsigned j)
{
    static const unsigned char counts[]={4,6,3,2,4},which[]={2,3,2,1,2};
    Node *n=calls+1;
    ai.p_stCurrentComport=table+3+j;
    table[3+j]=(AI_tdstComport){rules,NULL,counts[j]};
    rules[which[j]-1].p_stNodeInterpret=n;
    rules[0].p_stNodeInterpret=calls;
    node(calls,1,39,(long)(macros+17));
    node(n,1,0,0); node(n+1,2,11,12); node(n+2,1,0,8);
    node(n+3,2,39,(long)(macros+1)); node(n+4,0,8,0);
    fade_call=n+3;
}
static void write32(unsigned offset,unsigned long value) { memcpy(buf+offset,&value,4); }
static void setup(int uid,float radius,int source)
{
    int first=source && source!=33;
    engine.szLevelName=first ? "Plum_00" : "Plum_10";
    st[4]=(Std){fruit,source ? C_AlwaysObjectType : uid-1,first ? 10 : 14,first ? 10 : 15,
                0,0,GAM_C_Active|(source ? GAM_C_Always : 0),1};
    st[5]=(Std){a+5,source-1,first ? 10 : 14,first ? 18 : 23};
    memset(buf,0,sizeof buf);
    write32(40,2000); write32(44,source ? 5000 : 3500);
    memcpy(cold,buf,sizeof buf);
    memcpy(buf+48,&radius,4);
    if (!source) memcpy(cold+48,&radius,4);
    phase(1);
}
static void armed(void)
{
    buf[140]=1;
    write32(40,0); write32(44,650); write32(48,0); write32(80,100);
    now=800;
}
static void invoke(Node *call,unsigned rule,int expected)
{
    Param out={0};
    char expected_buf[143],before[143];
    unsigned char depth=g_ucIsInMacro;
    memcpy(expected_buf,buf,sizeof buf);
    memcpy(before,cold,sizeof cold);
    if (expected<0) memcpy(expected_buf+80,&now,4);
    g_ucNRule=(unsigned char)rule;
    observed=delegated=0;
    CHECK(fn_p_stEvalMacro(fruit,call,&out)==call+1);
    CHECK(M_GetSetParam_ActionReturnValue(&out)==C_ACTION_ENGINE_CONTINUE);
    CHECK(!g_p_stTreeMacro && g_ucIsInMacro==depth);
    if (observed!=expected || delegated!=(expected<=0))
        fprintf(stderr,"%s #%ld R%d r%u expected %d, saw %d, dispatches %d\n",
                engine.szLevelName,st[4].otObjectPersonalType+1,
                (int)((AI_tdstComport *)ai.p_stCurrentComport-table)+1,rule,expected,observed,delegated);
    CHECK(observed==expected && delegated==(expected<=0));
    CHECK(!memcmp(buf,expected_buf,sizeof buf) && !memcmp(cold,before,sizeof cold));
    if (expected<0) CHECK(!elapsed);
}
static void drivers(const char *row)
{
    FILE *f=fopen("drivers.txt","wb");
    CHECK(f && fputs(row,f)>=0 && !fclose(f));
}
static void ride(unsigned i,Actor *support) { a[i].hFatherDyn=dyn[i].support=support; }
int main(void)
{
    static const int ids[]={107,119,143,203},radii[]={25,60,35,50};
    static const int generators[]={19,20,23,28,67,68,73,33},limits[]={19,16,22,30,18,25,18,25};
    static const unsigned fade_rules[]={2,3,2,1,2};
    const char *party="15 1 2 3 4 11 12 13 14\n";
    FILE *f=fopen("nodes.bin","rb");
    CHECK(f && sizeof(Node)==8 && fread(arm,sizeof arm,1,f) && fread(fade,sizeof fade,1,f) && !fclose(f));
    CHECK(!_putenv_s("OSO_DIR","."));
    drivers(party);
    for (int i=0;i<6;i++) {
        a[i].ulTypeOfLinkedObject=HIE_C_ulActor;
        a[i].hLinkedObject.p_stCharacter=obj+i;
        a[i].hGlobalMatrix=gp_stDynamicWorld;
        obj[i].h_StandardGame=st+i;
        if (i<4) {
            OsoClone *c=oso_clones+i;
            st[i]=(Std){a+i,i ? C_AlwaysObjectType+i : 0,0,0,12,12,GAM_C_Active|(i ? GAM_C_Always : 0)};
            oso_native.slot[i].actor=a+i; oso_native.slot[i].lease=i+1;
            obj[i].h_Brain=&c->brain;
            c->brain.p_stMind=&c->mind; c->mind.p_stDsgMem=&c->dsg; c->dsg.p_cDsgMemBuffer=c->vars.data;
        }
    }
    fruit->hFatherDyn=gp_stDynamicWorld;
    obj[4].h_Brain=&brain;
    fields[12]=(AI_tdstDsgVarInfo){140,0}; fields[13]=(AI_tdstDsgVarInfo){40,5};
    fields[14]=(AI_tdstDsgVarInfo){44,5}; fields[15]=(AI_tdstDsgVarInfo){48,7};
    fields[21]=(AI_tdstDsgVarInfo){80,5}; fields[29]=(AI_tdstDsgVarInfo){112,5};
    model.p_stScriptAIReflex=&script; model.p_stListOfMacro=&list; model.p_stDsgVar=&vars;
    ai.p_p_stScriptAI=&model.p_stScriptAIReflex; ai.p_stActionTable=&actions;
    macros[17]=(AI_tdstMacro){init,cursor}; macros[1]=(AI_tdstMacro){init+1,cursor+1};
    arm[5].uParam.p_stEngObjValue=fade[31].uParam.p_stEngObjValue=fade[37].uParam.p_stEngObjValue=obj;
    ride(1,fruit);
    for (int i=0;i<4;i++) {
        setup(ids[i],(float)radii[i],0);
        for (unsigned j=0;j<5;j++) {
            phase(j); invoke(calls,1,2);
            armed(); invoke(fade_call,fade_rules[j],-2);
            setup(ids[i],(float)radii[i],0);
        }
    }
    for (int i=0;i<8;i++) {
        setup(0,(float)limits[i],generators[i]);
        invoke(calls,1,2); armed(); invoke(fade_call,3,-2);
        gen[0]=NULL; invoke(fade_call,3,0); gen[0]=a+5;
    }
    puts("PASS 4 fixed x 5 reflexes and 8 generated fruit profiles, native macro return and F61");
    setup(119,60,0);
    ride(1,NULL); invoke(calls,1,0); /* unoccupied, stock M17 */
    armed(); now=749; invoke(fade_call,3,0); CHECK(elapsed==649);
    now=750; invoke(fade_call,3,0); CHECK(elapsed==650);
    ride(1,fruit); invoke(fade_call,3,-2); /* boards on expiry */
    now=6000; ride(2,fruit); ride(1,NULL); invoke(fade_call,3,-3);
    now=6650; dead=4; invoke(fade_call,3,0); CHECK(elapsed==650);
    dead=0; ride(2,NULL); ride(3,fruit); active=9;
    drivers("9 1 2 3 4 11 0 0 14\n"); invoke(fade_call,3,-4);
    active=1; drivers("1 1 2 3 4 11 0 0 0\n");
    invoke(fade_call,3,0); /* reserved slot, stale physical link */
    ride(3,NULL); active=15; drivers(party); ride(1,fruit);
    now=7300; write32(44,5000); invoke(fade_call,3,0); CHECK(elapsed==650);
    write32(44,650); write32(40,1); invoke(fade_call,3,0);
    write32(40,0); buf[140]=0; invoke(fade_call,3,0);
    buf[140]=1; fade[40].uParam.lValue++; invoke(fade_call,3,0); fade[40].uParam.lValue--;
    now=8000; gcGlobAleat=1; invoke(fade_call,3,0); gcGlobAleat=0;
    puts("PASS late boarding, rider handoff, sparse P4, death/disconnect, 649/650 boundary and alternate fades");
    setup(64,0,0); invoke(calls,1,0);
    setup(119,35,0); invoke(calls,1,0); /* #143's radius on #119 */
    setup(119,60,0);
    ride(0,fruit); ride(1,NULL); invoke(calls,1,0); /* literal Ray alone */
    ride(1,fruit); invoke(calls,1,2); ride(0,NULL);
#define REJECT(change,undo) do { change; invoke(calls,1,0); undo; } while (0)
    REJECT(a[1].hFatherDyn=a+5,a[1].hFatherDyn=fruit);
    REJECT(dyn[1].support=a+5,dyn[1].support=fruit);
    REJECT(dyn[1].simple=1,dyn[1].simple=0);
    REJECT(a[1].ulFlags=1,a[1].ulFlags=0);
    REJECT(terminal=2,terminal=0);
    REJECT(st[1].ucHitPoints=0,st[1].ucHitPoints=12);
    REJECT(oso_new_deaths=2,oso_new_deaths=0);
    REJECT(combat=13,combat=15);
    REJECT(fresh=2,fresh=0);
    REJECT(oso_native.reserved[1]=2,oso_native.reserved[1]=0);
    REJECT(oso_presence_seen=0,oso_presence_seen=1);
    REJECT(oso_native.slot[1].lease=0,oso_native.slot[1].lease=2);
    REJECT(oso_native.slot[1].lease=3,oso_native.slot[1].lease=2);
    REJECT(owners[1]=0,owners[1]=2);
    REJECT(obj[1].h_Brain=obj[2].h_Brain,obj[1].h_Brain=&oso_clones[1].brain);
    REJECT(drivers("15 1 2 3 4 11 0 13 14\n"),drivers(party));
    REJECT(drivers("15 1 9 3 4 11 12 13 14\n"),drivers(party));
    REJECT(active=1,active=15);
    REJECT(client=2,client=0);
    REJECT(engine.szLevelName="Plum_20",engine.szLevelName="Plum_10");
    REJECT(st[4].otObjectModelType=16,st[4].otObjectModelType=15);
    REJECT(st[4].otObjectPersonalType=63,st[4].otObjectPersonalType=118);
    REJECT(arm[5].uParam.p_stEngObjValue=obj+1,arm[5].uParam.p_stEngObjValue=obj);
    REJECT(arm[19].uParam.lValue=651,arm[19].uParam.lValue=650);
    REJECT(fields[21].ulOffsetInDsgMem=84,fields[21].ulOffsetInDsgMem=80);
    REJECT(mem.p_cDsgMemBufferInit=buf,mem.p_cDsgMemBufferInit=cold);
    REJECT(ai.p_stCurrentComport=table,ai.p_stCurrentComport=table+4);
    REJECT(gcGlobAleat=2,gcGlobAleat=0);
    REJECT(ucIsInSchedule=1,ucIsInSchedule=0);
    REJECT(g_ucIsInMacro=1,g_ucIsInMacro=0);
    fn_vUseCurrentActionTableEntry(&ai,1,calls);
    invoke(calls,1,0);
    fn_vUnuseCurrentActionTableEntry(&ai);
    invoke(calls,2,0);
    invoke(calls,1,2);
    puts("PASS support, identity, driver, solo/client, script, schema and dispatch negatives");
    return 0;
}
