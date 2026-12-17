/* Ski_60 PC, after the ride, Mine and Clark readers in GameEng.c.
 * The controller can be waiting in I3 for hundreds of frames before
 * handback. Only the native successful return can arm this observation. */
#ifndef OSO_SKI_MOVIE_H
#define OSO_SKI_MOVIE_H

#if defined(OSO_SKI_VIEW_H) && defined(OSO_VIEW_H) && !defined(OSO_VIEW_TEST)
/* Leave the friend-only waypoint layout to oso_guide_watch.h. */
#include "AI/WP_Handl.h"
extern void WP_fnv_WayPoint_GetVertex(WP_tdhWayPoint,MTH3D_tdstVector *);

/* The existing Ski_60 stream has SCENE and a complete WORLD, no MOVIE
 * row. Require the actual handback and active cinematic cast together. */
static int oso_ski_cast_frame(const OsoSkiView *ride,unsigned long tick,
                              const MTH3D_tdstVector *wp,int closing)
{
    static const OsoSkiType type[]={{36,20,26},{45,26,33},{46,27,34},{47,28,35},{48,27,36}};
    static OsoEntity rows[OSO_ENTITY_CAP];
    long hp[2],count,partial;
    unsigned long stamp;
    unsigned seen=0;
    if (!oso_decode_world(oso_world_line(),rows,hp,&stamp,&count,&partial) ||
        stamp!=tick || partial || hp[0]<=0) return 0;
    for (long j=0;j<count;j++) {
        OsoEntity *e=rows+j;
        if (e->id==1) return 0;
        for (int i=0;i<5;i++) if (e->id==type[i].id) {
            char family[16],model[16];
            oso_type_label(family,type[i].family,0);
            oso_type_label(model,type[i].model,1);
            if (!strcmp(family,"_") || !strcmp(model,"_") ||
                strcmp(family,e->family) || strcmp(model,e->model) ||
                (e->flags&GAM_C_Always)) return 0;
            seen|=1u<<i;
            if (closing>0) {
                /* The proxy is retired on END_SCENE, before the party batch. */
                if (i==3 && (e->flags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_DesactivateAtAll)
                    return 0;
            } else {
                if ((e->flags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active) return 0;
                /* I14 removes the skier 40 below the handback. Account for
                 * the last coalesced ride samples and continued gravity. */
                if (!i && !(fabsf(e->pos.xX-ride->frame.xyz[0])<10 &&
                            fabsf(e->pos.xY-ride->frame.xyz[1])<10 &&
                            (closing<0 ? e->pos.xZ<ride->frame.xyz[2]-35 :
                             fabsf(e->pos.xZ+40-ride->frame.xyz[2])<5))) return 0;
                if (i==3 && !(fabsf(e->pos.xX-wp->xX)<.02f &&
                              fabsf(e->pos.xY-wp->xY)<.02f &&
                              fabsf(e->pos.xZ-wp->xZ)<4)) return 0;
            }
        }
    }
    /* After the party batch WORLD drops the retired speaker. The local
     * speaker must still be present and checked during the final hold. */
    return seen==31u || (closing==2 && seen==15u);
}

/* Pilot and passengers must independently match the actual #46 waypoint,
 * the returned host hero, and the complete active WORLD cast. */
static int oso_ski_passage_point(OsoSkiPassage *p,AI_tdstMind *m,float xyz[3])
{
    const char *field;
    WP_tdhWayPoint wp;
    MTH3D_tdstVector point;
    const float limit=10;
    float x,y,z;
    if (!m || !(field=oso_poloc_field(m,6,eDsgVarType_Float,sizeof limit)) ||
        field!=m->p_stDsgMem->p_cDsgMemBuffer+108 || memcmp(field,&limit,sizeof limit) ||
        !(field=oso_poloc_field(m,1,eDsgVarType_WayPoint,sizeof wp)) ||
        field!=m->p_stDsgMem->p_cDsgMemBuffer+88) return 0;
    memcpy(&wp,field,sizeof wp);
    if (!wp || !oso_position(1,xyz)) return 0;
    WP_fnv_WayPoint_GetVertex(wp,&point);
    x=xyz[0]-point.xX; y=xyz[1]-point.xY; z=xyz[2]-point.xZ;
    return x*x+y*y+z*z<limit*limit &&
        oso_ski_cast_frame(&p->ride,p->last,&point,p->token ? -1 : 0);
}

static int oso_ski_passage_site(OsoSkiPassage *p,HIE_tdstSuperObject *hero,float xyz[3])
{
    AI_tdstMind *m;
    if (!(p->controller=oso_ly_find(46,27,34,"MOM_thx_Ski_Fin")) ||
        !(p->proxy=oso_ly_find(47,28,35,"MOM_ray_ski60")) ||
        !(p->speaker=oso_ly_find(48,27,36,"MOM_THX_BlaBla")) ||
        !(m=oso_ly_mind(p->controller,9,120,4147,1,3)) ||
        !oso_mine_movie_mind(p->proxy,2,0,1,5,36) ||
        !oso_mine_movie_mind(p->speaker,3,0,2,15,1026) ||
        p->proxy->hFatherDyn!=gp_stInactiveDynamicWorld ||
        (oso_std(p->proxy)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll)) ||
        p->speaker->hFatherDyn!=gp_stDynamicWorld ||
        (oso_std(p->speaker)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (oso_std(p->speaker)->ulCustomBits&GAM_C_CustBitNoAI) ||
        !oso_ly_cast_link(m,3,hero) || !oso_ly_cast_link(m,4,p->proxy) ||
        !oso_ly_cast_link(m,5,p->speaker) ||
        !oso_ly_value(m,12,4143,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,6) ||
        !oso_ly_value(m,47,4139,eDsgVarType_0To255,0) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1105)) return 0;
    return oso_ski_passage_point(p,m,xyz);
}

/* Observe the native lock; never project or activate the pilot. */
static int oso_ski_cast_locked(OsoSkiPassage *p,HIE_tdstSuperObject *hero,int d8)
{
    AI_tdstMind *h,*m;
    HIE_tdstSuperObject *controller,*proxy,*speaker;
    if (!hero || !oso_std(hero) || !oso_std(hero)->ucHitPoints ||
        (oso_std(hero)->ulCustomBits&0x1a000ul)!=0x12000ul ||
        !oso_reflex(hero,3) || !(h=oso_mine_movie_mind(hero,46,0,3,115,523)) ||
        !oso_ly_value(h,8,28,eDsgVarType_Integer,d8) ||
        !(controller=oso_ly_find(46,27,34,"MOM_thx_Ski_Fin")) ||
        !(proxy=oso_ly_find(47,28,35,"MOM_ray_ski60")) ||
        !(speaker=oso_ly_find(48,27,36,"MOM_THX_BlaBla")) ||
        (p->controller && (controller!=p->controller || proxy!=p->proxy || speaker!=p->speaker)) ||
        !(m=oso_ly_mind(controller,9,120,4147,3,4)) ||
        !oso_ly_mind(proxy,2,5,36,1,2) ||
        speaker->hFatherDyn!=gp_stDynamicWorld ||
        (oso_std(speaker)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (oso_std(speaker)->ulCustomBits&GAM_C_CustBitNoAI) ||
        (!oso_mine_movie_mind(speaker,3,0,2,15,1026) && !oso_ly_mind(speaker,3,15,1026,2,3)) ||
        !oso_ly_cast_link(m,3,hero) || !oso_ly_cast_link(m,4,proxy) || !oso_ly_cast_link(m,5,speaker))
        return 0;
    p->controller=controller;
    p->proxy=proxy;
    p->speaker=speaker;
    return 1;
}

static int oso_ski_pilot_locked(OsoSkiPassage *p,HIE_tdstSuperObject *hero)
{
    return oso_ski_cast_locked(p,hero,4);
}

extern unsigned long oso_scene_visit(void);
extern int oso_scene_current(unsigned long);
extern int oso_ski_audience_epoch(void);

/* ROSTER churn invalidates every clone, even on the remaining clients.
 * The native cast is independent of those leases. Continue only the same
 * admitted shot, with the original fixed hero and still-staged audience.
 * This cannot admit a late join, revive a finished shot or bind a vote. */
static int oso_ski_continuing(const OsoSkiPassage *prior)
{
    static const OsoSkiType fixed={1,0,0};
    OsoSkiPassage shot=*prior;
    OsoSkiView *s=&shot.ride;
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO;
    unsigned long now=oso_snapshot_tick();
    unsigned live=oso_roster();
    OsoVehicleFrame zero={0};
    float xyz[3];
    int maximum;
    zero.tick=now;
    if (!oso_ski_audience_epoch() || !s->valid || !shot.playing || shot.tail ||
        !shot.token || shot.token!=oso_scene_id() ||
        !shot.visit || shot.visit!=oso_scene_visit() || !shot.last || now<shot.last || now-shot.last>30 ||
        !oso_scene_current(now) || !oso_ski_view_same(&zero,oso_vehicle_frame(now)) ||
        s->local<1 || s->local>4 || s->local!=(unsigned)oso_seat() ||
        s->pair!=oso_ski_view_60 || s->pair!=oso_ski_view_profile() || _stricmp(oso_level(),"Ski_60") ||
        s->frame.pilot!=1 || s->frame.passengers!=14 || !(live&1u) || !(live&14u) ||
        !(live&(1u<<(s->local-1))) || (live&oso_dead()) || oso_team_wipe() ||
        oso_reconnecting() || oso_party_paused() || oso_link_stalled() || oso_encounter_held() ||
        oso_control_sequence() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        g_stEngineStructure.g_hNextMainActor || s->world!=gp_stDynamicWorld ||
        shot.inactive!=gp_stInactiveDynamicWorld || s->root!=SECT_hFatherSector ||
        !shot.controller || !shot.proxy || !shot.speaker || !hero || s->adult[s->local-1]!=hero ||
        !oso_ski_view_match(hero,&fixed) || hero->hFatherDyn!=s->world ||
        (oso_std(hero)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !oso_ski_cast_locked(&shot,hero,s->local==1 ? 4 : 0)) return 0;
    shot.last=now;
    if (!oso_ski_passage_point(&shot,oso_mine_movie_mind(shot.controller,9,3,4,120,4147),xyz) ||
        !memcmp(xyz,shot.staged,sizeof xyz)) return 0;
    for (int i=0;i<4;i++) if (live&(1u<<i)) {
        if (oso_health(i+1,&maximum)<=0 || !oso_position(i+1,xyz) ||
            (i && memcmp(xyz,shot.staged,sizeof xyz))) return 0;
    }
    return 1;
}

/* Called only for a paired, confirmed RESUME before the usual reload. */
int oso_ski_view_resume(unsigned long visit)
{
    return visit && visit==oso_ski_passage.visit && oso_ski_continuing(&oso_ski_passage);
}

static int oso_ski_rebind(OsoSkiPassage *p)
{
    OsoSkiView s=p->ride;
    if (!oso_ski_continuing(p)) return 0;
    s.members=oso_roster();
    s.epoch=oso_snapshot_epoch();
    if (!s.epoch) return 0;
    for (int i=0;i<4;i++) {
        int present=s.members&(1u<<i);
        s.adult[i]=present ? oso_player_actor(i+1) : NULL;
        s.lease[i]=present ? oso_actor_generation(i+1) : 0;
        if (!present) continue;
        if (!s.lease[i] || !s.adult[i]) return 0;
        /* ACTIVE can fill in a returning seat one packet after ROSTER.
         * Do not refresh any surviving lease a second time in that epoch. */
        if (s.epoch==p->ride.epoch && (p->ride.members&(1u<<i)) &&
            (s.lease[i]!=p->ride.lease[i] || s.adult[i]!=p->ride.adult[i])) return 0;
        for (int j=0;j<i;j++) if (s.adult[j]==s.adult[i] || s.lease[j]==s.lease[i]) return 0;
    }
    if (s.adult[s.local-1]!=GAM_g_hMainCharacterSO) return 0;
    p->ride=s;
    return 1;
}

/* After dynamic treatment, before dropping the extra sector roots. The
 * normal view placement refreshes SectInfo; the next hierarchy pass keeps
 * #46 and #48 in the main sector. Only #46's script may activate #47. */
static int oso_ski_passenger_view(int seat,const float local[3])
{
    static const OsoSkiType fixed={1,0,0};
    OsoSkiPassage *p=&oso_ski_passage;
    OsoSkiView *s=&p->ride;
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO;
    unsigned long tick=oso_snapshot_tick(),token=oso_scene_id();
    const OsoVehicleFrame *f=oso_vehicle_frame(tick);
    OsoVehicleFrame off={0};
    AI_tdstMind *m;
    float xyz[3];
    int maximum;
    off.tick=tick;
    if (s->valid && (s->epoch!=oso_snapshot_epoch() ||
        (p->token && token && s->frame.passengers==14 && s->members!=oso_roster())) &&
        !oso_ski_rebind(p)) goto stop;
    if (!s->valid || seat<1 || seat>4 || s->local!=(unsigned)seat ||
        s->pair!=oso_ski_view_60 || s->pair!=oso_ski_view_profile() ||
        s->world!=gp_stDynamicWorld || p->inactive!=gp_stInactiveDynamicWorld ||
        s->root!=SECT_hFatherSector || s->epoch!=oso_snapshot_epoch() ||
        !tick || tick<=s->frame.tick || tick<p->last || !oso_scene_current(tick) ||
        !oso_ski_view_same(&off,f) || g_stEngineStructure.g_hNextMainActor ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_team_wipe() || oso_reconnecting() || oso_party_paused() || oso_link_stalled() ||
        oso_encounter_held() || oso_control_sequence() || (s->members&oso_dead()) ||
        (s->members&~oso_roster()) || oso_health(seat,&maximum)<=0 || oso_health(1,&maximum)<=0 ||
        !hero || hero!=s->adult[seat-1] || !oso_ski_view_match(hero,&fixed) ||
        hero->hFatherDyn!=s->world || !oso_std(hero)->ucHitPoints ||
        (oso_std(hero)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !(m=oso_mine_movie_mind(hero,46,0,0,115,523))) goto stop;
    int landed=seat!=1 && memcmp(local,p->staged,sizeof p->staged)!=0;
    if (seat!=1 && (landed ? (!p->tail || token) : p->batch!=0)) goto stop;
    for (int i=0;i<4;i++) if (s->members&(1u<<i)) {
        if (!s->lease[i] || s->lease[i]!=oso_actor_generation(i+1) ||
            !s->adult[i] || s->adult[i]!=oso_player_actor(i+1)) goto stop;
    }
    p->last=tick;
    if (!p->token) p->visit=oso_scene_visit();
    if (!p->visit || p->visit!=oso_scene_visit()) goto stop;
    if (seat==1) {
        /* Until the batch, every passenger must still be at the original
         * reservation. After it, all must coincide with the fixed hero. */
        int staged=1,together=1;
        if (s->members!=oso_roster() || !s->frame.passengers || s->frame.pilot!=1) goto stop;
        for (int i=1;i<4;i++) if (s->members&(1u<<i)) {
            if (!oso_position(i+1,xyz)) goto stop;
            if (memcmp(xyz,p->staged,sizeof xyz)) staged=0;
            if (memcmp(xyz,local,sizeof xyz)) together=0;
        }
        if (!p->token) {
            if (tick-s->frame.tick>8 || !staged || together) goto stop;
            if (!oso_ski_pilot_locked(p,hero)) {
                if (p->playing) goto stop;
                return 0;
            }
            if (!oso_ski_passage_point(p,oso_mine_movie_mind(p->controller,9,3,4,120,4147),xyz)) goto stop;
            p->playing=1;
            p->token = token;
            return !token;
        }
        if (token) {
            if (token!=p->token || p->tail || !staged || together) goto stop;
            return 0;
        }
        if (!p->playing || !oso_ski_pilot_locked(p,hero) || staged==together ||
            (p->batch && !together) || !hero->hGlobalMatrix) goto stop;
        const MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero));
        if (!pos || pos->xX!=local[0] || pos->xY!=local[1] || pos->xZ!=local[2]) goto stop;
        if (!p->closing) p->closing=tick;
        if (tick-p->closing>=48) goto stop;
        landed=together;
    }
    if (!p->token) {
        /* One If4 cycle of coalescing on either side of the swap. Never
         * admit a late join, a released party or a mid-movie reconnect. */
        if (tick-s->frame.tick>8) goto stop;
        if (!token) return 0;
        if (!oso_mine_movie_mind(hero,46,0,3,115,523) || !oso_reflex(hero,3) ||
            !oso_ly_value(m,8,28,eDsgVarType_Integer,0) || (oso_std(hero)->ulCustomBits&0x1a000ul) ||
            !M_GetMSHandle(hero,SectInfo) || !fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hero,SectInfo)) ||
            !oso_ski_passage_site(p,hero,xyz) || !oso_view_place(hero,xyz)) goto stop;
        p->token=token;
        return 0;
    }
    /* A single entry projection. From here the local movie owns the cast,
     * including its animation, waits, placement and native exit. */
    if ((token && (token!=p->token || p->tail)) ||
        p->controller!=oso_ly_find(46,27,34,"MOM_thx_Ski_Fin") ||
        p->proxy!=oso_ly_find(47,28,35,"MOM_ray_ski60") ||
        p->speaker!=oso_ly_find(48,27,36,"MOM_THX_BlaBla")) goto stop;
    if (!p->playing && token && oso_mine_movie_mind(p->controller,9,3,4,120,4147) &&
        oso_mine_movie_mind(p->proxy,2,1,2,5,36) && oso_reflex(hero,3) &&
        (oso_std(hero)->ulCustomBits&0x12000ul)==0x12000ul) p->playing=1;
    if (token) return 0;
    if (!p->playing || !oso_ski_cast_frame(s,tick,NULL,landed ? 2 : 1)) goto stop;
    if (landed) {
        /* A slower local I4 can still own #47 at the exact landing pose
         * when the host reunites the party. Keep the existing neutral tail
         * only while all ride members coincide there. Yield on movement,
         * unlock, or half a second of wire time, whichever comes first. */
        const MTH3D_tdstVector *pos;
        if (!hero->hGlobalMatrix ||
            !(pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero))) ||
            pos->xX!=local[0] || pos->xY!=local[1] || pos->xZ!=local[2] ||
            !oso_ly_mind(p->controller,9,120,4147,3,4) ||
            !oso_ly_mind(p->proxy,2,5,36,1,2) ||
            !oso_ly_mind(p->speaker,3,15,1026,3,2) ||
            !oso_ly_value(m,8,28,eDsgVarType_Integer,seat==1 ? 4 : 0)) goto stop;
        for (int i=0;i<4;i++) if ((s->members&(1u<<i)) &&
            (!oso_position(i+1,xyz) || memcmp(xyz,local,sizeof xyz))) goto stop;
        if (!p->batch) p->batch=tick;
        if (tick-p->batch>=30) goto stop;
    }
    p->tail=1;
    /* Local If4 phase can leave a few native steps after END_SCENE.
     * Don't put the locked hero back in the staging sector mid-cleanup. */
    if ((oso_mine_movie_mind(p->controller,9,0,4,120,4147) ||
         oso_mine_movie_mind(p->controller,9,0,8,120,4147)) &&
        oso_reflex(hero,3) && oso_mine_movie_mind(hero,46,0,3,115,523) &&
        (oso_std(hero)->ulCustomBits&0x1a000ul)==0x12000ul) return 1;
    if (oso_mine_movie_mind(p->controller,9,0,2,120,4147) &&
        ((oso_mine_movie_mind(hero,46,3,10,115,523) && oso_reflex(hero,14)) ||
         (oso_mine_movie_mind(hero,46,10,2,115,523) && oso_reflex(hero,4))) &&
        oso_ly_value(m,8,28,eDsgVarType_Integer,0) && !(oso_std(hero)->ulCustomBits&0x1a000ul))
        return 1;
