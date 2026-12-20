/* Standalone synthetic interpreter seams; no game code linked. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
enum { eDsgVarType_WayPoint=8,eDsgVarType_Float=7,eProc_ChangeMap=86,eCond_JustPressedBut=45,
       E_EM_ModeChangeLevel=2,OSO_WORLD_CELLS=45,C_AlwaysObjectType=65536 };
static void *oso_player_actor(unsigned);
static unsigned long oso_owner_id(unsigned);
static uint64_t oso_actor_generation(unsigned);
#include <tm_types.h>

static FILE *oso_trace;
static struct { int active; } oso_world_preview;
typedef struct { void *p_vDataPointer; } Entry,*SAI_tdxHandleToListEntry;
static unsigned words[45],lease,registered;
static struct Actor *global,*hero;
static const char *env(const char *v) { return !strcmp(v,"OSO_CAMPAIGN") ? "1" : g_stEngineStructure.szLevelName; }
#define getenv env
static int oso_world_required(void) { return registered; }
static int oso_world_cells(Entry **out,int departure)
{
    static Entry slots[45];
    assert(departure && g_stEngineStructure.eEngineMode==2);
    for (unsigned i=0;i<45;i++) { slots[i].p_vDataPointer=words+i; out[i]=slots+i; }
    return registered;
}
static int oso_clark_bit(unsigned key)
{
    assert(g_stEngineStructure.eEngineMode==1);
    return registered ? (words[(key-1)/32]>>((key-1)%32))&1u : -1;
}
static int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(g_stEngineStructure.eEngineMode==1 && index==34);
    *value=words[index];
    return registered;
}
static void bit(unsigned key) { words[(key-1)/32]^=1u<<((key-1)%32); }
static struct Actor *oso_credit_world(void) { return global; }
static unsigned oso_campaign_live(unsigned active) { assert(active); return live; }
static struct Actor *party[4];
static unsigned fresh,other_owner[4];
static uint64_t other_lease[4];
static float range[4];
static struct { struct Actor *actor,*target; unsigned spatial_only,reads; } oso_enemy;
static unsigned oso_fresh_clones(void) { return fresh; }
static void *oso_player_actor(unsigned seat) { return party[seat-1]; }
static unsigned long oso_owner_id(unsigned i) { return i ? other_owner[i] : owner; }
static uint64_t oso_actor_generation(unsigned seat) { return seat==1 ? lease : other_lease[seat-1]; }
#define MTH_C_InfinitPlus 1.e30f
static uint32_t waypoint[4];
static float fn_xDistanceBetweenPersoAndWP(struct Actor *h,void *wp)
{
    assert(wp==waypoint);
    for (unsigned i=1;i<4;i++) if (party[i]==h) return range[i];
    assert(0);
    return 0;
}
static int oso_campaign_page_vote(unsigned long t) { assert(t==97); ++calls; return approvals==live; }
static void oso_dispatch(const OsoRule *r)
{
    assert(!oso_cut && !published && !r->group && !r->destination[0] && !strcmp(r->event,"SCENE"));
    assert(r->actor==oso_movie_actor && r->to==4 && (r->from==3 || r->from==9));
    if (!denied) oso_cut=published=97;
}
static int space_state;
static unsigned oso_bound_key(void *entry) { return entry==actions+21 ? 32u : 0; }
static int oso_actor_key_state(int seat,unsigned key)
{
    assert(seat==4 && key==32);
    return space_state;
}
#include "oso_temple_movie.h"

static AI_tdstNodeInterpret init[26],gate[291],close_rule[54],poll[266],send[1094],skip[1032],receive[194],
                           rail[46],landing[139];
static Rule enter[4]={{0},{0},{0},{init}},wait={gate},done[6]={{close_rule}},play[6]={{0},{poll},{send}},
            alternate[5]={{0},{skip}},signal[2]={{receive}};
static char initial[4147],dest[16];
static const OsoTempleSite *p;
static struct Actor *ctrl,*body;
static unsigned via;

static void scalar(AI_tdstNodeInterpret *n,unsigned depth,unsigned kind,int value)
{
    n->ucDepth=depth;
    n->eType=kind;
    n->uParam.lValue=value;
}

static void ref(AI_tdstNodeInterpret *n,int id)
{
    n->eType=23;
    n->uParam.p_stEngObjValue=&a[id].obj;
}
static void number(struct Actor *x,unsigned index,unsigned at,int value)
{
    x->fields[index]=(AI_tdstDsgVarInfo){at,5};
    memcpy(x->data.bytes+at,&value,4);
}
static void edge(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={0};
    strcpy(r.level,p->map); r.actor=p->id; r.family=p->family; r.model=p->model;
    r.from=from; r.to=to;
    state(p->id,from,to,rule);
    assert(oso_tm_edge(ctrl,&r,9));
}
static void setup(unsigned site,unsigned from)
{
    assert(sizeof(void *)==4);
    oso_tm_reset();
    p=oso_temple_sites+site; via=from;
    memset(a,0,sizeof a); memset(words,0,sizeof words);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    gp_stDynamicWorld=&world; gp_stInactiveDynamicWorld=&inactive;
    oso_cut=published=oso_movie_actor=denied=guest=approvals=calls=0;
    oso_scene_destination=NULL;
    oso_world_preview.active=g_ucIsInMacro=ucIsInSchedule=0;
    live=15; lease=42; owner=23; registered=1;
    g_stEngineStructure.szLevelName=p->map;
    g_stEngineStructure.eEngineMode=1;
    g_stEngineStructure.stEngineTimer.ulTrameNumber=100;
    g_stEngineStructure.ucPreviousLevel=90;
    g_stEngineStructure.ucExitIdToQuitPrevLevel=1;
    actor(1,0,0,"Rayman",46,115,523); hero=a+1;
    memset(&oso_enemy,0,sizeof oso_enemy);
    memset(party,0,sizeof party);
    fresh=0; party[0]=hero;
    actor(3,2,2,"global",1,100,900); global=a+3;
    actor(p->id,p->family,p->model,p->thx,9,120,4147); ctrl=a+p->id;
    actor(p->proxy,p->pfamily,p->pmodel,p->dummy,2,p->fields,p->bytes); body=a+p->proxy;
    if (p->id==37) bit(1158);
    if (from==9) bit(1111);
    ctrl->c[0]=(AI_tdstComport){enter,4}; ctrl->c[1]=(AI_tdstComport){done,6};
    ctrl->c[from-1]=(AI_tdstComport){&wait,1}; ctrl->c[3]=(AI_tdstComport){play,6};
    ctrl->c[7]=(AI_tdstComport){alternate,5};
    body->c[p->receive-1]=(AI_tdstComport){signal,p->receive==1 ? 2 : 1};
#include <tm_nodes.inc>
    if (p->id==37 || p->id==111 || p->id==66) {
        AI_tdstNodeInterpret *g=gate+(via==9 ? 3 : 0);
        ref(g+10,1); ref(g+17,1); ref(g+23,1); ref(g+30,1);
    }
    if (p->id==37) {
        ref(rail+16,1); ref(landing+3,1); ref(landing+6,1);
        landing[4].eType=28; landing[4].uParam.pComport=hero->c+7;
    }
    ref(init+8,3); ref(close_rule+2,3); ref(close_rule+7,3); ref(close_rule+17,3);
    ref(poll+3,3); ref(poll+15,3);
    ref(gate+(via==3 ? 265 : 168),3); ref(gate+(via==3 ? 180 : 83),1);
    gate[via==3 ? 284 : 187].eType=28; gate[via==3 ? 284 : 187].uParam.pComport=ctrl->c+3;
    if (via==9) { gate[9].eType=14; gate[9].uId.hInputAction=actions+21; }
    for (unsigned i=8;i<=106;i+=98) {
        poll[i].eType=1; poll[i].uId.eCondId=45;
        poll[i+1].eType=14; poll[i+1].uId.hInputAction=actions+20;
    }
    strcpy(dest,p->destination);
    if (p->id==111) { ref(receive+102,1); ref(receive+104,1); }
    if (p->id==66) { ref(receive+141,1); ref(receive+143,1); }
    receive[p->change+1].eType=20; receive[p->change+1].uParam.szString=dest;
    number(body,p->slot,4*p->slot,p->id==111 ? 99 : 0);
    memcpy(waypoint,p->waypoint,sizeof waypoint);
    void *wp=waypoint;
    ctrl->fields[1]=(AI_tdstDsgVarInfo){88,8};
    memcpy(ctrl->data.bytes+88,&wp,4);
    link(p->id,3,96,1); link(p->id,4,100,p->proxy);
    ctrl->fields[5]=(AI_tdstDsgVarInfo){104,9};
    ctrl->fields[6]=(AI_tdstDsgVarInfo){108,7};
    memcpy(ctrl->data.bytes+108,&p->radius,4);
    ctrl->fields[11]=(AI_tdstDsgVarInfo){4144,0}; ctrl->data.bytes[4144]=1;
    ctrl->fields[12]=(AI_tdstDsgVarInfo){4143,0}; ctrl->data.bytes[4143]=1;
    ctrl->fields[14]=(AI_tdstDsgVarInfo){4141,2}; ctrl->data.bytes[4141]=(char)p->count;
    ctrl->fields[47]=(AI_tdstDsgVarInfo){4139,2};
    ctrl->fields[83]=(AI_tdstDsgVarInfo){4128,2};
    ctrl->fields[115]=(AI_tdstDsgVarInfo){4113,0}; ctrl->data.bytes[4113]=p->id==111;
    ctrl->fields[119]=(AI_tdstDsgVarInfo){4112,0};
    number(ctrl,49,2384,p->key); number(ctrl,96,2520,0);
    ctrl->fields[15]=(AI_tdstDsgVarInfo){120,23};
    ctrl->fields[48]=(AI_tdstDsgVarInfo){2356,23};
    tdstArray *track=(tdstArray *)(ctrl->data.bytes+120);
    track->eType=14; track->ucMaxSize=40;
    for (unsigned j=0;j<p->count;j++) track->d_ArrayElement[j].lValue=p->first+j;
    track=(tdstArray *)(ctrl->data.bytes+2356);
    track->eType=14; track->ucMaxSize=5; track->d_ArrayElement[0].lValue=20187;
    ctrl->mem.p_cDsgMemBufferInit=initial; memcpy(initial,ctrl->data.bytes,sizeof initial);
    edge(1,from,4);
    assert(!oso_cut && !published);
    g_ucNRule=1;
}
static void approach(float distance)
{
    oso_tm_range(ctrl,hero,waypoint,gate+(via==3 ? 6 : 7),distance);
}
static void activate(void)
{
    oso_tm_active(ctrl,gate+(via==3 ? 167 : 70),&body->obj);
    hero->st.ulCustomBits=0x12000;
    assert(!oso_cut);
}
static void start(unsigned site,unsigned from)
{
    setup(site,from); approach(1);
    if (via==9) assert(oso_tm_button(ctrl,actions+21,gate+10,1));
    activate(); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    edge(via,4,1);
    assert(oso_tm_prompt()==97 && oso_scene_destination==p->destination);
}
static void voted(unsigned second)
{
    g_ucNRule=2;
    if (second) bit(1188); else if (via!=9) bit(p->key);
    AI_tdstNodeInterpret *next=poll+(second ? 108 : 10);
    assert(!oso_tm_button(ctrl,actions+20,next,1));
    approvals=live;
    assert(!oso_tm_button(ctrl,actions+20,next+1,1));
    guest=1; assert(!oso_tm_button(ctrl,actions+20,next,1)); guest=0;
    assert(oso_tm_button(ctrl,actions+20,next,0));
    edge(4,8,2);
    assert(oso_tm.skip && oso_tm_prompt()==97);
}
static void sent(unsigned alt)
{
    ctrl->data.bytes[4128]=(char)(alt ? 0 : p->count-1);
    g_ucNRule=alt ? 2 : 3;
    oso_tm_event(ctrl,alt ? skip+20 : send+48,99);
    number(ctrl,96,2520,99);
    body->st.ucHitPointsMax=99;
    oso_tm_max(ctrl,alt ? skip+785 : send+813,&body->obj,99,0);
}
static void cleanup(unsigned alt)
{
    oso_tm_event(ctrl,alt ? skip+20 : send+35,104);
    number(ctrl,96,2520,104); hero->st.ulCustomBits=0;
    edge(alt ? 8 : 4,2,alt ? 2 : 3);
    OsoRule r={0}; strcpy(r.level,p->map); r.actor=1; r.reflex=1; r.from=14; r.to=4;
    assert(oso_tm_edge(hero,&r,16) && oso_tm_prompt()==97);
}
static void read_signal(void)
{
    state(p->proxy,p->id==66 ? 2 : 1,p->receive,1);
    oso_tm_max(body,receive+4,&body->obj,99,1);
    number(body,p->slot,4*p->slot,99);
    body->st.ucHitPointsMax=0;
    oso_tm_max(body,receive+12,&body->obj,0,0);
}
static void received(void)
{
    read_signal();
    if (p->id==111) oso_tm_pair(body,receive+108);
}
static int request(void) { return oso_tm_request(body,receive+p->change+2,1,dest,dest); }
static void accept(void)
{
    assert(request() && !request());
    g_stEngineStructure.eEngineMode=2;
    g_stEngineStructure.szNextLevelName=dest;
    oso_tm_return(body);
    assert(oso_tm_departure(dest,0) && !oso_tm_departure(dest,1) && !oso_tm_departure("Other",0));
    assert(oso_tm_prompt()==97);
    oso_trace=stdout; oso_tm_trace(128);
}

static void add_guest4(void)
{
    actor(5,0,0,"guest",46,115,523);
    party[3]=a+5; party[3]->st.otObjectPersonalType=C_AlwaysObjectType+11;
    party[3]->st.ucMiscFlags|=GAM_C_Always;
    party[3]->st.ucHitPoints=party[3]->st.ucHitPointsMax=12;
    party[3]->script.p_stComport=hero->c; /* shared Rayman behavior table */
    other_owner[3]=77; other_lease[3]=UINT64_C(0x100000077);
    range[3]=9.5f; live=8;
}
static void guest4(void) { setup(0,3); add_guest4(); }

