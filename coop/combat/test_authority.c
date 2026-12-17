/* cc -std=c99 -Wall -Wextra -I../scaling test_authority.c -o test_authority
 * Native authority hooks on synthetic engine objects. No file writes. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RAYMAN2_REGRESS 1
#define GAM_C_CustBitProjectile 1u
#define C_AlwaysObjectType 65536
#define GAM_C_Active 4u
#define GAM_C_DesactivateAtAll 8u
#define GAM_C_CustBitOutOfVisibility 2048u
#define GAM_C_Always 1u
#define E_EM_ModePlaying 1
static unsigned long GAM_g_ulEngineTrameNumber = 42UL, reactions;
#define _stricmp strcmp

typedef struct TestObject {
    int otObjectPersonalType, otObjectFamilyType, otObjectModelType;
    unsigned ucHitPoints, ulCustomBits, ucMiscFlags, ucHitPointsMax, ucHitPointsMaxMax;
    struct TestObject *hFirstElementDyn, *hNextBrotherDyn;
#ifdef OSO_COUNTER_TARGETING
    double *hGlobalMatrix;
#endif
} HIE_tdstSuperObject, *MS_tdxHandleToStandardGame;
typedef HIE_tdstSuperObject Obj;
static Obj heroes[4], shots[4], *creators[4], enemy, *gp_stDynamicWorld = &enemy;
static struct { unsigned long ulMaxNumberOfAlways; Obj *d_stAlwaysSuperObject;
    Obj **d_hAlwaysGenerator; } g_stAlways = {4, shots, creators};
static struct { Obj *g_hMainActor; char szLevelName[16]; int eEngineMode; }
    g_stEngineStructure = {heroes, "test", 1};
static struct { struct { uint64_t lease; } slot[4]; } oso_native;
static unsigned connected = 15, participants = 15, oso_new_deaths, dead;
enum { OSO_FREE_PLAY, OSO_SCRIPTED_PART, OSO_BOSS_FIGHT };
static int encounter, scene;
int oso_scene_active(void) { return scene; }
int oso_encounter_kind(void) { return encounter; }
int oso_boss_active(void) { return encounter==OSO_BOSS_FIGHT && !scene; }
unsigned oso_combat_roster(void) { return connected & participants; }
int oso_dead_mask(void) { return (int)dead; }
static int client, oso_source, paused;
static Obj *terminal;
static unsigned long epoch=1;
static unsigned long current_tick=1;
static const char *remote_map="test";
unsigned long oso_snapshot_tick(void) { return current_tick; }
const char *oso_level(void) { return remote_map; }
unsigned oso_hero_terminal(void *actor) { return actor==terminal ? 22u : 0u; }
unsigned long oso_snapshot_epoch(void) { return epoch; }
int oso_dead(void) { return (int)dead; }
int oso_party_paused(void) { return paused; }
static int paired_max;
int oso_health(int slot, int *maximum)
{
    assert(slot >= 1 && slot <= 4);
    *maximum = paired_max;
    return paired_max ? 1 : -1;
}

static void *oso_player_actor(int seat)
{
    assert(seat >= 1 && seat <= 4);
    return (connected & (1u << (seat-1))) ? &heroes[seat-1] : NULL;
}
#ifndef OSO_COUNTER_TARGETING
static int oso_is_player_actor(Obj *a)
{
    int i;
    for (i=1; i<=4; ++i) if (a == oso_player_actor(i)) return 1;
    return 0;
}
#endif
static const char *test_players;
static const char *test_env(const char *key)
{
    if (!strcmp(key,"OSO_PLAYERS")) return test_players;
    return !strcmp(key,"OSO_DIR") ? "." : NULL;
}
#define getenv test_env
#define oso_seat() client
#define oso_std(o) (o)
static const char *family_name = "crab", *model_name = "MIC_Krab";
static int rebound_test;
#define oso_type_label(out,idx,model) strcpy(out,(idx)==50 ? "Lums" : (idx)==51 ? "BNT_grappinable" : \
    rebound_test && (idx)==5 ? ((model) ? "Alw_Projectile_" : "projectiles") : (model) ? model_name : family_name)
static int phase;
static unsigned anchor_reflex;
int oso_reflex(void *actor,unsigned ordinal) { return actor && ordinal==anchor_reflex; }
static void *retired;
static int test_projectile_phase(const Obj *shot)
{
    if (rebound_test && (shot==shots || shot==shots+2)) return 2;
    if (rebound_test && (shot==shots+1 || shot==shots+3)) return 3;
    return shot ? phase : 0;
}
#define OSO_GRAPPLE_PHASE(o) test_projectile_phase(o)
#define HIE_fn_hGetSuperObjectObject(o) (o)
#define fn_vKillEngineObjectOrAlwaysByPointer(o) (retired=(o))
#define OSO_COMBAT_TARGETING 1
#include "../abilities/oso_grapple_progress.h"
static int world_unlock=-1;
int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==34);
    if (world_unlock<0) return 0;
    *value=world_unlock ? 1u<<6 : 1u<<5;
    return 1;
}
#ifdef OSO_COUNTER_TARGETING
static int oso_grapple_phase(Obj *so) { return test_projectile_phase(so); }
#include "../targeting/oso_targeting.h"
#else
#define oso_enemy_family(o,out) (strcpy(out,"crab") != NULL)
#define oso_react_enemy(o) (++reactions)
#include "../targeting/oso_eligible.h"
#endif
#include "oso_combat_pool.h"
#include "../world/oso_credit_ledger.h"
/* The linked-switch fixture checks graph identity; inject its verdict here. */
static Obj *guarded_controller;
static int oso_cs_kill_guard(Obj *victim) { return victim==guarded_controller; }
#include "oso_combat.h"
/* The pilot/serial observer is exercised separately in test_razor_charge. */
static int beam_site,beam_end;
unsigned oso_charge_damage(void *target,void *next,uint64_t *serial)
{
    if (next!=&beam_site || !target) return 0;
    *serial=92;
    return 4;
}
int oso_charge_finish(void *target,uint64_t serial,unsigned owner,unsigned before,unsigned after)
{
    assert(target && serial==92 && owner==4);
    return beam_end && before==after+1;
}
void oso_razor_sub(void *from,void *to,int sub,unsigned amount,int owner)
{ (void)from; (void)to; (void)sub; (void)amount; (void)owner; }
static unsigned rebound_count,rebound_cause;
static OsoCombatEvent rebound_event;
void oso_ri_loss(void *target,const OsoCombatEvent *e,unsigned cause)
{
    if (rebound_test) {
        assert(((Obj *)target)->otObjectPersonalType==19);
        assert(cause==rebound_cause && e->owner==rebound_event.owner);
        assert(e->before==rebound_event.before && e->after==rebound_event.after);
    }
}
void oso_razor_hit(void *target,const OsoCombatEvent *e,unsigned cause)
{
    if (rebound_test) {
        assert(((Obj *)target)->otObjectPersonalType==19);
        ++rebound_count;
        rebound_event=*e;
        rebound_cause=cause;
    }
}
static int damage_code(int token)
{
    assert(token<=1 || token>=OSO_DAMAGE_BASE);
    return token>=OSO_DAMAGE_BASE ? (token&31) : token;
}
#define GAM_C_CustBitRayman 2u
#define GAM_C_CustBitCollectable 4u
#define HIE_fn_SO_bIsSuperimposed(o) 0
#define fn_vStandardGameSetHitPointsMaxMax(o,n) ((o)->ucHitPointsMaxMax=(n))
#define fn_vStandardGameSetHitPointsMax(o,n) ((o)->ucHitPointsMax=(n))
#define fn_vStandardGameSetHitPoints(o,n) ((o)->ucHitPoints=(n))
#include "oso_scaling.h"
unsigned oso_party_size(void) { return oso_scale_party(connected); }
unsigned oso_active_roster(void) { return connected; }

static void test_projectile_direction(void)
{
    int i;
    Obj lum={72,50,51},other={73,50,51};
    int collider;
    int busy[4]={20,0,21,0},charge[4]={1750,2500,0,700};
    Obj *owner;
    const char *saved_family=family_name, *saved_model=model_name;
    Obj *shot=shots, *child=shots+1;
    family_name="projectiles";
    model_name="Alw_Projectile_";
    shot->otObjectPersonalType=C_AlwaysObjectType;
    shot->ulCustomBits=GAM_C_CustBitProjectile;
    *child=*shot;
    ++child->otObjectPersonalType;
    for (i=0;i<4;++i) {
        creators[0]=heroes+i;
        oso_record_generator(0,shot,creators[0]);
        assert(oso_projectile_direction(shot,heroes,1)==heroes);
        assert(oso_projectile_direction(shot,heroes,2)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,3)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,4)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,5)==heroes+i); /* linked origin */
        assert(oso_projectile_direction(shot,heroes,6)==heroes+i); /* inherited velocity */
        assert(oso_projectile_direction(shot,heroes,-2002)==heroes); /* diagnostic only */
        assert(oso_projectile_direction(shot,heroes,-1009)==heroes); /* variable */
        assert(oso_projectile_direction(shot,heroes,7)==heroes);
        assert(oso_projectile_direction(shot,&enemy,6)==&enemy);
        assert(oso_projectile_direction(shot,&enemy,5)==&enemy);
        assert(oso_projectile_direction(shot,heroes,-2)==heroes);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_projectile_direction(shot,heroes,2)==heroes);
        assert(oso_projectile_direction(shot,heroes,3)==heroes);
        assert(oso_projectile_direction(shot,heroes,4)==heroes);
        assert(oso_projectile_direction(shot,heroes,5)==heroes);
        assert(oso_projectile_direction(shot,heroes,6)==heroes);
        --GAM_g_ulEngineTrameNumber;
        assert(oso_projectile_direction(shot,heroes+1,1)==heroes+1);
        assert(oso_projectile_direction(shot,&enemy,2)==&enemy);
        assert(oso_projectile_direction(shot,NULL,2)==NULL);
        assert(oso_projectile_direction(heroes+i,heroes,1)==heroes);
        assert(g_stEngineStructure.g_hMainActor==heroes);

        /* GLob_30 sometimes processes the first AI tick after allocation.
         * Only a first RelativeVector opens the one-tick launch window. */
        oso_record_generator(0,shot,creators[0]);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_projectile_direction(shot,heroes,5)==heroes);
        assert(oso_projectile_direction(shot,heroes,3)==heroes);
        --GAM_g_ulEngineTrameNumber;
        oso_record_generator(0,shot,creators[0]);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_projectile_direction(shot,&enemy,3)==&enemy);
        assert(oso_projectile_direction(shot,heroes,3)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,6)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,4)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,5)==heroes+i);
        assert(oso_projectile_direction(shot,heroes,2)==heroes+i);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_projectile_direction(shot,heroes,3)==heroes);
        GAM_g_ulEngineTrameNumber-=2;
        oso_record_generator(0,shot,creators[0]);
        phase=1;
        /* Idle P2 must not see the busy P1 gate. The charge read and
         * following reset address one shooter even when P1 has a charge. */
        assert(oso_launch_reference(shot,heroes,0)==heroes+i);
        owner=oso_launch_reference(shot,heroes,9);
        assert(owner==heroes+i && busy[owner-heroes]==busy[i]);
        owner=oso_launch_reference(shot,heroes,19);
        assert(owner==heroes+i && charge[owner-heroes]==charge[i]);
        if (i==1) {
            assert(!busy[((Obj *)oso_launch_reference(shot,heroes,9))-heroes]);
            assert(charge[owner-heroes]>=2000);
            charge[owner-heroes]=0;
            assert(charge[1]==0 && charge[0]==1750);
        }
        assert(oso_launch_reference(shot,heroes,107)==heroes);
        assert(oso_launch_reference(shot,heroes,99)==heroes);
        assert(oso_launch_reference(shot,&enemy,9)==&enemy);
        ++oso_native.slot[i].lease;
        assert(oso_launch_reference(shot,heroes,19)==heroes);
        --oso_native.slot[i].lease;
        scene=1;
        assert(oso_launch_reference(shot,heroes,9)==heroes);
        scene=0;
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_launch_reference(shot,heroes,9)==heroes+i);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_launch_reference(shot,heroes,9)==heroes);
        GAM_g_ulEngineTrameNumber-=2;
        assert(oso_grapple_gate(shot,heroes)==heroes);
        assert(oso_grapple_link(shot,heroes)==heroes);
        phase=2;
        assert(oso_launch_reference(shot,heroes,9)==heroes);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_grapple_gate(shot,heroes)==heroes+i);
        world_unlock=0;
        assert(oso_grapple_gate(shot,heroes)==NULL);
        assert(oso_grapple_gate(shot,&enemy)==&enemy);
        world_unlock=1;
        assert(oso_grapple_gate(shot,heroes)==heroes+i);
        world_unlock=-1;
        assert(oso_grapple_gate(shot,&enemy)==&enemy);
        assert(oso_grapple_link(shot,heroes)==heroes);
        scene=1;
        assert(oso_grapple_gate(shot,heroes)==NULL);
        scene=0;
        for (phase=4;phase>=3;--phase) {
            assert(oso_grapple_link(shot,heroes)==heroes+i);
            assert(oso_grapple_link(shot,&enemy)==&enemy);
            assert(oso_grapple_link(shot,heroes+3)==heroes+3);
            assert(oso_grapple_gate(shot,heroes)==heroes+i);
            client=1;
            assert(oso_grapple_link(shot,heroes)==heroes);
            client=0;
            ++oso_native.slot[i].lease;
            assert(oso_grapple_gate(shot,heroes)==NULL);
            retired=NULL;
            oso_combat_react(shot);
            assert(retired==shot);
            --oso_native.slot[i].lease;
        }
        dead=1u<<i;
        assert(oso_grapple_gate(shot,heroes)==NULL);
        dead=0;
        phase=0;
        --GAM_g_ulEngineTrameNumber;
    }
    creators[1]=shot;
    oso_record_generator(1,child,shot);
    assert(oso_damage_generator(child,1)==4);
    phase=1;
    assert(oso_launch_reference(child,heroes,19)==heroes);
    phase=4;
    assert(oso_grapple_link(child,heroes)==heroes);
    phase=0;
    assert(oso_projectile_direction(child,heroes,2)==heroes);
    assert(oso_projectile_direction(child,heroes,5)==heroes);
    assert(oso_projectile_direction(child,heroes,6)==heroes);
    oso_forget_generator(1);
    creators[0]=&enemy;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    oso_record_generator(0,shot,&enemy);
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    assert(oso_projectile_direction(shot,heroes,5)==heroes);
    assert(oso_projectile_direction(shot,heroes,6)==heroes);
    creators[0]=heroes+1;
    oso_record_generator(0,shot,creators[0]);
    ++oso_native.slot[1].lease;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    assert(oso_projectile_direction(shot,heroes,5)==heroes);
    assert(oso_projectile_direction(shot,heroes,6)==heroes);
    --oso_native.slot[1].lease;
    assert(oso_projectile_direction(shot,heroes,2)==heroes+1);
    connected=13;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    connected=15;
    participants=13;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    participants=15;
    dead=2;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    dead=0;
    oso_new_deaths=2;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    oso_new_deaths=0;
    client=1;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    client=0;
    scene=1;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    scene=0;
    encounter=OSO_SCRIPTED_PART;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    encounter=OSO_BOSS_FIGHT;
    assert(oso_projectile_direction(shot,heroes,2)==heroes+1);
    encounter=OSO_FREE_PLAY;
    model_name="Alw_Effect";
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    model_name="Alw_Projectile_";
    family_name="effect";
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    family_name="projectiles";
    shot->ulCustomBits=0;
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    shot->ulCustomBits=GAM_C_CustBitProjectile;
    creators[0]=heroes+1;
    oso_record_generator(0,shot,creators[0]);
    phase=2;
    anchor_reflex=1;
    assert(oso_impact_write(shot,&lum,&collider,0,9));
    assert(oso_grapple_anchor(&lum,heroes,59)==heroes);
    assert(oso_impact_write(shot,&lum,&collider,0,10));
    phase=3;
    assert(oso_grapple_anchor(&lum,heroes,59)==heroes+1);
    assert(oso_grapple_anchor(&other,heroes,59)==heroes);
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes);
    assert(oso_grapple_anchor(&lum,&enemy,59)==&enemy);
    anchor_reflex=2;
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes+1);
    ++oso_native.slot[1].lease;
    assert(oso_grapple_anchor(&lum,heroes,9)==NULL);
    --oso_native.slot[1].lease;
    oso_forget_generator(0);
    assert(oso_grapple_anchor(&lum,heroes,9)==NULL);
    oso_record_generator(0,shot,creators[0]);
    assert(oso_grapple_anchor(&lum,heroes,9)==NULL); /* reused by same owner */
    oso_combat_reset();
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes);
    phase=0;
    anchor_reflex=0;
    oso_forget_generator(0);
    assert(oso_projectile_direction(shot,heroes,2)==heroes);
    family_name=saved_family;
    model_name=saved_model;
    memset(shots,0,sizeof shots);
    memset(creators,0,sizeof creators);
}

