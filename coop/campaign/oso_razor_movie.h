/* PC Rhop_10, SUN_THX_C2 only. The physical ride hold is older and
 * longer than this scene. Never derive either a pilot or a victory from
 * the movie, and never require a file, challenge or observer lifetime. */
#ifndef OSO_RAZOR_MOVIE_H
#define OSO_RAZOR_MOVIE_H

enum { RC_IDLE, RC_WAIT, RC_GATE, RC_ARMED, RC_SPEAKER, RC_PLAY,
       RC_OFF, RC_SKIP, RC_CLEAN, RC_RAY, RC_BOSS, RC_BOARD, RC_ENERGY };
/* 119810 ms of English pauses, ~7557 observed simulation steps. Bound
 * missing endpoints generously; expiry is never proof of a launch. */
enum { RC_MAX_STEPS=18000 };
typedef struct {
    HIE_tdstSuperObject *boss,*actor,*ray,*vehicle,*energy,*proxy,*speaker;
    AI_tdstMind *movie,*body;
    unsigned long start,token,approved;
    unsigned phase,playing,steps,hero_mode,stopped_wait;
} OsoRazorMovie;
static OsoRazorMovie oso_rc;

static unsigned long oso_rc_token(void)
{
    unsigned long t=oso_rc.token;
    return t && oso_movie_actor==51 && oso_cut==t && !oso_cut_group &&
           !oso_scene_destination && oso_scene_id()==t ? t : 0;
}

/* Abort is not an END_SCENE receipt. Never finish a replacement token or
 * reset the physical ride: its own queue, install and loss still run. */
static void oso_rc_cancel(void)
{
    if (oso_rc.token && oso_cut==oso_rc.token && oso_movie_actor==51 &&
        !oso_cut_group && !oso_scene_destination) {
        if (oso_scene_id()==oso_rc.token) oso_scene_finish(oso_rc.token);
        oso_movie_actor=0;
        oso_cut=0;
        oso_cinematic_scene(NULL);
    }
    oso_rc=(OsoRazorMovie){0};
}

static int oso_rc_bound(void)
{
    OsoRazorMovie *s=&oso_rc;
    OsoRazorParty *p=&oso_razor_party;
    return s->start && s->start==p->start && s->actor==p->controller &&
           s->vehicle==p->vehicle && s->ray==p->ray && p->seats==oso_rr.seats &&
           oso_rr_bound() && oso_rp_bound() && oso_stage==OSO_ENCOUNTER_IDLE &&
           !oso_outer && !oso_entry_actor && !oso_final_group && !oso_life_wiped() &&
           g_stEngineStructure.g_hMainActor==s->ray;
}

/* This is a fixed-Ray script, not a P1 input. A sparse party may supply
 * the live audience. P72 elects from current leases only after install. */
static int oso_rc_live(void)
{
    unsigned mask=oso_campaign_survivors();
    OsoSeats *n=oso_rr.seats;
    for (unsigned i=0;i<4;i++) {
        OsoSeat *p=n->slot+i;
        if ((mask&(1u<<i)) && oso_owner_id(i) && p->actor &&
            p->actor==oso_player_actor(i+1) && p->lease &&
            p->lease==oso_actor_generation(i+1)) return 1;
    }
    return 0;
}

static int oso_rc_cast(unsigned from,unsigned to)
{
    OsoRazorMovie *s=&oso_rc;
    AI_tdstMind *m=s->movie;
    return m && s->actor==oso_mine_movie_find(51,15,39,0) &&
           m==oso_mine_movie_mind(s->actor,9,from,to,120,4147) &&
           s->boss==oso_mine_movie_find(20,16,19,0) &&
           s->body==oso_mine_movie_mind(s->boss,25,0,24,71,359) &&
           oso_mine_movie_byte(s->body,34,eDsgVarType_0To255,350,3) &&
           oso_mine_movie_link(s->body,60,s->vehicle) &&
           s->vehicle==oso_mine_movie_find(24,17,22,0) &&
           s->energy==oso_mine_movie_find(25,18,23,0) &&
           s->proxy==oso_mine_movie_find(37,24,31,0) &&
           s->speaker==oso_mine_movie_find(49,15,38,0) &&
           oso_ly_cast_link(m,2,s->actor) && oso_ly_cast_link(m,3,s->ray) &&
           oso_ly_cast_link(m,4,s->proxy) && oso_ly_cast_link(m,5,s->speaker) &&
           oso_ly_link(m,44,2344,s->boss) && oso_ly_link(m,45,2348,s->vehicle) &&
           oso_ly_link(m,46,2352,s->energy) &&
           oso_ly_value(m,49,2384,eDsgVarType_Integer,1145);
}

