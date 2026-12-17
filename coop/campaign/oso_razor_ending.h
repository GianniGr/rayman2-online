/* Rhop_10 PC. Include after the ride and OLD_THX readers. This is the
 * shared scene only. Neither the nonce observer nor a log is an input.
 * The native interpreter still owns every HP, AI, wait and map operation. */
#ifndef OSO_RAZOR_ENDING_H
#define OSO_RAZOR_ENDING_H

enum {
    RF_IDLE, RF_LOSS, RF_CALL12, RF_TERMINAL, RF_ACTIVATED, RF_ARMED,
    RF_HIDDEN, RF_PLAY, RF_OFF, RF_FLASH, RF_FADE, RF_WAIT, RF_REQUEST, RF_PAIRED, RF_INVALID
};
typedef struct {
    HIE_tdstSuperObject *world,*inactive,*boss,*vehicle,*movie,*flash;
    AI_tdstMind *body,*ride,*thx,*fade;
    AI_tdstNodeInterpret *wait_rule;
    AI_tdstComport *called;
    uint64_t session,revision;
    unsigned long frame,token,clock,paired,next_frame;
    unsigned phase,branch,cap;
} OsoRazorEnding;
static OsoRazorEnding oso_rf;

static void oso_rf_reset(void)
{
    oso_rf=(OsoRazorEnding){0};
}

/* Reserve Enter even during a pause. THX_Fin has no skip plan. */
static unsigned long oso_rf_prompt(void)
{
    return oso_rf.token && oso_movie_actor==55 && oso_rf.token==oso_cut &&
           oso_scene_id()==oso_cut && !oso_cut_group && !oso_scene_destination ? oso_cut : 0;
}

static int oso_rf_visit(void)
{
    OsoRazorEnding *s=&oso_rf;
    return oso_visit_started && !oso_seat() && !strcmp(g_stEngineStructure.szLevelName,"Rhop_10") &&
           s->world && s->world==gp_stDynamicWorld && s->inactive && s->inactive!=s->world &&
           s->inactive==gp_stInactiveDynamicWorld && oso_rr.seats &&
           s->session==oso_rr.seats->session && s->revision==oso_rr.seats->revision &&
           s->session==oso_rr.session && s->revision==oso_rr.revision && !oso_rr.loss &&
           g_stEngineStructure.g_hMainActor==s->vehicle && !g_stEngineStructure.g_hNextMainActor &&
           s->vehicle==oso_rr.vehicle && !oso_life_wiped() && oso_campaign_survivors() &&
           !oso_outer && !oso_final_group && !oso_entry_actor && oso_stage==OSO_ENCOUNTER_IDLE &&
           g_stEngineStructure.stEngineTimer.ulTrameNumber>=s->frame &&
           (s->token ? !!oso_rf_prompt() :
            !oso_cut && !oso_movie_actor && !oso_scene_id() && !oso_scene_destination);
}

static int oso_rf_live(void)
{
    return oso_rf_visit() && oso_rr_bound() && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
           !oso_party_paused() && !oso_reconnecting() && !oso_encounter_waiting();
}

#ifdef OSO_DEATH_HEALTH
/* The pilot is an input lease, never the health template. During play pin
 * the original adult through the verified mount. Export only after #61's
 * native request and final WORLD, before the scene is released. */
