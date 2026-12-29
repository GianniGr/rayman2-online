/* Host director, after oso_mine_ride.h's implementation. See
 * buildlogs/p44-loss.md for the interpreter hooks. This proof observes
 * the native HP and inventory writes; only life can commit a loss. */
#ifndef OSO_MINE_LOSS_H
#define OSO_MINE_LOSS_H
#include <AI/AI_Struc.h>
#include <AI/StrIntel.h>

enum { OSO_ML_CRASH=1, OSO_ML_FALL, OSO_ML_WAIT6, OSO_ML_SWAP, OSO_ML_DELAY, OSO_ML_WAIT8 };
typedef struct {
    OsoSeats *native;
    HIE_tdstSuperObject *root,*inactive,*ship,*hero,*holder,*global,*checkpoint;
    AI_tdstMind *mind,*global_mind;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *wait_rule;
    uint64_t session,revision,lease;
    unsigned long owner,connection,frame,swap;
    HIE_tdstSuperObject *passenger[4];
    unsigned long socket[4];
    uint32_t clock;
    unsigned state,seat,hp,inventory,before_hp,before_word;
    unsigned long p1_owner;
    uint64_t p1_lease;
    MS_tdxHandleToStandardGame p1_std;
    unsigned p1_before,p1_max,p1_keys,p1_armed,p1_paid;
} OsoMineLoss;
static OsoMineLoss oso_mine_loss;
#ifdef OSO_WIPE_RUNTIME_H
static void oso_retry_impact(void);
static void oso_retry_sub(void *,void *,void *,unsigned,unsigned);
static void oso_retry_cancel_loss(void);
static void oso_retry_callback(int);
#endif


static void oso_mine_loss_reset(void)
{
#ifdef OSO_WIPE_RUNTIME_H
    oso_retry_cancel_loss();
#endif

    oso_mine_loss=(OsoMineLoss){0};
}

/* Actor tick installs Ray before life sync. From M5 through I8 the exact
 * post-penalty HP (including zero) selects the ship's native P92 or P79.
 * A returning P1 can be the pilot OR a passenger of a guest-led flight. */
int oso_mine_loss_holds_hp(void *actor)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    return p->state>=OSO_ML_SWAP && s->phase==OSO_MINE_LANDING &&
        actor && actor==p->hero && actor==s->hero && actor==g_stEngineStructure.g_hMainActor &&
        !g_stEngineStructure.g_hNextMainActor && p->ship==s->ship && p->swap==s->swap &&
        p->native==s->native && p->root==s->world && p->session==s->session &&
        p->revision==s->revision && oso_mine_bound() && s->owner[0] &&
        s->owner[0]==oso_owner_id(0) && s->lease[0]==s->native->localLease &&
        s->lease[0]==oso_actor_generation(1) && p->hp==oso_std(s->hero)->ucHitPoints;
}

