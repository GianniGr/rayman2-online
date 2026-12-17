#ifndef OSO_ROLLING_H
#define OSO_ROLLING_H
#ifdef RAYMAN2_REGRESS
/* GameEng.c, after the fixed pad, campaign and Always allocation adapters.
 * The template, macro and rules are shared. Only the F66 result owns a
 * cursor; only one synchronous dispatch can own a rider. */
typedef struct {
    const char *level;
    long source_family,source_model,uid,family,model;
    unsigned char sources[9];
} OsoRollingProfile;

static const OsoRollingProfile oso_rolling_profiles[]={
    {"Chase_22",14,19,14,11,13,{24,25,28,29,30,37,38,43}},
    {"Whale_00",19,31,17,11,16,{43}},
    {"Nave_15",19,33,19,14,18,{77}},
    {"Seat_11",19,22,17,14,16,{25}},
    {"Earth_10",17,31,16,12,15,{46}},
};

typedef struct {
    const OsoRollingProfile *profile;
    HIE_tdstSuperObject *child,*generator,*world,*main;
    tdstEngineObject *model;
    AI_tdstIntelligence *ai;
    AI_tdstMacro *original,macro;
    AI_tdstTreeInterpret cursor;
    AI_tdstNodeInterpret *root,*call;
    AI_tdstActionTableEntry *wait;
    uint64_t serial;
    unsigned long allocated,index;
    long submap,source;
} OsoRolling;

static OsoRolling oso_rolling_pool[1024];
static struct {
    OsoRolling *barrel;
    HIE_tdstSuperObject *hero;
    tdstEngineObject *object;
    AI_tdstMind *mind;
    AI_tdstIntelligence *intel,*reflex;
    DNM_tdstDynamics *dyn;
    char *vars;
    uint64_t serial,lease;
    unsigned long owner,connection,frame;
    unsigned seat,next;
} oso_rolling_pin;
void *oso_rolling_running;

/* PC M1 in world.rolling_profiles. Include the Else boundary and the
 * entire side branch: no actor operand may follow Wait on its true path.
 * Compare relocated literals and comport pointers separately. */
static const struct { unsigned char depth,type; long arg; } oso_rolling_nodes[]={
    {1,0,0},{2,2,24},{3,0,12},{3,1,104},{4,0,11},{1,0,8},
    {2,4,200},{3,0,12},{3,2,16},{4,9,0},{4,16,0},{5,13,0},{5,13,0},{5,13,0x3f800000},
    {2,2,11},{3,2,12},{4,23,0},{4,11,15},{3,13,0},
    {2,2,11},{3,2,12},{4,23,0},{4,11,11},{3,16,0},{4,13,0},{4,13,0},{4,13,0x40c00000},
    {2,2,11},{3,2,12},{4,23,0},{4,11,8},{3,12,7},
    {2,4,67},{3,23,0},{3,28,0},{2,4,68},{3,23,0},{3,28,0},{2,5,0},{3,12,50},
    {1,0,9},{2,0,0},{3,1,1},{4,1,0},{5,1,6},{6,3,3},{7,0,12},{6,13,0x40100000},
    {5,1,6},{6,2,1},{7,2,15},{8,2,12},{9,0,12},{9,9,0},{7,2,15},{8,9,0},
    {6,13,0x3dcccccd},{4,1,0},{5,1,0},{6,1,33},{7,23,0},{6,1,2},{7,1,48},{8,11,4},
    {8,12,500},{5,1,6},{6,2,1},{7,2,15},{8,2,12},{9,0,12},{9,9,0},{7,2,15},{8,9,0},
    {6,13,0x3e99999a},{2,0,8},{3,0,0},{4,1,1},{5,1,7},{6,3,149},{7,2,17},
    {8,2,12},{9,0,12},{9,9,0},{8,9,0},{7,11,8},{6,13,0},{5,1,6},{6,3,61},{7,11,4},
    {6,13,0x43fa0000},{3,0,8},{4,2,24},{5,0,12},{5,4,232},{6,12,255},{6,12,1},
    {4,2,24},{5,0,12},{5,4,234},{6,12,255},{6,12,0},{6,13,0x40400000},
    {4,2,24},{5,0,12},{5,4,234},{6,12,255},{6,12,1},{6,13,0x3f800000},{0,8,0}
};

