/* Isolated WGL adapter fixture. Supply the committed companion directly;
 * exercise the real camera borrow/return and PLATFORM basis helpers. */
#include <assert.h>
#include "../net/oso_vehicle.h"
#include "../world/oso_platform.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

#define OSO_RAZOR_VIEW_TEST
#define OSO_CAMERA_FIXTURE
enum { E_EM_ModePlaying=1, GAM_C_DesactivateAtAll=1, GAM_C_Active=4, GAM_C_Always=16,
       HIE_C_ulActor=2, HIE_C_ulPO=8, C_wTdO_PhysicalObject=0, OSO_ENTITY_CAP=2 };
typedef struct Actor HIE_tdstSuperObject;
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct {
    MTH3D_tdstVector p;
    struct { MTH3D_tdstVector stCol_0,stCol_1,stCol_2; } stRotationMatrix;
} POS_tdstCompletePosition;
typedef struct {
    MTH3D_tdstVector m_stLinear;
    struct { MTH3D_tdstVector m_stAxis; } m_stAngular;
} Move;
typedef struct { Move m_stAbsoluteCurrPosition,m_stAbsolutePrevPosition,m_stAbsoluteCurrSpeed; }
    DNM_tdstReport;
typedef struct {
    struct { DNM_tdstReport *report; POS_tdstCompletePosition current,prev; } m_tdstDynamicsBaseBlock;
    int m_tdstDynamicsAdvancedBlock;
    struct { POS_tdstCompletePosition absolute,prevprev; } m_tdstDynamicsComplexBlock;
} DNM_tdstDynamics;
#define DNM_M_bDynamicsIsAdvancedSize(d) 1
#define DNM_M_bDynamicsIsComplexSize(d) 1
#define DNM_M_p_stDynamicsGetReport(d) ((d)->m_tdstDynamicsBaseBlock.report)
#define DNM_M_p_stDynamicsGetCurrentMatrix(d) (&(d)->m_tdstDynamicsBaseBlock.current)
#define DNM_M_p_stDynamicsGetPreviousMatrix(d) (&(d)->m_tdstDynamicsBaseBlock.prev)
#define DNM_M_p_stDynamicsGetAbsolutePreviousMatrix(d) (&(d)->m_tdstDynamicsComplexBlock.absolute)
#define DNM_M_p_stDynamicsGetPrevPreviousMatrix(d) (&(d)->m_tdstDynamicsComplexBlock.prevprev)
typedef struct { DNM_tdstDynamics *p_stDynamics; } Dynam;
typedef struct { int xNbPoints,xNbElements; void *d_stListOfPoints; } GEO_tdstGeometricObject;
typedef struct { int xNbLodDefinitions; GEO_tdstGeometricObject **d_p_stLodDefinitions; }
    GEO_tdstVisualSet;
typedef struct { GEO_tdstVisualSet *_hVisualSet; void *_hBoundingVolume; } PO_tdstPhysicalObject;
typedef struct {
    void *p_stCustomZoom,*h_Target;
    unsigned uwChannelNumber,wTypeOfTarget;
} tdstObjectsTableElement;
typedef struct { unsigned wNumberOfElement; tdstObjectsTableElement *d_stObjectsTable; }
    Table,*tdxHandleToObjectsTablesList;
typedef struct { Table *h_InitialObjectsTable; } Data;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints,custom;
    HIE_tdstSuperObject *h_SuperObject;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { HIE_tdstSuperObject *sector; } Sector;
