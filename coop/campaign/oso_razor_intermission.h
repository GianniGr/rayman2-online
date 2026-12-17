/* Host diagnostic, included once after oso_comport_id in oso_director.h.
 * See buildlogs/p61-razor.md for taps and OSRI1. No OSRV dependency.
 * No callback returns a decision. Never follow a visit pin or a DSG link. */
#ifndef OSO_RAZOR_INTERMISSION_H
#define OSO_RAZOR_INTERMISSION_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { OSRI_SHELL, OSRI_SPEAKER, OSRI_CONTROLLER, OSRI_GATE, OSRI_OUTRO, OSRI_N };
static const struct {
    long id,family,model;
    unsigned fields,bytes;
} oso_ri_profile[OSRI_N]={
    {20,16,19,71,359}, {49,15,38,15,1026}, {51,15,39,120,4147}, {18,15,17,2,5},
    {55,15,39,0,0} /* edge/activation only */
};

typedef struct {
    uintptr_t so,obj,std,mind;
} OsoRiKey;
typedef struct {
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind;
    unsigned matches,root,depth;
    long parent;
    int same;
} OsoRiSeen;
static struct {
    FILE *out;
    HIE_tdstSuperObject *roots[2];
    OsoRiKey pins[OSRI_N];
    unsigned long seq,paired,global;
} oso_ri;

static void oso_ri_reset(void)
{
    if (oso_ri.out) fclose(oso_ri.out);
    memset(&oso_ri,0,sizeof oso_ri);
}

static unsigned long oso_ri_frame(void)
{
    unsigned long t;
    if (!oso_ri.out) return 0;
    t=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!oso_visit_started || oso_seat() || !t || t!=oso_ri.paired+1 ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        gp_stDynamicWorld!=oso_ri.roots[0] || gp_stInactiveDynamicWorld!=oso_ri.roots[1]) {
        oso_ri_reset();
        return 0;
    }
    return t;
}

static int oso_ri_slot(MS_tdxHandleToStandardGame st)
{
    int i;
    if (st) for (i=0;i<OSRI_N;++i)
        if (st->otObjectPersonalType==oso_ri_profile[i].id-1) return i;
    return -1;
}

static long oso_ri_id(MS_tdxHandleToStandardGame st)
{
    return st && st->otObjectPersonalType>=0 && st->otObjectPersonalType<C_AlwaysObjectType &&
           !(st->ucMiscFlags&GAM_C_Always) ? st->otObjectPersonalType+1 : 0;
}

