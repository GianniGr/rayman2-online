#ifndef OSO_ACTOR_IO_H
#define OSO_ACTOR_IO_H
#include "oso_seats.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32) && defined(_MSC_VER)
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#endif

/* Relay snapshots are closed before publication, then renamed into place.
   The rename's DELETE handle can outlive the name change. CRT fopen denies
   delete sharing and would turn that valid sample into a one-tick release.
   Read the name once, allowing a concurrent rename but no in-place writer. */
static inline FILE *oso_read_snapshot(const char *path)
{
#if defined(_WIN32) && defined(_MSC_VER)
    HANDLE handle=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                              NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (handle==INVALID_HANDLE_VALUE) {
        DWORD error=GetLastError();
        _set_doserrno(error);
        errno=(error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND) ? ENOENT :
              (error==ERROR_SHARING_VIOLATION || error==ERROR_ACCESS_DENIED) ? EACCES : EIO;
        return NULL;
    }
    int fd=_open_osfhandle((intptr_t)handle,_O_RDONLY|_O_BINARY|_O_NOINHERIT);
    if (fd<0) {
        CloseHandle(handle);
        return NULL;
    }
    FILE *stream=_fdopen(fd,"rb");
    if (!stream) _close(fd);
    return stream;
#else
    return fopen(path,"rb");
#endif
}

/* The PC analog read subtracts the calibrated center even with no key
   held. Clones receive digital input and a zero analog sample. Give each
   its own neutral calibration, including the native default limits. */
typedef struct {
    signed char x,y,min_x,max_x,min_y,max_y;
} OsoPadCalibration;

extern signed char IPT_g_cJoystickXcenter,IPT_g_cJoystickYcenter;
extern signed char g_cJoystickXmin,g_cJoystickXmax,g_cJoystickYmin,g_cJoystickYmax;

static inline OsoPadCalibration oso_pad_neutral(void)
{
    return (OsoPadCalibration){0,0,-50,50,-50,50};
}

static inline void oso_swap_calibration(OsoPadCalibration *pad)
{
    OsoPadCalibration saved={IPT_g_cJoystickXcenter,IPT_g_cJoystickYcenter,
        g_cJoystickXmin,g_cJoystickXmax,g_cJoystickYmin,g_cJoystickYmax};
    IPT_g_cJoystickXcenter=pad->x;
    IPT_g_cJoystickYcenter=pad->y;
    g_cJoystickXmin=pad->min_x;
    g_cJoystickXmax=pad->max_x;
    g_cJoystickYmin=pad->min_y;
    g_cJoystickYmax=pad->max_y;
    *pad=saved;
}

/* Local mailbox sequences are independent for each player. An empty or
   invalid file releases controls immediately, a stuck writer after 15 steps. */
typedef struct {
    unsigned long seq, generation;
    unsigned age, seen, sampled;
    unsigned valid, raw, heading;
    unsigned probe_release; /* One unused Windows handoff, never input authority. */
} OsoInputAge;

/* A confirmed return ends the previous life’s input history. Retain the
 * mailbox identity so rereading the same old record cannot revive a shot
 * or steering impulse. The next fresh sample is an ordinary first press. */
static inline int oso_recovered_input(OsoSeats *seats,unsigned seat,void *actor,
                                      OsoInputAge *input,OsoInputAge *applied)
{
    OsoSeat *slot;
    if (!seats || !actor || !input || !applied || seat==seats->local ||
        actor==seats->hero || oso_seat_actor(seats,seat)!=actor) return 0;
    slot=&seats->slot[seat-1];
    if (!slot->lease) return 0;
    slot->previous=slot->current=0;
    memset(slot->duration,0,sizeof slot->duration);
    input->age=15;
    input->sampled=input->valid=input->raw=input->heading=0;
    *applied=(OsoInputAge){0};
    return 1;
}

/* Observe only seats present during a lock. Existing players can be
   stranded too. Never carry evidence across a moving frame or new owner. */
typedef struct {
    uint64_t lease;
    unsigned pose, age;
    double xyz[3];
} OsoHandoff;

/* The guide takes the camera before its first page exists. Wait for
   both the guide's own reaction and the camera takeover, then bridge
   only the walk to the first prompt. No page token or vote is created. */
typedef struct {
    void *guide, *camera;
    long id;
    unsigned long start, state;
    int reaction;
} OsoGuideLead;

