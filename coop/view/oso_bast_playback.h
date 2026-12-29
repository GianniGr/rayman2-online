/* GameEng.c after oso_director.h. Paired with the exact AI/Cond.c hook. */
#ifndef OSO_BAST_PLAYBACK_H
#define OSO_BAST_PLAYBACK_H
#if defined(OSO_BAST_PLAYBACK) && OSO_BAST_PLAYBACK == 1
#include <stdint.h>
#include <string.h>

/* Current authenticated guest WORLD/SCENE, visit, level and controller.
 * The transport must expire retained pairs and invalidate on release. */
extern int oso_movie_opening(unsigned long actor,unsigned long *start);

/* PC rule fingerprints, through EndTree. Ignore the mutable skip cache
 * and relocated addresses. Check the actual start links separately.
 * See bast_playback_profiles.py for the input images and normalization. */
static AI_tdstNodeInterpret *oso_bast_rule(AI_tdstMind *mind,unsigned length,uint32_t expected)
{
    AI_tdstIntelligence *ai=mind->p_stIntelligence;
    AI_tdstComport *c=ai->p_stCurrentComport;
    AI_tdstNodeInterpret *tree;
    uint32_t hash=2166136261u;
    unsigned i;
    if (mind->p_stReflex || !mind->p_stAIModel ||
        ai->p_p_stScriptAI!=&mind->p_stAIModel->p_stScriptAIIntell ||
        mind->p_stDsgMem->p_p_stDsgVar!=&mind->p_stAIModel->p_stDsgVar ||
        !ai->p_stActionTable || ai->p_stActionTable->ucNbEntriesUsed ||
        c->p_stSchedule || c->ucNbRules!=1 || !c->p_stRules ||
        !(tree=c->p_stRules->p_stNodeInterpret)) return NULL;
    for (i=0;i<=length;i++) {
        unsigned type=tree[i].eType,depth=tree[i].ucDepth;
        uint32_t value=(uint32_t)tree[i].uParam.lValue;
        if (i==length ? (depth || type!=8) : (!depth || type==8)) return NULL;
        if (type==22 || type==23 || type==24 || type==28 || type==32) value=0;
        hash=(hash^depth)*16777619u;
        hash=(hash^type)*16777619u;
        hash=(hash^value)*16777619u;
    }
    return hash==expected ? tree : NULL;
}

