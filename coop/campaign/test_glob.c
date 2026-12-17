/* Offline only. Mock interpreter callbacks supply test input; there is
 * no game, save, network, movement or earned evidence in this fixture. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <io.h>
#include <fcntl.h>
#include "fixture.h"

typedef int AI_tdstGetSetParam;
enum {eDsgVarType_PersoArray=18};
#define MTH_C_InfinitPlus 1e30f
static unsigned keys[45],fresh,deaths;
static unsigned route;
static uint64_t generations[]={0,11,12,13,14};
static AI_tdstIntelligence reflex[5];
static AI_tdstComport rc[16];
static AI_tdstScriptAI rt={rc,16},*rp=&rt;
static int oso_world_cell_value(unsigned index,unsigned *v) { *v=keys[index]; return !guest; }
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned long owners[]={1,2,3,4},connections[]={0,11,12,13,14};
static unsigned long oso_owner_id(unsigned slot) { return owners[slot]; }
static unsigned long oso_direct_connection(unsigned seat) { return connections[seat]; }
static uint64_t oso_actor_generation(unsigned seat) { return generations[seat]; }
static int oso_reflex(struct Actor *x,unsigned id) { return x->mind.p_stReflex->p_stCurrentComport==rc+id-1; }
enum { C_AlwaysObjectType=65536 };
static unsigned oso_active_roster(void) { return roster; }
static unsigned oso_combat_roster(void) { return roster; }
static unsigned oso_campaign_deaths(void) { return deaths; }
static unsigned oso_hero_terminal(struct Actor *x) { (void)x; return 0; }
static struct Actor *oso_player_actor(int seat) { return a+seat; }
typedef struct { float x,z; } MTH3D_tdstVector;
#define POS_fn_vGetTranslationVectorReadOnly(v) (v)
#define MTH3D_M_vSubVector(v,a,b) (*(v)=(MTH3D_tdstVector){(a)->x-(b)->x,(a)->z-(b)->z})
#define MTH3D_M_vSetZofVector(v,k) ((v)->z=(k))
#define MTH3D_M_xSqrVector(v) ((v)->x*(v)->x+(v)->z*(v)->z)
enum {eDsgVarType_WayPoint=8,eDsgVarType_Float=7,HIE_C_ulActor=2};
typedef struct Actor DNM_tdstDynamics;
#define oso_life_dyn(so) (so)
#define DNM_M_bDynamicsIsComplexSize(d) ((d)->complex)
#define DNM_M_hDynamicsGetPlatformSO(d) ((d)->platform)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->staged)
#define oso_seat() guest
#define oso_dead_mask() deaths
#define GAM_g_ulEngineTrameNumber g_stEngineStructure.stEngineTimer.ulTrameNumber
static unsigned long GAM_g_ulAccumulatedTime;
static unsigned oso_new_deaths;
static struct Actor *generators[2];
static struct {
    unsigned long ulMaxNumberOfAlways;
    struct Actor *d_stAlwaysSuperObject,**d_hAlwaysGenerator;
} g_stAlways={2,a+85,generators};
#include "eligible.h"
static int oso_campaign_page_vote(unsigned long token) { ++calls; return token==published && approvals==roster; }
static struct { struct Actor *actor,*target; unsigned pirate,spatial_only; } oso_enemy;
static int attack_reads;
static void oso_ai_observe(void *actor_,unsigned rule,const char *label,int seat)
{
    if (!strncmp(label,"SBIRE_D78_",10)) {
        assert(actor_==oso_enemy.actor && rule==g_ucNRule && a+seat==oso_enemy.target);
        assert(label[10]=='0'+a[1].data.bytes[502] && label[11]=='0'+a[seat].data.bytes[502]);
        ++attack_reads;
    }
    if (!strcmp(label,"GLOB_SWITCH_HIT")) { assert(actor_==a+23 && rule==1 && seat==28); route|=1; }
    if (!strcmp(label,"GLOB_CAGE_OPEN")) { assert(actor_==a+36 && rule==1 && seat==28); route|=2; }
    if (!strcmp(label,"GLOB_GUARD_RETIRED")) { assert(actor_==a+32 && rule==3 && seat==32); route|=4; }
}
static void oso_dispatch(const OsoRule *r)
{
    assert(r->actor==74 && !r->group && !r->destination[0]);
    if (!strcmp(r->event,"SCENE")) { assert(!oso_cut); oso_cut=published=99; }
    else { assert(!strcmp(r->event,"END_SCENE") && oso_cut==99); oso_cut=published=0; }
}
static void fn_p_stIntelligenceEvalTreeEngine(struct Actor *,AI_tdstNodeInterpret *,int *);
#include "oso_glob_rescue.h"

static AI_tdstNodeInterpret trees[28][1094],speaker[53];
static Rule rules[28][6],talk[2]={{speaker},{NULL}};
static int expected,mode;
static void configure(void)
{
    unsigned j,k;
    _Static_assert(sizeof(void *)==4,"PC x86");
    _setmode(_fileno(stdin),_O_BINARY);
    for (j=0;j<sizeof oso_glob_actors/sizeof *oso_glob_actors;j++) {
        const OsoGlobActor *s=oso_glob_actors+j;
        actor(s->id,s->family,s->model,s->name,s->behaviors,s->fields,s->bytes);
        a[s->id].hGlobalMatrix=a+s->id;
    }
    for (j=1;j<=4;j++) {
        actor(j,0,0,"Rayman",46,115,523);
        a[j].mind.p_stAIModel=a;
        a[j].hGlobalMatrix=a+j;
        a[j].st.ucHitPoints=a[j].st.ucSaveHitPoints=10+j;
        a[j].st.ucHitPointsMax=20;
        if (j>1) {
            a[j].st.otObjectPersonalType=C_AlwaysObjectType+j;
            a[j].st.ucMiscFlags|=GAM_C_Always;
            a[j].ai.p_p_stScriptAI=&a[1].table;
            a[j].mem.p_p_stDsgVar=&a[1].desc;
        }
        a[j].mind.p_stReflex=reflex+j;
        reflex[j].p_p_stScriptAI=&rp;
        reflex[j].p_stCurrentComport=rc+3;
    }
    for (j=0;j<28;j++) {
        const OsoGlobSite *s=j<24 ? oso_glob_sites+j :
                             j<26 ? oso_glob_flowers+(j-24) : oso_glob_attacks+(j-26);
        for (k=0;k<=s->length;k++) {
            AI_tdstNodeInterpret *n=trees[j]+k;
            n->ucDepth=(unsigned)getchar();
            n->eType=(unsigned)getchar();
            assert(fread(&n->uParam.lValue,4,1,stdin)==1);
            if (n->eType==23 && n->uParam.lValue==1) n->uParam.p_stEngObjValue=&a[1].obj;
        }
        assert(oso_glob_shape(s,trees[j]));
        if (s->id==46) trees[j][8].uParam.pComport=rc+3;
        if (s->id==75) trees[j][112].uParam.szString="glob_20";
        rules[j][s->rule-1].p_stNodeInterpret=trees[j];
    }
    assert(getchar()==EOF);
    link(30,2,8,23); link(30,4,12,31); link(30,6,20,35);
    a[30].fields[3]=(AI_tdstDsgVarInfo){28,2}; a[30].data.bytes[28]=1;
    link(35,2,8,36); link(27,0,0,35); link(28,0,0,35); link(29,0,0,35);
    link(29,1,4,32); link(38,0,0,35);
    link(46,0,0,32); link(46,1,4,74); link(46,2,8,82);
    link(74,2,92,46); link(74,3,96,1); link(74,5,104,73); link(74,65,2444,75);
    link(75,1,0,35); a[75].fields[0]=(AI_tdstDsgVarInfo){4,2};
    a[74].fields[4]=(AI_tdstDsgVarInfo){100,9};
    a[74].fields[0]=(AI_tdstDsgVarInfo){0,18};
    a[74].data.text.eType=9; a[74].data.text.ucMaxSize=20;
    *(struct Actor **)(a[74].data.bytes+8)=a+75;
    *(struct Actor **)(a[74].data.bytes+12)=a+79;
    a[74].fields[14]=(AI_tdstDsgVarInfo){4141,2}; a[74].data.bytes[4141]=8;
    a[74].fields[49]=(AI_tdstDsgVarInfo){2384,5};
    *(int *)(a[74].data.bytes+2384)=1143;
    a[74].fields[83]=(AI_tdstDsgVarInfo){4128,2}; a[74].data.bytes[4128]=6;
    a[74].fields[96]=(AI_tdstDsgVarInfo){2520,5};
    *(int *)(a[74].data.bytes+2520)=99;
    a[74].fields[15]=(AI_tdstDsgVarInfo){120,23};
    {
        tdstArray *plans=(tdstArray *)(a[74].data.bytes+120);
        plans->eType=14; plans->ucMaxSize=40;
        for (k=0;k<8;k++) plans->d_ArrayElement[k].lValue=20346+(int)k;
    }
    a[73].fields[0]=(AI_tdstDsgVarInfo){0,23};
    a[73].fields[8]=(AI_tdstDsgVarInfo){1025,2};
    a[73].fields[9]=(AI_tdstDsgVarInfo){1024,0};
    a[73].data.text.eType=14; a[73].data.text.ucMaxSize=40;
    for (k=0;k<10;k++) a[73].data.text.d_ArrayElement[k].lValue=250+(int)k;
    a[73].c[2]=(AI_tdstComport){talk,2};
    speaker[37].eType=1; speaker[37].uId.eCondId=44;
    speaker[38].eType=14; speaker[38].uId.hInputAction=actions+21;
}
static void edge(unsigned from,unsigned to,unsigned rule)
{
    OsoRule r={"GLob_10","","",74,31,47,0,from,to,0};
    state(74,from,to,rule);
    assert(oso_glob_edge(a+74,&r,9));
}
static int run(int id,int phase,unsigned rule,unsigned resume)
{
    static AI_tdstComport laser[4];
    static AI_tdstScriptAI script={laser,4},*table=&script;
    static AI_tdstIntelligence response={&table,laser,laser+1,NULL};
    int result=0;
    unsigned j;
    for (j=0;j<24;j++) {
        const OsoGlobSite *s=oso_glob_sites+j;
        if (id!=s->id || phase!=s->phase || rule!=s->rule) continue;
        if (phase<0) {
            assert(id==38 && phase==-2);
            g_p_stIntelligence=a[id].mind.p_stReflex=&response;
            g_ucNRule=rule;
            laser[1]=(AI_tdstComport){rules[j],s->count};
            return oso_glob_rule(a+id,&response,trees[j],&result,1);
        }
        state(id,phase==4 && id==74 ? 6 : 1,(unsigned)phase,rule);
        a[id].c[phase-1]=(AI_tdstComport){rules[j],s->count};
        return oso_glob_rule(a+id,&a[id].ai,trees[j]+resume,&result,!resume);
    }
    assert(0);
    return -2;
}

/* The fixture supplies the interpreter's false-branch F60 write. Verify
 * the selector only changes n25, including before C48 can possibly pass. */
