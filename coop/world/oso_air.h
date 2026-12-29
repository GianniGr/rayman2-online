#ifndef OSO_AIR_H
#define OSO_AIR_H

/* GameEng.c after the native player/life and mushroom checks. No extra
 * frame clock, health setter or artificial refill. Only the original air
 * instructions write points. See python -B -m world.air_profiles. */
#ifdef RAYMAN2_REGRESS
extern uint64_t oso_air_serial(unsigned long,void *);
typedef struct {
    HIE_tdstSuperObject *hero;
    tdstEngineObject *object;
    unsigned long owner;
    uint64_t lease;
    unsigned seat;
} OsoAirKey;

typedef struct {
    OsoAirKey key;
    float points,limit;
    unsigned long time;
    unsigned char visible,surfaced,warned,zero55;
} OsoAir;

typedef struct {
    HIE_tdstSuperObject *source;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *root,*air;
    OsoAirKey key;
    unsigned long frame;
    uint64_t serial;
    unsigned rule,lum,spent,debited,real;
} OsoAirRun;

static OsoAir oso_air_rows[4],oso_air_initial;
static OsoAirRun *oso_air_run;
void *oso_air_icon;
static unsigned oso_air_ready;

#ifdef OSO_CONTACT_GUEST
#include "oso_stage_totals.h"
extern const uint32_t *oso_lum_pair(unsigned long,unsigned long,unsigned *,unsigned *,int *);

/* PC Fix #5, before I2 rule 1, after the guest's WORLD poll. The paired
 * history rejects a missing companion, stale interval or interrupted run.
 * Stage ownership is authoritative even when a rescue has no contact. */
static struct {
    OsoGuestSwitch last;
    unsigned long visit;
    uint32_t seen[45];
} oso_popup;

static void oso_popup_poll(unsigned char *mem)
{
    const char *map=g_stEngineStructure.szLevelName;
    const OsoStageTotals *stage;
    const uint32_t *now;
    unsigned long tick=oso_snapshot_tick(),epoch=oso_snapshot_epoch(),visit=oso_scene_visit();
    int seat=oso_seat(),yellow=0,cage=0,weight;
    unsigned contacts,ordinal;
    OsoGuestSwitch prev=oso_popup.last;
    if (!mem || !gp_stDynamicWorld || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !oso_level() || _stricmp(map,oso_level()) || !_stricmp(map,"Jail_20") ||
        !(stage=oso_stage_totals(map)) || !stage->yellow_total ||
        !(now=oso_lum_pair(tick,tick,&contacts,&ordinal,&weight))) {
        oso_popup.last.tick=0;
        return;
    }
    if (epoch!=prev.epoch || seat!=prev.seat || visit!=oso_popup.visit) {
        memset(oso_popup.seen,0,sizeof oso_popup.seen);
        prev.tick=0;
    }
    if (tick==prev.tick) return;
    if (prev.tick && tick>prev.tick &&
        oso_lum_pair(prev.tick,tick,&contacts,&ordinal,&weight)) {
        yellow=oso_stage_owned(now,stage->yellow_first,stage->yellow_total)>
               oso_stage_owned(oso_popup.seen,stage->yellow_first,stage->yellow_total);
        cage=oso_stage_owned(now,stage->cage_first,stage->cage_total)>
             oso_stage_owned(oso_popup.seen,stage->cage_first,stage->cage_total);
    }
    /* A bundle or several grants before one AI pass need only one request.
     * Consume before validation so an unavailable display never replays it. */
    for (unsigned i=0;i<45;++i) oso_popup.seen[i]|=now[i];
    oso_popup.last=(OsoGuestSwitch){tick,epoch,seat};
    oso_popup.visit=visit;
    if (yellow || cage) {
        static OsoEntity pending[OSO_ENTITY_CAP];
        long hp[2],count,partial;
        unsigned long stamp;
        if (!oso_decode_world(oso_world_line(),pending,hp,&stamp,&count,&partial) ||
            stamp!=tick || partial) return;
        if (yellow) mem[161]=1; /* d9 -> I2r12 */
        if (cage) mem[162]=1;   /* d8 -> I2r13; no global or health notification */
    }
}
#endif

