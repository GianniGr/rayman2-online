/* Four-seat dedicated server decisions only. No raw engine pointers or wall-clock
 * timers. The adapter owns death events, collision queries and verified restores. */
#ifndef OSO_RESPAWN_H
#define OSO_RESPAWN_H

#define OSO_SEAT1 1u
#define OSO_SEAT2 2u
#define OSO_BOTH 3u
#define OSO_SEAT3 4u
#define OSO_SEAT4 8u
#define OSO_RESPAWN_TICKS 600u

typedef enum {
    OSO_FREE_PLAY = 0, OSO_SCRIPTED_PART = 1, OSO_BOSS_FIGHT = 2
} OsoEncounter;

typedef enum {
    OSO_CONTINUE, OSO_SPECTATE, OSO_RESPAWN_NEXT_TO_SURVIVOR,
    OSO_RESTORE_CHECKPOINT, OSO_WAIT_FOR_CHECKPOINT, OSO_WAIT_FOR_COMMIT,
    OSO_WAIT_FOR_ROSTER
} OsoAction;

/* Checkpoints are immutable server-side records. Set a bit only after the
 * corresponding component has been captured AND validated for restoration. */
enum {
    OSO_CP_PLAYERS = 1, OSO_CP_ACTORS = 2, OSO_CP_COLLECTIBLES = 4,
    OSO_CP_LEVEL = 8, OSO_CP_SCRIPTS = 16, OSO_CP_PROGRESS = 32,
    OSO_CP_ALL = 63
};
typedef struct {
    unsigned long id;
    unsigned parts;
} OsoCheckpoint;
typedef struct {
    unsigned present;               /* Seat mask. Missing is not dead. */
    unsigned deaths;                /* New actor-owned events this tick. */
    unsigned grounded;              /* Surviving actors with confirmed support. */
    unsigned safe_neighbor;         /* Near that seat: floor + clearance + hazard checks. */
    int gates_known;                /* Fail closed on a level without verified gate events. */
} OsoLifeFrame;
typedef struct {
    unsigned dead;
    unsigned remaining;
    OsoEncounter encounter;
    unsigned long token;            /* One token for the whole encounter, not each phase. */
    unsigned long generation;       /* Last issued action, reject stale acknowledgments. */
    OsoAction pending;
    OsoCheckpoint recovery;
    int clock_paused;                /* Housekeeping and death events continue. */
    unsigned roster;                 /* Zero retains legacy two-player policy. */
    unsigned ticks[4], issued_dead, cursor;
    /* Entry eligibility lasts for one encounter and one seat generation.
       A reserved living participant can be briefly absent from roster. */
    unsigned participants, reserved_alive;
} OsoLife;
typedef struct {
    OsoAction action;
    unsigned dead, follow;
    unsigned long generation, checkpoint;
} OsoDecision;

/* Use terminal events from the outer script, never phase transitions or
 * temporary disappearance of a boss. A scene inside a boss keeps its token. */
static int oso_life_begin(OsoLife *s, OsoEncounter kind, unsigned long token)
{
    if (!token || (kind != OSO_SCRIPTED_PART && kind != OSO_BOSS_FIGHT)) return 0;
    if (s->token) return s->token == token && s->encounter == kind;
    s->token = token;
    s->encounter = kind;
    s->participants=(s->roster ? s->roster : OSO_BOTH) & ~s->dead;
    s->reserved_alive=0;
    return 1;
}

static int oso_life_finish(OsoLife *s, OsoEncounter kind, unsigned long token)
{
    if (!token || s->token != token || s->encounter != kind) return 0;
    s->token = 0;
    s->encounter = OSO_FREE_PLAY;
    s->participants=s->reserved_alive=0;
    return 1;
}

/* A spectator who arrives during a locked encounter must neither take
 * control nor count as a survivor. The normal placement transaction brings
 * them in once the terminal callback and any outro have both completed. */
