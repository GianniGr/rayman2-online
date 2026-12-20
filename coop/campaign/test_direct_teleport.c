/* Isolated interpreter-record fixture. Compile as C11. No game or saves. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include "../actors/oso_driver_binding.h"

enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       C_AlwaysObjectType=65536, GAM_C_CustBitNoAI=65536, OSO_ENCOUNTER_DEFEATED=5 };
typedef struct { long actor,family,model; int reflex; unsigned long from,to; } OsoRule;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct {
    AI_tdstDsgVar **p_p_stDsgVar;
    char *p_cDsgMemBufferInit,*p_cDsgMemBuffer;
} AI_tdstDsgMem;
typedef struct {
    union { long lValue; struct Engine *p_stEngObjValue; const char *szString; void *pComport; } uParam;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned ucNbRules; } AI_tdstComport;
typedef struct { void *p_stComport; unsigned ulNbComport; unsigned char ucActionTableNbEntry; } AI_tdstScriptAI;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stPrevComport,*p_stCurrentComport;
    uintptr_t ulNoComportInit;
} AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct Engine { Brain *h_Brain; } tdstEngineObject;
typedef struct Super HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,ucSaveHitPoints,ulCustomBits;
    HIE_tdstSuperObject *h_SuperObject;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { float x,y,z; } MTH3D_tdstVector;
#define MTH_C_InfinitPlus 3.402822E38f
#define POS_fn_vGetTranslationVectorReadOnly(pos) (pos)
#define MTH3D_M_vSubVector(out,a,b) (*(out)=(MTH3D_tdstVector){(a)->x-(b)->x,(a)->y-(b)->y,(a)->z-(b)->z})
#define MTH3D_M_xSqrVector(d) ((d)->x*(d)->x+(d)->y*(d)->y+(d)->z*(d)->z)
#define MTH_fn_fSquareRootOpt sqrtf
struct Super {
    HIE_tdstSuperObject *hFirstElementDyn,*hNextBrotherDyn,*hFatherDyn;
    MTH3D_tdstVector *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
};
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
static Std *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static HIE_tdstSuperObject root,global,camera,gate,heroes[4],*bound[4],*gp_stDynamicWorld;
/* The retail prelude fixture includes these same records before its World
 * and action-table helpers. Only the authenticated pad can be rearmed. */
static inline void fn_vStandardGameSetCustomBits(Std *st,unsigned long bits)
{
    assert(st==&gate.st);
    st->ulCustomBits=bits;
}
static MTH3D_tdstVector positions[4];
static struct {
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    void *g_hMainActor,*g_hNextMainActor,*h_StdCamCaracter;
    const char *szLevelName;
    unsigned xDemoMode,ucPreviousLevel,ucExitIdToQuitPrevLevel;
} g_stEngineStructure;
static AI_tdstIntelligence *g_p_stIntelligence;
static struct { int active; } oso_world_preview;
static int host,client,paused,registered,oso_visit_started,oso_stage;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule,GAM_g_bEngineFrozen,GAM_g_bInGameMenu;
static unsigned active,combat,dead,terminal,fresh,world_word;
static unsigned forest_cells[32];
static unsigned long identities[4],connections[4];
static uint64_t leases[4];
static const char *personal,*expected_map;
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_director_host(void) { return host && !client; }
static int oso_seat(void) { return client; }
static int oso_life_wiped(void) { return !active || !(active&~dead); }
static int oso_party_paused(void) { return paused; }
static int oso_reconnecting(void) { return 0; }
static int oso_scene_active(void) { return 0; }
static int oso_control_sequence(void) { return 0; }
static int oso_world_required(void) { return registered; }
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_fresh_clones(void) { return fresh; }
static void *oso_player_actor(unsigned s) { assert(s && s<=4); return bound[s-1]; }
static unsigned long oso_owner_id(unsigned i) { assert(i<4); return identities[i]; }
static uint64_t oso_actor_generation(unsigned s) { assert(s && s<=4); return leases[s-1]; }
static unsigned oso_campaign_live(unsigned require_active)
{
    unsigned live=active&combat&~dead&~terminal,i;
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
static int oso_world_cell_value(unsigned index,unsigned *value)
{ assert(index<32); *value=index==30 ? world_word : forest_cells[index]; return registered; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id)
{ return id==gate.st.otObjectPersonalType ? personal : NULL; }
static void oso_type_label(char *label,long index,int model)
{ (void)index; strcpy(label,model ? "STH_teleport" : "Gen_STH"); }
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_CAMPAIGN")) return "1";
    if (!strcmp(key,"OSO_DIR")) return "fixture";
    assert(!strcmp(key,"OSO_EXPECT_MAP"));
    return expected_map;
}
/* Use the real relay parser with a private anonymous record. */
static FILE *binding(const char *path,const char *mode)
{
    unsigned i;
#ifdef _WIN32
    /* UCRT tmpfile may use the drive root. Stay in the fixture's scratch cwd. */
    FILE *f=fopen("direct-binding.tmp","w+bxD");
#else
    FILE *f=tmpfile();
#endif
    assert(f && !strcmp(path,"fixture/drivers.txt") && !strcmp(mode,"rb"));
    fprintf(f,"%u",active);
    for (i=0;i<4;i++) fprintf(f," %lu",identities[i]);
    for (i=0;i<4;i++) fprintf(f," %lu",active&(1u<<i) ? connections[i] : 0ul);
    rewind(f);
    return f;
}
#define getenv env
#define fopen binding
#include "oso_direct_teleport.h"
/* Isolate the ordinary direct exits: a dormant Learn_40 pad has no
 * witnessed World sequence here and must reject every entrant. */
