#ifndef OSO_MOTION_H
#define OSO_MOTION_H
#include <stdint.h>
#include <string.h>

typedef struct {
    uint32_t tick;
    unsigned keys[4], yaw[4], anim[4];
} OsoMotion;

/* Native input receipt is independent of KEYS. Repeated idle and held
   inputs can share the same mask. Only commit it with the matching WORLD. */
typedef struct { uint32_t tick, seq; } OsoSample;
static int oso_sample_decode(OsoSample *pending, const char *line, unsigned long incoming,
                             unsigned long sent_seq)
{
    uint32_t value[2]={0};
    if (strncmp(line,"SAMPLE ",7)) return 0;
    line+=7;
    for (unsigned i=0;i<2;++i) {
        uint32_t limit=i ? INT32_MAX : UINT32_MAX;
        unsigned digits=0;
        while (*line>='0' && *line<='9') {
            unsigned d=(unsigned)(*line++-'0');
            if (++digits>10 || value[i]>(limit-d)/10u) return 0;
            value[i]=value[i]*10u+d;
        }
        if (!digits || (i==0 && *line++!=' ')) return 0;
    }
    if (*line || !value[0] || value[1]>sent_seq) return 0;
    if (value[0]>incoming && value[0]>pending->tick)
        *pending=(OsoSample){value[0],value[1]};
    return 1;
}

static unsigned long oso_sample_commit(const OsoSample *pending, unsigned long tick)
{
    return pending->tick==tick ? pending->seq : 0;
}

/* The window thread may lose and regain focus between two engine steps.
   The sticky loss bit requests a neutral send even in that case. */
#define OSO_BACKGROUND 1L
#define OSO_FOCUS_LOST 2L
typedef struct {
    unsigned background, blocked;
} OsoInputFocus;

static int oso_focus_notice(OsoInputFocus *f, long flags)
{
    f->background = (flags & OSO_BACKGROUND) != 0;
    if (!(flags & OSO_FOCUS_LOST)) return 0;
    f->blocked = 32767u;
    return 1;
}

static unsigned oso_focus_sample(OsoInputFocus *f, unsigned mask, int acquired)
{
    /* A background zero may be a failed device acquisition, not key-up.
       On return, rearm each key separately after a foreground release. */
    if (f->background || !acquired) return 0;
    f->blocked &= mask;
    return mask & 32767u & ~f->blocked;
}

/* A control sample can be shorter than the 50 ms heartbeat. Give FIRE its
   own pair of early sends so a short shot cannot spend Jump's allowance. */
typedef struct {
    uint32_t source, early[2][2];
    unsigned used[2], actions;
} OsoJumpPace;

static void oso_jump_invalidate(OsoJumpPace *p)
{
    p->source=0;
    p->actions=0;
}

static int oso_jump_fresh(const OsoJumpPace *p, uint32_t tick, uint32_t age_ms)
{
    return p->source && tick>=p->source && tick-p->source<=45u && age_ms<=150u;
}

/* A host loading a map can still send keepalives while the old native
   world no longer advances. Do not refresh a control's authority just
   because the local renderer keeps sampling keys against the old frame. */
static uint32_t oso_control_source(uint32_t tick, uint32_t now, uint32_t last_world)
{
    return (uint32_t)(now-last_world)<=150u ? tick : 0u;
}

/* Call only when no other packet is pending. The caller serializes the
   entire current mask on success, never a saved press from a prior step. */
static int oso_input_due(OsoJumpPace *p, uint32_t now, uint32_t sent,
                         unsigned mask, int allow_edges)
{
    unsigned actions=mask & (16u|32u);
    if ((uint32_t)(now-sent)<50u) {
        unsigned changed=p->actions ^ actions;
        unsigned lane=(changed & 16u) ? 0 : 1; /* A chord uses one Jump send. */
        uint32_t *early=p->early[lane];
        if (!allow_edges || !changed ||
            (p->used[lane]==2 && (uint32_t)(now-early[0])<50u)) return 0;
        if (p->used[lane]==2) early[0]=early[1];
        else ++p->used[lane];
        early[p->used[lane]-1]=now;
    }
    p->actions=actions;
    return 1;
}

