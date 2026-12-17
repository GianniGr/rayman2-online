/* Standalone interpreter-boundary fixture. The fake engine, never the
 * adapter, supplies ZDE results and executes native mailbox/bit writes. */
#include <assert.h>
#include <stdio.h>
#include "oso_interaction_policy.h"
#define RAYMAN2_REGRESS 1
#ifndef _WIN32
#define _stricmp strcmp
#endif
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitCollectable=128,E_EM_ModePlaying=1,
       eDsgVarType_Boolean=0,eDsgVarType_0To255=2,eDsgVarType_Perso=9 };
typedef struct Node AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *root; } Rule;
typedef struct { Rule *init; } AI_tdstMacro;
typedef struct { unsigned rule,count; Rule root; void *p_stCurrentComport; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ucNbDsgVar,ulSize; AI_tdstDsgVarInfo *p_stDsgVarInfo; } AI_tdstDsgVar;
typedef struct { char *p_cDsgMemBuffer; AI_tdstDsgVar **p_p_stDsgVar; } AI_tdstDsgMem;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
} AI_tdstMind;
typedef struct { AI_tdstMind *mind; void *h_3dData; } tdstEngineObject;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ulCustomBits;
    HIE_tdstSuperObject *self;
} Standard,*MS_tdxHandleToStandardGame;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn;
    void *hGlobalMatrix;
    Standard st;
    tdstEngineObject object;
    AI_tdstMind mind;
    AI_tdstIntelligence ai,reflex;
    AI_tdstDsgVarInfo fields[115];
    AI_tdstDsgVar schema,*vars;
    AI_tdstDsgMem mem;
    char data[32];
};
struct Node {
    unsigned ucDepth,eType;
    union { long lValue; tdstEngineObject *p_stEngObjValue; AI_tdstMacro *p_stMacro; } uParam;
};
static HIE_tdstSuperObject world,heroes[4],balls[3],sockets[3],gate,*gp_stDynamicWorld=&world;
static struct {
    const char *szLevelName;
    int eEngineMode;
    HIE_tdstSuperObject *g_hMainActor;
} g_stEngineStructure={"Plum_10",1,heroes};
static unsigned long GAM_g_ulEngineTrameNumber=100,owners[]={10,20,30,40};
static uint64_t leases[]={1,2,3,4};
static unsigned active=15,dead,fresh,client,locked,busy,contacts,queried,zone=1,calls;
static OsoModuleHold oso_modules[4];
static OsoCarried oso_carried;
#define getenv(key) (active ? "on" : NULL)
#define oso_std(a) (&(a)->st)
#define fn_h_StandardGameGetSuperObject(s) ((s)->self)
#define HIE_fn_hGetSuperObjectObject(a) (&(a)->object)
#define oso_mushroom_mind(o) ((o)->mind)
#define oso_mushroom_table(a,n) ((a)->count==(n))
#define oso_mushroom_private(a,b) ((a)->mind!=(b)->mind)
#define oso_barrel_rule(a) ((int)(a)->rule)
#define oso_actor_generation(s) leases[(s)-1]
#define oso_owner_id(i) owners[i]
#define oso_seat() client
#define oso_control_sequence() locked
#define oso_party_paused() 0
#define oso_scene_active() 0
#define oso_team_wipe() 0
#define oso_reconnecting() 0
#define AI_M_GetRules(a) ((a)->root.root)
#define AI_M_GetNbRules(a) ((a)->root.root!=NULL)
#define AI_M_GetRuleN(a,i) (&(a)->root)
#define AI_M_GetNodeInterpret(r) ((r)->root)
#define AI_M_GetMacroInitTree(m) ((m)->init)
static void oso_type_label(char *name,long id,int model)
{
    assert(model);
    strcpy(name,id==28 || id==43 || id==22 ? "SUN_magic_key" : "SUN_magie_simpl");
}
static HIE_tdstSuperObject *oso_player_actor(unsigned s)
{
    return active&(1u<<(s-1)) ? heroes+s-1 : NULL;
}
static unsigned oso_interaction_seat(HIE_tdstSuperObject *a)
{
    unsigned i;
    for (i=1;i<=4;++i) if (a==oso_player_actor(i)) return i;
    return 0;
}
static int oso_mushroom_live(unsigned s,HIE_tdstSuperObject *a)
{
    return a && a==oso_player_actor(s) && !((fresh|dead)&(1u<<(s-1))) &&
        owners[s-1] && leases[s-1] && (a->st.ucMiscFlags&4);
}
static int oso_has_interaction(HIE_tdstSuperObject *a)
{
    return (busy&(1u<<(a-heroes)))!=0;
}
static int fn_bThisZdeFromOneVsThisZdeFromTwo(HIE_tdstSuperObject *ball,unsigned m1,unsigned c1,
                                               HIE_tdstSuperObject *a,unsigned m2,unsigned c2)
{
    unsigned bit=1u<<(a-heroes);
    assert((ball>=balls && ball<balls+3) && !m1 && !m2 && c1==1 && c2==zone);
    assert(!(queried&bit));
    queried|=bit;
    return contacts&bit;
}
static void oso_combat_react(HIE_tdstSuperObject *a);
#include "oso_plum_keys.h"
float fn_xExtendedDistanceBetweenPerso(HIE_tdstSuperObject *so,HIE_tdstSuperObject *h,unsigned char flags)
{
    assert(so==&gate && flags==0x83);
    return h==heroes+3 ? 59.9f : 60.0f;
}

