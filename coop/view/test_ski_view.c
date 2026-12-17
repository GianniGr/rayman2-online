/* Isolated WGL fixture. Stub engine hierarchies and the committed network
 * accessors, including the bounded WORLD decoder's typed rows. */
#include <assert.h>
#include "../net/oso_vehicle.h"
#include "../world/oso_platform.h"
#include "../actors/oso_controls.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { E_EM_ModePlaying=1, GAM_C_DesactivateAtAll=1, GAM_C_Activable=2,
       GAM_C_Active=4, GAM_C_Always=16, OSO_ENTITY_CAP=2 };
#define HIE_C_Flag_ulHidden 2ul
typedef struct Actor HIE_tdstSuperObject;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector p,v[3]; } POS_tdstCompletePosition;
typedef struct { int dirty; POS_tdstCompletePosition pose; } DNM_tdstDynamics;
typedef struct {
    long otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints;
    HIE_tdstSuperObject *h_SuperObject;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { HIE_tdstSuperObject *sector; } Sector,*MS_tdxHandleToSectInfo;
typedef struct {
    HIE_tdstSuperObject *actor;
    DNM_tdstDynamics *h_Dynam;
    Sector *h_SectInfo;
    unsigned *h_3dData;
} tdstEngineObject;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    POS_tdstCompletePosition *hGlobalMatrix,*hLocalMatrix;
    unsigned long ulFlags;
    int overlay;
    Standard st;
    tdstEngineObject *obj;
};
typedef struct {
    long id;
    char family[16],model[16];
    int flags;
    MTH3D_tdstVector pos;
} OsoEntity;
static HIE_tdstSuperObject root,dormant,father,here,there,skier,snake,npc,heroes[4];
static HIE_tdstSuperObject *gp_stDynamicWorld=&root,*gp_stInactiveDynamicWorld=&dormant;
static HIE_tdstSuperObject *SECT_hFatherSector=&father;
static POS_tdstCompletePosition world_matrix,global[2],relative[2];
static Sector info[2];
static DNM_tdstDynamics dyn[2];
static unsigned frame[2],poses,wakes,refreshes,events;
static tdstEngineObject obj[2]={{&skier,dyn,info,frame},{&snake,dyn+1,info+1,frame+1}};
static struct {
    int eEngineMode;
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure={E_EM_ModePlaying,"Ski_10",heroes+1,NULL};
#define GAM_g_hMainCharacterSO g_stEngineStructure.g_hMainActor
static int GAM_g_bInGameMenu,GAM_g_bEngineFrozen;
static int local=2,dead,scene,wipe,retry,paused,stalled,held,sequence,refuse;
static unsigned roster=15;
static const char *level;
static uint64_t lease[4]={1,UINT64_C(0x100000002),3,4};
static unsigned long tick,world_tick,epoch=12;
static OsoVehicleFrame vehicle;
static OsoEntity rows[2];
static long count;
static int paired,partial;
static int oso_seat(void){return local;}
static int oso_dead(void){return dead;}
static unsigned oso_roster(void){return roster;}
static int oso_scene_active(void){return scene;}
static int oso_team_wipe(void){return wipe;}
static int oso_reconnecting(void){return retry;}
static int oso_party_paused(void){return paused;}
static int oso_encounter_held(void){return held;}
static int oso_control_sequence(void){return sequence;}
static int oso_link_stalled(void){return stalled;}
static const char *oso_level(void){return level;}
static unsigned long oso_snapshot_tick(void){return tick;}
static unsigned long oso_snapshot_epoch(void){return epoch;}
static void *oso_player_actor(int seat)
{
    assert(seat>=1 && seat<=4);
    return (roster&(1u<<(seat-1))) ? heroes+seat-1 : NULL;
}
static uint64_t oso_actor_generation(int s){return oso_player_actor(s) ? lease[s-1] : 0;}
static Standard *oso_std(HIE_tdstSuperObject *so){return so ? &so->st : NULL;}
static int oso_coord(double v){return v>=-1e6 && v<=1e6;}
static const OsoVehicleFrame *oso_vehicle_frame(unsigned long t)
{
    return paired && t && vehicle.tick==t ? &vehicle : NULL;
}
static const char *oso_world_line(void){return paired ? "WORLD" : NULL;}
static int oso_decode_world(const char *line,OsoEntity *out,long hp[2],unsigned long *stamp,
                            long *n,long *truncated)
{
    if (!line || strcmp(line,"WORLD") || count<0 || count>2) return 0;
    *stamp=world_tick;
    *n=count;
    *truncated=partial;
    hp[0]=hp[1]=0;
    memcpy(out,rows,count*sizeof *rows);
    return 1;
}
static void oso_type_label(char *out,long id,int model)
{
    if (model) strcpy(out,id==15 || id==27 ? "MIC_Ski_Serpent" : "_");
    else strcpy(out,id==12 || id==21 ? "Serpent" : "_");
}
#define HIE_fn_hGetSuperObjectObject(so) ((so)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) ((so)->hGlobalMatrix)
#define M_GetMSHandle(so,name) ((so)->obj->h_##name)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->overlay)
#define HIE_fn_vValidateGlobalMatrix(so) assert((so)==&skier || (so)==&snake)
#define fn_h_SectInfoGetCurrentSector(s) ((s)->sector)
#define fn_p_stDynamGetDynamics(d) (d)
#define DNM_M_bDynamicsIsInit(d) 0
#define MEC_fn_bIsBaseMechanic(d) 1
#define DNM_M_vDynamicsSetComputeInvertMatrix(d,n) ((d)->dirty=(n))
#define POS_fn_p_stGetTranslationVector(m) (&(m)->p)
static void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *so)
{
    so->obj->h_Dynam->pose=*so->hGlobalMatrix;
}
static void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *so)
{
    *so->hLocalMatrix=*so->hGlobalMatrix;
}
static void POS_fn_vSetTranslationVector(POS_tdstCompletePosition *m,MTH3D_tdstVector *to)
{
    m->p=*to;
}
static void POS_fn_vSetRotationMatrix(POS_tdstCompletePosition *m,MTH3D_tdstVector *x,
                                      MTH3D_tdstVector *y,MTH3D_tdstVector *z)
{
    m->v[0]=*x; m->v[1]=*y; m->v[2]=*z;
}
static HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *parent,
                                                              MTH3D_tdstVector *pos)
{
    assert(parent==&father);
    return pos->xX<0 ? &there : &here;
}
static void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *so,MTH3D_tdstVector *pos)
{
    if (!refuse || so!=&snake)
        so->obj->h_SectInfo->sector=SECT_fn_hResearchInWhatSectorIAm(&father,pos);
}
static void fn_vForceActiveAnObject(tdstEngineObject *o)
{
    HIE_tdstSuperObject *so=o->actor;
    assert(so==&snake && so->hFatherDyn==&dormant && dormant.hFirstElementDyn==so);
    dormant.hFirstElementDyn=NULL;
    so->hNextBrotherDyn=root.hFirstElementDyn;
    root.hFirstElementDyn=so;
    so->hFatherDyn=&root;
    so->st.ucMiscFlags|=GAM_C_Active;
    ++wakes;
}
static void oso_view_refresh(HIE_tdstSuperObject *so)
{
    assert(!memcmp(so->hGlobalMatrix,so->hLocalMatrix,sizeof *so->hGlobalMatrix));
    ++refreshes;
}
static void oso_view_pose(HIE_tdstSuperObject *so,unsigned yaw,unsigned anim)
{
    int next=oso_anim_correction(anim,42,frame[0],18,events);
    assert(so==&skier && !yaw);
    if (next>=0) frame[0]=(unsigned)next;
    ++poses;
}
#include "oso_ski_view.h"

