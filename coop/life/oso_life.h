#ifndef OSO_LIFE_H
#define OSO_LIFE_H
#if !defined(OSO_SUPPORT_TEST) && !defined(OSO_ENCOUNTER_FIXTURE)
#include "oso_respawn.h"
#include "oso_grapple_progress.h"
#include "MEC/dnmdynam.h"
#include "MEC/DNMObsta.h"
#include "MEC/DNMRepor.h"
#include "MEC/DNMSurSt.h"
#include "MEC/MECDef.h"
#include "MEC/MECPfm.h"
#include "MEC/MECTools.h"
#include "GAM/InitEnum.h"
#include "GAM/Actions/CollSet.h"
#include "oso_net.h"
#endif
typedef struct {
    MTH3D_tdstVector pos;
    void *sector;
    unsigned long tick;
    unsigned hp;
} OsoStand;
static OsoStand oso_stands[4][90];
static unsigned long oso_sim;
static int oso_view_place(HIE_tdstSuperObject *actor, const float xyz[3]);
static int oso_intangible_pair(unsigned a, unsigned b, unsigned dead)
{
    /* A living teammate must never shove another off a ledge. Dead
       spectators must not block enemies, platforms or projectiles. */
    return (a && b && a!=b) || ((a|b) & dead)!=0;
}
#ifndef OSO_SUPPORT_TEST
static OsoLife oso_life;
static OsoReturn oso_returns[4];
static unsigned oso_new_deaths;
static void *oso_dying;
#if defined(RAYMAN2_REGRESS) && !defined(OSO_ENCOUNTER_FIXTURE)
#define OSO_DEATH_HEALTH 1
static void oso_death_reset(void);
static void oso_survivor_reset(void);
static void oso_survivor_zero(void *actor);
static void oso_survivor_sync(unsigned changed);
static void oso_death_sync(void);
static void oso_death_mark(unsigned i,void *actor,int placement);
static void oso_death_zero(unsigned i,void *actor);
static int oso_death_respawn(unsigned i,void *actor,OsoDecision d);
static int oso_death_script;
static int oso_cask_fall_proven(unsigned i,void *actor);
#endif
#endif
static FILE *oso_life_log;
#ifdef OSO_DEATH_HEALTH
/* The wire has no guest restart byte. Observe the actual StandardGame
 * before life zeroes it and after placement, including unmarked test deaths. */
static void oso_return_sample(const char *phase,unsigned i,MS_tdxHandleToStandardGame st)
{
    if (oso_life_log && getenv("OSO_RETURN_AUDIT") && getenv("R2_REGRESS_OUT"))
        fprintf(oso_life_log,"RETURN_HP %lu %s %u %lu %llu %u %u %u %u\n",oso_sim,phase,
                i+1,oso_owner_id(i),(unsigned long long)oso_actor_generation(i+1),
                (unsigned)st->ucHitPoints,(unsigned)st->ucHitPointsMax,
                (unsigned)st->ucHitPointsMaxMax,(unsigned)st->ucSaveHitPoints);
}
#endif
#ifndef OSO_ENCOUNTER_FIXTURE
/* A dead actor skips collider consumption. MEC_vInitTranslation also
 * leaves its old collision report intact. A material query can read an
 * individual obstacle even when the surface mask is empty. Clear both
 * only after successful recovery, before AI runs at the new location. */
static void oso_discard_old_contacts(HIE_tdstSuperObject *so,DNM_tdstDynamics *dyn)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    DNM_tdstReport *report;
    if (obj && obj->h_CollSet && fn_ucCollSetGetColliderPriority(obj->h_CollSet)) {
        if (oso_life_log)
            fprintf(oso_life_log,"OLD_HIT %lu %u\n",oso_sim,
                    (unsigned)fn_ucCollSetGetColliderPriority(obj->h_CollSet));
        fn_vCollSetSetColliderPriority(obj->h_CollSet,0);
    }
    if (dyn && DNM_M_bDynamicsIsCollisionReport(dyn) &&
        (report=DNM_M_p_stDynamicsGetReport(dyn))) {
        if (oso_life_log)
            fprintf(oso_life_log,"OLD_CONTACT %lu %lu\n",oso_sim,
                    (unsigned long)DNM_M_ulReportGetSurfaceState(report));
        DNM_p_stReportDefaultInit(report);
    }
}

/* Supplemental, per-actor part of the engine's native player-death reset.
 * The full reinitialization restarts map-entry scripts and the camera. */
extern void __cdecl fn_vReinitDesignerVariablesWithFlags(AI_tdstMind *,tdeObjectTreeInit);
static unsigned oso_death_pose[4];
/* The final frame of a death can equal the clip length. Such an
 * out-of-range frame is correctly omitted from the wire pose. Use the
 * underlying clip identity, never an invalid frame, for this comparison. */
static unsigned oso_death_clip(HIE_tdstSuperObject *so)
{
    MS_tdxHandleTo3dData data;
    tdxHandleToState state;
    tdstAnim3d *clip;
    if (!so || !HIE_fn_hGetSuperObjectObject(so) || !(data=M_GetMSHandle(so,3dData)) ||
        !(state=fn_h3dDataGetCurrentState(data)) || !(clip=fn_p_stGetAnimInState(state)))
        return 0;
    return 1u+clip->uwNumOfA3dGENERAL;
}
typedef struct {
    AI_tdstMind *mind;
    AI_tdstComport *actions,*responses;
} OsoRecovery;
static unsigned oso_terminal_behavior(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,
                                       OsoRecovery *recovery)
{
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstIntelligence *intel,*reflex;
    AI_tdstScriptAI *scripts,*reactions;
    AI_tdstComport *actions,*responses;
    if (!so || !st || !(obj=HIE_fn_hGetSuperObjectObject(so)) ||
        !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        st->otObjectFamilyType || st->otObjectModelType || st->ucHitPoints ||
        !(intel=mind->p_stIntelligence) || !(reflex=mind->p_stReflex) ||
        !intel->p_p_stScriptAI || !(scripts=*intel->p_p_stScriptAI) ||
        !reflex->p_p_stScriptAI || !(reactions=*reflex->p_p_stScriptAI) ||
        scripts->ulNbComport<22 || reactions->ulNbComport<4 ||
        !(actions=scripts->p_stComport) || !(responses=reactions->p_stComport) ||
        reflex->p_stCurrentComport!=responses) return 0;
    if (recovery) *recovery=(OsoRecovery){mind,actions,responses};
#ifdef OSO_DEATH_HEALTH
    if (recovery && scripts->ulNbComport==46 && intel->p_stCurrentComport==actions+23)
        return 24;
#endif
    return intel->p_stCurrentComport==actions+21 ? 22 :
           scripts->ulNbComport>=45 && intel->p_stCurrentComport==actions+44 ? 45 : 0;
}

#ifdef OSO_DEATH_HEALTH
#include "MEC/MEC.h"
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *so);
static void oso_view_refresh(HIE_tdstSuperObject *actor);

/* I24 n52's last zoom for the 1500 ms / 16 ms fall is (12+100)/1600.
   The native card switch leaves the vector intact. Collision uses the
   matrices before the end-of-step correction, so update them here too. */