typedef struct {
    Standard *st;
    Sector *h_SectInfo;
    Dynam *h_Dynam;
    Data *h_3dData;
} tdstEngineObject;
struct Actor {
    unsigned long ulTypeOfLinkedObject,ulFlags;
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    void *hGlobalMatrix,*hLocalMatrix;
    long lLastComputeFrame,lDrawModeMask;
    float fTransparenceLevel;
    struct { void *p_Void; } hLinkedObject;
};
typedef struct { long id; } OsoEntity;
typedef struct { HIE_tdstSuperObject *hSuperObjectTargeted; } Binding,*MS_tdxHandleToInternalCineinfo;
typedef struct { Binding *hCurrent,*hWork,*hVisibility; } Info,*MS_tdxHandleToCineinfo;
typedef struct { int bValid; HIE_tdstSuperObject *hCamera; } View,*tdxHandleToViewportManagement;
static HIE_tdstSuperObject world,cold,root,here,there,ship,prop,other,hero[4],camera;
static HIE_tdstSuperObject *gp_stDynamicWorld=&world,*gp_stInactiveDynamicWorld=&cold;
static HIE_tdstSuperObject *SECT_hFatherSector=&root,*CAM_g_hOldTargetedPerso;
static Binding current,work,visibility={&prop};
static Info mock_info={&current,&work,&visibility};
static View view={1,&camera};
static POS_tdstCompletePosition global,relative;
static Sector sector={&here};
static DNM_tdstDynamics native;
static Dynam motion={&native};
static GEO_tdstGeometricObject mesh={19,2,&mesh},*geometry=&mesh;
static GEO_tdstVisualSet visual={1,&geometry};
static PO_tdstPhysicalObject body={&visual,&geometry};
static tdstObjectsTableElement element={NULL,&body,255,0};
static Table table={36,&element};
static Data data={&table};
static Standard fixed={23,17,22,0,9,0x60000000,&ship},film={51,31,40,4,0,0,&prop},adults[4],copy;
static tdstEngineObject obj={&fixed,&sector,&motion,&data},movie={&film,NULL,NULL,NULL},avatars[4],dup;
static struct {
    int eEngineMode;
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
    View *a_hViewportArray;
} g_stEngineStructure={1,"Rhop_10",NULL,NULL,&view};
#define GAM_g_hMainCharacterSO g_stEngineStructure.g_hMainActor
#define M_GetMSHandle(so,type) (&mock_info)
#define HIE_fn_hGetSuperObjectObject(so) ((so)->hLinkedObject.p_Void)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->ulFlags&32)
#define HIE_fn_lGetSuperObjectDrawMask(so) ((so)->lDrawModeMask)
#define HIE_fn_vValidateGlobalMatrix(so) ((so)->lLastComputeFrame=42)
#define fn_p_stDynamGetDynamics(h) ((h)->p_stDynamics)
#define fn_h_SectInfoGetCurrentSector(s) ((s)->sector)
#define fn_vSectInfoSetCurrentSector(s,x) ((s)->sector=(x))
#define POS_fn_p_stGetTranslationVector(m) (&(m)->p)
static int GAM_g_bInGameMenu,GAM_g_bEngineFrozen,oso_view_slot;
static void *oso_view_actors[4];
static unsigned local,roster,dead,positions=15,alive=15,draws,follows,returns;
static int scene,retry,stalled,paused,held,sequence,wipe,no_sector,paired=1,world_ok=1;
static long row=52;
static const char *level="rhop_10";
static unsigned long tick=21,world_tick=21,epoch=3;
static uint64_t lease[4]={1,2,UINT64_C(0x100000003),4};
static OsoVehicleFrame vehicle;
static int oso_seat(void){return (int)local;}
static int oso_dead(void){return (int)dead;}
static unsigned oso_roster(void){return roster;}
static int oso_team_wipe(void){return wipe;}
static int oso_scene_active(void){return scene;}
static int oso_control_sequence(void){return sequence;}
static int oso_reconnecting(void){return retry;}
static int oso_link_stalled(void){return stalled;}
static int oso_party_paused(void){return paused;}
static int oso_encounter_held(void){return held;}
static const char *oso_level(void){return level;}
static unsigned long oso_snapshot_tick(void){return tick;}
static unsigned long oso_snapshot_epoch(void){return epoch;}
static void *oso_player_actor(unsigned n)
{
    assert(n>=1 && n<=4);
    return roster&(1u<<(n-1)) ? oso_view_actors[n-1] : NULL;
}
static uint64_t oso_actor_generation(unsigned n){return oso_player_actor(n) ? lease[n-1] : 0;}
static int oso_position(unsigned n,float *p)
{
    p[0]=p[1]=p[2]=0;
    return !!(positions&(1u<<(n-1)));
}
static int oso_health(unsigned n,int *max)
{
    *max=100;
    return alive&(1u<<(n-1)) ? 91 : 0;
}
static Standard *oso_std(HIE_tdstSuperObject *so)
{
    tdstEngineObject *o=so && so->ulTypeOfLinkedObject==2 ? HIE_fn_hGetSuperObjectObject(so) : NULL;
    return o ? o->st : NULL;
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
    *stamp=world_tick; *n=!!row; out[0].id=row; *partial=1;
    hp[0]=hp[1]=91;
    return 1;
}
static void POS_fn_vSetIdentityMatrix(POS_tdstCompletePosition *m){memset(m,0,sizeof *m);}
static void POS_fn_vSetTranslationVector(POS_tdstCompletePosition *m,MTH3D_tdstVector *to){m->p=*to;}
static void POS_fn_vSetRotationMatrix(POS_tdstCompletePosition *m,MTH3D_tdstVector *x,
                                      MTH3D_tdstVector *y,MTH3D_tdstVector *z)
{
    m->stRotationMatrix.stCol_0=*x;
    m->stRotationMatrix.stCol_1=*y;
    m->stRotationMatrix.stCol_2=*z;
}
static HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *r,
                                                              MTH3D_tdstVector *p)
{
    assert(r==&root);
    return no_sector ? NULL : p->xX<0 ? &there : &here;
}
static void HIE_fn_vSendCharacterModulesToViewPort(void *vp,HIE_tdstSuperObject *so,long mask)
{
    POS_tdstCompletePosition *m=so->hGlobalMatrix;
    assert(vp==&view && mask==123 && so!=&ship && so!=&prop && so->ulTypeOfLinkedObject==8);
    assert(!so->hFatherDyn && !so->ulFlags && so->hLinkedObject.p_Void==&body);
    assert(so->lLastComputeFrame==42 && m==so->hLocalMatrix && so->lDrawModeMask==37);
    assert(m->p.xX==vehicle.xyz[0] && m->p.xY==7.5f && m->p.xZ==31);
    assert(m->stRotationMatrix.stCol_0.xZ==-1 && m->stRotationMatrix.stCol_1.xY==-1 &&
           m->stRotationMatrix.stCol_2.xX==-1);
    ++draws;
}
static unsigned oso_camera_living(void){return 0;}
static unsigned oso_host_camera_targets(HIE_tdstSuperObject *so){(void)so;return 0;}
static unsigned submitted;
static int acquired_input;
static void oso_send(unsigned mask,int acquired){submitted=mask;acquired_input=acquired;}
static void CAM_fn_vUpdateTargetPosition(Info *i)
{
    assert(i==&mock_info && work.hSuperObjectTargeted==hero+local-1);
    ++returns;
}
static void CAM_fn_vCameraManagement(void)
{
    POS_tdstCompletePosition *m=ship.hGlobalMatrix;
    DNM_tdstDynamics *d=motion.p_stDynamics;
    if (GAM_g_hMainCharacterSO==hero+local-1) {
        assert(!vehicle.phase || !paired);
        return;
    }
    assert(GAM_g_hMainCharacterSO==&ship && current.hSuperObjectTargeted==&ship);
    assert(visibility.hSuperObjectTargeted==&prop && ship.lLastComputeFrame==42);
    assert(sector.sector==&there && m->p.xX==-2 && m->p.xY==7.5f && m->p.xZ==31);
    assert(m->stRotationMatrix.stCol_0.xZ==-1 && m->stRotationMatrix.stCol_1.xX==1 &&
           m->stRotationMatrix.stCol_2.xY==-1);
    assert(d!=&native && DNM_M_p_stDynamicsGetCurrentMatrix(d)->p.xX==-2);
    assert(DNM_M_p_stDynamicsGetReport(d)->m_stAbsoluteCurrPosition.m_stLinear.xY==7.5f);
    assert(DNM_M_p_stDynamicsGetReport(d)->m_stAbsoluteCurrSpeed.m_stAngular.m_stAxis.xX==1);
    DNM_M_p_stDynamicsGetReport(d)->m_stAbsoluteCurrPosition.m_stLinear.xY=400;
    work=current;
    CAM_g_hOldTargetedPerso=&ship;
    ++follows;
}
#include "oso_razor_view.h"
#include "oso_camera_follow.h"