static int selected,interrupt;
static void flower_eval(struct Actor *x,AI_tdstNodeInterpret *n)
{
    unsigned i;
    unsigned char before[60];
    memcpy(before,x->data.bytes,sizeof before);
    assert(x==a+86 && n==trees[25] && oso_glob_running==x);
    if (interrupt) a[2].platform=NULL;
    for (i=0;i<62;i++) {
        void *object=oso_glob_operand(x,n+i);
        assert(object==(i==25 && selected ? &a[selected].obj : NULL));
    }
    assert(!oso_glob_operand(x,n+25) && !memcmp(before,x->data.bytes,sizeof before));
    if (!selected && a[1].platform!=x)
        memcpy(x->data.bytes+56,&GAM_g_ulAccumulatedTime,4);
}

/* Deliberately narrow callback seam: exercise resolved operands, observed
 * outcomes and edge ordering. No actor, map or save engine is linked. */
static void fn_p_stIntelligenceEvalTreeEngine(struct Actor *x,AI_tdstNodeInterpret *tree,int *value)
{
    OsoGlobRun *r=oso_glob_run;
    AI_tdstNodeInterpret *n=r->nodes;
    if (x==a+86) { flower_eval(x,tree); return; }
    assert(x==oso_glob_running && r->body.so==a+expected && tree>=n);
    assert(!oso_glob_operand(a+4,n+3));
    *value=1;
    if (x==a+46) {
        assert(oso_glob_operand(x,n+4)==&a[expected].obj);
        assert(oso_glob_operand(x,n+7)==&a[expected].obj);
        assert(!oso_glob_operand(x,n+12));
        if (mode==1) {
            int replay=r->site->phase==2;
            unsigned long before=x->st.ulCustomBits;
            x->st.ulCustomBits|=GAM_C_CustBitAIUser1;
            oso_glob_bit(x,x,n+16,before,x->st.ulCustomBits);
            assert(!r->raised);
            oso_glob_bit(x,x,n+(replay ? 20 : 17),before,x->st.ulCustomBits);
            if (replay) a[82].st.ulCustomBits&=~(unsigned long)GAM_C_CustBitNoAI;
            else x->st.ulCustomBits|=GAM_C_CustBitNoAI;
        }
    } else if (x==a+74 && r->site->phase==6) {
        assert(oso_glob_operand(x,n+8)==&a[expected].obj);
        assert(oso_glob_operand(x,n+21)==&a[expected].obj);
        assert(oso_glob_operand(x,n+110)==&a[expected].obj);
        assert(!oso_glob_operand(x,n+77) && !oso_glob_operand(x,n+120));
        if (mode==2) { a[expected].st.ulCustomBits=0x12000; edge(6,4,1); }
    } else if (x==a+74) {
        assert(oso_glob_operand(x,n+1038)==&a[expected].obj);
        assert(oso_glob_operand(x,n+1053)==&a[expected].obj);
        assert(!oso_glob_operand(x,n+997) && !oso_glob_operand(x,n+994));
        oso_glob_signal(x,n+869,&a[75].obj,99);
        oso_glob_signal(x,n+870,&a[79].obj,99);
        assert(!oso_glob.signal);
        oso_glob_signal(x,n+870,&a[75].obj,99);
    } else if (x==a+75) {
        assert(oso_glob_operand(x,n+108)==&a[expected].obj);
        assert(oso_glob_operand(x,n+110)==&a[expected].obj);
        assert(!oso_glob_operand(x,n+103));
        oso_glob_request(x,n+113,n[112].uParam.szString);
        assert(!oso_glob.consumed);
        keys[35]|=1u<<22; keys[30]|=1u<<17; /* positive observer inputs only */
        oso_glob_saved(x,n+111,&a[1].obj,a[1].st.ucHitPoints);
        oso_glob_request(x,n+113,n[112].uParam.szString);
        assert(!oso_glob.consumed);
        oso_glob_saved(x,n+111,&a[expected].obj,a[expected].st.ucHitPoints);
        oso_glob_request(x,n+113,n[112].uParam.szString);
    } else {
        unsigned k;
        for (k=0;k<r->site->length;k++) {
            void *result=oso_glob_operand(x,n+k);
            if (result) assert(result==&a[expected].obj);
        }
        assert(r->reads && (r->site->id!=30 || r->reads==2));
    }
}

