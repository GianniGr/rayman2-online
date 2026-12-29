/* PC GameEng.c, after Ly, Morb and Mine. Reuse their fixed-object, AI and
 * bounded DSG readers. The script owns all locks, commands, bits and exits. */
#ifndef OSO_CLARK_MOVIE_H
#define OSO_CLARK_MOVIE_H
#include "oso_movie_audience.h"

typedef struct {
    long id,family,model;
    const char *name;
} OsoClarkActor;

typedef struct {
    const char *level;
    OsoClarkActor thx,speaker,proxy,partner;
    int key,plan,plans,caption,pages,first,holds;
} OsoClarkProfile;

static const OsoClarkProfile oso_clark_profiles[]={
    {"Rodeo_40",{103,37,49,"SDZ_THX_ClarkDeb"},{102,37,48,"SDZ_BlaBla_ClarkDeb"},
     {106,38,50,"SDZ_RayDum"},{107,39,51,"SDZ_ClarkDum"},1101,20323,10,232,12,4,5},
    {"Rodeo_40",{104,37,49,"SDZ_THX_ClarkFin"},{105,37,48,"SDZ_BlaBla_ClarkFin"},
     {110,38,50,"SDZ_RayDumFin"},{107,39,51,"SDZ_ClarkDum"},1102,20334,11,244,6,0,0},
    {"Ski_10",{74,23,31,"MOM_OLD_THX2"},{75,23,34,"MOM_THX_BlaBla2"},
     {73,25,33,"MOM_RaySki10bis"},{71,28,37,"MOM_JanoC_ski10"},1189,20162,9,119,8,1,6},
    {"Ski_10",{77,23,31,"MOM_OLD_THX3"},{80,23,34,"MOM_THX_BlaBla3"},
     {78,25,33,"MOM_RayJano3"},{79,28,37,"MOM_JanoC_Jano3"},1123,20210,9,140,9,0,0},
    {"Ski_10",{68,23,31,"MOM_OLD_THX"},{70,23,34,"MOM_THX_BlaBla"},
     {69,25,33,"MOM_RaySki10"},{71,28,37,"MOM_JanoC_ski10"},1121,20157,4,115,4,0,0}
};
enum { OSO_CLARK_74=2, OSO_CLARK_68=4,
       OSO_CLARK_COUNT=sizeof oso_clark_profiles/sizeof oso_clark_profiles[0] };

typedef struct {
    HIE_tdstSuperObject *world,*inactive,*actor;
    AI_tdstMind *movie;
    unsigned from;
} OsoClarkInit;

typedef struct {
    HIE_tdstSuperObject *world,*inactive,*gate,*actor,*other,*ray,*contact;
    AI_tdstMind *hero;
    void *wp;
    unsigned long frame,approved,owner[4],connection[4];
    uint64_t lease[4];
    unsigned mask,seat,returned;
} OsoClarkSki;

static struct {
    OsoClarkInit init[OSO_CLARK_COUNT],bound;
    OsoClarkSki ski;
    const OsoClarkProfile *p;
    HIE_tdstSuperObject *ray,*speaker,*proxy,*partner;
    AI_tdstMind *reader;
    unsigned long token;
    int page,showing,answered,invalid,skip;
    OsoGuestSwitch received;
    HIE_tdstSuperObject *guest_world;
    unsigned walls;
} oso_clark_movie;

static void oso_clark_movie_reset(void)
{
    memset(&oso_clark_movie,0,sizeof oso_clark_movie);
}

static HIE_tdstSuperObject *oso_clark_find(const OsoClarkActor *spec)
{
    return oso_ly_find(spec->id,spec->family,spec->model,spec->name);
}

static int oso_clark_bit(unsigned key)
{
    unsigned word;
    return oso_world_cell_value((key-1)/32,&word) ? (int)((word>>((key-1)%32))&1u) : -1;
}

/* Mirror only the selector on the native route. In particular 1101 does
 * not exclude another first movie, and 1122 does not choose Ski's THX. */
static int oso_clark_route(long id,unsigned from)
{
    switch (id) {
    case 103: return from==6 && oso_clark_bit(1123)==0;
    case 104: return from==6 && oso_clark_bit(1123)==1 &&
                     oso_clark_bit(1172)==0 && oso_clark_bit(1171)==0;
    case 68:  return from==3 && oso_clark_bit(1101)==0;
    case 74:  return oso_clark_bit(1101)==1 &&
                     ((from==3 && oso_clark_bit(1189)==0) || (from==9 && oso_clark_bit(1189)==1));
    case 77:  return from==6 && oso_clark_bit(1120)==1 && oso_clark_bit(1123)==0;
    }
    return 0;
}

static int oso_clark_ready(void)
{
    return oso_visit_started && oso_director_host() && !oso_outer && !oso_final_group &&
           oso_stage==OSO_ENCOUNTER_IDLE && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu &&
           !oso_party_paused() && !oso_reconnecting() && !oso_life_wiped() &&
           !g_stEngineStructure.g_hNextMainActor;
}

static HIE_tdstSuperObject *oso_clark_ray(void)
{
    HIE_tdstSuperObject *so=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    return st && st->h_SuperObject==so && !st->otObjectPersonalType &&
           !st->otObjectFamilyType && !st->otObjectModelType &&
           !(st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ? so : NULL;
}

static int oso_clark_visit(const OsoClarkInit *s,const OsoClarkProfile *p)
{
    return p && oso_visit_started && s->world && s->world==gp_stDynamicWorld &&
           s->inactive && s->inactive==gp_stInactiveDynamicWorld &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,p->level) && oso_director_host();
}

static int oso_clark_owns(void)
{
    const OsoClarkProfile *p=oso_clark_movie.p;
    return p && oso_clark_movie.token && oso_cut==oso_clark_movie.token &&
           oso_scene_id()==oso_cut && oso_movie_actor==p->thx.id &&
           !oso_cut_group && !oso_scene_destination;
}

/* #68 has timed captions but needs an exact, eligible I4r2 skip poll. */
static unsigned long oso_clark_movie_prompt(void)
{
    return oso_clark_owns() && (oso_clark_movie.p->holds || oso_movie_actor==68) &&
           oso_clark_visit(&oso_clark_movie.bound,oso_clark_movie.p) ? oso_cut : 0;
}

static int oso_clark_cast(void)
{
    const OsoClarkProfile *p=oso_clark_movie.p;
    OsoClarkInit *s=&oso_clark_movie.bound;
    AI_tdstMind *m=s->movie;
    HIE_tdstSuperObject *gate=s->actor;
    const char *field;
    const tdstArray *partners;
    int i;
    if (p->thx.id==74 || p->thx.id==68) gate=oso_ly_find(72,29,38,"MOM_ski10");
    if (p->thx.id==77) gate=oso_ly_find(76,29,39,"MOM_Jano3");
    /* #72 and #76 can already have called KillPerso(Me). Their fixed
     * wrappers, not active AI or a new message, are the d2 identities. */
    if (!gate || !oso_clark_movie.ray || oso_clark_movie.ray!=oso_clark_ray() ||
        (oso_std(oso_clark_movie.ray)->ulCustomBits&0x12000ul)!=0x12000ul ||
        s->actor!=oso_clark_find(&p->thx) || !m ||
        (s->from==6 && !(oso_std(gate)->ulCustomBits&GAM_C_CustBitAIUser1)) ||
        m!=oso_ly_mind(s->actor,9,120,4147,s->from,4) ||
        oso_clark_movie.speaker!=oso_clark_find(&p->speaker) ||
        oso_clark_movie.proxy!=oso_clark_find(&p->proxy) ||
        !oso_clark_movie.partner || oso_clark_movie.partner!=oso_clark_find(&p->partner) ||
        !oso_ly_cast_link(m,2,gate) || !oso_ly_cast_link(m,3,oso_clark_movie.ray) ||
        !oso_ly_cast_link(m,4,oso_clark_movie.proxy) || !oso_ly_cast_link(m,5,oso_clark_movie.speaker) ||
        !oso_ly_value(m,12,4143,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,p->plans) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,p->key) ||
        !oso_ly_value(m,115,4113,eDsgVarType_Boolean,p->thx.id!=77 && p->thx.id!=68)) return 0;
    field=oso_poloc_field(m,0,eDsgVarType_PersoArray,offsetof(tdstArray,d_ArrayElement)+sizeof(void *));
    partners=(const tdstArray *)field;
    if (field!=m->p_stDsgMem->p_cDsgMemBuffer || partners->eType!=eDsgVarType_Perso ||
        partners->ucMaxSize!=20 ||
        memcmp(&partners->d_ArrayElement[0],&oso_clark_movie.partner,sizeof(void *))) return 0;
    for (i=0;i<p->plans;i++)
        if (!oso_ly_text(m,15,104+4*sizeof(void *),i,p->plan+i)) return 0;
    return 1;
}