/* INPUT is the first line of a send batch. A partial write
   can finish that line while a subsequent NAME or SKIP remains pending. */
typedef struct {
    unsigned long step, epoch, first, latest, acknowledged;
    unsigned long seq, tick, queued_epoch, queued_step, captured;
    unsigned mask, remaining, heading;
} OsoInputTrace;

static void oso_trace_queue(OsoInputTrace *t, unsigned bytes, unsigned long seq,
                            unsigned mask, unsigned long tick, unsigned long epoch,
                            unsigned long captured)
{
    t->remaining=bytes;
    t->seq=seq;
    t->mask=mask;
    t->heading=0;
    t->tick=tick;
    t->queued_epoch=epoch;
    t->queued_step=t->step;
    t->captured=captured;
}

static int oso_trace_written(OsoInputTrace *t, unsigned bytes)
{
    if (!t->remaining) return 0;
    if (bytes<t->remaining) { t->remaining-=bytes; return 0; }
    t->remaining=0;
    if (t->epoch!=t->queued_epoch) {
        t->epoch=t->queued_epoch;
        t->first=t->seq;
        t->acknowledged=0;
    }
    t->latest=t->seq;
    return 1;
}

/* A held command can be sampled repeatedly. Measure only its first return.
   The sequence counter is contiguous within a connection. */
static int oso_trace_ack(OsoInputTrace *t, unsigned long seq, unsigned long epoch)
{
    if (t->epoch!=epoch || seq<t->first || seq>t->latest || seq<=t->acknowledged)
        return 0;
    t->acknowledged=seq;
    return 1;
}

/* Keep the exact mask for verifying the sample. No command
   here is resubmitted or applied to an actor. A stream of only heartbeats
   or a missing subscriber cannot grow the buffer. */
#define OSO_HISTORY_CAPACITY 32u
typedef struct {
    unsigned long seq, tick, step;
    unsigned mask, heading;
} OsoSentInput;

typedef struct {
    OsoSentInput inputs[OSO_HISTORY_CAPACITY];
    unsigned count;
    unsigned long epoch, since, tick;
    float position[3];
} OsoInputHistory;

static void oso_history_reset(OsoInputHistory *h)
{
    h->count=0;
    h->epoch=h->tick=h->since=0;
}

static int oso_local_point(const float xyz[3])
{
    if (!xyz) return 0;
    for (unsigned i=0;i<3;i++)
        if (!(xyz[i]>=-100000.0f && xyz[i]<=100000.0f)) return 0;
    return 1;
}

static void oso_history_remove(OsoInputHistory *h, unsigned n)
{
    h->count-=n;
    if (h->count) memmove(h->inputs,h->inputs+n,h->count*sizeof(h->inputs[0]));
}

/* Called once the input newline has actually been sent. A stalled socket
   can cross a scene, teleport or epoch between capture and completion. */
static int oso_history_written(OsoInputHistory *h, const OsoInputTrace *t)
{
    if (!h->since || h->epoch!=t->queued_epoch || t->remaining || !t->queued_step ||
        !t->seq || t->seq!=t->latest || t->mask>32767u ||
        t->captured<h->since || t->captured>t->tick || t->tick>h->tick ||
        h->tick-t->captured>45u || (h->count && t->seq<=h->inputs[h->count-1].seq))
        return 0;
    if (h->count==OSO_HISTORY_CAPACITY) oso_history_remove(h,1);
    /* A line completed on a later control step still needs its receipt,
       but cannot attest a timely camera sample for command replay. */
    h->inputs[h->count++]=(OsoSentInput){t->seq,t->tick,t->queued_step,t->mask,
                                         t->step==t->queued_step ? t->heading : 0};
    return 1;
}