#define NODE(d,k,v) (AI_tdstNodeInterpret){d,k,{v}}
static AI_tdstNodeInterpret search[32],body[28],hold[6],release[146],aim[30];
static Rule init={body};
static AI_tdstMacro macro={&init};
static HIE_tdstSuperObject *expected;
static int event;
enum { PASS,CONTACT,TAKE,COPY,THROW,DROP,STALE,AIM,WAIT,FLIGHT,BAD_NODE,NO_COPY,TRIGGER,RECEIVE };

static void setup(HIE_tdstSuperObject *a,int id,int family,int model)
{
    int hero=!family,ball=family==23 || family==32 || family==16;
    *a=(HIE_tdstSuperObject){0};
    a->hFatherDyn=&world;
    a->hGlobalMatrix=a;
    a->st=(Standard){id-1,family,model,6,ball ? 128u : 0u,a};
    a->object=(tdstEngineObject){&a->mind,a};
    a->mind=(AI_tdstMind){&a->ai,&a->reflex,&a->mem};
    a->ai=(AI_tdstIntelligence){hero ? 2u : ball ? 5u : 2u,hero ? 46u : ball ? 5u : 3u,
                                {ball ? search : aim},a};
    a->reflex=(AI_tdstIntelligence){hero ? 4u : 1u,hero ? 16u : 3u,{release},a};
    a->schema=(AI_tdstDsgVar){hero ? 115u : ball ? 29u : 3u,sizeof a->data,a->fields};
    a->vars=&a->schema;
    a->mem=(AI_tdstDsgMem){a->data,&a->vars};
    a->fields[hero ? 9 : 0]=(AI_tdstDsgVarInfo){0,2,0};
    a->fields[hero ? 80 : 1]=(AI_tdstDsgVarInfo){1,2,0};
    if (hero) a->fields[59]=(AI_tdstDsgVarInfo){8,9,0};
    if (ball) {
        a->fields[0]=(AI_tdstDsgVarInfo){0,0,0};
        a->data[0]=id!=24;
        a->data[1]=id==74 || id==95 || id==44 ? 2 : 0;
    }
    if (!hero && !ball) {
        a->fields[2]=(AI_tdstDsgVarInfo){2,0,0};
        a->data[0]=id==35 || id==29 || id==60 ? 2 : 0;
        a->data[1]=1; a->data[2]=id!=25;
    }
}

