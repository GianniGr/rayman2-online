/* MSVC x86 only. Pipe the hash-checked PC nodes via whale_profiles.py.
 * The interpreter boundary records dispatches. No game, timers, movement,
 * air operations or script execution in this fixture. */
#include <assert.h>
#include <fcntl.h>
#include <io.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
#define OSO_POOL_LIMIT 4
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_TooFar=128,GAM_C_DesactivateAtAll=1,
       E_EM_ModePlaying=1,C_AlwaysObjectType=1000,E_ti_EndTree=8,FALSE=0,
       C_ACTION_ENGINE_CONTINUE=0,C_TREE_FINISHED=16,eDsgVarType_Integer=5,
       eDsgVarType_Float=7,eDsgVarType_Perso=9,eDsgVarType_Vector=11 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType,eInitFlagWhenDeadOrTaken;
    unsigned ucMiscFlags;
    struct Actor *h_SuperObject;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { Standard *h_StandardGame; struct Mind *mind; } tdstEngineObject;
typedef struct {
    union { long lValue; tdstEngineObject *p_stEngObjValue; } uParam;
    unsigned short uwNodeToSkip;
    unsigned char ucDepth,eType;
} AI_tdstNodeInterpret;
_Static_assert(sizeof(AI_tdstNodeInterpret)==8,"use x86");
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { unsigned ucNbRules; void *p_stSchedule; Rule *p_stRules; } AI_tdstComport;
typedef struct { unsigned ulNbComport; AI_tdstComport *actions; } Table;
typedef struct { Table **p_p_stScriptAI; } AI_tdstIntelligence;
typedef struct Mind {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    void *p_stAIModel,*p_stDsgMem;
    int mode;
} AI_tdstMind;
typedef struct { int swim; } DNM_tdstDynamics;
typedef struct { float x; } MTH3D_tdstVector;
typedef int AI_tdstGetSetParam;
struct Actor {
    struct Actor *hFatherDyn;
    MTH3D_tdstVector *hGlobalMatrix;
    Standard st;
    AI_tdstMind mind;
    tdstEngineObject obj;
    DNM_tdstDynamics dyn,*physics;
    MTH3D_tdstVector pos;
};
static struct Actor hero[4],world,whale,bubble,model;
static HIE_tdstSuperObject *gp_stDynamicWorld=&world,*oso_running_pickup,*oso_pickup_owner;
static struct { struct Actor *d_hAlwaysGenerator[1]; } g_stAlways={{&whale}};
static struct {
    const char *szLevelName;
    struct Actor *g_hMainActor,*g_hNextMainActor;
    int eEngineMode,xDemoMode;
} g_stEngineStructure;
static AI_tdstIntelligence *g_p_stIntelligence;
static unsigned long GAM_g_ulEngineTrameNumber=18,owners[4]={1,2,3,4};
static uint64_t leases[4]={5,6,7,8},serial=100;
static unsigned g_ucNRule,g_ucIsInMacro,ucIsInSchedule,oso_pickup_reads,dead,roster=15;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,client,host=1,oso_reaction_kind;
static int period;
static float pace;
static unsigned char field[12];
#define getenv(key) (host ? "private" : NULL)
#define oso_seat() client
#define oso_party_paused() 0
#define oso_reconnecting() 0
#define oso_scene_active() 0
#define oso_team_wipe() 0
#define oso_shell_staged(h) 0
#define oso_ski_staged(h) 0
#define oso_mine_staged(h) 0
#define oso_razor_recovery_staged(h) 0
#define HIE_fn_SO_bIsSuperimposed(h) 0
#define oso_combat_roster() roster
static HIE_tdstSuperObject *oso_player_actor(unsigned seat) { return &hero[seat-1]; }
#define oso_actor_generation(seat) leases[(seat)-1]
#define oso_owner_id(i) owners[i]
#define oso_life_dyn(h) ((h)->physics)
#define DNM_M_bDynamicsIsSwim(d) ((d)->swim)
#define oso_living_hero(h,bit) (!(dead&(bit)))
#define oso_key_player(s,h) ((h)->hGlobalMatrix ? &(h)->mind : NULL)
#define oso_key_byte(m,n,i) ((m)->mode)
#define oso_mushroom_mind(obj) ((obj)->mind)
#define oso_mushroom_table(ai,n) ((ai) ? (*(ai)->p_p_stScriptAI)->actions : NULL)
#define HIE_fn_hGetSuperObjectObject(h) (&(h)->obj)
#define oso_local_child(h,s) ((h)==&bubble && g_stAlways.d_hAlwaysGenerator[0])
#define MTH_M_bLess(a,b) ((a)<(b))
#define MTH_M_xLongToReal(x) ((float)(x))
#define MTH_fn_fSquareRootOpt sqrtf
#define MTH3D_M_xNorm1Vector(v) fabsf((v)->x)
#define MTH3D_M_xSqrVector(v) ((v)->x*(v)->x)
#define POS_fn_vGetTranslationVectorReadOnly(x) (x)
#define MTH3D_M_vSubVector(r,a,b) ((r)->x=(a)->x-(b)->x)
#define fn_ucStandardGameGetTooFarLimit(s) 100
#define fn_vStandardGameSetTooFar(s,x) ((s)->ucMiscFlags&=~GAM_C_TooFar)
#define M_Full_GetSetParam_ActionReturn(v,x) (*(v)=(x))
static MS_tdxHandleToStandardGame oso_std(struct Actor *a) { return a ? &a->st : NULL; }
static AI_tdstMind *oso_key_mind(struct Actor *a) { return &a->mind; }
static const unsigned char *oso_key_field(AI_tdstMind *m,int n,int i,int type,int width)
{
    (void)width;
    if (m==&whale.mind && n==29) {
        if (i==5 && type==7) return (const unsigned char *)&pace;
        if (i==7 && type==5) return (const unsigned char *)&period;
        if (i==14 && type==11) return field;
    }
    return m==&bubble.mind && n==3 && ((!i && type==5) || (i==2 && type==9)) ? field : NULL;
}
typedef struct { uint64_t lease,serial,parent; unsigned seat; } OsoShotOwner;
static OsoShotOwner oso_shots[OSO_POOL_LIMIT];
#define OSO_WHALE_POOL
#include "oso_whale.h"
#undef OSO_WHALE_POOL
uint64_t oso_bast_barrel_serial(unsigned long rank,void *child,void *parent)
{
    assert(!rank && child==&bubble && parent==&whale);
    return serial;
}
static void oso_plum_key_react(struct Actor *);
static void fn_vMakeCharacterReact(struct Actor *);
static AI_tdstNodeInterpret *fn_p_stEvalTree(struct Actor *,AI_tdstNodeInterpret *,int *);
#include "oso_whale.h"

