/* GameEng.c integration (no second poll or WORLD decode):
 * - Include in oso_entities.h immediately before oso_apply_world. After its
 *   successful decode, keep this on the stack, only for this application:
 *     OsoBonusView bonus=oso_bonus_view_begin(line,tick,hp[0],entries,n,partial);
 *   Start the hero HP loop at bonus.first_hp instead of 1. After the world
 *   entity loop, before the camera, call oso_bonus_view_apply(&bonus).
 * - Use oso_bonus_view_guest() for the existing Bonux early return in
 *   oso_view_apply, including the step that queues the native swap. Keep
 *   direct oso_send, preview cancellation, empty view slots, WORLD and
 *   credit sync. Never fall through to seat placement on a rejected pair.
 */
#ifndef OSO_BONUS_VIEW_H
#define OSO_BONUS_VIEW_H
#include <stdint.h>
#include <string.h>

extern int oso_bonus_shared_runner(void);
extern void *oso_bonus_template(void *main);
static int oso_view_place(HIE_tdstSuperObject *actor,const float xyz[3]);

typedef struct {
    int first_hp,seat;
    unsigned long tick,epoch;
    uint64_t lease;
    HIE_tdstSuperObject *world,*runner;
    float xyz[3];
} OsoBonusView;

/* The host may already be racing when a joining guest is still on the
 * parked adult. The local main pointer alone cannot identify STATE[0]. */
static int oso_bonus_view_guest(void)
{
    int seat=oso_seat();
    return seat>=1 && seat<=4 && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           !_stricmp(g_stEngineStructure.szLevelName,"Bonux") &&
           oso_level() && !_stricmp(oso_level(),"Bonux");
}

/* The serializer excludes MainActor. In the verified PC race the adult
 * frame contains 13,bebe_globox,MIC_Bebe_Bonux. After the swap 13 is absent,
 * the first WORLD HP is 3, and these two fixed Bonux actors remain present.
 * Absence in a truncated frame, HP alone or another baby is not evidence.
 * The controller (12) is not normally serialized. */
static int oso_bonus_view_world(long primary_hp,const OsoEntity *entries,long n,long partial)
{
    unsigned seen=0;
    if (partial || primary_hp!=3 || !entries || n<2 || n>OSO_ENTITY_CAP) return 0;
    for (long i=0;i<n;i++) {
        const OsoEntity *e=entries+i;
        if (e->id==13) return 0;
        if (e->id!=15 && e->id!=21) continue;
        if ((e->flags&(GAM_C_Always|GAM_C_DesactivateAtAll|GAM_C_Active))!=GAM_C_Active)
            return 0;
        if (e->id==15 && !strcmp(e->family,"Pirate_lunette") &&
            !strcmp(e->model,"MIC_LunetteBonu")) seen|=1;
        if (e->id==21 && !strcmp(e->family,"ludiv") &&
            !strcmp(e->model,"MIC_LudiBonux")) seen|=2;
    }
    return seen==3;
}

static OsoBonusView oso_bonus_view_begin(const char *line,unsigned long tick,long primary_hp,
                                         const OsoEntity *entries,long n,long partial)
{
    OsoBonusView v={0};
    float state[2][3];
    v.first_hp=1;
    if (!oso_bonus_view_guest()) return v;
    /* WORLD/ MAXHP slot zero follows the native main, not the adult seat.
     * Quarantine both the MAXHP update and the legacy fallback even if
     * verification fails or the local engine hasn't committed the swap. */
    v.first_hp=2;
    if (!line || line!=oso_world_line() || !tick || tick!=oso_snapshot_tick() ||
        !oso_bonus_shared_runner() || g_stEngineStructure.g_hNextMainActor ||
        !oso_bonus_view_world(primary_hp,entries,n,partial)) return v;
    v.seat=oso_seat();
    v.tick=tick;
    v.epoch=oso_snapshot_epoch();
    v.lease=oso_actor_generation(v.seat);
    v.world=gp_stDynamicWorld;
    /* Unlike oso_position(1), the raw paired STATE remains available with
     * P1 vacant. Neither the second triple nor EXTRA describes the runner. */
    if (!v.epoch || !v.lease || oso_client_snapshot(state)!=v.seat) return v;
    for (int i=0;i<3;i++)
        if (!(state[0][i]>=-100000.f && state[0][i]<=100000.f)) return v;
    memcpy(v.xyz,state[0],sizeof v.xyz);
    v.runner=g_stEngineStructure.g_hMainActor;
    return v;
}

static int oso_bonus_view_apply(const OsoBonusView *v)
{
    HIE_tdstSuperObject *runner;
    MS_tdxHandleToStandardGame st;
    if (!v || !(runner=v->runner) || !oso_bonus_view_guest() ||
        v->world!=gp_stDynamicWorld || v->epoch!=oso_snapshot_epoch() ||
        v->tick!=oso_snapshot_tick() || v->seat!=oso_seat() ||
        !(oso_roster()&(1u<<(v->seat-1))) || v->lease!=oso_actor_generation(v->seat) ||
        oso_party_paused() || oso_reconnecting() || oso_team_wipe() ||
        oso_scene_active() || oso_encounter_held() || g_stEngineStructure.g_hNextMainActor ||
        runner!=g_stEngineStructure.g_hMainActor || !oso_bonus_shared_runner() ||
        oso_bonus_template(runner)!=oso_player_actor(v->seat) ||
        runner->hFatherDyn!=gp_stDynamicWorld || !(st=oso_std(runner)) ||
        !(st->ucMiscFlags&GAM_C_Active)) return 0;
    for (int i=1;i<=4;i++) if (runner==oso_player_actor(i)) return 0;
    /* The normal native placement updates the mechanic history, relative
     * matrix, children and sector. Reapply on repeated guest simulation
     * steps; the native solo AI can move even without a new host tick.
     * KEYS yaw/clip belong to the adults. Never copy those or change AI. */
    return oso_view_place(runner,v->xyz);
}
#endif
