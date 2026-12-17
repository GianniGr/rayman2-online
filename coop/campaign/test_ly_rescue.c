/* Isolated PC x86 C11 fixture. Real interaction policy, progress observer
 * and typed Poloc reader. Synthetic AI edges, WORLD decode and relay seam. */
#include <assert.h>
#include <stddef.h>
#include <string.h>
#include "../world/oso_interaction_policy.h"
#ifndef _WIN32
#define _stricmp strcmp
#endif
#include "../abilities/oso_grapple_progress.h"

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_AlwaysActive=64, GAM_C_TooFar=128,
       GAM_C_DesactivateAtAll=1, GAM_C_CustBitNoAI=65536, GAM_C_CustBitAIUser1=1<<27,
       GAM_C_CustBitUsesTransparencyZone=0x200000, GAM_C_CustBitUnseenFrozen=4096,
       GAM_C_CustBitOutOfVisibility=2048, OI_WhenPlayerGoOutOfActionZone=0,
       OI_NeverBackWhenTaken=5, OI_WhenMapJustLoaded=3, OSO_ENCOUNTER_IDLE=0,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2, eDsgVarType_Integer=5,
       eDsgVarType_Perso=9, eDsgVarType_Text=14, eDsgVarType_TextArray=23,
       E_ti_Condition=1, E_ti_Button=14, E_ti_PersoRef=23, eCond_PressedBut=44,
       eCond_IsValidObject=49, eProc_ChangeOneCustomBit=174, OSO_ENTITY_CAP=8 };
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
    unsigned eType,ucDepth;
    union {
        union { int lValue; void *p_stEngObjValue,*pComport; } uParam;
        union { int eCondId,eProcedureId; void *hInputAction; } uId;
    };
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    void *p_stPrevComport,*p_stCurrentComport,*p_stCurrentSchedule;
} AI_tdstIntelligence;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags;
    unsigned long ulCustomBits;
    int eInitFlagWhenOutOfZone,eInitFlagWhenDeadOrTaken;
    unsigned ucHitPoints,ucHitPointsMax,ucHitPointsMaxMax,ucTransparencyZoneMin,ucTransparencyZoneMax;
} Std,*MS_tdxHandleToStandardGame;
struct Actor {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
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
    const char *name;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static struct Actor world,inactive,a[51],*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&inactive;
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure={"Bast_22",a+1,NULL,{555}};
static int actions[23];
static struct { int *d_stEntryElementArray; unsigned ulNumberOfEntryElement; } IPT_g_hInputStructure={actions,23};
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static unsigned long oso_cut,oso_cut_group,oso_outer,oso_entry_actor,oso_final_group,published;
static int oso_visit_started=1,guest,paused,reconnecting,wiped,denied;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,oso_stage;
static long oso_movie_actor;
static const char *oso_scene_destination;
static unsigned live=13,owner=4,approvals,calls,cell;
static int oso_director_map_equal(const char *x,const char *y) { return !strcmp(x,y); }
static int oso_director_host(void) { return !guest; }
static unsigned long oso_scene_id(void) { return published; }
static int oso_reflex(void *actor,unsigned n) { (void)actor; (void)n; return 0; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }
static unsigned oso_campaign_survivors(void) { return live; }
int oso_world_cell_value(unsigned index,unsigned *v) { assert(index==34); *v=cell; return !guest; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id) { return a[id+1].name; }
static int oso_seat(void) { return guest; }
static const char *level="Bast_22";
static const char *oso_level(void) { return level; }
static int oso_view_slot=3;
static void *oso_view_actors[4]={NULL,NULL,a+1,NULL};
static void *oso_player_actor(int seat) { return seat==3 ? a+1 : NULL; }
static OsoGuestSwitch oso_ly_applied;
static unsigned long snapshot=102,epoch=5,wire_tick=102;
static unsigned long oso_snapshot_tick(void) { return snapshot; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
static int malformed;
static long truncated,rows=4;
typedef struct { long id; const char *family,*model; int flags,hp,maximum,interaction; } OsoEntity;
static OsoEntity wire[OSO_ENTITY_CAP]={
    {48,"Gen_SDZ","SDZ_FX_Bast20",78}, {19,"sparadrap_metal","STN_sparadrap_m",14},
    {22,"sparadrap_metal","STN_sparadrap_m",14}, {23,"sparadrap_metal","STN_sparadrap_m",14}};
static const char *oso_world_line(void) { return malformed ? NULL : "paired"; }
static int oso_decode_world(const char *line,OsoEntity *out,long *hp,unsigned long *stamp,long *n,long *p)
{
    (void)hp;
    if (!line) return 0;
    memcpy(out,wire,sizeof wire);
    *stamp=wire_tick; *p=truncated; *n=rows;
    return 1;
}
static int oso_local_puzzle(struct Actor *x) { return x->st.otObjectModelType==18 ? OSO_PUZZLE_PANEL : 0; }
static int oso_interaction_record(void *x,char *record)
{
    strcpy(record,"Bast_22:48:Gen_SDZ:SDZ_FX_Bast20");
    return x==a+48;
}
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && r->actor==45 && !r->destination[0] && oso_movie_actor==45);
    if (!strcmp(r->event,"SCENE")) {
        assert(!oso_cut && !published && r->from==6 && r->to==4);
        if (!denied) oso_cut=published=97;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && oso_cut==97 && published==97 && r->to==2);
        oso_cut=published=0;
    }
}
static int oso_campaign_page_vote(unsigned long token);
#define OSO_POLOC_FIXTURE
#include "oso_poloc_dialogue.h"
#include "oso_ly_rescue.h"

