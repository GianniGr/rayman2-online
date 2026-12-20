/* Synthetic interpreter callbacks, typed DSG readers and real campaign vote
 * parser. Built by vulca_movie_fixture.py without the game. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum { eDsgVarType_WayPoint=8,eDsgVarType_Float=7,eDsgVarType_PersoArray=18,
       eCond_JustPressedBut=45,E_EM_ModePlaying=1 };
#include <vm_types.h>
#include "oso_driver_binding.h"

static struct { int active; } oso_world_preview;
static unsigned long GAM_g_ulAccumulatedTime,owners[4]={1,2,3,4};
static unsigned starts,ends,lease,reflex,seen,alternate;
static struct Actor *controller,*hero,*proxy;
static struct Actor *oso_credit_world(void) { return a+3; }
enum { C_AlwaysObjectType=65536 };
#define MTH_C_InfinitPlus 1.e30f
static float distances[4];
static unsigned fresh,dead,stopped;
static void *terminal;
static unsigned long sockets[4];
static uint64_t generations[4];
static unsigned oso_active_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned oso_combat_roster(void) { return live; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned oso_hero_terminal(void *actor) { return actor==terminal; }
static int oso_life_stopped(void *actor) { return actor==hero && stopped; }
static unsigned long oso_owner_id(unsigned i) { return owners[i]; }
static void *oso_player_actor(unsigned seat)
{
    return live&(1u<<(seat-1)) ? (seat==1 ? hero : a+80+seat) : NULL;
}
static uint64_t oso_actor_generation(unsigned seat)
{
    return oso_player_actor(seat) ? (seat==1 ? lease : generations[seat-1]) : 0;
}
static uint32_t wp[2][4];
float fn_xDistanceBetweenPersoAndWP(HIE_tdstSuperObject *so,void *point)
{
    assert(point==wp[controller==a+70]);
    for (unsigned seat=2;seat<=4;seat++)
        if (so==oso_player_actor(seat)) return distances[seat-1];
    assert(0);
    return -1;
}
FILE *oso_open_driver_snapshot(void)
{
    FILE *f=fopen("drivers.test","w+b");
    assert(f);
    fprintf(f,"%u %lu %lu %lu %lu",live,owners[0],owners[1],owners[2],owners[3]);
    for (unsigned i=0;i<4;i++) fprintf(f," %lu",(live&(1u<<i)) ? sockets[i] : 0ul);
    rewind(f);
    return f;
}
#include <vm_party.h>
static unsigned oso_campaign_survivors(void) { return oso_campaign_live(0); }
static int oso_reflex(void *o,unsigned ordinal) { return o==hero && reflex==ordinal; }
static int oso_clark_bit(unsigned key)
{
    assert(key==1188 || key==1119 || key==1118);
    return key==1188 ? alternate : seen;
}
static void oso_dispatch(const OsoRule *r);
int oso_campaign_page_vote(unsigned long);
#include "oso_vulca_movie.h"
static const OsoVulcaSite *p;
static void oso_dispatch(const OsoRule *r)
{
    assert(!r->group && !r->destination[0] && oso_movie_actor==p->id);
    if (!strcmp(r->event,"SCENE")) {
        assert(!published && !oso_cut && r->actor==p->id && r->from==3 && r->to==4);
        if (!denied) oso_cut=published=97+starts++;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && published==oso_cut && published &&
               r->actor==1 && r->reflex && r->from==14);
        oso_cut=published=0;
        ++ends;
    }
}
static int oso_campaign_enabled(void) { return !guest; }
static unsigned long oso_tutorial_scene(void) { return oso_vulca_prompt(); }
static unsigned long oso_rescue_prompt(void) { return oso_vulca_prompt(); }
static FILE *oso_open(const char *file,const char *mode) { return fopen(file+1,mode); }
#include <vm_votes.h>

static AI_tdstNodeInterpret gate[291],normal[1100],skip[1040],poll[266];
static Rule wait={gate},play[6]={{0},{poll},{normal}},fast[5]={{0},{skip}};
static char initial[2][4147];
#define FRAME g_stEngineStructure.stEngineTimer.ulTrameNumber

static void scalar(AI_tdstNodeInterpret *n,unsigned depth,unsigned kind,int value)
{
    n->ucDepth=depth; n->eType=kind; n->uParam.lValue=value;
}
static void ref(AI_tdstNodeInterpret *n,int id)
{
    n->eType=23; n->uParam.p_stEngObjValue=&a[id].obj;
}
static void number(struct Actor *x,unsigned i,unsigned at,int value)
{
    x->fields[i]=(AI_tdstDsgVarInfo){at,5};
    memcpy(x->data.bytes+at,&value,4);
}
static int edge(int id,unsigned from,unsigned to,unsigned rule,int channel)
{
    struct Actor *x=a+id;
    OsoRule r={"Vulca_20","","",id,x->st.otObjectFamilyType,x->st.otObjectModelType,
               channel,from,to,0};
    if (!channel) state(id,from,to,rule);
    else reflex=to;
    return oso_vulca_edge(x,&r,channel ? 16 : x->script.ulNbComport);
}
static void select_site(unsigned index)
{
    p=oso_vulca_sites+index; controller=a+p->id; proxy=a+p->proxy;
    gate[284].eType=28; gate[284].uParam.pComport=controller->c+3;
    g_p_stIntelligence=&controller->ai; g_ucNRule=1;
}
static tdstArray *array(struct Actor *x,unsigned i,unsigned at,unsigned length)
{
    tdstArray *t=(tdstArray *)(x->data.bytes+at);
    x->fields[i]=(AI_tdstDsgVarInfo){at,length==20 ? 18 : 23};
    t->eType=length==20 ? 9 : 14; t->ucMaxSize=(unsigned char)length;
    return t;
}
static void setup(unsigned site)
{
    assert(sizeof(void *)==4);
    oso_vulca_reset();
    starts=ends=guest=denied=seen=alternate=oso_movie_actor=oso_cut=published=0;
    live=15; lease=42; reflex=4; fresh=dead=stopped=0; terminal=NULL;
    memset(a,0,sizeof a);
    world.hFirstElementDyn=inactive.hFirstElementDyn=NULL;
    g_stEngineStructure.szLevelName="Vulca_20";
    FRAME=100;
    actor(1,0,0,"Rayman",46,115,523); hero=a+1;
    for (int i=0;i<4;i++) {
        struct Actor *x=oso_player_actor(i+1);
        if (i) {
            actor(81+i,0,0,"clone",46,115,523);
            x->st.ucMiscFlags|=GAM_C_Always;
            x->st.otObjectPersonalType=C_AlwaysObjectType+i;
        }
        x->st.ucHitPoints=x->st.ucHitPointsMax=5;
        x->hGlobalMatrix=x;
        distances[i]=1000.f;
        owners[i]=sockets[i]=i+1;
        generations[i]=42+i;
    }
    actor(3,2,2,"global",1,100,900);
    actor(63,21,26,"MOM_JanoC_Vulca12",2,15,60);
    actor(65,19,24,"MOM_OLD_THX2",9,120,4147);
    actor(66,19,27,"MOM_THX_BlaBla",3,15,1026);
    actor(72,22,29,"OLD_CamAnim_THX_Glisse",2,5,14);
    number(hero,8,28,0);
    array(a+66,0,0,40)->d_ArrayElement[0].lValue=129;
#include <vm_nodes.inc>
    ref(gate+10,1); ref(gate+17,1); ref(gate+23,1); ref(gate+30,1);
    ref(gate+180,1); ref(gate+265,3); ref(poll+3,3); ref(poll+15,3);
    for (unsigned j=8;j<=106;j+=98) {
        poll[j+1].eType=14; poll[j+1].uId.hInputAction=actions+20;
    }
    for (unsigned i=0;i<2;i++) {
        select_site(i);
        actor(p->id,19,24,p->name,9,120,4147);
        actor(p->proxy,20,25,p->dummy,2,6,40);
        controller->c[2]=(AI_tdstComport){&wait,1};
        controller->c[3]=(AI_tdstComport){play,6};
        controller->c[7]=(AI_tdstComport){fast,5};
        controller->mem.p_cDsgMemBufferInit=initial[i];
        char *data=controller->data.bytes;
        tdstArray *partners=array(controller,0,0,20);
        void *cast[3]={i ? NULL : proxy,i ? NULL : a+63,i ? a+72 : NULL};
        memcpy(partners->d_ArrayElement,cast,sizeof cast);
        void *point=wp[i];
        memcpy(point,p->waypoint,sizeof p->waypoint);
        controller->fields[1]=(AI_tdstDsgVarInfo){88,8};
        memcpy(data+88,&point,4);
        link(p->id,3,96,1); link(p->id,4,100,p->proxy);
        controller->fields[5]=(AI_tdstDsgVarInfo){104,9};
        if (!i) link(61,5,104,66);
        controller->fields[6]=(AI_tdstDsgVarInfo){108,7};
        memcpy(data+108,&p->radius,4);
        controller->fields[11]=(AI_tdstDsgVarInfo){4144,0}; data[4144]=1;
        controller->fields[12]=(AI_tdstDsgVarInfo){4143,0}; data[4143]=1;
        controller->fields[14]=(AI_tdstDsgVarInfo){4141,2}; data[4141]=(char)p->plans;
        controller->fields[47]=(AI_tdstDsgVarInfo){4139,2};
        controller->fields[83]=(AI_tdstDsgVarInfo){4128,2};
        controller->fields[115]=(AI_tdstDsgVarInfo){4113,0};
        controller->fields[119]=(AI_tdstDsgVarInfo){4112,0};
        number(controller,49,2384,p->key); number(controller,93,2512,2000);
        number(controller,96,2520,0); number(controller,110,2608,0);
        tdstArray *t=array(controller,15,120,40);
        for (unsigned j=0;j<p->plans;j++) t->d_ArrayElement[j].lValue=p->first+j;
        array(controller,48,2356,5)->d_ArrayElement[0].lValue=p->first+p->plans;
        memcpy(initial[i],data,4147);
        assert(edge(p->id,1,3,4,0));
    }
    select_site(site);
    assert(!starts && !ends && !oso_vulca_prompt());
}
static float approach(float distance)
{
#ifdef VM_BEFORE
    oso_vulca_range(controller,hero,wp[p->id==70],gate+6,distance);
    return distance;
#else
    return oso_vulca_range(controller,hero,wp[p->id==70],gate+6,distance);
#endif
}
static void activate(void)
{
    oso_vulca_active(controller,gate+167,&proxy->obj);
    hero->st.ulCustomBits=0x12000;
    ++FRAME;
}
static void start(void)
{
    approach(1); activate();
    assert(edge(p->id,3,4,1,0) && oso_vulca_prompt()==96+starts && !oso_scene_destination);
    oso_skip_scene=published; oso_last_campaign_tick=oso_skip_first=101;
    oso_track_audience(1);
}
static void vote(const char *text)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fputs(text,f)>=0 && !fclose(f));
}
static int button(unsigned at)
{
    g_ucNRule=2;
    return oso_vulca_button(controller,actions+20,poll+at,1);
}
static void voted(unsigned second)
{
    unsigned at=second ? 108 : 10;
    vote("101 97 Vulca_20 15 1 2 3 4\n");
    alternate=second; GAM_g_ulAccumulatedTime=2999;
    assert(!button(at) && !oso_skip_pressed);
    GAM_g_ulAccumulatedTime=3000;
    seen=!second;
    guest=1; assert(!button(at)); guest=0;
    assert(!button(at+1) && !button(second ? 10 : 108));
    vote("101 96 Vulca_20 15 1 2 3 4\n"); assert(!button(at));
    vote("101 97 Vulca_20 7 1 2 3 4\n"); assert(!button(at));
    vote("101 97 Vulca_20 15 1 9 3 4\n"); assert(!button(at));
    vote("101 97 Vulca_20 15 1 2 3 4\n"); assert(button(at));
    owners[1]=8; oso_track_audience(0); assert(!button(at));
    owners[1]=2; oso_track_audience(0); assert(!button(at));
    oso_last_campaign_tick=++FRAME;
    vote("102 97 Vulca_20 15 1 2 3 4\n"); assert(button(at));
    assert(oso_vulca_live->playing==4 && edge(p->id,4,8,2,0));
    assert(!ends && !button(at) && oso_vulca_prompt()==97 && oso_vulca_live->playing==8);
}
static void sent(unsigned via,unsigned signal)
{
    g_ucNRule=via==4 ? 3 : 2;
    controller->data.bytes[4128]=(char)(via==4 ? p->plans-1 : 0);
    oso_vulca_event(controller,via==4 ? normal+35 : skip+20,signal);
    number(controller,96,2520,signal);
    proxy->st.ucHitPointsMax=(unsigned char)signal;
    oso_vulca_signal(controller,via==4 ? normal+813 : skip+785,&proxy->obj,signal);
}
static void cleanup(unsigned via)
{
    ++FRAME;
    if (p->id==61) proxy->st.ucMiscFlags=43; /* historical E99 retirement */
    oso_vulca_event(controller,via==4 ? normal+48 : skip+20,104);
    number(controller,96,2520,104); number(controller,110,2608,1);
    assert(!edge(1,2,10,1,0) && !edge(1,4,14,1,1));
    hero->st.ulCustomBits=0;
    assert(edge(p->id,via,2,via==4 ? 3 : 2,0));
    assert(oso_cut && oso_cut==published && oso_movie_actor==p->id);
}
static void release(unsigned i,unsigned r)
{
    assert(!edge(1,10,i,1,0));
    assert(edge(1,14,r,1,1));
}
/* The old observer sees neither a guest crossing nor a native template
 * crossing while P1 is vacant. Evaluate C6 before feeding P84/I4. */
