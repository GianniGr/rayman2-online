/* GameEng.c: include in the director after oso_hub_identity. The native
 * controller owns the dialogue, waypoint, selection and destination. */
#ifndef OSO_HUB_DELEGATE_H
#define OSO_HUB_DELEGATE_H

/* Always.c: return oso_seat_key(&oso_native,seat,bit) for a valid applied
 * sample, 0 for missing/expired input. Real IPT durations are never zero. */
extern int oso_actor_key_state(int seat,unsigned bit);

typedef struct {
    void *controller,*marker;
    unsigned long press_frame;
    unsigned candidates;
    int phase; /* #34: 4 jumping, 5 entered */
    int neutral,confirmed;
} OsoHubEntry;

typedef struct {
    void *main, *actor;
    uint64_t lease;
    unsigned long owner, frame, connection;
    int seat, armed, sampled;
    /* A lost selection stays invalid even across a same-owner reconnect. */
    int selection; /* 0: none, 1: current driver, -1: lost driver */
    OsoHubEntry entry;
} OsoHubDelegate;
static OsoHubDelegate oso_hub_delegate;

static void oso_hub_delegate_reset(void)
{
    oso_hub_delegate=(OsoHubDelegate){0};
}

static int oso_hub_standalone(void)
{
    const char *expected, *local;
    if (!oso_director_map_equal(g_stEngineStructure.szLevelName,"Mapmonde") ||
        !oso_director_host()) return 0;
    expected=getenv("OSO_EXPECT_MAP");
    local=getenv("OSO_LOCAL_FIRST");
    return expected && oso_director_map_equal(expected,"Mapmonde") &&
           (!local || strcmp(local,"1"));
}

static int oso_hub_playable(void)
{
    return oso_stage!=OSO_ENCOUNTER_DEFEATED && !oso_party_paused() &&
           !oso_reconnecting() && !oso_life_wiped();
}

static int oso_hub_cursor(HIE_tdstSuperObject *so,int clone)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    if (!st || !!(st->ucMiscFlags&GAM_C_Always)!=clone ||
        (clone ? st->otObjectPersonalType<65536 || st->otObjectPersonalType>65538
               : st->otObjectPersonalType!=34)) return 0;
    return oso_hub_identity(so,st,9,14,"Lums","YAM_Lums") && !oso_hero_terminal(so);
}

/* Never treat the always-allocated seat-one template as a connected P1.
 * A retained owner, even without an actor, rules out all delegates. */
static int oso_hub_eligible(int seat)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    HIE_tdstSuperObject *actor=oso_player_actor(seat);
    unsigned bit=1u<<(seat-1);
    if (!actor || !oso_owner_id(seat-1) || !oso_actor_generation(seat) ||
        !(bit & oso_active_roster() & oso_combat_roster() & ~oso_campaign_deaths())) return 0;
    if (seat==1) return actor==main && oso_hub_cursor(main,0);
    return !oso_player_actor(1) && !oso_owner_id(0) && actor!=main &&
           oso_hub_cursor(main,0) && oso_hub_cursor(actor,1);
}

static void oso_hub_disarm(OsoHubDelegate *s)
{
    if (s->selection) s->selection=-1;
    s->armed=s->sampled=s->entry.neutral=s->entry.confirmed=0;
    s->connection=0;
}

/* Re-resolve the slot before every borrow, condition and delayed request.
 * A freed Always address alone cannot identify its replacement. */
static int oso_hub_current(void)
{
    OsoHubDelegate *s=&oso_hub_delegate;
    if (!s->seat) return 0;
    if (s->main==g_stEngineStructure.g_hMainActor && s->actor==oso_player_actor(s->seat) &&
        s->owner==oso_owner_id(s->seat-1) && s->lease==oso_actor_generation(s->seat) &&
        oso_hub_eligible(s->seat)) return 1;
    oso_hub_disarm(s);
    s->seat=0;
    return 0;
}

/* Once per host step, after oso_actor_tick and oso_life_sync_roster.
 * Elect in seat order only on a vacancy. A late lower seat cannot steal
 * the current lease halfway through a dialogue or selection. */
static void oso_hub_delegate_tick(void)
{
    OsoHubDelegate *s=&oso_hub_delegate;
    if (!oso_hub_standalone()) {
        oso_hub_delegate_reset();
        return;
    }
    if (!oso_hub_current()) {
        for (int seat=1;seat<=4;++seat) if (oso_hub_eligible(seat)) {
            s->seat=seat;
            s->main=g_stEngineStructure.g_hMainActor;
            s->actor=oso_player_actor(seat);
            s->owner=oso_owner_id(seat-1);
            s->lease=oso_actor_generation(seat);
            break;
        }
    }
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (s->seat) {
        /* Reuse the applied driver sample (including native P1). RESUME
         * can rotate the socket between steps without changing the actor. */
        unsigned keys=0;
        unsigned long connection=oso_bonus_sample(s->seat,&keys);
        if (!connection || !oso_hub_playable()) {
            s->armed=s->sampled=s->entry.neutral=s->entry.confirmed=0;
            return;
        }
        if (s->connection && connection!=s->connection) oso_hub_disarm(s);
        s->connection=connection;
        s->sampled=1;
        if (!(keys&63u)) s->armed=1;
        if (s->entry.marker && !s->entry.confirmed) {
            if (s->entry.neutral && keys==16) s->entry.confirmed=1;
            s->entry.neutral=keys==0;
        }
    }
}