/* Only pass a playable STATE/WORLD pair with same-tick KEYS and SAMPLE.
   Like the view, treat a displacement over eight units as a discontinuity.
   A receipt covers the earlier coalesced commands, never newer sends. */
static unsigned oso_history_frame(OsoInputHistory *h, unsigned long epoch, unsigned long tick,
                                  const float xyz[3], unsigned long seq, unsigned mask,
                                  OsoSentInput *matched)
{
    float distance=0;
    if (!oso_local_point(xyz) || !epoch || !tick) {
        oso_history_reset(h);
        return 0;
    }
    if (h->tick) for (unsigned i=0;i<3;i++) {
        float delta=xyz[i]-h->position[i];
        distance+=delta*delta;
    }
    if (epoch!=h->epoch || tick<=h->tick || tick-h->tick!=1 || !(distance<=64.0f)) {
        h->count=0;
        h->since=tick;
    }
    h->epoch=epoch;
    h->tick=tick;
    memcpy(h->position,xyz,sizeof(h->position));
    while (h->count && tick-h->inputs[0].tick>45u) oso_history_remove(h,1);
    for (unsigned i=0;i<h->count;i++) {
        const OsoSentInput *entry=h->inputs+i;
        if (entry->seq==seq && entry->mask==mask && entry->tick<tick) {
            *matched=*entry;
            oso_history_remove(h,i+1);
            return i+1;
        }
    }
    return 0;
}

/* Local presentation only. Transform deltas come from one real game step
   each. Never run the controller, physics or events a second time. */
#define OSO_PREVIEW_STEPS 12u
typedef struct {
    unsigned long step;
    float x,y;
    unsigned mask;
} OsoLocalDelta;
typedef struct {
    OsoSentInput ack;
    unsigned long epoch,tick;
    float host[3];
    const void *actor;
    uint64_t generation;
    unsigned long step;
    float base[3],x,y,z,rise,drop;
    unsigned mask,count,continuous,airborne,falls;
    float turn_x,turn_y;
    unsigned long turn_step;
    unsigned braking;
    OsoLocalDelta deltas[OSO_PREVIEW_STEPS];
} OsoPreview;

static int oso_walk_mask(unsigned mask)
{
    return mask<16u && (mask&3u)!=3u && (mask&12u)!=12u;
}

/* Only observed ordinary jump clips. Require a real frame and a matching
   native airborne controller at placement and again at each display pass. */
static int oso_preview_jump(unsigned anim)
{
    unsigned clip=anim>>16;
    return (anim&65535u) && (clip==4 || clip==6 || clip==7 || clip==8);
}

/* Preserve an anchor on a repeated host sample only if its sequence and
   mask still agree. A newer receipt must come from the sent history. */
static void oso_preview_frame(OsoPreview *p, const OsoInputHistory *h,
                              unsigned long seq, unsigned mask, const OsoSentInput *match,
                              unsigned anim)
{
    float dx=h->position[0]-p->host[0], dy=h->position[1]-p->host[1];
    float dz=h->position[2]-p->host[2];
    unsigned air=oso_preview_jump(anim);
    if (!seq || !oso_walk_mask(air ? mask&~16u : mask) || !h->epoch || !h->tick || !h->since ||
        h->since>=h->tick || !oso_local_point(h->position) ||
        (p->tick && (h->epoch!=p->epoch || h->tick!=p->tick+1 ||
          !(dx*dx+dy*dy<=0.36f && dz*dz<=(air ? 0.0625f : 0.0225f))))) {
        *p=(OsoPreview){0};
        return;
    }
    if (match && match->seq>p->ack.seq && match->step>=p->ack.step)
        p->ack=*match;
    if (seq!=p->ack.seq || mask!=p->ack.mask || !p->ack.step ||
        p->ack.tick<h->since || p->ack.tick>=h->tick || h->tick-p->ack.tick>45u) {
        *p=(OsoPreview){0};
        return;
    }
    if (p->airborne!=air) {
        /* Discard the old mode's path even inside a coalesced read. */
        OsoSentInput ack=p->ack;
        *p=(OsoPreview){0};
        p->ack=ack;
        p->airborne=air;
    }
    if (p->drop>0) p->z=0; /* a fall must never contribute to a new ascent */
    /* A delayed poll can contain several complete descending poses.
       Keep the newest measured drop only within an unbroken fall. */
    if (air && p->tick && dz<0 && ((anim>>16)==6 || (anim>>16)==8)) {
        if (p->falls<2) ++p->falls;
        p->drop=-dz;
    } else {
        p->falls=0;
        p->drop=0;
    }
    p->rise=air && p->tick && dz>0 && (anim>>16)!=8 ? dz : 0;
    if (!p->rise) p->z=0;
    p->tick=h->tick;
    p->epoch=h->epoch;
    memcpy(p->host,h->position,sizeof p->host);
}

