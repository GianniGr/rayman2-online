#ifndef OSO_STAGE_TOTALS_H
#define OSO_STAGE_TOTALS_H
#include <stddef.h>
#include <stdint.h>

/* PC Mapmonde YAM_Pastille DSG3..6, matched to each section's W43 rule.
 * First keys are one-based in World[42]. Counts cover the entire stage.
 * Known maps without collectible ranges have zero totals; unknowns return NULL.
 * Verify offline with world/test_stage_totals.py. */
typedef struct {
    unsigned short yellow_first, yellow_total, cage_first, cage_total;
    const char *sections[6]; /* at most five names followed by NULL */
} OsoStageTotals;

static const OsoStageTotals oso_stage_table[] = {
    {1396, 5, 840, 2, {"Jail_20", "Learn_10"}},
    {1, 50, 842, 7, {"Learn_30", "Learn_31", "Bast_20", "Bast_22", "Learn_60"}},
    {51, 50, 849, 5, {"Ski_10", "Ski_60"}},
    {751, 50, 0, 0, {"Vulca_10", "Vulca_20"}},
    {101, 50, 854, 7, {"Chase_10", "Chase_22"}},
    {1201, 50, 0, 0, {"Ly_10"}},
    {151, 50, 861, 2, {"Water_10", "Water_20"}},
    {201, 50, 863, 8, {"Rodeo_10", "Rodeo_40", "Rodeo_60"}},
    {251, 50, 871, 4, {"GLob_30", "GLob_10", "GLob_20"}},
    {301, 50, 875, 4, {"Whale_00", "Whale_05", "Whale_10"}},
    {351, 50, 879, 8, {"Plum_00", "Plum_10", "Plum_20"}},
    {401, 50, 887, 5, {"Bast_09", "Bast_10", "Cask_10", "Cask_30"}},
    {451, 50, 892, 6, {"Nave_10", "Nave_15", "Nave_20"}},
    {501, 50, 898, 2, {"Seat_10", "Seat_11"}},
    {551, 50, 900, 7, {"Earth_10", "Earth_20", "Earth_30"}},
    {1251, 50, 0, 0, {"Ly_20"}},
    {601, 50, 907, 4, {"Helic_10", "Helic_20", "Helic_30"}},
    {651, 50, 911, 6, {"Morb_00", "Morb_10", "Morb_20"}},
    {701, 50, 917, 3, {"Learn_40", "Ile_10", "Mine_10"}},
    {1301, 94, 0, 0, {"Boat01", "Boat02", "Astro_00", "Astro_10"}},
    {0, 0, 0, 0, {"Rhop_10"}},
    {0, 0, 0, 0, {"Ball", "Batam_10", "Batam_20", "Bonux", "End_10"}},
    {0, 0, 0, 0, {"Jail_10", "Mapmonde", "Menu", "Nego_10", "Raycap"}},
    {0, 0, 0, 0, {"Poloc_10", "Poloc_20", "Poloc_30", "Poloc_40", "Staff_10"}},
};

static inline const OsoStageTotals *oso_stage_totals(const char *level)
{
    size_t i, j;
    if (!level || !*level) return NULL;
    for (i = 0; i < sizeof oso_stage_table / sizeof *oso_stage_table; ++i) {
        const OsoStageTotals *stage = &oso_stage_table[i];
        for (j = 0; stage->sections[j]; ++j) {
            const char *a = level, *b = stage->sections[j];
            while (*a && *b) {
                unsigned x = (unsigned char)*a, y = (unsigned char)*b;
                if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
                if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
                if (x != y) break;
                ++a;
                ++b;
            }
            if (!*a && !*b) return stage;
        }
    }
    return NULL;
}

/* Pass the 45 validated uint32_t data words after the W42 array header.
 * Read-only ownership, including previous sections; never creates a receipt. */
static inline unsigned oso_stage_owned(const uint32_t *cells, unsigned first, unsigned total)
{
    unsigned i, owned = 0;
    if (!cells || !first || first > 1440u || total > 1441u - first) return 0;
    for (i = first - 1; i < first - 1 + total; ++i)
        owned += (cells[i >> 5] >> (i & 31u)) & 1u;
    return owned;
}
#endif