static int oso_clark_wait(void)
{
    const OsoClarkProfile *p=oso_clark_movie.p;
    int page=oso_clark_movie.page;
    return page>=p->first && page<p->first+p->holds;
}

static void oso_clark_caption(void *actor,const OsoRule *r,unsigned long count)
{
    const OsoClarkProfile *p=oso_clark_movie.p;
    AI_tdstMind *m;
    int page=oso_clark_movie.page;
    if (!actor || actor!=oso_clark_movie.speaker || actor!=oso_clark_find(&p->speaker) ||
        r->family!=p->speaker.family || r->model!=p->speaker.model || count!=3 ||
        !(m=oso_ly_mind(actor,3,15,1026,r->from,r->to)) ||
        (oso_clark_movie.reader && m!=oso_clark_movie.reader)) goto invalid;
    if (r->from==1 && r->to==2 && !oso_clark_movie.reader && !page) return;
    if (r->from==2 && r->to==3 && oso_ly_rule(m,1) && !oso_clark_movie.showing &&
        page<p->pages && oso_ly_value(m,8,1025,eDsgVarType_0To255,page) &&
        oso_ly_text(m,0,0,page,p->caption+page)) {
        oso_clark_movie.reader=m;
        oso_clark_movie.showing=1;
        oso_clark_movie.answered=0;
        return;
    }
    if (r->from==3 && r->to==2 && oso_ly_rule(m,2) && oso_clark_movie.showing &&
        oso_clark_movie.answered==oso_clark_wait() &&
        oso_ly_value(m,8,1025,eDsgVarType_0To255,page+1)) {
        ++oso_clark_movie.page;
        oso_clark_movie.showing=0;
        return;
    }
invalid:
    oso_clark_movie.invalid=1;
}

static void oso_clark_finish(OsoRule *r)
{
    if (!oso_clark_owns()) return;
    strcpy(r->event,"END_SCENE");
    oso_dispatch(r);
    if (!oso_cut) {
        oso_movie_actor=0;
        oso_clark_movie_reset();
    }
}

/* Morb's seat reader excludes dead, unbound, aliased and recycled heroes. */
extern float fn_xDistanceBetweenPersoAndWP(HIE_tdstSuperObject *,void *);

static int oso_clark_wp(AI_tdstMind *m,unsigned i,unsigned offset,void *wp)
{
    const char *f=oso_poloc_field(m,i,eDsgVarType_WayPoint,sizeof wp);
    return wp && f && f==m->p_stDsgMem->p_cDsgMemBuffer+offset && !memcmp(f,&wp,sizeof wp);
}

static int oso_clark_radius(AI_tdstMind *m,unsigned i,unsigned offset,float radius)
{
    const char *f=oso_poloc_field(m,i,eDsgVarType_Float,sizeof radius);
    return f && f==m->p_stDsgMem->p_cDsgMemBuffer+offset && !memcmp(f,&radius,sizeof radius);
}

static AI_tdstNodeInterpret *oso_clark_nodes(AI_tdstMind *m,unsigned rule,unsigned count)
{
    AI_tdstComport *c;
    if (!rule || rule>count || !oso_ly_rule(m,rule)) return NULL;
    c=g_p_stIntelligence->p_stCurrentComport;
    return c->ucNbRules==count && c->p_stRules ? c->p_stRules[rule-1].p_stNodeInterpret : NULL;
}

static float oso_clark_nearest_wp(void *wp,unsigned *winner)
{
    unsigned seat,eligible=oso_campaign_live(1)&~oso_fresh_clones();
    float best=MTH_C_InfinitPlus;
    for (seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,eligible);
        float d;
        if (!hero) continue;
        d=fn_xDistanceBetweenPersoAndWP(hero,wp);
        if (d>=0 && d<best) {
            best=d;
            if (winner) *winner=seat;
        }
    }
    return best;
}

/* #72 is allowed to retire. Require its actual selection and the same
 * fixed wrappers, not a live selector or the 1121 playback receipt. */
static int oso_clark_ski_selected(void *actor,AI_tdstMind *m)
{
    OsoClarkSki *s=&oso_clark_movie.ski;
    return s->world && s->world==gp_stDynamicWorld && s->inactive==gp_stInactiveDynamicWorld &&
           actor==s->actor && s->ray==oso_clark_ray() && oso_clark_route(68,3) &&
           s->gate==oso_ly_find(72,29,38,"MOM_ski10") &&
           (oso_std(s->gate)->ulCustomBits&GAM_C_CustBitAIUser1) &&
           s->other==oso_clark_find(&oso_clark_profiles[OSO_CLARK_74].thx) &&
           (oso_std(s->other)->ulCustomBits&GAM_C_CustBitNoAI) &&
           oso_ly_cast_link(m,2,s->gate) && oso_ly_cast_link(m,3,s->ray) &&
           oso_clark_wp(m,1,88,s->wp) && oso_clark_radius(m,6,108,15.f) &&
           oso_ly_value(m,49,2384,eDsgVarType_Integer,1121) &&
           oso_ly_value(m,115,4113,eDsgVarType_Boolean,0);
}

static int oso_clark_ski_connections(unsigned long *voters)
{
    OsoClarkSki *s=&oso_clark_movie.ski;
    return oso_movie_connections(s->ray,oso_clark_movie.token,&s->mask,s->owner,s->lease,s->connection,voters);
}

/* The selector and the actual movie can be far apart. Sample the live
 * relay independently at each successful distance test. */
static int oso_clark_ski_sample(unsigned seat)
{
    OsoClarkSki *s=&oso_clark_movie.ski;
    s->mask=oso_active_roster();
    if (!seat || !(s->mask&(1u<<(seat-1)))) return 0;
    memset(s->connection,0,sizeof s->connection);
    for (unsigned i=0;i<4;i++) {
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
    }
    return oso_clark_ski_connections(NULL);
}

