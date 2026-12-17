/* Standalone x86 fixture via campaign.ski_movie_fixture. */
#include <assert.h>
#include "../actors/oso_actor_io.h"
#include <ski_types.h>
enum { E_ti_Procedure=4, eProc_SetMainActor=83, eCond_JustPressedBut=45, E_EM_ModePlaying=1 };
static unsigned reflex,starts,ends;
static OsoSeats seats;
static unsigned long owners[4]={1,2,3,4};
static int oso_reflex(void *p,unsigned id) { return p==a+1 && id==reflex; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return live; }
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return 0; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static void *oso_player_actor(unsigned seat) { return seats.slot[seat-1].actor; }
static uint64_t oso_actor_generation(unsigned seat) { return seats.slot[seat-1].lease; }
static int oso_control_sequence(void) { return !!oso_cut; }
static int oso_scene_active(void) { return !!published; }
typedef int OsoStand;
typedef struct { void *hero; unsigned stable; OsoStand floor; } OsoShellRide;
static int oso_shell_floor(OsoShellRide *s) { (void)s; return 0; }
static int oso_shell_release(OsoSeats *s,OsoSeatFrame *f) { (void)s; (void)f; assert(0); return 0; }
#define OSO_SKI_IMPLEMENTATION
#include "../actors/oso_ski_ride.h"

static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0] && oso_movie_actor==46);
    if (!strcmp(r->event,"SCENE")) {
        assert(!oso_cut && !published && !starts);
        if (denied) return;
        oso_cut=published=97;
        ++starts;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && published==97 && oso_cut==97 && !ends);
        published=oso_cut=0;
        ++ends;
    }
}
int oso_campaign_page_vote(unsigned long token);
#include "oso_ski_movie.h"
static int oso_campaign_enabled(void) { return !guest; }
static unsigned long oso_tutorial_scene(void) { return oso_ski_movie_prompt(); }
static unsigned long oso_rescue_prompt(void) { return oso_ski_movie_prompt(); }
static FILE *oso_open(const char *file,const char *mode) { return fopen(file+1,mode); }
#include <ski_votes.h>