static int oso_prelude_gate(OsoDirectPin *d) { return d->profile->uid!=59; }
static int oso_prelude_contact(OsoDirectPin *d,float *distance)
{
    (void)distance;
    return !oso_prelude_gate(d);
}
#undef fopen
#undef getenv

static MTH3D_tdstVector origin;
static AI_tdstIntelligence ai;
static AI_tdstComport behaviors[6];
static AI_tdstScriptAI script={behaviors,6,3},*table=&script;
static AI_tdstNodeInterpret init[5],entry[55],branch[79],save[26],choice[40],*request;
static Rule one={init},three={entry},five={branch},two[34];
static char initial[166],live[166],vars[4][524];
static AI_tdstDsgVarInfo fields[]={{165,0,0},{0,17,0},{4,7,0},{164,2,0},{163,2,0},
    {162,2,0},{161,2,0},{8,22,0},{56,5,0},{60,11,0},{72,5,0},{160,2,0},{76,9,0}};
static AI_tdstDsgVarInfo ray_fields[100];
static AI_tdstDsgVar model={fields,166,13},*descriptor=&model,ray={ray_fields,524,100},*ray_model=&ray;
static AI_tdstDsgMem memory={&descriptor,initial,live},hero_mem[4];
static AI_tdstMind mind={&ai,&memory},world_mind,hero_mind[4];
static Brain brain={&mind},world_brain={&world_mind},hero_brain[4];
static const OsoDirectProfile *p;

/* Relocate the same node fragments checked independently against the SNAs. */
static void tree(AI_tdstNodeInterpret *n,const OsoDirectNode *spec,unsigned count)
{
    tdstEngineObject *fixed[]={&heroes[0].obj,&camera.obj,&global.obj};
    for (;count;--count,++n,++spec) {
        n->eType=spec->type;
        n->ucDepth=spec->depth;
        if (spec->arg==-5) n->uParam.szString=p->destination;
        else if (spec->arg==-4) n->uParam.lValue=p->selector;
        else if (spec->arg<0) n->uParam.p_stEngObjValue=fixed[-spec->arg-1];
        else if (spec->type==28) n->uParam.pComport=behaviors+(spec->arg-1);
        else n->uParam.lValue=spec->arg;
    }
}
#define TREE(n,spec) tree(n,spec,sizeof(spec)/sizeof *(spec))

static void edge(unsigned from,unsigned to)
{
    OsoRule r={p->uid,p->family,p->model,0,from,to};
    ai.p_stPrevComport=behaviors+(from-1);
    ai.p_stCurrentComport=behaviors+(to-1);
    oso_direct_edge(&gate,&r);
}

