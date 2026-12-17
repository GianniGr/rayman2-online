/* Isolated native-adapter fixture. Only the fake retail reaction writes W42. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _MSC_VER
#include <strings.h>
#define _stricmp strcasecmp
#endif
#include "oso_pickup_policy.h"
#include "oso_credit_ledger.h"
#include "oso_interaction_policy.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
enum {
    C_AlwaysObjectType=65536, GAM_C_DesactivateAtAll=1, GAM_C_Active=4,
    GAM_C_Always=16, GAM_C_TooFar=128, GAM_C_CustBitNoAI=0x10000,
    GAM_C_CustBitProtection=0x1000000, GAM_C_CustBitNoAIWhenTooFar=0x80000,
    OI_NeverBackWhenTaken=5, OI_WhenMapJustLoaded=3, E_EM_ModePlaying=1,
    eDsgVarType_Float=7, eDsgVarType_Perso=9, FALSE=0
};
typedef struct { unsigned ulOffsetInDsgMem; int eDsgVarTypeId; unsigned eSaveType,eInitType; } AI_tdstDsgVarInfo;
typedef struct { AI_tdstDsgVarInfo *p_stDsgVarInfo; unsigned ulSize,ucNbDsgVar; } AI_tdstDsgVar;
typedef struct { AI_tdstDsgVar **p_p_stDsgVar; char *p_cDsgMemBuffer; } AI_tdstDsgMem;
typedef struct { AI_tdstDsgMem *p_stDsgMem; } AI_tdstMind;
typedef struct { AI_tdstMind *p_stMind; } Brain;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,ulCustomBits,eInitFlagWhenOutOfZone,eInitFlagWhenDeadOrTaken;
    HIE_tdstSuperObject *self;
} Standard,*MS_tdxHandleToStandardGame;
enum { HIE_C_ulSuperObject=1, HIE_C_ulActor=2, HIE_C_ulPO=8 };
typedef struct Channel {
    HIE_tdstSuperObject *hSupObject,*hZoomSupObject;
    struct Channel *p_stNextActiveChannel;
} Channel,*CHN_tdxHandleToChannel;
typedef struct { unsigned count; Channel *array,*first; } Visual;
#define fn_ul3dDataGetNumberOfChannels(v) ((v)->count)
#define fn_h3dDataGetChannelSOList(v) ((v)->array)
#define fn_h3dDataGetFirstActiveChannel(v) ((v)->first)
typedef struct { Standard *h_StandardGame; Brain *h_Brain; Visual *h_3dData; } tdstEngineObject;
typedef struct { float x,y,z; } MTH3D_tdstVector;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    MTH3D_tdstVector pos,*hGlobalMatrix;
    Standard st;
    tdstEngineObject obj;
    int hidden,staged,superimposed;
    unsigned long ulTypeOfLinkedObject;
};
typedef struct { long id; char family[16],model[16]; int flags,interaction; } OsoEntity;
static HIE_tdstSuperObject item,heroes[4],*players[4],active,culled_root;
static HIE_tdstSuperObject *gp_stDynamicWorld=&active,*gp_stInactiveDynamicWorld=&culled_root;
static HIE_tdstSuperObject *oso_running_pickup,*oso_gate_candidate,*oso_pickup_owner;
static unsigned oso_pickup_reads,dead,fresh,roster,word;
static int oso_reaction_kind,guest,calls,kills,registered,behavior,chosen,due,action,invalid;
static int GAM_g_bEngineFrozen,GAM_g_bInGameMenu,paused,scene,wipe,retry,control;
static unsigned long GAM_g_ulEngineTrameNumber,frame,epoch;
static uint64_t leases[4];
static struct { int eEngineMode; const char *szLevelName; HIE_tdstSuperObject *g_hMainActor; }
    g_stEngineStructure;
static const char *level,*host_dir,*family_name,*model_name;
static OsoEntity row;
static AI_tdstDsgVarInfo fields[5];
static AI_tdstDsgVar layout,*schema;
static char data[20];
static AI_tdstDsgMem storage;
static AI_tdstMind item_mind={&storage};
static Brain brain={&item_mind};
static Visual visual;

#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) ((so)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(m) (m)
#define HIE_fn_SO_bIsHidden(so) ((so)->hidden)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->superimposed)
#define fn_h_StandardGameGetSuperObject(st) ((st)->self)
#define MTH3D_M_xSqrVector(v) ((v)->x*(v)->x+(v)->y*(v)->y+(v)->z*(v)->z)
static void MTH3D_M_vSubVector(MTH3D_tdstVector *v,MTH3D_tdstVector *a,MTH3D_tdstVector *b)
{ *v=(MTH3D_tdstVector){a->x-b->x,a->y-b->y,a->z-b->z}; }
static Standard *oso_std(HIE_tdstSuperObject *so) { return so ? &so->st : NULL; }
static void *oso_player_actor(int seat) { return players[seat-1]; }
static void *oso_actor2(void) { return players[1]; }
static int oso_world_actor(HIE_tdstSuperObject *so,void *second)
{ return so!=second && so!=g_stEngineStructure.g_hMainActor && !invalid; }
static int oso_has_script_action(Standard *st) { (void)st; return action; }
static void oso_type_label(char *out,long id,int is_model)
{
    CHECK(id==(is_model ? item.st.otObjectModelType : item.st.otObjectFamilyType));
    strcpy(out,is_model ? model_name : family_name);
}
static int oso_seat(void) { return guest; }
static int oso_party_paused(void) { return paused; }
static int oso_scene_active(void) { return scene; }
static int oso_team_wipe(void) { return wipe; }
static int oso_reconnecting(void) { return retry; }
static int oso_control_sequence(void) { return control; }
static unsigned oso_active_roster(void) { return roster; }
unsigned oso_campaign_deaths(void) { return dead; }
unsigned oso_fresh_clones(void) { return fresh; }
static uint64_t oso_actor_generation(int seat) { return leases[seat-1]; }
static int oso_shell_staged(HIE_tdstSuperObject *so) { return so->staged==1; }
static int oso_ski_staged(HIE_tdstSuperObject *so) { return so->staged==2; }
static int oso_mine_staged(HIE_tdstSuperObject *so) { return so->staged==3; }
static int oso_razor_recovery_staged(HIE_tdstSuperObject *so) { return so->staged==4; }
static int oso_learn_rule(HIE_tdstSuperObject *so) { CHECK(so==&item); return behavior; }
static void fn_vStandardGameSetTooFar(Standard *st,int flag)
{ CHECK(st==&item.st && !flag); st->ucMiscFlags&=~(unsigned)GAM_C_TooFar; }
static int oso_world_cell_value(unsigned index,unsigned *value)
{ CHECK(!guest && index==30); *value=word; return registered; }
static const char *oso_level(void) { return level; }
static unsigned long oso_snapshot_tick(void) { return frame; }
static unsigned long oso_snapshot_epoch(void) { return epoch; }
static void fn_vKillEngineObjectNotAlways(tdstEngineObject *obj)
{
    CHECK(guest && obj==&item.obj);
    ++kills;
    item.st.ucMiscFlags=11;
}
static void oso_collectible_log(const OsoEntity *e,unsigned long stamp,unsigned before,Standard *st)
{ CHECK(e==&row && frame==stamp && (before==10 || before==14) && st==&item.st); }
static void fn_vMakeCharacterReact(HIE_tdstSuperObject *so);
#define getenv(key) (!strcmp(key,"OSO_DIR") ? host_dir : NULL)
#include "oso_megashoot.h"
#undef getenv

enum Fault { OK, SKIP_IF4, NO_READ, PARTIAL, NO_KILL, EXTRA, LOST_LEASE, LOST_TICK,
             LOST_SCOPE, CHANGED_ID, LOST_REGISTRATION };
static enum Fault fault;
static void fn_vMakeCharacterReact(HIE_tdstSuperObject *so)
{
    MTH3D_tdstVector v;
    float radius;
    CHECK(so==&item && oso_running_pickup==so && oso_reaction_kind==OSO_MEGA_KIND);
    CHECK(!guest && !oso_pickup_reads && g_stEngineStructure.g_hMainActor==heroes);
    CHECK(!oso_mega_due(heroes));
    ++calls;
    due=oso_mega_due(so);
    chosen=(int)(oso_pickup_owner-heroes)+1;
    CHECK(chosen>=1 && chosen<=4);
    if (behavior==1) { behavior=2; return; }
    if (fault==SKIP_IF4) return;
    if (fault!=NO_READ) ++oso_pickup_reads;
    MTH3D_M_vSubVector(&v,so->hGlobalMatrix,oso_pickup_owner->hGlobalMatrix);
    memcpy(&radius,data+4,sizeof radius);
    if (!(sqrtf(MTH3D_M_xSqrVector(&v))<radius)) return;
    word|=fault==PARTIAL ? 2u : 6u;
    if (fault==NO_KILL) return;
    so->st.ucMiscFlags=11;
    if (fault==EXTRA) word|=8;
    if (fault==LOST_LEASE) ++leases[chosen-1];
    if (fault==LOST_TICK) ++GAM_g_ulEngineTrameNumber;
    if (fault==LOST_SCOPE) oso_pickup_owner=NULL;
    if (fault==CHANGED_ID) ++so->st.otObjectPersonalType;
    if (fault==LOST_REGISTRATION) registered=0;
}

static void setup(const OsoMegaProfile *p)
{
    host_dir="fixture";
    family_name="megashoot";
    model_name="ARG_MegaShoot";
    level=p->level;
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName=level;
    g_stEngineStructure.g_hMainActor=heroes;
    frame=GAM_g_ulEngineTrameNumber=44;
    epoch=7;
    GAM_g_bEngineFrozen=GAM_g_bInGameMenu=paused=scene=wipe=retry=control=0;
    guest=calls=kills=chosen=due=action=invalid=0;
    roster=15; dead=fresh=0; word=0x80000001u;
    fault=OK; registered=1; behavior=2;
    oso_running_pickup=&active; oso_pickup_owner=&culled_root; oso_gate_candidate=heroes;
    oso_reaction_kind=1; oso_pickup_reads=42;
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *h=players[i]=heroes+i;
        *h=(HIE_tdstSuperObject){0};
        h->hGlobalMatrix=&h->pos;
        h->pos.z=50;
        h->st.self=h; h->st.ucHitPoints=10; h->st.ucMiscFlags=6;
        leases[i]=123;
    }
    heroes[1].pos.z=1;
    item=(HIE_tdstSuperObject){0};
    active.hFirstElementDyn=&item; culled_root.hFirstElementDyn=NULL;
    item.hFatherDyn=&active;
    item.hGlobalMatrix=&item.pos;
    item.st=(Standard){p->id-1,p->family,p->model,14,0,GAM_C_CustBitNoAIWhenTooFar,5,3,&item};
    visual=(Visual){0};
    item.obj=(tdstEngineObject){&item.st,&brain,&visual};
    for (unsigned i=0;i<5;i++) fields[i]=(AI_tdstDsgVarInfo){4*i,i ? 7 : 9,0,4};
    layout=(AI_tdstDsgVar){fields,20,5}; schema=&layout;
    storage=(AI_tdstDsgMem){&schema,data};
    memcpy(data+4,&p->radius,sizeof p->radius);
    row=(OsoEntity){p->id,"megashoot","ARG_MegaShoot",11,0};
}

static int react(void)
{
    int result=oso_mega_react(&item);
    CHECK(oso_running_pickup==&active && oso_gate_candidate==heroes && oso_pickup_owner==&culled_root);
    CHECK(oso_pickup_reads==42 && oso_reaction_kind==1 && !oso_mega_due(&item));
    return result;
}

static void contacts(const OsoMegaProfile *p)
{
    for (int i=0;i<4;i++) for (unsigned charge=0;charge<=6;charge+=2) {
        setup(p);
        roster=1u<<i;
        heroes[i].pos.z=p->radius-0.1f;
        if (i) item.st.ucMiscFlags|=GAM_C_TooFar;
        word|=charge;
        CHECK(react()==OSO_MEGA_CONTACT && chosen==i+1 && due==(i!=0));
        CHECK(word==0x80000007u && calls==1 && !kills);
        /* Successive native losses: 962 alone, 963 alone, neither. */
        for (unsigned j=0;j<3;j++) {
            unsigned after=0x80000001u | (j==0 ? 2u : j==1 ? 4u : 0u);
            word=after;
            CHECK(react()==OSO_MEGA_HANDLED && word==after && calls==1);
        }
    }
    setup(p);
    behavior=1;
    CHECK(react()==OSO_MEGA_HANDLED && behavior==2 && calls==1 && word==0x80000001u);
    fault=SKIP_IF4;
    CHECK(react()==OSO_MEGA_HANDLED && calls==2 && word==0x80000001u && item.st.ucMiscFlags==14);
    fault=OK;
    heroes[1].pos.z=p->radius;
    CHECK(react()==OSO_MEGA_HANDLED && calls==3 && !due && word==0x80000001u);
    heroes[1].pos.z=heroes[0].pos.z=1;
    CHECK(react()==OSO_MEGA_CONTACT && calls==4 && chosen==1);
    setup(p);
    heroes[0].pos.z=0; dead=1; fresh=2;
    heroes[2].pos.z=heroes[3].pos.z=1;
    CHECK(react()==OSO_MEGA_CONTACT && chosen==3);
    setup(p);
    heroes[0].pos.z=0; heroes[2].pos.z=NAN; heroes[3].pos.z=1;
    roster=12;
    CHECK(react()==OSO_MEGA_CONTACT && chosen==4);
}

