/* Standalone C11 fixture. No sockets or game installation required. */
#include "oso_remote.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void push(OsoRemoteTrail *trail, uint32_t tick, uint32_t now,
                 float x, float y, unsigned yaw)
{
    const float p[3]={x,y,0};
    oso_remote_push(trail,tick,now,p,yaw);
}

static OsoRemotePoint render(OsoRemoteTrail *trail,OsoRemoteClock *clock,
                             uint32_t now,int continuous)
{
    OsoRemotePoint p=trail->point[0];
    oso_remote_present(clock,trail,p.tick,now,continuous,p.xyz,&p.yaw);
    assert(clock->lag<=8000);
    assert(oso_remote_distance2(p.xyz,trail->point[0].xyz)<=16);
    return p;
}

static float render_x(OsoRemoteTrail *trail,OsoRemoteClock *clock,
                      uint32_t now,int continuous)
{
    OsoRemotePoint p=render(trail,clock,now,continuous);
    return p.xyz[0];
}

static void corner(void)
{
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    OsoRemotePoint p;
    push(&trail,1,1000,0,0,65535);
    render(&trail,&clock,1000,1);
    /* A three-pair recv turns twice. A midpoint from start to finish
     * would intersect the inside of the corner. */
    push(&trail,2,1500,1,0,3);
    push(&trail,3,1500,1,1,1);
    push(&trail,4,1500,0,1,0);
    p=render(&trail,&clock,1500,1);
    assert(p.xyz[0]==.5f && p.xyz[1]==0 && !p.yaw);
    p=render(&trail,&clock,2500,1);
    assert(p.xyz[0]==1 && p.xyz[1]==.5f && p.xyz[2]==0);
    p=render(&trail,&clock,3500,1);
    assert(p.xyz[0]==.5f && p.xyz[1]==1);
    p=render(&trail,&clock,4500,1);
    assert(p.xyz[0]==0 && p.xyz[1]==1 && !clock.lag);
    for (unsigned n=5;n<20;++n) {
        p=render(&trail,&clock,n*1000u,1);
        assert(!p.xyz[0] && p.xyz[1]==1 && !clock.lag);
    }
}

static void boundaries(void)
{
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    uint32_t now=UINT32_MAX-400u;
    push(&trail,4000000000u,now,0,0,65535);
    render(&trail,&clock,now,1);
    now+=1000;
    push(&trail,4000000001u,now,1,0,3);
    OsoRemotePoint p=render(&trail,&clock,now,1);
    assert(p.xyz[0]==.5f && p.yaw==1);
    push(&trail,4000000001u,now,9,0,111);
    push(&trail,4000000000u,now,9,0,111);
    assert(trail.count==2 && trail.point[0].xyz[0]==1);
    now+=1000;
    push(&trail,4000000002u,now,2,0,65535);
    assert(render_x(&trail,&clock,now,0)==2 && !clock.lag);
    /* Intervening teleport hidden by a jump back beside the old point. */
    now+=1000;
    push(&trail,4000000003u,now,20,0,2);
    push(&trail,4000000004u,now,3,0,3);
    push(&trail,4000000005u,now,4,0,4);
    assert(render_x(&trail,&clock,now,1)==4 && !clock.lag);
    now+=1000;
    push(&trail,4000000010u,now,5,0,5);
    assert(trail.count==1 && render_x(&trail,&clock,now,1)==5);
    now+=OSO_REMOTE_STALE;
    push(&trail,4000000011u,now,6,0,6);
    assert(trail.count==1 && render_x(&trail,&clock,now,1)==6);
    now+=1000;
    push(&trail,4000000012u,now,7,0,7);
    assert(render(&trail,&clock,now,1).yaw==7);
    push(&trail,4000000013u,now,NAN,0,7);
    assert(!trail.count);
    push(&trail,1,now,0,0,65537);
    assert(trail.count==1 && !render(&trail,&clock,now,1).yaw);
    /* The history overran while the renderer was suspended. */
    for (unsigned n=2;n<=12;++n) push(&trail,n,now,0.1f*n,0,3);
    assert(trail.count==9 && render_x(&trail,&clock,now,1)==trail.point[0].xyz[0]);
    assert(!clock.lag);
    /* Rapid movement can exceed the four-unit visual error cap before
     * either of the individual steps reaches the warp threshold. */
    push(&trail,13,now,7,0,3);
    push(&trail,14,now,12,0,3);
    assert(render_x(&trail,&clock,now+1000,1)==12 && !clock.lag);
}

