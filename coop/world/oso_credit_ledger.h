#ifndef OSO_CREDIT_LEDGER_H
#define OSO_CREDIT_LEDGER_H
#include <string.h>
#include <stdint.h>
typedef struct {
    unsigned lums, cages;
    int yellow;
    unsigned char taken[8192];
} OsoCredit;

static inline int oso_credit_valid(unsigned lums,unsigned cages,int yellow)
{
    return lums <= 65536 && cages <= 65536 && lums + cages <= 65536 &&
           yellow >= -1 && yellow <= 1000;
}
static inline int oso_credit_mark(OsoCredit *state, unsigned long id)
{
    unsigned char *p;
    unsigned flag;
    if (!id || id > 65536) return 0;
    --id;
    p = state->taken + (id >> 3);
    flag = 1u << (id & 7);
    if (*p & flag) return 0;
    *p |= (unsigned char)flag;
    return 1;
}
static inline int oso_credit_add(OsoCredit *state, unsigned long id, int kind)
{
    if ((kind != 1 && kind != 2) || state->lums + state->cages >= 65536 ||
        !oso_credit_mark(state, id)) return 0;
    if (kind == 1) ++state->lums;
    else ++state->cages;
    return 1;
}
static inline int oso_credit_load(OsoCredit *state,unsigned lums,unsigned cages,int yellow,
                           const unsigned long *ids,unsigned n)
{
    unsigned i;
    OsoCredit next;
    if (!oso_credit_valid(lums,cages,yellow) || n > 65536 || (n && !ids) || n < lums+cages)
        return 0;
    memset(&next,0,sizeof(next));
    next.lums=lums; next.cages=cages; next.yellow=yellow;
    for (i=0;i<n;++i) if (!oso_credit_mark(&next,ids[i])) return 0;
    *state=next;
    return 1;
}
/* Legacy OSL1/OSC6 readers only. New awards use the reaction itself. */
static inline unsigned oso_yellow_weight(const char *level, unsigned long id)
{
    const char *name = id == 14 ? "bast_09" : id == 57 ? "bast_10" : NULL;
    if (!name || !level) return 1;
    while (*name) {
        char c = *level++;
        if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
        if (c != *name++) return 1;
    }
    return *level ? 1u : 5u;
}

typedef struct {
    unsigned bundle, granted, ordinal, id, key, basic;
} OsoLumEvidence;

#include "oso_basic_lums.h"
enum { OSO_BASIC_SKI=OSO_BASIC_FIRST };
static inline unsigned oso_ski_lum_weight(unsigned id,unsigned key)
{
    return oso_basic_weight(OSO_BASIC_SKI,id,key);
}

/* Designer keys are one-based bit positions in 45 registered integers. */
static inline unsigned oso_lum_mask(unsigned key,unsigned weight)
{
    if (!key || (weight!=1 && weight!=5) || key>45u*32u+1u-weight) return 0;
    return ((1u<<weight)-1u)<<((key-1)&31u);
}
static inline unsigned oso_lum_next_mask(unsigned key,unsigned weight)
{
    unsigned room=32u-((key-1u)&31u);
    return oso_lum_mask(key,weight) && weight>room ? (1u<<(weight-room))-1u : 0;
}
typedef struct { unsigned word, next; } OsoLumBits;

/* A set bit proves ownership, not the identity of the local visual. The
 * caller resolves a typed fixed actor before consulting this snapshot. */
static inline int oso_owned_key(const uint32_t *cells,unsigned key,unsigned weight)
{
    unsigned mask=oso_lum_mask(key,weight), tail=oso_lum_next_mask(key,weight);
    unsigned index=(key-1u)/32u;
    return cells && mask && (cells[index]&mask)==mask &&
           (!tail || (cells[index+1]&tail)==tail);
}

/* qa.cage_profiles checks every row against the fixed ARG_CageLums
 * identity, reset policy, Integer DSG 0 and native grant script.
 * The same personal ID can belong to a different cage on another map. */
typedef struct {
    const char *level;
    unsigned id, family, model, key;
    unsigned reset; /* tdeObjectinitInit in the level, checked again at runtime. */
} OsoCageProfile;
#include "oso_rescue_profiles.h"
static const OsoCageProfile oso_cage_profiles[]={
    {"Learn_10",78,27,36,840,2},
    {"Learn_10",64,27,36,841,2},
    {"Chase_10",38,22,30,854,2},
    {"Chase_10",55,22,30,855,2},
    {"Chase_10",58,22,30,856,2},
    {"Chase_10",63,22,30,857,2},
    {"Chase_10",88,22,30,858,2},
    {"GLob_20",55,26,33,873,2},
    {"Learn_30",24,17,22,843,2},
    {"Learn_30",52,17,22,842,2},
    {"Learn_31",53,25,34,844,2},
    {"Learn_40",57,15,34,917,2},
    {"Learn_40",58,15,34,918,2},
    {"Learn_60",19,14,18,847,2},
    {"Morb_10",78,26,38,913,2},
    {"Morb_10",84,26,38,914,2},
    {"Morb_10",161,26,38,915,2},
    {"Morb_20",37,25,27,916,2},
    {"Nave_20",96,22,30,897,2},
    {"Plum_00",43,24,31,883,2},
    {"Plum_00",54,24,31,885,2},
    {"Plum_00",78,24,31,884,2},
    {"Whale_10",19,14,18,878,2},
    {"Nave_15",48,19,25,895,3},
    {"Nave_15",100,19,25,896,3},
    {"Plum_10",51,25,30,886,3},
    OSO_EXTRA_RESCUE_ROWS
};
#define OSO_CAGE_COUNT (sizeof oso_cage_profiles/sizeof *oso_cage_profiles)

