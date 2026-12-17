/* Isolated native boundary fixture. Optional argument: a survey .trace
 * containing the opening Astro_10 visit. The main swap, inputs and landing
 * here are simulated; no game process or production mailbox is used. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "oso_actor_io.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

typedef struct {
    char level[16],event[16],destination[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to,group;
} OsoRule;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; void *sector; unsigned long tick; unsigned hp; } OsoStand;
typedef int AI_tdstComport;
typedef struct { unsigned ulNbComport; void *p_stComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned long ulOffsetInDsgMem; int eDsgVarTypeId; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstIntelligence *p_stIntelligence; AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1, eDsgVarType_Boolean=0 };
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned char ucMiscFlags,ucHitPoints,ucHitPointsMax;
} Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct { int linked; } DNM_tdstDynamics;
typedef struct Actor {
    struct Actor *hFatherDyn;
    Std st;
    tdstEngineObject obj;
    DNM_tdstDynamics dyn;
    int busy,terminal,superimposed;
    MTH3D_tdstVector pos;
    struct Actor *hFirstElementDyn,*hNextBrotherDyn;
} HIE_tdstSuperObject;
static HIE_tdstSuperObject world,other,hero,guest[4],*gp_stDynamicWorld;
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
#define HIE_fn_hGetSuperObjectObject(p) (&(p)->obj)
#define HIE_fn_SO_bIsSuperimposed(p) ((p)->superimposed)
static int host,scene,sequence,ground,reflex;
static unsigned roster,deaths,combat,spawned,dropped,fail;
static unsigned long owners[4];
static void *SECT_hFatherSector=&world,*resolved;
static OsoSeats seats;
static uint64_t serial;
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
#include "../net/oso_vehicle.h"
static const char *personal;
static const char *fn_szFindPersonalTypeNameOfPersonalType(int id)
{
    (void)id;
    return personal;
}
#define OSO_SHELL_IMPLEMENTATION
#include "oso_shell_ride.h"

static HIE_tdstSuperObject shell,twin;
static OsoSeatFrame frame;
static OsoInputAge input[4],applied[4];
static AI_tdstComport actions[45],rides[21];
static AI_tdstScriptAI behaviors={45,actions}, *scripts=&behaviors,vehicle={21,rides}, *rules=&vehicle;
static AI_tdstIntelligence intelligence={&scripts,actions+1},motor={&rules,rides};
static AI_tdstDsgVarInfo fields[46];
static AI_tdstDsgVar vars={fields,190,46},*model=&vars;
static char bytes[190];
static AI_tdstDsgMem mem={&model,bytes};
static AI_tdstMind mind={&intelligence,NULL},driver={&motor,&mem};
static Brain brain={&mind},ai={&driver};
static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    unsigned i=seat-1;
    assert(ctx==&hero && lease && i && i<4);
    if (fail==seat) return NULL;
    ++spawned;
    guest[i]=hero;
    guest[i].st.ucMiscFlags=GAM_C_Active|GAM_C_Always;
    return guest+i;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==&hero && seat>1 && actor==guest+seat-1);
    ++dropped;
}
static void sample(unsigned seat,unsigned long generation,unsigned long seq,unsigned keys)
{
    input[seat-1]=(OsoInputAge){seq,generation,0,1,1,1,keys,0};
}
static void presence(unsigned ready,unsigned seat,unsigned long owner)
{
    unsigned i=seat-1;
    oso_host_presence(&seats,i,owners[i],owner,ready,&serial);
    owners[i]=owner;
    roster=ready;
}
static int route(void *actor)
{
    return oso_shell_route(actor,oso_extra_seat(&seats,actor),applied);
}
static int tick(HIE_tdstSuperObject *main)
{
    void *template_actor;
    int staged,rc;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    memset(applied,0,sizeof applied);
    g_stEngineStructure.g_hMainActor=main;
    g_stEngineStructure.g_hNextMainActor=NULL;
    template_actor=oso_shell_main(&seats,main);
    assert(template_actor==&hero);
    if (!seats.hero) {
        OsoSeatOps ops={template_actor,spawn,drop};
        ++serial;
        assert(oso_seats_open(&seats,ops,template_actor,1,serial,serial,1));
    }
    assert(seats.hero==template_actor && seats.ops.context==&hero);
    oso_actor_frame(&frame,&seats,roster|1u,0,&serial);
    staged=oso_shell_prepare(&seats,&frame);
    for (unsigned i=1;i<4;i++) if (roster&(1u<<i)) frame.keys[i]=input[i].raw;
    oso_shell_inputs(&frame,input,input);
    rc=oso_seats_apply(&seats,&frame);
    if (rc==1) for (unsigned i=1;i<4;i++) {
        OsoSeat *p=&seats.slot[i];
        if (p->actor && (frame.ready&(1u<<i)) && p->current==frame.keys[i])
            applied[i]=input[i];
        if (p->restore_hp && p->actor) {
            guest[i].st.ucHitPoints=p->restore_hp;
            guest[i].st.ucHitPointsMax=p->restore_max;
            p->restore_hp=p->restore_max=0;
        }
    }
    assert(rc==(fail ? -2 : 1));
    return staged;
}
static void start(int astro,unsigned mask)
{
    oso_shell_reset();
    oso_seats_close(&seats);
    memset(&g_stEngineStructure,0,sizeof g_stEngineStructure);
    memset(input,0,sizeof input);
    memset(bytes,0,sizeof bytes);
    strcpy(g_stEngineStructure.szLevelName,astro ? "astro_10" : "Rodeo_10");
    personal=astro ? "fhf_ObusKiVole" : "OLP_Obus1";
    gp_stDynamicWorld=resolved=&world;
    hero=(HIE_tdstSuperObject){&world,{0,0,0,GAM_C_Active,12,30},{&brain}};
    shell=(HIE_tdstSuperObject){&world,{13,11,13,GAM_C_Active,0,0},{&ai}};
    if (!astro) shell.st=(Std){18,13,18,GAM_C_Active,0,0};
    twin=shell;
    vars=(AI_tdstDsgVar){fields,190,46};
    fields[32]=(AI_tdstDsgVarInfo){183,eDsgVarType_Boolean};
    vehicle.ulNbComport=21;
    motor.p_stCurrentComport=rides;
    intelligence.p_stCurrentComport=actions+1;
    host=ground=1;
    reflex=4;
    scene=sequence=0;
    combat=15;
    roster=mask;
    deaths=spawned=dropped=fail=0;
    for (unsigned i=0;i<4;i++) owners[i]=(mask&(1u<<i)) ? 101+i : 0;
    assert(!tick(&hero));
}
static void edge(HIE_tdstSuperObject *actor,unsigned from,unsigned to)
{
    OsoRule r={0};
    strcpy(r.level,g_stEngineStructure.szLevelName);
    r.actor=actor->st.otObjectPersonalType+1;
    r.family=actor->st.otObjectFamilyType;
    r.model=actor->st.otObjectModelType;
    r.from=from;
    r.to=to;
    motor.p_stCurrentComport=rides+to-1;
    oso_shell_edge(actor,&r);
}
static void arm(void)
{
    edge(&shell,1,21);
    assert(!oso_shell_vehicle() && tick(&hero));
    edge(&shell,21,13);
    bytes[183]=1;
    assert(!oso_shell_vehicle());
}
static void replay(const char *file)
{
    char line[256];
    FILE *f=fopen(file,"r");
    unsigned count=0;
    assert(f);
    while (fgets(line,sizeof line,f) && count<2) {
        OsoRule r={0};
        unsigned long at;
        if (sscanf(line,"EDGE %lu %15s %ld %ld %ld %d %lu %lu",&at,r.level,&r.actor,
            &r.family,&r.model,&r.reflex,&r.from,&r.to)!=8 ||
            _stricmp(r.level,"Astro_10") || r.actor!=14 || r.reflex) continue;
        assert(at==count+1 && r.to>=1 && r.to<=21);
        if (count++) assert(tick(&hero));
        motor.p_stCurrentComport=rides+r.to-1;
        oso_shell_edge(&shell,&r);
    }
    assert(!ferror(f) && count==2);
    fclose(f);
    bytes[183]=1;
}
static void flying(const char *file)
{
    uint64_t leases[4],session;
    start(1,15);
    session=seats.session;
    for (unsigned i=0;i<4;i++) leases[i]=oso_actor_generation(i+1);
    if (file) replay(file); else arm();
    assert(route(guest+1)==-1 && !oso_shell_pilot());
    sample(1,101,12,4);
    sample(2,102,12,8);
    hero.st.ucMiscFlags=0; /* hidden native rider */
    assert(tick(&shell) && oso_shell_vehicle()==&shell && oso_shell_pilot()==1);
    assert(route(&shell)==0 && route(&hero)==0 && route(&twin)==0);
    assert(oso_shell_staged(guest+1) && route(guest+1)==-1 && !seats.slot[1].current);
    for (unsigned i=0;i<4;i++) assert(leases[i]==oso_actor_generation(i+1));
    assert(spawned==3 && !dropped && seats.session==session);
    /* No command and no implicit transfer on stale/unsigned samples. */
    input[0].age=15;
    assert(tick(&shell) && route(&shell)==1 && oso_shell_pilot()==1);
    sample(1,0,13,8);
    assert(tick(&shell) && route(&shell)==1);
    sample(1,102,13,8);
    assert(tick(&shell) && route(&shell)==1);
    sample(1,101,11,4);
    assert(tick(&shell) && route(&shell)==1);
    sample(1,101,12,8);
    assert(tick(&shell) && route(&shell)==1);
    sample(1,101,13,8);
    assert(tick(&shell) && route(&shell)==0);
    scene=1;
    assert(route(&shell)==1 && !oso_shell_pilot());
    scene=0;
    deaths=1; /* earlier in the very same traversal */
    assert(route(&shell)==1);
    assert(tick(&shell) && route(&shell)==2 && oso_shell_pilot()==2);
    assert(oso_seat_key(&seats,2,8)==1 && route(guest+1)==-1);
    assert(tick(&shell) && oso_seat_key(&seats,2,8)==2);
    sample(2,102,13,0);
    assert(tick(&shell) && route(&shell)==2 && oso_seat_key(&seats,2,8)==-1);
    guest[1].terminal=1;
    assert(route(&shell)==1);
    guest[2].st.ucHitPoints=0;
    combat=7;
    assert(tick(&shell) && !oso_shell_pilot() && route(&shell)==1);
    deaths=15;
    assert(tick(&shell) && !oso_shell_pilot() && route(&shell)==1);
    assert(spawned==3 && !dropped && bytes[183]==1);
}
static void sparse(void)
{
    uint64_t lease;
    start(1,4);
    lease=oso_actor_generation(3);
    arm();
    sample(3,103,10,2);
    assert(tick(&shell) && route(&shell)==3 && !oso_player_actor(1));
    presence(12,4,104);
    sample(4,104,11,1);
    fail=4;
    assert(tick(&shell) && route(&shell)==1 && !oso_player_actor(4));
    fail=0;
    assert(tick(&shell) && route(&shell)==3 && route(guest+3)==-1);
    assert(oso_actor_generation(3)==lease && !seats.slot[3].current);
    presence(8,3,103);
    assert(tick(&shell) && !oso_shell_pilot() && route(&shell)==1);
    assert(!oso_shell_connection(4,104,104)); /* new owner never boarded */
    presence(12,3,103);
    assert(tick(&shell) && oso_actor_generation(3)==lease && route(&shell)==1);
    assert(!oso_shell_connection(3,103,103) && !oso_shell_connection(3,999,109));
    assert(oso_shell_connection(3,103,109));
    assert(tick(&shell) && route(&shell)==1); /* old socket */
    sample(3,109,1,4);
    assert(tick(&shell) && route(&shell)==3);
    presence(12,3,110);
    sample(3,110,1,8);
    assert(tick(&shell) && oso_actor_generation(3)!=lease && route(&shell)==1);
    assert(!oso_shell_connection(3,110,110) && !oso_shell_pilot());
    assert(oso_shell_active() && route(guest+2)==-1);
}
static void board(unsigned from)
{
    g_stEngineStructure.g_hNextMainActor=&shell;
    bytes[183]=1;
    edge(&shell,from,18);
}
static void boarding(void)
{
    for (unsigned i=0;i<5;i++) {
        start(0,15);
        g_stEngineStructure.g_hNextMainActor=i==1 ? &twin : &shell;
        bytes[183]=(i!=2);
        if (i==0) edge(&shell,18,6);
        else edge(&shell,i==3 ? 5 : 11,18);
        if (i==4) bytes[183]=0;
        assert(tick(&shell) && !oso_shell_vehicle() && route(&shell)==1);
    }
    start(0,15);
    board(11);
    sample(1,101,32,8);
    for (unsigned i=0;i<111;i++) {
        assert(tick(&shell) && oso_shell_vehicle()==&shell && oso_shell_pilot()==1);
        assert(route(&shell)==1 && route(guest+1)==-1 && !dropped);
    }
    edge(&shell,18,6);
    assert(tick(&shell) && route(&shell)==0 && !dropped);
    start(0,15);
    board(11);
    assert(tick(&shell));
    edge(&shell,18,12);
    assert(!oso_shell_pilot() && !oso_shell_native_loss(&shell));
}
static void landing(void)
{
    uint64_t original;
    start(0,7);
    scene=1;
    board(11);
    assert(!oso_shell_active() && !tick(&hero));
    scene=0;
    board(11);
    assert(tick(&shell));
    edge(&shell,18,6);
    original=oso_actor_generation(2);
    guest[1].st.ucHitPoints=5;
    guest[1].st.ucHitPointsMax=22;
    sample(1,101,21,16);
    assert(tick(&shell) && route(&shell)==0 && oso_shell_pilot()==1);
    presence(15,4,104);
    assert(tick(&shell) && route(guest+3)==-1);
    bytes[183]=0;
    assert(route(&shell)==1 && !oso_shell_snapshot_pilot(1));
    g_stEngineStructure.g_hNextMainActor=&hero;
    edge(&shell,6,7);
    assert(oso_shell_snapshot_pilot(1)==1 && !oso_shell_pilot() && route(&shell)==1);
    assert(!oso_shell_native_loss(&shell));
    g_stEngineStructure.g_hNextMainActor=&twin;
    assert(!oso_shell_snapshot_pilot(1));
    g_stEngineStructure.g_hNextMainActor=&hero;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(!oso_shell_snapshot_pilot(1));
    deaths=4;
    ground=0;
    for (unsigned i=0;i<18;i++) assert(tick(&hero) && !oso_shell_vehicle());
    ground=1;
    resolved=&other;
    for (unsigned i=0;i<12;i++) assert(tick(&hero));
    resolved=&world;
    for (unsigned i=0;i<11;i++) assert(tick(&hero));
    hero.pos.xX=2;
    for (unsigned i=0;i<11;i++) assert(tick(&hero));
    hero.dyn.linked=1;
    assert(tick(&hero));
    hero.dyn.linked=0;
    for (unsigned i=0;i<11;i++) assert(tick(&hero));
    guest[3].st.ucMiscFlags=GAM_C_Active;
    assert(tick(&hero) && !dropped);
    guest[3].st.ucMiscFlags|=GAM_C_Always;
    fail=4;
    assert(!tick(&hero) && !oso_shell_active() && !oso_player_actor(2));
    assert(seats.slot[1].restore_hp==5 && seats.slot[1].lease==original);
    fail=0;
    assert(!tick(&hero) && oso_actor_generation(2)==original);
    assert(guest[1].st.ucHitPoints==5 && guest[1].st.ucHitPointsMax==22);
    assert(guest[1].pos.xX==2 && guest[3].pos.xX==2 && guest[2].pos.xX==0);
    assert(route(guest+1)==2 && !oso_shell_pilot());
    /* A second real mount must arm independently. Keep an existing
       attachment rather than destroying it to catch up with the rider. */
    board(4);
    assert(tick(&shell));
    edge(&shell,18,6);
    assert(tick(&shell) && oso_shell_vehicle()==&shell);
    bytes[183]=0;
    guest[1].busy=1;
    hero.pos.xX=5;
    for (unsigned i=0;i<11;i++) assert(tick(&hero));
    assert(!tick(&hero) && guest[1].pos.xX==2 && guest[3].pos.xX==5);
}
static void delayed_loss(void)
{
    for (unsigned i=0;i<5;i++) {
        start(i!=1,15);
        if (i==1) { board(11); assert(tick(&shell)); edge(&shell,18,6); }
        else arm();
        assert(tick(&shell));
        if (i!=2) edge(&shell,i==1 ? 6 : 13,12);
        g_stEngineStructure.g_hNextMainActor=i==3 ? &twin : &hero;
        edge(&shell,12,20);
        ground=0;
        for (unsigned j=0;j<33;j++) assert(tick(&hero));
        if (i==4) edge(&shell,20,1);
        assert(!oso_shell_native_loss(&twin) && !oso_shell_native_loss(guest+1));
        assert(oso_shell_native_loss(&shell)==(i==0 || i==1));
        g_stEngineStructure.g_hNextMainActor=&twin;
        assert(!oso_shell_native_loss(&shell));
    }
}
static void guards(void)
{
    start(1,3);
    arm();
    assert(tick(&shell));
    edge(&shell,13,12);
    assert(!oso_shell_pilot() && route(&shell)==1 && !deaths);
    assert(!oso_shell_native_loss(&twin) && !oso_shell_native_loss(&hero));
    assert(oso_shell_native_loss(&shell));
    assert(tick(&hero) && !oso_shell_native_loss(&hero));
    hero.terminal=1;
    assert(oso_shell_native_loss(&hero) && !oso_shell_native_loss(guest+1));
    gp_stDynamicWorld=&other;
    assert(!oso_shell_active() && !oso_shell_native_loss(&hero));
    for (unsigned i=0;i<12;i++) {
        start(1,3);
        if (i==0) edge(&shell,21,13);
        else arm();
        switch (i) {
        case 1: bytes[183]=0; break;
        case 2: vars.ulSize=191; break;
        case 3: vars.ucNbDsgVar=45; break;
        case 4: fields[32].ulOffsetInDsgMem=182; break;
        case 5: fields[32].eDsgVarTypeId=2; break;
        case 6: vehicle.ulNbComport=20; break;
        case 7: ++g_stEngineStructure.stEngineTimer.ulTrameNumber; break;
        case 8: bytes[183]=2; break;
        case 9: break; /* lookalike actor */
        case 10: twin.st.otObjectPersonalType=44; break;
        case 11: shell.st.ucMiscFlags|=GAM_C_Always; break;
        }
        sample(1,101,7,8);
        HIE_tdstSuperObject *main=(i==9 || i==10) ? &twin : &shell;
        assert(tick(main) && !oso_shell_vehicle() && route(main)==1 && !oso_shell_pilot());
        assert(!dropped && spawned==1);
    }
    start(1,3);
    arm();
    ++seats.session;
    g_stEngineStructure.g_hMainActor=&shell;
    assert(!oso_shell_main(&seats,&shell) && route(&shell)==1);
    start(1,3);
    arm();
    assert(!tick(&hero) && !oso_shell_active()); /* no committed swap */
    host=0;
    assert(!oso_shell_main(&seats,&shell) && !oso_shell_active());
    host=1;
    strcpy(g_stEngineStructure.szLevelName,"Ball");
    assert(oso_shell_main(&seats,&shell)==&shell && !oso_shell_active());
}
/* Feed actual host rows through the native decoder without a mailbox. */
typedef MTH3D_tdstVector POS_tdstCompletePosition;
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) (&(so)->pos)
#define POS_fn_p_stGetTranslationVector(pos) (pos)
static int good_basis;
static int oso_read_basis(POS_tdstCompletePosition *m,short a[6])
{
    assert(m==&shell.pos);
    memcpy(a,(short[6]){32767,0,0,0,32767,0},sizeof(short)*6);
    return good_basis;
}
static int oso_coord(float v) { return isfinite(v); }
unsigned oso_vehicle_anim(void *so) { assert(so==&shell); return 42; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return roster&combat&~deaths; }
static struct { void *skier; int phase; } oso_ski;
static struct { void *ship; int phase; } oso_mine;
enum { OSO_MINE_LANDING=1, OSO_SKI_LANDING=1 };
#define oso_mine_map() 0
#define oso_mine_active() 0
#define oso_mine_hero(so) 0
#define oso_mine_snapshot_pilot() 0
#define oso_ski_map() 0
#define oso_ski_active() 0
#define oso_ski_fixed(so,id,f,m) 0
#define oso_ski_snapshot_pilot() 0
#define oso_razor_recovery_physical() 0
#define oso_razor_recovery_active() 0
#define oso_razor_vehicle() NULL
#define oso_razor_pilot() 0
#define oso_razor_passengers() 0
#define oso_razor_publish_vehicle(out,tick) assert(0)
static char row[512];
static int capture(FILE *out,const char *fmt,...)
{
    va_list ap;
    assert(out==stdout && !row[0]);
    va_start(ap,fmt);
    int n=vsnprintf(row,sizeof row,fmt,ap);
    va_end(ap);
    assert(n>0 && n<(int)sizeof row && row[n-1]=='\n');
    row[n-1]=0;
    return n;
}
#define fprintf capture
#include "oso_vehicle_publish.h"
#undef fprintf

