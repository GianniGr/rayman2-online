/* Included in GameEng.c directly after oso_view.h. */
#ifndef OSO_CAMERA_FOLLOW_H
#define OSO_CAMERA_FOLLOW_H
#include "oso_spectator.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

/* The playing step reads the keyboard before updating the camera.
 * The last rendered axis belongs only to its local seat and visit. */
typedef struct {
    unsigned seat;
    unsigned long epoch;
    uint64_t generation;
    uint32_t vehicle;
} OsoAxisOwner;
static OsoAxisOwner oso_rendered_owner,oso_waiting_owner;
static unsigned oso_waiting_keys;
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE) && !defined(OSO_DISABLE_REJOIN_CAMERA)
#define OSO_REJOIN_CAMERA
static int oso_camera_postpone(OsoAxisOwner owner);
#ifdef OSO_CONTACT_GUEST
static void oso_camera_recovery(OsoAxisOwner owner);
#endif
#endif

static OsoAxisOwner oso_axis_owner(void)
{
    unsigned seat=(unsigned)oso_seat();
    if (seat>=1 && seat<=4 && (oso_roster()&~(unsigned)oso_dead()&(1u<<(seat-1))) &&
        !oso_scene_active() && !oso_team_wipe() && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
        oso_actor_generation(seat) && oso_snapshot_tick()) {
        OsoAxisOwner owner={seat,oso_snapshot_epoch(),oso_actor_generation(seat),0};
#ifdef OSO_SHELL_PROXY_H
        if (!oso_shell_proxy_axis(&owner.vehicle) || !oso_ski_view_axis(&owner.vehicle) ||
            !oso_mine_view_axis(&owner.vehicle))
            return (OsoAxisOwner){0};
#endif
#ifdef OSO_RAZOR_VIEW_H
        if (!oso_razor_view_axis(&owner.vehicle)) return (OsoAxisOwner){0};
#endif
        return owner;
    }
    return (OsoAxisOwner){0};
}

static int oso_same_axis_owner(OsoAxisOwner a,OsoAxisOwner b)
{
    return a.seat && a.seat==b.seat && a.epoch==b.epoch && a.generation==b.generation &&
           a.vehicle==b.vehicle;
}

static void oso_camera_submit(unsigned mask,int acquired)
{
    OsoAxisOwner owner=oso_axis_owner();
#ifdef OSO_RAZOR_VIEW_H
    if (!owner.seat && oso_razor_view_map()) {
        /* Losing the camera is not a physical key-up. During a blackout
           oso_send already suppresses gameplay and needs the real Jump
           state for its release latch. Otherwise there is no usable axis. */
        if (acquired && oso_link_stalled()) oso_send(mask,1);
        else oso_send(0,0);
        return;
    }
#endif
#ifdef OSO_REJOIN_CAMERA
#ifdef OSO_CONTACT_GUEST
    oso_camera_recovery(owner);
#endif
    if (acquired && oso_camera_postpone(owner)) {
        oso_waiting_owner=owner;
        oso_waiting_keys=mask;
        return;
    }
#endif
    if (!acquired || !owner.seat || oso_same_axis_owner(owner,oso_rendered_owner)) {
        oso_send(owner.seat && acquired ? mask : 0,acquired);
        return;
    }
    /* A talk, transfer or spectator return just ended. Submit once on
       this same step, after the camera pass restores the local view. */
    oso_waiting_owner=owner;
    oso_waiting_keys=mask;
}
#ifndef OSO_CAMERA_FIXTURE
#include "GAM/ToolCam.h"
#include "GAM/cineinfo.h"
#include "AI/EnumOper.h"
#include "AI/EnumProc.h"
#include "AI/EnumType.h"
#include "oso_controls.h"

/* Sample the local viewport that supplied this player's directional
 * input. Never transmit the rotation of a spectated actor or an avatar. */
unsigned oso_camera_heading(void)
{
    int seat=oso_seat();
    tdxHandleToViewportManagement viewport=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    HIE_tdstSuperObject *camera;
    MTH3D_tdstVector x,y,z;
    if (seat<1 || seat>4 || !oso_same_axis_owner(oso_axis_owner(),oso_rendered_owner) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || oso_scene_active() ||
        !viewport || !viewport->bValid || !(camera=viewport->hCamera) ||
        !camera->hGlobalMatrix || !HIE_fn_hGetSuperObjectObject(camera)) return 0;
    POS_fn_vGetRotationMatrix(HIE_fn_hGetSuperObjectGlobalMatrix(camera),&x,&y,&z);
    return oso_encode_camera_axis(y.xX,y.xY,z.xX,z.xY);
}
#endif
static OsoSpectator oso_watch;
static int oso_cycle_requested;
static int oso_new_camera_visit;
#ifdef OSO_REJOIN_CAMERA
typedef struct OsoCameraPlacement {
    OsoAxisOwner owner;
    unsigned long tick;
    float xyz[3];
} OsoCameraPlacement;
static OsoCameraPlacement oso_camera_anchor;
#ifdef OSO_CONTACT_GUEST
static int oso_bast_seeded;
/* Witness the priority claim in the existing Affect(Dot(...)) observer.
 * The two identities are compared only, never dereferenced after dispatch. */
typedef struct {
    void *actor,*site;
    unsigned long step,prior_step;
    OsoCameraPlacement prior,pending;
    MTH3D_tdstVector eye,target;
    HIE_tdstSuperObject *sector;
} OsoSmooth;
static OsoSmooth oso_smooth;
#endif
static OsoAxisOwner oso_camera_manual;
static MS_tdxHandleToCineinfo oso_camera_seeded;

/* Optional game-thread request, before the next viewer camera pass. Never
 * retain an actor or a request across a seat change or a skipped pass. */
int oso_camera_reset_self(void)
{
    OsoAxisOwner owner=oso_axis_owner();
    if (!owner.seat || owner.vehicle || oso_link_stalled() || oso_reconnecting() ||
        oso_party_paused() || oso_control_sequence() || oso_encounter_held()) return 0;
    oso_camera_manual=owner;
    return 1;
}

#ifdef OSO_CONTACT_GUEST
extern unsigned long oso_rescue_camera_take(unsigned local,uint64_t actor);
extern void oso_rescue_camera_exit(void);
static OsoCameraPlacement oso_last_cut;

/* Submit precedes local placement and the camera pass. Feed the ordinary
 * one-pass reset here so input waits for the new axis, and all native
 * lens and placed-actor checks still run. A delayed reply may follow a
 * successful automatic cut on the very same relocation. */
static void oso_camera_recovery(OsoAxisOwner owner)
{
    unsigned long at;
    if (!owner.seat || owner.vehicle || oso_control_sequence() || oso_encounter_held() ||
        oso_party_paused() || oso_link_stalled() || oso_reconnecting()) return;
    at=oso_rescue_camera_take(owner.seat,owner.generation);
    if (at && !(oso_last_cut.tick>=at && oso_same_axis_owner(oso_last_cut.owner,owner)))
        oso_camera_reset_self();
}
#endif

/* Compare paired placements, never the predicted/rendered transform.
 * A fresh owner or a gap only warrants inspecting the lens. A large
 * displacement within a short packet span is itself evidence of a warp. */
enum { OSO_LENS_KEEP, OSO_LENS_CHECK, OSO_LENS_RESET };
static int oso_camera_change(OsoCameraPlacement now)
{
    OsoCameraPlacement *old=&oso_camera_anchor;
    if (!now.owner.seat || now.owner.vehicle || !now.tick) return OSO_LENS_KEEP;
    if (oso_same_axis_owner(now.owner,oso_camera_manual)) return OSO_LENS_RESET;
    if (!oso_same_axis_owner(now.owner,old->owner) ||
        !oso_same_axis_owner(now.owner,oso_rendered_owner) || now.tick<old->tick)
        return OSO_LENS_CHECK;
    if (now.tick==old->tick || oso_remote_distance2(now.xyz,old->xyz)<=64.0f)
        return OSO_LENS_KEEP;
    return now.tick-old->tick<=4 ? OSO_LENS_RESET : OSO_LENS_CHECK;
}

static int oso_camera_sample(OsoAxisOwner owner,OsoCameraPlacement *now)
{
    now->owner=owner;
    now->tick=oso_snapshot_tick();
    return owner.seat && !owner.vehicle && oso_scene_current(now->tick) &&
           oso_position(owner.seat,now->xyz);
}

static int oso_camera_postpone(OsoAxisOwner owner)
{
    OsoCameraPlacement now;
    return oso_same_axis_owner(owner,oso_rendered_owner) && oso_camera_sample(owner,&now) &&
           oso_camera_change(now)!=OSO_LENS_KEEP;
}
#else
int oso_camera_reset_self(void) { return 0; }
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
typedef struct {
    OsoAxisOwner owner;
    unsigned long tick;
    HIE_tdstSuperObject *hero,*camera;
    float xyz[3];
} OsoSlidePose;
static OsoSlidePose oso_slide_previous,oso_slide_now;

/* PC Fix.sna: the ground-mask entry changes Ray's intelligence and
 * reflex together. I39 requests mode 9, which selects StdCamer I11.
 * The two actors can leave those states at very different times. */
#include "AI/AI_types.h"
static int oso_slide_rule(HIE_tdstSuperObject *so,unsigned count,unsigned ordinal)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=count || !table->p_stComport)
        return 0;
    return ai->p_stCurrentComport==(AI_tdstComport *)table->p_stComport+ordinal-1;
}
#endif

/* A native reload may reuse a level name, a seat number and even an actor
   address without an intervening camera frame. Invalidate the previous
   placement immediately, before the engine tears down the old hierarchy. */
static void oso_camera_exit(void)
{
    unsigned i;
#ifdef OSO_REJOIN_CAMERA
#ifdef OSO_CONTACT_GUEST
    oso_rescue_camera_exit();
    oso_last_cut=(OsoCameraPlacement){0};
#endif
    oso_camera_anchor=(OsoCameraPlacement){0};
    oso_camera_manual=(OsoAxisOwner){0};
#ifdef OSO_CONTACT_GUEST
    oso_bast_seeded=0;
    oso_smooth=(OsoSmooth){0};
#endif
    oso_camera_seeded=NULL;
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
    oso_slide_previous=oso_slide_now=(OsoSlidePose){0};
#endif
    oso_waiting_owner=oso_rendered_owner=(OsoAxisOwner){0};
    oso_cycle_requested=0;
    oso_watch=(OsoSpectator){0};
    oso_view_slot=0;
    for (i=0;i<4;i++) oso_view_actors[i]=NULL;
    oso_new_camera_visit=1;
}

int oso_local_menu_open(void)
{
    const char *map=g_stEngineStructure.szLevelName;
    return oso_seat() && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           map[0] && !_stricmp(map,oso_level()) && GAM_g_bInGameMenu;
}

void oso_cycle_spectator(void) { oso_cycle_requested=1; }

/* PC Fix.sna hero rule 1. In AI22 the two assignments precede the action
 * timer. The vibration patch can move its final macro from 103 to 127.
 * The following behaviors launch a screen-sized AGO_FRAME, then run that
 * same macro. In particular AI45's later death macro is NOT a camera call. */
