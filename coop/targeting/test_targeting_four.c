/* cc -std=c99 -Wall -Wextra test_targeting_four.c -o test_targeting_four */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAYMAN2_REGRESS 1
#define OSO_COMBAT_TARGETING 1
#define GAM_C_Active 1u
#define GAM_C_DesactivateAtAll 2u
#define GAM_C_TooFar 4u
#define GAM_C_CustBitNoAIWhenTooFar 1u
#define GAM_C_CustBitNoAnimPlayerWhenTooFar 2u
#define GAM_C_CustBitNoMecaWhenTooFar 4u
#define E_EM_ModePlaying 1
#define FALSE 0
#define _stricmp strcmp
#define GAM_g_ulEngineTrameNumber 1UL

typedef double MTH3D_tdstVector;
typedef struct {
    int otObjectFamilyType, otObjectPersonalType, otObjectModelType;
    unsigned ucHitPoints, ucMiscFlags, ulCustomBits;
    double *hGlobalMatrix;
} HIE_tdstSuperObject, *MS_tdxHandleToStandardGame;
typedef HIE_tdstSuperObject Obj;
static struct { Obj *g_hMainActor; char szLevelName[16]; int eEngineMode; }
    g_stEngineStructure = {NULL, "test", 1};
static Obj *players[4], *seen, *cached;
static Obj *terminal, *gp_stDynamicWorld;
static Obj *staged, *ski_passenger, *mine_passenger, *razor_passenger;
int oso_razor_recovery_staged(void *actor) { return actor && actor==razor_passenger; }
int oso_mine_staged(void *actor) { return actor && actor==mine_passenger; }
int oso_shell_staged(void *actor) { return actor && actor==staged; }
int oso_ski_staged(void *actor) { return actor && actor==ski_passenger; }
static unsigned behavior=22, clip=143;
static int guardian_phase=6, incomplete;
static uint64_t leases[4]={1,2,3,4};
unsigned oso_hero_terminal(void *actor) { return actor==terminal ? behavior : 0u; }
static unsigned oso_death_clip(Obj *actor) { return actor==terminal ? 1u+clip : 0u; }
static int oso_grapple_phase(Obj *actor) { return actor ? guardian_phase : 0; }
static uint64_t oso_actor_generation(int seat) { return players[seat-1] ? leases[seat-1] : 0; }
static unsigned dead, oso_new_deaths, reactions, fallback;
static unsigned participants = 15u;
static int mode = 1;
static int attack;
int oso_jano_attack_phase(void *actor) {
    return actor && ((Obj *)actor)->otObjectPersonalType==40 &&
        !strcmp(g_stEngineStructure.szLevelName,"Vulca_20") ? attack : 0;
}
unsigned oso_combat_roster(void) { return participants; }
int oso_enemy_aim_mode(void *actor) { (void)actor; return mode; }
int oso_whale_predator(void *actor) {
    return actor && ((Obj *)actor)->otObjectPersonalType==19 &&
        !strcmp(g_stEngineStructure.szLevelName,"Whale_10");
}
int oso_clark_contact_phase(void *actor) {
    return actor && ((Obj *)actor)->otObjectPersonalType==15 &&
        !strcmp(g_stEngineStructure.szLevelName,"Morb_20") && mode==2;
}

void *oso_player_actor(int seat) { assert(seat >= 1 && seat <= 4); return players[seat-1]; }
static const char *test_env(const char *key) { return !strcmp(key, "OSO_DIR") ? "." : NULL; }
static void fn_vMakeCharacterReact(Obj *so);
#define getenv test_env
#define oso_pickup_target(a) (a)
#define oso_react_pickup(a) (++fallback)
#define oso_std(a) (a)
#define oso_type_label(buf,id,mode) strcpy(buf,!strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ? "Rhop" : \
    !strcmp(g_stEngineStructure.szLevelName,"Whale_10") ? "piranha" : \
    !strcmp(g_stEngineStructure.szLevelName,"Plum_20") ? "araignee" : "pirate_sbire")
