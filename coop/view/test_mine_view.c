/* Isolated graphical guest. Supply committed frames directly so the test
 * does not depend on the relay/decoder rollout for the new Mine tuple. */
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
typedef struct { HIE_tdstSuperObject *sector; } Sector;
typedef struct {
    Standard *h_StandardGame;
    Sector *h_SectInfo;
    DNM_tdstDynamics *h_Dynam;
    unsigned *h_3dData;
} tdstEngineObject;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    POS_tdstCompletePosition *hGlobalMatrix,*hLocalMatrix;
    unsigned long ulFlags;
    int overlay;
    tdstEngineObject *obj;
};
typedef struct { long id; } OsoEntity;
static HIE_tdstSuperObject world,dormant,father,here,there,ship,other,hero[4],*seat[4];
static HIE_tdstSuperObject *gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&dormant;
static HIE_tdstSuperObject *SECT_hFatherSector=&father;
static POS_tdstCompletePosition parent,global,relative;
static Standard fixed,adults[4],duplicate;
static Sector info;
static DNM_tdstDynamics dyn;
static unsigned frame,wakes,refreshes,poses,events;
static tdstEngineObject obj={&fixed,&info,&dyn,&frame},avatars[4],copy;
static struct {
    int eEngineMode;
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure={E_EM_ModePlaying,"Mine_10",hero+1,NULL};
#define GAM_g_hMainCharacterSO g_stEngineStructure.g_hMainActor
static int GAM_g_bInGameMenu,GAM_g_bEngineFrozen;
static int local=2,dead,scene,wipe,retry,paused,stalled,held,sequence,no_sector,refuse;
static unsigned roster=15,positions=15;
static const char *level="mine_10";
static uint64_t lease[4]={1,UINT64_C(0x100000002),3,4};
static unsigned long tick=21,world_tick=21,epoch=12;
static OsoVehicleFrame vehicle;
static int paired=1,world_ok=1;
static long row;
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
static void *oso_player_actor(int n)
{
    assert(n>=1 && n<=4);
    return (roster&(1u<<(n-1))) ? seat[n-1] : NULL;
}
static uint64_t oso_actor_generation(int n){return oso_player_actor(n) ? lease[n-1] : 0;}
static int oso_position(int n,float *p)
{
    p[0]=p[1]=p[2]=0;
    return !!(positions&(1u<<(n-1)));
}
static Standard *oso_std(HIE_tdstSuperObject *so)
{
    return so && so->obj ? so->obj->h_StandardGame : NULL;
}
static int oso_coord(double v){return v>=-1e6 && v<=1e6;}
static const OsoVehicleFrame *oso_vehicle_frame(unsigned long t)
{
    return paired && t && t==vehicle.tick ? &vehicle : NULL;
}
static const char *oso_world_line(void){return world_ok ? "WORLD" : NULL;}
static int oso_decode_world(const char *line,OsoEntity *out,long hp[2],unsigned long *stamp,
                            long *n,long *partial)
{
    if (!line || strcmp(line,"WORLD") || row<0) return 0;
    *stamp=world_tick;
    *n=!!row;
    out[0].id=row;
    *partial=1;
    hp[0]=hp[1]=91;
    return 1;
}
#define HIE_fn_hGetSuperObjectObject(so) ((so)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) ((so)->hGlobalMatrix)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->overlay)
#define HIE_fn_vValidateGlobalMatrix(so) assert((so)==&ship)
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
static HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *root,
                                                              MTH3D_tdstVector *p)
{
    assert(root==&father);
    return no_sector ? NULL : p->xX<0 ? &there : &here;
}
static void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *so,MTH3D_tdstVector *p)
{
    assert(so==&ship);
    if (!refuse) info.sector=SECT_fn_hResearchInWhatSectorIAm(&father,p);
}
static void fn_vForceActiveAnObject(tdstEngineObject *o)
{
    assert(o==&obj && ship.hFatherDyn==&dormant && dormant.hFirstElementDyn==&ship);
    dormant.hFirstElementDyn=NULL;
    world.hFirstElementDyn=&ship;
    ship.hFatherDyn=&world;
    fixed.ucMiscFlags|=GAM_C_Active;
    ++wakes;
}
static void oso_view_refresh(HIE_tdstSuperObject *so)
{
    assert(so==&ship && !memcmp(&global,&relative,sizeof global));
    ++refreshes;
}
static void oso_view_pose(HIE_tdstSuperObject *so,unsigned yaw,unsigned anim)
{
    int next=oso_anim_correction(anim,42,frame,18,events);
    assert(so==&ship && !yaw);
    if (next>=0) frame=(unsigned)next;
    ++poses;
}
#include "oso_mine_view.h"

