#ifndef OSO_VENT_H
#define OSO_VENT_H
#ifdef RAYMAN2_REGRESS
/* GameEng.c. PC Learn_60 and Helic_10/20. The fixed actors retain their own AI,
 * Wait, activation, sound and P1 path. See world.vent_profiles. */
extern int oso_vent_clone(unsigned,HIE_tdstSuperObject *);
extern unsigned long oso_vent_sample(unsigned);
extern int oso_g20_supported(void *);

static const struct { unsigned uid,percent; float speed,height; const char *name; } oso_vents[]={
    {24,43,1.5f,29,"OLP_Vent_1"}, {26,40,1,48,"OLP_Vent_2"},
    {27,40,1,30,"OLP_Vent_3"}, {33,42,1,32,"OLP_Vent_4"},
    {38,45,1,42,"OLP_Vent_5"}, {39,40,1,44,"OLP_Vent_6"},
    {40,42,1,20,"OLP_Vent_7"}, {41,48,1,45,"OLP_Vent_8"}
};

/* Mode 2: horizontal streams, no OLP controller or helicopter d14.
 * The native I1 cut is a percentage of the local Y dimension. */
typedef struct {
    const char *level,*name;
    long uid,family,model;
    unsigned percent;
    float width,depth,height,config[5];
} OsoCrosswind;
static const OsoCrosswind oso_crosswinds[]={
    {"Helic_10","JEZ_GenWind_Mod_01",23,16,21,99,380,65,45,{5,1,0,0,50}},
    {"Helic_10","JEZ_GenWind_Mod_03",33,16,21,80,201.20349f,36.201835f,100,{9,1,0,0,50}},
    {"Helic_10","JEZ_GenWind_transition",38,16,21,99,111,90,50,{7,1,0,0,50}},
    {"Helic_20","JEZ_GenWind_Mod_01",17,14,16,99,51.69918f,1230.0296f,452.79417f,{18,0,-1,0,90}}
};

typedef struct {
    HIE_tdstSuperObject *so;
    tdstEngineObject *obj;
    DNM_tdstDynamics *dyn;
    char *vars;
    unsigned long owner,connection;
    uint64_t lease;
} OsoVentHero;

typedef struct {
    HIE_tdstSuperObject *controller,*fan,*world,*main;
    AI_tdstMind *mind,*gate;
    AI_tdstNodeInterpret *enter,*leave,*apply,*test;
    char *vars,*links;
    const OsoCrosswind *cross;
    long submap;
    unsigned index;
} OsoVentSource;

typedef struct {
    MTH3D_tdstVector speed;
    float priority,factor;
    int ground,stream;
} OsoVentFlow;

typedef struct {
    OsoVentSource source;
    OsoVentHero hero;
    OsoVentFlow flow,prior;
    unsigned long frame,turn,receipt;
    unsigned stage,adds;
    char flag,before;
} OsoVentGrant;

static OsoVentGrant oso_vent_grants[4];
/* The five-tick controller may still be open when its guest drops. */
static HIE_tdstSuperObject *oso_vent_open[8];

/* Passive Learn_60 host journal. Use the same tick as MOVE1 plus the
 * engine frame (grant expiry clock). Never resolve a saved actor to log
 * revocation: the saved grant can outlive the clone or the world. */
extern unsigned long oso_vent_tick(void);
static FILE *oso_vent_log;
static unsigned long oso_vent_serial;
static unsigned oso_vent_masks[4];
int oso_vent_tracing;

static void oso_vent_begin(void)
{
    static int checked;
    const char *path;
    if (!checked) {
        checked=1;
        if (!oso_seat() && (path=getenv("OSO_VENT_LOG")) && *path)
            oso_vent_log=fopen(path,"ab");
    }
    oso_vent_tracing=oso_vent_log && !oso_seat() &&
        !_stricmp(g_stEngineStructure.szLevelName,"Learn_60");
    if (oso_vent_tracing) memset(oso_vent_masks,0,sizeof oso_vent_masks);
}

/* Bits 0..7 are fans in link order, bit 8 is the controller. */
void oso_vent_seen(HIE_tdstSuperObject *so,unsigned where)
{
    MS_tdxHandleToStandardGame st;
    unsigned i;
    if (!oso_vent_tracing || !(st=oso_std(so))) return;
    if (st->otObjectPersonalType==24 && st->otObjectModelType==20) i=8;
    else {
        if (st->otObjectModelType!=19) return;
        for (i=0;i<8;i++) if (st->otObjectPersonalType==(long)oso_vents[i].uid-1) break;
        if (i==8) return;
    }
    oso_vent_masks[where]|=1u<<i;
}