static int oso_campaign_page_vote(unsigned long token)
{
    assert(token && token==published && token==oso_ly_prompt());
    ++calls;
    return approvals==live && owner==4;
}

static AI_tdstNodeInterpret init[3],valid[3][10],threshold[37],dialogue[53];
static Rule first={init},polls[5]={{valid[0]},{valid[1]},{valid[2]},{threshold},{NULL}};
static Rule talk[2]={{dialogue},{NULL}};
static const int ids[]={19,22,23};
static const char *const names[]={"OLP_Sparadrap_Machine_1","OLP_Sparadrap_machine_2","OLP_Sparadrap_Machine_3"};

static void actor(int id,int family,int model,const char *name,unsigned count,unsigned fields,unsigned bytes)
{
    struct Actor *x=a+id;
    x->name=name;
    x->st=(Std){x,id-1,family,model,14,0,5,3};
    x->hFatherDyn=&world;
    x->hNextBrotherDyn=world.hFirstElementDyn;
    world.hFirstElementDyn=x;
    x->obj.h_Brain=&x->brain;
    x->brain.p_stMind=&x->mind;
    x->mind=(AI_tdstMind){&x->ai,NULL,&x->mem};
    x->script=(AI_tdstScriptAI){x->c,count};
    x->table=&x->script;
    x->ai=(AI_tdstIntelligence){&x->table,x->c,x->c,NULL};
    x->vars=(AI_tdstDsgVar){x->fields,bytes,fields};
    x->desc=&x->vars;
    x->mem=(AI_tdstDsgMem){&x->desc,x->data.bytes};
}

static void state(int id,unsigned from,unsigned to,unsigned rule)
{
    g_p_stIntelligence=&a[id].ai;
    g_p_stIntelligence->p_stPrevComport=a[id].c+from-1;
    g_p_stIntelligence->p_stCurrentComport=a[id].c+to-1;
    g_ucNRule=rule;
}

static void edge(int id,unsigned from,unsigned to,unsigned rule)
{
    struct Actor *x=a+id;
    OsoRule r={"Bast_22","","",id,x->st.otObjectFamilyType,x->st.otObjectModelType,0,from,to,0};
    state(id,from,to,rule);
    oso_grapple_progress_edge(r.level,id,r.family,r.model,0,from,to);
    oso_ly_edge(x,&r,x->script.ulNbComport);
}

static void link(int id,int field,int offset,int target)
{
    struct Actor *p=a+target;
    if (id==45) offset+=(field-2)*((int)sizeof p-4);
    a[id].fields[field]=(AI_tdstDsgVarInfo){offset,9};
    memcpy(a[id].data.bytes+offset,&p,sizeof p);
}

