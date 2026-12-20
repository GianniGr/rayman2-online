/* PC Learn_40. Included after oso_direct_teleport.h. Leave native rules,
 * wait table, camera, contact, action, custom bit and HP setters in charge. */
#ifndef OSO_PRELUDE_H
#define OSO_PRELUDE_H

enum { P95_INIT, P95_FACE, P95_RANGE, P95_GROUND, P95_END, P95_SWITCH };
/* FNV-1a depth, tag, relocated value. See verify.py for installed offsets. */
static const struct { unsigned count; uint32_t hash; } oso_prelude_trees[]={
    {64,0x8e78ce29u},{40,0xf1cbf235u},{11,0x453da08du},
    {24,0x82eb8117u},{17,0x1119dbc7u},{24,0x59c93754u}
};

typedef struct {
    OsoDirectPin pin,look;
    HIE_tdstSuperObject *world,*button,*inactive;
    AI_tdstIntelligence *ai,*intel,*reflex;
    AI_tdstComport *table,*actions,*reactions,*previous;
    AI_tdstNodeInterpret *trees[6],*operand;
    tdxHandleToState enter,idle;
    void *draw,*dynam;
    unsigned phase,ready,refs,passed,played,waiting,disabled,enabled,failed;
    unsigned long deadline;
} OsoPrelude;
static OsoPrelude oso_pre;
void *oso_prelude_world,*oso_prelude_button;

static void oso_prelude_reset(void)
{
    oso_prelude_world=oso_prelude_button=NULL;
    memset(&oso_pre,0,sizeof oso_pre);
}

static AI_tdstMind *oso_pre_mind(tdstEngineObject *o)
{
    return o && o->h_Brain ? o->h_Brain->p_stMind : NULL;
}

static AI_tdstComport *oso_pre_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *t;
    return ai && ai->p_p_stScriptAI && (t=*ai->p_p_stScriptAI) &&
        t->ulNbComport==count ? t->p_stComport : NULL;
}

static int oso_pre_tree(OsoPrelude *s,unsigned k,AI_tdstNodeInterpret *root)
{
    unsigned i;
    uint32_t h=2166136261u;
    if (!root || (s->trees[k] && root!=s->trees[k])) return 0;
    for (i=0;i<oso_prelude_trees[k].count;i++) {
        AI_tdstNodeInterpret *n=root+i;
        uint32_t v=(uint32_t)n->uParam.ulValue;
        if (!n->ucDepth && i+1!=oso_prelude_trees[k].count) return 0;
        if (n->eType==23) {
            tdstEngineObject *o=n->uParam.p_stEngObjValue;
            if (!o) return 0;
            if (o==s->pin.fixed[0]) v=1;
            else if (o==s->pin.fixed[2]) v=3;
            else if (o==HIE_fn_hGetSuperObjectObject(s->button)) v=36;
            else if (o==HIE_fn_hGetSuperObjectObject(s->pin.controller)) v=59;
            else if (k==P95_INIT && i==58 && o->h_StandardGame &&
                o->h_StandardGame->otObjectPersonalType==70 &&
                o->h_StandardGame->otObjectFamilyType==17 &&
                o->h_StandardGame->otObjectModelType==39) v=71;
            else return 0;
        } else if (n->eType==28) {
            void *c=n->uParam.pComport;
            if (c==s->table+1) v=2;
            else if (c==s->table+2) v=3;
            else if (c==s->table+3) v=4;
            else if (c==s->actions+20) v=21;
            else if (c==s->reactions+1) v=102;
            else return 0;
        } else if (n->eType==24) {
            tdxHandleToState a=n->uParam.tdxstHandleToState;
            tdxHandleToState *saved=k==P95_GROUND ? &s->enter : &s->idle;
            tdstAnim3d *clip;
            v=k==P95_GROUND ? 163 : 0;
            if (!a || (*saved && *saved!=a) || !(clip=fn_p_stGetAnimInState(a)) ||
                clip->uwNumOfA3dGENERAL!=v || clip->uwNumberOfFrames!=(v ? 50 : 15)) return 0;
            *saved=a;
        } else if (n->eType==25) {
            if (!v || k!=P95_INIT || i!=10) return 0;
            v=1; /* I1's unrelated resource is pinned by the image verifier. */
        }
        h=(h^n->ucDepth)*16777619u;
        h=(h^n->eType)*16777619u;
        h=(h^v)*16777619u;
    }
    if (h!=oso_prelude_trees[k].hash) return 0;
    s->trees[k]=root;
    return 1;
}

