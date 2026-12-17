/* GameEng.c: include in the director after the shell handoff. This is a
 * permission check at native script sites, never a request to change maps.
 * Installed PC Astro_10.sna SHA256:
 * 992470c3228f6532c720b5288c46824652a67c9c3420ff350c632437e429473a
 * StandardGame 0x60c1 / 0x194d, controller DSG 0xa1a53, approach rule
 * 0xa1feb and exit rule 0xa1c53. All runtime comparisons use relocated
 * records. MIC_FinDeMap_Normale is the personal name, not a model label. */
/* Always.c: include after oso_actors.h and the shell declarations. Only
 * this translation unit owns the input samples committed by seats_apply. */
#if defined(OSO_ACTORS_IMPLEMENTATION)
#ifndef OSO_SHELL_EXIT_BINDING_H
#define OSO_SHELL_EXIT_BINDING_H
unsigned oso_shell_exit_mounted(void **vehicle)
{
    unsigned seat=oso_shell_pilot();
    *vehicle=oso_shell_vehicle();
    /* A retained pilot with a stale input ticket routes to neutral (1). */
    if (!seat || seat>4 || !*vehicle ||
        oso_shell_route(*vehicle,0,oso_applied)!=(seat==1 ? 0 : (int)seat))
        return 0;
    return seat;
}
#endif
#elif !defined(OSO_SHELL_EXIT_H)
#define OSO_SHELL_EXIT_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Return the one-based, currently authorized pilot and the mounted native
 * superobject. Zero means no authorization. Never infer a seat from main. */
typedef unsigned (*OsoShellExitQuery)(void **vehicle);
extern unsigned oso_shell_exit_mounted(void **vehicle);

enum { OSO_SHELL_EXIT_KEY=1005, OSO_SHELL_EXIT_CELL=(OSO_SHELL_EXIT_KEY-1)/32,
       OSO_SHELL_EXIT_MASK=1u<<((OSO_SHELL_EXIT_KEY-1)%32) };
static struct {
    void *world,*controller,*pilot,*shell;
    uint64_t lease;
    unsigned long frame,owner;
    unsigned seat,word;
    int writing,written;
} oso_shell_exit;

static void oso_shell_exit_reset(void)
{
    memset(&oso_shell_exit,0,sizeof oso_shell_exit);
}

/* Find both unique fixed actors in the current world before reading any
 * remembered address. A duplicate personal ID must not take over a visit. */
static int oso_shell_exit_actors(void *actor,void *shell)
{
    HIE_tdstSuperObject *so;
    unsigned found=0;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        const char *name;
        int controller;
        unsigned bit;
        if (!st || (st->otObjectPersonalType!=34 && st->otObjectPersonalType!=13)) continue;
        controller=st->otObjectPersonalType==34;
        bit=controller ? 1u : 2u;
        if ((found&bit) || so!=(controller ? actor : shell) || st->h_SuperObject!=so ||
            so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
            !(st->ucMiscFlags&GAM_C_Active) ||
            (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            st->otObjectFamilyType!=(controller ? 12 : 11) ||
            st->otObjectModelType!=(controller ? 19 : 13)) return 0;
        name=fn_szFindPersonalTypeNameOfPersonalType(st->otObjectPersonalType);
        if (!name || strcmp(name,controller ? "MIC_FinDeMap_Normale" : "fhf_ObusKiVole"))
            return 0;
        found|=bit;
    }
    return found==3;
}

/* DSG 0 is a SuperObject pointer (unlike the engine object in a PersoRef
 * node). Both instance buffers must name this shell. Read the script's
 * own distance result, not a co-op nearest-player approximation. */
