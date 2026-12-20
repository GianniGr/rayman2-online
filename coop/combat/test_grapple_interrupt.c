/* Host authority + real reserved seat lifecycle, offline. The interpreter
 * boundary is the Lum's HitByCollider and linked DSG 59 / 9 reads. */
#include "../actors/oso_actor_io.h"
#define main stock_authority
#include "test_authority.c"
#undef main

static Obj lum;
static OsoSeats seats;
static uint64_t counter;
static int mail,failures;
enum { LOST, PENDING, RELEASE_FIRST, RESERVED, REPLACED, SPECTATOR };

static void *spawn(void *ctx,unsigned seat,uint64_t lease)
{
    assert(ctx==heroes && lease);
    return heroes+seat-1; /* exercise identical address on reallocation */
}

static void drop(void *ctx,unsigned seat,void *actor)
{
    assert(ctx==heroes && actor==heroes+seat-1);
}

static void presence(unsigned ready)
{
    OsoSeatFrame f;
    oso_actor_frame(&f,&seats,ready,0,&counter);
    assert(oso_seats_apply(&seats,&f)==1);
    connected=ready;
    for (int i=0;i<4;i++) {
        oso_native.slot[i].lease=seats.slot[i].lease;
        assert(oso_player_actor(i+1)==oso_seat_actor(&seats,i+1));
    }
}

static void contact(int n,int i,unsigned previous)
{
    shots[n]=(Obj){C_AlwaysObjectType+n,0,0,1,GAM_C_CustBitProjectile};
    creators[n]=heroes+i;
    phase=2;
    oso_record_generator(n,shots+n,creators[n]);
    assert(oso_grapple_gate(shots+n,heroes)==heroes+i);
    assert(oso_impact_write(shots+n,&lum,&mail,previous,10));
}

static void launch(int n,int i)
{
    contact(n,i,0);
}

static void swing_on(int i,int consumed,int slot,const char *map,int uid)
{
    OsoSeatOps ops={heroes,spawn,drop};
    oso_combat_reset();
    memset(oso_shots,0,sizeof oso_shots);
    seats=(OsoSeats){0};
    counter=111;
    assert(oso_seats_open(&seats,ops,heroes,1,counter,1,1));
    participants=15;
    dead=oso_new_deaths=client=paused=scene=0;
    encounter=OSO_FREE_PLAY;
    for (int j=0;j<4;j++) heroes[j]=(Obj){0,0,0,5,0,GAM_C_Active};
    presence(15);
    family_name="projectiles";
    model_name="Alw_Projectile_";
    strcpy(g_stEngineStructure.szLevelName,map);
    /* test_authority labels 50/51 as Lums/BNT_grappinable. */
    lum=(Obj){uid-1,50,51,0,0x201021u|GAM_C_CustBitOutOfVisibility,GAM_C_Active};
    GAM_g_ulEngineTrameNumber=100;
    anchor_reflex=1;
    launch(slot,i);
    phase=4;
    assert(oso_grapple_due(&lum));
    phase=3;
    if (consumed) {
        assert(oso_impact_consume(&lum,&mail,10));
        assert(oso_grapple_anchor(&lum,heroes,59)==heroes+i);
    }
    anchor_reflex=2;
    assert(oso_grapple_due(&lum));
    if (consumed) assert(oso_grapple_anchor(&lum,heroes,9)==heroes+i);
}

static void swing(int i,int consumed)
{
    swing_on(i,consumed,0,"Learn_60",42);
}

static int interrupt(int i,int how)
{
    unsigned bit=1u<<i;
    uint64_t lease=oso_damage_lease(i+1);
    int vacant=0;
    if (how==RESERVED || how==REPLACED) {
        oso_host_presence(&seats,i,77,77,15^bit,&counter);
        presence(15^bit);
        assert(!oso_player_actor(i+1) && seats.reserved[i]==lease);
    } else if (how==SPECTATOR) participants^=bit;
    else if (how==PENDING) oso_new_deaths=bit;
    else dead=bit;
    if (how==RELEASE_FIRST) oso_forget_generator(0);
    else {
        oso_expire_generators();
        retired=NULL;
        oso_combat_react(shots);
        assert(retired==shots);
        oso_forget_generator(0);
    }
    if (how==RESERVED || how==REPLACED) {
        vacant=oso_grapple_due(&lum);
        ++GAM_g_ulEngineTrameNumber;
        oso_host_presence(&seats,i,77,how==RESERVED ? 77 : 88,15,&counter);
        presence(15);
        assert((lease==oso_damage_lease(i+1))==(how==RESERVED));
    }
    assert(!oso_direct_serial(shots,0));
    return vacant;
}

