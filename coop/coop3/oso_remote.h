#ifndef OSO_REMOTE_H
#define OSO_REMOTE_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

/* Decoded host data only. Never serialize structs or native addresses. */
typedef struct {
    uint64_t lease, actor_id, spawn;
} OsoRemoteId;

typedef struct {
    float xyz[3], xyzw[4]; /* unit quaternion, scalar last */
    uint32_t state, clip, action; /* logical IDs, action 0 = inactive */
    uint64_t animation_seq, action_seq, motion_seq;
    double seconds; /* unwrapped clip time since this animation started */
} OsoRemotePose;

typedef struct {
    uint64_t session, revision, tick;
    unsigned occupied, visible, cinematic; /* visible includes eligible local */
    OsoRemoteId id[4]; /* zero if empty */
    OsoRemotePose pose[4]; /* populated for every visible seat */
} OsoRemoteFrame;

typedef struct {
    OsoRemoteFrame last, now;
    uint64_t highest_lease[4], local_lease, max_gap;
    unsigned local, blend;
} OsoRemote;

/* The engine supplies a fresh binding from its live clone registry.
   Extra actors alone may opt in. Never infer ownership from a model ID. */
typedef struct {
    void *actor;
    OsoRemoteId id;
    unsigned extra;
} OsoRemoteBinding;

typedef struct {
    uint64_t session, revision, tick;
    void *hero;
    unsigned cinematic;
    OsoRemoteBinding slot[4];
} OsoRemoteView;

static inline int oso_remote_same(OsoRemoteId a, OsoRemoteId b)
{
    return a.lease == b.lease && a.actor_id == b.actor_id && a.spawn == b.spawn;
}

/* Trusted join or map load only. Clear the entire object on teardown. */
static inline int oso_remote_open(OsoRemote *r, uint64_t session,
    uint64_t revision, unsigned local, uint64_t lease, uint64_t max_gap)
{
    if (!r || !session || !revision || local < 1 || local > 4 ||
        !lease || !max_gap) return 0;
    *r = (OsoRemote){0};
    r->now.session = session;
    r->now.revision = revision;
    r->local = local;
    r->local_lease = lease;
    r->max_gap = max_gap;
    return 1;
}

static inline int oso_remote_normalize(float q[4])
{
    double n = 0.0;
    for (unsigned k = 0; k < 4; ++k)
        n += (double)q[k] * q[k];
    if (!(n >= 0.9 && n <= 1.1)) return 0;
    n = 1.0 / sqrt(n);
    for (unsigned k = 0; k < 4; ++k) q[k] = (float)(q[k] * n);
    return 1;
}

static inline int oso_remote_valid_pose(OsoRemotePose *p)
{
    for (unsigned k = 0; k < 3; ++k)
        if (!(p->xyz[k] >= -100000.0f && p->xyz[k] <= 100000.0f))
            return 0;
    return p->animation_seq && p->action_seq && p->motion_seq &&
           isfinite(p->seconds) && p->seconds >= 0.0 &&
           oso_remote_normalize(p->xyzw);
}

/* Commit a whole host snapshot or leave all histories unchanged.
   Generations increase, never wrap. Only a new lease may reset spawn. */
