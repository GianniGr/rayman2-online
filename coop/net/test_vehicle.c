/* Portable wire fixture. To exercise the offline WinSock transcript too:
 * cl /std:c11 /DOSO_VEHICLE_GUEST /I . /I net /I view /I world /I labels
 *    /I checkpoint_state net/test_vehicle.c */
#ifdef OSO_VEHICLE_GUEST
#define main guest_transcript_main
#include "test_guest.c"
#undef main
#endif
#include "oso_vehicle.h"
#include <assert.h>
#include <stdio.h>

#define INACTIVE " 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0"
#define POSE " -1.5 2e-3 +0 0 -32767 0 32767 0 0 4294967295 0 255"
#define RIDE " 14 11 13 2 4 4294967295 7" POSE
#define RODEO " 19 13 18 1 0 0 0" POSE
#define SHIP " 19 14 18 2 1 77 2 1 2 3 32767 0 0 0 32767 0 0 "
#define RHOP " 24 17 22 2 2 77 1 1 2 3 32767 0 0 0 32767 0 0 "
#define ASTRO "VEHICLE 7 14 11 13 "

static void check_wire(void)
{
    OsoVehicleFrame f={0};
    const char *bad[]={
        "VEHICLE 0" RIDE, "VEHICLE 4294967296" RIDE, "VEHICLE -1" RIDE,
        "VEHICLE  7" RIDE, "VEHICLE 7" RIDE " 0", "VEHICLE 7" RIDE " ",
        "VEHICLE 7 14 11 18 1 0 0 0" POSE, "VEHICLE 7 19 11 13 1 0 0 0" POSE,
        "VEHICLE 7 36 20 26 3 2 77 1" POSE, "VEHICLE 7 27 14 18 1 0 0 0" POSE,
        "VEHICLE 7 37 21 27 2 1 77 2" POSE, "VEHICLE 7 27 20 26 2 1 77 2" POSE,
        "VEHICLE 7" SHIP "12 30", "VEHICLE 7" SHIP "61 60",
        "VEHICLE 7" RHOP "0 30", "VEHICLE 7" RHOP "10 111",
        "VEHICLE 7 52 17 22 2 2 77 1 1 2 3 32767 0 0 0 32767 0 0 12 30",
        "VEHICLE 7 19 14 18 3 1 77 2 1 2 3 32767 0 0 0 32767 0 0 0 60",
        ASTRO "0 0 0 0" POSE, ASTRO "1 0 0 1" POSE, ASTRO "1 2 3 0" POSE,
        ASTRO "2 0 0 0" POSE, ASTRO "2 5 1 0" POSE, ASTRO "2 1 0 0" POSE,
        ASTRO "2 1 4294967296 0" POSE, ASTRO "2 1 -1 0" POSE,
        ASTRO "2 1 1 1" POSE, ASTRO "2 4 1 16" POSE, ASTRO "2 1 1 +2" POSE,
        ASTRO "3 0 1 0" POSE, ASTRO "3 1 0 0" POSE, ASTRO "3 0 0 2" POSE,
        ASTRO "3 4 1 8" POSE, ASTRO "4 0 0 0" POSE,
        ASTRO "1 0 0 0 nan 1 2 32767 0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 1 inf 2 32767 0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 1 2 1e500 32767 0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 1e20 1 2 32767 0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 0x1 1 2 32767 0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 1 2 3 -32768 0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 0 32768 0 0 1 1",
        ASTRO "1 0 0 0 1 2 3 32767 0.0 0 0 32767 0 0 1 1",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 32767 0 0 0 1 1",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 0 10 0 0 1 1",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 0 32767 0 4294967296 1 1",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 0 32767 0 0 1 256",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 0 32767 0 0 2 1",
        ASTRO "1 0 0 0 1 2 3 32767 0 0 0 32767 0 0 1"
    };
    assert(oso_vehicle_decode(&f,"VEHICLE 4294967295" RIDE));
    assert(f.tick==UINT32_MAX && f.id==14 && f.family==11 && f.model==13);
    assert(f.phase==2 && f.pilot==4 && f.owner==UINT32_MAX && f.passengers==7);
    assert(oso_vehicle_members(&f)==15 && f.xyz[0]==-1.5f && f.xyz[1]==.002f && !f.xyz[2]);
    assert(f.axes[1]==-32767 && f.axes[3]==32767 && f.animation==UINT32_MAX);
    assert(!f.hp && f.maxhp==255);
    for (unsigned i=0;i<sizeof bad/sizeof *bad;i++) assert(!oso_vehicle_decode(&f,bad[i]));
    assert(f.tick==UINT32_MAX && f.owner==UINT32_MAX);
    assert(oso_vehicle_decode(&f,"VEHICLE 7" RODEO) && f.phase==1 && f.id==19);
    assert(oso_vehicle_decode(&f,"VEHICLE 8 27 14 18 2 3 71 8" POSE) && oso_vehicle_members(&f)==12);
    assert(oso_vehicle_decode(&f,"VEHICLE 9 36 20 26 2 2 70 5" POSE) && oso_vehicle_members(&f)==7);
    assert(oso_vehicle_decode(&f,"VEHICLE 10" SHIP "60 60") && !strcmp(oso_vehicle_other_level(&f),"Mine_10"));
    assert(oso_vehicle_decode(&f,"VEHICLE 11" SHIP "0 60") && !f.hp && oso_vehicle_members(&f)==3);
    assert(oso_vehicle_decode(&f,"VEHICLE 12" RHOP "12 30") && !strcmp(oso_vehicle_other_level(&f),"Rhop_10"));
    assert(oso_vehicle_decode(&f,"VEHICLE 12 34 16 22 1 0 0 0" POSE));
    assert(oso_vehicle_decode(&f,"VEHICLE 12 15 11 14 2 2 77 1" POSE));
    assert(oso_vehicle_decode(&f,"VEHICLE 12 17 12 16 3 0 0 0" POSE));
    assert(oso_vehicle_decode(&f,"VEHICLE 12 23 15 21 3 0 0 0" POSE));
    assert(!oso_vehicle_decode(&f,"VEHICLE 12 61 21 28 1 0 0 0" POSE));
    assert(!oso_vehicle_decode(&f,"VEHICLE 12 15 11 13 1 0 0 0" POSE));
    assert(oso_vehicle_decode(&f,ASTRO "3 2 33 13" POSE) && oso_vehicle_members(&f)==15);
    assert(oso_vehicle_decode(&f,ASTRO "3 0 0 0" POSE) && !oso_vehicle_members(&f));
    char clear[]="VEHICLE 7" INACTIVE;
    for (char *p=clear+10;*p;p+=2) {
        *p='1';
        assert(!oso_vehicle_decode(&f,clear));
        *p='0';
        if (!p[1]) break;
    }
}

