/* Included once by GAM/GameEng.c just above fn_vEngine. */
#ifndef OSO_VIEW_H
#define OSO_VIEW_H
#ifndef OSO_VIEW_TEST
#include "oso_net.h"
#include "INO/INO.h"
#include "MEC/MecBase.h"
#include "GAM/PlayAnim.h"
#include "oso_controls.h"
#include <math.h>
#else
#include "../actors/oso_controls.h"
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "oso_remote.h"

extern void *oso_player_actor(int seat);
extern uint64_t oso_actor_generation(int seat);
extern unsigned long oso_snapshot_tick(void);
extern unsigned long oso_snapshot_epoch(void);
extern unsigned oso_player_yaw(int seat);
extern unsigned oso_player_anim(int seat);
extern int oso_position(int seat, float *xyz);
extern void oso_apply_world(const char *worldline);
#if defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
int oso_guest_decode_world(const char *text,unsigned long at,long *partial)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    long hp[2],count;
    unsigned long stamp;
    return oso_decode_world(text,rows,hp,&stamp,&count,partial) && stamp==at;
}
#endif

#ifdef OSO_WGL_GAMEPAD
int oso_pad_context(void)
{
    if (!g_stEngineStructure.szLevelName[0] || !_stricmp(g_stEngineStructure.szLevelName,"Menu")) return 1;
    if (GAM_g_bInGameMenu) return 2;
    if (oso_reconnecting()) return -1;
    return oso_scene_active() ? 3 : 0;
}
#endif

#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
extern int oso_pad_enabled(void);
extern void oso_vote_take(void *);
int oso_vote_playing(void)
{
    return g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           oso_pad_context()==3 && !_stricmp(g_stEngineStructure.szLevelName,oso_level());
}
#endif

/* Vote on the acquired Enter key edge only. A key held from the menu,
 * the preceding scene or normal gameplay must not cast a new vote. */
static int oso_skip_edge(int scene, int blocked, int down, int previous)
{
    return scene && !blocked && down && !previous;
}

extern INO_tdhDevice INO_PC_g_a_hDevices[INO_C_wNbMaxDevice];

extern void oso_cycle_spectator(void);
static void oso_view_cycle(int down)
{
    static int held;
    int seat = oso_seat();
    if (down && !held && seat >= 1 && seat <= 4 &&
        (oso_dead() & (1u << (seat - 1)))) oso_cycle_spectator();
    held = down;
}

/* Read the game's already-acquired keyboard, including scripted input during
 * regression. Never read a background window or consume a second device poll. */
static unsigned oso_view_keys(int *acquired)
{
    int cycle = 0, vote = 0;
    int scene=oso_scene_active();
#ifndef OSO_VIEW_TEST
    unsigned jano=0;
#endif
    unsigned mask = 0, i, j;
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
    int interactive=oso_pad_enabled();
    if (interactive && (!scene || GAM_g_bInGameMenu)) oso_vote_take(NULL);
#endif
    *acquired=0;
    if (GAM_g_bInGameMenu || (!scene && GAM_g_bEngineFrozen)) return 0;
    for (i = 0; i < INO_C_wNbMaxDevice; ++i) {
        INO_tdhDevice device = INO_PC_g_a_hDevices[i];
        INO_tdstKeyboardState *keyboard;
        if (!device || INO_M_uwType(device) != INO_C_uwKeyboard ||
            !device->p_stState || !INO_M_bDeviceReady(device)) continue;
        keyboard = (INO_tdstKeyboardState *)device->p_stState;
        if (keyboard->wCurrentTab > 1 || (keyboard->ucStatus & INO_C_ucAccessError))
            continue;
        *acquired=1;
        if (scene) {
            unsigned tab=keyboard->wCurrentTab;
#ifndef OSO_VIEW_TEST
            if (keyboard->a_ucTabKey[tab][0xc8] & INO_C_ucKeyDown) jano|=1;
            if (keyboard->a_ucTabKey[tab][0xd0] & INO_C_ucKeyDown) jano|=2;
            if (keyboard->a_ucTabKey[tab][0x39] & INO_C_ucKeyDown) jano|=32;
#endif
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
            if (interactive) {
                oso_vote_take(device);
                continue;
            }
#endif
            vote |= oso_skip_edge(scene,oso_party_paused() || oso_encounter_held(),
                keyboard->a_ucTabKey[tab][0x1c] & INO_C_ucKeyDown,
                keyboard->a_ucTabKey[1-tab][0x1c] & INO_C_ucKeyDown);
            continue;
        }
        for (j = 0; j < sizeof oso_control_scans; ++j)
            if (keyboard->a_ucTabKey[keyboard->wCurrentTab][oso_control_scans[j]] & INO_C_ucKeyDown)
                mask |= 1u << j;
        /* PC Fix entries 10/15 and 14 accept keypad 8 and 9 too.
           Fold each pair before sending so a held action has one history. */
        if (keyboard->a_ucTabKey[keyboard->wCurrentTab][0x48] & INO_C_ucKeyDown)
            mask |= oso_control_bit(0x1e);
        if (keyboard->a_ucTabKey[keyboard->wCurrentTab][0x49] & INO_C_ucKeyDown)
            mask |= oso_control_bit(0x2c);
        if (keyboard->a_ucTabKey[keyboard->wCurrentTab][0x40] & INO_C_ucKeyDown)
            cycle = 1; /* F6 */
    }
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
    if (interactive && !*acquired) oso_vote_take(NULL);
#endif
    if (vote) oso_vote_scene_skip();
#ifndef OSO_VIEW_TEST
    if (scene) {
        extern void oso_jano_capture(unsigned,int);
        oso_jano_capture(jano,*acquired);
    }
#endif
    if (*acquired) oso_view_cycle(cycle);
    return mask;
}

/* A grounded reflex can survive wall contact or a mobile support without
   a rider link. Do not retain or present a walking path through either. */
static int oso_view_clear_ground(DNM_tdstDynamics *dyn)
{
    if (!dyn || DNM_M_bDynamicsIsSlidingGround(dyn) ||
        DNM_M_bDynamicsIsPlatformCrash(dyn) || oso_support_hazard(dyn)) return 0;
    DNM_tdstReport *report=DNM_M_bDynamicsIsCollisionReport(dyn) ?
                            DNM_M_p_stDynamicsGetReport(dyn) : NULL;
    return !report || !(DNM_M_ulReportGetSurfaceState(report)&C_WOT_ulWall);
}

#ifndef OSO_VIEW_TEST
extern int oso_has_interaction(void *actor);
extern int oso_control_sequence(void);

static int oso_view_predictable(HIE_tdstSuperObject *actor)
{
    DNM_tdstDynamics *dyn;
    MS_tdxHandleToStandardGame st;
    if (!actor || actor->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        !actor->hGlobalMatrix || !actor->hLocalMatrix || !actor->hFatherDyn ||
        !actor->hFatherDyn->hGlobalMatrix || actor->hFatherDyn->ulTypeOfLinkedObject==HIE_C_ulActor ||
        !HIE_fn_hGetSuperObjectObject(actor) || !(st=M_GetMSHandle(actor,StandardGame)) ||
        !st->ucHitPoints || st->otObjectFamilyType || st->otObjectModelType ||
        HIE_fn_SO_bIsSuperimposed(actor) ||
        oso_platform_riding(&oso_passengers,oso_snapshot_tick(),oso_seat()) ||
        oso_control_sequence() || oso_has_interaction(actor)) return 0;
    dyn=oso_life_dyn(actor);
    if (!dyn || DNM_M_bDynamicsIsSwim(dyn) || DNM_M_bDynamicsIsHanging(dyn) ||
        oso_rider_linked(dyn)) return 0;
    if (!oso_preview_airborne())
        return DNM_M_bDynamicsIsOnGround(dyn) && oso_reflex(actor,4) && oso_view_clear_ground(dyn);
#if defined(OSO_LANDING_H) && defined(OSO_JOIN_PLACEMENT_H)
    /* Reuse the late joiner's read-only action/reflex pair check. */
    OsoRecovery jump;
    return !DNM_M_bDynamicsIsOnGround(dyn) && oso_view_clear_ground(dyn) &&
           oso_join_jump(actor,&jump);
#else
    return 0;
#endif
}

static void oso_view_refresh(HIE_tdstSuperObject *actor)
{
    HIE_tdstSuperObject *child;
    HIE_fn_vValidateGlobalMatrix(actor);
    for (child = actor->hFirstElementDyn; child; child = child->hNextBrotherDyn)
        HIE_fn_vInvalidateHierarchy(child);
    HIE_fn_vRefreshHierarchy(actor);
}

/* Only trust a local attachment when physics and hierarchy agree. */
static int oso_view_on_platform(HIE_tdstSuperObject *actor)
{
    DNM_tdstDynamics *dyn;
    if (!actor || actor->ulTypeOfLinkedObject != HIE_C_ulActor || !actor->hFatherDyn ||
        actor->hFatherDyn->ulTypeOfLinkedObject != HIE_C_ulActor) return 0;
    dyn = oso_life_dyn(actor);
    return dyn && DNM_M_bDynamicsIsComplexSize(dyn) &&
           DNM_M_hDynamicsGetPlatformSO(dyn) == actor->hFatherDyn;
}