void oso_air_reset(void)
{
    memset(oso_air_rows,0,sizeof oso_air_rows);
#ifdef OSO_CONTACT_GUEST
    memset(&oso_popup,0,sizeof oso_popup);
#endif
    oso_air_initial=(OsoAir){0};
    oso_air_ready=0;
    oso_air_run=NULL;
    oso_air_icon=NULL;
}

static int oso_air_host(void)
{
    const char *dir,*players;
    return !oso_seat() && (dir=getenv("OSO_DIR")) && *dir &&
        (players=getenv("OSO_PLAYERS")) && *players;
}

static int oso_air_field(AI_tdstDsgVar *vars,unsigned index,unsigned offset,unsigned kind)
{
    AI_tdstDsgVarInfo *f=vars->p_stDsgVarInfo+index;
    return f->ulOffsetInDsgMem==offset && f->eDsgVarTypeId==kind && !f->eSaveType;
}

static unsigned char *oso_air_memory(tdstEngineObject *obj,int icon)
{
    AI_tdstMind *mind=oso_mushroom_mind(obj);
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *v;
    if (!mind || !(mem=mind->p_stDsgMem) || !mem->p_p_stDsgVar ||
        !(v=*mem->p_p_stDsgVar) || !v->p_stDsgVarInfo) return NULL;
    if (icon ? (v->ucNbDsgVar!=58 || v->ulSize!=165 ||
                !oso_air_field(v,14,24,7) || !oso_air_field(v,22,52,5) ||
                !oso_air_field(v,33,154,0) || !oso_air_field(v,42,145,0) ||
                !oso_air_field(v,43,144,0)) :
               (v->ucNbDsgVar!=115 || v->ulSize!=523 || !oso_air_field(v,91,412,7))) return NULL;
    return (unsigned char *)mem->p_cDsgMemBuffer;
}

static int oso_air_same(OsoAirKey a,OsoAirKey b)
{
    return a.seat && a.seat==b.seat && a.hero==b.hero && a.object==b.object &&
           a.owner==b.owner && a.lease==b.lease;
}

static OsoAirKey oso_air_key(unsigned seat)
{
    HIE_tdstSuperObject *hero,*main=g_stEngineStructure.g_hMainActor;
    tdstEngineObject *obj,*base;
    MS_tdxHandleToStandardGame st;
    unsigned long rank;
    if (seat>=1 && seat<=4 && main && gp_stDynamicWorld &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        (hero=oso_player_actor(seat)) && oso_mushroom_live(seat,hero) &&
        (st=oso_std(hero)) && !st->otObjectFamilyType && !st->otObjectModelType &&
        (obj=HIE_fn_hGetSuperObjectObject(hero)) && obj->h_CollSet &&
        oso_air_memory(obj,0) && (base=HIE_fn_hGetSuperObjectObject(main))) {
        rank=(unsigned long)st->otObjectPersonalType-C_AlwaysObjectType;
        if (seat==1 ? (hero==main && !st->otObjectPersonalType && !(st->ucMiscFlags&GAM_C_Always)) :
            (hero!=main && (st->ucMiscFlags&GAM_C_Always) &&
             rank<g_stAlways.ulMaxNumberOfAlways && g_stAlways.d_stAlwaysSuperObject &&
             &g_stAlways.d_stAlwaysSuperObject[rank]==hero && g_stAlways.d_hAlwaysGenerator &&
             g_stAlways.d_hAlwaysGenerator[rank]==main && obj->h_CollSet!=base->h_CollSet &&
             oso_mushroom_private(obj,base)))
            return (OsoAirKey){hero,obj,oso_owner_id(seat-1),oso_actor_generation(seat),seat};
    }
    return (OsoAirKey){0};
}

