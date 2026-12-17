/* Ski_10 PC: the cage movie, not the two Clark/Jano movies or the tow.
 * The only positive input supplied here is #58 I3r1's held page reply. */
#ifndef OSO_SKI_RESCUE_H
#define OSO_SKI_RESCUE_H
#include "oso_movie_audience.h"

enum { OSO_SR_IDLE, OSO_SR_REPLIED, OSO_SR_SIGNALED, OSO_SR_CONSUMED };
typedef struct {
    HIE_tdstSuperObject *world,*inactive,*cage,*actor,*hero,*partner,*proxy,*speaker;
    AI_tdstMind *movie,*ray,*reader;
    OsoSeats *seats;
    uint64_t session,revision,lease[4];
    unsigned long owner[4],connection[4],token;
    unsigned mask,page,showing,reply,returned,cleanup,invalid;
} OsoSkiRescue;
static OsoSkiRescue oso_sr;

static void oso_ski_rescue_reset(void)
{
    oso_sr=(OsoSkiRescue){0};
}

/* Keep Enter reserved through timed captions, pauses and handback, even
 * when the current vote is ineligible. Never adopt another scene. */
static unsigned long oso_ski_rescue_prompt(void)
{
    unsigned long t=oso_sr.token;
    return t && t==oso_cut && t==oso_scene_id() && oso_movie_actor==55 &&
           !oso_cut_group && !oso_scene_destination ? t : 0;
}

/* Only guests can rotate, and only inside the owned movie. Retain the
 * last active binding across vacancies so a stale socket cannot rejoin.
 * The native and relay serials are independent, both increasing. */
static int oso_sr_connections(unsigned long *voters)
{
    OsoSkiRescue *s=&oso_sr;
    return oso_movie_connections(s->hero,s->token,&s->mask,s->owner,s->lease,s->connection,voters);
}

static int oso_sr_identity(void)
{
    OsoSkiRescue *s=&oso_sr;
    unsigned mask=oso_active_roster(),pinned=s->token ? 1u : 15u;
    if (!s->world || s->world!=gp_stDynamicWorld || s->inactive!=gp_stInactiveDynamicWorld ||
        !oso_visit_started || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_10") ||
        !oso_ski_bound() || oso_ski.phase || s->seats!=oso_ski.native ||
        s->session!=oso_ski.session || s->revision!=oso_ski.revision ||
        s->hero!=oso_ski.hero || s->hero!=oso_clark_ray() ||
        s->ray!=oso_mine_movie_mind(s->hero,46,0,0,115,523) ||
        (mask&~15u) || ((s->mask^mask)&pinned)) return 0;
    for (unsigned i=0;i<4;i++) if (mask&pinned&(1u<<i)) {
        if (!s->owner[i] || s->owner[i]!=oso_owner_id(i) ||
            !s->lease[i] || s->lease[i]!=oso_actor_generation(i+1) ||
            (oso_player_actor(i+1)==s->hero)!=(i==0)) return 0;
    }
    return 1;
}

/* A guest departure invalidates permission for the NEXT held input, not
 * a reply already delivered to #58. Only native E4/clear can advance it. */
static void oso_ski_rescue_flush(void)
{
    OsoSkiRescue *s=&oso_sr;
    if (!s->world || s->invalid) return;
    if (!oso_sr_identity() || (s->token && !oso_ski_rescue_prompt())) s->invalid=1;
    else if (s->token) {
        s->mask&=oso_active_roster();
        for (unsigned i=1;i<4;i++)
            if (s->owner[i]!=oso_owner_id(i)) s->mask&=~(1u<<i);
    }
}

static int oso_sr_current(void)
{
    oso_ski_rescue_flush();
    return oso_sr.world && !oso_sr.invalid && !oso_entry_actor && oso_clark_ready() &&
           oso_campaign_survivors() && oso_sr.actor==oso_ly_find(55,23,31,"SDZ_THX");
}

/* Observe the real I7r2 break, after d0=852 was awarded. #54 may retire
 * during playback; never follow a cached DSG pointer to a killed actor. */