static AI_tdstMind *oso_mine_loss_mind(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=so ? HIE_fn_hGetSuperObjectObject(so) : NULL;
    return obj && obj->h_StandardGame && obj->h_StandardGame->h_SuperObject==so &&
        obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

/* A staged clone may still be attached to a platform. Check actual
 * hierarchy membership, not just an old parent or a reserved seat. */
static int oso_mine_loss_member(HIE_tdstSuperObject *so)
{
    for (unsigned depth=0;so && depth<16;depth++) {
        HIE_tdstSuperObject *parent=so->hFatherDyn,*child;
        if (!parent) return 0;
        for (child=parent->hFirstElementDyn;child && child!=so;child=child->hNextBrotherDyn) {}
        if (!child) return 0;
        if (parent==gp_stDynamicWorld || parent==gp_stInactiveDynamicWorld) return 1;
        so=parent;
    }
    return 0;
}

/* World.d29 contains a wrapper; PersoRef and the evaluated procedure
 * arguments contain engine objects. Resolve from the hierarchy before
 * dereferencing a DSG value. The checkpoint may be outside the sector. */
static HIE_tdstSuperObject *oso_mine_loss_checkpoint(void)
{
    OsoMineLoss *p=&oso_mine_loss;
    HIE_tdstSuperObject *roots[2]={p->root,p->inactive},*target,*so,*ray;
    AI_tdstDsgMem *mem=p->global_mind->p_stDsgMem;
    AI_tdstDsgVar *vars;
    AI_tdstMind *mind;
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=68 || vars->ulSize!=770 ||
        !vars->p_stDsgVarInfo || vars->p_stDsgVarInfo[29].eDsgVarTypeId!=eDsgVarType_Perso ||
        vars->p_stDsgVarInfo[29].ulOffsetInDsgMem!=80) return NULL;
    memcpy(&target,mem->p_cDsgMemBuffer+80,sizeof target);
    for (unsigned i=0;i<2;i++) {
        if (!roots[i]) continue;
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st;
            if (so!=target) continue;
            if (so->hFatherDyn!=roots[i] || !(st=oso_std(so)) ||
                (st->otObjectPersonalType!=33 && st->otObjectPersonalType!=36) ||
                st->otObjectFamilyType!=18 || st->otObjectModelType!=26 ||
                (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
                !(mind=oso_mine_loss_mind(so)) || !(mem=mind->p_stDsgMem) ||
                !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
                vars->ucNbDsgVar!=9 || vars->ulSize!=33 || !vars->p_stDsgVarInfo ||
                vars->p_stDsgVarInfo[0].eDsgVarTypeId!=eDsgVarType_Perso ||
                vars->p_stDsgVarInfo[0].ulOffsetInDsgMem) return NULL;
            memcpy(&ray,mem->p_cDsgMemBuffer,sizeof ray);
            return ray==p->hero ? so : NULL;
        }
    }
    return NULL;
}

/* Only the fixed, originally live P1 can supply the zero-HP witness.
 * Preserve its impact binding even if the guest rotates during the wait.
 * I11 is the frozen Ray, never a terminal behavior. */
static int oso_mine_loss_primary(void)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    return p->seat>1 && p->seat<=4 && p->connection && p->passenger[0]==p->hero &&
        p->socket[0] && p->socket[0]==s->connection[0] &&
        (oso_active_roster()&oso_combat_roster()&1u) &&
        !((oso_campaign_deaths()|s->vacant|s->loss_departures)&1u) &&
        p->p1_owner && p->p1_owner==s->owner[0] && p->p1_owner==oso_owner_id(0) &&
        p->p1_lease && p->p1_lease==s->lease[0] && p->p1_lease==oso_actor_generation(1) &&
        s->native && s->native==p->native && s->native->localLease==p->p1_lease &&
        s->native->slot[0].lease==p->p1_lease && s->native->slot[0].actor==p->hero &&
        p->hero==s->hero && p->hero==oso_player_actor(1) && oso_mine_bound() &&
        oso_mine_loss_member(p->hero) && oso_mine_behavior(p->hero,0)==11 &&
        p->p1_std==oso_std(p->hero) && p->p1_max==p->p1_std->ucHitPointsMax &&
        p->p1_before && p->p1_before<=3 && p->p1_before<=p->p1_max;
}

/* Only an original rider present at the verified impact can corroborate
 * the delayed callback. Never promote a passenger or follow a freed clone. */
static int oso_mine_loss_witness(void)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    unsigned live=oso_campaign_live(0)&~(s->vacant|s->loss_departures);
    for (unsigned j=0;j<4;j++) {
        if (!p->socket[j] || p->socket[j]!=s->connection[j] ||
            !oso_mine_alive(j,live) || p->passenger[j]!=oso_player_actor(j+1)) continue;
        if (oso_mine_loss_member(p->passenger[j])) return 1;
    }
    return p->state>=OSO_ML_SWAP && p->p1_paid && !p->hp &&
        oso_mine_loss_primary() && !p->p1_std->ucHitPoints;
}

/* P5 can legitimately take the fixed template to zero before P79, even
 * with no connected P1. Only a P1 pilot may use that exception to the
 * live-HP test. All pilots must own the live seat at impact. */
