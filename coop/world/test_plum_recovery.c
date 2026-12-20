/* Standalone C fixture. Real key hooks, invalidation and seat reservation;
 * spies count native resets. Water supplies interpreter events explicitly. */
#include <assert.h>
#include <stdio.h>
#include "oso_interaction_policy.h"
#include <math.h>
#include "../actors/oso_actor_io.h"
#define RAYMAN2_REGRESS 1
#define OSO_PLUM_RECOVERY_FIXTURE 1
#define OSO_COORD_LIMIT 1000000.0
#ifndef _WIN32
#define _stricmp strcmp
#endif
enum { GAM_C_Active=4,GAM_C_Always=16,GAM_C_DesactivateAtAll=1,
       GAM_C_CustBitNeedModuleMatrices=2,GAM_C_CustBitProjectile=8,
       GAM_C_CustBitCollectable=128,GAM_C_CustBitOutOfVisibility=2048,
       GAM_C_CustBitAIUser1=1<<27,HIE_C_Flag_ulHidden=2,HIE_C_Flag_Superimposed=32,
       OI_NeverBackWhenTaken=5,OI_WhenPlayerIsDead=2,OTI_ReinitTheMap=2,OTI_PlayerDead=4,
       M_3dData_SAIFlags=50,E_EM_ModePlaying=1,eDsgVarType_Boolean=0,eDsgVarType_0To255=2,eDsgVarType_Perso=9 };
typedef struct Node AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *p_stNodeInterpret; } Rule;
typedef struct { Rule *init; } AI_tdstMacro;
typedef struct { Rule *p_stRules; void *p_stSchedule; unsigned ucNbRules; } AI_tdstComport;
typedef struct { AI_tdstComport *base; unsigned ulNbComport,ucActionTableNbEntry;
                 uintptr_t ulNoComportInitDefault; } AI_tdstScriptAI;
typedef struct { int bUsed,ucNumRule; void *p_stNode; } AI_tdstActionTableEntry;
typedef struct { AI_tdstActionTableEntry *p_stEntry; unsigned ucNbEntries,ucNbEntriesUsed; } AI_tdstActionTable;
typedef struct {
    AI_tdstScriptAI **p_p_stScriptAI;
    AI_tdstComport *p_stCurrentComport;
    void *p_stCurrentSchedule;
    uintptr_t ulNoComportInit;
    AI_tdstActionTable *p_stActionTable;
} AI_tdstIntelligence;
typedef struct { unsigned ulOffsetInDsgMem,eDsgVarTypeId,eSaveType,eInitType; } AI_tdstDsgVarInfo;
typedef struct { unsigned ucNbDsgVar,ulSize; AI_tdstDsgVarInfo *p_stDsgVarInfo;
                 char *p_cDsgMemDefaultInit; } AI_tdstDsgVar;
typedef struct { char *p_cDsgMemBuffer,*p_cDsgMemBufferInit; AI_tdstDsgVar **p_p_stDsgVar; } AI_tdstDsgMem;
typedef struct { AI_tdstScriptAI *p_stScriptAIIntell,*p_stScriptAIReflex; AI_tdstDsgVar *p_stDsgVar; } Model;
typedef struct {
    AI_tdstIntelligence *p_stIntelligence,*p_stReflex;
    AI_tdstDsgMem *p_stDsgMem;
    Model *p_stAIModel;
} AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct {
    Brain brain;
    AI_tdstMind mind;
    AI_tdstDsgMem dsg;
    struct { char data[160]; } vars;
    AI_tdstIntelligence ai[2];
} OsoClone;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ulCustomBits,ucPlatFormType,ulSaveCustomBits;
    unsigned eInitFlagWhenOutOfZone,eInitFlagWhenDeadOrTaken;
    HIE_tdstSuperObject *self;
    unsigned ucHitPoints;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { void *h_Family,*h_InitialState,*p_stGLIObjectAbsoluteMatrix; int stGLIObjectMatrix; } Anim;
typedef struct { void *p_stDynamics,*p_stParsingDatas; } Dyn;
typedef struct { void *hNodeInSector,*hCurrentSector; } Sector;
typedef struct {
    Anim *h_3dData;
    Standard *st;
    Dyn *h_Dynam;
    Brain *h_Brain;
    void *cine,*h_CollSet,*way,*light;
    Sector *h_SectInfo;
} tdstEngineObject;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    void *hLocalMatrix,*hGlobalMatrix;
    unsigned ulFlags;
    Standard st;
    Anim anim;
    Dyn dyn;
    Sector sector;
    tdstEngineObject object;
};
struct Node {
    unsigned ucDepth,eType;
    union { long lValue; float xValue; tdstEngineObject *p_stEngObjValue;
            AI_tdstMacro *p_stMacro; AI_tdstComport *pComport; } uParam;
};
static HIE_tdstSuperObject world,heroes[4],balls[3],sockets[3],trigger,*gp_stDynamicWorld=&world;
static struct { const char *szLevelName; int eEngineMode; HIE_tdstSuperObject *g_hMainActor; }
    g_stEngineStructure={"Plum_10",1,heroes};
