/* GameEng.c, after the WORLD identity and local puzzle helpers. P1 is a
 * sample. Site 98 shares its display with one local module query.
 * Never pass it to the action, interaction or event APIs. */
#ifndef OSO_ACTOR_POSE_H
#define OSO_ACTOR_POSE_H
#include "GAM/Family.h"
#include "GAM/PlayAnim/Interpol/a3x_cach.h"
#include "GAM/a3x_mem.h"
#define OSO_POSE_CAP 20
enum { OSO_AP_PROXY, OSO_AP_PLATFORM, OSO_AP_PANEL, OSO_AP_DOOR, OSO_AP_WOOD, OSO_AP_HATCH, OSO_AP_GUIDE };
typedef struct {
    unsigned short slot,id,frames,rate,elements,events;
} OsoPoseClip;
typedef struct {
    const char *level,*family,*model;
    int uid,fid,mid,kind,platform;
    unsigned states,initial,channels,capacity,objects,count;
    const OsoPoseClip *clips;
} OsoPoseSite;
#include "oso_actor_sites.h"
#define OSO_POSE_SITES (sizeof oso_pose_sites/sizeof *oso_pose_sites)

static int oso_pose_row(const OsoPoseSite *p,const OsoEntity *e)
{
    if (e->id!=p->uid || strcmp(e->family,p->family) || strcmp(e->model,p->model) ||
        (e->flags&(7|GAM_C_Always))!=6 || e->cast_pose) return 0;
    if (p->kind==OSO_AP_GUIDE)
        return (e->flags&~GAM_C_UselessCulling)==14 && !e->interaction && e->hp==3 && e->maximum==3;
    if (p->kind==OSO_AP_WOOD)
        return (e->flags&~GAM_C_UselessCulling)==14 && !e->interaction && !e->hp && !e->maximum;
    if (p->kind==OSO_AP_DOOR) return !e->interaction && !e->hp && !e->maximum;
    if (e->flags&GAM_C_TooFar) return 0;
    if (p->kind==OSO_AP_HATCH) return (e->flags==14 || e->flags==46) && !e->hp && !e->maximum && !e->interaction;
    if (p->kind==OSO_AP_PROXY)
        return !e->interaction && e->hp>0 && e->hp<=e->maximum;
    if (!e->interaction) return 1;
    /* A fixed platform can already have an explicit activation tag.
     * Only the switch model also permits its present/value bits. */
    return p->kind==OSO_AP_PLATFORM && (e->interaction==OSO_SCRIPT_ACTION ||
        (!strcmp(p->family,"interrupteur") && (e->interaction==1 || e->interaction==3 ||
         e->interaction==97 || e->interaction==99)));
}

static const OsoPoseClip *oso_pose_clip(const OsoPoseSite *p,unsigned id,unsigned number)
{
    for (unsigned i=0;i<p->count;i++) {
        const OsoPoseClip *c=p->clips+i;
        if (c->id==id && number && number<=c->frames && c->elements<=p->capacity) return c;
    }
    return NULL;
}

static int oso_pose_uint(const char **at,unsigned *value)
{
    const char *start=*at,*s=start;
    unsigned n=0;
    if (*s<'1' || *s>'9') return 0;
    while (*s>='0' && *s<='9') {
        if (s-start==5) return 0;
        n=n*10u+(unsigned)(*s++-'0');
    }
    if (n>65535u) return 0;
    *value=n;
    *at=s;
    return 1;
}

static int oso_pose_parse(const char **at,OsoEntity *e,const char **level)
{
    const char *s=*at;
    const OsoPoseSite *p;
    unsigned site,clip,number;
    if (strncmp(s,",P1:",4)) return 0;
    s+=4;
    if (!oso_pose_uint(&s,&site) || site>OSO_POSE_SITES || *s++!=':' ||
        !oso_pose_uint(&s,&clip) || *s++!=':' || !oso_pose_uint(&s,&number)) return 0;
    p=oso_pose_sites+site-1;
    if (!p->count || (p->kind==OSO_AP_HATCH && clip!=309)) return 0;
    if ((*level && strcmp(*level,p->level)) || !oso_pose_row(p,e) ||
        !oso_pose_clip(p,clip,number)) return 0;
    *level=p->level;
    e->pose_site=site;
    e->pose_clip=clip;
    e->pose_number=number;
    *at=s;
    return 1;
}

/* Collect offsets in the original WORLD. Only spend bytes left over after
 * every gameplay row, tag and PLATFORM pairing decision. No new truncation. */
typedef struct {
    int end,width; /* original width includes the leading space */
    const OsoEntity *row;
} OsoPoseInsert;

static void oso_pose_append(char *body,int used,const OsoPoseInsert *add,int n)
{
    while (n>0) {
        char text[32];
        const OsoEntity *e=add[--n].row;
        int at=add[n].end;
        int len=snprintf(text,sizeof text,",P1:%u:%u:%u",e->pose_site,e->pose_clip,e->pose_number);
        if (at<=0 || at>used || len<=0 || len>=(int)sizeof text || add[n].width+len>127 ||
            used+len>OSO_WORLD_BYTES-64) continue;
        memmove(body+at+len,body+at,(size_t)(used-at)+1);
        memcpy(body+at,text,(size_t)len);
        used+=len;
    }
}

/* Require a live native display, with no passenger/attachment among its
 * children, no controlled channels, and a bounded, coherent hierarchy.
 * The array scan verifies membership before following each channel link. */
