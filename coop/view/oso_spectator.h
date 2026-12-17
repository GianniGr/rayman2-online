#ifndef OSO_SPECTATOR_H
#define OSO_SPECTATOR_H

enum OsoCameraMode {
    OSO_CAM_WAIT, OSO_CAM_LOCAL, OSO_CAM_FOLLOW,
    OSO_CAM_SCENE, OSO_CAM_WIPE
};

typedef struct {
    unsigned follow; /* Remember a seat only. Never retain an actor pointer. */
    unsigned target; /* Zero releases the co-op camera override. */
    enum OsoCameraMode mode;
} OsoSpectator;

/* connected and dead are host masks. placed is rebuilt every frame.
 * Pass local=0 during a lost lease or while awaiting a full snapshot. */
static void oso_camera_step(OsoSpectator *c, unsigned local,
                            unsigned connected, unsigned dead, unsigned placed,
                            int cinematic, int wipe)
{
    unsigned self, eligible, s;
    c->target = 0;
    c->mode = OSO_CAM_WAIT;
    if (local < 1 || local > 4 || ((connected | dead | placed) & ~15u)) {
        c->follow = 0;
        return;
    }
    self = 1u << (local - 1);
    if (!(connected & self)) {
        c->follow = 0;
        return;
    }
    if (wipe || !(dead & self) || c->follow > 4 ||
        (c->follow && !(connected & ~dead & (1u << (c->follow - 1))))) c->follow = 0;
    if (cinematic) {
        c->mode = OSO_CAM_SCENE;
        return;
    }
    if (wipe) {
        c->mode = OSO_CAM_WIPE;
        return;
    }
    eligible = connected & ~dead & placed;
    if (!(dead & self)) {
        if (eligible & self) {
            c->mode = OSO_CAM_LOCAL;
            c->target = local;
        }
        return;
    }
    s = c->follow;
    if (s < 1 || s > 4 || !(eligible & (1u << (s - 1)))) {
        for (s = 1; s <= 4; ++s)
            if (eligible & (1u << (s - 1))) break;
    }
    c->follow = s <= 4 ? s : 0;
    c->target = c->follow;
    if (c->target) c->mode = OSO_CAM_FOLLOW;
}

static unsigned oso_camera_input(const OsoSpectator *c, unsigned keys)
{
    return c->mode == OSO_CAM_LOCAL ? keys : 0;
}

/* Return a per-frame camera subject, or NULL to omit a co-op subject.
 * actors[0..3] are current, validated handles in host seat order. */
static void *oso_camera_subject(const OsoSpectator *c, void *const actors[4])
{
    return actors && c->target >= 1 && c->target <= 4
        ? actors[c->target - 1] : 0;
}
#endif