static int oso_clark_ski_start(void)
{
    OsoClarkSki *s=&oso_clark_movie.ski;
    AI_tdstMind *m=oso_clark_movie.bound.movie,*speaker,*proxy;
    const tdstArray *skip;
    /* I3r1 P88 may suspend for one frame after locking the fixed hero.
     * Recheck the winning lease, not a new nearest body after placement. */
    if (!s->seat || !s->frame || g_stEngineStructure.stEngineTimer.ulTrameNumber-s->frame>1 ||
        oso_entry_actor || oso_cut_group || !oso_clark_ski_selected(oso_clark_movie.bound.actor,m) ||
        !oso_clark_ski_connections(NULL) ||
        s->contact!=oso_morb_hero(s->seat,oso_campaign_survivors()&~oso_fresh_clones()) ||
        !(s->hero=oso_mine_movie_mind(s->ray,46,0,0,115,523)) ||
        !(proxy=oso_mine_movie_mind(oso_clark_movie.proxy,2,0,0,14,72)) ||
        !oso_ly_link(proxy,3,12,s->actor) || !(oso_std(oso_clark_movie.proxy)->ucMiscFlags&GAM_C_Active) ||
        !(speaker=oso_mine_movie_mind(oso_clark_movie.speaker,3,0,0,15,1026)) ||
        !oso_ly_value(m,47,4139,eDsgVarType_0To255,0) ||
        !oso_ly_value(m,83,4128,eDsgVarType_0To255,0)) return 0;
    for (unsigned i=0;i<4;i++) if (!oso_ly_text(speaker,0,0,i,115+i)) return 0;
    skip=(const tdstArray *)oso_poloc_field(m,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    return (const char *)skip==m->p_stDsgMem->p_cDsgMemBuffer+2356 &&
           skip->eType==eDsgVarType_Text && skip->ucMaxSize==5 && skip->d_ArrayElement[0].lValue==20161;
}

/* E104 sets d110, restores fixed Ray I10/R14 and clears the lock. The
 * controller reaches I2 before Ray's material selector restores control. */
static int oso_clark_ski_return(unsigned intel,unsigned reflex)
{
    OsoClarkSki *s=&oso_clark_movie.ski;
    AI_tdstMind *m=oso_clark_movie.bound.movie;
    return oso_clark_movie_prompt() && !oso_clark_movie.invalid && !oso_life_wiped() &&
           !g_stEngineStructure.g_hNextMainActor &&
           s->actor==oso_clark_find(&oso_clark_movie.p->thx) && s->ray==oso_clark_ray() &&
           m==oso_mine_movie_mind(s->actor,9,oso_clark_movie.skip ? 8 : 4,2,120,4147) &&
           oso_ly_cast_link(m,3,s->ray) && oso_ly_value(m,49,2384,eDsgVarType_Integer,1121) &&
           s->hero==oso_mine_movie_mind(s->ray,46,intel==10 ? 0 : 10,intel,115,523) &&
           oso_reflex(s->ray,reflex) && oso_ly_value(s->hero,8,28,eDsgVarType_Integer,0) &&
           (oso_std(s->ray)->ucMiscFlags&GAM_C_Active) && !(oso_std(s->ray)->ulCustomBits&0x12000ul);
}

/* After EDGE, before reviewed/shared fallback. A d1 waypoint takes I3,
 * or I9 on a replay (the separate JustPressed #21 stays native). */
static int oso_clark_movie_edge(void *actor,OsoRule *r,unsigned long count)
{
    const OsoClarkProfile *p;
    OsoClarkInit *s;
    AI_tdstMind *m;
    unsigned i;
    if (r->reflex && r->from==14 && oso_clark_movie.token &&
        oso_clark_movie.p->thx.id==68 && actor==g_stEngineStructure.g_hMainActor) {
        if (oso_clark_movie.ski.returned && actor==oso_clark_movie.ray && count==16 &&
            r->actor==1 && !r->family && !r->model && !r->group && !r->event[0] && !r->destination[0] &&
            oso_director_map_equal(r->level,"Ski_10") &&
            ((r->to==4 && oso_clark_ski_return(2,4)) || (r->to==15 && oso_clark_ski_return(39,15))))
            oso_clark_finish(r);
        return 1;
    }
    if (r->reflex)
        return oso_clark_owns() && r->from==14 && actor==oso_clark_movie.ray &&
               oso_clark_visit(&oso_clark_movie.bound,oso_clark_movie.p);
    if (oso_clark_movie_prompt() && oso_clark_movie.p->holds && r->actor==oso_clark_movie.p->speaker.id &&
        oso_director_map_equal(r->level,oso_clark_movie.p->level)) {
        oso_clark_caption(actor,r,count);
        return 1;
    }
    for (i=0;i<OSO_CLARK_COUNT;i++) {
        p=oso_clark_profiles+i;
        if (p->thx.id==r->actor && oso_director_map_equal(r->level,p->level)) break;
    }
    if (i==OSO_CLARK_COUNT) return 0;
    s=&oso_clark_movie.init[i];
    if (!actor || !oso_visit_started || !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,p->level) ||
        count!=9 || r->family!=p->thx.family || r->model!=p->thx.model ||
        r->group || r->event[0] || r->destination[0] || actor!=oso_clark_find(&p->thx) ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to))) return 1;
    if (oso_clark_movie.token) {
        s=&oso_clark_movie.bound;
        if (p!=oso_clark_movie.p || actor!=s->actor || m!=s->movie ||
            !oso_clark_visit(s,p) || !oso_clark_owns()) return 1;
        if (p->thx.id==68) {
            OsoClarkSki *ski=&oso_clark_movie.ski;
            if (!oso_clark_movie.skip && r->from==4 && r->to==8 && oso_ly_rule(m,2) &&
                ski->approved && ski->approved==g_stEngineStructure.stEngineTimer.ulTrameNumber) {
                unsigned long before[4];
                memcpy(before,ski->connection,sizeof before);
                if (ski->mask==oso_active_roster() && oso_clark_ski_connections(NULL) &&
                    !memcmp(before,ski->connection,sizeof before)) oso_clark_movie.skip=1;
            } else if (r->to==2 && (oso_clark_movie.skip ? r->from==8 && oso_ly_rule(m,2) :
                                                        r->from==4 && oso_ly_rule(m,3)) &&
                     oso_ly_value(m,83,4128,eDsgVarType_0To255,oso_clark_movie.skip ? 0 : 3) &&
                     oso_ly_value(m,96,2520,eDsgVarType_Integer,104) &&
                     oso_ly_value(m,110,2608,eDsgVarType_Integer,1) && oso_clark_ski_return(10,14))
                ski->returned=1;
            return 1;
        }
        if (!p->holds && r->from==4 && r->to==8 && oso_ly_rule(m,2)) oso_clark_movie.skip=1;
        if (r->to==2 && (oso_clark_movie.skip ? r->from==8 && oso_ly_rule(m,2) :
                                                r->from==4 && oso_ly_rule(m,3))) oso_clark_finish(r);
        return 1;
    }
    if (r->from==1) {
        memset(s,0,sizeof *s);
        if (oso_ly_rule(m,4) && (p->thx.id==74 ? r->to==3 || r->to==9 :
                                p->thx.id==68 ? r->to==3 && oso_clark_ski_selected(actor,m) : r->to==6)) {
            s->world=gp_stDynamicWorld;
            s->inactive=gp_stInactiveDynamicWorld;
            s->actor=actor;
            s->movie=m;
            s->from=r->to;
        }
        return 1;
    }
    if (r->to!=4 || r->from!=s->from || actor!=s->actor || m!=s->movie ||
        !oso_clark_visit(s,p) || !oso_ly_rule(m,1) || !oso_clark_route(r->actor,s->from) ||
        oso_cut || oso_scene_id() || oso_movie_actor || oso_scene_destination ||
        !oso_clark_ready() || !oso_campaign_survivors()) return 1;
    oso_clark_movie.bound=*s;
    memset(s,0,sizeof *s);
    oso_clark_movie.p=p;
    oso_clark_movie.ray=oso_clark_ray();
    oso_clark_movie.speaker=oso_clark_find(&p->speaker);
    oso_clark_movie.proxy=oso_clark_find(&p->proxy);
    oso_clark_movie.partner=oso_clark_find(&p->partner);
    if (!oso_clark_cast() || (p->thx.id==68 && !oso_clark_ski_start())) return 1;
    oso_movie_actor=r->actor;
    strcpy(r->event,"SCENE");
    oso_dispatch(r);
    if (oso_cut && oso_scene_id()==oso_cut) oso_clark_movie.token=oso_cut;
    else oso_movie_actor=0;
    return 1;
}