/* Bound the complete displacement, even on a diagonal. */
static void oso_preview_limit(float *x, float *y)
{
    float length=(*x<0 ? -*x : *x)+(*y<0 ? -*y : *y);
    if (length>0.5f) { *x*=0.5f/length; *y*=0.5f/length; }
}

/* During release the host may still be consuming the last held command.
   Split the correction across two displays only if the first would snap
   back along the same path. Never add native coast to the old lead. */
static int oso_preview_brake(OsoPreview *p, float dx, float dy, float hx, float hy)
{
    float rx=p->x-hx, ry=p->y-hy;
    float length=p->x*p->x+p->y*p->y;
    float left=rx*rx+ry*ry;
    float along=p->x*rx+p->y*ry;
    p->braking=p->mask && p->ack.mask==p->mask && p->count &&
        left>0.000004f && left<=length && along>0 && along*along>=0.75f*left*length &&
        dx*rx+dy*ry>0;
    p->count=p->mask=0;
    p->turn_x=p->turn_y=0;
    p->turn_step=0;
    p->x=p->braking ? rx*0.5f : 0;
    p->y=p->braking ? ry*0.5f : 0;
    return p->braking!=0;
}

/* Verify a complete suffix of actual writes. Idle heartbeats may precede
   the press, never interrupt it. A held key alone is not a receipt. */
static int oso_preview_pending(const OsoPreview *p, const OsoInputHistory *h,
                               const OsoInputTrace *t, unsigned mask)
{
    const OsoSentInput *last=&p->ack;
    if (!mask || !oso_walk_mask(mask) || mask!=p->mask || !p->count ||
        !last->seq || (last->mask && last->mask!=mask) || !h->count ||
        h->epoch!=p->epoch || h->tick!=p->tick || t->remaining || t->epoch!=p->epoch)
        return 0;
    for (unsigned i=0;i<p->count;++i)
        if (p->deltas[i].mask!=mask) return 0;
    for (unsigned i=0;i<h->count;++i) {
        const OsoSentInput *s=h->inputs+i;
        if (s->seq!=last->seq+1 || (s->mask!=mask && (s->mask || last->mask)) ||
            s->step<=last->step || s->step>t->step || s->tick<last->tick || s->tick>h->tick)
            return 0;
        last=s;
    }
    return last->seq==t->latest && last->mask==mask;
}

/* Two completed steering sends can still be waiting behind a stationary
   idle receipt as the preview approaches expiry. Require the uninterrupted
   run to cover the first measured segment (base step to first delta).
   Do not switch an already continuous path to half speed mid-stride. */
static int oso_preview_waiting(const OsoPreview *p, const OsoInputHistory *h,
                               const OsoInputTrace *t, unsigned mask, unsigned anim,
                               const float before[3])
{
    if (p->airborne || !anim || (anim>>16) || p->continuous || p->ack.mask ||
        h->count<2 || h->inputs[0].mask!=mask || t->step!=p->step+1 ||
        !oso_preview_pending(p,h,t,mask) ||
        h->inputs[0].step>p->deltas[0].step || memcmp(p->host,p->base,sizeof p->base))
        return 0;
    return h->inputs[h->count-1].step>=p->deltas[0].step-1 && before &&
           (before[0]-p->base[0])*p->x+(before[1]-p->base[1])*p->y>0;
}

