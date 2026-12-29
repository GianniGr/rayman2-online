/* Isolated x86 graph. The fixture supplies observations, not an interpreter.
 * helpers.h is extracted in memory by linked_fixtures.py from the kit. */
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef NDEBUG
#error P97 requires live assertions
#endif

#define RAYMAN2_REGRESS
#define GAM_C_Always 16
#define GAM_C_Active 4
#define GAM_C_DesactivateAtAll 1
#define GAM_C_CustBitOutOfVisibility 0x800u
#define GAM_C_CustBitNoAI 0x10000u
#define GAM_C_CustBitAIUser1 0x8000000u
#define OSO_SCRIPT_ACTION 96
#define OSO_WORLD_BYTES 8192
#define OSO_ENTITY_CAP 192
#define OSO_COORD_LIMIT 1000000.0
#define FALSE 0
enum {eDsgVarType_Boolean=0,eDsgVarType_Integer=5,eDsgVarType_Float=7,eDsgVarType_Perso=9};
typedef float MTH_tdxReal;
typedef struct {float xX,xY,xZ;} MTH3D_tdstVector;
typedef struct {
    long id;
    char family[16], model[16];
    int flags, hp, maximum, interaction, priority, platform, facing;
    unsigned riders,cast_pose;
    unsigned pose_site,pose_clip,pose_number;
    short rotation[6];
    MTH3D_tdstVector pos;
} OsoEntity;
typedef struct { unsigned long tick,epoch; int seat; } OsoGuestSwitch;
typedef void *tdxHandleToState;
typedef struct { int eType,ucDepth; union {long lValue; void *p_stEngObjValue;} uParam; } AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *p_stRules; unsigned char ucNbRules; } AI_tdstComport;
typedef struct { unsigned long ulNbComport; AI_tdstComport *p_stComport; } AI_tdstScriptAI;
typedef struct { AI_tdstScriptAI **p_p_stScriptAI; AI_tdstComport *p_stCurrentComport,*p_stPrevComport;
                 void *p_stCurrentSchedule; } AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ulSize; unsigned char ucNbDsgVar; AI_tdstDsgVarInfo *p_stDsgVarInfo; } AI_tdstDsgVar;
typedef struct { char *p_cDsgMemBuffer; AI_tdstDsgVar **p_p_stDsgVar; } AI_tdstDsgMem;
typedef struct { AI_tdstDsgMem *p_stDsgMem; AI_tdstIntelligence *p_stIntelligence; } AI_tdstMind;
typedef struct HIE HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    HIE_tdstSuperObject *h_SuperObject;
    unsigned ucMiscFlags,ulCustomBits;
    int eInitFlagWhenDeadOrTaken,ucHitPoints,ucHitPointsMax,eInitFlagWhenOutOfZone;
} Std,*MS_tdxHandleToStandardGame;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct { AI_tdstMind *mind; void **h_3dData; Std st; void *action; Brain *h_Brain; } tdstEngineObject;
struct HIE { HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn; tdstEngineObject obj;
             int hGlobalMatrix,terminal,contact,ground,cap,superimposed; };

static HIE_tdstSuperObject root,inactive,ray,guest,*gp_stDynamicWorld=&root,*gp_stInactiveDynamicWorld=&inactive;
static struct { char szLevelName[16]; int eEngineMode; HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor; }
    g_stEngineStructure={"Morb_20",1,&ray};