static void oso_vent_end(void)
{
    if (!oso_vent_tracing) return;
    fprintf(oso_vent_log,"V2 %lu %lu schedule %u %u %u %u\n",oso_vent_tick(),
        GAM_g_ulEngineTrameNumber,oso_vent_masks[0],oso_vent_masks[1],
        oso_vent_masks[2],oso_vent_masks[3]);
    if (!(oso_vent_tick()&31)) fflush(oso_vent_log);
    oso_vent_tracing=0;
}

static void oso_vent_event(const char *event,unsigned uid,unsigned seat,const OsoVentGrant *g)
{
    if (!oso_vent_tracing) return;
    fprintf(oso_vent_log,"V2 %lu %lu %s %u %u %lu %llu %lu %lu %u %.9g %.9g\n",
        oso_vent_tick(),GAM_g_ulEngineTrameNumber,event,uid,seat,g ? g->receipt : 0ul,
        g ? (unsigned long long)g->hero.lease : 0ull,g ? g->hero.owner : 0ul,
        g ? g->hero.connection : 0ul,g ? g->stage : 0u,
        g ? g->flow.speed.xZ : 0.f,g ? g->flow.factor : 0.f);
}

/* Log the live byte after intelligence, including turns with no grant.
 * d46 latches Jump release; pressed again in I5 can set d9=13. */
static void oso_vent_thought(HIE_tdstSuperObject *so)
{
    unsigned seat;
    for (seat=2;seat<=4;seat++) if (so && so==oso_player_actor(seat)) {
        AI_tdstMind *m;
        char *d;
        if (so->ulTypeOfLinkedObject!=HIE_C_ulActor || !oso_vent_clone(seat,so) ||
            !(m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so))) ||
            !oso_bast_fields(m,523,115) || !(d=m->p_stDsgMem->p_cDsgMemBuffer)) return;
        fprintf(oso_vent_log,"V2 %lu %lu hero %u %llu %lu %u %u %u %u %u\n",
            oso_vent_tick(),GAM_g_ulEngineTrameNumber,seat,(unsigned long long)oso_actor_generation(seat),
            (unsigned long)oso_owner_id(seat-1),oso_actor_keys(seat),(unsigned char)d[519],
            !!d[509],!!d[515],!!d[521]);
        return;
    }
}

/* Only the actual priority-one MEC call on this dispatch's DNM can
 * attest consumption. Measure before speed limiting and collisions. */
void oso_vent_added(DNM_tdstDynamics *dyn,float beforeZ)
{
    unsigned seat;
    if (!oso_vent_tracing) return;
    for (seat=2;seat<=4;seat++) {
        OsoVentGrant *g=&oso_vent_grants[seat-1];
        if (g->stage==3 && g->hero.dyn==dyn && g->turn==GAM_g_ulEngineTrameNumber) {
            float z=POS_fn_p_stGetTranslationVector(DNM_M_p_stDynamicsGetCurrentMatrix(dyn))->xZ;
            ++g->adds;
            fprintf(oso_vent_log,"V2 %lu %lu add %u %u %lu %llu %lu %lu %.9g %.9g %.9g\n",
                oso_vent_tick(),GAM_g_ulEngineTrameNumber,oso_vents[g->source.index].uid,seat,
                g->receipt,(unsigned long long)g->hero.lease,g->hero.owner,g->hero.connection,
                DNM_M_pDynamicsGetStreamSpeed(dyn)->xZ,DNM_M_xDynamicsGetStreamFactor(dyn),z-beforeZ);
            return;
        }
    }
}

void oso_vent_reset(void)
{
    if (oso_vent_log) {
        unsigned seat;
        for (seat=2;seat<=4;seat++) {
            OsoVentGrant *g=&oso_vent_grants[seat-1];
            if (g->receipt) {
                oso_vent_tracing=1;
                oso_vent_event("reset",oso_vents[g->source.index].uid,seat,g);
            }
        }
        oso_vent_tracing=0;
        fflush(oso_vent_log);
    }
    memset(oso_vent_grants,0,sizeof oso_vent_grants);
    memset(oso_vent_open,0,sizeof oso_vent_open);
}

static int oso_vent_playing(const OsoCrosswind *cross)
{
    const char *dir;
    return sizeof(void *)==4 && !oso_seat() &&
        !_stricmp(g_stEngineStructure.szLevelName,cross ? cross->level : "Learn_60") &&
        (dir=getenv("OSO_DIR")) && *dir && gp_stDynamicWorld &&
        g_stEngineStructure.g_hMainActor && !g_stEngineStructure.g_hNextMainActor &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying && !g_stEngineStructure.xDemoMode &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
        !oso_scene_active() && !oso_life_wiped() && !oso_reconnecting() && !oso_encounter_waiting();
}

