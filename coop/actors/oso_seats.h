#ifndef OSO_SEATS_H
#define OSO_SEATS_H
#include <stdint.h>
#include "oso_controls.h"
#include <stddef.h>

typedef struct {
    uint64_t session, revision, tick, lease[4];
    unsigned occupied, ready, dead, keys[4];
    /* Host template guard: keep a pending identity without spawning. */
    uint64_t deferred[4];
} OsoSeatFrame;

typedef struct {
    void *actor;
    uint64_t lease;
    unsigned previous, current;
    unsigned char restore_hp, restore_max;
    /* Native IPT actions can inspect the signed number of steps since an
       edge. Keep distinct durations for charging and repeated button holds. */
    int duration[15];
} OsoSeat;

typedef struct {
    void *context;
    void *(*spawn)(void *, unsigned seat, uint64_t lease);
    void (*drop)(void *, unsigned seat, void *actor);
} OsoSeatOps;

typedef struct {
    OsoSeatOps ops;
    void *hero;
    uint64_t session, revision, localLease, tick;
    unsigned local, seen;
    OsoSeat slot[4];
    uint64_t reserved[4];
    unsigned joining;
} OsoSeats;

static inline unsigned oso_seat_bit(unsigned seat)
{
    return seat && seat <= 4 ? 1u << (seat - 1) : 0;
}

static inline void *oso_seat_actor(const OsoSeats *s, unsigned seat)
{
    return s && oso_seat_bit(seat) ? s->slot[seat - 1].actor : NULL;
}

static inline void oso_seat_remove(OsoSeats *s, unsigned i)
{
    if (!s || i >= 4) return;
    void *actor = s->slot[i].actor;
    s->slot[i] = (OsoSeat){0};
    if (actor && actor != s->hero)
        s->ops.drop(s->ops.context, i + 1, actor);
}

/* Called only after the host validates an atomic presence record. The
 * relay keeps the same owner ID during its reconnect reservation, even
 * though the socket generation changes. Inactive clones are still freed
 * by seats_apply. Retain only the lease, never their actor or inputs. */
static inline void oso_host_presence(OsoSeats *s, unsigned i, unsigned long previous,
    unsigned long owner, unsigned ready, uint64_t *serial)
{
    if (!s || !s->hero || i>=4 || !serial) return;
    if (previous!=owner) {
        s->reserved[i]=0;
        /* A reserved reconnect keeps its owner. Only a genuinely new
         * owner after the initial roster gets a one-shot placement. */
        s->joining &= ~(1u<<i);
        if (s->seen && owner && i+1!=s->local) s->joining |= 1u<<i;
        /* P1's native hero survives even when P1 is absent. A new owner
         * needs a fresh identity without closing the other three seats. */
        if (owner && i+1==s->local) s->localLease=++*serial;
        oso_seat_remove(s,i);
    }
    if (!owner || i+1==s->local) return;
    if (!(ready & (1u<<i))) {
        if (s->slot[i].lease) s->reserved[i]=s->slot[i].lease;
    } else if (s->slot[i].actor) {
        s->reserved[i]=0;
    } else if (s->reserved[i]) {
        /* Retain the reservation through a failed pool allocation. */
        s->slot[i].lease=s->reserved[i];
    }
}

/* Consume after a complete allocation batch. Leave failed allocations
 * pending, and never turn a pool rebuild into a second arrival. */
static inline unsigned oso_joined_now(OsoSeats *s,unsigned allocated)
{
    unsigned joined=s->joining & allocated;
    s->joining &= ~joined;
    return joined;
}

/* Keep health only for the same lease while its native actor is rebuilt. */
static inline void oso_seat_refresh(OsoSeats *s, unsigned i, unsigned char hp, unsigned char maximum)
{
    uint64_t lease = s->slot[i].lease;
    oso_seat_remove(s, i);
    s->slot[i].lease = lease;
    s->slot[i].restore_hp = hp;
    s->slot[i].restore_max = maximum;
}

/* Close before the native pool is torn down. */
static inline void oso_seats_close(OsoSeats *s)
{
    if (!s) return;
    for (unsigned i = 0; i < 4; ++i) oso_seat_remove(s, i);
    *s = (OsoSeats){0};
}

/* Start with OsoSeats s = {0}. Bind from the trusted join/load event. */
static inline int oso_seats_open(OsoSeats *s, OsoSeatOps ops, void *hero,
    unsigned local, uint64_t lease, uint64_t session, uint64_t revision)
{
    if (!s || s->hero || !hero || !oso_seat_bit(local) ||
        !lease || !ops.spawn || !ops.drop) return 0;
    s->ops = ops;
    s->hero = hero;
    s->local = local;
    s->localLease = lease;
    s->session = session;
    s->revision = revision;
    return 1;
}