/* Either half of a changing attachment is enough to require the current
 * world transform. A locked rider may have lost its platform handle. */
static int oso_view_attached(HIE_tdstSuperObject *actor)
{
    DNM_tdstDynamics *dyn;
    if (!actor || actor->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        !HIE_fn_hGetSuperObjectObject(actor) || !actor->hFatherDyn ||
        actor->hFatherDyn->ulTypeOfLinkedObject==HIE_C_ulActor) return 1;
    dyn=oso_life_dyn(actor);
    return !dyn || oso_rider_linked(dyn) || DNM_M_bDynamicsIsHanging(dyn) ||
           oso_has_interaction(actor);
}

/* This is the same translation operation as AI's FixePositionPerso. Correct
 * both the physics history and the local transform, then refresh children
 * whose animation matrices were computed at the predicted position. */
static int oso_view_place(HIE_tdstSuperObject *actor, const float xyz[3])
{
    MS_tdxHandleToDynam handle;
    DNM_tdstDynamics *dynamics;
    MTH3D_tdstVector to;
    float before[3];
    int measure, i;
    if (!actor || actor->ulTypeOfLinkedObject != HIE_C_ulActor ||
        !actor->hGlobalMatrix || !actor->hLocalMatrix || !actor->hFatherDyn ||
        !actor->hFatherDyn->hGlobalMatrix || !HIE_fn_hGetSuperObjectObject(actor) ||
        !M_GetMSHandle(actor, StandardGame) ||
        (actor->ulFlags & HIE_C_Flag_Superimposed)) return 0;
    for (i = 0; i < 3; ++i)
        if (!(xyz[i] >= -100000.0f && xyz[i] <= 100000.0f)) return 0;
    measure = actor == GAM_g_hMainCharacterSO && (oso_measure_correction() || oso_preview_ready());
    if (measure) {
        const MTH3D_tdstVector *p = POS_fn_p_stGetTranslationVector(
            HIE_fn_hGetSuperObjectGlobalMatrix(actor));
        if (p) {
            before[0] = p->xX;
            before[1] = p->xY;
            before[2] = p->xZ;
        } else measure = 0;
    }
    to.xX = xyz[0];
    to.xY = xyz[1];
    to.xZ = xyz[2];
    handle = M_GetMSHandle(actor, Dynam);
    dynamics = handle ? fn_p_stDynamGetDynamics(handle) : NULL;
    if (dynamics)
        MEC_vInitTranslation(dynamics, actor, &to);
    else {
        POS_fn_vSetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(actor), &to);
        HIE_fn_vComputeNewRelativeMatrix(actor);
    }
    oso_view_refresh(actor);
    if (M_GetMSHandle(actor, SectInfo) &&
        fn_h_SectInfoGetCurrentSector(M_GetMSHandle(actor, SectInfo)))
        GAM_fn_vSectInfoTestChangeSectorForCharacter(actor);
    if (measure) {
        const MTH3D_tdstVector *p = POS_fn_p_stGetTranslationVector(
            HIE_fn_hGetSuperObjectGlobalMatrix(actor));
        if (p) {
            const float after[3] = {p->xX,p->xY,p->xZ};
            oso_log_correction(before, xyz, after, oso_view_on_platform(actor));
            if (oso_preview_ready() && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
#ifdef OSO_RAZOR_VIEW_H
                oso_razor_view_physical() &&
#endif
                actor==oso_player_actor(oso_seat()) && !memcmp(after,xyz,sizeof after) &&
                oso_view_predictable(actor))
                oso_preview_local(actor,oso_actor_generation(oso_seat()),before);
            else oso_preview_cancel();
        } else oso_preview_cancel();
    } else if (actor==GAM_g_hMainCharacterSO) oso_preview_cancel();
    return 1;
}

/* Rotate a validated clone or confirmed local passenger after translation.
   The Z-axis correction preserves slope, swim pitch and platform bank. */
static void oso_view_pose(HIE_tdstSuperObject *actor, unsigned yaw, unsigned anim)
{
    MS_tdxHandleTo3dData data = M_GetMSHandle(actor, 3dData);
    if (yaw && yaw <= 65536u) {
        POS_tdstCompletePosition *matrix = HIE_fn_hGetSuperObjectGlobalMatrix(actor);
        MTH3D_tdstVector axis[3];
        POS_fn_vGetRotationMatrix(matrix, &axis[0], &axis[1], &axis[2]);
        if (axis[0].xX * axis[0].xX + axis[0].xY * axis[0].xY > 0.000001f) {
            double angle = (yaw - 1u) * (6.283185307179586 / 65536.0)
                         - atan2(axis[0].xY, axis[0].xX);
            double c = cos(angle), s = sin(angle);
            MS_tdxHandleToDynam handle = M_GetMSHandle(actor, Dynam);
            DNM_tdstDynamics *dyn = handle ? fn_p_stDynamGetDynamics(handle) : NULL;
            HIE_tdstSuperObject *child;
            if (isfinite(c) && isfinite(s)) {
                for (int k = 0; k < 3; ++k) {
                    double x = axis[k].xX, y = axis[k].xY;
                    axis[k].xX = (float)(x * c - y * s);
                    axis[k].xY = (float)(x * s + y * c);
                }
                POS_fn_vSetRotationMatrix(matrix, &axis[0], &axis[1], &axis[2]);
                HIE_fn_vComputeNewRelativeMatrix(actor);
                HIE_fn_vValidateGlobalMatrix(actor);
                if (dyn) MEC_vImposeRotationVector(dyn, &axis[0], &axis[1], &axis[2]);
                for (child = actor->hFirstElementDyn; child; child = child->hNextBrotherDyn)
                    HIE_fn_vInvalidateHierarchy(child);
                HIE_fn_vRefreshHierarchy(actor);
            }
        }
    }
    if (anim && data && !fn_uc3dDataGetFlagEndState(data) &&
        !fn_uc3dDataGetFlagModifState(data)) {
        tdxHandleToState state = fn_h3dDataGetCurrentState(data);
        tdstAnim3d *clip = state ? fn_p_stGetAnimInState(state) : NULL;
        if (clip) {
            int frame = oso_anim_correction(anim, clip->uwNumOfA3dGENERAL,
                fn_uw3dDataGetCurrentFrame(data), clip->uwNumberOfFrames,
                clip->ucNumberOfEvents);
            if (frame >= 0) {
                fn_v3dDataSetCurrentFrame(data, (unsigned short)frame);
                fn_v3dDataSetSkipCurrentFrame(data, 0);
            }
        }
    }
}
#endif /* OSO_VIEW_TEST */

typedef struct {
    void *actor;
    uint64_t generation;
    unsigned long epoch, tick;
    unsigned dead, blocked, swim_samples;
    OsoRemoteClock clock;
} OsoViewHistory;
static OsoViewHistory oso_history[4];

/* Compare the live native binding, not just a reusable hierarchy address.
 * Old keys are opaque: only the current rider's parent is inspected. */
typedef struct {
    void *world,*parent,*object,*standard;
    long personal,family,model;
} OsoViewSupport;

static OsoViewSupport oso_view_support(HIE_tdstSuperObject *actor)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    if (!gp_stDynamicWorld || !oso_view_on_platform(actor) || !(so=actor->hFatherDyn) ||
        so->hFatherDyn!=gp_stDynamicWorld || HIE_fn_SO_bIsSuperimposed(so) ||
        !(st=oso_std(so)) || st->h_SuperObject!=so || !oso_local_child(so,st) ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        st->otObjectFamilyType<0 || st->otObjectModelType<0 || !fn_ucStandardGameGetPlatFormType(st))
        return (OsoViewSupport){0};
    return (OsoViewSupport){gp_stDynamicWorld,so,HIE_fn_hGetSuperObjectObject(so),st,
                            st->otObjectPersonalType,st->otObjectFamilyType,st->otObjectModelType};
}

static int oso_view_same_support(OsoViewSupport a,OsoViewSupport b)
{
    return a.parent && a.parent==b.parent && a.world==b.world && a.object==b.object &&
           a.standard==b.standard && a.personal==b.personal && a.family==b.family && a.model==b.model;
}

/* The host can dismount a dead rider at a safe landing while the local
   script is stopped. A reused pool address must never detach a new seat. */
typedef struct {
    HIE_tdstSuperObject *actor;
    uint64_t generation;
    unsigned long epoch;
    OsoViewSupport support;
    unsigned long tick;
} OsoDeadRider;
static OsoDeadRider oso_riders[4];

/* A host dismount need not interrupt the guest's native ride at the
 * same instant. A living rider needs a previous positive match. A stopped
 * spectator can recover after a gap by confirming its exact excluded
 * parent twice. A missing companion never proves the rider left. */