static void setup(int first)
{
    char wire[180];
    oso_ski_view_reset();
    g_stEngineStructure.szLevelName=level=first ? "Ski_10" : "ski_60";
    root.hGlobalMatrix=&world_matrix;
    root.hFirstElementDyn=&skier;
    dormant.hFirstElementDyn=&snake;
    for (int i=0;i<2;i++) {
        HIE_tdstSuperObject *so=obj[i].actor;
        so->obj=obj+i;
        so->hFatherDyn=i ? &dormant : &root;
        so->hNextBrotherDyn=NULL;
        so->hGlobalMatrix=global+i;
        so->hLocalMatrix=relative+i;
        so->ulFlags=HIE_C_Flag_ulHidden;
        info[i].sector=NULL;
    }
    skier.st=(Standard){first?26:35,first?14:20,first?18:26,6,0,&skier};
    snake.st=(Standard){first?20:36,first?12:21,first?15:27,2,7,&snake};
    for (int i=0;i<4;i++) heroes[i].st=(Standard){0,0,0,4,91,heroes+i};
    global[1].v[1].xY=1;
    snprintf(wire,sizeof wire,"VEHICLE %lu %s 2 2 4294967295 5 -2 7.5 31 "
             "0 0 -32767 32767 0 0 %u 0 0",++tick,first?"27 14 18":"36 20 26",
             oso_pack_anim(42,9,18));
    assert(oso_vehicle_decode(&vehicle,wire));
    rows[0]=(OsoEntity){first?21:37,"Serpent","MIC_Ski_Serpent",6,{4,5,6}};
    world_tick=tick;
    paired=count=1;
}

