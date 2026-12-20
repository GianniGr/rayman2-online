/* Isolated C11 fixture. Real Poloc/Ly/Mine readers; synthetic interpreter,
 * Morb eligible-body set, World cells, dispatch and relay approval. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#define MTH_fn_fSquareRootOpt sqrtf
#include "../world/oso_interaction_policy.h"
#include "../actors/oso_driver_binding.h"
#ifndef _WIN32
#define _stricmp strcmp
#endif
#include "../abilities/oso_grapple_progress.h"

enum { GAM_C_Activable=2, GAM_C_Active=4, GAM_C_Always=16, GAM_C_AlwaysActive=64, GAM_C_TooFar=128,
       GAM_C_CustBitUnseenFrozenAnimPlayer=1, GAM_C_CustBitNoAnimPlayer=8192,
       GAM_C_DesactivateAtAll=1, GAM_C_CustBitNoAI=65536, GAM_C_CustBitAIUser1=1<<27,
       GAM_C_CustBitUsesTransparencyZone=0x200000, GAM_C_CustBitUnseenFrozen=4096,
       GAM_C_CustBitOutOfVisibility=2048, OI_WhenPlayerGoOutOfActionZone=0,
       OI_NeverBackWhenTaken=5, OI_WhenMapJustLoaded=3, OSO_ENCOUNTER_IDLE=0,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2, eDsgVarType_Integer=5,
       eDsgVarType_Float=7, eDsgVarType_WayPoint=8, eDsgVarType_Perso=9,
       eDsgVarType_Text=14, eDsgVarType_PersoArray=18, eDsgVarType_TextArray=23,
       E_ti_Condition=1, E_ti_Procedure=4, E_ti_Button=14, E_ti_PersoRef=23,
       eCond_PressedBut=44, eCond_JustPressedBut=45, eCond_IsValidObject=49, eProc_ChangeOneCustomBit=174,
       eProc_KillPerso=139, OSO_ENTITY_CAP=8 };
#define MTH_C_InfinitPlus 3.402822e38f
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
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer,*p_cDsgMemBufferInit; } AI_tdstDsgMem;
typedef struct {
    unsigned eType,ucDepth;
    union {
        union { int lValue; void *p_stEngObjValue,*pComport; } uParam;
        union { int eCondId,eProcedureId; void *hInputAction; } uId;
    };
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stComport; unsigned ulNbComport; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
    void *p_stCurrentSchedule;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence,*p_stReflex; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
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
    struct Actor *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    Std st;
    tdstEngineObject obj;
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstComport c[46];
    AI_tdstScriptAI script,*table;
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*desc;
    AI_tdstDsgVarInfo fields[120];
    union { tdstArray text; char bytes[4147]; } data;
    const char *name;
    float x,*hGlobalMatrix;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static struct Actor world,inactive,a[120],*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&inactive;
static FILE *oso_trace;
static struct Actor *oso_credit_world(void) { return &world; }
static AI_tdstMind *oso_temple_mind(struct Actor *x) { return &x->mind; }
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static int actions[23];
static struct { int *d_stEntryElementArray; unsigned ulNumberOfEntryElement; } IPT_g_hInputStructure={actions,23};
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule;
static unsigned long oso_cut,oso_cut_group,oso_outer,oso_entry_actor,oso_final_group,published,serial;
static int oso_visit_started=1,guest,paused,reconnecting,wiped,denied;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,oso_stage;
static long oso_movie_actor;
static const char *oso_scene_destination;
static unsigned live,fresh,approvals,owner,calls,cells[45],starts,ends;
static int oso_director_map_equal(const char *x,const char *y) { return !strcmp(x,y); }
static int oso_director_host(void) { return !guest; }
static unsigned long oso_scene_id(void) { return published; }
static unsigned long GAM_g_ulAccumulatedTime;
static unsigned reflex,lease_delta,socket_delta,missing_driver;
static int oso_reflex(void *actor,unsigned n) { return actor==a+1 && n==reflex; }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_life_wiped(void) { return wiped; }
static unsigned oso_campaign_survivors(void) { return live; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return live; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned mine_ground;
int oso_g20_supported(void *so)
{
    for (unsigned i=1;i<=4;i++) if (so==a+i) return !!(mine_ground&(1u<<(i-1)));
    assert(0);
    return 0;
}
static void *oso_player_actor(unsigned seat) { return a+seat; }
static unsigned oso_owner_id(unsigned i) { return owner+i; }
static unsigned oso_actor_generation(unsigned seat) { return seat+lease_delta; }
static unsigned oso_active_roster(void) { return live; }
FILE *oso_open_driver_snapshot(void)
{
    FILE *f;
    if (missing_driver) return NULL;
    f=tmpfile();
    assert(f && fprintf(f,"%u %u %u %u %u",live,owner,owner+1,owner+2,owner+3)>0);
    for (unsigned i=0;i<4;i++)
        assert(fprintf(f," %u",live&(1u<<i) ? owner+i+10+(i==1 ? socket_delta : 0) : 0)>0);
    rewind(f);
    return f;
}
static struct Actor *oso_morb_hero(unsigned seat,unsigned mask)
{
    return owner && (mask&(1u<<(seat-1))) ? a+seat : NULL;
}
static float oso_morb_square(struct Actor *x,struct Actor *y) { return (x->x-y->x)*(x->x-y->x); }
float fn_xDistanceBetweenPersoAndWP(struct Actor *x,void *wp)
{
    float d;
    memcpy(&d,wp,sizeof d);
    d=x->x-d;
    return d<0 ? -d : d;
}
static int oso_comport_id(AI_tdstScriptAI *table,void *value,unsigned long *id)
{
    *id=(unsigned long)((AI_tdstComport *)value-table->p_stComport+1);
    return *id<=table->ulNbComport;
}
int oso_world_cell_value(unsigned index,unsigned *v) { assert(index<45); *v=cells[index]; return !guest; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id) { return a[id+1].name; }

/* Unrelated Ly guest and Mine vehicle subsystems are dormant. */
static int oso_seat(void) { return guest; }
static const char *oso_level(void) { return g_stEngineStructure.szLevelName; }
static int oso_view_slot;
static void *oso_view_actors[4];
static OsoGuestSwitch oso_ly_applied;
static unsigned long tick,epoch;
static unsigned long oso_snapshot_tick(void) { return tick; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
typedef struct { long id; const char *family,*model; int flags,hp,maximum,interaction; } OsoEntity;
static const char *oso_world_line(void) { return NULL; }
static int oso_decode_world(const char *line,OsoEntity *out,long *hp,unsigned long *stamp,long *n,long *p)
{
    (void)line; (void)out; (void)hp; (void)stamp; (void)n; (void)p;
    return 0;
}
static int oso_local_puzzle(struct Actor *x) { (void)x; return 0; }
static int oso_interaction_record(void *x,char *record) { (void)x; (void)record; return 0; }
int oso_mine_active(void) { return 0; }
void *oso_mine_vehicle(void) { return NULL; }
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0] && (oso_movie_actor==r->actor ||
           (oso_movie_actor==68 && r->actor==1 && r->reflex && r->from==14)));
    if (!strcmp(r->event,"SCENE")) {
        assert(!oso_cut && !published && r->to==4);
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
#define OSO_POLOC_FIXTURE
#include "oso_poloc_dialogue.h"
#include "oso_ly_rescue.h"
#include "oso_mine_movie.h"
#include "oso_clark_movie.h"

static int oso_campaign_page_vote(unsigned long token)
{
    assert(token && token==published && token==oso_clark_movie_prompt());
    ++calls;
    return approvals==live && owner==4;
}

int oso_campaign_bound_vote(unsigned long token,int (*binding)(unsigned long *))
{
    unsigned long voters[4];
    return binding(voters) && voters[1]==15 && oso_campaign_page_vote(token);
}

static AI_tdstNodeInterpret talk[53],gate[56],approach[290],escort[145];
static Rule pages[2]={{talk},{NULL}},check={gate},nearby={approach},walk={escort};
static struct Actor *movie,*reader;
static float waypoint;
static uint32_t point[]={0x42cf24ec,0x4323d72e,0x414e24c4,0x41200000};
static char initial[25];
static AI_tdstNodeInterpret skip_nodes[266];
static Rule skip_rules[6]={{NULL},{skip_nodes}};
static unsigned start;

static struct Actor *actor(OsoClarkActor id,unsigned count,unsigned fields,unsigned bytes)
{
    struct Actor *x=a+id.id;
    x->name=id.name;
    x->st=(Std){x,id.id-1,id.family,id.model,14,0,5,3};
    x->hFatherDyn=&world;
    x->hNextBrotherDyn=world.hFirstElementDyn;
    world.hFirstElementDyn=x;
    x->hGlobalMatrix=&x->x;
    x->obj.h_Brain=&x->brain;
    x->brain.p_stMind=&x->mind;
    x->mind=(AI_tdstMind){&x->ai,NULL,&x->mem};
    x->script=(AI_tdstScriptAI){x->c,count};
    x->table=&x->script;
    x->ai=(AI_tdstIntelligence){&x->table,x->c,x->c,NULL};
    x->vars=(AI_tdstDsgVar){x->fields,bytes,fields};
    x->desc=&x->vars;
    x->mem=(AI_tdstDsgMem){&x->desc,x->data.bytes};
    return x;
}

static void state(struct Actor *x,unsigned from,unsigned to,unsigned rule)
{
    g_p_stIntelligence=&x->ai;
    x->ai.p_stPrevComport=x->c+from-1;
    x->ai.p_stCurrentComport=x->c+to-1;
    g_ucNRule=rule;
}

static void edge(struct Actor *x,unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={0};
    strcpy(r.level,oso_level());
    r.actor=x->st.otObjectPersonalType+1;
    r.family=x->st.otObjectFamilyType;
    r.model=x->st.otObjectModelType;
    r.from=from; r.to=to;
    state(x,from,to,rule);
    assert(oso_clark_movie_edge(x,&r,x->script.ulNbComport));
}

static void bit(unsigned key) { cells[(key-1)/32]^=1u<<((key-1)%32); }
static void pointer(struct Actor *x,unsigned i,unsigned offset,unsigned kind,void *v)
{
    x->fields[i]=(AI_tdstDsgVarInfo){offset,kind};
    memcpy(x->data.bytes+offset,&v,sizeof v);
}
static void text(struct Actor *x,unsigned i,unsigned off,int first,int count)
{
    tdstArray *t=(tdstArray *)(x->data.bytes+off);
    int j;
    x->fields[i]=(AI_tdstDsgVarInfo){off,eDsgVarType_TextArray};
    t->eType=eDsgVarType_Text;
    t->ucMaxSize=40;
    for (j=0;j<count;j++) t->d_ArrayElement[j].lValue=first+j;
}
static void node(AI_tdstNodeInterpret *n,unsigned type,int v) { n->eType=type; n->uParam.lValue=v; }
static void proximity(struct Actor *x,AI_tdstNodeInterpret *n,int selector)
{
    float radius=selector ? 25.0f : 15.0f;
    unsigned off=selector ? 12 : 92+4*sizeof(void *);
    x->fields[selector ? 3 : 6]=(AI_tdstDsgVarInfo){off,eDsgVarType_Float};
    memcpy(x->data.bytes+off,&radius,4);
    pointer(x,selector ? 4 : 1,selector ? 16 : 92-sizeof(void *),eDsgVarType_WayPoint,&waypoint);
    node(n,1,6); node(n+1,2,24); node(n+2,11,selector ? 0 : 3);
    node(n+3,3,17); node(n+4,11,selector ? 4 : 1); node(n+5,11,selector ? 3 : 6);
}

static void setup(unsigned index,int replay)
{
    const OsoClarkProfile *p=oso_clark_profiles+index;
    struct Actor *trigger,*proxy,*partner;
    tdstArray *cast;
    memset(a,0,sizeof a);
    memset(cells,0,sizeof cells);
    oso_clark_movie_reset();
    gp_stDynamicWorld=&world;
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    g_stEngineStructure.szLevelName=p->level;
    g_stEngineStructure.g_hMainActor=a+1;
    g_stEngineStructure.g_hNextMainActor=NULL;
    starts=ends=calls=guest=denied=0;
    fresh=paused=reconnecting=wiped=0;
    live=approvals=10; owner=4;
    oso_entry_actor=oso_cut_group=oso_cut=published=0;
    oso_movie_actor=0;
    actor((OsoClarkActor){1,0,0,"Rayman"},46,115,523);
    movie=actor(p->thx,9,120,4147);
    reader=actor(p->speaker,3,15,1026);
    proxy=actor(p->proxy,2,14,72);
    partner=actor(p->partner,2,0,0);
    trigger=movie;
    start=6;
    if (index==1) bit(1123);
    if (index==2) {
        bit(1101);
        start=replay ? 9 : 3;
        if (replay) bit(1189);
        trigger=actor((OsoClarkActor){72,29,38,"MOM_ski10"},2,7,25);
        trigger->fields[6]=(AI_tdstDsgVarInfo){24,eDsgVarType_Boolean};
        trigger->data.bytes[24]=1;
        pointer(trigger,0,0,eDsgVarType_Perso,a+1);
        proximity(trigger,gate+2,1);
        proximity(movie,approach+(replay ? 2 : 1),0);
        trigger->c[1]=(AI_tdstComport){&check,1};
        movie->c[start-1]=(AI_tdstComport){&nearby,1};
    }
    if (index==3) {
        bit(1120);
        trigger=actor((OsoClarkActor){76,29,39,"MOM_Jano3"},2,3,6);
    }
    if (index==OSO_CLARK_68) {
        start=3;
        reflex=4; lease_delta=socket_delta=missing_driver=0;
        g_stEngineStructure.stEngineTimer.ulTrameNumber=100;
        actor(oso_clark_profiles[OSO_CLARK_74].thx,9,120,4147);
        trigger=actor((OsoClarkActor){72,29,38,"MOM_ski10"},2,7,25);
        trigger->fields[6]=(AI_tdstDsgVarInfo){24,eDsgVarType_Boolean};
        pointer(trigger,0,0,eDsgVarType_Perso,a+1);
        pointer(trigger,1,4,eDsgVarType_Perso,a+74);
        pointer(trigger,2,8,eDsgVarType_Perso,movie);
        proximity(trigger,gate+30,1);
        pointer(trigger,4,16,eDsgVarType_WayPoint,point);
        memcpy(initial,trigger->data.bytes,sizeof initial);
        trigger->mem.p_cDsgMemBufferInit=initial;
        node(gate+36,1,4); node(gate+37,11,6); node(gate+38,12,0);
        trigger->c[1]=(AI_tdstComport){&check,1};
        proximity(movie,approach+1,0);
        pointer(movie,1,88,eDsgVarType_WayPoint,point);
        movie->st.ulCustomBits=GAM_C_CustBitNoAI;
        movie->c[2]=(AI_tdstComport){&nearby,1};
        movie->c[3]=(AI_tdstComport){skip_rules,6};
        for (int i=8;i<=106;i+=98) {
            node(skip_nodes+i,1,eCond_JustPressedBut);
            skip_nodes[i+1].eType=E_ti_Button;
            skip_nodes[i+1].uId.hInputAction=actions+20;
        }
        pointer(proxy,3,12,eDsgVarType_Perso,movie);
        movie->fields[11]=(AI_tdstDsgVarInfo){4144,eDsgVarType_Boolean};
        movie->data.bytes[4144]=1;
        movie->fields[47]=(AI_tdstDsgVarInfo){4139,eDsgVarType_0To255};
        text(movie,48,2356,20161,1);
        ((tdstArray *)(movie->data.bytes+2356))->ucMaxSize=5;
        movie->fields[93]=(AI_tdstDsgVarInfo){2512,eDsgVarType_Integer};
        movie->fields[96]=(AI_tdstDsgVarInfo){2520,eDsgVarType_Integer};
        movie->fields[110]=(AI_tdstDsgVarInfo){2608,eDsgVarType_Integer};
        movie->fields[119]=(AI_tdstDsgVarInfo){4112,eDsgVarType_Boolean};
        a[1].fields[8]=(AI_tdstDsgVarInfo){28,eDsgVarType_Integer};
    }
    trigger->st.ulCustomBits=1ul<<27;
    cast=&movie->data.text;
    movie->fields[0]=(AI_tdstDsgVarInfo){0,eDsgVarType_PersoArray};
    cast->eType=eDsgVarType_Perso;
    cast->ucMaxSize=20;
    memcpy(&cast->d_ArrayElement[0],&partner,sizeof partner);
    pointer(movie,2,92,eDsgVarType_Perso,trigger);
    pointer(movie,3,92+sizeof(void *),eDsgVarType_Perso,a+1);
    pointer(movie,4,92+2*sizeof(void *),eDsgVarType_Perso,proxy);
    pointer(movie,5,92+3*sizeof(void *),eDsgVarType_Perso,reader);
    text(movie,15,104+4*sizeof(void *),p->plan,p->plans);
    movie->fields[49]=(AI_tdstDsgVarInfo){2384,eDsgVarType_Integer};
    memcpy(movie->data.bytes+2384,&p->key,4);
    movie->fields[12]=(AI_tdstDsgVarInfo){4143,eDsgVarType_Boolean};
    movie->fields[14]=(AI_tdstDsgVarInfo){4141,eDsgVarType_0To255};
    movie->fields[83]=(AI_tdstDsgVarInfo){4128,eDsgVarType_0To255};
    movie->fields[115]=(AI_tdstDsgVarInfo){4113,eDsgVarType_Boolean};
    movie->data.bytes[4143]=1;
    movie->data.bytes[4141]=(char)p->plans;
    movie->data.bytes[4113]=(char)(index!=3 && index!=OSO_CLARK_68);
    text(reader,0,0,p->caption,p->pages);
    reader->fields[8]=(AI_tdstDsgVarInfo){1025,eDsgVarType_0To255};
    reader->fields[9]=(AI_tdstDsgVarInfo){1024,eDsgVarType_Boolean};
    reader->c[2]=(AI_tdstComport){pages,2};
    node(talk+37,E_ti_Condition,eCond_PressedBut);
    talk[38].eType=E_ti_Button;
    talk[38].uId.hInputAction=actions+21;
    if (index!=OSO_CLARK_68) edge(movie,1,start,4);
    assert(!starts && !oso_clark_movie_prompt());
}

static void begin(void)
{
    a[1].st.ulCustomBits=0x12000;
    edge(movie,start,4,1);
}
static long poll(long native) { return oso_clark_movie_button(reader,actions+21,talk+39,0,native); }
static void leave(void)
{
    reader->data.bytes[1024]=0;
    reader->data.bytes[1025]++;
    edge(reader,3,2,2);
}

static void dialogue(unsigned index,int first,int count,int total,int replay)
{
    OsoRule hero={0};
    unsigned saved[45];
    int i;
    setup(index,replay);
    memcpy(saved,cells,sizeof saved);
    begin();
    hero.reflex=1; hero.from=14; hero.to=4;
    assert(starts==1 && oso_cut && oso_cut==oso_clark_movie_prompt());
    assert(oso_clark_movie_edge(a+1,&hero,16) && !ends);
    assert(!oso_clark_movie_button(movie,actions+20,NULL,1,1));
    assert(oso_clark_movie_button(a+1,actions+20,NULL,1,1));
    assert(oso_clark_movie_button(reader,actions+11,talk+39,0,1));
    assert(oso_clark_movie_button(a+1,actions+21,talk+39,0,1));
    edge(reader,1,2,1);
    for (i=0;i<total;i++) {
        edge(reader,2,3,1);
        assert(!poll(1));
        if (i>=first && i<first+count) {
            reader->data.bytes[1024]=1;
            if (i==first) {
                assert(!poll(1)); /* wrong plan */
                movie->data.bytes[4128]=(char)(index ? 1 : 6);
                assert(!oso_clark_movie_button(reader,actions+21,talk+40,0,1));
                paused=1; assert(oso_clark_movie_prompt() && !poll(1)); paused=0;
                reconnecting=1; assert(!poll(1)); reconnecting=0;
                wiped=1; assert(!poll(1)); wiped=0;
                live=0; assert(!poll(1)); live=10;
                published++; assert(!poll(1)); published--;
                g_ucIsInMacro=1; assert(!poll(1)); g_ucIsInMacro=0;
                ucIsInSchedule=1; assert(!poll(1)); ucIsInSchedule=0;
                g_ucNRule=2; assert(!poll(1)); g_ucNRule=1;
                talk[38].uId.hInputAction=actions+20; assert(!poll(1)); talk[38].uId.hInputAction=actions+21;
                reader->data.bytes[1025]++; assert(!poll(1)); reader->data.bytes[1025]--;
                reader->data.text.d_ArrayElement[i].lValue++; assert(!poll(1));
                reader->data.text.d_ArrayElement[i].lValue--;
                reader->fields[9].ulOffsetInDsgMem=1026; assert(!poll(1)); reader->fields[9].ulOffsetInDsgMem=1024;
                reader->st.ucMiscFlags=0; assert(!poll(1)); reader->st.ucMiscFlags=14;
                movie->data.bytes[2384]++; assert(!poll(1)); movie->data.bytes[2384]--;
                bit(index ? 1101 : 1123); assert(!poll(1)); bit(index ? 1101 : 1123);
                assert(!calls);
                approvals=2; assert(!poll(1)); approvals=10;
            } else if (index) {
                if (i==first+1) assert(!poll(1)); /* plan 20163 only for caption 120 */
                movie->data.bytes[4128]=2;
            }
            if (i==first+1) {
                owner=5; assert(!poll(1)); owner=4;
                approvals=0; assert(!poll(0)); approvals=10;
            }
            assert(poll(0)==1 && !poll(1) && reader->data.bytes[1024]==1);
        } else {
            reader->data.bytes[1024]=1;
            assert(!poll(1));
        }
        leave();
        assert(!oso_clark_movie.invalid && oso_clark_movie_prompt()==published);
    }
    assert(calls==(unsigned)count+3);
    edge(movie,4,2,3);
    assert(ends==1 && !oso_cut && !oso_movie_actor && !memcmp(saved,cells,sizeof cells));
}

static void timed(unsigned index,int skip)
{
    setup(index,0);
    begin();
    assert(oso_cut && starts==1 && !oso_clark_movie_prompt());
    assert(oso_clark_movie_button(movie,actions+20,NULL,1,1));
    assert(!poll(0) && !calls);
    if (skip) {
        edge(movie,4,8,2);
        assert(oso_cut && !ends);
        edge(movie,8,2,2);
    } else edge(movie,4,2,3);
    assert(!oso_cut && ends==1);
}

/* The fixture supplies #72's actions and the THX/hero edges; the hook
 * supplies only actual distances, a scene, and eligible unanimous Enter. */
static void clear_gate(void)
{
    unsigned long flags=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility|
                        GAM_C_CustBitUsesTransparencyZone;
    float d,x;
    setup(OSO_CLARK_68,0);
    memcpy(&x,point,sizeof x);
    a[1].x=x; a[2].x=x-25; a[4].x=x-40;
    a[72].st.ulCustomBits=flags;
    state(a+72,1,2,1);
    assert(!oso_clark_movie_due(a+72));
    assert(oso_clark_movie_waypoint(a+72,a+1,point,gate+35,&d) && d==25 && !oso_clark_movie.ski.gate);
    a[2].x=x-20;
    assert(oso_clark_movie_due(a+72));
    assert(!oso_clark_movie_waypoint(a+72,a+1,point,gate+7,&d));
    a[72].data.bytes[24]=1;
    assert(!oso_clark_movie_waypoint(a+72,a+1,point,gate+35,&d));
    a[72].data.bytes[24]=0;
    initial[16]^=1; assert(!oso_clark_movie_waypoint(a+72,a+1,point,gate+35,&d)); initial[16]^=1;
    pointer(a+72,2,8,eDsgVarType_Perso,a+74);
    assert(!oso_clark_movie_waypoint(a+72,a+1,point,gate+35,&d));
    pointer(a+72,2,8,eDsgVarType_Perso,movie);
    missing_driver=1;
    assert(oso_clark_movie_waypoint(a+72,a+1,point,gate+35,&d) && d==MTH_C_InfinitPlus);
    missing_driver=0;
    assert(oso_clark_movie_waypoint(a+72,a+1,point,gate+35,&d) && d==20);
    assert(!starts && movie->st.ulCustomBits==GAM_C_CustBitNoAI && !a[74].st.ulCustomBits);
    a[72].st.ulCustomBits|=GAM_C_CustBitAIUser1;
    a[72].st.ucMiscFlags=GAM_C_DesactivateAtAll;
    a[74].st.ulCustomBits=GAM_C_CustBitNoAI;
    movie->st.ulCustomBits=0;
    reader->st.ulCustomBits=flags;
    edge(movie,1,3,4);
    state(movie,1,3,1);
    assert(!starts && !oso_clark_movie_due(reader));
}

static void clear_contact(void)
{
    float d;
    clear_gate();
    a[2].x=a[1].x-15;
    assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && d==15 && !oso_clark_movie.ski.seat);
    a[2].x+=1;
    fresh=2;
    assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && d==40);
    fresh=0; live=8;
    assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && d==40);
    live=10; owner=0;
    assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && d==MTH_C_InfinitPlus);
    owner=4;
    assert(!oso_clark_movie_waypoint(movie,a+1,point,approach+7,&d));
    assert(!oso_clark_movie_waypoint(movie,a+2,point,approach+6,&d));
    assert(!oso_clark_movie_waypoint(movie,a+1,&waypoint,approach+6,&d));
    guest=2; assert(!oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d)); guest=0;
    a[1].x=0;
    missing_driver=1;
    assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && d==MTH_C_InfinitPlus);
    missing_driver=0;
    assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && d==14);
    assert(oso_clark_movie.ski.seat==2 && !starts);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

