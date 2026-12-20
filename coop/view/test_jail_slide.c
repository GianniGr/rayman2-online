/* Built by jail_slide_fixture.py. Native x86 linear speed and position
 * parsing, with an isolated stationary local report and a moving host. */
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "GAM/GAM_types.h"
#include "GAM/GAM_globals.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "GAM/Macros.h"
#include "GAM/ToolCam.h"
#include "MTH/MTH_flt.h"
#include "AI/CAM_Base.h"
#include "AI/EnumProc.h"
#include "oso_spectator.h"
#include "oso_remote.h"

GAM_tdstEngineStructure g_stEngineStructure;
CAM_tdstCameraConstants CAM_g_stCameraConstants;
unsigned char GAM_g_bInGameMenu;
#define GAM_g_hMainCharacterSO GAM_PC_g_hMainCharacterSO
static HIE_tdstSuperObject hero,camera,other;
static tdstEngineObject object;
static tdstViewportManagement view;
static struct tdstInternalStructurCineinfo_ initial,current,work,visibility;
static struct tdstCineinfo_ info={&initial,&current,&visibility,&work};
static struct tdstStandardGame_ ray;
static OsoSpectator oso_watch;
static int oso_view_slot=2,seat=2;
static void *oso_view_actors[4]={NULL,&hero};
static unsigned long tick,epoch=1;
static unsigned clip,reflex=15,scene,dead,hold;
static uint64_t lease=8;
static float xyz[3];
static unsigned long oso_snapshot_epoch(void){return epoch;}
static unsigned long oso_snapshot_tick(void){return tick;}
static int oso_seat(void){return seat;}
static unsigned oso_roster(void){return 15;}
static int oso_dead(void){return dead;}
static int oso_team_wipe(void){return dead==15;}
static int oso_scene_active(void){return scene;}
static int oso_control_sequence(void){return scene;}
static int oso_encounter_held(void){return hold;}
static int oso_link_stalled(void){return 0;}
static int oso_reflex(void *so,unsigned n){return so==&hero && reflex==n;}
static uint64_t oso_actor_generation(unsigned id){return lease;}
static unsigned oso_player_anim(int slot){return clip<<16;}
static void *oso_player_actor(int slot){return slot==seat ? &hero : NULL;}
static int oso_position(int slot,float *p){memcpy(p,xyz,sizeof xyz);return slot==seat;}
int oso_scene_current(unsigned long stamp){return tick==stamp;}
typedef struct {long id,family,model;} OsoSkiType;
static int oso_ski_view_match(HIE_tdstSuperObject *so,const OsoSkiType *type){
    return so==(type->id==1 ? &hero : &camera);
}
static MS_tdxHandleToStandardGame oso_std(void *so){return &ray;}
float oso_ski_lens_work(MS_tdxHandleToCineinfo h){return 0;}
void fn_vInitAveragePositionDatasIfNecessary(MS_tdxHandleToCineinfo h){
    assert(h->AveragePosition.a_CheckedTime[0]>0); /* already initialized */
}
/* Stop at the native computed position, before writing back to the lens. */
static void CAM_fn_vComputeCineinfoCurrentForAPosition(CAM_tdstUpdateCamera *s,MTH3D_tdstVector *pos){}
static void compute(CAM_tdstUpdateCamera *);
#define CAM_fn_vUpdateGeneralCamera compute
#include "slide.inc"

static CAM_tdstUpdateCamera state;
static float speed(void)
{
    ++tick;
    xyz[0]+=.5f;
    state.stWantedCameraPos=(MTH3D_tdstVector){200,0,0};
    state.stCurrentCameraPos=(MTH3D_tdstVector){0};
    state.cTgtPersoIsMovingRelative=0;
    state.stCptPos.xTargetSpeed=5;
    step(&state);
    return state.stCptPos.xLinearSpeed;
}