static void oso_sr_break(void *actor)
{
    OsoSkiRescue *s=&oso_sr;
    AI_tdstMind *m;
    if (!actor || s->world || oso_cut || oso_movie_actor || oso_scene_id() ||
        !oso_clark_ready() || !oso_ski_bound() || oso_ski.phase ||
        actor!=oso_ly_find(54,18,22,"SDZ_Cage") ||
        !(m=oso_ly_mind(actor,8,9,33,7,8)) || !oso_ly_rule(m,2) ||
        !oso_ly_value(m,0,0,eDsgVarType_Integer,852) ||
        !(oso_std(actor)->ulCustomBits&GAM_C_CustBitAIUser1)) return;
    s->world=gp_stDynamicWorld;
    s->inactive=gp_stInactiveDynamicWorld;
    s->seats=oso_ski.native;
    s->session=oso_ski.session;
    s->revision=oso_ski.revision;
    s->mask=oso_active_roster();
    for (unsigned i=0;i<4;i++) if (s->mask&(1u<<i)) {
        s->owner[i]=oso_owner_id(i);
        s->lease[i]=oso_actor_generation(i+1);
    }
    s->cage=actor;
    s->hero=oso_ski.hero;
    s->ray=oso_mine_movie_mind(s->hero,46,0,0,115,523);
    s->actor=oso_ly_find(55,23,31,"SDZ_THX");
    s->partner=oso_ly_find(56,24,32,"SDZ_SerpentSkiCine");
    s->proxy=oso_ly_find(57,25,33,"SDZ_Actor2");
    s->speaker=oso_ly_find(58,23,34,"SDZ_BlaBla");
    if (!s->ray || !s->actor || !s->partner || !s->proxy || !s->speaker ||
        !oso_sr_identity() || !oso_sr_connections(NULL) ||
        !(s->movie=oso_ly_mind(s->actor,9,120,4147,1,6)) ||
        !oso_ly_cast_link(s->movie,2,s->cage) || !oso_ly_cast_link(s->movie,3,s->hero) ||
        !(s->reader=oso_ly_mind(s->speaker,3,15,1026,1,2))) oso_ski_rescue_reset();
}

static int oso_sr_playing(void)
{
    OsoSkiRescue *s=&oso_sr;
    AI_tdstMind *m=s->movie;
    const tdstArray *cast;
    if (!oso_sr_current() || s->returned || m!=oso_ly_mind(s->actor,9,120,4147,6,4) ||
        s->speaker!=oso_ly_find(58,23,34,"SDZ_BlaBla") ||
        s->reader!=oso_mine_movie_mind(s->speaker,3,0,0,15,1026) ||
        s->proxy!=oso_ly_find(57,25,33,"SDZ_Actor2") ||
        s->partner!=oso_ly_find(56,24,32,"SDZ_SerpentSkiCine") ||
        (oso_std(s->hero)->ulCustomBits&0x12000ul)!=0x12000ul ||
        !oso_ly_cast_link(m,2,s->cage) || !oso_ly_cast_link(m,3,s->hero) ||
        !oso_ly_cast_link(m,4,s->proxy) || !oso_ly_cast_link(m,5,s->speaker) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,6) ||
        !oso_ly_value(m,47,4139,eDsgVarType_0To255,0) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1104)) return 0;
    cast=(const tdstArray *)oso_poloc_field(m,0,eDsgVarType_PersoArray,
        offsetof(tdstArray,d_ArrayElement)+20*sizeof(C_TypeOfArrayElement));
    if (!cast || (const char *)cast!=m->p_stDsgMem->p_cDsgMemBuffer ||
        cast->eType!=eDsgVarType_Perso || cast->ucMaxSize!=20 ||
        memcmp(cast->d_ArrayElement,&s->partner,sizeof s->partner)) return 0;
    for (int i=0;i<6;i++) if (!oso_ly_text(m,15,120,i,20248+i)) return 0;
    return 1;
}

static int oso_sr_wait(void)
{
    AI_tdstMind *m=oso_sr.movie;
    /* E102 latches d91. The loop can already have overwritten d96 with
     * the next TextAffiche result (zero at the first wait). */
    return oso_ly_value(m,83,4128,eDsgVarType_0To255,4) &&
           oso_ly_link(m,65,2444,oso_sr.partner) &&
           oso_ly_value(m,91,4120,eDsgVarType_Boolean,1);
}

/* Five timed captions, six E5/E4/E1 replies, one timed tail. E4 and
 * #55's consumption can precede I3->2. Check both by the next request. */