static void check_pair(void)
{
    OsoVehicleFrame live={0},next={0};
    assert(oso_vehicle_read(&next,"VEHICLE 7" RIDE,6));
    assert(oso_vehicle_read(&next,"VEHICLE 7" INACTIVE,6));
    assert(oso_vehicle_read(&next,"VEHICLE 6" RODEO,6));
    assert(!live.tick);
    oso_vehicle_commit(&live,&next,7);
    assert(live.tick==7 && live.phase==2 && !next.tick);
    assert(oso_vehicle_read(&next,"VEHICLE 8" INACTIVE,7));
    assert(live.tick==7 && live.pilot==4);
    oso_vehicle_commit(&live,&next,8);
    assert(live.tick==8 && !live.phase && !live.owner && !live.animation);
    assert(oso_vehicle_read(&next,"VEHICLE 8" RIDE,8) && !next.tick);
    oso_vehicle_commit(&live,&next,9);
    assert(!live.tick);
    assert(oso_vehicle_read(&next,"VEHICLE 10" RIDE,9));
    oso_vehicle_commit(&live,&next,11);
    assert(!live.tick && !next.tick);
    assert(oso_vehicle_read(&next,"VEHICLE 12" RODEO,11));
    oso_vehicle_commit(&live,&next,0);
    assert(!live.tick && !next.tick);
}

#ifdef OSO_VEHICLE_GUEST
static void state(unsigned n,int playable)
{
    row("LIFE %u 0 0",n);
    row("ACTIVE %u 3",n);
    row("STATE %u 1 2 3 %d 4 5 6",n,playable);
}

