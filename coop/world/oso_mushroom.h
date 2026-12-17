#ifndef OSO_MUSHROOM_H
#define OSO_MUSHROOM_H

/* GameEng.c, after the actor/life adapters. The interpreter still owns
 * the condition, assignments, behavior changes and platform animation.
 * There is no persistent target, modified shared script or synthetic jump. */
#ifdef RAYMAN2_REGRESS
/* PC fixed actors only; see python -B -m world.mushroom_profiles.
 * The two Rodeo pads share a rule, not their launch-strength storage. */
typedef struct {
    const char *level;
    long actor, family, model;
    float strength;
} OsoMushroomProfile;

static const OsoMushroomProfile oso_mushroom_profiles[]={
    {"Learn_30",17,12,16,6},
    {"Rodeo_40",61,29,37,13},
    {"Rodeo_40",63,29,37,5},
};

static const OsoMushroomProfile *oso_mushroom_profile(MS_tdxHandleToStandardGame st)
{
    unsigned i;
    if (!st) return NULL;
    for (i=0;i<sizeof oso_mushroom_profiles/sizeof *oso_mushroom_profiles;++i) {
        const OsoMushroomProfile *p=oso_mushroom_profiles+i;
        if (st->otObjectPersonalType==p->actor-1 && st->otObjectFamilyType==p->family &&
            st->otObjectModelType==p->model && !_stricmp(g_stEngineStructure.szLevelName,p->level))
            return p;
    }
    return NULL;
}

/* Read only. The native vector expression still evaluates the pad's DSG 0. */
static int oso_mushroom_strength(AI_tdstMind *mind,const OsoMushroomProfile *profile)
{
    AI_tdstDsgMem *mem=mind->p_stDsgMem;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *field;
    float strength;
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(vars=*mem->p_p_stDsgVar) ||
        vars->ucNbDsgVar!=1 || vars->ulSize!=sizeof strength || !(field=vars->p_stDsgVarInfo) ||
        field->ulOffsetInDsgMem || field->eDsgVarTypeId!=eDsgVarType_Float || field->eSaveType) return 0;
    memcpy(&strength,mem->p_cDsgMemBuffer,sizeof strength);
    return strength==profile->strength;
}

typedef struct {
    const OsoMushroomProfile *profile;
    HIE_tdstSuperObject *world, *pad, *primary, *hero;
    tdstEngineObject *object;
    AI_tdstNodeInterpret *tree;
    unsigned long tick, owner;
    uint64_t lease;
    unsigned seat, next;
} OsoMushroomPin;

static AI_tdstComport *oso_mushroom_table(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *table;
    if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport<count) return NULL;
    return table->p_stComport;
}

