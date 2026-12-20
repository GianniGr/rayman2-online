/* PC Learn_10 #51 only. The level script can remove this encounter.
 * Observe the native grounded approach, never elect a substitute for d3. */
#ifndef OSO_LEARN_MOVIE_H
#define OSO_LEARN_MOVIE_H
#include "oso_movie_audience.h"

enum { LM_WAIT, LM_NEAR, LM_GROUND, LM_WALK, LM_TURN, LM_READY, LM_PLAY,
       LM_SIGNAL, LM_SENT, LM_CLEAN, LM_I10, LM_R14, LM_RETURN, LM_CONTROL };
typedef struct {
    HIE_tdstSuperObject *root,*inactive,*global,*actor,*ray,*proxy,*babies,*speaker;
    AI_tdstMind *movie,*hero;
    AI_tdstNodeInterpret *gate;
    void *wp;
    unsigned long frame,token,approved,owner[4],socket[4];
    uint64_t lease[4];
    unsigned mask,phase,via,control;
} OsoLearnMovie;
static OsoLearnMovie oso_lm;

static void oso_learn_movie_reset(void) { oso_lm=(OsoLearnMovie){0}; }

static unsigned long oso_learn_movie_prompt(void)
{
    return oso_lm.token && oso_cut==oso_lm.token && oso_scene_id()==oso_cut &&
           oso_movie_actor==51 && !oso_cut_group && !oso_scene_destination ? oso_cut : 0;
}

static int oso_lm_connections(unsigned long *voters)
{
    OsoLearnMovie *s=&oso_lm;
    if (!(oso_active_roster()&1u)) return 0;
    return oso_movie_connections(s->ray,s->token,&s->mask,s->owner,s->lease,s->socket,voters);
}

/* During a reserved disconnect the engine still runs #51 and its fixed
 * Ray. Keep observing that same lease through E104, without making the
 * absent seat eligible for input or accepting a replacement owner. */
static int oso_lm_primary(void)
{
    OsoLearnMovie *s=&oso_lm;
    if (!(s->mask&1u) || !s->owner[0] || s->owner[0]!=oso_owner_id(0) || !s->lease[0]) return 0;
    if (!(oso_active_roster()&1u))
        return s->lease[0]==oso_reserved_main_generation(s->ray);
    return s->ray==oso_player_actor(1) && s->lease[0]==oso_actor_generation(1);
}

static void oso_learn_movie_flush(void)
{
    OsoLearnMovie *s=&oso_lm;
    if (!s->token) return;
    if (!oso_lm_primary()) s->mask&=~1u;
    s->mask&=(oso_active_roster()|1u);
    for (unsigned i=1;i<4;i++)
        if (s->owner[i]!=oso_owner_id(i)) s->mask&=~(1u<<i);
}

/* Verify the same native pass and actors that spent the vote. The
 * controller is already in I8 when this runs. A second drivers.txt read
 * could sample a later socket and strand the observer on the I4 track. */
static int oso_lm_approved(unsigned long now)
{
    OsoLearnMovie *s=&oso_lm;
    if (!s->approved || s->approved!=now || s->mask!=oso_active_roster()) return 0;
    for (unsigned i=0;i<4;i++) if ((s->mask&(1u<<i)) &&
        (s->owner[i]!=oso_owner_id(i) || s->lease[i]!=oso_actor_generation(i+1))) return 0;
    return 1;
}

static int oso_lm_free(void)
{
    return !oso_cut && !oso_scene_id() && !oso_movie_actor && !oso_entry_actor &&
           !oso_cut_group && !oso_scene_destination && oso_clark_ready();
}

/* The proxy can retire on 99. Only the controller, World and restored
 * fixed hero are needed after delivery. A vote never authorizes release. */
static int oso_lm_bound(void)
{
    OsoLearnMovie *s=&oso_lm;
    return s->root && s->root==gp_stDynamicWorld && s->inactive &&
           s->inactive==gp_stInactiveDynamicWorld && oso_visit_started && oso_director_host() &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") &&
           !g_stEngineStructure.g_hNextMainActor && !g_stEngineStructure.xDemoMode &&
           !oso_world_preview.active && s->global && s->global==oso_credit_world() &&
           s->global==oso_temple_find(3,2,2) && s->actor &&
           s->actor==oso_ly_find(51,20,29,"SUN_THX_3B_Globox") &&
           s->movie && s->movie==oso_mine_movie_mind(s->actor,9,0,0,120,4147) &&
           s->ray && s->ray==oso_clark_ray() && s->ray==oso_mine_movie_find(1,0,0,0) &&
           (!s->token || oso_lm_primary()) &&
           s->hero && s->hero==oso_mine_movie_mind(s->ray,46,0,0,115,523) &&
           oso_ly_cast_link(s->movie,3,s->ray) &&
           oso_ly_value(s->movie,49,2384,eDsgVarType_Integer,1092) &&
           oso_ly_value(s->movie,47,4139,eDsgVarType_0To255,0);
}

