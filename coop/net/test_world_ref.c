/* Optional --replay mode expects alternating wire lines and full WORLDs. */
#include "oso_world_ref.h"
#include <assert.h>
#include <stdio.h>

#define OBJECT "1,Ray,Shell,0,2,3,4,5,6,16"
#define RELEASE "1,Ray,Shell,0,2,3,4,5,6,128"
#define LIFT "2,Auto,Lift,0,3,3,4,5,6"

static int replay(void)
{
    char wire[8194], old[8194]={0}, output[8194], expected[8194];
    unsigned long tick, base=0, count=0, refs=0;
    while (fgets(wire,sizeof wire,stdin)) {
        if (!fgets(expected,sizeof expected,stdin) ||
            sscanf(expected,"WORLD %lu",&tick)!=1) return 2;
        wire[strcspn(wire,"\r\n")]=0;
        expected[strcspn(expected,"\r\n")]=0;
        if (!strncmp(wire,"WREF ",5)) {
            if (!oso_world_expand(output,8193,wire,old,(uint32_t)base,(uint32_t)tick)) return 3;
            ++refs;
        } else strcpy(output,wire);
        if (strcmp(output,expected)) return 4;
        strcpy(old,output);
        base=tick;
        ++count;
    }
    printf("Verified %lu worlds, %lu references\n",count,refs);
    return count ? 0 : 5;
}

int main(int argc,char **argv)
{
    char output[512];
    const char *old="WORLD 8 1 2 2 0 " OBJECT " " LIFT;
    const char *wire="WREF 9 8 3 -1 2 1 " RELEASE " .";
    const char *expected="WORLD 9 3 -1 2 1 " RELEASE " " LIFT;
    const char *invalid[]={
        "WREF 8 8 1 2 1 0 .", "WREF 9 7 1 2 1 0 .",
        "WREF 9 8 1 2 3 0 . . .", "WREF 9 8 1 2 1 0 . .",
        "WREF 9 8 1 2 2 0 .", "WREF 9 8 1 2 193 0 .",
        "WREF 9 8 1 2 1 9 .", "WREF 9 8 1 2 1 0 ..",
        "WREF 4294967305 8 1 2 1 0 .", "WREF 9 8 -2 2 1 0 .", ""
    };
    if (argc==2 && !strcmp(argv[1],"--replay")) return replay();
    assert(oso_world_expand(output,strlen(expected)+1,wire,old,8,9));
    assert(!strcmp(output,expected));
    assert(!oso_world_expand(output,strlen(expected),wire,old,8,9));
    assert(!oso_world_expand(output,sizeof output,wire,old,7,9));
    assert(!oso_world_expand(output,sizeof output,wire,"",8,9));
    assert(!oso_world_expand(output,sizeof output,wire,"WORLD 7 1 2 2 0 " OBJECT " " LIFT,8,9));
    for (size_t i=0;i<sizeof invalid/sizeof invalid[0];++i)
        assert(!oso_world_expand(output,sizeof output,invalid[i],old,8,9));
    assert(oso_world_expand(output,sizeof output,"WREF 9 8 1 1 1 0 .",old,8,9));
    assert(!strcmp(output,"WORLD 9 1 1 1 0 " OBJECT));
    assert(oso_world_expand(output,sizeof output,"WREF 4294967295 4294967294 1 2 1 0 .",
                            "WORLD 4294967294 2 1 1 0 " OBJECT,UINT32_MAX-1,UINT32_MAX));
    return 0;
}