static AI_tdstMind *oso_mushroom_mind(tdstEngineObject *obj)
{
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

/* Learn_30.sna 0xe2d8b and Rodeo_40.sna 0x151c27, intelligence 1, rule 1.
 * Check in order so an earlier EndTree rejects a shorter rule before
 * reading the next node.
 * r9 z6u9l_wn: EDGE 638 changes the hero to intel 10 / reflex 14.
 * The final ChangeActionForce has NO hero operand: it animates the pad. */
static int oso_mushroom_script(AI_tdstNodeInterpret *n,tdstEngineObject *main)
{
    AI_tdstMind *mind=oso_mushroom_mind(main);
    AI_tdstComport *actions,*responses;
    if (!mind || !(actions=oso_mushroom_table(mind->p_stIntelligence,10)) ||
        !(responses=oso_mushroom_table(mind->p_stReflex,14))) return 0;
#define OSO_NODE(i,d,k) (n[i].ucDepth==(d) && n[i].eType==E_ti_##k)
#define OSO_OP(i,d,k,v) (OSO_NODE(i,d,k) && n[i].uParam.lValue==(v))
#define OSO_REAL(i,d,x) (OSO_NODE(i,d,Real) && n[i].uParam.xValue==(x))
#define OSO_HERO(i,d) (OSO_NODE(i,d,PersoRef) && n[i].uParam.p_stEngObjValue==main)
#define OSO_ASSIGN(i,id) (OSO_OP(i,2,Operator,eOperator_Affect) && \
    OSO_OP(i+1,3,Operator,eOperator_Dot) && OSO_HERO(i+2,4) && OSO_OP(i+3,4,DsgVarRef,id))
    return OSO_OP(0,1,KeyWord,eKeyWord_If) && OSO_OP(1,2,Operator,eOperator_Ultra) &&
        OSO_HERO(2,3) && OSO_OP(3,3,Condition,eCond_HierIsSonOfActor) &&
        OSO_OP(4,4,KeyWord,eKeyWord_Me) && OSO_OP(5,1,KeyWord,eKeyWord_Then) &&
        OSO_OP(6,2,Procedure,eProc_FixePositionPerso) && OSO_HERO(7,3) &&
        OSO_OP(8,3,Operator,eOperator_VectorPlusVector) && OSO_OP(9,4,Field,eField_Position) &&
        OSO_NODE(10,4,Vector) && OSO_REAL(11,5,0) && OSO_REAL(12,5,0) && OSO_REAL(13,5,2) &&
        OSO_ASSIGN(14,15) && OSO_REAL(18,3,0) &&
        OSO_ASSIGN(19,11) && OSO_NODE(23,3,Vector) && OSO_REAL(24,4,0) &&
        OSO_REAL(25,4,0) && OSO_OP(26,4,DsgVarRef,0) &&
        OSO_ASSIGN(27,8) && OSO_OP(31,3,Constant,7) &&
        OSO_OP(32,2,Procedure,eProc_ChangeComport) && OSO_HERO(33,3) &&
        OSO_NODE(34,3,ComportRef) && n[34].uParam.pComport==actions+9 &&
        OSO_OP(35,2,Procedure,eProc_ChangeComportReflex) && OSO_HERO(36,3) &&
        OSO_NODE(37,3,ComportRef) && n[37].uParam.pComport==responses+13 &&
        OSO_OP(38,2,Procedure,eProc_ChangeActionForce) && OSO_NODE(39,3,ActionRef) &&
        n[39].uParam.tdxstHandleToState && OSO_NODE(40,0,EndTree);
#undef OSO_ASSIGN
#undef OSO_HERO
#undef OSO_REAL
#undef OSO_OP
#undef OSO_NODE
}

static int oso_mushroom_private(tdstEngineObject *obj,tdstEngineObject *main)
{
    AI_tdstMind *m=oso_mushroom_mind(obj), *p=oso_mushroom_mind(main);
    AI_tdstDsgMem *mem,*src;
    if (!m || !p || !m->p_stAIModel || m->p_stAIModel!=p->p_stAIModel ||
        !(mem=m->p_stDsgMem) || !(src=p->p_stDsgMem) ||
        !mem->p_cDsgMemBuffer || mem->p_cDsgMemBuffer==src->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || mem->p_p_stDsgVar!=src->p_p_stDsgVar ||
        !*mem->p_p_stDsgVar || (*mem->p_p_stDsgVar)->ucNbDsgVar<=15 ||
        !m->p_stIntelligence || m->p_stIntelligence==p->p_stIntelligence ||
        !m->p_stReflex || m->p_stReflex==p->p_stReflex) return 0;
    return oso_mushroom_table(m->p_stIntelligence,10)==oso_mushroom_table(p->p_stIntelligence,10) &&
           oso_mushroom_table(m->p_stReflex,14)==oso_mushroom_table(p->p_stReflex,14);
}

static int oso_mushroom_live(unsigned seat,HIE_tdstSuperObject *hero)
{
    unsigned bit=1u<<(seat-1);
    MS_tdxHandleToStandardGame st;
    return hero && (oso_active_roster()&bit) && !(oso_fresh_clones()&bit) &&
        !(((unsigned)oso_dead_mask()|oso_new_deaths)&bit) && oso_player_actor(seat)==hero &&
        oso_owner_id(seat-1) && oso_actor_generation(seat) && (st=oso_std(hero)) &&
        st->ucHitPoints && (st->ucMiscFlags&GAM_C_Active) &&
        !(st->ucMiscFlags&GAM_C_DesactivateAtAll) && fn_h_StandardGameGetSuperObject(st)==hero;
}

