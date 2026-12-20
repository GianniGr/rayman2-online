/* GameEng.c: include after oso_entities.h and before oso_combat.h.
 * - First line of oso_combat_react: if (oso_shell_proxy_guard(so)) return;
 * - Call oso_shell_proxy_suppress_promotion() before consuming g_hNextMainActor.
 * - Exclude guarded actors from generic guest WORLD writes. Apply the paired
 *   VEHICLE after WORLD, before placing heroes and submitting keys. Pass NULL
 *   on a missing companion. Reset before hierarchy teardown.
 * - In oso_axis_owner gate on oso_shell_proxy_axis(&owner.vehicle) and compare
 *   that uint32_t in oso_same_axis_owner (including deferred submissions).
 * - For a placed camera target borrow subject(target) via oso_camera_follow
 *   for that pass only. Use rider(seat) to exclude preview/interpolation.
 * - OR oso_shell_proxy_hide(actor) into the renderer's scene visibility test.
 *   Bracket the viewport send with draw_begin/draw_end for hidden mounts.
 * No player handle, AI, attachment, HP, death or progression is synthesized. */
#ifndef OSO_SHELL_PROXY_H
#define OSO_SHELL_PROXY_H
#ifndef OSO_VEHICLE_H
#include "oso_vehicle.h"
#endif

/* Defined later in oso_view.h. Keep the existing event-free clip checks. */
static void oso_view_refresh(HIE_tdstSuperObject *actor);
static void oso_view_pose(HIE_tdstSuperObject *actor,unsigned yaw,unsigned anim);

typedef struct {
    const OsoShellProfile *profile;
    unsigned long epoch,tick;
    unsigned valid,local,id,phase,pilot,members;
    uint32_t owner;
    uint64_t lease[4];
    HIE_tdstSuperObject *world,*shell,*sector_root,*sector;
} OsoShellProxy;
static OsoShellProxy oso_shell_proxy;

static void oso_shell_proxy_reset(void)
{
    oso_shell_proxy=(OsoShellProxy){0};
}

/* This gate must work on step one, before ACTIVE, WORLD or a pilot exists.
 * A transfer can already have changed oso_level() while the engine is still
 * stepping the old map. Only the native map identifies those objects. */
static const OsoShellProfile *oso_shell_proxy_map(void)
{
    int local=oso_seat();
    /* Poll can clear the seat before NextMain is consumed on the old map. */
    if (local<0 || local>4 || (!local && !oso_reconnecting()) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return NULL;
    return oso_shell_profile(g_stEngineStructure.szLevelName);
}

static int oso_shell_proxy_match(MS_tdxHandleToStandardGame st,const OsoShellProfile *p)
{
    return p && st && !(st->ucMiscFlags&GAM_C_Always) &&
           st->otObjectPersonalType==p->id-1 && st->otObjectFamilyType==p->family &&
           st->otObjectModelType==p->model;
}

static int oso_shell_proxy_guard(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && oso_shell_proxy_match(st,oso_shell_proxy_map());
}

static void oso_shell_proxy_suppress_promotion(void)
{
    if (oso_shell_proxy_guard(g_stEngineStructure.g_hNextMainActor))
        g_stEngineStructure.g_hNextMainActor=NULL;
}

/* Resolve from this hierarchy every application, never by a packet address
 * or a family search. Do not select one of two ambiguous fixed instances. */
static HIE_tdstSuperObject *oso_shell_proxy_find(const OsoShellProfile *p)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    HIE_tdstSuperObject *so,*found=NULL;
    const char *name=fn_szFindPersonalTypeNameOfPersonalType(p->id-1);
    if (!name || strcmp(name,p->personal)) return NULL;
    for (int i=0;i<2;i++) if (roots[i]) {
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            if (!oso_shell_proxy_match(oso_std(so),p)) continue;
            if (found || so->hFatherDyn!=roots[i]) return NULL;
            found=so;
        }
    }
    return found;
}

static int oso_shell_proxy_context(const OsoShellProxy *s)
{
    MS_tdxHandleToStandardGame hero;
    return s->valid && s->epoch && s->epoch==oso_snapshot_epoch() && s->tick &&
        s->tick==oso_snapshot_tick() && s->world && s->world==gp_stDynamicWorld &&
        s->profile && s->profile==oso_shell_proxy_map() && s->local==(unsigned)oso_seat() &&
        oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
        !oso_reconnecting() && (oso_roster()&(1u<<(s->local-1))) &&
        s->lease[s->local-1] && s->lease[s->local-1]==oso_actor_generation(s->local) &&
        GAM_g_hMainCharacterSO==oso_player_actor(s->local) &&
        (hero=oso_std(GAM_g_hMainCharacterSO)) && !hero->otObjectPersonalType &&
        !hero->otObjectFamilyType && !hero->otObjectModelType && !(hero->ucMiscFlags&GAM_C_Always);
}

