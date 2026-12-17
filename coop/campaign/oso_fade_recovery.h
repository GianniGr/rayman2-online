/* Included inside oso_morb_fade.h after oso_fade_paused. See the exact
 * hooks in buildlogs/p37-fade-integration.md. No request or hero writes. */
#ifndef OSO_FADE_RECOVERY_H
#define OSO_FADE_RECOVERY_H
#include "oso_driver_binding.h"
extern int oso_online_save_lock;
static void oso_fade_cancel(OsoFade *s);

enum OsoFadeLoss {
    FR_TRACKING, FR_UNCERTAIN, FR_ABSENT, FR_REPLACED, FR_SOCKET, FR_LEASE,
    FR_DEAD, FR_TERMINAL
};
typedef struct {
    /* Only controller fields of gate are populated. Never retain the lost
     * hero, its storage, the interpreter's copy or a saved HP receipt. */
    OsoFade gate;
    tdstEngineObject *object;
    MS_tdxHandleToStandardGame standard;
    MS_tdxHandleTo3dData draw;
    AI_tdstMind *mind;
    AI_tdstDsgMem *memory;
    void *model;
    AI_tdstScriptAI *script;
    AI_tdstNodeInterpret *init;
    AI_tdstActionTable *actions;
    AI_tdstActionTableEntry *entries;
    uint64_t serial,lease;
    unsigned long frame,owner,connection;
    unsigned seat,effect;
    enum OsoFadeLoss loss;
} OsoFadeRecovery;

static OsoFadeRecovery oso_fr[2];
static uint64_t oso_fr_serial[2];

static void oso_fr_forget(unsigned i)
{
    oso_fr[i]=(OsoFadeRecovery){0};
    ++oso_fr_serial[i];
}

static void oso_fr_reset(void)
{
    oso_fr_forget(0);
    oso_fr_forget(1);
}

static int oso_fr_permitted(void)
{
    return oso_cp_read_restore && !oso_cp_opening.stage && !oso_collect &&
        !oso_pending_finale && !oso_scripted_entry() && !oso_online_save_lock &&
        !oso_encounter_waiting();
}

/* A zero returned by oso_direct_connection cannot distinguish a vacant
 * socket from a stale presence file. Validate all nine fields together. */
static int oso_fr_snapshot(unsigned long generations[4])
{
    unsigned long owners[4];
    unsigned j;
    extern FILE *oso_open_driver_snapshot(void);
    FILE *f=oso_open_driver_snapshot();
    int ok;
    if (!f) return 0;
    for (j=0;j<4;j++) owners[j]=oso_owner_id(j);
    ok=oso_driver_binding(f,oso_active_roster(),owners,generations);
    return fclose(f)==0 && ok;
}

static int oso_fr_idle(AI_tdstIntelligence *ai)
{
    AI_tdstActionTable *a=ai->p_stActionTable;
    unsigned j;
    if (!a || a->ucNbEntries!=3 || !a->p_stEntry || a->ucNbEntriesUsed ||
        a->ucCurrentEntry || ai->p_stCurrentSchedule) return 0;
    for (j=0;j<3;j++)
        if (a->p_stEntry[j].bUsed || a->p_stEntry[j].p_stNode ||
            a->p_stEntry[j].ucNumRule) return 0;
    return 1;
}

/* ReinitComport clears every action entry, not just the current one. */
static int oso_fr_separate(const OsoFadeRecovery *r,AI_tdstIntelligence *ai)
{
    AI_tdstActionTable *a;
    uintptr_t x,y;
    if (!ai) return 1;
    if (ai==r->gate.ai || (a=ai->p_stActionTable)==r->actions) return 0;
    if (!a || !a->p_stEntry || !a->ucNbEntries) return 1;
    x=(uintptr_t)r->entries;
    y=(uintptr_t)a->p_stEntry;
    return x<=y ? y-x>=3*sizeof *r->entries : x-y>=a->ucNbEntries*sizeof *a->p_stEntry;
}

static int oso_fr_other(const OsoFadeRecovery *r,HIE_tdstSuperObject *so)
{
    AI_tdstMind *m;
    if (!so || so==r->gate.actor || !oso_std(so)) return 1;
    m=oso_fade_mind(HIE_fn_hGetSuperObjectObject(so));
    return !m || (m!=r->mind && oso_fr_separate(r,m->p_stIntelligence) &&
        oso_fr_separate(r,m->p_stReflex) &&
        (!m->p_stDsgMem || m->p_stDsgMem->p_cDsgMemBuffer!=r->gate.alpha));
}

/* Resolve through the current dynamic world before using a remembered AI.
 * The script is shared; the mutable intelligence and action table are not. */
