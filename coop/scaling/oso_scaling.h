#ifndef OSO_SCALING_H
#define OSO_SCALING_H
#include "oso_scale_types.h"
#include "oso_scale_policy.h"
extern unsigned oso_party_size(void);
extern unsigned oso_combat_roster(void);

typedef struct {
    long family, model, id;
    MS_tdxHandleToStandardGame actor;
    OsoScaleState stats;
    unsigned char native_ceiling, previous_ceiling, party;
    unsigned long replica_epoch;
} OsoScaleEntry;

/* Only stable level actors. A full table fails closed. */
static OsoScaleEntry oso_scales[1024];
static void oso_scale_level(void)
{
    static char name[sizeof g_stEngineStructure.szLevelName];
    static HIE_tdstSuperObject *root;
    static unsigned long last;
    const char *level=g_stEngineStructure.szLevelName;
    if (root!=gp_stDynamicWorld || strncmp(level,name,sizeof name) ||
        GAM_g_ulEngineTrameNumber<last) {
        memset(oso_scales,0,sizeof oso_scales);
        root=gp_stDynamicWorld;
        memcpy(name,level,sizeof name);
    }
    last=GAM_g_ulEngineTrameNumber;
}
static OsoScaleEntry *oso_scale_record(MS_tdxHandleToStandardGame s)
{
    unsigned i;
    for (i=0;i<1024;++i) {
        OsoScaleEntry *e=&oso_scales[(s->otObjectPersonalType+i)&1023];
        if (e->actor && e->id!=s->otObjectPersonalType) continue;
        if (e->actor!=s || e->family!=s->otObjectFamilyType || e->model!=s->otObjectModelType) {
            memset(e,0,sizeof *e);
            e->id=s->otObjectPersonalType;
            e->family=s->otObjectFamilyType;
            e->model=s->otObjectModelType;
            e->actor=s;
            e->native_ceiling=e->previous_ceiling=s->ucHitPointsMaxMax;
        }
        if (s->ucHitPointsMaxMax!=e->previous_ceiling)
            e->native_ceiling=e->previous_ceiling=s->ucHitPointsMaxMax;
        return e;
    }
    return NULL;
}

/* Only a known scripted actor with a verified host pool can be awakened
 * outside its normal sector. Never infer a fight or resurrect a local death. */
int oso_boss_pool(long id,const char *family,const char *model,int hp,int maximum)
{
    const char *map=g_stEngineStructure.szLevelName;
    unsigned base;
    if (id<=0 || hp<=0 || oso_scale_type(map,id-1,family,model)!=2) return 0;
    base=oso_script_max(map,id-1,family,model);
    return base && oso_scale_valid_replica(base,0,hp,maximum);
}

int oso_boss_can_wake(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s=oso_std(so);
    OsoScaleEntry *e;
    if (!oso_seat() || !s || (s->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))) return 0;
    oso_scale_level();
    e=oso_scale_record(s);
    if (!s->ucHitPoints && s->ucHitPointsMax) {
        /* Helic_30 can initialize its 30 maximum before setting current
         * HP. Only the exact pre-fight state may wake on a live host pool. */
        char family[16],model[16];
        if (!e || e->stats.previous_max || s->ucHitPointsMax!=30 ||
            s->otObjectPersonalType!=13 || strcmp(g_stEngineStructure.szLevelName,"Helic_30")) return 0;
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        return oso_script_max("Helic_30",13,family,model)==30;
    }
    return e && (!e->stats.previous_max || (e->stats.previous_hp && s->ucHitPoints));
}

/* Paired WORLD evidence is scoped to the currently loaded guest map.
 * The native frame counter need not match the host's network tick. */
