#ifndef OSO_COLLAPSE_H
#define OSO_COLLAPSE_H

/* PC timed platforms. A scope lasts for ONE invocation of the native rule,
 * never for the life of a timer. See python -B -m world.collapse_profiles. */
#ifdef RAYMAN2_REGRESS
enum { OC_BRIDGE, OC_WALL, OC_PLANK, OC_NET };
typedef struct {
    const char *level;
    unsigned char family,model,kind,ids[33];
} OsoCollapsePlatform;

static const OsoCollapsePlatform oso_collapse_platforms[]={
    {"Chase_10",30,41,OC_BRIDGE,{103}},
    {"Nave_10",17,22,OC_WALL,{27,68,84,85}},
    {"Cask_30",27,36,OC_WALL,{54}},
    {"Nave_10",16,20,OC_PLANK,{24,28,30,31,33,34,35,38,39,40,42,45,52,53,54,57,58,59,60,61,66,67,73,74,80,86,91,92,95,137,166,167}},
    {"Nave_15",16,22,OC_PLANK,{31,33,37,38,92,93,94}},
    {"Nave_20",15,22,OC_PLANK,{23,26,28,35,48,58,60,70,71,72,73,121,124,125,126,127,130,140,141,142}},
    {"Nave_10",20,26,OC_NET,{47,48,49,50,56,89}},
    {"Nave_15",18,24,OC_NET,{40,41,82,105}},
    {"Nave_20",20,27,OC_NET,{61,62,74,76,78,114,156}},
    {"Cask_10",23,32,OC_PLANK,{48}},
    {"Cask_30",26,35,OC_PLANK,{51,52}},
    {"Ski_60",16,21,OC_PLANK,{23,24,25}},
};

/* These d3=0 actors are entered by a projectile or another plank.
 * The native script alone decides when. Only pin rider commands in I7/I5. */
static const OsoCollapsePlatform oso_impact_platforms[]={
    {"Chase_10",17,25,OC_PLANK,{26,29,39,40,41,42,43,44,45,46,47,48,104,106,107,108}},
    {"Nave_10",16,20,OC_PLANK,{21,22,23,25,32,36,37,41,46,51,55,63,64,65,69,70,71,72,76,77,79,81,82,83,87,88,90,93,94,107}},
    {"Nave_15",16,22,OC_PLANK,{23,24,26,27,28,29,30,32,34,35,36,39,42,43,44,45,46,47,49,50,51,52,53,54,55,56,75,89,90,91}},
    {"Nave_20",15,22,OC_PLANK,{24,25,27,29,30,31,32,36,40,42,43,44,47,52,53,54,55,56,64,65,66,67,68,69,75,77,122,123,128,129,131,132}},
    {"Nave_20",15,22,OC_PLANK,{133,134,135,136,137,138,139,143}},
};

/* Pairs are command (or support Ultra), subject. The whole relocated
 * rule must also match. Nothing on the list targets the generated effect,
 * the neighboring planks, the item itself, a sound, or a behavior literal. */
typedef struct { unsigned char command,subject; } OsoCollapseSite;
typedef struct {
    unsigned char kind,intel,rule,rules,length,wait;
    uint32_t signature;
    OsoCollapseSite sites[25];
    /* RumbleSites.h changes only the tail, after all subjects and waits. */
    unsigned char rumbleLength;
    uint32_t rumbleSignature;
} OsoCollapseRule;
static const OsoCollapseRule oso_collapse_rules[]={
    {OC_BRIDGE,6,1,1,14,0,0x6735c7ca,{{1,2}}},
    {OC_BRIDGE,3,1,1,82,0,0x6f276905,{{6,7},{11,12},{14,16},{19,21},{24,26},{29,31},{34,35},{37,38}}},
    {OC_WALL,2,1,1,18,13,0x48a07319,{{1,2}}},
    {OC_WALL,4,1,2,42,0,0x835c7ce1,{{7,8},{12,13},{15,17},{20,22},{25,27},{30,32},{35,36},{38,39}}},
    {OC_PLANK,2,1,1,9,0,0xef17134c,{{1,2}},16,0x56c5e14e},
    {OC_PLANK,7,1,1,15,0,0x6e405f7c,{{5,7}},16,0x3763758e},
    {OC_PLANK,5,4,5,182,0,0x5f1523e4,{
        {1,2},{8,9},{12,15},{38,39},{43,45},{48,50},{56,58},{61,62},{64,65},{67,68},
        {75,78},{86,89},{97,100},{108,111},{120,121},{123,125},{128,130},{133,135},
        {138,140},{143,145},{148,150},{153,155},{158,159},{161,162}}},
    {OC_NET,2,1,1,19,0,0xab091382,{{1,2}},24,0x13ebb2cf},
    {OC_NET,4,1,2,89,23,0x456dcf88,{{33,34},{38,39},{41,43},{48,50},{53,55},{58,60},{63,64},{66,67}},90,0xfe090feb},
};

