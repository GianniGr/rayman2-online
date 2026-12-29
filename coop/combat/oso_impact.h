#ifndef OSO_IMPACT_H
#define OSO_IMPACT_H
/* A collider message is a priority plus type/vector/real writes. The native
 * HitByCollider condition consumes its priority once. There is no guaranteed
 * HP delta, so a report never credits a kill or opens a boss encounter. */
#ifdef RAYMAN2_REGRESS
#ifndef OSO_CREDIT_LEDGER_H
#include "oso_credit_ledger.h"
#endif
typedef struct {
    void *actor, *collider, *root, *shooter;
    long id, family, model;
    unsigned priority, owner, cause, fields, consumed, rhop_type, rhop_phase;
    unsigned pending; /* missing fields when replacing a stale hit */
    double real[2]; /* PC CollSet has two real slots. */
    uint64_t lease;
    unsigned long frame,epoch,rhop_frame;
    char level[sizeof g_stEngineStructure.szLevelName];
    /* Morb_20 player-only overlap: owner stays zero until all writers
     * expire and a fresh report replaces the ambiguous native fields. */
    struct { void *shooter; uint64_t lease; } writers[4];
} OsoImpact;
static OsoImpact oso_impacts[256],oso_switch_hit;

/* A Rhop bomb is pooled, so it never reaches the fixed enemy ledger. */
static int oso_rebound_stale_write(HIE_tdstSuperObject *,HIE_tdstSuperObject *);
static int oso_rebound_stale_read(HIE_tdstSuperObject *,void *);

enum { OSO_MORB_REAL=1, OSO_MORB_TYPE=2 };
enum { OSO_AXEL_ICE=2 }; /* C66-only; not an index into oso_falls. */

/* Astro_00 #22 M6 (I4/I6) subtracts int(real[0]) after C66. The
 * priority and type alone must never re-arm a departed player's scalar. */
static int oso_ship_input(MS_tdxHandleToStandardGame s,unsigned priority)
{
    return priority==10 && !oso_seat() && s && s->otObjectPersonalType==21 &&
        s->otObjectFamilyType==16 && s->otObjectModelType==19 &&
        !(s->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) &&
        !strcmp(g_stEngineStructure.szLevelName,"Astro_00");
}

/* PC mask-1 shot: Clark #16, timed inputs #25-27 and rescue cage #37.
 * The permanent entrance button #28 is a separate puzzle. */
static int oso_morb_input(MS_tdxHandleToStandardGame s,unsigned priority)
{
    if (priority!=10 || oso_seat() || !s || (s->ucMiscFlags&GAM_C_Always) ||
        strcmp(g_stEngineStructure.szLevelName,"Morb_20")) return 0;
    return (s->otObjectPersonalType==15 && s->otObjectFamilyType==13 && s->otObjectModelType==15) ||
           (s->otObjectPersonalType>=24 && s->otObjectPersonalType<=26 &&
            s->otObjectFamilyType==20 && s->otObjectModelType==22) ||
           (s->otObjectPersonalType==36 && s->otObjectFamilyType==25 && s->otObjectModelType==27);
}

/* Called only for a mixed generator report. The host expiry sweep also
 * supplies same-lease socket changes; never revive a departed writer. */
static int oso_morb_any(OsoImpact *p,unsigned expired_mask)
{
    int live=0;
    for (unsigned i=0;i<4;i++) {
        if (!p->writers[i].lease) continue;
        if ((expired_mask&(1u<<i)) || p->writers[i].lease!=oso_damage_lease(i+1) ||
            p->writers[i].shooter!=oso_player_actor((int)i+1) || !oso_generator_eligible(i+1))
            p->writers[i].lease=0;
        else live=1;
    }
    return live;
}

static struct { void *actor; OsoImpact report; unsigned depth,reads; int field; double amount; } oso_operand;

static OsoImpact *oso_impact_find(void *actor)
{
    size_t i;
    OsoImpact *empty = NULL;
    for (i=0; i<sizeof oso_impacts/sizeof *oso_impacts; ++i) {
        if (oso_impacts[i].actor==actor) return &oso_impacts[i];
        if (!empty && !oso_impacts[i].actor) empty=&oso_impacts[i];
    }
    return empty;
}

static int oso_impact_online(void)
{
    const char *path = getenv("OSO_DIR");
    const char *map = g_stEngineStructure.szLevelName;
    return (oso_seat() || (path && *path)) &&
           g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           *map && _stricmp(map,"Menu");
}

static int oso_report_current(const OsoImpact *p)
{
    return p->lease && p->lease==oso_damage_lease(p->owner) &&
        p->shooter==oso_player_actor((int)p->owner) &&
        (!oso_seat() || p->epoch==oso_snapshot_epoch()) && oso_generator_eligible(p->owner);
}

extern int oso_known_player_effect(void *,unsigned long);

/* A failed pool lookup alone does not establish a player projectile. */
static int oso_player_effect_source(HIE_tdstSuperObject *source)
{
    MS_tdxHandleToStandardGame s=source ? oso_std(source) : NULL;
    return s && s->otObjectPersonalType>=C_AlwaysObjectType &&
           oso_known_player_effect(source,s->otObjectPersonalType-C_AlwaysObjectType);
}

