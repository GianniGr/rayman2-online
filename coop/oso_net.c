/* Single-threaded WinSock client. All calls are made from the game loop.
 * The server grants the seat. The client can only submit input. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "oso_net.h"
#include "oso_join_notice.h"
#include "oso_extra.h"
#include "oso_vehicle.h"
#include "oso_motion.h"
#include "oso_remote.h"
#include "oso_platform.h"
#include "oso_retry.h"
#include "oso_world_ref.h"
#include "oso_level.h"
#include "oso_flags.h"
static OsoRetry retry;
static uint32_t guest_leases[4];
static int roster_seen;
static char ticket[65];
/* Public build and level fingerprints are independent of the private
 * reconnect proof. Keep the requested package across fresh TCP attempts. */
static char package_code[38];
static int package_ack;
static int waiting_token, greeting_bytes;
static unsigned long completed_tick;
static DWORD completed_since;
static unsigned long saved_tick;
static DWORD saved_since;
int oso_just_saved(void)
{
    return saved_tick && GetTickCount()-saved_since < 2700u;
}
int oso_completed(void)
{
    return completed_tick && GetTickCount()-completed_since<5500u;
}
static char last_ip[16];
static unsigned short last_port;
int oso_reconnecting(void) { return retry.slot != 0; }
const char *oso_recovery_notice(void)
{
    static char text[32];
    if (!retry.slot) return "";
    if (retry.confirmed) return "SEAT RESTORED - WAITING";
    snprintf(text,sizeof text,"RECONNECTING P%u - %uS",retry.slot,oso_retry_seconds(&retry,GetTickCount()));
    return text;
}
static OsoInputReceipts receipts;
static OsoMotion motion, next_motion;
static OsoRemoteTrail remote_trails[4];
uint32_t oso_remote_time(void)
{
    static LARGE_INTEGER frequency;
    LARGE_INTEGER now;
    if ((!frequency.QuadPart && !QueryPerformanceFrequency(&frequency)) ||
        !QueryPerformanceCounter(&now)) return (uint32_t)GetTickCount()*60u;
    return (uint32_t)((now.QuadPart/frequency.QuadPart)*60000 +
                      (now.QuadPart%frequency.QuadPart)*60000/frequency.QuadPart);
}
static OsoSample next_sample;
static unsigned long sampled_seq;
static FILE *prediction_log;
static OsoInputTrace prediction;
static FILE *history_log;
static FILE *correction_log;
static FILE *preview_log;
static int preview_enabled;
static OsoPreview preview;
static unsigned long preview_tick;
/* Separate from speculative carry: an exact placement, then up to six
   delivered segments OR a one-step display debit. Never both. */
typedef struct {
    const void *actor;
    uint64_t generation;
    unsigned long epoch,tick,step,seq;
    DWORD at;
    unsigned mask,count,shown;
    float base[3],last[3],first_x,first_y,x,y;
} OsoGroundBurst;
static OsoGroundBurst burst;
/* Separate from prediction. Retain the last confirmed host segment only,
   never import its displacement or receipt into the speculative path. */
typedef struct {
    const void *actor;
    uint64_t generation;
    unsigned long epoch,tick,step;
    DWORD at;
    OsoSentInput ack;
    unsigned count,empty;
    DWORD received;
    unsigned long placed_seq;
    unsigned settling;
    float delay;
    float base[3],last[3],segment[3],fraction;
} OsoFallTrail;
static OsoFallTrail trail;
void oso_preview_cancel(void)
{
    trail=(OsoFallTrail){0};
    burst=(OsoGroundBurst){0};
    preview_tick=0;
    preview=(OsoPreview){0};
}
static int track_inputs;
static OsoInputHistory history;
static FILE *edge_log;
static unsigned edge_previous;
static OsoJumpPace jump_pace;
unsigned long oso_sampled_input(void) { return oso_snapshot_tick() ? sampled_seq : 0; }
static unsigned long motion_epoch=1;
static int audience_epoch;
/* A motion reset alone is not evidence that the audience changed. */
int oso_ski_audience_epoch(void) { return audience_epoch; }
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
static int guide_negotiated;
static uint32_t guide_reject_tick;
void oso_guide_invalidate(void);
#define OSO_GUIDE_REQUEST "GUIDE1\n"
#else
#define OSO_GUIDE_REQUEST ""
#endif
#if defined(OSO_CONTACT_GUEST) || defined(OSO_FIRE_GUEST)
#define OSO_FIRE_RECEIVER
static int fire_request_due;
#ifdef OSO_CONTACT_GUEST
static int drop_request; /* 0 disabled, 1 queued, 2 written; no relay ACK */
static void drop_clear(void);
#endif
static void fire_clear(void);
static void lesson_clear(int);
#endif
#ifdef OSO_CONTACT_GUEST
static void pend_clear(void);
static void pend_visit(unsigned long visit,unsigned long first);
static int pend_request;
#endif
#ifdef OSO_CONTACT_GUEST
/* Only announce_roster's GENERATIONS -> ROSTER pair can identify a
 * membership-only edge. All ordinary motion resets are hard boundaries. */
static unsigned oso_peer_next,oso_peer_prior,water_reused;
unsigned oso_water_reused(void) { return water_reused; }
static unsigned long oso_peer_from;
static unsigned oso_peer_mask(void)
{
    unsigned mask=0;
    for (unsigned i=0;i<4;i++) if (guest_leases[i]) mask|=1u<<i;
    return mask;
}
#endif
static void oso_motion_discard(int remote)
{
#ifdef OSO_CONTACT_GUEST
    water_reused=oso_peer_from=oso_peer_next=oso_peer_prior=0;
#endif
    (void)remote;
    audience_epoch=0;
    memset(remote_trails,0,sizeof remote_trails);
    edge_previous=0;
    receipts=(OsoInputReceipts){0};
    oso_jump_invalidate(&jump_pace);
    oso_history_reset(&history);
    oso_preview_cancel();
    sampled_seq=0;
    next_sample=(OsoSample){0};
    memset(&motion,0,sizeof motion);
    memset(&next_motion,0,sizeof next_motion);
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    guide_reject_tick=0;
    oso_guide_invalidate();
#endif
#ifdef OSO_FIRE_RECEIVER
    lesson_clear(!remote);
    fire_clear();
#ifdef OSO_CONTACT_GUEST
    drop_clear();
#endif
#endif
#ifdef OSO_CONTACT_GUEST
    pend_clear();
#endif
#ifdef OSO_CONTACT_GUEST
    { extern int oso_m7_wire(int); oso_m7_wire(-1); }
#endif
    if (!++motion_epoch) ++motion_epoch;
}
static void oso_motion_reset(void) { oso_motion_discard(0); }
static OsoExtra current_extra, pending_extra;

static SOCKET sock = INVALID_SOCKET;
static const char *status = "Disconnected";
static int started, connecting, seat, paired, first_pair;
static DWORD since, last_packet, last_world, sent, last_control;
static DWORD last_good, blocked_at;
static int awaiting_control, blocked_write, device_neutral;
static int input_bytes;
static enum { OSO_UNSENT, OSO_PARTIAL, OSO_RETIRED } input_write;
static DWORD input_captured;
static unsigned control, roster;
OsoLobbyStatus oso_lobby_status;
static const char *lobby_command;
static DWORD lobby_seen;

void oso_lobby_confirm(void)
{
    if (!seat || !oso_lobby_status.capacity || lobby_command) return;
    if (oso_lobby_status.can_start && oso_lobby_status.owner==(unsigned)seat)
        lobby_command="LOBBY START\n";
    else lobby_command=(oso_lobby_status.ready & (1u<<(seat-1))) ?
                      "LOBBY WAIT\n" : "LOBBY READY\n";
}
static unsigned control_heading;
static int heading_supported;
static unsigned active_mask, next_active;
static unsigned long active_tick;
static int active_supported, party_paused, timed_input;
int oso_party_paused(void) { return seat && paired && party_paused; }
static unsigned long seq, tick, world_tick;
static float pos[2][3], next_pos[2][3];
static unsigned long incoming;
static int next_paired;
static char level[16] = "Morb_00";
static char level_request[28] = "Morb_00";
static unsigned long level_start;
static int level_change, has_entry;
static unsigned char entry_ids[3];
const char *oso_level(void) { return level; }
const char *oso_level_request(void) { return level_request; }
int oso_level_changed(void) {
    if (!paired || !level_change) return 0;
    level_change = 0;
    return 1;
}
int oso_entry(unsigned char *previous, unsigned char *exit_id, unsigned char *counter) {
    if (!has_entry) return 0;
    *previous=entry_ids[0]; *exit_id=entry_ids[1]; *counter=entry_ids[2];
    return 1;
}
static unsigned long life_tick, hp_tick;
static unsigned long scene_tick, next_scene;
static unsigned long vote_tick, vote_token;
static unsigned long poll_token;
static unsigned poll_members, poll_votes;
/* Display only. The decision and its input edge retain their native lifetime. */
static unsigned long vote_activity,feedback_tick;
unsigned long oso_vote_activity(void) { return vote_activity; }

int oso_scene_votes(unsigned *eligible,unsigned *accepted)
{
    if (!seat || !paired || !eligible || !accepted || !poll_token ||
        poll_token!=oso_scene_id() || !(poll_members & (1u<<(seat-1))) ||
        (poll_members & ~roster)) return 0;
    *eligible=poll_members;
    *accepted=poll_votes;
    return 1;
}
static volatile LONG focus_flags;
static OsoInputFocus input_focus;
static int scripted_guest;
static unsigned long jano_tick,jano_start,jano_token,jano_last;
static DWORD jano_sent;
static unsigned jano_mask,jano_blocked,jano_previous;

/* WndProc can run on another thread. Never touch the socket, engine or
   input buffers from there. Keep a loss latched until the game polls it. */
void oso_input_focus(int active)
{
#ifdef OSO_WGL_GAMEPAD
    extern void oso_pad_blur(void);
    if (!active) oso_pad_blur();
#endif
    if (active) InterlockedAnd(&focus_flags,~OSO_BACKGROUND);
    else InterlockedExchange(&focus_flags,OSO_BACKGROUND | OSO_FOCUS_LOST);
}

static void refresh_input_focus(void)
{
    LONG flags = InterlockedAnd(&focus_flags,~OSO_FOCUS_LOST);
    if (oso_focus_notice(&input_focus,scripted_guest ? 0 : flags)) {
        memset(remote_trails,0,sizeof remote_trails);
        control=0;
        vote_tick=vote_token=0;
        oso_jump_invalidate(&jump_pace);
        oso_history_reset(&history);
        oso_preview_cancel();
        /* Finish a partially written line before the neutral heartbeat. */
        jano_tick=0; jano_blocked=1;
        sent=GetTickCount()-50u;
    }
}

/* SCENE may arrive one socket read before its WORLD. An Enter edge
 * belongs to the last complete pair while the same scene continues.
 * Never vote for a pending page or on a missing scene companion. */
static int oso_vote_frame(void)
{
    extern int oso_scene_current(unsigned long);
    return world_tick && oso_scene_current(world_tick) && oso_scene_active() &&
           next_scene==oso_scene_id() && !oso_link_stalled() && !oso_encounter_held();
}

void oso_vote_scene_skip(void)
{
    /* A spectator still has a vote. Ignore input captured in local menus. */
    if (seat && paired && !input_focus.background && !retry.slot && !party_paused && !oso_local_menu_open() &&
        oso_vote_frame()) {
        ++vote_activity;
        vote_tick=world_tick;
        vote_token=oso_scene_id();
    }
}
static unsigned long gate_tick;
static int gate_held, next_gate, roster_pending;
int oso_encounter_held(void) { return seat && paired && gate_held; }
static int hp[2], max_hp[2], next_max_hp[2];
int oso_health(int slot, int *maximum)
{
    if (!maximum || !seat || !paired || !tick || slot<1 || slot>4 || !(oso_roster() & (1u<<(slot-1)))) return -1;
    if (slot>2) {
        if (!(current_extra.mask & (1u<<(slot-1)))) return -1;
        *maximum=current_extra.maximum[slot-3];
        return *maximum>0 ? current_extra.hp[slot-3] : -1;
    }
    *maximum=max_hp[slot-1];
    if (*maximum <= 0 || hp[slot-1]<0 || hp[slot-1]>*maximum) return -1;
    return hp[slot-1];
}
typedef struct { unsigned long tick; unsigned lums, cages; int yellow; } OsoCreditFrame;
static OsoCreditFrame credit, upcoming;
static OsoFlagFrame current_flags, pending_flags;
static OsoCellFrame current_cells, pending_cells;
static unsigned long opening_vote_token;
#ifdef OSO_CONTACT_GUEST
static int progress_held;
#endif
static int dead,seconds,next_dead,next_seconds,restarting;
enum { OSO_RECHECK_SKI=2 };
static unsigned long ski_retry_visit, ski_retry_token;
#ifdef RAYMAN2_ADVANCED_SETTINGS
enum { OSO_RECHECK_ENDING=3 };
static struct {
    unsigned long visit,tick;
    DWORD lost;
    uint32_t lease;
    int local,staff,entry;
    unsigned char ids[3];
} ending_retry;
static int ending_resume(void);
#endif
extern void oso_apply_flags(const char *, const OsoFlagFrame *);
extern void oso_apply_cells(const char *, const OsoCellFrame *);
extern void oso_apply_credit(unsigned lums,unsigned cages,int yellow);

/* Read-only preview of the frame eligible for oso_sync_credit below.
 * Key 841 alone can delay WORLD; only accepted CELLS can start a break. */
int oso_upper_grant_snapshot(unsigned long at)
{
#ifdef OSO_CONTACT_GUEST
    if (level_start && progress_held && !completed_tick) return 0;
#endif
    return seat && paired && at && at==world_tick && credit.tick==at &&
           current_cells.tick==at && !level_change && !restarting &&
           (current_cells.value[26]&0x100u);
}

void oso_sync_credit(void)
{
    static unsigned long logged;
    if (seat && paired && credit.tick && credit.tick==world_tick) {
#ifdef OSO_CONTACT_GUEST
        extern int oso_guest_progress_ready(const char *);
        if (level_start && ((progress_held && !completed_tick) || level_change || restarting || current_flags.tick!=world_tick ||
                            current_cells.tick!=world_tick || !oso_guest_progress_ready(level))) return;
#endif
        oso_apply_credit(credit.lums,credit.cages,credit.yellow);
        if (current_flags.tick==world_tick && !level_change && !restarting)
            oso_apply_flags(level,&current_flags);
        if (current_cells.tick==world_tick && !level_change && !restarting)
            oso_apply_cells(level,&current_cells);
        if (logged!=credit.tick && getenv("R2_REGRESS_OUT") && getenv("OSO_CLIENT_CREDIT_LOG")) {
            FILE *file=fopen(getenv("OSO_CLIENT_CREDIT_LOG"),"a");
            if (file) {
                fprintf(file,"CREDIT %lu %u %u %d\n",credit.tick,credit.lums,credit.cages,credit.yellow);
                fclose(file);
            }
            logged=credit.tick;
        }
    }
}
int oso_dead(void) { return dead & (int)oso_roster(); }
/* Read only. The menu owns both edges, including any resume recheck. */
int oso_world_transition_pending(void)
{
#ifdef OSO_CONTACT_GUEST
    if (level_start && progress_held && !completed_tick) return 1;
#endif
    return level_change || restarting;
}

int oso_restarted(void) {
    if (!restarting || !paired) return 0;
#ifdef RAYMAN2_ADVANCED_SETTINGS
    if (restarting==OSO_RECHECK_ENDING) {
        restarting=0; /* Check the committed pair, including movie_source(). */
        int keep=ending_resume();
        ending_retry.visit=0;
        return !keep;
    }
    /* Only a confirmed reservation resume can keep an already running
     * local Ski_60 shot. A wipe or LEVEL restart always takes the load. */
    if (restarting==OSO_RECHECK_SKI && !level_change && !roster_pending && level_start &&
        world_tick==scene_tick && next_scene && next_scene==oso_scene_id() &&
        audience_epoch && !has_entry && !_stricmp(level_request,"Ski_60")) {
        extern int oso_ski_view_resume(unsigned long);
        restarting=0;
        return !oso_ski_view_resume(level_start);
    }
#endif
    restarting=0; return 1;
}
int oso_timer(void) { return seconds; }
static char line[8193], world[8193], tx[256];
#ifdef OSO_CONTACT_GUEST
extern int oso_guest_decode_world(const char *,unsigned long,long *);
/* Older relays may use a partial as their next compression base. Never
 * expose it through the public WORLD, pose, progress or retry state. */
static char partial_world[sizeof world];
static unsigned long partial_tick;
static unsigned long progress_closed, progress_terminal;
static int wipe_protocol;
static unsigned long wipe_end;
static unsigned long cage_barrier;
int oso_cage_uninterrupted(unsigned long previous)
{
    return !level_start || previous>=cage_barrier;
}
#endif
static int used, pending;
/* Keep the last complete pair available across TCP reads that end between
 * the next STATE and WORLD. A missing companion clears the published frame. */
static char platform_frames[2][8193];
static unsigned platform_index;
static unsigned long platform_tick, next_platform_tick;
const char *oso_platform_frame(unsigned long n)
{
    return seat && paired && n && n==world_tick && n==platform_tick ?
        platform_frames[platform_index] : NULL;
}

/* MOVIE is an optional presentation companion, never a request to
 * dispatch a campaign event. Publish only at the paired WORLD boundary. */
typedef struct { uint32_t tick,token,actor,start,driver,row;
    unsigned long visit,epoch;
    uint32_t count;
    struct { uint32_t actor,pose; } cast[8];
} OsoMovieFrame;
static OsoMovieFrame current_movie,pending_movie;
#define OSO_CAST_LIMIT (sizeof current_movie.cast / sizeof current_movie.cast[0])

#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
/* Engine thread only. Keep the physical observation separate from the
 * send queue: receiving a WORLD before the view cannot send a press. */
extern LONG oso_blur_generation(void);
extern int oso_vote_playing(void);
extern int oso_vote_foreground(void);
extern int oso_pad_enabled(void);
typedef struct {
    void *device;
    unsigned long tick,token,epoch,visit;
    DWORD at;
    LONG blur;
    unsigned extra;
} OsoPhysicalVote;
static OsoPhysicalVote oso_press,oso_queued;

static int oso_vote_live(void)
{
    return seat && paired && !retry.slot && !party_paused && !input_focus.background &&
           !progress_held && !level_change && !restarting && oso_vote_playing() &&
           oso_vote_frame() && oso_vote_foreground();
}

static int oso_vote_fresh(const OsoPhysicalVote *press)
{
    return press->blur==oso_blur_generation() && press->epoch==motion_epoch &&
           press->visit==oso_scene_visit() && press->token==oso_scene_id() &&
           GetTickCount()-press->at<=150u && oso_vote_live();
}

static void oso_drop_press(void)
{
    oso_press.device=NULL;
    if (oso_pad_enabled()) vote_tick=vote_token=0;
}

void oso_vote_sample(void *device,int edge,LONG blur)
{
    if (!edge && !oso_press.device && !vote_token) return;
    if (!device || blur!=oso_blur_generation() || !oso_vote_live()) {
        oso_drop_press();
        return;
    }
    if (!edge) {
        /* Bound retention to one additional successful sample. */
        if (oso_press.device && (oso_press.device!=device || oso_press.extra++))
            oso_press.device=NULL;
        return;
    }
    oso_press.device=device;
    oso_press.tick=world_tick;
    oso_press.token=oso_scene_id();
    oso_press.epoch=motion_epoch;
    oso_press.visit=oso_scene_visit();
    oso_press.at=GetTickCount();
    oso_press.blur=blur;
    oso_press.extra=0;
}

void oso_vote_take(void *device)
{
    OsoPhysicalVote press=oso_press;
    oso_press.device=NULL;
    if (!device || device!=press.device || !oso_vote_fresh(&press)) return;
    /* Keep the acquired tick. The relay can reset a ballot under the same
     * token, and the previous press cannot consent to its replacement. */
    oso_vote_scene_skip();
    if (vote_token==press.token) {
        vote_tick=press.tick;
        oso_queued=press;
    }
}
#endif

static void clear_movies(void)
{
    current_movie=pending_movie=(OsoMovieFrame){0};
    jano_last=jano_tick=jano_start=jano_token=0; jano_blocked=1;
}

static int read_movie(const char *p)
{
    OsoMovieFrame f={0};
    if (*p++!=' ' || !oso_vehicle_uint(&p,10,&f.tick) ||
        *p++!=' ' || !oso_vehicle_uint(&p,10,&f.token) ||
        *p++!=' ' || !oso_vehicle_uint(&p,10,&f.actor) ||
        *p++!=' ' || !oso_vehicle_uint(&p,10,&f.start) ||
        !f.token || f.token>f.start || f.start>f.tick || !f.actor || f.actor>65536) return 0;
    if (f.actor==65 && !_stricmp(level,"Vulca_20")) {
        if (*p++!=' ' || !oso_vehicle_uint(&p,1,&f.driver) || f.driver>4 ||
            *p++!=' ' || !oso_vehicle_uint(&p,2,&f.row) || (f.row!=12 && f.row!=14)) return 0;
    } else if (*p) {
        if (f.actor==65 || strncmp(p," CAST ",6)) return 0;
        p+=6;
        if (!oso_vehicle_uint(&p,1,&f.count) || !f.count || f.count>OSO_CAST_LIMIT) return 0;
        for (unsigned i=0;i<f.count;++i) {
            if (*p++!=' ' || *p=='0' || !oso_vehicle_uint(&p,5,&f.cast[i].actor) ||
                f.cast[i].actor>65536 || *p++!=',' || *p=='0' ||
                !oso_vehicle_uint(&p,10,&f.cast[i].pose) || !(f.cast[i].pose & 65535u)) return 0;
            for (unsigned j=0;j<i;++j)
                if (f.cast[j].actor==f.cast[i].actor) return 0;
        }
    }
    if (*p) return 0;
    if (f.tick<=incoming || !level_start || f.token<level_start ||
        f.tick!=scene_tick || f.token!=next_scene) return 1;
    if (!((f.actor==102 && !_stricmp(level,"Bast_20")) ||
          (f.actor==55 && !f.count && !_stricmp(level,"Ski_10")) ||
          (f.actor==63 && !_stricmp(level,"GLob_20")) ||
          (f.actor==65 && !_stricmp(level,"Vulca_20")) ||
          ((f.actor==51 || f.actor==57 || f.actor==67) && !_stricmp(level,"Learn_10")) ||
          (f.actor==17 && !_stricmp(level,"Staff_10")))) return 1;
    if (pending_movie.tick==f.tick) return 0;
    if (current_movie.token==f.token &&
        (current_movie.actor!=f.actor || current_movie.start!=f.start)) return 0;
    f.visit=level_start;
    pending_movie=f;
    return 1;
}

static int movie_source(void)
{
    return paired && seat && level_start && (active_mask & (1u<<(seat-1))) &&
           !roster_pending && !level_change && !restarting && !party_paused &&
           !oso_reconnecting() && !oso_team_wipe() && !oso_link_stalled() &&
           oso_control_source(world_tick,GetTickCount(),last_world);
}

/* A fresh, explicitly unlocked WORLD identifies the visit only. Never
 * treat an absent SCENE or a partial companion as an opening movie. */
unsigned long oso_movie_preroll(void)
{
    return scene_tick==world_tick && !next_scene && !oso_scene_id() &&
           !current_movie.tick && movie_source() ? level_start : 0;
}

int oso_movie_snapshot(unsigned long actor,unsigned long *start)
{
    if (!actor || !current_movie.tick ||
        current_movie.tick!=world_tick || current_movie.actor!=actor ||
        current_movie.token!=oso_scene_id() || !movie_source()) return 0;
    if (start) *start=current_movie.start;
    return 1;
}

/* New native starts only. A split read may already contain the release
 * or replacement of the last complete pair. It can veto a start, never
 * authorize one or cut off the current cast's handback. An individual
 * death still leaves the seat in the audience. */
int oso_movie_opening(unsigned long actor,unsigned long *start)
{
    unsigned long first;
    if (!oso_movie_snapshot(actor,&first) || current_movie.visit!=level_start ||
        level_start!=oso_scene_visit() || !oso_scene_current(world_tick) ||
        next_scene!=current_movie.token || scene_tick<world_tick ||
        scene_tick-first>=20ul || gate_held || completed_tick) return 0;
    if (start) *start=first;
    return 1;
}

/* Optional presentation only. A bad native list falls back to the full
 * legacy movie row; never publish a partial cast or change the movie clock. */
int oso_write_movie(FILE *out,unsigned long tick,unsigned long token,long movie,
                    unsigned long start,const OsoMoviePose *cast,unsigned count)
{
    unsigned i,j;
    if (!out || !token || token>start || start>tick || movie<1 || movie>65536 || movie==65)
        return 0;
    if (!cast || count>OSO_CAST_LIMIT) count=0;
    for (i=0;i<count;++i) {
        if (!cast[i].actor || cast[i].actor>65536 || !(cast[i].pose & 65535u)) count=0;
        for (j=0;j<i;++j)
            if (cast[j].actor==cast[i].actor) count=0;
    }
    if (fprintf(out,"MOVIE %lu %lu %ld %lu",tick,token,movie,start)<0) return 0;
    if (count && fprintf(out," CAST %u",count)<0) return 0;
    for (i=0;i<count;++i)
        if (fprintf(out," %u,%u",(unsigned)cast[i].actor,(unsigned)cast[i].pose)<0) return 0;
    return fputc('\n',out)!=EOF;
}

/* Return a candidate grant clock. Only the complete WORLD/841 run below
 * can confirm it. A nine-frame ring can cover at most five late movie ticks. */
unsigned long oso_upper_movie_candidate(unsigned long at,unsigned long visit)
{
    unsigned long start=0;
    if (!visit || visit!=level_start || visit!=oso_scene_visit() ||
        visit!=current_movie.visit || _stricmp(level,"Learn_10") ||
        scene_tick!=at || !oso_scene_current(at) || next_scene<visit ||
        next_scene!=current_movie.token || current_movie.count ||
        !oso_upper_grant_snapshot(at) || !oso_movie_snapshot(57,&start) ||
        next_scene>start || start<=2ul || start>at || at-start>5ul) return 0;
    return start-2ul;
}

unsigned oso_movie_pose(unsigned long n,unsigned long movie,unsigned long actor)
{
    const OsoMovieFrame *f=&current_movie;
    if (!f->count || n!=f->tick || !f->epoch || f->epoch!=oso_snapshot_epoch() ||
        f->visit!=level_start || f->visit!=oso_scene_visit() || !oso_scene_current(n) ||
        !oso_movie_snapshot(movie,NULL)) return 0;
    for (unsigned i=0;i<f->count;++i)
        if (f->cast[i].actor==actor) return f->cast[i].pose;
    return 0;
}

/* Display only. Read the host's World[42] snapshot, never guest AI or a
 * pending frame. A positive key alone cannot authorize a native skip. */
static int oso_vote_bit(unsigned key)
{
    return (current_cells.value[(key-1)/32] >> ((key-1)%32)) & 1u;
}

#include "oso_stage_totals.h"

/* PC Fix.sna slots 15/16. Both the local host player's window and the
 * remote players are paired clients. Read only the committed host frame. */
int oso_stage_hud(const char *map,int slot,unsigned char text[8])
{
    const OsoStageTotals *stage;
    unsigned first,total,owned;
    if (!map || !text || (slot!=15 && slot!=16) || !seat || !paired ||
        !world_tick || credit.tick!=world_tick || current_cells.tick!=world_tick ||
        retry.slot || roster_pending || level_change || restarting || _stricmp(level,map))
        return 0;
    stage=oso_stage_totals(map);
    if (!stage || !stage->yellow_total) return 0;
    /* Jail_20 explicitly clears both cage fields. Its two stage cages
     * belong to Learn_10. Preserve the native prison presentation. */
    if (slot==16 && !_stricmp(map,"Jail_20")) return 0;
    first=slot==15 ? stage->yellow_first : stage->cage_first;
    total=slot==15 ? stage->yellow_total : stage->cage_total;
    if (!total) return 0;
    owned=oso_stage_owned(current_cells.value,first,total);
    /* The retail font uses ';' as its slash glyph. '/' starts markup. */
    snprintf((char *)text,8,"%u;%u",owned,total);
    return owned>=10 ? 650 : 690;
}

/* NULL means locked. Empty means wait for a complete authoritative frame.
 * The guide and Jano controls have priority in oso_draw_vote. */