enum { OSO_RIDE_CONFIRMED, OSO_RIDE_LEAVING, OSO_RIDE_DEAD_PENDING };
typedef struct {
    HIE_tdstSuperObject *actor;
    OsoViewSupport support;
    uint64_t generation;
    unsigned long epoch,tick;
    long id;
    int state;
} OsoLiveRide;
static OsoLiveRide oso_live_rides[4];

/* An Always allocation can reuse even the same model, slot and storage.
 * The native free callback precedes reuse; NULL means world teardown. */
static void oso_view_retire_support(void *parent)
{
    for (int i=0;i<4;i++) {
        if (!parent) oso_riders[i]=(OsoDeadRider){0};
        else if (oso_riders[i].support.parent==parent) oso_riders[i].support=(OsoViewSupport){0};
        if (!parent || oso_live_rides[i].support.parent==parent) oso_live_rides[i]=(OsoLiveRide){0};
    }
}

static void oso_view_dismount(int seat,HIE_tdstSuperObject *actor)
{
    unsigned i=seat-1;
    OsoLiveRide *r=&oso_live_rides[i];
    unsigned long tick=oso_snapshot_tick(),epoch=oso_snapshot_epoch();
    uint64_t generation=oso_actor_generation(seat);
    long id=oso_passengers.local_id[i];
    OsoViewSupport support;
    int dead=!!(oso_dead()&(1u<<i));
    int same;
    if (!actor || !generation || actor!=oso_player_actor(seat) ||
        !tick || tick!=oso_passengers.tick || id<=0 ||
        !oso_passengers.local_parent[i] || actor->hFatherDyn!=oso_passengers.local_parent[i] ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_control_sequence() || oso_encounter_held() || oso_remote_scripted(oso_player_anim(seat)))
        goto forget;
    support=oso_view_support(actor);
    if (!support.parent || support.personal>=C_AlwaysObjectType || support.personal!=id-1) goto forget;
#ifndef OSO_VIEW_TEST
    {
        DNM_tdstDynamics *dyn=oso_life_dyn(actor);
        if (!dyn || DNM_M_bDynamicsIsLockPlatform(dyn) || DNM_M_bDynamicsIsHanging(dyn) ||
            DNM_M_bDynamicsIsSwim(dyn) || oso_has_interaction(actor) ||
            HIE_fn_SO_bIsSuperimposed(actor)) goto forget;
    }
#endif
    if (oso_platform_riding(&oso_passengers,tick,seat)) {
        if (dead) goto forget;
        if (oso_passengers.support[i]==actor->hFatherDyn) {
            *r=(OsoLiveRide){actor,support,generation,epoch,tick,id,OSO_RIDE_CONFIRMED};
            return;
        }
        /* A remount on an unresolved actor cannot contradict the parent. */
        if (!oso_passengers.support[i]) goto forget;
    }
    same=actor==r->actor && generation==r->generation && r->epoch==epoch &&
         id==r->id && oso_view_same_support(support,r->support);
    if (same && tick<r->tick) goto forget;
    if (same && tick-r->tick>8) same=0;
    if (dead) {
        int maximum=0;
        if (oso_team_wipe() || oso_health(seat,&maximum)!=0 || maximum<=0) goto forget;
        /* A gap invalidates the old ride. Start a new observation using
           only this tagged, mechanically attached parent and zero HP. */
        if (!same) {
            *r=(OsoLiveRide){actor,support,generation,epoch,tick,id,OSO_RIDE_DEAD_PENDING};
            return;
        }
        if (tick==r->tick) return;
        (void)oso_release_rider(actor,oso_life_dyn(actor));
        goto forget;
    }
    if (!same || r->state==OSO_RIDE_DEAD_PENDING) goto forget;
    if (tick==r->tick) return;
    if (r->state!=OSO_RIDE_LEAVING) {
        r->state=OSO_RIDE_LEAVING;
        r->tick=tick;
        return;
    }
    /* Two distinct fresh host samples exclude this seat on the old
       parent. Let native physics acquire any destination platform. */
    (void)oso_release_rider(actor,oso_life_dyn(actor));
forget:
    *r=(OsoLiveRide){0};
}

static void oso_view_respawn(int seat, HIE_tdstSuperObject *actor)
{
    OsoDeadRider *r=&oso_riders[seat-1];
    unsigned long epoch=oso_snapshot_epoch(),tick=oso_snapshot_tick();
    uint64_t generation=oso_actor_generation(seat);
    if (!tick || oso_passengers.tick!=tick) {
        *r=(OsoDeadRider){0};
        return;
    }
    if (actor && generation && (oso_dead() & (1u<<(seat-1)))) {
        OsoViewSupport current=oso_view_support(actor);
        /* Repeated dead renders may lose the original link. They cannot
           authorize releasing a replacement acquired during this death. */
        if (actor==r->actor && generation==r->generation && epoch==r->epoch &&
            !oso_view_same_support(r->support,current)) current=(OsoViewSupport){0};
        *r=(OsoDeadRider){actor,generation,epoch,current,tick};
#ifndef OSO_VIEW_TEST
        {
            const char *path=getenv("OSO_PASSENGER_LOG");
            FILE *log=path && *path ? fopen(path,"ab") : NULL;
            if (log) {
                fprintf(log,"SPECTATOR %lu %d %d %ld %d %d\n",r->tick,oso_seat(),seat,
                        oso_passengers.local_id[seat-1],actor->hFatherDyn==gp_stDynamicWorld,
                        oso_rider_linked(oso_life_dyn(actor)));
                fclose(log);
            }
        }
#endif
        return;
    }
    if (actor && generation && actor==r->actor && generation==r->generation &&
        epoch==r->epoch && tick>=r->tick && tick-r->tick<=8 &&
        r->support.parent && oso_view_same_support(r->support,oso_view_support(actor))) {
        /* A late packet can already contain a remount. Keep a matching
           parent or one we cannot resolve. Release a verified old ride
           when the host is on a different platform. */
        void *support=oso_passengers.support[seat-1];
        if (!oso_platform_riding(&oso_passengers,tick,seat) ||
            (support && support!=actor->hFatherDyn)) {
            /* A gate can outlast the first alive snapshot. Retry the
               observed mechanical link only, never a new scripted parent. */
            if (oso_control_sequence() || oso_encounter_held() || GAM_g_bEngineFrozen ||
                GAM_g_bInGameMenu) return;
            (void)oso_release_rider(actor,oso_life_dyn(actor));
        }
    }
    *r=(OsoDeadRider){0};
}

/* A confirmed moving parent has already changed the local basis before
 * the camera runs. Reconcile only the passenger's heading. Never borrow
 * an animation, alter local controls or create an attachment from a tag. */
static void oso_view_passenger(int seat,HIE_tdstSuperObject *actor)
{
    unsigned yaw;
    if (!oso_platform_riding(&oso_passengers,oso_snapshot_tick(),seat) ||
        !actor || actor!=oso_player_actor(seat) || !oso_actor_generation(seat) ||
        (oso_dead() & (1u<<(seat-1))) || oso_encounter_held() || oso_control_sequence() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || !oso_view_on_platform(actor) ||
        actor->hFatherDyn!=oso_passengers.support[seat-1]) return;
    yaw=oso_player_yaw(seat);
    if (yaw && yaw<=65536u) oso_view_pose(actor,yaw,0);
}

/* MEC can report mobile ground without acquiring a platform link. The
 * report also retains old obstacle slots and records side impacts. Require
 * both current bits and the same contact object; never follow its address. */
static int oso_view_mobile_ground(DNM_tdstDynamics *dyn)
{
    DNM_tdstReport *report;
    const unsigned long required=C_WOT_ulGround|C_WOT_ulMobile;
    if (!dyn || !DNM_M_bDynamicsIsCollisionReport(dyn) ||
        !(report=DNM_M_p_stDynamicsGetReport(dyn)) ||
        (DNM_M_ulReportGetSurfaceState(report)&required)!=required) return 0;
    void *ground=DNM_M_p_stObstacleGetObject(DNM_M_p_stReportGetGround(report));
    return ground && ground==DNM_M_p_stObstacleGetObject(DNM_M_p_stReportGetCharacter(report));
}

/* Use the host's path for remote clones only. Local placement, world
 * geometry and animation event timing continue to use the latest pair. */
