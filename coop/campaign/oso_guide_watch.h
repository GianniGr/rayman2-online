/* Learn_10 #82 host stride recovery and optional diagnostic. Bind for just
 * one hierarchy pass. Never run an AI operand or issue a collision query. */
#ifndef OSO_GUIDE_WATCH_H
#define OSO_GUIDE_WATCH_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "AI/DsgMem.h"
#include "AI/StrIntel.h"
#define _WP_D_WAYPOINT_FRIEND_
#include "AI/WPWayPt.h"
#undef _WP_D_WAYPOINT_FRIEND_
#include "MEC/mbase.h"

typedef struct {
    HIE_tdstSuperObject *so;
    tdstEngineObject *obj;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    AI_tdstDsgMem *mem;
    unsigned count;
} OsoGwActor;

enum {
    STRIDE_NONE, STRIDE_WP, STRIDE_GROUND, STRIDE_TIME, STRIDE_DISPATCH,
    STRIDE_WALK, STRIDE_ATTEMPT, STRIDE_CONTACT, STRIDE_RESOLVE,
    STRIDE_RETURN, STRIDE_HANDOFF, STRIDE_BLOCKED
};

typedef struct {
    OsoGwActor controller,walker;
    AI_tdstNodeInterpret *handoff,*wp,*timer,*retry;
    tdxHandleToState walk,fall,back;
    WP_tdhWayPoint points[3];
    unsigned long frame;
    HIE_tdstSuperObject *world;
    int logging,lateral;
    unsigned leg;
} OsoGwPass;
static OsoGwPass oso_gw;
static FILE *oso_gw_output;

static unsigned oso_gw_state(const OsoGwActor *a)
{
    unsigned i;
    for (i=0;i<a->count;i++)
        if (a->ai->p_stCurrentComport==a->table+i) return i+1;
    return 0;
}

static int oso_gw_actor(OsoGwActor *a,HIE_tdstSuperObject *so,long family,long model,
                        unsigned count,unsigned fields,unsigned bytes)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstMind *mind;
    AI_tdstScriptAI *s;
    AI_tdstDsgVar *vars;
    if (!st || st->h_SuperObject!=so || so->hFatherDyn!=gp_stDynamicWorld || st->otObjectFamilyType!=family ||
        st->otObjectModelType!=model || !so->hGlobalMatrix ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !(a->obj=HIE_fn_hGetSuperObjectObject(so)) || !a->obj->h_Brain ||
        !(mind=a->obj->h_Brain->p_stMind) || !(a->ai=mind->p_stIntelligence) ||
        !a->ai->p_p_stScriptAI || !(s=*a->ai->p_p_stScriptAI) || s->ulNbComport!=count ||
        !(a->table=s->p_stComport) || !(a->mem=mind->p_stDsgMem) ||
        !a->mem->p_cDsgMemBuffer || !a->mem->p_p_stDsgVar || !(vars=*a->mem->p_p_stDsgVar) ||
        !vars->p_stDsgVarInfo || vars->ucNbDsgVar!=fields || vars->ulSize!=bytes) return 0;
    a->so=so;
    a->count=count;
    return oso_gw_state(a)!=0;
}

static int oso_gw_field(const OsoGwActor *a,unsigned i,unsigned type,unsigned offset)
{
    AI_tdstDsgVarInfo *v=(*a->mem->p_p_stDsgVar)->p_stDsgVarInfo+i;
    return v->eDsgVarTypeId==type && v->ulOffsetInDsgMem==offset;
}

static int oso_gw_int(const OsoGwActor *a,unsigned offset)
{
    int value;
    memcpy(&value,a->mem->p_cDsgMemBuffer+offset,sizeof value);
    return value;
}

static int oso_gw_link(const AI_tdstNodeInterpret *n,const void *object)
{
    return n->eType==E_ti_PersoRef && n->uParam.p_stEngObjValue==object;
}

static int oso_gw_tree(const AI_tdstNodeInterpret *n,unsigned end)
{
    unsigned i;
    for (i=0;i<end;i++) if (n[i].eType==E_ti_EndTree) return 0;
    return n[end].eType==E_ti_EndTree;
}

