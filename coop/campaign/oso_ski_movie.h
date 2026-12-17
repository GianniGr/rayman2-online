/* Ski_60 PC, after the ride, Mine and Clark readers in GameEng.c.
 * The controller can be waiting in I3 for hundreds of frames before
 * handback. Only the native successful return can arm this observation. */
#ifndef OSO_SKI_MOVIE_H
#define OSO_SKI_MOVIE_H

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