static void setup(void)
{
    oso_mine_view_reset();
    world.hGlobalMatrix=&parent;
    dormant.hFirstElementDyn=&ship;
    ship.hFatherDyn=&dormant;
    ship.hGlobalMatrix=&global;
    ship.hLocalMatrix=&relative;
    ship.ulFlags=HIE_C_Flag_ulHidden;
    ship.obj=&obj;
    fixed=(Standard){18,14,18,GAM_C_Activable,7,&ship};
    for (int i=0;i<4;i++) {
        seat[i]=hero+i;
        hero[i].obj=avatars+i;
        avatars[i].h_StandardGame=adults+i;
        adults[i]=(Standard){0,0,0,GAM_C_Active,91,hero+i};
        if (i+1!=local) {
            adults[i].otObjectPersonalType=1000+i;
            adults[i].ucMiscFlags|=GAM_C_Always;
        }
    }
    vehicle=(OsoVehicleFrame){tick,19,14,18,2,2,UINT32_MAX,5,{-2,7.5f,31},
                              {0,0,-32767,32767,0,0},oso_pack_anim(42,9,18),60,60};
}

static void guards(void)
{
    uint32_t owner=77;
    paired=0; level="Poloc_40";
    assert(oso_mine_view_map()==19 && oso_mine_view_guard(&ship));
    assert(!oso_mine_view_guard(NULL) && !oso_mine_view_guard(hero+1));
    assert(!oso_mine_view_axis(&owner) && !owner && !oso_mine_view_apply());
    g_stEngineStructure.g_hNextMainActor=&ship;
    oso_mine_view_suppress_promotion();
    assert(!g_stEngineStructure.g_hNextMainActor && GAM_g_hMainCharacterSO==hero+1);
    g_stEngineStructure.g_hNextMainActor=&other;
    oso_mine_view_suppress_promotion();
    assert(g_stEngineStructure.g_hNextMainActor==&other);
    g_stEngineStructure.g_hNextMainActor=NULL;
    fixed.otObjectFamilyType=13;
    assert(!oso_mine_view_guard(&ship));
    fixed.otObjectFamilyType=14;
    local=0; assert(!oso_mine_view_guard(&ship) && !oso_mine_view_hide(&ship)); local=2;
    g_stEngineStructure.eEngineMode=0; assert(!oso_mine_view_map());
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    g_stEngineStructure.szLevelName="Rodeo_10"; owner=77;
    assert(!oso_mine_view_guard(&ship) && oso_mine_view_axis(&owner) && owner==77);
    paired=1; level="Rodeo_10"; assert(!oso_mine_view_apply());
    g_stEngineStructure.szLevelName="Mine_10"; assert(!oso_mine_view_apply());
    level="mine_10";
}

