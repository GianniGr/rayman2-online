/* Included in regress.c after its environment and keyboard helpers. */
#ifndef OSO_H
#define OSO_H
#ifdef RAYMAN2_REGRESS
void oso_world(double x, double y, double z);

#ifdef OSO_IMPLEMENTATION
#include "oso_actor_io.h"
static FILE *oso_open(const char *suffix, const char *mode)
{
    char path[4096];
    if (!fn_bEnv("OSO_DIR", path, sizeof(path)) ||
        strlen(path) + strlen(suffix) >= sizeof(path))
        return NULL;
    strcat(path, suffix);
    if (!strcmp(mode,"rb") && (!strcmp(suffix,"/input1.txt") ||
        !strcmp(suffix,"/skip.txt") || !strcmp(suffix,"/ski-vote.txt") || !strcmp(suffix,"/water-ack.txt")))
        return oso_read_snapshot(path);
    return fopen(path, mode);
}

/* Seat one uses the native keyboard. Additional actors borrow pad contexts. */
#include "oso_net.h"
#include "oso_controls.h"
extern void oso_take_clone_sample(int seat, unsigned long *generation, unsigned long *seq);
static OsoInputAge oso_primary_input;
extern unsigned oso_actor_keys(int seat);
extern unsigned oso_actor_yaw(int seat);
extern unsigned oso_actor_wire_anim(int seat);
extern unsigned long oso_owner_id(unsigned index);
static unsigned oso_primary_held;
const OsoInputAge *oso_primary_axis(void)
{
    return &oso_primary_input;
}
extern int oso_dead_mask(void);
extern int oso_life_wiped(void);
extern int oso_encounter_waiting(void);
extern unsigned oso_lum_contacts(void);
extern unsigned oso_cage_contacts(void);
extern int oso_yellow_count(void);
extern unsigned oso_seconds_left(void);
extern unsigned oso_seat_seconds(int slot);
extern int oso_player2(double *x, double *y, double *z);
extern void *oso_player_actor(int seat);
extern void oso_health_limits(FILE *out, unsigned long tick);
extern void oso_entities(FILE *out, unsigned long tick);

/* A single buffer for keyboard and clone polls, in actual read order.
   FRAME closes the group using the published global tick, including wipes. */
static FILE *oso_input_trace;
static int oso_input_checked;
static unsigned long long oso_input_ns(void)
{
#ifdef WIN32
    LARGE_INTEGER t;
    static LARGE_INTEGER hz;
    if (!hz.QuadPart && !QueryPerformanceFrequency(&hz)) return 0;
    if (!QueryPerformanceCounter(&t)) return 0;
    return (t.QuadPart/hz.QuadPart)*1000000000ull +
           (t.QuadPart%hz.QuadPart)*1000000000ull/hz.QuadPart;
#else
    return 0;
#endif
}

/* A new map can publish its first tick before any seat polls. */
static void oso_init_input_audit(void)
{
    if (!oso_input_checked) {
        const char *dir=getenv("OSO_INPUT_AUDIT");
        char path[4096];
        oso_input_checked=1;
        if (dir && *dir && strlen(dir)+sizeof "/native.input.log"<=sizeof path) {
            sprintf(path,"%s/native.input.log",dir);
            oso_input_trace=fopen(path,"ab");
        }
    }
}

void oso_audit_input(unsigned seat, const OsoInputAge *a, const char *status, int error)
{
    oso_init_input_audit();
    if (oso_input_trace)
        fprintf(oso_input_trace,"POLL %llu %u %lu %lu %u %u %s %d\n",
                oso_input_ns(),seat,a->valid ? a->seq : 0ul,a->valid ? a->generation : 0ul,
                a->raw,a->age,status,error);
}

/* Private to the keyboard TU. Do not republish, refresh age, or lend the
 * evidence to another seat. Preserve the observed high water even on a
 * timeout, release, suppression, or a failed seat transaction. */
static struct {
    unsigned long generation, seq, frame;
    uint64_t receipt;
    unsigned heading, reads;
} oso_razor_key;