static int oso_gw_script(const void *hero,const void *guide,const void *lum)
{
    AI_tdstComport *c=oso_gw.controller.table,*w=oso_gw.walker.table;
    AI_tdstNodeInterpret *start,*h,*leg,*p,*t,*r;
    if (c[3].ucNbRules!=1 || !c[3].p_stRules || !(start=c[3].p_stRules[0].p_stNodeInterpret) ||
        c[5].ucNbRules!=2 || !c[5].p_stRules || !(h=c[5].p_stRules[1].p_stNodeInterpret) ||
        w[1].ucNbRules!=8 || !w[1].p_stRules || !(leg=w[1].p_stRules[0].p_stNodeInterpret) ||
        w[3].ucNbRules!=3 || !w[3].p_stRules || !(p=w[3].p_stRules[1].p_stNodeInterpret) ||
        !(t=w[3].p_stRules[2].p_stNodeInterpret) || w[6].ucNbRules!=1 || !w[6].p_stRules ||
        !(r=w[6].p_stRules[0].p_stNodeInterpret)) return 0;
    if (!oso_gw_tree(start,54) || !oso_gw_tree(h,69) || !oso_gw_tree(leg,15) ||
        !oso_gw_tree(p,15) || !oso_gw_tree(t,19) || !oso_gw_tree(r,22)) return 0;
    if (start[5].eType!=E_ti_Constant || start[5].uParam.lValue!=840 ||
        !oso_gw_link(start+9,hero) || !oso_gw_link(start+15,oso_gw.walker.obj) ||
        !oso_gw_link(start+48,lum) || start[53].eType!=E_ti_ComportRef ||
        start[53].uParam.pComport!=c+5 || !oso_gw_link(h+6,hero) ||
        !oso_gw_link(h+8,oso_gw.walker.obj) || h[16].eType!=E_ti_Condition ||
        h[16].uId.eCondId!=eCond_IsInComport || !oso_gw_link(h+17,oso_gw.walker.obj) ||
        h[18].eType!=E_ti_ComportRef || h[18].uParam.pComport!=w+8 ||
        !oso_gw_link(h+45,guide) || !oso_gw_link(h+54,lum)) return 0;
    if (p[1].eType!=E_ti_Condition || p[1].uId.eCondId!=eCond_CollisionWP ||
        p[2].eType!=E_ti_KeyWord || p[2].uId.eKeyWordId!=eKeyWord_Me ||
        p[3].eType!=E_ti_DsgVarRef || p[3].uParam.lValue!=3 ||
        t[1].eType!=E_ti_Condition || t[1].uId.eCondId!=eCond_CollideWithGround ||
        t[4].eType!=E_ti_DsgVarRef || t[4].uParam.lValue!=8 ||
        t[5].eType!=E_ti_Function || t[5].uId.eFuncId!=eFunc_GetTime ||
        t[8].eType!=E_ti_Condition || t[8].uId.eCondId!=eCond_IsTimeElapsed ||
        t[9].eType!=E_ti_DsgVarRef || t[9].uParam.lValue!=8 ||
        t[10].eType!=E_ti_Constant || t[10].uParam.lValue!=250 ||
        t[18].eType!=E_ti_ComportRef || t[18].uParam.pComport!=w+6 ||
        r[1].eType!=E_ti_Condition || r[1].uId.eCondId!=eCond_CollideWithNothing ||
        r[6].eType!=E_ti_Condition || r[6].uId.eCondId!=eCond_CollisionWP ||
        r[7].eType!=E_ti_KeyWord || r[7].uId.eKeyWordId!=eKeyWord_Me ||
        r[8].eType!=E_ti_DsgVarRef || r[8].uParam.lValue!=3 ||
        leg[12].eType!=E_ti_ActionRef || !(oso_gw.walk=M_ActionInterpret(leg+12)) ||
        t[16].eType!=E_ti_ActionRef || !(oso_gw.fall=M_ActionInterpret(t+16)) ||
        r[4].eType!=E_ti_ActionRef || !(oso_gw.back=M_ActionInterpret(r+4))) return 0;
    oso_gw.handoff=h;
    oso_gw.wp=p;
    oso_gw.timer=t;
    oso_gw.retry=r;
    return 1;
}

/* d3 is runtime data. Never follow it as an arbitrary pointer. */
static int oso_gw_graph(AI_tdstDsgMem *mem)
{
    WP_tdHandleOfGraph graph,init;
    WP_tdhGraphNode node,nodes[3];
    WP_tdHandleOfArc arc;
    unsigned i;
    if (sizeof graph!=4 || !mem->p_cDsgMemBufferInit) return 0;
    memcpy(&graph,mem->p_cDsgMemBuffer,sizeof graph);
    memcpy(&init,mem->p_cDsgMemBufferInit,sizeof init);
    if (!graph || graph!=init || LST2_M_DynamicGetNumberOfElements(&graph->m_hListOfNode)!=3)
        return 0;
    node=LST2_M_DynamicGetFirstElement(&graph->m_hListOfNode);
    for (i=0;i<3;i++) {
        if (!node || !node->m_hListOfArc || !node->m_hWayPoint ||
            node->m_hWayPoint->m_hSuperObject ||
            LST2_M_DynamicGetNumberOfElements(&node->m_hListOfArc->m_hArc)!=(i==1 ? 0 : 1)) return 0;
        nodes[i]=node;
        oso_gw.points[i]=node->m_hWayPoint;
        node=LST2_M_DynamicGetNextElement(node);
    }
    for (i=0;i<3;i+=2) {
        arc=LST2_M_DynamicGetFirstElement(&nodes[i]->m_hListOfArc->m_hArc);
        if (!arc || arc->m_hNode!=nodes[1] || arc->m_ulCapabilityInit!=2 || arc->m_lWeightInit!=7)
            return 0;
    }
    return !node && oso_gw.points[1]->m_xRadius==5.0f &&
           oso_gw.points[1]->m_stVertex.xX==-12.113674f &&
           oso_gw.points[1]->m_stVertex.xY==290.924103f &&
           oso_gw.points[1]->m_stVertex.xZ==-13.867881f;
}

/* Cold restore can defer fixed #81's first thought. Only #80 may
 * release it. Check this image's parked profile without touching the AI. */
static int oso_gw_yellow(const char *buf)
{
    float radius;
    int key;
    if (!buf || buf[50]!=1 || buf[49] || buf[48]) return 0;
    memcpy(&radius,buf,sizeof radius);
    memcpy(&key,buf+8,sizeof key);
    return radius==5.0f && key==1399;
}