static OsoClone oso_clones[4],keys[3];
static unsigned base;
static OsoSeats oso_native;
static unsigned long GAM_g_ulEngineTrameNumber=100,owners[4];
static uint64_t serial;
static unsigned active,dead,client,oso_new_deaths,oso_presence_seen,fresh,missing_sai,resets,imposes,paused,sequence;
static struct { unsigned stage; } oso_cp_opening;
static OsoModuleHold oso_modules[4];
static OsoCarried oso_carried;
#define getenv(key) "mock"
#define oso_std(a) (&(a)->st)
#define fn_h_StandardGameGetSuperObject(s) ((s)->self)
#define HIE_fn_hGetSuperObjectObject(a) (&(a)->object)
#define M_VoidMiniStructurePointer(o,i) (((void **)(o))[i])
#define SECT_GetCharacterInList(node) (node)
#define oso_mushroom_mind(o) ((o)->h_Brain ? (o)->h_Brain->p_stMind : NULL)
#define oso_mushroom_private(a,b) ((a)->h_Brain!=(b)->h_Brain)
#define oso_player_actor(s) ((active&(1u<<((s)-1))) ? (HIE_tdstSuperObject *)oso_native.slot[(s)-1].actor : NULL)
#define oso_actor_generation(s) (oso_player_actor(s) ? oso_native.slot[(s)-1].lease : 0)
#define oso_owner_id(i) owners[i]
#define oso_active_roster() active
#define oso_fresh_clones() fresh
#define oso_dead_mask() dead
#define oso_seat() client
#define oso_control_sequence() sequence
#define oso_party_paused() paused
#define oso_scene_active() 0
#define oso_team_wipe() 0
#define oso_reconnecting() 0
#define oso_life_wiped() 0
#define oso_encounter_waiting() 0
#define oso_mushroom_live(s,a) ((a) && oso_player_actor(s)==(a) && !((fresh|dead)&(1u<<((s)-1))))
#define oso_has_interaction(a) 0
#define AI_M_GetRules(a) ((a)->p_stCurrentComport->p_stRules)
#define AI_M_GetNbRules(a) ((a)->p_stCurrentComport->ucNbRules)
#define AI_M_GetRuleN(a,i) (&AI_M_GetRules(a)[i])
#define AI_M_GetNodeInterpret(r) ((r)->p_stNodeInterpret)
#define AI_M_GetMacroInitTree(m) ((m)->init)
static HIE_tdstSuperObject *water_contact;
#define fn_bThisZdeFromOneVsThisZdeFromTwo(a,b,c,d,e,f) ((d)==water_contact)
static unsigned reactions;
static void oso_combat_react(HIE_tdstSuperObject *a);
static unsigned oso_interaction_seat(HIE_tdstSuperObject *so)
{
    unsigned s;
    for (s=1;s<=4;++s) if (oso_player_actor(s)==so) return s;
    return 0;
}
static void oso_type_label(char *name,long id,int model)
{
    assert(model);
    strcpy(name,id==28 || id==43 || id==22 ? "SUN_magic_key" : "SUN_magie_simpl");
}
static AI_tdstComport *oso_mushroom_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *t=ai ? *ai->p_p_stScriptAI : NULL;
    return t && t->ulNbComport>=count ? t->base : NULL;
}
static int oso_barrel_rule(AI_tdstIntelligence *ai)
{
    return (int)(ai->p_stCurrentComport-oso_mushroom_table(ai,1))+1;
}
#define OSO_ACTORS_IMPLEMENTATION
#include "../actors/oso_plum_presence.h"
#undef OSO_ACTORS_IMPLEMENTATION
#include "oso_plum_keys.h"
float fn_xExtendedDistanceBetweenPerso(HIE_tdstSuperObject *so,HIE_tdstSuperObject *h,unsigned char flags)
{
    (void)so; (void)h; (void)flags; assert(0); return 0;
}
static void *SAI_fn_p_vGetTableValuePointerOf(void *p,int flags)
{
    assert(flags==50);
    return missing_sai ? NULL : p;
}
static void fn_vInitOneObject(tdstEngineObject *obj,int reason)
{
    unsigned i=obj==&balls[0].object ? 0 : obj==&balls[1].object ? 1 : 2;
    assert(obj==&balls[i].object && reason==4 && !oso_key_turn && !oso_plum_key_running);
    assert(!oso_plum_keys[base+i].seat && !(resets&(1u<<i)));
    resets|=1u<<i;
}
static void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *so)
{
    unsigned i=(unsigned)(so-balls);
    assert(so==balls+i && (resets&(1u<<i)) && !(imposes&(1u<<i)));
    imposes|=1u<<i;
}
#include "oso_plum_recovery.h"

static AI_tdstDsgVarInfo fields[29],hero_fields[115];
static AI_tdstDsgVar schema={29,158,fields},hero_schema={115,160,hero_fields};
static AI_tdstComport it[5],rt[3],hi[46],hr[16];
static AI_tdstScriptAI intel={it,5,3},reflex={rt,3,3},hero_i={hi,46},hero_r={hr,16};
static Model model={&intel,&reflex,&schema},player={&hero_i,&hero_r,&hero_schema};
static AI_tdstActionTable tables[3][2];
static AI_tdstActionTableEntry entries[3][2][3];
static char initial[3][158];
static AI_tdstNodeInterpret start[83],carry[6],release[146];
static Rule init={start},hold={carry},drop={release};
#define N(d,k,v) (AI_tdstNodeInterpret){d,k,{v}}