static int oso_pre_shape(OsoPrelude *s)
{
    static const unsigned index[]={0,1,1,2,3};
    OsoDirectPin *p=&s->pin;
    AI_tdstMind *m,*base;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *v;
    MS_tdxHandleToStandardGame st;
    unsigned i;
    if (!p->root || p->root!=gp_stDynamicWorld || s->inactive!=gp_stInactiveDynamicWorld ||
        !p->primary || p->primary!=g_stEngineStructure.g_hMainActor ||
        !(st=oso_std(p->primary)) || st->h_SuperObject!=p->primary || st->otObjectPersonalType ||
        st->otObjectFamilyType || st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always) ||
        p->fixed[0]!=HIE_fn_hGetSuperObjectObject(p->primary) ||
        !(base=oso_pre_mind(p->fixed[0])) ||
        oso_pre_table(base->p_stIntelligence,46)!=s->actions ||
        oso_pre_table(base->p_stReflex,16)!=s->reactions ||
        !oso_credit_world() || HIE_fn_hGetSuperObjectObject(oso_credit_world())!=p->fixed[2] ||
        s->world!=oso_ly_find(21,2,20,"World") ||
        s->button!=oso_ly_find(36,16,26,"JCP_OLD_interrupteur_I4") ||
        p->controller!=oso_ly_find(59,24,35,"JCP_STH_teleport_I1") ||
        !p->controller->hGlobalMatrix || !s->button->hGlobalMatrix ||
        !(oso_std(p->controller)->ulSaveCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(p->controller))) ||
        !oso_direct_fields(m->p_stDsgMem,p->profile) ||
        !(st=oso_std(s->world)) || s->world->hFatherDyn!=p->root ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(s->world))) ||
        m->p_stReflex || s->ai!=m->p_stIntelligence || s->ai->p_stCurrentSchedule ||
        oso_pre_table(s->ai,4)!=s->table ||
        !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(v=*mem->p_p_stDsgVar) || v->ucNbDsgVar!=1 || v->ulSize!=12 ||
        !v->p_stDsgVarInfo || v->p_stDsgVarInfo->eSaveType ||
        v->p_stDsgVarInfo->ulOffsetInDsgMem || v->p_stDsgVarInfo->eDsgVarTypeId!=11) return 0;
    for (i=0;i<5;i++) {
        AI_tdstComport *b=s->table+index[i];
        if (b->p_stSchedule || !b->p_stRules || b->ucNbRules!=(index[i]==1 ? 2 : 1) ||
            !oso_pre_tree(s,i,b->p_stRules[i==P95_RANGE].p_stNodeInterpret)) return 0;
    }
    return 1;
}

/* The switch and pad may be on the inactive list during Wait(1). */
static int oso_pre_start(HIE_tdstSuperObject *world,AI_tdstNodeInterpret *node)
{
    OsoPrelude *s=&oso_pre;
    OsoDirectPin *p=&s->pin;
    AI_tdstMind *m;
    HIE_tdstSuperObject *global=oso_credit_world();
    HIE_tdstSuperObject *pad=oso_ly_find(59,24,35,"JCP_STH_teleport_I1");
    oso_prelude_reset();
    if (!pad || !(oso_std(pad)->ulCustomBits&GAM_C_CustBitNoAI)) return 0;
    p->profile=oso_direct_scope(pad);
    p->root=gp_stDynamicWorld;
    p->controller=pad;
    p->primary=g_stEngineStructure.g_hMainActor;
    s->inactive=gp_stInactiveDynamicWorld;
    s->world=world;
    if (!p->profile || p->profile->uid!=59 || !global || !p->primary ||
        !(s->button=oso_ly_find(36,16,26,"JCP_OLD_interrupteur_I4")) ||
        !(m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(world))) ||
        !(s->ai=m->p_stIntelligence) || s->ai!=g_p_stIntelligence ||
        !(s->table=oso_pre_table(s->ai,4)) || s->ai->p_stCurrentComport!=s->table ||
        !(m=oso_pre_mind(p->fixed[0]=HIE_fn_hGetSuperObjectObject(p->primary))) ||
        !(s->actions=oso_pre_table(m->p_stIntelligence,46)) ||
        !(s->reactions=oso_pre_table(m->p_stReflex,16))) return 0;
    p->fixed[2]=HIE_fn_hGetSuperObjectObject(global);
    if (!oso_pre_shape(s) || node!=s->trees[P95_INIT]) return 0;
    oso_prelude_world=world;
    oso_prelude_button=s->button;
    s->phase=1;
    return 1;
}

static int oso_pre_body(OsoPrelude *s,OsoDirectPin *p,int bind)
{
    AI_tdstMind *m=oso_pre_mind(p->recipient),*base=oso_pre_mind(p->fixed[0]);
    unsigned i;
    if (!m || !base || !p->recipient->h_3dData || !p->recipient->h_Dynam ||
        oso_pre_table(m->p_stIntelligence,46)!=s->actions ||
        oso_pre_table(m->p_stReflex,16)!=s->reactions ||
        (p->seat!=1 && (m->p_stIntelligence==base->p_stIntelligence ||
            m->p_stReflex==base->p_stReflex || p->recipient->h_3dData==p->fixed[0]->h_3dData ||
            p->recipient->h_Dynam==p->fixed[0]->h_Dynam))) return 0;
    for (i=1;i<=4;i++) {
        HIE_tdstSuperObject *peer=oso_player_actor(i);
        tdstEngineObject *o;
        AI_tdstMind *other;
        if (i==p->seat || !peer || !(o=HIE_fn_hGetSuperObjectObject(peer))) continue;
        other=oso_pre_mind(o);
        if (o->h_3dData==p->recipient->h_3dData || o->h_Dynam==p->recipient->h_Dynam ||
            (other && (other->p_stIntelligence==m->p_stIntelligence ||
            other->p_stReflex==m->p_stReflex || (other->p_stDsgMem &&
            other->p_stDsgMem->p_cDsgMemBuffer==p->hero_vars)))) return 0;
    }
    if (bind) {
        s->intel=m->p_stIntelligence;
        s->reflex=m->p_stReflex;
        s->draw=p->recipient->h_3dData;
        s->dynam=p->recipient->h_Dynam;
    }
    return s->intel==m->p_stIntelligence && s->reflex==m->p_stReflex &&
        s->draw==p->recipient->h_3dData && s->dynam==p->recipient->h_Dynam;
}