static int oso_rc_locked(void)
{
    HIE_tdstSuperObject *ray=oso_rc.ray;
    return !g_stEngineStructure.g_hNextMainActor &&
           (oso_reflex(ray,4) || (oso_launch_c2() && oso_launch_terminal())) &&
           (oso_std(ray)->ulCustomBits&0x12000ul)==0x12000ul;
}

/* A survivor placed just inside C2 may still be landing when #51 takes
 * the camera. Bind the alternate I41->37 to the committed return on the
 * preceding step, never a generic I37 pose or another seat's placement. */
static int oso_rc_survivor(void)
{
    return oso_rr.returned && oso_rr.returned+1==oso_rc.start &&
           oso_rr.return_owner && oso_rr.return_owner==oso_owner_id(0) &&
           oso_rr.return_lease && oso_rr.return_lease==oso_actor_generation(1) &&
           oso_rr.return_lease==oso_rr.seats->localLease && (oso_campaign_survivors()&1u) &&
           oso_rc.ray==oso_player_actor(1) && oso_std(oso_rc.ray)->ucHitPoints;
}

/* The cursor is advanced past the operand. These are direct procedures,
 * not macro/schedule dispatch or a guessed transition from another actor. */
static int oso_rc_call(AI_tdstMind *m,unsigned rule,void *next,unsigned cursor,long op,long slot)
{
    AI_tdstNodeInterpret *n;
    if (!oso_mine_movie_rule(m,rule) || oso_ri_next(g_p_stIntelligence,rule,next)!=cursor)
        return 0;
    n=(AI_tdstNodeInterpret *)next-2;
    return n->eType==E_ti_Procedure && n->uParam.lValue==op &&
           n[1].eType==E_ti_DsgVarRef && n[1].uParam.lValue==slot;
}

