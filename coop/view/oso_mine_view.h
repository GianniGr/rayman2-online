/* GameEng.c, after oso_entities.h. The guest keeps its fixed Ray as main.
 * Only the camera pass may borrow the installed ship as a subject. */
#ifndef OSO_MINE_VIEW_H
#define OSO_MINE_VIEW_H
#ifndef OSO_VEHICLE_H
#include "oso_vehicle.h"
#endif

static void oso_view_refresh(HIE_tdstSuperObject *actor);
static void oso_view_pose(HIE_tdstSuperObject *actor,unsigned yaw,unsigned anim);

typedef struct {
    OsoVehicleFrame frame;
    unsigned long epoch;
    unsigned local,members,valid;
    uint64_t lease[4];
    HIE_tdstSuperObject *adult[4],*world,*root,*ship,*sector;
} OsoMineView;
static OsoMineView oso_mine_view;

static void oso_mine_view_reset(void)
{
    oso_mine_view=(OsoMineView){0};
}

/* The native map can still be stepping before the first pair and after
 * LEVEL has advanced. Guard only MIC_NefVolee, never Rodeo's #19. */
static unsigned oso_mine_view_map(void)
{
    int seat=oso_seat();
    /* Poll can clear the seat before NextMain is consumed on the old map. */
    return ((seat>=1 && seat<=4) || (!seat && oso_reconnecting())) &&
           g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           !_stricmp(g_stEngineStructure.szLevelName,"Mine_10") ? 19u : 0u;
}

static int oso_mine_view_guard(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && st->otObjectPersonalType==18 && st->otObjectFamilyType==14 &&
           st->otObjectModelType==18 && st->h_SuperObject==so &&
           !(st->ucMiscFlags&GAM_C_Always) && oso_mine_view_map();
}

static void oso_mine_view_suppress_promotion(void)
{
    if (oso_mine_view_guard(g_stEngineStructure.g_hNextMainActor))
        g_stEngineStructure.g_hNextMainActor=NULL;
}

/* Compare fields, not structure padding. The committed companion can be
 * revoked between passes without the snapshot tick changing. */
static int oso_mine_view_same(const OsoVehicleFrame *a,const OsoVehicleFrame *b)
{
    return b && a->tick==b->tick && a->id==b->id && a->family==b->family &&
        a->model==b->model && a->phase==b->phase && a->pilot==b->pilot &&
        a->owner==b->owner && a->passengers==b->passengers &&
        a->animation==b->animation && a->hp==b->hp && a->maxhp==b->maxhp &&
        !memcmp(a->axes,b->axes,sizeof a->axes) && !memcmp(a->xyz,b->xyz,sizeof a->xyz);
}

/* A dead local spectator still needs a current hero and lease. Only live
 * staged seats may supply a camera target. Check EXTRA for seats 3 and 4. */
static int oso_mine_view_context(const OsoMineView *s)
{
    unsigned required;
    if (!s->valid || !s->epoch || s->epoch!=oso_snapshot_epoch() ||
        !s->frame.tick || s->frame.tick!=oso_snapshot_tick() ||
        !s->world || s->world!=gp_stDynamicWorld || s->root!=SECT_hFatherSector ||
        !oso_mine_view_map() || s->local!=(unsigned)oso_seat() ||
        !oso_level() || _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        oso_reconnecting() || oso_scene_active() || oso_team_wipe() ||
        g_stEngineStructure.g_hNextMainActor || !oso_world_line() ||
        !oso_mine_view_same(&s->frame,oso_vehicle_frame(s->frame.tick)) ||
        (s->members & oso_dead()) || GAM_g_hMainCharacterSO!=s->adult[s->local-1]) return 0;
    required=s->members | (1u<<(s->local-1));
    if (required & ~oso_roster()) return 0;
    for (unsigned i=0;i<4;i++) if (required&(1u<<i)) {
        HIE_tdstSuperObject *actor=s->adult[i];
        MS_tdxHandleToStandardGame st;
        float point[3];
        if (!s->lease[i] || s->lease[i]!=oso_actor_generation(i+1) ||
            !actor || actor!=oso_player_actor(i+1) || !oso_position(i+1,point) ||
            !(st=oso_std(actor)) || st->h_SuperObject!=actor ||
            st->otObjectFamilyType || st->otObjectModelType) return 0;
        if (i+1==s->local && (st->otObjectPersonalType || (st->ucMiscFlags&GAM_C_Always)))
            return 0;
        for (unsigned j=0;j<i;j++) if ((required&(1u<<j)) && s->adult[j]==actor) return 0;
    }
    return 1;
}

