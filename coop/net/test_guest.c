/* Windows x86 offline parser fixture. From a developer shell in the kit:
 * cl /std:c11 /I . /I net /I view /I world /I labels /I checkpoint_state net/test_guest.c
 * The default is an offline transcript. qa.guest_loopback passes an ephemeral
 * port to exercise the same implementation against the real loopback relay. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <assert.h>
#pragma comment(lib,"ws2_32.lib")

static DWORD fixture_map(const char *path) { (void)path; return FILE_ATTRIBUTE_NORMAL; }
static char *fixture_code,*fixture_air;
static char *fixture_env(const char *key) {
    if (!strcmp(key,"OSO_AIR_HUD")) return fixture_air;
    return !strcmp(key,"OSO_COMPAT") ? fixture_code : NULL;
}
static int synthetic_clock;
static DWORD simulated_ms;
static DWORD fixture_time(void) { return synthetic_clock ? simulated_ms : GetTickCount(); }
#define GetFileAttributesA fixture_map
#define getenv fixture_env
#define GetTickCount fixture_time
#include "../oso_net.c"
#undef GetTickCount
#undef getenv
#undef GetFileAttributesA
void *oso_player_actor(int slot) { (void)slot; return NULL; }
#include "../view/oso_scene.c"
void oso_apply_flags(const char *name,const OsoFlagFrame *f) { (void)name; (void)f; }
void oso_apply_cells(const char *name,const OsoCellFrame *f) { (void)name; (void)f; }
void oso_apply_credit(unsigned a,unsigned b,int c) { (void)a; (void)b; (void)c; }
int oso_local_menu_open(void) { return 0; }
static unsigned fixture_heading;
unsigned oso_camera_heading(void) { return fixture_heading; }

static void row(const char *fmt,...)
{
    char text[512];
    va_list ap;
    va_start(ap,fmt);
    int bytes=vsnprintf(text,sizeof text,fmt,ap);
    va_end(ap);
    assert(bytes>0 && bytes<(int)sizeof text && read_line(text));
}

static void subscribe(int resume)
{
    row("ID 2");
    assert(strstr(tx,"ROSTER\nGENERATIONS\n") && strstr(tx,"ACTIVE\n"));
    assert(strstr(tx,"PLATFORMS\nRIDERS\n") && strstr(tx,"\nBASELINE\n"));
    assert(!!strstr(tx,"CLAIM\n")==!resume);
    if (resume) row("TOKEN %064x",2);
    row("ROSTER 3");
    row("GENERATIONS 1 %d 0 0",resume ? 3 : 2);
    row("TIMED 1");
    if (!resume) row("TOKEN %064x",1);
}

static void frame(unsigned n,int mask,int deaths,int gate)
{
    if (deaths>=0) row("LIFE %u %d 0",n,deaths);
    if (mask>=0) row("ACTIVE %u %d",n,mask);
    row("SCENE %u 0",n);
    row("EGATE %u %d",n,gate);
    row("STATE %u %u 2 3 1 4 5 6",n,n);
    row("WORLD %u 3 3 0 0",n);
}

static void drop(void)
{
    strcpy(last_ip,"127.0.0.1");
    last_port=28772;
    lost_connection("fixture");
    assert(oso_reconnecting() && !oso_seat() && !oso_snapshot_tick());
    assert(!oso_remote_trail(1) && !control && !preview_tick && !guest_leases[0]);
}

static void check_movies(void)
{
    unsigned long start=0;
    synthetic_clock=1;
    simulated_ms=0xffffffedul;
    subscribe(0);
    assert(strstr(tx,"\nMOVIES\n"));
    row("LEVEL 3887 Bast_20");
    assert(!oso_movie_preroll());
    frame(4124,1,0,0);
    assert(!oso_movie_preroll()); /* no local controller */
    row("LIFE 4125 0 0");
    row("ACTIVE 4125 3");
    row("STATE 4125 1 2 3 1 4 5 6");
    row("WORLD 4125 3 3 0 0");
    assert(oso_snapshot_tick()==4125 && !oso_movie_preroll()); /* missing SCENE */
    frame(4126,3,0,0);
    assert(oso_movie_preroll()==3887 && !oso_movie_snapshot(102,NULL));
    row("PAUSE 1");
    assert(!oso_movie_preroll());
    row("PAUSE 0");
    simulated_ms+=151;
    assert(!oso_movie_preroll());
    frame(4127,3,0,0);
    assert(oso_movie_preroll()==3887);
    row("SCENE 4130 3887");
    row("MOVIE 4130 3887 102 4129");
    assert(!oso_movie_preroll() && !oso_movie_snapshot(102,NULL));
    frame(4130,3,0,0);
    assert(!oso_movie_preroll() && oso_movie_snapshot(102,&start) && start==4129);
    assert(!oso_movie_snapshot(57,NULL));
    simulated_ms+=151;
    row("PAUSE 1");
    row("PAUSE 0");
    assert(!oso_link_stalled() && !oso_movie_snapshot(102,NULL));
    row("SCENE 4131 3887");
    assert(!read_line("MOVIE 4131 3887 102 4130"));
    assert(!read_line("MOVIE 4131 3887 102 4132"));
    assert(!read_line("MOVIE 4131 3887 4294967398 4129"));
    row("MOVIE 4131 3887 102 4129");
    assert(!oso_movie_snapshot(102,NULL)); /* partial companion cannot refresh last WORLD */
    row("GENERATIONS 4 2 0 0");
    frame(4131,3,0,0);
    assert(!oso_movie_snapshot(102,NULL));
    row("SCENE 4132 3887");
    row("MOVIE 4132 3887 102 4129");
    frame(4132,3,0,0);
    assert(oso_movie_snapshot(102,NULL));
    row("SCENE 4133 3887");
    frame(4133,3,0,0);
    assert(!oso_movie_snapshot(102,NULL));
    row("SCENE 4134 3887");
    row("MOVIE 4134 3887 57 4129");
    row("MOVIE 4134 3888 102 4129");
    frame(4134,3,0,0);
    assert(!oso_movie_snapshot(57,NULL) && !oso_movie_snapshot(102,NULL));
    row("SCENE 4135 3887");
    row("MOVIE 4135 3887 102 4129");
    frame(4135,3,0,0);
    assert(oso_movie_snapshot(102,NULL));
    row("LEVEL 4136 Learn_10");
    assert(!oso_movie_snapshot(102,NULL));
    row("SCENE 4136 3887");
    row("MOVIE 4136 3887 57 4129");
    frame(4136,3,0,0);
    assert(oso_level_changed() && !oso_movie_snapshot(57,NULL));
    row("SCENE 4137 4136");
    row("MOVIE 4137 4136 57 4137");
    frame(4137,3,0,0);
    assert(oso_movie_snapshot(57,NULL));
    oso_leave();
    assert(!oso_movie_snapshot(57,NULL));
    synthetic_clock=0;
}

