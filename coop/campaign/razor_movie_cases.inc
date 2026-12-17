/* Isolated interpreter arguments, genuine P62/P75/P72 and serializer. */
#include <stddef.h>
enum { OSO_ENCOUNTER_IDLE, OSRI_GATE, eDsgVarType_Integer=5, eDsgVarType_TextArray=23,
       eDsgVarType_Text=14, E_ti_Condition=1, E_ti_Button=14, eCond_JustPressedBut=45 };
typedef struct { int lValue; } C_TypeOfArrayElement;
typedef struct { int eType,ucMaxSize; C_TypeOfArrayElement d_ArrayElement[5]; } tdstArray;
static unsigned oso_cut_group,oso_stage,oso_movie_actor,begin_count,end_count,vote;
static int signal_id;
static const char *oso_scene_destination;
static int oso_seat(void) { return !host; }
static unsigned oso_campaign_survivors(void) { return mask&~dead; }
static int oso_scene_finish(unsigned long t) { return t && t==oso_cut; }
static void oso_cinematic_scene(void *r) { assert(!r); }
static void oso_dispatch(OsoRule *r)
{
    assert(!r->group && oso_movie_actor==51);
    if (!strcmp(r->event,"SCENE")) {
        assert(!oso_cut && r->actor==51 && r->from==6 && r->to==4);
        ++begin_count;
        oso_cut=17;
    } else {
        assert(!strcmp(r->event,"END_SCENE") && oso_cut==17 && r->actor==24 && r->reflex);
        ++end_count;
        oso_cut=0;
    }
}
static AI_tdstMind *oso_ri_mind(struct Actor *so) { return &so->mind; }
static int oso_ri_value(int id,AI_tdstMind *m,unsigned i,unsigned type,unsigned offset)
{
    assert(id==OSRI_GATE && m==&a[18].mind && !i && !type && offset==4);
    return 0;
}
static long oso_ri_signal(AI_tdstMind *m) { assert(m==&a[51].mind); return signal_id; }
static int oso_campaign_page_vote(unsigned long t) { return t==17 && vote; }
static int oso_ly_value(AI_tdstMind *m,unsigned i,unsigned offset,unsigned type,int v)
{
    return m==&a[51].mind && type==5 && ((i==49 && offset==2384 && v==1145) ||
                                      (i==110 && offset==2608 && v==1));
}
static int oso_ly_text(AI_tdstMind *m,unsigned i,unsigned offset,int k,int v)
{
    return m==&a[51].mind && i==15 && offset==120 && k>=0 && k<24 && v==20069+k;
}
#define oso_ly_cast_link oso_mine_movie_link
#define oso_ly_link(m,i,o,p) oso_mine_movie_link(m,i,p)
static AI_tdstNodeInterpret c2_nodes[900];
static long oso_ri_next(Intel *ai,unsigned r,void *next)
{
    assert(ai==&intel && r==g_ucNRule);
    return (long)((AI_tdstNodeInterpret *)next-c2_nodes);
}
#include "oso_razor_movie.h"

