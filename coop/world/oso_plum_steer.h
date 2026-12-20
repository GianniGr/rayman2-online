#ifndef OSO_PLUM_STEER_H
#define OSO_PLUM_STEER_H
#ifdef RAYMAN2_REGRESS
/* GameEng.c after oso_plum_expiry.h. Fixed Plum_10 #119 I10 / #143 I5.
 * The latch belongs to P1: M0 also writes the camera, hero DSG and position.
 * Never redirect it. At rule 1's If d22, borrow just M0's hierarchy test
 * for a supported firing passenger, then evaluate the immediate native tail. */
static int oso_plum_match(AI_tdstNodeInterpret *n,const OsoPlumNode *spec,
                          unsigned count,tdstEngineObject *ray)
{
    for (;count;--count,++n,++spec)
        if (n->ucDepth!=spec->depth || n->eType!=spec->type ||
            (n->eType==23 ? n->uParam.p_stEngObjValue!=ray : n->uParam.lValue!=spec->arg))
            return 0;
    return 1;
}

/* No continuations, external calls or positions in the copied tree. Check
 * through EndTree in order, including the two different ground branches. */
static AI_tdstNodeInterpret *oso_plum_recoil(AI_tdstMind *m,AI_tdstNodeInterpret *gate,
                                            tdstEngineObject *ray,int slope)
{
    static const OsoPlumNode child[]={
        {1,0,0},{2,2,24},{3,23,0},{3,1,104},{4,0,11},{1,0,8}
    };
    static const OsoPlumNode fire[]={
        {1,0,0},{2,11,22},{1,0,8},{2,2,11},{3,11,20},{3,11,5},
        {2,0,0},{3,1,0},{4,2,24},{5,23,0},{5,1,78},{6,37,8},
        {4,1,2},{5,1,4},{6,2,12},{7,23,0},{7,11,9},{6,12,8},{2,0,8},
        {3,0,1},{4,1,27},{3,0,8},{4,2,11},{5,11,27},{5,2,18},{6,2,24},
        {7,23,0},{7,3,163},{6,2,2},{7,13,(long)0xc2c80000},{7,11,8},
        {4,4,198},{5,2,13},{6,11,27},{5,2,14},{6,11,27},
        {4,2,11},{5,11,25},{5,12,1},{3,0,9}
    };
    static const OsoPlumNode slope_only[]={
        {4,2,11},{5,11,20},{5,2,2},{6,11,5},{6,12,2}
    };
    static const OsoPlumNode rest[]={
        {4,4,185},{5,11,20},{4,2,11},{5,11,25},{5,12,0},{1,0,9},
        {2,2,11},{3,11,20},{3,11,4},{2,0,0},{3,11,23},{2,0,8},
        {3,2,11},{4,11,27},{4,2,16},{5,2,18},{6,2,18},{7,3,206},{8,12,0},
        {7,3,207},{8,12,0},{6,11,6},{5,9,2},{3,4,186},{4,2,13},{5,11,27},
        {4,2,14},{5,11,27},{3,2,11},{4,11,25},{4,12,1},
        {2,0,9},{3,2,11},{4,11,25},{4,12,0},{0,8,0}
    };
    AI_tdstIntelligence *ai=m->p_stIntelligence,*r=m->p_stReflex;
    AI_tdstComport *it=oso_mushroom_table(ai,10),*rt=oso_mushroom_table(r,8),*c;
    AI_tdstListOfMacro *list=m->p_stAIModel->p_stListOfMacro;
    AI_tdstNodeInterpret *n,*test;
    AI_tdstMacro *mac;
    if (!it || !rt || ai!=g_p_stIntelligence || ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIIntell ||
        r->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIReflex ||
        (*ai->p_p_stScriptAI)->ulNbComport!=10 || (*r->p_p_stScriptAI)->ulNbComport!=8 ||
        r->p_stCurrentComport!=rt+4 || !ai->p_stActionTable || ai->p_stActionTable->ucNbEntriesUsed ||
        ai->p_stCurrentSchedule || !list || list->ucNbMacro!=21 || !(mac=list->p_stMacro)) return NULL;
    c=it+(slope ? 9 : 4);
    if (ai->p_stCurrentComport!=c || c->p_stSchedule || c->ucNbRules!=4 || !c->p_stRules ||
        !(n=c->p_stRules->p_stNodeInterpret) || n->ucDepth!=1 || n->eType!=39 ||
        n->uParam.p_stMacro!=mac || n[1].ucDepth!=1 || n[1].eType!=39 ||
        n[1].uParam.p_stMacro!=mac+8 || n+2!=gate || !mac->p_stInitTree ||
        !(test=mac->p_stInitTree->p_stNodeInterpret)) return NULL;
#define OSO_MATCH(at,spec) oso_plum_match(at,spec,sizeof(spec)/sizeof *(spec),ray)
    if (!OSO_MATCH(test,child) || !OSO_MATCH(gate,fire) ||
        (slope && !OSO_MATCH(n+42,slope_only)) || !OSO_MATCH(n+(slope ? 47 : 42),rest)) return NULL;
#undef OSO_MATCH
    return test;
}