static int oso_pose_mesh(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d)
{
    HIE_tdstSuperObject *nodes[129]={so};
    CHN_tdxHandleToChannel parents[64]={0};
    unsigned char live[64]={0};
    unsigned n=1,next=1,slot=0;
    CHN_tdxHandleToChannel c=d->hFirstActiveChannel;
    if (!d->hArrayOfChannels || !c || d->ulNumberOfChannels>64 ||
        /* Map load allocates a list even for actors without morphs. */
        (d->hMorphChannelList && (LST2_M_DynamicGetNumberOfElements(d->hMorphChannelList) ||
          LST2_M_DynamicGetFirstElement(d->hMorphChannelList) ||
          LST2_M_DynamicGetLastElement(d->hMorphChannelList))) ||
        d->wCurrentHieNbCouples>d->ulNumberOfChannels ||
        (d->wCurrentHieNbCouples && !d->p_stCurrentHieCouples)) return 0;
    for (unsigned j=0;j<d->wCurrentHieNbCouples;j++) {
        const tdstCouple *pair=d->p_stCurrentHieCouples+j;
        if ((unsigned)pair->wChild>=d->ulNumberOfChannels ||
            (unsigned)pair->wFather>=d->ulNumberOfChannels || parents[pair->wChild]) return 0;
        parents[pair->wChild]=d->hArrayOfChannels+pair->wFather;
    }
    for (unsigned j=0;j<d->ulNumberOfChannels;j++)
        if (d->hArrayOfChannels[j].bControlledChannel ||
            d->hArrayOfChannels[j].p_stFatherChannel!=parents[j]) return 0;
    for (;c;c=c->p_stNextActiveChannel) {
        while (slot<d->ulNumberOfChannels && d->hArrayOfChannels+slot!=c) ++slot;
        if (slot==d->ulNumberOfChannels || !c->hSupObject) return 0;
        live[slot]=1;
        ++slot;
        nodes[n++]=c->hSupObject;
        if (c->hZoomSupObject) nodes[n++]=c->hZoomSupObject;
    }
    /* A newly selected channel must not inherit a foreign object. */
    for (unsigned j=0;j<d->ulNumberOfChannels;j++)
        if (!live[j] && (d->hArrayOfChannels[j].hSupObject ||
                         d->hArrayOfChannels[j].hZoomSupObject)) return 0;
    for (unsigned i=0;i<next;i++) {
        HIE_tdstSuperObject *prev=NULL;
        long count=0;
        for (HIE_tdstSuperObject *child=nodes[i]->hFirstElementDyn; child; child=child->hNextBrotherDyn) {
            unsigned j;
            for (j=next;j<n && nodes[j]!=child;j++) {}
            if (j==n || !child->hLocalMatrix || !child->hGlobalMatrix ||
                child->hFatherDyn!=nodes[i] || child->hPrevBrotherDyn!=prev ||
                (child->ulTypeOfLinkedObject!=HIE_C_ulSuperObject &&
                 child->ulTypeOfLinkedObject!=HIE_C_ulPO &&
                 child->ulTypeOfLinkedObject!=HIE_C_ulPO_Mirror)) return 0;
            nodes[j]=nodes[next];
            nodes[next++]=prev=child;
            ++count;
        }
        if (count!=nodes[i]->lNumberOfElementsDyn || prev!=nodes[i]->hLastElementDyn) return 0;
    }
    return n==next;
}

/* Initeng.c loads these per-map ranges above the shared asset reset. */
static int oso_pose_range(unsigned stack,unsigned long start,unsigned long count)
{
    const tdstStackInfos *s=tdstStacks+stack;
    return s->ulResetPos<=start && start<=s->ulStackPos && s->ulStackPos<=s->ulMaxPos &&
        count<=s->ulStackPos-start;
}

/* Mirror the typed lookups in a3x_intn.c:fn_vUpdateFrame before PLA mutates
 * the live mesh. The loaded level supplies all offsets. Called only after
 * the local animation matched the reviewed state slot and dimensions. */