/* so comes from current hierarchy traversal or a live engine argument. */
static AI_tdstMind *oso_ri_mind(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

static int oso_ri_same(int i,HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,int pin)
{
    OsoRiKey now,*k;
    if (i<0 || !so || !st || st->h_SuperObject!=so ||
        oso_ri_id(st)!=oso_ri_profile[i].id ||
        st->otObjectFamilyType!=oso_ri_profile[i].family ||
        st->otObjectModelType!=oso_ri_profile[i].model) return 0;
    now.so=(uintptr_t)so;
    now.obj=(uintptr_t)HIE_fn_hGetSuperObjectObject(so);
    now.std=(uintptr_t)st;
    now.mind=(uintptr_t)oso_ri_mind(so);
    if (!now.mind) return 0;
    k=&oso_ri.pins[i];
    if (pin) *k=now;
    return k->so==now.so && k->obj==now.obj && k->std==now.std && k->mind==now.mind;
}

/* Count collisions before applying identity predicates. Never select one of
 * several candidates, even if only one has the right model. Bound bad lists. */
static int oso_ri_walk(HIE_tdstSuperObject *parent,unsigned root,unsigned depth,
                       unsigned *budget,OsoRiSeen *seen)
{
    HIE_tdstSuperObject *so;
    for (so=parent->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st;
        int i;
        if (!*budget || depth>32 || so->hFatherDyn!=parent) return 0;
        --*budget;
        st=oso_std(so);
        i=oso_ri_slot(st);
        if (i>=0) {
            OsoRiSeen *s=seen+i;
            ++s->matches;
            s->so=so;
            s->st=st;
            s->root=root;
            s->depth=depth;
            s->parent=depth==1 ? 0 : oso_ri_id(oso_std(parent));
        }
        if (so->hFirstElementDyn && !oso_ri_walk(so,root,depth+1,budget,seen)) return 0;
    }
    return 1;
}

static int oso_ri_scan(OsoRiSeen *seen,int pin)
{
    unsigned budget=8192;
    int i,ok;
    memset(seen,0,OSRI_N*sizeof *seen);
    ok=oso_ri_walk(oso_ri.roots[0],1,1,&budget,seen) &&
       oso_ri_walk(oso_ri.roots[1],2,1,&budget,seen);
    for (i=0;i<OSRI_N;++i) {
        OsoRiSeen *s=seen+i;
        if (!ok || s->matches!=1 || s->st->h_SuperObject!=s->so) {
            unsigned matches=s->matches;
            memset(s,0,sizeof *s);
            s->matches=matches;
            continue;
        }
        s->same=oso_ri_same(i,s->so,s->st,pin);
        if (s->same) s->mind=oso_ri_mind(s->so);
    }
    return ok;
}

static void oso_ri_begin(void)
{
    OsoRiSeen seen[OSRI_N];
    const char *path;
    oso_ri_reset();
    if (!oso_visit_started || !oso_director_host() ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        g_stEngineStructure.stEngineTimer.ulTrameNumber!=1 ||
        !gp_stDynamicWorld || !gp_stInactiveDynamicWorld ||
        gp_stDynamicWorld==gp_stInactiveDynamicWorld) return;
    path=getenv("OSO_RAZOR_INTERMISSION_LOG");
    if (!path || !*path || !(oso_ri.out=fopen(path,"wbx"))) return;
    oso_ri.roots[0]=gp_stDynamicWorld;
    oso_ri.roots[1]=gp_stInactiveDynamicWorld;
    (void)oso_ri_scan(seen,1); /* only pin at visit start; never adopt a replacement */
}

/* Unlike oso_rhop_phase this accepts inactive actors, I24 and a zero pool. */
static unsigned long oso_ri_phase(AI_tdstIntelligence *ai,unsigned long *count)
{
    AI_tdstScriptAI *table;
    unsigned long phase;
    *count=0;
    if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI)) return 0;
    *count=table->ulNbComport;
    return oso_comport_id(table,ai->p_stCurrentComport,&phase) ? phase : 0;
}

static const char *oso_ri_field(int i,AI_tdstMind *mind,unsigned index,
                                unsigned type,unsigned offset,size_t width)
{
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    const char *field;
    if (!mind || !(mem=mind->p_stDsgMem) || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=oso_ri_profile[i].fields ||
        vars->ulSize!=oso_ri_profile[i].bytes) return NULL;
    field=oso_poloc_field(mind,index,type,width);
    return field && field==mem->p_cDsgMemBuffer+offset ? field : NULL;
}

static long oso_ri_value(int i,AI_tdstMind *mind,unsigned index,unsigned type,unsigned offset)
{
    int32_t value;
    const char *field=oso_ri_field(i,mind,index,type,offset,
                                   type==eDsgVarType_Integer ? sizeof value : 1);
    if (!field) return -1;
    if (type!=eDsgVarType_Integer) return (unsigned char)*field;
    memcpy(&value,field,sizeof value);
    return (long)value;
}

static int oso_ri_link(OsoRiSeen *seen,int target,unsigned index,unsigned offset)
{
    uintptr_t link;
    const char *field=oso_ri_field(OSRI_CONTROLLER,seen[OSRI_CONTROLLER].mind,index,
                                   eDsgVarType_Perso,offset,sizeof link);
    if (!field || !seen[target].same) return -1;
    memcpy(&link,field,sizeof link);
    return link==(uintptr_t)seen[target].so;
}

static long oso_ri_signal(AI_tdstMind *mind)
{
    return oso_ri_value(OSRI_CONTROLLER,mind,96,eDsgVarType_Integer,2520);
}