static void remove_clone(void *context,unsigned s,void *actor)
{
    (void)context;
    assert(!oso_native.slot[s-1].actor);
    oso_plum_key_forget(actor);
}
static void setup(void)
{
    unsigned i,j;
    oso_plum_recovery_clear();
    oso_plum_key_forget(NULL);
    oso_native=(OsoSeats){0};
    oso_native.session=9; oso_native.hero=heroes; oso_native.local=1;
    oso_native.ops.drop=remove_clone;
    serial=UINT64_C(0x100000000);
    active=15; oso_presence_seen=1;
    dead=client=oso_new_deaths=fresh=missing_sai=resets=imposes=oso_cp_opening.stage=0;
    world.hGlobalMatrix=&world;
    world.hFirstElementDyn=balls;
    g_stEngineStructure.szLevelName=oso_plum_key_profiles[base].level;
    schema.p_cDsgMemDefaultInit=NULL;
    trigger.hFatherDyn=&world;
    trigger.st=(Standard){21,14,20,6,1ul<<28,0,0,0,3,&trigger};
    memset(oso_clones,0,sizeof oso_clones);
    memset(keys,0,sizeof keys);
    memset(entries,0,sizeof entries);
    memset(initial,0,sizeof initial);
    memset(oso_modules,0,sizeof oso_modules);
    hero_fields[9]=(AI_tdstDsgVarInfo){0,2};
    hero_fields[80]=(AI_tdstDsgVarInfo){1,2};
    hero_fields[59]=(AI_tdstDsgVarInfo){8,9};
    for (i=0;i<4;++i) {
        OsoClone *c=oso_clones+i;
        owners[i]=10+i;
        oso_native.slot[i]=(OsoSeat){heroes+i,++serial};
        heroes[i].hGlobalMatrix=heroes+i;
        heroes[i].object.h_3dData=&heroes[i].anim;
        heroes[i].object.h_Brain=&c->brain;
        c->brain.p_stMind=&c->mind;
        c->mind=(AI_tdstMind){c->ai,c->ai+1,&c->dsg,&player};
        c->ai[0]=(AI_tdstIntelligence){&player.p_stScriptAIIntell,hi+28};
        c->ai[1]=(AI_tdstIntelligence){&player.p_stScriptAIReflex,hr+12};
        c->dsg=(AI_tdstDsgMem){c->vars.data,NULL,&player.p_stDsgVar};
    }
    for (j=0;j<29;++j) fields[j]=(AI_tdstDsgVarInfo){
        oso_plum_recovery_fields[j][0],oso_plum_recovery_fields[j][1],0,j==4 || j==22 ? 2 : 4};
    intel.ulNoComportInitDefault=(uintptr_t)it; reflex.ulNoComportInitDefault=(uintptr_t)rt;
    it[0]=(AI_tdstComport){&init,NULL,1}; it[3]=(AI_tdstComport){&hold,NULL,1};
    rt[1]=(AI_tdstComport){&drop,NULL,1};
    for (j=0;j<82;++j) start[j]=N(1,0,0);
    for (j=0;j<145;++j) release[j]=N(1,0,0);
    start[0]=N(1,2,11); start[1]=N(2,11,6); start[2]=start[5]=N(2,12,1);
    start[3]=N(1,4,174); start[4]=N(2,12,4); start[26]=N(4,4,200);
    start[27]=N(5,0,11); start[28]=N(5,11,4); start[38]=N(4,0,0);
    start[39]=N(5,1,49); start[40]=N(6,11,22); start[41]=N(4,0,8);
    start[42]=N(5,39,0); start[43]=N(4,0,9); start[56]=N(5,4,71); start[68]=N(2,4,71);
    start[57]=start[58]=N(6,28,0); start[69]=start[70]=N(3,28,0);
    start[57].uParam.pComport=it+4; start[69].uParam.pComport=it+2;
    start[58].uParam.pComport=start[70].uParam.pComport=rt;
    carry[0]=N(1,4,158); carry[1]=N(2,23,0); carry[1].uParam.p_stEngObjValue=&heroes->object;
    carry[2]=N(2,18,14); carry[3]=N(1,4,163); carry[4]=N(2,13,0); carry[4].uParam.xValue=-90;
    release[1]=N(2,1,75); release[2]=N(3,12,8); release[3]=N(1,0,8);
    release[22]=N(2,5,0); release[23]=N(3,12,1);
    carry[5]=start[82]=release[145]=N(0,8,0);
    for (i=0;i<(base==4 ? 3u : 2u);++i) {
        const OsoPlumKeyProfile *p=oso_plum_key_profiles+base+i;
        HIE_tdstSuperObject *a=balls+i,*socket=sockets+i;
        OsoClone *c=keys+i;
        *a=(HIE_tdstSuperObject){0};
        a->hFatherDyn=&world; a->hNextBrotherDyn=socket;
        socket->hNextBrotherDyn=i==2 ? &trigger : i==1 && base!=4 ? NULL : balls+i+1;
        socket->hFatherDyn=&world;
        socket->st=(Standard){p->socket-1,p->receiver,p->receiver_model,6,0,0,0,5,p->socket_reset,socket};
        a->st=(Standard){p->ball-1,p->family,p->model,6,p->enabled ? 10 : 2|(1ul<<28),0,
                         p->saved,5,p->ball_reset,a};
        a->anim=(Anim){a,a,a}; a->hLocalMatrix=&a->anim.stGLIObjectMatrix; a->hGlobalMatrix=a;
        a->dyn=(Dyn){a,a}; a->sector=(Sector){a,a};
        a->object=(tdstEngineObject){&a->anim,&a->st,&a->dyn,&c->brain,NULL,a,NULL,NULL,&a->sector};
        c->brain.p_stMind=&c->mind;
        c->mind=(AI_tdstMind){c->ai,c->ai+1,&c->dsg,&model};
        for (j=0;j<2;++j) tables[i][j]=(AI_tdstActionTable){entries[i][j],3,0};
        c->ai[0]=(AI_tdstIntelligence){&model.p_stScriptAIIntell,it+3,NULL,(uintptr_t)it,tables[i]};
        c->ai[1]=(AI_tdstIntelligence){&model.p_stScriptAIReflex,rt+1,NULL,(uintptr_t)(rt+p->reflex-1),tables[i]+1};
        c->dsg=(AI_tdstDsgMem){c->vars.data,initial[i],&model.p_stDsgVar};
        c->vars.data[153]=1;
        initial[i][157]=c->vars.data[157]=(char)p->enabled;
        if (p->ball==94) {
            schema.p_cDsgMemDefaultInit=initial[i];
            c->dsg.p_cDsgMemBufferInit=NULL;
        }
        if (!p->enabled) {
            HIE_tdstSuperObject *link=&trigger;
            memcpy(initial[i],&link,4); memcpy(c->vars.data,&link,4);
        }
        initial[i][53]=c->vars.data[53]=10;
        initial[i][156]=c->vars.data[156]=(char)p->colour;
    }
}

