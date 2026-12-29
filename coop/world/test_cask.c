/* python -B -m world.cask_fixture. Actual engine types, PC node spans,
 * distance, eligibility, action tables, waits, matrix and collider stores.
 * The callback driver supplies script branches, ZDE results and timer ticks. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <oso_interaction_policy.h>
#pragma warning(push,0)
#include <windows.h>
#include "MTH/MTH_xNeg.h"
#include "GAM/GAM_types.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/PlayAnim.h"
#include "GAM/ChanList.h"
#include "GAM/Actions/CollSet.h"
#include "AI/AI_types.h"
#include "AI/StrIntel.h"
#include "AI/GSParam.h"
#include "AI/MetaAction.h"
#include "AI/DsgMem.h"
#include "AI/ActConst.h"
#include "AI/AITools.h"
#include "AI/ActTable.c"
#include "AI/ActParam.c"
#pragma warning(pop)

#undef assert
static void fail(int line,const char *expr) {
    fprintf(stderr,"Cask line %d: %s\n",line,expr);
    exit(1);
}
#define assert(x) ((x) ? (void)0 : fail(__LINE__,#x))
_Static_assert(sizeof(void*)==4 && sizeof(AI_tdstNodeInterpret)==8,"MSVC x86 required");
static POS_tdstCompletePosition identity,*POS_g_p_stIdentityMatrix=&identity;
#pragma warning(push)
#pragma warning(disable:4244) /* engine norm returns double through MTH_tdxReal */
#include "distance.inc"
#pragma warning(pop)

typedef HIE_tdstSuperObject SO;
typedef AI_tdstNodeInterpret Node;
typedef struct {
    SO so,leaf;
    POS_tdstCompletePosition pose,module;
    struct tdstStandardGame_ st;
    struct tdst3dData_ data;
    tdstAChannel channels[15];
    tdstCollSet coll;
    tdstEngineObject obj;
    AI_tdstBrain brain;
    AI_tdstMind mind;
    AI_tdstIntelligence ai[2];
    AI_tdstScriptAI table[2],*ptr[2];
    AI_tdstActionTable actions[2];
    AI_tdstActionTableEntry entry[2][3];
    AI_tdstDsgMem mem;
    AI_tdstDsgVar schema,*vars;
    AI_tdstDsgVarInfo info[115];
    unsigned char buf[524];
} Actor;
static Actor a[9];
static AI_tdstComport heroI[46],heroR[16],barI[9],barR[6],flame[2],gerbe[3];
static AI_tdstTreeInterpret trees[12];
static AI_tdstMacro contact,fall,accept_call;
static SO world,idle,*gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&idle;
static struct {SO *g_hMainActor; int eEngineMode; char szLevelName[24];
    struct {unsigned long ulCurrentTimerCount;} stEngineTimer;} engine;
#define g_stEngineStructure engine
#define E_EM_ModePlaying 1
#define fn_h_StandardGameGetSuperObject(x) ((x)->h_SuperObject)
#define fn_vDesactiveAnObject(obj) store(obj)
#define oso_world_actor(so,other) ((so)!=(other) && !(((Actor*)so)->st.ucMiscFlags&GAM_C_Always))
#define oso_actor2() (&a[1].so)
static void oso_type_label(char *out,long idx,int model) {
    if (!strcmp(engine.szLevelName,"Morb_10")) {
        if (idx==(model?39:27)) {strcpy(out,model?"CEB_porte_bois":"porte_bois");return;}
        if (idx==(model?40:28)) {strcpy(out,model?"STN_sparadrap_m":"sparadrap_metal");return;}
    }
    if (!strcmp(engine.szLevelName,"Cask_10")) {
        if (idx==(model?20:14)) {strcpy(out,model?"CEB_porte_bois":"porte_bois");return;}
        if (idx==(model?21:15)) {strcpy(out,model?"STN_sparadrap_m":"sparadrap_metal");return;}
    }
    strcpy(out,model?"BNT_TonneauFuse":"tonneau_boum");
}
#undef GAM_g_ulEngineTrameNumber
static unsigned long GAM_g_ulEngineTrameNumber,owners[4];
static uint64_t lease[4];
static int guest,fresh,oso_new_deaths,roster,touch,stores,ordinary,turns,oso_barrel_returned,entry;
static struct { unsigned dead; } oso_life;
static SO *staged;
static unsigned tested;
static OsoModuleHold oso_modules[4];
static OsoCarried oso_carried;
static OsoBarrelCycle oso_barrel_cycle;
static OsoBarrelContact oso_barrel_contact,oso_barrel_owner;
static struct { SO *owner; } oso_dialogues[4];
#define oso_dispenser_log(...)
#define oso_seat() guest
#define oso_dead_mask() oso_life.dead
#define oso_dead() oso_life.dead
#define oso_shell_staged(h) ((h)==staged)
#define oso_ski_staged(h) 0
#define oso_mine_staged(h) 0
#define oso_razor_recovery_staged(h) 0
#define oso_bonus_stage(h) 0
#define oso_shell_vehicle() 0
#define oso_ski_vehicle() 0
#define oso_mine_vehicle() 0
#define oso_bonus_shared_runner() 0
#define oso_razor_vehicle_main() 0
#define oso_active_roster() roster
#define oso_scripted_entry() entry
#define oso_fresh_clones() fresh
#define oso_owner_id(i) owners[i]
#define oso_actor_generation(i) lease[(i)-1]
#define CAM_fn_bSuperObjectIsACamera(h) 0
#define HIE_fn_SO_bIsSuperimposed(h) 0
static void ordinary_react(SO *);
#define oso_plum_key_react(h) ordinary_react(h)
#define oso_bast10_react(h) ordinary_react(h)
#define oso_flag_address(a,b,c) NULL
#define oso_linked_button(a,b) 0
#define oso_script_flag(a,b) (-1)
#define oso_has_script_action(s) 1
#define getenv(key) "1"
static SO *oso_player_actor(int s) {return (roster&(1<<(s-1))) ? &a[s-1].so : NULL;}
static void store(tdstEngineObject *o) {
    ++stores;
    o->h_StandardGame->ucMiscFlags=8;
    o->h_StandardGame->h_SuperObject->hFatherDyn=&idle;
    idle.hFirstElementDyn=o->h_StandardGame->h_SuperObject;
}
static int fn_bThisZdeFromOneVsThisZdeFromTwo(SO *o,int m,int c,SO *h,int n,int z) {
    assert(!m && !n && c==1 && (z==1 || z==2));
    for (int j=0;j<4;j++) if (h==&a[j].so) tested|=1u<<j;
    return h==&a[touch].so;
}
void oso_ri_event(const char *s,void *a,void *b,void *c,int i,long v) {}
void oso_prelude_wait(void *a,void *b,long t) {}
void oso_razor_wait(void *a,long t) {}
void oso_rf_wait(void *a,void *node,long t) {}
void oso_mine_loss_wait(void *a,void *b,long t) {}
void oso_manual_crash_wait(void *a,void *b,long t) {}
void oso_razor_recovery_wait(void *a,void *b,long t) {}
int oso_air_collider(void *a,void *b,void *c,void *d,int i,int j) { abort(); }
static Node *default_init(SO *so,Node *n) {
    assert(n->eType==12 && n->uParam.lValue==1);
    fn_vSetActionParamlValue(0,so,n->uParam.lValue);
    return n+1;
}
#define fn_p_stDefaultActionInit default_init
unsigned char g_ucNRule=1,g_ucIsInMacro,bSomethingDone;
Node *g_p_stTreeMacro;
AI_tdstIntelligence *g_p_stIntelligence;
#undef M_AIFatalError
#define M_AIFatalError(x) abort()
#define OSO_OBSERVE(...)
#define fn_p_fn_pGetMetaActionInitFunctionPtr(id) (assert(!(id)),fn_p_stFrozenWaitInit)
#define fn_p_fn_pGetMetaActionFunctionPtr(id) (assert(!(id)),fn_ucFrozenWait)
static void oso_observe_reaction(SO *,int);
#include "deps.inc"
#include <oso_cask.h>

/* Installed unseen-AI gate; only the main and carrier sectors are supplied. */
#include <oso_sector_set.h>
static SO native,shore_sector,*carrier_sector=&shore_sector;
static OsoSectorSet oso_sectors={{&native,&shore_sector},2};
static int paused,terminal,hidden;
#define HIE_fn_SO_bIsHidden(h) hidden
#define g_hSOCurrentMainSector (&native)
#define oso_impact_online() 1
#undef GAM_g_bEngineFrozen
#define GAM_g_bEngineFrozen 0
#define GAM_g_bInGameMenu 0
#define oso_party_paused() paused
#define oso_scene_active() 0
#define oso_encounter_kind() 0
#define OSO_FREE_PLAY 0
#define oso_team_wipe() 0
#define oso_reconnecting() 0
#define oso_campaign_deaths() oso_life.dead
#define oso_roster() roster
#define oso_combat_roster() roster
#define oso_hero_terminal(h) terminal
#define oso_native_puzzle_due(h) 0
#define oso_ly_guest_due(h) 0
#define oso_sector_retained(h) 0
#define oso_sector_covered(set,j,end,s) ((set)->root[j]==(s))
#define GAM_fn_hGetCurrentSector(h) ((h)==&a[7].so ? &shore_sector : carrier_sector)
#define fn_h_SectInfoGetCurrentSector(s) (&shore_sector)
#include "flame.inc"

