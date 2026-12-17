/* Synthetic AI callbacks. Real bounded readers, roster and approval parser.
 * The fixture generates plans[][] from installed E120/E102 timelines. */
#include <assert.h>
#include <stddef.h>
#include "actors/oso_driver_binding.h"
#include <opening_types.h>
enum { E_ti_Procedure=4,E_ti_String=20,eDsgVarType_PersoArray=18,eCond_JustPressedBut=45,
       eProc_ChangeMap=86,eProc_KillPerso=139,E_EM_ModePlaying=1,E_EM_ModeChangeLevel=2 };
static unsigned long GAM_g_ulAccumulatedTime,owners[4],connection;
static unsigned starts,ends,reflex,alternate,key;
static uint64_t lease[4];
static int bat,cid,sid,oid;
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return 0; }
static uint64_t oso_actor_generation(unsigned seat) { return lease[seat-1]; }
static void *oso_player_actor(unsigned seat) { return a+seat; }
static int oso_reflex(void *p,unsigned id) { return p==a+1 && id==reflex; }
static int oso_clark_bit(unsigned k) { assert(k==1188 || k==(bat ? 1108u : 1125u)); return k==1188 ? alternate : key; }
FILE *oso_open_driver_snapshot(void)
{
    FILE *f=fopen("drivers.txt","w+b");
    assert(f && fprintf(f,"%u 1 %lu 3 4 %u %lu %u %u\n",live,owners[1],live&1,live&2 ? connection : 0,
                        live&4 ? 3 : 0,live&8 ? 4 : 0)>0);
    rewind(f);
    return f;
}
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && oso_movie_actor==cid);
    if (!strcmp(r->event,"SCENE")) {
        assert(!starts && !oso_cut && !published && r->actor==cid && r->to==4);
        assert(!strcmp(r->destination,bat ? "Boat01" : ""));
        if (denied) return;
        oso_scene_destination=bat ? r->destination : NULL;
        oso_cut=published=97;
        ++starts;
    } else {
        assert(!bat && !strcmp(r->event,"END_SCENE") && !ends && oso_cut==97 && published==97);
        assert(r->actor==1 && r->reflex && r->from==14 && r->to==4);
        oso_cut=published=0;
        ++ends;
    }
}
int oso_campaign_page_vote(unsigned long);
#include "oso_opening_prompts.h"
static int oso_campaign_enabled(void) { return !guest; }
static unsigned long oso_tutorial_scene(void) { return oso_opening_prompt(); }
static unsigned long oso_rescue_prompt(void) { return oso_opening_prompt(); }
static FILE *oso_open(const char *file,const char *mode) { return fopen(file+1,mode); }
#include <opening_votes.h>

static AI_tdstNodeInterpret held[53],signal_nodes[381],play[1094],skip[1024],poll_nodes[266],rx[182];
static Rule talk[2]={{held},{signal_nodes}},movie[6]={{NULL},{poll_nodes},{play}},
            skipped[5]={{NULL},{skip}},other[2]={{rx},{rx}};