static void crossing(unsigned site)
{
    setup(site); live=10; owners[0]=owners[2]=0; distances[3]=p->radius-1;
    float result=approach(p->radius+10);
    assert(!starts && !published && !seen && !cell);
#ifdef VM_BEFORE
    assert(result>=p->radius);
    result=approach(1);
    assert(result<p->radius);
    activate(); edge(p->id,3,4,1,0);
    assert(!starts && !button(10));
    printf("BEFORE #%ld guest inside ignored; parked template crosses without SCENE\n",p->id);
#else
    assert(result==distances[3]);
    assert(oso_vulca_ref(controller,gate+10,&hero->obj)==&a[84].obj);
    for (int j=0;j<285;j++) if (j!=10 && j!=30)
        assert(oso_vulca_ref(controller,gate+j,&hero->obj)==&hero->obj);
    assert(oso_vulca_ref(a+65,gate+10,&hero->obj)==&hero->obj && !starts);
    activate(); assert(!starts);
    assert(edge(p->id,3,4,1,0) && oso_vulca_prompt()==97);
    sent(4,p->signal); cleanup(4); release(2,4);
    assert(ends==1 && !published && !seen && !cell);
    printf("AFTER #%ld P4 F17/C78 -> native P84/I4, E%u/E104 -> I2/R4\n",p->id,p->signal);
#endif
}