static int oso_vent_hero(unsigned seat,OsoVentHero *p,const OsoCrosswind *cross)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor,*peer;
    MS_tdxHandleToStandardGame st=oso_std(main);
    AI_tdstMind *m;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    if (!st || main->ulTypeOfLinkedObject!=HIE_C_ulActor || st->h_SuperObject!=main || st->otObjectPersonalType ||
        st->otObjectModelType || st->otObjectFamilyType || (st->ucMiscFlags&GAM_C_Always) ||
        !(p->so=oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones())) ||
        !oso_mushroom_live(seat,p->so) || p->so->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        !p->so->hGlobalMatrix || HIE_fn_SO_bIsSuperimposed(p->so) ||
        (oso_std(p->so)->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitNoMechanic)) ||
        !(p->obj=HIE_fn_hGetSuperObjectObject(p->so)) ||
        !(m=oso_mushroom_mind(p->obj)) || !(v=oso_bast_fields(m,523,115)) ||
        v[9].ulOffsetInDsgMem!=519 || v[9].eDsgVarTypeId!=2 || v[9].eSaveType ||
        v[14].ulOffsetInDsgMem!=516 || v[14].eDsgVarTypeId || v[14].eSaveType ||
        !(p->vars=m->p_stDsgMem->p_cDsgMemBuffer) ||
        p->vars==m->p_stDsgMem->p_cDsgMemBufferInit ||
        !(p->dyn=oso_life_dyn(p->so)) || !DNM_M_bDynamicsIsAdvancedSize(p->dyn)) return 0;
    if (cross) {
        unsigned state=(unsigned char)p->vars[519];
        if (seat==1 || ((state<11 || state>18) && state!=25) || oso_g20_supported(p->so)) return 0;
    } else if (p->vars[519]!=15) return 0;
    if (seat==1) return 1;
    if (!oso_vent_clone(seat,p->so) || !m->p_stIntelligence || !m->p_stReflex ||
        m->p_stIntelligence->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        m->p_stReflex->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIReflex ||
        !oso_mushroom_table(m->p_stIntelligence,46) ||
        (*m->p_stIntelligence->p_p_stScriptAI)->ulNbComport!=46 ||
        !oso_mushroom_private(p->obj,HIE_fn_hGetSuperObjectObject(main))) return 0;
    for (i=1;i<=4;i++) if (i!=seat && (peer=i==1 ? main : oso_player_actor(i))) {
        AI_tdstMind *other=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(peer));
        if (!other || !other->p_stDsgMem || p->dyn==oso_life_dyn(peer) ||
            p->so->hGlobalMatrix==peer->hGlobalMatrix ||
            p->vars==other->p_stDsgMem->p_cDsgMemBuffer ||
            p->vars==other->p_stDsgMem->p_cDsgMemBufferInit) return 0;
    }
    p->owner=oso_owner_id(seat-1);
    p->lease=oso_actor_generation(seat);
    return 1;
}

/* Normalize only relocated pointers. Each prefix terminates at the
 * expected EndTree. Skip distances are a mutable interpreter cache;
 * disposable copies start with an empty cache. */
static AI_tdstNodeInterpret *oso_vent_rule_at(AI_tdstComport *table,unsigned count,unsigned phase,
    unsigned rules,unsigned r,unsigned size,uint32_t expected)
{
    AI_tdstComport *c=table+phase-1;
    AI_tdstNodeInterpret *n;
    uint32_t hash=2166136261u;
    unsigned i;
    if (c->p_stSchedule || !c->p_stRules || c->ucNbRules!=rules ||
        !(n=c->p_stRules[r-1].p_stNodeInterpret)) return NULL;
    for (i=0;i<size;i++) {
        uint32_t arg=n[i].uParam.ulValue;
        if ((!n[i].ucDepth || n[i].eType==8)!=(i==size-1)) return NULL;
        if (n[i].eType==23) {
            if (n[i].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor))
                return NULL;
            arg=1;
        } else if (n[i].eType==28) {
            for (arg=1;arg<=count && n[i].uParam.pComport!=table+(arg-1);arg++) {}
            if (arg>count) return NULL;
        } else if (n[i].eType==30) arg=0;
        hash=(hash^n[i].ucDepth)*16777619u;
        hash=(hash^n[i].eType)*16777619u;
        hash=(hash^arg)*16777619u;
    }
    return hash==expected ? n : NULL;
}