static void setup(unsigned seat,unsigned mask)
{
    oso_razor_view_reset();
    local=seat; roster=mask; dead=0;
    GAM_g_hMainCharacterSO=CAM_g_hOldTargetedPerso=hero+seat-1;
    current.hSuperObjectTargeted=work.hSuperObjectTargeted=hero+seat-1;
    ship.hGlobalMatrix=&global; ship.hLocalMatrix=&relative;
    ship.ulFlags=2; ship.lDrawModeMask=37;
    ship.ulTypeOfLinkedObject=prop.ulTypeOfLinkedObject=2;
    ship.hLinkedObject.p_Void=&obj; prop.hLinkedObject.p_Void=&movie;
    world.hFirstElementDyn=&prop; prop.hFatherDyn=&world; prop.hNextBrotherDyn=NULL;
    cold.hFirstElementDyn=&ship; ship.hFatherDyn=&cold; fixed.ucMiscFlags=0;
    camera.hLinkedObject.p_Void=&camera;
    for (unsigned i=0;i<4;i++) {
        oso_view_actors[i]=hero+i;
        hero[i].ulTypeOfLinkedObject=2;
        hero[i].hLinkedObject.p_Void=avatars+i;
        avatars[i].st=adults+i;
        adults[i]=(Standard){i+1==seat ? 0 : 1000+(int)i,0,0,i+1==seat ? 4u : 20u,91,0,hero+i};
    }
    vehicle=(OsoVehicleFrame){tick,24,17,22,2,1,UINT32_MAX,mask&~1u,
                              {-2,7.5f,31},{0,0,-32767,32767,0,0},123,42,100};
}

