/* x86 via jail_recovery_fixture.py. Native seat leases, live mask, typed
 * controller, dispatch and exit checks; synthetic AI objects and cursors. */
#include <assert.h>
#include <stddef.h>
#include <math.h>
#include "oso_actor_io.h"
#include "jail_types.h"

enum { eDsgVarType_Float=7, eDsgVarType_WayPoint=8, eDsgVarType_PersoArray=18,
       E_ti_Procedure=4, E_ti_String=20, eCond_JustPressedBut=45, eProc_ChangeMap=86 };
static OsoSeats oso_native;
static unsigned long oso_owners[4],GAM_g_ulAccumulatedTime;
static unsigned oso_connected,deaths,revisit,terminal,fresh,not_sliding;
static OsoInputAge oso_applied[4];
static unsigned long oso_socket_generation[4];
static FILE *oso_trace;
#define MTH_C_InfinitPlus 3.402822e38f
#define C_AlwaysObjectType 65536
static uint64_t serial;
static int point;
static float distance,range[5];
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned oso_bound_key(void *entry) { return entry==actions+21 ? 32u : 0u; }
static unsigned oso_combat_roster(void) { return oso_connected; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static int oso_hero_terminal(void *actor) { return terminal && actor==a+terminal; }
static int oso_reflex(void *actor,unsigned r) { return actor!=a+not_sliding && r==15; }
static float fn_xDistanceBetweenPersoAndWP(void *ray,void *wp)
{
    ptrdiff_t seat=(HIE_tdstSuperObject *)ray-a;
    assert(seat>=1 && seat<=4 && wp==&point);
    return range[seat];
}
static int oso_world_cell_value(unsigned index,unsigned *bits)
{
    assert(index==34 || index==37);
    *bits=index==34 ? revisit<<1 : 0;
    return 1;
}
static int oso_campaign_page_vote(unsigned long token)
{
    assert(token && token==published);
    ++calls;
    return approvals==oso_connected;
}
static unsigned long oso_token(void) { return 112; }
static int oso_scene_begin(unsigned long token) { assert(!published); published=token; return 1; }
static int oso_scene_finish(unsigned long token) { assert(token==published); published=0; return 1; }
#define oso_cinematic_scene(r) ((void)0)
#define oso_applied(r,t) ((void)0)
#include "jail_helpers.h"
#include "oso_jail_movie.h"

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    assert(ctx==a+1 && seat>1 && seat<=4 && lease);
    return a+seat;
}
static void drop(void *ctx,unsigned seat,void *so) { assert(ctx==a+1 && so==a+seat); }

static void presence(const char *file)
{
    unsigned long ids[4];
    OsoSeatFrame frame;
    FILE *f=fopen(file,"rb");
    assert(f && oso_read_presence(f,15,&oso_connected,ids) && !fclose(f));
    for (unsigned i=0;i<4;i++) {
        oso_host_presence(&oso_native,i,oso_owners[i],ids[i],oso_connected,&serial);
        oso_owners[i]=ids[i];
    }
    oso_actor_frame(&frame,&oso_native,oso_connected|1u,0,&serial);
    assert(oso_seats_apply(&oso_native,&frame)==1);
}

static AI_tdstNodeInterpret exit_rule[44];
static Rule change[2]={{exit_rule}};
static char destination[]="learn_10";
static AI_tdstNodeInterpret gate[36];
static Rule gate_rule={gate};
static void put(int i,unsigned type,int value)
{
    gate[i].ucDepth=1;
    gate[i].eType=type;
    gate[i].uParam.lValue=value;
}

