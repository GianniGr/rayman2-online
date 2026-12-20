#ifndef OSO_INTERACTION_POLICY_H
#define OSO_INTERACTION_POLICY_H
#include <string.h>
#include <stdint.h>

/* Optional tenth WORLD component. Each Boolean has separate present/value
 * bits. Bits 4..6 are a one-based carrier. Bit 7 is a confirmed release,
 * never combined with an active carrier. */
#define OSO_RELEASED_FIXED 128u
/* A separate tag for an explicit, reversible activation procedure. */
#define OSO_SCRIPT_ACTION 96u
static inline int oso_script_action_tag(unsigned state, unsigned flags)
{
    /* Low flag bits are DesactivateAtAll, Activable and Active. Never
     * classify natural sector culling (Activable only) as a script event. */
    unsigned bits = flags & 7u;
    return (state == 1 && !bits) || (state == 2 && bits == 6u);
}
/* Scripted barrels are placed on a hero module every tick, without a
 * hierarchy link. The position copy itself identifies the seat. A fresh
 * lease or an absent copy in the current snapshot ends the association. */
typedef struct {
    unsigned long tick, id;
    uint64_t lease;
} OsoModuleHold;

static inline int oso_module_item(const char *family, const char *model)
{
    return !strcmp(family,"tonneau_boum") && !strcmp(model,"BNT_TonneauFuse");
}

/* Families also contain grapple anchors, gates and barrel generators.
 * Only these exact models are eligible for dormant collectible removal. */
static inline int oso_collectible_model(const char *family,const char *model)
{
    if (!family || !model) return 0;
    if (!strcmp(family,"Cage") && !strcmp(model,"ARG_CageLums")) return 2;
    if (!strcmp(family,"Lums") && (!strcmp(model,"CHR_lums_basic") ||
                                   !strcmp(model,"Alw_Lums_Model"))) return 1;
    return 0;
}

static inline int oso_collectible_contact(int kind,const char *family,const char *model)
{
    /* A red series can record a native contact without being a persistent
     * yellow collectible. Mechanical gates and grapple anchors are excluded. */
    return (kind==1 || kind==2) && (oso_collectible_model(family,model)==kind ||
        (kind==1 && family && model && !strcmp(family,"Lums") && !strcmp(model,"ARG_SerieRouge")));
}

static inline int oso_collectible_retired(unsigned host, unsigned action, unsigned local,
                                          int never_back, int map_reset)
{
    /* A reversible script deactivation and normal culling are not death.
     * The native kill policy determines whether Activable survives. */
    return !action && (local & 7u)==2u &&
        ((never_back && (host & 7u)==1u) || (map_reset && (host & 7u)==3u));
}

static inline int oso_cask_id(const char *level,long id)
{
    return (id>=40 && id<=42 && !strcmp(level,"Cask_10")) ||
           (id>=23 && id<=25 && !strcmp(level,"Cask_30")) ||
           ((id==71 || id==83) && !strcmp(level,"Morb_10"));
}

/* Numeric half of the same fixed profiles, after the map/ID gate. */
static inline int oso_cask_type(long id,long family,long model)
{
    if (id==71 || id==83) return family==11 && model==35;
    if (id>=40 && id<=42) return family==19 && model==28;
    return id>=23 && id<=25 && family==15 && model==20;
}

/* Exact fixed actors only. A matching model in another map, a reused pool
 * slot or a controller with the same personal number is never sufficient. */
enum { OSO_PUZZLE_NONE, OSO_PUZZLE_BARREL, OSO_PUZZLE_PANEL };
/* Water's wood has its own delayed KillPerso. Mirror that actor's own
 * retirement, never infer it from the linked metal panel or its signal. */
static inline int oso_water_piece(long id,long family,long model)
{
    if (id==33 && family==11 && model==30) return OSO_PUZZLE_BARREL;
    if ((id==30 || id==36) && family==21 && model==27) return OSO_PUZZLE_PANEL;
    if ((id==31 || id==35) && family==22 && model==28) return OSO_PUZZLE_PANEL;
    return OSO_PUZZLE_NONE;
}