static void test_grapple_visibility(void)
{
    unsigned long frame=GAM_g_ulEngineTrameNumber;
    Obj lum={72,50,51},other={73,50,51};
    int i,collider;
    const char *saved_family=family_name, *saved_model=model_name;
    family_name="projectiles";
    model_name="Alw_Projectile_";
    lum.ucMiscFlags=other.ucMiscFlags=GAM_C_Active;
    lum.ulCustomBits=GAM_C_CustBitOutOfVisibility;
    shots[0].otObjectPersonalType=C_AlwaysObjectType;
    shots[0].ulCustomBits=GAM_C_CustBitProjectile;
    anchor_reflex=1;
    for (i=0;i<4;++i) {
        heroes[i].ucMiscFlags=GAM_C_Active;
        creators[0]=heroes+i;
        phase=2;
        oso_record_generator(0,shots,creators[0]);
        assert(oso_impact_write(shots,&lum,&collider,0,10));
        assert(!oso_grapple_due(&lum)); /* Flight alone cannot wake a Lum. */
        phase=4;
        assert(oso_grapple_due(&lum)==(i>0));
        phase=3;
        assert(oso_impact_consume(&lum,&collider,10));
        assert(!oso_grapple_due(&other) && !oso_grapple_due(NULL));
        assert(oso_grapple_due(&lum)==(i>0));
        anchor_reflex=2;
        assert(oso_grapple_due(&lum)==(i>0));
        assert(oso_grapple_anchor(&lum,heroes,9)==heroes+i);
        anchor_reflex=3;
        assert(!oso_grapple_due(&lum));
        anchor_reflex=2;
        oso_forget_generator(0);
        assert(oso_grapple_anchor(&lum,heroes,9)==NULL);
        assert(oso_grapple_due(&lum)==(i>0));
        GAM_g_ulEngineTrameNumber+=6;
        assert(oso_grapple_due(&lum)==(i>0));
        ++GAM_g_ulEngineTrameNumber;
        assert(!oso_grapple_due(&lum));
        anchor_reflex=1;
        oso_combat_reset();
    }

#define GRAPPLE_WRITE() do { phase=2; oso_record_generator(0,shots,creators[0]); \
    assert(oso_impact_write(shots,&lum,&collider,0,10)); phase=3; } while (0)
    creators[0]=heroes+1;
    GRAPPLE_WRITE();
    assert(oso_grapple_due(&lum));
    client=1; assert(!oso_grapple_due(&lum)); client=0;
    paused=1; assert(!oso_grapple_due(&lum)); paused=0;
    scene=1; assert(!oso_grapple_due(&lum)); scene=0;
    encounter=OSO_SCRIPTED_PART; assert(!oso_grapple_due(&lum)); encounter=OSO_FREE_PLAY;
    g_stEngineStructure.eEngineMode=0; assert(!oso_grapple_due(&lum)); g_stEngineStructure.eEngineMode=1;
    dead=2; assert(!oso_grapple_due(&lum)); dead=0;
    oso_new_deaths=2; assert(!oso_grapple_due(&lum)); oso_new_deaths=0;
    participants=13; assert(!oso_grapple_due(&lum)); participants=15;
    lum.ucMiscFlags=0; assert(!oso_grapple_due(&lum));
    lum.ucMiscFlags=GAM_C_Active|GAM_C_DesactivateAtAll; assert(!oso_grapple_due(&lum));
    lum.ucMiscFlags=GAM_C_Active;
    ++lum.otObjectPersonalType; assert(!oso_grapple_due(&lum)); --lum.otObjectPersonalType;
    ++lum.otObjectModelType; assert(!oso_grapple_due(&lum)); --lum.otObjectModelType;
    heroes[1].ucHitPoints=0; assert(!oso_grapple_due(&lum)); heroes[1].ucHitPoints=5;
    assert(oso_grapple_due(&lum) && lum.ulCustomBits==GAM_C_CustBitOutOfVisibility);
    anchor_reflex=2;
    oso_forget_generator(0);
    ++oso_native.slot[1].lease; assert(!oso_grapple_due(&lum)); --oso_native.slot[1].lease;
    assert(oso_grapple_due(&lum));
    anchor_reflex=1; assert(!oso_grapple_due(&lum));
    anchor_reflex=2;
    oso_record_generator(0,shots,creators[0]);
    assert(!oso_grapple_due(&lum)); /* Even a same-hero reuse cancels release. */
    anchor_reflex=1;
    assert(!oso_impact_consume(&lum,&collider,10)); /* Retired report consumed once. */
    assert(oso_impact_consume(&lum,&collider,10));
    GRAPPLE_WRITE();
    phase=4;
    assert(oso_grapple_due(&lum));
    anchor_reflex=2;
    oso_forget_generator(0);
    assert(!oso_grapple_due(&lum)); /* Never observed phase 3. */
    GRAPPLE_WRITE();
    assert(oso_grapple_due(&lum));
    connected=13; oso_expire_generators(); connected=15;
    assert(!oso_grapple_due(&lum));
    oso_forget_generator(0);
    assert(!oso_grapple_due(&lum)); /* EXPIRE followed by RELEASE. */
    /* A departed swinger can leave the off-camera anchor waiting in
       reflex 2. Only the exact expired shot may finish its native poll. */
    for (i=1;i<4;i++) {
        uint64_t serial;
        creators[0]=heroes+i;
        anchor_reflex=1;
        GRAPPLE_WRITE();
        serial=oso_direct_serial(shots,0);
        assert(serial && oso_grapple_due(&lum));
        connected=15u^(1u<<i);
        if (i!=2) oso_expire_generators();
        else oso_forget_generator(0); /* native teardown first */
        assert(!oso_grapple_due(&lum)); /* no new attachment */
        anchor_reflex=2;
        assert(!oso_direct_serial(shots,0) && !oso_recent_grapple_release(0,serial));
        assert(oso_recent_grapple_departure(0,serial) && oso_grapple_due(&lum));
        assert(!oso_grapple_anchor(&lum,heroes,9));
        assert(!oso_grapple_due(&other));
        paused=1; assert(!oso_grapple_due(&lum)); paused=0;
        scene=1; assert(!oso_grapple_due(&lum)); scene=0;
        participants=0; assert(!oso_grapple_due(&lum)); participants=15;
        connected=15; ++oso_native.slot[i].lease;
        assert(!oso_grapple_due(&lum) && !oso_grapple_anchor(&lum,heroes,9));
        --oso_native.slot[i].lease;
        connected=15u^(1u<<i);
        GAM_g_ulEngineTrameNumber+=5;
        oso_forget_generator(0); /* must not restart the six-tick window */
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_grapple_due(&lum));
        if (i==3) {
            oso_record_generator(0,shots,heroes);
            assert(!oso_recent_grapple_departure(0,serial) && !oso_grapple_due(&lum));
        }
        ++GAM_g_ulEngineTrameNumber;
        assert(!oso_grapple_due(&lum));
        connected=15;
        oso_combat_reset();
    }
    creators[0]=heroes+1;
    anchor_reflex=1;
    GRAPPLE_WRITE();
    assert(oso_impact_write(NULL,&lum,&collider,10,10));
    oso_forget_generator(0);
    assert(oso_impact_consume(&lum,&collider,10)); /* Native replacement. */
    GRAPPLE_WRITE();
    oso_forget_generator(0);
    assert(oso_impact_consume(&lum,&other,10)); /* Other collider. */
    GRAPPLE_WRITE();
    assert(oso_impact_consume(&lum,&collider,10)); /* Fresh hit. */
    oso_forget_generator(0);
    GRAPPLE_WRITE();
    oso_forget_generator(0);
    phase=2;
    oso_record_generator(0,shots,creators[0]);
    assert(oso_impact_write(shots,&other,&other,0,10));
    phase=3;
    assert(!oso_grapple_due(&lum) && oso_grapple_due(&other));
    assert(!oso_impact_consume(&lum,&collider,10)); /* Old A while swinging on B. */
    assert(oso_impact_consume(&other,&other,10));
    oso_forget_generator(0);

    /* Two overlapping swings on one Lum. The second collider is queued
     * until both players have left and must not reopen reflex 2. */
    GRAPPLE_WRITE();
    assert(oso_impact_consume(&lum,&collider,10));
    anchor_reflex=2;
    assert(oso_grapple_due(&lum));
    creators[1]=heroes;
    shots[1]=shots[0];
    ++shots[1].otObjectPersonalType;
    phase=2;
    oso_record_generator(1,shots+1,creators[1]);
    assert(oso_impact_write(shots+1,&lum,&collider,0,10));
    phase=3;
    oso_forget_generator(0);
    assert(oso_grapple_anchor(&lum,heroes,9)==heroes);
    oso_forget_generator(1);
    assert(oso_grapple_anchor(&lum,heroes,9)==NULL);
    anchor_reflex=1;
    assert(!oso_impact_consume(&lum,&collider,10));
    assert(oso_impact_consume(&lum,&collider,10));
    GRAPPLE_WRITE();
    oso_combat_reset();
    assert(!oso_grapple_due(&lum));
    oso_forget_generator(0);
    assert(oso_impact_consume(&lum,&collider,10));
#undef GRAPPLE_WRITE
    phase=anchor_reflex=0;
    family_name=saved_family;
    model_name=saved_model;
    for (i=0;i<4;++i) heroes[i].ucMiscFlags=GAM_C_Active;
    GAM_g_ulEngineTrameNumber=frame;
    memset(shots,0,sizeof shots);
    memset(creators,0,sizeof creators);
}

/* Bast_22 explosion model 11 reports priority 100 to the machine panels.
 * The controller counts invalid actors after each panel removes itself.
 * Even with a previous P2 shot in the pool slot this is a native event. */
static void test_machine_panels(void)
{
    const int ids[]={19,22,23};
    const char *saved_family=family_name, *saved_model=model_name;
    Obj barrel={20,16,20}, panel={0,14,18};
    int collider;
    unsigned cause, i;
    strcpy(g_stEngineStructure.szLevelName,"Bast_22");
    test_players="2";
    shots[0].otObjectPersonalType=C_AlwaysObjectType;
    shots[0].ulCustomBits=GAM_C_CustBitProjectile;
    creators[0]=heroes+1;
    oso_record_generator(0,shots,heroes+1);
    assert(oso_combat_source(shots,&cause)==2 && cause==OSO_CAUSE_GENERATOR);

    shots[0].ulCustomBits=0;
    creators[0]=&barrel;
    oso_record_generator(0,shots,&barrel);
    assert(oso_shots[0].serial && !oso_shots[0].seat && !oso_shots[0].parent);
    assert(!oso_combat_source(shots,&cause) && cause==OSO_CAUSE_UNKNOWN);
    assert(!oso_known_player_effect(shots,0));
    family_name="sparadrap_metal";
    model_name="STN_sparadrap_m";
    panel.ucMiscFlags=GAM_C_Active;
    for (i=0;i<sizeof ids/sizeof *ids;++i) {
        panel.otObjectPersonalType=ids[i]-1;
        assert(!oso_replicated_enemy(&panel));
        assert(oso_impact_write(shots,&panel,&collider,0,100));
        assert(oso_impact_write(shots,&panel,&collider,100,100));
        oso_impact_field(&panel,&collider,100,0,1.0);
        assert(oso_impact_consume(&panel,&collider,100));
        assert(!oso_impact_find(&panel)->actor && !oso_switch_hit.actor);
        assert(oso_combat_script(&panel,&panel,0,0));
        assert(!oso_combat_entries[0].victim.life);
    }
    oso_forget_generator(0);
    creators[0]=NULL;
    shots[0]=(Obj){0};
    strcpy(g_stEngineStructure.szLevelName,"test");
    family_name=saved_family;
    model_name=saved_model;
    test_players=NULL;
}