/* Called before each native command on the private tree only. FixePosition
 * can sever the support link; after that, check identity, never reselect.
 * A reservation can retain both owner and lease across a disconnect. */
int oso_mushroom_step(void *context,AI_tdstNodeInterpret *node)
{
    static const unsigned char commands[]={0,6,14,19,27,32,35,38};
    OsoMushroomPin *p=context;
    if (p->next>=sizeof commands || node!=p->tree+commands[p->next] ||
        oso_seat() || gp_stDynamicWorld!=p->world || GAM_g_ulEngineTrameNumber!=p->tick ||
        g_stEngineStructure.g_hMainActor!=p->primary || p->pad->hFatherDyn!=p->world ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        oso_mushroom_profile(oso_std(p->pad))!=p->profile ||
        !oso_mushroom_live(p->seat,p->hero) || oso_actor_generation(p->seat)!=p->lease ||
        oso_owner_id(p->seat-1)!=p->owner || HIE_fn_hGetSuperObjectObject(p->hero)!=p->object ||
        !oso_mushroom_private(p->object,HIE_fn_hGetSuperObjectObject(p->primary)) ||
        (p->next<=1 && oso_live_support(p->seat)!=p->pad)) return 0;
    ++p->next;
    return 1;
}

extern AI_tdstNodeInterpret *__cdecl oso_mushroom_eval(HIE_tdstSuperObject *,
    AI_tdstNodeInterpret *,AI_tdstGetSetParam *,void *);

/* Only this immediate rule (no macro, yield or action-table node) can run
 * from a stack copy. No temporary node pointer escapes to the rule caller. */
static void oso_mushroom_run(OsoMushroomPin *pin,AI_tdstNodeInterpret *root,AI_tdstGetSetParam *value)
{
    AI_tdstNodeInterpret copy[41];
    unsigned i;
    memcpy(copy,root,sizeof copy);
    for (i=0;i<41;++i) {
        copy[i].uwNodeToSkip=0;
        if (copy[i].eType==E_ti_PersoRef) copy[i].uParam.p_stEngObjValue=pin->object;
    }
    pin->tree=copy;
    oso_mushroom_eval(pin->pad,copy,value,pin);
    if (oso_life_log)
        fprintf(oso_life_log,"MUSHROOM%ld %lu %u %lu %llu %u\n",pin->profile->actor,
                pin->tick,pin->seat,pin->owner,(unsigned long long)pin->lease,pin->next);
}

/* r13 a6iin943: 63 lost TooFar at 692, carried P2 from 710, but never
 * reached HierIsSonOfActor. Admit only an unseen, otherwise runnable pad
 * in its existing platform turn. No reflex, schedule or suspended action
 * may piggyback on this exception. */
static int oso_mushroom_wakeable(MS_tdxHandleToStandardGame st,AI_tdstMind *mind,
                                 AI_tdstIntelligence *ai)
{
    const unsigned long unseen=GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility;
    return st->ulLastTrame==GAM_g_ulEngineTrameNumber &&
        (st->ulCustomBits&unseen)==unseen &&
        !(st->ulCustomBits&(GAM_C_CustBitNoAI|GAM_C_CustBitProtection)) &&
        !(st->ucMiscFlags&GAM_C_TooFar) &&
        !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
        !oso_scene_active() && !oso_scripted_entry() && oso_encounter_kind()==OSO_FREE_PLAY &&
        !oso_team_wipe() && !oso_reconnecting() &&
        !mind->p_stReflex && !ai->p_stCurrentSchedule &&
        !AI_M_GetComportSchedule((AI_tdstComport *)ai->p_stCurrentComport) &&
        ai->p_stActionTable && !AI_M_IsActionTableUsed(ai);
}

/* A NULL pin is a read-only visibility query. Recheck the whole selection
 * at rule entry; no target or permission survives the query. */
