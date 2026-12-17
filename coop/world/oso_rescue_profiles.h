#ifndef OSO_RESCUE_PROFILES_H
#define OSO_RESCUE_PROFILES_H

/* Include after OsoCageProfile in oso_credit_ledger.h. Append these rows
 * to the existing array: grant ticks and save acknowledgements use its
 * pointer offsets. Order: level, one-based ID, family, model, W42 key, reset.
 * The native model, not the personal label or presence of drops, selects
 * the script. Checked by python -B -m world.rescue_profiles. */
#define OSO_EXTRA_RESCUE_ROWS \
    {"Bast_20",28,17,26,845,2}, \
    {"Bast_20",84,17,26,846,2}, \
    {"Learn_60",43,14,18,848,3}, \
    {"Ski_10",34,18,22,849,2}, \
    {"Ski_10",35,18,22,850,2}, \
    {"Ski_10",36,18,22,851,2}, \
    {"Ski_10",54,18,22,852,3}, \
    {"Ski_60",34,18,24,853,2}, \
    {"Chase_22",53,14,28,859,3}, \
    {"Chase_22",55,14,28,860,3}, \
    {"Water_10",37,23,32,861,3}, \
    {"Water_10",74,23,32,862,3}, \
    {"Rodeo_10",44,11,16,863,2}, \
    {"Rodeo_10",31,11,16,864,2}, \
    {"Rodeo_10",17,11,16,865,3}, \
    {"Rodeo_40",66,15,20,866,2}, \
    {"Rodeo_40",22,15,20,867,2}, \
    {"Rodeo_40",32,15,20,868,2}, \
    {"Rodeo_60",39,15,20,869,3}, \
    {"Rodeo_60",37,15,20,870,3}, \
    {"GLob_30",17,12,16,871,2}, \
    {"GLob_30",40,12,16,872,2}, \
    {"GLob_20",37,26,33,874,2}, \
    {"Whale_00",39,19,28,875,2}, \
    {"Whale_05",42,25,34,876,2}, \
    {"Whale_10",64,14,18,877,2}, \
    {"Plum_20",56,24,29,879,2}, \
    {"Plum_20",38,24,29,880,2}, \
    {"Plum_20",36,24,29,881,2}, \
    {"Plum_20",60,24,29,882,2}, \
    {"Cask_10",55,17,23,887,2}, \
    {"Cask_10",33,17,23,888,2}, \
    {"Cask_30",42,16,31,889,3}, \
    {"Cask_30",44,16,31,890,3}, \
    {"Cask_30",98,16,31,891,2}, \
    {"Nave_10",138,24,30,892,3}, \
    {"Nave_10",139,24,30,893,3}, \
    {"Nave_10",140,24,30,894,3}, \
    {"Seat_11",34,19,30,898,2}, \
    {"Seat_11",43,19,30,899,2}, \
    {"Earth_10",52,17,21,900,2}, \
    {"Earth_10",28,17,21,901,2}, \
    {"Earth_20",61,19,30,902,3}, \
    {"Earth_20",62,19,30,903,3}, \
    {"Earth_30",56,22,29,904,2}, \
    {"Earth_30",55,22,29,905,2}, \
    {"Earth_30",77,22,29,906,2}, \
    {"Helic_10",46,20,28,907,3}, \
    {"Helic_10",54,20,28,908,3}, \
    {"Helic_20",41,20,23,909,3}, \
    {"Helic_20",42,20,23,910,3}, \
    {"Morb_00",53,25,32,911,2}, \
    {"Morb_10",106,26,38,912,2}, \
    {"Ile_10",45,24,30,919,2},

/* A host-side retirement may follow the grant by many frames. Require
 * registered ownership even then. This is never evidence of a NEW grant. */
static inline int oso_rescue_owned_now(const OsoCageProfile *p,
                                       int (*read_cell)(unsigned,unsigned *))
{
    unsigned word;
    return p && p->key>=840 && p->key<=919 && read_cell &&
           read_cell((p->key-1u)/32u,&word) && (word & oso_lum_mask(p->key,1));
}

/* Called only after P53 resolves the typed generator, child and cursor.
 * fixed is looked up by live level + generator ID. I3 precedes I7's grant;
 * I1 is the owned-on-entry regeneration branch. Neither awards anything.
 * P53 still requires its independent child contact and W42/W43/W45 delta. */
static inline int oso_rescue_drop_origin(const OsoCageProfile *fixed,
                                         unsigned family,unsigned model,unsigned reset,
                                         unsigned rescue,int rule,
                                         int (*read_cell)(unsigned,unsigned *))
{
    return fixed && fixed->family==family && fixed->model==model &&
           fixed->reset==reset && fixed->key==rescue &&
           (rule==3 || (rule==1 && oso_rescue_owned_now(fixed,read_cell)));
}
#endif
