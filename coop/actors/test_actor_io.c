/* cc -std=c99 -Wall -Wextra -pedantic actors/test_actor_io.c -o test_actor_io */
#include <assert.h>
#define RAYMAN2_REGRESS 1
#include "oso_actor_io.h"

signed char IPT_g_cJoystickXcenter,IPT_g_cJoystickYcenter;
signed char g_cJoystickXmin,g_cJoystickXmax,g_cJoystickYmin,g_cJoystickYmax;

static void test_virtual_calibration(void)
{
    OsoPadCalibration peers[3];
    IPT_g_cJoystickXcenter=19; IPT_g_cJoystickYcenter=-23;
    g_cJoystickXmin=-91; g_cJoystickXmax=88;
    g_cJoystickYmin=-77; g_cJoystickYmax=80;
    for (int i=0;i<3;i++) {
        peers[i]=oso_pad_neutral();
        oso_swap_calibration(&peers[i]);
        assert(!IPT_g_cJoystickXcenter && !IPT_g_cJoystickYcenter);
        assert(g_cJoystickXmin==-50 && g_cJoystickXmax==50);
        assert(g_cJoystickYmin==-50 && g_cJoystickYmax==50);
        /* A native calibration write belongs to this actor only. */
        g_cJoystickXmin=(signed char)(-55-i);
        g_cJoystickYmax=(signed char)(60+i);
        oso_swap_calibration(&peers[i]);
        assert(IPT_g_cJoystickXcenter==19 && IPT_g_cJoystickYcenter==-23);
        assert(g_cJoystickXmin==-91 && g_cJoystickXmax==88);
        assert(g_cJoystickYmin==-77 && g_cJoystickYmax==80);
    }
    for (int i=2;i>=0;i--) {
        oso_swap_calibration(&peers[i]);
        assert(g_cJoystickXmin==-55-i && g_cJoystickYmax==60+i);
        oso_swap_calibration(&peers[i]);
    }
    peers[1]=oso_pad_neutral();
    assert(peers[1].min_x==-50 && peers[1].max_y==50);
    assert(peers[0].min_x==-55 && peers[2].max_y==62);
}

static struct {
    OsoInputAge input;
    const char *status;
    int error;
    unsigned seat;
} poll;

void oso_audit_input(unsigned seat, const OsoInputAge *a, const char *status, int error)
{
    poll.input=*a;
    poll.status=status;
    poll.error=error;
    poll.seat=seat;
}

static FILE *record(const char *s)
{
    FILE *f = tmpfile();
    assert(f);
    fputs(s, f);
    rewind(f);
    return f;
}

static void test_clocked_mailbox(void)
{
#if defined(_WIN32) && defined(_MSC_VER)
    OsoInputAge a={0};
    char row[100];
    const char *invalid[]={"1 4@1\n","1 4 2@\n","1 4 2@0\n","1 4 2@-1\n",
                           "1 4 2@18446744073709551616\n","1 4 2@18446744073709551615\n",
                           "1 4 2@1 3\n","1 4 2 0@1\n"};
    for (unsigned i=0;i<sizeof invalid/sizeof invalid[0];++i) {
        FILE *f=record(invalid[i]);
        assert(!oso_mailbox_keys(&a,f) && !a.valid && !a.seen);
        fclose(f);
    }
    for (int neutral=0;neutral<2;++neutral) {
        sprintf(row,"%d %d 1 65536@%llu\n",7290+neutral,neutral ? 0 : 1,
                oso_mailbox_ns()-440751600ull);
        FILE *f=record(row);
        assert(!oso_mailbox_keys(&a,f) && !a.sampled && !a.heading && a.valid && !a.age);
        assert(!strcmp(oso_input_status(&a,f),"TIMEOUT"));
        assert(a.raw==(neutral ? 0 : 1) && a.generation==1);
        fclose(f);
    }
    sprintf(row,"7292 1 1 49153@%llu\n",oso_mailbox_ns());
    FILE *f=record(row);
    assert(oso_mailbox_keys(&a,f)==1 && a.sampled && a.heading==49153 && !a.age);
    for (int i=1;i<=15;i++) {
        rewind(f);
        assert(oso_mailbox_keys(&a,f)==(i<15));
    }
    assert(!a.sampled && a.age==15 && !a.heading);
    fclose(f);
#endif
}

