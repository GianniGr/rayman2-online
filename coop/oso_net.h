#ifndef OSO_NET_H
#define OSO_NET_H
#include <stdio.h>
#include <stdint.h>
int oso_join(const char *ipv4, unsigned short port);
void oso_leave(void);
int oso_seat(void);
int oso_dead(void);
int oso_restarted(void);
int oso_timer(void);
const char *oso_level(void);
const char *oso_level_request(void);
int oso_level_changed(void);
int oso_entry(unsigned char *previous, unsigned char *exit_id, unsigned char *counter);
const char *oso_rescue_notice(void);
unsigned long oso_rescue_generation(unsigned who);
void oso_request_rescue(unsigned target,unsigned long generation);
unsigned oso_roster(void);
typedef struct {
    unsigned capacity, owner, ready, can_start;
} OsoLobbyStatus;
extern OsoLobbyStatus oso_lobby_status;
void oso_lobby_confirm(void);
const char *oso_join_notice(int slot);
int oso_team_wipe(void);
int oso_encounter_held(void);
void oso_vote_scene_skip(void);
int oso_scene_votes(unsigned *eligible,unsigned *accepted);
const char *oso_scene_vote_title(void);
const char *oso_name(int slot);
void oso_set_name(const char *name);
int oso_labels(void);
void oso_set_labels(int enabled);
void oso_frame(void);
int oso_pending(void);
int oso_reconnecting(void);
const char *oso_recovery_notice(void);
int oso_controls_delayed(void);
int oso_link_stalled(void);
int oso_completed(void);
int oso_just_saved(void);
const char *oso_status(void);
#define OSO_JOIN_VERSION "Mod version mismatch"
#define OSO_JOIN_PROTOCOL "Incompatible mod protocol"
int oso_version_return_notice(void);
void oso_poll(void);
void oso_input_focus(int active);
unsigned oso_camera_heading(void);
void oso_send(unsigned mask, int acquired);
unsigned oso_player_keys(int slot);
unsigned oso_player_yaw(int slot);
unsigned oso_player_anim(int slot);
unsigned long oso_snapshot_tick(void);
unsigned long oso_sampled_input(void);
unsigned long oso_snapshot_epoch(void);
/* Presentation only: copy up to 16 entries from the current complete pair. */
typedef struct { unsigned long serial; unsigned source,kind; float xyz[3]; } OsoFire;
unsigned oso_fire_snapshot(OsoFire out[16]);
#ifdef OSO_CONTACT_GUEST
/* Presentation only. Copy the current complete set on the engine thread. */
typedef struct { unsigned key,weight; float xyz[3]; } OsoPendingLum;
unsigned oso_pending_snapshot(OsoPendingLum out[10]);
#endif
int oso_lesson_snapshot(unsigned long *episode,unsigned *guide,unsigned *pages,unsigned *released);
struct OsoRemoteTrail;
const struct OsoRemoteTrail *oso_remote_trail(int slot);
uint32_t oso_remote_time(void);
int oso_measure_correction(void);
void oso_preview_cancel(void);
int oso_preview_ready(void);
int oso_preview_airborne(void);
void oso_preview_local(const void *actor, uint64_t generation, const float before[3]);
int oso_preview_offset(const void *actor, uint64_t generation, float *x, float *y, float *z);
void oso_preview_report(int pass, float dx, float dy, float dz, int restored);
void oso_log_correction(const float before[3], const float target[3], const float after[3],
                        int riding);
int oso_local_menu_open(void);
int oso_party_paused(void);
void oso_cycle_spectator(void);
int oso_position(int seat, float *xyz);
int oso_client_snapshot(float players[2][3]);
const char *oso_world_line(void);
const char *oso_platform_frame(unsigned long tick);
/* Borrowed until the next poll. NULL means absent; phase 0 is an explicit release. */
struct OsoVehicleFrame;
const struct OsoVehicleFrame *oso_vehicle_frame(unsigned long tick);
void oso_pace(void);
int oso_world_slot_ready(unsigned long segment);
void oso_sync_credit(void);
int oso_health(int slot, int *maximum);
int oso_air_hud(char text[24]);
void oso_scene_disconnect(void);
int oso_scene_active(void);
unsigned long oso_scene_id(void);
unsigned long oso_scene_visit(void);
int oso_scene_current(unsigned long tick);
int oso_movie_snapshot(unsigned long actor,unsigned long *start);
/* Proximity-driven guest starts, within the first 20 host ticks only. */
int oso_movie_opening(unsigned long actor,unsigned long *start);
/* Complete poses only: up to eight distinct one-based personal IDs.
 * The caller resolves the actor and checks its native clip and frame limits. */
typedef struct { uint32_t actor,pose; } OsoMoviePose;
int oso_write_movie(FILE *out,unsigned long tick,unsigned long token,long movie,
                    unsigned long start,const OsoMoviePose *cast,unsigned count);
unsigned oso_movie_pose(unsigned long tick,unsigned long movie,unsigned long actor);
unsigned long oso_movie_preroll(void);
int oso_guest_return_pair(unsigned long n);
int oso_scene_enter_map(unsigned long revision);
int oso_scene_snapshot(unsigned long revision, unsigned long tick, unsigned long id);
int oso_scene_hide_actor(void *actor);
int oso_scene_begin(unsigned long token);
int oso_scene_finish(unsigned long token);
#endif