static struct { HIE_tdstSuperObject *actor,*target; unsigned pirate,reads; } oso_enemy;
static int mySeat,reconnecting,kills,clarkPoses,myRule=1,scene;
static unsigned roster=5,participants=5,unavailable;
static unsigned long myTick=20,myEpoch=3;
static unsigned worldWord;
static HIE_tdstSuperObject *oso_running_pickup,*oso_pickup_owner;
static unsigned long GAM_g_ulEngineTrameNumber=100;
static int confirmed;
static uint64_t guestLease=11;
static const char *labels[64];
static char wire[OSO_WORLD_BYTES];
static Std *oso_std(HIE_tdstSuperObject *s) { return s ? &s->obj.st : NULL; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id) { return labels[id]; }
static void fn_vKillEngineObjectNotAlways(tdstEngineObject *o) { o->st.ucMiscFlags=3; ++kills; }
static void oso_sync_aiuser1(HIE_tdstSuperObject *s,int on)
{
    assert(mySeat);
    if (on) oso_std(s)->ulCustomBits|=GAM_C_CustBitAIUser1;
    else oso_std(s)->ulCustomBits&=~GAM_C_CustBitAIUser1;
}
static void PLA_fn_bSetNewState(HIE_tdstSuperObject *s,void *a,int force,int events,int speed)
{
    assert(mySeat && s && a && !force && !events && !speed);
    s->obj.action=a;
    ++clarkPoses;
}
#define fn_h3dDataGetFirstStateOfAction(d) (*(d))
#define fn_h3dDataGetWantedState(d) (*(d))
#define oso_combat_roster() (roster & participants)
#define oso_living_hero(s,b) ((s) && !((b)&unavailable) && (s)->obj.st.ucHitPoints)
static uint64_t generations[4]={1,2,3,4};
#define oso_actor_generation(i) ((i)==3 ? guestLease : generations[(i)-1])
#define oso_confirmed_enemy_death(s) (confirmed && !oso_std(s)->ucHitPoints)
#define AI_M_GetNodeInterpret(r) ((r)->p_stNodeInterpret)
#define M_ActionInterpret(n) ((n)->uParam.p_stEngObjValue)
#define HIE_fn_hGetSuperObjectObject(s) (&(s)->obj)
#define E_EM_ModePlaying 1
#define oso_world_actor(s,b) ((s)!=&ray)
#define oso_impact_online() 1
#define oso_fade_mind(o) ((o)->mind)
#define oso_scene_active() scene
#define oso_party_paused() 0
#define oso_team_wipe() 0
#define oso_enemy_facing(s) (oso_std(s)->ucHitPoints>0)
#define oso_ly_rule(m,r) (myRule==(r))
#define oso_world_cell_value(i,p) ((*(p)=worldWord),(i)==36)
#define oso_level() "Morb_20"
#define oso_snapshot_tick() myTick
#define oso_snapshot_epoch() myEpoch
#define oso_reconnecting() reconnecting
#define oso_seat() mySeat
#define oso_world_line() wire
/* Only switch visibility and Clark's measured scalar use these seams. */
#define OSO_CAUSE_GENERATOR 2
#define OSO_SCRIPTED_PART 3
#define oso_encounter_kind() 0
#define oso_boss_identity(s) (oso_std(s)->otObjectPersonalType==15)
#define OSO_GRAPPLE_PHASE(s) oso_barrel_rule((s)->obj.mind->p_stIntelligence)
#define oso_damage_lease(i) ((i)==3 ? guestLease : 0)
static HIE_tdstSuperObject second,fourth,*bodies[]={&ray,&second,&guest,&fourth};
#define oso_player_actor(i) bodies[(i)-1]
#define oso_active_roster() roster
#define oso_campaign_deaths() unavailable
#define oso_hero_terminal(h) ((h)->terminal)
#define oso_owner_id(i) ((unsigned long)(i)+1)
#define oso_director_host() (!mySeat)
static unsigned fresh;
#define oso_fresh_clones() fresh
#define HIE_fn_SO_bIsSuperimposed(h) ((h)->superimposed)
#define fn_h3dDataGetCurrentState(x) (*(x))
#define fn_ucGetStateCustomBits(x) (*(int *)(x))
#define oso_g20_supported(h) ((h)->ground)
#define fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(s,m,z,h) (!(m) && (z)==1 && (h)->contact)
#define E_ti_PersoRef 23
#define C_AlwaysObjectType 1000
typedef struct { int step; HIE_tdstSuperObject *visitor; } AI_tdstGetSetParam;
static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
#define oso_generator_eligible(i) ((i)==3 && guestLease)
#define oso_attack_allowed(i) oso_generator_eligible(i)
#define oso_impact_trace(a,b,c,d,e) ((void)0)
#define oso_drop_index(a) (-1)
#define oso_drop_consume(a,b,c,d) 1
#define oso_cage_impact_target(a) 0
#define oso_cage_shooter(a) 0
#define oso_is_player_actor(a) ((a)==&ray || (a)==&guest)
#define oso_grapple_report(a,b,c,d) 0
#define oso_grapple_read(a,b) 0
#define oso_replicated_enemy(a) oso_boss_identity(a)
#define oso_enemy_driven(a) 0
#define oso_rhop_amount(a,b) 0
static int oso_fixed_combat_identity(HIE_tdstSuperObject *s,char *family,char *model)
{
    strcpy_s(family,16,"interrupteur");
    strcpy_s(model,16,"OLD_interrupteu");
    return oso_std(s)->otObjectFamilyType==20 && oso_std(s)->otObjectModelType==22;
}
#define getenv(name) (!strcmp(name,"OSO_PLAYERS") ? "4" : NULL)
#include "helpers.h"
#undef getenv
#include "oso_clark_switch.h"

/* Rhop's pooled bomb observer is outside this fixed Morb_20 graph. */
static int oso_rebound_stale_read(HIE_tdstSuperObject *so,void *box)
{
    assert(so && box && !strcmp(g_stEngineStructure.szLevelName,"Morb_20"));
    return 0;
}