static char boat[]="boat01";
static void vote(unsigned tick,unsigned token,unsigned mask)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fprintf(f,"%u %u %s %u 1 %lu 3 4\n",tick,token,g_stEngineStructure.szLevelName,mask,owners[1])>0);
    assert(!fclose(f));
    f=fopen("ski-vote.txt","wb");
    assert(f && fprintf(f,"%u %u %s %u 1 %lu 3 4 %u %lu %u %u\n",tick,token,g_stEngineStructure.szLevelName,
                        mask,owners[1],mask&1,mask&2 ? connection : 0,mask&4 ? 3 : 0,mask&8 ? 4 : 0)>0);
    assert(!fclose(f));
}
static void field(int id,int index,int off,int type,int value)
{
    a[id].fields[index]=(AI_tdstDsgVarInfo){off,type};
    memcpy(a[id].data.bytes+off,&value,type==5 || type==14 ? 4 : 1);
}
static void texts(int id,int index,int off,int capacity,int first,int count)
{
    tdstArray *p=(tdstArray *)(a[id].data.bytes+off);
    a[id].fields[index]=(AI_tdstDsgVarInfo){off,23};
    p->eType=14; p->ucMaxSize=(unsigned char)capacity;
    for (int i=0;i<count;i++) p->d_ArrayElement[i].lValue=first+i;
}
static void node(AI_tdstNodeInterpret *n,unsigned type,int value)
{
    n->eType=type;
    n->uParam.lValue=value;
}
static void setter(AI_tdstNodeInterpret *n,int up)
{
    node(n,4,174); node(n+1,12,29); node(n+2,12,up);
}
static void button(AI_tdstNodeInterpret *n,int just)
{
    node(n,1,just ? 45 : 44);
    n[1].eType=14; n[1].uId.hInputAction=actions+(just ? 20 : 21);
}
static int edge(int id,unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={"","","",id,a[id].st.otObjectFamilyType,a[id].st.otObjectModelType,
               id==1,from,to,0};
    strcpy(r.level,g_stEngineStructure.szLevelName);
    if (id!=1) state(id,from,to,rule);
    return oso_opening_edge(a+id,&r,a[id].script.ulNbComport);
}
static void setup(int b)
{
    bat=b; cid=b ? 14 : 111; sid=b ? 18 : 115; oid=b ? 15 : 112;
    oso_opening_reset();
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    gp_stDynamicWorld=&world;
    g_stEngineStructure.szLevelName=b ? "Batam_20" : "Helic_10";
    g_stEngineStructure.g_hMainActor=a+1;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=56;
    oso_scene_destination=NULL;
    alternate=key=starts=ends=guest=denied=paused=wiped=oso_movie_actor=oso_cut=published=0;
    oso_skip_scene=0;
    live=15; reflex=14; connection=2; GAM_g_ulAccumulatedTime=4000;
    for (int i=0;i<4;i++) { owners[i]=i+1; lease[i]=11+i; }
    actor(1,0,0,"Rayman",46,115,523);
    a[1].st.ulCustomBits=0x12000;
    state(1,1,10,1); field(1,8,28,5,0);
    actor(cid,b ? 12 : 30,b ? 13 : 45,"SDZ_THX",b ? 6 : 9,b ? 50 : 120,b ? 1549 : 4147);
    actor(sid,b ? 12 : 30,b ? 17 : 49,"SDZ_BlaBla",3,15,1026);
    actor(oid,b ? 13 : 31,b ? 14 : 46,b ? "SDZ_SpecialFX" : "SDZ_RayDum",b ? 3 : 2,b ? 10 : 7,b ? 34 : 44);
    if (b) actor(16,14,15,"SDZ_General_Cine",2,7,28);
    else actor(113,32,47,"SDZ_Ly_Cine",3,26,98);
    a[cid].fields[0]=(AI_tdstDsgVarInfo){0,18};
    a[cid].data.text.eType=9; a[cid].data.text.ucMaxSize=20;
    a[cid].data.text.d_ArrayElement[b].lValue=(int)(a+(b ? 16 : 113));
    state(sid,1,2,1); state(oid,1,2,1);
    a[cid].st.ulCustomBits=GAM_C_CustBitAIUser1;
    texts(sid,0,0,40,b ? 215 : 205,b ? 17 : 10);
    field(sid,8,1025,2,0); field(sid,9,1024,0,0);
    if (b) {
        link(cid,5,352,14); link(cid,6,356,1); link(cid,8,364,18);
        a[cid].fields[7]=(AI_tdstDsgVarInfo){360,9};
        link(cid,30,568,16);
        a[cid].data.text.d_ArrayElement[6].lValue=(int)(a+15);
        texts(cid,13,368,30,20299,18); texts(cid,17,508,5,20317,1);
        field(cid,10,1547,0,0); field(cid,12,1545,2,18); field(cid,18,536,5,1108);
        field(cid,19,540,14,20571); field(cid,41,1536,2,0); field(cid,43,1534,0,0);
        field(cid,44,596,5,3000); field(cid,46,604,5,0); field(cid,49,1532,0,0);
        node(play+259,4,86); node(play+260,11,19);
        node(skip+256,4,86); node(skip+257,11,19);
        node(rx+14,3,46); node(rx+63,4,86); rx[64].eType=20; rx[64].uParam.szString=boat;
    } else {
        link(cid,2,92,111); link(cid,3,96,1); link(cid,4,100,112); link(cid,5,104,115);
        link(cid,65,2444,113);
        field(cid,11,4144,0,1); field(cid,14,4141,2,16); field(cid,47,4139,2,0);
        field(cid,49,2384,5,1125); field(cid,83,4128,2,0); field(cid,91,4120,0,0);
        field(cid,93,2512,5,3000); field(cid,96,2520,5,0); field(cid,110,2608,5,0);
        field(cid,119,4112,0,0);
        texts(cid,15,120,40,20282,16); texts(cid,48,2356,5,20298,1);
        node(rx+2,3,46); node(rx+167,4,139); node(rx+177,4,139);
    }
    button(held+37,0); button(poll_nodes+(b ? 9 : 8),1); button(poll_nodes+(b ? 71 : 106),1);
    setter(signal_nodes+126,1); setter(play+(b ? 587 : 1069),0);
    node(play+13,3,158); node(play+25,3,158); node(play+38,3,158); node(skip+10,3,158);
    a[sid].c[2]=(AI_tdstComport){talk,2}; a[cid].c[3]=(AI_tdstComport){movie,6};
    a[cid].c[b ? 5 : 7]=(AI_tdstComport){skipped,5}; a[oid].c[1]=(AI_tdstComport){other,2};
}
static void start(int expected)
{
    assert(edge(cid,bat ? 5 : 6,4,1) && starts==(unsigned)expected && !ends);
    if (!expected) { assert(!oso_opening_prompt()); return; }
    assert(oso_opening_prompt()==97);
    oso_skip_scene=97; oso_skip_first=100; oso_last_campaign_tick=900;
    oso_track_audience(1);
    vote(101,97,live);
}
static void plan(unsigned index) { a[cid].data.bytes[bat ? 1536 : 4128]=(char)index; }
static void wait(int state_) { a[cid].data.bytes[bat ? 1534 : 4120]=(char)state_; }
static void event(int value)
{
    g_p_stIntelligence=&a[cid].ai; g_ucNRule=oso_op.skip ? 2 : 3;
    oso_opening_event(a+cid,oso_op.skip ? skip+(bat ? 21 : 20) : play+(bat ? 24 : 35),value);
}
static long poll(void)
{
    struct Actor reader=a[sid],movie_before=a[cid];
    long v=oso_opening_button(a+sid,actions+21,held+39,0,1);
    assert(!memcmp(&reader,a+sid,sizeof reader) && !memcmp(&movie_before,a+cid,sizeof movie_before));
    return v;
}
static long enter(void)
{
    g_p_stIntelligence=&a[cid].ai; g_ucNRule=2;
    return oso_opening_button(a+cid,actions+20,poll_nodes+(bat ? (alternate ? 73 : 11) :
                                                    (alternate ? 108 : 10)),1,1);
}
static void close_page(void)
{
    ++a[sid].data.bytes[1025];
    assert(edge(sid,3,2,2));
}
static void open_page(int i)
{
    unsigned w=plans[bat][1][i];
    plan(plans[bat][0][i]); event(120);
    assert(edge(sid,2,3,1) && !oso_op.invalid && !poll());
    if (!w) { close_page(); return; }
    oso_opening_event(a+sid,held+(i%2 ? 22 : 35),5);
    a[sid].data.bytes[1024]=1;
    assert(!poll());
    plan(w); event(102); wait(1);
    g_p_stIntelligence=&a[sid].ai; g_ucNRule=1;
    assert(!oso_op.invalid);
}
static void first(int b)
{
    setup(b); start(1);
    for (int j=0;j<=(b ? 1 : 5);j++) open_page(j);
}
static void signal_page(void)
{
    g_p_stIntelligence=&a[sid].ai; g_ucNRule=2;
    a[sid].data.bytes[1024]=0; a[sid].st.ulCustomBits=1ul<<28;
    oso_opening_bit(a+sid,a+sid,signal_nodes+129,0,1ul<<28);
}
static void clear_page(unsigned cursor)
{
    g_p_stIntelligence=&a[cid].ai; g_ucNRule=3;
    a[sid].st.ulCustomBits=0;
    oso_opening_bit(a+cid,a+sid,play+cursor,1ul<<28,0);
    wait(0);
}
static void pages(int b)
{
    setup(b); start(1);
    for (int i=0;i<(b ? 17 : 10);i++) {
        open_page(i);
        if (!plans[b][1][i]) continue;
        vote(101,97,7); assert(!poll());
        vote(101,97,15);
        assert(oso_opening_button(a+sid,actions+21,held+39,0,0)==1 && !poll());
        signal_page();
        if (i%2) close_page();
        clear_page(b ? 590 : 1072);
        if (!(i%2)) close_page();
        assert(!oso_op.invalid);
        oso_last_campaign_tick+=100;
    }
    assert(oso_skip_pressed==900 && oso_op.consumed==(b ? 11u : 5u) && published==97 && !ends);
}
static void retire(int skipped_)
{
    g_p_stIntelligence=&a[112].ai; g_ucNRule=1;
    a[112].st.ucHitPointsMax=skipped_ ? 75 : 99;
    oso_opening_read(a+112,rx+4,&a[112].obj,a[112].st.ucHitPointsMax);
    a[112].st.ucHitPointsMax=0;
    field(112,0,0,5,skipped_ ? 75 : 99);
    a[112].st.ucMiscFlags=1;
    oso_opening_killed(a+112,rx+(skipped_ ? 169 : 179),&a[112].obj);
}
static void handback(int skipped_,int late)
{
    event(skipped_ ? 75 : 99); event(104);
    field(111,96,2520,5,104); field(111,110,2608,5,1);
    state(1,1,10,1); a[1].st.ulCustomBits=0;
    assert(edge(111,skipped_ ? 8 : 4,2,skipped_ ? 2 : 3) && published==97 && !ends);
    if (!late) retire(skipped_);
    state(1,10,2,1); reflex=4;
    assert(edge(1,14,4,0));
    if (late) { assert(!ends && published==97); retire(skipped_); }
    assert(ends==1 && !published && !oso_movie_actor);
}
static void departure(int skipped_)
{
    AI_tdstNodeInterpret *next=skipped_ ? skip+258 : play+261;
    assert(!oso_opening_departure("Boat01",0));
    assert(!oso_opening_request(a+14,next,1,NULL,20571,"Boat01"));
    event(109); field(14,46,604,5,109);
    assert(!oso_opening_request(a+14,next,0,NULL,20571,"Boat01"));
    assert(!oso_opening_request(a+14,next,1,NULL,20571,"Boat01$1"));
    assert(!oso_opening_request(a+14,next,1,NULL,20572,"Boat01"));
    assert(!oso_opening_request(a+14,next+1,1,NULL,20571,"Boat01"));
    assert(!oso_opening_request(a+15,next,1,NULL,20571,"Boat01"));
    assert(oso_opening_request(a+14,next,1,NULL,20571,"Boat01"));
    assert(!oso_opening_departure("Boat01",0));
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    g_stEngineStructure.szNextLevelName="boat01";
    oso_opening_return(a+14);
    assert(!oso_opening_departure("Boat01",1) && !oso_opening_departure("Boat02",0));
    assert(oso_opening_departure("Boat01",0) && !ends && published==97);
}