/* Inspect the dormant pad without authorizing it. The direct matcher will
 * still require an active, enabled, executing I1 -> I3 on this same actor. */
static int oso_pre_pad(OsoPrelude *s)
{
    OsoDirectPin *p=&s->pin;
    AI_tdstMind *m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(p->controller));
    AI_tdstComport *t;
    AI_tdstNodeInterpret *choice,*n;
    if (!m || m->p_stReflex || !(t=oso_pre_table(m->p_stIntelligence,6)) ||
        m->p_stIntelligence->p_stCurrentComport!=t || m->p_stIntelligence->p_stCurrentSchedule ||
        t[0].ucNbRules!=1 || t[1].ucNbRules!=34 || t[2].ucNbRules!=1 || t[4].ucNbRules!=1 ||
        !t[0].p_stRules || !t[1].p_stRules || !t[2].p_stRules || !t[4].p_stRules ||
        !(choice=t[1].p_stRules[28].p_stNodeInterpret) ||
        !(n=t[2].p_stRules->p_stNodeInterpret) || !oso_std_camera_operand(n+16)) return 0;
    if (p->table && (p->table!=t || p->ai!=m->p_stIntelligence ||
        p->actions!=p->ai->p_stActionTable ||
        (p->actions && p->slots!=p->ai->p_stActionTable->p_stEntry) ||
        p->fixed[1]!=n[16].uParam.p_stEngObjValue || p->entry!=n || p->request!=choice+5)) return 0;
    p->table=t;
    p->ai=m->p_stIntelligence;
    p->actions=p->ai->p_stActionTable;
    p->slots=p->actions ? p->ai->p_stActionTable->p_stEntry : NULL;
    p->fixed[1]=n[16].uParam.p_stEngObjValue;
    p->entry=n;
    p->request=choice+5;
#define P95_MATCH(at,spec) ((at) && oso_direct_nodes(p,at,spec,sizeof(spec)/sizeof *(spec)))
    return P95_MATCH(t[0].p_stRules->p_stNodeInterpret,oso_direct_init) &&
        P95_MATCH(n,oso_direct_entry) && P95_MATCH(t[4].p_stRules->p_stNodeInterpret,oso_direct_branch) &&
        P95_MATCH(t[1].p_stRules->p_stNodeInterpret,oso_direct_save) &&
        P95_MATCH(choice,oso_direct_select) && P95_MATCH(p->request,oso_direct_exit);
#undef P95_MATCH
}

/* Distance ranking is local to each native predicate. An approaching
 * switch user does not own the distant ending. Stable ties favor low seats. */
static int oso_pre_nearest(OsoPrelude *s,HIE_tdstSuperObject *center,OsoDirectPin *out)
{
    OsoDirectPin candidate=s->pin;
    unsigned i,found=0;
    float best=MTH_C_InfinitPlus,d;
    candidate.controller=center;
    for (i=1;i<=4;i++) if (oso_direct_measure(&candidate,i,&d,1.e12f,0)>0 && d<best) {
        *out=candidate;
        best=d;
        found=i;
    }
    return found!=0;
}

static int oso_pre_live(OsoPrelude *s,int check_connection)
{
    OsoDirectPin *p=&s->pin;
    return p->seat && !s->failed && oso_direct_playing(p) &&
        oso_direct_measure(p,p->seat,NULL,1.e12f,0) && oso_pre_body(s,p,0) &&
        (!check_connection || (p->connection && p->connection==oso_direct_connection(p->seat)));
}

/* I1 also waits for a real landing (C27). Prefer P1 if present, otherwise
 * bind this pass's d100 and ground read to one live, private Rayman. Never
 * redirect #71 or any World/camera operand, or retain this choice for I2. */
static int oso_pre_opening(OsoPrelude *s)
{
    unsigned seat;
    OsoDirectPin *p=&s->look;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *v;
    float d;
    if (!oso_direct_playing(&s->pin)) return 0;
    *p=s->pin;
    for (seat=1;seat<=4;seat++) {
        int found=oso_direct_measure(p,seat,&d,1.e12f,1);
        if (found<0) return 0;
        if (!found) continue;
        if (!oso_pre_body(s,p,1)) return 0;
        vars=*oso_pre_mind(p->recipient)->p_stDsgMem->p_p_stDsgVar;
        if (vars->ucNbDsgVar!=115 || vars->ulSize!=523) return 0;
        v=vars->p_stDsgVarInfo+100;
        return v->ulOffsetInDsgMem==490 && !v->eDsgVarTypeId && !v->eSaveType;
    }
    return 0;
}

/* #36 I6r1 independently tests MainActor against d3=80. Preserve both
 * branches, including the native disable when nobody is in range. */
