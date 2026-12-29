#ifndef OSO_COMBAT_H
#define OSO_COMBAT_H
#include "combat_policy.h"
#include <stdint.h>
extern void oso_razor_sub(void *,void *,int,unsigned,int);
extern void oso_razor_hit(void *,const OsoCombatEvent *,unsigned);
extern void oso_ri_loss(void *,const OsoCombatEvent *,unsigned);
extern unsigned oso_charge_damage(void *,void *,uint64_t *);
extern int oso_charge_finish(void *,uint64_t,unsigned,unsigned,unsigned);
#include "oso_scale_types.h"
extern int oso_damage_generator(void *, unsigned long);
extern int oso_damage_effect(void *, unsigned long);
extern int oso_direct_owner(void *, unsigned long);
extern uint64_t oso_direct_serial(void *, unsigned long);
extern int oso_recent_grapple_release(unsigned long, uint64_t);
extern int oso_recent_grapple_departure(unsigned long, uint64_t);
extern int oso_recent_grapple_expiry(unsigned long, uint64_t);
extern int oso_launch_tick(unsigned long);
extern int oso_direct_shooter(void *, unsigned long, int);
extern uint64_t oso_damage_lease(unsigned);
extern void oso_expire_generators(void);
extern int oso_party_paused(void);
extern int oso_health(int, int *);
extern void oso_scale_native_max(void *, unsigned);
extern int oso_confirmed_enemy_death(void *);
extern unsigned oso_combat_roster(void);
extern int oso_boss_active(void);
extern int oso_scene_active(void);
extern int oso_encounter_kind(void);

#define OSO_REBASE 3u
#define OSO_RHOP_PHASE_RESET 2

#ifdef RAYMAN2_REGRESS
/* Fixed personal IDs are map-local. Skip recyclable Always pool slots. */
typedef struct {
    long id;
    const HIE_tdstSuperObject *so;
    long model;
    OsoCombatVictim victim;
    unsigned long credited_life;
} OsoCombatEntry;
static OsoCombatEntry oso_combat_entries[256];
static void *oso_rhop_arena_root;
static unsigned long oso_rhop_arena_frame;
static void oso_impact_defeated(void *actor);
static uint64_t oso_kill_sequence;
static struct { uint64_t lease, total; } oso_totals[4];

static void oso_credit_defeat(OsoCombatEntry *entry, OsoCombatEvent *e,
                              const char *level, unsigned long frame, unsigned cause)
{
    uint64_t lease;
    unsigned index;
    const char *name;
    FILE *kills;
    if (!e->defeated || !e->owner || e->owner > 4 ||
        entry->credited_life == e->life) return;
    lease = oso_damage_lease(e->owner);
    if (!lease) return;
    entry->credited_life = e->life;
    index = e->owner - 1;
    if (oso_totals[index].lease != lease) {
        oso_totals[index].lease = lease;
        oso_totals[index].total = 0;
    }
    ++oso_totals[index].total;
    ++oso_kill_sequence;
    name = getenv("OSO_KILL_LOG");
    kills = name && *name ? fopen(name, "ab") : NULL;
    if (kills) {
        fprintf(kills, "KILL %s %lu %ld %lu %u %llu %u %llu %llu\n",
                level, frame, entry->id, e->life, e->owner,
                (unsigned long long)lease, cause, (unsigned long long)oso_kill_sequence,
                (unsigned long long)oso_totals[index].total);
        fclose(kills);
    }
}
typedef struct {
    void *actor, *root;
    long id, family, model;
    unsigned long packet, frame, epoch;
    char level[sizeof g_stEngineStructure.szLevelName];
} OsoEnemyPosition;
static OsoEnemyPosition oso_positions[1024];

/* Two live actors may share their low ID byte. Do not evict either's
 * freshness record, which would re-enable local AI every other frame. */
static OsoEnemyPosition *oso_position_record(long id)
{
    unsigned offset;
    for (offset=0; offset<1024; ++offset) {
        OsoEnemyPosition *entry=&oso_positions[(id+offset)&1023];
        if (!entry->actor || entry->id==id) return entry;
    }
    return NULL;
}
static unsigned long oso_combat_last_frame;
static HIE_tdstSuperObject *oso_combat_root;
static char oso_combat_level[sizeof g_stEngineStructure.szLevelName];

static void oso_combat_sample(HIE_tdstSuperObject *so, const char *family,
                              unsigned evidence, unsigned seat)
{
    MS_tdxHandleToStandardGame s = oso_std(so);
    unsigned long frame = (unsigned long)GAM_g_ulEngineTrameNumber;
    const char *level = g_stEngineStructure.szLevelName;
    long id;
    size_t i;
    OsoCombatEntry *entry;
    OsoCombatEvent e;
    if (!s || s->otObjectPersonalType < 0 ||
        s->otObjectPersonalType >= C_AlwaysObjectType ||
        (s->ucMiscFlags & GAM_C_Always)) return;
    if (gp_stDynamicWorld != oso_combat_root || frame < oso_combat_last_frame ||
        strncmp(level, oso_combat_level, sizeof oso_combat_level)) {
        oso_combat_root = gp_stDynamicWorld;
        memset(oso_combat_entries, 0, sizeof oso_combat_entries);
        memcpy(oso_combat_level, level, sizeof oso_combat_level);
    }
    oso_combat_last_frame = frame;
    id = (long)s->otObjectPersonalType + 1;
    for (i = 0; i < sizeof oso_combat_entries / sizeof *oso_combat_entries; ++i) {
        entry = &oso_combat_entries[i];
        if (entry->id && entry->id != id) continue;
        if (!entry->id || entry->so != so || entry->model != s->otObjectModelType) {
            memset(entry, 0, sizeof *entry);
            entry->id = id;
            entry->so = so;
            entry->model = s->otObjectModelType;
        }
        if (evidence == OSO_REBASE && entry->victim.hp && s->ucHitPoints) {
            entry->victim.hp = s->ucHitPoints;
            return;
        }
        if (oso_combat_observe(&entry->victim, (unsigned)s->ucHitPoints, evidence, seat, &e)) {
            const char *path = getenv("OSO_COMBAT_LOG");
            FILE *log = path && *path ? fopen(path, "ab") : NULL;
            oso_razor_hit(so,&e,evidence);
            oso_ri_loss(so,&e,evidence);
            if (e.defeated) oso_impact_defeated(so);
            oso_credit_defeat(entry, &e, level, frame, evidence);
            if (log) {
                fprintf(log, "COMBAT %s %lu %ld %s %lu %u %u %u %u %u\n", level, frame,
                        id, family, e.life, e.before, e.after, e.damage, e.defeated, e.owner);
                fclose(log);
            }
        }
        return;
    }
    /* Full table: skip an untracked enemy instead of evicting a live record. */
}

static int oso_fixed_combat_identity(HIE_tdstSuperObject *actor, char family[16], char model[16])
{
    MS_tdxHandleToStandardGame s = oso_std(actor);
    if (!s || s->otObjectPersonalType < 0 || s->otObjectPersonalType >= C_AlwaysObjectType ||
        s->otObjectFamilyType < 0 || s->otObjectModelType < 0 ||
        (s->ucMiscFlags & GAM_C_Always) || oso_is_player_actor(actor)) return 0;
    oso_type_label(family, s->otObjectFamilyType, 0);
    oso_type_label(model, s->otObjectModelType, 1);
    return 1;
}

static int oso_guard_standard(MS_tdxHandleToStandardGame s)
{
    return s && s->otObjectFamilyType==18 && s->otObjectModelType==25 &&
        (s->otObjectPersonalType==26 || s->otObjectPersonalType==80) &&
        !strcmp(g_stEngineStructure.szLevelName,"Bast_20");
}