static int oso_pose_layout(const OsoPoseSite *p,const tdstAnim3d *anim,unsigned frame)
{
    const tdstA3dGENERAL *g;
    const tdstOnlyFrame *f;
    unsigned next=0,parents[64]={0};
    unsigned char active[64]={0};
    if (!p_stA3dGeneral || !p_stChannels || !p_stOnlyFrames || !p_stFrames ||
        !p_stKeyFrames || !p_stFramesKF || !p_stAngularSpeedQuats || !p_stSpeedVectors ||
        p->channels>64 || frame>=anim->uwNumberOfFrames ||
        !oso_pose_range(eStackA3dGENERAL,anim->uwNumOfA3dGENERAL,1)) return 0;
    g=fn_p_GetA3dGENERAL(anim->uwNumOfA3dGENERAL,frame);
    if (!g || g->uwNumberOfChannels!=anim->ucMaxNumberOfElements ||
        g->uwNumberOfMorphData || g->uwStartFrame || g->uwNumberOfFrames!=anim->uwNumberOfFrames ||
        !oso_pose_range(eStackChannels,g->uwNumOfFirstChannel,g->uwNumberOfChannels) ||
        !oso_pose_range(eStackOnlyFrames,g->uwNumOfFirstOnlyFrame,g->uwNumberOfFrames)) return 0;
    f=p_stOnlyFrames+g->uwNumOfFirstOnlyFrame+frame;
    if (f->uwHierarchyNbCouples>p->channels || (f->uwHierarchyNbCouples && (!p_stHierarchies ||
        !oso_pose_range(eStackHierarchies,f->uwNumOfFirstHierarchyCouple,f->uwHierarchyNbCouples))) ||
        (f->uwNumOfSpeedVector!=SEB_Invalid && !oso_pose_range(eStackVertexes,f->uwNumOfSpeedVector,1)) ||
        (f->uwNumOfAngularSpeedQuat!=SEB_Invalid &&
         !oso_pose_range(eStackQuaternions,f->uwNumOfAngularSpeedQuat,1))) return 0;
    for (unsigned j=0;j<g->uwNumberOfChannels;j++) {
        const tdstA3dChannel *c=p_stChannels+g->uwNumOfFirstChannel+j;
        unsigned slot=c->uwChannelNumber;
        unsigned offset=c->uwNumOfFirstFrame+f->uwNumOfSavedFrame,index;
        int key;
        if (slot<next || slot>=p->channels || !oso_pose_range(eStackFrames,offset,1) ||
            !oso_pose_range(eStackFramesKF,c->ulNumOfFirstFrameKF,g->uwNumberOfFrames)) return 0;
        index=p_stFrames[offset].uwNumOfNTTO;
        if (index!=SEB_Invalid) {
            unsigned type;
            if (!p_stNTTO || !oso_pose_range(eStackNTTO,index,1)) return 0;
            type=p_stNTTO[index].uwTypeOfObject&255;
            if (type!=TE_EmptyObject && (type!=TE_GraphicObject ||
                p_stNTTO[index].ucNumberInTable>=p->objects)) return 0;
        }
        key=p_stFramesKF[c->ulNumOfFirstFrameKF+frame];
        if (key<0 || !oso_pose_range(eStackKeyFrames,key,1) ||
            (!(p_stKeyFrames[key].uwMask&SEB_xMaskLastKey) && !oso_pose_range(eStackKeyFrames,key,2)) ||
            !oso_pose_range(eStackKeyFrames,p_stFramesKF[c->ulNumOfFirstFrameKF],1)) return 0;
        active[slot]=1;
        next=slot+1;
    }
    for (unsigned j=0;j<f->uwHierarchyNbCouples;j++) {
        const tdstCouple *pair=p_stHierarchies+f->uwNumOfFirstHierarchyCouple+j;
        unsigned a=pair->wChild,b=pair->wFather;
        if (a>=p->channels || b>=p->channels || !active[a] || !active[b] || parents[a]) return 0;
        while (parents[b]) b=parents[b]-1;
        if (b==a) return 0;
        parents[a]=pair->wFather+1u;
    }
    return 1;
}

/* Resolve a reviewed slot from the family's real head. An actor's initial
 * state can be in the middle. No wire value indexes an engine array. */
#include "AI/AI_types.h"
#include "AI/AI_Struc.h"
/* I1r1 selects the blue table for the six-point guard. Match the actual
 * relocated typed operands, never an address, table size or skin label alone. */
static int oso_bast_blue_table(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstScriptAI *script;
    AI_tdstComport *first;
    AI_tdstNodeInterpret *node;
    static const unsigned char types[]={2,11,3,4,37,0,11,0,4,31,4,0,12,0,4,31,4,0,12};
    if (!obj || obj->h_3dData!=d || !d->h_InitialObjectsTable ||
        !obj->h_Brain || !obj->h_Brain->p_stMind || !obj->h_Brain->p_stMind->p_stAIModel ||
        !(script=obj->h_Brain->p_stMind->p_stAIModel->p_stScriptAIIntell) ||
        script->ulNbComport!=17 || !(first=(AI_tdstComport *)script->p_stComport) ||
        first->ucNbRules!=2 || !first->p_stRules ||
        !(node=first->p_stRules->p_stNodeInterpret)) return 0;
    for (unsigned i=0;i<sizeof types;i++)
        if (node[i].eType!=types[i] || !node[i].ucDepth) return 0;
    return node[5].uParam.ulValue==1 && node[6].uParam.ulValue==2 &&
        node[8].uParam.ulValue==94 && node[14].uParam.ulValue==94 &&
        node[9].uParam.hObjectTable==d->h_CurrentObjectsTable &&
        node[15].uParam.hObjectTable==d->h_InitialObjectsTable &&
        node[12].uParam.ulValue==6 && node[18].uParam.ulValue==9;
}

