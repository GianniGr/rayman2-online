/* Isolated interpreter/scene fixture. No campaign, game process or receipts. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { E_ti_KeyWord=0,E_ti_Function=3,E_ti_Procedure=4,E_ti_MetaAction=5,
       E_ti_DsgVarRef=11,E_ti_Constant=12,E_ti_String=20,E_ti_PersoRef=23,
       E_ti_ComportRef=28,eProc_ChangeMyComport=69,
       eKeyWord_Me=11,eFunc_SubAndGetHitPoints=45,eProc_ChangeMyComportAndMyReflex=71,
       eProc_ActivateObject=84,eProc_DesactivateObject=85,eProc_ChangeMap=86,eMetaAction_FrozenWait=0,
       eDsgVarType_Boolean=0,eDsgVarType_0To255=2,eDsgVarType_Integer=5,eDsgVarType_Perso=9,
       eDsgVarType_Text=14,eDsgVarType_PersoArray=18,eDsgVarType_TextArray=23,
       GAM_C_Active=4,OSO_ENCOUNTER_IDLE=0,OSO_RR_FLY=1,OSO_RR_RIDE,OSO_RR_CRASH,OSO_RR_END,
       E_EM_ModePlaying,E_EM_ModeChangeLevel };
typedef struct {
    int eType;
    union { int eKeyWordId,eFuncId,eProcedureId; } uId;
    union { long lValue; void *p_stEngObjValue,*pComport; const char *szString; } uParam;
} AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { unsigned ucNbRules; Rule *p_stRules; } AI_tdstComport;
typedef struct { AI_tdstComport *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    unsigned count,from,to,fields,bytes;
    void *links[66];
    int value[120],plans[10];
} AI_tdstMind;
typedef struct { union { void *hSuperObject; long lValue; } d_ArrayElement[20]; } tdstArray;
typedef struct {
    int family,model,removed;
    unsigned ucHitPoints,ucHitPointsMax,ucMiscFlags,ulCustomBits;
    AI_tdstMind m;
    AI_tdstIntelligence ai,rx;
    int object;
} HIE_tdstSuperObject;
typedef struct {
    char level[16],event[16],destination[16];
    int actor,family,model,reflex;
    unsigned from,to,group;
} OsoRule;
static HIE_tdstSuperObject a[65],world,inactive,*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld;
static struct {
    const char *szLevelName,*szNextLevelName;
    struct { unsigned long ulTrameNumber,ulCurrentTimerCount; } stEngineTimer;
    int eEngineMode;
    void *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure;
static struct Seats { uint64_t session,revision; } seats;
static struct {
    HIE_tdstSuperObject *vehicle;
    struct Seats *seats;
    uint64_t session,revision;
    unsigned phase,loss,behavior;
} oso_rr;
static AI_tdstIntelligence *g_p_stIntelligence;
static AI_tdstNodeInterpret node[892];
static Rule rules[4]={{node},{node},{node},{node}};
static AI_tdstComport script={4,rules},destinations[25];
static tdstArray actors,skip;
static unsigned g_ucNRule,ucIsInSchedule,g_ucIsInMacro,GAM_g_bInGameMenu,GAM_g_bEngineFrozen;
static unsigned oso_outer,oso_final_group,oso_entry_actor,oso_stage,oso_visit_started=1;
static unsigned long oso_cut,oso_cut_group,published,serial=100;
static int oso_movie_actor,guest,arena,wiped,survivors,begins,ends;
static const char *oso_scene_destination;
static HIE_tdstSuperObject *oso_std(HIE_tdstSuperObject *so) { assert(so); return so; }
static void *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *so) { return &so->object; }
static int oso_seat(void) { return guest; }
static int oso_director_host(void) { return !guest && g_stEngineStructure.eEngineMode==E_EM_ModePlaying; }
static int oso_director_map_equal(const char *x,const char *y)
{
    return !strcmp(x,y) || (!strcmp(x,"end_10") && !strcmp(y,"End_10"));
}
static int oso_rr_bound(void) { return oso_director_host() && oso_rr.session==1 && oso_rr.revision==2; }
static int oso_razor_vehicle_main(void)
{
    return oso_rr.vehicle==a+24 && g_stEngineStructure.g_hMainActor==a+24 && (a[24].ucMiscFlags&4);
}
static int oso_rp_vehicle(unsigned from,unsigned to,int mounted)
{
    return !from && to==13 && mounted && oso_razor_vehicle_main();
}
static int oso_rhop_second_arena(void) { return arena; }
static int oso_boss_identity(void *actor) { return actor==a+20; }
static int oso_reflex(void *actor,unsigned r)
{
    return actor==a+20 && ((r==4 && a[20].m.to==15) || (r==2 && a[20].m.to==12));
}
static int oso_campaign_survivors(void) { return survivors; }
static int oso_life_wiped(void) { return wiped; }
static int oso_party_paused(void) { return 0; }
static int oso_encounter_waiting(void) { return 0; }
static int oso_reconnecting(void) { return 0; }
static unsigned long oso_scene_id(void) { return published; }
static int oso_scene_finish(unsigned long token)
{
    assert(token && token==published);
    ++ends;
    published=0;
    return 1;
}
static void oso_cinematic_scene(void *p) { assert(!p && !published); }
static void oso_dispatch(OsoRule *e)
{
    assert(!oso_cut && !published && !oso_cut_group && !e->group && !e->destination[0]);
    assert(!strcmp(e->event,"SCENE") && e->actor==55 && oso_movie_actor==55);
    assert(e->from==6 && e->to==4 && !guest && !begins);
    ++begins;
    published=oso_cut=++serial;
}
static HIE_tdstSuperObject *oso_mine_movie_find(int id,int family,int model,int active)
{
    HIE_tdstSuperObject *so=a+id;
    return !so->removed && so->family==family && so->model==model &&
           (!active || ((so->ucMiscFlags&4) && !(so->ulCustomBits&0x10000))) ? so : NULL;
}
static AI_tdstMind *oso_mine_movie_mind(HIE_tdstSuperObject *so,unsigned count,unsigned from,
                                       unsigned to,unsigned fields,unsigned bytes)
{
    AI_tdstMind *m=&so->m;
    return m->count==count && (!from || m->from==from) && (!to || m->to==to) &&
           m->fields==fields && m->bytes==bytes ? m : NULL;
}
static int oso_mine_movie_rule(AI_tdstMind *m,unsigned rule)
{
    return m->p_stIntelligence==g_p_stIntelligence && g_ucNRule==rule && !ucIsInSchedule && !g_ucIsInMacro;
}
static int oso_mine_movie_byte(AI_tdstMind *m,unsigned i,unsigned type,unsigned offset,int value)
{
    return m && i==32 && !type && offset==183 && m->value[i]==value;
}
static int oso_ly_link(AI_tdstMind *m,unsigned i,unsigned offset,void *expected)
{
    static const unsigned offsets[66]={[44]=2344,[45]=2348,[60]=284,[65]=2444};
    return offsets[i]==offset && expected && m->links[i]==expected;
}
static int oso_ly_cast_link(AI_tdstMind *m,unsigned i,void *expected)
{
    return expected && m->links[i]==expected;
}
static int oso_ly_value(AI_tdstMind *m,unsigned i,unsigned offset,unsigned type,int value)
{
    static const unsigned offsets[120]={[11]=4144,[14]=4141,[49]=2384,[83]=4128,[84]=4127,
                                        [96]=2520,[119]=4112};
    return offsets[i]==offset && type==(i==49 || i==96 ? 5u : i==11 || i==119 ? 0u : 2u) &&
           m->value[i]==value;
}
static int oso_ly_text(AI_tdstMind *m,unsigned i,unsigned offset,unsigned page,int value)
{
    return i==15 && offset==120 && page<10 && m->plans[page]==value;
}
static const tdstArray *oso_jano_array(AI_tdstMind *m,unsigned i,unsigned type,unsigned item,unsigned size)
{
    assert(m==&a[55].m);
    if (!i && type==18 && item==9 && size==20) return &actors;
    return i==48 && type==23 && item==14 && size==5 ? &skip : NULL;
}
#include "oso_razor_ending.h"

static void fixed(int id,int family,int model,unsigned count,unsigned fields,unsigned bytes)
{
    HIE_tdstSuperObject *so=a+id;
    so->family=family; so->model=model;
    so->m.count=count; so->m.fields=fields; so->m.bytes=bytes;
    so->m.to=1;
    so->m.p_stIntelligence=&so->ai;
    so->m.p_stReflex=&so->rx;
    so->ai.p_stCurrentComport=so->rx.p_stCurrentComport=&script;
}
static void at(unsigned frame)
{
    g_stEngineStructure.stEngineTimer.ulTrameNumber=frame;
    g_stEngineStructure.stEngineTimer.ulCurrentTimerCount=frame*50;
}
static void setup(void)
{
    oso_rf_reset();
    memset(a,0,sizeof a);
    memset(node,0,sizeof node);
    for (int i=0;i<25;i++) destinations[i]=script;
    fixed(20,16,19,25,71,359); fixed(24,17,22,21,46,190); fixed(25,18,23,4,0,0);
    fixed(51,15,39,9,120,4147); fixed(55,15,39,9,120,4147); fixed(59,31,40,2,10,42);
    fixed(61,35,44,2,1,1); fixed(64,15,38,3,15,1026);
    a[20].ucHitPointsMax=36;
    a[20].ucMiscFlags=a[24].ucMiscFlags=6;
    a[20].m.links[60]=a+24;
    a[24].m.to=13; a[24].m.value[32]=1;
    a[55].ulCustomBits=1u<<27;
    a[55].m.links[2]=a+55; a[55].m.links[3]=a+24;
    a[55].m.links[4]=a+59; a[55].m.links[5]=a+64;
    a[55].m.links[44]=a+20; a[55].m.links[45]=a+25;
    a[55].m.value[14]=10; a[55].m.value[49]=1146; a[55].m.value[119]=1;
    for (int i=0;i<10;i++) a[55].m.plans[i]=20094+i;
    skip=(tdstArray){0};
    actors.d_ArrayElement[3].hSuperObject=a+61;
    oso_rr.vehicle=a+24; oso_rr.session=1; oso_rr.revision=2;
    seats.session=1; seats.revision=2; oso_rr.seats=&seats;
    oso_rr.phase=OSO_RR_FLY; oso_rr.behavior=13;
    gp_stInactiveDynamicWorld=&inactive;
    g_stEngineStructure.szLevelName="Rhop_10";
    g_stEngineStructure.szNextLevelName="";
    g_stEngineStructure.g_hMainActor=a+24;
    g_stEngineStructure.g_hNextMainActor=NULL;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    oso_cut=published=oso_cut_group=0;
    oso_movie_actor=guest=begins=ends=wiped=0;
    g_ucIsInMacro=oso_outer=0;
    survivors=14; arena=1;
    at(100);
}
static int edge(int id,unsigned from,unsigned to,unsigned rule)
{
    HIE_tdstSuperObject *so=a+id;
    OsoRule e={"Rhop_10","","",id,so->family,so->model,0,from,to,0};
    so->m.from=from; so->m.to=to;
    so->ai.p_stCurrentComport=&destinations[to-1];
    g_p_stIntelligence=&so->ai;
    g_ucNRule=rule;
    return oso_rf_edge(so,&e,so->m.count);
}
static void call(int id,unsigned rule,unsigned cursor,unsigned to,int wrong)
{
    g_p_stIntelligence=&a[id].ai;
    g_ucNRule=rule;
    node[cursor-2]=(AI_tdstNodeInterpret){4,{69}};
    node[cursor-1].eType=28;
    node[cursor-1].uParam.pComport=&destinations[to-1];
    oso_rf_change(a+id,node+cursor+wrong);
}
enum {
    GOOD, NO_ARENA, C2, CRASH, GUEST, DEAD, WIPE, OTHER_SCENE, LOCK, WRONG_MAIN, NEXT_MAIN,
    ZERO_BEFORE, NOT_ZERO, WRONG_SOURCE, WRONG_PHASE, BAD_LOSS_SITE, BAD_REFLEX, NO_P71, BAD_P71,
    BAD_OPERAND, DELAYED, NO_EDGE, OTHER_EDGE, RESURRECTED, NO_ACTIVATION, WRONG_LITERAL, BAD_SITE,
    NO_CTRL, BAD_CTRL_CALL, NO_PLAY_CALL, CHANGED_WORLD, EARLY_CRASH,
    NO_BIT, BAD_CAST, BAD_KEY, BAD_PLAN, SKIP_PLAN, BAD_FLASH_SLOT, MISSED_HIDE, ACTIVE_SHELL,
    WRONG_SHELL, UNMOUNTED, UNLOCKED, EARLY_SKIP, NEW_EPOCH, MACRO, NO_PLAY, LAST_START,
    NO_1501, WRONG_OFF, NO_1304, WRONG_SIGNAL, WRONG_TRACK, WRONG_SLOT, FOREIGN_FLASH, NO_FLASH,
    NO_FLASH_CALL, NO_WAIT, WIPE_IN_PLAY, NEW_SESSION, NO_START_PAIR,
    WRONG_WAIT, WRONG_CURSOR, EARLY, NO_AUTOSAVE, WRONG_MAP, WRONG_CALLER, WRONG_REQUEST,
    NOT_ACCEPTED, TOKEN_LOST, REPLACED, GAP, NO_PAIR, FORCED, WRONG_TARGET, DUPLICATE, LAST_EXIT
};
static void play(int fault,int contact)
{
    unsigned cursor=contact ? 100 : 128, p71=contact ? 121 : 149;
    unsigned branch=contact ? 15 : 9, amount=contact ? 1 : 2;
    setup();
    assert(!edge(51,6,4,1) && !begins);
    if (fault==NO_ARENA) arena=0;
    if (fault==C2) { assert(!edge(20,19,24,1)); branch=24; }
    if (fault==CRASH) oso_rr.phase=OSO_RR_CRASH;
    if (fault==GUEST) guest=1;
    if (fault==DEAD) survivors=0;
    if (fault==WIPE) wiped=1;
    if (fault==OTHER_SCENE) { oso_movie_actor=51; oso_cut=published=17; }
    if (fault==LOCK) oso_outer=9001;
    if (fault==WRONG_MAIN) g_stEngineStructure.g_hMainActor=a+1;
    if (fault==NEXT_MAIN) g_stEngineStructure.g_hNextMainActor=a+1;
    if (fault==NOT_ZERO) a[20].ucHitPoints=1;
    a[20].m.to=fault==WRONG_PHASE ? 8 : branch;
    g_p_stIntelligence=contact && fault!=BAD_REFLEX ? &a[20].rx : &a[20].ai;
    g_ucNRule=1;
    node[cursor-3]=(AI_tdstNodeInterpret){3,{45}};
    node[cursor-2]=(AI_tdstNodeInterpret){0,{11}};
    node[cursor-1].eType=12; node[cursor-1].uParam.lValue=amount;
    oso_rf_loss(fault==WRONG_SOURCE ? a+24 : a+20,a+20,node+cursor+(fault==BAD_LOSS_SITE),
                fault==ZERO_BEFORE ? 0 : 1,amount);
    node[p71-3]=(AI_tdstNodeInterpret){4,{71}};
    node[p71-2].eType=node[p71-1].eType=28;
    node[p71-2].uParam.pComport=&destinations[fault==BAD_OPERAND ? 14 : 11];
    if (fault!=NO_P71) oso_rf_call12(a+20,node+p71+(fault==BAD_P71));
    if (fault==DELAYED) at(101);
    if (fault!=NO_EDGE) assert(!edge(20,branch,fault==OTHER_EDGE ? 15 : 12,1));
    assert(!begins);
    at(102);
    if (fault==EARLY_CRASH) oso_rr.phase=OSO_RR_CRASH;
    if (fault==RESURRECTED) a[20].ucHitPoints=1;
    node[19]=(AI_tdstNodeInterpret){4,{84}};
    node[20].eType=23; node[20].uParam.p_stEngObjValue=&a[fault==WRONG_LITERAL ? 51 : 55].object;
    a[55].ucMiscFlags=6;
    if (fault!=NO_ACTIVATION) oso_rf_action(a+20,node+21+(fault==BAD_SITE),&a[55].object,1);
    oso_rr.phase=OSO_RR_END; /* existing recovery hook consumes P84 */
    if (fault==NO_BIT) a[55].ulCustomBits=0;
    call(55,4,25,6,fault==BAD_CTRL_CALL);
    if (fault!=NO_CTRL) assert(edge(55,1,6,4));
    assert(!begins);
    at(103);
    if (fault==BAD_CAST) a[55].m.links[4]=a+37;
    if (fault==BAD_KEY) a[55].m.value[49]=1145;
    if (fault==BAD_PLAN) a[55].m.plans[9]=20068;
    if (fault==SKIP_PLAN) skip.d_ArrayElement[0].lValue=20068;
    if (fault==BAD_FLASH_SLOT) actors.d_ArrayElement[3].hSuperObject=a+60;
    if (fault==WRONG_SHELL) g_stEngineStructure.g_hMainActor=a+1;
    if (fault==UNMOUNTED) a[24].m.value[32]=0;
    if (fault==NEW_EPOCH) ++oso_rr.revision;
    if (fault==CHANGED_WORLD) gp_stInactiveDynamicWorld=a+2;
    if (fault==MACRO) g_ucIsInMacro=1;
    a[24].ulCustomBits=fault==UNLOCKED ? 0 : 0x12000;
    if (fault!=ACTIVE_SHELL) a[24].ucMiscFlags=0;
    g_ucNRule=1;
    node[119]=(AI_tdstNodeInterpret){4,{85}};
    node[120].eType=11; node[120].uParam.lValue=3;
    if (fault!=MISSED_HIDE) oso_rf_action(a+55,node+121,&a[24].object,0);
    if (fault!=NO_PLAY_CALL) call(55,1,159,4,0);
    if (fault!=NO_PLAY) assert(edge(55,6,fault==EARLY_SKIP ? 8 : 4,1));
}
static void transfer(int fault)
{
    unsigned long token=published;
    assert(begins==1 && token && token==oso_rf_prompt());
    if (fault!=NO_START_PAIR) oso_rf_pair(7103);
    at(104);
    a[20].ucMiscFlags=0; /* E1501 removes the boss from play */
    g_ucNRule=3;
    a[55].m.value[96]=fault==WRONG_OFF ? 1502 : 1501;
    node[889]=(AI_tdstNodeInterpret){4,{85}};
    node[890].eType=11; node[890].uParam.lValue=44;
    if (fault!=NO_1501) oso_rf_action(a+55,node+891,&a[20].object,0);
    a[55].m.links[65]=a+61;
    a[55].m.value[83]=fault==WRONG_TRACK ? 8 : 9;
    a[55].m.value[84]=fault==WRONG_SLOT ? 4 : 3;
    a[55].m.value[96]=fault==WRONG_SIGNAL ? 1305 : 1304;
    node[843]=(AI_tdstNodeInterpret){4,{84}};
    node[844].eType=11; node[844].uParam.lValue=65;
    a[61].ulCustomBits=0x10000;
    a[61].ucMiscFlags=6;
    if (fault!=NO_1304) oso_rf_action(a+55,node+845,&a[fault==FOREIGN_FLASH ? 60 : 61].object,1);
    a[61].ulCustomBits=0;
    if (fault!=NO_FLASH_CALL) call(61,1,4,2,0);
    if (fault!=NO_FLASH) assert(!edge(61,1,2,1));
    assert(!ends && token==oso_rf_prompt());
    oso_rf_pair(7104);
    at(105);
    node[1]=(AI_tdstNodeInterpret){5,{0}};
    node[2].eType=12; node[2].uParam.lValue=500;
    if (fault!=NO_WAIT) oso_rf_wait(a+61,node+3+(fault==WRONG_CURSOR),fault==WRONG_WAIT ? 499 : 500);
    assert(!ends && token==oso_rf_prompt());
    for (unsigned i=105;i<115;i++) {
        at(i);
        wiped=fault==WIPE_IN_PLAY && i==108;
        if (fault==TOKEN_LOST && i==108) published=0;
        if (fault!=GAP || i!=106) oso_rf_pair(7000+i);
        published=token;
    }
    at(115);
    if (fault==NEW_SESSION) ++seats.session;
    if (fault==EARLY) --g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    if (fault!=NOT_ACCEPTED) g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    g_stEngineStructure.szNextLevelName="End_10";
    node[3]=(AI_tdstNodeInterpret){4,{86}};
    node[4].eType=20; node[4].uParam.szString=fault==WRONG_MAP ? "staff_10" : "end_10";
    oso_rf_request(a+(fault==WRONG_CALLER ? 55 : 61),node+5+(fault==WRONG_REQUEST),
                   fault!=NO_AUTOSAVE,node[4].uParam.szString);
    if (fault==DUPLICATE) oso_rf_request(a+61,node+5,1,node[4].uParam.szString);
    assert(!ends && token==oso_rf_prompt());
    a[61].removed=1;
    if (fault!=NO_PAIR) oso_rf_pair(7115);
    if (fault==REPLACED) published=99;
    oso_rf_exit(fault==NO_PAIR ? 7114 : 7115,fault==WRONG_TARGET ? "Staff_10" : "End_10",fault==FORCED);
    if (fault==GOOD) assert(ends==1 && !published && !oso_cut && !oso_movie_actor && !oso_rf_prompt());
    else assert(!ends && published && oso_cut==token);
    oso_rf_exit(7115,"End_10",0);
    assert(ends==(fault==GOOD));
}
int main(void)
{
    OsoRule handback={"Rhop_10","","",24,17,22,1,14,4,0};
    for (int i=1;i<LAST_START;i++) {
        play(i,i==BAD_REFLEX || i%2);
        assert(!begins && !ends && !oso_rf_prompt());
        if (i==OTHER_SCENE) assert(oso_cut==17 && published==17 && oso_movie_actor==51);
    }
    for (int i=LAST_START+1;i<LAST_EXIT;i++) { play(GOOD,0); transfer(i); }
    play(GOOD,0); transfer(GOOD);
    play(GOOD,1); transfer(GOOD);
    play(GOOD,1);
    assert(oso_rf_edge(a+24,&handback,3) && oso_rf_prompt() && !ends);
    assert(edge(55,4,8,2) && oso_rf_prompt() && !ends);
    assert(edge(55,8,2,2) && oso_rf_prompt() && !ends);
    oso_rf_reset();
    assert(!oso_rf_prompt() && !ends);
    puts("Rhop_10 #55: native terminal branches, cast, scene and transfer checks passed");
    return 0;
}