static void oso_cask_restore_zoom(HIE_tdstSuperObject *so)
{
    DNM_tdstDynamics *dyn=oso_life_dyn(so);
    POS_tdxHandleToPosition now,prev,global;
    float x;
    if (!dyn || !MEC_fn_bIsBaseMechanic(dyn) || DNM_M_bDynamicsIsInit(dyn) ||
        DNM_M_bDynamicsIsChangeScale(dyn) || !so->hLocalMatrix ||
        !(global=HIE_fn_hGetSuperObjectGlobalMatrix(so))) return;
    x=DNM_M_p_stDynamicsGetScaleX(dyn);
    if (!(x>=0.069999f && x<=0.070001f) ||
        x!=DNM_M_p_stDynamicsGetScaleY(dyn) || x!=DNM_M_p_stDynamicsGetScaleZ(dyn)) return;
    now=DNM_M_p_stDynamicsGetCurrentMatrix(dyn);
    prev=DNM_M_p_stDynamicsGetPreviousMatrix(dyn);
    if (now->ulType!=POS_C_ulCompleteMatrixFlag || prev->ulType!=POS_C_ulCompleteMatrixFlag ||
        global->ulType!=POS_C_ulCompleteMatrixFlag) return;
    DNM_M_vDynamicsSetScale(dyn,1.f,1.f,1.f);
    DNM_M_vDynamicsSetChangeScale(dyn,1);
    MEC_fn_vUpdateMatrix(dyn,now);
    MEC_fn_vUpdateMatrix(dyn,prev);
    if (DNM_M_bDynamicsIsComplexSize(dyn)) {
        POS_tdxHandleToPosition older=DNM_M_p_stDynamicsGetPrevPreviousMatrix(dyn);
        POS_tdxHandleToPosition absolute=DNM_M_p_stDynamicsGetAbsolutePreviousMatrix(dyn);
        if (older->ulType==POS_C_ulCompleteMatrixFlag) MEC_fn_vUpdateMatrix(dyn,older);
        if (absolute->ulType==POS_C_ulCompleteMatrixFlag) MEC_fn_vUpdateMatrix(dyn,absolute);
    }
    MEC_fn_vUpdateMatrix(dyn,global);
    HIE_fn_vComputeNewRelativeMatrix(so);
    oso_view_refresh(so);
}
#endif

static int oso_recover_hero(int slot,HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,int commit)
{
    OsoRecovery recovery;
    AI_tdstMind *mind;
    AI_tdstIntelligence *intel,*reflex;
    unsigned pose,current=oso_terminal_behavior(so,st,&recovery);
#ifdef OSO_DEATH_HEALTH
    /* Cask fall: positive-H M7 ends in BreakAI with I24/R1 and D35
       expired. Reuse the normal death reset only for this recorded clip.
       The live clip and action tables are checked again below. */
    if (current==24 && (!oso_cask_fall_proven((unsigned)slot,so) ||
                        oso_death_pose[slot]!=1u+125u)) return 1;
#endif
    /* Nave_15 and Rhop_10 both repeat the terminal instruction on the
       first frame after a placement, even at full HP. Only recover those
       verified behavior pairs when this hero kept its own death clip. */
    if (!current) return 1;
    mind=recovery.mind;
    intel=mind->p_stIntelligence;
    reflex=mind->p_stReflex;
    pose=oso_death_clip(so);
    if (oso_life_log && (commit || !(oso_sim%60)))
        fprintf(oso_life_log,"RECOVER %lu %d %u %u %u\n",oso_sim,slot+1,current,
                oso_death_pose[slot],pose);
    if (!pose || pose!=oso_death_pose[slot] ||
        !intel->p_stActionTable || !reflex->p_stActionTable ||
        (intel->p_stActionTable->ucNbEntries && !intel->p_stActionTable->p_stEntry) ||
        (reflex->p_stActionTable->ucNbEntries && !reflex->p_stActionTable->p_stEntry) ||
        !mind->p_stDsgMem || !mind->p_stDsgMem->p_p_stDsgVar ||
        !*mind->p_stDsgMem->p_p_stDsgVar || !mind->p_stDsgMem->p_cDsgMemBuffer) return 0;
    if (!commit) return 1;
#ifndef OSO_SUPPORT_TEST
    /* A survivor placement doesn't replay World I1. Keep its existing
       bank grant on #1, but reset depth, damage and all other DSG as usual. */
    char *bank=slot==0 ? oso_bank_swim_grant(so) : NULL;
#endif
#ifdef OSO_DEATH_HEALTH
    if (current==24) oso_cask_restore_zoom(so);
#endif
    fn_vReinitDesignerVariablesWithFlags(mind,OTI_PlayerDead);
#ifndef OSO_SUPPORT_TEST
    if (bank && !*bank) *bank=1;
#endif
    return fn_ucChangeComportIntell(intel,recovery.actions+1) &&
           fn_ucChangeComportIntell(reflex,recovery.responses+3);
}

/* A disconnected P1 leaves a native actor in the hierarchy. After a
 * confirmed death the roster can forget the slot before that actor has
 * been placed. Running the final AI22 command again would enter AI44. */
typedef struct {
    HIE_tdstSuperObject *actor,*world;
    unsigned pose;
} OsoVacantMain;
static OsoVacantMain oso_vacant_main;

static int oso_main_held(void *actor)
{
    return actor && actor==oso_vacant_main.actor && gp_stDynamicWorld==oso_vacant_main.world;
}

static unsigned oso_sync_owners(OsoLife *life,OsoReturn slots[4],const unsigned long owners[4],
                                unsigned active,HIE_tdstSuperObject *main,MS_tdxHandleToStandardGame st)
{
    unsigned i,changed;
    int departing=(life->dead & life->roster & 1u) &&
                  (!(active&1u) || slots[0].owner!=owners[0]);
    if (oso_vacant_main.actor && (!oso_main_held(main) || oso_terminal_behavior(main,st,NULL)!=22 ||
        oso_death_clip(main)!=oso_vacant_main.pose)) oso_vacant_main=(OsoVacantMain){0};
    if (departing && gp_stDynamicWorld && oso_death_pose[0] &&
        oso_terminal_behavior(main,st,NULL)==22 && oso_death_clip(main)==oso_death_pose[0]) {
        oso_vacant_main=(OsoVacantMain){main,gp_stDynamicWorld,oso_death_pose[0]};
        if (oso_life_log)
            fprintf(oso_life_log,"VACANT %lu HOLD %u %u\n",oso_sim,oso_death_pose[0],life->ticks[0]);
    }
    for (i=0;i<4;i++) if (owners[i]!=slots[i].owner) oso_death_pose[i]=0;
    changed=oso_life_presence(life,slots,owners,active);
    if ((active&1u) && oso_main_held(main)) {
        /* A reserved owner keeps the remaining countdown. A replacement
         * waits only for the existing verified survivor placement. */
        if (!(life->dead&1u)) {
            life->dead |= 1u;
            life->ticks[0]=0;
            life->remaining=oso_life_timer(life);
        }
        oso_death_pose[0]=oso_vacant_main.pose;
        if (oso_life_log)
            fprintf(oso_life_log,"VACANT %lu RETURN %u %u\n",oso_sim,oso_death_pose[0],life->ticks[0]);
        oso_vacant_main=(OsoVacantMain){0};
    }
    return changed;
}
#endif
#ifndef OSO_SUPPORT_TEST
extern void *oso_player_actor(int seat);
extern unsigned oso_active_roster(void);
extern void oso_drop_interactions(void *actor);
extern unsigned oso_hero_terminal(void *actor);
static int oso_guardian_landing_clear(const OsoStand *landing);

int oso_dead_mask(void) { return (int)oso_life.dead; }
unsigned oso_seconds_left(void) { return oso_life.token ? 0u : (oso_life.remaining + 59u) / 60u; }
unsigned oso_seat_seconds(int slot)
{
    unsigned active = oso_active_roster() & 15u;
    if (slot < 1 || slot > 4 || !(oso_life.dead & (1u << (slot-1))) ||
        oso_life.token || (oso_life.dead & active) == active) return 0;
    return (oso_life.ticks[slot-1] + 59u) / 60u;
}

