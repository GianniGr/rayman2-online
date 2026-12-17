/* Isolated C11 fixture. PC DSG offsets require an x86 compiler. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../world/oso_respawn.h"

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_TooFar=128, GAM_C_CustBitUnseenFrozen=4096,
       GAM_C_CustBitOutOfVisibility=2048, GAM_C_CustBitUsesTransparencyZone=0x200000,
       GAM_C_CustBitNoAI=65536, OSO_ENCOUNTER_IDLE=0,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2, eDsgVarType_Integer=5,
       eDsgVarType_Perso=9, eDsgVarType_Text=14, eDsgVarType_PersoArray=18,
       eDsgVarType_IntegerArray=21, eDsgVarType_TextArray=23,
       E_ti_Condition=1, E_ti_Procedure=4, E_ti_Field=9, E_ti_Button=14,
       eCond_PressedBut=44, eCond_JustPressedBut=45,
       eProc_ChangeOneCustomBit=174, eProc_KillPerso=139 };
typedef struct {
    char level[16],event[16],destination[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to,group;
} OsoRule;
typedef union { int lValue; void *hSuperObject; } C_TypeOfArrayElement;
typedef struct { unsigned eType,ucMaxSize; C_TypeOfArrayElement d_ArrayElement[1]; } tdstArray;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; size_t ulSize; unsigned ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    unsigned eType;
    union { int eCondId,eProcedureId,eFieldId; void *hInputAction; } uId;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; AI_tdstComport *p_stPrevComport,*p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,ucHitPointsMax;
    unsigned long ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
struct Actor {
    struct Actor *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    Std st;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstComport c[9];
    AI_tdstScriptAI script,*table;
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*desc;
    AI_tdstDsgVarInfo fields[120];
    char data[4148];
};
_Static_assert(sizeof(void *)==4,"compile the PC fixture with vcvars32");
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static struct Actor world,inactive,a[80],*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&inactive;
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static int actions[23];
static struct { int *d_stEntryElementArray; unsigned ulNumberOfEntryElement; } IPT_g_hInputStructure={actions,23};
static AI_tdstNodeInterpret down[41],up[21],confirm[23],film[1094],receive[188];
static Rule rules[5]={{down},{up},{NULL},{confirm},{NULL}},plans[6]={{NULL},{NULL},{film}},rx[2]={{receive}};
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static unsigned long oso_cut,oso_cut_group,oso_outer,oso_entry_actor,oso_final_group,scene;
static int oso_visit_started=1,host=1,paused,reconnecting,wiped,local;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,oso_stage;
static long oso_movie_actor;
static const char *oso_scene_destination;
static unsigned active,live,cell;
static unsigned long owner[4],generation[4],now;
static uint64_t lease[4];
static FILE *oso_trace;
static int oso_director_map_equal(const char *x,const char *y) { return !strcmp(x,y); }
static int oso_director_host(void) { return host; }
static unsigned long oso_scene_id(void) { return scene; }
static int oso_reflex(void *actor,unsigned n) { (void)actor; (void)n; return 0; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }
static OsoLife life;
static int oso_dead_mask(void) { return (int)life.dead; }
static unsigned oso_campaign_live(unsigned playing) { (void)playing; return active&live&~life.dead; }
static unsigned oso_active_roster(void) { return active; }
static void *oso_player_actor(unsigned seat) { return active&(1u<<(seat-1)) ? &a[seat] : NULL; }
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return lease[seat-1]; }
static struct Actor *oso_credit_world(void) { return &world; }
static AI_tdstMind *oso_temple_mind(struct Actor *x) { return &x->mind; }
static int oso_world_cell_value(unsigned i,unsigned *out) { *out=cell; return i==34; }
int oso_mine_active(void) { return 0; }
void *oso_mine_vehicle(void) { return NULL; }
static int oso_campaign_page_vote(unsigned long token) { (void)token; assert(0); return 0; }
static void oso_dispatch(const OsoRule *r)
{
    assert(r->actor==65 && !r->group && !r->destination[0]);
    if (!strcmp(r->event,"SCENE")) { assert(!scene); scene=oso_cut=23; }
    else { assert(!strcmp(r->event,"END_SCENE")); scene=oso_cut=0; }
}
#define OSO_POLOC_FIXTURE
#include "oso_poloc_dialogue.h"
#include "oso_mine_movie.h"
static struct Actor *oso_ly_find(long id,long family,long model,const char *name)
{
    assert(name && *name);
    return oso_mine_movie_find(id,family,model,0);
}
static char sample[100];
static const char *bad_drivers;
static FILE *record(const char *row)
{
    FILE *f=tmpfile();
    assert(f && fputs(row,f)>=0);
    rewind(f);
    return f;
}
FILE *oso_open_driver_snapshot(void)
{
    char row[100];
    snprintf(row,sizeof row,"%u %lu %lu %lu %lu %lu %lu %lu %lu\n",active,
             owner[0],owner[1],owner[2],owner[3],generation[0],generation[1],generation[2],generation[3]);
    return record(bad_drivers ? bad_drivers : row);
}
static unsigned opened;
static FILE *input_file(const char *path,const char *mode)
{
    assert(!strcmp(mode,"rb") && sscanf(path,"stub/jano%u.txt",&opened)==1);
    return *sample ? record(sample) : NULL;
}
static const char *env(const char *k)
{
    if (!strcmp(k,"OSO_DIR")) return "stub";
    if (!strcmp(k,"OSO_EXPECT_MAP")) return "Vulca_20";
    assert(!strcmp(k,"OSO_LOCAL_FIRST"));
    return local ? "1" : NULL;
}
#define fopen input_file
#define getenv env
#include "oso_jano_choice.h"
#undef getenv
#undef fopen

static void actor(int id,int family,int model,unsigned count,unsigned fields,unsigned size)
{
    struct Actor *x=&a[id];
    x->st=(Std){x,id-1,family,model,GAM_C_Active,0,0,0};
    x->hFatherDyn=&world;
    x->hNextBrotherDyn=world.hFirstElementDyn;
    world.hFirstElementDyn=x;
    x->obj.h_Brain=&x->brain;
    x->brain.p_stMind=&x->mind;
    x->mind=(AI_tdstMind){&x->ai,&x->mem};
    x->script=(AI_tdstScriptAI){x->c,count};
    x->table=&x->script;
    x->ai=(AI_tdstIntelligence){&x->table,x->c,x->c};
    x->vars=(AI_tdstDsgVar){x->fields,size,fields};
    x->desc=&x->vars;
    x->mem=(AI_tdstDsgMem){&x->desc,x->data};
}
static void number(int id,int i,unsigned offset,int value)
{
    a[id].fields[i]=(AI_tdstDsgVarInfo){offset,5};
    memcpy(a[id].data+offset,&value,sizeof value);
}
static void link(int id,int i,unsigned offset,int target)
{
    struct Actor *p=&a[target];
    a[id].fields[i]=(AI_tdstDsgVarInfo){offset,9};
    memcpy(a[id].data+offset,&p,sizeof p);
}
static tdstArray *array(int id,int i,unsigned offset,unsigned kind,unsigned item,unsigned size)
{
    tdstArray *t=(tdstArray *)(a[id].data+offset);
    a[id].fields[i]=(AI_tdstDsgVarInfo){offset,kind};
    t->eType=item; t->ucMaxSize=size;
    return t;
}
static void rule(int id,unsigned index)
{
    g_p_stIntelligence=&a[id].ai;
    g_ucNRule=index;
}
static void edge(int id,unsigned from,unsigned to,unsigned index)
{
    OsoRule r={"Vulca_20","","",id,0,0,0,from,to,0};
    rule(id,index);
    a[id].ai.p_stPrevComport=a[id].c+from-1;
    a[id].ai.p_stCurrentComport=a[id].c+to-1;
    assert(oso_jano_edge(&a[id],&r,a[id].script.ulNbComport));
}
static void seats(unsigned mask)
{
    active=live=mask;
    for (unsigned i=0;i<4;i++) {
        owner[i]=generation[i]=(mask&(1u<<i)) ? i+1 : 0;
        lease[i]=UINT64_C(0x100000000)+i+1;
    }
}
static void prompt(void)
{
    a[65].data[4128]=10; a[65].data[4127]=19; a[65].data[4120]=1;
    a[76].st.ulCustomBits=0;
    edge(76,3,4,1);
    assert(oso_jano_open());
}
static void setup(unsigned mask)
{
    tdstArray *t;
    oso_jano_reset();
    memset(a,0,sizeof a);
    world.hFirstElementDyn=NULL;
    scene=oso_cut=oso_movie_actor=0;
    g_stEngineStructure.szLevelName="Vulca_20";
    g_stEngineStructure.g_hMainActor=&a[1];
    seats(mask);
    actor(1,0,0,1,1,1); a[1].st.ulCustomBits=0x12000;
    actor(41,15,18,1,1,1); actor(61,19,24,9,120,4147);
    actor(62,20,25,2,6,40); actor(65,19,24,9,120,4147);
    actor(67,21,26,2,15,60); actor(75,19,27,3,15,1026); actor(76,23,30,5,12,160);
    link(62,5,36,67); link(67,6,24,65); link(67,7,28,62); link(67,8,32,76);
    link(65,3,96,1); link(65,4,100,62); link(65,5,104,75); link(65,44,2344,41); link(65,65,2444,76);
    number(65,49,2384,1120);
    t=array(65,0,0,18,9,20); t->d_ArrayElement[0].hSuperObject=&a[67]; t->d_ArrayElement[19].hSuperObject=&a[76];
    t=array(65,15,120,23,14,40);
    for (int j=0;j<15;j++) t->d_ArrayElement[j].lValue=20193+j;
    a[65].fields[14]=(AI_tdstDsgVarInfo){4141,2}; a[65].data[4141]=15;
    a[65].fields[83]=(AI_tdstDsgVarInfo){4128,2}; a[65].fields[84]=(AI_tdstDsgVarInfo){4127,2};
    a[65].fields[91]=(AI_tdstDsgVarInfo){4120,0};
    t=array(76,0,0,23,14,3); t->d_ArrayElement[0].lValue=137; t->d_ArrayElement[1].lValue=138;
    t=array(76,2,24,21,5,3); t->d_ArrayElement[0].lValue=12; t->d_ArrayElement[1].lValue=14;
    number(76,1,20,2); number(76,3,44,0);
    a[76].c[3]=(AI_tdstComport){rules,5}; a[65].c[3]=(AI_tdstComport){plans,6};
    a[62].c[1]=(AI_tdstComport){rx,2}; a[62].ai.p_stCurrentComport=a[62].c+1;
    up[3].eType=down[21].eType=E_ti_Field; up[3].uId.eFieldId=down[21].uId.eFieldId=13;
    confirm[1].eType=E_ti_Condition; confirm[1].uId.eCondId=eCond_JustPressedBut;
    confirm[2].eType=E_ti_Button; confirm[2].uId.hInputAction=actions+9;
    edge(65,1,3,4); assert(!scene);
    edge(65,3,4,1); assert(oso_jano_prompt()==23);
    prompt();
}
static void step(unsigned keys)
{
    unsigned long origin;
    unsigned seat,row;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    ++now;
    if (oso_jano_publish(now,&origin,&seat,&row)) {
        assert(origin==oso_jano.start);
        assert(seat==oso_jano.driver.seat && row==oso_jano_row());
        if (keys!=99) snprintf(sample,sizeof sample,"23 %lu %lu %lu %u\n",origin,
                  oso_jano.driver.seat ? generation[oso_jano.driver.seat-1] : 0,now,keys);
    }
    oso_jano_tick();
}
static int press(void)
{
    rule(76,4);
    return (int)oso_jano_button(&a[76],actions+9,confirm+3,1);
}
static void finish(unsigned expected)
{
    assert(press() && !press() && oso_jano.selection==expected && !oso_jano.result);
    edge(76,4,5,4);
    assert(!oso_jano.result && !oso_jano.open);
    a[76].st.ucHitPoints=expected;
    a[76].st.ulCustomBits=1ul<<28;
    edge(76,5,2,1);
    assert(oso_jano.result==expected && !oso_jano.plan);
    rule(65,3);
    a[65].data[4120]=0;
    for (unsigned j=expected-1;j<=expected;j++) {
        a[65].data[4128]=(char)j;
        oso_jano_plan(&a[61],film+25);
        oso_jano_plan(&a[65],film+26);
        assert(oso_jano.plan!=20193+j);
        oso_jano_plan(&a[65],film+38);
        assert(oso_jano.plan==20193+j);
    }
}
static void branches(void)
{
    setup(15);
    assert(!press());
    step(32); step(32); assert(!press() && opened==1);
    step(0); assert(!press());
    step(16); assert(!press()); /* A is not a menu sample. */
    step(0);
    step(32); finish(12);
    assert(!oso_jano.signal && !oso_jano.written && !oso_jano.requested);
    unsigned long first=oso_jano.start;
    prompt();
    step(32); step(32); assert(!press() && oso_jano.start!=first);
    step(0); step(2);
    rule(76,1);
    assert(oso_jano_axis(&a[76],down+21,-12)==100 && !oso_jano_axis(&a[76],down+20,50));
    number(76,3,44,1); /* Simulated native ++d3, never changed by the adapter. */
    step(1); rule(76,2);
    assert(oso_jano_axis(&a[76],up+3,0)==-100);
    number(76,3,44,0);
    step(2); number(76,3,44,1); step(0); step(32); finish(14);
    number(65,96,2520,97); a[62].st.ucHitPointsMax=97;
    oso_jano_signal(&a[61],&a[62],film+813,97);
    oso_jano_signal(&a[65],&a[67],film+813,97);
    assert(!oso_jano.signal);
    oso_jano_signal(&a[65],&a[62],film+813,97);
    assert(oso_jano.signal);
    rule(62,1); number(62,0,0,97);
    oso_jano_written(&a[62],receive+154,&world.mind,42,1119,1);
    cell=0x80000000u;
    oso_jano_written(&a[62],receive+154,&a[62].mind,42,1119,1);
    oso_jano_written(&a[62],receive+155,&world.mind,42,1119,1);
    assert(!oso_jano.written);
    oso_jano_written(&a[62],receive+154,&world.mind,42,1119,1);
    assert(oso_jano.written);
    oso_jano_request(&a[41],receive+171,"Mapmonde");
    assert(!oso_jano.requested);
    oso_jano_request(&a[62],receive+171,"ski_10");
    assert(oso_jano.requested);
    edge(65,4,2,3);
    assert(!scene && !oso_jano.token);
}
static void delegation(void)
{
    setup(12); local=1; step(0); assert(!oso_jano.driver.seat);
    local=0; owner[0]=10; step(0); assert(!oso_jano.driver.seat);
    owner[0]=0; step(0); step(0); assert(opened==3 && oso_jano.driver.armed);
    seats(14); step(0); assert(opened==3);
    generation[2]=9; step(32); step(32); assert(!press());
    step(0); step(32); generation[2]=10; assert(!press()); /* reconnect after sample */
    step(0); ++lease[2]; step(32); step(32); assert(!press());
    step(0); owner[2]=generation[2]=11; step(32); step(32); assert(!press());
    step(0); live&=~4u; step(32); step(32); assert(opened==2 && !press());
    step(0); step(32); finish(12);
    setup(10); step(0); step(0); assert(opened==2);
    seats(11); step(32); step(32); assert(opened==1 && !press());
    live&=~1u; step(0); assert(!oso_jano.driver.seat);
}
static void casualty(unsigned deaths)
{
    OsoLifeFrame frame={active,deaths,0,0,0};
    life.clock_paused=!!scene;
    OsoDecision d=oso_life_step(&life,frame,(OsoCheckpoint){0});
    assert(d.action==OSO_SPECTATE && (life.dead&deaths)==deaths);
}
static int survivors(void)
{
    for (int drop=0;drop<=1;drop++) {
        OsoReturn slots[4]={0};
        life=(OsoLife){0};
        setup(11); local=drop; cell=0;
        oso_life_presence(&life,slots,owner,active);
        step(0); step(0); step(32);
        assert(oso_jano.driver.seat==1 && oso_jano.driver.confirm);
        unsigned long start=oso_jano.start;
        casualty(1); assert(!press());
        for (unsigned i=0;i<=OSO_RESPAWN_TICKS;i++) {
            casualty(0);
            step(32);
            assert(!press());
        }
        assert(life.dead==1 && life.ticks[0]==OSO_RESPAWN_TICKS && oso_jano_open());
        if (!oso_jano.driver.seat) {
            puts("BLOCKED: #76 open, P1 dead for 601 scene ticks, P2/P4 alive, no driver");
            return 0;
        }
        assert(oso_jano.driver.seat==2 && !oso_jano.driver.armed);
        step(0); step(2); rule(76,1);
        assert(oso_jano_axis(a+76,down+21,0)==100);
        number(76,3,44,1); /* native menu moved to No treasure */
        step(0); step(32); assert(oso_jano.driver.confirm);
        if (drop) {
            active&=~2u; generation[1]=0; /* P2 socket held */
            oso_life_presence(&life,slots,owner,active);
        } else casualty(2);
        assert(!press());
        step(32); step(32);
        assert(oso_jano.driver.seat==4 && !press() && oso_jano.start==start);
        assert(oso_jano_row()==14 && !oso_jano.selection && !oso_jano.written);
        step(0); step(32); finish(14);
        assert(!cell && oso_jano.plan==20207 && !oso_jano.written && !oso_jano.requested);
        number(65,96,2520,97); a[62].st.ucHitPointsMax=97;
        oso_jano_signal(a+65,a+62,film+813,97);
        rule(62,1); number(62,0,0,97); cell=0x80000000u;
        oso_jano_written(a+62,receive+154,&world.mind,42,1119,1);
        oso_jano_request(a+62,receive+171,"ski_10");
        assert(oso_jano.requested);
        edge(65,4,2,3); assert(!scene);
    }
    OsoReturn slots[4]={0};
    local=0; life=(OsoLife){0}; cell=0;
    setup(3);
    oso_life_presence(&life,slots,owner,active);
    casualty(1);
    active=2; generation[0]=0;
    oso_life_presence(&life,slots,owner,active);
    step(0); assert(!oso_jano.driver.seat && slots[0].dead);
    active=3; generation[0]=5; /* same owner returns dead */
    oso_life_presence(&life,slots,owner,active);
    assert(life.dead==1);
    lease[0]=0; step(0); assert(!oso_jano.driver.seat);
    lease[0]=UINT64_C(0x100000005);
    step(0); step(0); assert(oso_jano.driver.seat==2);
    step(32);
    owner[0]=generation[0]=6; ++lease[0]; /* replacement comes in alive */
    oso_life_presence(&life,slots,owner,active);
    assert(!life.dead && !press());
    step(32); step(32); assert(oso_jano.driver.seat==1 && !press());
    step(0); step(32); finish(12);
    assert(!oso_jano.signal && !oso_jano.written && !oso_jano.requested);
    puts("PASS Jano: paused death, guest death/drop, survivor choice, P1 return");
    return 1;
}
static void reject(void)
{
    setup(1);
    assert(!oso_jano_button(&a[65],actions+20,NULL,1));
    assert(oso_jano_button(&a[61],actions+20,NULL,1));
    assert(oso_jano_button(&a[75],actions+21,NULL,1));
    assert(oso_jano_axis(&a[65],down+21,77)==77);
    step(0); step(0); step(35); step(32); assert(!press());
    step(0); sample[0]=0; step(99); step(32); assert(!press());
    step(0); bad_drivers="1 1 0 0 0 99"; step(32); bad_drivers=NULL; step(32); assert(!press());
    step(0); step(64); step(32); assert(!press());
    step(0); paused=1; step(32); paused=0; step(32); assert(!press());
    step(0); scene=29; step(32); scene=23; step(32); assert(!press());
    step(0); step(32);
    rule(76,4); assert(!oso_jano_button(&a[76],actions+9,confirm+2,1));
    g_ucIsInMacro=1; assert(!press()); g_ucIsInMacro=0;
    link(65,4,100,67); assert(!press()); link(65,4,100,62);
    step(0); step(32);
    a[65].data[4120]=0; assert(!press()); a[65].data[4120]=1;
    step(0); step(32);
    a[65].data[4128]=11; assert(!press()); a[65].data[4128]=10;
    step(0); step(32);
    ++lease[0]; assert(!press());
    step(0); step(0);
    for (int i=0;i<16;i++) step(99);
    step(32); assert(!press());
    step(0);
    snprintf(sample,sizeof sample,"23 %lu 1 %lu 32\n",oso_jano.start,now);
    step(99); assert(!press()); /* same source tick, changed mask */
    step(0);
    snprintf(sample,sizeof sample,"23 %lu 9 %lu 32\n",oso_jano.start,now+1);
    step(99); assert(!press());
    step(0); step(32); assert(press());
    edge(76,4,5,4); a[76].st.ucHitPoints=12; edge(76,5,2,1);
    assert(!oso_jano.result);
    oso_jano_reset(); assert(!press());
    host=0; assert(press()); host=1;
}
static void activation(void)
{
    setup(3);
    for (int id=75; id<=76; id++) {
        Std *st=&a[id].st;
        st->ulCustomBits=0x201801;
        assert(oso_jano_choice_due(&a[id]));
        assert(!oso_jano_choice_due(&a[65]));
        st->ucMiscFlags=0; assert(!oso_jano_choice_due(&a[id]));
        st->ucMiscFlags=GAM_C_Active|GAM_C_TooFar; assert(!oso_jano_choice_due(&a[id]));
        st->ucMiscFlags=GAM_C_Active;
        st->ulCustomBits|=GAM_C_CustBitNoAI; assert(!oso_jano_choice_due(&a[id]));
        st->ulCustomBits=0x201801;
        paused=1; assert(!oso_jano_choice_due(&a[id])); paused=0;
        host=0; assert(!oso_jano_choice_due(&a[id])); host=1;
        assert(oso_jano_choice_due(&a[id]) && st->ulCustomBits==0x201801);
    }
    oso_jano_reset();
    assert(!oso_jano_choice_due(&a[76]));
}
int main(void)
{
    now=100;
    branches();
    delegation();
    reject();
    activation();
    if (!survivors()) return 1;
    puts("PASS Jano choice: menu sites, both native branches, receiver, driver churn and rearm");
    return 0;
}