/* #68 has no held pages. Never send a vote to Space, or use guest Enter
 * as an approval. Keep the two original replay/time predicates intact. */
static long oso_clark_ski_skip(void *actor,void *entry,void *next)
{
    extern int oso_campaign_bound_vote(unsigned long,int (*)(unsigned long *));
    OsoClarkSki *s=&oso_clark_movie.ski;
    AI_tdstMind *m=oso_clark_movie.bound.movie;
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (oso_seat() || !oso_clark_movie_prompt() || oso_movie_actor!=68 || actor!=s->actor ||
        oso_clark_movie.skip || oso_clark_movie.invalid || !oso_clark_ready() || !oso_campaign_survivors() ||
        !oso_clark_cast() || !oso_clark_ski_selected(actor,m) || !(n=oso_clark_nodes(m,2,6))) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        oso_clark_bit(1188)!=(i==106)) return 0;
    if (i==8) {
        if (oso_clark_bit(1121)!=1 || !oso_ly_value(m,11,4144,eDsgVarType_Boolean,1)) return 0;
    } else {
        unsigned long then,now=GAM_g_ulAccumulatedTime;
        const char *time=oso_poloc_field(m,93,eDsgVarType_Integer,sizeof then);
        if (!oso_ly_value(m,119,4112,eDsgVarType_Boolean,0) ||
            time!=m->p_stDsgMem->p_cDsgMemBuffer+2512) return 0;
        memcpy(&then,time,sizeof then);
        if ((now>=then ? now-then : then-now)<1000) return 0;
    }
    if (!oso_campaign_bound_vote(oso_cut,oso_clark_ski_connections)) return 0;
    s->approved=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

long oso_clark_movie_button(void *actor,void *entry,void *next,int just,long native)
{
    const OsoClarkProfile *p=oso_clark_movie.p;
    AI_tdstMind *m=oso_clark_movie.reader,*movie=oso_clark_movie.bound.movie;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int page=oso_clark_movie.page;
    unsigned long token;
    if (just && actor && entry && IPT_g_hInputStructure.d_stEntryElementArray &&
        IPT_g_hInputStructure.ulNumberOfEntryElement>20 &&
        entry==IPT_g_hInputStructure.d_stEntryElementArray+20 &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_10") &&
        (oso_seat() || oso_director_host()) && actor==oso_clark_find(&oso_clark_profiles[OSO_CLARK_68].thx))
        return oso_clark_ski_skip(actor,entry,next);
    if (!actor || !oso_clark_movie.token || !p || !p->holds || !entry ||
        !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=(just ? 20u : 21u) ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+(just ? 20 : 21) ||
        !oso_clark_visit(&oso_clark_movie.bound,p)) return native;
    if (just) return actor==oso_clark_movie.bound.actor ? 0 : native;
    if (actor!=oso_clark_movie.speaker) return native;
    if (!(token=oso_clark_movie_prompt()) || !oso_clark_ready() || !oso_campaign_survivors() ||
        oso_clark_movie.invalid || !oso_clark_movie.showing || oso_clark_movie.answered ||
        !oso_clark_wait() || !oso_clark_route(p->thx.id,oso_clark_movie.bound.from) ||
        !oso_clark_cast() || !m || m!=oso_ly_mind(actor,3,15,1026,2,3) || !oso_ly_rule(m,1) ||
        !oso_ly_value(m,8,1025,eDsgVarType_0To255,page) ||
        !oso_ly_value(m,9,1024,eDsgVarType_Boolean,1) ||
        !oso_ly_text(m,0,0,page,p->caption+page)) return 0;
    /* d83 indexes d15. Ski requests 120 in plan 20163, BEFORE its first
     * /E102: in 20164. d91 need not be set when a speaker starts polling. */
    if (!oso_ly_value(movie,83,4128,eDsgVarType_0To255,p->thx.id==103 ? 6 : 2) &&
        !(p->thx.id==74 && page==1 && oso_ly_value(movie,83,4128,eDsgVarType_0To255,1))) return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+39 || n[37].eType!=E_ti_Condition || n[37].uId.eCondId!=eCond_PressedBut ||
        n[38].eType!=E_ti_Button || n[38].uId.hInputAction!=entry ||
        !oso_campaign_page_vote(token)) return 0;
    oso_clark_movie.answered=1;
    return 1;
}

static void oso_clark_movie_flush(void)
{
    OsoRule end={0};
    if (!oso_clark_movie.token) return;
    if (!oso_clark_owns()) {
        oso_clark_movie_reset();
        return;
    }
    if (oso_movie_actor==68) {
        OsoClarkSki *s=&oso_clark_movie.ski;
        /* Director teardown owns cancellation. A wipe is not a native
         * END_SCENE and must not emit one against an unrelated EDGE. */
        if (oso_life_wiped() || !oso_clark_visit(&oso_clark_movie.bound,oso_clark_movie.p))
            oso_clark_movie.invalid=1;
        s->mask&=oso_active_roster()|1u;
        for (unsigned i=1;i<4;i++)
            if (s->owner[i]!=oso_owner_id(i)) s->mask&=~(1u<<i);
        return;
    }
    if (oso_director_host() && (oso_life_wiped() ||
        !oso_clark_visit(&oso_clark_movie.bound,oso_clark_movie.p))) {
        end.actor=oso_movie_actor;
        oso_clark_finish(&end);
    }
}

static int oso_clark_free(void)
{
    return !oso_cut && !oso_movie_actor && !oso_scene_id() && !oso_entry_actor &&
           oso_clark_ready() && oso_clark_ray()!=NULL;
}

/* #109 removes Clark on 1172, but keeps him on a 1171-only revisit.
 * d49=1102 is a movie receipt, not the selector. No cached world, seat,
 * waypoint or cut token crosses a sector rebuild or same-map arrival. */
static int oso_clark_return(void)
{
    return oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_40") &&
           oso_clark_free() && oso_clark_bit(1123)==1 && oso_clark_bit(1172)==0;
}

static AI_tdstMind *oso_clark_body(HIE_tdstSuperObject *so,unsigned long *phase)
{
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    if (!so || !so->hGlobalMatrix || so->hFatherDyn!=gp_stDynamicWorld ||
        so!=oso_ly_find(53,23,30,"OLP_Clark") || !(st=oso_std(so)) ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always|GAM_C_TooFar))!=GAM_C_Active ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_mine_movie_mind(so,6,0,0,7,36)) || m->p_stReflex ||
        m->p_stIntelligence->p_stCurrentSchedule ||
        !oso_comport_id(*m->p_stIntelligence->p_p_stScriptAI,m->p_stIntelligence->p_stCurrentComport,
                        phase) || !*phase || *phase>6) return NULL;
    return m;
}

typedef struct {
    OsoClarkActor actor;
    int radius,key;
} OsoClarkWall;
static const OsoClarkWall oso_clark_walls[]={
    {{55,24,31,"OLP_Mur_Clarkable"},5,1171},
    {{62,24,31,"OLP_Mur_Clarkable_2"},7,1172}
};

