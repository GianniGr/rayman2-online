/* Included once by GameEng.c after the view and life adapters. */
#ifndef OSO_DIRECTOR_H
#define OSO_DIRECTOR_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef OSO_DIRECTOR_TEST
#include "AI/AI_types.h"
#include "oso_scene.h"
#else
#include "../view/oso_scene.h"
#endif

typedef struct {
    char level[16], event[16], destination[16];
    long actor, family, model;
    int reflex;
    unsigned long from, to, group;
} OsoRule;

static OsoRule oso_rules[256];
static int oso_count, oso_ready, oso_visit_started, oso_kind;
static FILE *oso_trace;
static FILE *oso_ai_log;
long oso_ai_watch;
static long oso_watch_ids[8];
static unsigned oso_watch_count;

/* Preserve the single-actor and pool modes. A small list can correlate a
   puzzle's native object, controller and reward on the same host ticks. */
static long oso_watch_parse(const char *s)
{
    unsigned n = 0, i;
    oso_watch_count = 0;
    if (!s || !*s) return 0;
    if (!strcmp(s,"pool")) return -1;
    for (;;) {
        size_t len = strspn(s,"0123456789");
        long id;
        if (!len || len>5 || n>=sizeof oso_watch_ids / sizeof *oso_watch_ids) return 0;
        id = strtol(s,NULL,10);
        if (id<1 || id>65536) return 0;
        for (i=0;i<n;++i) if (oso_watch_ids[i]==id) return 0;
        oso_watch_ids[n++] = id;
        s += len;
        if (!*s) break;
        if (*s++!=',') return 0;
    }
    oso_watch_count = n;
    return n==1 ? oso_watch_ids[0] : -2;
}

static int oso_watch_actor(long id)
{
    unsigned i;
    if (oso_ai_watch!=-2) return oso_ai_watch==id;
    for (i=0;i<oso_watch_count;++i) if (oso_watch_ids[i]==id) return 1;
    return 0;
}
static unsigned long oso_serial, oso_outer, oso_group, oso_cut, oso_cut_group;
static unsigned long oso_terminal_group, oso_terminal_token, oso_final_group;
/* Keep the life token while a reviewed terminal waits for an outro. Only
   the end of the engine step can establish that a fighter survived it. */
enum OsoEncounterStage {
    OSO_ENCOUNTER_IDLE, OSO_ENCOUNTER_ACTIVE, OSO_ENCOUNTER_PHASE,
    OSO_ENCOUNTER_ENDING, OSO_ENCOUNTER_RELEASED, OSO_ENCOUNTER_DEFEATED
};
static enum OsoEncounterStage oso_stage;
static unsigned long oso_phase_count;
static int oso_pending_finale;
static long oso_movie_actor, oso_entry_actor;
static unsigned long oso_movie_start, oso_movie_token;
static long oso_credits_caller;
/* Multiple exits can wait for different members of a split party at once.
   Record only fixed, identified actors. Recheck identity on every query. */
typedef struct {
    void *actor;
    long id, family, model;
    unsigned long state;
} OsoPortal;
static OsoPortal oso_portals[32];
/* The ending selector has a separate, distance-based revisit path.
   Never start a movie or open the portal from that distance alone. */
static struct {
    void *gate, *ready[4];
    unsigned long outside_owner[4];
    unsigned long state, frame;
    long pending;
    void *cage;
    unsigned long cage_frame, cage_state;
    unsigned long approach_frame, selected_frame;
    unsigned approach_seat;
    unsigned selected_movies;
    void *dialogue;
    unsigned long prompt_token, answered;
} oso_learn_hub;
/* Controller shutdown is not a cinematic, a victory or a transfer. The
 * lower chamber's separate OLD_THX actor must actually enter playback. */
static void *oso_guardian_controller;
/* Helic_30 actor 14 tests DistanceToPerso before type 52 contact in
   intelligence 5 and 6. These phases describe a placement hazard only. */
static struct {
    void *actor;
    unsigned long phase;
} oso_guardian_contact;
static struct {
    int stopped;
    void *controller;
    unsigned long pending;
} oso_guardian_outro;
static const char *oso_scene_destination;
unsigned long oso_campaign_final_group(void) { return oso_final_group; }
int oso_scripted_entry(void) { return oso_entry_actor != 0; }
long oso_entry_controller(void) { return oso_entry_actor; }
/* The director already pairs accepted starts and ends by token. Adjacent
   or nested sequences keep control until both locks have cleared. */
int oso_control_sequence(void)
{
    if (oso_scene_destination || oso_final_group) return -1;
    return oso_cut || oso_scripted_entry() || oso_kind == OSO_SCRIPTED_PART;
}

/* A native exit can switch out of ModePlaying during the AI traversal,
   before life_tick is allowed to consume this frame's death notifications. */
unsigned oso_campaign_deaths(void)
{
    unsigned dead = (unsigned)oso_dead_mask();
#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_ENCOUNTER_FIXTURE)
    dead |= oso_new_deaths;
#endif
    return dead & 15u;
}

#ifndef OSO_DIRECTOR_TEST
static void oso_mine_loss_reset(void);
static int oso_morb_air_arrival(const float xyz[3]);
static int oso_morb_air_rider(unsigned seat,HIE_tdstSuperObject *hero,const float xyz[3]);
static void oso_mine_movie_flush(void);
static unsigned long oso_mine_movie_prompt(void);
static unsigned long oso_ski_movie_prompt(void);
static unsigned long oso_rc_token(void);
static unsigned long oso_rf_prompt(void);
static unsigned long oso_tm_prompt(void);
static void oso_tm_trace(unsigned long);
static unsigned long oso_rodeo_prompt(void);
static void oso_rodeo_trace(unsigned long);
static unsigned long oso_ski_rescue_prompt(void);
static void oso_ski_rescue_flush(void);
static unsigned long oso_opening_prompt(void);
static void oso_opening_flush(void);
static void oso_clark_movie_flush(void);
static unsigned long oso_clark_movie_prompt(void);
static unsigned long oso_jail_prompt(void);
static unsigned long oso_vulca_prompt(void);
static unsigned long oso_g20_prompt(void);
static void oso_g20_flush(void);
static unsigned long oso_learn_movie_prompt(void);
static unsigned oso_learn_children_pose(void);
static void oso_learn_movie_flush(void);
static unsigned long oso_jano_prompt(void);
static int oso_jano_publish(unsigned long,unsigned long *,unsigned *,unsigned *);
#endif
void oso_campaign_boundary(const char *event, unsigned long tick, const char *map,
                           unsigned long group)
{
    if (!strcmp(event,"WIPE")) {
#ifndef OSO_DIRECTOR_TEST
        oso_mine_loss_reset();
#endif
        oso_stage=OSO_ENCOUNTER_DEFEATED;
        oso_pending_finale=0;
        oso_terminal_group=oso_terminal_token=oso_final_group=0;
    }
    if (!oso_trace || !oso_visit_started) return;
    if (oso_ai_log) fflush(oso_ai_log);
    if (oso_credits_caller && oso_movie_actor && !oso_final_group &&
        (!strcmp(event,"DISMISS") || !strcmp(event,"FINALE")))
        fprintf(oso_trace,"CREDITS %lu %ld %lu %ld\n",tick,oso_movie_actor,oso_cut,oso_credits_caller);
#ifndef OSO_DIRECTOR_TEST
    if (!strcmp(event,"EXIT")) oso_tm_trace(tick);
    if (!strcmp(event,"EXIT")) oso_rodeo_trace(tick);
#endif
    fprintf(oso_trace,"BOUNDARY %lu %s %s %lu\n",tick,event,map,group);
    fflush(oso_trace);
}
void oso_cancel_finale(void)
{
    /* A wipe must consume the pending edge even if the party recovers in
       the same process. Require a new verified terminal and finale pair. */
    oso_terminal_group = oso_terminal_token = oso_final_group = 0;
    oso_pending_finale=0;
}
static int oso_collect;
static float oso_arrival[3];

static int oso_director_map_equal(const char *a, const char *b)
{
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
        if (x != y) return 0;
    }
    return *a == *b;
}