static inline int oso_lead_active(OsoGuideLead *lead,unsigned long tick)
{
    /* Observed first prompts at +101 through +176. Never renew a hold
       from repeated AI calls or a stopped controller. */
    if (lead->guide && (tick-lead->start>240 ||
        (!lead->camera && tick-lead->start>1))) *lead=(OsoGuideLead){0};
    return lead->camera!=NULL;
}

static inline void oso_lead_observe(OsoGuideLead *lead,unsigned long tick,
    void *actor,long id,long family,long model,int reflex,
    unsigned long from,unsigned long to,unsigned long count)
{
    (void)oso_lead_active(lead,tick);
    if (!actor) return;
    if (id==2 && !reflex && lead->guide) {
        if (family==1 && model==1 && from==1 && to==9 && lead->reaction &&
            !lead->camera && tick-lead->start==1) lead->camera=actor;
        else *lead=(OsoGuideLead){0};
        return;
    }
    if (id!=54 && id!=79 && id!=63) return;
    if (family!=23 || model!=32 || (!reflex && count!=11)) {
        if (id==lead->id) *lead=(OsoGuideLead){0};
        return;
    }
    if (!lead->guide) {
        if (!reflex && from==2 && to==3)
            *lead=(OsoGuideLead){actor,NULL,id,tick,3,0};
        return;
    }
    if (id!=lead->id) return;
    if (actor==lead->guide) {
        if (reflex) {
            if (from==4 && to==2 && tick==lead->start && !lead->reaction) {
                lead->reaction=1;
                return;
            }
            if (from==2 && to==3 && lead->state==4 && lead->camera) return;
        } else if (from==lead->state && lead->camera &&
                  ((from==3 && to==4) ||
                   (id==79 && ((from==3 && to==10) || (from==10 && to==4))))) {
            lead->state=to;
            return;
        }
    }
    /* The normal 4 -> 11 edge hands off to the page lock. Any other
       departure (or a reused actor slot) releases controls immediately. */
    *lead=(OsoGuideLead){0};
}

static inline int oso_lead_grounded(unsigned flags,int interacting,int normal)
{
    /* Never take away airborne steering, swimming, a ride or a grab. */
    return flags==1u && !interacting && normal;
}

/* Only the verified swimming release can use a non-grounded template.
   Its clip can begin just before the dynamics swim bit is set. */
static inline int oso_swim_template(unsigned pose, unsigned flags)
{
    return (pose >> 16) == 50 && !(flags & ~2u);
}

/* Retail Fix.sna: the ground reflex's level permission is a Boolean.
   Do not copy the adjacent per-player water contact or motion state. */
enum { OSO_BANK_SWIM_VAR = 85 };
static inline int oso_enable_bank_swim(const char *source, char *guest,
    unsigned count, unsigned long size, unsigned long offset, int boolean)
{
    if (!source || !guest || source == guest || count != 115 || size != 523 ||
        offset != 498 || !boolean || source[offset] != 1 || guest[offset] != 0)
        return 0;
    guest[offset] = source[offset];
    return 1;
}

static inline int oso_handoff_step(OsoHandoff *s, uint64_t lease, int locked,
    unsigned pose, const double xyz[3])
{
    int same = s->lease == lease;
    int still = same && pose && pose == s->pose &&
                xyz[0] == s->xyz[0] && xyz[1] == s->xyz[1] && xyz[2] == s->xyz[2];
    if (!lease || (!locked && (!same || !pose || (s->age && !still)))) {
        *s = (OsoHandoff){0};
        return 0;
    }
    s->lease = lease;
    s->pose = pose;
    memcpy(s->xyz, xyz, sizeof s->xyz);
    /* Late joiners may need a few more samples after the handoff. */
    if (!still) s->age = !!pose;
    else if (s->age < 8) ++s->age;
    if (locked || s->age < 8) return 0;
    *s = (OsoHandoff){0};
    return 1;
}

/* Startup clones can land under ordinary physics instead of inheriting
   the locked pose. Observe only original, idle actors until release. */
typedef struct {
    OsoHandoff floor;
    void *actor;
    uint64_t host;
    double origin[2];
    int tunnel;
} OsoIdleArrival;