static void test_switch_hit(void)
{
    Obj button={0};
    unsigned long mask=GAM_C_CustBitOutOfVisibility;
    int collider;
    button.otObjectPersonalType=27;
    button.otObjectFamilyType=20;
    button.otObjectModelType=22;
    button.ucMiscFlags=GAM_C_Active;
    button.ulCustomBits=mask;
    family_name="interrupteur";
    model_name="OLD_interrupteu";
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    heroes[1].ucHitPoints=10;
    heroes[1].ucMiscFlags=GAM_C_Active;
    creators[0]=heroes+1;
    shots[0].otObjectPersonalType=C_AlwaysObjectType;
    shots[0].ulCustomBits=GAM_C_CustBitProjectile;
    oso_record_generator(0,shots,heroes+1);
#define BUTTON_WRITE(source) assert(oso_impact_write(source,&button,&collider,0,1))
#define BUTTON_READ() assert(oso_impact_consume(&button,&collider,1))
#define BUTTON_TEST() oso_switch_visible(&button,&button,mask)
    BUTTON_WRITE(shots); BUTTON_READ(); assert(!BUTTON_TEST()); /* offline */
    test_players="2";
    client=2;
    BUTTON_WRITE(shots); BUTTON_READ(); assert(!BUTTON_TEST());
    client=0;
    BUTTON_WRITE(shots);
    GAM_g_ulEngineTrameNumber+=4;
    BUTTON_READ(); assert(BUTTON_TEST()); assert(!BUTTON_TEST());
    assert(button.ulCustomBits==mask && !oso_impact_find(&button)->actor);
    BUTTON_READ(); assert(!BUTTON_TEST()); /* priority alone */
    BUTTON_WRITE(NULL); BUTTON_READ(); assert(!BUTTON_TEST());
    BUTTON_WRITE(heroes+1); BUTTON_READ(); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots);
    assert(oso_impact_write(&enemy,&button,&collider,1,1));
    BUTTON_READ(); assert(!BUTTON_TEST()); /* mixed ownership */
    BUTTON_WRITE(shots); assert(oso_impact_consume(&button,&enemy,1)); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); assert(oso_impact_consume(&button,&collider,2)); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); GAM_g_ulEngineTrameNumber+=5; BUTTON_READ(); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); BUTTON_READ(); ++GAM_g_ulEngineTrameNumber; assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); BUTTON_READ();
    assert(!oso_switch_visible(&button,&enemy,mask)); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); BUTTON_READ();
    assert(!oso_switch_visible(&button,&button,mask>>1)); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); BUTTON_READ(); ++oso_native.slot[1].lease; assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); BUTTON_READ(); assert(!BUTTON_TEST()); /* stale projectile */
    --oso_native.slot[1].lease;
    BUTTON_WRITE(shots); BUTTON_READ(); dead=2; assert(!BUTTON_TEST()); dead=0;
    BUTTON_WRITE(shots); BUTTON_READ(); heroes[1].ucHitPoints=0; assert(!BUTTON_TEST());
    heroes[1].ucHitPoints=10;
    BUTTON_WRITE(shots); BUTTON_READ(); model_name="different"; assert(!BUTTON_TEST());
    model_name="OLD_interrupteu";
    BUTTON_WRITE(shots); BUTTON_READ(); oso_combat_reset(); assert(!BUTTON_TEST());
    BUTTON_WRITE(shots); BUTTON_READ(); assert(BUTTON_TEST());
    oso_forget_generator(0);
#undef BUTTON_WRITE
#undef BUTTON_READ
#undef BUTTON_TEST
}

static int clark_shot(Obj *boss,int owner,int priority,int field,double real,unsigned amount)
{
    int collider;
    creators[0]=heroes+owner-1;
    oso_record_generator(0,shots,creators[0]);
    assert(oso_impact_write(shots,boss,&collider,0,priority));
    oso_impact_field(boss,&collider,priority,field,real);
    oso_forget_generator(0);
    assert(oso_impact_consume(boss,&collider,priority));
    oso_operand_begin(boss);
    oso_operand_read(boss,&collider,field,real);
    return oso_operand_end(boss,boss,amount,oso_combat_begin(boss,boss,1,amount));
}

static void rhop_report(Obj *boss,int owner,int *collider,int kind,int previous)
{
    unsigned index=owner%2;
    shots[index]=(Obj){C_AlwaysObjectType+index,0,0,1,GAM_C_CustBitProjectile};
    creators[index]=heroes+owner-1;
    oso_record_generator(index,shots+index,creators[index]);
    assert(oso_impact_write(shots+index,boss,collider,previous,10));
    if (kind>=0) oso_rhop_type(boss,collider,(unsigned)kind);
    oso_forget_generator(index);
}

static void test_direct_collision_damage(void)
{
    Obj victim={15,1,1,8,0,GAM_C_Active,8};
    int i,token,collider;
    uint64_t before=oso_kill_sequence;
    family_name="araignee"; model_name="ARG_Araignee";
    strcpy(g_stEngineStructure.szLevelName,"GLob_30");
    connected=participants=15;
    encounter=OSO_FREE_PLAY;
    client=scene=paused=dead=oso_new_deaths=0;
    oso_combat_reset();
    for (i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=9650+i;
    }
    for (i=0;i<5;i++) {
        int field=i==3 ? 2 : 0;
        assert(oso_impact_write(heroes+2,&victim,&collider,0,10));
        oso_impact_field(&victim,&collider,i==2 ? 11 : 10,field,i==0 ? 1.0 : 2.0);
        if (i==1) assert(oso_impact_write(heroes+3,&victim,&collider,10,10));
        assert(oso_impact_consume(&victim,&collider,10));
        oso_operand_begin(&victim);
        oso_operand_read(&victim,&collider,field,2.0);
        if (i==4) ++oso_native.slot[2].lease;
        token=oso_operand_end(&victim,&victim,2,oso_combat_begin(&victim,&victim,1,2));
        assert(token==(i==4 ? -1 : 1));
    }
    participants=7;
    assert(!oso_impact_write(heroes+3,&victim,&collider,0,10));
    participants=15;
    for (i=0;i<4;i++) {
        int field=i%2;
        assert(oso_impact_write(heroes+i,&victim,&collider,0,10));
        oso_impact_field(&victim,&collider,10,field,2.0);
        ++GAM_g_ulEngineTrameNumber;
        assert(oso_impact_consume(&victim,&collider,10));
        oso_operand_begin(&victim);
        oso_operand_read(&victim,&collider,field,2.0);
        token=oso_operand_end(&victim,&victim,2,oso_combat_begin(&victim,&victim,1,2));
        assert(damage_code(token)==1+OSO_CAUSE_DIRECT*8+i+1);
        victim.ucHitPoints-=2;
        oso_combat_end(&victim,token);
        oso_combat_end(&victim,token);
    }
    assert(oso_kill_sequence==before+1 && oso_combat_kills(4)==1);
    oso_combat_reset();
}

static void test_jano_attacks(void)
{
    Obj boss={40,15,18,0,0,GAM_C_Active,0};
    int lock;
    strcpy(g_stEngineStructure.szLevelName,"Vulca_20");
    family_name="jano"; model_name="OLD_jano_boss";
    client=scene=0;
    for (lock=0;lock<=1;++lock) {
        encounter=lock ? OSO_BOSS_FIGHT : OSO_FREE_PLAY;
        for (phase=1;phase<=24;++phase) {
            int attack=phase==2 || phase==7;
            assert(oso_jano_attack_phase(&boss)==(attack ? phase : 0));
            assert(oso_enemy_aim_mode(&boss)==(attack ? 2 : 0));
        }
    }
    phase=2;
    boss.ucHitPointsMax=5;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucHitPoints=6;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucHitPoints=5;
    assert(oso_enemy_aim_mode(&boss)==2);
    phase=19;
    assert(!oso_enemy_aim_mode(&boss));
    phase=7;
    client=1;
    assert(!oso_enemy_aim_mode(&boss));
    client=0; scene=1;
    assert(!oso_enemy_aim_mode(&boss));
    scene=0; encounter=OSO_SCRIPTED_PART;
    assert(!oso_enemy_aim_mode(&boss));
    encounter=OSO_FREE_PLAY;
    boss.ucMiscFlags=0;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucMiscFlags=GAM_C_Active|GAM_C_DesactivateAtAll;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucMiscFlags=GAM_C_Active;
    ++boss.otObjectModelType;
    assert(!oso_enemy_aim_mode(&boss));
    --boss.otObjectModelType;
    --boss.otObjectPersonalType;
    assert(!oso_enemy_aim_mode(&boss));
    phase=0;
}

static void test_whale_predators(void)
{
    Obj fish={23,16,22,0,0,GAM_C_Active,0};
    family_name="piranha"; model_name="MIC_PiranhaGobe";
    strcpy(g_stEngineStructure.szLevelName,"Whale_05");
    encounter=OSO_FREE_PLAY;
    client=scene=0;
    assert(oso_whale_predator(&fish) && oso_enemy_aim_mode(&fish)==1);
    strcpy(g_stEngineStructure.szLevelName,"Whale_10");
    assert(!oso_whale_predator(&fish));
    fish.otObjectFamilyType=15; fish.otObjectModelType=19;
    assert(!oso_whale_predator(&fish));
    fish.otObjectPersonalType=19;
    assert(oso_whale_predator(&fish));
    fish.otObjectPersonalType=20;
    assert(oso_whale_predator(&fish));
    client=1;
    assert(!oso_whale_predator(&fish));
    client=0; scene=1;
    assert(!oso_whale_predator(&fish));
    scene=0; encounter=OSO_SCRIPTED_PART;
    assert(!oso_whale_predator(&fish));
    encounter=OSO_FREE_PLAY;
    fish.ucMiscFlags|=GAM_C_Always;
    assert(!oso_whale_predator(&fish));
    fish.ucMiscFlags=GAM_C_Active|GAM_C_DesactivateAtAll;
    assert(!oso_whale_predator(&fish));
    fish.ucMiscFlags=GAM_C_Active;
    model_name="MIC_PiranhaSaut";
    assert(!oso_whale_predator(&fish));
}

static void test_plum_spider(void)
{
    Obj boss={72,21,26,2,0,GAM_C_Active,10};
    int token,collider;
    uint64_t before=oso_kill_sequence;
    family_name="araignee"; model_name="ARG_Araignee";
    strcpy(g_stEngineStructure.szLevelName,"Plum_20");
    connected=participants=15;
    encounter=OSO_FREE_PLAY;
    client=scene=paused=dead=oso_new_deaths=0;
    oso_combat_reset();
    assert(oso_boss_identity(&boss));
    for (phase=0;phase<=10;phase++)
        assert(oso_enemy_aim_mode(&boss)==(phase>=1 && phase<=9));
    phase=4;
    client=1;
    assert(!oso_enemy_aim_mode(&boss));
    client=0; scene=1;
    assert(!oso_enemy_aim_mode(&boss));
    scene=0; encounter=OSO_SCRIPTED_PART;
    assert(!oso_enemy_aim_mode(&boss));
    encounter=OSO_BOSS_FIGHT;
    assert(oso_enemy_aim_mode(&boss)==3);
    encounter=OSO_FREE_PLAY;
    boss.ucMiscFlags=0;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucMiscFlags=GAM_C_Active|GAM_C_DesactivateAtAll;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucMiscFlags=GAM_C_Active;
    boss.ucHitPointsMax=0;
    assert(!oso_enemy_aim_mode(&boss));
    boss.ucHitPointsMax=10;
    ++boss.otObjectModelType;
    assert(!oso_enemy_aim_mode(&boss));
    --boss.otObjectModelType;
    ++boss.otObjectFamilyType;
    assert(!oso_enemy_aim_mode(&boss));
    --boss.otObjectFamilyType;
    /* A direct hero report cannot bypass boss-specific checks. */
    heroes[2].ucHitPoints=heroes[2].ucHitPointsMax=5;
    heroes[2].ucMiscFlags=GAM_C_Active;
    oso_native.slot[2].lease=9450;
    assert(oso_impact_write(heroes+2,&boss,&collider,0,10));
    oso_impact_field(&boss,&collider,10,0,2.0);
    assert(oso_impact_consume(&boss,&collider,10));
    oso_operand_begin(&boss);
    oso_operand_read(&boss,&collider,0,2.0);
    assert(oso_operand_end(&boss,&boss,2,oso_combat_begin(&boss,&boss,1,2))==1);
    /* Reflex 2 consumes real field zero. Aim can pick somebody else,
     * but only the actual writer gets credit, even after shot release. */
    anchor_reflex=2;
    shots[0].otObjectPersonalType=C_AlwaysObjectType;
    shots[0].ulCustomBits=GAM_C_CustBitProjectile;
    creators[0]=heroes+2;
    oso_record_generator(0,shots,creators[0]);
    assert(oso_impact_write(shots,&boss,&collider,0,10));
    oso_impact_field(&boss,&collider,10,0,2.0);
    oso_forget_generator(0);
    ++GAM_g_ulEngineTrameNumber;
    assert(oso_impact_consume(&boss,&collider,10));
    oso_operand_begin(&boss);
    oso_operand_read(&boss,&collider,0,2.0);
    token=oso_operand_end(&boss,&boss,2,oso_combat_begin(&boss,&boss,1,2));
    assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+3);
    boss.ucHitPoints=0;
    oso_combat_end(&boss,token);
    assert(!oso_enemy_aim_mode(&boss));
    assert(oso_kill_sequence==before+1 && oso_combat_kills(3)==1);
    phase=anchor_reflex=0;
    oso_combat_reset();
}