static int oso_combat_enemy(HIE_tdstSuperObject *actor, char family[16])
{
    MS_tdxHandleToStandardGame s;
    char model[16];
    if (!oso_fixed_combat_identity(actor,family,model)) return 0;
    s=oso_std(actor);
    if (oso_bast_guard(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model))
        return oso_guard_standard(s);
    return oso_scale_type(g_stEngineStructure.szLevelName, s->otObjectPersonalType,
                          family, model) != 0;
}

static int oso_combat_source(HIE_tdstSuperObject *source, unsigned *cause)
{
    MS_tdxHandleToStandardGame s;
    unsigned seat;
    *cause = OSO_CAUSE_UNKNOWN;
    if (!source) return 0;
    for (seat = 1; seat <= 4; ++seat)
        if (source == oso_player_actor((int)seat)) {
            *cause = OSO_CAUSE_DIRECT;
            return (int)seat;
        }
    if (source == g_stEngineStructure.g_hMainActor) return -1;
    s = oso_std(source);
    if (s && s->otObjectPersonalType >= C_AlwaysObjectType) {
        unsigned long index = s->otObjectPersonalType - C_AlwaysObjectType;
        int owner = (s->ulCustomBits & GAM_C_CustBitProjectile)
            ? oso_damage_generator(source, index) : oso_damage_effect(source, index);
        if (owner > 0) *cause = OSO_CAUSE_GENERATOR;
        return owner;
    }
    return 0;
}
#endif

static unsigned oso_actor_permissions(void *actor)
{
#ifdef RAYMAN2_REGRESS
    char family[16], model[16];
    MS_tdxHandleToStandardGame s = oso_std(actor);
    if (!s || !oso_fixed_combat_identity(actor,family,model)) return 0;
    if (oso_bast_guard(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model) &&
        !oso_guard_standard(s)) return 0;
    return oso_enemy_permissions(g_stEngineStructure.szLevelName,
                                 s->otObjectPersonalType, family, model);
#else
    (void)actor;
    return 0;
#endif
}

int oso_replicated_enemy(void *actor)
{
    return !!(oso_actor_permissions(actor) & OSO_POSE);
}

int oso_boss_identity(void *actor)
{
    return !!(oso_actor_permissions(actor) & OSO_BOSS_ACTOR);
}

/* MIC_PiranhaGobe has linked-hero reads in addition to its MainActor
 * contact. Match the three fixed instances whose PC script was checked. */
int oso_whale_predator(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s;
    char family[16],model[16];
    const char *map=g_stEngineStructure.szLevelName;
    if (oso_seat() || !so || !(s=oso_std(so)) || !(s->ucMiscFlags&GAM_C_Active) ||
        (s->ucMiscFlags&GAM_C_DesactivateAtAll) || oso_scene_active() ||
        oso_encounter_kind()==OSO_SCRIPTED_PART) return 0;
    if (!((s->otObjectFamilyType==16 && s->otObjectModelType==22 &&
           s->otObjectPersonalType==23 && !strcmp(map,"Whale_05")) ||
          (s->otObjectFamilyType==15 && s->otObjectModelType==19 &&
           (s->otObjectPersonalType==19 || s->otObjectPersonalType==20) &&
           !strcmp(map,"Whale_10")))) return 0;
    return oso_fixed_combat_identity(so,family,model) && !strcmp(family,"piranha") &&
        !strcmp(model,"MIC_PiranhaGobe");
#else
    (void)actor;
    return 0;
#endif
}

/* Facing belongs to the host's moving actor. Never redirect a guest's
 * script or infer a target from the direction the actor is looking. */