static int oso_shell_exit_fields(AI_tdstDsgMem *mem,void *shell)
{
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    HIE_tdstSuperObject *initial,*live;
    float limit,distance;
    unsigned i;
    const unsigned p=sizeof live;
    const unsigned offsets[6]={0,p,p+10,p+9,p+8,p+4};
    const unsigned types[6]={eDsgVarType_Perso,eDsgVarType_Float,eDsgVarType_0To255,
                             eDsgVarType_0To255,eDsgVarType_0To255,eDsgVarType_Float};
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_cDsgMemBufferInit ||
        !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=6 ||
        model->ulSize!=p+11 || !(v=model->p_stDsgVarInfo)) return 0;
    for (i=0;i<6;++i)
        if (v[i].eSaveType || v[i].eDsgVarTypeId!=types[i] ||
            v[i].ulOffsetInDsgMem!=offsets[i]) return 0;
    memcpy(&initial,mem->p_cDsgMemBufferInit,sizeof initial);
    memcpy(&live,mem->p_cDsgMemBuffer,sizeof live);
    memcpy(&limit,mem->p_cDsgMemBuffer+p,sizeof limit);
    memcpy(&distance,mem->p_cDsgMemBuffer+p+4,sizeof distance);
    return initial==shell && live==shell && limit==12.0f && distance>=0 && distance<limit &&
           (unsigned char)mem->p_cDsgMemBufferInit[p+10]==145 &&
           (unsigned char)mem->p_cDsgMemBuffer[p+10]==145;
}

/* The preceding behavior stores DistanceToPerso(DSG 0) in DSG 5.
 * A matching distance from a different target is not a shell contact. */
static int oso_shell_exit_approach(AI_tdstComport *c)
{
    AI_tdstNodeInterpret *n;
    if (c[2].ucNbRules!=1 || !c[2].p_stRules ||
        !(n=c[2].p_stRules[0].p_stNodeInterpret)) return 0;
    return n[0].eType==E_ti_Operator && n[0].uId.eOperatorId==eOperator_Affect &&
           n[1].eType==E_ti_DsgVarRef && n[1].uParam.lValue==5 &&
           n[2].eType==E_ti_Function && n[2].uId.eFuncId==eFunc_DistanceToPerso &&
           n[3].eType==E_ti_DsgVarRef && !n[3].uParam.lValue && n[3].ucDepth==3 &&
           n[4].eType==E_ti_KeyWord && n[4].uId.eKeyWordId==eKeyWord_If &&
           n[5].eType==E_ti_Condition && n[5].uId.eCondId==eCond_Lesser &&
           n[6].eType==E_ti_DsgVarRef && n[6].uParam.lValue==5 &&
           n[7].eType==E_ti_DsgVarRef && n[7].uParam.lValue==1 &&
           n[8].eType==E_ti_KeyWord && n[8].uId.eKeyWordId==eKeyWord_Then &&
           n[14].eType==E_ti_Procedure && n[14].uId.eProcedureId==eProc_ChangeMyComport &&
           n[15].eType==E_ti_ComportRef && n[15].uParam.pComport==c+1;
}

/* Rule 2 of 8, not one of the other seven exit selectors on this model.
 * The native interpreter numbers rules from one; table indices start at zero. */