static int oso_view_remote(int seat, HIE_tdstSuperObject *actor, const float target[3])
{
    OsoViewHistory *h = &oso_history[seat - 1];
    unsigned long tick = oso_snapshot_tick(), epoch = oso_snapshot_epoch();
    uint64_t generation = oso_actor_generation(seat);
    unsigned dead = (unsigned)oso_dead() & (1u << (seat - 1));
    unsigned attached = oso_view_attached(actor) || oso_platform_riding(&oso_passengers,tick,seat);
    unsigned yaw = oso_player_yaw(seat), anim = oso_player_anim(seat);
    unsigned blocked=attached || oso_control_sequence() || oso_remote_scripted(anim) ||
                     oso_view_mobile_ground(oso_life_dyn(actor));
    uint32_t now=oso_remote_time();
    const OsoRemoteTrail *trail=oso_remote_trail(seat);
    float xyz[3];
    int same = generation && h->actor == actor && h->generation == generation &&
               epoch == h->epoch && dead == h->dead;
    int continuous=same && !dead && !blocked && !h->blocked && !oso_encounter_held() &&
                   !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu;
    if (yaw > 65536u) yaw = 0;
    for (int k = 0; k < 3; ++k) {
        if (!(target[k] >= -100000.0f && target[k] <= 100000.0f)) return 0;
        xyz[k] = target[k];
    }
    /* A platform has already advanced to the new host transform. Keep the
       rider on that same tick through the first dismounted snapshot. */
    oso_remote_present(&h->clock,trail,tick,now,continuous,xyz,&yaw);
    if (!oso_view_place(actor, xyz)) return 0;
#ifndef OSO_VIEW_TEST
    {
        static int checked;
        static FILE *trace;
        if (!checked) {
            const char *path=getenv("OSO_REMOTE_LOG");
            checked=1;
            if (path && *path && getenv("R2_REGRESS_OUT")) trace=fopen(path,"a");
        }
        if (trace) {
            fprintf(trace,"REMOTE %lu %lu %d %llu %u %u %d %u %.9g %.9g %.9g %.9g %.9g %.9g %u %u %u %u\n",
                epoch,tick,seat,(unsigned long long)generation,now,h->clock.lag,
                continuous,trail ? trail->count : 0,target[0],target[1],target[2],
                xyz[0],xyz[1],xyz[2],oso_player_yaw(seat),yaw,h->clock.from_tick,h->clock.to_tick);
            fflush(trace);
        }
    }
#endif
    /* A client clone can predate the authoritative swim handoff. Require
       the matching controller on the live local hero and four distinct
       host confirmations of swim idle. Never copy a script or skip inputs. */
    if (!same) h->swim_samples=0;
    if (!same || tick!=h->tick) {
        int local=oso_seat();
        if (!generation || dead || attached || local<1 || local>4 ||
            (oso_dead() & (1u<<(local-1))) || (anim>>16)!=50 ||
            !GAM_g_hMainCharacterSO || !oso_reflex(GAM_g_hMainCharacterSO,7) ||
            (oso_actor_anim(local)>>16)!=50 || oso_actor_anim(seat)!=oso_pack_anim(105,0,1))
            h->swim_samples=0;
        else {
            if (h->swim_samples<4) ++h->swim_samples;
            if (h->swim_samples==4 && oso_seed_swimmer(actor,GAM_g_hMainCharacterSO,1))
                h->swim_samples=5;
        }
    }
    /* Do not rewind a clip on repeated render passes for the same packet. */
    oso_view_pose(actor, yaw, same && tick == h->tick ? 0u : anim);
    h->blocked = blocked || (same && tick == h->tick && h->blocked);
    h->actor = actor;
    h->generation = generation;
    h->epoch = epoch;
    h->tick = tick;
    h->dead = dead;
    return 1;
}

/* Optional regression evidence. A DRAW means the character made it through
 * native culling with a nonempty hierarchy. It does not prove pixel output. */
static FILE *oso_view_log;
static unsigned long oso_view_step;
static int oso_view_slot;
static void *oso_view_actors[4];
#if defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
static unsigned long oso_traversal_tick,oso_traversal_epoch;
static uint64_t oso_traversal_lease[4];
#endif

/* In GameEng.c via oso_view.h. A full guest step polls before AI and
 * applies WORLD after AI. Keep the last placed zero-HP spectator stopped
 * through that final interval only. No state is copied from a survivor. */
#if defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
typedef struct {
    HIE_tdstSuperObject *actor,*world;
    MS_tdxHandleToStandardGame st;
    uint64_t generation;
    unsigned long epoch,visit,tick;
    int local;
} OsoGuestReturn;
static OsoGuestReturn oso_guest_dead[4];
static int oso_guest_return_pending;
static FILE *oso_guest_visibility;

/* Dedicated opt-in stream: existing VIEW consumers expect fixed row groups.
 * Sample roots even in a scene, without assigning a seat to its cast. */
static void oso_guest_return_trace(int local,int ordinary)
{
    static int checked;
    if (!checked) {
        const char *path=getenv("OSO_RETURN_VISIBILITY_LOG");
        checked=1;
        if (path && *path) oso_guest_visibility=fopen(path,"ab");
    }
    if (!oso_guest_visibility) return;
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *so=oso_player_actor(i+1);
        MS_tdxHandleToStandardGame st;
        MS_tdxHandleTo3dData data;
        tdstAChannel *ch;
        unsigned channels=0,geometry=0,positive=0;
        if (!so || !(st=oso_std(so)) || st->otObjectFamilyType || st->otObjectModelType) continue;
        data=M_GetMSHandle(so,3dData);
        ch=data ? fn_h3dDataGetFirstActiveChannel(data) : NULL;
        for (;ch && channels<256;ch=ch->p_stNextActiveChannel) {
            HIE_tdstSuperObject *part=ch->hSupObject;
            ++channels;
            if (!part || part->ulTypeOfLinkedObject!=HIE_C_ulPO ||
                !HIE_fn_hGetSuperObjectObject(part)) continue;
            ++geometry;
            if (!HIE_fn_SO_bIsHidden(part) && part->fTransparenceLevel>0) ++positive;
        }
        fprintf(oso_guest_visibility,
            "RETURN_ROOT %lu %lu %d %d %llu %lu %d %u %u %u %u %lu %lu %ld %.9g %ld %u %u %u %u %d\n",
            oso_snapshot_epoch(),oso_snapshot_tick(),local,i+1,(unsigned long long)oso_actor_generation(i+1),
            oso_scene_id(),ordinary && oso_view_actors[i]==so,(unsigned)oso_dead(),
            (unsigned)st->ucHitPoints,oso_hero_terminal(so),oso_actor_anim(i+1),
            (unsigned long)st->ulCustomBits,(unsigned long)so->ulFlags,(long)so->lDrawModeMask,
            (double)so->fTransparenceLevel,(long)so->lNumberOfElementsDyn,(unsigned)oso_reflex(so,14),
            channels,geometry,positive,ch!=NULL);
    }
    fflush(oso_guest_visibility);
}

/* Called after the normal dead guard, before borrowing a pad. No extra
 * poll. The ordinary view pass retires all observations, even on failure. */
int oso_guest_return_wait(void *actor)
{
#if defined(OSO_CONTACT_GUEST) && defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
    extern int oso_m7_wait(void *);
    if (oso_m7_wait(actor)) return 1;
#endif
    if (!oso_guest_return_pending || !actor) return 0;
    int local=oso_seat();
    if (local<1 || local>4) return 0;
    for (int i=0;i<4;i++) {
        const OsoGuestReturn *r=oso_guest_dead+i;
        HIE_tdstSuperObject *so=r->actor;
        MS_tdxHandleToStandardGame st;
        unsigned long tick;
        int max=0;
        if (actor!=so || local!=r->local || gp_stDynamicWorld!=r->world ||
            so!=oso_player_actor(i+1) || oso_actor_generation(i+1)!=r->generation ||
            oso_snapshot_epoch()!=r->epoch || oso_scene_visit()!=r->visit ||
            !(tick=oso_snapshot_tick()) || tick<=r->tick || tick-r->tick>8 ||
            !oso_guest_return_pair(tick) || oso_scene_active() || oso_control_sequence() ||
            GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_bonus_view_guest() ||
            oso_shell_proxy_rider(i+1) || oso_ski_view_rider(i+1) ||
            oso_mine_view_rider(i+1) || oso_razor_view_rider(i+1) ||
            g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
            !oso_level() || _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
            g_stEngineStructure.g_hNextMainActor ||
            GAM_g_hMainCharacterSO!=oso_player_actor(local) ||
            (oso_dead()&(1u<<i)) || oso_health(i+1,&max)<=0 ||
            !(st=oso_std(so)) || st!=r->st || st->ucHitPoints || !st->ucHitPointsMax ||
            st->otObjectFamilyType || st->otObjectModelType ||
            (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
            (st->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitNoMechanic)) ||
            so->hFatherDyn!=gp_stDynamicWorld || HIE_fn_SO_bIsHidden(so) ||
            HIE_fn_SO_bIsSuperimposed(so) || !so->hGlobalMatrix || !so->hLocalMatrix ||
            !oso_life_dyn(so) || oso_rider_linked(oso_life_dyn(so)) || oso_has_interaction(so) ||
            (!oso_reflex(so,4) && oso_hero_terminal(so)!=22)) continue;
        if (oso_guest_visibility)
            fprintf(oso_guest_visibility,"RETURN_WAIT %lu %lu %d %d %llu %lu\n",
                    r->epoch,tick,local,i+1,(unsigned long long)r->generation,r->tick);
        return 1;
    }
    return 0;
}

/* No observer survives a failed view, visit change, or scene-only pass.
 * The first following ordinary dead placement can arm a fresh record. */