int oso_enemy_facing(void *actor)
{
#ifdef RAYMAN2_REGRESS
    MS_tdxHandleToStandardGame s;
    unsigned permissions;
    if (!actor || !(s=oso_std((HIE_tdstSuperObject *)actor)) ||
        !(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        !s->ucHitPoints || s->ucHitPoints>s->ucHitPointsMax ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        oso_scene_active() || oso_encounter_kind()==OSO_SCRIPTED_PART) return 0;
    permissions=oso_actor_permissions(actor);
    return (permissions&OSO_POSE) && (permissions&(OSO_PROXY_AI|OSO_BOSS_ACTOR));
#else
    (void)actor;
    return 0;
#endif
}

#ifdef RAYMAN2_REGRESS
static int oso_rhop_phase(void *actor);
static int oso_plum_spider_ready(HIE_tdstSuperObject *so);
int oso_jano_attack_phase(void *actor);
#endif

#ifdef OSO_BAST_GUNNER
static int oso_gunner_aim(HIE_tdstSuperObject *);
static int oso_gunner_flight(HIE_tdstSuperObject *);
#endif

int oso_enemy_aim_mode(void *actor)
{
    unsigned permissions = oso_actor_permissions(actor);
#ifdef RAYMAN2_REGRESS
    if (permissions & OSO_BOSS_ACTOR) {
        MS_tdxHandleToStandardGame s=oso_std(actor);
        /* Never reroute a cutscene, script or a defeated boss. Only a
         * confirmed encounter can redirect its scoped MainActor reads. */
        if (oso_scene_active() || oso_encounter_kind()==OSO_SCRIPTED_PART) return 0;
        if (s->ucHitPointsMax && !s->ucHitPoints) return 0;
        /* Jano's travel rules read the linked hero's distance to named
         * waypoints. Even a boss lock must not retarget those tests. */
        if (s->otObjectPersonalType==40 && !strcmp(g_stEngineStructure.szLevelName,"Vulca_20"))
            return oso_jano_attack_phase(actor) ? 2 : 0;
        /* In the first arena the only MainActor reads in these seven
         * behaviors are two position checks and the three contact writes.
         * Preserve every other behavior, including the phase transition
         * and the second arena's linked vehicle, even under a boss lock. */
        if (s->otObjectPersonalType==19 && !strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) {
            switch (oso_rhop_phase(actor)) {
            case 2: case 3: case 13: case 14: case 16: case 17: case 19:
                return oso_boss_active() ? 3 : 1;
            default: return 0;
            }
        }
        if (oso_boss_active() && s->ucHitPointsMax && s->ucHitPoints) return 3;
        /* Plum_20's boss shares the ordinary spider's intelligence, reflex
         * and contact macro. A live spider can pursue a teammate even when
         * no encounter lock is installed. Keep cached references native. */
        if (s->otObjectPersonalType==72 && !strcmp(g_stEngineStructure.szLevelName,"Plum_20") &&
            oso_plum_spider_ready(actor)) return 1;
    }
#endif
    if (!(permissions & OSO_AIM)) return 0;
#ifdef OSO_BAST_GUNNER
    if (oso_guard_standard(oso_std((HIE_tdstSuperObject *)actor))) return oso_gunner_aim(actor);
#endif
    return (permissions & OSO_SPATIAL_ONLY) ? 2 : 1;
}

#ifdef RAYMAN2_REGRESS
static int oso_same_proxy(const OsoEnemyPosition *p,HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame s)
{
    return p && p->actor==so && p->packet && p->epoch && p->epoch==oso_snapshot_epoch() &&
        p->root==gp_stDynamicWorld && p->id==s->otObjectPersonalType &&
        p->family==s->otObjectFamilyType && p->model==s->otObjectModelType &&
        !strncmp(p->level,g_stEngineStructure.szLevelName,sizeof p->level);
}

/* During the delay between I8 and KillPerso, #81 must keep the relay
 * alert. Do not let the guest restart I1 or decide the defeat locally. */
static int oso_guard_waiting_for_retirement(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame s)
{
    return oso_guard_standard(s) && oso_confirmed_enemy_death(so);
}
#endif

void oso_enemy_positioned(void *actor, unsigned long tick)
{
#ifdef RAYMAN2_REGRESS
    MS_tdxHandleToStandardGame s;
    OsoEnemyPosition *p;
    if (!oso_seat() || !tick || !gp_stDynamicWorld || !(oso_actor_permissions(actor) & OSO_PROXY_AI)) return;
    s = oso_std(actor);
    if (!(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        (!s->ucHitPoints && !oso_guard_waiting_for_retirement(actor,s)) ||
        !s->ucHitPointsMax || s->ucHitPoints>s->ucHitPointsMax) return;
    p = oso_position_record(s->otObjectPersonalType);
    if (!p) return;
    if (oso_same_proxy(p,actor,s) && tick<=p->packet) return;
    p->actor = actor;
    p->root = gp_stDynamicWorld;
    p->id = s->otObjectPersonalType;
    p->family = s->otObjectFamilyType;
    p->model = s->otObjectModelType;
    memcpy(p->level,g_stEngineStructure.szLevelName,sizeof p->level);
    p->packet = tick;
    p->epoch = oso_snapshot_epoch();
    p->frame = GAM_g_ulEngineTrameNumber;
#else
    (void)actor; (void)tick;
#endif
}

#ifdef RAYMAN2_REGRESS
static int oso_enemy_driven(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s = oso_std(so);
    OsoEnemyPosition *p;
    if (!s || (!s->ucHitPoints && !oso_guard_waiting_for_retirement(so,s)) ||
        s->ucHitPoints>s->ucHitPointsMax ||
        !(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        s->otObjectPersonalType < 0 ||
        s->otObjectPersonalType >= C_AlwaysObjectType) return 0;
    p = oso_position_record(s->otObjectPersonalType);
    return oso_same_proxy(p,so,s) &&
           (oso_party_paused() || (unsigned long)GAM_g_ulEngineTrameNumber - p->frame <= 3ul) &&
           (oso_actor_permissions(so) & OSO_PROXY_AI);
}
#endif

uint64_t oso_combat_kills(unsigned seat)
{
#ifdef RAYMAN2_REGRESS
    uint64_t lease = oso_damage_lease(seat);
    if (!oso_seat() && lease && seat >= 1 && seat <= 4 && oso_totals[seat-1].lease == lease)
        return oso_totals[seat-1].total;
#else
    (void)seat;
#endif
    return 0;
}

/* Opt-in host-only allocation history. Never serialize native pointers. */
void oso_shot_trace(void *actor,const char *event,unsigned long index,
                    uint64_t serial,uint64_t parent,unsigned owner,
                    uint64_t lease,unsigned projectile)
{
#ifdef RAYMAN2_REGRESS
    static FILE *out;
    static int checked;
    char family[16]="_",model[16]="_";
    if (!checked) {
        const char *path=getenv("OSO_SHOT_LOG");
        checked=1;
        if (path && *path && !oso_seat()) out=fopen(path,"ab");
    }
    if (!out) return;
    if (actor) {
        MS_tdxHandleToStandardGame s=oso_std((HIE_tdstSuperObject *)actor);
        if (s && s->otObjectFamilyType>=0 && s->otObjectModelType>=0) {
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            if (s->ulCustomBits&GAM_C_CustBitProjectile) projectile=1;
        }
    }
    fprintf(out,"SHOT %s %lu %s %lu %llu %llu %u %llu %u %s %s\n",
            *g_stEngineStructure.szLevelName ? g_stEngineStructure.szLevelName : "_",
            (unsigned long)GAM_g_ulEngineTrameNumber,event,index,(unsigned long long)serial,(unsigned long long)parent,
            owner,(unsigned long long)lease,projectile,*family?family:"_",*model?model:"_");
    fflush(out);
#else
    (void)actor; (void)event; (void)index; (void)serial; (void)parent;
    (void)owner; (void)lease; (void)projectile;
#endif
}

int oso_combat_projectile(void *actor)
{
#ifdef RAYMAN2_REGRESS
    MS_tdxHandleToStandardGame s = oso_std(actor);
    return s && (s->ulCustomBits & GAM_C_CustBitProjectile);
#else
    (void)actor;
    return 0;
#endif
}

#ifdef RAYMAN2_REGRESS
static int oso_attack_allowed(int owner)
{
    unsigned bit;
    if (!owner) return 1; /* Native environment or enemy. */
    if (owner<1 || owner>4) return 0;
    bit=1u<<(owner-1);
    return (oso_combat_roster() & bit) && oso_living_hero(oso_player_actor(owner),bit);
}

/* One token per pending native operation, including multiple victims of
 * the same attack. Keep the low five bits for the cause and seat. The
 * top range is separate from the hero hurt observer's positive tokens. */
#define OSO_DAMAGE_BASE 0x50000000
#define OSO_DAMAGE_SLOTS 64u
typedef struct {
    void *actor,*shooter,*root;
    uint64_t lease;
    unsigned long frame;
    long id,family,model;
    int token;
    unsigned operand_priority, prior_hp;
    uint64_t beam;
} OsoDamageProof;
static OsoDamageProof oso_proofs[OSO_DAMAGE_SLOTS];
static unsigned oso_damage_sequence;

static void oso_cancel_damage(void *actor)
{
    unsigned i;
    for (i=0;i<OSO_DAMAGE_SLOTS;++i)
        if (oso_proofs[i].actor==actor) oso_proofs[i].actor=NULL;
}

static int oso_damage_token(HIE_tdstSuperObject *actor,unsigned cause,unsigned owner)
{
    MS_tdxHandleToStandardGame s;
    unsigned i;
    if (!oso_combat_owner(cause,owner)) return 1;
    s=oso_std(actor);
    for (i=0;i<OSO_DAMAGE_SLOTS;++i) {
        unsigned serial=++oso_damage_sequence & 0x7fffffu;
        OsoDamageProof *p=&oso_proofs[serial%OSO_DAMAGE_SLOTS];
        if (p->actor && p->frame==GAM_g_ulEngineTrameNumber) continue;
        *p=(OsoDamageProof){actor,oso_player_actor((int)owner),gp_stDynamicWorld,
            oso_damage_lease(owner),GAM_g_ulEngineTrameNumber,
            s->otObjectPersonalType,s->otObjectFamilyType,s->otObjectModelType,
            OSO_DAMAGE_BASE+(int)((serial<<5)+1+cause*8u+owner),0,s->ucHitPoints,0};
        return p->token;
    }
    return 1; /* Keep native damage without evicting another operation. */
}

/* Only observed losses from a verified scalar operation have this trace.
 * The ordinary COMBAT record stays unchanged, including on older readers. */
static void oso_scalar_source(const OsoDamageProof *p,unsigned owner,unsigned hp)
{
    const char *path;
    FILE *f;
    if (!p->operand_priority || hp>=p->prior_hp) return;
    path=getenv("OSO_SOURCE_LOG");
    if (!path || !*path || !(f=fopen(path,"ab"))) return;
    fprintf(f,"SOURCE %s %lu %ld %ld %ld %u %llu %u %u %u %u\n",
            g_stEngineStructure.szLevelName,p->frame,p->id+1,p->family,p->model,
            owner,(unsigned long long)p->lease,((unsigned)(p->token-1)&31u)/8u,
            p->operand_priority,p->prior_hp,hp);
    fclose(f);
}

/* Ignore an already-consumed callback entirely. A valid operation with
 * an expired shooter is still native damage but gets no player credit. */
static int oso_verified_damage(HIE_tdstSuperObject *actor,int token,unsigned owner)
{
    MS_tdxHandleToStandardGame s;
    OsoDamageProof *p;
    if (owner<1 || owner>4 || token<OSO_DAMAGE_BASE) return -1;
    p=&oso_proofs[((unsigned)token>>5)%OSO_DAMAGE_SLOTS];
    if (p->actor!=actor || p->token!=token) return -1;
    p->actor=NULL;
    s=oso_std(actor);
    if (!s || p->root!=gp_stDynamicWorld || p->frame!=GAM_g_ulEngineTrameNumber ||
        p->id!=s->otObjectPersonalType || p->family!=s->otObjectFamilyType ||
        p->model!=s->otObjectModelType) return -1;
    if (!p->lease || p->lease!=oso_damage_lease(owner) ||
        p->shooter!=oso_player_actor((int)owner) || !oso_attack_allowed((int)owner)) return 0;
    if (p->beam && !oso_charge_finish(actor,p->beam,owner,p->prior_hp,s->ucHitPoints)) return 0;
    oso_scalar_source(p,owner,s->ucHitPoints);
    return 1;
}

#ifndef OSO_GRAPPLE_PHASE
#include "GAM/Objinit.h"
static int oso_grapple_phase(HIE_tdstSuperObject *so)
{
    struct tdstEngineObject_ *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *actions;
    int i;
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport<4 ||
        !(actions=(AI_tdstComport *)table->p_stComport)) return 0;
    /* Clark uses behavior 9 and Rhop's first arena reaches 19.
     * Grapple and ceiling callers still require their exact ordinals. */
    for (i=1;i<=19 && (unsigned)i<=table->ulNbComport;++i)
        if (ai->p_stCurrentComport==actions+i-1) return i;
    return 0;
}
#define OSO_GRAPPLE_PHASE(so) oso_grapple_phase(so)
#endif

/* The PC boss has a scripted 0/0 pool. Its attack states are independent
 * of damage scaling. A positive maximum with zero health is a defeat. */
int oso_jano_attack_phase(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s;
    int phase;
    if (oso_seat() || !so || strcmp(g_stEngineStructure.szLevelName,"Vulca_20") ||
        !(s=oso_std(so)) || s->otObjectPersonalType!=40 || s->otObjectFamilyType!=15 ||
        s->otObjectModelType!=18 || !oso_boss_identity(so) || oso_scene_active() ||
        oso_encounter_kind()==OSO_SCRIPTED_PART || !(s->ucMiscFlags&GAM_C_Active) ||
        (s->ucMiscFlags&GAM_C_DesactivateAtAll) || s->ucHitPoints>s->ucHitPointsMax ||
        (!s->ucHitPoints && s->ucHitPointsMax)) return 0;
    phase=OSO_GRAPPLE_PHASE(so);
    return phase==2 || phase==7 ? phase : 0;
}

/* Called only for the allowlisted boss on Plum_20, outside a scene. */
static int oso_plum_spider_ready(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    int phase;
    if (oso_seat() || oso_encounter_kind()!=OSO_FREE_PLAY ||
        s->otObjectFamilyType!=21 || s->otObjectModelType!=26 ||
        !(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !s->ucHitPoints || s->ucHitPoints>s->ucHitPointsMax) return 0;
    phase=OSO_GRAPPLE_PHASE(so);
    return phase>=1 && phase<=9;
}

static int oso_rhop_phase(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s;
    if (oso_seat() || !so || strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        !(s=oso_std(so)) || s->otObjectPersonalType!=19 || s->otObjectFamilyType!=16 ||
        s->otObjectModelType!=19 || !oso_boss_identity(so) ||
        !(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !s->ucHitPoints || s->ucHitPoints>s->ucHitPointsMax ||
        (s->ucHitPointsMax!=24 && s->ucHitPointsMax!=36 &&
         s->ucHitPointsMax!=48 && s->ucHitPointsMax!=60)) return 0;
    return OSO_GRAPPLE_PHASE(so);
}

int oso_clark_contact_phase(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s;
    return !oso_seat() && so && !strcmp(g_stEngineStructure.szLevelName,"Morb_20") &&
        (s=oso_std(so)) && s->otObjectPersonalType==15 && s->otObjectFamilyType==13 &&
        s->otObjectModelType==15 && oso_boss_identity(so) && oso_enemy_facing(so) &&
        OSO_GRAPPLE_PHASE(so)==5;
#else
    (void)actor;
    return 0;
#endif
}

/* PC projectile intelligence goes from flight (2) to grapple attach (4)
 * to swing (3). Only flight's linked hero DSG 99 is a grapple read.
 * The attach and swing programs also use literal hero references for
 * changing action, intelligence, reflex, writing DSGs and moving the hero.
 * Those references name engine objects, not their hierarchy wrappers. */
static int oso_projectile_owner(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s;
    const char *dir;
    char family[16], model[16];
    int owner;
    if (!so || oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !(s=oso_std(so)) || s->otObjectPersonalType<C_AlwaysObjectType ||
        s->otObjectFamilyType<0 || s->otObjectModelType<0) return 0;
    owner=oso_direct_owner(so,(unsigned long)(s->otObjectPersonalType-C_AlwaysObjectType));
    if (!owner || !(dir=getenv("OSO_DIR")) || !*dir) return 0;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (strcmp(family,"projectiles") || strcmp(model,"Alw_Projectile_")) return 0;
    return owner;
}

/* The Lum polls its collider less often than the projectile moves. Keep
 * the exact direct shot that touched this Lum until native release, even
 * if two players are swinging from different Lums at the same time. */
typedef struct {
    HIE_tdstSuperObject *anchor,*shot,*hero;
    unsigned long index;
    uint64_t serial,lease;
    long personal;
    int swung,consumed,held;
} OsoGrappleContact;
static OsoGrappleContact oso_grapples[4];
extern int oso_reflex(void *,unsigned);

static int oso_grapple_owner(HIE_tdstSuperObject *so,int gate)
{
    int owner=oso_projectile_owner(so),phase;
    if (!owner) return 0;
    phase=OSO_GRAPPLE_PHASE(so);
    if (phase!=3 && phase!=4 && !(gate && phase==2)) return 0;
    if (!oso_attack_allowed(owner)) return -1;
    if (gate && (oso_scene_active() || oso_encounter_kind()==OSO_SCRIPTED_PART)) return -1;
    if (phase==3 && owner>1) {
        OsoGrappleContact *c=&oso_grapples[owner-1];
        if (c->shot==so && c->serial && c->serial==oso_direct_serial(so,c->index))
            c->swung=1;
    }
    return owner;
}

static int oso_grapple_lum(HIE_tdstSuperObject *anchor)
{
    char family[16],model[16];
    return oso_fixed_combat_identity(anchor,family,model) &&
        !strcmp(family,"Lums") && !strcmp(model,"BNT_grappinable");
}

static int oso_grapple_contact(HIE_tdstSuperObject *shot,HIE_tdstSuperObject *anchor)
{
    int owner;
    unsigned long index;
    if (!shot || !oso_grapple_lum(anchor)) return 0;
    owner=oso_grapple_owner(shot,1);
    if (owner<=0 || OSO_GRAPPLE_PHASE(shot)!=2) return 0;
    index=(unsigned long)(oso_std(shot)->otObjectPersonalType-C_AlwaysObjectType);
    oso_grapples[owner-1]=(OsoGrappleContact){anchor,shot,oso_player_actor(owner),index,
        oso_direct_serial(shot,index),oso_damage_lease(owner),oso_std(anchor)->otObjectPersonalType,0,0,0};
    return owner;
}

static int oso_grapple_seat(const OsoGrappleContact *c,int seat)
{
    return c->serial && c->lease && c->lease==oso_damage_lease(seat) &&
        c->hero==oso_player_actor(seat) && oso_attack_allowed(seat);
}

#endif

/* Launch behavior 1 checks the shooter's current activity (9), computes
 * damage from the charge timer (19) and clears that same timer. The two
 * CountGeneratedObjects calls use the native shooter's count (id 0). */
void *oso_launch_reference(void *actor,void *query,int id)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *shot=actor;
    int owner;
    if (!query || query!=g_stEngineStructure.g_hMainActor ||
        (id!=0 && id!=9 && id!=19)) return query;
    owner=oso_projectile_owner(shot);
    if (owner>1 && oso_attack_allowed(owner) && OSO_GRAPPLE_PHASE(shot)==1 &&
        oso_launch_tick((unsigned long)(oso_std(shot)->otObjectPersonalType-C_AlwaysObjectType)) &&
        !oso_scene_active() && oso_encounter_kind()!=OSO_SCRIPTED_PART)
        return oso_player_actor(owner);
#endif
    return query;
}

/* Reflex 1 tests hero.DSG[59] for the actual tether. Reflex 2 watches
 * hero.DSG[9] until the swing ends. A retired or reused shot must make
 * these tests false, never borrow another player's current action. */
static void *oso_grapple_resolve(void *actor,void *query,int id,int observe)
{
#ifdef RAYMAN2_REGRESS
    int i,known=0,owner=0;
    if (!actor || !query || query!=g_stEngineStructure.g_hMainActor ||
        (id!=59 && id!=9) || oso_seat()) return query;
    for (i=0;i<4;++i) {
        OsoGrappleContact *c=&oso_grapples[i];
        if (actor!=c->anchor) continue;
        if (!known && !oso_reflex(actor,id==59 ? 1 : 2)) return query;
        known=1;
        if (c->serial && c->serial==oso_direct_serial(c->shot,c->index) &&
            oso_grapple_owner(c->shot,0)==i+1) {
            if (owner && id==59) return NULL; /* ambiguous single collider */
            if (owner) observe=0;
            owner=i+1;
        }
    }
    /* A second swinger's hit stays queued in R2. Only a native d9
     * read of that guest alone can confirm the handoff, never the
     * visibility probe or an ambiguous pair of live tethers. */
    if (observe && id==9 && owner>1) {
        OsoGrappleContact *c=&oso_grapples[owner-1];
        if (c->swung && oso_grapple_seat(c,owner) && oso_grapple_lum(actor) &&
            c->personal==oso_std((HIE_tdstSuperObject *)actor)->otObjectPersonalType)
            c->held=1;
    }
    if (known) return owner ? oso_player_actor(owner) : NULL;
#endif
    return query;
}

void *oso_grapple_anchor(void *actor,void *query,int id)
{
    return oso_grapple_resolve(actor,query,id,1);
}

/* Null means a known stale or unavailable player's gate, which is false.
 * Never substitute the shared unlock bit for the shooter's native DSG. */
void *oso_grapple_gate(void *actor,void *query)
{
#ifdef RAYMAN2_REGRESS
    if (query && query==g_stEngineStructure.g_hMainActor) {
        int owner=oso_grapple_owner(actor,1);
        if (owner<0) return NULL;
#ifdef OSO_GRAPPLE_PROGRESS_H
        /* A restored locked World vetoes a stale temporary hero gate. An
         * unlocked or unknown World still requires that hero's own DSG. */
        if (owner>0 && oso_grapple_world()==0) return NULL;
#endif
        if (owner>1) return oso_player_actor(owner);
    }
#endif
    return query;
}

void *oso_grapple_link(void *actor,void *object)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *hero=g_stEngineStructure.g_hMainActor;
    if (object && hero && object==HIE_fn_hGetSuperObjectObject(hero)) {
        int owner=oso_grapple_owner(actor,0);
        if (owner>1) {
            hero=(HIE_tdstSuperObject *)oso_player_actor(owner);
            return HIE_fn_hGetSuperObjectObject(hero);
        }
    }
#endif
    return object;
}

/* The launch script uses linked PersoRefs. Resolve sight, local/global
 * transforms, collision origin and inherited velocity on the first AI
 * frame only. Preserve target variables and subsequent steering. */
void *oso_projectile_direction(void *actor, void *query, int read)
{
#ifdef RAYMAN2_REGRESS
    static FILE *out;
    static int checked;
    MS_tdxHandleToStandardGame s;
    char family[16], model[16];
    int seat=0, owner=0, target;
    void *result=query;
    if (!actor || !query || oso_seat() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return query;
#ifdef OSO_TARGETING_H
    /* Operator.c read 5 is a linked Position. The incoming bomb uses it
     * for the same hero as its angle and three MainActor collider writes. */
    if (read==5 && oso_enemy.rhop_bomb && actor==oso_enemy.actor)
        return oso_aim_at(actor,query);
#endif
    if (!checked) {
        const char *path=getenv("OSO_AIM_LOG");
        if (path && *path) out=fopen(path,"ab");
        checked=1;
    }
    if (read<0 && !out) return query;
    s=oso_std((HIE_tdstSuperObject *)actor);
    if (!s) return query;
    if (s->otObjectPersonalType>=C_AlwaysObjectType &&
        (s->ulCustomBits&GAM_C_CustBitProjectile) &&
        s->otObjectFamilyType>=0 && s->otObjectModelType>=0) {
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        if (strcmp(family,"projectiles") || strcmp(model,"Alw_Projectile_")) return query;
        owner=oso_direct_shooter(actor,(unsigned long)(s->otObjectPersonalType-C_AlwaysObjectType),
                                 query==g_stEngineStructure.g_hMainActor ? read : 0);
        if (read>=2 && read<=6 && owner>1 && query==g_stEngineStructure.g_hMainActor && oso_attack_allowed(owner) &&
            !oso_scene_active() && oso_encounter_kind()!=OSO_SCRIPTED_PART) {
            const char *dir=getenv("OSO_DIR");
            if (dir && *dir) result=oso_player_actor(owner);
        }
    } else {
        /* Diagnostic only. Confirm whether the read came from a firing
         * hero instead of the projectile's own script. */
        if (!out) return query;
        for (seat=1;seat<=4;++seat) if (actor==oso_player_actor(seat)) break;
        if (seat>4) return query;
    }
    if (out) {
        for (target=1;target<=4;++target) if (query==oso_player_actor(target)) break;
        fprintf(out,"AIM %s %lu %ld %d %d %d %d %d %d\n",
            g_stEngineStructure.szLevelName,(unsigned long)GAM_g_ulEngineTrameNumber,
            (long)s->otObjectPersonalType+1,seat,read,owner,result!=query,
            target>4 ? 0 : target,query==g_stEngineStructure.g_hMainActor);
        fflush(out);
    }
    return result;
#else
    (void)actor; (void)read;
    return query;
#endif
}

/* Local guest HP can be uninitialized. Only the authoritative death mask
 * and current seat assignment are used for that side of the connection. */
int oso_generator_eligible(unsigned seat)
{
#ifdef RAYMAN2_REGRESS
    const char *path;
    if (!seat || seat>4) return 0;
    if (oso_seat()) return oso_player_actor((int)seat) && !((unsigned)oso_dead() & (1u<<(seat-1)));
    path=getenv("OSO_DIR");
    if (path && *path && g_stEngineStructure.eEngineMode==E_EM_ModePlaying)
        return oso_attack_allowed((int)seat);
#else
    (void)seat;
#endif
    return 1;
}

#include "oso_impact.h"
#include "oso_razor_rebound.h"

/* The engine has already marked this fixed object as permanently gone.
 * Cancel pending contacts and setters without mutating HP or awarding a
 * defeat. Some scripted exits, including Helic_30, can retain positive HP. */
void oso_combat_retired(void *actor)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s;
    if (so && (s=oso_std(so)) && (s->ucMiscFlags&GAM_C_DesactivateAtAll) &&
        !(s->ucMiscFlags&GAM_C_Always) && s->otObjectPersonalType>=0 &&
        s->otObjectPersonalType<C_AlwaysObjectType && !oso_is_player_actor(so))
        oso_impact_defeated(so);
#else
    (void)actor;
#endif
}

/* A reserved return can restore the same lease before the Lum's next
 * poll. A death can leave the original actor bound throughout. Neither
 * restores the tether. Require R1 consumption or a confirmed R2 hold
 * and retirement of that exact contact. */
#ifdef RAYMAN2_REGRESS
static int oso_interrupted_swing(const OsoGrappleContact *c,int seat)
{
    unsigned bit=1u<<(seat-1);
    if (!oso_player_actor(seat))
        return oso_recent_grapple_departure(c->index,c->serial) ||
               oso_recent_grapple_release(c->index,c->serial);
    if ((!c->consumed && !c->held) || !c->lease || c->lease!=oso_damage_lease(seat) ||
        !(oso_combat_roster() & bit)) return 0;
    if (oso_recent_grapple_departure(c->index,c->serial)) return 1;
    return c->hero==oso_player_actor(seat) &&
        (((unsigned)oso_dead_mask() | oso_new_deaths) & bit) &&
        (oso_recent_grapple_expiry(c->index,c->serial) ||
         oso_recent_grapple_release(c->index,c->serial));
}
#endif

/* Only the remote shooter's stationary Lum needs to keep thinking when
 * it falls outside P1's view. Reflex 2 may need one final six-tick poll
 * to observe a released swing. Never lend it a retired projectile. */
int oso_grapple_due(void *actor)
{
#ifdef RAYMAN2_REGRESS
    int i;
    if (!actor) return 0;
    for (i=1;i<4;++i) {
        OsoGrappleContact *c=&oso_grapples[i];
        MS_tdxHandleToStandardGame s;
        int holding;
        if (actor!=c->anchor) continue;
        if (oso_seat() || !oso_impact_online() || oso_encounter_kind()==OSO_SCRIPTED_PART ||
            !oso_grapple_lum(actor)) return 0;
        s=oso_std((HIE_tdstSuperObject *)actor);
        if (!(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll)) return 0;
        if (s->otObjectPersonalType!=c->personal) continue;
        holding=oso_reflex(actor,2);
        /* An interrupted swinger leaves no live tether for reflex 2.
         * Let the Lum observe a null action once its native poll runs.
         * Never wake reflex 1, use a replacement, or disturb another
         * player's authenticated tether on this same Lum. */
        if (holding && c->swung && oso_interrupted_swing(c,i+1) &&
            g_stEngineStructure.g_hMainActor &&
            !oso_grapple_resolve(actor,g_stEngineStructure.g_hMainActor,9,0)) {
            for (int seat=1;seat<=4;++seat)
                if (seat!=i+1 && oso_live_shooter(seat)) return 1;
        }
        if (!oso_grapple_seat(c,i+1) || !oso_live_shooter(i+1)) continue;
        if (!holding && !oso_reflex(actor,1)) return 0;
        if (c->serial==oso_direct_serial(c->shot,c->index) &&
            oso_grapple_owner(c->shot,0)==i+1) return 1;
        if (holding && c->swung && oso_recent_grapple_release(c->index,c->serial)) return 1;
    }
#else
    (void)actor;
#endif
    return 0;
}

/* AI destruction is distinct from HP reaching zero. Keep script-driven
 * despawns on the host without turning them into extra kills or payouts.
 * op 0 = remove actor, 1 = max HP write, 2 = current HP restore,
 * op 3 = set the saved HP used by subsequent resets. */
int oso_combat_script(void *source, void *target, int op, unsigned value)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *victim = target;
    MS_tdxHandleToStandardGame s;
    char family[16];
    const char *dir = getenv("OSO_DIR");
    unsigned cause;
    int player, owner;
    if (!victim || (!oso_seat() && (!dir || !*dir)) ||
        g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        !*g_stEngineStructure.szLevelName || !_stricmp(g_stEngineStructure.szLevelName, "Menu"))
        return 1;
    s = oso_std(victim);
    if (!s) return 1;
    player = oso_is_player_actor(victim);
    if (!op && oso_seat() && oso_cs_kill_guard(victim)) return 0;
    if (!player && !oso_combat_enemy(victim, family)) return 1;
    if (oso_seat()) {
        /* Only the host can change a replicated hero's maximum. A client
         * without a paired MAXHP/EXTRA record still needs native init. */
        /* An active 0/3 row is still I8. Only WORLD may retire these guards,
         * including when the proxy timed out before the next packet. */
        if (op == 0) return !player && !oso_guard_standard(s) &&
            !s->ucHitPoints && oso_confirmed_enemy_death(victim);
        if (op == 1) {
            if (player) {
                int slot, maximum;
                for (slot=1;slot<=4;++slot)
                    if (victim==oso_player_actor(slot) && oso_health(slot,&maximum)>=0)
                        return 0;
            }
            if (!player && !s->ucHitPointsMax) {
                char model[16];
                oso_type_label(model,s->otObjectModelType,1);
                /* A guest can run the encounter opener before the host.
                 * Let WORLD initialize verified script pools, including 0/0. */
                if (oso_script_max(g_stEngineStructure.szLevelName,
                                   s->otObjectPersonalType,family,model)) return 0;
            }
            return !s->ucHitPointsMax || (player && value >= s->ucHitPointsMax);
        }
        return 0;
    }
    owner = oso_combat_source(source, &cause);
    if (owner < 0 || (!player && !oso_attack_allowed(owner))) return 0;
    if (owner && !player && (s->ucMiscFlags&GAM_C_DesactivateAtAll)) return 0;
    if (op == 3 && !player && cause == OSO_CAUSE_GENERATOR) return 0;
    if (op == 2 || (op == 1 && value >= s->ucHitPointsMax)) {
        if (cause == OSO_CAUSE_GENERATOR && !player) return 0;
        if (op == 1 && !player) oso_scale_native_max(victim,value);
        return 1;
    }
    return !(owner && player && source != target);
#else
    (void)source; (void)target; (void)op; (void)value;
    return 1;
#endif
}

#ifdef RAYMAN2_REGRESS
/* A synchronous native setter can report the actual change to a hero.
 * Keep this separate from kill credit and collider notifications. */
typedef struct {
    int token,slot;
    unsigned before;
    unsigned long frame;
    long id;
    char family[16],model[16];
} OsoHurt;
static OsoHurt oso_hurt[4];
static unsigned oso_hurt_sequence;
static FILE *oso_hurt_out;

static int oso_hurt_begin(HIE_tdstSuperObject *actor,HIE_tdstSuperObject *target,unsigned before)
{
    static int checked;
    int slot;
    if (!checked) {
        const char *path=getenv("OSO_HURT_LOG");
        if (path && *path) oso_hurt_out=fopen(path,"ab");
        checked=1;
    }
    if (!oso_hurt_out || !before) return 0;
    for (slot=1;slot<=4;++slot) if (target==oso_player_actor(slot)) {
        MS_tdxHandleToStandardGame s=actor ? oso_std(actor) : NULL;
        OsoHurt *p=&oso_hurt[slot-1];
        p->token=256+(int)((++oso_hurt_sequence & 0x0fffffffu)*4u)+slot-1;
        p->slot=slot;
        p->before=before;
        p->frame=GAM_g_ulEngineTrameNumber;
        p->id=0;
        strcpy(p->family,"_");
        strcpy(p->model,"_");
        if (s && s->otObjectFamilyType>=0 && s->otObjectModelType>=0) {
            if (s->otObjectPersonalType>=0) p->id=(long)s->otObjectPersonalType+1;
            oso_type_label(p->family,s->otObjectFamilyType,0);
            oso_type_label(p->model,s->otObjectModelType,1);
        }
        return p->token;
    }
    return 0;
}

static void oso_hurt_end(HIE_tdstSuperObject *actor,int token)
{
    OsoHurt *p=&oso_hurt[token&3];
    MS_tdxHandleToStandardGame s=oso_std(actor);
    if (!oso_hurt_out || p->token!=token) return;
    p->token=0;
    if (!s || p->frame!=GAM_g_ulEngineTrameNumber || actor!=oso_player_actor(p->slot) ||
        s->ucHitPoints>=p->before) return;
    fprintf(oso_hurt_out,"HURT %s %lu %d %u %u %ld %s %s\n",
            g_stEngineStructure.szLevelName,p->frame,p->slot,p->before,
            (unsigned)s->ucHitPoints,p->id,p->family,p->model);
    fflush(oso_hurt_out);
}
#endif

/* Called only from the native AI interpreter after argument evaluation.
 * A negative result vetoes the write. A positive token carries the verified
 * cause and seat through exactly one synchronous native HP operation. */
int oso_combat_begin_at(void *source, void *target, int subtract, unsigned value, void *next)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *victim = target;
    MS_tdxHandleToStandardGame s;
    const char *dir = getenv("OSO_DIR");
    char family[16];
    int player, owner;
    unsigned cause;
    if ((!oso_seat() && (!dir || !*dir)) || !victim ||
        g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        !*g_stEngineStructure.szLevelName || !_stricmp(g_stEngineStructure.szLevelName, "Menu"))
        return 0;
    s = oso_std(victim);
    if (!s) return 0;
    player = oso_is_player_actor(victim);
    if (!player && !oso_combat_enemy(victim, family)) return 0;
    if (oso_seat()) return -1;
    owner = oso_combat_source(source, &cause);
    if (owner < 0 || (!player && !oso_attack_allowed(owner))) return -1;
    if (owner && !player && (s->ucMiscFlags&GAM_C_DesactivateAtAll)) return -1;
    if (subtract || value < s->ucHitPoints) {
        if (owner && player && source != target) return -1;
    } else {
        /* A delayed player effect must never resurrect its dead victim
         * and turn another replay of the impact into a second defeat. */
        if (!player && !s->ucHitPoints && value && cause==OSO_CAUSE_GENERATOR) return -1;
        cause = OSO_CAUSE_UNKNOWN;
        owner = 0;
    }
    /* A 10/0 intro field such as Rhop is not a combat life. */
    if (player) return subtract || value<s->ucHitPoints ?
        oso_hurt_begin(source,victim,s->ucHitPoints) : 0;
    if (!s->ucHitPointsMax) return 0;
    oso_combat_sample(victim, family, OSO_CAUSE_UNKNOWN, 0);
    /* Behavior 6 sets current HP to 18 then maximum to 24. A scaled
     * first arena may still have 54/60 at this point. Sampling the
     * intermediate 18/60 as a damaging hit would inflate the log. */
    if (!owner && source==target && !subtract && value==18 && oso_rhop_phase(victim)==6)
        return OSO_RHOP_PHASE_RESET;
    if (!owner && source==target && subtract && value==13 && s->ucHitPoints &&
        (owner=oso_drop_damage(victim))>0)
        cause=OSO_CAUSE_GENERATOR;
    if (!owner && victim==oso_rebound_shell.shell) {
        int token=oso_rebound_begin(source,victim,subtract,value,s->ucHitPoints);
        if (token) {
            oso_razor_sub(source,victim,subtract,value,(int)oso_rebound_pending.proof.owner);
            return token;
        }
    }
    if (!owner && source==target && subtract && s->ucHitPoints &&
        (owner=oso_rhop_damage(victim,value))>0)
        cause=OSO_CAUSE_GENERATOR;
    if (!owner && source==target && subtract && value==1 && oso_rhop_phase(victim)==15) {
        uint64_t serial=0;
        unsigned pilot=oso_charge_damage(victim,next,&serial);
        if (serial && pilot && pilot<=4 && oso_live_shooter((int)pilot)) {
            int token=oso_damage_token(victim,OSO_CAUSE_GENERATOR,pilot);
            if (token>=OSO_DAMAGE_BASE) {
                oso_proofs[((unsigned)token>>5)%OSO_DAMAGE_SLOTS].beam=serial;
                oso_razor_sub(source,victim,subtract,value,(int)pilot);
                return token;
            }
        }
    }
    oso_razor_sub(source,victim,subtract,value,owner);
    return oso_damage_token(victim,cause,(unsigned)owner);
#else
    (void)source; (void)target; (void)subtract; (void)value; (void)next;
    return 0;
#endif
}