static AI_tdstComport *oso_vent_table(HIE_tdstSuperObject *so,AI_tdstMind *m,unsigned count)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    AI_tdstIntelligence *ai;
    if (!st || so->ulTypeOfLinkedObject!=HIE_C_ulActor || so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always))!=GAM_C_Active ||
        (st->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitProtection)) ||
        ((st->ulCustomBits&GAM_C_CustBitNoAIWhenTooFar) && (st->ucMiscFlags&GAM_C_TooFar)) ||
        !m || m->p_stReflex || !(ai=m->p_stIntelligence) || !m->p_stAIModel ||
        m->p_stAIModel->p_stScriptAIReflex ||
        ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        !*ai->p_p_stScriptAI || (*ai->p_p_stScriptAI)->ulNbComport!=count ||
        ai->p_stCurrentSchedule || !ai->p_stActionTable || !ai->p_stActionTable->p_stEntry ||
        ai->p_stActionTable->ucNbEntries!=3 ||
        ai->p_stActionTable->ucNbEntriesUsed) return NULL;
    return oso_mushroom_table(ai,count);
}

static AI_tdstNodeInterpret *oso_vent_controller(OsoVentSource *s)
{
    AI_tdstMind *m;
    AI_tdstComport *c;
    AI_tdstDsgVarInfo *v;
    unsigned i;
    char *a,*b;
    if (!(s->controller=oso_ly_find(25,16,20,"OLP_Vent_Vertical_I3")) ||
        !(m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(s->controller))) ||
        !(c=oso_vent_table(s->controller,m,2)) || m->p_stIntelligence->p_stCurrentComport!=c+1 ||
        !(v=oso_bast_fields(m,105,2)) || v->ulOffsetInDsgMem || v->eDsgVarTypeId!=18 ||
        v->eSaveType || v[1].ulOffsetInDsgMem!=104 || v[1].eDsgVarTypeId!=2 || v[1].eSaveType ||
        !(a=m->p_stDsgMem->p_cDsgMemBufferInit) || !(b=m->p_stDsgMem->p_cDsgMemBuffer) ||
        a==b || memcmp(a,b,40) || memcmp(a,"\x09\0\0\0\x08\0\0\0",8) ||
        !oso_vent_rule_at(c,2,1,1,1,12,0xabd234a0u)) return NULL;
    s->gate=m;
    s->links=b;
    for (i=0;i<8;i++) {
        HIE_tdstSuperObject *fan=oso_ly_find(oso_vents[i].uid,15,19,oso_vents[i].name);
        if (!fan || fan->ulTypeOfLinkedObject!=HIE_C_ulActor || memcmp(a+8+4*i,&fan,4)) return NULL;
        if (s->index==i) s->fan=fan;
    }
    return oso_vent_rule_at(c,2,2,1,1,56,0x1d89ab64u);
}

static int oso_vent_source(OsoVentSource *s,unsigned index,const OsoCrosswind *cross)
{
    static const unsigned char fields[][2]={{98,2},{97,2},{0,7},{4,11},{16,7},{20,9},
        {24,9},{96,2},{28,11},{40,11},{52,11},{64,7},{68,7},{72,7},{76,7},{80,7},
        {84,7},{88,7},{92,7}};
    AI_tdstDsgVarInfo *v;
    AI_tdstComport *c;
    AI_tdstIntelligence *ai;
    unsigned i;
    char *a,*b;
    float config[5]={0,0,0,1,90},box[3],cut;
    s->index=index;
    s->cross=cross;
    s->world=gp_stDynamicWorld;
    s->main=g_stEngineStructure.g_hMainActor;
    s->submap=g_stEngineStructure.lSubMapNumber;
    if (cross) {
        s->fan=oso_ly_find(cross->uid,cross->family,cross->model,cross->name);
        if (!s->fan || s->fan->ulTypeOfLinkedObject!=HIE_C_ulActor) return 0;
    } else if (index>=8 || !(s->test=oso_vent_controller(s)) ||
        !(oso_std(s->controller)->ulCustomBits&GAM_C_CustBitAIUser1)) return 0;
    if (!(s->mind=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(s->fan))) ||
        !(c=oso_vent_table(s->fan,s->mind,8)) || !(v=oso_bast_fields(s->mind,99,19))) return 0;
    ai=s->mind->p_stIntelligence;
    if (ai->p_stCurrentComport!=c+1 && ai->p_stCurrentComport!=c+(cross ? 4 : 5)) return 0;
    for (i=0;i<19;i++)
        if (v[i].ulOffsetInDsgMem!=fields[i][0] || v[i].eDsgVarTypeId!=fields[i][1] ||
            v[i].eSaveType) return 0;
    a=s->mind->p_stDsgMem->p_cDsgMemBufferInit;
    b=s->vars=s->mind->p_stDsgMem->p_cDsgMemBuffer;
    if (!cross) config[0]=oso_vents[index].speed;
    if (!a || !b || a==b || memcmp(a,b,28) || memcmp(a,cross ? cross->config : config,20) ||
        memcmp(a+20,&s->main,4) || memcmp(a+24,&s->main,4) ||
        a[98]!=(cross ? 2 : 3) || a[97]!=(cross ? cross->percent : oso_vents[index].percent) ||
        memcmp(a+97,b+97,2)) return 0;
    /* I1's real F177 measurements and local cutoff, not just a
     * matching actor name or a box estimated from world coordinates. */
    memcpy(box,b+52,12);
    memcpy(&cut,b+68,4);
    if (!(fabsf(box[0]-(cross ? cross->width : 15))<.001f &&
          fabsf(box[1]-(cross ? cross->depth : 15))<.001f &&
          fabsf(box[2]-(cross ? cross->height : oso_vents[index].height))<.001f &&
          fabsf(cut-box[cross ? 1 : 2]*(a[97]/100.f))<.001f)) return 0;
    if (!oso_vent_rule_at(c,8,1,2,1,74,0x4dd6e5b0u) ||
        !oso_vent_rule_at(c,8,1,2,2,3,0x6a8ddc53u) ||
        !(s->enter=oso_vent_rule_at(c,8,2,1,1,47,0x3bd42546u))) return 0;
    if (cross) {
        float tail;
        memcpy(&tail,b+76,4);
        s->apply=oso_vent_rule_at(c,8,5,1,1,166,0x19333637u);
        return s->apply && fabsf(tail-(box[1]-cut))<.001f && tail>0;
    }
    return (s->leave=oso_vent_rule_at(c,8,6,2,1,20,0xbc6583bbu)) &&
        (s->apply=oso_vent_rule_at(c,8,6,2,2,123,0x0908943eu));
}