/* Installed WORLD puzzle dispatch and native kill flags. Stub teardown of
 * graphics/sound only; no local keg, hit or shooter is supplied on join. */
typedef struct {long id; char family[16],model[16]; int flags,interaction;} OsoEntity;
static int kills,epoch;
#define oso_snapshot_tick() 401ul
#define oso_snapshot_epoch() epoch
#define oso_level() engine.szLevelName
#define oso_apply_interaction(...) abort()
#define oso_puzzle_log(event,...) assert(!strcmp(event,"REMOVE") || !strcmp(event,"STORE") || !strcmp(event,"REUSE"))
static void reuse(tdstEngineObject *o) {
    assert(o==&a[5].obj && !strcmp(engine.szLevelName,"Morb_10"));
    o->h_StandardGame->ucMiscFlags=14;
    o->h_StandardGame->h_SuperObject->hFatherDyn=&world;
}
#define fn_vForceActiveAnObject(o) reuse(o)
#define PLA_fn_vDesInitAllChildOfCharacter(...) (++kills)
#define fn_vInitOneObject(...) abort()
#define SND_fn_vKillObjectSound2(...) ((void)0)
#ifndef M_UnactivateObject
#define M_UnactivateObject(o) fn_vStandardGameSetIsActive((o)->h_StandardGame,0)
#define M_ObjectIsActivable(o) fn_bf1StandardGameGetIsActivable((o)->h_StandardGame)
#define M_GetSuperObject(o) ((o)->h_StandardGame->h_SuperObject)
#endif
void oso_director_retired(void *so) {abort();}
void oso_combat_retired(void *so) {abort();}
#include "door.inc"

/* Feed the native communication procedure its evaluated Ultra and PC constants. */
static SO *ultra;
static int veto;
#define fn_vGetUltraOperatorPerso(ok,so,out) (*(out)=ultra)
#define oso_impact_write(...) (!veto)
#define oso_impact_field(...)
#define oso_rebound_field(a,b,c,previous,...) ((void)(previous))
#define oso_charge_stale_write(...) 0
#define oso_charge_field(...)
#define oso_rhop_type(...)
#define oso_ai_observe(...)
static Node *argument(SO *so,Node *n,AI_tdstGetSetParam *v) {
    if (n->eType==16) {
        for (int j=0;j<3;j++) v->uParam.a_xVectorValue[j]=n[j+1].uParam.xValue;
        return n+4;
    }
    if (n->eType==11 && n->uParam.lValue==5) {
        memset(v,0,sizeof *v); /* supplied R3 impact vector */
    } else if (n->eType==12) {
        M_Full_GetSetParam_Integer(v,n->uParam.lValue);
    } else {
        assert(n->eType==13);
        M_Full_GetSetParam_Float(v,n->uParam.xValue);
    }
    return n+1;
}
#define fn_p_stEvalTree argument
#include "stores.inc"
#pragma warning(push)
#pragma warning(disable:4244) /* procedure converts script priority to a byte */
#include "coll.inc"
#pragma warning(pop)

#define READ(name,size) static Node name[size];
#include "tables.inc"
#undef READ
static void nodes(int map) {
    FILE *f=fopen(map==CASK_MORB?"morb.bin":map==10?"nodes10.bin":"nodes30.bin","rb");
    assert(f);
#define READ(name,size) if (map!=CASK_MORB || strncmp(#name,"spray",5)) { \
    assert(fread(name,sizeof(Node),size,f)==size); \
    for (int j=0;j<size;j++) if (name[j].eType==23 && name[j].uParam.lValue==0x1a22d8) \
        name[j].uParam.p_stEngObjValue=&a[0].obj; }
#include "tables.inc"
#undef READ
    assert(fgetc(f)==EOF);
    fclose(f);
    i4[123].uParam.pComport=heroR+10;
    i4[126].uParam.pComport=heroI+19;
    contact.p_stInitTree=trees;
    trees[0].p_stNodeInterpret=m5;
    r6[3].uParam.p_stMacro=&contact;
    trees[10].p_stNodeInterpret=m4;
    fall.p_stInitTree=trees+10;
    r1[0].uParam.p_stMacro=&contact;
    r1[1].uParam.p_stMacro=&fall;
    trees[9].p_stNodeInterpret=accept_body;
    accept_call.p_stInitTree=trees+9;
    stand[88].uParam.p_stMacro=&accept_call;
}
static void rule(AI_tdstComport *t,int slot,Node *n) {
    trees[slot].p_stNodeInterpret=n;
    t->p_stRules=trees+slot;
    t->ucNbRules=1;
}
static void phase(Actor *h,int i,int r) {
    fn_ucChangeComportIntell(h->ai,(AI_tdstComport *)h->ptr[0]->p_stComport+i-1);
    fn_ucChangeComportIntell(h->ai+1,(AI_tdstComport *)h->ptr[1]->p_stComport+r-1);
}
static void actor(int j,int id,int f,int m,int count,AI_tdstComport *it,AI_tdstComport *rt) {
    Actor *h=a+j;
    h->so.ulTypeOfLinkedObject=HIE_C_ulActor;
    h->so.hLinkedObject.p_Void=&h->obj;
    h->so.hFatherDyn=&world;
    h->so.hGlobalMatrix=&h->pose;
    h->pose.ulType=h->module.ulType=POS_C_ulTranslationMatrixFlag;
    h->leaf.hGlobalMatrix=&h->module;
    h->module.stTranslationVector.xX=(float)(j+1);
    h->leaf.hFatherDyn=&h->so;
    h->st.h_SuperObject=&h->so;
    h->st.otObjectPersonalType=id-1;
    h->st.otObjectFamilyType=f;
    h->st.otObjectModelType=m;
    h->st.ucHitPoints=10;
    h->st.ucMiscFlags=14;
    h->st.eInitFlagWhenOutOfZone=OI_NeverBackWhenTaken;
    h->st.eInitFlagWhenDeadOrTaken=id==40 || id==71 || id==83?OI_WhenMapJustLoaded:OI_WhenPlayerIsDead;
    h->obj.h_CollSet=&h->coll;
    h->obj.h_StandardGame=&h->st;
    h->obj.h_3dData=&h->data;
    h->data.hArrayOfChannels=h->channels;
    h->data.ulNumberOfChannels=15;
    h->channels[14].hSupObject=&h->leaf;
    h->obj.h_Brain=&h->brain;
    h->brain.p_stMind=&h->mind;
    h->mind.p_stAIModel=(void*)heroI;
    h->mind.p_stIntelligence=h->ai;
    h->mind.p_stReflex=h->ai+1;
    h->mind.p_stDsgMem=&h->mem;
    h->mem.p_cDsgMemBuffer=(char *)h->buf;
    h->mem.p_p_stDsgVar=j<4 ? &a->vars : &h->vars;
    h->vars=&h->schema;
    h->schema.p_stDsgVarInfo=h->info;
    h->schema.ucNbDsgVar=(unsigned char)count;
    h->schema.ulSize=sizeof h->buf;
    for (int k=0;k<2;k++) {
        h->ai[k].p_p_stScriptAI=h->ptr+k;
        h->ptr[k]=h->table+k;
        h->table[k].ulNbComport=j<4 ? (k?16:46) : j>=7 ? (j==7?2:3) : (k?6:9);
        h->table[k].p_stComport=k?rt:it;
        h->ai[k].p_stActionTable=h->actions+k;
        h->actions[k].p_stEntry=h->entry[k];
        h->actions[k].ucNbEntries=3;
    }
}
#define INT(h,n) (*(long*)((h)->buf+n))
#define LINK(h,n) (*(SO **)((h)->buf+n))
static Actor *bar,*player;
static OsoCask *pin;
static void setup(int map,int index) {
    static int fuel[6]={30000,32000,38000,13000,17200,4000};
    nodes(map);
    oso_cask_forget(NULL);
    memset(a,0,sizeof a);
    idle.hFirstElementDyn=world.hFirstElementDyn=NULL;
    memset(&oso_carried,0,sizeof oso_carried);
    memset(oso_modules,0,sizeof oso_modules);
    oso_barrel_cycle=(OsoBarrelCycle){0};
    strcpy(engine.szLevelName,map==CASK_MORB?"Morb_10":map==10?"Cask_10":"Cask_30");
    engine.eEngineMode=1;
    engine.g_hMainActor=&a[0].so;
    roster=15; guest=fresh=stores=ordinary=turns=oso_barrel_returned=entry=0;
    staged=NULL; oso_life.dead=oso_new_deaths=tested=0;
    touch=1; GAM_g_ulEngineTrameNumber=100;
    for (int j=0;j<4;j++) {
        actor(j,1,0,0,115,heroI,heroR);
        a[j].info[9]=(AI_tdstDsgVarInfo){519,2};
        a[j].info[80]=(AI_tdstDsgVarInfo){500,2};
        a[j].info[59]=(AI_tdstDsgVarInfo){260,9};
        owners[j]=21+j;
        lease[j]=UINT64_C(0x100000001)+j;
        phase(a+j,2,4);
    }
    for (int j=0;j<3;j++) {
        Actor *h=a+4+j;
        if (map==CASK_MORB) actor(4+j,j==0?71:j==1?83:80,11,35,9,barI,barR);
        else actor(4+j,(map==10?40:23)+j,map==10?19:15,map==10?28:20,9,barI,barR);
        h->info[0]=(AI_tdstDsgVarInfo){40,2};
        h->info[1]=(AI_tdstDsgVarInfo){0,5};
        h->info[4]=(AI_tdstDsgVarInfo){12,5};
        if (map==CASK_MORB) INT(h,12)=j==0?7:j==1?0:4;
        h->info[6]=(AI_tdstDsgVarInfo){28,5};
        h->st.ulCustomBits=128;
        INT(h,0)=map==CASK_MORB?10000:fuel[(map==10?0:3)+j];
        phase(h,6,6);
    }
    if (map==CASK_MORB) actor(7,200,20,25,3,flame,flame);
    else actor(7,map==10?43:20,map==10?20:14,map==10?29:19,3,flame,flame);
    actor(8,map==10?37:28,map==10?18:17,map==10?25:22,5,gerbe,gerbe);
    a[7].info[2]=(AI_tdstDsgVarInfo){8,9};
    a[8].info[4]=(AI_tdstDsgVarInfo){24,9};
    phase(a+7,2,1);phase(a+8,2,1);
    if (map==CASK_MORB) {
        a[7].st.ulCustomBits=0x201800;
        a[7].st.ucTransparencyZoneMin=50;a[7].st.ucTransparencyZoneMax=60;
        a[7].mind.p_stReflex=NULL;
        a[7].obj.h_SectInfo=(void *)&shore_sector;
    }
    rule(barR+4,1,r5);rule(barR+5,2,r6);rule(barI+3,3,i4);rule(barR+1,4,r2);
    rule(flame+1,5,fire);rule(gerbe+1,6,spray);rule(gerbe+2,7,spray3);
    rule(barR+2,8,r3);
    rule(barR,11,r1);
    bar=a+4+index; pin=oso_casks+index; player=a+1;
    world.hFirstElementDyn=&bar->so;
}
enum { SEARCH,TAKE,COPY,WRONG_COPY,IGNITE,WRONG_LIST,START,RESUME,DEBIT,IMPACT,EMPTY,
       THROW,THROWN,LOSS,DISMOUNT,ORPHAN_THROW,NOWAIT,STALE,FALL,HIT,NO_SEARCH,DEBIT_EXIT };