static void oso_razor_polled(unsigned previous_sampled, uint64_t receipt)
{
    const OsoInputAge *a=&oso_primary_input;
    unsigned chain=oso_razor_key.reads;
    oso_razor_key.reads=0;
    if (!a->valid || !a->seen || !a->generation || !a->seq) return;
    if (a->generation>oso_razor_key.generation ||
        (a->generation==oso_razor_key.generation && a->seq>oso_razor_key.seq)) {
        oso_razor_key.generation=a->generation;
        oso_razor_key.seq=a->seq;
        if (a->age || a->raw || !a->sampled || !receipt) return;
        oso_razor_key.frame=gs_ulFrame;
        oso_razor_key.receipt=receipt;
        oso_razor_key.heading=a->heading;
        oso_razor_key.reads=1;
    } else if (chain && previous_sampled && a->sampled && !a->raw && a->age==1 &&
               oso_razor_key.frame==gs_ulFrame && oso_razor_key.seq==a->seq &&
               oso_razor_key.generation==a->generation && oso_razor_key.heading==a->heading &&
               oso_razor_key.receipt==receipt) {
        oso_razor_key.reads=2;
    }
}

/* Consume even on a rejected apply. The last mailbox read and the end
 * of the seat batch can straddle the relay's silence deadline. */
int oso_take_razor_repeat(const OsoInputAge *a)
{
    unsigned reads=oso_razor_key.reads;
    oso_razor_key.reads=0;
    if (reads!=2 || a!=&oso_primary_input || gs_ulFrame-oso_razor_key.frame!=1ul ||
        !a->sampled || !a->valid || !a->seen || a->raw || a->age!=1 ||
        a->generation!=oso_razor_key.generation || a->seq!=oso_razor_key.seq ||
        a->heading!=oso_razor_key.heading) return 0;
#if defined(_WIN32) && defined(_MSC_VER)
    uint64_t now=oso_mailbox_ns();
    return now>=oso_razor_key.receipt && now-oso_razor_key.receipt<350000000ull;
#else
    return 0; /* no native receipt clock */
#endif
}

static void oso_keyboard(unsigned char *keys)
{
    static unsigned long changed;
    unsigned long mask;
    int i;
    oso_primary_held=0;
    /* Keyboard polling can occur more than once per simulation frame.
       Preserve P1's original timeout in engine frames. */
    unsigned long elapsed=gs_ulFrame-changed;
    oso_primary_input.age=elapsed ? (elapsed>15 ? 15u : (unsigned)elapsed-1) : 0;
    unsigned previous_sampled=oso_primary_input.sampled;
    uint64_t receipt=0;
    mask = oso_poll_receipted(&receipt,1,&oso_primary_input,oso_open,"/input1.txt");
    oso_razor_polled(previous_sampled,receipt);
    if (!oso_primary_input.age) changed=gs_ulFrame;
    if (!oso_primary_input.seq || (oso_dead_mask() & 1) || oso_scene_active()) {
        oso_primary_input.sampled = 0;
        return;
    }
    oso_primary_held=(unsigned)mask;
    for (i = 0; i < 15; ++i)
        if (mask & (1ul << i)) keys[oso_control_scans[i]] = INO_C_ucKeyDown;
}

#include "oso_driver_binding.h"

/* Read on the simulation thread. Native actor leases and socket generations
 * are independent: a reserved actor can resume on a different socket. */