#include "test_umber.inc"

static void test_axel(void)
{
    void *literal;
    static Rule movement[3]={{NULL},{rail},{NULL}},stop={landing};
    guest4();
    literal=&hero->obj;
    assert(oso_tm_range(ctrl,hero,waypoint,gate+6,45)==9.5f);
    assert(oso_axel_ref(ctrl,gate+10,literal)==&party[3]->obj);
    assert(oso_axel_ref(ctrl,gate+30,literal)==&party[3]->obj);
    assert(oso_axel_ref(ctrl,gate+17,literal)==literal &&
           oso_axel_ref(ctrl,gate+23,literal)==literal && oso_axel_ref(ctrl,gate+180,literal)==literal);
    activate(); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    edge(3,4,1);
    assert(oso_tm_prompt()==97 && oso_tm.ray==hero && oso_tm.visitor==party[3]);
    live=10; /* Another seat may join after the native lock. */
    actor(2,0,0,"guest2",46,115,523); party[1]=a+2;
    other_owner[1]=78; other_lease[1]=UINT64_C(0x200000077);
    party[3]=NULL; live=2; /* visitor then disconnects during playback */
    sent(0); cleanup(0); received(); accept();

    for (int i=0;i<8;i++) {
        guest4();
        if (i==0) fresh=8;
        if (i==1) range[3]=10;
        if (i==2) other_owner[3]=0;
        if (i==3) other_lease[3]=0;
        if (i==4) bit(1158);
        if (i==5) gate[11].uParam.lValue++;
        if (i<4) assert(oso_tm_range(ctrl,hero,waypoint,gate+6,1)>=10);
        else approach(45);
        if (i<6) assert(oso_tm.phase==TM_WAIT);
        activate();
        if (i==6) other_lease[3]+=UINT64_C(0x100000000);
        if (i==7) live=2;
        edge(3,4,1);
        assert(!oso_cut && !request());
    }
    guest4();
    live=9;
    assert(oso_tm_range(ctrl,hero,waypoint,gate+6,2)==2 && oso_tm.visitor==hero);
    assert(oso_tm_range(ctrl,hero,waypoint,gate+6,25)==9.5f && oso_tm.visitor==party[3]);
    guest4();
    party[0]=NULL; owner=lease=0; /* vacant template is only a cast member */
    assert(oso_tm_range(ctrl,hero,waypoint,gate+6,1)==9.5f);
    activate(); edge(3,4,1);
    assert(oso_tm_prompt()==97 && oso_tm.ray==hero && oso_tm.visitor==party[3]);
    live=0;
    sent(0); received(); assert(!request());
    guest4();
    actor(23,13,16,"STN_ouodeugwod",9,16,80);
    bit(1158);
    a[23].c[2]=(AI_tdstComport){movement,3};
    a[23].c[8]=(AI_tdstComport){&stop,1};
    oso_enemy.actor=a+23; oso_enemy.spatial_only=1; oso_enemy.target=party[3];
    for (unsigned from=4;from<=8;from+=4) {
        state(23,from,3,2);
        assert(oso_axel_origin(a+23,rail+11,hero)==party[3]);
        assert(oso_axel_origin(a+23,rail+17,hero)==party[3]);
        assert(oso_axel_origin(a+23,rail+10,hero)==hero);
        fresh=8; assert(oso_axel_origin(a+23,rail+11,hero)==hero); fresh=0;
        bit(1158); assert(oso_axel_origin(a+23,rail+11,hero)==hero); bit(1158);
    }
    state(23,3,9,1);
    assert(oso_axel_ref(a+23,landing+3,literal)==&party[3]->obj);
    assert(oso_axel_ref(a+23,landing+6,literal)==&party[3]->obj);
    landing[4].uParam.pComport=hero->c+6;
    assert(oso_axel_ref(a+23,landing+6,literal)==literal);
    landing[4].uParam.pComport=hero->c+7;
    assert(oso_axel_ref(a+23,landing+99,literal)==literal);
    live=9;
    assert(oso_axel_ref(a+23,landing+3,literal)==literal);
}

