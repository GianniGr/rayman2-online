/* Isolated graphical boundary. No AI, state-change, event, reward, physics
 * or world mutator entry points are linked into this fixture. */
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "oso_interaction_policy.h"
#ifndef _WIN32
#define _stricmp strcmp
#endif
#define RAYMAN2_REGRESS 1
enum {
    OI_NeverBackWhenTaken=5, OI_WhenMapJustLoaded=3, OI_WhenPlayerIsDead=2,
    GAM_C_Always=16, GAM_C_CustBitCollectable=128, GAM_C_CustBitAIUser4=0x40000000,
    GAM_C_CustBitAIUser1=0x8000000, GAM_C_CustBitNoAI=65536,
    GAM_C_CustBitNoMechanic=32768, GAM_C_CustBitUnseenFrozen=4096,
    C_wTdO_PhysicalObject=0, E_EM_ModePlaying=1
};
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { int id; const char *family,*model; int flags,hp,maximum,interaction; MTH3D_tdstVector pos; } OsoEntity;
typedef struct Actor HIE_tdstSuperObject;
typedef struct { HIE_tdstSuperObject *hSupObject; int bControlledChannel; } Channel,*CHN_tdxHandleToChannelArray;
typedef struct { int wTypeOfTarget; void *h_Target; } Element;
typedef struct { int wNumberOfElement; Element *d_stObjectsTable; } Table,*tdxHandleToObjectsTablesList;
typedef struct {
    unsigned short uwNumOfA3dGENERAL,uwNumberOfFrames;
    unsigned char ucMaxNumberOfElements;
    void *d_stMorphDataArray;
} tdstAnim3d;
typedef struct State { tdstAnim3d *p_stAnim; struct State *next; } State,*tdxHandleToState;
typedef struct {
    State *h_InitialState,*h_CurrentState;
    Table *h_InitialObjectsTable,*h_CurrentObjectsTable;
    unsigned uwCurrentFrame,ulNumberOfChannels,wSizeOfArrayOfElts3d;
    struct { void *p_stArrayOfElts3d; int ucMatrixUpdated; } stFrame3d;
    Channel *channels;
} Data,*MS_tdxHandleTo3dData;
typedef struct { Data *h_3dData; } tdstEngineObject;
typedef struct Node AI_tdstNodeInterpret;
typedef struct { AI_tdstNodeInterpret *nodes; } Rule;
typedef struct { Rule *init; } AI_tdstMacro;
struct Node {
    int ucDepth,eType;
    union { long lValue; Table *hObjectTable; AI_tdstMacro *p_stMacro; } uParam;
};
typedef struct { int ucNbRules; Rule *p_stRules; } AI_tdstComport;
typedef struct { int rule; AI_tdstComport *init; } Intelligence;
typedef struct {
    Intelligence *p_stIntelligence,*p_stReflex;
    int colour,mode;
    HIE_tdstSuperObject *dest;
    int enabled;
    float distance;
} AI_tdstMind;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,eInitFlagWhenOutOfZone,eInitFlagWhenDeadOrTaken;
    int ucMiscFlags,ucPlatFormType,ucHitPoints,ucHitPointsMax;
    unsigned long ulCustomBits;
    int otObjectModelType;
    HIE_tdstSuperObject *self;
} Standard,*MS_tdxHandleToStandardGame;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    MTH3D_tdstVector *hGlobalMatrix,*hLocalMatrix;
    Standard st;
    tdstEngineObject obj;
    AI_tdstMind mind;
    Intelligence ai,reflex;
    Data data;
};
static HIE_tdstSuperObject world,*gp_stDynamicWorld=&world,balls[3],sockets[3];
static MTH3D_tdstVector positions[16];
static struct {
    const char *szLevelName;
    int eEngineMode;
    struct { unsigned long ulCurrentTimerCount; } stEngineTimer;
} g_stEngineStructure={"Plum_10",1,{0}};
static int seat,scene,reconnecting,calls;
static unsigned long paired_tick=21,epoch=1;
static const char *paired_line="paired",*level="Plum_10";
static unsigned drawn_clip,drawn_frame;
static Table *drawn;
#define oso_key_host() (!seat && g_stEngineStructure.eEngineMode==1)
#define oso_key_mind(so) (&(so)->mind)
#define oso_key_byte(m,n,i) ((n)==3 && (i)==1 ? (m)->mode : (m)->colour)
#define oso_key_field(m,n,i,t,w) ((n)==10 ? (const unsigned char *)&(m)->distance : (const unsigned char *)&(m)->dest)
#define oso_key_bool(m,n,i) ((m)->enabled)
#define oso_key_mode(m,p,s) ((m)->enabled==(p)->enabled && ((s) ? (m)->mode==1 : (m)->colour==(p)->colour))
#define oso_barrel_rule(a) ((a) ? (a)->rule : 0)
#define oso_mushroom_table(a,n) ((a)->init)
#define oso_std(so) (&(so)->st)
#define fn_h_StandardGameGetSuperObject(st) ((st)->self)
#define fn_h3dDataGetChannelSOList(data) ((data)->channels)
#define POS_fn_vSetTranslationVector(m,v) (*(m)=*(v))
#define POS_fn_vGetTranslationVector(m,v) (*(v)=*(m))
#define POS_fn_vMulMatrixVector(v,m,d) (*(v)=*(d))
#define MTH3D_M_vAddVector(v,a,b) (*(v)=(MTH3D_tdstVector){(a)->xX+(b)->xX,(a)->xY+(b)->xY,(a)->xZ+(b)->xZ})
#define HIE_fn_vValidateGlobalMatrix(a) ((void)(a))
#define HIE_fn_vComputeNewRelativeMatrix(a) ((void)(a))
#define HIE_fn_hGetSuperObjectObject(so) (&(so)->obj)
#define AI_M_GetNodeInterpret(r) ((r)->nodes)
#define AI_M_GetMacroInitTree(m) ((m)->init)
#define LST2_M_StaticGetNextElement(s) ((s)->next)
#define oso_snapshot_tick() paired_tick
#define oso_snapshot_epoch() epoch
#define oso_world_line() paired_line
#define oso_level() level
#define oso_scene_active() scene
#define oso_reconnecting() reconnecting
#define oso_seat() seat
#include "oso_key_maps.h"
static void oso_type_label(char *name,int id,int model)
{
    assert(!model);
    snprintf(name,16,"%s",id==20 || id==17 ? "magie" : "boule_magique");
}
static int oso_key_index(HIE_tdstSuperObject *so,int *socket)
{
    *socket=so->st.otObjectFamilyType==20 || so->st.otObjectFamilyType==17;
    if (so->st.ucMiscFlags&GAM_C_Always) return -1;
    return oso_key_profile_id(so->st.otObjectPersonalType+1,*socket);
}
static void PLA_fn_vInitAllChildInHeapNewAnim(HIE_tdstSuperObject *so,tdstAnim3d *a,unsigned short f)
{
    assert(seat && so->data.h_CurrentObjectsTable==so->data.h_InitialObjectsTable);
    assert(f<a->uwNumberOfFrames);
    drawn_clip=a->uwNumOfA3dGENERAL;
    drawn_frame=f;
}
static void PLA_fn_vDoFrame(tdstAnim3d *a,unsigned short f,HIE_tdstSuperObject *so)
{
    assert(f==drawn_frame && drawn_clip==a->uwNumOfA3dGENERAL);
    drawn=so->data.h_CurrentObjectsTable;
    if (drawn_clip==367 && !so->data.stFrame3d.ucMatrixUpdated) {
        for (int j=0;j<3;++j) *so->data.channels[j].hSupObject->hGlobalMatrix=(MTH3D_tdstVector){0};
        so->data.stFrame3d.ucMatrixUpdated=1;
    }
    ++calls;
}
#include "oso_plum_mirror.h"

