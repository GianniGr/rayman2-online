/* GameEng.c, after oso_entities.h. Guard both native scripts and exclude
 * their objects from ordinary guest WORLD writes. Apply after WORLD before
 * camera submission. Reset before hierarchy teardown. Only the camera pass
 * borrows subject(); neither fixed actor is a seat or a replacement main. */
#ifndef OSO_SKI_VIEW_H
#define OSO_SKI_VIEW_H
#ifndef OSO_VEHICLE_H
#include "oso_vehicle.h"
#endif

static void oso_view_refresh(HIE_tdstSuperObject *actor);
static void oso_view_pose(HIE_tdstSuperObject *actor,unsigned yaw,unsigned anim);

typedef struct { long id,family,model; } OsoSkiType;
/* In each pair the first actor is the installed main, the second is the
 * fixed serpent identified by its WORLD row. Never follow a DSG pointer. */
static const OsoSkiType oso_ski_view_10[2]={{27,14,18},{21,12,15}};
static const OsoSkiType oso_ski_view_60[2]={{36,20,26},{37,21,27}};
typedef struct {
    HIE_tdstSuperObject *actor,*sector;
    MTH3D_tdstVector to;
} OsoSkiBody;
typedef struct {
    const OsoSkiType *pair;
    HIE_tdstSuperObject *world,*root,*adult[4];
    OsoSkiBody body[2];
    OsoVehicleFrame frame;
    unsigned long epoch;
    uint64_t lease[4];
    unsigned local,members,valid;
    float camera_step,repeat_step;
} OsoSkiView;
static OsoSkiView oso_ski_view;

/* Guest presentation only. In a P1 ride STATE[1] changes from #36 to
 * fixed Rayman at handback. The other seats are still staged until the
 * host has observed a stable landing. Never use a clone as #1. */
typedef struct {
    OsoSkiView ride;
    HIE_tdstSuperObject *inactive,*controller,*proxy,*speaker;
    unsigned long last,token,batch,closing,visit;
    float staged[3];
    int playing,tail;
} OsoSkiPassage;
static OsoSkiPassage oso_ski_passage;

static void oso_ski_passage_reset(void)
{
    oso_ski_passage=(OsoSkiPassage){0};
}

/* Preserve only a live local shot during the bounded reservation retry.
 * The transport drops the scene, all input and the snapshot while away. */
static void oso_ski_passage_offline(void)
{
    OsoSkiPassage *p=&oso_ski_passage;
    if (!oso_reconnecting() || !p->token || !p->playing || p->tail)
        oso_ski_passage_reset();
}

/* Arm only after actual placement. P1's STATE is the skier, so remember
 * a riding passenger's reservation instead, never the moving pilot pose. */
static void oso_ski_passage_arm(int seat,const float local[3])
{
    OsoSkiView *s=&oso_ski_view;
    if (!s->valid || s->pair!=oso_ski_view_60 || s->frame.phase!=2 ||
        seat<1 || seat>4 || s->local!=(unsigned)seat || s->frame.pilot!=1 ||
        !s->frame.passengers || !(s->members&(1u<<(seat-1))) || !s->frame.owner || !(s->members&1u) ||
        s->frame.tick!=oso_snapshot_tick() || GAM_g_bInGameMenu || GAM_g_bEngineFrozen ||
        oso_link_stalled() || oso_encounter_held() || oso_control_sequence())
        return;
    oso_ski_passage_reset();
    if (seat==1) {
#ifdef OSO_ACTORS_H
        int i=2;
        while (i<=4 && !(s->frame.passengers&(1u<<(i-1)))) ++i;
        if (i>4 || !oso_position(i,oso_ski_passage.staged)) return;
#else
        return;
#endif
    } else memcpy(oso_ski_passage.staged,local,sizeof oso_ski_passage.staged);
    oso_ski_passage.ride=*s;
    oso_ski_passage.inactive=gp_stInactiveDynamicWorld;
}

static void oso_ski_view_reset(void)
{
    oso_ski_view=(OsoSkiView){0};
    oso_ski_passage_reset();
}