int oso_enemy_frame(unsigned long tick)
{
    static unsigned long accepted_epoch,accepted_tick;
    static void *accepted_root;
    unsigned long epoch=oso_snapshot_epoch();
    const char *map=oso_level();
    if (!oso_seat() || !tick || tick!=oso_snapshot_tick() || !epoch ||
        !map || !*map || _stricmp(map,g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    /* ACTIVE and lease changes can invalidate motion before a fresh WORLD
     * arrives. Re-rendering the old tick cannot certify a new guest life. */
    if (accepted_root==gp_stDynamicWorld && accepted_epoch!=epoch && tick==accepted_tick) return 0;
    accepted_epoch=epoch;
    accepted_tick=tick;
    accepted_root=gp_stDynamicWorld;
    return 1;
}

/* A late join can first see GLob_30's spider as 0/9, deactivated but
 * activable again on reset. An omitted or merely culled actor is not dead.
 * Only accept known script pools, never a placeholder 0/0 or a cinematic. */
int oso_dormant_enemy_pool(long id,const char *family,const char *model,
                           unsigned flags,int hp,int maximum)
{
    const char *map=g_stEngineStructure.szLevelName;
    unsigned base;
    if (id<=0 || (flags&(GAM_C_DesactivateAtAll|GAM_C_Active|GAM_C_Always))!=GAM_C_DesactivateAtAll ||
        !(oso_enemy_permissions(map,id-1,family,model)&OSO_POSE)) return 0;
    /* #118 can also despawn #27 directly. Its positive residue is not a
     * combat defeat and can never release the telescope relay. */
    if (oso_bast_guard(map,id-1,family,model))
        return (flags&7u)==3 && maximum==3 && (!hp || (id==27 && hp>0 && hp<=3));
    base=oso_script_max(map,id-1,family,model);
    if (!base || !oso_scale_valid_replica(base,0,hp,maximum)) return 0;
    /* Helic_30 I2/3/4 subtract 13 each. The third reaction enters I7
     * regardless of scaled HP. Accept the exact fixed-tier residue only
     * on an explicit host deactivation; this is not a kill or progress. */
    return !hp || (!strcmp(map,"Helic_30") && id==14 && hp==maximum-3*13);
}

/* During a disconnect #14 keeps the fraction at the last actual hit.
 * The display can change tier again during I7. Enumerate the four legal
 * maxima at each hit; intervening changes never feed rounded HP back in.
 * A possible residue alone is ambiguous: the caller also needs the host
 * removal and its same-frame CELLS bit. */
int oso_guardian_rebased_pool(int hp,int maximum)
{
    unsigned a,b,c;
    if (hp<=0 || !oso_scale_valid_replica(30,0,hp,maximum)) return 0;
    for (a=30;a<=75;a+=15) for (b=30;b<=75;b+=15) {
        unsigned second=((a-13)*b+a/2)/a-13;
        for (c=30;c<=75;c+=15) {
            unsigned before=(second*c+b/2)/b;
            if (before>13 && ((before-13)*(unsigned)maximum+c/2)/c==(unsigned)hp) return 1;
        }
    }
    return 0;
}

static OsoScaleEntry *oso_scale_match(HIE_tdstSuperObject *so,char family[16],char model[16])
{
    MS_tdxHandleToStandardGame s;
    if (!so || so==g_stEngineStructure.g_hMainActor ||
        so==oso_player_actor(1) || so==oso_player_actor(2) ||
        so==oso_player_actor(3) || so==oso_player_actor(4)) return NULL;
    s=oso_std(so);
    if (!s ||
        s->otObjectPersonalType<0 || s->otObjectPersonalType>=C_AlwaysObjectType ||
        s->otObjectFamilyType<0 || s->otObjectModelType<0 ||
        !(s->ucMiscFlags&GAM_C_Active) ||
        (s->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        (s->ulCustomBits&(GAM_C_CustBitProjectile|GAM_C_CustBitRayman|GAM_C_CustBitCollectable)) ||
        HIE_fn_SO_bIsSuperimposed(so)) return NULL;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (oso_bast_guard(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model)) {
        /* 15/0 before I1. Never feed either guard into host scaling. */
        if (!oso_seat() || s->otObjectFamilyType!=18 || s->otObjectModelType!=25 ||
            (s->ucHitPointsMax ? s->ucHitPointsMax!=3 || s->ucHitPoints>3 :
             s->ucHitPoints && s->ucHitPoints!=15)) return NULL;
        return oso_scale_record(s);
    }
    if (!oso_scale_type(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model)) return NULL;
    if ((!s->ucHitPointsMax || s->ucHitPoints>s->ucHitPointsMax) && (!oso_seat() ||
        !oso_script_max(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model))) return NULL;
    return oso_scale_record(s);
}

static void oso_scale_write(OsoScaleEntry *e,unsigned hp,unsigned maximum)
{
    MS_tdxHandleToStandardGame s=e->actor;
    unsigned ceiling=oso_scaled_ceiling(e->native_ceiling,maximum);
    if (ceiling!=s->ucHitPointsMaxMax)
        fn_vStandardGameSetHitPointsMaxMax(s,(unsigned char)ceiling);
    e->previous_ceiling=(unsigned char)ceiling;
    if (maximum!=s->ucHitPointsMax)
        fn_vStandardGameSetHitPointsMax(s,(unsigned char)maximum);
    if (hp!=s->ucHitPoints)
        fn_vStandardGameSetHitPoints(s,(unsigned char)hp);
}

/* GLob_10 sets 3/3 -> 6/6 in a script. With three players that first
 * tier is already 6/6. A confirmed script write establishes a new native
 * base even when the displayed byte is unchanged. */
void oso_scale_native_max(void *actor,unsigned value)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s=oso_std(so);
    OsoScaleEntry *e;
    char family[16],model[16];
    if (value!=6 || !s || s->otObjectPersonalType!=30 ||
        strcmp(g_stEngineStructure.szLevelName,"GLob_10") || oso_seat()) return;
    oso_scale_level();
    e=oso_scale_match(so,family,model);
    if (e && e->stats.base==3 && e->stats.previous_max==value &&
        oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model)==value)
        memset(&e->stats,0,sizeof e->stats);
}

/* Called by checkpoint restore after it resolves all fixed enemy identities.
 * Recreate the projection from the checkpoint's own HP fraction. Reusing the
 * rounded HP written for today's party as tomorrow's input can grant health. */
void oso_restore_enemy_fraction(void *standard_game,unsigned hp,unsigned maximum)
{
    MS_tdxHandleToStandardGame s=standard_game;
    OsoScaleEntry *e;
    unsigned projected;
    if (oso_seat() || !s || !hp || !maximum || hp>maximum || maximum>255 ||
        !s->ucHitPointsMax || s->otObjectPersonalType<0 ||
        s->otObjectPersonalType>=C_AlwaysObjectType) return;
    oso_scale_level();
    projected=(hp*s->ucHitPointsMax+maximum/2u)/maximum;
    if (!projected) projected=1;
    fn_vStandardGameSetHitPoints(s,(unsigned char)projected);
    /* Inactive actors can be restored before their first scale pass. */
    e=oso_scale_record(s);
    if (!e) return;
    if (!e->stats.base || s->ucHitPointsMax!=e->stats.previous_max)
        e->stats.base=s->ucHitPointsMax;
    e->stats.numerator=(unsigned char)hp;
    e->stats.denominator=(unsigned char)maximum;
    e->stats.previous_hp=(unsigned char)projected;
    e->stats.previous_max=s->ucHitPointsMax;
}

/* Caller has already matched wire ID, model and family on this map. The
 * client accepts only an allowed tier of the local actor's original maximum. */
int oso_apply_scaled_hp(void *actor,int hp,int maximum)
{
    char family[16],model[16];
    MS_tdxHandleToStandardGame s;
    OsoScaleEntry *e;
    if (!oso_seat()) return 0;
    oso_scale_level();
    e=oso_scale_match((HIE_tdstSuperObject *)actor,family,model);
    if (!e) return 0;
    s=e->actor;
    if (oso_bast_guard(g_stEngineStructure.szLevelName,e->id,family,model) &&
        (maximum!=3 || hp<0 || hp>3 || (s->ucHitPointsMax==3 && !s->ucHitPoints && hp))) return 0;
    if (!e->stats.base || s->ucHitPointsMax!=e->stats.previous_max) {
        unsigned base=s->ucHitPointsMax;
        if (!base) base=oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model);
        e->stats.base=(unsigned char)base;
    }
    /* Helic_30 can already have a local 0/30 while the host still
     * publishes 0/0. Correct this pre-fight interval only before any
     * real pool has been accepted. Never roll back live or dead HP. */
    if (!hp && !maximum && !s->ucHitPoints && !e->stats.previous_max &&
        e->stats.base && e->stats.base==oso_script_max(g_stEngineStructure.szLevelName,
                                                      e->id,family,model)) {
        oso_scale_write(e,0,0);
        return 1;
    }
    /* A confirmed death is final. A script-initialized enemy can start
     * locally at zero only on its very first validated host update. */
    if (!s->ucHitPoints && hp && (e->stats.previous_max ||
        e->stats.base!=oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model))) return 0;
    if (!oso_scale_valid_replica(e->stats.base,e->native_ceiling,hp,maximum)) {
        unsigned initialized=oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model);
        if (!initialized || !oso_scale_valid_replica(initialized,e->native_ceiling,hp,maximum)) return 0;
        e->stats.base=(unsigned char)initialized;
    }
    oso_scale_write(e,(unsigned)hp,(unsigned)maximum);
    e->stats.previous_hp=(unsigned char)hp;
    e->stats.previous_max=(unsigned char)maximum;
    e->replica_epoch=oso_snapshot_epoch();
    return 1;
}