typedef struct {
    HIE_tdstSuperObject so;
    AI_tdstMind m;
    AI_tdstIntelligence ai;
    AI_tdstScriptAI script,*table;
    AI_tdstComport states[27];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar vars,*model;
    AI_tdstDsgVarInfo fields[28];
    char buf[122];
} Actor;
static Actor a[CS_COUNT+1];
static AI_tdstNodeInterpret lit[39],off[11],turn[14];
static AI_tdstNodeInterpret clips[5][75];
static Rule trip[2],down[3];
static Rule buttons[2]={{lit},{off}},turns[5]={{0}};
static OsoEntity rows[CS_COUNT];
static void phase(int i,int p) { a[i].ai.p_stCurrentComport=a[i].states+p-1; }
static void link(int i,int d,int j)
{
    HIE_tdstSuperObject *target=&a[j].so;
    a[i].fields[d]=(AI_tdstDsgVarInfo){4u*d,9,0};
    memcpy(a[i].buf+4*d,&target,sizeof target);
}
static void clip(Rule *r,int id,int k,int proc)
{
    AI_tdstNodeInterpret *n=clips[id];
    r->p_stNodeInterpret=n;
    for (int j=0;j<=k;j++) n[j].ucDepth=1;
    n[k-1].eType=4;
    n[k-1].uParam.lValue=proc;
    n[k].eType=24;
    n[k].uParam.p_stEngObjValue=n;
}
static void init(void)
{
    static HIE_tdstSuperObject proxy;
    HIE_tdstSuperObject *dummy=&proxy;
    proxy.obj.st=(Std){30,22,24,&proxy,0};
    proxy.hFatherDyn=&inactive;
    inactive.hFirstElementDyn=&proxy;
    labels[30]="SUN_RayDummy_Clark";
    assert(sizeof(void *)==4);
    for (int j=0;j<39;j++) lit[j].ucDepth=1;
    for (int j=0;j<11;j++) off[j].ucDepth=1;
    lit[37].eType=off[9].eType=4;
    lit[37].uParam.lValue=72; off[9].uParam.lValue=73;
    lit[38].eType=off[10].eType=24;
    lit[38].uParam.p_stEngObjValue=lit; off[10].uParam.p_stEngObjValue=off;
    for (int i=0;i<=CS_COUNT;i++) {
        Actor *x=a+i;
        int id=i==CS_COUNT ? 17 : oso_cs_specs[i].id;
        int hp=i<CS_AND ? 0 : i==CS_CLARK ? 45 : 3;
        x->so.hFatherDyn=&root;
        x->so.hNextBrotherDyn=root.hFirstElementDyn;
        root.hFirstElementDyn=&x->so;
        x->so.obj.h_3dData=&x->so.obj.action;
        x->so.obj.action=off;
        x->so.obj.mind=&x->m;
        x->m=(AI_tdstMind){&x->mem,&x->ai};
        x->model=&x->vars;
        x->mem=(AI_tdstDsgMem){x->buf,&x->model};
        x->table=&x->script;
        x->ai.p_p_stScriptAI=&x->table;
        if (i==CS_COUNT) {
            HIE_tdstSuperObject *target=&a[CS_CLARK].so;
            x->so.obj.st=(Std){16,14,16,&x->so,6,0,2,0,0};
            labels[16]="SUN_Cine_Ray_Clark";
            x->vars=(AI_tdstDsgVar){122,28,x->fields};
            x->fields[3]=(AI_tdstDsgVarInfo){8,9,0};
            memcpy(x->buf+8,&target,sizeof target);
            x->fields[12]=(AI_tdstDsgVarInfo){44,9,0};
            memcpy(x->buf+44,&dummy,4);
            x->script=(AI_tdstScriptAI){27,x->states};
            phase(i,3);
            continue;
        }
        x->so.obj.st=(Std){id-1,oso_cs_specs[i].family,oso_cs_specs[i].model,&x->so,6,0,
                           oso_cs_specs[i].reset,hp,hp,i==CS_AND ? 0 : 5};
        labels[id-1]=oso_cs_specs[i].name;
        x->vars=(AI_tdstDsgVar){oso_cs_specs[i].bytes,(unsigned char)oso_cs_specs[i].fields,x->fields};
        x->script=(AI_tdstScriptAI){oso_cs_specs[i].behaviors,x->states};
        phase(i,2);
        if (i<CS_AND) {
            static const AI_tdstDsgVarInfo schema[]={{0,5,0},{4,5,0},{21,0,0},{8,7,0},{12,9,0},{16,9,0},{20,0,0}};
            int duration=20000;
            float radius=3;
            memcpy(x->fields,schema,sizeof schema);
            memcpy(x->buf+4,&duration,4);
            memcpy(x->buf+8,&radius,4);
            x->states[0]=(AI_tdstComport){buttons,4};
            x->states[1]=(AI_tdstComport){buttons,1};
        }
        rows[i].id=id;
        strcpy_s(rows[i].family,16,oso_cs_specs[i].wire_family);
        strcpy_s(rows[i].model,16,oso_cs_specs[i].wire_model);
        rows[i].flags=6;
        rows[i].hp=rows[i].maximum=hp;
    }
    link(CS_AND,0,CS_B); link(CS_AND,1,CS_C); link(CS_AND,2,CS_A);
    link(CS_BEAM,2,CS_AND); link(CS_BEAM,3,CS_CLARK);
    a[CS_AND].fields[3]=(AI_tdstDsgVarInfo){20,0,0};
    a[CS_BEAM].fields[4]=(AI_tdstDsgVarInfo){96,0,0};
    a[CS_CLARK].states[3]=(AI_tdstComport){trip,2};
    a[CS_CLARK].states[8]=(AI_tdstComport){down,3};
    clip(turns,0,15,72);
    clip(trip,1,12,72);
    clip(trip+1,2,4,72);
    clip(down+2,3,10,72);
    clip(down,4,74,73);
}

/* Deliberately separate inputs, AND and laser. Snapshots can land between
 * different native turns. Prescribe observations; never invent wall time. */