/* Do not let a verified player projectile queue a report that a teammate's
 * own script can later turn into self-damage. Preserve direct player actions
 * and native environment messages. A later hurt is logged independently. */
static int oso_incoming_write(HIE_tdstSuperObject *source,
                              HIE_tdstSuperObject *target,unsigned priority,int owner,unsigned cause,
                              int expired_fields)
{
    static FILE *out;
    static int checked;
    int slot,allowed;
    for (slot=1;slot<=4;++slot) if (oso_player_actor(slot)==target) break;
    allowed=!expired_fields && !(owner>0 && cause==OSO_CAUSE_GENERATOR &&
              (owner!=slot || !oso_generator_eligible((unsigned)owner)));
    if (owner<0 && oso_player_effect_source(source)) allowed=0;
    if (!checked) {
        const char *path=getenv("OSO_INCOMING_LOG");
        if (path && *path && !oso_seat()) out=fopen(path,"ab");
        checked=1;
    }
    if (out && slot<=4) {
        MS_tdxHandleToStandardGame s=source ? oso_std(source) : NULL;
        char family[16]="_",model[16]="_";
        long id=0;
        if (s && s->otObjectFamilyType>=0 && s->otObjectModelType>=0) {
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            if (s->otObjectPersonalType>=0) id=(long)s->otObjectPersonalType+1;
        }
        fprintf(out,"INCOMING %s %lu %d %u %ld %s %s %d %u %d\n",
            g_stEngineStructure.szLevelName,(unsigned long)GAM_g_ulEngineTrameNumber,
            slot,priority,id,family,model,owner,cause,allowed);
        fflush(out);
    }
    return allowed;
}

static int oso_impact_matches(const OsoImpact *p, HIE_tdstSuperObject *actor,
                              void *collider, unsigned priority)
{
    MS_tdxHandleToStandardGame s = oso_std(actor);
    return s && p && p->actor==actor && p->collider==collider && p->root==gp_stDynamicWorld &&
        p->id==s->otObjectPersonalType && p->family==s->otObjectFamilyType &&
        p->model==s->otObjectModelType && p->priority==priority &&
        p->frame<=(unsigned long)GAM_g_ulEngineTrameNumber &&
        !strncmp(p->level,g_stEngineStructure.szLevelName,sizeof p->level);
}

static void oso_impact_trace(const char *event,HIE_tdstSuperObject *actor,
                             unsigned priority,int owner,int accepted)
{
    const char *path = getenv("OSO_IMPACT_LOG");
    MS_tdxHandleToStandardGame s = oso_std(actor);
    FILE *f = path && *path ? fopen(path,"ab") : NULL;
    if (!f) return;
    fprintf(f,"IMPACT %s %lu %ld %ld %ld %s %u %d %d\n",
            g_stEngineStructure.szLevelName,(unsigned long)GAM_g_ulEngineTrameNumber,
            (long)s->otObjectPersonalType+1,(long)s->otObjectFamilyType,
            (long)s->otObjectModelType,event,priority,owner,accepted);
    fclose(f);
}

/* Helic_30: the shot is normally gone by the time the ceiling object
 * falls. Carry its proof across the native object scripts, never infer an
 * attacker from a position, the guardian's aim, or an HP change alone. */
static OsoImpact oso_falls[2],oso_drop;
static unsigned oso_drop_read;
static unsigned long oso_drop_read_frame;

/* Water_20 #38 also consumes C66, but the fall has no HP damage
 * operation and must never index either Helic_30 ceiling slot. */
static int oso_drop_index(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame s;
    if (oso_seat() || !actor || !(s=oso_std(actor)) || (s->ucMiscFlags&GAM_C_Always)) return -1;
    if (s->otObjectPersonalType==37 && s->otObjectFamilyType==10 &&
        s->otObjectModelType==22 && !strcmp(g_stEngineStructure.szLevelName,"Water_20"))
        return OSO_AXEL_ICE;
    if (strcmp(g_stEngineStructure.szLevelName,"Helic_30") ||
        s->otObjectFamilyType!=13 || s->otObjectModelType!=15 ||
        (s->otObjectPersonalType!=15 && s->otObjectPersonalType!=16)) return -1;
    return s->otObjectPersonalType-15;
}

static int oso_drop_guardian(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame s;
    return actor && (s=oso_std(actor)) && s->otObjectPersonalType==13 &&
        s->otObjectFamilyType==11 && s->otObjectModelType==13 && oso_boss_identity(actor);
}

static void oso_impact_defeated(void *actor)
{
    unsigned i;
    OsoImpact *p=oso_impact_find(actor);
    if (p && p->actor==actor) {
        p->lease=0;
        if (!p->owner) memset(p->writers,0,sizeof p->writers);
    }
    if (oso_operand.depth && oso_operand.report.actor==actor) oso_operand.report.lease=0;
    oso_cancel_damage(actor);
    if (oso_switch_hit.actor==actor) oso_switch_hit=(OsoImpact){0};
    for (i=0;i<2;++i)
        if (oso_falls[i].actor==actor) oso_falls[i]=(OsoImpact){0};
    if (oso_drop.actor==actor || (!strcmp(g_stEngineStructure.szLevelName,"Helic_30") &&
                                  oso_drop_guardian(actor))) {
        memset(oso_falls,0,sizeof oso_falls);
        oso_drop=(OsoImpact){0};
        oso_drop_read=0;
    }
}