static int oso_bast_switch(HIE_tdstSuperObject *actor,void *args,void *after)
{
    AI_tdstMind *gate;
    AI_tdstNodeInterpret *check;
    const char *field;
    const float limit=7.5f;
    /* Reuse the director's fixed-ID lookup across BOTH roots, live
     * intelligence transition checks and typed, bounded DSG readers. */
    if (actor!=oso_ly_find(105,32,53,"OLP_switch_auto_intro") ||
        !actor->hGlobalMatrix || (oso_std(actor)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        !(gate=oso_ly_mind(actor,3,4,10,1,2)) || !oso_ly_rule(gate,1) ||
        !(check=oso_bast_rule(gate,23,0xfc060647u)) ||
        args!=check+5 || after!=check+8 ||
        !(field=oso_poloc_field(gate,0,eDsgVarType_Float,sizeof limit)) ||
        field!=gate->p_stDsgMem->p_cDsgMemBuffer || memcmp(field,&limit,sizeof limit) ||
        !oso_ly_value(gate,1,9,eDsgVarType_Boolean,0) ||
        !oso_ly_value(gate,2,8,eDsgVarType_Boolean,1)) return 0;
    return 1;
}

static int oso_bast_waiting(HIE_tdstSuperObject *actor)
{
    static const unsigned hero_refs[]={8,15,21,28,77,81,90,117};
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO,*thx;
    AI_tdstMind *mind;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *poll;
    unsigned i;
    /* #102 I1->I6 must still be waiting on THIS switch, for this hero.
     * d14>0 takes the playback branch; d49 identifies this instance only. */
    if (!hero || g_stEngineStructure.g_hNextMainActor ||
        hero!=oso_ly_find(1,0,0,"Rayman") || !hero->hGlobalMatrix ||
        !(thx=oso_ly_find(102,35,50,"SDZ_THX_Sbire")) ||
        !(mind=oso_ly_mind(thx,9,120,4147,1,6)) ||
        !oso_ly_cast_link(mind,2,actor) || !oso_ly_cast_link(mind,3,hero) ||
        !oso_ly_value(mind,14,4141,eDsgVarType_0To255,2) ||
        !oso_ly_value(mind,49,2384,eDsgVarType_Integer,1094) ||
        !(poll=oso_bast_rule(mind,281,0xe3868500u))) return 0;
    table=(*mind->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    for (i=0;i<sizeof hero_refs/sizeof hero_refs[0];++i)
        if (poll[hero_refs[i]].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(hero)) return 0;
    return poll[158].uParam.pComport==table+3 && poll[163].uParam.pComport==table+1 &&
           poll[278].uParam.pComport==table+7 && table[3].ucNbRules==6;
}

#ifdef OSO_CONTACT_GUEST
extern int oso_bast_arm(unsigned long,unsigned long);
extern int oso_bast_begin(unsigned long,unsigned long);
extern int oso_bast_released(void);

/* Compare saved identities only. All dereferences use live lookups. */
static struct {
    uintptr_t root,gate,controller,hero,mind;
    unsigned long epoch,token,start;
    int player,consumed,joining;
    uintptr_t camera;
    uint64_t generation;
    unsigned long frame;
} oso_bast_local;

extern int oso_bast_join_source(unsigned long,unsigned long);
extern int oso_bast_join_arm(unsigned long,unsigned long);

/* Run at the native comparison and again at I6, before view placement.
 * The previous camera pass must already have released local ownership.
 * Confirm the source cast in WORLD as well as the local typed AI links:
 * #105 on the host may already be retired, the guest switch is local. */
static int oso_bast_viewer(unsigned long token,unsigned long start,int reading)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    unsigned long stamp,frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    long hp[2],count,partial;
    unsigned found=0;
    tdxHandleToViewportManagement view=(tdxHandleToViewportManagement)g_stEngineStructure.a_hViewportArray;
    HIE_tdstSuperObject *cam,*hero=GAM_g_hMainCharacterSO;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleToCineinfo binding;
    uint64_t generation;
    if (!oso_bast_join_source(token,start) || frame<2 || frame>24 ||
        !hero || hero!=g_stEngineStructure.g_hMainActor || hero!=oso_player_actor(oso_seat()) ||
        !(generation=oso_actor_generation(oso_seat())) ||
        oso_new_camera_visit || oso_watch.mode!=OSO_CAM_SCENE || oso_watch.target ||
        oso_view_slot || oso_waiting_owner.seat || oso_rendered_owner.seat ||
        !view || !view->bValid || !(cam=view->hCamera) || !cam->hGlobalMatrix ||
        cam!=g_stEngineStructure.h_StdCamCaracter || !(st=oso_std(cam)) ||
        st->otObjectPersonalType!=1 || st->otObjectFamilyType!=1 || st->otObjectModelType!=1 ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) || !oso_slide_rule(cam,11,9) ||
        !(binding=M_GetMSHandle(cam,Cineinfo)) || !binding->hCurrent ||
        binding->hCurrent->hSuperObjectTargeted!=hero ||
        (reading && (oso_bast_local.camera!=(uintptr_t)cam ||
                     oso_bast_local.generation!=generation || frame<oso_bast_local.frame)) ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&count,&partial) ||
        partial || stamp!=oso_snapshot_tick()) return 0;
    for (long i=0;i<count;i++) {
        const OsoEntity *e=rows+i;
        if (e->id<102 || e->id>104) continue;
        if ((e->flags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active)
            return 0;
        if (e->id==102 && !strcmp(e->family,"Gen_Cinematique") && !strcmp(e->model,"OLD_THX")) found|=1;
        if (e->id==103 && !strcmp(e->family,"pirate_sbire_ci") && !strcmp(e->model,"MOM_pirate_sbir")) found|=2;
        if (e->id==104 && !strcmp(e->family,"Gen_MIC") && !strcmp(e->model,"MIC_GenCamera")) found|=4;
    }
    return found==7;
}


