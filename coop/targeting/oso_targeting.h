#ifndef OSO_TARGETING_H
#define OSO_TARGETING_H
/* GameEng.c includes this after oso_pickups.h and oso_life.h. A script may
 * nest another actor's reaction, so both actor identity and scope matter. */
typedef struct {
    HIE_tdstSuperObject *actor, *target;
    unsigned reads, pirate, spatial_only, main_reads, guardian_vector, guardian_pair, clark_step, whale;
    unsigned rhop_bomb;
} OsoEnemyScope;
static OsoEnemyScope oso_enemy;

extern void *oso_player_actor(int seat);
#ifdef OSO_COMBAT_TARGETING
extern int oso_enemy_aim_mode(void *);
extern int oso_whale_predator(void *);
extern int oso_jano_attack_phase(void *);
extern unsigned oso_combat_roster(void);
#endif

static int oso_is_player_actor(HIE_tdstSuperObject *so)
{
    int seat;
    if (!so) return 0;
    if (so == g_stEngineStructure.g_hMainActor) return 1;
    for (seat = 1; seat <= 4; ++seat)
        if (so == oso_player_actor(seat)) return 1;
    return 0;
}

HIE_tdstSuperObject *oso_ai_target(HIE_tdstSuperObject *actor)
{
    if (!oso_enemy.spatial_only && actor && actor == oso_enemy.actor && oso_enemy.target) {
        ++oso_enemy.reads;
        ++oso_enemy.main_reads;
        return oso_enemy.target;
    }
    return oso_pickup_target(actor);
}

/* The Whale piranha asks the original hero for a state bit and its
 * distance to the actor in DSG 0. Its reflex also queries angle and range
 * in the opposite direction. Keep both origins on the contact recipient. */
void *oso_whale_origin(void *actor,void *origin)
{
    if (oso_enemy.whale && actor==oso_enemy.actor && oso_enemy.target &&
        origin && origin==g_stEngineStructure.g_hMainActor) {
        ++oso_enemy.reads;
        return oso_enemy.target;
    }
    return origin;
}

/* Some scripts use a cached hero reference instead of MainActor. Override
 * only approved read-only spatial queries. Keep the original reference in
 * variables, hit attribution, collisions and all other script operations. */
HIE_tdstSuperObject *oso_aim_at(HIE_tdstSuperObject *actor, HIE_tdstSuperObject *query)
{
    if (oso_enemy.rhop_bomb && actor==oso_enemy.actor && query &&
        query==g_stEngineStructure.g_hMainActor) return oso_enemy.target;
    if (oso_enemy.whale) return oso_whale_origin(actor,query);
#if defined(OSO_COMBAT_TARGETING) && defined(RAYMAN2_REGRESS)
    if (actor && actor==oso_enemy.actor && oso_enemy.spatial_only &&
        !strcmp(g_stEngineStructure.szLevelName,"Vulca_20") &&
        (query!=g_stEngineStructure.g_hMainActor || oso_jano_attack_phase(actor)!=7))
        return query;
#endif
    if (oso_enemy.pirate && actor == oso_enemy.actor && oso_is_player_actor(query)) {
        ++oso_enemy.reads;
        return oso_enemy.target;
    }
    return query;
}

/* Jano's behavior 2 copies linkedHero.Position into DSG 11 before
 * computing a spawn's direction. Never rewrite a waypoint or a setter. */
void *oso_jano_position(void *actor,void *query)
{
#if defined(OSO_COMBAT_TARGETING) && defined(RAYMAN2_REGRESS)
    if (actor && actor==oso_enemy.actor && oso_enemy.spatial_only && oso_enemy.target &&
        query && query==g_stEngineStructure.g_hMainActor &&
        oso_jano_attack_phase(actor)==2) {
        ++oso_enemy.reads;
        return oso_enemy.target;
    }
#else
    (void)actor;
#endif
    return query;
}

/* Rhop's first arena also checks abs(linkedHero.DistanceXToPerso(Me)).
 * The linked hero is the origin of the query, so the existing override
 * for its argument would leave this one comparison pinned to P1. */
void *oso_rhop_axis(void *actor,void *origin)
{
#if defined(OSO_COMBAT_TARGETING) && defined(RAYMAN2_REGRESS)
    MS_tdxHandleToStandardGame s;
    if (actor && actor==oso_enemy.actor && oso_enemy.target && !oso_enemy.spatial_only &&
        origin && origin==g_stEngineStructure.g_hMainActor &&
        !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") &&
        (s=oso_std((HIE_tdstSuperObject *)actor)) && s->otObjectPersonalType==19) {
        ++oso_enemy.reads;
        return oso_enemy.target;
    }
#else
    (void)actor;
#endif
    return origin;
}

