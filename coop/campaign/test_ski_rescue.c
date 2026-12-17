/* Standalone synthetic AI callbacks. Run via campaign.ski_rescue_fixture. */
#include <assert.h>
#include <stddef.h>
#include "../actors/oso_actor_io.h"
#include "../actors/oso_driver_binding.h"
#include <rescue_types.h>
enum { E_ti_Procedure=4, eDsgVarType_PersoArray=18, E_EM_ModePlaying=1 };
static unsigned reflex,starts,ends;
static OsoSeats seats;
static unsigned long owners[4];
static unsigned long sockets[4];
static unsigned dead;
static int missing;
FILE *oso_open_driver_snapshot(void)
{
    if (missing) return NULL;
    FILE *f=fopen("drivers.txt","w+b");
    assert(f && fprintf(f,"%u %lu %lu %lu %lu %lu %lu %lu %lu\n",live,
                        owners[0],owners[1],owners[2],owners[3],
                        sockets[0],sockets[1],sockets[2],sockets[3])>0);
    rewind(f);
    return f;
}
static int oso_reflex(void *p,unsigned id) { return p==a+1 && id==reflex; }
static unsigned oso_campaign_live(unsigned active) { (void)active; return live; }
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static void *oso_player_actor(unsigned seat) { return live&oso_seat_bit(seat) ? seats.slot[seat-1].actor : NULL; }
static uint64_t oso_actor_generation(unsigned seat) { return oso_player_actor(seat) ? seats.slot[seat-1].lease : 0; }
static int oso_control_sequence(void) { return !!oso_cut; }
static int oso_scene_active(void) { return !!published; }
typedef int OsoStand;
typedef struct { void *hero; unsigned stable; OsoStand floor; } OsoShellRide;
static int oso_shell_floor(OsoShellRide *s) { (void)s; assert(0); return 0; }
static int oso_shell_release(OsoSeats *s,OsoSeatFrame *f) { (void)s; (void)f; assert(0); return 0; }
#define OSO_SKI_IMPLEMENTATION
#include "../actors/oso_ski_ride.h"

static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0] && oso_movie_actor==55);
    if (!strcmp(r->event,"SCENE")) {
        assert(!starts && !oso_cut && !published && r->actor==55 && r->from==6 && r->to==4);
        if (denied) return;
        oso_cut=published=97;
        ++starts;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && !ends && oso_cut==97 && published==97);
        assert(r->actor==1 && r->reflex && r->from==14 && r->to==4);
        oso_cut=published=0;
        ++ends;
    }
}
int oso_campaign_page_vote(unsigned long);
#include "oso_ski_rescue.h"
static int oso_campaign_enabled(void) { return !guest; }
static unsigned long oso_tutorial_scene(void) { return oso_ski_rescue_prompt(); }
static unsigned long oso_rescue_prompt(void) { return oso_ski_rescue_prompt(); }
static FILE *oso_open(const char *file,const char *mode) { return fopen(file+1,mode); }
#include <rescue_votes.h>

