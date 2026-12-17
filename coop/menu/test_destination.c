#include <assert.h>
#include "oso_destination.h"
int main(void)
{
    int retries = 3;
    assert(!oso_retry_destination(0,1,&retries) && retries==3);
    assert(oso_retry_destination(1,1,&retries) && retries==2);
    assert(!oso_retry_destination(1,0,&retries) && retries==0);
    assert(!oso_retry_destination(1,1,&retries));
    retries = 1;
    assert(oso_retry_destination(1,1,&retries));
    assert(!oso_retry_destination(1,1,&retries));
    assert(oso_destination_valid("Water_10","Water_10",30));
    assert(oso_destination_valid("Water_10","Water_10$0$0",30));
    assert(oso_destination_valid("abcdefghij12345","abcdefghij12345$65535$65535",28));
    assert(!oso_destination_valid("abcdefghij12345","abcdefghij12345$65535$65535",27));
    assert(!oso_destination_valid("Water_10","Water_10$1$65536",30));
    assert(!oso_destination_valid("Water_10","Water_10$-1$0",30));
    assert(!oso_destination_valid("Water_10","Water_10$0$",30));
    assert(!oso_destination_valid("Water_10","Water_10$0",30));
    assert(!oso_destination_valid("Water_10","Water_10$1$0$3",30));
    assert(!oso_destination_valid("Water_10","Water_10$1$0/path",30));
    assert(!oso_destination_valid("Water_10","Water_100$1$0",30));
    assert(!oso_destination_valid("Water_10","Morb_00$1$0",30));
    assert(!oso_destination_valid("../Morb_00","../Morb_00",30));
    return 0;
}
