#ifndef OSO_WIPE_CHARGE_H
#define OSO_WIPE_CHARGE_H

/* GameEng.c, host simulation thread only, after P81, P82 and the director.
 * The owner supplies a visit-static trace. No World writes in this file. */
#include "oso_wipe.h"

enum { OSO_WCH_HIT=62, OSO_WCH_ZERO=63, OSO_WCH_MINE=6 };
typedef struct {
    HIE_tdstSuperObject *actor;
    AI_tdstMind *mind;
    AI_tdstAIModel *model;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *rule,*tree,*site;
    unsigned long frame,owner;
    uint64_t lease;
    unsigned kind,seat,before,current,count;
} OsoWipeChargeOp;

typedef struct {
    OsoWipeTrace *trace;
    HIE_tdstSuperObject *root,*world;
    AI_tdstMind *mind;
    tdstArray *array;
    void *cell;
    SAI_tdxHandleToListEntry reg;
    OsoWipeChargeOp op;
    unsigned before,want,setting,dispatch,stored;
} OsoWipeCharge;
static OsoWipeCharge oso_wipe_charge;

static void oso_wipe_charge_reset(void)
{
    if (oso_wipe_charge.trace) oso_wipe_charge.trace->valid=0;
    oso_wipe_charge=(OsoWipeCharge){0};
}

/* Validate the complete registered array. Never follow a cached SAI or
 * engine address: compare against newly resolved live objects first. */
static int oso_wipe_charge_read(unsigned *value)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    SAI_tdxHandleToListEntry cells[OSO_WORLD_CELLS];
    HIE_tdstSuperObject *world;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    tdstArray *array;
    if (!s->trace || !s->trace->valid || s->trace->n>3 || oso_seat() || oso_world_preview.active ||
        s->trace->base.level[15] || !s->trace->base.level[0] ||
        _stricmp((const char *)s->trace->base.level,g_stEngineStructure.szLevelName) ||
        !oso_world_cells(cells,0) || !(world=oso_credit_world()) ||
        !gp_stDynamicWorld || world->hFatherDyn!=gp_stDynamicWorld ||
        !(st=oso_std(world)) || st->otObjectPersonalType!=2 ||
        st->otObjectFamilyType!=2 || st->otObjectModelType!=2 ||
        !(mind=oso_mine_loss_mind(world)) || !(mem=mind->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        vars->ulSize!=770 || vars->ucNbDsgVar!=68 || !vars->p_stDsgVarInfo ||
        vars->p_stDsgVarInfo[42].ulOffsetInDsgMem!=144) return 0;
    array=(tdstArray *)(mem->p_cDsgMemBuffer+144);
    if (!cells[30] || cells[30]->p_vDataPointer!=M_ARRAY_ELEMENT(array,30)) return 0;
    if (s->root && (gp_stDynamicWorld!=s->root || world!=s->world ||
        mind!=s->mind || array!=s->array || cells[30]!=s->reg ||
        cells[30]->p_vDataPointer!=s->cell)) return 0;
    s->root=gp_stDynamicWorld;
    s->world=world;
    s->mind=mind;
    s->array=array;
    s->reg=cells[30];
    s->cell=cells[30]->p_vDataPointer;
    memcpy(value,s->cell,4);
    return 1;
}

/* Call before sampling/export, also at a host step boundary to invalidate
 * abandoned calls. A successful result never certifies a new loss. */
static int oso_wipe_charge_ready(OsoWipeTrace *trace)
{
    unsigned word;
    if (!trace || trace!=oso_wipe_charge.trace || oso_wipe_charge.op.kind ||
        oso_wipe_charge.setting || oso_wipe_charge.dispatch || !oso_wipe_charge_read(&word) ||
        !oso_wipe_change(trace,word,word,0)) {
        oso_wipe_charge_reset();
        if (trace) trace->valid=0;
        return 0;
    }
    return 1;
}

/* Immediately after successful seed or installation of plan.next. */
static int oso_wipe_charge_bind(OsoWipeTrace *trace)
{
    if (oso_wipe_charge.op.kind || oso_wipe_charge.setting || oso_wipe_charge.dispatch) {
        oso_wipe_charge_reset();
        if (trace) trace->valid=0;
        return 0;
    }
    if (trace!=oso_wipe_charge.trace) oso_wipe_charge_reset();
    oso_wipe_charge=(OsoWipeCharge){0};
    oso_wipe_charge.trace=trace;
    return oso_wipe_charge_ready(trace);
}