enum OsoDeathDisplay { OSO_CAMERA_WRITE, OSO_CAMERA_FORCE, OSO_DEATH_FADE };
static int oso_death_display_site(unsigned behavior,unsigned index,enum OsoDeathDisplay kind)
{
    switch (kind) {
    case OSO_CAMERA_WRITE: return behavior==22 && (index==0 || index==5);
    case OSO_CAMERA_FORCE: return (behavior==22 && (index==103 || index==127)) ||
        (behavior==44 && index==66) || (behavior==45 && index==21);
    case OSO_DEATH_FADE: return (behavior==44 && index==7) || (behavior==45 && !index);
    }
    return 0;
}

#ifndef OSO_CAMERA_FIXTURE
extern int oso_control_sequence(void);

/* A pending lethal capture can still have positive HP. Check the actual
 * Rayman intelligence and reflex, never a clip, loose HP test or timer. */
static unsigned oso_camera_terminal(HIE_tdstSuperObject *so, AI_tdstIntelligence *expected)
{
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *actions;
    if (!so || !(st=oso_std(so)) || st->otObjectFamilyType || st->otObjectModelType ||
        !oso_reflex(so,1) || !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
        !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || (expected && expected!=ai) ||
        !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) || table->ulNbComport<45 ||
        !(actions=(AI_tdstComport *)table->p_stComport)) return 0;
    if (ai->p_stCurrentComport==actions+21) return 22;
    if (ai->p_stCurrentComport==actions+43) return 44;
    if (ai->p_stCurrentComport==actions+44) return 45;
    return 0;
}

unsigned oso_hero_terminal(void *actor)
{
    return oso_camera_terminal(actor,NULL);
}

static unsigned oso_camera_living(void)
{
    int local=oso_seat();
    unsigned i, mask=local ? (oso_roster() & ~(unsigned)oso_dead()) :
        (oso_combat_roster() & ~(oso_life.dead | oso_new_deaths));
    if (!(mask&15u) || oso_scene_active() || oso_control_sequence() || !oso_life_enabled() ||
        (local && (!oso_snapshot_tick() || _stricmp(g_stEngineStructure.szLevelName,oso_level()))))
        return 0;
    for (i=0;i<4;i++) if (mask & (1u<<i)) {
        HIE_tdstSuperObject *so=oso_player_actor(i+1);
        MS_tdxHandleToStandardGame st=oso_std(so);
        if (!st || !st->ucHitPoints || st->otObjectFamilyType || st->otObjectModelType ||
            !(st->ucMiscFlags & GAM_C_Active) || (st->ucMiscFlags & GAM_C_DesactivateAtAll) ||
            !so->hGlobalMatrix || oso_camera_terminal(so,NULL)) mask&=~(1u<<i);
    }
    return mask & 15u;
}

static int oso_std_camera_operand(AI_tdstNodeInterpret *node)
{
    tdstEngineObject *obj;
    MS_tdxHandleToStandardGame st;
    return node->eType==E_ti_PersoRef && (obj=node->uParam.p_stEngObjValue) &&
        (st=obj->h_StandardGame) && st->otObjectFamilyType==1 &&
        st->otObjectModelType==1 && st->otObjectPersonalType==1 && obj->h_Cineinfo;
}

/* Fix.sna: the guest replays every Ray, but they share one StdCamer.
 * The last actor can replace I28's mode 4 or I31/I32's 10 with I2's 3.
 * Called only for Affect(Dot(...), ...); node points at Dot. Consume
 * just a literal mode request. Leave Ultra(StdCamer, ReadAnalog...) live. */
int oso_remote_camera_mode(void *actor,void *site)
{
    AI_tdstNodeInterpret *node=site;
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO;
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    MS_tdxHandleToCineinfo info;
    OsoAxisOwner owner;
    unsigned living;
    long mode;
#if defined(OSO_CONTACT_GUEST) && defined(OSO_REJOIN_CAMERA)
    if (GAM_g_ulEngineTrameNumber==7 && oso_smooth.prior_step==6 &&
        node[1].eType==E_ti_PersoRef &&
        node[2].eType==E_ti_DsgVarRef && node[2].uParam.lValue==6 &&
        g_stEngineStructure.h_StdCamCaracter &&
        node[1].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(g_stEngineStructure.h_StdCamCaracter)) {
        oso_smooth.actor=actor;
        oso_smooth.site=node;
        oso_smooth.step=GAM_g_ulEngineTrameNumber;
    }
#endif
    if (!actor || actor==hero || !hero || !oso_seat() ||
        node[1].eType!=E_ti_PersoRef || node[2].eType!=E_ti_DsgVarRef ||
        node[2].uParam.lValue!=10 || node[3].eType!=E_ti_Constant ||
        node[0].ucDepth!=node[-1].ucDepth+1 || node[1].ucDepth!=node[0].ucDepth+1 ||
        node[2].ucDepth!=node[1].ucDepth || node[3].ucDepth!=node[0].ucDepth) return 0;
    mode=node[3].uParam.lValue;
    if (mode<1 || mode>10 || mode==5 || mode==6 ||
        !view || !view->bValid || !view->hCamera ||
        view->hCamera!=g_stEngineStructure.h_StdCamCaracter ||
        node[1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(view->hCamera) ||
        !oso_std_camera_operand(&node[1])) return 0;
    info=node[1].uParam.p_stEngObjValue->h_Cineinfo;
    if (!info->hCurrent || info->hCurrent->hSuperObjectTargeted!=hero ||
        info->hCurrent->hSecondSuperObjectTargeted ||
        (info->ucPerIAFlags&C_PerIAFlags_PosIsForced) ||
        ((info->ucVolIAFlags&C_VolIAFlags_CurrentAlreadyCopiedInWork) &&
         (!info->hWork || info->hWork->hSuperObjectTargeted!=hero ||
          info->hWork->hSecondSuperObjectTargeted))) return 0;
    owner=oso_axis_owner();
    if (!owner.seat || owner.vehicle || hero!=oso_player_actor(owner.seat) ||
        oso_link_stalled() || oso_encounter_held() || oso_party_paused()) return 0;
    living=oso_camera_living();
    return (living & oso_life_slot(actor)) && (living & oso_life_slot(hero));
}

/* Only omit verified presentation sites. Leave the hit, action check,
 * placement, death notification and one-player fallback with the engine. */
int oso_skip_death_display(void *actor,void *intelligence,void *site)
{
    AI_tdstNodeInterpret *root,*node=site,*body;
    AI_tdstIntelligence *ai=intelligence;
    AI_tdstMacro *macro;
    unsigned i,behavior,index;
    enum OsoDeathDisplay kind;
    if (!node) return 0;
    if (node->eType==E_ti_MacroRef) kind=OSO_CAMERA_FORCE;
    else if (node->eType==E_ti_Operator && node->uId.eOperatorId==eOperator_Affect)
        kind=OSO_CAMERA_WRITE;
    else if (node->eType==E_ti_Procedure && node->uId.eProcedureId==eProc_LaunchAGO)
        kind=OSO_DEATH_FADE;
    else return 0;
    if (!actor || !ai || !oso_active_roster()) return 0;
    for (i=0;i<4;i++) if (actor==oso_player_actor(i+1)) break;
    if (i==4 || !(behavior=oso_camera_terminal(actor,ai)) || AI_M_GetNbRules(ai)!=1 ||
        !AI_M_GetRules(ai) || !(root=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0))) ||
        oso_water_pending(actor,NULL)) return 0;
    if ((uintptr_t)node < (uintptr_t)root ||
        (uintptr_t)node-(uintptr_t)root > 127u*sizeof *node ||
        ((uintptr_t)node-(uintptr_t)root)%sizeof *node) return 0;
    index=(unsigned)(((uintptr_t)node-(uintptr_t)root)/sizeof *node);
    if (!oso_death_display_site(behavior,index,kind)) return 0;
    if (kind==OSO_CAMERA_WRITE) {
        if (node[1].eType!=E_ti_Operator || node[1].uId.eOperatorId!=eOperator_Dot ||
            !oso_std_camera_operand(node+2) || node[3].eType!=E_ti_DsgVarRef ||
            node[3].uParam.lValue!=(index ? 0 : 10) || node[4].eType!=E_ti_Constant ||
            node[4].uParam.lValue!=(index ? 1 : 3)) return 0;
    } else if (kind==OSO_CAMERA_FORCE) {
        if (!(macro=node->uParam.p_stMacro) || !AI_M_GetMacroInitTree(macro) ||
            !(body=AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(macro))) ||
            body[0].eType!=E_ti_Operator || body[0].uId.eOperatorId!=eOperator_Ultra ||
            !oso_std_camera_operand(body+1) || body[2].eType!=E_ti_Procedure ||
            body[2].uId.eProcedureId!=eProc_Cam_ChangeConstants ||
            body[3].eType!=E_ti_Constant || body[3].uParam.lValue!=39 ||
            body[10].eType!=E_ti_Operator || body[10].uId.eOperatorId!=eOperator_Ultra ||
            !oso_std_camera_operand(body+11) || body[12].eType!=E_ti_Procedure ||
            body[12].uId.eProcedureId!=eProc_Cam_ForcePosition) return 0;
    } else if (node[1].eType!=E_ti_Constant || node[1].uParam.lValue!=110) return 0;
    if (!(oso_camera_living() & ~(1u<<i))) return 0;
    if (oso_life_log)
        fprintf(oso_life_log,"DEATH_VIEW %lu %u %u %u\n",
                (unsigned long)GAM_g_ulEngineTrameNumber,i+1,behavior,index);
    return 1;
}

static unsigned oso_host_camera_targets(HIE_tdstSuperObject *main)
{
    MS_tdxHandleToStandardGame st;
    if (!main || main!=g_stEngineStructure.g_hMainActor || !oso_active_roster()) return 0;
    /* A vacant P1 must not pull the native #24 camera back to a parked Ray. */
    if (oso_razor_recovery_active()) return 0;
    /* A lethal hit can clear HP before the terminal AI or death notification.
       Keep the survivor's steering basis until the primary really returns. */
    if ((oso_active_roster() & 1u) && !((oso_life.dead | oso_new_deaths)&1u) &&
        (st=oso_std(main)) && st->ucHitPoints && (st->ucMiscFlags & GAM_C_Active) &&
        !(st->ucMiscFlags & GAM_C_DesactivateAtAll) && !oso_camera_terminal(main,NULL)) return 0;
    return oso_camera_living() & 14u;
}
#endif

#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
#include "MEC/dnmcame.h"
/* Jail_20: Ray I39 requests StdCamer mode 9 (I11). Its constants 37/38
 * raise target speed, not linear speed. MEC_vInitTranslation resets the
 * guest's translation history each step. The native camera still uses
 * local report speed, which can leave the lens capped at 10 units/s on
 * a 40 units/s slide. After a visibility failure the stationary branch
 * also reuses stLastFailedWanted. Supply motion to this camera pass only. */
