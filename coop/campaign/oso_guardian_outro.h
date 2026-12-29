/* Helic_30: bind player operands at the two World height tests and the
 * sector-activated OLD_THX gate. Keep the fixed cinematic Ray, #27,
 * plan interpreter and map request native. */
#ifndef OSO_GUARDIAN_OUTRO_H
#define OSO_GUARDIAN_OUTRO_H

static int oso_guardian_playing(void)
{
    return oso_visit_started && oso_director_host() && !oso_cut && !oso_entry_actor &&
           !oso_final_group && !oso_movie_actor && !oso_scene_id() && !oso_scene_destination &&
           !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() && !oso_reconnecting() &&
           !oso_life_wiped() && !g_stEngineStructure.xDemoMode && !g_stEngineStructure.g_hNextMainActor &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Helic_30") &&
           oso_world_required() && !oso_world_preview.active;
}

static HIE_tdstSuperObject *oso_guardian_runner(unsigned seat,unsigned live,HIE_tdstSuperObject *sector)
{
    HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
    if (!hero || GAM_fn_hGetCurrentSector(hero)!=sector) return NULL;
    if (seat==1) return hero;
    if (hero->hFatherDyn!=gp_stDynamicWorld || HIE_fn_SO_bIsSuperimposed(hero) ||
        (oso_std(hero)->ulCustomBits&0x12000ul) ||
        !oso_mine_movie_mind(hero,46,0,0,115,523) ||
        !M_GetMSHandle(hero,3dData) || !fn_h3dDataGetCurrentState(M_GetMSHandle(hero,3dData)))
        return NULL;
    return hero;
}

/* I8r2 and its later I3r1 retry: Ray.Position.Z > #14.Position.Z + 5.
 * The highest real runner gives this monotone comparison party semantics.
 * The interpreter still reads both fields, adds five and tests strict >.
 * Neither I8r1's timeout nor I4's subsequent hit test is a player read. */
static HIE_tdstSuperObject *oso_guardian_arena(HIE_tdstSuperObject *actor,void *node,int operand)
{
    HIE_tdstSuperObject *ray,*body,*arena;
    AI_tdstMind *m;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *n;
    int retry=g_ucNRule==1;
    if (!actor || !oso_guardian_fight_bound() || oso_guardian_fight.world ||
        oso_guardian_outro.stopped || oso_guardian_fight.hits>=3 ||
        (g_ucNRule!=2 && !retry) || !(ray=g_stEngineStructure.g_hMainActor) ||
        !oso_std(actor) || oso_std(actor)->otObjectPersonalType!=12 || !oso_guardian_playing() ||
        oso_guardian_fight_key()!=0 || ray!=oso_clark_ray() ||
        actor!=oso_ly_find(13,2,12,"World") ||
        !(body=oso_ly_find(14,11,13,"STN_fayagwod")) || body!=oso_guardian_fight.body ||
        !oso_guardian_fight_body(body) || !(oso_std(body)->ucMiscFlags&GAM_C_Active) ||
        !(arena=GAM_fn_hGetCurrentSector(body)) || arena!=GAM_fn_hGetCurrentSector(actor))
        return NULL;
    m=oso_ly_mind(actor,9,5,20,7,retry ? 3 : 8);
    if (retry && !m) m=oso_ly_mind(actor,9,5,20,8,3);
    if (!oso_ly_rule(m,retry ? 1 : 2)) return NULL;
    table=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    n=retry ? oso_tm_rule(table+2,1,1) : oso_tm_rule(table+7,2,2);
    if (!n || node!=(operand ? n+4 : n) || !oso_tm_arg(n,0,0) || !oso_tm_arg(n+1,1,7) ||
        !oso_tm_arg(n+2,2,15) || !oso_tm_arg(n+3,2,12) || !oso_tm_ref(n+4,ray) ||
        !oso_tm_arg(n+5,9,0) || !oso_tm_arg(n+6,2,0) || !oso_tm_arg(n+7,2,15) ||
        !oso_tm_arg(n+8,2,12) || !oso_tm_ref(n+9,body) || !oso_tm_arg(n+10,9,0) ||
        !oso_tm_arg(n+11,12,5) || !oso_tm_arg(n+12,0,8) || !oso_tm_arg(n+13,2,11) ||
        !oso_tm_arg(n+14,11,0) || !oso_tm_arg(n+15,12,2) || !oso_tm_arg(n+16,4,88) ||
        !oso_tm_arg(n+17,12,1) || !oso_tm_arg(n+18,4,69) || n[19].eType!=28 ||
        n[19].uParam.pComport!=table+3 || n[20].ucDepth) return NULL;
    return arena;
}