static int oso_lm_plans(AI_tdstMind *m)
{
    const tdstArray *skip=(const tdstArray *)oso_poloc_field(m,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    if (!skip || (const char *)skip!=m->p_stDsgMem->p_cDsgMemBuffer+2356 ||
        skip->eType!=eDsgVarType_Text || skip->ucMaxSize!=5 || skip->d_ArrayElement[0].lValue!=20112 ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,10)) return 0;
    for (unsigned i=0;i<10;i++) if (!oso_ly_text(m,15,120,i,20113+i)) return 0;
    return 1;
}

static int oso_lm_cast(void)
{
    static const uint32_t point[]={0xc284fbe8,0x434be9e9,0xbda00d1b,0x3f000000};
    static const uint32_t end[]={0xc2838499,0x4336d789,0x3e07485e,0x3f000000};
    OsoLearnMovie *s=&oso_lm;
    AI_tdstMind *m=s->movie,*proxy,*speaker;
    const char *initial;
    void *exit_wp;
    const tdstArray *cast;
    void *expected[20]={s->babies};
    if (!oso_lm_bound() || !s->proxy || s->proxy!=oso_ly_find(53,22,31,"SUN_RayDummy_Gbx") ||
        !s->speaker || s->speaker!=oso_ly_find(48,20,28,"SUN_THX_BlaBla_BB_GBX") ||
        !s->babies || s->babies!=oso_ly_find(50,21,30,"SUN_3B_Gbx_THX01") ||
        !(proxy=oso_mine_movie_mind(s->proxy,2,0,0,16,88)) ||
        !(speaker=oso_mine_movie_mind(s->speaker,3,0,0,15,1026)) ||
        !oso_ly_cast_link(m,4,s->proxy) || !oso_ly_cast_link(m,5,s->speaker) ||
        !oso_ly_link(proxy,5,20,s->actor) || !oso_clark_wp(proxy,1,4,s->wp) ||
        !oso_clark_wp(m,1,88,s->wp) || !(initial=m->p_stDsgMem->p_cDsgMemBufferInit) ||
        initial==m->p_stDsgMem->p_cDsgMemBuffer || memcmp(initial+88,&s->wp,sizeof s->wp) ||
        memcmp(s->wp,point,sizeof point) || !oso_clark_radius(m,6,108,4.5f) ||
        !oso_ly_value(m,7,4146,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,11,4144,eDsgVarType_Boolean,1) ||
        !oso_ly_value(m,12,4143,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,115,4113,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,119,4112,eDsgVarType_Boolean,0) || !oso_lm_plans(m)) return 0;
    /* E97 uses the proxy's second waypoint on both paths. */
    memcpy(&exit_wp,initial+2616,sizeof exit_wp);
    if (!oso_clark_wp(m,112,2616,exit_wp) || !oso_clark_wp(proxy,2,8,exit_wp) ||
        memcmp(exit_wp,end,sizeof end)) return 0;
    for (unsigned i=0;i<16;i++) if (!oso_ly_text(speaker,0,0,i,34+i)) return 0;
    cast=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+sizeof expected);
    return (const char *)cast==m->p_stDsgMem->p_cDsgMemBuffer && cast->eType==eDsgVarType_Perso &&
           cast->ucMaxSize==20 && !memcmp(cast->d_ArrayElement,expected,sizeof expected);
}

static int oso_lm_locked(void)
{
    return (oso_std(oso_lm.ray)->ulCustomBits&0x12000ul)==0x12000ul;
}

/* I3r1 evaluates F17 and C27 in the same pass, before either FrozenWait.
 * Retain the original owner through the variable-length I5 approach. */