/* One-way publication seam. Call on the simulation thread with the exact
 * roster tuple. Never create/bind an account in response to a read. */
int oso_air_read(unsigned seat,unsigned long owner,uint64_t lease,float *points,float *limit)
{
    OsoAirKey k;
    OsoAir *row;
    if (!points || !limit || !oso_air_host() || !(k=oso_air_key(seat)).seat ||
        owner!=k.owner || lease!=k.lease) return 0;
    row=oso_air_rows+seat-1;
    if (!oso_air_same(k,row->key)) return 0;
    *points=row->points;
    *limit=row->limit;
    return 1;
}

static OsoAir *oso_air_bind(OsoAirKey key)
{
    OsoAir *row;
    if (!key.seat || oso_air_ready!=3) return NULL;
    row=oso_air_rows+key.seat-1;
    if (!oso_air_same(row->key,key)) {
        *row=oso_air_initial; /* observed Fix #5 I1r1 P378/P379 pair */
        row->key=key;
    }
    row->zero55=0; /* a live hero is not still awaiting its death notification */
    return row;
}

static int oso_air_current(OsoAirRun *run)
{
    return run && run->frame==GAM_g_ulEngineTrameNumber && run->ai==g_p_stIntelligence &&
        !g_ucIsInMacro && !ucIsInSchedule && run->rule==g_ucNRule &&
        oso_air_same(run->key,oso_air_key(run->key.seat)) &&
        oso_air_same(run->key,oso_air_rows[run->key.seat-1].key);
}

static uint64_t oso_air_allocation(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    if (!st || !(st->ucMiscFlags&GAM_C_Always) || st->otObjectPersonalType<C_AlwaysObjectType)
        return 0;
    return oso_air_serial((unsigned long)st->otObjectPersonalType-C_AlwaysObjectType,so);
}

static void oso_air_trace(const char *op,OsoAirKey key,HIE_tdstSuperObject *source,
                          unsigned site,float before,float delta,float after)
{
    const char *path=getenv("OSO_AIR_LOG");
    FILE *f;
    if (!path || !*path || !(f=fopen(path,"ab"))) return;
    fprintf(f,"AIR1 %s %lu %lu %u %lu %llu %ld %ld %llu %u %u %s %.9g %.9g %.9g\n",
        g_stEngineStructure.szLevelName,oso_sim,(unsigned long)GAM_g_ulEngineTrameNumber,
        key.seat,key.owner,(unsigned long long)key.lease,(long)oso_std(key.hero)->otObjectPersonalType+1,
        (long)oso_std(source)->otObjectPersonalType+1,(unsigned long long)oso_air_allocation(source),
        (unsigned)g_ucNRule,site,op,before,delta,after);
    fclose(f);
}

/* Hash depth, type and literal bits in order. Runtime object/comport/sound
 * pointers are relocated. Verify the Ray and I44 references separately.
 * The selected fragments contain no yield, schedule, macro or goto. */
