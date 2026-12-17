#ifndef OSO_LEVEL_H
#define OSO_LEVEL_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Preserve the installed name separately from the engine's load request.
 * The server can provide bytes for map entry and optionally two submap IDs.
 * No wire-provided suffix ever participates in filesystem lookup. */
typedef struct {
    uint32_t first;
    char name[16], request[28];
    unsigned char entry[3];
    int has_entry;
} OsoLevel;

static int oso_level_number(const char **at, unsigned digits, uint32_t limit, uint32_t *value)
{
    const char *p = *at;
    uint32_t v = 0;
    if (*p != ' ' || p[1] < '0' || p[1] > '9') return 0;
    ++p;
    while (*p >= '0' && *p <= '9') {
        unsigned d = (unsigned)(*p++ - '0');
        if (!digits-- || v > (limit - d) / 10u) return 0;
        v = 10u * v + d;
    }
    *value = v;
    *at = p;
    return 1;
}

static int oso_parse_level(const char *s, OsoLevel *out)
{
    OsoLevel next = {0};
    uint32_t value, submap, entry;
    size_t size;
    int i, length;
    if (strncmp(s, "LEVEL", 5)) return 0;
    s += 5;
    if (!oso_level_number(&s, 10, UINT32_MAX, &next.first) || !next.first || *s != ' ') return 0;
    ++s;
    size = strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_");
    if (!size || size >= sizeof next.name) return 0;
    memcpy(next.name, s, size);
    memcpy(next.request, s, size);
    s += size;
    if (*s) {
        for (i = 0; i < 3; ++i) {
            if (!oso_level_number(&s, 3, 255, &value)) return 0;
            next.entry[i] = (unsigned char)value;
        }
        next.has_entry = 1;
    }
    if (*s) {
        if (!oso_level_number(&s, 5, 65535, &submap) ||
            !oso_level_number(&s, 5, 65535, &entry) || *s) return 0;
        length = snprintf(next.request, sizeof next.request, "%s$%u$%u",
                          next.name, (unsigned)submap, (unsigned)entry);
        if (length <= 0 || (size_t)length >= sizeof next.request) return 0;
    }
    *out = next;
    return 1;
}
#endif