static void node(AI_tdstNodeInterpret *n,unsigned type,int value)
{
    n->eType=type;
    n->uParam.lValue=value;
}

static void setup(void)
{
    int i,key=1095;
    enum { timeline=120+4*(sizeof(void *)-4) };
    tdstArray *movie;
    oso_ly_reset();
    oso_grapple_progress_reset();
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    guest=denied=0;
    oso_cut=published=cell=calls=approvals=0;
    oso_movie_actor=0;
    actor(1,0,0,"Rayman",0,0,0);
    actor(46,30,36,"SDZ_SUN_RayDum_Ly2",3,14,56);
    actor(45,29,35,"SDZ_OLD_THX_Ly2",9,120,4147);
    actor(49,29,39,"SDZ_Ly2_BlaBla",3,15,1026);
    actor(48,32,38,"SDZ_FX_Bast20",4,19,64);
    a[48].st.ucMiscFlags=78;
    a[48].st.ulCustomBits=0x201801;
    a[48].st.eInitFlagWhenOutOfZone=a[48].st.eInitFlagWhenDeadOrTaken=0;
    a[48].st.ucTransparencyZoneMin=20; a[48].st.ucTransparencyZoneMax=30;
    a[48].c[0]=(AI_tdstComport){&first,1};
    a[48].c[1]=(AI_tdstComport){polls,5};
    a[48].c[2].ucNbRules=4;
    a[48].c[3].ucNbRules=2;
    a[48].fields[0]=(AI_tdstDsgVarInfo){0,5};
    node(init,4,69); init[1].eType=28; init[1].uParam.pComport=a[48].c+1;
    node(valid[0],2,11); node(valid[0]+1,11,0); node(valid[0]+2,12,0);
    for (i=0;i<3;++i) {
        AI_tdstNodeInterpret *n=valid[i]+(i ? 0 : 3);
        actor(ids[i],14,18,names[i],3,2,5);
        state(ids[i],1,2,1);
        node(n,0,1); node(n+1,1,49); n[2].eType=23; n[2].uParam.p_stEngObjValue=&a[ids[i]].obj;
        node(n+3,0,8); node(n+4,2,9); node(n+5,11,0);
    }
    node(threshold+1,1,4); node(threshold+2,11,0); node(threshold+3,12,3);
    node(threshold+31,4,174); node(threshold+32,12,28); node(threshold+33,12,1);
    node(threshold+34,4,69); threshold[35].eType=28; threshold[35].uParam.pComport=a[48].c+2;
    link(48,12,32,45); link(45,2,92,48); link(45,3,96,1); link(45,4,100,46); link(45,5,104,49);
    a[45].fields[49]=(AI_tdstDsgVarInfo){2384,5};
    memcpy(a[45].data.bytes+2384,&key,sizeof key);
    a[45].fields[14]=(AI_tdstDsgVarInfo){4141,2};
    a[45].data.bytes[4141]=12;
    a[45].fields[15]=(AI_tdstDsgVarInfo){timeline,23};
    movie=(tdstArray *)(a[45].data.bytes+timeline);
    movie->eType=14; movie->ucMaxSize=40;
    for (i=0;i<12;++i) movie->d_ArrayElement[i].lValue=20268+i;
    a[49].fields[0]=(AI_tdstDsgVarInfo){0,23};
    a[49].fields[8]=(AI_tdstDsgVarInfo){1025,2};
    a[49].fields[9]=(AI_tdstDsgVarInfo){1024,0};
    a[49].data.text.eType=14; a[49].data.text.ucMaxSize=40;
    for (i=0;i<24;++i) a[49].data.text.d_ArrayElement[i].lValue=180+i+(i>=21);
    a[49].c[2]=(AI_tdstComport){talk,2};
    node(dialogue+37,1,44);
    dialogue[38].eType=14; dialogue[38].uId.hInputAction=actions+21;
}