void *oso_prelude_switch(void *actor,void *origin,void *target,void *next)
{
    OsoPrelude *s=&oso_pre;
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *v;
    AI_tdstNodeInterpret *n;
    OsoDirectPin pick;
    float radius;
    if (!actor || actor!=oso_prelude_button || actor!=origin || target!=s->pin.primary ||
        s->failed || s->phase!=2 || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        !oso_direct_playing(&s->pin) || !oso_pre_shape(s) ||
        s->button->hFatherDyn!=s->pin.root ||
        (oso_std(s->button)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        (oso_std(s->button)->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(s->button))) ||
        g_p_stIntelligence!=m->p_stIntelligence ||
        !(c=oso_pre_table(m->p_stIntelligence,6)) || m->p_stIntelligence->p_stCurrentComport!=c+5 ||
        c[5].ucNbRules!=2 || !c[5].p_stRules || !(n=c[5].p_stRules->p_stNodeInterpret) ||
        next!=n+4 || !oso_pre_tree(s,P95_SWITCH,n) ||
        !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_cDsgMemBufferInit ||
        !mem->p_p_stDsgVar || !(v=*mem->p_p_stDsgVar) || v->ulSize!=22 || v->ucNbDsgVar!=7 ||
        !v->p_stDsgVarInfo || v->p_stDsgVarInfo[3].ulOffsetInDsgMem!=8 ||
        v->p_stDsgVarInfo[3].eDsgVarTypeId!=7 ||
        memcmp(mem->p_cDsgMemBuffer,mem->p_cDsgMemBufferInit,12)) return target;
    memcpy(&radius,mem->p_cDsgMemBuffer+8,4);
    if (radius!=80 || !oso_pre_nearest(s,s->button,&pick)) return target;
    return pick.hero;
}

static int oso_pre_locked(OsoPrelude *s)
{
    return !s->pin.hero_vars[515] && s->intel->p_stCurrentComport==s->actions+20 &&
        s->reflex->p_stCurrentComport==s->reactions+1;
}

/* ChangeComport clears the entire action table. Require our original idle
 * three slots and reject a shared table, including overlapping arrays. */
static int oso_direct_separate(OsoDirectPin *d,HIE_tdstSuperObject *so)
{
    AI_tdstMind *m;
    unsigned i;
    if (!so || so==d->controller || !oso_std(so) ||
        !(m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(so)))) return 1;
    for (i=0;i<2;i++) {
        AI_tdstIntelligence *ai=i ? m->p_stReflex : m->p_stIntelligence;
        AI_tdstActionTable *a;
        uintptr_t x,y;
        if (!ai) continue;
        if (ai==d->ai || (a=ai->p_stActionTable)==d->actions) return 0;
        if (!a || !a->p_stEntry || !a->ucNbEntries) continue;
        x=(uintptr_t)d->slots;
        y=(uintptr_t)a->p_stEntry;
        if (x<=y ? y-x<3*sizeof *a->p_stEntry : x-y<a->ucNbEntries*sizeof *a->p_stEntry) return 0;
    }
    return 1;
}

static int oso_direct_rewindable(OsoDirectPin *d,unsigned phase)
{
    AI_tdstActionTable *a;
    AI_tdstMind *mind;
    HIE_tdstSuperObject *so;
    unsigned i;
    if ((phase!=3 && phase!=5 && phase!=2) ||
        d->controller!=oso_direct_controller || !d->controller || oso_forest_active(d) ||
        !oso_direct_playing(d) || !oso_direct_layout(d,0) ||
        !(mind=oso_pre_mind(HIE_fn_hGetSuperObjectObject(d->controller))) || mind->p_stReflex ||
        d->ai->p_stCurrentSchedule || d->table->p_stSchedule ||
        (uintptr_t)d->ai->ulNoComportInit!=(uintptr_t)d->table ||
        (*d->ai->p_p_stScriptAI)->ucActionTableNbEntry!=3 ||
        d->ai->p_stCurrentComport!=d->table+phase-1 ||
        d->ai->p_stPrevComport!=d->table+(phase==5 ? 2 : phase==2 ? 4 : 0) ||
        d->table[phase-1].p_stSchedule || d->writing ||
        (d->hero_vars && d->hero_vars==mind->p_stDsgMem->p_cDsgMemBuffer) ||
        !(a=d->ai->p_stActionTable) || a!=d->actions || !a->p_stEntry || a->p_stEntry!=d->slots ||
        a->ucNbEntries!=3 || a->ucNbEntriesUsed || a->ucCurrentEntry) return 0;
    for (i=0;i<3;i++) if (a->p_stEntry[i].bUsed || a->p_stEntry[i].p_stNode ||
        a->p_stEntry[i].ucNumRule) return 0;
    for (so=d->root->hFirstElementDyn;so;so=so->hNextBrotherDyn)
        if (!oso_direct_separate(d,so)) return 0;
    if (!oso_direct_separate(d,d->primary) ||
        !oso_direct_separate(d,g_stEngineStructure.h_StdCamCaracter)) return 0;
    for (i=1;i<=4;i++) if (!oso_direct_separate(d,oso_player_actor(i))) return 0;
    if (phase==3) return d->stage==3 && !d->seat && !d->refs;
    return d->seat && d->seat<=4 && d->owner && d->lease && d->connection &&
        (oso_std(d->controller)->ulCustomBits&(1ul<<27)) &&
        (phase==5 ? !d->resumed && d->refs==1 && !d->saved && !d->written :
         phase==2 && d->pair && d->resumed && d->refs==3 && d->retry==2 && !d->stage &&
         g_stEngineStructure.ucPreviousLevel==d->profile->previous &&
         g_stEngineStructure.ucExitIdToQuitPrevLevel==1);
}