static AI_tdstNodeInterpret held[53],signal_nodes[381],play[1094];
static Rule talk[2]={{held},{signal_nodes}},movie[6]={{NULL},{NULL},{play}};
static const char yes[]="1419 97 Ski_10 15 1 2 3 4\n";
static void vote(const char *row)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fputs(row,f)>=0 && !fclose(f));
}
static void approve(unsigned tick)
{
    char row[128];
    FILE *f=fopen("ski-vote.txt","wb");
    sprintf(row,"%u 97 Ski_10 %u %lu %lu %lu %lu",tick,live,owners[0],owners[1],owners[2],owners[3]);
    assert(f && fprintf(f,"%s %lu %lu %lu %lu\n",row,sockets[0],sockets[1],sockets[2],sockets[3])>0);
    assert(!fclose(f));
    strcat(row,"\n");
    vote(row);
}
static void field(int id,int index,int off,int type,int value)
{
    a[id].fields[index]=(AI_tdstDsgVarInfo){off,type};
    memcpy(a[id].data.bytes+off,&value,type==5 ? 4 : 1);
}
static void bit_nodes(AI_tdstNodeInterpret *n,int up)
{
    n[0].eType=4; n[0].uId.eProcedureId=174;
    n[1].eType=12; n[1].uParam.lValue=29;
    n[2].eType=12; n[2].uParam.lValue=up;
}
static int edge(int id,unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={"Ski_10","","",id,a[id].st.otObjectFamilyType,a[id].st.otObjectModelType,
               id==1,from,to,0};
    OsoSkiRide before=oso_ski;
    int result;
    if (id!=1) state(id,from,to,rule);
    result=oso_ski_rescue_edge(a+id,&r,a[id].script.ulNbComport);
    assert(!memcmp(&before,&oso_ski,sizeof before));
    return result;
}
static void setup(void)
{
    assert(sizeof(void *)==4);
    oso_ski_rescue_reset();
    oso_ski_reset();
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    gp_stDynamicWorld=&world;
    g_stEngineStructure.g_hMainActor=a+1;
    starts=ends=guest=denied=paused=wiped=oso_movie_actor=oso_cut=published=0;
    oso_skip_scene=0;
    live=15; reflex=4; missing=dead=0;
    actor(1,0,0,"Rayman",46,115,523);
    actor(54,18,22,"SDZ_Cage",8,9,33);
    actor(55,23,31,"SDZ_THX",9,120,4147);
    actor(56,24,32,"SDZ_SerpentSkiCine",2,7,28);
    actor(57,25,33,"SDZ_Actor2",2,14,72);
    actor(58,23,34,"SDZ_BlaBla",3,15,1026);
    seats=(OsoSeats){0};
    seats.ops.context=seats.hero=oso_ski.hero=a+1;
    seats.local=1; seats.session=oso_ski.session=123; seats.revision=oso_ski.revision=456;
    oso_ski.native=&seats; oso_ski.world=&world; oso_ski.profile=10;
    for (int i=0;i<4;i++) {
        sockets[i]=owners[i]=i+1; seats.slot[i].actor=a+i+1; seats.slot[i].lease=i+11;
    }
    state(1,37,2,1); state(55,1,6,4); state(58,1,2,1);
    field(1,8,28,5,0);
    field(54,0,0,5,852);
    a[54].st.ulCustomBits=GAM_C_CustBitAIUser1;
    link(55,2,92,54); link(55,3,96,1); link(55,4,100,57); link(55,5,104,58);
    link(55,65,2444,56);
    field(55,14,4141,2,6); field(55,47,4139,2,0); field(55,49,2384,5,1104);
    field(55,83,4128,2,0); field(55,91,4120,0,0); field(55,96,2520,5,0);
    field(55,110,2608,5,0); field(58,8,1025,2,0); field(58,9,1024,0,0);
    a[55].fields[0]=(AI_tdstDsgVarInfo){0,18};
    a[55].data.text.eType=9; a[55].data.text.ucMaxSize=20;
    a[55].data.text.d_ArrayElement[0].lValue=(int)(a+56);
    tdstArray *plans=(tdstArray *)(a[55].data.bytes+120);
    a[55].fields[15]=(AI_tdstDsgVarInfo){120,23};
    plans->eType=14; plans->ucMaxSize=40;
    for (int i=0;i<6;i++) plans->d_ArrayElement[i].lValue=20248+i;
    a[58].fields[0]=(AI_tdstDsgVarInfo){0,23};
    a[58].data.text.eType=14; a[58].data.text.ucMaxSize=40;
    for (int i=0;i<12;i++) a[58].data.text.d_ArrayElement[i].lValue=168+i;
    held[37].eType=1; held[37].uId.eCondId=44;
    held[38].eType=14; held[38].uId.hInputAction=actions+21;
    bit_nodes(signal_nodes+126,1); bit_nodes(play+1069,0);
    a[58].c[2]=(AI_tdstComport){talk,2}; a[55].c[3]=(AI_tdstComport){movie,6};
}
static void arm(void)
{
    assert(!edge(54,7,8,2) && !starts);
    assert(!edge(57,1,2,1) && !starts);
    a[1].st.ulCustomBits=0x12000;
}
static void start(int expected)
{
    assert(edge(55,6,4,1) && starts==(unsigned)expected && !ends);
    if (!expected) { assert(!oso_ski_rescue_prompt()); return; }
    assert(oso_ski_rescue_prompt()==97);
    oso_skip_scene=97; oso_skip_first=1419; oso_last_campaign_tick=2743;
    oso_track_audience(1);
    approve(1419);
}
static long poll(void)
{
    struct Actor before=a[58];
    long result=oso_ski_rescue_button(a+58,actions+21,held+39,0,1);
    assert(!memcmp(&before,a+58,sizeof before));
    return result;
}
static void open_page(int page)
{
    static const char plan[]={0,0,1,1,2,4,4,4,4,4,4,5};
    a[55].data.bytes[4128]=plan[page];
    assert(edge(58,2,3,1));
}
static void close_page(void)
{
    ++a[58].data.bytes[1025];
    assert(edge(58,3,2,2));
}
static void wait_page(int page)
{
    open_page(page);
    a[58].data.bytes[1024]=1;
    assert(!poll()); /* first prompt precedes controller wait */
    a[55].data.bytes[4120]=1;
    field(55,96,2520,5,page==10 ? 110 : 0);
}
static void first(void)
{
    setup(); arm(); start(1);
    for (int i=0;i<5;i++) { open_page(i); assert(!poll()); close_page(); }
    wait_page(5);
}
static void signal_page(void)
{
    g_ucNRule=2;
    a[58].data.bytes[1024]=0;
    a[58].st.ulCustomBits=1ul<<28;
    oso_ski_rescue_bit(a+58,a+58,signal_nodes+129,0,1ul<<28);
}
static void consume(int cursor)
{
    g_p_stIntelligence=&a[55].ai; g_ucNRule=3;
    a[58].st.ulCustomBits=0;
    oso_ski_rescue_bit(a+55,a+58,play+cursor,1ul<<28,0);
    a[55].data.bytes[4120]=0;
}
static void tail(void)
{
    open_page(11); assert(!poll()); close_page();
    assert(!ends);
    field(55,96,2520,5,104); field(55,110,2608,5,1);
    state(1,2,10,1); reflex=14; a[1].st.ulCustomBits=0;
    assert(edge(55,4,2,3) && !ends && published==97 && oso_sr.returned);
    state(1,10,2,1); reflex=4;
}
static void complete(void)
{
    first();
    for (int i=5;i<=10;i++) {
        if (i>5) wait_page(i);
        vote("1419 97 Ski_10 7 1 2 3 0\n"); assert(!poll());
        vote(yes);
        assert(oso_ski_rescue_button(a+58,actions+21,held+39,0,0)==1 && !poll());
        signal_page(); consume(1072); close_page();
        oso_last_campaign_tick+=90;
    }
    tail();
    assert(oso_skip_pressed==2743);
}
static void drop(unsigned i)
{
    live&=~(1u<<i);
    sockets[i]=0;
    oso_ski_rescue_flush();
    oso_track_audience(0);
}
static void recover(void)
{
    /* Voters can rotate while the reply is on its way from #58 to #55.
     * Keep each ack, and require a new decision only at the next wait. */
    first();
    assert(poll());
    drop(1);
    approve(1610);
    assert(!poll() && oso_sr.reply==OSO_SR_REPLIED);
    signal_page();
    live=15; sockets[1]=5; oso_track_audience(0);
    assert(!poll() && oso_sr.reply==OSO_SR_SIGNALED);
    consume(1072); close_page(); wait_page(6);
    vote(yes); assert(!poll());
    approve(1700); assert(poll() && !poll());
    signal_page(); close_page();
    drop(2); owners[2]=0;
    consume(1072); wait_page(7);
    assert(!poll());
    approve(1800); assert(poll() && !poll());
    signal_page(); consume(1072);
    drop(3);
    close_page(); wait_page(8);
    assert(!poll());
    approve(1900); assert(poll() && !poll());
    signal_page(); consume(1072); close_page(); wait_page(9);
    /* New P3, not the old owner, and an actual native allocation. */
    live|=4; sockets[2]=owners[2]=7;
    approve(2000); assert(!poll());
    oso_track_audience(0);
    assert(!poll()); /* old native lease */
    seats.slot[2].lease=17;
    assert(poll() && !poll());
    signal_page(); consume(1072); close_page(); wait_page(10);
    /* Same owners and native leases; the relay alone saw the reconnect. */
    sockets[1]=8;
    assert(!poll()); /* old decision and proof */
    approve(2000); assert(!poll()); /* cannot relabel a used tick */
    approve(2100); assert(poll() && !poll());
    signal_page(); consume(1072); close_page();
    drop(2);
    tail();
    live|=8; sockets[3]=9; oso_track_audience(0);
    assert(edge(58,2,1,1) && edge(58,1,2,1) && !ends);
    assert(edge(1,14,4,0) && ends==1 && starts==1 && !published);
}
static void audience(void)
{
    for (unsigned i=1;i<4;i++) {
        first();
        sockets[i]=6;
        assert(!poll() && !oso_skip_pressed); /* old, never-read unanimous marker */
        vote("2000 97 Ski_10 15 1 2 3 4\n"); assert(!poll()); /* mismatched proof */
        approve(2000); assert(poll());
        first();
        drop(i); assert(!poll());
        live=15; oso_track_audience(0); sockets[i]=i+1;
        approve(2200); assert(!poll()); /* observed vacancy, regressed generation */
        sockets[i]=7; approve(2300); assert(poll());
        first();
        drop(i); approve(2100); assert(poll()); /* a reserved ID isn't a voter */
    }
    first(); remove("ski-vote.txt"); assert(!poll());
    approve(1700); missing=1; assert(!poll()); missing=0; assert(poll());
    first(); sockets[0]=6; approve(1750); assert(!poll());
    first(); sockets[2]=sockets[1]; approve(1750); assert(!poll());
    first(); owners[1]=sockets[1]=6; seats.slot[1].lease=19; oso_track_audience(0);
    assert(!poll()); /* no visible vacancy; old approval belongs to another owner */
    approve(1750); assert(poll());
    first(); dead=15; assert(!poll());
    dead=8; vote("1800 97 Ski_10 7 1 2 3 0\n"); assert(!poll());
    approve(1800); assert(poll()); /* connected spectator votes */
    first(); assert(poll()); drop(1); approve(1900);
    oso_last_campaign_tick+=100000;
    assert(!poll() && !ends && oso_sr.reply==OSO_SR_REPLIED);
    a[58].data.bytes[1024]=0; close_page(); wait_page(6); assert(!poll() && !ends);
    first(); assert(poll()); signal_page(); drop(2); close_page();
    a[55].data.bytes[4120]=0; a[58].st.ulCustomBits=0;
    approve(1800); wait_page(6); assert(!poll() && !ends);
    setup(); arm(); start(1);
    for (int i=0;i<5;i++) {
        open_page(i);
        if (i==1) drop(2);
        if (i==3) { live=15; sockets[2]=8; oso_track_audience(0); approve(2100); }
        close_page();
    }
    wait_page(5); assert(poll() && !poll());
}
int main(void)
{
    setup(); start(0);
    setup(); a[54].st.ulCustomBits=0; arm(); start(0);
    setup(); arm(); link(55,2,92,56); start(0);
    setup(); arm(); a[57].name="SDZ_RayDum"; start(0);
    setup(); arm(); a[1].st.ulCustomBits=0x2000; start(0);
    setup(); arm(); a[55].data.bytes[128]^=1; start(0);
    setup(); arm(); guest=1; start(0);
    setup(); arm(); denied=1; start(0); assert(!oso_movie_actor);
    setup(); arm(); oso_cut=published=88; oso_movie_actor=74; start(0);
    assert(oso_cut==88 && oso_movie_actor==74);
    setup(); live=2; sockets[0]=sockets[2]=sockets[3]=0; arm(); start(1); /* vacant P1 still has fixed Ray */
    puts("PASS cage, lock, controller, cast, authority, sparse and competing scene gates");

    first();
    assert(!oso_ski_rescue_button(a+55,actions+20,NULL,1,1));
    assert(oso_ski_rescue_button(a+1,actions+21,held+39,0,1)==1);
    assert(oso_ski_rescue_button(a+58,actions+20,held+39,0,1)==1);
    assert(!oso_ski_rescue_button(a+58,actions+21,held+38,0,1));
    g_ucNRule=2; assert(!poll()); g_ucNRule=1;
    a[58].data.bytes[1024]=0; assert(!poll()); a[58].data.bytes[1024]=1;
    a[58].data.text.d_ArrayElement[5].lValue++; assert(!poll());
    a[58].data.text.d_ArrayElement[5].lValue--;
    a[55].data.bytes[4128]=3; assert(!poll()); a[55].data.bytes[4128]=4;
    paused=1; assert(!poll()); paused=0;
    vote("1418 97 Ski_10 15 1 2 3 4\n"); assert(!poll());
    vote("1419 96 Ski_10 15 1 2 3 4\n"); assert(!poll());
    vote("1419 97 Ski_10 15 1 9 3 4\n"); assert(!poll());
    assert(!oso_skip_pressed);
    vote(yes); assert(poll() && !poll());
    first(); owners[1]=9; oso_track_audience(0);
    vote("2743 97 Ski_10 15 1 9 3 4\n"); assert(!poll());
    first(); ++seats.slot[2].lease; assert(!poll());
    first(); sockets[1]=6; assert(!poll());
    first(); live=7; oso_ski_rescue_flush(); live=15; assert(!poll());
    first(); ++seats.session; assert(!poll());
    first(); a[55].brain.p_stMind=&a[58].mind; assert(!poll());
    first(); g_stEngineStructure.g_hMainActor=a+2; assert(!poll());
    puts("PASS held cursor, waits, real unanimous vote parser and immutable scene");
    audience(); recover();
    puts("PASS fresh guest votes, vacancies, reserved resumes, replacements and interrupted replies");

    first(); assert(poll()); signal_page(); consume(1090); close_page(); wait_page(6); assert(!poll());
    first(); assert(poll()); signal_page(); consume(1072); close_page();
    a[55].data.bytes[4120]=1; wait_page(6); assert(!poll());
    first(); assert(poll()); signal_page(); close_page(); a[55].data.bytes[4120]=0;
    a[58].st.ulCustomBits=0; wait_page(6); assert(!poll());
    first(); assert(poll()); a[58].data.bytes[1024]=0; close_page(); wait_page(6); assert(!poll());
    first(); assert(edge(55,4,8,2) && edge(55,8,2,2) && edge(1,14,4,0) && !ends);
    first(); assert(edge(55,4,2,3) && edge(1,14,4,0) && !ends);
    first(); assert(edge(1,14,4,0) && !ends);
    complete(); a[1].st.ulCustomBits=0x2000; assert(edge(1,14,4,0) && !ends);
    complete(); ++owners[0]; assert(edge(1,14,4,0) && !ends);
    complete(); published=98; assert(edge(1,14,4,0) && !ends && published==98);
    complete(); assert(edge(58,2,1,1) && edge(1,14,4,0) && !ends);
    complete(); assert(edge(58,1,2,1) && edge(1,14,4,0) && !ends);
    complete(); assert(edge(58,2,3,1) && edge(1,14,4,0) && !ends);
    complete(); assert(edge(58,2,1,1) && edge(58,1,2,1) && !ends);
    assert(edge(58,2,1,1) && edge(1,14,4,0) && !ends);
    complete(); assert(edge(58,2,1,1) && !ends);
    a[58].st.ucMiscFlags=0;
    assert(edge(58,1,2,1) && !ends && oso_sr.page==12);
    assert(edge(1,14,4,0) && ends==1 && !published);
    complete(); assert(edge(1,14,4,0) && ends==1 && !oso_movie_actor && !published);
    assert(!edge(1,14,4,0) && !edge(21,3,2,1) && !oso_ski.phase);
    puts("PASS six distinct replies and native acknowledgements, tail, E104 and hero return");
    return 0;
}