static int oso_air_fragment(AI_tdstNodeInterpret *dst,AI_tdstNodeInterpret *root,
                            unsigned rule,tdstEngineObject *main)
{
    static const unsigned char ranges[][8]={{0,11,14,17,41,42,118,201},{0,20,42,46}};
    const unsigned char *span=ranges[rule==5];
    unsigned hash=2166136261u,i,j,n=0;
    AI_tdstMind *mind=oso_mushroom_mind(main);
    AI_tdstComport *actions;
    if (!mind || !(actions=oso_mushroom_table(mind->p_stIntelligence,44))) return 0;
    for (i=0;i<(rule==5 ? 46u : 201u);++i)
        if (root[i].eType==E_ti_EndTree) return 0;
    for (j=0;j<(rule==5 ? 4u : 8u);j+=2) for (i=span[j];i<span[j+1];++i) {
        AI_tdstNodeInterpret x=root[i];
        unsigned value=(unsigned)x.uParam.lValue;
        if (x.eType==E_ti_PersoRef) {
            if (i!=4 && x.uParam.p_stEngObjValue!=main) return 0;
            value=0;
        } else if (x.eType==E_ti_ComportRef) {
            if (x.uParam.pComport!=actions+43) return 0;
            value=0;
        } else if (x.eType==E_ti_SoundEventRef) value=0;
        hash=(hash^x.ucDepth)*16777619u;
        hash=(hash^x.eType)*16777619u;
        hash=(hash^value)*16777619u;
        x.uwNodeToSkip=0;
        dst[n++]=x;
    }
    dst[n]=(AI_tdstNodeInterpret){0};
    dst[n].eType=E_ti_EndTree;
    return hash==(rule==5 ? 0x76f8c61eu : 0x05bb8837u);
}

/* The air branch has a timer and three independent HUD/sound latches.
 * Only these four fields are written by the projected script. */
static void oso_air_swap(OsoAir *r,unsigned char *mem)
{
    unsigned long time;
    unsigned char v;
    memcpy(&time,mem+52,4);
    memcpy(mem+52,&r->time,4);
    r->time=time;
    v=mem[154]; mem[154]=r->visible; r->visible=v;
    v=mem[145]; mem[145]=r->surfaced; r->surfaced=v;
    v=mem[144]; mem[144]=r->warned; r->warned=v;
}

static void oso_air_guests(OsoAirRun *run,AI_tdstNodeInterpret *copy,unsigned char *mem)
{
    unsigned seat,i;
    unsigned char action=g_ucNewActionReturn,use=g_ucUseDefaultActionReturn;
    unsigned char proc=AI_g_ucProcedureActionReturn;
    AI_tdstGetSetParam result;
    run->air=copy+(run->rule==1 ? 15 : 0);
    for (seat=2;seat<=4;++seat) {
        OsoAir *r=oso_air_bind(run->key=oso_air_key(seat));
        if (!r) continue;
        for (i=0;copy[i].eType!=E_ti_EndTree;++i)
            if (copy[i].eType==E_ti_PersoRef && i!=4) copy[i].uParam.p_stEngObjValue=run->key.object;
        run->debited=run->real=0;
        oso_air_swap(r,mem);
        fn_p_stIntelligenceEvalTreeEngine(run->source,copy,&result);
        oso_air_swap(r,mem);
        g_ucNewActionReturn=action;
        g_ucUseDefaultActionReturn=use;
        AI_g_ucProcedureActionReturn=proc;
    }
    run->debited=run->real=0;
    run->key=oso_air_key(1);
    oso_air_bind(run->key);
    run->air=run->root+(run->rule==1 ? 118 : 0);
}

/* An unoccupied template must not consume air or receive a hit. Return
 * the original suffix for P1; abort a revoked guest's private projection. */
AI_tdstNodeInterpret *oso_air_step(AI_tdstNodeInterpret *node)
{
    OsoAirRun *run=oso_air_run;
    if (run->rule==5 && node==run->air+8 && oso_air_current(run)) {
        float air=oso_air_rows[run->key.seat-1].points;
        oso_air_trace("F102_LOW",run->key,run->source,5,air,0,air);
    }
    if (run->key.seat>1) return oso_air_current(run) ? node : NULL;
    if (run->rule==1 && (uintptr_t)node-(uintptr_t)run->air<83*sizeof *node && !oso_air_current(run))
        return run->root+201;
    return node;
}

/* Capture what the distance operand actually read, after the normal MAIN
 * resolver (including the whale selector). Never rerun nearest-player. */