static void guards(void)
{
    uint32_t owner=77;
    paired=0; level="old";
    assert(oso_ski_view_map()==27 && oso_ski_view_guard(&skier) && oso_ski_view_guard(&snake));
    assert(!oso_ski_view_guard(NULL) && !oso_ski_view_guard(heroes+1));
    assert(!oso_ski_view_axis(&owner) && !owner && !oso_ski_view_apply());
    g_stEngineStructure.g_hNextMainActor=&skier;
    oso_ski_view_suppress_promotion();
    assert(!g_stEngineStructure.g_hNextMainActor && GAM_g_hMainCharacterSO==heroes+1);
    g_stEngineStructure.g_hNextMainActor=&npc;
    oso_ski_view_suppress_promotion();
    assert(g_stEngineStructure.g_hNextMainActor==&npc);
    g_stEngineStructure.g_hNextMainActor=NULL;
    local=0; assert(!oso_ski_view_guard(&snake) && !oso_ski_view_hide(&skier)); local=2;
    snake.st.ucMiscFlags|=GAM_C_Always;
    assert(!oso_ski_view_guard(&snake)); snake.st.ucMiscFlags=2;
    g_stEngineStructure.szLevelName="Ski_60";
    assert(!oso_ski_view_guard(&skier) && !oso_ski_view_guard(&snake));
    g_stEngineStructure.szLevelName="Astro_10"; owner=77;
    assert(oso_ski_view_axis(&owner) && owner==77);
    g_stEngineStructure.szLevelName="Ski_10"; paired=1;
    assert(!oso_ski_view_apply()); level="Ski_10";
}