static int oso_gw_operand(const AI_tdstNodeInterpret *n,unsigned depth,unsigned type,long arg)
{
    return n->ucDepth==depth && n->eType==type && n->uParam.lValue==arg;
}

static int oso_gw_flag(const AI_tdstNodeInterpret *n,unsigned depth,const void *obj,
                       long proc,long bit,long value)
{
    return oso_gw_operand(n,depth,E_ti_Operator,eOperator_Ultra) &&
           n[1].ucDepth==depth+1 && oso_gw_link(n+1,obj) &&
           oso_gw_operand(n+2,depth+1,E_ti_Procedure,proc) &&
           oso_gw_operand(n+3,depth+2,E_ti_Constant,bit) &&
           oso_gw_operand(n+4,depth+2,E_ti_Constant,value);
}

static int oso_gw_change(const AI_tdstNodeInterpret *n,unsigned depth,const AI_tdstComport *to)
{
    return oso_gw_operand(n,depth,E_ti_Procedure,eProc_ChangeMyComport) &&
           n[1].ucDepth==depth+1 && n[1].eType==E_ti_ComportRef && n[1].uParam.pComport==to;
}

/* Called after the common identity, key and script checks, including the
 * lengths and relocated references in #80 I4 and I6r2. Repeated on rebind. */