/* The native map can outlive the network level during a transfer. Guard
 * from the first guest step, before receiving any usable snapshot. */
static const OsoSkiType *oso_ski_view_profile(void)
{
    int seat=oso_seat();
    const char *map=g_stEngineStructure.szLevelName;
    if (seat<1 || seat>4 || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return NULL;
    if (!_stricmp(map,"Ski_10")) return oso_ski_view_10;
    if (!_stricmp(map,"Ski_60")) return oso_ski_view_60;
    return NULL;
}

static unsigned oso_ski_view_map(void)
{
    const OsoSkiType *pair=oso_ski_view_profile();
    return pair ? (unsigned)pair->id : 0;
}

static int oso_ski_view_match(HIE_tdstSuperObject *so,const OsoSkiType *type)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && st->h_SuperObject==so && !(st->ucMiscFlags&GAM_C_Always) &&
        st->otObjectPersonalType==type->id-1 && st->otObjectFamilyType==type->family &&
        st->otObjectModelType==type->model;
}

static int oso_ski_view_guard(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    const OsoSkiType *pair;
    if (!st || (st->otObjectPersonalType!=26 && st->otObjectPersonalType!=20 &&
                st->otObjectPersonalType!=35 && st->otObjectPersonalType!=36)) return 0;
    pair=oso_ski_view_profile();
    return pair && (oso_ski_view_match(so,pair) || oso_ski_view_match(so,pair+1));
}

static void oso_ski_view_suppress_promotion(void)
{
    if (oso_ski_view_guard(g_stEngineStructure.g_hNextMainActor))
        g_stEngineStructure.g_hNextMainActor=NULL;
}

/* A generation change can revoke the committed companion without advancing
 * the snapshot tick. Do not retain a borrowed network pointer across polls. */
static int oso_ski_view_same(const OsoVehicleFrame *a,const OsoVehicleFrame *b)
{
    return b && a->tick==b->tick && a->id==b->id && a->family==b->family &&
        a->model==b->model && a->phase==b->phase && a->pilot==b->pilot &&
        a->owner==b->owner && a->passengers==b->passengers && a->animation==b->animation &&
        a->hp==b->hp && a->maxhp==b->maxhp && !memcmp(a->xyz,b->xyz,sizeof a->xyz) &&
        !memcmp(a->axes,b->axes,sizeof a->axes);
}

static int oso_ski_view_context(const OsoSkiView *s)
{
    static const OsoSkiType hero={1,0,0};
    unsigned required=s->members;
    if (!s->valid || !s->epoch || s->epoch!=oso_snapshot_epoch() ||
        !s->frame.tick || s->frame.tick!=oso_snapshot_tick() ||
        !s->world || s->world!=gp_stDynamicWorld || s->pair!=oso_ski_view_profile() ||
        s->local!=(unsigned)oso_seat() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        oso_reconnecting() || oso_scene_active() || oso_team_wipe() ||
        g_stEngineStructure.g_hNextMainActor || !oso_world_line() ||
        !oso_ski_view_same(&s->frame,oso_vehicle_frame(s->frame.tick)) ||
        (s->members & oso_dead()) || GAM_g_hMainCharacterSO!=s->adult[s->local-1] ||
        !oso_ski_view_match(GAM_g_hMainCharacterSO,&hero)) return 0;
    required|=1u<<(s->local-1);
    if (required & ~oso_roster()) return 0;
    for (unsigned i=0;i<4;i++) if (required&(1u<<i)) {
        if (!s->lease[i] || s->lease[i]!=oso_actor_generation(i+1) ||
            !s->adult[i] || s->adult[i]!=oso_player_actor(i+1)) return 0;
    }
    return 1;
}

