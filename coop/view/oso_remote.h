#ifndef OSO_REMOTE_H
#define OSO_REMOTE_H
#include <stdint.h>
#include <string.h>
#include <float.h>

/* A host tick is 1000 clock units at 60 Hz. Keep integer differences so a
 * long-running session never loses a fractional step to float precision. */
enum { OSO_REMOTE_POINTS=9, OSO_REMOTE_STALE=9000 };
enum { OSO_REMOTE_TURN=5461 }; /* One twelfth of a full turn. */
#define OSO_REMOTE_HEIGHT_LIMIT 0.45f
typedef struct {
    uint32_t tick;
    unsigned yaw;
    float xyz[3];
} OsoRemotePoint;
typedef struct OsoRemoteTrail {
    OsoRemotePoint point[OSO_REMOTE_POINTS]; /* newest first */
    unsigned count;
    uint32_t received;
    unsigned steady;
} OsoRemoteTrail;
typedef struct {
    uint32_t tick, at;
    unsigned lag;
    uint32_t from_tick, to_tick;
} OsoRemoteClock;

static inline float oso_remote_distance2(const float *a, const float *b)
{
    float x=a[0]-b[0], y=a[1]-b[1], z=a[2]-b[2];
    return x*x+y*y+z*z;
}

/* The standing intro lock used by the native character handoff. */
static inline int oso_remote_scripted(unsigned anim)
{
    return anim==((105u<<16)|1u);
}

/* Called once per committed WORLD, including every complete pair in a
 * single recv. Invalid points, large skips and warps split the path even
 * when both ends of a burst happen to occupy the same position. */
static inline void oso_remote_push(OsoRemoteTrail *trail, uint32_t tick, uint32_t now,
                                   const float *xyz, unsigned yaw)
{
    OsoRemotePoint *last=trail->point;
    if (!xyz || !tick) { trail->count=0; return; }
    for (int k=0;k<3;++k)
        if (!(xyz[k]>=-100000.0f && xyz[k]<=100000.0f)) { trail->count=0; return; }
    if (trail->count) {
        float dz=xyz[2]-last->xyz[2];
        if (tick<=last->tick) return;
        /* A flat sample immediately after a fall confirms the observed
         * landing height. Never replay a point above the landing during
         * the first grounded animation. Steps and ledges can also settle. */
        int settled=trail->count>=2 && tick-last->tick==1 &&
                    last->tick-trail->point[1].tick==1 &&
                    dz>=-.001f && dz<=.001f && last->xyz[2]-trail->point[1].xyz[2]<-.02f;
        float vertical_limit=1.25f*(tick-last->tick);
        if (tick-last->tick>4 || now-trail->received>=OSO_REMOTE_STALE ||
            settled || dz>vertical_limit || dz< -vertical_limit ||
            oso_remote_distance2(xyz,last->xyz)>(tick-last->tick==1 ? 16.0f : 64.0f)) trail->count=0;
    }
    if (!trail->count || tick-last->tick!=1 || now-trail->received<600u ||
        now-trail->received>1400u)
        trail->steady=0;
    else if (trail->steady<3) ++trail->steady;
    if (trail->count<OSO_REMOTE_POINTS) ++trail->count;
    memmove(last+1,last,(trail->count-1)*sizeof *last);
    last->tick=tick;
    last->yaw=yaw<=65536u ? yaw : 0;
    memcpy(last->xyz,xyz,sizeof last->xyz);
    trail->received=now;
}

/* Move the cursor along the received path, never correct just Z in place.
 * Cap visual altitude error in either direction. On a vertical reversal
 * the oldest safe sample is the crest or low point, not the opposite leg. */