static void reject(void)
{
    OsoVehicleFrame good=vehicle;
    vehicle.phase=1; assert(!oso_ski_view_apply());
    vehicle.phase=3; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.owner=0; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.pilot=5; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.passengers=2; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.id=36; assert(!oso_ski_view_apply());
    vehicle=good; ++vehicle.model; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.hp=1; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.axes[2]=0; assert(!oso_ski_view_apply());
    vehicle=good; vehicle.xyz[2]=NAN; assert(!oso_ski_view_apply());
    vehicle=good;
    --world_tick; assert(!oso_ski_view_apply()); ++world_tick;
    count=0; assert(!oso_ski_view_apply());
    count=2; rows[1].id=27; assert(!oso_ski_view_apply()); count=1;
    rows[0].id=37; assert(!oso_ski_view_apply()); rows[0].id=21;
    rows[0].flags=2; assert(!oso_ski_view_apply()); rows[0].flags=6;
    rows[0].model[0]='x'; assert(!oso_ski_view_apply()); rows[0].model[0]='M';
    rows[0].family[0]='x'; assert(!oso_ski_view_apply()); rows[0].family[0]='S';
    snake.st.ucMiscFlags|=GAM_C_DesactivateAtAll;
    assert(!oso_ski_view_apply()); snake.st.ucMiscFlags=2;
    ++snake.st.otObjectFamilyType; assert(!oso_ski_view_apply()); --snake.st.otObjectFamilyType;
    snake.overlay=1; assert(!oso_ski_view_apply()); snake.overlay=0;
    npc=snake; npc.st.h_SuperObject=&npc; npc.hFatherDyn=&root; skier.hNextBrotherDyn=&npc;
    assert(!oso_ski_view_apply()); skier.hNextBrotherDyn=NULL;
    GAM_g_hMainCharacterSO=&skier; assert(!oso_ski_view_apply()); GAM_g_hMainCharacterSO=heroes+1;
    assert(!wakes && !refreshes && !poses && !oso_ski_view_subject(2));
    refuse=1; assert(!oso_ski_view_apply() && wakes==1 && !refreshes); refuse=0;
    assert(oso_ski_view_hide(&skier) && !oso_ski_view_hide(heroes+1));
}

static void ride(void)
{
    uint32_t owner;
    OsoSkiDraw borrowed;
    char receipt[160];
#ifdef _WIN32
    /* The Windows CRT tmpfile() tries to write to the drive root. */
    char *name=_tempnam(NULL,"ski");
    FILE *log=name ? fopen(name,"w+bD") : NULL;
    free(name);
#else
    FILE *log=tmpfile();
#endif
    assert(log);
    partial=1;
    assert(oso_ski_view_apply() && refreshes==2 && poses==1 && frame[0]==9);
    assert(info[0].sector==&there && info[1].sector==&here);
    assert(global[0].v[0].xZ==-1 && global[0].v[2].xY==-1 && global[1].v[1].xY==1);
    for (int i=0;i<2;i++)
        assert(dyn[i].dirty && !memcmp(global+i,&dyn[i].pose,sizeof global[i]));
    assert(oso_ski_view_axis(&owner) && owner==UINT32_MAX);
    assert(!oso_ski_view_hide(&skier) && !oso_ski_view_hide(&snake));
    for (int i=0;i<4;i++) {
        assert(oso_ski_view_subject(i+1)==(i<3 ? &skier : NULL));
        assert(oso_ski_view_hide(heroes+i)==(i<3));
        assert(heroes[i].st.ucHitPoints==91 && oso_player_actor(i+1)==heroes+i);
    }
    assert(GAM_g_hMainCharacterSO==heroes+1 && snake.st.ucHitPoints==7);
    borrowed=oso_ski_view_draw_begin();
    assert(!snake.ulFlags && !skier.ulFlags);
    oso_ski_view_draw_end(oso_ski_view_draw_begin());
    assert(!snake.ulFlags && !skier.ulFlags);
    snake.ulFlags|=16;
    oso_ski_view_draw_end(borrowed);
    assert(snake.ulFlags==18 && skier.ulFlags==2);
    frame[0]=14;
    global[0].p.xX=global[1].p.xZ=100;
    assert(oso_ski_view_apply() && poses==1 && frame[0]==14 && refreshes==4);
    oso_ski_view_receipt(log);
    paired=0;
    assert(!oso_ski_view_axis(&owner) && !owner && !oso_ski_view_subject(2));
    oso_ski_view_receipt(log);
    rewind(log);
    assert(fgets(receipt,sizeof receipt,log));
    assert(!strcmp(receipt,"SKI_VIEW 1 2 2 2 7 4294967295 27 -2 7.5 31 21 4 5 6\n"));
    assert(!fgets(receipt,sizeof receipt,log));
    fclose(log);
    paired=1;
    sequence=1; assert(!oso_ski_view_axis(&owner)); sequence=0;
    held=1; assert(!oso_ski_view_subject(2)); held=0;
    paused=1; assert(!oso_ski_view_axis(&owner)); paused=0;
    scene=1; assert(!oso_ski_view_hide(heroes+1)); scene=0;
    wipe=1; assert(!oso_ski_view_subject(2)); wipe=0;
    retry=1; assert(!oso_ski_view_subject(1)); retry=0;
    stalled=1; assert(!oso_ski_view_axis(&owner)); stalled=0;
    info[1].sector=&there; assert(!oso_ski_view_subject(2)); info[1].sector=&here;
    dead=2; assert(!oso_ski_view_axis(&owner)); dead=0;
    ++vehicle.owner; assert(!oso_ski_view_subject(2)); --vehicle.owner;
    ++rows[0].pos.xX; assert(!oso_ski_view_apply()); --rows[0].pos.xX;
    vehicle.pilot=1; vehicle.passengers=6; assert(!oso_ski_view_apply());
    vehicle.pilot=2; vehicle.passengers=5; assert(oso_ski_view_apply());
    lease[1]+=UINT64_C(1)<<32;
    assert(!oso_ski_view_rider(2) && !oso_ski_view_axis(&owner));
    paired=0; assert(!oso_ski_view_apply()); paired=1;
    assert(!oso_ski_view_apply());
    ++epoch;
    assert(oso_ski_view_apply() && oso_ski_view_axis(&owner));
    ++epoch;
    assert(!oso_ski_view_subject(2) && !oso_ski_view_axis(&owner));
}

