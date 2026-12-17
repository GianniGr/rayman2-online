#ifndef OSO_ABILITIES_H
#define OSO_ABILITIES_H
#include <stdint.h>
#include <string.h>

/* Logical controls for a new protocol. Never send these as legacy masks. */
enum {
    OA_JUMP = 1, OA_FIRE = 2, OA_TARGET = 4, OA_STRAFE = 8,
    OA_HOVER = 16, OA_GRAPPLE = 32, OA_SWIM = 64, OA_RIDE = 128,
    OA_CHARGE = 256, OA_MOVE = 512, OA_ALL = 1023, OA_QUEUE = 32
};
typedef struct {
    uint32_t serial;
    unsigned buttons;
    int x, y; /* signed, normalized to -127..127 */
} OaSample;

typedef struct {
    OaSample q[OA_QUEUE];
    unsigned first, count;
    uint32_t last;
} OaSender;

/* Queue each mapped change. On failure retain the sample and retry.
   Retransmit the oldest unacknowledged samples in order. */
static int oa_push(OaSender *s, unsigned buttons, int x, int y)
{
    OaSample *p;
    if (s->count == OA_QUEUE || s->last == UINT32_MAX) return 0;
    p = &s->q[(s->first + s->count++) % OA_QUEUE];
    p->serial = ++s->last;
    p->buttons = buttons;
    p->x = x;
    p->y = y;
    return 1;
}
static void oa_ack(OaSender *s, uint32_t serial)
{
    if (serial > s->last) return;
    while (s->count && s->q[s->first].serial <= serial) {
        s->first = (s->first + 1) % OA_QUEUE;
        --s->count;
    }
}

typedef struct {
    unsigned held, pressed, released, cancelled, vehicle;
    int x, y;
    unsigned charge_ticks, fired_ticks;
} OaFrame;
typedef struct {
    OaSample raw;
    OaFrame out;
} OaSeat;
typedef struct { OaSeat seat[4]; } OaHost;

/* Only the host supplies these fields. candidate is a validated nearby ID.
   valid_ride confirms the existing attachment still exists. */
typedef struct {
    unsigned allowed, candidate;
    int valid_ride;
} OaRule;

static int oa_axis(int v)
{
    return v < -127 ? -127 : v > 127 ? 127 : v;
}

/* Once per host tick. next[i] is NULL if no new input was delivered.
   participants = connected & alive. enabled also requires ready and fresh.
   The host must authenticate seat, life and map before passing samples. */
static void oa_tick(OaHost *h, unsigned participants, unsigned enabled,
                    const OaRule rule[4], const OaSample *next[4])
{
    unsigned i, j, mount = 0;
    for (i = 0; i < 4; ++i) {
        OaSeat *s = &h->seat[i];
        OaFrame prev = s->out, *o = &s->out;
        const OaSample *p = next[i];
        unsigned bit = 1u << i, allow = rule[i].allowed & OA_ALL;
        unsigned before = s->raw.buttons;
        memset(o, 0, sizeof *o);
        if (!(participants & bit)) {
            memset(&s->raw, 0, sizeof s->raw);
            o->cancelled = prev.held;
            continue;
        }
        if (rule[i].valid_ride && (allow & OA_RIDE))
            o->vehicle = prev.vehicle;
        if (!(enabled & bit)) {
            s->raw.buttons = 0;
            s->raw.x = s->raw.y = 0;
            o->cancelled = prev.held;
            continue;
        }
        if (p && p->serial && p->serial == s->raw.serial + 1u)
            s->raw = *p;
        if (allow & OA_MOVE) {
            o->x = oa_axis(s->raw.x);
            o->y = oa_axis(s->raw.y);
        }
        /* Unlocking a button mid-hold requires a fresh press. */
        o->held = s->raw.buttons & allow & (prev.held | ~before)
                & ~(unsigned)(OA_MOVE | OA_CHARGE);
        o->pressed = o->held & ~prev.held;
        o->released = prev.held & ~o->held & allow;
        o->cancelled = prev.held & ~allow;
        if ((allow & OA_CHARGE) && (o->held & OA_FIRE) &&
            (prev.charge_ticks || (o->pressed & OA_FIRE)))
            o->charge_ticks = prev.charge_ticks < 255 ?
                              prev.charge_ticks + 1 : 255;
        if ((allow & OA_CHARGE) && (o->released & OA_FIRE))
            o->fired_ticks = prev.charge_ticks;
        if (o->pressed & OA_RIDE) {
            if (prev.vehicle) o->vehicle = 0;
            else mount |= bit;
        }
    }
    /* Release first, then resolve contention in ascending seat order. */
    for (i = 0; i < 4; ++i) {
        OaFrame *o = &h->seat[i].out;
        unsigned id = rule[i].candidate;
        if (!(mount & (1u << i)) || !id) continue;
        for (j = 0; j < 4 && h->seat[j].out.vehicle != id; ++j) {}
        if (j == 4) o->vehicle = id;
    }
}
#endif