static HIE_tdstSuperObject *oso_rf_adult(unsigned long tick,const char *target)
{
    OsoRazorRecovery *r=&oso_rr;
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    if (strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || !r->seats || !r->ray ||
        !r->committed || r->committed!=r->seats->tick || r->loss ||
        r->step!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        r->ray!=r->seats->hero ||
        r->ray!=r->seats->ops.context || r->seats->local!=1 ||
        r->ray!=oso_mine_movie_find(1,0,0,0)) return NULL;
    if (target) {
        if (!tick || oso_rf.phase!=RF_PAIRED || tick!=oso_rf.paired ||
            oso_rf.frame!=r->step || !oso_rf_visit() || r->phase!=OSO_RR_END ||
            !oso_director_map_equal(target,"End_10") ||
            g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
            !oso_director_map_equal(g_stEngineStructure.szNextLevelName,"End_10")) return NULL;
    } else {
        if (tick || !oso_rr_bound() || !oso_visit_started) return NULL;
        /* Life zero runs after #24 queues itself and before promotion.
         * Only the verified P62 queue bridges those two main actors. */
        if (g_stEngineStructure.g_hNextMainActor)
            return r->phase==OSO_RR_HOLD && main==r->ray &&
                   oso_razor_party.phase==OSO_RP_QUEUED &&
                   oso_razor_party.vehicle==r->vehicle &&
                   g_stEngineStructure.g_hNextMainActor==r->vehicle &&
                   oso_razor_party_active() ? r->ray : NULL;
        /* A real casualty can predate C2. Never retain the crash handback
         * or a later on-foot loss as a finale death. */
        if (r->phase<=OSO_RR_SKIP_CLEAN) return main==r->ray ? r->ray : NULL;
        if (r->phase!=OSO_RR_FLY && r->phase!=OSO_RR_RIDE &&
            !(r->phase==OSO_RR_END && oso_rf.phase>=RF_ACTIVATED &&
              oso_rf.phase<=RF_WAIT)) return NULL;
    }
    return main && main==r->vehicle && main==oso_mine_movie_find(24,17,22,0) ? r->ray : NULL;
}
#endif

static int oso_rf_riding(void)
{
    return oso_rhop_second_arena() && oso_razor_vehicle_main() &&
           (oso_rr.phase==OSO_RR_FLY || oso_rr.phase==OSO_RR_RIDE) &&
           oso_rp_vehicle(0,oso_rr.behavior,1);
}

static AI_tdstNodeInterpret *oso_rf_rule(AI_tdstIntelligence *ai,unsigned rule)
{
    AI_tdstComport *c;
    if (!ai || ai!=g_p_stIntelligence || g_ucNRule!=rule || ucIsInSchedule || g_ucIsInMacro ||
        !(c=ai->p_stCurrentComport) || c->ucNbRules<rule || !c->p_stRules) return NULL;
    return c->p_stRules[rule-1].p_stNodeInterpret;
}

/* Inside the accepted SubAndGetHitPoints operation, only on a real
 * positive -> zero result. A setter, scale rebase or already-zero pool
 * cannot arm this. I15 takes the ONE-point path in its fourth reflex. */
void oso_rf_loss(void *actor,void *target,void *next,unsigned before,unsigned amount)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    unsigned contact=amount==1, cursor=contact ? 100 : 128;
    if (s->phase || !actor || actor!=target || !before || before>amount || amount>2 ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || !oso_director_host() ||
        !oso_rf_riding() || actor!=oso_mine_movie_find(20,16,19,1) ||
        !oso_boss_identity(actor) || oso_std(actor)->ucHitPoints) return;
    m=oso_mine_movie_mind(actor,25,0,contact ? 15 : 9,71,359);
    if (!m || !oso_ly_link(m,60,284,oso_rr.vehicle) || (contact && !oso_reflex(actor,4)) ||
        !(n=oso_rf_rule(contact ? m->p_stReflex : m->p_stIntelligence,1)) ||
        next!=n+cursor || n[cursor-3].eType!=E_ti_Function ||
        n[cursor-3].uId.eFuncId!=eFunc_SubAndGetHitPoints ||
        n[cursor-2].eType!=E_ti_KeyWord || n[cursor-2].uId.eKeyWordId!=eKeyWord_Me ||
        n[cursor-1].eType!=E_ti_Constant || n[cursor-1].uParam.lValue!=(long)amount) return;
    s->world=gp_stDynamicWorld;
    s->inactive=gp_stInactiveDynamicWorld;
    s->session=oso_rr.session;
    s->revision=oso_rr.revision;
    s->boss=actor;
    s->vehicle=oso_rr.vehicle;
    s->ride=oso_mine_movie_mind(s->vehicle,21,0,oso_rr.behavior,46,190);
    s->body=m;
    s->branch=contact ? 15 : 9;
    s->cap=oso_std(s->boss)->ucHitPointsMax;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (s->frame && s->ride && oso_rf_live() &&
        (s->cap==24 || s->cap==36 || s->cap==48 || s->cap==60)) s->phase=RF_LOSS;
    else oso_rf_reset();
}

