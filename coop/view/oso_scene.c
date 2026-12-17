#include "oso_scene.h"
#ifndef OSO_VIEW_TEST
#include "oso_net.h"
#endif
extern void *oso_player_actor(int seat);
static OsoScene current;

void oso_scene_disconnect(void) { current.map_revision = current.update = current.scene = 0; }
unsigned long oso_scene_id(void) { return current.scene; }
unsigned long oso_scene_visit(void) { return current.map_revision; }
/* Unlike the latched ID, this rejects WORLD without its SCENE row. */
int oso_scene_current(unsigned long tick) { return tick && current.update==tick; }
/* Server-only callbacks for the native outer cinematic controller.
 * The controller supplies a unique token for the whole scene. */
int oso_scene_begin(unsigned long token)
{
    if (oso_seat() || !token || (current.scene && current.scene != token)) return 0;
    current.scene = token;
    return 1;
}
int oso_scene_finish(unsigned long token)
{
    if (oso_seat() || !token || current.scene != token) return 0;
    current.scene = 0;
    return 1;
}
int oso_scene_active(void) { return current.scene != 0; }
int oso_scene_enter_map(unsigned long revision)
{
    return oso_scene_load(&current, revision);
}
int oso_scene_snapshot(unsigned long revision, unsigned long tick, unsigned long id)
{
    return oso_scene_accept(&current, revision, tick, id);
}
int oso_scene_hide_actor(void *actor)
{
    int i, local = oso_seat();
    if (!actor) return 0;
    if (!oso_show_extra(&current, 1)) {
        /* The native scene owns its original hero even during spectating. */
        if (!local) local = 1;
        if (actor == oso_player_actor(local)) return 0;
        for (i = 1; i <= 4; ++i)
            if (i != local && actor == oso_player_actor(i)) return 1;
    } else if (local >= 1 && local <= 4) {
        /* Never suppress unrelated NPCs or the offline game's cast. */
        unsigned dead = (unsigned)oso_dead() & 15u;
        if (!dead) return 0;
        if (actor == oso_player_actor(local)) return !!(dead & (1u << (local - 1)));
        for (i = 1; i <= 4; ++i)
            if ((dead & (1u << (i - 1))) && actor == oso_player_actor(i)) return 1;
    }
    return 0;
}