static unsigned oso_plum_pilot(HIE_tdstSuperObject *so,tdstEngineObject *ray,
                               int latched,tdstEngineObject **pilot)
{
    unsigned live=oso_campaign_live(1)&~oso_fresh_clones(),seat,idle=0;
    OsoColPin p={0};
    p.main=g_stEngineStructure.g_hMainActor;
    p.head=so;
    for (seat=2;seat<=4;++seat) {
        OsoPlumPresence slot;
        tdxHandleToState state;
        if (!oso_col_rider(&p,seat,live,1) || !oso_plum_presence_read(seat,&slot) ||
            slot.actor!=p.hero || slot.reserved || slot.lease!=p.lease ||
            !oso_plum_private_mind(seat,p.hero,p.recipient) ||
            !oso_mushroom_private(p.recipient,ray) || p.hero->hGlobalMatrix==p.main->hGlobalMatrix ||
            p.recipient->h_3dData==ray->h_3dData ||
            !MEC_fn_bIsBaseMechanic(p.dyn) || DNM_M_bDynamicsIsLockPlatform(p.dyn) ||
            DNM_M_bDynamicsIsPlatformCrash(p.dyn) || !DNM_M_bDynamicsIsOnGround(p.dyn) ||
            DNM_M_bDynamicsIsSwim(p.dyn) || DNM_M_bDynamicsIsHanging(p.dyn) ||
            oso_has_interaction(p.hero) || oso_reflex(p.hero,14) ||
            !p.recipient->h_3dData || !(state=p.recipient->h_3dData->h_CurrentState)) continue;
        if (!(fn_ucGetStateCustomBits(state)&8) || p.vars[519]==8) {
            /* An absent template can freeze on the shot pose. When its
             * latch survives, an idle passenger must be able to coast. */
            if (latched && !idle && oso_direct_connection(seat)) {
                idle=seat;
                *pilot=p.recipient;
            }
            continue;
        }
        if (!oso_direct_connection(seat)) continue;
        *pilot=p.recipient;
        return seat;
    }
    return idle;
}

AI_tdstNodeInterpret *oso_plum_steer(HIE_tdstSuperObject *so,AI_tdstNodeInterpret *gate,
                                    AI_tdstGetSetParam *out)
{
    static const unsigned char fields[][3]={{5,16,7},{8,28,7},{20,76,7},{22,139,0},
                                            {25,136,0},{27,88,11}};
    MS_tdxHandleToStandardGame st=oso_std(so),primary;
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    AI_tdstMind *m;
    AI_tdstDsgVarInfo *v;
    AI_tdstNodeInterpret *test,copy[84];
    tdstEngineObject *ray,*pilot;
    unsigned j,seat,end;
    int slope,latched;
    const char *name;
    if (!st || st->otObjectFamilyType!=14 || st->otObjectModelType!=15 ||
        (st->otObjectPersonalType!=118 && st->otObjectPersonalType!=142) ||
        st->h_SuperObject!=so || (st->ucMiscFlags&(7|GAM_C_Always))!=6 ||
        !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        HIE_fn_SO_bIsSuperimposed(so) || !fn_ucStandardGameGetPlatFormType(st) ||
        !(primary=oso_std(main)) || primary->h_SuperObject!=main || primary->otObjectPersonalType ||
        primary->otObjectFamilyType || primary->otObjectModelType || (primary->ucMiscFlags&GAM_C_Always) ||
        !oso_col_ready() || !oso_fr_permitted() || oso_party_paused() || !(oso_active_roster()&14) ||
        !(m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so))) || !(v=oso_bast_fields(m,143,34)) ||
        m->p_stDsgMem->p_cDsgMemBuffer==m->p_stDsgMem->p_cDsgMemBufferInit) return NULL;
    latched=(unsigned char)m->p_stDsgMem->p_cDsgMemBuffer[139];
    if (latched>1) return NULL;
    /* A disconnected template can keep both its platform and M0 latch.
     * A living P1 keeps priority even when idle or between support samples. */
    if ((main->hFatherDyn==so || latched) &&
        (oso_active_roster()&1) && !(oso_campaign_deaths()&1) &&
        primary->ucHitPoints && !oso_hero_terminal(main)) return NULL;
    if (oso_g20_supported(so)) return NULL; /* ground response belongs to the original rules */
    ray=HIE_fn_hGetSuperObjectObject(main);
    slope=st->otObjectPersonalType==118;
    name=fn_szFindPersonalTypeNameOfPersonalType(st->otObjectPersonalType);
    if (!name || strcmp(name,slope ? "YAL_BNT_ThePrune_I3" : "YAL_BNT_ThePrune_I4")) return NULL;
    for (j=0;j<sizeof fields/sizeof *fields;++j) {
        AI_tdstDsgVarInfo *f=v+fields[j][0];
        if (f->ulOffsetInDsgMem!=fields[j][1] || f->eDsgVarTypeId!=fields[j][2] || f->eSaveType)
            return NULL;
    }
    if (!(test=oso_plum_recoil(m,gate,ray,slope)) || !(seat=oso_plum_pilot(so,ray,latched,&pilot))) return NULL;
    /* A synchronous tree. Recompute skip distances after growing the If.
     * Copy indices after Then are original rule indices + 1. Never expose
     * a private cursor or store a seat across calls. */
    end=slope ? 82 : 77;
    memcpy(copy,test,6*sizeof *copy);
    memcpy(copy+6,gate+3,(end-4)*sizeof *copy);
    for (j=0;j<=end+1;++j) copy[j].uwNodeToSkip=0;
    copy[2].uParam.p_stEngObjValue=copy[12].uParam.p_stEngObjValue=
        copy[18].uParam.p_stEngObjValue=copy[29].uParam.p_stEngObjValue=pilot;
    oso_ai_observe(so,1,"PLUM_STEER_SEAT",(int)seat);
    fn_p_stIntelligenceEvalTreeEngine(so,copy,out);
    return gate+(end-2);
}
#endif
#endif