#define OSO_WCH_NODE(i,d,t,v) (n[i].ucDepth==(d) && n[i].eType==(t) && n[i].uParam.lValue==(v))
static int oso_wipe_charge_ref(AI_tdstNodeInterpret *n,unsigned depth)
{
    return OSO_WCH_NODE(0,depth,E_ti_Operator,eOperator_Dot) &&
        n[1].ucDepth==depth+1 && n[1].eType==E_ti_PersoRef &&
        n[1].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(oso_wipe_charge.world) &&
        OSO_WCH_NODE(2,depth+1,E_ti_DsgVarRef,42);
}

static int oso_wipe_charge_setter(AI_tdstNodeInterpret *n,unsigned depth,long key,long value)
{
    return OSO_WCH_NODE(0,depth,E_ti_Procedure,eProc_SetBooleanInArray) &&
        oso_wipe_charge_ref(n+1,depth+1) && OSO_WCH_NODE(4,depth+1,E_ti_Constant,key) &&
        OSO_WCH_NODE(5,depth+1,E_ti_Constant,value);
}

/* Reviewed PC operation. M62 and I6r1+6 differ only in the temporary
 * designer variable. Check the non-taken branches as well as the writer. */
static int oso_wipe_charge_tree(AI_tdstNodeInterpret *n,unsigned kind)
{
    long tmp=kind==OSO_WCH_MINE ? 4 : 37;
    if (kind==OSO_WCH_ZERO)
        return oso_wipe_charge_setter(n,1,962,0) && oso_wipe_charge_setter(n+6,1,963,0) &&
               OSO_WCH_NODE(12,0,E_ti_EndTree,0);
    return OSO_WCH_NODE(0,1,E_ti_Operator,eOperator_Affect) &&
        OSO_WCH_NODE(1,2,E_ti_DsgVarRef,tmp) &&
        OSO_WCH_NODE(2,2,E_ti_Function,eFunc_GetNumberOfBooleanInArray) &&
        oso_wipe_charge_ref(n+3,3) && OSO_WCH_NODE(6,3,E_ti_Constant,962) &&
        OSO_WCH_NODE(7,3,E_ti_Constant,963) && OSO_WCH_NODE(8,1,E_ti_KeyWord,eKeyWord_If) &&
        OSO_WCH_NODE(9,2,E_ti_DsgVarRef,tmp) && OSO_WCH_NODE(10,1,E_ti_KeyWord,eKeyWord_Then) &&
        OSO_WCH_NODE(11,2,E_ti_KeyWord,eKeyWord_If) && OSO_WCH_NODE(12,3,E_ti_Condition,eCond_Equal) &&
        OSO_WCH_NODE(13,4,E_ti_DsgVarRef,tmp) && OSO_WCH_NODE(14,4,E_ti_Constant,2) &&
        OSO_WCH_NODE(15,2,E_ti_KeyWord,eKeyWord_Then) && oso_wipe_charge_setter(n+16,3,963,0) &&
        OSO_WCH_NODE(22,2,E_ti_KeyWord,eKeyWord_Else) && OSO_WCH_NODE(23,3,E_ti_KeyWord,eKeyWord_If) &&
        OSO_WCH_NODE(24,4,E_ti_Function,eFunc_GetBooleanInArray) && oso_wipe_charge_ref(n+25,5) &&
        OSO_WCH_NODE(28,5,E_ti_Constant,963) && OSO_WCH_NODE(29,3,E_ti_KeyWord,eKeyWord_Then) &&
        oso_wipe_charge_setter(n+30,4,963,0) && OSO_WCH_NODE(36,3,E_ti_KeyWord,eKeyWord_Else) &&
        oso_wipe_charge_setter(n+37,4,962,0) && oso_wipe_charge_setter(n+43,4,963,1) &&
        (kind==OSO_WCH_MINE ? OSO_WCH_NODE(49,2,E_ti_KeyWord,eKeyWord_If) &&
                             OSO_WCH_NODE(66,0,E_ti_EndTree,0) : OSO_WCH_NODE(49,0,E_ti_EndTree,0));
}

/* P44 has just proved the wait, pilot, handback and HP target. M5 must
 * finish first. I6r1 then executes outside any macro, before I6r2 -> I8. */