static int oso_mine_loss_pilot_check(int before)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    unsigned i=p->seat-1,bit=oso_seat_bit(p->seat);
    if (i>=4 || s->pilot!=p->seat || !p->owner || !p->lease || p->lease!=s->lease[i] ||
        p->owner!=s->owner[i] || p->owner!=oso_owner_id(i)) return 0;
    /* A guest pilot may disconnect after impact. Require a proven
     * reservation or a newer applied binding. Only a verified removal
     * permits a different clone; never inspect a released holder. */
    if (i && p->state && ((s->loss_departures&bit) || s->connection[i]!=p->connection)) {
        if (!p->connection || s->connection[i]<p->connection ||
            (s->connection[i]!=p->connection && s->connection[i]!=s->loss_connection)) return 0;
        if (!(oso_active_roster()&bit)) {
            if (!(s->loss_departures&s->vacant&bit) || s->native->reserved[i]!=p->lease ||
                s->native->slot[i].actor) return 0;
        } else if ((s->vacant&bit) || s->connection[i]==p->connection ||
                   (!(s->loss_departures&bit) && p->holder!=oso_player_actor(p->seat)) ||
                   !oso_mine_alive(i,oso_campaign_live(0)) ||
                   !oso_mine_loss_member(oso_player_actor(p->seat))) return 0;
        return oso_mine_loss_witness();
    }
    /* A reserved P1 leaves Ray allocated, unlike a released guest clone.
     * Only after the verified hit can an original passenger corroborate
     * this exact template. A return must have a newer applied socket. */
    if (!i && p->state && ((s->vacant&bit) || s->connection[i]!=p->connection)) {
        OsoSeats *n=s->native;
        if (!p->connection || p->holder!=p->hero || n->slot[0].actor!=p->hero ||
            n->localLease!=p->lease || n->slot[0].lease!=p->lease ||
            (oso_campaign_deaths()&bit) || !oso_mine_loss_witness()) return 0;
        if (s->connection[0]!=p->connection &&
            (s->connection[0]<p->connection || s->connection[0]!=s->loss_connection)) return 0;
        if (!(oso_active_roster()&bit)) {
            MS_tdxHandleToStandardGame st=oso_std(p->hero);
            return (s->vacant&bit) && !oso_player_actor(1) &&
                st->ucHitPoints<=st->ucHitPointsMax &&
                (st->ucHitPoints || (p->state>=OSO_ML_SWAP && !p->hp));
        }
    } else if (p->connection!=s->connection[i]) return 0;
    if (!(oso_active_roster()&oso_combat_roster()&bit) || (s->vacant&bit) ||
        p->lease!=oso_actor_generation(p->seat) || p->holder!=oso_player_actor(p->seat) ||
        p->holder!=s->native->slot[i].actor || !oso_mine_loss_member(p->holder)) return 0;
    if (oso_campaign_deaths()&bit)
        return i && p->state && p->connection && oso_mine_loss_witness();
    if (!before && !i && p->state>=OSO_ML_SWAP && !p->hp)
        return p->holder==p->hero && !oso_std(p->hero)->ucHitPoints;
    return oso_mine_alive(i,oso_campaign_live(0));
}

static int oso_mine_loss_pilot(void)
{
    return oso_mine_loss_pilot_check(0);
}

/* Called only at a synchronous ship interpreter event. The ride adapter
 * checks the fixed ship, its live mind/DSG layout, and HP == 60 - d10.
 * The old behavior's rule is still executing during a director edge. */