float oso_jail_slide_step(MS_tdxHandleToCineinfo info)
{
    static const OsoSkiType ray={1,0,0},standard={2,1,1};
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    MS_tdxHandleToInternalCineinfo w;
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO;
    unsigned local=oso_watch.target,clip;
    OsoSlidePose s={0},*old=&oso_slide_previous;
    unsigned long span;
    float d2;
    const char *map=g_stEngineStructure.szLevelName;
    int jail=!_stricmp(map,"Jail_20");
    extern int oso_scene_current(unsigned long);
    if (oso_watch.mode!=OSO_CAM_LOCAL || !local || local>4 ||
        (!jail && _stricmp(map,"Learn_31") && _stricmp(map,"Water_20") &&
         _stricmp(map,"Vulca_20") && _stricmp(map,"Boat01") && _stricmp(map,"Boat02")) ||
        !view || !view->bValid || !view->hCamera || view->hCamera!=g_stEngineStructure.h_StdCamCaracter ||
        !oso_ski_view_match(view->hCamera,&standard) || M_GetMSHandle(view->hCamera,Cineinfo)!=info ||
        !info || !info->hCurrent || !(w=info->hWork) || !hero ||
        info->hCurrent->hSuperObjectTargeted!=hero || info->hCurrent->hSecondSuperObjectTargeted ||
        w->hSuperObjectTargeted!=hero || w->hSecondSuperObjectTargeted ||
        (info->ucPerIAFlags&C_PerIAFlags_PosIsForced) ||
        (w->uwIAFlags&(C_IAFlags_NoDynSpeed|C_IAFlags_PositionIsAlreadyComputed|C_IAFlags_TargetIsAlreadyComputed)) ||
        oso_link_stalled() || oso_encounter_held() || oso_control_sequence() ||
        oso_view_slot!=(int)local || oso_view_actors[local-1]!=hero || hero!=oso_player_actor(local) ||
        !oso_ski_view_match(hero,&ray) || !oso_std(hero)->ucHitPoints || oso_reflex(hero,14)) return 0;
    s.owner=oso_axis_owner();
    s.tick=oso_snapshot_tick();
    if (s.owner.seat!=local || s.owner.vehicle || !oso_scene_current(s.tick) ||
        !oso_position(local,s.xyz)) return 0;
    if (jail) {
        /* Retain the opening pipe's paired clip fallback. */
        clip=oso_player_anim(local)>>16;
        if (!oso_reflex(hero,15) && clip!=85 && clip!=152 && clip!=154 && clip!=157) return 0;
    } else {
        /* Later routes mix jumps, rides, fights and scripted cameras with
           the slide. Require the live pair and I11 rule 3's Work distances. */
        if (!oso_reflex(hero,15) || !oso_slide_rule(hero,46,39) ||
            !oso_slide_rule(view->hCamera,11,11) || !hero->hFatherDyn ||
            hero->hFatherDyn->ulTypeOfLinkedObject==HIE_C_ulActor ||
            (oso_std(hero)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
            w==info->hCurrent || w==info->hInit || w==info->hVisibility ||
            w->xDistMin!=9 || w->xDistMax!=9 || (w->uwDNMFlags&DNM_CAM_C_NoLinearParsing))
            return 0;
    }
    s.hero=hero;
    s.camera=view->hCamera;
    oso_slide_now=s;
    span=s.tick-old->tick;
    if (s.tick<=old->tick || span>4 || old->hero!=hero || old->camera!=s.camera ||
        !oso_same_axis_owner(s.owner,old->owner)) return 0;
    d2=oso_remote_distance2(s.xyz,old->xyz);
    /* Later sections: only above the distance cap (10 units/s at 60 Hz).
       Average across the packet span so a slow burst cannot qualify. */
    if (!jail && 36.0f*d2<=span*span) return 0;
    /* Reject warps. Recorded pipe motion peaks below 0.73 per tick.
       Two packets placed together move the target by both steps in one
       camera update. Repeated renders get no further motion allowance. */
    return d2>0 && d2<=1.0f*span*span ? sqrtf(d2) : 0;
}

/* Scope the missing #36 M16 work settings to the ordinary pilot
 * viewport and confirmed passengers. Only the pilot can steer. */
static MS_tdxHandleToCineinfo oso_ski_lens;

static MS_tdxHandleToCineinfo oso_ski_lens_begin(HIE_tdstSuperObject *camera,
    MS_tdxHandleToCineinfo info,HIE_tdstSuperObject *hero,HIE_tdstSuperObject *subject)
{
    static const OsoSkiType standard={2,1,1};
    OsoSkiView *s=&oso_ski_view;
    if (!info || !info->hCurrent || !info->hWork || info->hWork==info->hCurrent ||
        info->hWork==info->hInit || info->hWork==info->hVisibility ||
        info->hCurrent->hSuperObjectTargeted!=hero || info->hCurrent->hSecondSuperObjectTargeted ||
        s->pair!=oso_ski_view_60 || !hero || !subject || hero!=GAM_g_hMainCharacterSO ||
        oso_watch.mode!=OSO_CAM_LOCAL || oso_watch.target!=s->local ||
        !s->frame.hp || oso_link_stalled() ||
        subject!=oso_ski_view_subject(s->local) || !oso_ski_view_match(camera,&standard)) return NULL;
    return info;
}

float oso_ski_lens_work(MS_tdxHandleToCineinfo info)
{
    MS_tdxHandleToInternalCineinfo w;
    if (!info || info!=oso_ski_lens || !(w=info->hWork) ||
        w==info->hCurrent || w==info->hInit || w==info->hVisibility ||
        !info->hCurrent || info->hCurrent->hSuperObjectTargeted!=w->hSuperObjectTargeted ||
        w->hSuperObjectTargeted!=oso_ski_view.body[0].actor ||
        w->hSuperObjectTargeted!=GAM_g_hMainCharacterSO || w->hSecondSuperObjectTargeted ||
        (info->ucPerIAFlags&(C_PerIAFlags_VisibilityCopied|C_PerIAFlags_PosIsForced)) ||
        (w->uwIAFlags&(C_IAFlags_PositionIsAlreadyComputed|C_IAFlags_TargetIsAlreadyComputed)))
        return 0;
    /* M16 n48..85, n100..119 are type-1 (Work only). Leave Z bounds
     * to native code: the skier's runtime d4 isn't sent on the wire. */
    w->stShiftPos=(MTH3D_tdstVector){0,0,2};
    w->xDistMin=w->xDistMax=10;
    w->xAngularIncreaseSpeed=w->xAngularDecreaseSpeed=30;
    w->uwIAFlags|=C_IAFlags_NoAverageMoveTgtPerso|C_IAFlags_NoVisibility;
    w->uwDNMFlags|=DNM_CAM_C_NoObstacle|DNM_CAM_C_NoTargetInertia|DNM_CAM_C_NoTargetParsing;
    return oso_ski_view.camera_step;
}
#endif

#ifdef OSO_SHELL_PROXY_H
/* Only live during the synchronous vehicle borrow. InitCameraStructure
 * reads AverageSpeed before the engine notices a new target. */
static MS_tdxHandleToCineinfo oso_ride_lens;
static HIE_tdstSuperObject *oso_ride_subject;
static int oso_ride_cut;

int oso_ride_history(HIE_tdstSuperObject *camera,MS_tdxHandleToCineinfo info)
{
    MS_tdxHandleToInternalCineinfo w;
#ifdef OSO_REJOIN_CAMERA
    /* MEC_vInitTranslation updates matrices but leaves the previous
     * absolute report. Keep the newly seeded samples for this pass. */
    if (info && info==oso_camera_seeded && camera==g_stEngineStructure.h_StdCamCaracter &&
        info->hWork && info->hWork->hSuperObjectTargeted==GAM_g_hMainCharacterSO &&
        !info->hWork->hSecondSuperObjectTargeted) return 1;
#endif
    if (!info || info!=oso_ride_lens || camera!=g_stEngineStructure.h_StdCamCaracter ||
        !oso_ride_subject || !oso_ride_subject->hGlobalMatrix ||
        GAM_g_hMainCharacterSO!=oso_ride_subject || !info->hCurrent || !(w=info->hWork) ||
        info->hCurrent->hSuperObjectTargeted!=oso_ride_subject ||
        info->hCurrent->hSecondSuperObjectTargeted ||
        w->hSuperObjectTargeted!=oso_ride_subject || w->hSecondSuperObjectTargeted ||
        (info->ucPerIAFlags&C_PerIAFlags_PosIsForced) ||
        (w->uwIAFlags&(C_IAFlags_PositionIsAlreadyComputed|C_IAFlags_TargetIsAlreadyComputed)))
        return 0;
    if (oso_ride_cut)
        memset(&info->AveragePosition,0,sizeof info->AveragePosition);
    return 1;
}

/* ImposeActorMatrix updates matrices but leaves absolute report samples
 * behind. Keep native sampling on continuous, matching reports. */
int oso_ride_remind(MS_tdxHandleToCineinfo info,DNM_tdstDynamics *dyn)
{
    DNM_tdstReport *report=DNM_M_p_stDynamicsGetReport(dyn);
    MTH_tdstMove position={0},still={0};
#ifdef OSO_REJOIN_CAMERA
    if (info && info==oso_camera_seeded) return 1;
#endif
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(oso_ride_subject),
                                 &position.m_stLinear);
    if (!oso_ride_cut && report &&
        MTH3D_M_bEqualVector(&position.m_stLinear,&report->m_stAbsoluteCurrPosition.m_stLinear))
        return 0;
    oso_ride_cut=0;
    if (!MTH3D_M_bIsNullVector(&position.m_stLinear)) {
        CAM_fn_vRemindSpeed(info,&still);
        CAM_fn_vRemindPos(info,&position);
        CAM_fn_vRemindTime(info,M_xGetUsefulDeltaTimeInSeconds(g_stEngineStructure.stEngineTimer));
    }
    return 1;
}
#endif

/* Camera scripts read their own target handles as well as the main player.
 * Borrow only fields that reference this client's hero. Never redirect a
 * scripted NPC or a second target. The engine can copy current into work
 * while updating, so release any resulting borrowed handles on return. */