static void bind_key(unsigned i,unsigned s,unsigned phase)
{
    HIE_tdstSuperObject *a=balls+i;
    oso_plum_keys[base+i]=(OsoPlumKey){&world,a,heroes+s-1,&heroes[s-1].object,
        owners[s-1],oso_actor_generation(s),s,phase,2};
    if (phase==OSO_KEY_RELEASE) {
        a->st.ulCustomBits|=128; /* M51 already cleared d59 */
        tables[i][1].ucNbEntriesUsed=1;
        entries[i][1][0]=(AI_tdstActionTableEntry){1,1,release+22};
    } else {
        memcpy(oso_clones[s-1].vars.data+8,&a,sizeof a);
        oso_modules[s-1]=(OsoModuleHold){100,oso_plum_key_profiles[base+i].ball,oso_actor_generation(s)};
    }
}
static void presence(unsigned ready,unsigned long p2)
{
    unsigned long ids[]={10,p2,12,13};
    unsigned j;
    oso_plum_recovery_presence(ready,ids);
    for (j=0;j<4;++j) {
        oso_host_presence(&oso_native,j,owners[j],ids[j],ready,&serial);
        owners[j]=ids[j];
    }
    active=ready;
    for (j=1;j<4;++j) if (!(ready&(1u<<j))) oso_seat_remove(&oso_native,j);
    oso_plum_key_tick();
    assert(!resets && !imposes);
}
static void finish(unsigned mask)
{
    oso_plum_recovery_tick();
    oso_plum_recovery_tick();
    assert(resets==mask && imposes==mask);
}

/* Water_10: Always reads presence before applying any seat changes. A
 * returned clone deliberately has the old pool address and (on a
 * reservation) the same lease, but no carry mailbox or input history. */
static int fail_spawn;
static void *water_spawn(void *ctx,unsigned seat,uint64_t lease)
{
    (void)ctx;
    assert(lease && seat>=2 && seat<=4);
    if (fail_spawn) return NULL;
    fresh|=1u<<(seat-1);
    memset(oso_clones[seat-1].vars.data,0,sizeof oso_clones[0].vars.data);
    return heroes+seat-1;
}

static void water_poll(unsigned mask,const unsigned long ids[4])
{
    OsoSeatFrame frame;
    fresh=0;
    oso_plum_recovery_presence(mask,ids);
    for (unsigned i=0;i<4;i++) {
        oso_host_presence(&oso_native,i,owners[i],ids[i],mask,&serial);
        owners[i]=ids[i];
    }
    active=mask;
    oso_actor_frame(&frame,&oso_native,mask|1u,0,&serial); /* retain P1 template */
    assert(oso_seats_apply(&oso_native,&frame)==(fail_spawn ? -2 : 1));
    dead&=mask&~fresh;
    oso_new_deaths&=mask&~fresh;
    oso_plum_key_tick();
    oso_plum_recovery_tick();
}

static void water_frame(unsigned seat,int ready,unsigned long owner)
{
    unsigned long ids[4];
    memcpy(ids,owners,sizeof ids);
    ids[seat-1]=owner;
    water_poll(ready ? 15u : 15u^(1u<<(seat-1)),ids);
}