static const OsoClarkWall *oso_clark_wall(MS_tdxHandleToStandardGame st)
{
    if (!st || st->otObjectFamilyType!=24 || st->otObjectModelType!=31) return NULL;
    return st->otObjectPersonalType==54 ? oso_clark_walls :
           st->otObjectPersonalType==61 ? oso_clark_walls+1 : NULL;
}

static int oso_clark_linked(const OsoClarkWall *w,HIE_tdstSuperObject *wall,
                            AI_tdstMind *m,HIE_tdstSuperObject *clark)
{
    MS_tdxHandleToStandardGame st;
    return wall==oso_clark_find(&w->actor) && wall->hGlobalMatrix &&
           clark && clark==oso_ly_find(53,23,30,"OLP_Clark") && clark->hGlobalMatrix &&
           (st=oso_std(clark)) && !(st->ucMiscFlags&GAM_C_DesactivateAtAll) &&
           oso_mine_movie_mind(clark,6,0,0,7,36) &&
           oso_clark_radius(m,0,0,(float)w->radius) && oso_ly_link(m,1,4,clark) &&
           oso_ly_value(m,2,8,eDsgVarType_Integer,w->key);
}

/* DistanceToPerso(d1): only reject a misbound operand. Never pass a hero
 * to the wall or manufacture a distance. In plan 20343, #107 signal 21
 * places the real (temporarily disabled) #53 at #55 BEFORE signal 98.
 * Signal 75 opens #55 by a different path with no contact requirement. */
int oso_clark_wall_reject(void *actor,void *origin,void *target,void *next)
{
    const OsoClarkWall *w;
    HIE_tdstSuperObject *dummy;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    if (!actor || !(w=oso_clark_wall(oso_std(actor))) || !oso_visit_started ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_40") ||
        !oso_director_host() || !(m=oso_ly_mind(actor,2,3,12,1,2)) ||
        !(n=oso_clark_nodes(m,1,1)) || next!=n+4) return 0;
    if (origin!=actor || n[1].eType!=1 || n[1].uParam.lValue!=6 ||
        n[2].eType!=3 || n[2].uParam.lValue!=3 ||
        n[3].eType!=11 || n[3].uParam.lValue!=1 ||
        n[4].eType!=11 || n[4].uParam.lValue!=0 ||
        !oso_clark_linked(w,actor,m,target)) return 1;
    if (oso_std(target)->ucMiscFlags&GAM_C_Active) return 0;
    /* A sector-culled actor is still activable. Only #107's temporary
     * deactivation clears both flags. Its signal mailbox resets each poll. */
    return w->key!=1171 || (oso_std(target)->ucMiscFlags&GAM_C_Activable) ||
           !(dummy=oso_ly_find(107,39,51,"SDZ_ClarkDum")) ||
           !(m=oso_ly_mind(dummy,2,5,20,1,2)) ||
           !oso_ly_link(m,2,8,actor) || !oso_ly_link(m,4,16,target);
}

/* Passive evidence at the successful native setter. Do not conflate an
 * incoming bit, #107's skip and either of the two physical wall reads. */
void oso_clark_written(void *actor,void *next,void *mind,unsigned array,unsigned long index,int state)
{
    HIE_tdstSuperObject *so=actor,*clark,*wall;
    const OsoClarkWall *w;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    float square;
    if (!oso_trace || !so || !oso_visit_started || !state || array!=42 ||
        (index!=1170 && index!=1171) || !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_40") ||
        !mind || mind!=oso_temple_mind(oso_credit_world()) || oso_clark_bit(index+1)!=1 ||
        !(st=oso_std(so)) || !(clark=oso_ly_find(53,23,30,"OLP_Clark"))) return;
    w=oso_clark_wall(st);
    if (w && w->key==index+1 && (m=oso_ly_mind(so,2,3,12,1,2)) &&
        (n=oso_clark_nodes(m,1,1)) && next==n+12 &&
        !oso_clark_wall_reject(so,so,clark,n+4) &&
        (square=oso_morb_square(so,clark))>=0 && MTH_fn_fSquareRootOpt(square)<w->radius) {
        fprintf(oso_trace,"CLARK %lu CONTACT %ld %d %.6g\n",
                g_stEngineStructure.stEngineTimer.ulTrameNumber,w->actor.id,w->key,
                MTH_fn_fSquareRootOpt(square));
    } else if (index==1170 && so==oso_ly_find(107,39,51,"SDZ_ClarkDum") &&
        (m=oso_ly_mind(so,2,5,20,1,2)) && (n=oso_clark_nodes(m,1,1)) && next==n+242 &&
        oso_ly_value(m,0,0,eDsgVarType_Integer,75) &&
        (wall=oso_clark_find(&oso_clark_walls[0].actor)) && oso_ly_link(m,2,8,wall) &&
        oso_ly_link(m,4,16,clark)) {
        fprintf(oso_trace,"CLARK %lu SKIP 107 1171 75\n",g_stEngineStructure.stEngineTimer.ulTrameNumber);
    }
}

/* Native sector insertion still owns initial activation. Retain only
 * already-running actors for a living guest, never kill/disable overrides.
 * The return movie can temporarily disable #53; #55 must still poll d1. */
static int oso_clark_guest(void)
{
    unsigned live=oso_campaign_live(1)&~oso_fresh_clones(),seat;
    for (seat=2;seat<=4;seat++) if (oso_morb_hero(seat,live)) return 1;
    return 0;
}

/* A vacant template cannot supply a lead when the only guest is a fresh
 * clone. Defer just a fresh, hero-dependent rule, never an action resume. */
#if defined(OSO_DIRECTOR_H) && defined(RAYMAN2_REGRESS)
static int oso_poloc_cleanup(void *,void *);
#endif
int oso_clark_defer(void *actor,void *root)
{
#if defined(OSO_DIRECTOR_H) && defined(RAYMAN2_REGRESS)
    if (oso_poloc_cleanup(actor,root)) return 1;
#endif
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    unsigned long phase;
    unsigned live;
    if (!so || !(st=oso_std(so)) || st->otObjectPersonalType!=52 || !oso_clark_return() ||
        !(m=oso_clark_body(so,&phase)) || (phase!=4 && phase!=6) || !root ||
        root!=oso_clark_nodes(m,1,phase==4 ? 1 : 2)) return 0;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    return !oso_morb_hero(1,live) && !oso_clark_guest();
}

int oso_clark_keep(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    const OsoClarkWall *w;
    unsigned long phase;
    AI_tdstMind *m;
    if (!so || !(st=oso_std(so)) || (st->otObjectPersonalType!=52 && !oso_clark_wall(st)) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_40") ||
        !oso_clark_ready() || oso_clark_bit(1123)!=1 || oso_clark_bit(1172)!=0 ||
        !oso_clark_guest()) return 0;
    if (st->otObjectPersonalType==52)
        return oso_clark_free() && oso_clark_body(so,&phase)!=NULL;
    w=oso_clark_wall(st);
    if (oso_clark_bit(w->key)!=0 || (!oso_clark_free() &&
        !(w->key==1171 && oso_clark_owns() && oso_movie_actor==104 &&
          oso_clark_visit(&oso_clark_movie.bound,oso_clark_movie.p)))) return 0;
    m=oso_ly_mind(so,2,3,12,1,2);
    if (!m) m=oso_ly_mind(so,2,3,12,1,1);
    return m && oso_clark_linked(w,so,m,oso_ly_find(53,23,30,"OLP_Clark"));
}