static inline int oso_idle_arrival(OsoIdleArrival *s,int begin,int entry,int released,
                                   uint64_t host,uint64_t lease,void *actor,unsigned keys,
                                   int grounded,const double xyz[3],const double *tunnel)
{
    if (begin) *s=(OsoIdleArrival){.actor=actor,.host=host,
        .origin={xyz[0],xyz[1]},.tunnel=!!tunnel};
    if (!host || !lease || !actor || keys || actor!=s->actor || host!=s->host ||
        (!begin && lease!=s->floor.lease) || (!entry && !released) ||
        s->tunnel!=!!tunnel) goto cancel;
    if (tunnel) {
        /* Bast_22 #51: same spawn as P1, then a short vertical drop
           (.010 XY drift). Never recall a player who left that spot.
           Require P1 to leave the shared two-unit spawn radius. */
        double x=xyz[0]-s->origin[0],y=xyz[1]-s->origin[1];
        double dx=tunnel[0]-s->origin[0],dy=tunnel[1]-s->origin[1];
        if (!(x*x+y*y<=.0025) || (begin && !(dx*dx+dy*dy<=.0025)) ||
            (!entry && !(dx*dx+dy*dy>4.0))) goto cancel;
    }
    /* Land idle animates, so compare physical position and floor contact
       rather than the clip frame. Never wait beyond the release step. */
    int ready=oso_handoff_step(&s->floor,lease,entry,grounded,xyz);
    if (!entry) *s=(OsoIdleArrival){0};
    return ready;
cancel:
    *s=(OsoIdleArrival){0};
    return 0;
}

#if defined(_WIN32) && defined(_MSC_VER)
/* Same counter and epoch as net.server.audit_ns. A stopped writer cannot
   release its own mailbox. A first read after a stall can have frame age 0. */
static inline uint64_t oso_mailbox_ns(void)
{
    LARGE_INTEGER now,hz;
    if (!QueryPerformanceFrequency(&hz) || !QueryPerformanceCounter(&now)) return 0;
    return now.QuadPart/hz.QuadPart*1000000000ull +
           now.QuadPart%hz.QuadPart*1000000000ull/hz.QuadPart;
}
#endif

typedef struct {
    unsigned long fields[4];
    uint64_t receipt;
} OsoMailboxRecord;

static inline int oso_mailbox_read(FILE *file, OsoMailboxRecord *record)
{
    unsigned long *fields=record->fields;
    int c;
    *record=(OsoMailboxRecord){0};
    if (!file) return 0;
    /* Read the entire atomic record before updating the current sample.
       A legacy writer supplies two numbers, a subscribed seat adds its
       connection generation. A negotiated camera axis is the fourth
       field of the same sample, never an independently aged input. */
    for (unsigned i=0;i<4;i++) {
        unsigned digits = 0;
        unsigned long limit = i==1 ? OSO_BUTTONS : i==3 ? 65536u : UINT32_MAX;
        while ((c = fgetc(file)) >= '0' && c <= '9') {
            unsigned d = (unsigned)(c-'0');
            if (++digits > 10 || fields[i] > (limit-d)/10u) return 0;
            fields[i] = fields[i]*10u + d;
        }
        if (!digits || (!i && c!=' ')) return 0;
        if (i==2 && (!fields[2] || !fields[0] || fields[0]>0x7ffffffful)) return 0;
        if (i==3 && !fields[3]) return 0;
        if (i>=1 && c!=' ') break;
    }
    if (!fields[0] && fields[1]) return 0;
#if defined(_WIN32) && defined(_MSC_VER)
    if (c=='@' && fields[2]) {
        uint64_t received=0, now;
        unsigned digits=0;
        while ((c=fgetc(file))>='0' && c<='9') {
            unsigned d=(unsigned)(c-'0');
            if (++digits>20 || received>(UINT64_MAX-d)/10u) return 0;
            received=received*10u+d;
        }
        now=oso_mailbox_ns();
        if (!received || received>now) return 0;
        record->receipt=received;
    }
#endif
    if (c == '\r') c = fgetc(file);
    if (c == '\n') c = fgetc(file);
    return c==EOF && !ferror(file);
}

/* The EOF probe and fclose can both block. Check the original receipt
   after the last file operation, before stamping POLL under the fence.
   Keep identity and frame age for TIMEOUT, including neutral commands. */
static inline unsigned oso_mailbox_finish(OsoInputAge *a, const OsoMailboxRecord *record)
{
    unsigned long seq, generation;
    a->sampled = a->valid = a->raw = a->heading = 0;
    if (a->age < 15) ++a->age;
    if (!record) return 0;
    seq=record->fields[0];
    generation=record->fields[2];
    a->valid = 1;
    a->raw = (unsigned)record->fields[1];
    if (!a->seen || seq != a->seq || generation != a->generation) {
        a->generation = generation;
        a->seq = seq;
        a->age = 0;
        a->seen = 1;
    }
#if defined(_WIN32) && defined(_MSC_VER)
    if (record->receipt) {
        uint64_t now=oso_mailbox_ns();
        if (now<record->receipt || now-record->receipt>=350000000ull) return 0;
    }
#endif
    a->sampled = a->age < 15 && generation;
    if (a->sampled) a->heading=(unsigned)record->fields[3];
    return a->age < 15 ? a->raw : 0;
}