typedef struct OsoCollapseRun {
    const OsoCollapseRule *rule;
    AI_tdstNodeInterpret *root;
    AI_tdstIntelligence *ai;
    AI_tdstComport *comport;
    HIE_tdstSuperObject *actor,*world,*main,*hero;
    tdstEngineObject *recipient;
    DNM_tdstDynamics *dyn;
    char *vars;
    unsigned seat;
    unsigned long owner,frame;
    uint64_t lease;
    int released,lost;
} OsoCollapseRun;
OsoCollapseRun *oso_collapse_running;

/* Word-wise FNV over depth, type and normalized operand. Ignore the
 * interpreter's skip cache, NOT the wait, conditional, DSG or constants. */
static int oso_collapse_shape(OsoCollapseRun *p,AI_tdstComport *table,unsigned count)
{
    AI_tdstNodeInterpret *n=p->root;
    tdstEngineObject *ray=HIE_fn_hGetSuperObjectObject(p->main);
    AI_tdstMind *m=oso_mushroom_mind(ray);
    AI_tdstComport *it,*rt;
    const OsoCollapseSite *site=p->rule->sites;
    uint32_t h=2166136261u;
    unsigned i,j,limit=p->rule->rumbleLength ? p->rule->rumbleLength : p->rule->length;
    if (!m || !(it=oso_mushroom_table(m->p_stIntelligence,10)) ||
        !(rt=oso_mushroom_table(m->p_stReflex,14))) return 0;
    for (i=0;i<limit;++i) {
        unsigned type=n[i].eType;
        uint32_t v=n[i].uParam.ulValue;
        if ((type==8)!=(!n[i].ucDepth)) return 0;
        if ((type==0 && v==12) || (type==23 && n[i].uParam.p_stEngObjValue==ray)) {
            if (site->subject!=i) return 0;
            ++site;
        }
        if (type==23) {
            v=n[i].uParam.p_stEngObjValue==ray;
            if (!v && !(p->rule->kind==OC_BRIDGE && i==45 && n[i].uParam.p_stEngObjValue))
                return 0;
        } else if (type==28) {
            if (!i || n[i].uParam.pComport==NULL) return 0;
            if (site!=p->rule->sites && site[-1].subject==i-1) {
                if (n[i].uParam.pComport==it+9) v=10;
                else if (n[i].uParam.pComport==rt+13) v=14;
                else return 0;
            } else if (n[i-1].eType==28 && p->rule->rumbleLength) {
                AI_tdstMind *self=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(p->actor));
                AI_tdstComport *refl=self ? oso_mushroom_table(self->p_stReflex,2) : NULL;
                if (!refl || (n[i].uParam.pComport!=refl && n[i].uParam.pComport!=refl+1)) return 0;
                v=n[i].uParam.pComport==refl ? 101 : 102;
            } else {
                for (j=0;j<count && n[i].uParam.pComport!=table+j;++j) {}
                if (j==count) return 0;
                v=j+1;
            }
        } else if (type==30 || type==32) v=0; /* relocated sound and particle */
        h=(h^n[i].ucDepth)*16777619u;
        h=(h^type)*16777619u;
        h=(h^v)*16777619u;
        if (type==8) return !site->subject &&
            ((i+1==p->rule->length && h==p->rule->signature) ||
             (i+1==p->rule->rumbleLength && h==p->rule->rumbleSignature));
    }
    return 0;
}

