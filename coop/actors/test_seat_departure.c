/* Isolated native boundary fixture. The engine supplies collisions, edges,
 * link state and floor samples. No live trace or ride success is assumed. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "oso_seats.h"
#ifndef _WIN32
#define __cdecl
#endif

typedef int ACP_tdxBool;
typedef struct { char level[16]; long actor,family,model; int reflex; unsigned from,to; } OsoRule;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; void *sector; unsigned long tick; unsigned hp; } OsoStand;
typedef struct AI_tdstNodeInterpret AI_tdstNodeInterpret;
typedef struct { unsigned bit; long lState; float xAnalogicValue; } IPT_tdstEntryElement;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Tree;
typedef struct { Tree *p_stInitTree; } AI_tdstMacro;
typedef struct { Tree *p_stRules; unsigned ucNbRules; } AI_tdstComport;
struct AI_tdstNodeInterpret {
    int eType,ucDepth;
    union { long lValue; AI_tdstComport *pComport; AI_tdstMacro *p_stMacro; void *p_stEngObjValue; } uParam;
    struct { IPT_tdstEntryElement *hInputAction; int eProcedureId; } uId;
};
typedef struct { unsigned ulNbComport; AI_tdstComport *p_stComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ulSize,ucNbDsgVar; AI_tdstDsgVarInfo *p_stDsgVarInfo; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer,*p_cDsgMemBufferInit; } AI_tdstDsgMem;
typedef struct { AI_tdstIntelligence *p_stIntelligence,*p_stReflex; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; struct Std_ *h_StandardGame; void *h_Cineinfo; } tdstEngineObject;
typedef struct { void *platform; int locked,swimming,hanging; } DNM_tdstDynamics;
typedef struct Std_ {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned char ucMiscFlags,ucHitPoints,ucHitPointsMax;
    void *h_SuperObject;
    unsigned long ulCustomBits;
    unsigned char ucSaveHitPoints;
} Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct Actor {
    struct Actor *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    void *hGlobalMatrix;
    Std st;
    tdstEngineObject obj;
    tdstEngineObject *linked;
    unsigned long ulTypeOfLinkedObject;
    DNM_tdstDynamics dyn;
    int busy,terminal,superimposed;
    MTH3D_tdstVector pos;
} HIE_tdstSuperObject;
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNoAI=65536, C_AlwaysObjectType=65536 };
static HIE_tdstSuperObject world,ray,camera,global,chair,support,other,guest[4],*gp_stDynamicWorld;
static HIE_tdstSuperObject checkpoint;
static int placements;
void oso_cp_placement(void *p,void *target)
{
    assert(p==&ray && target==&checkpoint);
    ++placements;
}
static struct {
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor,*h_StdCamCaracter;
    int xDemoMode;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
    int eEngineMode,ucPreviousLevel,ucExitIdToQuitPrevLevel;
    const char *szNextLevelName;
} g_stEngineStructure;
#define HIE_fn_hGetSuperObjectObject(p) ((p)->linked)
#define HIE_fn_SO_bIsSuperimposed(p) ((p)->superimposed)
#define DNM_M_bDynamicsIsComplexSize(d) (1)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->platform)
#define DNM_M_bDynamicsIsLockPlatform(d) ((d)->locked)
#define DNM_M_bDynamicsIsSwim(d) ((d)->swimming)
#define DNM_M_bDynamicsIsHanging(d) ((d)->hanging)
#define POS_fn_p_stGetTranslationVector(p) ((MTH3D_tdstVector *)(p))
static int host,oso_visit_started,oso_cut,oso_outer,oso_entry_actor,oso_final_group;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,ucIsInSchedule,g_ucIsInMacro,g_ucNRule;
static int paused,ground,failed,restored;
static struct { int active; } oso_world_preview;
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned roster,deaths,combat,fresh,hits,probes[4],drops[4];
static unsigned long owner[4],connection[4];
static void *SECT_hFatherSector=&world,*resolved;
static OsoSeats seats;
static OsoSeatFrame frame;
static int oso_director_host(void) { return host; }
static int oso_director_map_equal(const char *a,const char *b) { return !strcmp(a,b); }
static int oso_scene_active(void) { return oso_cut; }
static int oso_control_sequence(void) { return oso_entry_actor; }
static int oso_life_wiped(void) { return roster && (roster&deaths)==roster; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_combat_roster(void) { return combat; }
static IPT_tdstEntryElement entries[12];
static struct { IPT_tdstEntryElement *d_stEntryElementArray; unsigned ulNumberOfEntryElement; } IPT_g_hInputStructure={entries,12};
static unsigned oso_bound_key(IPT_tdstEntryElement *p) { return p->bit; }
AI_tdstNodeInterpret *g_p_stTreeMacro;
static unsigned oso_fresh_clones(void) { return fresh; }
static int oso_reconnecting(void) { return 0; }
static int oso_party_paused(void) { return paused; }
static int oso_world_required(void) { return 1; }
static unsigned long oso_owner_id(unsigned i) { return owner[i]; }
static unsigned long oso_direct_connection(unsigned seat) { return connection[seat-1]; }
static int oso_hero_terminal(HIE_tdstSuperObject *p) { return p->terminal; }
static Std *oso_std(HIE_tdstSuperObject *p)
{
    return p && p->ulTypeOfLinkedObject==2 && p->linked ? p->linked->h_StandardGame : NULL;
}
static HIE_tdstSuperObject *oso_credit_world(void) { return &global; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(int n)
{
    return n==18 ? "VIM_YLT_SiegeRusse_I2" : "VIM_BNT_SupportDuSiege_I1";
}
static int oso_comport_id(AI_tdstScriptAI *table,void *value,unsigned long *id)
{
    for (unsigned i=0;i<table->ulNbComport;i++)
        if (table->p_stComport+i==value) { *id=i+1; return 1; }
    return 0;
}
static int oso_reflex(HIE_tdstSuperObject *p,unsigned id)
{
    AI_tdstIntelligence *r=p->obj.h_Brain->p_stMind->p_stReflex;
    return r->p_stCurrentComport==(*r->p_p_stScriptAI)->p_stComport+id-1;
}
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *p) { return &p->dyn; }
static int oso_rider_linked(DNM_tdstDynamics *d) { return d->locked || d->platform; }
static int oso_has_interaction(HIE_tdstSuperObject *p) { return p->busy; }
static int oso_life_floor(HIE_tdstSuperObject *p,OsoStand *out)
{
    *out=(OsoStand){p->pos,&world,g_stEngineStructure.stEngineTimer.ulTrameNumber-1,p->st.ucHitPoints};
    return ground && p->hFatherDyn==&world && !p->busy;
}
static void *SECT_fn_hResearchInWhatSectorIAm(void *root,MTH3D_tdstVector *pos)
{
    assert(root==&world && pos->xZ==ray.pos.xZ);
    return resolved;
}
static double oso_cp_distance(MTH3D_tdstVector a,MTH3D_tdstVector b)
{
    double x=a.xX-b.xX,y=a.xY-b.xY,z=a.xZ-b.xZ;
    return x*x+y*y+z*z;
}
static HIE_tdstSuperObject *oso_player_actor(unsigned seat)
{
    return roster&oso_seat_bit(seat) ? oso_seat_actor(&seats,seat) : NULL;
}
static uint64_t oso_actor_generation(unsigned seat)
{
    return oso_player_actor(seat) ? seats.slot[seat-1].lease : 0;
}
static unsigned oso_campaign_live(unsigned active)
{
    unsigned live=roster&combat&~deaths;
    for (unsigned i=0;i<4;i++) {
        HIE_tdstSuperObject *p=oso_player_actor(i+1);
        if (!p || p->terminal || !p->st.ucHitPoints || !p->hGlobalMatrix ||
            (p->st.ucMiscFlags&GAM_C_DesactivateAtAll) ||
            (active && !(p->st.ucMiscFlags&GAM_C_Active))) live&=~(1u<<i);
    }
    return live;
}
ACP_tdxBool fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(
    HIE_tdstSuperObject *so,unsigned char kind,unsigned char channel,HIE_tdstSuperObject *p)
{
    assert(so==&chair && !kind && channel==1);
    for (unsigned i=1;i<4;i++) if (p==guest+i) {
        ++probes[i];
        return !!(hits&(1u<<i));
    }
    assert(0);
    return 0;
}
#include "oso_chair_arrival.h"
#if defined(_WIN64) && !defined(WIN64)
#define WIN64 1
#endif
/* State left by the direct interpreter (covered by test_direct_teleport). */
#define OSO_DEATH_HEALTH 1
#define GAM_C_uwProcedureRumble 514
enum { E_EM_ModeChangeLevel=2 };
static int oso_seat(void) { return !host; }
static unsigned long oso_cp_previous;
static int oso_direct_profiles[6];
static void *oso_direct_controller;
typedef struct {
    int *profile;
    unsigned stage,resumed,saved,refs,seat,hp;
    unsigned long frame,owner,connection;
    uint64_t lease;
    HIE_tdstSuperObject *root,*primary,*hero,*controller;
    Std *standard;
    tdstEngineObject *recipient;
    AI_tdstIntelligence *ai;
} OsoDirectPin;
static OsoDirectPin oso_direct;
#include "oso_seat_departure.h"
#undef OSO_DEATH_HEALTH
#undef GAM_C_uwProcedureRumble

