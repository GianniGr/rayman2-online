/* Isolated native fixture. Use the actual VEHICLE decoder, PLATFORM rotation
 * codec and animation correction policy; fake only engine and roster calls. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../net/oso_vehicle.h"
#include "../world/oso_platform.h"
#include "../actors/oso_controls.h"
#ifndef _MSC_VER
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { E_EM_ModePlaying=1, GAM_C_DesactivateAtAll=1, GAM_C_Activable=2,
       GAM_C_Active=4, GAM_C_Always=8 };
#define HIE_C_Flag_ulHidden 2ul
typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct { MTH3D_tdstVector p,v[3]; } POS_tdstCompletePosition;
typedef struct { int init,dirty; POS_tdstCompletePosition matrix; } DNM_tdstDynamics;
typedef struct Actor HIE_tdstSuperObject;
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType;
    unsigned ucMiscFlags,ucHitPoints;
} Standard,*MS_tdxHandleToStandardGame;
typedef struct { HIE_tdstSuperObject *sector; } Sector,*MS_tdxHandleToSectInfo;
typedef struct {
    HIE_tdstSuperObject *so;
    Sector *h_SectInfo;
    DNM_tdstDynamics *h_Dynam;
    unsigned *h_3dData;
} tdstEngineObject;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn,*hFirstElementDyn,*hNextBrotherDyn;
    POS_tdstCompletePosition *hLocalMatrix,*hGlobalMatrix;
    Standard st;
    tdstEngineObject *obj;
    unsigned long ulFlags;
    int superimposed;
};
static HIE_tdstSuperObject root,dormant,father,here,there,shell,heroes[4],npc;
static HIE_tdstSuperObject *gp_stDynamicWorld=&root,*gp_stInactiveDynamicWorld=&dormant;
static HIE_tdstSuperObject *SECT_hFatherSector=&father,*destination=&there;
static POS_tdstCompletePosition absolute,relative,world_matrix;
static DNM_tdstDynamics dyn;
static Sector info={&here};
static unsigned frame,events,poses,refreshes,wakes,relocated,refuse_sector;
static tdstEngineObject object={&shell,&info,&dyn,&frame};
static struct {
    int eEngineMode;
    const char *szLevelName;
    HIE_tdstSuperObject *g_hMainActor,*g_hNextMainActor;
} g_stEngineStructure={E_EM_ModePlaying,"Astro_10",heroes+1,NULL};
#define GAM_g_hMainCharacterSO g_stEngineStructure.g_hMainActor
static int GAM_g_bInGameMenu,GAM_g_bEngineFrozen;
static int scene,wipe,retry,paused,held,stalled,local=2,dead;
static unsigned roster=15;
static uint64_t lease[4]={1,UINT64_C(0x100000002),3,4};
static unsigned long tick,epoch=7;
static const char *level="Astro_10";
static int oso_seat(void){return local;}
static int oso_dead(void){return dead;}
static unsigned oso_roster(void){return roster;}
static int oso_scene_active(void){return scene;}
static int oso_team_wipe(void){return wipe;}
static int oso_reconnecting(void){return retry;}
static int oso_party_paused(void){return paused;}
static int oso_encounter_held(void){return held;}
static int oso_link_stalled(void){return stalled;}
static const char *oso_level(void){return level;}
static unsigned long oso_snapshot_tick(void){return tick;}
static unsigned long oso_snapshot_epoch(void){return epoch;}
static void *oso_player_actor(unsigned s)
{
    assert(s && s<=4);
    return (roster&(1u<<(s-1))) ? heroes+s-1 : NULL;
}
static uint64_t oso_actor_generation(unsigned s){return oso_player_actor(s) ? lease[s-1] : 0;}
static Standard *oso_std(HIE_tdstSuperObject *so){return so ? &so->st : NULL;}
static int oso_coord(double x){return x>=-1000000 && x<=1000000;}
#define M_GetSuperObject(obj) ((obj)->so)
#define M_GetMSHandle(so,name) ((so)->obj->h_##name)
#define HIE_fn_hGetSuperObjectObject(so) ((so)->obj)
#define HIE_fn_hGetSuperObjectGlobalMatrix(so) ((so)->hGlobalMatrix)
#define HIE_fn_SO_bIsSuperimposed(so) ((so)->superimposed)
#define HIE_fn_vValidateGlobalMatrix(so) assert((so)==&shell)
#define fn_h_SectInfoGetCurrentSector(s) ((s)->sector)
#define fn_p_st3dDataGetCurrentFrame(data) (data)
#define fn_p_stDynamGetDynamics(d) (d)
#define DNM_M_bDynamicsIsInit(d) ((d)->init)
static int MEC_fn_bIsBaseMechanic(DNM_tdstDynamics *d){return d==&dyn;}
#define DNM_M_vDynamicsSetComputeInvertMatrix(d,n) ((d)->dirty=(n))
static void MEC_fn_vImposeActorMatrix(HIE_tdstSuperObject *so){dyn.matrix=*so->hGlobalMatrix;}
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
static HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *root_sector,
                                                             MTH3D_tdstVector *p)
{
    assert(root_sector==&father && isfinite(p->xX));
    return destination;
}
static void fn_vSectInfoInitForSingleCharacter(HIE_tdstSuperObject *so,MTH3D_tdstVector *p)
{
    assert(so==&shell && isfinite(p->xZ));
    if (refuse_sector) return;
    info.sector=destination;
    ++relocated;
}
static void fn_vForceActiveAnObject(tdstEngineObject *obj)
{
    assert(obj==&object && shell.hFatherDyn==&dormant);
    dormant.hFirstElementDyn=NULL;
    root.hFirstElementDyn=&shell;
    shell.hFatherDyn=&root;
    shell.st.ucMiscFlags|=GAM_C_Active;
    ++wakes;
}
static void oso_view_refresh(HIE_tdstSuperObject *so)
{
    assert(so==&shell && !memcmp(&absolute,&relative,sizeof relative));
    ++refreshes;
}
static void oso_view_pose(HIE_tdstSuperObject *so,unsigned yaw,unsigned anim)
{
    int next=oso_anim_correction(anim,42,frame,18,events);
    assert(so==&shell && !yaw);
    if (next>=0) frame=(unsigned)next;
    ++poses;
}
static const char *personal="fhf_ObusKiVole";
static const char *fn_szFindPersonalTypeNameOfPersonalType(int id)
{
    assert(id==shell.st.otObjectPersonalType);
    return personal;
}
#include "oso_shell_proxy.h"

static void guard(void)
{
    shell.st=(Standard){13,11,13,GAM_C_Active|GAM_C_Activable,90};
    level="old";
    assert(!tick && oso_shell_proxy_guard(&shell) && !oso_shell_proxy_guard(NULL));
    g_stEngineStructure.g_hNextMainActor=&shell;
    oso_shell_proxy_suppress_promotion();
    assert(!g_stEngineStructure.g_hNextMainActor && GAM_g_hMainCharacterSO==heroes+1);
    g_stEngineStructure.g_hNextMainActor=&npc;
    oso_shell_proxy_suppress_promotion();
    assert(g_stEngineStructure.g_hNextMainActor==&npc);
    g_stEngineStructure.g_hNextMainActor=NULL;
    local=0; assert(!oso_shell_proxy_guard(&shell)); local=2;
    shell.st.ucMiscFlags|=GAM_C_Always; assert(!oso_shell_proxy_guard(&shell));
    shell.st.ucMiscFlags&=~GAM_C_Always;
    ++shell.st.otObjectModelType; assert(!oso_shell_proxy_guard(&shell)); --shell.st.otObjectModelType;
    g_stEngineStructure.szLevelName="Astro_00"; assert(oso_shell_proxy_guard(&shell));
    g_stEngineStructure.szLevelName="Helic_30"; assert(!oso_shell_proxy_guard(&shell));
    g_stEngineStructure.szLevelName=level="Astro_10";
    assert(oso_shell_proxy_hide(&shell) && !oso_shell_proxy_hide(&npc));
}

static void flight(void)
{
    OsoVehicleFrame f;
    HIE_tdstSuperObject *borrowed;
    uint32_t binding;
    assert(oso_vehicle_decode(&f,"VEHICLE 9 14 11 13 2 2 4294967295 5 -2 7.5 31 "
                                "0 0 -32767 32767 0 0 2752522 3 12"));
    tick=f.tick;
    assert(!oso_shell_proxy_apply(&f,epoch-1,f.owner));
    assert(!oso_shell_proxy_apply(&f,epoch,2)); /* not the pilot's host identity */
    refuse_sector=1;
    assert(!oso_shell_proxy_apply(&f,epoch,f.owner) && absolute.p.xX==0);
    refuse_sector=0;
    assert(!oso_shell_proxy_axis(&binding) && !binding && !refreshes);
    assert(oso_shell_proxy_apply(&f,epoch,UINT32_MAX));
    assert(absolute.p.xX==-2 && absolute.p.xY==7.5f && absolute.p.xZ==31);
    assert(absolute.v[0].xZ==-1 && absolute.v[1].xX==1 && absolute.v[2].xY==-1);
    assert(!memcmp(&absolute,&dyn.matrix,sizeof absolute) && dyn.dirty);
    assert(info.sector==&there && relocated==1 && refreshes==1 && poses==1 && frame==9);
    assert(shell.st.ucHitPoints==90 && !oso_shell_proxy_hide(&shell));
    assert(oso_shell_proxy_axis(&binding) && binding==UINT32_MAX);
    shell.ulFlags=HIE_C_Flag_ulHidden;
    borrowed=oso_shell_proxy_draw_begin();
    assert(borrowed==&shell && !shell.ulFlags && !oso_shell_proxy_draw_begin());
    shell.ulFlags|=16;
    oso_shell_proxy_draw_end(borrowed);
    assert(shell.ulFlags==(HIE_C_Flag_ulHidden|16));
    for (unsigned i=1;i<=4;i++) {
        assert(oso_shell_proxy_subject(i)==(i<=3 ? &shell : NULL));
        assert(oso_shell_proxy_hide(heroes+i-1)==(i<=3));
        assert(oso_player_actor(i)==heroes+i-1 && GAM_g_hMainCharacterSO==heroes+1);
    }
    frame=13; absolute.p.xX=100;
    assert(oso_shell_proxy_apply(&f,epoch,f.owner) && absolute.p.xX==-2);
    assert(frame==13 && poses==1 && relocated==1);
    scene=1; assert(!oso_shell_proxy_subject(2) && !oso_shell_proxy_hide(heroes)); scene=0;
    paused=1; assert(!oso_shell_proxy_axis(&binding)); paused=0;
    held=1; assert(!oso_shell_proxy_subject(2)); held=0;
    retry=1; assert(!oso_shell_proxy_subject(2)); retry=0;
    stalled=1; assert(!oso_shell_proxy_axis(&binding) && !binding); stalled=0;
    dead=2; assert(!oso_shell_proxy_subject(1) && !oso_shell_proxy_axis(&binding)); dead=0;
    roster=13; assert(!oso_shell_proxy_subject(1)); roster=15;
    info.sector=&here; assert(!oso_shell_proxy_subject(2)); info.sector=&there;
    ++lease[1]; assert(!oso_shell_proxy_subject(2) && !oso_shell_proxy_axis(&binding));
    assert(!oso_shell_proxy_apply(&f,epoch,f.owner));
    assert(!oso_shell_proxy_apply(&f,epoch,f.owner));
    ++epoch; assert(!oso_shell_proxy_apply(&f,epoch-1,f.owner));
    ++tick; assert(!oso_shell_proxy_apply(&f,epoch,f.owner));
    f.tick=tick; f.pilot=1; f.owner=77; f.passengers=10;
    events=1;
    assert(oso_shell_proxy_apply(&f,epoch,77) && frame==13);
    assert(oso_shell_proxy_subject(2)==&shell && !oso_shell_proxy_axis(&binding) && !binding);
    ++lease[0]; assert(!oso_shell_proxy_subject(2)); /* same address, new pilot lease */
    ++tick; assert(oso_shell_proxy_hide(&shell) && !oso_shell_proxy_hide(heroes+1));
    f.tick=tick; f.phase=3; f.hp=0;
    assert(oso_shell_proxy_apply(&f,epoch,77) && !oso_shell_proxy_hide(&shell));
    assert(!oso_shell_proxy_draw_begin());
    assert(!oso_shell_proxy_axis(&binding) && !oso_shell_proxy_subject(1));
    assert(!oso_shell_proxy_hide(heroes+1) && shell.st.ucHitPoints==90);
    assert(!oso_shell_proxy_apply(NULL,epoch,0) && !oso_shell_proxy_axis(&binding));
    f=(OsoVehicleFrame){0}; f.tick=++tick;
    assert(oso_shell_proxy_apply(&f,epoch,0) && oso_shell_proxy_axis(&binding) && !binding);
    assert(oso_shell_proxy_hide(&shell) && oso_shell_proxy_guard(&shell));
}