static int oso_mushroom_select(HIE_tdstSuperObject *pad,AI_tdstIntelligence *caller,
                               AI_tdstNodeInterpret *tree,OsoMushroomPin *pin)
{
    HIE_tdstSuperObject *primary;
    const OsoMushroomProfile *profile;
    MS_tdxHandleToStandardGame st;
    tdstEngineObject *main;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *root;
    DNM_tdstDynamics *dyn;
    const char *dir,*players;
    unsigned seat;
    int p1;
    char name[16];
    if (oso_seat() || !gp_stDynamicWorld || !pad || pad->hFatherDyn!=gp_stDynamicWorld ||
        !(st=oso_std(pad)) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        fn_ucStandardGameGetPlatFormType(st)!=1 || !(profile=oso_mushroom_profile(st)) ||
        fn_h_StandardGameGetSuperObject(st)!=pad ||
        !(dir=getenv("OSO_DIR")) || !*dir || !(players=getenv("OSO_PLAYERS")) || !*players ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !(primary=g_stEngineStructure.g_hMainActor) || !(main=HIE_fn_hGetSuperObjectObject(primary)) ||
        !(mind=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(pad))) ||
        !(ai=mind->p_stIntelligence) || !ai->p_stCurrentComport ||
        ai->p_stCurrentComport!=oso_mushroom_table(ai,2) ||
        AI_M_GetNbRules(ai)!=1 || !AI_M_GetRules(ai) ||
        !(root=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0)))) return 0;
    if (pin ? (caller!=ai || tree!=root) : !oso_mushroom_wakeable(st,mind,ai)) return 0;
    oso_type_label(name,profile->family,0);
    if (strcmp(name,"champ_devi")) return 0;
    oso_type_label(name,profile->model,1);
    if (strcmp(name,"PHL_Actor_Model") || !oso_mushroom_strength(mind,profile) ||
        !oso_mushroom_script(root,main)) return 0;
    p1=oso_mushroom_live(1,primary);
    dyn=oso_life_dyn(primary);
    if (p1 && ((dyn && DNM_M_bDynamicsIsComplexSize(dyn)) ?
        DNM_M_hDynamicsGetPlatformSO(dyn)==pad : primary->hFatherDyn==pad)) return 0;
    for (seat=2;seat<=4;++seat) {
        HIE_tdstSuperObject *hero=oso_player_actor(seat);
        tdstEngineObject *object;
        if (hero==primary || !oso_mushroom_live(seat,hero) || oso_live_support(seat)!=pad ||
            oso_life_dyn(hero)==dyn || !(object=HIE_fn_hGetSuperObjectObject(hero)) ||
            !oso_mushroom_private(object,main)) continue;
        if (!pin) return 1;
        pin->object=object;
        pin->profile=profile;
        pin->world=gp_stDynamicWorld;
        pin->pad=pad;
        pin->primary=primary;
        pin->hero=hero;
        pin->tick=GAM_g_ulEngineTrameNumber;
        pin->owner=oso_owner_id(seat-1);
        pin->lease=oso_actor_generation(seat);
        pin->seat=seat;
        return 1;
    }
    return p1 ? 0 : -1;
}
#else
int oso_mushroom_step(void *context,AI_tdstNodeInterpret *node)
{
    (void)context; (void)node;
    return 0;
}
#endif

/* The native already-treated guard owns cadence. This predicate neither
 * steps the actor nor changes visibility, animation or mechanics flags. */
int oso_mushroom_due(void *actor)
{
#ifdef RAYMAN2_REGRESS
    return oso_mushroom_select(actor,NULL,NULL,NULL)==1;
#else
    (void)actor;
    return 0;
#endif
}

/* 0: ordinary interpreter, 1: evaluated, -1: suppress a vacant/dead
 * primary template. P1 retains its native priority; guest ties use seat order. */
int oso_mushroom_rule(HIE_tdstSuperObject *pad,AI_tdstIntelligence *ai,
                      AI_tdstNodeInterpret *root,AI_tdstGetSetParam *value)
{
#ifdef RAYMAN2_REGRESS
    OsoMushroomPin pin={0};
    int selected=oso_mushroom_select(pad,ai,root,&pin);
    if (selected==1) oso_mushroom_run(&pin,root,value);
    return selected;
#else
    (void)pad; (void)ai; (void)root; (void)value;
    return 0;
#endif
}
#endif