static void oso_rc_native(const char *op,void *caller,void *target,void *next,int before,long arg)
{
    OsoRazorMovie *s=&oso_rc;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    if (!caller || !target || !op || !next || !oso_visit_started ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || !oso_director_host()) return;
    if (!s->phase) {
        static const unsigned branches[]={2,4,13,18,19};
        unsigned i;
        if (arg!=100 || strcmp(op,"WAIT") || caller!=target ||
            caller!=oso_mine_movie_find(20,16,19,1) || !oso_rr_bound() ||
            oso_rr.phase || !oso_rr_play() || !oso_reflex(caller,2) ||
            !(m=oso_mine_movie_mind(caller,25,0,24,71,359)) ||
            !oso_mine_movie_byte(m,34,eDsgVarType_0To255,350,3) ||
            !oso_mine_movie_rule(m,1) || oso_ri_next(g_p_stIntelligence,1,next)!=19) return;
        n=(AI_tdstNodeInterpret *)next-2;
        if (n->eType!=E_ti_MetaAction || n->uParam.lValue!=eMetaAction_FrozenWait ||
            n[1].eType!=E_ti_Constant || n[1].uParam.lValue!=100) return;
        for (i=0;i<sizeof branches/sizeof *branches;i++)
            if (m==oso_mine_movie_mind(caller,25,branches[i],24,71,359)) break;
        if (i==sizeof branches/sizeof *branches) return;
        s->start=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        s->body=m;
        s->boss=caller;
        s->phase=RC_WAIT;
        return;
    }
    if (s->phase==RC_WAIT && !strcmp(op,"ACTIVATE") && arg==1 &&
        s->start==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        target==oso_mine_movie_find(51,15,39,0) && caller==oso_mine_movie_find(18,15,17,1) &&
        !(before&7) && (oso_std((HIE_tdstSuperObject *)target)->ucMiscFlags&7)==6 &&
        (m=oso_ri_mind(caller)) && oso_reflex(caller,2) && g_p_stIntelligence==m->p_stReflex &&
        !ucIsInSchedule && !g_ucIsInMacro && g_ucNRule==1 &&
        oso_ri_value(OSRI_GATE,m,0,eDsgVarType_Boolean,4)==0 &&
        oso_ri_next(g_p_stIntelligence,1,next)==5) {
        n=(AI_tdstNodeInterpret *)next-2;
        if (n->eType==E_ti_Procedure && n->uParam.lValue==84 && n[1].eType==E_ti_PersoRef &&
            n[1].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)target)) {
            s->actor=target;
            s->phase=RC_GATE;
        }
        return;
    }
    if (caller!=s->actor || !s->movie || !oso_rc_bound()) return;
    if (s->phase==RC_ARMED && target==s->speaker && !strcmp(op,"ACTIVATE") &&
        oso_rc_cast(1,6) && oso_rc_call(s->movie,1,next,54,84,5)) s->phase=RC_SPEAKER;
    /* Stopped #1 never reaches oso_native_step's ulLastTrame write.
     * C56 then takes the one-ms wait between speaker activation and
     * the lock. Only that exact wait can split this I6 dispatch. */
    if (s->phase==RC_SPEAKER && caller==target && !strcmp(op,"WAIT") && arg==1 &&
        g_stEngineStructure.stEngineTimer.ulTrameNumber==s->start+1 &&
        oso_launch_c2() && oso_launch_terminal() && oso_rc_cast(1,6) &&
        oso_mine_movie_rule(s->movie,1) && oso_ri_next(g_p_stIntelligence,1,next)==85) {
        n=(AI_tdstNodeInterpret *)next-2;
        if (n->eType==E_ti_MetaAction && n->uParam.lValue==eMetaAction_FrozenWait &&
            n[1].eType==E_ti_Constant && n[1].uParam.lValue==1) s->stopped_wait=1;
    }
    if (s->phase==RC_PLAY && target==s->boss && !strcmp(op,"DEACTIVATE") &&
        (before&7)==6 && !(oso_std(s->boss)->ucMiscFlags&7) && oso_rc_cast(6,4) &&
        oso_ri_signal(s->movie)==1501 && oso_rc_call(s->movie,3,next,891,85,44))
        s->phase=RC_OFF;
    /* A stopped I45 cannot execute I10's own R14->4. Require the
     * controller's real E104 pair and actual r3 activation instead. */
    if (s->phase==RC_CLEAN && s->hero_mode==45 && target==s->boss &&
        !strcmp(op,"ACTIVATE") && arg==1 && oso_launch_c2() && oso_reflex(s->ray,14) &&
        oso_mine_movie_mind(s->ray,46,45,10,115,523) && !(oso_std(s->ray)->ulCustomBits&0x12000ul) &&
        oso_rc_call(s->movie,3,next,6,84,44)) s->phase=RC_RAY;
    if (s->phase>=RC_RAY && s->phase<=RC_BOARD && !strcmp(op,"ACTIVATE") && arg==1) {
        unsigned i=s->phase-RC_RAY;
        if (target==(i==0 ? s->boss : i==1 ? s->vehicle : s->energy) &&
            s->movie==oso_rp_controller(s->playing,2) && oso_ri_signal(s->movie)==104 &&
            oso_rc_call(s->movie,3+i,next,6,84,44+i) &&
            oso_mine_movie_link(s->movie,44+i,target) &&
            (oso_std((HIE_tdstSuperObject *)target)->ucMiscFlags&7)==6 &&
            (i || !(before&7))) ++s->phase;
    }
}

/* Enter is reserved until the scene closes. A decision only supplies the
 * exact JustPressed result; World[1145]/1188 and elapsed time remain native. */
long oso_razor_movie_button(void *actor,void *entry,void *next,long native)
{
    OsoRazorMovie *s=&oso_rc;
    AI_tdstNodeInterpret *n;
    const tdstArray *plan;
    long cursor;
    if (!actor || !entry || strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        !IPT_g_hInputStructure.d_stEntryElementArray || IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        actor!=oso_mine_movie_find(51,15,39,1)) return native;
    if (oso_seat()) return 0;
    if (!oso_director_host()) return native;
    if (!oso_rc_token() || actor!=s->actor || s->phase!=RC_OFF || !oso_rc_bound() ||
        !oso_rr_running() || !oso_rc_live() || !oso_rc_locked() || !oso_rc_cast(6,4) ||
        !oso_mine_movie_rule(s->movie,2)) return 0;
    cursor=oso_ri_next(g_p_stIntelligence,2,next);
    if (cursor!=10 && cursor!=108) return 0;
    n=(AI_tdstNodeInterpret *)next-2;
    plan=(const tdstArray *)oso_poloc_field(s->movie,48,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+5*sizeof(C_TypeOfArrayElement));
    if (n->eType!=E_ti_Condition || n->uId.eCondId!=eCond_JustPressedBut ||
        n[1].eType!=E_ti_Button || n[1].uId.hInputAction!=entry || !plan ||
        (const char *)plan!=s->movie->p_stDsgMem->p_cDsgMemBuffer+2356 ||
        plan->eType!=eDsgVarType_Text || plan->ucMaxSize!=5 || plan->d_ArrayElement[0].lValue!=20068 ||
        !oso_campaign_page_vote(s->token)) return 0;
    s->approved=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    return 1;
}

