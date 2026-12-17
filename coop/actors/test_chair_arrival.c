/* Offline GameEng/Always boundary. Pass an optional Seat_11 .trace to
 * replay actual director events instead of the reduced recording below. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "oso_seats.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

typedef struct {
    char level[16], event[16], destination[16];
    long actor,family,model;
    int reflex;
    unsigned long from,to,group;
} OsoRule;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector pos; void *sector; unsigned long tick; unsigned hp; } OsoStand;
typedef int AI_tdstComport;
typedef struct { unsigned ulNbComport; void *p_stComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { AI_tdstIntelligence *p_stIntelligence; } Mind;
typedef struct { Mind *p_stMind; } Brain;
typedef struct { Brain *h_Brain; } tdstEngineObject;
static AI_tdstComport actions[45];
static AI_tdstScriptAI behaviors={45,actions}, *scripts=&behaviors;
static AI_tdstIntelligence intelligence={&scripts,actions};
static Mind mind={&intelligence};
static Brain brain={&mind};
static tdstEngineObject character={&brain};
enum { GAM_C_Active=4, GAM_C_Always=16, GAM_C_DesactivateAtAll=1 };
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned char ucMiscFlags,ucHitPoints,ucHitPointsMax;
} Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct { void *platform; int locked,swim,hanging; } DNM_tdstDynamics;
typedef struct Actor {
    struct Actor *hFatherDyn;
    Std st;
    DNM_tdstDynamics dyn;
    MTH3D_tdstVector pos;
    int busy,terminal,superimposed;
} HIE_tdstSuperObject;
static HIE_tdstSuperObject world,other,hero,chair,support,camera,guest[4],*gp_stDynamicWorld;
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
#define HIE_fn_hGetSuperObjectObject(p) (&character)
#define HIE_fn_SO_bIsSuperimposed(p) ((p)->superimposed)
#define DNM_M_bDynamicsIsComplexSize(d) (1)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->platform)
#define DNM_M_bDynamicsIsSwim(d) ((d)->swim)
#define DNM_M_bDynamicsIsHanging(d) ((d)->hanging)
static int host,oso_visit_started,oso_cut,oso_outer,oso_entry_actor,oso_final_group;
static unsigned roster,deaths,reflex,ground,spawned[4],dropped[4],fail;
static void *SECT_hFatherSector=&world,*resolved;
static OsoSeats seats;
static OsoSeatFrame frame;
static int oso_director_host(void) { return host; }
static int oso_director_map_equal(const char *a,const char *b) { return !_stricmp(a,b); }
static int oso_scene_active(void) { return oso_cut; }
static int oso_life_wiped(void) { return roster && (roster&deaths)==roster; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static int oso_hero_terminal(HIE_tdstSuperObject *p) { return p->terminal; }
static Std *oso_std(HIE_tdstSuperObject *p) { return &p->st; }
static int oso_reflex(void *p,unsigned id) { return p==&hero && id==reflex; }
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *p) { return &p->dyn; }
static int oso_rider_linked(DNM_tdstDynamics *d) { return d->locked || d->platform; }
static int oso_has_interaction(HIE_tdstSuperObject *p) { return p->busy; }
static int oso_life_floor(HIE_tdstSuperObject *p,OsoStand *out)
{
    assert(p==&hero);
    *out=(OsoStand){p->pos,&world,g_stEngineStructure.stEngineTimer.ulTrameNumber-1,p->st.ucHitPoints};
    return ground && !p->busy;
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
    unsigned live=roster&~deaths;
    for (unsigned i=0;i<4;i++) {
        HIE_tdstSuperObject *p=oso_player_actor(i+1);
        if (!p || p->terminal || !p->st.ucHitPoints ||
            (active && !(p->st.ucMiscFlags&GAM_C_Active))) live&=~(1u<<i);
    }
    return live;
}
#include "oso_chair_arrival.h"

typedef struct { unsigned long at; OsoRule edge; } Event;
#define H(t,r,a,b) {t,{"Seat_11","","",1,0,0,r,a,b,0}}
#define V(t,a,b) {t,{"Seat_11","","",44,28,35,0,a,b,0}}
#define C(t,a,b) {t,{"Seat_11","","",51,30,40,0,a,b,0}}
#define S(t,a,b) {t,{"Seat_11","","",50,30,39,0,a,b,0}}
static Event events[256]={
    H(1,1,1,14),V(1,1,4),H(2,0,1,10),H(2,0,10,11),H(2,1,14,2),
    C(75,1,4),H(75,1,2,14),H(75,0,11,10),C(75,4,2),H(75,0,10,26),H(75,1,14,12),S(75,1,2),
    V(172,4,2),S(176,2,3),C(178,2,3),H(184,0,26,10),H(184,1,12,14),H(184,0,10,4),
    H(184,1,14,5),H(184,0,4,27),H(198,0,27,3),H(198,1,5,3),
    H(243,0,3,41),H(243,1,3,1),H(243,0,41,2),H(243,1,1,4),
    V(297,2,5),V(360,5,6),V(423,6,7),V(548,7,3)
};
static unsigned next_event;
static void recording(const char *path)
{
    FILE *f=fopen(path,"r");
    char line[256];
    unsigned n=0;
    assert(f);
    memset(events,0,sizeof events);
    while (fgets(line,sizeof line,f)) {
        Event ev={0};
        OsoRule *r=&ev.edge;
        if (strncmp(line,"EDGE ",5)) continue;
        assert(sscanf(line,"EDGE %lu %15s %ld %ld %ld %d %lu %lu",&ev.at,r->level,
               &r->actor,&r->family,&r->model,&r->reflex,&r->from,&r->to)==8);
        assert(n+1<sizeof events/sizeof *events);
        events[n++]=ev;
    }
    assert(!ferror(f) && n);
    fclose(f);
}
static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    unsigned i=seat-1;
    assert(ctx==&hero && lease && i && i<4);
    if (fail==seat) return NULL;
    ++spawned[i];
    guest[i]=hero; /* includes the copied MEC pointer, not the actual parent */
    guest[i].hFatherDyn=&world;
    guest[i].st.ucMiscFlags|=GAM_C_Always;
    return guest+i;
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==&hero && seat>1 && actor==guest+seat-1);
    ++dropped[seat-1];
}
static void start(unsigned mask)
{
    OsoSeatOps ops={&hero,spawn,drop};
    oso_seats_close(&seats);
    oso_chair_reset();
    memset(spawned,0,sizeof spawned);
    memset(dropped,0,sizeof dropped);
    gp_stDynamicWorld=resolved=&world;
    hero=(HIE_tdstSuperObject){&world,{0,0,0,GAM_C_Active,12,30}};
    chair=(HIE_tdstSuperObject){&world,{50,30,40,GAM_C_Active,0,0}};
    strcpy(g_stEngineStructure.szLevelName,"seat_11");
    g_stEngineStructure.g_hMainActor=&hero;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=0;
    next_event=deaths=ground=fail=oso_cut=0;
    intelligence.p_stCurrentComport=actions;
    host=oso_visit_started=reflex=1;
    assert(oso_seats_open(&seats,ops,&hero,1,1,1,1));
    roster=mask;
    frame=(OsoSeatFrame){.session=1,.revision=1};
}
static unsigned step(void)
{
    unsigned long t=++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    unsigned hold;
    frame.occupied=frame.ready=roster|1u;
    frame.tick=seats.tick+1;
    for (unsigned i=0;i<4;i++) {
        if (!(frame.occupied&(1u<<i))) frame.lease[i]=0;
        else if (!frame.lease[i]) frame.lease[i]=i+1;
        frame.keys[i]=1;
    }
    hold=oso_chair_prepare(&seats,&frame);
    frame.ready&=~hold;
    assert(oso_seats_apply(&seats,&frame)==(fail ? -2 : 1));
    for (unsigned i=1;i<4;i++) {
        OsoSeat *p=&seats.slot[i];
        if (p->actor && p->restore_hp) {
            guest[i].st.ucHitPoints=p->restore_hp;
            guest[i].st.ucHitPointsMax=p->restore_max;
            p->restore_hp=p->restore_max=0;
        }
    }
    while (events[next_event].at==t) {
        OsoRule *r=&events[next_event++].edge;
        void *actor=r->actor==1 ? &hero : r->actor==44 ? &camera :
                    r->actor==50 ? &support : r->actor==51 ? &chair : &other;
        if (actor==&hero) {
            if (r->reflex) reflex=(unsigned)r->to;
            else intelligence.p_stCurrentComport=actions+r->to-1;
        }
        oso_chair_edge(actor,r);
    }
    if (t==2) {
        hero.hFatherDyn=hero.dyn.platform=&chair;
        hero.dyn.locked=1;
    } else if (t==184) {
        hero.hFatherDyn=&world;
        hero.dyn=(DNM_tdstDynamics){0};
    } else if (t==243) {
        ground=1;
        hero.pos=(MTH3D_tdstVector){189.446f,-420.448f,-218.919f};
    }
    return hold;
}
static void through(unsigned long end)
{
    while (g_stEngineStructure.stEngineTimer.ulTrameNumber<end) {
        unsigned mask=step();
        int held=g_stEngineStructure.stEngineTimer.ulTrameNumber>=3;
        assert(mask==(held ? 14u : 0u) && !!oso_chair_active()==held);
        for (unsigned i=1;i<4;i++) if (oso_player_actor(i+1))
            assert(seats.slot[i].current==(held ? 0u : 1u));
    }
}
static void arrival(void)
{
    start(15);
    through(178);
    assert(hero.hFatherDyn==&chair);
    guest[1].st.ucHitPoints=7;
    guest[1].st.ucHitPointsMax=21;
    through(243);
    assert(hero.hFatherDyn==&world && reflex==4 && !dropped[1]);
    through(548);
    assert(!dropped[1] && !dropped[2] && !dropped[3]);
    assert(!step() && !oso_chair_active());
    for (unsigned i=1;i<4;i++) {
        assert(spawned[i]==2 && dropped[i]==1 && oso_actor_generation(i+1)==i+1);
        assert(!oso_cp_distance(guest[i].pos,hero.pos) && !oso_rider_linked(&guest[i].dyn));
        assert(oso_seat_key(&seats,i+1,1)==1);
    }
    assert(guest[1].st.ucHitPoints==7 && guest[1].st.ucHitPointsMax==21);
    for (unsigned i=0;i<400;i++) assert(!step() && dropped[1]==1);
}
static void reconnect(void)
{
    start(2); /* vacant canonical seat */
    through(80);
    roster=10;
    frame.lease[3]=UINT64_C(0x100000004);
    through(100);
    assert(guest[3].dyn.platform==&chair && guest[3].hFatherDyn==&world);
    roster=8;
    through(120);
    roster=10;
    through(155);
    assert(guest[1].dyn.platform==&chair);
    roster=14;
    through(330);
    oso_seat_remove(&seats,2);
    frame.lease[2]=UINT64_C(0x200000003);
    through(548);
    guest[2].st.ucHitPoints=3;
    fail=4;
    assert(!step() && !oso_chair_active() && !oso_player_actor(2));
    assert(seats.slot[2].restore_hp==3 && seats.slot[2].lease==UINT64_C(0x200000003));
    fail=0;
    assert(!step() && guest[2].st.ucHitPoints==3 && !oso_cp_distance(guest[3].pos,hero.pos));
    assert(oso_actor_generation(4)==UINT64_C(0x100000004) && !oso_player_actor(1));
}
static void invalid(void)
{
    OsoRule failure={"Seat_11","","",1,0,0,0,26,22,0};
    start(15); through(2); chair.st.otObjectModelType=39; assert(!step());
    start(15); through(2); hero.dyn.platform=NULL; assert(!step());
    start(15); through(2); host=0; assert(!step());
    start(15); through(2); strcpy(g_stEngineStructure.szLevelName,"Seat_10"); assert(!step());
    start(15); through(76); hero.hFatherDyn=&world; assert(!step());
    start(15); through(179); oso_chair_edge(&hero,&failure); assert(!step());
    start(15); through(184); hero.dyn.locked=1; assert(!step());
    start(15); through(240); gp_stDynamicWorld=&other; assert(!oso_chair_active() && !step());
    start(15); through(243); oso_cut=1; assert(!oso_chair_active() && !step());
    start(15); through(300); oso_chair_reset(); assert(!step());
    start(15); through(548); hero.terminal=1; assert(!oso_chair_active() && !step());
    start(15); through(548); deaths=1; assert(!step() && !dropped[1]);
    start(15); through(548);
    deaths=2; guest[2].terminal=1; guest[3].st.ucHitPoints=0;
    assert(!step() && !dropped[1] && !dropped[2] && !dropped[3] && deaths==2);
    start(15); through(548);
    guest[1].hFatherDyn=&chair; guest[2].busy=1; guest[3].dyn.platform=&other;
    assert(!step() && !dropped[1] && !dropped[2] && !dropped[3]);
}
static void stability(void)
{
    start(15); through(548);
    ground=0; assert(step()==14);
    ground=1; resolved=&other; assert(step()==14);
    resolved=&world; intelligence.p_stCurrentComport=actions+2; assert(step()==14);
    intelligence.p_stCurrentComport=actions+1;
    for (unsigned i=0;i<11;i++) assert(step()==14);
    hero.pos.xX+=1;
    for (unsigned i=0;i<11;i++) assert(step()==14);
    --hero.st.ucHitPoints;
    for (unsigned i=0;i<11;i++) assert(step()==14);
    assert(!dropped[1] && !step() && dropped[1]==1);
    start(15); through(548); ground=0;
    for (unsigned i=0;i<200;i++) step();
    assert(!oso_chair_active() && !dropped[1]);
}
int main(int argc,char **argv)
{
    if (argc>1) recording(argv[1]);
    arrival();
    reconnect();
    invalid();
    stability();
    oso_seats_close(&seats);
    puts("P13 Seat_11: staged ride, camera release, leases, damage and landing passed");
    return 0;
}
