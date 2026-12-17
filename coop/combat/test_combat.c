#include <stdio.h>
#include "combat_policy.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %d\n", __LINE__); return 1; } ++checks; } while (0)
int main(void)
{
    OsoCombatVictim a = {0}, b = {0};
    OsoCombatEvent e = {0};
    int checks = 0;
    CHECK(!oso_combat_observe(&a, 6, 0, 0, &e));
    CHECK(!oso_combat_observe(&b, 0, 0, 0, &e));
    CHECK(a.life == 1 && !b.life);
    CHECK(oso_combat_observe(&a, 3, OSO_CAUSE_UNKNOWN, 2, &e));
    CHECK(e.damage == 3 && !e.defeated && !e.owner);
    CHECK(!oso_combat_observe(&a, 3, 0, 0, &e));
    CHECK(!oso_combat_observe(&a, 5, 0, 0, &e));
    CHECK(!oso_combat_observe(&a, 256, 0, 0, &e));
    CHECK(oso_combat_observe(&a, 4, OSO_CAUSE_DIRECT, 1, &e));
    CHECK(e.before == 5 && e.after == 4 && e.owner == 1);
    CHECK(oso_combat_observe(&a, 0, OSO_CAUSE_GENERATOR, 2, &e));
    CHECK(e.defeated && e.owner == 2 && e.damage == 4 && e.life == 1);
    CHECK(!oso_combat_observe(&a, 0, 0, 0, &e));
    CHECK(!oso_combat_observe(&a, 5, 0, 0, &e));
    CHECK(oso_combat_observe(&a, 0, 0, 0, &e));
    CHECK(e.life == 2 && e.damage == 5 && e.defeated && !e.owner);
    CHECK(!oso_combat_observe(&b, 3, 0, 0, &e));
    CHECK(oso_combat_observe(&b, 0, OSO_CAUSE_DIRECT, 3, &e));
    CHECK(e.life == 1 && e.damage == 3 && e.defeated && e.owner == 3);
    CHECK(oso_combat_owner(OSO_CAUSE_GENERATOR, 4) == 4);
    CHECK(!oso_combat_owner(OSO_CAUSE_DIRECT, 5));
    CHECK(!oso_combat_owner(99, 2));
    printf("%d combat checks passed\n", checks);
    return 0;
}