static void reject(void)
{
    OsoVehicleFrame good=vehicle;
#define BAD(field,value) do { vehicle.field=(value); assert(!oso_mine_view_apply()); vehicle=good; } while (0)
    BAD(phase,0); BAD(phase,1); BAD(phase,3);
    BAD(id,27); BAD(family,13); BAD(model,17);
    BAD(pilot,0); BAD(pilot,5); BAD(owner,0); BAD(passengers,2); BAD(passengers,16);
    BAD(hp,61); BAD(maxhp,61); BAD(maxhp,0);
    BAD(axes[2],0); BAD(axes[2],-32768); BAD(xyz[0],NAN); BAD(xyz[2],1e7f);
#undef BAD
    epoch=0; assert(!oso_mine_view_apply()); epoch=12;
    world_ok=0; assert(!oso_mine_view_apply()); world_ok=1;
    --world_tick; assert(!oso_mine_view_apply()); ++world_tick;
    row=-1; assert(!oso_mine_view_apply());
    row=19; assert(!oso_mine_view_apply()); row=23;
    positions=3; assert(!oso_mine_view_apply()); positions=15;
    lease[2]=0; assert(!oso_mine_view_apply()); lease[2]=3;
    seat[0]=hero+2; assert(!oso_mine_view_apply()); seat[0]=hero;
    seat[3]=&ship; assert(!oso_mine_view_apply()); seat[3]=hero+3;
    roster=14; assert(!oso_mine_view_apply()); roster=15;
    dead=4; assert(!oso_mine_view_apply()); dead=0;
    g_stEngineStructure.g_hNextMainActor=&ship; assert(!oso_mine_view_apply());
    oso_mine_view_suppress_promotion();
    GAM_g_hMainCharacterSO=&ship; assert(!oso_mine_view_apply()); GAM_g_hMainCharacterSO=hero+1;
    adults[1].ucMiscFlags|=GAM_C_Always; assert(!oso_mine_view_apply());
    adults[1].ucMiscFlags=GAM_C_Active;
    fixed.ucMiscFlags=GAM_C_Always|GAM_C_Activable; assert(!oso_mine_view_apply());
    fixed.ucMiscFlags=GAM_C_DesactivateAtAll|GAM_C_Activable; assert(!oso_mine_view_apply());
    fixed.ucMiscFlags=0; assert(!oso_mine_view_apply()); fixed.ucMiscFlags=GAM_C_Activable;
    fixed.h_SuperObject=&other; assert(!oso_mine_view_apply()); fixed.h_SuperObject=&ship;
    ++fixed.otObjectModelType; assert(!oso_mine_view_apply()); --fixed.otObjectModelType;
    ship.overlay=1; assert(!oso_mine_view_apply()); ship.overlay=0;
    ship.hFatherDyn=&other; assert(!oso_mine_view_apply()); ship.hFatherDyn=&dormant;
    obj.h_3dData=NULL; assert(!oso_mine_view_apply()); obj.h_3dData=&frame;
    other=ship; copy=obj; duplicate=fixed;
    other.obj=&copy; copy.h_StandardGame=&duplicate; duplicate.h_SuperObject=&other;
    other.hFatherDyn=&world; duplicate.ucMiscFlags=GAM_C_Active;
    world.hFirstElementDyn=&other; assert(!oso_mine_view_apply()); world.hFirstElementDyn=NULL;
    no_sector=1; assert(!oso_mine_view_apply()); no_sector=0;
    assert(!wakes && !refreshes && !poses && !oso_mine_view_subject(2));
    refuse=1; assert(!oso_mine_view_apply() && wakes==1 && !refreshes); refuse=0;
    assert(oso_mine_view_hide(&ship) && !oso_mine_view_hide(hero+1));
}

static void flight(void)
{
    uint32_t owner;
    OsoMineDraw borrowed;
    char receipt[160];
#ifdef _WIN32
    char *name=_tempnam(NULL,"p43");
    FILE *log=name ? fopen(name,"w+bD") : NULL;
    free(name);
#else
    FILE *log=tmpfile();
#endif
    assert(log && oso_mine_view_apply());
    assert(wakes==1 && refreshes==1 && poses==1 && frame==9 && info.sector==&there);
    assert(global.v[0].xZ==-1 && global.v[1].xX==1 && global.v[2].xY==-1);
    assert(dyn.dirty && !memcmp(&dyn.pose,&global,sizeof global));
    assert(oso_mine_view_axis(&owner) && owner==UINT32_MAX && !oso_mine_view_hide(&ship));
    for (int i=0;i<4;i++) {
        assert(oso_mine_view_subject(i+1)==(i<3 ? &ship : NULL));
        assert(oso_mine_view_hide(hero+i)==(i<3));
        assert(oso_player_actor(i+1)==hero+i && adults[i].ucHitPoints==91 && !hero[i].ulFlags);
    }
    assert(!oso_mine_view_subject(0) && !oso_mine_view_subject(5));
    assert(oso_mine_view_hide(&other)); /* stale second #19 */
    duplicate.otObjectFamilyType=13;
    assert(!oso_mine_view_hide(&other) && !oso_mine_view_hide(NULL));
    borrowed=oso_mine_view_draw_begin();
    assert(!ship.ulFlags);
    oso_mine_view_draw_end(oso_mine_view_draw_begin());
    assert(!ship.ulFlags);
    ship.ulFlags|=16;
    oso_mine_view_draw_end(borrowed);
    assert(ship.ulFlags==18 && GAM_g_hMainCharacterSO==hero+1 && fixed.ucHitPoints==7);
    frame=14; global.p.xX=100;
    assert(oso_mine_view_apply() && poses==1 && frame==14 && refreshes==2);
    oso_mine_view_receipt(log);
    paired=0;
    assert(!oso_mine_view_axis(&owner) && !owner && !oso_mine_view_subject(2));
    oso_mine_view_receipt(log);
    rewind(log);
    assert(fgets(receipt,sizeof receipt,log));
    assert(!strcmp(receipt,"MINE_VIEW 21 2 2 2 7 4294967295 19 -2 7.5 31 60 60\n"));
    assert(!fgets(receipt,sizeof receipt,log));
    fclose(log);
    paired=1;
    scene=1; assert(!oso_mine_view_hide(hero+1) && !oso_mine_view_subject(2)); scene=0;
    sequence=1; assert(!oso_mine_view_axis(&owner)); sequence=0;
    paused=1; assert(!oso_mine_view_subject(1)); paused=0;
    held=1; assert(!oso_mine_view_subject(2)); held=0;
    stalled=1; assert(!oso_mine_view_axis(&owner)); stalled=0;
    retry=1; assert(!oso_mine_view_subject(2)); retry=0;
    wipe=1; assert(!oso_mine_view_subject(3)); wipe=0;
    dead=2; assert(!oso_mine_view_axis(&owner)); dead=0;
    info.sector=&here; assert(!oso_mine_view_subject(2)); info.sector=&there;
    gp_stDynamicWorld=&other; assert(!oso_mine_view_subject(1)); gp_stDynamicWorld=&world;
    ++fixed.otObjectFamilyType; assert(!oso_mine_view_subject(1)); --fixed.otObjectFamilyType;
    --vehicle.owner; assert(!oso_mine_view_subject(2) && !oso_mine_view_apply()); ++vehicle.owner;
    assert(oso_mine_view_apply());
    lease[1]+=UINT64_C(1)<<32;
    assert(!oso_mine_view_subject(2) && !oso_mine_view_axis(&owner));
    paired=0; assert(!oso_mine_view_apply()); paired=1;
    assert(!oso_mine_view_apply() && !oso_mine_view_hide(hero+1));
    ++epoch; assert(oso_mine_view_apply() && oso_mine_view_axis(&owner));
    ++epoch; assert(!oso_mine_view_subject(2) && !oso_mine_view_axis(&owner));
}