static void check_stalls(void)
{
    float point[3];
    row("KEYS 320 12 0 0 0");
    frame(320,3,0,0);
    row("SAVED 321 Water_10");
    row("SAVED 320 Learn_10");
    assert(!oso_just_saved());
    row("SAVED 319 Water_10");
    assert(oso_just_saved());
    saved_since=GetTickCount()-3000;
    row("SAVED 319 Water_10");
    assert(!oso_just_saved());
    row("SAVED 320 Water_10");
    assert(oso_just_saved());
    assert(oso_player_keys(1)==12 && !oso_link_stalled());
    oso_send(4,1);
    assert(control==4);
    row("LIFE 321 0 0");
    row("ACTIVE 321 3");
    row("STATE 321 321 2 3 1 4 5 6");
    last_good=last_world=GetTickCount()-700;
    oso_send(20,1);
    assert(oso_link_stalled() && awaiting_control && !control && !oso_player_keys(1));
    assert(!jump_pace.source && !preview_tick && !oso_remote_trail(1)->count);
    assert(oso_snapshot_tick()==320 && oso_position(1,point) && point[0]==320);
    assert(!strcmp(oso_world_line(),"WORLD 320 3 3 0 0"));
    last_packet=GetTickCount()-8100; /* Queued replies must win over the old timeout. */
    row("WORLD 321 3 3 0 0");
    assert(!guest_timeout(GetTickCount()) && !oso_link_stalled() && oso_snapshot_tick()==321);
    oso_send(20,1); /* Held movement returns, a hidden jump does not. */
    assert(!awaiting_control && control==4 && jump_pace.source==321);
    oso_send(0,1);
    oso_send(16,1);
    assert(control==16);
    row("PAUSE 1");
    last_good=last_world=GetTickCount()-3000;
    assert(!oso_link_stalled() && !guest_timeout(GetTickCount()));
    row("PAUSE 0");
    assert(!oso_link_stalled());
    DWORD now=GetTickCount();
    blocked_write=1;
    blocked_at=now;
    assert(!guest_timeout(now+349) && guest_timeout(now+350));
    assert(oso_reconnecting() && !oso_link_stalled() && !oso_snapshot_tick());
    close_session("fixture");
}