static tdstAnim3d *oso_pose_local(HIE_tdstSuperObject *so,const OsoPoseSite *p,
                                 const OsoPoseClip *clip,MS_tdxHandleTo3dData d)
{
    tdxHandleToState state;
    tdstAnim3d *anim=NULL;
    int current=0,display=0;
    if (!clip || !d || !d->h_Family || d->h_Family->otObjectFamilyType!=p->fid ||
        d->ulNumberOfChannels!=p->channels || d->h_Family->ulNumberOfChannels!=p->channels ||
        /* DoFrame consumes pending module edits that P1 cannot represent. */
        d->bAnimMatrixChanged || !d->stFrame3d.p_stArrayOfElts3d ||
        /* Pirate actions grow storage to 17 and keep it on return to 16. */
        (p==oso_pose_sites+5 && (clip->elements>d->wSizeOfArrayOfElts3d ||
            (d->stFrame3d.p_stAnim && d->stFrame3d.p_stAnim->ucMaxNumberOfElements>d->wSizeOfArrayOfElts3d))) ||
        (d->wSizeOfArrayOfElts3d!=p->capacity &&
         !(p==oso_pose_sites+5 && d->wSizeOfArrayOfElts3d==16) &&
         !(p->kind==OSO_AP_PROXY && p->capacity==16 && d->wSizeOfArrayOfElts3d==17 &&
           !strcmp(p->family,"pirate_sbire"))) ||
        !d->stFrame3d.p_stAnim || !d->h_CurrentObjectsTable ||
        d->h_InitialObjectsTable!=d->h_Family->h_DefaultObjectsTable ||
        (d->h_CurrentObjectsTable!=d->h_InitialObjectsTable &&
         (p!=oso_pose_sites+6 || !oso_bast_blue_table(so,d))) ||
        !d->h_CurrentObjectsTable->d_stObjectsTable ||
        d->h_CurrentObjectsTable->wNumberOfElement!=p->objects ||
        LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=(long)p->states) return NULL;
    state=LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
    for (unsigned i=0;i<p->states;i++) {
        if (!state || !state->p_stAnim || state->p_stAnim->d_stMorphDataArray ||
            (i==p->initial && state!=d->h_InitialState)) return NULL;
        if (i==p->states-1 && state!=LST2_M_StaticGetLastElement(&d->h_Family->hForStateArray))
            return NULL;
        if (state==d->h_CurrentState) current=1;
        if (state->p_stAnim==d->stFrame3d.p_stAnim) display=1;
        if (i==clip->slot) anim=state->p_stAnim;
        state=LST2_M_StaticGetNextElement(state);
    }
    if (state || !current || !display || !anim ||
        d->stFrame3d.uwFrameNumber>=d->stFrame3d.p_stAnim->uwNumberOfFrames ||
        d->stFrame3d.p_stAnim->ucMaxNumberOfElements>p->capacity ||
        anim->uwNumOfA3dGENERAL!=clip->id || anim->uwNumberOfFrames!=clip->frames ||
        anim->ucFrameRate!=clip->rate || anim->ucMaxNumberOfElements!=clip->elements ||
        anim->ucNumberOfEvents!=clip->events || !oso_pose_mesh(so,d)) return NULL;
    return anim;
}

static int oso_pose_identity(HIE_tdstSuperObject *so,const OsoEntity *e,const OsoPoseSite *p)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    if (!st || !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld ||
        !so->hGlobalMatrix || !so->hLocalMatrix || st->h_SuperObject!=so ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        (so->ulFlags&HIE_C_Flag_ulHidden) ||
        (st->ucMiscFlags&(7|GAM_C_Always))!=6 ||
        (st->ulCustomBits&GAM_C_CustBitNoAnimPlayer) ||
        /* A host camera can stay with P1. Only a current verified module
         * can qualify off camera; wood still rejects TooFar on both ends. */
        (p->kind!=OSO_AP_DOOR && p->kind!=OSO_AP_HATCH && (p->kind!=OSO_AP_WOOD || oso_seat()) &&
                                  (((st->ulCustomBits&GAM_C_CustBitOutOfVisibility) &&
                                    /* Bast #59: only the host may sample beyond its view.
                                     * Guest resolution retains the native visibility veto. */
                                    (p!=oso_pose_sites+6 || oso_seat()) &&
                                    (p!=oso_pose_sites+5 || (oso_seat() &&
                                    (e->pose_site!=6 || e->pose_clip<352 || e->pose_clip>357)))) ||
                                  (st->ucMiscFlags&GAM_C_TooFar))) ||
        st->otObjectPersonalType!=p->uid-1 || st->otObjectFamilyType!=p->fid ||
        st->otObjectModelType!=p->mid || st->ucPlatFormType!=p->platform ||
        _stricmp(g_stEngineStructure.szLevelName,p->level) || !oso_pose_row(p,e) ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_scene_active() || oso_team_wipe() ||
        oso_party_paused() || oso_reconnecting()) return 0;
    if (p->kind==OSO_AP_PROXY)
        return oso_replicated_enemy(so) && oso_enemy_facing(so) &&
            st->ucHitPoints==e->hp && st->ucHitPointsMax==e->maximum;
    if (oso_replicated_enemy(so)) return 0;
    if (p->kind==OSO_AP_DOOR || p->kind==OSO_AP_WOOD) return !st->ucHitPoints && !st->ucHitPointsMax;
    if (p->kind==OSO_AP_HATCH) return 1;
    return p->kind==OSO_AP_PANEL ? oso_local_puzzle(so)==OSO_PUZZLE_PANEL :
        fn_ucStandardGameGetPlatFormType(st)==1;
}

static int oso_door_shape(HIE_tdstSuperObject *,MS_tdxHandleTo3dData,tdstAnim3d *,unsigned);

static int oso_wood_observed(HIE_tdstSuperObject *,const OsoEntity *,
                             MS_tdxHandleTo3dData,tdstAnim3d *,unsigned);