static void oso_vent_read(DNM_tdstDynamics *d,OsoVentFlow *f)
{
    f->speed=*DNM_M_pDynamicsGetStreamSpeed(d);
    f->priority=DNM_M_xDynamicsGetStreamPriority(d);
    f->factor=DNM_M_xDynamicsGetStreamFactor(d);
    f->ground=DNM_M_bDynamicsIsOnGround(d);
    f->stream=DNM_M_bDynamicsIsStream(d);
}

static void oso_vent_write(DNM_tdstDynamics *d,const OsoVentFlow *f)
{
    DNM_M_vDynamicsSetStreamFactor(d,f->factor);
    DNM_M_vDynamicsSetStreamSpeed(d,&f->speed);
    DNM_M_vDynamicsSetStreamPriority(d,f->priority);
    DNM_M_vDynamicsSetOnGround(d,f->ground);
    DNM_M_vDynamicsSetStream(d,f->stream);
}

/* Execute the non-suspending guest arm in the real generator dispatch.
 * The native C10 must itself succeed: C75 alone cannot confer contact.
 * d5/d6 are SuperObjects; the I5/I6 literals are EngineObjects.
 * I2's d8 assignment and force scratch go to a private 99-byte buffer.
 * Do not change the fan's comport/action table or leave force on a body
 * between turns (including if the fan is deactivated before its next AI). */
