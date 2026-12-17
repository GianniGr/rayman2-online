/* x86 via jail_recovery_fixture.py. Native seat leases, live mask, typed
 * controller, dispatch and exit checks; synthetic AI objects and cursors. */
#include <assert.h>
#include <stddef.h>
#include "oso_actor_io.h"
#include "jail_types.h"

enum { eDsgVarType_Float=7, eDsgVarType_WayPoint=8, eDsgVarType_PersoArray=18,
       E_ti_Procedure=4, E_ti_String=20, eCond_JustPressedBut=45, eProc_ChangeMap=86 };
static OsoSeats oso_native;
static unsigned long oso_owners[4],GAM_g_ulAccumulatedTime;
static unsigned oso_connected,deaths,revisit;
static uint64_t serial;
static int point;
static float distance;
static unsigned oso_combat_roster(void) { return oso_connected; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static int oso_hero_terminal(void *actor) { (void)actor; return 0; }
static int oso_reflex(void *actor,unsigned r) { return actor==a+1 && r==15; }
static float fn_xDistanceBetweenPersoAndWP(void *ray,void *wp)
{
    assert(ray==a+1 && wp==&point);
    return distance;
}
static int oso_world_cell_value(unsigned index,unsigned *bits)
{
    assert(index==34);
    *bits=revisit<<1;
    return 1;
}
static int oso_campaign_page_vote(unsigned long token) { (void)token; return 0; }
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
    oso_scene_destination=NULL;
    revisit=replay;
    for (int i=1;i<=4;i++) {
        actor(i,0,0,"Rayman",46,115,523);
        a[i].hGlobalMatrix=a+i;
        a[i].st.ucHitPoints=10;
    }
    actor(13,2,12,"World",3,1,1);
    actor(18,13,14,"SUN_THX_Tuyo_Fin",9,120,4147);
    actor(19,15,17,"SUN_CamAnim_THX_Tuyo",2,0,0);
    actor(20,12,13,"SUN_Glob_Cine_Tuyo",2,0,0);
    actor(22,16,19,"SUN_RayDummy_Intro_Tuyo",2,0,0);
    state(1,41,39,1);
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
static int play(void)
{
    a[1].st.ulCustomBits=0x12000;
    edge(revisit ? 9 : 3,4,1);
    assert(oso_jail_prompt()==published);
    return published==112;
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
    setup(0); presence("hold"); arm(); presence("resume"); distance=6; assert(!play());
    puts("PASS absent, replacement, vacant, recycled lease, downed, zero HP and out-of-range denial");
    return 0;
}
