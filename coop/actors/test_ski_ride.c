/* Isolated host fixture. No game, mailboxes or linked engine. Uses the real
 * seat allocation, rollback and shell support/release routines. */
#include <assert.h>
#include "oso_actor_io.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

typedef struct {
    char level[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to;
} OsoRule;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; void *sector; unsigned long tick; unsigned hp; } OsoStand;
typedef int AI_tdstComport;
typedef struct { unsigned ulNbComport; AI_tdstComport *p_stComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned long ulOffsetInDsgMem; int eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
typedef struct { int linked; } DNM_tdstDynamics;
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2, eDsgVarType_Perso=9 };
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned char ucMiscFlags,ucHitPoints,ucHitPointsMax;
    void *h_SuperObject;
} Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct Actor {
    struct Actor *hFatherDyn;
    Std st;
    tdstEngineObject obj;
    DNM_tdstDynamics dyn;
    int busy,terminal,superimposed;
    MTH3D_tdstVector pos;
} HIE_tdstSuperObject;
typedef struct {
    Brain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai;
    AI_tdstScriptAI table,*script;
    AI_tdstComport actions[46];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*model;
    AI_tdstDsgVarInfo fields[115];
    char bytes[523];
} Script;
static Script rayman,motor,snake;
static HIE_tdstSuperObject world,other,hero,skier,serpent,guest[4],*gp_stDynamicWorld;
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
#define HIE_fn_hGetSuperObjectObject(p) (&(p)->obj)
#define HIE_fn_SO_bIsSuperimposed(p) ((p)->superimposed)
static int host,scene,sequence,ground,reflex;
static unsigned roster,deaths,combat,spawned,dropped,fail;
static unsigned long owners[4],connections[4];
static void *SECT_hFatherSector=&world,*resolved;
static OsoSeats seats;
static uint64_t serial;
static OsoInputAge inputs[4];
static int oso_director_host(void) { return host; }
static int oso_director_map_equal(const char *a,const char *b) { return !_stricmp(a,b); }
static int oso_scene_active(void) { return scene; }
static int oso_control_sequence(void) { return sequence; }
static int oso_life_wiped(void) { return roster && (roster&deaths)==roster; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_combat_roster(void) { return combat&roster; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static int oso_hero_terminal(HIE_tdstSuperObject *p) { return p->terminal; }
static Std *oso_std(HIE_tdstSuperObject *p) { return &p->st; }
static int oso_reflex(void *p,int id) { return p==&hero && id==reflex; }
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *p) { return &p->dyn; }
static int oso_rider_linked(DNM_tdstDynamics *d) { return d->linked; }
static int oso_has_interaction(HIE_tdstSuperObject *p) { return p->busy; }
static int oso_life_floor(HIE_tdstSuperObject *p,OsoStand *out)
{
    assert(p==&hero);
    *out=(OsoStand){p->pos,&world,g_stEngineStructure.stEngineTimer.ulTrameNumber-1,p->st.ucHitPoints};
    return ground && p->st.ucHitPoints && !p->busy;
}
static void *SECT_fn_hResearchInWhatSectorIAm(void *root,MTH3D_tdstVector *pos)
{
    assert(root==&world && pos->xZ==hero.pos.xZ);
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
    unsigned mask=roster&combat&~deaths;
    for (unsigned i=0;i<4;i++) {
        HIE_tdstSuperObject *a=oso_player_actor(i+1);
        if (!a || a->terminal || !a->st.ucHitPoints || a->st.otObjectFamilyType ||
            a->st.otObjectModelType || (a->st.ucMiscFlags&GAM_C_DesactivateAtAll) ||
            (active && !(a->st.ucMiscFlags&GAM_C_Active))) mask&=~(1u<<i);
    }
    return mask;
}
static int oso_comport_id(AI_tdstScriptAI *table,void *value,unsigned long *id)
{
    for (unsigned i=0;i<table->ulNbComport;i++)
        if (value==table->p_stComport+i) { *id=i+1; return 1; }
    return 0;
}
#include "../net/oso_vehicle.h"
static const char *fn_szFindPersonalTypeNameOfPersonalType(int id) { (void)id; return NULL; }
#define OSO_SHELL_IMPLEMENTATION
#include "oso_shell_ride.h"
#define OSO_SKI_IMPLEMENTATION
#include "oso_ski_ride.h"

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    assert(ctx==&hero && seat>=2 && seat<=4 && lease);
    if (seat==fail) return NULL;
    ++spawned;
    HIE_tdstSuperObject *a=guest+seat-1;
    *a=hero;
    a->st.h_SuperObject=a;
    a->st.otObjectPersonalType=65536+seat;
    a->st.ucMiscFlags=GAM_C_Active|GAM_C_Always;
    return a;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==&hero && seat>=2 && seat<=4 && actor==guest+seat-1);
    ++dropped;
}
static void presence(unsigned ready,unsigned seat,unsigned long owner)
{
    unsigned i=seat-1;
    oso_host_presence(&seats,i,owners[i],owner,ready,&serial);
    owners[i]=owner;
    roster=ready;
}
static void sample(unsigned seat,unsigned long gen,unsigned long seq,unsigned keys)
{
    inputs[seat-1]=(OsoInputAge){seq,gen,0,1,1,1,keys,0};
}
static int route(void *actor)
{
    return oso_ski_route(actor,(int)oso_extra_seat(&seats,actor));
}
static int tick(HIE_tdstSuperObject *main)
{
    OsoSeatFrame frame;
    OsoInputAge applied[4]={0};
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_stEngineStructure.g_hMainActor=main;
    g_stEngineStructure.g_hNextMainActor=NULL;
    assert(oso_ski_main(&seats,main)==&hero);
    if (!seats.hero) {
        OsoSeatOps ops={&hero,spawn,drop};
        ++serial;
        assert(oso_seats_open(&seats,ops,&hero,1,serial,serial,1));
    }
    oso_actor_frame(&frame,&seats,roster|1u,0,&serial);
    int hold=oso_ski_prepare(&seats,&frame);
    for (unsigned i=1;i<4;i++) frame.keys[i]=inputs[i].raw;
    int result=oso_seats_apply(&seats,&frame);
    assert(result==(fail ? -2 : 1));
    if (result==1) {
        for (unsigned i=1;i<4;i++) {
            OsoSeat *p=&seats.slot[i];
            if (p->actor && (frame.ready&(1u<<i)) && p->current==frame.keys[i])
                applied[i]=inputs[i];
            if (p->actor && p->restore_hp) {
                guest[i].st.ucHitPoints=p->restore_hp;
                guest[i].st.ucHitPointsMax=p->restore_max;
                p->restore_hp=p->restore_max=0;
            }
        }
        oso_ski_applied(inputs,applied,connections);
    }
    return hold;
}
static void init(HIE_tdstSuperObject *a,Script *s,long uid,long family,long model,
                 unsigned count,unsigned size,unsigned fields)
{
    *a=(HIE_tdstSuperObject){0};
    a->hFatherDyn=&world;
    a->st=(Std){uid-1,family,model,GAM_C_Active,12,30,a};
    *s=(Script){0};
    s->model=&s->vars;
    s->vars=(AI_tdstDsgVar){s->fields,size,fields};
    s->mem=(AI_tdstDsgMem){&s->model,s->bytes};
    s->script=&s->table;
    s->table=(AI_tdstScriptAI){count,s->actions};
    s->ai=(AI_tdstIntelligence){&s->script,s->actions};
    s->mind=(AI_tdstMind){&s->ai,&s->mem};
    s->brain.p_stMind=&s->mind;
    a->obj.h_Brain=&s->brain;
}
static void link_actor(char *bytes,HIE_tdstSuperObject *target)
{
    memcpy(bytes,&target,sizeof target);
}
static void start(int first,unsigned mask)
{
    oso_ski_reset();
    oso_seats_close(&seats);
    memset(&g_stEngineStructure,0,sizeof g_stEngineStructure);
    strcpy(g_stEngineStructure.szLevelName,first ? "Ski_10" : "ski_60");
    gp_stDynamicWorld=resolved=&world;
    host=ground=1;
    scene=sequence=0;
    reflex=2;
    roster=mask;
    deaths=fail=dropped=spawned=0;
    combat=15;
    init(&hero,&rayman,1,0,0,46,523,115);
    init(&serpent,&snake,first ? 21 : 37,first ? 12 : 21,first ? 15 : 27,6,83,17);
    init(&skier,&motor,first ? 27 : 36,first ? 14 : 20,first ? 18 : 26,14,59,15);
    snake.fields[3]=(AI_tdstDsgVarInfo){4,9};
    motor.fields[0]=(AI_tdstDsgVarInfo){0,9};
    rayman.fields[9]=(AI_tdstDsgVarInfo){519,2};
    link_actor(snake.bytes+4,&skier);
    for (unsigned i=0;i<4;i++) {
        owners[i]=connections[i]=(roster&(1u<<i)) ? 101+i : 0;
        sample(i+1,connections[i],1,0);
    }
    assert(!tick(&hero));
}
static void edge(HIE_tdstSuperObject *actor,unsigned from,unsigned to)
{
    OsoRule r={0};
    AI_tdstIntelligence *ai=actor->obj.h_Brain->p_stMind->p_stIntelligence;
    strcpy(r.level,g_stEngineStructure.szLevelName);
    r.actor=actor->st.otObjectPersonalType+1;
    r.family=actor->st.otObjectFamilyType;
    r.model=actor->st.otObjectModelType;
    r.from=from;
    r.to=to;
    ai->p_stCurrentComport=(*ai->p_p_stScriptAI)->p_stComport+to-1;
    oso_ski_edge(actor,&r);
}
static void launch(int first)
{
    if (first) {
        edge(&serpent,1,3);
        assert(!oso_ski_active() && !tick(&hero));
    }
    edge(&serpent,first ? 3 : 1,2);
    assert(tick(&hero));
    link_actor(motor.bytes,&serpent);
    edge(&serpent,2,4);
    rayman.ai.p_stCurrentComport=rayman.actions+10;
    rayman.bytes[519]=100;
    assert(tick(&hero) && !oso_ski_vehicle());
}
static void queue(void)
{
    g_stEngineStructure.g_hNextMainActor=&skier;
    oso_ski_swap(&skier);
    edge(&skier,1,2);
    assert(!oso_ski_vehicle() && !oso_ski_pilot());
}
static void driving(void)
{
    start(1,15);
    uint64_t session=seats.session,lease=oso_actor_generation(2);
    launch(1);
    queue();
    sample(1,101,2,8);
    assert(tick(&skier) && oso_ski_vehicle()==&skier && oso_ski_pilot()==1);
    assert(oso_ski_snapshot_pilot()==1);
    assert(route(&skier)==0 && route(&hero)==0 && route(&serpent)==0);
    for (unsigned i=1;i<4;i++) assert(route(guest+i)==-1 && oso_ski_staged(guest+i));
    inputs[0].age=15;
    assert(tick(&skier) && route(&skier)==1 && oso_ski_pilot()==1);
    sample(1,0,3,4); /* original P1 can use the native keyboard */
    inputs[0].sampled=0;
    assert(tick(&skier) && route(&skier)==0);
    connections[0]=110;
    assert(tick(&skier) && route(&skier)==1);
    sample(1,110,1,4);
    assert(tick(&skier) && route(&skier)==0);
    deaths=1;
    assert(route(&skier)==1);
    sample(2,102,2,16);
    assert(tick(&skier) && oso_ski_pilot()==2 && route(&skier)==1);
    sample(2,102,3,0);
    assert(tick(&skier) && route(&skier)==1); /* old release edge */
    assert(tick(&skier) && route(&skier)==2);
    sample(2,102,4,16|64|8);
    assert(tick(&skier) && route(&skier)==2 && oso_seat_key(&seats,2,16)==1);
    assert(tick(&skier) && route(&skier)==2 && oso_seat_key(&seats,2,64)==2);
    sample(2,102,5,0);
    assert(tick(&skier) && route(&skier)==2 && oso_seat_key(&seats,2,16)==-1);
    deaths=0;
    assert(tick(&skier) && oso_ski_pilot()==2); /* no P1 preemption */
    scene=1;
    assert(route(&skier)==1);
    scene=0;
    guest[1].terminal=1;
    assert(route(&skier)==1);
    guest[2].st.ucHitPoints=0;
    combat=7;
    deaths=1;
    assert(tick(&skier) && !oso_ski_pilot() && route(&skier)==1);
    assert(seats.session==session && oso_actor_generation(2)==lease && spawned==3 && !dropped);
}
static void sparse(void)
{
    start(0,4);
    uint64_t lease=oso_actor_generation(3);
    launch(0);
    assert(g_stEngineStructure.stEngineTimer.ulTrameNumber==3);
    queue();
    sample(3,103,10,8);
    assert(tick(&skier) && !oso_player_actor(1) && route(&skier)==3);
    sample(3,103,10,4);
    assert(tick(&skier) && route(&skier)==1);
    sample(3,103,9,8);
    assert(tick(&skier) && route(&skier)==1);
    connections[2]=0;
    sample(3,103,11,8);
    assert(tick(&skier) && route(&skier)==1);
    connections[2]=103;
    presence(12,4,104);
    fail=4;
    assert(tick(&skier) && route(&skier)==1);
    fail=0;
    assert(tick(&skier) && route(&skier)==3 && route(guest+3)==-1);
    presence(8,3,103);
    assert(tick(&skier) && route(&skier)==1 && !oso_ski_pilot());
    presence(12,3,103);
    assert(tick(&skier) && route(&skier)==1 && oso_actor_generation(3)==lease);
    connections[2]=107;
    assert(tick(&skier) && route(&skier)==1);
    sample(3,107,1,4);
    assert(tick(&skier) && route(&skier)==3);
    presence(12,3,109);
    connections[2]=109;
    sample(3,109,1,8);
    assert(tick(&skier) && oso_actor_generation(3)!=lease && route(&skier)==1);
    assert(!oso_ski_pilot() && route(guest+2)==-1);
}
static void landing(unsigned rule)
{
    start(0,15);
    guest[1].st.ucHitPoints=3;
    guest[1].st.ucHitPointsMax=21;
    uint64_t lease=oso_actor_generation(2);
    launch(0);
    queue();
    assert(tick(&skier) && oso_ski_vehicle()==&skier);
    edge(&skier,2,3);
    edge(&skier,3,10);
    assert(tick(&skier) && oso_ski_pilot()==1);
    edge(&skier,10,rule);
    assert(!oso_ski_pilot() && !deaths);
    g_stEngineStructure.g_hNextMainActor=&hero;
    oso_ski_swap(&skier);
    assert(!oso_ski_vehicle() && route(guest+1)==-1);
    assert(oso_ski_snapshot_pilot()==1 && !oso_ski_pilot() && route(&skier)==1);
    g_stEngineStructure.g_hNextMainActor=&other;
    assert(!oso_ski_snapshot_pilot());
    g_stEngineStructure.g_hNextMainActor=&hero;
    hero.pos.xX=100;
    for (unsigned i=0;i<13;i++) assert(tick(&hero));
    assert(!oso_ski_snapshot_pilot());
    rayman.ai.p_stCurrentComport=rayman.actions+1;
    reflex=4;
    resolved=&other;
    for (unsigned i=0;i<13;i++) assert(tick(&hero));
    resolved=&world;
    for (unsigned i=0;i<11;i++) assert(tick(&hero));
    hero.pos.xX=105;
    for (unsigned i=0;i<11;i++) assert(tick(&hero));
    deaths=4;
    guest[3].st.ucMiscFlags=GAM_C_Active;
    assert(tick(&hero) && !dropped);
    guest[3].st.ucMiscFlags|=GAM_C_Always;
    fail=4;
    assert(!tick(&hero) && !oso_ski_active() && !oso_player_actor(2));
    assert(seats.slot[1].lease==lease && seats.slot[1].restore_hp==3);
    fail=0;
    assert(!tick(&hero) && route(guest+1)==2 && oso_actor_generation(2)==lease);
    assert(guest[1].st.ucHitPoints==3 && guest[1].st.ucHitPointsMax==21 &&
           guest[1].pos.xX==105 && guest[2].pos.xX==0 && guest[3].pos.xX==105);
}
static void guards(void)
{
    start(1,3);
    edge(&serpent,1,2); /* no auto-launch here */
    assert(!oso_ski_active() && route(guest+1)==2);
    start(0,3);
    snake.fields[3].ulOffsetInDsgMem=0;
    edge(&serpent,1,2);
    assert(!oso_ski_active());
    start(0,3);
    launch(0); /* no SetMainActor after the activation */
    assert(!tick(&hero) && !oso_ski_active() && route(guest+1)==2);
    start(0,3);
    launch(0);
    queue();
    assert(!tick(&hero) && !oso_ski_vehicle()); /* queue overwritten */
    for (unsigned i=0;i<13;i++) {
        start(0,3);
        launch(0);
        switch (i) {
        case 0: link_actor(motor.bytes,&hero); break;
        case 1: link_actor(snake.bytes+4,guest+1); break;
        case 2: motor.fields[0].eDsgVarTypeId=5; break;
        case 3: snake.vars.ulSize=84; break;
        case 4: skier.st.ucMiscFlags|=GAM_C_Always; break;
        case 5: skier.st.otObjectPersonalType++; break;
        case 6: rayman.bytes[519]=0; break;
        case 7: reflex=4; break;
        case 8: serpent.st.h_SuperObject=&skier; break;
        case 9: motor.table.ulNbComport=13; break;
        }
        if (i!=10) queue(); /* missing swap */
        if (i==11) ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        HIE_tdstSuperObject *main=i==12 ? &serpent : &skier;
        assert(tick(main) && route(main)==1 && !oso_ski_vehicle() && !oso_ski_pilot());
        assert(route(guest+1)==-1 && !dropped && spawned==1);
    }
    start(0,3);
    launch(0);
    queue();
    assert(tick(&skier) && route(&skier)==0);
    gp_stDynamicWorld=&other;
    assert(!oso_ski_vehicle() && !oso_ski_main(&seats,&skier) && route(&skier)==1);
    strcpy(g_stEngineStructure.szLevelName,"Ball");
    assert(oso_ski_main(&seats,&skier)==&skier && route(&skier)==0);
}
int main(void)
{
    (void)oso_shell_edge;
    driving();
    sparse();
    landing(9);
    landing(11);
    landing(14);
    guards();
    oso_seats_close(&seats);
    puts("PASS ski: native cast, deferred swaps, stable pilots, guest HP and support");
    return 0;
}
