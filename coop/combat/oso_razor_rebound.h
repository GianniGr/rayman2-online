#ifndef OSO_RAZOR_REBOUND_H
#define OSO_RAZOR_REBOUND_H
/* Rhop_10 arena-one proof. Include in Always.c after oso_combat_pool.h
 * and in oso_combat.h after oso_impact.h. AI translation units include
 * this header alone for the callbacks. See qa/razor_rebound_profiles.py.
 * The impact gates reject only expired incoming player shots. After a
 * turn the bomb belongs to the shell; its native impact is observational.
 *
 * Host callbacks (all superobjects, not engine objects):
 * - reset at combat reset; tick after oso_expire_generators, before AI.
 * - field after EACH accepted native setter (save previous priority before
 *   setting it); value is the type or field index. Include unowned writes.
 * - consume at successful HitByCollider before priority clear. Observe
 *   self GetColliderVector(index) / GetColliderType(result) via get.
 * - damage only at the actual SubHitPoints begin, before oso_razor_sub.
 *   Feed a positive seat through the normal generator token and end checks.
 *   A zero result is unknown, never a veto. Never synthesize a priority 10
 *   shell READ from this proof. */
#include <stdint.h>

enum { OSO_RB_TYPE=1, OSO_RB_VECTOR, OSO_RB_REAL };

#ifdef RAYMAN2_REGRESS
void oso_rebound_field(void *,void *,void *,unsigned,unsigned,unsigned,int);
void oso_rebound_consume(void *,void *,unsigned);
void oso_rebound_get(void *,void *,unsigned,int);

/* Enemy Always allocations have a serial but no OsoShotOwner.actor.
 * Validate against the live native array, not the next holder of the slot. */
uint64_t oso_rebound_serial(void *actor,unsigned long index,void **generator);
void oso_rebound_connections(uint64_t retired[4]);
#ifdef OSO_COMBAT_POOL_H
/* The relay can replace a socket between two host samples, keeping both
 * hero and lease. Before this frame's AI, all existing allocation serials
 * predate the new connection. A missing driver sample proves no change. */
void oso_rebound_connections(uint64_t retired[4])
{
#ifdef OSO_DRIVER_PAD_H
    static unsigned long previous[4];
    for (unsigned i=0;i<4;i++) {
        unsigned long current=oso_socket_generation[i];
        if (!current) continue;
        if (previous[i] && previous[i]!=current) retired[i]=oso_shot_serial;
        previous[i]=current;
    }
#else
    (void)retired;
#endif
}

uint64_t oso_rebound_serial(void *actor,unsigned long index,void **generator)
{
    const OsoShotOwner *entry;
    if (!actor || !generator || index>=sizeof oso_shots/sizeof *oso_shots ||
        index>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        !g_stAlways.d_hAlwaysGenerator || actor!=&g_stAlways.d_stAlwaysSuperObject[index])
        return 0;
    entry=&oso_shots[index];
    if (!entry->serial || entry->seat || entry->parent ||
        !g_stAlways.d_hAlwaysGenerator[index]) return 0;
    *generator=g_stAlways.d_hAlwaysGenerator[index];
    return entry->serial;
}
#endif

#ifdef OSO_IMPACT_H
extern int oso_rhop_second_arena(void);
enum { OSO_RB_CONSUMED=4, OSO_RB_RETURNING, OSO_RB_SPENT,
       OSO_RB_DELIVERED, OSO_RB_READ, OSO_RB_TYPED };
typedef struct {
    void *bomb,*shell,*collider,*hero;
    uint64_t serial,shot,lease;
    unsigned long written,turned,delivered,read;
    unsigned owner,stage,phase,replacing;
} OsoRebound;
static OsoRebound oso_rebounds[1024],oso_rebound_shell;
/* One fixed shell and one immediate native HP operation. Never carry the
 * attribution through another operation, map, life or lease. */
static struct {
    OsoRebound proof;
    unsigned before;
    int token;
} oso_rebound_pending;
static void *oso_rebound_root;
static unsigned long oso_rebound_frame;
/* Like oso_shot_serial, these cutoffs are process-monotone. Resetting
 * the observer during a pause cannot make an old allocation usable. */
static uint64_t oso_rebound_retired[4];