static void check_row(int phase,unsigned pilot,unsigned passengers)
{
    OsoVehicleFrame f;
    row[0]=0;
    oso_publish_vehicle(stdout,123);
    if (phase<0) { assert(!row[0]); return; }
    assert(oso_vehicle_decode(&f,row) && f.tick==123 && f.phase==(unsigned)phase);
    assert(f.pilot==pilot && f.passengers==passengers && f.owner==(pilot ? owners[pilot-1] : 0));
    if (phase) assert(f.id==shell.st.otObjectPersonalType+1 && f.family==shell.st.otObjectFamilyType &&
                      f.model==shell.st.otObjectModelType && f.animation==42 && f.hp==shell.st.ucHitPoints);
}

static void extended(void)
{
    for (unsigned i=1;i<6;i++) {
        const OsoShellProfile *p=oso_shell_profiles+i;
        start(0,14);
        strcpy(g_stEngineStructure.szLevelName,p->level);
        personal=p->personal;
        shell.st=(Std){p->id-1,p->family,p->model,GAM_C_Active,12,30};
        assert(!tick(&hero));
        good_basis=1;
        world.hFirstElementDyn=NULL;
        check_row(0,0,0);
        world.hFirstElementDyn=&shell;
        check_row(1,0,0);
        good_basis=0;
        check_row(-1,0,0);
        good_basis=1;
        edge(&shell,1,21);
        edge(&shell,21,13);
        assert(!oso_shell_active());
        personal="fhf_ObusKiVole";
        board(4);
        assert(!oso_shell_active());
        personal=p->personal;
        board(i%2 ? 11 : 4);
        assert(oso_shell_active() && !oso_shell_vehicle());
        check_row(1,0,0);
        sample(2,102,7,8);
        assert(tick(&shell) && route(&shell)==1 && route(guest+2)==-1);
        check_row(2,2,12);
        edge(&shell,18,6);
        assert(tick(&shell) && route(&shell)==2);
        if (p->id==14) {
            edge(&shell,6,13);
            assert(tick(&shell) && route(&shell)==2);
            check_row(2,2,12);
            edge(&shell,13,6);
        }
        deaths=8;
        g_stEngineStructure.g_hNextMainActor=&hero;
        bytes[183]=0;
        edge(&shell,6,i%2 ? 7 : 5);
        assert(!oso_shell_pilot() && route(&shell)==1);
        check_row(2,2,4);
        if (i==2) {
            edge(&shell,5,12); /* already loose, before Ray is installed */
            assert(!oso_shell_native_loss(&shell));
        }
        assert(tick(&hero) && !oso_shell_native_loss(&shell));
        check_row(0,0,0);
        if (i%2) {
            g_stEngineStructure.g_hNextMainActor=&shell;
            bytes[183]=1;
            edge(&shell,7,6);
        } else {
            for (int j=0;j<10;j++) assert(tick(&hero));
            assert(!tick(&hero));
            board(11);
            assert(tick(&shell) && route(&shell)==1);
            edge(&shell,18,6);
        }
        assert(tick(&shell) && route(&shell)==2);
        check_row(2,2,4);
        edge(&shell,6,12);
        g_stEngineStructure.g_hNextMainActor=&hero;
        edge(&shell,12,20);
        check_row(3,0,0);
        for (int j=0;j<33;j++) assert(tick(&hero));
        check_row(0,0,0);
        assert(oso_shell_native_loss(&shell) && !oso_shell_native_loss(&twin));
        bytes[183]=0;
        assert(!oso_shell_native_loss(&shell));
        bytes[183]=1;
        if (p->id==14) {
            strcpy(g_stEngineStructure.szLevelName,"Astro_10");
            assert(!oso_shell_active() && !oso_shell_native_loss(&shell));
        }
    }
}

int main(int argc,char **argv)
{
    flying(argc>1 ? argv[1] : NULL);
    sparse();
    boarding();
    landing();
    delayed_loss();
    guards();
    extended();
    oso_shell_reset();
    oso_seats_close(&seats);
    puts("PASS shell ride: native swap, pilot isolation, ownership, crash, safe return");
    return 0;
}
