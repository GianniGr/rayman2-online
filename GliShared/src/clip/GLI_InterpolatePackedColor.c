#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/clip_staging.h"

#define GLI_INTERP_HI       0.98f
#define GLI_INTERP_LO       0.02f
#define GLI_INTERP_BIAS   (-49152.0f)

unsigned int __cdecl GLI_InterpolatePackedColor(unsigned int param_1,
                                                 unsigned int param_2,
                                                 float param_3)
{
    union { float f; unsigned int u; } conv;
    unsigned int bits;
    unsigned int t, sum;

    if (param_3 >= GLI_INTERP_HI) return param_2;
    if (param_3 <= GLI_INTERP_LO) return param_1;

    conv.f = param_3 - GLI_INTERP_BIAS;
    bits = conv.u;

    t = param_2;
    if ((bits & 0x80) == 0) t = param_1;
    sum = (t >> 1) & 0x7f7f7f7fu;
    t = param_2;
    if ((bits & 0x40) == 0) t = param_1;
    sum += (t >> 2) & 0x3f3f3f3fu;
    t = param_2;
    if ((bits & 0x20) == 0) t = param_1;
    sum += (t >> 3) & 0x1f1f1f1fu;
    t = param_2;
    if ((bits & 0x10) == 0) t = param_1;
    sum += (t >> 4) & 0x0f0f0f0fu;
    t = param_2;
    if ((bits & 0x08) == 0) t = param_1;
    sum += (t >> 5) & 0x07070707u;
    t = param_2;
    if ((bits & 0x04) == 0) t = param_1;
    sum += (t >> 6) & 0x03030303u;

    if ((bits & 0x02) != 0) {
        return sum + (param_2 >> 7 & 0x01010101u);
    }
    return sum + (param_1 >> 7 & 0x01010101u);
}