static void check_jano(void)
{
    unsigned driver;
    synthetic_clock=1;
    simulated_ms=2000;
    subscribe(0);
    assert(strstr(tx,"\nJANO1\n"));
    row("LEVEL 1 Vulca_20");
    row("SCENE 10 5");
    assert(!read_line("MOVIE 10 5 65 9 2 13"));
    assert(!read_line("MOVIE 10 5 65 9 5 12"));
    row("MOVIE 10 5 65 9 1 12");
    assert(!oso_jano_status(&driver));
    frame(10,3,0,0);
    assert(oso_jano_status(&driver)==12 && driver==1);
    oso_jano_capture(0,1);
    assert(!jano_tick); /* readable to everyone, commands only from driver */
    row("SCENE 11 5"); row("MOVIE 11 5 65 9 2 12"); frame(11,3,0,0);
    oso_jano_capture(32,1);
    assert(jano_mask==64);
    oso_jano_capture(0,1);
    oso_send(0,1);
    pending=0;
    queue_jano(simulated_ms,0);
    assert(pending && !strcmp(tx,"JANO 11 5 9 0\n"));
    simulated_ms+=16;
    row("SCENE 12 5"); row("MOVIE 12 5 65 9 2 14"); frame(12,3,0,0);
    assert(oso_jano_status(&driver)==14 && driver==2);
    oso_jano_capture(32,1);
    oso_send(32,1);
    pending=0;
    queue_jano(simulated_ms,0);
    assert(!control && pending && !strcmp(tx,"JANO 12 5 9 32\n"));
    pending=0;
    oso_jano_capture(32,1);
    queue_jano(simulated_ms+50,0);
    assert(!pending);
    row("SCENE 13 5"); frame(13,3,0,0);
    assert(!oso_jano_status(&driver) && !jano_tick);
    row("SCENE 14 5"); row("MOVIE 14 5 65 14 2 12"); frame(14,3,0,0);
    oso_jano_capture(32,1);
    assert(jano_mask==64 && jano_start==14);
    oso_jano_capture(0,1);
    row("PAUSE 1"); row("PAUSE 0");
    oso_jano_capture(32,1);
    assert(jano_mask==64);
    oso_jano_capture(0,1);
    drop();
    assert(!jano_tick && !oso_jano_status(&driver));
    subscribe(1);
    row("LEVEL 1 Vulca_20");
    row("SCENE 15 5"); row("MOVIE 15 5 65 14 2 12"); frame(15,3,0,0);
    assert(oso_restarted());
    row("SCENE 16 5"); row("MOVIE 16 5 65 14 2 12"); frame(16,3,0,0);
    oso_jano_capture(32,1);
    assert(jano_mask==64 && jano_tick==16);
    oso_jano_capture(0,1);
    assert(!jano_mask);
    oso_leave();
    synthetic_clock=0;
}

/* One measured step per placement. Simulate completed INPUTT lines, not
   an inferred acknowledgement from equal masks or a clock timeout. */
