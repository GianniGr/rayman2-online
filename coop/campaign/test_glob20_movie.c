/* Isolated x86 callbacks. Scalars/depths from installed rules, synthetic
 * relocated references, typed production readers and socket-bound votes. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "oso_driver_binding.h"
enum { eDsgVarType_WayPoint=8,eDsgVarType_Float=7,eDsgVarType_PersoArray=18,
       E_EM_ModePlaying=1,C_AlwaysObjectType=1000 };
#define MTH_C_InfinitPlus 3.402822e38f
#include <g20_types.inc>
#define FRAME g_stEngineStructure.stEngineTimer.ulTrameNumber
static struct { int active; } oso_world_preview;
static struct Actor *ctrl=a+63,*hero=a+1,*proxy=a+66;
static unsigned long GAM_g_ulAccumulatedTime,owners[4],wire,epoch,start;
static unsigned seats,fresh,ground,alt,seen,reflex,starts,ends,paired;
static uint64_t leases[4];
static float distances[4];
static FILE *oso_trace;
static unsigned long oso_tm_now(void) { return FRAME; }
static unsigned long oso_snapshot_tick(void) { return wire; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
static const char *oso_level(void) { return "GLob_20"; }
static int oso_movie_snapshot(unsigned long id,unsigned long *at)
{
    assert(id==63); *at=start; return paired;
}
static struct Actor *oso_credit_world(void) { return a+3; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static unsigned oso_active_roster(void) { return seats; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned oso_campaign_deaths(void) { return seats&~live; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return leases[seat-1]; }
static struct Actor *oso_player_actor(unsigned seat)
{
    return seats&(1u<<(seat-1)) ? (seat==1 ? hero : a+70+seat) : NULL;
}
#include <g20_visitor.inc>
static int oso_reflex(void *o,unsigned ordinal) { return o==hero && reflex==ordinal; }
static int oso_clark_bit(unsigned key)
{
    assert(key==1188 || key==1109);
    return key==1188 ? alt : seen;
}
static int slot(void *so)
{
    for (unsigned i=1;i<=4;i++) if (so==oso_player_actor(i)) return (int)i-1;
    assert(0); return -1;
}
static float fn_xDistanceBetweenPersoAndWP(struct Actor *h,void *wp)
{
    assert(wp); return distances[slot(h)];
}
int oso_g20_supported(void *so) { return !!(ground&(1u<<slot(so))); }
static void oso_dispatch(const OsoRule *r);
#include "oso_glob20_movie.h"
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0] && oso_movie_actor==63);
    if (!strcmp(r->event,"SCENE")) {
        assert(!published && !oso_cut && r->actor==63 && r->from==3 && r->to==4);
        if (!denied) { oso_cut=published=97; ++starts; }
    } else {
        assert(!strcmp(r->event,"END_SCENE") && published==97 && oso_cut==97);
        oso_cut=published=0; ++ends;
    }
}
static int oso_campaign_enabled(void) { return !guest; }
static unsigned long oso_tutorial_scene(void) { return oso_g20_prompt(); }
static unsigned long oso_rescue_prompt(void) { return oso_g20_prompt(); }
static FILE *oso_open(const char *file,const char *mode) { return fopen(file+1,mode); }
FILE *oso_open_driver_snapshot(void) { return fopen("drivers.txt","rb"); }
#include <g20_votes.inc>
static void write_row(const char *file,const char *line)
{
    FILE *f=fopen(file,"wb");
    assert(f && fputs(line,f)>=0 && !fclose(f));
}

static AI_tdstNodeInterpret init[10],gate[143],poll[119],play[594],fast[575],tail[7];
static Rule init_rules[5]={{0},{0},{0},{0},{init}},wait={gate},normal[6]={{0},{poll},{play}},
            skipped[5]={{0},{fast}},cleanup[7]={{0},{0},{0},{0},{0},{tail}};
static char initial[1549];
static uint32_t point[5]={0x4683837b,0xc553852c,0xc690fa0c,0x3fc66666,0};
static void scalar(AI_tdstNodeInterpret *n,unsigned depth,unsigned kind,int value)
{
    n->ucDepth=depth; n->eType=kind; n->uParam.lValue=value;
}
static void ref(AI_tdstNodeInterpret *n,int id)
{
    n->eType=23; n->uParam.p_stEngObjValue=&a[id].obj;
}
static void field(struct Actor *x,int i,int at,int type,int value)
{
    x->fields[i]=(AI_tdstDsgVarInfo){at,type};
    memcpy(x->data.bytes+at,&value,type<=2 ? 1 : 4);
}
static void array(struct Actor *x,int i,int at,unsigned length)
{
    tdstArray *t=(tdstArray *)(x->data.bytes+at);
    x->fields[i]=(AI_tdstDsgVarInfo){at,length==20 ? 18 : 23};
    t->eType=length==20 ? 9 : 14; t->ucMaxSize=(unsigned char)length;
}
static void change(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={"GLob_20","","",63,35,47,0,from,to,0};
    state(63,from,to,rule);
    assert(oso_g20_edge(ctrl,&r,6));
}
static void setup(unsigned mask)
{
    void *wp=point,*cast[]={a+62,a+64,a+65};
    float radius=5;
    char *data=ctrl->data.bytes;
    assert(sizeof(void *)==4);
    oso_g20_reset();
    starts=ends=guest=denied=alt=seen=paired=fresh=oso_movie_actor=oso_cut=published=0;
    seats=live=mask; ground=15; reflex=4; FRAME=100;
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    memset(a,0,sizeof a);
    g_stEngineStructure.szLevelName="GLob_20";
    actor(1,0,0,"Rayman",46,115,523);
    actor(3,2,2,"global",1,100,900);
    for (unsigned i=0;i<4;i++) {
        struct Actor *x=i ? a+71+i : hero;
        if (i) {
            actor(71+i,0,0,"clone",46,115,523);
            x->st.ucMiscFlags|=GAM_C_Always;
            x->st.otObjectPersonalType=C_AlwaysObjectType+i;
        }
        x->st.ucHitPoints=x->st.ucHitPointsMax=12;
        owners[i]=mask&(1u<<i) ? i+1 : 0;
        leases[i]=mask&(1u<<i) ? i+41 : 0;
        distances[i]=i==1 ? 3.f : 20.f;
    }
    write_row("drivers.txt",mask==2 ? "2 0 2 0 0 0 2 0 0\n" : "15 1 2 3 4 1 2 3 4\n");
#include <g20_nodes.inc>
    ctrl->script.ulNbComport=6; ctrl->vars.ucNbDsgVar=50; ctrl->vars.ulSize=1549;
    proxy->script.ulNbComport=2; proxy->vars.ucNbDsgVar=7; proxy->vars.ulSize=25;
    a[67].script.ulNbComport=3; a[67].vars.ucNbDsgVar=15; a[67].vars.ulSize=1026;
    init[5].eType=gate[141].eType=28;
    init[5].uParam.pComport=ctrl->c+2; gate[141].uParam.pComport=ctrl->c+3;
    ref(gate+42,1); ref(gate+48,1); ref(gate+96,3); ref(poll+3,3);
    poll[72].eType=14; poll[72].uId.hInputAction=actions+20;
    poll[117].eType=28; poll[117].uParam.pComport=ctrl->c+5;
    ctrl->c[0]=(AI_tdstComport){init_rules,5}; ctrl->c[1]=(AI_tdstComport){cleanup,7};
    ctrl->c[2]=(AI_tdstComport){&wait,1}; ctrl->c[3]=(AI_tdstComport){normal,6};
    ctrl->c[5]=(AI_tdstComport){skipped,5};
    ctrl->mem.p_cDsgMemBufferInit=initial;
    field(hero,8,28,5,0); field(hero,16,515,0,1);
    array(ctrl,0,0,20); memcpy(data+8,cast,sizeof cast);
    ctrl->fields[3]=(AI_tdstDsgVarInfo){344,8}; memcpy(data+344,&wp,4);
    ctrl->fields[4]=(AI_tdstDsgVarInfo){348,7}; memcpy(data+348,&radius,4);
    link(63,5,352,3); link(63,6,356,1); link(63,7,360,66); link(63,8,364,67);
    link(63,14,496,45); link(63,15,500,31); link(63,16,504,1); link(66,6,20,27);
    array(a+67,0,0,40);
    ((int *)a[67].data.bytes)[2]=297; ((int *)a[67].data.bytes)[3]=298;
    array(ctrl,13,368,30); array(ctrl,17,508,5);
    for (int j=0;j<6;j++) ((int *)(data+376))[j]=20418+j;
    *(int *)(data+516)=20417;
    field(ctrl,9,1548,0,1); field(ctrl,10,1547,0,0); field(ctrl,11,1546,0,1);
    field(ctrl,12,1545,2,6); field(ctrl,18,536,5,1109); field(ctrl,41,1536,2,0);
    field(ctrl,44,596,5,2000); field(ctrl,46,604,5,0);
    field(ctrl,48,1533,0,0); field(ctrl,49,1532,0,0);
    memcpy(initial,data,1549);
    change(1,3,5); g_ucNRule=1;
    assert(!starts && !oso_g20_prompt());
}

static int near_gate(void)
{
    float d=oso_g20_range(ctrl,hero,point,gate+6,distances[0]);
    return !!oso_g20_compare(ctrl,gate+2,gate+7,d<5);
}
static int floor_gate(void)
{
    long result=-1;
    assert(oso_g20_ground(ctrl,hero,gate+12,&result));
    return !!result;
}
static void activate(void)
{
    oso_g20_active(ctrl,gate+29,&proxy->obj);
    hero->st.ulCustomBits=0x12000; hero->data.bytes[515]=0;
    change(3,4,1);
}
static void open_movie(void)
{
    assert(near_gate() && floor_gate() && !starts);
    activate();
    assert(starts==1 && oso_g20_prompt()==97);
    oso_skip_scene=97; oso_last_campaign_tick=oso_skip_first=101;
    oso_track_audience(1);
}
static long press(int cursor)
{
    g_ucNRule=2;
    return oso_g20_button(ctrl,actions+20,poll+cursor,1);
}
static void approve(void)
{
    seen=1; GAM_g_ulAccumulatedTime=2500;
    write_row("skip.txt","101 97 GLob_20 15 1 2 3 4\n");
    write_row("ski-vote.txt","101 97 GLob_20 15 1 2 3 4 1 2 3 4\n");
    assert(!press(11) && !press(73) && !oso_skip_pressed); /* d10=0 */
    alt=1; GAM_g_ulAccumulatedTime=2499;
    assert(!press(73) && !oso_skip_pressed);
    GAM_g_ulAccumulatedTime=2500;
    assert(!press(72) && !press(11) && !oso_skip_pressed);
    write_row("skip.txt","101 96 GLob_20 15 1 2 3 4\n");
    assert(!press(73));
    write_row("skip.txt","101 97 GLob_20 15 1 2 3 4\n");
    write_row("drivers.txt","15 1 2 3 4 1 12 3 4\n");
    assert(!press(73) && !oso_skip_pressed);
    write_row("ski-vote.txt","101 97 GLob_20 15 1 2 3 4 1 12 3 4\n");
    assert(press(73) && !press(73) && oso_skip_pressed==101);
    change(4,6,2);
    assert(oso_g20.track==6 && !ends && !press(73));
}
static void finish(int skip,int swim,int land)
{
    AI_tdstNodeInterpret *base=skip ? fast : play,*after=base+(skip ? 21 : 24);
    OsoRule intel={"GLob_20","","",1,0,0,0,2,10,0};
    OsoRule back={"GLob_20","","",1,0,0,0,10,swim ? 39u : 2u,0};
    OsoRule early={"GLob_20","","",1,0,0,1,14,4,0};
    FRAME++; g_ucNRule=skip ? 2 : 3;
    ctrl->data.bytes[1536]=skip ? 0 : 5;
    assert(oso_g20_edge(hero,&early,16) && !ends);
    oso_g20_event(ctrl,after,104);
    assert(oso_g20.phase==G20_PLAY);
    oso_g20_event(ctrl,after,99);
    field(ctrl,46,604,5,99); proxy->st.ucHitPointsMax=99;
    oso_g20_signal(ctrl,base+(skip ? 362 : 365),&a[67].obj,99);
    assert(oso_g20.phase==G20_99);
    oso_g20_signal(ctrl,base+(skip ? 362 : 365),&proxy->obj,99);
    oso_g20_event(ctrl,after,104);
    field(ctrl,46,604,5,104); ctrl->data.bytes[1533]=1;
    hero->ai.p_stPrevComport=hero->c+1; hero->ai.p_stCurrentComport=hero->c+9;
    assert(oso_g20_edge(hero,&intel,46) && oso_g20.phase==G20_I10);
    hero->st.ulCustomBits=0; hero->data.bytes[515]=1;
    change(skip ? 6 : 4,2,skip ? 2 : 3);
    assert(oso_g20.phase==G20_I2 && !ends);
    if (land) {
        state(1,10,3,1); back.to=3;
        assert(oso_g20_edge(hero,&back,46));
        early.from=4; early.to=reflex=3;
        assert(oso_g20_edge(hero,&early,16));
        assert(oso_g20.landing==2 && !oso_g20.control);
        FRAME+=land==2 ? 2 : 1;
    } else {
        state(1,10,swim ? 39 : 2,1); reflex=swim ? 15 : 4;
        assert(oso_g20_edge(hero,&back,46));
    }
    oso_g20_flush(); assert(!ends);
    state(63,skip ? 6 : 4,2,6);
    seen=1;
    oso_g20_active(ctrl,tail+6,&hero->obj); assert(oso_g20.phase==G20_I2);
    proxy->st.ucMiscFlags=GAM_C_DesactivateAtAll;
    oso_g20_active(ctrl,tail+6,&hero->obj); assert(oso_g20.phase==G20_TAIL);
    if (land) {
        oso_g20_flush(); assert(!ends);
        state(1,3,41,1); back.from=3; back.to=41;
        assert(oso_g20_edge(hero,&back,46));
        early.from=3; early.to=reflex=1;
        if (land!=3) assert(oso_g20_edge(hero,&early,16));
        state(1,41,2,1); back.from=41; back.to=2;
        assert(oso_g20_edge(hero,&back,46));
        oso_g20_flush(); assert(!ends);
        early.from=1; early.to=reflex=4;
        assert(oso_g20_edge(hero,&early,16));
        if (land!=1) { oso_g20_flush(); assert(!ends && !oso_g20.control); return; }
    }
    published=98; oso_g20_flush(); assert(!ends);
    published=97; reflex=14; oso_g20_flush(); assert(!ends);
    reflex=swim ? 15 : 4; oso_g20_flush(); oso_g20_flush();
    assert(ends==1 && !oso_movie_actor && !oso_g20_prompt());
}
int main(void)
{
    setup(15); distances[1]=5; assert(!near_gate());
    setup(15); live&=~2u; assert(!near_gate());
    setup(15); fresh=2; assert(!near_gate());
    setup(15); ground=1; assert(!near_gate()); /* P1 grounded but distant */
    setup(15); ground=4; distances[2]=4; assert(near_gate() && oso_g20.seat==3);
    setup(15); distances[0]=3; assert(near_gate() && oso_g20.seat==1);
    setup(15); assert(near_gate()); leases[1]++; assert(!floor_gate());
    setup(15); assert(near_gate()); ++FRAME; assert(!floor_gate());
    setup(15); assert(near_gate()); ground=1; assert(!floor_gate());
    setup(15); assert(near_gate()); distances[1]=6; assert(!floor_gate());
    setup(15); assert(near_gate() && floor_gate()); owners[1]=5; activate(); assert(!starts);
    setup(15); assert(near_gate() && floor_gate()); denied=1; activate(); assert(!starts && !oso_movie_actor);
    setup(15); point[1]^=1; assert(!near_gate()); point[1]^=1;
    setup(15); link(63,15,500,45); assert(!near_gate());
    setup(15); ctrl->data.bytes[8]^=1; assert(!near_gate());
    setup(15); ctrl->data.bytes[516]^=1; assert(!near_gate());
    setup(15); assert(near_gate()); assert(!oso_g20_compare(ctrl,gate+2,gate+7,1));
    setup(15); guest=1; published=97; wire=start=100; epoch=7;
    distances[0]=1; assert(!near_gate() && !press(73)); g_ucNRule=1;
    paired=1; wire=120; assert(!near_gate());
    wire=101; assert(near_gate()); paired=0; assert(!floor_gate());
    paired=1; distances[0]=20; assert(near_gate() && floor_gate() && !near_gate() && !starts);
    setup(2); open_movie(); finish(0,0,0);
    setup(15); open_movie(); approve(); finish(1,1,0);
    for (int l=1;l<=3;l++) { setup(15); open_movie(); finish(0,0,l); }
    puts("PASS GLob_20 #63 same-seat ground, paired guest, isolated skip and control handback");
    return 0;
}