static void retry(int i,int how)
{
    int next=i==3 ? 1 : i+1;
    swing(i,1);
    ++GAM_g_ulEngineTrameNumber;
    int admitted=interrupt(i,how);
    assert(!oso_grapple_anchor(&lum,heroes,9));
    /* I1 sets brain frequency 3. R2's If2 tests on every other brain
     * turn. Start just after the previous test, with P1 looking away. */
    for (;GAM_g_ulEngineTrameNumber<=106;++GAM_g_ulEngineTrameNumber) {
        if (oso_grapple_due(&lum) && ++admitted==6) {
            assert(!oso_grapple_anchor(&lum,heroes,9));
            anchor_reflex=1; /* native Not(Equal(linked d9,20)) */
            assert(!oso_grapple_due(&lum));
        }
    }
    assert(!oso_grapple_due(&lum));
    launch(0,next);
    phase=3;
    assert(oso_grapple_due(&lum));
    if (anchor_reflex==2) {
        /* Even the next guest's swing now goes to the OLD hold test;
         * the only native rule delivering the new parameters is R1. */
        assert(oso_grapple_anchor(&lum,heroes,9)==heroes+next);
        printf("BLOCK P%d case=%d: %d/6 ticks; R2 reads P%d, R1 not reached\n",
               i+1,how,admitted,next+1);
        ++failures;
        return;
    }
    assert(oso_impact_consume(&lum,&mail,10));
    assert(oso_grapple_anchor(&lum,heroes,59)==heroes+next);
}

static void guards(int how)
{
    swing(1,1);
    interrupt(1,how);
    assert(oso_grapple_due(&lum));
    assert(!oso_grapple_due(&enemy));
    paused=1; assert(!oso_grapple_due(&lum)); paused=0;
    scene=1; assert(!oso_grapple_due(&lum)); scene=0;
    client=1; assert(!oso_grapple_due(&lum)); client=0;
    encounter=OSO_SCRIPTED_PART; assert(!oso_grapple_due(&lum)); encounter=OSO_FREE_PLAY;
    participants=2; assert(!oso_grapple_due(&lum)); participants=15;
    ++lum.otObjectPersonalType; assert(!oso_grapple_due(&lum)); --lum.otObjectPersonalType;
    ++lum.otObjectModelType; assert(!oso_grapple_due(&lum)); --lum.otObjectModelType;
    lum.ucMiscFlags|=GAM_C_DesactivateAtAll; assert(!oso_grapple_due(&lum));
    lum.ucMiscFlags=GAM_C_Active;
    anchor_reflex=1; assert(!oso_grapple_due(&lum)); anchor_reflex=2;
    ++oso_native.slot[1].lease; assert(!oso_grapple_due(&lum)); --oso_native.slot[1].lease;
    GAM_g_ulEngineTrameNumber=107;
    assert(!oso_grapple_due(&lum));
    swing(1,1);
    interrupt(1,how);
    oso_record_generator(0,shots,creators[0]);
    assert(!oso_grapple_due(&lum) && !oso_grapple_anchor(&lum,heroes,9));
    swing(1,1);
    interrupt(1,how);
    creators[0]=heroes+2;
    oso_record_generator(0,shots,creators[0]);
    assert(oso_direct_owner(shots,0)==3);
    assert(!oso_grapple_due(&lum) && !oso_grapple_anchor(&lum,heroes,9));
    swing(1,1);
    interrupt(1,how);
    oso_combat_reset();
    assert(!oso_grapple_due(&lum));
    swing(1,0); /* phase 3 alone does not prove a consumed native hit */
    interrupt(1,how);
    assert(!oso_grapple_due(&lum));
    swing(1,1);
    launch(1,0); /* P1 also attached; do not manufacture a release */
    phase=3;
    interrupt(1,how);
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes && !oso_grapple_due(&lum));
}

/* A lower seat is still in flight when the next guest hits this Lum.
 * The native priority-10 mailbox contains the latter guest's shot. */
static void competing_contact(int lower,int writer)
{
    swing(lower,0);
    anchor_reflex=1;
    launch(1,writer);
    /* test_authority supplies separate phases 2 and 3 for slots 0 and 1. */
    rebound_test=1;
    assert(oso_impact_consume(&lum,&mail,10));
    assert(oso_grapple_anchor(&lum,heroes,59)==heroes+writer);
    anchor_reflex=2;
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes+writer);
    dead=1u<<writer;
    oso_expire_generators();
    oso_forget_generator(1);
    assert(!oso_grapple_anchor(&lum,heroes,9));
    assert(!oso_grapples[lower].consumed);
    if (!oso_grapple_due(&lum)) {
        printf("BLOCK writer P%d behind P%d\n",writer+1,lower+1);
        ++failures;
    } else assert(oso_grapples[writer].consumed);
    rebound_test=0;
}

/* The second contact waits in the mailbox while R2 polls the last
 * remaining swinger. Only the FIRST player had an R1 acknowledgement. */
