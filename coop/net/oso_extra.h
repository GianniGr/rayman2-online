#ifndef OSO_EXTRA_H
#define OSO_EXTRA_H
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    unsigned long tick;
    unsigned mask;
    float point[2][3];
    int hp[2], maximum[2];
} OsoExtra;

static int oso_extra_read(OsoExtra *pending, const char *line, unsigned long incoming)
{
    OsoExtra f = {0};
    char tail;
    int i, j;
    if (sscanf(line,"EXTRA %10lu %2u %f %f %f %3d %3d %f %f %f %3d %3d %c",
            &f.tick,&f.mask,&f.point[0][0],&f.point[0][1],&f.point[0][2],&f.hp[0],&f.maximum[0],
            &f.point[1][0],&f.point[1][1],&f.point[1][2],&f.hp[1],&f.maximum[1],&tail)!=12 ||
            !f.tick || f.tick>4294967295ul || (f.mask & ~12u)) return 0;
    for (i=0;i<2;++i) {
        int active = (f.mask & (4u<<i)) != 0;
        if (f.hp[i]<0 || f.hp[i]>f.maximum[i] || f.maximum[i]>255 ||
            (!active && f.maximum[i])) return 0;
        for (j=0;j<3;++j) {
            double v = f.point[i][j];
            if (!isfinite(v) || fabs(v)>1e7 || (!active && v!=0)) return 0;
        }
    }
    if (f.tick>incoming && f.tick>pending->tick) *pending=f;
    return 1;
}

static void oso_extra_commit(OsoExtra *out, const OsoExtra *pending,
                             unsigned long tick, unsigned roster)
{
    if (pending->tick != tick) {
        memset(out,0,sizeof(*out));
        return;
    }
    *out = *pending;
    out->mask &= roster;
}
#endif