stop:
    oso_ski_passage_reset();
    return 0;
}
#endif

typedef struct {
    HIE_tdstSuperObject *world,*inactive,*skier,*hero,*proxy,*actor,*speaker;
    AI_tdstMind *movie,*proxy_mind;
    uint64_t session,revision;
    unsigned long swap,token,approved;
    unsigned playing,returned;
} OsoSkiMovie;
static OsoSkiMovie oso_ski_movie;

static void oso_ski_movie_reset(void)
{
    oso_ski_movie=(OsoSkiMovie){0};
}

/* Called after oso_ski_swap validated the installed vehicle and reciprocal
 * links. I9 and I11 queue the same main, but never execute I14/r1 n19. */
void oso_ski_movie_swap(void *caller,void *next)
{
    OsoSkiRide *s=&oso_ski;
    OsoSkiMovie *p=&oso_ski_movie;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    if (p->token) return;
    oso_ski_movie_reset();
    if (s->profile!=60 || s->phase!=OSO_SKI_RETURN || !caller || caller!=s->skier ||
        !oso_visit_started || !oso_ski_bound() || oso_cut || oso_scene_id() ||
        oso_control_sequence() || !oso_ski_snapshot_pilot() ||
        caller!=oso_ly_find(36,20,26,"MIC_Ski_Rayman") ||
        !(m=oso_ly_mind(caller,14,15,59,13,14)) || !oso_ly_rule(m,1)) return;
    c=m->p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=1 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+21 || n[19].eType!=E_ti_Procedure || n[19].uId.eProcedureId!=eProc_SetMainActor ||
        n[20].eType!=E_ti_PersoRef || n[20].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->hero))
        return;
    p->world=s->world;
    p->inactive=gp_stInactiveDynamicWorld;
    p->hero=s->hero;
    p->skier=s->skier;
    p->session=s->session;
    p->revision=s->revision;
    p->swap=s->swap;
}