static int oso_shell_proxy_live(const OsoShellProxy *s,unsigned seat)
{
    return seat>=1 && seat<=4 && (s->members & oso_roster() & ~(unsigned)oso_dead() &
        (1u<<(seat-1))) && s->lease[seat-1] &&
        s->lease[seat-1]==oso_actor_generation(seat) && oso_player_actor(seat);
}

static int oso_shell_proxy_ready(const OsoShellProxy *s)
{
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleToSectInfo info;
    return s->sector_root==SECT_hFatherSector && s->shell && s->shell->hFatherDyn==s->world &&
        s->shell->hGlobalMatrix && s->shell->hLocalMatrix && !HIE_fn_SO_bIsSuperimposed(s->shell) &&
        oso_shell_proxy_match((st=oso_std(s->shell)),s->profile) &&
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))==GAM_C_Active &&
        (info=M_GetMSHandle(s->shell,SectInfo)) &&
        fn_h_SectInfoGetCurrentSector(info)==s->sector;
}

static int oso_shell_proxy_place(OsoShellProxy *s,const OsoVehicleFrame *f)
{
    HIE_tdstSuperObject *so=oso_shell_proxy_find(s->profile);
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    POS_tdstCompletePosition *m;
    MTH3D_tdstVector to,axes[3];
    DNM_tdstDynamics *dyn;
    double v[9];
    if (!st || f->id!=s->id || f->family!=(unsigned)st->otObjectFamilyType ||
        f->model!=(unsigned)st->otObjectModelType || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !so->hGlobalMatrix || !so->hLocalMatrix || !gp_stDynamicWorld->hGlobalMatrix ||
        HIE_fn_SO_bIsSuperimposed(so) || !SECT_hFatherSector ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || M_GetSuperObject(obj)!=so ||
        !obj->h_SectInfo || !obj->h_3dData || !oso_rotation_unpack(v,f->axes)) return 0;
    for (int i=0;i<4;i++) if (so==oso_player_actor(i+1)) return 0;
    for (int i=0;i<3;i++) {
        if (!oso_coord(f->xyz[i]) || f->axes[i]<-32767 || f->axes[i+3]<-32767) return 0;
        axes[i].xX=(float)v[3*i];
        axes[i].xY=(float)v[3*i+1];
        axes[i].xZ=(float)v[3*i+2];
    }
    to.xX=f->xyz[0]; to.xY=f->xyz[1]; to.xZ=f->xyz[2];
    s->sector_root=SECT_hFatherSector;
    s->sector=SECT_fn_hResearchInWhatSectorIAm(s->sector_root,&to);
    if (!s->sector) return 0;
    /* A late join can be many sectors from the shell's spawn. Wake only a
     * dormant, activable fixed object; never resurrect a killed actor. */
    if (so->hFatherDyn==gp_stInactiveDynamicWorld) {
        if ((st->ucMiscFlags&(GAM_C_Activable|GAM_C_Active))!=GAM_C_Activable ||
            !fn_p_st3dDataGetCurrentFrame(obj->h_3dData)) return 0;
        fn_vForceActiveAnObject(obj);
    }
    if (so->hFatherDyn!=s->world || !(st->ucMiscFlags&GAM_C_Active) ||
        !(m=HIE_fn_hGetSuperObjectGlobalMatrix(so))) return 0;
    /* Relink directly, without running a main-character sector transition.
     * Do not publish a camera pose if native sector assignment failed. */
    if (fn_h_SectInfoGetCurrentSector(obj->h_SectInfo)!=s->sector)
        fn_vSectInfoInitForSingleCharacter(so,&to);
    s->shell=so;
    if (!oso_shell_proxy_ready(s)) return 0;
    POS_fn_vSetTranslationVector(m,&to);
    POS_fn_vSetRotationMatrix(m,axes,axes+1,axes+2);
    HIE_fn_vValidateGlobalMatrix(so);
    HIE_fn_vComputeNewRelativeMatrix(so);
    oso_view_refresh(so);
    dyn=obj->h_Dynam ? fn_p_stDynamGetDynamics(obj->h_Dynam) : NULL;
    if (dyn && !DNM_M_bDynamicsIsInit(dyn) && MEC_fn_bIsBaseMechanic(dyn)) {
        MEC_fn_vImposeActorMatrix(so);
        DNM_M_vDynamicsSetComputeInvertMatrix(dyn,1);
    }
    return 1;
}

/* f is P21's committed companion. epoch belongs to that pair; pilot_owner
 * is its ACTIVE-verified host identity, never the rotating socket generation
 * or the guest's actor lease. A missing row is not phase zero. */
