/* Standalone synthetic host. Real seat allocation/replacement, fake engine
 * and director inputs. The fall counter is a mechanics spy, not game physics. */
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
    long actor, family, model;
    int reflex;
    unsigned long from, to, group;
} OsoRule;
enum { GAM_C_Always=16, GAM_C_Active=4, GAM_C_DesactivateAtAll=1 };
enum { GAM_C_CustBitNoAI=0x10000 };
typedef struct { unsigned ucHitPoints, ucHitPointsMax, ucMiscFlags, ulCustomBits; } Std;
typedef Std *MS_tdxHandleToStandardGame;
typedef struct {
    void *hFatherDyn;
    Std st;
    unsigned ai, falls;
} HIE_tdstSuperObject;
static HIE_tdstSuperObject hero, pool[4];
static int world, other;
static void *gp_stDynamicWorld=&world;
static struct {
    char szLevelName[16];
    HIE_tdstSuperObject *g_hMainActor;
    struct { unsigned long ulTrameNumber; } stEngineTimer;
} g_stEngineStructure;
static OsoSeats seats;
static OsoSeatFrame frame;
static unsigned roster, dead, pending, terminal, fighters=15;
static int host=1, locked=1, oso_visit_started=1;
static long oso_movie_actor, oso_entry_actor;
static unsigned long oso_cut, published, oso_cut_group, oso_outer, oso_final_group;
static const char *oso_scene_destination;
static int oso_director_host(void) { return host; }
static unsigned long oso_scene_id(void) { return published; }
static int oso_reflex(void *actor,unsigned id) { return actor==&hero && locked && id==14; }
static Std *oso_std(HIE_tdstSuperObject *so) { return &so->st; }
static int oso_director_map_equal(const char *a,const char *b) { return !_stricmp(a,b); }
static int oso_same_edge(const OsoRule *a,const OsoRule *b)
{
    return oso_director_map_equal(a->level,b->level) && a->actor==b->actor &&
           a->family==b->family && a->model==b->model && a->reflex==b->reflex &&
           a->from==b->from && a->to==b->to;
}
static void *oso_player_actor(int seat)
{
    return (roster & oso_seat_bit(seat)) ? oso_seat_actor(&seats,seat) : NULL;
}
static uint64_t oso_actor_generation(int seat)
{
    return oso_player_actor(seat) ? seats.slot[seat-1].lease : 0;
}
static unsigned oso_campaign_live(unsigned active)
{
    unsigned mask=roster & fighters & ~(dead|pending|terminal);
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *so=oso_player_actor(i+1);
        if (!so || !so->st.ucHitPoints || (so->st.ucMiscFlags&GAM_C_DesactivateAtAll) ||
            (active && !(so->st.ucMiscFlags&GAM_C_Active))) mask&=~(1u<<i);
    }
    return mask;
}
static int chair_active;
static int oso_chair_active(void) { return chair_active; }
static unsigned keys[4], space=32, jump=16, reserved, paused, reconnecting;
static unsigned oso_bound_key(void *entry) { return entry ? *(unsigned *)entry : 0; }
static unsigned oso_actor_keys(int seat) { return keys[seat-1]; }
static unsigned long oso_owner_id(unsigned i) { return (roster|reserved)&(1u<<i) ? i+1 : 0; }
static int oso_reconnecting(void) { return reconnecting; }
static int oso_party_paused(void) { return paused; }
static int oso_life_wiped(void) { return roster && !(roster&~dead); }
static unsigned long prompt;
static unsigned long oso_vulca_prompt(void) { return prompt; }
#include "oso_cinematic_hold.h"

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    HIE_tdstSuperObject *so=pool+seat-1;
    assert(ctx==&hero && lease && seat>=2 && seat<=4);
    *so=(HIE_tdstSuperObject){&world,{12,12,GAM_C_Active|GAM_C_Always}};
    return so; /* intentionally reuse the very same address on replacement */
}
static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==&hero && actor==pool+seat-1);
}
static void join(unsigned mask,uint64_t fourth)
{
    roster=mask;
    frame.occupied=frame.ready=mask|1u; /* native template survives sparse P1 */
    frame.lease[0]=1;
    frame.lease[1]=(mask&2) ? 2 : 0;
    frame.lease[2]=(mask&4) ? 3 : 0;
    frame.lease[3]=(mask&8) ? fourth : 0;
    ++frame.tick;
    assert(oso_seats_apply(&seats,&frame)==1);
}
static const OsoRule jail={"Jail_10","SCENE","",15,12,14,0,6,4,0};
static const OsoRule end={"end_10","SCENE_TO_EXIT","staff_10",12,10,11,0,1,5,1};
static const OsoRule staff={"staff_10","SCENE","",17,12,16,0,6,4,0};
static void begin(const OsoRule *edge,unsigned long tick,unsigned long token)
{
    memcpy(g_stEngineStructure.szLevelName,edge->level,sizeof edge->level);
    g_stEngineStructure.stEngineTimer.ulTrameNumber=tick;
    oso_movie_actor=edge->group ? 0 : edge->actor;
    oso_scene_destination=edge->destination[0] ? edge->destination : NULL;
    oso_cut_group=edge->group;
    oso_cut=published=token;
    oso_cinematic_scene(edge);
}
static int run(HIE_tdstSuperObject *so)
{
    int held;
    oso_cinematic_step(so);
    ++so->ai;
    held=oso_cinematic_hold(so);
    if (!held) ++so->falls;
    oso_cinematic_step(NULL);
    assert(!oso_cinematic_hold(so));
    return held;
}
static void openings(void)
{
    HIE_tdstSuperObject npc={&world,{12,12,GAM_C_Active|GAM_C_Always}};
    const OsoRule *edges[]={&jail,&end,&staff};
    unsigned long ticks[]={3,1,2};
    join(15,4);
    for (int i=0;i<3;i++) {
        begin(edges[i],ticks[i],211+i);
        assert(!run(&hero) && !run(&npc));
        for (unsigned t=0;t<500;t++) {
            ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
            for (int j=1;j<=3;j++) assert(run(pool+j));
        }
        for (int j=1;j<=3;j++) {
            assert(pool[j].ai==500u*(i+1) && !pool[j].falls && pool[j].st.ucHitPoints==12);
        }
        oso_cinematic_scene(NULL);
        assert(!oso_cinematic_hold(pool+3));
    }
}
static void sparse_and_replacement(void)
{
    HIE_tdstSuperObject *p4=pool+3;
    join(0,0);
    begin(&jail,3,80);
    g_stEngineStructure.stEngineTimer.ulTrameNumber=400;
    join(8,4);
    assert(!oso_player_actor(1) && run(p4));
    join(10,4);
    assert(run(pool+1) && !run(pool+2) && run(p4));
    oso_cinematic_step(p4);
    join(10,UINT64_C(0x100000004));
    assert(oso_player_actor(4)==p4 && !oso_cinematic_hold(p4));
    assert(run(p4));
    oso_cinematic_step(p4);
    join(2,0);
    assert(!oso_cinematic_hold(p4) && run(pool+1));
    join(8,42);
    assert(run(p4));
    oso_cinematic_step(p4);
    seats.slot[3].actor=pool+2;
    assert(!oso_cinematic_hold(p4) && !oso_cinematic_hold(pool+2));
    seats.slot[3].actor=p4;
    seats.slot[3].lease=0;
    assert(!run(p4));
    seats.slot[3].lease=42;
}
static void exclusions(void)
{
    HIE_tdstSuperObject *p=pool+3;
    OsoRule bad=jail;
    begin(&jail,3,0);
    assert(!run(p));
    begin(&jail,30,1);
    assert(!run(p));
    bad.model=16; begin(&bad,3,1); assert(!run(p));
    bad=jail; bad.family++; begin(&bad,3,1); assert(!run(p));
    bad=jail; bad.actor++; begin(&bad,3,1); assert(!run(p));
    bad=jail; bad.reflex=1; begin(&bad,3,1); assert(!run(p));
    bad=jail; bad.from=5; begin(&bad,3,1); assert(!run(p));
    bad=jail; bad.to=6; begin(&bad,3,1); assert(!run(p));
    bad=jail; memcpy(bad.level,"Jail_20",8); begin(&bad,3,1); assert(!run(p));
    bad=end; bad.group=2; begin(&bad,1,2); assert(!run(p));
    bad=end; bad.destination[7]='1'; begin(&bad,1,2); assert(!run(p));
    bad=end; bad.from=5; bad.to=4; begin(&bad,2,2); assert(!run(p));
    /* The reviewed exit starts before the hero's 1 -> 14 on frame 1. */
    locked=0;
    begin(&end,1,3);
    assert(!run(p));
    locked=1;
    assert(run(p));
    oso_scene_destination=NULL; assert(!run(p));
    begin(&staff,2,4);
    oso_movie_actor=15; assert(!run(p)); oso_movie_actor=17;
    host=0; assert(!run(p)); host=1;
    locked=0; assert(!run(p)); locked=1;
    oso_outer=9; assert(!run(p)); oso_outer=0;
    fighters=0; assert(!run(p)); fighters=15;
    dead=8; assert(!run(p)); dead=0;
    terminal=8; assert(!run(p)); terminal=0;
    p->st.ucMiscFlags=GAM_C_Active; assert(!run(p));
    p->st.ucMiscFlags=GAM_C_Always; assert(!run(p));
    p->st.ucMiscFlags|=GAM_C_Active;
    p->hFatherDyn=&other; assert(!run(p)); p->hFatherDyn=&world;
    p->st.ucHitPointsMax=0; assert(!run(p)); p->st.ucHitPointsMax=12;
    assert(run(p));
}
static void release_and_damage(void)
{
    HIE_tdstSuperObject *p=pool+3;
    begin(&staff,2,101);
    oso_cinematic_step(p);
    p->st.ucHitPoints=7;
    assert(oso_cinematic_hold(p) && p->st.ucHitPoints==7);
    pending=8;
    assert(!oso_cinematic_hold(p) && pending==8);
    pending=0;
    p->st.ucHitPoints=0;
    assert(!oso_cinematic_hold(p) && !p->st.ucHitPoints);
    p->st.ucHitPoints=7;
    oso_cinematic_step(p);
    g_stEngineStructure.g_hMainActor=pool+1;
    assert(!oso_cinematic_hold(p));
    g_stEngineStructure.g_hMainActor=&hero;
    oso_cinematic_step(p);
    gp_stDynamicWorld=&other;
    p->hFatherDyn=&other;
    assert(!oso_cinematic_hold(p) && !run(p));
    gp_stDynamicWorld=p->hFatherDyn=&world;
    oso_cinematic_step(p);
    published=0; assert(!oso_cinematic_hold(p));
    published=oso_cut=102; assert(!run(p)); /* new token, same controller */
    begin(&jail,3,103);
    oso_cinematic_step(p);
    oso_cinematic_scene(NULL);
    assert(!oso_cinematic_hold(p) && !run(p)); /* same address and token after reset */
    begin(&jail,3,104);
    assert(run(p));
    published=oso_cut=0;
    unsigned before=p->falls;
    for (int i=0;i<500;i++) assert(!run(p));
    assert(p->falls==before+500 && p->st.ucHitPoints==7);
}
static void recap(void)
{
    OsoRule start={"Raycap","","",12,10,11,0,1,2,0};
    HIE_tdstSuperObject *p=pool+3;
    oso_cinematic_scene(NULL);
    oso_cut=published=0;
    strcpy(g_stEngineStructure.szLevelName,"Raycap");
    g_stEngineStructure.stEngineTimer.ulTrameNumber=1;
    hero.st.ulCustomBits=GAM_C_CustBitNoAI;
    assert(!run(p));
    start.family=9;
    oso_recap_edge(&other,&start);
    assert(!run(p));
    start.family=10;
    oso_recap_edge(&other,&start);
    assert(run(p) && !run(&hero));
    hero.st.ulCustomBits=0;
    assert(!run(p));
    hero.st.ulCustomBits=GAM_C_CustBitNoAI;
    keys[3]=32;
    assert(!oso_recap_button(&other,&space,0));
    for (unsigned i=2;i<=3;i++) {
        start.from=i; start.to=i+1;
        oso_recap_edge(&other,&start);
        assert(run(p));
    }
    oso_cinematic_step(p);
    join(8,70);
    assert(!oso_cinematic_hold(p) && run(p));
    assert(oso_recap_button(&other,&space,0));
    assert(!oso_recap_button(&world,&space,0) && !oso_recap_button(&other,&jump,0));
    reserved=1; assert(!oso_recap_button(&other,&space,1)); reserved=0;
    reconnecting=1; assert(!oso_recap_button(&other,&space,0)); reconnecting=0;
    paused=1; assert(!oso_recap_button(&other,&space,0)); paused=0;
    dead=8; assert(!oso_recap_button(&other,&space,0)); dead=0;
    join(9,70);
    assert(!oso_recap_button(&other,&space,0) && oso_recap_button(&other,&space,1));
    join(8,70);
    keys[3]=0; assert(!oso_recap_button(&other,&space,1));
    keys[3]=32;
    start.from=4; start.to=5;
    oso_recap_edge(&other,&start);
    assert(!run(p) && !oso_recap_button(&other,&space,0));
}
static void jano(void)
{
    const OsoRule start={"Vulca_20","SCENE","",61,19,24,0,3,4,0};
    OsoRule bad;
    HIE_tdstSuperObject *p=pool+3;

    join(15,100);
    locked=0;
    hero.st.ulCustomBits=0x12000;
    prompt=101;
    begin(&start,759,101);
    for (unsigned t=759;t<1267;t++) {
        g_stEngineStructure.stEngineTimer.ulTrameNumber=t;
        assert(!run(&hero));
        for (int i=1;i<=3;i++) assert(run(pool+i));
    }
    oso_cinematic_step(p);
    published=oso_cut=0;
    oso_cinematic_scene(NULL);
    assert(!oso_cinematic_hold(p) && !run(p));
#define BAD(field,value) bad=start; bad.field=value; begin(&bad,3011,101); assert(!oso_cinematic.profile && !run(p))
    BAD(actor,65); BAD(actor,70); BAD(family,20); BAD(model,25);
    BAD(group,61); BAD(reflex,1); BAD(from,6); BAD(to,8);
    BAD(level[6],'1'); BAD(event[0],'X'); BAD(destination[0],'X');
#undef BAD
    begin(&start,3011,101);
    assert(run(p));
#define DROP(field,value,restore) oso_cinematic_step(p); assert(oso_cinematic_hold(p)); field=value; assert(!oso_cinematic_hold(p)); field=restore
    DROP(host,0,1); DROP(prompt,0,101); DROP(oso_movie_actor,65,61);
    DROP(oso_cut_group,61,0); DROP(oso_scene_destination,"other",NULL);
    DROP(oso_visit_started,0,1); DROP(oso_final_group,1,0); DROP(oso_outer,1,0);
    DROP(oso_entry_actor,1,0); DROP(published,102,101); DROP(oso_cut,102,101);
    DROP(hero.st.ulCustomBits,0x10000,0x12000);
    DROP(hero.st.ulCustomBits,0x2000,0x12000);
    DROP(gp_stDynamicWorld,&other,&world); DROP(p->hFatherDyn,&other,&world);
    DROP(g_stEngineStructure.g_hMainActor,pool+1,&hero);
    DROP(g_stEngineStructure.szLevelName[6],'1','2');
    DROP(p->st.ucHitPoints,0,12); DROP(p->st.ucHitPointsMax,0,12);
    DROP(dead,8,0); DROP(pending,8,0); DROP(terminal,8,0);
    DROP(fighters,7,15); DROP(roster,7,15);
    DROP(p->st.ucMiscFlags,GAM_C_Active,GAM_C_Active|GAM_C_Always);
    DROP(p->st.ucMiscFlags,GAM_C_Always,GAM_C_Active|GAM_C_Always);
#undef DROP
    oso_cinematic_step(p);
    join(15,UINT64_C(0x100000064));
    assert(!oso_cinematic_hold(p) && run(p));
    oso_cinematic_step(p);
    join(3,0);
    assert(!oso_cinematic_hold(p) && run(pool+1));
    oso_cinematic_scene(NULL);
    assert(!run(pool+1));
    puts("Vulca_20 #61: 508 ticks x 3 guests, dynamic start, release, adverse cases passed");
}

int main(void)
{
    OsoSeatOps ops={&hero,spawn,drop};
    g_stEngineStructure.g_hMainActor=&hero;
    hero=(HIE_tdstSuperObject){&world,{12,12,GAM_C_Active}};
    frame.session=frame.revision=1;
    assert(oso_seats_open(&seats,ops,&hero,1,1,1,1));
    openings();
    sparse_and_replacement();
    exclusions();
    release_and_damage();
    recap();
    chair_active=1;
    assert(!run(&hero) && run(pool+3));
    oso_cinematic_step(pool+3);
    chair_active=0;
    assert(!oso_cinematic_hold(pool+3));
    oso_cinematic_step(NULL);
    assert(!run(pool+3));
    jano();
    oso_seats_close(&seats);
    puts("P12 cinematic hold: profiles, sparse joins, lease reuse, damage, release and falls passed");
    return 0;
}