static AI_tdstNodeInterpret cruise[163],stop[38],emit[109],init[37],clock_rule[8],
    piranha[34],take[28],expire[23];
static Rule i3[2]={{cruise},{NULL}},i4={stop},r2={emit},first[2]={{init},{clock_rule}},
    second[3]={{piranha},{take},{expire}};
static AI_tdstComport ai[4]={{0},{0},{2,NULL,i3},{1,NULL,&i4}},ref[2]={{0},{1,NULL,&r2}},
    bubbles[2]={{2,NULL,first},{3,NULL,second}};
static Table tables[]={{4,ai},{2,ref},{2,bubbles}},*scripts[]={tables,tables+1,tables+2};
static AI_tdstIntelligence intel[]={{scripts},{scripts+1},{scripts+2}};
static unsigned turns,contacts,reads,procedures[4],recipient,expected,body_seat;
static int stopped,lose_owner;

/* Observe original command cursors, including the per-seat speed source.
 * Return the actual next sibling by PC depth, independent of adapter offsets. */
static AI_tdstNodeInterpret *fn_p_stEvalTree(struct Actor *actor,AI_tdstNodeInterpret *n,int *v)
{
    AI_tdstNodeInterpret *next=n+1;
    (void)v;
    if (actor==&bubble) {
        assert(n==take && oso_pickup_owner && oso_running_pickup==actor && oso_reaction_kind==1);
        assert(!oso_pickup_reads && n[6].uParam.lValue==382);
        recipient=(unsigned)(oso_pickup_owner-hero)+1;
        ++contacts;
        return take+27;
    }
    assert(actor==&whale && n->eType==2);
    if (n->uParam.lValue==11 && n[1].eType==11) {
        body_seat=oso_whale_turn->stream;
        assert(oso_whale_main(actor,n+3)==&hero[body_seat-1].obj);
        ++reads;
    } else if (n->uParam.lValue==24) {
        unsigned *seq=procedures+body_seat-1;
        assert(oso_whale_main(actor,n+1)==&hero[body_seat-1].obj);
        assert(n[2].uParam.lValue==(*seq==0 ? 277 : *seq==1 ? 276 : 260));
        if (*seq==1) assert(n[3].uParam.lValue==53);
        assert(++*seq<=3);
    } else assert(n[3].uParam.lValue==(stopped ? -5 : -25));
    while (next->ucDepth>n->ucDepth) ++next;
    return next;
}