static void check_delayed_start(void)
{
    int hero=1;
    float host[3]={4,5,6}, local[3]={4.125f,5,6}, x,y,z;
    synthetic_clock=1;
    simulated_ms=2000;
    subscribe(0);
    row("LEVEL 1 Morb_00");
    row("SAMPLE 1 0"); row("KEYS 1 0 0 0 0");
    frame(1,3,0,0);
    oso_send(0,1);
    oso_trace_queue(&prediction,12,++seq,0,1,motion_epoch,1);
    assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
    row("SAMPLE 2 1"); row("KEYS 2 0 0 0 0 0 0 0 0 1 4 0 0");
    frame(2,3,0,0);
    oso_send(8,1);
    oso_preview_local(&hero,2,host); /* establish the base, no displacement */
    assert(!preview_tick && preview.actor==&hero && preview.ack.seq==1);
    oso_trace_queue(&prediction,12,++seq,8,2,motion_epoch,2);
    assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(oso_preview_offset(&hero,2,&x,&y,&z) && x==.0625f && !y && !z);
    oso_trace_queue(&prediction,12,++seq,8,2,motion_epoch,2);
    assert(!oso_trace_written(&prediction,11));
    oso_send(8,1);
    assert(!oso_preview_waiting(&preview,&history,&prediction,8,4,local));
    assert(oso_trace_written(&prediction,1) && oso_history_written(&history,&prediction));
    assert(oso_preview_waiting(&preview,&history,&prediction,8,4,local));
    assert(!oso_preview_waiting(&preview,&history,&prediction,8,0,local));
    assert(!oso_preview_waiting(&preview,&history,&prediction,8,262145,local));
    assert(!oso_preview_waiting(&preview,&history,&prediction,8,4,host)); /* blocked */
    assert(!oso_preview_waiting(&preview,&history,&prediction,4,4,local)); /* reversal */
    OsoInputHistory bad=history;
    bad.inputs[1].mask=0;
    assert(!oso_preview_waiting(&preview,&bad,&prediction,8,4,local));
    bad=history; ++bad.inputs[0].seq;
    assert(!oso_preview_waiting(&preview,&bad,&prediction,8,4,local));
    bad=history; ++bad.epoch;
    assert(!oso_preview_waiting(&preview,&bad,&prediction,8,4,local));
    oso_preview_local(&hero,2,local);
    assert(oso_preview_offset(&hero,2,&x,&y,&z) && x==.125f && !y && !z);
    assert(!oso_preview_offset(&hero,3,&x,&y,&z));
    assert(!preview.continuous && history.count==2 && sampled_seq==1);
    assert(oso_position(2,local) && !memcmp(local,host,sizeof host)); /* still authoritative */
    local[0]+=.125f;
    row("SAMPLE 3 1"); row("KEYS 3 0 0 0 0 0 0 0 0 1 5 0 0");
    frame(3,3,0,0);
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(preview.x==.1875f && history.count==2); /* repeated neutral */
    row("SAMPLE 4 3"); row("KEYS 4 0 8 0 0 0 0 0 0 1 65537 0 0");
    frame(4,3,0,0);
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(!history.count && preview.ack.seq==3 && preview.ack.step==3);
    assert(preview.continuous && preview.x==.34375f); /* retire both sends, rebase once */
    /* A fresh receipt gets the usual carry. As it ages, even a long
       uninterrupted run must lose its whole lead at the original cutoff. */
    oso_trace_queue(&prediction,12,++seq,8,4,motion_epoch,4);
    assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
    for (unsigned age=4;age<=12;++age) {
        oso_send(8,1);
        oso_preview_local(&hero,2,local);
        assert(oso_preview_offset(&hero,2,&x,&y,&z) && !y && !z);
        assert(preview.step==3+age && preview.ack.seq==3 && preview.ack.step==3);
        if (age==6) assert(x==.5f);
        if (age==7) assert(x==.375f);
        if (age>=9) assert(x==.25f);
    }
    assert(oso_position(2,local) && !memcmp(local,host,sizeof host));
    assert(history.count==1 && sampled_seq==3 && !oso_preview_offset(&hero,3,&x,&y,&z));
    OsoPreview run=preview;
    run.x=.5f;
    bad=history;
    bad.inputs[0].mask=4;
    assert(!limit_delayed_walk(&run,&bad,&prediction,.25f,0,0,0));
    bad=history; ++bad.inputs[0].seq;
    assert(!limit_delayed_walk(&run,&bad,&prediction,.25f,0,0,0));
    OsoInputTrace partial=prediction;
    partial.remaining=1;
    assert(!limit_delayed_walk(&run,&history,&partial,.25f,0,0,0));
    assert(!limit_delayed_walk(&run,&history,&prediction,-.25f,0,0,0)); /* turn */
    run.airborne=1;
    assert(!limit_delayed_walk(&run,&history,&prediction,.25f,0,0,0));
    run.airborne=0;
    run.deltas[run.count-1].x=0; /* wall */
    assert(!limit_delayed_walk(&run,&history,&prediction,.25f,0,0,0) && run.x==.5f);
    run.deltas[run.count-1].x=.125f;
    assert(limit_delayed_walk(&run,&history,&prediction,.25f,0,.125f,0) && run.x==.1875f);
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(!preview.tick && !oso_preview_offset(&hero,2,&x,&y,&z));
    row("SAMPLE 5 4"); row("KEYS 5 0 8 0 0 0 0 0 0 1 65537 0 0");
    frame(5,3,0,0);
    assert(preview.tick && preview.ack.seq==4 && !history.count);
    row("PAUSE 1"); row("PAUSE 0");
    assert(!preview.tick && !history.tick && !oso_preview_offset(&hero,2,&x,&y,&z));
    oso_leave();
    synthetic_clock=0;
}