static void oso_guest_return_placed(int local)
{
    unsigned long tick=oso_snapshot_tick(),epoch=oso_snapshot_epoch(),visit=oso_scene_visit();
    oso_guest_return_trace(local,1);
    if (!epoch || !visit || !tick || oso_passengers.tick!=tick || !gp_stDynamicWorld ||
        !oso_guest_return_pair(tick) || oso_scene_active() || oso_control_sequence() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || g_stEngineStructure.g_hNextMainActor ||
        GAM_g_hMainCharacterSO!=oso_player_actor(local)) return;
    for (int i=0;i<4;i++) {
        HIE_tdstSuperObject *so=oso_view_actors[i];
        MS_tdxHandleToStandardGame st;
        uint64_t generation=oso_actor_generation(i+1);
        int max=0;
        if (!so || !generation || so!=oso_player_actor(i+1) || !(st=oso_std(so)) ||
            st->otObjectFamilyType || st->otObjectModelType) continue;
        if ((oso_dead()&(1u<<i)) && !st->ucHitPoints && oso_health(i+1,&max)==0 && max>0) {
            oso_guest_dead[i]=(OsoGuestReturn){so,gp_stDynamicWorld,st,generation,epoch,visit,tick,local};
            oso_guest_return_pending=1;
        }
    }
}
#endif


#ifdef OSO_SKI_VIEW_H
/* Ski_60 #19 I2/r1 n4 reads fixed Rayman.Position, not MainActor.
 * The pilot STATE can be the installed #36 instead. Supply just this
 * expression with the authored #36 M16 fixed-body operand. No transform,
 * script memory, comparison or contact is written here. */
void oso_ski_water_read(void *caller,void *target,void *site,MTH3D_tdstVector *value)
{
    static const OsoSkiType school={19,13,18};
    OsoSkiView s;
    HIE_tdstSuperObject *hero=target;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    AI_tdstMacro *macro;
    const OsoVehicleFrame *f;
    float xyz[3];
    if (!oso_ski_view.valid || oso_ski_view.pair!=oso_ski_view_60 ||
        !caller || !hero || !value || hero!=GAM_g_hMainCharacterSO ||
        !oso_ski_view_match(caller,&school)) return;
    s=oso_ski_view;
    /* Poll precedes dynamics, view_apply follows it. Validate the new
     * companion against the last placed identities, including repeats. */
    if (!s.local || s.local>4 || s.frame.pilot!=s.local || oso_view_slot!=(int)s.local ||
        oso_view_actors[s.local-1]!=hero || s.world!=gp_stDynamicWorld ||
        ((HIE_tdstSuperObject *)caller)->hFatherDyn!=s.world ||
        !(f=oso_vehicle_frame(oso_snapshot_tick())) || f->tick<s.frame.tick ||
        f->phase!=2 || f->id!=36 || f->family!=20 || f->model!=26 ||
        f->pilot!=s.local || !f->owner || f->owner!=s.frame.owner ||
        f->passengers!=s.frame.passengers || !f->hp || f->hp>f->maxhp ||
        (f->tick==s.frame.tick && !oso_ski_view_same(&s.frame,f)) ||
        !oso_position(s.local,xyz) || memcmp(xyz,f->xyz,sizeof xyz) ||
        GAM_g_bInGameMenu || GAM_g_bEngineFrozen || oso_link_stalled() ||
        oso_party_paused() || oso_encounter_held() || oso_control_sequence()) return;
    s.frame=*f;
    if (!oso_ski_view_context(&s) || !oso_ski_view_ready(&s) ||
        !oso_ski_view_world(&s) || !oso_std(hero)->ucHitPoints ||
        (s.frame.tick==oso_ski_view.frame.tick &&
         memcmp(&s.body[1].to,&oso_ski_view.body[1].to,sizeof s.body[1].to))) return;
    m=oso_key_mind(caller);
    if (!m || !(c=oso_mushroom_table(m->p_stIntelligence,3)) ||
        (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=3 ||
        m->p_stIntelligence->p_stCurrentComport!=c+1 ||
        c[1].ucNbRules!=1 || !c[1].p_stRules || !(n=AI_M_GetNodeInterpret(c[1].p_stRules)) ||
        site!=n+4 || n[0].eType!=E_ti_Operator || n[0].uParam.lValue!=eOperator_Affect ||
        n[1].eType!=E_ti_DsgVarRef || n[1].uParam.lValue ||
        n[2].eType!=E_ti_Operator || n[2].uParam.lValue!=eOperator_Dot ||
        n[3].eType!=E_ti_PersoRef || n[3].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(hero) ||
        n[4].ucDepth!=3 || n[4].eType!=E_ti_Field || n[4].uParam.lValue!=eField_Position ||
        n[5].eType!=E_ti_KeyWord || n[5].uParam.lValue!=eKeyWord_If ||
        n[6].eType!=E_ti_Condition || n[6].uParam.lValue!=eCond_Lesser ||
        n[7].eType!=E_ti_Operator || n[7].uParam.lValue!=eOperator_GetVectorZ ||
        n[8].eType!=E_ti_DsgVarRef || n[8].uParam.lValue ||
        n[9].eType!=E_ti_DsgVarRef || n[9].uParam.lValue!=1 ||
        n[10].eType!=E_ti_KeyWord || n[10].uParam.lValue!=eKeyWord_Then) return;
    /* I2/r1 starts with the shared hold macro. d0 is the host's
     * reciprocal serpent link; use the validated WORLD #37, never a
     * guest DSG pointer (the guest does not run the launch). */
    m=oso_key_mind(s.body[0].actor);
    if (!m || !(c=oso_mushroom_table(m->p_stIntelligence,14)) ||
        (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=14 ||
        c[1].ucNbRules!=3 || !c[1].p_stRules || !(n=AI_M_GetNodeInterpret(c[1].p_stRules)) ||
        n->eType!=E_ti_MacroRef || !(macro=n->uParam.p_stMacro) ||
        !AI_M_GetMacroInitTree(macro) || !(n=AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(macro))))
        return;
#define OSO_HOLD(i,d,k) (n[i].ucDepth==(d) && n[i].eType==E_ti_##k)
    if (!OSO_HOLD(0,1,Procedure) || n[0].uParam.lValue!=eProc_FixePositionPerso ||
        !OSO_HOLD(1,2,PersoRef) || n[1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(hero) ||
        !OSO_HOLD(2,2,Operator) || n[2].uParam.lValue!=eOperator_VectorPlusVector ||
        !OSO_HOLD(3,3,Operator) || n[3].uParam.lValue!=eOperator_Dot ||
        !OSO_HOLD(4,4,DsgVarRef) || n[4].uParam.lValue ||
        !OSO_HOLD(5,4,Field) || n[5].uParam.lValue!=eField_Position ||
        !OSO_HOLD(6,3,Vector) || !OSO_HOLD(7,4,Real) || n[7].uParam.xValue!=0 ||
        !OSO_HOLD(8,4,Real) || n[8].uParam.xValue!=0 ||
        !OSO_HOLD(9,4,Real) || n[9].uParam.xValue!=3) return;
#undef OSO_HOLD
    *value=s.body[1].to;
    value->xZ+=n[9].uParam.xValue;
}
#endif

/* The camera reads the global transform. The renderer pushes the local
   matrix on its stack. Borrow both only during one of those calls, then
   restore them byte-for-byte before any simulation or world capture. */
static struct {
    HIE_tdstSuperObject *actor;
    POS_tdstCompletePosition global,local;
    float dx,dy,dz;
    int pass;
} oso_display;

static void oso_preview_begin(int pass)
{
    HIE_tdstSuperObject *actor=GAM_g_hMainCharacterSO;
    int seat=oso_view_slot;
    MTH3D_tdstVector *position,to;
    POS_tdstCompletePosition *matrix;
    float x,y,z;
#ifdef OSO_RAZOR_VIEW_H
    if (!oso_razor_view_physical()) {
        oso_preview_cancel();
        return;
    }
#endif
#ifdef OSO_SHELL_PROXY_H
    if (oso_shell_proxy_rider(seat) || oso_ski_view_rider(seat) || oso_mine_view_rider(seat)) return;
#endif
    if (!seat || seat!=oso_seat() || oso_display.actor || !actor ||
        actor!=oso_view_actors[seat-1] || GAM_g_bInGameMenu || GAM_g_bEngineFrozen ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !oso_preview_offset(actor,oso_actor_generation(seat),&x,&y,&z) ||
        actor!=oso_player_actor(seat) || !oso_view_predictable(actor)) return;
    matrix=HIE_fn_hGetSuperObjectGlobalMatrix(actor);
    position=POS_fn_p_stGetTranslationVector(matrix);
    if (!position || !actor->hLocalMatrix || actor->hLocalMatrix==actor->hGlobalMatrix) return;
    memcpy(&oso_display.global,matrix,sizeof oso_display.global);
    memcpy(&oso_display.local,actor->hLocalMatrix,sizeof oso_display.local);
    to=*position;
    to.xX+=x; to.xY+=y; to.xZ+=z;
    oso_display.dx=to.xX-position->xX;
    oso_display.dy=to.xY-position->xY;
    oso_display.dz=to.xZ-position->xZ;
    oso_display.actor=actor;
    oso_display.pass=pass;
    POS_fn_vSetTranslationVector(matrix,&to);
    HIE_fn_vComputeNewRelativeMatrix(actor);
    oso_view_refresh(actor);
}

static void oso_preview_end(void)
{
    HIE_tdstSuperObject *actor=oso_display.actor;
    if (!actor) return;
    memcpy(actor->hGlobalMatrix,&oso_display.global,sizeof oso_display.global);
    memcpy(actor->hLocalMatrix,&oso_display.local,sizeof oso_display.local);
    oso_view_refresh(actor);
    oso_preview_report(oso_display.pass,oso_display.dx,oso_display.dy,oso_display.dz,
        !memcmp(actor->hGlobalMatrix,&oso_display.global,sizeof oso_display.global) &&
        !memcmp(actor->hLocalMatrix,&oso_display.local,sizeof oso_display.local));
    oso_display.actor=NULL;
}

void oso_view_drawn(void *actor)
{
    int i;
    if (!oso_view_log || !oso_view_slot || !actor) return;
    for (i = 0; i < 4; ++i) {
        if (actor == oso_view_actors[i]) {
            fprintf(oso_view_log, "DRAW %lu %d\n", oso_view_step, i + 1);
            fflush(oso_view_log);
            break;
        }
    }
}

#ifndef OSO_VIEW_TEST
static void oso_camera_submit(unsigned mask,int acquired);
#else
#define oso_camera_submit oso_send
#endif

#if defined(OSO_SKI_VIEW_H) && !defined(OSO_VIEW_TEST)
static int oso_ski_passenger_view(int,const float [3]);
#endif

#if defined(OSO_CONTACT_GUEST) && defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
static void oso_m7_drop(void);
#endif
static void oso_view_apply(void)
{
    float players[4][3] = {{0}};
    HIE_tdstSuperObject *actor;
    int seat, i, j, acquired, local_ok, remote_ok = 0;
    unsigned mask;
#ifndef OSO_VIEW_TEST
    static int log_checked;
#endif
    oso_view_slot = 0;
#if defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
    oso_guest_return_pending=0;
    memset(oso_guest_dead,0,sizeof oso_guest_dead);
#endif
    /* The step polled before oso_actor_tick. A second receive here could
       expose a new seat to the camera before its clone has been allocated. */
#ifndef OSO_VIEW_TEST
    { extern void oso_guide_poll(void); oso_guide_poll(); }
#endif
    seat = oso_seat();
    if (seat < 1 || seat > 4 || g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        _stricmp(g_stEngineStructure.szLevelName, oso_level()) != 0) {
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
        oso_vote_take(NULL);
#endif
#if defined(OSO_CONTACT_GUEST) && defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
        oso_m7_drop();
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_VIEW_TEST)
        oso_ski_passage_offline();
#endif
#ifdef OSO_RAZOR_VIEW_H
        oso_razor_view_invalidate();
#endif
        memset(oso_history, 0, sizeof oso_history);
        memset(oso_riders, 0, sizeof oso_riders);
        memset(oso_live_rides,0,sizeof oso_live_rides);
        oso_preview_cancel();
        return;
    }
    /* Polling continues during a unanimous pause. Do not advance input,
       correction history or prediction until the host resumes. */
    if (oso_party_paused() || oso_reconnecting()) {
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
        oso_vote_take(NULL);
#endif
#if defined(OSO_CONTACT_GUEST) && defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
        oso_m7_drop();
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_VIEW_TEST)
        oso_ski_passage_offline();
#endif
#ifdef OSO_RAZOR_VIEW_H
        oso_razor_view_invalidate();
#endif
        memset(oso_live_rides,0,sizeof oso_live_rides);
        oso_send(0,0);
        oso_preview_cancel();
        memset(oso_history,0,sizeof oso_history);
        return;
    }
    mask = oso_view_keys(&acquired);
    if (oso_dead() & (1u << (seat - 1))) mask = 0;
    if (!oso_position(seat, players[seat - 1])) {
#if defined(OSO_CONTACT_GUEST) && defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
        oso_m7_drop();
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_VIEW_TEST)
        oso_ski_passage_reset();
#endif
#ifdef OSO_RAZOR_VIEW_H
        oso_razor_view_invalidate();
#endif
        oso_send(0,0);
        memset(oso_live_rides,0,sizeof oso_live_rides);
        memset(oso_history, 0, sizeof oso_history);
        oso_preview_cancel();
        return;
    }
    /* Always keep the local player attached to the original hero handle.
     * The camera and its scripts follow this handle on both clients. */
    memset(oso_view_actors, 0, sizeof(oso_view_actors));
