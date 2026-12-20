/* Rhop_10 PC. Always.c includes the declarations after oso_driver_pad.h.
 * Define OSO_RAZOR_DRIVER_IMPLEMENTATION once in the director after P75.
 * P75 owns mounting, physical staging, recovery and return. */
#ifndef OSO_RAZOR_DRIVER_H
#define OSO_RAZOR_DRIVER_H
#include "oso_actor_io.h"

void oso_razor_driver_reset(void);
void oso_razor_driver_prepare(OsoSeats *,OsoSeatFrame *,unsigned,const unsigned long [4]);
void oso_razor_driver_applied(const OsoSeatFrame *,const OsoInputAge *,const OsoInputAge [4]);
int oso_razor_driver_route(void *,int,unsigned *);
void oso_razor_driver_scope(void *);
void *oso_razor_vehicle(void);
unsigned oso_razor_pilot(void);
unsigned oso_razor_passengers(void);
int oso_razor_publish_vehicle(FILE *,unsigned long);
unsigned oso_razor_projectile_source(void *,uint64_t *,unsigned long *,unsigned long *);

enum { OSO_RD_NORMAL, OSO_RD_BUTTONS, OSO_RD_REARM };
#ifdef OSO_ACTORS_IMPLEMENTATION
/* A change of subject resets oso_driver_pad. Never evict #24's steering
 * history to answer a button-only question from #25 or #28. */
static OSO_Pad *oso_razor_driver_borrow(void *actor,unsigned seat,unsigned mode)
{
    static OSO_Pad buttons;
    OSO_Pad *pad;
    if (mode==OSO_RD_BUTTONS) {
        oso_reset_pad(&buttons);
        return &buttons;
    }
    pad=oso_driver_pad(actor,seat);
    if (mode==OSO_RD_REARM) oso_reset_pad(pad);
    return pad;
}
#endif
#endif

#if defined(OSO_RAZOR_DRIVER_IMPLEMENTATION) && !defined(OSO_RAZOR_DRIVER_DEFINED)
#define OSO_RAZOR_DRIVER_DEFINED

typedef struct {
    OsoSeats *seats;
    void *vehicle,*actor[4],*pending,*fire;
    const unsigned long *generation; /* Always's stable drivers.txt array */
    uint64_t session,revision,ticket,lease[4];
    unsigned long frame,owner[4],connection[4],seq[4];
    unsigned keys[4],vacant,pilot,passengers,committed,armed,authorized,reset_pad;
    unsigned primary_timed, repeat_allowed;
} OsoRazorDriver;
static OsoRazorDriver oso_rd;

void oso_razor_driver_reset(void)
{
    oso_rd=(OsoRazorDriver){0};
}

static void oso_rd_disarm(void)
{
    oso_rd.armed=oso_rd.authorized=0;
    oso_rd.pending=oso_rd.fire=NULL;
    oso_rd.reset_pad=1;
}

/* P75 already verifies world, host, map, play state, current step, P62
 * installation, actor, typed mounted flag and I13. Verify R3 as well. */
static void *oso_rd_mount(void)
{
    HIE_tdstSuperObject *so=oso_razor_recovery_vehicle();
    MS_tdxHandleToStandardGame st;
    if (!so || so!=g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        oso_scene_active() || !oso_reflex(so,3) ||
        !(st=oso_std(so)) || !st->ucHitPoints || st->ucHitPoints>st->ucHitPointsMax ||
        st->ucHitPointsMax>110) /* native Rhop VEHICLE bound */
        return NULL;
    return so;
}

static int oso_rd_alive(unsigned i,unsigned live)
{
    OsoRazorDriver *s=&oso_rd;
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    return i<4 && (live&(1u<<i)) && s->owner[i] && s->owner[i]==oso_owner_id(i) &&
           s->lease[i] && s->lease[i]==oso_actor_generation(i+1) &&
           s->seats->slot[i].lease==s->lease[i] &&
           (so=oso_player_actor(i+1)) && so==s->actor[i] && so==s->seats->slot[i].actor &&
           (st=oso_std(so)) && st->h_SuperObject==so && st->ucHitPoints &&
           st->ucHitPoints<=st->ucHitPointsMax &&
           (i ? oso_razor_recovery_staged(so) : so==s->seats->hero);
}