static int oso_drop_consume(int index,HIE_tdstSuperObject *actor,void *collider,unsigned priority)
{
    OsoImpact *p=oso_impact_find(actor);
    int allowed=1;
    if (index==OSO_AXEL_ICE) {
        /* STN_Aglagla B2 drains an early hit. Reject only a proven stale
         * shooter at B6r1; Cond.c clears priority either way. The ice has
         * a mask-1 sphere. Priority 10 alone cannot identify a grapple. */
        if (priority==10 && oso_impact_matches(p,actor,collider,priority) &&
            p->cause==OSO_CAUSE_GENERATOR && OSO_GRAPPLE_PHASE(actor)==6) {
            allowed=oso_report_current(p);
            oso_impact_trace("ICE",actor,priority,(int)p->owner,allowed);
        }
        if (p && p->actor==actor) *p=(OsoImpact){0};
        return allowed;
    }
    /* OSO_GRAPPLE_PHASE reads the ordinal of any native intelligence.
     * Later contacts while falling cannot replace the original shooter. */
    if (OSO_GRAPPLE_PHASE(actor)==2) {
        oso_falls[index]=(OsoImpact){0};
        if (oso_impact_matches(p,actor,collider,priority) && p->cause==OSO_CAUSE_GENERATOR) {
            /* C66 alone starts the fall. Cond.c drains the priority even
             * when the recorded shooter lost eligibility before this poll. */
            allowed=oso_report_current(p);
            if (allowed && GAM_g_ulEngineTrameNumber-p->frame<=6) {
                oso_falls[index]=*p;
                oso_falls[index].frame=GAM_g_ulEngineTrameNumber;
                oso_impact_trace("FALL",actor,priority,(int)p->owner,1);
            }
        }
    }
    if (p && p->actor==actor) *p=(OsoImpact){0};
    return allowed;
}

static int oso_drop_damage(HIE_tdstSuperObject *actor)
{
    int owner=0;
    if (oso_drop.actor!=actor || !oso_drop_read) return 0;
    if (oso_drop_read_frame==GAM_g_ulEngineTrameNumber && oso_report_current(&oso_drop) &&
        oso_impact_matches(&oso_drop,actor,NULL,29) && oso_drop_guardian(actor))
        owner=(int)oso_drop.owner;
    oso_drop=(OsoImpact){0};
    oso_drop_read=0;
    return owner;
}

/* A dedicated server draws from only one viewpoint. The OLD switch script
 * checks its own draw flag immediately after consuming a native hit. */
static int oso_switch_host(HIE_tdstSuperObject *actor)
{
    char family[16],model[16];
    const char *players=getenv("OSO_PLAYERS");
    MS_tdxHandleToStandardGame s;
    if (oso_seat() || !players || *players<'2' || *players>'4' || players[1] ||
        !oso_fixed_combat_identity(actor,family,model) ||
        strcmp(family,"interrupteur") || strcmp(model,"OLD_interrupteu")) return 0;
    s=oso_std(actor);
    return (s->ucMiscFlags & GAM_C_Active) && !(s->ucMiscFlags & GAM_C_DesactivateAtAll);
}

static int oso_live_shooter(int owner)
{
    return owner>0 && oso_attack_allowed(owner) && !oso_party_paused() && !oso_scene_active();
}

static int oso_cage_impact_target(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame s;
    const char *players;
    char family[16],model[16];
    if (!actor || oso_seat() || !(s=oso_std(actor)) ||
        !oso_rescue_key(g_stEngineStructure.szLevelName,s->otObjectPersonalType+1,
                        s->otObjectFamilyType,s->otObjectModelType)) return 0;
    players=getenv("OSO_PLAYERS");
    return players && *players>='2' && *players<='4' && !players[1] &&
        oso_fixed_combat_identity(actor,family,model) && !strcmp(family,"Cage") &&
        !strcmp(model,"ARG_CageLums");
}

/* A remote shooter can reach a different Lum before the first polls
 * HitByCollider. Keep the pending priority on its Lum, not on the seat.
 * Untracked and mixed native reports always keep native behavior. */
typedef struct {
    HIE_tdstSuperObject *actor;
    void *collider;
    long personal;
    int owner;
} OsoGrappleReport;
static OsoGrappleReport oso_grapple_reports[64];

static int oso_grapple_report(HIE_tdstSuperObject *actor,void *collider,int writer,unsigned previous)
{
    OsoGrappleReport *free_slot=NULL;
    size_t i;
    int prior=0;
    for (i=0;i<sizeof oso_grapple_reports/sizeof *oso_grapple_reports;++i) {
        OsoGrappleReport *p=&oso_grapple_reports[i];
        if (p->actor==actor) {
            if (p->collider==collider && oso_std(actor) && p->personal==oso_std(actor)->otObjectPersonalType)
                prior=p->owner;
            p->actor=NULL;
            free_slot=p;
            break;
        }
        if (!p->actor && !free_slot) free_slot=p;
    }
    if (writer && free_slot && (previous!=10 || prior))
        *free_slot=(OsoGrappleReport){actor,collider,oso_std(actor)->otObjectPersonalType,writer};
    return prior;
}