static void reject(void)
{
    uint32_t owner=77;
    setup(2,15);
    level="Mine_10"; paired=0;
    assert(oso_razor_view_map()==24 && oso_razor_view_guard(&ship));
    assert(!oso_razor_view_guard(&prop) && !oso_razor_view_hide(&prop));
    assert(!oso_razor_view_apply() && !oso_razor_view_axis(&owner) && !owner);
    g_stEngineStructure.g_hNextMainActor=&prop;
    oso_razor_view_suppress_promotion(); assert(g_stEngineStructure.g_hNextMainActor==&prop);
    g_stEngineStructure.g_hNextMainActor=&ship;
    local=0; assert(!oso_razor_view_guard(&ship));
    retry=1; oso_razor_view_suppress_promotion();
    assert(!g_stEngineStructure.g_hNextMainActor && GAM_g_hMainCharacterSO==hero+1);
    retry=0; local=2; paired=1;
    assert(!oso_razor_view_apply());
    g_stEngineStructure.szLevelName="Mine_10"; owner=77;
    assert(!oso_razor_view_guard(&ship) && oso_razor_view_axis(&owner) && owner==77);
    g_stEngineStructure.szLevelName="Rhop_10"; level="rhop_10";
    OsoVehicleFrame good=vehicle;
#define BAD(field,value) do { vehicle.field=(value); assert(!oso_razor_view_apply()); vehicle=good; } while (0)
    BAD(phase,0); BAD(phase,1); BAD(phase,3); BAD(id,52); BAD(family,31); BAD(model,40);
    BAD(pilot,0); BAD(pilot,5); BAD(owner,0); BAD(passengers,1); BAD(passengers,16);
    BAD(hp,0); BAD(hp,101); BAD(maxhp,111); BAD(axes[2],0); BAD(axes[2],-32768);
    BAD(xyz[0],NAN); BAD(xyz[1],1e7f);
#undef BAD
    --world_tick; assert(!oso_razor_view_apply()); ++world_tick;
    row=24; assert(!oso_razor_view_apply()); row=-1; assert(!oso_razor_view_apply()); row=52;
    positions=7; assert(!oso_razor_view_apply()); positions=15;
    alive=14; assert(!oso_razor_view_apply()); alive=15;
    dead=8; assert(!oso_razor_view_apply()); dead=0;
    roster=14; assert(!oso_razor_view_apply()); roster=15;
    oso_view_actors[0]=hero+2; assert(!oso_razor_view_apply()); oso_view_actors[0]=hero;
    GAM_g_hMainCharacterSO=&ship; assert(!oso_razor_view_apply()); GAM_g_hMainCharacterSO=hero+1;
    fixed.ucMiscFlags=16; assert(!oso_razor_view_apply());
    fixed.ucMiscFlags=1; assert(!oso_razor_view_apply()); fixed.ucMiscFlags=0;
    fixed.h_SuperObject=&prop; assert(!oso_razor_view_apply()); fixed.h_SuperObject=&ship;
    fixed.otObjectModelType=40; assert(!oso_razor_view_apply()); fixed.otObjectModelType=22;
    ship.ulFlags=32; assert(!oso_razor_view_apply()); ship.ulFlags=2;
    table.wNumberOfElement=35; assert(!oso_razor_view_apply()); table.wNumberOfElement=36;
    element.wTypeOfTarget=5; assert(!oso_razor_view_apply()); element.wTypeOfTarget=0;
    visual.xNbLodDefinitions=0; assert(!oso_razor_view_apply()); visual.xNbLodDefinitions=1;
    mesh.xNbPoints=4; assert(!oso_razor_view_apply()); mesh.xNbPoints=19;
    other=ship; dup=obj; copy=fixed; other.hLinkedObject.p_Void=&dup;
    dup.st=&copy; copy.h_SuperObject=&other; other.hFatherDyn=&world;
    prop.hNextBrotherDyn=&other; assert(!oso_razor_view_apply()); prop.hNextBrotherDyn=NULL;
    cold.hFirstElementDyn=NULL; assert(!oso_razor_view_apply()); cold.hFirstElementDyn=&ship;
    no_sector=1; assert(!oso_razor_view_apply()); no_sector=0;
    assert(!draws && !follows && !oso_razor_view_physical());
}