/* Return only to cold I1. No synthetic director edge, map request or
 * replacement recipient. The original I1 must execute on another poll. */
static int oso_direct_rewind(OsoDirectPin *d,unsigned phase,unsigned long generation,int disable)
{
    MS_tdxHandleToStandardGame st=oso_std(d->controller);
    unsigned long bits=st->ulCustomBits;
    int same=phase!=3 && generation==d->connection &&
        oso_direct_measure(d,d->seat,NULL,1.e12f,0);
    if (!fn_ucChangeComportIntell(d->ai,d->table)) return 0;
    if (phase==2) {
        g_stEngineStructure.ucPreviousLevel=(unsigned char)d->old_previous;
        g_stEngineStructure.ucExitIdToQuitPrevLevel=(unsigned char)d->old_exit;
    }
    if (phase!=3) {
        if (!d->old_bit) bits&=~(1ul<<27);
        /* Never dereference a lost lease or change the Learn_40 World lock. */
        if (same && d->profile->uid!=59 && d->old_d16==1 && !d->hero_vars[515]) {
            unsigned i;
            for (i=1;i<=4;i++) {
                HIE_tdstSuperObject *so=oso_player_actor(i);
                AI_tdstMind *m;
                if (so && so!=d->hero && (m=oso_pre_mind(HIE_fn_hGetSuperObjectObject(so))) &&
                    m->p_stDsgMem && m->p_stDsgMem->p_cDsgMemBuffer==d->hero_vars) break;
            }
            if (i==5) d->hero_vars[515]=d->old_d16;
        }
    }
    if (disable) bits|=GAM_C_CustBitNoAI;
    fn_vStandardGameSetCustomBits(st,bits);
    oso_direct_reset();
    return 1;
}

/* Called at the existing fresh-rule hook, before the evaluator. In I2
 * never change the table while the old loop has rules left to index. */
static int oso_direct_rule(OsoDirectPin *d,AI_tdstNodeInterpret *node,int fresh)
{
    unsigned long generations[4];
    if (oso_forest_active(d)) return 1;
    if (g_p_stIntelligence!=d->ai) return !d->retry;
    if (!d->retry) {
        if (d->stage==3 && !d->actions && fresh && g_ucNRule==1 && node==d->entry &&
            !g_ucIsInMacro && !ucIsInSchedule && d->ai->p_stActionTable) {
            d->actions=d->ai->p_stActionTable;
            d->slots=d->ai->p_stActionTable->p_stEntry;
        }
        return 1;
    }
    if (fresh && !d->stage && g_ucNRule==1 && (d->retry==5 || d->retry==2) &&
        node==(d->retry==5 ? d->branch : d->save) &&
        oso_direct_rewindable(d,d->retry) && oso_prelude_gate(d) &&
        oso_direct_drivers(generations) &&
        (d->profile->uid!=59 || generations[d->seat-1]==d->connection))
        oso_direct_rewind(d,d->retry,generations[d->seat-1],0);
    return 0;
}

/* A released pad belongs to the old World lock. Only #21's authenticated
 * loss path may close it again. A successful request disarms the controller
 * in I2 and cannot qualify here, even during the post-request tail. */
static int oso_pre_close(OsoPrelude *s)
{
    OsoDirectPin *p=&s->pin,*d=&oso_direct;
    unsigned phase=d->stage ? d->stage : d->retry;
    MS_tdxHandleToStandardGame st=oso_std(p->controller);
    if (s->phase!=4 || s->played!=2 || !st || (st->ulCustomBits&GAM_C_CustBitNoAI)) return 0;
    if (!oso_direct_controller && !d->saved && oso_pre_pad(s)) {
        fn_vStandardGameSetCustomBits(st,st->ulCustomBits|GAM_C_CustBitNoAI);
        return 1;
    }
    if (d->controller!=p->controller || d->profile!=p->profile || d->ai!=p->ai ||
        d->table!=p->table || d->entry!=p->entry || d->request!=p->request ||
        d->fixed[1]!=p->fixed[1]) return 0;
    /* I1 -> I3 stops. World may observe loss before I3 has ever polled. */
    if (phase==3 && !d->actions) { d->actions=p->actions; d->slots=p->slots; }
    return d->actions==p->actions && d->slots==p->slots && oso_direct_rewindable(d,phase) &&
        oso_std_camera_operand(d->entry+16) &&
        (phase==3 || (p->seat==d->seat && p->owner==d->owner && p->lease==d->lease &&
         p->connection==d->connection && p->hero==d->hero && p->recipient==d->recipient)) &&
        oso_direct_rewind(d,phase,0,1);
}

/* Abandon the attempt, never pass a lock or a Wait to another seat.
 * Prove the World action table contains at most our own Wait. */