/* A template hold may keep an absent guest's reconnect or refresh.
 * The owner-change path removes the slot and reservation together. */
static inline int oso_seat_can_defer(const OsoSeats *s, unsigned i, uint64_t lease)
{
    if (!s || s->local != 1 || !i || i >= 4 || !lease) return 0;
    const OsoSeat *p = &s->slot[i];
    if (p->actor || p->lease != lease) return 0;
    return s->reserved[i] ? s->reserved[i] == lease : p->restore_hp && p->restore_max;
}

/* Return 1 for a complete update, 0 to skip, -1 for loss of local lease,
   -2 for allocation failure. Never step actors on a nonpositive result. */
static inline int oso_seats_apply(OsoSeats *s, const OsoSeatFrame *f)
{
    if (!s || !s->hero || !f || f->session != s->session ||
        f->revision != s->revision || (s->seen && f->tick <= s->tick) ||
        (f->occupied & ~15u) || ((f->ready | f->dead) & ~f->occupied))
        return 0;
    uint64_t identity[4];
    for (unsigned i = 0; i < 4; ++i) {
        if (!!f->lease[i] != !!(f->occupied & (1u << i)) ||
            f->keys[i] > OSO_BUTTONS) return 0;
        if (f->deferred[i] && (f->lease[i] || !oso_seat_can_defer(s, i, f->deferred[i]))) return 0;
        identity[i] = f->lease[i] ? f->lease[i] : f->deferred[i];
        for (unsigned j = 0; j < i; ++j)
            if (identity[i] && identity[i] == identity[j]) return 0;
    }
    if (f->lease[s->local - 1] != s->localLease) {
        oso_seats_close(s);
        return -1;
    }
    unsigned created = 0;
    s->seen = 1;
    s->tick = f->tick;
    /* Free outgoing clones first so three native clone slots suffice. */
    for (unsigned i = 0; i < 4; ++i)
        if (s->slot[i].lease != identity[i]) oso_seat_remove(s, i);
    for (unsigned i = 0; i < 4; ++i) {
        OsoSeat *p = &s->slot[i];
        if (!f->lease[i] || p->actor) continue;
        void *a = s->hero;
        if (i + 1 != s->local) {
            a = s->ops.spawn(s->ops.context, i + 1, f->lease[i]);
            if (!a || a == s->hero) goto failed;
            for (unsigned j = 0; j < 4; ++j)
                if (a == s->slot[j].actor) goto failed;
        }
        created |= 1u << i;
        p->actor = a;
        p->lease = f->lease[i];
    }
    for (unsigned i = 0; i < 4; ++i) {
        OsoSeat *p = &s->slot[i];
        p->previous = p->current;
        p->current = (f->ready & ~f->dead & (1u << i)) ? f->keys[i] : 0;
        if (!p->actor) continue;
        for (unsigned j = 0; j < 15; ++j) {
            unsigned bit = 1u << j;
            int age = p->duration[j];
            if (p->current & bit)
                p->duration[j] = age <= 0 ? 1 : age < 32767 ? age + 1 : 32767;
            else if (p->previous & bit)
                p->duration[j] = -1;
            else
                p->duration[j] = age >= 0 ? -2 : age > -32767 ? age - 1 : -32767;
        }
    }
    return 1;
failed:
    /* Roll back only this batch. Leave unrelated players in the world. */
    for (unsigned i = 0; i < 4; ++i) if (created & (1u << i)) {
        OsoSeat *p = &s->slot[i];
        if (p->restore_hp) oso_seat_refresh(s, i, p->restore_hp, p->restore_max);
        /* A later spawn failed after this reserved guest was created.
         * The next frame may reuse readiness without a fresh presence read.
         * Match the lease left behind when the guest's own spawn fails. */
        else if (s->local==1 && i && p->lease && p->lease==s->reserved[i])
            oso_seat_refresh(s,i,0,0);
        else oso_seat_remove(s, i);
    }
    return -2;
}

/* Same IPT transitions as oso_actor_enter. Supply a single oso_key bit. */
static inline int oso_seat_key(const OsoSeats *s, unsigned seat, unsigned key)
{
    if (!oso_seat_actor(s, seat) || !key || key > OSO_BUTTONS || (key & (key - 1)))
        return -2;
    const OsoSeat *p = &s->slot[seat - 1];
    unsigned index = 0;
    while ((key >>= 1) != 0) ++index;
    return p->duration[index] ? p->duration[index] : -2;
}
#endif