static void prepare_gate(int replay)
{
    int b=1+replay,shift=replay*3;
    memset(gate,0,sizeof gate);
    put(0,0,replay ? 0 : 3);
    if (replay) {
        put(1,1,0); put(8,1,45); put(9,14,0);
        gate[9].uId.hInputAction=actions+21;
    }
    put(b,1,6); put(b+1,2,24); put(b+2,11,3); put(b+3,3,17);
    put(b+4,11,1); put(b+5,11,6);
    put(shift+9,2,24); put(shift+10,23,0);
    gate[shift+10].uParam.p_stEngObjValue=&a[1].obj;
    put(shift+11,1,78); put(shift+12,37,1);
    put(shift+28,1,6); put(shift+29,3,43);
    gate[shift+30]=gate[shift+10]; put(shift+31,13,0x3f800000);
    a[18].c[replay ? 8 : 2]=(AI_tdstComport){&gate_rule,1};
}

static void setup(unsigned replay)
{
    char *data=a[18].data.bytes;
    AI_tdstDsgVarInfo *fields=a[18].fields;
    void *wp=&point,*cast[]={a+20,a+19,a+13};
    int key=1090;
    float radius=6.f;
    tdstArray *array;
    oso_seats_close(&oso_native);
    oso_jail_reset();
    memset(oso_owners,0,sizeof oso_owners);
    memset(a,0,sizeof a);
    world.hFirstElementDyn=NULL;
    oso_movie_actor=oso_cut=published=deaths=0;
    terminal=fresh=not_sliding=paused=wiped=guest=calls=approvals=0;
    memset(oso_applied,0,sizeof oso_applied);
    memset(oso_socket_generation,0,sizeof oso_socket_generation);
    g_stEngineStructure.stEngineTimer.ulTrameNumber=6172;
    oso_scene_destination=NULL;
    revisit=replay;
    for (int i=1;i<=4;i++) {
        actor(i,0,0,"Rayman",46,115,523);
        a[i].hGlobalMatrix=a+i;
        a[i].st.ucHitPoints=a[i].st.ucHitPointsMax=10;
        if (i>1) {
            a[i].st.ucMiscFlags|=GAM_C_Always;
            a[i].st.otObjectPersonalType=C_AlwaysObjectType+i;
        }
        state(i,41,39,1);
        range[i]=i==1 ? distance : 410.712f;
    }
    actor(13,2,12,"World",3,1,1);
    actor(18,13,14,"SUN_THX_Tuyo_Fin",9,120,4147);
    actor(19,15,17,"SUN_CamAnim_THX_Tuyo",2,0,0);
    actor(20,12,13,"SUN_Glob_Cine_Tuyo",2,0,0);
    actor(22,16,19,"SUN_RayDummy_Intro_Tuyo",2,0,0);
    state(1,41,39,1);
    prepare_gate(replay);
    state(13,3,2,1);
    a[13].fields[0]=(AI_tdstDsgVarInfo){0,2};
    a[13].c[1]=(AI_tdstComport){change,2};
    exit_rule[33].eType=E_ti_Procedure; exit_rule[33].uId.eProcedureId=eProc_ChangeMap;
    exit_rule[34].eType=E_ti_String; exit_rule[34].uParam.szString=destination;
    link(18,3,96,1); link(18,4,100,22);
    fields[0]=(AI_tdstDsgVarInfo){0,18};
    fields[1]=(AI_tdstDsgVarInfo){88,8};
    fields[6]=(AI_tdstDsgVarInfo){108,7};
    fields[12]=(AI_tdstDsgVarInfo){4143,0};
    fields[14]=(AI_tdstDsgVarInfo){4141,2};
    fields[15]=(AI_tdstDsgVarInfo){120,23};
    fields[49]=(AI_tdstDsgVarInfo){2384,5};
    fields[112]=(AI_tdstDsgVarInfo){2616,8};
    fields[115]=(AI_tdstDsgVarInfo){4113,0};
    array=(tdstArray *)data;
    array->eType=9; array->ucMaxSize=20;
    memcpy(array->d_ArrayElement,cast,sizeof cast);
    memcpy(data+88,&wp,4); memcpy(data+2616,&wp,4);
    memcpy(data+108,&radius,4); memcpy(data+2384,&key,4);
    data[4143]=data[4113]=1; data[4141]=7;
    array=(tdstArray *)(data+120);
    array->eType=14; array->ucMaxSize=40;
    for (int i=0;i<7;i++) array->d_ArrayElement[i].lValue=20032+i;
    serial=42;
    assert(oso_seats_open(&oso_native,(OsoSeatOps){a+1,spawn,drop},a+1,1,serial,1,1));
    presence("party");
}