static inline int oso_puzzle_kind(const char *level, long id, const char *family, const char *model)
{
    if (!level || !family || !model) return OSO_PUZZLE_NONE;
    if (!strcmp(level,"Morb_10")) {
        if (id==81 && !strcmp(family,"porte_bois") && !strcmp(model,"CEB_porte_bois"))
            return OSO_PUZZLE_PANEL;
        if (id==82 && !strcmp(family,"sparadrap_metal") && !strcmp(model,"STN_sparadrap_m"))
            return OSO_PUZZLE_PANEL;
    }
    /* Cask_10's wood polls the metal's bit 28, then waits a second.
     * Each KillPerso is authoritative only for that piece. */
    if (!strcmp(level,"Cask_10")) {
        if (id==30 && !strcmp(family,"porte_bois") && !strcmp(model,"CEB_porte_bois"))
            return OSO_PUZZLE_PANEL;
        if (id==31 && !strcmp(family,"sparadrap_metal") && !strcmp(model,"STN_sparadrap_m"))
            return OSO_PUZZLE_PANEL;
    }
    if (!strcmp(level,"Water_10")) {
        if (id==33 && oso_module_item(family,model)) return OSO_PUZZLE_BARREL;
        if ((id==30 || id==36) && !strcmp(family,"sparadrap_metal") &&
            !strcmp(model,"STN_sparadrap_m")) return OSO_PUZZLE_PANEL;
        if ((id==31 || id==35) && !strcmp(family,"porte_bois") &&
            !strcmp(model,"CEB_porte_bois")) return OSO_PUZZLE_PANEL;
        return OSO_PUZZLE_NONE;
    }
    if (((id==21 && !strcmp(level,"Bast_22")) || (id==23 && !strcmp(level,"Cask_30"))) &&
        oso_module_item(family,model)) return OSO_PUZZLE_BARREL;
    if ((id==19 || id==22 || id==23) && !strcmp(level,"Bast_22") &&
        !strcmp(family,"sparadrap_metal") && !strcmp(model,"STN_sparadrap_m")) return OSO_PUZZLE_PANEL;
    if (oso_cask_id(level,id) && oso_module_item(family,model)) return OSO_PUZZLE_BARREL;
    return OSO_PUZZLE_NONE;
}

enum { OSO_PUZZLE_IGNORE, OSO_PUZZLE_STORE, OSO_PUZZLE_REUSE, OSO_PUZZLE_REMOVE };
static inline int oso_puzzle_action(int kind, unsigned host_flags, unsigned tag, unsigned local_flags)
{
    unsigned host=host_flags & 7u, local=local_flags & 7u;
    if (local & 1u) return OSO_PUZZLE_IGNORE; /* never resurrect a killed actor */
    if (kind==OSO_PUZZLE_PANEL && !tag && host==3u && (local==6u || local==2u))
        return OSO_PUZZLE_REMOVE;
    if (kind!=OSO_PUZZLE_BARREL) return OSO_PUZZLE_IGNORE;
    /* A guest can leave the sector just before a death or disconnect.
     * Clear its pending activation too, or re-entering the sector can
     * briefly revive the abandoned barrel before the dispenser does.
     * Host-side culling (Activable only) is never a storage event. */
    if (!host && tag==OSO_RELEASED_FIXED && (local==6u || local==2u))
        return OSO_PUZZLE_STORE;
    if (host==6u && !local && (tag==OSO_RELEASED_FIXED ||
        (tag>=16u && tag<=64u && !(tag & 15u)))) return OSO_PUZZLE_REUSE;
    return OSO_PUZZLE_IGNORE;
}

/* Water World #20 can retire the fixed platform even while the guest
 * still has it in storage. A release alone remains reversible. */
static inline int oso_water_action(int kind,unsigned host,unsigned tag,unsigned local)
{
    if (kind==OSO_PUZZLE_BARREL && (host&7u)==3u && (!tag || tag==OSO_RELEASED_FIXED) &&
        (!(local&7u) || (local&7u)==2u || (local&7u)==6u)) return OSO_PUZZLE_REMOVE;
    return oso_puzzle_action(kind,host,tag,local);
}