static void oso_plum_key_react(struct Actor *a)
{
    AI_tdstNodeInterpret *body=stopped ? stop+15 : cruise+65;
    tdstEngineObject *pace_target=expected ? &hero[expected-1].obj : NULL;
    int value=-1;
    ++turns;
    assert(oso_whale_running==a && a==&whale);
    g_p_stIntelligence=intel+1;
    g_ucNRule=1;
    oso_whale_spawn(a,&model.obj,&bubble,emit+18);
    assert(oso_whale_birth[0]!=serial);
    oso_whale_spawn(a,&model.obj,&bubble,emit+49);
    assert(oso_whale_birth[0]==serial);
    g_p_stIntelligence=intel;
    assert(oso_whale_main(a,cruise+18)==pace_target && oso_whale_main(a,cruise+33)==pace_target);
    assert(oso_whale_main(a,stop+9)==pace_target && !oso_whale_main(a,cruise+19));
    assert(!oso_whale_main(&bubble,cruise+18));
    g_ucIsInMacro=1;
    assert(!oso_whale_main(a,cruise+18));
    g_ucIsInMacro=0;
    if (lose_owner) ++leases[1];
    assert(oso_whale_command(a,body,&value)==body+22 && value==C_ACTION_ENGINE_CONTINUE);
}

static void fn_vMakeCharacterReact(struct Actor *a)
{
    int value=-1;
    long mode;
    assert(a==&bubble && oso_whale_running==a);
    assert(!!oso_whale_due(a)==!!expected && !oso_whale_due(&whale));
    assert(oso_pickup_owner==(expected ? &hero[expected-1] : NULL));
    if (lose_owner) ++owners[1];
    g_p_stIntelligence=intel+2;
    g_ucNRule=2;
    assert(!oso_whale_mode(a,expire+6,&mode));
    assert(oso_whale_command(a,take,&value)==take+27);
    if (!expected || lose_owner) assert(value==C_TREE_FINISHED);
    g_ucNRule=3;
    assert(!oso_whale_mode(a,expire+7,&mode) && !oso_whale_mode(&whale,expire+6,&mode));
    assert(oso_whale_mode(a,expire+6,&mode) && mode==(expected ? 25 : -1));
    assert(oso_whale_react(a)); /* nested reaction cannot run the contact twice */
}

static void init_actor(struct Actor *a,int id,int family,int type,int reset,unsigned flags)
{
    a->st=(Standard){id-1,family,type,reset,flags,a};
    a->obj=(tdstEngineObject){&a->st,&a->mind};
    a->hFatherDyn=&world;
    a->hGlobalMatrix=&a->pos;
    a->physics=&a->dyn;
}

static void check_stream(unsigned nearest,unsigned mask)
{
    unsigned before=turns,i,count=0;
    ++serial;
    oso_shots[0].serial=serial;
    expected=nearest;
    reads=body_seat=0;
    memset(procedures,0,sizeof procedures);
    assert(oso_whale_react(&whale) && turns==before+1 && !oso_whale_running && !oso_whale_turn);
    for (i=0;i<4;i++) {
        int in=!!(mask&(1u<<i));
        count+=in;
        assert(procedures[i]==(in ? 3u : 0u));
    }
    assert(count==reads && (!count || lose_owner || body_seat==nearest));
}