static void setup(unsigned profile)
{
    unsigned i;
    float radius;
    oso_direct_reset();
    p=oso_direct_profiles+profile;
    personal=p->name;
    expected_map=g_stEngineStructure.szLevelName=p->level;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=57;
    g_stEngineStructure.g_hMainActor=heroes;
    g_stEngineStructure.h_StdCamCaracter=&camera;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.ucPreviousLevel=g_stEngineStructure.ucExitIdToQuitPrevLevel=0;
    gp_stDynamicWorld=&root;
    root.hFirstElementDyn=&gate;
    gate.hNextBrotherDyn=&global; /* standard camera outside the active root */
    camera.hNextBrotherDyn=&global;
    global.hNextBrotherDyn=NULL;
    gate.hFatherDyn=&root;
    gate.hGlobalMatrix=&origin;
    gate.st=(Std){p->uid-1,p->family,p->model,0,0,GAM_C_Active,0,0,&gate};
    camera.st=(Std){1,1,1,0,0,4,0,0,&camera};
    global.st=(Std){2,2,2,0,0,4,0,0,&global};
    gate.obj.h_Brain=&brain;
    global.obj.h_Brain=&world_brain;
    ray_fields[16]=(AI_tdstDsgVarInfo){515,0,0};
    for (i=0;i<4;++i) {
        identities[i]=connections[i]=100+i;
        leases[i]=UINT64_C(0x100000005)+i;
        bound[i]=heroes+i;
        heroes[i].st=(Std){i ? 65536L+(long)i : 0L,0,0,12-2*i,12,i ? 20u : 4u,1,0,heroes+i};
        heroes[i].hGlobalMatrix=positions+i;
        positions[i]=(MTH3D_tdstVector){20,0,0};
        hero_mem[i]=(AI_tdstDsgMem){&ray_model,NULL,vars[i]};
        hero_mind[i].p_stDsgMem=hero_mem+i;
        hero_brain[i].p_stMind=hero_mind+i;
        heroes[i].obj.h_Brain=hero_brain+i;
    }
    registered=host=oso_visit_started=1;
    client=paused=oso_stage=g_ucIsInMacro=ucIsInSchedule=0;
    oso_world_preview.active=0;
    active=combat=15;
    dead=terminal=fresh=0;
    world_word=0x80000001u;
    ai.p_p_stScriptAI=&table;
    ai.ulNoComportInit=(uintptr_t)behaviors;
    g_p_stIntelligence=&ai;
    g_ucNRule=1;
    radius=(float)p->radius;
    memset(initial,0,sizeof initial);
    memcpy(initial+4,&radius,4);
    initial[164]=(char)p->previous;
    initial[163]=1;
    initial[162]=(char)p->selector;
    memcpy(live,initial,sizeof live);
    TREE(init,oso_direct_init);
    TREE(entry,oso_direct_entry);
    TREE(branch,oso_direct_branch);
    TREE(save,oso_direct_save);
    TREE(choice,oso_direct_select);
    request=choice+5;
    if (profile==3) {
        TREE(request,oso_direct_bast);
        request+=32;
    }
    TREE(request,oso_direct_exit);
    behaviors[0]=(AI_tdstComport){&one,1};
    behaviors[1]=(AI_tdstComport){two,34};
    behaviors[2]=(AI_tdstComport){&three,1};
    behaviors[4]=(AI_tdstComport){&five,1};
    two[0].p_stNodeInterpret=save;
    two[p->rule-1].p_stNodeInterpret=choice;
    edge(1,3);
    if (p->uid==59) {
        assert(!oso_direct_controller);
        return;
    }
    assert(oso_direct_controller==&gate);
}

static float distance(void)
{
    float result=-1;
    assert(oso_direct_distance(&gate,&gate,heroes,entry+4,&result));
    return result;
}