/* A second hit can stay queued throughout reflex 2. Once every tether
 * has gone, that old message must not reopen reflex 2. */
static int oso_grapple_read(HIE_tdstSuperObject *actor,int writer)
{
    int i,allowed=0;
    if (!oso_grapple_lum(actor) || !oso_reflex(actor,1)) return 1;
    for (i=0;i<4;++i) {
        OsoGrappleContact *c=&oso_grapples[i];
        if (c->anchor==actor && c->personal==oso_std(actor)->otObjectPersonalType &&
            oso_grapple_seat(c,i+1) && c->serial==oso_direct_serial(c->shot,c->index)) {
            allowed=1;
            if (writer==i+1) {
                c->consumed=1;
                break;
            }
        }
    }
    oso_impact_trace("GREAD",actor,10,writer,allowed);
    return allowed;
}
#endif

/* A pending priority-10 hit can let either Learn_10 cage poll a remote player's
 * shot. Its own AI consumes the contact and controls any subsequent grant. */
int oso_cage_shooter(void *target)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *actor=target;
    MS_tdxHandleToStandardGame s;
    OsoImpact *p;
    if (!oso_cage_impact_target(actor) || !oso_impact_online()) return 0;
    s=oso_std(actor);
    p=oso_impact_find(actor);
    if ((s->ucMiscFlags&GAM_C_Active) && !(s->ucMiscFlags&GAM_C_DesactivateAtAll) &&
        p && !p->consumed && !p->pending && p->collider && oso_impact_matches(p,actor,p->collider,10) &&
        GAM_g_ulEngineTrameNumber-p->frame<=4 && p->cause==OSO_CAUSE_GENERATOR &&
        oso_report_current(p) && oso_live_shooter((int)p->owner))
        return (int)p->owner;
#else
    (void)target;
#endif
    return 0;
}

/* Roster sync has completed. Poison the owner lease without deleting the
 * priority. The native recipient still consumes it once, even if a shooter
 * has since rejoined with the same ticket or finished a respawn timer. */
unsigned oso_refresh_combat_owners(void)
{
    unsigned unavailable=0;
#ifdef RAYMAN2_REGRESS
    unsigned i;
    if (!oso_impact_online()) return 0;
    /* Before this step's AI, retire both the queued proof and still
     * flying effects of a replaced socket. The hero remains eligible
     * for new shots, and native C66 still drains the old priority. */
    if (!oso_seat() && !strcmp(g_stEngineStructure.szLevelName,"Morb_20")) {
        extern unsigned oso_morb_rotated(void);
        unavailable=oso_morb_rotated();
    }
    for (i=0;i<4;++i)
        if (!oso_generator_eligible(i+1)) unavailable|=1u<<i;
    for (i=0;i<OSO_DAMAGE_SLOTS;++i) {
        OsoDamageProof *p=&oso_proofs[i];
        unsigned owner;
        if (!p->actor) continue;
        if (p->frame!=GAM_g_ulEngineTrameNumber) { p->actor=NULL; continue; }
        owner=(unsigned)(p->token-1)&7u;
        if (owner<1 || owner>4 || (unavailable & (1u<<(owner-1))) ||
            p->shooter!=oso_player_actor((int)owner) || p->lease!=oso_damage_lease(owner))
            p->lease=0;
    }
    for (i=0;i<3;++i) {
        OsoImpact *p=i<2 ? &oso_falls[i] : &oso_drop;
        if (p->actor && !oso_report_current(p)) *p=(OsoImpact){0};
    }
    if (oso_operand.depth && oso_operand.report.actor && !oso_report_current(&oso_operand.report))
        oso_operand.report.lease=0;
    for (i=0;i<sizeof oso_impacts/sizeof *oso_impacts;++i) {
        OsoImpact *p=&oso_impacts[i];
        if (!p->actor) continue;
        if (p->consumed && p->frame!=GAM_g_ulEngineTrameNumber) {
            *p=(OsoImpact){0};
        } else if (!p->owner && p->cause==OSO_CAUSE_GENERATOR) {
            oso_morb_any(p,unavailable);
        } else if (p->owner && ((unavailable & (1u<<(p->owner-1))) ||
                   p->shooter!=oso_player_actor((int)p->owner) ||
                   p->lease!=oso_damage_lease(p->owner))) {
            p->lease=0;
        }
    }
#endif
    return unavailable;
}

/* Observe only the actual single-bit setter on the original guardian.
 * The native script alone decides when it hits and whether to subtract. */
void oso_guardian_drop_bit(void *source,void *target,unsigned long before,unsigned long after)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *actor=source,*boss=target;
    int index;
    OsoImpact *p;
    if (oso_seat() || !oso_impact_online() ||
        strcmp(g_stEngineStructure.szLevelName,"Helic_30") || !oso_drop_guardian(boss)) return;
    oso_drop=(OsoImpact){0};
    oso_drop_read=0;
    index=oso_drop_index(actor);
    if (index<0 || index>=2) return;
    p=&oso_falls[index];
    if (!(before&(1ul<<28)) && (after&(1ul<<28)) &&
        oso_impact_matches(p,actor,p->collider,p->priority) && oso_report_current(p) &&
        GAM_g_ulEngineTrameNumber-p->frame<=60 && OSO_GRAPPLE_PHASE(actor)==3) {
        oso_drop=*p;
        oso_drop.actor=boss;
        oso_drop.id=13; oso_drop.family=11; oso_drop.model=13;
        oso_drop.priority=29;
        oso_drop.collider=NULL;
        oso_drop.frame=GAM_g_ulEngineTrameNumber;
        oso_impact_trace("DROP",boss,29,(int)p->owner,1);
    }
    *p=(OsoImpact){0};