static int oso_pre_retry(OsoPrelude *s,unsigned pending)
{
    OsoDirectPin *p=&s->pin;
    AI_tdstActionTable *t=s->ai->p_stActionTable;
    unsigned i,used=0;
    if (!s->disabled || !t || !t->p_stEntry || t->ucNbEntries!=3 ||
        t->ucNbEntriesUsed!=pending) goto fail;
    for (i=0;i<t->ucNbEntries;i++) if (t->p_stEntry[i].bUsed) {
        if (t->p_stEntry[i].ucNumRule!=1 || t->p_stEntry[i].p_stNode!=s->trees[P95_END]+9)
            goto fail;
        ++used;
    }
    if (used!=t->ucNbEntriesUsed) goto fail;
    if (s->enabled) {
        unsigned long generations[4];
        if (!oso_direct_drivers(generations)) {
            /* A completed Wait no longer has a saved node. Require another
             * full idle cycle if the old binding turns out to be live. */
            if (!pending) s->waiting=0;
            return 0;
        }
        if (!oso_pre_close(s)) goto fail;
        s->enabled=0;
    } else if (!(oso_std(p->controller)->ulCustomBits&GAM_C_CustBitNoAI) || !oso_pre_pad(s)) goto fail;
    if (!fn_ucChangeComportIntell(s->ai,s->table+1)) goto fail;
    s->previous=s->table+s->phase-1;
    s->phase=2;
    s->operand=NULL;
    s->refs=s->passed=s->ready=s->played=s->waiting=s->deadline=0;
    s->intel=s->reflex=NULL;
    s->draw=s->dynam=NULL;
    p->seat=p->owner=p->connection=0;
    p->lease=0;
    p->hero=NULL;
    p->recipient=NULL;
    p->standard=NULL;
    p->hero_vars=NULL;
    return 0; /* stop this dispatch; I2 must run again from r1 */
fail:
    s->failed=1;
    return 0;
}

/* Validate actual rule starts, including the interpreter's own saved
 * Wait(100) node. Do not copy a blocking tree or resume inside its Then. */
int oso_prelude_rule(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *node,int fresh)
{
    OsoPrelude *s=&oso_pre;
    OsoDirectPin *p=&s->pin;
    MS_tdxHandleToStandardGame st=oso_std(actor);
    unsigned phase=s->phase;
    unsigned long connection;
    if (actor && actor==oso_direct_controller && !oso_direct_rule(&oso_direct,node,fresh)) return 0;
    if (!st || (st->otObjectPersonalType!=20 && st->otObjectPersonalType!=58) ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_40") ||
        !oso_director_host()) return 1;
    if (st->otObjectPersonalType==58) {
        AI_tdstComport *t=oso_pre_table(g_p_stIntelligence,6);
        if (!s->enabled || actor!=p->controller || s->failed || !t || !fresh ||
            actor->hFatherDyn!=gp_stDynamicWorld ||
            (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always))!=GAM_C_Active ||
            (st->ulCustomBits&GAM_C_CustBitNoAI)) return 0;
        if (actor==oso_direct_controller) return 1;
        /* Accepted direct requests disarm the fast path in r29. The native
         * r30..33 selector misses and r34 World.d59 still run this tick. */
        if (!oso_direct_controller && actor==oso_direct.controller && oso_direct.saved &&
            !oso_direct.stage && t==oso_direct.table && g_p_stIntelligence==oso_direct.ai &&
            g_p_stIntelligence->p_stCurrentComport==t+1 && t[1].ucNbRules==34 &&
            t[1].p_stRules && g_ucNRule>=30 && g_ucNRule<=34 &&
            g_stEngineStructure.stEngineTimer.ulTrameNumber==oso_direct.frame &&
            node==t[1].p_stRules[g_ucNRule-1].p_stNodeInterpret) return 1;
        return g_ucNRule==1 && t->p_stRules && t->ucNbRules==1 &&
            t->p_stRules->p_stNodeInterpret==node && g_p_stIntelligence->p_stCurrentComport==t &&
            oso_pre_shape(s) && oso_pre_live(s,1) && oso_pre_pad(s);
    }
    if (phase<=1) return g_ucNRule==1 && !g_ucIsInMacro && !ucIsInSchedule &&
        oso_pre_start(actor,node);
    s->operand=NULL;
    s->refs=s->passed=s->ready=0;
    if (actor!=s->world || s->failed || s->ai!=g_p_stIntelligence ||
        g_ucIsInMacro || ucIsInSchedule || !oso_pre_shape(s) ||
        s->ai->p_stCurrentComport!=s->table+phase-1 ||
        s->ai->p_stPrevComport!=s->previous ||
        !!(oso_std(p->controller)->ulCustomBits&GAM_C_CustBitNoAI)==!!s->enabled) goto fail;
    if (!oso_direct_playing(p)) return 0;
    if (phase==2) {
        if (!fresh || g_ucNRule<1 || g_ucNRule>2 || node!=s->trees[g_ucNRule]) goto fail;
        if (g_ucNRule==1) {
            if (!oso_pre_nearest(s,s->button,&s->look)) return 0;
            s->operand=node+4;
        } else {
            if (!oso_pre_nearest(s,p->controller,p)) return 0;
            s->operand=node+5;
        }
        return 1;
    }
    if (g_ucNRule!=1 || !p->seat || !p->connection) goto fail;
    if (phase==3) {
        if (!fresh || node!=s->trees[P95_GROUND] || !oso_pre_pad(s)) goto fail;
    } else if (phase!=4 || !s->played || (s->waiting ?
        fresh || node!=s->trees[P95_END]+9 : !fresh || node!=s->trees[P95_END])) goto fail;
    /* A reservation can keep the owner, lease and even actor address
     * across a rebuild. Resolve loss before inspecting the private lock. */
    if (oso_player_actor(p->seat)!=p->hero || oso_actor_generation(p->seat)!=p->lease ||
        oso_owner_id(p->seat-1)!=p->owner ||
        !((oso_campaign_live(1)&~oso_fresh_clones())&(1u<<(p->seat-1))))
        return oso_pre_retry(s,s->waiting);
    /* A missing or mismatched publication cannot prove a new connection.
     * Leave the native rule (including any action entry) pending. */
    connection=oso_direct_connection(p->seat);
    if (!connection) return 0;
    if (connection!=p->connection) return oso_pre_retry(s,s->waiting);
    if (!oso_pre_live(s,0)) goto fail;
    if (phase==3) {
        s->played=0;
        s->operand=node+2;
        return 1;
    }
    if (!oso_pre_locked(s)) goto fail;
    if (s->waiting) return 1;
    if (!PLA_fn_bTestCurrentAction(p->hero,s->enabled ? s->idle : s->enter)) goto fail;
    s->operand=node+2;
    return 1;