static int mode;
static void ordinary_react(SO *so) {
    ++ordinary;
    if (mode==STALE) {
        assert(so==oso_cask_running && oso_cask_step(stand+88)==1);
        assert(oso_cask_step(i29+4)==1 && oso_cask_step(i29+38)==1 &&
               oso_cask_step(i29+71)==1 && oso_cask_step(i29+99)==1);
        assert(!oso_cask_step(i29+31));
    }
}
static int resolve(Node *n,Actor *h) {
    return n->eType==23 && oso_cask_ref(n,n->uParam.p_stEngObjValue)==&h->obj;
}
static void wait_start(Node *n,int reflex) {
    AI_tdstIntelligence *ai=bar->ai+reflex;
    AI_tdstGetSetParam value;
    bar->mind.bDoingIntel=!reflex;
    assert(!oso_cask_step(n));
    g_p_stIntelligence=ai;
    assert(fn_p_stEvalMetaAction(&bar->so,n,&value)==n+2);
    assert(M_GetSetParam_ActionReturnValue(&value)==(C_DefaultMetaActionNotFinished));
}
static void wait_end(Node *n,int reflex) {
    AI_tdstIntelligence *ai=bar->ai+reflex;
    AI_tdstGetSetParam value;
    assert(fn_p_stGetTableAction(ai,fn_ucIsRuleInActionTable(ai,1))==n);
    assert(!oso_cask_step(n));
    g_p_stIntelligence=ai;
    assert(fn_p_stEvalMetaAction(&bar->so,n,&value)==n+2);
    assert(M_GetSetParam_ActionReturnValue(&value)==(C_DefaultMetaActionFinished));
    fn_vUnuseCurrentActionTableEntry(ai);
}
static void copy(void) {
    if (oso_cask_step(m3)) return;
    assert(resolve(m3+1,player));
    SO *p_SuperObjPerso=((tdstEngineObject*)oso_cask_ref(m3+1,&a->obj))->h_StandardGame->h_SuperObject;
    SO *hNewSuperObjPerso=&bar->so;
    SO *hChannelSuperObject=mode==WRONG_COPY ? &a[0].leaf :
        fn_hGetSuperObjectInChannel(M_GetMSHandle(p_SuperObjPerso,3dData)->hArrayOfChannels,
                                    (unsigned short)m3[2].uParam.lValue);
    POS_tdstCompletePosition *hGLobalMovedMatrix=bar->so.hGlobalMatrix;
#define oso_module_copy(child,owner) abort()
#include "copy.inc"
#undef oso_module_copy
    if (mode!=WRONG_COPY)
        assert(!memcmp(&bar->pose.stTranslationVector,&player->module.stTranslationVector,sizeof(MTH3D_tdstVector)));
}
static void unseen(SO *so) {
    MS_tdxHandleToStandardGame st=oso_std(so);
    unsigned long bits=st->ulCustomBits;
    assert(!oso_sector_controller_due(so)); /* not this turn's stamp */
    st->ulLastTrame=GAM_g_ulEngineTrameNumber;
    if (player==a) {assert(!oso_sector_controller_due(so));return;}
    assert(oso_sector_controller_due(so));
    phase(a+7,1,1);assert(oso_sector_controller_due(so));phase(a+7,2,1);
    paused=1;assert(!oso_sector_controller_due(so));paused=0;
    hidden=1;assert(!oso_sector_controller_due(so));hidden=0;
    terminal=1;assert(!oso_sector_controller_due(so));terminal=0;
    staged=&player->so;assert(!oso_sector_controller_due(so));staged=NULL;
    carrier_sector=&native;assert(!oso_sector_controller_due(so));carrier_sector=&shore_sector;
    st->ulCustomBits|=GAM_C_CustBitNoAI;assert(!oso_sector_controller_due(so));
    st->ulCustomBits=bits;
    st->ucMiscFlags|=GAM_C_TooFar;assert(!oso_sector_controller_due(so));st->ucMiscFlags=14;
    owners[touch]++;assert(!oso_sector_controller_due(so));owners[touch]--;
    lease[touch]+=UINT64_C(0x100000000);assert(!oso_sector_controller_due(so));
    lease[touch]-=UINT64_C(0x100000000);
    a[7].pose.stTranslationVector.xX=st->ucTransparencyZoneMin;assert(!oso_sector_controller_due(so));
    a[7].pose.stTranslationVector.xX=0;assert(oso_sector_controller_due(so));
    if (pin->id!=71) {
        st->ulCustomBits^=GAM_C_CustBitUsesTransparencyZone;
        assert(!oso_sector_controller_due(so));
        st->ulCustomBits=bits;
        ++st->ucTransparencyZoneMax;assert(!oso_sector_controller_due(so));--st->ucTransparencyZoneMax;
        bar->pose.stTranslationVector.xX=1.8f;assert(!oso_sector_controller_due(so));
        bar->pose.stTranslationVector.xX=0;
        ++st->otObjectModelType;assert(!oso_sector_controller_due(so));--st->otObjectModelType;
        assert(oso_sector_controller_due(so));
    }
}
static void oso_observe_reaction(SO *so,int seat) {
    long result;
    ++turns;
    assert(so==oso_cask_running);
    switch(mode) {
    case SEARCH:
        assert(!oso_cask_step(r5) && oso_cask_turn->recipient==&player->obj && resolve(r5+4,player));
        break;
    case NO_SEARCH:
        assert(oso_cask_step(r5)<0 && !oso_cask_turn->recipient);break;
    case FALL:
        assert(oso_cask_contact(m4+11,so,&a[0].so,1,2,&result) && result);
        assert(!oso_cask_step(m4+12) && resolve(m4+14,player));
        player->buf[500]=1;
        assert(!oso_cask_step(m4+17) && resolve(m4+19,player));
        LINK(player,260)=so;break;
    case TAKE:
        assert(oso_cask_contact(m5+11,so,&a[0].so,1,1,&result));
        if (!result) {assert(oso_cask_step(m5+28)==1);break;}
        assert(resolve(m5+13,player) && !oso_cask_step(m5+17) && resolve(m5+19,player));
        player->buf[500]=2;
        assert(!oso_cask_step(m5+22) && resolve(m5+24,player));
        LINK(player,260)=so;
        break;
    case COPY:case WRONG_COPY: copy(); break;
    case IGNITE:case WRONG_LIST:
        assert(oso_cask_turn->barrel==pin);
        if ((a[7].st.ulCustomBits&GAM_C_CustBitOutOfVisibility) && mode==IGNITE) unseen(so);
        assert(!oso_cask_step(fire) && resolve(fire+3,player) && resolve(fire+10,player));
        LINK(a+7,8)=mode==WRONG_LIST?&a[8].so:&bar->so;
        ultra=LINK(a+7,8);
        if (mode==WRONG_LIST) {
            assert(oso_cask_step(fire+33)==1 && oso_cask_step(fire+38)==1 &&
                   oso_cask_step(fire+47)==1 && !oso_cask_step(fire+53));
            /* Defense at the store if the recipient changed after dispatch. */
            assert(fn_p_stCollideCommunicationProc(so,fire+36)==fire+38);
            assert(!a[8].coll.stColliderInfo.ucColliderPriority && !pin->lit); break;
        }
        assert(!oso_cask_collider(&a[8].so,bar->obj.h_CollSet,232,20,fire+38));
        assert(!oso_cask_collider(&bar->so,bar->obj.h_CollSet,232,10,fire+38));
        fn_vCollSetSetColliderPriority(&bar->coll,21);
        assert(fn_p_stCollideCommunicationProc(so,fire+36)==fire+38 && !oso_cask_turn->fields);
        fn_vCollSetSetColliderPriority(&bar->coll,0);
        veto=1;
        assert(fn_p_stCollideCommunicationProc(so,fire+36)==fire+38 && !oso_cask_turn->fields);
        veto=0;
        assert(fn_p_stCollideCommunicationProc(so,fire+36)==fire+38);
        assert(fn_p_stCollideCommunicationProc(so,fire+41)==fire+47 && !pin->lit);
        assert(fn_p_stCollideCommunicationProc(so,fire+50)==fire+53 && pin->lit);
        assert(bar->coll.stColliderInfo.ucColliderType==3 &&
               bar->coll.stColliderInfo.a_stColliderVectors[0].xZ==10 &&
               bar->coll.stColliderInfo.a_xColliderReals[0]==3);break;
    case START:
        copy();
        if (oso_cask_step(i4+16)) break;
        assert(resolve(i4+104,player));wait_start(i4+112,0);break;
    case RESUME:case LOSS:case NOWAIT:
        if (mode==NOWAIT) {
            copy();
            assert(!oso_cask_step(i4+16) && !oso_cask_step(i4+118) && !pin->wait);
        } else wait_end(i4+112,0);
        if (mode==LOSS) {owners[touch]++;assert(oso_cask_step(i4+121)<0);break;}
        if (player!=a && player->channels[14].hSupObject==&a->leaf) {assert(oso_cask_step(i4+121)<0);break;}
        assert(!oso_cask_step(i4+121) && resolve(i4+122,player));
        fn_ucChangeComportIntell(player->ai+1,i4[123].uParam.pComport);
        assert(!oso_cask_step(i4+124) && resolve(i4+125,player));
        fn_ucChangeComportIntell(player->ai,i4[126].uParam.pComport);
        assert(resolve(i4+128,player) && resolve(i4+133,player));
        INT(bar,28)=INT(bar,0);
        assert(!oso_cask_step(i4+141));phase(bar,3,3);
        player->buf[519]=19;
        break;
    case DEBIT:case DEBIT_EXIT:
        assert(oso_cask_turn->barrel==pin && seat==pin->seat);
        assert(!oso_cask_step(spray) && resolve(spray+3,player) && resolve(spray+144,player));
        LINK(a+8,24)=&a[1].so;
        assert(oso_cask_step(spray+155)<0);
        LINK(a+8,24)=LINK(player,260);
        assert(!oso_cask_step(spray+155));
        INT(bar,28)-=800;
        if (mode==DEBIT_EXIT) phase(a+8,3,1);
        break;
    case HIT:
        assert(oso_cask_turn->barrel==pin && seat==pin->seat);
        assert(!oso_cask_step(spray3) && resolve(spray3+2,player) && resolve(spray3+6,player) &&
            resolve(spray3+11,player) && resolve(spray3+17,player));break;
    case IMPACT:
        assert(!oso_cask_step(r3) && resolve(r3+12,player) && resolve(r3+24,player));
        assert(resolve(r3+49,player) && resolve(r3+55,player));
        ultra=((tdstEngineObject*)oso_cask_ref(r3+24,&a->obj))->h_StandardGame->h_SuperObject;
        assert(fn_p_stCollideCommunicationProc(so,r3+26)==r3+28);
        assert(fn_p_stCollideCommunicationProc(so,r3+51)==r3+54);
        assert(fn_p_stCollideCommunicationProc(so,r3+57)==r3+60);
        assert((player==a || !a->coll.stColliderInfo.ucColliderPriority) &&
               player->coll.stColliderInfo.ucColliderPriority==10 &&
               player->coll.stColliderInfo.a_xColliderReals[0]==3);
        store(&bar->obj);break;
    case EMPTY:
        copy();
        assert(!oso_cask_step(i3+20) && resolve(i3+21,player));
        assert(!oso_cask_step(m2+43) && resolve(m2+44,player));
        phase(player,10,2);
        assert(!oso_cask_step(m2+46) && resolve(m2+47,player));
        assert(!oso_cask_step(m6+61));store(&bar->obj);break;
    case THROW:
        bar->mind.bDoingIntel=0;
        assert(!oso_cask_step(r2) && resolve(r2+12,player) && resolve(r2+45,player) && resolve(r2+52,player));
        wait_start(r2+103,1);break;
    case ORPHAN_THROW:
        bar->mind.bDoingIntel=0;
        assert(!oso_cask_turn->recipient && oso_cask_step(r2+10)==1 && oso_cask_step(r2+40)==34);
        wait_start(r2+103,1);break;
    case THROWN:wait_end(r2+103,1);phase(bar,2,1);break;
    case DISMOUNT:assert(oso_cask_step(i3+20)==1);store(&bar->obj);break;
    }
}
static void turn(int tag) {
    int before=turns;
    tested=0;
    mode=tag;
    oso_cask_react(tag==IGNITE || tag==WRONG_LIST ? &a[7].so :
                   tag==DEBIT || tag==DEBIT_EXIT || tag==HIT ? &a[8].so : &bar->so);
    assert(!oso_cask_running && !oso_cask_turn);
    if (tag==SEARCH || tag==NO_SEARCH || tag==IGNITE || tag==DEBIT || tag==DEBIT_EXIT)
        assert(turns==before+1);
}
static void take(void) {
    turn(TAKE);assert(pin->phase==CASK_REQUEST && pin->hero==&player->so);
    player->buf[500]=0;phase(player,29,13);bar->st.ulCustomBits=0;phase(bar,4,2);
}
static void launch(void) {
    take();turn(COPY);turn(IGNITE);turn(START);
    assert(pin->phase==CASK_TURN && pin->wait==i4+112);
    GAM_g_ulEngineTrameNumber++;engine.stEngineTimer.ulCurrentTimerCount++;
}
static void place(Actor *h,float x,float y,float z) {
    h->pose.stTranslationVector=(MTH3D_tdstVector){x,y,z};
}