static int oso_wipe_charge_ship(OsoWipeChargeOp *p,int opening)
{
    OsoMineLoss *m=&oso_mine_loss;
    AI_tdstNodeInterpret *n=p->rule;
    return m->state==OSO_ML_SWAP && m->ship==p->actor && m->ai==p->ai &&
        m->mind==p->mind && m->wait_rule==n && m->global==oso_wipe_charge.world &&
        m->global_mind==oso_wipe_charge.mind && m->seat==p->seat &&
        m->owner==p->owner && m->lease==p->lease && m->frame==p->frame &&
        m->swap==p->frame && oso_mine.swap==p->frame &&
        oso_mine.phase==OSO_MINE_RETURN && oso_mine.ship==p->actor &&
        oso_mine.hero==m->hero && m->hero && oso_mine_link()==6 &&
        g_stEngineStructure.g_hMainActor==p->actor && g_stEngineStructure.g_hNextMainActor==m->hero &&
        /* P44's post-swap pilot predicate for lethal P1 requires HP==0;
         * opening is still BEFORE SubHitPoints. P44 checked him at M5. */
        (opening || oso_mine_loss_pilot()) && oso_mine_loss_rule(6,1)==n && p->tree==n+6 &&
        p->site==n+2 && OSO_WCH_NODE(3,1,E_ti_Procedure,eProc_SubHitPoints) &&
        n[4].ucDepth==2 && n[4].eType==E_ti_PersoRef &&
        n[4].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(m->hero) &&
        OSO_WCH_NODE(5,2,E_ti_Constant,3) &&
        (opening ? g_ucIsInMacro==1 && g_p_stTreeMacro==p->site :
                   !g_ucIsInMacro && oso_std(m->hero) && oso_std(m->hero)->ucHitPoints==m->hp);
}

static int oso_wipe_charge_actor(OsoWipeChargeOp *p,int opening)
{
    int mine=p->kind==OSO_WCH_MINE;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    AI_tdstListOfMacro *list;
    AI_tdstMacro *macro;
    AI_tdstNodeInterpret *n=p->rule;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *main_mind;
    if (!p->actor || !p->seat || p->seat>4 || !p->owner || !p->lease ||
        p->frame!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        !oso_wipe_charge.trace->base.health.epoch ||
        oso_health_context(0)!=oso_wipe_charge.trace->base.health.epoch ||
        p->owner!=oso_owner_id(p->seat-1) || p->lease!=oso_actor_generation(p->seat) ||
        !p->mind || oso_mine_loss_mind(p->actor)!=p->mind || !p->model ||
        p->mind->p_stAIModel!=p->model || !p->ai || p->mind->p_stIntelligence!=p->ai ||
        g_p_stIntelligence!=p->ai || ucIsInSchedule || g_ucNRule!=1 ||
        !p->ai->p_p_stScriptAI || !(script=*p->ai->p_p_stScriptAI) ||
        p->model->p_stScriptAIIntell!=script || script->ulNbComport!=(mine ? 8u : 46u) ||
        !script->p_stComport || !(c=p->ai->p_stCurrentComport) ||
        c!=(AI_tdstComport *)script->p_stComport+(mine ? 5 : 14) || c->ucNbRules!=(mine ? 2 : 1) ||
        !c->p_stRules || !n || c->p_stRules[0].p_stNodeInterpret!=n ||
        !p->tree) return 0;
    if (mine) return oso_wipe_charge_ship(p,opening) && oso_wipe_charge_tree(p->tree,p->kind);
    if (g_ucIsInMacro!=1 || g_p_stTreeMacro!=p->site ||
        !(st=oso_death_target(p->seat-1,p->actor)) || (oso_life.dead & (1u<<(p->seat-1))) ||
        !!st->ucHitPoints!=(p->kind==OSO_WCH_HIT) ||
        !(main_mind=oso_mine_loss_mind(g_stEngineStructure.g_hMainActor)) ||
        main_mind->p_stAIModel!=p->model ||
        !(list=p->model->p_stListOfMacro) || list->ucNbMacro!=65 || !list->p_stMacro ||
        p->site!=n+(p->kind==OSO_WCH_HIT ? 126 : 146) ||
        !OSO_WCH_NODE(109,1,E_ti_KeyWord,eKeyWord_If) ||
        !OSO_WCH_NODE(110,2,E_ti_Function,eFunc_GetHitPoints) ||
        !OSO_WCH_NODE(111,3,E_ti_KeyWord,eKeyWord_Me) ||
        !OSO_WCH_NODE(112,1,E_ti_KeyWord,eKeyWord_Then) ||
        !OSO_WCH_NODE(127,1,E_ti_KeyWord,eKeyWord_Else) ||
        n[126].eType!=E_ti_MacroRef || n[126].ucDepth!=2 || n[126].uParam.p_stMacro!=list->p_stMacro+62 ||
        n[146].eType!=E_ti_MacroRef || n[146].ucDepth!=2 || n[146].uParam.p_stMacro!=list->p_stMacro+63)
        return 0;
    macro=list->p_stMacro+p->kind;
    return macro->p_stInitTree && macro->p_stCurrentTree &&
        macro->p_stInitTree->p_stNodeInterpret==p->tree &&
        macro->p_stCurrentTree->p_stNodeInterpret==p->tree && oso_wipe_charge_tree(p->tree,p->kind);
}
#undef OSO_WCH_NODE