static void oso_life_roster(OsoLife *s, unsigned active)
{
    unsigned arrivals=active & ~s->roster, i;
    s->dead &= active;
    if (s->token) s->dead |= arrivals;
    for (i=0;i<4;i++) if (((~active)|arrivals) & (1u<<i)) s->ticks[i]=0;
    s->roster=active;
}

static unsigned oso_life_timer(const OsoLife *s)
{
    unsigned i, t = OSO_RESPAWN_TICKS;
    for (i = 0; i < 4; ++i)
        if ((s->dead & (1u << i)) && s->ticks[i] < t) t = s->ticks[i];
    return s->dead ? t : 0;
}

static unsigned oso_life_participants(const OsoLife *s, unsigned active)
{
    return s->token ? active & s->participants : active;
}

static int oso_life_waiting(const OsoLife *s)
{
    /* Presence files retain the owner while its eight-second relay lease
       is valid. A disconnected spectator or dead player grants no grace. */
    return s->token && (s->reserved_alive & s->participants & ~s->roster) &&
           !(s->participants & s->roster & ~s->dead);
}

/* Kept only in this server process. A held owner ID survives a transport
 * loss, while a voluntary departure or expiry invalidates the record. */
typedef struct {
    unsigned long owner;
    unsigned hp, dead, ticks, returning, used;
} OsoReturn;

static inline unsigned oso_life_presence(OsoLife *s, OsoReturn slots[4],
                                        const unsigned long owners[4], unsigned active)
{
    unsigned i, changed = active ^ s->roster;
    for (i=0;i<4;i++) {
        unsigned b=1u<<i;
        OsoReturn *r=&slots[i];
        if (r->owner!=owners[i]) {
            unsigned used=r->used;
            *r=(OsoReturn){0};
            r->used=used;
            r->owner=owners[i];
            if (s->roster & b) changed |= b;
            s->dead &= ~b;
            s->roster &= ~b;
            s->participants &= ~b;
            s->reserved_alive &= ~b;
        } else if (r->owner && (s->roster & b) && !(active & b)) {
            r->dead=!!(s->dead & b);
            /* A locked fight releases the entire team at its terminal
               event, including dead teammates who reconnect after it. */
            r->ticks=s->token ? 0u : s->ticks[i];
            if ((s->participants & b) && !r->dead) s->reserved_alive |= b;
            else s->reserved_alive &= ~b;
        }
    }
    oso_life_roster(s,active);
    for (i=0;i<4;i++) {
        OsoReturn *r=&slots[i];
        unsigned b=1u<<i;
        if (!r->owner || !(active & changed & b)) continue;
        /* A same-generation living participant resumes with their own HP.
           A replacement, a dead participant or a new arrival must spectate. */
        if (s->token && (s->participants & s->reserved_alive & b) && !r->dead) {
            s->dead &= ~b;
        } else if (r->dead) {
            s->dead |= b;
            s->ticks[i]=s->token ? 0 : r->ticks;
        }
        s->reserved_alive &= ~b;
        r->returning=!(s->dead & b) && r->used;
        r->used=1;
    }
    s->remaining=oso_life_timer(s);
    return changed;
}

/* Once per authoritative simulation step, AFTER gathering events from all
 * characters. Execute an issued action synchronously before resuming the engine. */