/* Supply the engine side of the audited Water_10 M5, I29, R2 and I3
 * boundaries. Only this fixture writes d59, d22 and receiver bit 28. */
static OsoClone receivers[2];
static AI_tdstDsgVarInfo rx_fields[3]={{2,2},{1,2},{0,0}};
static AI_tdstDsgVar rx_schema={3,3,rx_fields},*rx_vars=&rx_schema;
static AI_tdstNodeInterpret search[12],body[27];
static Rule rest={search},pickup={body};
static AI_tdstMacro m5={&pickup};
enum { IDLE, CONTACT, GRAB, COPY_MODULE, THROW, AIM, HIT };
static int event;

static void oso_combat_react(HIE_tdstSuperObject *a)
{
    AI_tdstNodeInterpret *n=body+15;
    AI_tdstNodeInterpret cmd[]={N(2,2,24),N(3,11,59),N(3,4,174),N(4,12,8),N(4,12,0)};
    long result;
    ++reactions;
    if (event==IDLE) return;
    assert(a==oso_plum_key_running);
    if (event==CONTACT) {
        OsoClone *c=oso_clones+(water_contact-heroes);
        assert(oso_plum_key_zde(a,n,a,heroes,1,1,&result) && result);
        assert(!oso_plum_key_skip(a,n+1));
        assert(oso_plum_key_ref(a,n+3,&heroes->object)==&water_contact->object);
        c->vars.data[1]=2;
        assert(!oso_plum_key_skip(a,n+6));
        assert(oso_plum_key_ref(a,n+8,&heroes->object)==&water_contact->object);
        memcpy(c->vars.data+8,&a,sizeof a);
    } else if (event==GRAB || event==THROW) {
        HIE_tdstSuperObject *item=oso_key_item(oso_key_mind(a));
        assert(item);
        cmd[4].uParam.lValue=event==THROW;
        assert(!oso_plum_key_skip(a,cmd));
        if (event==THROW) item->st.ulCustomBits|=128;
        else item->st.ulCustomBits&=~128u;
    } else if (event==COPY_MODULE) {
        assert(!oso_plum_key_skip(a,carry));
        assert(oso_plum_key_ref(a,carry+1,&heroes->object)==&water_contact->object);
        oso_plum_key_copy(a,water_contact);
    } else {
        unsigned i=(unsigned)(a-balls);
        HIE_tdstSuperObject *dest=sockets+i;
        if (event==AIM) {
            assert(!oso_key_reject_candidate(a,dest,1ul<<5));
            assert(oso_key_reject_candidate(a,sockets+!i,1ul<<5));
            keys[i].ai[0].p_stCurrentComport=it+2;
            keys[i].ai[1].p_stCurrentComport=rt;
        } else {
            assert(event==HIT && !oso_plum_keys[base+i].phase);
            assert(!oso_key_reject_candidate(a,dest,1ul<<30));
            assert(oso_key_byte(oso_key_mind(a),29,1)==oso_key_byte(oso_key_mind(dest),3,0));
            assert(!(dest->st.ulCustomBits&GAM_C_CustBitAIUser1));
            memcpy(keys[i].vars.data+116,&dest,sizeof dest);
            dest->st.ulCustomBits|=GAM_C_CustBitAIUser1;
            assert(oso_key_reject_candidate(a,dest,1ul<<30));
        }
    }
}

static void water_event(HIE_tdstSuperObject *a,int op)
{
    unsigned before=reactions;
    event=op;
    oso_plum_key_react(a);
    event=IDLE;
    assert(reactions==before+1 && !oso_key_turn && !oso_plum_key_running);
}

static void water_retake(unsigned i,unsigned survivor)
{
    AI_tdstNodeInterpret *n=body+15;
    OsoClone *c=oso_clones+survivor-1;
    assert((resets&(1u<<i)) && (imposes&(1u<<i)));
    /* Post-init I5/R1 rest and an eligible grounded survivor. */
    keys[i].ai[0].p_stCurrentComport=it+4;
    keys[i].ai[1].p_stCurrentComport=rt;
    keys[i].vars.data[153]=0;
    memset(entries[i],0,sizeof entries[i]);
    tables[i][1].ucNbEntriesUsed=0;
    balls[i].st.ulCustomBits|=128;
    it[4]=(AI_tdstComport){&rest,NULL,1};
    search[10]=N(3,39,0); search[10].uParam.p_stMacro=&m5;
    n[-5]=N(4,1,15); n[-4]=N(5,0,11); n[-3]=n[-1]=N(5,12,1);
    n[-2]=n[3]=n[8]=N(5,23,0);
    n[-2].uParam.p_stEngObjValue=n[3].uParam.p_stEngObjValue=n[8].uParam.p_stEngObjValue=&heroes->object;
    n[0]=N(2,0,8); n[1]=n[6]=N(3,2,11); n[2]=n[7]=N(4,2,12);
    n[4]=N(5,11,80); n[5]=N(4,12,2); n[9]=N(5,11,59); n[10]=N(4,0,11); n[11]=N(0,8,0);
    water_contact=heroes+survivor-1;
    c->ai[0].p_stCurrentComport=hi+1;
    c->ai[1].p_stCurrentComport=hr+3;
    water_event(balls+i,CONTACT);
    assert(oso_plum_keys[base+i].phase==OSO_KEY_TAKE && oso_plum_keys[base+i].seat==survivor);
    c->ai[0].p_stCurrentComport=hi+28;
    c->ai[1].p_stCurrentComport=hr+12;
    c->vars.data[1]=0;
    water_event(water_contact,GRAB);
    keys[i].ai[0].p_stCurrentComport=it+3;
    keys[i].ai[1].p_stCurrentComport=rt+1;
    keys[i].vars.data[153]=1;
    water_event(balls+i,COPY_MODULE);
    assert(oso_modules[survivor-1].id==94+i);
}