/* Dot(MainActor, Position) reads a field directly, bypassing Function.c.
 * The spatial-only scope keeps MainActor native for every other use.
 * Full targeting scopes have already resolved the keyword in Keyword.c. */
void *oso_aim_position(void *actor, void *query)
{
    if (!actor || !query || !oso_enemy.spatial_only ||
        query != g_stEngineStructure.g_hMainActor) return query;
    return oso_aim_at(actor, query);
}

/* Helic_30 guardian 14, behaviors 5 and 6. The close-range test sends
 * type 52 followed by vector 0 to MainActor. Both belong to the hero
 * selected for this reaction, including when P1 is no longer alive.
 * The installer passes only direct MainActor calls with literal operands. */
void *oso_guardian_collider(void *actor, void *query, int vector, long priority, long value)
{
#ifdef RAYMAN2_REGRESS
    MS_tdxHandleToStandardGame s;
    unsigned pending;
    /* In full boss scope Keyword.c already resolved MainActor to the
     * chosen hero. Observe that exact pair without redirecting it again. */
    if (!actor || actor!=oso_enemy.actor || !oso_enemy.target || !query ||
        query!=(oso_enemy.spatial_only ? g_stEngineStructure.g_hMainActor : oso_enemy.target) ||
        strcmp(g_stEngineStructure.szLevelName,"Helic_30")) return query;
    /* Both aim modes already check the exact guardian family and model. */
    s=oso_std((HIE_tdstSuperObject *)actor);
    if (!s || s->otObjectPersonalType!=13) return query;
    pending=oso_enemy.guardian_vector;
    oso_enemy.guardian_vector=0;
    if (priority!=255 || (vector ? !pending || value!=0 : value!=52)) return query;
    oso_enemy.guardian_vector=!vector;
    if (vector) oso_enemy.guardian_pair=1;
    return oso_enemy.target;
#else
    (void)actor; (void)vector; (void)priority; (void)value;
    return query;
#endif
}

/* Morb_20 Clark's fifth behavior tests body zone 1 against a fixed
 * reference to the original hero. Only the native collision result can
 * authorize the following vector/type/real sequence in this reaction. */
void *oso_clark_zone(void *actor,void *body,void *query,unsigned zone)
{
#if defined(OSO_COMBAT_TARGETING) && defined(RAYMAN2_REGRESS)
    extern int oso_clark_contact_phase(void *);
    if (actor && actor==oso_enemy.actor && actor==body && zone==1 &&
        query && query==g_stEngineStructure.g_hMainActor && oso_enemy.target &&
        oso_clark_contact_phase(actor)) {
        oso_enemy.clark_step=1;
        ++oso_enemy.reads;
        return oso_enemy.target;
    }
#else
    (void)actor; (void)body; (void)zone;
#endif
    return query;
}

void oso_clark_detected(void *actor,void *target,int detected)
{
    if (actor && actor==oso_enemy.actor && oso_enemy.clark_step==1)
        oso_enemy.clark_step=detected && target==oso_enemy.target ? 2 : 0;
}

void *oso_clark_collider(void *actor,void *query,int kind,long priority,long value)
{
    unsigned step=oso_enemy.clark_step;
    if (step<2 || actor!=oso_enemy.actor || !query || query!=g_stEngineStructure.g_hMainActor)
        return query;
    oso_enemy.clark_step=0;
    if (priority!=100 || kind!=(int)step || value!=(step==3 ? 5 : 0)) return query;
    if (step<4) oso_enemy.clark_step=step+1;
    return oso_enemy.target;
}

#ifdef RAYMAN2_REGRESS
#include "oso_eligible.h"
static int oso_enemy_family(HIE_tdstSuperObject *so, char *family)
{
    MS_tdxHandleToStandardGame s = oso_std(so);
    if (!s || s->otObjectFamilyType < 0 || !so->hGlobalMatrix ||
        !(s->ucMiscFlags & GAM_C_Active) || (s->ucMiscFlags & GAM_C_DesactivateAtAll) ||
        HIE_fn_SO_bIsSuperimposed(so)) return 0;
    oso_type_label(family, s->otObjectFamilyType, 0);
    /* Mixed projectile and generic controller families also contain friendly
     * actors. Never classify them from a substring or from their map. */
#ifdef OSO_COMBAT_TARGETING
    return oso_enemy_aim_mode(so) != 0;
#else
    return !_stricmp(family, "pirate_sbire") || !_stricmp(family, "crab") ||
           !_stricmp(family, "piranha") || !_stricmp(family, "piranhapeti");
#endif
}