static int oso_life_enabled(void)
{
    static char previous[sizeof g_stEngineStructure.szLevelName];
    const char *path = getenv("OSO_DIR");
    const char *campaign = getenv("OSO_CAMPAIGN");
    const char *level = g_stEngineStructure.szLevelName;
    if (!oso_seat() && !(path && *path)) return 0;
    if (strncmp(previous, level, sizeof previous)) {
        memset(&oso_life, 0, sizeof oso_life);
        memset(oso_returns,0,sizeof oso_returns);
#ifdef OSO_DEATH_HEALTH
        oso_death_reset();
        oso_survivor_reset();
#endif
        memset(oso_stands, 0, sizeof oso_stands);
#ifndef OSO_ENCOUNTER_FIXTURE
        memset(oso_death_pose,0,sizeof oso_death_pose);
        oso_vacant_main=(OsoVacantMain){0};
#endif
        oso_new_deaths = 0;
        oso_sim = 0;
        memcpy(previous, level, sizeof previous);
    }
    if (!*level || !_stricmp(level, "Menu")) return 0;
    return (oso_seat() || (campaign && !strcmp(campaign, "1")) || !_stricmp(level, "Morb_00"))
        && (oso_active_roster() & 15u) && g_stEngineStructure.g_hMainActor
        && g_stEngineStructure.eEngineMode == E_EM_ModePlaying;
}
extern int oso_scene_active(void);
extern int oso_scripted_entry(void);

int oso_boss_active(void)
{
    return !oso_seat() && oso_life.token && oso_life.encounter==OSO_BOSS_FIGHT &&
           !oso_scene_active();
}

unsigned oso_combat_roster(void)
{
    unsigned active=oso_active_roster() & 15u;
    return oso_seat() ? active : oso_life_participants(&oso_life,active);
}

int oso_encounter_waiting(void)
{
#ifndef OSO_ENCOUNTER_FIXTURE
    if (oso_seat()) return oso_encounter_held();
#endif
    return oso_life_waiting(&oso_life);
}

#ifdef OSO_PLUM_RECOVERY_ENABLED
static void oso_plum_life_scope(void *hero);
#endif
static void oso_life_sync_roster(void)
{
    unsigned active, changed, previous, i;
    unsigned long owners[4];
    if (oso_seat() || !getenv("OSO_DIR")) return;
    (void)oso_life_enabled();
    active = oso_active_roster() & 15u;
    previous=oso_life.roster;
    for (i=0;i<4;i++) owners[i]=oso_owner_id(i);
    /* A death can be reported after the last life tick but before a
       transport loss. Preserve it for this owner before reserving a seat.
       A replacement is still cleared by the generation check below. */
    for (i=0;i<4;i++) {
        unsigned b=1u<<i;
        if ((previous & ~active & oso_new_deaths & ~oso_life.dead & b) &&
            owners[i] && owners[i]==oso_returns[i].owner) {
            oso_life.dead |= b;
            oso_life.ticks[i]=oso_life.token ? 0u : OSO_RESPAWN_TICKS;
        }
    }
#ifndef OSO_ENCOUNTER_FIXTURE
    {
        HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
        changed=oso_sync_owners(&oso_life,oso_returns,owners,active,main,main ? oso_std(main) : NULL);
    }
#else
    changed=oso_life_presence(&oso_life,oso_returns,owners,active);
#endif
    if ((previous & changed & 1u) && g_stEngineStructure.g_hMainActor
#ifndef OSO_ENCOUNTER_FIXTURE
        && !oso_razor_recovery_active()
#endif
       )
    {
#ifdef OSO_PLUM_RECOVERY_ENABLED
        oso_plum_life_scope(g_stEngineStructure.g_hMainActor);
#endif
        oso_drop_interactions(g_stEngineStructure.g_hMainActor);
#ifdef OSO_PLUM_RECOVERY_ENABLED
        oso_plum_life_scope(NULL);
#endif
    }
    oso_new_deaths &= ~changed;
#ifdef OSO_DEATH_HEALTH
    /* A hold may begin on the first poll after life zeroed fixed #1.
       Observe that template before retiring the disconnected death row. */
    oso_survivor_sync(changed);
    oso_death_sync();
#endif
    for (i=0;i<4;i++) {
        unsigned b=1u<<i;
        OsoReturn *r=&oso_returns[i];
        MS_tdxHandleToStandardGame st;
        if (changed & b) memset(oso_stands[i],0,sizeof oso_stands[i]);
        if (!(active & b) || !r->returning) continue;
        if ((oso_life.dead | oso_new_deaths) & b) { r->returning=0; continue; }
#ifndef OSO_ENCOUNTER_FIXTURE
        /* Don't undo the ship's native three-HP penalty during handback. */
        if (!i) {
            extern int oso_mine_loss_holds_hp(void *);
            if (oso_mine_loss_holds_hp(oso_player_actor(1))) { r->returning=0; continue; }
        }
#endif
        st=oso_std((HIE_tdstSuperObject *)oso_player_actor(i+1));
        if (!st || !st->ucHitPointsMax) continue;
        fn_vStandardGameSetHitPoints(st, r->hp && r->hp<st->ucHitPointsMax ?
                                     r->hp : st->ucHitPointsMax);
        r->returning=0;
    }
}

/* Called only by the authoritative outer controller. Reuse its token for
 * every phase, and finish only on a verified terminal event. */
int oso_encounter_begin(int kind, unsigned long token)
{
    if (oso_seat() || !oso_life_enabled()) return 0;
    oso_life_sync_roster();
    return oso_life_begin(&oso_life, (OsoEncounter)kind, token);
}

int oso_encounter_finish(int kind, unsigned long token)
{
    if (oso_seat() || !oso_life_enabled()) return 0;
    if (!oso_life_finish(&oso_life, (OsoEncounter)kind, token)) return 0;
    /* A same-step encounter may finish before even one support sample
       was skipped. Require fresh terrain evidence for the entire party. */
    memset(oso_stands,0,sizeof oso_stands);
    memset(oso_life.ticks,0,sizeof oso_life.ticks);
    oso_life.remaining=0;
    return 1;
}

int oso_encounter_kind(void)
{
    return (int)oso_life.encounter;
}

static unsigned oso_life_slot(void *actor)
{
    int i;
    if (actor) for (i = 0; i < 4; ++i)
        if (actor == oso_player_actor(i + 1)) return 1u << i;
    return 0;
}
int oso_skip_character_collision(void *first, void *second)
{
    unsigned a,b,dead,active=oso_active_roster();
    if (!first || !second || !active) return 0;
#ifndef OSO_ENCOUNTER_FIXTURE
    if (oso_shell_staged(first) || oso_shell_staged(second) ||
        oso_ski_staged(first) || oso_ski_staged(second) ||
        oso_mine_staged(first) || oso_mine_staged(second) ||
        oso_razor_recovery_staged(first) || oso_razor_recovery_staged(second) ||
        oso_bonus_stage(first) || oso_bonus_stage(second)) return 1;
#endif
    /* A sparse dedicated party still needs its native actor for copying
       and scripted progression. An empty P1 must not block other actors. */
    if (!(active & 1u) && !oso_seat() &&
        (first==g_stEngineStructure.g_hMainActor || second==g_stEngineStructure.g_hMainActor)
#ifndef OSO_ENCOUNTER_FIXTURE
        && !oso_shell_vehicle() && !oso_ski_vehicle() && !oso_mine_vehicle() &&
        !oso_bonus_shared_runner() && !oso_razor_vehicle_main()
#endif
       ) return 1;
    a=oso_life_slot(first);
    b=oso_life_slot(second);
    if (!a && !b) return 0;
    dead=oso_seat() ? (unsigned)oso_dead() : oso_life.dead | oso_new_deaths;
    return oso_intangible_pair(a,b,dead);
}
#ifndef OSO_ENCOUNTER_FIXTURE
/* One shared ride, one native loss. Keep deaths in the normal life queue
 * so a wipe uses the same ledger and checkpoint as a party fall. */
