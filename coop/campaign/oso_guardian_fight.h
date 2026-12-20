/* Include in oso_director.h after oso_applied. Observe the actual EDGE before
 * rule dispatch (after logging and controller tracking), flush immediately
 * before oso_release_encounter, reset on visit teardown.
 * The controller's verified rising bit is latched by oso_guardian_world_bit.
 * The only recovery is a validated lost I6 pursuit, after LIFE settles. */
#if defined(OSO_DIRECTOR_TEST) && !defined(OSO_GUARDIAN_FIGHT_FIXTURE)
#define oso_guardian_fight_edge(actor,edge,count) ((void)0)
#define oso_guardian_fight_flush() ((void)0)
#define oso_guardian_fight_reset() ((void)0)
#elif !defined(OSO_GUARDIAN_FIGHT_H)
#define OSO_GUARDIAN_FIGHT_H

static unsigned long oso_token(void);
#define OSO_GUARDIAN_GROUP 1159ul
/* Active, Activable, DesactivateAtAll and Always. Ignore unrelated flags. */
#define OSO_GUARDIAN_FLAGS 0x17u

typedef struct {
    void *intro, *body, *world;
    unsigned long movie, handoff, hero, token, last_hit, deactivated;
    unsigned long behavior;
    unsigned hits, hp, maximum;
    int attempted, invalid, skipped_intro;
    unsigned pursuit;
    uint64_t lease;
    void *root;
    unsigned long retry;
} OsoGuardianFight;
static OsoGuardianFight oso_guardian_fight;

#if defined(RAYMAN2_REGRESS) && defined(OSO_TARGETING_H)
static void oso_guardian_resume(void);
#endif

static void oso_guardian_fight_reset(void)
{
    memset(&oso_guardian_fight,0,sizeof oso_guardian_fight);
#if defined(RAYMAN2_REGRESS) && defined(OSO_TARGETING_H)
    oso_guardian_capture_target=(OsoGuardianContact){0};
#endif
}

/* These are observations, not APPLIED rows. In particular there is no
 * behavior change when World 13 sets NoAI. RELEASE remains director-owned. */