static void flight(unsigned seat,unsigned mask)
{
    uint32_t owner=99;
    int pending=0;
    unsigned prior=seat,before=returns;
    setup(seat,mask);
    assert(oso_razor_view_apply() && !oso_razor_view_physical());
    assert(!oso_razor_view_axis(&owner) && owner==0);
    for (unsigned i=0;i<4;i++) {
        int member=!!(mask&(1u<<i));
        assert(oso_razor_view_hide(hero+i)==member);
        assert(oso_razor_view_subject(i+1)==(member ? &ship : NULL));
    }
    assert(!oso_razor_view_subject(0) && !oso_razor_view_subject(5));
    assert(oso_razor_view_hide(&ship) && !oso_razor_view_hide(&prop));
    unsigned calls=draws;
    oso_razor_view_send(&view,&here,123);
    assert(draws==calls);
    oso_razor_view_send(&view,&there,123);
    assert(draws==calls+1);
    assert(!oso_razor_view_camera(hero+seat-1,seat,NULL,&pending,&prior));
    assert(oso_razor_view_camera(hero+seat-1,seat,hero+seat-1,&pending,&prior) && pending);
    assert(GAM_g_hMainCharacterSO==hero+seat-1 && CAM_g_hOldTargetedPerso==hero+seat-1);
    assert(current.hSuperObjectTargeted==hero+seat-1 && work.hSuperObjectTargeted==hero+seat-1);
    assert(!fixed.ucMiscFlags && fixed.ucHitPoints==9 && fixed.custom==0x60000000);
    assert(ship.ulFlags==2 && !ship.lLastComputeFrame && ship.hFatherDyn==&cold);
    assert(ship.hGlobalMatrix==&global && ship.hLocalMatrix==&relative && sector.sector==&here);
    assert(motion.p_stDynamics==&native && !DNM_M_p_stDynamicsGetReport(&native));
    assert(oso_razor_view_apply() && oso_razor_view.following==seat);
    paired=0; assert(!oso_razor_view_subject(1) && !oso_razor_view_apply());
    assert(!oso_razor_view_axis(&owner) && !oso_razor_view_physical());
    assert(!oso_razor_view_camera(hero+seat-1,seat,hero+seat-1,&pending,&prior) && !prior);
    paired=1; --vehicle.owner; assert(!oso_razor_view_apply()); ++vehicle.owner;
    lease[0]+=UINT64_C(1)<<32; assert(!oso_razor_view_apply());
    vehicle.tick=world_tick=++tick;
    vehicle.pilot=seat; vehicle.passengers=mask&~(1u<<(seat-1)); vehicle.owner=76;
    assert(oso_razor_view_apply() && oso_razor_view_axis(&owner) && owner==76);
    assert(!oso_razor_view.following);
    stalled=1; assert(!oso_razor_view_axis(&owner) && !owner);
    oso_camera_submit(20,1);
    assert(submitted==20 && acquired_input);
    oso_camera_submit(0,1);
    assert(!submitted && acquired_input);
    stalled=0;
    GAM_g_bEngineFrozen=1;
    oso_camera_submit(20,1);
    assert(!submitted && !acquired_input);
    GAM_g_bEngineFrozen=0;
    scene=1; assert(!oso_razor_view_hide(&ship) && !oso_razor_view_subject(1)); scene=0;
    sequence=1; assert(!oso_razor_view_axis(&owner)); sequence=0;
    paused=1; assert(!oso_razor_view_subject(1)); paused=0;
    held=1; assert(!oso_razor_view_subject(1)); held=0;
    retry=1; assert(!oso_razor_view_subject(1)); retry=0;
    wipe=1; assert(!oso_razor_view_subject(1)); wipe=0;
    gp_stDynamicWorld=&other; assert(!oso_razor_view_subject(1)); gp_stDynamicWorld=&world;
    ++lease[seat-1]; assert(!oso_razor_view_subject(1) && !oso_razor_view_apply());
    ++epoch; assert(oso_razor_view_apply() && oso_razor_view_axis(&owner));
    pending=0; prior=seat;
    assert(oso_razor_view_camera(hero+seat-1,seat,hero+seat-1,&pending,&prior));
    vehicle=(OsoVehicleFrame){0}; vehicle.tick=world_tick=++tick; row=24;
    vehicle.axes[0]=1; assert(!oso_razor_view_apply()); vehicle.axes[0]=0;
    vehicle.hp=1; assert(!oso_razor_view_apply()); vehicle.hp=0;
    assert(oso_razor_view_apply() && oso_razor_view_physical());
    assert(oso_razor_view_axis(&owner) && !owner && !oso_razor_view_hide(hero+seat-1));
    assert(!oso_razor_view_camera(hero+seat-1,seat,hero+seat-1,&pending,&prior));
    assert(!prior && pending);
    if (pending && oso_razor_view_physical()) oso_camera_return(hero+seat-1);
    assert(returns==before+1);
    vehicle.tick=world_tick=--tick;
    assert(!oso_razor_view_apply() && !oso_razor_view_physical());
    row=52;
}