static inline const OsoCageProfile *oso_cage_profile(const char *level,unsigned id)
{
    unsigned i;
    if (!level || !id || id>65536) return NULL;
    for (i=0;i<OSO_CAGE_COUNT;i++) {
        const OsoCageProfile *entry=oso_cage_profiles+i;
        const char *a=entry->level, *b=level;
        if (entry->id!=id) continue;
        /* Checkpoint level names are case insensitive. Do not let a
         * different capitalization bypass the ownership check. */
        while (*a) {
            unsigned x=(unsigned char)*a, y=(unsigned char)*b;
            if (x>='A' && x<='Z') x+='a'-'A';
            if (y>='A' && y<='Z') y+='a'-'A';
            if (x!=y) break;
            ++a; ++b;
        }
        if (!*a && !*b) return entry;
    }
    return NULL;
}

static inline unsigned oso_rescue_key(const char *level,long id,long family,long model)
{
    const OsoCageProfile *p=oso_cage_profile(level,(unsigned)id);
    return p && (long)p->family==family && (long)p->model==model ? p->key : 0;
}

static inline int oso_ownership_frame(int seat,unsigned long tick,unsigned long current,
                                      unsigned long epoch,int blocked)
{
    return seat>=1 && seat<=4 && tick && tick==current && epoch && !blocked;
}

static inline int oso_lum_new_bits(unsigned key,unsigned weight,OsoLumBits before,OsoLumBits after)
{
    unsigned mask=oso_lum_mask(key,weight), tail=oso_lum_next_mask(key,weight);
    return mask && !(before.word & mask) && after.word==(before.word|mask) &&
           !(before.next & tail) && after.next==(before.next|tail);
}

/* One-based designer key from the cage's Integer DSG 0. A contact,
 * animation, duplicate bit or an unrelated World counter is insufficient. */
static inline int oso_profile_grant(const OsoCageProfile *profile,unsigned key,
                                    OsoLumBits before,OsoLumBits after,
                                    unsigned old_count,unsigned count)
{
    return profile && key && key==profile->key &&
           old_count<=255u && count==((old_count+1u)&255u) &&
           oso_lum_new_bits(key,1,before,after);
}

/* A map can reload an owned cage before its generator has released the
 * associated pickup. Let the native reaction run, then reject only its
 * duplicate ordinal when the complete ownership word did not change. */
static inline int oso_cage_repeat(const OsoCageProfile *profile,unsigned key,
                                  OsoLumBits before,OsoLumBits after,
                                  unsigned old_count,unsigned count,int rule,int now)
{
    unsigned mask=oso_lum_mask(key,1);
    return profile && profile->key==key && mask && (before.word&mask)==mask &&
           before.word==after.word && before.next==after.next &&
           (rule==2 || rule==5) && now==4 && old_count<=255u &&
           count==((old_count+1u)&255u);
}

static inline int oso_cage_grant(unsigned id,unsigned key,OsoLumBits before,OsoLumBits after,
                                  unsigned old_count,unsigned count)
{
    return oso_profile_grant(oso_cage_profile("Learn_10",id),key,before,after,old_count,count);
}

/* One reaction must change both independent counters by exactly its
 * script-declared amount, including the native 8-bit ordinal wrap.
 * The entry baseline belongs to this visit, even for shared submaps. */
static inline unsigned oso_lum_delta(int yellow, unsigned base, unsigned before,
                                     unsigned after, OsoLumEvidence old, OsoLumEvidence now)
{
    unsigned weight = old.bundle ? 5 : 1;
    if (yellow < -1 || yellow > 127 || !old.id || old.id > 65536 ||
        !old.key || old.id != now.id || old.key != now.key ||
        old.basic != now.basic || now.bundle != old.bundle ||
        !oso_lum_grant_valid(old.basic,old.id,old.key,old.bundle,old.granted,now.granted) ||
        before > 127 || before < weight ||
        after != before-weight || old.ordinal > 255 || now.ordinal != ((old.ordinal+weight)&255u) ||
        (yellow < 0 ? base != 0 : (base > 127 || before + (unsigned)yellow != base))) return 0;
    return weight;
}

/* Only accept one native decrement within a confirmed pickup reaction. */
static inline int oso_credit_delta_for(OsoCredit *s,int kind,int fresh,int main_reads,
                                unsigned subtype,unsigned before,unsigned after,unsigned total)
{
    if (kind!=1 || !fresh || !main_reads || subtype!=1 ||
        !total || total>255 || before>total || before<1 || after!=before-1 ||
        (s->yellow<0 ? before!=total : before!=total-(unsigned)s->yellow)) return 0;
    s->yellow=(int)(total-after);
    return 1;
}
static inline int oso_credit_delta(OsoCredit *s,int kind,int fresh,int main_reads,
                                   unsigned subtype,unsigned before,unsigned after)
{
    return oso_credit_delta_for(s,kind,fresh,main_reads,subtype,before,after,50);
}
#endif