/* #105 I2 sets bit 28; #102 I6r1 can read it on a later AI pass.
 * The profiled rule has just one such test. Veto only this positive
 * native read; leave the switch, the hero and all other callers alone. */
int oso_bast_stale(void *caller,void *target)
{
    AI_tdstMind *m;
    if (!caller || !target || !oso_seat() || g_stEngineStructure.xDemoMode ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        caller!=oso_ly_find(102,35,50,"SDZ_THX_Sbire") ||
        target!=oso_ly_find(105,32,53,"OLP_switch_auto_intro") ||
        !(m=oso_ly_mind(caller,9,120,4147,1,6)) || !oso_ly_rule(m,1) ||
        !oso_ly_cast_link(m,2,target)) return 0;
    if (oso_bast_local.consumed || oso_bast_local.player!=oso_seat() ||
        oso_bast_local.mind!=(uintptr_t)m ||
        oso_bast_local.gate!=(uintptr_t)target || oso_bast_local.controller!=(uintptr_t)caller ||
        oso_bast_local.root!=(uintptr_t)gp_stDynamicWorld ||
        oso_bast_local.hero!=(uintptr_t)GAM_g_hMainCharacterSO ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || GAM_g_bEngineFrozen ||
        GAM_g_bInGameMenu || !oso_bast_waiting(target) ||
        (oso_bast_local.joining && !oso_bast_viewer(oso_bast_local.token,oso_bast_local.start,1)) ||
        !oso_bast_begin(oso_bast_local.token,oso_bast_local.start)) return 1;
    oso_bast_local.consumed=1;
    oso_bast_local.epoch=oso_snapshot_epoch();
    return 0;
}

/* A released guest can take the ordinary unlocked I4r2 Enter branch
 * once. The native script still tests World[42], d49 and d11, runs I8
 * and performs its own handback. Never feed the timed alternate poll. */
long oso_bast_button(void *actor,void *entry,void *next,long native)
{
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *world;
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    unsigned key,alternate;
    int locked=native && oso_bast_local.token && oso_scene_id()==oso_bast_local.token;
    if (!oso_bast_local.consumed || (uintptr_t)actor!=oso_bast_local.controller ||
        oso_seat()!=oso_bast_local.player || oso_snapshot_epoch()!=oso_bast_local.epoch ||
        !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=20 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+20 ||
        (!locked && !oso_bast_released()) || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || GAM_g_bEngineFrozen ||
        GAM_g_bInGameMenu || oso_local_menu_open() || g_stEngineStructure.g_hNextMainActor ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        (uintptr_t)gp_stDynamicWorld!=oso_bast_local.root ||
        (uintptr_t)GAM_g_hMainCharacterSO!=oso_bast_local.hero ||
        GAM_g_hMainCharacterSO!=oso_ly_find(1,0,0,"Rayman") ||
        actor!=oso_ly_find(102,35,50,"SDZ_THX_Sbire") ||
        !(m=oso_ly_mind(actor,9,120,4147,6,4)) || (uintptr_t)m!=oso_bast_local.mind ||
        !oso_ly_cast_link(m,3,GAM_g_hMainCharacterSO) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,2) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1094) ||
        !(n=oso_clark_nodes(m,2,6))) return native;
    /* During this registered scene Enter belongs to the ballot. Even
     * previously installed CELLS cannot authorize a private shortcut. */
    if (locked) {
        unsigned i=next==n+10 ? 8 : 106;
        if (next==n+i+2 && n[i].eType==E_ti_Condition &&
            n[i].uId.eCondId==eCond_JustPressedBut &&
            n[i+1].eType==E_ti_Button && n[i+1].uId.hInputAction==entry) return 0;
        return native;
    }
    if (!oso_ly_value(m,11,4144,eDsgVarType_Boolean,1) || next!=n+10 ||
        n[8].eType!=E_ti_Condition || n[8].uId.eCondId!=eCond_JustPressedBut ||
        n[9].eType!=E_ti_Button || n[9].uId.hInputAction!=entry ||
        !(world=oso_credit_world()) || !oso_tm_world_arg(n+3,world,42) ||
        !oso_tm_arg(n+5,12,1188) || !oso_tm_world_arg(n+15,world,42) ||
        !oso_tm_arg(n+17,11,49) || !oso_tm_arg(n+18,11,11) ||
        !oso_tm_arg(n+98,4,69) || n[99].eType!=28 ||
        n[99].uParam.pComport!=(AI_tdstComport *)(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport+7 ||
        !oso_world_cells(cells,0)) return native;
    /* CELLS is applied after AI. Wait for the local script's real input. */
    memcpy(&key,cells[(1094-1)/32]->p_vDataPointer,sizeof key);
    memcpy(&alternate,cells[(1188-1)/32]->p_vDataPointer,sizeof alternate);
    if (!(key & (1u<<((1094-1)%32))) || (alternate & (1u<<((1188-1)%32)))) return native;
    oso_bast_local.mind=0;
    return 1;
}
#endif

