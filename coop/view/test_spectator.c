#include <assert.h>
#include "oso_spectator.h"

int main(void)
{
    OsoSpectator c = {0};
    int a[4];
    void *actors[4] = {a, a+1, a+2, a+3};
    unsigned seat, mask, dead, ready, bit, valid;
    oso_camera_step(&c, 3, 15, 5, 15, 0, 0); /* 1 and 3 dead */
    assert(c.target == 2 && oso_camera_subject(&c, actors) == a+1);
    oso_camera_step(&c, 3, 15, 4, 15, 0, 0); /* 1 returns */
    assert(c.target == 2);                   /* keep watching 2 */
    oso_camera_step(&c, 3, 15, 6, 15, 0, 0); /* 2 dies */
    assert(c.target == 1);
    oso_camera_step(&c, 3, 14, 6, 15, 0, 0); /* 1 drops */
    assert(c.target == 4 && !oso_camera_input(&c, 63));
    oso_camera_step(&c, 3, 15, 6, 0, 1, 0);
    assert(c.mode == OSO_CAM_SCENE && !oso_camera_subject(&c, actors));
    oso_camera_step(&c, 3, 15, 6, 15, 0, 0);
    assert(c.target == 4);
    oso_camera_step(&c, 3, 15, 15, 15, 1, 1);
    assert(c.mode == OSO_CAM_SCENE && !c.target && !c.follow);
    oso_camera_step(&c, 3, 15, 15, 15, 0, 1);
    assert(c.mode == OSO_CAM_WIPE && !c.target && !oso_camera_input(&c, 63));
    oso_camera_step(&c, 3, 15, 0, 15, 0, 0);
    assert(oso_camera_subject(&c, actors) == a+2 && oso_camera_input(&c, 63) == 63);
    oso_camera_step(&c, 3, 11, 0, 15, 0, 0);
    assert(!c.target && !oso_camera_input(&c, 63));
    oso_camera_step(&c, 0, 15, 0, 15, 0, 0);
    assert(!c.target && !c.follow);
    oso_camera_step(&c, 5, 15, 0, 15, 0, 0);
    assert(!c.target);
    oso_camera_step(&c, 1, 31, 0, 15, 0, 0);
    assert(!c.target);

    for (seat = 1; seat <= 4; ++seat)
    for (mask = 0; mask < 16; ++mask)
    for (dead = 0; dead < 16; ++dead)
    for (ready = 0; ready < 16; ++ready) {
        bit = 1u << (seat - 1);
        valid = mask & ready & ~dead;
        oso_camera_step(&c, seat, mask, dead, ready, 0, 0);
        if (!(mask & bit) || !valid || (!(dead & bit) && !(ready & bit))) {
            assert(c.mode == OSO_CAM_WAIT && !c.target);
        } else if (dead & bit) {
            assert(c.mode == OSO_CAM_FOLLOW && c.target >= 1 && c.target <= 4);
            assert(valid & (1u << (c.target - 1)));
        } else {
            assert(c.mode == OSO_CAM_LOCAL && c.target == seat);
        }
        assert(oso_camera_input(&c, 63) == ((valid & bit) ? 63u : 0u));
    }
    return 0;
}
