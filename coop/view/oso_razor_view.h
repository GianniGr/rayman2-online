/* GameEng.c, after oso_mine_view.h. See buildlogs/p73-view.md.
 * The native #24 can be dormant with no animation children after C2.
 * Draw its hull as one unlinked PO; never wake the character to draw it. */
#ifndef OSO_RAZOR_VIEW_H
#define OSO_RAZOR_VIEW_H
#ifndef OSO_VEHICLE_H
#include "oso_vehicle.h"
#endif
#ifndef OSO_RAZOR_VIEW_TEST
#include "GEO/GEO_types.h"
#include "PO/POStruc.h"
#include "GLI/VisuS_st.h"
#endif

extern int oso_control_sequence(void);
static void oso_camera_follow(HIE_tdstSuperObject *,HIE_tdstSuperObject *,int);

enum { OSO_RAZOR_ID=24, OSO_RAZOR_FAMILY=17, OSO_RAZOR_MODEL=22 };
typedef struct {
    OsoVehicleFrame frame;
    unsigned long epoch;
    unsigned local,members,valid,following;
    uint64_t lease[4];
    HIE_tdstSuperObject *adult[4],*world,*inactive,*root,*sector,*shell;
    tdstEngineObject *object;
    PO_tdstPhysicalObject *hull;
    POS_tdstCompletePosition pose,visual;
} OsoRazorView;
static OsoRazorView oso_razor_view;
static int oso_razor_was_subject;
/* The GLI lens-flare reference can outlive a send. Keep a stable address. */
static HIE_tdstSuperObject oso_razor_module;

static void oso_razor_view_reset(void)
{
    oso_razor_view=(OsoRazorView){0};
    oso_razor_was_subject=0;
    oso_razor_module=(HIE_tdstSuperObject){0};
}

/* Preserve the accepted stamp across gaps. The same packet cannot acquire
 * a replacement pilot, spectator, world or shell on a later render. */
static void oso_razor_view_invalidate(void)
{
    oso_razor_view.valid=oso_razor_view.following=0;
}

/* The local seat drops to zero during retry. Still guard the old native
 * map before the engine consumes NextMain, even without a paired frame. */
static unsigned oso_razor_view_map(void)
{
    int seat=oso_seat();
    return ((seat>=1 && seat<=4) || oso_reconnecting()) &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        !_stricmp(g_stEngineStructure.szLevelName,"Rhop_10") ? OSO_RAZOR_ID : 0;
}

static int oso_razor_view_guard(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && st->otObjectPersonalType==OSO_RAZOR_ID-1 &&
        st->otObjectFamilyType==OSO_RAZOR_FAMILY && st->otObjectModelType==OSO_RAZOR_MODEL &&
        st->h_SuperObject==so && !(st->ucMiscFlags&GAM_C_Always) && oso_razor_view_map();
}

static void oso_razor_view_suppress_promotion(void)
{
    if (oso_razor_view_guard(g_stEngineStructure.g_hNextMainActor))
        g_stEngineStructure.g_hNextMainActor=NULL;
}

static int oso_razor_view_same(const OsoVehicleFrame *a,const OsoVehicleFrame *b)
{
    return b && a->tick==b->tick && a->id==b->id && a->family==b->family &&
        a->model==b->model && a->phase==b->phase && a->pilot==b->pilot &&
        a->owner==b->owner && a->passengers==b->passengers && a->animation==b->animation &&
        a->hp==b->hp && a->maxhp==b->maxhp && !memcmp(a->axes,b->axes,sizeof a->axes) &&
        a->xyz[0]==b->xyz[0] && a->xyz[1]==b->xyz[1] && a->xyz[2]==b->xyz[2];
}