static inline unsigned oso_remote_air_lag(const OsoRemoteTrail *trail,unsigned lag)
{
    const OsoRemotePoint *head=trail->point;
    /* At large map heights, converting the selected point back to float
     * can round beyond the budget. Reserve one relative precision step. */
    float z=head->xyz[2];
    float limit=OSO_REMOTE_HEIGHT_LIMIT-((z<0 ? -z : z)+1.0f)*FLT_EPSILON;
    int direction=0;
    for (unsigned i=1;i<trail->count;++i) {
        const OsoRemotePoint *a=head+i, *b=a-1;
        unsigned begin=(head->tick-b->tick)*1000u;
        unsigned end=(head->tick-a->tick)*1000u;
        float za=a->xyz[2]-head->xyz[2], zb=b->xyz[2]-head->xyz[2];
        /* A quantised apex can contain several equal heights. Carry the
         * last non-flat slope over that plateau to find the opposite leg. */
        float rise=zb-za;
        if (rise>.001f || rise<-.001f) {
            int sign=rise>0 ? 1 : -1;
            if (direction && sign!=direction) return begin;
            direction=sign;
        }
        if (za>limit || za< -limit) {
            float bound=za>0 ? limit : -limit;
            unsigned cap=begin+(unsigned)((end-begin)*((bound-zb)/(za-zb)));
            return lag<cap ? lag : cap;
        }
        if (lag<=end) break;
    }
    return lag;
}

/* Camera-driven turns can change facing faster than the clone translates.
 * Walk back over confirmed shortest arcs, charging all changes against a
 * shared angular budget. A turn in place must not rewind the position.
 * An unknown facing or a near reversal ends the usable angular history. */
static inline unsigned oso_remote_facing(const OsoRemoteTrail *trail,unsigned lag,unsigned yaw)
{
    unsigned budget=OSO_REMOTE_TURN;
    if (!yaw || !trail->count || trail->point[0].yaw!=yaw) return yaw;
    for (unsigned i=1;i<trail->count;++i) {
        const OsoRemotePoint *a=trail->point+i,*b=a-1;
        unsigned span=(b->tick-a->tick)*1000u;
        if (!a->yaw || !span) return b->yaw;
        int delta=(int)((a->yaw-b->yaw+32768u)&65535u)-32768;
        unsigned turn=(unsigned)(delta<0 ? -delta : delta);
        if (turn>=21845u) return b->yaw;
        /* An exact half-step rounds to the newer confirmed angle. */
        unsigned step=lag<span ? (turn*lag+(span-1u)/2u)/span : turn;
        if (step>=budget || lag<=span) {
            if (step>budget) step=budget;
            return ((b->yaw-1u+(delta<0 ? 0u-step : step))&65535u)+1u;
        }
        budget-=step;
        lag-=span;
    }
    return yaw;
}

/* Skip only a confirmed stationary run. Require three equal, contiguous
 * samples including facing, plus a real following change. Never shorten
 * an isolated flat jump crest, a turn in place or the approach to a stop. */
static inline unsigned oso_remote_resume_lag(const OsoRemoteTrail *trail,unsigned lag,unsigned prior,unsigned elapsed)
{
    const OsoRemotePoint *p=trail->point;
    if (!lag || !elapsed || trail->count<4) return lag;
    for (unsigned i=1;i+2<trail->count;++i) {
        const OsoRemotePoint *a=p+i;
        unsigned start=(p->tick-a->tick)*1000u;
        if (lag<start) break;
        if (a->tick+1!=(a-1)->tick || !a->yaw || a->yaw!=(a-1)->yaw || (a-1)->xyz[2]<a->xyz[2] ||
            oso_remote_distance2(a->xyz,(a-1)->xyz)>.25f ||
            !memcmp(a->xyz,(a-1)->xyz,sizeof a->xyz)) continue;
        unsigned j=i;
        while (j+1<trail->count && p[j+1].tick+1==p[j].tick && p[j+1].yaw==a->yaw &&
               !memcmp(a->xyz,p[j+1].xyz,sizeof a->xyz)) ++j;
        if (j>=i+2 && prior<=(p->tick-p[j].tick)*1000u)
            return start-(elapsed<1000u ? elapsed/2u : 500u);
        i=j;
    }
    return lag;
}