/* before is the native result before correction. base is the *previous*
   host placement, never a rendered or predicted point. On each step
   rebase only the still-unacknowledged horizontal travel on this host
   position. Discard invalid states, large corrections and stale receipts. */
static int oso_preview_step(OsoPreview *p, const void *actor, uint64_t generation,
                            unsigned long step, unsigned mask, const float before[3])
{
    unsigned keep=0;
    float dx,dy,dz,hx,hy,hz,x=0,y=0;
    /* Consume a burst once. A repeated display drains its remaining
       altitude and never starts another fall on a stale host tick. */
    float drop=p->falls>=2 ? p->drop : 0;
    p->falls=0;
    p->drop=0;
    if (p->airborne) mask&=~16u;
    if (!p->tick || !actor || !generation || !oso_local_point(before) || !oso_walk_mask(mask) ||
        step<=p->ack.step || step-p->ack.step>OSO_PREVIEW_STEPS) {
        *p=(OsoPreview){0};
        return 0;
    }
    if (p->actor && (p->actor!=actor || p->generation!=generation || step!=p->step+1)) {
        *p=(OsoPreview){0}; /* require a new receipt before re-anchoring */
        return 0;
    }
    if (!p->actor) {
        /* There is no trustworthy displacement on the first observation. */
        p->actor=actor;
        p->generation=generation;
        p->step=step;
        p->mask=mask;
        memcpy(p->base,p->host,sizeof p->base);
        return 0;
    }
    dx=before[0]-p->base[0];
    dy=before[1]-p->base[1];
    dz=before[2]-p->base[2];
    hx=p->host[0]-p->base[0];
    hy=p->host[1]-p->base[1];
    hz=p->host[2]-p->base[2];
    if (!(dx*dx+dy*dy<=0.16f && dz*dz<=(p->airborne ? 0.0625f : 0.0225f) &&
          hx*hx+hy*hy<=0.36f && hz*hz<=(p->airborne ? 0.25f : 0.0225f))) {
        *p=(OsoPreview){0}; /* includes multiple coalesced host teleports */
        return 0;
    }
    p->step=step;
    memcpy(p->base,p->host,sizeof p->base);
    p->continuous=0;
    if (p->braking) { p->x=p->y=0; p->braking=0; }
    if (!mask && !p->airborne) return oso_preview_brake(p,dx,dy,hx,hy);
    if (!oso_walk_mask(mask|p->mask)) {
        /* Inertia can keep the native actor travelling in the old direction
           for several steps after a direct reversal. Remember the outgoing
           direction, never the displacement, while the new input is pending. */
        if (!p->airborne && p->count) {
            OsoLocalDelta last=p->deltas[p->count-1];
            p->turn_x=last.x;
            p->turn_y=last.y;
        } else p->turn_x=p->turn_y=0;
        p->turn_step=(p->turn_x || p->turn_y) ? step : 0;
        p->count=0;
        p->mask=mask;
        p->x=p->y=p->z=0;
        return 0;
    }
    if (p->turn_x || p->turn_y) {
        /* An earlier press of this key can still be in flight across a reversal. */
        if (p->mask==mask && (p->ack.mask!=mask || p->ack.step<p->turn_step) &&
            dx*p->turn_x+dy*p->turn_y>0)
            return 0;
        p->turn_x=p->turn_y=0;
        p->turn_step=0;
    }
    /* A vertical press can have no steering. Retire horizontal travel
       on release without dropping the confirmed ascent. */
    if (!mask) {
        p->count=0;
        dx=dy=p->x=p->y=0;
    }
    p->mask=mask;
    for (unsigned i=0;i<p->count;++i) {
        OsoLocalDelta d=p->deltas[i];
        if (d.step>p->ack.step) {
            if (!oso_walk_mask(mask|d.mask) ||
                (!p->airborne && dx*d.x+dy*d.y < -0.000001f)) {
                /* A diagonal or perpendicular turn can share past travel.
                   Compare actual world-space travel too. The same held key
                   can reverse direction when the camera swings around. */
                keep=0;
                x=y=p->x=p->y=0;
                continue;
            }
            p->deltas[keep++]=d;
            x+=d.x; y+=d.y;
        }
    }
    if (keep>=OSO_PREVIEW_STEPS) { *p=(OsoPreview){0}; return 0; }
    p->deltas[keep++]=(OsoLocalDelta){step,dx,dy,mask};
    p->count=keep;
    x+=dx; y+=dy;
    oso_preview_limit(&x,&y);
    /* Reconcile in world coordinates. Carry the last visible point forward
       by this native step, then subtract the distance the host already
       covered. Blending offsets directly would count that movement twice. */
    float carry_x=p->x+dx-hx, carry_y=p->y+dy-hy;
    if (p->x*p->x+p->y*p->y>0.000001f && x*carry_x+y*carry_y>0) {
        p->continuous=1;
        x+=carry_x;
        y+=carry_y;
    }
    p->x=x*0.5f;
    p->y=y*0.5f;
    oso_preview_limit(&p->x,&p->y);
    /* At most one rising step, even if the host stalls. Never project
       down through the floor. Approach zero at the slower of the two
       ascents. During a descending burst, defer at most one segment
       and half the correction until the next display. */
    if (p->rise>0 && dz>0 && hz>=0) {
        float cap=dz<p->rise ? dz : p->rise;
        float carry=p->z+dz-hz;
        if (carry<0 || p->z<=0) carry=0;
        p->z=(cap+carry)*0.5f;
        if (p->z>cap) p->z=cap;
    } else if (drop>0 && hz<0 && dz<0) {
        p->z=-hz*0.5f;
        if (p->z>drop) p->z=drop;
        if (p->z>0.20f) p->z=0.20f;
        p->drop=drop;
    } else p->z=0;
    return p->x*p->x+p->y*p->y+p->z*p->z>0.000001f;
}