static int oso_razor_view_context(const OsoRazorView *s)
{
    unsigned required;
    if (!s->valid || !s->epoch || s->epoch!=oso_snapshot_epoch() ||
        !s->frame.tick || s->frame.tick!=oso_snapshot_tick() ||
        s->local<1 || s->local>4 || s->local!=(unsigned)oso_seat() ||
        !oso_razor_view_map() || !oso_level() || _stricmp(oso_level(),"Rhop_10") ||
        !s->world || s->world!=gp_stDynamicWorld || s->inactive!=gp_stInactiveDynamicWorld ||
        s->root!=SECT_hFatherSector || oso_reconnecting() || oso_link_stalled() ||
        oso_scene_active() || oso_team_wipe() || oso_control_sequence() ||
        g_stEngineStructure.g_hNextMainActor || !oso_world_line() ||
        !oso_razor_view_same(&s->frame,oso_vehicle_frame(s->frame.tick)) ||
        (s->members & oso_dead()) || GAM_g_hMainCharacterSO!=s->adult[s->local-1]) return 0;
    required=s->members | (1u<<(s->local-1));
    if (required & ~oso_roster()) return 0;
    for (unsigned i=0;i<4;i++) if (required&(1u<<i)) {
        HIE_tdstSuperObject *so=s->adult[i];
        MS_tdxHandleToStandardGame st;
        float point[3];
        int maximum;
        if (!s->lease[i] || s->lease[i]!=oso_actor_generation(i+1) ||
            !so || so!=oso_player_actor(i+1) || !oso_position(i+1,point) ||
            !(st=oso_std(so)) || st->h_SuperObject!=so || st->otObjectFamilyType ||
            st->otObjectModelType || (st->ucMiscFlags&GAM_C_DesactivateAtAll)) return 0;
        if (s->local==i+1 && (st->otObjectPersonalType || (st->ucMiscFlags&GAM_C_Always)))
            return 0;
        if ((s->members&(1u<<i)) && oso_health(i+1,&maximum)<=0) return 0;
        for (unsigned j=0;j<i;j++) if ((required&(1u<<j)) && s->adult[j]==so) return 0;
    }
    return 1;
}

static int oso_razor_view_world(const OsoVehicleFrame *f)
{
    static OsoEntity entries[OSO_ENTITY_CAP];
    long hp[2],n,partial;
    unsigned long tick;
    if (!oso_decode_world(oso_world_line(),entries,hp,&tick,&n,&partial) || tick!=f->tick)
        return 0;
    /* A mounted main is excluded from WORLD. #52 is a separate movie prop. */
    if (f->phase) for (long i=0;i<n;i++) if (entries[i].id==OSO_RAZOR_ID) return 0;
    return 1;
}

/* Retail #24, initial object table entry zero: rigid hull. A cold guest
 * need not have run PLA. Do not select by family, clip, actor proximity,
 * the current movie table, or a reference supplied by the packet. */
static PO_tdstPhysicalObject *oso_razor_view_hull(tdstEngineObject *obj)
{
    tdxHandleToObjectsTablesList table;
    tdstObjectsTableElement *e;
    PO_tdstPhysicalObject *po;
    GEO_tdstVisualSet *vs;
    GEO_tdstGeometricObject *mesh;
    if (!obj || !obj->h_3dData || !obj->h_SectInfo || !obj->h_Dynam ||
        !fn_p_stDynamGetDynamics(obj->h_Dynam) ||
        !(table=obj->h_3dData->h_InitialObjectsTable) || table->wNumberOfElement!=36 ||
        !(e=table->d_stObjectsTable) || e->wTypeOfTarget!=C_wTdO_PhysicalObject ||
        e->uwChannelNumber!=255 || e->p_stCustomZoom || !(po=e->h_Target) ||
        !po->_hBoundingVolume || !(vs=po->_hVisualSet) || vs->xNbLodDefinitions!=1 ||
        !vs->d_p_stLodDefinitions || !(mesh=vs->d_p_stLodDefinitions[0]) ||
        mesh->xNbPoints!=19 || mesh->xNbElements!=2 || !mesh->d_stListOfPoints) return NULL;
    return po;
}

static HIE_tdstSuperObject *oso_razor_view_find(const OsoRazorView *s)
{
    HIE_tdstSuperObject *roots[2]={s->world,s->inactive},*found=NULL;
    unsigned budget=8192;
    for (int r=0;r<2;r++) if (roots[r]) {
        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!budget--) return NULL;
            if (!st || st->otObjectPersonalType!=OSO_RAZOR_ID-1 || (st->ucMiscFlags&GAM_C_Always))
                continue;
            if (found || so->hFatherDyn!=roots[r] || !oso_razor_view_guard(so) ||
                (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
                (r && (st->ucMiscFlags&GAM_C_Active)) || HIE_fn_SO_bIsSuperimposed(so) ||
                !so->hGlobalMatrix || !so->hLocalMatrix || so->hGlobalMatrix==so->hLocalMatrix)
                return NULL;
            for (int i=0;i<4;i++) if (s->adult[i]==so) return NULL;
            found=so;
        }
    }
    return found;
}

