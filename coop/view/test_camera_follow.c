#include <assert.h>
#include <string.h>
#include <stdint.h>
#define _stricmp strcmp
#define E_EM_ModePlaying 1
#define OSO_CAMERA_FIXTURE
typedef int HIE_tdstSuperObject;
static int pool[4], *GAM_g_hMainCharacterSO=pool, GAM_g_bInGameMenu, GAM_g_bEngineFrozen;
typedef struct { int *hSuperObjectTargeted; } Binding, *MS_tdxHandleToInternalCineinfo;
typedef struct { Binding *hCurrent, *hWork, *hVisibility; unsigned char ucPerIAFlags; } Info, *MS_tdxHandleToCineinfo;
typedef struct { int bValid; int *hCamera; } View, *tdxHandleToViewportManagement;
static int camera, npc, *seen_target, *CAM_g_hOldTargetedPerso;
static Binding current={pool}, work={pool}, visibility={&npc};
static Info mock_info={&current,&work,&visibility};
static View viewport={1,&camera};
#define HIE_fn_hGetSuperObjectObject(so) (so)
#define M_GetMSHandle(so,type) (&mock_info)
static int *observed, seat=1, dead=1, scene, oso_view_slot=1;
static void *oso_view_actors[4]={pool,pool+1,pool+2,pool+3};
static struct { int eEngineMode; char szLevelName[16]; View *a_hViewportArray; }
    g_stEngineStructure={1,"Map",&viewport};
