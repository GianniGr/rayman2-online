/* Exercise the actual scoped dispatcher with minimal engine fixtures.
 * Run from an MSVC developer prompt or with a C99 compiler. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif
#define RAYMAN2_REGRESS
enum { GAM_C_Active = 1, GAM_C_DesactivateAtAll = 2, GAM_C_TooFar = 4,
       GAM_C_CustBitNoAnimPlayerWhenTooFar = 8, GAM_C_CustBitNoAIWhenTooFar = 16,
       GAM_C_CustBitNoMecaWhenTooFar = 32, E_EM_ModePlaying = 9 };
typedef double MTH3D_tdstVector;
typedef struct {
    int otObjectFamilyType, otObjectPersonalType, ucMiscFlags, ucHitPoints, ulCustomBits;
    double *hGlobalMatrix;
} HIE_tdstSuperObject, *MS_tdxHandleToStandardGame;
static HIE_tdstSuperObject one, two, pirate, crab, pickup, other, *players[2];
static struct {
    HIE_tdstSuperObject *g_hMainActor;
    int eEngineMode;
    const char *szLevelName;
} g_stEngineStructure = { &one, E_EM_ModePlaying, "Water_10" };
static int seat, dead, normal, reacted, errors, checks;
static unsigned oso_new_deaths;
static const char *host = "host";
static unsigned long GAM_g_ulEngineTrameNumber;
static const char *families[] = { "Rayman", "pirate_sbire", "crab", "Lums", "projectiles" };
static HIE_tdstSuperObject *selected;
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d\n",__LINE__); ++errors; } ++checks; } while (0)
#define oso_std(o) (o)
/* The dispatcher probes all four seats even in a two-seat session. */
void *oso_player_actor(int slot)
{
    REQUIRE(slot >= 1 && slot <= 4);
    return slot >= 1 && slot <= 2 ? players[slot - 1] : NULL;
}
#define oso_seat() seat
#define oso_dead_mask() dead
#define getenv(k) (strcmp((k), "OSO_DIR") ? NULL : host)
#define oso_type_label(out, idx, kind) strcpy(out, families[idx])
#define HIE_fn_SO_bIsSuperimposed(o) 0
#define HIE_fn_hGetSuperObjectGlobalMatrix(o) ((o)->hGlobalMatrix)
#define POS_fn_p_stGetTranslationVector(v) (v)
#define MTH3D_M_vSubVector(out, a, b) (*(out) = *(a) - *(b))
#define MTH3D_M_xSqrVector(v) (*(v) * *(v))
#define MTH3D_M_xNorm1Vector(v) fabs(*(v))
#define MTH_M_bLess(a, b) ((a) < (b))
#define MTH_M_xLongToReal(v) (v)
#define fn_ucStandardGameGetTooFarLimit(s) 12.0
#define fn_vStandardGameSetTooFar(s, value) ((s)->ucMiscFlags &= ~GAM_C_TooFar)
static HIE_tdstSuperObject *oso_pickup_target(HIE_tdstSuperObject *so)
{
    return so == &pickup ? &two : &one;
}
static void oso_react_pickup(HIE_tdstSuperObject *so) { (void)so; ++normal; }
static void fn_vMakeCharacterReact(HIE_tdstSuperObject *so);
#include "oso_targeting.h"
static void fn_vMakeCharacterReact(HIE_tdstSuperObject *so)
{
    ++reacted;
    REQUIRE(g_stEngineStructure.g_hMainActor == &one);
    REQUIRE(oso_ai_target(&pickup) == &two);
    REQUIRE(oso_ai_target(&other) == &one);
    if (so == &pirate) {
        REQUIRE(oso_enemy.actor == &pirate && !oso_enemy.reads && !oso_enemy.main_reads);
        oso_react_enemy(&crab);
        REQUIRE(oso_enemy.actor == &pirate && !oso_enemy.reads && !oso_enemy.main_reads);
        selected = oso_ai_target(so);
        REQUIRE(oso_enemy.reads == 1);
        REQUIRE(oso_aim_at(&pirate, &one) == selected);
        /* A recycled pointer outside the table is no longer a hero. */
        REQUIRE(oso_aim_at(&pirate, &two) == (players[1] ? selected : &two));
        REQUIRE(oso_aim_at(&pirate, &pickup) == &pickup);
        REQUIRE(oso_aim_at(&other, &one) == &one);
        REQUIRE(oso_enemy.reads == (players[1] ? 3u : 2u) && oso_enemy.main_reads == 1);
    } else {
        REQUIRE(so == &crab && oso_enemy.actor == &crab);
        REQUIRE(oso_ai_target(&pirate) == &one);
        REQUIRE(oso_ai_target(so) != NULL);
        REQUIRE(oso_aim_at(so, &two) == &two);
        REQUIRE(oso_enemy.reads == 1 && oso_enemy.main_reads == 1);
    }
}
int main(void)
{
    double pos[] = {0, 20, 19, 3, 5, 5};
    HIE_tdstSuperObject *actors[] = { &one, &two, &pirate, &crab, &pickup, &other };
    int i;
    for (i = 0; i < 6; ++i) {
        actors[i]->hGlobalMatrix = pos + i;
        actors[i]->otObjectFamilyType = i ? i - 1 : 0;
        actors[i]->ucMiscFlags = GAM_C_Active;
        actors[i]->ucHitPoints = 5;
    }
    oso_react_enemy(&pirate); /* No actor table installed */
    players[0] = &one;
    players[1] = &two;
    seat = 2; oso_react_enemy(&pirate);
    seat = 0; host = ""; oso_react_enemy(&pirate);
    host = "host"; g_stEngineStructure.szLevelName = "Menu"; oso_react_enemy(&pirate);
    g_stEngineStructure.szLevelName = "Water_10";
    oso_react_enemy(&pickup);
    oso_react_enemy(&other);
    REQUIRE(normal == 6 && !reacted);
    pirate.ucMiscFlags |= GAM_C_TooFar;
    pirate.ulCustomBits = GAM_C_CustBitNoAIWhenTooFar;
    oso_react_enemy(&pirate);
    REQUIRE(!(pirate.ucMiscFlags & GAM_C_TooFar));
    REQUIRE(selected == &two && reacted == 2);
    REQUIRE(oso_ai_target(&pirate) == &one && !oso_enemy.actor);
    pos[2] = 10; oso_react_enemy(&pirate); REQUIRE(selected == &one);
    dead = 1; oso_react_enemy(&pirate); REQUIRE(selected == &two);
    oso_new_deaths = 2; oso_react_enemy(&pirate); REQUIRE(reacted == 6);
    dead = 0; pos[2] = 19; oso_react_enemy(&pirate); REQUIRE(selected == &one);
    oso_new_deaths = 0; two.ucHitPoints = 0; oso_react_enemy(&pirate); REQUIRE(selected == &one);
    two.ucHitPoints = 2; pos[1] = NAN; oso_react_enemy(&pirate); REQUIRE(selected == &one);
    pos[1] = 20; one.hGlobalMatrix = NULL; oso_react_enemy(&pirate); REQUIRE(selected == &two);
    one.hGlobalMatrix = pos;
    players[1] = NULL; /* P2 disconnected, P1 still in the actor table */
    oso_react_enemy(&pirate);
    REQUIRE(selected == &one && !oso_enemy.actor && normal == 6);
    REQUIRE(oso_aim_at(&pirate, &two) == &two);
    printf("%d targeting checks, %d failures\n", checks, errors);
    return errors != 0;
}
