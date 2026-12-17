#include <assert.h>
#include "oso_seats.h"

typedef struct { float xX,xY,xZ; } MTH3D_tdstVector;
typedef struct {
    MTH3D_tdstVector pos;
    void *sector;
    unsigned long tick;
    unsigned hp;
} OsoStand;
static int oso_stand_valid(const MTH3D_tdstVector *pos)
{
    return pos->xX>=-100000 && pos->xX<=100000;
}
static double oso_cp_distance(MTH3D_tdstVector a,MTH3D_tdstVector b)
{
    double x=a.xX-b.xX,y=a.xY-b.xY,z=a.xZ-b.xZ;
    return x*x+y*y+z*z;
}
#define OSO_JOIN_FLOOR_TEST
#include "oso_join_placement.h"

static void test_airborne_join(void)
{
    int sector=1,other=2;
    OsoStand floor[90]={0};
    MTH3D_tdstVector jump={10,20,4};
    /* A three-step takeoff spanning the history ring boundary. */
    for (unsigned long t=89;t<=91;t++)
        floor[t%90]=(OsoStand){{10,20,0},&sector,t,12};
    assert(oso_join_floor(floor,104,&sector,12,jump)==floor+1);
    assert(!oso_join_floor(floor,104,&other,12,jump));
    assert(!oso_join_floor(floor,104,&sector,11,jump));
    assert(!oso_join_floor(floor,152,&sector,12,jump));
    assert(!oso_join_floor(floor,104,&sector,12,(MTH3D_tdstVector){20,20,4}));
    floor[0].pos.xX=15;
    assert(!oso_join_floor(floor,104,&sector,12,jump));
    floor[0].pos.xX=10;
    floor[0].tick=0;
    assert(!oso_join_floor(floor,104,&sector,12,jump));
    floor[0].tick=90;
    /* Don't search past a more recent, unverified landing. */
    floor[8]=(OsoStand){{10,20,0},&other,98,12};
    assert(!oso_join_floor(floor,104,&sector,12,jump));
}

typedef struct {
    int hero, clone[4];
    unsigned live, drops, fail;
} Pool;

static void *spawn(void *ctx, unsigned seat, uint64_t lease)
{
    Pool *p = ctx;
    unsigned b = oso_seat_bit(seat);
    assert(b && lease && !(p->live & b));
    if (seat == p->fail) return NULL;
    p->live |= b;
    return &p->clone[seat - 1];
}

static void drop(void *ctx, unsigned seat, void *actor)
{
    Pool *p = ctx;
    unsigned b = oso_seat_bit(seat);
    assert((p->live & b) && actor == &p->clone[seat - 1]);
    p->live &= ~b;
    ++p->drops;
}

