/* cc -std=c99 -O2 life/test_encounters.c -o encounter_test && ./encounter_test */
#include <assert.h>
#include "../world/oso_respawn.h"

static OsoLifeFrame frame(unsigned deaths)
{
    OsoLifeFrame f = {0};
    f.present = f.grounded = f.safe_neighbor = OSO_BOTH;
    f.gates_known = 1;
    f.deaths = deaths;
    return f;
}

int main(void)
{
    OsoLife s = {0};
    OsoCheckpoint none = {0}, full = {7, OSO_CP_ALL};
    OsoDecision d;
    unsigned i;

    /* Enter an actual simulation pause midway through a timer. */
    d = oso_life_step(&s, frame(OSO_SEAT2), none);
    assert(d.action == OSO_SPECTATE && d.follow == OSO_SEAT1);
    for (i = 0; i < 120; ++i) oso_life_step(&s, frame(0), none);
    assert(s.remaining == 480);
    s.clock_paused = 1;
    for (i = 0; i < 720; ++i) {
        d = oso_life_step(&s, frame(0), none);
        assert(d.action == OSO_SPECTATE && s.remaining == 480);
    }
    s.clock_paused = 0;
    for (i = 0; i < 479; ++i) oso_life_step(&s, frame(0), none);
    assert(s.remaining == 1);
    d = oso_life_step(&s, frame(0), none);
    assert(d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR);
    assert(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));

    /* An intermission and a stale phase-end cannot release the boss lock. */
    assert(oso_life_begin(&s, OSO_BOSS_FIGHT, 17));
    assert(!oso_life_begin(&s, OSO_SCRIPTED_PART, 18));
    assert(oso_life_begin(&s, OSO_BOSS_FIGHT, 17));
    oso_life_step(&s, frame(OSO_SEAT1), none);
    for (i = 0; i < OSO_RESPAWN_TICKS; ++i) d = oso_life_step(&s, frame(0), none);
    assert(!s.remaining && d.action == OSO_SPECTATE);
    s.clock_paused = 1;
    assert(!oso_life_finish(&s, OSO_BOSS_FIGHT, 16));
    assert(!oso_life_finish(&s, OSO_SCRIPTED_PART, 17));
    assert(oso_life_finish(&s, OSO_BOSS_FIGHT, 17));
    d = oso_life_step(&s, frame(0), none);
    assert(d.action == OSO_SPECTATE);
    s.clock_paused = 0;
    d = oso_life_step(&s, frame(0), none);
    assert(d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR);
    assert(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));

    /* A second death still triggers recovery inside a paused script. */
    assert(oso_life_begin(&s, OSO_SCRIPTED_PART, 99));
    s.clock_paused = 1;
    oso_life_step(&s, frame(OSO_SEAT1), none);
    d = oso_life_step(&s, frame(OSO_SEAT2), none);
    assert(d.action == OSO_WAIT_FOR_CHECKPOINT && !s.remaining && s.dead == OSO_BOTH);
    d = oso_life_step(&s, frame(0), full);
    assert(d.action == OSO_RESTORE_CHECKPOINT && d.checkpoint == 7);
    assert(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));
    assert(!s.dead && !s.token);
    return 0;
}
