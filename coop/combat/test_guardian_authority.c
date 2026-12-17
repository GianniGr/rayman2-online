/* Standalone extension of the authority fixture. No engine or network. */
#define main authority_main
#include "test_authority.c"
#undef main

static Obj ceiling,guardian;
static unsigned failures;
#define CHECK(expr) do { if (!(expr)) { ++failures; \
    printf("FAIL %d: %s\n",__LINE__,#expr); } } while (0)

static void fire(int index, int seat)
{
    shots[index]=(Obj){C_AlwaysObjectType+index,0,0,1,GAM_C_CustBitProjectile};
    creators[index]=heroes+seat-1;
    oso_record_generator(index,shots+index,creators[index]);
}

static void reset_room(int west)
{
    connected=participants=15;
    client=scene=paused=dead=oso_new_deaths=0;
    terminal=NULL;
    encounter=OSO_BOSS_FIGHT;
    family_name="garde_tfeu";
    model_name="STN_fayagwod";
    strcpy(g_stEngineStructure.szLevelName,"Helic_30");
    oso_combat_reset();
    ceiling=(Obj){west ? 15 : 16,13,15,3,0,GAM_C_Active,3};
    guardian=(Obj){13,11,13,75,0,GAM_C_Active,75};
    for (int i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=12;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=700+i;
    }
    phase=2;
    fire(0,2);
    fire(1,4);
}

/* PC C66 consumes one nonzero priority, irrespective of collider fields.
 * The first two calls model the type and vector on the same mailbox. */
static void queue(void)
{
    assert(oso_impact_write(shots,&ceiling,&ceiling,0,10));
    assert(oso_impact_write(shots,&ceiling,&ceiling,10,10));
    oso_forget_generator(0);
    ++GAM_g_ulEngineTrameNumber;
}

static void invalidate(int seat,int how)
{
    unsigned bit=1u<<(seat-1);
    switch (how) {
    case 0: connected&=~bit; oso_expire_generators(); connected|=bit; break;
    case 1: ++oso_native.slot[seat-1].lease; break;
    case 2: participants&=~bit; break;
    case 3: oso_new_deaths|=bit; break;
    case 4: terminal=heroes+seat-1; break;
    case 5: dead|=bit; oso_expire_generators(); dead=0; break;
    }
}

static void damage(int seat)
{
    unsigned long bit=1ul<<28;
    int token;
    assert(oso_impact_consume(&ceiling,&ceiling,10));
    phase=3;
    GAM_g_ulEngineTrameNumber+=29;
    guardian.ulCustomBits=bit;
    oso_guardian_drop_bit(&ceiling,&guardian,0,bit);
    GAM_g_ulEngineTrameNumber+=2;
    assert(!oso_switch_visible(&guardian,&guardian,bit));
    token=oso_combat_begin(&guardian,&guardian,1,13);
    CHECK(damage_code(token)==(seat ? 1+OSO_CAUSE_GENERATOR*8+seat : 1));
    guardian.ucHitPoints-=13;
    oso_combat_end(&guardian,token);
    assert(oso_combat_begin(&guardian,&guardian,1,13)==1);
}

static void ownership(void)
{
    for (int i=0;i<6;i++) {
        reset_room(i&1);
        queue();
        invalidate(2,i);
        CHECK(!oso_impact_consume(&ceiling,&ceiling,10));
        assert(!oso_falls[!(i&1)].actor);

        reset_room(i&1);
        queue();
        invalidate(4,i);
        CHECK(!oso_impact_write(shots+1,&ceiling,&ceiling,10,10));
        damage(2); /* stale P4 must not erase the still-current P2 hit */

        reset_room(i&1);
        queue();
        invalidate(2,i);
        assert(oso_impact_write(shots+1,&ceiling,&ceiling,10,10));
        damage(4); /* independently valid shot on an expired priority */
    }
    reset_room(0);
    queue();
    assert(oso_impact_write(shots+1,&ceiling,&ceiling,10,10));
    damage(0); /* two live writers: preserve mixed native report */
    reset_room(1);
    queue();
    assert(oso_impact_write(&guardian,&ceiling,&ceiling,10,10));
    damage(0); /* native non-player writer */
    reset_room(0);
    queue();
    phase=1;
    invalidate(2,1);
    assert(oso_impact_consume(&ceiling,&ceiling,10)); /* reset poll */
    reset_room(1);
    queue();
    invalidate(2,3);
    assert(oso_impact_consume(&ceiling,&guardian,10)); /* unrelated collider */
    reset_room(1);
    queue();
    invalidate(2,3);
    strcpy(g_stEngineStructure.szLevelName,"Helic_31");
    assert(oso_impact_consume(&ceiling,&ceiling,10));
    reset_room(0);
    invalidate(4,2);
    creators[1]=heroes;
    assert(oso_impact_write(shots+1,&ceiling,&ceiling,0,10)); /* unproven ancestry */
    assert(oso_impact_consume(&ceiling,&ceiling,10));
    printf("Guardian ownership failures: %u\n",failures);
}

static void departures(void)
{
    unsigned before=failures;
    reset_room(0);
    client=1;
    for (unsigned party=1;party<=4;party++) {
        OsoScaleState stats={0};
        int hp,maximum;
        oso_scale_step(&stats,party,30,30,0);
        hp=stats.previous_hp;
        maximum=stats.previous_max;
        for (int n=0;n<3;n++) {
            assert(!oso_dormant_enemy_pool(14,family_name,model_name,GAM_C_DesactivateAtAll,hp,maximum));
            hp=hp>13 ? hp-13 : 0;
        }
        CHECK(oso_dormant_enemy_pool(14,family_name,model_name,GAM_C_DesactivateAtAll,hp,maximum));
        assert(!oso_dormant_enemy_pool(14,family_name,model_name,GAM_C_Active,hp,maximum));
        assert(!oso_dormant_enemy_pool(14,family_name,model_name,GAM_C_DesactivateAtAll,hp+1,maximum));
        assert(!oso_dormant_enemy_pool(14,family_name,model_name,GAM_C_DesactivateAtAll,hp,maximum+1));
        assert(!oso_dormant_enemy_pool(15,family_name,model_name,GAM_C_DesactivateAtAll,hp,maximum));
#ifdef CHECK_DORMANT_CALLBACK
        /* Runner links the real WORLD callback with a counting removal stub. */
        OsoEntity entry={14,"garde_tfeu","STN_fayagwod",43,hp,maximum,0};
        guardian.ucMiscFlags=GAM_C_Activable;
        guardian.ucHitPoints=guardian.ucHitPointsMax=0;
        guardian.eInitFlagWhenDeadOrTaken=OI_WhenMapJustLoaded;
        guardian.hFatherDyn=gp_stInactiveDynamicWorld;
        inactive_root.hFirstElementDyn=&guardian;
        guardian.h_3dData=guardian.h_SectInfo=guardian.h_StandardGame=&guardian;
        retired=NULL;
        entry.flags=46;
        assert(!oso_sync_dormant_enemy(&entry,NULL) && !retired);
        entry.flags=43;
        entry.interaction=1;
        assert(!oso_sync_dormant_enemy(&entry,NULL) && !retired);
        entry.interaction=0;
        guardian.eInitFlagWhenDeadOrTaken=OI_NeverBackWhenTaken;
        assert(!oso_sync_dormant_enemy(&entry,NULL) && !retired);
        guardian.eInitFlagWhenDeadOrTaken=OI_WhenMapJustLoaded;
        CHECK(oso_sync_dormant_enemy(&entry,NULL) && retired==&guardian);
        printf("Guest #14 %d/%d flags 43: removal callbacks %d\n",hp,maximum,retired==&guardian);
#endif
    }
    printf("Dormant Guardian failures: %u\n",failures-before);
}

int main(void)
{
    assert(!authority_main());
    puts("PASS existing authority fixture");
    ownership();
    departures();
    return failures!=0;
}