static void guest_test(void)
{
    struct Actor *x=a+48;
    int i;
    setup();
    guest=3;
    assert(!oso_ly_guest_due(x));
    oso_ly_applied=(OsoGuestSwitch){101,5,3};
    assert(oso_ly_guest_due(x) && !oso_ly_guest_due(a+45));
    state(48,1,2,1);
    assert(oso_ly_guest_due(x));
    ++epoch; assert(!oso_ly_guest_due(x)); --epoch;
    ++snapshot; assert(!oso_ly_guest_due(x)); --snapshot;
    oso_ly_applied.tick=103; assert(!oso_ly_guest_due(x)); oso_ly_applied.tick=102;
    level="Bast_20"; assert(!oso_ly_guest_due(x)); level="Bast_22";
    oso_view_slot=2; assert(!oso_ly_guest_due(x)); oso_view_slot=3;
    malformed=1; assert(!oso_ly_guest_due(x)); malformed=0;
    truncated=1; assert(!oso_ly_guest_due(x)); truncated=0;
    rows=3; assert(!oso_ly_guest_due(x)); rows=4;
    wire[4]=wire[2]; rows=5; assert(!oso_ly_guest_due(x)); rows=4;
    wire[1].interaction=3; assert(!oso_ly_guest_due(x)); wire[1].interaction=0;
    wire[2].model="other"; assert(!oso_ly_guest_due(x)); wire[2].model="STN_sparadrap_m";
    x->st.ucMiscFlags|=128; assert(!oso_ly_guest_due(x)); x->st.ucMiscFlags=78;
    x->st.ulCustomBits=0x201001; assert(!oso_ly_guest_due(x)); x->st.ulCustomBits=0x201801;
    x->st.ulCustomBits|=GAM_C_CustBitNoAI; assert(!oso_ly_guest_due(x)); x->st.ulCustomBits=0x201801;
    state(48,2,3,1); assert(!oso_ly_guest_due(x)); state(48,1,2,1);
    threshold[3].uParam.lValue=2; assert(!oso_ly_guest_due(x)); threshold[3].uParam.lValue=3;
    valid[1][2].uParam.p_stEngObjValue=&a[23].obj;
    assert(!oso_ly_guest_due(x)); valid[1][2].uParam.p_stEngObjValue=&a[22].obj;
    a[50].st=a[19].st; a[50].hFatherDyn=&inactive; inactive.hFirstElementDyn=a+50;
    assert(!oso_ly_guest_due(x)); inactive.hFirstElementDyn=NULL;
    state(22,1,1,1); assert(!oso_ly_guest_due(x)); state(22,2,3,1);
    assert(oso_ly_guest_due(x));
    for (i=0;i<3;++i) {
        struct Actor *p=a+ids[i];
        p->st.ucMiscFlags=10; assert(!oso_ly_guest_due(x)); /* culled */
        p->st.ucMiscFlags=11; assert(!oso_ly_guest_due(x)); /* ahead of host */
        wire[i+1].flags=11;
        assert(oso_ly_guest_due(x));
    }
    /* A positively retired object still counts on the inactive root. */
    assert(world.hFirstElementDyn==a+23);
    world.hFirstElementDyn=a[23].hNextBrotherDyn;
    a[23].hNextBrotherDyn=NULL; a[23].hFatherDyn=&inactive; inactive.hFirstElementDyn=a+23;
    assert(oso_ly_guest_due(x));
    inactive.hFirstElementDyn=NULL; assert(!oso_ly_guest_due(x));
    assert(!cell && !oso_cut && x->st.ulCustomBits==0x201801 && x->ai.p_stCurrentComport==x->c+1);
}

static void prepare(void)
{
    int i;
    setup();
    edge(45,1,6,4); edge(49,1,2,1); edge(48,1,2,1);
    for (i=2;i>=0;--i) {
        edge(ids[i],2,3,1);
        a[ids[i]].st.ucMiscFlags=11;
    }
    state(48,1,2,4);
    a[48].data.bytes[0]=3;
    a[48].st.ulCustomBits|=GAM_C_CustBitAIUser1;
    a[1].st.ulCustomBits=0x12000;
}

static void rise(void)
{
    oso_ly_bit(a+48,a+48,threshold+34,0x201801,a[48].st.ulCustomBits);
}

static void complete(void)
{
    prepare(); rise(); edge(48,2,3,4);
    assert(oso_ly.complete && !oso_ly_prompt());
}

static long poll(long native)
{
    return oso_ly_button(a+49,actions+21,dialogue+39,0,native);
}