static void edge(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={"Jail_20","","",18,13,14,0,from,to,0};
    state(18,from,to,rule);
    assert(oso_jail_edge(a+18,&r,9));
}
static void arm(void)
{
    edge(1,revisit ? 9 : 3,4);
    assert(!published && !oso_jail_prompt() && oso_jail.ray==a+1);
}
static float poll(void)
{
    g_p_stIntelligence=&a[18].ai; g_ucNRule=1;
    return oso_jail_range(a+18,a+1,&point,gate+6+revisit,range[1]);
}
static int lock_movie(void)
{
    g_stEngineStructure.stEngineTimer.ulTrameNumber++;
    a[1].st.ulCustomBits=0x12000;
    edge(revisit ? 9 : 3,4,1);
    assert(oso_jail_prompt()==published);
    return published==112;
}
static int play(void)
{
    if (!(poll()<6.f)) return 0;
    if (revisit && !oso_jail_button(a+18,actions+21,gate+10,1)) return 0;
    return lock_movie();
}
static void departure(void)
{
    OsoRule early={"Jail_20","END_SCENE","",1,0,0,1,14,4,0};
    oso_dispatch(&early);
    assert(oso_jail_prompt()==112 && !strcmp(oso_scene_destination,destination));
    g_p_stIntelligence=&a[13].ai; g_ucNRule=1;
    assert(!oso_jail_request(a+13,exit_rule+35,1,destination));
    a[13].data.bytes[0]=2;
    assert(oso_jail_request(a+13,exit_rule+35,1,destination));
    assert(!oso_jail_request(a+15,exit_rule+35,1,destination));
    assert(!oso_jail_request(a+13,exit_rule+35,0,destination));
    assert(!oso_jail_request(a+13,exit_rule+35,1,"mapmonde"));
    exit_rule[41]=exit_rule[33]; exit_rule[42]=exit_rule[34];
    assert(!oso_jail_request(a+13,exit_rule+43,1,destination));
    a[13].data.bytes[0]=99;
    assert(oso_jail_request(a+13,exit_rule+43,1,destination));
}
static void lone(unsigned seat,int replay)
{
    setup(replay); presence("four");
    range[1]=410.712f;
    range[seat]=4.696f;
    if (seat!=1) {
        state(1,10,2,1); /* P1 stayed by the grille */
        not_sliding=1;
    }
    arm();
}
static void vote(void)
{
    static AI_tdstNodeInterpret skip[108];
    static Rule rules[6]={{NULL},{skip}};
    tdstArray *plan=(tdstArray *)(a[18].data.bytes+2356);
    a[18].c[3]=(AI_tdstComport){rules,6};
    a[18].fields[48]=(AI_tdstDsgVarInfo){2356,23};
    a[18].fields[11]=(AI_tdstDsgVarInfo){4144,0};
    a[18].data.bytes[4144]=1;
    plan->eType=14; plan->ucMaxSize=5; plan->d_ArrayElement[0].lValue=20039;
    skip[8].eType=E_ti_Condition; skip[8].uId.eCondId=eCond_JustPressedBut;
    skip[9].eType=E_ti_Button; skip[9].uId.hInputAction=actions+20;
    g_p_stIntelligence=&a[18].ai; g_ucNRule=2;
    approvals=oso_connected&7;
    assert(!oso_jail_button(a+18,actions+20,skip+10,1));
    approvals=oso_connected;
    assert(oso_jail_button(a+18,actions+20,skip+10,0)==(long)revisit);
    assert(calls==2*revisit && oso_jail_prompt()==112);
    if (revisit) {
        edge(4,8,2); edge(8,2,2);
        assert(oso_jail_prompt()==112);
    }
}
static void crossing(void)
{
    for (unsigned seat=1;seat<=4;seat++) {
        lone(seat,0);
        assert(poll()==range[seat] && oso_jail.seat==seat && !published);
        assert(oso_jail_ref(a+18,gate+10,&a[1].obj)==&a[seat].obj);
        assert(oso_jail_ref(a+18,gate+30,&a[1].obj)==&a[seat].obj);
        assert(oso_jail_ref(a+18,gate+17,&a[1].obj)==&a[1].obj);
        assert(oso_jail_ref(a+15,gate+10,&a[1].obj)==&a[1].obj);
        range[seat]=6.1f; /* after the authentic sample, during FrozenWait */
        assert(lock_movie() && oso_jail.ray==a+1 && oso_jail.visitor==a+seat);
        assert(oso_ly_cast_link(&a[18].mind,3,a+1) && oso_jail.seat==seat);
        assert(oso_jail_range(a+18,a+1,&point,gate+6,91.f)==91.f);
        vote();
        if (seat!=1) deaths=1u<<(seat-1);
        departure();
        oso_jail_reset(); assert(!oso_jail_prompt() && !oso_jail.visitor);
    }
    lone(2,0); presence("hold"); assert(play()); departure();
    lone(3,0); deaths=1; a[1].st.ucHitPoints=0; assert(play()); departure();
    lone(4,0); range[2]=5.9f; assert(poll()<6 && oso_jail.seat==2);
    assert(lock_movie()); departure();
    puts("PASS lone P1/P2/P3/P4, P1 held or down, same-poll tie, #13 2/99, no early handback");

    lone(3,0); assert(!lock_movie());
    lone(3,0); assert(poll()<6); deaths=4; assert(!lock_movie());
    lone(3,0); assert(poll()<6); oso_owners[2]++; assert(!lock_movie());
    lone(3,0); assert(poll()<6); oso_native.slot[2].lease++; assert(!lock_movie());
    lone(3,0); assert(poll()<6); g_stEngineStructure.stEngineTimer.ulTrameNumber++; assert(!lock_movie());
    lone(3,0); assert(poll()<6); range[3]=9; assert(poll()>=6 && !lock_movie());
    lone(3,0); assert(poll()<6); a[22].st.ucMiscFlags&=~GAM_C_Active; assert(!lock_movie());
    lone(3,0); assert(poll()<6); a[1].st.ulCustomBits=0; edge(3,4,1); assert(!published);
    lone(3,0); presence("party"); assert(poll()>=6);
    lone(3,0); deaths=4; assert(poll()>=6);
    lone(3,0); fresh=4; assert(poll()>=6);
    lone(3,0); terminal=3; assert(poll()>=6);
    lone(3,0); a[3].st.ucHitPoints=0; assert(poll()>=6);
    lone(3,0); a[3].st.ucMiscFlags&=~GAM_C_Active; assert(poll()>=6);
    lone(3,0); a[3].hGlobalMatrix=NULL; assert(poll()>=6);
    lone(3,0); a[3].hFatherDyn=&inactive; assert(poll()>=6);
    lone(3,0); not_sliding=3; assert(poll()>=6);
    lone(3,0); state(3,39,2,1); assert(poll()>=6);
    lone(3,0); range[3]=6.f; assert(poll()>=6);
    lone(3,0); range[3]=-1.f; assert(poll()>=6);
    lone(3,0); range[3]=NAN; assert(poll()>=6);
    lone(3,0); range[3]=200.f; assert(poll()>=6); /* unrelated fall */
    lone(3,0); gate[5].uParam.lValue=112; assert(poll()>=6);
    lone(3,0); a[18].data.bytes[108]=1; assert(poll()>=6);
    lone(3,0); link(18,3,96,3); assert(poll()>=6);
    lone(3,0); paused=1; assert(poll()>=6);
    lone(3,0); wiped=1; assert(poll()>=6);
    lone(3,0); guest=1; assert(poll()==range[1] && !oso_jail.seat);
    lone(3,0); g_ucNRule=1;
    assert(oso_jail_range(a+15,a+1,&point,gate+6,80)==80);
    assert(oso_jail_range(a+18,a+1,&point,gate+7,80)==80);
    assert(oso_jail_range(a+18,a+1,gate,gate+6,80)>=6);
    assert(!oso_jail.seat);
    puts("PASS death, pit, stale contact, missing locks, forged waypoint, unrelated controller denials");
    lone(4,1); assert(poll()>=6); /* P1's button cannot authorize P4 */
    oso_native.slot[3].current=32;
    oso_native.slot[3].duration[5]=1;
    oso_applied[3].valid=oso_applied[3].sampled=oso_applied[3].seq=1;
    oso_applied[3].raw=32;
    oso_applied[3].generation=4;
    assert(poll()>=6); /* stale socket */
    oso_socket_generation[3]=4;
    assert(poll()<6 && oso_jail.seat==4 && !published);
    assert(oso_jail_button(a+18,actions+21,gate+10,0));
    assert(lock_movie()); vote(); departure();
    puts("PASS I9 binds JustPressed(21) to the slider and applied socket");
}
int main(int argc,char **argv)
{
    assert(sizeof(void *)==4 && argc==2);
    distance=strtof(argv[1],NULL);
    assert(distance>0 && distance<6);
    setup(0); arm(); assert(play()); departure();
    setup(0); arm(); presence("hold"); presence("resume"); assert(play());
    puts("PASS uninterrupted and hold after arm");
    for (unsigned replay=0;replay<=1;replay++) {
        setup(replay);
        uint64_t lease=oso_actor_generation(1);
        presence("hold");
        assert(!oso_player_actor(1) && !oso_actor_generation(1) && oso_owner_id(0)==1);
        arm();
        presence("late");
        assert(!published && oso_campaign_live(1)==6);
        presence("resume");
        assert(lease && lease==oso_actor_generation(1) && oso_campaign_live(1)==7);
        if (!play()) {
            fprintf(stderr,"FAIL same P1 resumed: actor lease %llu, armed %llu, scene %lu\n",
                    (unsigned long long)lease,(unsigned long long)oso_jail.lease,published);
            return 1;
        }
        presence("vacant");
        assert(oso_campaign_survivors()==6);
        departure();
    }
    puts("PASS hold across arm, delayed P3, P1 resume, I3/I9 playback and P1 leave before #13");
    setup(0); presence("hold"); arm(); assert(!play());
    setup(0); presence("hold"); arm(); presence("replace"); assert(!play());
    setup(0); presence("vacant"); arm(); presence("replace"); assert(!play());
    /* A pool rebuild can reuse the same address. Owner alone is insufficient. */
    setup(0); presence("hold"); arm();
    oso_seats_close(&oso_native);
    assert(oso_seats_open(&oso_native,(OsoSeatOps){a+1,spawn,drop},a+1,1,++serial,2,1));
    presence("resume");
    assert(oso_jail.owner==oso_owner_id(0) && oso_jail.lease!=oso_actor_generation(1) && !play());
    setup(0); presence("hold"); arm(); presence("resume"); deaths=1; assert(!play());
    setup(0); presence("hold"); arm(); presence("resume"); a[1].st.ucHitPoints=0; assert(!play());
    setup(0); presence("hold"); arm(); presence("resume"); range[1]=6; assert(!play());
    puts("PASS absent, replacement, vacant, recycled lease, downed, zero HP and out-of-range denial");
    crossing();
    return 0;
}