static int oso_gw_cold_lum(const OsoGwActor *lum)
{
    static const unsigned offsets[11]={50,0,4,8,49,12,24,48,36,40,44};
    static const unsigned types[11]={eDsgVarType_0To255,eDsgVarType_Float,eDsgVarType_Perso,
        eDsgVarType_Integer,eDsgVarType_Boolean,eDsgVarType_Vector,eDsgVarType_Vector,
        eDsgVarType_0To255,eDsgVarType_Float,eDsgVarType_Float,eDsgVarType_Float};
    const AI_tdstDsgVarInfo *fields=(*lum->mem->p_p_stDsgVar)->p_stDsgVarInfo;
    const AI_tdstComport *c=oso_gw.controller.table,*l=lum->table;
    const AI_tdstNodeInterpret *park,*release,*init,*next,*start,*h=oso_gw.handoff;
    const void *obj=lum->obj,*world;
    MS_tdxHandleToStandardGame st=lum->obj->h_StandardGame;
    unsigned i;
    if (oso_gw_state(lum)!=1 ||
        (oso_gw_state(&oso_gw.walker)!=4 && !(oso_gw_state(&oso_gw.controller)==6 &&
          oso_gw_state(&oso_gw.walker)==3)) ||
        st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
        st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded ||
        (st->ulCustomBits & ~GAM_C_CustBitOutOfVisibility)!=GAM_C_CustBitNoAI ||
        lum->obj->h_Brain->p_stMind->p_stReflex || lum->ai->p_stCurrentSchedule ||
        lum->ai->p_stPrevComport!=l || lum->ai->ulNoComportInit!=(uintptr_t)l ||
        (*lum->ai->p_p_stScriptAI)->ulNoComportInitDefault!=(uintptr_t)l) return 0;
    for (i=0;i<11;i++)
        if (!oso_gw_field(lum,i,types[i],offsets[i]) || fields[i].eSaveType ||
            fields[i].eInitType!=OTI_PlayerDead) return 0;
    if (!oso_gw_yellow(lum->mem->p_cDsgMemBufferInit) ||
        !oso_gw_yellow(lum->mem->p_cDsgMemBuffer)) return 0;

    if (l->p_stSchedule || l->ucNbRules!=2 || !l->p_stRules ||
        !(init=l->p_stRules[0].p_stNodeInterpret) || !(next=l->p_stRules[1].p_stNodeInterpret) ||
        c[0].p_stSchedule || c[0].ucNbRules!=2 || !c[0].p_stRules ||
        !(park=c[0].p_stRules[1].p_stNodeInterpret) ||
        c[2].p_stSchedule || c[2].ucNbRules!=1 || !c[2].p_stRules ||
        !(release=c[2].p_stRules[0].p_stNodeInterpret) ||
        !oso_gw_tree(init,87) || !oso_gw_tree(next,4) ||
        !oso_gw_tree(park,38) || !oso_gw_tree(release,60)) return 0;
    start=c[3].p_stRules[0].p_stNodeInterpret;
    if (start[3].eType!=E_ti_PersoRef || !(world=start[3].uParam.p_stEngObjValue) ||
        !oso_gw_operand(start+4,4,E_ti_DsgVarRef,42)) return 0;

    /* I1r2 parks #81 before FrozenWait. Its action must match the single
     * yellow branch of #81 I1r1; compare relocated references only. */
    if (!oso_gw_operand(park+5,1,E_ti_Operator,eOperator_Ultra) ||
        park[6].ucDepth!=2 || !oso_gw_link(park+6,obj) ||
        !oso_gw_operand(park+7,2,E_ti_Procedure,eProc_ChangeAction) ||
        park[8].ucDepth!=3 || park[8].eType!=E_ti_ActionRef || !M_ActionInterpret(park+8) ||
        !oso_gw_flag(park+9,1,obj,eProc_ActChangeSpoFlag,1,1) ||
        !oso_gw_flag(park+14,1,obj,eProc_ChangeOneCustomBit,17,1) ||
        !oso_gw_operand(park+19,1,E_ti_MetaAction,eMetaAction_FrozenWait) ||
        !oso_gw_operand(park+20,2,E_ti_Constant,10) ||
        !oso_gw_flag(park+21,1,oso_gw.walker.obj,eProc_ChangeOneCustomBit,17,1) ||
        !oso_gw_change(park+36,1,c+3)) return 0;
    /* I4 shows #81. I6r2 reads its position after arming #79. */
    if (!oso_gw_flag(start+37,2,oso_gw.walker.obj,eProc_ChangeOneCustomBit,17,0) ||
        !oso_gw_flag(start+47,2,obj,eProc_ActChangeSpoFlag,1,0) ||
        !oso_gw_change(start+52,2,c+5) ||
        !oso_gw_operand(h+46,4,E_ti_DsgVarRef,3) || !oso_gw_operand(h+47,3,E_ti_Constant,20) ||
        !oso_gw_operand(h+52,3,E_ti_Operator,eOperator_VectorMinusVector) ||
        !oso_gw_operand(h+53,4,E_ti_Operator,eOperator_Dot) || h[54].ucDepth!=5 ||
        !oso_gw_operand(h+55,5,E_ti_Field,eField_Position) || !oso_gw_change(h+67,2,c+2)) return 0;
    /* I3: World.d21, then d2 < 5. Clear bit 17, set #81.d1=2, enter I2. */
    if (!oso_gw_operand(release,1,E_ti_KeyWord,eKeyWord_If) ||
        !oso_gw_operand(release+1,2,E_ti_Operator,eOperator_Dot) || !oso_gw_link(release+2,world) ||
        !oso_gw_operand(release+3,3,E_ti_DsgVarRef,21) ||
        !oso_gw_operand(release+4,1,E_ti_KeyWord,eKeyWord_Then) ||
        !oso_gw_operand(release+36,2,E_ti_KeyWord,eKeyWord_If) ||
        !oso_gw_operand(release+37,3,E_ti_Condition,eCond_Lesser) ||
        !oso_gw_operand(release+38,4,E_ti_DsgVarRef,2) ||
        release[39].ucDepth!=4 || release[39].eType!=E_ti_Real || release[39].uParam.xValue!=5.0f ||
        !oso_gw_operand(release+40,2,E_ti_KeyWord,eKeyWord_Then) ||
        !oso_gw_flag(release+46,3,obj,eProc_ChangeOneCustomBit,17,0) ||
        !oso_gw_operand(release+51,3,E_ti_Operator,eOperator_Affect) ||
        !oso_gw_operand(release+52,4,E_ti_Operator,eOperator_Dot) ||
        release[53].ucDepth!=5 || !oso_gw_link(release+53,obj) ||
        !oso_gw_operand(release+54,5,E_ti_DsgVarRef,1) ||
        !oso_gw_operand(release+55,4,E_ti_Constant,2) ||
        !oso_gw_operand(release+56,3,E_ti_Procedure,eProc_SetActionReturn) ||
        !oso_gw_operand(release+57,4,E_ti_Constant,1) || !oso_gw_change(release+58,3,c+1)) return 0;
    /* #81 late initialization: existing key check, single action, I1r2 -> I3. */
    return oso_gw_operand(init+41,3,E_ti_Condition,eCond_Equal) &&
           oso_gw_operand(init+42,4,E_ti_DsgVarRef,0) && oso_gw_operand(init+43,4,E_ti_Constant,1) &&
           oso_gw_operand(init+46,4,E_ti_Function,eFunc_GetBooleanInArray) &&
           oso_gw_operand(init+47,5,E_ti_Operator,eOperator_Dot) && oso_gw_link(init+48,world) &&
           oso_gw_operand(init+49,6,E_ti_DsgVarRef,42) && oso_gw_operand(init+50,5,E_ti_DsgVarRef,3) &&
           oso_gw_operand(init+55,4,E_ti_DsgVarRef,4) &&
           oso_gw_operand(init+62,4,E_ti_Procedure,eProc_ChangeAction) &&
           init[63].ucDepth==5 && init[63].eType==E_ti_ActionRef &&
           M_ActionInterpret(init+63)==M_ActionInterpret(park+8) &&
           oso_gw_operand(next,1,E_ti_Procedure,eProc_SetActionReturn) &&
           oso_gw_operand(next+1,2,E_ti_Constant,1) && oso_gw_change(next+2,1,l+2);
}