static inline unsigned long oso_module_item_at(const OsoModuleHold *hold, unsigned long tick,
                                              uint64_t lease, unsigned before_scripts)
{
    return lease && lease == hold->lease && tick - hold->tick <= before_scripts ? hold->id : 0;
}

/* Exact fixed WORLD identity. The first scripted Cask_30 pickup belongs to
 * P1. Only a later return of that same barrel may select another hero. */
static inline int oso_fixed_barrel(const char *record, int returned)
{
    return record && (!strcmp(record,"Bast_22:21:tonneau_boum:BNT_TonneauFuse") ||
           !strcmp(record,"Water_10:33:tonneau_boum:BNT_TonneauFuse") ||
           (returned && !strcmp(record,"Cask_30:23:tonneau_boum:BNT_TonneauFuse")));
}

static inline int oso_barrel_pose(int rule, int reflex)
{
    if (rule==6 && (reflex==5 || reflex==6)) return 6;
    return rule==4 && reflex==2 ? 4 : 0;
}

static inline int oso_barrel_held(const OsoModuleHold *hold, unsigned long id,
                                  unsigned long tick, uint64_t lease)
{
    return id && oso_module_item_at(hold,tick,lease,1)==id;
}

/* Pin the actual contact during the delay before the first module copy.
 * A contact alone never marks a hold or generates a WORLD carrier. */
typedef struct {
    unsigned long tick;
    unsigned seat;
    uint64_t lease;
    unsigned long id;
} OsoBarrelContact;

/* Called only after a successful transform copy from the actual module.
 * The native main actor survives an empty P1 seat as a clone template.
 * It can still receive a scripted pickup. Queue a return without ever
 * publishing that template (or a dead actor) as a player. */
enum { OSO_COPY_IGNORE, OSO_COPY_HOLD, OSO_COPY_ABANDON };
static inline int oso_module_copy_action(int kind, unsigned seat, int main_actor,
                                          unsigned roster, unsigned dead, uint64_t lease)
{
    unsigned bit;
    if (!seat) {
        return kind==OSO_PUZZLE_BARREL && main_actor && !(roster & 1u) &&
               (roster & ~dead & 14u) ? OSO_COPY_ABANDON : OSO_COPY_IGNORE;
    }
    if (seat>4) return OSO_COPY_IGNORE;
    bit=1u<<(seat-1);
    if (!(roster & bit) || !lease) return OSO_COPY_IGNORE;
    if (!(dead & bit)) return OSO_COPY_HOLD;
    return kind==OSO_PUZZLE_BARREL ? OSO_COPY_ABANDON : OSO_COPY_IGNORE;
}

/* A confirmed native module copy binds the item to a seat generation.
 * The ordinary hero throw re-enables bit 8 before the barrel consumes its
 * collider. Never cancel that throw or follow an ID into its next use. */
static inline int oso_barrel_abandoned(const OsoBarrelContact *owner, unsigned long id,
                                       int phase, int throwing, uint64_t lease, int live)
{
    return owner && id && owner->id==id && owner->seat>=1 && owner->seat<=4 &&
           phase==4 && !throwing && (!live || !lease || owner->lease!=lease);
}

static inline unsigned oso_barrel_pin(const OsoBarrelContact *contact, unsigned long tick,
                                      uint64_t lease, unsigned dead, unsigned long id)
{
    unsigned seat = contact->seat;
    return id && id==contact->id && seat && seat<=4 && !(dead & (1u<<(seat-1))) && lease && lease==contact->lease &&
           tick-contact->tick<=60 ? seat : 0;
}

/* The dispenser changes the reflex first, then the rule on the same
 * native tick. Flight (2,1) and interrupted hold (4,2) both reset to
 * (7,5). Neither the initial (1,1) transition nor culling is a reset. */
typedef struct {
    unsigned long pending_id, pending_tick, expected_rule;
    unsigned long id, reset_tick;
    int waiting;
} OsoBarrelCycle;

/* Numeric prefilter only; dispatch also checks the map and fixed actor. */
static inline int oso_dispenser_id(unsigned long id)
{
    return id==21 || id==23 || id==33;
}