static void enter(unsigned seat)
{
    assert(oso_direct_step(&gate,entry));
    assert(distance()<(float)p->radius && oso_direct.seat==seat);
    assert(oso_direct_step(&gate,entry+6));
    gate.st.ulCustomBits|=1ul<<27;
    assert(oso_direct_ref(&gate,entry+11,&heroes->obj)==&heroes[seat-1].obj);
    assert(oso_direct_ref(&gate,entry+16,&camera.obj)==&camera.obj);
    edge(3,5);
    assert(oso_direct.stage==5);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

static void dispatch(unsigned seat)
{
    Std *st=&heroes[seat-1].st;
    void *target=&heroes[seat-1].obj;
    assert(oso_direct_step(&gate,branch));
    edge(5,2);
    assert(oso_direct_step(&gate,save));
    g_stEngineStructure.ucPreviousLevel=p->previous;
    g_stEngineStructure.ucExitIdToQuitPrevLevel=1;
    assert(oso_direct_ref(&gate,save+4,&heroes->obj)==target);
    assert(oso_direct_ref(&gate,save+6,&heroes->obj)==target);
    assert(oso_direct_hp(&gate,save+7,target,st->ucHitPoints));
    st->ucSaveHitPoints=st->ucHitPoints;
    g_ucNRule=p->rule;
}

static int ask(void)
{
    return oso_direct_request(&gate,request+2,1,p->destination);
}

static void start(unsigned profile)
{
    setup(profile);
    positions[1].x=1;
    enter(2);
}

static void success(void)
{
    unsigned i;
    for (i=0;i<sizeof oso_direct_profiles/sizeof *oso_direct_profiles;i++) {
        setup(i);
        if (p->uid==59) continue;
        positions[0].x=(float)p->radius-0.25f;
        positions[1].x=positions[2].x=positions[3].x=0;
        enter(1); /* P1 outranks three closer contacts. */
        dispatch(1);
        if (i==3) {
            assert(oso_direct_unlock(&gate,request,&world_mind,42,982,1)==1);
            world_word|=1u<<22;
            oso_direct_written(1);
        }
        assert(ask() && !ask());
        setup(i);
        active=10; /* reserved P1, sparse P2/P4 */
        positions[0].x=positions[3].x=0;
        positions[1].x=1;
        enter(2);
        heroes[1].st.ucHitPoints=5;
        dispatch(2);
        assert(heroes[0].st.ucSaveHitPoints==1 && heroes[1].st.ucSaveHitPoints==5);
        if (i==3) {
            world_word|=1u<<22;
            assert(oso_direct_unlock(&gate,request,&world_mind,42,982,1)==1);
            oso_direct_written(1);
        }
        assert(ask() && !ask());
        assert(g_stEngineStructure.g_hMainActor==heroes);
    }
    setup(0);
    dead=1; active=5;
    positions[0].x=positions[2].x=0;
    enter(3); dispatch(3); assert(ask());
    setup(1);
    active=8; bound[0]=NULL; identities[0]=0;
    positions[3].x=1;
    enter(4); dispatch(4); assert(ask());
}

static void reject_entry(void)
{
    float d;
    HIE_tdstSuperObject duplicate;
    setup(2);
    positions[1].x=0;
    gate.st.ulCustomBits=GAM_C_CustBitNoAI;
    assert(distance()==MTH_C_InfinitPlus);
    gate.st.ulCustomBits=0; /* only the native unlock clears NoAI */
    assert(distance()==0);
    setup(0);
    positions[0].x=0;
    active=2;
    assert(distance()==MTH_C_InfinitPlus); /* retained, in-range template */
    positions[1]=(MTH3D_tdstVector){0,3,4};
    assert(distance()==MTH_C_InfinitPlus); /* exact threshold, XYZ */
    positions[1].z=NAN;
    assert(distance()==MTH_C_InfinitPlus);
    positions[1].z=1;
    assert(!oso_direct_distance(&camera,&camera,heroes,entry+4,&d));
    assert(!oso_direct_distance(&gate,&gate,heroes,entry+3,&d));
    assert(oso_direct_ref(&camera,entry+11,&heroes->obj)==&heroes->obj);
    assert(oso_direct_request(&camera,NULL,1,"other"));
#define REJECT(change) do { setup(0); positions[1].x=0; change; \
    assert(distance()==MTH_C_InfinitPlus && !ask()); } while (0)
    REJECT(active=0);
    REJECT(dead=2);
    REJECT(terminal=2);
    REJECT(combat=1);
    REJECT(fresh=2);
    REJECT(heroes[1].st.ucHitPoints=0);
    REJECT(heroes[1].st.ucMiscFlags=4);
    REJECT(heroes[1].st.ucMiscFlags=16);
    REJECT(heroes[1].st.h_SuperObject=heroes);
    REJECT(hero_mem[1].p_cDsgMemBuffer=vars[0]);
    REJECT(ray_fields[16].ulOffsetInDsgMem=516);
    REJECT(identities[1]=0);
    REJECT(connections[1]=0);
    REJECT(leases[1]=0);
    REJECT(g_stEngineStructure.g_hNextMainActor=&camera);
    REJECT(g_stEngineStructure.h_StdCamCaracter=NULL);
    REJECT(g_stEngineStructure.h_StdCamCaracter=&global);
    REJECT(camera.st.ucMiscFlags|=GAM_C_Always);
    REJECT(expected_map="Water_10");
    REJECT(host=0);
    REJECT(registered=0);
    REJECT(oso_world_preview.active=1);
    REJECT(duplicate=gate; global.hNextBrotherDyn=&duplicate);
    REJECT(personal="STH_teleport_I1");
    REJECT(gate.st.otObjectModelType++);
    REJECT(gate.st.ucMiscFlags|=GAM_C_Always);
    REJECT(gate.st.ulCustomBits=GAM_C_CustBitNoAI);
    REJECT(live[165]=1);
    REJECT(initial[165]=1);
    REJECT(live[161]=1);
    REJECT(live[164]=11);
    REJECT(live[162]++);
    REJECT(entry[3].ucDepth--);
    REJECT(entry[11].uParam.p_stEngObjValue=&camera.obj);
    REJECT(branch[9].uParam.pComport=behaviors+3);
    REJECT(save[6].uParam.p_stEngObjValue=&camera.obj);
    REJECT(request[1].uParam.szString="wrong");
    REJECT(ucIsInSchedule=1);
    REJECT(g_ucIsInMacro=1);
    REJECT(g_ucNRule=2);
#undef REJECT
    setup(0);
    oso_direct_reset();
    assert(!oso_direct_request(&gate,request+2,1,p->destination));
    client=1;
    edge(1,3);
    assert(!oso_direct_controller && oso_direct_request(&gate,request+2,1,p->destination));
    client=0;
    g_stEngineStructure.szLevelName="Water_10";
    edge(1,3);
    assert(!oso_direct_controller && !oso_direct_distance(&gate,&gate,heroes,entry+4,&d));
    assert(oso_direct_request(&gate,request+2,1,"water_20"));
}