static int opens, blocked;
static unsigned long open_error;
static FILE *open_input(const char *text, const char *mode)
{
    assert(!strcmp(mode,"rb"));
    if (++opens <= blocked) {
#if defined(_WIN32) && defined(_MSC_VER)
        _set_doserrno(open_error);
#endif
        errno=EACCES;
        return NULL;
    }
    return record(text);
}

static void test_published_snapshot(void)
{
#if defined(_WIN32) && defined(_MSC_VER)
    char tmp[MAX_PATH],fresh[MAX_PATH],path[MAX_PATH];
    OsoInputAge a={0};
    DWORD len=GetTempPathA(MAX_PATH,tmp);
    assert(len && len<MAX_PATH);
    assert(GetTempFileNameA(tmp,"oso",0,path) && GetTempFileNameA(tmp,"oso",0,fresh));
    FILE *f=fopen(fresh,"wb");
    assert(f && fputs("276 1 2 49153\n",f)>=0 && !fclose(f));
    /* Keep a rename handle live across publication to reproduce OPEN 13. */
    HANDLE rename=CreateFileA(fresh,DELETE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                              NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(rename!=INVALID_HANDLE_VALUE && MoveFileExA(fresh,path,MOVEFILE_REPLACE_EXISTING));
    assert(!fopen(path,"rb") && errno==EACCES);
    f=oso_read_snapshot(path);
    assert(f && oso_mailbox_keys(&a,f)==1 && !fclose(f));
    assert(a.seq==276 && a.generation==2 && a.heading==49153 && a.sampled && !a.age);
    assert(CloseHandle(rename));
    /* A real in-place writer must not lend even a valid-looking partial row. */
    HANDLE writer=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                              NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(writer!=INVALID_HANDLE_VALUE);
    f=oso_read_snapshot(path);
    assert(!f && errno==EACCES && !oso_mailbox_keys(&a,f));
    assert(!a.sampled && !a.heading && !a.valid && a.age==1);
    assert(CloseHandle(writer) && DeleteFileA(path));
    assert(!oso_read_snapshot(path) && errno==ENOENT);
#endif
}

static void test_poll_reasons(void)
{
    OsoInputAge a={0};
    assert(oso_poll_input(1,&a,open_input,"70 18\n")==18);
    assert(poll.seat==1 && poll.input.valid && !poll.input.age && !poll.input.generation);
    assert(!strcmp(poll.status,"OK") && !poll.error && !poll.input.sampled);
    opens=0; blocked=1; open_error=5; /* Access denied is not a sharing violation. */
    assert(!oso_poll_input(1,&a,open_input,"70 18\n") && opens==1);
    assert(!strcmp(poll.status,"OPEN") && poll.error==EACCES);
    assert(!poll.input.valid && !poll.input.raw && poll.input.age==1);
    assert(oso_poll_input(1,&a,open_input,"70 18\n")==18 && poll.input.age==2);
    assert(!oso_poll_input(1,&a,open_input,"70 18 extra\n"));
    assert(!strcmp(poll.status,"INVALID") && !poll.error && !poll.input.valid);
    for (unsigned i=4;i<15;i++) assert(oso_poll_input(1,&a,open_input,"70 18\n")==18);
    assert(!oso_poll_input(1,&a,open_input,"70 18\n"));
    assert(!strcmp(poll.status,"EXPIRED") && poll.input.age==15 && poll.input.raw==18);
    assert(!oso_poll_input(1,&a,open_input,"0 0\n"));
    assert(!strcmp(poll.status,"RELEASE") && poll.input.valid && !poll.input.seq);
    assert(!oso_poll_input(2,&a,open_input,"1 0 42\n"));
    assert(!strcmp(poll.status,"OK") && poll.seat==2 && poll.input.generation==42);
    assert(!poll.input.raw && poll.input.sampled);
    assert(oso_poll_input(2,&a,open_input,"1 18 43\n")==18);
    assert(poll.input.generation==43 && !poll.input.age && poll.input.sampled);
#if defined(_WIN32) && defined(_MSC_VER)
    opens=0; blocked=1; open_error=32;
    assert(oso_poll_input(2,&a,open_input,"1 18 43\n")==18 && opens==2);
    assert(!strcmp(poll.status,"OK") && poll.error==EACCES && poll.input.age==1);
    errno=EACCES; /* A successful fopen need not clear an old error. */
    assert(oso_poll_input(2,&a,open_input,"1 18 43\n")==18 && opens==3);
    assert(!strcmp(poll.status,"OK") && !poll.error && poll.input.age==2);
    opens=0; a.age=14;
    assert(!oso_poll_input(2,&a,open_input,"1 18 43\n") && opens==2);
    assert(!strcmp(poll.status,"EXPIRED") && a.age==15 && !a.sampled);
    opens=0;
    assert(!oso_poll_input(2,&a,open_input,"0 0\n") && opens==2);
    assert(!strcmp(poll.status,"RELEASE") && !a.sampled && !a.seq);
    opens=0;
    assert(!oso_poll_input(2,&a,open_input,"1 0 44\n") && opens==2);
    assert(!strcmp(poll.status,"OK") && a.generation==44 && !a.raw);
    opens=0;
    assert(!oso_poll_input(2,&a,open_input,"1 18 x\n") && opens==2);
    assert(!strcmp(poll.status,"INVALID") && !a.valid && !a.sampled);
    /* Whale_05 P2: a replacement can still be in progress on the immediate
       retry. Only a fresh read can supply the next heading and receipt. */
    opens=blocked=0;
    assert(oso_poll_input(2,&a,open_input,"275 1 2 49153\n")==1);
    opens=0; blocked=2; a.age=5;
    assert(oso_poll_input(2,&a,open_input,"276 1 2 49153\n")==1 && opens==3);
    assert(!strcmp(poll.status,"OK") && poll.error==EACCES && a.sampled);
    assert(a.seq==276 && a.generation==2 && a.heading==49153 && !a.age);
    opens=0; a.age=14;
    assert(!oso_poll_input(2,&a,open_input,"276 1 2 49153\n") && opens==3);
    assert(!strcmp(poll.status,"EXPIRED") && a.age==15 && !a.sampled && !a.heading);
    opens=0;
    assert(!oso_poll_input(2,&a,open_input,"0 0\n") && opens==3);
    assert(!strcmp(poll.status,"RELEASE") && !a.seq && !a.sampled);
    opens=blocked=0;
    assert(oso_poll_input(2,&a,open_input,"277 1 2 49153\n")==1);
    opens=0; blocked=3;
    assert(!oso_poll_input(2,&a,open_input,"278 1 2 49153\n") && opens==3);
    assert(!strcmp(poll.status,"OPEN") && poll.error==EACCES && a.age==1);
    assert(!a.valid && !a.raw && !a.sampled && !a.heading && a.seq==277);
#endif
}

static void *spawn(void *ctx, unsigned seat, uint64_t lease)
{
    assert(lease);
    return &((int *)ctx)[seat - 1];
}

static void drop(void *ctx, unsigned seat, void *actor)
{
    assert(actor == &((int *)ctx)[seat - 1]);
}

static void test_host_presence(void)
{
    int actors[4], hero;
    OsoSeatOps ops={actors,spawn,drop};
    OsoSeats s={0};
    OsoSeatFrame frame;
    uint64_t serial=1;
    unsigned long ids[]={11,22,33,44};
    assert(oso_seats_open(&s,ops,&hero,1,serial,1,1));
    oso_actor_frame(&frame,&s,15,0,&serial);
    frame.keys[1]=32;
    assert(oso_seats_apply(&s,&frame)==1 && serial==4);
    /* All sockets temporarily held. Only the hero template remains. */
    for (unsigned tick=0;tick<5;++tick) {
        for (unsigned i=0;i<4;++i)
            oso_host_presence(&s,i,ids[i],ids[i],0,&serial);
        oso_actor_frame(&frame,&s,1,0,&serial);
        assert(oso_seats_apply(&s,&frame)==1 && oso_seat_actor(&s,1)==&hero);
        for (unsigned i=1;i<4;++i)
            assert(!s.slot[i].actor && !s.slot[i].lease && s.reserved[i]==i+1);
    }
    for (unsigned i=0;i<4;++i) oso_host_presence(&s,i,ids[i],ids[i],15,&serial);
    oso_actor_frame(&frame,&s,15,0,&serial);
    frame.keys[1]=32;
    assert(oso_seats_apply(&s,&frame)==1 && serial==4);
    for (unsigned i=0;i<4;++i) assert(s.slot[i].lease==i+1);
    assert(oso_seat_key(&s,2,32)==1); /* old controls did not survive */
    /* Same-poll replacements must invalidate both P1 and P2, including
     * the case where the relay never observed an empty frame. */
    oso_host_presence(&s,0,11,55,15,&serial);
    oso_host_presence(&s,1,22,66,15,&serial);
    oso_actor_frame(&frame,&s,15,0,&serial);
    assert(oso_seats_apply(&s,&frame)==1);
    assert(s.slot[0].actor==&hero && s.slot[0].lease==5 && s.localLease==5);
    assert(s.slot[1].lease==6 && s.slot[2].lease==3 && s.slot[3].lease==4);
    assert(oso_seat_key(&s,2,32)==-2);
    /* Expired reservation, then replacement. No old lease can return. */
    oso_host_presence(&s,2,33,33,11,&serial);
    oso_actor_frame(&frame,&s,11,0,&serial);
    assert(oso_seats_apply(&s,&frame)==1 && s.reserved[2]==3);
    oso_host_presence(&s,2,33,0,11,&serial);
    oso_host_presence(&s,0,55,0,10,&serial);
    oso_actor_frame(&frame,&s,11,0,&serial);
    assert(oso_seats_apply(&s,&frame)==1 && !s.reserved[2] && s.slot[0].actor==&hero);
    oso_host_presence(&s,0,0,77,15,&serial);
    oso_host_presence(&s,2,0,88,15,&serial);
    oso_actor_frame(&frame,&s,15,0,&serial);
    assert(oso_seats_apply(&s,&frame)==1);
    assert(s.slot[0].lease==7 && s.slot[2].lease==8);
    assert(s.slot[1].lease==6 && s.slot[3].lease==4);
    oso_seats_close(&s);
}

static void test_recovered_controls(void)
{
    unsigned hero[4]={0};
    for (unsigned seat=2;seat<=4;++seat) {
        unsigned i=seat-1;
        OsoSeats s={0};
        OsoInputAge input={0},applied={0};
        OsoSeatFrame frame;
        uint64_t serial=5;
        s.hero=&hero[0]; s.local=1; s.localLease=1;
        for (unsigned j=0;j<4;j++) {
            s.slot[j].actor=&hero[j];
            s.slot[j].lease=j+1;
        }
        oso_actor_frame(&frame,&s,15,0,&serial);
        frame.keys[i]=oso_poll_input(seat,&input,open_input,"91 49 32\n");
        applied=input;
        assert(frame.keys[i]==49 && applied.sampled);
        frame.keys[0]=4;
        for (unsigned t=0;t<45;t++) {
            assert(oso_seats_apply(&s,&frame)==1);
            ++frame.tick;
        }
        assert(oso_seat_key(&s,seat,32)==45);
        assert(!oso_recovered_input(&s,1,&hero[0],&input,&applied));
        assert(!oso_recovered_input(&s,seat,&hero[0],&input,&applied));
        assert(!oso_recovered_input(&s,seat,&hero[seat==4?1:3],&input,&applied));
        assert(oso_seat_key(&s,seat,32)==45 && applied.sampled);
        assert(oso_recovered_input(&s,seat,&hero[i],&input,&applied));
        assert(!applied.sampled && input.seen && input.generation==32 && input.seq==91);
        assert(!s.slot[i].current && !s.slot[i].previous && s.slot[i].lease==seat);
        assert(oso_seat_key(&s,seat,32)==-2 && oso_seat_key(&s,1,4)==45);
        frame.keys[i]=oso_poll_input(seat,&input,open_input,"91 49 32\n");
        assert(!frame.keys[i] && oso_seats_apply(&s,&frame)==1);
        assert(oso_seat_key(&s,seat,32)==-2);
        ++frame.tick;
        frame.keys[i]=oso_poll_input(seat,&input,open_input,"92 40 32\n");
        assert(oso_seats_apply(&s,&frame)==1);
        assert(oso_seat_key(&s,seat,32)==1 && oso_seat_key(&s,seat,8)==1);
        assert(oso_seat_key(&s,seat,16)<-1 && oso_seat_key(&s,1,4)==47);
    }
}

static void test_guide_lead(void)
{
    int guide,cam,other;
    OsoGuideLead lead={0};
    /* Two observed approaches by the second guide, one by the first.
       Exercise the third guide with a synthetic direct camera handoff. */
    for (int path=0;path<4;path++) {
        long id=path==3 ? 63 : path ? 79 : 54;
        unsigned long start=path==0 ? 1624 : path==1 ? 3819 : 4099;
        unsigned long page=start+(path==0 ? 175 : path==1 ? 101 : 146);
        unsigned long draw=start+(path==0 ? 133 : path==1 ? 57 : 102);
        oso_lead_observe(&lead,start,&guide,id,23,32,0,2,3,11);
        oso_lead_observe(&lead,start,&guide,id,23,32,1,4,2,4);
        assert(!oso_lead_active(&lead,start+1));
        oso_lead_observe(&lead,start+1,&cam,2,1,1,0,1,9,9);
        for (unsigned long t=start+2;t<=page;t++) {
            if (path==2 && t==start+71)
                oso_lead_observe(&lead,t,&guide,id,23,32,0,3,10,11);
            if (t==draw) {
                oso_lead_observe(&lead,t,&guide,id,23,32,0,path==2 ? 10 : 3,4,11);
                oso_lead_observe(&lead,t,&guide,id,23,32,1,2,3,4);
            }
            assert(oso_lead_active(&lead,t));
        }
        oso_lead_observe(&lead,page,&guide,id,23,32,0,4,11,11);
        assert(!oso_lead_active(&lead,page+1));
    }
    for (int path=0;path<9;path++) {
        lead=(OsoGuideLead){0};
        oso_lead_observe(&lead,1,&guide,path==0 ? 55 : 54,23,32,0,2,3,path==1 ? 10 : 11);
        if (path!=2) oso_lead_observe(&lead,1,&guide,54,23,32,1,4,2,4);
        oso_lead_observe(&lead,path==3 ? 3 : 2,&cam,2,1,path==4 ? 2 : 1,0,1,9,9);
        assert(oso_lead_active(&lead,3)==(path>=5));
        if (path==5) oso_lead_observe(&lead,4,&cam,2,1,1,0,9,1,9);
        if (path==6) oso_lead_observe(&lead,4,&other,54,23,32,0,3,4,11);
        if (path==7) oso_lead_observe(&lead,4,&guide,54,23,32,0,3,10,11);
        assert(!oso_lead_active(&lead,path==8 ? 242 : 5));
    }
    for (unsigned flags=0;flags<64;flags++)
        assert(oso_lead_grounded(flags,0,1)==(flags==1));
    assert(!oso_lead_grounded(1,1,1) && !oso_lead_grounded(1,0,0));
}

static void test_heading(void)
{
    OsoInputAge seats[4]={{0}};
    const char *input[4]={"99 2 4 1\n","99 2 5 16385\n","99 2 6 32769\n","99 2 7 49153\n"};
    const float expected[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
    float x,y;
    for (unsigned i=0;i<4;i++) {
        FILE *f=record(input[i]);
        assert(oso_mailbox_keys(&seats[i],f)==2 && seats[i].sampled);
        fclose(f);
    }
    for (unsigned i=0;i<4;i++) {
        assert(oso_decode_camera_axis(seats[i].heading,&x,&y));
        assert(fabs(x-expected[i][0])<1e-5 && fabs(y-expected[i][1])<1e-5);
        assert(oso_encode_camera_axis(x,y,0,0)==seats[i].heading);
    }
    assert(!oso_encode_camera_axis(0,0,0,0));
    assert(!oso_encode_camera_axis(NAN,0,1,0));
    assert(oso_encode_camera_axis(0,0,0,-1)==49153);
    assert(!oso_decode_camera_axis(65537,&x,&y) && !oso_decode_camera_axis(0,&x,&y));
    for (unsigned h=1;h<=65536;h++) {
        assert(oso_decode_camera_axis(h,&x,&y));
        assert(oso_encode_camera_axis(x,y,0,0)==h);
    }
    FILE *f=record("100 1 4 65536\r\n");
    assert(oso_mailbox_keys(seats,f)==1 && seats[0].heading==65536);
    for (int step=1;step<=15;step++) {
        rewind(f);
        assert(oso_mailbox_keys(seats,f)==(step<15));
        assert(seats[0].heading==(step<15 ? 65536u : 0u));
    }
    fclose(f);
    f=record("1 0 25 243\n");
    assert(!oso_mailbox_keys(seats,f) && seats[0].heading==243 && seats[0].generation==25);
    fclose(f);
    f=record("2 2 25\n");
    assert(oso_mailbox_keys(seats,f)==2 && !seats[0].heading);
    fclose(f);
}

static void test_bank_swim(void)
{
    char source[523]={0}, guest[523]={0}, expected[523]={0};
    /* A startup guest has its own timers and a zero permission byte. */
    guest[497]=expected[497]=7;
    source[497]=8;
    source[499]=9;
    assert(!oso_enable_bank_swim(source,guest,115,523,498,1));
    source[498]=1;
    assert(!oso_enable_bank_swim(source,guest,114,523,498,1));
    assert(!oso_enable_bank_swim(source,guest,115,522,498,1));
    assert(!oso_enable_bank_swim(source,guest,115,523,499,1));
    assert(!oso_enable_bank_swim(source,guest,115,523,498,0));
    assert(!memcmp(guest,expected,sizeof guest));
    assert(oso_enable_bank_swim(source,guest,115,523,498,1));
    expected[498]=1;
    assert(!memcmp(guest,expected,sizeof guest));
    assert(!oso_enable_bank_swim(source,guest,115,523,498,1));
    source[498]=0;
    assert(!oso_enable_bank_swim(source,guest,115,523,498,1));
    assert(guest[498]==1);
}

static void test_swim_arrival(void)
{
    int actor,other;
    for (int path=0;path<12;path++) {
        OsoIdleArrival s={0};
        double pos[3]={12,5,0};
        for (int t=8;t<=435;t++) {
            if (t<90) pos[2]-=.25; /* Falls during the opening. */
            if (path==10 && t==433) ++pos[1];
            assert(!oso_idle_arrival(&s,t==8 && path!=1,1,0,1,2,
                path==2 && t==132 ? NULL : &actor,path==3 && t==50,
                t>=90 && path!=4,pos,NULL));
        }
        if (path==5) ++pos[0];
        assert(oso_idle_arrival(&s,0,0,path!=6,path==7 ? 3 : 1,path==8 ? 4 : 2,
            path==9 ? &other : &actor,0,path!=11,pos,NULL)==(path==0));
        assert(!s.actor && !oso_idle_arrival(&s,0,0,1,1,2,&actor,0,1,pos,NULL));
    }
}

static void test_bast_arrival(void)
{
    /* bast20-cave-_d7mk79q, boundary 11682. MOVE1 samples are pre-step:
       ENTRY 8..206, R4 guests on the upper floor, P1 free at step 207. */
    int actors[4],hero;
    OsoSeats seats={0};
    OsoSeatFrame frame;
    uint64_t serial=1;
    assert(oso_seats_open(&seats,(OsoSeatOps){actors,spawn,drop},&hero,1,serial,1,1));
    oso_actor_frame(&frame,&seats,15,0,&serial);
    assert(oso_seats_apply(&seats,&frame)==1);
    oso_actor_frame(&frame,&seats,15,0,&serial);
    for (unsigned i=1;i<4;i++) {
        for (int path=0;path<10;path++) {
            OsoIdleArrival s={0};
            for (int t=9;t<=208;t++) {
                double pos[]={70.0301208,-70.0383987,-4.66969156};
                double pilot[]={91.5566406,-85.3886185,-16.5241623};
                if (t<15) { pos[0]=70.030098; pos[1]=-70.0286255; pos[2]=-4.50486374; }
                if (t<15 || path==1) { pilot[0]=70.030098; pilot[1]=-70.0286255; }
                if (path==2 && t==9) ++pilot[0];       /* different spawn */
                if (path==3 && t==30) ++pos[1];       /* left and returned */
                if (path==4 && t==205) ++pos[2];      /* unsettled */
                int refresh=oso_idle_arrival(&s,t==9 && path!=5,t<207,t>=207 && path!=6,
                    path==7 && t==40 ? 0 : frame.lease[0],frame.lease[i],&actors[i],
                    path==8 && t==35,t>=16,pos,path==9 && t==207 ? NULL : pilot);
                assert(refresh==(path==0 && t==207));
                if (refresh) oso_seat_refresh(&seats,i,12,30);
            }
        }
        frame.keys[i]=1;
    }
    assert(oso_seats_apply(&seats,&frame)==1 && seats.slot[0].actor==&hero);
    for (unsigned i=1;i<4;i++) {
        OsoSeat *p=&seats.slot[i];
        assert(p->lease==i+1 && p->restore_hp==12 && p->restore_max==30);
        assert(oso_seat_key(&seats,i+1,1)==1);
    }
}

int main(void)
{
    test_bank_swim();
    test_swim_arrival();
    test_bast_arrival();
    test_heading();
    test_guide_lead();
    test_virtual_calibration();
    test_recovered_controls();
    test_poll_reasons();
    test_published_snapshot();
    test_clocked_mailbox();
    test_host_presence();
    OsoInputAge a[4] = {{0}};
    {
        OsoInputAge x={0};
        const char *invalid[]={"0 8\n","0 1 77\n","1 -1 4\n","-1 2 4\n","2 1 0\n",
                               "4294967296 1\n","3 4294967296 4\n","4 8 7 extra\n",
                               "4 8 7 0\n","4 8 7 65537\n","4 8 7 2 3\n","4 8 0 1\n"};
        for (unsigned j=0;j<sizeof invalid/sizeof invalid[0];j++) {
            FILE *bad=record(invalid[j]);
            assert(!oso_mailbox_keys(&x,bad) && !x.sampled && !x.seen);
            fclose(bad);
        }
        FILE *input=record("13 0 7\n");
        assert(!oso_mailbox_keys(&x,input) && x.sampled && x.generation==7 && x.seq==13);
        for (int i=0;i<15;i++) { rewind(input); oso_mailbox_keys(&x,input); }
        assert(!x.sampled);
        fclose(input);
        input=record("13 1 8\n");
        assert(oso_mailbox_keys(&x,input)==1 && x.sampled && x.generation==8);
        fclose(input);
        input=record("13 1 4294967296\n");
        assert(!oso_mailbox_keys(&x,input) && !x.sampled);
        fclose(input);
        input=record("13 2\n");
        assert(oso_mailbox_keys(&x,input)==2 && !x.sampled);
        fclose(input);
    }
    OsoSeatFrame frame;
    OsoSeats s = {0};
    int actors[4], hero;
    OsoSeatOps ops = {actors, spawn, drop};
    uint64_t serial = 1, generation;
    FILE *f = record("13\n");
    {
        OsoHandoff watch = {0};
        assert(oso_swim_template(50u<<16 | 1,0));
        assert(oso_swim_template(50u<<16 | 17,2));
        assert(!oso_swim_template(105u<<16 | 1,2));
        for (unsigned bit=1;bit<=32;bit<<=1)
            if (bit!=2) assert(!oso_swim_template(50u<<16 | 1,bit | 2));
        double pos[3] = {2,3,4};
        /* Never infer a handoff from idle frames, even with a matching pose. */
        for (int i=0; i<20; ++i) assert(!oso_handoff_step(&watch, 2, 0, 105, pos));
        for (unsigned scene=1; scene<=3; ++scene) {
            /* The same seat may stay connected across several sequences. */
            for (int i=0; i<10; ++i) assert(!oso_handoff_step(&watch, 2, 1, scene, pos));
            assert(oso_handoff_step(&watch, 2, 0, scene, pos));
            assert(!oso_handoff_step(&watch, 2, 0, scene, pos));
        }
        /* Arriving on the last locked frame still allows eight observations. */
        assert(!oso_handoff_step(&watch, 3, 1, 0, pos));
        for (int i=0; i<7; ++i) assert(!oso_handoff_step(&watch, 3, 0, 105, pos));
        assert(oso_handoff_step(&watch, 3, 0, 105, pos));
        /* Lease change, blocked seat, animation, position and input recovery. */
        for (int test=0; test<5; ++test) {
            for (int i=0; i<10; ++i) assert(!oso_handoff_step(&watch, 4, 1, 105, pos));
            if (test == 3) ++pos[0];
            assert(!oso_handoff_step(&watch, test==0 ? 5 : test==1 ? 0 : 4, 0,
                                      test==2 ? 106 : test==4 ? 0 : 105, pos));
            assert(!watch.lease);
        }
        /* Movement during the grace period cancels the observation. */
        assert(!oso_handoff_step(&watch, 6, 1, 105, pos));
        assert(!oso_handoff_step(&watch, 6, 0, 105, pos));
        ++pos[2];
        assert(!oso_handoff_step(&watch, 6, 0, 105, pos) && !watch.lease);
    }
    {
        unsigned mask = 15;
        unsigned long ids[4] = {0};
        const char *rejected[] = {"1 0 0 0 0", "3 7 7 0 0", "8 0 0 0 3",
                                  "1 5 0 0 0 x", "1 7 0 0"};
        FILE *p=record("2 5 9 0 0\n");
        assert(oso_read_presence(p,3,&mask,ids));
        assert(mask==2 && ids[0]==5 && ids[1]==9);
        fclose(p);
        for (unsigned i=0;i<sizeof rejected/sizeof rejected[0];++i) {
            p=record(rejected[i]);
            assert(!oso_read_presence(p,3,&mask,ids));
            assert(mask==2 && ids[0]==5 && ids[1]==9);
            fclose(p);
        }
    }
    assert(oso_actor_limit(NULL) == 3 && oso_actor_limit("2") == 3);
    assert(oso_actor_limit("3") == 7 && oso_actor_limit("4") == 15);
    assert(oso_host_mask(NULL, 3) == 3);
    assert(oso_host_mask(f, 15) == 13);
    rewind(f);
    assert(oso_host_mask(f, 7) == 1);
    fclose(f);
    f = record("7 32\n");
    for (unsigned i = 0; i < 16; ++i) {
        rewind(f);
        assert(oso_mailbox_keys(&a[2], f) == (i < 15 ? 32u : 0u));
    }
    rewind(f);
    assert(oso_mailbox_keys(&a[3], f) == 32);
    fclose(f);
    f = record("8 32768\n");
    assert(!oso_mailbox_keys(&a[2], f));
    fclose(f);
    assert(!oso_mailbox_keys(&a[3], NULL));
    f = record("8 16\n");
    assert(oso_mailbox_keys(&a[2], f) == 16);
    fclose(f);

    f = record("9 32767\n");
    assert(oso_mailbox_keys(&a[2], f) == OSO_BUTTONS);
    fclose(f);
    for (unsigned k = 0; k < 15; ++k)
        assert(oso_control_bit(oso_control_scans[k]) == (1u << k));
    assert(!oso_control_bit(0x01) && !oso_control_bit(0x40));
    assert(oso_control_bit(0x1d) == 64 && oso_control_bit(0x2a) == 128);
    assert(oso_control_bit(0x39) == 32 && oso_control_bit(0x1e) == 16);
    assert(!oso_pack_anim(42, 10, 10));
    assert(oso_anim_correction(oso_pack_anim(42, 9, 10), 42, 2, 10, 0) == 9);
    assert(oso_anim_correction(oso_pack_anim(42, 9, 10), 42, 2, 10, 1) == -1);
    assert(oso_anim_correction(oso_pack_anim(42, 9, 10), 41, 2, 10, 0) == -1);
    assert(oso_anim_correction(oso_pack_anim(42, 9, 10), 42, 8, 10, 0) == -1);

    /* A client in seat four joins a room with an empty seat two. */
    assert(oso_seats_open(&s, ops, &hero, 4, serial, 1, 1));
    oso_actor_frame(&frame, &s, 13, 0, &serial);
    frame.keys[0] = 2;
    frame.keys[2] = 16;
    assert(oso_seats_apply(&s, &frame) == 1);
    assert(oso_seat_actor(&s, 4) == &hero && !oso_seat_actor(&s, 2));
    assert(!oso_extra_seat(&s, &hero) && !oso_extra_seat(&s, NULL));
    assert(oso_extra_seat(&s, &actors[0]) == 1);
    assert(oso_extra_seat(&s, &actors[2]) == 3);
    assert(oso_seat_key(&s, 3, 16) == 1 && oso_seat_key(&s, 1, 16) == -2);
    generation = frame.lease[2];
    oso_actor_frame(&frame, &s, 15, 1, &serial);
    frame.keys[0] = 2;
    frame.keys[2] = 16;
    assert(oso_seats_apply(&s, &frame) == 1);
    assert(oso_seat_key(&s, 1, 2) == -1 && oso_seat_key(&s, 3, 16) == 2);
    assert(oso_extra_seat(&s, &actors[1]) == 2);
    oso_actor_frame(&frame, &s, 11, 0, &serial);
    assert(oso_seats_apply(&s, &frame) == 1);
    assert(!oso_extra_seat(&s, &actors[2]));
    oso_actor_frame(&frame, &s, 15, 0, &serial);
    frame.keys[2] = 16;
    assert(oso_seats_apply(&s, &frame) == 1);
    assert(frame.lease[2] > generation && oso_seat_key(&s, 3, 16) == 1);
    for (int step = 2; step <= 60; ++step) {
        ++frame.tick;
        assert(oso_seats_apply(&s, &frame) == 1);
        assert(oso_seat_key(&s, 3, 16) == step);
    }
    frame.keys[2] = 0;
    for (int step = 1; step <= 3; ++step) {
        ++frame.tick;
        assert(oso_seats_apply(&s, &frame) == 1);
        assert(oso_seat_key(&s, 3, 16) == -step);
    }
    oso_seats_close(&s);
    return 0;
}