void oso_air_main(void *actor,void *node,void *object)
{
    OsoAirRun *run=oso_air_run;
    unsigned seat;
    if (!run || !run->lum || actor!=run->source || node!=run->root+3 ||
        run->key.seat || run->spent) return;
    for (seat=1;seat<=4;++seat) {
        OsoAirKey k=oso_air_key(seat);
        if (k.object==object && (run->lum!=6 ||
            (run->serial && actor==oso_running_pickup && k.hero==oso_pickup_owner)) &&
            oso_air_bind(k)) { run->key=k; return; }
    }
}

AI_tdstNodeInterpret *oso_air_rule(HIE_tdstSuperObject *so,AI_tdstIntelligence *ai,
                                   AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    OsoAirRun run={0},*previous=oso_air_run;
    void *prior=oso_air_icon;
    AI_tdstNodeInterpret *next,copy[99];
    AI_tdstMind *mind;
    AI_tdstComport *table;
    unsigned char *mem;
    unsigned rule=g_ucNRule;
    int icon=st && st->otObjectPersonalType==4 && st->otObjectFamilyType==4 &&
             st->otObjectModelType==4 && (rule==1 || rule==5);
#ifdef OSO_CONTACT_GUEST
    if (icon && rule==1 && oso_seat() && !g_ucIsInMacro && !ucIsInSchedule &&
        ai && ai==g_p_stIntelligence && (mind=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so))) &&
        ai==mind->p_stIntelligence && (table=oso_mushroom_table(ai,3)) &&
        ai->p_stCurrentComport==table+1 && AI_M_GetNbRules(ai)==19 && AI_M_GetRules(ai) &&
        tree && tree==AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0))) {
        mem=oso_air_memory(HIE_fn_hGetSuperObjectObject(so),1);
        if (mem && ((char *)mem==mind->p_stDsgMem->p_cDsgMemBufferInit ||
            !oso_air_field(*mind->p_stDsgMem->p_p_stDsgVar,8,162,0) ||
            !oso_air_field(*mind->p_stDsgMem->p_p_stDsgVar,9,161,0))) mem=NULL;
        oso_popup_poll(mem);
    }
#endif
    if ((icon || (st && st->otObjectFamilyType==9 && (rule==1 || rule==2))) &&
        !g_ucIsInMacro && !ucIsInSchedule && ai && ai==g_p_stIntelligence &&
        (mind=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so))) && ai==mind->p_stIntelligence &&
        (table=oso_mushroom_table(ai,2)) && ai->p_stCurrentComport==table+1 &&
        AI_M_GetNbRules(ai)>=rule && AI_M_GetRules(ai) &&
        tree==AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,rule-1)) && oso_air_host()) {
        run.source=so; run.ai=ai; run.root=tree; run.rule=rule;
        run.frame=GAM_g_ulEngineTrameNumber;
        if (icon && AI_M_GetNbRules(ai)==19 && g_stEngineStructure.g_hMainActor &&
            (mem=oso_air_memory(HIE_fn_hGetSuperObjectObject(so),1)) &&
            oso_air_fragment(copy,tree,rule,HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor))) {
            oso_air_icon=so;
            oso_air_run=&run;
            oso_air_guests(&run,copy,mem);
        } else if (!icon) {
            char model[16];
            oso_type_label(model,st->otObjectModelType,1);
            if (rule==2 && !strcmp(model,"MIC_LumsBulle")) run.lum=6;
            if (rule==1 && !strcmp(model,"Alw_Lums_Model")) run.lum=131;
            if (rule==1 && !strcmp(model,"CHR_lums_basic")) run.lum=163;
            if (run.lum) {
                run.serial=oso_air_allocation(so);
                oso_air_icon=NULL;
                oso_air_run=&run;
            }
        }
    }
    next=fn_p_stIntelligenceEvalTreeEngine(so,tree,value);
    oso_air_run=previous;
    oso_air_icon=prior;
    return next;
}