/* BEFORE P71 replaces the current intelligence (and then reflex). Only
 * the matching actual post-change edge below can enter RF_TERMINAL. */
void oso_rf_call12(void *actor,void *next)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstNodeInterpret *n;
    unsigned cursor=s->branch==9 ? 149 : 121;
    if (s->phase!=RF_LOSS || actor!=s->boss) return;
    s->phase=RF_INVALID;
    if (s->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber || !oso_rf_live() ||
        actor!=oso_mine_movie_find(20,16,19,1) ||
        s->body!=oso_mine_movie_mind(actor,25,0,s->branch,71,359) ||
        !(n=oso_rf_rule(s->branch==9 ? s->body->p_stIntelligence : s->body->p_stReflex,1)) ||
        next!=n+cursor || n[cursor-3].eType!=E_ti_Procedure ||
        n[cursor-3].uId.eProcedureId!=eProc_ChangeMyComportAndMyReflex ||
        n[cursor-2].eType!=E_ti_ComportRef || n[cursor-1].eType!=E_ti_ComportRef) return;
    s->called=n[cursor-2].uParam.pComport;
    s->phase=RF_CALL12;
}

/* P69 runs with the old intelligence still installed. Match its relocated
 * operand to the actual new comport in the synchronous director callback. */
void oso_rf_change(void *actor,void *next)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    unsigned cursor,rule=1;
#if defined(OSO_RAZOR_RECOVERY_H) && defined(OSO_LIFE_H)
    if (s->phase==RF_IDLE) oso_rr_handback_call(actor,next);
#endif
    if (!actor || s->phase==RF_INVALID) return;
    if (actor==s->movie) {
        if (s->phase==RF_ACTIVATED) { rule=4; cursor=25; }
        else if (s->phase==RF_HIDDEN) cursor=159;
        else goto bad;
        m=oso_mine_movie_mind(actor,9,0,rule==4 ? 1 : 6,120,4147);
        if (m!=s->thx) goto bad;
    } else if (actor==s->flash) {
        if (s->phase!=RF_FLASH) goto bad;
        m=oso_mine_movie_mind(actor,2,0,1,1,1);
        cursor=4;
    } else return;
    if (!s->called && m && oso_rf_live() && (n=oso_rf_rule(m->p_stIntelligence,rule)) &&
        next==n+cursor && n[cursor-2].eType==E_ti_Procedure &&
        n[cursor-2].uId.eProcedureId==eProc_ChangeMyComport &&
        n[cursor-1].eType==E_ti_ComportRef && (s->called=n[cursor-1].uParam.pComport)) return;
bad:
    s->phase=RF_INVALID;
}

static int oso_rf_changed(AI_tdstMind *m)
{
    int ok=oso_rf.called && m->p_stIntelligence->p_stCurrentComport==oso_rf.called;
    oso_rf.called=NULL;
    return ok;
}

static int oso_rf_zero(void)
{
    OsoRazorEnding *s=&oso_rf;
    return s->boss && s->boss==oso_mine_movie_find(20,16,19,1) &&
           !oso_std(s->boss)->ucHitPoints && oso_std(s->boss)->ucHitPointsMax==s->cap &&
           oso_mine_movie_mind(s->boss,25,s->branch,12,71,359)==s->body &&
           oso_ly_link(s->body,60,284,s->vehicle);
}

