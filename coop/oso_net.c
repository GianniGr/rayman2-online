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
static void oso_motion_reset(void)
{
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
    if (!++motion_epoch) ++motion_epoch;
}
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
    return seat && paired && at && at==world_tick && credit.tick==at &&
           current_cells.tick==at && !level_change && !restarting &&
           (current_cells.value[26]&0x100u);
}

void oso_sync_credit(void)
{
    static unsigned long logged;
    if (seat && paired && credit.tick && credit.tick==world_tick) {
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
    last_good=last_world=blocked_at=0;
    awaiting_control=blocked_write=device_neutral=0;
    input_bytes=0;
    input_write=OSO_UNSENT;
    memset(guest_leases,0,sizeof guest_leases);
    roster_seen=0;
    air_requested=air_owner=0;
    hud_air=next_air=(OsoHudAir){0};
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
    int total=oso_leave_packet(packet,sizeof packet,tx+skip,pending-skip), offset=0;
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
    sent = since - 50;
    status = retry.slot ? "Reconnecting" : "Connecting...";
    return 1;
}
int oso_join(const char *ip, unsigned short port)
{
    const char *code=getenv("OSO_COMPAT");
    oso_leave();
    package_code[0]=0;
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
static struct {
    unsigned long last,visit,epoch;
    uint32_t lease;
    int player;
    unsigned count;
    struct {
        uint32_t owned;
        unsigned long token,grant;
        char text[sizeof world];
    } frame[OSO_LEARN_WINDOW];
} oso_learn_history;

static void oso_learn_commit(unsigned long at)
{
    unsigned i=at%OSO_LEARN_WINDOW;
    unsigned long grant=0;
    if (!paired || seat<1 || seat>4 || !at || at!=world_tick || !motion_epoch ||
        !level_start || at<level_start || _stricmp(level,"Learn_10") ||
        !guest_leases[seat-1] || !timed_input || roster_pending ||
        active_tick!=at || !(active_mask&(1u<<(seat-1))) ||
        life_tick!=at || (dead&(1u<<(seat-1))) || gate_tick!=at || gate_held ||
        scene_tick!=at || !oso_scene_current(at) || level_start!=oso_scene_visit() ||
        current_cells.tick!=at || credit.tick!=at || level_change || restarting ||
        party_paused || oso_reconnecting() || oso_link_stalled() || oso_completed())
        goto reject;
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
    oso_learn_history.frame[i].owned=current_cells.value[26];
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
    unsigned i=at%OSO_LEARN_WINDOW;
    int movie=grant && at>=grant+2ul;
    if (!at || at>through || through!=world_tick || through!=oso_learn_history.last ||
        through-at>=oso_learn_history.count || !paired || player<1 || player>4 ||
        seat!=player || player!=oso_learn_history.player ||
        epoch!=motion_epoch || epoch!=oso_learn_history.epoch ||
        level_start!=oso_learn_history.visit || guest_leases[player-1]!=oso_learn_history.lease ||
        (key!=840 && key!=841) || (grant && key!=841) ||
        oso_learn_history.frame[i].token!=(movie ? current_movie.token : 0ul) ||
        oso_learn_history.frame[i].grant!=(movie ? grant : 0ul) ||
        !!(oso_learn_history.frame[i].owned & (1u<<(key-833u)))!=(grant && at>=grant))
        return NULL;
    return oso_learn_history.frame[i].text;
}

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
            if (!strcmp(s,"ERROR BUILD")) error="Build differs - use same ZIP";
            else if (!strcmp(s,"ERROR DATA")) error="Game data differs - run Setup";
            else if (!strcmp(s,"ERROR FULL")) error="Server full - try later";
            else if (!strcmp(s,"ERROR TIMEOUT")) error="Join timed out - retry";
            else if (!strcmp(s,"ERROR RESUME") && retry.slot) {
                /* The old socket may still be draining on the host. */
                lost_connection("Original seat unavailable");
                return 0;
            }
            else if (!strcmp(s,"ERROR PROTOCOL") || !strcmp(s,"FULL") || !strncmp(s,"COMPAT ",7) ||
                     (!package_ack && !strncmp(s,"ID ",3))) error="Protocol - use same ZIP";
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
        pending = snprintf(tx,sizeof(tx),"%sROSTER\nGENERATIONS\nCREDITS\nFLAGS\nCELLS\nPLATFORMS\nRIDERS\nHEALTH\nSCENES\nMOVIES\nCAST1\nJANO1\nVOTES\nGATES\nEXTRA\nVEHICLE\nKEYS\nPAUSE\nCOMPLETE\nSAVED\nACTIVE\nDETAILS\nWREF\nTIMED\nHEADING\nJUMPEDGES\n%s%s%s%s%sBASELINE\n",
            retry.slot ? "" : "CLAIM\n",air_requested ? "AIRHUD 1\n" : "",
            track_inputs ? "SAMPLES\n" : "",pref[0] ? "NAME " : "", pref, pref[0] ? "\n" : "");
        if (pending<=0 || pending>=(int)sizeof tx) return 0;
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
    if (waiting_token) {
        /* Missing rotation is never a successful resume. Keep the original
         * deadline if this is a late greeting from a different admission. */
        lost_connection("Missing seat confirmation");
        return 0;
    }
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
        if (party_paused) {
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
        level_start=n;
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
        if (!oso_guest_generations(guest_leases,s,(unsigned)seat,&reused)) return 0;
        if (reused) {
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
            oso_motion_reset();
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
            oso_motion_reset();
            audience_epoch=paired && !retry.slot && !restarting && !level_change &&
                level_start && !_stricmp(level,"Ski_60") && oso_scene_active();
            clear_movies();
            vote_tick=vote_token=poll_token=0;
        }
        /* A survivor can drop before the host's next gated LIFE record. */
        if (mask!=roster) hud_air=next_air=(OsoHudAir){0};
        if (roster & ~mask) roster_pending=1;
        invalidate_vehicle_members(roster & ~mask);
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
        if (!oso_flags_decode(&frame,s)) return 0;
        if (frame.tick>incoming && frame.tick>pending_flags.tick) pending_flags=frame;
        return 1;
    }
    if (!strncmp(s,"CELLS ",6)) {
        OsoCellFrame frame;
        if (!oso_cells_decode(&frame,s)) return 0;
        if (frame.tick>incoming && frame.tick>pending_cells.tick) pending_cells=frame;
        return 1;
    }
    if (!strncmp(s,"CREDIT ",7)) {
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
        if (n>life_tick) {
            life_tick=n;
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
            incoming=n;
            next_paired=second;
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
    if (!strncmp(s,"WREF ",5)) {
        static char expanded[sizeof world];
        if (!oso_world_expand(expanded,sizeof expanded,s,world,world_tick,incoming)) {
            /* A missing base cannot safely be guessed. The existing bounded
             * ticket retry obtains a new self-contained baseline. */
            lost_connection("World changed - reconnect");
            return 0;
        }
        s=expanded;
    }
    if (sscanf(s,"WORLD %lu",&n)==1 && n>0 && n<=incoming) {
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
            if (scene_tick==n) {
                if (poll_token!=next_scene) poll_token=0;
                if (vote_token!=next_scene) vote_tick=vote_token=0;
                if (!level_start) oso_scene_enter_map(1);
                oso_scene_snapshot(level_start ? level_start : 1, n, next_scene);
            }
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
                if (first_pair && oso_team_wipe() && !next_dead && !(gate_tick==n && next_gate)) {
                    restarting=1;
                    oso_motion_reset();
                }
                dead=next_dead & (int)oso_roster();
                seconds=next_seconds;
                roster_pending=0;
            }
            if (gate_tick==n) gate_held=next_gate;
            /* A recovered client can receive the previous engine's final
             * all-dead baseline during a checkpoint restore. Keep polling
             * and sending neutral heartbeats until one living seat returns.
             * Established clients still see the wipe and countdown. */
            if (paired && (!first_pair || level_change || restarting) && oso_team_wipe())
                paired=0;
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
            oso_learn_commit(n);
            last_world=last_packet=GetTickCount();
            if (paired) last_good=last_world;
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
    static int checked;
    if (!checked) {
        const char *port = getenv("OSO_TEST_PORT");
        checked=1;
        scripted_guest=getenv("R2_REGRESS_OUT")!=NULL;
        if (port && getenv("R2_REGRESS_OUT") && !getenv("OSO_DIR") &&
            sock==INVALID_SOCKET && atoi(port)>0 && atoi(port)<=65535)
            oso_join("127.0.0.1",(unsigned short)atoi(port));
    }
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
        pending-=input_bytes;
        memmove(tx,tx+input_bytes,pending);
        input_bytes=0;
        prediction.remaining=0;
        sent=now-50u;
    }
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
                pending+=snprintf(tx+pending,sizeof tx-pending,"SKIP %lu %lu\n",vote_tick,vote_token);
            vote_tick=vote_token=0;
        }
        if (dirty) {
            const char *name=pref;
            while (*name==' ') ++name;
            if (!*name) name = fallback[seat-1];
            pending+=snprintf(tx+pending,sizeof tx-pending,"NAME %s\n",name);
            dirty=0;
        }
    }
    if (pending) {
        if (!blocked_write) {
            blocked_write=1;
            blocked_at=GetTickCount();
        }
        count=send(sock,tx,pending,0);
        if (count<0 && WSAGetLastError()==WSAEWOULDBLOCK) return;
        if (count<=0) { lost_connection("Send failed"); return; }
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
    }
}
void oso_send(unsigned mask, int acquired)
{
    /* Called once after a local playing step. Network and draw-only polls
       do not advance this counter, including coalesced host snapshots. */
    refresh_input_focus();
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

