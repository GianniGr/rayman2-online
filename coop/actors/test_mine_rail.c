/* Exercise the installed ride and loss adapters in one host traversal.
 * The engine, collision event and relay samples are simulated. */
#define main mine_loss_suite
#include "test_mine_loss.c"
#undef main
_Static_assert(sizeof(void *)==4,"PC x86");

/* P1 or P2 is flying with P3 aboard, one native hit from a crash. */
static void riding(unsigned pilot,unsigned hp)
{
    setup(pilot,hp,1);
    ship.st.ucHitPoints=6;
    ship.bytes[86]=54;
    memset(ship.bytes+72,0,4);
    init(&other,65538,0,0,46,523,115,2);
    other.st.ucMiscFlags|=GAM_C_Always;
    other.st.ucHitPoints=7;
    if (pilot==1) hero.hNextBrotherDyn=&other;
    else guest.hNextBrotherDyn=&other;
    seats.ops.spawn=transit_spawn;
    seats.ops.drop=transit_drop;
    seats.localLease=seats.slot[0].lease=pilot==1 ? 201 : 200;
    seats.slot[2].actor=&other;
    seats.slot[2].lease=oso_mine.lease[2]=202;
    owner[2-pilot]=owner[3]=0;
    owner[2]=oso_mine.owner[2]=oso_mine.connection[2]=120;
    roster=combat=oso_seat_bit(pilot)|4u;
}

/* Always.c: presence, prepare, allocation, restore, applied. Only the
 * enabled seat contributes an applied sample; lockouts still poll keys. */
static int step(unsigned active,unsigned long socket3,unsigned keys)
{
    OsoSeatFrame f;
    OsoInputAge applied[4]={0};
    unsigned long gen[4]={active&1 ? 119 : 0,active&2 ? 119 : 0,socket3,0};
    ++FRAME;
    NOW+=16;
    assert(oso_mine_template(&seats,&ship)==&hero);
    roster=combat=active;
    for (unsigned i=0;i<4;i++)
        oso_host_presence(&seats,i,owner[i],owner[i],active,&serial);
    oso_actor_frame(&f,&seats,active|1u,0,&serial);
    assert(oso_mine_prepare(&seats,&f));
    f.keys[2]=keys;
    assert(oso_seats_apply(&seats,&f)==1);
    for (unsigned i=1;i<3;i++) {
        OsoSeat *p=seats.slot+i;
        if (p->actor && (f.ready&(1u<<i)) && p->current==f.keys[i])
            applied[i]=(OsoInputAge){FRAME,gen[i],0,1,1,1,f.keys[i],0};
        if (p->actor && p->restore_hp) {
            oso_std(p->actor)->ucHitPoints=p->restore_hp;
            oso_std(p->actor)->ucHitPointsMax=p->restore_max;
            p->restore_hp=p->restore_max=0;
        }
    }
    OsoInputAge primary={FRAME,gen[0],0,1,1,1,0,0};
    oso_mine_applied(&primary,applied,gen);
    assert(oso_mine_vehicle()==&ship);
    return oso_mine_route(&ship,0);
}

static void approach(unsigned rail,unsigned hp)
{
    riding(2,hp);
    assert(step(6,120,0)==2);
    if (rail) {
        ship.st.ulCustomBits=1ul<<(rail==3 ? 27 : 28);
        assert(oso_mine_route(&ship,0)==1);
        edge(2,rail);
    }
    assert(step(2,0,0)==(rail ? 1 : 2));
    assert(!oso_player_actor(3) && seats.reserved[2]==202 && oso_mine_snapshot_pilot()==2);
    if (rail==3) {
        ship.st.ulCustomBits=0;
        edge(3,4);
        assert(step(2,0,0)==1 && !oso_mine_pilot());
    }
}

static void release_rail(unsigned rail)
{
    if (!rail) return;
    ship.st.ulCustomBits=0;
    if (rail==3) ++ship.bytes[85];
    edge(rail==3 ? 4 : 7,2);
    assert(oso_mine_route(&ship,0)==1);
}

/* The pilot departs on the exact poll that restores P3. I2r2 M10
 * can enter I5 before M3 even when the borrowed pad is neutral. */