static void oso_rebound_reset(void)
{
    memset(oso_rebounds,0,sizeof oso_rebounds);
    oso_rebound_shell=(OsoRebound){0};
    memset(&oso_rebound_pending,0,sizeof oso_rebound_pending);
    oso_rebound_root=NULL;
    oso_rebound_frame=0;
}

static int oso_rebound_online(void)
{
    return gp_stDynamicWorld && !oso_seat() &&
        !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") && oso_impact_online() &&
        !oso_party_paused() && !oso_scene_active() &&
        oso_encounter_kind()!=OSO_SCRIPTED_PART && !oso_rhop_second_arena();
}

static int oso_rebound_current(const OsoRebound *p)
{
    return p->owner && p->owner<=4 && p->hero && p->lease &&
        p->shot>oso_rebound_retired[p->owner-1] &&
        p->hero==oso_player_actor((int)p->owner) &&
        p->lease==oso_damage_lease(p->owner) && oso_live_shooter((int)p->owner);
}

static void oso_rebound_tick(void)
{
    unsigned i;
    unsigned long now=GAM_g_ulEngineTrameNumber;
    if (!now || !oso_rebound_online()) {
        if (oso_rebound_root) oso_rebound_reset();
        return;
    }
    if (gp_stDynamicWorld!=oso_rebound_root || now<oso_rebound_frame ||
        now-oso_rebound_frame>1) oso_rebound_reset();
    oso_rebound_root=gp_stDynamicWorld;
    oso_rebound_frame=now;
    oso_rebound_connections(oso_rebound_retired);
    /* A respawn or same-ticket reconnect cannot revive an earlier shot. */
    for (i=0;i<sizeof oso_rebounds/sizeof *oso_rebounds;++i) {
        OsoRebound *p=&oso_rebounds[i];
        if (p->owner && !oso_rebound_current(p)) p->lease=0;
    }
    if (oso_rebound_shell.owner && !oso_rebound_current(&oso_rebound_shell))
        oso_rebound_shell.lease=0;
}

static int oso_rebound_ready(void)
{
    return oso_rebound_root && oso_rebound_root==gp_stDynamicWorld &&
        oso_rebound_frame==GAM_g_ulEngineTrameNumber && oso_rebound_online();
}

static int oso_rebound_first(void *actor)
{
    int phase=oso_rhop_phase(actor);
    return phase==2 || phase==4 || phase==13 || phase==18 || phase==19 ? phase : 0;
}