static int oso_gw_bind(void)
{
    HIE_tdstSuperObject *so,*actors[4]={0},*hero=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame st;
    OsoGwActor guide,lum,*c=&oso_gw.controller,*w=&oso_gw.walker;
    unsigned cage,key,seen=0;
    long id;
    if (!oso_visit_started || !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") ||
        !gp_stDynamicWorld || !hero || g_stEngineStructure.g_hNextMainActor ||
        hero!=oso_player_actor(1) || !(st=oso_std(hero)) || st->h_SuperObject!=hero ||
        st->otObjectPersonalType || st->otObjectFamilyType || st->otObjectModelType ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        !st->ucHitPoints || oso_party_paused() || oso_reconnecting() || oso_life_wiped()) return 0;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        if (++seen>4096) return 0;
        if (!(st=oso_std(so))) continue;
        id=st->otObjectPersonalType;
        if (id<78 || id>81) continue;
        if (actors[id-78]) return 0;
        actors[id-78]=so;
    }
    if (!oso_gw_actor(c,actors[1],3,41,6,6,48) ||
        (oso_gw_state(c)!=4 && oso_gw_state(c)!=6) ||
        !oso_gw_actor(w,actors[3],0,42,14,17,86) ||
        !oso_gw_actor(&guide,actors[0],23,32,11,42,675) || oso_gw_state(&guide)!=2 ||
        !oso_gw_field(&guide,3,eDsgVarType_Integer,96) || oso_gw_int(&guide,96) ||
        !oso_gw_actor(&lum,actors[2],9,13,6,11,51) ||
        !oso_gw_field(&lum,3,eDsgVarType_Integer,8) || oso_gw_int(&lum,8)!=1399 ||
        !oso_world_cell_value(26,&cage) || !(cage&128u) ||
        !oso_world_cell_value(43,&key) || (key&4194304u)) return 0;
    return oso_gw_field(w,0,eDsgVarType_Graph,0) && oso_gw_field(w,3,eDsgVarType_WayPoint,8) &&
           oso_gw_field(w,4,eDsgVarType_Boolean,84) && oso_gw_field(w,6,eDsgVarType_Integer,16) &&
           oso_gw_field(w,8,eDsgVarType_Integer,24) && oso_gw_field(w,16,eDsgVarType_Integer,80) &&
           oso_gw_script(HIE_fn_hGetSuperObjectObject(hero),guide.obj,lum.obj) && (oso_gw_state(&lum)==3 || oso_gw_cold_lum(&lum)) &&
           oso_gw_graph(w->mem);
}

static OsoGwActor *oso_gw_match(void *actor)
{
    OsoGwActor *a;
    if (!oso_gw.world || !actor || (actor!=oso_gw.walker.so && actor!=oso_gw.controller.so) ||
        oso_gw.world!=gp_stDynamicWorld || oso_gw.frame!=GAM_g_ulEngineTrameNumber) return NULL;
    a=actor==oso_gw.walker.so ? &oso_gw.walker : &oso_gw.controller;
    if (HIE_fn_hGetSuperObjectObject(a->so)!=a->obj || !oso_std(a->so) ||
        a->obj->h_StandardGame->h_SuperObject!=a->so ||
        !a->obj->h_Brain || !a->obj->h_Brain->p_stMind ||
        a->obj->h_Brain->p_stMind->p_stIntelligence!=a->ai ||
        a->obj->h_Brain->p_stMind->p_stDsgMem!=a->mem || !a->mem->p_cDsgMemBuffer) return NULL;
    return a;
}

/* #80 I6 mirrors the walker to the disabled hero. A wall report or a
 * stationary hero alone is not a rejected stride. In particular the
 * successful walks contain runs of up to 17 unchanged dispatches. */
static struct {
    uintptr_t hero,walker,controller,dynamics;
    unsigned long frame,owner,clock;
    uint64_t lease;
    unsigned blocked;
    MTH3D_tdstVector pos;
} oso_stride;

static int oso_stride_near(void)
{
#ifdef OSO_DIRECTOR_H
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor;
    const MTH3D_tdstVector *p;
    if (!oso_visit_started || oso_cut ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") ||
        !ray || ray!=oso_player_actor(1) || !ray->hGlobalMatrix) return 0;
    p=POS_fn_vGetTranslationVectorReadOnly(ray->hGlobalMatrix);
    /* Only the bank seam observed in all six failed walks. */
    return p->xX>-.24f && p->xX<-.16f && p->xY>301.68f && p->xY<301.75f &&
           p->xZ>-8.11f && p->xZ<-8.02f;
#else
    return 0; /* standalone passive probe */
#endif
}

static int oso_stride_same(const MTH3D_tdstVector *p)
{
    return p && p->xX==oso_stride.pos.xX && p->xY==oso_stride.pos.xY && p->xZ==oso_stride.pos.xZ;
}

