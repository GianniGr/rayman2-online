#include "oso_respawn.h"
#include <stdio.h>
#define CHECK(x) do { ++tests; if (!(x)) { fprintf(stderr, "Failed line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(void)
{
    int tests = 0;
    OsoLife s = {0};
    OsoLifeFrame f = {OSO_BOTH, 0, OSO_BOTH, OSO_BOTH, 1};
    OsoCheckpoint cp = {7, OSO_CP_ALL};
    OsoDecision d, old;
    int i;
    CHECK(oso_life_step(&s, f, cp).action == OSO_CONTINUE);
    f.deaths = OSO_SEAT2;
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE && s.remaining == 600);
    for (i = 1; i < 600; ++i)
        CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE && s.remaining == 600u - i);
    d = oso_life_step(&s, f, cp);
    CHECK(d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR && d.follow == 1 && d.dead == 2);
    f.deaths = 0;
    CHECK(oso_life_step(&s, f, cp).action == OSO_WAIT_FOR_COMMIT);
    CHECK(oso_life_commit(&s, d, 0, OSO_FREE_PLAY, 0) && s.dead == 2);
    old = d;
    d = oso_life_step(&s, f, cp);
    CHECK(!oso_life_commit(&s, old, 1, OSO_FREE_PLAY, 0));
    CHECK(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0) && !s.dead);
    CHECK(!oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));
    f.present = OSO_SEAT1;
    f.deaths = OSO_SEAT2;
    CHECK(oso_life_step(&s, f, cp).action == OSO_WAIT_FOR_ROSTER && !s.dead);
    f.present = OSO_BOTH;
    f.deaths = OSO_SEAT1;
    f.grounded = OSO_SEAT1;
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.deaths = 0;
    for (i = 0; i < 600; ++i) CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.grounded = OSO_BOTH;
    f.safe_neighbor = OSO_SEAT1;
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.safe_neighbor = OSO_BOTH;
    f.gates_known = 0;
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.gates_known = 1;
    CHECK(oso_life_begin(&s, OSO_SCRIPTED_PART, 41));
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    CHECK(!oso_life_finish(&s, OSO_SCRIPTED_PART, 42));
    CHECK(oso_life_finish(&s, OSO_SCRIPTED_PART, 41));
    d = oso_life_step(&s, f, cp);
    CHECK(d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR && d.follow == OSO_SEAT2);
    CHECK(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));
    CHECK(oso_life_begin(&s, OSO_BOSS_FIGHT, 101));
    f.deaths = OSO_SEAT1;
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.deaths = 0;
    CHECK(!oso_life_begin(&s, OSO_SCRIPTED_PART, 102));
    CHECK(!oso_life_finish(&s, OSO_SCRIPTED_PART, 101));
    CHECK(!oso_life_finish(&s, OSO_BOSS_FIGHT, 102));
    for (i = 0; i < 3000; ++i)
        CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    CHECK(oso_life_finish(&s, OSO_BOSS_FIGHT, 101));
    d = oso_life_step(&s, f, cp);
    CHECK(d.action == OSO_RESPAWN_NEXT_TO_SURVIVOR);
    CHECK(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0));
    CHECK(oso_life_begin(&s, OSO_BOSS_FIGHT, 103));
    f.deaths = OSO_SEAT2;
    CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    for (i = 0; i < 599; ++i) CHECK(oso_life_step(&s, f, cp).action == OSO_SPECTATE);
    f.deaths = OSO_SEAT1;
    cp.parts = OSO_CP_ALL & ~OSO_CP_COLLECTIBLES;
    CHECK(oso_life_step(&s, f, cp).action == OSO_WAIT_FOR_CHECKPOINT);
    f.deaths = 0;
    cp.parts = OSO_CP_ALL;
    cp.id = 8;
    CHECK(oso_life_step(&s, f, cp).action == OSO_WAIT_FOR_CHECKPOINT);
    cp.id = 7;
    d = oso_life_step(&s, f, cp);
    CHECK(d.action == OSO_RESTORE_CHECKPOINT && d.checkpoint == 7 && d.dead == OSO_BOTH);
    CHECK(oso_life_commit(&s, d, 0, OSO_FREE_PLAY, 0) && s.dead == OSO_BOTH);
    d = oso_life_step(&s, f, cp);
    CHECK(!oso_life_commit(&s, d, 1, OSO_BOSS_FIGHT, 0));
    CHECK(oso_life_commit(&s, d, 1, OSO_FREE_PLAY, 0) && !s.dead && !s.token);
    f.deaths = OSO_BOTH;
    d = oso_life_step(&s, f, cp);
    CHECK(d.action == OSO_RESTORE_CHECKPOINT && d.checkpoint == 7);
    CHECK(oso_life_commit(&s, d, 1, OSO_BOSS_FIGHT, 91) && s.token == 91);
    printf("Respawn decision policy passed %d checks (3000 consecutive locked ticks).\n", tests);
    return 0;
}