int oso_combat_begin(void *source, void *target, int subtract, unsigned value)
{
    return oso_combat_begin_at(source,target,subtract,value,NULL);
}

/* Save data retains HP but cannot reconstruct the native vehicle and
 * behavior cursors. This belongs to the loaded World, independent of
 * shooter, deaths or team membership, until actual teardown or exit. */
int oso_rhop_second_arena(void)
{
#ifdef RAYMAN2_REGRESS
    if (!oso_rhop_arena_root) return 0;
    if (gp_stDynamicWorld!=oso_rhop_arena_root ||
        GAM_g_ulEngineTrameNumber<oso_rhop_arena_frame ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) {
        oso_rhop_arena_root=NULL;
        return 0;
    }
    return !oso_seat();
#else
    return 0;
#endif
}

void oso_combat_end(void *target, int token)
{
#ifdef RAYMAN2_REGRESS
    char family[16];
    if (token>=256 && token<OSO_DAMAGE_BASE) { oso_hurt_end(target,token); return; }
    if (token > 0 && oso_combat_enemy(target, family)) {
        unsigned code = (unsigned)(token - 1) & 31u;
        if (token==OSO_RHOP_PHASE_RESET) {
            if (oso_rhop_phase(target)==6 && oso_std((HIE_tdstSuperObject *)target)->ucHitPoints==18) {
                oso_rhop_arena_root=gp_stDynamicWorld;
                oso_rhop_arena_frame=GAM_g_ulEngineTrameNumber;
                oso_combat_sample(target,family,OSO_REBASE,0);
            }
            return;
        }
        if (token!=1) {
            int verified=oso_verified_damage(target,token,code%8u);
            if (verified<0) return;
            if (!verified || !oso_rebound_end(target,token,code%8u)) code=0;
        }
        oso_combat_sample(target, family, code / 8u, code % 8u);
    }
#else
    (void)target; (void)token;
#endif
}