static int oso_rolling_tree(OsoRolling *r)
{
    tdstEngineObject *main=HIE_fn_hGetSuperObjectObject(r->main);
    AI_tdstMind *m=oso_mushroom_mind(main);
    AI_tdstComport *intel,*reflex;
    unsigned i;
    if (!m || !(intel=oso_mushroom_table(m->p_stIntelligence,10)) ||
        !(reflex=oso_mushroom_table(m->p_stReflex,14))) return 0;
    for (i=0;i<sizeof oso_rolling_nodes/sizeof *oso_rolling_nodes;i++) {
        AI_tdstNodeInterpret *n=r->root+i;
        if (n->ucDepth!=oso_rolling_nodes[i].depth || n->eType!=oso_rolling_nodes[i].type) return 0;
        if (n->eType==23) {
            if (n->uParam.p_stEngObjValue!=main) return 0;
        } else if (n->eType==28) {
            if (n->uParam.pComport!=(i==34 ? intel+9 : reflex+13)) return 0;
        } else if (n->uParam.lValue!=oso_rolling_nodes[i].arg) return 0;
    }
    return (!r->root[38].uwNodeToSkip || r->root[38].uwNodeToSkip==2) &&
           (!r->root[40].uwNodeToSkip || r->root[40].uwNodeToSkip==68);
}

static const OsoRollingProfile *oso_rolling_source(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    unsigned i,j;
    if (!st || st->h_SuperObject!=so || (st->ucMiscFlags&GAM_C_Always)) return NULL;
    for (i=0;i<sizeof oso_rolling_profiles/sizeof *oso_rolling_profiles;i++) {
        const OsoRollingProfile *p=oso_rolling_profiles+i;
        if (st->otObjectFamilyType!=p->source_family || st->otObjectModelType!=p->source_model ||
            _stricmp(g_stEngineStructure.szLevelName,p->level)) continue;
        for (j=0;p->sources[j];j++)
            if (st->otObjectPersonalType==p->sources[j]-1) return p;
    }
    return NULL;
}

/* The generator can send another barrel before the first one is ridden.
 * d5 is a destination, never a later ownership lookup. */
static int oso_rolling_generator(HIE_tdstSuperObject *so,tdstEngineObject *model,void *next)
{
    AI_tdstMind *m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so));
    AI_tdstDsgVarInfo *fields=oso_bast_fields(m,28,7);
    AI_tdstIntelligence *ai;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
    if (g_ucNRule!=1 || g_ucIsInMacro || ucIsInSchedule || !fields ||
        fields[5].ulOffsetInDsgMem!=20 || fields[5].eDsgVarTypeId!=9 || fields[5].eSaveType ||
        !(ai=m->p_stIntelligence) || ai!=g_p_stIntelligence ||
        ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        !(c=oso_mushroom_table(ai,3)) || (*ai->p_p_stScriptAI)->ulNbComport!=3 ||
        ai->p_stCurrentComport!=c+2 || c[2].p_stSchedule || c[2].ucNbRules!=1 ||
        !c[2].p_stRules || !(n=c[2].p_stRules->p_stNodeInterpret)) return 0;
    return n[0].ucDepth==1 && n[0].eType==2 && n[0].uParam.lValue==11 &&
           n[1].ucDepth==2 && n[1].eType==11 && n[1].uParam.lValue==5 &&
           n[2].ucDepth==2 && n[2].eType==3 && n[2].uParam.lValue==66 &&
           n[3].ucDepth==3 && n[3].eType==23 && n[3].uParam.p_stEngObjValue==model &&
           n[4].ucDepth==3 && n[4].eType==9 && !n[4].uParam.lValue && next==n+5;
}

