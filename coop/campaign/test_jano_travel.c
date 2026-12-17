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
        fprintf(stderr,"Rejected I%u r%u n%u: runner=%d live=%u seat=%d connection=%lu\n",
                s->behavior,s->rule,s->cursor,oso_jano_runner(a+1)==a+seat,oso_campaign_live(1),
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
    seats(7); no_loan(); /* No invented race leader. */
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

int main(void)
{
    chase_cases();
    reward_cases();
    return 0;
}