#ifdef PATCHED
static void guards(void)
{
    /* Each rejected update breaks continuity across that camera pass. */
#define REJECT(change,revert) do { change; assert(speed()==10); revert; \
        assert(speed()==10); assert(speed()>40); } while (0)
    assert(speed()==10 && speed()>40);
    REJECT(oso_watch.mode=OSO_CAM_FOLLOW,oso_watch.mode=OSO_CAM_LOCAL);
    REJECT(scene=1,scene=0);
    REJECT(dead=2,dead=0);
    REJECT(GAM_g_bInGameMenu=1,GAM_g_bInGameMenu=0);
    REJECT(GAM_g_bEngineFrozen=1,GAM_g_bEngineFrozen=0);
    REJECT(hold=1,hold=0);
    REJECT(seat=0,seat=2);
    REJECT(oso_view_slot=0,oso_view_slot=2);
    REJECT(oso_view_actors[1]=&other,oso_view_actors[1]=&hero);
    REJECT(reflex=14,reflex=15);
    REJECT(view.hCamera=&other,view.hCamera=&camera);
    REJECT(ray.ucHitPoints=0,ray.ucHitPoints=10);
    REJECT(current.hSuperObjectTargeted=&other,current.hSuperObjectTargeted=&hero);
    REJECT(work.hSuperObjectTargeted=&other,work.hSuperObjectTargeted=&hero);
    REJECT(work.hSecondSuperObjectTargeted=&other,work.hSecondSuperObjectTargeted=NULL);
    REJECT(info.ucPerIAFlags=C_PerIAFlags_PosIsForced,info.ucPerIAFlags=0);
    REJECT(work.uwIAFlags=C_IAFlags_NoDynSpeed,work.uwIAFlags=0);
    REJECT(work.uwIAFlags=C_IAFlags_PositionIsAlreadyComputed,work.uwIAFlags=0);
    REJECT(work.uwIAFlags=C_IAFlags_TargetIsAlreadyComputed,work.uwIAFlags=0);
    REJECT(strcpy(g_stEngineStructure.szLevelName,"Jail_10"),strcpy(g_stEngineStructure.szLevelName,"Jail_20"));
    clip=0;
    REJECT(reflex=4,reflex=15);
    reflex=4;
    clip=85;assert(speed()>40);
    clip=154;assert(speed()>40);
    clip=157;assert(speed()>40);
    clip=152;assert(speed()>40);
    reflex=15;
    ++lease; assert(speed()==10 && speed()>40);
    ++epoch; assert(speed()==10 && speed()>40);
    tick+=4; assert(speed()==10 && speed()>40);
    xyz[0]+=9; assert(speed()==10 && speed()>40);
    tick--; xyz[0]-=.5f; assert(speed()==10 && speed()>40);
    tick++; xyz[0]+=.5f; assert(speed()>40 && state.stCptPos.xTargetSpeed>25);
    work.uwDNMFlags=DNM_CAM_C_NoTargetParsing;
    assert(speed()>40 && state.stCptPos.xTargetSpeed==5);
    work.uwDNMFlags=DNM_CAM_C_NoLinearParsing;
    assert(speed()==0);
    work.uwDNMFlags=0;
    tick+=2; xyz[0]+=1;
    assert(speed()>125); /* A burst followed by a repeat */
    tick--;xyz[0]-=.5f;
    assert(speed()==10 && !state.cTgtPersoIsMovingRelative);
    info.ucVolIAFlags=C_VolIAFlags_CameraNotMove; /* previous camera displacement was zero */
    assert(speed()>40 && state.cTgtPersoIsMovingRelative);
    info.ucVolIAFlags=0;
    g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime=0;
    assert(speed()==10 && !state.cTgtPersoIsMovingRelative);
    g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime=17;
    info.AveragePosition.a_CheckedSpeed[0].xX=60;
    assert(fabsf(speed()-90)<.001f); /* a higher native speed always survives */
    info.AveragePosition.a_CheckedSpeed[0].xX=0;
}
#endif