static long answer(int page,int held)
{
    state(73,2,3,1);
    a[73].data.bytes[1025]=(char)page;
    a[73].data.bytes[1024]=(char)held;
    return oso_glob_button(a+73,actions+21,speaker+39,0,1);
}
static void route_observations(void)
{
    static AI_tdstNodeInterpret n[12];
    static Rule ruleset[3]={{n},{NULL},{n}};
    int id;
    link(36,1,4,23);
    for (id=23;id<=36;id+=13) {
        int k=id==23 ? 7 : 8;
        state(id,id==23 ? 1 : 2,id==23 ? 5 : 4,1);
        a[id].c[id==23 ? 4 : 3]=(AI_tdstComport){ruleset,1};
        n[k].eType=4; n[k].uParam.lValue=174;
        n[k+1].eType=n[k+2].eType=12;
        n[k+1].uParam.lValue=28; n[k+2].uParam.lValue=1;
        a[id].st.ulCustomBits=GAM_C_CustBitAIUser1;
        oso_glob_bit(a+id,a+id,n+k+2,0,GAM_C_CustBitAIUser1);
        assert(route==(id==23 ? 0u : 1u));
        oso_glob_bit(a+id,a+id,n+k+3,0,GAM_C_CustBitAIUser1);
    }
    state(32,3,5,3);
    a[32].c[4]=(AI_tdstComport){ruleset,3};
    n[0].eType=4; n[0].uParam.lValue=139; n[1].uParam.lValue=11;
    oso_glob_retired(a+32,n+2,&a[32].obj);
    assert(route==3);
    a[32].st.ucMiscFlags=GAM_C_DesactivateAtAll;
    oso_glob_retired(a+32,n+2,&a[31].obj);
    assert(route==3);
    oso_glob_retired(a+32,n+2,&a[32].obj);
    assert(route==7 && !oso_glob.started && !oso_glob.replay);
}
static int flower_poll(unsigned long now,int seat)
{
    int value=0;
    selected=seat;
    GAM_g_ulAccumulatedTime=now;
    ++GAM_g_ulEngineTrameNumber;
    oso_glob_flower_tick();
    return oso_glob_rule(a+86,&a[86].ai,trees[25],&value,1);
}

