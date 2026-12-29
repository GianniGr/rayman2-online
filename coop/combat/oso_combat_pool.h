#ifndef OSO_COMBAT_POOL_H
#define OSO_COMBAT_POOL_H
/* Always.c, after the actor implementation. Bind the generator when the
 * engine creates the pooled object. Never infer ownership at impact. */
#include <stdint.h>
typedef struct {
    void *actor, *creator, *generator;
    uint64_t lease, serial, parent;
    unsigned long allocated, parent_index;
    unsigned seat, projectile, launch;
    uint64_t released_serial, departed_serial, expired_serial;
    unsigned long released_frame;
} OsoShotOwner;

static OsoShotOwner oso_shots[1024];
static uint64_t oso_shot_serial;
extern void oso_shot_trace(void *,const char *,unsigned long,uint64_t,uint64_t,
                           unsigned,uint64_t,unsigned);

static void oso_shot_event(unsigned long index,const char *event)
{
    const OsoShotOwner *entry=&oso_shots[index];
    if (entry->serial)
        oso_shot_trace(NULL,event,index,entry->serial,entry->parent,
                       entry->seat,entry->lease,entry->projectile);
}

uint64_t oso_damage_lease(unsigned seat)
{
    return seat && seat <= 4 && oso_player_actor((int)seat)
        ? oso_native.slot[seat - 1].lease : 0;
}

/* Morb_20: a reservation can start and end between host samples. Keep
 * the last validated driver binding through a missing sample. Ordinary
 * vacancy and actor replacement already expire by presence and lease. */
unsigned oso_morb_rotated(void)
{
    unsigned changed=0;
#ifdef OSO_DRIVER_PAD_H
    static unsigned long previous[4];
    static uint64_t leases[4];
    for (unsigned i=0;i<4;i++) {
        unsigned long socket=oso_socket_generation[i];
        uint64_t lease=oso_damage_lease(i+1);
        if (!socket || !lease) continue;
        if (lease==leases[i] && previous[i]!=socket) changed|=1u<<i;
        previous[i]=socket;
        leases[i]=lease;
    }
#endif
    return changed;
}

int oso_damage_generator(void *, unsigned long);
extern int oso_combat_projectile(void *);
extern unsigned oso_refresh_combat_owners(void);
extern int oso_generator_eligible(unsigned);

static void oso_bind_generator(unsigned long index, HIE_tdstSuperObject *actor,
                                 HIE_tdstSuperObject *generator)
{
    unsigned seat;
    OsoShotOwner *entry;
    if (index >= sizeof oso_shots / sizeof *oso_shots) return;
    entry = &oso_shots[index];
    *entry = (OsoShotOwner){0};
    if (!generator || oso_source) return; /* co-op clone allocation */
    for (seat = 1; seat <= 4; ++seat) {
        if (generator == oso_player_actor((int)seat)) {
            entry->actor = actor;
            entry->creator = entry->generator = generator;
            entry->seat = seat;
            entry->lease = oso_generator_eligible(seat) ? oso_damage_lease(seat) : 0;
            entry->projectile = !!oso_combat_projectile(actor);
            return;
        }
    }
    /* A vacant native P1 may remain in the hierarchy as a clone template.
     * A projectile it generates cannot become an unowned environment hit. */
    if (generator==g_stEngineStructure.g_hMainActor && !oso_generator_eligible(1)) {
#if defined(RAYMAN2_REGRESS) && defined(OSO_MINE_RIDE_H) && !defined(OSO_CONTACT_GUEST)
        /* The native ship fires its own beam even when P1 has left.
         * Preserve the empty binding used while P1 was present. */
        if (oso_stepping>=2 && oso_stepping<=4 &&
            oso_mine_native_beam(generator,actor,oso_stepping,
                &oso_applied[oso_stepping-1],oso_socket_generation[oso_stepping-1])) return;
#endif
        entry->actor=actor;
        entry->creator=entry->generator=generator;
        entry->seat=1;
        entry->projectile=!!oso_combat_projectile(actor);
        return;
    }
    /* Follow a verified native parent at allocation time. A child can outlive
     * its parent, whose pool slot can be reused before the child's hit. */
    for (seat = 0; seat < sizeof oso_shots / sizeof *oso_shots; ++seat) {
        const OsoShotOwner *parent = &oso_shots[seat];
        if (parent->actor != generator || !parent->seat) continue;
        if (!parent->projectile && !oso_combat_projectile(generator)) return;
        *entry = *parent;
        entry->projectile = 1;
        entry->actor = actor;
        entry->generator = generator;
        entry->parent_index = seat;
        if (oso_damage_generator(generator, seat) <= 0 || !oso_generator_eligible(entry->seat))
            entry->lease = 0;
        return;
    }
}

/* Diagnostic identity is independent of the native slot and actor pointer.
 * All pooled actors can be observed. Seat zero explicitly means unowned. */