unsigned long GAM_PC_g_ulNbFixObject;
OsoDepartureFixAddress GAM_PC_g_a_ulFixObject[21];
static AI_tdstComport c[5],b[3],intel[46],reflex[16];
static AI_tdstScriptAI tables[]={{5,c},{3,b},{46,intel},{16,reflex}},*scripts[4];
static AI_tdstIntelligence ai[4];
static AI_tdstDsgVarInfo fields[17]={{0}};
static AI_tdstDsgVar vars={102,17,fields},*model=&vars;
static char current[102],initial[102];
static AI_tdstDsgMem mem={&model,current,initial};
static AI_tdstMind minds[]={{ai,NULL,&mem},{ai+1},{ai+2,ai+3}};
static Brain brains[]={{minds},{minds+1},{minds+2}};
static AI_tdstMind clones[4];
static Brain clone_brains[4];
static AI_tdstIntelligence clone_ai[4][2];
static AI_tdstNodeInterpret gate[127],mount[47],stop[20],launch[48],signal[70],run[131],release[28];
static Tree rules[]={{NULL},{gate},{stop},{launch},{mount},{signal},{run},{release}};
static AI_tdstMacro macro={rules+7};
static AI_tdstNodeInterpret pilot[50],bank[135],hit[10],damage[45],terminal[140],death[49];
static Tree c2[8]={{stop},{hit}},b2[4]={{run},{NULL},{bank}},r26={pilot},r22={terminal};
static Tree dmg={damage},end={death};
static AI_tdstMacro crash_macro={&dmg},death_macro={&end};
static OsoInputAge inputs[4];
static void *refs[]={NULL,&ray.obj,&camera.obj,&global.obj,reflex+13,intel+9,&macro};