static int oso_razor_view_pose(OsoRazorView *s)
{
    const OsoVehicleFrame *f=&s->frame;
    MTH3D_tdstVector to,axes[3],forward;
    double v[9];
    if (!s->root || !oso_rotation_unpack(v,f->axes)) return 0;
    for (int i=0;i<3;i++) {
        if (!oso_coord(f->xyz[i]) || f->axes[i]<-32767 || f->axes[i+3]<-32767) return 0;
        axes[i].xX=(float)v[3*i];
        axes[i].xY=(float)v[3*i+1];
        axes[i].xZ=(float)v[3*i+2];
    }
    to.xX=f->xyz[0]; to.xY=f->xyz[1]; to.xZ=f->xyz[2];
    s->sector=SECT_fn_hResearchInWhatSectorIAm(s->root,&to);
    if (!s->sector || !(s->shell=oso_razor_view_find(s))) return 0;
    s->object=HIE_fn_hGetSuperObjectObject(s->shell);
    if (!(s->hull=oso_razor_view_hull(s->object))) return 0;
    POS_fn_vSetIdentityMatrix(&s->pose);
    POS_fn_vSetTranslationVector(&s->pose,&to);
    POS_fn_vSetRotationMatrix(&s->pose,axes,axes+1,axes+2);
    /* The tapered nose is +Z in the PO; actor sighting is -J. */
    forward.xX=-axes[1].xX; forward.xY=-axes[1].xY; forward.xZ=-axes[1].xZ;
    s->visual=s->pose;
    POS_fn_vSetRotationMatrix(&s->visual,axes,axes+2,&forward);
    return 1;
}

/* Only the relay-checked, committed companion can confer a pilot. Owner
 * is its 32-bit host identity, independent of all four local leases. */
static int oso_razor_view_apply(void)
{
    OsoRazorView s={0},*old=&oso_razor_view;
    unsigned long tick=oso_snapshot_tick();
    const OsoVehicleFrame *f;
    unsigned prior=old->valid ? old->following : 0;
    int same;
    oso_razor_view_invalidate();
    if (!oso_razor_view_map() || !tick || !(f=oso_vehicle_frame(tick)) || f->tick!=tick)
        return 0;
    if (f->phase) {
        if (f->phase!=2 || f->id!=OSO_RAZOR_ID || f->family!=OSO_RAZOR_FAMILY ||
            f->model!=OSO_RAZOR_MODEL || !f->hp || f->hp>f->maxhp || f->maxhp>110 ||
            !f->pilot || f->pilot>4 || !f->owner || f->passengers>15 ||
            (f->passengers&(1u<<(f->pilot-1)))) return 0;
        s.members=oso_vehicle_members(f);
    } else {
        OsoVehicleFrame release={0};
        release.tick=tick;
        if (!oso_razor_view_same(&release,f)) return 0;
    }
    s.valid=1;
    s.frame=*f;
    s.epoch=oso_snapshot_epoch();
    s.local=(unsigned)oso_seat();
    s.world=gp_stDynamicWorld;
    s.inactive=gp_stInactiveDynamicWorld;
    s.root=SECT_hFatherSector;
    for (int i=0;i<4;i++) {
        s.adult[i]=oso_player_actor(i+1);
        s.lease[i]=oso_actor_generation(i+1);
    }
    if (!oso_razor_view_context(&s) || !oso_razor_view_world(f) ||
        (s.epoch==old->epoch && tick<old->frame.tick) ||
        (f->phase && !oso_razor_view_pose(&s))) return 0;
    same=s.epoch==old->epoch && s.local==old->local && s.world==old->world &&
         s.inactive==old->inactive && s.root==old->root && s.shell==old->shell &&
         s.object==old->object && s.hull==old->hull &&
         !memcmp(s.adult,old->adult,sizeof s.adult) && !memcmp(s.lease,old->lease,sizeof s.lease);
    if (s.epoch==old->epoch && tick==old->frame.tick &&
        (!same || s.sector!=old->sector || !oso_razor_view_same(&old->frame,f))) return 0;
    if (same && f->phase && f->pilot==old->frame.pilot && f->owner==old->frame.owner &&
        s.members==old->members) s.following=prior;
    oso_razor_view=s;
    return 1;
}