static void burst(unsigned size)
{
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    float old=0,current=0,old_peak=0,peak=0;
    unsigned tick=1;
    push(&trail,tick,0,0,0,1);
    render(&trail,&clock,0,1);
    for (unsigned n=1;n<=size*20;++n) {
        int deliver=n%size==1;
        if (deliver) {
            for (unsigned j=0;j<size;++j) {
                ++tick;
                push(&trail,tick,1000*n,(tick-1)*.125f,0,1);
            }
        }
        float target=trail.point[0].xyz[0];
        float next=render_x(&trail,&clock,1000*n,1);
        float midpoint=deliver && size<=4 ? (old+target)*.5f : target;
        assert(next>=current && next<=target && next-current<=.1875f);
        if (next-current>peak) peak=next-current;
        if (midpoint-old>old_peak) old_peak=midpoint-old;
        old=midpoint;
        current=next;
    }
    assert(current==trail.point[0].xyz[0] && !clock.lag && peak<old_peak);
    printf("%u-tick batches: max step %.4f -> %.4f\n",size,old_peak,peak);
}

static void air(void)
{
    /* A jump, apex and fall received in three batches. Keep X and Z on
     * the same segment while bounding vertical lag on both sides. */
    const float z[]={0,.45f,.82f,1.08f,1.22f,1.18f,1.04f,.34f,-.41f,-1.19f,
                     -1.19f,-1.19f,1.0f};
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    for (unsigned i=0;i<sizeof z/sizeof *z;++i) {
        float point[3]={i*.125f,0,z[i]};
        uint32_t now=((i+2)/3)*1000u;
        oso_remote_push(&trail,i+1,now,point,0);
        if (i<10 && i%3!=0) continue;
        OsoRemotePoint p=render(&trail,&clock,now,1);
        assert(fabsf(p.xyz[2]-z[i])<=.4501f);
        if (i==3 || i==9) {
            assert(clock.lag && fabsf(p.xyz[2]-z[i])>.44f);
            assert(fabsf(p.xyz[0]-(i-.001f*clock.lag)*.125f)<.00001f);
        }
        if (i==6) assert(clock.from_tick>=5 && p.xyz[2]<=1.22f);
        if (i==10 || i==12) {
            assert(trail.count==1 && !clock.lag);
            assert(!memcmp(point,p.xyz,sizeof point));
        }
    }
    /* A high-altitude fall previously rounded 0.45 up to 0.450195. */
    for (int sign=-1;sign<=1;sign+=2) {
        const float altitude[]={12663.2871f,12663.1133f,12662.9326f,12662.7451f};
        trail.count=0;
        clock=(OsoRemoteClock){0};
        for (unsigned i=0;i<4;i++) {
            float p[3]={0,0,sign*altitude[i]};
            oso_remote_push(&trail,i+1,i ? 500 : 0,p,0);
            if (!i) render(&trail,&clock,0,1);
        }
        OsoRemotePoint shown=render(&trail,&clock,500,1);
        assert(clock.lag && fabsf(shown.xyz[2]-sign*altitude[3])<=OSO_REMOTE_HEIGHT_LIMIT);
    }
}

static void landing(void)
{
    /* Morb_00 P2, jump-f3d0f1mx. Start with the recorded cursor at
     * WORLD 432, then one delayed update followed by a landing burst. */
    const float z[]={-100.267654f,-100.553764f,-100.850983f,-101.159309f,
                     -101.478752f,-101.625992f,-101.625992f};
    OsoRemoteTrail trail={0};
    OsoRemoteClock before={432,1000,726,431,432},clock=before;
    for (unsigned i=0;i<4;i++) {
        float point[3]={0,0,z[i]};
        oso_remote_push(&trail,430+i,i==3 ? 2662 : 375,point,49106);
    }
    OsoRemoteTrail original=trail;
    OsoRemotePoint p=render(&trail,&clock,2662,1);
    assert(clock.from_tick==432 && clock.to_tick==433 && p.xyz[2]>=z[3]);
    assert(p.xyz[2]-z[6]<.63f); /* previously .742638 */
    assert(!memcmp(&trail,&original,sizeof trail));
    for (unsigned i=4;i<7;i++) {
        float point[3]={0,0,z[i]};
        oso_remote_push(&trail,430+i,3470,point,49106);
    }
    p=render(&trail,&clock,3470,1);
    assert(trail.count==1 && !clock.lag && p.xyz[2]==z[6]);

    /* A blocked placement still snaps immediately. A repeated WORLD
     * drains in real time; no more samples are invented. */
    clock=before;
    assert(render(&original,&clock,2662,0).xyz[2]==z[3] && !clock.lag);
    clock=before;
    render(&original,&clock,2662,1);
    unsigned lag=clock.lag;
    render(&original,&clock,2912,1);
    assert(lag>250 && clock.lag==lag-250);
    assert(render(&original,&clock,3662,1).xyz[2]==z[3] && !clock.lag);

    /* No fast path for a missing segment, level-speed slope, reversal
     * or large horizontal move. Each retains the ordinary buffer. */
    for (unsigned i=0;i<4;i++) {
        trail=original;
        if (i==0) --trail.point[3].tick;
        if (i==1) trail.point[3].xyz[2]=z[2]+(z[2]-z[1]);
        if (i==2) trail.point[3].xyz[2]=z[2]-.1f;
        if (i==3) trail.point[3].xyz[0]=1;
        clock=before;
        render(&trail,&clock,2662,1);
        assert(clock.lag==895);
    }
}