static void span(AI_tdstNodeInterpret *n,AI_tdstComport *table,const OsoDepartureNode *p,unsigned count)
{
    for (;count;--count,++n,++p) {
        n->eType=p->type; n->ucDepth=p->depth;
        if (p->arg<0) n->uParam.p_stEngObjValue=refs[-p->arg];
        else if (p->type==28) n->uParam.pComport=table+p->arg-1;
        else n->uParam.lValue=p->arg;
    }
}
static void profile(void)
{
    HIE_tdstSuperObject *so=&support;
    for (int i=0;i<4;i++) {
        scripts[i]=tables+i;
        ai[i]=(AI_tdstIntelligence){scripts+i,tables[i].p_stComport};
    }
    ai[2].p_stCurrentComport=intel+1;
    ai[3].p_stCurrentComport=reflex+3;
    fields[3]=(AI_tdstDsgVarInfo){101,0,0};
    fields[8]=(AI_tdstDsgVarInfo){24,9,0};
    memcpy(current+24,&so,sizeof so);
    current[101]=0;
    memcpy(initial,current,sizeof initial);
    c[0]=(AI_tdstComport){rules,2}; c[1]=(AI_tdstComport){c2,8};
    c[2]=(AI_tdstComport){rules+3,1}; c[3]=(AI_tdstComport){rules+4,1}; c[4].ucNbRules=1;
    b[0]=(AI_tdstComport){rules+5,1}; b[1]=(AI_tdstComport){b2,4};
    intel[25]=(AI_tdstComport){&r26,1}; intel[21]=(AI_tdstComport){&r22,1};
    entries[11].bit=32;
    pilot[2].eType=14; pilot[2].ucDepth=3; pilot[2].uId.hInputAction=entries+11;
    hit[8].eType=39; hit[8].ucDepth=2; hit[8].uParam.p_stMacro=&crash_macro;
    hit[9].eType=damage[44].eType=8;
    terminal[32].eType=39; terminal[32].ucDepth=3; terminal[32].uParam.p_stMacro=&death_macro;
    g_p_stTreeMacro=NULL;
    memset(inputs,0,sizeof inputs);
    span(pilot+1,c,(OsoDepartureNode[]){{1,2,45}},1);
    span(pilot+35,c,(OsoDepartureNode[]){{2,1,24},{23,2,-2},{4,2,346}},3);
    span(bank+86,b,(OsoDepartureNode[]){{9,3,12}},1);
    span(bank+93,b,(OsoDepartureNode[]){{9,6,12}},1);
    span(hit,c,(OsoDepartureNode[]){{0,1,1},{1,2,29},{0,1,8},{2,2,24},
        {23,3,-1},{4,3,232},{12,4,255},{12,4,52}},8);
    span(damage,c,(OsoDepartureNode[]){{2,1,24},{23,2,-1},{4,2,302}},3);
    span(damage+39,b,(OsoDepartureNode[]){{4,1,67},{11,2,8},{28,2,3}},3);
    span(damage+42,c,(OsoDepartureNode[]){{4,1,69},{28,2,5}},2);
    span(death,c,(OsoDepartureNode[]){{0,1,0},{3,2,43},{0,3,11},{0,1,8},{0,2,0},
        {1,3,49},{2,4,12},{23,5,-3},{11,5,29},{0,2,8},{4,3,92},{2,4,12},
        {23,5,-3},{11,5,29},{0,4,13},{0,2,9},{4,3,79},{0,1,9}},18);
#define SPAN(at,t,k) span(at,t,oso_departure_##k,sizeof oso_departure_##k/sizeof(OsoDepartureNode))
    SPAN(gate+33,c,gate); SPAN(gate+88,c,progress); SPAN(gate+124,c,start);
    SPAN(mount+10,c,mount); SPAN(mount+39,c,go); SPAN(stop,c,stop); SPAN(stop+17,c,launch);
    SPAN(launch+5,c,eject); SPAN(launch+37,c,release); SPAN(release,c,unlink);
    SPAN(signal,b,signal); SPAN(signal+63,b,run); SPAN(run+106,b,end); SPAN(run+119,b,finish);
#undef SPAN
    g_p_stIntelligence=ai;
    g_ucNRule=2; g_ucIsInMacro=ucIsInSchedule=0;
}
static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    HIE_tdstSuperObject *p=guest+seat-1;
    assert(ctx==&ray && lease);
    if (failed==(int)seat) return NULL;
    *p=ray;
    p->linked=&p->obj; p->obj.h_StandardGame=&p->st;
    p->hFirstElementDyn=NULL;
    p->hGlobalMatrix=&p->pos;
    clone_ai[seat-1][0]=ai[2];
    clone_ai[seat-1][1]=ai[3];
    clones[seat-1]=(AI_tdstMind){clone_ai[seat-1],clone_ai[seat-1]+1,NULL};
    clone_brains[seat-1].p_stMind=clones+seat-1;
    p->obj.h_Brain=clone_brains+seat-1;
    p->st.h_SuperObject=p;
    p->st.otObjectPersonalType=C_AlwaysObjectType+seat;
    p->st.ucMiscFlags|=GAM_C_Always;
    p->hFatherDyn=&world;
    fresh|=oso_seat_bit(seat);
    return p;
}
static void drop(void *ctx,unsigned seat,void *p)
{
    assert(ctx==&ray && p==guest+seat-1);
    drops[seat-1]++;
}
static unsigned tick(void)
{
    unsigned mask;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    frame.tick=seats.tick+1;
    frame.ready=frame.occupied=roster|1u;
    frame.dead=frame.occupied&deaths;
    for (unsigned i=0;i<4;i++) {
        frame.keys[i]=inputs[i].seen ? inputs[i].raw : 1;
        if (!(frame.occupied&(1u<<i))) frame.lease[i]=0;
        else if (!frame.lease[i]) frame.lease[i]=i+1;
    }
    fresh=0;
    mask=oso_departure_prepare(&seats,&frame);
    frame.ready&=~mask;
    assert(oso_seats_apply(&seats,&frame)==(failed ? -2 : 1));
    if (!failed) oso_departure_inputs(&frame,inputs);
    for (unsigned i=1;i<4;i++) {
        OsoSeat *p=seats.slot+i;
        if (p->actor && p->restore_hp && restored) {
            guest[i].st.ucHitPoints=p->restore_hp;
            guest[i].st.ucHitPointsMax=p->restore_max;
            p->restore_hp=p->restore_max=0;
        }
    }
    oso_departure_applied();
    return mask;
}
static void actor(HIE_tdstSuperObject *p,int uid,int family,int model_id,Brain *brain)
{
    *p=(HIE_tdstSuperObject){0};
    p->ulTypeOfLinkedObject=2; p->linked=&p->obj; p->obj.h_StandardGame=&p->st;
    p->hFatherDyn=&world; p->hGlobalMatrix=p; p->obj.h_Brain=brain;
    p->st=(Std){uid-1,family,model_id,GAM_C_Active,12,30,p,0};
    p->hNextBrotherDyn=world.hFirstElementDyn;
    world.hFirstElementDyn=p;
}
static void start(void)
{
    OsoSeatOps ops={&ray,spawn,drop};
    oso_seats_close(&seats);
    oso_departure_close();
    oso_departure_trace=tmpfile();
    assert(oso_departure_trace);
    oso_departure_misses=tmpfile();
    assert(oso_departure_misses);
    profile();
    gp_stDynamicWorld=resolved=&world; world.hFirstElementDyn=NULL;
    actor(&ray,1,0,0,brains+2); actor(&camera,2,1,1,NULL);
    /* A valid fixed camera need not appear in the root sibling scan. */
    world.hFirstElementDyn=camera.hNextBrotherDyn; camera.hNextBrotherDyn=NULL;
    ray.hFirstElementDyn=&camera; camera.hFatherDyn=&ray;
    camera.st.ucMiscFlags=10; camera.obj.h_Cineinfo=&camera;
    g_stEngineStructure.h_StdCamCaracter=&camera;
    GAM_PC_g_ulNbFixObject=10;
    GAM_PC_g_a_ulFixObject[1]=(uintptr_t)&camera.obj;
    actor(&global,3,2,2,NULL);
    actor(&checkpoint,41,26,32,NULL); placements=0;
    actor(&chair,19,13,18,brains); actor(&support,20,13,19,brains+1);
    g_stEngineStructure.szLevelName="Seat_10";
    g_stEngineStructure.g_hMainActor=&ray;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=100;
    host=oso_visit_started=restored=1;
    failed=paused=ground=deaths=oso_cut=0;
    roster=combat=15; hits=2;
    for (unsigned i=0;i<4;i++) {
        probes[i]=drops[i]=0; owner[i]=i+1; connection[i]=i+10;
    }
    assert(oso_seats_open(&seats,ops,&ray,1,1,1,1));
    frame=(OsoSeatFrame){.session=1,.revision=1};
    assert(!tick() && !tick());
}
static int receipt(const char *tag)
{
    char line[256];
    int found=0;
    rewind(oso_departure_trace);
    while (fgets(line,sizeof line,oso_departure_trace)) if (strstr(line,tag)) found++;
    fseek(oso_departure_trace,0,SEEK_END);
    return found;
}
static int contact(void) { return oso_departure_contact(&chair,&chair,&ray,1,gate+40); }
static void miss(const char *text)
{
    char row[600];
    assert(!receipt("SEAT10"));
    rewind(oso_departure_misses);
    assert(fgets(row,sizeof row,oso_departure_misses) && strstr(row,text));
    fseek(oso_departure_misses,0,SEEK_END);
}
static void replace_camera(int new_wrapper)
{
    actor(&other,2,1,1,NULL);
    other.obj.h_Cineinfo=&other;
    if (new_wrapper) g_stEngineStructure.h_StdCamCaracter=&other;
    else {
        camera.linked=&other.obj;
        other.obj.h_StandardGame=&camera.st;
    }
    GAM_PC_g_a_ulFixObject[1]=(uintptr_t)&other.obj;
    gate[50].uParam.p_stEngObjValue=gate[55].uParam.p_stEngObjValue=
        release[4].uParam.p_stEngObjValue=&other.obj;
}
static void camera_identity(void)
{
    start();
    assert(!oso_departure_find(2) && contact() && probes[1]==1);
    assert(oso_departure.camera==&camera && oso_departure.camera_object==&camera.obj);
    assert(!tick() && oso_departure_step(&chair,gate+43) && probes[1]==2 && receipt("COMMIT")==1);
#define NO_CAMERA(change,reason) do { start(); change; \
    assert(!contact() && !probes[1] && !probes[2] && !probes[3]); miss(reason); } while (0)
    NO_CAMERA(g_stEngineStructure.h_StdCamCaracter=NULL,"guard: !camera");
    NO_CAMERA(camera.ulTypeOfLinkedObject=0,"camera_std");
    NO_CAMERA(camera.linked=NULL,"camera_std");
    NO_CAMERA(camera.obj.h_StandardGame=NULL,"camera_std");
    NO_CAMERA(camera.st.h_SuperObject=&ray,"camera_std");
    NO_CAMERA(camera.st.otObjectPersonalType=2,"otObjectPersonalType");
    NO_CAMERA(camera.st.otObjectFamilyType=2,"otObjectFamilyType");
    NO_CAMERA(camera.st.otObjectModelType=2,"otObjectModelType");
    NO_CAMERA(camera.st.ucMiscFlags|=GAM_C_Always,"GAM_C_Always");
    NO_CAMERA(camera.obj.h_Cineinfo=NULL,"h_Cineinfo");
    NO_CAMERA(GAM_PC_g_ulNbFixObject=1,"NbFixObject");
    NO_CAMERA(GAM_PC_g_a_ulFixObject[1]=(uintptr_t)&ray.obj,"a_ulFixObject");
    NO_CAMERA(gate[50].uParam.p_stEngObjValue=&camera,"span gate");
    NO_CAMERA(gate[55].uParam.p_stEngObjValue=&guest[1].obj,"span gate");
    NO_CAMERA(release[4].uParam.p_stEngObjValue=NULL,"span unlink");
    /* Matching type, back-link, engine handle and all three literals, but not Fix slot 1. */
    NO_CAMERA((replace_camera(1),GAM_PC_g_a_ulFixObject[1]=(uintptr_t)&camera.obj),"a_ulFixObject");