static void oso_record_generator(unsigned long index, HIE_tdstSuperObject *actor,
                                 HIE_tdstSuperObject *generator)
{
    OsoShotOwner *entry;
    if (index >= sizeof oso_shots/sizeof *oso_shots) return;
    oso_bind_generator(index,actor,generator);
    if (oso_source || !actor) return;
    entry=&oso_shots[index];
    entry->parent=entry->serial; /* copied only when binding a verified child */
    entry->serial=++oso_shot_serial;
    entry->allocated=(unsigned long)GAM_g_ulEngineTrameNumber;
    oso_shot_trace(actor,"ALLOC",index,entry->serial,entry->parent,
                   entry->seat,entry->lease,entry->projectile);
}

/* Some scripts only set the projectile bit after allocation and clear
 * it before the first hit. Remember the transition, never a later owner. */
void oso_note_projectile(void *actor, long personal)
{
    unsigned long index;
    if (personal < C_AlwaysObjectType) return;
    index = (unsigned long)(personal - C_AlwaysObjectType);
    if (index < sizeof oso_shots/sizeof *oso_shots &&
        oso_shots[index].seat && oso_shots[index].actor==actor &&
        !oso_shots[index].projectile) {
        oso_shots[index].projectile=1;
        oso_shot_event(index,"MARK");
    }
}

int oso_direct_owner(void *actor, unsigned long index);

/* A disconnect can reach the pool before or after the last AI pass.
 * Preserve only the direct shot's serial and time for release polling.
 * The marker grants no ownership. A fresh allocation clears it. */
static void oso_departed_grapple(OsoShotOwner *entry)
{
    if (entry->lease && entry->seat>1 && entry->seat<=4 && !entry->parent &&
        entry->projectile && entry->serial && !oso_player_actor((int)entry->seat)) {
        entry->departed_serial=entry->serial;
        entry->released_frame=(unsigned long)GAM_g_ulEngineTrameNumber;
    }
}

static void oso_forget_generator(unsigned long index)
{
    if (index < sizeof oso_shots / sizeof *oso_shots) {
        OsoShotOwner *entry=&oso_shots[index];
        uint64_t released=oso_direct_owner(entry->actor,index)>0 ? entry->serial : 0;
        uint64_t departed,expired=entry->expired_serial;
        unsigned long frame;
        oso_departed_grapple(entry);
        departed=entry->departed_serial;
        frame=entry->released_frame;
        oso_shot_event(index,"RELEASE");
        *entry = (OsoShotOwner){0};
        /* No ownership survives. Allocation clears this release marker,
         * including when the same slot immediately serves the same hero. */
        entry->released_serial=released;
        entry->departed_serial=departed;
        entry->expired_serial=expired;
        entry->released_frame=(departed || expired) ? frame : (unsigned long)GAM_g_ulEngineTrameNumber;
    }
}

int oso_recent_grapple_release(unsigned long index,uint64_t serial)
{
    return serial && index<sizeof oso_shots/sizeof *oso_shots &&
        oso_shots[index].released_serial==serial &&
        (unsigned long)GAM_g_ulEngineTrameNumber-oso_shots[index].released_frame<=6ul;
}

int oso_recent_grapple_departure(unsigned long index,uint64_t serial)
{
    return serial && index<sizeof oso_shots/sizeof *oso_shots &&
        oso_shots[index].departed_serial==serial &&
        (unsigned long)GAM_g_ulEngineTrameNumber-oso_shots[index].released_frame<=6ul;
}

int oso_recent_grapple_expiry(unsigned long index,uint64_t serial)
{
    return serial && index<sizeof oso_shots/sizeof *oso_shots &&
        oso_shots[index].expired_serial==serial &&
        (unsigned long)GAM_g_ulEngineTrameNumber-oso_shots[index].released_frame<=6ul;
}

void oso_expire_generators(void)
{
    unsigned i, unavailable=oso_refresh_combat_owners();
    for (i = 0; i < sizeof oso_shots / sizeof *oso_shots; ++i) {
        OsoShotOwner *entry = &oso_shots[i];
        if (entry->seat && entry->lease &&
            ((unavailable & (1u<<(entry->seat-1))) ||
             entry->creator != oso_player_actor((int)entry->seat) ||
             entry->lease != oso_damage_lease(entry->seat))) {
            oso_shot_event(i,"EXPIRE");
            oso_departed_grapple(entry);
            /* Death can invalidate a still-bound shooter before KillAlways.
             * Preserve only an exact direct allocation, not a stale lease or
             * child. The Lum separately requires an actual death. */
            if (entry->seat>1 && (unavailable & (1u<<(entry->seat-1))) &&
                oso_direct_owner(entry->actor,i)==(int)entry->seat) {
                entry->expired_serial=entry->serial;
                entry->released_frame=(unsigned long)GAM_g_ulEngineTrameNumber;
            }
            entry->lease = 0;
        }
    }
}