static void displayed(void)
{
    HIE_tdstSuperObject mesh={0},zoom={0};
    Channel channel={0};
    const OsoMegaProfile *morb=oso_mega_profiles+3;
    CHECK(morb->id==163);
    setup(morb);
    heroes[1].pos.z=18;
    heroes[0].pos.z=5.74f;
    CHECK(react()==OSO_MEGA_HANDLED && calls==1);
    item.st.ucMiscFlags=46;
    item.st.ulCustomBits=0x202001;
    mesh.hFatherDyn=&item;
    mesh.ulTypeOfLinkedObject=HIE_C_ulPO;
    item.hFirstElementDyn=&mesh;
    channel.hSupObject=&mesh;
    visual=(Visual){1,&channel,&channel};
    CHECK(react()==OSO_MEGA_HANDLED && calls==2 && !due);
    heroes[0].pos.z=0.41f;
    fault=SKIP_IF4;
    CHECK(react()==OSO_MEGA_HANDLED && calls==3 && !due && word==0x80000001u);
    fault=OK;
    CHECK(react()==OSO_MEGA_CONTACT && calls==4 && chosen==1 && !due && word==0x80000007u);
    setup(morb);
    mesh.ulTypeOfLinkedObject=HIE_C_ulSuperObject;
    zoom.ulTypeOfLinkedObject=HIE_C_ulPO;
    zoom.hFatherDyn=&mesh;
    mesh.hFirstElementDyn=channel.hZoomSupObject=&zoom;
    item.hFirstElementDyn=&mesh;
    visual=(Visual){1,&channel,&channel};
    guest=2;
    CHECK(oso_mega_mirror(&row,frame) && kills==1 && !calls);
#define BLOCK_VISUAL(change) do { setup(morb); item.hFirstElementDyn=&mesh; \
    visual=(Visual){1,&channel,&channel}; change; \
    CHECK(react()==OSO_MEGA_HANDLED && !calls); guest=2; \
    CHECK(!oso_mega_mirror(&row,frame) && !kills); } while (0)
    BLOCK_VISUAL(visual.count=2);
    BLOCK_VISUAL(visual.first=NULL);
    BLOCK_VISUAL(visual.array=NULL);
    BLOCK_VISUAL(item.hFirstElementDyn=heroes);
    BLOCK_VISUAL(zoom.hNextBrotherDyn=heroes); zoom.hNextBrotherDyn=NULL;
    BLOCK_VISUAL(zoom.ulTypeOfLinkedObject=HIE_C_ulActor); zoom.ulTypeOfLinkedObject=HIE_C_ulPO;
    BLOCK_VISUAL(mesh.hFirstElementDyn=NULL); mesh.hFirstElementDyn=&zoom;
    BLOCK_VISUAL(mesh.hFatherDyn=heroes); mesh.hFatherDyn=&item;
    BLOCK_VISUAL(mesh.hNextBrotherDyn=heroes); mesh.hNextBrotherDyn=NULL;
    BLOCK_VISUAL(mesh.ulTypeOfLinkedObject=HIE_C_ulActor);