static float oso_air_sink;
void oso_air_storage(void *actor,void *site,float **pts,float **limit)
{
    AI_tdstNodeInterpret *n=site;
    OsoAirRun *r=oso_air_run;
    int add=n->eType==E_ti_Procedure && n->uParam.lValue==382;
    if (r && actor==r->source && oso_air_current(r)) {
        OsoAir *row=oso_air_rows+r->key.seat-1;
        if (!r->lum || (add && !r->spent && r->serial==oso_air_allocation(r->source) &&
            (r->lum!=6 || (actor==oso_running_pickup && r->key.hero==oso_pickup_owner)) &&
            (n==r->root+r->lum ||
            (r->lum==163 && n==r->root+196)) && n[1].eType==E_ti_Real && n[1].uParam.xValue==50)) {
            if (r->lum) r->spent=1;
            *pts=&row->points;
            *limit=&row->limit;
            return;
        }
    }
    /* A lost/ambiguous Lum contact cannot fall through to P1. Legitimate
     * initialization, World setters and HUD reads keep native storage. */
    if (add && oso_air_host() && oso_std((HIE_tdstSuperObject *)actor) &&
        oso_std((HIE_tdstSuperObject *)actor)->otObjectFamilyType==9) {
        oso_air_sink=0;
        *pts=&oso_air_sink;
    }
}

void oso_air_done(void *actor,void *site,float *pts,float before,float delta)
{
    OsoAirRun *r=oso_air_run;
    AI_tdstNodeInterpret *n=site;
    MS_tdxHandleToStandardGame st;
    if (pts==&AI_AIR_xPoints && n->eType==E_ti_Procedure && oso_air_host() &&
        (st=oso_std((HIE_tdstSuperObject *)actor))) {
        if (st->otObjectPersonalType==4 && st->otObjectFamilyType==4 && st->otObjectModelType==4 &&
            g_ucNRule==1 && !g_ucIsInMacro && g_p_stIntelligence && AI_M_GetRules(g_p_stIntelligence)) {
            AI_tdstNodeInterpret *root=AI_M_GetNodeInterpret(AI_M_GetRuleN(g_p_stIntelligence,0));
            if (n==root+9 && n->uParam.lValue==378) {
                oso_air_initial.points=*pts;
                oso_air_ready=1;
            } else if (n==root+11 && n->uParam.lValue==379 && oso_air_ready==1) {
                oso_air_initial.limit=AI_AIR_xPointsMax;
                memset(oso_air_rows,0,sizeof oso_air_rows);
                oso_air_ready=3;
            }
        } else if (st->otObjectPersonalType==2 && st->otObjectFamilyType==2 &&
                   (n->uParam.lValue==378 || n->uParam.lValue==379)) {
            OsoAir *row=oso_air_bind(oso_air_key(1));
            if (row) { row->points=*pts; row->limit=AI_AIR_xPointsMax; }
        }
        return;
    }
    if (r && actor==r->source && oso_air_current(r) && pts==&oso_air_rows[r->key.seat-1].points) {
        int drain=n->eType==E_ti_Function && n->uParam.lValue==106;
        if (r->key.seat==1) AI_AIR_xPoints=*pts;
        if (drain && !r->lum && n==r->air+9) r->debited=1;
        oso_air_trace(drain ? "F106" : r->lum ? "P382_LUM" : "P382_SURFACE",
            r->key,r->source,r->lum ? (unsigned)(n-r->root) : drain ? 127 : 197,before,delta,*pts);
    }
}

/* Ultra resolves the recipient before the native impact/priority tests.
 * Check the resolved object and private CollSet, not just the script ref.
 * Only post-setter observations can confirm either field was delivered. */