static int oso_rd_current(void)
{
    OsoRazorDriver *s=&oso_rd;
    return s->seats && s->ticket && s->ticket==s->seats->tick &&
           s->session==s->seats->session && s->revision==s->seats->revision &&
           s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
           s->vehicle && s->vehicle==oso_rd_mount();
}

void *oso_razor_vehicle(void)
{
    return oso_rd.committed && oso_rd_current() ? oso_rd.vehicle : NULL;
}

unsigned oso_razor_pilot(void)
{
    OsoRazorDriver *s=&oso_rd;
    unsigned i=s->pilot-1;
    if (i>=4 || !oso_razor_vehicle() || !oso_rd_alive(i,oso_campaign_live(0)) ||
        (s->vacant&(1u<<i)) || !s->connection[i] ||
        s->generation[i]!=s->connection[i]) return 0;
    return s->pilot;
}

unsigned oso_razor_passengers(void)
{
    unsigned mask=0,live;
    if (!oso_razor_pilot()) return 0;
    live=oso_rd.passengers&oso_campaign_live(0);
    for (unsigned i=0;i<4;i++) if (oso_rd_alive(i,live)) mask|=1u<<i;
    return mask;
}

/* Use the shared serializer (including pose, basis and roster checks).
 * A missing image is not evidence that the ship returned to Ray. */
static int oso_vehicle_publish(FILE *,unsigned long,HIE_tdstSuperObject *,
                               unsigned,unsigned,unsigned long,unsigned);
int oso_razor_publish_vehicle(FILE *out,unsigned long tick)
{
    unsigned pilot=oso_razor_pilot();
    return out && tick && pilot &&
           oso_vehicle_publish(out,tick,oso_rd.vehicle,2,pilot,oso_rd.owner[pilot-1],
                               oso_razor_passengers());
}

/* Run after P75, with ready saved BEFORE staging. Elect only on loss of
 * a physical seat. A stale input or torn drivers.txt never gives the next
 * seat a turn. A reserved owner needs a strictly newer socket on return. */
void oso_razor_driver_prepare(OsoSeats *n,OsoSeatFrame *f,unsigned ready,
                              const unsigned long generation[4])
{
    OsoRazorDriver *s=&oso_rd;
    void *vehicle=oso_rd_mount();
    unsigned long now=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    unsigned eligible=0,live;
    if (!vehicle || !n || n!=oso_razor_party.seats || !now) {
        oso_razor_driver_reset();
        return;
    }
    if (s->seats && (s->seats!=n || s->session!=n->session || s->revision!=n->revision ||
                     vehicle!=s->vehicle)) oso_razor_driver_reset();
    if (!s->seats) {
        s->seats=n;
        s->session=n->session;
        s->revision=n->revision;
        s->vehicle=vehicle;
        for (unsigned i=0;i<4;i++) {
            s->owner[i]=oso_owner_id(i);
            s->lease[i]=oso_actor_generation(i+1);
            s->actor[i]=oso_player_actor(i+1);
        }
#ifdef OSO_RAZOR_RECOVERY_H
        /* Installation can fall inside P1's reservation. Its player API
         * then returns NULL/0, but the committed local slot still exists.
         * Seed only a vacant identity; normal election requires a newer
         * socket, the live actor and the same lease, then fresh neutral. */
        const OsoRazorReserve *r=oso_rr.saved;
        if ((r->vacant || !(oso_active_roster()&1u)) && r->generation &&
            r->owner==s->owner[0] && r->lease==n->localLease &&
            n->slot[0].lease==r->lease && n->slot[0].actor==n->hero) {
            s->actor[0]=n->hero;
            s->lease[0]=r->lease;
            s->connection[0]=r->generation;
            s->vacant|=1u;
        }
#endif
    }
    /* Limit the exception to an existing disarmed measured P1. A lost
     * transaction, new mount or pilot change still requires ordinary age 0. */
    s->repeat_allowed=s->committed && s->frame+1==now && s->ticket==n->tick &&
                      s->pilot==1 && !s->armed && s->primary_timed && s->seq[0];
    if (!s->committed || s->frame+1!=now || s->ticket!=n->tick) oso_rd_disarm();
    s->committed=s->authorized=0;
    s->pending=s->fire=NULL;
    s->ticket=0;
    if (!f || !generation || f->session!=s->session || f->revision!=s->revision ||
        f->tick!=n->tick+1 || !f->tick || s->frame==now) {
        oso_rd_disarm();
        return;
    }
    s->generation=generation;
    s->frame=now;
    s->ticket=f->tick;
    s->vacant|=~oso_active_roster()&15u;
    live=oso_campaign_live(0)&ready&f->occupied&~f->dead;
    for (unsigned i=0;i<4;i++) {
        unsigned bit=1u<<i;
        unsigned long gen=generation[i];
        if (!s->owner[i] || s->owner[i]!=oso_owner_id(i) || !s->lease[i] ||
            f->lease[i]!=s->lease[i]) continue;
        if ((oso_active_roster()&bit) && gen>=s->owner[i] && gen>s->connection[i] &&
            (!(s->vacant&bit) || gen>s->owner[i])) {
            s->connection[i]=gen;
            s->seq[i]=0;
            s->vacant&=~bit;
            if (s->pilot==i+1) oso_rd_disarm();
        }
        if (!(s->vacant&bit) && oso_rd_alive(i,live)) eligible|=bit;
    }
    if (!(eligible&oso_seat_bit(s->pilot))) {
        if (s->pilot) oso_razor_recovery_pilot_lost();
        s->pilot=0;
        oso_rd_disarm();
        for (unsigned i=0;i<4;i++) if (eligible&(1u<<i)) { s->pilot=i+1; break; }
    }
    s->passengers=eligible&~oso_seat_bit(s->pilot);
    /* Only the input history is live. P75 still skips the guest actor. */
    if (s->pilot>1) f->ready|=oso_seat_bit(s->pilot);
}