static void water_receiver(unsigned i)
{
    OsoClone *r=receivers+i;
    r->brain.p_stMind=&r->mind;
    r->mind.p_stDsgMem=&r->dsg;
    r->dsg=(AI_tdstDsgMem){r->vars.data,NULL,&rx_vars};
    r->vars.data[0]=r->vars.data[1]=1;
    r->vars.data[2]=(char)(i*2);
    sockets[i].object.h_Brain=&r->brain;
}

static void water_place(unsigned i,unsigned seat)
{
    assert(oso_plum_keys[base+i].seat==seat && oso_modules[seat-1].id==94+i);
    water_event(heroes+seat-1,THROW);
    assert(!oso_modules[seat-1].id && oso_plum_keys[base+i].phase==OSO_KEY_RELEASE);
    water_event(balls+i,AIM);
    water_event(balls+i,HIT);
}

/* P2 dies then leaves while P3 loses transport during the release Wait.
 * P1 may be an unoccupied template. The sole survivor takes both via M5. */
static void water_pair(unsigned survivor,unsigned first)
{
    const unsigned long ids[]={survivor==1 ? 10 : 0,0,12,survivor==4 ? 13 : 0};
    base=2;
    setup();
    oso_native.localLease=oso_native.slot[0].lease;
    oso_native.ops.spawn=water_spawn;
    water_receiver(0);
    water_receiver(1);
    bind_key(0,2,OSO_KEY_HELD);
    bind_key(1,3,OSO_KEY_RELEASE);
    oso_plum_recovery_capture(0,NULL,heroes+1);
    oso_plum_key_forget(heroes+1);
    oso_new_deaths=2;
    water_poll(1u<<(survivor-1),ids);
    finish(3);
    assert(!oso_modules[1].id && !oso_modules[2].id);
    water_retake(first,survivor);
    water_place(first,survivor);
    assert(!sockets[!first].st.ulCustomBits);
    memset(oso_clones[survivor-1].vars.data+8,0,sizeof(void *));
    ++GAM_g_ulEngineTrameNumber;
    water_retake(!first,survivor);
    water_place(!first,survivor);
    assert((sockets[0].st.ulCustomBits&sockets[1].st.ulCustomBits&GAM_C_CustBitAIUser1)!=0);
    finish(3);
}

enum { LEAVE, DEATH, DEATH_LEAVE, DEATH_REPLACE, RESUME, EXPIRE, RETRY };
static int water_loss(unsigned i,unsigned s,unsigned phase,int path)
{
    const unsigned bit=1u<<i;
    const unsigned long owner=9+s;
    const unsigned peer=s==4 ? 2 : s+1, survivor=s==2 ? 4 : s-1;
    base=2;
    setup();
    oso_native.localLease=oso_native.slot[0].lease;
    oso_native.ops.spawn=water_spawn;
    water_receiver(0);
    water_receiver(1);
    bind_key(i,s,phase);
    bind_key(!i,peer,OSO_KEY_HELD);
    if (path>=DEATH && path<=DEATH_REPLACE) {
        oso_plum_recovery_capture(0,NULL,heroes+s-1);
        oso_plum_key_forget(heroes+s-1);
        dead=1u<<(s-1);
        assert(oso_plum_losses[base+i].session);
    }
    if (path>=RESUME) {
        sequence=1; /* roster continues, reset deferred until control returns */
        water_frame(s,0,owner);
        assert(!resets && oso_plum_losses[base+i].session && !oso_player_actor(s));
        sequence=0;
        fail_spawn=path==RETRY;
        water_frame(s,path!=EXPIRE,path!=EXPIRE ? owner : 0);
        fail_spawn=0;
        if (path==RETRY) {
            assert(!oso_player_actor(s));
            water_frame(s,1,owner);
            assert(oso_player_actor(s)==heroes+s-1 && !oso_key_item(oso_key_mind(heroes+s-1)));
        }
    } else {
        water_frame(s,path==DEATH || path==DEATH_REPLACE,
                    path==DEATH ? owner : path==DEATH_REPLACE ? 77 : 0);
    }
    assert(!oso_plum_keys[base+i].seat && !oso_modules[s-1].id);
    oso_plum_recovery_tick();
    if (resets!=bit || imposes!=bit) {
        /* No receipt to retry. I4/R2 with no carrier cannot run the
         * native reaction, including the suspended placement Wait. */
        assert(!oso_plum_losses[base+i].session);
        reactions=0;
        for (int n=0;n<3;n++) {
            oso_plum_key_tick();
            oso_plum_recovery_tick();
            oso_plum_key_react(balls+i);
        }
        assert(!reactions && !resets && !imposes);
        return 1;
    }
    assert(!sockets[0].st.ulCustomBits && !sockets[1].st.ulCustomBits);
    water_retake(i,survivor);
    water_place(!i,peer);
    assert(!sockets[i].st.ulCustomBits && sockets[!i].st.ulCustomBits==GAM_C_CustBitAIUser1);
    water_place(i,survivor);
    assert(sockets[0].st.ulCustomBits==GAM_C_CustBitAIUser1 &&
           sockets[1].st.ulCustomBits==GAM_C_CustBitAIUser1);
    finish(bit);
    return 0;
}