static int oso_sr_caption(void *actor,const OsoRule *r,unsigned long count)
{
    static const unsigned plans[]={0,0,1,1,2,4,4,4,4,4,4,5};
    OsoSkiRescue *s=&oso_sr;
    unsigned page=s->page;
    AI_tdstMind *m=s->reader;
    if (actor!=s->speaker || count!=3 || r->family!=23 || r->model!=34 || page>=12 ||
        !oso_sr_playing() || m!=oso_ly_mind(actor,3,15,1026,r->from,r->to) ||
        !oso_ly_text(m,0,0,page,168+page) || !oso_ly_value(m,9,1024,eDsgVarType_Boolean,0)) return 0;
    if (r->from==2 && r->to==3 && !s->showing && oso_ly_rule(m,1) &&
        oso_ly_value(m,8,1025,eDsgVarType_0To255,page) &&
        oso_ly_value(s->movie,83,4128,eDsgVarType_0To255,plans[page]) &&
        oso_ly_value(s->movie,91,4120,eDsgVarType_Boolean,0) &&
        !(oso_std(s->speaker)->ulCustomBits&(1ul<<28)) &&
        s->reply==(page>=6 ? OSO_SR_CONSUMED : OSO_SR_IDLE)) {
        s->reply=OSO_SR_IDLE;
        s->showing=1;
        return 1;
    }
    if (r->from==3 && r->to==2 && s->showing && oso_ly_rule(m,2) &&
        oso_ly_value(m,8,1025,eDsgVarType_0To255,page+1) &&
        (page<5 || page==11 || s->reply>=OSO_SR_SIGNALED)) {
        s->showing=0;
        ++s->page;
        return 1;
    }
    return 0;
}

long oso_ski_rescue_button(void *actor,void *entry,void *next,int just,long native)
{
    OsoSkiRescue *s=&oso_sr;
    extern int oso_campaign_bound_vote(unsigned long,int (*)(unsigned long *));
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    unsigned idx=just ? 20 : 21;
    if (!s->token || !actor || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=idx ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+idx ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_10")) return native;
    if (just) return actor==s->actor || oso_ski_fixed(actor,55,23,31) ? 0 : native;
    if (actor!=s->speaker && !oso_ski_fixed(actor,58,23,34)) return native;
    if (actor!=s->speaker || !s->showing || s->reply || s->page<5 || s->page>10 ||
        !oso_sr_playing() || !oso_sr_wait() || (oso_std(s->speaker)->ulCustomBits&(1ul<<28)) ||
        s->reader!=oso_ly_mind(actor,3,15,1026,2,3) || !oso_ly_rule(s->reader,1) ||
        !oso_ly_value(s->reader,8,1025,eDsgVarType_0To255,s->page) ||
        !oso_ly_value(s->reader,9,1024,eDsgVarType_Boolean,1) ||
        !oso_ly_text(s->reader,0,0,s->page,168+s->page)) return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+39 || n[37].eType!=E_ti_Condition || n[37].uId.eCondId!=eCond_PressedBut ||
        n[38].eType!=E_ti_Button || n[38].uId.hInputAction!=entry ||
        !oso_campaign_bound_vote(s->token,oso_sr_connections)) return 0;
    s->reply=OSO_SR_REPLIED;
    return 1;
}

/* Post-setter, before the next instruction. Only #58's own E4 and #55's
 * FIRST branch count. d65 (#56) also has a bit-29 branch, at n1087. */
void oso_ski_rescue_bit(void *actor,void *target,void *next,unsigned long before,unsigned long after)
{
    OsoSkiRescue *s=&oso_sr;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int up=!!(after&(1ul<<28));
    unsigned i=up ? 126 : 1069;
    if (!s->token || target!=s->speaker) return;
    if ((before^after)!=(1ul<<28) || !oso_sr_playing() || !oso_sr_wait() ||
        oso_std(s->speaker)->ulCustomBits!=after ||
        !oso_ly_value(s->reader,9,1024,eDsgVarType_Boolean,0) ||
        (up ? !s->showing || s->reply!=OSO_SR_REPLIED || actor!=s->speaker ||
              s->reader!=oso_ly_mind(actor,3,15,1026,2,3) || !oso_ly_rule(s->reader,2) :
              s->reply!=OSO_SR_SIGNALED || actor!=s->actor || !oso_ly_rule(s->movie,3)))
        goto invalid;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=(up ? 2 : 6) || !c->p_stRules ||
        !(n=c->p_stRules[up ? 1 : 2].p_stNodeInterpret) || next!=n+i+3 ||
        n[i].eType!=E_ti_Procedure || n[i].uId.eProcedureId!=eProc_ChangeOneCustomBit ||
        n[i+1].eType!=12 || n[i+1].uParam.lValue!=29 ||
        n[i+2].eType!=12 || n[i+2].uParam.lValue!=up) goto invalid;
    s->reply=up ? OSO_SR_SIGNALED : OSO_SR_CONSUMED;
    return;
