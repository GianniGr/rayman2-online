#ifndef OSO_PLUM_EXPIRY_H
#define OSO_PLUM_EXPIRY_H
#ifdef RAYMAN2_REGRESS
/* GameEng.c. PC BNT_ThePrune, zero-based macros 17 and 1. Only the
 * distance reset is shared; other fades, P1 controls and kills stay native. */
typedef struct { unsigned char depth,type; long arg; } OsoPlumNode;
static const OsoPlumNode oso_plum_arm[]={
    {1,0,5},{2,1,0},{3,11,15},{3,1,7},{4,3,3},{5,23,0},{4,11,15},{1,0,8},
    {2,2,11},{3,11,15},{3,13,0},{2,2,11},{3,11,12},{3,12,1},{2,2,11},{3,11,13},
    {3,12,0},{2,2,11},{3,11,14},{3,12,650},{2,2,11},{3,11,21},{3,3,60},{0,8,0}
};
static const OsoPlumNode oso_plum_fade[]={
    {1,0,2},{2,12,1},{1,0,8},{2,2,11},{3,11,29},{3,3,61},{4,11,21},{2,0,0},
    {3,1,9},{4,11,29},{4,11,13},{2,0,8},{3,2,6},{4,11,29},{4,11,13},{3,0,0},
    {4,1,6},{5,11,29},{5,11,14},{3,0,8},{4,4,12},{5,2,1},{6,13,0x437f0000},
    {6,2,3},{7,2,2},{8,13,0x437f0000},{8,11,29},{7,11,14},{3,0,9},{4,0,0},
    {5,2,24},{6,23,0},{6,1,104},{7,0,11},{4,0,8},{5,2,11},{6,2,12},{7,23,0},
    {7,11,10},{6,12,1},{4,4,139},{5,0,11},{0,8,0}
};

static int oso_plum_program(AI_tdstMacro *macro,const OsoPlumNode *spec,tdstEngineObject *ray)
{
    AI_tdstNodeInterpret *n;
    if (!macro->p_stInitTree || !(n=macro->p_stInitTree->p_stNodeInterpret)) return 0;
    /* Skip distances are interpreter caches. PersoRef relocates to Ray. */
    for (;;n++,spec++) {
        if (n->ucDepth!=spec->depth || n->eType!=spec->type ||
            (n->eType==23 ? n->uParam.p_stEngObjValue!=ray : n->uParam.lValue!=spec->arg)) return 0;
        if (!spec->depth) return 1;
    }
}

/* R4..R8 begin with M17. M1 is the last command of If d12, in
 * R4r2/R5r3/R6r2/R7r1/R8r2. R7 has both calls in one rule. */
static int oso_plum_site(AI_tdstMind *m,AI_tdstNodeInterpret *call,AI_tdstNodeInterpret *tree,int arm)
{
    static const unsigned char rules[]={4,6,3,2,4},fade_rule[]={2,3,2,1,2};
    AI_tdstIntelligence *ai=m->p_stReflex;
    AI_tdstComport *table,*c;
    AI_tdstListOfMacro *list=m->p_stAIModel->p_stListOfMacro;
    AI_tdstMacro *mac;
    AI_tdstNodeInterpret *n;
    tdstEngineObject *ray=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor);
    unsigned j;
    if (!ray || !ai || ai!=g_p_stIntelligence ||
        ai->p_p_stScriptAI!=&m->p_stAIModel->p_stScriptAIReflex ||
        !(table=oso_mushroom_table(ai,8)) || (*ai->p_p_stScriptAI)->ulNbComport!=8 ||
        !list || list->ucNbMacro!=21 || !(mac=list->p_stMacro) ||
        call->eType!=39 || call->uParam.p_stMacro!=mac+(arm ? 17 : 1) ||
        !oso_plum_program(mac+17,oso_plum_arm,ray) || !oso_plum_program(mac+1,oso_plum_fade,ray) ||
        call->uParam.p_stMacro->p_stInitTree->p_stNodeInterpret!=tree) return 0;
    for (j=0;j<5;j++) if (ai->p_stCurrentComport==table+3+j) {
        c=table+3+j;
        if (g_ucNRule!=(arm ? 1 : fade_rule[j]) || c->p_stSchedule ||
            c->ucNbRules!=rules[j] || !c->p_stRules || !(n=c->p_stRules->p_stNodeInterpret) ||
            n->ucDepth!=1 || n->eType!=39 || n->uParam.p_stMacro!=mac+17) return 0;
        if (arm) return call==n;
        n=j==3 ? n+1 : c->p_stRules[g_ucNRule-1].p_stNodeInterpret;
        return n && n[0].ucDepth==1 && !n[0].eType && !n[0].uParam.lValue &&
            n[1].ucDepth==2 && n[1].eType==11 && n[1].uParam.lValue==12 &&
            n[2].ucDepth==1 && !n[2].eType && n[2].uParam.lValue==8 &&
            call==n+3 && call->ucDepth==2 && !n[4].ucDepth && n[4].eType==8;
    }
    return 0;
}

/* A generated fruit's d15 is copied from its generator's d2, not the
 * ALW_Prune template. Resolve the current allocation, never cache a slot. */