static const char *oso_vent_project(OsoVentGrant *g)
{
    OsoVentSource *s=&g->source;
    OsoVentHero *p=&g->hero;
    AI_tdstDsgMem *mem=s->mind->p_stDsgMem;
    AI_tdstNodeInterpret tree[166];
    AI_tdstGetSetParam result={0};
    union { double align; char data[99]; } scratch;
    char *original=mem->p_cDsgMemBuffer;
    unsigned char rule=g_ucNRule,done=bSomethingDone,proc=AI_g_ucProcedureActionReturn;
    unsigned char policy=g_ucUseDefaultActionReturn,action=g_ucNewActionReturn;
    unsigned i,count=s->cross ? 166 : 123;
    const char *reject="c10";
    if (g_hCurrentSuperObjPerso || AI_g_iNumLoop) return "busy";
    if (!MTH3D_M_bIsNullVector(DNM_M_pDynamicsGetStreamSpeed(p->dyn))) return "prior-stream";
    memcpy(scratch.data,original,99);
    memcpy(scratch.data+20,&p->so,4);
    memcpy(scratch.data+24,&p->so,4);
    memcpy(tree,s->apply,count*sizeof *tree);
    if (s->cross) {
        /* Only I5's contact arm. End before the P88/P69 exit, even if
         * contact fails during evaluation. Never change P1's behavior. */
        tree[160]=tree[165];
        count=161;
    }
    for (i=0;i<count;i++) {
        tree[i].uwNodeToSkip=0;
        if (tree[i].eType==23) tree[i].uParam.p_stEngObjValue=p->obj;
    }
    oso_vent_read(p->dyn,&g->prior);
    g->before=p->vars[516];
    mem->p_cDsgMemBuffer=scratch.data;
    g_ucNewActionReturn=C_ACTION_ENGINE_NOTDEFINED;
    g_ucUseDefaultActionReturn=1;
    if (fn_p_stEvalTree(s->fan,s->enter+2,&result)!=s->enter+6 || !result.uParam.lValue)
        goto restore;
    reject="f51";
    if (fn_p_stEvalTree(s->fan,s->enter+27,&result)==s->enter+31) {
        g_ucNRule=s->cross ? 1 : 2;
        AI_tdstNodeInterpret *end=fn_p_stIntelligenceEvalTreeEngine(s->fan,tree,&result);
        oso_vent_read(p->dyn,&g->flow);
        g->flag=p->vars[516];
        reject=s->cross ? "i5" : "i6";
        if (end!=tree+count-1 || result.uParam.lValue!=C_TREE_FINISHED || g_hCurrentSuperObjPerso)
            goto restore;
        if (s->cross) {
            const float *cfg=s->cross->config;
            if (g->flow.stream && g->flow.priority==1 && g->flow.factor>0 && g->flow.factor<=1 &&
                g->flow.speed.xX==cfg[0]*cfg[1] && g->flow.speed.xY==cfg[0]*cfg[2] &&
                !g->flow.speed.xZ) reject=NULL;
            goto restore;
        }
        /* Signed F7 else arm clears d18, disables stream and sets d14. */
        if (!g->flow.stream && g->flag && !memcmp(scratch.data+92,"\0\0\0\0",4)) reject="f7";
        if (g->flow.stream && !g->flow.ground && !g->flag && g->flow.priority==1 &&
            g->flow.factor>0 && g->flow.factor<=1 && g->flow.speed.xX==0 &&
            g->flow.speed.xY==0 && g->flow.speed.xZ==oso_vents[s->index].speed) reject=NULL;
    }
restore:
    mem->p_cDsgMemBuffer=original;
    g_hCurrentSuperObjPerso=NULL;
    g_ucNRule=rule;
    bSomethingDone=done;
    AI_g_ucProcedureActionReturn=proc;
    g_ucUseDefaultActionReturn=policy;
    g_ucNewActionReturn=action;
    if (!s->cross) p->vars[516]=g->before;
    oso_vent_write(p->dyn,&g->prior);
    return reject;
}

/* I2 is sufficient even if P1 never enters. I5 is also observed when
 * the native generator is already serving P1. Overlapping streams set
 * (not add) speed; the last successful native turn wins for that body. */
static void oso_crosswind_rule(HIE_tdstSuperObject *actor,MS_tdxHandleToStandardGame st,
    AI_tdstIntelligence *ai,AI_tdstNodeInterpret *root)
{
    unsigned i,seat;
    OsoVentSource s={0};
    AI_tdstComport *c;
    const OsoCrosswind *cross;
    if (g_ucNRule!=1 || ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule) return;
    for (i=0;i<sizeof oso_crosswinds/sizeof *oso_crosswinds;i++) {
        cross=oso_crosswinds+i;
        if (st->otObjectPersonalType==cross->uid-1 && st->otObjectModelType==cross->model &&
            st->otObjectFamilyType==cross->family && oso_vent_playing(cross)) break;
    }
    if (i==sizeof oso_crosswinds/sizeof *oso_crosswinds ||
        !oso_vent_source(&s,i,cross) || actor!=s.fan || ai!=s.mind->p_stIntelligence ||
        !(c=oso_mushroom_table(ai,8)) || root!=(ai->p_stCurrentComport==c+1 ? s.enter : s.apply)) return;
    for (seat=2;seat<=4;seat++) {
        OsoVentGrant g={0};
        if (!oso_vent_hero(seat,&g.hero,cross) ||
            !(g.hero.connection=oso_vent_sample(seat)) ||
            !fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,g.hero.so) ||
            g.hero.connection!=oso_direct_connection(seat)) continue;
        g.frame=GAM_g_ulEngineTrameNumber;
        g.source=s;
        if (!oso_vent_project(&g)) oso_vent_grants[seat-1]=g;
    }
}