static void oso_pose_sample(HIE_tdstSuperObject *so,OsoEntity *e)
{
    if (oso_seat()) return;
    for (unsigned i=0;i<OSO_POSE_SITES;i++) {
        const OsoPoseSite *p=oso_pose_sites+i;
        MS_tdxHandleTo3dData d;
        tdstAnim3d *anim;
        unsigned id,number;
        if (e->id!=p->uid || _stricmp(g_stEngineStructure.szLevelName,p->level)) continue;
        if (p->kind!=OSO_AP_PROXY && p->kind!=OSO_AP_DOOR && p->kind!=OSO_AP_WOOD) return;
        if (!oso_pose_identity(so,e,p) || !(d=M_GetMSHandle(so,3dData)) ||
            !(anim=d->stFrame3d.p_stAnim)) return;
        id=anim->uwNumOfA3dGENERAL;
        number=d->stFrame3d.uwFrameNumber+1u;
        if (oso_pose_local(so,p,oso_pose_clip(p,id,number),d)!=anim ||
            !oso_pose_layout(p,anim,number-1)) return;
        /* Publish the actual display cache, including on an unseen host.
         * Never infer a frame from the next cursor, AI, shot or timer. */
        if ((p==oso_pose_sites+5 || (p==oso_pose_sites+6 &&
             (oso_std(so)->ulCustomBits&GAM_C_CustBitOutOfVisibility))) &&
            (!d->stFrame3d.ucMatrixUpdated ||
            d->h_CurrentState->p_stAnim!=anim || (e->flags!=14 && e->flags!=46))) return;
        if (p->kind==OSO_AP_DOOR && (!d->stFrame3d.ucMatrixUpdated ||
            !oso_door_shape(so,d,anim,number-1))) return;
        if (p->kind==OSO_AP_WOOD && !oso_wood_observed(so,e,d,anim,number-1)) return;
        e->pose_site=i+1;
        e->pose_clip=id;
        e->pose_number=number;
        return;
    }
}

#ifdef RAYMAN2_REGRESS
static int oso_enemy_driven(HIE_tdstSuperObject *);
#endif
static tdstAnim3d *oso_pose_resolve(HIE_tdstSuperObject *so,const OsoEntity *e,const char *line,
                         unsigned long tick,long partial,int paired)
{
    const OsoPoseSite *p;
    MS_tdxHandleTo3dData d;
    tdstAnim3d *anim;
    if (!e->pose_site || e->pose_site>OSO_POSE_SITES || !paired || partial ||
        !line || line!=oso_world_line() || !tick || tick!=oso_snapshot_tick() ||
        !oso_snapshot_epoch() || oso_seat()<1 || oso_seat()>4 || !oso_level() ||
        oso_link_stalled() || oso_completed() || oso_encounter_held()) return 0;
    p=oso_pose_sites+e->pose_site-1;
    if (_stricmp(oso_level(),p->level) || !oso_pose_identity(so,e,p)) return 0;
    /* A 17th part and channel 20 cannot fit the generic camera cache. */
    if (p==oso_pose_sites+5) {
        const OsoPoseClip *spec=oso_pose_clip(p,e->pose_clip,e->pose_number);
        if (!spec || spec->elements>16) return NULL;
    }
#ifdef RAYMAN2_REGRESS
    if (p->kind==OSO_AP_PROXY && !oso_enemy_driven(so)) return 0;
#else
    if (p->kind==OSO_AP_PROXY) return 0;
#endif
    d=M_GetMSHandle(so,3dData);
    anim=oso_pose_local(so,p,oso_pose_clip(p,e->pose_clip,e->pose_number),d);
    if (!anim || !oso_pose_layout(p,anim,e->pose_number-1)) return 0;
    return anim;
}

/* Only combat proxies. The guest's local support and obstacle modules always
 * take the native path, including blended draws, with or without a rider. */
#include <stdint.h>
#include "PO/POStruc.h"
#include "PCS/PCSStruc.h"
extern int oso_world_transition_pending(void);
enum { OSO_VIEW_PARTS=16, OSO_VIEW_SLOTS=18 };
typedef struct {
    uintptr_t actor,world,object,animation,line;
    unsigned long tick,epoch;
    int seat;
    unsigned next,cached;
    OsoEntity row;
    POS_tdstCompletePosition local[OSO_VIEW_PARTS];
} OsoPoseRequest;
static OsoPoseRequest oso_pose_requests[OSO_POSE_CAP];
static unsigned oso_pose_bucket[32];
unsigned oso_pose_count,oso_pose_submitting;

/* Single render thread, no callbacks during interpolation. Only the active
 * private slots are pointed at this request's storage. No live node writes. */
static struct {
    HIE_tdstSuperObject nodes[OSO_VIEW_SLOTS];
    tdstAChannel channels[OSO_VIEW_SLOTS];
    POS_tdstCompletePosition drawn[OSO_VIEW_SLOTS],zoom[OSO_VIEW_PARTS];
    HIE_tdstSuperObject *module[OSO_VIEW_PARTS];
    POS_tdstCompletePosition *matrix[OSO_VIEW_PARTS];
} oso_pose_view;

#ifdef OSO_CONTACT_GUEST
extern unsigned oso_hatch_ready;
static int p542_camera(HIE_tdstSuperObject *,POS_tdstCompletePosition *);
#endif
void oso_pose_reset(void)
{
#ifdef OSO_CONTACT_GUEST
    oso_hatch_ready=0;
#endif
    if (oso_pose_count) memset(oso_pose_bucket,0,sizeof oso_pose_bucket);
    oso_pose_count=oso_pose_submitting=0;
}

static unsigned oso_pose_bin(uintptr_t actor)
{
    return (unsigned)((actor>>4)^(actor>>10))&31u;
}

