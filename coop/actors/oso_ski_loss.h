/* Host director, after oso_ski_ride.h's implementation. PC Ski_10/60.
 * Procedur.c: after SetMainActor queues its evaluated target and calls
 * oso_ski_swap(caller), call oso_ski_loss_swap(caller,p_stTree).
 * Feed oso_ski_loss_edge alongside oso_ski_edge; reset on visit teardown.
 * Only at eProc_PlayerIsDead, query oso_ski_native_loss(caller,p_stTree)
 * synchronously. Zero always falls through to oso_life_notify(caller).
 * One identifies a native controller event, not a seat number or a death
 * mask. Life owns the response. Only Ski_10 also consumes Ray's M7 placement via oso_ski_bank_loss.
 */
#ifndef OSO_SKI_LOSS_H
#define OSO_SKI_LOSS_H

typedef struct {
    HIE_tdstSuperObject *world,*hero,*serpent,*skier,*holder;
    HIE_tdstSuperObject *passenger[4];
    uint64_t session,revision,lease;
    unsigned long owner,swap;
    unsigned seat;
    uint32_t start;
    int timed,fall,notified;
} OsoSkiLoss;
static OsoSkiLoss oso_ski_loss;

static void oso_ski_loss_reset(void)
{
    oso_ski_loss=(OsoSkiLoss){0};
}

static HIE_tdstSuperObject *oso_ski_loss_holder(unsigned seat)
{
    HIE_tdstSuperObject *actor=oso_player_actor(seat);
    MS_tdxHandleToStandardGame st=actor ? oso_std(actor) : NULL;
    return st && st->h_SuperObject==actor && !st->otObjectFamilyType &&
        !st->otObjectModelType ? actor : NULL;
}

/* Re-find the two fixed instances before following the ride's links.
 * A PersoRef names an engine object; DSG3 and DSG0 name hierarchy nodes. */
static int oso_ski_loss_context(void)
{
    OsoSkiRide *s=&oso_ski;
    HIE_tdstSuperObject *so;
    unsigned found=0;
    const char *map=getenv("OSO_EXPECT_MAP");
    int first=s->profile==10;
    if ((!first && s->profile!=60) || !map ||
        !oso_director_map_equal(map,first ? "Ski_10" : "Ski_60") ||
        !oso_ski_bound() || !oso_visit_started || oso_stage==OSO_ENCOUNTER_DEFEATED ||
        oso_life_wiped() || oso_party_paused() || oso_reconnecting() || oso_encounter_waiting() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_scene_active() || oso_control_sequence() ||
        !oso_world_required() || oso_world_preview.active) return 0;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        const char *name;
        unsigned bit;
        if (!st || (st->otObjectPersonalType!=(first ? 26 : 35) && st->otObjectPersonalType!=(first ? 20 : 36))) continue;
        bit=st->otObjectPersonalType==(first ? 26 : 35) ? 1u : 2u;
        if ((found&bit) || so->hFatherDyn!=gp_stDynamicWorld ||
            so!=(bit==1 ? s->skier : s->serpent) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(st->otObjectPersonalType)) ||
            strcmp(name,bit==1 ? "MIC_Ski_Rayman" : "MIC_Ski_Serpent")) return 0;
        found|=bit;
    }
    return found==3 && (oso_std(s->serpent)->ucMiscFlags&GAM_C_Active) &&
        oso_ski_link()==11;
}

/* Both sites are inline rule 2 of 2. Context has already validated the
 * brain, table, behavior, DSG size and live reciprocal actor pointers. */
static AI_tdstNodeInterpret *oso_ski_loss_rule(HIE_tdstSuperObject *so,int serpent)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind=obj->h_Brain->p_stMind;
    AI_tdstIntelligence *ai=mind->p_stIntelligence;
    AI_tdstComport *c=(*ai->p_p_stScriptAI)->p_stComport;
    AI_tdstComport *current=c+(serpent ? 2 : 10);
    if (g_p_stIntelligence!=ai || ucIsInSchedule || g_ucIsInMacro || g_ucNRule!=2 ||
        ai->p_stCurrentComport!=current || (serpent && ai->p_stPrevComport!=c+4) ||
        current->ucNbRules!=2 || !current->p_stRules) return NULL;
    return current->p_stRules[1].p_stNodeInterpret;
}