static void water_vetoes(void)
{
    base=2;
    for (unsigned fault=0;fault<11;fault++) {
        setup();
        oso_native.localLease=oso_native.slot[0].lease;
        oso_native.ops.spawn=water_spawn;
        bind_key(0,2,OSO_KEY_RELEASE);
        if (fault<2) {
            oso_plum_recovery_capture(0,NULL,heroes+1);
            oso_plum_key_forget(heroes+1);
            if (fault==1) {
                oso_new_deaths=2;
                oso_native.slot[1].lease^=UINT64_C(1)<<32;
            }
            water_frame(2,0,0); /* missing death or wrong dying lease */
        } else {
            sequence=1;
            water_frame(2,0,11);
            if (fault==2) oso_native.reserved[1]^=UINT64_C(1)<<32;
            if (fault==3) ++oso_native.session;
            if (fault==4) oso_native.reserved[1]=0;
            if (fault==5) {
                /* Returning without the validated pre-mutation edge. */
                active=15;
                oso_native.slot[1]=(OsoSeat){heroes+1,oso_native.reserved[1]};
            } else water_frame(2,1,11);
            if (fault==6) oso_native.slot[1].lease^=UINT64_C(1)<<32;
            if (fault==7) keys[0].vars.data[116]=1; /* d22 already set */
            if (fault==8) sockets[0].st.ulCustomBits=GAM_C_CustBitAIUser1;
            if (fault==9) bind_key(0,4,OSO_KEY_HELD);
            if (fault==10) entries[0][1][0].p_stNode=release+23;
            sequence=0;
        }
        finish(0);
    }
    puts("PASS Water_10 stale death, rejoin proof, lease/session, committed destination, rebind, cursor vetoes");
}

static int water_cases(void)
{
    static const char *names[]={"leave","death","death+leave","death+replace",
                                "reserve+resume","reserve+expire","reserve+retry"};
    int total=0;
    water_vetoes();
    for (int path=LEAVE;path<=RETRY;path++) {
        int failures=0;
        for (unsigned i=0;i<2;i++)
            for (unsigned s=2;s<=4;s++)
                for (unsigned phase=OSO_KEY_HELD;phase<=OSO_KEY_RELEASE;phase++)
                    failures+=water_loss(i,s,phase,path);
        printf("%s Water_10 %s: %d/12 stuck I4/R2 (94/95, P2-P4, held/Wait)\n",
               failures ? "FAIL" : "PASS",names[path],failures);
        total+=failures;
    }
    if (!total) {
        puts("PASS Water_10 84 survivor retakes, independent peer carries, both socket orders");
        for (unsigned first=0;first<2;first++) {
            water_pair(1,first);
            water_pair(4,first);
        }
        puts("PASS Water_10 simultaneous losses: P1 or sparse P4 alone retakes both in either order");
    }
    return total!=0;
}

