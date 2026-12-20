/* x86, supplied with installed scalar spans and relocated mock references
 * by jano_travel_fixture.py. No simulation of a native boss defeat. */
#include <math.h>
#include <cast.inc>

static float fn_xDistanceBetweenPersoAndWP(HIE_tdstSuperObject *so,void *wp)
{
    float p[3],*h=so->hGlobalMatrix;
    memcpy(p,wp,sizeof p);
    for (unsigned i=0;i<3;i++) p[i]-=h[i];
    return sqrtf(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]);
}
#include "oso_jano_travel.h"

typedef struct { unsigned depth,type; uint32_t arg; } Sample;
typedef struct {
    unsigned behavior,stage,count,rule,cursor,fn;
    uint32_t point[5];
    Sample tokens[6];
} Site;
#include <retail.inc>
static AI_tdstNodeInterpret tree[160],*cursor;
static Rule source[4];
static float position[5][3];
static char initial[4147];

static void bind(Site *site)
{
    unsigned movie=site==&reward, id=movie ? 65 : 41, n=site->fn==7 ? 4 : 6;
    struct Actor *actor=a+id;
    AI_tdstComport *c=actor->c+site->behavior-1;
    memset(tree,0,sizeof tree);
    memset(source,0,sizeof source);
    cursor=tree+site->cursor;
    for (unsigned i=0;i<n;i++) {
        AI_tdstNodeInterpret *p=cursor+1-n+i;
        p->ucDepth=site->tokens[i].depth;
        p->eType=site->tokens[i].type;
        p->uParam.lValue=site->tokens[i].arg;
        if (p->eType==23) p->uParam.p_stEngObjValue=&a[1].obj;
        if (p->eType==26) p->uParam.m_hWayPoint=site->point;
    }
    source[site->rule-1].p_stNodeInterpret=tree;
    *c=(AI_tdstComport){source,site->count};
    actor->ai.p_stCurrentComport=c;
    rule(id,site->rule);
    if (movie) {
        void *wp=site->point;
        float radius=10;
        tree[0].ucDepth=1; tree[0].uParam.lValue=3;
        actor->fields[1]=(AI_tdstDsgVarInfo){88,8};
        actor->fields[6]=(AI_tdstDsgVarInfo){108,7};
        memcpy(actor->data+88,&wp,4); memcpy(actor->data+108,&radius,4);
        memcpy(initial,actor->data,sizeof initial);
        actor->mem.p_cDsgMemBufferInit=initial;
    } else {
        actor->fields[24]=(AI_tdstDsgVarInfo){174,2};
        actor->data[174]=(char)site->stage;
    }
}

static void start(unsigned mask,unsigned dead)
{
    life=(OsoLife){0};
    setup(mask); /* P194 init only; stop at #65 I1 -> I3. */
    life.dead=dead;
    for (int i=1;i<=4;i++) {
        if (i>1) {
            actor(i,0,0,1,1,1);
            a[i].st.otObjectPersonalType=C_AlwaysObjectType+i;
            a[i].st.ucMiscFlags|=GAM_C_Always;
        }
        a[i].hGlobalMatrix=position[i];
        a[i].st.ucHitPoints=a[i].st.ucHitPointsMax=20;
        a[i].st.ulCustomBits=0;
        memset(position[i],0,sizeof position[i]);
    }
}

static float distance_at(Site *s,unsigned seat,float offset)
{
    float d=-1;
    memcpy(position[seat],s->point,12);
    position[seat][2]+=offset;
    if (!oso_jano_travel_wp(a+(s==&reward ? 65 : 41),a+1,s->point,cursor,&d)) {
        fprintf(stderr,"Rejected I%u r%u n%u: P%u live=%u seat=%d connection=%lu\n",
                s->behavior,s->rule,s->cursor,seat,oso_campaign_live(1),
                oso_jano_seat(seat,a+1),oso_jano_connection(seat));
        exit(1);
    }
    assert(d==fabsf(offset));
    return d;
}