/* First drop, before any #26 reset. Drive R5 and R6 independently so an
 * already awake barrel also covers P1 leaving between the two callbacks. */
static void first_drop(void) {
    setup(30,0);roster=3;phase(bar,6,5);
    player=a;turn(SEARCH);
    phase(bar,6,6);roster=2;player=a+1;
    turn(TAKE);assert(tested==2 && pin->seat==2 && !LINK(a,260) && !a->buf[500]);
    roster=3;lease[1]++;oso_cask_tick();
    assert(!pin->seat && !stores && !oso_modules[1].id && !oso_barrel_returned);

    for (int j=1;j<4;j++) {
        setup(30,0);
        roster=1<<j;player=a+j;touch=j;
        place(bar,-15.88965f,-39.69608f,18.52295f);
        place(player,-15.88965f,-38.69608f,17.823f);
        place(a,-15.88965f,-39.69608f,17.823f); /* unclaimed template */
        assert(oso_skip_character_collision(&bar->so,&a->so));
        phase(bar,6,5);
        entry=1;turn(NO_SEARCH);
        entry=0;turn(SEARCH);
        assert(!pin->seat && !LINK(player,260) && !player->buf[500]);
        phase(bar,6,6);
        entry=1;turn(TAKE);assert(!tested && !pin->seat);
        entry=0;phase(player,37,4);turn(TAKE);assert(!tested && !pin->seat);
        phase(player,2,4);
        fresh=roster;turn(TAKE);assert(!tested && !pin->seat);
        fresh=0;oso_life.dead=roster;turn(TAKE);assert(!tested && !pin->seat);
        oso_life.dead=0;staged=&player->so;turn(TAKE);assert(!tested && !pin->seat);
        staged=NULL;touch=0;turn(TAKE);
        assert(tested==roster && !pin->seat && !LINK(player,260) && !player->buf[500]);
        touch=j;turn(TAKE);
        assert(pin->phase==CASK_REQUEST && pin->seat==j+1 && pin->lease==lease[j] &&
               player->buf[500]==2 && LINK(player,260)==&bar->so && !oso_modules[j].id);
        roster|=1; /* returning P1 cannot adopt a pending guest request */
        player->buf[500]=0;phase(player,29,13);bar->st.ulCustomBits=0;phase(bar,4,2);
        turn(COPY);
        assert(pin->phase==CASK_HELD && oso_world_interaction(&bar->so,0)==16*(j+1));
        assert(!LINK(a,260) && !a->buf[500] && !oso_modules[0].id && !oso_barrel_returned);
        lease[j]+=UINT64_C(0x100000000);oso_cask_tick();
        assert(stores==1 && !pin->seat && !oso_modules[j].id && !oso_barrel_returned);
        assert(oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED && !oso_barrel_returned);
        oso_barrel_edge(&bar->so,23,1,2,5);
        assert(!oso_barrel_returned);
        oso_barrel_edge(&bar->so,23,0,4,7);
        assert(oso_barrel_returned);
    }
    setup(30,0);roster=3;phase(bar,6,5);
    place(a,0,0,3);place(a+1,0,1,0);
    turn(SEARCH); /* only the guest is strictly inside R5 */
    phase(bar,6,6);
    place(a,0,0,2);turn(TAKE);assert(tested==1 && !pin->seat);
    place(a,0,0,4);take();assert(tested==3 && pin->seat==2);
    setup(30,0);roster=2;phase(bar,2,1);turn(TAKE);
    assert(!tested && !pin->seat); /* R1 is not a first ground approach */
    setup(30,0);roster=2;phase(bar,6,5);
    oso_carry_status(&oso_carried,23,1);
    turn(NO_SEARCH); /* a previous hold needs a real dispenser reset */
    phase(bar,6,6);turn(TAKE);assert(!tested && !pin->seat);
    setup(30,0);roster=3;oso_new_deaths=1;
    phase(bar,6,5);turn(SEARCH);phase(bar,6,6);take();assert(tested==2 && pin->seat==2);
    puts("PASS Cask_30 #23 first drop: sparse P2-P4, entry, range, ZDE, request, rejoin, copy, lease and reset");
}