const char *oso_scene_vote_title(void)
{
    extern int oso_scene_current(unsigned long);
    unsigned long token=oso_scene_id();
    unsigned actor;
    int alternate;
    if (!paired || !token || !oso_scene_current(world_tick)) return "";
    actor=current_movie.tick==world_tick && current_movie.token==token ? current_movie.actor : 0;
    if ((!_stricmp(level,"Learn_10") && (actor==57 || actor==67)) ||
        !_stricmp(level,"Bast_22") || !_stricmp(level,"GLob_10") ||
        !_stricmp(level,"Poloc_40")) return "CONTINUE";
    if (!_stricmp(level,"Jail_10") || !_stricmp(level,"End_10") ||
        !_stricmp(level,"Staff_10")) return "SKIP";
    if (current_cells.tick!=world_tick) {
        /* Transfers can drop CELLS on their last frame. Do not flash an
         * invitation as Jail closes or reuse a previous scene's unlock. */
        if (!_stricmp(level,"Jail_20") || (!_stricmp(level,"Learn_10") &&
            (actor==51 || token==opening_vote_token))) return "";
        return "SCENE";
    }
    alternate=oso_vote_bit(1188);
    if (!_stricmp(level,"Learn_10")) {
        if (actor==51) return alternate || oso_vote_bit(1092) ? "SKIP" : NULL;
        if (!actor && token==opening_vote_token) return alternate || oso_vote_bit(1091) ? "SKIP" : NULL;
        /* Missing MOVIE can also mean a revisit or a partial companion.
         * Never hide a possible speaker ballot based on the map alone. */
        return "SCENE";
    }
    if (!_stricmp(level,"Jail_20")) {
        int intro=oso_vote_bit(1089),tube=oso_vote_bit(1090);
        if (alternate || (intro && tube)) return "SKIP";
        if (!intro && !tube) return NULL;
        if (intro && opening_vote_token && token!=opening_vote_token) return NULL;
        /* With only one key on a late join, SCENE carries no actor ID. */
        return "SCENE";
    }
    if (!_stricmp(level,"Helic_10")) return alternate || oso_vote_bit(1125) ? "SKIP" : "CONTINUE";
    if (!_stricmp(level,"Batam_20")) return alternate ? "SKIP" : "CONTINUE";
    if (!_stricmp(level,"Ski_60") || !_stricmp(level,"GLob_20") ||
        !_stricmp(level,"Rodeo_60")) return alternate ? "SKIP" : NULL;
    if (!_stricmp(level,"Water_20")) return alternate || oso_vote_bit(1110) ? "SKIP" : NULL;
    if (!_stricmp(level,"Plum_10")) return alternate || oso_vote_bit(1111) ? "SKIP" : NULL;
    if (!_stricmp(level,"Helic_20")) return alternate || oso_vote_bit(1126) ? "SKIP" : NULL;
    if (!_stricmp(level,"Rodeo_10")) return alternate || oso_vote_bit(1100) ? "SKIP" : NULL;
    if (!_stricmp(level,"Bast_09")) return alternate || oso_vote_bit(1093) ? "SKIP" : NULL;
    if (!_stricmp(level,"Seat_10")) return alternate || oso_vote_bit(1098) ? "SKIP" : NULL;
    if (!_stricmp(level,"Bast_20")) return alternate || oso_vote_bit(1094) ? "SKIP" : NULL;
    return "SCENE";
}

unsigned oso_jano_status(unsigned *driver)
{
    if (!driver || !oso_movie_snapshot(65,NULL) || _stricmp(level,"Vulca_20")) return 0;
    *driver=current_movie.driver;
    return current_movie.row;
}

void oso_jano_capture(unsigned keys,int acquired)
{
    unsigned long start;
    if (!timed_input || !oso_movie_snapshot(65,&start) || _stricmp(level,"Vulca_20") ||
        current_movie.driver!=(unsigned)seat) {
        jano_tick=0; jano_blocked=1;
        return;
    }
    if (jano_token!=oso_scene_id() || jano_start!=start) jano_blocked=1;
    jano_token=oso_scene_id(); jano_start=start; jano_tick=world_tick;
    if (!acquired || awaiting_control || input_focus.background || gate_held ||
        oso_local_menu_open() || (dead & (1u<<(seat-1)))) jano_blocked=1;
    else if (!keys) jano_blocked=0;
    jano_mask=jano_blocked ? 64 : keys;
}

/* At most one sample per paired tick. Send changes immediately so a
 * short press is not overwritten by the next neutral keyboard poll. */
static void queue_jano(DWORD now,int menu)
{
    unsigned long start;
    if (!jano_tick || jano_tick==jano_last ||
        (jano_mask==jano_previous && now-jano_sent<34u)) return;
    if (oso_movie_snapshot(65,&start) && start==jano_start && oso_scene_id()==jano_token &&
        current_movie.driver==(unsigned)seat && jano_tick<=world_tick && world_tick-jano_tick<15 &&
        !input_focus.background && !menu && !awaiting_control && !gate_held &&
        !(dead & (1u<<(seat-1)))) {
        pending+=snprintf(tx+pending,sizeof tx-pending,"JANO %lu %lu %lu %u\n",
                          jano_tick,jano_token,jano_start,jano_mask);
        jano_sent=now;
        jano_last=jano_tick;
        jano_previous=jano_mask;
    }
    jano_tick=0;
}

/* One-way local HUD. Never apply this to engine air, AI or health. */
typedef struct {
    uint32_t tick,points,limit;
} OsoHudAir;
static OsoHudAir hud_air,next_air;
static int air_requested;
static uint32_t air_owner;

static int read_air_hud(const char *s,int ack)
{
    uint32_t v[6];
    unsigned count=ack ? 2 : 6;
    for (unsigned i=0;i<count;i++)
        if (*s++!=' ' || !oso_vehicle_uint(&s,10,&v[i])) return 0;
    if (*s || !air_requested || !timed_input || !roster_seen) return 0;
    if (ack) {
        if (air_owner || !v[0] || v[0]>v[1] || v[1]!=guest_leases[seat-1]) return 0;
        air_owner=v[0];
        return 1;
    }
    if (!air_owner || !v[0] || v[1]!=(unsigned)seat || v[2]!=air_owner ||
        v[3]!=guest_leases[seat-1] || v[5]!=300 || v[4]>=v[5]) return 0;
    /* Ordered after the other companions but strictly before STATE. */
    if (v[0]>incoming && v[0]==active_tick && v[0]==life_tick &&
        v[0]==scene_tick && v[0]==gate_tick && v[0]>next_air.tick)
        next_air=(OsoHudAir){v[0],v[4],v[5]};
    return 1;
}

int oso_air_hud(char text[24])
{
    int maximum;
    if (!text || !hud_air.tick || hud_air.tick!=oso_snapshot_tick() ||
        !seat || roster_pending || retry.slot || level_change || restarting ||
        party_paused || gate_held || oso_local_menu_open() || oso_link_stalled() ||
        oso_scene_active() || oso_completed() || (dead & (1u<<(seat-1))) ||
        oso_health(seat,&maximum)<=0) return 0;
    return snprintf(text,24,"%sAIR %u OF %u",hud_air.points<50 ? "LOW " : "",
                    hud_air.points,hud_air.limit);
}

static OsoVehicleFrame current_vehicle, pending_vehicle;
#ifdef OSO_CONTACT_GUEST
static unsigned long p542_epoch,p542_visit,p542_lease;
static int p542_seat;
unsigned long oso_hatch_visit(void) { return p542_visit; }
/* Like the hatch, but a spectator also sees the shared marker. */
int p666_current(unsigned long n,const char *map)
{
    return seat>=1 && seat<=4 && seat==p542_seat && paired && n && n==world_tick && n==incoming &&
        p542_epoch && p542_epoch==motion_epoch && p542_lease && p542_lease==guest_leases[seat-1] &&
        !roster_pending && !oso_world_transition_pending() && !progress_held &&
        map && !_stricmp(level,map) && level_start && level_start==p542_visit &&
        level_start==oso_scene_visit() && n>=level_start && oso_scene_current(n) &&
        n==active_tick && n==life_tick && n==gate_tick && !gate_held &&
        n==scene_tick && !next_scene && !current_vehicle.phase && !oso_team_wipe() &&
        (active_mask & (1u<<(seat-1))) && !oso_reconnecting() && !oso_completed() &&
        (oso_party_paused() || GetTickCount()-last_world<=250u);
}
unsigned long oso_hatch_epoch(unsigned long n)
{
    return seat>=1 && seat<=4 && seat==p542_seat && paired && n && n==world_tick && n==incoming &&
        p542_lease && p542_lease==guest_leases[seat-1] && !roster_pending && !progress_held &&
        level_start && level_start==p542_visit && n>=level_start && level_start==oso_scene_visit() &&
        n==active_tick && n==life_tick && n==gate_tick && !gate_held &&
        n==scene_tick && !next_scene && !current_vehicle.phase &&
        (active_mask & (1u<<(seat-1))) && !(dead & (1u<<(seat-1))) &&
        GetTickCount()-last_world<=100u ? p542_epoch : 0;
}
#endif

/* A complete supervised guest frame, including an explicit release
 * of any movie/gate and no current vehicle. No protocol change. */
int oso_guest_return_pair(unsigned long n)
{
    return n && n==world_tick && active_tick==n && life_tick==n && gate_tick==n &&
           !gate_held && level_start && level_start==oso_scene_visit() &&
           n>=level_start && oso_scene_current(n) && oso_movie_preroll()==level_start &&
           !current_vehicle.phase && !oso_completed();
}

#ifdef OSO_CONTACT_GUEST
/* #105 reserves one opening. Only #102 I6 can turn it into a cast.
 * A pending switch can cross one verified peer arrival/departure.
 * Never carry a running cast or a release grant over an epoch edge. */
static struct {
    unsigned long epoch,visit,token,start,release;
    uint32_t lease;
    int player,armed,bridged; /* 0: none, 1: first pair pending, 2: edge spent */
    unsigned next_roster;
} oso_bast_cast;

/* Only the first paired snapshot of a new connection can identify an
 * arrival during playback. A roster epoch alone is not a new viewer.
 * The first replayed baseline can lack MOVIE on an audience change; it
 * cannot start anything. Never reacquire a lost occurrence on repair. */
static struct {
    unsigned long first,epoch,visit,token,start;
    uint32_t lease;
    int player;
} oso_bast_arrival;

static void oso_bast_bootstrap(void)
{
    unsigned long at=world_tick;
    if (!first_pair && paired) {
        oso_bast_arrival.first=0;
        if (!next_scene || !level_start || _stricmp(level,"Bast_20") ||
            (retry.slot && !retry.confirmed) || seat<1 || seat>4) return;
        oso_bast_arrival.first=at;
        oso_bast_arrival.epoch=motion_epoch;
        oso_bast_arrival.visit=level_start;
        oso_bast_arrival.player=seat;
        oso_bast_arrival.lease=guest_leases[seat-1];
        oso_bast_arrival.token=next_scene;
        oso_bast_arrival.start=0;
    }
    if (!oso_bast_arrival.first) return;
    if (!paired || seat!=oso_bast_arrival.player || motion_epoch!=oso_bast_arrival.epoch ||
        !oso_bast_arrival.lease || guest_leases[seat-1]!=oso_bast_arrival.lease ||
        level_start!=oso_bast_arrival.visit || level_start!=oso_scene_visit() ||
        !ticket[0] || waiting_token || !timed_input || !roster_seen || roster_pending ||
        roster!=oso_peer_mask() || !(active_mask & (1u<<(seat-1))) ||
        party_paused || progress_held || completed_tick || oso_team_wipe() ||
        incoming!=at || life_tick!=at || active_tick!=at || gate_tick!=at ||
        next_gate || gate_held || current_vehicle.phase ||
        current_cells.tick!=at || oso_vote_bit(1094) || oso_vote_bit(1188) ||
        scene_tick!=at || !oso_scene_current(at) || next_scene!=oso_scene_id() ||
        next_scene!=oso_bast_arrival.token || at-oso_bast_arrival.first>=60ul)
        goto cancel;
    if (!current_movie.tick && at==oso_bast_arrival.first) return;
    /* A normal opening (including a pending T488 comparison) cannot
     * age into this path. Leave a final opening interval before the
     * profiled 369-tick natural end. SCENE can end earlier at any time. */
    if (current_movie.tick!=at || current_movie.token!=next_scene ||
        current_movie.actor!=102 || current_movie.visit!=level_start || current_movie.count ||
        current_movie.start<next_scene || current_movie.start>oso_bast_arrival.first ||
        oso_bast_arrival.first-current_movie.start<20ul ||
        at-current_movie.start>=349ul ||
        (oso_bast_arrival.start && current_movie.start!=oso_bast_arrival.start))
        goto cancel;
    oso_bast_arrival.start=current_movie.start;
    return;
cancel:
    oso_bast_arrival.first=0;
}

static struct {
    unsigned long epoch,visit,tick,lease;
    int player,armed,remaining;
} oso_return_frame;

static void oso_return_record(void)
{
    oso_return_frame.tick=0;
    oso_return_frame.armed=0;
    oso_return_frame.remaining=8;
    if (seat<1 || seat>4 || retry.slot!=(unsigned)seat || !retry.confirmed ||
        _stricmp(level,"Bast_20") || !level_start || !motion_epoch ||
        !guest_leases[seat-1]) return;
    oso_return_frame.epoch=motion_epoch;
    oso_return_frame.visit=level_start;
    oso_return_frame.player=seat;
    oso_return_frame.lease=guest_leases[seat-1];
    oso_return_frame.tick=world_tick;
}

int oso_return_pending_frame(void)
{
    unsigned long at=world_tick;
    return oso_return_frame.tick && at-oso_return_frame.tick<60ul &&
        motion_epoch==oso_return_frame.epoch && level_start==oso_return_frame.visit &&
        seat==oso_return_frame.player && guest_leases[seat-1]==oso_return_frame.lease &&
        paired && !retry.slot && !restarting && !level_change && !party_paused &&
        !gate_held && !progress_held && !completed_tick && !roster_pending &&
        !_stricmp(level,"Bast_20") && !next_scene && !oso_scene_active() &&
        !oso_scene_id() && scene_tick==at && active_tick==at && life_tick==at &&
        (active_mask & (1u<<(seat-1))) && !(dead & (1u<<(seat-1)));
}

void oso_return_arm(void)
{
    oso_return_frame.armed=oso_return_frame.remaining>0;
}

int oso_return_skip_swap(int playing)
{
    if (!oso_return_frame.armed) return 0;
    oso_return_frame.armed=0;
    if (!playing || !oso_return_pending_frame()) return 0;
    --oso_return_frame.remaining;
    return 1;
}

int oso_bast_join_source(unsigned long token,unsigned long start)
{
    unsigned long first;
    return oso_bast_arrival.first && start && start==oso_bast_arrival.start &&
        token==oso_bast_arrival.token && token==next_scene &&
        seat==oso_bast_arrival.player && motion_epoch==oso_bast_arrival.epoch &&
        level_start==oso_bast_arrival.visit && guest_leases[seat-1]==oso_bast_arrival.lease &&
        roster==oso_peer_mask() && !progress_held && !waiting_token && !completed_tick &&
        incoming==world_tick && life_tick==world_tick && active_tick==world_tick &&
        scene_tick==world_tick && gate_tick==world_tick && !next_gate && !gate_held &&
        !current_vehicle.phase && !pending_vehicle.phase && !oso_local_menu_open() &&
        oso_movie_snapshot(102,&first) && first==start;
}

static int oso_bast_ready(unsigned long token,unsigned long start)
{
    unsigned long first;
    if (!token || token!=oso_scene_id() || progress_held || waiting_token ||
        seat<1 || seat>4 || !guest_leases[seat-1] || _stricmp(level,"Bast_20") ||
        gate_tick<world_tick || next_gate || current_vehicle.phase ||
        !oso_movie_opening(102,&first) || first!=start) return 0;
    return 1;
}

static int oso_bast_reserve(unsigned long token,unsigned long start,int kind)
{
    if (oso_bast_cast.epoch==motion_epoch && oso_bast_cast.token==token) return 0;
    oso_bast_cast.armed=kind; /* 1: opening; 2: new viewer, no epoch bridge */
    oso_bast_cast.next_roster=oso_bast_cast.bridged=0;
    oso_bast_cast.epoch=motion_epoch;
    oso_bast_cast.visit=level_start;
    oso_bast_cast.player=seat;
    oso_bast_cast.lease=guest_leases[seat-1];
    oso_bast_cast.token=token;
    oso_bast_cast.start=start;
    oso_bast_cast.release=0;
    return 1;
}

int oso_bast_arm(unsigned long token,unsigned long start)
{
    return oso_bast_ready(token,start) && oso_bast_reserve(token,start,1);
}

int oso_bast_join_arm(unsigned long token,unsigned long start)
{
    return oso_bast_join_source(token,start) && oso_bast_reserve(token,start,2);
}

int oso_bast_begin(unsigned long token,unsigned long start)
{
    if (!oso_bast_cast.armed || oso_bast_cast.next_roster || oso_bast_cast.epoch!=motion_epoch ||
        oso_bast_cast.visit!=level_start || oso_bast_cast.player!=seat ||
        oso_bast_cast.token!=token || oso_bast_cast.start!=start ||
        guest_leases[seat-1]!=oso_bast_cast.lease ||
        !(oso_bast_cast.armed==2 ? oso_bast_join_source(token,start) : oso_bast_ready(token,start))) return 0;
    oso_bast_arrival.first=0;
    oso_bast_cast.armed=0;
    return 1;
}

static int oso_bast_pair(void)
{
    return oso_bast_cast.token && seat==oso_bast_cast.player &&
           motion_epoch==oso_bast_cast.epoch && level_start==oso_bast_cast.visit &&
           guest_leases[seat-1]==oso_bast_cast.lease && !progress_held &&
           incoming==world_tick && scene_tick==world_tick && gate_tick==world_tick &&
           !gate_held && !current_vehicle.phase && !oso_completed() &&
           oso_scene_current(world_tick) && next_scene==oso_scene_id();
}

static void oso_bast_commit(void)
{
    unsigned long first;
    if (!oso_bast_cast.token) return;
    if (oso_bast_pair()) {
        if (next_scene==oso_bast_cast.token && !oso_bast_cast.release &&
            oso_movie_snapshot(102,&first) && first==oso_bast_cast.start) {
            if (oso_bast_cast.bridged) oso_bast_cast.bridged=2;
            return;
        }
        /* The relay may strip MOVIE on the pair spanning an audience
         * change. Wait for explicit revalidation; never start on the gap. */
        if (oso_bast_cast.armed && oso_bast_cast.bridged==1 && !current_movie.tick &&
            next_scene==oso_bast_cast.token && movie_source()) {
            oso_bast_cast.bridged=2;
            return;
        }
        if (!oso_bast_cast.armed && !next_scene && oso_guest_return_pair(world_tick)) {
            if (!oso_bast_cast.release) oso_bast_cast.release=world_tick;
            if (world_tick-oso_bast_cast.release<20ul) return;
        }
    }
    oso_bast_cast.token=0;
}

int oso_bast_released(void)
{
    return oso_bast_cast.release && oso_bast_pair() && oso_guest_return_pair(world_tick) &&
           current_cells.tick==world_tick && oso_vote_bit(1094) && !oso_vote_bit(1188);
}
#endif

const OsoVehicleFrame *oso_vehicle_frame(unsigned long n)
{
    return seat && paired && n && n==world_tick && n==current_vehicle.tick ?
        &current_vehicle : NULL;
}

/* A replacement seat must never inherit either side of a split frame.
 * The host owner ID is stable across a resume; lease serials are not. */
static void invalidate_vehicle_members(unsigned removed)
{
    if (removed & oso_vehicle_members(&current_vehicle)) current_vehicle=(OsoVehicleFrame){0};
    if (removed & oso_vehicle_members(&pending_vehicle)) pending_vehicle=(OsoVehicleFrame){0};
}

/* Preserve an attachment boundary even if the complete platform update
 * and its dismount are coalesced in the same read. Legacy rows supply no
 * passenger data. Only the world pass may resolve the actual support. */
static unsigned oso_remote_riders(unsigned long n)
{
    const char *record=oso_platform_frame(n);
    OsoRotation turns[OSO_PLATFORM_CAP];
    unsigned mask=0;
    if (!record || !strstr(record,",R")) return 0;
    int count=oso_rotation_frame(record,n,turns);
    if (count<=0) return 15;
    for (int i=0;i<count;++i) if (turns[i].riders>0) mask|=(unsigned)turns[i].riders;
    return mask;
}
#ifdef OSO_CONTACT_GUEST
/* Only while a local M7 is outstanding. Inspect intervening WORLDs even
 * when one poll coalesces multiple snapshots. A dead seat may watch a
 * movie, but a release requires the ordinary unlocked P523 pair. */
static int oso_m7_wire_phase;
static uint32_t oso_m7_lease;
static unsigned long oso_m7_token;
static int oso_m7_released;
int oso_m7_wire(int start)
{
    unsigned long n=world_tick;
    int maximum=0,hp;
    if (start) {
        oso_m7_wire_phase=oso_m7_released=0;
        oso_m7_token=oso_m7_lease=0;
    }
    if (start<0 || !n || seat<1 || seat>4 || !guest_leases[seat-1] ||
        (!start && guest_leases[seat-1]!=oso_m7_lease) || progress_held ||
        n!=incoming || n!=active_tick || n!=life_tick || n!=scene_tick || n!=gate_tick ||
        gate_held || current_vehicle.phase || oso_completed() || !movie_source() ||
        n<level_start || level_start!=oso_scene_visit() || !oso_scene_current(n) ||
        next_scene!=oso_scene_id() || (!next_scene && !oso_guest_return_pair(n)) ||
        (oso_remote_riders(n)&(1u<<(seat-1))) ||
        !(oso_roster()&~(unsigned)dead&~(1u<<(seat-1))) ||
        (hp=oso_health(seat,&maximum))<0 || maximum<=0 || maximum>255 || hp>maximum)
        goto failed;
    if (dead&(1u<<(seat-1))) {
        if (hp || !oso_m7_wire_phase || oso_m7_wire_phase==3) goto failed;
        /* A second cut, including one coalesced with the return, cannot
         * inherit the first cut's dead placement or its release. */
        if (next_scene) {
            if (oso_m7_released || (oso_m7_token && next_scene!=oso_m7_token)) goto failed;
            oso_m7_token=next_scene;
        } else if (oso_m7_token) oso_m7_released=1;
        oso_m7_wire_phase=2;
    } else if (next_scene) goto failed;
    else if (!hp) {
        if (!start && oso_m7_wire_phase!=1) goto failed;
        if (start) oso_m7_lease=guest_leases[seat-1];
        oso_m7_wire_phase=1;
    } else {
        int survivor=0;
        if (oso_m7_wire_phase<2 || !oso_m7_released) goto failed;
        for (int i=1;i<=4;i++) {
            int cap=0;
            if (i!=seat && !(dead&(1u<<(i-1))) && oso_health(i,&cap)>0) survivor=1;
        }
        if (!survivor) goto failed;
        oso_m7_wire_phase=3;
    }
    return oso_m7_wire_phase;
failed:
    return oso_m7_wire_phase=0;
}
#endif

unsigned long oso_snapshot_tick(void) { return paired ? world_tick : 0; }
unsigned long oso_snapshot_epoch(void) { return motion_epoch; }
static unsigned oso_motion_value(int slot,const unsigned values[4])
{
    if (!paired || slot<1 || slot>4 || !world_tick || motion.tick!=world_tick ||
        !(oso_roster() & (1u<<(slot-1)))) return 0;
    return values[slot-1];
}
unsigned oso_player_keys(int slot)
{
    /* A repeated render may keep the last complete pose. It may not keep
     * applying the last jump or movement mask to the native clone. */
    return party_paused || gate_held || retry.slot || level_change || restarting ||
           !oso_control_source(world_tick,GetTickCount(),last_world) ?
           0u : oso_motion_value(slot,motion.keys);
}
unsigned oso_player_yaw(int slot) { return oso_motion_value(slot,motion.yaw); }
unsigned oso_player_anim(int slot) { return oso_motion_value(slot,motion.anim); }

static char pref[16], names[4][16];
static const char *const fallback[4] = {"Player 1","Player 2","Player 3","Player 4"};
static OsoJoinNotices notices;
static int loaded, labels = 1, dirty;
static int valid_name(const char *s)
{
    size_t i;
    if (!s || !*s) return 0;
    for (i=0;s[i];i++) {
        unsigned char c = (unsigned char)s[i];
        if (i>=15 || !((c>='a' && c<='z') || (c>='A' && c<='Z') ||
            (c>='0' && c<='9') || c=='_' || c=='-' || c==' ')) return 0;
    }
    return 1;
}
static const char *profile_path(void)
{
    const char *path = getenv("OSO_PROFILE");
    if (path && *path) return path;
    return getenv("R2_REGRESS_OUT") ? NULL : "oso-profile.txt";
}
static void load_profile(void)
{
    FILE *f;
    const char *path;
    char text[64];
    if (loaded) return;
    loaded=1;
    path=profile_path();
    if (!path || !(f=fopen(path,"rt"))) return;
    if (fgets(text,sizeof(text),f)) {
        text[strcspn(text,"\r\n")]=0;
        if (valid_name(text)) strcpy(pref,text);
    }
    labels=fgetc(f)!='0';
    fclose(f);
}
static void save_profile(void)
{
    const char *path=profile_path();
    FILE *f;
    if (!path || !(f=fopen(path,"wt"))) return;
    fprintf(f,"%s\n%d\n",pref,labels);
    fclose(f);
}
const char *oso_name(int slot)
{
    load_profile();
    if (!slot) return pref;
    if (slot<1 || slot>4) return "";
    return names[slot-1][0] ? names[slot-1] : fallback[slot-1];
}
const char *oso_join_notice(int slot)
{
    return oso_join_line(&notices,seat,slot,oso_name(slot),GetTickCount());
}
int oso_team_wipe(void)
{
    unsigned live=oso_roster();
    return live && !roster_pending && !gate_held && ((unsigned)dead & live) == live;
}
int oso_link_stalled(void)
{
    return seat && first_pair && !retry.slot && !party_paused && !gate_held &&
           !level_change && !restarting && !oso_team_wipe() && !oso_completed() &&
           GetTickCount()-last_good>=600u;
}
int oso_controls_delayed(void)
{
    return receipts.resume_after && paired && !retry.slot && !party_paused &&
           !oso_link_stalled() && !gate_held && !level_change && !restarting &&
           !oso_team_wipe() && !oso_completed() && !oso_scene_active();
}

/* Keep the last complete snapshot visible across a stalled or fragmented
 * receive. Input and local prediction must resume from a fresh device poll. */
static void discard_stale_controls(DWORD now)
{
    if (!seat || !first_pair || awaiting_control || party_paused ||
        (paired && oso_control_source(world_tick,now,last_world))) return;
    /* A queued WORLD can restore the link before the next device sample.
       A neutral heartbeat in between is not a physical Jump release. */
    input_focus.blocked|=control&16u;
    awaiting_control=1;
    control=control_heading=0;
    oso_jump_invalidate(&jump_pace);
    oso_history_reset(&history);
    oso_preview_cancel();
    memset(remote_trails,0,sizeof remote_trails);
}
void oso_set_name(const char *name)
{
    load_profile();
    if (!name || (*name && !valid_name(name))) return;
    memmove(pref,name,strlen(name)+1);
    dirty=1;
    save_profile();
}
int oso_labels(void) { load_profile(); return labels; }
void oso_set_labels(int enabled) { load_profile(); labels = !!enabled; save_profile(); }

/* Only the supervisor publishes party.txt. Stale input is independent
 * of roster membership. A transient file sharing error retains the last size. */
unsigned oso_party_size(void)
{
    static unsigned party=1;
    const char *dir=getenv("OSO_DIR");
    char path[4096], extra;
    unsigned n;
    FILE *f;
    if (seat || !dir || !*dir || strlen(dir)+sizeof("/party.txt")>sizeof(path)) return 1;
    snprintf(path,sizeof(path),"%s/party.txt",dir);
    f=fopen(path,"rb");
    if (f) {
        if (fscanf(f,"%u %c",&n,&extra)==1 && n>=1 && n<=4) party=n;
        fclose(f);
    }
    return party;
}
/* Only the dedicated host waits. The relay continues processing controls
 * and PAUSE heartbeats, so a client can resume even after a long pause. */
static void oso_wait_for_party(ULONGLONG *start)
{
    const char *dir=getenv("OSO_DIR"), *stop=getenv("OSO_STOP");
    char path[4096];
    ULONGLONG since=0;
    if (seat || !dir || !*dir || !getenv("OSO_PLAYERS") ||
        strlen(dir)+sizeof("/paused.txt")>sizeof(path)) return;
    snprintf(path,sizeof(path),"%s/paused.txt",dir);
    for (;;) {
        FILE *f=fopen(path,"rb");
        int paused=0;
        if (f) { paused=fgetc(f)=='1'; fclose(f); }
        if (!paused || (stop && *stop && GetFileAttributesA(stop)!=INVALID_FILE_ATTRIBUTES)) break;
        if (!since) since=GetTickCount64();
        Sleep(16);
    }
    if (since) *start+=GetTickCount64()-since;
}
/* The relay removes only fully consumed segments. A stalled reader must
 * never cause a live file to be reused. Shutdown interrupts backpressure. */