static void capture(unsigned mask,int gate,int beam)
{
    int tags[43]={0};
    mySeat=0;
    for (int i=0;i<=CS_AND;i++) {
        int on=i==CS_AND ? gate : !!(mask&(1u<<i));
        a[i].so.obj.st.ulCustomBits=on ? GAM_C_CustBitAIUser1 : 0;
        phase(i,i==CS_AND ? (gate ? 3 : 2) : (on ? 4 : 2));
    }
    phase(CS_BEAM,beam ? 2 : 3);
    oso_cs_publish(tags);
    assert(!tags[28] && !tags[17] && !tags[37] && !tags[36] && !tags[30]);
    for (int i=0;i<CS_COUNT;i++) rows[i].interaction=tags[rows[i].id];
}
static void packet(void)
{
    int n=sprintf_s(wire,sizeof wire,"WORLD %lu 10 10 6 0",myTick);
    for (int i=0;i<CS_COUNT;i++) {
        OsoEntity *e=rows+i;
        n+=sprintf_s(wire+n,sizeof wire-n," %ld,%s,%s,%d,%d,%d,0,0,0",e->id,e->family,e->model,
                     e->flags,e->hp,e->maximum);
        if (e->interaction) n+=sprintf_s(wire+n,sizeof wire-n,",%d",e->interaction);
    }
}
static int beam_signal(void)
{
    return oso_cs_signal(&a[CS_BEAM].so,&a[CS_AND].so,GAM_C_CustBitAIUser1,1);
}
static void mirror(void)
{
    OsoEntity parsed[6];
    long hp[2],n,partial;
    unsigned long stamp;
    mySeat=3;
    packet();
    assert(oso_decode_world(wire,parsed,hp,&stamp,&n,&partial));
    oso_cs_reset();
    oso_cs_apply(wire,parsed,n,stamp,partial);
}

static int movie_signal(void)
{
    return oso_cs_signal(&a[CS_COUNT].so,&a[CS_CLARK].so,GAM_C_CustBitAIUser1,0);
}

/* Seed only the engine's impact mailbox. Exercise the installed read,
 * one-shot visibility and native operand checks, not a local hit writer. */
static void proofs(void)
{
    HIE_tdstSuperObject *sw=&a[CS_B].so,*boss=&a[CS_CLARK].so;
    OsoImpact p={0};
    p.actor=sw; p.root=&root; p.collider=&p; p.shooter=&guest;
    p.id=25; p.family=20; p.model=22; p.priority=10;
    p.owner=3; p.lease=guestLease; p.cause=OSO_CAUSE_GENERATOR;
    p.frame=GAM_g_ulEngineTrameNumber-4;
    strcpy_s(p.level,sizeof p.level,"Morb_20");
    oso_impacts[0]=p;
    assert(oso_impact_consume(sw,&p,10));
    assert(!oso_switch_visible(&a[CS_A].so,&a[CS_A].so,GAM_C_CustBitOutOfVisibility));
    assert(oso_switch_visible(sw,sw,GAM_C_CustBitOutOfVisibility));
    assert(!oso_switch_visible(sw,sw,GAM_C_CustBitOutOfVisibility));
    oso_impacts[0]=p;
    assert(oso_impact_consume(sw,&p,10));
    ++guestLease;
    assert(!oso_switch_visible(sw,sw,GAM_C_CustBitOutOfVisibility));
    --guestLease;
    oso_impacts[0]=p;
    ++GAM_g_ulEngineTrameNumber;
    assert(oso_impact_consume(sw,&p,10));
    assert(!oso_switch_visible(sw,sw,GAM_C_CustBitOutOfVisibility));
    assert(!sw->obj.st.ulCustomBits);
    p.actor=boss; p.id=15; p.family=13; p.model=15;
    oso_operand.field=0;
    oso_operand.amount=2;
    phase(CS_CLARK,4);
    assert(!oso_native_operand(&p,10));
    phase(CS_CLARK,9);
    assert(oso_native_operand(&p,10) && !oso_native_operand(&p,5));
    oso_operand.amount=2.5;
    assert(!oso_native_operand(&p,10));
    oso_operand.amount=2;
    oso_operand.field=1;
    assert(!oso_native_operand(&p,10));
    assert(boss->obj.st.ucHitPoints==45);
}

static void reactions(void)
{
    HIE_tdstSuperObject *clark=&a[CS_CLARK].so;
    static const int expected[]={CS_FALL,CS_LAND,CS_DOWN,CS_RETURN};
    static const int phases[]={4,4,5,2};
    for (int i=0;i<4;i++) {
        phase(CS_CLARK,phases[i]);
        clark->obj.action=clips[i];
        capture(0,0,0);
        assert(rows[CS_CLARK].interaction==expected[i]);
        clark->obj.action=off;
        mirror();
        assert(clark->obj.action==clips[i] && clark->obj.st.ucHitPoints==45);
    }
    phase(CS_CLARK,9);
    rows[CS_CLARK].hp=clark->obj.st.ucHitPoints=0;
    myRule=2;
    capture(0,0,0); assert(!rows[CS_CLARK].interaction);
    clark->obj.st.ulCustomBits=GAM_C_CustBitAIUser1;
    capture(0,0,0); assert(rows[CS_CLARK].interaction==CS_TERMINAL);
    clark->obj.st.ulCustomBits=0;
    mirror(); assert(!movie_signal());
    confirmed=1;
    mirror(); assert(movie_signal() && !worldWord && !kills && !clark->obj.st.ulCustomBits);
    assert(clark->obj.action==clips[4]);
    myRule=1; assert(!movie_signal());
    phase(CS_COUNT,24); assert(movie_signal());
    ++myTick; packet(); assert(movie_signal());
    rows[CS_CLARK].hp=1; packet(); assert(!movie_signal());
    rows[CS_CLARK].hp=45;
    clark->obj.st.ucHitPoints=45;
    confirmed=0;
}

/* Native ZDD checks activity + geometry, even for an active dead or
 * reserved main template. I2r3 and I6r1 both use a literal Ray link. */