static int oso_mine_loss_check(unsigned behavior,unsigned rule,unsigned macro,int before)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    const char *map=getenv("OSO_EXPECT_MAP");
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    uint32_t now=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    MS_tdxHandleToStandardGame st;
    /* At P5, HP has changed but the key operations at I6r1 n6 have not. */
    int penalty=behavior==6 && p->state==OSO_ML_SWAP && !macro;
    unsigned word;
    if (!map || !oso_director_map_equal(map,"Mine_10") || !oso_visit_started ||
        oso_stage==OSO_ENCOUNTER_DEFEATED || oso_life_wiped() || oso_encounter_waiting() ||
        oso_party_paused() || oso_reconnecting() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_scene_active() || oso_control_sequence() || oso_world_preview.active ||
        !oso_world_required() || !frame || frame<p->frame || now<p->clock ||
        s->native!=p->native || s->session!=p->session || s->revision!=p->revision ||
        p->root!=gp_stDynamicWorld || p->inactive!=gp_stInactiveDynamicWorld ||
        p->ship!=s->ship || p->hero!=s->hero || s->authorized || s->behavior!=behavior ||
        oso_mine_link()!=behavior || oso_mine_behavior(s->hero,0)!=11 ||
        !oso_mine_loss_member(p->hero) || !oso_mine_loss_pilot_check(before) ||
        p->global!=oso_credit_world() || !p->global || p->global->hFatherDyn!=p->root ||
        !(st=oso_std(p->global)) || st->otObjectPersonalType!=2 ||
        st->otObjectFamilyType!=2 || st->otObjectModelType!=2 ||
        !p->global_mind || p->global_mind!=oso_mine_loss_mind(p->global) ||
        !oso_world_cell_value(30,&word)) return 0;
    st=oso_std(s->ship);
    if (!(st->ucMiscFlags&GAM_C_Active) || (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        st->ucHitPoints || !(mind=oso_mine_loss_mind(s->ship)) || mind!=p->mind ||
        !(ai=mind->p_stIntelligence) || ai!=p->ai || ai!=g_p_stIntelligence || ucIsInSchedule ||
        g_ucIsInMacro!=macro || g_ucNRule!=rule || !p->table ||
        (*ai->p_p_stScriptAI)->p_stComport!=p->table ||
        ai->p_stPrevComport!=p->table+(behavior==5 ? 1 : behavior==6 ? 4 : 5)) return 0;
    if (p->state>=OSO_ML_SWAP) {
        if (p->swap!=s->swap || (before ? p->before_hp : p->hp)!=oso_std(p->hero)->ucHitPoints ||
            (penalty ? p->p1_keys : p->inventory)!=((word>>1)&3u)) return 0;
    }
    if (s->phase==OSO_MINE_LANDING)
        return behavior==8 && frame>s->swap && g_stEngineStructure.g_hMainActor==p->hero &&
            !g_stEngineStructure.g_hNextMainActor;
    if (g_stEngineStructure.g_hMainActor!=p->ship) return 0;
    if (behavior==8 || (behavior==6 && macro) || penalty)
        return s->phase==OSO_MINE_RETURN && s->swap==frame &&
            g_stEngineStructure.g_hNextMainActor==p->hero;
    return s->phase==OSO_MINE_RIDING && s->ticket && s->ticket==s->native->tick &&
        s->frame==frame && !g_stEngineStructure.g_hNextMainActor;
}

static int oso_mine_loss_current(unsigned behavior,unsigned rule,unsigned macro)
{
    return oso_mine_loss_check(behavior,rule,macro,0);
}

#define OSO_ML_NODE(n,t,d,v) ((n).eType==(t) && (n).ucDepth==(d) && (n).uParam.lValue==(v))
#define OSO_ML_REF(n,d,so) ((n).eType==E_ti_PersoRef && (n).ucDepth==(d) && \
                            (n).uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(so))

static AI_tdstNodeInterpret *oso_mine_loss_rule(unsigned behavior,unsigned rule)
{
    AI_tdstComport *c=oso_mine_loss.table+behavior-1;
    if (!c->p_stRules || c->ucNbRules!=(behavior==8 ? 1 : 2)) return NULL;
    return c->p_stRules[rule-1].p_stNodeInterpret;
}

static AI_tdstNodeInterpret *oso_mine_macro_tree(AI_tdstMind *mind,
    AI_tdstNodeInterpret *n,unsigned index)
{
    extern AI_tdstNodeInterpret *g_p_stTreeMacro;
    AI_tdstAIModel *model=mind->p_stAIModel;
    AI_tdstListOfMacro *list=model ? model->p_stListOfMacro : NULL;
    AI_tdstMacro *m;
    if (index!=5 && index!=10) return NULL;
    if (!n || !list || list->ucNbMacro!=12 || !list->p_stMacro) return NULL;
    n+=index==5 ? 2 : 1;
    m=list->p_stMacro+index;
    if (g_p_stTreeMacro!=n || n->eType!=E_ti_MacroRef || n->ucDepth!=1 ||
        n->uParam.p_stMacro!=m || !m->p_stInitTree || !m->p_stCurrentTree ||
        m->p_stCurrentTree->p_stNodeInterpret!=m->p_stInitTree->p_stNodeInterpret) return NULL;
    return m->p_stInitTree->p_stNodeInterpret;
}