static void oso_life_ride_loss(void)
{
    unsigned party=oso_active_roster() & 15u;
#ifdef OSO_DEATH_HEALTH
    oso_death_reset();
    oso_survivor_reset();
#endif
    oso_new_deaths |= party;
    if (oso_life_log) fprintf(oso_life_log,"DEATH %lu %u\n",oso_sim,party);
}
#endif
int oso_life_mark(void *actor)
{
    unsigned slot;
    if (!oso_life_enabled()) return 0;
#ifndef OSO_ENCOUNTER_FIXTURE
    if (!actor && oso_dying) {
        int replay=oso_bonus_replay(oso_dying);
        if (replay>=0) return !replay;
    }
    if (!oso_seat() && oso_shell_native_loss(actor ? actor : oso_dying)) {
        oso_life_ride_loss();
        return 1;
    }
#endif
    slot = oso_life_slot(actor ? actor : oso_dying);
    if (!slot) {
        /* A level controller cannot independently request a whole-session reset. */
        if (oso_life_log) fprintf(oso_life_log,"UNOWNED %lu\n",oso_sim);
        return 1;
    }
    if (!oso_seat()) {
        if (!((oso_new_deaths | oso_life.dead) & slot)) {
#ifndef OSO_ENCOUNTER_FIXTURE
            int i=slot==1 ? 0 : slot==2 ? 1 : slot==4 ? 2 : 3;
#ifdef OSO_DEATH_HEALTH
            if (actor || oso_death_script) oso_death_mark(i,actor ? actor : oso_dying,actor!=NULL);
#endif
            oso_death_pose[i]=oso_death_clip(oso_player_actor(i+1));
#endif
#ifdef OSO_PLUM_RECOVERY_ENABLED
            oso_plum_recovery_capture(0,NULL,actor ? actor : oso_dying);
#endif
            oso_drop_interactions(actor ? actor : oso_dying);
        }
        oso_new_deaths |= slot;
        if (oso_life_log) fprintf(oso_life_log, "DEATH %lu %u\n", oso_sim, slot);
    }
    return 1;
}
void oso_life_notify(void *actor)
{
    oso_dying = actor;
    fn_vSnifThePlayerIsDead();
    oso_dying = NULL;
}
#ifndef OSO_ENCOUNTER_FIXTURE
int oso_life_mine_loss(void *actor,void *next,int placement,void *a,void *b,int both_perso)
{
    extern int oso_ski_bank_loss(void *,void *,int);
    extern int oso_mine_native_loss(void *,void *,int,void *,void *);
    extern int oso_razor_recovery_native_loss(void *,void *,void *,void *,int);
    extern int oso_departure_native_loss(void *,void *,int,void *,void *);
    if (!oso_life_enabled() || oso_seat()) return 0;
    if (!oso_ski_bank_loss(actor,next,placement) &&
        !oso_departure_native_loss(actor,next,placement,a,b) &&
        !oso_mine_native_loss(actor,next,placement,a,b) &&
        !(placement && oso_razor_recovery_native_loss(actor,next,a,b,both_perso))) return 0;
    oso_life_ride_loss();
    return 1;
}
void oso_life_script_death(void *actor,void *next)
{
    extern int oso_ski_native_loss(void *,void *);
    if (oso_life_mine_loss(actor,next,0,NULL,NULL,0)) return;
    if (oso_life_enabled() && !oso_seat() && oso_ski_native_loss(actor,next))
        oso_life_ride_loss();
#ifdef OSO_DEATH_HEALTH
    else { oso_death_script=1; oso_life_notify(actor); oso_death_script=0; }
#else
    else oso_life_notify(actor);
#endif
}
#endif
static int oso_life_stopped(void *actor)
{
    unsigned slot = oso_life_slot(actor);
    int seat;
#ifndef OSO_ENCOUNTER_FIXTURE
    if (!slot && oso_main_held(actor) && !oso_seat() && !(oso_active_roster()&1u)) return 1;
#endif
    if (!slot || !oso_life_enabled()) return 0;
    seat = oso_seat();
    return ((seat ? (unsigned)oso_dead() : (oso_life.dead | oso_new_deaths)) & slot) != 0;
}
int oso_life_wiped(void)
{
    unsigned active, dead;
    if (!oso_life_enabled()) return 0;
#ifndef OSO_ENCOUNTER_FIXTURE
    /* A roster drop can precede the matching LIFE/EGATE pair. The native
       client knows when that pair is pending, unlike the actor adapter. */
    if (oso_seat()) return oso_team_wipe();
#endif
    active = oso_active_roster() & 15u;
    dead = oso_life.dead;
    return active && !oso_encounter_waiting() && (dead & active) == active;
}
static DNM_tdstDynamics *oso_life_dyn(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj = HIE_fn_hGetSuperObjectObject(so);
    return obj && obj->h_Dynam ? fn_p_stDynamGetDynamics(obj->h_Dynam) : NULL;
}
#endif /* OSO_SUPPORT_TEST */
static int oso_stand_valid(const MTH3D_tdstVector *pos)
{
    return pos && pos->xX >= -100000.0f && pos->xX <= 100000.0f &&
           pos->xY >= -100000.0f && pos->xY <= 100000.0f &&
           pos->xZ >= -100000.0f && pos->xZ <= 100000.0f;
}

/* Extend native Manhattan distance checks to the other living heroes.
 * The native main-character check still runs first, including in solo.
 * Do not change the main-character handle used by AI and input scripts. */
static int oso_near_player(HIE_tdstSuperObject *actor, unsigned limit)
{
    unsigned i, active=oso_active_roster() & 15u;
    MTH3D_tdstVector *pos;
    if (!active || !limit || !actor || !actor->hGlobalMatrix) return 0;
    active &= ~(unsigned)(oso_seat() ? oso_dead() : oso_dead_mask());
#ifndef OSO_SUPPORT_TEST
    if (!oso_seat()) active &= ~oso_new_deaths;
#endif
    pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(actor));
    if (!oso_stand_valid(pos)) return 0;
    for (i=0;i<4;i++) {
        HIE_tdstSuperObject *hero;
        MTH3D_tdstVector *p;
        float x,y,z;
        if (!(active & (1u<<i))) continue;
        hero=(HIE_tdstSuperObject *)oso_player_actor(i+1);
        if (!hero || !hero->hGlobalMatrix) continue;
        p=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero));
        if (!oso_stand_valid(p)) continue;
#ifndef OSO_ENCOUNTER_FIXTURE
        /* A long moving support can put a living rider beyond its origin's
         * culling distance. Require agreement between dynamics and parent.
         * Never promote a scripted child or an obsolete platform pointer. */
        if (hero!=actor && hero->hFatherDyn==actor && actor->ulTypeOfLinkedObject==HIE_C_ulActor &&
            !HIE_fn_SO_bIsSuperimposed(hero) && HIE_fn_hGetSuperObjectObject(hero) &&
            !oso_scene_active() && !oso_scripted_entry()) {
            DNM_tdstDynamics *dyn=oso_life_dyn(hero);
            if (dyn && DNM_M_bDynamicsIsComplexSize(dyn) && DNM_M_hDynamicsGetPlatformSO(dyn)==actor)
                return 1;
        }
#endif
        x=pos->xX-p->xX; y=pos->xY-p->xY; z=pos->xZ-p->xZ;
        if ((x<0 ? -x : x)+(y<0 ? -y : y)+(z<0 ? -z : z)<(float)limit) return 1;
    }
    return 0;
}