void oso_combat_reset(void)
{
#ifdef RAYMAN2_REGRESS
    memset(oso_combat_entries, 0, sizeof oso_combat_entries);
    oso_rhop_arena_root=NULL;
    oso_rebound_reset();
    oso_rhop_arena_frame=0;
    memset(oso_positions, 0, sizeof oso_positions);
    memset(oso_impacts, 0, sizeof oso_impacts);
    memset(oso_falls, 0, sizeof oso_falls);
    oso_drop=(OsoImpact){0};
    oso_drop_read=0;
    memset(oso_grapples, 0, sizeof oso_grapples);
    memset(oso_grapple_reports, 0, sizeof oso_grapple_reports);
    memset(oso_proofs, 0, sizeof oso_proofs);
    memset(&oso_switch_hit, 0, sizeof oso_switch_hit);
    memset(&oso_operand, 0, sizeof oso_operand);
    memset(oso_hurt, 0, sizeof oso_hurt);
    oso_combat_root = NULL;
#endif
}

#if defined(RAYMAN2_REGRESS) && defined(OSO_TARGETING_H)
/* Alw_Bombe_rhop I3 tests linked Ray.Position before polling for a shot.
 * A dead/vacant #1 must not absorb a bomb meant for a surviving guest.
 * The return arm uses DSG 9 (the shell), never a hero reference. */