int main(void)
{
    assert(sizeof(void *)==4 && eProc_Cam_UpdatePosition==444 &&
           eProc_Cam_ChangeConstants==491 && eProc_Cam_ForcePosition==496);
    CAM_fn_vLoadCameraConstants();
    assert(CAM_C_xDynSpeed_LinearMax==10 && CAM_C_xDynSpeed_LinearMulPerso==1.5f);
    camera.hLinkedObject.p_Void=&object;
    object.h_Cineinfo=&info;
    view.bValid=1;
    view.hCamera=g_stEngineStructure.h_StdCamCaracter=&camera;
    g_stEngineStructure.a_hViewportArray=&view;
    strcpy(g_stEngineStructure.szLevelName,"Jail_20");
    GAM_g_hMainCharacterSO=current.hSuperObjectTargeted=work.hSuperObjectTargeted=&hero;
    ray.ucHitPoints=10;
    oso_camera_step(&oso_watch,2,3,0,3,0,0);
    state.hCineinfo=&info;
    state.hCineinfoWork=&work;
    g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime=17;
    g_stEngineStructure.stEngineTimer.xFrameLength=.017f;
    info.AveragePosition.a_CheckedTime[0]=.017f;
    /* With native visibility constraints active the stationary branch
       holds the failed position even when the subject has moved away. */
    info.eState=CAM_e_State_GoToComputedOptimal;
    info.ucPerIAFlags=C_PerIAFlags_ConstraintMoveVisFailure;
    info.stLastFailedOrigin=(MTH3D_tdstVector){202,0,0};
    info.stLastFailedWanted=(MTH3D_tdstVector){199.5f,0,0};
    state.stTargetedPersoPos=(MTH3D_tdstVector){209,0,0};
    speed();speed();
    printf("Visibility constraint: previous X=199.5, desired X=200, computed X=%.3f\n",
           state.stWantedCameraPos.xX);
    info.eState=CAM_e_State_GoToOptimal;
    info.ucPerIAFlags=0;
#ifdef PATCHED
    assert(state.stWantedCameraPos.xX>199.99f);
    oso_slide_previous=oso_slide_now=(OsoSlidePose){0};
    guards();
    oso_slide_previous=oso_slide_now=(OsoSlidePose){0};
#else
    assert(state.stWantedCameraPos.xX==199.5f);
#endif
    /* Follow the same trajectory, translated by a fixed offset. Isolate
       the speed bound from angular damping, occlusion and collision. */
    int n=0;
    float worst=0,last=0;
    while (scanf("%lu %u %f %f %f",&tick,&clip,xyz,xyz+1,xyz+2)==5) {
        MTH3D_tdstVector wanted={xyz[0]+9,xyz[1],xyz[2]},delta,out,move={0};
        if (!n) state.stCurrentCameraPos=wanted;
        state.stWantedCameraPos=wanted;
        step(&state);
        MTH3D_M_vSubVector(&delta,&wanted,&state.stCurrentCameraPos);
        DNM_fn_vDynamicsCameraPositionParsing(state.stCptPos.xLinearSpeed*.017f,0,0,0,0,1,
            &state.stCurrentCameraPos,&delta,&out,&move);
        state.stCurrentCameraPos=out;
        MTH3D_M_vSubVector(&delta,&wanted,&out);
        last=(float)MTH3D_M_xNormVector(&delta);
        if (last>worst) worst=last;
        ++n;
    }
    assert(n>=600 && current.hSuperObjectTargeted==&hero && work.hSuperObjectTargeted==&hero);
#ifdef PATCHED
    printf("After:  %d steps, max positional lag %.3f, final %.3f\n",n,worst,last);
    assert(worst<.01f);
#else
    printf("Before: %d steps, max positional lag %.3f, final %.3f\n",n,worst,last);
    assert(last>150);
#endif
    return 0;
}