#ifndef OSO_ENCOUNTER_FIXTURE
static unsigned oso_contact_material(DNM_tdstObstacle *contact)
{
    GMT_tdxHandleToGameMaterial material=DNM_M_hObstacleGetCollidedMaterial(contact);
    GMT_tdxHandleToCollideMaterial collision;
    if (!material || !GMT_fn_b_ulIsValid(material)) return 0;
    collision=GMT_fn_hGetCollideMaterial(material);
    if (!collision || collision==GMT_C_InvalidCollideMaterial) return 0;
    return (unsigned)GMT_fn_hGetCollideMaterialIdentifier(collision);
}

static int oso_support_hazard(DNM_tdstDynamics *dyn)
{
    DNM_tdstReport *report=DNM_M_p_stDynamicsGetReport(dyn);
    unsigned long surface;
    if (DNM_M_bDynamicsIsLockPlatform(dyn) ||
        (DNM_M_bDynamicsIsComplexSize(dyn) && DNM_M_hDynamicsGetPlatformSO(dyn)) ||
        DNM_M_bDynamicsIsCrash(dyn)) return 1;
    if (!report) return 0; /* Some grounded actors do not request a report. */
    surface=DNM_M_ulReportGetSurfaceState(report);
    if (surface & (C_WOT_ulError | C_WOT_ulWater | C_WOT_ulCeiling |
                   C_WOT_ulMobile | C_WOT_ulForceMobile)) return 1;
    /* Only inspect this step's contacts. Other report slots retain the
       preceding material, possibly from a different sector. */
    if ((surface & C_WOT_ulGround) &&
        (oso_contact_material(DNM_M_p_stReportGetGround(report)) &
         (C_xDNM_HURT_TYPE_GAME_MATERIAL | C_xDNM_WATER_TYPE_GAME_MATERIAL |
          C_xDNM_NO_COLLISION_TYPE_GAME_MATERIAL | C_xDNM_SLIDE_TYPE_GAME_MATERIAL |
          C_xDNM_REBOUND_TYPE_GAME_MATERIAL))) return 1;
    return (surface & C_WOT_ulWall) &&
           (oso_contact_material(DNM_M_p_stReportGetWall(report)) & C_xDNM_HURT_TYPE_GAME_MATERIAL);
}

/* A forced platform lock also blocks MEC_fn_vSetPlatformLink when no
 * platform handle remains. Retire both states on the same step. */
static int oso_rider_linked(DNM_tdstDynamics *dyn)
{
    return dyn && DNM_M_bDynamicsIsComplexSize(dyn) &&
           (DNM_M_hDynamicsGetPlatformSO(dyn) || DNM_M_bDynamicsIsLockPlatform(dyn));
}

/* Export only an actual object's identity for this host step. A parent
 * alone may represent scripted staging. A forced lock alone can outlast
 * the platform. Neither establishes that the hero is a passenger. */
void *oso_live_support(unsigned seat)
{
    HIE_tdstSuperObject *so;
    DNM_tdstDynamics *dyn;
    if (seat<1 || seat>4 || oso_seat() || ((unsigned)oso_dead_mask() & (1u<<(seat-1))) ||
        !(so=oso_player_actor(seat)) || !so->hFatherDyn ||
        so->hFatherDyn->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        HIE_fn_SO_bIsSuperimposed(so) || !HIE_fn_hGetSuperObjectObject(so)) return NULL;
#ifndef OSO_SUPPORT_TEST
    if (oso_new_deaths & (1u<<(seat-1))) return NULL;
#endif
    dyn=oso_life_dyn(so);
    return dyn && DNM_M_bDynamicsIsComplexSize(dyn) &&
           DNM_M_hDynamicsGetPlatformSO(dyn)==so->hFatherDyn ? so->hFatherDyn : NULL;
}

/* Character scripts do not run while dead. Release the rider only after
 * hierarchy traversal. Never move the living support or its mount. */
static int oso_release_rider(HIE_tdstSuperObject *so, DNM_tdstDynamics *dyn)
{
    int linked;
    if (!so || !dyn || !gp_stDynamicWorld || !so->hFatherDyn ||
        HIE_fn_SO_bIsSuperimposed(so)) return 0;
    linked=oso_rider_linked(dyn);
    if (so->hFatherDyn==gp_stDynamicWorld && !linked) return 1;
    if (!oso_std(so) || (so->hFatherDyn!=gp_stDynamicWorld &&
        so->hFatherDyn->ulTypeOfLinkedObject!=HIE_C_ulActor)) return 0;
    if (linked) {
        if (!MEC_fn_bIsBaseMechanic(dyn)) return 0;
        /* This also unlocks forced links and reattaches to the dynamic world. */
        MEC_fn_vFreePlatformLink(dyn,so);
    } else {
        HIE_fn_vChangeFather(so,gp_stDynamicWorld,fn_ucStandardGameGetPlatFormType(oso_std(so)));
    }
    return so->hFatherDyn==gp_stDynamicWorld &&
           (!linked || (!DNM_M_hDynamicsGetPlatformSO(dyn) && !DNM_M_bDynamicsIsLockPlatform(dyn)));
}

/* A dead rider otherwise keeps following a moving platform until respawn.
 * Require a mechanical link here. Ordinary scripted parent changes stay
 * with the scene, with the original landing check as a final safeguard. */
static int oso_detach_dead_platform(HIE_tdstSuperObject *so)
{
    DNM_tdstDynamics *dyn=so ? oso_life_dyn(so) : NULL;
    return oso_rider_linked(dyn) && oso_release_rider(so,dyn);
}
#endif

static int oso_support_sample(HIE_tdstSuperObject *so, OsoStand *stand, unsigned hp)
{
    DNM_tdstDynamics *dyn;
    if (!stand) return 0;
    stand->tick=0;
    stand->sector=NULL;
    if (!so) return 0;
    dyn = oso_life_dyn(so);
    if (!hp || !dyn || !DNM_M_bDynamicsIsOnGround(dyn) ||
        DNM_M_bDynamicsIsSlidingGround(dyn) || DNM_M_bDynamicsIsHanging(dyn) ||
        DNM_M_bDynamicsIsSwim(dyn) || DNM_M_bDynamicsIsPlatformCrash(dyn) ||
#ifndef OSO_ENCOUNTER_FIXTURE
        HIE_fn_SO_bIsSuperimposed(so) || oso_has_interaction(so) || oso_support_hazard(dyn) ||
#endif
        !so->hGlobalMatrix || !so->hLocalMatrix ||
        so->hFatherDyn != gp_stDynamicWorld || !(stand->sector = GAM_fn_hGetCurrentSector(so))) return 0;
    stand->pos = *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
    if (!oso_stand_valid(&stand->pos)) return 0;
    stand->hp = hp;
    stand->tick = oso_sim;
    return 1;
}
static OsoStand *oso_last_support(int survivor, OsoStand *now)
{
    int i, stationary = 1;
    OsoStand *newer=now;
    if (!now->sector || !now->hp || now->tick != oso_sim || !oso_stand_valid(&now->pos))
        return NULL;
    for (i = 1; i < 90 && (unsigned long)i < oso_sim; ++i) {
        OsoStand *s = &oso_stands[survivor][(oso_sim - i) % 90];
        float x, y, z, d;
        if (s->tick != oso_sim - i || s->sector != now->sector || s->hp != now->hp ||
            !oso_stand_valid(&s->pos)) break;
        x=newer->pos.xX-s->pos.xX;
        y=newer->pos.xY-s->pos.xY;
        z=newer->pos.xZ-s->pos.xZ;
        /* Discontinuous warps must not masquerade as traversed floor. */
        if (x*x+y*y+z*z>1.0f) break;
        newer=s;
        x = now->pos.xX - s->pos.xX;
        y = now->pos.xY - s->pos.xY;
        z = now->pos.xZ - s->pos.xZ;
        d = x*x+y*y;
        if (i>=3 && d >= 1.0f && d <= 4.0f && z > -0.15f && z < 0.15f) return s;
        if (stationary == i && d <= 0.0025f && z >= -0.05f && z <= 0.05f)
            ++stationary;
    }
    /* With teammate collision disabled the survivor's exact occupied point
       is preferable to a guessed offset over a ledge. Require 12 consecutive
       grounded samples in the same sector without damage or motion. */
    return stationary >= 12 ? now : NULL;
}