static AI_tdstNodeInterpret *oso_mine_loss_macro(unsigned index)
{
    return oso_mine_macro_tree(oso_mine_loss.mind,
        index==5 ? oso_mine_loss_rule(6,1) : oso_mine_loss_rule(2,2),index);
}

/* The pilot remains bound to Rayman while the native ship is main.
 * M10 adds six to d10 before evaluating SetHitPoints(Me,60-d10).
 * Check that transient preimage only here. Publication and crash handling
 * still require the completed write, including the 6 -> 0 transition. */
int oso_mine_hull_permit(void *actor,void *target,void *next,unsigned value)
{
    OsoMineRide *s=&oso_mine;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    MS_tdxHandleToStandardGame st;
    uint32_t clock;
    unsigned depth;
    if (!actor || actor!=target || actor!=s->ship || value>54 || value%6 ||
        actor!=g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        s->phase!=OSO_MINE_RIDING || s->behavior!=2 || !oso_mine_bound() ||
        !s->ticket || s->ticket!=s->native->tick ||
        s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !s->pilot || s->pilot>4 || !oso_mine_alive(s->pilot-1,oso_campaign_live(0)) ||
        oso_life_wiped() || oso_party_paused() || oso_reconnecting() ||
        oso_control_sequence() || oso_scene_active() || oso_world_preview.active ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || ucIsInSchedule ||
        g_ucIsInMacro!=1 || g_ucNRule!=2 ||
        oso_mine_link_check(1)!=2 || oso_mine_behavior(s->hero,0)!=11) return 0;
    st=oso_std(s->ship);
    if (!(st->ucMiscFlags&GAM_C_Active) || (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        st->ucHitPoints!=value+6 || !(mind=oso_mine_loss_mind(s->ship)) ||
        !(ai=mind->p_stIntelligence) || ai!=g_p_stIntelligence ||
        !(c=ai->p_stCurrentComport) || c->ucNbRules!=2 || !c->p_stRules ||
        !(n=oso_mine_macro_tree(mind,c->p_stRules[1].p_stNodeInterpret,10))) return 0;
    memcpy(&clock,mind->p_stDsgMem->p_cDsgMemBuffer+72,sizeof clock);
    if (clock!=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount) return 0;
    if (next==n+49) { n+=38; depth=4; }       /* non-ground collision */
    else if (next==n+92) { n+=81; depth=3; }  /* HitByCollider */
    else return 0;
    return OSO_ML_NODE(n[0],E_ti_Operator,depth,eOperator_Affect) &&
        OSO_ML_NODE(n[1],E_ti_DsgVarRef,depth+1,17) &&
        OSO_ML_NODE(n[2],E_ti_Function,depth+1,eFunc_GetTime) &&
        OSO_ML_NODE(n[3],E_ti_Operator,depth,eOperator_PlusAffect) &&
        OSO_ML_NODE(n[4],E_ti_DsgVarRef,depth+1,10) &&
        OSO_ML_NODE(n[5],E_ti_Constant,depth+1,6) &&
        OSO_ML_NODE(n[6],E_ti_Procedure,depth,eProc_SetHitPoints) &&
        OSO_ML_NODE(n[7],E_ti_KeyWord,depth+1,eKeyWord_Me) &&
        OSO_ML_NODE(n[8],E_ti_Operator,depth+1,eOperator_ScalarMinusScalar) &&
        OSO_ML_NODE(n[9],E_ti_Constant,depth+2,60) &&
        OSO_ML_NODE(n[10],E_ti_DsgVarRef,depth+2,10);
}

static void oso_mine_loss_advance(unsigned state)
{
    oso_mine_loss.state=state;
    oso_mine_loss.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_mine_loss.clock=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
}

static void oso_mine_loss_edge(void *actor,const OsoRule *r)
{
    OsoMineRide *s=&oso_mine;
    OsoMineLoss *p=&oso_mine_loss;
    unsigned i=s->pilot-1;
    uint32_t hit;
    if (!actor || (actor!=p->ship && actor!=s->ship)) return;
    if (!r || r->reflex || r->actor!=19 || r->family!=14 || r->model!=18 ||
        !oso_director_map_equal(r->level,"Mine_10")) goto invalid;
    if (!p->state && r->from==2 && r->to==5 && i<4 && actor==s->ship &&
        s->phase==OSO_MINE_RIDING && oso_mine_link()==5) {
        p->native=s->native;
        p->session=s->session;
        p->revision=s->revision;
        p->root=s->world;
        p->inactive=gp_stInactiveDynamicWorld;
        p->global=oso_credit_world();
        p->global_mind=oso_mine_loss_mind(p->global);
        p->hero=s->hero;
        p->ship=s->ship;
        p->seat=s->pilot;
        p->holder=oso_player_actor(s->pilot);
        p->owner=s->owner[i];
        p->lease=s->lease[i];
        p->connection=s->connection[i];
        p->mind=oso_mine_loss_mind(s->ship);
        if (!p->mind || !(p->ai=p->mind->p_stIntelligence)) goto invalid;
        p->table=(*p->ai->p_p_stScriptAI)->p_stComport;
        if (!oso_mine_loss_current(5,2,1) || !oso_mine_loss_macro(10)) goto invalid;
        memcpy(&hit,p->mind->p_stDsgMem->p_cDsgMemBuffer+72,sizeof hit);
        if (hit!=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount) goto invalid;
        if (p->connection) {
            unsigned live=oso_campaign_live(0)&~s->vacant;
            for (unsigned j=0;j<4;j++) if (j!=i && s->connection[j] &&
                oso_mine_alive(j,live) && oso_mine_loss_member(oso_player_actor(j+1))) {
                p->passenger[j]=oso_player_actor(j+1);
                p->socket[j]=s->connection[j];
                if (!j) {
                    p->p1_owner=s->owner[0];
                    p->p1_lease=s->lease[0];
                    p->p1_std=oso_std(p->hero);
                    p->p1_before=p->p1_std->ucHitPoints;
                    p->p1_max=p->p1_std->ucHitPointsMax;
                }
            }
        }
        oso_mine_loss_advance(OSO_ML_CRASH);
#ifdef OSO_WIPE_RUNTIME_H
        oso_retry_impact();
#endif

        oso_ai_observe(actor,2,"MINE_LOSS_CRASH",(int)p->seat);
        return;
    }
    if (actor!=p->ship) goto invalid;
    if (p->state==OSO_ML_CRASH && r->from==5 && r->to==6 && oso_mine_loss_current(6,1,0)) {
        oso_mine_loss_advance(OSO_ML_FALL);
        return;
    }
    if (p->state==OSO_ML_SWAP && r->from==6 && r->to==8 && oso_mine_loss_current(8,2,0)) {
        oso_mine_loss_advance(OSO_ML_DELAY);
        oso_ai_observe(actor,2,"MINE_LOSS_HP",(int)p->hp);
        oso_ai_observe(actor,2,"MINE_LOSS_INVENTORY",(int)p->inventory);
        return;
    }
invalid:
    oso_mine_loss_reset();
}

/* FrozenWaitInit, after evaluation. Both lTimer and the exact native
 * rule cursor must match. Never synthesize a call from an elapsed timer. */
void oso_mine_loss_wait(void *actor,void *next,long duration)
{
    OsoMineLoss *p=&oso_mine_loss;
    AI_tdstNodeInterpret *n;
    int fall=p->state==OSO_ML_FALL;
    unsigned behavior=fall ? 6 : 8;
    if (!p->state || actor!=p->ship) return;
    if ((!fall && p->state!=OSO_ML_DELAY) || duration!=(fall ? 1000 : 200) ||
        !oso_mine_loss_current(behavior,1,0) || !(n=oso_mine_loss_rule(behavior,1)) ||
        next!=n+2 || !OSO_ML_NODE(n[0],E_ti_MetaAction,1,eMetaAction_FrozenWait) ||
        !OSO_ML_NODE(n[1],E_ti_Constant,2,duration)) {
        oso_mine_loss_reset();
        return;
    }
    p->wait_rule=n;
    oso_mine_loss_advance(fall ? OSO_ML_WAIT6 : OSO_ML_WAIT8);
    oso_ai_observe(actor,1,"MINE_LOSS_WAIT",(int)duration);
}

/* M5 n5 is the end of the macro. I6r1 resumes at n3 and performs
 * saturating SubHitPoints(Ray,3) and native World.d42 key consumption. */
void oso_mine_loss_swap(void *caller,void *next)
{
    static const unsigned remaining[4]={0,2,0,1}; /* 962 low bit, 963 high */
    OsoMineLoss *p=&oso_mine_loss;
    AI_tdstNodeInterpret *m,*n;
    unsigned word,hp;
    if (!p->state) return;
    if (p->state!=OSO_ML_WAIT6 || caller!=p->ship || !oso_mine_loss_current(6,1,1) ||
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount-p->clock<1000 ||
        oso_mine.swap<=p->frame || oso_mine.frame!=oso_mine.swap ||
        !oso_mine.ticket || oso_mine.ticket!=p->native->tick ||
        !(m=oso_mine_loss_macro(5)) || next!=m+5 ||
        !OSO_ML_NODE(m[0],E_ti_Procedure,1,eProc_FixePositionPerso) ||
        !OSO_ML_REF(m[1],2,p->hero) || !OSO_ML_NODE(m[2],E_ti_Field,2,eField_Position) ||
        !OSO_ML_NODE(m[3],E_ti_Procedure,1,eProc_SetMainActor) || !OSO_ML_REF(m[4],2,p->hero) ||
        m[5].eType!=E_ti_EndTree || m[5].ucDepth || (n=oso_mine_loss_rule(6,1))!=p->wait_rule ||
        !OSO_ML_NODE(n[3],E_ti_Procedure,1,eProc_SubHitPoints) || !OSO_ML_REF(n[4],2,p->hero) ||
        !OSO_ML_NODE(n[5],E_ti_Constant,2,3) || !oso_world_cell_value(30,&word)) goto invalid;
    hp=oso_std(p->hero)->ucHitPoints;
    p->p1_armed=hp==p->p1_before && oso_mine_loss_primary() &&
        oso_mine_alive(0,oso_campaign_live(0));
    p->before_hp=hp;
    p->before_word=word;
    p->p1_keys=(word>>1)&3u;
    p->hp=hp>3 ? hp-3 : 0;
    p->inventory=remaining[(word>>1)&3u];
    if (p->hp && !(p->checkpoint=oso_mine_loss_checkpoint())) goto invalid;
    p->swap=oso_mine.swap;
    oso_mine_loss_advance(OSO_ML_SWAP);
    oso_ai_observe(caller,1,"MINE_LOSS_SWAP",(int)p->seat);
    return;
invalid:
    oso_mine_loss_reset();
}

/* Only the evaluated SubHitPoints writer calls this, before operand_end.
 * The native write changes HP, consuming the M5 preimage. */
int oso_mine_loss_permit(void *actor,void *target,void *next,unsigned amount)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    AI_tdstNodeInterpret *n;
    unsigned word;
    if (p->state!=OSO_ML_SWAP || amount!=3 || actor!=p->ship || target!=p->hero ||
        !p->before_hp || !oso_mine_bound() || !p->native || s->native!=p->native ||
        s->phase!=OSO_MINE_RETURN || !s->ticket || s->ticket!=p->native->tick ||
        s->frame!=p->swap || p->swap!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        p->clock!=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount ||
        target!=oso_player_actor(1) || !oso_mine_alive(0,oso_campaign_live(0)) ||
        !oso_world_cell_value(30,&word) || word!=p->before_word ||
        !oso_mine_loss_check(6,1,0,1) || !(n=oso_mine_loss_rule(6,1))) return 0;
    if (n!=p->wait_rule || next!=n+6 ||
        !OSO_ML_NODE(n[3],E_ti_Procedure,1,eProc_SubHitPoints) ||
        !OSO_ML_REF(n[4],2,p->hero) || !OSO_ML_NODE(n[5],E_ti_Constant,2,3)) return 0;
    p->before_hp=0; /* Spend once, even if a later operand check vetoes. */
    return 1;
}