static int oso_director_map(const char *level)
{
    return *level && strlen(level) <= 15 && !oso_director_map_equal(level,"Menu") &&
           !level[strspn(level,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")];
}

unsigned long oso_reviewed_exit(const char *target)
{
    return oso_cut && oso_scene_destination && oso_director_map_equal(target,oso_scene_destination)
           ? oso_cut_group : 0;
}

int oso_credits_movie(const char *from, unsigned long group)
{
    int i;
    if (!oso_movie_actor || !oso_cut || oso_outer || oso_entry_actor) return 0;
    for (i=0;i<oso_count;i++) {
        OsoRule *r=oso_rules+i;
        if (r->group==group && !strcmp(r->event,"SCENE_TO_EXIT") &&
            oso_director_map_equal(from,r->level) &&
            oso_director_map_equal(g_stEngineStructure.szLevelName,r->destination)) return 1;
    }
    return 0;
}

/* Mapmonde QA only. Keep the strict event and AI trace formats intact.
   The engine can already be in ModeChangeLevel when the native call returns. */
static FILE *oso_hub_guard_log(void)
{
    const char *path, *expected, *campaign, *dir;
    if (oso_seat() || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Mapmonde"))
        return NULL;
    path=getenv("OSO_HUB_GUARD_LOG");
    if (!path || !*path) return NULL;
    expected=getenv("OSO_EXPECT_MAP");
    campaign=getenv("OSO_CAMPAIGN");
    dir=getenv("OSO_DIR");
    return expected && oso_director_map_equal(expected,"Mapmonde") &&
           campaign && !strcmp(campaign,"1") && dir && *dir ? fopen(path,"ab") : NULL;
}

/* A confirmed native menu request must come from this level's World
   controller. Neither the hotkey nor an unrelated menu transition suffices. */
void oso_note_map_caller(void *actor, int change_map)
{
    char family[16],model[16];
    MS_tdxHandleToStandardGame st;
    FILE *log=oso_hub_guard_log();
#ifdef OSO_SURVIVORS_H
    oso_survivor_request(actor);
#endif
    if (log) {
        fprintf(log,"RETURN %lu mode=%d changing=%d\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                (int)g_stEngineStructure.eEngineMode,
                g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel);
        fclose(log);
    }
    oso_credits_caller=0;
    if (!change_map || !oso_movie_actor || !actor ||
        g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel) return;
    st=oso_std((HIE_tdstSuperObject *)actor);
    if (!st || st->otObjectPersonalType<0 || st->otObjectPersonalType>=65536) return;
    oso_type_label(family,st->otObjectFamilyType,0);
    oso_type_label(model,st->otObjectModelType,1);
    if (oso_director_map_equal(family,"World") && !strncmp(model,"Level",5) &&
        oso_director_map_equal(model+5,g_stEngineStructure.szLevelName))
        oso_credits_caller=st->otObjectPersonalType+1;
}

long oso_credits_controller(void) { return oso_credits_caller; }

static int oso_director_host(void)
{
    const char *path, *enabled, *expected;
    const char *level = g_stEngineStructure.szLevelName;
    if (oso_seat() || g_stEngineStructure.eEngineMode != E_EM_ModePlaying) return 0;
    path = getenv("OSO_DIR");
    enabled = getenv("OSO_CAMPAIGN");
    expected = getenv("OSO_EXPECT_MAP");
    return path && *path && enabled && !strcmp(enabled, "1") && oso_director_map(level) &&
           (!expected || !*expected || oso_director_map_equal(expected,level));
}

/* During a lethal capture the hero can retain HP until PlayerIsDead.
   Do not grant contact, gather or an exit to that seat in the meantime.
   Keep this separate from the death mask. Only native notifications may
   start respawn timers or commit a wipe. */
static unsigned oso_campaign_live(unsigned require_active)
{
    unsigned live=oso_active_roster() & oso_combat_roster() & ~oso_campaign_deaths() & 15u;
    int i;
    for (i=0;i<4;i++) if (live & (1u<<i)) {
        HIE_tdstSuperObject *hero=oso_player_actor(i+1);
        MS_tdxHandleToStandardGame st=hero ? oso_std(hero) : NULL;
        /* HP can reach zero before either the terminal AI or PlayerIsDead.
           A cinematic may temporarily hide its hero, so require activation
           for physical contacts, regroup placement and return to play. */
        if (!st || st->otObjectFamilyType || st->otObjectModelType || !st->ucHitPoints ||
            (require_active && (!(st->ucMiscFlags & GAM_C_Active) || !hero->hGlobalMatrix)) ||
            (st->ucMiscFlags & GAM_C_DesactivateAtAll) || oso_hero_terminal(hero))
            live&=~(1u<<i);
    }
    return live;
}

static unsigned oso_campaign_survivors(void) { return oso_campaign_live(0); }

/* Personal IDs can be shared by clones. Record pointer equality, not
   addresses. A reserved owner alone does not establish a bound seat. */
static void oso_hub_guard_actor(FILE *log, unsigned seat, HIE_tdstSuperObject *so, void *caller)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    char family[16]="-", model[16]="-";
    if (st) {
        oso_type_label(family,st->otObjectFamilyType,0);
        oso_type_label(model,st->otObjectModelType,1);
    }
    fprintf(log,"ACTOR seat=%u owner=%lu bound=%d main=%d caller=%d id=%ld family=%ld:%s model=%ld:%s"
                " hp=%u/%u flags=%u matrix=%d terminal=%u\n",
            seat,seat ? oso_owner_id(seat-1) : 0ul,!!so,
            so && so==g_stEngineStructure.g_hMainActor,so && so==caller,
            st ? (long)st->otObjectPersonalType+1 : 0L,
            st ? (long)st->otObjectFamilyType : -1L,family,
            st ? (long)st->otObjectModelType : -1L,model,
            st ? (unsigned)st->ucHitPoints : 0u,st ? (unsigned)st->ucHitPointsMax : 0u,
            st ? (unsigned)st->ucMiscFlags : 0u,so && so->hGlobalMatrix,
            seat && st ? oso_hero_terminal(so) : 0u);
}

void oso_trace_map_guard(void *actor, int allowed, int locked, int autosave, const char *literal)
{
    FILE *log=oso_hub_guard_log();
    unsigned i;
    if (!log) return;
    fprintf(log,"GUARD %lu mode=%d active=%u combat=%u dead=%u deaths=%u live=%u"
                " allow=%d lock=%d autosave=%d literal=%.29s\n",
            (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
            (int)g_stEngineStructure.eEngineMode,oso_active_roster(),oso_combat_roster(),
            (unsigned)oso_dead_mask(),oso_campaign_deaths(),oso_campaign_survivors(),
            allowed,locked,autosave,literal ? literal : "-");
    oso_hub_guard_actor(log,0,actor,actor);
    for (i=1;i<=4;++i) oso_hub_guard_actor(log,i,oso_player_actor(i),actor);
    fclose(log);
}

#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_ENCOUNTER_FIXTURE)
static int oso_guardian_landing_clear(const OsoStand *landing)
{
    HIE_tdstSuperObject *so;
    if (!oso_guardian_contact.actor || !gp_stDynamicWorld ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Helic_30")) return 1;
    /* Resolve the fixed actor again. Never dereference a remembered
       address after a kill, reload or hierarchy change. Compare the
       actual candidate, which can trail a moving teammate by two units. */
    for (so=gp_stDynamicWorld->hFirstElementDyn; so; so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st;
        MTH3D_tdstVector *pos;
        float x,y,z;
        if (so!=oso_guardian_contact.actor) continue;
        st=oso_std(so);
        if (!st || st->otObjectPersonalType!=13 || st->otObjectFamilyType!=11 ||
            st->otObjectModelType!=13 || !(st->ucMiscFlags&GAM_C_Active) ||
            (st->ucMiscFlags&GAM_C_DesactivateAtAll) || !oso_boss_identity(so)) return 1;
        if (!so->hGlobalMatrix) return 0;
        pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
        if (!pos || !oso_stand_valid(pos)) return 0;
        x=landing->pos.xX-pos->xX;
        y=landing->pos.xY-pos->xY;
        z=landing->pos.xZ-pos->xZ;
        return x*x+y*y+z*z >= (oso_guardian_contact.phase==5 ? 64.0f : 9.0f);
    }
    return 1;
}
#endif

/* Mapmonde.sna: fixed YAM_Pastille ID and one-based World unlock key.
   33 is unlinked. The native script owns the destination and overrides. */
extern int oso_world_cell_value(unsigned index,unsigned *value);
static const struct { long id; unsigned key; } oso_hub_profile[]={
    {13,960},{14,961},{15,964},{16,966},{17,967},{18,969},{19,970},
    {20,972},{21,975},{22,976},{23,979},{24,981},{25,985},{26,988},
    {27,990},{28,992},{29,993},{30,1000},{31,1002},{32,1005},{81,1007}
};
enum { OSO_HUB_MARKERS=sizeof oso_hub_profile / sizeof *oso_hub_profile };

/* Multiple markers can enter behavior 3 together. Bind each native edge
   separately and remember which owners can still represent the party. */
static struct {
    void *actor;
    unsigned long owners[4];
} oso_hub_markers[OSO_HUB_MARKERS];

static void oso_hub_marker_edge(void *actor, const OsoRule *edge)
{
    unsigned i, index=OSO_HUB_MARKERS;
    if (edge->reflex || !oso_director_map_equal(edge->level,"Mapmonde")) return;
    for (i=0;i<OSO_HUB_MARKERS;++i) {
        if (oso_hub_markers[i].actor==actor) oso_hub_markers[i].actor=NULL;
        if (oso_hub_profile[i].id==edge->actor) index=i;
    }
    if (index==OSO_HUB_MARKERS) return;
    oso_hub_markers[index].actor=NULL;
    if (edge->family!=11 || edge->model!=12 || edge->from!=2 || edge->to!=3) return;
    oso_hub_markers[index].actor=actor;
    for (i=0;i<4;++i)
        oso_hub_markers[index].owners[i]=oso_player_actor(i+1) ? oso_owner_id(i) : 0;
}

static int oso_hub_identity(HIE_tdstSuperObject *so, MS_tdxHandleToStandardGame st,
                            long family, long model, const char *family_name, const char *model_name)
{
    char name[16];
    if (!st || st->otObjectFamilyType!=family || st->otObjectModelType!=model ||
        st->ucHitPoints || st->ucHitPointsMax || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&GAM_C_DesactivateAtAll) || !so->hGlobalMatrix) return 0;
    oso_type_label(name,family,0);
    if (strcmp(name,family_name)) return 0;
    oso_type_label(name,model,1);
    return !strcmp(name,model_name);
}

#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_HUB_DELEGATE_FIXTURE)
#include "oso_hub_delegate.h"
#else
#define oso_hub_delegate_request() 1
#define oso_hub_retry(actor) 0
#endif

/* YAM_Lums is a 0/0 navigation cursor, never a gameplay survivor. Only
   the selected marker can speak for it. Re-resolve every occupied seat:
   an empty main template, a pool ID or a retained lease alone cannot vote. */
static int oso_hub_map_request(HIE_tdstSuperObject *actor)
{
    unsigned i, index, eligible, bit, word;
    MS_tdxHandleToStandardGame st;
    if (!actor || actor==g_stEngineStructure.g_hMainActor ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || oso_stage==OSO_ENCOUNTER_DEFEATED ||
        oso_party_paused() || oso_reconnecting() || oso_life_wiped()) return 0;
    for (index=0;index<OSO_HUB_MARKERS && oso_hub_markers[index].actor!=actor;++index) {}
    if (index==OSO_HUB_MARKERS) return 0;
    for (i=1;i<=4;++i) if (actor==oso_player_actor(i)) return 0;
    st=oso_std(actor);
    if (!st || st->otObjectPersonalType!=oso_hub_profile[index].id-1 ||
        !oso_hub_identity(actor,st,11,12,"pastille","YAM_Pastille")) {
        oso_hub_markers[index].actor=NULL;
        return 0;
    }
    bit=oso_hub_profile[index].key-1;
    if (!oso_world_cell_value(bit/32,&word) || !(word & (1u<<(bit%32)))) return 0;
    eligible=oso_active_roster() & oso_combat_roster() & ~oso_campaign_deaths() & 15u;
    for (i=0;i<4;++i) {
        HIE_tdstSuperObject *cursor=oso_player_actor(i+1);
        unsigned long owner=oso_hub_markers[index].owners[i];
        if (!(eligible & (1u<<i)) || !owner || owner!=oso_owner_id(i) || !cursor ||
            (cursor==g_stEngineStructure.g_hMainActor)!=(i==0)) continue;
        st=oso_std(cursor);
        /* Always slots are allocated in join order, not by seat number. */
        if (!st || (i ? st->otObjectPersonalType<65536 || st->otObjectPersonalType>65538
                     : st->otObjectPersonalType!=34)) continue;
        if (oso_hub_identity(cursor,st,9,14,"Lums","YAM_Lums") &&
            !oso_hero_terminal(cursor)) return 1;
    }
    return 0;
}

/* A native change request updates the engine mode synchronously, but other
   actors can still run in the current traversal. Preserve the first exit.
   Controller requests can represent any survivor, including a sparse party. */
int oso_allow_map_request(void *actor)
{
    const char *expected=getenv("OSO_EXPECT_MAP"), *campaign=getenv("OSO_CAMPAIGN");
    const char *dir=getenv("OSO_DIR");
    unsigned alive;
    int i;
    if (oso_seat() || !campaign || strcmp(campaign,"1") || !dir || !*dir) return 1;
    if (oso_director_map_equal(g_stEngineStructure.szLevelName,"Mapmonde"))
        return expected && oso_director_map_equal(expected,"Mapmonde") &&
               oso_hub_map_request(actor) && (oso_hub_delegate_request() || oso_hub_retry(actor));
    if (!expected || !*expected || !oso_director_map_equal(expected,g_stEngineStructure.szLevelName)) return 1;
    if (g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel) return 0;
    alive=oso_campaign_survivors();
    if (!actor || !alive) return 0;
    /* The engine retains the seat-one template even when the roster lookup
       hides it. Its own requests still require a living first player. */
    if (actor && actor==g_stEngineStructure.g_hMainActor) return !!(alive&1u);
    for (i=1;i<=4;i++)
        if (actor && actor==oso_player_actor(i)) return !!(alive&(1u<<(i-1)));
    /* A disconnected clone can still execute the rest of its AI traversal.
       An unbound hero is never a World controller. */
    {
        MS_tdxHandleToStandardGame st=oso_std((HIE_tdstSuperObject *)actor);
        return st && (st->otObjectFamilyType || st->otObjectModelType);
    }
}

static int oso_same_edge(const OsoRule *a, const OsoRule *b)
{
    return a->actor == b->actor && a->model == b->model && a->family == b->family &&
           a->reflex == b->reflex && a->from == b->from && a->to == b->to &&
           oso_director_map_equal(a->level, b->level);
}

/* Exact host-local allowlist. Reject ambiguous rows and malformed files as a unit. */
static int oso_read_rules(FILE *file)
{
    char line[256], extra, actor[8], family[10], model[10], channel[2];
    char from[6], to[6], group[10];
    int n = 0, j;
    while (fgets(line, sizeof line, file)) {
        OsoRule r = {0};
        int used = 0;
        if (line[0] == '#' || line[0] == '\n') continue;
        if (n == 256 || (!strchr(line, '\n') && !feof(file)) ||
            sscanf(line, "%15[A-Za-z0-9_]%*[ \t]%7[0-9]%*[ \t]%9[0-9]%*[ \t]%9[0-9]"
                         "%*[ \t]%1[01]%*[ \t]%5[0-9]%*[ \t]%5[0-9]%*[ \t]%15[A-Z_]"
                         "%*[ \t]%9[0-9]%n",
                   r.level,actor,family,model,channel,from,to,r.event,group,&used) != 9)
            return 0;
        if (!strcmp(r.event,"SCENE_TO_EXIT")) {
            if (sscanf(line+used,"%*[ \t]%15[A-Za-z0-9_] %c",r.destination,&extra) != 1 ||
                !oso_director_map(r.destination) || oso_director_map_equal(r.destination,r.level))
                return 0;
        } else if (line[used + strspn(line+used," \t\r\n")]) return 0;
        r.actor = strtol(actor,NULL,10);
        r.family = strtol(family,NULL,10);
        r.model = strtol(model,NULL,10);
        r.reflex = channel[0] - '0';
        r.from = strtoul(from,NULL,10);
        r.to = strtoul(to,NULL,10);
        r.group = strtoul(group,NULL,10);
        if (!oso_director_map(r.level) || !r.group || r.actor < 1 || r.actor > 1000000 ||
            r.from > 65535 || !r.to || r.to > 65535 || r.from == r.to) return 0;
        if (strcmp(r.event,"SCENE") && strcmp(r.event,"SCENE_TO_EXIT") && strcmp(r.event,"END_SCENE") &&
            strcmp(r.event,"BOSS") && strcmp(r.event,"SCRIPT") &&
            strcmp(r.event,"GATHER") && strcmp(r.event,"PHASE") && strcmp(r.event,"END_BOSS") &&
            strcmp(r.event,"END_SCRIPT") && strcmp(r.event,"FINALE")) return 0;
        for (j = 0; j < n; ++j) if (oso_same_edge(&r, &oso_rules[j])) return 0;
        oso_rules[n++] = r;
    }
    /* Reject incomplete rule files before any activation can strand the
       party. The two pursuit-only probes in qa/enemy_sync.py deliberately
       retain their test lock through shutdown. */
    for (j=0; j<n; ++j) {
        const OsoRule *r=oso_rules+j;
        int k;
        if (strcmp(r->event,"BOSS") && strcmp(r->event,"SCRIPT")) continue;
        if (r->group==9001 && !strcmp(r->event,"BOSS") && !r->reflex && r->to==2 &&
            ((oso_director_map_equal(r->level,"Helic_30") && r->actor==14 &&
              r->family==11 && r->model==13 && r->from==1) ||
             (oso_director_map_equal(r->level,"Rhop_10") && r->actor==20 &&
              r->family==16 && r->model==19 && r->from==17))) continue;
        for (k=0;k<n;++k) {
            const OsoRule *other=oso_rules+k;
            if (r->group==other->group && oso_director_map_equal(r->level,other->level) &&
                !strncmp(other->event,"END_",4) && !strcmp(other->event+4,r->event)) break;
        }
        if (k==n) return 0;
    }
    return ferror(file) ? 0 : n;
}

static void oso_rule_error(void)
{
    const char *dir = getenv("OSO_DIR");
    char path[4096];
    FILE *f;
    if (!dir || !*dir || strlen(dir) + sizeof("/campaign-rules-error.txt") > sizeof path)
        return;
    sprintf(path,"%s/campaign-rules-error.txt",dir);
    f = fopen(path,"wt");
    if (f) {
        fputs("Configured campaign rules are missing, empty, ambiguous or malformed.\n",f);
        fclose(f);
    }
}

static void oso_director_init(void)
{
    const char *trace = getenv("OSO_EVENT_TRACE"), *rules = getenv("OSO_CAMPAIGN_RULES");
    const char *watch = getenv("OSO_AI_WATCH");
    FILE *f;
    oso_ready = 1;
    if (trace && *trace) oso_trace = fopen(trace,"a");
    if (oso_trace && watch && *watch) {
        char path[4096];
        long id = oso_watch_parse(watch);
        if (id && strlen(trace)+sizeof(".ai")<=sizeof path) {
            sprintf(path,"%s.ai",trace);
            oso_ai_log = fopen(path,"a");
            if (oso_ai_log) oso_ai_watch = id;
        }
    }
    if (rules && *rules && (f = fopen(rules,"r")) != NULL) {
        oso_count = oso_read_rules(f);
        fclose(f);
    }
    if (rules && *rules && !oso_count) oso_rule_error();
}

void oso_ai_observe(void *actor, unsigned rule, const char *node, int result)
{
    MS_tdxHandleToStandardGame st;
    if (!oso_ai_log || !oso_visit_started || !actor || !node) return;
    st = oso_std((HIE_tdstSuperObject *)actor);
    if (!st || st->otObjectPersonalType < 0 || st->otObjectPersonalType >= 1000000) return;
    /* A separate world controller can issue the watched actor's transfer. */
    if (oso_ai_watch==-1) {
        /* One-based IDs 65537..66560 correspond to the tracked pool slots. */
        if (st->otObjectPersonalType<65536 || st->otObjectPersonalType>=65536+1024) return;
    } else if (!oso_watch_actor(st->otObjectPersonalType+1) &&
        (result != -1 || strcmp(node,"eProc_ChangeMap") && strcmp(node,"eProc_ChangeMapNoAutosave"))) return;
    fprintf(oso_ai_log,"%s %lu %ld %u %s %d\n",g_stEngineStructure.szLevelName,
            (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
            st->otObjectPersonalType+1,rule,node,result);
}

#ifndef OSO_DIRECTOR_TEST
static void oso_razor_begin(void);
static void oso_ri_begin(void);
#include "oso_temple_fight.h"
#endif

#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
#define OSO_LESSON_HOST
static void oso_water_visit(void);
static void oso_lesson_clear(void);
static void oso_lesson_retire(void *);
static void oso_lesson_poll(void *,void *,void *,int,long);
#endif
/* One boundary per native visit, including restarts on the same level. */
static void oso_director_visit(void)
{
    if (oso_visit_started || !oso_director_host()) return;
    if (!oso_ready) oso_director_init();
#ifdef OSO_LESSON_HOST
    oso_water_visit();
    oso_lesson_clear();
#endif
    oso_visit_started = 1;
#ifndef OSO_DIRECTOR_TEST
    oso_razor_begin();
    oso_ri_begin();
    oso_temple_fight_visit();
#endif
    if (oso_trace) {
        fprintf(oso_trace,"VISIT %lu %s\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                g_stEngineStructure.szLevelName);
        fflush(oso_trace);
    }
}

static void oso_applied(const OsoRule *r, unsigned long token)
{
    if (!oso_trace) return;
    fprintf(oso_trace,"%s %lu %s %lu %lu\n",r->group ? "APPLIED" : "AUTO",
            (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
            r->event,r->group ? r->group : (unsigned long)oso_movie_actor,token);
    fflush(oso_trace);
}

#include "oso_guardian_fight.h"

/* A permanently removed boss body can be one phase of a longer encounter.
   Record its native identity separately from reviewed terminal events. */
#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_REGRESS) && !defined(OSO_DIRECTOR_TEST)
#define OSO_B115_GUEST
static void oso_b115_retire(void *actor);
#endif
void oso_director_retired(void *actor)
{
    MS_tdxHandleToStandardGame st;
#ifdef OSO_LESSON_HOST
    oso_lesson_retire(actor);
#endif
#ifdef OSO_B115_GUEST
    oso_b115_retire(actor);
#endif
    if (!oso_trace || !oso_visit_started || !oso_director_host() || !actor) return;
    st = oso_std((HIE_tdstSuperObject *)actor);
    if (!st || !st->ucHitPointsMax || st->ucHitPoints>st->ucHitPointsMax ||
        !oso_boss_identity(actor)) return;
    /* A scripted removal can leave scaled HP above zero. Never count that
       as zero-HP retirement, a kill, or the end of the outer fight. */
    if (st->ucHitPoints)
        fprintf(oso_trace,"REMOVED %lu %ld %ld %ld %u %u\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                st->otObjectPersonalType+1,st->otObjectFamilyType,st->otObjectModelType,
                (unsigned)st->ucHitPoints,(unsigned)st->ucHitPointsMax);
    else
        fprintf(oso_trace,"RETIRED %lu %ld %ld %ld %u\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                st->otObjectPersonalType+1,st->otObjectFamilyType,st->otObjectModelType,
                (unsigned)st->ucHitPointsMax);
    fflush(oso_trace);
}

/* The guardian's World controller stays in behavior 5 when its invalid
   object branch fires. Record the rising bit after the native assignment.
   The earlier 4 -> 5 edge only proves entry into this behavior. */
void oso_guardian_world_bit(void *actor)
{
    MS_tdxHandleToStandardGame st;
    if (!oso_visit_started || !actor || actor!=oso_guardian_controller ||
        !oso_director_host() || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Helic_30"))
        return;
    st=oso_std((HIE_tdstSuperObject *)actor);
    if (!st || st->otObjectPersonalType!=12 || st->otObjectFamilyType!=2 ||
        st->otObjectModelType!=12) return;
    oso_guardian_outro.stopped=1;
    if (!oso_trace) return;
    fprintf(oso_trace,"CONTROL_BIT %lu 13 2 12 17\n",
            (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber);
    fflush(oso_trace);
}

/* Capture the native link target, even when the host hero is an empty seat.
 * Never mutate the dynamic hierarchy during the script's traversal. */
static int oso_queue_gather(void *source)
{
    HIE_tdstSuperObject *so = (HIE_tdstSuperObject *)source;
    MTH3D_tdstVector *pos;
    if (!oso_director_host() || !so || !so->hGlobalMatrix) return 0;
    pos = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
    if (!pos || !oso_coord(pos->xX) || !oso_coord(pos->xY) || !oso_coord(pos->xZ)) return 0;
    oso_arrival[0] = pos->xX;
    oso_arrival[1] = pos->xY;
    oso_arrival[2] = pos->xZ;
    oso_collect = 1;
    return 1;
}

#ifndef OSO_DIRECTOR_TEST
static void oso_pr_link(void *source);
static void oso_pr_placed(unsigned placed);
static int oso_pr_air_arrival(const float xyz[3]);
static int oso_pr_air_rider(unsigned seat,HIE_tdstSuperObject *hero,const float xyz[3]);
#endif
void oso_submap_arrived(void *source)
{
    if (oso_queue_gather(source) && source == g_stEngineStructure.g_hMainActor) {
        oso_collect = 2; /* Accepted native link, not a scripted GATHER marker. */
#ifndef OSO_DIRECTOR_TEST
        oso_pr_link(source);
#endif
    }
}

/* Process the terminal only after the current AI traversal and life update.
   The surviving mask excludes new arrivals, pending lethal reactions and
   vacant hero templates. A reconnect hold preserves the original token. */
static void oso_release_encounter(void)
{
    unsigned fighters;
    if (oso_stage!=OSO_ENCOUNTER_ENDING || !oso_outer || oso_cut || oso_entry_actor ||
        !oso_director_host() || oso_life_wiped()) return;
    /* GameEng can flush the director while a party pause skips both the
       roster sync and life tick. Keep the token and any pending finale
       until simulation resumes and an original fighter is active again. */
    if (GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_reconnecting())
        return;
    fighters=oso_campaign_live(1);
    if (!fighters || !oso_encounter_finish(oso_kind,oso_outer)) return;
    oso_terminal_group=oso_group;
    oso_terminal_token=oso_outer;
    oso_stage=OSO_ENCOUNTER_RELEASED;
    if (oso_trace) {
        fprintf(oso_trace,"RELEASE %lu %lu %lu %u %lu\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                oso_group,oso_outer,fighters,oso_phase_count);
        fflush(oso_trace);
    }
    if (oso_pending_finale) oso_final_group=oso_group;
    oso_pending_finale=0;
    oso_outer=oso_group=0;
    oso_kind=0;
}

static void oso_director_flush(void)
{
    unsigned alive, placed = 0;
    OsoStand landing;
    int i, safe, native;
#ifndef OSO_DIRECTOR_TEST
    int air,plum;
#endif
    oso_director_visit();
#ifndef OSO_DIRECTOR_TEST
    oso_mine_movie_flush();
    oso_clark_movie_flush();
    oso_ski_rescue_flush();
    oso_opening_flush();
    oso_g20_flush();
    oso_learn_movie_flush();
#endif
    oso_guardian_fight_flush();
    oso_release_encounter();
    if (oso_ai_log) fflush(oso_ai_log); /* Win32 regression exit bypasses stdio cleanup. */
    if (!oso_collect) return;
    native = oso_collect == 2;
    oso_collect = 0;
#ifndef OSO_DIRECTOR_TEST
    if (oso_razor_recovery_active()) return;
#endif
    if (!oso_director_host() || oso_life_wiped()) return;
    /* Sample before moving anyone. Ordinary riders require the supported
       native destination. Authenticate airborne links before replacing P1. */
    safe = native && g_stEngineStructure.g_hMainActor &&
           oso_life_floor(g_stEngineStructure.g_hMainActor,&landing) &&
           landing.pos.xX == oso_arrival[0] && landing.pos.xY == oso_arrival[1] &&
           landing.pos.xZ == oso_arrival[2] &&
           SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&landing.pos) == landing.sector;
#ifndef OSO_DIRECTOR_TEST
    air = native && !safe && oso_morb_air_arrival(oso_arrival);
    plum = native && !safe && !air && oso_pr_air_arrival(oso_arrival);
#endif
    alive = oso_campaign_survivors();
    for (i = 1; i <= 4; ++i) {
        HIE_tdstSuperObject *p;
        MS_tdxHandleToStandardGame st;
        DNM_tdstDynamics *dyn;
        if (!(alive & (1u << (i-1)))) continue;
        p = (HIE_tdstSuperObject *)oso_player_actor(i);
        if (!p || !p->hGlobalMatrix || !(st=oso_std(p)) || !(st->ucMiscFlags & GAM_C_Active)) continue;
        dyn = oso_life_dyn(p);
        if (dyn && DNM_M_bDynamicsIsComplexSize(dyn) &&
            (DNM_M_hDynamicsGetPlatformSO(dyn) || DNM_M_bDynamicsIsLockPlatform(dyn))) {
            if (safe && oso_return_to_support(p,&landing)) placed |= 1u << (i-1);
#ifndef OSO_DIRECTOR_TEST
            else if (air && oso_morb_air_rider(i,p,oso_arrival)) placed |= 1u << (i-1);
            /* A vacant or dead primary supplies only Basic's matrix. A
               surviving P1 must still have completed its own placement. */
            else if (plum && (!(alive&1) || (placed&1)) && oso_pr_air_rider(i,p,oso_arrival))
                placed |= 1u << (i-1);
#endif
        } else if (p->hFatherDyn == gp_stDynamicWorld && oso_view_place(p, oso_arrival))
            placed |= 1u << (i-1);
    }
#ifndef OSO_DIRECTOR_TEST
    if (native) oso_pr_placed(placed);
#endif
    if (oso_trace) {
        fprintf(oso_trace,"PLACED %lu %u %u\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,alive,placed);
        fflush(oso_trace);
    }
}

/* Only the director's accepted movie controller can supply a movie. A
 * guide, standalone entry lock or guest-local proximity is insufficient.
 * The first published tick stays stable for a mid-scene reconnect. */
void oso_publish_movie(FILE *out,unsigned long tick,unsigned long published)
{
    const char *map=g_stEngineStructure.szLevelName;
    if (!oso_movie_actor || !oso_cut || !oso_visit_started ||
        oso_cut!=published || oso_cut>tick || !oso_director_host()) return;
#ifndef OSO_DIRECTOR_TEST
    if (oso_movie_actor==65 && oso_director_map_equal(map,"Vulca_20")) {
        unsigned long start;
        unsigned driver,row;
        if (oso_jano_publish(tick,&start,&driver,&row))
            fprintf(out,"MOVIE %lu %lu 65 %lu %u %u\n",tick,oso_cut,start,driver,row);
        return;
    }
#endif
    if (!((oso_movie_actor==102 && oso_director_map_equal(map,"Bast_20")) ||
#ifndef OSO_DIRECTOR_TEST
          (oso_movie_actor==55 && oso_director_map_equal(map,"Ski_10") &&
           !oso_entry_actor && !oso_outer && !oso_cut_group && !oso_scene_destination &&
           oso_scene_id()==published) ||
          (oso_movie_actor==63 && oso_director_map_equal(map,"GLob_20") &&
           oso_g20_prompt()==published) ||
          (oso_movie_actor==51 && oso_director_map_equal(map,"Learn_10") &&
           oso_learn_movie_prompt()==published) ||
#endif
          ((oso_movie_actor==57 || oso_movie_actor==67) && oso_director_map_equal(map,"Learn_10")) ||
          (oso_movie_actor==17 && oso_director_map_equal(map,"Staff_10")))) return;
    if (oso_movie_token!=oso_cut) {
        oso_movie_start=tick;
        oso_movie_token=oso_cut;
    }
#ifndef OSO_DIRECTOR_TEST
    if (oso_movie_actor==51) {
        OsoMoviePose children={50,oso_learn_children_pose()};
        oso_write_movie(out,tick,oso_cut,oso_movie_actor,oso_movie_start,&children,children.pose!=0);
        return;
    }
#endif
    fprintf(out,"MOVIE %lu %lu %ld %lu\n",tick,oso_cut,oso_movie_actor,oso_movie_start);
}

static unsigned long oso_token(void)
{
    /* A supervised transfer starts a fresh engine. Continue in the host's
       tick range so the next opening does not reuse the previous vote. */
    if (!oso_serial) {
        const char *base = getenv("OSO_TICK_BASE");
        if (base) oso_serial = strtoul(base,NULL,10);
    }
    if (!++oso_serial) ++oso_serial;
    return oso_serial;
}

/* Each Learn_10 guide owns its page count and camera. Each 4 -> 11
   opens a new JustPressedBut prompt. 11 -> 4 draws another page, while
   11 -> 5 starts native dismissal. Never synthesize a behavior change. */
static void *oso_guide;
static int oso_guide_waiting;
static unsigned oso_guide_page;
extern int oso_campaign_page_vote(unsigned long);
#ifndef OSO_DIRECTOR_TEST
#include "oso_poloc_dialogue.h"
#include "oso_ly_rescue.h"
static unsigned long oso_glob_prompt(void);
static int oso_glob_edge(void *,OsoRule *,unsigned long);
static void oso_glob_reset(void);
#endif

/* The rescue movie's dialogue reads the guide action, not the general
   movie's Enter key. Keep the vote pending until the script polls it. */
static long oso_rescue_speaker(void)
{
    return oso_movie_actor==57 ? 58 : oso_movie_actor==67 ? 70 : 0;
}

unsigned long oso_rescue_prompt(void)
{
#ifndef OSO_DIRECTOR_TEST
    /* Recheck unanimous approval at each held page. Jano only reserves
     * Enter: a scene vote must never select an answer or skip the menu. */
    if (oso_ski_rescue_prompt()) return oso_cut;
    if (oso_opening_prompt()) return oso_cut;
    if (oso_jail_prompt()) return oso_cut;
    if (oso_vulca_prompt()) return oso_cut;
    if (oso_g20_prompt()) return oso_cut;
    if (oso_learn_movie_prompt()) return oso_cut;
    if (oso_rodeo_prompt()) return oso_cut;
    if (oso_tm_prompt() || oso_rf_prompt()) return oso_cut;
    if (oso_rc_token() || oso_poloc_prompt() || oso_mine_movie_prompt() || oso_ly_prompt() ||
        oso_clark_movie_prompt() || oso_ski_movie_prompt() || oso_jano_prompt() || oso_glob_prompt()) return oso_cut;
#endif
    return oso_rescue_speaker() && oso_cut && oso_cut==oso_learn_hub.prompt_token ? oso_cut : 0;
}

unsigned long oso_tutorial_scene(void) { return oso_guide ? oso_cut : oso_rescue_prompt(); }

long oso_rescue_button(void *actor,long pressed)
{
    unsigned long token=oso_rescue_prompt();
    MS_tdxHandleToStandardGame st;
    if (!token || !actor || actor!=oso_learn_hub.dialogue || !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10")) return pressed;
    st=oso_std((HIE_tdstSuperObject *)actor);
    if (!st || st->otObjectPersonalType!=oso_rescue_speaker()-1 || st->otObjectFamilyType!=20 ||
        st->otObjectModelType!=28) return pressed;
    if (oso_learn_hub.answered==token || !oso_campaign_page_vote(token)) return 0;
    oso_learn_hub.answered=token;
    return 1;
}

#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_GUIDE_FIXTURE)
static OsoGuideSync oso_guest_guide[OSO_GUIDE_COUNT];
static void *oso_guest_prompt[OSO_GUIDE_COUNT];
static unsigned long oso_guide_final_visit;

#ifndef OSO_DIRECTOR_TEST
/* Only retain a witnessed walk. A retired baseline alone also occurs on
   revisits. A fresh #79 page is independent evidence after a late join. */
typedef struct {
    unsigned long epoch, visit, tick;
    int seat, handed;
} OsoWalk79;
static OsoWalk79 oso_walk79;

static void oso_sample_walk79(unsigned long epoch,unsigned long scene)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    const OsoEntity *guide=NULL,*walker=NULL;
    unsigned long stamp,t=oso_snapshot_tick(),visit=oso_scene_visit();
    int seat=oso_seat();
    const char *line;
    long hp[2],n,partial,i;
    OsoWalk79 prev=oso_walk79;
    oso_walk79=(OsoWalk79){0};
    if (scene || !visit || t<visit || !oso_scene_current(t) || oso_party_paused() ||
        seat<1 || seat>4 || !(line=oso_world_line())) return;
    if (prev.epoch!=epoch || prev.visit!=visit || prev.seat!=seat || t<prev.tick)
        prev=(OsoWalk79){0};
    /* Poll and AI may consume the same immutable paired snapshot. */
    if (prev.tick==t) {
        oso_walk79=prev;
        return;
    }
    /* Cheap negative filter outside the walk. Never accept a substring. */
    if (!prev.tick && !strstr(line," 82,rayman,ARG_Rayseau,46,")) return;
    if (!oso_decode_world(line,rows,hp,&stamp,&n,&partial) || stamp!=t || partial) return;
    for (i=0;i<n;++i) {
        if (rows[i].id==79) guide=rows+i;
        if (rows[i].id==82) walker=rows+i;
    }
    if (!guide || strcmp(guide->family,"murfy") || strcmp(guide->model,"SDZ_MurfyAOJ") ||
        (guide->flags!=78 && guide->flags!=110) || guide->interaction || guide->cast_pose ||
        !walker || strcmp(walker->family,"rayman") || strcmp(walker->model,"ARG_Rayseau") ||
        walker->interaction || walker->cast_pose) return;
    if (walker->flags==46) oso_walk79=(OsoWalk79){epoch,visit,t,seat,0};
    else if (prev.tick && walker->flags==41) {
        /* #82 I3 -> I9 at the radius-five terminal waypoint. The wire
           rounds positions; an ambiguous boundary waits for a page. */
        double x=walker->pos.xX+12.113674, y=walker->pos.xY-290.924103, z=walker->pos.xZ+13.867881;
        if (x*x+y*y+z*z<=25.0) oso_walk79=(OsoWalk79){epoch,visit,t,seat,1};
    }
}
#endif
static void oso_reset_guides(void)
{
#ifndef OSO_DIRECTOR_TEST
    oso_walk79=(OsoWalk79){0};
#endif
    oso_guide_final_visit=0;
    memset(oso_guest_guide,0,sizeof oso_guest_guide);
    memset(oso_guest_prompt,0,sizeof oso_guest_prompt);
}

static int oso_sync_guide(void)
{
    unsigned long epoch=oso_snapshot_epoch(),scene=oso_scene_id();
    int i,slot=oso_guide_token_slot(scene);
    if (!oso_seat() || !epoch || !oso_snapshot_tick() || oso_team_wipe() ||
        oso_reconnecting() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") ||
        !oso_director_map_equal(oso_level(),"Learn_10")) {
        oso_reset_guides();
        return 0;
    }
    if (oso_guest_guide[0].epoch!=epoch) oso_reset_guides();
#ifndef OSO_DIRECTOR_TEST
    oso_sample_walk79(epoch,scene);
#endif
    /* A latched scene without a current SCENE row cannot establish release.
       Only a valid final #54 token followed by explicit zero in this visit
       can close its range. Keep local page approvals independent. */
    if (!oso_scene_current(oso_snapshot_tick())) oso_guide_final_visit=0;
    else if (scene) oso_guide_final_visit=slot==0 && oso_page_number(scene)==oso_guides[0].pages
        ? oso_scene_visit() : 0;
    for (i=0;i<OSO_GUIDE_COUNT;++i) {
        OsoGuideSync *s=oso_guest_guide+i;
        if (slot>=0 && slot!=i) {
            /* A different speaker's prompt cannot advance this one. */
            s->epoch=epoch;
            continue;
        }
        oso_guide_snapshot(s,epoch,oso_snapshot_tick(),scene);
        if (!s->waiting) oso_guest_prompt[i]=NULL;
    }
    return 1;
}

#ifdef OSO_B115_GUEST
/* Guest only, in GameEng.c. The host still reads its real Fire input.
 * The transport must qualify each sample against this pair and generation. */
extern int oso_lesson_snapshot(unsigned long *,unsigned *,unsigned *,unsigned *);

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
typedef struct {
    unsigned long visit,epoch,tick,episode;
    uint64_t lease,scope;
    unsigned pages,released,guide;
} OsoB115Sample;

typedef struct {
    OsoB115Sample key;
    HIE_tdstSuperObject *world,*actor,*ray;
    AI_tdstMind *mind,*hero;
    const unsigned char *field;
    unsigned phase;
} OsoWaterProof;

typedef struct {
    OsoB115Sample last;
    OsoWaterProof water;
    HIE_tdstSuperObject *world,*actor,*ray;
    AI_tdstMind *mind;
    unsigned long frame;
    AI_tdstMind *hero;
    unsigned from,state,pending,running,waiting,used,finished;
    const unsigned char *field;
    int before;
} OsoB115;
static OsoB115 oso_b115;
extern uint64_t oso_lesson_scope(unsigned long *);
extern uint64_t oso_lesson_local_lease(unsigned long);

static void oso_b115_stop(void)
{
    /* A cancelled flight must not be reattached to a subsequent local I11.
     * Keep the high-water mark until a new episode or level teardown. */
    OsoB115 *s=&oso_b115;
    s->water.phase=0;
    if (s->running) s->finished=1;
    s->field=NULL;
    s->before=0;
    s->world=s->actor=s->ray=NULL;
    s->mind=s->hero=NULL;
    s->pending=s->running=s->waiting=s->used=0;
}

static void oso_b115_retire(void *actor)
{
    OsoWaterProof *q=&oso_b115.water;
    if (actor && actor==q->ray) q->phase=0;
    if (actor && actor==q->actor) {
        if (q->phase!=3) q->phase=0;
        q->actor=NULL;
        q->mind=NULL;
    }
    if (actor && (actor==oso_b115.actor || actor==oso_b115.ray)) oso_b115_stop();
}

static const OsoLessonSite *oso_b115_bound(void)
{
    return oso_lesson_site(g_stEngineStructure.szLevelName,oso_b115.last.guide);
}

static const OsoLessonSite *oso_b115_site(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st;
    const OsoLessonSite *p;
    int seat=oso_seat();
    if (seat<1 || seat>4 || !so || g_stEngineStructure.xDemoMode ||
        !(st=oso_std(so)) || st->otObjectPersonalType<0) return NULL;
    p=oso_lesson_site(g_stEngineStructure.szLevelName,(unsigned)st->otObjectPersonalType+1);
    return p && st->otObjectFamilyType==(long)p->family &&
        st->otObjectModelType==(long)p->model ? p : NULL;
}

static HIE_tdstSuperObject *oso_b115_find(const OsoLessonSite *p)
{
    return p ? oso_ly_find(p->id,p->family,p->model,p->name) : NULL;
}

/* Only transport-confirmed remote roster/lease changes or a WORLD without
 * ACTIVE can explain a reconstructed local seat. A fresh complete sample
 * still has to match this binding before the next page can be consumed. */
static int oso_b115_schema(AI_tdstMind *,int);
static int oso_b115_prompt(AI_tdstMind *,HIE_tdstSuperObject *);

static int oso_b115_rebuilt(const OsoB115 *s,unsigned long epoch,unsigned long gap)
{
    return epoch>s->last.epoch || gap>s->last.tick;
}

static int oso_b115_continuous(const OsoB115 *s)
{
    AI_tdstMind *m;
    const OsoLessonSite *p=oso_b115_bound();
    if (!p || !s->running || s->used>=p->pages || s->world!=gp_stDynamicWorld ||
        s->ray!=g_stEngineStructure.g_hMainActor || s->ray!=oso_ly_find(1,0,0,"Rayman") ||
        s->actor!=oso_b115_find(p) ||
        s->hero!=oso_key_mind(s->ray) || oso_key_bool(s->hero,115,16)!=0 ||
        !(m=oso_ly_mind(s->actor,11,42,675,s->from,s->state)) || m!=s->mind ||
        !oso_b115_schema(m,(int)s->used+1) || !oso_b115_prompt(m,s->ray)) return 0;
    if (s->state==3 || s->state==10)
        return !s->waiting && !s->used && oso_barrel_rule(m->p_stReflex)==2;
    return (s->state==4 || s->state==11) && s->waiting==(s->state==11) &&
        oso_barrel_rule(m->p_stReflex)==3;
}

static int oso_b115_reserved_flight(HIE_tdstSuperObject *so,HIE_tdstSuperObject *ray)
{
    const OsoB115 *s=&oso_b115;
    unsigned long gap;
    return s->running && s->state==3 && s->actor==so && s->ray==ray && oso_seat()==1 &&
        !oso_reconnecting() && !oso_scene_active() && !oso_team_wipe() && !(oso_dead()&1) &&
        s->last.visit==oso_scene_visit() && s->last.scope==oso_lesson_scope(&gap) &&
        gap>s->last.tick && oso_b115_continuous(s);
}

/* The final approved poll enters ExecuteAction with d33 clear and d34=pages+1.
 * That interval is still locked, but must never qualify for another tap. */
int oso_b115_copy_walk(void *ray,void *source_mind)
{
    const OsoB115 *s=&oso_b115;
    AI_tdstMind *m;
    const OsoLessonSite *p=oso_b115_bound();
    if (!s->running || s->pending || s->finished || s->before!=1 ||
        oso_seat()!=1 || ray!=s->ray || source_mind!=s->hero ||
        s->world!=gp_stDynamicWorld || ray!=g_stEngineStructure.g_hMainActor ||
        !p ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        oso_scene_active() || oso_team_wipe() || (oso_dead()&1) || oso_reconnecting() ||
        !s->last.scope || s->last.scope!=oso_lesson_scope(NULL) ||
        s->last.visit!=oso_scene_visit() || s->hero!=oso_key_mind(s->ray) ||
        s->field!=oso_key_field(s->hero,115,16,eDsgVarType_Boolean,1)) return 0;
    if (s->used<p->pages) return oso_b115_continuous(s) ? s->before : 0;
    if (s->used!=p->pages || s->waiting || s->from!=4 || s->state!=11 ||
        ray!=oso_ly_find(1,0,0,"Rayman") ||
        s->actor!=oso_b115_find(p) ||
        !(m=oso_ly_mind(s->actor,11,42,675,4,11)) || m!=s->mind ||
        oso_barrel_rule(m->p_stReflex)!=3 || !oso_b115_prompt(m,s->ray) ||
        !oso_ly_value(m,19,336,eDsgVarType_Integer,p->key) ||
        !oso_ly_value(m,33,669,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,34,668,eDsgVarType_0To255,p->pages+1)) return 0;
    return s->before;
}

/* Read again at the actual poll. last records ordering only: a missing pair,
 * pause or incomplete snapshot can never spend a cached approval. */
static int oso_b115_current(const OsoLessonSite *expected)
{
    OsoB115 *s=&oso_b115;
    OsoB115Sample a={0},*b=&s->last;
    unsigned long gap;
    const OsoVehicleFrame *ride;
    const OsoLessonSite *p;
    if (oso_seat()!=1 || !oso_level() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || !gp_stDynamicWorld ||
        !g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hMainActor!=oso_player_actor(1) ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_reconnecting() ||
        oso_link_stalled() || oso_team_wipe() || oso_scene_active() || oso_encounter_held() ||
        !(oso_roster()&1u) || (oso_dead()&1) ||
        !(a.tick=oso_snapshot_tick()) || !oso_scene_current(a.tick) ||
        !(a.visit=oso_scene_visit()) || a.tick<a.visit || !(a.epoch=oso_snapshot_epoch()) ||
        !(a.scope=oso_lesson_scope(&gap)) || !(a.lease=oso_lesson_local_lease(a.epoch)) ||
        ((ride=oso_vehicle_frame(a.tick)) && ride->phase && (oso_vehicle_members(ride)&1u)) ||
        !oso_lesson_snapshot(&a.episode,&a.guide,&a.pages,&a.released) ||
        a.episode<a.visit || a.episode>a.tick || !(p=oso_lesson_site(oso_level(),a.guide)) ||
        p!=oso_lesson_site(g_stEngineStructure.szLevelName,a.guide) ||
        (expected && expected!=p) || a.pages>p->pages || a.released>1) return 0;
    /* A sibling cannot revoke a local lock or inherit this episode. */
    if (b->guide!=a.guide && (s->pending || s->running ||
        (a.visit==b->visit && a.episode==b->episode))) return 0;
    if (b->episode && b->visit==a.visit && (a.tick<b->tick || a.episode<b->episode)) return 0;
    if (a.visit==b->visit && a.episode==b->episode) {
        if (a.scope!=b->scope || a.epoch<b->epoch || (a.epoch>b->epoch && a.lease<=b->lease) ||
            (a.lease!=b->lease && !oso_b115_rebuilt(s,a.epoch,gap))) {
            oso_b115_stop();
            return 0;
        }
        if (a.pages<b->pages || a.released<b->released ||
            (a.tick==b->tick && (a.pages!=b->pages || a.released!=b->released))) return 0;
        if (a.epoch!=b->epoch || a.lease!=b->lease) {
            if (a.tick<=b->tick || a.lease<=b->lease || s->pending ||
                (s->running && !oso_b115_continuous(s))) return 0;
        }
    } else {
        if (b->episode && b->visit==a.visit && a.tick==b->tick) return 0;
        if (s->pending || s->running) oso_b115_stop();
        if (b->visit!=a.visit || b->episode!=a.episode) s->finished=0;
    }
    *b=a;
    /* A partial terminal record is an interruption, never full approval. */
    if (a.released && a.pages!=p->pages) {
        oso_b115_stop();
        s->finished=1;
        return 0;
    }
    return !s->finished;
}


static int oso_water_owner(const OsoWaterProof *q)
{
    const OsoB115Sample *b=&oso_b115.last;
    const OsoB115Sample *a=&q->key;
    const OsoLessonSite *p=oso_b115_bound();
    return p && (a->guide==91 || a->guide==92) && !strcmp(p->level,"Water_10") &&
        oso_level() && !strcmp(oso_level(),p->level) &&
        a->guide==b->guide && a->episode==b->episode && a->visit==b->visit &&
        a->scope==b->scope && a->epoch==b->epoch && a->lease==b->lease &&
        oso_seat()==1 && (oso_roster()&1u) && !(oso_dead()&1) &&
        !oso_team_wipe() && !oso_scene_active() && !oso_reconnecting() &&
        !oso_link_stalled() && !g_stEngineStructure.g_hNextMainActor &&
        !g_stEngineStructure.xDemoMode && a->visit==oso_scene_visit() &&
        a->scope && a->scope==oso_lesson_scope(NULL) &&
        a->epoch==oso_snapshot_epoch() && a->lease && a->lease==oso_actor_generation(1) &&
        a->lease==oso_lesson_local_lease(a->epoch) &&
        q->world==gp_stDynamicWorld &&
        ((q->phase==3 && !q->actor && !q->mind) ||
         (q->actor && q->actor==oso_b115_find(p) && q->mind==oso_key_mind(q->actor))) &&
        q->ray==g_stEngineStructure.g_hMainActor &&
        q->ray==oso_player_actor(1) && q->ray==oso_ly_find(1,0,0,"Rayman") &&
        q->hero==oso_key_mind(q->ray) && q->field &&
        q->field==oso_key_field(q->hero,115,16,eDsgVarType_Boolean,1);
}

/* Simulation thread. Only the local motion stamp may advance. */
int oso_water_native_kept(unsigned long previous,unsigned long epoch,uint64_t scope,
                          uint64_t lease,unsigned long visit,unsigned long episode,unsigned guide)
{
    OsoB115 *s=&oso_b115;
    OsoB115Sample *b=&s->last;
    OsoWaterProof *q=&s->water;
    if (!scope || !lease || b->scope!=scope || b->lease!=lease || b->visit!=visit ||
        b->episode!=episode || b->guide!=guide || b->epoch!=previous ||
        !q->phase || q->key.epoch!=previous || s->pending ||
        (q->phase==1 && (!s->running || (s->used<8 && !oso_b115_continuous(s))))) return 0;
    b->epoch=q->key.epoch=epoch;
    if (oso_water_owner(q)) return 1;
    b->epoch=q->key.epoch=previous;
    return 0;
}

static int oso_water_restored(const OsoWaterProof *q)
{
    return oso_ly_mind(q->actor,11,42,675,11,5)==q->mind &&
        oso_key_bool(q->hero,115,16)==1 && *q->field==1 &&
        oso_ly_value(q->mind,19,336,eDsgVarType_Integer,1180) &&
        oso_ly_value(q->mind,33,669,eDsgVarType_Boolean,0) &&
        oso_ly_value(q->mind,34,668,eDsgVarType_0To255,9);
}

/* Game thread only. Output arguments are valid only on success.
 * 1 = native binding, 2 = native handback (includes binding). */
int oso_water_feedback(uint64_t *scope_out,uint64_t *lease_out,unsigned long *epoch_out,
                       unsigned long *visit_out,unsigned long *episode_out,unsigned *speaker_out)
{
    OsoWaterProof *q=&oso_b115.water;
    if (!q->phase) return 0;
    if (!oso_water_owner(q)) { q->phase=0; return 0; }
    if (q->phase==1 && (!oso_b115.running || *q->field!=0)) return 0;
    if (q->phase==2) {
        if (!oso_water_restored(q)) { q->phase=0; return 0; }
        if (oso_barrel_rule(q->mind->p_stReflex)!=1) return 0;
        q->phase=3;
    }
    *scope_out=q->key.scope;
    *lease_out=q->key.lease;
    *epoch_out=q->key.epoch;
    *visit_out=q->key.visit;
    *episode_out=q->key.episode;
    *speaker_out=q->key.guide;
    return q->phase==3 ? 2 : 1;
}

static void oso_b115_poll(void)
{
    OsoB115 *s=&oso_b115;
    unsigned long gap;
    uint64_t scope=oso_lesson_scope(&gap);
    const OsoLessonSite *p=oso_b115_bound();
    if (s->water.phase==2) {
        if (!oso_water_owner(&s->water) || !oso_water_restored(&s->water) ||
            oso_barrel_rule(s->water.mind->p_stReflex)!=1) s->water.phase=0;
        else s->water.phase=3;
    }
    /* Distance and ground can still fail after our F3 callback. */
    if (s->pending) oso_b115_stop();
    if (s->running && (s->world!=gp_stDynamicWorld ||
        s->ray!=g_stEngineStructure.g_hMainActor || oso_seat()!=1 ||
        oso_team_wipe() || (oso_dead()&1) || oso_reconnecting() ||
        s->last.visit!=oso_scene_visit() || s->last.scope!=scope ||
        (s->last.lease!=oso_actor_generation(1) &&
         !oso_b115_rebuilt(s,oso_snapshot_epoch(),gap)) ||
        s->hero!=oso_key_mind(s->ray) ||
        s->actor!=oso_b115_find(p) ||
        s->mind!=oso_key_mind(s->actor))) oso_b115_stop();
    if (oso_seat()==1) (void)oso_b115_current(NULL);
}

static int oso_b115_flying(HIE_tdstSuperObject *so,HIE_tdstSuperObject *ray)
{
    const OsoB115 *s=&oso_b115;
    unsigned long gap;
    uint64_t scope=oso_lesson_scope(&gap);
    if (!(oso_roster()&1u)) return oso_b115_reserved_flight(so,ray);
    return s->running && oso_seat()==1 && !(oso_dead()&1) && (oso_roster()&1u) &&
        !oso_scene_active() && !oso_reconnecting() && s->actor==so && s->world==gp_stDynamicWorld &&
        s->ray==ray && s->last.visit==oso_scene_visit() && s->last.scope==scope &&
        s->hero==oso_key_mind(ray) && s->mind==oso_key_mind(so) &&
        ((s->last.epoch==oso_snapshot_epoch() && s->last.lease==oso_actor_generation(1)) ||
         (s->state==3 && oso_b115_rebuilt(s,oso_snapshot_epoch(),gap)));
}

static int oso_b115_schema(AI_tdstMind *m,int page)
{
    const OsoLessonSite *p=oso_b115_bound();
    return p && m && oso_ly_value(m,0,674,eDsgVarType_0To255,p->pages) &&
        oso_ly_value(m,3,96,eDsgVarType_Integer,p->radius) &&
        oso_ly_value(m,11,673,eDsgVarType_0To255,p->flight) &&
        oso_ly_value(m,19,336,eDsgVarType_Integer,p->key) &&
        oso_ly_value(m,33,669,eDsgVarType_Boolean,1) &&
        oso_ly_value(m,34,668,eDsgVarType_0To255,page);
}

#define OSO_B115_NODE(k,d,t,v) (n[k].ucDepth==(d) && n[k].eType==E_ti_##t && n[k].uParam.lValue==(v))
#define OSO_B115_RAY(k,d) (n[k].ucDepth==(d) && n[k].eType==E_ti_PersoRef && \
                            n[k].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(ray))

/* Qualify the entire approval site before permitting the lock, then check
 * the live tree again at each read. A changed action or exit fails closed. */
static int oso_b115_prompt(AI_tdstMind *m,HIE_tdstSuperObject *ray)
{
    AI_tdstComport *base=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    AI_tdstComport *c=base+10;
    AI_tdstNodeInterpret *n;
    if (c->ucNbRules!=1 || !c->p_stRules || !(n=AI_M_GetNodeInterpret(c->p_stRules)) ||
        !IPT_g_hInputStructure.d_stEntryElementArray || IPT_g_hInputStructure.ulNumberOfEntryElement<=21)
        return 0;
    for (unsigned i=0;i<76;i++) if (n[i].eType==E_ti_EndTree || !n[i].ucDepth) return 0;
    return n[76].eType==E_ti_EndTree && OSO_B115_NODE(2,2,Condition,eCond_JustPressedBut) &&
        n[3].ucDepth==3 && n[3].eType==E_ti_Button &&
        n[3].uId.hInputAction==IPT_g_hInputStructure.d_stEntryElementArray+21 &&
        OSO_B115_NODE(14,2,Operator,eOperator_PlusAffect) && OSO_B115_NODE(15,3,DsgVarRef,34) &&
        OSO_B115_NODE(16,3,Constant,1) && OSO_B115_NODE(18,3,Condition,eCond_Greater) &&
        OSO_B115_NODE(19,4,DsgVarRef,34) && OSO_B115_NODE(20,4,DsgVarRef,0) &&
        OSO_B115_NODE(36,3,MetaAction,eMetaAction_ExecuteAction) &&
        n[37].eType==E_ti_ActionRef && n[37].ucDepth==4 && n[37].uParam.lValue &&
        OSO_B115_NODE(45,3,Operator,eOperator_Affect) && OSO_B115_NODE(46,4,Operator,eOperator_Dot) &&
        OSO_B115_RAY(47,5) && OSO_B115_NODE(48,5,DsgVarRef,16) && OSO_B115_NODE(49,4,Constant,1) &&
        OSO_B115_NODE(52,3,Procedure,eProc_ChangeMyComportAndMyReflex) &&
        n[53].eType==E_ti_ComportRef && n[53].ucDepth==4 && n[53].uParam.pComport==base+4 &&
        OSO_B115_NODE(74,3,Procedure,eProc_ChangeMyComport) &&
        n[75].eType==E_ti_ComportRef && n[75].ucDepth==4 && n[75].uParam.pComport==base+3;
}

/* P507's exact I2r2 poll, before the native ground check and Ray lock.
 * Identifying the site is separate from permission to enter it. */
static int oso_b115_closed(HIE_tdstSuperObject *so,HIE_tdstSuperObject *ray,void *after)
{
    OsoB115 *s=&oso_b115;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *cam;
    OsoAxisOwner owner;
    unsigned i;
    const OsoLessonSite *p;
    if (!ray || !after || !(p=oso_b115_site(so)) || !(m=oso_key_mind(so)) ||
        oso_barrel_rule(m->p_stIntelligence)!=2 || !oso_ly_rule(m,2)) return 0;
    c=m->p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=AI_M_GetNodeInterpret(c->p_stRules+1)) ||
        after!=n+8) return 0;
    if (s->pending && s->actor!=so) return 1;
    if (s->pending) oso_b115_stop();
    if (oso_seat()!=1 || s->running ||
        so!=oso_b115_find(p) || ray!=oso_ly_find(1,0,0,"Rayman") ||
        m!=oso_ly_mind(so,11,42,675,1,2) || !oso_b115_current(p) || !oso_b115_schema(m,1) ||
        oso_barrel_rule(m->p_stReflex)!=4 || !oso_b115_prompt(m,ray) ||
        !oso_reflex(ray,4) || oso_key_bool(oso_key_mind(ray),115,16)!=1 ||
        s->last.released || s->last.pages) return 1;
    for (i=0;i<18;i++) if (n[i].eType==E_ti_EndTree || !n[i].ucDepth) return 1;
    if (!OSO_B115_NODE(3,1,KeyWord,eKeyWord_If4) || !OSO_B115_NODE(4,2,Condition,eCond_Et) ||
        !OSO_B115_NODE(5,3,Condition,eCond_Lesser) || !OSO_B115_NODE(6,4,Function,eFunc_DistanceToPerso) ||
        !OSO_B115_RAY(7,5) || !OSO_B115_NODE(8,4,DsgVarRef,3) ||
        !OSO_B115_NODE(9,3,Operator,eOperator_Ultra) || !OSO_B115_RAY(10,4) ||
        !OSO_B115_NODE(11,4,Condition,eCond_CollideWithGround) || !OSO_B115_NODE(12,1,KeyWord,eKeyWord_Then) ||
        !OSO_B115_NODE(13,2,Operator,eOperator_Affect) || !OSO_B115_NODE(14,3,Operator,eOperator_Dot) ||
        !OSO_B115_RAY(15,4) || !OSO_B115_NODE(16,4,DsgVarRef,16) ||
        !OSO_B115_NODE(17,3,Constant,0)) return 1;
    cam=g_stEngineStructure.h_StdCamCaracter;
    if (!cam || cam!=oso_ly_find(2,1,1,"StdCamer") || !ray->hGlobalMatrix || !cam->hGlobalMatrix)
        return 1;
    /* The AI poll precedes this frame's camera pass. Use the last
     * accepted local placement, and reject a still-pending warp. */
    owner=oso_axis_owner();
    if (owner.seat!=1 || owner.vehicle || !oso_camera_anchor.tick ||
        oso_camera_anchor.tick>oso_snapshot_tick() ||
        !oso_same_axis_owner(owner,oso_camera_anchor.owner) ||
        !oso_same_axis_owner(owner,oso_rendered_owner) ||
        oso_camera_postpone(owner)) return 1;
    s->actor=so;
    s->ray=ray;
    s->world=gp_stDynamicWorld;
    s->mind=m;
    s->hero=oso_key_mind(ray);
    s->field=oso_key_field(s->hero,115,16,eDsgVarType_Boolean,1);
    s->before=s->field ? *s->field : 0;
    s->frame=GAM_g_ulEngineTrameNumber;
    s->pending=1;
    return 0;
}

static void oso_b115_edge(void *actor,AI_tdstIntelligence *ai,void *old)
{
    OsoB115 *s=&oso_b115;
    AI_tdstMind *m;
    AI_tdstComport *c;
    int to;
    const OsoLessonSite *p=oso_b115_bound();
    if (!actor || actor!=s->actor) return;
    if (!p || oso_b115_site(actor)!=p || !(m=oso_key_mind(actor)) || m!=s->mind ||
        !ai || ai!=m->p_stIntelligence || !(to=oso_barrel_rule(ai)) ||
        (*ai->p_p_stScriptAI)->ulNbComport!=11) {
        oso_b115_stop();
        return;
    }
    c=(*ai->p_p_stScriptAI)->p_stComport;
    if (s->running && (!s->state || old!=c+s->state-1)) {
        oso_b115_stop();
        return;
    }
    s->from=s->pending ? 2 : s->state;
    s->state=(unsigned)to;
    if (s->pending && old==c+1 && to==3 && s->frame==GAM_g_ulEngineTrameNumber &&
        s->last.scope==oso_lesson_scope(NULL) && s->hero==oso_key_mind(s->ray) &&
        s->last.tick==oso_snapshot_tick() && s->last.epoch==oso_snapshot_epoch() &&
        s->last.visit==oso_scene_visit() && s->last.lease==oso_actor_generation(1) &&
        s->world==gp_stDynamicWorld && s->ray==g_stEngineStructure.g_hMainActor &&
        oso_key_bool(oso_key_mind(s->ray),115,16)==0) {
        s->pending=0;
        s->running=1;
        if (p->id==91 || p->id==92) {
            OsoWaterProof *q=&s->water;
            q->key=s->last;
            q->world=s->world; q->actor=s->actor; q->ray=s->ray;
            q->mind=s->mind; q->hero=s->hero; q->field=s->field;
            q->phase=s->before==1 && oso_water_owner(q) && *q->field==0;
        }
        return;
    }
    if (s->running && old==c+10 && to==5 && s->water.phase==1 &&
        !s->waiting && s->used==8 && p->pages==8 && oso_water_owner(&s->water) &&
        oso_barrel_rule(m->p_stReflex)==3 && oso_water_restored(&s->water)) {
        oso_b115_stop();
        s->water.phase=2;
        return;
    }
    /* I3 can fly via I10. The normal I11->5 handback and every other
     * unexpected exit close this binding, including a new I1 or I6. */
    if (s->running && old==c+3 && to==11 && !s->waiting && s->used<p->pages &&
        oso_b115_schema(m,(int)s->used+1)) {
        s->waiting=1;
        return;
    }
    if (!s->running || !((old==c+2 && (to==10 || to==4)) ||
        (old==c+9 && to==4) ||
        (old==c+10 && to==4 && !s->waiting && s->used && s->used<p->pages))) oso_b115_stop();
}

static long oso_b115_button(HIE_tdstSuperObject *so,void *entry,void *next,long native)
{
    OsoB115 *s=&oso_b115;
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    int page;
    const OsoLessonSite *p;
    if (!(p=oso_b115_site(so)) || !(m=oso_key_mind(so)) ||
        oso_barrel_rule(m->p_stIntelligence)!=11 || !oso_ly_rule(m,1)) return native;
    c=m->p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=1 || !c->p_stRules || !(n=AI_M_GetNodeInterpret(c->p_stRules)) ||
        next!=n+4) return native;
    /* In particular, do not adopt an already running local lesson from
     * its page number, and do not fall back to a real local tap on a gap. */
    if (!s->running || !s->waiting || so!=s->actor || !oso_b115_current(p) || !oso_b115_flying(so,ray) ||
        so!=oso_b115_find(p) || ray!=oso_ly_find(1,0,0,"Rayman") ||
        m!=oso_ly_mind(so,11,42,675,4,11) || oso_barrel_rule(m->p_stReflex)!=3 ||
        oso_key_bool(oso_key_mind(ray),115,16)!=0 ||
        (page=oso_key_byte(m,42,34))<1 || (unsigned)page>p->pages || !oso_b115_schema(m,page) ||
        (unsigned)page!=s->used+1 || (unsigned)page>s->last.pages ||
        !oso_b115_prompt(m,ray) || entry!=n[3].uId.hInputAction) return 0;
    s->waiting=0;
    ++s->used;
    return 1;
}
#undef OSO_B115_RAY
#undef OSO_B115_NODE
#endif

void oso_guide_poll(void)
{
    /* Poll even while the local guide has not reached its first prompt.
       An off-camera client can miss entire redraws between AI checks. */
#ifdef OSO_B115_GUEST
    oso_b115_poll();
#endif
    if (oso_seat()) (void)oso_sync_guide();
}
#endif

#ifndef OSO_DIRECTOR_TEST
#ifdef OSO_LESSON_HOST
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
/* GameEng.c, simulation thread only. Record evidence, never change the
 * interpreter's result. The host clock is advanced AFTER the AI pass. */
extern unsigned long oso_lesson_connection(void);
typedef struct {
    HIE_tdstSuperObject *world,*ray,*actor;
    AI_tdstMind *mind;
    AI_tdstComport *intel,*reflex;
    unsigned long epoch,visit,owner,connection,episode,last,held,press;
    uint64_t lease;
    unsigned from,state,pages,reserved,available;
    const OsoLessonSite *site;
} OsoLessonRecord;
static OsoLessonRecord oso_bast_lesson;
#ifndef OSO_WATER_ACK_H
#define OSO_WATER_ACK_H
#include <stdint.h>
typedef struct {
    uint64_t visit,lease;
    unsigned long epoch,owner,connection,episode;
    unsigned guide;
} OsoWaterKey;
typedef enum { OSO_WATER_BOUND=1, OSO_WATER_HANDBACK=2 } OsoWaterEvent;
int oso_water_lesson_pending(OsoWaterKey *out);
int oso_water_ack(const OsoWaterKey *key,OsoWaterEvent event);
#endif
static struct {
    OsoWaterKey key;
    unsigned pending,bound,terminal;
} oso_water;

static void oso_water_visit(void)
{
    uint64_t visit=oso_water.key.visit;
    oso_water.key=(OsoWaterKey){0};
    oso_water.key.visit=visit==UINT64_MAX ? visit : visit+1;
    oso_water.pending=oso_water.bound=oso_water.terminal=0;
}

static int oso_water_live(void)
{
    const OsoWaterKey *k=&oso_water.key;
    return oso_water.pending && oso_visit_started && oso_director_host() &&
        !oso_seat() && !oso_reconnecting() && (oso_campaign_live(1)&1u) &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,"Water_10") &&
        k->epoch==oso_snapshot_epoch() && k->owner==oso_owner_id(0) &&
        k->lease==oso_actor_generation(1) && k->connection==oso_lesson_connection();
}

int oso_water_lesson_pending(OsoWaterKey *out)
{
    if (!out) return 0;
    *out=(OsoWaterKey){0};
    if (!oso_water_live()) return 0;
    *out=oso_water.key;
    return 1;
}

int oso_water_ack(const OsoWaterKey *k,OsoWaterEvent event)
{
    OsoWaterKey a;
    if (!k || !oso_water_lesson_pending(&a) || k->visit!=a.visit || k->lease!=a.lease ||
        k->epoch!=a.epoch || k->owner!=a.owner || k->connection!=a.connection ||
        k->episode!=a.episode || k->guide!=a.guide) return 0;
    if (event==OSO_WATER_BOUND) {
        oso_water.bound=1;
        return 1;
    }
    if (event!=OSO_WATER_HANDBACK || !oso_water.bound || !oso_water.terminal) return 0;
    oso_water.pending=0;
    return 1;
}

static void oso_water_arm(const OsoLessonRecord *s)
{
    if (oso_water.pending || (s->site->id!=91 && s->site->id!=92) ||
        !oso_director_map_equal(s->site->level,"Water_10")) return;
    oso_water.key=(OsoWaterKey){oso_water.key.visit,s->lease,s->epoch,s->owner,
                                s->connection,s->episode,s->site->id};
    oso_water.pending=1;
    oso_water.bound=oso_water.terminal=0;
}

static void oso_water_sample(const OsoLessonRecord *s)
{
    const OsoWaterKey *k=&oso_water.key;
    /* Only after validated available sampling. Never migrate proof. */
    if (oso_water.pending && !oso_water.bound && !oso_water.terminal &&
        !s->pages && s->state!=5 && s->episode==k->episode && s->site->id==k->guide &&
        s->owner==k->owner && s->lease==k->lease && s->epoch==k->epoch &&
        s->connection>k->connection && s->connection==oso_lesson_connection())
        oso_water.key.connection=s->connection;
    if (s->state==5 && s->pages==8 && s->episode==k->episode && s->site->id==k->guide &&
        s->owner==k->owner && s->connection==k->connection && s->lease==k->lease &&
        s->epoch==k->epoch && oso_water_live()) oso_water.terminal=1;
}


static void oso_lesson_clear(void)
{
    oso_bast_lesson=(OsoLessonRecord){0};
}

static void oso_lesson_retire(void *actor)
{
    if (actor && (actor==oso_bast_lesson.actor || actor==oso_bast_lesson.ray))
        oso_lesson_clear();
}

/* Keep observing a reservation, never lend it input or publish it. The
 * validated drivers record may lag presence by a simulation step. */
extern int oso_lesson_fire(unsigned long);
extern int oso_lesson_split_fire(unsigned long);
static int oso_lesson_context(OsoLessonRecord *s)
{
    MS_tdxHandleToStandardGame st;
    unsigned long connection=oso_lesson_connection();
    int active;
    if (!s->actor || !s->world || s->world!=gp_stDynamicWorld || !oso_visit_started ||
        oso_seat() || !oso_director_host() ||
        !s->site || oso_lesson_site(g_stEngineStructure.szLevelName,s->site->id)!=s->site ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        oso_scene_active() || oso_life_wiped() || oso_encounter_waiting() || oso_reconnecting() ||
        !s->epoch || s->epoch!=oso_snapshot_epoch() || s->visit!=oso_scene_visit() ||
        !s->owner || s->owner!=oso_owner_id(0) || !s->lease || !s->connection ||
        !s->ray || s->ray!=g_stEngineStructure.g_hMainActor ||
        !(st=oso_std(s->ray)) || st->h_SuperObject!=s->ray ||
        st->otObjectPersonalType || st->otObjectFamilyType || st->otObjectModelType ||
        (st->ucMiscFlags&GAM_C_Always) ||
        s->actor!=oso_ly_find(s->site->id,s->site->family,s->site->model,s->site->name)) return 0;
    active=s->ray==oso_player_actor(1);
    if (!active) {
        if (s->state==2 || connection || s->lease!=oso_reserved_main_generation(s->ray) ||
            (oso_campaign_deaths()&1u) || !st->ucHitPoints || oso_hero_terminal(s->ray)) return 0;
        s->reserved=1;
    } else {
        if (s->lease!=oso_actor_generation(1) || !(oso_campaign_live(1)&1u) ||
            (connection && connection<s->connection)) return 0;
        if (connection>s->connection) {
            if (s->state==2 || s->press) return 0;
            s->connection=connection;
            s->reserved=0;
        }
    }
    s->available=active && !s->reserved && connection==s->connection &&
        !oso_party_paused() && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu;
    return s->state!=2 || s->available;
}

static int oso_lesson_walk(const OsoLessonRecord *s,int enabled)
{
    AI_tdstMind *m=oso_key_mind(s->ray);
    AI_tdstDsgVar *v;
    return m && m->p_stAIModel && (v=m->p_stAIModel->p_stDsgVar) &&
        v->ucNbDsgVar==115 && v->ulSize==523 && m->p_stDsgMem && m->p_stDsgMem->p_p_stDsgVar &&
        *m->p_stDsgMem->p_p_stDsgVar==v && oso_ly_value(m,16,515,eDsgVarType_Boolean,enabled) &&
        !v->p_stDsgVarInfo[16].eSaveType;
}

static int oso_lesson_phase(const OsoLessonRecord *s,unsigned from,unsigned to,unsigned reaction,unsigned pages)
{
    AI_tdstMind *m=oso_ly_mind(s->actor,11,42,675,from,to);
    AI_tdstAIModel *model;
    AI_tdstIntelligence *r;
    AI_tdstScriptAI *table;
    return m && m==s->mind && (model=m->p_stAIModel) &&
        model->p_stDsgVar==*m->p_stDsgMem->p_p_stDsgVar &&
        model->p_stScriptAIIntell==*m->p_stIntelligence->p_p_stScriptAI &&
        model->p_stScriptAIIntell->p_stComport==s->intel &&
        (r=m->p_stReflex) && r->p_p_stScriptAI && (table=*r->p_p_stScriptAI) &&
        table==model->p_stScriptAIReflex && table->ulNbComport==4 &&
        table->p_stComport==s->reflex && r->p_stCurrentComport==s->reflex+reaction-1 &&
        oso_ly_value(m,0,674,eDsgVarType_0To255,(int)s->site->pages) &&
        oso_ly_value(m,3,96,eDsgVarType_Integer,(int)s->site->radius) &&
        oso_ly_value(m,11,673,eDsgVarType_0To255,(int)s->site->flight) &&
        oso_ly_value(m,19,336,eDsgVarType_Integer,(int)s->site->key) &&
        oso_ly_value(m,33,669,eDsgVarType_Boolean,pages<s->site->pages) &&
        oso_ly_value(m,34,668,eDsgVarType_0To255,(int)pages+1);
}

/* Test a copy: sector traversal cannot update driver authority. */
static int oso_b115_reserved_flight(HIE_tdstSuperObject *so,HIE_tdstSuperObject *ray)
{
    OsoLessonRecord probe=oso_bast_lesson;
    return probe.state==3 && probe.actor==so && probe.ray==ray && !oso_player_actor(1) &&
        oso_lesson_context(&probe) && probe.reserved && oso_lesson_phase(&probe,2,3,2,0) &&
        oso_lesson_walk(&probe,0);
}

static AI_tdstNodeInterpret *oso_lesson_tree(AI_tdstComport *c,unsigned count,unsigned rule,unsigned end)
{
    AI_tdstNodeInterpret *n;
    if (c->ucNbRules!=count || !c->p_stRules || !(n=AI_M_GetNodeInterpret(c->p_stRules+rule-1))) return NULL;
    for (unsigned i=0;i<end;i++) if (!n[i].ucDepth || n[i].eType==E_ti_EndTree) return NULL;
    return n[end].eType==E_ti_EndTree ? n : NULL;
}

#define OSO_LN(k,d,t,v) (n[k].ucDepth==(d) && n[k].eType==E_ti_##t && n[k].uParam.lValue==(v))
#define OSO_LR(k,d) (n[k].ucDepth==(d) && n[k].eType==E_ti_PersoRef && \
                     n[k].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(s->ray))
#define OSO_LC(k,d,c) (n[k].ucDepth==(d) && n[k].eType==E_ti_ComportRef && n[k].uParam.pComport==(c))

static int oso_lesson_script(const OsoLessonRecord *,int,void *,void *);

/* A distance read is a candidate for this step only. Its result, the ground
 * predicate, the lock and the actual I2 -> I3 transition remain native. */
static int oso_lesson_range(void *actor,void *origin,void *target,void *after)
{
    OsoLessonRecord candidate={0},*s=&candidate;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    if (!actor || actor!=origin || !target || target!=g_stEngineStructure.g_hMainActor ||
        !(st=oso_std(actor)) || oso_seat() ||
        !(s->site=oso_lesson_site(g_stEngineStructure.szLevelName,(unsigned)st->otObjectPersonalType+1u)) ||
        /* A second Water guide can run the same rule with the same key.
         * Only a provisional range or completed release can be superseded. */
        (oso_bast_lesson.actor && oso_bast_lesson.state!=2 && oso_bast_lesson.state!=5) ||
        !(m=oso_ly_mind(actor,11,42,675,1,2)) || !oso_ly_rule(m,2)) return 0;
    s->world=gp_stDynamicWorld;
    s->actor=actor;
    s->ray=target;
    s->mind=m;
    s->epoch=oso_snapshot_epoch();
    s->visit=oso_scene_visit(); /* zero on a dedicated host; director resets delimit visits */
    s->owner=oso_owner_id(0);
    s->lease=oso_actor_generation(1);
    s->connection=oso_lesson_connection();
    s->episode=oso_cp_publish_key();
    s->from=1;
    s->state=2;
    if (!s->episode || !oso_lesson_context(s) || !oso_lesson_walk(s,1) ||
        !(s->intel=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport) ||
        !m->p_stAIModel || !m->p_stAIModel->p_stScriptAIReflex ||
        !(s->reflex=m->p_stAIModel->p_stScriptAIReflex->p_stComport) ||
        !oso_lesson_phase(s,1,2,4,0) || !(n=oso_lesson_tree(s->intel+1,2,2,477)) ||
        after!=n+8 || !OSO_LN(3,1,KeyWord,eKeyWord_If4) || !OSO_LN(4,2,Condition,eCond_Et) ||
        !OSO_LN(5,3,Condition,eCond_Lesser) || !OSO_LN(6,4,Function,eFunc_DistanceToPerso) ||
        !OSO_LR(7,5) || !OSO_LN(8,4,DsgVarRef,3) || !OSO_LN(9,3,Operator,eOperator_Ultra) ||
        !OSO_LR(10,4) || !OSO_LN(11,4,Condition,eCond_CollideWithGround) ||
        !OSO_LN(12,1,KeyWord,eKeyWord_Then) || !OSO_LN(13,2,Operator,eOperator_Affect) ||
        !OSO_LN(14,3,Operator,eOperator_Dot) || !OSO_LR(15,4) ||
        !OSO_LN(16,4,DsgVarRef,16) || !OSO_LN(17,3,Constant,0) ||
        !OSO_LN(474,2,Procedure,eProc_ChangeMyComportAndMyReflex) ||
        !OSO_LC(475,3,s->intel+2) || !OSO_LC(476,3,s->reflex+1) ||
        !oso_lesson_script(s,0,NULL,NULL) || !oso_lesson_script(s,1,NULL,NULL)) return 0;
    oso_bast_lesson=candidate;
    return 1;
}

static int oso_lesson_script(const OsoLessonRecord *s,int just,void *entry,void *next)
{
    AI_tdstNodeInterpret *n=just ? oso_lesson_tree(s->intel+10,1,1,76) :
                                  oso_lesson_tree(s->intel+3,2,1,17);
    if (!n || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=21 ||
        n[3].uId.hInputAction!=IPT_g_hInputStructure.d_stEntryElementArray+21 ||
        !OSO_LN(1,1,KeyWord,eKeyWord_If) ||
        !OSO_LN(2,2,Condition,(just ? eCond_JustPressedBut : eCond_PressedBut)) ||
        n[3].ucDepth!=3 || n[3].eType!=E_ti_Button ||
        !OSO_LN(4,1,KeyWord,eKeyWord_Then) || oso_bound_key(n[3].uId.hInputAction)!=32 ||
        (entry && (next!=n+4 || n[3].uId.hInputAction!=entry))) return 0;
    if (!just) {
        n=oso_lesson_tree(s->intel+3,2,2,58);
        return n && OSO_LN(56,3,Procedure,eProc_ChangeMyComport) && OSO_LC(57,4,s->intel+10);
    }
    return OSO_LN(14,2,Operator,eOperator_PlusAffect) && OSO_LN(15,3,DsgVarRef,34) &&
        OSO_LN(16,3,Constant,1) && OSO_LN(18,3,Condition,eCond_Greater) &&
        OSO_LN(19,4,DsgVarRef,34) && OSO_LN(20,4,DsgVarRef,0) &&
        OSO_LN(22,3,Operator,eOperator_Affect) && OSO_LN(23,4,DsgVarRef,33) &&
        OSO_LN(24,4,Constant,0) && OSO_LN(36,3,MetaAction,eMetaAction_ExecuteAction) &&
        n[37].eType==E_ti_ActionRef && n[37].ucDepth==4 && n[37].uParam.lValue &&
        OSO_LN(45,3,Operator,eOperator_Affect) && OSO_LN(46,4,Operator,eOperator_Dot) &&
        OSO_LR(47,5) && OSO_LN(48,5,DsgVarRef,16) && OSO_LN(49,4,Constant,1) &&
        OSO_LN(50,3,Procedure,eProc_SetActionReturn) && OSO_LN(51,4,Constant,1) &&
        OSO_LN(52,3,Procedure,eProc_ChangeMyComportAndMyReflex) &&
        OSO_LC(53,4,s->intel+4) && OSO_LC(54,4,s->reflex) &&
        OSO_LN(74,3,Procedure,eProc_ChangeMyComport) && OSO_LC(75,4,s->intel+3);
}
#undef OSO_LN
#undef OSO_LR
#undef OSO_LC

/* The existing Ly tap receives the resolved input entry and post-operand
 * cursor. A true input is provisional until the script also changes d34. */
static void oso_lesson_poll(void *actor,void *entry,void *next,int just,long native)
{
    OsoLessonRecord *s=&oso_bast_lesson;
    if (!actor || actor!=s->actor || !entry || !next || (just!=0 && just!=1) ||
        s->state!=(just ? 11u : 4u) || s->pages>=s->site->pages) return;
    if (!oso_lesson_context(s) || !oso_lesson_phase(s,s->from,s->state,3,s->pages) ||
        !oso_lesson_walk(s,0)) { oso_lesson_clear(); return; }
    if (!oso_ly_rule(s->mind,1) || !oso_lesson_script(s,just,entry,next)) return;
    /* I4 may finish drawing without held Fire. Either result is only evidence
     * of a poll; neither is evidence of an approved page. */
    if (!just) s->held=oso_cp_publish_key();
    else if (native && !s->press &&
        ((s->available && oso_lesson_fire(s->connection)) ||
         (!s->available && !s->reserved && !oso_party_paused() &&
          !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && oso_lesson_split_fire(s->connection))))
        s->press=oso_cp_publish_key();
}

static void oso_lesson_change(void *actor,AI_tdstIntelligence *ai,const OsoRule *e)
{
    OsoLessonRecord *s=&oso_bast_lesson;
    unsigned long tick;
    unsigned pages,reaction;
    if (!actor || actor!=s->actor || e->reflex) return;
    tick=oso_cp_publish_key();
    pages=s->pages;
    reaction=s->state==2 ? 4 : (s->state==3 || s->state==10) ? 2 : 3;
    if (!tick || e->actor!=s->site->id || e->family!=s->site->family || e->model!=s->site->model || e->from!=s->state ||
        !oso_lesson_context(s)) goto invalid;
    switch (s->state) {
    case 2:
        if (tick!=s->episode || e->to!=3) goto invalid;
        break;
    case 3:
        if (e->to!=4 && e->to!=10) goto invalid;
        break;
    case 10:
        if (e->to!=4) goto invalid;
        break;
    case 4:
        if (e->to!=11 || s->held!=tick || pages>=s->site->pages) goto invalid;
        s->held=0;
        break;
    case 11:
        if (e->to==4 && pages+1<s->site->pages && s->press==tick) ++pages;
        else if (e->to==5 && pages+1==s->site->pages && s->press==tick) ++pages;
        else if (e->to!=5 || pages!=s->site->pages || s->press) goto invalid;
        s->press=0;
        break;
    default: goto invalid;
    }
    /* A combined change reports intelligence before it switches reflex. */
    if (!oso_lesson_phase(s,e->from,e->to,reaction,pages) ||
        ai!=s->mind->p_stIntelligence || !oso_ly_rule(s->mind,e->from==11 ? 1 : 2) ||
        (e->from==11 && !oso_lesson_script(s,1,NULL,NULL)) ||
        !oso_lesson_walk(s,e->to==5)) goto invalid;
    s->pages=pages;
    s->from=e->from;
    s->state=e->to;
    if (e->from==2) oso_water_arm(s);
    return;
invalid:
    oso_lesson_clear();
}

/* Call after oso_cp_clock(tick) once per WORLD, including unsent frames.
 * The last accepted press is visible throughout the blocking action. */
int oso_lesson_state(unsigned long *episode,unsigned *guide,unsigned *pages,unsigned *released)
{
    OsoLessonRecord *s=&oso_bast_lesson;
    unsigned long tick=oso_cp_previous;
    unsigned count=s->pages;
    if (!episode || !guide || !pages || !released) return 0;
    *episode=0;
    *guide=*pages=*released=0;
    if (!s->actor) return 0;
    if (s->state==2 || !tick || (s->last ? tick!=s->last && tick!=s->last+1 : tick!=s->episode) ||
        !oso_lesson_context(s)) goto invalid;
    if (s->press) {
        if (s->press!=tick || s->state!=11 || count+1!=s->site->pages) goto invalid;
        count=s->site->pages;
    }
    if (!oso_lesson_phase(s,s->from,s->state,s->state==5 ? 1 :
                         (s->state==3 || s->state==10) ? 2 : 3,count) ||
        (s->state==11 && !oso_lesson_script(s,1,NULL,NULL)) ||
        (s->state!=5 && !oso_lesson_walk(s,0))) goto invalid;
    s->press=0;
    s->last=tick;
    s->pages=count;
    if (!s->available) return 0;
    *episode=s->episode;
    *guide=s->site->id;
    *pages=count;
    *released=s->state==5;
    oso_water_sample(s);
    return 1;
invalid:
    oso_lesson_clear();
    return 0;
}
#endif
/* I2r2 runs before the first local 4 -> 11. A distant guest can have
   received the entire lesson while this guide is still waiting for Ray.
   Reject only its initial F3 poll; I3 onward owns the native handback. */
int oso_guide_range_closed(void *actor,void *origin,void *target,void *after)
{
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    OsoGuideSync *s=oso_guest_guide;
#ifdef OSO_B115_GUEST
    if (actor==origin && target==ray && oso_b115_closed(actor,ray,after)) return 1;
#endif
#ifdef OSO_LESSON_HOST
    if (actor && actor==origin && ray && target==ray && !oso_seat() &&
        oso_director_host() && oso_director_map_equal(g_stEngineStructure.szLevelName,"Water_10") &&
        (st=oso_std(actor)) && (st->otObjectPersonalType==90 || st->otObjectPersonalType==91) &&
        (m=oso_ly_mind(actor,11,42,675,1,2)) && oso_ly_rule(m,2) &&
        (c=m->p_stIntelligence->p_stCurrentComport) && (n=oso_lesson_tree(c,2,2,477)) &&
        after==n+8 && n[6].eType==E_ti_Function && n[6].uId.eFuncId==eFunc_DistanceToPerso &&
        n[7].eType==E_ti_PersoRef && n[7].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(ray) &&
        n[8].eType==E_ti_DsgVarRef && n[8].uParam.lValue==3) {
        if (oso_water.pending || !oso_water.key.visit || oso_water.key.visit==UINT64_MAX ||
            oso_cp_publish_key()<=oso_water.key.episode) return 1;
        if (!oso_lesson_range(actor,origin,target,after)) return 1;
    } else oso_lesson_range(actor,origin,target,after);
#endif
    /* Learn_10 #79, before its first flight only. The controller arms
       d3 locally; that says nothing about the host's walk. */
    if (actor==origin && ray && target==ray && oso_seat()>=1 && oso_seat()<=4 &&
        (st=oso_std(actor)) && st->otObjectPersonalType==78) {
        unsigned long t=oso_snapshot_tick(),visit=oso_scene_visit();
        if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
            !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") ||
            !oso_director_map_equal(oso_level(),"Learn_10") ||
            actor!=oso_ly_find(79,23,32,"JCP_SDZ_MurfyAOJ_I1") ||
            !(m=oso_ly_mind(actor,11,42,675,1,2)) || !oso_ly_rule(m,2) ||
            !oso_ly_value(m,0,674,eDsgVarType_0To255,7) ||
            !oso_ly_value(m,3,96,eDsgVarType_Integer,20) ||
            !oso_ly_value(m,19,336,eDsgVarType_Integer,1175) ||
            !oso_ly_value(m,34,668,eDsgVarType_0To255,1)) return 0;
        c=m->p_stIntelligence->p_stCurrentComport;
        if (c->ucNbRules!=2 || !c->p_stRules || !(n=AI_M_GetNodeInterpret(c->p_stRules+1)) ||
            after!=n+8 || n[5].eType!=E_ti_Condition || n[5].uId.eCondId!=eCond_Lesser ||
            n[6].eType!=E_ti_Function || n[6].uId.eFuncId!=eFunc_DistanceToPerso ||
            n[7].eType!=E_ti_PersoRef || n[7].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(ray) ||
            n[8].eType!=E_ti_DsgVarRef || n[8].uParam.lValue!=3) return 0;
        if (!oso_sync_guide() || !visit || t<visit || !oso_scene_current(t) ||
            oso_party_paused()) return 1;
        if (oso_guide_token_slot(oso_scene_id())==1) return 0;
        return !oso_walk79.handed;
    }
    if (!oso_guide_final_visit || actor!=origin || !ray || target!=ray ||
        !(st=oso_std(actor)) || st->otObjectPersonalType!=53 ||
        !oso_sync_guide() || !oso_guide_final_visit || oso_guide_final_visit!=oso_scene_visit() ||
        oso_scene_id() || s->tick!=oso_snapshot_tick() || s->page || s->local || s->waiting ||
        s->approved!=oso_guides[0].pages || oso_party_paused() ||
        actor!=oso_ly_find(54,23,32,"JCP_SDZ_MurfyAOJ_Iun") ||
        !(m=oso_ly_mind(actor,11,42,675,1,2)) || !oso_ly_rule(m,2) ||
        !oso_ly_value(m,0,674,eDsgVarType_0To255,9) ||
        !oso_ly_value(m,3,96,eDsgVarType_Integer,17) ||
        !oso_ly_value(m,19,336,eDsgVarType_Integer,1176) ||
        !oso_ly_value(m,34,668,eDsgVarType_0To255,1)) return 0;
    c=m->p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=AI_M_GetNodeInterpret(c->p_stRules+1)) ||
        after!=n+8) return 0;
    return n[5].eType==E_ti_Condition && n[5].uId.eCondId==eCond_Lesser &&
           n[6].eType==E_ti_Function && n[6].uId.eFuncId==eFunc_DistanceToPerso &&
           n[7].eType==E_ti_PersoRef && n[7].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(ray) &&
           n[8].eType==E_ti_DsgVarRef && n[8].uParam.lValue==3;
}
#endif

