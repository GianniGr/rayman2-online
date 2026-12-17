#include "oso_extra.h"
#include <assert.h>

int main(void)
{
    OsoExtra live = {0}, next = {0};
    assert(oso_extra_read(&next,"EXTRA 5 12 1 2 3 12 30 -1 -2 -3 0 42",4));
    assert(!live.mask);
    assert(!oso_extra_read(&next,"EXTRA 6 12 1 2 3 32 30 -1 -2 -3 0 42",4));
    assert(!oso_extra_read(&next,"EXTRA 6 4 1 2 3 1 30 -1 -2 -3 0 42",4));
    assert(!oso_extra_read(&next,"EXTRA 6 3 1 2 3 1 30 -1 -2 -3 0 42",4));
    assert(!oso_extra_read(&next,"EXTRA 6 4 1e30 2 3 1 30 0 0 0 0 0",4));
    assert(!oso_extra_read(&next,"EXTRA 6 4 1 2 3 1 30 0 0 0 0 0 trailing",4));
    assert(oso_extra_read(&next,"EXTRA 4 0 0 0 0 0 0 0 0 0 0 0",4));
    oso_extra_commit(&live,&next,5,15);
    assert(live.mask==12 && live.hp[0]==12 && live.maximum[1]==42 && live.point[1][2]==-3);
    oso_extra_commit(&live,&next,5,11);
    assert(live.mask==8);
    oso_extra_commit(&live,&next,6,15);
    assert(!live.mask);
    return 0;
}