static void oso_guardian_fight_trace(const char *event)
{
    if (!oso_trace) return;
    fprintf(oso_trace,"GUARDIAN %lu %s %lu %lu\n",
            (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
            event,OSO_GUARDIAN_GROUP,oso_guardian_fight.token);
    fflush(oso_trace);
}

static int oso_guardian_fight_key(void)
{
    unsigned word;
    return oso_world_cell_value(36,&word) ? !!(word & 64u) : -1;
}

static int oso_guardian_fight_bound(void)
{
    return oso_guardian_fight.token && oso_outer==oso_guardian_fight.token &&
           oso_group==OSO_GUARDIAN_GROUP && oso_kind==OSO_BOSS_FIGHT &&
           oso_stage==OSO_ENCOUNTER_ACTIVE && !oso_guardian_fight.invalid;
}

static MS_tdxHandleToStandardGame oso_guardian_fight_body(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    if (!st || st->otObjectPersonalType!=13 || st->otObjectFamilyType!=11 ||
        st->otObjectModelType!=13 || !oso_boss_identity(so) ||
        (st->ucHitPointsMax!=30 && st->ucHitPointsMax!=45 &&
         st->ucHitPointsMax!=60 && st->ucHitPointsMax!=75) ||
        st->ucHitPoints>st->ucHitPointsMax) return NULL;
    return st;
}

/* Preserve the last damage fraction, not a repeatedly rounded projection.
 * A fighter can disconnect and return between drops (oso_scale_step). */
static unsigned oso_guardian_fight_hp(unsigned maximum)
{
    const OsoGuardianFight *g=&oso_guardian_fight;
    unsigned hp=(g->hp*maximum+g->maximum/2u)/g->maximum;
    return !hp && g->hp ? 1u : hp;
}

static void oso_guardian_fight_begin(void *actor, const OsoRule *edge,
                                     MS_tdxHandleToStandardGame st, unsigned long frame)
{
    OsoGuardianFight *g=&oso_guardian_fight;
    unsigned long token;
    int i;
    if (g->attempted) return;
    g->attempted=1;
    if (!g->movie || !g->handoff || g->hero!=g->handoff || frame<=g->handoff ||
        !st || (st->ucMiscFlags & OSO_GUARDIAN_FLAGS)!=6u || st->ucHitPoints!=st->ucHitPointsMax ||
        oso_cut || oso_entry_actor || oso_outer || oso_final_group ||
        oso_stage!=OSO_ENCOUNTER_IDLE || oso_guardian_outro.stopped ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() ||
        oso_reconnecting() || oso_encounter_waiting() || oso_life_wiped() ||
        !oso_campaign_live(1) || oso_guardian_fight_key()!=0) return;
    /* Explicit rules (including the private 9001 lock) always take priority.
       Never share a group with an authored phase, terminal or finale. */
    for (i=0;i<oso_count;++i) {
        const OsoRule *r=oso_rules+i;
        if (oso_director_map_equal(r->level,edge->level) &&
            (oso_same_edge(r,edge) || r->group==OSO_GUARDIAN_GROUP ||
             !strcmp(r->event,"BOSS") || !strcmp(r->event,"SCRIPT"))) return;
    }
    token=oso_token();
    if (!oso_encounter_begin(OSO_BOSS_FIGHT,token)) return;
    g->body=actor;
    g->behavior=edge->to;
    g->hp=st->ucHitPoints;
    g->maximum=st->ucHitPointsMax;
    g->last_hit=frame;
    g->token=oso_outer=token;
    oso_terminal_group=oso_terminal_token=oso_phase_count=0;
    oso_pending_finale=0;
    oso_group=OSO_GUARDIAN_GROUP;
    oso_kind=OSO_BOSS_FIGHT;
    oso_stage=OSO_ENCOUNTER_ACTIVE;
    oso_guardian_fight_trace("BEGIN");
}

static void oso_guardian_fight_edge(void *actor, const OsoRule *edge, unsigned long count)
{
    OsoGuardianFight *g=&oso_guardian_fight;
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    MS_tdxHandleToStandardGame st;
    unsigned before;
    if (!actor || !oso_director_map_equal(edge->level,"Helic_30") ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,edge->level) ||
        !oso_visit_started || !oso_director_host() || oso_stage==OSO_ENCOUNTER_DEFEATED) return;
    /* The reviewed upper OLD_THX must actually be playing with group 2.
       The matching hero handoff can run on either side of the close edge. */
    if (!g->attempted && !edge->reflex && edge->actor==30 && edge->family==16 &&
        edge->model==20) {
        if (edge->from==1 && edge->to==6 && !oso_cut && !g->intro) {
            g->intro=actor; /* The SCENE rule runs just after this hook. */
        } else if (actor!=g->intro || !oso_cut || oso_cut_group!=2) {
            g->attempted=1;
        } else if (edge->from==6 && edge->to==4 && !g->movie) {
            g->movie=oso_cut;
        } else if (g->movie==oso_cut && count==9 && edge->from==4 && edge->to==8 &&
                   !g->skipped_intro && !g->handoff) {
            g->skipped_intro=1;
        } else if (g->movie==oso_cut && (!g->skipped_intro || count==9) &&
                   edge->from==(g->skipped_intro ? 8u : 4u) &&
                   edge->to==2 && !g->handoff) {
            g->handoff=frame;
        } else g->attempted=1;
        return;
    }
    if (edge->reflex) {
        if (!g->attempted && actor==g_stEngineStructure.g_hMainActor && edge->actor==1 &&
            !edge->family && !edge->model && edge->from==14 && edge->to==4 &&
            oso_reflex(actor,4)) g->hero=frame;
        return;
    }
    if (edge->actor==13 && oso_guardian_fight_bound()) {
        if (edge->family==2 && edge->model==12 && count==9 && edge->from==4 &&
            edge->to==5 && actor==oso_guardian_controller && !g->world)
            g->world=actor;
        else if (g->world) g->invalid=1;
        return;
    }
    if (edge->actor!=14 && actor!=g->body) return;
    st=edge->actor==14 && edge->family==11 && edge->model==13 && count==7 ?
       oso_guardian_fight_body(actor) : NULL;
    if (!g->token && edge->from==1 && edge->to==2) {
        oso_guardian_fight_begin(actor,edge,st,frame);
        return;
    }
    if (!oso_guardian_fight_bound()) return;
    if (actor!=g->body || !st || (st->ucMiscFlags & OSO_GUARDIAN_FLAGS)!=6u ||
        edge->from!=g->behavior || g->hits==3 || edge->to<2 || edge->to>7) {
        g->invalid=1;
        return;
    }
    g->behavior=edge->to;
    g->pursuit=0;
    g->retry=0;
    before=oso_guardian_fight_hp(st->ucHitPointsMax);
    if (edge->to!=5 && edge->to!=7) {
        if (st->ucHitPoints!=before) g->invalid=1;
        return;
    }
    /* PC behavior tables 2/3/4: bit 29, subtract 13, increment DSG 12,
       then recovery (5) twice and final fade (7) once. A duplicate 5
       without leaving recovery cannot supply a second reaction. */
    if (edge->from<2 || edge->from>4 || frame<=g->last_hit ||
        edge->to!=(g->hits==2 ? 7u : 5u) || !before ||
        st->ucHitPoints!=(before>13 ? before-13 : 0) ||
        (g->hits<2 && !st->ucHitPoints) || oso_guardian_fight_key()!=0 ||
        oso_guardian_outro.stopped) {
        g->invalid=1;
        return;
    }
    g->last_hit=frame;
    g->hp=st->ucHitPoints;
    g->maximum=st->ucHitPointsMax;
    ++g->hits;
}