/* During ClearDynamicHierarchy the registered World may already have
 * left the active list. Resolve all three BEFORE the first isolation. */
static void oso_clark_retain(HIE_tdstSuperObject **keep)
{
    HIE_tdstSuperObject *so;
    unsigned i;
    if (!oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_40") ||
        !oso_visit_started || !oso_director_host()) return;
    for (i=0;i<3;i++) {
        so=i ? oso_clark_find(&oso_clark_walls[i-1].actor) : oso_ly_find(53,23,30,"OLP_Clark");
        if (oso_clark_keep(so)) keep[i]=so;
    }
}

/* A guest already in I2 missed the I1 startup check. The view applies
 * CELLS after AI; the next poll may have advanced the tick. Re-evaluate
 * ONLY that wall's own native I1 predicate and pose on an applied receipt.
 * The client's independent Clark simulation is never a contact source. */
void oso_clark_applied(unsigned long tick,unsigned long epoch,int seat,unsigned route,unsigned walls)
{
    oso_clark_movie.received=(OsoGuestSwitch){tick,epoch,seat};
    oso_clark_movie.guest_world=gp_stDynamicWorld;
    /* World d42: 1123 in word 35; 1171 and 1172 in word 36. */
    oso_clark_movie.walls=(route&(1u<<2)) ? walls&((1u<<18)|(1u<<19)) : 0;
}

void *oso_clark_wall_tree(void *actor,void *root)
{
    HIE_tdstSuperObject *so=actor,*world;
    AI_tdstMind *m;
    AI_tdstComport *init;
    AI_tdstNodeInterpret *n,*r;
    OsoGuestSwitch f=oso_clark_movie.received;
    const OsoClarkWall *w;
    int seat;
    unsigned i;
    static const unsigned char types[]={0,3,2,23,11,11,0,4,24,4,12,12,0,4,24,8};
    static const unsigned char depth[]={1,2,3,4,4,3,1,2,3,2,3,3,1,2,3,0};
    static const int values[]={0,248,12,-1,42,2,8,73,-1,174,17,1,9,73,-1,0};
    if (!so || !(w=oso_clark_wall(oso_std(so))) || !(seat=oso_seat()) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Rodeo_40") ||
        !(m=oso_ly_mind(so,2,3,12,1,2)) || !(r=oso_clark_nodes(m,1,1)) ||
        root!=r) return root;
    if (seat<1 || seat>4 || seat!=f.seat || seat!=oso_view_slot || so!=oso_clark_find(&w->actor) ||
        !oso_view_actors[seat-1] || oso_view_actors[seat-1]!=oso_player_actor(seat) ||
        !f.tick || f.tick>oso_snapshot_tick() || !f.epoch || f.epoch!=oso_snapshot_epoch() ||
        gp_stDynamicWorld!=oso_clark_movie.guest_world || !oso_level() ||
        !oso_director_map_equal(oso_level(),"Rodeo_40") || oso_scene_id() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_reconnecting() || oso_life_wiped() ||
        !(oso_clark_movie.walls&(1u<<((w->key-1)%32))) ||
        !oso_ly_value(m,2,8,eDsgVarType_Integer,w->key) ||
        !oso_clark_radius(m,0,0,(float)w->radius) ||
        !oso_ly_link(m,1,4,oso_ly_find(53,23,30,"OLP_Clark")) ||
        !(world=oso_credit_world())) return NULL;
    init=m->p_stIntelligence->p_stPrevComport;
    if (init->ucNbRules!=2 || !init->p_stRules || !(n=init->p_stRules[0].p_stNodeInterpret)) return NULL;
    n+=11;
    for (i=0;i<16;i++)
        if (n[i].ucDepth!=depth[i] || n[i].eType!=types[i] ||
            (values[i]>=0 && n[i].uParam.lValue!=values[i])) return NULL;
    return n[3].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(world) &&
           n[8].uParam.p_stEngObjValue && n[8].uParam.p_stEngObjValue==r[15].uParam.p_stEngObjValue &&
           n[14].uParam.p_stEngObjValue ? n : NULL;
}

/* I1 sets UnseenFrozenAnimPlayer. I2r5 additionally sets UnseenFrozen
 * while I5 waits for #117.d5 -> #53 bit 28. Let the original turns and
 * wait finish outside P1's camera, without changing bit 12 or mechanics. */
int oso_clark_unseen(void *actor,int animation)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    unsigned long phase;
    unsigned long flags=GAM_C_CustBitOutOfVisibility|GAM_C_CustBitUnseenFrozenAnimPlayer;
    if (!so || !(st=oso_std(so)) || st->otObjectPersonalType!=52 ||
        (st->ulCustomBits&flags)!=flags || (st->ulCustomBits&GAM_C_CustBitNoAnimPlayer) ||
        !oso_clark_return() || !oso_clark_body(so,&phase) || phase<4 || !oso_clark_guest()) return 0;
    if (phase==5) {
        HIE_tdstSuperObject *button=oso_ly_find(117,42,55,"OLP_Switch_Porte");
        AI_tdstMind *m=oso_mine_movie_mind(button,6,0,0,7,22);
        return (st->ulCustomBits&GAM_C_CustBitUnseenFrozen) && m && oso_ly_link(m,5,16,so);
    }
    return animation && !(st->ulCustomBits&GAM_C_CustBitUnseenFrozen);
}

/* ia_dnm.c visibility exception only. The caller still enforces NoAI,
 * protection, distance culling and the ordinary mechanics visibility test. */
int oso_clark_movie_due(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    const char *field;
    void *wp;
    long id;
    unsigned long flags=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility|
                        GAM_C_CustBitUsesTransparencyZone;
    if (oso_clark_unseen(actor,0)) return 1;
    if (!so || !(st=oso_std(so)) || (st->ulCustomBits&(flags|GAM_C_CustBitNoAI))!=flags ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll|GAM_C_TooFar))!=GAM_C_Active ||
        so->hFatherDyn!=gp_stDynamicWorld ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_10")) return 0;
    id=st->otObjectPersonalType+1;
    if (id==70 || id==75 || id==80)
        return oso_clark_owns() && so==oso_clark_movie.speaker &&
               oso_clark_visit(&oso_clark_movie.bound,oso_clark_movie.p) &&
               oso_clark_ready() && oso_campaign_survivors() && oso_clark_cast() &&
               oso_mine_movie_mind(so,3,0,0,15,1026)!=NULL;
    if (id==76)
        return oso_clark_ready() && !oso_cut && !oso_scene_id() && oso_clark_ray() &&
               oso_campaign_survivors() && oso_clark_route(77,6) &&
               so==oso_ly_find(76,29,39,"MOM_Jano3") &&
               (oso_ly_mind(so,2,3,6,1,1) || oso_ly_mind(so,2,3,6,1,2));
    if (id!=72 || !oso_clark_free() || oso_clark_bit(1101)<0 ||
        so!=oso_ly_find(72,29,38,"MOM_ski10")) return 0;
    m=oso_ly_mind(so,2,7,25,1,1);
    if (!m) {
        m=oso_ly_mind(so,2,7,25,1,2);
        if (!m || !oso_ly_value(m,6,24,eDsgVarType_Boolean,oso_clark_bit(1101))) return 0;
    }
    field=oso_poloc_field(m,4,eDsgVarType_WayPoint,sizeof wp);
    if (!field || field!=m->p_stDsgMem->p_cDsgMemBuffer+16 ||
        !oso_ly_link(m,0,0,oso_clark_ray()) || !oso_clark_radius(m,3,12,25.0f)) return 0;
    memcpy(&wp,field,sizeof wp);
    return wp && oso_clark_nearest_wp(wp,NULL)<25.0f;
}