static int oso_fr_controller(OsoFadeRecovery *r,unsigned i)
{
    OsoFade *g=&r->gate;
    AI_tdstIntelligence *ai=g->ai;
    HIE_tdstSuperObject *so;
    unsigned j;
    if (!r->serial || r->serial!=oso_fr_serial[i] || g->index!=i ||
        !oso_fade_controller(g,0) || oso_fade_index(g->actor)!=(int)i ||
        HIE_fn_hGetSuperObjectObject(g->actor)!=r->object || oso_std(g->actor)!=r->standard ||
        !r->draw || r->object->h_3dData!=r->draw || oso_fade_mind(r->object)!=r->mind ||
        !r->model || r->mind->p_stAIModel!=r->model || r->mind->p_stDsgMem!=r->memory ||
        *ai->p_p_stScriptAI!=r->script ||
        g->table->p_stRules->p_stNodeInterpret!=r->init ||
        (uintptr_t)ai->ulNoComportInit!=(uintptr_t)g->table ||
        ai->p_stPrevComport!=g->table+1 || ai->p_stCurrentComport!=g->table+2 ||
        r->script->ucActionTableNbEntry!=3 || ai->p_stActionTable!=r->actions ||
        !r->actions || r->actions->p_stEntry!=r->entries || !oso_fr_idle(ai)) return 0;
    for (so=g->world->hFirstElementDyn;so;so=so->hNextBrotherDyn)
        if (!oso_fr_other(r,so)) return 0;
    if (!oso_fr_other(r,g->main)) return 0;
    for (j=1;j<=4;j++) if (!oso_fr_other(r,oso_player_actor(j))) return 0;
    return 1;
}

/* Called only on the adapter's witnessed I2 -> I3 edge. */
static void oso_fr_edge(OsoFade *s)
{
    unsigned i=(unsigned)(s-oso_fades);
    OsoFadeRecovery *r=oso_fr+i;
    OsoFade *g=&r->gate;
    oso_fr_forget(i);
    if (s->index!=i || !s->displayed || !s->seat || s->seat>4 || !oso_fr_permitted() ||
        !s->owner || !s->connection || !s->lease || !oso_fade_controller(s,0)) return;
    g->index=i;
    g->actor=s->actor;
    g->world=s->world;
    g->main=s->main;
    g->submap=s->submap;
    g->ai=s->ai;
    g->table=s->table;
    g->entry=s->entry;
    g->plane=s->plane;
    g->alpha=s->alpha;
    r->object=HIE_fn_hGetSuperObjectObject(g->actor);
    r->standard=oso_std(g->actor);
    r->draw=r->object->h_3dData;
    r->mind=oso_fade_mind(r->object);
    r->memory=r->mind->p_stDsgMem;
    r->model=r->mind->p_stAIModel;
    r->script=*g->ai->p_p_stScriptAI;
    r->init=g->table->p_stRules->p_stNodeInterpret;
    r->actions=g->ai->p_stActionTable;
    r->entries=r->actions ? r->actions->p_stEntry : NULL;
    r->serial=oso_fr_serial[i];
    r->seat=s->seat;
    r->owner=s->owner;
    r->lease=s->lease;
    r->connection=s->connection;
    if (!oso_fr_controller(r,i)) oso_fr_forget(i);
    /* Once two displays overlap, equality of the last alpha no longer
     * proves which one wrote it, even after the first pin is gone. */
    if (oso_fades[1-i].hero==s->hero) s->displayed=oso_fades[1-i].displayed=0;
}

/* I3[20] follows the transparency setter; [30] follows the DSG16
 * assignment. Record the furthest observed effect, not the current alpha. */
static void oso_fr_effect(OsoFade *s,unsigned at)
{
    OsoFadeRecovery *r=oso_fr+(s-oso_fades);
    if (r->serial && at>r->effect) r->effect=at;
}

/* The procedure can be short-circuited by an earlier guard. Once the
 * interpreter returns from node 35 without visiting our pre-setter hook,
 * the outcome is unproven, even if a disconnect is noticed at node 39. */
static void oso_fr_after_save(OsoFadeRun *run)
{
    unsigned i=(unsigned)(run->pin-oso_fades);
    /* A loss already latched inside the pre-setter guard proves that
     * the guard vetoed the write. Only an untouched ticket is ambiguous. */
    if (!run->entering && run->previous==35 && oso_fr[i].serial && !oso_fr[i].loss)
        oso_fr_forget(i);
}

static enum OsoFadeLoss oso_fr_loss(const OsoFadeRecovery *r,unsigned long generation)
{
    unsigned seat=r->seat,bit=1u<<(seat-1);
    uint64_t lease;
    if (!(oso_active_roster()&bit)) return FR_ABSENT;
    if (oso_owner_id(seat-1)!=r->owner) return FR_REPLACED;
    if (generation!=r->connection) return FR_SOCKET;
    lease=oso_actor_generation(seat);
    if (lease && lease!=r->lease) return FR_LEASE;
    if (lease==r->lease && (oso_campaign_deaths()&bit)) return FR_DEAD;
    return FR_TRACKING;
}