/* Only after a successful recovery_apply and the normal oso_applied copy.
 * A failed batch may have advanced n->tick without installing durations. */
void oso_razor_driver_applied(const OsoSeatFrame *f,const OsoInputAge *primary,
                             const OsoInputAge applied[4])
{
    OsoRazorDriver *s=&oso_rd;
    const OsoInputAge *a;
    unsigned i=s->pilot-1;
    int repeated=0;
#ifdef RAYMAN2_REGRESS
    extern int oso_take_razor_repeat(const OsoInputAge *);
    repeated=oso_take_razor_repeat(primary) && s->repeat_allowed && !i && s->seq[0];
#endif
    if (!s->ticket || s->committed || !f || f->tick!=s->ticket ||
        f->session!=s->session || f->revision!=s->revision || !oso_rd_current()) return;
    s->committed=1;
    if (!oso_razor_pilot() || f->lease[i]!=s->lease[i] ||
        !(f->ready&f->occupied&~f->dead&(1u<<i))) goto invalid;
    a=i ? (applied ? applied+i : NULL) : primary;
    /* A rejected TIMED command is published as "seq 0", indistinguishable
     * from keyboard neutral. Once P1 has supplied a measured sample on this
     * mount, losing its tag must disarm, never release or rearm the pad. */
    if (!a || !a->seen || !a->valid || !a->seq || a->age>=15 || a->raw>OSO_BUTTONS ||
        ((i || s->primary_timed || a->generation || s->connection[i]!=s->owner[i]) &&
         (!a->sampled || a->generation!=s->connection[i])) ||
        a->seq<s->seq[i] || (a->seq==s->seq[i] && a->raw!=s->keys[i]) ||
        (i && (a->raw!=f->keys[i] || a->raw!=s->seats->slot[i].current))) goto invalid;
    if (!i && a->generation && !s->primary_timed) {
        s->primary_timed=1;
        oso_rd_disarm(); /* A legacy neutral cannot arm the measured stream. */
    }
    if (!s->armed && a->seq==s->seq[i]) return;
    s->seq[i]=a->seq;
    s->keys[i]=a->raw;
    if (!s->armed) {
        if (a->raw) return;
        if (a->age) {
            if (!repeated || i || a->age!=1 || !a->generation || !a->sampled) return;
#if defined(OSO_DIRECTOR_H) && !defined(OSO_DIRECTOR_TEST)
            oso_ai_observe(s->vehicle,0,"RAZOR_NEUTRAL_REPEAT",(int)a->seq);
#endif
        }
        s->armed=1;
        return; /* swallow the entire neutral/release step */
    }
    s->authorized=s->pilot;
    return;
invalid:
    oso_rd_disarm();
}