static int oso_rolling_live(OsoRolling *r)
{
    const OsoRollingProfile *p=r->profile;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m,*base;
    AI_tdstListOfMacro *list;
    if (!r->serial || oso_seat() || r->world!=gp_stDynamicWorld ||
        r->main!=g_stEngineStructure.g_hMainActor || r->submap!=g_stEngineStructure.lSubMapNumber ||
        _stricmp(g_stEngineStructure.szLevelName,p->level) ||
        oso_charge_serial(r->index,r->child,r->generator,r->allocated)!=r->serial ||
        oso_rolling_source(r->generator)!=p || oso_std(r->generator)->otObjectPersonalType!=r->source ||
        !(st=r->model->h_StandardGame) || st->otObjectPersonalType!=p->uid-1 ||
        st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
        !(st->ucMiscFlags&GAM_C_Always) || st->h_SuperObject ||
        !(st=oso_std(r->child)) || st->h_SuperObject!=r->child ||
        st->otObjectPersonalType!=C_AlwaysObjectType+(long)r->index ||
        st->otObjectFamilyType!=p->family || st->otObjectModelType!=p->model ||
        !(st->ucMiscFlags&GAM_C_Always) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&GAM_C_DesactivateAtAll) || fn_ucStandardGameGetPlatFormType(st)!=1 ||
        !r->child->hGlobalMatrix || r->child->hFatherDyn!=r->world ||
        !(base=oso_mushroom_mind(r->model)) ||
        !(m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(r->child))) ||
        !oso_bast_fields(m,68,13) || m->p_stAIModel!=base->p_stAIModel ||
        !base->p_stDsgMem || m->p_stDsgMem->p_cDsgMemBuffer==base->p_stDsgMem->p_cDsgMemBuffer ||
        m->p_stIntelligence!=r->ai || r->ai==base->p_stIntelligence ||
        r->ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        !r->ai->p_stActionTable || !r->ai->p_stActionTable->p_stEntry ||
        r->ai->p_stActionTable->ucNbEntries!=3 ||
        !(list=m->p_stAIModel->p_stListOfMacro) || list->ucNbMacro!=2 || !list->p_stMacro ||
        list->p_stMacro+1!=r->original || !r->original->p_stInitTree || !r->original->p_stCurrentTree ||
        r->original->p_stInitTree->p_stNodeInterpret!=r->root) return 0;
    return 1;
}

/* Function.c, immediately around the actual AllocateAlways in F66. */
void oso_rolling_spawn(void *actor,void *operand,void *result,void *next,uint64_t epoch)
{
    OsoRolling r={0};
    AI_tdstMind *m;
    AI_tdstListOfMacro *list;
    MS_tdxHandleToStandardGame st;
    const char *dir;
    if (!result || !operand || !actor || oso_seat() || !(r.profile=oso_rolling_source(actor)) ||
        !(dir=getenv("OSO_DIR")) || !*dir || !oso_rolling_generator(actor,operand,next) ||
        !(st=oso_std(result)) || st->otObjectPersonalType<C_AlwaysObjectType) return;
    r.index=st->otObjectPersonalType-C_AlwaysObjectType;
    if (r.index>=sizeof oso_rolling_pool/sizeof *oso_rolling_pool ||
        !(r.serial=oso_bast_barrel_serial(r.index,result,actor)) || r.serial!=epoch+1 ||
        oso_rolling_pool[r.index].serial==r.serial) return;
    r.child=result;
    r.generator=actor;
    r.source=oso_std(r.generator)->otObjectPersonalType;
    r.model=operand;
    r.allocated=GAM_g_ulEngineTrameNumber;
    r.submap=g_stEngineStructure.lSubMapNumber;
    if (!(r.main=g_stEngineStructure.g_hMainActor) || !(r.world=gp_stDynamicWorld) ||
        !(m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(r.child))) ||
        !(r.ai=m->p_stIntelligence) || !m->p_stAIModel || !(list=m->p_stAIModel->p_stListOfMacro) ||
        list->ucNbMacro!=2 || !list->p_stMacro) return;
    r.original=list->p_stMacro+1;
    if (!r.original->p_stInitTree || !(r.root=r.original->p_stInitTree->p_stNodeInterpret) ||
        !oso_rolling_live(&r) || !oso_rolling_tree(&r)) return;
    oso_rolling_pool[r.index]=r;
}