static void check_long_session(void)
{
    /* A guest arriving after 24 simulated host hours. Feed another ten
     * minutes of complete frames without sleeping or reading real input.
     * The millisecond clock wraps during the first partial-frame outage. */
    synthetic_clock=1;
    simulated_ms=UINT32_MAX-400u;
    subscribe(0);
    row("LEVEL 5184000 Morb_00");
    unsigned long epoch=oso_snapshot_epoch();
    for (unsigned i=0;i<36000;i++) {
        unsigned n=5184000u+i;
        row("LIFE %u 0 0",n);
        row("ACTIVE %u 3",n);
        row("KEYS %u 4 0 0 0",n);
        row("STATE %u 1 2 3 1 4 5 6",n);
        row("WORLD %u 4 5 0 0",n);
        assert(!guest_timeout(simulated_ms) && oso_snapshot_tick()==n);
        assert(oso_player_keys(1)==4 && !oso_link_stalled() && oso_snapshot_epoch()==epoch);
        unsigned input=(i%600u==1 ? 20u : 4u);
        oso_send(input,1);
        assert(control==input && !awaiting_control && jump_pace.source==n);
        assert(oso_remote_trail(1)->count<=OSO_REMOTE_POINTS && history.count<=OSO_HISTORY_CAPACITY);
        if (!(i%600u)) {
            simulated_ms+=150u;
            assert(oso_player_keys(1)==4 && !oso_link_stalled());
            ++simulated_ms;
            oso_send(20,1);
            assert(!control && !oso_player_keys(1) && !oso_link_stalled());
            simulated_ms+=448u;
            assert(!oso_link_stalled());
            ++simulated_ms;
            assert(oso_link_stalled() && !guest_timeout(simulated_ms));
            oso_send(4,1); /* Physical key-up occurred during the outage. */
        }
        simulated_ms+=i%3 ? 17u : 16u;
    }
    oso_leave();
    synthetic_clock=0;
    puts("PASS 36000 late-session frames, 60 stalls and millisecond clock wrap");
}