/* The returned #23 miss: both seats live, only P2 within the PC threshold.
 * The scripted entry remains P1-only. No contact is inferred from R5. */
static void approach(void) {
    setup(30,0);
    roster=3;
    phase(bar,6,5);
    place(bar,-13.3035f,-39.9228f,18.4234f);
    place(a,-16.6293f,-37.0309f,17.8234f);
    place(a+1,-12.9288f,-38.1868f,17.8230f);
    assert(fn_xExtendedDistanceBetweenPerso(&bar->so,&a[1].so,0)==0);
    assert(fn_xExtendedDistanceBetweenPerso(&bar->so,&a[0].so,C_DISTANCE_XYZ)>r5[5].uParam.xValue);
    assert(fn_xExtendedDistanceBetweenPerso(&bar->so,&a[1].so,C_DISTANCE_XYZ)<r5[5].uParam.xValue);
    entry=1;player=a;turn(SEARCH);
    roster=2;turn(NO_SEARCH);
    entry=0;
    oso_barrel_edge(&bar->so,23,1,1,5);
    assert(!oso_barrel_returned);
    oso_barrel_edge(&bar->so,23,0,2,7);
    assert(oso_barrel_returned);
    player=a+1;turn(SEARCH);
    roster=3;turn(SEARCH);
    assert(!pin->seat && !LINK(player,260) && !player->buf[500]);
    place(bar,0,0,0);
    place(a,0,0,4);place(a+1,0,2,0);
    turn(SEARCH); /* XY alone would select P1. */
    place(a,2,0,0);player=a;turn(SEARCH); /* equal */
    place(a,0,0,4);
    staged=&a[1].so;turn(SEARCH);
    roster=2;turn(NO_SEARCH);
    phase(bar,6,6);
    player=a+1;
    turn(TAKE);assert(!tested && !pin->seat && !LINK(player,260) && !player->buf[500]);
    staged=NULL;
    oso_life.dead=2;turn(TAKE);assert(!tested && !pin->seat);
    oso_life.dead=0;oso_new_deaths=2;turn(TAKE);assert(!tested && !pin->seat);
    oso_new_deaths=0;fresh=2;turn(TAKE);assert(!tested && !pin->seat);
    fresh=0;oso_modules[1]=(OsoModuleHold){GAM_g_ulEngineTrameNumber-1,24,lease[1]};
    turn(TAKE);assert(!tested && !pin->seat);
    GAM_g_ulEngineTrameNumber++;
    touch=0;turn(TAKE);assert(tested==2 && !pin->seat); /* eligible, but ZDE miss */
    touch=1;take();assert(tested==2 && pin->seat==2 && !LINK(a,260) && !a->buf[500]);
}

static OsoCask *flame_pick(void) { return oso_cask_controller(&a[7].so,0); }
static OsoCask *spray_pick(void) { return oso_cask_controller(&a[8].so,1); }

/* Create BOTH records via R6/M5 and M3. The second carrier is deliberately
 * farther from the flame than the first, but its barrel is closer. */
static void controllers(int map) {
    OsoCask *first=oso_casks,*last=oso_casks+2;
    Actor *p2=a+1,*p4=a+3,*left=a+4,*right=a+6;
    setup(map,0);
    oso_barrel_returned=1;
    place(a+7,2,1,3);
    place(p2,2,1,3);place(p4,4,1,3);
    p2->module.stTranslationVector=(MTH3D_tdstVector){2,1,4};
    p4->module.stTranslationVector=(MTH3D_tdstVector){2,2,3};
    take();turn(COPY);
    player=p4;touch=3;bar=right;pin=last;
    take();turn(COPY);
    assert(first->seat==2 && last->seat==4 && !spray_pick());
    assert(flame_pick()==first); /* equal; earlier wrapper */
    player=p2;touch=1;bar=left;pin=first;
    p2->module.stTranslationVector.xZ=4.5f;turn(COPY);
    player=p4;touch=3;bar=right;pin=last;
    assert(flame_pick()==last); /* XYZ, not XY or the rider */
    right->so.hGlobalMatrix=NULL;assert(flame_pick()==first);
    right->so.hGlobalMatrix=&right->pose;
    right->st.ulCustomBits=128;assert(flame_pick()==first);
    right->st.ulCustomBits=0;
    last->copy-=2;assert(flame_pick()==first);
    last->copy++;assert(flame_pick()==last);
    last->copy++;
    LINK(p4,260)=&left->so;assert(flame_pick()==first);
    LINK(p4,260)=&right->so;
    lease[3]+=UINT64_C(0x100000000);assert(flame_pick()==first);
    lease[3]-=UINT64_C(0x100000000);
    right->st.ucMiscFlags=2;assert(flame_pick()==first);
    right->st.ucMiscFlags=14;
    turn(IGNITE);
    assert(last->lit && !first->lit && !left->coll.stColliderInfo.ucColliderPriority);
    turn(NOWAIT);
    assert(last->phase==CASK_FLIGHT && flame_pick()==first && spray_pick()==last);
    player=p2;touch=1;bar=left;pin=first;
    turn(IGNITE);turn(NOWAIT);
    assert(first->phase==CASK_FLIGHT && !flame_pick() && !oso_cask_spray);

    /* A spray ranks riders, not their barrel copies, then stays on its
     * chosen flight until ineligible. A stale I3 hit cannot transfer. */
    place(a+8,2,1,4.5f);
    place(p2,2,1,5.5f);place(p4,3,1,4.5f);
    assert(spray_pick()==first);
    place(p2,2,1,6.5f);
    assert(spray_pick()==last);
    p4->buf[519]=0;assert(spray_pick()==first);p4->buf[519]=19;
    phase(p4,20,4);assert(spray_pick()==first);phase(p4,20,11);
    phase(right,3,2);assert(spray_pick()==first);phase(right,3,3);
    oso_life.dead=8;assert(spray_pick()==first);oso_life.dead=0;
    player=p4;touch=3;bar=right;pin=last;
    turn(DEBIT);
    assert(oso_cask_spray==last && INT(right,28)==INT(right,0)-800 && INT(left,28)==INT(left,0));
    place(p2,2,1,4.5f);
    assert(spray_pick()==last);
    turn(DEBIT_EXIT);
    assert(INT(right,28)==INT(right,0)-1600 && INT(left,28)==INT(left,0));
    assert(oso_cask_spray_exit);
    int before=turns;
    turn(HIT);assert(turns==before+1);
    right->st.ulCustomBits=128;
    assert(spray_pick()==first);
    turn(HIT);assert(turns==before+1 && oso_cask_spray==last);
    phase(a+8,2,1);
    player=p2;touch=1;bar=left;pin=first;
    turn(DEBIT);
    assert(oso_cask_spray==first && INT(left,28)==INT(left,0)-800);
    oso_cask_forget(NULL);turn(IMPACT);
    assert(!stores && !first->seat && !last->seat && !oso_cask_spray);
}