static void oso_camera_follow(HIE_tdstSuperObject *hero, HIE_tdstSuperObject *subject,
                              int continuous)
{
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    MS_tdxHandleToInternalCineinfo binding[3]={0};
    HIE_tdstSuperObject *original[3]={0}, *old_target=CAM_g_hOldTargetedPerso;
    MS_tdxHandleToCineinfo info=NULL;
#ifdef C_PerIAFlags_VisibilityCopied
    int can_save_visibility;
#endif
    int i;
    if (view && view->bValid && view->hCamera && HIE_fn_hGetSuperObjectObject(view->hCamera)) {
        info=M_GetMSHandle(view->hCamera,Cineinfo);
        if (info) {
            binding[0]=info->hCurrent;
            binding[1]=info->hWork;
            binding[2]=info->hVisibility;
        }
    }
    /* A script may already target the teammate in one binding. Snapshot
       before changing any fields since the engine can alias these slots. */
    for (i=0;i<3;i++)
        if (binding[i]) original[i]=binding[i]->hSuperObjectTargeted;
#ifdef C_PerIAFlags_VisibilityCopied
    /* Reset clears VisibilityCopied but leaves the old target in storage.
       A new visibility save overwrites that storage from Current. Restore
       the hero in the fresh copy before RestoreNormalState can use it. */
    can_save_visibility=info && hero && subject && original[0]==hero && binding[2] &&
        binding[2]!=binding[0] && binding[2]!=binding[1] &&
        !(info->ucPerIAFlags&C_PerIAFlags_VisibilityCopied);
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
    oso_ski_lens=info ? oso_ski_lens_begin(view->hCamera,info,hero,subject) : NULL;
#endif
#ifdef OSO_SHELL_PROXY_H
    /* A physical follow always borrows the placed adult. Only a validated
       ride can supply a different subject for this occupied seat. */
    if (info && hero && subject && original[0]==hero && oso_seat() &&
        view->hCamera==g_stEngineStructure.h_StdCamCaracter &&
        oso_watch.mode==OSO_CAM_FOLLOW && oso_watch.target && oso_watch.target<=4 &&
        oso_view_actors[oso_watch.target-1] && subject!=oso_view_actors[oso_watch.target-1]) {
        oso_ride_lens=info;
        oso_ride_subject=subject;
        oso_ride_cut=!continuous;
    }
#endif
    for (i=0;i<3;i++)
        if (binding[i] && original[i]==hero)
            binding[i]->hSuperObjectTargeted=subject;
    if (continuous && CAM_g_hOldTargetedPerso==hero) CAM_g_hOldTargetedPerso=subject;
    GAM_g_hMainCharacterSO=subject;
    CAM_fn_vCameraManagement();
    GAM_g_hMainCharacterSO=hero;
#ifdef OSO_SHELL_PROXY_H
    oso_ride_lens=NULL;
    oso_ride_subject=NULL;
    oso_ride_cut=0;
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
    oso_ski_lens=NULL;
#endif
#ifdef C_PerIAFlags_VisibilityCopied
    if (can_save_visibility && info->hCurrent==binding[0] && info->hVisibility==binding[2] &&
        (info->ucPerIAFlags&C_PerIAFlags_VisibilityCopied) &&
        binding[0]->hSuperObjectTargeted==subject && binding[2]->hSuperObjectTargeted==subject)
        original[2]=hero;
#endif
    if (CAM_g_hOldTargetedPerso==subject && old_target!=subject && original[0]!=subject)
        CAM_g_hOldTargetedPerso=hero;
    for (i=0;i<3;i++)
        if (binding[i] && original[i]!=subject && !(i==1 && original[0]==subject) &&
            binding[i]->hSuperObjectTargeted==subject)
            binding[i]->hSuperObjectTargeted=original[i];
}

/* The temporary borrow restores the native target handle on each pass.
 * The native camera therefore cannot detect a change back to the local
 * hero on respawn. Drop motion history from the spectated player once,
 * only if the viewport is still the ordinary local camera. */
static void oso_camera_return(HIE_tdstSuperObject *hero)
{
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    MS_tdxHandleToCineinfo info;
    if (!view || !view->bValid || !view->hCamera ||
        !HIE_fn_hGetSuperObjectObject(view->hCamera) || GAM_g_bInGameMenu ||
        CAM_g_hOldTargetedPerso!=hero) return;
    info=M_GetMSHandle(view->hCamera,Cineinfo);
    if (info && info->hCurrent && info->hWork &&
        info->hCurrent->hSuperObjectTargeted==hero && info->hWork->hSuperObjectTargeted==hero)
        CAM_fn_vUpdateTargetPosition(info);
}

#ifdef OSO_REJOIN_CAMERA
#include "AI/CAM_Tool.h"
#include "MEC/ParsData.h"

static int oso_camera_single(MS_tdxHandleToInternalCineinfo lens,HIE_tdstSuperObject *hero)
{
    return lens && lens->eTypeOfViewport==CAM_e_MainViewport &&
        lens->hSuperObjectTargeted==hero && !lens->hSecondSuperObjectTargeted &&
        !(lens->uwIAFlags & (C_IAFlags_PositionIsAlreadyComputed |
            C_IAFlags_TargetIsAlreadyComputed | C_IAFlags_RefAxisIsAlreadyComputed)) &&
        !(lens->uwDNMFlags & DNM_CAM_C_FixedOrientation);
}

/* Only the fresh Bast courtyard guest can have a local startup R14
 * while the paired host has already cleared the opening. The director
 * defines this duplicate-safe fixed actor lookup later in GameEng.c. */
#ifdef OSO_CONTACT_GUEST
static HIE_tdstSuperObject *oso_ly_find(long,long,long,const char *);
extern const uint32_t *oso_lum_pair(unsigned long,unsigned long,unsigned *,unsigned *,int *);
static int oso_camera_bast_start(HIE_tdstSuperObject *hero,int change)
{
    unsigned long tick=oso_snapshot_tick(),stamp;
    HIE_tdstSuperObject *movie;
    unsigned contacts,ordinal;
    int yellow,checkpoint=0;
    const uint32_t *bits;
    OsoEntity rows[OSO_ENTITY_CAP];
    long hp[2],count,partial;
    if (change!=OSO_LENS_CHECK || oso_bast_seeded || oso_camera_anchor.owner.seat ||
        oso_rendered_owner.seat || !GAM_g_ulEngineTrameNumber || GAM_g_ulEngineTrameNumber>6 ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        !oso_slide_rule(hero,46,1) || !oso_guest_return_pair(tick) ||
        !(bits=oso_lum_pair(tick,tick,&contacts,&ordinal,&yellow)) ||
        !(bits[(1094-1)/32] & (1u<<((1094-1)%32))) ||
        !(movie=oso_ly_find(102,35,50,"SDZ_THX_Sbire")) || movie->hFatherDyn!=gp_stDynamicWorld ||
        (oso_std(movie)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !oso_slide_rule(movie,9,6) ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&count,&partial) ||
        stamp!=tick || partial) return 0;
    for (long i=0;i<count;i++) {
        const OsoEntity *e=rows+i;
        if (e->id>=104 && e->id<=106) return 0;
        if (e->id==76 && !strcmp(e->family,"GenCheckpoint") && !strcmp(e->model,"CHR_CheckP") &&
            (e->flags&(GAM_C_SavedMiscFlags|GAM_C_Always))==(GAM_C_Active|GAM_C_Activable))
            checkpoint=1;
    }
    return checkpoint;
}
#endif


#ifdef OSO_CONTACT_GUEST
#include "SCT/SectExt.h"
extern char CAM_fn_cSendSegmentInDynamicWorld(MTH3D_tdstVector *,MTH3D_tdstVector *,
                                              HIE_tdstSuperObject *,HIE_tdstSuperObject *);

/* PC SUN_PosCam_Smooth I2. Only the single-subject, unshifted variants
 * with obstacles and visibility enabled. See check.py for the SNA audit. */
typedef struct {
    const char *map;
    long id,family,model;
    const char *name;
    float linear,target;
} OsoSmoothSite;
static const OsoSmoothSite oso_smooth_sites[]={
    {"Bast_10",66,14,23,"JEZ_Smoovarappe",30,30},
    {"Bast_20",100,19,30,"OLP_Smooth_bord_cave",15,30},
    {"Chase_10",127,18,39,"FRG_PosCam_Smooth_Echelle",30,30},
    {"Chase_22",46,12,27,"PosCam_Smooth_Cuve",30,30},
    {"Chase_22",47,12,27,"FRG_PosCam_Smooth_PorteCuve",30,30},
    {"Chase_22",52,12,27,"FRG_PosCam_Smooth_ChuteTono",30,30},
    {"Earth_20",37,13,20,"CamSmooth_Interrupteur",20,30},
    {"Earth_30",31,15,19,"IVP_PosCam_Smooth_Cage_pillier",15,30},
    {"Learn_10",76,18,27,"JCP_SUN_PosCam_Smooth_I1",20,20},
    {"Learn_40",82,17,39,"JCP_SUN_PosCam_Smooth_I2",15,15},
    {"Learn_40",83,17,39,"JCP_SUN_PosCam_Smooth_I3",30,30},
    {"Plum_20",40,22,31,"FRG_PosCam_Smooth_Araignee_1",30,30},
    {"Plum_20",41,22,31,"FRG_PosCam_Smooth_Araignee_1b",30,30},
    {"Rodeo_10",46,29,39,"OLP_Smooth_Fin_De_Map",30,30},
    {"Rodeo_40",100,22,29,"OLP_Smooth_Montre_Cage_Tonneau",11,30},
    {"Rodeo_60",40,16,22,"OLP_Smooth2_Cage_1",15,30},
    {"Whale_00",96,20,42,"XAP_SUN_PosCam_Smooth_I1",30,30},
    {"Whale_00",98,20,42,"FRG_PosCam_Smooth_Blindage",30,30},
    {"Whale_05",30,21,27,"XAP_SUN_PosCam_Smooth_I4",30,30},
    {"Whale_10",83,17,23,"FRG_SUN_PosCam_Smooth_Secret",30,30}
};

static float oso_smooth_gap(MTH3D_tdstVector a,MTH3D_tdstVector b)
{
    float x=a.xX-b.xX,y=a.xY-b.xY,z=a.xZ-b.xZ;
    return x*x+y*y+z*z;
}

static int oso_smooth_world(long id,MTH3D_tdstVector eye)
{
    unsigned long tick=oso_snapshot_tick(),stamp;
    int cave=!_stricmp(g_stEngineStructure.szLevelName,"Bast_20");
    int marker=0,checkpoint=0,yellow;
    unsigned contacts,ordinal;
    const uint32_t *bits;
    OsoEntity rows[OSO_ENTITY_CAP];
    long hp[2],count,partial;
    HIE_tdstSuperObject *movie;
    if (!oso_guest_return_pair(tick) ||
        !(bits=oso_lum_pair(tick,tick,&contacts,&ordinal,&yellow)) ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&count,&partial) ||
        stamp!=tick || partial) return 0;
    if (cave && (!(bits[(1094-1)/32] & (1u<<((1094-1)%32))) ||
        !(movie=oso_ly_find(102,35,50,"SDZ_THX_Sbire")) || movie->hFatherDyn!=gp_stDynamicWorld ||
        (oso_std(movie)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !oso_slide_rule(movie,9,6))) return 0;
    for (long i=0;i<count;i++) {
        const OsoEntity *e=rows+i;
        if (cave && ((e->id>=104 && e->id<=106) || e->id==76)) return 0;
        if (e->id!=id && !(cave && e->id==99)) continue;
        if ((e->flags&(GAM_C_SavedMiscFlags|GAM_C_Always))!=(GAM_C_Active|GAM_C_Activable)) return 0;
        if (e->id==id) {
            /* WORLD labels are 15 bytes; positions use six significant digits. */
            if (marker || strcmp(e->family,"GenCamera") || strcmp(e->model,"SUN_PosCam_Smoo") ||
                !(oso_smooth_gap(e->pos,eye)<.0001f)) return 0;
            marker=1;
        } else {
            if (checkpoint || strcmp(e->family,"GenCheckpoint") || strcmp(e->model,"CHR_CheckP")) return 0;
            checkpoint=1;
        }
    }
    return marker && (!cave || checkpoint);
}