static void dispatch(void)
{
    unsigned before=returns,calls=follows;
    oso_camera_exit();
    setup(3,6);
    oso_view_slot=3;
    vehicle.pilot=3;
    vehicle.owner=76;
    vehicle.passengers=2;
    assert(oso_razor_view_apply());
    oso_camera_submit(32,1);
    assert(oso_waiting_owner.vehicle==76);
    oso_camera_management();
    assert(follows==calls+1 && GAM_g_hMainCharacterSO==hero+2);
    assert(oso_rendered_owner.vehicle==76 && !oso_waiting_owner.seat);
    paired=0;
    assert(!oso_razor_view_apply());
    oso_camera_management();
    assert(!oso_rendered_owner.seat && returns==before);
    paired=1;
    vehicle=(OsoVehicleFrame){0};
    vehicle.tick=world_tick=++tick;
    assert(oso_razor_view_apply());
    oso_camera_management();
    oso_camera_management();
    assert(returns==before+1 && oso_rendered_owner.seat==3 && !oso_rendered_owner.vehicle);
}

int main(void)
{
    uint32_t owner=99;
    int pending=0;
    unsigned prior=0;
    reject();
    flight(2,3); flight(3,7); flight(4,15); flight(4,9);
    setup(4,14);
    cold.hFirstElementDyn=NULL; prop.hNextBrotherDyn=&ship;
    ship.hFatherDyn=&world; fixed.ucMiscFlags=4;
    dead=8; vehicle.pilot=3; vehicle.passengers=2;
    assert(oso_razor_view_apply() && !oso_razor_view_subject(4));
    assert(oso_razor_view_camera(hero+3,3,hero+2,&pending,&prior));
    assert(!oso_razor_view_axis(&owner) && !owner && !oso_razor_view_hide(hero+3));
    assert(!oso_razor_view_hide(&prop) && oso_razor_view_hide(hero+1));
    assert(follows==9 && draws==4 && returns==4);
    oso_razor_view_receipt(stdout);
    oso_razor_view_reset();
    assert(!oso_razor_view_subject(3) && !oso_razor_view_axis(&owner));
    assert(!oso_razor_module.hLinkedObject.p_Void && !oso_razor_view.shell);
    dispatch();
    puts("PASS Rhop_10 #24 graphical guest proxy and camera");
    return 0;
}