static void running(void)
{
    OsoVehicleFrame f,bad;
    uint32_t binding;
    unsigned before=refreshes;
    oso_shell_proxy_reset();
    assert(oso_vehicle_decode(&f,"VEHICLE 20 19 13 18 1 0 0 0 7 11 5 "
                                "32767 0 0 0 32767 0 0 0 0"));
    tick=f.tick;
    assert(!oso_shell_proxy_apply(&f,epoch,0)); /* wrong native map */
    g_stEngineStructure.szLevelName=level="rodeo_10";
    personal="OLP_Obus1";
    assert(!oso_shell_proxy_guard(&shell));
    shell.st=(Standard){18,13,18,GAM_C_Activable,12};
    shell.hFatherDyn=&dormant; dormant.hFirstElementDyn=&shell; root.hFirstElementDyn=NULL;
    assert(oso_shell_proxy_guard(&shell));
    bad=f; bad.axes[4]=0; assert(!oso_shell_proxy_apply(&bad,epoch,0));
    bad=f; bad.xyz[2]=NAN; assert(!oso_shell_proxy_apply(&bad,epoch,0));
    bad=f; bad.family=11; assert(!oso_shell_proxy_apply(&bad,epoch,0));
    bad=f; bad.pilot=5; assert(!oso_shell_proxy_apply(&bad,epoch,0));
    shell.superimposed=1; assert(!oso_shell_proxy_apply(&f,epoch,0)); shell.superimposed=0;
    destination=NULL; assert(!oso_shell_proxy_apply(&f,epoch,0)); destination=&here;
    npc.st=shell.st; npc.hFatherDyn=&root; root.hFirstElementDyn=&npc;
    assert(!oso_shell_proxy_apply(&f,epoch,0)); root.hFirstElementDyn=NULL;
    shell.st.ucMiscFlags|=GAM_C_DesactivateAtAll;
    assert(!oso_shell_proxy_apply(&f,epoch,0)); shell.st.ucMiscFlags=GAM_C_Activable;
    assert(!wakes && refreshes==before);
    assert(oso_shell_proxy_apply(&f,epoch,0) && wakes==1 && info.sector==&here);
    assert(!oso_shell_proxy_subject(2) && oso_shell_proxy_axis(&binding) && !binding);
    f.tick=++tick; f.phase=2; f.pilot=2; f.owner=88; f.hp=f.maxhp=1;
    assert(oso_shell_proxy_apply(&f,epoch,88) && oso_shell_proxy_subject(2)==&shell);
    assert(oso_shell_proxy_axis(&binding) && binding==88 && wakes==1);
    ++epoch;
    assert(!oso_shell_proxy_subject(2) && !oso_shell_proxy_axis(&binding));
    oso_shell_proxy_reset();
    assert(oso_shell_proxy_hide(&shell) && !oso_shell_proxy_hide(heroes+1));
    local=0; assert(!oso_shell_proxy_hide(&shell) && oso_shell_proxy_axis(&binding));
}