static int oso_smooth_marker(HIE_tdstSuperObject *camera,MS_tdxHandleToInternalCineinfo work,
                             MTH3D_tdstVector eye)
{
    for (unsigned i=0;i<sizeof oso_smooth_sites/sizeof *oso_smooth_sites;i++) {
        const OsoSmoothSite *s=oso_smooth_sites+i;
        HIE_tdstSuperObject *so;
        tdstEngineObject *obj;
        AI_tdstIntelligence *ai;
        AI_tdstNodeInterpret *root;
        MTH3D_tdstVector pos;
        if (_stricmp(s->map,g_stEngineStructure.szLevelName) ||
            !(so=oso_ly_find(s->id,s->family,s->model,s->name)) || so!=oso_smooth.actor) continue;
        if (so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
            (oso_std(so)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
            !oso_slide_rule(so,2,2) || work->xLinearSpeed!=s->linear || work->xTargetSpeed!=s->target)
            return 0;
        obj=HIE_fn_hGetSuperObjectObject(so);
        ai=obj->h_Brain->p_stMind->p_stIntelligence;
        if (AI_M_GetNbRules(ai)!=1 || !AI_M_GetRules(ai) ||
            !(root=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0))) ||
            oso_smooth.site!=root+14 || !oso_std_camera_operand(root+15) ||
            root[15].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(camera) ||
            root[17].eType!=E_ti_DsgVarRef || root[17].uParam.lValue!=0 ||
            root[46].eType!=E_ti_Operator || root[46].uId.eOperatorId!=eOperator_Ultra ||
            root[47].eType!=E_ti_PersoRef || root[47].uParam.p_stEngObjValue!=root[15].uParam.p_stEngObjValue ||
            root[48].eType!=E_ti_Procedure || root[48].uId.eProcedureId!=eProc_Cam_ForcePosition ||
            root[49].eType!=E_ti_Constant || root[49].uParam.lValue!=1 ||
            root[50].eType!=E_ti_Constant || root[50].uParam.lValue!=1 ||
            root[51].eType!=E_ti_Field || root[51].uId.eFieldId!=eField_Position) return 0;
        POS_fn_vGetTranslationVector(so->hGlobalMatrix,&pos);
        return pos.xX==eye.xX && pos.xY==eye.xY && pos.xZ==eye.xZ && oso_smooth_world(s->id,eye);
    }
    return 0;
}

/* Test the proposed sector, not the entrance sector. Use the same static
 * and dynamic primitives as CAM_Vis without changing the active sector,
 * the global static-test switch or the script's visibility policy. */
static int oso_smooth_clear(HIE_tdstSuperObject *camera,HIE_tdstSuperObject *sector,
                            MTH3D_tdstVector target,MTH3D_tdstVector eye)
{
    SECT_tdxHandleOfElementLstCollisionInteraction node;
    MTH3D_tdstVector delta={eye.xX-target.xX,eye.xY-target.xY,eye.xZ-target.xZ};
    int n;
    if (HIE_bDetectIntersectSegmentWithSuperObject(&target,&delta,sector) ||
        CAM_fn_cSendSegmentInDynamicWorld(&target,&eye,sector,camera)) return 0;
    SECT_M_ForEachCollisionNodeInCollisionInteractionList(sector,node,n) {
        HIE_tdstSuperObject *other;
        if (!node || !(other=SECT_GetSectorInCollisionList(node)) ||
            HIE_bDetectIntersectSegmentWithSuperObject(&target,&delta,other) ||
            CAM_fn_cSendSegmentInDynamicWorld(&target,&eye,other,camera)) return 0;
    }
    return 1;
}

static int oso_smooth_link(HIE_tdstSuperObject *sector,HIE_tdstSuperObject *subject)
{
    SECT_tdxHandleOfElementLstGraphicInteraction node;
    int n;
    if (sector==subject) return 1;
    SECT_M_ForEachGraphicNodeInGraphicInteractionList(sector,node,n) {
        if (!node) return 0;
        if (SECT_GetSectorInGraphicList(node)==subject) return 1;
    }
    return 0;
}

/* Six consecutive local CHECKs were refused during startup R14. The first
 * normal pass alone may initialize the parser at the script's own eye.
 * Never replace the Work destination or invoke an alternate-eye search. */
static int oso_smooth_start(HIE_tdstSuperObject *camera,HIE_tdstSuperObject *hero,
                            MS_tdxHandleToCineinfo info,DNM_tdstParsingDatas *parser)
{
    MS_tdxHandleToInternalCineinfo cur=info->hCurrent,w=info->hWork;
    OsoCameraPlacement prior=oso_smooth.prior;
    MTH3D_tdstVector eye,pos,origin,target,up={0,0,1};
    HIE_tdstSuperObject *sector,*subject;
    float x,y;
    if (GAM_g_ulEngineTrameNumber!=7 || oso_smooth.prior_step!=6 ||
        !prior.tick || !oso_same_axis_owner(prior.owner,oso_axis_owner()) ||
        prior.tick>oso_snapshot_tick() || oso_camera_anchor.owner.seat || oso_rendered_owner.seat ||
        oso_smooth.step!=GAM_g_ulEngineTrameNumber || !oso_smooth.actor || oso_bast_seeded ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        !oso_reflex(hero,3) || !oso_slide_rule(camera,11,1) ||
        info->ucPerIAFlags || info->ucVolIAFlags!=C_VolIAFlags_CurrentAlreadyCopiedInWork ||
        info->eState!=CAM_e_State_GoToOptimal || cur->uwIAFlags || cur->uwDNMFlags ||
        w->uwIAFlags!=(C_IAFlags_PositionIsAlreadyComputed|C_IAFlags_NoDynSpeed) ||
        w->uwDNMFlags || w->hSuperObjectTargeted!=hero || w->hSecondSuperObjectTargeted ||
        w->eTypeOfViewport!=CAM_e_MainViewport || (unsigned char)w->cChannel!=255 ||
        !(w->xDistMax>0 && w->xDistMax<=12 && w->xDistMax==cur->xDistMax) ||
        w->stShiftTarget.xX || w->stShiftTarget.xY || w->stShiftTarget.xZ ||
        !M_GetMSHandle(camera,CollSet)) return 0;
    eye=info->stForcePosition;
    POS_fn_vGetTranslationVector(camera->hGlobalMatrix,&pos);
    POS_fn_vGetTranslationVector(hero->hGlobalMatrix,&origin);
    POS_fn_vRotateVector(&target,hero->hGlobalMatrix,&w->stShiftPos);
    target.xX+=origin.xX; target.xY+=origin.xY; target.xZ+=origin.xZ;
    x=eye.xX-target.xX; y=eye.xY-target.xY;
    if (!oso_stand_valid(&eye) || !oso_stand_valid(&pos) || !oso_stand_valid(&origin) || !oso_stand_valid(&target) ||
        oso_smooth_gap(target,origin)>9 || oso_smooth_gap(eye,origin)>24*24 || x*x+y*y<1 ||
        oso_smooth_gap(pos,origin)<48*48 || !oso_smooth_marker(camera,w,eye) ||
        !(sector=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&eye)) ||
        !SECT_fn_bIsInBorderBox(&eye,HIE_fn_hGetSuperObjectObject(sector)) ||
        !(subject=fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hero,SectInfo))) ||
        !oso_smooth_link(sector,subject) || !oso_smooth_clear(camera,subject,target,eye) ||
        (subject!=sector && !oso_smooth_clear(camera,sector,target,eye))) return 0;
    CAM_fn_vUpdateTargetPosition(info);
    fn_vInitAveragePositionDatasIfNecessary(info);
    CAM_fn_vForceCameraPos(camera,&eye);
    CAM_fn_vForceCameraTgt(camera,&target,&up);
    *DNM_M_p_stCPDGetPosition(parser)=eye;
    DNM_M_xCPDGetLastAngleMoveCam(parser)=0;
    oso_camera_seeded=info;
    oso_smooth.eye=eye;
    oso_smooth.target=target;
    oso_smooth.sector=sector;
    return 1;
}

/* Bast_20: the courtyard and the tunnel meet at the arch. The native
 * parser and the input axis keep their step pose. Reframe only the GLI
 * projection just produced by ToolCam, before any draw interpolation. */
#include "GLI/Vpt3D.h"

static int p662_sector(HIE_tdstSuperObject *so,int tunnel)
{
    const SECT_tdstSector *s;
    const MTH3D_tdstVector lo=tunnel ? (MTH3D_tdstVector){73.673f,-26.091f,-3.818f} :
                                      (MTH3D_tdstVector){95.367f,-28.568f,1.679f};
    const MTH3D_tdstVector hi=tunnel ? (MTH3D_tdstVector){95.367f,-21.305f,9.651f} :
                                      (MTH3D_tdstVector){125.085f,-.851f,12.282f};
    return so && so->ulTypeOfLinkedObject==HIE_C_ulSector &&
           (s=HIE_fn_hGetSuperObjectObject(so)) && !s->xVirtual &&
           oso_smooth_gap(lo,s->stMinMaxPoints[0])<1e-8f &&
           oso_smooth_gap(hi,s->stMinMaxPoints[1])<1e-8f;
}

static int p662_clear(HIE_tdstSuperObject *camera,HIE_tdstSuperObject *hero,
                      MTH3D_tdstVector root,MTH3D_tdstVector eye,MTH3D_tdstVector back)
{
    HIE_tdstSuperObject *yard,*tunnel,*from,*to;
    MTH3D_tdstVector inside={94,-23.5f,6};
    if (!SECT_hFatherSector || !M_GetMSHandle(camera,CollSet) ||
        !M_GetMSHandle(camera,SectInfo) || !M_GetMSHandle(hero,SectInfo) ||
        !p662_sector(yard=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&root),0) ||
        !p662_sector(tunnel=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&inside),1) ||
        fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hero,SectInfo))!=yard ||
        !(from=fn_h_SectInfoGetCurrentSector(M_GetMSHandle(camera,SectInfo))) ||
        (from!=yard && from!=tunnel) ||
        !SECT_fn_bIsInBorderBox(&eye,HIE_fn_hGetSuperObjectObject(from)) ||
        !(to=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&back)) ||
        (to!=yard && to!=tunnel) || !SECT_fn_bIsInBorderBox(&back,HIE_fn_hGetSuperObjectObject(to)) ||
        !oso_smooth_link(yard,tunnel) || !oso_smooth_link(tunnel,yard)) return 0;
    /* Check the move, three sight lines and the space around the new eye.
     * Both lists include the boundary masonry. Dynamic hits veto too. */
    for (int n=0;n<7;n++) {
        MTH3D_tdstVector a=root,b=back;
        if (!n) a=eye;
        else if (n<=3) a.xZ+=n==1 ? .2f : n==2 ? 1.3f : 2.4f;
        else {
            a=back;
            if (n==4) { a.xX-=.35f; b.xX+=.35f; }
            if (n==5) { a.xY-=.35f; b.xY+=.35f; }
            if (n==6) { a.xZ-=.35f; b.xZ+=.35f; }
        }
        if (!oso_smooth_clear(camera,yard,a,b) || !oso_smooth_clear(camera,tunnel,a,b) ||
            !oso_smooth_clear(camera,yard,b,a) || !oso_smooth_clear(camera,tunnel,b,a)) return 0;
    }
    return 1;
}