long oso_tutorial_button(void *actor, long pressed)
{
    unsigned long token=oso_tutorial_scene();
#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_GUIDE_FIXTURE)
    int i;
    for (i=0;actor && i<OSO_GUIDE_COUNT;++i)
        if (actor==oso_guest_prompt[i] && oso_sync_guide() && actor==oso_guest_prompt[i])
            return oso_guide_local_button(oso_guest_guide+i,pressed);
#endif
    if (!token || actor!=oso_guide || !oso_director_host()) return pressed;
    /* This guide has one JustPressedBut read in behavior 11. Never write
       the shared attack key or authorize the next page with this vote. */
    if (!oso_guide_waiting || !oso_campaign_page_vote(token)) return 0;
    oso_guide_waiting=0;
    return 1;
}

static void oso_tutorial_edge(void *actor, const OsoRule *edge, unsigned long count)
{
    const char *event;
    unsigned long token;
    int slot=oso_guide_slot(edge->actor);
    if (!actor || edge->reflex || slot<0 || edge->family!=23 || edge->model!=32 ||
        count!=11 || !oso_director_map_equal(edge->level,"Learn_10") ||
        (oso_guide && (actor!=oso_guide || slot!=oso_guide_token_slot(oso_cut)))) return;
    if (edge->from==4 && edge->to==11) {
        if (oso_outer || oso_entry_actor || oso_final_group ||
            (oso_cut && !oso_guide) || oso_stage==OSO_ENCOUNTER_DEFEATED) return;
        event=oso_guide ? "NEXT" : "BEGIN";
        if (oso_guide && !oso_scene_finish(oso_cut)) return;
        /* Drive the ordinal solely from the native script. */
        oso_guide_page=oso_guide ? oso_guide_page+1 : 1;
        token=oso_token();
        if (!(token&0xfffffful)) token=oso_token();
        token=oso_guide_token(slot,token,oso_guide_page);
        if (!token || !oso_scene_begin(token)) {
            oso_guide=NULL;
            oso_cut=0;
            oso_guide_waiting=0;
            return;
        }
        oso_guide=actor;
        oso_cut=token;
        oso_cut_group=0;
        oso_guide_waiting=1;
    } else {
        if (!oso_guide) return;
        oso_guide_waiting=0;
        if (edge->from==11 && edge->to==4) return; /* Keep controls held while drawing. */
        token=oso_cut;
        if (!oso_scene_finish(token)) return;
        event=edge->from==11 && edge->to==5 ? "END" : "CANCEL";
        oso_cut=0;
        oso_guide=NULL;
    }
    if (oso_trace) {
        fprintf(oso_trace,"DIALOGUE %lu %s %ld %lu\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                event,edge->actor,token);
        fflush(oso_trace);
    }
}

#ifdef OSO_DIRECTOR_TEST
#define oso_cinematic_scene(r) ((void)0)
#define oso_recap_edge(actor,r) ((void)0)
#define oso_chair_edge(actor,r) ((void)0)
#define oso_chair_reset() ((void)0)
#else
#include "oso_chair_arrival.h"
#include "oso_cinematic_hold.h"
#define OSO_SHELL_IMPLEMENTATION
#include "oso_shell_ride.h"
#undef OSO_SHELL_IMPLEMENTATION
#include "oso_shell_exit.h"
#include "oso_shell_interrupt.h"
#include "oso_morb_change.h"
#include "oso_direct_teleport.h"
#include "oso_mounted_finish.h"
#include "GAM/PlayAnim/PlayAnim.h"
#include "oso_prelude.h"
#endif

static void oso_dispatch(const OsoRule *r)
{
    const char *event = r->event;
    unsigned long token;
    if (oso_final_group || oso_stage==OSO_ENCOUNTER_DEFEATED) return;
    if (!strcmp(event,"FINALE")) {
        /* A separate, reviewed final edge must follow the matching terminal
           event. Closing a scene or encountering the menu never suffices. */
        if (oso_cut || oso_entry_actor || !oso_campaign_survivors()) return;
        if (oso_stage==OSO_ENCOUNTER_ENDING && oso_outer && r->group==oso_group &&
            !oso_pending_finale) {
            oso_pending_finale=1;
            oso_applied(r,oso_outer);
        } else if (oso_stage==OSO_ENCOUNTER_RELEASED && !oso_outer && oso_terminal_token &&
                   r->group == oso_terminal_group) {
            oso_final_group = r->group;
            oso_applied(r,oso_terminal_token);
        }
    } else if (!strcmp(event,"SCENE") || !strcmp(event,"SCENE_TO_EXIT")) {
        if (oso_cut) return;
        token = oso_token();
        if (oso_scene_begin(token)) {
            oso_cut = token;
            oso_cut_group = r->group;
            oso_scene_destination = r->destination[0] ? r->destination : NULL;
            oso_cinematic_scene(r);
            oso_applied(r,token);
        }
    } else if (!strcmp(event,"END_SCENE")) {
        if (!oso_scene_destination && oso_cut && oso_cut_group == r->group && oso_scene_finish(oso_cut)) {
            oso_applied(r,oso_cut);
            oso_cut = oso_cut_group = 0;
            oso_cinematic_scene(NULL);
        }
    } else if (!strcmp(event,"BOSS") || !strcmp(event,"SCRIPT")) {
        int kind = !strcmp(event,"BOSS") ? OSO_BOSS_FIGHT : OSO_SCRIPTED_PART;
        if (oso_outer || !oso_campaign_survivors()) return;
        token = oso_token();
        if (!oso_encounter_begin(kind, token)) return;
        oso_terminal_group = oso_terminal_token = 0;
        oso_group = r->group;
        oso_kind = kind;
        oso_outer = token;
        oso_stage=OSO_ENCOUNTER_ACTIVE;
        oso_phase_count=0;
        oso_pending_finale=0;
        oso_applied(r,token);
    } else if (oso_outer && oso_group == r->group && oso_stage!=OSO_ENCOUNTER_ENDING) {
        if (!strcmp(event,"PHASE")) {
            /* A native phase edge keeps the same outer token. */
            oso_stage=OSO_ENCOUNTER_PHASE;
            ++oso_phase_count;
            if (oso_trace) {
                fprintf(oso_trace,"PHASE %lu %lu %lu\n",oso_group,oso_outer,r->to);
                fflush(oso_trace);
            }
            oso_applied(r,oso_outer);
        } else if ((oso_kind == OSO_BOSS_FIGHT && !strcmp(event,"END_BOSS")) ||
                   (oso_kind == OSO_SCRIPTED_PART && !strcmp(event,"END_SCRIPT"))) {
            oso_stage=OSO_ENCOUNTER_ENDING;
            oso_applied(r,oso_outer);
        }
    }
}

/* Opening movement pauses recovery but keeps living arrivals playable.
   Never start a vote or assign an encounter victory for this handoff. */
static void oso_entry_change(long controller)
{
    if (oso_trace) {
        fprintf(oso_trace,"ENTRY %lu %s %ld\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                controller ? "BEGIN" : "END",controller ? controller : oso_entry_actor);
        fflush(oso_trace);
    }
    oso_entry_actor = controller;
}

#if defined(RAYMAN2_REGRESS) && !defined(OSO_DIRECTOR_TEST)
static int oso_guardian_movie_locked(void *actor);
#endif

/* The shared scripts also initialise on maps with no movie. Require an
   active controller and matching hero reflex. Group zero is reserved for
   runtime observations, never a reviewed terminal. */
static void oso_shared_edge(OsoRule *edge, void *actor)
{
    int lower_lock=0;
    char family[16], model[16];
    HIE_tdstSuperObject *hero = g_stEngineStructure.g_hMainActor;
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (oso_entry_actor && ((!edge->reflex && edge->actor == oso_entry_actor && edge->from == 2) ||
                            (edge->reflex && actor == hero && edge->to == 4)))
        oso_entry_change(0);
    if (oso_movie_actor) {
        if ((!edge->reflex && edge->actor == oso_movie_actor && edge->from == 4) ||
            (edge->reflex && actor == hero && edge->from == 14)) {
            strcpy(edge->event,"END_SCENE");
            oso_dispatch(edge);
            if (!oso_cut) oso_movie_actor = 0;
        }
        return;
    }
    /* OLD_THX and the hero may run in either order. The normal branch
       below already covers a locked hero when playback starts. For the
       opposite order, accept only the same-step hero reflex in this
       reviewed lower chamber, never the intro controller or a later lock. */
    if (oso_guardian_outro.stopped && oso_director_map_equal(edge->level,"Helic_30")) {
        if (!edge->reflex && edge->actor==25) {
            oso_guardian_outro.pending=0;
            if (edge->family==16 && edge->model==20 && edge->from==1 && edge->to==6)
                oso_guardian_outro.controller=actor;
            else {
                if (actor && actor==oso_guardian_outro.controller && edge->family==16 &&
                    edge->model==20 && edge->from==6 && edge->to==4 && hero &&
                    !oso_cut && !oso_entry_actor && !oso_final_group && !oso_reflex(hero,14)) {
                    oso_type_label(family,edge->family,0);
                    oso_type_label(model,edge->model,1);
                    if (oso_director_map_equal(family,"Gen_Cinematique") &&
                        oso_director_map_equal(model,"OLD_THX")) {
#if defined(RAYMAN2_REGRESS) && !defined(OSO_DIRECTOR_TEST)
                        lower_lock=oso_guardian_movie_locked(actor);
#endif
                        if (!lower_lock) oso_guardian_outro.pending=frame;
                    }
                }
                oso_guardian_outro.controller=NULL;
            }
        } else if (edge->reflex && actor==hero && hero && oso_guardian_outro.pending) {
            int current=oso_guardian_outro.pending==frame;
            oso_guardian_outro.pending=0;
            if (current && !oso_cut && !oso_entry_actor && !oso_final_group &&
                edge->actor==1 && !edge->family && !edge->model && edge->to==14 &&
                oso_reflex(hero,14) && oso_campaign_survivors()) {
                oso_movie_actor=25;
                strcpy(edge->event,"SCENE");
                oso_dispatch(edge);
                if (!oso_cut) oso_movie_actor=0;
                return;
            }
        }
    }
    if (oso_cut || oso_final_group || !hero || edge->reflex || edge->actor > 65536) return;
    if (edge->from == 4 && edge->to == 2 && !oso_entry_actor && !oso_outer) {
        oso_type_label(family,edge->family,0);
        oso_type_label(model,edge->model,1);
        if (oso_director_map_equal(family,"Gen_ARG") && oso_director_map_equal(model,"ARG_DebutDeMap") &&
            oso_reflex(hero,2)) oso_entry_change(edge->actor);
        return;
    }
    if (edge->to != 4 || (edge->from != 6 && edge->from != 5)) return;
    oso_type_label(family,edge->family,0);
    oso_type_label(model,edge->model,1);
    if (!oso_director_map_equal(family,"Gen_Cinematique") ||
        !oso_director_map_equal(model,edge->from == 6 ? "OLD_THX" : "THX_Spielberg") ||
        /* A movie can begin before the map-entry controller releases the hero. */
        !(lower_lock || oso_reflex(hero,14) || (oso_entry_actor && oso_reflex(hero,2)))) return;
    oso_movie_actor = edge->actor;
    strcpy(edge->event,"SCENE");
    oso_dispatch(edge);
    if (!oso_cut) oso_movie_actor = 0;
}

/* IDs are 1-based positions within the native script's behavior table.
 * Accept a null initial state as 0. Reject foreign/misaligned pointers. */
static int oso_comport_id(AI_tdstScriptAI *table, void *value, unsigned long *id)
{
    uintptr_t base, delta;
    if (!value) { *id = 0; return 1; }
    if (!table || !table->p_stComport || table->ulNbComport > 65535) return 0;
    base = (uintptr_t)table->p_stComport;
    if ((uintptr_t)value < base) return 0;
    delta = (uintptr_t)value - base;
    if (delta % sizeof(AI_tdstComport) ||
        delta / sizeof(AI_tdstComport) >= table->ulNbComport) return 0;
    *id = (unsigned long)(delta / sizeof(AI_tdstComport)) + 1;
    return 1;
}

#ifndef OSO_DIRECTOR_TEST
static void oso_razor_native(const char *,void *,void *,void *,int,long);
static void oso_rc_native(const char *,void *,void *,void *,int,long);
/* Both receive the interpreter arguments even without OSRI1 or a nonce. */
#define OSO_RAZOR_NATIVE(...) do { oso_rc_native(__VA_ARGS__); oso_razor_native(__VA_ARGS__); } while (0)
#include "oso_razor_intermission.h"
#undef OSO_RAZOR_NATIVE
#define OSO_RAZOR_MOVIE oso_rc_token
#include "oso_razor_victory.h"
#define OSO_SKI_IMPLEMENTATION
#include "oso_ski_ride.h"
#undef OSO_SKI_IMPLEMENTATION
#include "oso_ski_loss.h"
#define OSO_MINE_IMPLEMENTATION
#include "oso_mine_ride.h"
#undef OSO_MINE_IMPLEMENTATION
#include "oso_mine_loss.h"
#include "oso_mine_movie.h"
#include "oso_clark_movie.h"
#include "oso_ski_dock.h"
#include "oso_ski_movie.h"
#include "oso_ski_rescue.h"
#include "oso_opening_prompts.h"
#include "oso_temple_movie.h"
#ifdef RAYMAN2_REGRESS
#include "oso_guardian_outro.h"
#endif
#include "oso_rodeo_movie.h"
#include "oso_jail_movie.h"
#include "oso_vulca_movie.h"
#include "oso_glob20_movie.h"
#include "oso_learn_movie.h"
#include "oso_jano_choice.h"
#include "oso_razor_recovery.h"
#undef OSO_RAZOR_MOVIE
#include "oso_razor_movie.h"
#define OSO_RAZOR_DRIVER_IMPLEMENTATION
#include "oso_razor_driver.h"
#undef OSO_RAZOR_DRIVER_IMPLEMENTATION
#include "oso_razor_charge.h"
#include "oso_razor_ending.h"

void oso_razor_flight_reset(void)
{
    oso_rc_cancel();
    oso_charge_reset();
    oso_razor_driver_reset();
    oso_razor_recovery_reset();
    oso_rf_reset();
}

#define OSO_MINE_DOCKS_IMPLEMENTATION
#include "oso_mine_docks.h"
#undef OSO_MINE_DOCKS_IMPLEMENTATION
#include "oso_vehicle_publish.h"
#include "oso_bonus_race.h"
int oso_script_exit_map(void *actor,void *next,int autosave,const char *literal)
{
    if (!oso_jail_request(actor,next,autosave,literal)) return 0;
    if (!oso_morb_request(actor,next,autosave,literal)) return 0;
    if (!oso_direct_request(actor,next,autosave,literal)) return 0;
    if (oso_director_host() && oso_director_map_equal(g_stEngineStructure.szLevelName,"Bonux"))
        return oso_bonus_map_request(actor,literal,autosave);
    return oso_shell_exit_map(actor,next,autosave,literal);
}
#endif

/* One fixed return portal per observed map. The exit and arrival animation
   both use the native hero. Only its idle range/contact checks see the team. */
static OsoPortal *oso_portal_slot(void *actor, int reserve)
{
    unsigned i;
    OsoPortal *empty=NULL;
    if (!actor) return NULL;
    for (i=0;i<sizeof oso_portals/sizeof *oso_portals;++i) {
        if (oso_portals[i].actor==actor) return oso_portals+i;
        if (!oso_portals[i].actor && !empty) empty=oso_portals+i;
    }
    return reserve ? empty : NULL;
}

/* Learn_10's first rescue (57/67) and deliberate revisit (68/69) can
   play while the hero remains in gameplay reflex. The selector chooses
   by its native remaining count. Never predict success from a checkpoint. */
static int oso_learn_hub_edge(void *actor,OsoRule *edge,unsigned long count)
{
    static const long movies[4]={57,67,68,69};
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    HIE_tdstSuperObject *hero=g_stEngineStructure.g_hMainActor;
    int i;
    char name[16];
    if (!actor || !oso_director_map_equal(edge->level,"Learn_10")) return 0;
    if (oso_learn_hub.frame!=frame || oso_cut || oso_entry_actor || oso_outer || oso_final_group)
        oso_learn_hub.pending=0;
    if (edge->reflex) {
        if (actor==hero && oso_learn_hub.pending) {
            long movie=oso_learn_hub.pending;
            oso_learn_hub.pending=0;
            if (edge->actor==1 && !edge->family && !edge->model && edge->to==14 &&
                oso_reflex(hero,14) && oso_campaign_survivors()) {
                oso_movie_actor=movie;
                strcpy(edge->event,"SCENE");
                oso_dispatch(edge);
                if (!oso_cut) oso_movie_actor=0;
                return !!oso_cut;
            }
        }
        return 0;
    }
    if (edge->actor==58 || edge->actor==70) {
        /* Only the reviewed dialogue actor's third behavior checks the
           held guide button. A state change immediately disarms it. */
        if (edge->actor!=oso_rescue_speaker()) return 0;
        oso_learn_hub.dialogue=count==3 && edge->family==20 && edge->model==28 &&
            edge->from==2 && edge->to==3 && oso_rescue_prompt() ? actor : NULL;
        if (oso_learn_hub.dialogue) oso_learn_hub.answered=0;
        return 0;
    }
    if (edge->actor==64) {
        unsigned long old=oso_learn_hub.cage==actor && oso_learn_hub.cage_frame==frame ?
                          oso_learn_hub.cage_state : 0;
        oso_learn_hub.cage=NULL;
        oso_learn_hub.selected_movies=0;
        if (count==8 && edge->family==27 && edge->model==36 && oso_learn_hub.state==4 &&
            ((edge->from==3 && edge->to==7) ||
             (old==edge->from && ((old==7 && edge->to==8) || (old==8 && edge->to==4))))) {
            oso_learn_hub.cage=actor;
            oso_learn_hub.cage_frame=frame;
            oso_learn_hub.cage_state=edge->to;
        }
        return 0;
    }
    if (edge->actor==73) {
        unsigned long old=oso_learn_hub.gate==actor ? oso_learn_hub.state : 0;
        unsigned seat=oso_learn_hub.approach_seat;
        int approached=seat && oso_learn_hub.approach_frame==frame &&
            (oso_campaign_survivors() & (1u<<(seat-1))) &&
            oso_learn_hub.outside_owner[seat-1]==oso_owner_id(seat-1);
        oso_learn_hub.approach_seat=0;
        memset(oso_learn_hub.outside_owner,0,sizeof oso_learn_hub.outside_owner);
        oso_learn_hub.gate=NULL;
        oso_learn_hub.state=0;
        oso_learn_hub.selected_movies=0;
        oso_learn_hub.selected_frame=frame;
        if (count==5 && edge->family==26 && edge->model==39 &&
            ((edge->from==1 && (edge->to==3 || edge->to==4)) ||
             (old==edge->from && ((edge->to==2 && (old==3 || old==4)) ||
                                  (old==2 && edge->to==5))))) {
            oso_type_label(name,edge->model,1);
            if (oso_director_map_equal(name,"SDZ_FinLearn10")) {
                oso_learn_hub.gate=actor;
                oso_learn_hub.state=edge->to;
                if (old==4 && edge->from==4 && edge->to==2 && oso_learn_hub.cage &&
                    oso_learn_hub.cage_state==4 && oso_learn_hub.cage_frame==frame) {
                    oso_learn_hub.selected_movies=3u; /* movies[0..1] */
                    oso_learn_hub.ready[0]=oso_learn_hub.ready[1]=NULL;
                }
                if (old==3 && edge->from==3 && edge->to==2 && approached) {
                    oso_learn_hub.selected_movies=12u; /* movies[2..3] */
                    oso_learn_hub.ready[2]=oso_learn_hub.ready[3]=NULL;
                }
                if (edge->to==3) {
                    OsoPortal *slot=oso_portal_slot(actor,1);
                    if (slot) *slot=(OsoPortal){actor,73,26,39,3};
                }
            }
        }
        oso_learn_hub.cage=NULL;
        if (!oso_learn_hub.gate || edge->from==1) oso_learn_hub.pending=0;
        return 0;
    }
    for (i=0;i<4 && movies[i]!=edge->actor;++i) {}
    if (i==4) return 0;
    oso_learn_hub.selected_movies&=1u<<i; /* Bind both transitions to one controller. */
    if (!((edge->from==1 && edge->to==6 && frame-oso_learn_hub.selected_frame==1) ||
          (edge->from==6 && edge->to==4 && frame-oso_learn_hub.selected_frame==2)))
        oso_learn_hub.selected_movies=0;
    if (oso_learn_hub.pending==edge->actor) oso_learn_hub.pending=0;
    if (count==9 && edge->family==20 && edge->model==29) {
        if (edge->from==1 && edge->to==6) {
            oso_learn_hub.ready[i]=actor;
            return 0;
        }
        if (actor==oso_learn_hub.ready[i] && edge->from==6 && edge->to==4 &&
            oso_learn_hub.gate && (oso_learn_hub.state==2 || oso_learn_hub.state==5) &&
            hero && !oso_reflex(hero,14) && !oso_cut && !oso_entry_actor && !oso_outer &&
            !oso_final_group && oso_campaign_survivors()) {
            oso_type_label(name,edge->family,0);
            if (oso_director_map_equal(name,"Gen_Cinematique")) {
                oso_type_label(name,edge->model,1);
                if (oso_director_map_equal(name,"OLD_THX")) {
                    if (oso_learn_hub.selected_movies) {
                        oso_learn_hub.selected_movies=0;
                        oso_learn_hub.ready[i]=NULL;
                        oso_movie_actor=edge->actor;
                        strcpy(edge->event,"SCENE");
                        oso_dispatch(edge);
                        if (!oso_cut) oso_movie_actor=0;
                        oso_learn_hub.prompt_token=oso_rescue_speaker() ? oso_cut : 0;
                        oso_learn_hub.dialogue=NULL;
                        return !!oso_cut;
                    }
                    oso_learn_hub.pending=edge->actor;
                    oso_learn_hub.frame=frame;
                }
            }
        }
    }
    oso_learn_hub.selected_movies=0;
    oso_learn_hub.ready[i]=NULL;
    return 0;
}

static void oso_portal_edge(void *actor, const OsoRule *edge)
{
    char name[16];
    OsoPortal *slot;
    if (edge->reflex) return;
    slot=oso_portal_slot(actor,1);
    if (!slot) return;
    if (slot->actor) *slot=(OsoPortal){0};
    /* Council #12 I4r1 has one DistanceToPerso(Fix Ray) < d2. Only
       that range test sees the party. I2 is a different counter script;
       the two World counts, movie choice and door remain native. */
    if (edge->actor==12 && edge->family==10 && edge->model==11 &&
        edge->from==1 && edge->to==4 && oso_director_map_equal(edge->level,"Nego_10")) {
        oso_type_label(name,edge->model,1);
        if (!strcmp(name,"DS1_ZyvaEnvoieT"))
            *slot=(OsoPortal){actor,edge->actor,edge->family,edge->model,edge->to};
        return;
    }
    if (edge->actor > 65536 ||
        !((edge->to == 7 && (edge->from == 1 || edge->from == 4 || edge->from == 2)) ||
          (edge->to == 2 && edge->from == 7))) return;
    oso_type_label(name,edge->family,0);
    if (strcmp(name,"pastille")) return;
    oso_type_label(name,edge->model,1);
    if (strcmp(name,"YAM_PastilleVer")) return;
    *slot=(OsoPortal){actor,edge->actor,edge->family,edge->model,edge->to};
}

/* The ending selector can reset while a rescuer is still standing at the
   cage, including on checkpoint restore. Only a fresh approach by that
   owner can satisfy behavior 3's DistanceToPerso < 10 on this visit. */
static int oso_learn_approach(HIE_tdstSuperObject *gate, HIE_tdstSuperObject *so, unsigned seat)
{
    unsigned long *outside=&oso_learn_hub.outside_owner[seat];
    unsigned long owner=so ? oso_owner_id(seat) : 0;
    MTH3D_tdstVector *a, *b;
    float x,y,z;
    if (*outside!=owner) *outside=0;
    if (!owner || !gate->hGlobalMatrix || !so->hGlobalMatrix) return (*outside=0);
    a=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(gate));
    b=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
    if (!a || !b || !oso_coord(a->xX) || !oso_coord(a->xY) || !oso_coord(a->xZ) ||
        !oso_coord(b->xX) || !oso_coord(b->xY) || !oso_coord(b->xZ)) return (*outside=0);
    x=a->xX-b->xX;
    y=a->xY-b->xY;
    z=a->xZ-b->xZ;
    if (x*x+y*y+z*z>=100.0f) *outside=owner;
    else if (*outside==owner) {
        oso_learn_hub.approach_seat=seat+1;
        oso_learn_hub.approach_frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    }
    return *outside==owner;
}

int oso_portal_choices(void *actor, void *origin, void *target, void **choices, int center)
{
    void *main = g_stEngineStructure.g_hMainActor;
    OsoPortal *slot;
    MS_tdxHandleToStandardGame st;
    unsigned live;
    int i;
    if (!main ||
        !((origin == actor && target == main) || (origin == main && target == actor)) ||
        !(slot=oso_portal_slot(actor,0)) || (center && slot->state!=2) ||
        !oso_director_host()) return 0;
    if (slot->state==4 && (origin!=actor || target!=main ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Nego_10"))) return 0;
    if (slot->state==3 && (actor!=oso_learn_hub.gate || oso_learn_hub.state!=3 ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10"))) {
        *slot=(OsoPortal){0};
        return 0;
    }
    st=oso_std((HIE_tdstSuperObject *)actor);
    if (!st || st->otObjectPersonalType!=slot->id-1 ||
        st->otObjectFamilyType!=slot->family || st->otObjectModelType!=slot->model) {
        *slot=(OsoPortal){0};
        return 0;
    }
    /* No live hero means no contact. A vacant P1 still has a native actor. */
    live = oso_campaign_survivors();
    if (slot->state==4 && (oso_party_paused() || oso_reconnecting() || oso_life_wiped() ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll))) live=0;
    if (slot->state==3) oso_learn_hub.approach_seat=0;
    for (i = 0; i < 4; ++i) {
        HIE_tdstSuperObject *so = (live & (1u << i)) ? oso_player_actor(i+1) : NULL;
        st = oso_std(so);
        choices[i] = st && st->ucHitPoints && so->hGlobalMatrix &&
            (st->ucMiscFlags & GAM_C_Active) && !(st->ucMiscFlags & GAM_C_DesactivateAtAll) ? so : NULL;
        if (slot->state==4 && !oso_owner_id(i)) choices[i]=NULL;
        if (slot->state==3 && !oso_learn_approach(actor,choices[i],i)) choices[i]=NULL;
    }
    return 1;
}

#include "oso_shared_skip.h"
void oso_director_change(void *actor, int reflex, void *intel, void *old)
{
    AI_tdstIntelligence *ai = (AI_tdstIntelligence *)intel;
    MS_tdxHandleToStandardGame st;
    OsoRule edge = {0};
    const char *level = g_stEngineStructure.szLevelName;
    int i;
    if (!oso_director_host()) {
#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_GUIDE_FIXTURE)
#ifdef OSO_B115_GUEST
        if (!reflex) oso_b115_edge(actor,ai,old);
#endif
        if (reflex || !oso_seat() || !oso_director_map_equal(level,"Learn_10") ||
            !actor || !(st=oso_std((HIE_tdstSuperObject *)actor)) ||
            st->otObjectPersonalType<0 || st->otObjectPersonalType>=79 ||
            (i=oso_guide_slot(st->otObjectPersonalType+1))<0 || st->otObjectFamilyType!=23 ||
            st->otObjectModelType!=32 || !ai || !ai->p_p_stScriptAI ||
            !*ai->p_p_stScriptAI || (*ai->p_p_stScriptAI)->ulNbComport!=11 ||
            !oso_comport_id(*ai->p_p_stScriptAI,old,&edge.from) ||
            !oso_comport_id(*ai->p_p_stScriptAI,ai->p_stCurrentComport,&edge.to) ||
            !oso_sync_guide()) return;
        oso_guide_local_edge(oso_guest_guide+i,edge.from,edge.to);
        oso_guest_prompt[i]=oso_guest_guide[i].waiting ? actor : NULL;
#endif
        return;
    }
    oso_director_visit();
    if (!ai || !ai->p_p_stScriptAI ||
        !ai->p_stCurrentComport || strlen(level) >= sizeof edge.level) return;
    /* Cloned players can inherit the native hero's script and personal ID.
       Never let a co-op copy issue global campaign events. */
    for (i = 2; i <= 4; ++i) if (actor && actor == oso_player_actor(i)) return;
    st = oso_std((HIE_tdstSuperObject *)actor);
    if (!st || st->otObjectPersonalType < 0 || st->otObjectPersonalType >= 1000000 ||
        st->otObjectFamilyType < 0 || st->otObjectFamilyType > 999999999 ||
        st->otObjectModelType < 0 || st->otObjectModelType > 999999999 ||
        !oso_comport_id(*ai->p_p_stScriptAI, old, &edge.from) ||
        !oso_comport_id(*ai->p_p_stScriptAI, ai->p_stCurrentComport, &edge.to) ||
        edge.from == edge.to) return;
    strcpy(edge.level, level);
    edge.actor = st->otObjectPersonalType + 1;
    edge.family = st->otObjectFamilyType;
    edge.model = st->otObjectModelType;
    edge.reflex = reflex;
#ifdef OSO_LESSON_HOST
    oso_lesson_change(actor,ai,&edge);
#endif
    oso_recap_edge(actor,&edge);
    oso_chair_edge(actor,&edge);
#ifndef OSO_DIRECTOR_TEST
    oso_shell_edge(actor,&edge);
    oso_ski_edge(actor,&edge);
    oso_ski_loss_edge(actor,&edge);
    oso_mine_edge(actor,&edge);
    oso_mine_loss_edge(actor,&edge);
    oso_morb_edge(actor,&edge);
    oso_prelude_edge(actor,&edge);
    oso_direct_edge(actor,&edge);
    oso_bonus_edge(actor,&edge);
    oso_shell_exit_edge(actor,&edge,oso_shell_exit_mounted);
    oso_finish_edge(actor,&edge);
    oso_razor_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
    oso_razor_recovery_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
    oso_ri_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
#endif
    oso_hub_marker_edge(actor,&edge);
#ifdef OSO_HUB_DELEGATE_H
    oso_hub_entry_edge(actor,&edge);
#endif
    oso_portal_edge(actor,&edge);
#ifdef OSO_PICKUPS_H
    oso_barrel_edge(actor,edge.actor,reflex,edge.from,edge.to);
#endif
#ifdef OSO_GRAPPLE_PROGRESS_H
    oso_grapple_progress_edge(level,edge.actor,edge.family,edge.model,reflex,edge.from,edge.to);
#endif
    if (!reflex && edge.actor==13 && edge.family==2 && edge.model==12 &&
        oso_director_map_equal(level,"Helic_30"))
        oso_guardian_controller=edge.from==4 && edge.to==5 ? actor : NULL;
    if (!reflex && edge.actor==14 && edge.family==11 && edge.model==13 &&
        oso_director_map_equal(level,"Helic_30")) {
        oso_guardian_contact.actor=(*ai->p_p_stScriptAI)->ulNbComport==7 &&
            (edge.to==5 || edge.to==6) && oso_boss_identity(actor) ? actor : NULL;
        oso_guardian_contact.phase=edge.to;
    }
#ifdef OSO_LANDING_H
    oso_cp_entry_edge(actor,edge.actor,edge.family,edge.model,reflex,edge.from,edge.to);
#endif
    if (oso_trace) {
        fprintf(oso_trace,"EDGE %lu %s %ld %ld %ld %d %lu %lu\n",
                (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                level, edge.actor, edge.family, edge.model, reflex, edge.from, edge.to);
        fflush(oso_trace);
    }
    oso_guardian_fight_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
#ifndef OSO_DIRECTOR_TEST
    oso_temple_fight_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
#endif
#ifdef OSO_ACTORS_H
    oso_lead_edge(actor,edge.level,edge.actor,edge.family,edge.model,edge.reflex,
                  edge.from,edge.to,(*ai->p_p_stScriptAI)->ulNbComport);
#endif
    oso_tutorial_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
#ifndef OSO_DIRECTOR_TEST
    if (oso_rc_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_rf_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_mine_movie_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_ski_movie_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_ski_rescue_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_opening_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_tm_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_rodeo_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_ly_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_glob_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_clark_movie_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_jail_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_vulca_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_g20_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_learn_movie_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    if (oso_jano_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
#endif
    if (oso_shared_return(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport)) return;
    for (i = 0; i < oso_count; ++i)
        if (oso_same_edge(&edge, &oso_rules[i])) {
            if (!strcmp(oso_rules[i].event, "GATHER")) {
                if (!oso_final_group && oso_queue_gather(actor)) oso_applied(&oso_rules[i],oso_token());
            } else {
                unsigned long before=oso_cut;
                oso_dispatch(&oso_rules[i]);
                if (!before && oso_cut) oso_shared_open(actor,oso_rules+i,(*ai->p_p_stScriptAI)->ulNbComport);
            }
            return;
        }
    unsigned long before=oso_cut;
    if (!oso_learn_hub_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport))
        oso_shared_edge(&edge,actor);
#ifndef OSO_DIRECTOR_TEST
    oso_poloc_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
#endif
    if (!before && oso_cut) oso_shared_open(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport);
}

void oso_director_reset(void)
{
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_charge_reset();
#endif
#ifdef OSO_CAMERA_FOLLOW_H
    oso_camera_exit();
#endif
#ifdef OSO_GRAPPLE_PROGRESS_H
    oso_grapple_progress_reset();
#endif
    oso_stage=OSO_ENCOUNTER_IDLE;
    oso_phase_count=0;
    /* Map teardown invalidates actors. Never report a victory from teardown. */
    oso_collect = 0;
    if (oso_cut) oso_scene_finish(oso_cut);
#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_ENCOUNTER_FIXTURE)
    /* The public finish callback only accepts ModePlaying. Release just the
       matching respawn lock on teardown, even on a same-name map reload. */
    if (oso_outer)
        (void)oso_life_finish(&oso_life, (OsoEncounter)oso_kind, oso_outer);
#endif
    oso_cut = oso_cut_group = oso_outer = oso_group = 0;
    memset(&oso_shared,0,sizeof oso_shared);
    oso_cinematic_scene(NULL);
    oso_chair_reset();
#ifndef OSO_DIRECTOR_TEST
    oso_hub_delegate_reset();
    oso_shell_proxy_reset();
    oso_ski_view_reset();
    oso_mine_view_reset();
    oso_razor_view_reset();
    oso_razor_flight_reset();
    oso_bonus_reset();
    oso_shell_exit_reset();
    oso_finish_reset();
    oso_rodeo_reset();
    oso_razor_reset();
    oso_ri_reset();
    oso_temple_fight_reset();
    oso_shell_reset();
    oso_ski_reset();
    oso_ski_loss_reset();
    oso_ski_movie_reset();
    oso_ski_rescue_reset();
    oso_opening_reset();
    oso_tm_reset();
    oso_mine_reset();
    oso_mine_loss_reset();
    oso_mine_movie_reset();
    oso_jail_reset();
    oso_vulca_reset();
    oso_g20_reset();
    oso_learn_movie_reset();
    oso_jano_reset();
    oso_poloc_reset();
    oso_ly_reset();
    oso_glob_reset();
    oso_clark_movie_reset();
    oso_morb_reset();
    oso_direct_reset();
    oso_prelude_reset();
#endif
    oso_guide=NULL;
    oso_guide_waiting=0;
#ifdef OSO_B115_GUEST
    oso_b115=(OsoB115){0};
#endif
    oso_guide_page=0;
#if !defined(OSO_DIRECTOR_TEST) || defined(OSO_GUIDE_FIXTURE)
    oso_reset_guides();
#endif
    oso_movie_actor = oso_entry_actor = oso_credits_caller = 0;
    oso_movie_start=oso_movie_token=0;
    memset(oso_portals,0,sizeof oso_portals);
    memset(oso_hub_markers,0,sizeof oso_hub_markers);
    memset(&oso_learn_hub,0,sizeof oso_learn_hub);
    oso_guardian_controller = NULL;
    oso_guardian_fight_reset();
    memset(&oso_guardian_contact,0,sizeof oso_guardian_contact);
    memset(&oso_guardian_outro,0,sizeof oso_guardian_outro);
    oso_scene_destination = NULL;
    oso_cancel_finale();
#ifdef OSO_LESSON_HOST
    oso_lesson_clear();
#endif
    oso_visit_started = 0;
    oso_kind = 0;
}
#endif