static int oso_ski_movie_landing(void)
{
    OsoSkiMovie *p=&oso_ski_movie;
    OsoSkiRide *s=&oso_ski;
    return p->world && p->world==s->world && p->inactive==gp_stInactiveDynamicWorld &&
           p->session==s->session && p->revision==s->revision && p->swap==s->swap &&
           p->hero==s->hero && p->hero==g_stEngineStructure.g_hMainActor && p->skier==s->skier &&
           s->profile==60 && s->phase==OSO_SKI_LANDING && oso_ski_bound() &&
           oso_clark_ready() && !oso_entry_actor && oso_campaign_survivors();
}

/* Reserve Enter throughout I4, I8 and the return. Never let a late vote
 * turn into a general keyboard burst on another actor. */
static unsigned long oso_ski_movie_prompt(void)
{
    unsigned long t=oso_ski_movie.token;
    return t && t==oso_cut && t==oso_scene_id() && oso_movie_actor==46 &&
           !oso_cut_group && !oso_scene_destination ? t : 0;
}

static int oso_ski_movie_cast(void)
{
    OsoSkiMovie *p=&oso_ski_movie;
    AI_tdstMind *m=p->movie;
    if (!p->actor || p->actor!=oso_ly_find(46,27,34,"MOM_thx_Ski_Fin") ||
        !m || m!=oso_ly_mind(p->actor,9,120,4147,3,4) ||
        !p->proxy || p->proxy!=oso_ly_find(47,28,35,"MOM_ray_ski60") ||
        !p->proxy_mind || p->proxy_mind!=oso_ly_mind(p->proxy,2,5,36,1,2) ||
        !p->speaker || p->speaker!=oso_ly_find(48,27,36,"MOM_THX_BlaBla") ||
        !oso_mine_movie_mind(p->speaker,3,0,0,15,1026) ||
        !oso_ly_cast_link(m,3,p->hero) || !oso_ly_cast_link(m,4,p->proxy) ||
        !oso_ly_cast_link(m,5,p->speaker) || !oso_ly_value(m,12,4143,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,6) ||
        !oso_ly_value(m,47,4139,eDsgVarType_0To255,0) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1105) ||
        (oso_std(p->hero)->ulCustomBits&0x12000ul)!=0x12000ul || !oso_reflex(p->hero,3) ||
        !oso_mine_movie_mind(p->hero,46,10,3,115,523)) return 0;
    for (int i=0;i<6;i++) if (!oso_ly_text(m,15,120,i,20126+i)) return 0;
    return 1;
}