static void clear_return(int skip,int signal)
{
    reflex=14;
    state(a+1,2,10,1);
    a[1].st.ulCustomBits=0;
    movie->data.bytes[4128]=(char)(skip ? 0 : 3);
    movie->data.bytes[2520]=(char)signal;
    movie->data.bytes[2608]=1;
    edge(movie,skip ? 8 : 4,2,skip ? 2 : 3);
    assert(!ends && oso_cut);
}

static void clear_release(unsigned to)
{
    OsoRule hero={0};
    strcpy(hero.level,"Ski_10");
    hero.actor=1; hero.reflex=1; hero.from=14; hero.to=to;
    reflex=to;
    state(a+1,10,to==4 ? 2 : 39,1);
    assert(oso_clark_movie_edge(a+1,&hero,16));
}

static void clear_movie(void)
{
    float d;
    unsigned saved[45];
    clear_gate(); begin(); assert(!starts);
    clear_contact(); bit(1101); begin(); assert(!starts);
    clear_contact(); owner++; begin(); assert(!starts);
    clear_contact(); lease_delta++; begin(); assert(!starts);
    clear_contact(); socket_delta++; begin(); assert(!starts);
    clear_contact(); live=8; begin(); assert(!starts);
    clear_contact(); g_stEngineStructure.stEngineTimer.ulTrameNumber++; begin(); assert(!starts);
    clear_contact(); a[74].st.ulCustomBits=0; begin(); assert(!starts);
    clear_contact(); movie->data.bytes[4113]=1; begin(); assert(!starts);
    clear_contact(); pointer(a+69,3,12,eDsgVarType_Perso,a+74); begin(); assert(!starts);
    clear_contact(); edge(movie,3,4,1); assert(!starts);
    clear_contact(); begin(); clear_return(0,90); clear_release(4); assert(!ends);
    clear_contact(); begin(); edge(movie,4,8,2); clear_return(1,104); clear_release(4); assert(!ends);
    clear_contact(); begin(); clear_return(0,104); a[1].st.ulCustomBits=0x12000;
    clear_release(4); assert(!ends);
    clear_contact(); begin(); clear_return(0,104); published++; clear_release(4); assert(!ends);
    clear_contact(); begin(); wiped=1; oso_clark_movie_flush(); assert(!ends && oso_cut);
    clear_contact(); begin(); gp_stDynamicWorld=&inactive; oso_clark_movie_flush(); assert(!ends && oso_cut);
    clear_contact(); bit(1121); begin(); state(movie,3,4,2);
    socket_delta++;
    assert(!oso_clark_movie_button(movie,actions+20,skip_nodes+10,1,1));
    clear_contact(); bit(1121); begin(); state(movie,3,4,2);
    assert(oso_clark_movie_button(movie,actions+20,skip_nodes+10,1,0));
    socket_delta++;
    edge(movie,4,8,2); clear_return(1,104); clear_release(4); assert(!ends);
    for (int skip=0;skip<=2;skip++) {
        clear_contact();
        if (skip==1) live=approvals=11;
        a[4].x=a[2].x;
        assert(oso_clark_movie_waypoint(movie,a+1,point,approach+6,&d) && oso_clark_movie.ski.seat==2);
        if (skip==1) bit(1121);
        if (skip==2) bit(1188);
        memcpy(saved,cells,sizeof saved);
        begin();
        assert(starts==1 && oso_cut && oso_movie_actor==68 && oso_clark_movie_due(reader));
        assert(!poll(0) && !calls);
        state(movie,3,4,2);
        assert(!oso_clark_movie_button(movie,actions+20,skip_nodes+11,1,1));
        if (skip) {
            AI_tdstNodeInterpret *next=skip_nodes+(skip==1 ? 10 : 108);
            GAM_g_ulAccumulatedTime=999;
            if (skip==2) assert(!oso_clark_movie_button(movie,actions+20,next,1,1));
            GAM_g_ulAccumulatedTime=1000;
            guest=2; assert(!oso_clark_movie_button(movie,actions+20,next,1,1)); guest=0;
            approvals=2; assert(!oso_clark_movie_button(movie,actions+20,next,1,1)); approvals=live;
            assert(oso_clark_movie_button(movie,actions+20,next,1,0));
            edge(movie,4,8,2);
            assert(!ends && oso_cut);
        } else assert(!oso_clark_movie_button(movie,actions+20,skip_nodes+10,1,1) && !calls);
        clear_return(skip,104);
        clear_release(skip==2 ? 15 : 4);
        assert(ends==1 && !oso_cut && starts==1 && !oso_movie_actor && !memcmp(saved,cells,sizeof saved));
    }
    puts("PASS Ski_10 #72 clear selector, leased #68 contact, timed/skip E104 and fixed-Ray return");
}