/* Polling precedes presence sync. A skew there suspends judgment until
 * sync; an actual command never gets that exception. No failed read is a
 * loss receipt. Pointer mismatch or ineligibility alone is not one either. */
static int oso_fr_watch(OsoFade *s,int polling)
{
    unsigned i=(unsigned)(s-oso_fades);
    OsoFadeRecovery *r=oso_fr+i;
    unsigned long generations[4];
    int valid,live;
    enum OsoFadeLoss loss;
    if (!s->seat || s->seat>4 || s->index!=i || r->loss) return 0;
    valid=oso_fr_snapshot(generations);
    live=oso_fade_live(s);
    if (live && (valid ? generations[s->seat-1]==s->connection : polling)) return 1;
    s->displayed=0; /* no cleanup on an uncertain or retired hero */
    if (!r->serial || !oso_fr_permitted() || s->actor!=r->gate.actor || s->ai!=r->gate.ai ||
        s->seat!=r->seat || s->owner!=r->owner || s->lease!=r->lease ||
        s->connection!=r->connection || !oso_fr_controller(r,i)) return 0;
    loss=valid ? oso_fr_loss(r,generations[s->seat-1]) : FR_UNCERTAIN;
    if (!loss && oso_fade_body(s,s->seat,1u<<(s->seat-1),0) &&
        oso_hero_terminal(s->hero)) loss=FR_TERMINAL;
    if (loss) {
        r->loss=loss;
        r->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    }
    return 0;
}

/* Cancellation can also mean a malformed rule, unowned I3 or veto.
 * Preserve only the first revocation of the matching live pin. */
static void oso_fr_cancel(OsoFade *s)
{
    unsigned i=(unsigned)(s-oso_fades);
    OsoFadeRecovery *r=oso_fr+i;
    if (!r->loss || !s->seat || s->actor!=r->gate.actor) oso_fr_forget(i);
    if (s->displayed && oso_fades[1-i].hero==s->hero) s->displayed=oso_fades[1-i].displayed=0;
}

static int oso_fr_wait(unsigned i,HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                       AI_tdstNodeInterpret *tree)
{
    OsoFadeRecovery *r=oso_fr+i;
    if (!r->loss) return 0;
    if (r->gate.actor==actor && r->gate.ai==ai && r->gate.plane==tree &&
        oso_fr_controller(r,i)) return 1;
    oso_fr_forget(i);
    return 0;
}

/* The post-sync hook can be skipped entirely on wipe/reconnect frames. */
static void oso_fr_poll(void)
{
    unsigned i;
    for (i=0;i<2;i++)
        if (oso_fr[i].loss && (!oso_fr_permitted() || !oso_fr_controller(oso_fr+i,i)))
            oso_fr_forget(i);
}

/* Sole mutation site. GameEng.c outside AI, after presence/life sync and
 * checkpoint preview, before the first dynamic hierarchy evaluation. */
static void oso_fr_sync(void)
{
    unsigned i;
    if (oso_morb_fade_running || oso_fade_run) return;
    for (i=0;i<2;i++) {
        OsoFadeRecovery *r=oso_fr+i;
        OsoFade *s=oso_fades+i;
        AI_tdstIntelligence *ai;
        unsigned long generations[4];
        unsigned seat,live;
        if (s->seat && (!oso_fade_controller(s,0) || !oso_fr_watch(s,0))) oso_fade_cancel(s);
        if (!r->loss) continue;
        if (s->seat || !oso_fr_controller(r,i) || !oso_fr_permitted()) {
            oso_fr_forget(i);
            continue;
        }
        if (!oso_fr_snapshot(generations)) continue;
        if (r->loss==FR_UNCERTAIN) {
            r->loss=oso_fr_loss(r,generations[r->seat-1]);
            if (!r->loss) { oso_fr_forget(i); continue; }
            r->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        }
        if (oso_fade_paused() || r->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber ||
            ((r->standard->ulCustomBits&GAM_C_CustBitNoAIWhenTooFar) &&
             fn_bStandardGameIsTooFar(r->standard))) continue;
        live=oso_campaign_live(1)&~oso_fresh_clones();
        for (seat=1;seat<=4;seat++) {
            OsoFade candidate=r->gate;
            if (generations[seat-1] && oso_fade_body(&candidate,seat,live,1)) break;
        }
        if (seat>4) continue;
        ai=r->gate.ai;
        {
            AI_tdstComport *init=r->gate.table;
            HIE_tdstSuperObject *actor=r->gate.actor;
            int reason=(int)r->loss;
            oso_fr_forget(i);
            fn_vReinitComport(ai);
            oso_ai_observe(actor,1,"MORB_FADE_REARM",
                ai->p_stCurrentComport==init && ai->p_stPrevComport==init &&
                oso_fr_idle(ai) ? reason : -reason);
        }
    }
}
#endif