static int oso_rhop_bomb_react(HIE_tdstSuperObject *so)
{
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor,*chosen=NULL;
    MS_tdxHandleToStandardGame s;
    OsoEnemyScope previous;
    OsoRebound *bomb;
    double best=0;
    int seat;
    if (!oso_rebound_root || !ray || !so || !so->hGlobalMatrix ||
        !(s=oso_std(so)) || s->otObjectFamilyType!=13 || s->otObjectModelType!=15 ||
        !oso_rebound_ready() || oso_attack_allowed(1) || !(s=oso_std(ray)) || s->otObjectPersonalType ||
        s->otObjectFamilyType || s->otObjectModelType || HIE_fn_SO_bIsSuperimposed(so) ||
        !(bomb=oso_rebound_bomb(so))) return 0;
    switch (oso_rhop_phase(bomb->shell)) {
    case 2: case 3: case 4: case 13: case 14: case 16: case 17: case 18: case 19: break;
    default: return 0;
    }
    for (seat=2;seat<=4;++seat) {
        HIE_tdstSuperObject *hero=oso_player_actor(seat);
        double d;
        if (!hero || !oso_damage_lease(seat)) continue;
        d=oso_enemy_dist(so,hero,1u<<(seat-1),0,0);
        if (d>=0 && (!chosen || d<best)) { chosen=hero; best=d; }
    }
    if (!chosen) return 0;
    previous=oso_enemy;
    oso_enemy=(OsoEnemyScope){0};
    oso_enemy.actor=so;
    oso_enemy.target=chosen;
    oso_enemy.rhop_bomb=1;
    oso_react_enemy(so);
    oso_enemy=previous;
    return 1;
}
#endif