static void spawn(int cursor)
{
    oso_glob_flower_spawn(a+27,&a[12].obj,a+86,trees[24]+cursor);
}

static void flower_test(void)
{
    struct Actor *x=a+86,*model=a+12;
    AI_tdstNodeInterpret *n=trees[24],*wait=trees[25];
    unsigned i;
    int value=0;
    roster=15;
    actor(12,11,11,"ALW_Fleur",8,9,60);
    actor(86,11,11,"pooled",8,9,60);
    model->obj.h_StandardGame=&model->st;
    model->ai.p_p_stScriptAI=x->ai.p_p_stScriptAI;
    model->mem.p_p_stDsgVar=x->mem.p_p_stDsgVar;
    x->st.ucMiscFlags|=GAM_C_Always;
    model->st.ucMiscFlags|=GAM_C_Always;
    x->st.otObjectPersonalType=C_AlwaysObjectType+1;
    x->ulTypeOfLinkedObject=HIE_C_ulActor;
    x->hGlobalMatrix=x;
    generators[1]=a+27;
    oso_shots[1].serial=701;
    oso_shots[1].allocated=GAM_g_ulEngineTrameNumber;
    n[13].uParam.p_stEngObjValue=&model->obj;
    n[27].uParam.p_stModel=n[34].uParam.p_stModel=x->mind.p_stAIModel=model->mind.p_stAIModel=x->c;
    a[27].c[3]=(AI_tdstComport){rules[24],1};
    n[47].uParam.pComport=a[27].c+2;
    x->c[2]=(AI_tdstComport){rules[25],1};
    wait[57].uParam.pComport=x->c+1;
    for (i=0;i<2;i++) {
        link(27,1+i,4+4*i,80+i);
        link(86,i,4*i,80+i);
        x->fields[i].eDsgVarTypeId=a[27].fields[i+1].eDsgVarTypeId=eDsgVarType_WayPoint;
    }
    x->fields[6]=(AI_tdstDsgVarInfo){48,7};
    x->fields[8]=(AI_tdstDsgVarInfo){56,5};
    state(27,1,1,1); spawn(20); assert(!oso_flower.child);
    state(27,2,4,1);
    spawn(19); assert(!oso_flower.child);
    ++n[12].uParam.lValue; spawn(20); assert(!oso_flower.child); --n[12].uParam.lValue;
    n[34].uParam.p_stModel=NULL; spawn(20); assert(!oso_flower.child); n[34].uParam.p_stModel=x->c;
    ++oso_shots[1].allocated; spawn(20); assert(!oso_flower.child); --oso_shots[1].allocated;
    oso_shots[1].seat=2; spawn(20); assert(!oso_flower.child); oso_shots[1].seat=0;
    spawn(20); assert(oso_flower.child==x && oso_flower.serial==701);
    state(27,4,3,1);
    state(86,7,3,1);
    assert(!flower_poll(100,0)); /* native d4 still absent */
    link(27,4,12,86);
    assert(!oso_glob_rule(x,&x->ai,wait+25,&value,0));
    assert(!oso_glob_rule(x,&x->ai,n,&value,1));
    ++wait[33].uParam.lValue; assert(!flower_poll(200,0)); --wait[33].uParam.lValue;
    ++wait[26].uParam.lValue; assert(!flower_poll(220,0)); --wait[26].uParam.lValue;
    ++wait[36].uParam.lValue; assert(!flower_poll(240,0)); --wait[36].uParam.lValue;
    x->fields[8].ulOffsetInDsgMem=52; assert(!flower_poll(260,0)); x->fields[8].ulOffsetInDsgMem=56;
    memcpy(x->data.bytes,a[27].data.bytes+8,4); assert(!flower_poll(280,0));
    memcpy(x->data.bytes,a[27].data.bytes+4,4);
    wait[57].uParam.pComport=x->c; assert(!flower_poll(300,0)); wait[57].uParam.pComport=x->c+1;
    wait[25].uParam.p_stEngObjValue=&a[2].obj; assert(!flower_poll(400,0));
    wait[25].uParam.p_stEngObjValue=&a[1].obj;
    state(86,3,2,1); assert(!flower_poll(500,0)); state(86,6,3,1);
    g_ucIsInMacro=1; assert(!flower_poll(600,0)); g_ucIsInMacro=0;
    a[1].complex=a[2].complex=a[3].complex=1;
    a[2].platform=x; assert(flower_poll(700,0) && !oso_flower.rider.seat);
    a[2].hFatherDyn=x; a[2].platform=NULL; assert(flower_poll(800,0) && !oso_flower.rider.seat);
    a[2].platform=x; fresh=2; assert(flower_poll(900,0) && !oso_flower.rider.seat); fresh=0;
    deaths=2; assert(flower_poll(1000,0) && !oso_flower.rider.seat); deaths=0;
    a[2].staged=1; assert(flower_poll(1010,0) && !oso_flower.rider.seat); a[2].staged=0;
    roster=13; assert(flower_poll(1020,0) && !oso_flower.rider.seat); roster=15;
    connections[2]=0; assert(flower_poll(1030,0) && !oso_flower.rider.seat); connections[2]=12;
    assert(flower_poll(1040,0) && flower_poll(1056,2));
    memset(x->data.bytes+56,0,4); /* stale native d8 may not carry over */
    assert(flower_poll(2000,0) && oso_flower.rider.seat==2);
    assert(flower_poll(2016,2) && flower_poll(3499,2) && flower_poll(3500,2));
    assert(oso_ly_value(&x->mind,8,56,5,2000) && x->ai.p_stCurrentComport==x->c+2);
    generations[2]=13; assert(flower_poll(3550,0) && !oso_flower.rider.seat);
    generations[2]=21; assert(flower_poll(3600,0) && flower_poll(3616,2));
    generations[2]=22; assert(flower_poll(3650,0) && flower_poll(3666,2));
    owners[1]=7; assert(flower_poll(3700,0) && flower_poll(3716,2));
    ++connections[2]; assert(flower_poll(3800,0) && flower_poll(3816,2));
    interrupt=1; assert(flower_poll(3900,0) && !oso_flower.rider.seat); interrupt=0;
    a[2].platform=x; assert(flower_poll(4000,0) && flower_poll(4016,2));
    a[2].platform=NULL; oso_glob_flower_tick(); a[2].platform=x;
    assert(flower_poll(5500,0) && flower_poll(5516,2)); /* detached between AI polls */
    a[3].platform=a[3].hFatherDyn=x; assert(flower_poll(5600,2));
    a[2].platform=NULL; assert(flower_poll(5700,0) && flower_poll(5716,3));
    a[1].platform=a[1].hFatherDyn=x; assert(flower_poll(5800,0) && !oso_flower.rider.seat);
    a[1].platform=NULL; a[1].hFatherDyn=&world;
    assert(flower_poll(5900,0) && flower_poll(5916,3));
    ++oso_shots[1].serial; assert(!flower_poll(6000,0) && !oso_flower.child);
    state(27,2,4,1); oso_shots[1].allocated=GAM_g_ulEngineTrameNumber;
    generators[1]=a+35; spawn(20); assert(!oso_flower.child);
    generators[1]=a+27; spawn(20); assert(oso_flower.serial==702 && !oso_flower.rider.seat);
    state(27,4,3,1); state(86,7,3,1); assert(flower_poll(6040,0) && flower_poll(6056,3));
    oso_glob_reset(); assert(!oso_flower.child && !oso_flower.rider.seat);
    state(86,7,3,1); assert(!flower_poll(6100,0));
    for (i=1;i<=3;i++) { a[i].hFatherDyn=&world; a[i].platform=NULL; }
    generations[2]=12; owners[1]=2;
    puts("PASS isolated GLob_10 F66, serial, I3 n25, support, native d8 baseline and lease changes");
}

