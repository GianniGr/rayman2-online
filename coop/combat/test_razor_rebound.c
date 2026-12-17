/* Isolated native fixture: cc -std=c99 -Wall test_razor_rebound.c -o rebound */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
#define C_AlwaysObjectType 65536
#define GAM_C_Active 4
#define GAM_C_DesactivateAtAll 8
#define OSO_SCRIPTED_PART 2
typedef struct {
    int otObjectPersonalType,otObjectFamilyType,otObjectModelType,ucMiscFlags,phase;
} HIE_tdstSuperObject,*MS_tdxHandleToStandardGame;
typedef HIE_tdstSuperObject Obj;
static Obj pool[5],heroes[4],boss={19,16,19,4,19},*generators[5];
static struct { unsigned long ulMaxNumberOfAlways; Obj *d_stAlwaysSuperObject;
    Obj **d_hAlwaysGenerator; } g_stAlways={5,pool,generators};
static struct { Obj *g_hMainActor; const char *szLevelName; }
    g_stEngineStructure={heroes,"Rhop_10"};
static struct { struct { uint64_t lease; } slot[4]; } oso_native;
static unsigned long GAM_g_ulEngineTrameNumber;
static int oso_source,guest,scene,arena,absent_mask,boxes[5],shell_box;
static void *gp_stDynamicWorld=&boss;
#define oso_std(o) (o)
#define oso_seat() guest
#define oso_impact_online() 1
#define oso_party_paused() 0
#define oso_scene_active() scene
#define oso_encounter_kind() 0
#define OSO_GRAPPLE_PHASE(o) ((o)->phase)
static Obj *oso_player_actor(int seat) { assert(seat>=1 && seat<=4); return heroes+seat-1; }
#include "oso_combat_pool.h"
void oso_shot_trace(void *a,const char *event,unsigned long i,uint64_t serial,
                    uint64_t parent,unsigned owner,uint64_t lease,unsigned projectile)
{
    (void)a; (void)event; (void)i; (void)serial; (void)parent;
    (void)owner; (void)lease; (void)projectile;
}
int oso_combat_projectile(void *actor) { return ((Obj *)actor)->otObjectFamilyType==5; }
unsigned oso_refresh_combat_owners(void) { return (unsigned)absent_mask; }
int oso_generator_eligible(unsigned seat) { return !(absent_mask & (1<<(seat-1))); }
static int oso_live_shooter(int seat) { return oso_generator_eligible((unsigned)seat); }
static int oso_projectile_owner(Obj *o)
{
    return oso_direct_owner(o,o->otObjectPersonalType-C_AlwaysObjectType);
}
int oso_rhop_second_arena(void) { return arena; }
static int oso_rhop_phase(void *o) { return o==&boss ? boss.phase : 0; }
#define OSO_IMPACT_H
#include "oso_razor_rebound.h"

static void tick(void)
{
    ++GAM_g_ulEngineTrameNumber;
    oso_expire_generators();
    oso_rebound_tick();
}

static void spawn(int slot,Obj *generator,int bomb)
{
    pool[slot]=(Obj){C_AlwaysObjectType+slot,bomb?13:5,bomb?15:5,4,bomb?3:2};
    generators[slot]=generator;
    oso_record_generator(slot,pool+slot,generator);
}

static void release(int slot)
{
    oso_forget_generator(slot);
    generators[slot]=NULL;
}

static void start(void)
{
    int i;
    oso_rebound_reset();
    for (i=0;i<5;++i) release(i);
    for (i=0;i<4;++i) oso_native.slot[i].lease=500+i;
    guest=scene=arena=absent_mask=0;
    gp_stDynamicWorld=&boss;
    boss.phase=19;
    tick();
    spawn(0,&boss,1);
    spawn(1,&boss,1);
    spawn(2,heroes+2,0);
    spawn(3,heroes+1,0);
    spawn(4,heroes+2,0);
}

static void write_field(int bomb,int shot,unsigned kind)
{
    oso_rebound_field(pool+shot,pool+bomb,boxes+bomb,kind==OSO_RB_TYPE?0:10,10,kind,0);
}

static void fire(int bomb,int shot)
{
    write_field(bomb,shot,OSO_RB_TYPE);
    write_field(bomb,shot,OSO_RB_VECTOR);
    write_field(bomb,shot,OSO_RB_REAL);
}

