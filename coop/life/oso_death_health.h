#ifndef OSO_DEATH_HEALTH_H
#define OSO_DEATH_HEALTH_H

/* Host GameEng.c, after oso_health_actors.h. See buildlogs/p81-death.md.
 * The script proves who died; the first life zero after AI proves how.
 * Pointers below are visit-local identity checks, never save data. */
#ifndef OSO_DEATH_HEALTH_FIXTURE
#include "AI/AI_Struc.h"
#include "AI/StrIntel.h"
#endif
extern AI_tdstNodeInterpret *g_p_stTreeMacro;
/* Defined later in GameEng.c by oso_water_school.h. */
static int oso_water_rumble(AI_tdstNodeInterpret *node,int frequency,int power);

typedef struct {
    HIE_tdstSuperObject *world,*actor;
    MS_tdxHandleToStandardGame st;
    uint64_t epoch,lease;
    unsigned long marked;
    OsoHealthRow row;
    int captured,zero;
#ifdef OSO_DEATH_HEALTH
    int from_i24;
#endif
    HIE_tdstSuperObject *finale; /* export-only pin; never a wipe or respawn */
} OsoDeathProof;
static OsoDeathProof oso_deaths[4];

#ifdef OSO_CHECKPOINT_H
static void oso_retry_death_reset(void);
#endif
static void oso_death_reset(void)
{
    memset(oso_deaths,0,sizeof oso_deaths);
#ifdef OSO_CHECKPOINT_H
    oso_retry_death_reset();
#endif

}

/* P78's live-adult lookup deliberately rejects terminal AI and H=0.
 * Require the active fixed main and, for guests, its actual Always slot.
 * Neither a staged adult nor the current vehicle is a health source. */
static MS_tdxHandleToStandardGame oso_death_target(unsigned i,void *actor)
{
    HIE_tdstSuperObject *so=oso_player_actor(i+1),*main=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st,base;
    unsigned long rank;
#ifdef OSO_MANUAL_BOARD
    if (!i && oso_manual_zero(actor)) return oso_deaths[0].st;
#endif
    if (!so || actor!=so || !main || g_stEngineStructure.g_hNextMainActor ||
        !(oso_life.roster & (1u<<i)) || (oso_fresh_clones() & (1u<<i)) ||
        !oso_actor_generation(i+1) ||
        /* Rhop's crash can issue the same M58 from #1 after handback. */
        !_stricmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        oso_health_hub() || oso_health_bonus() || oso_bonus_shared_runner() ||
        oso_shell_active() || oso_ski_active() || oso_mine_active() ||
        oso_shell_staged(so) || oso_ski_staged(so) || oso_mine_staged(so) ||
        oso_bonus_stage(so) || !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld ||
        HIE_fn_SO_bIsSuperimposed(so) || !(base=oso_std(main)) || base->h_SuperObject!=main ||
        base->otObjectPersonalType || base->otObjectFamilyType || base->otObjectModelType ||
        !(base->ulCustomBits&GAM_C_CustBitRayman) || (base->ucMiscFlags&GAM_C_Always) ||
        base->ucSaveHitPointsMax!=30 ||
        !(st=oso_std(so)) || st->h_SuperObject!=so || st->otObjectFamilyType ||
        st->otObjectModelType || !(st->ulCustomBits&GAM_C_CustBitRayman) ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        st->ucSaveHitPointsMax!=30) return NULL;
    if (!i) return so==main ? st : NULL;
    if ((oso_active_roster()&1u) && oso_player_actor(1)!=main) return NULL;
    if (!(st->ucMiscFlags&GAM_C_Always) || st->otObjectPersonalType<C_AlwaysObjectType)
        return NULL;
    rank=(unsigned long)st->otObjectPersonalType-C_AlwaysObjectType;
    if (rank>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        &g_stAlways.d_stAlwaysSuperObject[rank]!=so || !g_stAlways.d_hAlwaysGenerator ||
        g_stAlways.d_hAlwaysGenerator[rank]!=main) return NULL;
    return st;
}

/* Fixed PC Rayman, rule 1. P79/P92 in I15 precede further HP operations;
 * I22/I24 call M7 and I45 calls M58. The opcode is not the HP test. */