/* Called after the physical recovery consumer and EDGE trace, before any
 * generic OLD_THX/R14 handling. Only #51 and its bound handback are ours. */
static int oso_rc_edge(void *actor,OsoRule *r,unsigned long count)
{
    OsoRazorMovie *s=&oso_rc;
    OsoRazorParty *p=&oso_razor_party;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (strcmp(r->level,"Rhop_10")) return 0;
    if (r->actor==51 && !r->reflex) {
        if (!actor || actor!=s->actor || count!=9 || r->family!=15 || r->model!=39 ||
            r->group || r->event[0] || r->destination[0] || !oso_rr_running()) goto bad;
        if (s->phase==RC_GATE && r->from==1 && r->to==6 && now==s->start &&
            p->phase==OSO_RP_ARMED && oso_rr.phase==OSO_RR_HOLD) {
            s->movie=oso_rp_controller(1,6);
            s->ray=p->ray;
            s->vehicle=p->vehicle;
            s->energy=oso_mine_movie_find(25,18,23,0);
            s->proxy=oso_mine_movie_find(37,24,31,0);
            s->speaker=oso_mine_movie_find(49,15,38,0);
            if (!oso_rc_bound() || !oso_rc_cast(1,6) || !oso_rc_live()) goto bad;
            s->phase=RC_ARMED;
            return 1;
        }
        if (!oso_rc_bound() || !oso_rc_live() || g_stEngineStructure.g_hNextMainActor) goto bad;
        if (s->phase==RC_SPEAKER && r->from==6 && r->to==4 && now==s->start+1+s->stopped_wait &&
            (!s->stopped_wait || (oso_launch_c2() && oso_launch_terminal())) &&
            p->phase==OSO_RP_MOVIE && oso_rr.phase==OSO_RR_HOLD && !oso_movie_actor &&
            !oso_cut && !oso_cut_group && !oso_scene_destination && !oso_scene_id() &&
            oso_rc_cast(6,4) && oso_rc_locked() && oso_mine_movie_rule(s->movie,1) &&
            (oso_std(s->actor)->ulCustomBits&(1ul<<27)) &&
            s->boss==oso_mine_movie_find(20,16,19,1) && oso_std(s->boss)->ucHitPoints) {
            if (oso_mine_movie_mind(s->ray,46,0,2,115,523)) s->hero_mode=2;
            else if (oso_rc_survivor() && oso_mine_movie_mind(s->ray,46,41,37,115,523))
                s->hero_mode=37;
            else if (oso_launch_c2() && oso_launch_terminal()) s->hero_mode=45;
            else goto bad;
            for (int i=0;i<24;i++) if (!oso_ly_text(s->movie,15,120,i,20069+i)) goto bad;
            oso_movie_actor=51;
            strcpy(r->event,"SCENE");
            oso_dispatch(r);
            if (!oso_cut) { oso_movie_actor=0; goto bad; }
            s->token=oso_cut;
            s->playing=4;
            s->phase=RC_PLAY;
            return 1;
        }
        if (!oso_rc_token() || r->from!=s->playing || !oso_rc_cast(r->from,r->to)) goto bad;
        if (s->phase==RC_OFF && r->to==8 && s->approved && s->approved==now &&
            oso_rr.phase==OSO_RR_SKIP && oso_rc_locked() && oso_mine_movie_rule(s->movie,2)) {
            s->phase=RC_SKIP;
            s->playing=8;
            return 1;
        }
        if (r->to==2 && ((s->phase==RC_OFF && p->phase==OSO_RP_CLEANUP &&
                          oso_mine_movie_rule(s->movie,3)) ||
                         (s->phase==RC_SKIP && oso_rr.phase==OSO_RR_SKIP_CLEAN &&
                          oso_mine_movie_rule(s->movie,2))) &&
            oso_ri_signal(s->movie)==104 && oso_ly_value(s->movie,110,2608,eDsgVarType_Integer,1) &&
            !(oso_std(s->ray)->ulCustomBits&0x12000ul) && oso_reflex(s->ray,14) &&
            (s->hero_mode==2 || (s->hero_mode==37 && oso_rc_survivor()) ||
             (s->hero_mode==45 && oso_launch_c2())) &&
            oso_mine_movie_mind(s->ray,46,s->hero_mode,10,115,523)) {
            s->phase=RC_CLEAN;
            return 1;
        }
        goto bad;
    }
    if (!oso_rc_token()) return 0;
    if (r->reflex && r->from==14 && actor==g_stEngineStructure.g_hMainActor) {
        /* #24's mount itself changes stopped Ray from R14 to R2. */
        if (s->hero_mode==45 && s->phase==RC_ENERGY && p->phase==OSO_RP_BOARD &&
            actor==s->ray && r->actor==1 && !r->family && !r->model && r->to==2 &&
            oso_rc_bound() && oso_launch_c2() && oso_reflex(actor,2) &&
            oso_mine_movie_mind(actor,46,45,10,115,523)) return 1;
        if (actor!=s->ray || r->actor!=1 || r->family || r->model || r->to!=4 ||
            s->phase!=RC_CLEAN || !oso_rc_bound() || !oso_reflex(s->ray,4) ||
            (oso_std(s->ray)->ulCustomBits&0x12000ul) ||
            !oso_mine_movie_mind(s->ray,46,10,2,115,523)) goto bad;
        s->phase=RC_RAY;
        return 1;
    }
    if (r->actor!=24 || !r->reflex || actor!=s->vehicle) return 0;
    /* #51 has already retired. P62 saw #24 I1/21->13 and the queue;
     * only R1->3 completes the launch. The next actor tick must validate
     * actual installation before P72 can elect or publish any pilot. */
    if (s->phase!=RC_ENERGY || count!=3 || r->family!=17 || r->model!=22 ||
        r->from!=1 || r->to!=3 || !oso_rc_bound() || !oso_rr_running() ||
        !oso_rc_live() || p->phase!=OSO_RP_QUEUED || p->queued!=now ||
        oso_rr.phase!=OSO_RR_HOLD || !oso_razor_party_active() ||
        !oso_reflex(s->vehicle,3) || s->boss!=oso_mine_movie_find(20,16,19,1) ||
        s->body!=oso_mine_movie_mind(s->boss,25,0,24,71,359)) goto bad;
    strcpy(r->event,"END_SCENE");
    oso_dispatch(r);
    if (!oso_cut) oso_movie_actor=0;
bad:
    if (getenv("OSO_RAZOR_INTERMISSION_LOG") && (s->phase || r->actor==51) &&
        !(r->actor==24 && !oso_cut && s->phase==RC_ENERGY))
        fprintf(stderr,"C2 edge rejected %lu actor %ld %lu->%lu movie %u party %u hold %u mode %u\n",
                now,(long)r->actor,(unsigned long)r->from,(unsigned long)r->to,
                s->phase,p->phase,oso_rr.phase,s->hero_mode);
    oso_rc_cancel();
    return 1;
}