int oso_vent_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                  AI_tdstNodeInterpret *root,AI_tdstGetSetParam *value)
{
    MS_tdxHandleToStandardGame st;
    OsoVentSource s={0};
    OsoVentHero p={0};
    unsigned seat,index;
    unsigned guests=oso_active_roster()&14u;
    if (oso_vent_tracing && actor) oso_vent_seen(actor,3);
    if ((!guests && !oso_vent_open[0]) || !actor || !root || !ai || !(st=oso_std(actor))) return 0;
    if (guests && (st->otObjectModelType==21 || st->otObjectModelType==16))
        oso_crosswind_rule(actor,st,ai,root);
    if (st->otObjectModelType!=19 && st->otObjectModelType!=20) return 0;
    if (ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule || !oso_vent_playing(NULL)) {
        if (oso_vent_tracing)
            oso_vent_event(ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule ?
                           "rule-context" : "play-state",(unsigned)st->otObjectPersonalType+1,0,NULL);
        return 0;
    }
    if (st->otObjectPersonalType==24) {
        AI_tdstNodeInterpret copy[56];
        if (g_ucNRule!=1 || AI_g_iNumLoop || g_hCurrentSuperObjPerso ||
            root!=oso_vent_controller(&s) || actor!=s.controller ||
            ai!=s.gate->p_stIntelligence) {
            oso_vent_event("gate-site",25,0,NULL);
            return 0;
        }
        memset(oso_vent_open,0,sizeof oso_vent_open);
        if (!guests || oso_vent_hero(1,&p,NULL)) {
            oso_vent_event("gate-native",25,1,NULL);
            return 0;
        }
        for (seat=2;seat<=4;seat++) if (oso_vent_hero(seat,&p,NULL) && oso_direct_connection(seat)) {
            extern AI_tdstNodeInterpret *AI_g_a_p_stLoopInit[50],*AI_g_a_p_stLoopTree[50];
            extern long AI_g_a_lLoopCpt[50];
            AI_tdstNodeInterpret *init=AI_g_a_p_stLoopInit[0],*body=AI_g_a_p_stLoopTree[0];
            long left=AI_g_a_lLoopCpt[0];
            memcpy(copy,root,sizeof copy);
            for (index=0;index<56;index++) copy[index].uwNodeToSkip=0;
            copy[6].uParam.p_stEngObjValue=p.obj;
            fn_p_stIntelligenceEvalTreeEngine(actor,copy,value);
            AI_g_a_p_stLoopInit[0]=init;
            AI_g_a_p_stLoopTree[0]=body;
            AI_g_a_lLoopCpt[0]=left;
            if (st->ulCustomBits&GAM_C_CustBitAIUser1)
                memcpy(oso_vent_open,s.links+8,sizeof oso_vent_open);
            oso_vent_event(oso_vent_open[0] ? "gate-open" : "gate-off",25,seat,NULL);
            return 1;
        }
        oso_vent_event("gate-fallback",25,1,NULL);
        return 0;
    }
    for (index=0;index<8;index++) if (st->otObjectPersonalType==(long)oso_vents[index].uid-1) break;
    if (index==8 || st->otObjectFamilyType!=15 || st->otObjectModelType!=19) return 0;
    if (!guests || !oso_vent_source(&s,index,NULL) || actor!=s.fan || ai!=s.mind->p_stIntelligence) {
        /* Don't leak guest activation into P1 on disconnect or invalidation.
         * Only suppress the linked fan's contact/force turns, never I1. */
        AI_tdstComport *c;
        if (oso_vent_tracing) {
            const char *why=!guests ? "no-guests" : !s.test ? "controller" :
                !(oso_std(s.controller)->ulCustomBits&GAM_C_CustBitAIUser1) ? "closed" :
                !(st->ucMiscFlags&GAM_C_Active) ? "inactive" :
                (st->ucMiscFlags&GAM_C_TooFar) ? "far" : "source";
            oso_vent_event(why,oso_vents[index].uid,0,NULL);
        }
        if (oso_vent_open[index]!=actor || !(c=oso_mushroom_table(ai,8)) ||
            (ai->p_stCurrentComport!=c+1 && ai->p_stCurrentComport!=c+5)) return 0;
        return oso_vent_hero(1,&p,NULL) ? 0 : -1;
    }
    if (root==s.enter && ai->p_stCurrentComport!=oso_mushroom_table(ai,8)+1) return 0;
    if ((root==s.leave || root==s.apply) && ai->p_stCurrentComport!=oso_mushroom_table(ai,8)+5) return 0;
    if (g_ucNRule==1 && (root==s.enter || root==s.leave)) {
        for (seat=2;seat<=4;seat++) {
            OsoVentGrant g={0};
            OsoVentGrant *slot=&oso_vent_grants[seat-1];
            unsigned uid=oso_vents[index].uid;
            const char *reject;
            if (slot->source.fan==actor && slot->frame==GAM_g_ulEngineTrameNumber) {
                oso_vent_event("duplicate",uid,seat,slot);
                continue;
            }
            if (!oso_vent_hero(seat,&g.hero,NULL))
                reject=g.hero.vars && g.hero.vars[519]!=15 ? "d9" : "ineligible";
            else if (!fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(actor,0,1,g.hero.so))
                reject="zdd";
            else if (!(g.hero.connection=oso_direct_connection(seat))) reject="connection";
            else {
                g.frame=GAM_g_ulEngineTrameNumber;
                g.source=s;
                reject=oso_vent_project(&g);
            }
            if (reject) {
                oso_vent_event(reject,uid,seat,&g);
                continue;
            }
            if (oso_vent_tracing) {
                if (slot->hero.so)
                    oso_vent_event("superseded",oso_vents[slot->source.index].uid,seat,slot);
                g.receipt=++oso_vent_serial;
                oso_vent_event("grant",uid,seat,&g);
            }
            *slot=g;
        }
    } else if (g_ucNRule!=2 || root!=s.apply) return 0;
    /* A guest opening the shared gate must not turn a stationary P1
     * inside another box into a passenger. I1 and solo play are stock. */
    return oso_vent_hero(1,&p,NULL) ? 0 : -1;
}

