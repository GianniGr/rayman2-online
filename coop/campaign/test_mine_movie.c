/* Isolated C11 fixture: use the same DSG reader as GameEng.c. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define OSO_POLOC_FIXTURE
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536, OSO_ENCOUNTER_IDLE=0,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2, eDsgVarType_Integer=5,
       eDsgVarType_Perso=9, eDsgVarType_Text=14, eDsgVarType_TextArray=23,
       E_ti_Condition=1, E_ti_Procedure=4, E_ti_Button=14, eCond_PressedBut=44,
       eProc_ChangeOneCustomBit=174, eProc_KillPerso=139 };
typedef struct {
    char level[16],event[16],destination[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to,group;
} OsoRule;
typedef struct { int lValue; } C_TypeOfArrayElement;
typedef struct { int eType; unsigned char ucMaxSize; C_TypeOfArrayElement d_ArrayElement[40]; } tdstArray;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; size_t ulSize; unsigned ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct {
    unsigned eType;
    union { int eCondId,eProcedureId; void *hInputAction; } uId;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stPrevComport,*p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints;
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
    union { tdstArray text; char bytes[4147]; } data;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return &so->st; }
static struct Actor world,inactive,a[50],*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&inactive;
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static int actions[23];
static struct { int *d_stEntryElementArray; unsigned ulNumberOfEntryElement; } IPT_g_hInputStructure={actions,23};
static AI_tdstNodeInterpret talk[53],goal[21];
static Rule pages[2]={{talk},{NULL}},trigger={goal};
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static unsigned long oso_cut,oso_cut_group,oso_outer,oso_entry_actor,oso_final_group,published,serial;
static int oso_visit_started=1,host=1,paused,reconnecting,wiped,ride,installed,denied;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,oso_stage;
static long oso_movie_actor;
static const char *oso_scene_destination;
static unsigned live,owner,lease,approvals,calls,starts,ends;
static int oso_director_map_equal(const char *x,const char *y) { return !strcmp(x,y); }
static int oso_director_host(void) { return host; }
static unsigned long oso_scene_id(void) { return published; }
static int oso_reflex(void *actor,unsigned n) { (void)actor; (void)n; return 0; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return live; }
static unsigned oso_active_roster(void) { return live; }
FILE *oso_open_driver_snapshot(void) { return NULL; }
static void *oso_player_actor(unsigned seat) { return seat==1 ? &a[1] : &a[2]; }
static unsigned oso_owner_id(unsigned i) { return i ? 2 : owner; }
static unsigned oso_actor_generation(unsigned seat) { return seat==1 ? lease : 8; }
int oso_mine_active(void) { return ride; }
void *oso_mine_vehicle(void) { return installed ? &a[19] : NULL; }
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0]);
    if (!strcmp(r->event,"SCENE")) {
        assert(!oso_cut && !published && oso_movie_actor==r->actor);
        if (denied) return;
        oso_cut=published=++serial;
        ++starts;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && oso_cut && published==oso_cut);
        oso_cut=published=0;
        ++ends;
    }
}
static int oso_campaign_page_vote(unsigned long token);
#include "oso_poloc_dialogue.h"
#include "oso_mine_movie.h"

static int oso_campaign_page_vote(unsigned long token)
{
    assert(token && token==published && token==oso_mine_movie_prompt());
    ++calls;
    return approvals==15 && owner==1;
}

static void actor(int id,int family,int model,unsigned count,unsigned char fields,unsigned size)
{
    struct Actor *x=&a[id];
    x->st=(Std){x,id-1,family,model,GAM_C_Active,60,0};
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
    x->mem=(AI_tdstDsgMem){&x->desc,x->data.bytes};
}

static void link(int id,int field,int target)
{
    struct Actor *p=&a[target];
    unsigned offset=field==44 ? 2344 : (id==38 || id==41 ? 92+(field-2)*(unsigned)sizeof p : 4*field);
    a[id].fields[field]=(AI_tdstDsgVarInfo){offset,eDsgVarType_Perso};
    memcpy(a[id].data.bytes+offset,&p,sizeof p);
}

static void controller(int id,int gate,int partner,int speaker,int key,char length)
{
    struct Actor *x=&a[id];
    actor(id,20,28,9,120,4147);
    actor(partner,21,29,2,15,57);
    actor(speaker,20,33,3,15,1026);
    link(id,2,gate); link(id,3,1); link(id,4,partner); link(id,5,speaker); link(id,44,19);
    link(partner,1,19);
    x->fields[12]=(AI_tdstDsgVarInfo){4143,eDsgVarType_Boolean};
    x->data.bytes[4143]=1;
    x->fields[14]=(AI_tdstDsgVarInfo){4141,eDsgVarType_0To255};
    x->data.bytes[4141]=length;
    x->fields[49]=(AI_tdstDsgVarInfo){2384,eDsgVarType_Integer};
    memcpy(x->data.bytes+2384,&key,sizeof key);
}

static void state(int id,unsigned from,unsigned to,unsigned rule)
{
    g_p_stIntelligence=&a[id].ai;
    g_p_stIntelligence->p_stPrevComport=a[id].c+from-1;
    g_p_stIntelligence->p_stCurrentComport=a[id].c+to-1;
    g_ucNRule=rule;
}

static void edge(int id,unsigned from,unsigned to)
{
    struct Actor *x=&a[id];
    OsoRule r={"Mine_10","","",id,x->st.otObjectFamilyType,x->st.otObjectModelType,0,from,to,0};
    state(id,from,to,(id==38 || id==41) && from==1 ? 4 : from==4 ? 3 : 1);
    assert(oso_mine_movie_edge(x,&r,x->script.ulNbComport));
}

static void setup(void)
{
    int i;
    oso_mine_movie_reset();
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    gp_stDynamicWorld=&world;
    g_stEngineStructure.szLevelName="Mine_10";
    g_stEngineStructure.g_hMainActor=&a[1];
    g_stEngineStructure.g_hNextMainActor=NULL;
    ride=installed=wiped=denied=0;
    starts=ends=calls=0;
    live=approvals=15;
    owner=lease=1;
    oso_entry_actor=oso_cut_group=oso_cut=published=0;
    oso_movie_actor=0;
    actor(1,0,0,46,115,523);
    actor(19,14,18,8,20,87);
    a[19].st.ulCustomBits=GAM_C_CustBitNoAI;
    a[19].fields[11]=(AI_tdstDsgVarInfo){85,eDsgVarType_0To255};
    actor(49,23,34,3,3,12);
    actor(42,23,31,2,4,13);
    link(42,0,19);
    controller(41,42,46,45,1117,19);
    controller(38,49,39,44,1116,7);
    a[44].fields[0]=(AI_tdstDsgVarInfo){0,eDsgVarType_TextArray};
    a[44].fields[8]=(AI_tdstDsgVarInfo){1025,eDsgVarType_0To255};
    a[44].fields[9]=(AI_tdstDsgVarInfo){1024,eDsgVarType_Boolean};
    a[44].data.text.eType=eDsgVarType_Text;
    a[44].data.text.ucMaxSize=40;
    for (i=0;i<9;++i) a[44].data.text.d_ArrayElement[i].lValue=149+i;
    a[44].c[2]=(AI_tdstComport){pages,2};
    talk[37].eType=E_ti_Condition;
    talk[37].uId.eCondId=eCond_PressedBut;
    talk[38].eType=E_ti_Button;
    talk[38].uId.hInputAction=actions+21;
    a[42].c[1]=(AI_tdstComport){&trigger,1};
    goal[15].eType=goal[18].eType=E_ti_Procedure;
    goal[15].uId.eProcedureId=eProc_ChangeOneCustomBit;
    goal[18].uId.eProcedureId=eProc_KillPerso;
    edge(41,1,6);
    edge(38,1,3);
    a[1].st.ulCustomBits=0x12000;
    assert(!starts && !oso_mine_movie_prompt());
}

static long poll(long native)
{
    return oso_mine_movie_button(&a[44],actions+21,talk+39,0,native);
}

static void enter(int index)
{
    a[44].data.bytes[1025]=(char)index;
    edge(44,2,3);
    a[44].data.bytes[1024]=1;
}

static void leave(void)
{
    a[44].data.bytes[1024]=0;
    edge(44,3,2);
}

static void install_ship(void)
{
    ride=installed=1;
    g_stEngineStructure.g_hMainActor=&a[19];
    g_stEngineStructure.g_hNextMainActor=NULL;
    a[19].st.ulCustomBits=0;
    state(19,1,2,2);
    oso_mine_movie_flush();
}

static void finish_trigger(int docks,int kill)
{
    state(42,1,2,1);
    a[19].data.bytes[85]=(char)docks;
    a[42].st.ulCustomBits=1ul<<27;
    oso_mine_movie_bit(&a[42],&a[42],goal+17,0,1ul<<27);
    assert(!oso_mine_movie.trigger);
    oso_mine_movie_bit(&a[42],&a[42],goal+18,0,1ul<<27);
    if (kill) {
        oso_mine_movie_killed(&a[42],goal+20,&a[42].obj);
        assert(!oso_mine_movie.killed); /* No native DesactivateAtAll yet. */
        a[42].st.ucMiscFlags=GAM_C_DesactivateAtAll;
        oso_mine_movie_killed(&a[42],goal+19,&a[42].obj);
        assert(!oso_mine_movie.killed);
        oso_mine_movie_killed(&a[42],goal+20,&a[42].obj);
    }
    assert(!oso_cut);
}

