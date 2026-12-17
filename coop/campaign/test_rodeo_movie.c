/* Linked offline fixture; generated includes from rodeo_movie_fixture.py. */
int oso_scene_active(void);
int oso_control_sequence(void);
#include "rodeo_types.inc"

enum { OSO_ENCOUNTER_IDLE, OSO_ENCOUNTER_ACTIVE, OSO_ENCOUNTER_PHASE,
       OSO_ENCOUNTER_ENDING, OSO_ENCOUNTER_RELEASED, OSO_SCRIPTED_PART=6, OSO_BOSS_FIGHT,
       E_EM_ModePlaying=0, E_EM_ModeChangeLevel=1 };
static unsigned long oso_serial,oso_cut,oso_cut_group,oso_outer,oso_final_group,oso_group;
static unsigned long oso_pending_finale,oso_terminal_token,oso_terminal_group,oso_phase_count;
static long oso_entry_actor,oso_movie_actor;
static int oso_kind;
static const char *oso_scene_destination;
static FILE *oso_trace;
static unsigned long GAM_g_ulAccumulatedTime;
static int keys[22];
static struct { int *d_stEntryElementArray; unsigned ulNumberOfEntryElement; }
    IPT_g_hInputStructure={keys,22};
typedef struct { unsigned long map_revision,update,scene; } OsoScene;
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return dead; }
static int oso_campaign_enabled(void) { return !guest; }
static void oso_type_label(char *label,long index,int model)
{ assert(index==(model ? 29 : 22)); strcpy(label,model ? "THX_Spielberg" : "Gen_Cinematique"); }
static int oso_encounter_begin(int kind,unsigned long token)
{ (void)kind; (void)token; assert(0); return 0; }
#define oso_cinematic_scene(r) ((void)0)
static FILE *oso_open(const char *name,const char *mode) { return fopen(name+1,mode); }
static unsigned long oso_rodeo_prompt(void);
static unsigned long oso_rescue_prompt(void) { return oso_rodeo_prompt(); }
static unsigned long oso_tutorial_scene(void) { return oso_rescue_prompt(); }
#include "rodeo_native.inc"
#include "oso_rodeo_movie.h"

static void edge(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={0};
    strcpy(r.level,"Rodeo_60");
    r.actor=62; r.family=22; r.model=29; r.from=from; r.to=to;
    g_ucNRule=rule;
    g_p_stIntelligence=&thx.ai;
    thx.ai.p_stPrevComport=thx.c+from-1;
    thx.ai.p_stCurrentComport=thx.c+to-1;
    oso_finish_edge(&ctrl,&r);
    if (oso_trace) fprintf(oso_trace,"EDGE %lu Rodeo_60 62 22 29 0 %u %u\n",frame_no,from,to);
    assert(oso_rodeo_edge(&ctrl,&r,6));
}
#include "rodeo_transport.inc"

static void reset(unsigned driver)
{
    if (oso_cut) oso_scene_finish(oso_cut);
    oso_scene_disconnect();
    oso_rodeo_reset();
    oso_scene_destination=NULL;
    oso_cut=oso_cut_group=oso_outer=oso_entry_actor=oso_movie_actor=oso_kind=0;
    oso_serial=80;
    setup(1,driver);
    #include "rodeo_retail.inc"
    live=driver==1 ? 15 : 14;
    word=0;
    GAM_g_ulAccumulatedTime=1000;
    put(thx.buf+596,1000);
    assert(!oso_cut && !oso_rodeo_prompt());
}

static void near_gate(void)
{
    assert(range(4.99f) && ground(1));
    proxy.st.ucMiscFlags=GAM_C_Active;
    oso_finish_action(&ctrl,n[MF_WP]+29,&proxy.obj,1);
    shell.st.ucMiscFlags=0;
    oso_finish_action(&ctrl,n[MF_WP]+63,&shell.obj,0);
    pad=0;
    shell.st.ulCustomBits=0x12000;
    assert(oso_finish.phase==MF_OFF && !oso_cut);
}

static void play(unsigned driver)
{
    reset(driver);
    near_gate();
    oso_rodeo_change(&ctrl,n[MF_WP]+142);
    edge(3,4,1);
    assert(oso_finish.phase==MF_MOVIE && oso_cut==81 && oso_rodeo_prompt()==81 &&
           oso_control_sequence()==-1 && !oso_cut_group && !oso_final_group);
    oso_last_campaign_tick=150;
    oso_skip_first=130;
    oso_skip_scene=oso_cut;
    oso_track_audience(1);
    frame_no=80;
    oso_finish_tick();
    assert(oso_finish.phase==MF_MOVIE);
    g_ucNRule=2;
}