#undef NO_CAMERA
}
static void reasons(void)
{
    start(); oso_departure_reset();
    assert(!contact() && !probes[1]); miss("MISS19 102 0 unprepared");
    start(); ray.dyn.locked=1;
    assert(!contact() && !probes[1]); miss("!oso_departure_free(s->ray): !oso_rider_linked(dyn)");
    start(); chair.st.ulCustomBits=GAM_C_CustBitNoAI;
    assert(!contact() && !probes[1]); miss("!oso_departure_fixed(s->chair,19,13,18):");
    start(); memset(initial+24,0,sizeof(void *));
    assert(!contact() && !probes[1]); miss("initial DSG8");
    start(); signal[2].uParam.lValue=29;
    assert(!contact() && !probes[1]); miss("span signal");
    start(); guest[1].busy=1;
    assert(!contact() && !probes[1] && probes[2]==1); miss("MISS19 102 2 !oso_departure_free(so): !oso_has_interaction(so)");
    start(); hits=0;
    assert(!contact() && probes[1]==1 && probes[2]==1 && probes[3]==1);
    miss("MISS19 102 2 native-miss");
    start(); hits=14; connection[1]=0;
    assert(!contact() && probes[1]==1 && !probes[2]); miss("MISS19 102 2 native-hit-unbound");
    start(); assert(contact() && receipt("CONTACT")==1 && ftell(oso_departure_misses)==0);
}
static void change(HIE_tdstSuperObject *actor,int slot,unsigned to)
{
    void *old=ai[slot].p_stCurrentComport;
    ai[slot].p_stCurrentComport=tables[slot].p_stComport+to-1;
    oso_departure_change(actor,slot==3,ai+slot,old);
}
static void board(unsigned i)
{
    start();
    hits=1u<<i;
    assert(contact() && oso_departure_site==gate+43);
    assert(oso_departure_step(&chair,gate+41) && !tick());
    assert(oso_departure_step(&chair,gate+43) && probes[i]==2);
    assert(!support.st.ulCustomBits && ray.hFatherDyn==&world);
    support.st.ulCustomBits|=1ul<<27;
    ray.dyn.platform=ray.hFatherDyn=&chair; ray.dyn.locked=1;
    change(&ray,3,14); change(&ray,2,10); change(&ray,2,11); change(&ray,3,2);
    assert(tick()==14 && oso_departure_staged(guest+1) && !oso_departure_staged(&ray));
    assert(!seats.slot[1].current && guest[1].hFatherDyn==&world && !guest[1].dyn.platform);
}
static void begin(void) { board(1); }
static void launch_ride(void)
{
    change(&chair,0,4); change(&ray,3,14); change(&ray,2,10);
    support.st.ulCustomBits|=1ul<<28;
    change(&chair,0,2); change(&ray,2,26); change(&ray,3,12); change(&support,1,2);
}
static void moving(void) { begin(); launch_ride(); }
static void finish_ride(void)
{
    for (int i=0;i<45;i++) assert(tick()==14);
    support.st.ulCustomBits|=1ul<<30;
    change(&support,1,3); change(&chair,0,3);
    assert(tick()==14 && !drops[1] && !receipt("HANDBACK"));
}
static void ride(void) { moving(); finish_ride(); }
static void landing(void)
{
    change(&ray,2,10); change(&ray,3,14);
    ray.hFatherDyn=&world; ray.dyn=(DNM_tdstDynamics){0};
    g_ucNRule=g_ucIsInMacro=1;
    assert(oso_departure_step(&chair,release+3));
    g_ucIsInMacro=0;
    change(&ray,2,4); change(&ray,3,5); change(&ray,2,27);
    assert(tick()==14);
    change(&ray,2,3); change(&ray,3,3);
    assert(tick()==14);
    change(&ray,2,41); change(&ray,3,1); change(&ray,2,2); change(&ray,3,4);
    ray.pos=(MTH3D_tdstVector){100,200,300};
    ground=1;
    guest[1].st.ucHitPoints=7; guest[1].st.ucHitPointsMax=22;
    for (int i=0;i<11;i++) assert(tick()==14 && !drops[1]);
}
static void land(void) { ride(); landing(); }
static void reject(void)
{
    start(); hits=0; assert(!contact() && probes[1]==1); /* coincident, no collision */
    start(); assert(!oso_departure_contact(&chair,&chair,&ray,2,gate+40));
    assert(!oso_departure_contact(&chair,&chair,&ray,1,gate+41));
    assert(!oso_departure_contact(&chair,&support,&ray,1,gate+40));
    assert(!oso_departure_contact(&chair,&chair,&guest[1],1,gate+40));
    start(); host=0; assert(!contact());
    start(); g_stEngineStructure.szLevelName="Seat_11"; assert(!contact());
    start(); g_ucNRule=1; assert(!contact());
    start(); g_ucIsInMacro=1; assert(!contact());
    start(); ucIsInSchedule=1; assert(!contact());
    start(); current[101]=1; assert(!contact());
    start(); initial[101]=1; assert(!contact());
    start(); memset(current+24,0,sizeof(void *)); assert(!contact());
    start(); gate[59].uParam.p_stEngObjValue=&guest[1].obj; assert(!contact());
    start(); signal[2].uParam.lValue=29; assert(!contact());
    start(); release[2].uParam.lValue=301; assert(!contact());
    start(); actor(&other,20,13,19,brains+1); assert(!contact());
    start(); ray.dyn.locked=1; assert(!contact());
    start(); connection[1]=0; assert(!contact());
    start(); owner[1]=0; assert(!contact());
    start(); guest[1].obj.h_Brain=ray.obj.h_Brain; assert(!contact());
    start(); clone_ai[1][1].p_stCurrentComport=NULL; assert(!contact());
    start(); clone_ai[1][1].p_stCurrentComport=reflex+13; assert(!contact());
    start(); fresh=2; assert(!contact());
    start(); g_stEngineStructure.stEngineTimer.ulTrameNumber++; assert(!contact());
    start(); hits=14; deaths=2; assert(contact() && oso_departure.initiator==2 && !probes[1]);
    start(); hits=8; assert(contact() && oso_departure.initiator==3);
}
static void wait_loss(void)
{
#define VETO(change) do { start(); assert(contact()); change; tick(); \
    unsigned long before=support.st.ulCustomBits; \
    assert(!oso_departure_step(&chair,gate+43) && !oso_departure_site && support.st.ulCustomBits==before); \
    assert(receipt("VETO")==1 && !receipt("COMMIT")); } while(0)
    VETO(hits=4); /* another guest enters while the original leaves */
    VETO(roster=13); VETO(combat=13); VETO(deaths=2); VETO(guest[1].terminal=1);
    VETO(guest[1].st.ucHitPoints=0); VETO(guest[1].st.ucMiscFlags=GAM_C_Always);
    VETO(guest[1].busy=1); VETO(guest[1].dyn.hanging=1); VETO(guest[1].dyn.platform=&other);
    VETO(frame.lease[1]+=100); VETO(owner[1]+=10); VETO(connection[1]++);
    VETO(paused=1); VETO(oso_cut=1); VETO(gp_stDynamicWorld=&other);
    VETO(gate[46].uParam.lValue=29); VETO(support.st.ulCustomBits=1ul<<27);
    VETO(camera.obj.h_Cineinfo=NULL); VETO(GAM_PC_g_a_ulFixObject[1]=0);
    VETO(gate[55].uParam.p_stEngObjValue=NULL); VETO(release[4].uParam.p_stEngObjValue=&ray.obj);
    VETO(replace_camera(0)); VETO(replace_camera(1)); /* coordinated rewrites during FrozenWait */
    VETO(ray.terminal=1); VETO(tick());