/* Re-resolve by pointer, then by fixed identity. KillPerso can clear Active
 * before the next hierarchy update moves the object to the inactive list.
 * This actor remains Activable, so the NeverBack retirement hook is absent. */
static MS_tdxHandleToStandardGame oso_guardian_fight_find(void)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    int i;
    for (i=0;i<2;++i) if (roots[i])
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn)
            if (so==oso_guardian_fight.body) return oso_guardian_fight_body(so);
    return NULL;
}

static void oso_guardian_fight_flush(void)
{
    OsoGuardianFight *g=&oso_guardian_fight;
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    MS_tdxHandleToStandardGame st;
    int key;
#if defined(RAYMAN2_REGRESS) && defined(OSO_TARGETING_H)
    if (g->retry && g->retry==frame) oso_guardian_resume();
    g->retry=0;
#endif
    if (g->hits!=3 || !oso_guardian_fight_bound() || !oso_visit_started || !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Helic_30") ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() ||
        oso_reconnecting() || oso_encounter_waiting() || oso_life_wiped()) return;
    st=oso_guardian_fight_find();
    key=oso_guardian_fight_key();
    if (!st || !g->world || g->world!=oso_guardian_controller ||
        st->ucHitPoints!=oso_guardian_fight_hp(st->ucHitPointsMax)) {
        g->invalid=1;
        return;
    }
    /* r2awrafy: 4969 -> 7; 5017 clear-to-set key 1159 and flags 46 -> 43;
       5026 World 13's self bit 17 rises, still in behavior 5. No timer. */
    if (!g->deactivated && !key && (st->ucMiscFlags & OSO_GUARDIAN_FLAGS)==6u &&
        !oso_guardian_outro.stopped) return;
    if (key!=1 || (st->ucMiscFlags & OSO_GUARDIAN_FLAGS)!=3u || frame<=g->last_hit) {
        g->invalid=1;
        return;
    }
    if (!g->deactivated) {
        if (oso_guardian_outro.stopped) { g->invalid=1; return; }
        g->deactivated=frame;
        oso_guardian_fight_trace("DEACTIVATED");
    } else if (oso_guardian_outro.stopped && frame>g->deactivated) {
        oso_stage=OSO_ENCOUNTER_ENDING;
        oso_guardian_fight_trace("END");
    }
}
#endif