static int oso_stride_ready(int recheck)
{
#ifdef OSO_DIRECTOR_H
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor;
    OsoGwActor *w=&oso_gw.walker;
    WP_tdhWayPoint wp;
    DNM_tdstDynamics *d;
    DNM_tdstReport *r;
    DNM_tdstMecBaseIdCard *card;
    const MTH3D_tdstVector *p;
    unsigned long owner=oso_owner_id(0);
    uint64_t lease=oso_actor_generation(1);
    memcpy(&wp,w->mem->p_cDsgMemBuffer+8,sizeof wp);
    if (!owner || !lease || !(oso_campaign_live(1)&1u) || oso_cut ||
        !(oso_std(ray)->ulCustomBits&GAM_C_CustBitNoAI) ||
        oso_std(w->so)->ulCustomBits || oso_std(oso_gw.controller.so)->ulCustomBits ||
        oso_gw_state(&oso_gw.controller)!=6 || oso_gw_state(w)!=4 ||
        wp!=oso_gw.points[1] || w->mem->p_cDsgMemBuffer[84] ||
        oso_gw_int(w,16)!=1 || oso_gw_int(w,80)!=1 ||
        !w->obj->h_3dData || fn_h3dDataGetCurrentState(w->obj->h_3dData)!=oso_gw.walk ||
        !w->obj->h_Dynam || !(d=w->obj->h_Dynam->p_stDynamics) ||
        !(card=DNM_M_pDynamicsGetCurrentIdCard(d)) || card!=oso_gw.walk->h_LinkedMechanicsIdCard ||
        card->m_eIdentity!=DNM_eBase || card->ulFlags!=0x2825 ||
        !(r=DNM_M_p_stDynamicsGetReport(d)) || DNM_M_ulReportGetSurfaceState(r)!=5) return 0;
    p=POS_fn_vGetTranslationVectorReadOnly(w->so->hGlobalMatrix);
    if (recheck)
        return oso_stride.hero==(uintptr_t)ray && oso_stride.walker==(uintptr_t)w->so &&
               oso_stride.controller==(uintptr_t)oso_gw.controller.so && oso_stride.dynamics==(uintptr_t)d &&
               oso_stride.owner==owner && oso_stride.lease==lease && oso_stride_same(p) &&
               oso_stride_same(POS_fn_vGetTranslationVectorReadOnly(ray->hGlobalMatrix));
    if (oso_stride.hero!=(uintptr_t)ray || oso_stride.walker!=(uintptr_t)w->so ||
        oso_stride.controller!=(uintptr_t)oso_gw.controller.so || oso_stride.dynamics!=(uintptr_t)d ||
        oso_stride.owner!=owner || oso_stride.lease!=lease || !oso_stride_same(p) ||
        oso_stride.frame+1!=oso_gw.frame || GAM_g_ulAccumulatedTime<=oso_stride.clock ||
        (unsigned long)oso_gw_int(w,24)!=oso_stride.clock) oso_stride.blocked=0;
    oso_stride.pos=*p;
    if (!oso_stride_same(POS_fn_vGetTranslationVectorReadOnly(ray->hGlobalMatrix))) return 0;
    oso_stride.hero=(uintptr_t)ray;
    oso_stride.walker=(uintptr_t)w->so;
    oso_stride.controller=(uintptr_t)oso_gw.controller.so;
    oso_stride.dynamics=(uintptr_t)d;
    oso_stride.owner=owner;
    oso_stride.lease=lease;
    oso_stride.frame=oso_gw.frame;
    oso_stride.clock=GAM_g_ulAccumulatedTime;
    return 1;
#else
    (void)recheck;
    return 0;
#endif
}

static int oso_stride_recheck(void)
{
    /* A failed second lookup must not disturb the diagnostic's actors. */
    OsoGwPass saved=oso_gw;
    int ok=oso_gw_bind() && oso_stride_ready(1);
    oso_gw=saved;
    return ok;
}

static void oso_stride_stage(OsoGwActor *w,const char *event)
{
    DNM_tdstDynamics *d=w->obj->h_Dynam ? w->obj->h_Dynam->p_stDynamics : NULL;
    DNM_tdstReport *r=d ? DNM_M_p_stDynamicsGetReport(d) : NULL;
    MTH3D_tdstVector *v;
    if (!r || (uintptr_t)d!=oso_stride.dynamics || oso_gw_state(w)!=4 || !w->so->hGlobalMatrix ||
        DNM_M_ulReportGetSurfaceState(r)!=5 ||
        !oso_stride_same(POS_fn_vGetTranslationVectorReadOnly(w->so->hGlobalMatrix))) {
        oso_gw.leg=0;
        return;
    }
    if (!strcmp(event,"dispatch")) {
        v=DNM_M_p_stDynamicsGetSpeedAnim(d);
        if (oso_gw.leg!=STRIDE_DISPATCH || (unsigned long)oso_gw_int(w,24)!=oso_stride.clock ||
            DNM_M_pDynamicsGetCurrentIdCard(d)!=oso_gw.walk->h_LinkedMechanicsIdCard ||
            !w->obj->h_3dData || fn_h3dDataGetCurrentState(w->obj->h_3dData)!=oso_gw.walk ||
            DNM_M_pstGetBaseBlock(d)->ulFlags!=0xa25 || v->xX!=0 || v->xZ!=0 ||
            !(v->xY< -2.f && v->xY>= -2.47f)) {
            oso_gw.leg=0;
            return;
        }
        oso_gw.leg=STRIDE_WALK;
        /* Turn a single animation stride away from the bank edge. Keep its
         * length, normal transformation, support checks and collision solver. */
        if (oso_stride.blocked==32) {
            if (!oso_stride_recheck()) {
                oso_gw.leg=0;
                return;
            }
            oso_stride.blocked=33;
            v->xX=v->xY;
            v->xY=0.f;
            oso_gw.lateral=1;
        }
    } else if (!strcmp(event,"returned")) {
        oso_gw.leg=oso_gw.leg==STRIDE_RETURN ? STRIDE_HANDOFF : 0;
    }
}

static void oso_gw_vec(const char *name,const MTH3D_tdstVector *v)
{
    if (v) fprintf(oso_gw_output," %s=%.9g,%.9g,%.9g",name,v->xX,v->xY,v->xZ);
}

static void oso_gw_row(const OsoGwActor *a,const char *event)
{
    fprintf(oso_gw_output,"GW %lu %d %s i=%u clock=%lu",oso_gw.frame,
            a==&oso_gw.walker ? 82 : 80,event,oso_gw_state(a),(unsigned long)GAM_g_ulAccumulatedTime);
}