static void oso_ri_c2(unsigned long t,OsoRiSeen *s)
{
    AI_tdstMind *speaker=s[OSRI_SPEAKER].mind,*controller=s[OSRI_CONTROLLER].mind;
    fprintf(oso_ri.out,"OSRI1 %lu %lu C2 %ld %ld %ld %ld %ld %ld %ld %ld %d %d\n",
        ++oso_ri.seq,t,
        oso_ri_value(OSRI_GATE,s[OSRI_GATE].mind,0,eDsgVarType_Boolean,4),
        oso_ri_value(OSRI_SHELL,s[OSRI_SHELL].mind,34,eDsgVarType_0To255,350),
        oso_ri_value(OSRI_SPEAKER,speaker,8,eDsgVarType_0To255,1025),
        oso_ri_value(OSRI_SPEAKER,speaker,9,eDsgVarType_Boolean,1024),
        oso_ri_value(OSRI_SPEAKER,speaker,6,eDsgVarType_Integer,688),
        oso_ri_value(OSRI_CONTROLLER,controller,83,eDsgVarType_0To255,4128),
        oso_ri_signal(controller),
        oso_ri_value(OSRI_CONTROLLER,controller,110,eDsgVarType_Integer,2608),
        oso_ri_link(s,OSRI_SPEAKER,5,104),oso_ri_link(s,OSRI_SHELL,44,2344));
}

/* Read-only tracker lookup. Never call observe/sample here: the tracker may
 * not sample an inactive body. Its last HP is NOT the current native HP. */
static const OsoCombatVictim *oso_ri_tracker(OsoRiSeen *s,unsigned long t)
{
    size_t i;
    if (!s->same || oso_combat_root!=gp_stDynamicWorld || !oso_combat_last_frame ||
        oso_combat_last_frame>t || strcmp(oso_combat_level,"Rhop_10")) return NULL;
    for (i=0;i<sizeof oso_combat_entries/sizeof *oso_combat_entries;++i) {
        const OsoCombatEntry *e=oso_combat_entries+i;
        if (e->id==20 && e->model==19 && e->so==s->so) return &e->victim;
    }
    return NULL;
}

static void oso_ri_body(unsigned long t,int i,OsoRiSeen *s)
{
    MS_tdxHandleToStandardGame st=s->st;
    const OsoCombatVictim *v=i==OSRI_SHELL ? oso_ri_tracker(s,t) : NULL;
    unsigned long ni,nr;
    unsigned long intel=oso_ri_phase(s->mind ? s->mind->p_stIntelligence : NULL,&ni);
    unsigned long reflex=oso_ri_phase(s->mind ? s->mind->p_stReflex : NULL,&nr);
    fprintf(oso_ri.out,"OSRI1 %lu %lu BODY %ld %u %u %u %ld %d %ld %ld %d %lu %d %d %d"
            " %lu %lu %lu %lu %lu %d\n",++oso_ri.seq,t,oso_ri_profile[i].id,
            s->matches,s->root,s->depth,s->parent,s->same,
            st ? (long)st->otObjectFamilyType : -1L,st ? (long)st->otObjectModelType : -1L,
            st ? (int)st->ucMiscFlags : -1,st ? (unsigned long)st->ulCustomBits : 0ul,
            st ? (int)st->eInitFlagWhenDeadOrTaken : -1,
            st ? (int)st->ucHitPoints : -1,st ? (int)st->ucHitPointsMax : -1,
            intel,ni,reflex,nr,v ? v->life : 0ul,v ? (int)v->hp : -1);
}

void oso_ri_pair(unsigned long tick,unsigned long skipped)
{
    OsoRiSeen seen[OSRI_N];
    unsigned long t=oso_ri_frame();
    int i,ok;
    if (!t) return;
    if (!tick || (oso_ri.paired && tick!=oso_ri.global+1)) {
        oso_ri_reset();
        return;
    }
    ok=oso_ri_scan(seen,0);
    fprintf(oso_ri.out,"OSRI1 %lu %lu FRAME %lu %lu %ld %lu %d\n",++oso_ri.seq,t,
            tick,(unsigned long)oso_scene_id(),(long)oso_movie_actor,skipped,ok);
    for (i=OSRI_SHELL;i<=OSRI_CONTROLLER;++i) oso_ri_body(t,i,seen+i);
    oso_ri_c2(t,seen);
    oso_ri.paired=t;
    oso_ri.global=tick;
    if (fflush(oso_ri.out) || ferror(oso_ri.out)) oso_ri_reset();
}