#define OSO_SKI_NODE(n,t,d,v) ((n).eType==(t) && (n).ucDepth==(d) && (n).uParam.lValue==(v))

/* #27/#36 I11 rule 2, 0xdbef3 / 0xbb7bb. Do not arm from the common I10
 * destination, the I9 macro, or the successful I14 handback. */
void oso_ski_loss_swap(void *caller,void *next)
{
    OsoSkiRide *s=&oso_ski;
    OsoSkiLoss *p=&oso_ski_loss;
    AI_tdstNodeInterpret *n;
    unsigned live,i=s->pilot-1;
    oso_ski_loss_reset();
    if (s->phase!=OSO_SKI_RETURN || !caller || caller!=s->skier || i>=4 ||
        caller!=g_stEngineStructure.g_hMainActor || s->hero!=g_stEngineStructure.g_hNextMainActor ||
        !oso_ski_loss_context() || !(oso_std(s->skier)->ucMiscFlags&GAM_C_Active) ||
        !s->ticket || s->ticket!=s->native->tick ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        oso_ski_snapshot_pilot()!=s->pilot || oso_ski_rule(s->hero,46)!=11 ||
        !(n=oso_ski_loss_rule(s->skier,0)) || next!=n+12 ||
        !OSO_SKI_NODE(n[10],E_ti_Procedure,1,eProc_SetMainActor) ||
        n[11].eType!=E_ti_PersoRef || n[11].ucDepth!=2 ||
        n[11].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->hero) ||
        !OSO_SKI_NODE(n[12],E_ti_Procedure,1,eProc_FixePositionPerso) ||
        n[13].eType!=E_ti_PersoRef || n[13].ucDepth!=2 ||
        n[13].uParam.p_stEngObjValue!=n[11].uParam.p_stEngObjValue ||
        !OSO_SKI_NODE(n[14],E_ti_Field,2,eField_Position)) return;
    p->holder=oso_ski_loss_holder(s->pilot);
    if (!p->holder || !oso_std(p->holder)->ucHitPoints) return;
    p->world=s->world;
    p->hero=s->hero;
    p->serpent=s->serpent;
    p->skier=s->skier;
    p->swap=s->frame;
    p->session=s->session;
    p->revision=s->revision;
    p->seat=s->pilot;
    p->owner=s->owner[i];
    p->lease=s->lease[i];
    /* A successful handback or a late arrival cannot supply this proof.
     * Snapshot only other live guests bound since the boarding edge. */
    live=oso_campaign_live(0);
    for (unsigned j=1;j<4;j++) if (j!=i && oso_ski_alive(j,live))
        p->passenger[j]=oso_ski_loss_holder(j+1);
    oso_ai_observe(caller,2,"SKI_LOSS_SWAP",(int)p->seat);
}

/* During LANDING no more driver tickets are issued, so vacant retains
 * every absence. A disconnected pilot can outlast the 8s reservation
 * before the 10s callback. Never follow a retired clone. Life queues the
 * whole active party: require ALL of it to be continuous staged guests. */
static int oso_ski_loss_vacant(unsigned i)
{
    OsoSkiLoss *p=&oso_ski_loss;
    OsoSkiRide *s=&oso_ski;
    OsoSeats *n=s->native;
    unsigned active=oso_active_roster(),live=oso_campaign_live(0);
    unsigned long owner=oso_owner_id(i);
    if (!active || (active&~14u) || active!=live || (active&s->vacant) ||
        !(s->vacant&(1u<<i)) || s->return_rule!=11 || s->authorized || s->ticket ||
        (owner && owner!=p->owner)) return 0;
    if (!i) {
        if (p->holder!=p->hero || n->slot[0].actor!=p->hero ||
            n->localLease!=p->lease || n->slot[0].lease!=p->lease) return 0;
    } else if (n->slot[i].actor || n->slot[i].lease ||
               n->reserved[i]!=(owner ? p->lease : 0)) return 0;
    for (unsigned j=1;j<4;j++) if (active&(1u<<j)) {
        if (!p->passenger[j] || p->passenger[j]!=oso_ski_loss_holder(j+1) ||
            !oso_ski_alive(j,live) || !oso_std(p->passenger[j])->ucHitPoints) return 0;
    }
    return 1;
}