#ifdef OSO_BONUS_VIEW_H
    if (oso_bonus_view_guest()) {
#if defined(OSO_CONTACT_GUEST) && defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
        oso_m7_drop();
#endif
        oso_send(mask,acquired);
        oso_preview_cancel();
        memset(oso_history,0,sizeof oso_history);
        oso_apply_world(oso_world_line());
        oso_sync_credit();
        return;
    }
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_VIEW_TEST)
    int ski_tail=oso_ski_passage.ride.valid && oso_ski_passenger_view(seat,players[seat-1]);
    if (ski_tail) mask=0;
    if (ski_tail || oso_scene_active()) {
#else
    if (oso_scene_active()) {
#endif
#ifdef OSO_RAZOR_VIEW_H
        oso_razor_view_invalidate();
#endif
        memset(oso_live_rides,0,sizeof oso_live_rides);
        memset(oso_history, 0, sizeof oso_history);
        oso_preview_cancel();
#if defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
        oso_guest_return_trace(seat,0);
#ifdef OSO_CONTACT_GUEST
        { extern void oso_m7_view(int,int); oso_m7_view(seat,0); }
#endif
#endif
        /* Let the native scene move its own cast. */
        oso_apply_world(oso_world_line());
        oso_camera_submit(mask,acquired);
        oso_sync_credit();
        return;
    }
    /* Refresh corrected parents before placing riders. Otherwise the
     * platform hierarchy applies its displacement a second time to a
     * rider already positioned in host world coordinates. */
    oso_apply_world(oso_world_line());
#ifdef OSO_SHELL_PROXY_H
    if (oso_shell_proxy_map()) {
        /* The relay already checked the owner's identity against this
           tick's OWNERS and the ready sockets before forwarding VEHICLE. */
        const OsoVehicleFrame *f=oso_vehicle_frame(oso_snapshot_tick());
        oso_shell_proxy_apply(f,oso_snapshot_epoch(),f ? f->owner : 0);
    }
    if (oso_ski_view_map()) oso_ski_view_apply();
    if (oso_mine_view_map()) oso_mine_view_apply();
#endif
#ifdef OSO_RAZOR_VIEW_H
    if (oso_razor_view_map()) oso_razor_view_apply();
#endif
    oso_camera_submit(mask,acquired);
    oso_view_dismount(seat,GAM_g_hMainCharacterSO);
    oso_view_respawn(seat,GAM_g_hMainCharacterSO);
    local_ok = oso_view_place(GAM_g_hMainCharacterSO, players[seat - 1]);
    if (local_ok) {
        oso_view_actors[seat - 1] = GAM_g_hMainCharacterSO;
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_VIEW_TEST)
        oso_ski_passage_arm(seat,players[seat-1]);
#endif
        oso_view_passenger(seat,GAM_g_hMainCharacterSO);
    }
    else oso_preview_cancel();
    for (i = 0; i < 4; ++i) {
        if (i + 1 == seat || !oso_position(i + 1, players[i])) continue;
        actor = (HIE_tdstSuperObject *)oso_player_actor(i + 1);
        if (!actor || actor == GAM_g_hMainCharacterSO) continue;
        for (j = 0; j < i; ++j)
            if (oso_view_actors[j] == actor) break;
        if (j != i) continue;
        oso_view_dismount(i+1,actor);
        oso_view_respawn(i+1,actor);
#ifdef OSO_SHELL_PROXY_H
        if (oso_shell_proxy_rider(i+1) || oso_ski_view_rider(i+1) || oso_mine_view_rider(i+1) ||
            oso_razor_view_rider(i+1)) {
            oso_history[i]=(OsoViewHistory){0};
            if (!oso_view_place(actor,players[i])) continue;
        } else
#endif
        if (!oso_view_remote(i + 1, actor, players[i])) continue;
        oso_view_actors[i] = actor;
        remote_ok = 1;
    }
    for (i = 0; i < 4; ++i) {
        if (!oso_view_actors[i] || i + 1 == seat) oso_history[i] = (OsoViewHistory){0};
        if (!oso_view_actors[i]) oso_live_rides[i]=(OsoLiveRide){0};
    }
    oso_sync_credit();

#ifndef OSO_VIEW_TEST
    if (!log_checked) {
        const char *path = getenv("OSO_VIEW_LOG");
        log_checked = 1;
        if (path && *path) oso_view_log = fopen(path, "ab");
    }
#endif
#if defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
    oso_traversal_tick=oso_snapshot_tick();
    oso_traversal_epoch=oso_snapshot_epoch();
    for (i=0;i<4;i++) oso_traversal_lease[i]=oso_view_actors[i] ? oso_actor_generation(i+1) : 0;