static int oso_shell_proxy_apply(const OsoVehicleFrame *f,unsigned long epoch,uint32_t pilot_owner)
{
    OsoShellProxy old=oso_shell_proxy,s={0};
    int repeat;
    /* Retain the accepted stamp across bad/missing repeats. A second draw of
     * a packet cannot transfer its pilot to a replacement in the same slot. */
    oso_shell_proxy.valid=0;
    if (!f || !(s.profile=oso_shell_proxy_map()) || f->phase>3 || f->pilot>4 ||
        f->passengers>15 || f->hp>f->maxhp || f->maxhp>255) return 0;
    s.id=s.profile->id;
    s.valid=1;
    s.world=gp_stDynamicWorld;
    s.local=(unsigned)oso_seat();
    s.tick=f->tick;
    s.epoch=epoch;
    s.phase=f->phase;
    s.pilot=f->pilot;
    s.owner=f->owner;
    s.members=oso_vehicle_members(f);
    for (unsigned i=0;i<4;i++) s.lease[i]=oso_actor_generation(i+1);
    if (!oso_shell_proxy_context(&s)) return 0;
    if (s.pilot) {
        if (s.phase<2 || !s.owner || s.owner!=pilot_owner ||
            (f->passengers&(1u<<(s.pilot-1))) || !oso_shell_proxy_live(&s,s.pilot)) return 0;
    } else if (s.owner || s.members || s.phase==2) return 0;
    if ((s.phase==2 && !f->hp) || (!s.phase && (f->id || f->family || f->model))) return 0;
    repeat=old.epoch==epoch && old.tick==s.tick;
    if (repeat && (old.world!=s.world || old.profile!=s.profile ||
        old.local!=s.local || old.phase!=s.phase || old.pilot!=s.pilot ||
        old.owner!=s.owner || old.members!=s.members ||
        memcmp(old.lease,s.lease,sizeof s.lease))) return 0;
    if (s.phase) {
        if (!oso_shell_proxy_place(&s,f)) return 0;
        if (f->animation && (!repeat || old.shell!=s.shell))
            oso_view_pose(s.shell,0,f->animation);
    }
    oso_shell_proxy=s;
    return 1;
}

static int oso_shell_proxy_rider(unsigned seat)
{
    OsoShellProxy *s=&oso_shell_proxy;
    return s->phase==2 && oso_shell_proxy_context(s) && !oso_scene_active() &&
        !oso_team_wipe() && oso_shell_proxy_live(s,s->pilot) &&
        oso_shell_proxy_live(s,seat) && oso_shell_proxy_ready(s);
}

/* A spectator may watch an actual passenger. That does not grant input. */
static HIE_tdstSuperObject *oso_shell_proxy_subject(unsigned target)
{
    return oso_shell_proxy_rider(target) && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
        !oso_party_paused() && !oso_encounter_held() ? oso_shell_proxy.shell : NULL;
}

static int oso_shell_proxy_axis(uint32_t *vehicle)
{
    OsoShellProxy *s=&oso_shell_proxy;
    *vehicle=0;
    if (!oso_shell_proxy_map()) return 1;
    if (!oso_shell_proxy_context(s) || oso_link_stalled()) return 0;
    if (s->phase<2) return 1;
    if (s->pilot!=s->local || !oso_shell_proxy_subject(s->local)) return 0;
    *vehicle=s->owner;
    return 1;
}

/* The guest never ran the mount script that can reveal its shell. Borrow
 * only the hidden flag during the synchronous viewport send, including its
 * mirrors. Pass the return value straight to draw_end before another step. */
static HIE_tdstSuperObject *oso_shell_proxy_draw_begin(void)
{
    HIE_tdstSuperObject *so=oso_shell_proxy.shell;
    if (!oso_shell_proxy_rider(oso_shell_proxy.pilot) ||
        !(so->ulFlags&HIE_C_Flag_ulHidden)) return NULL;
    so->ulFlags&=~HIE_C_Flag_ulHidden;
    return so;
}

static void oso_shell_proxy_draw_end(HIE_tdstSuperObject *borrowed)
{
    if (borrowed) borrowed->ulFlags|=HIE_C_Flag_ulHidden;
}

/* Rendering only. Keep the original heroes in their slots even when the
 * shell represents them on screen. Never persist a hidden bit on a hero. */
int oso_shell_proxy_hide(void *actor)
{
    OsoShellProxy *s=&oso_shell_proxy;
    if (!actor) return 0;
    if (oso_shell_proxy_guard(actor))
        return actor!=s->shell || !oso_shell_proxy_context(s) || !oso_shell_proxy_ready(s);
    if (s->phase==2) for (unsigned i=1;i<=4;i++)
        if (actor==oso_player_actor(i)) return oso_shell_proxy_rider(i);
    return 0;
}
#endif