static int p662_frame(HIE_tdstSuperObject *camera,HIE_tdstSuperObject *hero,GLI_tdstCamera *gli)
{
    POS_tdstCompletePosition pose;
    MTH3D_tdstVector root,eye,i,j,k,back,forward;
    float dx,dy,d,flat,x,y,h,s,t,w,pitch,norm;
    POS_fn_vGetTranslationVector(hero->hGlobalMatrix,&root);
    POS_fn_vGetTranslationVector(camera->hGlobalMatrix,&eye);
    if (!(oso_smooth_gap(root,(MTH3D_tdstVector){oso_camera_anchor.xyz[0],
           oso_camera_anchor.xyz[1],oso_camera_anchor.xyz[2]})<.25f)) return 0;
    if (!(root.xX>96 && root.xX<97 && root.xY>-21.1f && root.xY<-20 &&
          root.xZ>2.3f && root.xZ<7.7f && eye.xX>93.5f && eye.xX<98 &&
          eye.xY>-24 && eye.xY<-21.6f && eye.xZ>5.4f && eye.xZ<7.5f)) return 0;
    dx=eye.xX-root.xX; dy=eye.xY-root.xY;
    flat=sqrtf(dx*dx+dy*dy);
    d=sqrtf(oso_smooth_gap(root,eye));
    if (!(flat>1.1f && flat<4 && d<5)) return 0;
    POS_fn_vGetRotationMatrix(camera->hGlobalMatrix,&i,&j,&k);
    h=sqrtf(j.xX*j.xX+j.xY*j.xY);
    if (!(h>.75f && fabsf(h*h+j.xZ*j.xZ-1)<.001f)) return 0;
    x=j.xX/h; y=j.xY/h;
    if (!(y<-.6f && x*dx+y*dy>.99f*flat &&
          oso_smooth_gap(i,(MTH3D_tdstVector){y,-x,0})<.0001f &&
          oso_smooth_gap(k,(MTH3D_tdstVector){-x*j.xZ,-y*j.xZ,h})<.0001f)) return 0;
    /* Require the exact live (I,K,-J) conversion, not a stale, blended,
     * mirrored or already adjusted viewport. */
    forward=(MTH3D_tdstVector){-j.xX,-j.xY,-j.xZ};
    POS_fn_vCopyMatrix(&pose,camera->hGlobalMatrix);
    POS_fn_vSetRotationMatrix(&pose,&i,&k,&forward);
    POS_fn_vInvertIsoMatrix(&pose,&pose);
    if (memcmp(&pose,&gli->stMatrix,sizeof pose)) return 0;
    /* Preserve height and yaw. Fade in over the last two units of approach
     * and ease out along the same curve as native follow recovers. */
    t=d<3 ? 1 : (5-d)*.5f;
    w=t*t*(3-2*t);
    s=w*(4.5f-flat);
    if (s<.001f) return 0;
    back=(MTH3D_tdstVector){eye.xX+x*s,eye.xY+y*s,eye.xZ};
    if (!(back.xX>92 && back.xX<99 && back.xY>-25.5f && back.xY<-21.6f) ||
        !p662_clear(camera,hero,root,eye,back)) return 0;
    pitch=(1-w)*j.xZ/h+w*(back.xZ-root.xZ-1.3f)/(x*dx+y*dy+s);
    norm=1/sqrtf(1+pitch*pitch);
    i=(MTH3D_tdstVector){y,-x,0};
    k=(MTH3D_tdstVector){-x*pitch*norm,-y*pitch*norm,norm};
    forward=(MTH3D_tdstVector){-x*norm,-y*norm,-pitch*norm};
    POS_fn_vSetRotationMatrix(&pose,&i,&k,&forward);
    POS_fn_vSetTranslationVector(&pose,&back);
    POS_fn_vInvertIsoMatrix(&pose,&pose);
    gli->stMatrix=pose;
    return 1;
}

static int p662_jump(HIE_tdstSuperObject *hero,unsigned local)
{
    static const OsoSkiType ray={1,0,0},standard={2,1,1};
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)g_stEngineStructure.a_hViewportArray;
    const GLI_tdstSpecificAttributesFor3D *port=g_stEngineStructure.stViewportAttr.p_vSpecificToXD;
    HIE_tdstSuperObject *camera,*movie;
    MS_tdxHandleToCineinfo info;
    OsoAxisOwner owner;
    unsigned long tick;
    int maximum;
    if (_stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        !local || local>4 || !hero || oso_watch.mode!=OSO_CAM_LOCAL || oso_watch.target!=local ||
        oso_view_slot!=(int)local || oso_view_actors[local-1]!=hero ||
        hero!=GAM_g_hMainCharacterSO || hero!=g_stEngineStructure.g_hMainActor ||
        hero!=oso_player_actor(local) || !hero->hGlobalMatrix ||
        !oso_ski_view_match(hero,&ray) || !oso_std(hero)->ucHitPoints ||
        (oso_std(hero)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !oso_reflex(hero,5) || oso_view_attached(hero) ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        oso_control_sequence() || oso_encounter_held() || oso_link_stalled() ||
        oso_party_paused() || oso_reconnecting() || oso_scene_id() || oso_camera_seeded) return 0;
    owner=oso_axis_owner();
    tick=oso_snapshot_tick();
    if (owner.seat!=local || !owner.epoch || owner.vehicle ||
        !oso_same_axis_owner(oso_rendered_owner,owner) ||
        !oso_same_axis_owner(oso_camera_anchor.owner,owner) || oso_camera_anchor.tick!=tick ||
        !oso_guest_return_pair(tick) || oso_health(local,&maximum)<=0 ||
        oso_platform_riding(&oso_passengers,tick,local) || oso_remote_scripted(oso_player_anim(local)) ||
        !(movie=oso_ly_find(102,35,50,"SDZ_THX_Sbire")) || !oso_slide_rule(movie,9,6) ||
        !view || !view->bValid || view->hTempCamera || !view->p_stCamera || !port ||
        view->p_stCamera!=port->p_stCam || port->p_stCam->lCameraMode!=GLI_C_lPersCamWithoutDistorsion ||
        !(camera=view->hCamera) || camera!=g_stEngineStructure.h_StdCamCaracter ||
        &view->p_stCamera->stMatrix==camera->hGlobalMatrix || &view->p_stCamera->stMatrix==hero->hGlobalMatrix ||
        !camera->hGlobalMatrix || !oso_ski_view_match(camera,&standard) ||
        !oso_slide_rule(camera,11,1) || CAM_g_hOldTargetedPerso!=hero ||
        !(info=M_GetMSHandle(camera,Cineinfo)) || info->ucVolIAFlags ||
        info->eState==CAM_e_TempState_GhostMode || info->eState==CAM_e_TempState_ApexMode ||
        (info->ucPerIAFlags&C_PerIAFlags_PosIsForced) ||
        !oso_camera_single(info->hCurrent,hero) || !oso_camera_single(info->hWork,hero) ||
        info->hWork==info->hCurrent || info->hWork==info->hInit || info->hWork==info->hVisibility ||
        ((info->ucPerIAFlags&C_PerIAFlags_VisibilityCopied) && !oso_camera_single(info->hVisibility,hero)))
        return 0;
    return p662_frame(camera,hero,port->p_stCam);
}

static int oso_smooth_finished(void)
{
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)g_stEngineStructure.a_hViewportArray;
    HIE_tdstSuperObject *camera;
    MS_tdxHandleToCineinfo info;
    MTH3D_tdstVector pos,x,y,z,t=oso_smooth.target;
    float dot;
    if (!oso_same_axis_owner(oso_smooth.pending.owner,oso_axis_owner()) ||
        oso_smooth.pending.tick!=oso_snapshot_tick() || !view || !view->bValid ||
        !(camera=view->hCamera) || camera!=g_stEngineStructure.h_StdCamCaracter ||
        !camera->hGlobalMatrix || !HIE_fn_hGetSuperObjectObject(camera) ||
        !(info=M_GetMSHandle(camera,Cineinfo)) || info!=oso_camera_seeded ||
        info->ucPerIAFlags || info->ucVolIAFlags || !oso_slide_rule(camera,11,1) ||
        !oso_camera_single(info->hCurrent,GAM_g_hMainCharacterSO) ||
        !M_GetMSHandle(camera,SectInfo) ||
        fn_h_SectInfoGetCurrentSector(M_GetMSHandle(camera,SectInfo))!=oso_smooth.sector) return 0;
    POS_fn_vGetTranslationVector(camera->hGlobalMatrix,&pos);
    POS_fn_vGetRotationMatrix(camera->hGlobalMatrix,&x,&y,&z);
    /* Native +Y is the unit vector from target to eye. */
    dot=y.xX*(pos.xX-t.xX)+y.xY*(pos.xY-t.xY)+y.xZ*(pos.xZ-t.xZ);
    return oso_stand_valid(&pos) && oso_smooth_gap(pos,oso_smooth.eye)<.01f &&
           dot>0 && dot*dot>.99f*oso_smooth_gap(pos,t);
}
#endif

/* GAM/Basic.c's same-map transfer seeds both the lens and its look target,
 * then lets the native visibility search choose the unobstructed view.
 * Do this before CameraManagement so the normal AI, mechanics, viewport
 * and first input heading all consume the same pose. */
