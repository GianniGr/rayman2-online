#ifndef OSO_FIXED_ALW_H
#define OSO_FIXED_ALW_H
#include "oso_credit_ledger.h"

/* PC fixed Lums/Alw_Lums_Model only. Family 9, zone reset 5 throughout.
 * The personal ID and first W42 key are one-based. Generated children
 * share the model but never the fixed-ID path. Verified by
 * python -B -m world.fixed_alw_profiles. */
typedef struct {
    const char *level;
    unsigned char id, model, reset, weight;
    unsigned short key;
} OsoFixedAlw;

/* BEGIN retail fixed Alw */
enum { OSO_FIXED_ALW_SIZE=51, OSO_FIXED_ALW_FIELDS=11 };
static const unsigned char oso_fixed_alw_layout[][2]={
    {50,2},{0,7},{4,9},{8,5},{49,0},{12,11},{24,11},{48,2},{36,7},{40,7},{44,7},
};
static const OsoFixedAlw oso_fixed_alw_sources[]={
    {"Bast_09",13,12,3,5,411},
    {"Bast_09",14,12,3,5,416},
    {"Bast_10",56,12,3,5,406},
    {"Bast_10",57,12,3,5,411},
    {"Bast_10",58,12,3,5,401},
    {"Bast_10",59,12,3,5,416},
    {"Helic_10",109,10,0,5,646},
    {"Helic_20",46,12,0,5,631},
    {"Helic_20",47,12,0,5,636},
    {"Learn_10",81,13,3,1,1399},
    {"Nave_10",169,14,3,1,451},
    {"Nave_10",170,14,3,1,452},
    {"Nave_10",171,14,3,1,453},
    {"Nave_10",173,14,3,1,460},
    {"Nave_15",111,15,3,1,465},
    {"Nave_15",112,15,3,1,464},
    {"Nave_15",113,15,3,1,467},
    {"Nave_15",114,15,3,1,463},
    {"Nave_15",115,15,3,1,468},
    {"Nave_15",116,15,3,1,462},
    {"Nave_15",117,15,3,1,469},
    {"Nave_15",118,15,3,1,466},
    {"Nave_15",119,15,3,1,461},
    {"Nave_15",122,15,3,1,475},
    {"Nave_20",174,15,3,5,491},
    {"Nave_20",175,15,3,5,496},
    {"Nave_20",182,15,3,1,476},
    {"Nave_20",183,15,3,1,477},
    {"Nave_20",184,15,3,1,478},
    {"Nave_20",185,15,3,1,479},
    {"Nave_20",186,15,3,1,480},
    {"Nave_20",187,15,3,1,481},
    {"Nave_20",188,15,3,1,482},
    {"Nave_20",189,15,3,1,483},
    {"Nave_20",190,15,3,1,484},
    {"Nave_20",191,15,3,1,485},
    {"Nave_20",192,15,3,1,486},
    {"Nave_20",193,15,3,1,487},
    {"Nave_20",194,15,3,1,489},
    {"Nave_20",195,15,3,1,488},
    {"Nave_20",196,15,3,1,490},
    {"Water_10",39,10,3,5,161},
    {"Water_10",42,10,3,1,167},
    {"Water_10",43,10,3,1,169},
    {"Water_10",44,10,3,1,166},
    {"Water_10",45,10,3,1,168},
    {"Water_10",46,10,3,1,170},
    {"Water_10",47,10,3,5,172},
    {"Water_10",48,10,3,1,171},
    {"Water_10",56,10,3,1,177},
    {"Water_10",58,10,3,1,178},
    {"Water_10",60,10,3,1,185},
    {"Water_10",61,10,3,1,179},
    {"Water_10",62,10,3,1,180},
    {"Water_10",63,10,3,1,183},
    {"Water_10",64,10,3,1,182},
    {"Water_10",65,10,3,1,181},
    {"Water_10",66,10,3,1,184},
    {"Water_10",67,10,3,1,186},
    {"Water_10",68,10,3,1,187},
    {"Water_10",69,10,3,1,188},
    {"Water_10",70,10,3,1,189},
    {"Water_10",71,10,3,1,190},
    {"Water_10",75,10,3,1,159},
    {"Water_10",76,10,3,1,154},
    {"Water_10",77,10,3,1,155},
    {"Water_10",78,10,3,1,160},
};
/* END retail fixed Alw */

#define OSO_FIXED_ALW_COUNT (sizeof oso_fixed_alw_sources/sizeof *oso_fixed_alw_sources)

static inline int oso_fixed_alw_shape(unsigned long size,unsigned count)
{
    return size==OSO_FIXED_ALW_SIZE && count==OSO_FIXED_ALW_FIELDS;
}

/* Check metadata before the integer probe skips Float, Perso and Vector. */
static inline int oso_fixed_alw_field(unsigned i,unsigned long offset,unsigned type,
                                      unsigned long save,unsigned init)
{
    return i<OSO_FIXED_ALW_FIELDS && offset==oso_fixed_alw_layout[i][0] &&
           type==oso_fixed_alw_layout[i][1] && !save && init==4;
}

static inline const OsoFixedAlw *oso_fixed_alw_source(const char *level,unsigned id)
{
    unsigned i;
    if (!level) return NULL;
    for (i=0;i<OSO_FIXED_ALW_COUNT;i++) {
        const OsoFixedAlw *a=oso_fixed_alw_sources+i;
        if (a->id==id && oso_basic_level(a->level,level)) return a;
    }
    return NULL;
}

/* Caller enforces fixed, non-Always identity and both type labels. At
 * reload d7 may be zero even on an owned five. Only oso_lum_delta can
 * validate a new grant's d7 transition (evidence.basic remains zero). */
static inline unsigned oso_fixed_alw_profile(const char *level,unsigned id,unsigned family,
                                              unsigned model,unsigned zone,unsigned reset,
                                              int schema,const unsigned *d)
{
    const OsoFixedAlw *a;
    if (!schema || !d || family!=9 || zone!=5 || d[0]!=1) return 0;
    a=oso_fixed_alw_source(level,id);
    if (!a || a->model!=model || a->reset!=reset || a->key!=d[3] ||
        d[4]!=(unsigned)(a->weight==5) || (d[7] && (!d[4] || d[7]!=5))) return 0;
    return a->weight;
}

/* Host, after a successful fixed profile and registered word read.
 * A mixed span cannot retire or pay. In particular, do not fall through
 * to Alw I1's first-bit kill or I2's five-bit grant on such a span. */
enum { OSO_FIXED_LUM_EMPTY, OSO_FIXED_LUM_OWNED, OSO_FIXED_LUM_BLOCKED };
static inline int oso_fixed_lum_state(unsigned key,unsigned weight,OsoLumBits bits)
{
    unsigned mask=oso_lum_mask(key,weight), tail=oso_lum_next_mask(key,weight);
    if (!mask) return OSO_FIXED_LUM_BLOCKED;
    if (!(bits.word&mask) && !(bits.next&tail)) return OSO_FIXED_LUM_EMPTY;
    if ((bits.word&mask)==mask && (bits.next&tail)==tail) return OSO_FIXED_LUM_OWNED;
    return OSO_FIXED_LUM_BLOCKED;
}
#endif
