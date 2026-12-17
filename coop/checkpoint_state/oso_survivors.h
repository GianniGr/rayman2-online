#ifndef OSO_SURVIVORS_H
#define OSO_SURVIVORS_H

/* Host only, after P81. Neither this ticket nor its pointers leave GameEng.
 * The native map request switches modes during the AI traversal. There is
 * no subsequent playing-mode life tick on that frame. */
typedef struct {
    HIE_tdstSuperObject *actor;
    MS_tdxHandleToStandardGame st;
    unsigned long owner;
    uint64_t lease;
    OsoHealthRow recovery;
    int spectator;
} OsoExitSeat;

typedef struct {
    HIE_tdstSuperObject *world,*main;
    MS_tdxHandleToStandardGame fixed,razor;
    uint64_t epoch;
    unsigned active,dead,held;
    unsigned long step,tick;
    OsoExitSeat seat[4];
    OsoDeathProof poloc;
    char source[16];
    char next[sizeof g_stEngineStructure.szNextLevelName];
} OsoExitParty;
static OsoExitParty oso_exit_party;

static void oso_survivor_reset(void)
{
    oso_exit_party=(OsoExitParty){0};
}

static int oso_exit_same(const OsoExitSeat *s,unsigned i)
{
    return s->owner==oso_owner_id(i) && s->lease==oso_actor_generation(i+1) &&
           s->actor==oso_player_actor(i+1) && s->st==oso_std(s->actor);
}

static unsigned oso_exit_held(unsigned active)
{
    unsigned i,mask=0;
    for (i=0;i<4;i++) if (!(active & (1u<<i)) && oso_returns[i].owner &&
                          oso_returns[i].dead) mask|=1u<<i;
    return mask;
}

/* P1's fixed template stays registered while its owner is held. A Poloc
 * movie pauses respawn until Raycap. Keep only the witnessed life zero
 * for that handoff, never a wipe proof, a guest, or a new owner. */
static void oso_poloc_reservation(OsoExitParty *next,const OsoExitParty *old)
{
    const OsoDeathProof *d=old->poloc.captured ? &old->poloc : &oso_deaths[0];
    int held=(next->held&1u)!=0;
    if (!d->captured || !oso_returns[0].dead || oso_life.token ||
        (!held && (!(next->dead&1u) || !old->poloc.captured)) ||
        (_stricmp(next->source,"Poloc_10") && _stricmp(next->source,"Poloc_20") &&
         _stricmp(next->source,"Poloc_30") && _stricmp(next->source,"Poloc_40")) ||
        d->epoch!=next->epoch || d->world!=next->world || d->actor!=next->main ||
        d->st!=next->fixed || !d->row.owner || d->row.owner!=oso_owner_id(0) ||
        !d->lease || (!held && (oso_actor_generation(1)!=d->lease ||
                                oso_player_actor(1)!=d->actor)) ||
        (old->poloc.captured && (old->next[0] || next->step-old->step>1ul ||
                                 strcmp(next->source,old->source))) ||
        !oso_death_unchanged(d)) return;
    next->poloc=*d;
    if (!held) next->seat[0].recovery=d->row;
}

/* Only an authenticated arrival into an already locked scene is a new
 * spectator. The dead bit alone proves nothing, even with a zero timer.
 * Keep that classification across the terminal callback until placement. */
static void oso_survivor_sync(unsigned changed)
{
    OsoExitParty next={0};
    const OsoExitParty *old=&oso_exit_party;
    unsigned i;
    next.active=oso_active_roster();
    next.dead=oso_life.dead;
    next.held=oso_exit_held(next.active);
    if (!(next.dead|next.held) || (next.dead & ~next.active) || oso_new_deaths ||
        oso_life.pending!=OSO_CONTINUE || oso_life.recovery.id ||
        !(next.epoch=oso_health_context(0)) || oso_health_hub() || oso_health_bonus() ||
        strlen(g_stEngineStructure.szLevelName)>=sizeof next.source ||
        !(next.main=g_stEngineStructure.g_hMainActor) || !(next.fixed=oso_std(next.main))) {
        oso_survivor_reset();
        return;
    }
#ifdef OSO_DEATH_HEALTH
    next.razor=oso_std(oso_rf_adult(0,NULL));
#endif
    next.world=gp_stDynamicWorld;
    next.step=oso_sim;
    strcpy(next.source,g_stEngineStructure.szLevelName);
    for (i=0;i<4;i++) {
        unsigned bit=1u<<i;
        OsoExitSeat *s=next.seat+i;
        const OsoExitSeat *prev=old->seat+i;
        int zero;
        s->owner=oso_owner_id(i);
        s->actor=oso_player_actor(i+1);
        s->lease=oso_actor_generation(i+1);
        s->st=oso_std(s->actor);
        if (!(next.dead & bit) || !s->st || !s->lease) continue;
        if (oso_death_project(i,&s->recovery,&zero,!!next.razor)) continue;
        if (!(changed & bit)) {
            if (prev->spectator && !strcmp(next.source,old->source) &&
                next.epoch==old->epoch && next.world==old->world &&
                next.main==old->main && next.fixed==old->fixed && oso_exit_same(prev,i) &&
                !(oso_fresh_clones() & bit)) *s=*prev;
        } else if (oso_life.token && !(oso_life.participants & bit) &&
                   !oso_returns[i].dead && !oso_life.ticks[i]) {
            s->spectator=1;
        }
    }
    oso_poloc_reservation(&next,old);
    oso_exit_party=next;
}