#endif
    oso_view_slot = seat;
#if defined(OSO_LIFE_H) && !defined(OSO_VIEW_TEST)
#ifdef OSO_CONTACT_GUEST
    { extern void oso_m7_view(int,int); oso_m7_view(seat,1); }
#endif
    oso_guest_return_placed(seat);
#endif
    if (oso_view_log) {
#ifdef OSO_SHELL_PROXY_H
        oso_ski_view_receipt(oso_view_log);
        oso_mine_view_receipt(oso_view_log);
        oso_razor_view_receipt(oso_view_log);
        if (oso_shell_proxy_rider(seat)) {
            OsoShellProxy *s=&oso_shell_proxy;
            MTH3D_tdstVector *p=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(s->shell));
            fprintf(oso_view_log,"SHELL_VIEW %lu %d %u %u %u %lu %.9g %.9g %.9g\n",
                    s->tick,seat,s->phase,s->pilot,s->members,(unsigned long)s->owner,
                    p->xX,p->xY,p->xZ);
        }
#endif
        fprintf(oso_view_log, "VIEW %lu %d %u %d %d %.9g %.9g %.9g %.9g %.9g %.9g\n",
                ++oso_view_step, seat, mask, local_ok, remote_ok,
                players[0][0], players[0][1], players[0][2],
                players[1][0], players[1][1], players[1][2]);
        for (i = 2; i < 4; ++i)
            if (oso_view_actors[i])
                fprintf(oso_view_log, "VIEW_EXTRA %lu %d %.9g %.9g %.9g\n",
                        oso_view_step, i + 1, players[i][0], players[i][1], players[i][2]);
        fflush(oso_view_log);
    }
}
/* Guest presentation only. Included at the end of oso_view.h. */
#if defined(OSO_CONTACT_GUEST) && !defined(OSO_VIEW_TEST)
#include "GAM/Family.h"
#include "GAM/A3d.h"
#include "GAM/a3x_mem.h"

/* PC Fix family: general animation, zero-based family slot, frames.
 * The wire number is never an index into a native table. */
static const struct { unsigned short id,slot,frames; } oso_traversal_clips[]={
    {7,7,12},
    {10,10,40},{11,11,32},{14,14,27},{15,15,5},{16,16,4},
    {19,20,41},{20,21,18},{28,30,43},
    {30,32,46},{31,33,22},{32,34,22},{33,35,22},{34,36,22},
    {35,37,14},{36,38,16},{37,39,14},{38,40,11},{39,41,12},
    {40,42,7},{41,43,9},{42,44,9},{43,45,36},
    {46,48,37},{47,49,19},{48,50,17},{49,51,7},{50,52,29},
    {51,53,23},{52,54,29},{53,55,22},{54,56,22},{55,57,29},
    {69,76,47},{71,80,29},{73,82,7},{74,83,17},{75,84,7},
    {106,119,31},{107,120,32},{108,121,35},{109,122,8},
    {110,123,12},{111,124,13},{112,125,14},{113,126,11},{114,127,10},
    {128,145,18},{131,149,6},{135,153,103}
};

static tdstAnim3d *oso_traversal_clip(MS_tdxHandleTo3dData d,unsigned packed)
{
    unsigned number=packed&65535u,id=packed>>16;
    if (!number || !d || !d->h_Family || d->h_Family->otObjectFamilyType!=0 ||
        d->ulNumberOfChannels!=49 || d->h_Family->ulNumberOfChannels!=49 ||
        LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=312 ||
        !d->h_CurrentObjectsTable || d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
        !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=165) return NULL;
    for (unsigned i=0;i<sizeof oso_traversal_clips/sizeof *oso_traversal_clips;i++) {
        tdxHandleToState s;
        tdstAnim3d *a;
        if (id!=oso_traversal_clips[i].id || number>oso_traversal_clips[i].frames) continue;
        s=LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
        for (unsigned j=0;s && j<oso_traversal_clips[i].slot;j++)
            s=LST2_M_StaticGetNextElement(s);
        if (!s || !(a=s->p_stAnim) || a->uwNumOfA3dGENERAL!=id ||
            a->uwNumberOfFrames!=oso_traversal_clips[i].frames || a->d_stMorphDataArray)
            return NULL;
        return a;
    }
    return NULL;
}

/* Only shared Fix data below the map reset. */
static int oso_traversal_range(unsigned stack,unsigned long first,unsigned long count)
{
    const tdstStackInfos *s=tdstStacks+stack;
    return s->ulResetPos<=s->ulStackPos && s->ulStackPos<=s->ulMaxPos &&
        first<s->ulResetPos && count<=s->ulResetPos-first;
}

/* Valid only inside one synchronous, culled-in actor submission. */
static struct {
    HIE_tdstSuperObject *node[14];
    POS_tdstCompletePosition matrix[14];
    void *physical[14];
    unsigned active,split;
} oso_traversal;

static void oso_traversal_project(MS_tdxHandleTo3dData d,tdstAnim3d *a,
                                  unsigned short frame,POS_tdstCompletePosition *camera)
{
    tdstFrame3d sample={0};
    tdstAChannel channels[14]={0};
    HIE_tdstSuperObject nodes[14]={0};
    POS_tdstCompletePosition local[14],drawn[14];
    const tdstA3dGENERAL *g;
    const tdstOnlyFrame *f;
    const tdstA3dChannel *parts;
    unsigned parent[14]={0},ready=0,mask=0,n=a->ucMaxNumberOfElements;
    const tdstAnim3d *shown=d->stFrame3d.p_stAnim;
    if (!shown || shown->d_stMorphDataArray || !d->hArrayOfChannels ||
        !d->stFrame3d.ucMatrixUpdated || !d->stFrame3d.p_stArrayOfElts3d ||
        shown->ucMaxNumberOfElements>d->wSizeOfArrayOfElts3d ||
        shown->ucMaxNumberOfElements<8 || shown->ucMaxNumberOfElements>11 ||
        (n!=9 && n!=11) || !p_stA3dGeneral || !p_stChannels || !p_stOnlyFrames ||
        !p_stFrames || !p_stNTTO || !p_stFramesKF || !p_stKeyFrames ||
        !p_stAngularSpeedQuats || !p_stSpeedVectors ||
        !oso_traversal_range(eStackA3dGENERAL,a->uwNumOfA3dGENERAL,1)) return;
    g=p_stA3dGeneral+a->uwNumOfA3dGENERAL;
    if (g->uwNumberOfChannels!=n || g->uwNumberOfFrames!=a->uwNumberOfFrames ||
        g->uwStartFrame || g->uwNumberOfMorphData ||
        !oso_traversal_range(eStackOnlyFrames,g->uwNumOfFirstOnlyFrame,g->uwNumberOfFrames) ||
        !oso_traversal_range(eStackChannels,g->uwNumOfFirstChannel,n)) return;
    f=p_stOnlyFrames+g->uwNumOfFirstOnlyFrame+frame;
    parts=p_stChannels+g->uwNumOfFirstChannel;
    for (unsigned i=0;i<n;i++) {
        unsigned s=parts[i].uwChannelNumber,index;
        const tdstNTTO *obj;
        const tdstObjectsTableElement *entry;
        int key;
        if (s!=(i<9 ? i : i+3) ||
            !oso_traversal_range(eStackFrames,parts[i].uwNumOfFirstFrame,1u+f->uwNumOfSavedFrame) ||
            !oso_traversal_range(eStackFramesKF,parts[i].ulNumOfFirstFrameKF,g->uwNumberOfFrames)) return;
        key=p_stFramesKF[parts[i].ulNumOfFirstFrameKF+frame];
        if (key<0 || !oso_traversal_range(eStackKeyFrames,key,1) ||
            (!(p_stKeyFrames[key].uwMask&SEB_xMaskLastKey) &&
             !oso_traversal_range(eStackKeyFrames,key,2)) ||
            ((p_stKeyFrames[key].uwMask&SEB_xTypeWrapLastKey) &&
             !oso_traversal_range(eStackKeyFrames,p_stFramesKF[parts[i].ulNumOfFirstFrameKF],1))) return;
        index=p_stFrames[parts[i].uwNumOfFirstFrame+f->uwNumOfSavedFrame].uwNumOfNTTO;
        if (!oso_traversal_range(eStackNTTO,index,1)) return;
        obj=p_stNTTO+index;
        if ((obj->uwTypeOfObject&255)!=TE_GraphicObject || obj->ucTransparency!=255 ||
            obj->ucNumberInTable>=d->h_CurrentObjectsTable->wNumberOfElement) return;
        entry=d->h_CurrentObjectsTable->d_stObjectsTable+obj->ucNumberInTable;
        if (entry->wTypeOfTarget!=C_wTdO_PhysicalObject || !entry->h_Target ||
            !!entry->p_stCustomZoom!=(s==3 || s==7)) return;
        oso_traversal.physical[s]=entry->h_Target;
        nodes[s].hLocalMatrix=&local[s];
        channels[s].hSupObject=nodes+s;
        mask|=1u<<s;
    }
    if (f->uwHierarchyNbCouples>=n || (f->uwHierarchyNbCouples &&
        (!p_stHierarchies || !oso_traversal_range(eStackHierarchies,
            f->uwNumOfFirstHierarchyCouple,f->uwHierarchyNbCouples)))) return;
    for (unsigned i=0;i<f->uwHierarchyNbCouples;i++) {
        const tdstCouple *edge=p_stHierarchies+f->uwNumOfFirstHierarchyCouple+i;
        unsigned child=edge->wChild,p=edge->wFather;
        if (child>=14 || p>=14 || !(mask&(1u<<child)) || !(mask&(1u<<p)) || parent[child]) return;
        parent[child]=p+1;
    }
    /* a3x_intn.c:284 returns on this private cache key before any allocation
     * or speed/element update. The forced matrix loop writes only to nodes. */
    sample.p_stAnim=a;
    sample.uwFrameNumber=frame;
    fn_vUpdateFrameMatrix(NULL,&sample,a,frame,1,channels);
    while (ready!=mask) {
        unsigned before=ready;
        for (unsigned s=0;s<14;s++) {
            unsigned p=parent[s];
            if (!(mask&(1u<<s)) || (ready&(1u<<s)) || (p && !(ready&(1u<<(p-1))))) continue;
            POS_fn_vMulMatrixMatrix(drawn+s,p ? drawn+p-1 : camera,local+s);
            ready|=1u<<s;
        }
        if (ready==before) return;
    }
    /* Keep native visibility, masks and alpha. The two mirrored channels
     * have the same (-1,1,1) zoom across all reviewed hand/foot variants.
     * A helicopter can have one combined hair piece in slot 4; submit the
     * two target halves through that one visible node. Leave the extra
     * water channels to the native visibility policy. */
    for (unsigned i=0;i<shown->ucMaxNumberOfElements;i++) {
        const tdstElement3d *e=d->stFrame3d.p_stArrayOfElts3d+i;
        unsigned s=e->ucChannelNumber;
        if (s==11 && e->eTypeOfElement==TE_EmptyObject) continue; /* fist helper */
        if (s==5 && e->eTypeOfElement==TE_EmptyObject) continue;
        if ((s>8 && s!=12 && s!=13) || oso_traversal.node[s]) return;
        const tdstAChannel *c=d->hArrayOfChannels+s;
        HIE_tdstSuperObject *node=c->hZoomSupObject ? c->hZoomSupObject : c->hSupObject;
        if (!node || !c->hSupObject || c->bControlledChannel ||
            !e->bf1ActiveStatus || e->eTypeOfElement!=TE_GraphicObject ||
            e->ucTransparency!=255 || e->wElement>=d->h_CurrentObjectsTable->wNumberOfElement ||
            node->ulTypeOfLinkedObject!=HIE_C_ulPO ||
            node->hLinkedObject.p_Void!=d->h_CurrentObjectsTable->d_stObjectsTable[e->wElement].h_Target ||
            !!c->hZoomSupObject!=(s==3 || s==7)) return;
        oso_traversal.node[s]=node;
        if (!(mask&(1u<<s))) continue;
        if (c->hZoomSupObject) {
            if (!node->hLocalMatrix || node->hFatherDyn!=c->hSupObject) return;
            POS_fn_vMulMatrixMatrix(oso_traversal.matrix+s,drawn+s,node->hLocalMatrix);
        } else oso_traversal.matrix[s]=drawn[s];
    }
    for (unsigned s=0;s<9;s++) if (!oso_traversal.node[s]) {
        if (s!=5 || !oso_traversal.node[4] ||
            d->stFrame3d.p_stArrayOfElts3d[4].ucChannelNumber!=4 ||
            d->stFrame3d.p_stArrayOfElts3d[4].wElement!=39) return;
        oso_traversal.split=1;
        oso_traversal.matrix[5]=drawn[5];
    }
    oso_traversal.active=1;
}