#define HIE_fn_SO_bIsSuperimposed(a) 0
#define oso_dead_mask() dead
#define oso_seat() 0
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) ((a)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(a) (a)
#define MTH3D_M_vSubVector(out,a,b) (*(out) = *(a) - *(b))
#define MTH3D_M_xSqrVector(a) (*(a) * *(a))
#define MTH3D_M_xNorm1Vector(a) (*(a) < 0 ? -*(a) : *(a))
#define MTH_M_bLess(a,b) ((a) < (b))
#define MTH_M_xLongToReal(x) (x)
#define fn_ucStandardGameGetTooFarLimit(s) 5
#define fn_vStandardGameSetTooFar(s,v) ((s)->ucMiscFlags &= ~GAM_C_TooFar)
#include "oso_targeting.h"

static void fn_vMakeCharacterReact(Obj *so)
{
    Obj *main=g_stEngineStructure.g_hMainActor;
    ++reactions;
    if (!strcmp(g_stEngineStructure.szLevelName,"Vulca_20")) {
        seen=oso_enemy.target;
        assert(oso_ai_target(so)==so);
        assert(oso_jano_position(so,main)==(attack==2 ? seen : main));
        assert(oso_aim_at(so,main)==(attack==7 ? seen : main));
        assert(oso_jano_position(cached,main)==main);
        assert(oso_jano_position(so,cached)==cached && oso_aim_at(so,cached)==cached);
        assert(oso_enemy.reads==1 && !oso_enemy.main_reads);
        return;
    }
    if (!strcmp(g_stEngineStructure.szLevelName,"Whale_10")) {
        int i;
        seen=oso_ai_target(so);
        for (i=1;i<4;i++) assert(oso_ai_target(so)==seen);
        assert(oso_whale_origin(so,main)==seen);
        assert(oso_whale_origin(so,main)==seen);
        assert(oso_aim_at(so,main)==seen && oso_aim_at(so,main)==seen);
        assert(oso_aim_at(so,cached)==cached && oso_whale_origin(so,cached)==cached);
        assert(oso_whale_origin(cached,main)==main);
        assert(!oso_whale_origin(so,NULL));
        assert(oso_enemy.reads==8 && oso_enemy.main_reads==4);
        return;
    }
    if (!strcmp(g_stEngineStructure.szLevelName,"Plum_20")) {
        /* Contact condition, one real branch, type, position, vector. */
        int i;
        seen=oso_ai_target(so);
        for (i=1;i<5;i++) assert(oso_ai_target(so)==seen);
        assert(oso_enemy.reads==5 && oso_enemy.main_reads==5);
        assert(oso_aim_at(so,cached)==cached && oso_ai_target(cached)==cached);
        assert(g_stEngineStructure.g_hMainActor==main);
        return;
    }
    if (!strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) {
        int i;
        /* Each position read and each of the three collider writes passes
         * through MainActor. A different cached reference stays native. */
        seen=oso_ai_target(so);
        for (i=1;i<5;i++) assert(oso_ai_target(so)==seen);
        assert(oso_rhop_axis(so,main)==seen);
        assert(oso_rhop_axis(cached,main)==main);
        assert(oso_rhop_axis(so,cached)==cached);
        assert(!oso_rhop_axis(so,NULL));
        assert(oso_aim_at(so,cached)==cached);
        assert(oso_enemy.reads==6 && oso_enemy.main_reads==5);
        assert(g_stEngineStructure.g_hMainActor==main);
        return;
    }
    seen = oso_aim_at(so, cached);
    assert(seen && oso_ai_target(so) == (mode==2 ? so : seen));
    assert(oso_aim_at(so, so) == so);
    assert(oso_aim_position(so,main)==(mode==2 ? seen : main));
    assert(oso_aim_position(so,cached)==cached);
    assert(oso_aim_position(cached,main)==main);
    assert(!oso_aim_position(so,NULL));
    if (mode==2 && !strcmp(g_stEngineStructure.szLevelName,"Helic_30") &&
        so->otObjectPersonalType==13) {
        assert(oso_guardian_collider(so,main,1,255,0)==main); /* no type */
        assert(oso_guardian_collider(so,main,0,254,52)==main);
        assert(oso_guardian_collider(so,main,0,255,51)==main);
        assert(oso_guardian_collider(cached,main,0,255,52)==main);
        assert(oso_guardian_collider(so,cached,0,255,52)==cached);
        assert(oso_guardian_collider(so,main,0,255,52)==seen);
        assert(oso_guardian_collider(so,main,1,255,1)==main);
        assert(oso_guardian_collider(so,main,1,255,0)==main);
        assert(oso_guardian_collider(so,main,0,255,52)==seen);
        if (!incomplete) {
            assert(oso_guardian_collider(so,main,1,255,0)==seen);
            assert(oso_guardian_collider(so,main,1,255,0)==main); /* consumed */
            assert(oso_guardian_collider(so,main,0,255,52)==seen); /* pending at exit */
        }
    } else if (mode==3 && !strcmp(g_stEngineStructure.szLevelName,"Helic_30") &&
               so->otObjectPersonalType==13) {
        /* In a boss fight Keyword.c has already resolved each direct
         * MainActor operand before Operator.c hands it to the pair hook. */
        assert(oso_guardian_collider(so,oso_ai_target(so),0,255,52)==seen);
        if (!incomplete)
            assert(oso_guardian_collider(so,oso_ai_target(so),1,255,0)==seen);
        else if (seen!=main)
            assert(oso_guardian_collider(so,main,1,255,0)==main);
        assert(oso_enemy.main_reads==(incomplete ? 2 : 3));
        return;
    } else {
        assert(oso_guardian_collider(so,main,0,255,52)==main);
        assert(oso_guardian_collider(so,main,1,255,0)==main);
    }
    assert(oso_enemy.reads==2 && oso_enemy.main_reads==(mode!=2));
    assert(oso_rhop_axis(so,main)==main);
    if (oso_clark_contact_phase(so)) {
        assert(!oso_enemy.clark_step);
        assert(oso_clark_zone(so,so,main,2)==main);
        assert(oso_clark_zone(so,cached,main,1)==main);
        assert(oso_clark_zone(so,so,cached,1)==cached);
        assert(oso_clark_zone(so,so,main,1)==seen);
        oso_clark_detected(so,seen,0);
        assert(oso_clark_collider(so,main,2,100,0)==main);
        assert(oso_clark_zone(so,so,main,1)==seen);
        oso_clark_detected(so,seen,1);
        assert(oso_clark_collider(so,main,3,100,5)==main);
        assert(oso_clark_zone(so,so,main,1)==seen);
        oso_clark_detected(so,seen,1);
        assert(oso_clark_collider(so,main,2,100,0)==seen);
        assert(oso_clark_collider(so,main,3,100,5)==seen);
        assert(oso_clark_collider(so,main,4,100,0)==seen);
        assert(oso_clark_collider(so,main,4,100,0)==main);
    }
    assert(g_stEngineStructure.g_hMainActor==main);
}

static void guardian_capture(Obj *a, double *x)
{
    Obj other=a[0], replacement=a[2];
    int i;
    other.otObjectPersonalType=12;
    a[0].otObjectFamilyType=11;
    a[0].otObjectModelType=13;
    gp_stDynamicWorld=a;
    x[2]=2;
    participants=3;
    /* A type without its vector cannot claim a later terminal hero. */
    incomplete=1;
    oso_react_enemy(a);
    assert(seen==a+2);
    incomplete=0;
    terminal=a+2;
    oso_react_enemy(a);
    assert(seen==a+1);

    terminal=NULL;
    oso_react_enemy(a);
    assert(seen==a+2);
    x[1]=.5;
    oso_react_enemy(a);
    assert(seen==a+1); /* Complete pair alone, no native response. */
    x[1]=10;
    oso_react_enemy(a);
    assert(seen==a+2);
    terminal=a+2;
    oso_react_enemy(&other);
    assert(seen==a+1); /* Ordinary AI ignores even a nearer captive. */
    x[1]=.5;
    participants=11; /* Closer P1 and P4, either side of P2 in the scan. */
    assert(!oso_living_hero(terminal,2));
    for (i=0;i<140;++i) {
        oso_react_enemy(&other);
        assert(seen==a+1);
        oso_react_enemy(a);
        assert(seen==a+2 && !oso_enemy.actor);
    }
    dead=2; /* The last raw action may still be present after LIFE publishes. */
    oso_react_enemy(a);
    assert(seen==a+1);
    dead=0;
    oso_react_enemy(a);
    assert(seen==a+1); /* No fresh acquisition of a terminal hero. */

    /* Start each interruption with a confirmed P2 catch. Even restoring
     * the old state cannot resurrect the previous contact. */
    for (i=0;i<12;++i) {
        participants=3;
        x[1]=10;
        terminal=NULL;
        oso_react_enemy(a);
        assert(seen==a+2);
        x[1]=.5;
        terminal=a+2;
        oso_react_enemy(a);
        assert(seen==a+2);
        switch (i) {
        case 0: terminal=NULL; break;
        case 1: behavior=44; break;
        case 2: clip=142; break;
        case 3: guardian_phase=5; break;
        case 4: ++leases[1]; break; /* Same native pointer, new owner. */
        case 5: players[1]=NULL; break;
        case 6: players[1]=terminal=&replacement; break;
        case 7: participants=1; break;
        case 8: oso_new_deaths=2; break;
        case 9: a[2].ucMiscFlags=0; break;
        case 10: a[2].ucHitPoints=0; break;
        case 11: gp_stDynamicWorld=&other; break;
        }
        oso_react_enemy(a);
        assert(seen==a+1);
        players[1]=terminal=a+2;
        behavior=22;
        clip=143;
        guardian_phase=6;
        participants=3;
        oso_new_deaths=0;
        a[2].ucMiscFlags=GAM_C_Active;
        a[2].ucHitPoints=2;
        gp_stDynamicWorld=a;
        x[1]=10;
        oso_react_enemy(a);
        assert(seen==a+1);
    }
    terminal=NULL;
    oso_react_enemy(a);
    assert(seen==a+2);
    terminal=a+2;
    incomplete=1;
    oso_react_enemy(a);
    assert(seen==a+2);
    incomplete=0;
    oso_react_enemy(a);
    assert(seen==a+1); /* AI6 stopped issuing the full pair. */
    terminal=NULL;
    x[2]=6;
}

int main(void)
{
    double x[] = {0, 10, 6, 3, 1};
    Obj a[5] = {{0}};
    int i;
    for (i = 0; i <= 4; ++i) {
        a[i].hGlobalMatrix = &x[i];
        a[i].ucHitPoints = 2;
        a[i].ucMiscFlags = GAM_C_Active;
        if (i) players[i-1] = &a[i];
    }
    g_stEngineStructure.g_hMainActor = &a[1];
    a[0].ucMiscFlags |= GAM_C_TooFar;
    a[0].ulCustomBits = GAM_C_CustBitNoAIWhenTooFar;
    cached = &a[3];
    oso_react_enemy(a);
    assert(seen == &a[4] && !(a[0].ucMiscFlags & GAM_C_TooFar));
    assert(oso_aim_at(a, cached) == cached && oso_ai_target(a) == a);
    dead = 8;
    oso_react_enemy(a);
    assert(seen == &a[3]);
    oso_new_deaths = 4;
    oso_react_enemy(a);
    assert(seen == &a[2]);
    players[1] = NULL;
    oso_react_enemy(a);
    assert(seen == &a[1]);
    dead = oso_new_deaths = 0;
    x[3] = x[4];
    oso_react_enemy(a);
    assert(seen == &a[3]);
    a[3].ucHitPoints = 0;
    oso_react_enemy(a);
    assert(seen == &a[4]);
    a[4].ucMiscFlags |= GAM_C_DesactivateAtAll;
    dead = 1;
    oso_react_enemy(a);
    assert(reactions == 6 && !fallback);
    dead = 0;
    a[4].ucMiscFlags = 0;
    oso_react_enemy(a);
    assert(seen == &a[1]); /* stale transform of an inactive seat */
    a[4].ucMiscFlags = GAM_C_Active;
    oso_react_enemy(a);
    assert(seen == &a[4]);
    staged=&a[4];
    oso_react_enemy(a);
    assert(seen==&a[1]); /* Staged passengers retain HP but have no physical seat here. */
    staged=NULL;
    ski_passenger=&a[4];
    oso_react_enemy(a);
    assert(seen==&a[1]);
    ski_passenger=NULL;
    mine_passenger=&a[4];
    oso_react_enemy(a);
    assert(seen==&a[1]);
    mine_passenger=NULL;
    razor_passenger=&a[4];
    oso_react_enemy(a);
    assert(seen==&a[1]);
    razor_passenger=NULL;
    oso_react_enemy(a);
    assert(seen==&a[4]); /* Back on foot, P4 is the nearest living target again. */
    terminal=&a[4]; /* Positive HP before the terminal script reports death. */
    oso_react_enemy(a);
    assert(seen==&a[1]);
    terminal=NULL;
    players[3] = NULL;
    oso_react_enemy(a);
    assert(seen == &a[1]);
    players[3] = &a[4];
    x[4] = 100;
    oso_react_enemy(a);
    assert(seen == &a[1]); /* reconnect at new distance */
    /* Full boss scope redirects both MainActor and cached queries like
     * pirates. Spatial-only scope keeps the original script reference. */
    x[4]=1;
    mode=2;
    oso_react_enemy(a);
    assert(seen==&a[4] && !oso_enemy.actor);
    /* A dead P1 remains MainActor. Both guardian distance and position
     * reads must resolve P2, even if a spectator is closer. */
    players[1]=&a[2];
    participants=3;
    a[1].ucHitPoints=0;
    strcpy(g_stEngineStructure.szLevelName,"Helic_30");
    oso_react_enemy(a); /* unrelated actor */
    a[0].otObjectPersonalType=13;
    oso_react_enemy(a);
    assert(seen==&a[2] && !oso_enemy.actor);
    assert(oso_aim_position(a,&a[1])==&a[1]);
    assert(!oso_enemy.guardian_vector && oso_guardian_collider(a,&a[1],1,255,0)==&a[1]);
    a[1].ucHitPoints=2;
    oso_react_enemy(a); /* P1 alive, P2 closer */
    assert(seen==&a[2]);
    guardian_capture(a,x);
    mode=3;
    guardian_capture(a,x);
    mode=2;
    participants=15;
    oso_react_enemy(a);
    assert(seen==&a[4]);
    strcpy(g_stEngineStructure.szLevelName,"Water_20");
    oso_react_enemy(a); /* unrelated guardian */
    players[1]=NULL;
    mode=3;
    oso_react_enemy(a);
    assert(seen==&a[4] && !oso_enemy.actor);
    participants=1;
    oso_react_enemy(a);
    assert(seen==&a[1]); /* nearer late spectator cannot draw aggro */
    participants=9;
    dead=8;
    oso_react_enemy(a);
    assert(seen==&a[1]);
    dead=0;
    oso_new_deaths=8;
    oso_react_enemy(a);
    assert(seen==&a[1]);
    oso_new_deaths=0;
    strcpy(g_stEngineStructure.szLevelName,"Morb_20");
    a[0].otObjectPersonalType=15;
    mode=2;
    oso_react_enemy(a);
    assert(seen==&a[4] && !oso_enemy.clark_step);
    assert(oso_clark_zone(a,a,&a[1],1)==&a[1]);
    strcpy(g_stEngineStructure.szLevelName,"Rhop_10");
    a[0].otObjectPersonalType=19;
    mode=1;
    oso_react_enemy(a);
    assert(seen==&a[4] && oso_rhop_axis(a,&a[1])==&a[1]);
    dead=8;
    oso_react_enemy(a);
    assert(seen==&a[1]);
    dead=0;
    strcpy(g_stEngineStructure.szLevelName,"Plum_20");
    a[0].otObjectPersonalType=72;
    players[1]=&a[2];
    a[3].ucHitPoints=2;
    x[3]=3;
    participants=15;
    oso_react_enemy(a);
    assert(seen==&a[4] && !oso_enemy.actor);
    dead=1;
    participants=7; /* P4 is now a spectator. */
    oso_react_enemy(a);
    assert(seen==&a[3]);
    oso_new_deaths=4;
    oso_react_enemy(a);
    assert(seen==&a[2]);
    players[1]=NULL;
    seen=NULL;
    oso_react_enemy(a);
    assert(!seen && !oso_enemy.actor && oso_ai_target(a)==a);
    dead=oso_new_deaths=0;
    strcpy(g_stEngineStructure.szLevelName,"Whale_10");
    a[0].otObjectPersonalType=19;
    players[1]=&a[2];
    participants=15;
    oso_react_enemy(a);
    assert(seen==&a[4] && !oso_enemy.whale);
    assert(oso_whale_origin(a,&a[1])==&a[1]);
    participants=7;
    dead=1;
    oso_new_deaths=4;
    oso_react_enemy(a);
    assert(seen==&a[2] && !oso_enemy.whale);
    dead=oso_new_deaths=0;
    strcpy(g_stEngineStructure.szLevelName,"Vulca_20");
    a[0].otObjectPersonalType=40;
    mode=2;
    participants=15;
    attack=7;
    oso_react_enemy(a);
    assert(seen==&a[4] && !oso_enemy.actor);
    attack=2;
    participants=7;
    dead=1;
    oso_new_deaths=4;
    oso_react_enemy(a);
    assert(seen==&a[2] && oso_jano_position(a,&a[1])==&a[1]);
    dead=oso_new_deaths=attack=0;
    mode=0;
    oso_react_enemy(a);
    assert(fallback==1); /* scenes retain native dispatch */
    mode=1;
    memset(players, 0, sizeof players);
    oso_react_enemy(a);
    assert(fallback == 2);
    return 0;
}