/* Three short, consecutive drops with an accelerating approach. The
 * newest drop can be shorter at contact. A flat still cuts the trail. */
static inline int oso_remote_falling(const OsoRemoteTrail *trail)
{
    const OsoRemotePoint *p=trail->point;
    if (trail->count<4) return 0;
    float drop[3];
    for (unsigned i=0;i<3;i++) {
        drop[i]=p[i+1].xyz[2]-p[i].xyz[2];
        if (p[i].tick-p[i+1].tick!=1 || drop[i]<.1f || drop[i]>OSO_REMOTE_HEIGHT_LIMIT ||
            oso_remote_distance2(p[i].xyz,p[i+1].xyz)>.25f) return 0;
    }
    return drop[1]>drop[2]+.001f;
}

/* Use the one-tick buffer during irregular delivery. Three consecutive
 * regular host updates allow a half-tick target, approached gradually.
 * On a confirmed fall use that same target on single updates rather
 * than rebuilding delay just before a possible landing snap.
 * Cover bursts at up to 1.5x. During silence drain and hold. */
static inline void oso_remote_present(OsoRemoteClock *clock, const OsoRemoteTrail *trail,
                                      uint32_t tick, uint32_t now, int continuous,
                                      float xyz[3], unsigned *yaw)
{
    OsoRemoteClock old=*clock;
    uint32_t elapsed=now-old.at;
    unsigned lag, advance;
    *clock=(OsoRemoteClock){tick,now,0,tick,tick};
    if (!continuous || !trail || trail->count<2 || !old.tick ||
        tick!=trail->point[0].tick || tick<old.tick || tick-old.tick>8 ||
        old.tick<trail->point[trail->count-1].tick || elapsed>=OSO_REMOTE_STALE ||
        now-trail->received>=OSO_REMOTE_STALE ||
        memcmp(xyz,trail->point[0].xyz,sizeof trail->point[0].xyz)) return;
    lag=old.lag+(tick-old.tick)*1000u;
    if (!lag || lag>8000u) return;
    advance=elapsed>2000u ? 2000u : elapsed;
    if (lag>3000u) advance+=advance/2u;
    else if (tick!=old.tick && (trail->steady>=3 ||
             (tick-old.tick==1 && oso_remote_falling(trail)))) {
        /* Reserve enough of this segment for the remaining renders
         * before the next 60 Hz update. A fixed half-tick target at
         * 240 Hz rushes the first step and shortens the fourth. */
        unsigned target=elapsed<500u ? 1000u-elapsed : 500u;
        unsigned desired=lag>target ? lag-target : 0u;
        unsigned low=advance-advance/4u, high=advance+advance/4u;
        advance=desired<low ? low : desired>high ? high : desired;
    } else if (tick!=old.tick && lag<1800u) advance/=2u;
    if (advance>=lag) return;
    unsigned prior=lag;
    lag=oso_remote_air_lag(trail,lag-advance);
    lag=oso_remote_resume_lag(trail,lag,prior,elapsed);
    if (!lag) return;
    for (unsigned i=1;i<trail->count;++i) {
        const OsoRemotePoint *a=trail->point+i,*b=a-1;
        unsigned start=(tick-a->tick)*1000u, end=(tick-b->tick)*1000u;
        if (lag<=start) {
            float out[3];
            float t=(float)(start-lag)/(float)(start-end);
            for (int k=0;k<3;++k) out[k]=a->xyz[k]+(b->xyz[k]-a->xyz[k])*t;
            if (oso_remote_distance2(out,xyz)>16.0f) return;
            memcpy(xyz,out,sizeof out);
            *yaw=oso_remote_facing(trail,lag,*yaw);
            clock->lag=lag;
            clock->from_tick=a->tick;
            clock->to_tick=b->tick;
            return;
        }
    }
}
#endif