static void unseen(void)
{
    unsigned long flags=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility|
                        GAM_C_CustBitUsesTransparencyZone;
    setup(2,0);
    a[72].st.ulCustomBits=flags;
    a[2].x=25; a[4].x=32;
    assert(!oso_clark_movie_due(a+72));
    a[4].x=24;
    assert(oso_clark_movie_due(a+72));
    state(a+72,1,2,1);
    assert(oso_clark_movie_due(a+72));
    guest=1; assert(!oso_clark_movie_due(a+72)); guest=0;
    a[72].st.ulCustomBits|=GAM_C_CustBitNoAI;
    assert(!oso_clark_movie_due(a+72));
    reader->st.ulCustomBits=flags;
    assert(!oso_clark_movie_due(reader));
    begin();
    assert(oso_clark_movie_due(reader) && !calls);
    paused=1; assert(!oso_clark_movie_due(reader)); paused=0;
    reader->st.ucMiscFlags|=GAM_C_TooFar;
    assert(!oso_clark_movie_due(reader));
    setup(3,0);
    a[76].st.ulCustomBits=flags;
    assert(oso_clark_movie_due(a+76));
    bit(1123); assert(!oso_clark_movie_due(a+76)); bit(1123);
    begin(); assert(!starts); /* the native bit-28 assignment is still required */
    setup(3,0); reader->st.ulCustomBits=flags; begin();
    assert(oso_clark_movie_due(reader) && !oso_clark_movie_prompt() && !calls);
}