/* Integrate both native mailboxes with the real allocation and damage
 * ledgers, including retirement before the boss reads the returned type. */
static void test_rhop_return(Obj *boss,int owner,int fault)
{
    int incoming,outgoing,token;
    unsigned before=boss->ucHitPoints,events=rebound_count;
    phase=19;
    ++GAM_g_ulEngineTrameNumber;
    oso_rebound_tick();
    shots[0]=(Obj){C_AlwaysObjectType,5,5,1,GAM_C_CustBitProjectile,GAM_C_Active};
    shots[1]=(Obj){C_AlwaysObjectType+1,13,15,1,0,GAM_C_Active};
    creators[0]=heroes+owner-1;
    creators[1]=boss;
    oso_record_generator(1,shots+1,boss);
    oso_record_generator(0,shots,creators[0]);
    oso_rebound_field(shots,shots+1,&incoming,0,10,OSO_RB_TYPE,0);
    oso_rebound_field(shots,shots+1,&incoming,10,10,OSO_RB_VECTOR,0);
    oso_rebound_field(shots,shots+1,&incoming,10,10,OSO_RB_REAL,0);
    oso_forget_generator(0);
    oso_rebound_consume(shots+1,&incoming,10);
    oso_rebound_get(shots+1,&incoming,OSO_RB_VECTOR,0);
    ++GAM_g_ulEngineTrameNumber;
    oso_rebound_tick();
    oso_rebound_field(shots+1,boss,&outgoing,0,100,OSO_RB_TYPE,2);
    oso_forget_generator(1);
    ++GAM_g_ulEngineTrameNumber;
    oso_rebound_tick();
    oso_rebound_consume(boss,&outgoing,100);
    oso_rebound_get(boss,&outgoing,OSO_RB_TYPE,2);
    token=oso_combat_begin(boss,boss,1,2);
    assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+owner);
    assert(oso_combat_begin(boss,boss,1,2)==1);
    if (fault==1) ++oso_native.slot[owner-1].lease;
    if (fault==2) phase=13;
    boss->ucHitPoints-=fault==3 ? 1 : 2;
    oso_combat_end(boss,token);
    oso_combat_end(boss,token);
    assert(rebound_count==events+1 && rebound_event.before==before &&
           rebound_event.after==boss->ucHitPoints && !rebound_event.defeated);
    assert(rebound_event.owner==(fault ? 0u : (unsigned)owner));
    assert(rebound_cause==(fault ? OSO_CAUSE_UNKNOWN : OSO_CAUSE_GENERATOR));
}

static void test_rhop_damage(void)
{
    Obj boss={19,16,19,36,0,GAM_C_Active,36};
    int i,token,collider;
    uint64_t before=oso_kill_sequence;
    family_name="Rhop"; model_name="SUN_Rhop_MK1";
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
    connected=participants=15;
    encounter=OSO_FREE_PLAY;
    client=scene=paused=dead=oso_new_deaths=0;
    oso_combat_reset();
    for (i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=8000+i;
    }
    phase=6;
    for (i=0;i<3;i++) {
        Obj *root=gp_stDynamicWorld;
        unsigned long frame=++GAM_g_ulEngineTrameNumber;
        token=oso_combat_begin(&boss,&boss,0,18);
        assert(token==OSO_RHOP_PHASE_RESET);
        assert(!oso_rhop_second_arena());
        boss.ucHitPoints=18;
        oso_combat_end(&boss,token);
        assert(oso_rhop_second_arena());
        if (!i) gp_stDynamicWorld=&boss;
        else if (i==1) --GAM_g_ulEngineTrameNumber;
        else oso_combat_reset();
        assert(!oso_rhop_second_arena());
        gp_stDynamicWorld=root;
        GAM_g_ulEngineTrameNumber=frame;
        assert(!oso_rhop_second_arena());
        boss.ucHitPoints=36;
    }
    phase=2; anchor_reflex=2;
    for (i=0;i<3;i++) {
        int owner=i+2;
        ++GAM_g_ulEngineTrameNumber;
        rhop_report(&boss,owner,&collider,1,0);
        assert(oso_impact_consume(&boss,&collider,10));
        assert(oso_combat_begin(&boss,&boss,1,2)==1); /* type 1 is evasion */
    }
    rebound_test=1;
    for (i=2;i<=4;i++) test_rhop_return(&boss,i,0);
    assert(boss.ucHitPoints==30 && oso_kill_sequence==before);
    for (i=1;i<=3;i++) test_rhop_return(&boss,2,i);
    rebound_test=0;
    phase=2;
    rhop_report(&boss,2,&collider,0,0);
    assert(oso_impact_consume(&boss,&collider,10));
    assert(oso_combat_begin(&boss,&boss,1,2)==1); /* different contact type */
    phase=9;
    rhop_report(&boss,2,&collider,1,0);
    assert(oso_impact_consume(&boss,&collider,10));
    assert(oso_combat_begin(&boss,&boss,1,2)==1); /* arena fall */
    phase=15;
    rhop_report(&boss,2,&collider,0,0);
    assert(oso_impact_consume(&boss,&collider,10));
    assert(oso_combat_begin(&boss,&boss,1,1)==1); /* wrong reflex */
    anchor_reflex=4;
    rhop_report(&boss,2,&collider,0,0);
    rhop_report(&boss,3,&collider,0,10);
    assert(oso_impact_consume(&boss,&collider,10));
    assert(oso_combat_begin(&boss,&boss,1,1)==1); /* mixed writers */
    rhop_report(&boss,2,&collider,0,0);
    GAM_g_ulEngineTrameNumber+=5;
    rhop_report(&boss,2,&collider,-1,10);
    assert(oso_impact_consume(&boss,&collider,10));
    assert(oso_combat_begin(&boss,&boss,1,1)==1); /* stale type */
    rhop_report(&boss,3,&collider,0,0);
    assert(oso_impact_consume(&boss,&collider,10));
    ++oso_native.slot[2].lease;
    assert(oso_combat_begin(&boss,&boss,1,1)==1); /* seat replacement */
    rhop_report(&boss,3,&collider,0,0);
    assert(oso_impact_consume(&boss,&collider,10));
    phase=12;
    assert(oso_combat_begin(&boss,&boss,1,1)==1); /* changed phase */
    phase=15;
    boss.ucHitPoints=2;
    for (i=0;i<2;++i) {
        int owner=i+2;
        ++GAM_g_ulEngineTrameNumber;
        rhop_report(&boss,owner,&collider,0,0);
        assert(oso_impact_consume(&boss,&collider,10));
        token=oso_combat_begin(&boss,&boss,1,1);
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+owner);
        --boss.ucHitPoints;
        oso_combat_end(&boss,token);
        oso_combat_end(&boss,token);
        assert(oso_kill_sequence==before+i);
    }
    assert(!oso_combat_kills(2) && oso_combat_kills(3)==1);
    assert(!oso_enemy_aim_mode(&boss) && encounter==OSO_FREE_PLAY);
    /* A real generator token must still survive final validation. Failed
     * post-checks and departed pilots keep their native but unowned loss. */
    for (i=0;i<3;i++) {
        ++GAM_g_ulEngineTrameNumber;
        boss.ucHitPoints=1;
        beam_end=i!=0;
        assert(oso_combat_begin(&boss,&boss,1,1)==1);
        token=oso_combat_begin_at(&boss,&boss,1,1,&beam_site);
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+4);
        if (i==1) ++oso_native.slot[3].lease;
        boss.ucHitPoints=0;
        oso_combat_end(&boss,token);
        oso_combat_end(&boss,token);
        assert(oso_kill_sequence==before+1+(i==2));
    }
    assert(oso_combat_kills(4)==1);
    phase=anchor_reflex=0;
    oso_combat_reset();
}

static void test_clark_damage(void)
{
    Obj boss={15,13,15,30,0,GAM_C_Active,30};
    int i,token;
    uint64_t before=oso_kill_sequence;
    Obj laser={17,15,17,3,0,GAM_C_Active,3};
    strcpy(g_stEngineStructure.szLevelName,"Morb_20");
    family_name="boite_laser"; model_name="MIC_BoiteDisco";
    guarded_controller=&laser;
    client=0;
    assert(oso_combat_script(&boss,&laser,0,0));
    client=2;
    assert(!oso_combat_script(&boss,&laser,0,0));
    assert(oso_combat_script(&boss,&laser,1,3));
    guarded_controller=NULL;
    assert(oso_combat_script(&boss,&laser,0,0));
    family_name="Clark"; model_name="SUN_Clarky";
    connected=participants=15;
    encounter=OSO_FREE_PLAY;
    client=scene=paused=dead=oso_new_deaths=0;
    oso_combat_reset();
    for (i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=7000+i;
    }
    shots[0]=(Obj){C_AlwaysObjectType,0,0,1,GAM_C_CustBitProjectile};
    gp_stDynamicWorld->hFirstElementDyn=&boss;
    oso_scale_enemies();
    gp_stDynamicWorld->hFirstElementDyn=NULL;
    assert(boss.ucHitPoints==75 && boss.ucHitPointsMax==75);
    phase=5;
    assert(oso_clark_contact_phase(&boss));
    scene=1; assert(!oso_clark_contact_phase(&boss)); scene=0;
    client=2; assert(!oso_clark_contact_phase(&boss)); client=0;
    assert(clark_shot(&boss,2,10,0,1,5)==1);
    phase=9;
    assert(!oso_clark_contact_phase(&boss));
    assert(clark_shot(&boss,2,10,0,2,2)==1);
    assert(clark_shot(&boss,2,10,1,1,5)==1);
    assert(clark_shot(&boss,2,10,0,1.2,5)==1);
    assert(clark_shot(&boss,2,10,0,2,5)==1);
    assert(clark_shot(&boss,2,5,0,1,5)==1);
    assert(clark_shot(&boss,2,10,0,52,4)==1);
    {
        int collider;
        /* Two simultaneous writers cannot combine into a credited hit,
         * even if one of them supplies the expected integer field. */
        shots[1]=shots[0];
        ++shots[1].otObjectPersonalType;
        for (i=0;i<2;++i) {
            creators[i]=heroes+i+1;
            oso_record_generator(i,shots+i,creators[i]);
            assert(oso_impact_write(shots+i,&boss,&collider,i ? 10 : 0,10));
            oso_impact_field(&boss,&collider,10,0,1.0);
            oso_forget_generator(i);
        }
        assert(oso_impact_consume(&boss,&collider,10));
        oso_operand_begin(&boss);
        oso_operand_read(&boss,&collider,0,1);
        assert(oso_operand_end(&boss,&boss,5,oso_combat_begin(&boss,&boss,1,5))==1);
    }
    assert(boss.ucHitPoints==75 && oso_kill_sequence==before);
    /* Walk distinct vulnerability windows at the four-player tier.
     * The fixture simulates native byte writes after the real proof. */
    for (i=0;i<15;i++) {
        int owner=(i+1)%4+1;
        if (i==3) {
            /* A shrinking roster preserves the 4/5 fraction between
             * vulnerability windows. No OWNER or KILL is synthesized. */
            test_players="4";
            gp_stDynamicWorld->hFirstElementDyn=&boss;
            participants=3;
            oso_scale_enemies();
            assert(boss.ucHitPoints==36 && boss.ucHitPointsMax==45);
            participants=7;
            oso_scale_enemies();
            assert(boss.ucHitPoints==48 && boss.ucHitPointsMax==60);
            participants=15;
            oso_scale_enemies();
            assert(boss.ucHitPoints==60 && boss.ucHitPointsMax==75);
            assert(oso_kill_sequence==before);
            gp_stDynamicWorld->hFirstElementDyn=NULL;
            test_players=NULL;
        }
        GAM_g_ulEngineTrameNumber+=125;
        token=clark_shot(&boss,owner,10,0,1,5);
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+owner);
        assert(boss.ucHitPoints==75-i*5);
        boss.ucHitPoints-=5;
        oso_combat_end(&boss,token);
        oso_combat_end(&boss,token);
        assert(oso_kill_sequence==before+(i==14));
    }
    assert(oso_combat_kills(4)==1 && !oso_combat_kills(1) &&
           !oso_combat_kills(2) && !oso_combat_kills(3));
    assert(!oso_enemy_aim_mode(&boss));
    phase=0;
    oso_combat_reset();
}