/* No spectator gets a player row. If a newcomer occupies #1, witness
 * the template itself immediately before life zeroes it, after scripts.
 * A naked zero, an old return HP or a guest's health cannot seed it. */
static void oso_survivor_zero(void *actor)
{
    OsoExitParty *p=&oso_exit_party;
    OsoExitSeat *s=p->seat;
    unsigned char *table[3];
    if (!s->spectator || actor!=p->main || actor!=s->actor ||
        !(oso_life.dead&1u) || (oso_new_deaths&1u) || oso_sim!=p->step+1ul ||
        p->epoch!=oso_health_context(0) || p->world!=gp_stDynamicWorld ||
        !oso_exit_same(s,0) || !s->st->ucHitPoints) return;
    s->recovery.health=oso_health_fixed(table)==s->st ? oso_health_read(s->st) : (OsoHealth){0};
}

/* Called only on return from the guarded native ChangeMap[NoAutosave].
 * A forced QA request or a mode flag alone cannot arm the exception. */
#ifdef OSO_DEATH_HEALTH
static void oso_departure_requested(void *caller);
static HIE_tdstSuperObject *oso_departure_export(const char *target,unsigned long tick);
#endif
static void oso_survivor_request(void *caller)
{
    OsoExitParty *p=&oso_exit_party;
    const char *name=g_stEngineStructure.szNextLevelName;
#ifdef OSO_DEATH_HEALTH
    oso_departure_requested(caller);
#endif
    if (!p->epoch || !caller || p->step!=oso_sim || p->next[0] ||
        g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
        !memchr(name,0,sizeof p->next) || !*name) return;
    strcpy(p->next,name);
}

/* The world publisher supplies the global transition tick, not oso_sim. */
static void oso_survivor_clock(unsigned long tick)
{
    OsoExitParty *p=&oso_exit_party;
    if (!p->next[0]) return;
    if (p->tick || g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel)
        p->next[0]=0;
    else p->tick=tick;
}