/* The native count and GeneratedByMe test use a raw generator pointer.
 * A reused hero or pooled parent can have that exact address. Keep the
 * effect's verified damage ancestry independent of this relationship. */
static int oso_generator_matches(unsigned long index, HIE_tdstSuperObject *generator)
{
    const OsoShotOwner *entry;
    if (!generator || index>=sizeof oso_shots/sizeof *oso_shots) return 1;
    entry=&oso_shots[index];
    if (!entry->seat || !entry->projectile) return 1;
    if (entry->generator!=generator || oso_damage_generator(entry->actor,index)<=0 ||
        !oso_generator_eligible(entry->seat)) return 0;
    if (!entry->parent) return 1;
    return oso_shots[entry->parent_index].serial==entry->parent &&
        oso_damage_generator(generator,entry->parent_index)==(int)entry->seat;
}

/* The launch direction belongs to the direct shooter only. Damage can
 * propagate through a child, but a child must retain its own direction. */
int oso_direct_owner(void *actor, unsigned long index)
{
    const OsoShotOwner *entry;
    if (index >= sizeof oso_shots / sizeof *oso_shots) return 0;
    entry = &oso_shots[index];
    if (!entry->serial || entry->parent || !entry->seat ||
        entry->creator != entry->generator || !entry->projectile) return 0;
    return oso_damage_generator(actor,index);
}

uint64_t oso_direct_serial(void *actor,unsigned long index)
{
    return oso_direct_owner(actor,index)>0 ? oso_shots[index].serial : 0;
}

/* The behavior-1 state and charge tests precede its vector operations. */
int oso_launch_tick(unsigned long index)
{
    const OsoShotOwner *entry;
    unsigned long age;
    if (index>=sizeof oso_shots/sizeof *oso_shots) return 0;
    entry=&oso_shots[index];
    age=(unsigned long)GAM_g_ulEngineTrameNumber-entry->allocated;
    return entry->serial && (!age || (age==1 && (!entry->launch || entry->launch==2)));
}

/* A pool slot already visited this turn may run its initial script on
 * the next tick. Only a first linked RelativeVector can open that late
 * launch, never a later position/sight read or a second frame of aim. */
int oso_direct_shooter(void *actor, unsigned long index, int read)
{
    OsoShotOwner *entry;
    unsigned long age;
    int owner=oso_direct_owner(actor,index);
    if (owner<=0) return 0;
    entry=&oso_shots[index];
    age=(unsigned long)GAM_g_ulEngineTrameNumber-entry->allocated;
    if (age>1) return 0;
    if (!entry->launch && read>=2 && read<=6)
        entry->launch=!age ? 1 : read==3 ? 2 : 3;
    return (!age || entry->launch==2) ? owner : 0;
}

/* A generated effect may have its own script and no projectile bit. Only
 * follow ancestry proven at creation, never a later occupant of that slot. */
int oso_damage_effect(void *actor, unsigned long index)
{
    if (index >= sizeof oso_shots / sizeof *oso_shots ||
        !oso_shots[index].projectile || oso_shots[index].actor != actor) return 0;
    return oso_damage_generator(actor, index);
}

/* A failed owner check does not imply a player source. Only an exact
 * allocation with historical player ancestry proves an expired effect. */
int oso_known_player_effect(void *actor,unsigned long index)
{
    const OsoShotOwner *entry;
    if (index>=sizeof oso_shots/sizeof *oso_shots ||
        index>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator || actor!=&g_stAlways.d_stAlwaysSuperObject[index])
        return 0;
    entry=&oso_shots[index];
    return entry->seat && entry->actor==actor &&
        entry->generator==g_stAlways.d_hAlwaysGenerator[index] &&
        (entry->projectile || oso_combat_projectile(actor));
}

/* Zero for an unrelated native actor, -1 for a stale player shot. */
int oso_damage_generator(void *actor, unsigned long index)
{
    OsoShotOwner *entry;
    if (index >= g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator || actor != &g_stAlways.d_stAlwaysSuperObject[index])
        return -1;
    if (index >= sizeof oso_shots / sizeof *oso_shots) return -1;
    entry = &oso_shots[index];
    if (!entry->seat) return 0;
    if (!entry->lease || entry->actor != actor ||
        entry->generator != g_stAlways.d_hAlwaysGenerator[index] ||
        entry->creator != oso_player_actor((int)entry->seat) ||
        entry->lease != oso_damage_lease(entry->seat)) return -1;
    /* Some scripts clear the projectile bit during impact. Retain the
     * verified classification only for this native allocation. */
    if (!entry->projectile && oso_combat_projectile(actor)) {
        entry->projectile = 1;
        oso_shot_event(index,"MARK");
    }
    return (int)entry->seat;
}
#endif