static void oso_wipe_charge_open(void *actor,AI_tdstMind *mind,AI_tdstNodeInterpret *site,
                            AI_tdstNodeInterpret *tree,unsigned kind)
{
    OsoWipeChargeOp *p=&oso_wipe_charge.op;
    AI_tdstComport *c;
    unsigned i;
    p->actor=actor;
    p->mind=mind;
    p->model=mind->p_stAIModel;
    p->ai=mind->p_stIntelligence;
    p->kind=kind;
    p->site=site;
    p->tree=tree;
    p->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (kind==OSO_WCH_MINE) p->seat=oso_mine_loss.seat;
    else for (i=1;i<=4;i++) if (oso_player_actor(i)==actor) p->seat=i;
    if (!p->seat || p->seat>4 || !p->ai || !(c=p->ai->p_stCurrentComport) ||
        !c->p_stRules || !(p->rule=c->p_stRules[0].p_stNodeInterpret)) goto fail;
    p->owner=oso_owner_id(p->seat-1);
    p->lease=oso_actor_generation(p->seat);
    if (!oso_wipe_charge_read(&p->before) || (p->before&6u)!=oso_wipe_bits(oso_wipe_charge.trace) ||
        !oso_wipe_charge_actor(p,1)) goto fail;
    p->current=p->before;
    return;
fail:
    oso_wipe_charge_reset();
}

void oso_wipe_charge_macro(void *actor,void *caller,void *tree)
{
    AI_tdstMind *mind;
    AI_tdstListOfMacro *list;
    AI_tdstNodeInterpret *n=caller;
    if (!oso_wipe_charge.trace) return;
    if (oso_wipe_charge.op.kind || oso_wipe_charge.setting || oso_wipe_charge.dispatch) {
        oso_wipe_charge_reset();
        return;
    }
    if (!n || !(mind=oso_mine_loss_mind(actor)) || !mind->p_stAIModel ||
        !(list=mind->p_stAIModel->p_stListOfMacro) || list->ucNbMacro!=65 ||
        !list->p_stMacro) return;
    if (n->uParam.p_stMacro==list->p_stMacro+62 || n->uParam.p_stMacro==list->p_stMacro+63)
        oso_wipe_charge_open(actor,mind,n,tree,n->uParam.p_stMacro==list->p_stMacro+62 ? 62 : 63);
}

static void oso_wipe_charge_finish(void *actor,void *next,int finished)
{
    OsoWipeChargeOp *p=&oso_wipe_charge.op;
    unsigned bits=p->before&6u,word,clear=p->kind==OSO_WCH_ZERO;
    unsigned count=clear || bits==2 ? 2 : !!bits;
    unsigned result=clear ? 0 : bits==6 ? 2 : bits==2 ? 4 : 0;
    unsigned end=clear ? 12 : p->kind==OSO_WCH_MINE ? 66 : 49;
    if (!finished || next!=p->tree+end || actor!=p->actor ||
        oso_wipe_charge.setting || oso_wipe_charge.dispatch || p->count!=count ||
        !oso_wipe_charge_read(&word) || word!=p->current || word!=((p->before&~6u)|result) ||
        !oso_wipe_charge_actor(p,0) || (p->kind==OSO_WCH_MINE && oso_mine_loss.inventory!=result/2) ||
        !oso_wipe_change(oso_wipe_charge.trace,p->before,word,bits!=result)) {
        oso_wipe_charge_reset();
        return;
    }
    *p=(OsoWipeChargeOp){0};
}

void oso_wipe_charge_return(void *actor,void *caller,void *tree,void *next,int finished)
{
    OsoWipeChargeOp *p=&oso_wipe_charge.op;
    OsoMineLoss *m=&oso_mine_loss;
    if (!oso_wipe_charge.trace) return;
    if (p->kind) {
        oso_wipe_charge_finish(actor,next,finished && caller==p->site && tree==p->tree);
    } else if (actor && m->state==OSO_ML_SWAP && actor==m->ship) {
        AI_tdstNodeInterpret *macro=oso_mine_loss_macro(5);
        if (!finished || !macro || macro!=tree || next!=macro+5 || !m->wait_rule ||
            caller!=m->wait_rule+2 || !m->mind) oso_wipe_charge_reset();
        else oso_wipe_charge_open(actor,m->mind,caller,m->wait_rule+6,OSO_WCH_MINE);
    }
}