static void test_guest_rejoin(void)
{
    Obj guest={15,9,10,5,0,GAM_C_Active,0};
    unsigned inactive=GAM_C_DesactivateAtAll;
    client=3;
    family_name="araignee";
    model_name="ARG_Araignee";
    remote_map="GLob_30";
    strcpy(g_stEngineStructure.szLevelName,remote_map);
    current_tick=1925;
    assert(oso_enemy_frame(1925));
    assert(!oso_enemy_frame(1924) && !oso_enemy_frame(1926));
    ++epoch;
    assert(!oso_enemy_frame(1925) && !oso_enemy_frame(1925));
    current_tick=1926;
    assert(oso_enemy_frame(1926) && oso_enemy_frame(1926));
    current_tick=1925;
    client=0; assert(!oso_enemy_frame(1925)); client=3;
    remote_map="GLob_10"; assert(!oso_enemy_frame(1925)); remote_map="GLob_30";
    g_stEngineStructure.eEngineMode=0; assert(!oso_enemy_frame(1925));
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    /* A 5/0 prelude has no live proxy. Apply the actual GLob_30 pools. */
    assert(!oso_enemy_facing(&guest));
    oso_enemy_positioned(&guest,1925); assert(!oso_enemy_driven(&guest));
    assert(oso_apply_scaled_hp(&guest,6,6));
    assert(oso_apply_scaled_hp(&guest,9,9));
    assert(oso_enemy_facing(&guest));
    scene=1; assert(!oso_enemy_facing(&guest)); scene=0;
    encounter=OSO_SCRIPTED_PART; assert(!oso_enemy_facing(&guest)); encounter=OSO_FREE_PLAY;
    client=0; assert(oso_enemy_facing(&guest)); client=3;
    oso_enemy_positioned(&guest,1926); assert(oso_enemy_driven(&guest));
    guest.otObjectFamilyType++; assert(!oso_enemy_driven(&guest)); guest.otObjectFamilyType--;
    guest.ucMiscFlags=0; assert(!oso_enemy_driven(&guest)); guest.ucMiscFlags=GAM_C_Active;
    gp_stDynamicWorld=heroes; assert(!oso_enemy_driven(&guest)); gp_stDynamicWorld=&enemy;
    strcpy(g_stEngineStructure.szLevelName,"GLob_10"); assert(!oso_enemy_driven(&guest));
    strcpy(g_stEngineStructure.szLevelName,remote_map);
    ++epoch; assert(!oso_enemy_driven(&guest));
    oso_enemy_positioned(&guest,1); assert(oso_enemy_driven(&guest));
    /* Roster changes preserve the original base, including after a tier
     * change. Only a fresh paired death allows a guest script to remove. */
    assert(oso_apply_scaled_hp(&guest,12,12));
    guest.ucHitPoints=0;
    assert(!oso_enemy_facing(&guest));
    assert(!oso_confirmed_enemy_death(&guest));
    assert(oso_apply_scaled_hp(&guest,0,12));
    assert(oso_confirmed_enemy_death(&guest) && !oso_enemy_driven(&guest));
    ++epoch;
    assert(!oso_confirmed_enemy_death(&guest));
    assert(!oso_apply_scaled_hp(&guest,9,9));
    assert(oso_apply_scaled_hp(&guest,0,12) && oso_confirmed_enemy_death(&guest));
    assert(oso_dormant_enemy_pool(16,family_name,model_name,inactive,0,9));
    assert(!oso_dormant_enemy_pool(16,family_name,model_name,0,0,9));
    assert(!oso_dormant_enemy_pool(16,family_name,model_name,inactive|GAM_C_Active,0,9));
    assert(!oso_dormant_enemy_pool(16,family_name,model_name,inactive|GAM_C_Always,0,9));
    assert(!oso_dormant_enemy_pool(16,family_name,model_name,inactive,1,9));
    assert(!oso_dormant_enemy_pool(16,family_name,model_name,inactive,0,8));
    assert(!oso_dormant_enemy_pool(16,family_name,model_name,inactive,0,0));
    assert(!oso_dormant_enemy_pool(15,family_name,model_name,inactive,0,9));
    /* The other observed initialization gap is the pre-fight 0/30 on
     * Helic_30. A confirmed zero pool on the same actor must stay final. */
    family_name="garde_tfeu";
    model_name="STN_fayagwod";
    strcpy(g_stEngineStructure.szLevelName,"Helic_30");
    guest=(Obj){13,11,13,0,0,0,30};
    assert(oso_boss_can_wake(&guest));
    guest.ucHitPointsMax=45; assert(!oso_boss_can_wake(&guest)); guest.ucHitPointsMax=30;
    guest.ucMiscFlags=GAM_C_Active;
    assert(oso_apply_scaled_hp(&guest,19,45));
    assert(oso_enemy_facing(&guest));
    oso_enemy_positioned(&guest,1927); assert(!oso_enemy_driven(&guest));
    guest.otObjectPersonalType++; assert(!oso_enemy_facing(&guest)); guest.otObjectPersonalType--;
    assert(oso_apply_scaled_hp(&guest,6,45));
    assert(!oso_confirmed_enemy_death(&guest));
    assert(!oso_dormant_enemy_pool(14,family_name,model_name,GAM_C_Active,6,45));
    assert(oso_dormant_enemy_pool(14,family_name,model_name,inactive,6,45));
    assert(!oso_dormant_enemy_pool(14,family_name,model_name,inactive,19,45));
    assert(oso_apply_scaled_hp(&guest,0,30));
    guest.ucMiscFlags=0;
    ++epoch; assert(!oso_boss_can_wake(&guest));
    oso_combat_reset();
    remote_map="test";
    client=0;
}

static void test_cage_shooter(void)
{
    Obj cage={77,27,36,3,0,GAM_C_Active,3}, copy=cage;
    int collider,i;
    uint64_t before=oso_kill_sequence;
    const char *players=test_players;
    test_players="4";
    family_name="Cage";
    model_name="ARG_CageLums";
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    client=paused=scene=dead=oso_new_deaths=0;
    connected=participants=15;
    encounter=OSO_FREE_PLAY;
    oso_combat_reset();
    shots[0]=(Obj){C_AlwaysObjectType,0,0,1,GAM_C_CustBitProjectile};
#define CAGE_WRITE() assert(oso_impact_write(shots,&cage,&collider,0,10))
#define CAGE_OWNER() oso_cage_shooter(&cage)
    for (i=0;i<4;i++) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=480+i;
        creators[0]=heroes+i;
        oso_record_generator(0,shots,heroes+i);
        CAGE_WRITE();
        assert(CAGE_OWNER()==i+1 && !oso_cage_shooter(&copy));
        oso_forget_generator(0);
        GAM_g_ulEngineTrameNumber+=4;
        assert(CAGE_OWNER()==i+1);
        assert(oso_impact_consume(&cage,&collider,10));
        assert(!CAGE_OWNER());
    }
    creators[0]=heroes+1;
    oso_record_generator(0,shots,heroes+1);
    CAGE_WRITE(); assert(CAGE_OWNER()==2);
    {
        int other;
        Obj second={63,27,36,3,0,GAM_C_Active,3};
        shots[1]=(Obj){C_AlwaysObjectType+1,0,0,1,GAM_C_CustBitProjectile};
        creators[1]=heroes+3;
        oso_record_generator(1,shots+1,heroes+3);
        assert(oso_impact_write(shots+1,&second,&other,0,10));
        assert(oso_cage_shooter(&second)==4 && CAGE_OWNER()==2);
        assert(oso_impact_consume(&second,&other,10));
        assert(!oso_cage_shooter(&second) && CAGE_OWNER()==2);
        assert(oso_impact_write(shots,&second,&other,0,10));
        assert(oso_cage_shooter(&second)==2);
        assert(oso_impact_write(shots+1,&second,&other,10,10));
        assert(!oso_cage_shooter(&second) && CAGE_OWNER()==2);
        second.otObjectPersonalType=64;
        assert(oso_impact_write(shots,&second,&other,0,10));
        assert(!oso_cage_shooter(&second));
        oso_forget_generator(1);
    }
    client=2; assert(!CAGE_OWNER()); client=0;
    test_players=NULL; assert(!CAGE_OWNER()); test_players="4";
    scene=1; assert(!CAGE_OWNER()); scene=0;
    paused=1; assert(!CAGE_OWNER()); paused=0;
    dead=2; assert(!CAGE_OWNER()); dead=0;
    heroes[1].ucHitPoints=0; assert(!CAGE_OWNER()); heroes[1].ucHitPoints=5;
    cage.ucMiscFlags=0; assert(!CAGE_OWNER()); cage.ucMiscFlags=GAM_C_Active;
    cage.otObjectPersonalType++; assert(!CAGE_OWNER()); cage.otObjectPersonalType--;
    model_name="other"; assert(!CAGE_OWNER()); model_name="ARG_CageLums";
    strcpy(g_stEngineStructure.szLevelName,"Water_10"); assert(!CAGE_OWNER());
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    GAM_g_ulEngineTrameNumber+=5; assert(!CAGE_OWNER());
    CAGE_WRITE(); assert(oso_impact_write(NULL,&cage,&collider,10,10)); assert(!CAGE_OWNER());
    CAGE_WRITE(); assert(oso_impact_write(shots,&cage,&collider,10,11)); assert(!CAGE_OWNER());
    CAGE_WRITE(); assert(oso_impact_consume(&cage,&copy,10)); assert(!CAGE_OWNER());
    CAGE_WRITE(); assert(CAGE_OWNER()==2);
    connected=1; oso_expire_generators(); connected=15;
    assert(!CAGE_OWNER());
    assert(cage.ucHitPoints==3 && !cage.ulCustomBits && oso_kill_sequence==before);
    /* Reused personal ID 78 on another map requires the local profile. */
    connected=participants=15;
    strcpy(g_stEngineStructure.szLevelName,"Morb_10");
    oso_record_generator(0,shots,heroes+1);
    CAGE_WRITE(); assert(!CAGE_OWNER());
    cage.otObjectFamilyType=26; cage.otObjectModelType=38;
    CAGE_WRITE(); assert(CAGE_OWNER()==2);
    assert(oso_impact_consume(&cage,&collider,10) && !CAGE_OWNER());
    strcpy(g_stEngineStructure.szLevelName,"Learn_10");
    oso_forget_generator(0);
    test_players=players;
#undef CAGE_WRITE
#undef CAGE_OWNER
}

/* One delayed blast can queue two native mailboxes before either target
 * reacts. The actor pointers are reused after the reports have been sent. */
static void test_delayed_area_hit(void)
{
    Obj victims[2]={{0}};
    Obj *p2=heroes+1;
    int colliders[2],i,token,pending[2];
    unsigned cause;
    uint64_t before=oso_kill_sequence;
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    encounter=OSO_FREE_PLAY;
    family_name="crab";
    model_name="MIC_Krab";
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    oso_combat_reset();
    for (i=0;i<2;++i) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=500+i;
        victims[i].otObjectPersonalType=85+i;
        victims[i].ucHitPoints=victims[i].ucHitPointsMax=1;
        victims[i].ucMiscFlags=GAM_C_Active;
        shots[i]=(Obj){0};
        shots[i].otObjectPersonalType=C_AlwaysObjectType+i;
    }
    shots[0].ulCustomBits=GAM_C_CustBitProjectile;
    creators[0]=p2;
    creators[1]=shots;
    oso_record_generator(0,shots,p2);
    oso_record_generator(1,shots+1,shots);
    assert(oso_generator_matches(1,shots));
    oso_forget_generator(0);
    creators[0]=heroes;
    oso_record_generator(0,shots,heroes);
    assert(!oso_generator_matches(1,shots)); /* address matches, allocation does not */
    assert(oso_generator_matches(0,heroes));
    assert(oso_combat_source(shots+1,&cause)==2 && cause==OSO_CAUSE_GENERATOR);
    assert(!oso_impact_write(shots+1,heroes,heroes,0,10));
    for (i=0;i<2;++i) {
        assert(oso_impact_write(shots+1,victims+i,colliders+i,0,10));
        oso_impact_field(victims+i,colliders+i,10,i,1.0);
    }
    oso_forget_generator(1);
    creators[1]=heroes;
    shots[1].ulCustomBits=GAM_C_CustBitProjectile;
    oso_record_generator(1,shots+1,heroes);
    GAM_g_ulEngineTrameNumber+=8;
    oso_expire_generators();
    for (i=0;i<2;++i) assert(oso_impact_consume(victims+i,colliders+i,10));
    /* Read the two reports in reverse order, then attempt duplicate credit. */
    for (i=1;i>=0;--i) {
        Obj *target=victims+i;
        oso_operand_begin(target);
        oso_operand_read(target,colliders+i,i,1.0);
        token=oso_operand_end(target,target,1,oso_combat_begin(target,target,1,1));
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+2);
        pending[i]=token;
    }
    assert(pending[0]!=pending[1]);
    for (i=0;i<2;++i) {
        Obj *target=victims+i;
        token=pending[i];
        target->ucHitPoints=0;
        oso_combat_end(target,pending[1-i]); /* wrong recipient cannot eat the delta */
        oso_combat_end(target,token);
        oso_combat_end(target,token);
    }
    assert(!oso_combat_kills(1) && oso_combat_kills(2)==2);
    assert(oso_kill_sequence==before+2);
    for (i=0;i<2;++i) oso_forget_generator(i);
    oso_combat_reset();
}

/* East and west ceiling objects carry separate proof. Neither contact nor
 * bit 29 changes the HP byte or awards a win. Only the script subtracts. */
static void test_guardian_drops(void)
{
    Obj boss={13,11,13,45,0,GAM_C_Active,45};
    Obj drops[2]={{16,13,15,3,0,GAM_C_Active,3},{15,13,15,3,0,GAM_C_Active,3}};
    uint64_t before=oso_kill_sequence;
    unsigned long bit=1ul<<28;
    int i,token,scenario;
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    encounter=OSO_FREE_PLAY;
    family_name="garde_tfeu";
    model_name="STN_fayagwod";
    strcpy(g_stEngineStructure.szLevelName,"Helic_30");
    oso_combat_reset();
    for (i=0;i<2;++i) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=950+i;
    }
    for (scenario=0;scenario<15;++scenario) {
        Obj *drop=drops+(scenario&1);
        Obj *shooter=heroes+(1-(scenario&1));
        int seat=(int)(shooter-heroes)+1;
        unsigned hp=boss.ucHitPoints;
        shots[0]=(Obj){C_AlwaysObjectType,0,0,1,GAM_C_CustBitProjectile};
        creators[0]=shooter;
        oso_record_generator(0,shots,shooter);
        phase=2;
        if (scenario==2) ++drop->otObjectModelType;
        assert(oso_impact_write(shots,drop,drop,0,10));
        assert(oso_impact_write(shots,drop,drop,10,10));
        if (scenario==3) assert(oso_impact_write(&boss,drop,drop,10,10));
        oso_forget_generator(0);
        creators[0]=heroes+(2-seat);
        oso_record_generator(0,shots,creators[0]); /* reuse before fall */
        GAM_g_ulEngineTrameNumber+=2;
        assert(oso_impact_consume(drop,drop,10));
        if (scenario==2) --drop->otObjectModelType;
        if (scenario==4) {
            connected&=~(1u<<(seat-1));
            oso_expire_generators();
            connected=3;
        }
        phase=scenario==5 ? 2 : 3;
        GAM_g_ulEngineTrameNumber+=19;
        if (scenario==6) ++oso_native.slot[seat-1].lease;
        if (scenario==7) ++boss.otObjectModelType;
        boss.ulCustomBits=bit;
        oso_guardian_drop_bit(drop,&boss,scenario==8 ? bit : 0,bit);
        if (scenario==7) --boss.otObjectModelType;
        if (scenario==9) oso_combat_reset();
        GAM_g_ulEngineTrameNumber+=scenario==10 ? 3 : 2;
        if (scenario!=11) assert(!oso_switch_visible(&boss,&boss,bit));
        if (scenario==12) terminal=shooter;
        if (scenario==13) {
            connected&=~(1u<<(seat-1));
            oso_expire_generators();
            connected=3;
        }
        assert(boss.ucHitPoints==hp && before==oso_kill_sequence);
        token=oso_combat_begin(&boss,&boss,1,13);
        assert(damage_code(token)==(scenario<2 || scenario==14 ? 1+OSO_CAUSE_GENERATOR*8+seat : 1));
        if (scenario<2 || scenario==14) boss.ucHitPoints-=13;
        oso_combat_end(&boss,token);
        assert(oso_combat_begin(&boss,&boss,1,13)==1);
        assert(before==oso_kill_sequence);
        terminal=NULL;
        boss.ulCustomBits=0;
        oso_guardian_drop_bit(&boss,&boss,bit,0);
        oso_forget_generator(0);
    }
    assert(boss.ucHitPoints==6 && !oso_combat_kills(1) && !oso_combat_kills(2));
    /* A real third subtraction leaves six HP. Final removal invalidates an
     * overlapping projectile, a queued report and another pending fall. */
    creators[0]=heroes+1;
    oso_record_generator(0,shots,heroes+1);
    phase=2;
    assert(oso_impact_write(shots,drops,drops,0,10));
    assert(oso_impact_consume(drops,drops,10));
    assert(oso_falls[1].actor==drops);
    assert(oso_impact_write(shots,&boss,&boss,0,10));
    token=oso_combat_begin(shots,&boss,1,6);
    assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+2);
    oso_combat_retired(&boss); /* ignored while still active */
    assert(oso_falls[1].actor==drops);
    boss.ucMiscFlags=GAM_C_DesactivateAtAll;
    oso_combat_retired(&boss);
    assert(!oso_falls[1].actor && !oso_drop.actor);
    assert(oso_verified_damage(&boss,token,2)<0);
    assert(!oso_impact_consume(&boss,&boss,10));
    assert(!oso_impact_write(shots,&boss,&boss,0,10));
    assert(oso_combat_begin(shots,&boss,1,6)<0);
    assert(!oso_combat_script(shots,&boss,1,2));
    assert(oso_combat_script(&boss,&boss,0,0));
    oso_combat_end(&boss,token);
    assert(boss.ucHitPoints==6 && before==oso_kill_sequence);
    oso_forget_generator(0);
    phase=0;
    oso_combat_reset();
}

