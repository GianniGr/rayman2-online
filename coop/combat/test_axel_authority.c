/* Standalone host fixture, using the real allocation and impact hooks. */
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

static void arena(void)
{
    connected=participants=15;
    client=scene=paused=dead=oso_new_deaths=0;
    terminal=NULL;
    oso_combat_reset();
    for (int i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=12;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=700+i;
    }
    strcpy(g_stEngineStructure.szLevelName,"Water_20");
    encounter=OSO_FREE_PLAY;
    family_name="stalactite";
    model_name="STN_Aglagla";
    ceiling=(Obj){37,10,22,1,0,GAM_C_Active,1};
    phase=6;
    fire(0,2);
    fire(1,4);
}

int main(void)
{
    assert(sizeof(void *)==4);
    for (int i=0;i<6;i++) {
        arena();
        queue(); /* Pool release before C66 must not erase the mailbox. */
        invalidate(2,i);
        CHECK(!oso_impact_consume(&ceiling,&ceiling,10));

        arena();
        queue();
        invalidate(4,i);
        CHECK(!oso_impact_write(shots+1,&ceiling,&ceiling,10,10));
        CHECK(oso_impact_consume(&ceiling,&ceiling,10));

        arena();
        queue();
        invalidate(2,i);
        CHECK(oso_impact_write(shots+1,&ceiling,&ceiling,10,10));
        CHECK(oso_impact_consume(&ceiling,&ceiling,10));
        CHECK(!oso_falls[0].actor && !oso_falls[1].actor && !oso_drop.actor);
    }
    arena();
    dead=7; /* Only P4 is still alive. */
    CHECK(oso_impact_write(shots+1,&ceiling,&ceiling,0,10));
    oso_forget_generator(1);
    fire(1,2); /* Same slot, unrelated allocation. */
    CHECK(oso_impact_consume(&ceiling,&ceiling,10));
    CHECK(!oso_combat_kills(4));
    arena();
    connected&=~4u;
    queue();
    connected|=4;
    ++oso_native.slot[2].lease;
    CHECK(oso_impact_consume(&ceiling,&ceiling,10));
    arena();
    queue();
    invalidate(2,1);
    CHECK(oso_impact_write(&guardian,&ceiling,&ceiling,10,10));
    CHECK(oso_impact_consume(&ceiling,&ceiling,10)); /* native replacement */
    arena();
    queue();
    invalidate(2,3);
    phase=2; /* The early C66 only drains. */
    CHECK(oso_impact_consume(&ceiling,&ceiling,10));
    for (int i=0;i<6;i++) {
        arena();
        if (i==0) ++ceiling.otObjectPersonalType;
        if (i==1) ++ceiling.otObjectFamilyType;
        if (i==2) ++ceiling.otObjectModelType;
        if (i==3) strcpy(g_stEngineStructure.szLevelName,"Water_10");
        if (i==4) client=1;
        queue();
        invalidate(2,1);
        CHECK(oso_impact_consume(&ceiling,i==5 ? &guardian : &ceiling,10));
    }
    printf("Axel authority failures: %u\n",failures);
    return failures!=0;
}