void oso_lm_range(void *actor,void *origin,void *wp,void *next,float distance)
{
    OsoLearnMovie *s=&oso_lm;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=s->actor || s->token) return;
    s->phase=LM_WAIT;
    if (!(distance>=0 && distance<4.5f) || !oso_lm_free() ||
        !origin || origin!=oso_player_actor(1) || !(oso_campaign_live(1)&1u) ||
        oso_clark_bit(1092)<0) return;
    s->wp=wp; s->ray=origin; s->global=oso_credit_world();
    s->hero=oso_mine_movie_mind(s->ray,46,0,0,115,523);
    s->proxy=oso_ly_find(53,22,31,"SUN_RayDummy_Gbx");
    s->speaker=oso_ly_find(48,20,28,"SUN_THX_BlaBla_BB_GBX");
    s->babies=oso_ly_find(50,21,30,"SUN_3B_Gbx_THX01");
    if (!oso_lm_cast() || s->movie!=oso_ly_mind(s->actor,9,120,4147,1,3) ||
        !(n=oso_clark_nodes(s->movie,1,1)) || next!=n+6 ||
        !oso_tm_arg(n+1,1,6) || !oso_tm_arg(n+2,2,24) || !oso_tm_arg(n+3,11,3) ||
        !oso_tm_arg(n+4,3,17) || !oso_tm_arg(n+5,11,1) || !oso_tm_arg(n+6,11,6) ||
        !oso_tm_arg(n+49,11,12) || !oso_tm_arg(n+50,2,24) || !oso_tm_arg(n+51,11,3) ||
        !oso_tm_arg(n+52,1,27) || !oso_tm_ref(n+79,s->ray) ||
        !oso_tm_arg(n+63,4,84) || !oso_tm_arg(n+64,11,4)) return;
    s->mask=oso_active_roster();
    memset(s->socket,0,sizeof s->socket);
    for (unsigned i=0;i<4;i++) {
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
    }
    if (!oso_lm_connections(NULL)) return;
    s->gate=n;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    s->phase=LM_NEAR;
}

void oso_lm_ground(void *actor,void *origin,void *next,long grounded)
{
    OsoLearnMovie *s=&oso_lm;
    if (s->phase!=LM_NEAR || actor!=s->actor) return;
    s->phase=LM_WAIT;
    if (!grounded || origin!=s->ray || next!=s->gate+53 ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber || !oso_lm_cast() ||
        oso_clark_nodes(s->movie,1,1)!=s->gate || !(oso_campaign_live(1)&1u)) return;
    if (oso_lm_connections(NULL)) s->phase=LM_GROUND;
}

/* Reserve Enter for this scene. Native key eligibility precedes spending
 * the approval; neither the poll nor I4->8 is a playback completion. */