/* A nearby respawn must not bypass the same admission check as a distant
 * spectator. Identify the exact switch before vetoing the native comparison;
 * a dormant #102 cannot be allowed to pick up a queued bit later. */
long oso_bast_playback_compare(void *actor,void *args,void *after,float distance,float limit,long native)
{
    /* I1 sets brain frequency 4; I2 uses If4. Budget one nominal
     * comparison interval plus one brain update for tick/phase skew. */
    enum { start_window=4*4+4 };
    static unsigned long used_epoch,used_token;
    unsigned long generation,now,scene,first=0;
    int local;
#ifdef OSO_CONTACT_GUEST
    int joining=0;
#endif
    if (limit!=7.5f || !actor || !args || !after || g_ucNRule!=1 || (gcGlobAleat&3) ||
        (local=oso_seat())<1 || local>4 || g_stEngineStructure.xDemoMode ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        !oso_bast_switch(actor,args,after)) return native;
    if (!(distance>=0 && distance<MTH_C_InfinitPlus) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_reconnecting() || oso_link_stalled() || oso_party_paused() ||
        !oso_level() || _stricmp(oso_level(),"Bast_20") ||
        !(generation=oso_snapshot_epoch()) || !(now=oso_snapshot_tick()) ||
        !(scene=oso_scene_id()) ||
#ifdef OSO_CONTACT_GUEST
        ((oso_movie_opening(102ul,&first)!=1 || first<scene || now<first || now-first>=start_window) &&
         !(joining=oso_movie_snapshot(102,&first) && oso_bast_viewer(scene,first,0))) ||
#else
        oso_movie_opening(102ul,&first)!=1 ||
        first<scene || now<first || now-first>=start_window ||
#endif
        (used_epoch==generation && used_token==scene) ||
        !oso_bast_waiting(actor)) return 0;
#ifdef OSO_CONTACT_GUEST
    if (!(joining ? oso_bast_join_arm(scene,first) : oso_bast_arm(scene,first))) return 0;
    oso_bast_local.joining=joining;
    if (joining) {
        oso_bast_local.camera=(uintptr_t)g_stEngineStructure.h_StdCamCaracter;
        oso_bast_local.generation=oso_actor_generation(local);
        oso_bast_local.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    }
    oso_bast_local.root=(uintptr_t)gp_stDynamicWorld;
    oso_bast_local.gate=(uintptr_t)actor;
    oso_bast_local.controller=(uintptr_t)oso_ly_find(102,35,50,"SDZ_THX_Sbire");
    oso_bast_local.mind=(uintptr_t)oso_ly_mind((HIE_tdstSuperObject *)oso_bast_local.controller,9,120,4147,1,6);
    oso_bast_local.hero=(uintptr_t)GAM_g_hMainCharacterSO;
    oso_bast_local.epoch=generation;
    oso_bast_local.token=scene;
    oso_bast_local.start=first;
    oso_bast_local.player=local;
    oso_bast_local.consumed=0;
#endif
    used_epoch=generation;
    used_token=scene;
    return 1;
}
#endif
#endif