static void turns_and_apex(void)
{
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    push(&trail,1,1000,0,0,1);
    render(&trail,&clock,1000,1);
    for (unsigned n=2; n<=10; ++n) {
        push(&trail,n,n*1000u,n*.1f,0,1);
        render(&trail,&clock,n*1000u,1);
        assert(clock.lag==(n==3 ? 1000u : n==4 ? 750u : 500u));
    }
    push(&trail,11,11000,1,0,16385);
    OsoRemotePoint p=render(&trail,&clock,11000,1);
    assert(clock.lag==500u && p.yaw==16385u-OSO_REMOTE_TURN);
    push(&trail,12,12000,1,0,49153);
    assert(render(&trail,&clock,12000,1).yaw==49153);
    push(&trail,13,13000,1,0,0);
    push(&trail,14,13000,1,0,900);
    assert(render(&trail,&clock,13000,1).yaw==900);
    /* A five-unit re-placement and return can be hidden in one read. */
    push(&trail,15,14000,6,0,901);
    push(&trail,16,14000,1,0,902);
    assert(trail.count==1 && render(&trail,&clock,14000,1).yaw==902 && !clock.lag);
    trail=(OsoRemoteTrail){0};
    float z[]={0,.1f,.2f,.2f,.2f,.1f};
    for (unsigned i=0;i<6;i++) {
        float xyz[3]={0,0,z[i]};
        oso_remote_push(&trail,i+1,1000u,xyz,0);
    }
    assert(oso_remote_air_lag(&trail,5000)==3000);
}

/* A steady 60 Hz walk should not speed up at every network update
 * and slow back down just before the next one on faster displays. */
static void steady_walk(unsigned renders)
{
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    float previous=0, nominal=.125f/renders, worst=0;
    for (unsigned i=0;i<32*renders;++i) {
        unsigned now=i*1000u/renders;
        if (!(i%renders)) push(&trail,i/renders+1,now,.125f*(i/renders),0,1);
        float current=render_x(&trail,&clock,now,1);
        assert(current>=previous && current<=trail.point[0].xyz[0]);
        if (i>=10*renders) {
            float error=fabsf(current-previous-nominal);
            if (error>worst) worst=error;
        }
        previous=current;
    }
    printf("%u Hz walk: peak step error %.6f\n",60*renders,worst);
    fflush(stdout);
    assert(worst<.0002f);
}

static void settled_start(void)
{
    OsoRemoteTrail trail={0};
    for (unsigned i=1;i<=5;i++)
        push(&trail,i,1000u,i<5 ? 0 : .125f,0,1);
    assert(oso_remote_resume_lag(&trail,2800,3800,1000)==500);
    /* A previous render before the stop may not jump over that stop. */
    assert(oso_remote_resume_lag(&trail,2800,4100,1000)==2800);
    trail.point[0].yaw=2;
    assert(oso_remote_resume_lag(&trail,2800,3800,1000)==2800);
    trail.point[0].yaw=1;
    trail.point[0].xyz[2]=-.02f; /* Descending from an apex. */
    assert(oso_remote_resume_lag(&trail,2800,3800,1000)==2800);
    trail.point[0].xyz[2]=0;
    trail.point[0].xyz[0]=1;
    assert(oso_remote_resume_lag(&trail,2800,3800,1000)==2800);
    trail.point[0].xyz[0]=.125f;
    trail.point[3].yaw=2;
    assert(oso_remote_resume_lag(&trail,1200,1800,1000)==1200);
}

int main(void)
{
    corner();
    boundaries();
    air();
    landing();
    turns_and_apex();
    settled_start();
    for (unsigned n=1;n<=4;++n) steady_walk(n);
    for (unsigned n=3;n<=8;++n) burst(n);
    return 0;
}