#undef VETO
    start(); assert(contact()); hits=0; tick(); assert(!oso_departure_step(&chair,gate+43));
    assert(probes[1]==2);
    hits=2; assert(!tick() && contact()); /* genuine new attempt */
}
static void sample(unsigned seq,unsigned keys,unsigned age)
{
    inputs[1]=(OsoInputAge){seq,connection[1],age,1,1,1,keys,0};
    assert(tick()==14 && !seats.slot[1].current && !seats.slot[2].current && !seats.slot[3].current);
}
static void route(void *actor,unsigned who,unsigned keys,unsigned edge,unsigned reset)
{
    unsigned k=0,e=0,r=0;
    assert(oso_departure_route(actor,&k,&e,&r)==who && k==keys && e==edge && r==reset);
}
static void controls(void)
{
    begin(); route(&ray,0,0,0,0);
    moving();
    sample(10,36,0); route(&ray,0,0,0,0); /* left+shot held over boarding */
    sample(11,0,0); route(&ray,0,0,0,0); route(&support,0,0,0,0);
    sample(12,4|32|64|1,0);
    route(&ray,2,36,1,1); route(&ray,2,36,0,0);
    route(&support,2,0,0,0); route(&chair,0,0,0,0); route(guest+1,0,0,0,0);
    sample(12,4|32|64|1,1); route(&ray,2,36,0,0);
    sample(13,8,0); route(&ray,2,8,0,0);
    sample(14,32,0); route(&ray,2,32,1,0);
    sample(14,32,15); route(&ray,1,0,0,1); route(&support,1,0,0,1);
    sample(15,8,0); route(&ray,1,0,0,1);
    sample(16,0,0); sample(17,4,0); route(&ray,2,4,0,1);
    sample(17,8,0); route(&ray,1,0,0,1); /* same sequence, different keys */
    sample(16,0,0); sample(18,8,0); route(&ray,1,0,0,1);
    sample(19,0,0); inputs[1].generation++; assert(tick()==14); route(&ray,1,0,0,1);
    sample(20,0,0); sample(21,8,0);
    bank[93].uParam.lValue=13; route(&support,1,0,0,1);
    bank[93].uParam.lValue=12; sample(22,0,0); sample(23,8,0);
    entries[11].bit=16; route(&ray,1,0,0,1);
    entries[11].bit=32; sample(24,0,0); sample(25,4,0);
    connection[1]++; route(&ray,1,0,0,1);
    assert(!tick() && !receipt("HANDBACK"));
    moving(); sample(1,0,0); sample(2,32,0);
    ray.dyn.locked=0; route(&ray,1,0,0,1); assert(!tick());
    moving(); sample(1,0,0); sample(2,8,0);
    oso_departure.applied--; route(&ray,1,0,0,1);
    moving(); sample(1,0,0); sample(2,8,0);
    inputs[1].sampled=0; assert(tick()==14); route(&ray,1,0,0,1);
    sample(3,8,0); route(&ray,1,0,0,1);
    sample(4,0,0); sample(5,8,0); route(&ray,2,8,0,1);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber; route(&support,1,0,0,1);
    moving(); sample(1,0,0); sample(2,8,0);
    seats.slot[1].lease++; route(&ray,1,0,0,1);
    moving(); sample(1,0,0); sample(2,8,0);
    deaths=2; route(&support,1,0,0,1);
    for (unsigned i=2;i<4;i++) {
        board(i); launch_ride();
        inputs[i]=(OsoInputAge){1,connection[i],0,1,1,1,0,0};
        sample(1,36,0);
        inputs[i].seq=2; inputs[i].raw=8;
        sample(2,36,0); route(&ray,i+1,8,0,1);
        owner[i]++; route(&support,1,0,0,1);
    }
    moving(); sample(1,0,0); connection[0]++; route(&ray,1,0,0,1);
    moving(); sample(1,0,0);
    for (unsigned j=2;j<=4000;j++) sample(j,0,0);
    route(&ray,0,0,0,0); route(&support,0,0,0,0);
    sample(4001,8,0); route(&ray,2,8,0,1);
    sample(4002,0,0); route(&ray,2,0,0,0);
    g_stEngineStructure.stEngineTimer.ulTrameNumber=oso_departure.frame+10800;
    assert(!tick() && !drops[1] && !receipt("HANDBACK") && receipt("CANCEL"));
    moving(); sample(1,0,0); sample(2,8,0); route(&ray,2,8,0,1);
    finish_ride(); route(&ray,0,0,0,0); route(&support,0,0,0,0);
    landing(); route(&ray,0,0,0,0); assert(!tick() && receipt("HANDBACK"));
    assert(oso_seat_key(&seats,2,8)==1 && guest[1].st.ucHitPoints==7);
}
static void collision_rule(unsigned rule)
{
    ray.hFatherDyn=&world; ray.dyn=(DNM_tdstDynamics){0};
    g_p_stTreeMacro=hit+8; g_ucIsInMacro=1; g_ucNRule=rule; g_p_stIntelligence=ai;
    change(&support,1,3); change(&chair,0,5);
    g_ucIsInMacro=0;
}
static void collide(void) { collision_rule(2); }

