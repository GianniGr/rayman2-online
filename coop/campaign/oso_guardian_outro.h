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

/* The main sector can stay active with only a dead or vacant Ray inside.
 * Falling back to his literal can pass #13's height test, or let #25 I6
 * clear d16 and deactivate itself (P85) before a survivor arrives. Skip
 * only the verified fresh poll; let the next normal AI turn retry it. */
int oso_guardian_defer(void *actor,void *tree)
{
    HIE_tdstSuperObject *arena;
    if (!oso_guardian_fight.token || !actor || !tree) return 0;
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