void oso_wipe_charge_rule(void *actor,void *next,int finished)
{
    if (oso_wipe_charge.op.kind)
        oso_wipe_charge_finish(actor,next,finished && oso_wipe_charge.op.kind==OSO_WCH_MINE);
}

/* Both endpoints of SetBooleanInArray. Index is still full-width and
 * zero-based. Only the exact ordered setters may run inside the scope. */
void oso_wipe_charge_before(void *actor,void *site,void *next,void *mind,unsigned id,
                       unsigned long index,int state)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    OsoWipeChargeOp *p=&s->op;
    unsigned at,mask,bits=p->before&6u;
    if (!s->trace) return;
    if (s->setting || s->dispatch) goto fail;
    if (mind!=s->mind || id!=42 || (index>>5)!=30) {
        if (p->kind || (mind==s->mind && id==42 && (index>>5)>=OSO_WORLD_CELLS)) goto fail;
        return;
    }
    if (!oso_wipe_charge_read(&s->before)) goto fail;
    if (p->kind) {
        if (p->kind==OSO_WCH_ZERO) at=p->count ? 6 : 0;
        else at=bits==6 ? 16 : bits==4 ? 30 : p->count ? 43 : 37;
        if (actor!=p->actor || !oso_wipe_charge_actor(p,0) || s->before!=p->current ||
            p->count>=2 || (p->kind!=OSO_WCH_ZERO && (!bits || (bits!=2 && p->count))) ||
            site!=p->tree+at || next!=p->tree+at+6 ||
            index+1!=(unsigned long)p->tree[at+4].uParam.lValue ||
            !!state!=p->tree[at+5].uParam.lValue) goto fail;
    }
    mask=1u<<(index&31);
    s->want=state ? s->before|mask : s->before&~mask;
    s->setting=1;
    return;
fail:
    oso_wipe_charge_reset();
}

/* Also intercept direct array assignments (including same-frame reversals)
 * and check dispatch + actual integer destination, not just procedure args. */
int oso_wipe_charge_dsg(void *mind,unsigned id,unsigned pos,void *addr)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    if (!s->trace) return 0;
    if (addr==s->cell) { /* scalar designer alias, regardless of type */
        oso_wipe_charge_reset();
        return 0;
    }
    if (pos!=30 || (addr!=s->array && (mind!=s->mind || id!=42))) return 0;
    if (mind!=s->mind || id!=42 || addr!=s->array || s->dispatch || s->setting>1 ||
        (!s->setting && (s->op.kind || !oso_wipe_charge_read(&s->before)))) {
        oso_wipe_charge_reset();
        return 0;
    }
    s->dispatch=1;
    return 1;
}

void oso_wipe_charge_array(void *array,unsigned pos,void *element)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    if (!s->trace || element!=s->cell) return;
    if (array!=s->array || pos!=30 || s->dispatch!=1) oso_wipe_charge_reset();
    else s->dispatch=2;
}

void oso_wipe_charge_store(void *addr)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    if (!s->trace || addr!=s->cell) return;
    if (s->dispatch!=2 || s->stored) oso_wipe_charge_reset();
    else s->stored=1;
}

void oso_wipe_charge_written(int ok)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    unsigned word;
    if (!s->trace) return;
    if (!ok || !s->dispatch || !s->stored || !oso_wipe_charge_read(&word) ||
        (s->setting ? word!=s->want : !oso_wipe_change(s->trace,s->before,word,0))) {
        oso_wipe_charge_reset();
        return;
    }
    s->dispatch=s->stored=0;
    if (s->setting) s->setting=2;
}

void oso_wipe_charge_after(int got,unsigned value,int set)
{
    OsoWipeCharge *s=&oso_wipe_charge;
    unsigned word;
    if (!s->setting) return;
    if (!got || !set || value!=s->before || s->setting!=2 ||
        !oso_wipe_charge_read(&word) || word!=s->want) {
        oso_wipe_charge_reset();
        return;
    }
    s->setting=0;
    if (s->op.kind) {
        s->op.current=word;
        s->op.count++;
    } else if (!oso_wipe_change(s->trace,s->before,word,0)) oso_wipe_charge_reset();
}
#endif