static int oso_death_source(HIE_tdstSuperObject *so,int placement)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *scripts;
    AI_tdstComport *actions,*current;
    AI_tdstNodeInterpret *root;
    if ((!placement && !oso_death_script) || !obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || ai!=g_p_stIntelligence ||
        ucIsInSchedule || g_ucNRule!=1 || !ai->p_p_stScriptAI ||
        !(scripts=*ai->p_p_stScriptAI) || scripts->ulNbComport!=46 ||
        !(actions=scripts->p_stComport) || !(current=ai->p_stCurrentComport) ||
        (current!=actions+14 && current!=actions+21 && current!=actions+23 && current!=actions+44) ||
        current->ucNbRules!=1 || !current->p_stRules ||
        !(root=current->p_stRules[0].p_stNodeInterpret)) return 0;
    if (current==actions+14) return !g_ucIsInMacro;
    if (g_ucIsInMacro!=1) return 0;
    /* The PC loader can insert four rumble nodes before I22's M7. */
    return (current==actions+21 && g_p_stTreeMacro==root+(oso_water_rumble(root+30,45,2) ? 36 : 32)) ||
           (current==actions+23 && g_p_stTreeMacro==root+41) ||
           (placement && current==actions+44 && g_p_stTreeMacro==root+27);
}

#ifdef OSO_CHECKPOINT_H
/* The next publication tick can differ from base + sim during a held
 * opening. Use the same clock as checkpoint capture, without advancing it. */
static unsigned long oso_cp_publish_key(void);
static FILE *oso_cp_file(const char *name,const char *mode);
static FILE *oso_health_receipts(void)
{
    const char *opt=getenv("OSO_HEALTH_RECEIPTS"),*dir;
    if (!opt || strcmp(opt,"1") || !getenv("R2_REGRESS_OUT") || oso_seat()) return NULL;
    dir=getenv("OSO_DIR");
    return dir && *dir ? oso_cp_file("health-receipts.log","ab") : NULL;
}

static void oso_health_receipt_id(FILE *out,const char *phase,unsigned seat,
                                  unsigned long owner,uint64_t lease,MS_tdxHandleToStandardGame st)
{
    fprintf(out,"OHR1 %s %s %lu %lu %u %lu %llu %lu ",phase,
            g_stEngineStructure.szLevelName,oso_sim,oso_cp_publish_key(),seat,owner,
            (unsigned long long)lease,(unsigned long)st->otObjectPersonalType+1ul);
}

/* Only inspect the interpreter in the validated synchronous mark. Its
 * caller and macro root are no longer current at the post-AI sample. */
static void oso_death_receipt(unsigned i,const OsoDeathProof *p,int placement)
{
    FILE *out=oso_health_receipts();
    if (out) {
        AI_tdstIntelligence *ai=g_p_stIntelligence;
        AI_tdstComport *current=ai->p_stCurrentComport,*actions=(*ai->p_p_stScriptAI)->p_stComport;
        unsigned behavior=1u+(unsigned)(current-actions);
        unsigned site=g_ucIsInMacro ?
            (unsigned)(g_p_stTreeMacro-current->p_stRules[0].p_stNodeInterpret) : 0;
        oso_health_receipt_id(out,"MARK",i+1,p->row.owner,p->lease,p->st);
        fprintf(out,"I%u %u M%u %u P%u\n",behavior,(unsigned)g_ucNRule,
                !site ? 0u : behavior==45 ? 58u : 7u,site,placement ? 92u : 79u);
        fclose(out);
    }
}
#endif

#ifdef OSO_DEATH_HEALTH
static HIE_tdstSuperObject *oso_rf_adult(unsigned long tick,const char *target);

/* Preserve the same synchronous death-source and first-zero checks on
 * Rhop. An installed vehicle cannot supply any of the four health bytes. */