#else
    (void)source; (void)target; (void)before; (void)after;
#endif
}

/* Consume the opportunity on this actor's first custom-bit test. Never
 * mutate the actual bits or reuse a previous frame's visibility decision. */
int oso_switch_visible(void *caller,void *target,unsigned long mask)
{
#ifdef RAYMAN2_REGRESS
    OsoImpact *p=&oso_switch_hit;
    int valid;
    if (mask==(1ul<<28) && caller && caller==target && caller==oso_drop.actor) {
        MS_tdxHandleToStandardGame s=oso_std((HIE_tdstSuperObject *)caller);
        oso_drop_read=s && (s->ulCustomBits&mask) && oso_impact_matches(&oso_drop,caller,NULL,29) &&
            GAM_g_ulEngineTrameNumber-oso_drop.frame<=2 && oso_report_current(&oso_drop);
        oso_drop_read_frame=GAM_g_ulEngineTrameNumber;
    }
    if (!caller || caller!=p->actor) return 0;
    valid=caller==target && mask==GAM_C_CustBitOutOfVisibility &&
        p->frame==(unsigned long)GAM_g_ulEngineTrameNumber && oso_impact_online() &&
        oso_switch_host(caller) && oso_impact_matches(p,caller,p->collider,p->priority) &&
        oso_live_shooter((int)p->owner) && oso_report_current(p);
    p->actor=NULL;
    if (valid) oso_impact_trace("SIGHT",caller,p->priority,(int)p->owner,1);
    return valid;
#else
    (void)caller; (void)target; (void)mask;
    return 0;
#endif
}

int oso_impact_write(void *source,void *target,void *collider,unsigned previous,unsigned priority)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *actor=target;
    MS_tdxHandleToStandardGame s;
    OsoImpact *p;
    unsigned cause;
    uint64_t lease;
    int owner, allowed, button, player, drop, cage, morb, ship;
    if (oso_switch_hit.actor==actor) oso_switch_hit.actor=NULL;
    if (!actor || !collider || !priority || !oso_impact_online()) return 1;
    if (priority==10 && oso_rebound_stale_write(source,actor)) return 0;
    player=oso_is_player_actor(actor);
    if (!player && !oso_seat() && (priority==10 || previous==10)) {
        int writer=priority==10 ? oso_grapple_contact(source,actor) : 0;
        oso_grapple_report(actor,collider,writer,previous);
        if (writer) oso_impact_trace("GWRITE",actor,priority,writer,1);
    }
    button=!player && oso_switch_host(actor);
#ifdef OSO_BAST10_ENABLED
    if (!player && !button) button=oso_bast10_input(actor);
