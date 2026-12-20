/* GameEng.c via oso_director.h, after the oso_campaign_page_vote declaration.
 * Only the accepted OLD_THX movie owns this vote. Keep Enter suppressed for
 * the whole movie; the partner's signal 99 and ChangeMap stay native. */
#ifndef OSO_POLOC_DIALOGUE_H
#define OSO_POLOC_DIALOGUE_H
#include <stddef.h>
#include <string.h>
#ifndef OSO_POLOC_FIXTURE
#include "IPT/IPT.h"
#include "AI/DsgMem.h"
#endif

static struct {
    HIE_tdstSuperObject *world,*hero,*thx,*speaker;
    unsigned long token;
    unsigned interval;
    int showing,answered;
} oso_poloc;

static void oso_poloc_reset(void)
{
    memset(&oso_poloc,0,sizeof oso_poloc);
}

static unsigned long oso_poloc_prompt(void)
{
    return oso_poloc.token && oso_cut==oso_poloc.token && oso_cut==oso_scene_id() &&
           oso_movie_actor==12 && !oso_cut_group && !oso_scene_destination &&
           !oso_outer && !oso_entry_actor && !oso_final_group && oso_visit_started &&
           oso_poloc.world==gp_stDynamicWorld && oso_poloc.hero==g_stEngineStructure.g_hMainActor &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Poloc_40") &&
           oso_director_host() ? oso_cut : 0;
}

/* Observe AFTER oso_shared_edge: only its accepted 6->4 has event SCENE
 * and a published token. The first two I3 intervals are timed text. */
static void oso_poloc_edge(void *actor,const OsoRule *r,unsigned long count)
{
    if (r->reflex || !oso_director_map_equal(r->level,"Poloc_40")) return;
    if (r->actor==12 || (actor && actor==oso_poloc.thx)) {
        if (actor && r->actor==12 && r->family==10 && r->model==11 && count==9) {
            if (r->from==1 && r->to==6 && !oso_cut && gp_stDynamicWorld &&
                g_stEngineStructure.g_hMainActor) {
                oso_poloc_reset();
                oso_poloc.world=gp_stDynamicWorld;
                oso_poloc.hero=g_stEngineStructure.g_hMainActor;
                oso_poloc.thx=actor;
                return;
            }
            if (actor==oso_poloc.thx && !oso_poloc.token && oso_poloc.speaker &&
                r->from==6 && r->to==4 && !r->group && !strcmp(r->event,"SCENE")) {
                oso_poloc.token=oso_cut;
                if (oso_poloc_prompt() && oso_reflex(oso_poloc.hero,14)) return;
            }
        }
        oso_poloc_reset();
        return;
    }
    if (r->actor!=14 && actor!=oso_poloc.speaker) return;
    if (actor && r->actor==14 && r->family==10 && r->model==13 && count==3) {
        if (r->from==1 && r->to==2 && oso_poloc.thx && !oso_poloc.token && !oso_cut) {
            oso_poloc.speaker=actor;
            return;
        }
        if (actor==oso_poloc.speaker && oso_poloc_prompt()) {
            if (r->from==2 && r->to==3 && !oso_poloc.showing) {
                ++oso_poloc.interval;
                oso_poloc.showing=1;
                oso_poloc.answered=0;
                return;
            }
            if (r->from==3 && r->to==2 && oso_poloc.showing) {
                oso_poloc.showing=0;
                return;
            }
        }
    }
    oso_poloc.speaker=NULL;
}

/* Resolve the fixed actors in the current world before reading their minds.
 * Both the observed edge and the live intelligence must agree. */
static AI_tdstMind *oso_poloc_mind(HIE_tdstSuperObject *actor,long id,long family,long model,
                                  unsigned count,unsigned from,unsigned to)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *obj;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so && so!=actor;so=so->hNextBrotherDyn) {}
    if (!so || !(st=oso_std(so)) || st->h_SuperObject!=so || st->otObjectPersonalType!=id-1 ||
        st->otObjectFamilyType!=family || st->otObjectModelType!=model ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI || !(script=*ai->p_p_stScriptAI) ||
        script->ulNbComport!=count || !(c=script->p_stComport) ||
        ai->p_stPrevComport!=c+from-1 || ai->p_stCurrentComport!=c+to-1) return NULL;
    return mind;
}

static const char *oso_poloc_field(AI_tdstMind *mind,unsigned index,unsigned type,size_t size)
{
    AI_tdstDsgMem *mem=mind->p_stDsgMem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *v;
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        index>=vars->ucNbDsgVar || !vars->p_stDsgVarInfo || size>vars->ulSize) return NULL;
    v=vars->p_stDsgVarInfo+index;
    if (v->eDsgVarTypeId!=type || v->ulOffsetInDsgMem>vars->ulSize-size) return NULL;
    return mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem;
}

#ifdef OSO_SURVIVORS_H
/* The fourth partner, not OLD_THX, grants full HP immediately after 1115.
 * Observe the accepted P0 on the host. A full health byte alone is not
 * evidence: bind the signal, both fixed operands and the registered bit. */
