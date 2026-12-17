/* GameEng.c after oso_director.h. Paired with the exact AI/Cond.c hook. */
#ifndef OSO_BAST_PLAYBACK_H
#define OSO_BAST_PLAYBACK_H
#if defined(OSO_BAST_PLAYBACK) && OSO_BAST_PLAYBACK == 1
#include <stdint.h>
#include <string.h>

/* Current authenticated guest WORLD/SCENE, visit, level and controller.
 * The transport must expire retained pairs and invalidate on release. */
extern int oso_movie_snapshot(unsigned long actor,unsigned long *start);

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

static int oso_bast_site(HIE_tdstSuperObject *actor,void *args,void *after)
{
    static const unsigned hero_refs[]={8,15,21,28,77,81,90,117};
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO,*thx;
    AI_tdstMind *gate,*mind;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *check,*poll;
    const char *field;
    const float limit=7.5f;
    unsigned i;
    /* Reuse the director's fixed-ID lookup across BOTH roots, live
     * intelligence transition checks and typed, bounded DSG readers. */
    if (!hero || g_stEngineStructure.g_hNextMainActor ||
        hero!=oso_ly_find(1,0,0,"Rayman") || !hero->hGlobalMatrix ||
        actor!=oso_ly_find(105,32,53,"OLP_switch_auto_intro") ||
        !actor->hGlobalMatrix || (oso_std(actor)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        !(gate=oso_ly_mind(actor,3,4,10,1,2)) || !oso_ly_rule(gate,1) ||
        !(check=oso_bast_rule(gate,23,0xfc060647u)) ||
        args!=check+5 || after!=check+8 ||
        !(field=oso_poloc_field(gate,0,eDsgVarType_Float,sizeof limit)) ||
        field!=gate->p_stDsgMem->p_cDsgMemBuffer || memcmp(field,&limit,sizeof limit) ||
        !oso_ly_value(gate,1,9,eDsgVarType_Boolean,0) ||
        !oso_ly_value(gate,2,8,eDsgVarType_Boolean,1)) return 0;

    /* #102 I1->I6 must still be waiting on THIS switch, for this hero.
     * d14>0 takes the playback branch; d49 identifies this instance only. */
    if (!(thx=oso_ly_find(102,35,50,"SDZ_THX_Sbire")) ||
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

/* AI/Cond.c: only after a real, unsuccessful float less-than evaluation.
 * Admit the Then branch once. No fabricated distance, bit or AI edge.
 * The only retained state is a duplicate veto, never an authorization. */
int oso_bast_playback_start(void *actor,void *args,void *after,float distance,float limit)
{
    /* I1 sets brain frequency 4; I2 uses If4. Budget one nominal
     * comparison interval plus one brain update for tick/phase skew. */
    enum { start_window=4*4+4 };
    static unsigned long used_epoch,used_token,used_start;
    unsigned long generation,now,scene,first=0;
    int local;
    if (limit!=7.5f || !(distance>=limit && distance<MTH_C_InfinitPlus) ||
        !actor || !args || !after || g_ucNRule!=1 || (gcGlobAleat&3) ||
        (local=oso_seat())<1 || local>4 || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        g_stEngineStructure.xDemoMode || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_reconnecting() || oso_link_stalled() || oso_party_paused() ||
        _stricmp(g_stEngineStructure.szLevelName,"Bast_20") ||
        !oso_level() || _stricmp(oso_level(),"Bast_20") ||
        !(generation=oso_snapshot_epoch()) || !(now=oso_snapshot_tick()) ||
        !(scene=oso_scene_id()) || oso_movie_snapshot(102ul,&first)!=1 ||
        !first || now<first || now-first>=start_window ||
        (used_epoch==generation && used_token==scene && used_start==first) ||
        !oso_bast_site(actor,args,after)) return 0;
    used_epoch=generation;
    used_token=scene;
    used_start=first;
    return 1;
}
#endif
#endif