static int oso_collapse_match(OsoCollapseRun *p,AI_tdstNodeInterpret *cursor,int resume)
{
    static const char *const labels[]={"MIC_PasserelleM","STN_varappe","STN_planches","STN_filetGI"};
    static const unsigned counts[]={6,6,9,4};
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    AI_tdstComport *table;
    int impact=0;
    const OsoCollapsePlatform *platform=NULL;
    const char *dir;
    char label[16];
    unsigned i,j,k;
    if ((g_ucNRule!=1 && g_ucNRule!=4) || !p->actor || !p->ai || g_ucIsInMacro ||
        ucIsInSchedule || g_p_stIntelligence!=p->ai || !(st=oso_std(p->actor)) ||
        fn_ucStandardGameGetPlatFormType(st)!=1 || st->h_SuperObject!=p->actor ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        !gp_stDynamicWorld || p->actor->hFatherDyn!=gp_stDynamicWorld || oso_seat() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    for (i=0;i<sizeof oso_collapse_platforms/sizeof *oso_collapse_platforms;++i) {
        const OsoCollapsePlatform *a=oso_collapse_platforms+i;
        if (a->family!=st->otObjectFamilyType || a->model!=st->otObjectModelType ||
            _stricmp(a->level,g_stEngineStructure.szLevelName)) continue;
        for (j=0;a->ids[j];++j)
            if (a->ids[j]-1==st->otObjectPersonalType) { platform=a; break; }
        break;
    }
    if (!platform) {
        for (i=0;i<sizeof oso_impact_platforms/sizeof *oso_impact_platforms && !platform;++i) {
            const OsoCollapsePlatform *a=oso_impact_platforms+i;
            if (a->family!=st->otObjectFamilyType || a->model!=st->otObjectModelType ||
                _stricmp(a->level,g_stEngineStructure.szLevelName)) continue;
            for (j=0;a->ids[j];++j)
                if (a->ids[j]-1==st->otObjectPersonalType) { platform=a; impact=1; break; }
        }
    }
    if (!platform || !(dir=getenv("OSO_DIR")) || !*dir ||
        !(p->main=g_stEngineStructure.g_hMainActor) || !(m=oso_mushroom_mind(
            HIE_fn_hGetSuperObjectObject(p->actor))) || m->p_stIntelligence!=p->ai ||
        !p->ai->p_p_stScriptAI || !*p->ai->p_p_stScriptAI) return 0;
    k=platform->kind;
    if ((*p->ai->p_p_stScriptAI)->ulNbComport!=counts[k] ||
        !(table=oso_mushroom_table(p->ai,counts[k]))) return 0;
    for (i=0;i<sizeof oso_collapse_rules/sizeof *oso_collapse_rules;++i) {
        const OsoCollapseRule *r=oso_collapse_rules+i;
        if (r->kind!=k || r->rule!=g_ucNRule || table+(r->intel-1)!=p->ai->p_stCurrentComport)
            continue;
        p->comport=table+(r->intel-1);
        if (p->comport->ucNbRules!=r->rules || !p->comport->p_stRules ||
            !(p->root=p->comport->p_stRules[r->rule-1].p_stNodeInterpret) ||
            (resume ? (!r->wait || cursor!=p->root+r->wait) : cursor!=p->root)) return 0;
        p->rule=r;
        break;
    }
    if (!p->rule || (impact && p->rule->intel!=7 && p->rule->intel!=5)) return 0;
    if (k==OC_PLANK && (!(mem=m->p_stDsgMem) || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=9 || vars->ulSize!=30 ||
        !vars->p_stDsgVarInfo || vars->p_stDsgVarInfo[3].ulOffsetInDsgMem!=28 ||
        vars->p_stDsgVarInfo[3].eDsgVarTypeId!=0 ||
        !mem->p_cDsgMemBuffer || mem->p_cDsgMemBuffer[28]!=(impact ? 0 : 1))) return 0;
    oso_type_label(label,platform->model,1);
    p->world=gp_stDynamicWorld;
    p->frame=GAM_g_ulEngineTrameNumber;
    return !strcmp(label,labels[k]) && oso_collapse_shape(p,table,counts[k]);
}

/* Support must be real through HierFreeFather. After that command, only
 * identity and private state may authorize the rest of the same branch. */
static int oso_collapse_rider(OsoCollapseRun *p,unsigned seat,unsigned live,int bind)
{
    HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
    tdstEngineObject *obj;
    DNM_tdstDynamics *dyn;
    AI_tdstMind *m;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *schema;
    unsigned i;
    if (!hero || (!p->released && oso_live_support(seat)!=p->actor) ||
        !(dyn=oso_life_dyn(hero)) || !(obj=HIE_fn_hGetSuperObjectObject(hero)) ||
        !(m=oso_mushroom_mind(obj)) || !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || !(schema=*mem->p_p_stDsgVar) ||
        schema->ucNbDsgVar!=115 || schema->ulSize!=523 ||
        mem->p_cDsgMemBuffer==mem->p_cDsgMemBufferInit ||
        (seat!=1 && !oso_mushroom_private(obj,HIE_fn_hGetSuperObjectObject(p->main)))) return 0;
    for (i=1;i<=4;++i) if (i!=seat) {
        HIE_tdstSuperObject *peer=i==1 ? p->main : oso_player_actor(i);
        AI_tdstMind *other;
        if (!peer || !oso_std(peer)) continue;
        other=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(peer));
        if (dyn==oso_life_dyn(peer) || (other && (m->p_stIntelligence==other->p_stIntelligence ||
            m->p_stReflex==other->p_stReflex || (other->p_stDsgMem &&
            (mem->p_cDsgMemBuffer==other->p_stDsgMem->p_cDsgMemBuffer ||
             mem->p_cDsgMemBuffer==other->p_stDsgMem->p_cDsgMemBufferInit))))) return 0;
    }
    if (bind) {
        p->seat=seat;
        p->hero=hero;
        p->recipient=obj;
        p->dyn=dyn;
        p->vars=mem->p_cDsgMemBuffer;
        p->owner=oso_owner_id(seat-1);
        p->lease=oso_actor_generation(seat);
    }
    return p->hero==hero && p->recipient==obj && p->dyn==dyn &&
        p->vars==mem->p_cDsgMemBuffer && p->owner==oso_owner_id(seat-1) &&
        p->lease==oso_actor_generation(seat);
}