static void chase_cases(void)
{
    start(3,1);
    for (unsigned i=0;i<sizeof chase/sizeof *chase;i++) {
        Site *s=chase+i;
        float d=-1;
        bind(s);
        if (s->fn==7) {
            assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor)==a+2);
            assert(oso_jano_travel_xy(a+41,a+1,a+1,cursor)==a+1);
            assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor+1)==a+1);
            cursor[-1].uParam.p_stEngObjValue=&a[2].obj;
            assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor)==a+1);
            bind(s); life.dead=0;
            assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor)==a+1);
            life.dead=1;
        } else {
            float limit=cursor->uParam.xValue;
            assert(fn_xDistanceBetweenPersoAndWP(a+1,s->point)>limit);
            assert(distance_at(s,2,1)<limit && distance_at(s,2,limit)==limit);
            assert(distance_at(s,2,limit+1)>limit);
            assert(!oso_jano_travel_wp(a+41,a+1,s->point,cursor+1,&d));
            s->point[0]^=1;
            assert(!oso_jano_travel_wp(a+41,a+1,s->point,cursor,&d));
            s->point[0]^=1;
            ++a[41].data[174];
            assert(!oso_jano_travel_wp(a+41,a+1,s->point,cursor,&d));
            --a[41].data[174]; cursor[-5].uParam.lValue^=1;
            assert(!oso_jano_travel_wp(a+41,a+1,s->point,cursor,&d) && d==-1);
        }
        assert(!scene && !oso_jano.token && !cell);
    }
    bind(chase);
    for (unsigned i=1;i<=23;i++) if (i<12 || i>19) {
        float d=-1;
        a[41].ai.p_stCurrentComport=a[41].c+i-1;
        assert(!oso_jano_travel_wp(a+41,a+1,chase->point,cursor,&d));
        assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor)==a+1);
    }
    puts("PASS all 24 chase reads, strict radii, wrong stages, I1/attacks/I20-23 excluded");
}

static void no_loan(void)
{
    float d=-1;
    assert(!oso_jano_travel_wp(a+65,a+1,reward.point,cursor,&d) && d==-1);
    assert(!oso_jano.token && !oso_jano.open && !oso_jano.result && !cell);
}

static void reward_cases(void)
{
    start(3,1); bind(&reward);
    assert(fn_xDistanceBetweenPersoAndWP(a+1,reward.point)>10);
    assert(distance_at(&reward,2,10)==10 && distance_at(&reward,2,9)<10);
    assert(!oso_jano.boss && !scene && !oso_jano.token && !oso_jano.driver.seat);
    float d=-1;
    assert(!oso_jano_travel_wp(a+61,a+1,reward.point,cursor,&d));
    assert(!oso_jano_travel_wp(a+65,a+2,reward.point,cursor,&d));
    assert(!oso_jano_travel_wp(a+65,a+1,reward.point,cursor+1,&d));
    life.dead=0; no_loan(); a[1].st.ucHitPoints=0; no_loan(); life.dead=1;
    a[2].st.ucHitPoints=0; no_loan(); a[2].st.ucHitPoints=20;
    a[2].st.ucMiscFlags=GAM_C_Always; no_loan(); a[2].st.ucMiscFlags|=GAM_C_Active;
    a[2].hGlobalMatrix=NULL; no_loan(); a[2].hGlobalMatrix=position[2];
    a[2].st.ulCustomBits=0x12000; no_loan(); a[2].st.ulCustomBits=0;
    fresh=2; no_loan(); fresh=0; terminal=a+2; no_loan(); terminal=NULL;
    paused=1; no_loan(); paused=0; reconnecting=1; no_loan(); reconnecting=0;
    wiped=1; no_loan(); wiped=0; host=0; no_loan(); host=1;
    oso_cut=17; no_loan(); oso_cut=0;
    g_stEngineStructure.szLevelName="Ski_10"; no_loan(); g_stEngineStructure.szLevelName="Vulca_20";
    g_ucIsInMacro=1; no_loan(); g_ucIsInMacro=0;
    a[65].ai.p_stCurrentSchedule=tree; no_loan(); a[65].ai.p_stCurrentSchedule=NULL;
    link(65,44,2344,61); no_loan(); link(65,44,2344,41);
    initial[88]^=1; no_loan(); initial[88]^=1;
    a[65].data[111]^=1; no_loan(); a[65].data[111]^=1;
    lease[1]=0; no_loan(); lease[1]=lease[0]; no_loan(); lease[1]++;
    bad_drivers="3 1 4 0 0 1 4 0 0\n"; no_loan(); bad_drivers=NULL;
    generation[1]=0; no_loan(); generation[1]=7;
    assert(distance_at(&reward,2,9)==9);
    seats(7); assert(distance_at(&reward,2,9)==9);
    start(8,0); bind(&reward); local=1; no_loan(); local=0;
    owner[0]=1; no_loan(); owner[0]=0;
    assert(distance_at(&reward,4,9)==9);
    assert(!oso_jano.token && !oso_jano.boss);
    /* A real range alone cannot open a scene. Supply the distinct native
     * lock and edge as callbacks to P194, then interrupt the menu driver. */
    a[1].st.ulCustomBits=0x12000;
    edge(65,3,4,1); assert(oso_jano_prompt()==23 && !oso_jano.open);
    prompt(); step(0); step(0); assert(oso_jano.driver.seat==4);
    step(32); generation[3]++; assert(!press());
    step(32); step(32); assert(!press());
    step(0); step(32); assert(press() && !oso_jano.result && !oso_jano.written && !cell);
    puts("PASS #65 approach, dead P1 / vacant P1, exclusions, P194 callback and socket rearm");
}