#ifdef OSO_CONTACT_GUEST
/* GameEng.c includes the director's fixed actor and DSG readers below. */
static HIE_tdstSuperObject *oso_ly_find(long,long,long,const char *);
static AI_tdstMind *oso_ly_mind(HIE_tdstSuperObject *,unsigned,unsigned,unsigned,unsigned,unsigned);
static int oso_ly_value(AI_tdstMind *,unsigned,unsigned,unsigned,int);
static const char *oso_poloc_field(AI_tdstMind *,unsigned,unsigned,size_t);
extern int oso_learn_intro_released(unsigned long);

/* PC Learn_10 #49 is a non-platform OLD_THX. Its first I1r4 can start
 * the tube before view placement. Mirror only the host's confirmed
 * retirement on an untouched local I1. Key 1091 alone also occurs on
 * repeat play; an active intro or a running local tail stays native. */
static int oso_learn_retired_intro(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    AI_tdstMind *m;
    const char *waypoint;
    const uint32_t none=0;
    static OsoEntity rows[OSO_ENTITY_CAP];
    long hp[2],count,partial;
    unsigned long tick,stamp;
    if (!st || st->otObjectPersonalType!=48 || st->ucPlatFormType || !oso_seat() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        st->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerIsDead ||
        g_stEngineStructure.xDemoMode || g_stEngineStructure.g_hNextMainActor ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        !(tick=oso_snapshot_tick()) || !oso_learn_intro_released(tick)) return 0;
    if (so!=oso_ly_find(49,20,29,"SUN_THX_Intro_Learn10") ||
        so->hFirstElementDyn || so->hLastElementDyn || so->lNumberOfElementsDyn ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=st || !obj->h_3dData ||
        obj->h_Dynam || obj->h_CollSet || obj->h_Cineinfo ||
        !(m=oso_ly_mind(so,9,120,4147,1,1)) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1091) ||
        !(waypoint=oso_poloc_field(m,1,eDsgVarType_WayPoint,sizeof none)) ||
        waypoint!=m->p_stDsgMem->p_cDsgMemBuffer+88 || memcmp(waypoint,&none,sizeof none) ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&count,&partial) ||
        partial || stamp!=tick) return 0;
    for (long i=0;i<count;i++) {
        const OsoEntity *e=rows+i;
        if (e->id!=49) continue;
        /* 43: DesactivateAtAll | Activable | AllSecondPassDone | UselessCulling. */
        if (e->flags!=43 || strcmp(e->family,"Gen_Cinematique") || strcmp(e->model,"OLD_THX") ||
            e->hp || e->maximum || e->interaction || e->cast_pose || e->pose_site) return 0;
        fn_vKillEngineObjectNotAlways(obj);
        return 1;
    }
    return 0;
}
#endif