int oso_world_slot_ready(unsigned long segment)
{
    const char *dir=getenv("OSO_DIR"), *stop=getenv("OSO_STOP");
    char path[4096];
    int len;
    if (segment < 8ul) return 1;
    if (!dir || !*dir) return -1;
    len=snprintf(path,sizeof path,"%s/world-ring/%lu.txt",dir,segment-8ul);
    if (len<=0 || len>=(int)sizeof path) return -1;
    for (;;) {
        DWORD attr=GetFileAttributesA(path);
        if (attr==INVALID_FILE_ATTRIBUTES) {
            DWORD error=GetLastError();
            if (error==ERROR_FILE_NOT_FOUND) return 1;
            if (error!=ERROR_SHARING_VIOLATION && error!=ERROR_ACCESS_DENIED) return -1;
        }
        if (stop && *stop && GetFileAttributesA(stop)!=INVALID_FILE_ATTRIBUTES) return 0;
        Sleep(10);
    }
}

void oso_pace(void)
{
    static int enabled = -1;
    static ULONGLONG start, frames;
    ULONGLONG now, due;
    if (enabled < 0) {
        const char *s = getenv("OSO_PACE");
        enabled = s && !strcmp(s,"1");
    }
    if (!enabled) return;
    if (!start) start = GetTickCount64();
    oso_wait_for_party(&start);
    now = GetTickCount64();
    due = start + (++frames * 1000 / 60);
    if (due > now) Sleep((DWORD)(due-now));
    else if (now - due > 100) { start = now; frames = 0; }
}
/* Only the relay assigns the requester. The destination is a seat and its
 * current generation. Neither a client position nor a health value travels. */
static struct {
    unsigned long visit,epoch,tick,generation;
    unsigned target;
    DWORD started;
    int waiting,unsent_tail,local;
    unsigned long requester,placed;
    DWORD submitted;
    uint64_t actor;
    const char *notice;
} oso_rescue;

static int oso_rescue_owner(void)
{
    return seat>=1 && seat<=4 && seat==oso_rescue.local && level_start &&
        level_start==oso_rescue.visit && motion_epoch==oso_rescue.epoch &&
        oso_rescue.requester && guest_leases[seat-1]==oso_rescue.requester;
}

/* Positive canonical uint32 fields only. An overflowing decimal must
 * never alias the current request or authorize an earlier placement. */
static int oso_rescue_number(const char **cursor,unsigned long *out)
{
    const char *p=*cursor;
    unsigned long value=0;
    if (*p<'1' || *p>'9') return 0;
    do {
        unsigned d=(unsigned)(*p++-'0');
        if (value>(UINT32_MAX-d)/10u) return 0;
        value=value*10u+d;
    } while (*p>='0' && *p<='9');
    *cursor=p;
    *out=value;
    return 1;
}

#ifdef OSO_CONTACT_GUEST
void oso_rescue_camera_exit(void)
{
    /* A native teardown can precede both the reply and the next LEVEL. */
    oso_rescue.actor=0;
    oso_rescue.placed=0;
}

unsigned long oso_rescue_camera_take(unsigned local,uint64_t actor)
{
    unsigned long at=oso_rescue.placed;
    if (!at) return 0;
    if (!oso_rescue_owner() || !oso_rescue.actor ||
        (local && (local!=(unsigned)seat || actor!=oso_rescue.actor)) ||
        GetTickCount()-oso_rescue.submitted>3000u) {
        oso_rescue.placed=0;
        return 0;
    }
    if (!local || world_tick<at || incoming!=world_tick || !oso_guest_return_pair(world_tick) ||
        (dead & (1u<<(seat-1))) || oso_local_menu_open()) return 0;
    oso_rescue.placed=0;
    return at;
}
#endif

static void oso_rescue_status(const char *text)
{
    oso_rescue.waiting=0;
    oso_rescue.notice=text;
    oso_rescue.started=GetTickCount();
}

const char *oso_rescue_notice(void)
{
    if (oso_rescue.waiting==1) return "/C:RESUME TO MOVE";
    if (oso_rescue.waiting==2) return "/C:CHECKING SAFE GROUND";
    return GetTickCount()-oso_rescue.started<4000u ? oso_rescue.notice : NULL;
}

unsigned long oso_rescue_generation(unsigned who)
{
    return who>=1 && who<=4 && who!=(unsigned)seat && paired &&
        (oso_roster() & ~dead & (1u<<(who-1))) ? guest_leases[who-1] : 0;
}

static int oso_rescue_allowed(unsigned target,unsigned long generation)
{
    return seat>=1 && seat<=4 && paired && level_start && world_tick &&
        !retry.slot && !restarting && !level_change && !roster_pending &&
        guest_leases[seat-1] && timed_input && ticket[0] && !gate_held &&
        !oso_completed() && !oso_scene_active() && !current_vehicle.phase &&
        (oso_roster() & ~dead & (1u<<(seat-1))) &&
        (target ? generation && generation==oso_rescue_generation(target) : !generation);
}

void oso_request_rescue(unsigned target,unsigned long generation)
{
    if (oso_rescue.waiting) return;
    oso_rescue.placed=0;
    if (!oso_local_menu_open() || !oso_rescue_allowed(target,generation)) {
        oso_rescue_status("/C:MOVE UNAVAILABLE");
        return;
    }
    oso_rescue.local=seat;
    oso_rescue.requester=guest_leases[seat-1];
#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_REGRESS)
    {
        extern uint64_t oso_actor_generation(int);
        oso_rescue.actor=oso_actor_generation(seat);
    }
#endif
    oso_rescue.visit=level_start;
    oso_rescue.epoch=motion_epoch;
    oso_rescue.target=target;
    oso_rescue.generation=generation;
    oso_rescue.waiting=1;
    oso_rescue.started=GetTickCount();
}

static void oso_queue_rescue(int menu)
{
    if (!oso_rescue.waiting) return;
    if (!oso_rescue_owner() ||
        !oso_rescue_allowed(oso_rescue.target,oso_rescue.generation)) {
        oso_rescue_status("/C:MOVE CANCELLED");
        return;
    }
    if (oso_rescue.waiting==2) {
        if (GetTickCount()-oso_rescue.started>3000u)
            oso_rescue_status("/C:MOVE NOT CONFIRMED");
        return;
    }
    if (GetTickCount()-oso_rescue.started>30000u) {
        oso_rescue_status("/C:MOVE EXPIRED");
        return;
    }
    /* A request must follow the first post-menu input, even on a poll
     * that would otherwise send only a name change or a heartbeat. */
    if (menu || party_paused || pending>(int)sizeof tx-56 || input_focus.background ||
        pending<7 || memcmp(tx,"INPUTT ",7)) return;
    if (world_tick<=oso_rescue.tick) return; /* one request per source tick */
    oso_rescue.unsent_tail=pending;
    oso_rescue.tick=world_tick;
    oso_rescue.waiting=2;
    oso_rescue.started=GetTickCount();
    oso_rescue.submitted=oso_rescue.started;
    /* Stay inside the reserved 56 bytes even at maximum field widths.
     * The optional subscription retires with an unsent P535 request. */
    pending+=snprintf(tx+pending,sizeof tx-pending,
#ifdef OSO_CONTACT_GUEST
        "PLACED1\n"
#endif
        "RESCUE %lu %lu %u %lu\n",
        level_start,world_tick,oso_rescue.target,oso_rescue.generation);
}


static void reset_connection(const char *msg)
{
    oso_lobby_status=(OsoLobbyStatus){0};
    lobby_command=NULL;
    if (prediction_log) { fclose(prediction_log); prediction_log=NULL; }
    if (history_log) { fclose(history_log); history_log=NULL; }
    if (correction_log) { fclose(correction_log); correction_log=NULL; }
    if (preview_log) { fclose(preview_log); preview_log=NULL; }
    preview_enabled=0;
    track_inputs=0;
    if (edge_log) { fclose(edge_log); edge_log=NULL; }
    prediction=(OsoInputTrace){0};
    jump_pace=(OsoJumpPace){0};
    if (sock != INVALID_SOCKET) closesocket(sock);
    sock = INVALID_SOCKET;
    status = msg;
    seat = connecting = used = pending = paired = 0;
#ifdef OSO_FIRE_RECEIVER
    fire_request_due=0;
#endif
#ifdef OSO_CONTACT_GUEST
    drop_request=0;
#endif
#ifdef OSO_CONTACT_GUEST
    pend_request=0;
#endif
    last_good=last_world=blocked_at=0;
    awaiting_control=blocked_write=device_neutral=0;
    input_bytes=0;
    input_write=OSO_UNSENT;
    memset(&oso_rescue,0,sizeof oso_rescue);
    memset(guest_leases,0,sizeof guest_leases);
    roster_seen=0;
    air_requested=air_owner=0;
    hud_air=next_air=(OsoHudAir){0};
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    guide_negotiated=0;
#endif
    package_ack=0;
    waiting_token=greeting_bytes=0;
    completed_tick=saved_tick=0;
    seq = tick = world_tick = incoming = control = roster = 0;
    platform_tick=next_platform_tick=0;
    current_vehicle=pending_vehicle=(OsoVehicleFrame){0};
    clear_movies();
    active_tick=active_mask=next_active=0;
    active_supported=party_paused=timed_input=0;
    heading_supported=control_heading=0;
    restarting=dead=seconds=next_dead=next_seconds=life_tick=0;
    world[0] = 0;
#ifdef OSO_CONTACT_GUEST
    partial_tick=0;
    cage_barrier=progress_closed=progress_terminal=progress_held=0;
    wipe_protocol=wipe_end=0;
#endif
    strcpy(level,"Morb_00");
    strcpy(level_request,level);
    level_start=level_change=has_entry=first_pair=0;
    scene_tick=next_scene=0;
    poll_token=0;
    vote_tick=vote_token=0;
    gate_tick=gate_held=next_gate=roster_pending=0;
    oso_scene_disconnect();
    oso_motion_reset();
    credit.tick=upcoming.tick=hp_tick=0;
    current_flags.tick=pending_flags.tick=0;
    opening_vote_token=current_cells.tick=pending_cells.tick=0;
    memset(names,0,sizeof(names));
    memset(&notices,0,sizeof(notices));
    memset(&current_extra,0,sizeof(current_extra));
    memset(&pending_extra,0,sizeof(pending_extra));
    dirty = 0;
}
/* A different lobby can reuse both the visit tick and the scene ID.
 * Automatic RESUME calls reset_connection directly and keeps this clock. */
static unsigned long vote_session;
unsigned long oso_vote_session(void) { return vote_session; }
static void close_session(const char *msg)
{
#ifdef OSO_CONTACT_GUEST
    pend_visit(0,0);
#endif
    ++vote_session;
    retry=(OsoRetry){0};
#ifdef RAYMAN2_ADVANCED_SETTINGS
    ending_retry.visit=0;
#endif
    memset(ticket,0,sizeof ticket);
    reset_connection(msg);
}
#ifdef RAYMAN2_ADVANCED_SETTINGS
extern int oso_ending_playback(int remember);

/* These full-map scenes open with the first visit token. End_10 is a
 * reviewed SCENE_TO_EXIT; only Staff_10 publishes a MOVIE companion. */
static int ending_pair(void)
{
    int maximum;
    return paired && seat>=2 && seat<=4 && guest_leases[seat-1] && !completed_tick &&
        !party_paused && !roster_pending && !level_change && level_start &&
        world_tick==incoming && active_tick==world_tick && life_tick==world_tick &&
        gate_tick==world_tick && !gate_held && scene_tick==world_tick &&
        next_scene==level_start && next_scene==oso_scene_id() &&
        !strchr(level_request,'$') && !(oso_dead()&(1u<<(seat-1))) &&
        oso_health(seat,&maximum)>0 &&
        (!_stricmp(level,"End_10") || (!_stricmp(level,"Staff_10") &&
            current_movie.tick==world_tick && current_movie.actor==17 &&
            current_movie.token==level_start && current_movie.start-level_start==1));
}

/* Keep no controls, votes or authority across the gap. RESUME rotates the
 * socket, while ACTIVE verifies this seat's stable owner at the relay. */
static void ending_loss(void)
{
    ending_retry.visit=0;
    if (!ticket[0] || !movie_source() || !ending_pair() || !oso_ending_playback(1)) return;
    ending_retry.visit=level_start;
    ending_retry.tick=world_tick;
    ending_retry.lost=GetTickCount();
    ending_retry.lease=guest_leases[seat-1];
    ending_retry.local=seat;
    ending_retry.staff=!_stricmp(level,"Staff_10");
    ending_retry.entry=has_entry;
    memcpy(ending_retry.ids,entry_ids,sizeof entry_ids);
}

/* One menu edge only. A supervisor handoff, even to another cinematic,
 * must take the normal load with its own entry bytes and native cast. */
static int ending_resume(void)
{
    return ending_retry.visit && ending_retry.visit==level_start &&
        ending_retry.local==seat && guest_leases[seat-1]>ending_retry.lease &&
        ending_retry.staff==!_stricmp(level,"Staff_10") &&
        ending_retry.entry==has_entry && !memcmp(ending_retry.ids,entry_ids,sizeof entry_ids) &&
        GetTickCount()-ending_retry.lost<=500u && world_tick>ending_retry.tick &&
        world_tick-ending_retry.tick<=30 && movie_source() && ending_pair() && oso_ending_playback(0);
}
#endif

static void lost_connection(const char *msg)
{
#ifdef RAYMAN2_ADVANCED_SETTINGS
    ending_loss();
#endif
    /* Only the direct, live visit is eligible. A new failure, load,
     * suffixed entry, wipe or missing scene falls back to normal reload. */
    ski_retry_visit=paired && !retry.slot && !restarting && !level_change &&
        !has_entry && !_stricmp(level_request,"Ski_60") && world_tick==scene_tick &&
        next_scene && next_scene==oso_scene_id() && !oso_team_wipe() &&
        !oso_link_stalled() && !gate_held && !party_paused ? level_start : 0;
    ski_retry_token=next_scene;
    if (completed_tick) {
        close_session("Campaign complete");
        return;
    }
    /* A claimed seat is recoverable while still waiting for the host to
     * start the engine or fill the party, before any snapshots exist. */
    if (seat && last_port && last_ip[0] && ticket[0])
        oso_retry_begin(&retry,(unsigned)seat,GetTickCount());
    if (retry.slot) input_focus.blocked|=control&16u;
    reset_connection(retry.slot ? "Reconnecting" : msg);
}
/* Only explicit menu exits take this path. Wait briefly for the relay
   to close after LEAVE, draining in-flight snapshots to avoid a reset. */
static void drain_leave(void)
{
    char packet[sizeof tx+6], discard[8192];
    /* A complete unsent gameplay line need not precede LEAVE. */
    int skip=input_write==OSO_UNSENT ? input_bytes : 0;
    if (input_write==OSO_RETIRED) return;
    int end=oso_rescue.unsent_tail ? oso_rescue.unsent_tail : pending;
    int total=oso_leave_packet(packet,sizeof packet,tx+skip,end-skip), offset=0;
    DWORD start=GetTickCount(), left;
    while (total && (left=oso_leave_remaining(start,GetTickCount()))!=0) {
        fd_set rd,wr;
        struct timeval tv={0,(long)left*1000};
        FD_ZERO(&rd); FD_SET(sock,&rd);
        FD_ZERO(&wr);
        if (offset<total) FD_SET(sock,&wr);
        if (select(0,&rd,offset<total ? &wr : NULL,NULL,&tv)<=0) break;
        if (offset<total && FD_ISSET(sock,&wr)) {
            if (input_write==OSO_PARTIAL && offset<input_bytes && GetTickCount()-input_captured>150u) break;
            int n=send(sock,packet+offset,total-offset,0);
            if (n>0) offset+=n;
            else if (!n || WSAGetLastError()!=WSAEWOULDBLOCK) break;
        }
        if (FD_ISSET(sock,&rd)) {
            int n=recv(sock,discard,sizeof discard,0);
            if (!n || (n<0 && WSAGetLastError()!=WSAEWOULDBLOCK)) break;
        }
    }
}
void oso_leave(void)
{
    if (seat && !connecting && sock!=INVALID_SOCKET && !waiting_token)
        drain_leave();
    close_session("Disconnected");
}
const char *oso_status(void) { return status; }
int oso_seat(void) { return seat; }
unsigned oso_roster(void) { return active_supported ? (active_mask & roster) : roster; }
#ifdef OSO_CONTACT_GUEST
int oso_water_roster_edge(unsigned long previous,unsigned occupied)
{
    unsigned mine=seat>=1 && seat<=4 ? 1u<<(seat-1) : 0;
    return previous && previous==oso_peer_from && (occupied&mine) &&
        !(occupied&~oso_peer_prior) && (oso_roster()&mine) &&
        paired && first_pair && active_supported && timed_input && ticket[0] && !progress_held &&
        roster_seen && roster==oso_peer_mask() && !retry.slot && !level_change &&
        !restarting && !party_paused && !gate_held && !dead && !completed_tick &&
        level_start && level_start==oso_scene_visit() && !_stricmp(level,"Water_10") &&
        oso_scene_current(world_tick) && !oso_scene_active() && !oso_link_stalled();
}
#endif
void oso_frame(void)
{
    /* A regression client must not burn its frame budget in the real-time
     * retry backoff while no socket exists. */
    if ((sock!=INVALID_SOCKET || retry.slot) && getenv("R2_REGRESS_OUT") && !getenv("OSO_DIR")) oso_pace();
    oso_poll();
}
int oso_pending(void) { return !seat && (sock!=INVALID_SOCKET || retry.slot); }

static const char *endpoint_error(int code)
{
    if (code==WSAECONNREFUSED) return "Refused - start server";
    if (code==WSAEHOSTUNREACH || code==WSAENETUNREACH) return "Unreachable - check IP or VPN";
    return "Failed - check IP and port";
}