#endif
    drop=oso_drop_index(actor);
    if (drop==OSO_AXEL_ICE && priority!=10) drop=-1;
    cage=!player && oso_cage_impact_target(actor);
    if (!player && !button && !cage && drop<0 && !oso_replicated_enemy(actor)) return 1;
    owner=oso_combat_source(source,&cause);
    /* Clients can still run local initialization and cinematic scripts.
     * Suppress player messages only for a currently host-driven proxy. */
    allowed=!owner || (owner>0 && oso_generator_eligible((unsigned)owner) &&
                       (!oso_seat() || !oso_enemy_driven(actor)));
    /* Do not let an expired effect overwrite another shooter's report. */
    morb=!player && oso_morb_input(oso_std(actor),priority);
    if ((drop>=0 || morb) && !allowed && (cause==OSO_CAUSE_GENERATOR ||
        oso_player_effect_source(source))) return 0;
    if (player) {
        /* A new self-effect cannot refresh an expired report by replacing
         * only its type while a vector or scalar still belongs to the old
         * occupant. A higher priority or a native hazard remains independent. */
        int expired_fields=0;
        if (previous==priority && cause==OSO_CAUSE_GENERATOR) {
            p=oso_impact_find(actor);
            expired_fields=oso_impact_matches(p,actor,collider,priority) &&
                p->cause==OSO_CAUSE_GENERATOR && !oso_report_current(p);
        }
        if (!oso_incoming_write(source,actor,priority,owner,cause,expired_fields)) return 0;
        /* Scripted interactions and native hazard messages stay untouched. */
        allowed=cause==OSO_CAUSE_GENERATOR;
    } else if (button || cage || drop>=0)
        allowed=(!cage || priority==10) && cause==OSO_CAUSE_GENERATOR && oso_live_shooter(owner);
    else {
        if (owner>0 && (oso_std(actor)->ucMiscFlags&GAM_C_DesactivateAtAll)) allowed=0;
        oso_impact_trace("WRITE",actor,priority,owner,allowed);
        if (!allowed) return 0;
    }
    p=oso_impact_find(actor);
    if (!p) return 1;
    if (p->consumed) *p=(OsoImpact){0};
    lease=owner>0 && allowed ? oso_damage_lease((unsigned)owner) : 0;
    /* A new shot may replace a proven expired one. Guardian drops and
     * timed buttons only need priority. The cage must receive its own
     * real[0], and Clark also needs a fresh type 0. */
    if (previous!=priority) p->pending=0;
    ship=previous==priority && oso_ship_input(oso_std(actor),priority);
    if ((drop>=0 || morb || ship) && lease && cause==OSO_CAUSE_GENERATOR && previous==priority &&
        p->cause==OSO_CAUSE_GENERATOR && oso_impact_matches(p,actor,collider,priority)) {
        int current=p->owner ? oso_report_current(p) : oso_morb_any(p,0);
        if (!current || (ship && p->pending)) {
            previous=0;
            if (ship) p->pending=OSO_MORB_REAL;
            if (morb && !button) p->pending=cage ? OSO_MORB_REAL : OSO_MORB_REAL|OSO_MORB_TYPE;
        } else if (morb && !cage && p->owner!=(unsigned)owner) {
            /* Two live shots can overlap before a timed button's poll or
             * during Clark's I5 (no C66 until I9). A beam or unknown
             * writer still breaks this player-only chain. */
            if (p->owner) {
                memset(p->writers,0,sizeof p->writers);
                p->writers[p->owner-1].shooter=p->shooter;
                p->writers[p->owner-1].lease=p->lease;
                p->owner=0;
                p->shooter=NULL;
                p->lease=0;
            }
            p->writers[owner-1].shooter=oso_player_actor(owner);
            p->writers[owner-1].lease=lease;
            p->frame=GAM_g_ulEngineTrameNumber;
            if (button) oso_impact_trace("SWRITE",actor,priority,owner,0);
            return 1;
        }
    }
    if (!lease || (previous==priority && (!oso_impact_matches(p,actor,collider,previous) ||
        p->owner!=(unsigned)owner || p->lease!=lease || p->cause!=cause ||
        p->shooter!=oso_player_actor(owner)))) {
        /* Same-priority fields from different writers can form a single
         * report. Do not suppress native work on ambiguous ownership. */
        *p=(OsoImpact){0};
        if (button) oso_impact_trace("SWRITE",actor,priority,owner,0);
        if (cage) oso_impact_trace("CWRITE",actor,priority,owner,0);
        return 1;
    }
    s=oso_std(actor);
    if (previous!=priority) p->fields=p->rhop_type=p->rhop_phase=0;
    p->cause=cause;
    p->actor=actor;
    p->collider=collider;
    p->root=gp_stDynamicWorld;
    p->id=s->otObjectPersonalType;
    p->family=s->otObjectFamilyType;
    p->model=s->otObjectModelType;
    p->priority=priority;
    p->owner=(unsigned)owner;
    p->shooter=oso_player_actor(owner);
    p->lease=lease;
    p->frame=(unsigned long)GAM_g_ulEngineTrameNumber;
    p->epoch=oso_seat() ? oso_snapshot_epoch() : 0;
    memcpy(p->level,g_stEngineStructure.szLevelName,sizeof p->level);
    if (button) oso_impact_trace("SWRITE",actor,priority,owner,1);
    if (cage) oso_impact_trace("CWRITE",actor,priority,owner,1);
#else
    (void)source; (void)target; (void)collider; (void)previous; (void)priority;
#endif
    return 1;
}

/* Only the actual native type setter establishes this field. A vector
 * write alone may leave a previous projectile's type on the collider. */
void oso_rhop_type(void *target,void *collider,unsigned type)
{
#ifdef RAYMAN2_REGRESS
    OsoImpact *p;
    if (!target || !collider || type>255 || oso_seat()) return;
    if (!type && !strcmp(g_stEngineStructure.szLevelName,"Morb_20")) {
        p=oso_impact_find(target);
        if (oso_impact_matches(p,target,collider,10) && !p->consumed &&
            p->frame==GAM_g_ulEngineTrameNumber) p->pending&=~OSO_MORB_TYPE;
        return;
    }
    if (strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) return;
    p=oso_impact_find(target);
    if (oso_impact_matches(p,target,collider,10) && !p->consumed &&
        p->frame==GAM_g_ulEngineTrameNumber && p->id==19 && p->family==16 &&
        p->model==19 && p->cause==OSO_CAUSE_GENERATOR) {
        p->rhop_type=type+1;
        p->rhop_frame=p->frame;
        p->rhop_phase=oso_rhop_phase(target);
    }
#else
    (void)target; (void)collider; (void)type;
#endif
}

#ifdef RAYMAN2_REGRESS
/* Priority 10 can attest only the second arena's reflex 4 contact.
 * The first arena dodges type 1; only the separate returning-bomb
 * observer can bind that arena's two-point loss to a shooter. */
static unsigned oso_rhop_amount(HIE_tdstSuperObject *actor,const OsoImpact *p)
{
    unsigned phase;
    if (!p->rhop_type || oso_scene_active() || oso_encounter_kind()==OSO_SCRIPTED_PART)
        return 0;
    phase=oso_rhop_phase(actor);
    return phase==15 && phase==p->rhop_phase && oso_reflex(actor,4) ? 1 : 0;
}