static void oso_ri_edge(void *actor,const OsoRule *e,unsigned long count)
{
    unsigned long t;
    MS_tdxHandleToStandardGame st;
    int i;
    if (!oso_ri.out || !actor || !e || (e->actor!=18 && e->actor!=20 &&
        e->actor!=49 && e->actor!=51 && e->actor!=55) || !(t=oso_ri_frame())) return;
    st=oso_std(actor);
    i=oso_ri_slot(st);
    fprintf(oso_ri.out,"OSRI1 %lu %lu EDGE %ld %d %lu %lu %lu %d\n",++oso_ri.seq,t,
            e->actor,e->reflex,e->from,e->to,count,
            oso_ri_id(st)==e->actor && oso_ri_same(i,actor,st,0));
}

void oso_ri_loss(void *actor,const OsoCombatEvent *e,unsigned cause)
{
    unsigned long t;
    MS_tdxHandleToStandardGame st;
    if (!actor || !e || !(t=oso_ri_frame()) || oso_ri_slot(st=oso_std(actor))!=OSRI_SHELL) return;
    fprintf(oso_ri.out,"OSRI1 %lu %lu LOSS %lu %u %u %u %u %u %u %d\n",++oso_ri.seq,t,
            e->life,e->before,e->after,e->damage,e->defeated,e->owner,cause,
            oso_ri_same(OSRI_SHELL,actor,st,0));
}

/* Numeric cursor difference only. No evaluation or reads from the cursor. */
static long oso_ri_next(AI_tdstIntelligence *ai,unsigned rule,void *next)
{
    AI_tdstComport *c;
    uintptr_t base,delta;
    if (!ai || !next || !rule || !(c=ai->p_stCurrentComport) ||
        rule>c->ucNbRules || !c->p_stRules ||
        !(base=(uintptr_t)c->p_stRules[rule-1].p_stNodeInterpret) ||
        (uintptr_t)next<base) return -1;
    delta=(uintptr_t)next-base;
    if (delta%sizeof(AI_tdstNodeInterpret) || delta/sizeof(AI_tdstNodeInterpret)>65535) return -1;
    return (long)(delta/sizeof(AI_tdstNodeInterpret));
}

/* caller and target are live superobjects; caller=NULL for engine hooks.
 * before is the saved flags byte, or -1. arg is the already evaluated operand.
 * KILL_CALL precedes dispatch; KILLED comes only from the fixed kill branch. */
void oso_ri_event(const char *op,void *caller,void *target,void *next,int before,long arg)
{
    unsigned long t,intel=0,reflex=0,count;
    MS_tdxHandleToStandardGame st,src;
    AI_tdstMind *m;
    int i,j,same;
    unsigned rule=0;
    long cursor=-1,signal=-1;
#ifdef OSO_RAZOR_NATIVE
    /* Forward the engine's live arguments before the optional file gate.
       The nonce observer has independent pins, state, checks and teardown. */
    OSO_RAZOR_NATIVE(op,caller,target,next,before,arg);
#endif
    if (!op || !target || !(t=oso_ri_frame())) return;
    st=oso_std(target);
    i=oso_ri_slot(st);
    if (i<0) return;
    src=caller ? oso_std(caller) : NULL;
    j=oso_ri_slot(src);
    same=oso_ri_same(j,caller,src,0);
    if (same) {
        m=oso_ri_mind(caller);
        intel=oso_ri_phase(m->p_stIntelligence,&count);
        reflex=oso_ri_phase(m->p_stReflex,&count);
        if (j==OSRI_CONTROLLER || (j==OSRI_OUTRO && i==OSRI_SHELL && !strcmp(op,"DEACTIVATE")))
            signal=oso_ri_signal(m); /* identical OLD_THX DSG layout */
        if (!ucIsInSchedule && !g_ucIsInMacro &&
            ((intel && g_p_stIntelligence==m->p_stIntelligence) ||
             (reflex && g_p_stIntelligence==m->p_stReflex))) {
            rule=g_ucNRule;
            cursor=oso_ri_next(g_p_stIntelligence,rule,next);
        }
    }
    fprintf(oso_ri.out,"OSRI1 %lu %lu EVENT %s %ld %ld %u %d %u %u %u %d %d %lu %lu %ld %ld %ld\n",
            ++oso_ri.seq,t,op,oso_ri_id(src),oso_ri_profile[i].id,rule,before,
            (unsigned)st->ucMiscFlags,(unsigned)st->ucHitPoints,(unsigned)st->ucHitPointsMax,
            same,oso_ri_same(i,target,st,0),intel,reflex,cursor,signal,arg);
}
#endif
