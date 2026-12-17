/* cc -std=c99 -Wall -Wextra -Werror test_pickup_four.c -o test_pickup_four */
#include <assert.h>
#include <math.h>
#include "oso_pickup_policy.h"

int main(void)
{
    unsigned mask;
    const double ties[4] = {1, 1, 1, 1};
    const double near_four[4] = {4, 3, 2, 1};
    const double sparse[4] = {8, -1, 3, -1};
    const double bad[4] = {NAN, INFINITY, -1, 1.0e15};
    for (mask = 0; mask < 16; ++mask) {
        int first = 0, last = 0, i;
        for (i = 1; i <= 4; ++i) {
            if (!(mask & (1u << (i - 1)))) continue;
            if (!first) first = i;
            last = i;
        }
        assert(oso_pickup_choice4(mask, ties) == first);
        assert(oso_pickup_choice4(mask, near_four) == last);
        assert(oso_pickup_choice4(mask, bad) == 0);
        assert(oso_pickup_choice(mask, 4, 3) ==
               ((mask & 2u) ? 2 : (mask & 1u) ? 1 : 0));
    }
    assert(oso_pickup_choice4(15u, sparse) == 3);
    assert(oso_pickup_choice4(15u & ~4u, sparse) == 1);
    assert(oso_pickup_choice4(10u, sparse) == 0);
    assert(oso_pickup_choice4(9u, near_four) == 4);
    assert(oso_pickup_choice(3u, 5, 5) == 1);
    return 0;
}
