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
static int send_limit;
static int fixture_send(SOCKET s,const char *bytes,int count,int flags)
{
    if (send_limit<0) { WSASetLastError(WSAEWOULDBLOCK); return SOCKET_ERROR; }
    return send(s,bytes,send_limit && count>send_limit ? send_limit : count,flags);
}
#define send fixture_send
#define GetFileAttributesA fixture_map
#define getenv fixture_env
#define GetTickCount fixture_time
#include "../oso_net.c"
#undef send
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

static void check_split_votes(void)
{
    unsigned members,voted;
    synthetic_clock=1;
    simulated_ms=200;
    subscribe(0);
    row("LEVEL 1 Learn_10");
    row("SCENE 5521 18");
    row("MOVIE 5521 18 51 5521");
    frame(5521,3,0,0);
    row("VOTE 5521 18 3 0");
    assert(oso_scene_votes(&members,&voted) && members==3 && !voted);
    row("SCENE 5522 18");       /* split TCP delivery */
    oso_vote_scene_skip();
    printf("Split vote tick %lu token %lu\n",vote_tick,vote_token);
#ifdef CHECK_OLD_SPLIT
    assert(!vote_tick && !vote_token);
#else
    assert(vote_tick==5521 && vote_token==18);
#endif
    frame(5522,3,0,0);
    row("VOTE 5522 18 3 3");
    assert(oso_scene_votes(&members,&voted) && voted==3);
    oso_send(20,1);
    assert(!control);
    row("SCENE 5523 0");
    vote_tick=vote_token=0;
    oso_vote_scene_skip();
    assert(!vote_tick && !vote_token);
    frame(5523,3,0,0);
    assert(!oso_scene_votes(&members,&voted) && !oso_scene_active());
    oso_send(0,1);
    oso_send(20,1);
    assert(control==20);  /* fresh left + Jump after host handback */
    row("SCENE 5524 5524");
    frame(5524,3,0,0);
    oso_vote_scene_skip();
    assert(vote_token==5524);
    row("SCENE 5525 5525");
    frame(5525,3,0,0);
#ifndef CHECK_OLD_SPLIT
    assert(!vote_tick && !vote_token);
#endif
    vote_tick=vote_token=0;
    row("SCENE 5526 5525");
    frame(5526,3,0,1);
    oso_send(16,1);
#ifndef CHECK_OLD_SPLIT
    oso_vote_scene_skip();
    assert(!vote_token);
#endif
    assert(!control);
    frame(5527,3,0,0);
    oso_leave();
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

static void walk_frame(unsigned n, double x)
{
    row("SAMPLE %u 1",n);
    row("KEYS %u 0 8 0 0 0 0 0 0 1 131073 0 0",n);
    row("LIFE %u 0 0",n);
    row("ACTIVE %u 3",n);
    row("SCENE %u 0",n);
    row("EGATE %u 0",n);
    row("STATE %u 1 2 3 1 %.3f 5 6",n,x);
    row("WORLD %u 3 3 0 0",n);
}

/* One measured write, a live walking sample, then three camera steps
   without a new observation. Deliver the four whole worlds together. */
static void check_walk_pacing(void)
{
    int hero=1;
    float host[3], local[3]={4.125f,5,6}, x,y,z;
    synthetic_clock=1;
    simulated_ms=2000;
    subscribe(0);
    row("LEVEL 1 Morb_00");
    row("SAMPLE 1 0"); row("KEYS 1 0 0 0 0");
    frame(1,3,0,0);
    oso_send(8,1);
    oso_trace_queue(&prediction,12,++seq,8,1,motion_epoch,1);
    assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
    for (unsigned n=2;n<=7;++n) {
        walk_frame(n,n<=3 ? 4.0 : 4.0+(n-3)*.125);
        if (n>3 && n<7) continue;
        simulated_ms+=16;
        oso_send(8,1);
        oso_preview_local(&hero,2,local);
        if (n==2) { assert(!preview_tick); continue; }
        assert(oso_preview_offset(&hero,2,&x,&y,&z) && x==.0625f && !y && !z);
        if (n==3) {
            for (unsigned gap=1;gap<=3;gap++) {
                float last=x;
                simulated_ms+=17;
                oso_send(8,1);
                oso_preview_local(&hero,2,local);
                assert(oso_preview_offset(&hero,2,&x,&y,&z) && x>last && x-last<.125f);
                assert(oso_position(2,host) && host[0]==4 && sampled_seq==1);
            }
        }
    }
    assert(oso_position(2,host) && host[0]==4.5f && !history.count && sampled_seq==1);
    local[0]=4.6f;
    local[1]=5.1f;
    oso_send(9,1);
    oso_preview_local(&hero,2,local);
    assert(oso_preview_offset(&hero,2,&x,&y,&z) && x>0 && y>0 && x+y<=.5f);
    oso_send(0,1);
    oso_preview_local(&hero,2,local);
    assert(!oso_preview_offset(&hero,2,&x,&y,&z)); /* changed direction cannot brake */
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(oso_preview_offset(&hero,2,&x,&y,&z));
    walk_frame(8,4.5);
    walk_frame(9,20);
    walk_frame(10,4.5);
    assert(!preview.tick && !oso_preview_offset(&hero,2,&x,&y,&z)); /* out and back */
    oso_leave();
    synthetic_clock=0;
}

/* Two complete rising WORLDs before one guest step, then no update.
   Never let an intervening support, landing or lease boundary disappear. */
static void check_ascent(void)
{
    int hero=1;
    float host[3], local[3]={4,5,6.125f}, x,y,z;
    enum { CLEAN, RIDER, LAND, LEASE, GAP, NO_SAMPLE, STALE, FLAT_LOCAL, END };
    synthetic_clock=1;
    for (int test=CLEAN;test<END;++test) {
        simulated_ms=2000;
        subscribe(0);
        row("LEVEL 1 Morb_00");
        row("SAMPLE 1 0"); row("KEYS 1 0 0 0 0");
        frame(1,3,0,0);
        oso_send(0,1);
        oso_trace_queue(&prediction,12,++seq,0,1,motion_epoch,1);
        assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
        for (unsigned n=2;n<=4;++n) {
            if (n==3 && test==GAP) continue;
            if (n==3 && test==LEASE) row("GENERATIONS 3 2 0 0");
            if (n!=3 || test!=NO_SAMPLE) row("SAMPLE %u 1",n);
            row("KEYS %u 0 0 0 0 0 0 0 0 1 %u 0 0",n,n==3 && test==LAND ? 196609u : 262145u);
            row("LIFE %u 0 0",n);
            row("ACTIVE %u 3",n);
            row("SCENE %u 0",n);
            row("EGATE %u 0",n);
            row("STATE %u 1 2 3 1 4 5 %.3f",n,6+(n-2)*.125);
            if (n==3 && test==RIDER) row("PLATFORM 3 1 9,32767,0,0,0,32767,0,R2");
            row("WORLD %u 3 3 0 0",n);
            if (n==2) {
                oso_send(0,1);
                oso_preview_local(&hero,2,local);
                assert(!preview_tick && preview.airborne && preview.actor==&hero);
            }
        }
        assert(oso_position(2,host) && host[2]==6.25f && guest_leases[1]==2);
        simulated_ms+=test==STALE ? 151 : 17;
        oso_send(0,1);
        const float flat[3]={4,5,6};
        oso_preview_local(&hero,2,test==FLAT_LOCAL ? flat : local);
        assert(oso_preview_offset(&hero,2,&x,&y,&z)==(test==CLEAN));
        if (test==CLEAN) {
            assert(z==.015625f && !x && !y && !history.count && sampled_seq==1);
            assert(!oso_preview_offset(&hero,3,&x,&y,&z));
            assert(oso_position(2,host) && host[2]==6.25f);
            oso_send(0,1);
            oso_preview_local(&hero,2,host);
            assert(!oso_preview_offset(&hero,2,&x,&y,&z)); /* no local rise */
        }
        oso_leave();
    }
    synthetic_clock=0;
}

static void check_command_replay(void)
{
    int hero=1;
    float host[3]={4,5,6}, local[3]={4.125f,5,6}, x,y,z;
    synthetic_clock=1;
    simulated_ms=2000;
    subscribe(0);
    row("HEADING 1");
    row("LEVEL 1 Morb_00");
    row("SAMPLE 1 0"); row("KEYS 1 0 0 0 0");
    frame(1,3,0,0);
    fixture_heading=65536;
    oso_send(8,1);
    oso_trace_queue(&prediction,12,++seq,8,1,motion_epoch,1);
    prediction.heading=control_heading;
    assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
    for (unsigned n=2;n<=13;n++) {
        row("SAMPLE %u 1",n);
        row("KEYS %u 0 8 0 0 0 0 0 0 1 131073 0 0",n);
        frame(n,3,0,0);
        if (n>8) { fixture_heading=1; local[0]=4.0625f; }
        oso_send(8,1);
        oso_preview_local(&hero,2,local);
        if (n==5 || n==8) {
            oso_trace_queue(&prediction,12,++seq,8,n,motion_epoch,n);
            prediction.heading=control_heading;
            assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
        }
        if (n==12) assert(preview.x==.25f);
    }
    /* Two unequal spans: 6..8 at .125, 9..13 at .0625. Replay still
       gives .1875 (checked below); split the final .25 before expiry. */
    assert(oso_preview_offset(&hero,2,&x,&y,&z) && x==.125f && !y && !z);
    assert(oso_position(2,local) && !memcmp(local,host,sizeof host));
    assert(history.count==2 && sampled_seq==1 && prediction.latest==3);
    OsoPreview p=preview;
    p.x=.25f;
    OsoInputHistory h=history;
    OsoInputTrace t=prediction;
    assert(!replay_delayed_walk(&p,&h,&t,1,32768,0,0)); /* camera swing, same keys */
    assert(!replay_delayed_walk(&p,&h,&t,1,0,0,0));
    assert(!replay_delayed_walk(&p,&h,&t,1,1,.125f,0)); /* host catching up */
    assert(!replay_delayed_walk(&p,&h,&t,262145,1,0,0));
    ++h.epoch;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0));
    h=history; h.inputs[1].mask=0;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0));
    h=history; ++h.inputs[0].seq;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0));
    h=history; h.inputs[1].heading=0;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0));
    h=history; h.inputs[1].step=p.step;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0));
    h=history;
    OsoLocalDelta *d=&p.deltas[p.count-2];
    d->x=0;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0)); /* blocked */
    d->y=.0625f;
    assert(!replay_delayed_walk(&p,&h,&t,1,1,0,0)); /* turn */
    d->x=.0625f; d->y=0;
    assert(p.x==.25f && !p.y);
    assert(replay_delayed_walk(&p,&h,&t,1,1,0,0) && p.x==.1875f);
    oso_trace_queue(&t,12,4,8,13,motion_epoch,13);
    t.heading=1;
    assert(!oso_trace_written(&t,11) && !replay_delayed_walk(&p,&h,&t,1,1,0,0));
    ++t.step;
    assert(oso_trace_written(&t,1) && oso_history_written(&h,&t) && !h.inputs[2].heading);
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(!preview.tick && !oso_preview_offset(&hero,2,&x,&y,&z)); /* original expiry */
    row("SAMPLE 14 2"); row("KEYS 14 0 0 0 0 0 0 0 0 1 1 0 0");
    frame(14,3,0,0);
    assert(!preview.tick && history.count==2); /* neutralized by host */
    row("SAMPLE 15 3"); row("KEYS 15 0 8 0 0 0 0 0 0 1 131073 0 0");
    frame(15,3,0,0);
    assert(!history.count && preview.ack.seq==3 && !preview.count);
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(!oso_preview_offset(&hero,2,&x,&y,&z)); /* new anchor, no replay */
    fixture_heading=0;
    oso_leave();
    synthetic_clock=0;
}