/* Helic_20 #66: the visitor can differ from the cinematic cast. */
static void helic_runner(unsigned seat,float distance)
{
    unsigned i=seat-1;
    int id=5+(int)i;
    actor(id,0,0,"runner",46,115,523);
    party[i]=a+id;
    party[i]->st.otObjectPersonalType=C_AlwaysObjectType+id;
    party[i]->st.ucMiscFlags|=GAM_C_Always;
    party[i]->st.ucHitPoints=party[i]->st.ucHitPointsMax=12;
    party[i]->script.p_stComport=hero->c;
    other_owner[i]=70+i;
    other_lease[i]=UINT64_C(0x100000070)+i;
    range[i]=distance;
    live|=1u<<i;
}

static void helic_room(unsigned seat,int vacant)
{
    setup(2,3);
    live=0;
    hero->st.ucHitPointsMax=12;
    hero->st.ucHitPoints=0;
    if (vacant) { party[0]=NULL; owner=lease=0; }
    helic_runner(seat,8.75f);
}

static void test_helic(void)
{
    unsigned i,seat;
    for (seat=2;seat<=4;seat++) for (int vacant=0;vacant<=1;vacant++) {
        helic_room(seat,vacant);
        void *literal=&hero->obj,*runner=&party[seat-1]->obj;
        assert(oso_tm_range(ctrl,hero,waypoint,gate+6,vacant ? 1.f : 40.f)==8.75f);
        assert(oso_tm.phase==TM_NEAR && oso_tm.seat==seat && oso_tm.ray==hero);
        assert(oso_axel_ref(ctrl,gate+10,literal)==runner && oso_axel_ref(ctrl,gate+30,literal)==runner);
        for (i=0;i<285;i++) if (i!=10 && i!=30)
            assert(oso_axel_ref(ctrl,gate+i,literal)==literal);
        activate(); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        edge(3,4,1);
        assert(oso_tm_prompt()==97 && oso_tm.visitor==party[seat-1]);
        if (vacant) voted(1);
        sent(vacant); cleanup(vacant); received();
        assert(oso_axel_ref(body,receive+143,literal)==literal);
        assert(!strcmp(dest,"helic_30"));
        accept();
    }

    helic_room(4,0); live|=1; hero->st.ucHitPoints=12;
    helic_runner(2,4); helic_runner(3,4);
    approach(8); assert(oso_tm.visitor==hero);
    approach(9); assert(oso_tm.visitor==party[1]);
    range[2]=3; approach(40); assert(oso_tm.visitor==party[2]);
    activate(); edge(3,4,1);
    live=2; party[2]=NULL; /* cast continues after visitor leaves */
    sent(0); received(); accept();

    for (i=0;i<15;i++) {
        helic_room(4,1);
        if (i==0) range[3]=9;
        if (i==1) fresh=8;
        if (i==2) other_owner[3]=0;
        if (i==3) other_lease[3]=0;
        if (i==4) party[3]->st.ulCustomBits=0x10000;
        if (i==5) party[3]->st.ucHitPointsMax=0;
        if (i==6) gate[11].uParam.lValue++;
        if (i==7) bit(1114);
        if (i==8) waypoint[0]^=1;
        if (i==9) g_ucIsInMacro=1;
        if (i==10) ref(gate+30,3);
        if (i<6) assert(oso_tm_range(ctrl,hero,waypoint,gate+6,1)>=9);
        else approach(40);
        if (i<=10) assert(oso_tm.phase==TM_WAIT);
        else assert(oso_tm.phase==TM_NEAR);
        if (i==11) other_lease[3]+=UINT64_C(0x100000000);
        if (i==12) other_owner[3]++;
        if (i==13) ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        if (i==14) { live=0; helic_runner(2,1); }
        assert(oso_axel_ref(ctrl,gate+10,&hero->obj)==&hero->obj);
        activate(); edge(3,4,1);
        assert(!oso_cut && !request());
    }
    start(2,3); sent(0);
    state(68,1,1,1); /* old fixture supplied this impossible predecessor */
    oso_tm_max(body,receive+4,&body->obj,99,1);
    assert(oso_tm.phase==TM_INVALID && !request());
    puts("PASS Helic_20 guest entry, fixed cast, normal/skip, proxy history and vetoes");
}