static int oso_ski_view_world(OsoSkiView *s)
{
    static OsoEntity entries[OSO_ENTITY_CAP];
    long hp[2],n,partial;
    unsigned long tick;
    const OsoEntity *snake=NULL;
    char family[16],model[16];
    if (!oso_decode_world(oso_world_line(),entries,hp,&tick,&n,&partial) ||
        tick!=s->frame.tick) return 0;
    if (!s->frame.phase) return 1;
    /* A positive row is usable even in a bounded partial snapshot. A
     * second source for the installed main would contradict VEHICLE. */
    for (long i=0;i<n;i++) {
        if (entries[i].id==s->pair[0].id) return 0;
        if (entries[i].id==s->pair[1].id) snake=entries+i;
    }
    if (!snake || (snake->flags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active)
        return 0;
    oso_type_label(family,s->pair[1].family,0);
    oso_type_label(model,s->pair[1].model,1);
    if (!strcmp(family,"_") || !strcmp(model,"_") || strcmp(family,snake->family) ||
        strcmp(model,snake->model)) return 0;
    s->body[1].to=snake->pos;
    return 1;
}

/* Resolve both endpoints before waking either. Refuse duplicates across
 * active/inactive roots, nested objects and killed or pooled lookalikes. */
static int oso_ski_view_resolve(OsoSkiView *s)
{
    HIE_tdstSuperObject *roots[2]={s->world,gp_stInactiveDynamicWorld};
    if (!s->world->hGlobalMatrix || !s->root) return 0;
    for (int r=0;r<2;r++) if (roots[r]) {
        for (HIE_tdstSuperObject *so=roots[r]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || (st->ucMiscFlags&GAM_C_Always)) continue;
            for (int i=0;i<2;i++) if (st->otObjectPersonalType==s->pair[i].id-1) {
                OsoSkiBody *b=s->body+i;
                tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
                if (b->actor || so->hFatherDyn!=roots[r] || !oso_ski_view_match(so,s->pair+i) ||
                    !so->hGlobalMatrix || !so->hLocalMatrix || HIE_fn_SO_bIsSuperimposed(so) ||
                    !obj || !obj->h_SectInfo || !obj->h_3dData ||
                    (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
                    (r ? (st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable))!=GAM_C_Activable :
                         !(st->ucMiscFlags&GAM_C_Active))) return 0;
                for (int j=0;j<4;j++) if (so==s->adult[j]) return 0;
                b->actor=so;
                b->sector=SECT_fn_hResearchInWhatSectorIAm(s->root,&b->to);
                if (!b->sector) return 0;
            }
        }
    }
    return s->body[0].actor && s->body[1].actor;
}