static AI_tdstNodeInterpret r12[9],reaction[17],i15[699];
static Tree hurt_rules[]={{r12},{reaction},{i15}};
static AI_tdstMacro hurt_macro={hurt_rules+1};
static void hurt_setup(void)
{
    moving(); sample(1,0,0); sample(2,8,0);
    reflex[11]=(AI_tdstComport){hurt_rules,1};
    intel[14]=(AI_tdstComport){hurt_rules+2,1};
    r12[7].eType=39; r12[7].ucDepth=1; r12[7].uParam.p_stMacro=&hurt_macro;
    span(reaction,intel,(OsoDepartureNode[]){
        {0,1,2},{1,2,66},{0,1,8},{0,2,1},{1,3,0},{11,4,78},{1,4,6},{3,5,205},
        {12,5,50},{0,2,8},{2,3,11},{11,4,78},{12,4,1},{4,3,71},{28,4,15}},15);
    span(reaction+15,reflex,(OsoDepartureNode[]){{28,4,14},{8,0,0}},2);
    span(i15+183,intel,(OsoDepartureNode[]){
        {0,1,0},{1,2,4},{11,3,9},{12,3,21},{0,1,8},{2,2,24},{11,3,60},{4,3,174},
        {12,4,28},{12,4,1},{0,2,0},{1,3,6},{11,4,68},{12,4,50},{0,2,8},
        {4,3,71},{28,4,26}},17);
    span(i15+200,reflex,(OsoDepartureNode[]){{28,4,12}},1);
    g_p_stIntelligence=ai+3; g_ucNRule=g_ucIsInMacro=1; g_p_stTreeMacro=r12+7;
}
static void hurt_return(unsigned char hp)
{
    change(&ray,2,15); change(&ray,3,14);
    g_p_stIntelligence=ai+2; g_ucIsInMacro=0; g_p_stTreeMacro=NULL;
    ray.st.ucHitPoints=hp;
    change(&ray,2,26); change(&ray,3,12);
}
static void mounted(void)
{
    hurt_setup(); hurt_return(9);
    assert(!oso_departure.invalid && !oso_departure.hurt && oso_departure.hero_edge==8);
    assert(oso_departure_staged(guest+1) && !receipt("CANCEL"));
    sample(3,8,0); route(&ray,2,8,0,1);
    /* A real reparent removes Ray from the root sibling list. */
    assert(global.hNextBrotherDyn==&ray);
    global.hNextBrotherDyn=NULL;
    chair.hFirstElementDyn=&ray;
    GAM_PC_g_a_ulFixObject[0]=(uintptr_t)&ray.obj;
    ray.st.ucSaveHitPoints=9;
    oso_direct=(OsoDirectPin){.profile=oso_direct_profiles,.resumed=1,.saved=1,.refs=3,
        .seat=1,.hp=9,.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber,
        .owner=owner[0],.lease=1,.connection=connection[0],.root=&world,.primary=&ray,.hero=&ray,
        .controller=&other,.standard=&ray.st,.recipient=&ray.obj,.ai=ai+1};
    oso_direct_controller=NULL;
    g_p_stIntelligence=oso_direct.ai; g_ucNRule=6;
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    g_stEngineStructure.szNextLevelName="seat_11";
    g_stEngineStructure.ucPreviousLevel=40;
    g_stEngineStructure.ucExitIdToQuitPrevLevel=1;
    oso_cp_previous=6197;
}
static void transfer(void)
{
    AI_tdstNodeInterpret padded[54]={0};
    hurt_setup(); hurt_return(9);
    memcpy(padded+4,pilot,sizeof pilot);
    span(padded,intel,(OsoDepartureNode[]){{4,1,514},{12,2,40},{12,2,1},{12,2,0}},4);
    padded[0].uId.eProcedureId=514;
    r26.p_stNodeInterpret=padded;
    route(&ray,2,8,0,1);
    padded[3].uParam.lValue=1; route(&support,1,0,0,1);
    r26.p_stNodeInterpret=pilot;
    hurt_setup(); change(&ray,2,15); assert(!tick() && receipt("CANCEL"));
    hurt_setup(); change(&ray,2,15); change(&ray,3,14); change(&ray,3,2); assert(!tick());
    hurt_setup(); hurt_return(12); assert(!tick());
    hurt_setup(); hurt_return(0); assert(!tick());
#define BAD_HIT(expr) do { hurt_setup(); expr; hurt_return(9); assert(!tick() && receipt("CANCEL")); } while(0)
    BAD_HIT(g_p_stTreeMacro++); BAD_HIT(g_ucNRule=2); BAD_HIT(g_ucIsInMacro=0);
    BAD_HIT(reaction[14].uParam.pComport=intel); BAD_HIT(i15[186].uParam.lValue=20);
    BAD_HIT(i15[200].uParam.pComport=reflex); BAD_HIT(connection[1]++); BAD_HIT(ray.dyn.locked=0);
    BAD_HIT(support.st.ulCustomBits|=1ul<<30);
#undef BAD_HIT
    mounted(); assert(!oso_departure_export("seat_11",6198));
    oso_departure_requested(&other);
    assert(oso_departure_staged(guest+3) && !oso_departure_site && !receipt("HANDBACK"));
    ++oso_cp_previous;
    assert(oso_departure_export("seat_11",6198)==&ray && !oso_departure_export("seat_11",6198));
    assert(ray.hFatherDyn==&chair && ray.dyn.locked && !drops[1] && !receipt("UNLINK"));
#define BAD_PIN(expr) do { mounted(); expr; oso_departure_requested(&other); ++oso_cp_previous; \
    assert(!oso_departure_export("seat_11",6198)); } while(0)
    BAD_PIN(oso_direct_controller=&other); BAD_PIN(oso_direct.profile++); BAD_PIN(oso_direct.stage=2);
    BAD_PIN(oso_direct.seat=2); BAD_PIN(oso_direct.refs--); BAD_PIN(oso_direct.saved=0);
    BAD_PIN(oso_direct.controller=&chair); BAD_PIN(oso_direct.frame--); BAD_PIN(g_ucNRule=5);
    BAD_PIN(g_stEngineStructure.eEngineMode=1); BAD_PIN(oso_direct.hp=12);
