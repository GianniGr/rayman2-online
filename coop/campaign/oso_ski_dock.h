/* Ski_10 PC #83, I2r2 @10a157. Only n1..12 are a read-only condition.
 * The original interpreter owns both mask/ZDE branches and all of r3. */
#ifndef OSO_SKI_DOCK_H
#define OSO_SKI_DOCK_H
#ifdef RAYMAN2_REGRESS
extern int oso_vent_clone(unsigned,HIE_tdstSuperObject *);

/* Pin the whole rule through EndTree, including the two 0x18020 writes.
 * FNV over depth/type/operand; normalize only verified Ray and I2 refs.
 * uwNodeToSkip is runtime cache, not part of the retail signature. */
static int oso_ski_dock_shape(AI_tdstNodeInterpret *n,tdstEngineObject *ray,AI_tdstComport *i2)
{
    uint32_t hash=2166136261u;
    for (unsigned i=0;i<45;i++) {
        uint32_t value=n[i].uParam.lValue;
        if (!n[i].ucDepth || n[i].eType==E_ti_EndTree) return 0;
        if (i==5 || i==8 || i==11) {
            if (n[i].eType!=E_ti_PersoRef || n[i].uParam.p_stEngObjValue!=ray) return 0;
            value=1;
        } else if (i==12) {
            if (n[i].eType!=E_ti_ComportRef || n[i].uParam.pComport!=i2) return 0;
            value=2;
        }
        hash=(hash^n[i].ucDepth)*16777619u;
        hash=(hash^n[i].eType)*16777619u;
        hash=(hash^value)*16777619u;
    }
    return !n[45].ucDepth && n[45].eType==E_ti_EndTree && hash==0xbd460fe3u;
}

/* Always.c verifies the actual pool slot and per-seat clone storage.
 * A second wrapper sharing a pose or a ground report is not a rider. */
static int oso_ski_dock_private(unsigned seat,HIE_tdstSuperObject *hero,HIE_tdstSuperObject *main)
{
    if (!oso_vent_clone(seat,hero) ||
        !oso_mushroom_private(HIE_fn_hGetSuperObjectObject(hero),HIE_fn_hGetSuperObjectObject(main)))
        return 0;
    for (unsigned i=1;i<=4;i++) if (i!=seat) {
        HIE_tdstSuperObject *peer=i==1 ? main : oso_player_actor(i);
        if (peer && (hero->hGlobalMatrix==peer->hGlobalMatrix ||
                     oso_life_dyn(hero)==oso_life_dyn(peer))) return 0;
    }
    return 1;
}

/* One synchronous evaluation. No stored winner, seat handoff or mutation
 * of shared script nodes. A closer jumping Ray cannot hide a valid guest. */
int oso_ski_dock(HIE_tdstSuperObject *so,AI_tdstNodeInterpret **args,long *result)
{
    HIE_tdstSuperObject *cage,*main;
    AI_tdstMind *lock,*target,*ray;
    AI_tdstNodeInterpret *n,copy[14];
    AI_tdstComport *states;
    unsigned live;
    if (!oso_ski_fixed(so,83,19,42) || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Ski_10") ||
        !oso_director_host() || !(lock=oso_ly_mind(so,2,3,20,1,2)) ||
        !(n=oso_clark_nodes(lock,2,3)) || *args!=n+2 ||
        so!=oso_ly_find(83,19,42,"MIC_BlindeurDeCage") ||
        !(main=oso_clark_ray()) || !(ray=oso_mine_movie_mind(main,46,0,0,115,523)) ||
        !oso_ski_dock_shape(n,HIE_fn_hGetSuperObjectObject(main),
                            (AI_tdstComport *)(*ray->p_stIntelligence->p_p_stScriptAI)->p_stComport+1) ||
        !(cage=oso_ly_find(54,18,22,"SDZ_Cage")) || !oso_ly_link(lock,1,4,cage) ||
        !oso_clark_radius(lock,0,0,10.0f) ||
        !(target=oso_mine_movie_mind(cage,8,0,0,9,33)) ||
        !oso_ly_value(target,0,0,eDsgVarType_Integer,852)) return 0;
    /* A protected cage sleeps in I6 with NoAI set; I2 listens for hits.
     * Leave the spent cage and subsequent cinematic entirely native. */
    states=(*target->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    if (target->p_stIntelligence->p_stCurrentComport!=states+5 &&
        target->p_stIntelligence->p_stCurrentComport!=states+1) return 0;
    *args=n+13;
    *result=0;
    if (!oso_clark_free() || !oso_ski_bound() || oso_ski.phase || oso_ski.hero!=main ||
        !oso_ski.session || !oso_ski.revision || !so->hGlobalMatrix || g_hCurrentSuperObjPerso ||
        !oso_world_required() || oso_world_preview.active || oso_clark_bit(852)!=0 ||
        cage->hFatherDyn!=gp_stDynamicWorld || !oso_ski_fixed(cage,54,18,22) ||
        (oso_std(cage)->ulCustomBits&GAM_C_CustBitAIUser1)) return 1;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    for (unsigned seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
        tdstEngineObject *obj;
        unsigned long owner=oso_owner_id(seat-1);
        uint64_t lease=oso_actor_generation(seat);
        long ok=0;
        if (!hero || hero!=oso_ski.native->slot[seat-1].actor ||
            lease!=oso_ski.native->slot[seat-1].lease || hero->hFatherDyn!=gp_stDynamicWorld ||
            HIE_fn_SO_bIsSuperimposed(hero) || !oso_life_dyn(hero) ||
            (oso_std(hero)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic)) ||
            !(obj=HIE_fn_hGetSuperObjectObject(hero)) ||
            (seat==1 ? lease!=oso_ski.native->localLease : !oso_ski_dock_private(seat,hero,main)))
            continue;
        /* n13 (Then) bounds the native short-circuit scan. Evaluate the
         * real Lesser/F3, Ultra/C27 and C68; never synthesize their values. */
        memcpy(copy,n,sizeof copy);
        for (unsigned i=0;i<14;i++) copy[i].uwNodeToSkip=0;
        copy[5].uParam.p_stEngObjValue=copy[8].uParam.p_stEngObjValue=
            copy[11].uParam.p_stEngObjValue=obj;
        if (fn_p_stBooleanCondition(so,copy+2,&ok)!=copy+13) return 1;
        if (!ok) continue;
        if (!oso_ski_bound() || owner!=oso_owner_id(seat-1) || lease!=oso_actor_generation(seat) ||
            hero!=oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones()) ||
            (seat!=1 && !oso_direct_connection(seat))) return 1;
        *result=ok;
        oso_ai_observe(so,2,"SKI_DOCK_SEAT",(int)seat);
        break;
    }
    return 1;
}
#endif
#endif