/* In I4 a nearby bystander fails the FIRST test. Prefer the nearest
 * eligible hero satisfying BOTH strict tests, then nearest for waiting,
 * facing and I6's opposite (<8) test. All reads use the same ordering;
 * the original interpreter still evaluates both comparisons and actions. */
static HIE_tdstSuperObject *oso_clark_escort(HIE_tdstSuperObject *so,void *next,void *wp)
{
    HIE_tdstSuperObject *best=NULL,*ray=oso_clark_ray();
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    unsigned long phase;
    unsigned eligible,seat;
    int leading=0;
    void *point=NULL;
    float least=MTH_C_InfinitPlus;
    if (!ray || !oso_clark_return() || !(m=oso_clark_body(so,&phase)) || phase<4) return NULL;
    n=oso_clark_nodes(m,g_ucNRule,phase==4 ? 1 : 2);
    if (!n) return NULL;
    if (phase==4) {
        const char *f=oso_poloc_field(m,1,eDsgVarType_WayPoint,sizeof point);
        if (!f || f!=m->p_stDsgMem->p_cDsgMemBuffer+4 ||
            n[2].eType!=1 || n[2].uParam.lValue!=7 ||
            n[5].eType!=13 || n[5].uParam.lValue!=0x40c00000 ||
            n[6].eType!=1 || n[6].uParam.lValue!=7 ||
            n[7].eType!=2 || n[7].uParam.lValue ||
            n[10].eType!=12 || n[10].uParam.lValue!=5) return NULL;
        memcpy(&point,f,sizeof point);
        if (!point) return NULL;
    }
    if (wp) {
        if (phase!=4 || next!=n+15 || n[11].eType!=2 || n[11].uParam.lValue!=24 ||
            n[12].eType!=E_ti_PersoRef || n[12].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(ray) ||
            n[13].eType!=3 || n[13].uParam.lValue!=17 || n[14].eType!=11 || n[14].uParam.lValue!=1 ||
            !oso_clark_wp(m,1,4,wp)) return NULL;
    } else {
        int angle=(phase==4 && next==n+82) || (phase==5 && g_ucNRule==1 && next==n+8) ||
                  (phase==6 && g_ucNRule==2 && (next==n+12 || next==n+77));
        int literal=phase==4 && next==n+10;
        if (!angle && !literal && !(phase==4 && next==n+5) &&
            !(phase==6 && g_ucNRule==1 && next==n+7)) return NULL;
        n=(AI_tdstNodeInterpret *)next-2;
        if (n->eType!=3 || n->uParam.lValue!=(angle ? 2 : 3) ||
            (literal ? n[1].eType!=E_ti_PersoRef ||
                       n[1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(ray) :
                       n[1].eType!=0 || n[1].uParam.lValue!=12)) return NULL;
    }
    eligible=oso_campaign_live(1)&~oso_fresh_clones();
    for (seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,eligible);
        float square,d;
        int ahead=0;
        if (!hero) continue;
        square=oso_morb_square(so,hero);
        if (!(square>=0 && square<MTH_C_InfinitPlus)) continue;
        if (point) {
            d=MTH_fn_fSquareRootOpt(square);
            ahead=d>6.0f && d+5.0f>fn_xDistanceBetweenPersoAndWP(hero,point);
        }
        if (ahead>leading || (ahead==leading && square<least)) {
            leading=ahead;
            least=square;
            best=hero;
        }
    }
    return best;
}

void *oso_clark_movie_target(void *actor,void *origin,void *target,void *next)
{
    MS_tdxHandleToStandardGame st;
    HIE_tdstSuperObject *hero;
    if (actor && origin==actor && target && target==g_stEngineStructure.g_hMainActor &&
        (st=oso_std(actor)) && st->otObjectPersonalType==52 &&
        (hero=oso_clark_escort(actor,next,NULL))) return hero;
    return target;
}

/* Use the engine's C27 report reader, including its missing-report case.
 * #49 only wakes #38. At F17 require both predicates on one current body;
 * a parked Ray's ground and an airborne guest's range cannot combine. */
extern int oso_g20_supported(void *);

static unsigned oso_mine_board_guest(void *board,AI_tdstMind *m,AI_tdstMind *gate,void *wp,
                                     float *distance,unsigned long gen[4])
{
    static const uint32_t point[]={0xc2f5c668,0x422d54cf,0x420b589e,0x41200000};
    OsoMineMovie *s=&oso_mine_movie;
    const char *initial;
    unsigned live,seat=0;
    float best=15.f;
    if (!m || !gate || !oso_mine_movie_playing() || s->token || oso_cut || oso_movie_actor ||
        oso_scene_id() || oso_scene_destination || oso_cut_group ||
        !oso_ly_link(gate,0,0,board) || !oso_ly_link(gate,1,4,oso_mine_movie_find(39,21,29,0)) ||
        !oso_ly_link(gate,2,8,s->ship) || !oso_mine_movie_cast_ready(m,0,0) ||
        !oso_clark_wp(m,1,88,wp) || !(initial=m->p_stDsgMem->p_cDsgMemBufferInit) ||
        memcmp(initial+88,&wp,sizeof wp) || memcmp(wp,point,sizeof point) ||
        !oso_clark_radius(m,6,108,15.f)) return 0;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    for (unsigned i=2;i<=4;i++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(i,live);
        float d;
        if (!hero || (oso_std(hero)->ulCustomBits&0x12000ul)) continue;
        d=fn_xDistanceBetweenPersoAndWP(hero,wp);
        if (d>=0 && d<best && oso_g20_supported(hero)) {
            seat=i;
            best=d; /* Strict improvement keeps the lower seat on ties. */
        }
    }
    if (!seat || !oso_mine_movie_bindings(gen) || !gen[seat-1]) return 0;
    *distance=best;
    return seat;
}

/* #49 I2r1 n19, before Cond.c's null-report return. Leave a true native
 * C27 alone. #38 may have NoAI set precisely because this gate was false. */
int oso_mine_board_ground(void *actor,void *origin,void *next,long *out)
{
    OsoMineMovie *s=&oso_mine_movie;
    HIE_tdstSuperObject *board;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *gate,*m;
    AI_tdstNodeInterpret *n;
    const char *field;
    void *wp;
    float d;
    unsigned long gen[4];
    if (!origin || origin!=s->ray || s->token || !actor || !out ||
        !(st=oso_std(actor)) || st->otObjectPersonalType!=48 ||
        !oso_mine_movie_visit() || actor!=oso_mine_movie_find(49,23,34,1) ||
        !(gate=oso_ly_mind(actor,3,3,12,1,2)) || !(n=oso_clark_nodes(gate,1,2)) ||
        next!=n+20 || n[17].eType!=2 || n[17].ucDepth!=5 || n[17].uParam.lValue!=24 ||
        n[18].eType!=E_ti_PersoRef || n[18].ucDepth!=6 ||
        n[19].eType!=1 || n[19].ucDepth!=6 || n[19].uParam.lValue!=27 ||
        origin!=oso_mine_movie_find(1,0,0,0) ||
        n[18].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->ray) ||
        oso_g20_supported(origin) || !(board=oso_mine_movie_find(38,20,28,0))) return 0;
    /* #49 can disable #38 before its first I1->3. Wake only; registration
     * still requires the director to witness the real I1r4 transition. */
    if (s->board && board!=s->board) return 0;
    m=oso_mine_movie_mind(board,9,s->board ? 1 : 0,s->board ? 3 : 1,120,4147);
    if (!m || !(field=oso_poloc_field(m,1,eDsgVarType_WayPoint,sizeof wp))) return 0;
    memcpy(&wp,field,sizeof wp);
    if (!oso_mine_board_guest(board,m,gate,wp,&d,gen)) return 0;
    *out=1;
    return 1;
}