/* Decimal unsigned records only, with no strtoul sign or overflow coercion. */
static int oso_motion_decode(OsoMotion *pending, const char *line, unsigned long incoming)
{
    OsoMotion f = {0};
    unsigned i=0;
    if (strncmp(line,"KEYS ",5)) return 0;
    line+=5;
    for (;;) {
        uint32_t v=0, limit=(i==0 || i>8) ? UINT32_MAX : i>4 ? 65536u : 32767u;
        int n=0;
        if (i>12) return 0;
        while (*line>='0' && *line<='9') {
            unsigned d=(unsigned)(*line++-'0');
            if (++n>10 || v>(limit-d)/10u) return 0;
            v=v*10u+d;
        }
        if (!n) return 0;
        if (!i) f.tick=v;
        else if (i<=4) f.keys[i-1]=v;
        else if (i<=8) f.yaw[i-5]=v;
        else f.anim[i-9]=v;
        ++i;
        if (!*line) break;
        if (*line++!=' ') return 0;
    }
    if (!f.tick || (i!=5 && i!=9 && i!=13)) return 0;
    if (f.tick>incoming && f.tick>pending->tick) *pending=f;
    return 1;
}

static void oso_motion_commit(OsoMotion *live, const OsoMotion *pending,
                              unsigned long tick, unsigned roster)
{
    unsigned i;
    if (pending->tick!=tick) { memset(live,0,sizeof(*live)); return; }
    *live=*pending;
    for (i=0;i<4;i++) if (!(roster & (1u<<i)))
        live->keys[i]=live->yaw[i]=live->anim[i]=0;
}
#endif
