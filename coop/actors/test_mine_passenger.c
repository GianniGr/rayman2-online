/* M4 occurs after the boarding dialogue. Exercise a reserved outage spanning
 * the actual swap, followed by loss of the only remaining pilot. */
#define main ride_tests
#include "test_mine_ride.c"
#undef main
_Static_assert(sizeof(void *)==4,"PC x86");

static unsigned recover(unsigned seat,int down,int replacement)
{
    unsigned bit=oso_seat_bit(seat),i=seat-1;
    start(bit|2);
    uint64_t lease=oso_actor_generation(seat);
    scene=1;
    if (i) {
        guest[i].st.ucHitPoints=7;
        guest[i].st.ucHitPointsMax=21;
    }
    assert(!tick(&hero));
#ifndef P201_BASELINE
    oso_mine_boarding(connections);
#endif
    presence(2,seat,101+i);
    connections[i]=0;
    assert(!tick(&hero) && !oso_player_actor(seat));
    queue();
    assert(tick(&ship));
    scene=0;
    sample(2,102,2,0);
    assert(tick(&ship) && route(&ship)==2);
    presence(bit|2,seat,replacement ? 140 : 101+i);
    connections[i]=replacement ? 140 : 130;
    sample(seat,connections[i],1,32);
    if (i) {
        fail=seat;
        assert(tick(&ship) && route(&ship)==1);
        fail=0;
        presence(bit|2,seat,replacement ? 140 : 101+i);
    }
    assert(tick(&ship) && route(&ship)==2);
    assert((oso_actor_generation(seat)==lease)==!replacement);
    if (down) deaths=2;
    else {
        presence(bit,2,102);
        connections[1]=0;
    }
    sample(seat,connections[i],2,0);
    assert(tick(&ship));
    sample(seat,connections[i],3,8);
    assert(tick(&ship));
    if (replacement) {
        assert(!oso_mine_pilot() && route(&ship)==1);
        return 0;
    }
    int ok=oso_mine_pilot()==seat && route(&ship)==(i ? (int)seat : 0);
    if (ok && i) assert(guest[i].st.ucHitPoints==7 && guest[i].st.ucHitPointsMax==21);
    return ok;
}

static void docks(void)
{
    start(14);
    queue();
    assert(tick(&ship) && route(&ship)==2);
    for (unsigned dock=0;dock<4;dock++) {
        edge(2,3);
        assert(tick(&ship) && route(&ship)==1);
        edge(3,4);
        if (dock==0) deaths=2;
        if (dock==1) {
            presence(10,3,103);
            connections[2]=0;
        }
        assert(tick(&ship) && route(&ship)==1);
        unsigned pilot=dock ? 4 : 3;
        assert(oso_mine_snapshot_pilot()==pilot);
        ++ship.bytes[85];
        edge(4,2);
        sample(pilot,100+pilot,2+dock*3,32);
        assert(tick(&ship) && route(&ship)==1);
        sample(pilot,100+pilot,3+dock*3,0);
        assert(tick(&ship) && route(&ship)==1);
        sample(pilot,100+pilot,4+dock*3,8);
        assert(tick(&ship) && route(&ship)==(int)pilot);
    }
    scene=1;
    assert(tick(&ship) && route(&ship)==1 && oso_mine_snapshot_pilot()==4);
}

static void rotated_passenger(void)
{
    start(6);
    scene=1;
    connections[2]=120; /* already on a second socket at movie start */
    assert(!tick(&hero));
#ifndef P201_BASELINE
    oso_mine_boarding(connections);
#endif
    presence(2,3,103);
    connections[2]=0;
    assert(!tick(&hero));
    queue();
    assert(tick(&ship));
    scene=0;
    presence(6,3,103);
    connections[2]=120;
    sample(3,120,1,0);
    assert(tick(&ship));
    deaths=2;
    sample(3,120,2,0);
    assert(tick(&ship) && route(&ship)==1);
    sample(3,120,3,8);
    assert(tick(&ship) && route(&ship)==1);
    connections[2]=125;
    assert(tick(&ship) && route(&ship)==1); /* old mailbox */
    sample(3,125,1,8);
    assert(tick(&ship) && route(&ship)==1); /* held through reconnect */
    sample(3,125,2,0);
    assert(tick(&ship) && route(&ship)==1); /* release edge */
    sample(3,125,3,32);
    assert(tick(&ship));
#ifndef P201_BASELINE
    assert(route(&ship)==3 && oso_seat_key(&seats,3,32)==1);
#endif
}

int main(void)
{
    docks();
    rotated_passenger();
    unsigned recovered=0;
    for (unsigned i=1;i<=4;i++) if (i!=2) for (int down=0;down<2;down++) {
        recovered+=recover(i,down,0);
        recover(i,down,1);
    }
    printf("Reserved across M4, P2 down/drop: steering recovered %u/6; replacements rejected 6/6\n",recovered);
    oso_seats_close(&seats);
    return recovered!=6;
}