static float oso_plum_limit(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,int first)
{
    static const struct { int uid,limit; } sources[]={
        {19,19},{20,16},{23,22},{28,30},{67,18},{68,25},{73,18}
    };
    unsigned long rank;
    HIE_tdstSuperObject *gen;
    unsigned j;
    if (!(st->ucMiscFlags&GAM_C_Always)) {
        if (first) return 0;
        switch (st->otObjectPersonalType+1) {
        case 107: return 25;
        case 119: return 60;
        case 143: return 35;
        case 203: return 50;
        default: return 0;
        }
    }
    if (st->otObjectPersonalType<C_AlwaysObjectType) return 0;
    rank=st->otObjectPersonalType-C_AlwaysObjectType;
    if (rank>=g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
        so!=g_stAlways.d_stAlwaysSuperObject+rank || !g_stAlways.d_hAlwaysGenerator ||
        !(gen=g_stAlways.d_hAlwaysGenerator[rank]) || !(st=oso_std(gen)) || st->h_SuperObject!=gen ||
        (st->ucMiscFlags&GAM_C_Always) || st->otObjectFamilyType!=(first ? 10 : 14) ||
        st->otObjectModelType!=(first ? 18 : 23)) return 0;
    if (!first) return st->otObjectPersonalType==32 ? 25.0f : 0;
    for (j=0;j<sizeof sources/sizeof *sources;j++)
        if (st->otObjectPersonalType==sources[j].uid-1) return (float)sources[j].limit;
    return 0;
}

static unsigned oso_plum_passenger(HIE_tdstSuperObject *fruit)
{
    unsigned seat,live=oso_campaign_live(1)&~oso_fresh_clones();
    for (seat=2;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
        OsoPlumPresence slot;
        if (hero && oso_live_support(seat)==fruit && oso_plum_presence_read(seat,&slot) &&
            slot.actor==hero && !slot.reserved && slot.lease==oso_actor_generation(seat) &&
            oso_plum_private_mind(seat,hero,HIE_fn_hGetSuperObjectObject(hero)) &&
            oso_direct_connection(seat)) return seat;
    }
    return 0;
}

int oso_plum_expiry(HIE_tdstSuperObject *so,AI_tdstNodeInterpret *call,
                    AI_tdstNodeInterpret *tree,int sample)
{
    static const unsigned char fields[][3]={{12,140,0},{13,40,5},{14,44,5},{15,48,7},{21,80,5},{29,112,5}};
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m;
    AI_tdstDsgVarInfo *v;
    const char *level=g_stEngineStructure.szLevelName;
    char *buf,*initial;
    unsigned j,seat;
    unsigned long delay,duration,stamp;
    float limit,radius,cold;
    int first,arm;
    if ((*level!='P' && *level!='p') || !tree || tree->eType || tree->ucDepth!=1) return 0;
    arm=tree->uParam.lValue==5;
    if (arm ? (sample&15) : tree->uParam.lValue!=2) return 0;
    first=!_stricmp(level,"Plum_00");
    if ((!first && _stricmp(level,"Plum_10")) || !so || !(st=oso_std(so)) ||
        st->otObjectFamilyType!=(first ? 10 : 14) ||
        st->otObjectModelType!=(first ? 10 : 15) || st->h_SuperObject!=so ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
        !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix ||
        !fn_ucStandardGameGetPlatFormType(st) || oso_seat() || !oso_impact_online() ||
        !g_stEngineStructure.g_hMainActor || g_stEngineStructure.g_hNextMainActor ||
        g_stEngineStructure.xDemoMode || oso_life_wiped() || !(oso_active_roster()&14) ||
        !(limit=oso_plum_limit(so,st,first)) ||
        !(m=oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so))) || !(v=oso_bast_fields(m,143,34)) ||
        !(initial=m->p_stDsgMem->p_cDsgMemBufferInit) ||
        (buf=m->p_stDsgMem->p_cDsgMemBuffer)==initial || !oso_plum_site(m,call,tree,arm)) return 0;
    for (j=0;j<sizeof fields/sizeof *fields;j++) {
        AI_tdstDsgVarInfo *f=v+fields[j][0];
        if (f->ulOffsetInDsgMem!=fields[j][1] || f->eDsgVarTypeId!=fields[j][2] || f->eSaveType) return 0;
    }
    memcpy(&cold,initial+48,4);
    memcpy(&delay,buf+40,4);
    memcpy(&duration,buf+44,4);
    memcpy(&radius,buf+48,4);
    if (initial[140] || cold!=((st->ucMiscFlags&GAM_C_Always) ? 0 : limit) ||
        (arm ? (buf[140] || radius!=limit) : (buf[140]!=1 || radius!=0 || delay || duration!=650)) ||
        !(seat=oso_plum_passenger(so))) return 0;
    oso_ai_observe(so,g_ucNRule,arm ? "PLUM_DISTANCE_SEAT" : "PLUM_FADE_SEAT",(int)seat);
    if (arm) return 1;
    /* Already armed before boarding. Renew only M17's exact 0/650 fade
     * on M1's If2 sample. Native F61 sees zero and P12 restores opacity.
     * Once unsupported, M1 counts from the last real sample to P139. */
    stamp=GAM_g_ulAccumulatedTime;
    memcpy(buf+80,&stamp,4);
    return 0;
}
#endif
#endif