/* Always.c: 0 leaves native input alone. For 2..4 borrow only the four
 * direction entries for the fixed cursor's step and restore on leave. */
int oso_hub_cursor_seat(void *actor)
{
    OsoHubDelegate *s=&oso_hub_delegate;
    if (s->seat<2 || !actor || actor!=g_stEngineStructure.g_hMainActor || !s->armed ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_hub_standalone() || !oso_hub_playable() || !oso_hub_current()) return 0;
    return s->seat;
}

/* AI/Cond.c: eCond_JustPressedBut only. The fixed Murfy has 3/3 HP,
 * unlike the 0/0 controller. Neither the clones nor any other reader of
 * Space or A should see a substituted action. */
long oso_hub_button(void *actor,void *entry,long pressed)
{
    OsoHubDelegate *s=&oso_hub_delegate;
    MS_tdxHandleToStandardGame st;
    unsigned key;
    char name[16];
    if (!actor || !entry || !oso_hub_standalone()) return pressed;
    st=oso_std(actor);
    if (!st || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll))) return pressed;
    key=oso_bound_key(entry);
    if (key==32 && st->otObjectPersonalType==83 && st->otObjectFamilyType==28 &&
        st->otObjectModelType==33) {
        oso_type_label(name,28,0);
        if (strcmp(name,"murfy")) return pressed;
        oso_type_label(name,33,1);
        if (strcmp(name,"SDZ_MurfyMM")) return pressed;
    } else if (key!=16 || st->otObjectPersonalType!=33 ||
               !oso_hub_identity(actor,st,12,13,"RayMMonde","JAC_RayMonde")) return pressed;

    if (!oso_player_actor(1)) {
        int seat=oso_hub_cursor_seat(g_stEngineStructure.g_hMainActor);
        pressed=seat && oso_actor_key_state(seat,key)==1;
    }
    if (pressed && key==16) {
        s->selection=oso_hub_current() ? 1 : -1;
        s->entry=(OsoHubEntry){0};
        if (s->selection>0) {
            s->entry.controller=actor;
            s->entry.press_frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        }
    }
    return pressed;
}

/* Additional veto only. AND with oso_hub_map_request(actor): the native
 * marker edge, owner set, World unlock and first-exit checks still apply.
 * A replacement cannot validate an old selection just by being present. */
static int oso_hub_delegate_request(void)
{
    OsoHubDelegate *s=&oso_hub_delegate;
    if (!s->selection) return 1;
    /* A mismatched mailbox can precede the first sample on a new socket.
     * Wait for a verified binding before honoring a socket-bound press. */
    return s->selection>0 && oso_hub_standalone() && oso_hub_playable() && oso_hub_current() &&
           (!s->connection || s->sampled);
}

/* A JustPressedBut is only a poll. #34 must actually take the jump on
 * that step. Several Pastilles may enter 3 before #34 lands and dies.
 * The native caller, never edge order, decides which one is the door. */
static void oso_hub_entry_edge(void *actor,const OsoRule *edge)
{
    OsoHubEntry *e=&oso_hub_delegate.entry;
    if (!e->controller || edge->reflex || !oso_director_map_equal(edge->level,"Mapmonde")) return;
    if (edge->actor==34 || actor==e->controller) {
        if (actor==e->controller && edge->actor==34 && edge->family==12 && edge->model==13) {
            if (!e->phase && edge->from==2 && edge->to==4 &&
                e->press_frame==g_stEngineStructure.stEngineTimer.ulTrameNumber) {
                e->phase=4;
                return;
            }
            if (e->phase==4 && edge->from==4 && edge->to==5) {
                e->phase=5;
                return;
            }
        }
        *e=(OsoHubEntry){0};
        return;
    }
    if (!e->phase) return;
    for (unsigned i=0;i<OSO_HUB_MARKERS;i++) if (edge->actor==oso_hub_profile[i].id) {
        e->candidates&=~(1u<<i);
        if (e->phase==4 && oso_hub_markers[i].actor==actor) e->candidates|=1u<<i;
        break;
    }
}

/* Only after the normal marker/World/owner guard and a lost selection.
 * Bind the refused native call. A fresh neutral -> Jump by the current
 * driver can then authorize that same script's retry, not a new exit. */
static int oso_hub_retry(void *actor)
{
    OsoHubDelegate *s=&oso_hub_delegate;
    OsoHubEntry *e=&s->entry;
    if (s->selection!=-1 || e->phase!=5 || !oso_hub_standalone() ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber) return 0;
    for (unsigned i=0;i<OSO_HUB_MARKERS;i++) {
        if (!(e->candidates&(1u<<i)) || oso_hub_markers[i].actor!=actor) continue;
        if (!e->marker) e->marker=actor;
        return e->marker==actor && e->confirmed && oso_hub_current();
    }
    return 0;
}
#endif