int main(void)
{
    test_helic();
    if (test_umber()) return 1;
    test_axel();
    for (unsigned i=0;i<3;i++) {
        setup(i,3); assert(!request());
        assert(!oso_tm_departure(dest,1));
        assert(oso_tm_request(global,NULL,1,"mapmonde","mapmonde"));
        if (p->id==111) assert(oso_tm_request(global,NULL,1,"plum_10$02","plum_10$02"));
        approach(p->radius); activate(); edge(3,4,1); assert(!oso_cut);
        setup(i,3); oso_tm_range(ctrl,body,waypoint,gate+6,1); activate(); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); lease++; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); g_stEngineStructure.stEngineTimer.ulTrameNumber+=2;
        edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); owner++; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); bit(p->mask); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); denied=1; edge(3,4,1); assert(!oso_cut && !oso_movie_actor);
        setup(i,3); approach(1); activate(); hero->st.ulCustomBits=0; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); guest=1; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); ref(poll+15,1); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); ref(init+8,1); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); ref(close_rule+17,1); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); global->obj.h_StandardGame=&hero->st;
        edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); oso_world_preview.active=1; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); link(p->id,4,100,1); edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); waypoint[1]^=1; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); ctrl->data.bytes[128]^=1; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); registered=0; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); global=a+1; edge(3,4,1); assert(!oso_cut);
        setup(i,3); approach(1); activate(); live=2; edge(3,4,1); assert(!oso_cut);
        start(i,3); edge(4,8,2); sent(1); received(); assert(!request());
        start(i,3); g_ucNRule=3; oso_tm_event(ctrl,send+48,99); assert(oso_tm.phase==TM_INVALID);
        start(i,3); g_ucNRule=3; oso_tm_event(ctrl,send+48,1499);
        number(ctrl,96,2520,99); body->st.ucHitPointsMax=99;
        oso_tm_max(ctrl,send+813,&body->obj,99,0); received(); assert(!request());
        start(i,3); sent(0); oso_tm_max(global,NULL,&body->obj,99,0); received(); assert(!request());
        start(i,3); sent(0); state(p->proxy,p->id==66 ? 2 : 1,p->receive,1);
        oso_tm_max(body,receive+3,&body->obj,99,1); assert(oso_tm.phase==TM_INVALID);
        start(i,3); sent(0); assert(oso_tm.phase==TM_SENT);
        state(p->proxy,p->id==66 ? 2 : 1,p->receive,1); assert(!request());
        start(i,3); sent(0); g_stEngineStructure.stEngineTimer.ulTrameNumber+=2; received(); assert(!request());
        start(i,3); sent(0); received(); gp_stInactiveDynamicWorld=&world; assert(!request());
        start(i,3); sent(0); received(); published++; assert(!request());
        start(i,3); sent(0); received(); body->hFatherDyn=&inactive; assert(!request());
        start(i,3); sent(0); received(); assert(!oso_tm_request(body,receive+p->change+1,1,dest,dest));
        assert(!oso_tm_request(body,receive+p->change+2,0,dest,dest));
        assert(!oso_tm_request(body,receive+p->change+2,1,p->destination,p->destination));
        assert(!oso_tm_request(global,receive+p->change+2,1,dest,dest));
        assert(!oso_tm_request(body,receive+p->change+2,1,dest,"other"));
        assert(request()); oso_tm_return(body); assert(!oso_tm_departure(dest,0));
        start(i,3); sent(0); received(); assert(request());
        g_stEngineStructure.eEngineMode=2; g_stEngineStructure.szNextLevelName="other";
        oso_tm_return(body); assert(!oso_tm_departure(dest,0));
        start(i,3); sent(0); received(); accept(); bit(p->mask); assert(!oso_tm_departure(dest,0));
        start(i,3); voted(1); sent(1); cleanup(1); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        received(); accept(); oso_tm_reset(); assert(!oso_tm_prompt() && !oso_tm_departure(dest,0));
    }
    setup(0,3); bit(1158); approach(1); activate(); edge(3,4,1); assert(!oso_cut);
    start(0,3); g_ucNRule=2; approvals=live; assert(!oso_tm_button(ctrl,actions+20,poll+10,1));
    sent(0); cleanup(0); read_signal(); accept(); bit(1158); assert(!oso_tm_departure(dest,0));
    setup(1,9); approach(1); activate(); edge(9,4,1); assert(!oso_cut);
    setup(1,9); approach(1); assert(!oso_tm_button(ctrl,actions+21,gate+10,0));
    activate(); edge(9,4,1); assert(!oso_cut);
    setup(1,9); approach(1); assert(oso_tm_button(ctrl,actions+21,gate+10,1));
    activate(); bit(1111); edge(9,4,1); assert(!oso_cut);
    start(1,9); voted(0); sent(1); read_signal();
    assert(!request()); oso_tm_pair(body,receive+108);
    g_stEngineStructure.ucPreviousLevel=89; assert(!request()); g_stEngineStructure.ucPreviousLevel=90;
    accept();
    puts("PASS native waypoint -> held movie -> proxy signal -> accepted temple departure");
    return 0;
}