static AI_tdstNodeInterpret *oso_shell_exit_rule(void *actor,void *shell,unsigned rule)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject((HIE_tdstSuperObject *)actor);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    HIE_tdstSuperObject *world;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || ai!=g_p_stIntelligence || g_ucNRule!=rule ||
        ucIsInSchedule || g_ucIsInMacro || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=3 ||
        !(c=table->p_stComport) || ai->p_stPrevComport!=c+2 || ai->p_stCurrentComport!=c+1 ||
        !oso_shell_exit_approach(c) ||
        c[1].ucNbRules!=8 || !c[1].p_stRules || !(n=c[1].p_stRules[1].p_stNodeInterpret) ||
        !oso_shell_exit_fields(mind->p_stDsgMem,shell) || !(world=oso_credit_world())) return NULL;
    if (n[0].eType!=E_ti_KeyWord || n[0].uId.eKeyWordId!=eKeyWord_If || n[0].ucDepth!=1 ||
        n[1].eType!=E_ti_Condition || n[1].uId.eCondId!=eCond_Equal || n[1].ucDepth!=2 ||
        n[2].eType!=E_ti_DsgVarRef || n[2].uParam.lValue!=2 || n[2].ucDepth!=3 ||
        n[3].eType!=E_ti_Constant || n[3].uParam.lValue!=145 || n[3].ucDepth!=3 ||
        n[4].eType!=E_ti_KeyWord || n[4].uId.eKeyWordId!=eKeyWord_Then || n[4].ucDepth!=1 ||
        n[5].eType!=E_ti_Procedure || n[5].uId.eProcedureId!=eProc_SetBooleanInArray ||
        n[5].ucDepth!=2 || n[6].eType!=E_ti_Operator || n[6].uId.eOperatorId!=eOperator_Dot ||
        n[6].ucDepth!=3 || n[7].eType!=E_ti_PersoRef || n[7].ucDepth!=4 ||
        n[7].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(world) ||
        n[8].eType!=E_ti_DsgVarRef || n[8].uParam.lValue!=42 || n[8].ucDepth!=4 ||
        n[9].eType!=E_ti_Constant || n[9].uParam.lValue!=OSO_SHELL_EXIT_KEY || n[9].ucDepth!=3 ||
        n[10].eType!=E_ti_Constant || n[10].uParam.lValue!=1 || n[10].ucDepth!=3 ||
        n[11].eType!=E_ti_Procedure || n[11].uId.eProcedureId!=eProc_ChangeMap ||
        n[11].ucDepth!=2 || n[12].eType!=E_ti_String || n[12].ucDepth!=3 ||
        !n[12].uParam.szString || strcmp(n[12].uParam.szString,"mapmonde") ||
        n[13].eType!=E_ti_EndTree || n[13].ucDepth) return NULL;
    return n;
}

static AI_tdstNodeInterpret *oso_shell_exit_current(void *actor,OsoShellExitQuery query,unsigned rule)
{
    const char *expected=getenv("OSO_EXPECT_MAP");
    void *shell=NULL,*pilot;
    unsigned seat;
    unsigned long owner;
    uint64_t lease;
    MS_tdxHandleToStandardGame st;
    if (!actor || actor!=oso_shell_exit.controller || !gp_stDynamicWorld ||
        gp_stDynamicWorld!=oso_shell_exit.world || !oso_director_host() || !expected ||
        !oso_director_map_equal(expected,"Astro_10") || !oso_visit_started ||
        oso_shell_exit.frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        oso_stage==OSO_ENCOUNTER_DEFEATED || oso_life_wiped() || oso_reconnecting() ||
        oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_scene_active() || oso_control_sequence() || g_stEngineStructure.g_hNextMainActor ||
        !oso_world_required() || oso_world_preview.active || !query ||
        !oso_shell_exit_actors(actor,g_stEngineStructure.g_hMainActor) ||
        !(seat=query(&shell)) || seat>4 || !shell || shell!=g_stEngineStructure.g_hMainActor)
        return NULL;
    pilot=oso_player_actor(seat);
    owner=oso_owner_id(seat-1);
    lease=oso_actor_generation(seat);
    /* Mounted Rayman may be hidden/inactive; he must still be a living,
     * bound hero. A surviving passenger cannot authorize a dead pilot. */
    if (!pilot || !owner || !lease || !(oso_active_roster()&oso_combat_roster()&
        ~oso_campaign_deaths()&(1u<<(seat-1))) || !(st=oso_std(pilot)) ||
        st->h_SuperObject!=pilot || st->otObjectFamilyType || st->otObjectModelType ||
        !st->ucHitPoints || !st->ucHitPointsMax || oso_hero_terminal(pilot)) return NULL;
    if (rule==1) {
        oso_shell_exit.seat=seat;
        oso_shell_exit.owner=owner;
        oso_shell_exit.lease=lease;
        oso_shell_exit.pilot=pilot;
        oso_shell_exit.shell=shell;
    } else if (seat!=oso_shell_exit.seat || owner!=oso_shell_exit.owner ||
               lease!=oso_shell_exit.lease || pilot!=oso_shell_exit.pilot ||
               shell!=oso_shell_exit.shell) return NULL;
    return oso_shell_exit_rule(actor,shell,rule);
}

/* Director edge hook, after clone exclusion. The native 3->2 change
 * immediately restarts the rule loop within the same AI traversal. */