static inline unsigned oso_mailbox_keys(OsoInputAge *a, FILE *file)
{
    OsoMailboxRecord record;
    return oso_mailbox_finish(a,oso_mailbox_read(file,&record) ? &record : NULL);
}

static inline const char *oso_sample_status(const OsoInputAge *a)
{
    if (!a->seq) return "RELEASE";
    if (a->generation && !a->sampled && a->age<15) return "TIMEOUT";
    return a->age >= 15 ? "EXPIRED" : "OK";
}

static inline const char *oso_read_status(FILE *file)
{
    if (!file) return "OPEN";
    return ferror(file) ? "IO" : "INVALID";
}

static inline const char *oso_input_status(const OsoInputAge *a, FILE *file)
{
    return file && a->valid ? oso_sample_status(a) : oso_read_status(file);
}

#ifdef RAYMAN2_REGRESS
void oso_audit_input(unsigned seat, const OsoInputAge *a, const char *status, int error);
#if defined(_WIN32) && defined(_MSC_VER)
/* Never block the simulation indefinitely, even when a relay is suspended
   inside a Windows rename while holding the audit byte. Return 1 for an
   immediate lock, 2 after waiting, 0 on failure. */
static inline int oso_input_lock(HANDLE lock, unsigned offset, unsigned budget_ms)
{
    OVERLAPPED at={0};
    LARGE_INTEGER start,now,hz;
    at.Offset=offset;
    for (unsigned n=0;;++n) {
        if (LockFileEx(lock,LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&at)) return n ? 2 : 1;
        if (GetLastError()!=ERROR_LOCK_VIOLATION || n>=budget_ms) return 0;
        if (!n) {
            if (!QueryPerformanceFrequency(&hz) || !QueryPerformanceCounter(&start)) return 0;
        } else if (!QueryPerformanceCounter(&now) ||
                   now.QuadPart-start.QuadPart>=hz.QuadPart*budget_ms/1000) return 0;
        Sleep(1);
    }
}

/* In audit mode only, order the snapshot and POLL stamp against rename
   and COMMIT on bytes 1..4. Never hold this lock during the handoff. */