static void oso_publish_air(FILE *out,unsigned long tick)
{
    extern int oso_air_read(unsigned,unsigned long,uint64_t,float *,float *);
    extern uint64_t oso_actor_generation(int);
    extern unsigned oso_active_roster(void);
    extern FILE *oso_open_driver_snapshot(void);
    unsigned long owners[4],connections[4];
    unsigned active=oso_active_roster(),visible=0,air[4]={0};
    FILE *f;
    for (unsigned i=0;i<4;i++) {
        float points,limit;
        uint64_t lease=oso_actor_generation(i+1);
        owners[i]=oso_owner_id(i);
        /* PC Fix #5 sets a 300-point tank. Only publish depleted tanks;
         * floor once here, preserving zero and the native <50 warning. */
        if ((active & (1u<<i)) && owners[i] && lease &&
            oso_air_read(i+1,owners[i],lease,&points,&limit) &&
            limit==300.f && points>=0.f && points<limit) {
            air[i]=(unsigned)points;
            visible|=1u<<i;
        }
    }
    if (!visible || !(f=oso_open_driver_snapshot())) return;
    int bound=oso_driver_binding(f,active,owners,connections);
    if (fclose(f) || !bound) return;
    fprintf(out,"AIRDATA %lu",tick);
    for (unsigned i=0;i<4;i++) {
        if (visible & (1u<<i))
            fprintf(out," %lu %lu %u 300",owners[i],connections[i],air[i]);
        else fputs(" 0 0 0 0",out);
    }
    fputc('\n',out);
}