static int oso_rd_authorized(void)
{
    OsoRazorDriver *s=&oso_rd;
    unsigned i=s->authorized-1;
    if (i>=4 || s->authorized!=oso_razor_pilot() ||
        (i && s->seats->slot[i].current!=s->keys[i])) {
        if (s->authorized) oso_rd_disarm();
        return 0;
    }
    return 1;
}

static AI_tdstMind *oso_rd_energy(void *actor)
{
    AI_tdstMind *m;
    if (!actor || actor!=oso_mine_movie_find(25,18,23,1) ||
        !(m=oso_mine_movie_mind(actor,4,0,3,13,57)) ||
        !oso_mine_movie_link(m,0,oso_rd.vehicle)) return NULL;
    return m;
}

static int oso_rd_gate(void *actor)
{
    AI_tdstMind *m;
    return actor==oso_mine_movie_find(28,14,25,1) &&
           (m=oso_mine_movie_mind(actor,4,0,1,22,45)) &&
           oso_mine_movie_byte(m,3,eDsgVarType_Boolean,42,1) &&
           oso_mine_movie_link(m,4,oso_rd.vehicle) &&
           !(oso_std(oso_rd.vehicle)->ulCustomBits&(1ul<<11));
}

/* Same values as oso_mine_route: 0 native, 1 neutral, 2..4 guest.
 * Recognize the readers even on a missed install or an I2->I3 step:
 * never fall through to P1 while a guest ticket is absent. */
int oso_razor_driver_route(void *actor,int route,unsigned *mode)
{
    OsoRazorDriver *s=&oso_rd;
    MS_tdxHandleToStandardGame st;
    long id;
    *mode=OSO_RD_NORMAL;
    s->pending=NULL;
    if (!actor || route<0 || strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        !(st=oso_std(actor)) || (st->ucMiscFlags&GAM_C_Always)) return route;
    id=st->otObjectPersonalType+1;
    if ((id!=24 && id!=25 && id!=28) || !oso_director_host()) return route;
    if (id!=24) *mode=OSO_RD_BUTTONS;
    if (!oso_rd_authorized()) return 1;
    if (id==24) {
        if (actor!=s->vehicle) return 1;
        if (s->reset_pad) *mode=OSO_RD_REARM;
    } else if (id==25) {
        if (!oso_rd_energy(actor)) return 1;
        s->pending=actor;
    } else if (!oso_rd_gate(actor)) return 1;
    return s->authorized==1 ? 0 : (int)s->authorized;
}

/* Bracket the actual native step, including an unborrowed P1 step. A route
 * lookup alone is not proof: table size/nested borrow can still reject it. */
void oso_razor_driver_scope(void *actor)
{
    if (actor && actor==oso_rd.vehicle && oso_rd.authorized) oso_rd.reset_pad=0;
    oso_rd.fire=actor && actor==oso_rd.pending ? actor : NULL;
    oso_rd.pending=NULL;
}

unsigned oso_razor_projectile_source(void *generator,uint64_t *lease,
                                     unsigned long *owner,unsigned long *generation)
{
    OsoRazorDriver *s=&oso_rd;
    unsigned i=s->authorized-1;
    IPT_tdstEntryElement *entries=IPT_g_hInputStructure.d_stEntryElementArray;
    if (lease) *lease=0;
    if (owner) *owner=0;
    if (generation) *generation=0;
    if (!lease || !owner || !generation || !generator || generator!=s->fire ||
        !oso_rd_authorized() || !(s->keys[i]&32u) ||
        !oso_mine_movie_rule(oso_rd_energy(generator),1) ||
        !entries || IPT_g_hInputStructure.ulNumberOfEntryElement<=11 ||
        oso_bound_key(entries+11)!=32u || entries[11].lState!=1 ||
        (i && oso_seat_key(s->seats,i+1,32)!=1)) return 0;
    *lease=s->lease[i];
    *owner=s->owner[i];
    *generation=s->connection[i];
    return s->authorized;
}
#endif