static void test_setter_lifetime(void)
{
    Obj target={85,1,2,2,0,GAM_C_Active,2};
    int old,current,i;
    uint64_t before=oso_kill_sequence;
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    encounter=OSO_FREE_PLAY;
    family_name="crab";
    model_name="MIC_Krab";
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    oso_combat_reset();
    heroes[1].ucHitPoints=heroes[1].ucHitPointsMax=5;
    heroes[1].ucMiscFlags=GAM_C_Active;
    oso_native.slot[1].lease=1102;
    old=oso_combat_begin(heroes+1,&target,1,1);
    target.ucHitPoints=1;
    oso_combat_end(&target,old);
    current=oso_combat_begin(heroes+1,&target,1,1);
    assert(old!=current && damage_code(old)==damage_code(current));
    target.ucHitPoints=0;
    oso_combat_end(&target,old);
    assert(before==oso_kill_sequence);
    oso_combat_end(&target,current);
    assert(before+1==oso_kill_sequence && oso_combat_kills(2)==1);
    /* A reserved slot can return with the same lease and pointer. The
     * in-flight operation still belongs to the pre-disconnect lifetime. */
    target.ucHitPoints=1;
    old=oso_combat_begin(heroes+1,&target,1,1);
    connected=1;
    oso_expire_generators();
    connected=3;
    target.ucHitPoints=0;
    oso_combat_end(&target,old);
    assert(before+1==oso_kill_sequence && oso_combat_kills(2)==1);
    /* Saturating outstanding operations preserves existing attribution.
     * A recycled proof slot cannot validate an old token in this frame. */
    target.ucHitPoints=1;
    old=oso_combat_begin(heroes+1,&target,1,1);
    for (i=1;i<(int)OSO_DAMAGE_SLOTS;++i)
        assert(oso_combat_begin(heroes+1,&target,1,1)>=OSO_DAMAGE_BASE);
    assert(oso_combat_begin(heroes+1,&target,1,1)==1);
    assert(oso_verified_damage(&target,old,2)==1);
    current=oso_combat_begin(heroes+1,&target,1,1);
    assert(current!=old && current>=OSO_DAMAGE_BASE);
    target.ucHitPoints=0;
    oso_combat_end(&target,old);
    oso_combat_end(&target,current);
    assert(before+2==oso_kill_sequence && oso_combat_kills(2)==2);
    oso_combat_reset();
}

static void test_reconnect_player_effect(void)
{
    int collider,i;
    Obj *p2=heroes+1;
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    encounter=OSO_FREE_PLAY;
    p2->ucHitPoints=p2->ucHitPointsMax=5;
    p2->ucMiscFlags=GAM_C_Active;
    oso_native.slot[1].lease=1103;
    creators[0]=p2;
    shots[0]=(Obj){C_AlwaysObjectType,0,0,1,GAM_C_CustBitProjectile};
    for (i=0;i<4;++i) {
        oso_record_generator(0,shots,p2);
        assert(oso_impact_write(shots,p2,&collider,0,10));
        oso_impact_field(p2,&collider,10,0,1.0);
        oso_forget_generator(0);
        connected=1;
        oso_expire_generators();
        if (i==1) ++oso_native.slot[1].lease;
        connected=3;
        oso_record_generator(0,shots,p2);
        assert(!oso_impact_write(shots,heroes,&collider,0,10));
        if (i<2) {
            assert(!oso_impact_write(shots,p2,&collider,10,10));
            assert(!oso_impact_consume(p2,&collider,10));
            assert(oso_impact_write(shots,p2,&collider,0,10));
            assert(oso_impact_consume(p2,&collider,10));
        } else if (i==2) {
            assert(oso_impact_write(shots,p2,&collider,10,11));
            assert(oso_impact_consume(p2,&collider,11));
        } else {
            assert(oso_impact_write(&enemy,p2,&collider,10,10));
            assert(oso_impact_consume(p2,&collider,10));
        }
        oso_forget_generator(0);
    }
    oso_combat_reset();
}

/* A native expression can read P1's amount before another contact replaces
 * the same enemy's report. A later P2 read belongs only to its own hit. */
static void test_replaced_operand(void)
{
    Obj victim={85,1,1,2,0,GAM_C_Active,2};
    uint64_t before=oso_kill_sequence;
    int collider,token,i,second_read;
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    encounter=OSO_FREE_PLAY;
    family_name="crab";
    model_name="MIC_Krab";
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    oso_combat_reset();
    for (i=0;i<2;++i) {
        heroes[i].ucHitPoints=heroes[i].ucHitPointsMax=5;
        heroes[i].ucMiscFlags=GAM_C_Active;
        oso_native.slot[i].lease=901+i;
        shots[i]=(Obj){C_AlwaysObjectType+i,0,0,1,GAM_C_CustBitProjectile};
        creators[i]=heroes+i;
        oso_record_generator(i,shots+i,creators[i]);
    }
    for (second_read=0;second_read<2;++second_read) {
        assert(oso_impact_write(shots,&victim,&collider,0,10));
        oso_impact_field(&victim,&collider,10,0,1.0);
        assert(oso_impact_consume(&victim,&collider,10));
        oso_operand_begin(&victim);
        oso_operand_read(&victim,&collider,0,1.0);
        assert(oso_impact_write(shots+1,&victim,&collider,0,10));
        oso_impact_field(&victim,&collider,10,0,1.0);
        if (second_read) assert(oso_impact_consume(&victim,&collider,10));
        token=oso_operand_end(&victim,&victim,1,oso_combat_begin(&victim,&victim,1,1));
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+1);
        --victim.ucHitPoints;
        oso_combat_end(&victim,token);
        if (!second_read) assert(oso_impact_consume(&victim,&collider,10));
        oso_operand_begin(&victim);
        oso_operand_read(&victim,&collider,0,1.0);
        token=oso_operand_end(&victim,&victim,1,oso_combat_begin(&victim,&victim,1,1));
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+2);
        --victim.ucHitPoints;
        oso_combat_end(&victim,token);
        oso_combat_end(&victim,token);
        assert(!oso_combat_kills(1) && oso_combat_kills(2)==(unsigned)second_read+1);
        assert(oso_kill_sequence==before+second_read+1);
        victim.ucHitPoints=2;
    }
    for (i=0;i<2;++i) oso_forget_generator(i);
    oso_combat_reset();
}

/* Terminal scripts can start while the hero still has HP. A return to play
 * must not enable an old collider, a child effect, or a shot born then. */
static void test_lost_shooter(void)
{
    int reason,collider;
    Obj *p2=heroes+1;
    Obj victim={85,1,1,3,0,GAM_C_Active,3};
    connected=participants=3;
    client=scene=paused=dead=oso_new_deaths=0;
    encounter=OSO_FREE_PLAY;
    family_name="crab";
    model_name="MIC_Krab";
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    oso_combat_reset();
    p2->ucHitPoints=p2->ucHitPointsMax=5;
    p2->ucMiscFlags=GAM_C_Active;
    oso_native.slot[1].lease=700;
    shots[0]=(Obj){C_AlwaysObjectType,0,0,1,GAM_C_CustBitProjectile};
    shots[1]=(Obj){C_AlwaysObjectType+1};
    for (reason=0;reason<6;++reason) {
        creators[0]=p2;
        creators[1]=shots;
        oso_record_generator(0,shots,p2);
        assert(oso_generator_matches(0,p2));
        assert(oso_impact_write(shots,&victim,&collider,0,10));
        assert(oso_impact_write(shots,p2,p2,0,10));
        switch (reason) {
        case 0: terminal=p2; break;
        case 1: participants=1; break;
        case 2: connected=1; break;
        case 3: oso_new_deaths=2; break;
        case 4: p2->ucHitPoints=0; break;
        case 5: p2->ucMiscFlags|=GAM_C_DesactivateAtAll; break;
        }
        assert(!oso_generator_eligible(2));
        assert(!oso_generator_matches(0,p2));
        assert(!oso_impact_write(shots,heroes,heroes,0,10));
        assert(oso_combat_begin(shots,&victim,1,1)<0);
        oso_record_generator(1,shots+1,shots);
        oso_expire_generators();
        terminal=NULL;
        participants=connected=3;
        oso_new_deaths=0;
        p2->ucHitPoints=5;
        p2->ucMiscFlags=GAM_C_Active;
        assert(oso_generator_eligible(2));
        assert(!oso_impact_consume(&victim,&collider,10));
        assert(!oso_impact_consume(p2,p2,10));
        assert(!oso_generator_matches(0,p2));
        assert(oso_combat_begin(shots+1,&victim,1,1)<0);
        assert(!oso_impact_write(shots+1,heroes,heroes,0,10));
        oso_forget_generator(1);
        oso_forget_generator(0);
    }
    /* A replacement cannot inherit a pending setter proof even if the
     * character object, seat, simulation frame and target are identical. */
    {
        uint64_t before=oso_kill_sequence;
        int token;
        oso_record_generator(0,shots,p2);
        token=oso_combat_begin(shots,&victim,1,3);
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+2);
        ++oso_native.slot[1].lease;
        victim.ucHitPoints=0;
        oso_combat_end(&victim,token);
        assert(!oso_combat_kills(2) && oso_kill_sequence==before);
        oso_forget_generator(0);
    }
    oso_combat_reset();
}