int main(int argc,char **argv)
{
    unsigned i;
    const OsoWhaleProfile *p;
    assert(argc==2 && (!strcmp(argv[1],"0") || !strcmp(argv[1],"1")));
    p=oso_whale_profiles+atoi(argv[1]);
    _setmode(_fileno(stdin),_O_BINARY);
#define LOAD(tree) assert(fread(tree,sizeof tree,1,stdin)==1)
    LOAD(cruise); LOAD(stop); LOAD(emit); LOAD(init); LOAD(clock_rule);
    LOAD(piranha); LOAD(take); LOAD(expire);
    assert(fgetc(stdin)==EOF);
    g_stEngineStructure.szLevelName=p->level;
    g_stEngineStructure.g_hMainActor=hero;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    for (i=0;i<4;i++) {
        init_actor(hero+i,1,0,0,0,4);
        hero[i].dyn.swim=i!=0;
        hero[i].mind.mode=i ? 25 : 0;
    }
    init_actor(&whale,p->whale,13,p->model,p->reset,4);
    init_actor(&model,p->bubble,9,p->child,0,16);
    init_actor(&bubble,C_AlwaysObjectType+1,9,p->child,0,20|GAM_C_TooFar);
    whale.mind=(AI_tdstMind){intel,intel+1,&whale,&whale,0};
    model.mind=(AI_tdstMind){NULL,NULL,&model,&model,0};
    bubble.mind=(AI_tdstMind){intel+2,NULL,&model,&bubble,0};
    pace=(float)p->pace;
    period=p->period;
    emit[47].uParam.p_stEngObjValue=&model.obj;
    expire[7].uParam.p_stEngObjValue=&hero[0].obj;
    cruise[19].uwNodeToSkip=68; /* runtime skip cache is not an operand */
    hero[1].pos.x=5; hero[2].pos.x=-5; hero[3].pos.x=40;
    check_stream(2,6);
    oso_pickup_owner=hero; oso_running_pickup=&world; oso_pickup_reads=7; oso_reaction_kind=3;
    assert(oso_whale_react(&bubble) && contacts==1 && recipient==2);
    assert(!(bubble.st.ucMiscFlags&GAM_C_TooFar) && !oso_whale_running &&
        oso_pickup_owner==hero && oso_running_pickup==&world && oso_pickup_reads==7 && oso_reaction_kind==3);
    lose_owner=1;
    assert(oso_whale_react(&bubble) && contacts==1); /* other swimmer preserves lifetime only */
    check_stream(2,4);
    lose_owner=0;
    dead=2;
    check_stream(3,4);
    assert(oso_whale_react(&bubble) && contacts==2 && recipient==3);
    dead=0;
    stopped=1;
    hero[2].pos.x=14; hero[3].pos.x=13;
    check_stream(2,10);
    hero[0].dyn.swim=1; hero[0].mind.mode=25;
    check_stream(1,11);
    hero[0].dyn.swim=0;
    hero[1].physics=hero[0].physics;
    check_stream(4,8);
    hero[1].physics=&hero[1].dyn;
    roster=3;
    check_stream(2,2);
    hero[1].mind.mode=0;
    check_stream(0,0);
    assert(oso_whale_react(&bubble) && contacts==2);
    oso_shots[0].seat=2;
    assert(!oso_whale_react(&bubble));
    oso_shots[0].seat=0;
    oso_shots[0].serial=++serial;
    assert(!oso_whale_react(&bubble));
    check_stream(0,0);
    g_stAlways.d_hAlwaysGenerator[0]=hero;
    assert(!oso_whale_react(&bubble));
    g_stAlways.d_hAlwaysGenerator[0]=&whale;
    expire[7].uParam.p_stEngObjValue=&hero[1].obj;
    assert(!oso_whale_react(&bubble));
    expire[7].uParam.p_stEngObjValue=&hero[0].obj;
    ++take[4].uParam.lValue;
    assert(!oso_whale_react(&bubble));
    ++period;
    assert(!oso_whale_react(&whale));
    --period;
    client=1;
    assert(!oso_whale_react(&whale));
    client=0; host=0;
    assert(!oso_whale_react(&whale));
    host=1;
    ++cruise[73].uParam.lValue;
    assert(!oso_whale_react(&whale));
    printf("%s: x86 scope, dispatch, bubble ownership and rejection fixtures passed\n",p->level);
    return 0;
}