fail:
    s->failed=1;
    return 0;
}

void *oso_prelude_ref(void *actor,void *node,void *value)
{
    OsoPrelude *s=&oso_pre;
    if (actor!=oso_prelude_world || !s->operand || node!=s->operand ||
        !s->phase || s->failed || s->ai!=g_p_stIntelligence ||
        g_ucIsInMacro || ucIsInSchedule || value!=s->pin.fixed[0]) return value;
    s->operand=NULL;
    s->refs++;
    return (s->phase<=2 && g_ucNRule==1) ? s->look.recipient : s->pin.recipient;
}

void oso_prelude_condition(void *actor,void *next,unsigned id,long result)
{
    OsoPrelude *s=&oso_pre;
    if (!actor || actor!=oso_prelude_world || s->ai!=g_p_stIntelligence ||
        !result || s->failed || g_ucIsInMacro || ucIsInSchedule) return;
    if (s->phase==1 && s->refs==2 && id==27 && next==s->trees[P95_INIT]+56)
        s->passed=1;
    if (s->refs!=1) return;
    if ((s->phase==2 && g_ucNRule==2 && id==6 && next==s->trees[P95_RANGE]+7) ||
        (s->phase==3 && id==34 && next==s->trees[P95_GROUND]+5) ||
        (s->phase==4 && id==106 && next==s->trees[P95_END]+4)) s->passed=1;
}

/* Only reached on the success path of PLA_fn_bSetNewState. */
void oso_prelude_action(void *actor,void *hero,void *next,void *state)
{
    OsoPrelude *s=&oso_pre;
    if (!actor || actor!=oso_prelude_world || g_p_stIntelligence!=s->ai ||
        s->failed || !s->passed || hero!=s->pin.hero) return;
    if (s->phase==3 && next==s->trees[P95_GROUND]+21 && state==s->enter && s->refs==5)
        s->played=1;
    if (s->phase==4 && next==s->trees[P95_END]+9 && state==s->idle && s->refs==2)
        s->played=2;
}

void oso_prelude_wait(void *actor,void *next,long length)
{
    OsoPrelude *s=&oso_pre;
    if (actor && actor==oso_prelude_world && s->phase==4 && s->ai==g_p_stIntelligence &&
        s->played==2 && s->passed && !s->waiting && length==100 && next==s->trees[P95_END]+11) {
        s->waiting=1;
        s->deadline=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount+100;
    }
}

/* Before each original command. A true comparison is evidence only when
 * the matching Then command also executes in this dispatch. */
int oso_prelude_step(void *actor,AI_tdstNodeInterpret *n)
{
    OsoPrelude *s=&oso_pre;
    OsoDirectPin *p=&s->pin;
    AI_tdstNodeInterpret *a;
    if (actor!=oso_prelude_world || !s->phase) return 1;
    if (s->failed || g_p_stIntelligence!=s->ai || g_ucIsInMacro || ucIsInSchedule) goto fail;
    if (s->phase==1) {
        a=s->trees[P95_INIT];
        if (n==a+21) {
            if (!oso_pre_opening(s)) return 0;
            s->operand=a+23;
        } else if (n==a+52) {
            if (!s->disabled || s->refs!=1 || !oso_direct_measure(&s->look,s->look.seat,NULL,1.e12f,0) ||
                s->look.hero_vars[490] || !oso_pre_body(s,&s->look,0)) goto fail;
            s->operand=a+54;
        } else if (n==a+57 || n==a+61) {
            if (!s->passed || !s->disabled || s->refs!=2) goto fail;
            if (n==a+61) s->ready=2;
        }
        return 1;
    }
    if (s->phase==2) {
        if (g_ucNRule==1) return n==s->trees[P95_FACE] || s->refs==1;
        a=s->trees[P95_RANGE];
        if (n==a) return 1;
        if (n!=a+8 || !s->passed || !oso_direct_measure(p,p->seat,NULL,7,0) || !oso_pre_pad(s) ||
            !(p->connection=oso_direct_connection(p->seat)) || !oso_pre_body(s,p,1)) return 0;
        s->ready=3;
        return 1;
    }
    if (!oso_pre_live(s,0) || g_ucNRule!=1) goto fail;
    if (s->phase==3) {
        a=s->trees[P95_GROUND];
        if (n==a) return 1;
        if (!s->passed) goto fail;
        if (n==a+6 && s->refs==1) s->operand=a+8;
        else if (n==a+11 && s->refs==2 && !p->hero_vars[515]) s->operand=a+12;
        else if (n==a+14 && s->refs==3 && s->intel->p_stCurrentComport==s->actions+20)
            s->operand=a+15;
        else if (n==a+17 && s->refs==4 && oso_pre_locked(s)) s->operand=a+18;
        else if (n==a+21 && s->refs==5 && s->played==1 && oso_pre_locked(s) &&
            PLA_fn_bTestCurrentAction(p->hero,s->enter)) s->ready=4;
        else goto fail;
        return 1;
    }
    a=s->trees[P95_END];
    if (!oso_pre_locked(s)) goto fail;
    if (n==a && !s->waiting) return 1;
    if (n==a+5 && s->passed && s->refs==1 && !s->waiting) {
        s->operand=a+6;
        s->played=1;
        return 1;
    }
    if (s->played!=2 || !PLA_fn_bTestCurrentAction(p->hero,s->idle)) goto fail;
    if (n==a+9 && (s->waiting || (s->passed && s->refs==2))) return 1;
    if (n==a+11 && s->waiting && g_stEngineStructure.stEngineTimer.ulCurrentTimerCount>=s->deadline &&
        (s->enabled || oso_pre_pad(s))) {
        /* The engine has already retired Wait. A publication race here
         * cannot be deferred to the next tick at the same node. */
        if (p->connection!=oso_direct_connection(p->seat)) return oso_pre_retry(s,0);
        s->ready=5;
        return 1;
    }
fail:
    s->failed=1;
    return 0;
}