static void oso_shell_exit_edge(void *actor,const OsoRule *r,OsoShellExitQuery query)
{
    if (r->reflex || r->actor!=35 || !oso_director_map_equal(r->level,"Astro_10")) return;
    if (actor && actor==oso_shell_exit.controller && r->family==12 && r->model==19 &&
        r->from==3 && r->to==2 && !oso_shell_exit.seat) {
        oso_shell_exit.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
        if (oso_shell_exit_current(actor,query,1)) return;
    }
    oso_shell_exit_reset();
    if (actor && r->family==12 && r->model==19 && r->from==1 && r->to==3) {
        oso_shell_exit.world=gp_stDynamicWorld;
        oso_shell_exit.controller=actor;
    }
}

/* SetBooleanInArray, after argument evaluation and before the write.
 * index is ulIndex (already decremented). next is p_stTree at this site.
 * Scope this hook to Astro_10 controller 35 or an attempted World 1005
 * write there; do not filter unrelated native collectibles. */
static int oso_shell_exit_unlock(void *actor,void *next,void *target,unsigned array,
                                 unsigned long index,int state,OsoShellExitQuery query)
{
    AI_tdstNodeInterpret *n=oso_shell_exit_current(actor,query,2);
    if (!n || next!=n+11 || !target || !n[7].uParam.p_stEngObjValue->h_Brain ||
        target!=n[7].uParam.p_stEngObjValue->h_Brain->p_stMind || array!=42 ||
        index!=OSO_SHELL_EXIT_KEY-1 || state!=1 || oso_shell_exit.writing ||
        oso_shell_exit.written || !oso_world_cell_value(OSO_SHELL_EXIT_CELL,&oso_shell_exit.word)) {
        oso_shell_exit_reset();
        return 0;
    }
    oso_shell_exit.writing=1;
    return 1;
}

/* Require a real successful setter even on a revisit with 1005 already set. */
void oso_shell_exit_written(int success)
{
    if (!oso_shell_exit.writing || !success) {
        oso_shell_exit_reset();
        return;
    }
    oso_shell_exit.writing=0;
    oso_shell_exit.written=1;
}

/* At the ChangeMap guard, pass the evaluated literal (NULL for text) and
 * p_stTree after evaluation. Consume the proof on rejection as well. */
static int oso_shell_exit_request(void *actor,void *next,int autosave,const char *literal,
                                  OsoShellExitQuery query)
{
    AI_tdstNodeInterpret *n=oso_shell_exit_current(actor,query,2);
    unsigned word;
    int ok=n && next==n+13 && autosave==1 && literal==n[12].uParam.szString &&
           oso_shell_exit.written && oso_world_cell_value(OSO_SHELL_EXIT_CELL,&word) &&
           word==(oso_shell_exit.word|OSO_SHELL_EXIT_MASK);
    oso_shell_exit_reset();
    return ok;
}

/* Procedur.c bridges. An invalid expected map, missing ride or missing
 * World registration must never fall back to the generic survivor guard. */
static int oso_shell_exit_scope(void)
{
    const char *campaign;
    if (oso_seat() || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Astro_10"))
        return 0;
    campaign=getenv("OSO_CAMPAIGN");
    return campaign && !strcmp(campaign,"1");
}

/* -1: skip setter, 0: ordinary write, 1: report the actual setter result
 * with oso_shell_exit_written(ucArrayId==C_VALID_SET). */
int oso_shell_exit_before(void *actor,void *next,void *target,unsigned array,
                          unsigned long index,int state)
{
    MS_tdxHandleToStandardGame st;
    if (!oso_shell_exit_scope()) return 0;
    st=oso_std(actor);
    if ((!st || st->otObjectPersonalType!=34) && actor!=oso_shell_exit.controller &&
        !(array==42 && index==OSO_SHELL_EXIT_KEY-1)) return 0;
    return oso_shell_exit_unlock(actor,next,target,array,index,state,oso_shell_exit_mounted) ? 1 : -1;
}

int oso_shell_exit_map(void *actor,void *next,int autosave,const char *literal)
{
    if (!oso_shell_exit_scope()) return oso_allow_map_request(actor);
    return oso_shell_exit_request(actor,next,autosave,literal,oso_shell_exit_mounted);
}
#endif