static int oso_collapse_owned(OsoCollapseRun *p,int first)
{
    unsigned live,seat;
    if (p->lost) return 0;
    if (!oso_seat() && gp_stDynamicWorld==p->world && p->actor->hFatherDyn==p->world &&
        g_stEngineStructure.g_hMainActor==p->main && p->frame==GAM_g_ulEngineTrameNumber &&
        p->ai->p_stCurrentComport==p->comport && g_stEngineStructure.eEngineMode==E_EM_ModePlaying) {
        live=oso_campaign_live(1)&~oso_fresh_clones();
        if (p->seat) {
            if (oso_collapse_rider(p,p->seat,live,0)) return 1;
        } else if (first) {
            for (seat=1;seat<=4;++seat)
                if (oso_collapse_rider(p,seat,live,1)) return 1;
        }
    }
    p->lost=1;
    return 0;
}

/* NULL delegates to the original dispatch table. Never change a node or
 * replace a Wait. Veto a stale native hierarchy hit, never manufacture one. */
AI_tdstNodeInterpret *oso_collapse_node(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *node,
                                       AI_tdstGetSetParam *value)
{
    OsoCollapseRun *p=oso_collapse_running;
    const OsoCollapseSite *s;
    int plank;
    if (!p || actor!=p->actor || g_p_stIntelligence!=p->ai || g_ucNRule!=p->rule->rule ||
        g_ucIsInMacro || ucIsInSchedule) return NULL;
    plank=p->rule->kind==OC_PLANK && p->rule->rule==4;
    /* Guard d5::SetCustomBit as well as both reads of the rider's d59. */
    if (plank && node==p->root+17 && !oso_collapse_owned(p,0)) goto skip;
    for (s=p->rule->sites;s->subject;++s) {
        if (node==p->root+s->command) {
            int first=s==p->rule->sites;
            if (oso_collapse_owned(p,first)) return NULL;
            if (first && !(p->rule->kind==OC_PLANK && p->rule->intel==7)) {
                AI_tdstNodeInterpret *next=fn_p_stEvalOperator(actor,node,value);
                M_Full_GetSetParam_Integer(value,0);
                return next;
            }
            if (plank && s->command==8) {
                /* The native valid-reference predicate must see no item. */
                M_GetSetParam_p_stEngineObjValue(value)=NULL;
                M_GetSetParam_Type(value)=E_vt_Perso;
                return node+3;
            }
            goto skip;
        }
        if (node==p->root+s->subject && p->seat && !p->lost) {
            if (node[1].eType==4 && node[1].uParam.ulValue==302) p->released=1;
            M_GetSetParam_p_stEngineObjValue(value)=p->recipient;
            M_GetSetParam_Type(value)=E_vt_Perso;
            return node+1;
        }
    }
    return NULL;
skip:
    /* Lost pin, or a chain-started I7 with nobody aboard: skip this
     * recipient command only, preserving timer, Else and self commands. */
    M_Full_GetSetParam_ActionReturn(value,C_ACTION_ENGINE_CONTINUE);
    return fn_p_stSkipThisArgument(node);
}

extern AI_tdstNodeInterpret *oso_air_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
    AI_tdstNodeInterpret *,AI_tdstGetSetParam *);

AI_tdstNodeInterpret *oso_collapse_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
    AI_tdstNodeInterpret *cursor,AI_tdstGetSetParam *value,int resume)
{
    OsoCollapseRun run={0},*outer=oso_collapse_running;
    AI_tdstNodeInterpret *next;
    run.actor=actor;
    run.ai=ai;
    oso_collapse_running=oso_collapse_match(&run,cursor,resume) ? &run : NULL;
    next=oso_air_rule(actor,ai,cursor,value);
    oso_collapse_running=outer;
    return next;
}
#endif
#endif