/* Host WORLD excludes main. A simultaneous #19 row would give the
 * installed ship two sources of truth. It is legal before boarding. */
static int oso_mine_view_world(const OsoVehicleFrame *f)
{
    static OsoEntity entries[OSO_ENTITY_CAP];
    long hp[2],n,partial;
    unsigned long tick;
    if (!oso_decode_world(oso_world_line(),entries,hp,&tick,&n,&partial) || tick!=f->tick)
        return 0;
    if (f->phase) for (long i=0;i<n;i++) if (entries[i].id==19) return 0;
    return 1;
}

static int oso_mine_view_ready(const OsoMineView *s)
{
    HIE_tdstSuperObject *so=s->ship;
    tdstEngineObject *obj;
    if (!so || so->hFatherDyn!=s->world || !oso_mine_view_guard(so) ||
        !so->hGlobalMatrix || !so->hLocalMatrix || HIE_fn_SO_bIsSuperimposed(so) ||
        (oso_std(so)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active)
        return 0;
    obj=HIE_fn_hGetSuperObjectObject(so);
    return obj && obj->h_3dData && obj->h_SectInfo &&
           fn_h_SectInfoGetCurrentSector(obj->h_SectInfo)==s->sector;
}

/* Resolve a unique fixed instance in this visit before any activation.
 * Never follow a script pointer, resurrect a killed actor or move a seat. */
static HIE_tdstSuperObject *oso_mine_view_find(const OsoMineView *s)
{
    HIE_tdstSuperObject *roots[2]={s->world,gp_stInactiveDynamicWorld},*ship=NULL;
    for (int r=0;r<2;r++) if (roots[r]) {
        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType!=18 || (st->ucMiscFlags&GAM_C_Always)) continue;
            if (ship || so->hFatherDyn!=roots[r] || !oso_mine_view_guard(so) ||
                (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
                (r ? (st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable))!=GAM_C_Activable :
                     !(st->ucMiscFlags&GAM_C_Active))) return NULL;
            for (int i=0;i<4;i++) if (so==s->adult[i]) return NULL;
            ship=so;
        }
    }
    return ship;
}