/* Called synchronously after the accepted native P5, before the first
 * inventory write. No second subtraction can recreate this witness. */
void oso_mine_loss_sub(void *actor,void *target,void *next,unsigned amount,unsigned prior)
{
    OsoMineLoss *p=&oso_mine_loss;
    OsoMineRide *s=&oso_mine;
    AI_tdstNodeInterpret *n;
    unsigned armed;
#ifdef OSO_WIPE_RUNTIME_H
    oso_retry_sub(actor,target,next,amount,prior);
#endif
    if (!p->p1_before || target!=p->hero) return;
    armed=p->p1_armed;
    p->p1_armed=p->p1_paid=0;
    if (!armed || p->state!=OSO_ML_SWAP || actor!=p->ship || amount!=3 ||
        prior!=p->p1_before || p->hp || !oso_mine_loss_primary() ||
        p->p1_std->ucHitPoints || s->phase!=OSO_MINE_RETURN ||
        !s->ticket || s->ticket!=p->native->tick || s->frame!=p->swap ||
        p->swap!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        p->clock!=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount) return;
    /* Recheck the guest and the entire native context. An interrupted
     * pilot already needs this witness during that synchronous check. */
    p->p1_paid=1;
    if (!oso_mine_loss_current(6,1,0) || !(n=oso_mine_loss_rule(6,1)) ||
        n!=p->wait_rule || next!=n+6 ||
        !OSO_ML_NODE(n[3],E_ti_Procedure,1,eProc_SubHitPoints) ||
        !OSO_ML_REF(n[4],2,p->hero) || !OSO_ML_NODE(n[5],E_ti_Constant,2,3))
        p->p1_paid=0;
}