long oso_lm_button(void *actor,void *entry,void *next,long native)
{
    extern int oso_campaign_bound_vote(unsigned long,int (*)(unsigned long *));
    OsoLearnMovie *s=&oso_lm;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    unsigned i;
    if (!actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") ||
        !(st=oso_std((HIE_tdstSuperObject *)actor)) || st->otObjectPersonalType!=50 ||
        st->otObjectFamilyType!=20 || st->otObjectModelType!=29) return native;
    if (oso_seat()) return 0;
    if (!s->token && !oso_director_host()) return native;
    if (actor!=s->actor || !oso_learn_movie_prompt() || s->via!=4 || s->phase!=LM_PLAY ||
        !oso_clark_ready() || !oso_campaign_survivors() || !oso_lm_cast() || !oso_lm_locked() ||
        s->movie!=oso_ly_mind(s->actor,9,120,4147,5,4) || !(n=oso_clark_nodes(s->movie,2,6))) return 0;
    i=next==n+10 ? 8 : 106;
    if (next!=n+i+2 || n[i].eType!=E_ti_Condition || n[i].uId.eCondId!=eCond_JustPressedBut ||
        n[i+1].eType!=E_ti_Button || n[i+1].uId.hInputAction!=entry ||
        !oso_tm_world_arg(n+3,s->global,42) || !oso_tm_arg(n+5,12,1188) ||
        !oso_tm_world_arg(n+15,s->global,42) || !oso_tm_arg(n+17,11,49) ||
        !oso_tm_arg(n+18,11,11) || !oso_tm_arg(n+102,11,119) ||
        !oso_tm_arg(n+108,1,48) || !oso_tm_arg(n+109,11,93) || !oso_tm_arg(n+110,12,1000) ||
        oso_clark_bit(1188)!=(i==106)) return 0;
    if (i==8) {
        if (oso_clark_bit(1092)!=1) return 0;
    } else {
        unsigned long then,now=GAM_g_ulAccumulatedTime;
        const char *time=oso_poloc_field(s->movie,93,eDsgVarType_Integer,sizeof then);
        if (time!=s->movie->p_stDsgMem->p_cDsgMemBuffer+2512) return 0;
        memcpy(&then,time,sizeof then);
        if ((now>=then ? now-then : then-now)<1000) return 0;
    }
    if (!oso_campaign_bound_vote(s->token,oso_lm_connections)) return 0;
    s->approved=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

static AI_tdstNodeInterpret *oso_lm_final(void)
{
    OsoLearnMovie *s=&oso_lm;
    int skip=s->via==8;
    if (!oso_learn_movie_prompt() || !oso_lm_bound() || !oso_lm_locked() ||
        s->movie!=oso_ly_mind(s->actor,9,120,4147,skip ? 4 : 5,s->via) ||
        !oso_ly_value(s->movie,83,4128,eDsgVarType_0To255,skip ? 0 : 9) ||
        !oso_lm_plans(s->movie)) return NULL;
    return oso_clark_nodes(s->movie,skip ? 2 : 3,skip ? 5 : 6);
}

/* 20122 ends in E99/E104. The actual skip plan 20112 uses E97
 * instead: the proxy moves to d2; it never receives 99 on this track. */
void oso_lm_event(void *actor,void *next,long value)
{
    OsoLearnMovie *s=&oso_lm;
    AI_tdstNodeInterpret *n,*f;
    if (!s->token || actor!=s->actor || (value!=104 && value!=(s->via==8 ? 97 : 99)) ||
        !(n=oso_lm_final())) return;
    f=n+(s->via==8 ? 10 : next==n+35 ? 25 : 38);
    if (next!=f+10 || !oso_tm_arg(f,3,158) || !oso_tm_arg(f+1,11,97) ||
        !oso_tm_arg(f+6,2,26) || !oso_tm_arg(f+7,11,s->via==8 ? 48 : 15) ||
        !oso_tm_arg(f+8,11,83) || !oso_tm_arg(f+9,11,95)) return;
    if (value==104 && s->phase==LM_SENT) s->phase=LM_CLEAN;
    else if (value!=104 && s->phase==LM_PLAY && oso_lm_cast()) s->phase=LM_SIGNAL;
    else return;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

/* Actual P6 delivery, not a cursor or a guessed duration. I3 commands
 * the walk; I5 stops it before positioning #53 and entering playback. */
void oso_lm_signal(void *actor,void *next,void *object,unsigned value)
{
    OsoLearnMovie *s=&oso_lm;
    AI_tdstNodeInterpret *n;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!actor || actor!=s->actor) return;
    if (s->phase==LM_GROUND && value==3) {
        if (!oso_lm_cast() || !oso_ly_value(s->movie,92,4119,eDsgVarType_Boolean,1) ||
            !(n=oso_clark_nodes(s->movie,1,1)) || n!=s->gate ||
            next!=n+134 || !oso_tm_arg(n+133,12,3)) return;
    } else if (s->phase==LM_TURN && value==1) {
        if (!oso_lm_cast() || !oso_ly_value(s->movie,92,4119,eDsgVarType_Boolean,1) ||
            !(n=oso_clark_nodes(s->movie,1,2)) ||
            next!=n+70 || !oso_tm_arg(n+69,12,1) || !oso_tm_world_arg(n+115,s->global,21) ||
            !oso_tm_arg(n+128,4,69) || n[129].eType!=28 || n[129].uParam.pComport!=
                (AI_tdstComport *)(*s->movie->p_stIntelligence->p_p_stScriptAI)->p_stComport+3) return;
    } else if (s->phase==LM_SIGNAL && value==(s->via==8 ? 97u : 99u)) {
        if (s->frame!=now || !(n=oso_lm_final()) || next!=n+(s->via==8 ? 785 : 813) ||
            !oso_lm_cast() || !oso_tm_arg((AI_tdstNodeInterpret *)next-1,11,96) ||
            !oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,value)) return;
    } else return;
    if (!oso_tm_arg((AI_tdstNodeInterpret *)next-3,4,6) ||
        !oso_tm_arg((AI_tdstNodeInterpret *)next-2,11,4) || !oso_lm_locked() ||
        object!=HIE_fn_hGetSuperObjectObject(s->proxy) || oso_std(s->proxy)->ucHitPointsMax!=value ||
        !(oso_std(s->proxy)->ucMiscFlags&GAM_C_Active)) return;
    s->frame=now;
    s->phase=value==3 ? LM_WALK : value==1 ? LM_READY : LM_SENT;
}

static int oso_lm_released(unsigned from,unsigned to,unsigned reflex)
{
    OsoLearnMovie *s=&oso_lm;
    return s->hero==oso_mine_movie_mind(s->ray,46,from,to,115,523) && oso_reflex(s->ray,reflex) &&
           oso_ly_value(s->hero,8,28,eDsgVarType_Integer,0) &&
           (oso_std(s->ray)->ucMiscFlags&GAM_C_Active) && !(oso_std(s->ray)->ulCustomBits&0x12000ul);
}

