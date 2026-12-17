/* Isolated C11 fixture. Use real seat frames/leases and model the director's
 * existing fixed-actor and typed-field readers at their interface. */
#include <assert.h>
#include <string.h>
#include "../actors/oso_actor_io.h"

enum { GAM_C_Always=16, GAM_C_DesactivateAtAll=1,
       eDsgVarType_Boolean=0, eDsgVarType_0To255=2 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    HIE_tdstSuperObject *h_SuperObject;
    unsigned otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPointsMax,ulCustomBits;
} Std,*MS_tdxHandleToStandardGame;
typedef struct {
    unsigned count,from,to,rule;
    void *links[61];
    unsigned char mounted;
} AI_tdstMind;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn;
    Std st;
    AI_tdstMind mind;
    int attached,linked,interaction,removed;
};
typedef struct {
    const char *level;
    unsigned actor,family,model,reflex,from,to;
} OsoRule;
static struct Actor root,inactive,a[56],guest[4];
static HIE_tdstSuperObject *gp_stDynamicWorld=&root,*gp_stInactiveDynamicWorld=&inactive;
static struct {
    const char *szLevelName;
    void *g_hMainActor,*g_hNextMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static unsigned oso_outer,oso_final_group,oso_entry_actor,oso_cut,oso_visit_started=1;
static unsigned host=1,wipe,live,owner[4];
static OsoSeats seats;
static int oso_director_host(void) { return host; }
static int oso_life_wiped(void) { return wipe; }
static unsigned oso_scene_id(void) { return oso_cut; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static unsigned oso_owner_id(unsigned i) { return owner[i]; }
static void *oso_player_actor(unsigned seat) { return oso_seat_actor(&seats,seat); }
static uint64_t oso_actor_generation(unsigned seat) { return seats.slot[seat-1].lease; }
static Std *oso_std(struct Actor *so) { return &so->st; }
static int HIE_fn_SO_bIsSuperimposed(struct Actor *so) { return so->attached; }
static int oso_has_interaction(struct Actor *so) { return so->interaction; }
static struct Actor *oso_life_dyn(struct Actor *so) { return so; }
static int oso_rider_linked(struct Actor *so) { return so->linked; }
static struct Actor *oso_mine_movie_find(unsigned id,unsigned family,unsigned model,int active)
{
    struct Actor *so=&a[id];
    (void)active;
    return !so->removed && so->st.otObjectFamilyType==family &&
           so->st.otObjectModelType==model ? so : NULL;
}
static AI_tdstMind *oso_mine_movie_mind(struct Actor *so,unsigned count,unsigned from,
                                      unsigned to,unsigned fields,unsigned size)
{
    AI_tdstMind *m=&so->mind;
    assert((so==a+20 && fields==71 && size==359) || (so==a+51 && fields==120 && size==4147) ||
           (so==a+24 && fields==46 && size==190));
    return m->count==count && (!from || m->from==from) && (!to || m->to==to) ? m : NULL;
}
static int oso_mine_movie_link(AI_tdstMind *m,unsigned i,void *expected)
{
    return expected && m->links[i]==expected;
}
static int oso_mine_movie_rule(AI_tdstMind *m,unsigned r) { return m->rule==r; }
static int oso_mine_movie_byte(AI_tdstMind *m,unsigned i,unsigned type,unsigned offset,int value)
{
    if (m==&a[51].mind) return type==2 && i==14 && offset==4141 && value==24;
    return !type && ((i==1 && offset==188 && value==1) || (i==17 && offset==185 && value==1) ||
                     (i==32 && offset==183 && value==m->mounted));
}
#include "oso_razor_party.h"

static void fixed(unsigned id,unsigned family,unsigned model,unsigned count)
{
    a[id].st=(Std){a+id,id-1,family,model,4,30,0};
    a[id].mind.count=count;
}

static void setup(unsigned mask)
{
    oso_razor_party_reset();
    memset(a,0,sizeof a);
    memset(guest,0,sizeof guest);
    live=mask;
    seats=(OsoSeats){0};
    seats.hero=seats.ops.context=a+1;
    seats.session=8;
    seats.revision=seats.localLease=1;
    seats.local=1;
    seats.slot[0].actor=a+1;
    seats.slot[0].lease=1;
    fixed(1,0,0,46);
    fixed(20,16,19,25);
    a[20].mind.to=24;
    a[20].mind.links[60]=a+24;
    fixed(51,15,39,9);
    fixed(24,17,22,21);
    fixed(25,18,23,4);
    fixed(37,24,31,2);
    fixed(49,15,38,3);
    a[51].mind.links[3]=a+1;
    a[51].mind.links[4]=a+37;
    a[51].mind.links[5]=a+49;
    a[51].mind.links[44]=a+20;
    a[51].mind.links[45]=a+24;
    a[51].mind.links[46]=a+25;
    for (unsigned i=0;i<4;i++) {
        owner[i]=(mask&(1u<<i)) ? 100+i : 0;
        if (!i || !owner[i]) continue;
        guest[i].st=(Std){guest+i,65536+i,0,0,4|GAM_C_Always,30,0};
        guest[i].hFatherDyn=&root;
        seats.slot[i].actor=guest+i;
        seats.slot[i].lease=i+1;
    }
    g_stEngineStructure.szLevelName="Rhop_10";
    g_stEngineStructure.g_hMainActor=a+1;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=9508;
    assert(oso_razor_party_template(&seats,a+1)==a+1);
}

static void edge(unsigned id,unsigned from,unsigned to,unsigned rule)
{
    Std *st=&a[id].st;
    OsoRule e={"Rhop_10",id,st->otObjectFamilyType,st->otObjectModelType,0,from,to};
    a[id].mind.from=from;
    a[id].mind.to=to;
    a[id].mind.rule=rule;
    oso_razor_party_edge(a+id,&e,a[id].mind.count);
}

static void play(void)
{
    edge(51,1,6,4);
    assert(!oso_razor_party_active());
    g_stEngineStructure.stEngineTimer.ulTrameNumber++;
    a[1].st.ulCustomBits=0x12000;
    edge(51,6,4,1);
}

static void board(void)
{
    play();
    a[1].st.ulCustomBits=0;
    edge(51,4,2,3);
    assert(oso_razor_party_active());
    a[51].mind.rule=4;
    a[24].mind.to=1;
    oso_razor_party_activate(a+51,a+24);
    a[51].removed=1;
    assert(oso_razor_party_staged(guest+1));
}

int main(void)
{
    for (unsigned mask=3;mask<=15;mask=2*mask+1) {
        OsoSeatFrame f;
        uint64_t serial=4;
        setup(mask);
        play();
        assert(oso_razor_party_active() && !oso_razor_party_staged(a+1));
        assert(!oso_razor_party_staged(a+24) && !oso_razor_party_staged(a+37));
        oso_actor_frame(&f,&seats,mask,0,&serial);
        for (unsigned i=0;i<4;i++) f.keys[i]=32;
        assert(oso_razor_party_prepare(&seats,&f) && f.ready==1 && f.occupied==mask);
        assert(oso_seats_apply(&seats,&f)==1 && seats.slot[0].current==32);
        for (unsigned i=1;i<4;i++) {
            assert(!!oso_razor_party_staged(guest+i)==!!(mask&(1u<<i)));
            assert(!seats.slot[i].current && seats.slot[i].lease==f.lease[i]);
        }
        edge(49,3,2,2);
        assert(oso_razor_party_active());
        edge(51,4,8,2); /* unsupported skip */
        assert(!oso_razor_party_active());
    }
    setup(14); /* fixed Ray is still required without a P1 owner */
    play();
    assert(oso_razor_party_staged(guest+3));
    guest[3].linked=1;
    assert(!oso_razor_party_staged(guest+3));
    guest[3].linked=0;
    live&=~8u;
    assert(!oso_razor_party_staged(guest+3));
    owner[1]=0;
    assert(!oso_razor_party_staged(guest+1));
    assert(oso_razor_party_staged(guest+2));
    seats.revision++;
    assert(!oso_razor_party_active());
    setup(11);
    play();
    {
        OsoSeatFrame f;
        uint64_t serial=4;
        oso_actor_frame(&f,&seats,11,0,&serial);
        f.lease[3]=++serial; /* stale frame for a replacement */
        assert(oso_razor_party_prepare(&seats,&f) && f.ready==9);
        f.ready=11;
        f.tick++;
        assert(oso_razor_party_prepare(&seats,&f) && f.ready==11);
    }
    guest[3].attached=1;
    assert(!oso_razor_party_staged(guest+3));
    guest[3].attached=0;
    guest[3].interaction=1;
    assert(!oso_razor_party_staged(guest+3));
    guest[3].interaction=0;
    assert(oso_razor_party_staged(guest+3));
    wipe=1;
    assert(!oso_razor_party_active());
    wipe=0;
    g_stEngineStructure.szLevelName="Mine_10";
    assert(!oso_razor_party_active() && oso_razor_party_template(&seats,a+1)==a+1);
    g_stEngineStructure.szLevelName="Rhop_10";
    assert(!oso_razor_party_active());
    setup(3);
    a[20].mind.to=19;
    play();
    assert(!oso_razor_party_active());
    setup(3);
    a[51].mind.links[44]=a+24;
    play();
    assert(!oso_razor_party_active());
    setup(3);
    a[51].mind.links[3]=guest+1;
    play();
    assert(!oso_razor_party_active());
    setup(3);
    a[51].mind.links[45]=a+52;
    play();
    assert(!oso_razor_party_active());
    setup(3);
    play();
    a[20].removed=1;
    assert(oso_razor_party_staged(guest+1));
    a[1].st.ulCustomBits=0;
    assert(!oso_razor_party_active());
    setup(3);
    board();
    edge(24,1,21,2);
    assert(oso_razor_party_active());
    a[24].mind.mounted=1;
    g_stEngineStructure.g_hNextMainActor=a+24;
    edge(24,21,13,1);
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.g_hMainActor=a+24;
    g_stEngineStructure.stEngineTimer.ulTrameNumber+=2;
    assert(!oso_razor_party_template(&seats,a+24) && !oso_razor_party_active());
    setup(3);
    board();
    edge(24,1,13,2); /* no queued main, no mounted flag */
    assert(!oso_razor_party_active() && !oso_razor_party_template(&seats,a+24));
    setup(3);
    board();
    a[24].mind.mounted=1;
    g_stEngineStructure.g_hNextMainActor=a+24;
    edge(24,1,13,2);
    assert(oso_razor_party_active() && !oso_razor_party_template(&seats,a+24));
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.g_hMainActor=a+24;
    g_stEngineStructure.stEngineTimer.ulTrameNumber++;
    assert(oso_razor_party_template(&seats,a+24)==a+1);
    assert(oso_razor_party_staged(guest+1) && g_stEngineStructure.g_hMainActor==a+24);
    a[24].mind.mounted=0;
    assert(!oso_razor_party_staged(guest+1) && !oso_razor_party_template(&seats,a+24));
    a[24].mind.mounted=1;
    assert(!oso_razor_party_active() && !oso_razor_party_template(&seats,a+24));
    setup(3);
    play();
    gp_stDynamicWorld=&inactive;
    assert(!oso_razor_party_active() && oso_razor_party_template(&seats,a+1)==a+1);
    gp_stDynamicWorld=&root;
    assert(!oso_razor_party_active());
    return 0;
}