static void interrupt(void)
{
    char same[]="seat_11";
    start(0);
    connections[1]++;
    assert(!oso_direct_step(&gate,branch)); /* same owner and actor lease after reconnect */
    start(0);
    assert(!oso_direct_step(&gate,branch+8)); /* no inherited mid-rule resume */
    start(0);
    active=1; positions[0].x=0;
    assert(!oso_direct_step(&gate,branch));
    active=3;
    assert(!oso_direct_step(&gate,branch) && !ask());
    start(0);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(!oso_direct_step(&gate,branch));
    start(0);
    assert(oso_direct_step(&gate,branch));
    edge(5,2);
    assert(oso_direct_ref(&gate,save+4,&heroes->obj)==&heroes[1].obj);
    assert(oso_direct_ref(&gate,save+6,&heroes->obj)==&heroes[1].obj);
    assert(!oso_direct_hp(&gate,save+7,&heroes->obj,10) && !ask());
    start(3); dispatch(2);
    assert(!ask());
    start(3); dispatch(2);
    assert(oso_direct_unlock(&gate,request,&world_mind,42,982,1)==1);
    oso_direct_written(0);
    assert(!ask());
    start(3); dispatch(2);
    assert(oso_direct_unlock(&gate,request,&world_mind,42,982,1)==1);
    world_word|=1u<<22;
    oso_direct_written(1);
    leases[1]++;
    assert(!ask());
    start(3); dispatch(2);
    dead=2;
    assert(oso_direct_unlock(&gate,request,&world_mind,42,982,1)<0);
    start(0); dispatch(2);
    assert(!oso_direct_request(&gate,request+2,1,same) && !ask());
    start(0); dispatch(2);
    assert(!oso_direct_request(&gate,request+2,0,p->destination) && !ask());
    start(0); dispatch(2);
    assert(!oso_direct_request(&gate,request+1,1,p->destination) && !ask());
    start(0); dispatch(2);
    assert(!oso_direct_request(&camera,request+2,1,p->destination) && !ask());
    start(0); dispatch(2);
    positions[0].x=0; /* arrival of P1 cannot steal a live guest's commit */
    assert(ask());
#define INTERRUPT(change) do { start(0); dispatch(2); change; assert(!ask() && !ask()); } while (0)
    INTERRUPT(identities[1]++);
    INTERRUPT(leases[1]+=UINT64_C(0x100000000));
    INTERRUPT(connections[1]++);
    INTERRUPT(active=13);
    INTERRUPT(bound[1]=heroes+2);
    INTERRUPT(hero_mem[1].p_cDsgMemBuffer=vars[2]);
    INTERRUPT(gate.st.ulCustomBits=0);
    INTERRUPT(dead=2);
    INTERRUPT(terminal=2);
    INTERRUPT(heroes[1].st.ucHitPoints=0);
    INTERRUPT(heroes[1].st.ucSaveHitPoints=1);
    INTERRUPT(positions[1].x=5);
    INTERRUPT(live[165]=1);
    INTERRUPT(gate.st.ulCustomBits|=GAM_C_CustBitNoAI);
    INTERRUPT(g_stEngineStructure.ucPreviousLevel++);
    INTERRUPT(g_stEngineStructure.ucExitIdToQuitPrevLevel=0);
    INTERRUPT(g_stEngineStructure.stEngineTimer.ulTrameNumber++);
    INTERRUPT(g_ucNRule++);
    INTERRUPT(gp_stDynamicWorld=NULL);
    INTERRUPT(paused=1);
    INTERRUPT(oso_direct_reset());
#undef INTERRUPT
}

int main(void)
{
    success();
    reject_entry();
    interrupt();
    puts("PASS direct teleport interpreter fixture");
    return 0;
}