static int oso_rf_cast(unsigned from,unsigned to)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstMind *m=s->thx;
    const tdstArray *cast,*unused;
    if (!m || !s->movie || s->movie!=oso_mine_movie_find(55,15,39,1) ||
        m!=oso_mine_movie_mind(s->movie,9,from,to,120,4147) ||
        !oso_ly_cast_link(m,2,s->movie) || !oso_ly_cast_link(m,3,s->vehicle) ||
        !oso_ly_cast_link(m,4,oso_mine_movie_find(59,31,40,0)) ||
        !oso_ly_cast_link(m,5,oso_mine_movie_find(64,15,38,0)) ||
        !oso_ly_link(m,44,2344,s->boss) || !oso_ly_link(m,45,2348,oso_mine_movie_find(25,18,23,0)) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1146) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,10) ||
        !oso_ly_value(m,11,4144,eDsgVarType_Boolean,0) ||
        !oso_ly_value(m,119,4112,eDsgVarType_Boolean,1)) return 0;
    cast=oso_jano_array(m,0,eDsgVarType_PersoArray,eDsgVarType_Perso,20);
    unused=oso_jano_array(m,48,eDsgVarType_TextArray,eDsgVarType_Text,5);
    if (!cast || !s->flash || s->flash!=oso_mine_movie_find(61,35,44,0) ||
        cast->d_ArrayElement[3].hSuperObject!=s->flash || !unused) return 0;
    for (unsigned i=0;i<5;i++) if (unused->d_ArrayElement[i].lValue) return 0;
    for (unsigned i=0;i<10;i++) if (!oso_ly_text(m,15,120,i,20094+(int)i)) return 0;
    return 1;
}

/* After the engine call, inside the world action guard. P84 uses a
 * relocated engine object literal at I12r1 n19, not a DSG pointer. */
void oso_rf_action(void *actor,void *next,void *object,int on)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *movie;
    if (!actor || !object || s->phase<RF_TERMINAL || s->phase>=RF_FLASH) return;
    if (actor==s->boss && s->phase==RF_TERMINAL && on) {
        s->phase=RF_INVALID;
        if (!oso_rf_live() || !oso_rf_zero() || !oso_reflex(actor,2) || !oso_rf_riding() ||
            !(movie=oso_mine_movie_find(55,15,39,1)) || object!=HIE_fn_hGetSuperObjectObject(movie) ||
            !(n=oso_rf_rule(s->body->p_stIntelligence,1)) || next!=n+21 ||
            n[19].eType!=E_ti_Procedure || n[19].uId.eProcedureId!=eProc_ActivateObject ||
            n[20].eType!=E_ti_PersoRef || n[20].uParam.p_stEngObjValue!=object) return;
        s->movie=movie;
        s->thx=oso_mine_movie_mind(movie,9,0,1,120,4147);
        s->flash=oso_mine_movie_find(61,35,44,0);
        if (oso_rf_cast(0,1)) s->phase=RF_ACTIVATED;
    } else if (actor==s->movie && !on && s->phase==RF_ARMED &&
               oso_rf_live() && oso_rf_cast(1,6) && s->vehicle==oso_mine_movie_find(24,17,22,0) &&
               object==HIE_fn_hGetSuperObjectObject(s->vehicle) &&
               (n=oso_rf_rule(s->thx->p_stIntelligence,1)) && next==n+121 &&
               n[119].eType==E_ti_Procedure && n[119].uId.eProcedureId==eProc_DesactivateObject &&
               n[120].eType==E_ti_DsgVarRef && n[120].uParam.lValue==3 &&
               !(oso_std(s->vehicle)->ucMiscFlags&GAM_C_Active)) {
        s->phase=RF_HIDDEN;
    } else if (actor==s->movie && !on && s->phase==RF_PLAY && oso_rf_live() &&
               s->boss==oso_mine_movie_find(20,16,19,0) &&
               object==HIE_fn_hGetSuperObjectObject(s->boss)) {
        /* First plan, E1501. This is a hide, not another defeat. */
        s->phase=RF_INVALID;
        if (oso_rf_cast(6,4) && (n=oso_rf_rule(s->thx->p_stIntelligence,3)) && next==n+891 &&
            n[889].eType==E_ti_Procedure && n[889].uId.eProcedureId==eProc_DesactivateObject &&
            n[890].eType==E_ti_DsgVarRef && n[890].uParam.lValue==44 &&
            oso_ly_value(s->thx,83,4128,eDsgVarType_0To255,0) &&
            oso_ly_value(s->thx,96,2520,eDsgVarType_Integer,1501) &&
            !(oso_std(s->boss)->ucMiscFlags&GAM_C_Active) && !oso_std(s->boss)->ucHitPoints &&
            oso_mine_movie_mind(s->boss,25,s->branch,12,71,359)==s->body)
            s->phase=RF_OFF;
    } else if (actor==s->movie && on && s->phase==RF_OFF && oso_rf_live() &&
               s->flash==oso_mine_movie_find(61,35,44,0) &&
               object==HIE_fn_hGetSuperObjectObject(s->flash)) {
        /* 20103: E1304 selects d0[3]. P174 clears NoAI *after* P84. */
        s->phase=RF_INVALID;
        if ((oso_std(s->flash)->ucMiscFlags&GAM_C_Active) && oso_rf_cast(6,4) &&
            (n=oso_rf_rule(s->thx->p_stIntelligence,3)) && next==n+845 &&
            n[843].eType==E_ti_Procedure && n[843].uId.eProcedureId==eProc_ActivateObject &&
            n[844].eType==E_ti_DsgVarRef && n[844].uParam.lValue==65 &&
            oso_ly_link(s->thx,65,2444,s->flash) &&
            oso_ly_value(s->thx,83,4128,eDsgVarType_0To255,9) &&
            oso_ly_value(s->thx,84,4127,eDsgVarType_0To255,3) &&
            oso_ly_value(s->thx,96,2520,eDsgVarType_Integer,1304))
            s->phase=RF_FLASH;
    }
}

