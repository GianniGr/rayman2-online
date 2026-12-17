/* Standalone replay of recorded arrivals, without any native engine calls. */
#include <oso_remote.h>
#include <stdio.h>

int main(void)
{
    OsoRemoteTrail trail={0};
    OsoRemoteClock clock={0};
    unsigned tick=0,now,rows,yaw=0,eligible=0;
    float target[3]={0};
    while (scanf("%u %u",&now,&rows)==2) {
        for (unsigned i=0;i<rows;i++) {
            if (scanf("%u %f %f %f %u %u",&tick,target,target+1,target+2,&yaw,&eligible)!=6) return 2;
            if (eligible) oso_remote_push(&trail,tick,now,target,yaw);
            else trail.count=0;
        }
        float xyz[3];
        unsigned facing=yaw;
        memcpy(xyz,target,sizeof xyz);
        oso_remote_present(&clock,&trail,tick,now,eligible,xyz,&facing);
        printf("%u %u %u %u %.9g %.9g %.9g %u\n",tick,clock.lag,clock.from_tick,
               clock.to_tick,xyz[0],xyz[1],xyz[2],facing);
        fflush(stdout);
    }
    return ferror(stdin) ? 3 : 0;
}