static int oso_camera_recenter(HIE_tdstSuperObject *hero,unsigned local,int change)
{
    static const OsoSkiType ray={1,0,0},standard={2,1,1};
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    HIE_tdstSuperObject *camera;
    MS_tdxHandleToCineinfo info;
    MS_tdxHandleToInternalCineinfo current,work;
    DNM_tdstDynamics *dyn;
    DNM_tdstParsingDatas *parser;
    MTH3D_tdstVector target,pos,offset={0,2,2},up={0,0,1};
    float dx,dy,dz,radius;
    int maximum;
    int provisional=0;
    if (!view || !view->bValid || !(camera=view->hCamera) ||
        camera!=g_stEngineStructure.h_StdCamCaracter || !camera->hLocalMatrix ||
        !camera->hGlobalMatrix || !oso_ski_view_match(camera,&standard) ||
        !hero || hero!=g_stEngineStructure.g_hMainActor || !hero->hGlobalMatrix ||
        !oso_ski_view_match(hero,&ray) || !oso_std(hero)->ucHitPoints ||
        oso_health(local,&maximum)==0 || oso_camera_terminal(hero,NULL) ||
#ifdef OSO_CONTACT_GUEST
        ((provisional=oso_reflex(hero,14)) && !oso_camera_bast_start(hero,change)) ||
#else
        oso_reflex(hero,14) ||
#endif
        oso_remote_scripted(oso_player_anim(local)) || oso_view_attached(hero) ||
        oso_platform_riding(&oso_passengers,oso_snapshot_tick(),local) ||
        oso_control_sequence() || oso_encounter_held() || oso_link_stalled() ||
        oso_party_paused() || oso_reconnecting() || !SECT_hFatherSector ||
        !M_GetMSHandle(camera,SectInfo) || !M_GetMSHandle(hero,SectInfo) ||
        !(dyn=oso_life_dyn(camera)) || !DNM_M_p_stDynamicsGetReport(dyn) ||
        !(parser=fn_p_stDynamGetParsingDatas(M_GetMSHandle(camera,Dynam))) ||
        !(info=M_GetMSHandle(camera,Cineinfo)) || !(current=info->hCurrent) ||
        !(work=info->hWork) || !info->hInit || !info->hVisibility ||
        work==current || work==info->hInit || work==info->hVisibility ||
        current==info->hInit || current==info->hVisibility || info->hInit==info->hVisibility ||
        (info->ucPerIAFlags & C_PerIAFlags_PosIsForced) ||
        !oso_camera_single(current,hero)) return 0;
    if ((info->ucVolIAFlags & C_VolIAFlags_CurrentAlreadyCopiedInWork) &&
        !oso_camera_single(work,hero)) {
#ifdef OSO_CONTACT_GUEST
        if (!provisional && change==OSO_LENS_CHECK && !info->ucPerIAFlags)
            return oso_smooth_start(camera,hero,info,parser);
#endif
        return 0;
    }
    if ((info->ucPerIAFlags & C_PerIAFlags_VisibilityCopied) &&
        !oso_camera_single(info->hVisibility,hero)) return 0;

    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero),&target);
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(camera),&pos);
    if (!oso_stand_valid(&target) || !oso_stand_valid(&pos)) return 0;
    if (change==OSO_LENS_CHECK) {
        dx=target.xX-pos.xX; dy=target.xY-pos.xY; dz=target.xZ-pos.xZ;
        radius=(info->ucPerIAFlags & C_PerIAFlags_VisibilityCopied ?
                info->hVisibility : current)->xDistMax+5.0f;
        if (radius<12.0f) radius=12.0f;
        if (dx*dx+dy*dy+dz*dz<=radius*radius) return !provisional;
    }
    POS_fn_vMulMatrixVertex(&pos,HIE_fn_hGetSuperObjectGlobalMatrix(hero),&offset);
    if (!oso_stand_valid(&pos)) return 0;
    /* A failed visibility search can leave the old level position as a
     * stationary destination. Unwind only a saved, matching local lens.
     * Keep any current-frame Work overrides supplied by the script. */
    if (info->ucPerIAFlags & C_PerIAFlags_VisibilityCopied)
        CAM_fn_vSetCineinfoCurrentFromVisibility(info);
    CAM_fn_vSetCineinfoWorkFromCurrent(info);
    info->eState=CAM_e_State_GoToOptimal;
    info->stLastFailedOrigin=info->stLastFailedWanted=(MTH3D_tdstVector){0};
    info->xCounter1=info->xCounter2=info->xCounter3=info->xCounter4=0;
    info->xLastDeltaCut=0;
    info->cLastCutAngleSens=0;
    info->bCanDoBestPos=TRUE;
    info->ucPerIAFlags&=~(C_PerIAFlags_ConstraintMoveVisFailure|C_PerIAFlags_NoShift);
    info->ucVolIAFlags&=~C_VolIAFlags_CameraNotMove;
    CAM_fn_vUpdateTargetPosition(info);
    fn_vInitAveragePositionDatasIfNecessary(info);
    CAM_fn_vForceCameraPos(camera,&pos);
    CAM_fn_vForceCameraTgt(camera,&target,&up);
    CAM_fn_vForceBestPosition(camera);
    /* ForceCameraTgt seeds the target; the parser keeps its position
     * and angular inertia separately, including on a failed search. */
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(camera),
                                 DNM_M_p_stCPDGetPosition(parser));
    DNM_M_xCPDGetLastAngleMoveCam(parser)=0;
    oso_camera_seeded=info;
#ifdef OSO_CONTACT_GUEST
    /* Native camera AI still runs. Leave the anchor and input heading
     * unpublished until the ordinary post-R14 check, even on this tick. */
    if (provisional) {
        oso_bast_seeded=1;
        return 0;
    }
#endif
    return 1;
}

#ifdef OSO_CONTACT_GUEST
extern uint64_t oso_pending_local_lease(int,unsigned long,const char *);

/* The PC Bast_20 entrance cut looks from #104 to #97. Identify that
 * shot only; neither point is ever used to place the local camera. */
static MS_tdxHandleToCineinfo oso_bast_opening(HIE_tdstSuperObject *hero,
    HIE_tdstSuperObject *camera,OsoCameraPlacement placed,int consumed)
{
    static const OsoSkiType standard={2,1,1};
    const MTH3D_tdstVector eye={5.207901f,75.823624f,-62.122875f};
    const MTH3D_tdstVector aim={126.171593f,-17.113369f,6.583909f};
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    MS_tdxHandleToCineinfo info;
    MS_tdxHandleToInternalCineinfo work;
    DNM_tdstParsingDatas *parser;
    MTH3D_tdstVector at,origin;
    OsoCameraPlacement now;
    unsigned local=placed.owner.seat;
    if (GAM_g_ulEngineTrameNumber!=1 || !local || local>4 || oso_camera_seeded || oso_bast_seeded ||
        oso_watch.mode!=OSO_CAM_LOCAL || oso_watch.target!=local ||
        oso_view_slot!=(int)local || oso_view_actors[local-1]!=hero ||
        !hero || hero!=GAM_g_hMainCharacterSO || !hero->hGlobalMatrix ||
        !oso_same_axis_owner(placed.owner,oso_axis_owner()) || _stricmp(oso_level(),"Bast_20") ||
        oso_pending_local_lease(local,placed.owner.epoch,"Bast_20")!=placed.owner.generation ||
        !oso_camera_sample(placed.owner,&now) || now.tick!=placed.tick ||
        oso_camera_change(now)!=OSO_LENS_CHECK || !oso_reflex(hero,14) ||
        !view || !view->bValid || !view->p_stCamera || !camera || camera!=view->hCamera ||
        camera!=g_stEngineStructure.h_StdCamCaracter || !camera->hGlobalMatrix ||
        !oso_ski_view_match(camera,&standard) || !(info=M_GetMSHandle(camera,Cineinfo)) ||
        info->ucPerIAFlags || !oso_camera_single(info->hCurrent,hero) ||
        !(work=info->hWork) || work->eTypeOfViewport!=CAM_e_MainViewport ||
        work->hSuperObjectTargeted!=hero || work->hSecondSuperObjectTargeted ||
        (work->uwDNMFlags & DNM_CAM_C_FixedOrientation) ||
        (work->uwIAFlags & C_IAFlags_RefAxisIsAlreadyComputed) ||
        !M_GetMSHandle(camera,Dynam) ||
        !(parser=fn_p_stDynamGetParsingDatas(M_GetMSHandle(camera,Dynam)))) return NULL;
    POS_fn_vGetTranslationVector(hero->hGlobalMatrix,&at);
    POS_fn_vGetTranslationVector(camera->hGlobalMatrix,&origin);
    if (!(oso_remote_distance2(placed.xyz,now.xyz)==0 &&
          oso_smooth_gap(at,(MTH3D_tdstVector){now.xyz[0],now.xyz[1],now.xyz[2]})<.000001f &&
          oso_smooth_gap(origin,eye)<.000001f)) return NULL;
    if (consumed) {
        MTH3D_tdstVector x,y,z;
        float dot;
        if (info->ucVolIAFlags || !oso_slide_rule(camera,11,9) ||
            !(oso_smooth_gap(*DNM_M_p_stCPDGetPosition(parser),eye)<.000001f &&
              oso_smooth_gap(*DNM_M_p_stCPDGetTarget(parser),aim)<.000001f)) return NULL;
        /* A later rotation can leave the parser looking at the old target. */
        POS_fn_vGetRotationMatrix(camera->hGlobalMatrix,&x,&y,&z);
        dot=y.xX*(eye.xX-aim.xX)+y.xY*(eye.xY-aim.xY)+y.xZ*(eye.xZ-aim.xZ);
        if (!(dot>0 && dot*dot>.9999f*oso_smooth_gap(eye,aim))) return NULL;
    } else if (info->ucVolIAFlags!=(C_VolIAFlags_CurrentAlreadyCopiedInWork |
                                   C_VolIAFlags_InitJustCopiedInCurrent) ||
        work->uwIAFlags!=(C_IAFlags_TargetIsAlreadyComputed | C_IAFlags_PositionIsAlreadyComputed |
                          C_IAFlags_NoAverageMoveTgtPerso | C_IAFlags_NoParseCutAngle) ||
        work->uwDNMFlags!=(DNM_CAM_C_NoLinearParsing | DNM_CAM_C_NoAngularParsing |
                           DNM_CAM_C_NoTargetParsing | DNM_CAM_C_NoObstacle) ||
        !oso_camera_bast_start(hero,OSO_LENS_CHECK)) return NULL;
    return info;
}

/* Let the first I9 update consume the computed Work shot. Only after
 * that pass can the normal provisional #76 seed use the free Current
 * lens. Refresh the GLI matrix before sector submission, without a
 * second AI/physics step or publishing a heading during R14. */
static void oso_bast_first_pass(HIE_tdstSuperObject *hero)
{
    OsoCameraPlacement placed=oso_smooth.prior;
    HIE_tdstSuperObject *camera=g_stEngineStructure.h_StdCamCaracter;
    MS_tdxHandleToCineinfo info=oso_bast_opening(hero,camera,placed,0);
    CAM_fn_vCameraManagement();
    if (info && info==oso_bast_opening(hero,camera,placed,1)) {
        struct tdstInternalStructurCineinfo_ used=*info->hWork;
        oso_camera_recenter(hero,placed.owner.seat,OSO_LENS_CHECK);
        if (oso_camera_seeded==info && oso_bast_seeded) {
            /* The search copies Current to Work. Leave the consumed
             * focal settings intact and Work available for the next AI. */
            *info->hWork=used;
            info->ucVolIAFlags=0;
            CAM_fn_vActualizeAViewport(1);
        }
    }
}
#endif