static inline int oso_barrel_reset_edge(OsoBarrelCycle *cycle,unsigned long id,
                                         unsigned long tick,int reflex,
                                         unsigned long from,unsigned long to)
{
    int paired=!reflex && to==7 && from && from==cycle->expected_rule &&
               id==cycle->pending_id && tick==cycle->pending_tick;
    cycle->expected_rule=0;
    if (!oso_dispenser_id(id)) return 0;
    if (reflex==1 && to==5 && (from==1 || from==2)) {
        cycle->pending_id=id;
        cycle->pending_tick=tick;
        cycle->expected_rule=from==1 ? 2 : 4;
    } else if (id==23 && reflex==1 && (from==3 || from==6) && to==5) {
        /* Powered flight or a lost carrier between bit clear and R6. */
        cycle->pending_id=id;
        cycle->pending_tick=tick;
        cycle->expected_rule=from;
    }
    if (!paired || (cycle->id==id && cycle->reset_tick==tick)) return 0;
    cycle->id=id;
    cycle->reset_tick=tick;
    cycle->waiting=1;
    return 1;
}

static inline int oso_barrel_retake(const OsoBarrelCycle *cycle,const OsoBarrelContact *contact,
                                    unsigned long id,unsigned long tick,unsigned seat,
                                    uint64_t lease,unsigned dead)
{
    return cycle->waiting && cycle->id==id && seat &&
           tick-contact->tick < tick-cycle->reset_tick &&
           oso_barrel_pin(contact,tick,lease,dead,id)==seat;
}

/* Only the first copy consumes a contact. Further copies may outlive the
 * contact window, but cannot move the hold to a different seat or lease. */
static inline int oso_barrel_copy_valid(const OsoBarrelCycle *cycle,const OsoBarrelContact *contact,
                                        const OsoBarrelContact *owner,unsigned long id,unsigned long tick,
                                        unsigned seat,uint64_t lease,unsigned dead,int returned)
{
    if (!oso_dispenser_id(id) || !seat || seat>4 || !lease || (dead & (1u<<(seat-1)))) return 0;
    if (cycle->waiting) return oso_barrel_retake(cycle,contact,id,tick,seat,lease,dead);
    if (owner->id) return owner->id==id && owner->seat==seat && owner->lease==lease;
    if (cycle->id) return 0; /* A consumed dispenser cycle needs another reset. */
    /* Cask_30's scripted opening is P1-only. Standalone hosts observe
     * release instead of campaign edges, but still need a new contact. */
    return (id!=23 || returned || seat==1) && oso_barrel_pin(contact,tick,lease,dead,id)==seat;
}

typedef struct { unsigned char seen[8192]; } OsoCarried;
static inline unsigned oso_carry_status(OsoCarried *items, unsigned long id, unsigned carrier)
{
    unsigned char *p;
    unsigned flag;
    if (!id || id > 65536 || carrier > 4) return 0;
    --id;
    p = items->seen + (id >> 3);
    flag = 1u << (id & 7);
    if (carrier) *p |= (unsigned char)flag;
    return (!carrier && (*p & flag)) ? OSO_RELEASED_FIXED : 0;
}
static inline int oso_interaction_bits(int button, int dialogue, unsigned carrier)
{
    if (carrier > 4 || button < -1 || button > 1 || dialogue < -1 || dialogue > 1)
        return -1;
    return (int)(carrier << 4) | (button < 0 ? 0 : 1 + 2*button) |
           (dialogue < 0 ? 0 : 4 + 8*dialogue);
}
static inline int oso_interaction_valid(unsigned bits)
{
    unsigned carrier = bits >> 4;
    return bits && (carrier <= 4 || carrier == 6 || carrier == 8) &&
           (bits & 3u) != 2u && (bits & 12u) != 8u;
}

/* Both ends use this rule. A live local slot is still recyclable. */
static inline int oso_fixed_world_id(long personal, long pool_base, int always)
{
    return !always && personal >= 0 && personal < pool_base && personal < 1000000;
}

static inline int oso_live_pool_child(unsigned long rank, unsigned long count,
                                      const void *actual, const void *slot,
                                      const void *generator)
{
    return rank < count && actual && actual == slot && generator;
}