void oso_world(double x, double y, double z)
{
    static unsigned long tick;
    static FILE *out;
    static int initialized, bounded, marked;
    if (!REGRESS_fn_bActive()) return;
    if (getenv("OSO_CAMPAIGN") && getenv("OSO_EXPECT_MAP") &&
        _stricmp(getenv("OSO_EXPECT_MAP"),g_stEngineStructure.szLevelName)) return;
    if (!initialized) {
        const char *base = getenv("OSO_TICK_BASE");
        const char *mode = getenv("OSO_BOUNDED_WORLD");
        if (base) tick = strtoul(base,NULL,10);
        bounded = mode && !strcmp(mode,"1");
        initialized = 1;
    }
    if (bounded) {
        if (out && tick % 64ul == 0) {
            if (fclose(out)) exit(EXIT_FAILURE);
            out = NULL;
        }
        if (!out) {
            char suffix[64];
            unsigned long segment = tick / 64ul;
            int ready = oso_world_slot_ready(segment);
            if (!ready) { gs_lFrames = 0; return; }
            if (ready < 0) exit(EXIT_FAILURE);
            snprintf(suffix,sizeof suffix,"/world-ring/%lu.txt",segment);
            /* A wipe or map load can restart inside an unfinished segment. */
            out = oso_open(suffix, "ab");
            if (!out) exit(EXIT_FAILURE);
            if (!marked) {
                FILE *marker = oso_open("/world.txt","rb");
                if (!marker) {
                    marker = oso_open("/world.txt","wb");
                    if (!marker || fputs("RING\n",marker)<0) exit(EXIT_FAILURE);
                }
                if (fclose(marker)) exit(EXIT_FAILURE);
                marked = 1;
            }
        }
    } else if (!out) {
        out = oso_open("/world.txt", "ab");
    }
    if (!out) return;
    {
        double a=0, b=0, c=0;
        int present = oso_player2(&a,&b,&c);
        int dead = oso_dead_mask();
        static unsigned wiped;
        /* In a roster-driven session the map can be ready without P2.
         * Never block slots 1/3/4 when slot 2 disconnects. Use a harmless
         * placeholder in legacy STATE, roster and WORLD govern presence. */
        if (!present && getenv("OSO_PLAYERS") && !oso_player_actor(2) &&
            (oso_player_actor(1) || oso_player_actor(3) || oso_player_actor(4))) {
            a=x; b=y; c=z;
            present=1;
        }
        ++tick;
        oso_init_input_audit();
        if (oso_input_trace) {
            fprintf(oso_input_trace,"FRAME %llu %lu\n",oso_input_ns(),tick);
            if (!(tick & 63ul)) fflush(oso_input_trace);
        }
        if (getenv("OSO_MAP_LOG")) {
            static char current[sizeof g_stEngineStructure.szLevelName];
            const char *map = g_stEngineStructure.szLevelName;
            if (strncmp(current,map,sizeof current)) {
                FILE *log=oso_open("/maps.txt","a");
                if (log) { fprintf(log,"%lu %s\n",tick,map); fclose(log); }
                memcpy(current,map,sizeof current);
            }
        }
        /* The relay selects a single clock for each recipient's HUD. */
        if (getenv("OSO_PLAYERS") && atoi(getenv("OSO_PLAYERS")) > 2)
            fprintf(out, "LIFE %lu %d %u %u %u %u\n",tick,dead,
                    oso_seat_seconds(1),oso_seat_seconds(2),oso_seat_seconds(3),oso_seat_seconds(4));
        else
            fprintf(out, "LIFE %lu %d %u\n",tick,dead,oso_seconds_left());
        fprintf(out, "CREDIT %lu %u %u %d\n",tick,oso_lum_contacts(),oso_cage_contacts(),oso_yellow_count());
        oso_health_limits(out,tick);
        if (getenv("OSO_PLAYERS")) {
            int i;
            extern void oso_publish_flags(FILE *,unsigned long);
            extern void oso_publish_cells(FILE *,unsigned long);
            extern void oso_publish_vehicle(FILE *,unsigned long);
            oso_publish_flags(out,tick);
            oso_publish_cells(out,tick);
            oso_publish_vehicle(out,tick);
            /* Attach only actors present in this simulation step. Old test
             * harnesses without a supervisor provide no ownership records. */
            if (oso_owner_id(0) || oso_owner_id(1) || oso_owner_id(2) || oso_owner_id(3)) {
                fprintf(out,"OWNERS %lu",tick);
                for (i=0;i<4;++i)
                    fprintf(out," %lu",oso_player_actor(i+1) ? oso_owner_id((unsigned)i) : 0ul);
                fputc('\n',out);
                {
                    extern void oso_publish_movie(FILE *,unsigned long,unsigned long);
                    oso_publish_movie(out,tick,oso_scene_id());
                }
                oso_publish_air(out,tick);
            }
            fprintf(out,"HEADING %lu 1\n",tick);
            fprintf(out,"SAMPLES %lu",tick);
            for (i=1;i<=4;++i) {
                unsigned long generation=0, seq=0;
                if (i==1 && oso_primary_input.sampled) {
                    generation=oso_primary_input.generation;
                    seq=oso_primary_input.seq;
                } else if (i>1) oso_take_clone_sample(i,&generation,&seq);
                if (!oso_player_actor(i) || (dead & (1u<<(i-1))) || oso_scene_active())
                    generation=seq=0;
                oso_temple_fight_sample(tick,i,generation,seq);
                fprintf(out," %lu %lu",generation,seq);
            }
            oso_primary_input.sampled=0;
            fputc('\n',out);
            fprintf(out,"KEYS %lu",tick);
            for (i=1;i<=4;++i) {
                unsigned held=i==1 ? oso_primary_held : oso_actor_keys(i);
                if (!oso_player_actor(i) || (dead & (1u<<(i-1))) || oso_scene_active()) held=0;
                fprintf(out," %u",held & 32767u);
            }
            for (i=1;i<=4;++i) fprintf(out," %u",oso_actor_yaw(i));
            for (i=1;i<=4;++i) fprintf(out," %u",oso_actor_wire_anim(i));
            fputc('\n',out);
        }
        if (!oso_life_wiped()) wiped=0;
        else if (getenv("OSO_RESTART") && ++wiped == 90) {
            FILE *signal = oso_open("/wipe.txt","wt");
            if (signal) { fprintf(signal,"%lu\n",tick); fclose(signal); gs_lFrames = 0; }
        }
        fprintf(out,"EGATE %lu %d\n",tick,oso_encounter_waiting());
        fprintf(out, "STATE %lu %.9g %.9g %.9g %d %.9g %.9g %.9g\n", tick, x, y, z, present, a, b, c);
        oso_entities(out, tick);
    }
    fflush(out);
    oso_pace();
    if (bounded && ferror(out)) exit(EXIT_FAILURE);
}
#endif
#endif
#endif