int oso_air_collider(void *source,void *target,void *set,void *next,int op,int wrote)
{
    OsoAirRun *r=oso_air_run;
    int real=op==234;
    float value;
    if (!r || source!=oso_air_icon || r->rule!=1 || (op!=232 && !real)) return 1;
    if (!oso_air_current(r) || !r->debited || (!real && !r->real) ||
        next!=r->air+(real ? 21 : 26) || r->key.hero!=target || r->key.object->h_CollSet!=set ||
        !(oso_air_rows[r->key.seat-1].points<0.1f)) return 0;
    if (wrote) {
        value=real ? fn_xCollSetGetColliderReal(set,0) : (float)fn_ucCollSetGetColliderType(set);
        if (real) r->real=value==3;
        oso_air_trace(real ? "P234" : "P232",r->key,source,real ? 135 : 141,
                      (float)fn_ucCollSetGetColliderPriority(set),0,value);
    }
    return 1;
}

/* A delivered collider is not evidence of HP loss. Observe the actual
 * accepted I15r1 self subtraction after GetColliderType -> d68. */
void oso_air_sub(void *actor,void *target,void *next,unsigned amount,unsigned prior)
{
    AI_tdstIntelligence *ai=g_p_stIntelligence;
    AI_tdstComport *table;
    unsigned i;
    extern void oso_mine_loss_sub(void *,void *,void *,unsigned,unsigned);
    oso_mine_loss_sub(actor,target,next,amount,prior);
    if (actor!=target || !prior || g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule ||
        !(table=oso_mushroom_table(ai,15)) || ai->p_stCurrentComport!=table+14 ||
        !AI_M_GetRules(ai) || next!=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0))+80 ||
        !oso_air_host()) return;
    for (i=0;i<4;i++) {
        OsoAirKey k=oso_air_rows[i].key;
        AI_tdstMind *m;
        AI_tdstDsgVar *v;
        unsigned char *mem;
        if (actor!=k.hero || oso_owner_id(i)!=k.owner || oso_actor_generation(i+1)!=k.lease ||
            oso_player_actor(i+1)!=actor || !(mem=oso_air_memory(k.object,0)) ||
            !(m=oso_mushroom_mind(k.object)) || m->p_stIntelligence!=ai) continue;
        v=*m->p_stDsgMem->p_p_stDsgVar;
        if (oso_air_field(v,68,324,5) && !memcmp(mem+324,"\x37\0\0\0",4)) {
            oso_air_rows[i].zero55=!oso_std(k.hero)->ucHitPoints;
            oso_air_trace("P5_TYPE55",k,k.hero,75,(float)prior,-(float)amount,
                          (float)oso_std(k.hero)->ucHitPoints);
        }
    }
}

/* Passive only. Life has already accepted the first death for this seat.
 * P81 verifies the current intelligence, rule and macro call, including
 * the independent I22 rumble insertion. Never infer death from a hit. */
void oso_air_mark(unsigned i,void *actor,int placement)
{
    OsoAirKey k;
    AI_tdstIntelligence *ai=g_p_stIntelligence;
    AI_tdstComport *table;
    if (i>=4 || !oso_air_rows[i].zero55) return;
    oso_air_rows[i].zero55=0;
    k=oso_air_rows[i].key;
    if (actor!=k.hero || oso_player_actor(i+1)!=actor || oso_owner_id(i)!=k.owner ||
        oso_actor_generation(i+1)!=k.lease || !oso_air_host() ||
        HIE_fn_hGetSuperObjectObject(k.hero)!=k.object || !oso_std(k.hero) ||
        oso_std(k.hero)->ucHitPoints || !oso_death_source(k.hero,placement) ||
        !(table=oso_mushroom_table(ai,45)) ||
        ai->p_stCurrentComport!=table+(placement ? 44 : 21)) return;
    oso_air_trace(placement ? "P92_M58" : "P79_M7",k,k.hero,
                  (unsigned)(g_p_stTreeMacro-AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0))),0,0,0);
}
#else
void oso_air_reset(void) {}
void oso_air_storage(void *a,void *n,float **p,float **m) {}
void oso_air_done(void *a,void *n,float *p,float b,float d) {}
int oso_air_collider(void *a,void *t,void *c,void *n,int op,int wrote) { return 1; }
#endif
#endif