/* During the I11 fall Rayman can enter I22 before the serpent even
 * starts its timer. Preserve only this ride's identity, never an input
 * grant or a right to trigger an exit. A dead clone cannot stand in. */
static int oso_ski_loss_same_pilot(void)
{
    OsoSkiLoss *p=&oso_ski_loss;
    unsigned i=p->seat-1;
    if (i>=4 || p->owner!=oso_ski.owner[i] || p->lease!=oso_ski.lease[i]) return 0;
    if (!(oso_active_roster()&(1u<<i))) return oso_ski_loss_vacant(i);
    if (p->holder!=oso_ski_loss_holder(p->seat)) return 0;
    if (!p->fall) return oso_std(p->holder)->ucHitPoints &&
        oso_ski_alive(i,oso_campaign_live(0));
    if (i || p->holder!=p->hero || oso_hero_terminal(p->hero)!=22 ||
        !oso_ski_alive(0,oso_active_roster())) return 0;
    if (!p->notified) return !p->timed && !(oso_dead_mask()&1) &&
        oso_std(p->hero)->ucHitPoints;
    return (oso_dead_mask()&1) && !oso_std(p->hero)->ucHitPoints;
}

static int oso_ski_loss_current(uint32_t *saved)
{
    OsoSkiLoss *p=&oso_ski_loss;
    OsoSkiRide *s=&oso_ski;
    tdstEngineObject *obj;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVarInfo *f;
    HIE_tdstSuperObject *initial;
    unsigned i=p->seat-1;
    if (i>=4 || s->phase!=OSO_SKI_LANDING || p->swap!=s->swap || p->seat!=s->pilot ||
        s->world!=p->world || s->session!=p->session || s->revision!=p->revision ||
        s->hero!=p->hero || s->serpent!=p->serpent || s->skier!=p->skier ||
        g_stEngineStructure.g_hMainActor!=p->hero || g_stEngineStructure.g_hNextMainActor ||
        !oso_ski_loss_context() || !oso_ski_loss_same_pilot() ||
        oso_ski_rule(p->serpent,6)!=3) return 0;
    obj=HIE_fn_hGetSuperObjectObject(p->serpent);
    if (g_p_stIntelligence!=obj->h_Brain->p_stMind->p_stIntelligence ||
        g_ucIsInMacro || ucIsInSchedule || g_ucNRule!=(p->timed ? 2 : 1)) return 0;
    mem=obj->h_Brain->p_stMind->p_stDsgMem;
    f=(*mem->p_p_stDsgVar)->p_stDsgVarInfo;
    if (!mem->p_cDsgMemBufferInit || f[0].ulOffsetInDsgMem!=82 ||
        f[0].eDsgVarTypeId!=eDsgVarType_Boolean || f[15].ulOffsetInDsgMem!=64 ||
        f[15].eDsgVarTypeId!=eDsgVarType_Integer ||
        mem->p_cDsgMemBufferInit[82]!=1 || mem->p_cDsgMemBuffer[82]!=1) return 0;
    memcpy(&initial,mem->p_cDsgMemBufferInit+4,sizeof initial);
    memcpy(saved,mem->p_cDsgMemBuffer+64,sizeof *saved);
    return initial==p->skier;
}

/* I5 rule 1 writes GetTime to DSG15 immediately before I5 -> I3.
 * An initial I1 -> I3, a remount or another return cannot reuse it. */