static void reset(void)
{
    unsigned i;
    oso_plum_key_forget(NULL);
    for (i=0;i<4;++i) setup(heroes+i,1,0,0);
    setup(balls,46,23,28);
    setup(balls+1,74,23,28);
    setup(sockets,73,20,24);
    setup(sockets+1,35,20,24);
    memset(oso_modules,0,sizeof oso_modules);
    memset(&oso_carried,0,sizeof oso_carried);
    active=15;
    fresh=dead=busy=locked=client=0;
    zone=1;
    hold[0]=NODE(1,4,158);
    hold[1]=NODE(2,23,0);
    hold[1].uParam.p_stEngObjValue=&heroes->object;
    hold[2]=NODE(2,18,14);
    aim[13]=aim[18]=NODE(6,23,0);
    aim[13].uParam.p_stEngObjValue=aim[18].uParam.p_stEngObjValue=&heroes->object;
    aim[14]=aim[19]=NODE(6,11,9);
}

static void run(HIE_tdstSuperObject *so,int op)
{
    event=op;
    oso_plum_key_react(so);
    assert(!oso_plum_key_running && !oso_key_turn);
}

static void search_key(HIE_tdstSuperObject *ball,unsigned mask,unsigned winner)
{
    contacts=mask;
    queried=0;
    expected=winner ? heroes+winner-1 : NULL;
    run(ball,CONTACT);
}

static void oso_combat_react(HIE_tdstSuperObject *a)
{
    HIE_tdstSuperObject *ball;
    AI_tdstNodeInterpret cmd[5],*n;
    unsigned i;
    long result;
    int refused;
    ++calls;
    if (event==PASS) return;
    assert(a==oso_plum_key_running);
    if (event==TRIGGER) {
        assert(oso_plum_key_ref(a,aim+3,&heroes->object)==&heroes[3].object);
        assert(oso_plum_key_ref(a,aim+13,&heroes->object)==&heroes->object);
    } else if (event==RECEIVE) {
        assert(a==balls || a==balls+2);
        assert(!oso_key_reject_candidate(a,sockets+(a-balls),1ul<<30));
        assert(oso_key_reject_candidate(a,sockets+(a==balls ? 2 : 0),1ul<<30));
        assert(!oso_key_reject_candidate(a,sockets+1,1ul<<30)); /* repel blue */
        assert(oso_key_reject_candidate(a,sockets+(a-balls),1ul<<5));
    } else if (event==CONTACT || event==BAD_NODE) {
        n=body+14+zone;
        search[9+zone]=NODE(3,39,0);
        search[9+zone].uParam.p_stMacro=&macro;
        n[-5]=NODE(4,1,15); n[-4]=NODE(5,0,11); n[-3]=NODE(5,12,1);
        n[-2]=n[3]=n[8]=NODE(5,23,0);
        n[-2].uParam.p_stEngObjValue=n[3].uParam.p_stEngObjValue=n[8].uParam.p_stEngObjValue=&heroes->object;
        n[-1]=NODE(5,12,zone); n[0]=NODE(2,0,8);
        n[1]=n[6]=NODE(3,2,11); n[2]=n[7]=NODE(4,2,12);
        n[4]=NODE(5,11,80); n[5]=NODE(4,12,3-zone);
        n[9]=NODE(5,11,event==BAD_NODE ? 58 : 59); n[10]=NODE(4,0,11); n[11]=NODE(0,8,0);
        assert(oso_plum_key_zde(a,n,a,heroes,1,zone,&result));
        if (event==BAD_NODE) { assert(!result); return; }
        assert(!!expected==!!result);
        if (!result) return;
        assert(!oso_plum_key_skip(a,n+1));
        assert(oso_plum_key_ref(a,n+3,&heroes->object)==&expected->object);
        expected->data[1]=(char)(3-zone);
        assert(!oso_plum_key_skip(a,n+6));
        assert(oso_plum_key_ref(a,n+8,&heroes->object)==&expected->object);
        memcpy(expected->data+8,&a,sizeof a);
    } else if (event==TAKE || event==THROW || event==DROP || event==STALE) {
        ball=oso_key_item(&a->mind);
        assert(ball);
        if (event==TAKE) { a->ai.rule=29; a->reflex.rule=13; a->data[1]=0; a->data[0]=7; }
        cmd[0]=NODE(2,2,24); cmd[1]=NODE(3,11,59); cmd[2]=NODE(3,4,174);
        cmd[3]=NODE(4,12,8); cmd[4]=NODE(4,12,event!=TAKE);
        refused=oso_plum_key_skip(a,cmd);
        assert(refused==(event==STALE));
        if (!refused) ball->st.ulCustomBits=event==TAKE ? 0 : 128;
        cmd[2]=NODE(3,4,233);
        assert(oso_plum_key_skip(a,cmd)==refused);
        if (event==DROP) memset(a->data+8,0,sizeof a);
    } else if (event==AIM) {
        for (i=13;i<=18;i+=5)
            assert(oso_plum_key_ref(a,aim+i,&heroes->object)==&expected->object);
        assert(oso_plum_key_ref(a,aim+14,&heroes->object)==&heroes->object);
    } else if (event==COPY || event==NO_COPY) {
        a->ai.rule=4; a->ai.root.root=hold; a->reflex.rule=2;
        assert(!oso_plum_key_skip(a,hold));
        assert(oso_plum_key_ref(a,hold+1,&heroes->object)==&expected->object);
        if (event==COPY) oso_plum_key_copy(a,expected);
    } else {
        static const unsigned refs[]={19,31,116,121,125,133};
        if (event==WAIT && !strcmp(g_stEngineStructure.szLevelName,"Vulca_10")) {
            unsigned j=(unsigned)(a-balls);
            assert(!oso_key_reject_candidate(a,sockets+j,1ul<<5));
            assert(oso_key_reject_candidate(a,sockets+(j+1)%3,1ul<<5));
            leases[j+1]+=UINT64_C(1)<<32;
            assert(oso_key_reject_candidate(a,sockets+j,1ul<<5));
            leases[j+1]-=UINT64_C(1)<<32;
        }
        for (i=0;i<6;++i) {
            n=release+refs[i];
            *n=NODE(4,23,0);
            n->uParam.p_stEngObjValue=&heroes->object;
            assert(oso_plum_key_ref(a,n,&heroes->object)==&expected->object);
        }
        if (event==FLIGHT) { a->ai.rule=3; a->reflex.rule=1; a->ai.root.root=search; }
    }
}