static void passenger(void)
{
    uint32_t owner=9;
    setup(0);
    assert(oso_ski_view_map()==36 && oso_ski_view_guard(&snake));
    vehicle.pilot=1; vehicle.owner=77; vehicle.passengers=2;
    frame[0]=1; events=1;
    assert(oso_ski_view_apply() && frame[0]==1);
    assert(oso_ski_view_subject(2)==&skier && !oso_ski_view_axis(&owner) && !owner);
    ++lease[0];
    assert(!oso_ski_view_subject(2) && !oso_ski_view_apply());
    vehicle.tick=world_tick=++tick;
    dead=2; vehicle.passengers=4;
    assert(oso_ski_view_apply() && oso_ski_view_subject(3)==&skier);
    assert(!oso_ski_view_subject(2) && !oso_ski_view_axis(&owner));
    dead=0; roster=14;
    assert(!oso_ski_view_subject(3)); roster=15;
    ++tick;
    assert(!oso_ski_view_apply() && !oso_ski_view_axis(&owner));
    assert(!oso_ski_view_hide(heroes) && oso_ski_view_hide(&skier));
    vehicle=(OsoVehicleFrame){0}; vehicle.tick=world_tick=tick;
    count=0;
    vehicle.hp=1; assert(!oso_ski_view_apply()); vehicle.hp=0;
    assert(oso_ski_view_apply() && oso_ski_view_axis(&owner) && !owner);
    assert(!oso_ski_view_subject(1) && !oso_ski_view_hide(heroes));
    assert(oso_ski_view_hide(&skier) && !oso_ski_view_hide(&snake));
    oso_ski_view_reset();
    assert(!oso_ski_view_axis(&owner) && !oso_ski_view_subject(2));
}

int main(void)
{
    setup(1);
    guards();
    reject();
    ride();
    passenger();
    puts("PASS guest ski view");
    return 0;
}