static void attack_test(void)
{
    unsigned id,j,seat,flags;
    roster=15;
    a[1].fields[78]=(AI_tdstDsgVarInfo){502,eDsgVarType_Boolean};
    oso_enemy.pirate=1;
    for (id=31;id<=32;id++) for (j=0;j<2;j++) {
        const OsoGlobSite *s=oso_glob_attacks+j;
        AI_tdstNodeInterpret *n=trees[26+j],*field=n+8+j;
        struct Actor *guard=oso_enemy.actor=a+id;
        guard->st.ucHitPoints=guard->st.ucHitPointsMax=15;
        guard->c[s->phase-1]=(AI_tdstComport){rules[26+j],3};
        state(id,1,s->phase,s->rule);
        for (seat=1;seat<=4;seat++) for (flags=0;flags<4;flags++) {
            struct Actor *source;
            oso_enemy.target=a+seat;
            a[1].data.bytes[502]=(char)(flags>>1);
            a[seat].data.bytes[502]=(char)(flags&1);
            source=oso_glob_attack_target(guard,a+1,field);
            assert(source==a+seat && source->mem.p_cDsgMemBuffer[502]==(int)(flags&1));
            assert(seat==1 || a[1].data.bytes[502]==(int)(flags>>1));
            assert(guard->st.ucHitPoints==15 && !guard->st.ulCustomBits);
            a[seat].data.bytes[502]=0;
        }
        oso_enemy.target=a+2;
#define NATIVE() assert(oso_glob_attack_target(guard,a+1,field)==a+1)
        assert(oso_glob_attack_target(guard,a+3,field)==a+3);
        assert(oso_glob_attack_target(guard,a+1,field-1)==a+1);
        ++field->uParam.lValue; NATIVE(); --field->uParam.lValue;
        field[-1].uParam.p_stEngObjValue=&a[3].obj; NATIVE(); field[-1].uParam.p_stEngObjValue=&a[1].obj;
        ++field[1].uParam.lValue; NATIVE(); --field[1].uParam.lValue;
        ++a[1].fields[78].ulOffsetInDsgMem; NATIVE(); --a[1].fields[78].ulOffsetInDsgMem;
        oso_enemy.spatial_only=1; NATIVE(); oso_enemy.spatial_only=0;
        oso_enemy.actor=a+30; NATIVE(); oso_enemy.actor=guard;
        g_ucIsInMacro=1; NATIVE(); g_ucIsInMacro=0;
        ++g_ucNRule; NATIVE(); --g_ucNRule;
        guard->ai.p_stCurrentComport=guard->c+3; NATIVE(); state(id,1,s->phase,s->rule);
        guard->st.ucHitPoints=0; NATIVE();
        a[2].st.ucHitPoints=0; guard->st.ucHitPoints=15; NATIVE(); a[2].st.ucHitPoints=12;
        generations[2]=13; NATIVE(); generations[2]=12;
        deaths=2; NATIVE(); deaths=0;
        fresh=2; NATIVE(); fresh=0;
        guest=1; NATIVE(); guest=0;
        paused=1; NATIVE(); paused=0;
        g_stEngineStructure.szLevelName="GLob_20"; NATIVE(); g_stEngineStructure.szLevelName="GLob_10";
#undef NATIVE
        guard->st.ucHitPoints=guard->st.ucHitPointsMax=0;
    }
    memset(&oso_enemy,0,sizeof oso_enemy);
    a[1].data.bytes[502]=0;
    assert(attack_reads==48);
    puts("PASS GLob_10 #31/#32 beam and melee d78: reaction target, contradictory flags, native fallbacks");
}