int main(void)
{
    unsigned long boarding;
    int i;
    OsoRule hero={"Mine_10","","",1,0,0,1,14,4,0};
    oso_poloc_edge(&a[1],&hero,16); /* Shared header, unrelated scene. */
    setup(); assert(!oso_mine_movie_edge(&a[1],&hero,16));
    edge(38,5,4); assert(!starts);
    setup(); a[1].st.ulCustomBits=0x10000; edge(38,3,4); assert(!starts);
    setup(); a[38].data.bytes[4143]=0; edge(38,3,4); assert(!starts);
    setup(); a[38].data.bytes[2384]++; edge(38,3,4); assert(!starts);
    setup(); link(38,4,46); edge(38,3,4); assert(!starts);
    setup(); link(38,5,45); edge(38,3,4); assert(!starts);
    setup(); link(38,3,2); edge(38,3,4); assert(!starts);
    setup(); oso_entry_actor=35; edge(38,3,4); assert(!starts);
    setup(); live=14; edge(38,3,4); assert(!starts);
    setup(); lease=0; edge(38,3,4); assert(!starts);
    setup(); owner=0; edge(38,3,4); assert(!starts);
    setup(); denied=1; edge(38,3,4); assert(!starts && !oso_movie_actor && poll(1));
    setup(); edge(38,3,4); edge(44,1,2); enter(1);
    assert(oso_mine_movie_prompt() && poll(0));
    edge(44,3,1); assert(!poll(1));
    gp_stDynamicWorld=&inactive;
    oso_mine_movie_flush();
    assert(!oso_cut && !oso_mine_movie_prompt());

    setup(); edge(44,1,2); edge(38,3,4);
    boarding=oso_mine_movie_prompt();
    assert(boarding && starts==1 && oso_movie_actor==38);
    assert(oso_mine_movie_edge(&a[1],&hero,16) && oso_cut==boarding && !ends);
    assert(!oso_mine_movie_button(&a[38],actions+20,NULL,1,1));
    assert(oso_mine_movie_button(&a[41],actions+20,NULL,1,1));
    assert(oso_mine_movie_button(&a[19],actions+11,NULL,0,1));
    assert(oso_mine_movie_button(&a[45],actions+21,talk+39,0,1));
    enter(0); assert(!poll(0)); leave();
    enter(1);
    assert(oso_mine_movie_button(&a[44],actions+20,talk+39,0,1));
    assert(!oso_mine_movie_button(&a[44],actions+21,talk+40,0,1));
    a[44].data.bytes[1024]=0; assert(!poll(1)); a[44].data.bytes[1024]=1;
    a[44].data.bytes[1025]=2; assert(!poll(1)); a[44].data.bytes[1025]=1;
    a[44].data.text.d_ArrayElement[1].lValue=151; assert(!poll(1));
    a[44].data.text.d_ArrayElement[1].lValue=150;
    a[44].fields[9].ulOffsetInDsgMem=1026; assert(!poll(1)); a[44].fields[9].ulOffsetInDsgMem=1024;
    a[44].st.ucMiscFlags=0; assert(!poll(1)); a[44].st.ucMiscFlags=GAM_C_Active;
    link(38,5,45); assert(!poll(1)); link(38,5,44);
    g_ucNRule=2; assert(!poll(1)); g_ucNRule=1;
    g_ucIsInMacro=1; assert(!poll(1)); g_ucIsInMacro=0;
    ucIsInSchedule=1; assert(!poll(1)); ucIsInSchedule=0;
    talk[38].uId.hInputAction=actions+11; assert(!poll(1)); talk[38].uId.hInputAction=actions+21;
    paused=1; assert(oso_mine_movie_prompt() && !poll(1)); paused=0;
    reconnecting=1; assert(!poll(1)); reconnecting=0;
    wiped=1; assert(!poll(1)); wiped=0;
    live=0; assert(!poll(1)); live=15;
    published++; assert(!poll(1) && !oso_mine_movie_prompt()); published--;
    assert(!calls);
    approvals=7; assert(!poll(1)); approvals=15;
    for (i=1;i<=4;++i) {
        if (i>1) enter(i);
        if (i==2) {
            owner=3; assert(!poll(1)); owner=1;
            approvals=0; assert(!poll(0)); approvals=15;
        }
        assert(poll(0)==1 && !poll(1) && a[44].data.bytes[1024]==1);
        leave();
        assert(oso_mine_movie_prompt()==boarding);
    }
    enter(4); assert(!poll(1)); leave();
    for (i=5;i<=8;++i) { enter(i); assert(!poll(0)); leave(); }
    assert(calls==7);
    edge(38,4,2);
    ride=1;
    g_stEngineStructure.g_hNextMainActor=&a[19];
    oso_mine_movie_flush();
    assert(!ends && oso_mine_movie_prompt()==boarding);
    install_ship();
    assert(ends==1 && !published && !oso_cut && !oso_movie_actor && !oso_mine_movie_prompt());
    finish_trigger(4,1);
    edge(41,6,4);
    assert(starts==2 && published && published!=boarding && !oso_mine_movie_prompt());
    assert(oso_mine_movie_button(&a[41],actions+20,NULL,1,1));
    edge(41,4,8); /* Native skip: keep held through /e10: and map departure. */
    installed=0;
    a[19].st.ucMiscFlags=0;
    oso_mine_movie_flush();
    assert(ends==1 && oso_movie_actor==41 && oso_cut==published);
    setup(); edge(38,3,4); a[38].st.ucMiscFlags=GAM_C_DesactivateAtAll;
    install_ship(); assert(ends==1 && !oso_cut);
    setup(); install_ship(); finish_trigger(3,1); edge(41,6,4); assert(!starts);
    setup(); install_ship(); finish_trigger(4,0); edge(41,6,4); assert(!starts);
    setup(); install_ship(); finish_trigger(4,1); a[42].st.ulCustomBits=0; edge(41,6,4); assert(!starts);
    setup(); install_ship(); finish_trigger(4,1); link(41,4,39); edge(41,6,4); assert(!starts);
    setup(); install_ship(); finish_trigger(4,1); installed=0; edge(41,6,4); assert(!starts);
    setup(); install_ship(); finish_trigger(4,1); live=0; edge(41,6,4); assert(!starts);
    /* A guest survives through the dialogue, installed ship and finish.
     * The real vote marker is outside this isolated movie fixture. */
    setup(); edge(38,3,4); live=4;
    edge(44,1,2);
    for (i=1;i<=4;i++) { enter(i); assert(poll(0)==1 && !poll(1)); leave(); }
    edge(38,4,2);
    install_ship(); assert(ends==1 && !published);
    finish_trigger(4,1);
    live=8;
    edge(41,6,4);
    assert(starts==2 && published && oso_movie_actor==41);
    installed=0; a[19].st.ucMiscFlags=0;
    oso_mine_movie_flush();
    assert(ends==1 && published==oso_cut && oso_movie_actor==41);
    setup(); install_ship(); edge(41,6,4); assert(!starts);
    setup(); edge(38,3,4); oso_cut_group=8; oso_mine_movie_flush();
    assert(!oso_mine_movie.token && !ends && published==oso_cut);
    return 0;
}