static int oso_learn_movie_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoLearnMovie *s=&oso_lm;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    AI_tdstMind *m;
    if (!oso_director_map_equal(r->level,"Learn_10")) return 0;
    if (s->token && actor==s->ray && r->actor==1 && !r->family && !r->model &&
        !r->group && !r->event[0] && !r->destination[0] && oso_learn_movie_prompt() &&
        oso_lm_bound() && oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,104)) {
        if (s->phase==LM_CLEAN && now==s->frame && !r->reflex && count==46 && r->to==10 &&
            s->hero==oso_mine_movie_mind(s->ray,46,r->from,10,115,523)) s->phase=LM_I10;
        else if (s->phase==LM_I10 && now==s->frame && r->reflex && count==16 &&
                 r->to==14 && oso_reflex(s->ray,14)) s->phase=LM_R14;
        else if (s->phase==LM_RETURN && !r->reflex && count==46 && r->from==10 &&
                 (r->to==2 || r->to==39) && oso_lm_released(10,r->to,14)) {
            s->control=r->to; s->frame=now; s->phase=LM_CONTROL;
        } else if (s->phase==LM_CONTROL && now==s->frame && r->reflex && count==16 &&
                   r->from==14 && r->to==(s->control==2 ? 4u : 15u) &&
                   s->movie==oso_mine_movie_mind(s->actor,9,s->via,2,120,4147) &&
                   oso_lm_released(10,s->control,r->to)) {
            strcpy(r->event,"END_SCENE");
            oso_dispatch(r);
            if (!oso_cut) { oso_movie_actor=0; oso_learn_movie_reset(); }
            return 1;
        }
    }
    /* No generic R14 departure or OLD_THX fallback on a rejected edge. */
    if (s->token && oso_movie_actor==51 && r->reflex && r->from==14 &&
        actor==g_stEngineStructure.g_hMainActor) return 1;
    if (r->reflex || r->actor!=51) return 0;
    if (!actor || r->family!=20 || r->model!=29 || count!=9 || r->group || r->event[0] ||
        r->destination[0] || actor!=oso_ly_find(51,20,29,"SUN_THX_3B_Globox") ||
        !(m=oso_ly_mind(actor,9,120,4147,r->from,r->to))) return 1;
    if (!s->token && r->from==1) {
        oso_learn_movie_reset();
        if (r->to==3 && oso_ly_rule(m,4) && oso_director_host()) {
            s->root=gp_stDynamicWorld; s->inactive=gp_stInactiveDynamicWorld;
            s->actor=actor; s->movie=m;
        }
        return 1;
    }
    if (actor!=s->actor || m!=s->movie || !oso_lm_bound()) return 1;
    if (!s->token) {
        if (s->frame!=now || !oso_ly_rule(m,1) || !oso_lm_free() || !oso_lm_cast() ||
            !oso_lm_locked() || !(oso_campaign_survivors()&1u) || !oso_lm_connections(NULL)) return 1;
        if (s->phase==LM_WALK && r->from==3 && r->to==5 &&
            oso_tm_rule((AI_tdstComport *)m->p_stIntelligence->p_stPrevComport,1,1)==s->gate) {
            s->phase=LM_TURN;
        } else if (s->phase==LM_READY && r->from==5 && r->to==4 &&
                   oso_ly_value(m,92,4119,eDsgVarType_Boolean,0)) {
            s->phase=LM_WAIT;
            oso_movie_actor=51;
            strcpy(r->event,"SCENE");
            oso_dispatch(r);
            if (oso_cut && oso_cut==oso_scene_id()) {
                s->token=oso_cut; s->via=4; s->phase=LM_PLAY;
            } else oso_movie_actor=0;
        }
    } else if (oso_learn_movie_prompt() && r->from==s->via) {
        if (r->from==4 && r->to==8 && s->phase==LM_PLAY && oso_ly_rule(m,2) &&
            oso_lm_approved(now) && oso_lm_locked() && oso_lm_cast() &&
            oso_ly_value(m,83,4128,eDsgVarType_0To255,0)) s->via=8;
        else if (r->to==2 && s->phase==LM_R14 && s->frame==now && oso_ly_rule(m,s->via==8 ? 2 : 3) &&
                 oso_ly_value(m,96,2520,eDsgVarType_Integer,104) &&
                 oso_ly_value(m,110,2608,eDsgVarType_Integer,1) && oso_lm_released(0,10,14))
            s->phase=LM_RETURN;
    }
    return 1;
}
#endif