/* Consume all #55 edges, including failed starts, before generic R14.
 * No generic handback: the owner lasts through the last WORLD. */
static int oso_rf_edge(void *actor,OsoRule *e,unsigned long count)
{
    OsoRazorEnding *s=&oso_rf;
    if (strcmp(e->level,"Rhop_10")) return 0;
    if (e->actor==20 && !e->reflex && s->phase) {
        if (s->phase==RF_CALL12 && actor==s->boss && count==25 && e->family==16 && e->model==19 &&
            e->from==s->branch && e->to==12 && s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            oso_rf_live() && oso_rf_zero() && oso_rf_changed(s->body)) s->phase=RF_TERMINAL;
        else s->phase=RF_INVALID;
    }
    if (e->actor==61 && s->token) {
        if (s->phase==RF_FLASH && actor==s->flash && !e->reflex && count==2 && e->family==35 &&
            e->model==44 && e->from==1 && e->to==2 && oso_rf_live() &&
            actor==oso_mine_movie_find(61,35,44,1) &&
            (s->fade=oso_mine_movie_mind(actor,2,1,2,1,1)) && oso_mine_movie_rule(s->fade,1) &&
            oso_rf_changed(s->fade))
            s->phase=RF_FADE;
        else s->phase=RF_INVALID;
    }
    if (e->actor!=55)
        return oso_rf_prompt() && e->reflex && e->from==14 && actor==g_stEngineStructure.g_hMainActor;
    if (s->token) { s->phase=RF_INVALID; return 1; }
    if (!actor || actor!=s->movie || e->reflex || count!=9 || e->family!=15 || e->model!=39 ||
        e->group || e->event[0] || e->destination[0] || !oso_rf_live() || !oso_rf_zero() ||
        oso_rr.phase!=OSO_RR_END || s->vehicle!=oso_mine_movie_find(24,17,22,0) ||
        s->ride!=oso_mine_movie_mind(s->vehicle,21,0,oso_rr.behavior,46,190) ||
        !oso_mine_movie_byte(s->ride,32,eDsgVarType_Boolean,183,1) ||
        !(oso_std(s->movie)->ulCustomBits&(1ul<<27))) goto invalid;
    if (s->phase==RF_ACTIVATED && e->from==1 && e->to==6 && oso_rf_cast(1,6) &&
        oso_mine_movie_rule(s->thx,4) && oso_razor_vehicle_main() && oso_rf_changed(s->thx)) {
        s->phase=RF_ARMED;
        return 1;
    }
    if (s->phase!=RF_HIDDEN || e->from!=6 || e->to!=4 || !oso_rf_cast(6,4) ||
        !oso_mine_movie_rule(s->thx,1) || !oso_rf_changed(s->thx) ||
        (oso_std(s->vehicle)->ucMiscFlags&GAM_C_Active) ||
        (oso_std(s->vehicle)->ulCustomBits&0x12000ul)!=0x12000ul) goto invalid;
    oso_movie_actor=55;
    memcpy(e->event,"SCENE",sizeof "SCENE");
    oso_dispatch(e);
    if (!oso_cut) { oso_movie_actor=0; goto invalid; }
    s->token=oso_cut;
    s->next_frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    s->phase=RF_PLAY;
    return 1;
invalid:
    s->phase=RF_INVALID;
    return 1;
}