#undef BLOCK_VISUAL
}

static void host_negatives(void)
{
    const OsoMegaProfile *p=oso_mega_profiles;
#define PASS(change) do { setup(p); change; CHECK(react()==OSO_MEGA_PASS && !calls); } while (0)
    PASS(host_dir=NULL); PASS(host_dir=""); PASS(g_stEngineStructure.szLevelName="Ly_20");
    PASS(++item.st.otObjectPersonalType); PASS(++item.st.otObjectModelType);
    PASS(++item.st.otObjectFamilyType); PASS(item.st.ucMiscFlags|=GAM_C_Always);
    PASS(item.st.otObjectPersonalType=C_AlwaysObjectType);
    PASS(model_name="ARG_MegaShoo"); PASS(family_name="MegaShoot");
#undef PASS
#define BLOCK(change) do { setup(p); roster=2; change; CHECK(react()==OSO_MEGA_HANDLED && !calls); } while (0)
    BLOCK(roster=0); BLOCK(dead=2); BLOCK(fresh=2); BLOCK(leases[1]=0);
    BLOCK(players[1]=NULL); BLOCK(players[0]=players[1]); BLOCK(heroes[1].st.self=heroes);
    BLOCK(heroes[1].superimposed=1); BLOCK(players[0]=NULL; players[1]=heroes);
    BLOCK(heroes[1].st.ucHitPoints=0); BLOCK(heroes[1].st.ucMiscFlags=2);
    BLOCK(heroes[1].st.ucMiscFlags=7); BLOCK(heroes[1].pos.z=INFINITY);
    BLOCK(heroes[1].hGlobalMatrix=NULL); BLOCK(heroes[1].staged=1);
    BLOCK(heroes[1].staged=2); BLOCK(heroes[1].staged=3);
    BLOCK(heroes[1].staged=4);
    BLOCK(paused=1); BLOCK(retry=1); BLOCK(wipe=1); BLOCK(scene=1); BLOCK(control=-1);
    BLOCK(GAM_g_bEngineFrozen=1); BLOCK(GAM_g_bInGameMenu=1);
    BLOCK(g_stEngineStructure.eEngineMode=0); BLOCK(item.hidden=1); BLOCK(action=1);
    BLOCK(item.st.ulCustomBits=GAM_C_CustBitNoAI); BLOCK(item.st.ulCustomBits=GAM_C_CustBitProtection);
    BLOCK(item.hFatherDyn=&culled_root); BLOCK(item.hFirstElementDyn=heroes); BLOCK(invalid=1);
    BLOCK(item.st.eInitFlagWhenOutOfZone=0); BLOCK(item.st.eInitFlagWhenDeadOrTaken=5);
    BLOCK(item.obj.h_3dData=0); BLOCK(item.obj.h_Brain=NULL); BLOCK(behavior=3);
    BLOCK(item.hGlobalMatrix=NULL); BLOCK(storage.p_cDsgMemBuffer=NULL); BLOCK(schema=NULL);
    BLOCK(layout.ulSize=19); BLOCK(layout.ucNbDsgVar=4); BLOCK(fields[1].eDsgVarTypeId=5);
    BLOCK(fields[1].ulOffsetInDsgMem=0); BLOCK(fields[0].eSaveType=128);
    BLOCK(fields[4].eInitType=0); BLOCK(data[4]^=1);
#undef BLOCK
    for (int i=NO_READ;i<=LOST_REGISTRATION;i++) {
        setup(p); fault=(enum Fault)i;
        CHECK(react()==OSO_MEGA_HANDLED && calls==1);
        CHECK(word==(i==PARTIAL ? 0x80000003u : i==EXTRA ? 0x8000000fu : 0x80000007u));
    }
    setup(p); registered=0;
    CHECK(react()==OSO_MEGA_HANDLED && calls==1 && word==0x80000007u);
}