invalid:
    s->invalid=1;
}

static int oso_sr_return(unsigned intel,unsigned reflex)
{
    OsoSkiRescue *s=&oso_sr;
    return oso_sr_current() && s->movie==oso_mine_movie_mind(s->actor,9,4,2,120,4147) &&
           oso_ly_cast_link(s->movie,3,s->hero) && oso_ly_value(s->movie,49,2384,eDsgVarType_Integer,1104) &&
           s->ray==oso_mine_movie_mind(s->hero,46,intel==2 ? 10 : 0,intel,115,523) &&
           oso_reflex(s->hero,reflex) && oso_ly_value(s->ray,8,28,eDsgVarType_Integer,0) &&
           (oso_std(s->hero)->ucMiscFlags&GAM_C_Active) && !(oso_std(s->hero)->ulCustomBits&0x12000ul) &&
           oso_sr_connections(NULL);
}

static int oso_ski_rescue_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoSkiRescue *s=&oso_sr;
    if (!oso_director_map_equal(r->level,"Ski_10")) return 0;
    if (r->reflex) {
        if (!s->token || r->from!=14 || actor!=g_stEngineStructure.g_hMainActor) return 0;
        if (s->returned && s->cleanup!=1 && actor==s->hero && r->actor==1 && !r->family && !r->model &&
            r->to==4 && oso_sr_return(2,4)) {
            strcpy(r->event,"END_SCENE");
            oso_dispatch(r);
            if (!oso_cut) {
                oso_movie_actor=0;
                oso_ski_rescue_reset();
            }
        } else s->invalid=1;
        return 1;
    }
    if (r->actor==54 && r->family==18 && r->model==22 && count==8 && r->from==7 && r->to==8)
        oso_sr_break(actor);
    if (s->token && r->actor==58) {
        /* After E104 the speaker can retire before Ray's R14 -> R4,
         * even in the same frame. Its I2 -> I1 -> I2 reinitialization
         * is not a thirteenth caption. It cannot release the scene. */
        if (s->returned) {
            if (actor==s->speaker && count==3 && r->family==23 && r->model==34 &&
                s->cleanup<2 && r->from==2-s->cleanup && r->to==1+s->cleanup &&
                s->reader==oso_mine_movie_mind(actor,3,r->from,r->to,15,1026))
                ++s->cleanup;
            else s->invalid=1;
        } else if (!oso_sr_caption(actor,r,count)) s->invalid=1;
        return 1;
    }
    if (r->actor!=55) return 0;
    /* No generic OLD_THX start/finish on a rejected or skipped edge. */
    if (!s->world || actor!=s->actor || count!=9 || r->family!=23 || r->model!=31 ||
        r->group || r->event[0] || r->destination[0]) return 1;
    if (s->token) {
        if (!s->returned && r->from==4 && r->to==2 && s->page==12 && !s->showing &&
            oso_sr_return(10,14) && oso_ly_rule(s->movie,3) &&
            oso_ly_value(s->movie,83,4128,eDsgVarType_0To255,5) &&
            oso_ly_value(s->movie,91,4120,eDsgVarType_Boolean,0) &&
            oso_ly_value(s->movie,96,2520,eDsgVarType_Integer,104) &&
            oso_ly_value(s->movie,110,2608,eDsgVarType_Integer,1)) s->returned=1;
        else s->invalid=1;
        return 1;
    }
    if (r->from==6 && r->to==4 && !oso_cut && !oso_scene_id() && !oso_movie_actor &&
        !oso_cut_group && !oso_scene_destination && oso_sr_playing() && oso_ly_rule(s->movie,1) &&
        s->cage==oso_ly_find(54,18,22,"SDZ_Cage") &&
        (oso_std(s->cage)->ulCustomBits&GAM_C_CustBitAIUser1) &&
        oso_ly_mind(s->proxy,2,14,72,1,2) && oso_ly_mind(s->speaker,3,15,1026,1,2) &&
        oso_ly_value(s->movie,83,4128,eDsgVarType_0To255,0) &&
        oso_ly_value(s->movie,91,4120,eDsgVarType_Boolean,0) && oso_sr_connections(NULL)) {
        oso_movie_actor=55;
        strcpy(r->event,"SCENE");
        oso_dispatch(r);
        if (oso_cut && oso_cut==oso_scene_id()) {
            s->token=oso_cut;
            return 1;
        }
        oso_movie_actor=0;
    }
    oso_ski_rescue_reset();
    return 1;
}
#endif