void oso_rf_wait(void *actor,void *next,long duration)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=s->flash || !s->token) return;
    if (s->phase!=RF_FADE || !oso_rf_live() || actor!=oso_mine_movie_find(61,35,44,1) ||
        s->fade!=oso_mine_movie_mind(actor,2,1,2,1,1) ||
        !(n=oso_rf_rule(s->fade->p_stIntelligence,1)) || next!=n+3 || duration!=500 ||
        n[1].eType!=E_ti_MetaAction || n[1].uParam.lValue!=eMetaAction_FrozenWait ||
        n[2].eType!=E_ti_Constant || n[2].uParam.lValue!=500) { s->phase=RF_INVALID; return; }
    s->wait_rule=n;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    s->clock=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    s->phase=RF_WAIT;
}

/* Post-AskToChangeLevel: ModePlaying (and thus oso_director_host) has
 * ended. Never approve a request here, or read the retired #61 at EXIT. */
void oso_rf_request(void *actor,void *next,int autosave,const char *literal)
{
    OsoRazorEnding *s=&oso_rf;
    AI_tdstNodeInterpret *n;
    unsigned long now=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    if (!s->token) return;
    if (s->phase!=RF_WAIT || !oso_rf_visit() || actor!=s->flash ||
        actor!=oso_mine_movie_find(61,35,44,1) || s->fade!=oso_mine_movie_mind(actor,2,1,2,1,1) ||
        !(n=oso_rf_rule(s->fade->p_stIntelligence,1)) || n!=s->wait_rule || next!=n+5 ||
        n[3].eType!=E_ti_Procedure || n[3].uId.eProcedureId!=eProc_ChangeMap ||
        n[4].eType!=E_ti_String || !literal || n[4].uParam.szString!=literal || strcmp(literal,"end_10") ||
        !autosave || g_stEngineStructure.stEngineTimer.ulTrameNumber<=s->frame ||
        now<s->clock || now-s->clock<500 || g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
        !oso_director_map_equal(g_stEngineStructure.szNextLevelName,"End_10")) {
        s->phase=RF_INVALID;
        return;
    }
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    s->phase=RF_REQUEST;
}

void oso_rf_pair(unsigned long tick)
{
    OsoRazorEnding *s=&oso_rf;
    if (!s->token) return;
    if (!tick || (s->paired && tick!=s->paired+1) || !oso_rf_visit() || s->phase==RF_PAIRED ||
        s->next_frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber)
        s->phase=RF_INVALID;
    else if (s->phase==RF_REQUEST)
        s->phase=s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber ? RF_PAIRED : RF_INVALID;
    s->paired=tick;
    ++s->next_frame;
}

/* Called after the real transition has been promoted. Failure leaves
 * cleanup to director teardown; no fabricated END_SCENE, release or award. */
void oso_rf_exit(unsigned long tick,const char *target,int forced)
{
    OsoRazorEnding *s=&oso_rf;
    if (s->phase!=RF_PAIRED) return;
    s->phase=RF_INVALID;
    if (!forced && tick && tick==s->paired && target && oso_director_map_equal(target,"End_10") &&
        s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber && oso_rf_visit() &&
        g_stEngineStructure.eEngineMode==E_EM_ModeChangeLevel &&
        oso_director_map_equal(g_stEngineStructure.szNextLevelName,"End_10") &&
        oso_scene_finish(s->token)) {
        oso_cut=0;
        oso_movie_actor=0;
        oso_cinematic_scene(NULL);
        oso_rf_reset();
    }
}
#endif