static void mirror(const OsoMegaProfile *p)
{
    for (int i=1;i<=4;i++) for (int culled=0;culled<=1;culled++) {
        setup(p); guest=i; host_dir=NULL; frame=0;
        CHECK(react()==OSO_MEGA_HANDLED && !calls);
        frame=44;
        CHECK(react()==OSO_MEGA_HANDLED && !calls);
        if (culled) {
            active.hFirstElementDyn=NULL; culled_root.hFirstElementDyn=&item;
            item.hFatherDyn=&culled_root; item.st.ucMiscFlags=10;
        }
        word|=6;
        CHECK(!oso_mega_mirror(NULL,frame) && !kills);
        row.flags=14;
        CHECK(!oso_mega_mirror(&row,frame) && !kills);
        word&=~6u;
        row.flags=11;
        CHECK(oso_mega_mirror(&row,frame) && kills==1 && !calls && word==0x80000001u);
        CHECK(!oso_mega_mirror(&row,frame) && kills==1);
    }
}

static void mirror_negatives(void)
{
#define REJECT(change) do { setup(oso_mega_profiles); guest=2; change; \
    CHECK(!oso_mega_mirror(&row,44) && !kills && !calls && word==0x80000001u); } while (0)
    REJECT(guest=0); REJECT(guest=5); REJECT(epoch=0); REJECT(++frame);
    REJECT(level=NULL); REJECT(level="Earth_10"); REJECT(retry=1); REJECT(paused=1);
    REJECT(scene=1); REJECT(GAM_g_bInGameMenu=1); REJECT(row.interaction=1);
    REJECT(row.flags=1); REJECT(row.flags=2); REJECT(row.flags=7);
    REJECT(row.flags|=GAM_C_Always); REJECT(++row.id);
    REJECT(row.model[0]='_'); REJECT(row.family[0]='_'); REJECT(family_name="other");
    REJECT(++item.st.otObjectModelType); REJECT(item.st.eInitFlagWhenDeadOrTaken=2);
    REJECT(item.st.ucMiscFlags=10); REJECT(item.st.ucMiscFlags|=GAM_C_Always);
    REJECT(item.hFirstElementDyn=heroes); REJECT(item.hFatherDyn=&culled_root);
    REJECT(action=1); REJECT(item.obj.h_StandardGame=NULL); REJECT(item.obj.h_3dData=0);
    REJECT(fields[1].eSaveType=1); REJECT(data[4]^=1);
    REJECT(culled_root.hFirstElementDyn=&item);
#undef REJECT
}

int main(void)
{
    CHECK(sizeof oso_mega_profiles/sizeof *oso_mega_profiles==8);
    for (unsigned i=0;i<8;i++) {
        contacts(oso_mega_profiles+i);
        mirror(oso_mega_profiles+i);
    }
    displayed();
    host_negatives();
    mirror_negatives();
    puts("PASS MegaShoot: eight profiles, P1-4, native reaction/loss, guest suppression and WORLD retirement");
    return 0;
}
