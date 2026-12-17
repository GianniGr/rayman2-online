#include <assert.h>
#include "../world/oso_respawn.h"

int main(void)
{
    OsoLife s = {0};
    OsoLifeFrame f = {15, 4, 15, 8, 1};
    OsoCheckpoint cp = {17, OSO_CP_ALL};
    OsoDecision d;
    int i;
    s.roster = 15;
    assert(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.deaths = 0;
    for (i = 0; i < 99; ++i) oso_life_step(&s, f, cp);
    f.deaths = 1;
    oso_life_step(&s, f, cp);
    assert(s.dead == 5 && s.ticks[0] == 600 && s.ticks[2] == 500);
    f.deaths = 0;
    for (i = 0; i < 500; ++i) d = oso_life_step(&s, f, cp);
    assert(d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead == 4 && d.follow == 8);
    assert(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));
    assert(s.dead == 1 && s.remaining == 100);
    assert(oso_life_begin(&s, OSO_BOSS_FIGHT, 55));
    f.deaths = 6;
    oso_life_step(&s, f, cp);
    f.deaths = 0;
    for (i = 0; i < 601; ++i)
        assert(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    assert(!oso_life_finish(&s, OSO_BOSS_FIGHT, 56));
    f.deaths = 8;
    cp.parts = 0;
    assert(oso_life_step(&s, f, cp).action == OSO_WAIT_FOR_CHECKPOINT);
    cp.parts = OSO_CP_ALL;
    cp.id = 18;
    assert(oso_life_step(&s, f, cp).action == OSO_WAIT_FOR_CHECKPOINT);
    cp.id = 17;
    d = oso_life_step(&s, f, cp);
    assert(d.action == OSO_RESTORE_CHECKPOINT && d.dead == 15);
    assert(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));
    assert(!s.dead && !s.token);
    s.roster = f.present = 10;
    f.deaths = 2;
    assert(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    s.roster = f.present = 8;
    f.deaths = 0;
    assert(oso_life_step(&s, f, cp).action == OSO_CONTINUE && !s.dead);
    return 0;
}
