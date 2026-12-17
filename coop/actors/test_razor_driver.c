/* Isolated C11 fixture. Real seat transactions, key durations and driver
 * pad identity; model the P75 mount and director readers at their API. */
#include <assert.h>
#include "oso_actor_io.h"

enum { GAM_C_Always=16,eDsgVarType_Boolean=0 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    void *h_SuperObject;
    unsigned otObjectPersonalType,ucMiscFlags,ucHitPoints,ucHitPointsMax,ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { unsigned behavior,rule,gate; void *link; } AI_tdstMind;
struct Actor { Std st; AI_tdstMind mind; unsigned active,reflex; };
typedef struct { unsigned bit; int lState; } IPT_tdstEntryElement;
typedef struct { int inertia; } OSO_Pad;
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static IPT_tdstEntryElement entries[15];
static struct {
    IPT_tdstEntryElement *d_stEntryElementArray;
    unsigned ulNumberOfEntryElement;
} IPT_g_hInputStructure={entries,15};
static struct Actor fixed[32],guest[4];
static unsigned oso_connected,dead,scene,host,installed,lost;
static unsigned long oso_owners[4];
static OsoSeats oso_native;
static struct { OsoSeats *seats; } oso_razor_party={&oso_native};
static OsoInputAge primary,oso_applied[4];
static uint64_t serial;
static unsigned published,passengers;
static int oso_director_host(void) { return host; }
static unsigned oso_active_roster(void) { return oso_connected; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return oso_connected&~dead; }
static unsigned long oso_owner_id(unsigned i) { return oso_owners[i]; }
static void *oso_player_actor(int seat)
{
    return oso_connected&oso_seat_bit(seat) ? oso_seat_actor(&oso_native,seat) : NULL;
}
static uint64_t oso_actor_generation(int seat)
{
    return oso_player_actor(seat) ? oso_native.slot[seat-1].lease : 0;
}
static unsigned oso_actor_keys(int seat) { return oso_native.slot[seat-1].current; }
static int oso_scene_active(void) { return scene; }
static Std *oso_std(struct Actor *a) { return &a->st; }
static int oso_reflex(struct Actor *a,unsigned r) { return a->reflex==r; }
static unsigned oso_bound_key(IPT_tdstEntryElement *e) { return e->bit; }
static void *oso_razor_recovery_vehicle(void)
{
    return installed && host && !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") &&
           fixed[24].active && fixed[24].mind.behavior==13 ? fixed+24 : NULL;
}
static int oso_razor_recovery_staged(struct Actor *a)
{
    return a->active && oso_extra_seat(&oso_native,a);
}
static void oso_razor_recovery_pilot_lost(void) { ++lost; }
static void *oso_mine_movie_find(unsigned id,unsigned family,unsigned model,int active)
{
    assert(active && ((id==25 && family==18 && model==23) || (id==28 && family==14 && model==25)));
    return fixed[id].active ? fixed+id : NULL;
}
static AI_tdstMind *oso_mine_movie_mind(struct Actor *a,unsigned count,unsigned from,
                                       unsigned to,unsigned fields,unsigned size)
{
    assert(count==4 && !from && ((a==fixed+25 && fields==13 && size==57) ||
                                (a==fixed+28 && fields==22 && size==45)));
    return a->mind.behavior==to ? &a->mind : NULL;
}
static int oso_mine_movie_link(AI_tdstMind *m,unsigned i,void *v)
{
    assert(i==(m==&fixed[25].mind ? 0u : 4u));
    return m->link==v;
}
static int oso_mine_movie_byte(AI_tdstMind *m,unsigned i,unsigned type,unsigned off,unsigned val)
{
    return i==3 && !type && off==42 && m->gate==val;
}
static int oso_mine_movie_rule(AI_tdstMind *m,unsigned i) { return m && m->rule==i; }
static int oso_vehicle_publish(FILE *out,unsigned long tick,struct Actor *a,
                               unsigned phase,unsigned pilot,unsigned long owner,unsigned others)
{
    assert(out==stdout && tick==981 && a==fixed+24 && phase==2 &&
           pilot && owner==oso_owner_id(pilot-1) && !(others&oso_seat_bit(pilot)));
    published=pilot;
    passengers=others;
    return 1;
}

static void oso_reset_pad(OSO_Pad *pad) { pad->inertia=0; }
static const OsoInputAge *oso_axis_sample(unsigned seat)
{
    return seat==1 ? &primary : oso_applied+seat-1;
}
static FILE *oso_actor_file(const char *name,const char *mode) { (void)name; (void)mode; return NULL; }
static int oso_shell_active(void) { return 0; }
static void oso_shell_connection(unsigned i,unsigned long o,unsigned long g)
{ (void)i; (void)o; (void)g; assert(0); }
#ifndef _WIN32
#define _stricmp strcmp
#endif
#define OSO_SHELL_RIDE_H
#include "oso_driver_pad.h"
#define OSO_ACTORS_IMPLEMENTATION
#define OSO_RAZOR_DRIVER_IMPLEMENTATION
#include "oso_razor_driver.h"

static void sample(unsigned seat,unsigned long seq,unsigned keys)
{
    OsoInputAge *a=seat==1 ? &primary : oso_applied+seat-1;
    *a=(OsoInputAge){.seq=seq,.generation=oso_socket_generation[seat-1],
                     .seen=1,.sampled=1,.valid=1,.raw=keys};
}

static void start(unsigned roster)
{
    oso_razor_driver_reset();
    oso_driver_reset();
    oso_connected=roster;
    dead=scene=lost=published=passengers=0;
    host=installed=1;
    serial=4;
    oso_native=(OsoSeats){.session=50,.revision=2,.local=1,.localLease=1};
    oso_native.hero=oso_native.ops.context=fixed+1;
    g_stEngineStructure.szLevelName="Rhop_10";
    g_stEngineStructure.g_hMainActor=fixed+24;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=200;
    for (unsigned i=0;i<32;i++)
        fixed[i]=(struct Actor){.st={fixed+i,i-1,0,9,10,0},.active=1};
    fixed[24].mind.behavior=13;
    fixed[24].reflex=3;
    fixed[25].mind=(AI_tdstMind){3,1,0,fixed+24};
    fixed[28].mind=(AI_tdstMind){1,1,1,fixed+24};
    for (unsigned i=0;i<4;i++) {
        oso_socket_generation[i]=oso_owners[i]=(roster&(1u<<i)) ? 101+i : 0;
        if (i && !oso_owners[i]) continue;
        guest[i]=(struct Actor){.st={guest+i,65536+i,GAM_C_Always,8,10,0},.active=1};
        oso_native.slot[i].actor=i ? guest+i : fixed+1;
        oso_native.slot[i].lease=i+1;
        sample(i+1,1,0);
    }
    entries[11]=(IPT_tdstEntryElement){32,-2};
}

static OsoSeatFrame prepare(void)
{
    OsoSeatFrame f;
    unsigned ready;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_actor_frame(&f,&oso_native,oso_connected|1u,dead,&serial);
    ready=f.ready;
    f.ready&=1u; /* staged by recovery */
    oso_razor_driver_prepare(&oso_native,&f,ready,oso_socket_generation);
    for (unsigned i=1;i<4;i++) if (oso_connected&(1u<<i)) f.keys[i]=oso_applied[i].raw;
    return f;
}
static void tick(void)
{
    OsoSeatFrame f=prepare();
    assert(oso_seats_apply(&oso_native,&f)==1);
    oso_razor_driver_applied(&f,&primary,oso_applied);
    assert(g_stEngineStructure.g_hMainActor==fixed+24 && oso_native.hero==fixed+1);
}
static int enter(unsigned id)
{
    unsigned mode;
    int route=oso_razor_driver_route(fixed+id,0,&mode);
    if (route>0) {
        oso_borrowed_pad=oso_razor_driver_borrow(fixed+id,route,mode);
        entries[11].lState=route==1 ? -2 : oso_seat_key(&oso_native,route,32);
    } else oso_borrowed_pad=NULL;
    oso_razor_driver_scope(fixed+id);
    return route;
}
static void source(unsigned id,unsigned expected)
{
    uint64_t lease=1;
    unsigned long owner=1,gen=1;
    assert(oso_razor_projectile_source(fixed+id,&lease,&owner,&gen)==expected);
    if (expected) {
        assert(lease==oso_actor_generation(expected) && owner==oso_owners[expected-1]);
        assert(gen==oso_socket_generation[expected-1]);
    } else assert(!lease && !owner && !gen);
}

static void delegation(void)
{
    for (unsigned mask=3;mask<=15;mask=2*mask+1) {
        start(mask);
        primary.generation=primary.sampled=0; /* legacy keyboard from boarding */
        tick();
        assert(oso_razor_vehicle()==fixed+24 && oso_razor_pilot()==1 && enter(24)==1);
        assert(oso_razor_publish_vehicle(stdout,981) && published==1 && passengers==mask-1);
        sample(1,2,32);
        primary.generation=primary.sampled=0; /* original keyboard */
        tick();
        assert(enter(24)==0 && enter(28)==0);
        entries[11].lState=1;
        assert(enter(25)==0);
        source(25,1);
        oso_razor_driver_scope(NULL);
        source(25,0);
        dead=1;
        assert(!oso_razor_pilot() && enter(24)==1 && enter(25)==1);
        sample(2,2,16|32|64|8);
        tick();
        assert(oso_razor_pilot()==2 && lost==1 && enter(24)==1 && enter(28)==1);
        sample(2,3,0);
        tick();
        assert(enter(25)==1 && entries[11].lState==-2); /* suppress release */
        dead=0;
        sample(2,4,16|32|64|8);
        tick();
        assert(oso_razor_publish_vehicle(stdout,981) && published==2 && passengers==mask-2);
        assert(enter(24)==2 && !oso_borrowed_pad->inertia);
        oso_borrowed_pad->inertia=19;
        assert(enter(28)==2 && !oso_borrowed_pad->inertia);
        assert(enter(25)==2 && entries[11].lState==1);
        source(25,2);
        source(24,0);
        fixed[25].mind.rule=2;
        source(25,0);
        fixed[25].mind.rule=1;
        entries[11].lState=2;
        source(25,0);
        entries[11].lState=1;
        oso_razor_driver_scope(NULL);
        source(25,0);
        tick();
        assert(enter(24)==2 && oso_borrowed_pad->inertia==19);
        assert(enter(25)==2 && entries[11].lState==2);
        source(25,0);
        assert(guest[1].st.ucHitPoints==8 && fixed[24].st.ucHitPoints==9);
    }
}

static void sparse(void)
{
    unsigned mode;
    start(12);
    tick();
    sample(3,2,32);
    tick();
    assert(oso_razor_pilot()==3 && oso_razor_passengers()==8 && enter(24)==3);
    assert(oso_razor_driver_route(fixed+25,0,&mode)==3);
    source(25,0); /* lookup alone is not a successful step */
    assert(enter(25)==3);
    source(25,3);
    fixed[25].mind.link=fixed+1;
    source(25,0);
    assert(enter(25)==1 && enter(24)==3);
    fixed[25].mind.link=fixed+24;
    fixed[25].mind.behavior=2;
    assert(enter(25)==1);
    fixed[28].mind.gate=0;
    assert(enter(28)==1);
    fixed[28].mind.gate=1;
    fixed[24].st.ulCustomBits=1u<<11;
    assert(enter(28)==1);
    fixed[24].st.ulCustomBits=0;
    assert(enter(28)==3 && enter(31)==0 && enter(1)==0);
    assert(oso_razor_driver_route(guest+2,-1,&mode)==-1);
    oso_owners[2]=120;
    assert(enter(24)==1 && !oso_razor_pilot());
    tick();
    assert(oso_razor_pilot()==4 && enter(24)==1);
    sample(4,2,4);
    tick();
    assert(enter(24)==4);
    oso_native.slot[3].lease++;
    assert(enter(24)==1 && !oso_razor_publish_vehicle(stdout,981));
}

static void freshness(void)
{
    start(6);
    tick();
    sample(2,2,8);
    tick();
    assert(enter(24)==2);
    oso_applied[1].age=15;
    tick();
    assert(enter(24)==1 && oso_razor_pilot()==2);
    sample(2,2,0);
    tick(); /* changed keys, repeated seq */
    sample(2,3,32);
    tick();
    assert(enter(25)==1);
    sample(2,4,0);
    tick();
    sample(2,5,32);
    tick();
    assert(enter(25)==2);
    source(25,2);
    oso_socket_generation[1]=0;
    source(25,0);
    assert(!oso_razor_pilot() && enter(24)==1);
    oso_socket_generation[1]=115;
    tick(); /* old mailbox */
    assert(enter(24)==1);
    sample(2,1,32);
    tick();
    assert(enter(25)==1);
    sample(2,2,0);
    oso_applied[1].age=1;
    tick();
    sample(2,3,8);
    tick();
    assert(enter(24)==1);
    sample(2,4,0);
    tick();
    sample(2,5,16|32);
    tick();
    assert(enter(24)==2 && enter(25)==2);
    source(25,2);
    oso_socket_generation[1]=102;
    sample(2,6,0);
    tick();
    assert(!oso_razor_pilot() && enter(24)==1);
}

static void timed_keyboard(void)
{
    start(15);
    tick();
    sample(1,2,5);
    primary.age=14;
    tick();
    assert(enter(24)==0);
    primary.age=15;
    tick();
    assert(enter(24)==1 && oso_razor_pilot()==1);
    for (unsigned seq=3;seq<=7;seq+=4) {
        /* Rejected TIMED input after expiry, then again while armed. */
        sample(1,seq,0);
        primary.generation=primary.sampled=0;
        tick();
        assert(enter(24)==1 && enter(25)==1 && enter(28)==1);
        sample(1,seq+1,37);
        tick();
        entries[11].lState=1;
        assert(enter(24)==1 && enter(25)==1 && enter(28)==1);
        source(25,0);
        assert(oso_razor_pilot()==1 && oso_razor_passengers()==14 && !lost);
        sample(1,seq+2,0);
        tick();
        assert(enter(24)==1 && enter(25)==1);
        sample(1,seq+3,37);
        tick();
        entries[11].lState=1;
        assert(enter(24)==0 && enter(25)==0);
        source(25,1);
    }
    start(3);
    primary.generation=primary.sampled=0;
    tick();
    sample(1,2,37); /* first measured command after untagged startup */
    tick();
    assert(enter(24)==1 && enter(25)==1);
    sample(1,3,0);
    tick();
    sample(1,4,8);
    tick();
    assert(enter(24)==0);
}

static void reserved_keyboard(void)
{
    start(3);
    oso_socket_generation[0]=115; /* already rotated before boarding */
    sample(1,1,0);
    tick();
    sample(1,2,8);
    tick();
    assert(enter(24)==0);
    oso_connected=2;
    oso_socket_generation[0]=0;
    tick();
    assert(lost==1 && oso_razor_pilot()==2 && enter(24)==1);
    oso_connected=3;
    oso_socket_generation[0]=115;
    sample(2,2,32);
    tick();
    assert(enter(24)==2 && !oso_razor_passengers());
    dead=2;
    tick();
    assert(!oso_razor_pilot() && enter(24)==1 && enter(28)==1);
    oso_socket_generation[0]=116;
    sample(1,1,0);
    primary.generation=primary.sampled=0;
    tick();
    sample(1,2,32);
    tick();
    assert(oso_razor_pilot()==1 && enter(25)==1);
    source(25,0);
    sample(1,3,0);
    tick();
    sample(1,4,32);
    tick();
    entries[11].lState=1;
    assert(enter(25)==0 && oso_actor_generation(1)==1);
    source(25,1);
}

static void invalidation(void)
{
    start(2);
    installed=0;
    tick();
    assert(!oso_razor_vehicle() && enter(24)==1 && enter(25)==1 && enter(28)==1);
    installed=1;
    tick();
    sample(2,2,32);
    tick();
    assert(enter(24)==2);
    OsoSeatFrame f=prepare();
    assert(oso_seats_apply(&oso_native,&f)==1);
    /* Simulate a failed apply which advanced tick but never committed. */
    assert(enter(24)==1 && !oso_razor_vehicle());
    sample(2,3,32);
    tick();
    assert(enter(25)==1);
    sample(2,4,0);
    tick();
    sample(2,5,32);
    tick();
    assert(enter(25)==2);
    scene=1;
    source(25,0);
    scene=0;
    assert(enter(24)==1);
    g_stEngineStructure.g_hNextMainActor=fixed+1;
    assert(!oso_razor_vehicle() && enter(24)==1);
    g_stEngineStructure.g_hNextMainActor=NULL;
    fixed[24].reflex=1;
    assert(!oso_razor_vehicle());
    fixed[24].reflex=3;
    fixed[24].st.ucHitPointsMax=111;
    assert(!oso_razor_vehicle() && !oso_razor_publish_vehicle(stdout,981));
    fixed[24].st.ucHitPointsMax=10;
    fixed[24].mind.behavior=12;
    assert(!oso_razor_vehicle() && !oso_razor_publish_vehicle(stdout,981));
    fixed[24].mind.behavior=13;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(!oso_razor_vehicle() && enter(24)==1);
    host=0;
    assert(enter(24)==0);
    host=1;
    g_stEngineStructure.szLevelName="Astro_10";
    assert(enter(24)==0);
    oso_razor_driver_reset();
    assert(!oso_razor_pilot() && !oso_razor_vehicle());
}

int main(void)
{
    (void)oso_driver_connections;
    delegation();
    sparse();
    freshness();
    timed_keyboard();
    reserved_keyboard();
    invalidation();
    puts("PASS Rhop_10 driver fixture");
    return 0;
}