static void vote(unsigned tick,unsigned token,unsigned audience)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fprintf(f,"%u %u Rodeo_60 %u 101 102 103 104\n",tick,token,audience)>0);
    assert(!fclose(f));
}

static long poll(unsigned i) { return oso_rodeo_button(&ctrl,keys+20,n[MF_SKIP]+i,1); }
static void approved(void)
{
    word=8; /* one-based 1188 is word 37 bit 3 */
    GAM_g_ulAccumulatedTime=1500;
    vote(140,81,live);
    assert(poll(73) && !poll(73) && oso_skip_pressed && oso_finish.phase==MF_MOVIE);
}
static void take_skip(void)
{
    approved();
    oso_rodeo_change(&ctrl,n[MF_SKIP]+118);
    edge(4,6,2);
    assert(oso_finish.phase==MF_SKIPPING && oso_rodeo_prompt()==81);
    oso_finish_event(&ctrl,n[MF_TEXT]+21,109);
    put(thx.buf+604,109);
    assert(save(1) && pair(1));
}
static int final_guard(int skip)
{
    return skip ? oso_rodeo_request(&ctrl,n[MF_TEXT]+258,1,NULL,20574,"Raycap") :
                  oso_rodeo_request(&proxy,n[MF_RECEIVE]+105,1,raycap,-1,raycap);
}
static void accept(int skip)
{
    assert(request(skip) && final_guard(skip));
    assert(!oso_rodeo_departure("Raycap",0));
    engine.eEngineMode=E_EM_ModeChangeLevel;
    engine.szNextLevelName="Raycap";
    oso_rodeo_return(skip ? &ctrl : &proxy);
    assert(oso_rodeo_departure("Raycap",0) && !oso_rodeo_departure("Raycap",1) &&
           !oso_rodeo_departure("Raycap$1",0) && !oso_rodeo_departure("Astro_10",0));
    assert(oso_rodeo_prompt()==81 && !oso_final_group && oso_ride.pilot==seat);
    if (oso_trace) {
        oso_rodeo_trace(200);
        fprintf(oso_trace,"BOUNDARY 200 EXIT Raycap 0\n");
        fclose(oso_trace);
        oso_trace=NULL;
    }
}

int main(void)
{
    for (unsigned driver=1;driver<=4;driver++) {
        for (unsigned via=0;via<3;via++) {
            if (driver==2) {
                oso_trace=fopen(via==2 ? "skip.trace" : via ? "cleanup.trace" : "normal.trace","wb");
                assert(oso_trace); fputs("VISIT 1 Rodeo_60\n",oso_trace);
            }
            play(driver);
            if (via==2) take_skip();
            else {
                send99();
                if (via) { cleanup104(); frame_no++; oso_finish_tick(); }
                assert(oso_finish.phase==MF_SENT && oso_rodeo_prompt()==81);
                receive99();
                assert(pair(0) && save(0));
            }
            accept(via==2);
            if (driver!=1) assert(heroes[0].st.ucSaveHitPoints==2);
            assert(!request(via==2) && !final_guard(via==2));
            connection++;
            assert(!oso_rodeo_departure("Raycap",0));
        }
    }
    reset(2); current.scene=91; assert(!range(3) && current.scene==91);
    reset(2); oso_outer=12; assert(!range(3));
    reset(2); assert(!range(5) && range(2) && !ground(0));
    reset(2); near_gate(); edge(3,4,1); assert(!oso_cut && oso_finish.phase==MF_SPENT);
#define NO_START(change) do { reset(2); near_gate(); change; oso_rodeo_change(&ctrl,n[MF_WP]+142); \
    edge(3,4,1); assert(!oso_cut && oso_finish.phase==MF_SPENT); } while (0)
    NO_START(shell.st.ulCustomBits=0);
    NO_START(oso_ride.revision++);
    NO_START(lease+=UINT64_C(0x100000000));
    NO_START(connection++);
    NO_START(n[MF_SKIP][20].uParam.p_stEngObjValue=&shell.obj);
    NO_START(n[MF_SKIP][75].uParam.lValue=499);
    NO_START(link_at(prop.buf+12,&other));
    NO_START(link_at(thx.initial+496,heroes));
    NO_START(thx.fields[44].eDsgVarTypeId=0);
    NO_START(thx.buf[1545]=1);
    NO_START(put(thx.buf+516,20125));