/* World publication also runs on a wipe, when actor tick and director
 * flush are bypassed. No fabricated handback on a dropped callback.
 * Allow paired one-frame inactive-sector moves during playback. */
void oso_razor_movie_check(void)
{
    OsoRazorMovie *s=&oso_rc;
    if (!s->phase) return;
    if (!oso_director_host() || !oso_visit_started || oso_life_wiped() ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || !oso_rr_bound()) goto abort;
    if (s->token && (!oso_rc_token() || !oso_rc_bound())) goto abort;
    if (!oso_rr_running()) return;
    if (!s->token) {
        if (s->phase==RC_SPEAKER && s->stopped_wait && oso_rc_bound() &&
            g_stEngineStructure.stEngineTimer.ulTrameNumber==s->start+1 &&
            oso_launch_c2() && oso_launch_terminal() && oso_rc_live() && oso_rc_cast(1,6)) return;
        if (s->phase!=RC_ARMED || s->start!=g_stEngineStructure.stEngineTimer.ulTrameNumber) goto abort;
        return;
    }
    if (!oso_rc_live() || ++s->steps>RC_MAX_STEPS || g_stEngineStructure.g_hNextMainActor) goto abort;
    if (s->phase<=RC_SKIP) {
        if (oso_rc_locked() && oso_rc_cast(s->playing==4 ? 6 : 4,s->playing)) return;
    } else if (s->phase<=RC_RAY && s->movie==oso_rp_controller(s->playing,2) &&
               !(oso_std(s->ray)->ulCustomBits&0x12000ul)) return;
    else if (s->phase==RC_ENERGY && oso_razor_party.phase==OSO_RP_BOARD) return;
abort:
    if (getenv("OSO_RAZOR_INTERMISSION_LOG"))
        fprintf(stderr,"C2 publication rejected %lu movie %u party %u hold %u mode %u\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                s->phase,oso_razor_party.phase,oso_rr.phase,s->hero_mode);
    oso_rc_cancel();
}
#endif
