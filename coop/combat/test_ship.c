/* Build via ship_fixture.py. Reuse the authority test's engine shims. */
#define main existing_authority_tests
#include "test_authority.c"
#undef main
#define GAM_C_Activable 2u

static Obj world,guest;
static int collider;
static unsigned priority,real0;

static int replica(int hp,int maximum)
{
    ++current_tick;
    return oso_enemy_frame(current_tick) && oso_apply_scaled_hp(&guest,hp,maximum);
}

static void setup(void)
{
    unsigned i;
    for (i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=5000+i;
    }
    strcpy(g_stEngineStructure.szLevelName,"Astro_00");
    remote_map="Astro_00";
    family_name="pirate_sbire";
    model_name="MIC_SbireNinja";
    enemy=(Obj){21,16,19,3,GAM_C_CustBitOutOfVisibility,GAM_C_Active,3,3};
    guest=enemy;
    gp_stDynamicWorld=&world;
    world.hFirstElementDyn=&enemy;
    shots[0].otObjectPersonalType=C_AlwaysObjectType;
    shots[0].ulCustomBits=GAM_C_CustBitProjectile;
    shots[1]=shots[0];
    ++shots[1].otObjectPersonalType;
}

static void pools(void)
{
    int token,ok;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==8 && enemy.ucHitPointsMax==8);
    client=2;
    assert(replica(8,8));
    client=0;
    /* I10's native P0/P6 in order, followed by the regular host tick. */
    token=oso_combat_begin(&enemy,&enemy,0,15);
    assert(token==1);
    enemy.ucHitPoints=15;
    oso_combat_end(&enemy,token);
    assert(oso_combat_script(&enemy,&enemy,1,15));
    enemy.ucHitPointsMax=15;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==38 && enemy.ucHitPointsMax==38);
    client=2;
    ok=replica(38,38);
    assert(ok==PATCHED);
    printf("guest 8/8 -> host 38/38: accepted=%d\n",ok);
    if (ok) {
        oso_enemy_positioned(&guest,current_tick);
        assert(oso_enemy_driven(&guest));
        assert(!replica(39,38) && !replica(29,31));
        assert(replica(37,38) && guest.ucHitPoints==37);
        assert(replica(29,30) && replica(22,23));
        assert(replica(15,15) && !replica(3,3));
        assert(!oso_combat_script(&guest,&guest,0,0));
        assert(replica(0,23) && oso_confirmed_enemy_death(&guest));
        assert(!replica(23,23));
        ++epoch;
        assert(!oso_confirmed_enemy_death(&guest));
        assert(!oso_enemy_frame(current_tick));
        assert(replica(0,23) && oso_confirmed_enemy_death(&guest));
        assert(oso_dormant_enemy_pool(22,family_name,model_name,GAM_C_DesactivateAtAll,0,23));
        assert(!oso_dormant_enemy_pool(22,family_name,model_name,GAM_C_DesactivateAtAll,1,23));
        assert(!oso_dormant_enemy_pool(22,family_name,model_name,GAM_C_Activable,0,23));
        assert(!oso_script_max("Astro_10",21,family_name,model_name));
        assert(!oso_script_max("Astro_00",22,family_name,model_name));
        assert(!oso_script_max("Astro_00",21,family_name,"FRH_sbire_gnak"));
        assert(!oso_script_max("Astro_00",21,"other",model_name));
        puts("PASS 15/23/30/38, damage, proxy, reconnect zero, offscreen removal and identity negatives");
    }
    client=0;
}

/* Fix projectile I2 writes type, vector, then real[0] at priority 10. */
static void send(unsigned seat,unsigned slot,unsigned amount)
{
    Obj *shot=shots+slot;
    creators[slot]=heroes+seat-1;
    oso_record_generator(slot,shot,creators[slot]);
    assert(oso_impact_write(shot,&enemy,&collider,priority,10));
    priority=10;
    oso_rhop_type(&enemy,&collider,0);
    assert(oso_impact_write(shot,&enemy,&collider,10,10));
    if (amount) {
        assert(oso_impact_write(shot,&enemy,&collider,10,10));
        real0=amount;
        oso_impact_field(&enemy,&collider,10,0,amount);
    }
}

static int consume(void)
{
    int result=oso_impact_consume(&enemy,&collider,priority);
    priority=0; /* Cond.c clears even a vetoed C66 */
    return result;
}

static int operand(void)
{
    oso_operand_begin(&enemy);
    oso_operand_read(&enemy,&collider,0,real0);
    return oso_operand_end(&enemy,&enemy,real0,oso_combat_begin(&enemy,&enemy,1,real0));
}

static void disconnect(void)
{
    connected&=~2u;
    oso_expire_generators();
    connected|=2u;
    ++GAM_g_ulEngineTrameNumber;
}

static void impacts(void)
{
    int ok,token;
    phase=4;
    send(2,0,3);
    disconnect(); /* resume with the same ticket */
    assert(!oso_impact_write(shots,&enemy,&collider,10,10));
    assert(!consume());
    send(2,0,3);
    disconnect();
    send(3,1,0);
    oso_impact_field(&enemy,&collider,10,1,1);
    ok=consume();
    printf("stale 3 + type/vector/real[1] only: C66=%d\n",ok);
    assert(ok==!PATCHED && real0==3);
    send(2,0,3);
    ++oso_native.slot[1].lease;
    oso_expire_generators();
    send(2,0,1); /* different lease on same seat and reused slot */
    assert(consume());
    token=operand();
    assert(damage_code(token)==(PATCHED ? 1+8*OSO_CAUSE_GENERATOR+2 : 1));
    --enemy.ucHitPoints;
    oso_combat_end(&enemy,token);
    printf("new P2 lease first hit 38->37: owner=%u\n",token==1 ? 0u : (unsigned)(token-1)&7u);
    assert(!oso_kill_sequence);
    send(2,0,1);
    send(3,1,1);
    assert(consume() && operand()==1); /* mixed live writers */
    send(2,0,1);
    assert(consume());
    ++oso_native.slot[1].lease;
    assert(operand()==-1); /* ownership lost between C66 and P5 */
    phase=6;
    enemy.ucHitPoints=1;
    send(2,0,3);
    disconnect();
    send(4,1,1);
    ++GAM_g_ulEngineTrameNumber;
    assert(consume());
    token=operand();
    assert(damage_code(token)==(PATCHED ? 1+8*OSO_CAUSE_GENERATOR+4 : 1));
    enemy.ucHitPoints=0;
    oso_combat_end(&enemy,token);
    oso_combat_end(&enemy,token);
    assert(!oso_combat_kills(2) && !oso_combat_kills(3));
    assert(oso_combat_kills(4)==PATCHED && oso_kill_sequence==PATCHED);
    printf("P4 finisher after disconnect + duplicate callback: kills=%u\n",(unsigned)oso_combat_kills(4));
    ++oso_native.slot[3].lease;
    assert(!oso_combat_kills(4));
}

int main(int argc,char **argv)
{
    if (argc==2 && !strcmp(argv[1],"regression")) return existing_authority_tests();
    setup();
    pools();
    impacts();
    return 0;
}