static int oso_razor_view_rider(unsigned seat)
{
    OsoRazorView *s=&oso_razor_view;
    return seat>=1 && seat<=4 && (s->members&(1u<<(seat-1))) &&
        oso_razor_view_context(s) && s->shell && oso_razor_view_find(s)==s->shell &&
        HIE_fn_hGetSuperObjectObject(s->shell)==s->object && oso_razor_view_hull(s->object)==s->hull;
}

static int oso_razor_view_blocked(void)
{
    return GAM_g_bInGameMenu || GAM_g_bEngineFrozen || oso_party_paused() || oso_encounter_held();
}

/* Gate the ordinary return_pending -> oso_camera_return transition. */
static int oso_razor_view_physical(void)
{
    OsoRazorView *s=&oso_razor_view;
    return !oso_razor_view_map() || (!s->frame.phase && oso_razor_view_context(s) &&
        !oso_razor_view_blocked() && !(oso_dead()&(1u<<(s->local-1))));
}

static HIE_tdstSuperObject *oso_razor_view_subject(unsigned target)
{
    return !oso_razor_view_blocked() && oso_razor_view_rider(target) ? oso_razor_view.shell : NULL;
}

static int oso_razor_view_axis(uint32_t *vehicle)
{
    OsoRazorView *s=&oso_razor_view;
    if (!oso_razor_view_map()) return 1;
    *vehicle=0;
    if (!s->frame.phase) return oso_razor_view_physical();
    if (s->frame.pilot!=s->local || !oso_razor_view_subject(s->local)) return 0;
    *vehicle=s->frame.owner;
    return 1;
}

/* Pass the actual placed identity, not merely a seat number. Camera AI
 * reads Sector and writes the target's speed report. Scope those reads
 * and writes to the pass too. No sector list edits or mechanic flags. */