int main(void)
{
    test_airborne_join();
    Pool p = {0};
    OsoSeatOps ops = {&p, spawn, drop};
    OsoSeats s = {0};
    {
        uint64_t serial=2;
        OsoSeatFrame held={7,1,1,{1,2,0,0},3,3,0,{0}};
        assert(oso_seats_open(&s,ops,&p.hero,1,1,7,1));
        oso_host_presence(&s,1,0,9,3,&serial);
        assert(oso_seats_apply(&s,&held)==1);
        assert(!oso_joined_now(&s,2)); /* Initial party */
        oso_host_presence(&s,1,9,9,1,&serial);
        held.occupied=held.ready=1;
        held.lease[1]=0;
        ++held.tick;
        assert(oso_seats_apply(&s,&held)==1 && !p.live && s.reserved[1]==2);
        /* A full pool during reconnect must not consume the reservation. */
        oso_host_presence(&s,1,9,9,3,&serial);
        held.occupied=held.ready=3;
        held.lease[1]=s.slot[1].lease;
        p.fail=2;
        ++held.tick;
        assert(oso_seats_apply(&s,&held)==-2 && !s.slot[1].actor);
        oso_host_presence(&s,1,9,9,3,&serial);
        held.lease[1]=s.slot[1].lease;
        p.fail=0;
        ++held.tick;
        assert(oso_seats_apply(&s,&held)==1 && s.slot[1].lease==2);
        assert(!oso_joined_now(&s,2)); /* Reconnect */
        oso_host_presence(&s,1,9,9,3,&serial);
        assert(!s.reserved[1] && p.live==2 && serial==2);
        oso_host_presence(&s,2,0,11,7,&serial);
        assert(!oso_joined_now(&s,0)); /* Delayed allocation */
        assert(oso_joined_now(&s,6)==4);
        assert(!oso_joined_now(&s,4)); /* Rebuild */
        oso_host_presence(&s,1,9,12,7,&serial);
        assert(oso_joined_now(&s,2)==2); /* New owner */
        oso_host_presence(&s,3,0,13,15,&serial);
        oso_host_presence(&s,3,13,0,7,&serial);
        assert(!oso_joined_now(&s,8)); /* Disconnected before allocation */
        oso_seats_close(&s);
    }
    assert(!oso_seat_bit(0) && !oso_seat_bit(5));
    for (unsigned local = 1; local <= 4; ++local) {
        for (unsigned mask = 1; mask <= 15; ++mask) {
            unsigned bit = oso_seat_bit(local);
            if (!(mask & bit)) continue;
            OsoSeatFrame f = {0};
            f.occupied = f.ready = mask;
            for (unsigned i = 0; i < 4; ++i)
                if (mask & (1u << i)) f.lease[i] = i + 1;
            assert(oso_seats_open(&s, ops, &p.hero, local, local, 0, 0));
            assert(oso_seats_apply(&s, &f) == 1);
            assert(p.live == (mask & ~bit));
            for (unsigned n = 1; n <= 4; ++n) {
                void *want = n == local ? &p.hero : &p.clone[n - 1];
                if (!(mask & oso_seat_bit(n))) want = NULL;
                assert(oso_seat_actor(&s, n) == want);
            }
            oso_seats_close(&s);
            assert(!p.live);
        }
    }

    OsoSeatFrame f = {7, 3, 10, {1,2,3,4}, 15, 15, 0, {1,2,16,32}};
    assert(oso_seats_open(&s, ops, &p.hero, 3, 3, 7, 3));
    p.fail = 4;
    assert(oso_seats_apply(&s, &f) == -2 && !p.live);
    assert(!oso_seat_actor(&s, 3));
    p.fail = 0;
    ++f.tick;
    assert(oso_seats_apply(&s, &f) == 1);
    assert(oso_seat_key(&s, 3, 16) == 1 && oso_seat_key(&s, 4, 16) == -2);
    assert(oso_seats_apply(&s, &f) == 0);
    ++f.tick;
    f.dead = 4;
    f.ready = 13;
    assert(oso_seats_apply(&s, &f) == 1);
    assert(oso_seat_key(&s, 3, 16) == -1 && oso_seat_key(&s, 2, 2) == -1);
    assert(oso_seat_key(&s, 4, 32) == 2 && p.live == 11);
    ++f.tick;
    f.lease[3] = 5;
    f.lease[0] = 0;
    f.occupied = 14;
    f.ready = 12;
    unsigned before = p.drops;
    assert(oso_seats_apply(&s, &f) == 1);
    assert(p.drops == before + 2 && p.live == 10);
    assert(oso_seat_key(&s, 4, 32) == 1);
    ++f.tick;
    f.revision = 2;
    assert(oso_seats_apply(&s, &f) == 0);
    f.revision = 3;
    f.keys[3] = 32768;
    assert(oso_seats_apply(&s, &f) == 0 && p.live == 10);
    f.keys[3] = 32767;
    assert(oso_seats_apply(&s, &f) == 1);
    assert(oso_seat_key(&s, 4, 16384) == 1 && oso_seat_key(&s, 4, 128) == 1);
    assert(oso_seat_key(&s, 4, 32768) == -2);
    ++f.tick;
    f.keys[3] = 0;
    /* A failed refresh cannot displace the local player. The first
       replacement in a failed batch keeps its HP for retry as well. */
    oso_seat_refresh(&s, 1, 3, 12);
    oso_seat_refresh(&s, 3, 7, 18);
    p.fail = 4;
    assert(oso_seats_apply(&s,&f) == -2 && !p.live);
    assert(oso_seat_actor(&s,3) == &p.hero && s.slot[1].restore_hp == 3);
    assert(s.slot[3].restore_hp == 7 && s.slot[3].lease == 5);
    p.fail = 0;
    ++f.tick;
    f.lease[3] = 9;
    assert(oso_seats_apply(&s,&f) == 1 && p.live == 10);
    assert(s.slot[1].restore_hp == 3 && s.slot[1].restore_max == 12);
    assert(!s.slot[3].restore_hp && !s.slot[3].restore_max);
    ++f.tick;
    oso_seat_refresh(&s, 3, 5, 12);
    p.fail = 4;
    assert(oso_seats_apply(&s,&f) == -2 && p.live == 2);
    assert(oso_seat_actor(&s,2) == &p.clone[1]);
    ++f.tick;
    f.lease[2] = 6;
    assert(oso_seats_apply(&s, &f) == -1 && !p.live && !s.hero);
    oso_seats_close(&s);
    return 0;
}