static int oso_rolling_site(OsoRolling *r,AI_tdstNodeInterpret *call)
{
    AI_tdstComport *c=oso_mushroom_table(r->ai,4);
    AI_tdstNodeInterpret *n;
    unsigned i;
    if (!c || (*r->ai->p_p_stScriptAI)->ulNbComport!=4 || r->ai!=g_p_stIntelligence ||
        g_ucNRule!=1 || g_ucIsInMacro!=1 || ucIsInSchedule || call!=g_p_stTreeMacro ||
        call->ucDepth!=1 || call->eType!=39 || call->uParam.p_stMacro!=r->original) return 0;
    for (i=0;i<4;i++) if (r->ai->p_stCurrentComport==c+i) {
        if (c[i].p_stSchedule || c[i].ucNbRules!=(i==3 ? 2 : 1) ||
            !c[i].p_stRules || !(n=c[i].p_stRules->p_stNodeInterpret)) return 0;
        if (!i) {
            unsigned j;
            for (j=0;j<23;j++) if (!n[j].ucDepth) return 0;
            return call==n+23;
        }
        return call==n && n[1].ucDepth==1 && n[1].eType==39 &&
               n[1].uParam.p_stMacro==r->original-1;
    }
    return 0;
}

/* ChangeComport initializes its action table, including the entry array.
 * A separate intelligence pointer alone doesn't make that write private. */
static int oso_rolling_distinct(AI_tdstIntelligence *a,AI_tdstIntelligence *b)
{
    AI_tdstActionTable *x,*y;
    return a && b && a!=b && (x=a->p_stActionTable) && (y=b->p_stActionTable) &&
           x!=y && x->ucNbEntries && y->ucNbEntries && x->p_stEntry && y->p_stEntry &&
           x->p_stEntry!=y->p_stEntry;
}

/* Reuse the host's roster/death, private hero and complex support checks.
 * Never infer a passenger from distance, a lock bit or a parent alone. */