/* JustPressedBut only. The second branch still tests d93 + 1000 ms
 * itself. Recheck the live decision until the interpreter actually leaves
 * I4. Guest Enter votes via oso_view_keys; it cannot locally skip #46. */
long oso_ski_movie_button(void *actor,void *entry,void *next,long native)
{
    OsoSkiMovie *p=&oso_ski_movie;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    const tdstArray *plan;
    unsigned i;
    if (!actor || !entry || !oso_scene_id() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_60") ||
        !IPT_g_hInputStructure.d_stEntryElementArray || IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        !oso_ski_fixed(actor,46,27,34)) return native;
    if (oso_seat()) return 0;
    if (!p->token) return native;
    if (actor!=p->actor || p->playing!=4 || !oso_ski_movie_prompt() ||
        !oso_ski_movie_landing() || !oso_ski_movie_cast() || !oso_ly_rule(p->movie,2)) return 0;
    plan=(const tdstArray *)oso_poloc_field(p->movie,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    if (!plan || (const char *)plan!=p->movie->p_stDsgMem->p_cDsgMemBuffer+2356 ||
        plan->eType!=eDsgVarType_Text || plan->ucMaxSize!=5 || plan->d_ArrayElement[0].lValue!=20132)
        return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=6 || !c->p_stRules || !(n=c->p_stRules[1].p_stNodeInterpret)) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        !oso_campaign_page_vote(p->token)) return 0;
    p->approved=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