int main(void)
{
    assert(sizeof(void *)==4);
    for (int b=0;b<2;b++) {
        setup(b); a[cid].st.ulCustomBits=0; start(0);
        setup(b); a[1].st.ulCustomBits=0; start(0);
        setup(b); a[sid].name="Other"; start(0);
        setup(b); a[cid].data.bytes[b ? 376 : 128]^=1; start(0);
        setup(b); denied=1; start(0);
        setup(b); guest=1; start(0);
        setup(b); live=2; start(1);
        setup(b); oso_cut=published=88; oso_movie_actor=40; start(0);
        assert(oso_cut==88 && oso_movie_actor==40);
        first(b);
        assert(!enter() && !oso_skip_pressed);
        g_p_stIntelligence=&a[sid].ai; g_ucNRule=1;
        assert(oso_opening_button(a+1,actions+21,held+39,0,1)==1);
        assert(oso_opening_button(a+sid,actions+20,held+39,0,1)==1);
        assert(!oso_opening_button(a+sid,actions+21,held+38,0,1));
        g_ucNRule=2; assert(!poll()); g_ucNRule=1;
        wait(0); assert(!poll()); wait(1);
        plan(b ? 4 : 14); assert(!poll()); plan(b ? 5 : 15);
        a[sid].data.bytes[1024]=0; assert(!poll()); a[sid].data.bytes[1024]=1;
        a[sid].data.text.d_ArrayElement[oso_op.page].lValue++; assert(!poll());
        a[sid].data.text.d_ArrayElement[oso_op.page].lValue--;
        paused=1; assert(!poll()); paused=0;
        guest=1; assert(!poll()); guest=0;
        vote(99,97,15); assert(!poll());
        vote(901,97,15); assert(!poll());
        vote(101,98,15); assert(!poll());
        vote(101,97,15); assert(poll() && !poll());
        first(b); connection=6; assert(!poll());
        vote(102,97,15); assert(poll() && !poll());
        /* A disconnect between PressedBut and E4 cannot undo that reply. */
        live=13; oso_opening_flush(); oso_track_audience(0);
        signal_page(); close_page(); clear_page(b ? 590 : 1072);
        assert(!oso_op.invalid && oso_op.consumed==1);
        open_page(b ? 2 : 6);
        assert(!poll());
        live=15; oso_track_audience(0);
        vote(103,97,15); assert(!poll()); /* Reused departed generation. */
        connection=7; assert(!poll()); /* Decision still belongs to socket 6. */
        vote(104,97,15); assert(poll() && !poll());
        first(b); owners[1]=connection=5; oso_track_audience(0);
        vote(102,97,15); assert(!poll());
        lease[1]=15; assert(poll() && !poll());
        first(b); ++lease[0]; oso_opening_flush(); assert(oso_op.invalid && !poll());
        first(b); alternate=1; assert(enter()); ++connection; plan(0);
        assert(edge(cid,4,b ? 6 : 8,2) && oso_op.invalid && !ends);
        first(b); ++lease[1]; assert(!poll());
        first(b); ++owners[1]; oso_track_audience(0); assert(!poll());
        first(b); live=7; oso_opening_flush(); live=15; assert(!poll());
        first(b); published=98; assert(!poll());
        first(b); g_stEngineStructure.g_hMainActor=a+2; assert(!poll());
        first(b); assert(poll()); signal_page(); clear_page(1090); assert(oso_op.invalid);
        first(b); assert(poll()); signal_page(); close_page();
        wait(0); a[sid].st.ulCustomBits=0; event(120); assert(edge(sid,2,3,1) && oso_op.invalid);
        first(b); assert(edge(cid,4,b ? 6 : 8,2) && oso_op.invalid && !ends);
        first(b); alternate=1; assert(enter()); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        assert(edge(cid,4,b ? 6 : 8,2) && oso_op.invalid && !ends);
        first(b); alternate=1; GAM_g_ulAccumulatedTime=b ? 3499 : 3999;
        assert(!enter() && !oso_skip_pressed); ++GAM_g_ulAccumulatedTime;
        assert(enter()); plan(0);
        assert(edge(cid,4,b ? 6 : 8,2) && oso_op.skip && !ends && !oso_op.invalid);
        if (b) departure(1); else handback(1,0);
    }
    puts("PASS native scopes, cursor, cast, waits, vote parser, lease/socket changes and alternate skip gates");
    setup(0); start(1); key=1; assert(enter()); plan(0);
    assert(edge(111,4,8,2) && oso_op.skip); handback(1,1);
    first(0); assert(edge(1,14,4,0) && !ends && published==97);
    first(0); event(99); assert(oso_op.invalid && !ends);
    pages(0); event(99); event(104);
    field(112,0,0,5,99); a[112].st.ucMiscFlags=1;
    g_p_stIntelligence=&a[112].ai; g_ucNRule=1;
    oso_opening_killed(a+112,rx+179,&a[112].obj);
    assert(oso_op.invalid && !oso_op.retired && !ends);
    pages(0); handback(0,0);
    puts("PASS Helic: five E5 replies, acknowledgements, normal 99 / replay 75, E104, proxy and Ray handback");
    setup(1); assert(edge(14,5,6,1) && !starts && oso_opening_request(a+14,NULL,0,NULL,-1,NULL));
    setup(1); a[14].data.bytes[1547]=1; start(0);
    setup(1); start(1); key=1; assert(!enter() && !oso_skip_pressed);
    pages(1); departure(0);
    pages(1); g_p_stIntelligence=&a[15].ai; g_ucNRule=2;
    field(15,3,4,5,99);
    assert(!oso_opening_request(a+15,rx+65,1,boat,-1,boat));
    a[15].st.ucHitPointsMax=99;
    oso_opening_read(a+15,rx+16,&a[15].obj,99);
    a[15].st.ucHitPointsMax=0;
    assert(!oso_opening_request(a+15,rx+65,1,boat,-1,boat));
    key=1; assert(oso_opening_request(a+15,rx+65,1,boat,-1,boat));
    assert(edge(1,14,4,0) && !ends && published==97);
    puts("PASS Batam: 11 E5 replies, 20303->20304, disabled owned-key skip, E109 and #15 native departure gates");
    return 0;
}