#undef BAD_PIN
#define BAD_EXPORT(expr) do { mounted(); oso_departure_requested(&other); ++oso_cp_previous; expr; \
    assert(!oso_departure_export("seat_11",6198)); } while(0)
    BAD_EXPORT(oso_cp_previous++); BAD_EXPORT(oso_departure_requested(&other));
    BAD_EXPORT(g_stEngineStructure.szNextLevelName="seat_10"); BAD_EXPORT(g_stEngineStructure.ucPreviousLevel=41);
    BAD_EXPORT(guest[2].terminal=1); BAD_EXPORT(guest[1].busy=1); BAD_EXPORT(ray.st.ucSaveHitPoints=12);
    BAD_EXPORT(connection[0]++); BAD_EXPORT(connection[3]++); BAD_EXPORT(owner[1]++);
    BAD_EXPORT(fresh=4); BAD_EXPORT(seats.slot[2].lease++); BAD_EXPORT(roster=7);
    BAD_EXPORT(GAM_PC_g_a_ulFixObject[0]=0); BAD_EXPORT(chair.hFirstElementDyn=NULL);
    BAD_EXPORT(ray.dyn.platform=&other); BAD_EXPORT(ray.hFatherDyn=&world); BAD_EXPORT(ray.dyn.locked=0);
    BAD_EXPORT(gp_stDynamicWorld=&other); BAD_EXPORT(deaths=4);