static AI_tdstNodeInterpret hand[24],skip[266];
static Rule swap={hand},play[6]={{NULL},{skip}};
static int edge(int id,unsigned from,unsigned to,unsigned rule)
{
    state(id,from,to,rule);
    OsoRule r={"Ski_60","","",id,a[id].st.otObjectFamilyType,a[id].st.otObjectModelType,0,from,to,0};
    return oso_ski_movie_edge(a+id,&r,a[id].script.ulNbComport);
}
static void setup(unsigned pilot,unsigned behavior,unsigned cursor)
{
    OsoSkiRide *s=&oso_ski;
    int key=1105;
    tdstArray *plans;
    assert(sizeof(void *)==4);
    oso_ski_movie_reset();
    oso_ski_reset();
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    gp_stDynamicWorld=&world;
    g_stEngineStructure.g_hMainActor=a+36;
    g_stEngineStructure.g_hNextMainActor=a+1;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=2310;
    starts=ends=guest=denied=paused=wiped=oso_movie_actor=oso_cut=published=0;
    live=15;
    owners[1]=2;
    actor(1,0,0,"Rayman",46,115,523);
    actor(2,0,0,"guest",46,115,523);
    a[2].st.ucMiscFlags|=GAM_C_Always;
    actor(36,20,26,"MIC_Ski_Rayman",14,15,59);
    actor(37,21,27,"MIC_Ski_Serpent",6,17,83);
    actor(46,27,34,"MOM_thx_Ski_Fin",9,120,4147);
    actor(47,28,35,"MOM_ray_ski60",2,5,36);
    actor(48,27,36,"MOM_THX_BlaBla",3,15,1026);
    link(36,0,0,37); link(37,3,4,36);
    link(46,3,96,1); link(46,4,100,47); link(46,5,104,48);
    a[1].fields[8]=(AI_tdstDsgVarInfo){28,5};
    a[46].fields[12]=(AI_tdstDsgVarInfo){4143,0};
    a[46].fields[14]=(AI_tdstDsgVarInfo){4141,2};
    a[46].fields[15]=(AI_tdstDsgVarInfo){120,23};
    a[46].fields[47]=(AI_tdstDsgVarInfo){4139,2};
    a[46].fields[48]=(AI_tdstDsgVarInfo){2356,23};
    a[46].fields[49]=(AI_tdstDsgVarInfo){2384,5};
    a[46].data.bytes[4143]=1;
    a[46].data.bytes[4141]=6;
    memcpy(a[46].data.bytes+2384,&key,4);
    plans=(tdstArray *)(a[46].data.bytes+120);
    plans->eType=14; plans->ucMaxSize=40;
    for (int i=0;i<6;i++) plans->d_ArrayElement[i].lValue=20126+i;
    plans=(tdstArray *)(a[46].data.bytes+2356);
    plans->eType=14; plans->ucMaxSize=5;
    plans->d_ArrayElement[0].lValue=20132;
    a[46].c[3]=(AI_tdstComport){play,6};
    for (int i=8;i<=106;i+=98) {
        skip[i].eType=E_ti_Condition; skip[i].uId.eCondId=eCond_JustPressedBut;
        skip[i+1].eType=E_ti_Button; skip[i+1].uId.hInputAction=actions+20;
    }
    a[36].c[13]=(AI_tdstComport){&swap,1};
    hand[19].eType=E_ti_Procedure; hand[19].uId.eProcedureId=eProc_SetMainActor;
    hand[20].eType=E_ti_PersoRef; hand[20].uParam.p_stEngObjValue=&a[1].obj;
    seats=(OsoSeats){0};
    seats.ops.context=seats.hero=s->hero=a+1;
    seats.local=1; seats.session=s->session=123; seats.revision=s->revision=456;
    for (int i=0;i<2;i++) {
        seats.slot[i].actor=a+i+1;
        s->owner[i]=i+1;
        s->lease[i]=seats.slot[i].lease=i+1;
        a[i+1].st.ucHitPoints=12; a[i+1].st.ucHitPointsMax=30;
    }
    s->native=&seats; s->world=&world; s->skier=s->expected=a+36; s->serpent=a+37;
    s->phase=OSO_SKI_RIDING; s->pilot=pilot; s->profile=60;
    state(46,1,3,4);
    state(36,13,behavior,1);
    oso_ski_swap(a+36);
    assert(s->phase==OSO_SKI_RETURN);
    oso_ski_movie_swap(a+36,hand+cursor);
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.g_hMainActor=a+1;
    assert(oso_ski_main(&seats,a+1)==a+1 && s->phase==OSO_SKI_LANDING);
    state(1,10,3,1); reflex=3;
    a[1].st.ulCustomBits=0x12000;
}
static void arm(void) { setup(1,14,21); assert(!edge(47,1,2,1)); }
static void start(int expected)
{
    OsoSkiRide before=oso_ski;
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    assert(edge(46,3,4,1));
    assert(starts==(unsigned)expected && !ends && !memcmp(&before,&oso_ski,sizeof before));
    if (expected) {
        assert(oso_ski_movie_prompt()==97 && oso_ski_staged(a+2) && !oso_ski_pilot());
        oso_skip_scene=97; oso_last_campaign_tick=oso_skip_first=2312;
        oso_track_audience(1);
    } else assert(!oso_ski_movie.token);
}
static void returned(unsigned from)
{
    state(1,3,10,1); reflex=14;
    a[1].st.ulCustomBits=0;
    assert(edge(46,from,2,from==4 ? 3 : 2) && !ends);
}
static void finish(unsigned to)
{
    OsoRule r={"Ski_60","","",1,0,0,1,14,to,0};
    state(1,10,2,1); reflex=to;
    assert(oso_ski_movie_edge(a+1,&r,14));
}
static long poll(unsigned cursor)
{
    g_p_stIntelligence=&a[46].ai; g_ucNRule=2;
    return oso_ski_movie_button(a+46,actions+20,skip+cursor,1);
}
static void vote(const char *line)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fputs(line,f)>=0 && !fclose(f));
}
int main(void)
{
    setup(1,9,21); edge(47,1,2,1); start(0);
    setup(1,11,21); edge(47,1,2,1); start(0);
    setup(1,14,20); edge(47,1,2,1); start(0);
    setup(1,14,21); start(0);
    setup(1,14,21); a[47].st.ucMiscFlags=8; edge(47,1,2,1); start(0);
    arm(); a[46].st.ucMiscFlags=8; start(0);
    arm(); a[46].st.ulCustomBits=GAM_C_CustBitNoAI; start(0);
    arm(); a[47].name="other"; start(0);
    arm(); a[46].name="other"; start(0);
    arm(); a[48].vars.ulSize=1025; start(0);
    arm(); a[46].fields[15].ulOffsetInDsgMem=4146; start(0);
    arm(); g_stEngineStructure.szLevelName="Ski_10"; start(0);
    g_stEngineStructure.szLevelName="Ski_60";
    arm(); link(46,3,96,2); start(0);
    arm(); link(46,4,100,48); start(0);
    arm(); a[46].data.bytes[2384]=0; start(0);
    arm(); a[1].st.ulCustomBits=0x10000; start(0);
    arm(); ++seats.revision; start(0);
    arm(); gp_stDynamicWorld=&inactive; start(0);
    arm(); ++oso_ski.swap; start(0);
    arm(); g_stEngineStructure.g_hNextMainActor=a+36; start(0);
    arm(); guest=1; start(0);
    arm(); paused=1; start(0);
    arm(); live=0; start(0);
    arm(); denied=1; start(0); assert(!oso_movie_actor);
    arm(); oso_cut=published=66; oso_movie_actor=55; start(0);
    assert(oso_cut==66 && oso_movie_actor==55);
    arm(); start(1); finish(4); assert(!ends);
    arm(); start(1); returned(4); finish(3); assert(!ends);
    arm(); start(1); returned(4); a[1].st.ulCustomBits=0x2000; finish(4); assert(!ends);
    arm(); start(1); returned(4); published=98; finish(4); assert(!ends);
    arm(); start(1); returned(4); ++seats.session; finish(4); assert(!ends);
    arm(); start(1); returned(4); state(46,2,1,1); finish(4); assert(!ends);
    arm(); start(1); edge(46,4,8,2); returned(8); finish(4); assert(!ends);
    arm(); start(1);
    for (unsigned i=0;i<5;i++) {
        assert(!edge(48,2,3,1) && !edge(48,3,2,2));
        assert(oso_ski_movie_prompt()==97 && !ends);
    }
    g_stEngineStructure.stEngineTimer.ulTrameNumber=3447;
    returned(4); finish(4);
    assert(ends==1 && !oso_movie_actor && !oso_cut && !oso_ski_movie.token);
    assert(oso_ski.phase==OSO_SKI_LANDING && oso_ski.pilot==1 && oso_ski_staged(a+2));
    puts("PASS native handback, exact cast, five timed pages, guarded I4->2 + I2/R4");

    for (unsigned cursor=10;cursor<=108;cursor+=98) {
        setup(2,14,21); edge(47,1,2,1); start(1);
        assert(oso_ski.pilot==2 && !oso_ski.authorized);
        vote("2311 97 Ski_60 15 1 2 3 4\n"); assert(!poll(cursor));
        vote("2312 96 Ski_60 15 1 2 3 4\n"); assert(!poll(cursor));
        vote("2312 97 Ski_60 7 1 2 3 4\n"); assert(!poll(cursor));
        vote("2312 97 Ski_60 15 1 8 3 4\n"); assert(!poll(cursor));
        vote("2312 97 Ski_60 15 1 2 3 4\n");
        a[46].data.bytes[2364]^=1; assert(!poll(cursor)); a[46].data.bytes[2364]^=1;
        assert(!poll(11) && !oso_skip_pressed);
        paused=1; assert(!poll(cursor)); paused=0;
        guest=1; assert(!poll(cursor)); guest=0;
        assert(oso_ski_movie_button(a+47,actions+20,skip+cursor,1)==1);
        assert(oso_ski_movie_button(a+46,actions+21,skip+cursor,1)==1);
        assert(!oso_skip_pressed && poll(cursor) && oso_skip_pressed==2312);
        owners[1]=8; oso_track_audience(0); assert(!poll(cursor));
        owners[1]=2; oso_track_audience(0); assert(!poll(cursor));
        oso_last_campaign_tick=2400;
        g_stEngineStructure.stEngineTimer.ulTrameNumber=2401;
        vote("2400 97 Ski_60 15 1 2 3 4\n");
        assert(poll(cursor) && !ends && edge(46,4,8,2) && !ends);
        assert(!poll(cursor) && oso_ski_movie_prompt()==97);
        returned(8); finish(4);
        assert(ends==1 && !published && !oso_movie_actor && oso_ski.pilot==2);
    }
    puts("PASS both I4/r2 skip sites, real vote parser, audience rotation, I8 hold and guest pilot");
    return 0;
}
