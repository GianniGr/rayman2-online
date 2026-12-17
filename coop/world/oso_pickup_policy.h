#ifndef OSO_PICKUP_POLICY_H
#define OSO_PICKUP_POLICY_H
#include <math.h>
static inline unsigned oso_learn_basic_radius2(unsigned id,unsigned key)
{
    switch (id) {
    case 22: return key==1397 ? 16u : 0u;
    case 23: return key==1396 ? 4u : 0u;
    case 24: return key==1398 ? 4u : 0u;
    case 47: return key==1400 ? 16u : 0u;
    default: return 0;
    }
}
/* One selected, living guest can wake these five off-camera Learn_10
 * scripts within their designer radii. Native AI decides actual contact. */
static inline int oso_gate_lum_near(unsigned slot,unsigned live,unsigned id,unsigned key,
                                    int owned,double distance2)
{
    if (slot<2 || slot>4 || !(live & (1u<<(slot-1))) || owned || !(distance2>=0)) return 0;
    if (id==81) return key==1399 && distance2<=25.;
    unsigned radius2=oso_learn_basic_radius2(id,key);
    return radius2 && distance2<=radius2;
}
/* Only accelerate a distant approach, once, on entry to behavior 3.
 * Preserve both endpoints and the native course. At 60 Hz a fourfold
 * step stays below the diameter of the native 0.25-unit arrival zone. */
static inline int oso_guide_speed(unsigned seat,const float launch[3],
                                  const float goal[3],float speed[3])
{
    double length=0.,rate=0.,dot=0.;
    int i;
    if (seat<2 || seat>4) return 0;
    for (i=0;i<3;i++) {
        double d=goal[i]-launch[i];
        length+=d*d;
        rate+=(double)speed[i]*speed[i];
        dot+=d*speed[i];
    }
    if (!(length>20.*20. && length<1.e14 && rate>0. && rate<=6.*6. &&
          dot>0. && dot*dot>=.9999*length*rate)) return 0;
    for (i=0;i<3;i++) speed[i]*=4.f;
    return 1;
}
/* A host chooses at most one living hero. Retain the native primary on ties. */
static int oso_pickup_choice4(unsigned live, const double distance[4])
{
    int i, best = 0;
    for (i = 0; i < 4; ++i) {
        double d = distance[i];
        if (!(live & (1u << i)) || !(d >= 0.0 && d <= 1.0e14)) continue;
        if (!best || d < distance[best - 1]) best = i + 1;
    }
    return best;
}

static inline int oso_pickup_choice(unsigned live, double d1, double d2)
{
    const double d[4] = {d1, d2, -1.0, -1.0};
    return oso_pickup_choice4(live & 3u, d);
}

/* Only native channel 1 contacts may enter. Once inside, the exit
 * reaction must run for the same actor even when contact has ended. */
static inline int oso_shaft_choice(unsigned eligible,unsigned contacts,const double d[4],
                                  int rule,unsigned pinned,int same_generation)
{
    if (rule==1) return oso_pickup_choice4(eligible & contacts,d);
    if (rule!=2 || pinned<1 || pinned>4 || !same_generation) return 0;
    return oso_pickup_choice4(eligible & (1u<<(pinned-1)),d);
}

/* A dialogue can span many AI calls. A new occupant of the same
 * seat must not inherit the previous speaker's scripted movement. */
static inline int oso_guide_choice(unsigned live,const double d[4],int rule,
                                   unsigned pinned,int same_generation)
{
    if (rule==2) return oso_pickup_choice4(live,d);
    if (rule<3 || rule>11 || pinned<1 || pinned>4 || !same_generation) return 0;
    return oso_pickup_choice4(live & (1u<<(pinned-1)),d);
}
#endif