static OsoDecision oso_life_step(OsoLife *s, OsoLifeFrame f, OsoCheckpoint cp)
{
    OsoDecision d = { OSO_CONTINUE, 0, 0, 0, 0 };
    unsigned i, roster = s->roster ? s->roster : OSO_BOTH;
    unsigned present = roster & f.present;
    unsigned required = oso_life_participants(s,roster);
    if (s->pending != OSO_CONTINUE) {
        d.action = OSO_WAIT_FOR_COMMIT;
        d.dead = s->dead;
        return d;
    }
    if (oso_life_waiting(s)) {
        d.action=OSO_WAIT_FOR_ROSTER;
        d.dead=s->dead;
        return d;
    }
    s->dead &= roster;
    if (s->token) s->dead |= roster & ~required;
    for (i = 0; i < 4; ++i) {
        unsigned b = 1u << i;
        if (s->dead & b) {
            if (!s->clock_paused && present == roster && s->ticks[i]) --s->ticks[i];
        } else if (f.deaths & present & b) {
            s->dead |= b;
            s->ticks[i] = OSO_RESPAWN_TICKS;
        } else s->ticks[i] = 0;
    }
    s->remaining = oso_life_timer(s);
    d.dead = s->dead;
    /* A death in this frame may leave only an absent living participant.
       Do not pin or issue a checkpoint while their lease is valid. */
    if (oso_life_waiting(s) || (present & required) != required || (roster & ~15u)) {
        d.action = OSO_WAIT_FOR_ROSTER;
        return d;
    }
    if (s->dead == roster) {
        s->remaining = 0;
        /* Wipe outranks every encounter gate. Pin the exact checkpoint,
         * including its collectible state, across failed or deferred retries. */
        if (!s->recovery.id) s->recovery = cp;
        if (!s->recovery.id || cp.id != s->recovery.id ||
            (cp.parts & OSO_CP_ALL) != OSO_CP_ALL) {
            d.action = OSO_WAIT_FOR_CHECKPOINT;
            return d;
        }
        d.action = OSO_RESTORE_CHECKPOINT;
        d.checkpoint = s->recovery.id;
    } else if (s->dead) {
        unsigned alive = roster & ~s->dead;
        unsigned safe = alive & f.grounded & f.safe_neighbor;
        d.follow = alive & (0u - alive);
        if (s->remaining || s->clock_paused || !f.gates_known || s->token || !safe) {
            d.action = OSO_SPECTATE;
            return d;
        }
        /* One synchronous commit at a time. Rotate past failed placements. */
        for (i = 0; i < 4; ++i) {
            unsigned idx = (s->cursor + i) % 4;
            if ((s->dead & (1u << idx)) && !s->ticks[idx]) {
                d.dead = 1u << idx;
                s->cursor = (idx + 1) % 4;
                break;
            }
        }
        d.follow = safe & (0u - safe);
        d.action = OSO_RESPAWN_NEXT_TO_SURVIVOR;
    } else {
        return d;
    }
    s->pending = d.action;
    s->issued_dead = d.dead;
    if (!++s->generation) ++s->generation;
    d.generation = s->generation;
    return d;
}

/* No resurrection until the authoritative transaction succeeds. A full
 * restore must also supply the checkpoint's original encounter identity. */
static int oso_life_commit(OsoLife *s, OsoDecision d, int success,
                           OsoEncounter restored, unsigned long token)
{
    if (!d.generation || d.generation != s->generation || d.action != s->pending ||
        s->pending == OSO_CONTINUE || d.dead != s->issued_dead) return 0;
    if (s->pending == OSO_RESTORE_CHECKPOINT && d.checkpoint != s->recovery.id) return 0;
    if (success && s->pending == OSO_RESTORE_CHECKPOINT) {
        if ((restored == OSO_FREE_PLAY && token) ||
            (restored != OSO_FREE_PLAY && (!token ||
             (restored != OSO_BOSS_FIGHT && restored != OSO_SCRIPTED_PART)))) return 0;
        s->token = token;
        s->encounter = restored;
        s->participants=token ? (s->roster ? s->roster : OSO_BOTH) : 0;
        s->reserved_alive=0;
    }
    if (success) {
        unsigned i;
        s->dead &= ~d.dead;
        for (i = 0; i < 4; ++i)
            if (d.dead & (1u << i)) s->ticks[i] = 0;
        s->remaining = oso_life_timer(s);
        s->recovery.id = 0;
        s->recovery.parts = 0;
    }
    s->pending = OSO_CONTINUE;
    return 1;
}
#endif