static void grabs(void)
{
    HIE_tdstSuperObject *boss=&a[CS_CLARK].so;
    AI_tdstNodeInterpret n[15]={0};
    Rule rules[3]={{0}};
    ray.obj.st.ucHitPoints=10;
    for (int i=0;i<2;++i) {
        int p=i ? 6 : 2, k=i ? 14 : 10;
        AI_tdstComport *c=&a[CS_CLARK].states[p-1],saved=*c;
        phase(CS_CLARK,p);
        myRule=i ? 1 : 3;
        *c=(AI_tdstComport){rules,(unsigned char)myRule};
        rules[myRule-1].p_stNodeInterpret=n;
        for (int j=0;j<=k;++j) n[j].ucDepth=1;
        n[k-4].eType=1; n[k-4].uParam.lValue=10;
        n[k-3].eType=0; n[k-3].uParam.lValue=11;
        n[k-2].eType=12; n[k-2].uParam.lValue=2;
        n[k-1].eType=23; n[k-1].uParam.p_stEngObjValue=&ray.obj;
        n[k].eType=i ? 1 : 0; n[k].uParam.lValue=i ? 4 : 8;
#define BLOCKED() oso_cs_stale_grab(boss,boss,&ray,n+k)
        assert(!BLOCKED()); /* closer guest, but P1 really is inside ZDD2 */
        unavailable=1; assert(BLOCKED()); /* pending death, HP still positive */
        unavailable=0; roster=4; bodies[0]=NULL; assert(BLOCKED()); /* reserved */
        roster=5; bodies[0]=&ray; assert(!BLOCKED());
        participants=4; assert(BLOCKED()); participants=5;
        ray.obj.st.ucHitPoints=0; assert(BLOCKED());
        assert(!oso_cs_stale_grab(boss,boss,&guest,n+k));
        assert(!oso_cs_stale_grab(boss,&guest,&ray,n+k));
        assert(!oso_cs_stale_grab(boss,boss,&ray,n+k-1));
        mySeat=3; assert(!BLOCKED()); mySeat=0;
        scene=1; assert(!BLOCKED()); scene=0;
        ++myRule; assert(!BLOCKED()); --myRule;
        n[k-2].uParam.lValue=1; assert(!BLOCKED()); n[k-2].uParam.lValue=2;
        n[k-1].uParam.p_stEngObjValue=&guest.obj; assert(!BLOCKED());
        n[k-1].uParam.p_stEngObjValue=&ray.obj;
        phase(CS_CLARK,8); assert(!BLOCKED());
        ray.obj.st.ucHitPoints=10;
        *c=saved;
#undef BLOCKED
    }
}

/* Simulate only the two signed decisions. Predicates come from the same
 * resolved bodies as the ZDD, ground and C78 calls. No simulated clock. */
static HIE_tdstSuperObject *operand(AI_tdstNodeInterpret *n)
{
    void *obj=oso_cs_operand(n);
    if (!obj) return &ray;
    for (int i=1;i<4;i++) if (obj==&bodies[i]->obj) return bodies[i];
    assert(0);
    return NULL;
}

static void fn_p_stIntelligenceEvalTreeEngine(HIE_tdstSuperObject *so,AI_tdstNodeInterpret *n,
                                             AI_tdstGetSetParam *out)
{
    HIE_tdstSuperObject *who;
    assert(so==&a[CS_COUNT].so);
    if (n==site2) {
        who=operand(n+5);
        assert(who==operand(n+7) && who==operand(n+53) && who==operand(n+62));
        assert(!oso_cs_operand(n+51) && !oso_cs_operand(n+59)); /* d12 is still the proxy */
        assert(operand(n+66)==&ray && operand(n+67)==&ray);
        out->step=who->contact && who->ground ? 20 : 2;
    } else {
        assert(n==site24);
        who=operand(n+8);
        assert(operand(n+15)==&ray && operand(n+21)==&ray && operand(n+28)==&ray);
        out->step=24;
        if (a[CS_CLARK].so.obj.st.ulCustomBits&GAM_C_CustBitAIUser1) {
            if (!(who->cap&1)) out->step=21;
            else if (!ray.obj.st.ucHitPoints) out->step=-1; /* d16=0: P85(Me) */
        }
    }
    out->visitor=who;
}

static unsigned mismatches;
static void poll17(int p,int expected,HIE_tdstSuperObject *visitor)
{
    Actor *x=&a[CS_COUNT];
    AI_tdstGetSetParam result={p,NULL};
    AI_tdstNodeInterpret *n=p==2 ? site2 : site24;
    Rule rule={n};
    int handled;
    phase(CS_COUNT,p);
    x->states[p-1]=(AI_tdstComport){&rule,1};
    x->ai.p_stPrevComport=x->states+(p==2 ? 0 : 17);
    handled=oso_cs_movie_rule(&x->so,&x->ai,n,&result);
    if (!handled) fn_p_stIntelligenceEvalTreeEngine(&x->so,n,&result);
    assert(!oso_cs_operand(n+5) && !oso_cs_operand(n+8));
    if (result.step!=expected || result.visitor!=visitor) {
        printf("FAIL #17 I%d: got %d expected %d; visitor matched=%d\n",
               p,result.step,expected,result.visitor==visitor);
        ++mismatches;
    }
    x->states[p-1]=(AI_tdstComport){0};
}