static void oso_gw_report(const OsoGwActor *a)
{
    DNM_tdstDynamics *d=a->obj->h_Dynam ? a->obj->h_Dynam->p_stDynamics : NULL;
    DNM_tdstReport *r=d ? DNM_M_p_stDynamicsGetReport(d) : NULL;
    fprintf(oso_gw_output," dyn=%d report=%d",d!=NULL,r!=NULL);
    if (r) fprintf(oso_gw_output," surf=%lu prev=%lu",DNM_M_ulReportGetSurfaceState(r),
                   DNM_M_ulReportGetPrevSurfaceState(r));
}

void oso_guide_watch_stage(void *actor,const char *event)
{
    OsoGwActor *a=oso_gw_match(actor);
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleTo3dData anim;
    tdxHandleToState state;
    DNM_tdstDynamics *d;
    DNM_tdstMecBaseIdCard *card;
    WP_tdhWayPoint wp;
    unsigned i;
    if (!a) return;
    if (oso_gw.leg && a==&oso_gw.walker) oso_stride_stage(a,event);
    if (!oso_gw.logging) return;
    st=a->obj->h_StandardGame;
    anim=a->obj->h_3dData;
    oso_gw_row(a,event);
    if (oso_gw.lateral && a==&oso_gw.walker && !strcmp(event,"dispatch"))
        fprintf(oso_gw_output," short_stride=1 lateral=1");
    fprintf(oso_gw_output," misc=%u bits=%lu last=%lu",(unsigned)st->ucMiscFlags,
            st->ulCustomBits,st->ulLastTrame);
    if (anim) fprintf(oso_gw_output," brain=%d,%u,%u",(int)anim->cBrainCounter,
                      (unsigned)anim->ucBrainComputationFrequency,(unsigned)anim->uwBrainMainCounter);
    if (a->so->hGlobalMatrix)
        oso_gw_vec("pos",POS_fn_vGetTranslationVectorReadOnly(a->so->hGlobalMatrix));
    if (a==&oso_gw.walker) {
        memcpy(&wp,a->mem->p_cDsgMemBuffer+8,sizeof wp);
        for (i=0;i<3 && wp!=oso_gw.points[i];i++) {}
        fprintf(oso_gw_output," d3=%d d4=%u d6=%d d8=%u d16=%d",!wp ? 0 : i<3 ? (int)i+1 : -1,
                (unsigned char)a->mem->p_cDsgMemBuffer[84],oso_gw_int(a,16),
                (unsigned)oso_gw_int(a,24),oso_gw_int(a,80));
        if (i<3) {
            oso_gw_vec("target",&wp->m_stVertex);
            fprintf(oso_gw_output," radius=%.9g",wp->m_xRadius);
        }
        state=anim ? fn_h3dDataGetCurrentState(anim) : NULL;
        fprintf(oso_gw_output," action=%s state=%p frame=%d linked=%p",
                state==oso_gw.walk ? "walk" : state==oso_gw.fall ? "fall" :
                state==oso_gw.back ? "return" : state ? "other" : "none",(void *)state,
                anim ? (int)fn_uw3dDataGetCurrentFrame(anim) : -1,
                state ? state->h_LinkedMechanicsIdCard : NULL);
        oso_gw_report(a);
        if (a->obj->h_Dynam && (d=a->obj->h_Dynam->p_stDynamics)!=NULL) {
            card=DNM_M_pDynamicsGetCurrentIdCard(d);
            fprintf(oso_gw_output," card=%p flags=%lu end=%lu counter=%d",(void *)card,
                    DNM_M_pstGetBaseBlock(d)->ulFlags,DNM_M_pstGetBaseBlock(d)->ulEndFlags,
                    DNM_M_bDynamicsIsAdvancedSize(d) ? (int)DNM_M_cDynamicsGetCollideCounter(d) : -1);
            if (card && card->m_eIdentity==DNM_eBase)
                fprintf(oso_gw_output," cardflags=%lu",card->ulFlags);
            oso_gw_vec("anim",DNM_M_p_stDynamicsGetSpeedAnim(d));
            oso_gw_vec("speed",DNM_M_pDynamicsGetPreviousSpeed(d));
        }
    }
    fputc('\n',oso_gw_output);
}

/* The condition cursor is AFTER native evaluation. GetTime is a call marker.
 * r3's actual d8 write is visible in the subsequent thought sample. */