/* Seats are one-based. Zero means the script, parent or child is a world
 * object. A real, successful parent change is the ownership record. */
static int oso_link_allowed(unsigned alive, unsigned caller, unsigned old_owner,
                            unsigned next_owner, unsigned rider)
{
    if (caller > 4 || old_owner > 4 || next_owner > 4 || rider > 4) return 0;
    if (rider) return 1; /* Multiple players can stand on the same platform. */
    if (!old_owner && !next_owner) return 1;
    /* A death script may drop its own attachment after HP has reached zero. */
    if (caller && caller == old_owner && !next_owner) return 1;
    if (caller && !(alive & (1u << (caller - 1)))) return 0;
    if (next_owner && (!(alive & (1u << (next_owner - 1))) ||
                       (caller && caller != next_owner))) return 0;
    if (old_owner && (alive & (1u << (old_owner - 1)))) {
        if (caller && caller != old_owner) return 0;
        if (next_owner && old_owner != next_owner) return 0;
    }
    return 1;
}

/* Match whole records only. Deliberately no wildcards or family substrings. */
static int oso_binding_matches(const char *list, const char *record)
{
    size_t n;
    if (!list || !record || !*record || strchr(record, ',')) return 0;
    n = strlen(record);
    while (*list) {
        size_t width = strcspn(list, ",");
        if (width == n && !memcmp(list, record, n)) return 1;
        list += width;
        if (*list) ++list;
    }
    return 0;
}
/* Return the single decimal value following an exact actor record. Reject
 * malformed or conflicting duplicate records, including signed numbers. */
static int oso_binding_index(const char *list, const char *record)
{
    int found = -1;
    size_t n;
    if (!list || !record || !*record || strchr(record, ',')) return -1;
    n = strlen(record);
    while (*list) {
        size_t width = strcspn(list, ","), i;
        if (width > n && list[n] == ':' && !memcmp(list, record, n)) {
            if (found >= 0 || width <= n+1 || width > n+4) return -1;
            found = 0;
            for (i=n+1; i<width; ++i) {
                if (list[i]<'0' || list[i]>'9') return -1;
                found = found*10 + list[i]-'0';
            }
            if (found > 255) return -1;
        }
        list += width;
        if (*list) ++list;
    }
    return found;
}
/* Verified by the live P2 route and downstream door change. Other switches
 * still need a reviewed local profile. Reject conflicts for this actor. */
static inline int oso_switch_linked(const char *record,unsigned index)
{
    return index==6 && record && !strcmp(record,"Morb_20:28:interrupteur:OLD_interrupteu");
}

/* Both Learn_10 cages check their own visibility in 2 and 6. Only the
 * original script reads the collider, subtracts HP and runs the rescue. */
static inline int oso_learn_cage(const char *record)
{
    return record && (!strcmp(record,"Learn_10:78:Cage:ARG_CageLums") ||
                      !strcmp(record,"Learn_10:64:Cage:ARG_CageLums"));
}

static inline int oso_cage_interest(int rule, unsigned near_remote, int shooter)
{
    return (rule==2 || rule==6) && ((near_remote & 14u) || (shooter>=1 && shooter<=4));
}

/* These are polling behaviors, never instructions to advance a rule.
 * The native AI checks the dependency again and performs any transition. */
enum { OSO_POLL_NONE, OSO_POLL_MACHINE, OSO_POLL_LY, OSO_POLL_DOOR, OSO_POLL_FAN,
       OSO_POLL_ACTIVATOR };
static inline int oso_puzzle_poll(const char *record,int rule,int guest)
{
    if (!record) return OSO_POLL_NONE;
    /* A fresh guest may still be in the door's initialization behavior
     * when it receives an already active switch. The native timer in 3
     * and the fan in 1 are independent. Never impose their ordering. */
    if ((rule==3 || (guest && rule==1)) && !strcmp(record,"Morb_20:19:porte:OLD_porte"))
        return OSO_POLL_DOOR;
    /* Actor 20 reads switch 28 directly before retiring. Its startup
     * behavior can already read an active switch on a late guest. */
    if ((rule==4 || (guest && rule==1)) && !strcmp(record,"Morb_20:20:Gen_MIC:MIC_ActivateurM"))
        return OSO_POLL_ACTIVATOR;
    if (rule==1 && !strcmp(record,"Morb_20:15:helice:OLD_helice")) return OSO_POLL_FAN;
    if (guest) return OSO_POLL_NONE;
    if ((rule==1 || rule==2) && !strcmp(record,"Bast_22:48:Gen_SDZ:SDZ_FX_Bast20"))
        return OSO_POLL_MACHINE;
    if (rule==6 && !strcmp(record,"Bast_22:45:Gen_Cinematique:OLD_THX")) return OSO_POLL_LY;
    return OSO_POLL_NONE;
}