static int oso_ski_view_ready(const OsoSkiView *s)
{
    if (s->root!=SECT_hFatherSector) return 0;
    for (int i=0;i<2;i++) {
        HIE_tdstSuperObject *so=s->body[i].actor;
        MS_tdxHandleToSectInfo info;
        if (!oso_ski_view_match(so,s->pair+i) || so->hFatherDyn!=s->world ||
            !so->hGlobalMatrix || !so->hLocalMatrix || HIE_fn_SO_bIsSuperimposed(so) ||
            (oso_std(so)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
            !(info=M_GetMSHandle(so,SectInfo)) ||
            fn_h_SectInfoGetCurrentSector(info)!=s->body[i].sector) return 0;
    }
    return 1;
}

static int oso_ski_view_place(OsoSkiView *s,MTH3D_tdstVector axes[3])
{
    for (int i=0;i<2;i++) {
        OsoSkiBody *b=s->body+i;
        tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(b->actor);
        if (b->actor->hFatherDyn==gp_stInactiveDynamicWorld) fn_vForceActiveAnObject(obj);
        if (b->actor->hFatherDyn!=s->world || !(oso_std(b->actor)->ucMiscFlags&GAM_C_Active))
            return 0;
        if (fn_h_SectInfoGetCurrentSector(obj->h_SectInfo)!=b->sector)
            fn_vSectInfoInitForSingleCharacter(b->actor,&b->to);
    }
    if (!oso_ski_view_ready(s)) return 0;
    for (int i=0;i<2;i++) {
        HIE_tdstSuperObject *so=s->body[i].actor;
        POS_tdstCompletePosition *m=HIE_fn_hGetSuperObjectGlobalMatrix(so);
        tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
        DNM_tdstDynamics *dyn=obj->h_Dynam ? fn_p_stDynamGetDynamics(obj->h_Dynam) : NULL;
        POS_fn_vSetTranslationVector(m,&s->body[i].to);
        /* WORLD supplies no serpent rotation. Never copy the skier's bank. */
        if (!i) POS_fn_vSetRotationMatrix(m,axes,axes+1,axes+2);
        HIE_fn_vValidateGlobalMatrix(so);
        HIE_fn_vComputeNewRelativeMatrix(so);
        oso_view_refresh(so);
        if (dyn && !DNM_M_bDynamicsIsInit(dyn) && MEC_fn_bIsBaseMechanic(dyn)) {
            MEC_fn_vImposeActorMatrix(so);
            DNM_M_vDynamicsSetComputeInvertMatrix(dyn,1);
        }
    }
    return 1;
}

/* Matrix imposition collapses the guest skier's motion history. Recover
 * distance per tick from committed poses for the camera only. As in
 * oso_remote_push, reject gaps, warps and vertical discontinuities. */
static float oso_ski_view_motion(const OsoSkiView *old,const OsoSkiView *s)
{
    unsigned long span=s->frame.tick-old->frame.tick;
    float x,y,z,d2;
    if (s->pair!=oso_ski_view_60 || !(s->members&(1u<<(s->local-1))) ||
        !span || span>4 || s->frame.tick<=old->frame.tick ||
        s->world!=old->world || s->root!=old->root || s->epoch!=old->epoch ||
        s->pair!=old->pair || s->local!=old->local || s->members!=old->members ||
        s->frame.pilot!=old->frame.pilot || s->frame.owner!=old->frame.owner ||
        s->body[0].actor!=old->body[0].actor || s->body[1].actor!=old->body[1].actor ||
        memcmp(s->lease,old->lease,sizeof s->lease) ||
        memcmp(s->adult,old->adult,sizeof s->adult)) return 0;
    x=s->frame.xyz[0]-old->frame.xyz[0];
    y=s->frame.xyz[1]-old->frame.xyz[1];
    z=s->frame.xyz[2]-old->frame.xyz[2];
    d2=x*x+y*y+z*z;
    if (fabsf(z)>1.25f*span || d2>(span==1 ? 16.0f : 64.0f)) return 0;
    return sqrtf(d2)/span;
}

#ifdef OSO_ACTORS_H
/* Only the dormant guest copy of the Ski_60 rider. The launch script
 * normally clears these bits; leave the entire action player asleep.
 * The supplied clip is a level asset number, never a state index. */
static void oso_ski_60_pose(const OsoSkiView *s)
{
    const unsigned long asleep=GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic;
    HIE_tdstSuperObject *so=s->body[0].actor;
    MS_tdxHandleTo3dData d;
    tdxHandleToState state[16];
    tdstAnim3d *clip;
    unsigned id=s->frame.animation>>16, frame=(s->frame.animation&65535u)-1u;
    unsigned index,length;
    if (s->pair!=oso_ski_view_60 || s->frame.phase!=2 ||
        GAM_g_bInGameMenu || GAM_g_bEngineFrozen || oso_party_paused() ||
        oso_link_stalled() || oso_encounter_held() || oso_control_sequence() ||
        !oso_ski_view_context(s) || !oso_ski_view_ready(s)) return;
    switch (id) {
    case 338: index=1;  length=7;  break;
    case 342: index=6;  length=4;  break;
    case 343: index=7;  length=8;  break;
    case 344: index=8;  length=4;  break;
    case 349: index=15; length=15; break;
    default: return;
    }
    /* GameEng still owes an empty hierarchy its first native display pass. */
    if (frame>=length || so->lNumberOfElementsDyn<=0 ||
        (oso_std(so)->ulCustomBits&(asleep|GAM_C_CustBitSoundWhenInvisible))!=asleep ||
        !(d=M_GetMSHandle(so,3dData)) || !d->h_Family || d->h_Family->otObjectFamilyType!=20 ||
        !d->hArrayOfChannels || !d->hFirstActiveChannel ||
        d->ulNumberOfChannels!=20 || d->h_Family->ulNumberOfChannels!=20 ||
        LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=20 ||
        !d->h_CurrentObjectsTable || d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
        d->h_CurrentObjectsTable!=d->h_Family->h_DefaultObjectsTable ||
        !d->h_CurrentObjectsTable->d_stObjectsTable || d->h_CurrentObjectsTable->wNumberOfElement!=28 ||
        !d->stFrame3d.p_stArrayOfElts3d || d->wSizeOfArrayOfElts3d<9 ||
        d->ucFlagEndState || d->ucFlagEndOfAnim || d->uwForcedFrame ||
        d->uwCurrentFrame || d->h_CurrentState!=d->h_InitialState ||
        d->h_WantedState!=d->h_CurrentState) return;
    state[0]=LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
    for (unsigned i=0;i<16;++i) {
        if (i) state[i]=LST2_M_StaticGetNextElement(state[i-1]);
        if (!state[i]) return;
    }
    if (state[8]!=d->h_InitialState || state[8]->h_NextState!=state[8] ||
        !state[8]->p_stAnim || state[8]->p_stAnim->uwNumOfA3dGENERAL!=344 ||
        state[8]->p_stAnim->uwNumberOfFrames!=4 || state[8]->p_stAnim->ucNumberOfEvents!=1 ||
        state[15]->h_NextState!=state[1] || state[1]->h_NextState!=state[1] ||
        state[7]->h_NextState!=state[6] || state[6]->h_NextState!=state[6] ||
        !(clip=state[index]->p_stAnim) || clip->uwNumOfA3dGENERAL!=id ||
        clip->uwNumberOfFrames!=length || clip->ucFrameRate!=(id==338 ? 25 : 30) ||
        clip->ucMaxNumberOfElements!=9 || clip->d_stMorphDataArray ||
        clip->ucNumberOfEvents!=(id==344)) return;
    /* PlayAnim.c's display pass only. In particular 344 has an event:
     * never seek the action cursor, change state or run the event pass. */
    PLA_fn_vInitAllChildInHeapNewAnim(so,clip,(unsigned short)frame);
    PLA_fn_vDoFrame(clip,(unsigned short)frame,so);
}
#endif

static int oso_ski_view_apply(void)
{
    OsoSkiView s={0},*old=&oso_ski_view;
    const OsoVehicleFrame *f;
    unsigned long tick=oso_snapshot_tick();
    int repeat;
    int previous=old->valid;
    old->valid=0; /* keep the last accepted stamp across missing repeats */
    if (!(s.pair=oso_ski_view_profile()) || !tick || !(f=oso_vehicle_frame(tick)) ||
        f->tick!=tick || (f->phase && f->phase!=2)) return 0;
    if (!f->phase) {
        OsoVehicleFrame release={0};
        release.tick=tick;
        if (!oso_ski_view_same(&release,f)) return 0;
    } else {
        /* owner is the relay-checked OWNERS identity, not a local lease.
         * A skier need not have an HP pool. Never apply it to the adults. */
        if (f->id!=(unsigned)s.pair->id || f->family!=(unsigned)s.pair->family ||
            f->model!=(unsigned)s.pair->model || !f->pilot || f->pilot>4 || !f->owner ||
            f->passengers>15 || (f->passengers&(1u<<(f->pilot-1))) ||
            f->hp>f->maxhp || f->maxhp>255) return 0;
        s.members=oso_vehicle_members(f);
    }
    s.frame=*f;
    s.valid=1;
    s.epoch=oso_snapshot_epoch();
    s.world=gp_stDynamicWorld;
    s.root=SECT_hFatherSector;
    s.local=(unsigned)oso_seat();
    for (int i=0;i<4;i++) {
        s.lease[i]=oso_actor_generation(i+1);
        s.adult[i]=oso_player_actor(i+1);
    }
    if (!oso_ski_view_context(&s) || !oso_ski_view_world(&s)) return 0;
    repeat=s.epoch==old->epoch && tick==old->frame.tick;
    if (s.epoch==old->epoch && tick<old->frame.tick) return 0;
    if (repeat && (s.world!=old->world || s.root!=old->root || s.pair!=old->pair ||
        s.local!=old->local || !oso_ski_view_same(&old->frame,f) ||
        memcmp(s.lease,old->lease,sizeof s.lease) || memcmp(s.adult,old->adult,sizeof s.adult)))
        return 0;
    if (f->phase) {
        MTH3D_tdstVector axes[3];
        double v[9];
        if (!oso_rotation_unpack(v,f->axes)) return 0;
        for (int i=0;i<3;i++) {
            if (!oso_coord(f->xyz[i]) || f->axes[i]<-32767 || f->axes[i+3]<-32767) return 0;
            axes[i].xX=(float)v[3*i];
            axes[i].xY=(float)v[3*i+1];
            axes[i].xZ=(float)v[3*i+2];
        }
        s.body[0].to.xX=f->xyz[0];
        s.body[0].to.xY=f->xyz[1];
        s.body[0].to.xZ=f->xyz[2];
        if (!oso_ski_view_resolve(&s)) return 0;
        if (repeat && (s.body[0].actor!=old->body[0].actor ||
            s.body[1].actor!=old->body[1].actor ||
            memcmp(&s.body[1].to,&old->body[1].to,sizeof s.body[1].to))) return 0;
        if (!oso_ski_view_place(&s,axes)) return 0;
        /* A duplicate sample otherwise drops the parser back to 10 units/s
         * and restarts its acceleration ramp. Keep at most one extra pass
         * of ordinary ride speed, always toward the same confirmed pose.
         * A second repeat, missing pair or rejected placement drains it. */
        if (previous && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
            !oso_party_paused() && !oso_link_stalled() && !oso_encounter_held() &&
            !oso_control_sequence()) {
            if (repeat) s.camera_step=old->repeat_step;
            else {
                s.camera_step=oso_ski_view_motion(old,&s);
                if (s.camera_step<=1.0f) s.repeat_step=s.camera_step;
            }
        }
        if (!repeat && f->animation) {
#ifdef OSO_ACTORS_H
            if (s.pair==oso_ski_view_60) oso_ski_60_pose(&s);
            else
#endif
                oso_view_pose(s.body[0].actor,0,f->animation);
        }
    }
    oso_ski_view=s;
    return 1;
}

static int oso_ski_view_rider(unsigned seat)
{
    OsoSkiView *s=&oso_ski_view;
    return seat>=1 && seat<=4 && (s->members&(1u<<(seat-1))) &&
        oso_ski_view_context(s) && oso_ski_view_ready(s);
}

static HIE_tdstSuperObject *oso_ski_view_subject(unsigned target)
{
    return oso_ski_view_rider(target) && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
        !oso_party_paused() && !oso_encounter_held() && !oso_control_sequence() ?
        oso_ski_view.body[0].actor : NULL;
}

#ifdef OSO_ACTORS_H
static int oso_ski_pilot_locked(OsoSkiPassage *p,HIE_tdstSuperObject *hero);
#endif

/* The pilot's native I4 may start a few steps BEFORE the server drops
 * VEHICLE. Do not lend the cinematic camera axis to gameplay then. */
static int oso_ski_local_hold(void)
{
    OsoSkiPassage *p=&oso_ski_passage;
    OsoSkiView *s=&p->ride;
    if (s->valid && s->local>=1 && s->local<=4 && (p->tail || (s->local==1 && p->playing)) &&
        p->last==oso_snapshot_tick() && s->epoch==oso_snapshot_epoch() &&
        s->world==gp_stDynamicWorld && s->local==(unsigned)oso_seat() &&
        s->adult[s->local-1]==GAM_g_hMainCharacterSO &&
        s->lease[s->local-1]==oso_actor_generation(s->local) && !oso_scene_active()) return 1;
#ifdef OSO_ACTORS_H
    s=&oso_ski_view;
    if (s->pair==oso_ski_view_60 && s->local==1 && s->frame.pilot==1 &&
        GAM_g_hMainCharacterSO && oso_std(GAM_g_hMainCharacterSO) &&
        (oso_std(GAM_g_hMainCharacterSO)->ulCustomBits&0x1a000ul)==0x12000ul &&
        s->frame.phase==2 && s->frame.passengers && oso_ski_view_context(s) &&
        oso_ski_view_ready(s) && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
        !oso_link_stalled() && !oso_party_paused() && !oso_encounter_held() && !oso_control_sequence()) {
        OsoSkiPassage current={0};
        return oso_ski_pilot_locked(&current,GAM_g_hMainCharacterSO);
    }
#endif
    return 0;
}

static int oso_ski_view_axis(uint32_t *vehicle)
{
    OsoSkiView *s=&oso_ski_view;
    if (!oso_ski_view_map()) return 1; /* preserve shell axis ownership */
    *vehicle=0;
    if (!oso_ski_view_context(s) || oso_link_stalled() || oso_ski_local_hold()) return 0;
    if (!s->frame.phase) return 1;
    if (s->frame.pilot!=s->local || !oso_ski_view_subject(s->local)) return 0;
    *vehicle=s->frame.owner;
    return 1;
}

/* Borrow only the visibility bits the native guest launch would have
 * cleared, for one synchronous viewport send including its mirrors. */
typedef struct { HIE_tdstSuperObject *hidden[2]; } OsoSkiDraw;
static OsoSkiDraw oso_ski_view_draw_begin(void)
{
    OsoSkiDraw borrowed={0};
    if (oso_ski_view_rider(oso_ski_view.frame.pilot)) for (int i=0;i<2;i++) {
        HIE_tdstSuperObject *so=oso_ski_view.body[i].actor;
        if (so->ulFlags&HIE_C_Flag_ulHidden) {
            borrowed.hidden[i]=so;
            so->ulFlags&=~HIE_C_Flag_ulHidden;
        }
    }
    return borrowed;
}

static void oso_ski_view_draw_end(OsoSkiDraw borrowed)
{
    for (int i=0;i<2;i++) if (borrowed.hidden[i])
        borrowed.hidden[i]->ulFlags|=HIE_C_Flag_ulHidden;
}

int oso_ski_view_hide(void *actor)
{
    OsoSkiView *s=&oso_ski_view;
    if (!actor) return 0;
    /* END_SCENE can precede both local cleanup and party placement. */
    if ((oso_ski_passage.tail || (oso_ski_passage.ride.local==1 && oso_ski_passage.playing)) &&
        oso_ski_passage.last==oso_snapshot_tick() &&
        oso_ski_passage.ride.epoch==oso_snapshot_epoch() &&
        oso_ski_passage.ride.local==(unsigned)oso_seat() && !oso_scene_active())
        for (int i=1;i<=4;i++) if (i!=oso_seat() && actor==oso_ski_passage.ride.adult[i-1] &&
            actor==oso_player_actor(i) && oso_ski_passage.ride.lease[i-1]==oso_actor_generation(i))
            return 1;
    if (oso_ski_view_guard(actor)) {
        /* The waiting serpent is part of the unmounted map. */
        if (!s->frame.phase && oso_ski_view_context(s))
            return oso_ski_view_match(actor,s->pair);
        return (actor!=s->body[0].actor && actor!=s->body[1].actor) ||
            !oso_ski_view_rider(s->frame.pilot);
    }
    if (s->valid && s->members) for (unsigned i=0;i<4;i++)
        if (actor==s->adult[i]) return oso_ski_view_rider(i+1);
    return 0;
}

static void oso_ski_view_receipt(FILE *out)
{
    OsoSkiView *s=&oso_ski_view;
    if (!out || !oso_ski_view_rider(s->frame.pilot)) return;
    fprintf(out,"SKI_VIEW %lu %u %u %u %u %lu",s->frame.tick,s->local,s->frame.phase,
            s->frame.pilot,s->members,(unsigned long)s->frame.owner);
    for (int i=0;i<2;i++) {
        MTH3D_tdstVector *p=POS_fn_p_stGetTranslationVector(
            HIE_fn_hGetSuperObjectGlobalMatrix(s->body[i].actor));
        fprintf(out," %ld %.9g %.9g %.9g",s->pair[i].id,p->xX,p->xY,p->xZ);
    }
    fputc('\n',out);
}
#endif