#if defined(OSO_COMBAT_TARGETING)
/* The native intelligence ordinal reader is defined in oso_combat.h. */
static int oso_grapple_phase(HIE_tdstSuperObject *so);
typedef struct {
    HIE_tdstSuperObject *guardian, *hero, *world;
    uint64_t lease;
    int seat;
} OsoGuardianContact;
static OsoGuardianContact oso_guardian_capture_target;

/* The direct 52/vector pair is only a candidate. On the next AI6 reaction
 * require the same recipient's native behavior 22 and capture action. The
 * raw clip survives its last frame, when the packed wire pose is already 0.
 * Consume the evidence: only another complete pair can renew it. */
static int oso_guardian_recipient(HIE_tdstSuperObject *so)
{
    OsoGuardianContact c=oso_guardian_capture_target;
    MS_tdxHandleToStandardGame h;
    unsigned bit;
    oso_guardian_capture_target=(OsoGuardianContact){0};
    if (c.guardian!=so || !c.world || c.world!=gp_stDynamicWorld || !c.lease ||
        oso_player_actor(c.seat)!=c.hero || oso_actor_generation(c.seat)!=c.lease) return 0;
    bit=1u<<(c.seat-1);
    if ((((unsigned)oso_dead_mask() | oso_new_deaths) & bit) ||
        !(h=oso_std(c.hero)) || !h->ucHitPoints || !(h->ucMiscFlags & GAM_C_Active) ||
        (h->ucMiscFlags & GAM_C_DesactivateAtAll) || HIE_fn_SO_bIsSuperimposed(c.hero) ||
        oso_hero_terminal(c.hero)!=22 ||
        oso_death_clip(c.hero)!=1u+143) return 0;
    return c.seat;
}
#endif

static double oso_enemy_dist(HIE_tdstSuperObject *so, HIE_tdstSuperObject *hero, unsigned bit,
                             int guardian_capture, int wake)
{
    MS_tdxHandleToStandardGame s = oso_std(so);
    MTH3D_tdstVector delta;
    double d;
#ifdef OSO_COMBAT_TARGETING
    if (!(oso_combat_roster() & bit) || oso_shell_staged(hero) ||
        oso_ski_staged(hero) || oso_mine_staged(hero) || oso_razor_recovery_staged(hero)) return -1.0;
#endif
    if ((!guardian_capture && !oso_living_hero(hero,bit)) || !hero->hGlobalMatrix) return -1.0;
    MTH3D_M_vSubVector(&delta,
        POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
        POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero)));
    d = MTH3D_M_xSqrVector(&delta);
    if (!(d >= 0.0 && d <= 1.0e14)) return -1.0;
    /* Native culling follows the main actor. Any nearby live clone can
     * wake the enemy, using the same native norm and limit. */
    if (wake && hero != g_stEngineStructure.g_hMainActor && (s->ucMiscFlags & GAM_C_TooFar) &&
        (s->ulCustomBits & (GAM_C_CustBitNoAnimPlayerWhenTooFar |
                            GAM_C_CustBitNoAIWhenTooFar | GAM_C_CustBitNoMecaWhenTooFar)) &&
        MTH_M_bLess(MTH3D_M_xNorm1Vector(&delta),
                    MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(s))))
        fn_vStandardGameSetTooFar(s, FALSE);
    return d;
}
#endif

#ifdef OSO_BAST_GUNNER
static int oso_guard_standard(MS_tdxHandleToStandardGame);
static int oso_water_gunner(HIE_tdstSuperObject *);
static int oso_gunner_candidate(int);
static void oso_gunner_react(HIE_tdstSuperObject *,int);
#endif