/* A confirmed crossing while one more matching write is pending.
   The lead preceding a contact must shrink along its existing ray. */
static void check_crossing(void)
{
    int hero=1;
    float x,y,z,host[3],local[3]={4.125f,5,6};
    synthetic_clock=1;
    simulated_ms=2000;
    subscribe(0);
    row("LEVEL 1 Morb_00");
    row("SAMPLE 1 0"); row("KEYS 1 0 0 0 0");
    frame(1,3,0,0);
    oso_send(8,1);
    oso_trace_queue(&prediction,12,++seq,8,1,motion_epoch,1);
    assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
    for (unsigned n=2;n<=5;++n) {
        row("SAMPLE %u 1",n);
        row("KEYS %u 0 8 0 0 0 0 0 0 1 131073 0 0",n);
        row("LIFE %u 0 0",n);
        row("ACTIVE %u 3",n);
        row("SCENE %u 0",n);
        row("EGATE %u 0",n);
        row("STATE %u 1 2 3 1 4 %.3f 6",n,n==5 ? 5.125 : 5.);
        row("WORLD %u 3 3 0 0",n);
        oso_send(8,1);
        oso_preview_local(&hero,2,local);
        if (n==4) {
            oso_trace_queue(&prediction,12,++seq,8,n,motion_epoch,n);
            assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
        }
    }
    assert(oso_position(2,host) && host[0]==4 && host[1]==5.125f);
    assert(oso_preview_offset(&hero,2,&x,&y,&z) && !z && x>0 && y<0);
    assert(fabsf(x*x+y*y-.0625f)<.000001f);
    OsoPreview p=preview;
    OsoInputTrace t=prediction;
    p.x=.375f; p.y=0;
    t.remaining=1;
    assert(!taper_walk(&p,&history,&t,131073,.25f,0,0,.125f));
    t.remaining=0;
    assert(!taper_walk(&p,&history,&t,131073,.25f,0,.125f,0)); /* aligned */
    assert(!taper_walk(&p,&history,&t,131073,.25f,0,0,0)); /* no movement */
    assert(!taper_walk(&p,&history,&t,262145,.25f,0,0,.125f)); /* jump */
    assert(!taper_walk(&p,&history,&t,131073,.375f,0,0,.125f)); /* would step back */
    assert(taper_walk(&p,&history,&t,131073,.25f,0,0,.125f) && p.x==.25f && !p.y);
    simulated_ms+=151;
    assert(!oso_preview_offset(&hero,2,&x,&y,&z)); /* stale WORLD and controls */
    simulated_ms=last_control=last_world=2200;
    oso_preview_cancel(); /* wall or change of support at the view boundary */
    assert(!oso_preview_offset(&hero,2,&x,&y,&z) && !preview.count);
    walk_frame(6,4);
    oso_send(8,1);
    oso_preview_local(&hero,2,local);
    assert(!oso_preview_offset(&hero,2,&x,&y,&z)); /* repeated receipt */
    oso_leave();
    synthetic_clock=0;
}