static void movie_test(void)
{
    int i;
    OsoRule reflex={"Bast_22","","",1,0,0,1,14,4,0};
    prepare();
    oso_ly_bit(a+48,a+48,threshold+35,0x201801,a[48].st.ulCustomBits);
    g_ucNRule=5; rise(); g_ucNRule=4;
    cell=64; rise(); cell=0;
    a[48].data.bytes[0]=2; rise(); a[48].data.bytes[0]=3;
    a[22].st.ucMiscFlags=10; rise(); a[22].st.ucMiscFlags=11;
    assert(!oso_ly.machine);
    edge(48,2,4,5); state(48,2,4,1); rise(); edge(48,4,3,1);
    edge(45,6,4,1); assert(!oso_cut && !oso_ly.machine && poll(1));
    prepare(); rise(); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    edge(48,2,3,4); edge(45,6,4,1); assert(!oso_cut);
    complete(); a[1].st.ulCustomBits=0; edge(45,6,4,1); assert(!oso_cut);
    complete(); a[46].st.ucMiscFlags=11; edge(45,6,4,1); assert(!oso_cut);
    complete(); link(45,5,104,46); edge(45,6,4,1); assert(!oso_cut);
    complete(); denied=1; edge(45,6,4,1); assert(!oso_cut && !oso_movie_actor);
    complete(); edge(45,6,4,1); assert(oso_ly_prompt()==97);
    assert(oso_ly_edge(a+1,&reflex,14) && oso_ly_prompt()==97);
    assert(!oso_ly_button(a+45,actions+20,NULL,1,1));
    assert(oso_ly_button(a+46,actions+20,NULL,1,1));
    assert(oso_ly_button(a+49,actions+20,NULL,0,1));
    for (i=0;i<24;++i) {
        unsigned before=calls;
        edge(49,2,3,1);
        assert(!poll(1) && calls==before);
        a[49].data.bytes[1024]=1;
        if (!i) {
            assert(!oso_ly_button(a+49,actions+21,dialogue+38,0,1));
            paused=1; assert(!poll(1)); paused=0;
            reconnecting=1; assert(!poll(1)); reconnecting=0;
            wiped=1; assert(!poll(1)); wiped=0;
            GAM_g_bEngineFrozen=1; assert(!poll(1)); GAM_g_bEngineFrozen=0;
            g_ucIsInMacro=1; assert(!poll(1)); g_ucIsInMacro=0;
            published=98; assert(!poll(1)); published=97;
            oso_cut_group=1; assert(!poll(1)); oso_cut_group=0;
            cell=64; assert(!poll(1)); cell=0;
            link(45,2,92,46); assert(!poll(1)); link(45,2,92,48);
            a[49].data.text.d_ArrayElement[0].lValue=181; assert(!poll(1));
            a[49].data.text.d_ArrayElement[0].lValue=180;
            assert(!calls && !poll(1)); approvals=13;
        }
        if (i==1) {
            owner=5; assert(!poll(1)); owner=4;
            approvals=9; assert(!poll(1)); approvals=13;
        }
        if (i==10 || i==21 || i==22) assert(!poll(1) && calls==before);
        else assert(poll(0)==1 && !poll(1) && a[49].data.bytes[1024]==1);
        /* Simulate the script's clear and /E1:; no adapter write. */
        a[49].data.bytes[1024]=0; ++a[49].data.bytes[1025]; edge(49,3,2,2);
        assert(oso_ly_prompt()==97 && !cell && !poll(1));
    }
    assert(calls==24 && !oso_grapple_checkpoint_due()); /* 21 accepted + 3 denied */
    edge(45,4,2,3);
    assert(!oso_ly_prompt() && !oso_cut && !oso_movie_actor && !cell && !oso_grapple_checkpoint_due());
    assert(poll(1) && !poll(0));
    complete(); edge(45,6,4,1);
    a[49].data.bytes[1025]=2; edge(49,2,3,1); a[49].data.bytes[1024]=1;
    approvals=13; assert(!poll(1) && !calls); /* no out-of-order credit */
    oso_ly_reset(); assert(!oso_ly_prompt() && !poll(0) && !cell);
}

int main(void)
{
    guest_test();
    movie_test();
    return 0;
}