static OsoRebound *oso_rebound_bomb(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame s;
    unsigned long index;
    void *shell=NULL;
    uint64_t serial;
    OsoRebound *p;
    if (!actor || !(s=oso_std(actor)) || s->otObjectPersonalType<C_AlwaysObjectType ||
        s->otObjectFamilyType!=13 || s->otObjectModelType!=15 ||
        !(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        OSO_GRAPPLE_PHASE(actor)!=3) return NULL;
    index=(unsigned long)(s->otObjectPersonalType-C_AlwaysObjectType);
    if (index>=sizeof oso_rebounds/sizeof *oso_rebounds) return NULL;
    serial=oso_rebound_serial(actor,index,&shell);
    if (!serial || !oso_rhop_phase(shell)) return NULL;
    p=&oso_rebounds[index];
    if (p->serial!=serial) {
        *p=(OsoRebound){0};
        p->bomb=actor;
        p->shell=shell;
        p->serial=serial;
    }
    return p->bomb==actor && p->shell==shell ? p : NULL;
}

/* C66 can outlive the shot. Match the proven vector on this bomb
 * allocation, not the current occupant of the shot's slot. */
static int oso_rebound_expired(const OsoRebound *p,void *collider)
{
    return p->collider==collider && ((p->stage==OSO_RB_REAL && !oso_rebound_current(p)) ||
        (p->stage==OSO_RB_TYPE && p->replacing)); /* still the expired vector */
}

#ifdef OSO_COMBAT_H
static int oso_rebound_stale_write(HIE_tdstSuperObject *source,HIE_tdstSuperObject *target)
{
    MS_tdxHandleToStandardGame s;
    OsoRebound *p;
    int owner;
    if (!oso_rebound_root || !source || !oso_rebound_ready() ||
        !(p=oso_rebound_bomb(target)) || p->stage>=OSO_RB_RETURNING ||
        !(s=oso_std(source)) || s->otObjectFamilyType!=5 || s->otObjectModelType!=5 ||
        OSO_GRAPPLE_PHASE(source)!=2 || !oso_player_effect_source(source)) return 0;
    owner=oso_projectile_owner(source);
    if (owner<=0) return owner<0;
    return !oso_live_shooter(owner) || oso_direct_serial(source,
        s->otObjectPersonalType-C_AlwaysObjectType)<=oso_rebound_retired[owner-1];
}

static int oso_rebound_stale_read(HIE_tdstSuperObject *actor,void *collider)
{
    OsoRebound *p;
    if (!oso_rebound_root || !oso_rebound_ready() || !(p=oso_rebound_bomb(actor)) ||
        !oso_rebound_expired(p,collider)) return 0;
    /* Cond.c clears priority even on a veto. I3 is still incoming and
     * must be able to accept another counter on the next poll. */
    p->stage=0;
    return 1;
}
#endif

void oso_rebound_field(void *source,void *target,void *collider,unsigned previous,
                        unsigned priority,unsigned kind,int value)
{
    OsoRebound *p;
    MS_tdxHandleToStandardGame s;
    uint64_t shot;
    int owner,phase;
    if (!oso_rebound_ready() || !target || !collider) return;
    if (target==oso_rebound_shell.shell) oso_rebound_shell=(OsoRebound){0};
    if ((phase=oso_rebound_first(target))!=0) {
        p=oso_rebound_bomb(source);
        if (!p || p->shell!=target || p->stage!=OSO_RB_RETURNING) return;
        p->stage=OSO_RB_SPENT;
        /* Type 1 takes the dodge branch. Type 2 alone is the checked
         * damaging bomb write. Copy before KillPerso(Me) frees the slot. */
        if (previous || priority!=100 || kind!=OSO_RB_TYPE || value!=2 ||
            p->turned>=oso_rebound_frame || !oso_rebound_current(p)) return;
        oso_rebound_shell=*p;
        oso_rebound_shell.stage=OSO_RB_DELIVERED;
        oso_rebound_shell.phase=(unsigned)phase;
        oso_rebound_shell.collider=collider;
        oso_rebound_shell.delivered=oso_rebound_frame;
        return;
    }
    p=oso_rebound_bomb(target);
    if (!p || p->stage>=OSO_RB_RETURNING) return;
    /* Fix.sna flight writes type 0, vector[0], real[0] to the same DSG
     * result. Only a fresh triplet replacing a proven expired report may
     * restart at equal priority. Two living writers remain ambiguous. */
    s=source ? oso_std((HIE_tdstSuperObject *)source) : NULL;
    if (!s || s->otObjectFamilyType!=5 || s->otObjectModelType!=5 ||
        priority!=10 || value || (owner=oso_projectile_owner(source))<=0 ||
        !oso_live_shooter(owner) || OSO_GRAPPLE_PHASE((HIE_tdstSuperObject *)source)!=2 ||
        !(shot=oso_direct_serial(source,s->otObjectPersonalType-C_AlwaysObjectType))) {
        p->stage=0;
        return;
    }
    if (kind==OSO_RB_TYPE && ((!previous && !p->stage) ||
        (previous==10 && shot!=p->shot && oso_rebound_expired(p,collider)))) {
        p->written=oso_rebound_frame;
        p->replacing=previous==10;
        p->collider=collider;
        p->owner=(unsigned)owner;
        p->hero=oso_player_actor(owner);
        p->lease=oso_damage_lease(p->owner);
        p->shot=shot;
        p->stage=OSO_RB_TYPE;
    } else if (previous==10 && (kind==OSO_RB_VECTOR || kind==OSO_RB_REAL) &&
               p->stage==kind-1 && p->written==oso_rebound_frame &&
               p->collider==collider && p->shot==shot && p->owner==(unsigned)owner &&
               oso_rebound_current(p)) p->stage=kind;
    else p->stage=0;
}

void oso_rebound_consume(void *actor,void *collider,unsigned priority)
{
    OsoRebound *p=&oso_rebound_shell;
    if (!oso_rebound_ready() || !actor) return;
    if (p->shell==actor) {
        if (p->stage==OSO_RB_DELIVERED && p->collider==collider && priority==100 &&
            oso_rebound_frame-p->delivered<=1 && oso_rebound_current(p) &&
            p->phase==(unsigned)oso_rebound_first(actor)) {
            p->stage=OSO_RB_READ;
            p->read=oso_rebound_frame;
        } else *p=(OsoRebound){0};
    } else if ((p=oso_rebound_bomb(actor))!=NULL) {
        if (p->stage==OSO_RB_REAL && p->collider==collider && priority==10 &&
            oso_rebound_frame-p->written<=1 && oso_rebound_current(p)) {
            p->stage=OSO_RB_CONSUMED;
            p->turned=oso_rebound_frame;
        } else p->stage=OSO_RB_SPENT;
    }
}

void oso_rebound_get(void *actor,void *collider,unsigned kind,int value)
{
    OsoRebound *p=&oso_rebound_shell;
    if (!oso_rebound_ready() || !actor) return;
    if (p->shell==actor) {
        if (p->stage==OSO_RB_READ && p->read==oso_rebound_frame &&
            p->collider==collider && kind==OSO_RB_TYPE && value==2 &&
            p->phase==(unsigned)oso_rebound_first(actor) && oso_rebound_current(p))
            p->stage=OSO_RB_TYPED;
        else *p=(OsoRebound){0};
    } else if ((p=oso_rebound_bomb(actor))!=NULL) {
        /* The unique behavior-3 vector read follows DSG[21] := 1.
         * Neither the vector value nor the trajectory identifies a seat. */
        p->stage=p->stage==OSO_RB_CONSUMED && p->turned==oso_rebound_frame &&
            p->collider==collider && kind==OSO_RB_VECTOR && !value &&
            oso_rebound_current(p) ? OSO_RB_RETURNING : OSO_RB_SPENT;
    }
}

static int oso_rebound_damage(void *source,void *target,int subtract,unsigned value)
{
    OsoRebound p=oso_rebound_shell;
    if (!target || target!=p.shell) return 0;
    oso_rebound_shell=(OsoRebound){0};
    return oso_rebound_ready() && source==target && subtract && value==2 &&
        p.stage==OSO_RB_TYPED && p.read==oso_rebound_frame &&
        p.phase==(unsigned)oso_rebound_first(target) && oso_rebound_current(&p)
        ? (int)p.owner : 0;
}

#ifdef OSO_COMBAT_H
static int oso_rebound_begin(void *source,HIE_tdstSuperObject *actor,int subtract,
                             unsigned value,unsigned hp)
{
    OsoRebound p=oso_rebound_shell;
    int owner=oso_rebound_damage(source,actor,subtract,value);
    int token;
    if (!owner || hp<=2) return 0;
    token=oso_damage_token(actor,OSO_CAUSE_GENERATOR,(unsigned)owner);
    if (token<OSO_DAMAGE_BASE) return 0;
    oso_rebound_pending.proof=p;
    oso_rebound_pending.before=hp;
    oso_rebound_pending.token=token;
    return token;
}

/* Called after the normal one-use damage token has been validated. */
static int oso_rebound_end(HIE_tdstSuperObject *actor,int token,unsigned owner)
{
    const OsoRebound *p=&oso_rebound_pending.proof;
    MS_tdxHandleToStandardGame s;
    const char *path;
    FILE *f;
    if (token!=oso_rebound_pending.token) return 1;
    oso_rebound_pending.token=0;
    if (!owner || p->shell!=actor || p->owner!=owner ||
        !oso_rebound_ready() || p->read!=oso_rebound_frame ||
        p->phase!=(unsigned)oso_rebound_first(actor) || !oso_rebound_current(p) ||
        !(s=oso_std(actor)) || s->ucHitPoints+2u!=oso_rebound_pending.before) return 0;
    path=getenv("OSO_IMPACT_LOG");
    if (path && *path && (f=fopen(path,"ab"))!=NULL) {
        fprintf(f,"REBOUND %lu 20 %u %llu %llu %llu %lu %lu %lu %u %u %u\n",
                p->read,owner,(unsigned long long)p->lease,(unsigned long long)p->shot,
                (unsigned long long)p->serial,p->written,p->turned,p->delivered,
                p->phase,oso_rebound_pending.before,(unsigned)s->ucHitPoints);
        fclose(f);
    }
    return 1;
}
#endif
#endif
#else
#define oso_rebound_field(a,b,c,d,e,f,g) ((void)0)
#define oso_rebound_consume(a,b,c) ((void)0)
#define oso_rebound_get(a,b,c,d) ((void)0)
#define oso_rebound_tick() ((void)0)
#endif
#endif
