/* GameEng.c, in the director just before oso_dispatch. A scene is accepted
 * once, but a guest is borrowed only for the duration of one native step. */
#ifndef OSO_CINEMATIC_HOLD_H
#define OSO_CINEMATIC_HOLD_H

typedef struct {
    OsoRule start;
    unsigned long frame; /* native visit frame, not the supervisor tick */
} OsoCinematicOpening;

/* The two automatic movies enter playback from OLD_THX. The reviewed
 * End_10 rule owns the earlier edge, before THX_Spielberg reaches 4. */
static const OsoCinematicOpening oso_cinematic_openings[] = {
    /* Player-triggered; only this exact opening has a dynamic frame. */
    {{"Vulca_20", "SCENE", "", 61,19,24,0,3,4,0},0},
    {{"Jail_10",  "SCENE",         "",         15,12,14,0,6,4,0},3},
    {{"End_10",   "SCENE_TO_EXIT", "staff_10", 12,10,11,0,1,5,1},1},
    {{"Staff_10", "SCENE",         "",         17,12,16,0,6,4,0},2}
};

typedef struct {
    const OsoRule *profile;
    void *world, *main, *guest;
    void *recap;
    unsigned long phase;
    unsigned long token;
    uint64_t lease;
    int seat;
} OsoCinematicHold;
static OsoCinematicHold oso_cinematic;
/* Seat_11 has no shared movie token. Its rider and landing are tracked
 * independently; retain the binding for only one borrowed guest step. */
static OsoCinematicHold oso_chair_step;

static int oso_cinematic_current(const OsoRule *p)
{
    return oso_cut && oso_cut==oso_scene_id() && oso_visit_started &&
           !oso_outer && !oso_entry_actor && !oso_final_group &&
           oso_director_host() && oso_director_map_equal(p->level,g_stEngineStructure.szLevelName) &&
           oso_cut_group==p->group && (p->group ?
               !oso_movie_actor && oso_scene_destination &&
               oso_director_map_equal(p->destination,oso_scene_destination) :
               oso_movie_actor==p->actor && !oso_scene_destination);
}

/* Call only after successful scene_begin and publication of the director's
 * identity; pass NULL on finish/teardown. Never retain a stack edge. */
static void oso_cinematic_scene(const OsoRule *r)
{
    oso_cinematic=(OsoCinematicHold){0};
    if (!r || !gp_stDynamicWorld || !g_stEngineStructure.g_hMainActor) return;
    for (unsigned i=0;i<sizeof oso_cinematic_openings/sizeof oso_cinematic_openings[0];++i) {
        const OsoCinematicOpening *opening=oso_cinematic_openings+i;
        const OsoRule *p=&opening->start;
        if ((opening->frame && opening->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber) ||
            !oso_same_edge(r,p) || r->group!=p->group || strcmp(r->event,p->event) ||
            !oso_director_map_equal(r->destination,p->destination) || !oso_cinematic_current(p))
            continue;
        oso_cinematic.profile=p;
        oso_cinematic.world=gp_stDynamicWorld;
        oso_cinematic.main=g_stEngineStructure.g_hMainActor;
        oso_cinematic.token=oso_cut;
        return;
    }
}

/* Raycap is a results screen, without a movie token. Its controller
 * disables the canonical hero's AI while it owns the menu. Follow only
 * its own observed 1->2->3->4 initialization, never a generic NoAI bit. */
static void oso_recap_edge(void *actor,const OsoRule *r)
{
    OsoCinematicHold *s=&oso_cinematic;
    if (r->actor!=12 || r->family!=10 || r->model!=11 || r->reflex ||
        !oso_director_map_equal(r->level,"Raycap")) return;
    if (actor && r->from==1 && r->to==2 && !oso_cut &&
        g_stEngineStructure.stEngineTimer.ulTrameNumber==1 && gp_stDynamicWorld &&
        g_stEngineStructure.g_hMainActor && oso_director_host()) {
        *s=(OsoCinematicHold){0};
        s->world=gp_stDynamicWorld;
        s->main=g_stEngineStructure.g_hMainActor;
        s->recap=actor;
        s->phase=2;
    } else if (s->recap) {
        if (actor==s->recap && r->from==s->phase && r->to==r->from+1 && r->to<=4)
            s->phase=r->to;
        else *s=(OsoCinematicHold){0};
    }
}