static tdstAnim3d anim[]={{341,60,7,NULL},{342,1,1,NULL},{343,60,7,NULL},{346,1,1,NULL}};
static State states[]={{anim,states+1},{anim+1,states+2},{anim+2,NULL},{anim+3,NULL}};
static Element meshes[]={{0,anim},{0,anim+1},{0,anim+2}};
static Table tables[]={{3,meshes},{1,meshes+1},{1,meshes+2}};
static AI_tdstNodeInterpret init[7],body[18];
static Rule rules[]={{init},{body}};
static AI_tdstMacro macro={rules+1};
static AI_tdstComport first={1,rules};

static void setup(HIE_tdstSuperObject *a,int i,int socket)
{
    State *s=states+(socket ? 0 : 3);
    Table *t=tables+!socket;
    a->hFatherDyn=&world;
    const OsoPlumKeyProfile *p=oso_plum_key_profiles+i;
    a->hGlobalMatrix=a->hLocalMatrix=positions+2*i+socket;
    a->st=(Standard){(socket ? p->socket : p->ball)-1,
                      socket ? p->receiver : p->family,5,socket ? p->socket_reset : p->ball_reset,
                      14,0,0,0,0,socket ? p->receiver_model : p->model,a};
    a->obj.h_3dData=&a->data;
    a->mind=(AI_tdstMind){&a->ai,socket ? NULL : &a->reflex,p->colour,1,NULL,p->enabled};
    a->ai=(Intelligence){1,&first};
    a->data=(Data){s,s,t,t,0,socket ? 10u : 1u,socket ? 7u : 1u,{a}};
}

