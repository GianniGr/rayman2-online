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

/* A native reload may reuse a level name, a seat number and even an actor
   address without an intervening camera frame. Invalidate the previous
   placement immediately, before the engine tears down the old hierarchy. */
static void oso_camera_exit(void)
{
    unsigned i;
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
/* Scope the missing #36 M16 work settings to the ordinary pilot
 * viewport. The camera script can still select a cut or another target. */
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
        s->local!=s->frame.pilot || !s->frame.hp || oso_link_stalled() ||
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
    int empty_visibility;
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
    /* A borrowed target can be saved by CAM_fn_vMakeAsNewIdealPosition
       on any map. The next RestoreNormalState copies that slot back into
       both Current and Work. Never put its old NULL into a fresh copy. */
    empty_visibility=info && hero && subject && original[0]==hero && binding[2] &&
        !original[2] && binding[2]!=binding[0] && binding[2]!=binding[1] &&
        !(info->ucPerIAFlags&C_PerIAFlags_VisibilityCopied);
#endif
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
    oso_ski_lens=info ? oso_ski_lens_begin(view->hCamera,info,hero,subject) : NULL;
#endif
    for (i=0;i<3;i++)
        if (binding[i] && original[i]==hero)
            binding[i]->hSuperObjectTargeted=subject;
    if (continuous && CAM_g_hOldTargetedPerso==hero) CAM_g_hOldTargetedPerso=subject;
    GAM_g_hMainCharacterSO=subject;
    CAM_fn_vCameraManagement();
    GAM_g_hMainCharacterSO=hero;
#if defined(OSO_SKI_VIEW_H) && !defined(OSO_CAMERA_FIXTURE)
    oso_ski_lens=NULL;
#endif
#ifdef C_PerIAFlags_VisibilityCopied
    if (empty_visibility && info->hCurrent==binding[0] && info->hVisibility==binding[2] &&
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

static void oso_camera_pass(void)
{
    static unsigned long epoch;
    static uint64_t watched_generation;
    static unsigned last_local;
    static uint64_t local_generation;
    static int return_pending;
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
        epoch=oso_snapshot_epoch();
        last_local=local;
        local_generation=generation;
        return_pending=0;
        oso_watch=(OsoSpectator){0};
        oso_cycle_requested=0;
        prior=0;
    } else if (oso_watch.follow && (!watched_generation ||
               watched_generation!=oso_actor_generation(oso_watch.follow))) {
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
#ifdef OSO_SHELL_PROXY_H
        static unsigned long vehicle_epoch;
        static unsigned vehicle_target;
#endif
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
            oso_camera_follow(saved,vehicle,vehicle_epoch==epoch && vehicle_target==target);
            vehicle_epoch=epoch;
            vehicle_target=target;
            return_pending=1;
            if (trace) {
                fprintf(trace,"%s_CAMERA %lu %u %u %u\n",mine ? "MINE" : ski ? "SKI" : "SHELL",
                        oso_snapshot_tick(),local,target,mine ? mine : ski ? ski : oso_shell_proxy.id);
                fflush(trace);
            }
            return;
        }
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
        CAM_fn_vCameraManagement();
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
    owner=oso_axis_owner();
    if (!owner.seat || oso_watch.mode!=OSO_CAM_LOCAL || oso_watch.target!=owner.seat ||
        oso_view_slot!=(int)owner.seat || !GAM_g_hMainCharacterSO ||
        oso_view_actors[owner.seat-1]!=GAM_g_hMainCharacterSO ||
        oso_player_actor(owner.seat)!=GAM_g_hMainCharacterSO)
        owner=(OsoAxisOwner){0};
    oso_rendered_owner=owner;
    if (oso_waiting_owner.seat) {
        int ready=oso_same_axis_owner(owner,oso_waiting_owner);
        oso_waiting_owner=(OsoAxisOwner){0};
        oso_send(ready ? oso_waiting_keys : 0,ready);
    }
}
#endif