static int transport(unsigned port)
{
    DWORD start=GetTickCount();
    unsigned long delivered=0;
    int drops=0, stalled=0;
    loaded=1;
    assert(port && port<=65535 && oso_join("127.0.0.1",(unsigned short)port));
    while (GetTickCount()-start<12000u) {
        oso_poll();
        unsigned long n=oso_snapshot_tick();
        if (n && n!=delivered) {
            const OsoRemoteTrail *trail=oso_remote_trail(1);
            assert(n>delivered && oso_seat()==2 && ticket[0] && !oso_reconnecting());
            unsigned long first=0;
            if (n==102) assert(oso_movie_snapshot(102,&first) && first==102);
            else assert(!oso_movie_snapshot(102,NULL));
            if (n==114) assert(oso_movie_snapshot(57,&first) && first==113);
            else assert(!oso_movie_snapshot(57,NULL));
            if (n==115) assert(oso_scene_active());
            if (n==116) assert(!oso_scene_active());
            printf("POSE %lu %s %d %u %u %d %d\n",n,oso_level_request(),
                   oso_dead(),guest_leases[1],trail ? trail->count : 0,
                   oso_level_changed(),oso_restarted());
            fflush(stdout);
            delivered=n;
            if (n==102 || n==105) {
                assert(!shutdown(sock,SD_BOTH));
                ++drops;
            }
            if (n==110) {
                assert(stalled && !oso_link_stalled());
                assert(trail && trail->count==1 && trail->point[0].xyz[0]==7);
                oso_send(20,1);
                assert(control==4);
            }
            if (n==111) {
                assert(trail && trail->count==1 && trail->point[0].xyz[0]==1);
            }
            if (n==112) {
                assert(trail && trail->count==2 && trail->point[0].xyz[0]==2);
                assert(trail->point[1].tick==111 && trail->point[1].xyz[0]==1);
                assert(drops==2 && !oso_link_stalled());
            }
            if (n==116) {
                oso_leave();
                return 0;
            }
        }
        if (n==109) {
            oso_send(awaiting_control ? 20 : 4,1);
            if (oso_link_stalled() && !stalled) {
                float xyz[3];
                assert(!control && !oso_player_keys(1) && oso_position(1,xyz) && xyz[0]==1);
                assert(!strcmp(oso_world_line(),"WORLD 109 4 5 1 0 42,Lift,Door,0,1,1,2,3,4,16"));
                stalled=1;
                puts("STALL 109");
                fflush(stdout);
            }
        }
        if (oso_seat() && !oso_reconnecting() && !oso_snapshot_tick()) {
            /* A waiting guest cannot manufacture a movement source. */
            oso_send(4,1);
            assert(!control);
        }
        if (!oso_seat() && !oso_pending()) break;
        Sleep(3);
    }
    fprintf(stderr,"Stopped after tick %lu: %s\n",delivered,oso_status());
    oso_leave();
    return 1;
}