static void other_routes(void)
{
    uint32_t binding;
    local=2;
    for (unsigned i=1;i<6;i++) {
        const OsoShellProfile *p=oso_shell_profiles+i;
        g_stEngineStructure.szLevelName=level=p->level;
        shell.st=(Standard){p->id-1,p->family,p->model,GAM_C_Active,10};
        g_stEngineStructure.g_hNextMainActor=&shell;
        oso_shell_proxy_suppress_promotion();
        assert(!g_stEngineStructure.g_hNextMainActor && GAM_g_hMainCharacterSO==heroes+1);
        OsoVehicleFrame f={++tick,p->id,p->family,p->model,2,2,73,5,{3,4,5},
                           {32767,0,0,0,32767,0},0,7,30};
        ++epoch;
        personal="fhf_ObusKiVole";
        assert(!oso_shell_proxy_apply(&f,epoch,73));
        personal=p->personal;
        assert(oso_shell_proxy_apply(&f,epoch,73));
        assert(oso_shell_proxy_subject(1)==&shell && oso_shell_proxy_subject(3)==&shell);
        assert(oso_shell_proxy_axis(&binding) && binding==73);
        if (p->id==14) {
            g_stEngineStructure.szLevelName=level="Astro_10";
            personal="fhf_ObusKiVole";
            assert(!oso_shell_proxy_subject(1) && !oso_shell_proxy_axis(&binding));
            assert(!oso_shell_proxy_apply(&f,epoch,73));
            ++epoch;
            assert(oso_shell_proxy_apply(&f,epoch,73));
        }
        f.tick=++tick;
        f.phase=3; f.pilot=f.passengers=f.owner=0;
        assert(oso_shell_proxy_apply(&f,epoch,0) && !oso_shell_proxy_axis(&binding));
        f=(OsoVehicleFrame){0}; f.tick=++tick;
        assert(oso_shell_proxy_apply(&f,epoch,0) && oso_shell_proxy_axis(&binding) && !binding);
    }
}

int main(void)
{
    root.hGlobalMatrix=&world_matrix;
    root.hFirstElementDyn=&shell;
    shell.hFatherDyn=&root;
    shell.hLocalMatrix=&relative;
    shell.hGlobalMatrix=&absolute;
    shell.obj=&object;
    guard();
    flight();
    running();
    other_routes();
    puts("PASS guest shell proxy");
    return 0;
}