/* A locally zero HP byte alone is ambiguous during script initialization.
 * Require a matching accepted host pool before a guest KillPerso can act.
 * WORLD tombstone handling is independent of this script permission. */
int oso_confirmed_enemy_death(void *actor)
{
    char family[16],model[16];
    OsoScaleEntry *e;
    if (!oso_seat()) return 0;
    oso_scale_level();
    e=oso_scale_match((HIE_tdstSuperObject *)actor,family,model);
    return e && e->replica_epoch && e->replica_epoch==oso_snapshot_epoch() &&
        e->stats.previous_max && !e->stats.previous_hp &&
        e->stats.previous_max==e->actor->ucHitPointsMax && !e->actor->ucHitPoints;
}

static void oso_scale_enemies(void)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so;
    const char *dir=getenv("OSO_DIR"), *level=g_stEngineStructure.szLevelName;
    unsigned n;
    static int checked;
    static FILE *audit;
    if (!dir || !*dir || oso_seat() || !gp_stDynamicWorld || !*level || !_stricmp(level,"Menu") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    /* The actor tick already read the supervisor's atomic presence record.
     * Avoid mixing these seats with an older party.txt during a join/leave.
     * Standalone probes without a configured lobby retain the legacy input. */
    n=getenv("OSO_PLAYERS") ? oso_scale_party(oso_combat_roster()) : oso_party_size();
    if (n<1 || n>4) return;
    if (!checked) {
        const char *path=getenv("OSO_SCALING_LOG");
        if (path && *path) audit=fopen(path,"ab");
        checked=1;
    }
    oso_scale_level();
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        char family[16],model[16];
        OsoScaleEntry *e=oso_scale_match(so,family,model);
        MS_tdxHandleToStandardGame s;
        unsigned hp,maximum;
        int changed;
        if (!e) continue;
        s=e->actor;
        hp=s->ucHitPoints;
        maximum=s->ucHitPointsMax;
        changed=oso_scale_step(&e->stats,n,hp,maximum,e->native_ceiling);
        if (changed) {
#ifdef OSO_COMBAT_H
            oso_combat_sample(so,family,OSO_CAUSE_UNKNOWN,0);
#endif
            oso_scale_write(e,e->stats.previous_hp,e->stats.previous_max);
#ifdef OSO_COMBAT_H
            /* A smaller party is not a damaging hit. */
            oso_combat_sample(so,family,OSO_REBASE,0);
#endif
        }
        if (audit && (changed || e->party!=n)) {
            fprintf(audit,"SCALE %s %lu %ld %s %s %u %u %u %u %u %u %u %u\n",level,
                    (unsigned long)GAM_g_ulEngineTrameNumber,e->id+1,family,model,n,
                    (unsigned)e->stats.base,hp,maximum,(unsigned)s->ucHitPoints,
                    (unsigned)s->ucHitPointsMax,(unsigned)e->native_ceiling,
                    (unsigned)s->ucHitPointsMaxMax);
            fflush(audit);
        }
        e->party=(unsigned char)n;
    }
#endif
}
#endif