static int oso_ski_movie_released(unsigned from,unsigned to,unsigned reflex)
{
    HIE_tdstSuperObject *hero=oso_ski_movie.hero;
    AI_tdstMind *m=oso_mine_movie_mind(hero,46,from,to,115,523);
    return m && oso_ly_value(m,8,28,eDsgVarType_Integer,0) && oso_reflex(hero,reflex) &&
           (oso_std(hero)->ucMiscFlags&GAM_C_Active) && !(oso_std(hero)->ulCustomBits&0x12000ul);
}

static int oso_ski_movie_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoSkiMovie *p=&oso_ski_movie;
    AI_tdstMind *m;
    if (!oso_director_map_equal(r->level,"Ski_60")) return 0;
    if (p->token && r->reflex && r->from==14 && actor==g_stEngineStructure.g_hMainActor) {
        /* Never fall through to the generic R14 exit. The controller must
         * already have returned I10/R14 to this hero and reached I2. */
        if (p->returned && r->to==4 && r->actor==1 && !r->family && !r->model &&
            oso_ski_movie_prompt() && oso_ski_movie_landing() &&
            p->actor==oso_ly_find(46,27,34,"MOM_thx_Ski_Fin") &&
            p->movie==oso_mine_movie_mind(p->actor,9,p->playing,2,120,4147) &&
            oso_ski_movie_released(10,2,4)) {
            strcpy(r->event,"END_SCENE");
            oso_dispatch(r);
            if (!oso_cut) {
                oso_movie_actor=0;
                oso_ski_movie_reset();
            }
        }
        return 1;
    }
    if (r->reflex || (r->actor!=46 && r->actor!=47)) return 0;
    if (r->actor==47) {
        if (!p->token && p->world) {
            if (!actor || p->proxy || !oso_ski_movie_landing() || oso_cut || oso_scene_id() ||
                r->family!=28 || r->model!=35 || count!=2 || r->from!=1 || r->to!=2 ||
                actor!=oso_ly_find(47,28,35,"MOM_ray_ski60") ||
                !(m=oso_ly_mind(actor,2,5,36,1,2)) || !oso_ly_rule(m,1) ||
                !(p->actor=oso_ly_find(46,27,34,"MOM_thx_Ski_Fin")) ||
                !(p->movie=oso_ly_mind(p->actor,9,120,4147,1,3))) {
                oso_ski_movie_reset();
            } else {
                p->proxy=actor;
                p->proxy_mind=m;
            }
        }
        return 0;
    }
    /* Own #46 only. A different OLD_THX, a reviewed exit or a guest
     * must never gain or lose a scene from this controller's edges. */
    if (!p->world || !actor || actor!=p->actor || r->family!=27 || r->model!=34 || count!=9 ||
        r->group || r->event[0] || r->destination[0] || !oso_ski_movie_landing() ||
        actor!=oso_ly_find(46,27,34,"MOM_thx_Ski_Fin") ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to)) || m!=p->movie) {
        if (!p->token) oso_ski_movie_reset();
        return 1;
    }
    if (p->token) {
        if (!oso_ski_movie_prompt() || p->returned || r->from!=p->playing) return 1;
        if (r->from==4 && r->to==8 && oso_ly_rule(m,2) && p->approved &&
            p->approved==g_stEngineStructure.stEngineTimer.ulTrameNumber) p->playing=8;
        else if (r->to==2 && (r->from==4 || r->from==8) &&
                 oso_ly_rule(m,r->from==4 ? 3 : 2) && oso_ski_movie_released(3,10,14))
            p->returned=1;
        return 1;
    }
    p->speaker=oso_ly_find(48,27,36,"MOM_THX_BlaBla");
    if (r->from==3 && r->to==4 && oso_ly_rule(m,1) && !oso_movie_actor && !oso_cut &&
        !oso_scene_id() && !oso_scene_destination && oso_ski_movie_cast()) {
        oso_movie_actor=46;
        strcpy(r->event,"SCENE");
        oso_dispatch(r);
        if (oso_cut && oso_cut==oso_scene_id()) {
            p->token=oso_cut;
            p->playing=4;
            return 1;
        }
        oso_movie_actor=0;
    }
    oso_ski_movie_reset();
    return 1;
}
#endif