static int oso_mine_view_place(OsoMineView *s)
{
    HIE_tdstSuperObject *so=s->ship;
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    POS_tdstCompletePosition *m;
    DNM_tdstDynamics *dyn;
    MTH3D_tdstVector to,axes[3];
    const OsoVehicleFrame *f=&s->frame;
    double v[9];
    if (!s->root || !s->world->hGlobalMatrix || !so->hGlobalMatrix || !so->hLocalMatrix ||
        HIE_fn_SO_bIsSuperimposed(so) || !obj || !obj->h_SectInfo || !obj->h_3dData ||
        !oso_rotation_unpack(v,f->axes)) return 0;
    for (int i=0;i<3;i++) {
        if (!oso_coord(f->xyz[i]) || f->axes[i]<-32767 || f->axes[i+3]<-32767) return 0;
        axes[i].xX=(float)v[3*i];
        axes[i].xY=(float)v[3*i+1];
        axes[i].xZ=(float)v[3*i+2];
    }
    to.xX=f->xyz[0]; to.xY=f->xyz[1]; to.xZ=f->xyz[2];
    s->sector=SECT_fn_hResearchInWhatSectorIAm(s->root,&to);
    if (!s->sector) return 0;
    if (so->hFatherDyn==gp_stInactiveDynamicWorld) fn_vForceActiveAnObject(obj);
    if (so->hFatherDyn!=s->world || !oso_mine_view_guard(so) ||
        !(oso_std(so)->ucMiscFlags&GAM_C_Active)) return 0;
    if (fn_h_SectInfoGetCurrentSector(obj->h_SectInfo)!=s->sector)
        fn_vSectInfoInitForSingleCharacter(so,&to);
    if (!oso_mine_view_ready(s)) return 0;
    m=HIE_fn_hGetSuperObjectGlobalMatrix(so);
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

static int oso_mine_view_apply(void)
{
    OsoMineView s={0},*old=&oso_mine_view;
    unsigned long tick=oso_snapshot_tick();
    const OsoVehicleFrame *f;
    int repeat;
    old->valid=0; /* keep the accepted stamp even across a missing repeat */
    if (!oso_mine_view_map() || !tick || !(f=oso_vehicle_frame(tick)) || f->tick!=tick)
        return 0;
    if (!f->phase) {
        OsoVehicleFrame release={0};
        release.tick=tick;
        if (!oso_mine_view_same(&release,f)) return 0;
    } else {
        if (f->phase!=2 || f->id!=19 || f->family!=14 || f->model!=18 ||
            f->maxhp!=60 || f->hp>60 || !f->owner || !f->pilot || f->pilot>4 ||
            f->passengers>15 || (f->passengers&(1u<<(f->pilot-1)))) return 0;
        s.members=oso_vehicle_members(f);
    }
    s.frame=*f;
    s.valid=1;
    s.epoch=oso_snapshot_epoch();
    s.local=(unsigned)oso_seat();
    s.world=gp_stDynamicWorld;
    s.root=SECT_hFatherSector;
    for (int i=0;i<4;i++) {
        s.lease[i]=oso_actor_generation(i+1);
        s.adult[i]=oso_player_actor(i+1);
    }
    if (!oso_mine_view_context(&s) || !oso_mine_view_world(f)) return 0;
    if (s.epoch==old->epoch && tick<old->frame.tick) return 0;
    repeat=s.epoch==old->epoch && tick==old->frame.tick;
    if (repeat && (s.world!=old->world || s.root!=old->root || s.local!=old->local ||
        !oso_mine_view_same(&old->frame,f) || memcmp(s.lease,old->lease,sizeof s.lease) ||
        memcmp(s.adult,old->adult,sizeof s.adult))) return 0;
    if (f->phase) {
        s.ship=oso_mine_view_find(&s);
        if (!s.ship || (repeat && s.ship!=old->ship) || !oso_mine_view_place(&s)) return 0;
        if (!repeat && f->animation) oso_view_pose(s.ship,0,f->animation);
    }
    oso_mine_view=s;
    return 1;
}

static int oso_mine_view_rider(unsigned seat)
{
    OsoMineView *s=&oso_mine_view;
    return seat>=1 && seat<=4 && (s->members&(1u<<(seat-1))) &&
           oso_mine_view_context(s) && oso_mine_view_ready(s);
}

static HIE_tdstSuperObject *oso_mine_view_subject(unsigned target)
{
    return oso_mine_view_rider(target) && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
           !oso_party_paused() && !oso_encounter_held() && !oso_control_sequence() &&
           !oso_link_stalled() ? oso_mine_view.ship : NULL;
}

/* The relay verified owner against OWNERS. It is not a local actor lease.
 * Zero HP is still an installed crash pose, never an on-foot release. */
static int oso_mine_view_axis(uint32_t *vehicle)
{
    OsoMineView *s=&oso_mine_view;
    if (!oso_mine_view_map()) return 1;
    *vehicle=0;
    if (!oso_mine_view_context(s) || oso_link_stalled()) return 0;
    if (!s->frame.phase) return 1;
    if (!s->frame.hp || s->frame.pilot!=s->local || !oso_mine_view_subject(s->local)) return 0;
    *vehicle=s->frame.owner;
    return 1;
}

/* Only borrow visibility during the synchronous viewport/mirror pass. */
typedef struct { HIE_tdstSuperObject *hidden; } OsoMineDraw;
static OsoMineDraw oso_mine_view_draw_begin(void)
{
    OsoMineDraw borrowed={0};
    HIE_tdstSuperObject *so=oso_mine_view.ship;
    if (oso_mine_view_rider(oso_mine_view.frame.pilot) && (so->ulFlags&HIE_C_Flag_ulHidden)) {
        borrowed.hidden=so;
        so->ulFlags&=~HIE_C_Flag_ulHidden;
    }
    return borrowed;
}

static void oso_mine_view_draw_end(OsoMineDraw borrowed)
{
    if (borrowed.hidden) borrowed.hidden->ulFlags|=HIE_C_Flag_ulHidden;
}

int oso_mine_view_hide(void *actor)
{
    OsoMineView *s=&oso_mine_view;
    if (!actor || oso_scene_active()) return 0; /* native movies own the cast */
    if (oso_mine_view_guard(actor))
        return actor!=s->ship || !oso_mine_view_rider(s->frame.pilot);
    if (s->valid && s->members) for (unsigned i=0;i<4;i++)
        if (actor==s->adult[i]) return oso_mine_view_rider(i+1);
    return 0;
}

static void oso_mine_view_receipt(FILE *out)
{
    OsoMineView *s=&oso_mine_view;
    MTH3D_tdstVector *p;
    if (!out || !oso_mine_view_rider(s->frame.pilot)) return;
    p=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(s->ship));
    fprintf(out,"MINE_VIEW %lu %u %u %u %u %lu %u %.9g %.9g %.9g %u %u\n",
            s->frame.tick,s->local,s->frame.phase,s->frame.pilot,s->members,
            (unsigned long)s->frame.owner,s->frame.id,p->xX,p->xY,p->xZ,
            s->frame.hp,s->frame.maxhp);
}
#endif