static int oso_pose_draw(HIE_tdstSuperObject *so,const OsoEntity *e,const char *line,
                         unsigned long tick,long partial,int paired)
{
    OsoPoseRequest *r;
    tdstAnim3d *anim=NULL;
    unsigned bin=oso_pose_bin((uintptr_t)so);
    if (!so || !e) return 0;
    if (e->pose_site && e->pose_site<=OSO_POSE_SITES &&
        oso_pose_sites[e->pose_site-1].kind==OSO_AP_PROXY && !oso_world_transition_pending())
        anim=oso_pose_resolve(so,e,line,tick,partial,paired);
    /* A conflicting second decision cancels the first for this step. */
    for (unsigned i=0;i<oso_pose_count;i++) {
        r=oso_pose_requests+i;
        if (r->actor!=(uintptr_t)so && r->row.pose_site!=e->pose_site) continue;
        if (anim && r->actor==(uintptr_t)so && r->tick==tick && r->epoch==oso_snapshot_epoch() &&
            r->seat==oso_seat() && r->animation==(uintptr_t)anim &&
            r->row.pose_site==e->pose_site && r->row.pose_clip==e->pose_clip &&
            r->row.pose_number==e->pose_number && r->row.hp==e->hp &&
            r->row.maximum==e->maximum) return 1;
        r->tick=0;
        return 0;
    }
    if (!anim || oso_pose_count>=OSO_POSE_CAP) return 0;
    r=oso_pose_requests+oso_pose_count;
    r->actor=(uintptr_t)so;
    r->world=(uintptr_t)gp_stDynamicWorld;
    r->object=(uintptr_t)so->hLinkedObject.p_Void;
    r->animation=(uintptr_t)anim;
    r->line=(uintptr_t)line;
    r->tick=tick;
    r->epoch=oso_snapshot_epoch();
    r->seat=oso_seat();
    r->row=*e;
    r->cached=0;
    r->next=oso_pose_bucket[bin];
    oso_pose_bucket[bin]=++oso_pose_count;
    return 1;
}

/* P466 checks the key pointers. Also cover every independent vector and
 * quaternion index read by the native zero-fraction/full-key loop. */
static int oso_pose_inputs(const tdstA3dChannel *c,unsigned frame,unsigned length)
{
    const int *map=p_stFramesKF+c->ulNumOfFirstFrameKF;
    const tdstKeyFrame *a=p_stKeyFrames+map[frame],*b=a;
    if (!(a->uwMask&SEB_xMaskLastKey)) b=a+1;
    else if (a->uwMask&SEB_xTypeWrapLastKey) b=p_stKeyFrames+map[0];
    return a->uwFrameNumber<=frame && b->uwFrameNumber<length &&
        oso_pose_range(eStackVertexes,c->uwNumOfLocalPivotPos,1) &&
        oso_pose_range(eStackVertexes,a->uwNumOfPosition,1) &&
        oso_pose_range(eStackVertexes,a->uwNumOfScaleValues,1) &&
        oso_pose_range(eStackVertexes,b->uwNumOfScaleValues,1) &&
        oso_pose_range(eStackQuaternions,a->uwNumOfQuatOri,1) &&
        oso_pose_range(eStackQuaternions,b->uwNumOfQuatOri,1) &&
        oso_pose_range(eStackQuaternions,a->uwNumOfQuatSca,1) &&
        oso_pose_range(eStackQuaternions,b->uwNumOfQuatSca,1);
}

#include "GAM/Actions/CollSet.h"
/* Only fixed, two-leaf PC doors. Both native camera submissions and
 * fn_vCollideStaticCharacterWithStaticPhysicals use these very same modules.
 * No player, action, sound, switch, AI, root transform or lifetime changes. */
