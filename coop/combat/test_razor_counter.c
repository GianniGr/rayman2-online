/* Rhop_10 I3: run real host targeting, Always ownership, impact, HP and
 * scaling hooks on the authority fixture. Stand in for the interpreter
 * only at its read/write sites; no game, native script or network needed. */
#define OSO_COUNTER_TARGETING 1
#define OSO_DRIVER_PAD_H
static unsigned long oso_socket_generation[4]={1,2,3,4};
#define main stock_authority
typedef double MTH3D_tdstVector;
#define GAM_C_TooFar 32u
#define GAM_C_CustBitNoAIWhenTooFar 128u
#define GAM_C_CustBitNoAnimPlayerWhenTooFar 256u
#define GAM_C_CustBitNoMecaWhenTooFar 512u
#define FALSE 0
#define HIE_fn_SO_bIsSuperimposed(o) 0
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) ((a)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(a) (a)
#define MTH3D_M_vSubVector(out,a,b) (*(out)=*(a)-*(b))
#define MTH3D_M_xSqrVector(a) (*(a)* *(a))
#define MTH3D_M_xNorm1Vector(a) (*(a)<0 ? -*(a) : *(a))
#define MTH_M_bLess(a,b) ((a)<(b))
#define MTH_M_xLongToReal(x) (x)
#define fn_ucStandardGameGetTooFarLimit(s) 5
#define fn_vStandardGameSetTooFar(s,v) ((s)->ucMiscFlags&=~GAM_C_TooFar)
#define oso_actor_generation(i) oso_native.slot[(i)-1].lease
#define oso_death_clip(o) 0
#define oso_shell_staged(o) 0
#define oso_ski_staged(o) 0
#define oso_mine_staged(o) 0
#define oso_razor_recovery_staged(o) 0
#define oso_pickup_target(o) g_stEngineStructure.g_hMainActor
static void interpret(void *);
#define oso_react_pickup(o) interpret(o)
#define fn_vMakeCharacterReact(o) interpret(o)
#include "test_authority.c"
#undef main

static Obj root, *const bomb=shots+1, *expected;
static double x[]={0,7,3,-3,0};
static int failures, inbox, outbox, check_contact;
static Obj *contact;
#define CHECK(expr) do { if (!(expr)) { ++failures; \
    printf("FAIL line %d: %s\n",__LINE__,#expr); } } while (0)

static void interpret(void *actor)
{
    Obj *main_actor=g_stEngineStructure.g_hMainActor;
    Obj *position=oso_projectile_direction(actor,main_actor,5);
    ++reactions;
    CHECK(position==expected);
    CHECK(oso_aim_at(actor,main_actor)==expected);
    /* Horizontal slice at the native contact height. I3 tests this before
     * the C66 counter branch. Only a near hero gets the three writes. */
    double delta=*position->hGlobalMatrix-*bomb->hGlobalMatrix;
    if (!check_contact || delta*delta<4) {
        for (int i=0;i<3;i++) {
            Obj *to=oso_ai_target(actor);
            CHECK(to==expected);
            if (check_contact) {
                CHECK(oso_impact_write(actor,to,to,i ? 100 : 0,100));
                contact=to;
            }
        }
    }
    CHECK(oso_projectile_direction(actor,main_actor,6)==main_actor);
    CHECK(oso_projectile_direction(actor,&enemy,5)==&enemy);
    CHECK(oso_aim_at(actor,&enemy)==&enemy);
    CHECK(oso_ai_target(&enemy)==main_actor);
    CHECK(main_actor==heroes);
}

static void tick(void)
{
    ++GAM_g_ulEngineTrameNumber;
    oso_expire_generators();
    oso_rebound_tick();
    oso_scale_enemies();
}

static void setup(void)
{
    oso_combat_reset();
    memset(oso_scales,0,sizeof oso_scales);
    root.hFirstElementDyn=&enemy;
    gp_stDynamicWorld=&root;
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
    family_name="Rhop"; model_name="SUN_Rhop_MK1";
    test_players="4";
    connected=participants=15;
    encounter=OSO_FREE_PLAY;
    terminal=NULL;
    client=scene=paused=dead=oso_new_deaths=0;
    rebound_test=1;
    rebound_count=0;
    phase=19;
    enemy=(Obj){19,16,19,24,0,GAM_C_Active,24};
    for (int i=0;i<4;i++) {
        heroes[i]=(Obj){0,0,0,12,0,GAM_C_Active,12};
        heroes[i].hGlobalMatrix=x+i;
        oso_native.slot[i].lease=5000+i;
    }
    *bomb=(Obj){C_AlwaysObjectType+1,13,15,1,0,GAM_C_Active|GAM_C_Always};
    bomb->hGlobalMatrix=x+4;
    creators[1]=&enemy;
    oso_record_generator(1,bomb,&enemy);
}

static void reaction(int seat)
{
    unsigned long before=reactions;
    expected=heroes+seat-1;
    oso_combat_react(bomb);
    CHECK(reactions==before+1 && !oso_enemy.actor && !oso_enemy.target);
    CHECK(oso_ai_target(bomb)==heroes && oso_aim_at(bomb,heroes)==heroes);
    CHECK(oso_projectile_direction(bomb,heroes,5)==heroes);
}

static void targeting(void)
{
    setup();
    dead=1; tick(); reaction(3); /* nearer than P2, ties P4 */
    dead=0; connected=14; tick(); reaction(3);
    terminal=heroes+2; tick(); reaction(4);
    participants=2; tick(); reaction(2);
    participants=14; terminal=NULL; oso_new_deaths=12; tick(); reaction(2);
    setup();
    dead=1; check_contact=1;
    tick(); reaction(3);
    CHECK(!contact); /* No detonation at the unavailable template. */
    x[0]=7; x[2]=1;
    tick(); reaction(3);
    CHECK(contact==heroes+2 && oso_impact_consume(contact,contact,100));
    dead=0; tick(); reaction(1); /* P1 alive again: retain native aim. */
    x[0]=0; x[2]=3; check_contact=0;
    for (int i=0;i<16;i++) {
        setup();
        dead=1;
        if (i==0) dead=0;
        if (i==1) scene=1;
        if (i==2) paused=1;
        if (i==3) encounter=OSO_SCRIPTED_PART;
        if (i==4) client=2;
        if (i==5) dead=15; /* No candidate must not suppress the bomb AI. */
        if (i==6) phase=6;
        if (i==7) phase=24;
        if (i==8) ++bomb->otObjectModelType;
        if (i==9) ++enemy.otObjectPersonalType;
        if (i==10) oso_forget_generator(1);
        if (i==11) creators[1]=heroes;
        if (i==12) strcpy(g_stEngineStructure.szLevelName,"Other");
        if (i==13) rebound_test=0; /* not bomb behavior 3 */
        if (i==14) heroes[0].otObjectPersonalType=23;
        if (i==15) {
            participants=4;
            oso_native.slot[2].lease=0;
        }
        tick(); reaction(1);
    }
}

static void launch(int slot,int seat)
{
    shots[slot]=(Obj){C_AlwaysObjectType+slot,5,5,1,GAM_C_CustBitProjectile,GAM_C_Active};
    creators[slot]=heroes+seat-1;
    oso_record_generator(slot,shots+slot,creators[slot]);
}

/* PC Procedur.c checks each field before mutating priority; Cond.c clears
 * the priority even when a stale C66 is vetoed. */
static int send_shot(int slot,Obj *to,int *box)
{
    int writes=0;
    for (unsigned field=OSO_RB_TYPE;field<=OSO_RB_REAL;field++) {
        unsigned previous=*box;
        if (!oso_impact_write(shots+slot,to,box,previous,10)) continue;
        *box=10;
        ++writes;
        oso_rebound_field(shots+slot,to,box,previous,10,field,0);
    }
    oso_forget_generator(slot);
    return writes;
}

static int turn(Obj *to,int *box)
{
    int hit=*box && oso_impact_consume(to,box,*box);
    if (hit) oso_rebound_consume(to,box,*box);
    *box=0;
    if (hit) oso_rebound_get(to,box,OSO_RB_VECTOR,0);
    return hit;
}

static void reflect(int seat)
{
    launch(0,seat);
    assert(send_shot(0,bomb,&inbox)==3 && turn(bomb,&inbox));
}

static void deliver(void)
{
    assert(oso_impact_write(bomb,&enemy,&outbox,0,100));
    oso_rebound_field(bomb,&enemy,&outbox,0,100,OSO_RB_TYPE,2);
    oso_forget_generator(1);
}

static void loss(unsigned seat)
{
    int token;
    unsigned hp=enemy.ucHitPoints,events=rebound_count;
    assert(oso_impact_consume(&enemy,&outbox,100));
    oso_rebound_consume(&enemy,&outbox,100);
    oso_rebound_get(&enemy,&outbox,OSO_RB_TYPE,2);
    token=oso_combat_begin(&enemy,&enemy,1,2);
    assert(token>0);
    enemy.ucHitPoints-=2;
    oso_combat_end(&enemy,token);
    oso_combat_end(&enemy,token);
    CHECK(rebound_count==events+1 && rebound_event.owner==seat);
    CHECK(rebound_event.before==hp && rebound_event.after==hp-2 && !rebound_event.defeated);
    CHECK(rebound_cause==(seat ? OSO_CAUSE_GENERATOR : OSO_CAUSE_UNKNOWN));
}

static void roster(void)
{
    int token;
    setup();
    dead=1; tick();
    reaction(3); reflect(4); /* The chosen target is NOT the shooter. */
    connected=14; tick(); deliver();
    connected=10; tick(); loss(4);
    CHECK(enemy.ucHitPoints==34 && enemy.ucHitPointsMax==36);
    for (int i=0;i<2;i++) {
        oso_record_generator(1,bomb,&enemy);
        tick(); reflect(2);
        connected=i ? 2 : 14; tick(); deliver();
        tick(); loss(2);
    }
    CHECK(rebound_count==3 && enemy.ucHitPoints==20 && enemy.ucHitPointsMax==24);
    phase=24; connected=15; tick();
    CHECK(rebound_count==3 && enemy.ucHitPoints==50 && !oso_rhop_second_arena());
    phase=6;
    token=oso_combat_begin(&enemy,&enemy,0,18);
    assert(token==OSO_RHOP_PHASE_RESET);
    enemy.ucHitPoints=18;
    oso_combat_end(&enemy,token);
    assert(oso_combat_script(&enemy,&enemy,1,24));
    enemy.ucHitPointsMax=24;
    connected=6; tick();
    CHECK(oso_rhop_second_arena() && enemy.ucHitPoints==27 && enemy.ucHitPointsMax==36);
    CHECK(rebound_count==3 && !oso_kill_sequence && oso_combat_entries[0].victim.hp==27);
    for (int i=0;i<6;i++) {
        setup();
        connected=14; tick(); reflect(3);
        if (i==0) connected=10;
        if (i==1) dead=4;
        if (i==2) ++oso_native.slot[2].lease;
        if (i==3) participants=10;
        if (i==4) terminal=heroes+2;
        tick(); deliver();
        terminal=NULL; connected=14; participants=15; dead=0;
        if (i==5) ++oso_native.slot[2].lease;
        tick(); loss(0);
    }
}

static void expire_two(int mode)
{
    if (mode==0) connected&=~2u;
    if (mode==1) ++oso_native.slot[1].lease;
    if (mode==2) dead=2;
    if (mode==3) participants&=~2u;
    if (mode==4) terminal=heroes+1;
    if (mode==5) oso_socket_generation[1]+=10; /* reserved, no vacant tick */
    tick();
    connected=participants=15;
    dead=0;
    terminal=NULL;
}

static void simultaneous(int mode)
{
    int other=0;
    setup(); tick();
    shots[3]=*bomb;
    shots[3].otObjectPersonalType=C_AlwaysObjectType+3;
    creators[3]=&enemy;
    oso_record_generator(3,shots+3,&enemy);
    launch(0,2);
    assert(send_shot(0,shots+3,&other)==3 && turn(shots+3,&other));
    launch(0,2); launch(2,4);
    expire_two(mode);
    assert(send_shot(2,bomb,&inbox)==3);
    CHECK(send_shot(0,bomb,&inbox)==0); /* late P2 must not erase P4 */
    assert(turn(bomb,&inbox));
    /* P2's first bomb already turned. It still hits, with no credit. */
    assert(oso_impact_write(shots+3,&enemy,&outbox,0,100));
    oso_rebound_field(shots+3,&enemy,&outbox,0,100,OSO_RB_TYPE,2);
    oso_forget_generator(3);
    tick(); loss(0);
    deliver(); tick(); loss(4);

    for (int replace=0;replace<=1;replace++) {
        setup(); tick();
        launch(0,2);
        assert(send_shot(0,bomb,&inbox)==3);
        launch(0,4); /* same projectile address, different allocation */
        expire_two(mode);
        if (!replace) CHECK(!turn(bomb,&inbox));
        assert(send_shot(0,bomb,&inbox)==3 && turn(bomb,&inbox));
        tick(); deliver(); tick(); loss(4);
    }
}

static void controls(void)
{
    setup(); tick();
    launch(0,2); launch(2,4);
    assert(send_shot(0,bomb,&inbox)==3 && send_shot(2,bomb,&inbox)==3);
    assert(turn(bomb,&inbox)); /* mixed living writers stay native */
    tick(); deliver(); tick(); loss(0);

    setup(); tick();
    launch(0,2);
    assert(send_shot(0,bomb,&inbox)==3);
    expire_two(0);
    oso_forget_generator(1);
    oso_record_generator(1,bomb,&enemy);
    CHECK(turn(bomb,&inbox)); /* stale proof is for the prior bomb */
    tick(); deliver(); tick(); loss(0);

    setup(); tick();
    launch(0,2);
    oso_new_deaths=2;
    CHECK(!oso_impact_write(shots,bomb,&inbox,0,10));
    CHECK(oso_impact_write(shots,bomb,&inbox,0,100));
    CHECK(oso_impact_write(NULL,bomb,&inbox,0,10));
    creators[0]=heroes; /* stale index without proven ancestry */
    CHECK(oso_impact_write(shots,bomb,&inbox,0,10));
    creators[0]=heroes+1;
    scene=1;
    CHECK(oso_impact_write(shots,bomb,&inbox,0,10));
    scene=0;
    ++bomb->otObjectModelType;
    CHECK(oso_impact_write(shots,bomb,&inbox,0,10));

    setup(); tick();
    launch(0,2);
    expire_two(5);
    CHECK(!oso_impact_write(shots,bomb,&inbox,0,10));
    paused=1; tick();
    paused=0; tick();
    CHECK(!oso_impact_write(shots,bomb,&inbox,0,10)); /* reset cannot revive a shot */
    oso_forget_generator(0);
    launch(0,2); /* new connection can fire from the same address */
    assert(send_shot(0,bomb,&inbox)==3);
    unsigned long socket=oso_socket_generation[1];
    oso_socket_generation[1]=0; /* unavailable driver sample, no proven change */
    tick();
    assert(turn(bomb,&inbox));
    oso_socket_generation[1]=socket;
    tick(); deliver(); tick(); loss(2);

    setup(); tick();
    launch(0,2);
    assert(send_shot(0,bomb,&inbox)==3);
    expire_two(0);
    launch(0,4);
    assert(oso_impact_write(shots,bomb,&inbox,10,10));
    oso_rebound_field(shots,bomb,&inbox,10,10,OSO_RB_TYPE,0);
    CHECK(!turn(bomb,&inbox)); /* new type alone cannot renew P2's vector */
}

int main(void)
{
    targeting();
    printf("I3 focus failures: %d\n",failures);
    int before=failures;
    roster();
    printf("Return and roster failures: %d\n",failures-before);
    before=failures;
    for (int i=0;i<6;i++) simultaneous(i);
    controls();
    printf("Concurrent return and shot failures: %d\n",failures-before);
    return !!failures;
}