static int oso_rhop_damage(HIE_tdstSuperObject *actor,unsigned amount)
{
    OsoImpact *p;
    int owner;
    if (!amount || amount>2 || strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) return 0;
    p=oso_impact_find(actor);
    if (!p || !p->rhop_phase || !p->consumed || p->frame!=GAM_g_ulEngineTrameNumber ||
        !oso_impact_matches(p,actor,p->collider,10)) return 0;
    owner=oso_rhop_amount(actor,p)==amount && oso_report_current(p) ? (int)p->owner : 0;
    oso_impact_trace("SHELL",actor,10,owner,owner!=0);
    *p=(OsoImpact){0};
    return owner;
}
#endif

int oso_impact_consume(void *target,void *collider,unsigned priority)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *actor=target;
    OsoImpact *p;
    int owner=0, allowed=1, drop;
    oso_switch_hit.actor=NULL;
    if (!actor || !collider || !priority || !oso_impact_online()) return 1;
    if (priority==10 && oso_rebound_stale_read(actor,collider)) return 0;
    drop=oso_drop_index(actor);
    if (drop>=0) return oso_drop_consume(drop,actor,collider,priority);
    /* A visible switch or cage can act on C66 without a visibility
     * override. Reject the hit itself; Cond.c still drains the priority. */
    if (oso_morb_input(oso_std(actor),priority)) {
        p=oso_impact_find(actor);
        if (oso_impact_matches(p,actor,collider,priority) && !p->consumed &&
            p->cause==OSO_CAUSE_GENERATOR) {
            allowed=!p->pending && (p->owner ? oso_report_current(p) : oso_morb_any(p,0));
            if (!allowed || !p->owner) {
                /* Still ambiguous: no sight override or damage credit. */
                if (!allowed) oso_impact_trace("REJECT",actor,priority,(int)p->owner,0);
                *p=(OsoImpact){0};
                return allowed;
            }
        }
    }
    if (oso_cage_impact_target(actor)) {
        p=oso_impact_find(actor);
        if (oso_impact_matches(p,actor,collider,priority)) owner=oso_cage_shooter(actor);
        if (p && p->actor==actor) *p=(OsoImpact){0};
        oso_impact_trace("CREAD",actor,priority,owner,owner!=0);
        return 1;
    }
    if (oso_is_player_actor(actor)) {
        p=oso_impact_find(actor);
        if (p && p->actor==actor) {
            if (oso_impact_matches(p,actor,collider,priority) && p->cause==OSO_CAUSE_GENERATOR)
                allowed=oso_report_current(p) && oso_player_actor((int)p->owner)==actor;
            *p=(OsoImpact){0};
        }
        return allowed;
    }
    if (!oso_seat() && priority==10 && (owner=oso_grapple_report(actor,collider,0,10))>0)
        return oso_grapple_read(actor,owner);
    int bast=0;
#ifdef OSO_BAST10_ENABLED
    bast=oso_bast10_input(actor);
#endif
    if (bast || oso_switch_host(actor)) {
        /* OLD polls at four frames; Bast_10 I1 sets a period of eight.
         * Preserve every native read, even for an untracked collision. */
        p=oso_impact_find(actor);
        if (oso_impact_matches(p,actor,collider,priority) &&
            (unsigned long)GAM_g_ulEngineTrameNumber-p->frame<=(bast ? 8u : 4u) &&
            p->cause==OSO_CAUSE_GENERATOR && oso_live_shooter((int)p->owner) &&
            oso_report_current(p)) {
            owner=(int)p->owner;
            oso_switch_hit=*p;
            oso_switch_hit.frame=GAM_g_ulEngineTrameNumber;
        }
        if (p) *p=(OsoImpact){0};
        oso_impact_trace("SREAD",actor,priority,owner,owner!=0);
        return 1;
    }
    if (!oso_replicated_enemy(actor)) return 1;
    p=oso_impact_find(actor);
    if (oso_impact_matches(p,actor,collider,priority) && !p->consumed) {
        owner=(int)p->owner;
        allowed=!(p->pending && oso_ship_input(oso_std(actor),priority)) &&
            oso_report_current(p) && (!oso_seat() || !oso_enemy_driven(actor));
    }
#ifdef OSO_COMBAT_H
    /* FRH R1/R3/R4 read current HP after a guest-vetoed subtraction.
     * At spawn 0/0 they can start I11's fade before KillPerso is vetoed.
     * Drain this contact in Cond.c; retain all real pools, including 0/N. */
    if (oso_seat()) {
        MS_tdxHandleToStandardGame st=oso_std(actor);
        char family[16],model[16];
        if (st && !st->ucHitPoints && !st->ucHitPointsMax &&
            (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))==GAM_C_Active &&
            oso_fixed_combat_identity(actor,family,model) && !strcmp(model,"FRH_sbire_gnak") &&
            oso_pirate_pool(g_stEngineStructure.szLevelName,st->otObjectPersonalType,
                            family,model,st->otObjectFamilyType,st->otObjectModelType,0))
            allowed=0;
    }