/* #38 I3r1 F17. Keep P1's own valid approach (including a tie) native.
 * Only this sample can bind a guest for the director's I3->4 recheck. */
static int oso_mine_board_waypoint(void *actor,void *origin,void *wp,void *next,float *out)
{
    OsoMineMovie *s=&oso_mine_movie;
    AI_tdstMind *m,*gate;
    AI_tdstNodeInterpret *n;
    unsigned seat,live;
    unsigned long gen[4];
    if (actor!=s->board || origin!=s->ray || !oso_mine_movie_visit() || s->token ||
        !(m=oso_ly_mind(actor,9,120,4147,1,3)) || !(n=oso_clark_nodes(m,1,1)) ||
        next!=n+6 || n[0].eType!=0 || n[0].uParam.lValue!=3 ||
        n[1].eType!=1 || n[1].uParam.lValue!=6 || n[2].eType!=2 || n[2].uParam.lValue!=24 ||
        n[3].eType!=11 || n[3].uParam.lValue!=3 || n[4].eType!=3 || n[4].uParam.lValue!=17 ||
        n[5].eType!=11 || n[5].uParam.lValue!=1 || n[6].eType!=11 || n[6].uParam.lValue!=6)
        return 0;
    s->seat=0;
    live=oso_campaign_live(1);
    if ((live&1u) && (!(live&14u) || (oso_g20_supported(origin) &&
        fn_xDistanceBetweenPersoAndWP(origin,wp)<15.f))) return 0;
    *out=MTH_C_InfinitPlus;
    if (actor!=oso_mine_movie_find(38,20,28,1)) return 1;
    gate=oso_ly_mind(oso_mine_movie_find(49,23,34,1),3,3,12,1,2);
    seat=oso_mine_board_guest(actor,m,gate,wp,out,gen);
    if (seat) {
        s->seat=seat;
        s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->owner=oso_owner_id(seat-1);
        s->lease=oso_actor_generation(seat);
        s->connection=gen[seat-1];
        s->contact=oso_player_actor(seat);
    }
    return 1;
}

int oso_clark_movie_waypoint(void *actor,void *origin,void *wp,void *next,float *out)
{
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    OsoClarkSki *ski=&oso_clark_movie.ski;
    HIE_tdstSuperObject *movie=NULL,*other=NULL;
    unsigned cursor,seat=0;
    int gate,route;
    if (!actor || !wp || !out || !next || !origin || origin!=g_stEngineStructure.g_hMainActor ||
        !(st=oso_std(actor)) || g_ucNRule!=1) return 0;
    if (st->otObjectPersonalType==37)
        return oso_mine_board_waypoint(actor,origin,wp,next,out);
    if (st->otObjectPersonalType==52) {
        HIE_tdstSuperObject *hero=oso_clark_escort(actor,next,wp);
        if (!hero) return 0;
        *out=fn_xDistanceBetweenPersoAndWP(hero,wp);
        return 1;
    }
    gate=st->otObjectPersonalType==71;
    if ((!gate && st->otObjectPersonalType!=73 && st->otObjectPersonalType!=67) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_10") ||
        !oso_clark_free() || (route=oso_clark_bit(1101))<0) return 0;
    if (gate) {
        if (actor!=oso_ly_find(72,29,38,"MOM_ski10") || !(m=oso_ly_mind(actor,2,7,25,1,2)) ||
            !oso_ly_link(m,0,0,origin) || !oso_ly_value(m,6,24,eDsgVarType_Boolean,route) ||
            !oso_clark_wp(m,4,16,wp) || !oso_clark_radius(m,3,12,25.0f)) return 0;
        cursor=route ? 7 : 35;
        if (!route) {
            static const uint32_t point[]={0x42cf24ec,0x4323d72e,0x414e24c4,0x41200000};
            const char *initial=m->p_stDsgMem->p_cDsgMemBufferInit;
            movie=oso_clark_find(&oso_clark_profiles[OSO_CLARK_68].thx);
            other=oso_clark_find(&oso_clark_profiles[OSO_CLARK_74].thx);
            if (!oso_ly_link(m,1,4,other) || !oso_ly_link(m,2,8,movie) ||
                !(oso_std(movie)->ulCustomBits&GAM_C_CustBitNoAI) ||
                !initial || memcmp(initial+16,&wp,sizeof wp) || memcmp(wp,point,sizeof point)) return 0;
        }
    } else {
        unsigned index=route ? OSO_CLARK_74 : OSO_CLARK_68;
        OsoClarkInit *s=oso_clark_movie.init+index;
        const OsoClarkProfile *p=oso_clark_profiles+index;
        if (actor!=s->actor || actor!=oso_clark_find(&p->thx) ||
            !oso_clark_visit(s,p) || !oso_clark_route(p->thx.id,s->from) ||
            !(m=oso_ly_mind(actor,9,120,4147,1,s->from)) || m!=s->movie ||
            !oso_ly_cast_link(m,2,oso_ly_find(72,29,38,"MOM_ski10")) ||
            !oso_ly_cast_link(m,3,origin) || !oso_clark_wp(m,1,92-sizeof(void *),wp) ||
            !oso_clark_radius(m,6,92+4*sizeof(void *),15.0f) ||
            (!route && !oso_clark_ski_selected(actor,m))) return 0;
        cursor=s->from==9 ? 7 : 6;
    }
    /* F17 at #72 n5 / n33, then independently at #74 or #68.
     * JustPressed(21), ZDM, Ray.d16, HP and all positioning stay native. */
    n=oso_clark_nodes(m,1,1);
    if (!n || next!=n+cursor) return 0;
    n=(AI_tdstNodeInterpret *)next-5;
    if (n[0].eType!=1 || n[0].uParam.lValue!=6 || n[1].eType!=2 || n[1].uParam.lValue!=24 ||
        n[2].eType!=11 || n[2].uParam.lValue!=(gate ? 0 : 3) ||
        n[3].eType!=3 || n[3].uParam.lValue!=17 || n[4].eType!=11 ||
        n[4].uParam.lValue!=(gate ? 4 : 1) || n[5].eType!=11 || n[5].uParam.lValue!=(gate ? 3 : 6))
        return 0;
    if (gate && !route && (n[6].eType!=1 || n[6].uParam.lValue!=4 ||
        n[7].eType!=11 || n[7].uParam.lValue!=6 || n[8].eType!=12 || n[8].uParam.lValue)) return 0;
    *out=oso_clark_nearest_wp(wp,&seat);
    if (!route && gate) {
        *ski=(OsoClarkSki){0};
        if (*out<25.f) {
            ski->ray=origin;
            if (!oso_clark_ski_sample(seat)) {
                *out=MTH_C_InfinitPlus;
                return 1;
            }
            ski->world=gp_stDynamicWorld;
            ski->inactive=gp_stInactiveDynamicWorld;
            ski->gate=actor;
            ski->actor=movie;
            ski->other=other;
            ski->wp=wp;
        }
    } else if (!route) {
        ski->seat=0;
        if (*out<15.f) {
            if (!oso_clark_ski_sample(seat)) {
                *out=MTH_C_InfinitPlus;
                return 1;
            }
            ski->seat=seat;
            ski->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
            ski->contact=oso_player_actor(seat);
        }
    }
    return 1;
}

#endif