static inline unsigned oso_machine_panel(long id)
{
    return id==19 ? 1u : id==22 ? 2u : id==23 ? 4u : 0;
}
static inline unsigned oso_panel_retired(long id, unsigned flags)
{
    return (flags & 7u)==3u ? oso_machine_panel(id) : 0u;
}

/* A panel can be observed while it is waiting for a hit (2), processing
 * one (3), or natively retired. This only authorizes the controller to
 * evaluate IsValidObject. It never supplies that result or the count. */
static inline unsigned oso_panel_observable(long id,unsigned flags,int active_root,int rule)
{
    if (active_root && (flags & 7u)==6u && (rule==2 || rule==3))
        return oso_machine_panel(id);
    return oso_panel_retired(id,flags);
}
static inline int oso_poll_confirmed(int poll,unsigned panels,int controller_rule,
                                     int signal,int button,unsigned index)
{
    if (poll==OSO_POLL_MACHINE) return panels==7u;
    if (poll==OSO_POLL_LY) return controller_rule==3 && signal==1;
    return (poll==OSO_POLL_DOOR || poll==OSO_POLL_FAN || poll==OSO_POLL_ACTIVATOR) &&
           signal==1 && button==1 && index==6;
}

/* Snapshot ticks can repeat on same-map restarts and reconnects. A missing
 * or truncated snapshot cannot authorize an off-camera guest AI pass. */
typedef struct {
    unsigned long tick, epoch;
    int seat;
} OsoGuestSwitch;

static inline int oso_guest_poll_frame(OsoGuestSwitch observed, unsigned long tick,
                                        unsigned long epoch, int seat, const char *level)
{
    return tick && epoch && seat>=1 && seat<=4 && observed.tick==tick &&
        observed.epoch==epoch && observed.seat==seat && level && !strcmp(level,"Morb_20");
}

/* Only suppress a positive native read of the linked signal. Never
 * synthesize an activation, even on a confirmed frame. */
static inline int oso_guest_switch_blocked(int poll,int current,int value,unsigned index)
{
    return (poll==OSO_POLL_DOOR || poll==OSO_POLL_ACTIVATOR) &&
           (!current || value!=1 || index!=6);
}

static inline int oso_dormant_switch(const char *level,long id,const char *family,
                                     const char *model,unsigned flags,unsigned interaction)
{
    return id==28 && level && family && model && !strcmp(level,"Morb_20") &&
        !strcmp(family,"interrupteur") && !strcmp(model,"OLD_interrupteu") &&
        ((flags & 7u)==2u || (flags & 7u)==6u) && (interaction==1u || interaction==3u);
}

static inline int oso_barrel_needs_cleanup(const OsoBarrelContact *owner, uint64_t lease,
                                           unsigned dead)
{
    return owner && owner->id && owner->seat>=1 && owner->seat<=4 &&
           (!lease || lease!=owner->lease || (dead & (1u<<(owner->seat-1))));
}

static inline int oso_switch_report(int value,unsigned long flags,unsigned long bit)
{
    return value==!!(flags & bit) ? value : -1;
}
static inline unsigned long oso_switch_signal(int value,unsigned long flags,unsigned long bit)
{
    return value==1 ? flags | bit : value==0 ? flags & ~bit : flags;
}
static inline int oso_switch_index(const char *list,const char *record)
{
    int configured=oso_binding_index(list,record);
    if (!oso_switch_linked(record,6)) return configured;
    if (list && strstr(list,record) && configured!=6) return -1;
    return 6;
}
#endif