static HIE_tdstSuperObject *oso_guardian_highest(HIE_tdstSuperObject *arena)
{
    HIE_tdstSuperObject *best=NULL;
    unsigned live=oso_campaign_live(1)&~oso_fresh_clones();
    float z=0;
    for (unsigned seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_guardian_runner(seat,live,arena);
        const MTH3D_tdstVector *pos;
        if (!hero || !(pos=POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix)) ||
            !oso_coord(pos->xZ) || (best && pos->xZ<=z)) continue;
        best=hero;
        z=pos->xZ;
    }
    return best;
}

static AI_tdstNodeInterpret *oso_guardian_room(HIE_tdstSuperObject *actor,int playing)
{
    HIE_tdstSuperObject *ray,*proxy;
    AI_tdstMind *m;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *n;
    const char *wp;
    void *empty=NULL;
    if (!actor || actor!=oso_guardian_outro.controller || !oso_guardian_outro.stopped ||
        oso_stage!=OSO_ENCOUNTER_RELEASED || oso_terminal_group!=OSO_GUARDIAN_GROUP ||
        !oso_terminal_token || oso_terminal_token!=oso_guardian_fight.token ||
        oso_outer || !oso_guardian_playing() || oso_guardian_fight_key()!=1 ||
        actor!=oso_ly_find(25,16,20,"NIK_OLD_THX") ||
        !(oso_std(actor)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        !(ray=oso_clark_ray()) || !(proxy=oso_ly_find(27,18,22,"NIK_Ray_Helic30")) ||
        (oso_std(proxy)->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !(m=oso_ly_mind(actor,9,120,4147,playing ? 6 : 1,playing ? 4 : 6)) ||
        !oso_ly_rule(m,1) || !oso_ly_cast_link(m,2,actor) || !oso_ly_cast_link(m,3,ray) ||
        !oso_ly_cast_link(m,4,proxy) || !oso_ly_value(m,49,2384,eDsgVarType_Integer,1189) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,3) ||
        !oso_ly_text(m,15,120,0,20461) || !oso_ly_text(m,15,120,1,20462) ||
        !oso_ly_text(m,15,120,2,20463)) return NULL;
    wp=oso_poloc_field(m,1,eDsgVarType_WayPoint,sizeof empty);
    if (wp!=m->p_stDsgMem->p_cDsgMemBuffer+88 || memcmp(wp,&empty,sizeof empty)) return NULL;
    table=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    n=oso_tm_rule(table+5,1,1);
    if (!n || !oso_tm_arg(n,0,0) || !oso_tm_arg(n+1,2,24) || !oso_tm_arg(n+2,11,2) ||
        !oso_tm_arg(n+3,1,75) || !oso_tm_arg(n+4,12,28) || !oso_tm_arg(n+5,0,8) ||
        !oso_tm_arg(n+6,0,0) || n[6].ucDepth!=2 || n[33].ucDepth!=2 ||
        !oso_tm_arg(n+7,2,24) || !oso_tm_ref(n+8,ray) || !oso_tm_arg(n+9,1,78) ||
        !oso_tm_arg(n+10,37,1) || !oso_tm_arg(n+11,0,8) || !oso_tm_arg(n+12,0,0) ||
        !oso_tm_arg(n+13,1,4) || !oso_tm_arg(n+14,2,12) ||
        !oso_tm_ref(n+15,ray) || !oso_tm_arg(n+16,11,16) || !oso_tm_arg(n+17,12,1) ||
        !oso_tm_arg(n+19,2,11) || !oso_tm_arg(n+20,2,12) || !oso_tm_ref(n+21,ray) ||
        !oso_tm_arg(n+22,11,16) || !oso_tm_arg(n+23,12,0) || !oso_tm_arg(n+24,0,9) ||
        !oso_tm_arg(n+25,0,0) || !oso_tm_arg(n+26,1,6) ||
        !oso_tm_arg(n+27,3,43) || !oso_tm_ref(n+28,ray) || !oso_tm_arg(n+29,13,0x3f800000) ||
        !oso_tm_arg(n+31,4,85) || !oso_tm_arg(n+32,0,11) || !oso_tm_arg(n+33,0,9)) return NULL;
    if (playing && (proxy->hFatherDyn!=gp_stDynamicWorld ||
        (oso_std(proxy)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (oso_std(ray)->ulCustomBits&0x12000ul)!=0x12000ul ||
        !oso_tm_arg(n+61,4,84) || !oso_tm_arg(n+62,11,4) || !oso_tm_ref(n+77,ray) ||
        !oso_tm_arg(n+104,2,24) || !oso_tm_arg(n+105,11,3) ||
        !oso_tm_arg(n+106,4,174) || !oso_tm_arg(n+107,12,14) || !oso_tm_arg(n+108,12,1) ||
        !oso_tm_arg(n+109,2,24) || !oso_tm_arg(n+110,11,3) ||
        !oso_tm_arg(n+111,4,174) || !oso_tm_arg(n+112,12,17) || !oso_tm_arg(n+113,12,1) ||
        !oso_tm_arg(n+157,4,69) || n[158].eType!=28 || n[158].uParam.pComport!=table+3))
        return NULL;
    return n;
}

/* Reselect in seat order. P1 in the room is a real visitor for the 6->4
 * scene even though neither of the player's operands needs redirecting. */
static HIE_tdstSuperObject *oso_guardian_visitor(HIE_tdstSuperObject *actor)
{
    HIE_tdstSuperObject *room=GAM_fn_hGetCurrentSector(actor);
    unsigned live=oso_campaign_live(1)&~oso_fresh_clones();
    if (!room) return NULL;
    for (unsigned seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_guardian_runner(seat,live,room);
        if (hero) return hero;
    }
    return NULL;
}

#if defined(RAYMAN2_REGRESS) && defined(OSO_TARGETING_H)
static int oso_fr_idle(AI_tdstIntelligence *);
extern void oso_director_change(void *,int,void *,void *);

/* PC I2r3 switches to period one and I6. Both I6 rules loop forever:
 * steering/contact and particles, with no C75(29) or outgoing edge.
 * Track the actual scoped chase, not the closest seat after a casualty.
 * A live target change is normal; I22/clip 143 alone is not a death. */
static int oso_guardian_lost(unsigned deaths)
{
    OsoGuardianFight *g=&oso_guardian_fight;
    unsigned bit;
    if (!g->pursuit || g->pursuit>4 || !g->lease || g->root!=gp_stDynamicWorld) return 0;
    bit=1u<<(g->pursuit-1);
    return (!(oso_active_roster()&bit) || (deaths&bit) ||
            oso_actor_generation(g->pursuit)!=g->lease) &&
           (oso_campaign_live(1)&~oso_fresh_clones()&~bit);
}

static AI_tdstMind *oso_guardian_chase(HIE_tdstSuperObject *so)
{
    OsoGuardianFight *g=&oso_guardian_fight;
    AI_tdstMind *m;
    AI_tdstComport *t;
    AI_tdstNodeInterpret *n,*enter,*run,*init;
    MS_tdxHandleToStandardGame st;
    if (!so || so!=g->body || g->behavior!=6 || !oso_guardian_fight_bound() ||
        !oso_boss_active() || oso_life.token!=g->token || !oso_guardian_playing() ||
        oso_encounter_waiting() || oso_guardian_outro.stopped ||
        g->hits>=3 || oso_guardian_fight_key()!=0 || so!=oso_ly_find(14,11,13,"STN_fayagwod") ||
        !(st=oso_guardian_fight_body(so)) || (st->ucMiscFlags&OSO_GUARDIAN_FLAGS)!=6u ||
        st->ucHitPoints!=oso_guardian_fight_hp(st->ucHitPointsMax) ||
        !M_GetMSHandle(so,3dData) || M_GetMSHandle(so,3dData)->ucBrainComputationFrequency!=1 ||
        !(m=oso_ly_mind(so,7,17,84,2,6)) || !oso_fr_idle(m->p_stIntelligence) ||
        !oso_ly_value(m,12,64,eDsgVarType_Integer,g->hits)) return NULL;
    t=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    init=oso_tm_rule(t,1,1);
    run=oso_tm_rule(t+1,1,5);
    enter=oso_tm_rule(t+1,3,5);
    n=oso_tm_rule(t+5,1,2);
    if (!init || !run || !enter || !n || t[1].p_stSchedule || t[5].p_stSchedule ||
        !oso_tm_arg(init+4,4,341) || !oso_tm_arg(init+5,12,2) ||
        init[117].eType!=28 || init[117].uParam.pComport!=t+1 ||
        !oso_tm_arg(enter+17,4,341) || !oso_tm_arg(enter+18,12,1) ||
        !oso_tm_arg(enter+19,4,69) || enter[20].eType!=28 || enter[20].uParam.pComport!=t+5 ||
        !oso_tm_arg(run+14,1,75) || !oso_tm_arg(run+15,12,29) ||
        !oso_tm_arg(run+38,4,5) || !oso_tm_arg(run+39,0,11) || !oso_tm_arg(run+40,12,13) ||
        !oso_tm_arg(n+4,4,182) || !oso_tm_arg(n+8,0,12) || !oso_tm_arg(n+14,3,3) ||
        !oso_tm_arg(n+16,13,0x40400000) || !oso_tm_arg(n+20,4,232) ||
        !oso_tm_arg(n+21,12,255) || !oso_tm_arg(n+22,12,52) || !oso_tm_arg(n+25,4,233) ||
        !oso_tm_arg(n+26,12,255) || !oso_tm_arg(n+27,12,0) || n[32].ucDepth) return NULL;
    return m;
}

static int oso_guardian_pursuit(HIE_tdstSuperObject *so,void *tree)
{
    OsoGuardianFight *g=&oso_guardian_fight;
    AI_tdstMind *m;
    unsigned seat;
    if (g_ucNRule!=1 || oso_enemy.actor!=so || !oso_enemy.target || oso_enemy.spatial_only ||
        !(m=oso_guardian_chase(so)) || !oso_ly_rule(m,1) ||
        tree!=oso_tm_rule(m->p_stIntelligence->p_stCurrentComport,1,2)) return 0;
    if (oso_guardian_lost(oso_campaign_deaths())) {
        /* Don't run the old catch on the survivor or change the table
         * during its traversal. Recheck after the final LIFE callbacks. */
        g->retry=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        return 1;
    }
    for (seat=1;seat<=4;++seat) if (oso_player_actor(seat)==oso_enemy.target) {
        if (oso_campaign_live(1)&~oso_fresh_clones()&(1u<<(seat-1))) {
            g->pursuit=seat;
            g->lease=oso_actor_generation(seat);
            g->root=gp_stDynamicWorld;
        }
        break;
    }
    return 0;
}

static void oso_guardian_resume(void)
{
    HIE_tdstSuperObject *so=oso_guardian_fight.body;
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    AI_tdstComport *old;
    if (!oso_guardian_lost((unsigned)oso_dead_mask()) || !(m=oso_guardian_chase(so))) return;
    ai=m->p_stIntelligence;
    old=ai->p_stCurrentComport;
    /* Return to the actual predecessor. I2 reads the existing waypoint
     * direction and handles any real bit 29 on its next native turn. */
    if (!fn_ucChangeComportIntell(ai,ai->p_stPrevComport)) return;
    fn_v3dDataSetBrainComputationFrequency(M_GetMSHandle(so,3dData),2);
    oso_guardian_capture_target=(OsoGuardianContact){0};
    oso_director_change(so,0,ai,old);
}
#endif

/* Water_20 #23 B9r1. A survivor can satisfy the landing test before
 * P1's native P79/P92. The following P67/P68 replace fixed Ray's running
 * death script with I21/R2. Retry the fresh rule until life has the event;
 * a vacant template and an already notified casualty need no delay. */
static int oso_axel_defer(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n)
{
    HIE_tdstSuperObject *ray;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *hero;
    AI_tdstScriptAI *reflex;
    AI_tdstComport *intel;
    if (!actor || actor!=oso_enemy.actor || !oso_enemy.spatial_only || !n || g_ucNRule!=1 ||
        !(st=oso_std(actor)) || !(st->ulCustomBits&(1ul<<28)) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Water_20") ||
        (oso_campaign_deaths()&1u) || !(ray=oso_clark_ray()) || ray!=oso_player_actor(1) ||
        !(st=oso_std(ray)) || !(st->ucMiscFlags&GAM_C_Active) || !st->ucHitPointsMax ||
        (st->ucHitPoints && !oso_hero_terminal(ray)) || !oso_axel_target(actor) ||
        n!=oso_clark_nodes(oso_ly_mind(actor,9,16,80,3,9),1,1) ||
        !(hero=oso_mine_movie_mind(ray,46,0,0,115,523)) || !hero->p_stReflex ||
        !hero->p_stReflex->p_p_stScriptAI || !(reflex=*hero->p_stReflex->p_p_stScriptAI) ||
        reflex->ulNbComport!=16 || !reflex->p_stComport) return 0;
    intel=(*hero->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    return oso_tm_arg(n,0,0) && oso_tm_arg(n+1,1,1) && oso_tm_arg(n+2,1,68) &&
           oso_tm_ref(n+3,ray) && n[4].eType==28 && n[4].uParam.pComport==intel+7 &&
           oso_tm_arg(n+5,2,24) && oso_tm_ref(n+6,ray) && oso_tm_arg(n+7,1,27) &&
           oso_tm_arg(n+8,0,8) && oso_tm_arg(n+98,4,67) && oso_tm_ref(n+99,ray) &&
           n[100].eType==28 && n[100].uParam.pComport==intel+20 &&
           oso_tm_arg(n+101,4,68) && oso_tm_ref(n+102,ray) && n[103].eType==28 &&
           n[103].uParam.pComport==(AI_tdstComport *)reflex->p_stComport+1;
}

/* The relay can publish empty presence between the host's pause poll
 * and AI. Council #22 I2r1 clears its one-shot 99 before ChangeMap,
 * which cannot succeed without a survivor. Leave that mailbox intact
 * for the next occupied turn. #13 and all other signals run normally. */
static int oso_council_defer(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n)
{
    MS_tdxHandleToStandardGame st;
    const char *expected;
    if (!actor || !n || g_ucNRule!=1 || !oso_visit_started ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Nego_10") ||
        !(st=oso_std(actor)) || st->otObjectPersonalType!=21 || st->ucHitPointsMax!=99 ||
        !oso_director_host() || !(expected=getenv("OSO_EXPECT_MAP")) || !*expected ||
        actor!=oso_ly_find(22,15,17,"NIK_Ptizetre_nego_cine") ||
        n!=oso_clark_nodes(oso_ly_mind(actor,2,5,14,1,2),1,1)) return 0;
    return oso_tm_arg(n,2,11) && oso_tm_arg(n+1,11,0) &&
           oso_tm_arg(n+2,3,46) && oso_tm_arg(n+3,0,11) &&
           oso_tm_arg(n+9,4,6) && oso_tm_arg(n+10,0,11) && oso_tm_arg(n+11,12,0) &&
           oso_tm_arg(n+155,1,4) && oso_tm_arg(n+156,11,0) && oso_tm_arg(n+157,12,99);
}

/* Poloc's I2r1 consumes the final 99 before ChangeMap can reject an empty
 * party. Leave that single poll to the next occupied turn. The controller,
 * votes, mask grant and map request all remain native. */
    static const struct {
        const char *map,*name;
        long id,family,model;
        unsigned grant,key,change;
    } oso_poloc_sites[]={
        {"Poloc_10","NIK_Cine_Polochus",15,12,14,38,1112,308},
        {"Poloc_20","NIK_Cine_Poloc",14,11,13,142,1113,308},
        {"Poloc_30","NIK_cine_poloc2",14,11,13,30,1114,309},
        {"Poloc_40","NIK_cine_poloc2",13,11,12,53,1115,309}
    };
static int oso_poloc_exit_site(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n,int poll)
{
    if (!actor || !n || (poll && g_ucNRule!=1) || !oso_visit_started) return 0;
    for (unsigned i=0;i<sizeof oso_poloc_sites/sizeof oso_poloc_sites[0];++i) {
        const char *expected;
        MS_tdxHandleToStandardGame st;
        AI_tdstMind *m;
        unsigned x=oso_poloc_sites[i].change;
        if (!oso_director_map_equal(g_stEngineStructure.szLevelName,oso_poloc_sites[i].map)) continue;
        if (!oso_director_host() || !(expected=getenv("OSO_EXPECT_MAP")) || !*expected ||
            !(st=oso_std(actor)) || st->ucHitPointsMax!=99 ||
            actor!=oso_ly_find(oso_poloc_sites[i].id,oso_poloc_sites[i].family,oso_poloc_sites[i].model,oso_poloc_sites[i].name) ||
            !(m=oso_ly_mind(actor,2,7,25,1,2)) || (poll && n!=oso_clark_nodes(m,1,1)) ||
            oso_poloc_field(m,0,eDsgVarType_0To255,1)!=m->p_stDsgMem->p_cDsgMemBuffer+24)
            return 0;
        /* TreeInterpret has no length. Walk the native terminated stream
         * before indexing its tail, stopping even on a premature end. */
        for (unsigned j=0;j<=x+1;++j)
            if (!n[j].ucDepth || n[j].eType==E_ti_EndTree) return 0;
        return oso_tm_arg(n,2,11) && oso_tm_arg(n+1,11,0) && oso_tm_arg(n+2,3,46) &&
            oso_tm_arg(n+3,0,11) && oso_tm_arg(n+9,4,6) && oso_tm_arg(n+10,0,11) &&
            oso_tm_arg(n+11,12,0) && oso_tm_arg(n+oso_poloc_sites[i].grant,12,oso_poloc_sites[i].key) &&
            oso_tm_arg(n+x-11,1,4) && oso_tm_arg(n+x-10,11,0) && oso_tm_arg(n+x-9,12,99) &&
            oso_tm_arg(n+x-3,4,343) && oso_tm_arg(n+x-2,11,5) && oso_tm_arg(n+x-1,11,6) &&
            oso_tm_arg(n+x,4,eProc_ChangeMap) && n[x+1].eType==E_ti_String &&
            n[x+1].uParam.szString && !strncmp(n[x+1].uParam.szString,"raycap",sizeof "raycap") &&
            oso_clark_bit(oso_poloc_sites[i].key)==1;
    }
    return 0;
}

static int oso_poloc_hold_exit(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *n)
{
    return oso_poloc_exit_site(actor,n,1);
}

/* Only a completed PC P6 send can suspend the six-rule cleanup. The
 * receiver still owns the read, clear and request, including P667. */
static struct {
    HIE_tdstSuperObject *movie,*body,*world;
    AI_tdstMind *sender,*receiver;
    void *object;
    unsigned phase;
} oso_poloc_pending;

static void oso_poloc_forget(void)
{
    memset(&oso_poloc_pending,0,sizeof oso_poloc_pending);
}

static int oso_poloc_nodes_to(AI_tdstNodeInterpret *n,unsigned last)
{
    if (!n) return 0;
    for (unsigned j=0;j<=last;j++)
        if (!n[j].ucDepth || n[j].eType==E_ti_EndTree) return 0;
    return 1;
}

static int oso_poloc_pair(void *actor,void *cursor,void *object,unsigned phase,int cleanup)
{
    AI_tdstMind *m,*receiver;
    AI_tdstNodeInterpret *n,*poll;
    HIE_tdstSuperObject *body;
    unsigned id,send=phase==8 ? 782 : 810;
    if (!actor || !cursor || !object || !oso_visit_started || oso_life_wiped()) return 0;
    for (unsigned i=0;i<4;i++) {
        if (!oso_director_map_equal(g_stEngineStructure.szLevelName,oso_poloc_sites[i].map)) continue;
        id=(i==0 || i==3) ? 12 : 13;
        if (actor!=oso_ly_find(id,10,id-1,"NIK_OLD_THX") ||
            !(m=oso_ly_mind(actor,9,120,4147,cleanup ? phase : phase==8 ? 4 : 6,cleanup ? 2 : phase)) ||
            !oso_ly_value(m,49,2384,eDsgVarType_Integer,oso_poloc_sites[i].key) ||
            !(body=oso_ly_find(oso_poloc_sites[i].id,oso_poloc_sites[i].family,oso_poloc_sites[i].model,oso_poloc_sites[i].name)) ||
            !oso_ly_link(m,4,100,body) || object!=HIE_fn_hGetSuperObjectObject(body) ||
            !(receiver=oso_ly_mind(body,2,7,25,1,2))) return 0;
        AI_tdstComport *c=receiver->p_stIntelligence->p_stCurrentComport;
        if (c->ucNbRules!=1 || !c->p_stRules || !(poll=c->p_stRules->p_stNodeInterpret) ||
            !oso_poloc_exit_site(body,poll,0)) return 0;
        if (cleanup) {
            n=oso_clark_nodes(m,1,6);
            return actor==oso_poloc_pending.movie && body==oso_poloc_pending.body &&
                m==oso_poloc_pending.sender && receiver==oso_poloc_pending.receiver &&
                gp_stDynamicWorld==oso_poloc_pending.world && cursor==n &&
                oso_ly_value(m,110,2608,eDsgVarType_Integer,1) && oso_poloc_nodes_to(n,47) &&
                oso_tm_arg(n+41,4,6) && oso_tm_arg(n+42,11,4) && oso_tm_arg(n+43,12,1) &&
                oso_tm_arg(n+44,5,0) && oso_tm_arg(n+45,12,30) &&
                oso_tm_arg(n+46,4,85) && oso_tm_arg(n+47,11,4);
        }
        n=phase==8 ? oso_clark_nodes(m,2,5) : oso_clark_nodes(m,3,6);
        if (!oso_poloc_nodes_to(n,send+2) || cursor!=n+send+3 ||
            !oso_tm_arg(n+send,4,6) || !oso_tm_arg(n+send+1,11,4) ||
            !oso_tm_arg(n+send+2,11,96) || !oso_ly_value(m,96,2520,eDsgVarType_Integer,99)) return 0;
        oso_poloc_pending.movie=actor;
        oso_poloc_pending.body=body;
        oso_poloc_pending.world=gp_stDynamicWorld;
        oso_poloc_pending.sender=m;
        oso_poloc_pending.receiver=receiver;
        oso_poloc_pending.object=object;
        oso_poloc_pending.phase=phase;
        return 1;
    }
    return 0;
}

static void oso_poloc_write(void *actor,void *next,void *object,unsigned value)
{
    if (object && object==oso_poloc_pending.object) oso_poloc_forget();
    if (value==99 && (g_ucNRule==2 || g_ucNRule==3))
        oso_poloc_pair(actor,next,object,g_ucNRule==2 ? 8 : 4,0);
}

static int oso_poloc_cleanup(void *actor,void *root)
{
    if (!actor || actor!=oso_poloc_pending.movie) return 0;
    if (oso_poloc_pair(actor,root,oso_poloc_pending.object,oso_poloc_pending.phase,1)) return 1;
    oso_poloc_forget();
    return 0;
}


/* The main sector can stay active with only a dead or vacant Ray inside.
 * Falling back to his literal can pass #13's height test, or let #25 I6
 * clear d16 and deactivate itself (P85) before a survivor arrives. Skip
 * only the verified fresh poll; let the next normal AI turn retry it. */
int oso_guardian_defer(void *actor,void *tree)
{
    HIE_tdstSuperObject *arena;
    if (!oso_active_roster() &&
        (oso_council_defer(actor,tree) || oso_poloc_hold_exit(actor,tree))) return 1;
    if (oso_axel_defer(actor,tree)) return 1;
    if (!oso_guardian_fight.token || !actor || !tree) return 0;
#if defined(RAYMAN2_REGRESS) && defined(OSO_TARGETING_H)
    if (actor==oso_guardian_fight.body && oso_guardian_fight.behavior==6)
        return oso_guardian_pursuit(actor,tree);
#endif
    if (actor==oso_guardian_outro.controller)
        return tree==oso_guardian_room(actor,0) && !oso_guardian_visitor(actor);
    arena=oso_guardian_arena(actor,tree,0);
    return arena && !oso_guardian_highest(arena);
}

/* C78 and F43 only. The d16 handshake (15/21) belongs to the cinematic
 * cast: E104 restores only fixed Ray. Never leave a guest with d16 off.
 * Neither side of the d3 == Ray cast check nor any activation is routed. */
void *oso_guardian_player_ref(void *actor,void *node,void *original)
{
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *hero,*arena,*ray;
    if (!oso_guardian_fight.token || !original) return original;
    if (actor!=oso_guardian_outro.controller) {
        ray=g_stEngineStructure.g_hMainActor;
        if (!ray || original!=HIE_fn_hGetSuperObjectObject(ray) ||
            !(arena=oso_guardian_arena(actor,node,1)) || !(hero=oso_guardian_highest(arena)))
            return original;
        return HIE_fn_hGetSuperObjectObject(hero);
    }
    if (!(n=oso_guardian_room(actor,0)) ||
        (node!=n+8 && node!=n+28) ||
        original!=n[8].uParam.p_stEngObjValue || !(hero=oso_guardian_visitor(actor)) ||
        hero==g_stEngineStructure.g_hMainActor)
        return original;
    return HIE_fn_hGetSuperObjectObject(hero);
}

/* I6 locks d3 with P174(14/17) but has no change-to-reflex-14 instruction.
 * Recognize only the real 6->4 with its active proxy and locked cast. */
static int oso_guardian_movie_locked(void *actor)
{
    return oso_guardian_room(actor,1) && oso_guardian_visitor(actor);
}
#endif
