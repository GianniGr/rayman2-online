#include "oso_level.h"
#include <assert.h>

int main(void)
{
    OsoLevel level;
    const char *bad[] = {
        "LEVEL 0 A", "LEVEL 4294967296 A", "LEVEL 1 ../A", "LEVEL 1 A$1$2",
        "LEVEL 1 A 1", "LEVEL 1 A 1 2", "LEVEL 1 A 0 0 256",
        "LEVEL 1 A 0 0 0 5", "LEVEL 1 A 0 0 0 65536 0", "LEVEL 1 A 0 0 0 0 65536",
        "LEVEL 1 A 0 0 0 -0 1", "LEVEL 1 A 0 0 0 1 +2", "LEVEL 1 A 0 0 0 1 2 3",
        "LEVEL 1 A 0 0 0 1 000000", "LEVEL 1 A 0 0 0 0 0x", "LEVEL 1 AAAAAAAAAAAAAAAA"
    };
    size_t i;
    assert(oso_parse_level("LEVEL 4294967295 ABCDEFGHIJKLMNO 255 0 128 65535 65535", &level));
    assert(level.first == UINT32_MAX && level.has_entry && level.entry[0] == 255 && level.entry[2] == 128);
    assert(!strcmp(level.name, "ABCDEFGHIJKLMNO") && !strcmp(level.request, "ABCDEFGHIJKLMNO$65535$65535"));
    for (i=0; i<sizeof bad/sizeof bad[0]; ++i) assert(!oso_parse_level(bad[i], &level));
    assert(!strcmp(level.request, "ABCDEFGHIJKLMNO$65535$65535"));
    assert(oso_parse_level("LEVEL 1 A 0 0 0 0 0", &level) && !strcmp(level.request, "A$0$0"));
    assert(oso_parse_level("LEVEL 1 B 1 2 3", &level) && !strcmp(level.request, "B") && level.has_entry);
    assert(oso_parse_level("LEVEL 1 C", &level) && !strcmp(level.request, "C") && !level.has_entry);
    return 0;
}