static void oso_react_enemy(HIE_tdstSuperObject *so)
{
#ifdef RAYMAN2_REGRESS
    char family[16];
    const char *path, *level = g_stEngineStructure.szLevelName;
#if defined(OSO_RESCUE_REPLAY_H) && defined(OSO_CAGE_LUM_NATIVE_H)
    if (oso_replay_wait(so,oso_cp_read_restore)) return;
#endif
#if defined(OSO_COMBAT_TARGETING)
    if (oso_guardian_capture_target.guardian && (!g_stEngineStructure.g_hMainActor ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || strcmp(level,"Helic_30")))
        oso_guardian_capture_target=(OsoGuardianContact){0};
#endif
    if (g_stEngineStructure.g_hMainActor && !oso_seat() &&
        g_stEngineStructure.eEngineMode == E_EM_ModePlaying &&
        *level && _stricmp(level, "Menu") && (path = getenv("OSO_DIR")) && *path &&
        oso_enemy_family(so, family) && !oso_is_player_actor(so)) {
        OsoEnemyScope previous = oso_enemy;
        long id = (long)oso_std(so)->otObjectPersonalType + 1;
        HIE_tdstSuperObject *chosen = NULL, *recipient = NULL;
        double d[4] = {-1.0, -1.0, -1.0, -1.0};
        int i, slot = 0, present = 0, captured = 0;
        unsigned reads = 0, main_reads = 0, scope_mode = 0;
#ifdef OSO_BAST_GUNNER
        int gunner=oso_guard_standard(oso_std(so)) || oso_water_gunner(so);
#endif
#if defined(OSO_COMBAT_TARGETING)
        int mode=oso_enemy_aim_mode(so);
        int catching=id==14 && (mode==2 || mode==3) && !strcmp(level,"Helic_30") &&
            oso_std(so)->otObjectFamilyType==11 && oso_std(so)->otObjectModelType==13 &&
            oso_grapple_phase(so)==6;
        if (catching) captured=oso_guardian_recipient(so);
        else if (so==oso_guardian_capture_target.guardian || id==14)
            oso_guardian_capture_target=(OsoGuardianContact){0};
#endif
        /* Re-evaluate on every reaction. Empty seats keep their mask bits.
         * A strict comparison resolves ties in favour of the lower seat. */
        for (i = 0; i < 4; ++i) {
            HIE_tdstSuperObject *hero = (HIE_tdstSuperObject *)oso_player_actor(i + 1);
            if (!hero) continue;
#ifdef OSO_BAST_GUNNER
            if (gunner && !oso_gunner_candidate(i+1)) continue;
#endif
            ++present;
            d[i] = oso_enemy_dist(so, hero, 1u << i, i+1==captured, 1);
            if (d[i] >= 0.0 && (!slot || d[i] < d[slot - 1])) {
                slot = i + 1;
                chosen = hero;
            }
            if (i+1==captured && d[i]>=0.0) recipient=hero;
        }
        if (recipient) {
            slot=captured;
            chosen=recipient;
        }
        /* Preserve ordinary play before the co-op actor table is installed. */
        if (!present) {
            oso_react_pickup(so);
            return;
        }
        /* Never hand a native MainActor expression a null pointer. */
        if (slot) {
#if defined(OSO_COMBAT_TARGETING)
            OsoGuardianContact candidate={0};
#endif
            oso_enemy.actor = so;
            oso_enemy.target = chosen;
            oso_enemy.rhop_bomb = 0;
            oso_enemy.reads = oso_enemy.main_reads = oso_enemy.clark_step = 0;
            oso_enemy.guardian_vector = oso_enemy.guardian_pair = 0;
            scope_mode = 1;
#ifdef OSO_COMBAT_TARGETING
            if (catching)
                candidate=(OsoGuardianContact){so,chosen,gp_stDynamicWorld,oso_actor_generation(slot),slot};
            scope_mode = (unsigned)mode;
            oso_enemy.spatial_only = mode == 2;
            oso_enemy.pirate = mode >= 2 || !_stricmp(family, "pirate_sbire");
            oso_enemy.whale = mode==1 && !strcmp(family,"piranha") && oso_whale_predator(so);
#else
            oso_enemy.spatial_only = 0;
            oso_enemy.pirate = !_stricmp(family, "pirate_sbire");
#endif
#ifdef OSO_BAST_GUNNER
            if (gunner) oso_gunner_react(so,slot);
            else
#endif
                fn_vMakeCharacterReact(so);
#if defined(OSO_COMBAT_TARGETING)
            if (catching && oso_enemy.guardian_pair) oso_guardian_capture_target=candidate;
#endif
            reads = oso_enemy.reads;
            main_reads = oso_enemy.main_reads;
            oso_enemy = previous;
        }
        path = getenv("OSO_TARGET_LOG");
        if (path && *path) {
            FILE *log = fopen(path, "ab");
            if (log) {
                fprintf(log, "TARGET %s %lu %ld %s %d %.17g %.17g %.17g %.17g %u %u %u\n", level,
                    (unsigned long)GAM_g_ulEngineTrameNumber, id, family, slot, d[0], d[1], d[2], d[3], reads, scope_mode, main_reads);
                fclose(log);
            }
        }
        return;
    }
#if defined(OSO_COMBAT_TARGETING)
    if (so==oso_guardian_capture_target.guardian) oso_guardian_capture_target=(OsoGuardianContact){0};
#endif
#endif
    oso_react_pickup(so);
}
#endif