static void overlap(int i,const char *map,int uid,int poll)
{
    int first=i==3 ? 1 : i+1;
    swing_on(first,1,1,map,uid);
    GAM_g_ulEngineTrameNumber=114;
    launch(0,i);
    phase=3;
    GAM_g_ulEngineTrameNumber=150;
    oso_forget_generator(1);
    GAM_g_ulEngineTrameNumber=160;
    assert(oso_grapple_due(&lum));
    if (poll) assert(oso_grapple_anchor(&lum,heroes,9)==heroes+i);
    assert(oso_grapples[i].swung && !oso_grapples[i].consumed);
    ++GAM_g_ulEngineTrameNumber;
}

static void queued_retry(int i,const char *map,int uid,int next)
{
    overlap(i,map,uid,1);
    int admitted=interrupt(i,RESERVED);
    assert(admitted==1);
    for (;GAM_g_ulEngineTrameNumber<=167;++GAM_g_ulEngineTrameNumber) {
        if (oso_grapple_due(&lum) && ++admitted==6) {
            assert(!oso_grapple_anchor(&lum,heroes,9));
            anchor_reflex=1;
            assert(!oso_grapple_due(&lum));
        }
    }
    GAM_g_ulEngineTrameNumber=190;
    if (anchor_reflex==1)
        assert(!oso_impact_consume(&lum,&mail,10)); /* reject queued stale hit */
    contact(0,next,anchor_reflex==2 ? 10 : 0);
    phase=3;
    assert(oso_grapple_due(&lum));
    if (anchor_reflex==2) {
        assert(oso_grapple_anchor(&lum,heroes,9)==heroes+next);
        printf("BLOCK queued %s #%d P%d: %d/6 ticks, old R2 reads P%d\n",
               map,uid,i+1,admitted,next+1);
        ++failures;
        return;
    }
    assert(oso_impact_consume(&lum,&mail,10));
    assert(oso_grapple_anchor(&lum,heroes,59)==heroes+next);
}

static void unconfirmed_handoff(void)
{
    swing_on(1,1,1,"Learn_60",42);
    launch(0,2);
    phase=3;
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes+2); /* two live shots */
    dead=2;
    oso_expire_generators();
    oso_forget_generator(1);
    assert(oso_grapple_due(&lum)); /* visibility probes P3 alone */
    GAM_g_ulEngineTrameNumber+=10;
    interrupt(2,RESERVED);
    assert(!oso_grapple_due(&lum));
}

int main(void)
{
    static const struct { const char *map; int uid; } anchors[]={
        {"Learn_60",42},{"Vulca_20",59},{"Vulca_20",60},{"Helic_30",22},{"Helic_30",23}
    };
    for (unsigned k=0;k<sizeof anchors/sizeof *anchors;++k)
        for (int i=1;i<=3;++i) {
            queued_retry(i,anchors[k].map,anchors[k].uid,i);
            queued_retry(i,anchors[k].map,anchors[k].uid,i==1 ? 3 : i-1);
        }
    unconfirmed_handoff();
    overlap(1,"Learn_60",42,0); /* phase 3 alone is not a native hold read */
    interrupt(1,RESERVED);
    assert(!oso_grapple_due(&lum));
    overlap(1,"Learn_60",42,1);
    interrupt(1,REPLACED);
    assert(!oso_grapple_due(&lum));
    for (int lower=1;lower<3;++lower)
        for (int writer=lower+1;writer<4;++writer)
            competing_contact(lower,writer);
    for (int i=1;i<4;i++) {
        for (int how=LOST;how<=RESERVED;how++) retry(i,how);
        swing(i,1); interrupt(i,REPLACED); assert(!oso_grapple_due(&lum));
        swing(i,1); interrupt(i,SPECTATOR); assert(!oso_grapple_due(&lum));
    }
    if (failures) return 1;
    overlap(2,"Learn_60",42,1);
    interrupt(2,LOST);
    assert(oso_grapple_due(&lum));
    GAM_g_ulEngineTrameNumber+=7;
    assert(!oso_grapple_due(&lum));
    overlap(3,"Learn_60",42,1);
    interrupt(3,RESERVED);
    oso_record_generator(0,shots,creators[0]);
    assert(!oso_grapple_due(&lum));
    guards(LOST);
    guards(RESERVED);
    swing(2,1);
    GAM_g_ulEngineTrameNumber=0xfffffffdul;
    dead=4;
    oso_expire_generators();
    assert(oso_grapple_due(&lum));
    GAM_g_ulEngineTrameNumber=2;
    oso_forget_generator(0);
    GAM_g_ulEngineTrameNumber=3;
    assert(oso_grapple_due(&lum));
    GAM_g_ulEngineTrameNumber=4;
    assert(!oso_grapple_due(&lum));
    puts("PASS grapple interruptions: P2-P4 death, pending, teardown, reserved return, reuse, vetoes and 30 queued retries");
    return 0;
}
