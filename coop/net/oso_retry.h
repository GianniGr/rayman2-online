#ifndef OSO_RETRY_H
#define OSO_RETRY_H
#include <stdint.h>
#include <string.h>

/* Subscription replies are decimal lease serials, not actor pointers.
 * Parse the whole record before replacing any slot. A reconnect always
 * arrives on a new socket and starts with an empty serial table. */
static int oso_guest_generations(uint32_t current[4], const char *line, unsigned local,
                                 unsigned *reused)
{
    uint32_t next[4]={0};
    unsigned changed=0;
    if (local<1 || local>4 || strncmp(line,"GENERATIONS ",12)) return 0;
    line+=11;
    for (unsigned i=0;i<4;i++) {
        unsigned digits=0;
        if (*line++!=' ') return 0;
        while (*line>='0' && *line<='9') {
            unsigned digit=(unsigned)(*line++-'0');
            if (++digits>10 || next[i]>(UINT32_MAX-digit)/10u) return 0;
            next[i]=next[i]*10u+digit;
        }
        if (!digits) return 0;
        for (unsigned j=0;j<i;++j)
            if (next[i] && next[i]==next[j]) return 0;
        if (current[i] && next[i] && current[i]!=next[i]) changed|=1u<<i;
    }
    if (*line || !next[local-1] || (changed & (1u<<(local-1)))) return 0;
    memcpy(current,next,sizeof next);
    *reused=changed;
    return 1;
}

/* Finish any partial control line before LEAVE. Never splice a command
   over a partially sent INPUTT, vote, or initial subscription. */
static int oso_leave_packet(char *packet, unsigned capacity, const char *tail, int pending)
{
    if (pending<0 || capacity<6 || (unsigned)pending>capacity-6) return 0;
    if (pending) memcpy(packet,tail,pending);
    memcpy(packet+pending,"LEAVE\n",6);
    return pending+6;
}

static uint32_t oso_leave_remaining(uint32_t start, uint32_t now)
{
    uint32_t age=now-start;
    return age<250u ? 250u-age : 0u;
}
typedef struct {
    uint32_t started, last;
    unsigned slot, attempts, confirmed;
} OsoRetry;

static void oso_retry_begin(OsoRetry *r, unsigned slot, uint32_t now)
{
    if (slot>=1 && slot<=4 && (!r->slot || (r->confirmed && slot==r->slot)))
        *r=(OsoRetry){now,now,slot,0,0};
}
static void oso_retry_confirm(OsoRetry *r, unsigned slot)
{
    /* A ROSTER reply proves that the host processed our subscription and
     * confirmed its rotated ticket. A later loss gets a new reservation,
     * even if we were still waiting in the lobby for the first world. */
    if (slot && slot==r->slot) r->confirmed=1;
}
static int oso_retry_expired(const OsoRetry *r, uint32_t now)
{
    return r->slot && (uint32_t)(now-r->started)>=8000u;
}
static unsigned oso_retry_seconds(const OsoRetry *r, uint32_t now)
{
    uint32_t age=now-r->started;
    return r->slot && !r->confirmed && age<8000u ? (8000u-age+999u)/1000u : 0u;
}

/* A receive-only link can keep delivering fresh poses long after the host
 * released the controls. Detect it only after this lease has demonstrated
 * sample receipts. A delayed pre-stall receipt cannot release the guard. */
typedef struct {
    uint32_t accepted, progress_at, resume_after;
} OsoInputReceipts;

static void oso_track_receipts(OsoInputReceipts *r, uint32_t now,
                               uint32_t sampled, uint32_t written, uint32_t queued)
{
    if (sampled>r->accepted && sampled<=written) {
        r->accepted=sampled;
        r->progress_at=now;
        if (sampled>r->resume_after) r->resume_after=0;
    }
    if (!r->accepted || r->resume_after) return;
    if (written<=r->accepted || written-r->accepted<5u) r->progress_at=now;
    else if ((uint32_t)(now-r->progress_at)>=1200u)
        r->resume_after=queued;
}
/* Receiving the proof is only half of the exchange. Wait for the relay's
 * ROSTER acknowledgement before switching to the longer load deadline. */
static int oso_retry_timed_out(const OsoRetry *r, uint32_t now, unsigned seat, int waiting_token)
{
    return (!seat || waiting_token || !r->confirmed) && oso_retry_expired(r,now);
}

/* Bound a single silent attempt, leaving time for another connection
 * inside the original eight-second reservation. */
static int oso_admission_stalled(const OsoRetry *r, unsigned seat, uint32_t age)
{
    if (r->slot && !r->confirmed) return age>=2250u;
    return !seat && age>=5000u;
}
static int oso_retry_due(OsoRetry *r, uint32_t now)
{
    unsigned gap=r->attempts<3 ? 250u<<r->attempts : 1500u;
    if (!r->slot || oso_retry_expired(r,now) || (uint32_t)(now-r->last)<gap) return 0;
    ++r->attempts;
    r->last=now;
    return 1;
}
static int oso_retry_accept(const OsoRetry *r, unsigned assigned)
{
    return assigned>=1 && assigned<=4 && (!r->slot || assigned==r->slot);
}
#endif