static void arena(void)
{
    Actor *x=&a[CS_COUNT];
    Brain brain={&x->m};
    HIE_tdstSuperObject *mainBody=&ray;
    x->so.obj.h_Brain=&brain;
    x->fields[11]=(AI_tdstDsgVarInfo){40,9,0};
    memcpy(x->buf+40,&mainBody,4);
    roster=participants=15;
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *h=bodies[i];
        h->obj.st=(Std){i ? C_AlwaysObjectType+i : 0,0,0,h,i ? 6|GAM_C_Always : 6,0,0,10,10};
        h->obj.action=&h->cap;
        h->obj.h_3dData=&h->obj.action;
        h->hGlobalMatrix=1;
    }
    second.contact=1;
    guest.ground=1;
    fourth.contact=fourth.ground=1;
    /* Park P1 outside. One grounded visitor must own all four reads.
     * Cover every guest, party size, priority and a stale join. */
    poll17(2,20,&fourth);
    for (unsigned mask=3;mask<=15;mask+=2) {
        roster=participants=mask;
        second.contact=second.ground=guest.contact=guest.ground=1;
        HIE_tdstSuperObject *first=(mask&2) ? &second : (mask&4) ? &guest : &fourth;
        poll17(2,20,first);
        ray.contact=ray.ground=1; poll17(2,20,&ray);
        ray.ground=0; poll17(2,20,first);
        ray.contact=0;
        fresh=mask&14; poll17(2,2,&ray); fresh=0;
        unavailable=mask&14; poll17(2,2,&ray); unavailable=0;
        participants=1; poll17(2,2,&ray);
    }
    roster=participants=15;
    second.ground=guest.contact=0;
    fourth.ground=0; poll17(2,2,&ray); fourth.ground=1;
    fourth.superimposed=1; poll17(2,2,&ray); fourth.superimposed=0;
    fourth.terminal=22; poll17(2,2,&ray); fourth.terminal=0;
    generations[3]=0; poll17(2,2,&ray); generations[3]=4;
    generations[3]=1; poll17(2,2,&ray); generations[3]=4;
    generations[0]=0; poll17(2,2,&ray); generations[0]=1;
    ray.superimposed=1; poll17(2,2,&ray); ray.superimposed=0;
    ray.hGlobalMatrix=0; poll17(2,2,&ray); ray.hGlobalMatrix=1;
    scene=1; poll17(2,2,&ray); scene=0;
    reconnecting=1; poll17(2,2,&ray); reconnecting=0;
    g_stEngineStructure.g_hNextMainActor=&guest; poll17(2,2,&ray);
    g_stEngineStructure.g_hNextMainActor=NULL;
    site2[4].uParam.lValue=2; poll17(2,2,&ray); site2[4].uParam.lValue=1;
    poll17(2,20,&fourth);
    ray.obj.st.ucMiscFlags=2; poll17(2,2,&ray); ray.obj.st.ucMiscFlags=6;
    ray.terminal=22;
    poll17(2,20,&fourth);
    ray.terminal=0;
    ray.obj.st.ucHitPoints=0;
    unavailable=1;
    poll17(2,20,&fourth);
    fourth.ground=0;
    ray.contact=ray.ground=1;
    poll17(2,2,NULL); /* no combining two guests or accepting the corpse */
    guest.contact=1;
    fresh=4; poll17(2,2,NULL); fresh=0;
    guestLease=0; poll17(2,2,NULL); guestLease=12;
    participants=10; poll17(2,2,NULL); participants=15;
    unavailable=0; roster=4;
    ray.contact=ray.ground=0;
    ray.obj.st.ucHitPoints=10;
    bodies[0]=NULL;
    poll17(2,20,&guest); /* disconnected main */
    ray.cap=1;
    poll17(24,24,&guest); /* C75 false */
    a[CS_CLARK].so.obj.st.ucHitPoints=0;
    a[CS_CLARK].so.obj.st.ulCustomBits=GAM_C_CustBitAIUser1;
    poll17(24,21,&guest);
    bodies[0]=&ray;
    roster=5; unavailable=1;
    ray.obj.st.ucHitPoints=0;
    poll17(24,21,&guest);
    guest.cap=1; poll17(24,24,NULL);
    roster=9; poll17(24,21,&fourth);
    roster=1; poll17(24,24,NULL);
    guest.cap=0; roster=5; unavailable=0; ray.obj.st.ucHitPoints=10;
    poll17(24,24,&ray);
    ray.cap=0;
    poll17(24,21,&ray);
    mySeat=3; unavailable=1; poll17(2,2,&ray); mySeat=0;
    site2[4].uParam.lValue=2; poll17(2,2,&ray); site2[4].uParam.lValue=1;
    site2[62].ucDepth--; poll17(2,2,&ray); site2[62].ucDepth++;
    x->fields[11].ulOffsetInDsgMem=44; poll17(2,2,&ray); x->fields[11].ulOffsetInDsgMem=40;
    x->fields[12].ulOffsetInDsgMem=40; poll17(2,2,&ray); x->fields[12].ulOffsetInDsgMem=44;
    myRule=2; poll17(2,2,&ray); myRule=1;
    site24[10].uParam.lValue=8; poll17(24,21,&ray); site24[10].uParam.lValue=1;
    site24[8].ucDepth--; poll17(24,21,&ray); site24[8].ucDepth++;
    site24[29].uParam.lValue=0; poll17(24,21,&ray); site24[29].uParam.lValue=0x3f800000;
    unavailable=0; participants=5;
    a[CS_CLARK].so.obj.st.ulCustomBits=0;
    a[CS_CLARK].so.obj.st.ucHitPoints=45;
    x->so.obj.h_Brain=NULL;
    phase(CS_COUNT,3);
    ray.obj.st.ucHitPoints=0;
    printf("P290 #17: %u mismatches\n",mismatches);
}