static int oso_survivor_capture(OsoHealthTransfer *out,const char *target,unsigned long tick)
{
    const OsoExitParty *p=&oso_exit_party;
    OsoHealthTransfer data={0};
    unsigned char *table[3];
    unsigned i,alive;
    MS_tdxHandleToStandardGame fixed;
    HIE_tdstSuperObject *adult;
    size_t n;
    if (!p->next[0] && !oso_life.dead && !oso_exit_held(oso_active_roster())) {
#ifdef OSO_DEATH_HEALTH
        HIE_tdstSuperObject *rider=oso_departure_export(target,tick);
        if (rider) return oso_health_capture_for(out,rider);
#endif
        return oso_health_capture(out);
    }
    if (!out || !target || !tick || tick!=p->tick || !p->next[0] ||
        g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
        strncmp(p->next,g_stEngineStructure.szNextLevelName,sizeof p->next) ||
        !(n=strcspn(p->next,"$")) || strlen(target)!=n || strncmp(target,p->next,n) ||
        !_stricmp(target,g_stEngineStructure.szLevelName) || !_stricmp(target,"Menu") ||
        !p->epoch || p->epoch!=oso_health_context(1) || p->step!=oso_sim ||
        strcmp(p->source,g_stEngineStructure.szLevelName) || p->world!=gp_stDynamicWorld ||
        p->active!=oso_active_roster() || p->held!=oso_exit_held(p->active) ||
        p->dead!=oso_life.dead || oso_new_deaths || oso_life.pending!=OSO_CONTINUE ||
        oso_life.recovery.id || oso_life_waiting(&oso_life) ||
        oso_health_hub() || oso_health_bonus() || g_stEngineStructure.g_hNextMainActor ||
        p->main!=g_stEngineStructure.g_hMainActor || !(fixed=oso_health_registered(table))) return 0;
    adult=fixed->h_SuperObject;
#ifdef OSO_DEATH_HEALTH
    if (p->razor) {
        if (fixed!=p->razor || adult!=oso_rf_adult(tick,target) || oso_std(p->main)!=p->fixed ||
            oso_life.token ||
            (fixed->ucMiscFlags&GAM_C_DesactivateAtAll)) return 0;
    } else
#endif
    if (fixed!=p->fixed || adult!=p->main) return 0;
    alive=p->active & ~p->dead;
    if (!alive || alive!=oso_life_participants(&oso_life,alive)) return 0;
    data.epoch=p->epoch;
    data.fixed=oso_health_read(fixed);
    if (p->poloc.captured) {
        if (_stricmp(target,"Raycap") || p->poloc.row.owner!=oso_owner_id(0) ||
            !oso_returns[0].dead || oso_life.token) return 0;
        /* Keep the native final cap, limit and restart byte. No seat row
           for a held P1. A resumed P1 still passes the actor checks below. */
        if ((p->held&1u) && !data.fixed.h) data.fixed.h=p->poloc.row.health.h;
    } else if (!(p->dead&1u) && !oso_health_adult(adult,fixed,NULL)) return 0;
    for (i=0;i<4;i++) {
        unsigned bit=1u<<i;
        const OsoExitSeat *s=p->seat+i;
        const OsoHealthGuest *guest=oso_health_visit.guest+i;
        OsoHealthRow *row=data.row+i;
        if (!oso_exit_same(s,i)) return 0;
        if (!(p->active & bit)) {
            /* A vacant seat does not own the registered template. Carry
             * only the same held, observed guest data allowed by P78. */
            if (!s->owner || !i || oso_returns[i].dead || guest->row.owner!=s->owner) continue;
            if (guest->lease && !guest->observed) return 0;
            *row=guest->row;
        } else {
            if (!s->actor || !s->st || !s->lease || (!i && s->st!=fixed) ||
                oso_life_slot(s->actor)!=bit) return 0;
            if (p->dead & bit) {
                const OsoDeathProof *d=!i && p->poloc.captured ? &p->poloc : oso_deaths+i;
                if (!oso_health_shape(s->actor,s->st)) return 0;
                if (s->spectator && i) {
                    if (p->razor || oso_health_clone_shape(i,adult)!=s->st) return 0;
                    continue;
                }
#ifdef OSO_DEATH_HEALTH
                if (p->razor) {
                    if (s->spectator || d->finale!=adult ||
                        oso_death_finale(i,s->actor,adult)!=s->st) return 0;
                } else
#endif
                if (d->finale || oso_death_target(i,s->actor)!=s->st) return 0;
                /* P81 stays play-only. Match the exact still-captured
                 * proof to the row it returned in the last playing sync. */
                if (!s->spectator && (!d->captured || d->epoch!=p->epoch ||
                    d->world!=p->world || d->actor!=s->actor || d->st!=s->st ||
                    d->lease!=s->lease || d->row.owner!=s->owner ||
                    s->recovery.owner!=s->owner ||
                    memcmp(&d->row.health,&s->recovery.health,sizeof d->row.health))) return 0;
                if (!i) {
                    /* Script operands can explicitly address #1. Preserve
                     * final C/L/B (even B=0) and any actual positive H.
                     * Only the life-imposed zero needs projecting. */
                    if (!data.fixed.h) data.fixed.h=s->recovery.health.h;
                    if (s->spectator) continue;
                    row->health=data.fixed;
                } else {
                    if (!oso_death_unchanged(d)) return 0;
                    *row=s->recovery;
                }
            } else {
                if ((oso_fresh_clones() & bit) || (s->st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
                    (i && (oso_health_clone(i,adult,NULL)!=s->st ||
                           (guest->row.owner==s->owner && guest->lease!=s->lease)))) return 0;
                row->health=oso_health_read(s->st);
            }
            row->owner=(uint32_t)s->owner;
        }
        data.presence|=(uint8_t)bit;
    }
    return oso_health_finish_capture(out,&data);
}
#endif