static void mast_test(void)
{
    struct Actor *mast=a+25;
    unsigned long frozen=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility;
    int value=0;
    roster=15;
    a[1].x=a[3].x=a[4].x=145;
    a[2].x=12.4f; a[2].z=-4.4f;
    mast->st.ulCustomBits=frozen;
    mast->fields[6]=(AI_tdstDsgVarInfo){34,eDsgVarType_Boolean};
    mast->fields[10]=(AI_tdstDsgVarInfo){32,eDsgVarType_Boolean};
    state(25,1,4,1);
    assert(oso_glob_due(mast) && oso_glob_due(mast));
    /* A scheduled poll isn't a hit. No operand dispatch or state changes. */
    assert(!oso_glob_rule(mast,&mast->ai,speaker,&value,1));
    assert(mast->ai.p_stCurrentComport==mast->c+3 && mast->st.ulCustomBits==frozen &&
           !mast->data.bytes[32] && !mast->data.bytes[34] && !oso_glob_running && !route);
    guest=1; assert(!oso_glob_due(mast)); guest=0;
    paused=1; assert(!oso_glob_due(mast)); paused=0;
    oso_cut=1; assert(!oso_glob_due(mast)); oso_cut=0;
    deaths=2; assert(!oso_glob_due(mast)); deaths=0;
    fresh=2; assert(!oso_glob_due(mast)); fresh=0;
    generations[2]=0; assert(!oso_glob_due(mast)); generations[2]=12;
    a[2].z=-16; assert(!oso_glob_due(mast)); a[2].z=0;
    a[2].x=20; assert(!oso_glob_due(mast)); a[2].x=12;
    a[1].x=5; assert(!oso_glob_due(mast)); a[1].x=145;
    mast->st.ulCustomBits=GAM_C_CustBitUnseenFrozen; assert(!oso_glob_due(mast));
    mast->st.ulCustomBits=frozen|GAM_C_CustBitNoAI; assert(!oso_glob_due(mast));
    mast->st.ulCustomBits=frozen;
    mast->st.ucMiscFlags|=GAM_C_TooFar; assert(!oso_glob_due(mast)); mast->st.ucMiscFlags=14;
    mast->name="OLP_Pied_Mat"; assert(!oso_glob_due(mast)); mast->name="ZOR_Mat";
    mast->data.bytes[34]=1; assert(!oso_glob_due(mast)); mast->data.bytes[34]=0;
    state(25,4,2,1); assert(!oso_glob_due(mast)); /* ordinary fall */
    state(25,1,3,1); assert(!oso_glob_due(mast)); /* already down at load */
    state(25,2,3,1); assert(oso_glob_due(mast));
    assert(!oso_glob_rule(mast,&mast->ai,speaker,&value,1));
    mast->data.bytes[32]=1; assert(!oso_glob_due(mast));
    puts("PASS GLob_10 unseen mast: guest I4 poll and post-fall I3, native dispatch only");
}