/* Feed the real WORLD commit path. Even when the six-frame total resets
   prediction, only a fully witnessed, flat and straight run can be eased. */
static void check_ground_burst(void)
{
    enum { THREE, FOUR, FIVE, SIX, ONE, TWO, SEVEN, RIDER, AIR, CLIP, GAP, LEASE,
           MISSING, BEND, REVERSE, WARP, HEIGHT, FAST, NEW_ACTOR, GENERATION,
           COAST, RISE, EXPIRED, STALE, PARTIAL, CONTACT, ACTION, LOST, END };
    int hero=1,other=2;
    synthetic_clock=1;
    for (int test=THREE;test<END;++test) {
        simulated_ms=2000;
        subscribe(0);
        row("LEVEL 1 Morb_00");
        row("SAMPLE 1 0"); row("KEYS 1 0 0 0 0");
        frame(1,3,0,0);
        oso_send(0,1);
        oso_trace_queue(&prediction,12,++seq,0,1,motion_epoch,1);
        assert(oso_trace_written(&prediction,12) && oso_history_written(&history,&prediction));
        unsigned count=test<=SIX ? 3+test : test==ONE ? 1 : test==TWO ? 2 : test==SEVEN ? 7 : 6;
        float base[3]={4,5,6},host[3],x,y,z;
        for (unsigned n=2;n<=count+2;n++) {
            if (n==4 && test==GAP) continue;
            if (n==4 && test==LEASE) row("GENERATIONS 3 2 0 0");
            if (n!=4 || test!=MISSING) row("SAMPLE %u 1",n);
            unsigned anim=n==4 && test==AIR ? 262145u : n==4 && test==CLIP ? 1u : 131073u;
            row("KEYS %u 0 0 0 0 0 0 0 0 1 %u 0 0",n,anim);
            row("LIFE %u 0 0",n);
            row("ACTIVE %u 3",n);
            row("SCENE %u 0",n);
            row("EGATE %u 0",n);
            double a=4+(n-2)*.125,b=5,c=6;
            if (test==BEND && n>=4) { a=4.125; b+=(n-3)*.125; }
            if (test==REVERSE && n>=4) a-=.25;
            if (test==WARP && n==4) a+=2.;
            if (test==HEIGHT && n==4) c+=.01;
            if (test==FAST && n>=4) a+=.0625;
            row("STATE %u 1 2 3 1 %.5f %.5f %.5f",n,a,b,c);
            if (n==4 && test==RIDER) row("PLATFORM 4 1 9,32767,0,0,0,32767,0,R2");
            row("WORLD %u 3 3 0 0",n);
            if (n==2) {
                if (test==EXPIRED) prediction.step=12;
                oso_send(0,1);
                oso_preview_local(&hero,2,base);
                assert(!preview_tick && burst.actor==&hero);
            }
        }
        simulated_ms+=test==STALE ? 151 : 17;
        oso_send(test==ACTION ? 32 : 0,test!=LOST);
        if (test==PARTIAL) prediction.remaining=1;
        if (test==COAST) base[0]-=.03f;
        if (test==RISE) base[2]+=.01f;
        const void *actor=test==NEW_ACTOR ? &other : &hero;
        uint64_t gen=test==GENERATION ? 3 : 2;
        if (test==CONTACT) oso_preview_cancel();
        else oso_preview_local(actor,gen,base);
        assert(oso_preview_offset(actor,gen,&x,&y,&z)==(test<=SIX));
        if (test<=SIX) {
            assert(!preview_tick && !preview.count && !preview.braking);
            assert((preview.tick==0)==(count>=5)); /* original aggregate reset */
            assert(fabsf(x+.04125f)<.000001f && !y && !z);
            assert(!oso_preview_offset(&other,2,&x,&y,&z));
            assert(!oso_preview_offset(&hero,3,&x,&y,&z));
            assert(oso_position(2,host) && host[0]==4+count*.125f && host[1]==5 && host[2]==6);
            simulated_ms+=151;
            assert(!oso_preview_offset(&hero,2,&x,&y,&z));
            simulated_ms-=151;
            assert(oso_preview_offset(&hero,2,&x,&y,&z));
            oso_send(0,1);
            assert(!oso_preview_offset(&hero,2,&x,&y,&z));
            oso_preview_local(&hero,2,host);
            assert(!oso_preview_offset(&hero,2,&x,&y,&z));
        }
        oso_leave();
    }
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

/* Read exactly one control from the real nonblocking WinSock poll. */
static void heartbeat(SOCKET relay,unsigned mask,unsigned long source)
{
    char actual[128], expected[128];
    unsigned long number=seq+1;
    oso_poll();
    assert(seq==number && !pending);
    for (unsigned i=0;;++i) {
        assert(i+1<sizeof actual && recv(relay,actual+i,1,0)==1);
        if (actual[i]=='\n') { actual[i+1]=0; break; }
    }
    /* A receipt probe during the hold carries no camera authority. */
    snprintf(expected,sizeof expected,"INPUTT %lu %u %lu%s\n",number,mask,source,
             source && !receipts.resume_after ? " 49153" : "");
    if (strcmp(actual,expected)) fprintf(stderr,"expected %sreceived %s",expected,actual);
    assert(!strcmp(actual,expected));
    assert(prediction.tick==source && prediction.mask==mask && prediction.latest==number);
}

static void check_heartbeat(void)
{
    WSADATA data;
    struct sockaddr_in addr={0};
    int size=sizeof addr,timeout=2000;
    u_long nonblock=1;
    const char queued[]="LIFE 21777 0 0\nACTIVE 21777 3\nSTATE 21777 1 2 3 1 4 5 6\nWORLD 21777 3 3 0 0\n";
    assert(!WSAStartup(MAKEWORD(2,2),&data));
    SOCKET listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(listener,(struct sockaddr *)&addr,size) && !listen(listener,1));
    assert(!getsockname(listener,(struct sockaddr *)&addr,&size));
    sock=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    assert(!connect(sock,(struct sockaddr *)&addr,size));
    SOCKET relay=accept(listener,NULL,NULL);
    assert(relay!=INVALID_SOCKET && !closesocket(listener));
    assert(!ioctlsocket(sock,FIONBIO,&nonblock));
    assert(!setsockopt(relay,SOL_SOCKET,SO_RCVTIMEO,(char *)&timeout,sizeof timeout));
    synthetic_clock=1;
    simulated_ms=UINT32_MAX-200u;
    subscribe(0);
    row("HEADING 1");
    row("LEVEL 1 Rhop_10");
    frame(21774,3,0,0);
    pending=0; /* subscriptions already handled by subscribe() */
    fixture_heading=49153;
    sent=simulated_ms-50u;
    oso_send(20,1);
    heartbeat(relay,20,21774);
    simulated_ms+=150;
    heartbeat(relay,20,21774);
    /* No device call during the stall. WORLD is waiting in the same poll
       which discards the old command, before the next playing step. */
    simulated_ms+=342;
    assert(send(relay,queued,sizeof queued-1,0)==sizeof queued-1);
    for (unsigned i=0;;++i) {
        u_long bytes;
        assert(!ioctlsocket(sock,FIONREAD,&bytes) && i<2000);
        if (bytes==sizeof queued-1) break;
        Sleep(1);
    }
    heartbeat(relay,0,0);
    assert(awaiting_control && oso_snapshot_tick()==21777);
    oso_send(20,1);
    heartbeat(relay,4,21777);
    simulated_ms+=50;
    oso_send(16,1); /* blocked Jump alone is not a measured neutral */
    heartbeat(relay,0,0);
    simulated_ms+=50;
    oso_send(0,0);
    heartbeat(relay,0,0);
    simulated_ms+=50;
    oso_send(0,1);
    heartbeat(relay,0,21777);
    oso_send(16,1);
    heartbeat(relay,16,21777);
    simulated_ms+=50;
    frame(21778,3,0,0);
    oso_send(0,0);
    heartbeat(relay,0,0);
    oso_send(20,1);
    assert(control==4);
    oso_send(0,1);
    oso_send(20,1);
    heartbeat(relay,20,21778);
    simulated_ms+=120;
    frame(21779,3,0,0);
    simulated_ms+=31; /* fresh WORLD but no new device sample */
    heartbeat(relay,0,0);
    oso_send(20,1);
    assert(control==4);
    simulated_ms+=50;
    oso_input_focus(0);
    oso_send(0,1);
    heartbeat(relay,0,0);
    oso_input_focus(1);
    oso_send(20,1);
    assert(!control); /* background zero did not release either held key */
    oso_send(0,1);
    simulated_ms+=50;
    frame(21780,3,0,0);
    current_vehicle.pilot=2;
    receipts.resume_after=seq;
    awaiting_control=1;
    oso_send(20,1);
    heartbeat(relay,0,0);
    simulated_ms+=50;
    oso_send(0,1);
    heartbeat(relay,0,21780);
    receipts=(OsoInputReceipts){0};
    frame(21781,3,0,0);
    oso_send(20,1);
    send_limit=-1;
    oso_poll();
    assert(blocked_write && pending && !strncmp(tx,"INPUTT ",7));
    simulated_ms+=151;
    send_limit=0;
    heartbeat(relay,0,0); /* never send the untouched pre-stall command */
    frame(21782,3,0,0);
    oso_send(0,1);
    oso_send(20,1);
    send_limit=4;
    oso_poll();
    assert(blocked_write && pending && !strncmp(tx,"TT ",3));
    simulated_ms+=151;
    send_limit=0;
    oso_poll();
    assert(sock!=INVALID_SOCKET && blocked_write);
    simulated_ms+=199;
    oso_poll();
    assert(sock==INVALID_SOCKET && !pending && !control);
    char partial[32];
    assert(recv(relay,partial,sizeof partial,MSG_WAITALL)==4 && !memcmp(partial,"INPU",4));
    close_session("fixture");
    assert(!closesocket(relay) && !WSACleanup());
    fixture_heading=synthetic_clock=0;
    puts("PASS timed WinSock heartbeats, queued WORLD, physical release and pilot probe");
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
    check_split_votes();
    check_jano();
    check_delayed_start();
    check_command_replay();
    check_walk_pacing();
    check_crossing();
    check_ground_burst();
    check_ascent();
    check_long_session();
    check_heartbeat();
    return 0;
}