static void ranges(void)
{
    float d;
    struct Actor *clark;
    int replay;
    for (replay=0;replay<=1;replay++) {
        AI_tdstNodeInterpret *next=approach+(replay ? 7 : 6);
        setup(2,replay);
        a[1].x=0; a[2].x=25; a[4].x=15;
        state(a+72,1,2,1);
        assert(!oso_clark_movie_waypoint(a+72,a+1,&waypoint,gate+35,&d));
        assert(oso_clark_movie_waypoint(a+72,a+1,&waypoint,gate+7,&d) && d==15);
        fresh=8;
        assert(oso_clark_movie_waypoint(a+72,a+1,&waypoint,gate+7,&d) && d==25);
        fresh=0; a[72].data.bytes[24]=0;
        assert(!oso_clark_movie_waypoint(a+72,a+1,&waypoint,gate+7,&d));
        a[72].data.bytes[24]=1;
        a[72].st.ucMiscFlags=GAM_C_DesactivateAtAll;
        state(movie,1,start,1);
        assert(oso_clark_movie_waypoint(movie,a+1,&waypoint,next,&d) && d==15);
        a[2].x=-7;
        assert(oso_clark_movie_waypoint(movie,a+1,&waypoint,next,&d) && d==7);
        assert(!oso_clark_movie_waypoint(movie,a+1,&d,next,&d));
        assert(!oso_clark_movie_waypoint(movie,a+2,&waypoint,next,&d));
        assert(!oso_clark_movie_waypoint(movie,a+1,&waypoint,next+1,&d));
        owner=0;
        assert(oso_clark_movie_waypoint(movie,a+1,&waypoint,next,&d) && d==MTH_C_InfinitPlus);
        assert(!starts && !calls);
    }
    setup(1,0);
    clark=actor((OsoClarkActor){53,23,30,"OLP_Clark"},6,7,36);
    clark->x=30; a[2].x=28; a[4].x=26;
    state(clark,1,4,1);
    clark->c[3]=(AI_tdstComport){&walk,1};
    pointer(clark,1,4,eDsgVarType_WayPoint,&waypoint);
    node(escort+2,1,7); node(escort+5,13,0x40c00000); node(escort+6,1,7);
    node(escort+7,2,0); node(escort+10,12,5);
    node(escort+3,3,3); node(escort+4,0,12); node(escort+8,3,3);
    escort[9].eType=escort[12].eType=E_ti_PersoRef;
    escort[9].uParam.p_stEngObjValue=escort[12].uParam.p_stEngObjValue=&a[1].obj;
    node(escort+11,2,24); node(escort+13,3,17); node(escort+14,11,1);
    node(escort+80,3,2); node(escort+81,0,12);
    assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+2);
    assert(oso_clark_movie_target(clark,clark,a+1,escort+10)==a+2);
    assert(oso_clark_movie_target(clark,clark,a+1,escort+82)==a+2);
    assert(oso_clark_movie_waypoint(clark,a+1,&waypoint,escort+15,&d) && d==28);
    assert(oso_clark_movie_target(a+55,a+55,clark,escort+5)==clark);
    assert(oso_clark_movie_target(clark,clark,a+1,escort+6)==a+1);
    /* A living P1 in touching distance cannot veto P4. Exactly 6 fails;
     * exactly d+5 to the waypoint fails as well. Nearest actual lead wins. */
    live=15; a[1].x=30; a[2].x=24; a[3].x=17.5f; a[4].x=3;
    assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+4);
    assert(oso_clark_movie_target(clark,clark,a+1,escort+10)==a+4);
    assert(oso_clark_movie_waypoint(clark,a+1,&waypoint,escort+15,&d) && d==3);
    waypoint=24; /* P2 satisfies only the waypoint test; P4 satisfies both. */
    assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+3);
    live=11; assert(oso_clark_movie_target(clark,clark,a+1,escort+10)==a+4);
    live=15; waypoint=0;
    a[3].x=17.25f;
    assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+3);
    assert(oso_clark_movie_target(clark,clark,a+1,escort+82)==a+3);
    a[2].x=17.25f;
    assert(oso_clark_movie_target(clark,clark,a+1,escort+10)==a+2);
    fresh=6; assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+4);
    live=6; assert(oso_clark_defer(clark,escort) && !oso_clark_defer(clark,escort+1));
    fresh=0; owner=0; assert(oso_clark_defer(clark,escort)); owner=4;
    live=8; assert(!oso_clark_defer(clark,escort));
    assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+4);
    bit(1171); assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+4);
    bit(1172); assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+1);
    bit(1172);
    g_stEngineStructure.g_hNextMainActor=a+34;
    assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+1);
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.g_hMainActor=a+34;
    assert(oso_clark_movie_target(clark,clark,a+34,escort+5)==a+34);
    g_stEngineStructure.g_hMainActor=a+1;
    bit(1123); assert(oso_clark_movie_target(clark,clark,a+1,escort+5)==a+1);
}