int main(int argc,char **argv)
{
    if (argc>=3) fixture_code=argv[2];
    if (argc==4 && !strcmp(argv[3],"probe")) {
        DWORD start=GetTickCount();
        loaded=1;
        oso_join("127.0.0.1",(unsigned short)atoi(argv[1]));
        while (oso_seat() || oso_pending()) {
            if (GetTickCount()-start>6300u) return 2;
            oso_poll();
            Sleep(3);
        }
        assert(!ticket[0] && !oso_snapshot_tick() && strlen(oso_status())<=29);
        puts(oso_status());
        return 0;
    }
    if (argc==2 || argc==3) return transport((unsigned)atoi(argv[1]));
    assert(argc==1);
    float players[2][3], point[3];
    loaded=1;
    /* A mid-session seat sees host frames before its subscriptions arrive. */
    row("ID 2");
    row("LEVEL 1 Water_10");
    frame(300,-1,-1,0);
    assert(!oso_client_snapshot(players) && !first_pair);
    row("ROSTER 3");
    row("GENERATIONS 1 2 0 0");
    row("TIMED 1");
    row("TOKEN %064x",1);
    frame(301,1,0,0);
    frame(302,3,-1,0);
    assert(!oso_client_snapshot(players));
    frame(303,3,3,0);
    assert(!first_pair && !oso_client_snapshot(players));
    frame(304,3,2,0); /* A dead guest can spectate the surviving teammate. */
    assert(oso_client_snapshot(players)==2 && oso_dead()==2 && !oso_restarted());
    frame(305,3,0,0);
    frame(306,3,0,0);
    assert(oso_remote_trail(1)->count>=2);
    unsigned long epoch=oso_snapshot_epoch();
    row("GENERATIONS 4 2 0 0");
    assert(oso_snapshot_epoch()!=epoch && !oso_position(1,point));
    assert(!oso_remote_trail(1)->count);
    frame(307,3,0,0);
    assert(oso_position(1,point) && point[0]==307 && oso_remote_trail(1)->count==1);
    /* Late legacy greeting, then missing rotation, then a confirmed lease.
     * None of the unsuccessful exchanges may replace the original proof. */
    strcpy(last_ip,"127.0.0.1");
    last_port=28772;
    row("STATE 308 1 2 3 1 4 5 6");
    assert(!read_line("WREF 308 306 3 3 1 0 ."));
    assert(oso_reconnecting() && !oso_snapshot_tick() && !oso_seat() && !control);
    uint32_t started_at=retry.started;
    assert(!read_line("ID 1") && retry.slot==2 && retry.started==started_at);
    row("ID 2");
    assert(!read_line("FULL") && retry.slot==2 && retry.started==started_at);
    assert(ticket[63]=='1');
    subscribe(1);
    assert(ticket[63]=='2' && retry.confirmed);
    row("TOKEN %064x",1);
    assert(ticket[63]=='2');
    row("LEVEL 308 Jail_20 1 2 3 4 5");
    frame(308,3,3,0);
    assert(oso_reconnecting() && !oso_snapshot_tick() && !oso_restarted());
    frame(309,3,0,0);
    assert(!oso_reconnecting() && !strcmp(oso_level_request(),"Jail_20$4$5"));
    assert(oso_restarted() && !oso_restarted() && !oso_level_changed());
    frame(310,3,0,0);
    assert(oso_remote_trail(1)->count==1);
    frame(311,3,3,0);
    assert(oso_team_wipe() && oso_snapshot_tick()==311);
    frame(312,3,0,0);
    assert(oso_restarted() && !oso_restarted());
    row("LEVEL 313 Water_10");
    frame(313,3,3,0);
    assert(!oso_level_changed());
    frame(314,3,0,0);
    assert(oso_level_changed() && !oso_level_changed());
    unsigned members=0,voted=0;
    row("SCENE 315 2701131778");
    frame(315,3,0,0);
    row("VOTE 315 2701131778 3 2");
    assert(oso_scene_votes(&members,&voted) && members==3 && voted==2);
    row("VOTE 314 2701131778 3 3");
    row("VOTE 315 2701131779 3 3");
    assert(!read_line("VOTE 315 2701131778 3 4"));
    assert(oso_scene_votes(&members,&voted) && voted==2);
    frame(316,3,0,0);
    assert(!oso_scene_votes(&members,&voted));
    oso_leave();
    assert(!oso_reconnecting() && !ticket[0] && !oso_snapshot_tick());
    subscribe(0);
    row("LEVEL 1 Morb_00");
    frame(400,3,3,1); /* Gate waiting on a missing lease is not a wipe. */
    assert(oso_snapshot_tick()==400 && oso_encounter_held() && !oso_team_wipe());
    oso_leave();
    subscribe(0);
    row("LEVEL 1 Water_10");
    frame(315,3,0,0);
    row("LIFE 316 0 0");
    row("ACTIVE 316 3");
    row("STATE 316 316 2 3 1 4 5 6");
    row("PLATFORM 316 1 9,32767,0,0,0,32767,0,R1");
    row("WORLD 316 3 3 0 0");
    assert(oso_remote_riders(316)==1 && !oso_remote_trail(1)->count);
    frame(317,3,0,0);
    assert(oso_remote_trail(1)->count==1);
    row("KEYS 318 0 0 0 0 1 1 0 0 6881281 1 0 0");
    frame(318,3,0,0);
    assert(!oso_remote_trail(1)->count);
    frame(319,3,0,0);
    assert(oso_remote_trail(1)->count==1);
    check_stalls();
    oso_leave();
    check_movies();
    check_jano();
    check_delayed_start();
    check_long_session();
    return 0;
}