static void lose_guest(unsigned seat,int drop,OsoReturn slots[4])
{
    unsigned bit=1u<<(seat-1);
    if (drop) {
        active&=~bit;
        generation[seat-1]=0; /* relay reservation keeps the owner */
        oso_life_presence(&life,slots,owner,active);
    } else {
        life.clock_paused=!!scene;
        OsoLifeFrame frame={active,bit,0,0,0};
        assert(oso_life_step(&life,frame,(OsoCheckpoint){0}).action==OSO_SPECTATE);
    }
    assert(!(oso_campaign_live(0)&bit));
}

static void takeover(int drop)
{
    OsoReturn slots[4]={0};
    unsigned seat,row;
    unsigned long first;
    float chase_d=-1,reward_d=-1;
    start(14,0);
    oso_life_presence(&life,slots,owner,active);
    bind(chase);
    memcpy(position[2],chase->point,12);
    position[2][2]+=3;
    int routed=oso_jano_travel_wp(a+41,a+1,chase->point,cursor,&chase_d);
    bind(&reward);
    memcpy(position[4],reward.point,12);
    position[4][2]+=9; /* only P4 approaches; P2 still has first menu priority */
    int near=oso_jano_travel_wp(a+65,a+1,reward.point,cursor,&reward_d);
    assert(!scene && !oso_jano.token && !oso_jano.boss);

    /* Supply independent native callbacks even when probing a blocked approach. */
    a[1].st.ulCustomBits=0x12000;
    edge(65,3,4,1); prompt();
    step(0); step(0); step(2); rule(76,1);
    assert(oso_jano.driver.seat==2 && oso_jano_axis(a+76,down+21,0)==100);
    number(76,3,44,1);
    step(0); step(32); assert(oso_jano.driver.confirm);
    unsigned long start_tick=oso_jano.start;
    lose_guest(2,drop,slots);
    assert(!press());
    /* GameEng: Jano tick -> hierarchy / life -> world publication. */
    assert(oso_jano_publish(++now,&first,&seat,&row));
    printf("P1 vacant: chase=%d/%.1f reward=%d/%.1f P2 %s: live=%u published=P%u row=%u\n",
           routed,chase_d,near,reward_d,drop ? "held" : "dead",oso_campaign_live(0),seat,row);
    fflush(stdout);
    assert(routed && chase_d==3 && near && reward_d==9);
    assert(first==start_tick && seat==3 && row==14 && !oso_jano.driver.armed);
    step(32); step(32); assert(!press());
    step(0); step(32); assert(oso_jano.driver.confirm);
    lose_guest(3,!drop,slots);
    assert(!press());
    step(32); step(32);
    assert(oso_jano.driver.seat==4 && !press() && oso_jano.start==start_tick);
    assert(!oso_jano.selection && oso_jano_row()==14);
    step(0); step(32); assert(press() && !press());
    assert(oso_jano.selection==14 && !oso_jano.result && !oso_jano.written && !cell);
}

static void chase_handoff(int drop)
{
    OsoReturn slots[4]={0};
    start(drop ? 14 : 15,0);
    oso_life_presence(&life,slots,owner,active);
    if (!drop) life.dead=1;
    /* Split the I12 waypoints between guests. The second test must still
     * see P2's distance, not a synthetic runner standing at both points. */
    bind(chase);
    assert(distance_at(chase,2,1)==1);
    bind(chase+1);
    memcpy(position[3],chase[1].point,12);
    float d=-1;
    assert(oso_jano_travel_wp(a+41,a+1,chase[1].point,cursor,&d));
    assert(d>0 && d==fn_xDistanceBetweenPersoAndWP(a+2,chase[1].point));
    lose_guest(2,drop,slots);
    assert(oso_campaign_live(1)==12);
    for (unsigned i=0;i<sizeof chase/sizeof *chase;++i) {
        Site *s=chase+i;
        bind(s);
        if (s->fn==7) {
            assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor)==a+3);
            terminal=a+3;
            assert(oso_jano_travel_xy(a+41,a+41,a+1,cursor)==a+4);
            terminal=NULL;
        } else {
            assert(distance_at(s,3,4)==4);
            fresh=4;
            assert(distance_at(s,4,2)==2);
            fresh=0;
        }
    }
    bind(&reward);
    memcpy(position[2],reward.point,12); /* departed body right on the WP */
    assert(distance_at(&reward,4,10)==10);
    assert(distance_at(&reward,3,9)==9);
    a[3].st.ulCustomBits=0x12000;
    assert(distance_at(&reward,4,11)==11);
    bad_drivers="12 0 0 3 4 0 0 3 4\n"; no_loan(); bad_drivers=NULL;
    if (drop) { owner[0]=1; no_loan(); }
    seats(15); life.dead=0; no_loan();
    puts("PASS P2 loss with two runners left: I12 coherent, I19 XY, reward and P1 return");
}

int main(void)
{
    for (int drop=0;drop<=1;drop++) {
        takeover(drop);
        chase_handoff(drop);
    }
    chase_cases();
    reward_cases();
    return 0;
}