static void escort_wait(void)
{
    AI_tdstNodeInterpret idle[64]={0},near[21]={0},turn[145]={0};
    Rule wait[2]={{idle},{NULL}},follow[2]={{near},{turn}};
    struct Actor *clark,*button;
    setup(1,0); bit(1171);
    clark=actor((OsoClarkActor){53,23,30,"OLP_Clark"},6,7,36);
    button=actor((OsoClarkActor){117,42,55,"OLP_Switch_Porte"},6,7,22);
    pointer(button,5,16,eDsgVarType_Perso,clark);
    clark->c[4]=(AI_tdstComport){wait,2};
    clark->c[5]=(AI_tdstComport){follow,2};
    node(idle+6,3,2); node(idle+7,0,12);
    node(near+5,3,3); node(near+6,0,12);
    node(turn+10,3,2); node(turn+11,0,12); node(turn+75,3,2); node(turn+76,0,12);
    clark->st.ulCustomBits=0x40|1|4096|2048;
    state(clark,2,5,1);
    a[2].x=8; a[4].x=7.75f;
    assert(oso_clark_keep(clark) && oso_clark_movie_due(clark) && oso_clark_unseen(clark,1));
    assert(oso_clark_movie_target(clark,clark,a+1,idle+8)==a+4);
    assert(!(clark->st.ulCustomBits&GAM_C_CustBitAIUser1)); /* waiting is not a switch hit */
    pointer(button,5,16,eDsgVarType_Perso,a+2);
    assert(!oso_clark_movie_due(clark));
    pointer(button,5,16,eDsgVarType_Perso,clark);
    paused=1; assert(!oso_clark_movie_due(clark) && !oso_clark_keep(clark)); paused=0;
    guest=1; assert(!oso_clark_movie_due(clark) && !oso_clark_keep(clark)); guest=0;
    reconnecting=1; assert(!oso_clark_movie_due(clark)); reconnecting=0;
    wiped=1; assert(!oso_clark_movie_due(clark)); wiped=0;
    fresh=live; assert(!oso_clark_movie_due(clark) && !oso_clark_keep(clark)); fresh=0;
    clark->st.ulCustomBits|=GAM_C_CustBitNoAI;
    assert(!oso_clark_movie_due(clark) && !oso_clark_keep(clark));
    clark->st.ulCustomBits=0x40|1|2048;
    state(clark,2,6,1);
    live=0; assert(oso_clark_defer(clark,near)); live=10;
    assert(oso_clark_unseen(clark,1) && !oso_clark_movie_due(clark));
    assert(oso_clark_movie_target(clark,clark,a+1,near+7)==a+4);
    state(clark,2,6,2);
    assert(oso_clark_movie_target(clark,clark,a+1,turn+12)==a+4);
    live=2; assert(oso_clark_movie_target(clark,clark,a+1,turn+77)==a+2);
    live=1; assert(!oso_clark_unseen(clark,1) && !oso_clark_keep(clark));
    live=8; clark->st.ucMiscFlags=0; assert(!oso_clark_keep(clark));
    clark->st.ucMiscFlags=14; bit(1172); assert(!oso_clark_keep(clark));
}