/* Morb_10 #71 is not a Cask_30 opening or a generic fixed take. Drive
 * the same no-waypoint branch seen at 8453 and keep the main SO fixed. */
static void shore(void) {
    setup(CASK_MORB,0);
    assert(oso_puzzle_kind("Morb_10",71,"tonneau_boum","BNT_TonneauFuse")==OSO_PUZZLE_BARREL);
    assert(!oso_cask_id("Morb_20",71) && !oso_cask_id("Water_10",33) &&
           !oso_fixed_barrel("Morb_10:71:tonneau_boum:BNT_TonneauFuse",1));
    assert(oso_puzzle_kind("Water_10",33,"tonneau_boum","BNT_TonneauFuse")==OSO_PUZZLE_BARREL);
    a[5].st.otObjectPersonalType=85; /* #86 and #80 have separate route flames. */
    oso_cask_react(&a[5].so);oso_cask_react(&a[6].so);
    a[7].st.otObjectPersonalType=29;oso_cask_react(&a[7].so);
    oso_cask_react(&a[8].so); /* Cask_30 spray tuple in the wrong map */
    assert(ordinary==4 && !turns);
    guest=2;turn(TAKE);assert(!turns && !pin->seat);
    guest=0;INT(bar,0)++;turn(TAKE);assert(!turns);
    INT(bar,0)--;bar->st.eInitFlagWhenDeadOrTaken=OI_WhenPlayerIsDead;
    turn(TAKE);assert(!turns);

    for (int j=0;j<4;j++) {
        setup(CASK_MORB,0);
        player=a+j;touch=j;
        phase(bar,6,5);
        place(bar,-13577.4f,4857.68f,13325.9f);
        place(player,-13578.8f,4857.68f,13324.8f);
        turn(SEARCH);assert(!pin->seat && !LINK(player,260));
        phase(bar,6,6);
        phase(player,37,4);turn(TAKE);assert(!pin->seat);
        phase(player,2,4);
        if (j) {
            staged=&player->so;turn(TAKE);assert(!pin->seat && !(tested&(1u<<j)));
            staged=NULL;
        }
        take();turn(COPY);
        assert(pin->owner==owners[j] && pin->lease==lease[j] && pin->id==71);
        assert(oso_world_interaction(&bar->so,0)==16*(j+1));
        phase(player,30,13);
        assert(!!oso_cask_template_busy()==!j);
        place(a+7,0,0,0);place(player,0,0,0);
        turn(WRONG_LIST);turn(START);assert(pin->phase==CASK_HELD);
        ++GAM_g_ulEngineTrameNumber;
        turn(IGNITE);turn(NOWAIT);
        assert(!oso_sector_controller_due(&a[7].so));
        assert(pin->phase==CASK_FLIGHT && !pin->wait && INT(bar,28)==10000);
        ++GAM_g_ulEngineTrameNumber;
        turn(COPY);assert(oso_world_interaction(&bar->so,0)==16*(j+1));
        assert(engine.g_hMainActor==&a->so && (!j || (!LINK(a,260) && !a->buf[500] &&
               oso_barrel_rule(a->ai)==2 && oso_barrel_rule(a->ai+1)==4)));
        if (j==2) turn(EMPTY);
        else if (j==3) {owners[j]++;oso_cask_tick();}
        else turn(IMPACT);
        assert(!pin->seat && stores==1 && oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
    }

    for (int j=0;j<6;j++) {
        setup(CASK_MORB,0);
        take();turn(COPY);
        switch(j) {
        case 0: lease[1]+=UINT64_C(0x100000000);break;
        case 1: owners[1]++;break;
        case 2: LINK(player,260)=&a[5].so;break;
        case 3: oso_cask_forget(&player->so);break;
        case 4: oso_life.dead=2;break;
        case 5: fresh=2;break;
        }
        assert(!flame_pick());
        int before=turns;
        oso_cask_react(&a[7].so);
        assert(turns==before && !pin->lit);
        oso_cask_tick();
        assert(!pin->seat && !oso_modules[1].id && stores==1 && !LINK(a,260));
    }
    setup(CASK_MORB,0);launch();turn(LOSS);
    assert(!pin->seat && stores==1 && oso_barrel_rule(player->ai)==29);
    puts("PASS x86 Morb_10: #71/#200 P1-P4, R5/M5, vetoes, I30, no-waypoint I3/R3, owner/lease loss");
}

/* P3's ordinary throw ends in I2/R1. P2 accepts the falling catch
 * between keg turns. Supply the verified hero I29 write, not a copy. */
static void falling_take(int map,int index) {
    setup(map,index);
    oso_barrel_returned=1;
    player=a+2;touch=2;
    take();turn(COPY);
    assert(oso_world_interaction(&bar->so,0)==48);
    bar->st.ulCustomBits|=GAM_C_CustBitCollectable;
    LINK(player,260)=NULL;
    turn(THROW);engine.stEngineTimer.ulCurrentTimerCount++;
    turn(THROWN);
    assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2 && oso_barrel_rule(bar->ai+1)==1);
    ++GAM_g_ulEngineTrameNumber;
    player=a+1;touch=1;
    phase(player,37,4);turn(FALL);
    assert(pin->phase==CASK_REQUEST && pin->seat==2 && pin->request==1 && LINK(player,260)==&bar->so);
    player->buf[500]=0;phase(player,29,13);
    bar->st.ulCustomBits&=~GAM_C_CustBitCollectable;
    assert(!oso_modules[1].id && oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
}

static void catch_loss(void) {
    for (int j=0;j<6;j++) {
        falling_take(j<3?10:30,j%3);
        switch(j) {
        case 0:oso_life.dead=2;break;
        case 1:roster=13;oso_cask_forget(&player->so);break;
        case 2:lease[1]+=UINT64_C(0x100000000);break;
        case 3:oso_cask_forget(&player->so);break; /* same address, owner and lease */
        case 4:owners[1]++;break;
        case 5:player->st.ucHitPoints=0;
            world.hFirstElementDyn=NULL;idle.hFirstElementDyn=&bar->so;
            bar->so.hFatherDyn=&idle;bar->st.ucMiscFlags=10;break;
        }
        oso_cask_tick();
        roster=15;oso_cask_tick();
        assert(!pin->seat && stores==(j==5?0:1) && !(bar->st.ucMiscFlags&7));
        assert(!LINK(a,260) && !oso_modules[1].id &&
               oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
    }
    /* A live catch proceeds to the first actual copy. A request
     * that never cleared bit 8 leaves the native projectile alone. */
    falling_take(10,1);oso_cask_tick();
    assert(pin->seat==2 && !stores);
    phase(bar,4,2);turn(COPY);
    assert(pin->phase==CASK_HELD && oso_world_interaction(&bar->so,0)==32);
    setup(30,1);phase(bar,2,1);phase(player,37,4);turn(FALL);
    assert(pin->seat==2);
    roster=13;oso_cask_tick();
    assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2 && (bar->st.ucMiscFlags&7)==6);
    puts("PASS Cask I2/R1 catch: P3 throw to P2, live copy, death, disconnect, lease, reuse, owner, culled HP, contact only");
}

static void tomb_catch(void) {
    for (int j=0;j<6;j++) {
        falling_take(CASK_MORB,j%2);
        if (j<2) oso_cask_forget(&player->so);
        else if (j<4) lease[1]+=UINT64_C(0x100000000);
        else {
            oso_life.dead=2;
            world.hFirstElementDyn=NULL;idle.hFirstElementDyn=&bar->so;
            bar->so.hFatherDyn=&idle;bar->st.ucMiscFlags=10;
        }
        oso_cask_tick();oso_cask_tick();
        assert(!pin->seat && !(bar->st.ucMiscFlags&7) && stores==(j<4));
        assert(!oso_modules[1].id && !LINK(a,260) &&
               oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
    }
    /* With no I29 bit clear, losing contact must not store a live projectile. */
    setup(CASK_MORB,1);phase(bar,2,1);phase(player,37,4);turn(FALL);
    assert(pin->seat==2);roster=13;oso_cask_tick();
    assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2);
    puts("PASS Tomb #71/#83 accepted falling catch loss, dormant cleanup, unaccepted projectile");
}

static void tomb_exit(void) {
    setup(CASK_MORB,1);
    assert(oso_local_puzzle(&bar->so)==OSO_PUZZLE_BARREL);
    assert(!oso_cask_id("Morb_20",83) && !oso_cask_id("Morb_10",80) && !oso_cask_id("Morb_10",86));
    guest=4;turn(TAKE);assert(!turns && !pin->seat);
    guest=0;INT(bar,12)=4;turn(TAKE);assert(!turns);INT(bar,12)=0;
    bar->st.eInitFlagWhenDeadOrTaken=OI_WhenPlayerIsDead;turn(TAKE);assert(!turns);
    for (int j=0;j<4;j++) {
        setup(CASK_MORB,1);touch=j;player=a+j;
        phase(bar,6,5);
        place(bar,-13185.45f,4863.51f,13308.87f);
        place(player,-13184.45f,4863.51f,13308.87f);
        turn(SEARCH);assert(!pin->seat);
        phase(bar,6,6);
        touch=8;turn(TAKE);assert(!pin->seat && !LINK(player,260));
        touch=j;take();turn(COPY);
        assert(pin->id==83 && pin->seat==j+1 && !flame_pick());
        assert(oso_world_interaction(&bar->so,0)==16*(j+1));
        assert(!j || (!LINK(a,260) && !a->buf[500]));
        bar->st.ulCustomBits|=GAM_C_CustBitCollectable;
        LINK(player,260)=NULL;
        if (j&1) turn(THROW);
        oso_cask_forget(&player->so);owners[j]+=100;
        if (!(j&1)) turn(ORPHAN_THROW);
        assert(pin->phase==CASK_THROW && !oso_cask_owner(pin));
        engine.stEngineTimer.ulCurrentTimerCount++;
        turn(THROWN);
        assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2 &&
               oso_barrel_rule(bar->ai+1)==1 && oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
    }
    /* A lost exit hold cannot retire the shore hold or claim #200.
     * Simulate the generator's verified I7 -> I5 -> I6 reset at the same SO. */
    setup(CASK_MORB,0);take();turn(COPY);
    bar=a+5;pin=oso_casks+1;player=a+3;touch=3;take();turn(COPY);
    place(a+7,4,0,0);
    assert(flame_pick()==oso_casks && oso_modules[1].id==71 && oso_modules[3].id==83);
    lease[3]+=UINT64_C(0x100000000);oso_cask_tick();
    assert(stores==1 && !pin->seat && !oso_modules[3].id && oso_modules[1].id==71);
    assert(oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
    reuse(&bar->obj);idle.hFirstElementDyn=NULL;world.hFirstElementDyn=&bar->so;
    phase(bar,7,5);bar->st.ulCustomBits=128;phase(bar,5,5);phase(bar,6,6);
    player=a+2;touch=2;take();turn(COPY);
    assert(pin->seat==3 && oso_world_interaction(&bar->so,0)==48);
    a[3].buf[500]=2;mode=STALE;oso_cask_react(&a[3].so);
    assert(pin->seat==3 && !bar->st.ulCustomBits && stores==1);
    puts("PASS Tomb #83 P1-P4 approach/contact/copy, orphan throw, shore isolation, lease loss and retake");
}

static void tomb_guest(void) {
    OsoEntity e={83,"tonneau_boum","BNT_TonneauFuse",8,128};
    setup(CASK_MORB,1);guest=4;epoch=7;
    bar->obj.h_SectInfo=(void *)&shore_sector;
    world.hGlobalMatrix=&identity;
    bar->so.hLocalMatrix=&bar->pose;
    oso_sync_puzzle(&e,400,0);
    epoch=0;oso_sync_puzzle(&e,401,0);epoch=8;
    e.flags=8|GAM_C_Always;oso_sync_puzzle(&e,401,0);
    e.flags=10;oso_sync_puzzle(&e,401,0);
    assert(!stores && bar->st.ucMiscFlags==14);
    e.flags=8;oso_sync_puzzle(&e,401,0);world.hFirstElementDyn=NULL;
    assert(stores==1 && bar->st.ucMiscFlags==8);
    e.flags=14;e.interaction=48;oso_sync_puzzle(&e,401,0);
    assert(bar->st.ucMiscFlags==14 && !pin->seat);
    puts("PASS Tomb guest #83 storage, culling, epoch, stale tick, pool rejection and new hold");
}

static void entrance(int tomb) {
    for (int culled=0;culled<2;culled++) {
        OsoEntity wood={30,"porte_bois","CEB_porte_bois",11},metal={31,"sparadrap_metal","STN_sparadrap_m",11};
        Actor *door=a+7,*panel=a+8;
        setup(tomb?CASK_MORB:10,tomb?1:2);
        if (tomb) {wood.id=81;metal.id=82;}
        guest=3;epoch=7;kills=0;
        world.hFirstElementDyn=NULL;
        for (int j=0;j<2;j++) {
            Actor *h=door+j;
            SO *root=culled?&idle:&world;
            actor(7+j,wood.id+j,(tomb?27:14)+j,(tomb?39:20)+j,1,gerbe,gerbe);
            h->st.eInitFlagWhenDeadOrTaken=tomb?OI_WhenPlayerIsDead:OI_WhenMapJustLoaded;
            h->st.ucMiscFlags=culled?10:14;
            h->obj.h_SectInfo=(void *)&shore_sector;
            h->so.hFatherDyn=root;h->so.hNextBrotherDyn=root->hFirstElementDyn;
            root->hFirstElementDyn=&h->so;
        }
        assert(!oso_replicated_family(wood.family) && !oso_replicated_family(metal.family));
        oso_sync_puzzle(&wood,400,0);
        epoch=0;oso_sync_puzzle(&wood,401,0);epoch=8;
        wood.flags=10;oso_sync_puzzle(&wood,401,0);
        wood.flags=11|GAM_C_Always;oso_sync_puzzle(&wood,401,0);
        wood.flags=11;wood.interaction=128;oso_sync_puzzle(&wood,401,0);wood.interaction=0;
        ++wood.id;oso_sync_puzzle(&wood,401,0);--wood.id;
        door->st.eInitFlagWhenDeadOrTaken=tomb?OI_WhenMapJustLoaded:OI_WhenPlayerIsDead;
        oso_sync_puzzle(&wood,401,0);
        door->st.eInitFlagWhenDeadOrTaken=tomb?OI_WhenPlayerIsDead:OI_WhenMapJustLoaded;
        ++door->st.otObjectModelType;oso_sync_puzzle(&wood,401,0);--door->st.otObjectModelType;
        strcpy(engine.szLevelName,"Cask_30");oso_sync_puzzle(&wood,401,0);
        strcpy(engine.szLevelName,tomb?"Morb_10":"Cask_10");
        assert(!kills);
        /* Even an explicit row must wait for a complete WORLD. Each
         * actor then retires independently of the missing sibling. */
        oso_sync_puzzle(culled?&metal:&wood,401,1);
        assert(!kills);
        oso_sync_puzzle(culled?&metal:&wood,401,0);
        assert(kills==1 && (culled?panel:door)->st.ucMiscFlags==11);
        assert((culled?door:panel)->st.ucMiscFlags==(culled?10:14));
        oso_sync_puzzle(&wood,401,0);oso_sync_puzzle(&metal,401,0);
        assert(kills==2 && panel->st.ucMiscFlags==11 && door->st.ucMiscFlags==11);
    }
    printf("PASS %s: independent active and culled WORLD kills, guards, duplicate delivery\n",
           tomb?"Tomb #81/#82":"Cask_10 entrance");
}

static void released(void) {
    for (int j=0;j<6;j++) {
        setup(j<3?10:30,j%3);
        oso_barrel_returned=1;
        take();turn(COPY);
        bar->st.ulCustomBits|=GAM_C_CustBitCollectable;
        LINK(player,260)=NULL;
        if (j&1) turn(THROW);
        oso_cask_forget(&player->so);
        roster=13;oso_cask_tick();roster=15;
        if (j%3==1) owners[1]+=10;
        if (j%3==2) lease[1]+=UINT64_C(0x100000000);
        phase(player,2,4);
        if (!(j&1)) turn(ORPHAN_THROW);
        assert(pin->phase==CASK_THROW && !oso_cask_owner(pin) && !oso_modules[1].id);
        assert(oso_world_interaction(&bar->so,0)==OSO_RELEASED_FIXED);
        /* A warm occupant can take a different keg during the R2 wait. */
        Actor *old=bar;OsoCask *prior=pin;
        bar=a+4+(j+1)%3;pin=oso_casks+(j+1)%3;
        take();turn(COPY);
        assert(pin->phase==CASK_HELD && oso_modules[1].id==pin->id);
        bar=old;pin=prior;
        engine.stEngineTimer.ulCurrentTimerCount++;
        turn(THROWN);
        assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2 && oso_barrel_rule(bar->ai+1)==1);
        assert(LINK(player,260)!=&bar->so && oso_world_interaction(LINK(player,260),0)==32);
    }
    puts("PASS six Cask releases: departure before/inside R2 wait, warm reuse, owner/lease change, new hold");
}

static void unseen_casks(void) {
    for (int j=0;j<6;j++) {
        setup(j<3?10:30,j%3);
        oso_barrel_returned=1;
        touch=1+j%3;player=a+touch;
        player->module.stTranslationVector.xX=0;
        take();turn(COPY);
        Actor *f=a+7;
        f->st.otObjectPersonalType+=j%3;
        f->st.ulCustomBits=j>=3?0x1800:j==2?0x6c1800:0x201800;
        f->st.ucTransparencyZoneMin=j==2?40:70;
        f->st.ucTransparencyZoneMax=f->st.ucTransparencyZoneMin+10;
        f->mind.p_stReflex=NULL;
        f->obj.h_SectInfo=(void *)&shore_sector;
        turn(IGNITE);
        assert(pin->lit && !oso_sector_controller_due(&f->so));
        turn(NOWAIT);assert(pin->phase==CASK_FLIGHT);
    }
    puts("PASS six unseen Cask flames: P2-P4 held keg, sector, distance, identity and lifecycle vetoes");
}

int main(void) {
    first_drop();
    tomb_catch();
    tomb_exit();
    tomb_guest();
    entrance(1);
    released();
    entrance(0);
    unseen_casks();
    catch_loss();
    shore();
    approach();
    controllers(10);
    controllers(30);
    for (int level=10;level<=30;level+=20) for (int j=0;j<3;j++) {
        setup(level,j);
        if (level==30 && !j) {
            turn(TAKE);assert(!pin->seat);
            player=a;touch=0;take();turn(COPY);assert(oso_cask_template_busy());
            setup(level,j);oso_barrel_returned=1;
        }
        roster=14;phase(bar,6,5);turn(SEARCH);phase(bar,6,6);
        player->so.hFatherDyn=&bar->so;turn(TAKE);assert(!pin->seat);
        player->so.hFatherDyn=&world;
        take();
        turn(WRONG_COPY);assert(pin->phase==CASK_REQUEST && !oso_modules[1].id);
        player->data.hArrayOfChannels=a->channels;
        turn(COPY);assert(pin->phase==CASK_REQUEST);
        player->data.hArrayOfChannels=player->channels;
        turn(COPY);assert(oso_world_interaction(&bar->so,0)==32);
        turn(WRONG_LIST);turn(START);assert(pin->phase==CASK_HELD);
        turn(IGNITE);turn(START);assert(pin->phase==CASK_TURN);
        GAM_g_ulEngineTrameNumber++;engine.stEngineTimer.ulCurrentTimerCount++;
        roster=15;turn(RESUME);assert(pin->phase==CASK_FLIGHT);
        turn(DEBIT);assert(INT(bar,28)==INT(bar,0)-800);
        turn(j%2?EMPTY:IMPACT);
        assert(!pin->seat && stores==1 && oso_world_interaction(&bar->so,0)==128);
        assert(oso_barrel_rule(a->ai)==2 && !LINK(a,260) && !a->buf[500]);
    }
    for (int j=0;j<12;j++) {
        setup(10,2);launch();
        switch(j) {
        case 0:lease[1]=2;break;
        case 1:owners[1]++;break;
        case 2:oso_life.dead=2;break;
        case 3:roster=13;oso_cask_tick();roster=15;break;
        case 4:oso_cask_forget(&player->so);break;
        case 5:LINK(player,260)=&a[4].so;break;
        case 6:bar->entry[0][0].p_stNode=i4+113;break;
        case 7:fresh=2;break;
        case 8:turn(LOSS);break;
        case 9:player->st.ucHitPoints=0;break;
        case 10:player->channels[14].hSupObject=&a->leaf;break;
        case 11:
            a[5].actions[0]=bar->actions[0]; /* copied cursor in another table */
            bar->ai->p_stActionTable=a[5].actions;break;
        }
        turn(RESUME);
        assert(stores==1 && !pin->seat && oso_barrel_rule(a->ai)==2 && oso_barrel_rule(player->ai)==29);
    }
    setup(30,2);launch();turn(RESUME);
    turn(DEBIT_EXIT);turn(HIT);
    oso_cask_forget(&player->so);oso_cask_tick();oso_cask_react(&player->so);
    assert(!LINK(player,260) && !pin->seat && stores==1);
    int before=turns;turn(HIT);assert(turns==before);
    setup(30,1);take();turn(COPY);turn(IGNITE);turn(NOWAIT);
    assert(pin->phase==CASK_FLIGHT && !pin->wait);
    owners[1]++;oso_cask_tick();assert(stores==1 && !pin->seat);
    /* A dispenser can reuse this exact SO. P2's earlier d59 must no
     * longer command it, even after P3 takes the same address. */
    bar->so.hFatherDyn=&world;idle.hFirstElementDyn=NULL;
    bar->st.ucMiscFlags=14;bar->st.ulCustomBits=128;phase(bar,6,6);
    player=a+2;touch=2;
    turn(TAKE);assert(!pin->seat); /* duplicate owner id */
    owners[1]=100;take();turn(COPY);turn(START);
    assert(pin->seat==3 && pin->phase==CASK_HELD && !pin->lit);
    oso_cask_react(&a[1].so);assert(!LINK(a+1,260) && !bar->st.ulCustomBits);
    LINK(a+1,260)=&bar->so;phase(a+1,29,13);a[1].buf[500]=2;
    mode=STALE;oso_cask_react(&a[1].so);assert(!oso_cask_running && pin->seat==3);
    setup(10,1);phase(bar,2,1);phase(player,37,4);turn(FALL);
    assert(pin->request==1 && pin->phase==CASK_REQUEST);
    setup(10,0);take();turn(COPY);turn(IGNITE);GAM_g_ulEngineTrameNumber+=2;
    turn(START);assert(pin->phase==CASK_HELD);
    GAM_g_ulEngineTrameNumber++;
    player->channels[14].hSupObject=NULL;turn(COPY);assert(!oso_module_item_at(oso_modules+1,
        GAM_g_ulEngineTrameNumber,lease[1],0));
    setup(30,1);launch();turn(RESUME);bar->st.ulCustomBits=128;LINK(player,260)=NULL;
    turn(DISMOUNT);assert(stores==1 && !pin->seat);
    setup(10,1);take();turn(COPY);
    bar->st.ulCustomBits=128;LINK(player,260)=NULL;
    turn(THROW);lease[1]++;engine.stEngineTimer.ulCurrentTimerCount++;
    turn(THROWN);assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2);
    setup(10,1);take();turn(COPY);
    bar->st.ulCustomBits=128;LINK(player,260)=NULL;roster=13;
    turn(ORPHAN_THROW);engine.stEngineTimer.ulCurrentTimerCount++;
    turn(THROWN);assert(!pin->seat && !stores && oso_barrel_rule(bar->ai)==2);
    OsoBarrelCycle cycle={0};
    assert(!oso_barrel_reset_edge(&cycle,23,200,1,3,5));
    assert(oso_barrel_reset_edge(&cycle,23,200,0,3,7));
    setup(30,0);player=a;touch=0;
    turn(TAKE);assert(pin->seat==1);
    bar->st.ulCustomBits=0;oso_cask_forget(&player->so);oso_cask_tick();
    assert(!pin->seat && stores==1);
    assert(!oso_barrel_reset_edge(&cycle,23,220,1,6,5));
    assert(oso_barrel_reset_edge(&cycle,23,220,0,6,7));
    setup(10,0);guest=2;turn(TAKE);assert(!turns);
    guest=0;INT(bar,0)++;turn(TAKE);assert(!turns);
    setup(10,0);bar->st.ucMiscFlags|=GAM_C_Always;turn(TAKE);assert(!turns && ordinary==1);
    puts("PASS x86 Cask: P2 R5, collision veto, concurrent XYZ flames and sticky spray, six cycles, "
         "module, list, return, waits, M2/R3, drop, lease, stale flight");
    return 0;
}
