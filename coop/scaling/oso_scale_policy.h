#ifndef OSO_SCALE_POLICY_H
#define OSO_SCALE_POLICY_H

/* All native fields are unsigned bytes. Retain the last actual damage fraction
 * across party changes. Never feed an already rounded display ratio back in. */
typedef struct {
    unsigned char base, numerator, denominator, previous_hp, previous_max;
} OsoScaleState;

static inline unsigned oso_scale_party(unsigned ready)
{
    unsigned count = 0;
    if (ready & ~15u) return 0;
    while (ready) {
        ready &= ready - 1u;
        ++count;
    }
    return count ? count : 1;
}

static unsigned oso_scaled_limit(unsigned base, unsigned party, unsigned ceiling)
{
    unsigned target;
    if (!base || base>255 || !party || party>4 || ceiling>255) return 0;
    target=(base*(party+1u)+1u)/2u;
    return target>255u ? 255u : target;
}

static unsigned oso_scaled_ceiling(unsigned original,unsigned target)
{
    if (!original || original==255 || target<=original) return original;
    return target;
}

static int oso_scale_step(OsoScaleState *s,unsigned party,unsigned hp,
                          unsigned maximum,unsigned ceiling)
{
    unsigned scaled, projected;
    if (!party || party>4 || !maximum || maximum>255 || hp>maximum || ceiling>255)
        return 0;
    if (!hp) {
        s->previous_hp=0;
        s->numerator=0;
        return 0;
    }
    if (!s->base || maximum!=s->previous_max) {
        /* Native phase changes supply a fresh unscaled maximum. */
        s->base=(unsigned char)maximum;
        s->numerator=(unsigned char)hp;
        s->denominator=(unsigned char)maximum;
    } else if (hp!=s->previous_hp) {
        s->numerator=(unsigned char)hp;
        s->denominator=(unsigned char)maximum;
    }
    scaled=oso_scaled_limit(s->base,party,ceiling);
    if (!scaled || !s->denominator) return 0;
    projected=(s->numerator*scaled+s->denominator/2u)/s->denominator;
    if (!projected) projected=1;
    if (projected>scaled) projected=scaled;
    s->previous_hp=(unsigned char)projected;
    s->previous_max=(unsigned char)scaled;
    return projected!=hp || scaled!=maximum;
}

static int oso_scale_valid_replica(unsigned base,unsigned ceiling,
                                   int hp,int maximum)
{
    unsigned party;
    if (hp<0 || maximum<=0 || hp>maximum || maximum>255) return 0;
    for (party=1;party<=4;++party)
        if (oso_scaled_limit(base,party,ceiling)==(unsigned)maximum) return 1;
    return 0;
}
#endif