int main(void)
{
    int token, i;
    unsigned cause;
    Obj *p = &heroes[3];
    for (i=0;i<4;++i) {
        oso_native.slot[i].lease = 10 + i;
        heroes[i].ucHitPoints = heroes[i].ucHitPointsMax = 5;
        heroes[i].ucMiscFlags = GAM_C_Active;
    }
    test_machine_panels();
    test_projectile_direction();
    test_grapple_visibility();
    enemy.ucMiscFlags = GAM_C_Active;
    enemy.ucHitPoints = enemy.ucHitPointsMax = 8;
    oso_combat_react(&enemy);
    assert(oso_combat_entries[0].victim.life == 1);
    /* Clients cannot subtract, overwrite or heal authority-owned HP. */
    client = 2;
    assert(oso_combat_begin(p,&enemy,1,1) < 0);
    assert(oso_combat_begin(&enemy,p,0,1) < 0);
    assert(oso_combat_begin(&enemy,p,0,255) < 0);
    assert(oso_replicated_enemy(&enemy) && !oso_replicated_enemy(p));
    assert(!oso_enemy_driven(&enemy));
    oso_enemy_positioned(&enemy, 7);
    assert(oso_enemy_driven(&enemy));
    assert(!oso_impact_write(p,&enemy,&enemy,0,4));
    assert(oso_impact_write(&enemy,&enemy,&enemy,0,4));
    oso_combat_react(&enemy);
    assert(reactions == 1); /* The sole host reaction above. */
    GAM_g_ulEngineTrameNumber += 4;
    paused = 1;
    assert(oso_enemy_driven(&enemy));
    oso_combat_react(&enemy);
    assert(reactions == 1);
    paused = 0;
    oso_enemy_positioned(&enemy, 7);
    oso_enemy_positioned(&enemy, 6);
    oso_combat_react(&enemy);
    assert(!oso_enemy_driven(&enemy) && reactions == 2);
    assert(oso_impact_write(p,&enemy,&enemy,0,4));
    oso_enemy_positioned(&enemy, 8);
    assert(!oso_impact_consume(&enemy,&enemy,4));
    {
        Obj other = enemy;
        other.otObjectPersonalType += 1024;
        oso_enemy_positioned(&other, 8);
        assert(oso_enemy_driven(&other));
        assert(oso_enemy_driven(&enemy));
    }
    ++enemy.otObjectModelType;
    assert(!oso_enemy_driven(&enemy));
    --enemy.otObjectModelType;
    assert(!oso_combat_script(p,&enemy,0,0));
    assert(!oso_combat_script(&enemy,p,0,0));
    assert(!oso_combat_script(p,&enemy,2,255));
    assert(!oso_combat_script(p,&enemy,3,0));
    assert(!oso_combat_script(p,&enemy,1,1));
    assert(!oso_combat_script(p,heroes,1,2));
    assert(oso_combat_script(p,p,1,8));
    paired_max = 5;
    for (i=0;i<4;++i)
        assert(!oso_combat_script(p,&heroes[i],1,8));
    paired_max = 0;
    client = 0;
    assert(!oso_combat_script(p,heroes,0,0));
    assert(!oso_combat_script(p,heroes,1,1));
    assert(oso_combat_script(&enemy,&enemy,0,0));
    assert(oso_combat_begin(p,heroes,0,1) < 0);
    assert(oso_combat_begin(p,heroes,1,1) < 0);
    assert(oso_combat_begin(&enemy,heroes,1,1) == 0);
    participants=7;
    assert(oso_combat_begin(p,&enemy,1,1)<0);
    assert(!oso_combat_script(p,&enemy,0,0));
    participants=15;
    dead=8;
    assert(oso_combat_begin(p,&enemy,1,1)<0);
    dead=0;
    oso_new_deaths=8;
    assert(oso_combat_begin(p,&enemy,1,1)<0);
    oso_new_deaths=0;
    /* Test the native priority mailbox separately from HP. Only the exact
     * verified owner and lease can make an outstanding report expire. */
    assert(oso_impact_write(p,&enemy,&enemy,0,4));
    assert(oso_impact_write(p,&enemy,&enemy,4,4));
    dead=8;
    assert(!oso_impact_write(p,&enemy,&enemy,4,5));
    assert(!oso_impact_consume(&enemy,&enemy,4));
    assert(oso_impact_consume(&enemy,&enemy,4)); /* old evidence consumed */
    dead=0;
    assert(oso_impact_write(p,&enemy,&enemy,0,3));
    ++oso_native.slot[3].lease;
    assert(!oso_impact_consume(&enemy,&enemy,3));
    assert(oso_impact_write(p,&enemy,&enemy,0,5));
    assert(oso_impact_write(&enemy,&enemy,&enemy,5,5));
    dead=8;
    assert(oso_impact_consume(&enemy,&enemy,5)); /* mixed native report */
    dead=0;
    assert(oso_impact_write(p,&enemy,&enemy,0,2));
    assert(oso_impact_write(heroes,&enemy,&enemy,2,5));
    dead=8;
    assert(oso_impact_consume(&enemy,&enemy,5)); /* higher priority P1 won */
    dead=0;
    assert(oso_impact_write(p,&enemy,&enemy,0,5));
    participants=7;
    assert(!oso_impact_consume(&enemy,&enemy,5));
    assert(!oso_impact_write(p,&enemy,&enemy,0,6));
    assert(oso_impact_write(p,heroes,&enemy,0,6)); /* no generic interaction veto */
    participants=15;
    assert(oso_impact_write(p,&enemy,&enemy,0,6));
    ++enemy.otObjectModelType;
    dead=8;
    assert(oso_impact_consume(&enemy,&enemy,6)); /* recycled object */
    --enemy.otObjectModelType;
    dead=0;
    assert(!oso_boss_identity(&enemy));
    token = oso_combat_begin(p,&enemy,1,2);
    assert(damage_code(token) == 1 + OSO_CAUSE_DIRECT*8 + 4);
    enemy.ucHitPoints = 6;
    oso_combat_end(&enemy,token);
    assert(oso_combat_entries[0].victim.hp == 6);
    enemy.ucHitPoints = 3;
    oso_combat_sample(&enemy,"crab",OSO_REBASE,0);
    assert(oso_combat_entries[0].victim.hp == 3);
    shots[0].otObjectPersonalType = C_AlwaysObjectType;
    shots[0].ulCustomBits = GAM_C_CustBitProjectile;
    creators[0] = p;
    oso_record_generator(0,shots,p);
    assert(oso_combat_begin(shots,heroes,1,3) < 0);
    assert(!oso_impact_write(shots,heroes,&enemy,0,10)); /* P4 projectile on P1 */
    assert(oso_impact_write(shots,p,&enemy,0,10)); /* native own effect */
    assert(oso_impact_write(p,heroes,&enemy,0,10)); /* direct interaction */
    assert(oso_impact_write(&enemy,heroes,&enemy,0,10)); /* environment */
    client=1;
    assert(!oso_impact_write(shots,heroes,&enemy,0,10));
    client=0;
    assert(oso_combat_begin(shots,p,1,3) < 0);
    assert(oso_combat_source(shots,&cause) == 4 && cause == OSO_CAUSE_GENERATOR);
    participants=7;
    assert(oso_combat_begin(shots,&enemy,1,1)<0);
    participants=15;
    shots[0].ulCustomBits = 0;
    assert(oso_combat_begin(shots,heroes,1,1) < 0);
    assert(oso_combat_source(shots,&cause) == 4 && cause == OSO_CAUSE_GENERATOR);
    connected &= ~8u;
    oso_expire_generators();
    connected |= 8u;
    assert(oso_combat_begin(shots,&enemy,1,3) < 0);
    assert(oso_combat_begin(shots,&enemy,0,9) < 0);
    assert(!oso_combat_script(shots,&enemy,2,255));
    oso_forget_generator(0);
    shots[0].ulCustomBits = GAM_C_CustBitProjectile;
    oso_record_generator(0,shots,p);
    ++oso_native.slot[3].lease;
    assert(oso_combat_begin(shots,&enemy,1,3) < 0);
    assert(!oso_impact_write(shots,&enemy,&enemy,0,5)); /* stale shot */
    assert(!oso_impact_write(shots,heroes,&enemy,0,5));
    assert(!oso_known_player_effect(shots,1024));
    assert(!oso_known_player_effect(shots+1,0));
    creators[0] = &heroes[2];
    oso_record_generator(0,shots,creators[0]);
    assert(!oso_combat_script(shots,&enemy,3,0));
    /* Real rule shape for the spider and pirate. A player-generated
     * collider supplies the scalar operand of a self-subtract. */
    for (i=0;i<10;++i) {
        assert(oso_impact_write(shots,&enemy,&enemy,0,10));
        if (i!=1) oso_impact_field(&enemy,&enemy,10,0,1.0);
        if (i==2) assert(oso_impact_write(&enemy,&enemy,&enemy,10,10));
        assert(oso_impact_consume(&enemy,&enemy,10));
        if (i==3) ++GAM_g_ulEngineTrameNumber;
        if (i==4) ++oso_native.slot[2].lease;
        oso_operand_begin(&enemy);
        if (i==5) oso_operand_begin(&enemy);
        oso_operand_read(&enemy,i==6 ? p : &enemy,i==7 ? 1 : 0,i==8 ? 2.0 : 1.0);
        if (i==9) oso_operand_read(&enemy,&enemy,0,1.0);
        if (i==5) assert(oso_operand_end(&enemy,&enemy,1,1)==1);
        token=oso_combat_begin(&enemy,&enemy,1,1);
        assert(token==1);
        token=oso_operand_end(&enemy,&enemy,1,token);
        assert(damage_code(token)==(i==0 ? 1+OSO_CAUSE_GENERATOR*8+3 : i==4 ? -1 : 1));
        if (i==4) --oso_native.slot[2].lease;
        oso_operand_begin(&enemy);
        oso_operand_read(&enemy,&enemy,0,1.0);
        assert(oso_operand_end(&enemy,&enemy,1,1)==1);
    }
    assert(oso_impact_write(shots,&enemy,&enemy,0,5));
    oso_new_deaths=4;
    assert(!oso_impact_consume(&enemy,&enemy,5));
    assert(!oso_impact_write(shots,&enemy,&enemy,0,5));
    oso_new_deaths=0;
    token = oso_combat_begin(shots,&enemy,1,3);
    assert(damage_code(token) == 1 + OSO_CAUSE_GENERATOR*8 + 3);
    enemy.ucHitPoints = 0;
    oso_combat_end(&enemy,token);
    oso_combat_end(&enemy,token);
    assert(oso_combat_entries[0].victim.life == 1 && !oso_combat_entries[0].victim.hp);
    assert(oso_combat_kills(3) == 1 && oso_kill_sequence == 1);
    assert(oso_combat_begin(shots,&enemy,0,6) < 0);
    assert(!oso_combat_script(shots,&enemy,2,255));
    /* A child inherits the verified seat even after its parent is released. */
    shots[1] = shots[0];
    ++shots[1].otObjectPersonalType;
    creators[1] = shots;
    oso_record_generator(1,shots+1,shots);
    assert(oso_shots[0].serial && !oso_shots[0].parent);
    assert(oso_shots[1].parent==oso_shots[0].serial);
    assert(oso_shots[1].serial>oso_shots[1].parent);
    oso_forget_generator(0);
    assert(!oso_shots[0].serial && oso_shots[1].parent);
    assert(oso_combat_source(shots,&cause) == 0);
    assert(oso_impact_write(shots,heroes,&enemy,0,5)); /* no allocation proof */
    assert(oso_combat_source(shots+1,&cause) == 3);
    /* A delayed effect uses a plain script after the original shot expires. */
    shots[1].ulCustomBits = 0;
    assert(oso_combat_source(shots+1,&cause) == 3 && cause == OSO_CAUSE_GENERATOR);
    assert(!oso_combat_script(shots+1,p,0,0));
    assert(!oso_impact_write(shots+1,p,&enemy,0,10)); /* inherited owner */
    client = 1;
    enemy.ucMiscFlags = GAM_C_Active;
    assert(!oso_combat_script(p,&enemy,0,0)); /* local HP alone is insufficient */
    assert(oso_apply_scaled_hp(&enemy,0,8));
    assert(oso_combat_script(p,&enemy,0,0));
    client = 0;
    assert(oso_combat_begin(shots+1,p,1,1) < 0);
    enemy.ucHitPoints = 2;
    token = oso_combat_begin(shots+1,&enemy,1,2);
    assert(damage_code(token) == 1 + OSO_CAUSE_GENERATOR*8 + 3);
    enemy.ucHitPoints = 0;
    oso_combat_end(&enemy,token);
    oso_combat_end(&enemy,token);
    assert(oso_combat_kills(3) == 2 && oso_kill_sequence == 2);
    ++oso_native.slot[2].lease;
    assert(oso_combat_kills(3) == 0);
    assert(oso_combat_begin(shots+1,&enemy,1,1) < 0);
    oso_forget_generator(1);
    creators[1] = p;
    oso_record_generator(1,shots+1,p);
    assert(oso_shots[1].serial==oso_shot_serial && !oso_shots[1].parent);
    /* An arbitrary generated helper without proven projectile ancestry is unknown. */
    assert(oso_combat_source(shots+1,&cause) == 0 && cause == OSO_CAUSE_UNKNOWN);
    /* The bit can be transient. Wrong-slot and fixed actors cannot mark
     * unrelated helpers, and a fresh allocation does not inherit the flag. */
    oso_note_projectile(shots+1, 23);
    oso_note_projectile(shots, C_AlwaysObjectType+1);
    assert(!oso_combat_source(shots+1,&cause));
    shots[1].ulCustomBits=GAM_C_CustBitProjectile;
    oso_note_projectile(shots+1,C_AlwaysObjectType+1);
    shots[1].ulCustomBits=0;
    assert(oso_combat_source(shots+1,&cause)==4 && cause==OSO_CAUSE_GENERATOR);
    assert(oso_combat_begin(shots+1,heroes,1,1)<0);
    oso_forget_generator(1);
    oso_record_generator(1,shots+1,p);
    assert(!oso_combat_source(shots+1,&cause));
    assert(!oso_combat_kills(0) && !oso_combat_kills(5));
    oso_combat_reset();
    assert(!oso_combat_entries[0].victim.life);
    assert(oso_enemy_aim_mode(&enemy) == 1);
    client = 1;
    enemy.ucHitPoints = 8;
    enemy.otObjectPersonalType = 13;
    strcpy(g_stEngineStructure.szLevelName,"Helic_30");
    family_name = "garde_tfeu";
    model_name = "STN_fayagwod";
    assert(oso_replicated_enemy(&enemy) && oso_enemy_aim_mode(&enemy) == 2);
    encounter=OSO_BOSS_FIGHT;
    assert(oso_enemy_aim_mode(&enemy)==3);
    scene=1;
    assert(!oso_enemy_aim_mode(&enemy));
    scene=0;
    encounter=OSO_SCRIPTED_PART;
    assert(!oso_enemy_aim_mode(&enemy));
    encounter=OSO_FREE_PLAY;
    oso_enemy_positioned(&enemy,9);
    assert(!oso_enemy_driven(&enemy));
    /* Reproduce the first live Helic_30 mismatch: local initialization
     * ran at tick 632, host initialized at 725 and scaled at 726. */
    enemy.ucHitPoints=enemy.ucHitPointsMax=0;
    assert(!oso_combat_script(&enemy,&enemy,1,30));
    enemy.ucHitPointsMax=30;
    assert(oso_apply_scaled_hp(&enemy,0,0));
    assert(!enemy.ucHitPointsMax && !enemy.ucHitPoints);
    assert(!oso_combat_script(&enemy,&enemy,0,0));
    assert(oso_apply_scaled_hp(&enemy,30,30));
    assert(oso_apply_scaled_hp(&enemy,45,45));
    assert(!oso_apply_scaled_hp(&enemy,0,0));
    assert(enemy.ucHitPointsMax==45 && enemy.ucHitPoints==45);
    enemy.otObjectPersonalType = 14;
    assert(!oso_replicated_enemy(&enemy) && !oso_enemy_aim_mode(&enemy));
    family_name = "pirate_sbire";
    model_name = "YAM_SbireMM";
    assert(!oso_replicated_enemy(&enemy) && !oso_enemy_aim_mode(&enemy));
    /* A delayed script starts at 0/0. Only its verified first pool is
     * accepted. A following death cannot be undone by stale input. */
    model_name = "FRH_sbire_gnak";
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    enemy.ucMiscFlags = GAM_C_Active;
    enemy.ucHitPoints = enemy.ucHitPointsMax = 0;
    enemy.otObjectPersonalType = 24;
    assert(!oso_apply_scaled_hp(&enemy,9,9));
    enemy.otObjectPersonalType = 23;
    assert(!oso_apply_scaled_hp(&enemy,7,7));
    assert(oso_apply_scaled_hp(&enemy,9,9));
    assert(enemy.ucHitPoints == 9 && enemy.ucHitPointsMax == 9);
    enemy.ucHitPoints=0;
    assert(!oso_combat_script(p,&enemy,0,0));
    assert(oso_apply_scaled_hp(&enemy,0,9));
    assert(oso_combat_script(p,&enemy,0,0));
    assert(!oso_apply_scaled_hp(&enemy,9,9));
    assert(!enemy.ucHitPoints);
    strcpy(g_stEngineStructure.szLevelName,"Bast_10");
    enemy.otObjectPersonalType = 18;
    model_name = "OLD_SBIRE_alarm";
    enemy.ucHitPoints = 15;
    enemy.ucHitPointsMax = 0;
    assert(oso_apply_scaled_hp(&enemy,9,9));
    assert(enemy.ucHitPoints==9 && enemy.ucHitPointsMax==9);
    strcpy(g_stEngineStructure.szLevelName,"GLob_30");
    enemy.otObjectPersonalType=15;
    family_name="araignee";
    model_name="ARG_Araignee";
    enemy.ucHitPoints=5;
    enemy.ucHitPointsMax=0;
    assert(oso_apply_scaled_hp(&enemy,15,15));
    assert(enemy.ucHitPoints==15 && enemy.ucHitPointsMax==15);
    strcpy(g_stEngineStructure.szLevelName,"GLob_10");
    enemy.otObjectPersonalType=30;
    model_name="ARG_SimpleSbire";
    family_name="pirate_sbire";
    enemy.ucHitPoints=enemy.ucHitPointsMax=3;
    assert(oso_apply_scaled_hp(&enemy,5,5));
    assert(oso_apply_scaled_hp(&enemy,9,9));
    assert(!oso_apply_scaled_hp(&enemy,8,8));
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
    enemy.otObjectPersonalType=19;
    enemy.otObjectFamilyType=16;
    enemy.otObjectModelType=19;
    phase=20;
    family_name="Rhop";
    model_name="SUN_Rhop_MK1";
    enemy.ucHitPoints=10;
    enemy.ucHitPointsMax=0;
    assert(oso_replicated_enemy(&enemy) && !oso_enemy_aim_mode(&enemy));
    assert(!oso_apply_scaled_hp(&enemy,10,10));
    assert(!oso_combat_script(&enemy,&enemy,0,0)); /* guest awaits WORLD tombstone */
    assert(!oso_combat_script(&enemy,&enemy,1,24)); /* guest awaits the initialized host pool */
    assert(oso_combat_begin(&enemy,&enemy,0,24)<0);
    client=0;
    participants=7;
    assert(oso_combat_begin(p,&enemy,1,1)<0);
    assert(!oso_combat_script(p,&enemy,0,0));
    assert(oso_combat_script(&enemy,&enemy,0,0));
    assert(oso_combat_begin(&enemy,&enemy,1,1)==0);
    participants=15;
    assert(oso_combat_begin(p,&enemy,1,1)==0);
    encounter=OSO_BOSS_FIGHT;
    assert(!oso_enemy_aim_mode(&enemy)); /* no pre-movie targeting */
    enemy.hFirstElementDyn=&enemy;
    connected=3;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==10 && !enemy.ucHitPointsMax);
    /* Observed host transition from intro 10/0 to the actual 24/24 pool. */
    assert(oso_combat_script(&enemy,&enemy,1,24));
    enemy.ucHitPoints=enemy.ucHitPointsMax=24;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==36 && enemy.ucHitPointsMax==36);
    connected=15;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==60 && enemy.ucHitPointsMax==60);
    assert(!oso_enemy_aim_mode(&enemy)); /* Still in the startup behavior. */
    phase=17;
    assert(oso_enemy_aim_mode(&enemy)==3);
    {
        int i,token;
        uint64_t before=oso_kill_sequence;
        for (i=1;i<=25;++i) {
            int contact=i==2 || i==3 || i==13 || i==14 || i==16 || i==17 || i==19;
            phase=i;
            encounter=OSO_FREE_PLAY;
            assert(oso_enemy_aim_mode(&enemy)==contact);
            encounter=OSO_BOSS_FIGHT;
            assert(oso_enemy_aim_mode(&enemy)==3*contact);
            scene=1;
            assert(!oso_enemy_aim_mode(&enemy));
            scene=0;
        }
        phase=2;
        for (i=0;i<3;i++) {
            token=oso_combat_begin(&enemy,&enemy,1,2);
            assert(token==1);
            enemy.ucHitPoints-=2;
            oso_combat_end(&enemy,token);
        }
        assert(enemy.ucHitPoints==54 && oso_combat_begin(&enemy,&enemy,0,18)==1);
        phase=6;
        assert(oso_combat_begin(&enemy,&enemy,1,18)==1);
        token=oso_combat_begin(&enemy,&enemy,0,18);
        assert(token==OSO_RHOP_PHASE_RESET);
        assert(!oso_rhop_second_arena());
        enemy.ucHitPoints=18;
        oso_combat_end(&enemy,token);
        assert(oso_rhop_second_arena());
        assert(oso_combat_entries[0].victim.hp==18);
        enemy.ucHitPointsMax=24;
        oso_scale_enemies();
        assert(enemy.ucHitPoints==45 && enemy.ucHitPointsMax==60);
        assert(oso_combat_entries[0].victim.hp==45 && oso_kill_sequence==before);
        dead=1; participants=6;
        assert(oso_rhop_second_arena());
        dead=0; participants=15;
        assert(oso_rhop_second_arena());
        strcpy(g_stEngineStructure.szLevelName,"End_10");
        assert(!oso_rhop_second_arena());
        strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
        assert(!oso_rhop_second_arena());
        phase=17;
        enemy.otObjectModelType=20;
        assert(!oso_enemy_aim_mode(&enemy));
        enemy.otObjectModelType=19;
        phase=0;
    }
    client=1;
    enemy.ucHitPoints=10;
    enemy.ucHitPointsMax=0;
    /* A real client has a fresh scale table. */
    memset(oso_scales,0,sizeof oso_scales);
    assert(oso_boss_pool(20,family_name,model_name,36,36));
    assert(!oso_boss_pool(20,family_name,model_name,10,0));
    assert(!oso_boss_pool(20,family_name,model_name,0,36));
    assert(!oso_boss_pool(20,family_name,model_name,25,25));
    assert(!oso_boss_pool(21,family_name,model_name,36,36));
    assert(!oso_boss_can_wake(&enemy));
    enemy.ucMiscFlags=0;
    assert(oso_boss_can_wake(&enemy));
    enemy.ucMiscFlags=GAM_C_DesactivateAtAll;
    assert(!oso_boss_can_wake(&enemy));
    enemy.ucMiscFlags=GAM_C_Active;
    assert(!oso_apply_scaled_hp(&enemy,10,10));
    assert(!oso_apply_scaled_hp(&enemy,25,25));
    assert(oso_apply_scaled_hp(&enemy,36,36));
    assert(oso_apply_scaled_hp(&enemy,60,60));
    assert(!oso_apply_scaled_hp(&enemy,10,0));
    assert(oso_apply_scaled_hp(&enemy,0,60));
    assert(!oso_apply_scaled_hp(&enemy,60,60));
    enemy.ucMiscFlags=0;
    assert(!oso_boss_can_wake(&enemy));
    enemy.ucMiscFlags=GAM_C_Active;
    assert(oso_combat_script(&enemy,&enemy,0,0));
    --enemy.otObjectPersonalType;
    assert(!oso_enemy_aim_mode(&enemy));
    assert(oso_combat_script(&enemy,&enemy,0,0)); /* not the reviewed instance */
    ++enemy.otObjectPersonalType;
    encounter=OSO_FREE_PLAY;
    assert(oso_combat_begin(&enemy,&enemy,1,1)<0);
    /* Actual host scale writes including cap restoration and rebasing. */
    strcpy(g_stEngineStructure.szLevelName,"Water_10");
    client = 0;
    family_name = "crab";
    model_name = "MIC_Krab";
    enemy.otObjectPersonalType = 85;
    enemy.ucHitPoints = enemy.ucHitPointsMax = enemy.ucHitPointsMaxMax = 3;
    enemy.hFirstElementDyn = &enemy;
    connected = 15;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==8 && enemy.ucHitPointsMaxMax==8);
    enemy.ucHitPoints=3;
    connected = 1;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==1 && enemy.ucHitPointsMaxMax==3);
    connected = 15;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==3 && enemy.ucHitPointsMaxMax==8);
    assert(oso_kill_sequence==2);
    connected=1;
    oso_scale_enemies();
    oso_restore_enemy_fraction(&enemy,1,8);
    assert(enemy.ucHitPoints==1);
    connected=15;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==1 && enemy.ucHitPointsMax==8);
    connected=1;
    oso_scale_enemies();
    oso_restore_enemy_fraction(&enemy,3,8);
    assert(enemy.ucHitPoints==1);
    connected=15;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==3 && enemy.ucHitPointsMax==8);
    /* A three-player tier of six masks a genuine 3 -> 6 phase change. */
    strcpy(g_stEngineStructure.szLevelName,"GLob_10");
    enemy.otObjectPersonalType=30;
    model_name="ARG_SimpleSbire";
    family_name="pirate_sbire";
    enemy.ucHitPoints=enemy.ucHitPointsMax=enemy.ucHitPointsMaxMax=3;
    connected=7;
    oso_scale_enemies();
    assert(enemy.ucHitPoints==6 && enemy.ucHitPointsMax==6);
    assert(oso_combat_script(&enemy,&enemy,1,6));
    oso_scale_enemies();
    assert(enemy.ucHitPoints==12 && enemy.ucHitPointsMax==12);
    assert(oso_combat_script(&enemy,&enemy,1,6));
    oso_scale_enemies();
    assert(enemy.ucHitPoints==12 && enemy.ucHitPointsMax==12);
    {
        static const struct { const char *map,*family,*model; int id; } boss[]={
            {"Helic_30","garde_tfeu","STN_fayagwod",13},
            {"Water_20","garde_tfeu","STN_ouodeugwod",22},
            {"Morb_20","Clark","SUN_Clarky",15},
            {"Vulca_20","jano","OLD_jano_boss",40},
            {"Plum_20","araignee","ARG_Araignee",72},
            {"Rhop_10","Rhop","SUN_Rhop_MK1",19}
        };
        for (i=0;i<6;++i) {
            strcpy(g_stEngineStructure.szLevelName,boss[i].map);
            family_name=boss[i].family;
            model_name=boss[i].model;
            enemy.otObjectPersonalType=boss[i].id;
            assert(oso_boss_identity(&enemy));
            encounter=OSO_BOSS_FIGHT;
            enemy.ucHitPoints=10;
            /* The shell and Jano require reviewed attack phases. */
            assert(oso_enemy_aim_mode(&enemy)==(strcmp(boss[i].map,"Rhop_10") &&
                strcmp(boss[i].map,"Vulca_20") ? 3 : 0));
            scene=1;
            assert(!oso_enemy_aim_mode(&enemy));
            scene=0;
            enemy.ucHitPoints=0;
            assert(!oso_enemy_aim_mode(&enemy));
            encounter=OSO_SCRIPTED_PART;
            enemy.ucHitPoints=10;
            assert(!oso_enemy_aim_mode(&enemy));
        }
    }
    /* Same hero pointer across a real P1 ownership change. Count once
     * per enemy life, retain a reserved player's total, and reject any
     * still-live projectile associated with the previous occupant. */
    {
        uint64_t before=oso_kill_sequence;
        Obj *hero=heroes;
        connected=participants=3;
        dead=oso_new_deaths=client=scene=0;
        encounter=OSO_FREE_PLAY;
        strcpy(g_stEngineStructure.szLevelName,"GLob_30");
        family_name="araignee";
        model_name="ARG_Araignee";
        enemy.otObjectPersonalType=15;
        enemy.ucHitPoints=1;
        enemy.ucHitPointsMax=9;
        enemy.ucMiscFlags=GAM_C_Active;
        oso_combat_reset();
        shots[0].otObjectPersonalType=C_AlwaysObjectType;
        shots[0].ulCustomBits=GAM_C_CustBitProjectile;
        creators[0]=hero;
        oso_record_generator(0,shots,hero);
        token=oso_combat_begin(shots,&enemy,1,1);
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+1);
        enemy.ucHitPoints=0;
        oso_combat_end(&enemy,token);
        assert(oso_combat_kills(1)==1 && oso_kill_sequence==before+1);
        connected=2;
        oso_expire_generators();
        assert(!oso_combat_kills(1));
        connected=3;
        assert(oso_combat_kills(1)==1 && oso_combat_begin(shots,&enemy,1,1)<0);
        oso_record_generator(0,shots,hero);
        oso_native.slot[0].lease+=8;
        assert(!oso_combat_kills(1) && oso_combat_begin(shots,&enemy,1,1)<0);
        oso_combat_end(&enemy,token);
        assert(!oso_combat_kills(1) && oso_kill_sequence==before+1);
        enemy.ucHitPoints=1;
        oso_record_generator(0,shots,hero);
        token=oso_combat_begin(shots,&enemy,1,1);
        assert(damage_code(token)==1+OSO_CAUSE_GENERATOR*8+1);
        enemy.ucHitPoints=0;
        oso_combat_end(&enemy,token);
        oso_combat_end(&enemy,token);
        assert(oso_combat_kills(1)==1 && oso_kill_sequence==before+2);
        assert(oso_combat_entries[0].credited_life==2);
        oso_forget_generator(0);
    }
    test_switch_hit();
    test_cage_shooter();
    test_delayed_area_hit();
    test_replaced_operand();
    test_lost_shooter();
    test_guardian_drops();
    test_setter_lifetime();
    test_reconnect_player_effect();
    test_guest_rejoin();
    test_clark_damage();
    test_rhop_damage();
    test_direct_collision_damage();
    test_jano_attacks();
    test_whale_predators();
    test_plum_spider();
    return 0;
}