static int open_connection(const char *ip, unsigned short port)
{
    WSADATA data;
    struct sockaddr_in addr;
    u_long nonblock = 1;
    int yes = 1;
    if (!started && WSAStartup(MAKEWORD(2,2),&data)) {
        status = "Network unavailable"; return 0;
    }
    started = 1;
    memset(&addr,0,sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (!ip || !port || strlen(ip)>=sizeof last_ip || InetPtonA(AF_INET,ip,&addr.sin_addr)!=1) {
        status = "Invalid IP or port"; return 0;
    }
    sock = socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if (sock == INVALID_SOCKET || ioctlsocket(sock,FIONBIO,&nonblock)) {
        lost_connection("Socket failed"); return 0;
    }
    setsockopt(sock,IPPROTO_TCP,TCP_NODELAY,(char *)&yes,sizeof(yes));
    connecting = connect(sock,(struct sockaddr *)&addr,sizeof(addr)) != 0;
    if (connecting) {
        int error=WSAGetLastError();
        if (error!=WSAEWOULDBLOCK) { lost_connection(endpoint_error(error)); return 0; }
    }
    since = last_packet = GetTickCount();
    /* Do not spend the silent-client compatibility delay on every join.
     * A retry may only present the held proof, never request a new slot. */
    greeting_bytes=snprintf(tx,sizeof tx,"%s%s%s%s\n",retry.slot ? "RESUME " : "JOIN",
                            retry.slot ? ticket : "",package_code[0] ? " 1 " : "",package_code);
#ifdef OSO_CONTACT_GUEST
    /* Negotiate before ID: even a split subscription can race a host frame. */
    if (retry.slot==1) tx[5]='1'; /* RESUM1 */
#endif
    sent = since - 50;
    status = retry.slot ? "Reconnecting" : "Connecting...";
    return 1;
}
int oso_join(const char *ip, unsigned short port)
{
    const char *code=getenv("OSO_COMPAT");
    oso_leave();
    package_code[0]=0;
#ifdef OSO_CONTACT_GUEST
    if (!code && !(getenv("R2_REGRESS_OUT") && ip && !strcmp(ip,"127.0.0.1"))) {
        status="Mod version unavailable";
        return 0;
    }
#endif
    if (code) {
        if (strlen(code)!=37 || code[12]!='-' || strspn(code,"0123456789abcdef")!=12 ||
            strspn(code+13,"0123456789abcdef")!=24) {
            status="Invalid code - run Setup";
            return 0;
        }
        memcpy(package_code,code,sizeof package_code);
    }
    if (!open_connection(ip,port)) return 0;
    strcpy(last_ip,ip);
    last_port=port;
    return 1;
}

static void trace_roster(void)
{
    const char *path = getenv("OSO_NET_LOG");
    if (path && getenv("R2_REGRESS_OUT")) {
        FILE *out=fopen(path,"a");
        if (out) {
            fprintf(out,"ROSTER %d %u [%s] [%s]\n",seat,roster,oso_name(1),oso_name(2));
            fclose(out);
        }
    }
}
static int running_clip(unsigned anim)
{
    return (anim>>16)==2 && (anim&65535u);
}

/* Observe every committed pair, not just the two endpoints. A reset
   anywhere in the read, a bend, height change or new press vetoes it. */
static void burst_frame(unsigned anim)
{
    if (!burst.actor) return;
    float x=preview.host[0]-burst.last[0], y=preview.host[1]-burst.last[1];
    float length2=x*x+y*y;
    float dot=x*burst.first_x+y*burst.first_y;
    float first2=burst.first_x*burst.first_x+burst.first_y*burst.first_y;
    if (burst.shown || burst.count>=6 || !running_clip(anim) || !preview.tick ||
        preview.epoch!=burst.epoch || preview.tick!=burst.tick+1 ||
        (preview.ack.mask && preview.ack.mask!=burst.mask) ||
        preview.host[2]!=burst.base[2] || !(length2>=0.01f && length2<=0.0324f) ||
        (burst.count && !(dot>0 && dot*dot>=0.94f*first2*length2))) {
        burst=(OsoGroundBurst){0};
        return;
    }
    if (!burst.count) { burst.first_x=x; burst.first_y=y; }
    burst.count++;
    burst.mask=preview.ack.mask;
    burst.tick=preview.tick;
    burst.x=x;
    burst.y=y;
    memcpy(burst.last,preview.host,sizeof burst.last);
}

/* A late fall can exceed prediction's .25 single or .50 aggregate
   reset. Keep those resets intact. Independently check every WORLD
   including its receipt; reject bends, interruptions and landings. */
static void trail_frame(unsigned anim,unsigned mask,const OsoSentInput *match)
{
    if (!trail.actor) return;
    float *d=trail.segment, prior=d[2];
    for (unsigned i=0;i<3;i++) d[i]=trail.last[i]-history.position[i];
    if (match && match->seq>trail.ack.seq && match->step>=trail.ack.step)
        trail.ack=*match;
    /* The ordinary four-frame limit still applies without a measured
       read stall. A longer batch needs one empty placement per missed
       poll, an advancing receipt and a fresh pre-stall anchor. */
    if (trail.count>=7 || (trail.count>=4 && trail.count>trail.empty) ||
        mask || trail.ack.mask || trail.ack.seq!=sampled_seq ||
        history.epoch!=trail.epoch || history.tick!=trail.tick+1 ||
        trail.ack.tick<history.since || trail.ack.tick>=history.tick ||
        history.tick-trail.ack.tick>45u || (anim>>16)!=8 || !(anim&65535u) ||
        !(d[0]*d[0]+d[1]*d[1]<=0.0001f && d[2]>=0.10f && d[2]<=0.32f) ||
        (trail.count && !(d[2]>=prior && d[2]-prior<=0.016f))) {
        trail=(OsoFallTrail){0};
        return;
    }
    if (trail.settling && (trail.count || !(d[2]>=prior && d[2]-prior<=0.016f)))
        trail.settling=0;
    trail.fraction=0;
    trail.tick=history.tick;
    ++trail.count;
    memcpy(trail.last,history.position,sizeof trail.last);
}

static int trail_current(void)
{
    return trail.actor && trail.epoch==motion_epoch && trail.tick==world_tick &&
           trail.ack.seq==sampled_seq && !control && device_neutral && !prediction.remaining;
}

static void place_trail(const void *actor,uint64_t generation,const float before[3])
{
    int continuing=trail_current();
    OsoSentInput ack=continuing ? trail.ack : preview.ack;
    DWORD now=GetTickCount();
    float fraction=0;
    unsigned settling=0;
    const char *tag="TRAIL";
    if (!actor || !generation || !oso_local_point(before) || control || !device_neutral ||
        prediction.remaining || prediction.epoch!=motion_epoch || awaiting_control ||
        (motion.anim[seat-1]>>16)!=8 || !oso_preview_jump(motion.anim[seat-1]) ||
        !ack.seq || ack.mask || ack.seq!=sampled_seq || prediction.step<=ack.step ||
        prediction.step-ack.step>OSO_PREVIEW_STEPS ||
        prediction.latest-ack.seq!=history.count) goto discard;
    for (unsigned i=0;i<history.count;i++)
        if (history.inputs[i].mask || history.inputs[i].seq!=ack.seq+i+1) goto discard;
    if (continuing) {
        float dx=before[0]-trail.base[0], dy=before[1]-trail.base[1];
        float dz=trail.base[2]-before[2], drop=trail.base[2]-trail.last[2];
        if (actor!=trail.actor || generation!=trail.generation || trail.step+1!=prediction.step ||
            now-trail.at>150u || !(dx*dx+dy*dy<=0.0001f && dz>0 && dz<=0.25f)) goto discard;
        if (trail.count>4 && (trail.count!=trail.empty+1 || now-trail.received>150u ||
                             ack.seq<=trail.placed_seq || drop<=0.50f)) goto discard;
        if (trail.count==1 && trail.settling) {
            /* Spend only the previous display's delay, on a fresh
               confirmed segment. No continuation on another burst,
               an empty poll, a slowdown or any cancelled placement. */
            float delay=trail.delay-fmaxf(0.002f,0.296f-trail.segment[2]);
            if (delay>=0.001f) {
                fraction=delay/trail.segment[2];
                settling=trail.settling-1;
                tag="SETTLE";
            }
        } else if (trail.count>=2 && drop>0.50f) {
            /* Reserve the last drop for a possible next delivery. For
               a two-frame burst keep the repayment plus one accelerating
               step within .32 + two .016 increments. Keep all splits
               inside the final delivered segment. */
            float delay=fminf(0.19f,0.5f*(drop-trail.segment[2]));
            if (trail.count==2) delay=fminf(delay,0.336f-trail.segment[2]);
            if (trail.count>4) {
                /* Reserve two .012 increments below the .32 segment
                   fence. Estimate room over four accelerating steps
                   at .012/step; never project a pose from that estimate. */
                float room=0;
                for (unsigned j=1;j<=4;++j)
                    room+=fmaxf(0,0.296f-trail.segment[2]-0.012f*j);
                if (room<0.001f) goto discard;
                delay=fminf(delay,room);
                settling=3;
            }
            fraction=fminf(0.8f,delay/trail.segment[2]);
        }
    } else {
        if (!preview.tick || !preview.airborne || preview.actor!=actor ||
            preview.generation!=generation || preview.step+1!=prediction.step) goto discard;
        memcpy(trail.last,preview.host,sizeof trail.last);
    }
    trail.settling=settling;
    trail.delay=trail.segment[2]*fraction;
    if (!continuing || trail.count) {
        trail.received=last_world;
        trail.empty=0;
    } else if (trail.empty<7) ++trail.empty;
    trail.placed_seq=ack.seq;
    trail.actor=actor;
    trail.generation=generation;
    trail.epoch=motion_epoch;
    trail.tick=world_tick;
    trail.step=prediction.step;
    trail.at=now;
    trail.ack=ack;
    trail.count=0;
    trail.fraction=fraction;
    memcpy(trail.base,trail.last,sizeof trail.base);
    if (fraction && preview_log) {
        fprintf(preview_log,"AIR_PREVIEW %lu %lu %lu %d %lu %lu 0 1 %lu %.9g %.9g 0 %s %.9g %.9g\n",
                motion_epoch,world_tick,prediction.step,seat,sampled_seq,ack.step,prediction.step,
                trail.segment[0]*fraction,trail.segment[1]*fraction,
                tag,trail.delay,-trail.segment[2]);
        fflush(preview_log);
    }
    return;
discard:
    trail=(OsoFallTrail){0};
}

/* The relay binds SAMPLE to this socket's lease. A resumed connection
   starts with a new trace and empty history, even on the same actor. */
static void observe_input_history(unsigned long n, unsigned blocked)
{
    OsoSentInput match;
    float xyz[3];
    if (!track_inputs) return;
    if (!timed_input || !paired || input_focus.background || retry.slot || party_paused || level_change || restarting ||
        active_tick!=n || life_tick!=n || scene_tick!=n || gate_tick!=n || gate_held ||
        (dead & (1u<<(seat-1))) || oso_scene_active() || oso_local_menu_open() ||
        next_sample.tick!=n || motion.tick!=n || !oso_position(seat,xyz)) {
        oso_history_reset(&history);
        oso_preview_cancel();
        return;
    }
    unsigned removed=oso_history_frame(&history,motion_epoch,n,xyz,sampled_seq,
                                       motion.keys[seat-1],&match);
    if (preview_enabled) {
        unsigned anim=motion.anim[seat-1];
        if ((blocked&(1u<<(seat-1))) || oso_remote_scripted(anim)) oso_preview_cancel();
        else {
            oso_preview_frame(&preview,&history,sampled_seq,motion.keys[seat-1],
                              removed ? &match : NULL,anim);
            burst_frame(anim);
            trail_frame(anim,motion.keys[seat-1],removed ? &match : NULL);
        }
    }
    if (removed && history_log) {
        fprintf(history_log,"HISTORY %lu %lu %lu %lu %u %lu %d %u %u\n",
                match.seq,n,match.tick,match.step,match.mask,motion_epoch,seat,removed,history.count);
        fflush(history_log);
    }
}

int oso_preview_airborne(void) { return preview.airborne || trail.actor; }

static int preview_current(void)
{
    return preview_enabled && seat && paired && !input_focus.background && !retry.slot && !party_paused &&
           (scripted_guest || !InterlockedCompareExchange(&focus_flags,0,0)) &&
           !level_change && !restarting && !gate_held && !oso_scene_active() &&
           !oso_local_menu_open() && !(dead & (1u<<(seat-1))) &&
           history.tick==world_tick &&
           oso_control_source(world_tick,GetTickCount(),last_world);
}

int oso_preview_ready(void)
{
    return preview_current() && (trail_current() ||
           (preview.tick && preview.tick==world_tick &&
            preview.epoch==motion_epoch && preview.ack.seq==sampled_seq));
}

/* Late in the receipt window a saturated lead can disappear in one step.
   Limit only an already accepted, continuously moving ground preview. */
static int limit_delayed_walk(OsoPreview *p, const OsoInputHistory *h,
                              const OsoInputTrace *t, float px, float py, float hx, float hy)
{
    if (p->airborne || !p->continuous || p->braking || t->step!=p->step ||
        p->step-p->ack.step<=OSO_PREVIEW_STEPS/2 || !oso_preview_pending(p,h,t,p->mask))
        return 0;
    OsoLocalDelta d=p->deltas[p->count-1];
    if (d.x*px+d.y*py<=0 || d.x*p->x+d.y*p->y<=0) return 0;
    /* Ease a large existing lead down by quarters. Budget growth from
       the last native step, accounting for progress along the old lead. */
    float previous=sqrtf(px*px+py*py);
    float speed=sqrtf(d.x*d.x+d.y*d.y);
    float along=(px*hx+py*hy)/previous;
    float growth=previous+speed-0.5f*along;
    float cap=previous*0.75f;
    if (cap<0.25f) cap=0.25f;
    if (cap>growth) cap=growth;
    if (cap<0.125f) cap=0.125f;
    /* Limit about the midpoint of the two placements, so the carry's
       half host step still cancels lateral motion. Give opposing host
       travel only half that weight; it adds to the expiry correction. */
    float share=along<0 ? 0.25f : 0.5f;
    float x=p->x+hx*share,y=p->y+hy*share;
    float length=sqrtf(x*x+y*y);
    if (length<=cap) return 0;
    x=x*(cap/length)-hx*share;
    y=y*(cap/length)-hy*share;
    oso_preview_limit(&x,&y);
    float a=x*p->x+y*p->y, old=p->x*p->x+p->y*p->y, left=x*x+y*y;
    /* Only shorten, within the same 30-degree cone as release. */
    if (!(left<old && left>0.000004f && a>0 && a*a>=0.75f*old*left && x*d.x+y*d.y>0))
        return 0;
    p->x=x;
    p->y=y;
    return 1;
}

/* A heartbeat captures input AFTER its native step. Replay only whole
   intervals of still-pending writes inside this uninterrupted path. Give
   each command one measured step, not extra influence for socket delay. */
static int replay_delayed_walk(OsoPreview *p, const OsoInputHistory *h,
                               const OsoInputTrace *t, unsigned anim, unsigned heading,
                               float hx, float hy)
{
    unsigned clip=anim>>16;
    if (p->airborne || !p->continuous || p->braking || !(anim&65535u) ||
        (clip>3 && clip!=12 && clip!=159) || !heading || heading>65536u ||
        t->step!=p->step || p->step-p->ack.step!=OSO_PREVIEW_STEPS ||
        p->x*hx+p->y*hy>0 ||
        h->count<2 || h->inputs[0].mask!=p->mask || !oso_preview_pending(p,h,t,p->mask))
        return 0;
    const OsoLocalDelta *last=&p->deltas[p->count-1];
    float speed2=last->x*last->x+last->y*last->y;
    float x=0,y=0;
    unsigned long first=p->deltas[0].step;
    if (speed2<=0.000004f || first+p->count-1!=p->step || first<=p->ack.step) return 0;
    for (unsigned i=0;i<h->count;++i) {
        unsigned axis=h->inputs[i].heading;
        /* One-based, wrapping 16-bit turns. Reject a missing camera or a
           swing over 30 degrees even when inertia hides it in the deltas. */
        if (!axis || axis>65536u || ((axis-heading+5461u)&65535u)>10922u) return 0;
        unsigned long start=h->inputs[i].step;
        unsigned long end=i+1<h->count ? h->inputs[i+1].step : p->step;
        if (start<first) continue; /* receipt or a path reset cut this command */
        if (start>=end) return 0;
        float u=0,v=0;
        for (unsigned long j=start;j<end;++j) {
            const OsoLocalDelta *d=&p->deltas[j+1-first];
            float along=d->x*last->x+d->y*last->y;
            float length=d->x*d->x+d->y*d->y;
            /* Equal keys are not equal travel after a camera turn or contact. */
            if (d->step!=j+1 || length<=0.000004f || along<=0 ||
                along*along<0.75f*speed2*length) return 0;
            u+=d->x;
            v+=d->y;
        }
        /* Each newer command halves the older contribution. */
        x=x*0.5f+u/(end-start);
        y=y*0.5f+v/(end-start);
    }
    /* Blend the replay with the world-space correction only if shorter. */
    float dot=x*p->x+y*p->y, old=p->x*p->x+p->y*p->y, sum=x*x+y*y;
    if (!(dot>0 && dot*dot>=0.75f*sum*old && sum<old)) return 0;
    p->x=(p->x+x)*0.5f;
    p->y=(p->y+y)*0.5f;
    oso_preview_limit(&p->x,&p->y);
    return 1;
}

static int walk_aligned(float x, float y, float hx, float hy)
{
    float dot=x*hx+y*hy;
    return dot>0 && dot*dot>=0.75f*(x*x+y*y)*(hx*hx+hy*hy);
}

/* A burst can overtake the last visible point plus this native step.
   The ordinary carry then drops out, leaving half the entire pending
   path on top of the burst. Spend the host's forward progress first,
   even when the path bends. Never extend an accepted lead. */
static int pace_walk(OsoPreview *p, unsigned anim, unsigned long previous_tick, int flat,
                     float px, float py, float hx, float hy)
{
    unsigned clip=anim>>16;
    unsigned long elapsed=p->tick-previous_tick;
    if (!previous_tick || p->airborne || p->braking || p->count<2 ||
        !(anim&65535u) || (clip>3 && clip!=12 && clip!=159) || !p->ack.mask ||
        !oso_walk_mask(p->ack.mask|p->mask) || px*px+py*py<=0.000001f) return 0;
    const OsoLocalDelta *d=&p->deltas[p->count-1];
    float x=p->x,y=p->y;
    float speed2=d->x*d->x+d->y*d->y;
    if (speed2<=0.000016f || d->x*x+d->y*y<=0 || px*x+py*y<=0) return 0;
    /* A larger batch normally gets no pacing. Only shorten a fresh
       half-path lead after an overtake: a recent run command must
       reference the last displayed WORLD and retain its full path. The
       ordinary step and aggregate warp checks have already passed. */
    if (elapsed>4) {
        if (elapsed>7 || !flat || clip!=2 || p->continuous ||
            p->ack.mask!=p->mask || p->ack.tick!=previous_tick || p->step-p->ack.step>=elapsed ||
            p->count!=p->step-p->ack.step || (px+d->x-hx)*x+(py+d->y-hy)*y>0 ||
            hx*hx+hy*hy<=0.16f || speed2<0.01f || speed2>0.0324f ||
            !walk_aligned(px,py,hx,hy) || !walk_aligned(d->x,d->y,hx,hy) ||
            !walk_aligned(x,y,hx,hy)) return 0;
        for (unsigned i=0;i<p->count;++i)
            if (p->deltas[i].mask!=p->mask) return 0;
    }
    /* With no new WORLD, only pace a continuous confirmed run. Spend
       half a native step so a short gap doesn't saturate the lead. */
    int repeated=previous_tick==p->tick;
    if (repeated ? (clip!=2 || !p->continuous) : hx*x+hy*y<=0) return 0;
    float length=sqrtf(x*x+y*y);
    float prior=((px-hx)*x+(py-hy)*y)/length;
    float cap=prior+(repeated ? 0.5f : 1.0f)*(d->x*x+d->y*y)/length;
    /* Preserve half a step of response. Reserve half a step of a
       three-step heartbeat for catch-up; ease continuous corrections. */
    float speed=sqrtf(speed2);
    if (cap<0.5f*speed) cap=0.5f*speed;
    if (cap>2.5f*speed) cap=2.5f*speed;
    if (cap<prior) cap=prior;
    if (length<=cap+0.001f) return 0;
    if (p->continuous) cap+=(length-cap)*0.25f;
    float u=x/length,v=y/length;
    x=u*cap;
    y=v*cap;
    /* A radial correction alone can erase steering across the old path.
       Keep half the lateral part of the world-space carry if it turns
       toward the native step, within the release cone and original lead. */
    float side=((py+d->y-hy)*u-(px+d->x-hx)*v)*0.5f;
    float across=(d->y*u-d->x*v)*0.5f;
    if (side*across>0) {
        float bound=fminf(0.5f*cap,length-cap);
        side=copysignf(fminf(bound,fminf(fabsf(side),fabsf(across))),side);
        x-=v*side;
        y+=u*side;
    }
    /* A bend can make the displayed and native directions differ.
       Keep enough lead to avoid stepping backwards along native travel. */
    float along=x*d->x+y*d->y, needed=(px-hx)*d->x+(py-hy)*d->y;
    if (along<=0.000001f) return 0;
    if (needed>along) {
        x*=needed/along;
        y*=needed/along;
    }
    if (x*x+y*y>=(length-0.0005f)*(length-0.0005f)) return 0;
    oso_preview_limit(&x,&y);
    if (x*d->x+y*d->y<needed-0.000001f) return 0;
    p->x=x;
    p->y=y;
    return 1;
}

/* A host crossing the native path can leave a full lead to lose on
   release. Use the delayed-walk radius when travel differs by at least
   60 degrees. Halve it before expiry only if the host timeline has
   aged too; a stalled read can be followed by a large forward burst. */
static int taper_walk(OsoPreview *p, const OsoInputHistory *h,
                      const OsoInputTrace *t, unsigned anim,
                      float px, float py, float hx, float hy)
{
    unsigned clip=anim>>16;
    if (p->airborne || !p->continuous || p->braking || p->count<2 ||
        !(anim&65535u) || (clip>3 && clip!=12 && clip!=159) ||
        t->step!=p->step || !oso_preview_pending(p,h,t,p->mask)) return 0;
    const OsoLocalDelta *d=p->deltas+p->count-1;
    float speed2=d->x*d->x+d->y*d->y;
    float along=hx*d->x+hy*d->y;
    float projected=d->x*p->x+d->y*p->y;
    if (speed2<=0.000016f || projected<=0.000001f) return 0;
    int last=p->step-p->ack.step==OSO_PREVIEW_STEPS && h->count>=2 &&
             p->tick-p->ack.tick>=OSO_PREVIEW_STEPS*3/4;
    float host2=hx*hx+hy*hy;
    if (!last && (host2<=0.000016f || (along*along>0.25f*speed2*host2 && along>0))) return 0;
    float size=sqrtf(p->x*p->x+p->y*p->y);
    float previous=sqrtf(px*px+py*py);
    float cap=last ? fmaxf(0.125f,previous*0.5f) : fmaxf(0.25f,previous*0.75f);
    /* Before expiry don't introduce backwards travel along the path. */
    if (!last) {
        float needed=(px-hx)*d->x+(py-hy)*d->y;
        if (needed>=projected) return 0;
        cap=fmaxf(cap,size*needed/projected);
    }
    if (size<=cap+0.001f) return 0;
    p->x*=cap/size;
    p->y*=cap/size;
    return 1;
}

/* A rising burst can cover more than either measured step. Adding a
   fresh half-step on top makes its removal visible as a dip on the next
   poll. Debit the excess at the same half weight as the ordinary lead.
   Keep at least a quarter of that lead and never cross visibility. */
static int pace_ascent(OsoPreview *p, float base_z, float native_z)
{
    if (!p->airborne || p->rise<=0 || p->z<=0.008f) return 0;
    float host=p->host[2]-base_z;
    float excess=host-fmaxf(p->rise,native_z-base_z);
    if (excess<=0.002f) return 0;
    p->z=fmaxf(p->z*0.25f,p->z-excess*0.5f);
    return 1;
}

/* Only while already neutral and stopped or coasting slowly along the
   path. Debit at most half the final segment for one placement.
   The usual preview step still runs, including its aggregate warp reset. */
static void place_burst(const void *actor, uint64_t generation, const float before[3])
{
    OsoGroundBurst prior=burst;
    burst=(OsoGroundBurst){0};
    if (!actor || !generation || !oso_local_point(before) || control || !device_neutral ||
        awaiting_control || prediction.remaining || prediction.epoch!=motion_epoch ||
        preview.airborne || preview.mask || preview.braking || preview_tick ||
        !running_clip(motion.anim[seat-1]) || prediction.step<=preview.ack.step ||
        prediction.step-preview.ack.step>OSO_PREVIEW_STEPS+1 ||
        (preview.actor && (preview.actor!=actor || preview.generation!=generation ||
                           preview.step+1!=prediction.step))) return;
    unsigned mask=preview.ack.mask;
    if (prediction.latest-sampled_seq!=history.count) return;
    for (unsigned i=0;i<history.count;i++) {
        const OsoSentInput *entry=history.inputs+i;
        if (entry->seq!=sampled_seq+i+1 || (entry->mask && entry->mask!=mask)) return;
        mask=entry->mask;
    }
    burst.actor=actor;
    burst.generation=generation;
    burst.epoch=motion_epoch;
    burst.tick=world_tick;
    burst.step=prediction.step;
    burst.at=GetTickCount();
    burst.seq=sampled_seq;
    burst.mask=preview.ack.mask;
    memcpy(burst.base,preview.host,sizeof burst.base);
    memcpy(burst.last,preview.host,sizeof burst.last);
    /* A placement on the expiry step can be an exact starting point,
       but displaying anything still requires a current receipt. */
    if (prior.actor!=actor || prior.generation!=generation || prior.step+1!=burst.step ||
        prior.tick!=world_tick || prior.epoch!=motion_epoch || prior.count<3 ||
        prediction.step-preview.ack.step>OSO_PREVIEW_STEPS || burst.at-prior.at>150u ||
        before[2]!=prior.base[2]) return;
    float dx=before[0]-prior.base[0], dy=before[1]-prior.base[1];
    float speed2=dx*dx+dy*dy, length2=prior.x*prior.x+prior.y*prior.y;
    float along=dx*prior.x+dy*prior.y;
    if (speed2>0.00390625f || along<0 || along*along<0.75f*speed2*length2) return;
    /* A regular frame can follow immediately. Reserve a quarter of the
       remaining running-speed budget for acceleration on that frame. */
    float length=sqrtf(length2);
    float debit=fminf(0.5f*length,0.75f*(0.18f-length));
    if (debit<0.004f) return;
    float scale=-debit/length;
    burst.x=prior.x*scale;
    burst.y=prior.y*scale;
    burst.shown=1;
    if (preview_log) {
        fprintf(preview_log,"BURST %lu %lu %lu %d %lu %lu %.9g %.9g\n",
                motion_epoch,world_tick,prediction.step,seat,sampled_seq,preview.ack.step,
                burst.x,burst.y);
        fflush(preview_log);
    }
}

/* A late fall can hit the per-frame height limit on the next WORLD.
   The remaining display delay then adds to that entire drop. Split
   the burst after reserving 3/4 of its last segment for a following
   single update. At receipt expiry don't count on another fresh
   update: keep the original split for a possible empty poll. */
static int pace_descent(OsoPreview *p, unsigned anim, float base_z)
{
    if (!p->airborne || (anim>>16)!=8 || p->drop<=0 || p->z<=0.125f ||
        p->step-p->ack.step>=OSO_PREVIEW_STEPS ||
        p->ack.mask || control || !device_neutral || prediction.remaining) return 0;
    float fall=base_z-p->host[2];
    float cap=fmaxf(0.125f,0.5f*(fall-0.75f*p->drop));
    if (p->z<=cap+0.001f) return 0;
    p->z=cap;
    return 1;
}

void oso_preview_local(const void *actor, uint64_t generation, const float before[3])
{
    unsigned long previous_tick=preview_tick;
    if (!oso_preview_ready()) { oso_preview_cancel(); return; }
    place_trail(actor,generation,before);
    if (!preview.tick) {
        preview_tick=0;
        return;
    }
    place_burst(actor,generation,before);
    preview_tick=0;
    /* Retain the measured path but skip speculative carry during a delayed start. */
    if (oso_preview_waiting(&preview,&history,&prediction,control,motion.anim[seat-1],before))
        preview.x=preview.y=0;
    float px=preview.x,py=preview.y;
    float base_z=preview.base[2];
    float hx=preview.host[0]-preview.base[0],hy=preview.host[1]-preview.base[1];
    if (!oso_preview_step(&preview,actor,generation,prediction.step,control,before)) return;
    int ascent=pace_ascent(&preview,base_z,before[2]);
    int descent=pace_descent(&preview,motion.anim[seat-1],base_z);
    int limited=limit_delayed_walk(&preview,&history,&prediction,px,py,hx,hy);
    int replayed=replay_delayed_walk(&preview,&history,&prediction,motion.anim[seat-1],
                                     control_heading,hx,hy);
    int paced=!prediction.remaining &&
              pace_walk(&preview,motion.anim[seat-1],previous_tick,
                        before[2]==base_z && preview.host[2]==base_z,px,py,hx,hy);
    int tapered=taper_walk(&preview,&history,&prediction,motion.anim[seat-1],px,py,hx,hy);
    preview_tick=world_tick;
    if (preview_log && preview.braking) {
        fprintf(preview_log,"BRAKE %lu %lu %lu %d %lu %lu %.9g %.9g\n",
                motion_epoch,world_tick,prediction.step,seat,sampled_seq,preview.ack.step,
                preview.x,preview.y);
        fflush(preview_log);
        return;
    }
    if (preview_log) {
        fprintf(preview_log,"%s %lu %lu %lu %d %lu %lu %u %u %lu %.9g %.9g %u",
                preview.airborne ? "AIR_PREVIEW" : "PREVIEW",
                motion_epoch,world_tick,prediction.step,seat,sampled_seq,preview.ack.step,
                control,preview.count,preview.deltas[0].step,preview.x,preview.y,preview.continuous);
        if (limited) fputs(" LIMIT",preview_log);
        if (replayed) fputs(" REPLAY",preview_log);
        if (paced) fputs(" PACE",preview_log);
        if (tapered) fputs(" TAPER",preview_log);
        if (ascent) fputs(" ASCENT",preview_log);
        if (descent) fputs(" DESCENT",preview_log);
        if (preview.airborne) fprintf(preview_log," %.9g %.9g",preview.z,
                                     preview.drop>0 ? -preview.drop : preview.rise);
        fputc('\n',preview_log);
        fflush(preview_log);
    }
}

int oso_preview_offset(const void *actor, uint64_t generation, float *x, float *y,float *z)
{
    if (trail.fraction && trail.actor==actor && trail.generation==generation &&
        trail.step==prediction.step && trail_current() && preview_current() &&
        GetTickCount()-last_control<=150u) {
        *x=trail.segment[0]*trail.fraction;
        *y=trail.segment[1]*trail.fraction;
        *z=trail.segment[2]*trail.fraction;
        return 1;
    }
    if (burst.shown && burst.actor==actor && burst.generation==generation &&
        burst.tick==world_tick && burst.epoch==motion_epoch && burst.step==prediction.step &&
        burst.seq==sampled_seq && !control && device_neutral && !prediction.remaining &&
        preview_current() && GetTickCount()-last_control<=150u) {
        *x=burst.x; *y=burst.y; *z=0;
        return 1;
    }
    if (!preview_tick || preview_tick!=world_tick || preview.step!=prediction.step ||
        actor!=preview.actor || generation!=preview.generation || !oso_preview_ready() ||
        GetTickCount()-last_control>150u) return 0;
    *x=preview.x; *y=preview.y; *z=preview.z;
    return 1;
}

void oso_preview_report(int pass, float dx, float dy, float dz, int restored)
{
    if (!preview_log) return;
    if (oso_preview_airborne())
        fprintf(preview_log,"AIR_PRESENT %d %lu %.9g %.9g %.9g %d\n",
                pass,prediction.step,dx,dy,dz,restored);
    else fprintf(preview_log,"PRESENT %d %lu %.9g %.9g %d\n",pass,prediction.step,dx,dy,restored);
    fflush(preview_log);
}

/* Only measure the local actor after a complete, playable host update.
   Skip the first frame across a discontinuity and any pre-epoch receipt. */
int oso_measure_correction(void)
{
    return correction_log && paired && history.tick==world_tick && history.since<world_tick &&
           prediction.epoch==motion_epoch && sampled_seq && sampled_seq>=prediction.first &&
           sampled_seq<=prediction.latest;
}

void oso_log_correction(const float before[3], const float target[3], const float after[3],
                        int riding)
{
    if (!oso_measure_correction()) return;
    fprintf(correction_log,"CORRECTION %lu %lu %lu %d %lu %u %u %lu %u %d"
            " %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n",
            motion_epoch,world_tick,prediction.step,seat,sampled_seq,motion.keys[seat-1],
            control,prediction.latest,history.count,riding,
            before[0],before[1],before[2],target[0],target[1],target[2],after[0],after[1],after[2]);
    fflush(correction_log);
}

/* P404's expanded WORLD ring. Movie entries also carry the exact #57
 * identity; no wound request can read across one of those entries. */
enum { OSO_LEARN_WINDOW=9 };
typedef struct { const char *name; uint32_t keys[3]; } OsoCageMap;
static const OsoCageMap oso_cage_maps[]={
    {"Learn_10",{0x00000180u,0x00000000u,0x00000000u}},
    {"Learn_30",{0x00000600u,0x00000000u,0x00000000u}},
    {"Learn_31",{0x00000800u,0x00000000u,0x00000000u}},
    {"Bast_20",{0x00003000u,0x00000000u,0x00000000u}},
    {"Learn_60",{0x0000c000u,0x00000000u,0x00000000u}},
    {"Ski_10",{0x000f0000u,0x00000000u,0x00000000u}},
    {"Ski_60",{0x00100000u,0x00000000u,0x00000000u}},
    {"Chase_10",{0x03e00000u,0x00000000u,0x00000000u}},
    {"Chase_22",{0x0c000000u,0x00000000u,0x00000000u}},
    {"Water_10",{0x30000000u,0x00000000u,0x00000000u}},
    {"Rodeo_10",{0xc0000000u,0x00000001u,0x00000000u}},
    {"Rodeo_40",{0x00000000u,0x0000000eu,0x00000000u}},
    {"Rodeo_60",{0x00000000u,0x00000030u,0x00000000u}},
    {"GLob_30",{0x00000000u,0x000000c0u,0x00000000u}},
    {"GLob_20",{0x00000000u,0x00000300u,0x00000000u}},
    {"Whale_00",{0x00000000u,0x00000400u,0x00000000u}},
    {"Whale_05",{0x00000000u,0x00000800u,0x00000000u}},
    {"Whale_10",{0x00000000u,0x00003000u,0x00000000u}},
    {"Plum_20",{0x00000000u,0x0003c000u,0x00000000u}},
    {"Plum_00",{0x00000000u,0x001c0000u,0x00000000u}},
    {"Plum_10",{0x00000000u,0x00200000u,0x00000000u}},
    {"Cask_10",{0x00000000u,0x00c00000u,0x00000000u}},
    {"Cask_30",{0x00000000u,0x07000000u,0x00000000u}},
    {"Nave_10",{0x00000000u,0x38000000u,0x00000000u}},
    {"Nave_15",{0x00000000u,0xc0000000u,0x00000000u}},
    {"Nave_20",{0x00000000u,0x00000000u,0x00000001u}},
    {"Seat_11",{0x00000000u,0x00000000u,0x00000006u}},
    {"Earth_10",{0x00000000u,0x00000000u,0x00000018u}},
    {"Earth_20",{0x00000000u,0x00000000u,0x00000060u}},
    {"Earth_30",{0x00000000u,0x00000000u,0x00000380u}},
    {"Helic_10",{0x00000000u,0x00000000u,0x00000c00u}},
    {"Helic_20",{0x00000000u,0x00000000u,0x00003000u}},
    {"Morb_00",{0x00000000u,0x00000000u,0x00004000u}},
    {"Morb_10",{0x00000000u,0x00000000u,0x00078000u}},
    {"Morb_20",{0x00000000u,0x00000000u,0x00080000u}},
    {"Learn_40",{0x00000000u,0x00000000u,0x00300000u}},
    {"Ile_10",{0x00000000u,0x00000000u,0x00400000u}},
};
static struct {
    unsigned long last,visit,epoch;
    uint32_t lease;
    int player;
    unsigned count;
    const OsoCageMap *map; /* constant metadata only */
    struct {
        uint32_t owned[3];
        unsigned long token,grant;
        char text[sizeof world];
    } frame[OSO_LEARN_WINDOW];
} oso_learn_history;

#ifdef OSO_CONTACT_GUEST
#include "oso_cage_lums.h"
/* P560: a position is usable only inside a live Yellow award pair. Store
 * the binary32 words verbatim until the engine thread consumes that row. */
typedef struct {
    uint32_t first,count,item[10][5]; /* key, weight, x, y, z */
} OsoDropBatch;
static struct {
    unsigned long tick,visit,epoch;
    uint32_t lease;
    int player,sealed,platform;
    OsoDropBatch batch;
} drop_stage;
static unsigned long drop_visit,drop_first,drop_reject;
static char drop_map[sizeof level];

static void drop_clear(void)
{
    drop_reject=drop_stage.tick=0;
}

static void drop_level(unsigned long at)
{
    drop_clear();
    if (!retry.slot || at!=drop_visit || _stricmp(level,drop_map)) {
        drop_visit=drop_first=at;
        strcpy(drop_map,level);
    }
}

static void drop_begin(unsigned long at)
{
    drop_stage.tick=0;
    if (drop_request!=2 || !level_start || !motion_epoch || !first_pair ||
        at==drop_reject || at!=world_tick+1ul || seat<1 || seat>4 ||
        !guest_leases[seat-1] || !ticket[0] || waiting_token || retry.slot ||
        party_paused || restarting || level_change) return;
    drop_stage.tick=at;
    drop_stage.visit=level_start;
    drop_stage.epoch=motion_epoch;
    drop_stage.lease=guest_leases[seat-1];
    drop_stage.player=seat;
    drop_stage.sealed=drop_stage.platform=0;
    drop_stage.batch.count=0;
}

static int drop_word(const char **at,uint32_t *out)
{
    uint32_t bits=0;
    for (unsigned i=0;i<8;++i) {
        int c=*(*at)++;
        if (c>='0' && c<='9') c-='0';
        else if (c>='a' && c<='f') c=c-'a'+10;
        else return 0;
        bits=(bits<<4)|(unsigned)c;
    }
    *out=bits;
    return (bits&0x7fffffffu)<=0x49742400u;
}

static int drop_parse(const char *p,OsoDropBatch *b)
{
    uint32_t stamp,count;
    size_t len=strlen(level);
    if (strlen(p)>398) return 0;
    p+=6;
    if (*p=='0' || !oso_vehicle_uint(&p,10,&stamp)) return 0;
    if (stamp>incoming) drop_reject=stamp;
    if (!drop_stage.tick || stamp!=incoming || stamp!=drop_stage.tick ||
        stamp<=world_tick || b->count || *p++!=' ' || *p=='0' ||
        !oso_vehicle_uint(&p,10,&b->first) || b->first<level_start || b->first>stamp ||
        *p++!=' ' || !len || len>15 || _strnicmp(p,level,len) || p[len]!=' ') return 0;
    p+=len+1;
    if (*p=='0' || !oso_vehicle_uint(&p,2,&count) || count>10) return 0;
    for (unsigned i=0;i<count;++i) {
        uint32_t *v=b->item[i];
        if (*p++!=' ' || *p=='0' || !oso_vehicle_uint(&p,4,v) || v[0]>1400 ||
            *p++!=',' || (*p!='1' && *p!='5')) return 0;
        v[1]=(unsigned)(*p++-'0');
        if (v[1]!=oso_cage_lum_weight(level,v[0])) return 0;
        for (unsigned j=0;j<i;++j) if (b->item[j][0]==v[0]) return 0;
        for (unsigned j=2;j<5;++j)
            if (*p++!=',' || !drop_word(&p,v+j)) return 0;
    }
    if (*p) return 0;
    b->count=count;
    return 1;
}

/* Only one position line, immediately before the first WORLD/WREF attempt.
 * A failed decode, partial or duplicate cannot be repaired on this STATE. */
static int drop_before(const char *s)
{
    if (drop_stage.sealed) drop_stage.tick=0;
    if (!strncmp(s,"DROP1",5)) {
        if (s[5]!=' ' || !drop_parse(s,&drop_stage.batch)) drop_stage.tick=0;
        return 1;
    }
    if (drop_stage.tick) {
        if (!strncmp(s,"WORLD ",6) || !strncmp(s,"WREF ",5)) drop_stage.sealed=1;
        else if (!drop_stage.batch.count && !drop_stage.platform && !strncmp(s,"PLATFORM ",9)) {
            const char *p=s+9;
            uint32_t at;
            if (!oso_vehicle_uint(&p,10,&at) || at!=incoming || *p!=' ') drop_stage.tick=0;
            drop_stage.platform=1;
        } else drop_stage.tick=0;
    }
    return 0;
}
#endif

/* P486: consecutive eligible pairs, including coalesced display ticks.
 * No wire change. Retain at most eight intervals and no actor pointers. */
enum { OSO_LUM_WINDOW=9 };
static struct {
    unsigned long last,visit,epoch;
    uint32_t lease;
    int player;
    unsigned count;
    struct {
        DWORD received;
        unsigned contacts,ordinal;
        int yellow;
        uint32_t bits[OSO_WORLD_CELLS];
        char reward[sizeof world];
#ifdef OSO_CONTACT_GUEST
        OsoDropBatch drop;
#endif
    } row[OSO_LUM_WINDOW];
} oso_lum_pairs;

static int oso_lum_pair_live(unsigned long at)
{
    return paired && seat>=1 && seat<=4 && at && at==world_tick && motion_epoch &&
        level_start && at>=level_start && level_start==oso_scene_visit() &&
        ticket[0] && roster_seen && !roster_pending && guest_leases[seat-1] && timed_input &&
        (active_mask&(1u<<(seat-1))) && !(dead&(1u<<(seat-1))) && !gate_held &&
        oso_scene_current(at) && !oso_scene_active() &&
        !current_movie.tick && credit.tick==at && current_flags.tick==at &&
        current_cells.tick==at && !level_change && !restarting && !party_paused &&
        !oso_reconnecting() && !oso_link_stalled() && !oso_completed() &&
        !oso_local_menu_open();
}

/* Read the live pair after polling. A first baseline can precede
 * last_good during receipt and have no audio history entry. */
int oso_learn_intro_released(unsigned long at)
{
    return at>level_start && incoming==at && !_stricmp(level,"Learn_10") &&
        oso_lum_pair_live(at) && oso_guest_return_pair(at) &&
        !retry.slot && !waiting_token && oso_vote_bit(1091) && !oso_vote_bit(1133);
}

#ifdef OSO_CONTACT_GUEST
static void drop_commit(unsigned long at)
{
    unsigned i=at%OSO_LUM_WINDOW;
    OsoDropBatch *b=&drop_stage.batch;
    if (drop_stage.tick!=at || !drop_stage.sealed || !b->count ||
        drop_stage.visit!=level_start || drop_stage.epoch!=motion_epoch ||
        drop_stage.player!=seat || drop_stage.lease!=guest_leases[seat-1] ||
        drop_request!=2 || b->first<drop_first) return;
    if (b->first>drop_first) {
        /* A new engine can keep the same LEVEL record. Its first observed
         * boundary is silent and retires older, still undisplayed positions. */
        drop_first=b->first;
        return;
    }
    if (b->first<at && oso_lum_pairs.row[i].reward[0])
        oso_lum_pairs.row[i].drop=*b;
}
#endif

static void oso_lum_commit(unsigned long at)
{
    unsigned i=at%OSO_LUM_WINDOW;
    /* Check pending stamps here only: they may already name the next
     * incomplete STATE when the display consumes the committed WORLD. */
    if (!oso_lum_pair_live(at) || active_tick!=at || life_tick!=at ||
        gate_tick!=at || scene_tick!=at || next_scene) {
        oso_lum_pairs.count=0;
        return;
    }
    if (at!=oso_lum_pairs.last+1ul || level_start!=oso_lum_pairs.visit ||
        motion_epoch!=oso_lum_pairs.epoch || seat!=oso_lum_pairs.player ||
        guest_leases[seat-1]!=oso_lum_pairs.lease)
        oso_lum_pairs.count=0;
    oso_lum_pairs.row[i].reward[0]=0;
#ifdef OSO_CONTACT_GUEST
    oso_lum_pairs.row[i].drop.count=0;
#endif
    if (oso_lum_pairs.count) {
        unsigned prev=oso_lum_pairs.last%OSO_LUM_WINDOW;
        if (credit.yellow>oso_lum_pairs.row[prev].yellow && credit.yellow>0 &&
            credit.lums>oso_lum_pairs.row[prev].contacts)
            memcpy(oso_lum_pairs.row[i].reward,world,strlen(world)+1);
    }
#ifdef OSO_CONTACT_GUEST
    drop_commit(at);
#endif
    oso_lum_pairs.last=at;
    oso_lum_pairs.visit=level_start;
    oso_lum_pairs.epoch=motion_epoch;
    oso_lum_pairs.player=seat;
    oso_lum_pairs.lease=guest_leases[seat-1];
    oso_lum_pairs.row[i].received=GetTickCount();
    oso_lum_pairs.row[i].contacts=credit.lums;
    oso_lum_pairs.row[i].ordinal=current_flags.value[2]; /* World[45] */
    oso_lum_pairs.row[i].yellow=credit.yellow;
    memcpy(oso_lum_pairs.row[i].bits,current_cells.value,sizeof current_cells.value);
    if (oso_lum_pairs.count<OSO_LUM_WINDOW) ++oso_lum_pairs.count;
}

/* Read only after oso_lum_pair validated this exact row on the game thread. */
const char *oso_lum_reward_line(unsigned long at)
{
    return oso_lum_pairs.row[at%OSO_LUM_WINDOW].reward;
}

/* Borrowed until next poll. Missing or blocked pairs break the whole run. */
const uint32_t *oso_lum_pair(unsigned long at,unsigned long through,
                             unsigned *contacts,unsigned *ordinal,int *yellow)
{
    unsigned i=at%OSO_LUM_WINDOW;
    if (!at || at>through || through!=oso_lum_pairs.last ||
        through-at>=oso_lum_pairs.count || !oso_lum_pair_live(through) ||
        level_start!=oso_lum_pairs.visit || motion_epoch!=oso_lum_pairs.epoch ||
        seat!=oso_lum_pairs.player || guest_leases[seat-1]!=oso_lum_pairs.lease ||
        GetTickCount()-oso_lum_pairs.row[i].received>250u) return NULL;
    *contacts=oso_lum_pairs.row[i].contacts;
    *ordinal=oso_lum_pairs.row[i].ordinal;
    *yellow=oso_lum_pairs.row[i].yellow;
    return oso_lum_pairs.row[i].bits;
}
#ifdef OSO_CONTACT_GUEST
/* Only called for P551 survivors. Never defer a lookup or retry a burst. */
unsigned oso_drop_take(unsigned long at,unsigned long through,uint32_t out[10][5])
{
    OsoDropBatch *b=&oso_lum_pairs.row[at%OSO_LUM_WINDOW].drop;
    unsigned contacts,ordinal,count=b->count;
    int yellow;
    if (!count || b->first!=drop_first || at<=b->first || drop_request!=2 ||
        !oso_lum_pair(at,through,&contacts,&ordinal,&yellow) ||
        !oso_lum_pair(at-1ul,through,&contacts,&ordinal,&yellow)) return 0;
    b->count=0;
    memcpy(out,b->item,count*sizeof *out);
    return count;
}
#endif

static void oso_learn_commit(unsigned long at)
{
    unsigned i=at%OSO_LEARN_WINDOW;
    unsigned long grant=0;
    if (!paired || seat<1 || seat>4 || !at || at!=world_tick || !motion_epoch ||
        !level_start || at<level_start ||
        !guest_leases[seat-1] || !timed_input || roster_pending ||
        active_tick!=at || !(active_mask&(1u<<(seat-1))) ||
        life_tick!=at || (dead&(1u<<(seat-1))) || gate_tick!=at || gate_held ||
        scene_tick!=at || !oso_scene_current(at) || level_start!=oso_scene_visit() ||
        current_cells.tick!=at || credit.tick!=at || level_change || restarting ||
        party_paused || oso_reconnecting() || oso_link_stalled() || oso_completed())
        goto reject;
    if (!oso_learn_history.map || _stricmp(level,oso_learn_history.map->name)) {
        oso_learn_history.count=0;
        oso_learn_history.map=NULL;
        for (unsigned j=0;j<sizeof oso_cage_maps/sizeof *oso_cage_maps;j++) {
            if (!_stricmp(level,oso_cage_maps[j].name)) {
                oso_learn_history.map=oso_cage_maps+j;
                break;
            }
        }
        if (!oso_learn_history.map) goto reject;
    }
    if (next_scene) {
        grant=oso_upper_movie_candidate(at,level_start);
        if (!grant) goto reject;
    } else if (oso_scene_active() || current_movie.tick) goto reject;
    if (at!=oso_learn_history.last+1ul || level_start!=oso_learn_history.visit ||
        motion_epoch!=oso_learn_history.epoch || seat!=oso_learn_history.player ||
        guest_leases[seat-1]!=oso_learn_history.lease)
        oso_learn_history.count=0;
    oso_learn_history.last=at;
    oso_learn_history.visit=level_start;
    oso_learn_history.epoch=motion_epoch;
    oso_learn_history.player=seat;
    oso_learn_history.lease=guest_leases[seat-1];
    memcpy(oso_learn_history.frame[i].owned,current_cells.value+26,
           sizeof oso_learn_history.frame[i].owned);
    oso_learn_history.frame[i].token=next_scene;
    oso_learn_history.frame[i].grant=grant;
    memcpy(oso_learn_history.frame[i].text,world,strlen(world)+1);
    if (oso_learn_history.count<OSO_LEARN_WINDOW) ++oso_learn_history.count;
    return;
reject:
    oso_learn_history.count=0;
}

/* grant=0 requests P404's unlocked, unowned history. For #64 require
 * the bit to rise on the removal, two unlocked rows, then only this movie. */
const char *oso_learn_world(unsigned long at,unsigned long through,unsigned long epoch,
                            int player,unsigned key,unsigned long grant)
{
    unsigned i=at%OSO_LEARN_WINDOW,word;
    uint32_t bit;
    int movie=grant && at>=grant+2ul;
    if (key<840 || key>919 || (grant && key!=841)) return NULL;
    word=(key-1u)/32u-26u;
    bit=1u<<((key-1u)%32u);
    if (!at || at>through || through!=world_tick || through!=oso_learn_history.last ||
        through-at>=oso_learn_history.count || !paired || player<1 || player>4 ||
        seat!=player || player!=oso_learn_history.player ||
        epoch!=motion_epoch || epoch!=oso_learn_history.epoch ||
        level_start!=oso_learn_history.visit || guest_leases[player-1]!=oso_learn_history.lease ||
        !oso_learn_history.map || _stricmp(level,oso_learn_history.map->name) ||
        !(oso_learn_history.map->keys[word]&bit) ||
        oso_learn_history.frame[i].token!=(movie ? current_movie.token : 0ul) ||
        oso_learn_history.frame[i].grant!=(movie ? grant : 0ul) ||
        !!(oso_learn_history.frame[i].owned[word]&bit)!=(grant && at>=grant))
        return NULL;
    return oso_learn_history.frame[i].text;
}

#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
/* Included in oso_net.c, after the socket, scene and motion state. */
#include "oso_guide_display.h"
#include "oso_scene.h"
extern uint64_t oso_guide_local_lease(int,unsigned long);
extern int oso_guide_world_valid(const char *,unsigned long,unsigned);

typedef struct {
    OsoGuideReceipt stage, current;
    uint32_t generation;
    int state, axes, received;
} OsoGuideWire;
static OsoGuideWire guide_wire;

void oso_guide_invalidate(void)
{
    guide_wire=(OsoGuideWire){0};
}

static int guide_shape(const OsoGuideDisplay *f)
{
    double v[9];
    int slot=oso_guide_token_slot(f->token);
    if (!f->tick || slot<0 || f->actor!=(unsigned)oso_guides[slot].actor ||
        (f->pose>>16)!=388 || !(f->pose&65535u) || (f->pose&65535u)>8) return 0;
    for (int i=0;i<6;i++) if (f->axes[i]<-32767) return 0;
    return oso_rotation_unpack(v,f->axes);
}

/* The sampler runs once in the complete/details branch of oso_entities.
 * The host process spans exactly one visit. No FILE or sample is retained. */
void oso_guide_display_put(FILE *out,const OsoGuideDisplay *sample)
{
    static uint32_t last;
    char row[96];
    const char *enabled=getenv("OSO_GUIDE_WIRE"),*map=getenv("OSO_EXPECT_MAP");
    const char *campaign=getenv("OSO_CAMPAIGN"),*details=getenv("OSO_INTERACTION_WIRE");
    if (!out || !sample || seat || !enabled || strcmp(enabled,"1") ||
        !map || _stricmp(map,"Learn_10") || !campaign || strcmp(campaign,"1") ||
        (details && !strcmp(details,"0"))) return;
    OsoGuideDisplay f=*sample;
    if (f.tick<=last || f.token!=oso_scene_id() || !guide_shape(&f)) return;
    int bytes=snprintf(row,sizeof row,"GUIDE %u %u %u %u %d %d %d %d %d %d\n",
        (unsigned)f.tick,(unsigned)f.token,(unsigned)f.actor,(unsigned)f.pose,
        f.axes[0],f.axes[1],f.axes[2],f.axes[3],f.axes[4],f.axes[5]);
    if (bytes>0 && bytes<(int)sizeof row) {
        last=f.tick;
        (void)fwrite(row,1,(size_t)bytes,out);
    }
}

/* Canonical ASCII. oso_ref_number checks the limit before multiply/add. */
static int guide_number(const char **p,uint32_t limit,uint32_t *value)
{
    return !(**p=='0' && (*p)[1]>='0' && (*p)[1]<='9') &&
        oso_ref_number(p,limit,value);
}

static int guide_parse(const char *p,OsoGuideDisplay *result)
{
    OsoGuideDisplay f={0};
    if (strncmp(p,"GUIDE ",6)) return 0;
    p+=6;
    if (!guide_number(&p,UINT32_MAX,&f.tick) || *p++!=' ' ||
        !guide_number(&p,UINT32_MAX,&f.token) || *p++!=' ' ||
        !guide_number(&p,UINT32_MAX,&f.actor) || *p++!=' ' ||
        !guide_number(&p,UINT32_MAX,&f.pose)) return 0;
    for (int i=0;i<6;i++) {
        uint32_t magnitude;
        if (*p++!=' ') return 0;
        int minus=*p=='-';
        if (minus) ++p;
        if (!guide_number(&p,32767,&magnitude) || (minus && !magnitude)) return 0;
        f.axes[i]=(short)(minus ? -(int)magnitude : (int)magnitude);
    }
    if (*p || !guide_shape(&f)) return 0;
    *result=f;
    return 1;
}

/* The relay generation and the engine's 64-bit actor lease are distinct.
 * Recheck both across a fragmented pair, even when the seat stays the same. */
static int guide_live(const OsoGuideReceipt *r)
{
    return guide_negotiated && (!package_code[0] || package_ack) &&
        seat>=1 && seat<=4 && seat==r->seat && paired && first_pair &&
        !retry.slot && ticket[0] && !waiting_token && timed_input && roster_seen &&
        !roster_pending && guest_leases[seat-1] && guide_wire.generation==guest_leases[seat-1] &&
        (oso_roster()&~(unsigned)dead&(1u<<(seat-1))) &&
        !level_change && !restarting && !completed_tick && !party_paused &&
        !gate_held && !oso_team_wipe() && !oso_local_menu_open() && !oso_link_stalled() &&
        !_stricmp(level,"Learn_10") && r->visit && r->visit==level_start &&
        r->visit==oso_scene_visit() && r->sample.tick>=r->visit &&
        r->epoch && r->epoch==motion_epoch && r->lease &&
        r->lease==oso_guide_local_lease(seat,motion_epoch);
}

static void guide_observe(void)
{
    OsoGuideReceipt *r=&guide_wire.current;
    if ((r->sample.tick && (!guide_live(r) || world_tick!=r->sample.tick ||
        oso_world_line()!=world || !oso_scene_current(world_tick) || oso_scene_id()!=r->sample.token)) ||
        (guide_wire.stage.sample.tick && !guide_live(&guide_wire.stage)))
        oso_guide_invalidate();
}

int oso_guide_display_get(OsoGuideReceipt *out)
{
    guide_observe();
    if (!out || !guide_wire.current.sample.tick) return 0;
    *out=guide_wire.current;
    return 1;
}

/* Observe only a SCENE that the normal parser is about to stage. The
 * provisional ownership proof here must still match at final acceptance. */
static void guide_scene(const char *s)
{
    const char *p=s+6;
    uint32_t at,id;
    oso_guide_invalidate();
    if (!guide_negotiated || !guide_number(&p,UINT32_MAX,&at) || *p++!=' ' ||
        !guide_number(&p,UINT32_MAX,&id) || *p || at<=incoming || at<=scene_tick || at==guide_reject_tick ||
        oso_guide_token_slot(id)<0 || seat<1 || seat>4 || _stricmp(level,"Learn_10")) return;
    OsoGuideReceipt *r=&guide_wire.stage;
    r->sample.tick=at;
    r->sample.token=id;
    r->visit=oso_scene_visit();
    r->epoch=motion_epoch;
    r->seat=seat;
    r->lease=oso_guide_local_lease(seat,motion_epoch);
    guide_wire.generation=guest_leases[seat-1];
    if (!guide_live(r)) oso_guide_invalidate();
}

/* This observer cannot commit or alter any other channel. A bad optional
 * record poisons the open pair; a later copy cannot repair it. */
static int guide_before(const char *s)
{
    OsoGuideReceipt *r=&guide_wire.stage;
    guide_observe();
    if (!strcmp(s,"GUIDE1 1")) {
        oso_guide_invalidate();
        guide_negotiated=timed_input && (!package_code[0] || package_ack);
        return 1;
    }
    if (!strncmp(s,"GUIDE",5)) {
        OsoGuideDisplay f;
        if (!guide_wire.state || guide_wire.received || !guide_parse(s,&f) ||
            f.tick!=incoming || f.tick<=world_tick || f.tick!=r->sample.tick ||
            f.token!=r->sample.token || f.tick!=scene_tick || f.token!=next_scene ||
            pending_movie.tick==f.tick) {
            uint32_t at;
            const char *p=s+5;
            /* An early companion cannot be repaired by a later copy. */
            if (*p++==' ' && guide_number(&p,UINT32_MAX,&at) && at>incoming)
                guide_reject_tick=at;
            oso_guide_invalidate();
        }
        else {
            r->sample=f;
            guide_wire.received=1;
        }
        return 1;
    }
    if (!strncmp(s,"SCENE ",6)) guide_scene(s);
    else if (!strncmp(s,"STATE ",6) || !strncmp(s,"PLATFORM ",9)) {
        int state=*s=='S';
        const char *p=s+(state ? 6 : 9);
        uint32_t at;
        if (!guide_number(&p,UINT32_MAX,&at) || *p!=' ' || at!=r->sample.tick ||
            (state ? guide_wire.state || at<=incoming :
             !guide_wire.state || at!=incoming || guide_wire.received || guide_wire.axes))
            oso_guide_invalidate();
        else if (state) guide_wire.state=1;
        else guide_wire.axes=1;
    } else if (!strncmp(s,"WORLD ",6) || !strncmp(s,"WREF ",5)) {
        const char *p=s+(s[1]=='O' ? 6 : 5);
        uint32_t at;
        if (!guide_wire.received || !guide_number(&p,UINT32_MAX,&at) || *p!=' ' ||
            at!=incoming || at!=r->sample.tick || at<=world_tick) oso_guide_invalidate();
    } else if ((!strncmp(s,"LIFE ",5) && guide_wire.current.sample.tick) ||
               !strncmp(s,"MOVIE ",6) || !strncmp(s,"LEVEL ",6) ||
               !strncmp(s,"COMPLETE ",9) || !strncmp(s,"PAUSE ",6) ||
               !strncmp(s,"GENERATIONS ",12) || !strncmp(s,"ROSTER ",7) ||
               guide_wire.received) oso_guide_invalidate();
    return 0;
}

static void guide_commit(unsigned long at,int accepted)
{
    OsoGuideReceipt r=guide_wire.stage;
    int ok=accepted && guide_wire.received && guide_live(&r) &&
        r.sample.tick==at && at==world_tick && at==scene_tick && at==incoming &&
        at==active_tick && at==life_tick && at==gate_tick && !next_gate &&
        (seat<=2 || (current_extra.tick==at && (current_extra.mask&(1u<<(seat-1))))) &&
        !current_movie.tick && oso_scene_current(at) && next_scene==r.sample.token &&
        oso_scene_id()==r.sample.token && guide_wire.axes==(platform_tick==at);
    if (ok && guide_wire.axes) {
        OsoRotation turns[OSO_PLATFORM_CAP];
        int count=oso_rotation_frame(oso_platform_frame(at),at,turns);
        if (!count) ok=0;
        for (int i=0;i<count;i++) if (turns[i].id==(long)r.sample.actor) ok=0;
    }
    if (ok) ok=oso_guide_world_valid(world,at,r.sample.actor);
    uint32_t generation=guide_wire.generation;
    oso_guide_invalidate();
    if (ok) {
        guide_wire.generation=generation;
        /* Latch from the local acceptance boundary after verifying that
         * ownership stayed unchanged since the newly staged scene. */
        guide_wire.current=(OsoGuideReceipt){r.sample,oso_scene_visit(),motion_epoch,seat,r.lease};
    }
}
#endif
#ifdef OSO_FIRE_RECEIVER
/* The 254-byte maximum initial request must drain in full, including
 * BASELINE. Reuse normal partial-write and timeout handling on the next poll. */
static void fire_after_write(void)
{
#ifdef OSO_CONTACT_GUEST
    if (!pending && pend_request==1) pend_request=2;
#endif
#ifdef OSO_CONTACT_GUEST
    if (!pending && drop_request==1) drop_request=2;
#endif
    if (pending || !fire_request_due) return;
    fire_request_due=0;
#ifdef OSO_CONTACT_GUEST
    memcpy(tx,"WREF\nFIRE1\n",sizeof "WREF\nFIRE1\n");
    pending=sizeof "WREF\nFIRE1\n"-1;
#else
    memcpy(tx,"FIRE1\n",sizeof "FIRE1\n");
    pending=sizeof "FIRE1\n"-1;
#endif
#ifdef OSO_CONTACT_GUEST
    memcpy(tx+pending,"PROGRESS1\n",sizeof "PROGRESS1\n");
    pending+=sizeof "PROGRESS1\n"-1;
    /* A pre-heartbeat BASELINE can use the legacy pose subset. DR1 resets
     * that viewer's WREF base before the first eligible control frame. */
    memcpy(tx+pending,"LID1\n",sizeof "LID1\n");
    pending+=sizeof "LID1\n"-1;
    memcpy(tx+pending,"DR1\nWOOD1\n",sizeof "DR1\nWOOD1\n");
    pending+=sizeof "DR1\nWOOD1\n"-1;
#endif
#ifdef OSO_CONTACT_GUEST
    if (seat>=1 && seat<=4) {
        memcpy(tx+pending,"B115\n",sizeof "B115\n");
        pending+=sizeof "B115\n"-1;
    }
#endif
    if (seat==1) {
        memcpy(tx+pending,"LESSON1\n",sizeof "LESSON1\n");
        pending+=sizeof "LESSON1\n"-1;
    }
#ifdef OSO_CONTACT_GUEST
    if (pending>0 && (size_t)pending<=sizeof tx-sizeof "PEND1\n") {
        memcpy(tx+pending,"PEND1\n",sizeof "PEND1\n");
        pending+=sizeof "PEND1\n"-1;
        pend_request=1;
    }
#endif
#ifdef OSO_CONTACT_GUEST
    if (pending>0 && (size_t)pending<=sizeof tx-sizeof "DROP1\n") {
        memcpy(tx+pending,"DROP1\n",sizeof "DROP1\n");
        pending+=sizeof "DROP1\n"-1;
        drop_request=1;
    }
#endif
}

typedef struct {
    unsigned long tick,epoch,visit;
    DWORD received;
    uint32_t generation;
    int player;
    unsigned count;
    OsoFire item[16];
} OsoFireFrame;
static OsoFireFrame fire_next,fire_current;
static int fire_seen;
#ifdef OSO_CONTACT_GUEST
static unsigned long fire_unowned;
#endif

static void fire_clear(void)
{
    fire_seen=0;
    fire_next.tick=fire_current.tick=0;
#ifdef OSO_CONTACT_GUEST
    fire_unowned=0;
#endif
}

static int fire_uint(const char **p,uint32_t limit,uint32_t *value)
{
    const char *start=*p;
    return oso_vehicle_uint(p,10,value) && *value<=limit &&
        (*start!='0' || *p==start+1);
}

/* p starts immediately after FIRE1. Decode into scratch; never publish
 * the prefix of a bad row. Magnitudes fit exactly in a float before scaling. */
static int fire_parse(const char *p,OsoFireFrame *f)
{
    uint32_t at,count;
    if (*p++!=' ' || !fire_uint(&p,UINT32_MAX,&at) || !at ||
        *p++!=' ' || !fire_uint(&p,16,&count)) return 0;
    for (unsigned i=0;i<count;++i) {
        OsoFire *r=f->item+i;
        uint32_t serial,source,kind;
        if (*p++!=' ' || !fire_uint(&p,UINT32_MAX,&serial) || !serial ||
            *p++!=':' || !fire_uint(&p,65535,&source) || !source ||
            *p++!=':' || !fire_uint(&p,2,&kind) || !kind) return 0;
        for (unsigned j=0;j<i;++j) if (f->item[j].serial==serial) return 0;
        r->serial=serial;
        r->source=source;
        r->kind=kind;
        for (unsigned j=0;j<3;++j) {
            uint32_t magnitude;
            if (*p++!=':') return 0;
            int negative=*p=='-';
            if (negative) ++p;
            if (!fire_uint(&p,10000000,&magnitude) || (negative && !magnitude)) return 0;
            r->xyz[j]=(negative ? -(float)magnitude : (float)magnitude)/1000.f;
        }
    }
    if (*p) return 0;
    f->tick=at;
    f->count=count;
    return 1;
}

/* Optional presentation data cannot disconnect the guest. Reject a second
 * copy, even after a malformed first copy, until the next WORLD boundary. */
static void fire_receive(const char *p)
{
    OsoFireFrame f={0};
    int open_pair=incoming!=world_tick;
#ifdef OSO_CONTACT_GUEST
    /* A late viewer can finish an unowned baseline without publishing
     * world_tick. Only that closed prefix may precede the first pair. */
    if (!first_pair && fire_unowned && fire_unowned==incoming) open_pair=0;
#endif
    if (fire_seen || open_pair || !fire_parse(p,&f) || f.tick<=incoming ||
        !level_start || seat<1 || seat>4 || !guest_leases[seat-1] ||
        party_paused || retry.slot || level_change || restarting) {
        fire_clear();
    } else {
        f.received=GetTickCount();
        f.epoch=motion_epoch;
        f.visit=level_start;
        f.player=seat;
        f.generation=guest_leases[seat-1];
        fire_next=f;
    }
    fire_seen=1;
}

/* Check the expanded WORLD envelope, including its completeness bit and row
 * count. The normal world decoder owns entity details; FIRE1 never uses them. */
static int fire_world(unsigned long at)
{
    const char *p=world+6;
    uint32_t stamp,rows;
    if (strncmp(world,"WORLD ",6) || !oso_ref_number(&p,UINT32_MAX,&stamp) ||
        stamp!=at || !oso_ref_header(&p,&rows) || p[-1]!='0') return 0;
    for (unsigned i=0;i<rows;++i) {
        if (*p++!=' ') return 0;
        size_t length=strcspn(p," ");
        if (!memchr(p,',',length)) return 0;
        p+=length;
    }
    return !*p;
}

static int fire_context(const OsoFireFrame *f,unsigned long tick)
{
    return tick && tick==oso_snapshot_tick() && oso_world_line()==world &&
        f->epoch && f->epoch==motion_epoch && f->visit && f->visit==level_start &&
        f->visit==oso_scene_visit() && tick>=f->visit && oso_scene_current(tick) &&
        seat>=1 && seat<=4 && seat==f->player && f->generation==guest_leases[seat-1] &&
        ticket[0] && timed_input && roster_seen && !roster_pending && !waiting_token &&
        (oso_roster()&~(unsigned)dead&(1u<<(seat-1))) && !retry.slot && !party_paused &&
        !level_change && !restarting && !gate_held && !oso_scene_active() &&
        !current_movie.tick && !oso_local_menu_open() && !oso_completed() &&
        !oso_link_stalled();
}

static int fire_live(const OsoFireFrame *f)
{
    return fire_context(f,f->tick) && GetTickCount()-f->received<=150u;
}

static void fire_commit(unsigned long at)
{
    /* Only inspect pending companion stamps here. During a split read they
     * may advance while the previous complete pair is still on screen. */
    fire_current.tick=0;
    if (fire_next.tick==at && fire_next.count && active_tick==at &&
        life_tick==at && scene_tick==at && !next_scene && gate_tick==at &&
        fire_live(&fire_next) && fire_world(at))
        fire_current=fire_next;
    fire_next.tick=0;
    fire_seen=0;
}

unsigned oso_fire_snapshot(OsoFire out[16])
{
    if (!out) return 0;
    if (!fire_live(&fire_current)) {
        fire_current.tick=0;
        return 0;
    }
    memcpy(out,fire_current.item,fire_current.count*sizeof *out);
    return fire_current.count;
}
#else
unsigned oso_fire_snapshot(OsoFire out[16]) { (void)out; return 0; }
#endif
#ifdef OSO_FIRE_RECEIVER
/* Keep the same pairing, freshness, and socket checks as other optional
 * presentation data. Lesson approvals are independent of projectile rows. */
typedef struct {
    OsoFireFrame frame;
    unsigned long episode;
    unsigned guide,pages,released;
} OsoLessonFrame;
#ifndef OSO_LESSON_SITES
#define OSO_LESSON_SITES
typedef struct {
    const char *level;
    unsigned id,family,model;
    const char *name;
    unsigned pages,radius,flight,key,texts[9];
} OsoLessonSite;
static const OsoLessonSite oso_lesson_sites[]={
    {"Bast_20",115,39,58,"DS1_Aide_Murfy_Straff",5,13,0,1178,{476,480,482,483,484}},
    {"Learn_60",49,20,26,"OLP_Murfy",2,13,1,1179,{536,537}},
    {"Plum_00",114,31,41,"YAL_SDZ_MurfyAOJ_I1",9,18,0,1183,{551,552,553,554,555,556,557,558,559}},
    {"Rodeo_10",43,27,37,"OLP_murfy_aide_missile",3,11,0,1182,{560,561,562}},
    {"Water_10",91,30,41,"DS1_SDZ_MurfyAOJ_bleu",8,12,0,1180,{563,564,565,566,567,568,569,570}},
    {"Water_10",92,30,41,"DS1_SDZ_MurfyAOJ_red",8,12,0,1180,{563,564,565,566,567,568,569,570}},
    {"Water_20",56,21,27,"MIC_MurfyAOJ",4,2,0,1184,{573,574,575,576}},
    {"Whale_05",48,26,35,"XAP_SDZ_Murfy",4,5,2,1181,{577,578,579,580}},
};
static inline const OsoLessonSite *oso_lesson_site(const char *level,unsigned id)
{
    unsigned i;
    if (!level) return NULL;
    for (i=0;i<sizeof oso_lesson_sites/sizeof *oso_lesson_sites;i++) {
        const OsoLessonSite *p=oso_lesson_sites+i;
        if (id==p->id && !_stricmp(level,p->level)) return p;
    }
    return NULL;
}
#endif
static OsoLessonFrame lesson_next,lesson_current;
static int lesson_level(void)
{
    unsigned i;
    for (i=0;i<sizeof oso_lesson_sites/sizeof *oso_lesson_sites;i++)
        if (!strcmp(level,oso_lesson_sites[i].level)) return 1;
    return 0;
}

static int lesson_valid(void)
{
    const OsoLessonSite *site=oso_lesson_site(level,lesson_current.guide);
    return site && !strcmp(level,site->level) && lesson_current.pages<=site->pages &&
        (!lesson_current.released || (lesson_current.released==1 && lesson_current.pages==site->pages));
}

static int lesson_seen;

/* Roster churn can rebuild P1's local actor without replacing P1's socket.
 * Keep the ordering floor, never the right to spend a previous sample. */
static unsigned long lesson_boundary=1,lesson_gap;
#ifdef OSO_CONTACT_GUEST
static void water_clear(int);
#endif
static void lesson_clear(int boundary)
{
#ifdef OSO_CONTACT_GUEST
    water_clear(boundary);
#endif
    lesson_next.frame.tick=lesson_current.frame.tick=0;
    lesson_seen=0;
    if (boundary) {
        if (!++lesson_boundary) ++lesson_boundary;
        lesson_current.episode=lesson_gap=0;
    }
}

uint64_t oso_lesson_scope(unsigned long *gap)
{
    if (gap) *gap=lesson_gap;
    return seat==1 && guest_leases[0] && !retry.slot && level_start &&
        !level_change && !restarting && lesson_level()
        ? ((uint64_t)lesson_boundary<<32)|guest_leases[0] : 0;
}

#ifdef OSO_CONTACT_GUEST
extern int oso_water_feedback(uint64_t *,uint64_t *,unsigned long *,unsigned long *,unsigned long *,unsigned *);
extern uint64_t oso_actor_generation(int);
typedef struct {
    uint64_t director,generation;
    uint32_t owner,connection,episode,speaker,host_epoch;
} WaterKey;
static struct {
    WaterKey next,key;
    uint64_t opening_lease;
    unsigned long opening_epoch;
    uint64_t scope,actor;
    unsigned long tick,current,epoch,visit,sent_tick;
    unsigned seen,closed,phase,tries,terminal;
    DWORD last;
} water;

static void water_clear(int boundary)
{
    water.tick=water.current=water.seen=0;
    if (boundary && water.key.episode) water.closed=1;
}

static int water_number(const char **p,uint64_t *out)
{
    uint64_t n=0;
    if (*(*p)++!=' ' || **p<'1' || **p>'9') return 0;
    do {
        unsigned d=*(*p)++-'0';
        if (n>(UINT64_MAX-d)/10) return 0;
        n=n*10+d;
    } while (**p>='0' && **p<='9');
    *out=n;
    return 1;
}

static void water_consumed(const char *p)
{
    WaterKey *k=&water.key;
    uint64_t v[8];
    if (seat!=1 || water.closed || water.phase!=2 || !water.terminal ||
        water.visit!=level_start || water.scope!=oso_lesson_scope(NULL) ||
        water.actor!=oso_actor_generation(1) || k->connection!=guest_leases[0]) return;
    for (unsigned i=0;i<8;i++) if (!water_number(&p,v+i)) return;
    if (!*p && v[0]==k->director && v[1]==k->owner && v[2]==k->generation &&
        v[3]==k->connection && v[4]==k->episode && v[5]==k->speaker &&
        v[6]==k->host_epoch && v[7]==2) water.closed=1;
}

static void water_receive(const char *p)
{
    uint64_t v[8];
    water.tick=0;
    if (water.seen) return;
    water.seen=1;
    if (seat!=1 || incoming!=world_tick || strcmp(level,"Water_10") ||
        !lesson_seen || !lesson_next.frame.tick) return;
    for (unsigned i=0;i<8;i++)
        if (!water_number(&p,v+i) || (i!=1 && i!=3 && v[i]>UINT32_MAX)) return;
    if (*p || v[0]<=incoming || v[0]!=lesson_next.frame.tick || v[4]!=guest_leases[0] ||
        v[5]>v[0] || (v[6]!=91 && v[6]!=92)) return;
    water.next=(WaterKey){v[1],v[3],(uint32_t)v[2],(uint32_t)v[4],
                          (uint32_t)v[5],(uint32_t)v[6],(uint32_t)v[7]};
    water.tick=(unsigned long)v[0];
}

/* Called only on the actor table's proven single-peer keep path.
 * A challenge received before the actor step cannot send until this succeeds. */
void oso_water_kept(unsigned long previous)
{
    extern int oso_water_native_kept(unsigned long,unsigned long,uint64_t,uint64_t,
                                     unsigned long,unsigned long,unsigned);
    if (seat!=1 || !previous || previous!=oso_peer_from || previous!=water.epoch ||
        previous>=motion_epoch || water.closed || !water.key.episode ||
        water.key.connection!=guest_leases[0] || water.visit!=level_start ||
        water.scope!=oso_lesson_scope(NULL) || water.actor!=oso_actor_generation(1)) return;
    if (oso_water_native_kept(previous,motion_epoch,water.scope,water.actor,
                              water.visit,water.key.episode,water.key.speaker))
        water.epoch=motion_epoch;
    else water.closed=1;
}

extern uint64_t oso_water_opening_lease(unsigned long);
extern uint64_t oso_lesson_local_lease(unsigned long);
static void water_commit(unsigned long at)
{
    WaterKey k=water.next,*a=&water.key;
    int match=water.tick==at && at && k.episode==lesson_current.episode &&
        k.speaker==lesson_current.guide && k.connection==guest_leases[0];
    water_clear(0);
    if (seat!=1 || lesson_current.frame.tick!=at || !at || strcmp(level,"Water_10")) return;
    /* Replay has no challenge. Withhold an unpaired opening from native
     * consumers, retaining the receive-side monotonicity floor. Only the
     * first presentation may pin. Never reopen a closed pin. */
    if (!match && !lesson_current.pages && !lesson_current.released &&
        (water.visit!=level_start || a->connection!=guest_leases[0] ||
         lesson_current.episode>a->episode)) {
        lesson_current.frame.tick=0;
        return;
    }
    if (water.visit==level_start && a->connection==guest_leases[0] &&
        lesson_current.episode<a->episode) return;
    /* A replacement socket cannot restart this visit's opening. */
    if (!water.actor && water.visit==level_start && a->episode &&
        lesson_current.episode==a->episode && a->connection!=guest_leases[0]) {
        water.closed=1;
        lesson_current.frame.tick=0;
        return;
    }
    if (lesson_current.episode!=a->episode || water.visit!=level_start ||
        a->connection!=guest_leases[0]) {
        *a=match ? k : (WaterKey){0};
        a->episode=lesson_current.episode;
        a->connection=guest_leases[0];
        water.visit=level_start;
        water.epoch=0;
        water.scope=oso_lesson_scope(NULL);
        water.actor=0;
        water.opening_epoch=motion_epoch;
        water.opening_lease=oso_water_opening_lease(motion_epoch);
        water.closed=!match || !water.scope || !water.opening_lease ||
            lesson_current.pages || lesson_current.released;
        water.terminal=water.sent_tick=water.phase=water.tries=0;
    }
    /* Unbound: never publish a staged frame or use a cached challenge.
     * Keep the lesson receive floor even while the local table opens. */
    if (!water.actor) {
        uint64_t ready=oso_lesson_local_lease(motion_epoch);
        if (lesson_current.pages || lesson_current.released ||
            water.opening_epoch!=motion_epoch || water.scope!=oso_lesson_scope(NULL) ||
            water.opening_lease!=oso_water_opening_lease(motion_epoch) ||
            (ready && ready!=water.opening_lease) ||
            (match && (k.director!=a->director || k.owner!=a->owner ||
             k.generation!=a->generation || k.speaker!=a->speaker ||
             k.host_epoch!=a->host_epoch))) water.closed=1;
        if (water.closed || !match || !ready) {
            lesson_current.frame.tick=0;
            return;
        }
        water.actor=ready;
        water.epoch=motion_epoch;
    }
    if (!match || water.closed) return;
    if (k.director!=a->director || k.owner!=a->owner || k.generation!=a->generation ||
        k.speaker!=a->speaker || k.host_epoch!=a->host_epoch || water.scope!=oso_lesson_scope(NULL) ||
        water.actor!=oso_actor_generation(1) ||
        (water.epoch!=motion_epoch && (!oso_peer_from || water.epoch!=oso_peer_from))) {
        water.closed=1;
        return;
    }
    water.current=at;
    if (lesson_current.pages==8 && lesson_current.released==1) water.terminal=1;
}

static int water_row(DWORD now)
{
    WaterKey *k=&water.key;
    uint64_t scope,actor;
    unsigned long epoch,visit,episode;
    unsigned speaker;
    int phase,n;
    int fresh=water.current && water.current==lesson_current.frame.tick &&
        fire_live(&lesson_current.frame);
    if (water.closed || seat!=1 || !paired || !lesson_valid() ||
        (!fresh && (!water.terminal || !lesson_current.released || lesson_current.pages!=8 ||
                    !fire_context(&lesson_current.frame,world_tick))) ||
        strcmp(level,"Water_10") || k->connection!=guest_leases[0] ||
        k->episode!=lesson_current.episode || k->speaker!=lesson_current.guide ||
        water.visit!=level_start || water.epoch!=motion_epoch ||
        water.scope!=oso_lesson_scope(NULL) || water.actor!=oso_actor_generation(1)) return 0;
    phase=oso_water_feedback(&scope,&actor,&epoch,&visit,&episode,&speaker);
    if ((phase!=1 && phase!=2) || scope!=water.scope || actor!=water.actor ||
        epoch!=water.epoch || visit!=water.visit || episode!=k->episode || speaker!=k->speaker) return 0;
    if (!fresh && phase!=2) return 0;
    if (!water.phase) water.phase=1;
    if (phase==2 && water.phase==1 && water.tries &&
        lesson_current.released && lesson_current.pages==8) {
        water.phase=2;
        water.tries=0;
    }
    if ((unsigned)phase<water.phase || world_tick<=water.sent_tick ||
        (water.sent_tick && now-water.last<(water.tries>=4 ? 1000u : 125u)) || pending<0 || (size_t)pending>=sizeof tx) return 0;
    n=snprintf(tx+pending,sizeof tx-pending,"WACK1 %llu %u %llu %u %u %u %u %u\n",
        (unsigned long long)k->director,k->owner,(unsigned long long)k->generation,
        k->connection,k->episode,k->speaker,k->host_epoch,
        /* A started binding row need not have reached the relay. */
        water.tries==4 ? 1u : water.phase);
    if (n<=0 || (size_t)n>=sizeof tx-pending) return 0;
    pending+=n;
    return n;
}
#endif

static void lesson_receive(const char *p)
{
    uint32_t t,ep,id,pages,released;
    const OsoLessonSite *site;
    OsoFireFrame *f=&lesson_next.frame;
    f->tick=0;
    if (lesson_seen) return;
    lesson_seen=1;
    if (seat!=1 || !level_start || !guest_leases[0] ||
        incoming!=world_tick || party_paused || retry.slot || level_change || restarting ||
        *p++!=' ' || !fire_uint(&p,UINT32_MAX,&t) || t<=incoming ||
        *p++!=' ' || !fire_uint(&p,t,&ep) || ep<level_start ||
        *p++!=' ' || !fire_uint(&p,UINT32_MAX,&id) || !(site=oso_lesson_site(level,id)) || strcmp(level,site->level) ||
        *p++!=' ' || !fire_uint(&p,site->pages,&pages) ||
        *p++!=' ' || !fire_uint(&p,1,&released) || *p || (released && pages!=site->pages)) return;
    /* A lost companion invalidates the displayed snapshot without undoing
     * approvals. Only a new episode may start again at an earlier page. */
    if (ep<lesson_current.episode ||
        (ep==lesson_current.episode && (id!=lesson_current.guide || pages<lesson_current.pages ||
                                        released<lesson_current.released))) return;
    f->tick=t;
    f->epoch=motion_epoch;
    f->visit=level_start;
    f->player=seat;
    f->generation=guest_leases[0];
    f->received=GetTickCount();
    lesson_next.episode=ep;
    lesson_next.guide=id;
    lesson_next.pages=pages;
    lesson_next.released=released;
}

static void lesson_commit(unsigned long at)
{
    if (seat==1 && lesson_level()) {
        /* Missing ACTIVE can close the local seats. Explicit exclusion,
         * death and a new scene are not gaps, even between two AI polls. */
        if ((active_tick==at && !(next_active&1u)) || (life_tick==at && (next_dead&1)) ||
            (scene_tick==at && next_scene)) {
            lesson_clear(1);
            return;
        }
        if (active_tick!=at) lesson_gap=at;
    }
    lesson_current.frame.tick=0;
    if (lesson_next.frame.tick==at && active_tick==at && life_tick==at &&
        scene_tick==at && !next_scene && gate_tick==at &&
        fire_live(&lesson_next.frame) && fire_world(at))
        lesson_current=lesson_next;
#ifdef OSO_CONTACT_GUEST
    water_commit(at);
#endif
    lesson_next.frame.tick=0;
    lesson_seen=0;
}
#endif

#ifdef OSO_CONTACT_GUEST
/* Only the profile and bit readers. OSO_CAGE_LUM_NATIVE stays undefined. */
#include "oso_cage_lums.h"
extern uint64_t oso_pending_local_lease(int,unsigned long,const char *);

typedef struct {
    unsigned long tick,visit,first,epoch;
    DWORD started;
    int player;
    uint32_t generation;
    uint64_t actor;
    unsigned count;
    OsoPendingLum rows[10];
} OsoPendFrame;

static OsoPendFrame pend_stage,pend_current;
static int pend_received,pend_sealed,pend_platform;
static unsigned long pend_early;
static struct {
    unsigned long visit,first;
    char map[sizeof level];
    uint32_t owned[OSO_WORLD_CELLS];
} pend_history;

/* Roster changes and automatic retries retire both sets, but cannot undo
 * a Yellow key. Only the normal LEVEL / wipe / session paths change scope. */
static void pend_clear(void)
{
    pend_current.tick=pend_stage.tick=pend_early=0;
    pend_received=pend_sealed=pend_platform=0;
}

static void pend_visit(unsigned long visit,unsigned long first)
{
    pend_clear();
    memset(&pend_history,0,sizeof pend_history);
    pend_history.visit=visit;
    pend_history.first=first;
    if (visit) strcpy(pend_history.map,level);
}

static int pend_authority(const OsoPendFrame *f)
{
    return f->tick && f->visit && f->visit==level_start && f->visit==oso_scene_visit() &&
        f->visit==pend_history.visit && f->first==pend_history.first &&
        f->first>=f->visit && f->tick>=f->first && !_stricmp(level,pend_history.map) &&
        f->epoch && f->epoch==motion_epoch && seat>=1 && seat<=4 && seat==f->player &&
        f->generation && f->generation==guest_leases[seat-1] && ticket[0] &&
        roster_seen && !waiting_token && timed_input && pend_request==2 &&
        (!package_code[0] || package_ack) && !retry.slot && !party_paused &&
        !restarting && !level_change && !completed_tick && !oso_local_menu_open() &&
        GetTickCount()-f->started<=250u && f->actor &&
        oso_pending_local_lease(seat,motion_epoch,level)==f->actor;
}

/* Start the age at STATE, not at a delayed WORLD or first renderer read. */
static void pend_begin(unsigned long at)
{
    unsigned bit;
    pend_stage.tick=0;
    pend_received=pend_sealed=pend_platform=0;
    if (pend_request!=2 || !level_start || !next_paired || seat<1 || seat>4 ||
        at==pend_early || at<=world_tick || life_tick!=at || active_tick!=at ||
        gate_tick!=at || next_gate || scene_tick!=at || next_scene ||
        upcoming.tick!=at || pending_flags.tick!=at || pending_cells.tick!=at) return;
    bit=1u<<(seat-1);
    if (!(next_active & roster & bit) || (next_dead & bit) ||
        (seat>2 && (pending_extra.tick!=at || !(pending_extra.mask & bit)))) return;
    pend_stage=(OsoPendFrame){0};
    pend_stage.tick=at;
    pend_stage.visit=level_start;
    pend_stage.first=pend_history.first;
    pend_stage.epoch=motion_epoch;
    pend_stage.player=seat;
    pend_stage.generation=guest_leases[seat-1];
    pend_stage.started=GetTickCount();
    pend_stage.actor=oso_pending_local_lease(seat,motion_epoch,level);
    if (!pend_authority(&pend_stage)) pend_stage.tick=0;
}

static int pend_coord(const char **cursor,float *out)
{
    const char *p=*cursor;
    uint32_t bits=0;
    for (unsigned i=0;i<8;i++) {
        unsigned char c=(unsigned char)*p++;
        if (c>='0' && c<='9') bits=(bits<<4)|(c-'0');
        else if (c>='a' && c<='f') bits=(bits<<4)|(c-'a'+10u);
        else return 0;
    }
    if (sizeof *out!=sizeof bits || (bits&0x7fffffffu)>0x49742400u) return 0;
    memcpy(out,&bits,sizeof bits);
    *cursor=p;
    return 1;
}

/* All writes here are to an unpublished candidate. The packet never
 * supplies a rescue key, an actor ID, a clock update or a lease. */
static int pend_parse(const char *p)
{
    uint32_t at,first,count,previous=0;
    size_t len=strlen(level);
    if (*p++!=' ' || !fire_uint(&p,UINT32_MAX,&at)) return 0;
    if (at>incoming) pend_early=at;
    if (!pend_stage.tick || pend_received || at!=incoming || at!=pend_stage.tick ||
        at<=world_tick || !pend_authority(&pend_stage) ||
        *p++!=' ' || !fire_uint(&p,at,&first) || first!=pend_stage.first ||
        *p++!=' ' || !len || _strnicmp(p,level,len) || p[len]!=' ') return 0;
    p+=len+1;
    if (!fire_uint(&p,10,&count)) return 0;
    for (unsigned i=0;i<count;i++) {
        OsoPendingLum *r=pend_stage.rows+i;
        uint32_t key,weight;
        if (*p++!=' ' || !fire_uint(&p,800,&key) || key<=previous ||
            *p++!=',' || !fire_uint(&p,5,&weight) || !weight ||
            weight!=oso_cage_lum_weight(level,key)) return 0;
        r->key=key;
        r->weight=weight;
        previous=key;
        for (unsigned j=0;j<3;j++)
            if (*p++!=',' || !pend_coord(&p,r->xyz+j)) return 0;
    }
    if (*p) return 0;
    pend_stage.count=count;
    return 1;
}

/* P565 writes once immediately before WORLD or WREF. A bad first attempt
 * cannot be repaired by another row on the same STATE. Leave transport
 * framing, guide parsing, WREF expansion and WORLD acceptance to their owners. */
static int pend_before(const char *s)
{
    if (pend_sealed) pend_stage.tick=0;
    if (!strncmp(s,"PEND1",5)) {
        if (strlen(s)>398 || !pend_parse(s+5)) pend_stage.tick=pend_current.tick=0;
        pend_received=1;
        return 1;
    }
    if (!strncmp(s,"WORLD",5) || !strncmp(s,"WREF ",5)) {
        if (incoming>world_tick) pend_current.tick=0;
        pend_sealed=1;
    } else if (pend_stage.tick) {
        /* P560's independent award can precede its surviving siblings. */
        if (!pend_received && !strncmp(s,"DROP1 ",6)) return 0;
        if (!pend_received && !pend_platform && !strncmp(s,"PLATFORM ",9))
            pend_platform=1;
        else pend_stage.tick=0;
    }
    return 0;
}

static int pend_live(const OsoPendFrame *f)
{
    if (!f->count || f->tick!=oso_snapshot_tick() || !pend_authority(f) ||
        !oso_lum_pair_live(f->tick) || oso_world_line()!=world ||
        !(oso_roster() & (1u<<(seat-1))) ||
        (seat>2 && (current_extra.tick!=f->tick || !(current_extra.mask & (1u<<(seat-1))))))
        return 0;
    for (unsigned i=0;i<f->count;i++) {
        const OsoPendingLum *r=f->rows+i;
        const OsoCageLumProfile *profile=oso_cage_lum_source(level,r->key);
        if (!profile || !oso_owned_key(current_cells.value,profile->rescue,1)) return 0;
        /* Any owned bit vetoes the whole set, including a partial bundle
         * across two CELLS words (Morb_10 671..675). */
        for (unsigned j=0;j<r->weight;j++)
            if (oso_owned_key(pend_history.owned,r->key+j,1) ||
                oso_owned_key(current_cells.value,r->key+j,1)) return 0;
    }
    return 1;
}

static void pend_commit(unsigned long at)
{
    pend_current.tick=0;
    if (level_start && paired && at==world_tick && at==current_cells.tick &&
        level_start==pend_history.visit && !_stricmp(level,pend_history.map))
        for (unsigned i=0;i<OSO_WORLD_CELLS;i++)
            pend_history.owned[i]|=current_cells.value[i];
    if (pend_sealed && pend_received && pend_stage.tick==at && at==incoming &&
        life_tick==at && active_tick==at && scene_tick==at && !next_scene &&
        gate_tick==at && !next_gate && pend_live(&pend_stage))
        pend_current=pend_stage;
    pend_stage.tick=0;
}

unsigned oso_pending_snapshot(OsoPendingLum out[10])
{
    if (!out) return 0;
    if (!pend_live(&pend_current)) {
        pend_current.tick=0;
        return 0;
    }
    memcpy(out,pend_current.rows,pend_current.count*sizeof *out);
    return pend_current.count;
}
#endif

#ifdef OSO_CONTACT_GUEST
int oso_lesson_caption_live(unsigned long episode,unsigned pages)
{
    return seat==1 && lesson_valid() &&
        lesson_current.episode==episode && lesson_current.pages==pages &&
        !lesson_current.released && fire_live(&lesson_current.frame);
}
/* Drawing must never consume or reset an approval. */
int oso_lesson_display_live(unsigned long tick,unsigned actor)
{
    return tick && lesson_current.guide==actor && lesson_current.frame.tick==tick && lesson_current.episode &&
        lesson_current.episode>=level_start && lesson_current.episode<=tick &&
        oso_lesson_caption_live(lesson_current.episode,lesson_current.pages);
}
int oso_b115_display_live(unsigned long tick)
{
    return oso_lesson_display_live(tick,115);
}
#endif

int oso_lesson_snapshot(unsigned long *episode,unsigned *guide,unsigned *pages,unsigned *released)
{
#ifdef OSO_FIRE_RECEIVER
    if (!episode || !guide || !pages || !released) return 0;
    if (seat==1 && lesson_valid() && fire_live(&lesson_current.frame)) {
        *episode=lesson_current.episode;
        *guide=lesson_current.guide;
        *pages=lesson_current.pages;
        *released=lesson_current.released;
        return 1;
    }
    lesson_current.frame.tick=0;
#endif
    return 0;
}
#ifdef OSO_CONTACT_GUEST
/* The matched client always requests the full schema. LEVEL alone selects
 * the supervised path, even if a replay beats the second outbound write. */
static int progress_member(unsigned long at)
{
    unsigned mine=1u<<(seat-1);
    return next_paired && ticket[0] && roster_seen && guest_leases[seat-1] &&
           timed_input && active_tick==at && life_tick==at && (next_active & roster & mine) &&
           (seat<=2 || (pending_extra.tick==at && (pending_extra.mask & mine)));
}

static int progress_full(unsigned long at)
{
    return upcoming.tick==at && pending_flags.tick==at && pending_cells.tick==at;
}

/* The relay sends each companion before its STATE. Reject future values
 * mixed into this prefix or injected between STATE and WORLD. */
static void progress_trim(unsigned long at)
{
    if (upcoming.tick!=at) upcoming.tick=0;
    if (pending_flags.tick!=at) pending_flags.tick=0;
    if (pending_cells.tick!=at) pending_cells.tick=0;
    if (life_tick!=at) life_tick=0;
    if (active_tick!=at) active_tick=0;
    if (pending_extra.tick!=at) pending_extra.tick=0;
}

/* Preserve the last good presentation. Drop any sampled command and
 * require a fresh device poll after repair. Existing partial-write handling
 * retires a split command; never splice neutral data into a sent prefix. */
static void progress_hold(void)
{
    oso_m7_wire_phase=0; /* A later good WORLD cannot repair this observation. */
    progress_held=1;
    oso_bast_arrival.first=0;
    oso_bast_cast.token=0;
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
    oso_press.device=NULL;
#endif
    cage_barrier=incoming;
    input_focus.blocked|=control&16u;
    awaiting_control=1;
    control=control_heading=0;
    jano_tick=vote_tick=vote_token=0;
    receipts=(OsoInputReceipts){0};
    oso_jump_invalidate(&jump_pace);
    oso_history_reset(&history);
    oso_preview_cancel();
}

/* Match protocol.frame_key. In particular scanf's width specifiers alone
 * cannot reject a signed count, concatenated fields or an overflowing tick. */
static int progress_credit(const char *p,OsoCreditFrame *out)
{
    uint32_t t,a,b,y;
    const char *start;
    if (!oso_ref_number(&p,UINT32_MAX,&t) || !t || *p++!=' ') return 0;
    start=p;
    if (!oso_ref_number(&p,65536,&a) || p-start>5 || *p++!=' ') return 0;
    start=p;
    if (!oso_ref_number(&p,65536-a,&b) || p-start>5 || *p++!=' ') return 0;
    start=p;
    int yellow=-1;
    if (strcmp(p,"-1")) {
        if (!oso_ref_number(&p,1000,&y) || p-start>4 || *p) return 0;
        yellow=(int)y;
    }
    *out=(OsoCreditFrame){t,a,b,yellow};
    return 1;
}
#endif
static int read_line(char *s)
{
    unsigned long n;
    int second, i;
    char extra;
    float p[6];
    if (!seat) {
        if (package_code[0]) {
            const char *error=NULL;
            if (!strcmp(s,"COMPAT 1") && !package_ack) { package_ack=1; return 1; }
            if (!strcmp(s,"ERROR BUILD")) error=OSO_JOIN_VERSION;
            else if (!strcmp(s,"ERROR DATA")) error="Game data differs - run Setup";
            else if (!strcmp(s,"ERROR FULL")) error="Server full - try later";
            else if (!strcmp(s,"ERROR TIMEOUT")) error="Join timed out - retry";
            else if (!strcmp(s,"ERROR RESUME") && retry.slot) {
                /* The old socket may still be draining on the host. */
                lost_connection("Original seat unavailable");
                return 0;
            }
            else if (!strcmp(s,"ERROR PROTOCOL") || !strcmp(s,"FULL") || !strncmp(s,"COMPAT ",7) ||
                     (!package_ack && !strncmp(s,"ID ",3))) error=OSO_JOIN_PROTOCOL;
            else if (!package_ack) error="Wrong server - check port";
            if (error) { close_session(error); return 0; }
        }
        if (!strcmp(s,"FULL")) {
            if (retry.slot) lost_connection("Original seat unavailable");
            else close_session("Server full - try later");
            return 0;
        }
        if (strncmp(s,"ID ",3) || s[3]<'1' || s[3]>'4' || s[4]) return 0;
        if (!oso_retry_accept(&retry,(unsigned)(s[3]-'0'))) {
            /* A delayed RESUME can race the relay's legacy greeting. Do not
             * claim the offered seat or discard the proof for the old one. */
            lost_connection("Original seat unavailable");
            return 0;
        }
        seat = s[3]-'0';
        roster = 1u << (seat-1);
        waiting_token=retry.slot!=0;
        load_profile();
        if (getenv("R2_REGRESS_OUT")) {
            const char *path=getenv("OSO_PREDICTION_LOG");
            if (path && *path) prediction_log=fopen(path,"a");
            path=getenv("OSO_HISTORY_LOG");
            if (path && *path) history_log=fopen(path,"a");
            path=getenv("OSO_CORRECTION_LOG");
            if (path && *path) correction_log=fopen(path,"a");
            path=getenv("OSO_PREVIEW_LOG");
            if (path && *path) preview_log=fopen(path,"a");
            path=getenv("OSO_EDGE_LOG");
            if (path && *path) edge_log=fopen(path,"a");
        }
        const char *enabled=getenv("OSO_PREDICT");
        preview_enabled=!enabled || strcmp(enabled,"0");
        track_inputs=preview_enabled || prediction_log || history_log || correction_log || getenv("OSO_INPUT_SAMPLES");
        /* Send the saved name before the first control heartbeat. */
        const char *air=getenv("OSO_AIR_HUD");
        air_requested=air && !strcmp(air,"1");
        pending = snprintf(tx,sizeof(tx),"%sROSTER\nGENERATIONS\n"
#ifdef OSO_CONTACT_GUEST
            "WR1\nMK1\n"
#endif
            "CREDITS\nFLAGS\nCELLS\nPLATFORMS\nRIDERS\nHEALTH\nSCENES\nMOVIES\nCAST1\nPOSE1\nJANO1\nVOTES\nGATES\nEXTRA\nVEHICLE\nKEYS\nPAUSE\nCOMPLETE\nSAVED\nACTIVE\nDETAILS\n"
#ifndef OSO_CONTACT_GUEST
            "WREF\n"
#endif
            "TIMED\nHEADING\nJUMPEDGES\n" OSO_GUIDE_REQUEST "%s%s%s%s%sBASELINE\n",
            retry.slot ? "" : "CLAIM\n",air_requested ? "AIRHUD 1\n" : "",
            track_inputs ? "SAMPLES\n" : "",pref[0] ? "NAME " : "", pref, pref[0] ? "\n" : "");
        if (pending<=0 || pending>=(int)sizeof tx) return 0;
#ifdef OSO_FIRE_RECEIVER
        fire_request_due=1;
#endif
        dirty = 0;
        status = seat == 1 ? "Connected - P1" : seat == 2 ? "Connected - P2" :
                 seat == 3 ? "Connected - P3" : "Connected - P4";
        return 1;
    }
    if (!strncmp(s,"TOKEN ",6)) {
        if (strlen(s+6)!=64 || strspn(s+6,"0123456789abcdef")!=64) return 0;
        if (waiting_token && !strcmp(ticket,s+6)) return 0;
        /* There is exactly one token exchange per socket. An unsolicited
         * duplicate cannot overwrite a confirmed proof for the next loss. */
        if (!waiting_token && ticket[0]) return 1;
        memcpy(ticket,s+6,sizeof ticket);
        waiting_token=0;
        return 1;
    }
#ifdef OSO_CONTACT_GUEST
    if (!waiting_token && strncmp(s,"DROP1",5) && pend_before(s)) return 1;
#endif
    if (waiting_token) {
        /* Missing rotation is never a successful resume. Keep the original
         * deadline if this is a late greeting from a different admission. */
        lost_connection("Missing seat confirmation");
        return 0;
    }
#ifdef OSO_CONTACT_GUEST
    if (drop_before(s)) return 1;
#endif
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    int guide_accepted=0;
    if (guide_before(s)) return 1;
#endif
#ifdef OSO_FIRE_RECEIVER
    #ifdef OSO_CONTACT_GUEST
    if (!strncmp(s,"WOK1 ",5)) { water_consumed(s+4); return 1; }
    if (!strncmp(s,"WCH1",4)) { water_receive(s+4); return 1; }
    #endif
    if (!strncmp(s,"LESSON1",7)) { lesson_receive(s+7); return 1; }
    if (!strncmp(s,"FIRE1",5)) { fire_receive(s+5); return 1; }
#endif
    if (!strcmp(s,"TIMED 1")) {
        timed_input=1;
        return 1;
    }
    if (!strcmp(s,"HEADING 1") && timed_input) {
        heading_supported=1;
        return 1;
    }
    if (!strncmp(s,"AIRHUD 1 ",9)) return read_air_hud(s+8,1);
    if (!strncmp(s,"AIR ",4)) return read_air_hud(s+3,0);
    if (!strncmp(s,"SAVED ",6)) {
        char map[16];
        if (sscanf(s,"SAVED %10lu %15[A-Za-z0-9_] %c",&n,map,&extra)!=2 || !n) return 0;
        if (paired && level_start && n>=level_start && n<=world_tick &&
            !_stricmp(level,map) && n>saved_tick) {
            saved_tick=n;
            saved_since=GetTickCount();
        }
        return 1;
    }
#ifdef OSO_CONTACT_GUEST
    if (level_start && completed_tick) return 1;
    if (!strcmp(s,"WR1 1")) {
        if (!timed_input && ticket[0] && roster_seen && guest_leases[seat-1]) wipe_protocol=1;
        return 1;
    }
    if (!strncmp(s,"WIPE ",5)) {
        const char *p=s+5;
        uint32_t visit,end;
        if (!wipe_protocol || !level_start ||
            !fire_uint(&p,UINT32_MAX,&visit) || visit!=level_start || *p++!=' ' ||
            !fire_uint(&p,UINT32_MAX-1,&end) || *p || end<visit ||
            ((timed_input || first_pair) && end<incoming) || end<=wipe_end) return 1;
        /* Retire the outgoing engine even if its final STATE was buffered
         * with MOVIE. No snapshot, LIFE, lease, visit or clock is advanced. */
        wipe_end=end;
        if (pend_history.first<end+1u) pend_visit(level_start,end+1u);
        if (drop_first<end+1u) drop_first=end+1u;
        if (progress_closed<end) progress_closed=end;
        progress_hold();
        paired=next_paired=0;
        if (first_pair || retry.slot) restarting=1;
        world[0]=0;
        partial_tick=progress_terminal=0;
        dead=seconds=next_dead=next_seconds=life_tick=0;
        active_tick=active_mask=next_active=0;
        gate_tick=gate_held=next_gate=roster_pending=0;
        platform_tick=next_platform_tick=0;
        scene_tick=next_scene=poll_token=0;
        credit.tick=upcoming.tick=hp_tick=0;
        current_flags.tick=pending_flags.tick=0;
        opening_vote_token=current_cells.tick=pending_cells.tick=0;
        current_extra=pending_extra=(OsoExtra){0};
        current_vehicle=pending_vehicle=(OsoVehicleFrame){0};
        hud_air=next_air=(OsoHudAir){0};
        clear_movies();
        oso_motion_reset();
        return 1;
    }
    if (level_start && !strncmp(s,"COMPLETE ",9)) {
        /* Only the supervisor can attest an earned dismissal. A decoded
         * Staff_10 terminal pair without progress contributes a stamp only.
         * It never becomes a pose, retry release or compression base. */
        const char *p=s+9;
        uint32_t at,group;
        if (!fire_uint(&p,UINT32_MAX,&at) || !at || *p++!=' ' ||
            strncmp(p,level,strlen(level))) return 1;
        p+=strlen(level);
        if (*p++!=' ' || !fire_uint(&p,999999999,&group) || !group || *p ||
            at!=incoming || at<level_start || at!=progress_closed ||
            (!_stricmp(level,"Staff_10") && group!=1)) return 1;
        if (at==progress_terminal) {
            if (!progress_member(at)) return 1;
            paired=0;
        } else if (!paired || at!=world_tick || oso_team_wipe()) return 1;
        progress_hold();
        completed_tick=at;
        completed_since=last_packet=GetTickCount();
        return 1;
    }
#endif
    if (!strncmp(s,"COMPLETE ",9)) {
        char map[16];
        unsigned long group;
        if (sscanf(s,"COMPLETE %10lu %15[A-Za-z0-9_] %9lu %c",&n,map,&group,&extra)!=3 ||
            !n || !group) return 0;
        if (!paired || n>world_tick || n<level_start || _stricmp(level,map)) return 1;
        if (n>completed_tick) { completed_tick=n; completed_since=GetTickCount(); }
        return 1;
    }
    if (!strcmp(s,"PAUSE 0") || !strcmp(s,"PAUSE 1")) {
        int was_paused=party_paused;
        party_paused=s[6]=='1';
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
        if (party_paused) oso_drop_press();
#endif
        if (party_paused) {
#ifdef OSO_FIRE_RECEIVER
            lesson_clear(0);
            fire_clear();
#endif
#ifdef OSO_CONTACT_GUEST
            oso_bast_arrival.first=0;
            pend_clear();
#endif
            oso_lum_pairs.count=0;
            hud_air=next_air=(OsoHudAir){0};
            current_movie.count=pending_movie.count=0;
            jano_tick=0; jano_blocked=1;
            receipts=(OsoInputReceipts){0};
            memset(remote_trails,0,sizeof remote_trails);
            control=0;
            oso_jump_invalidate(&jump_pace);
            oso_history_reset(&history);
            oso_preview_cancel();
        }
        if (party_paused || was_paused) {
            last_packet=GetTickCount();
            if (first_pair) last_good=last_packet;
        }
        return 1;
    }
    if (!strncmp(s,"ACTIVE ",7)) {
        unsigned mask;
        if (sscanf(s,"ACTIVE %10lu %2u %c",&n,&mask,&extra)!=2 || !n || mask>15)
            return 0;
        if (n>incoming && n>active_tick) {
            active_tick=n;
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
            if (!(mask & (1u<<(seat-1)))) oso_guide_invalidate();
#endif
            next_active=mask;
        }
        return 1;
    }
    if (!strncmp(s,"SAMPLE ",7)) return oso_sample_decode(&next_sample,s,incoming,seq);
    if (!strncmp(s,"KEYS ",5)) return oso_motion_decode(&next_motion,s,incoming);
    if (!strncmp(s,"LEVEL ",6)) {
        OsoLevel next;
        char path[100];
        DWORD attr;
        if (!oso_parse_level(s,&next) || next.first<=level_start ||
            next.first<=incoming || !_stricmp(next.name,"Menu")) return 0;
        n=next.first;
        snprintf(path,sizeof(path),"Data/World/Levels/%s/%s.sna",next.name,next.name);
        attr=GetFileAttributesA(path);
        if (attr==INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) return 0;
        if (_stricmp(level,next.name)) {
            level_change=level_start!=0 || tick!=0;
            strcpy(level,next.name);
            restarting=dead=seconds=next_dead=next_seconds=0;
        } else if (level_start && _stricmp(level_request,next.request)) {
            restarting=1;
        }
        strcpy(level_request,next.request);
        memcpy(entry_ids,next.entry,sizeof entry_ids);
        has_entry=next.has_entry;
#ifdef OSO_CONTACT_GUEST
        /* RESUME of the same LEVEL keeps the observed ownership floor. */
        if (!retry.slot || n!=pend_history.visit || _stricmp(next.name,pend_history.map))
            pend_visit(n,n);
#endif
        level_start=n;
#ifdef OSO_CONTACT_GUEST
        drop_level(n);
#endif
        hud_air=next_air=(OsoHudAir){0};
        /* LEVEL can be the last complete line before a reconnect. Preserve
         * the Jump release latch before retiring the old map's controls. */
        input_focus.blocked|=control&16u;
        control=0;
        active_tick=active_mask=next_active=0;
        completed_tick=saved_tick=0;
        oso_motion_reset();
        memset(&current_extra,0,sizeof(current_extra));
        memset(&pending_extra,0,sizeof(pending_extra));
        scene_tick=next_scene=0;
        poll_token=0;
        vote_tick=vote_token=0;
        gate_tick=gate_held=next_gate=roster_pending=0;
        oso_scene_enter_map(n);
        paired=next_paired=0;
        world[0]=0;
#ifdef OSO_CONTACT_GUEST
        partial_tick=0;
        cage_barrier=progress_closed=progress_terminal=progress_held=0;
        wipe_end=0;
#endif
        incoming=tick=world_tick=life_tick=n-1;
        platform_tick=next_platform_tick=0;
        current_vehicle=pending_vehicle=(OsoVehicleFrame){0};
        clear_movies();
        credit.tick=upcoming.tick=hp_tick=0;
        current_flags.tick=pending_flags.tick=0;
        opening_vote_token=current_cells.tick=pending_cells.tick=0;
        last_packet=GetTickCount();
        return 1;
    }
    if (!strncmp(s,"GENERATIONS ",12)) {
        unsigned reused;
#ifdef OSO_CONTACT_GUEST
        unsigned before=oso_peer_mask();
        oso_peer_from=oso_peer_next=0;
#endif
        if (!oso_guest_generations(guest_leases,s,(unsigned)seat,&reused)) return 0;
#ifdef OSO_CONTACT_GUEST
        /* No nonzero generation may have changed. A removal and return
         * coalesced before the next actor step must still destroy the slot. */
        oso_bast_cast.next_roster=0;
        if (!reused && before==roster && before!=oso_peer_mask() && roster_seen && paired && oso_bast_cast.armed==1 &&
            !oso_bast_cast.bridged && oso_bast_cast.epoch==motion_epoch &&
            oso_bast_cast.player==seat && guest_leases[seat-1]==oso_bast_cast.lease &&
            oso_bast_ready(oso_bast_cast.token,oso_bast_cast.start))
            oso_bast_cast.next_roster=oso_peer_mask();
        if (!reused && before==roster && roster_seen && paired && !dead &&
            !retry.slot && !gate_held && !party_paused && !oso_scene_active())
            oso_peer_next=oso_peer_mask();
#endif
        if (reused) {
#ifdef OSO_CONTACT_GUEST
            unsigned long prior=motion_epoch;
            int remote_only=seat==1 && !(reused&1u) && !(reused&(reused-1)) &&
                before==roster && roster==oso_peer_mask() && (roster&reused) &&
                water.epoch==prior && !water.closed && water.key.episode &&
                water.key.connection==guest_leases[0] && water.visit==level_start &&
                water.scope==oso_lesson_scope(NULL) && !strcmp(level,"Water_10") &&
                !dead && !retry.slot && !gate_held && !party_paused && !oso_scene_active();
#endif
            hud_air=next_air=(OsoHudAir){0};
            poll_token=0;
            /* Occupancy alone cannot distinguish a replacement at the same
             * address. Exclude its previous pose until a new ACTIVE frame. */
            active_mask &= ~reused;
            next_active &= ~reused;
            dead &= ~(int)reused;
            next_dead &= ~(int)reused;
            current_extra.mask &= ~reused;
            pending_extra.mask &= ~reused;
            invalidate_vehicle_members(reused);
            clear_movies();
            roster_pending=1;
            control=0;
            oso_motion_discard(1);
#ifdef OSO_CONTACT_GUEST
            if (remote_only) {
                oso_peer_from=prior;
                oso_peer_prior=roster;
                water_reused=reused;
            }
#endif
            vote_tick=vote_token=0;
        }
        return 1;
    }
    if (!strcmp(s,"LOBBY GO")) {
        oso_lobby_status=(OsoLobbyStatus){0};
        lobby_command=NULL;
        if (!first_pair) since=GetTickCount();
        return 1;
    }
    if (!strncmp(s,"LOBBY ",6)) {
        OsoLobbyStatus state;
        if (first_pair || sscanf(s+6,"%1u %1u %2u %1u %c",&state.capacity,&state.owner,
            &state.ready,&state.can_start,&extra)!=4 || state.capacity<2 || state.capacity>4 ||
            state.owner>state.capacity || state.can_start>1 || state.ready>=(1u<<state.capacity)) return 0;
        oso_lobby_status=state;
        lobby_seen=GetTickCount();
        return 1;
    }
    if (!strncmp(s,"ROSTER ",7)) {
        unsigned mask;
        if (s[7]<'1' || s[7]>'9' || sscanf(s+7,"%2u%c",&mask,&extra)!=1 ||
            mask>15 || !(mask & (1u << (seat-1)))) return 0;
        oso_retry_confirm(&retry,(unsigned)seat);
        roster_seen=1;
        for (i=0;i<4;i++) if (!(mask & (1u<<i))) names[i][0]=0;
        if (mask != roster) {
#ifdef OSO_CONTACT_GUEST
            unsigned long bast_previous=motion_epoch;
            unsigned delta=mask^roster;
            unsigned long from=mask==oso_peer_next && !(delta&(delta-1)) ? motion_epoch : 0;
#endif
            oso_motion_discard(1);
#ifdef OSO_CONTACT_GUEST
            if (mask==oso_bast_cast.next_roster && !(delta&(delta-1)) &&
                oso_bast_cast.armed && oso_bast_cast.token && mask==oso_peer_mask() &&
                oso_bast_cast.epoch==bast_previous) {
                oso_bast_cast.epoch=motion_epoch;
                oso_bast_cast.bridged=1;
            }
            oso_peer_from=from;
            oso_peer_prior=roster;
#endif
            audience_epoch=paired && !retry.slot && !restarting && !level_change &&
                level_start && !_stricmp(level,"Ski_60") && oso_scene_active();
            clear_movies();
            vote_tick=vote_token=poll_token=0;
        }
        /* A survivor can drop before the host's next gated LIFE record. */
        if (mask!=roster) hud_air=next_air=(OsoHudAir){0};
        if (roster & ~mask) roster_pending=1;
        invalidate_vehicle_members(roster & ~mask);
#ifdef OSO_CONTACT_GUEST
        oso_bast_cast.next_roster=0;
        oso_peer_next=0;
#endif
        roster = mask;
        active_mask &= mask;
        next_active &= mask;
        dead &= (int)mask;
        next_dead &= (int)mask;
        current_extra.mask &= mask;
        pending_extra.mask &= mask;
        oso_join_roster(&notices,seat,roster,GetTickCount());
        trace_roster();
        return 1;
    }
    if (!strncmp(s,"NAME ",5)) {
        if (s[5]<'1' || s[5]>'4' || s[6]!=' ' || !valid_name(s+7)) return 0;
        if (!(roster & (1u << (s[5]-'1')))) return 1;
        strcpy(names[s[5]-'1'],s+7);
        trace_roster();
        return 1;
    }
    if (!strncmp(s,"EXTRA ",6)) return oso_extra_read(&pending_extra,s,incoming);
    if (!strncmp(s,"VEHICLE ",8)) return oso_vehicle_read(&pending_vehicle,s,incoming);
    if (!strncmp(s,"MOVIE ",6)) {
        if (!read_movie(s+5)) return 0;
        if (pending_movie.count && !pending_movie.epoch) pending_movie.epoch=motion_epoch;
        return 1;
    }
    if (!strncmp(s,"EGATE ",6)) {
        unsigned value;
        if (sscanf(s,"EGATE %10lu %1u %c",&n,&value,&extra)!=2 || !n || value>1) return 0;
        if (n>incoming && n>gate_tick) {
            gate_tick=n;
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
            if (value) oso_guide_invalidate();
#endif
            next_gate=(int)value;
        }
        return 1;
    }
    if (!strncmp(s,"VOTE ",5)) {
        unsigned long token;
        unsigned members,accepted;
        if (sscanf(s,"VOTE %10lu %10lu %2u %2u %c",&n,&token,&members,&accepted,&extra)!=4 ||
            !n || !token || !members || members>15 || (accepted & ~members)) return 0;
        /* Feedback follows WORLD. A delayed or partial frame cannot change
         * the prompt on another page or for a replacement seat. */
        if (paired && world_tick==n && scene_tick==n && token==oso_scene_id() &&
            (members & (1u<<(seat-1))) && !(members & ~roster)) {
            /* The relay sends a VOTE only on a change or fresh reminder.
             * Baselines, stale packets and roster shrinkage are not presses. */
            if (poll_token==token && n>=feedback_tick &&
                ((accepted & ~poll_votes) ||
                 (accepted && accepted==poll_votes && members==poll_members && n>feedback_tick)))
                ++vote_activity;
            feedback_tick=n;
            poll_token=token;
            poll_members=members;
            poll_votes=accepted;
        }
        return 1;
    }
    if (!strncmp(s,"SCENE ",6)) {
        unsigned long id;
        if (sscanf(s,"SCENE %10lu %10lu %c",&n,&id,&extra)!=2 || !n) return 0;
        if (n>incoming && n>scene_tick) {
            scene_tick=n;
            next_scene=id;
        }
        return 1;
    }
    if (!strncmp(s,"MAXHP ",6)) {
        int a,b;
        if (sscanf(s,"MAXHP %10lu %3d %3d %c",&n,&a,&b,&extra)!=3 ||
            !n || a<0 || a>255 || b<0 || b>255) return 0;
        if (n>incoming && n>hp_tick) {
            hp_tick=n; next_max_hp[0]=a; next_max_hp[1]=b;
        }
        return 1;
    }
    if (!strncmp(s,"FLAGS ",6)) {
        OsoFlagFrame frame;
        if (!oso_flags_decode(&frame,s)) {
#ifdef OSO_CONTACT_GUEST
            if (level_start) { pending_flags.tick=0; return 1; }
#endif
            return 0;
        }
        if (frame.tick>incoming && frame.tick>pending_flags.tick) pending_flags=frame;
        return 1;
    }
    if (!strncmp(s,"CELLS ",6)) {
        OsoCellFrame frame;
        if (!oso_cells_decode(&frame,s)) {
#ifdef OSO_CONTACT_GUEST
            if (level_start) { pending_cells.tick=0; return 1; }
#endif
            return 0;
        }
        if (frame.tick>incoming && frame.tick>pending_cells.tick) pending_cells=frame;
        return 1;
    }
    if (!strncmp(s,"RESCUED ",8)) {
        const char *p=s+8;
        unsigned long placed=0,visit,requester;
        int success;
        if (!oso_rescue_number(&p,&n) || *p++!=' ' || (*p!='0' && *p!='1')) return 0;
        success=*p++=='1';
        if (*p) {
            if (!success || *p++!=' ' || !oso_rescue_number(&p,&placed) ||
                *p++!=' ' || !oso_rescue_number(&p,&visit) ||
                *p++!=' ' || !oso_rescue_number(&p,&requester) || *p) return 0;
            if (visit!=oso_rescue.visit || requester!=oso_rescue.requester ||
                placed<=n || placed-n>32) return 1;
        }
        if (oso_rescue.waiting==2 && n==oso_rescue.tick && oso_rescue_owner()) {
            if (GetTickCount()-oso_rescue.started>3000u) {
                oso_rescue_status("/C:MOVE NOT CONFIRMED");
                return 1;
            }
            oso_rescue.placed=placed;
            oso_rescue_status(success ? "/C:MOVED" : "/C:NO SAFE MOVE");
            if (success) oso_preview_cancel();
        }
        return 1;
    }
    if (!strncmp(s,"CREDIT ",7)) {
#ifdef OSO_CONTACT_GUEST
        if (level_start) {
            OsoCreditFrame frame;
            if (!progress_credit(s+7,&frame)) upcoming.tick=0;
            else if (frame.tick>incoming && frame.tick>upcoming.tick) upcoming=frame;
            return 1;
        }
#endif
        unsigned lums,cages;
        int yellow;
        if (sscanf(s,"CREDIT %10lu %5u %5u %5d %c",&n,&lums,&cages,&yellow,&extra)!=4 ||
            !n || lums>65536 || cages>65536 || lums+cages>65536 || yellow < -1 || yellow > 1000)
            return 0;
        if (n>incoming && n>upcoming.tick) {
            upcoming.tick=n;
            upcoming.lums=lums;
            upcoming.cages=cages;
            upcoming.yellow=yellow;
        }
        return 1;
    }
    if (!strncmp(s,"LIFE ",5)) {
        int mask, remaining;
        if (sscanf(s,"LIFE %lu %d %d %c",&n,&mask,&remaining,&extra)!=3 ||
            !n || mask<0 || mask>15 || remaining<0 || remaining>10 ||
            (!mask && remaining!=0)) return 0;
#ifdef OSO_CONTACT_GUEST
        if (level_start && n<=incoming) return 1;
#endif
        if (n>life_tick) {
            life_tick=n;
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
            if (mask & (1u<<(seat-1))) oso_guide_invalidate();
#endif
            next_dead=mask;
            next_seconds=remaining;
        }
        return 1;
    }
    if (sscanf(s,"STATE %lu %f %f %f %d %f %f %f %c",&n,p,p+1,p+2,
               &second,p+3,p+4,p+5,&extra)==8) {
        if (second!=0 && second!=1) return 0;
        for (i=0;i<6;i++) if (!isfinite(p[i]) || fabs(p[i])>1e7) return 0;
        /* Never publish the next positions until their world record arrives.
         * TCP may split the pair at any byte boundary. */
        if (n>incoming) {
#ifdef OSO_FIRE_RECEIVER
            if (fire_next.tick!=n) fire_next.tick=0;
#endif
#ifdef OSO_CONTACT_GUEST
            drop_begin(n);
#endif
            incoming=n;
            next_paired=second;
#ifdef OSO_CONTACT_GUEST
            if (level_start) {
                progress_terminal=0;
                progress_trim(n);
                if (!progress_full(n) || !progress_member(n)) progress_hold();
            }
#endif
#ifdef OSO_CONTACT_GUEST
            pend_begin(n);
#endif
            memcpy(next_pos,p,sizeof(next_pos));
        }
        return 1;
    }
    if (!strncmp(s,"PLATFORM ",9)) {
        if (sscanf(s+9,"%10lu%c",&n,&extra)!=2 || extra!=' ' || !n) return 0;
        if (n==incoming && n>world_tick && n!=next_platform_tick) {
            memcpy(platform_frames[platform_index^1u],s,strlen(s)+1);
            next_platform_tick=n;
        }
        return 1;
    }
#ifdef OSO_CONTACT_GUEST
    int reference=0;
#endif
    if (!strncmp(s,"WREF ",5)) {
#ifdef OSO_CONTACT_GUEST
        reference=1;
#endif
        static char expanded[sizeof world];
#ifdef OSO_CONTACT_GUEST
        if (!oso_world_expand(expanded,sizeof expanded,s,
                partial_tick ? partial_world : world,partial_tick ? partial_tick : world_tick,incoming)) {
#else
        if (!oso_world_expand(expanded,sizeof expanded,s,world,world_tick,incoming)) {
#endif
            /* A missing base cannot safely be guessed. The existing bounded
             * ticket retry obtains a new self-contained baseline. */
            lost_connection("World changed - reconnect");
            return 0;
        }
        s=expanded;
    }
#ifdef OSO_CONTACT_GUEST
    if (!strncmp(s,"WORLD",5)) {
        const char *p=s+5;
        uint32_t stamp,rows;
        long partial;
        /* Discard a bad candidate without tearing down the last good pair.
         * The line is bounded and any WREF has already been expanded.
         * Require exactly one digit for the truncation flag. */
        if (*p++!=' ' || !oso_ref_number(&p,UINT32_MAX,&stamp) || stamp!=incoming ||
            stamp<=world_tick || !oso_ref_header(&p,&rows) || p[-2]!=' ' ||
            !oso_guest_decode_world(s,stamp,&partial)) {
            if (level_start && incoming>progress_closed && incoming>world_tick) progress_hold();
            return 1;
        }
        n=stamp;
        if (level_start) {
            if (n<=progress_closed) return 1;
            progress_closed=n;
            progress_trim(n);
            int member=progress_member(n);
            unsigned live=next_active & roster;
            int wipe=member && ((unsigned)next_dead & live)==live &&
                     !(gate_tick==n && next_gate);
            if (partial || !member || !progress_full(n) ||
                (wipe && (!first_pair || level_change || restarting))) {
                progress_hold();
                if (!partial) {
                    partial_tick=0;
#ifdef OSO_FIRE_RECEIVER
                    if (!first_pair && !member) {
                        fire_clear();
                        fire_unowned=n;
                    }
#endif
                    /* A complete all-dead bootstrap can still be the
                     * relay's WREF base for the first living frame. */
                    if (wipe && progress_full(n)) {
                        memcpy(partial_world,s,strlen(s)+1);
                        partial_tick=n;
                    }
                    if (!reference && member && !wipe && !progress_full(n) &&
                        !_stricmp(level,"Staff_10")) progress_terminal=n;
                    return 1;
                }
            } else progress_held=0;
        }
        if (partial) {
            memcpy(partial_world,s,strlen(s)+1);
            partial_tick=n;
            return 1;
        }
        partial_tick=0;
        /* Compare the previous LIFE with its own ACTIVE membership. */
        int prior_wipe=!level_start && first_pair && oso_team_wipe();
#else
    if (sscanf(s,"WORLD %lu",&n)==1 && n>0 && n<=incoming) {
#endif
        if (n==incoming && n>world_tick) {
            memcpy(world,s,strlen(s)+1);
            memcpy(pos,next_pos,sizeof(pos));
            tick=world_tick=n;
            platform_tick=next_platform_tick==n ? n : 0;
            if (platform_tick) platform_index^=1u;
            next_platform_tick=0;
            if (active_tick==n) active_supported=1;
            active_mask=active_tick==n ? (next_active & roster) : 0u;
            sampled_seq=oso_sample_commit(&next_sample,n);
            oso_motion_commit(&motion,&next_motion,n,oso_roster());
            oso_extra_commit(&current_extra,&pending_extra,n,oso_roster());
            if (upcoming.tick==n) credit=upcoming;
            if (pending_flags.tick==n) current_flags=pending_flags;
            if (pending_cells.tick==n) current_cells=pending_cells;
            max_hp[0]=max_hp[1]=0;
            if (hp_tick==n && sscanf(s,"WORLD %*lu %3d %3d",&hp[0],&hp[1])==2)
                memcpy(max_hp,next_max_hp,sizeof(max_hp));
            /* A supervised route may stream snapshots between ID and the
             * subscription replies. Never enter using the provisional bit
             * assigned by ID, an old seat, or an incomplete controller set.
             * Unsupervised diagnostic streams have no LEVEL or OWNERS. */
            paired=next_paired && (oso_roster() & (1u<<(seat-1))) &&
                   (!package_code[0] || level_start) &&
                   (seat<=2 || (current_extra.mask & (1u<<(seat-1)))) &&
                   (!level_start || (ticket[0] && roster_seen && guest_leases[seat-1] &&
                                     timed_input && active_tick==n && life_tick==n));
            if (life_tick==n) {
#ifdef OSO_CONTACT_GUEST
                if (prior_wipe && !next_dead && !(gate_tick==n && next_gate)) {
                    drop_first=n;
#else
                if (first_pair && oso_team_wipe() && !next_dead && !(gate_tick==n && next_gate)) {
#endif
#ifdef OSO_CONTACT_GUEST
                    pend_visit(level_start,n);
#endif
                    restarting=1;
                    oso_motion_reset();
                }
                dead=next_dead & (int)oso_roster();
                seconds=next_seconds;
                roster_pending=0;
            }
            if (gate_tick==n) gate_held=next_gate;
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
            if ((oso_press.device || vote_token) &&
                (gate_held || !paired || scene_tick!=n || next_scene!=oso_scene_id() ||
                 (!_stricmp(level,"Learn_10") && (pending_movie.actor!=current_movie.actor ||
                  pending_movie.start!=current_movie.start)))) oso_drop_press();
#endif
            /* A recovered client can receive the previous engine's final
             * all-dead baseline during a checkpoint restore. Keep polling
             * and sending neutral heartbeats until one living seat returns.
             * Established clients still see the wipe and countdown. */
            if (paired && (!first_pair || level_change || restarting) && oso_team_wipe())
                paired=0;
            /* The same pair must own both LIFE and SCENE. An unpaired
             * baseline cannot open a scene or release a spectator. */
            if (!paired) poll_token=vote_tick=vote_token=0;
            else if (scene_tick==n) {
                if (poll_token!=next_scene) poll_token=0;
                if (vote_token!=next_scene) vote_tick=vote_token=0;
                if (!level_start) oso_scene_enter_map(1);
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
                guide_accepted=
#endif
                oso_scene_snapshot(level_start ? level_start : 1, n, next_scene);
            }
            /* A replayed baseline can predate a roster or map change. */
            oso_vehicle_commit(&current_vehicle,&pending_vehicle,paired ? n : 0);
            current_movie=paired && pending_movie.tick==n && scene_tick==n &&
                pending_movie.token==oso_scene_id() && (active_mask & (1u<<(seat-1))) ?
                pending_movie : (OsoMovieFrame){0};
            if (party_paused) current_movie.count=0;
#ifdef RAYMAN2_ADVANCED_SETTINGS
            /* Several WORLDs can precede one menu pass. A release or
             * incomplete pair in the middle must not be hidden by the last. */
            if (restarting==OSO_RECHECK_ENDING && !ending_pair()) restarting=1;
#endif
            /* HUD only. Learn #49 opens at visit start under reviewed.rules.
             * Jail #15 earns 1089 after release. Do not treat it as #18's key. */
            if (paired && !opening_vote_token && scene_tick==n && next_scene &&
                ((n==level_start && next_scene==level_start && !current_movie.actor &&
                  !_stricmp(level,"Learn_10")) ||
                 (current_cells.tick==n && !_stricmp(level,"Jail_20") &&
                  !oso_vote_bit(1089) && !oso_vote_bit(1090))))
                opening_vote_token=next_scene;
            if (current_movie.actor!=65 || current_movie.driver!=(unsigned)seat) {
                jano_tick=0; jano_blocked=1;
            }
            pending_movie=(OsoMovieFrame){0};
            if (current_vehicle.phase) {
                const char *other=oso_vehicle_other_level(&current_vehicle);
                int wrong_map=other ? (level_start && _stricmp(level,other)) :
                    (!level_start || n<level_start ||
                     !oso_shell_tuple(oso_shell_profile(level),current_vehicle.id,
                                      current_vehicle.family,current_vehicle.model));
                if (wrong_map || (oso_vehicle_members(&current_vehicle) & ~oso_roster()))
                    current_vehicle=(OsoVehicleFrame){0};
            }
#ifdef OSO_CONTACT_GUEST
            oso_bast_bootstrap();
#endif
            if (paired) {
                if (prediction_log && oso_trace_ack(&prediction,sampled_seq,motion_epoch)) {
                    fprintf(prediction_log,"ACK %lu %lu %lu %lu %lu %d\n",
                        sampled_seq,n,prediction.step,prediction.latest,motion_epoch,seat);
                    fflush(prediction_log);
                }
                if (sampled_seq && getenv("R2_REGRESS_OUT") && getenv("OSO_SAMPLE_LOG")) {
                    FILE *samples=fopen(getenv("OSO_SAMPLE_LOG"),"a");
                    if (samples) {
                        fprintf(samples,"SAMPLE %lu %d %lu\n",n,seat,sampled_seq);
                        fclose(samples);
                    }
                }
                if ((!first_pair || retry.slot || n%15u==0) && getenv("R2_REGRESS_OUT") &&
                    getenv("OSO_COMMIT_LOG")) {
                    FILE *commit=fopen(getenv("OSO_COMMIT_LOG"),"a");
                    if (commit) {
                        fprintf(commit,"COMMIT %lu %d %s %d\n",n,seat,level,retry.slot!=0);
                        fclose(commit);
                    }
                }
                first_pair=1;
                if (retry.slot) {
                    /* The host may have changed levels or reset the map
                     * while offline. Re-enter through the guarded load. */
                    audience_epoch=retry.confirmed && !level_change && !restarting &&
                        GetTickCount()-retry.started<=500u && ski_retry_visit &&
                        ski_retry_visit==level_start && !has_entry && !_stricmp(level_request,"Ski_60") &&
                        scene_tick==n && next_scene==ski_retry_token;
#ifdef RAYMAN2_ADVANCED_SETTINGS
                    if (ending_retry.visit && retry.confirmed && !restarting &&
                        ending_retry.visit==level_start && world_tick>ending_retry.tick && ending_pair())
                        restarting=OSO_RECHECK_ENDING;
                    else
#endif
                    restarting=audience_epoch ? OSO_RECHECK_SKI : 1;
                    ski_retry_visit=0;
#ifdef OSO_CONTACT_GUEST
                    oso_return_record();
#endif
                    retry=(OsoRetry){0};
                    level_change=0;
                }
            }
            hud_air=paired && next_air.tick==n && active_tick==n && life_tick==n &&
                gate_tick==n && scene_tick==n && !next_scene && !gate_held &&
                !level_change && !restarting && !party_paused && !(dead & (1u<<(seat-1))) ?
                next_air : (OsoHudAir){0};
            next_air=(OsoHudAir){0};
            if (!paired || gate_held || oso_scene_active() || (dead & (1u<<(seat-1))))
                oso_jump_invalidate(&jump_pace);
#ifdef OSO_CONTACT_GUEST
            /* Several WORLDs may commit before the next viewer step. A
             * spectator, ride, scene or new visit ends this local handback
             * even when a later WORLD in the same poll is playable. */
            if (oso_rescue.actor && (!oso_rescue_owner() ||
                (paired && ((dead & (1u<<(seat-1))) || current_vehicle.phase ||
                            oso_scene_active() || gate_held || oso_completed()))))
                oso_rescue_camera_exit();
#endif
#ifdef OSO_CONTACT_GUEST
            if (level_start && paired && oso_scene_active()) cage_barrier=n;
#endif
            oso_learn_commit(n);
            oso_lum_commit(n);
#ifdef OSO_CONTACT_GUEST
            p542_epoch=paired ? motion_epoch : 0;
            p542_visit=level_start;
            p542_seat=seat;
            p542_lease=paired && seat>=1 && seat<=4 ? guest_leases[seat-1] : 0;
#endif
            last_world=last_packet=GetTickCount();
            if (paired) last_good=last_world;
#ifdef OSO_CONTACT_GUEST
            oso_bast_commit();
            if (oso_m7_wire_phase) oso_m7_wire(0);
#endif
#ifdef OSO_FIRE_RECEIVER
            fire_commit(n);
            lesson_commit(n);
#ifdef OSO_CONTACT_GUEST
            pend_commit(n);
#endif
#endif
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
            guide_commit(n,guide_accepted);
#endif
            if (track_inputs && timed_input && paired && !retry.slot && !party_paused &&
                !level_change && !restarting && !gate_held && !(dead & (1u<<(seat-1))) &&
                !oso_scene_active() && !oso_local_menu_open() && !input_focus.background &&
                next_sample.tick==n && prediction.epoch==motion_epoch) {
                /* Unmeasured safety heartbeats cannot generate receipts. */
                if (!prediction.tick && !receipts.resume_after) receipts.progress_at=last_world;
                oso_track_receipts(&receipts,last_world,sampled_seq,prediction.latest,seq);
                if (receipts.resume_after && !awaiting_control) {
                    input_focus.blocked|=control&16u;
                    awaiting_control=1;
                    control=control_heading=0;
                    sent=last_world-50u;
                    oso_jump_invalidate(&jump_pace);
                    oso_history_reset(&history);
                    oso_preview_cancel();
                }
            } else receipts=(OsoInputReceipts){0};
            /* A single socket poll can contain several complete worlds.
             * Retain remote geometry only, after life and ownership commit. */
            {
                uint32_t now=oso_remote_time();
                int live=paired && !party_paused && !gate_held && !level_change &&
                         !restarting && !retry.slot && !oso_scene_active();
                unsigned blocked=(unsigned)dead | (live ? oso_remote_riders(n) : 0u);
                blocked|=oso_vehicle_members(&current_vehicle);
                for (int slot=1;slot<=4;++slot) {
                    float xyz[3];
                    OsoRemoteTrail *trail=remote_trails+slot-1;
                    if (live && slot!=seat && !(blocked & (1u<<(slot-1))) &&
                        !oso_remote_scripted(oso_player_anim(slot)) && oso_position(slot,xyz))
                        oso_remote_push(trail,n,now,xyz,oso_player_yaw(slot));
                    else trail->count=0;
                }
                observe_input_history(n,blocked);
            }
        }
        return 1;
    }
    return 0;
}

/* Decide liveness only after reading any queued replies. A slow load can
 * leave an entirely current baseline waiting in the WinSock buffer. */
static int guest_timeout(DWORD now)
{
    if (oso_retry_timed_out(&retry,now,(unsigned)seat,waiting_token)) {
        close_session("Link lost - select Connect");
        return 1;
    }
    if (oso_admission_stalled(&retry,(unsigned)seat,now-since) ||
        (package_code[0] && seat && !first_pair && now-since>=5000u &&
         (!ticket[0] || !roster_seen || !guest_leases[seat-1] || !timed_input))) {
        lost_connection(connecting ? "Timeout - check IP and port" :
                        seat || package_ack ? "Join timed out - retry" : "No reply - check IP and port");
        return 1;
    }
    if (seat && !first_pair && oso_lobby_status.capacity && now-lobby_seen>8000u) {
        lost_connection("Lobby timed out");
        return 1;
    }
    if (seat && !first_pair && !oso_lobby_status.capacity && now-since>90000u) {
        close_session(package_code[0] ? "No game - both reconnect" : "No playable state");
        return 1;
    }
    if (seat && first_pair) {
        int loading=oso_team_wipe() || level_change || restarting;
        if (now-last_packet>(loading ? 45000u : 8000u) ||
            (!loading && !gate_held && !party_paused && !paired && now-last_good>8000u)) {
            lost_connection("Timed out");
            return 1;
        }
    }
    if (blocked_write && now-blocked_at>=350u) {
        /* Never splice new controls into a partially written command or
         * reapply it after the relay's silent-input release deadline. */
        lost_connection("Send stalled");
        return 1;
    }
    return 0;
}

void oso_poll(void)
{
    DWORD now = GetTickCount();
    char buf[8192];
    int i, got, pass, count;
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
    int vote_begin=-1,vote_size=0;
#endif
    static int checked;
    if (!checked) {
        const char *port = getenv("OSO_TEST_PORT");
        checked=1;
        scripted_guest=getenv("R2_REGRESS_OUT")!=NULL;
        if (port && getenv("R2_REGRESS_OUT") && !getenv("OSO_DIR") &&
            sock==INVALID_SOCKET && atoi(port)>0 && atoi(port)<=65535)
            oso_join("127.0.0.1",(unsigned short)atoi(port));
    }
#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
    guide_observe();
#endif
    if (sock==INVALID_SOCKET && oso_retry_expired(&retry,now)) {
        close_session("Link lost - select Connect");
        return;
    }
    if (sock==INVALID_SOCKET && oso_retry_due(&retry,now))
        open_connection(last_ip,last_port);
    if (sock==INVALID_SOCKET) return;

    discard_stale_controls(GetTickCount());
    if (connecting) {
        fd_set wr, err;
        struct timeval tv={0,0};
        FD_ZERO(&wr); FD_ZERO(&err); FD_SET(sock,&wr); FD_SET(sock,&err);
        count=select(0,NULL,&wr,&err,&tv);
        if (!count) { (void)guest_timeout(GetTickCount()); return; }
        if (count<0 || FD_ISSET(sock,&err)) {
            int error=0, size=sizeof error;
            getsockopt(sock,SOL_SOCKET,SO_ERROR,(char *)&error,&size);
            lost_connection(endpoint_error(error)); return;
        }
        connecting=0;
    }
    if (greeting_bytes) {
        if (guest_timeout(GetTickCount())) return;
        count=send(sock,tx,greeting_bytes,0);
        if (count<0 && WSAGetLastError()==WSAEWOULDBLOCK) return;
        if (count<=0) { lost_connection(retry.slot ? "Resume failed" : "Join failed"); return; }
        greeting_bytes-=count;
        if (greeting_bytes) { memmove(tx,tx+count,greeting_bytes); return; }
        memset(tx,0,sizeof tx);
    }
    for (pass=0; pass<16; pass++) {
        got=recv(sock,buf,sizeof(buf),0);
        if (got<0 && WSAGetLastError()==WSAEWOULDBLOCK) break;
        if (got<=0) { lost_connection(first_pair ? "Connection lost" : "Join dropped - retry"); return; }
        for (i=0;i<got;i++) {
            if (buf[i]=='\n') {
                if (used && line[used-1]=='\r') used--;
                line[used]=0; used=0;
                if (!read_line(line)) {
                    if (sock!=INVALID_SOCKET)
                        close_session(!seat ? "Wrong server - check port" : "Invalid server data");
                    return;
                }
            } else if (used>=8191 || !buf[i]) {
                close_session(!seat ? "Wrong server - check port" : "Invalid server data"); return;
            } else line[used++]=buf[i];
        }
    }
    now=GetTickCount();
    if (guest_timeout(now) || !seat || waiting_token) return;
    discard_stale_controls(now);
    refresh_input_focus();
    if (input_write==OSO_RETIRED) return;
    if (input_bytes && (now-input_captured>150u || awaiting_control || !jump_pace.source ||
                        input_focus.background || party_paused || gate_held)) {
        /* A blocked send can outlive the device sample before the socket
           timeout. Never splice a replacement into a partial TCP line. */
        if (input_write==OSO_PARTIAL) {
            /* Keep receiving until the existing 350 ms blocked-write
               deadline. A later fresh poll cannot revive this prefix. */
            input_write=OSO_RETIRED;
            return;
        }
        if (oso_rescue.unsent_tail) {
            pending=oso_rescue.unsent_tail; /* preserve intervening NAME etc. */
            oso_rescue.unsent_tail=0;
            oso_rescue_status("/C:MOVE CANCELLED");
        }
        pending-=input_bytes;
        memmove(tx,tx+input_bytes,pending);
        input_bytes=0;
        prediction.remaining=0;
        sent=now-50u;
    }
#ifdef OSO_CONTACT_GUEST
    int water_bytes=0;
#endif
    if (!pending) {
        now=GetTickCount();
        /* One batch fits in tx, including the menu row. A slow frame rate must not let a
         * continuously due heartbeat starve a vote or a profile change. */
        int menu=paired && oso_local_menu_open();
        int valid=paired && !awaiting_control && !input_focus.background && !party_paused && !oso_scene_active() &&
                  !(dead & (1u<<(seat-1))) && now-last_control<=150u;
        int fresh=oso_control_source(world_tick,now,last_world) &&
                  oso_jump_fresh(&jump_pace,world_tick,now-last_control);
        if (timed_input && (!fresh || gate_held || retry.slot || level_change || restarting)) valid=0;
#ifdef OSO_CONTACT_GUEST
        if (progress_held) {
            menu=valid=fresh=0;
            vote_token=jano_tick=0;
        }
#endif
        if (timed_input && !fresh) input_focus.blocked|=control&16u;
        if (!valid || menu) oso_jump_invalidate(&jump_pace);
        if (menu) { oso_history_reset(&history); oso_preview_cancel(); }
        unsigned value=menu ? 32768u : valid ? control : 0u;
        if (oso_input_due(&jump_pace,now,sent,value,timed_input && valid && !menu)) {
            unsigned long source=timed_input ? oso_snapshot_tick() : 0;
            /* A fail-safe zero must release the mailbox, not impersonate a
               sampled neutral that arms a vehicle. The one-way link probe
               needs a receipt; a pilot must actually release to supply it. */
            int probe=receipts.resume_after && fresh && !input_focus.background &&
                      (current_vehicle.pilot!=(unsigned)seat || device_neutral);
            if (!value && (!valid || !device_neutral) && !probe) source=0;
            sent=now;
            if (source && heading_supported && valid && !menu && control_heading)
                pending=snprintf(tx,sizeof tx,"INPUTT %lu %u %lu %u\n",++seq,value,source,control_heading);
            else if (timed_input)
                pending=snprintf(tx,sizeof tx,"INPUTT %lu %u %lu\n",++seq,value,source);
            else
                pending=snprintf(tx,sizeof tx,value>63u ? "INPUTX %lu %u\n" : "INPUT %lu %u\n",++seq,value);
            if (source && !menu) {
                input_bytes=pending;
                input_captured=last_control;
            }
            if (track_inputs) {
                oso_trace_queue(&prediction,(unsigned)pending,seq,value,source,motion_epoch,jump_pace.source);
                if (source && heading_supported && valid && !menu)
                    prediction.heading=control_heading;
            }
        }
        queue_jano(now,menu);
        if (lobby_command) {
            pending+=snprintf(tx+pending,sizeof tx-pending,"%s",lobby_command);
            lobby_command=NULL;
        }
        if (vote_token) {
            if (paired && !party_paused && !oso_local_menu_open() && oso_vote_frame() &&
                oso_scene_id()==vote_token)
            {
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
                if (oso_pad_enabled()) {
                    if (oso_vote_fresh(&oso_queued)) vote_begin=pending;
                    else vote_token=0;
                }
#endif
                if (vote_token)
                    pending+=snprintf(tx+pending,sizeof tx-pending,"SKIP %lu %lu\n",vote_tick,vote_token);
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
                if (vote_begin>=0) vote_size=pending-vote_begin;
#endif
            }
            vote_tick=vote_token=0;
        }
        if (dirty) {
            const char *name=pref;
            while (*name==' ') ++name;
            if (!*name) name = fallback[seat-1];
            pending+=snprintf(tx+pending,sizeof tx-pending,"NAME %s\n",name);
            dirty=0;
        }
        oso_queue_rescue(menu || !valid || !input_bytes);
#ifdef OSO_CONTACT_GUEST
        if (!oso_rescue.unsent_tail && !progress_held && !fire_request_due)
            water_bytes=water_row(now);
#endif
    }
    if (pending) {
        if (!blocked_write) {
            blocked_write=1;
            blocked_at=GetTickCount();
        }
        count=send(sock,tx,pending,0);
#ifdef OSO_CONTACT_GUEST
        if (water_bytes) {
            if (count<=pending-water_bytes) {
                pending-=water_bytes;
                if (!pending) blocked_write=0;
            }
            else {
                water.sent_tick=world_tick;
                water.tries=water.tries==5 ? 4 : water.tries+1;
                water.last=GetTickCount();
            }
        }
#endif
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
        /* Revalidate only a wholly unsent row. Preserve all other bytes
         * and never rewrite a prefix which has entered the stream. */
        if (vote_begin>=0 && count<=vote_begin &&
            (count>0 || (count<0 && WSAGetLastError()==WSAEWOULDBLOCK))) {
            pending-=vote_size;
            memmove(tx+vote_begin,tx+vote_begin+vote_size,pending-vote_begin);
            vote_tick=oso_queued.tick;
            vote_token=oso_queued.token;
        }
#endif
        if (count<0 && WSAGetLastError()==WSAEWOULDBLOCK) return;
        if (count<=0) { lost_connection("Send failed"); return; }
        oso_rescue.unsent_tail=0;
        input_bytes=count<input_bytes ? input_bytes-count : 0;
        input_write=input_bytes ? OSO_PARTIAL : OSO_UNSENT;
        if (track_inputs && oso_trace_written(&prediction,(unsigned)count)) {
            oso_history_written(&history,&prediction);
            if (prediction_log) {
                fprintf(prediction_log,"SENT %lu %u %lu %lu %lu %d\n",prediction.seq,
                    prediction.mask,prediction.tick,prediction.step,prediction.queued_epoch,seat);
                fflush(prediction_log);
            }
        }
        pending-=count;
        if (pending) memmove(tx,tx+count,pending);
        else blocked_write=0;
#ifdef OSO_FIRE_RECEIVER
        fire_after_write();
#endif
    }
}
void oso_send(unsigned mask, int acquired)
{
    /* Called once after a local playing step. Network and draw-only polls
       do not advance this counter, including coalesced host snapshots. */
    refresh_input_focus();
#ifdef OSO_CONTACT_GUEST
    if (progress_held) acquired=0;
#endif
    if (!acquired) input_focus.blocked|=control&16u;
    device_neutral=acquired && !input_focus.background && !mask;
    last_control=GetTickCount();
    if (!acquired || party_paused || gate_held || input_focus.background ||
        oso_local_menu_open() || !paired || !oso_scene_active()) {
        jano_tick=0;
        jano_blocked=1;
    }
    discard_stale_controls(last_control);
    if (awaiting_control && !receipts.resume_after && acquired && !input_focus.background && !party_paused &&
        !gate_held && !retry.slot && !level_change && !restarting && paired &&
        oso_control_source(world_tick,last_control,last_world)) {
        awaiting_control=0;
        sent=last_control-50u;
    }
    if ((awaiting_control || retry.slot) && acquired && !input_focus.background) {
        /* A jump begun in the blackout needs a new edge. A real foreground
         * key-up during the same blackout is sufficient to rearm it. */
        input_focus.blocked=(input_focus.blocked&~16u) | (mask&16u);
    }
    control=(!seat || !paired || awaiting_control || retry.slot || party_paused || (dead & (1u<<(seat-1))) ||
             oso_scene_active() || oso_local_menu_open()) ? 0u : oso_focus_sample(&input_focus,mask,acquired);
    /* Sample the same foreground step as the mask. A neutral release still
     * carries the camera basis while a moving actor slows down. */
    control_heading=0;
    if (heading_supported && acquired && seat && paired && !input_focus.background && !awaiting_control &&
        !retry.slot && !party_paused && !gate_held && !level_change && !restarting &&
        !(dead & (1u<<(seat-1))) && !oso_scene_active() && !oso_local_menu_open()) {
        unsigned heading=oso_camera_heading();
        if (heading<=65536u) control_heading=heading;
    }
    if (!acquired) {
        /* Missing hardware input is neutral on the wire, but cannot
           establish key release or anchor another prediction. */
        oso_jump_invalidate(&jump_pace);
        oso_history_reset(&history);
        oso_preview_cancel();
    } else {
        jump_pace.source=input_focus.background ? 0 : oso_control_source(oso_snapshot_tick(),last_control,last_world);
    }
    if ((track_inputs || edge_log) && seat && paired && !retry.slot && !party_paused) {
        ++prediction.step;
        if (edge_log && control!=edge_previous) {
            fprintf(edge_log,"EDGE %lu %u %u %lu %lu %d\n",prediction.step,
                    edge_previous,control,oso_snapshot_tick(),motion_epoch,seat);
            fflush(edge_log);
            edge_previous=control;
        }
    }
}
const OsoRemoteTrail *oso_remote_trail(int slot)
{
    return slot>=1 && slot<=4 && slot!=seat && paired && !party_paused &&
           !gate_held && !level_change && !restarting && !retry.slot &&
           !oso_scene_active() ? remote_trails+slot-1 : NULL;
}
int oso_position(int slot, float *xyz)
{
    if (!seat || !tick || !xyz || slot<1 || slot>4 || !paired ||
        !(oso_roster() & (1u<<(slot-1)))) return 0;
    if (slot>2) {
        if (!(current_extra.mask & (1u<<(slot-1)))) return 0;
        memcpy(xyz,current_extra.point[slot-3],sizeof(pos[0]));
        return 1;
    }
    memcpy(xyz,pos[slot-1],sizeof(pos[0])); return 1;
}
int oso_client_snapshot(float players[2][3])
{
    if (!seat || !paired || !tick) return 0;
    memcpy(players,pos,sizeof(pos));
    return seat;
}
const char *oso_world_line(void)
{
    return seat && paired && world_tick && tick==world_tick ? world : NULL;
}