static int oso_door_shape(HIE_tdstSuperObject *so,MS_tdxHandleTo3dData d,
                          tdstAnim3d *anim,unsigned frame)
{
    const tdstA3dGENERAL *g=fn_p_GetA3dGENERAL(anim->uwNumOfA3dGENERAL,frame);
    const tdstOnlyFrame *f=p_stOnlyFrames+g->uwNumOfFirstOnlyFrame+frame;
    CHN_tdxHandleToChannel c=d->hFirstActiveChannel;
    MS_tdxHandleToCollSet set=M_GetMSHandle(so,CollSet);
    if ((so->ulFlags&HIE_C_Flag_NotPickable) ||
        ((tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so))->h_Dynam ||
        (set && (set->hZdrList || set->hZdrActivationList ||
        set->hZdrCurrentActivation)) || !(oso_std(so)->ulCustomBits&GAM_C_CustBitNeedModuleMatrices) ||
        d->wCurrentHieNbCouples || d->stFrame3d.p_stAngularSpeedMatrix ||
        d->stFrame3d.p_stLinearSpeedVector || g->uwNumberOfChannels!=2 ||
        f->uwHierarchyNbCouples || f->uwNumOfAngularSpeedQuat!=SEB_Invalid ||
        f->uwNumOfSpeedVector!=SEB_Invalid) return 0;
    /* oso_pose_local and oso_pose_layout have already checked array bounds,
     * channel membership, parent links, capacity and every animation stack. */
    for (unsigned j=0;j<2;j++,c=c->p_stNextActiveChannel) {
        const tdstA3dChannel *part=p_stChannels+g->uwNumOfFirstChannel+j;
        const tdstElement3d *elt=d->stFrame3d.p_stArrayOfElts3d+j;
        const tdstObjectsTableElement *entry=d->h_CurrentObjectsTable->d_stObjectsTable+j;
        unsigned index=p_stFrames[part->uwNumOfFirstFrame+f->uwNumOfSavedFrame].uwNumOfNTTO;
        HIE_tdstSuperObject *leaf;
        const PO_tdstPhysicalObject *obj;
        const tdstPhysicalCollSet *zones;
        if (part->uwChannelNumber!=j || index==SEB_Invalid ||
            (p_stNTTO[index].uwTypeOfObject&255)!=TE_GraphicObject ||
            p_stNTTO[index].ucNumberInTable!=j || p_stNTTO[index].ucTransparency!=255 ||
            !oso_pose_inputs(part,frame,g->uwNumberOfFrames) ||
            c!=d->hArrayOfChannels+j || !c->bActiveChannel || c->hZoomSupObject ||
            !(leaf=c->hSupObject) || leaf->hFatherDyn!=so || leaf->hFirstElementDyn ||
            leaf->ulTypeOfLinkedObject!=HIE_C_ulPO ||
            (leaf->ulFlags&(HIE_C_Flag_ulHidden|HIE_C_Flag_Superimposed)) ||
            elt->ucChannelNumber!=j || !elt->bf1ActiveStatus || elt->eTypeOfElement!=TE_GraphicObject ||
            elt->wElement!=j || elt->ucTransparency!=255 ||
            entry->p_stCustomZoom || entry->wTypeOfTarget!=C_wTdO_PhysicalObject ||
            !(obj=entry->h_Target) || leaf->hLinkedObject.p_Void!=obj ||
            !(zones=obj->_hCollideSet) || !zones->hZdr || zones->hZdm || zones->hZdd || zones->hZde)
            return 0;
    }
    return !c;
}

/* All reviewed custom scales are pirate object 9: a mirrored X axis.
 * Require its existing leaf and exact native local; leave backface flags alone. */
static int oso_pose_zoom(const tdstObjectsTableElement *entry,HIE_tdstSuperObject *leaf)
{
    const MTH3D_tdstVector *z=entry->p_stCustomZoom;
    const POS_tdstCompletePosition *m=leaf->hLocalMatrix;
    const MTH3D_tdstMatrix *t=&m->stTransformMatrix;
    return !leaf->hFirstElementDyn && z->xX==-1 && z->xY==1 && z->xZ==1 &&
        m->ulType==POS_C_ulCompleteMatrixFlag &&
        !m->stTranslationVector.xX && !m->stTranslationVector.xY && !m->stTranslationVector.xZ &&
        t->stCol_0.xX==-1 && !t->stCol_0.xY && !t->stCol_0.xZ &&
        !t->stCol_1.xX && t->stCol_1.xY==1 && !t->stCol_1.xZ &&
        !t->stCol_2.xX && !t->stCol_2.xY && t->stCol_2.xZ==1;
}

/* A table can exchange entries without changing the table handle. The PC
 * loader also permits an allocated collision set with all four zones empty. */
static int oso_pose_visual(const PO_tdstPhysicalObject *po)
{
    const tdstPhysicalCollSet *set=po->_hCollideSet;
    return !set || (!set->hZdm && !set->hZdd && !set->hZde && !set->hZdr);
}