static const char *oso_vent_revoke(unsigned seat,OsoVentGrant *g)
{
    OsoVentHero p={0};
    OsoVentSource s={0};
    if (GAM_g_ulEngineTrameNumber-g->frame>1) return "expired";
    if (!oso_vent_playing(g->source.cross)) return "play-state";
    if (!oso_vent_hero(seat,&p,g->source.cross)) return p.vars && p.vars[519]!=15 ? "lost-d9" : "lost-hero";
    if (p.so!=g->hero.so || p.obj!=g->hero.obj || p.dyn!=g->hero.dyn || p.vars!=g->hero.vars ||
        p.owner!=g->hero.owner || p.lease!=g->hero.lease) return "identity";
    if (g->source.cross && oso_vent_sample(seat)!=g->hero.connection) return "lost-input";
    if (!oso_vent_source(&s,g->source.index,g->source.cross)) return "lost-source";
    if (!(s.controller==g->source.controller && s.fan==g->source.fan &&
        s.world==g->source.world && s.main==g->source.main && s.submap==g->source.submap &&
        s.mind==g->source.mind && s.apply==g->source.apply && s.enter==g->source.enter &&
        s.leave==g->source.leave && s.vars==g->source.vars && s.gate==g->source.gate &&
        s.test==g->source.test && s.links==g->source.links)) return "changed-source";
    if (!fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(s.fan,0,1,p.so)) return "lost-zdd";
    return oso_direct_connection(seat)==g->hero.connection ? NULL : "lost-connection";
}

/* Order within GAM/ia_dnm.c: bracket real Think (d14), then bracket
 * real mechanics after the ID-card change. No second mechanics pass.
 * A skipped turn, loss of contact or a changed socket cancels the grant. */
void oso_vent_stage(HIE_tdstSuperObject *so,unsigned stage)
{
    unsigned seat;
    if (oso_vent_tracing) {
        if (stage==1) oso_vent_seen(so,2);
        if (stage==2) oso_vent_thought(so);
    }
    for (seat=2;seat<=4;seat++) {
        OsoVentGrant *g=&oso_vent_grants[seat-1];
        OsoVentHero *p=&g->hero;
        const char *event="order";
        if (!so || p->so!=so) continue;
        if (stage!=g->stage+1 || (stage!=1 && g->turn!=GAM_g_ulEngineTrameNumber)) goto discard;
        if (stage==1 || stage==3) {
            event=oso_vent_revoke(seat,g);
            if (event) goto discard;
            if (stage==1) {
                g->turn=GAM_g_ulEngineTrameNumber;
                g->before=p->vars[516];
                if (!g->source.cross) p->vars[516]=g->flag;
            } else {
                oso_vent_read(p->dyn,&g->prior);
                event="conflict";
                if (!MTH3D_M_bIsNullVector(&g->prior.speed)) goto discard;
                if (g->source.cross) g->flow.ground=g->prior.ground;
                oso_vent_write(p->dyn,&g->flow);
            }
        } else {
            event="changed-actor";
            if (oso_player_actor(seat)!=so || oso_actor_generation(seat)!=p->lease ||
                oso_owner_id(seat-1)!=p->owner || !oso_vent_clone(seat,so) ||
                HIE_fn_hGetSuperObjectObject(so)!=p->obj || oso_life_dyn(so)!=p->dyn) goto discard;
            if (stage==2) {
                if (!g->source.cross && p->vars[516]==g->flag) p->vars[516]=g->before;
            } else {
                /* The real MECBase consumes stream speed and produces
                 * support. Don't replay stale velocity or erase a landing. */
                g->prior.ground=DNM_M_bDynamicsIsOnGround(p->dyn);
                oso_vent_write(p->dyn,&g->prior);
                event=g->adds ? "returned" : "no-add";
                goto discard;
            }
        }
        g->stage=stage;
        if (!g->source.cross)
            oso_vent_event(stage==1 ? "think" : stage==2 ? "thought" : "dispatch",
                           oso_vents[g->source.index].uid,seat,g);
        return;
discard:
        if (!g->source.cross) oso_vent_event(event,oso_vents[g->source.index].uid,seat,g);
        memset(g,0,sizeof *g);
        return;
    }
}
#endif
#endif