int main(void)
{
    OsoCSGraph graph;
    Std entrance={27,20,22};
    HIE_tdstSuperObject *clark=&a[CS_CLARK].so,*laser=&a[CS_BEAM].so;
    uint32_t cells[45]={0};
    int tags[CS_COUNT]={0};
    init();
    arena();
    proofs();
    assert(!oso_cs_reserved(&entrance) && oso_cs_reserved(&a[CS_A].so.obj.st));
    assert(oso_cs_graph(&graph) && oso_cs_due(&a[CS_AND].so) && !oso_cs_due(laser));
    link(CS_AND,1,CS_B); assert(!oso_cs_graph(&graph)); link(CS_AND,1,CS_C);
    link(CS_BEAM,3,CS_AND); assert(!oso_cs_graph(&graph)); link(CS_BEAM,3,CS_CLARK);
    a[CS_BEAM].buf[96]=1; assert(!oso_cs_graph(&graph)); a[CS_BEAM].buf[96]=0;
    a[CS_AND].buf[20]=1; assert(oso_cs_graph(&graph)); a[CS_AND].buf[20]=0;
    a[CS_C].buf[4]++; assert(!oso_cs_graph(&graph)); a[CS_C].buf[4]--;
    a[CS_C].buf[20]=1; assert(!oso_cs_graph(&graph)); a[CS_C].buf[20]=0;
    a[CS_A].so.obj.st.ucMiscFlags|=GAM_C_Always; assert(!oso_cs_graph(&graph));
    a[CS_A].so.obj.st.ucMiscFlags=6;
    strcpy_s(g_stEngineStructure.szLevelName,16,"Morb_10"); assert(!oso_cs_graph(&graph));
    strcpy_s(g_stEngineStructure.szLevelName,16,"Morb_20");
    assert(oso_cs_hazard(laser) && !oso_cs_hazard(clark));
    {
        HIE_tdstSuperObject p2={0},p4={0},*heroes[4]={&ray,&p2,&guest,&p4};
        p2.obj.st.ucHitPoints=p4.obj.st.ucHitPoints=10;
        guest.obj.st.ucHitPoints=10;
        assert(oso_cs_live(heroes,15)==4);
        participants=1;
        assert(!oso_cs_live(heroes,15)); /* no beam contact on a spectator */
        participants=5;
        guestLease=0; assert(!oso_cs_live(heroes,15)); guestLease=11;
        roster=participants=15;
        assert(oso_cs_live(heroes,15)==14); /* P1 zero HP */
        unavailable=2; participants=7; assert(oso_cs_live(heroes,15)==4);
        roster=11; assert(!oso_cs_live(heroes,15)); /* P3 reserved */
        participants=15; assert(oso_cs_live(heroes,15)==8);
        roster=15; assert(oso_cs_live(heroes,15)==12);
        unavailable=0; roster=participants=5;
        assert(oso_cs_skip(laser,&a[CS_BEAM].ai,5) && !oso_cs_skip(laser,&a[CS_BEAM].ai,6));
        oso_running_pickup=laser;
        oso_pickup_owner=&guest;
        assert(!oso_cs_skip(laser,&a[CS_BEAM].ai,7));
    }
    scene=1; assert(!oso_cs_hazard(laser)); scene=0;
    assert(!oso_cs_skip(laser,&a[CS_BEAM].ai,6));
    assert(!oso_cs_skip(clark,&a[CS_CLARK].ai,1));
    oso_enemy.actor=clark; oso_enemy.target=&guest; oso_enemy.pirate=1;
    grabs();
    for (int i=0;i<2;i++) {
        int k=i ? 13 : 7;
        myRule=i ? 1 : 5;
        phase(CS_CLARK,i ? 7 : 2);
        a[CS_CLARK].states[i ? 6 : 1]=(AI_tdstComport){turns,(unsigned char)myRule};
        turns[myRule-1].p_stNodeInterpret=turn;
        for (int j=0;j<=k;j++) turn[j].ucDepth=1;
        turn[k-2].eType=2; turn[k-2].uParam.lValue=12;
        turn[k-1].eType=23; turn[k-1].uParam.p_stEngObjValue=&ray.obj; turn[k].eType=9;
        assert(oso_cs_face(clark,&ray,turn+k)==&guest);
        assert(oso_cs_face(clark,&ray,turn+k-1)==&ray);
        phase(CS_CLARK,8); assert(oso_cs_face(clark,&ray,turn+k)==&ray);
    }
    assert(oso_enemy.reads==2);
    clip(turns,0,15,72);
    phase(CS_CLARK,9);
    for (unsigned m=0;m<8;m++) {
        capture(m,0,0);
        for (int i=0;i<3;i++) assert(rows[i].interaction==((m>>i)&1 ? CS_ON : CS_OFF));
        assert(oso_cs_sample(rows,6,tags)==CS_OFF && tags[CS_AND]==CS_OFF);
    }
    capture(7,1,0); assert(oso_cs_sample(rows,6,tags)==CS_OFF && tags[CS_AND]==CS_ON);
    capture(6,1,1); /* first wait can outlast switch A */
    for (int j=0;j<=CS_AND;j++) a[j].so.obj.st.ulCustomBits=0x40;
    mirror();
    assert(beam_signal() && clarkPoses==2 && !a[CS_A].buf[20]);
    assert(a[CS_A].so.obj.st.ulCustomBits==0x40 && a[CS_B].so.obj.st.ulCustomBits==0x8000040);
    assert(oso_cs_skip(laser,&a[CS_BEAM].ai,6) && !oso_cs_skip(laser,&a[CS_BEAM].ai,4));
    assert(oso_cs_skip(clark,&a[CS_CLARK].ai,1) && !oso_cs_skip(clark,&a[CS_CLARK].ai,3));
    assert(oso_cs_skip(&a[CS_AND].so,&a[CS_AND].ai,1));
    assert(oso_cs_skip(&a[CS_B].so,&a[CS_B].ai,1));
    assert(!oso_cs_skip(&ray,&a[CS_B].ai,1));
    mirror(); assert(clarkPoses==2);
    mySeat=4; assert(!beam_signal()); mySeat=3;
    gp_stInactiveDynamicWorld=&guest; assert(!beam_signal()); gp_stInactiveDynamicWorld=&inactive;
    ++myEpoch; assert(!beam_signal()); --myEpoch;
    reconnecting=1; assert(!beam_signal()); reconnecting=0;
    ++myTick; assert(!beam_signal()); packet(); assert(beam_signal());
    rows[CS_A].interaction=CS_OFF; rows[CS_BEAM].interaction=CS_OFF; packet(); assert(!beam_signal());
    rows[CS_BEAM].interaction=CS_ON; rows[CS_A].id=28; packet(); assert(!beam_signal());
    rows[CS_A].id=26; packet(); assert(!beam_signal());
    rows[CS_A].id=25; rows[CS_A].flags=2; packet(); assert(!beam_signal());
    rows[CS_A].flags=6; rows[CS_A].interaction=3; packet(); assert(!beam_signal());
    rows[CS_A].interaction=5; packet();
    oso_cs_reset(); oso_cs_apply(wire,rows,6,myTick,1); assert(!beam_signal());
    assert(!oso_cs_sample(rows,5,tags));
    capture(0,0,1); assert(oso_cs_sample(rows,6,tags)==CS_ON && tags[CS_AND]==CS_OFF);
    capture(0,0,0); assert(oso_cs_sample(rows,6,tags)==CS_OFF);
    /* No accumulation across non-overlapping presses or repeated rows.
     * Scramble local bits between sends to exercise absolute correction. */
    {
        static const unsigned samples[]={1,1,3,2,6,4,0,7,5,1,0};
        for (int j=0;j<11;j++) {
            unsigned mask=samples[j];
            ++myTick;
            capture(mask,j==7,j==7);
            for (int i=0;i<=CS_AND;i++) a[i].so.obj.st.ulCustomBits^=GAM_C_CustBitAIUser1;
            mirror();
            for (int i=0;i<CS_AND;i++) {
                assert(!!(a[i].so.obj.st.ulCustomBits&GAM_C_CustBitAIUser1)==((mask>>i)&1u));
                assert(!a[i].buf[20]);
            }
            assert(beam_signal()==(j==7));
        }
    }
    assert(clark->obj.st.ucHitPoints==45 && !kills);
    reactions();
    assert(oso_cs_kill_guard(laser) && !oso_cs_kill_guard(clark));
    assert(!oso_cs_kill_guard(&a[CS_COUNT].so) && !oso_cs_kill_guard(&a[CS_A].so));
    laser->obj.st.ucMiscFlags=3;
    capture(0,0,0); assert(!rows[CS_BEAM].interaction);
    worldWord=128; capture(0,0,0); assert(!rows[CS_BEAM].interaction);
    clark->obj.st.ucHitPoints=0; capture(0,0,0); assert(!rows[CS_BEAM].interaction);
    clark->obj.st.ulCustomBits=GAM_C_CustBitAIUser1;
    capture(0,0,0); assert(rows[CS_BEAM].interaction==CS_RETIRED);
    rows[CS_BEAM].flags=3; rows[CS_CLARK].hp=0;
    laser->obj.st.ucMiscFlags=6;
    mirror(); oso_cs_owned(myTick,cells); assert(!kills && !movie_signal());
    cells[36]=128;
    oso_cs_owned(myTick-1,cells); assert(!kills);
    ++myEpoch; oso_cs_owned(myTick,cells); assert(!kills); --myEpoch;
    phase(CS_BEAM,2); oso_cs_owned(myTick,cells); assert(!kills);
    phase(CS_BEAM,3); oso_cs_owned(myTick,cells); oso_cs_owned(myTick,cells);
    assert(kills==1 && laser->obj.st.ucMiscFlags==3 && a[CS_AND].so.obj.st.ucMiscFlags==6);
    ++myTick; capture(2,0,0); mirror();
    assert(a[CS_B].so.obj.action==lit && !beam_signal());
    ++myTick; capture(0,0,0); mirror();
    assert(a[CS_B].so.obj.action==off && !beam_signal() && kills==1);
    clark->obj.st.ucMiscFlags=a[CS_AND].so.obj.st.ucMiscFlags=3;
    capture(0,0,0); assert(rows[CS_BEAM].interaction==CS_REPEAT);
    rows[CS_AND].flags=rows[CS_CLARK].flags=3;
    a[CS_AND].so.obj.st.ucMiscFlags=6;
    mirror(); oso_cs_owned(myTick,cells);
    assert(kills==2 && a[CS_AND].so.obj.st.ucMiscFlags==3);
    puts("P97/P237 PASS: graph, shot visibility, chase, grab eligibility, beam takeover, 8 masks, hold/lag, scalar, poses, movie polls, stale/partial, both retirements");
    if (mismatches) return 1;
    return 0;
}
