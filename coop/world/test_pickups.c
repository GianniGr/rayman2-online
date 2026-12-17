#include "oso_pickup_policy.h"
#include <stdio.h>
#include <math.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d\n",__LINE__);return 1; } ++checks; } while (0)
int main(void)
{
    int checks = 0;
    const double approach[4]={6400.,6.,8.,12.};
    REQUIRE(oso_shaft_choice(15,0,approach,1,0,0)==0);
    REQUIRE(oso_shaft_choice(15,6,approach,1,0,0)==2);
    REQUIRE(oso_shaft_choice(13,6,approach,1,0,0)==3);
    REQUIRE(oso_shaft_choice(15,1,approach,1,0,0)==1);
    for (unsigned seat=1;seat<=4;++seat) {
        REQUIRE(oso_shaft_choice(15,0,approach,2,seat,1)==(int)seat);
        REQUIRE(!oso_shaft_choice(15,15,approach,2,seat,0));
        REQUIRE(!oso_shaft_choice(15^(1u<<(seat-1)),15,approach,2,seat,1));
    }
    const float origin[3]={0},goal[3]={60,80,0},nearby[3]={6,8,0};
    float velocity[3]={3,4,0},away[3]={-3,-4,0},stopped[3]={0};
    REQUIRE(!oso_guide_speed(1,origin,goal,velocity));
    REQUIRE(!oso_guide_speed(2,origin,nearby,velocity));
    REQUIRE(!oso_guide_speed(3,origin,goal,away));
    REQUIRE(!oso_guide_speed(4,origin,goal,stopped));
    REQUIRE(oso_guide_speed(2,origin,goal,velocity));
    REQUIRE(velocity[0]==12 && velocity[1]==16 && velocity[2]==0);
    REQUIRE(!oso_guide_speed(2,origin,goal,velocity));
    REQUIRE(oso_guide_choice(15,approach,2,0,0)==2);
    REQUIRE(oso_guide_choice(13,approach,2,0,0)==3);
    REQUIRE(oso_guide_choice(1,approach,2,0,0)==1);
    REQUIRE(oso_guide_choice(0,approach,2,0,0)==0);
    for (unsigned seat=1;seat<=4;++seat) {
        REQUIRE(oso_guide_choice(15,approach,3,seat,1)==(int)seat);
        REQUIRE(oso_guide_choice(15,approach,11,seat,1)==(int)seat);
        REQUIRE(!oso_guide_choice(15,approach,3,seat,0));
        REQUIRE(!oso_guide_choice(15^(1u<<(seat-1)),approach,4,seat,1));
    }
    REQUIRE(oso_pickup_choice(3, 10, 4) == 2);
    REQUIRE(oso_pickup_choice(3, 4, 10) == 1);
    REQUIRE(oso_pickup_choice(3, 4, 4) == 1);
    REQUIRE(oso_pickup_choice(1, 100, 0) == 1);
    REQUIRE(oso_pickup_choice(2, 0, 100) == 2);
    REQUIRE(oso_pickup_choice(0, 0, 0) == 0);
    REQUIRE(oso_pickup_choice(3, -1, 0) == 2);
    REQUIRE(oso_pickup_choice(3, 0, -1) == 1);
    REQUIRE(oso_pickup_choice(3, -1, -1) == 0);
    REQUIRE(oso_pickup_choice(3, NAN, 9) == 2);
    REQUIRE(oso_pickup_choice(3, INFINITY, NAN) == 0);
    for (unsigned s=1;s<=5;++s) {
        REQUIRE(oso_gate_lum_near(s,15,81,1399,0,25.)==(s>=2 && s<=4));
        REQUIRE(!oso_gate_lum_near(s,15^(1u<<(s-1)),81,1399,0,1.));
    }
    REQUIRE(!oso_gate_lum_near(2,3,80,1399,0,1.));
    REQUIRE(!oso_gate_lum_near(2,3,81,1398,0,1.));
    REQUIRE(!oso_gate_lum_near(2,3,81,1399,1,1.));
    REQUIRE(!oso_gate_lum_near(2,3,81,1399,0,25.01));
    REQUIRE(!oso_gate_lum_near(2,3,81,1399,0,NAN));
    for (unsigned seat=2;seat<=4;++seat) {
        REQUIRE(oso_gate_lum_near(seat,15,22,1397,0,16.));
        REQUIRE(oso_gate_lum_near(seat,15,23,1396,0,4.));
        REQUIRE(oso_gate_lum_near(seat,15,24,1398,0,4.));
        REQUIRE(oso_gate_lum_near(seat,15,47,1400,0,16.));
        REQUIRE(!oso_gate_lum_near(seat,15,22,1397,0,16.01));
        REQUIRE(!oso_gate_lum_near(seat,15,23,1396,0,4.01));
        REQUIRE(!oso_gate_lum_near(seat,15,23,1398,0,2.));
        REQUIRE(!oso_gate_lum_near(seat,15,47,1400,1,1.));
        REQUIRE(!oso_gate_lum_near(seat,1,24,1398,0,1.));
    }
    printf("%d pickup ownership cases passed.\n",checks);
    return 0;
}