static int oso_rolling_rider(OsoRolling *r,unsigned seat,int bind,int support)
{
    HIE_tdstSuperObject *hero,*other;
    tdstEngineObject *obj,*main=HIE_fn_hGetSuperObjectObject(r->main);
    AI_tdstMind *m,*peer;
    AI_tdstDsgVarInfo *v;
    DNM_tdstDynamics *dyn;
    unsigned i;
    if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || oso_party_paused() || oso_scene_active() ||
        oso_life_wiped() || oso_reconnecting() || oso_encounter_waiting() ||
        !(hero=oso_morb_hero(seat,oso_campaign_live(1)&~oso_fresh_clones())) ||
        !oso_mushroom_live(seat,hero) || HIE_fn_SO_bIsSuperimposed(hero) ||
        (support && oso_live_support(seat)!=r->child) || !(dyn=oso_life_dyn(hero)) ||
        !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !main ||
        (seat!=1 && !oso_mushroom_private(obj,main)) ||
        !(m=oso_mushroom_mind(obj)) || !(v=oso_bast_fields(m,523,115)) ||
        v[8].ulOffsetInDsgMem!=28 || v[8].eDsgVarTypeId!=5 || v[8].eSaveType ||
        v[11].ulOffsetInDsgMem!=32 || v[11].eDsgVarTypeId!=11 || v[11].eSaveType ||
        v[15].ulOffsetInDsgMem!=48 || v[15].eDsgVarTypeId!=7 || v[15].eSaveType ||
        m->p_stDsgMem->p_cDsgMemBuffer==m->p_stDsgMem->p_cDsgMemBufferInit ||
        !oso_rolling_distinct(m->p_stIntelligence,m->p_stReflex) ||
        !oso_rolling_distinct(m->p_stIntelligence,r->ai) ||
        !oso_rolling_distinct(m->p_stReflex,r->ai)) return 0;
    for (i=1;i<=4;i++) if (i!=seat && (other=i==1 ? r->main : oso_player_actor(i))) {
        peer=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(other));
        if (dyn==oso_life_dyn(other) || !peer || !peer->p_stDsgMem ||
            m->p_stDsgMem->p_cDsgMemBuffer==peer->p_stDsgMem->p_cDsgMemBuffer ||
            m->p_stDsgMem->p_cDsgMemBuffer==peer->p_stDsgMem->p_cDsgMemBufferInit ||
            !oso_rolling_distinct(m->p_stIntelligence,peer->p_stIntelligence) ||
            !oso_rolling_distinct(m->p_stReflex,peer->p_stReflex) ||
            !oso_rolling_distinct(m->p_stIntelligence,peer->p_stReflex) ||
            !oso_rolling_distinct(m->p_stReflex,peer->p_stIntelligence)) return 0;
    }
    if (bind) {
        unsigned long connection=oso_direct_connection(seat);
        if (!connection) return 0;
        oso_rolling_pin.hero=hero;
        oso_rolling_pin.seat=seat;
        oso_rolling_pin.object=obj;
        oso_rolling_pin.mind=m;
        oso_rolling_pin.intel=m->p_stIntelligence;
        oso_rolling_pin.reflex=m->p_stReflex;
        oso_rolling_pin.vars=m->p_stDsgMem->p_cDsgMemBuffer;
        oso_rolling_pin.dyn=dyn;
        oso_rolling_pin.owner=oso_owner_id(seat-1);
        oso_rolling_pin.lease=oso_actor_generation(seat);
        oso_rolling_pin.connection=connection;
        return 1;
    }
    return hero==oso_rolling_pin.hero && obj==oso_rolling_pin.object && dyn==oso_rolling_pin.dyn &&
           m==oso_rolling_pin.mind && m->p_stIntelligence==oso_rolling_pin.intel &&
           m->p_stReflex==oso_rolling_pin.reflex && m->p_stDsgMem->p_cDsgMemBuffer==oso_rolling_pin.vars &&
           oso_owner_id(seat-1)==oso_rolling_pin.owner && oso_actor_generation(seat)==oso_rolling_pin.lease &&
           oso_direct_connection(seat)==oso_rolling_pin.connection;
}

/* Only M1's launch arm has a pin. No substitution in M0 (Ray.d78), the
 * collision/impact Else, the caller, nested evaluations or a later Wait. */
static const unsigned char oso_rolling_commands[]={0,6,14,19,27,32,35,38};
static const unsigned char oso_rolling_operands[]={2,7,16,21,29,33,36};

int oso_rolling_step(AI_tdstNodeInterpret *node)
{
    OsoRolling *r=oso_rolling_pin.barrel;
    unsigned i=oso_rolling_pin.next;
    if (!r || i>=sizeof oso_rolling_commands || node!=r->root+oso_rolling_commands[i] ||
        r->serial!=oso_rolling_pin.serial || GAM_g_ulEngineTrameNumber!=oso_rolling_pin.frame ||
        !oso_rolling_live(r) || !oso_rolling_site(r,r->call) || !oso_rolling_tree(r) ||
        !oso_rolling_rider(r,oso_rolling_pin.seat,0,i<=1)) return 0;
    oso_rolling_pin.next++;
    return 1;
}

void *oso_rolling_ref(AI_tdstNodeInterpret *node)
{
    unsigned i=oso_rolling_pin.next;
    OsoRolling *r=oso_rolling_pin.barrel;
    return r && i && i<=sizeof oso_rolling_operands && g_ucIsInMacro==1 &&
        r->call==g_p_stTreeMacro && node==r->root+oso_rolling_operands[i-1] ?
        oso_rolling_pin.object : NULL;
}