static void oso_prelude_edge(void *actor,const OsoRule *r)
{
    OsoPrelude *s=&oso_pre;
    if (!actor || actor!=oso_prelude_world || r->reflex) return;
    if (r->actor!=21 || r->family!=2 || r->model!=20 || s->failed ||
        r->from!=s->phase || r->to!=r->from+1 || r->to>4 ||
        g_ucNRule!=(r->from==2 ? 2u : 1u) || s->ai!=g_p_stIntelligence ||
        s->ai->p_stPrevComport!=s->table+r->from-1 ||
        s->ai->p_stCurrentComport!=s->table+r->to-1 ||
        s->ready!=r->to) s->failed=1;
    else {
        s->previous=s->table+r->from-1;
        s->phase=(unsigned)r->to;
    }
}

void oso_prelude_bit(void *actor,void *target,void *next,unsigned long before,unsigned long after)
{
    OsoPrelude *s=&oso_pre;
    if (!actor || !target || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_40") ||
        !oso_director_host() || !oso_std(actor) || oso_std(actor)->otObjectPersonalType!=20 ||
        !oso_std(target) || oso_std(target)->otObjectPersonalType!=58 ||
        oso_std(target)->ulCustomBits!=after) return;
    if (actor==oso_prelude_world && target==s->pin.controller && s->phase==1 &&
        s->ai==g_p_stIntelligence && next==s->trees[P95_INIT]+31 &&
        (before&GAM_C_CustBitNoAI) && after==before) {
        s->disabled=1;
        return;
    }
    if (actor!=oso_prelude_world || target!=s->pin.controller || s->phase!=4 ||
        s->ai!=g_p_stIntelligence || s->failed || next!=s->trees[P95_END]+16 ||
        !s->waiting || s->ready!=5 || (after&GAM_C_CustBitNoAI) ||
        before!=(after|(s->enabled ? 0 : GAM_C_CustBitNoAI))) { s->failed=1; return; }
    s->enabled=1;
    s->waiting=s->ready=0;
}

/* Mandatory extra veto for #59, including every direct commit check.
 * Never let the standard direct election choose a different, closer body. */
static int oso_prelude_gate(OsoDirectPin *d)
{
    OsoPrelude *s=&oso_pre;
    OsoDirectPin *p=&s->pin;
    if (d->profile->uid!=59 || d->profile->selector!=222) return 1;
    return s->enabled && s->phase==4 && !s->failed && d->controller==p->controller &&
        d->profile==p->profile && d->primary==p->primary && d->root==p->root &&
        d->ai==p->ai && d->table==p->table && p->entry==d->entry && p->request==d->request &&
        d->fixed[1]==p->fixed[1] && oso_std_camera_operand(d->entry+16) &&
        oso_pre_shape(s) && s->ai->p_stCurrentComport==s->table+3 &&
        s->ai->p_stPrevComport==s->table+2 && oso_pre_live(s,0) &&
        oso_pre_locked(s) && PLA_fn_bTestCurrentAction(p->hero,s->idle) &&
        (!d->seat || (d->seat==p->seat && d->lease==p->lease && d->owner==p->owner &&
            d->connection==p->connection && d->hero==p->hero));
}

static int oso_prelude_contact(OsoDirectPin *d,float *distance)
{
    OsoDirectPin *p=&oso_pre.pin;
    if (d->profile->uid!=59 || d->profile->selector!=222) return 0;
    if (oso_prelude_gate(d)) {
        OsoDirectPin candidate=*d;
        if (oso_direct_contact(&candidate,p->seat,distance)>0) {
            if (oso_prelude_gate(&candidate)) *d=candidate;
            else *distance=MTH_C_InfinitPlus;
        }
    }
    return 1;
}
#endif