#endif
    /* A single area hit may be read by several actors in one frame.
     * Keep each recipient's one-use scalar proof on its own mailbox. */
    if (p && p->rhop_phase && (GAM_g_ulEngineTrameNumber-p->rhop_frame>4 ||
        !oso_rhop_amount(actor,p))) p->rhop_phase=0;
    if (p && owner && allowed && (p->fields || p->rhop_phase) && !oso_seat()) {
        p->consumed=1;
        p->frame=GAM_g_ulEngineTrameNumber;
    } else if (p) *p=(OsoImpact){0};
    oso_impact_trace("READ",actor,priority,owner,allowed);
    return allowed;
#else
    (void)target; (void)collider; (void)priority;
    return 1;
#endif
}

/* Save the native readback, not the script argument. Another engine
 * operation may change this slot before the receiver reads its value. */
void oso_impact_field(void *target,void *collider,unsigned priority,int field,double value)
{
#ifdef RAYMAN2_REGRESS
    OsoImpact *p;
    if (!target || !collider || !priority || field<0 || field>=2 || oso_seat()) return;
    p=oso_impact_find(target);
    if (oso_impact_matches(p,target,collider,priority) && !p->consumed &&
        p->frame==GAM_g_ulEngineTrameNumber) {
        if (!field) p->pending&=~OSO_MORB_REAL;
        p->fields |= 1u<<field;
        p->real[field]=value;
    }
#else
    (void)target; (void)collider; (void)priority; (void)field; (void)value;
#endif
}

void oso_operand_begin(void *actor)
{
#ifdef RAYMAN2_REGRESS
    if (++oso_operand.depth==1) {
        oso_operand.actor=actor;
        oso_operand.report=(OsoImpact){0};
        oso_operand.reads=0;
    } else oso_operand.actor=NULL;
#else
    (void)actor;
#endif
}

void oso_operand_read(void *actor,void *collider,int field,double amount)
{
#ifdef RAYMAN2_REGRESS
    OsoImpact *p;
    if (!oso_operand.depth) return;
    ++oso_operand.reads;
    p=oso_impact_find(actor);
    /* A second projectile can reach this same enemy during the rest of the
     * expression. Move the consumed proof with its scalar, freeing the
     * mailbox immediately. Never borrow or clear the following report. */
    if (actor && p && p->actor==actor && p->consumed) {
        if (oso_operand.reads==1) oso_operand.report=*p;
        *p=(OsoImpact){0};
    }
    p=&oso_operand.report;
    if (!actor || actor!=oso_operand.actor || !p || actor!=p->actor || !p->consumed ||
        collider!=p->collider || field<0 || field>=2 ||
        !(p->fields & (1u<<field)) || p->real[field]!=amount) oso_operand.actor=NULL;
    oso_operand.amount=amount;
    oso_operand.field=field;
#else
    (void)actor; (void)collider; (void)field; (void)amount;
#endif
}

#ifdef RAYMAN2_REGRESS
/* Morb_20, Clark 16, intelligence 9. The sole native self-subtraction
 * multiplies int(GetColliderReal(0)) by five. Validate the observed
 * operand and the actual setter without modifying either. A fractional
 * value or byte overflow cannot establish an exact contribution. */
static int oso_native_operand(const OsoImpact *p,unsigned amount)
{
    HIE_tdstSuperObject *actor=p->actor;
    if (p->id==15 && !strcmp(g_stEngineStructure.szLevelName,"Morb_20") && oso_boss_identity(actor)) {
        MS_tdxHandleToStandardGame s=oso_std(actor);
        return p->family==13 && p->model==15 && oso_operand.field==0 &&
            p->priority==10 && OSO_GRAPPLE_PHASE(actor)==9 &&
            !oso_scene_active() && oso_encounter_kind()!=OSO_SCRIPTED_PART &&
            (s->ucMiscFlags&GAM_C_Active) && !(s->ucMiscFlags&GAM_C_DesactivateAtAll) &&
            s->ucHitPoints && s->ucHitPoints<=s->ucHitPointsMax &&
            amount<=255 && !(amount%5) && oso_operand.amount==(double)(amount/5);
    }
    return oso_operand.amount==(double)amount;
}
#endif

int oso_operand_end(void *actor,void *target,unsigned amount,int token)
{
#ifdef RAYMAN2_REGRESS
    OsoImpact *p=&oso_operand.report;
    if (!oso_operand.depth || --oso_operand.depth) return token;
    if (actor && p->consumed && actor==p->actor && oso_operand.reads) {
        if (token==1 && actor==target && actor==oso_operand.actor && oso_operand.reads==1 &&
            amount && p->frame==GAM_g_ulEngineTrameNumber &&
            (p->cause==OSO_CAUSE_GENERATOR ||
             (p->cause==OSO_CAUSE_DIRECT && (oso_actor_permissions(actor)&OSO_PROXY_AI))) &&
            oso_impact_matches(p,actor,p->collider,p->priority) && oso_native_operand(p,amount)) {
            token=oso_report_current(p) ? oso_damage_token(actor,p->cause,p->owner) : -1;
            if (token>=OSO_DAMAGE_BASE)
                oso_proofs[((unsigned)token>>5)%OSO_DAMAGE_SLOTS].operand_priority=p->priority;
            oso_impact_trace("OPERAND",actor,p->priority,(int)p->owner,token>0);
        }
        *p=(OsoImpact){0};
    }
#else
    (void)actor; (void)target; (void)amount;
#endif
    return token;
}
#endif