static void walls(void)
{
    AI_tdstNodeInterpret contact[76]={0},signal[318]={0};
    Rule poll={contact},receive={signal};
    struct Actor *clark,*dummy,*wall[2];
    struct Actor *keep[3]={0};
    char log[100];
    int i,skip=75;
    unsigned saved[45];
    setup(1,0);
    clark=actor((OsoClarkActor){53,23,30,"OLP_Clark"},6,7,36);
    dummy=a+107;
    dummy->vars.ulSize=20; dummy->vars.ucNbDsgVar=5;
    dummy->c[1]=(AI_tdstComport){&receive,1};
    dummy->fields[0]=(AI_tdstDsgVarInfo){0,eDsgVarType_Integer};
    memcpy(dummy->data.bytes,&skip,4);
    pointer(dummy,4,16,eDsgVarType_Perso,clark);
    node(contact+1,1,6); node(contact+2,3,3); node(contact+3,11,1); node(contact+4,11,0);
    for (i=0;i<2;i++) {
        const OsoClarkWall *w=oso_clark_walls+i;
        float radius=(float)w->radius;
        struct Actor *x=wall[i]=actor(w->actor,2,3,12);
        x->c[1]=(AI_tdstComport){&poll,1};
        x->fields[0]=(AI_tdstDsgVarInfo){0,eDsgVarType_Float};
        x->fields[2]=(AI_tdstDsgVarInfo){8,eDsgVarType_Integer};
        memcpy(x->data.bytes,&radius,4); memcpy(x->data.bytes+8,&w->key,4);
        pointer(x,1,4,eDsgVarType_Perso,clark);
        state(x,1,2,1);
        assert(oso_clark_keep(x));
    }
    pointer(dummy,2,8,eDsgVarType_Perso,wall[0]);
    state(dummy,1,2,1);
    oso_clark_retain(keep);
    assert(keep[0]==clark && keep[1]==wall[0] && keep[2]==wall[1]);
    begin();
    assert(oso_clark_keep(wall[0]) && !oso_clark_keep(wall[1]) && !oso_clark_keep(clark));
    oso_trace=tmpfile(); assert(oso_trace);
    for (i=0;i<2;i++) {
        struct Actor *x=wall[i];
        unsigned key=1171+i;
        state(x,1,2,1);
        clark->st.ucMiscFlags=10; /* out of sector */
        assert(oso_clark_wall_reject(x,x,clark,contact+4));
        clark->st.ucMiscFlags=8; /* #107 staged while disabled */
        assert(oso_clark_wall_reject(x,x,clark,contact+4)==i);
        pointer(dummy,4,16,eDsgVarType_Perso,a+2);
        assert(oso_clark_wall_reject(x,x,clark,contact+4));
        pointer(dummy,4,16,eDsgVarType_Perso,clark);
        if (i) clark->st.ucMiscFlags=14;
        assert(!oso_clark_wall_reject(x,x,clark,contact+4));
        assert(oso_clark_wall_reject(x,a+1,clark,contact+4));
        assert(!oso_clark_wall_reject(x,x,a+1,contact+5));
        assert(oso_clark_movie_target(x,x,clark,contact+4)==clark);
        assert(oso_clark_wall_reject(x,x,a+2,contact+4));
        assert(oso_clark_wall_reject(x,x,dummy,contact+4));
        pointer(x,1,4,eDsgVarType_Perso,a+2);
        assert(oso_clark_wall_reject(x,x,a+2,contact+4));
        assert(oso_clark_wall_reject(x,x,clark,contact+4));
        pointer(x,1,4,eDsgVarType_Perso,clark);
        x->data.bytes[8]++; assert(oso_clark_wall_reject(x,x,clark,contact+4)); x->data.bytes[8]--;
        clark->st.ucMiscFlags=1; assert(oso_clark_wall_reject(x,x,clark,contact+4));
        clark->st.ucMiscFlags=i ? 14 : 8;
        a[2].x=x->x=0; clark->x=i ? 7.f : 5.f;
        assert(!oso_clark_bit(key));
        oso_clark_written(x,contact+12,&world.mind,42,key-1,1); /* no receipt */
        bit(key); /* fixture supplies native World, never the hook */
        memcpy(saved,cells,sizeof saved);
        oso_clark_written(x,contact+12,&world.mind,42,key-1,1); /* equal radius */
        clark->x-=0.5f;
        oso_clark_written(x,contact+11,&world.mind,42,key-1,1);
        oso_clark_written(x,contact+12,&x->mind,42,key-1,1);
        oso_clark_written(x,contact+12,&world.mind,42,key-1,1);
        assert(!memcmp(saved,cells,sizeof cells) && !oso_clark_keep(x));
        if (!i) {
            clark->st.ucMiscFlags=14;
            edge(movie,4,2,3);
            assert(oso_clark_keep(clark) && oso_clark_keep(wall[1]) && !oso_clark_bit(1172));
        }
    }
    assert(!oso_clark_keep(clark));
    rewind(oso_trace);
    assert(fgets(log,sizeof log,oso_trace) && strstr(log,"CONTACT 55 1171 4.5"));
    assert(fgets(log,sizeof log,oso_trace) && strstr(log,"CONTACT 62 1172 6.5"));
    assert(!fgets(log,sizeof log,oso_trace));
    fclose(oso_trace);
    oso_trace=tmpfile(); assert(oso_trace);
    bit(1172); /* separate skip fixture, only first wall owned */
    state(dummy,1,2,1);
    oso_clark_written(dummy,signal+242,&world.mind,42,1170,1);
    assert(!oso_clark_bit(1172) && oso_clark_keep(clark));
    rewind(oso_trace);
    assert(fgets(log,sizeof log,oso_trace) && strstr(log,"SKIP 107 1171 75"));
    assert(!fgets(log,sizeof log,oso_trace));
    fclose(oso_trace); oso_trace=NULL;
    {
        AI_tdstNodeInterpret init[27]={0},*n=init+11;
        Rule startRules[2]={{init},{NULL}};
        const unsigned char code[][3]={
            {1,0,0},{2,3,248},{3,2,12},{4,23,0},{4,11,42},{3,11,2},{1,0,8},{2,4,73},
            {3,24,0},{2,4,174},{3,12,17},{3,12,1},{1,0,9},{2,4,73},{3,24,0},{0,8,0}
        };
        for (i=0;i<16;++i) {
            n[i].ucDepth=code[i][0];
            node(n+i,code[i][1],code[i][2]);
        }
        n[3].uParam.p_stEngObjValue=&world.obj;
        n[8].uParam.p_stEngObjValue=contact[15].uParam.p_stEngObjValue=&contact[1];
        n[14].uParam.p_stEngObjValue=&contact[2];
        wall[0]->c[0]=wall[1]->c[0]=(AI_tdstComport){startRules,2};
        state(wall[0],1,2,1);
        assert(oso_clark_wall_tree(wall[0],contact)==contact);
        guest=oso_view_slot=4; oso_view_actors[3]=a+4; tick=110; epoch=7;
        assert(!oso_clark_wall_tree(wall[0],contact));
        oso_clark_applied(110,7,4,0,0xc0000);
        assert(!oso_clark_wall_tree(wall[0],contact));
        oso_clark_applied(110,7,4,4,0x40000);
        assert(oso_clark_wall_tree(wall[0],contact)==n);
        assert(oso_clark_wall_tree(wall[0],contact+1)==contact+1);
        oso_view_actors[3]=a+2; assert(!oso_clark_wall_tree(wall[0],contact)); oso_view_actors[3]=a+4;
        wiped=1; assert(!oso_clark_wall_tree(wall[0],contact)); wiped=0;
        state(wall[1],1,2,1);
        assert(!oso_clark_wall_tree(wall[1],contact));
        oso_clark_applied(110,7,4,4,0x80000);
        assert(oso_clark_wall_tree(wall[1],contact)==n);
        epoch=8; assert(!oso_clark_wall_tree(wall[1],contact)); epoch=7;
        tick=109; assert(!oso_clark_wall_tree(wall[1],contact)); tick=111;
        guest=3; assert(!oso_clark_wall_tree(wall[1],contact)); guest=4;
        published=3; assert(!oso_clark_wall_tree(wall[1],contact)); published=0;
        n[7].uParam.lValue=351; assert(!oso_clark_wall_tree(wall[1],contact));
        n[7].uParam.lValue=73;
        assert(oso_clark_wall_tree(wall[1],contact)==n);
        oso_clark_movie_reset(); assert(!oso_clark_wall_tree(wall[1],contact));
        guest=oso_view_slot=0;
    }
}