static void observers_and_release(void)
{
    uint32_t owner=8;
    vehicle.tick=world_tick=++tick;
    vehicle.pilot=3; vehicle.owner=77; vehicle.passengers=10; vehicle.hp=54;
    roster=14; frame=14; events=1;
    assert(oso_mine_view_apply() && frame==14);
    assert(oso_mine_view_subject(2)==&ship && !oso_mine_view_axis(&owner) && !owner);
    assert(!oso_mine_view_hide(hero) && oso_mine_view_hide(hero+3));
    ++lease[2];
    assert(!oso_mine_view_subject(2) && !oso_mine_view_apply());
    vehicle.tick=world_tick=++tick;
    dead=2; vehicle.passengers=8;
    assert(oso_mine_view_apply() && oso_mine_view_subject(4)==&ship);
    assert(!oso_mine_view_subject(2) && !oso_mine_view_axis(&owner));
    assert(!oso_mine_view_hide(hero+1) && oso_mine_view_hide(hero+2));
    ++lease[1]; assert(!oso_mine_view_subject(3) && !oso_mine_view_apply());
    vehicle.tick=world_tick=++tick;
    dead=0; vehicle.pilot=2; vehicle.passengers=12; vehicle.hp=0;
    vehicle.xyz[0]=20;
    assert(oso_mine_view_apply() && info.sector==&here && oso_mine_view_subject(2)==&ship);
    assert(!oso_mine_view_axis(&owner) && !owner && oso_mine_view_hide(hero+1));
    assert(fixed.ucHitPoints==7 && adults[1].ucHitPoints==91);
    ++tick;
    assert(!oso_mine_view_apply() && !oso_mine_view_axis(&owner));
    assert(!oso_mine_view_subject(2) && oso_mine_view_hide(&ship));
    vehicle=(OsoVehicleFrame){0}; vehicle.tick=world_tick=tick; row=19;
    vehicle.hp=1; assert(!oso_mine_view_apply()); vehicle.hp=0;
    vehicle.axes[1]=1; assert(!oso_mine_view_apply()); vehicle.axes[1]=0;
    assert(oso_mine_view_apply() && oso_mine_view_axis(&owner) && !owner);
    assert(!oso_mine_view_subject(2) && !oso_mine_view_hide(hero+1) && oso_mine_view_hide(&ship));
    vehicle.tick=world_tick=--tick;
    assert(!oso_mine_view_apply() && !oso_mine_view_axis(&owner));
    oso_mine_view_reset();
    assert(!oso_mine_view_subject(2) && !oso_mine_view_axis(&owner));
    assert(GAM_g_hMainCharacterSO==hero+1 && !g_stEngineStructure.g_hNextMainActor);
}

int main(void)
{
    setup();
    guards();
    reject();
    flight();
    observers_and_release();
    puts("PASS guest Mine_10 ship view");
    return 0;
}