static void oso_pose_project(OsoPoseRequest *r,HIE_tdstSuperObject *so,tdstAnim3d *anim,
                             POS_tdstCompletePosition *camera)
{
    MS_tdxHandleTo3dData d=M_GetMSHandle(so,3dData);
    unsigned short frame=(unsigned short)(r->row.pose_number-1);
    const tdstA3dGENERAL *g=fn_p_GetA3dGENERAL(anim->uwNumOfA3dGENERAL,frame);
    const tdstOnlyFrame *f=p_stOnlyFrames+g->uwNumOfFirstOnlyFrame+frame;
    const tdstA3dChannel *parts=p_stChannels+g->uwNumOfFirstChannel;
    CHN_tdxHandleToChannel live=d->hFirstActiveChannel;
    unsigned char parent[OSO_VIEW_SLOTS]={0},ready[OSO_VIEW_SLOTS]={0};
    unsigned n=g->uwNumberOfChannels,left=n,shown=0;
    if (!n || n>OSO_VIEW_PARTS || n!=d->stFrame3d.p_stAnim->ucMaxNumberOfElements ||
        !d->stFrame3d.ucMatrixUpdated ||
        (d->stFrame3d.p_stAnim==anim && d->stFrame3d.uwFrameNumber==frame)) return;
    for (unsigned i=0;i<n;i++) {
        unsigned slot=parts[i].uwChannelNumber;
        const tdstElement3d *elt=d->stFrame3d.p_stArrayOfElts3d+i;
        unsigned index=p_stFrames[parts[i].uwNumOfFirstFrame+f->uwNumOfSavedFrame].uwNumOfNTTO;
        const tdstNTTO *obj=index==SEB_Invalid ? NULL : p_stNTTO+index;
        unsigned type=obj ? obj->uwTypeOfObject&255u : TE_EmptyObject;
        if (slot>=OSO_VIEW_SLOTS || live!=d->hArrayOfChannels+slot ||
            elt->ucChannelNumber!=slot || !elt->bf1ActiveStatus || elt->eTypeOfElement!=type ||
            elt->ucTransparency!=(obj ? obj->ucTransparency : 0) ||
            live->hSupObject->hFatherDyn!=(live->p_stFatherChannel ?
                live->p_stFatherChannel->hSupObject : so) ||
            (live->hSupObject->ulFlags&HIE_C_Flag_Superimposed)) return;
        if (type==TE_GraphicObject) {
            const tdstObjectsTableElement *entry;
            HIE_tdstSuperObject *target=live->hZoomSupObject ? live->hZoomSupObject : live->hSupObject;
            if (!obj || elt->wElement!=obj->ucNumberInTable) return;
            entry=d->h_CurrentObjectsTable->d_stObjectsTable+elt->wElement;
            if (entry->wTypeOfTarget!=C_wTdO_PhysicalObject || !entry->h_Target ||
                !!entry->p_stCustomZoom!=!!live->hZoomSupObject ||
                target->ulTypeOfLinkedObject!=HIE_C_ulPO ||
                target->hLinkedObject.p_Void!=entry->h_Target ||
                !oso_pose_visual(entry->h_Target) ||
                (target->ulFlags&HIE_C_Flag_Superimposed) ||
                (live->hZoomSupObject && (elt->wElement!=9 ||
                 target->hFatherDyn!=live->hSupObject ||
                 live->hSupObject->ulTypeOfLinkedObject!=HIE_C_ulSuperObject ||
                 !oso_pose_zoom(entry,target)))) return;
        } else if (live->hZoomSupObject || live->hSupObject->ulTypeOfLinkedObject!=HIE_C_ulSuperObject)
            return;
        if (!r->cached) {
            if (!oso_pose_inputs(parts+i,frame,g->uwNumberOfFrames)) return;
            oso_pose_view.nodes[slot].hLocalMatrix=r->local+i;
            oso_pose_view.channels[slot].hSupObject=oso_pose_view.nodes+slot;
        }
        live=live->p_stNextActiveChannel;
    }
    if (live) return;
    if (!r->cached) {
        tdstFrame3d sample={0};
        sample.p_stAnim=anim;
        sample.uwFrameNumber=frame;
        fn_vUpdateFrameMatrix(NULL,&sample,anim,frame,1,oso_pose_view.channels);
        if (!sample.ucMatrixUpdated) return;
        r->cached=1;
    }
    for (unsigned i=0;i<f->uwHierarchyNbCouples;i++) {
        const tdstCouple *edge=p_stHierarchies+f->uwNumOfFirstHierarchyCouple+i;
        /* oso_pose_layout proved both endpoints are members of parts[]. */
        parent[edge->wChild]=(unsigned char)(edge->wFather+1);
    }
    while (left) {
        unsigned before=left;
        for (unsigned i=0;i<n;i++) {
            unsigned s=parts[i].uwChannelNumber,p=parent[s];
            if (ready[s] || (p && !ready[p-1])) continue;
            POS_fn_vMulMatrixMatrix(oso_pose_view.drawn+s,p ? oso_pose_view.drawn+p-1 : camera,r->local+i);
            ready[s]=1;
            --left;
        }
        if (left==before) return;
    }
    for (unsigned i=0;i<n;i++) {
        unsigned s=parts[i].uwChannelNumber;
        POS_tdstCompletePosition *m=oso_pose_view.drawn+s;
        HIE_tdstSuperObject *target;
        live=d->hArrayOfChannels+s;
        target=live->hZoomSupObject ? live->hZoomSupObject : live->hSupObject;
        if (target->ulTypeOfLinkedObject!=HIE_C_ulPO || !live->bActiveChannel ||
            (target->ulFlags&HIE_C_Flag_ulHidden)) continue;
        if (live->hZoomSupObject) {
            POS_fn_vMulMatrixMatrix(oso_pose_view.zoom+shown,m,target->hLocalMatrix);
            m=oso_pose_view.zoom+shown;
        }
        oso_pose_view.module[shown]=target;
        oso_pose_view.matrix[shown++]=m;
    }
    oso_pose_submitting=shown;
}

void oso_pose_camera(HIE_tdstSuperObject *so,POS_tdstCompletePosition *camera)
{
    oso_pose_submitting=0;
    if (!so || !camera) return;
#ifdef OSO_CONTACT_GUEST
    if (oso_hatch_ready && p542_camera(so,camera)) return;
#endif
    for (unsigned i=oso_pose_bucket[oso_pose_bin((uintptr_t)so)];i;) {
        OsoPoseRequest *r=oso_pose_requests+i-1;
        tdstAnim3d *anim;
        i=r->next;
        if (r->actor!=(uintptr_t)so) continue;
        if (!r->tick || r->epoch!=oso_snapshot_epoch() || r->seat!=oso_seat() ||
            r->world!=(uintptr_t)gp_stDynamicWorld || r->object!=(uintptr_t)so->hLinkedObject.p_Void ||
            r->line!=(uintptr_t)oso_world_line() || oso_world_transition_pending()) return;
        anim=oso_pose_resolve(so,&r->row,oso_world_line(),r->tick,0,1);
        if (anim && (uintptr_t)anim==r->animation) oso_pose_project(r,so,anim,camera);
        return;
    }
}

POS_tdstCompletePosition *oso_pose_module(HIE_tdstSuperObject *module)
{
    for (unsigned i=0;i<oso_pose_submitting;i++)
        if (oso_pose_view.module[i]==module) return oso_pose_view.matrix[i];
    return NULL;
}
#endif