/* I8r1, post-evaluation only. A matching controller attempt consumes the
 * proof even on mismatch; unrelated actors retain ordinary death routing. */
int oso_mine_native_loss(void *actor,void *next,int placement,void *a,void *b)
{
    OsoMineLoss *p=&oso_mine_loss;
    AI_tdstNodeInterpret *n;
    int match=0;
    if (!p->state || actor!=p->ship) return 0;
    if (p->state!=OSO_ML_WAIT8 || oso_mine.phase!=OSO_MINE_LANDING ||
        !oso_mine_loss_current(8,1,0) || placement!=!!p->hp ||
        g_stEngineStructure.stEngineTimer.ulTrameNumber<=p->frame ||
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount-p->clock<200 ||
        (n=oso_mine_loss_rule(8,1))!=p->wait_rule || next!=n+(placement ? 15 : 17) ||
        !OSO_ML_NODE(n[0],E_ti_MetaAction,1,eMetaAction_FrozenWait) ||
        !OSO_ML_NODE(n[1],E_ti_Constant,2,200) || !OSO_ML_NODE(n[2],E_ti_KeyWord,1,eKeyWord_If) ||
        !OSO_ML_NODE(n[3],E_ti_Condition,2,eCond_Greater) ||
        !OSO_ML_NODE(n[4],E_ti_Function,3,eFunc_GetHitPoints) || !OSO_ML_REF(n[5],4,p->hero) ||
        !OSO_ML_NODE(n[6],E_ti_Real,3,0) || !OSO_ML_NODE(n[7],E_ti_KeyWord,1,eKeyWord_Then) ||
        !OSO_ML_NODE(n[8],E_ti_Procedure,2,eProc_PlayerIsDeadWithPlacement) ||
        !OSO_ML_NODE(n[15],E_ti_KeyWord,1,eKeyWord_Else) ||
        !OSO_ML_NODE(n[16],E_ti_Procedure,2,eProc_PlayerIsDead) ||
        n[17].eType!=E_ti_EndTree || n[17].ucDepth) goto done;
    for (unsigned i=9;i<=12;i+=3)
        if (!OSO_ML_NODE(n[i],E_ti_Operator,3,eOperator_Dot) ||
            !OSO_ML_REF(n[i+1],4,p->global) || !OSO_ML_NODE(n[i+2],E_ti_DsgVarRef,4,29)) goto done;
    match=placement ? a && a==b && p->checkpoint && p->checkpoint==oso_mine_loss_checkpoint() &&
        a==HIE_fn_hGetSuperObjectObject(p->checkpoint) : !a && !b;
done:
    oso_ai_observe(actor,1,"MINE_LOSS_CALLBACK",match ? (placement ? 92 : 79) : 0);
#ifdef OSO_WIPE_RUNTIME_H
    oso_retry_callback(match);
#endif

    oso_mine_loss_reset();
    return match;
}
#undef OSO_ML_REF
#undef OSO_ML_NODE
#endif
