/* Shared mock engine state for the real sector and controller decisions. */
#ifndef OSO_TEST_SECTOR_FIXTURE_H
#define OSO_TEST_SECTOR_FIXTURE_H
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#define _stricmp strcmp
#define __cdecl
#endif

#define RAYMAN2_REGRESS
#define E_EM_ModePlaying 1
#define OSO_FREE_PLAY 0
#define C_AlwaysObjectType 65536
#define OI_WhenPlayerGoOutOfActionZone 0
enum {
    GAM_C_DesactivateAtAll=1, GAM_C_Activable=2, GAM_C_Active=4, GAM_C_Always=16,
    GAM_C_AlwaysActive=64, GAM_C_TooFar=128,
    GAM_C_CustBitMovable=4, GAM_C_CustBitProjectile=8, GAM_C_CustBitCollectable=128,
    GAM_C_CustBitOutOfVisibility=0x800, GAM_C_CustBitUnseenFrozen=0x1000,
    GAM_C_CustBitFightable=0x4000, GAM_C_CustBitNoAI=0x10000,
    GAM_C_CustBitUsesTransparencyZone=0x200000, GAM_C_CustBitProtection=0x1000000
};
#define GAM_C_CustBitRayman 0x80000000ul
typedef struct {
    unsigned long ulCustomBits;
    int ucMiscFlags, otObjectPersonalType, ucHitPoints, ucHitPointsMax, ucHitPointsMaxMax, platform;
    int eInitFlagWhenOutOfZone, eInitFlagWhenDeadOrTaken, ucTransparencyZoneMin, ucTransparencyZoneMax;
    int otObjectFamilyType, otObjectModelType;
    unsigned long ulLastTrame;
    struct Actor *self;
} Standard, *MS_tdxHandleToStandardGame;
typedef struct { int p_stIntelligence, p_stReflex; } Mind;
typedef Mind AI_tdstMind;
typedef struct { Mind *p_stMind; } Brain;
typedef struct Actor HIE_tdstSuperObject, *SECT_tdxHandleOfElementLstActivityInteraction;
typedef struct {
    HIE_tdstSuperObject *h_SectInfo;
    Brain *h_Brain;
    int h_Dynam, h_CollSet, h_Cineinfo, h_3dData;
} tdstEngineObject;
typedef float MTH3D_tdstVector;
struct Actor {
    HIE_tdstSuperObject *hFatherDyn, *neighbors[2];
    HIE_tdstSuperObject *hFirstElementDyn, *support;
    Standard health;
    tdstEngineObject object;
    float *hGlobalMatrix;
    int hidden, superimposed, terminal;
    char counter;
    int resets;
};
static HIE_tdstSuperObject dynamic, native, remote;
static HIE_tdstSuperObject *gp_stDynamicWorld=&dynamic;
static int online=1, paused, scene, encounter, wipe, disconnected, puzzle_due;
static int oso_native_puzzle_due(HIE_tdstSuperObject *so) { return so && puzzle_due; }
static int oso_ly_guest_due(HIE_tdstSuperObject *so) { (void)so; return 0; }
static int GAM_g_bEngineFrozen, GAM_g_bInGameMenu;
#define oso_impact_online() online
#define oso_party_paused() paused
#define oso_scene_active() scene
#define oso_encounter_kind() encounter
#define oso_team_wipe() wipe
#define oso_reconnecting() disconnected
#define HIE_fn_SO_bIsHidden(a) ((a)->hidden)
#define HIE_fn_SO_bIsSuperimposed(a) ((a)->superimposed)
#define HIE_fn_hGetSuperObjectGlobalMatrix(a) ((a)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(v) (v)
#define MTH3D_M_vSubVector(d,a,b) (*(d)=*(a)-*(b))
#define MTH3D_M_xSqrVector(d) (*(d)* *(d))
#define SECT_M_ForEachActivityNodeInActivityInteractionList(root, link, j) \
    for ((j) = 0; (j) < 2 && ((link) = (root)->neighbors[j]) != NULL; ++(j))
#define SECT_GetSectorInActivityList(link) (link)
#define SECT_cGetCounterInSector(root) ((root)->counter)
#define HIE_fn_hGetSuperObjectObject(actor) (&(actor)->object)
#define fn_h_SectInfoGetCurrentSector(info) (info)
#define fn_ucStandardGameGetPlatFormType(st) ((st)->platform)
#define oso_view_on_platform(hero) ((hero)->hFatherDyn==(hero)->support)
#define oso_support_contact(hero,floor) 0u

static HIE_tdstSuperObject heroes[4], *g_hSOCurrentMainSector;
static struct { int eEngineMode; char szLevelName[16]; HIE_tdstSuperObject *g_hMainActor; }
    g_stEngineStructure = {E_EM_ModePlaying, "Map"};
static unsigned active, host_dead, network, guest_dead;
static int local, oso_view_slot;
static void *oso_view_actors[4];
static unsigned long tick;
static const char *level = "Map", *host_dir = "host";
static const char *passenger_log;
#define getenv(name) (!strcmp((name), "OSO_DIR") ? host_dir : \
                      !strcmp((name), "OSO_PASSENGER_LOG") ? passenger_log : NULL)
static int oso_seat(void) { return local; }
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_campaign_deaths(void) { return host_dead; }
static unsigned oso_roster(void) { return network; }
static int oso_dead(void) { return (int)(guest_dead & network); }
static unsigned long oso_snapshot_tick(void) { return tick; }
static const char *oso_level(void) { return level; }
static void *oso_player_actor(int seat)
{
    assert(seat >= 1 && seat <= 4);
    return (active & (1u << (seat-1))) ? &heroes[seat-1] : NULL;
}
static MS_tdxHandleToStandardGame oso_std(HIE_tdstSuperObject *actor)
{
    return actor ? &actor->health : NULL;
}

static unsigned participants, fresh, owners, leases, scripted;
#define oso_combat_roster() participants
#define oso_fresh_clones() fresh
#define oso_owner_id(i) (owners&(1u<<(i)))
#define oso_actor_generation(n) (leases&(1u<<((n)-1)))
#define oso_hero_terminal(hero) ((hero)->terminal)
#define oso_scripted_entry() scripted
#define oso_barrel_rule(ai) (ai)
static int ray_control=1;
static Mind *oso_key_mind(HIE_tdstSuperObject *so)
{
    return so && so->object.h_Brain ? so->object.h_Brain->p_stMind : NULL;
}
static int oso_key_bool(Mind *mind,unsigned count,unsigned i)
{
    return mind && mind==oso_key_mind(heroes) && count==115 && i==16 ? ray_control : -1;
}
#define fn_h_StandardGameGetSuperObject(st) ((st)->self)
#define GAM_fn_hGetCurrentSector(so) ((so)->object.h_SectInfo)

#ifdef OSO_TEST_GATE
#define OSO_PICKUPS_H
#define GAM_g_ulEngineTrameNumber tick
static HIE_tdstSuperObject *oso_gate_candidate,*oso_running_pickup,*oso_pickup_owner;
static int oso_reaction_kind,gate_waiting;
static int oso_gate_waiting(void) { return gate_waiting; }
static unsigned oso_interaction_seat(void *p) { return p==&heroes[1] ? 2u : 0u; }
#endif
#include "oso_sector_union.h"

void __cdecl fn_vReInitActorsWhenSectorBecomesActive(HIE_tdstSuperObject *sector)
{
    ++sector->resets;
}

#endif
