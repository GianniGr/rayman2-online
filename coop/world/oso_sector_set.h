#ifndef OSO_SECTOR_SET_H
#define OSO_SECTOR_SET_H

/* Start each sample empty. Keep the first occurrence of each seat's root. */
typedef struct {
    void *root[4];
    int count;
} OsoSectorSet;

static int oso_sector_set_contains(const OsoSectorSet *set, const void *sector)
{
    int i;
    for (i = 0; i < set->count; ++i)
        if (set->root[i] == sector) return 1;
    return 0;
}

static void oso_sector_add(OsoSectorSet *set, void *sector)
{
    if (!set || !sector || set->count >= 4 || oso_sector_set_contains(set, sector)) return;
    set->root[set->count++] = sector;
}

/* A change of seat order alone leaves the same sectors active. */
static int oso_sector_equal(const OsoSectorSet *a, const OsoSectorSet *b)
{
    int i;
    if (!a || !b || a->count != b->count) return 0;
    for (i = 0; i < a->count; ++i)
        if (!oso_sector_set_contains(b, a->root[i])) return 0;
    return 1;
}

#endif