static void oso_combat_react(HIE_tdstSuperObject *so)
{
#ifdef OSO_CONTACT_GUEST
    if (oso_learn_retired_intro(so)) return;
#endif
#ifdef OSO_SHELL_PROXY_H
    if (oso_shell_proxy_guard(so) || oso_ski_view_guard(so) || oso_mine_view_guard(so) ||
        oso_razor_view_guard(so) || oso_razor_recovery_staged(so) ||
        oso_shell_staged(so) || oso_ski_staged(so) || oso_mine_staged(so)) return;
#endif
#ifdef RAYMAN2_REGRESS
    const char *dir, *level = g_stEngineStructure.szLevelName;
    char family[16];
    MS_tdxHandleToStandardGame s;
    /* GameEng calls us after animation and before particles and sector updates.
     * Only skip the duplicate decision when the host just drove this enemy. */
    if (oso_seat() && g_stEngineStructure.eEngineMode == E_EM_ModePlaying &&
        oso_enemy_driven(so)) return;
#ifdef OSO_BAST_GUNNER
    if (oso_gunner_flight(so)) return;
#endif
    /* A lost owner cannot lend the active grapple to P1 or a replacement.
     * Use the same removal path as the projectile's own KillPerso(Me). */
    if (oso_grapple_owner(so,0)<0) {
        fn_vKillEngineObjectOrAlwaysByPointer(HIE_fn_hGetSuperObjectObject(so));
        return;
    }
#ifdef OSO_TARGETING_H
    if (oso_rhop_bomb_react(so)) return;
#endif
    if (!oso_seat() && g_stEngineStructure.g_hMainActor &&
        g_stEngineStructure.eEngineMode == E_EM_ModePlaying &&
        *level && _stricmp(level, "Menu") && (dir = getenv("OSO_DIR")) && *dir &&
        oso_enemy_family(so, family) && (s = oso_std(so)) &&
        s->otObjectPersonalType >= 0 && s->otObjectPersonalType < C_AlwaysObjectType &&
        !(s->ucMiscFlags & GAM_C_Always)) {
        /* Observe both damage since last turn and damage during this one.
         * A selected AI target is not evidence that the hero attacked. */
        oso_combat_sample(so, family, OSO_CAUSE_UNKNOWN, 0);
        oso_react_enemy(so);
        if (oso_std(so) == s)
            oso_combat_sample(so, family, OSO_CAUSE_UNKNOWN, 0);
        return;
    }
#endif
    oso_react_enemy(so);
}
#endif