static OsoEntity entry(HIE_tdstSuperObject *a,int tag)
{
    int socket=a->st.otObjectFamilyType==20 || a->st.otObjectFamilyType==17;
    return (OsoEntity){a->st.otObjectPersonalType+1,socket ? "magie" : "boule_magique",
                        socket ? "SUN_magie_simpl" : "SUN_magic_key",14,0,0,tag};
}

static void apply(HIE_tdstSuperObject *a,int tag,int expected,unsigned want,unsigned f)
{
    OsoEntity e=entry(a,tag);
    HIE_tdstSuperObject before;
    int old=calls;
    memcpy(&before,a,sizeof before);
    assert(oso_plum_mirror_apply(a,&e,paired_line,paired_tick,0)==expected);
    assert(!memcmp(&before,a,sizeof before)); /* bits, DSG, rule, state, mesh restored */
    assert(calls==old+!!want);
    if (want) assert(drawn_clip==want && drawn_frame==f);
    if (want && !expected) assert(e.interaction==(tag&240));
}

int main(void)
{
    HIE_tdstSuperObject *a=sockets;
    const char *line=paired_line;
    unsigned long tick=paired_tick;
    OsoEntity e;
    world.hFirstElementDyn=sockets;
    sockets->hNextBrotherDyn=sockets+1;
    for (int j=0;j<7;++j) init[j].ucDepth=1;
    init[6].eType=39;
    init[6].uParam.p_stMacro=&macro;
    for (int j=0;j<18;++j) body[j].ucDepth=1;
    body[5].eType=body[16].eType=4;
    body[5].uParam.lValue=body[16].uParam.lValue=94;
    body[6].eType=body[17].eType=31;
    body[6].uParam.hObjectTable=tables+1;
    body[17].uParam.hObjectTable=tables+2;
    for (int i=0;i<2;++i) {
        HIE_tdstSuperObject *s=sockets+i,*b=balls+i;
        setup(s,i,1);
        setup(b,i,0);
        assert(!oso_plum_mirror_detail(s,0)); /* initial lit clip */
        s->ai.rule=2;
        s->st.ulCustomBits=GAM_C_CustBitAIUser4|32;
        s->data.h_CurrentState=states+1;
        assert(oso_plum_mirror_detail(s,0)==5);
        s->st.ulCustomBits|=GAM_C_CustBitAIUser1;
        assert(!oso_plum_mirror_detail(s,0)); /* receipt before socket reaction */
        s->ai.rule=3;
        s->data.h_CurrentState=states+2;
        assert(oso_plum_mirror_detail(s,0)==7);
        s->mind.colour=255;
        s->data.uwCurrentFrame=31;
        assert(oso_plum_mirror_detail(s,0)==13);
        s->data.h_CurrentState=states;
        assert(oso_plum_mirror_detail(s,0)==15);
        assert(oso_plum_mirror_detail(s,3)==3);
        b->ai.rule=4;
        b->reflex.rule=2;
        assert(!oso_plum_mirror_detail(b,0)); /* no successful module tag */
        for (int j=1;j<=4;++j) assert(oso_plum_mirror_detail(b,16*j)==16*j+13);
        b->st.ulCustomBits=128;
        assert(oso_plum_mirror_detail(b,96)==103); /* activation + R2 release */
        b->ai.rule=3;
        b->reflex.rule=1;
        assert(oso_plum_mirror_detail(b,128)==135);
        b->ai.rule=5;
        assert(oso_plum_mirror_detail(b,0)==5);
        b->st.ulCustomBits|=65536|32768|4096;
        b->mind.dest=sockets+!i;
        assert(!oso_plum_mirror_detail(b,0)); /* even a lit wrong socket */
        b->mind.dest=s;
        assert(oso_plum_mirror_detail(b,96)==111);
        setup(s,i,1);
        setup(b,i,0);
        seat=4;
        assert(!oso_plum_mirror_detail(s,0));
        assert(!oso_plum_mirror_owns_animation(s));
        apply(s,15,1,341,0); /* late baseline */
        apply(s,5,1,342,0);
        assert(oso_plum_mirror_owns_animation(s) && !oso_plum_mirror_owns_animation(b));
        apply(s,7,1,343,0);
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount+=500;
        apply(s,7,1,343,15);
        apply(s,13,1,343,30);
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount+=1500;
        apply(s,13,1,343,59);
        ++epoch;
        assert(!oso_plum_mirror_owns_animation(s));
        apply(s,13,1,343,30);
        apply(b,77,0,346,0);
        assert(drawn==tables+1+i);
        apply(b,103,0,346,0);
        apply(b,143,0,346,0);
        apply(b,13,1,0,0);
        apply(b,21,1,0,0);
        apply(s,31,1,0,0);
        apply(s,0,0,0,0);
        apply(b,128,0,0,0);
        oso_plum_mirror_reset();
        assert(!oso_plum_mirror_owns_animation(s));
        seat=0;
    }
    calls=0;
    apply(a,15,1,0,0);
    seat=1;
    e=entry(a,15);
    assert(oso_plum_mirror_apply(a,&e,line,tick,1));
    assert(oso_plum_mirror_apply(a,&e,line,tick-1,0));
    assert(oso_plum_mirror_apply(a,&e,"foreign",tick,0));
    e.flags=30;
    assert(oso_plum_mirror_apply(a,&e,line,tick,0));
    e.model="SUN_magic_key";
    assert(!oso_plum_mirror_apply(a,&e,line,tick,0));
    level="Plum_20";
    apply(a,15,1,0,0);
    level="Plum_10";
    scene=1;
    apply(a,15,1,0,0);
    scene=0;
    a->data.wSizeOfArrayOfElts3d=1;
    apply(a,15,1,0,0);
    a->data.wSizeOfArrayOfElts3d=7;
    a->st.ucMiscFlags=2;
    apply(a,15,1,0,0);
    body[17].eType=4;
    apply(balls+1,103,0,0,0);
    assert(!calls);
    body[17].eType=31;
    world.hGlobalMatrix=positions+15;
    for (int i=2;i<OSO_KEY_COUNT;++i) {
        const OsoPlumKeyProfile *p=oso_plum_key_profiles+i;
        int j=i<4 ? i-2 : i-4;
        HIE_tdstSuperObject *s=sockets+j,*b=balls+j;
        tdstAnim3d wait={337,1,1,NULL};
        State hidden={&wait,NULL};
        states[3].next=&hidden;
        level=g_stEngineStructure.szLevelName=p->level;
        setup(s,i,1); setup(b,i,0);
        for (int k=0;k<3;++k) anim[k].uwNumOfA3dGENERAL=(unsigned short)(p->lit+k);
        anim[3].uwNumOfA3dGENERAL=(unsigned short)p->clip;
        seat=0;
        s->ai.rule=3; s->mind.colour=255;
        s->st.ulCustomBits=GAM_C_CustBitAIUser4|GAM_C_CustBitAIUser1;
        assert(oso_plum_mirror_detail(s,0)==15);
        world.hFirstElementDyn=s; s->hNextBrotherDyn=NULL;
        b->st.ulCustomBits=65536|32768|4096;
        b->mind.dest=s;
        assert(oso_plum_mirror_detail(b,128)==143);
        if (!p->enabled) {
            b->ai.rule=2; b->reflex.rule=3; b->st.ulCustomBits=2;
            b->data.h_CurrentState=&hidden;
            assert(oso_plum_mirror_detail(b,0)==1);
        }
        seat=3; ++epoch;
        setup(s,i,1); setup(b,i,0);
        assert(!oso_plum_mirror_owns_animation(s));
        apply(s,15,1,p->lit,0); apply(b,143,0,p->clip,0);
        assert(drawn==tables+1+(p->colour==2));
        assert(oso_plum_mirror_owns_animation(b));
        if (!p->enabled) {
            apply(b,1,0,337,0);
            e=entry(s,15); e.pos.xZ=31.25f;
            assert(oso_plum_mirror_apply(s,&e,line,tick,0) && s->hGlobalMatrix->xZ==31.25f);
        }
        s->mind.enabled^=1; apply(s,15,1,0,0);
        states[3].next=NULL;
    }
    {
        HIE_tdstSuperObject door={0},leaf[3]={0};
        Channel channels[3];
        tdstAnim3d clips[]={{367,1,3,NULL},{350,1,2,NULL},{351,1,2,NULL},{352,49,2,NULL},{350,1,2,NULL},{335,1,2,NULL}};
        State poses[]={{clips,NULL},{clips+1,poses+2},{clips+2,poses+3},{clips+3,poses+4},{clips+4,NULL},{clips+5,NULL}};
        Table door_mesh={3,meshes};
        for (int j=0;j<3;++j) {
            leaf[j].hFatherDyn=&door;
            leaf[j].hGlobalMatrix=leaf[j].hLocalMatrix=positions+j;
            channels[j]=(Channel){leaf+j,0};
        }
        level=g_stEngineStructure.szLevelName="Water_10";
        door.hFatherDyn=&world; door.hGlobalMatrix=door.hLocalMatrix=positions+3;
        door.st=(Standard){26,19,0,0,14,0,3,3,0,25,&door};
        door.obj.h_3dData=&door.data;
        door.data=(Data){poses,poses,&door_mesh,&door_mesh,0,3,3,{&door,1},channels};
        door.mind.p_stIntelligence=&door.ai;
        door.ai.rule=3; seat=0;
        assert(oso_plum_mirror_detail(&door,0)==5); /* guard still alive */
        door.ai.rule=4; door.st.ulCustomBits=GAM_C_CustBitAIUser1;
        assert(oso_plum_mirror_detail(&door,0)==5); /* native delay */
        door.ai.rule=5; door.mind.distance=4;
        assert(oso_plum_mirror_detail(&door,0)==13);
        door.mind.enabled=1; assert(oso_plum_mirror_detail(&door,0)==15);
        seat=2;
        e=(OsoEntity){27,"Eau_porte","STN_Porto",14,3,3,15};
        for (int j=0;j<2;++j) assert(oso_plum_mirror_apply(&door,&e,line,tick,0));
        assert(positions[0].xZ==-6 && positions[1].xX==6 && positions[2].xX==-6);
        assert(oso_plum_mirror_owns_animation(&door));
        level=g_stEngineStructure.szLevelName="Vulca_10";
        door.st=(Standard){61,21,5,3,14,0,3,3,0,33,&door};
        door.data.h_InitialState=poses+1; door.data.h_CurrentState=poses+3;
        door_mesh.wNumberOfElement=4; door.ai.rule=3; seat=0;
        assert(oso_plum_mirror_detail(&door,0)==7);
        door.data.h_CurrentState=poses+2; assert(oso_plum_mirror_detail(&door,0)==15);
        e=(OsoEntity){62,"portejano","FRH_porte",14,3,3,15}; seat=4;
        assert(oso_plum_mirror_apply(&door,&e,line,tick,0) && drawn_clip==351);
        door.st=(Standard){22,15,0,0,14,0,0,0,0,21,&door};
        door.data.h_InitialState=door.data.h_CurrentState=poses+5;
        door.ai.rule=2; seat=0;
        assert(oso_plum_mirror_detail(&door,0)==15);
        e=(OsoEntity){23,"vlc_platform","OLD_vlc_platfor",14,0,0,15,{0,0,12.5f}}; seat=4;
        assert(oso_plum_mirror_apply(&door,&e,line,tick,1) && positions[3].xZ!=12.5f);
        assert(oso_plum_mirror_apply(&door,&e,line,tick,0) && positions[3].xZ==12.5f);
    }
    puts("PASS Plum/Water/Vulca: dock evidence, late mesh/poses, disabled key, lift, door delays and display");
    return 0;
}