void oso_poloc_refill(void *actor,void *target,void *next,unsigned before,unsigned amount)
{
    AI_tdstMind *thx,*partner;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *world;
    tdstEngineObject *ray;
    const char *link,*signal,*key;
    int id;
    unsigned cell;
    uint64_t lease;
    if (!actor || !target || target!=oso_poloc.hero || !oso_poloc_prompt() ||
        !oso_reflex(target,14) || !oso_campaign_survivors() ||
        g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        !(partner=oso_poloc_mind(actor,13,11,12,2,1,2)) ||
        partner->p_stIntelligence!=g_p_stIntelligence ||
        !(thx=oso_poloc_mind(oso_poloc.thx,12,10,11,9,6,4))) return;
    link=oso_poloc_field(thx,4,eDsgVarType_Perso,sizeof actor);
    key=oso_poloc_field(thx,49,eDsgVarType_Integer,sizeof id);
    signal=oso_poloc_field(partner,0,eDsgVarType_0To255,1);
    if (!link || memcmp(link,&actor,sizeof actor) || !key || !signal || *signal!=2) return;
    memcpy(&id,key,sizeof id);
    c=g_p_stIntelligence->p_stCurrentComport;
    ray=HIE_fn_hGetSuperObjectObject(oso_poloc.hero);
    if (id!=1115 || !ray || c->ucNbRules!=1 || !c->p_stRules ||
        !(n=c->p_stRules->p_stNodeInterpret) || next!=n+59 ||
        n[49].eType!=E_ti_Procedure || n[49].uId.eProcedureId!=351 ||
        n[50].eType!=2 || n[50].uParam.lValue!=12 ||
        !(world=oso_credit_world()) || n[51].eType!=E_ti_PersoRef ||
        n[51].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||
        n[52].eType!=11 || n[52].uParam.lValue!=42 ||
        n[53].eType!=12 || n[53].uParam.lValue!=id ||
        n[54].eType!=12 || n[54].uParam.lValue!=1 ||
        n[55].eType!=E_ti_Procedure || n[55].uId.eProcedureId!=0 ||
        n[56].eType!=E_ti_PersoRef || n[56].uParam.p_stEngObjValue!=ray ||
        n[57].eType!=3 || n[57].uParam.lValue!=46 ||
        n[58].eType!=E_ti_PersoRef || n[58].uParam.p_stEngObjValue!=ray ||
        !oso_world_cell_value(34,&cell) || !(cell&(1u<<26))) return;
    if (!(oso_active_roster()&1u)) {
        lease=oso_reserved_main_generation(target);
        if (!lease || (oso_returns[0].dead && lease!=oso_exit_party.poloc.lease)) return;
    }
    oso_poloc_full_health(target,before,amount);
}
#endif

/* /e5: sets DSG9; I3r1 tests it before polling. Check the actual caption
 * in DSG0[DSG8], not just the number of times the actor changed behavior. */
static int oso_poloc_wait(AI_tdstMind *thx,AI_tdstMind *speaker)
{
    HIE_tdstSuperObject *target;
    const char *link=oso_poloc_field(thx,5,eDsgVarType_Perso,sizeof target);
    const char *index=oso_poloc_field(speaker,8,eDsgVarType_0To255,1);
    const char *wait=oso_poloc_field(speaker,9,eDsgVarType_Boolean,1);
    const tdstArray *text=(const tdstArray *)oso_poloc_field(speaker,0,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+40*sizeof(C_TypeOfArrayElement));
    if (!link || !index || !wait || *wait!=1 || !text || text->eType!=eDsgVarType_Text ||
        text->ucMaxSize!=40 || *index<2 || *index>8 ||
        (unsigned)*index+1!=oso_poloc.interval) return 0;
    memcpy(&target,link,sizeof target);
    return target==oso_poloc.speaker && text->d_ArrayElement[(unsigned)*index].lValue==312+*index;
}

/* eCond_PressedBut only. next is the cursor AFTER evaluating the button.
 * Poloc_40.sna 0x199224 relocates to Fix input entry 21 (20 is Enter).
 * A matching physical key alone does not identify this script action. */
long oso_poloc_button(void *actor,void *entry,void *next,long native)
{
    AI_tdstMind *thx,*speaker;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    unsigned long token;
    if (!actor || actor!=oso_poloc.speaker || !oso_poloc.showing ||
        oso_poloc.interval<3 || oso_poloc.interval>9 || !(token=oso_poloc_prompt()) ||
        !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=21 ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+21 ||
        g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule) return native;
    thx=oso_poloc_mind(oso_poloc.thx,12,10,11,9,6,4);
    speaker=oso_poloc_mind(actor,14,10,13,3,2,3);
    if (!thx || !speaker || speaker->p_stIntelligence!=g_p_stIntelligence ||
        !oso_reflex(oso_poloc.hero,14) || !oso_poloc_wait(thx,speaker)) return native;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+39 || n[37].eType!=E_ti_Condition || n[37].uId.eCondId!=eCond_PressedBut ||
        n[38].eType!=E_ti_Button || n[38].uId.hInputAction!=entry) return native;
    /* No cached approval. The movie page path rereads skip.txt, the active
     * audience and each owner even after the five-frame keyboard window. */
    if (oso_poloc.answered || oso_party_paused() || oso_reconnecting() || oso_life_wiped() ||
        !oso_campaign_page_vote(token)) return 0;
    oso_poloc.answered=1;
    return 1;
}
#endif