static int oso_staging_current(const OsoCinematicHold *s)
{
    if (s->recap) {
        MS_tdxHandleToStandardGame st=oso_std(s->main);
        return !oso_cut && !oso_scene_id() && !oso_outer && !oso_entry_actor && !oso_final_group &&
               oso_visit_started && oso_director_host() &&
               oso_director_map_equal("Raycap",g_stEngineStructure.szLevelName) &&
               st && (st->ulCustomBits&GAM_C_CustBitNoAI);
    }
    if (!s->profile || !oso_cinematic_current(s->profile)) return 0;
    if (s->profile->actor==61) {
        /* Vulca publishes its token after dispatch. The native script
         * holds Ray via NoAI + NoAnimPlayer; reflex 14 starts at handback. */
        MS_tdxHandleToStandardGame st=oso_std(s->main);
        return oso_vulca_prompt()==s->token && st &&
               (st->ulCustomBits&0x12000ul)==0x12000ul;
    }
    return oso_reflex(s->main,14);
}

/* Only the native tally controller reads the global confirmation here.
 * If P1 has left voluntarily (or the reservation expired), accept Space
 * from a living owner. The retail script still checks tally readiness,
 * sets the exit identifiers and selects Bonux or Mapmonde itself. */
long oso_recap_button(void *actor,void *entry,long pressed)
{
    const OsoCinematicHold *s=&oso_cinematic;
    unsigned live;
    if (!actor || s->recap!=actor || s->phase!=4 || s->world!=gp_stDynamicWorld ||
        s->main!=g_stEngineStructure.g_hMainActor || !oso_staging_current(s) ||
        oso_bound_key(entry)!=32u || oso_player_actor(1)) return pressed;
    if (oso_owner_id(0) || oso_reconnecting() || oso_party_paused() || oso_life_wiped()) return 0;
    live=oso_campaign_live(1);
    for (int seat=2;seat<=4;++seat)
        if ((live&(1u<<(seat-1))) && oso_owner_id(seat-1) && oso_actor_generation(seat) &&
            (oso_actor_keys(seat)&32u)) return 1;
    return 0;
}

/* Query again in ia_dnm.c AFTER native AI, immediately before mechanics.
 * A lethal hit, terminal reflex, freed slot or scene change during AI wins.
 * No HP, death mask, transform, speed, input or persistent flag writes. */
int oso_cinematic_hold(void *actor)
{
    const OsoCinematicHold *s=oso_chair_step.guest ? &oso_chair_step : &oso_cinematic;
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    if (!actor || actor!=s->guest || !s->lease || s->token!=oso_cut ||
        s->world!=gp_stDynamicWorld || s->main!=g_stEngineStructure.g_hMainActor ||
        actor!=oso_player_actor(s->seat) || s->lease!=oso_actor_generation(s->seat) ||
        !(s==&oso_chair_step ? oso_chair_active() : oso_staging_current(s)) ||
        so->hFatherDyn!=s->world || !(oso_campaign_live(1)&(1u<<(s->seat-1)))) return 0;
    st=oso_std(so);
    return st && st->ucHitPointsMax && (st->ucMiscFlags&GAM_C_Always);
}

/* Bracket oso_native_step only for a successful managed pad borrow. Look
 * up the live slot, never the Always pool index or the opening roster.
 * P1 may be vacant: its native template still owns the locked reflex. */
static void oso_cinematic_step(void *actor)
{
    OsoCinematicHold *s=&oso_cinematic;
    s->guest=NULL;
    oso_chair_step.guest=NULL;
    if (actor && oso_chair_active()) {
        s=&oso_chair_step;
        s->world=gp_stDynamicWorld;
        s->main=g_stEngineStructure.g_hMainActor;
    } else if (!actor || (!s->token && !s->recap) || actor==s->main) return;
    for (int seat=2;seat<=4;++seat) if (actor==oso_player_actor(seat)) {
        s->seat=seat;
        s->lease=oso_actor_generation(seat);
        s->guest=actor;
        if (!oso_cinematic_hold(actor)) s->guest=NULL;
        return;
    }
}
#endif