void oso_guide_watch_ai(void *actor,void *cursor,int id,int result)
{
    OsoGwActor *a=oso_gw_match(actor);
    unsigned state,rule=g_ucNRule;
    const char *event=NULL;
    if (!a || a->ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule) return;
    state=oso_gw_state(a);
    if (id==-1) {
        if (!oso_gw.logging || !state || !cursor) return;
        oso_gw_row(a,"rule");
        fprintf(oso_gw_output," rule=%u resumed=%d\n",rule,result);
        return;
    }
    if (a==&oso_gw.controller) {
        if (state==6 && rule==2 && cursor==oso_gw.handoff+19 && id==eCond_IsInComport)
            event="handoff";
    } else if (state==4 && rule==2 && cursor==oso_gw.wp+4 && id==eCond_CollisionWP)
        event="wp";
    else if (state==4 && rule==3) {
        if (cursor==oso_gw.timer+2 && id==eCond_CollideWithGround) event="ground";
        if (cursor==oso_gw.timer+6 && id==eFunc_GetTime && result==-1) event="time";
        if (cursor==oso_gw.timer+11 && id==eCond_IsTimeElapsed) event="elapsed";
    } else if (state==7 && rule==1) {
        if (cursor==oso_gw.retry+2 && id==eCond_CollideWithNothing) event="nothing";
        if (cursor==oso_gw.retry+9 && id==eCond_CollisionWP) event="wp";
    }
    if (!event) return;
    if (oso_gw.leg) {
        if ((oso_gw.leg==STRIDE_WP && !strcmp(event,"wp") && !result) ||
            (oso_gw.leg==STRIDE_GROUND && !strcmp(event,"ground") && result==1) ||
            (oso_gw.leg==STRIDE_TIME && !strcmp(event,"time")) ||
            (oso_gw.leg==STRIDE_HANDOFF && !strcmp(event,"handoff") && !result)) oso_gw.leg++;
        else oso_gw.leg=0;
    }
    if (!oso_gw.logging) return;
    oso_gw_row(a,event);
    fprintf(oso_gw_output," rule=%u result=%d d8=%u",rule,result,(unsigned)oso_gw_int(&oso_gw.walker,24));
    oso_gw_report(&oso_gw.walker);
    fputc('\n',oso_gw_output);
}

/* Called inside the native manager. The working matrix can differ from the
 * actor matrix, especially before a safe-position restore or recursive call. */
void oso_guide_watch_path(void *actor,void *dynamics,const char *event,long depth,long detail,
                          const void *move,const void *safe,const void *ground,const void *wall)
{
    OsoGwActor *a=oso_gw_match(actor);
    DNM_tdstDynamics *d=dynamics;
    const DNM_tdstMecObstacle *g=ground,*w=wall;
    if (a!=&oso_gw.walker || !d || !a->obj->h_Dynam || d!=a->obj->h_Dynam->p_stDynamics) return;
    if (oso_gw.leg) {
        const MTH3D_tdstVector *step=move;
        if (oso_gw.leg==STRIDE_WALK && !strcmp(event,"walk")) oso_gw.leg=STRIDE_ATTEMPT;
        else if (oso_gw.leg==STRIDE_ATTEMPT && !strcmp(event,"attempt") && depth==1 &&
                 oso_stride_same(safe) && step && step->xX<-.01f && step->xY<-.01f)
            oso_gw.leg=STRIDE_CONTACT;
        else if (oso_gw.leg==STRIDE_CONTACT && !strcmp(event,"contacts") && depth==1 && g && w)
            oso_gw.leg=STRIDE_RESOLVE;
        else if (!strcmp(event,"resolved"))
            oso_gw.leg=oso_gw.leg==STRIDE_RESOLVE && oso_stride_same(POS_fn_vGetTranslationVectorReadOnly(
                         DNM_M_p_stDynamicsGetCurrentMatrix(d))) ? STRIDE_RETURN : 0;
    }
    if (!oso_gw.logging) return;
    oso_gw_row(a,event);
    fprintf(oso_gw_output," depth=%ld detail=%ld",depth,detail);
    oso_gw_vec("work",POS_fn_vGetTranslationVectorReadOnly(DNM_M_p_stDynamicsGetCurrentMatrix(d)));
    oso_gw_vec("move",move);
    oso_gw_vec("safe",safe);
    if (g) {
        oso_gw_vec("gn",&g->m_stNorm);
        oso_gw_vec("gc",&g->m_stContact);
    }
    if (w) {
        fprintf(oso_gw_output," walltype=%d",(int)w->m_eType);
        oso_gw_vec("wn",&w->m_stNorm);
        oso_gw_vec("wc",&w->m_stContact);
        oso_gw_vec("push",&w->m_stTranslation);
    }
    fputc('\n',oso_gw_output);
}

static void oso_guide_watch_begin(void)
{
    const char *path=getenv("OSO_GUIDE_WATCH");
    int near_bank=oso_stride_near();
    if ((!near_bank && (!path || !*path)) || !oso_gw_bind()) return;
    oso_gw.frame=GAM_g_ulEngineTrameNumber;
    if (near_bank && oso_stride_ready(0)) oso_gw.leg=STRIDE_WP;
    oso_gw.logging=path && *path && (oso_gw_output || (oso_gw_output=fopen(path,"a")));
    if (!oso_gw.leg && !oso_gw.logging) return;
    oso_gw.world=gp_stDynamicWorld;
    oso_guide_watch_stage(oso_gw.controller.so,"begin");
    oso_guide_watch_stage(oso_gw.walker.so,"begin");
}

static void oso_guide_watch_end(void)
{
    if (!oso_gw.lateral && oso_gw.leg!=STRIDE_BLOCKED)
        memset(&oso_stride,0,sizeof oso_stride);
    else if (oso_stride.blocked<33) oso_stride.blocked++;
    if (oso_gw.logging) {
        fprintf(oso_gw_output,"GW %lu 0 end\n",oso_gw.frame);
        fflush(oso_gw_output);
    }
    memset(&oso_gw,0,sizeof oso_gw);
}
#endif