static int oso_return_to_support(HIE_tdstSuperObject *so, const OsoStand *target)
{
    MTH3D_tdstVector *current;
    DNM_tdstDynamics *dyn;
    float saved[3], to[3];
    if (!so || !target || !target->tick || oso_sim-target->tick>=90 ||
        !target->hp || !target->sector || !oso_stand_valid(&target->pos) ||
        !so->hGlobalMatrix || !so->hLocalMatrix ||
        !(dyn=oso_life_dyn(so)) || !GAM_fn_hGetCurrentSector(so)) return 0;
    current = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
    if (!oso_stand_valid(current)) return 0;
    saved[0] = current->xX;
    saved[1] = current->xY;
    saved[2] = current->xZ;
#ifndef OSO_ENCOUNTER_FIXTURE
#ifndef OSO_SUPPORT_TEST
    if (oso_razor_recovery_staged(so)) return 0;
#endif
    if (!oso_release_rider(so,dyn)) return 0;
#else
    if (so->hFatherDyn != gp_stDynamicWorld) return 0;
#endif
    to[0] = target->pos.xX;
    to[1] = target->pos.xY;
    to[2] = target->pos.xZ;
    /* Shared native placement refreshes dynamics, children and sector links. */
    if (!oso_view_place(so, to)) return 0;
    if (GAM_fn_hGetCurrentSector(so) == target->sector) return 1;
    (void)oso_view_place(so, saved);
    return 0;
}

/* The first safe survivor's sector may reject the actual placement. Try
 * the other independently certified supports from this tick before waiting.
 * Candidate entries are only populated for living, grounded teammates. */
static int oso_return_to_party(HIE_tdstSuperObject *so, OsoStand *const candidate[4],
                               unsigned preferred)
{
    unsigned i;
    for (i=0;i<4;i++)
        if ((preferred & (1u<<i)) && candidate[i] &&
            oso_return_to_support(so,candidate[i])) goto placed;
    for (i=0;i<4;i++)
        if (!(preferred & (1u<<i)) && candidate[i] &&
            oso_return_to_support(so,candidate[i])) goto placed;
    return 0;
placed:
#ifdef OSO_DEATH_HEALTH
    if (oso_life_log && getenv("OSO_RETURN_AUDIT") && getenv("R2_REGRESS_OUT"))
        fprintf(oso_life_log,"RETURN_SUPPORT %lu %u %lu\n",oso_sim,i+1,candidate[i]->tick);
#endif
    return 1;
}

#ifndef OSO_SUPPORT_TEST
/* Keep the checkpoint adapter's two-argument sampling interface. */
static int oso_life_floor(HIE_tdstSuperObject *so, OsoStand *stand)
{
    MS_tdxHandleToStandardGame st = oso_std(so);
#ifndef OSO_ENCOUNTER_FIXTURE
    if (oso_razor_recovery_staged(so)) return 0;
#endif
    return st && oso_support_sample(so, stand, st->ucHitPoints);
}
#if defined(RAYMAN2_REGRESS) && !defined(OSO_ENCOUNTER_FIXTURE)
/* A swimming control script, the dynamics mode, and a water collision
 * report are independent. Never read a contact left over from an older
 * report, and never infer submersion from a movement clip. */
static void oso_record_water(int seat,HIE_tdstSuperObject *so)
{
    static int detail=-1;
    DNM_tdstDynamics *dyn;
    DNM_tdstReport *report;
    int reaction,mode,contact;
    if (!oso_life_log) return;
    if (detail<0) {
        const char *value=getenv("OSO_WATER_TRACE");
        detail=value && !strcmp(value,"1");
    }
    if ((!detail && oso_sim%15) || !(dyn=oso_life_dyn(so))) return;
    report=DNM_M_p_stDynamicsGetReport(dyn);
    contact=report && (DNM_M_ulReportGetSurfaceState(report)&C_WOT_ulWater);
    mode=!!DNM_M_bDynamicsIsSwim(dyn);
    reaction=oso_reflex(so,7);
    /* Include dry ticks: a landing can have both ground and water contacts
       before the next reflex runs. Keep the sparse SWIM stream independent. */
    if (detail)
        fprintf(oso_life_log,"WATER1 %lu %d %d %d %d %d %d %d %d\n",
                oso_sim,seat,reaction,mode,contact,!!DNM_M_bDynamicsIsOnGround(dyn),
                report && (DNM_M_ulReportGetSurfaceState(report)&C_WOT_ulGround),
                oso_reflex(so,4),!!report);
    if (!(oso_sim%15) && (reaction || mode || contact))
        fprintf(oso_life_log,"SWIM %lu %d %d %d %d\n",oso_sim,seat,reaction,mode,contact);
}
#endif
#ifdef RAYMAN2_REGRESS
/* Host GameEng.c: include just below oso_life_floor. The request reader
 * calls oso_relocate before life_tick transfers oso_new_deaths to f. */
#if !defined(OSO_RELOCATE_H) && !defined(OSO_ENCOUNTER_FIXTURE)
#define OSO_RELOCATE_H

/* These read-only campaign checks are defined later in GameEng.c. */
static int oso_key_bool(AI_tdstMind *,unsigned,unsigned);
static int oso_director_host(void);
static int oso_director_map_equal(const char *,const char *);
static int oso_fr_permitted(void);
static int oso_chair_active(void);
static unsigned oso_departure_seat(void);
static int oso_pr_held(HIE_tdstSuperObject *);
static unsigned oso_campaign_live(unsigned);
static HIE_tdstSuperObject *oso_morb_hero(unsigned,unsigned);
static HIE_tdstSuperObject *oso_cp_floor_sector(MTH3D_tdstVector,MTH3D_tdstVector *);
extern unsigned oso_arrival_input_hold(void);
extern int oso_razor_party_active(void);
extern int oso_control_sequence(void);
extern int oso_water_pending(void *,void *);
extern int oso_tp_template_busy(void);
extern int oso_teensie_template_busy(void);
extern void __cdecl SCT_fn_vTestChangeSectorWithHistory(MTH3D_tdstVector *,
    MTH3D_tdstVector *,HIE_tdstSuperObject **);

/* Revalidate the actual seat, regular walking controller (I2/R4) and this
 * tick's sample. In particular a pending collider may be unconsumed damage:
 * never clear it as a side effect of a living player's request. */
static int oso_relocate_walker(unsigned i,unsigned live,HIE_tdstSuperObject *hero)
{
    OsoStand floor,*now=&oso_stands[i][oso_sim%90];
    tdstEngineObject *obj;
    DNM_tdstDynamics *dyn;
    if (!hero || hero!=oso_morb_hero(i+1,live) || hero->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        (oso_std(hero)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic)) ||
        !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        oso_key_bool(obj->h_Brain->p_stMind,115,16)!=1 ||
        oso_barrel_rule(obj->h_Brain->p_stMind->p_stIntelligence)!=2 || !oso_reflex(hero,4) ||
        (obj->h_CollSet && fn_ucCollSetGetColliderPriority(obj->h_CollSet)) ||
        !(dyn=oso_life_dyn(hero)) || !MEC_fn_bIsBaseMechanic(dyn) ||
        DNM_M_bDynamicsIsInit(dyn) || DNM_M_bDynamicsIsImposeTranslation(dyn) ||
        oso_water_pending(hero,NULL) || oso_pr_held(hero) || !oso_life_floor(hero,&floor)) return 0;
    return now->tick==oso_sim && now->hp==floor.hp && now->sector==floor.sector &&
           now->pos.xX==floor.pos.xX && now->pos.xY==floor.pos.xY && now->pos.xZ==floor.pos.xZ;
}