#ifndef VM_BEFORE
static void guest_setup(unsigned site,unsigned seat)
{
    setup(site); live=1u<<(seat-1);
    for (unsigned i=0;i<4;i++) if (i!=seat-1) owners[i]=0;
    distances[seat-1]=p->radius-.25f;
}
static void guest_gate(unsigned seat)
{
    assert(approach(0)==distances[seat-1]);
    assert(oso_vulca_ref(controller,gate+10,&hero->obj)==&a[80+seat].obj);
    activate();
    assert(!starts && !published);
}
static void party(unsigned site)
{
    guest_setup(site,4);
    assert(approach(100)<p->radius);
    assert(oso_vulca_ref(controller,gate+10,&hero->obj)==&a[84].obj);
    assert(oso_vulca_ref(controller,gate+30,&hero->obj)==&a[84].obj);
    activate(); edge(p->id,3,4,1,0); assert(!starts); /* impossible mixed arms */
    guest_setup(site,4); guest_gate(4); edge(p->id,3,4,1,0);
    sent(4,p->signal); cleanup(4);
    state(1,10,2,1); /* table values alone cannot substitute for an edge */
    assert(edge(1,14,4,1,1) && !ends);
    guest_setup(site,4); guest_gate(4); edge(p->id,3,4,1,0);
    sent(4,p->signal); cleanup(4);
    edge(1,10,39,1,0); ++FRAME;
    assert(edge(1,14,15,1,1) && !ends);
    for (unsigned seat=2;seat<=4;seat++) {
        unsigned i=seat-1;
        guest_setup(site,seat); distances[i]=p->radius;
        assert(approach(0)>=p->radius && !starts);
        guest_setup(site,seat); fresh=live; assert(approach(0)>=p->radius);
        guest_setup(site,seat); dead=live; assert(approach(0)>=p->radius);
        guest_setup(site,seat); stopped=1; assert(approach(0)>=p->radius);
        guest_setup(site,seat); terminal=a+80+seat; assert(approach(0)>=p->radius);
        guest_setup(site,seat); a[80+seat].st.ucHitPoints=0; assert(approach(0)>=p->radius);
        guest_setup(site,seat); a[80+seat].st.ulCustomBits=0x2000; assert(approach(0)>=p->radius);
        guest_setup(site,seat); sockets[i]=0; assert(approach(0)>=p->radius);
        guest_setup(site,seat); gate[11].uParam.lValue=27; assert(approach(0)>=p->radius);
        guest_setup(site,seat); gate[169].uParam.lValue=17; assert(approach(0)>=p->radius);
        guest_setup(site,seat); guest=1; assert(approach(123)==123); guest=0;
        guest_setup(site,seat); assert(approach(100)<p->radius); activate();
        edge(p->id,3,4,1,0); assert(!starts); /* C78 missing */
        guest_setup(site,seat); guest_gate(seat); generations[i]++;
        edge(p->id,3,4,1,0); assert(!starts);
        guest_setup(site,seat); guest_gate(seat); sockets[i]+=10;
        edge(p->id,3,4,1,0); assert(!starts);
        guest_setup(site,seat); guest_gate(seat); owners[i]=sockets[i]=10;
        edge(p->id,3,4,1,0); assert(!starts);
        guest_setup(site,seat); guest_gate(seat); live=0;
        edge(p->id,3,4,1,0); assert(!starts);
        guest_setup(site,seat); guest_gate(seat); dead=live;
        edge(p->id,3,4,1,0); assert(!starts);
        guest_setup(site,seat); guest_gate(seat);
        assert(edge(p->id,3,4,1,0) && oso_vulca_prompt()==97);
        sent(4,p->signal); cleanup(4); release(39,15);
        assert(ends==1 && !oso_cut && !published && !cell);
    }
    setup(site); distances[1]=.5f;
    assert(approach(1)==1 && oso_vulca_ref(controller,gate+10,&hero->obj)==&hero->obj);
    setup(site); distances[1]=2; distances[3]=1;
    assert(approach(100)==1 && oso_vulca_ref(controller,gate+10,&hero->obj)==&a[84].obj);
    for (unsigned second=0;second<2;second++) {
        unsigned at=second ? 108 : 10;
        guest_setup(site,2);
        live=10; owners[0]=1; owners[3]=4; /* held P1 has no body or vote */
        guest_gate(2);
        assert(edge(p->id,3,4,1,0) && oso_vulca_prompt()==97);
        oso_skip_scene=published; oso_last_campaign_tick=oso_skip_first=101;
        oso_track_audience(1);
        alternate=second; GAM_g_ulAccumulatedTime=2999;
        vote("101 97 Vulca_20 10 1 2 0 4\n");
        assert(!button(at) && !oso_skip_pressed); /* unseen or too early */
        seen=!second; GAM_g_ulAccumulatedTime=3000;
        vote("101 97 Vulca_20 2 1 2 0 4\n"); assert(!button(at));
        vote("101 97 Vulca_20 10 1 2 0 4\n");
        live=8; owners[1]=0; oso_track_audience(0); /* visitor left, P4 remains */
        assert(!button(at) && !oso_skip_pressed && oso_vulca_prompt()==97);
        oso_last_campaign_tick=++FRAME;
        vote("102 97 Vulca_20 8 1 0 0 4\n");
        assert(!button(second ? 10 : 108) && button(at) && !ends);
        assert(edge(p->id,4,8,2,0) && oso_vulca_live->playing==8 && !ends);
        sent(8,p->signal); assert(!ends);
        if (site) {
            oso_vulca_event(controller,skip+20,2100);
            assert(oso_vulca_live->phase==VM_SENT && !ends);
        }
        cleanup(8); assert(!ends);
        release(2,4); assert(ends==1 && !published && !cell);
    }
}
#endif
int main(void)
{
    for (unsigned i=0;i<2;i++) {
        crossing(i);
#ifndef VM_BEFORE
        party(i);
#endif
        setup(i); approach(p->radius); activate(); edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); edge(p->id,3,4,1,0); assert(!starts);
        setup(i); live=14; approach(1); activate(); edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); ++lease; edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); ++owners[0]; edge(p->id,3,4,1,0); assert(!starts); --owners[0];
        setup(i); approach(1); activate(); oso_world_preview.active=1;
        edge(p->id,3,4,1,0); assert(!starts); oso_world_preview.active=0;
        setup(i); approach(1); activate(); wp[i][0]^=1; edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); edge(p->id,3,4,2,0); assert(!starts);
        setup(i); approach(1); activate(); ++FRAME; edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); hero->st.ulCustomBits=0; edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); denied=1; edge(p->id,3,4,1,0); assert(!oso_movie_actor);
        setup(i); approach(1); activate(); link(p->id,4,100,i ? 62 : 71);
        edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); controller->data.bytes[128]^=1;
        edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); controller->data.bytes[16]^=1;
        edge(p->id,3,4,1,0); assert(!starts);
        setup(i); approach(1); activate(); oso_movie_actor=65; published=oso_cut=55;
        edge(p->id,3,4,1,0); assert(!starts && oso_movie_actor==65 && published==55);
        setup(i); start(); assert(!edge(65,3,4,1,0) && !edge(71,1,2,1,0));
        assert(oso_vulca_button(a+65,actions+20,poll+10,1)==1);
        assert(oso_vulca_button(controller,actions+21,poll+10,1)==1);
        assert(edge(1,14,4,1,1) && !ends);
        setup(i); start(); sent(4,97); cleanup(4); release(2,4); assert(!ends);
        setup(i); start(); normal[811].uParam.lValue=5; sent(4,p->signal);
        cleanup(4); release(2,4); assert(!ends);
        setup(i); start(); voted(0); sent(8,p->signal); controller->data.bytes[2364]^=1;
        cleanup(8); release(2,4); assert(!ends);
        setup(i); start(); sent(4,p->signal); cleanup(4); release(2,15); assert(!ends);
        setup(i); start(); sent(4,p->signal); cleanup(4); published=98; release(2,4); assert(!ends && published==98);
        setup(i); start(); sent(4,p->signal); cleanup(4); hero->st.ulCustomBits=0x2000;
        release(2,4); assert(!ends);
        setup(i); start(); edge(p->id,4,8,2,0); sent(8,p->signal); cleanup(8); release(2,4); assert(!ends);
        for (unsigned second=0;second<2;second++) {
            setup(i); start(); voted(second); sent(8,p->signal); cleanup(8); release(2,4);
            assert(ends==1 && !oso_vulca_live && !published && !oso_movie_actor);
        }
    }
    setup(0); start(); sent(4,99); cleanup(4); release(2,4);
    assert(ends==1 && !oso_cut);
    select_site(1); start(); sent(4,6); cleanup(4); release(39,15);
    assert(ends==2 && starts==2 && !published && !oso_vulca_live && !oso_movie_actor);
    setup(1); start(); oso_vulca_reset(); assert(!oso_vulca_prompt());
    puts("PASS x86 synthetic #61 + #70: independent arms, cast/lease/lock negatives, normal and I8,");
    puts("     real vote parser, guest Enter, proxy/E104 and both returns, #65/#71 isolation, teardown");
    return 0;
}