int main(void)
{
    configure();
    attack_test();
    flower_test();
    mast_test();
    roster=15; a[1].x=100; a[2].x=2; a[3].x=1; a[4].x=2; expected=3;
    a[27].st.ulCustomBits=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility;
    assert(oso_glob_due(a+27) && !oso_glob_due(a+32));
    assert(run(30,2,1,0)==1 && !a[23].st.ulCustomBits);
    assert(run(35,1,1,2)==1 && !a[36].st.ulCustomBits);
    assert(run(35,2,4,0)==1 && run(35,3,2,0)==1 && run(35,16,1,0)==1);
    a[35].ai.p_stCurrentSchedule=speaker;
    assert(run(35,17,2,0)==1);
    a[35].ai.p_stCurrentSchedule=NULL;
    a[3].z=50;
    assert(run(38,-2,1,0)==1 && run(35,4,5,0)==1 && run(27,2,1,0)==1);
    expected=2;
    assert(run(35,2,4,0)==1 && run(30,2,1,0)==1);
    a[3].z=0;
    fresh=4; expected=2;
    assert(run(27,2,1,0)==1 && run(28,2,1,0)==1 && run(29,2,1,0)==1);
    roster=8; expected=4;
    assert(run(38,2,1,0)==1);
    guest=1; assert(!run(46,3,1,0)); guest=0;
    paused=1; assert(run(46,3,1,0)<0); paused=0;
    assert(run(46,2,1,0)<0);
    deaths=8; assert(run(46,3,1,0)<0); deaths=0;
    generations[4]=13; assert(run(46,3,1,0)<0); generations[4]=14;
    a[4].st.ucHitPoints=0; assert(run(46,3,1,0)<0); a[4].st.ucHitPoints=10;
    roster=14; fresh=0; reflex[3].p_stCurrentComport=rc+2;
    expected=2; edge(1,6,4);
    assert(run(46,3,1,0)==1 && !oso_glob.started);
    trees[20][5].uParam.lValue=0;
    assert(run(46,3,1,0)<0);
    trees[20][5].uParam.lValue=0x41a00000;
    link(46,0,0,31); assert(run(46,3,1,0)<0); link(46,0,0,32);
    mode=1; a[32].st.ucMiscFlags=0; a[32].st.ucHitPoints=0;
    assert(run(46,3,1,0)==1 && !oso_glob.started); /* no retirement */
    a[46].st.ulCustomBits=0;
    route_observations();
    assert(run(46,3,1,0)==1 && oso_glob.started && !oso_glob_replay() && !oso_cut);
    mode=2; a[4].x=0;
    assert(run(74,6,1,84)<0);
    trees[21][77].uParam.p_stEngObjValue=&a[4].obj;
    assert(run(74,6,1,0)<0);
    trees[21][77].uParam.p_stEngObjValue=&a[1].obj;
    assert(run(74,6,1,83)==1 && oso_glob_prompt()==99 && !a[1].st.ulCustomBits);
    ++generations[2]; assert(run(74,4,3,0)<0 && !answer(7,1) && !calls); --generations[2];
    assert(!answer(6,1) && !answer(7,0) && !calls && !answer(7,1));
    approvals=roster; a[74].data.bytes[4128]=5; assert(!answer(7,1));
    a[74].data.bytes[4128]=6;
    assert(answer(7,1) && !answer(7,1) && answer(8,1) && !answer(9,1));
    assert(!oso_glob_button(a+74,actions+20,NULL,1,1));
    assert(oso_glob_button(a+73,actions+20,NULL,1,1));
    a[75].st.ucHitPointsMax=99;
    assert(run(75,2,1,0)<0 && !keys[35]);
    assert(run(74,4,3,0)==1 && oso_glob.signal);
    edge(4,2,3); assert(!oso_cut);
    a[46].st.ulCustomBits=GAM_C_CustBitNoAI; /* #74 I2r6 clears gate */
    a[75].data.bytes[4]=99;
    assert(run(75,2,1,0)==1 && oso_glob.consumed && !oso_glob_replay());
    assert(run(75,2,1,0)<0 && !oso_glob_running);
    oso_glob_reset();
    assert(!oso_glob_replay());
    a[46].st.ulCustomBits=0; expected=4; mode=0;
    assert(run(46,3,1,0)<0 && run(46,2,1,0)==1 && !oso_glob_replay());
    a[82].st.ulCustomBits=GAM_C_CustBitNoAI; mode=1;
    assert(run(46,2,1,0)==1 && !a[82].st.ulCustomBits);
    assert(oso_glob_replay() && !oso_glob.started);
    keys[35]=0; assert(!oso_glob_replay());
    puts("PASS isolated x86 Globox operand, guard, THX, vote, native signal, request and replay fixture");
    return 0;
}