static inline int oso_remote_push(OsoRemote *r, const OsoRemoteFrame *f)
{
    if (!r || !f || !r->local || f->session != r->now.session ||
        f->revision != r->now.revision || f->tick <= r->now.tick ||
        (f->occupied & ~15u) || (f->visible & ~f->occupied) ||
        f->cinematic > 1 || f->id[r->local - 1].lease != r->local_lease)
        return 0;

    OsoRemoteFrame next = *f;
    const OsoRemoteFrame *old = &r->now;
    unsigned blend = 0;
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned bit = 1u << i;
        OsoRemoteId a = old->id[i], b = next.id[i];
        if (!(next.occupied & bit)) {
            if (b.lease || b.actor_id || b.spawn) return 0;
            continue;
        }
        if (!b.lease || !b.actor_id || !b.spawn) return 0;
        for (unsigned j = 0; j < i; ++j)
            if (next.id[j].lease == b.lease ||
                next.id[j].actor_id == b.actor_id) return 0;
        if (b.lease != a.lease) {
            if (b.lease <= r->highest_lease[i]) return 0;
        } else if (b.spawn < a.spawn ||
                   (b.spawn == a.spawn && b.actor_id != a.actor_id))
            return 0;

        if (!(next.visible & bit)) {
            next.pose[i] = oso_remote_same(a, b) ? old->pose[i] : (OsoRemotePose){0};
            continue;
        }
        OsoRemotePose *q = &next.pose[i];
        if (!oso_remote_valid_pose(q)) return 0;
        if (!oso_remote_same(a, b) || !old->pose[i].motion_seq) continue;

        const OsoRemotePose *p = &old->pose[i];
        if (q->motion_seq < p->motion_seq ||
            q->animation_seq < p->animation_seq ||
            q->action_seq < p->action_seq ||
            (q->action_seq == p->action_seq && p->action != q->action) ||
            (q->animation_seq == p->animation_seq &&
             (p->clip != q->clip || p->state != q->state ||
              p->seconds > q->seconds))) return 0;
        if ((old->visible & bit) && !old->cinematic && !next.cinematic &&
            q->motion_seq == p->motion_seq &&
            next.tick - old->tick <= r->max_gap) blend |= bit;
    }
    for (unsigned i = 0; i < 4; ++i)
        if (next.id[i].lease) r->highest_lease[i] = next.id[i].lease;
    r->last = r->now;
    r->now = next;
    r->blend = blend;
    return 1;
}

static inline int oso_remote_rotate(const float a[4], const float b[4],
                                    double t, float out[4])
{
    double dot = 0.0, sign = 1.0, wa = 1.0 - t, wb = t;
    for (unsigned k = 0; k < 4; ++k) dot += (double)a[k] * b[k];
    if (dot < 0.0) { sign = -1.0; dot = -dot; }
    if (dot < 0.9995) {
        double angle = acos(dot), scale = 1.0 / sin(angle);
        wa = sin(wa * angle) * scale;
        wb = sin(wb * angle) * scale;
    }
    for (unsigned k = 0; k < 4; ++k)
        out[k] = (float)(wa * a[k] + sign * wb * b[k]);
    return oso_remote_normalize(out);
}

/* t is the render fraction between last.tick and now.tick. No prediction.
   NULL means suppress this co-op draw and label. Never hide the hero. */
static inline void *oso_remote_sample(const OsoRemote *r, const OsoRemoteView *v,
    unsigned seat, double t, OsoRemotePose *out)
{
    if (!r || !r->local || !v || !v->hero || !out || seat < 1 ||
        seat > 4 || seat == r->local || !isfinite(t) ||
        v->session != r->now.session || v->revision != r->now.revision ||
        v->tick != r->now.tick || v->cinematic || r->now.cinematic)
        return NULL;
    unsigned i = seat - 1;
    const OsoRemoteBinding *b = &v->slot[i];
    if (!(r->now.visible & (1u << i)) || !b->actor || b->actor == v->hero ||
        b->extra != 1 || !oso_remote_same(b->id, r->now.id[i])) return NULL;
    for (unsigned j = 0; j < 4; ++j)
        if (i != j && v->slot[j].actor == b->actor) return NULL;

    const OsoRemotePose *p = &r->last.pose[i], *q = &r->now.pose[i];
    if (!(r->blend & (1u << i)) || t >= 1.0) {
        *out = *q;
        return b->actor;
    }
    *out = *p;
    if (t <= 0.0) return b->actor;
    for (unsigned k = 0; k < 3; ++k)
        out->xyz[k] = (float)(p->xyz[k] + t * ((double)q->xyz[k] - p->xyz[k]));
    if (!oso_remote_rotate(p->xyzw, q->xyzw, t, out->xyzw)) return NULL;
    if (p->animation_seq == q->animation_seq)
        out->seconds = p->seconds + t * (q->seconds - p->seconds);
    /* Discrete states, restarts and action serials take effect at t = 1. */
    return b->actor;
}

/* Classify both actors through the current player registry. Zero = nonplayer.
   Return zero to veto a physical contact, one to continue native filtering. */
static inline int oso_remote_allow_contact(unsigned a, unsigned b)
{
    return !(a >= 1 && a <= 4 && b >= 1 && b <= 4);
}
#endif