static int oso_seat(void){return seat;}
static unsigned roster=15;
static unsigned oso_roster(void){return roster;}
static int oso_dead(void){return dead;}
static int oso_scene_active(void){return scene;}
static int oso_team_wipe(void){return dead==15;}
static const char *oso_level(void){return "Map";}
static unsigned long oso_snapshot_tick(void){return 10;}
static unsigned long revision=1;
static unsigned long oso_snapshot_epoch(void){return revision;}
static void *oso_player_actor(int id){return pool+id-1;}
static uint64_t leases[4]={1,2,3,4};
static uint64_t oso_actor_generation(unsigned id){return leases[id-1];}
static unsigned available;
static unsigned primary;
static unsigned oso_camera_living(void){return scene ? 0 : available|primary;}
static unsigned target_resets;
static unsigned sent,mask_sent;
static int acquired_sent,*sent_view;
static void oso_send(unsigned mask,int acquired)
{
    ++sent;
    mask_sent=mask;
    acquired_sent=acquired;
    sent_view=seen_target;
}
static void CAM_fn_vUpdateTargetPosition(Info *info){
    assert(info==&mock_info && info->hWork->hSuperObjectTargeted==GAM_g_hMainCharacterSO);
    ++target_resets;
}
static unsigned oso_host_camera_targets(int *main){
    return main==pool && !scene ? available : 0;
}
#define C_PerIAFlags_VisibilityCopied 2
static int save_current;
static void CAM_fn_vCameraManagement(void){
    observed=GAM_g_hMainCharacterSO;
    work=current;
    if (save_current && !(mock_info.ucPerIAFlags&C_PerIAFlags_VisibilityCopied)) {
        visibility=current;
        if (save_current==2) visibility.hSuperObjectTargeted=&npc;
        mock_info.ucPerIAFlags|=C_PerIAFlags_VisibilityCopied;
    }
    CAM_g_hOldTargetedPerso=seen_target=work.hSuperObjectTargeted;
}
#include "oso_camera_follow.h"
static void check_at(int index,int line)
{
    oso_camera_management();
    if (observed!=pool+index)
        fprintf(stderr,"camera at line %d expected seat %d, saw %d\n",line,index+1,
                (int)(observed-pool)+1);
    assert(observed==pool+index && GAM_g_hMainCharacterSO==pool);
    assert(seen_target==observed && current.hSuperObjectTargeted==pool);
    assert(work.hSuperObjectTargeted==pool && CAM_g_hOldTargetedPerso==pool);
    assert(visibility.hSuperObjectTargeted==&npc);
}
#define check(index) check_at(index,__LINE__)
int main(void)
{
    check(1);
    oso_cycle_spectator(); check(2);
    scene=1; check(0);
    assert(oso_watch.mode==OSO_CAM_SCENE && !oso_watch.target && oso_watch.follow==3);
    oso_cycle_spectator(); check(0);
    scene=0; check(2); /* a scene keeps the spectator choice, but ignores F6 */
    scene=1; roster=11; check(0);
    roster=15; scene=0; check(1); /* disconnect during scene releases the target */
    oso_cycle_spectator(); check(2);
    oso_cycle_spectator(); ++revision; check(1); /* no queued F6 across transfers */
    oso_cycle_spectator(); check(2);
    ++leases[2]; check(1); /* a replacement cannot inherit a spectator */
    oso_cycle_spectator(); check(2);
    scene=1; check(0);
    ++leases[2]; scene=0; check(1);
    oso_cycle_spectator(); check(2);
    dead=0; check(0);
    assert(target_resets==1 && !oso_watch.follow); /* clear old motion exactly once */
    check(0);
    assert(target_resets==1);
    dead=1; check(1);
    GAM_g_bInGameMenu=1;
    oso_cycle_spectator(); check(1);
    dead=0; check(0);
    assert(target_resets==1);
    GAM_g_bInGameMenu=0;
    check(0); check(0);
    assert(target_resets==2);
    dead=1; check(1);
    dead=0; scene=1; check(0);
    scene=0; oso_view_slot=0; check(0);
    assert(target_resets==2 && oso_watch.mode==OSO_CAM_WAIT);
    oso_view_slot=1; check(0); check(0);
    assert(target_resets==3);
    dead=1; check(1);
    oso_cycle_spectator(); check(2);
    ++leases[0]; oso_cycle_spectator(); check(1);
    dead=0; ++leases[0]; check(0);
    assert(target_resets==3); /* new local owner owns its whole camera */
    dead=1; check(1);
    oso_cycle_spectator(); check(2);
    seat=oso_view_slot=4; dead=9;
    oso_cycle_spectator(); check(1);
    seat=oso_view_slot=1; dead=0; check(0);
    assert(target_resets==3);
    leases[1]=0; dead=1; check(2); /* ignore an unpublished lease */
    leases[1]=2;
    check(2); /* a newly available teammate should not steal focus */
    dead=0; ++revision; check(0);
    assert(target_resets==3); /* fresh native camera after transfer */
    dead=1; check(1);
    oso_cycle_spectator(); check(2);
    oso_cycle_spectator();
    dead=5; check(1);
    oso_view_actors[1]=0; check(3);
    scene=1; check(0);
    scene=0; dead=15; check(0);
    dead=0; check(0);
    assert(target_resets==3); /* wipe canceled a deferred return */
    oso_view_actors[1]=pool+1;
    dead=1; check(1);
    oso_cycle_spectator(); check(2);
    oso_cycle_spectator();
    oso_camera_exit();
    assert(!oso_view_slot && !oso_watch.follow && !oso_cycle_requested);
    dead=0; check(0);
    assert(oso_watch.mode==OSO_CAM_WAIT && target_resets==3);
    for (int i=0;i<4;i++) {
        assert(!oso_view_actors[i]);
        oso_view_actors[i]=pool+i;
    }
    oso_view_slot=1; check(0);
    assert(oso_watch.mode==OSO_CAM_LOCAL && target_resets==3);
    GAM_g_bInGameMenu=1;
    assert(oso_local_menu_open());
    seat=0; check(0);
    assert(!oso_local_menu_open());
    GAM_g_bInGameMenu=0;
    leases[1]=0; available=14; check(2);
    available=0; check(0);
    assert(target_resets==3);
    leases[1]=2;
    available=14; check(1);
    available=12; check(2);
    available=14; check(2); /* retain the surviving hero through another arrival */
    oso_camera_exit();
    check(1); /* same leases in a new visit do not retain host selection */
    available=12; check(2);
    available=14;
    leases[2]++; check(1); /* reused seat, so the prior binding is gone */
    scene=1; check(0);
    scene=0; available=8; check(3);
    available=0; primary=1; check(0); check(0);
    assert(target_resets==4);
    primary=0;
    /* A pre-existing teammate target is owned by the native camera.
       Preserve it even when our temporary follow picks the same seat. */
    visibility.hSuperObjectTargeted=pool+1;
    work.hSuperObjectTargeted=&npc;
    oso_camera_follow(pool,pool+1,0);
    assert(current.hSuperObjectTargeted==pool && work.hSuperObjectTargeted==&npc);
    assert(visibility.hSuperObjectTargeted==pool+1);
    current.hSuperObjectTargeted=pool+1;
    work.hSuperObjectTargeted=pool;
    visibility.hSuperObjectTargeted=pool;
    oso_camera_follow(pool,pool+1,0);
    assert(current.hSuperObjectTargeted==pool+1 && work.hSuperObjectTargeted==pool+1);
    assert(visibility.hSuperObjectTargeted==pool);
    assert(CAM_g_hOldTargetedPerso==pool+1);
    visibility.hSuperObjectTargeted=&npc;
    current.hSuperObjectTargeted=work.hSuperObjectTargeted=CAM_g_hOldTargetedPerso=pool;
    mock_info.hVisibility=&current;
    check(0);
    available=2; check(1);
    mock_info.hVisibility=&visibility;
    available=0; check(0);
    assert(oso_death_display_site(22,0,OSO_CAMERA_WRITE));
    assert(oso_death_display_site(22,5,OSO_CAMERA_WRITE));
    assert(oso_death_display_site(22,103,OSO_CAMERA_FORCE));
    assert(oso_death_display_site(22,127,OSO_CAMERA_FORCE));
    assert(oso_death_display_site(44,7,OSO_DEATH_FADE));
    assert(oso_death_display_site(44,66,OSO_CAMERA_FORCE));
    assert(oso_death_display_site(45,0,OSO_DEATH_FADE));
    assert(oso_death_display_site(45,21,OSO_CAMERA_FORCE));
    assert(!oso_death_display_site(22,32,OSO_CAMERA_FORCE));
    assert(!oso_death_display_site(22,36,OSO_CAMERA_FORCE));
    assert(!oso_death_display_site(45,27,OSO_CAMERA_FORCE));
    assert(!oso_death_display_site(37,0,OSO_CAMERA_WRITE));
    assert(!oso_death_display_site(44,7,OSO_CAMERA_FORCE));
    /* Every local identity and death mask renders through the scene camera.
       On exit only the original local actor or a live target can be selected. */
    for (seat=1;seat<=4;++seat) {
        GAM_g_hMainCharacterSO=pool+seat-1;
        current.hSuperObjectTargeted=work.hSuperObjectTargeted=GAM_g_hMainCharacterSO;
        for (int i=0;i<4;i++) oso_view_actors[i]=pool+i;
        oso_view_slot=seat;
        for (dead=0;dead<=15;++dead) {
            scene=1;
            sent=0;
            oso_camera_submit(5,1);
            oso_camera_management();
            assert(observed==GAM_g_hMainCharacterSO && oso_watch.mode==OSO_CAM_SCENE);
            assert(sent==1 && !mask_sent && acquired_sent);
            scene=0;
            sent=0;
            oso_camera_submit(5,1);
            if (!(dead & (1<<(seat-1)))) assert(!sent);
            oso_camera_management();
            assert(sent==1 && acquired_sent);
            if (dead & (1<<(seat-1))) assert(!mask_sent);
            else assert(mask_sent==5 && sent_view==GAM_g_hMainCharacterSO);
            if (dead==15) assert(observed==GAM_g_hMainCharacterSO && oso_watch.mode==OSO_CAM_WIPE);
            else if (dead & (1<<(seat-1))) {
                assert(oso_watch.mode==OSO_CAM_FOLLOW && !(dead & (1<<(observed-pool))));
            } else assert(observed==GAM_g_hMainCharacterSO && oso_watch.mode==OSO_CAM_LOCAL);
            assert(GAM_g_hMainCharacterSO==pool+seat-1);
            assert(seen_target==observed);
            assert(work.hSuperObjectTargeted==GAM_g_hMainCharacterSO);
            assert(current.hSuperObjectTargeted==GAM_g_hMainCharacterSO);
            assert(visibility.hSuperObjectTargeted==&npc);
        }
        /* Restoration retains the very first requested direction and jump.
           Subsequent held or neutral controls use the rendered view. */
        dead=1<<(seat-1);
        oso_camera_management();
        dead=0; sent=0;
        oso_camera_submit(18,1);
        assert(!sent && seen_target!=GAM_g_hMainCharacterSO);
        oso_camera_management();
        assert(sent==1 && mask_sent==18 && sent_view==GAM_g_hMainCharacterSO);
        oso_camera_submit(2,1);
        assert(sent==2 && mask_sent==2);
        oso_camera_management();
        assert(sent==2);
        oso_camera_submit(0,1);
        assert(sent==3 && !mask_sent && acquired_sent);
        oso_camera_submit(8,0);
        assert(sent==4 && !mask_sent && !acquired_sent);
        ++revision;
        oso_camera_submit(8,1);
        assert(sent==4);
        ++leases[seat-1]; /* A replacement cannot inherit pending input. */
        oso_camera_management();
        assert(sent==5 && !mask_sent && !acquired_sent);
        ++revision;
        oso_camera_submit(4,1);
        oso_view_slot=0;
        oso_camera_management();
        assert(sent==6 && !mask_sent && !acquired_sent);
        oso_view_slot=seat;
        oso_camera_submit(4,1);
        assert(sent==6);
        oso_camera_management();
        assert(sent==7 && mask_sent==4 && acquired_sent);
        for (int gate=0;gate<2;gate++) {
            unsigned before=sent;
            GAM_g_bInGameMenu=gate==0;
            GAM_g_bEngineFrozen=gate==1;
            oso_camera_submit(9,1);
            oso_camera_management();
            assert(sent==before+1 && !mask_sent);
            GAM_g_bInGameMenu=GAM_g_bEngineFrozen=0;
            oso_camera_submit(9,1);
            assert(sent==before+1);
            oso_camera_management();
            assert(sent==before+2 && mask_sent==9 && acquired_sent);
        }
    }
    /* Morb_10: first P1 falls, then P2. The camera saves a visibility
       fallback while following a survivor, then restores it on another turn. */
    seat=0;
    GAM_g_hMainCharacterSO=pool;
    for (int i=1;i<=3;i++) {
        oso_camera_exit();
        available=14;
        current.hSuperObjectTargeted=work.hSuperObjectTargeted=CAM_g_hOldTargetedPerso=pool;
        visibility.hSuperObjectTargeted=NULL;
        mock_info.ucPerIAFlags=0;
        save_current=0;
        oso_camera_management();
        assert(seen_target==pool+1 && !visibility.hSuperObjectTargeted);
        available=1u<<i;
        save_current=1;
        oso_camera_management();
        assert(seen_target==pool+i && current.hSuperObjectTargeted==pool);
        assert(mock_info.ucPerIAFlags&C_PerIAFlags_VisibilityCopied);
        current=work=visibility;
        mock_info.ucPerIAFlags&=~C_PerIAFlags_VisibilityCopied;
        if (work.hSuperObjectTargeted!=pool) return 71;
        save_current=0;
        oso_camera_management();
        assert(seen_target==pool+i && current.hSuperObjectTargeted==pool);
    }
    /* A script retarget and an already saved target are not fresh copies. */
    visibility.hSuperObjectTargeted=NULL;
    save_current=2;
    oso_camera_management();
    assert(visibility.hSuperObjectTargeted==&npc);
    save_current=1;
    oso_camera_management();
    assert(visibility.hSuperObjectTargeted==&npc);
    return 0;
}