void oso_traversal_camera(HIE_tdstSuperObject *actor,POS_tdstCompletePosition *camera)
{
    int local=oso_view_slot;
    oso_traversal.active=0;
    if (!actor || !camera || local<1 || local>4 || local!=oso_seat()) return;
    for (int i=0;i<4;i++) {
        unsigned packed;
        MS_tdxHandleTo3dData d;
        tdstAnim3d *a;
        if (actor!=oso_view_actors[i]) continue;
        if (!(packed=oso_player_anim(i+1)) || !oso_traversal_tick ||
            oso_traversal_tick!=oso_snapshot_tick() || !oso_traversal_epoch ||
            oso_traversal_epoch!=oso_snapshot_epoch() || !oso_traversal_lease[i] ||
            oso_traversal_lease[i]!=oso_actor_generation(i+1) || actor!=oso_player_actor(i+1) ||
            (actor==GAM_g_hMainCharacterSO)!=(i+1==local) || (oso_dead()&(1u<<i)) ||
            GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_scene_active() || oso_team_wipe() ||
            oso_link_stalled() || oso_party_paused() || oso_reconnecting() || oso_encounter_held() ||
            oso_control_sequence() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
            !oso_level() || _stricmp(g_stEngineStructure.szLevelName,oso_level()) ||
            !HIE_fn_hGetSuperObjectObject(actor)) return;
        d=M_GetMSHandle(actor,3dData);
        a=oso_traversal_clip(d,packed);
        /* P661: only the missing 7 over an ordinary 6. Leave a predicted
         * local lead, an already playing 7 and all other actions alone.
         * The action cursor and the cached mesh can be a step apart. */
        if (a && a->uwNumOfA3dGENERAL==7) {
            tdxHandleToState state=fn_h3dDataGetCurrentState(d);
            const tdstAnim3d *shown=d->stFrame3d.p_stAnim;
            if (!shown || !state || state->p_stAnim!=shown ||
                shown->uwNumOfA3dGENERAL!=6 || shown->uwNumberOfFrames!=13 ||
                shown->ucMaxNumberOfElements!=9 || shown->ucNumberOfEvents ||
                d->stFrame3d.uwFrameNumber>=13 || fn_uw3dDataGetCurrentFrame(d)>=13 ||
                a->ucMaxNumberOfElements!=9 || a->ucNumberOfEvents ||
                (oso_display.actor==actor && (oso_display.dx || oso_display.dy || oso_display.dz)))
                return;
        }
        if (!a || (d->stFrame3d.p_stAnim &&
            d->stFrame3d.p_stAnim->uwNumOfA3dGENERAL==a->uwNumOfA3dGENERAL &&
            d->stFrame3d.uwFrameNumber+1u==(packed&65535u))) return;
        /* P672: fill a missing hit or recovery only over the two idle clips.
         * The action cursor can be at the end sentinel after DoFrame.
         * Sample the host's pose on scratch channels; never seek its events. */
        if (a->uwNumOfA3dGENERAL==128 || a->uwNumOfA3dGENERAL==131 || a->uwNumOfA3dGENERAL==135) {
            tdxHandleToState state=fn_h3dDataGetCurrentState(d);
            const tdstAnim3d *shown=d->stFrame3d.p_stAnim;
            unsigned cursor=fn_uw3dDataGetCurrentFrame(d);
            if (!shown || !state || state->p_stAnim!=shown || fn_uc3dDataGetFlagModifState(d) ||
                (shown->uwNumOfA3dGENERAL!=0 && shown->uwNumOfA3dGENERAL!=70) ||
                shown->uwNumberOfFrames!=15 || shown->ucFrameRate!=30 ||
                shown->ucMaxNumberOfElements!=9 || shown->ucNumberOfEvents ||
                d->stFrame3d.uwFrameNumber>=15 || cursor>15 ||
                (cursor==15 && !fn_uc3dDataGetFlagEndOfAnim(d)) ||
                a->ucMaxNumberOfElements!=9 || a->ucFrameRate!=30 ||
                a->ucNumberOfEvents!=(a->uwNumOfA3dGENERAL==128 ? 1 : a->uwNumOfA3dGENERAL==131 ? 2 : 3) ||
                (oso_display.actor==actor && (oso_display.dx || oso_display.dy || oso_display.dz)))
                return;
        }
        memset(&oso_traversal,0,sizeof oso_traversal);
        oso_traversal_project(d,a,(unsigned short)((packed&65535u)-1u),camera);
        return;
    }
}

int oso_traversal_module(HIE_tdstSuperObject *node,POS_tdstCompletePosition *matrix,
                         void **physical,int second)
{
    if (oso_traversal.active && node) for (unsigned i=0;i<14;i++) {
        if (node!=oso_traversal.node[i]) continue;
        if (second) {
            if (i!=4 || !oso_traversal.split) return 0;
            i=5;
        }
        if (!oso_traversal.physical[i]) return -1; /* water-only extra during exit */
        *physical=oso_traversal.physical[i];
        *matrix=oso_traversal.matrix[i];
        return i==4 && oso_traversal.split ? 2 : 1;
    }
    return 0;
}
#endif
#endif