static MS_tdxHandleToStandardGame oso_death_finale(unsigned i,void *actor,HIE_tdstSuperObject *ray)
{
    unsigned char *table[3];
    MS_tdxHandleToStandardGame fixed=oso_health_registered(table);
    if (!fixed || fixed->h_SuperObject!=ray || !actor || actor!=oso_player_actor(i+1) ||
        !(oso_life.roster&(1u<<i)) || (oso_fresh_clones()&(1u<<i)) ||
        !oso_actor_generation(i+1) || (fixed->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        ((oso_active_roster()&1u) && oso_player_actor(1)!=ray)) return NULL;
    return i ? oso_health_clone_shape(i,ray) : actor==ray ? fixed : NULL;
}
#endif

static void oso_death_mark(unsigned i,void *actor,int placement)
{
    OsoDeathProof p={0};
    if (i>=4 || ((oso_life.dead|oso_new_deaths)&(1u<<i))) return;
    oso_deaths[i]=p;
    if (!(p.epoch=oso_health_context(0))) return;
#ifdef OSO_DEATH_HEALTH
    if ((p.finale=oso_rf_adult(0,NULL))!=NULL)
        p.st=oso_death_finale(i,actor,p.finale);
    else
#endif
        p.st=oso_death_target(i,actor);
    if (!p.st || !oso_death_source(actor,placement)) return;
#ifdef OSO_DEATH_HEALTH
    /* The synchronous source check above proved rule 1 and M7 at node 41
       for I24. Keep that fact on the existing per-lease proof. */
    p.from_i24=g_p_stIntelligence->p_stCurrentComport==
               (AI_tdstComport *)(*g_p_stIntelligence->p_p_stScriptAI)->p_stComport+23;
#endif
    p.row.owner=(uint32_t)oso_owner_id(i);
    p.world=gp_stDynamicWorld;
    p.actor=actor;
    p.lease=oso_actor_generation(i+1);
    p.marked=oso_sim;
    oso_deaths[i]=p;
#ifdef OSO_CHECKPOINT_H
    if (!p.finale) oso_death_receipt(i,&p,placement);
#endif
}

static int oso_death_bound(unsigned i,const OsoDeathProof *p)
{
    /* An already marked final casualty can be zeroed after ChangeMap in
     * the same AI step. Only the complete party loss may cross that mode
     * boundary. New proof still requires playing mode in oso_death_mark. */
    int total=oso_life.roster && (oso_life.dead|oso_new_deaths)==oso_life.roster;
    if (!p->epoch || p->world!=gp_stDynamicWorld || p->row.owner!=oso_owner_id(i) ||
        p->lease!=oso_actor_generation(i+1) || p->actor!=oso_player_actor(i+1) ||
        p->epoch!=oso_health_context(total)) return 0;
#ifdef OSO_DEATH_HEALTH
    if (p->finale)
        return p->finale==oso_rf_adult(0,NULL) && p->st==oso_death_finale(i,p->actor,p->finale);
#endif
#ifdef OSO_ASTRO_SURVIVOR
    if (!i && p==oso_deaths && oso_astro_zero(p->actor)) return 1;
#endif
#ifdef OSO_MANUAL_CRASH
    if (!i && p==oso_deaths && oso_manual_crash_zero(p->actor)) return 1;
#endif
    return p->st==oso_death_target(i,p->actor);
}

/* Clear even on a short absence. A replacement in the same pool slot is
 * not the dead actor; a spectator admitted during a fight has no proof. */
static void oso_death_sync(void)
{
    unsigned i;
    for (i=0;i<4;i++) if (oso_deaths[i].epoch &&
        (!((oso_life.dead|oso_new_deaths)&(1u<<i)) || !oso_death_bound(i,&oso_deaths[i])))
        oso_deaths[i]=(OsoDeathProof){0};
}

static int oso_death_unchanged(const OsoDeathProof *p)
{
    OsoHealth live=oso_health_read(p->st);
    return !live.h && live.c==p->row.health.c && live.l==p->row.health.l &&
           live.b==p->row.health.b;
}

/* Immediately before life forces H=0, including subsequent dead frames.
 * Never classify a previous life zero as damage or undo a later setter. */
#ifdef OSO_CHECKPOINT_H
static void oso_retry_zero(unsigned,void *);
#endif
static void oso_death_zero(unsigned i,void *actor)
{
    OsoDeathProof *p;
    OsoHealth hp;
    unsigned bit;
    if (i>=4) return;
#ifdef OSO_CHECKPOINT_H
    oso_retry_zero(i,actor);
#endif
    p=&oso_deaths[i];
    if (!p->epoch) return;
    bit=1u<<i;
    if (actor!=p->actor || !oso_death_bound(i,p)) goto discard;
    if (p->captured) {
        if (!(oso_life.dead&bit) || !oso_death_unchanged(p)) goto discard;
        return;
    }
    if (!(oso_new_deaths&bit) || (oso_life.dead&bit) || oso_sim!=p->marked+1ul)
        goto discard;
    hp=oso_health_read(p->st);
    p->zero=!hp.h;
    p->row.health=hp;
    if (p->zero) p->row.health.h=hp.b;
    if (!oso_health_valid(&p->row.health)) goto discard;
    p->captured=1;
    if (p->finale) return; /* No general death-health receipt for export-only proof. */
    oso_health_trace(p->zero ? "DEATH_ZERO" : "DEATH_POSITIVE",i+1,p->row.owner,&hp);
#ifdef OSO_CHECKPOINT_H
    {
        FILE *out=oso_health_receipts();
        if (out) {
            oso_health_receipt_id(out,"RAW",i+1,p->row.owner,p->lease,p->st);
            fprintf(out,"%u %u %u %u\n",hp.h,hp.c,hp.l,hp.b);
            fclose(out);
        }
    }
#endif
    return;
discard:
    *p=(OsoDeathProof){0};
}

/* Project a verified restart row without touching the actor or consuming
 * evidence. The flag distinguishes a real zero even if positive H==B. */
static int oso_death_project(unsigned i,OsoHealthRow *out,int *zero_hp,int departure)
{
    const OsoDeathProof *p;
    if (i>=4 || !out || !zero_hp || !(oso_life.dead&(1u<<i)) ||
        (oso_new_deaths&(1u<<i))) return 0;
    p=&oso_deaths[i];
    if ((!departure && p->finale) || !p->captured || !oso_death_bound(i,p) ||
        !oso_death_unchanged(p)) return 0;
    *out=p->row;
    *zero_hp=p->zero;
    return 1;
}

static int oso_death_row(unsigned i,OsoHealthRow *out,int *zero_hp)
{
    return oso_death_project(i,out,zero_hp,0);
}

#ifdef OSO_DEATH_HEALTH
static int oso_cask_fall_proven(unsigned i,void *actor)
{
    OsoHealthRow row;
    int zero;
    return i>0 && i<4 && !_stricmp(g_stEngineStructure.szLevelName,"Cask_30") &&
           oso_deaths[i].from_i24 && oso_deaths[i].actor==actor &&
           oso_death_row(i,&row,&zero) && !zero;
}
#endif

static int oso_death_wipe(OsoHealthRow out[4],unsigned *zero_mask)
{
    OsoHealthRow rows[4]={0};
    unsigned i,mask=0,active=oso_active_roster();
    int zero;
    if (!out || !zero_mask || oso_seat() || !active || active>15 || active!=oso_life.dead ||
        oso_new_deaths || oso_life.pending!=OSO_CONTINUE || !oso_life_wiped()) return 0;
    for (i=0;i<4;i++) if (active&(1u<<i)) {
        if (!oso_death_row(i,&rows[i],&zero)) return 0;
        if (zero) mask|=1u<<i;
    }
    memcpy(out,rows,sizeof rows);
    *zero_mask=mask;
    return 1;
}

/* Only in the synchronous success arm after placement, behavior recovery
 * and old contact removal. Check the same transaction life will commit.
 * B is still the measured native byte. Only H needs an actor write. */
static int oso_death_respawn(unsigned i,void *actor,OsoDecision d)
{
    OsoHealthRow row;
    int zero;
    if (i>=4 || d.action!=OSO_RESPAWN_NEXT_TO_SURVIVOR || d.action!=oso_life.pending ||
        !d.generation || d.generation!=oso_life.generation || d.dead!=(1u<<i) ||
        d.dead!=oso_life.issued_dead || !d.follow || (d.follow & (d.follow-1u)) ||
        !(d.follow & oso_life.roster & ~(oso_life.dead|oso_new_deaths)) ||
        oso_life.ticks[i] || oso_life.token || oso_life.clock_paused ||
        actor!=oso_player_actor(i+1) || !oso_death_row(i,&row,&zero)) return 0;
    fn_vStandardGameSetHitPoints(oso_deaths[i].st,row.health.h);
    oso_returns[i].hp=row.health.h;
    oso_returns[i].returning=0;
    /* P78 retires live samples while dead. Re-arm only this verified lease
     * for the next post-step observation, never replay the old entry HP. */
    if (i && oso_health_visit.epoch) {
        OsoHealthGuest guest={0};
        guest.row=row;
        guest.lease=oso_deaths[i].lease;
        guest.bound=oso_sim;
        oso_health_visit.guest[i]=guest;
    }
    oso_deaths[i]=(OsoDeathProof){0};
    oso_health_trace(zero ? "RESTART" : "PLACEMENT",i+1,row.owner,&row.health);
    return 1;
}
#endif