static void turn(int bomb)
{
    oso_rebound_consume(pool+bomb,boxes+bomb,10);
    oso_rebound_get(pool+bomb,boxes+bomb,OSO_RB_VECTOR,0);
}

static void deliver(int bomb,int type)
{
    oso_rebound_field(pool+bomb,&boss,&shell_box,0,100,OSO_RB_TYPE,type);
}

static int finish(int type)
{
    oso_rebound_consume(&boss,&shell_box,100);
    oso_rebound_get(&boss,&shell_box,OSO_RB_TYPE,type);
    return oso_rebound_damage(&boss,&boss,1,2);
}

static void returned(void)
{
    start();
    fire(0,2);
    release(2);
    tick();
    turn(0);
    tick();
}

static void test_lifetimes(void)
{
    int i;
    start();
    fire(0,2);
    fire(1,3);
    release(2);
    release(3);
    spawn(2,heroes,0);
    tick();
    turn(1);
    turn(0);
    /* A later contact in flight cannot switch the original reflector. */
    fire(0,2);
    for (i=0;i<180;++i) tick();
    deliver(1,2);
    release(1);
    spawn(1,&boss,1);
    tick();
    assert(finish(2)==2);
    assert(!oso_rebound_damage(&boss,&boss,1,2));
    deliver(0,2);
    release(0);
    spawn(0,heroes+3,0);
    tick();
    assert(finish(2)==3);
    assert(!finish(2));
    returned();
    release(0);
    spawn(0,&boss,1);
    deliver(0,2);
    assert(!finish(2));
    returned();
    generators[0]=heroes;
    deliver(0,2);
    assert(!finish(2));
    returned();
    deliver(0,1);
    assert(!finish(1));
    deliver(0,2);
    assert(!finish(2));
}

static void test_incoming(void)
{
    int i;
    for (i=0;i<11;++i) {
        start();
        if (i==0) pool[0].phase=1; /* initial HitByCollider clears DSG 21 */
        if (i==1) pool[2].phase=4;
        if (i==2) spawn(2,pool+3,0); /* child, not a direct shot */
        write_field(0,2,OSO_RB_TYPE);
        if (i==3) { release(2); spawn(2,heroes+2,0); }
        write_field(0,i==4?3:i==5?4:2,OSO_RB_VECTOR);
        if (i!=6) write_field(0,2,OSO_RB_REAL);
        if (i==7) oso_rebound_field(NULL,pool,boxes,10,10,OSO_RB_TYPE,0);
        if (i==8) { tick(); tick(); }
        oso_rebound_consume(pool,i==9?boxes+1:boxes,10);
        if (i!=10) oso_rebound_get(pool,boxes,OSO_RB_VECTOR,0);
        pool[0].phase=3;
        tick();
        deliver(0,2);
        assert(!finish(2));
    }
}

static void test_outgoing(void)
{
    int i;
    for (i=0;i<14;++i) {
        returned();
        if (i==0) { absent_mask=4; tick(); absent_mask=0; tick(); }
        if (i==1) ++oso_native.slot[2].lease;
        if (i==2) boss.phase=15;
        if (i==3) { gp_stDynamicWorld=pool; tick(); }
        if (i==4) { --GAM_g_ulEngineTrameNumber; oso_rebound_tick(); }
        deliver(0,2);
        if (i==5) oso_rebound_field(pool+1,&boss,&shell_box,100,100,OSO_RB_TYPE,2);
        if (i==6) boss.phase=13;
        if (i==7) ++oso_native.slot[2].lease;
        if (i==8) guest=1;
        if (i==9) arena=1;
        if (i==10) scene=1;
        if (i==11) { tick(); tick(); }
        oso_rebound_consume(&boss,&shell_box,100);
        if (i!=12) oso_rebound_get(&boss,&shell_box,OSO_RB_TYPE,i==13?1:2);
        assert(!oso_rebound_damage(&boss,&boss,1,2));
    }
    returned();
    deliver(0,2);
    oso_rebound_consume(&boss,&shell_box,100);
    oso_rebound_get(&boss,&shell_box,OSO_RB_TYPE,2);
    assert(!oso_rebound_damage(&boss,&boss,1,1));
    assert(!oso_rebound_damage(&boss,&boss,1,2));
}

int main(void)
{
    test_lifetimes();
    test_incoming();
    test_outgoing();
    puts("PASS Rhop_10 native rebound chain fixture");
    return 0;
}