static inline HANDLE oso_input_fence(unsigned seat, OsoInputAge *a)
{
    static int checked, auditing;
    static HANDLE lock=INVALID_HANDLE_VALUE;
    if (!checked) {
        const char *audit=getenv("OSO_INPUT_AUDIT"), *dir=getenv("OSO_DIR");
        char path[4096];
        checked=1;
        auditing=audit && *audit;
        if (dir && *dir && strlen(dir)+sizeof "/input.sync"<=sizeof path) {
            sprintf(path,"%s/input.sync",dir);
            lock=CreateFileA(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                             NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
            if (lock!=INVALID_HANDLE_VALUE) {
                DWORD written;
                if (SetFilePointer(lock,16,NULL,FILE_BEGIN)==16)
                    WriteFile(lock,"QPC1",4,&written,NULL);
            } else {
                lock=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                                 NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
            }
        }
    }
    if (lock!=INVALID_HANDLE_VALUE) {
        /* A release can be read several times before a fresh RECV reserves
           byte 5..8. Carry only the unused probe across valid 0 0 reads.
           A stuck writer spends the wait once; always read the real file. */
        if ((a->generation && a->seq) || (a->probe_release && a->valid && !a->seq)) {
            int acquired=oso_input_lock(lock,seat+4,8);
            a->probe_release=acquired==1;
            if (acquired) UnlockFile(lock,seat+4,0,1,0);
        } else a->probe_release=0;
        if (!auditing) return INVALID_HANDLE_VALUE;
        if (!oso_input_lock(lock,seat,50)) return NULL;
    }
    return lock;
}
#endif
#endif

typedef FILE *(*OsoInputOpen)(const char *name, const char *mode);

/* A Windows replacement may outlast the first immediate reopen. Only
   after two sharing violations, yield once before the final fresh open.
   Parse and age once; an unreadable mailbox still supplies no sample. */
static inline unsigned oso_poll_receipted(uint64_t *receipt, unsigned seat, OsoInputAge *a,
                                      OsoInputOpen open_record, const char *name)
{
#if defined(RAYMAN2_REGRESS) && defined(_WIN32) && defined(_MSC_VER)
    HANDLE fence=oso_input_fence(seat,a);
    if (!fence) {
        oso_mailbox_keys(a,NULL);
        oso_audit_input(seat,a,"FENCE",ETIMEDOUT);
        return 0;
    }
#endif
    FILE *file = open_record(name, "rb");
    int recovered = 0;
#if defined(_WIN32) && defined(_MSC_VER)
    for (unsigned retry=0; retry<2 && !file && errno==EACCES; ++retry) {
        unsigned long code;
        if (_get_doserrno(&code) || code!=ERROR_SHARING_VIOLATION) break;
        if (retry) Sleep(1);
        file = open_record(name, "rb");
        if (file) recovered = EACCES;
    }
#endif
    OsoMailboxRecord record;
    int valid=oso_mailbox_read(file,&record);
#ifdef RAYMAN2_REGRESS
    int error = valid || (file && !ferror(file)) ? recovered : errno;
    const char *status = valid ? NULL : oso_read_status(file);
#else
    (void)seat;
    (void)recovered;
#endif
    if (file && fclose(file)) {
        valid=0;
#ifdef RAYMAN2_REGRESS
        status="IO";
        error=errno;
#endif
    }
    unsigned mask=oso_mailbox_finish(a,valid ? &record : NULL);
    if (receipt && valid) *receipt=record.receipt;
#ifdef RAYMAN2_REGRESS
    if (!status) status=oso_sample_status(a);
    oso_audit_input(seat, a, status, error);
#if defined(_WIN32) && defined(_MSC_VER)
    if (fence!=INVALID_HANDLE_VALUE) UnlockFile(fence,seat,0,1,0);
#endif
#endif
    return mask;
}

static inline unsigned oso_poll_input(unsigned seat, OsoInputAge *a,
                                      OsoInputOpen open_record, const char *name)
{
    return oso_poll_receipted(NULL,seat,a,open_record,name);
}

static inline unsigned oso_actor_limit(const char *players)
{
    if (players && !strcmp(players, "4")) return 15;
    if (players && !strcmp(players, "3")) return 7;
    return 3;
}

/* Active seats and their stable owner IDs come from the same relay poll.
   Inactive IDs denote reserved seats. Never apply a partial record. */
static inline int oso_read_presence(FILE *file, unsigned limit, unsigned *ready, unsigned long owners[4])
{
    unsigned mask, i, j;
    unsigned long ids[4];
    char extra;
    if (!file || fscanf(file,"%u %lu %lu %lu %lu %c",&mask,&ids[0],&ids[1],
                         &ids[2],&ids[3],&extra)!=5 || (mask & ~limit)) return 0;
    for (i=0;i<4;i++) {
        if ((mask & (1u<<i)) && !ids[i]) return 0;
        if (ids[i] && !(limit & (1u<<i))) return 0;
        for (j=0;j<i;j++) if (ids[i] && ids[i]==ids[j]) return 0;
    }
    memcpy(owners,ids,sizeof ids);
    *ready=mask;
    return 1;
}

static inline unsigned oso_host_mask(FILE *file, unsigned limit)
{
    unsigned mask;
    char extra;
    /* Existing two-player offline launchers have no roster writer. */
    if (!file) return limit == 3 ? 3 : 1;
    if (fscanf(file, "%u %c", &mask, &extra) != 1 || (mask & ~limit))
        return 1;
    return mask | 1u;
}

static inline unsigned oso_extra_seat(const OsoSeats *s, const void *actor)
{
    if (!s || !actor || actor == s->hero) return 0;
    for (unsigned i = 0; i < 4; ++i)
        if (s->slot[i].actor == actor) return i + 1;
    return 0;
}

/* The legacy bitmask protocol has no lease field. Increment on each
   observed join, including a rejoin of a seat that was empty last tick. */
static inline void oso_actor_frame(OsoSeatFrame *f, const OsoSeats *s,
    unsigned occupied, unsigned dead, uint64_t *serial)
{
    *f = (OsoSeatFrame){0};
    f->session = s->session;
    f->revision = s->revision;
    f->tick = s->tick + 1;
    f->occupied = f->ready = occupied & 15u;
    f->dead = dead & f->occupied;
    for (unsigned i = 0; i < 4; ++i) {
        if (!(f->occupied & (1u << i))) continue;
        f->lease[i] = i + 1 == s->local ? s->localLease :
                      s->slot[i].lease ? s->slot[i].lease : ++*serial;
    }
}
#endif