static int c2_edge(unsigned id,unsigned reflex_id,unsigned from,unsigned to,unsigned r)
{
    Std *st=&a[id].st;
    OsoRule e={"Rhop_10",id,st->otObjectFamilyType,st->otObjectModelType,!!reflex_id,from,to};
    unsigned count=reflex_id ? reflex_id : a[id].mind.count;
    if (reflex_id) a[id].reflex=to;
    else {
        a[id].mind.from=from;
        a[id].mind.to=to;
    }
    a[id].mind.rule=g_ucNRule=r;
    oso_razor_recovery_edge(a+id,&e,count);
    return oso_rc_edge(a+id,&e,count);
}
static void c2_proc(unsigned rule_id,unsigned cursor,unsigned slot,int on,unsigned id)
{
    AI_tdstNodeInterpret *n=c2_nodes+cursor-2;
    n->eType=4;
    n->uParam.lValue=on ? 84 : 85;
    n[1].eType=11;
    n[1].uParam.lValue=slot;
    a[51].mind.rule=g_ucNRule=rule_id;
    a[id].st.ucMiscFlags=on ? 6 : 0;
    oso_rc_native(on ? "ACTIVATE" : "DEACTIVATE",a+51,a+id,n+2,on ? 0 : 6,on);
    if (on) oso_razor_recovery_activate(a+51,a+id);
}
static void c2_start(unsigned roster,unsigned fault)
{
    static IPT_tdstEntryElement entries[21];
    tdstArray plan={14,5,{{20068}}};
    oso_rc_cancel();
    oso_razor_driver_reset();
    oso_cut=oso_movie_actor=begin_count=end_count=vote=0;
    setup(roster);
    if (fault>=9) {
        oso_rr.returned=STEP;
        oso_rr.return_owner=owner[0];
        oso_rr.return_lease=seats.localLease;
        tick();
    }
    IPT_g_hInputStructure.d_stEntryElementArray=entries;
    IPT_g_hInputStructure.ulNumberOfEntryElement=21;
    a[51].mind.p_stDsgMem=&c2_mem;
    memcpy(c2_data+2356,&plan,sizeof plan);
    a[51].mind.links[2]=a+51;
    a[20].mind.from=fault==8 ? 20 : 13;
    a[20].reflex=a[18].reflex=2;
    a[18].mind.p_stReflex=&intel;
    a[20].mind.rule=g_ucNRule=1;
    a[20].st.ucMiscFlags=a[51].st.ucMiscFlags=6;
    c2_nodes[17].eType=5;
    c2_nodes[18].eType=12;
    c2_nodes[18].uParam.lValue=100;
    oso_rc_native("WAIT",a+20,a+20,c2_nodes+19,-1,100);
    c2_nodes[3].eType=4;
    c2_nodes[3].uParam.lValue=84;
    c2_nodes[4].eType=23;
    c2_nodes[4].uParam.p_stEngObjValue=&a[51].obj;
    oso_rc_native("ACTIVATE",a+18,a+51,c2_nodes+(fault==1 ? 6 : 5),8,1);
    assert(c2_edge(51,0,1,6,4));
    oso_razor_movie_check();
    tick();
    a[1].st.ulCustomBits=0x12000;
    a[51].st.ulCustomBits=1ul<<27;
    if (fault==2) a[51].mind.links[44]=a+55;
    if (fault==3) a[51].st.ulCustomBits=0;
    if (fault==4) a[1].reflex=14;
    if (fault==5) dead=mask;
    if (fault==6) wipe=1;
    if (fault==7) oso_cut=99;
    if (fault>=9) {
        a[1].mind.from=fault==10 ? 2 : 41;
        a[1].mind.to=37;
        if (fault==11) ++oso_rr.return_owner;
        if (fault==12) ++oso_rr.return_lease;
        if (fault==13) oso_rr.returned=0;
    }
    c2_proc(1,54,5,1,49);
    assert(c2_edge(51,0,6,4,1));
    oso_razor_movie_check();
    if (fault && fault!=9) {
        assert(!begin_count && !oso_rc.token && oso_cut==(fault==7 ? 99u : 0u));
        return;
    }
    assert(oso_rc_token()==17 && begin_count==1 && !end_count);
    tick();
    signal_id=1501;
    c2_proc(3,891,44,0,20);
    oso_razor_movie_check();
    assert(oso_rc.phase==RC_OFF && !oso_razor_pilot() && !oso_razor_recovery_physical());
    observe(-1,0,0);
    assert(!c2_edge(49,0,1,2,1) && oso_rc_token()==17);
}
static long poll_enter(unsigned cursor)
{
    IPT_tdstEntryElement *entry=IPT_g_hInputStructure.d_stEntryElementArray+20;
    AI_tdstNodeInterpret *n=c2_nodes+cursor-2;
    a[51].mind.rule=g_ucNRule=2;
    n->eType=1;
    n->uId.eCondId=45;
    n[1].eType=14;
    n[1].uId.hInputAction=entry;
    return oso_razor_movie_button(a+51,entry,n+2,1);
}
static void c2_return(int skip,int fault)
{
    unsigned mode;
    c2_start(skip ? 10 : 15,fault==9 ? 9 : 0);
    assert(!poll_enter(10));
    if (skip) {
        vote=1;
        assert(!poll_enter(11) && poll_enter(108));
        assert(c2_edge(51,0,4,8,2) && oso_rc_token()==17 && oso_rr.phase==OSO_RR_SKIP);
        tick();
        oso_razor_movie_check();
        assert(!poll_enter(10));
    }
    signal_id=104;
    c2_edge(1,0,fault==9 ? 37 : 2,10,3);
    c2_edge(1,16,4,14,3);
    a[1].st.ulCustomBits=0;
    assert(c2_edge(51,0,skip ? 8 : 4,2,skip ? 2 : 3) && oso_rc_token()==17);
    oso_razor_movie_check();
    tick();
    c2_edge(1,0,10,2,1);
    assert(c2_edge(1,16,14,4,1) && oso_rc_token()==17);
    tick();
    c2_proc(3,6,fault==1 ? 45 : 44,1,20);
    c2_proc(4,6,45,1,24);
    c2_proc(5,6,46,1,25);
    a[51].removed=1;
    assert(oso_rc_token()==17 && !oso_razor_pilot());
    c2_edge(1,16,4,2,2);
    c2_edge(1,0,2,10,2);
    a[24].mind.mounted=1;
    NEXT=a+24;
    c2_edge(24,0,1,13,2);
    assert(oso_rc_token()==17 && !oso_razor_recovery_vehicle());
    assert(c2_edge(24,3,1,3,2) && !oso_rc_token() && !oso_cut && end_count==(fault!=1));
    assert(!oso_razor_pilot() && !oso_razor_recovery_physical());
    MAIN=NEXT;
    NEXT=NULL;
    if (skip) {
        steer(2,0);
        observe(2,2,8);
        assert(oso_razor_driver_route(a+24,0,&mode)==1);
        steer(2,8);
        assert(oso_razor_driver_route(a+24,0,&mode)==2);
    } else {
        OsoSeatFrame f=prepare();
        OsoInputAge primary={STEP,generation[0],0,1,1,1,0,0};
        oso_razor_driver_prepare(&seats,&f,original_ready,generation);
        assert(oso_razor_recovery_apply(&seats,&f)==1);
        oso_razor_driver_applied(&f,&primary,NULL);
        observe(2,1,14);
        assert(oso_razor_driver_route(a+24,0,&mode)==1);
    }
}
static void movie_cases(void)
{
    for (int i=1;i<=8;i++) c2_start(15,i);
    for (int i=10;i<=13;i++) c2_start(15,i);
    c2_return(0,9);
    c2_return(0,0);
    c2_return(1,0);
    c2_return(0,1);
    c2_start(15,0);
    wipe=1;
    oso_razor_movie_check();
    assert(!oso_cut && !end_count);
    c2_start(15,0);
    ++seats.revision;
    oso_razor_movie_check();
    assert(!oso_cut && !end_count);
    c2_start(15,0);
    oso_rc.steps=RC_MAX_STEPS;
    oso_razor_movie_check();
    assert(!oso_cut && !end_count);
    c2_start(15,0);
    oso_cut=21;
    oso_movie_actor=55;
    oso_razor_movie_check();
    assert(oso_cut==21 && oso_movie_actor==55 && !oso_rc.token);
    c2_start(15,0);
    vote=1;
    assert(poll_enter(10));
    tick();
    assert(c2_edge(51,0,4,8,2) && !oso_cut && !end_count);
    g_ucNRule=1;
    oso_razor_driver_reset();
    puts("PASS C2 gate, normal/skip, P1/P2 mounted ownership, invalid and interrupted visits");
}