static int oso_razor_view_camera(HIE_tdstSuperObject *hero,unsigned target,void *placed,
                                 int *return_pending,unsigned *prior)
{
    OsoRazorView *s=&oso_razor_view;
    HIE_tdstSuperObject *so=oso_razor_view_subject(target),*sector;
    DNM_tdstDynamics *native,copy={0};
    DNM_tdstReport report={0};
    POS_tdstCompletePosition pose,relative;
    void *global,*local;
    long stamp;
    unsigned continuous=s->following;
    s->following=0;
    if (!so || hero!=GAM_g_hMainCharacterSO || placed!=s->adult[target-1]) {
        /* A physical spectator may keep the same target seat after a ride. */
        if (oso_razor_was_subject) *prior=0;
        oso_razor_was_subject=0;
        return 0;
    }
    native=fn_p_stDynamGetDynamics(s->object->h_Dynam);
    copy.m_tdstDynamicsBaseBlock=native->m_tdstDynamicsBaseBlock;
    if (DNM_M_bDynamicsIsAdvancedSize(native) || DNM_M_bDynamicsIsComplexSize(native))
        copy.m_tdstDynamicsAdvancedBlock=native->m_tdstDynamicsAdvancedBlock;
    if (DNM_M_bDynamicsIsComplexSize(native)) {
        copy.m_tdstDynamicsComplexBlock=native->m_tdstDynamicsComplexBlock;
        *DNM_M_p_stDynamicsGetAbsolutePreviousMatrix(&copy)=s->pose;
        *DNM_M_p_stDynamicsGetPrevPreviousMatrix(&copy)=s->pose;
    }
#ifdef OSO_CONTACT_GUEST
    { extern void oso_contact_copy(const DNM_tdstReport *,const DNM_tdstReport *);
      oso_contact_copy(&report,NULL); }
#endif
    DNM_M_p_stDynamicsGetReport(&copy)=&report;
    report.m_stAbsoluteCurrPosition.m_stLinear=*POS_fn_p_stGetTranslationVector(&s->pose);
    report.m_stAbsolutePrevPosition=report.m_stAbsoluteCurrPosition;
    /* UpdateSpeed compares previous J to this axis. A zero axis would
     * invent a quarter turn on every redraw of an unchanged snapshot. */
    report.m_stAbsoluteCurrSpeed.m_stAngular.m_stAxis=s->pose.stRotationMatrix.stCol_1;
    *DNM_M_p_stDynamicsGetCurrentMatrix(&copy)=s->pose;
    *DNM_M_p_stDynamicsGetPreviousMatrix(&copy)=s->pose;
    sector=fn_h_SectInfoGetCurrentSector(s->object->h_SectInfo);
    global=so->hGlobalMatrix; local=so->hLocalMatrix; stamp=so->lLastComputeFrame;
    relative=pose=s->pose;
    so->hGlobalMatrix=&pose;
    so->hLocalMatrix=&relative;
    HIE_fn_vValidateGlobalMatrix(so);
    s->object->h_Dynam->p_stDynamics=&copy;
    fn_vSectInfoSetCurrentSector(s->object->h_SectInfo,s->sector);
    oso_camera_follow(hero,so,continuous==target);
    fn_vSectInfoSetCurrentSector(s->object->h_SectInfo,sector);
    s->object->h_Dynam->p_stDynamics=native;
#ifdef OSO_CONTACT_GUEST
    { extern void oso_contact_copy(const DNM_tdstReport *,const DNM_tdstReport *);
      oso_contact_copy(&report,NULL); }
#endif
    so->hGlobalMatrix=global; so->hLocalMatrix=local; so->lLastComputeFrame=stamp;
    s->following=target;
    oso_razor_was_subject=1;
    *return_pending=1;
    return 1;
}

/* SCT dynamic sector pass, after fog/lights, including mirrors. Sending
 * only a visual module skips the native character culling-bit writes. */
void oso_razor_view_send(void *viewport,void *sector,long mask)
{
    OsoRazorView *s=&oso_razor_view;
    HIE_tdstSuperObject *module=&oso_razor_module;
    if (!viewport || !sector || sector!=s->sector || GAM_g_bInGameMenu ||
        !oso_razor_view_rider(s->frame.pilot)) return;
    module->ulTypeOfLinkedObject=HIE_C_ulPO;
    module->hLinkedObject.p_Void=s->hull;
    module->hGlobalMatrix=module->hLocalMatrix=&s->visual;
    module->lDrawModeMask=HIE_fn_lGetSuperObjectDrawMask(s->shell);
    module->fTransparenceLevel=255.f;
    HIE_fn_vValidateGlobalMatrix(module);
    HIE_fn_vSendCharacterModulesToViewPort(viewport,module,mask);
    module->hLinkedObject.p_Void=NULL;
}

/* Skip the native shell and only the confirmed members, including shadows.
 * Never set Hidden on a Ray, or reveal #24 by changing its native flags. */
int oso_razor_view_hide(void *actor)
{
    OsoRazorView *s=&oso_razor_view;
    if (!actor || oso_scene_active() || oso_control_sequence()) return 0;
    if (oso_razor_view_guard(actor)) return 1;
    if (s->valid && s->members) for (unsigned i=0;i<4;i++)
        if (actor==s->adult[i]) return oso_razor_view_rider(i+1);
    return 0;
}

static void oso_razor_view_receipt(FILE *out)
{
    OsoRazorView *s=&oso_razor_view;
    const OsoVehicleFrame *f=&s->frame;
    if (!out || !oso_razor_view_context(s) || (f->phase && !oso_razor_view_rider(f->pilot))) return;
    fprintf(out,"RAZOR_VIEW %lu %u %u %u %u %lu %u %.9g %.9g %.9g %u %u\n",
            f->tick,s->local,f->phase,f->pilot,s->members,(unsigned long)f->owner,
            f->id,f->xyz[0],f->xyz[1],f->xyz[2],f->hp,f->maxhp);
}
#endif
