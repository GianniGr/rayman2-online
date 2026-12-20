/* x86 callback test, using the existing synthetic engine and real owner pool. */
#define OSO_DRIVER_PAD_H
static unsigned long oso_socket_generation[4]={1,2,3,4};
#define main stock_authority
#include "test_authority.c"
#undef main

static Obj actor;
static struct { unsigned priority,type; double real; } box;
static unsigned failures;
#define CHECK(expr) do { if (!(expr)) { ++failures; \
    printf("FAIL #%d line %d: %s\n",actor.otObjectPersonalType+1,__LINE__,#expr); } } while (0)

static void setup(int id)
{
    connected=participants=15;
    client=scene=paused=dead=oso_new_deaths=0;
    terminal=NULL;
    test_players="4";
    encounter=OSO_FREE_PLAY;
    strcpy(g_stEngineStructure.szLevelName,"Morb_20");
    oso_combat_reset();
    memset(&box,0,sizeof box);
    phase=id==16 ? 9 : 2;
    if (id==16) {
        family_name="Clark"; model_name="SUN_Clarky";
        actor=(Obj){15,13,15,5,0,GAM_C_Active,75};
    } else if (id==37) {
        family_name="Cage"; model_name="ARG_CageLums";
        actor=(Obj){36,25,27,2,1ul<<28,GAM_C_Active};
        assert(oso_rescue_key("Morb_20",37,25,27)==916);
    } else {
        family_name="interrupteur"; model_name="OLD_interrupteu";
        actor=(Obj){id-1,20,22,0,0,GAM_C_Active};
    }
    for (int i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=10;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=5000+i;
    }
    oso_expire_generators(); /* driver snapshot after roster sync, before AI */
    for (int i=0;i<2;i++) {
        shots[i]=(Obj){C_AlwaysObjectType+i,5,5,1,GAM_C_CustBitProjectile};
        creators[i]=heroes+2*i+1;
        oso_record_generator(i,shots+i,creators[i]);
    }
}

/* PC mask-1 probe: all three setters use >= priority. Release is normal. */
enum { TYPE=1, VECTOR=2, REAL=4, FULL=7 };
static int contact(int i,unsigned fields,int amount)
{
    unsigned written=0;
    for (unsigned field=TYPE;field<=REAL;field<<=1) {
        if (!(fields&field) || !oso_impact_write(shots+i,&actor,&box,box.priority,10)) continue;
        box.priority=10;
        written|=field;
        if (field==TYPE) {
            box.type=0;
            oso_rhop_type(&actor,&box,0);
        }
        if (field==REAL) {
            box.real=amount;
            oso_impact_field(&actor,&box,10,0,box.real);
        }
    }
    oso_forget_generator(i);
    return (int)written;
}

static int poll(void)
{
    int hit=box.priority && oso_impact_consume(&actor,&box,box.priority);
    box.priority=0; /* AI/Cond.c drains even a vetoed C66 */
    return hit;
}

static int press(void)
{
    unsigned vis=GAM_C_CustBitOutOfVisibility;
    return poll() && (oso_switch_visible(&actor,&actor,vis) || !(actor.ulCustomBits&vis));
}

static void lose(int seat,int how)
{
    unsigned bit=1u<<(seat-1);
    ++GAM_g_ulEngineTrameNumber;
    switch (how) {
    case 0: connected&=~bit; oso_expire_generators(); connected|=bit; break;
    case 1: ++oso_native.slot[seat-1].lease; break;
    case 2: participants&=~bit; break;
    case 3: oso_new_deaths|=bit; break;
    case 4: terminal=heroes+seat-1; break;
    case 5: dead|=bit; oso_expire_generators(); dead=0; break;
    case 6: heroes[seat-1].ucHitPoints=0; break;
    case 7: /* A reservation can turn over entirely between presence reads. */
        oso_socket_generation[seat-1]+=10;
        oso_expire_generators();
        break;
    }
}

static void switches(int id,int how)
{
    setup(id);
    assert(contact(0,FULL,1)==FULL);
    lose(2,how);
    CHECK(!press()); /* a visible OLD button needs no sight override */
    assert(!poll());
    assert(contact(1,FULL,1)==FULL && press());

    setup(id);
    actor.ulCustomBits|=GAM_C_CustBitOutOfVisibility;
    assert(contact(0,FULL,1)==FULL);
    lose(4,how);
    CHECK(!contact(1,FULL,2));
    CHECK(press()); /* a late dead P4 cannot erase P2's sight */

    setup(id);
    actor.ulCustomBits|=GAM_C_CustBitOutOfVisibility;
    assert(contact(0,FULL,1)==FULL);
    lose(2,how);
    assert(contact(1,FULL,1)==FULL);
    CHECK(press()); /* surviving P4 while expired P2 priority is still set */
    assert(!oso_switch_visible(&actor,&actor,GAM_C_CustBitOutOfVisibility));
}

static void rescue(int how)
{
    setup(37);
    assert(contact(0,FULL,2)==FULL && oso_cage_shooter(&actor)==2);
    lose(2,how);
    CHECK(!oso_cage_shooter(&actor));
    CHECK(!poll()); /* real[0] alone is enough for I2r3's two-point break */
    assert(contact(1,FULL,2)==FULL && oso_cage_shooter(&actor)==4 && poll());

    setup(37);
    assert(contact(0,FULL,1)==FULL);
    lose(4,how);
    CHECK(!contact(1,FULL,2));
    CHECK(oso_cage_shooter(&actor)==2 && box.real==1);
    assert(poll());

    setup(37);
    assert(contact(0,FULL,1)==FULL);
    lose(2,how);
    assert(contact(1,FULL,2)==FULL);
    CHECK(oso_cage_shooter(&actor)==4);
    assert(box.real==2 && poll() && !oso_cage_shooter(&actor));
}

/* I9r1 with native timer already satisfied. */
static int subtract_polled(void)
{
    unsigned amount=(unsigned)box.real*5;
    int token;
    assert(phase==9 && !box.type);
    oso_operand_begin(&actor);
    oso_operand_read(&actor,&box,0,box.real);
    token=oso_operand_end(&actor,&actor,amount,oso_combat_begin(&actor,&actor,1,amount));
    assert(token>=0);
    actor.ucHitPoints=amount>=actor.ucHitPoints ? 0 : actor.ucHitPoints-amount;
    oso_combat_end(&actor,token);
    return damage_code(token);
}

static int subtract(void)
{
    assert(poll());
    return subtract_polled();
}

static void shooting(int how)
{
    uint64_t before;
    setup(16);
    assert(contact(0,FULL,2)==FULL);
    lose(2,how);
    CHECK(!poll() && actor.ucHitPoints==5);

    setup(16);
    assert(contact(0,FULL,2)==FULL);
    lose(2,how);
    before=oso_combat_kills(4);
    assert(contact(1,FULL,1)==FULL && box.real==1);
    CHECK(subtract()==1+8*OSO_CAUSE_GENERATOR+4);
    CHECK(!actor.ucHitPoints && oso_combat_kills(4)==before+1);

    setup(16);
    assert(contact(0,FULL,2)==FULL);
    lose(2,how);
    assert(contact(1,FULL,1)==FULL);
    lose(4,how);
    CHECK(!poll()); /* the replacement itself expired */
}

static void controls(void)
{
    setup(28); /* different OLD switch: entrance */
    assert(contact(0,FULL,1)==FULL);
    lose(2,1);
    assert(press());
    setup(25);
    assert(contact(0,FULL,1)==FULL);
    lose(2,1);
    strcpy(g_stEngineStructure.szLevelName,"Morb_10");
    assert(press());
    setup(26);
    assert(contact(0,FULL,1)==FULL);
    lose(2,1);
    assert(oso_impact_consume(&actor,&actor,10)); /* another collider */
    setup(27);
    lose(2,1);
    creators[0]=heroes; /* stale index alone is not proof of player ancestry */
    assert(contact(0,FULL,1)==FULL && press());
    setup(37);
    assert(contact(0,FULL,1)==FULL);
    lose(2,1);
    assert(oso_impact_write(&enemy,&actor,&box,10,10) && poll());
    setup(37);
    assert(contact(0,FULL,1)==FULL && contact(1,FULL,2)==FULL);
    assert(!oso_cage_shooter(&actor) && poll()); /* two live writers */
    setup(16);
    assert(contact(0,FULL,1)==FULL && contact(1,FULL,2)==FULL && subtract()==1);
    setup(16);
    assert(contact(0,FULL,1)==FULL);
    lose(2,1);
    assert(oso_impact_write(&enemy,&actor,&box,10,10));
    oso_rhop_type(&actor,&box,2); /* native beam, not a player report */
    assert(poll());
    for (int id=16;id<=37;id+=21) {
        setup(id);
        assert(contact(0,FULL,2)==FULL);
        lose(2,1);
        assert(contact(1,TYPE|VECTOR,1)==(TYPE|VECTOR));
        CHECK(!oso_cage_shooter(&actor) && !poll()); /* cannot borrow old real[0] */
    }
    setup(16);
    assert(contact(0,FULL,2)==FULL);
    lose(2,1);
    assert(contact(1,REAL,1)==REAL);
    CHECK(!poll()); /* cannot borrow old type */
}

static void socket_controls(void)
{
    unsigned long gen=oso_socket_generation[1];
    setup(25);
    actor.ulCustomBits=GAM_C_CustBitOutOfVisibility;
    assert(contact(0,FULL,1)==FULL);
    oso_socket_generation[1]=0; /* unavailable snapshot */
    oso_expire_generators();
    oso_socket_generation[1]=gen;
    oso_expire_generators();
    CHECK(press());

    setup(26);
    actor.ulCustomBits=GAM_C_CustBitOutOfVisibility;
    assert(contact(0,FULL,1)==FULL);
    oso_socket_generation[1]=0;
    oso_expire_generators();
    oso_socket_generation[1]=gen;
    lose(2,7);
    CHECK(contact(1,FULL,1)==FULL && press());
    CHECK(actor.ulCustomBits==GAM_C_CustBitOutOfVisibility);

    setup(16);
    assert(contact(1,FULL,1)==FULL);
    lose(2,7);
    CHECK(!contact(0,FULL,2)); /* still in flight on the retired socket */
    CHECK(box.real==1 && subtract()==1+8*OSO_CAUSE_GENERATOR+4);

    setup(16);
    lose(2,7);
    oso_record_generator(0,shots,heroes+1); /* same pointer, fresh allocation */
    ++GAM_g_ulEngineTrameNumber;
    oso_expire_generators();
    CHECK(contact(0,FULL,1)==FULL && subtract()==1+8*OSO_CAUSE_GENERATOR+2);

    setup(16);
    assert(contact(0,FULL,2)==FULL);
    lose(2,7);
    assert(oso_impact_write(&enemy,&actor,&box,10,10));
    oso_rhop_type(&actor,&box,2);
    CHECK(poll()); /* native laser */

    setup(25);
    strcpy(g_stEngineStructure.szLevelName,"Morb_10");
    lose(2,7);
    CHECK(contact(0,FULL,1)==FULL && press());
}

/* Two live shots reach one native mailbox between C66 polls. P3 is
 * still playing when both contributors go away; this is not a wipe. */
static void overlap(int id)
{
    setup(id);
    dead=1; /* P1 is a spectator. A P2/P4 departure leaves P3 alone. */
    if (id==16) {
        Obj laser={17,15,17,3,0,GAM_C_Active,3};
        phase=7;
        assert(oso_impact_write(&laser,&actor,&box,0,10));
        box.priority=10;
        box.type=2;
        oso_rhop_type(&actor,&box,box.type);
        assert(poll() && box.type==2);
        phase=5; /* sightable again, no C66 until I9 */
    }
    shots[2]=(Obj){C_AlwaysObjectType+2,5,5,1,GAM_C_CustBitProjectile};
    creators[2]=heroes+2;
    oso_record_generator(2,shots+2,creators[2]);
    assert(contact(0,FULL,1)==FULL && contact(1,FULL,2)==FULL);
    assert(box.priority==10 && !box.type && box.real==2);
}

static void turnover(int mode)
{
    ++GAM_g_ulEngineTrameNumber;
    if (mode==0) {
        connected&=~2u;
        dead|=8u;
    } else if (mode==1) {
        ++oso_socket_generation[1];
        ++oso_socket_generation[3];
    } else {
        ++oso_native.slot[1].lease;
        participants&=~8u;
        return; /* direct recheck before the sweep */
    }
    oso_expire_generators();
}

static void handoff(int mode)
{
    for (int id=25;id<=27;id++) {
        overlap(id);
        turnover(mode);
        CHECK(!press()); /* a visible button must reject both retired shots */
        assert(!poll());

        overlap(id);
        actor.ulCustomBits=GAM_C_CustBitOutOfVisibility;
        turnover(mode);
        assert(contact(2,FULL,1)==FULL);
        CHECK(press()); /* P3 hits before the next four-frame poll */
        assert(!poll() && !oso_switch_visible(&actor,&actor,GAM_C_CustBitOutOfVisibility));
    }
    overlap(16);
    turnover(mode);
    phase=9;
    if (poll() && !box.type) subtract_polled();
    CHECK(actor.ucHitPoints==5); /* stale type 0 + scalar would be lethal */
    assert(!poll());

    overlap(16);
    turnover(mode);
    phase=9;
    uint64_t before=oso_combat_kills(3);
    assert(contact(2,FULL,1)==FULL && box.real==1);
    CHECK(subtract()==1+8*OSO_CAUSE_GENERATOR+3);
    CHECK(!actor.ucHitPoints && oso_combat_kills(3)==before+1);

    for (int partial=0;partial<2;partial++) {
        overlap(16);
        turnover(mode);
        phase=9;
        int fields=partial ? TYPE|VECTOR : REAL;
        assert(contact(2,fields,1)==fields);
        if (poll() && !box.type) subtract_polled();
        CHECK(actor.ucHitPoints==5); /* cannot borrow either stale field */
    }
}

static void mixed_controls(void)
{
    overlap(16);
    connected=participants=10; /* both surviving drivers rotate */
    turnover(1);
    phase=9;
    actor.ucHitPoints=10;
    oso_record_generator(0,shots,heroes+1); /* reused P2, new shot */
    assert(contact(0,FULL,1)==FULL);
    CHECK(subtract()==1+8*OSO_CAUSE_GENERATOR+2);
    CHECK(actor.ucHitPoints==5 && !poll());
    phase=2; /* next native trip after nonterminal recovery */
    assert(oso_impact_write(&enemy,&actor,&box,0,10));
    box.priority=10;
    box.type=2;
    oso_rhop_type(&actor,&box,box.type);
    CHECK(poll() && box.type==2);

    overlap(16);
    lose(4,7);
    phase=9;
    CHECK(subtract()==1); /* ambiguous with one live writer: no credit */
    overlap(16);
    assert(contact(2,FULL,1)==FULL);
    turnover(1);
    phase=9;
    CHECK(subtract()==1); /* a third contributor survived */
    overlap(16);
    turnover(1);
    phase=2;
    assert(oso_impact_write(&enemy,&actor,&box,10,10));
    box.type=2;
    oso_rhop_type(&actor,&box,box.type);
    CHECK(poll() && box.type==2); /* native beam supersedes player writes */
    overlap(16);
    lose(2,0);
    lose(4,7);
    phase=9;
    CHECK(!poll()); /* P2's same-lease return cannot revive the mix */
    overlap(25);
    actor.ulCustomBits=GAM_C_CustBitOutOfVisibility;
    CHECK(!press()); /* still no individual sight proof from a live mix */
    overlap(28);
    turnover(1);
    CHECK(press()); /* entrance stays native */
}

int main(void)
{
    assert(sizeof(void *)==4);
    assert(!stock_authority());
    puts("PASS stock authority");
    for (int i=0;i<8;i++) {
        for (int id=25;id<=27;id++) switches(id,i);
        rescue(i);
        shooting(i);
    }
    controls();
    socket_controls();
    printf("P192/P237: %u failed checks\n",failures);
    for (int i=0;i<3;i++) handoff(i);
    mixed_controls();
    printf("P256 cumulative: %u failed checks\n",failures);
    return failures!=0;
}