int main(void)
{
    unsigned s,before,fault;
    for (s=2;s<=4;++s) {
        HIE_tdstSuperObject *a=heroes+s-1;
        reset();
        search_key(balls,1u<<(s-1),s);
        assert(!heroes->data[1] && a->data[1]==2 && !oso_modules[s-1].id);
        run(a,TAKE);
        run(balls,NO_COPY);
        assert(!oso_modules[s-1].id);
        run(balls,COPY);
        assert(oso_module_item_at(oso_modules+s-1,100,leases[s-1],0)==46);
        run(sockets,AIM);
        expected=heroes;
        run(sockets+1,AIM);
        expected=a;
        memcpy(heroes->data+8,a->data+8,sizeof a);
        run(heroes,STALE);
        assert(!balls->st.ulCustomBits);
        run(a,s==3 ? DROP : THROW);
        assert(!oso_modules[s-1].id && oso_carry_status(&oso_carried,46,0)==OSO_RELEASED_FIXED);
        run(balls,WAIT);
        ++GAM_g_ulEngineTrameNumber;
        run(balls,FLIGHT);
        assert(!oso_plum_keys[0].seat && !sockets->st.ulCustomBits);
        GAM_g_ulEngineTrameNumber=100;
    }
    reset();
    search_key(balls,15,1);
    assert(queried==1);
    run(heroes,TAKE);
    run(balls,COPY);
    balls[1].ai.rule=3;
    zone=2;
    search_key(balls+1,15,2);
    assert(heroes[1].data[1]==1 && queried==2);
    run(heroes+1,TAKE);
    run(balls+1,COPY);
    run(sockets+1,AIM);
    assert(oso_modules[0].id==46 && oso_modules[1].id==74);
    reset();
    active=14; dead=2; fresh=4; busy=8;
    search_key(balls,15,0);
    assert(!queried);
    busy=0; locked=1;
    search_key(balls,15,0);
    locked=0;
    run(balls,BAD_NODE);
    assert(!queried);
    heroes[3].data[0]=8;
    search_key(balls,15,0);
    heroes[3].data[0]=0;
    search_key(balls,15,4);
    assert(queried==8);
    ++owners[3];
    oso_plum_key_tick();
    run(heroes+3,STALE);
    assert(!oso_plum_keys[0].seat);
    for (fault=0;fault<6;++fault) {
        reset();
        search_key(balls,2,2);
        run(heroes+1,TAKE);
        run(balls,COPY);
        if (fault==0) active&=~2u;
        if (fault==1) dead=2;
        if (fault==2) leases[1]+=UINT64_C(1)<<32;
        if (fault==3) ++owners[1];
        if (fault==4) oso_plum_key_forget(heroes+1);
        if (fault==5) heroes[1].mem.p_cDsgMemBuffer=heroes->data;
        oso_plum_key_tick();
        active=15; dead=0;
        before=calls;
        run(balls,PASS);
        assert(calls==before && !oso_plum_keys[0].seat && !oso_modules[1].id);
    }
    reset();
    client=2;
    before=calls;
    run(balls,PASS);
    run(sockets,PASS);
    assert(calls==before);
    g_stEngineStructure.szLevelName="Plum_00";
    run(balls,PASS);
    assert(calls==before+1);
    for (int base=2;base<=4;base+=2) {
        reset();
        g_stEngineStructure.szLevelName=oso_plum_key_profiles[base].level;
        for (int j=0;j<(base==2 ? 2 : 3);++j) {
            const OsoPlumKeyProfile *p=oso_plum_key_profiles+base+j;
            setup(balls+j,p->ball,p->family,p->model);
            setup(sockets+j,p->socket,p->receiver,p->receiver_model);
        }
        active=14;
        if (base==4) {
            setup(&gate,22,14,20);
            gate.ai.rule=3; gate.schema.ucNbDsgVar=20;
            gate.fields[8]=(AI_tdstDsgVarInfo){8,2,0}; gate.data[8]=2;
            gate.fields[10]=(AI_tdstDsgVarInfo){10,0,0}; gate.data[10]=1;
            aim[0]=NODE(1,0,0); aim[1]=NODE(2,1,6); aim[2]=NODE(3,3,14);
            aim[3]=NODE(4,23,0); aim[3].uParam.p_stEngObjValue=&heroes->object;
            aim[4]=NODE(3,13,0x42700000); aim[5]=NODE(1,0,8);
            dead=8; before=calls; run(&gate,TRIGGER); assert(calls==before);
            dead=0; run(&gate,TRIGGER); assert(calls==before+1);
            balls->ai.rule=2; balls->reflex.rule=3; balls->st.ulCustomBits=2;
            search_key(balls,14,0); assert(!queried && !oso_plum_keys[4].seat);
            balls->ai.rule=5; balls->reflex.rule=1; balls->st.ulCustomBits=130;
            run(balls,RECEIVE); run(balls+2,RECEIVE);
        }
        for (int j=0;j<(base==2 ? 2 : 3);++j) {
            const OsoPlumKeyProfile *p=oso_plum_key_profiles+base+j;
            balls[j].data[0]^=1; before=calls; run(balls+j,PASS); assert(calls==before);
            balls[j].data[0]^=1;
            search_key(balls+j,14,j+2);
            run(heroes+j+1,TAKE); run(balls+j,COPY); run(sockets+j,AIM);
            assert((int)oso_modules[j+1].id==p->ball);
        }
        for (int j=0;j<(base==2 ? 2 : 3);++j) {
            expected=heroes+j+1;
            run(expected,j ? THROW : DROP); run(balls+j,WAIT); run(balls+j,FLIGHT);
            assert(!oso_plum_keys[base+j].seat && !oso_modules[j+1].id);
        }
        setup(&gate,base==2 ? 27 : 62,base==2 ? 19 : 21,base==2 ? 25 : 33);
        gate.ai.rule=3; assert(oso_key_door_due(&gate));
        gate.st.ulCustomBits=65536; assert(!oso_key_door_due(&gate));
        client=3; before=calls; run(&gate,PASS); run(balls,PASS); run(sockets,PASS);
        assert(calls==before);
    }
    puts("PASS Plum/Water/Vulca: ZDE, leases, both reds, trigger, concurrent holds, aim, release, loss");
    return 0;
}