/* Preflight the native sector transition. A failed trial warp and warp back
 * would already have cleared speed and could run sector-entry callbacks.
 * Mirror SectInfo.c's raised probe with the requester's post-MEC matrix.
 * Neither probe ever supplies the translation used for placement. */
static int oso_relocate_sector(HIE_tdstSuperObject *hero,const OsoStand *landing)
{
    MS_tdxHandleToSectInfo info=M_GetMSHandle(hero,SectInfo);
    HIE_tdstSuperObject *sector;
    MTH3D_tdstVector x,y,up,before,after=landing->pos;
    if (!info || !(sector=info->hCurrentSector) ||
        oso_cp_floor_sector(landing->pos,NULL)!=landing->sector ||
        SECT_fn_bIsThisSectorVirtual(landing->sector)) return 0;
    POS_fn_vGetRotationMatrix(DNM_M_p_stDynamicsGetCurrentMatrix(oso_life_dyn(hero)),&x,&y,&up);
    MTH3D_M_vMulScalarVector(&up,MTH_C_Inv5,&up);
    MTH3D_M_vAddVector(&before,&info->stPreviousPosition,&up);
    MTH3D_M_vAddVector(&after,&after,&up);
    if (!oso_stand_valid(&after)) return 0;
    SCT_fn_vTestChangeSectorWithHistory(&before,&after,&sector);
    return sector==landing->sector;
}

static int oso_relocate(unsigned requester,unsigned target,HIE_tdstSuperObject **heroes,
                        OsoStand **candidate)
{
    unsigned live,from,k;
    HIE_tdstSuperObject *hero;
    OsoStand *here;
    /* clock_paused already includes all shared rides, bonus, menu, freeze
     * and scripted entry. Leave the entire candidate batch to life if a
     * death or recovery could consume f.safe_neighbor on this same tick. */
    if (!requester || requester>4 || target>4 || target==requester || !heroes || !candidate ||
        !oso_sim || oso_seat() || !oso_director_host() || !gp_stDynamicWorld ||
        !gp_stDynamicWorld->hGlobalMatrix || g_stEngineStructure.g_hNextMainActor ||
        g_stEngineStructure.xDemoMode || oso_life.clock_paused || oso_life.token ||
        oso_life.encounter!=OSO_FREE_PLAY || oso_life.pending!=OSO_CONTINUE ||
        oso_life.dead || oso_new_deaths || oso_life.recovery.id || oso_reconnecting() ||
        oso_party_paused() || oso_scene_active() || oso_control_sequence() ||
        !oso_fr_permitted() || oso_arrival_input_hold() || oso_chair_active() ||
        oso_departure_seat() || oso_razor_party_active() ||
        oso_tp_template_busy() || oso_teensie_template_busy()) return 0;
    /* Seat_10 keeps guest mechanics staged through the chair's unlink
     * and crash phases, even when there is no longer a driver seat. */
    if (oso_director_map_equal(g_stEngineStructure.szLevelName,"Seat_10") &&
        (!g_stEngineStructure.g_hMainActor || !oso_reflex(g_stEngineStructure.g_hMainActor,4)))
        return 0;
    from=requester-1;
    live=oso_campaign_live(1) & ~oso_fresh_clones();
    hero=heroes[from];
    if (live!=oso_life.roster || !(live&(1u<<from)) ||
        !oso_relocate_walker(from,live,hero)) return 0;
    here=&oso_stands[from][oso_sim%90];

    /* Explicit teleport has exactly one possible provider. Stuck tries
     * other seats first, then the requester's own continuous 90-tick path.
     * oso_last_support can also return the occupied point after 12 still
     * frames: reject that no-op, including a teammate sharing our spot. */
    for (k=0;k<(target ? 1u : 5u);++k) {
        unsigned i=target ? target-1 : k==4 ? from : k;
        OsoStand *to=candidate[i],*now=&oso_stands[i][oso_sim%90];
        float dx,dy,dz;
        if ((i==from && k!=4) || !(live&(1u<<i)) || !to ||
            (i!=from && (!oso_relocate_walker(i,live,heroes[i]) ||
                         oso_life_dyn(heroes[i])==oso_life_dyn(hero))) ||
            to!=oso_last_support(i,now) || !oso_guardian_landing_clear(to)) continue;
        dx=here->pos.xX-to->pos.xX;
        dy=here->pos.xY-to->pos.xY;
        dz=here->pos.xZ-to->pos.xZ;
        if (dx*dx+dy*dy+dz*dz<=0.0025f || !oso_relocate_sector(hero,to)) continue;
        /* World parent, no platform handle/lock and no interaction were
         * proved by life_floor. Thus release_rider takes its no-op branch.
         * view_place uses MEC_vInitTranslation to clear translation history,
         * previous speed, additive translation and inertia. */
        if (!oso_return_to_support(hero,to)) return 0;
        oso_discard_old_contacts(hero,oso_life_dyn(hero));
        memset(oso_stands[from],0,sizeof oso_stands[from]);
        candidate[from]=NULL;
        return 1;
    }
    return 0;
}
#endif

#endif
#if defined(RAYMAN2_REGRESS) && !defined(OSO_ENCOUNTER_FIXTURE)
static int oso_fr_snapshot(unsigned long generations[4]);
static unsigned long oso_cp_publish_key(void);
static FILE *oso_cp_file(const char *name,const char *mode);

/* Five canonical unsigned fields from the relay's per-seat mailbox.
 * The name, not a command argument, identifies the player to move. */
static int oso_rescue_decode(FILE *f,unsigned long fields[5])
{
    int c;
    for (unsigned i=0;i<5;i++) {
        unsigned long value=0,digits=0;
        while ((c=fgetc(f))>='0' && c<='9') {
            unsigned d=(unsigned)(c-'0');
            if ((digits && !value) || ++digits>10 || value>(UINT32_MAX-d)/10u) return 0;
            value=value*10u+d;
        }
        if (!digits || c!=(i==4 ? '\n' : ' ')) return 0;
        fields[i]=value;
    }
    return fgetc(f)==EOF && !ferror(f);
}

static void oso_manual_move(HIE_tdstSuperObject **heroes,OsoStand **candidate)
{
    static unsigned long processed[4],next[4];
    unsigned long v[5],gen[4],now=oso_cp_publish_key();
    const char *base;
    unsigned i=now%4,success=0;
    char name[]="rescue1.txt",ack[]="rescued1.txt";
    FILE *f;
    if (!now || !(oso_life.roster&(1u<<i))) return;
    name[6]=ack[7]=(char)('1'+i);
    f=oso_cp_file(name,"rb");
    if (!f) return;
    int valid=oso_rescue_decode(f,v);
    if (fclose(f) || !valid || !v[0] || v[1]<v[0] || v[1]>=now ||
        now-v[1]>32 || v[1]<=processed[i] || !v[2] || v[3]>4 ||
        v[3]==i+1 || (!v[3])!=(!v[4])) return;
    base=getenv("OSO_TICK_BASE");
    if (v[0]!=1+(base ? strtoul(base,NULL,10) : 0)) return;
    processed[i]=v[1];
    if (now>=next[i] && oso_fr_snapshot(gen) && gen[i]==v[2] &&
        (!v[3] || gen[v[3]-1]==v[4])) {
        next[i]=now+60;
        success=oso_relocate(i+1,(unsigned)v[3],heroes,candidate);
    }
    f=oso_cp_file(ack,"wb");
    if (f) {
        const char *extended=getenv("OSO_RESCUE_PLACEMENT");
        if (success && extended && !strcmp(extended,"1"))
            fprintf(f,"%lu %lu %lu 1 %lu\n",v[0],v[1],v[2],now);
        else
            fprintf(f,"%lu %lu %lu %u\n",v[0],v[1],v[2],success);
        fclose(f);
    }
}
#endif