/* Native MacroRef and Wait nodes stay in the installed tree. The model's
 * p_stCurrentTree is shared by every live barrel, so give the interpreter
 * a separate cursor for each allocation. NULL rejects an orphaned call. */
AI_tdstMacro *oso_rolling_enter(HIE_tdstSuperObject *actor,AI_tdstNodeInterpret *call,unsigned index)
{
    AI_tdstMacro *native=call->uParam.p_stMacro;
    MS_tdxHandleToStandardGame st;
    OsoRolling *r;
    AI_tdstActionTable *table;
    unsigned long slot;
    unsigned seat;
    DNM_tdstDynamics *dyn;
    if (oso_seat() || g_ucIsInMacro!=1 || g_ucNRule!=1 || ucIsInSchedule ||
        !(st=oso_std(actor)) || st->otObjectPersonalType<C_AlwaysObjectType ||
        (slot=st->otObjectPersonalType-C_AlwaysObjectType)>=sizeof oso_rolling_pool/sizeof *oso_rolling_pool)
        return native;
    r=oso_rolling_pool+slot;
    if (r->child!=actor || r->original!=native || r->ai!=g_p_stIntelligence ||
        st->otObjectFamilyType!=r->profile->family || st->otObjectModelType!=r->profile->model ||
        _stricmp(g_stEngineStructure.szLevelName,r->profile->level)) return native;
    table=r->ai->p_stActionTable;
    if (!oso_rolling_live(r) || !oso_rolling_site(r,call) || !oso_rolling_tree(r))
        return r->call==call && table && index<table->ucNbEntries &&
               r->wait==table->p_stEntry+index ? NULL : native;
    if (index<table->ucNbEntries) {
        /* There are no hero commands after Wait. Drain only this barrel's
         * native timer, even if the old seat has left or someone else rode. */
        if (r->call!=call || r->wait!=table->p_stEntry+index ||
            r->wait->p_stNode!=call || r->cursor.p_stNodeInterpret!=r->root+38) return NULL;
        return &r->macro;
    }
    r->wait=NULL;
    for (seat=1;seat<=4;seat++) {
        if (oso_live_support(seat)!=actor || !oso_rolling_rider(r,seat,1,1)) continue;
        r->call=call;
        r->macro.p_stInitTree=native->p_stInitTree;
        r->macro.p_stCurrentTree=&r->cursor;
        oso_rolling_pin.barrel=r;
        oso_rolling_pin.serial=r->serial;
        oso_rolling_pin.frame=GAM_g_ulEngineTrameNumber;
        oso_rolling_pin.next=0;
        oso_rolling_running=actor;
        return &r->macro;
    }
    /* A stale native platform handle alone would pass HierIsSonOfActor.
     * Otherwise let the stock P1 side-collision branch run normally. */
    dyn=oso_life_dyn(r->main);
    if ((dyn && DNM_M_bDynamicsIsComplexSize(dyn)) ?
        DNM_M_hDynamicsGetPlatformSO(dyn)==actor : r->main->hFatherDyn==actor) return NULL;
    return native;
}

/* Only the Wait may suspend. Promotion must keep its native parameter
 * blob: Unuse/Use initializes that storage to zero in ActTable.c. */
int oso_rolling_leave(AI_tdstMacro *macro)
{
    OsoRolling *r=oso_rolling_pin.barrel;
    AI_tdstActionTable *table;
    AI_tdstActionTableEntry *entry;
    if (!r || macro!=&r->macro) return 0;
    oso_rolling_running=NULL;
    memset(&oso_rolling_pin,0,sizeof oso_rolling_pin);
    table=r->ai->p_stActionTable;
    if (!table || table->ucCurrentEntry>=table->ucNbEntries) return 0;
    entry=table->p_stEntry+table->ucCurrentEntry;
    if (!entry->bUsed || entry->ucNumRule!=1 || entry->p_stNode!=r->root+38) return 0;
    r->wait=entry;
    return 1;
}
#endif
#endif