#undef BAD_EXPORT
}
static void terminal_path(void)
{
    collide();
    assert(oso_departure.phase==OSO_DEP_CRASH && !oso_departure_site && tick()==14);
    route(&ray,0,0,0,0);
    change(&ray,2,15); change(&ray,3,14); change(&ray,3,2); change(&ray,2,22); change(&ray,3,1);
    ray.terminal=22;
    for (int i=0;i<103;i++) assert(tick()==14 && !drops[1] && !deaths);
    assert(oso_departure_staged(guest+1) && !receipt("UNLINK") && !receipt("HANDBACK"));
    g_p_stIntelligence=ai+2; g_ucNRule=g_ucIsInMacro=1; g_p_stTreeMacro=terminal+32;
}
static void fall(void) { moving(); sample(1,0,0); sample(2,8,0); terminal_path(); }
static void loss(void)
{
#define NOTIFY() oso_departure_native_loss(&ray,death+17,0,NULL,NULL)
    moving(); hit[7].uParam.lValue=50; collide(); assert(!tick() && !receipt("UNLINK"));
    moving(); collision_rule(4); assert(!tick() && !NOTIFY());
    moving(); connection[2]++; collide(); assert(!tick() && !NOTIFY());
    moving(); sample(1,0,0); route(&ray,0,0,0,0); terminal_path(); assert(NOTIFY());
    moving(); collide(); assert(!NOTIFY());
    moving(); collide(); change(&ray,2,22); assert(!tick() && !NOTIFY());
    fall(); assert(!oso_departure_native_loss(guest+1,death+17,0,NULL,NULL));
    assert(NOTIFY() && !NOTIFY());
    assert(receipt("CANCEL")==1 && !receipt("HANDBACK"));
    fall(); assert(oso_departure_native_loss(&ray,death+15,1,&checkpoint.obj,NULL) && placements==1);
    fall(); assert(!oso_departure_native_loss(&ray,death+15,1,&global.obj,NULL) && !placements);
    fall(); assert(!oso_departure_native_loss(&ray,death+15,1,&checkpoint.obj,&ray.obj) && !placements);
    fall(); g_stEngineStructure.stEngineTimer.ulTrameNumber=oso_departure.impact+600;
    assert(!tick() && !NOTIFY() && receipt("CANCEL")==1);
#define SOLO(change) do { fall(); change; assert(!NOTIFY()); } while(0)
    SOLO(g_p_stTreeMacro++); SOLO(g_ucIsInMacro=0); SOLO(ray.terminal=0);
    SOLO(guest[1].terminal=22); SOLO(deaths=4); SOLO(combat=11); SOLO(roster=7);
    SOLO(connection[0]++); SOLO(owner[2]++); SOLO(connection[1]++); SOLO(seats.slot[3].lease++);
    SOLO(fresh=4); SOLO(oso_cut=1); SOLO(guest[2].busy=1); SOLO(gp_stDynamicWorld=&other);
    SOLO(death[16].uParam.lValue=92); SOLO(death[7].uParam.p_stEngObjValue=&ray.obj);
    SOLO(ray.st.ucHitPoints=0);
#undef SOLO
#undef NOTIFY
    fall(); assert(!oso_departure_native_loss(&ray,death+15,0,NULL,NULL));
}
int main(void)
{
    transfer();
    controls();
    loss();
    camera_identity();
    reasons();
    reject();
    wait_loss();
    begin(); ray.dyn.platform=NULL; assert(!tick() && !drops[1]);
    begin(); ray.hFatherDyn=&world; assert(!tick() && !drops[1]);
    begin(); guest[1].terminal=1; assert(!oso_departure_staged(guest+1) && !tick());
    begin(); connection[1]++; assert(!tick() && !drops[1]);
    begin(); change(&chair,0,5); assert(!tick() && !receipt("HANDBACK"));
    begin(); change(&support,1,3); assert(!tick());
    ride(); ray.dyn=(DNM_tdstDynamics){0}; ray.hFatherDyn=&world; assert(!tick() && !drops[1]);
    ride(); assert(oso_departure_step(&chair,release+3) && !tick() && !drops[1]);
    land(); deaths=2; assert(!tick() && !drops[1] && !receipt("HANDBACK"));
    land(); failed=4; assert(!tick() && !receipt("HANDBACK") && seats.slot[1].restore_hp==7);
    land(); restored=0; assert(!tick() && !receipt("HANDBACK"));
    land(); ground=0; assert(tick()==14);
    ground=1; resolved=&other; assert(tick()==14);
    resolved=&world;
    for (int i=0;i<11;i++) assert(tick()==14);
    ray.pos.xX+=1;
    for (int i=0;i<11;i++) assert(tick()==14);
    guest[2].busy=1;
    assert(!tick() && !oso_departure_staged(guest+1) && !oso_departure_site);
    assert(drops[1]==1 && !drops[2] && drops[3]==1 && !oso_cp_distance(ray.pos,guest[1].pos));
    assert(guest[1].st.ucHitPoints==7 && guest[1].st.ucHitPointsMax==22);
    assert(oso_actor_generation(2)==2 && oso_seat_key(&seats,2,1)==1);
    assert(receipt("RIDER")==1 && receipt("UNLINK")==1 && receipt("HANDBACK guest=2")==1);
    assert(!tick() && drops[1]==1);
    oso_seats_close(&seats);
    oso_departure_close();
    puts("Seat_10: guest gate, neutral rearm, steering, shot edges, native loss and handback passed");
    return 0;
}