static void check_guest(void)
{
    loaded=1;
    strcpy(pref,"FifteenLettersX");
    subscribe(0);
    assert(strstr(tx,"\nVEHICLE\n") && strstr(tx,"BASELINE\n"));
    row("LEVEL 1 Astro_10");
    row("VEHICLE 1 14 11 13 2 1 77 2" POSE);
    state(1,1);
    assert(!oso_vehicle_frame(1));
    row("WORLD 1 4 5 0 0");
    assert(oso_vehicle_frame(1)->owner==77 && !oso_remote_trail(1)->count);
    row("VEHICLE 2" INACTIVE);
    state(2,1);
    assert(oso_vehicle_frame(1)->phase==2 && !oso_vehicle_frame(2));
    row("WREF 2 1 4 5 0 0");
    assert(!oso_vehicle_frame(1) && !oso_vehicle_frame(2)->phase);
    frame(3,3,0,0);
    assert(!oso_vehicle_frame(3));
    row("VEHICLE 4 14 11 13 2 1 77 2" POSE);
    state(4,0);
    row("WORLD 4 4 5 0 0");
    assert(!oso_vehicle_frame(4));
    row("VEHICLE 5 14 11 13 2 1 77 2" POSE);
    frame(5,3,0,0);
    assert(oso_vehicle_frame(5));
    row("GENERATIONS 4 2 0 0");
    assert(!oso_vehicle_frame(5));
    row("VEHICLE 6 14 11 13 1 0 0 0" POSE);
    frame(6,3,0,0);
    row("VEHICLE 7" INACTIVE);
    assert(oso_vehicle_frame(6));
    drop();
    assert(!oso_vehicle_frame(6) && !pending_vehicle.tick);
    subscribe(1);
    assert(strstr(tx,"\nVEHICLE\n") && strstr(tx,"BASELINE\n"));
    row("LEVEL 7 Astro_10");
    frame(7,3,0,0);
    assert(oso_restarted() && !oso_vehicle_frame(7));
    row("VEHICLE 8 14 11 13 2 1 77 2" POSE);
    frame(8,3,0,0);
    assert(oso_vehicle_frame(8)->owner==77);
    row("LEVEL 9 Rodeo_10");
    assert(!oso_vehicle_frame(8));
    row("VEHICLE 9 14 11 13 1 0 0 0" POSE);
    frame(9,3,0,0);
    assert(oso_level_changed() && !oso_vehicle_frame(9));
    row("VEHICLE 10" RODEO);
    frame(10,3,0,0);
    assert(oso_vehicle_frame(10)->id==19);
    row("LEVEL 11 Ski_60");
    row("VEHICLE 11 27 14 18 2 1 77 2" POSE);
    frame(11,3,0,0);
    assert(oso_level_changed() && !oso_vehicle_frame(11));
    row("VEHICLE 12 36 20 26 2 1 77 2" POSE);
    frame(12,3,0,0);
    assert(oso_vehicle_frame(12) && oso_vehicle_frame(12)->id==36);
    row("LEVEL 13 Mine_10");
    row("VEHICLE 13" RODEO);
    frame(13,3,0,0);
    assert(oso_level_changed() && !oso_vehicle_frame(13));
    row("VEHICLE 14" SHIP "54 60");
    frame(14,3,0,0);
    assert(oso_vehicle_frame(14) && oso_vehicle_frame(14)->hp==54);
    row("LEVEL 15 Rodeo_10");
    row("VEHICLE 15" SHIP "0 60");
    frame(15,3,0,0);
    assert(oso_level_changed() && !oso_vehicle_frame(15));
    row("VEHICLE 16" RODEO);
    frame(16,3,0,0);
    assert(oso_vehicle_frame(16));
    row("VEHICLE 17" RHOP "12 30");
    frame(17,3,0,0);
    assert(!oso_vehicle_frame(17));
    row("LEVEL 18 Rhop_10");
    frame(18,3,0,0);
    assert(oso_level_changed());
    row("VEHICLE 19" RHOP "12 30");
    frame(19,3,0,0);
    assert(oso_vehicle_frame(19) && oso_vehicle_frame(19)->pilot==2);
    row("VEHICLE 20" INACTIVE);
    frame(20,3,0,0);
    assert(oso_vehicle_frame(20) && !oso_vehicle_frame(20)->phase);
    row("LEVEL 21 Rodeo_40 60 1 1 2 0");
    row("VEHICLE 21 34 16 22 1 0 0 0" POSE);
    frame(21,3,0,0);
    assert(oso_level_changed() && oso_vehicle_frame(21)->id==34);
    row("LEVEL 22 Rodeo_60");
    row("VEHICLE 22 34 16 22 2 1 77 2" POSE);
    frame(22,3,0,0);
    assert(oso_level_changed() && !oso_vehicle_frame(22));
    row("VEHICLE 23 15 11 14 2 1 77 2" POSE);
    frame(23,3,0,0);
    assert(oso_vehicle_frame(23)->pilot==1);
    row("LEVEL 24 Astro_00");
    row("VEHICLE 24 14 11 13 2 1 77 2" POSE);
    frame(24,3,0,0);
    assert(oso_level_changed() && oso_vehicle_frame(24)->id==14);
    row("VEHICLE 25 14 11 13 2 1 77 2" POSE);
    row("LEVEL 25 Astro_10");
    assert(!pending_vehicle.tick && !oso_vehicle_frame(24));
    frame(25,3,0,0);
    assert(oso_level_changed() && !oso_vehicle_frame(25));
    row("VEHICLE 26 14 11 13 2 1 88 2" POSE);
    frame(26,3,0,0);
    assert(oso_vehicle_frame(26)->owner==88);
    drop();
    row("ID 2");
    assert(strstr(tx,"\nVEHICLE\n") && strstr(tx,"BASELINE\n"));
    row("TOKEN %064x",3);
    row("ROSTER 3");
    row("GENERATIONS 1 4 0 0");
    row("TIMED 1");
    row("LEVEL 27 Astro_00");
    row("VEHICLE 26 14 11 13 2 1 88 2" POSE);
    frame(27,3,0,0);
    assert(!oso_vehicle_frame(27));
    row("VEHICLE 28 14 11 13 2 1 99 2" POSE);
    frame(28,3,0,0);
    assert(oso_vehicle_frame(28)->owner==99);
    oso_leave();
    assert(!oso_vehicle_frame(28));
}
#endif

int main(void)
{
    check_wire();
    check_pair();
#ifdef OSO_VEHICLE_GUEST
    check_guest();
#endif
    puts("PASS native VEHICLE");
    return 0;
}