static void oso_life_tick(void)
{
    HIE_tdstSuperObject *heroes[4];
    OsoLifeFrame f = {0};
    OsoCheckpoint cp = {0};
    OsoStand *candidate[4] = {NULL};
    OsoDecision d;
    int i;
    if (!oso_life_enabled() || oso_seat()) return;
    oso_life.roster = oso_active_roster() & 15u;
    if (!oso_life.roster) return;
    for (i = 0; i < 4; ++i) {
        heroes[i] = (HIE_tdstSuperObject *)oso_player_actor(i + 1);
        if (!(oso_life.roster & (1u << i)) || !heroes[i])
            memset(oso_stands[i], 0, sizeof oso_stands[i]);
    }
    ++oso_sim;
    if (oso_sim == 1 && !oso_life_log) {
        const char *log = getenv("OSO_LIFE_LOG");
        if (log && *log) oso_life_log = fopen(log,"ab");
    }
#ifdef RAYMAN2_REGRESS
    if (getenv("R2_REGRESS_OUT") && (oso_sim == 120 || oso_sim == 300)) {
        const char *test = getenv("OSO_TEST_DEATH"), *wipe = getenv("OSO_TEST_WIPE");
        if (test && (!strcmp(test,"1") || !strcmp(test,"2")) &&
            (oso_sim == 120 || (wipe && !strcmp(wipe,"1")))) {
            int idx = (test[0] - '1') ^ (oso_sim == 300);
            if (heroes[idx]) oso_life_notify(heroes[idx]);
        }
    }
#endif
    {
        int pause = GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
                    oso_scene_active() || oso_scripted_entry();
#ifndef OSO_ENCOUNTER_FIXTURE
        if (oso_shell_active() || oso_ski_active() || oso_mine_active() ||
            oso_razor_recovery_active() || oso_bonus_shared_runner()) pause=1;
#endif
        if (pause != oso_life.clock_paused) {
            /* Never respawn onto a pre-scene or scripted movement sample. */
            memset(oso_stands, 0, sizeof oso_stands);
            if (oso_life_log)
                fprintf(oso_life_log, "PAUSE %lu %d %lu\n", oso_sim, pause, oso_life.token);
        }
        oso_life.clock_paused = pause;
        f.gates_known = !pause;
    }
    for (i = 0; i < 4; ++i) {
        MS_tdxHandleToStandardGame st;
        OsoStand *now = &oso_stands[i][oso_sim % 90];
        unsigned bit = 1u << i;
        if (!(oso_life.roster & bit) || !heroes[i]) continue;
        st = oso_std(heroes[i]);
        if (!st) continue;
        f.present |= bit;
        if ((oso_life.dead | oso_new_deaths) & bit) {
#ifdef OSO_DEATH_HEALTH
            if (!i) oso_survivor_zero(heroes[i]);
            oso_death_zero(i,heroes[i]);
            if ((oso_new_deaths & bit) && !(oso_life.dead & bit)) oso_return_sample("RAW",i,st);
#endif
            fn_vStandardGameSetHitPoints(st,0);
#ifndef OSO_ENCOUNTER_FIXTURE
            if (f.gates_known && !oso_life.token && oso_detach_dead_platform(heroes[i]) &&
                oso_life_log)
                fprintf(oso_life_log,"DETACH %lu %d\n",oso_sim,i+1);
#endif
            continue;
        }
        if (oso_returns[i].owner && st->ucHitPoints)
            oso_returns[i].hp=st->ucHitPoints;
#if defined(RAYMAN2_REGRESS) && !defined(OSO_ENCOUNTER_FIXTURE)
        oso_record_water(i+1,heroes[i]);
#endif
        /* A lethal capture can keep positive HP and a ground report
           until PlayerIsDead. It cannot provide a landing in the interim. */
        if (f.gates_known && !oso_life.token && (st->ucMiscFlags & GAM_C_Active) &&
            !(st->ucMiscFlags & GAM_C_DesactivateAtAll) && !oso_hero_terminal(heroes[i]) &&
            oso_support_sample(heroes[i], now, st->ucHitPoints)) {
            f.grounded |= bit;
            candidate[i] = oso_last_support(i, now);
            if (candidate[i] && oso_life.dead && !oso_guardian_landing_clear(candidate[i]))
                candidate[i]=NULL;
            if (candidate[i]) f.safe_neighbor |= bit;
        }
    }
#ifndef OSO_ENCOUNTER_FIXTURE
    {
        extern unsigned oso_razor_recovery_loss_present(void);
        f.present |= oso_new_deaths & oso_razor_recovery_loss_present();
    }
#endif
#if defined(RAYMAN2_REGRESS) && !defined(OSO_ENCOUNTER_FIXTURE)
    oso_manual_move(heroes,candidate);
#endif
    f.deaths = oso_new_deaths;
    oso_new_deaths &= oso_life.roster & ~f.present;
    d = oso_life_step(&oso_life, f, cp);
    if (d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR) {
        int idx = d.dead == 1u ? 0 : d.dead == 2u ? 1 : d.dead == 4u ? 2 : 3;
        HIE_tdstSuperObject *so = heroes[idx];
        MS_tdxHandleToStandardGame st = oso_std(so);
        int ok = st && st->ucHitPointsMax;
#ifndef OSO_ENCOUNTER_FIXTURE
        if (ok) ok=oso_recover_hero(idx,so,st,0);
#endif
        if (ok) ok=oso_return_to_party(so,candidate,d.follow);
#ifndef OSO_ENCOUNTER_FIXTURE
        if (ok) ok=oso_recover_hero(idx,so,st,1);
        if (ok) {
            oso_discard_old_contacts(so,oso_life_dyn(so));
            oso_actor_recovered((unsigned)idx+1u,so);
        }
#endif
        if (ok) {
#ifdef OSO_DEATH_HEALTH
            if (!oso_death_respawn(idx,so,d))
#endif
            {
                fn_vStandardGameSetHitPoints(st, st->ucHitPointsMax);
                oso_returns[idx].hp=st->ucHitPointsMax;
#ifdef OSO_DEATH_HEALTH
                oso_return_sample("FALLBACK",idx,st);
#endif
            }
#ifdef OSO_DEATH_HEALTH
            else oso_return_sample("VERIFIED",idx,st);
#endif
            memset(oso_stands[idx], 0, sizeof oso_stands[idx]);
        }
        if (oso_life_commit(&oso_life, d, ok, OSO_FREE_PLAY, 0) && ok) {
#ifndef OSO_ENCOUNTER_FIXTURE
            extern void oso_razor_death_return(unsigned,void *);
            oso_razor_death_return((unsigned)idx,so);
#endif
        }
    }
    if (oso_life_log && (oso_sim % 60 == 0 || f.deaths || d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR)) {
        fprintf(oso_life_log,"LIFE %lu %d %u %u %u %d\n",oso_sim,oso_dead_mask(),oso_seconds_left(),
            f.grounded,f.safe_neighbor,(int)d.action);
        fflush(oso_life_log);
    }
}
#endif /* OSO_SUPPORT_TEST */
#endif
