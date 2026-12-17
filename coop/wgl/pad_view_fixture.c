/* Keep the engine stand-ins in their own translation unit. Use the actual
 * guest's acquired keyboard sampler and its movie edge detector. */
#define main view_fixture_main
#include "../view/test_view.c"
#undef main

unsigned pad_guest_sample(const unsigned char *buf,int movie,int *count)
{
    static unsigned clock;
    unsigned mask;
    int acquired;
    if (!clock) {
        local=2;
        assert(oso_scene_enter_map(1));
    }
    assert(oso_scene_snapshot(1,++clock,movie ? 1 : 0));
    keyboard.wCurrentTab^=1;
    memcpy(keyboard.a_ucTabKey[keyboard.wCurrentTab],buf,256);
    mask=oso_view_keys(&acquired);
    assert(acquired);
    *count=votes;
    return mask;
}