static void oso_ski_loss_edge(void *actor,const OsoRule *r)
{
    OsoSkiLoss *p=&oso_ski_loss;
    if (!p->seat || !r || r->reflex) return;
    if (oso_ski.profile==10) {
        /* No timer here. Retire a stale witness on remount or if the
         * fixed hero leaves the lethal state before notifying Life. */
        if (actor==p->serpent && r->to==2) oso_ski_loss_reset();
        else if (actor==p->hero && oso_ski.phase==OSO_SKI_LANDING) {
            if (p->fall) oso_ski_loss_reset();
            else if (r->actor==1 && !r->family && !r->model && r->from==15 && r->to==22 &&
                     oso_director_map_equal(r->level,"Ski_10") && p->swap==oso_ski.swap &&
                     p->hero==g_stEngineStructure.g_hMainActor) p->fall=1;
        }
        return;
    }
    if (actor==p->hero && p->seat==1 && oso_ski.phase==OSO_SKI_LANDING) {
        if (p->fall) {
            oso_ski_loss_reset();
            return;
        }
        if (r->actor==1 && !r->family && !r->model && r->from==15 && r->to==22 &&
            oso_director_map_equal(r->level,"Ski_60") && p->swap==oso_ski.swap &&
            p->hero==g_stEngineStructure.g_hMainActor && p->holder==oso_player_actor(1) &&
            p->lease==oso_actor_generation(1) && p->owner==oso_owner_id(0))
            p->fall=1;
        return;
    }
    if (actor!=p->serpent) return;
    if (p->timed || r->to==2) {
        oso_ski_loss_reset();
        return;
    }
    if (r->to!=3) return;
    if (r->from!=5 || r->actor!=37 || r->family!=21 || r->model!=27 ||
        !oso_director_map_equal(r->level,"Ski_60") || !oso_ski_loss_current(&p->start) ||
        p->start!=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount) {
        oso_ski_loss_reset();
        return;
    }
    p->timed=1;
    oso_ai_observe(actor,1,"SKI_LOSS_TIMER",(int)p->seat);
}

/* Serpent #37 I3 rule 2, 0xbdcbb. The interpreter passes the node
 * AFTER the no-argument procedure (0xbdcf3). Never poll the timer to
 * generate a death. Reject a clock rollback even if native abs() fires. */
int oso_ski_native_loss(void *actor,void *next)
{
    OsoSkiLoss *p=&oso_ski_loss;
    AI_tdstNodeInterpret *n;
    uint32_t saved,now=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    int match;
    if (!p->timed) return 0;
    if (actor==p->hero && p->fall && !p->notified && p->holder==actor &&
        oso_ski.phase==OSO_SKI_LANDING && p->seat==1 && p->swap==oso_ski.swap &&
        p->hero==g_stEngineStructure.g_hMainActor && actor==oso_player_actor(1) &&
        p->lease==oso_actor_generation(1) && p->owner==oso_owner_id(0) &&
        !(oso_dead_mask()&1) && oso_hero_terminal(actor)==22) {
        p->notified=1;
        oso_ai_observe(actor,1,"SKI_LOSS_FALL",1);
        return 0; /* The real hero notification still runs as a solo death. */
    }
    if (actor!=p->serpent) return 0;
    match=oso_ski_loss_current(&saved) && saved==p->start && now>=saved && now-saved>=10000 &&
        (n=oso_ski_loss_rule(p->serpent,1)) && next==n+8 &&
        OSO_SKI_NODE(n[0],E_ti_KeyWord,1,eKeyWord_If) &&
        OSO_SKI_NODE(n[1],E_ti_Condition,2,eCond_Et) &&
        OSO_SKI_NODE(n[2],E_ti_DsgVarRef,3,0) &&
        OSO_SKI_NODE(n[3],E_ti_Condition,3,eCond_IsTimeElapsed) &&
        OSO_SKI_NODE(n[4],E_ti_DsgVarRef,4,15) &&
        OSO_SKI_NODE(n[5],E_ti_Constant,4,10000) &&
        OSO_SKI_NODE(n[6],E_ti_KeyWord,1,eKeyWord_Then) &&
        OSO_SKI_NODE(n[7],E_ti_Procedure,2,eProc_PlayerIsDead) &&
        n[8].eType==E_ti_EndTree && !n[8].ucDepth;
    oso_ai_observe(actor,2,"SKI_LOSS_CALLBACK",match);
    oso_ski_loss_reset();
    return match;
}
/* Ski_10 has no automatic retry: #21's DSG0 is false. Once #27
 * relinquishes control from I11 the remaining players are staged at
 * the dock. Only Ray's own I22r1 -> M7 death may spend this handback.
 * The ordinary wipe queue and checkpoint reader own the restart. */