#undef NO_START
#define LOST(change) do { play(2); change; oso_finish_tick(); assert(oso_finish.phase==MF_SPENT); \
    send99(); receive99(); assert(!pair(0) && !request(0)); } while (0)
    LOST(current.scene=92); assert(current.scene==92);
    LOST(current.scene=0);
    LOST(oso_cut++);
    LOST(oso_movie_actor=61);
    LOST(oso_scene_destination="Raycap");
    LOST(oso_entry_actor=12);
    LOST(oso_cut_group=1);
    LOST(oso_ride.session++);
    LOST(oso_ride.generation[1]++);
    LOST(oso_ride.pilot=3);
    LOST(owner++);
    LOST(dead=2);
    LOST(oso_ride.crash=1);
    LOST(engine.g_hMainActor=heroes);
    LOST(engine.g_hNextMainActor=heroes);
    LOST(link_at(thx.buf+MF_D7,heroes));
    LOST(mounted=0);
#undef LOST
    play(2); proxy.st.ucHitPointsMax=99; receive99(); assert(!pair(0));
    play(2); send99(); oso_rodeo_interference(&proxy.obj); receive99(); assert(!pair(0));
    play(2); send99(); frame_no+=2; receive99(); assert(!pair(0));
    play(2); send99(); edge(4,2,3); receive99(); assert(!pair(0));
    play(2); send99(); receive99(); assert(pair(0) && save(0) && !final_guard(0));
    play(2); send99(); receive99(); assert(pair(0) && save(0) && request(0));
    assert(!oso_rodeo_request(&ctrl,n[MF_RECEIVE]+105,1,raycap,-1,raycap));
    play(2); take_skip(); assert(request(1));
    assert(!oso_rodeo_request(&ctrl,n[MF_TEXT]+258,1,NULL,20573,"Raycap"));
    play(2); send99(); receive99(); assert(pair(0) && save(0) && request(0));
    link_at(prop.buf+12,&other); assert(!final_guard(0));
    play(2); take_skip(); assert(request(1) && final_guard(1));
    oso_rodeo_return(&ctrl); assert(!oso_rodeo.accepted);
    play(2); take_skip(); assert(request(1) && final_guard(1));
    engine.eEngineMode=E_EM_ModeChangeLevel; engine.szNextLevelName="Raycap";
    oso_rodeo_return(&proxy); assert(!oso_rodeo_departure("Raycap",0));
    play(2); vote(140,81,live); GAM_g_ulAccumulatedTime=1800;
    assert(!poll(11) && !poll(73) && !oso_skip_pressed); /* normal d10=0 */
    word=8; assert(!poll(11) && !poll(72));
    assert(oso_rodeo_button(&ctrl,keys+21,n[MF_SKIP]+73,1)==1);
    assert(oso_rodeo_button(&proxy,keys+20,n[MF_SKIP]+73,1)==1);
    guest=1; assert(!poll(73)); guest=0;
    GAM_g_ulAccumulatedTime=1499; assert(!poll(73));
    GAM_g_ulAccumulatedTime=1500; thx.buf[1532]=1; assert(!poll(73));
    thx.buf[1532]=0; g_ucNRule=3; assert(!poll(73)); g_ucNRule=2;
    vote(129,81,live); assert(!poll(73));
    vote(151,81,live); assert(!poll(73));
    vote(140,80,live); assert(!poll(73));
    vote(140,81,live&~8u); assert(!poll(73));
    vote(140,81,live); oso_skip_owners[2]++; assert(!poll(73));
    oso_track_audience(0); assert(poll(73));
    frame_no++; oso_rodeo_change(&ctrl,n[MF_SKIP]+118); edge(4,6,2);
    assert(oso_finish.phase==MF_SPENT);
    play(2); approved(); oso_rodeo_change(&ctrl,n[MF_SKIP]+65); edge(4,6,2);
    assert(oso_finish.phase==MF_SPENT);
    play(2); edge(4,6,2); assert(oso_finish.phase==MF_SPENT);
    play(2); approved(); send99(); receive99(); assert(pair(0) && save(0)); accept(0);
    reset(2); assert(!oso_rodeo_departure("Raycap",0) && oso_rodeo_departure("other",0));
    assert(!oso_rodeo_request(&other,NULL,1,NULL,-1,"Raycap$0"));
    assert(oso_rodeo_request(&other,NULL,1,NULL,-1,"other"));
    puts("PASS mounted scene: four pilots, normal/cleanup/skip, approvals and authority failures");
    return 0;
}