static int impact(unsigned rail,unsigned hp)
{
    approach(rail,hp);
    release_rail(rail);
    assert(step(4,130,40)==1 && !oso_mine.authorized);
    assert(oso_player_actor(3)==&returned && returned.st.ucHitPoints==7);
    int occupied=oso_mine_snapshot_pilot()==3;
    ship.st.ucHitPoints=0;
    ship.bytes[86]=60;
    memcpy(ship.bytes+72,&NOW,4);
    crash();
    swap(hand+5);
    delay_start();
    install();
    NOW+=200;
    FRAME+=12;
    assert(oso_mine.phase==OSO_MINE_LANDING && !oso_mine_pilot());
    int accepted=hp>3 ? placement() : plain();
    assert(!placement() && !plain());
    assert(accepted==occupied);
    return accepted;
}

static int controls(unsigned rail)
{
    approach(rail,4);
    assert(step(4,130,40)==1 && !oso_mine.authorized);
    int occupied=oso_mine_snapshot_pilot()==3;
    if (rail) assert(!oso_mine_pilot());
    release_rail(rail);
    assert(step(4,130,40)==1 && oso_mine_snapshot_pilot()==3);
    assert(step(4,130,0)==1); /* swallow old release */
    assert(step(4,130,40)==3 && oso_seat_key(&seats,3,32)==1);
    return occupied;
}

/* Interrupt each side of the claim, wait and release. P3 never left,
 * so a single pilot drop must not need a new socket or a second poll. */
static void interrupt(unsigned pilot,unsigned rail,unsigned drop_at)
{
    unsigned both=oso_seat_bit(pilot)|4u;
    riding(pilot,4);
    assert(step(both,120,0)==(pilot==1 ? 0 : 2));
    ship.st.ulCustomBits=1ul<<(rail==3 ? 27 : 28);
    assert(oso_mine_route(&ship,0)==1);
    unsigned locks=rail==3 ? 3 : 2;
    for (unsigned t=0;t<locks;t++) {
        assert(step(t<drop_at ? both : 4,120,40)==1 && !oso_mine_pilot());
        assert(oso_mine_snapshot_pilot()==(t<drop_at ? pilot : 3));
        if (!t) edge(2,rail);
        else if (rail==3 && t==1) {
            ship.st.ulCustomBits=0;
            edge(3,4);
        }
    }
    release_rail(rail);
    assert(step(4,120,40)==1 && oso_mine_snapshot_pilot()==3);
    assert(step(4,120,0)==1);
    assert(step(4,120,40)==3 && oso_seat_key(&seats,3,32)==1);
}

int main(void)
{
    unsigned rails[]={0,3,7},callbacks=0,successors=0;
    for (unsigned pilot=1;pilot<=2;pilot++) {
        for (unsigned t=0;t<=3;t++) interrupt(pilot,3,t);
        for (unsigned t=0;t<=2;t++) interrupt(pilot,7,t);
    }
    puts("P1/P2 disconnect with P3 aboard: dock and turn lock/release 14/14");
    for (unsigned i=0;i<3;i++) {
        successors+=controls(rails[i]);
        for (unsigned hp=3;hp<=4;hp++) callbacks+=impact(rails[i],hp);
    }
    approach(7,4);
    assert(step(6,130,40)==1 && oso_mine_snapshot_pilot()==2); /* no preemption */
    release_rail(7);
    assert(step(6,130,40)==2);
    for (unsigned i=0;i<5;i++) {
        approach(0,4);
        if (i==2) dead=4;
        if (i==3) ++seats.reserved[2];
        if (i==4) {
            oso_host_presence(&seats,2,120,140,4,&serial);
            owner[2]=140;
        }
        assert(step(4,i==0 ? 120 : i==1 ? 0 : i==4 ? 140 : 130,0)==1);
        assert(!oso_mine_snapshot_pilot() && !oso_mine.authorized);
    }
    printf("Mine flight/dock/turn: same-frame successors %u/3; P79/P92 %u/6; "
           "rearm 3/3; invalid returns rejected 5/5\n",successors,callbacks);
    return successors!=3 || callbacks!=6;
}