int oso_ski_bank_loss(void *actor,void *next,int placement)
{
    extern AI_tdstNodeInterpret *g_p_stTreeMacro;
    OsoSkiLoss *p=&oso_ski_loss;
    OsoSkiRide *s=&oso_ski;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstComport *c;
    AI_tdstMacro *macro;
    AI_tdstNodeInterpret *call,*n;
    tdstEngineObject *obj;
    unsigned live,active,i;
    const char *map;
    if (s->profile!=10 || !p->seat || p->seat>4 || !p->fall || !actor || actor!=p->hero ||
        s->phase!=OSO_SKI_LANDING || s->return_rule!=11 || s->ticket || s->authorized ||
        s->swap!=p->swap || s->world!=p->world || s->hero!=p->hero ||
        s->serpent!=p->serpent || s->skier!=p->skier || !oso_ski_bound() ||
        s->session!=p->session || s->revision!=p->revision || p->seat!=s->pilot ||
        !(map=getenv("OSO_EXPECT_MAP")) || !oso_director_map_equal(map,"Ski_10") ||
        g_stEngineStructure.g_hMainActor!=actor || g_stEngineStructure.g_hNextMainActor ||
        !oso_visit_started || oso_stage==OSO_ENCOUNTER_DEFEATED || oso_life_wiped() ||
        oso_party_paused() || oso_reconnecting() || oso_encounter_waiting() ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_scene_active() ||
        oso_control_sequence() || !oso_world_required() || oso_world_preview.active ||
        oso_hero_terminal(actor)!=22) return 0;
    active=oso_active_roster();
    live=oso_campaign_live(0);
    if (!active || (active&~15u) || (active&s->vacant) ||
        p->lease!=s->lease[p->seat-1] || p->owner!=s->owner[p->seat-1]) return 0;
    /* A replacement cannot inherit a prior occupant's proof. Ray is
     * already terminal here, so check his binding without a live-HP test. */
    for (i=0;i<4;i++) if (active&(1u<<i)) {
        void *bound=i+1==p->seat ? p->holder : i ? p->passenger[i] : p->hero;
        if (!bound || bound!=oso_ski_loss_holder(i+1) ||
            !oso_ski_alive(i,i ? live : active)) return 0;
    }
    if (!(obj=HIE_fn_hGetSuperObjectObject(p->hero)) || !obj->h_Brain ||
        !(mind=obj->h_Brain->p_stMind) || !(ai=mind->p_stIntelligence) ||
        ai!=g_p_stIntelligence || ucIsInSchedule || g_ucNRule!=1 || g_ucIsInMacro!=1 ||
        !(c=ai->p_stCurrentComport) || c->ucNbRules!=1 || !c->p_stRules ||
        !(call=c->p_stRules[0].p_stNodeInterpret)) return 0;
    /* The PC loader may insert controller vibration independently at
     * the call site and at the start of M7. Match each full insertion. */
#ifdef RAYMAN2_REGRESS
    if (oso_water_rumble(call+30,45,2)) call+=4;
#endif
    if (g_p_stTreeMacro!=call+32 ||
        call[32].eType!=E_ti_MacroRef || call[32].ucDepth!=3 ||
        !(macro=call[32].uParam.p_stMacro) || !macro->p_stInitTree || !macro->p_stCurrentTree ||
        !(n=macro->p_stInitTree->p_stNodeInterpret) || n!=macro->p_stCurrentTree->p_stNodeInterpret)
        return 0;
#ifdef RAYMAN2_REGRESS
    if (oso_water_rumble(n,30,0)) n+=4;
#endif
    if (next!=n+(placement ? 15 : 17) ||
        !OSO_SKI_NODE(n[10],E_ti_Procedure,3,eProc_PlayerIsDeadWithPlacement) ||
        !OSO_SKI_NODE(n[13],E_ti_DsgVarRef,5,29) ||
        !OSO_SKI_NODE(n[16],E_ti_Procedure,3,eProc_PlayerIsDead)) return 0;
    oso_ai_observe(actor,1,"SKI_BANK_LOSS",(int)active);
    oso_ski_loss_reset();
    return 1;
}

#undef OSO_SKI_NODE
#endif
