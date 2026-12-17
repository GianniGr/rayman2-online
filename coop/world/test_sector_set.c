#include <assert.h>
#include <stdio.h>
#include "oso_sector_set.h"

int main(void)
{
    int sector[5];
    OsoSectorSet empty = {{0}, 0};
    OsoSectorSet previous = {{0}, 0};
    OsoSectorSet current = {{0}, 0};
    int i;

    oso_sector_add(&current, NULL);
    assert(oso_sector_equal(&empty, &current));
    oso_sector_add(&current, &sector[0]);
    oso_sector_add(&current, &sector[0]);
    assert(current.count == 1 && current.root[0] == &sector[0]);
    assert(!oso_sector_equal(&empty, &current));

    previous = current;
    oso_sector_add(&current, &sector[1]);
    assert(!oso_sector_equal(&previous, &current));
    previous = current;
    current = empty;
    oso_sector_add(&current, &sector[1]);
    oso_sector_add(&current, NULL);
    oso_sector_add(&current, &sector[0]);
    oso_sector_add(&current, &sector[1]);
    assert(oso_sector_equal(&previous, &current));
    assert(current.root[0] == &sector[1] && current.root[1] == &sector[0]);

    /* A remote move changes membership even when the count stays fixed. */
    current = empty;
    oso_sector_add(&current, &sector[0]);
    oso_sector_add(&current, &sector[2]);
    assert(!oso_sector_equal(&previous, &current));
    assert(!oso_sector_equal(&current, &previous));
    previous = current;
    current = empty;
    oso_sector_add(&current, &sector[2]);
    assert(!oso_sector_equal(&previous, &current));

    previous = empty;
    current = empty;
    for (i = 0; i < 4; ++i) {
        oso_sector_add(&previous, &sector[i]);
        oso_sector_add(&current, &sector[3-i]);
    }
    oso_sector_add(&current, &sector[4]);
    oso_sector_add(&current, &sector[1]);
    assert(current.count == 4 && oso_sector_equal(&previous, &current));
    for (i = 0; i < 4; ++i) assert(current.root[i] == &sector[3-i]);
    puts("Sector set membership and order checks passed");
    return 0;
}