static void oso_camera_local_placement(HIE_tdstSuperObject *hero,unsigned local)
{
    OsoCameraPlacement now;
    OsoAxisOwner owner=oso_axis_owner();
    int change;
    if (owner.seat!=local || !oso_camera_sample(owner,&now)) return;
    change=oso_camera_change(now);
    if (change!=OSO_LENS_KEEP && !oso_camera_recenter(hero,local,change)) {
#ifdef OSO_CONTACT_GUEST
        if (GAM_g_ulEngineTrameNumber<=6 && oso_smooth.prior_step+1==GAM_g_ulEngineTrameNumber &&
            change==OSO_LENS_CHECK && !oso_camera_anchor.owner.seat && !oso_rendered_owner.seat &&
            oso_reflex(hero,14) && (!oso_smooth.prior_step ||
                (oso_same_axis_owner(oso_smooth.prior.owner,now.owner) && oso_smooth.prior.tick<=now.tick))) {
            oso_smooth.prior=now;
            oso_smooth.prior_step=GAM_g_ulEngineTrameNumber;
        }
#endif
        /* Recheck distance when the ordinary viewport becomes available.
         * A refused manual request never becomes a deferred forced cut. */
        oso_camera_anchor=(OsoCameraPlacement){0};
        return;
    }
#ifdef OSO_CONTACT_GUEST
    if (oso_smooth.sector) {
        oso_smooth.pending=now;
        return;
    }
    if (oso_camera_seeded) oso_last_cut=now;
#endif
    oso_camera_anchor=now;
}
#endif
static void oso_camera_pass(void)
{
    static unsigned long epoch;
    static uint64_t watched_generation;
    static unsigned last_local;
    static uint64_t local_generation;
    static int return_pending;
#ifdef OSO_SHELL_PROXY_H
    static unsigned vehicle_target;
#endif
    static unsigned host_follow;
    static uint64_t host_lease;
    static int checked;
    static FILE *trace;
    HIE_tdstSuperObject *saved=GAM_g_hMainCharacterSO;
    unsigned local=(unsigned)oso_seat(), placed=0, i;
    uint64_t generation;
    unsigned prior=epoch==oso_snapshot_epoch() && oso_watch.mode==OSO_CAM_FOLLOW
                   ? oso_watch.target : 0;
    void *actors[4]={0};
    if (oso_new_camera_visit) {
#ifdef OSO_SHELL_PROXY_H
        vehicle_target=0;
#endif
        epoch=last_local=host_follow=0;
        watched_generation=local_generation=host_lease=0;
        return_pending=oso_cycle_requested=oso_new_camera_visit=0;
        prior=0;
    }
    /* On the authoritative host the native analog routine derives movement
     * from the vector between StdCamer and each player. If the main actor
     * falls, leaving that camera behind makes a held direction reverse when
     * a surviving player reaches it. Borrow the survivor only for this pass. */
    if (!local) {
        unsigned living=oso_host_camera_targets(saved),target=host_follow;
        uint64_t lease;
        last_local=0;
        return_pending=oso_cycle_requested=0;
        if (!target || !(living & (1u<<(target-1))) ||
            host_lease!=oso_actor_generation(target)) {
            target=0;
            for (i=1;i<4;i++)
                if ((living & (1u<<i)) && oso_actor_generation(i+1)) { target=i+1; break; }
        }
        lease=target ? oso_actor_generation(target) : 0;
        if (!lease) target=0;
#ifndef OSO_CAMERA_FIXTURE
        if (oso_life_log && (target!=host_follow || lease!=host_lease))
            fprintf(oso_life_log,"HOST_VIEW %lu %u %u\n",
                    (unsigned long)GAM_g_ulEngineTrameNumber,target,living);
#endif
        if (target) {
            oso_camera_follow(saved,oso_player_actor(target),target==host_follow && lease==host_lease);
            host_follow=target;
            host_lease=lease;
            return;
        }
        if (host_follow && saved && saved==oso_player_actor(1) && (oso_camera_living() & 1u))
            oso_camera_return(saved);
    }
    host_follow=0;
    host_lease=0;
    if (!local || local>4 || !saved || !oso_snapshot_tick() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        _stricmp(g_stEngineStructure.szLevelName,oso_level())) {
        oso_cycle_requested=0;
        oso_watch=(OsoSpectator){0};
        watched_generation=0;
        return_pending=last_local=0;
        CAM_fn_vCameraManagement();
        return;
    }
    generation=oso_actor_generation(local);
    if (epoch!=oso_snapshot_epoch() || local!=last_local || local_generation!=generation) {
#ifdef OSO_SHELL_PROXY_H
        vehicle_target=0;
#endif
        epoch=oso_snapshot_epoch();
        last_local=local;
        local_generation=generation;
        return_pending=0;
        oso_watch=(OsoSpectator){0};
        oso_cycle_requested=0;
        prior=0;
    } else if (oso_watch.follow && (!watched_generation ||
               watched_generation!=oso_actor_generation(oso_watch.follow))) {
#ifdef OSO_SHELL_PROXY_H
        vehicle_target=0;
#endif
        oso_watch=(OsoSpectator){0};
        oso_cycle_requested=0;
        prior=0;
    }
    if (oso_view_slot==(int)local && !oso_scene_active()) {
        for (i=0;i<4;i++) {
            if (oso_view_actors[i] && oso_view_actors[i]==oso_player_actor(i+1) &&
                oso_actor_generation(i+1)) {
                actors[i]=oso_view_actors[i];
                placed|=1u<<i;
            }
        }
    }
    unsigned candidates=placed;
#ifdef OSO_RAZOR_VIEW_H
    /* Rhop_10: a lethal hit can precede LIFE by the whole death action.
       While spectating, prefer another placed fighter over a confirmed
       zero-HP target. Keep LIFE authoritative for control, timers and wipes. */
    if (placed && (oso_dead() & (1u<<(local-1))) && oso_razor_view_map()) {
        unsigned live=placed & oso_roster() & ~(unsigned)oso_dead(), zero=0, healthy=0;
        for (i=0;i<4;i++) if (live & (1u<<i)) {
            int maximum, hp=oso_health(i+1,&maximum);
            if (hp==0) zero|=1u<<i;
            if (hp>0) healthy|=1u<<i;
        }
        if (healthy) candidates&=~zero;
    }
#endif
    oso_camera_step(&oso_watch,local,oso_roster(),(unsigned)oso_dead(),candidates,
                    oso_scene_active(),oso_team_wipe());
    if (oso_team_wipe() || !(oso_roster() & (1u<<(local-1)))) return_pending=0;
    if (oso_cycle_requested && !GAM_g_bInGameMenu && oso_watch.mode==OSO_CAM_FOLLOW &&
        prior==oso_watch.target) {
        unsigned eligible=candidates & oso_roster() & ~(unsigned)oso_dead();
        for (i=0;i<4;++i) {
            unsigned next=(oso_watch.target+i)%4u;
            if (eligible & (1u<<next)) {
                oso_watch.follow=oso_watch.target=next+1;
                break;
            }
        }
    }
    watched_generation=oso_watch.follow ? oso_actor_generation(oso_watch.follow) : 0;
    oso_cycle_requested=0;
    if (!checked) {
        const char *path=getenv("OSO_CAMERA_LOG");
        checked=1;
        if (path && *path) trace=fopen(path,"ab");
    }
    if (trace) {
        fprintf(trace,"CAMERA %lu %lu %u %u %u %u %d %u\n",epoch,oso_snapshot_tick(),
                local,oso_roster(),(unsigned)oso_dead(),placed,(int)oso_watch.mode,oso_watch.target);
        fflush(trace);
    }
    /* Only the camera pass sees the survivor. Never replace the local
     * actor during AI, physics, world replication or checkpoint polling. */
#if defined(OSO_SHELL_PROXY_H) || defined(OSO_RAZOR_VIEW_H)
    {
        unsigned target=oso_watch.target;
#ifdef OSO_RAZOR_VIEW_H
        if (oso_razor_view_map() &&
            oso_razor_view_camera(saved,target,target && target<=4 ? actors[target-1] : NULL,
                                  &return_pending,&prior)) {
#ifdef OSO_SHELL_PROXY_H
            vehicle_target=0;
#endif
            if (trace) {
                fprintf(trace,"RAZOR_CAMERA %lu %u %u 24\n",oso_snapshot_tick(),local,target);
                fflush(trace);
            }
            return;
        }
#endif
#ifdef OSO_SHELL_PROXY_H
        unsigned ski=oso_ski_view_map(),mine=oso_mine_view_map();
        HIE_tdstSuperObject *vehicle=target && target<=4 && actors[target-1] ?
            (mine ? oso_mine_view_subject(target) :
             ski ? oso_ski_view_subject(target) : oso_shell_proxy_subject(target)) : NULL;
        if (vehicle) {
            oso_camera_follow(saved,vehicle,vehicle_target==target);
            vehicle_target=target;
            return_pending=1;
            if (trace) {
                fprintf(trace,"%s_CAMERA %lu %u %u %u\n",mine ? "MINE" : ski ? "SKI" : "SHELL",
                        oso_snapshot_tick(),local,target,mine ? mine : ski ? ski : oso_shell_proxy.id);
                fflush(trace);
            }
            return;
        }
        /* A spectator can keep the same seat through dismount. Let the
         * native camera detect the change from vehicle to physical Ray. */
        if (vehicle_target) prior=0;
        vehicle_target=0;
#endif
    }
#endif
    if (oso_watch.mode==OSO_CAM_FOLLOW && oso_watch.target) {
        return_pending=1;
        oso_camera_follow(saved,(HIE_tdstSuperObject *)oso_camera_subject(&oso_watch,actors),
                          prior==oso_watch.target);
    } else {
        /* WAIT, scene playback and menu frames may separate the last
           follow pass from the first controllable frame after placement. */
        if (return_pending && !GAM_g_bInGameMenu && oso_watch.mode==OSO_CAM_LOCAL &&
#ifdef OSO_RAZOR_VIEW_H
            oso_razor_view_physical() &&
#endif
            actors[local-1]==saved) {
            oso_camera_return(saved);
            return_pending=0;
        }
#ifdef OSO_REJOIN_CAMERA
        if (oso_watch.mode==OSO_CAM_LOCAL && oso_watch.target==local && actors[local-1]==saved)
            oso_camera_local_placement(saved,local);
#ifdef OSO_CONTACT_GUEST
        if (GAM_g_ulEngineTrameNumber==1 && oso_smooth.prior_step==1 && !oso_bast_seeded &&
            !_stricmp(g_stEngineStructure.szLevelName,"Bast_20"))
            oso_bast_first_pass(saved);
        else
#endif
#endif
        CAM_fn_vCameraManagement();
#if defined(OSO_CONTACT_GUEST) && defined(OSO_REJOIN_CAMERA)
        p662_jump(saved,local);
#endif
#ifdef OSO_BONUS_VIEW_H
        if (trace && saved==g_stEngineStructure.g_hMainActor && oso_bonus_shared_runner() &&
            HIE_fn_hGetSuperObjectGlobalMatrix(saved)) {
            MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(saved));
            fprintf(trace,"BONUS_CAMERA %lu %u 13 %.9g %.9g %.9g\n",oso_snapshot_tick(),
                    local,pos->xX,pos->xY,pos->xZ);
            fflush(trace);
        }
#endif
    }
}

static void oso_camera_management(void)
{
    OsoAxisOwner owner;
    oso_camera_pass();
#ifdef OSO_REJOIN_CAMERA
#ifdef OSO_CONTACT_GUEST
    if (oso_smooth.pending.tick && oso_smooth_finished())
        oso_last_cut=oso_camera_anchor=oso_smooth.pending;
    if (oso_smooth.prior_step && oso_smooth.prior_step!=GAM_g_ulEngineTrameNumber)
        oso_smooth=(OsoSmooth){0};
#endif
    oso_camera_seeded=NULL;
    oso_camera_manual=(OsoAxisOwner){0};
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
    /* No matching update this pass (including a cut): break continuity. */
    oso_slide_previous=oso_slide_now;
    oso_slide_now=(OsoSlidePose){0};
#endif
    owner=oso_axis_owner();
    if (!owner.seat || oso_watch.mode!=OSO_CAM_LOCAL || oso_watch.target!=owner.seat ||
        oso_view_slot!=(int)owner.seat || !GAM_g_hMainCharacterSO ||
        oso_view_actors[owner.seat-1]!=GAM_g_hMainCharacterSO ||
        oso_player_actor(owner.seat)!=GAM_g_hMainCharacterSO)
        owner=(OsoAxisOwner){0};
#ifdef OSO_REJOIN_CAMERA
    /* A placed hero can receive keys before its camera is ready. On a
     * physical handback only, require this pass's accepted local pose
     * (near or reseeded) before publishing the viewport axis. Keep owner
     * for the queued send: heading zero requests the native fallback. */
    if (owner.seat && !owner.vehicle && !oso_same_axis_owner(owner,oso_rendered_owner) &&
        (!oso_same_axis_owner(owner,oso_camera_anchor.owner) ||
         oso_camera_anchor.tick!=oso_snapshot_tick()))
        oso_rendered_owner=(OsoAxisOwner){0};
    else
#endif
    oso_rendered_owner=owner;
    if (oso_waiting_owner.seat) {
        int ready=oso_same_axis_owner(owner,oso_waiting_owner);
        oso_waiting_owner=(OsoAxisOwner){0};
        oso_send(ready ? oso_waiting_keys : 0,ready);
    }
}
#endif