int main(void)
{
    setup(0,0); bit(1123); begin(); assert(!starts);
    setup(1,0); bit(1171); begin(); assert(!starts);
    setup(1,0); bit(1172); begin(); assert(!starts);
    setup(2,0); bit(1101); begin(); assert(!starts);
    setup(2,0); bit(1189); begin(); assert(!starts);
    setup(3,0); bit(1120); begin(); assert(!starts);
    setup(3,0); bit(1123); begin(); assert(!starts);
    setup(0,0); guest=1; begin(); assert(!starts);
    setup(0,0); live=0; begin(); assert(!starts);
    setup(0,0); denied=1; begin(); assert(!oso_cut && !oso_movie_actor && poll(1));
    setup(0,0); movie->data.bytes[104+4*sizeof(void *)+8]++; begin(); assert(!starts);
    setup(0,0); movie->data.text.ucMaxSize=19; begin(); assert(!starts);
    setup(0,0); movie->fields[5].eDsgVarTypeId=0; begin(); assert(!starts);
    setup(0,0); reader->name="SDZ_BlaBla_ClarkFin"; begin(); assert(!starts);
    setup(0,0); g_stEngineStructure.g_hNextMainActor=a+2; begin(); assert(!starts);
    setup(0,0); edge(movie,6,4,1); assert(!starts); /* no Ray lock */
    setup(2,0); edge(movie,6,4,1); assert(!starts);
    setup(0,0); oso_clark_movie_reset(); begin(); assert(!starts);
    setup(0,0); begin(); edge(movie,4,2,2); assert(!ends);
    wiped=1; oso_clark_movie_flush(); assert(ends==1 && !oso_cut);
    setup(0,0); begin(); oso_cut_group=8; oso_clark_movie_flush(); assert(!ends && oso_cut);
    setup(0,0); begin(); reader->data.bytes[1025]=4; edge(reader,2,3,1);
    assert(oso_clark_movie.invalid && !poll(1));
    gp_stDynamicWorld=&inactive; oso_clark_movie_flush(); assert(!oso_cut && ends==1);
    dialogue(0,4,5,12,0);
    dialogue(2,1,6,8,0);
    dialogue(2,1,6,8,1);
    timed(1,0); timed(1,1); timed(3,0); timed(3,1);
    unseen();
    ranges();
    /* Switch d5 and both wall d1 fields are packed PC pointers. */
    if (sizeof(void *)==4) {
        clear_movie();
        escort_wait();
        walls();
        puts("PASS Clark guest lead, offscreen wait, real contacts, distinct skip and replay");
    }
    puts("PASS Clark/Ski native scene, held votes, timed returns and spatial operands");
    return 0;
}
