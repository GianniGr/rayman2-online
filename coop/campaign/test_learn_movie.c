/* Standalone synthetic callbacks, production layout, driver and vote checks.
 * learn_movie_fixture.py supplies installed scalar nodes, not a game run. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <oso_driver_binding.h>
enum { eDsgVarType_WayPoint=8,eDsgVarType_Float=7,eDsgVarType_PersoArray=18,
       eCond_JustPressedBut=45,E_EM_ModePlaying=1 };
#include <lm_types.h>

#define FRAME g_stEngineStructure.stEngineTimer.ulTrameNumber
static struct { int active; } oso_world_preview;
static unsigned long owners[4]={1,2,3,4},GAM_g_ulAccumulatedTime;
static uint64_t leases[4]={21,22,23,24};
static uint64_t reserved;
static unsigned starts,ends,reflex,seen,alternate;
static struct Actor *controller=a+51,*hero=a+1,*proxy=a+53;
static struct Actor *oso_credit_world(void) { return a+3; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return 0; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static uint64_t oso_actor_generation(unsigned seat) { return live&(1u<<(seat-1)) ? leases[seat-1] : 0; }
static void *oso_player_actor(unsigned seat)
{
    if (!(live&(1u<<(seat-1)))) return NULL;
    return seat==1 ? hero : a+70+seat;
}
static uint64_t oso_reserved_main_generation(void *actor)
{
    return actor==hero && !(live&1u) && owners[0] && !guest ? reserved : 0;
}
static int oso_reflex(void *o,unsigned ordinal) { return o==hero && reflex==ordinal; }
static int oso_clark_bit(unsigned key)
{
    assert(key==1188 || key==1092);
    return key==1188 ? alternate : seen;
}
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0] && oso_movie_actor==51);
    if (!strcmp(r->event,"SCENE")) {
        assert(!published && !oso_cut && r->actor==51 && r->from==5 && r->to==4);
        if (!denied) oso_cut=published=97+starts++;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && published==oso_cut && published &&
               r->actor==1 && r->reflex && r->from==14);
        oso_cut=published=0;
        ++ends;
    }
}
FILE *oso_open_driver_snapshot(void) { return fopen("drivers.txt","rb"); }
#include "oso_learn_movie.h"
static int oso_campaign_enabled(void) { return !guest; }
static unsigned long oso_tutorial_scene(void) { return oso_learn_movie_prompt(); }
static unsigned long oso_rescue_prompt(void) { return oso_learn_movie_prompt(); }
static FILE *oso_open(const char *file,const char *mode) { return fopen(file+1,mode); }
#include <lm_votes.h>
static unsigned long oso_movie_start,oso_movie_token,incoming,scene_tick,next_scene,level_start;
static const char *level="Learn_10";
static unsigned long oso_g20_prompt(void) { return 0; }
static int oso_jano_publish(unsigned long t,unsigned long *s,unsigned *d,unsigned *r)
{ (void)t; (void)s; (void)d; (void)r; return 0; }
static unsigned sample;
static unsigned oso_learn_children_pose(void) { return sample; }
#include <lm_wire.h>

static void movie_pair(void)
{
    FILE *f=fopen("movie.txt","w+b");
    char row[100];
    assert(f);
    oso_publish_movie(f,99,96);
    assert(ftell(f)==0);
    oso_publish_movie(f,99,97);
    sample=21495809;
    oso_publish_movie(f,100,97);
    sample=0;
    rewind(f);
    assert(fgets(row,sizeof row,f) && !strcmp(row,"MOVIE 99 97 51 99\n"));
    assert(fgets(row,sizeof row,f) && !strcmp(row,"MOVIE 100 97 51 99 CAST 1 50,21495809\n"));
    fclose(f);
    row[strlen(row)-1]=0;
    level_start=1; scene_tick=100; next_scene=96;
    assert(read_movie(row+5) && !pending_movie.tick);
    next_scene=97; level="Jail_20";
    assert(read_movie(row+5) && !pending_movie.tick);
    level="Learn_10";
    assert(read_movie(row+5) && pending_movie.tick==100 && pending_movie.actor==51 &&
           pending_movie.token==97 && pending_movie.start==99);
    assert(pending_movie.count==1 && pending_movie.cast[0].actor==50 &&
           pending_movie.cast[0].pose==21495809);
    assert(!read_movie(row+5));
}

static AI_tdstNodeInterpret gate[291],turn[145],normal[1100],skip[1040],poll[266];
static Rule wait={gate},approach[2]={{turn}},play[6]={{0},{poll},{normal}},fast[5]={{0},{skip}};
static char initial[4147];
static uint32_t wp[4];
static void scalar(AI_tdstNodeInterpret *n,unsigned depth,unsigned kind,int value)
{
    n->ucDepth=depth; n->eType=kind; n->uParam.lValue=value;
}
static void ref(AI_tdstNodeInterpret *n,int id)
{
    n->eType=23; n->uParam.p_stEngObjValue=&a[id].obj;
}
static void field(unsigned i,unsigned at,unsigned type,unsigned value)
{
    controller->fields[i]=(AI_tdstDsgVarInfo){at,type};
    memcpy(controller->data.bytes+at,&value,type<=2 ? 1 : 4);
}
static int edge(int id,unsigned from,unsigned to,unsigned rule,int channel)
{
    struct Actor *x=a+id;
    OsoRule r={"Learn_10","","",id,x->st.otObjectFamilyType,x->st.otObjectModelType,
               channel,from,to,0};
    if (!channel) state(id,from,to,rule);
    else reflex=to;
    return oso_learn_movie_edge(x,&r,channel ? 16 : x->script.ulNbComport);
}
static void text(int id,unsigned i,unsigned at,unsigned count,unsigned length,int first)
{
    tdstArray *t=(tdstArray *)(a[id].data.bytes+at);
    a[id].fields[i]=(AI_tdstDsgVarInfo){at,23};
    t->eType=14; t->ucMaxSize=(unsigned char)count;
    for (unsigned j=0;j<length;j++) t->d_ArrayElement[j].lValue=first+j;
}
static void write_row(const char *path,const char *row)
{
    FILE *f=fopen(path,"wb");
    assert(f && fputs(row,f)>=0 && !fclose(f));
}
static void setup(void)
{
    assert(sizeof(void *)==4);
    oso_learn_movie_reset();
    starts=ends=guest=denied=seen=alternate=oso_movie_actor=oso_cut=published=0;
    live=3; reflex=4; owners[0]=1; leases[0]=21; reserved=0;
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    g_stEngineStructure.szLevelName="Learn_10";
    FRAME=10;
    actor(1,0,0,"Rayman",46,115,523);
    actor(3,2,2,"global",1,100,900);
    actor(48,20,28,"SUN_THX_BlaBla_BB_GBX",3,15,1026);
    actor(49,20,29,"SUN_THX_Intro_Learn10",9,120,4147);
    actor(50,21,30,"SUN_3B_Gbx_THX01",2,1,4);
    actor(51,20,29,"SUN_THX_3B_Globox",9,120,4147);
    actor(53,22,31,"SUN_RayDummy_Gbx",2,16,88);
    actor(57,20,29,"SDZ_THX",9,120,4147);
    hero->fields[8]=(AI_tdstDsgVarInfo){28,5};
#include <lm_nodes.inc>
    ref(gate+79,1); ref(turn+115,3); ref(poll+3,3); ref(poll+15,3);
    turn[129].eType=28; turn[129].uParam.pComport=controller->c+3;
    for (unsigned j=8;j<=106;j+=98) {
        poll[j+1].eType=14; poll[j+1].uId.hInputAction=actions+20;
    }
    controller->c[2]=(AI_tdstComport){&wait,1};
    controller->c[3]=(AI_tdstComport){play,6};
    controller->c[4]=(AI_tdstComport){approach,2};
    controller->c[7]=(AI_tdstComport){fast,5};
    controller->mem.p_cDsgMemBufferInit=initial;
    controller->fields[0]=(AI_tdstDsgVarInfo){0,18};
    controller->data.text.eType=9; controller->data.text.ucMaxSize=20;
    controller->data.text.d_ArrayElement[0].lValue=(int)(a+50);
    memcpy(wp,point,sizeof wp);
    field(1,88,8,(unsigned)wp);
    field(112,2616,8,(unsigned)end);
    proxy->fields[1]=(AI_tdstDsgVarInfo){4,8};
    proxy->fields[2]=(AI_tdstDsgVarInfo){8,8};
    void *waypoint=wp;
    memcpy(proxy->data.bytes+4,&waypoint,4);
    waypoint=end;
    memcpy(proxy->data.bytes+8,&waypoint,4);
    link(53,5,20,51); link(51,3,96,1); link(51,4,100,53); link(51,5,104,48);
    text(48,0,0,40,16,34); text(51,15,120,40,10,20113); text(51,48,2356,5,1,20112);
    memcpy(initial,controller->data.bytes,sizeof initial);
    write_row("drivers.txt","3 1 2 3 4 1 2 0 0\n");
    assert(edge(51,1,3,4,0));
    g_ucNRule=1;
}
static void near_gate(float distance,int ground)
{
    oso_lm_range(controller,hero,wp,gate+6,distance);
    oso_lm_ground(controller,hero,gate+53,ground);
}
static void walk(void)
{
    hero->st.ulCustomBits=0x12000;
    FRAME+=2;
    proxy->st.ucHitPointsMax=3;
    oso_lm_signal(controller,gate+134,&proxy->obj,3);
    assert(edge(51,3,5,1,0) && !starts && !oso_learn_movie_prompt());
}
static void play_edge(void)
{
    FRAME+=30;
    proxy->st.ucHitPointsMax=1;
    oso_lm_signal(controller,turn+70,&proxy->obj,1);
    field(92,4119,0,0); field(93,2512,5,2000);
    assert(edge(51,5,4,1,0));
}
static void start(void)
{
    setup(); near_gate(4.49f,1);
    assert(oso_lm.phase==LM_GROUND);
    walk(); assert(oso_lm.phase==LM_TURN);
    play_edge();
    assert(starts==1 && !ends && oso_learn_movie_prompt()==97);
    oso_skip_scene=published; oso_last_campaign_tick=oso_skip_first=97;
    oso_track_audience(1);
}
static int button(unsigned at)
{
    g_ucNRule=2;
    return oso_lm_button(controller,actions+20,poll+at,1);
}
static void approve(int second)
{
    unsigned at=second ? 108 : 10;
    alternate=second; GAM_g_ulAccumulatedTime=2999;
    write_row("skip.txt","97 97 Learn_10 3 1 2 3 4\n");
    write_row("ski-vote.txt","97 97 Learn_10 3 1 2 3 4 1 2 0 0\n");
    assert(!button(at) && !oso_skip_pressed);
    seen=!second; GAM_g_ulAccumulatedTime=3000;
    guest=1; assert(!button(at)); guest=0;
    assert(!button(at+1) && !button(second ? 10 : 108));
    write_row("skip.txt","97 96 Learn_10 3 1 2 3 4\n"); assert(!button(at));
    write_row("skip.txt","97 97 Learn_10 1 1 2 3 4\n"); assert(!button(at));
    write_row("skip.txt","97 97 Learn_10 3 1 2 3 4\n");
    write_row("drivers.txt","3 1 2 3 4 1 5 0 0\n");
    assert(!button(at) && !oso_skip_pressed);
    oso_last_campaign_tick=110;
    write_row("skip.txt","110 97 Learn_10 3 1 2 3 4\n");
    write_row("ski-vote.txt","110 97 Learn_10 3 1 2 3 4 1 5 0 0\n");
    assert(button(at) && oso_skip_pressed==110 && oso_lm.via==4 && !ends);
}
static void sent(unsigned via,unsigned signal)
{
    g_ucNRule=via==4 ? 3 : 2;
    field(83,4128,2,via==4 ? 9 : 0);
    oso_lm_event(controller,via==4 ? normal+35 : skip+20,signal);
    field(96,2520,5,signal);
    proxy->st.ucHitPointsMax=(unsigned char)signal;
    oso_lm_signal(controller,via==4 ? normal+813 : skip+785,&proxy->obj,signal);
}
static void cleanup(unsigned via)
{
    ++FRAME;
    if (via==4) proxy->st.ucMiscFlags=3;
    oso_lm_event(controller,via==4 ? normal+48 : skip+20,104);
    field(96,2520,5,104); field(110,2608,5,1);
    assert(!edge(1,2,10,1,0) && !edge(1,4,14,1,1));
    hero->st.ulCustomBits=0;
    assert(edge(51,via,2,via==4 ? 3 : 2,0));
    assert(!ends && oso_cut && oso_cut==published && oso_movie_actor==51);
}
static void release_now(unsigned i,unsigned r)
{
    assert(!edge(1,10,i,1,0) && !ends);
    assert(edge(1,14,r,1,1));
}
static void release(unsigned i,unsigned r)
{
    ++FRAME;
    release_now(i,r);
}
static void reserve_primary(void)
{
    reserved=leases[0]; live=2;
    write_row("drivers.txt","2 1 2 3 4 0 2 0 0\n");
    oso_learn_movie_flush();
    assert(!oso_player_actor(1) && !oso_actor_generation(1) && oso_learn_movie_prompt()==97);
}
static void resumed_return(void)
{
    /* A reservation spans a native frame, with the original fixed actor
     * and lease. A resumed connection gets a fresh socket generation. */
    start(); reserve_primary(); ++FRAME; live=3; reserved=0;
    write_row("drivers.txt","3 1 2 3 4 5 2 0 0\n");
    oso_learn_movie_flush();
    sent(4,99); cleanup(4); release_now(2,4);
    assert(ends==1 && !oso_cut && !published && !oso_learn_movie_prompt());

    start(); reserve_primary();
    seen=1; oso_track_audience(0); oso_last_campaign_tick=110;
    write_row("skip.txt","110 97 Learn_10 2 1 2 3 4\n");
    write_row("ski-vote.txt","110 97 Learn_10 2 1 2 3 4 0 2 0 0\n");
    assert(!button(10) && !oso_skip_pressed && !ends);
    sent(4,99); cleanup(4); release(2,4); assert(ends==1 && !oso_cut);

    start(); sent(4,99); reserve_primary(); ++reserved;
    cleanup(4); release(2,4); assert(!ends && published==97);
    start(); sent(4,99); reserve_primary(); ++owners[0];
    cleanup(4); release(2,4); assert(!ends && published==97);
    start(); sent(4,99); reserve_primary(); live=3; ++leases[0];
    cleanup(4); release(2,4); assert(!ends && published==97);
}
static void rotated_return(void)
{
    /* Drivers can rotate after the script consumed a bound press. The
     * controller has already entered I8 when the hook sees this edge. */
    start(); approve(0); write_row("drivers.txt","3 1 2 3 4 1 6 0 0\n");
    assert(edge(51,4,8,2,0) && !ends && !button(10));
    sent(8,97); cleanup(8); release(2,4);
    assert(ends==1 && !published && !oso_movie_actor && !oso_learn_movie_prompt());

    start(); approve(1); write_row("drivers.txt","2 1 2 3 4 0 5 0 0\n");
    assert(edge(51,4,8,2,0) && !ends);
    reserve_primary(); sent(8,97); cleanup(8); release(39,15);
    assert(ends==1 && !published && !oso_movie_actor);

    start(); approve(0); write_row("drivers.txt","3 1 2 3 4 1 6 0 0\n");
    edge(51,4,8,2,0); sent(8,99); cleanup(8); release(2,4); assert(!ends);
    start(); approve(0); ++leases[1]; edge(51,4,8,2,0); --leases[1];
    assert(oso_lm.via==4 && !ends);
    start(); approve(0); ++owners[1]; edge(51,4,8,2,0); --owners[1];
    assert(oso_lm.via==4 && !ends);
}
int main(void)
{
    setup(); near_gate(4.5f,1); walk(); play_edge(); assert(!starts);
    setup(); near_gate(1,0); walk(); play_edge(); assert(!starts);
    setup(); live=2; near_gate(1,1); walk(); play_edge(); assert(!starts);
    setup(); oso_lm_range(controller,a+72,wp,gate+6,1);
    oso_lm_ground(controller,a+72,gate+53,1); walk(); play_edge(); assert(!starts);
    setup(); oso_lm_range(controller,hero,wp,gate+6,1); ++FRAME;
    oso_lm_ground(controller,hero,gate+53,1); walk(); play_edge(); assert(!starts);
    setup(); oso_lm_range(controller,hero,wp,gate+6,1); ++leases[0];
    oso_lm_ground(controller,hero,gate+53,1); walk(); play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); field(92,4119,0,0); play_edge(); assert(!starts);
    setup(); wp[0]^=1; near_gate(1,1); walk(); play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); proxy->data.bytes[8]^=1; play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); ++leases[0]; play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); ++owners[0]; play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); link(51,5,104,57); play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); hero->st.ulCustomBits=0; play_edge(); assert(!starts);
    setup(); near_gate(1,1); walk(); denied=1; play_edge(); assert(!starts && !oso_movie_actor);
    setup(); near_gate(1,1); walk(); oso_cut=published=43; oso_movie_actor=57;
    play_edge(); assert(!starts && oso_movie_actor==57 && published==43);
    setup(); assert(edge(51,3,4,1,0) && !starts);
    for (int id=49;id<=73;++id) if (id!=51) {
        assert(!edge(id,1,6,1,0) && !edge(id,6,4,1,0));
        assert(oso_lm_button(a+id,actions+20,poll+10,1)==1);
    }
    start(); movie_pair(); assert(oso_lm_button(controller,actions+21,poll+10,1)==1);
    assert(edge(1,14,4,1,1) && !ends);
    /* diagnostic-reunion-509295f6c4: all five handback edges in 8088;
     * 1092 is still clear until #51 I2r1 runs in 8089. */
    start(); FRAME=8087; sent(4,99); cleanup(4); release_now(2,4);
    assert(FRAME==8088 && !seen && ends==1 && !oso_learn_movie_prompt());
    start(); sent(4,97); cleanup(4); release(2,4); assert(!ends);
    start(); sent(4,99); cleanup(4); release(2,15); assert(!ends);
    start(); sent(4,99); cleanup(4); published=98; release(2,4); assert(!ends && published==98);
    start(); sent(4,99); cleanup(4); ++leases[0]; release(2,4); assert(!ends && published==97);
    start(); sent(4,99); cleanup(4); live=2; oso_learn_movie_flush(); release(2,4); assert(!ends);
    start(); sent(4,99); cleanup(4); assert(!edge(1,10,2,1,0)); ++FRAME;
    assert(edge(1,14,4,1,1) && !ends);
    start(); sent(4,99); cleanup(4); hero->st.ulCustomBits=0x2000; release(2,4); assert(!ends);
    start(); edge(51,4,8,2,0); sent(8,97); cleanup(8); release(2,4); assert(!ends);
    start(); approve(0); ++FRAME; edge(51,4,8,2,0); assert(oso_lm.via==4);
    rotated_return();
    resumed_return();
    start(); approve(1); edge(51,4,8,2,0); sent(8,99); cleanup(8); release(2,4); assert(!ends);
    for (int second=0;second<2;second++) {
        start(); approve(second);
        assert(edge(51,4,8,2,0) && !ends && !button(10) && oso_lm.via==8);
        sent(8,97); cleanup(8); release(2,4);
        assert(ends==1 && !oso_movie_actor && !published);
    }
    start(); live=1; oso_learn_movie_flush(); sent(4,99); cleanup(4); release(2,4);
    assert(ends==1 && !oso_cut);
    start(); sent(4,99); cleanup(4); release(39,15); assert(ends==1 && !oso_cut);
    start(); oso_learn_movie_reset(); assert(!oso_learn_movie_prompt());
    puts("PASS x86 synthetic Learn #51: native approach, cast, lease, guest Enter, generation-bound polls,");
    puts("     paired MOVIE, I4/I8 tracks, P6 + E104 + fixed hero return, reserved P1, socket rotation, teardown");
    return 0;
}