int main(void)
{
    unsigned fault,s;
    for (s=2;s<=4;++s) {
        setup(); bind_key(0,s,OSO_KEY_HELD);
        presence(15u^(1u<<(s-1)),11);
        assert(!oso_modules[s-1].id && !oso_plum_keys[0].seat);
        finish(1);
    }
    setup(); bind_key(0,2,OSO_KEY_HELD); bind_key(1,3,OSO_KEY_RELEASE);
    presence(9,11); finish(3);
    setup(); bind_key(0,2,OSO_KEY_HELD); bind_key(1,4,OSO_KEY_HELD);
    presence(15,77);
    oso_native.slot[1]=(OsoSeat){heroes+1,++serial}; /* same pool address, new lease */
    finish(1);
    assert(oso_plum_keys[1].seat==4 && oso_modules[3].id==74);
    setup(); bind_key(1,3,OSO_KEY_HELD);
    keys[1].ai[0].p_stCurrentComport=it+4; keys[1].ai[1].p_stCurrentComport=rt;
    keys[1].vars.data[153]=0;
    presence(11,11); finish(2);
    for (fault=0;fault<5;++fault) {
        setup(); bind_key(0,2,OSO_KEY_HELD);
        oso_plum_key_running=heroes+1;
        oso_plum_recovery_capture(0,NULL,heroes+1);
        oso_plum_key_forget(heroes+1);
        assert(!resets);
        oso_plum_key_running=NULL;
        dead=fault==1 || fault==4 ? 0 : 2;
        if (fault==2) oso_native.slot[1].lease+=UINT64_C(1)<<32;
        if (fault==3) fresh=2;
        if (fault==4) oso_new_deaths=2;
        oso_plum_key_tick(); finish(!fault || fault==4);
    }
    /* The bridge must reject private state mismatches even on death,
       where the native HP/liveness test can no longer be used. */
    for (fault=0;fault<11;++fault) {
        setup(); bind_key(0,2,OSO_KEY_HELD);
        if (fault==0) oso_native.local=2;
        if (fault==1) oso_native.hero=heroes+3;
        if (fault==2) oso_native.slot[2].lease=oso_native.slot[1].lease;
        if (fault==3) oso_native.slot[2].actor=heroes+1;
        if (fault==4) owners[2]=owners[1];
        if (fault==5) heroes[1].object.h_Brain=&oso_clones[2].brain;
        if (fault==6) oso_clones[1].brain.p_stMind=&oso_clones[2].mind;
        if (fault==7) oso_clones[1].mind.p_stDsgMem=&oso_clones[2].dsg;
        if (fault==8) oso_clones[1].dsg.p_cDsgMemBuffer=oso_clones[2].vars.data;
        if (fault==9) fresh=2;
        if (fault==10) oso_plum_keys[0].object=&heroes[2].object;
        oso_plum_recovery_capture(0,NULL,heroes+1);
        assert(!oso_plum_losses[0].session);
        oso_plum_key_forget(heroes+1);
        dead=2;
        finish(0);
    }
    for (fault=0;fault<28;++fault) {
        setup(); bind_key(0,fault==0 ? 1 : 2,fault==1 ? OSO_KEY_TAKE : OSO_KEY_HELD);
        if (fault==2) client=2;
        if (fault==3) ++oso_plum_keys[0].owner;
        if (fault==4) oso_plum_keys[0].lease+=UINT64_C(1)<<32;
        if (fault==5) memset(oso_clones[1].vars.data+8,0,sizeof(void *));
        if (fault==6) oso_presence_seen=0;
        if (fault==7) oso_plum_key_forget(heroes+1);
        presence(fault==8 ? 15 : 13,11);
        if (fault==9) ++oso_native.session;
        if (fault==10) oso_native.reserved[1]+=UINT64_C(1)<<32;
        if (fault==11) keys[0].vars.data[116]=1;
        if (fault==12) keys[0].vars.data[156]=2;
        if (fault==13) sockets[0].st.ulCustomBits=GAM_C_CustBitAIUser1;
        if (fault==14) fields[4].eInitType=4;
        if (fault==15) keys[0].ai[1].ulNoComportInit=(uintptr_t)rt;
        if (fault==16) balls[0].st.ucMiscFlags=2;
        if (fault==17) start[40].uParam.lValue=17;
        if (fault==18) missing_sai=1;
        if (fault==19) oso_plum_recovery_clear();
        if (fault==20) oso_plum_keys[0].phase=OSO_KEY_CONTACT;
        if (fault==21) oso_cp_opening.stage=1;
        if (fault==22) active=15;
        if (fault==23) world.hFirstElementDyn=balls+1;
        if (fault==24) tables[0][0].p_stEntry=entries[1][0];
        if (fault==25) balls->object.light=balls;
        if (fault==26) oso_plum_key_running=heroes;
        if (fault==27) balls->st.ulCustomBits|=128;
        finish(0);
        oso_plum_key_running=NULL;
    }
    setup(); bind_key(0,2,OSO_KEY_RELEASE);
    presence(13,11); entries[0][1][0].p_stNode=release+23; finish(0);
    setup(); bind_key(0,2,OSO_KEY_HELD);
    presence(13,11); oso_native.session+=UINT64_C(1)<<32; finish(0);
    setup(); bind_key(0,2,OSO_KEY_HELD);
    presence(13,11);
    oso_native.slot[1]=(OsoSeat){heroes+1,oso_native.reserved[1]};
    active=15; finish(0);
    for (base=2;base<=4;base+=2) {
        setup(); bind_key(0,2,OSO_KEY_HELD); bind_key(1,3,OSO_KEY_RELEASE);
        if (base==4) bind_key(2,4,OSO_KEY_HELD);
        presence(1,11); paused=1; finish(0); paused=0;
        finish(base==4 ? 7 : 3);
        setup(); bind_key(0,2,OSO_KEY_HELD); presence(13,11);
        initial[0][157]^=1; finish(0);
        setup(); bind_key(0,2,OSO_KEY_RELEASE); presence(13,11);
        sockets[0].st.ulCustomBits=1ul<<27; finish(0);
    }
    base=4;
    setup(); bind_key(2,3,OSO_KEY_HELD); presence(11,11);
    tables[2][1].p_stEntry=entries[0][1]; finish(0); /* first peer, not the last */
    setup(); bind_key(0,2,OSO_KEY_HELD); presence(13,11);
    trigger.st.ulCustomBits=0; finish(0);
    setup(); bind_key(0,2,OSO_KEY_HELD); presence(13,11);
    sockets[2].st.ulCustomBits=1ul<<27; finish(1);
    puts("PASS Plum/Water/Vulca loss: per-key resets, dormant mode, model fallback, Wait, paused and recycled seats");
    return water_cases();
}
