/* GameEng.c after the director. Host queries and a draw-only guest copy.
 * The native guide, including its one-element idle allocation, stays live. */
#include "oso_guide_display.h"
#include "GAM/A3d.h"
#include "GAM/a3x_mem.h"
#include "GAM/Family.h"
#include "GAM/PlayAnim/PlayAnim.h"
#include "HIE/HieSpObj.h"
#include "AI/AI_Struc.h"
#include "PO/POStruc.h"
extern ACP_tdxBool bViewingInMirror;

typedef struct {
    long id;
    const char *name;
    int range,award,flags;
    MTH3D_tdstVector origin;
} OsoGuideSite;
static const OsoGuideSite oso_guide_sites[OSO_GUIDE_COUNT]={
    {54,"JCP_SDZ_MurfyAOJ_Iun",17,1176,14,{7.414404f,311.96536f,-6.992869f}},
    {79,"JCP_SDZ_MurfyAOJ_I1", 20,1175,78,{-12.473845f,291.51535f,-8.915973f}},
    {63,"DS1_SDZ_MurfyAOJ_I1", 10,1177,14,{27.174505f,190.54454f,-8.692521f}}
};

static int oso_guide_display_live(void)
{
    return g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        !g_stEngineStructure.xDemoMode && !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
        oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10");
}

static int oso_guide_row(const OsoEntity *e,const OsoGuideSite *site)
{
    double x=e->pos.xX-site->origin.xX,y=e->pos.xY-site->origin.xY,
           z=e->pos.xZ-site->origin.xZ;
    /* Reject remote warps. Allow the launch radius plus the lesson offset
     * and WORLD rounding. A partial or unrelated snapshot never gets here. */
    return e->id==site->id && !strcmp(e->family,"murfy") && !strcmp(e->model,"SDZ_MurfyAOJ") &&
        (e->flags&~GAM_C_UselessCulling)==site->flags && e->hp==3 && e->maximum==3 &&
        !e->interaction && !e->cast_pose && x*x+y*y+z*z<=(site->range+5)*(site->range+5);
}

static const unsigned char oso_guide_objects[14]={2,0,12,7,10,4,5,6,11,3,9,1,8,5};
static const unsigned char oso_guide_parent[14]={0,0,0,0,11,12,3,0,0,4,5,0,0,3};

/* Bound the native loops and indirect indexes before either display call.
 * The stack fingerprint separately checks the actual key and pivot data. */
static int oso_guide_layout(void)
{
    const tdstA3dGENERAL *g=p_stA3dGeneral+388;
    unsigned seen=1;
    if (g->uwNumberOfChannels!=14 || g->uwNumberOfFrames!=8 || g->uwStartFrame ||
        g->uwNumberOfMorphData || g->uwNumOfFirstChannel!=3294 || g->uwNumOfFirstOnlyFrame!=10552) return 0;
    for (unsigned i=0;i<13;i++) {
        const tdstCouple *link=p_stHierarchies+1345+i;
        if (link->wChild>=14 || (seen&(1u<<link->wChild)) ||
            link->wFather!=oso_guide_parent[link->wChild]) return 0;
        seen|=1u<<link->wChild;
    }
    for (unsigned i=0;i<8;i++) {
        const tdstOnlyFrame *f=p_stOnlyFrames+10552+i;
        if (f->uwNumOfAngularSpeedQuat!=SEB_Invalid || f->uwNumOfSpeedVector!=SEB_Invalid ||
            f->uwHierarchyNbCouples!=13 || f->uwNumOfFirstHierarchyCouple!=1345 || f->uwNumOfSavedFrame) return 0;
    }
    for (unsigned i=0;i<14;i++) {
        const tdstA3dChannel *c=p_stChannels+3294+i;
        unsigned ntto=p_stFrames[22658+i].uwNumOfNTTO;
        if (c->uwChannelNumber!=i || c->uwNumOfFirstFrame!=22658+i || c->uwNumOfLocalPivotPos!=31293 ||
            c->ulNumOfFirstFrameKF!=99151+8*i || ntto<11784 || ntto>11796 ||
            (p_stNTTO[ntto].uwTypeOfObject&255)!=TE_GraphicObject ||
            p_stNTTO[ntto].ucNumberInTable!=oso_guide_objects[i] || p_stNTTO[ntto].ucTransparency!=255) return 0;
        for (unsigned j=0;j<8;j++) {
            int k=p_stFramesKF[99151+8*i+j];
            if (k<32179 || k>32212) return 0;
        }
    }
    for (unsigned i=32179;i<=32212;i++) {
        const tdstKeyFrame *k=p_stKeyFrames+i;
        if (k->uwFrameNumber>=8 || (i==32212 && !(k->uwMask&SEB_xMaskLastKey)) ||
            k->uwNumOfQuatOri<22575 || k->uwNumOfQuatOri>22598 ||
            k->uwNumOfQuatSca<22575 || k->uwNumOfQuatSca>22598 ||
            k->uwNumOfScaleValues<31293 || k->uwNumOfScaleValues>31315 ||
            k->uwNumOfPosition<31293 || k->uwNumOfPosition>31315) return 0;
    }
    return 1;
}

/* Compare only immutable, pointer-free PC stack slices. The level loader
 * uses these very indices; none come from the network. The fingerprint is
 * a build/asset drift check. See check.py for all eight native frame maps. */
static int oso_guide_geometry(void)
{
    static const unsigned first[]={388,31293,22575,1345,11784,10552,3294,22658,99151,32179};
    static const unsigned count[]={1,23,24,13,13,8,14,14,112,34};
    static const unsigned stride[]={56,12,8,4,6,10,16,2,4,36};
    const void *base[]={p_stA3dGeneral,p_stSpeedVectors,p_stAngularSpeedQuats,p_stHierarchies,
        p_stNTTO,p_stOnlyFrames,p_stChannels,p_stFrames,p_stFramesKF,p_stKeyFrames};
    uint32_t tag=2166136261u;
    if (sizeof(void *)!=4 || sizeof(tdstA3dGENERAL)!=56 || sizeof(tdstKeyFrame)!=36 ||
        sizeof(tdstA3dChannel)!=16 || sizeof(tdstNTTO)!=6 || sizeof(tdstOnlyFrame)!=10 ||
        sizeof(tdstCouple)!=4 || sizeof(MTH3D_tdstVector)!=12 || sizeof(tdstA3dFrame)!=2)
        return 0;
    for (unsigned i=0;i<10;i++) {
        const unsigned char *p=base[i];
        if (!p || tdstStacks[i].ulResetPos>first[i] ||
            tdstStacks[i].ulStackPos<first[i]+count[i] ||
            tdstStacks[i].ulStackPos>tdstStacks[i].ulMaxPos) return 0;
        p+=first[i]*stride[i];
        for (unsigned j=0;j<count[i]*stride[i];j++) tag=(tag^p[j])*16777619u;
    }
    /* Check the empty idle independently. It has no module to repurpose. */
    return tag==0xa27f91d7u && oso_guide_layout() && tdstStacks[eStackA3dGENERAL].ulStackPos>392 &&
        tdstStacks[eStackChannels].ulStackPos>3350 && tdstStacks[eStackOnlyFrames].ulStackPos>10588 &&
        tdstStacks[eStackFrames].ulStackPos>22826 && tdstStacks[eStackNTTO].ulStackPos>11846 &&
        p_stA3dGeneral[392].uwNumberOfChannels==1 && p_stA3dGeneral[392].uwNumberOfFrames==1 &&
        !p_stA3dGeneral[392].uwStartFrame && !p_stA3dGeneral[392].uwNumberOfMorphData &&
        p_stA3dGeneral[392].uwNumOfFirstChannel==3350 && p_stA3dGeneral[392].uwNumOfFirstOnlyFrame==10588 &&
        !p_stOnlyFrames[10588].uwHierarchyNbCouples && !p_stOnlyFrames[10588].uwNumOfSavedFrame &&
        !p_stChannels[3350].uwChannelNumber && p_stChannels[3350].uwNumOfFirstFrame==22826 &&
        p_stFrames[22826].uwNumOfNTTO==11846 && p_stNTTO[11846].uwTypeOfObject==TE_EmptyObject;
}

typedef struct {
    const char *level,*personal,*familyName,*modelName;
    unsigned id,family,model,states[6],first[10],count[10],tag;
    OsoPoseClip samples[3];
} P956Profile;
static const P956Profile p956_profiles[]={
    {"Bast_20","DS1_Aide_Murfy_Straff","murfy","SDZ_MurfyAOJ",115,39,58,{430,430,431,432,433,434},{430,32848,23841,1728,10865,10078,3792,19457,101040,36358},{5,120,120,51,63,37,57,169,505,183},0xd2179abfu,{{0,430,8,25,14,0},{2,431,16,25,14,0},{3,432,6,25,14,0}}},
    {"Learn_60","OLP_Murfy","murfy","SDZ_MurfyAOJ",49,20,26,{384,384,385,386,387,388},{384,29438,22205,1721,10331,8144,3642,17741,86610,31278},{5,120,120,51,63,37,57,169,505,183},0x93cc2fbau,{{0,384,8,25,14,0},{2,385,16,25,14,0},{3,386,6,25,14,0}}},
    {"Plum_00","YAL_SDZ_MurfyAOJ_I1","murfy","SDZ_MurfyAOJ",114,31,41,{438,438,439,440,441,442},{438,35160,28059,1960,11521,9904,4083,19909,99256,37368},{5,120,120,51,63,37,57,169,505,183},0xb4d991c5u,{{0,438,8,25,14,0},{2,439,16,25,14,0},{3,440,6,25,14,0}}},
    {"Rodeo_10","OLP_murfy_aide_missile","murfy","SDZ_MurfyAOJ",43,27,37,{415,415,416,417,418,419},{415,31513,23652,1780,10607,9458,3777,22441,95331,35446},{5,120,120,51,63,37,57,169,505,183},0x7248182du,{{0,415,8,25,14,0},{2,416,16,25,14,0},{3,417,6,25,14,0}}},
    {"Water_10","DS1_SDZ_MurfyAOJ_bleu","murfy","SDZ_MurfyAOJ",91,30,41,{390,390,391,392,393,394},{390,30193,21357,1599,10770,8134,3551,18117,84015,30991},{5,120,120,51,63,37,57,169,505,183},0xab08a844u,{{0,390,8,25,14,0},{2,391,16,25,14,0},{3,392,6,25,14,0}}},
    {"Water_10","DS1_SDZ_MurfyAOJ_red","murfy","SDZ_MurfyAOJ",92,30,41,{390,390,391,392,393,394},{390,30193,21357,1599,10770,8134,3551,18117,84015,30991},{5,120,120,51,63,37,57,169,505,183},0xab08a844u,{{0,390,8,25,14,0},{2,391,16,25,14,0},{3,392,6,25,14,0}}},
    {"Water_20","MIC_MurfyAOJ","murfy","SDZ_MurfyAOJ",56,21,27,{332,332,333,334,335,336},{332,29435,19144,1102,12640,8171,2768,18723,82995,29295},{5,120,120,51,63,37,57,169,505,183},0x16b9c909u,{{0,332,8,25,14,0},{2,333,16,25,14,0},{3,334,6,25,14,0}}},
    {"Whale_05","XAP_SDZ_Murfy","murfy","SDZ_MurfyAOJ",48,26,35,{361,361,362,363,364,365},{361,28005,19418,1203,10150,8170,2970,22544,74116,29611},{5,120,120,51,63,37,57,169,505,183},0x3b55a022u,{{0,361,8,25,14,0},{2,362,16,25,14,0},{3,363,6,25,14,0}}},
};

static const P956Profile *p963_profile(unsigned id)
{
    for (unsigned i=0;i<8;i++) {
        const P956Profile *p=p956_profiles+i;
        if ((!id || p->id==id) && oso_director_map_equal(g_stEngineStructure.szLevelName,p->level))
            return p;
    }
    return NULL;
}

static const OsoPoseSite *p963_site(const P956Profile *p)
{
    unsigned index=98+(unsigned)(p-p956_profiles);
    if (index>=OSO_POSE_SITES) return NULL;
    const OsoPoseSite *s=oso_pose_sites+index;
    return s->kind==OSO_AP_GUIDE && s->uid==p->id && s->fid==p->family && s->mid==p->model &&
        !strcmp(s->level,p->level) && !strcmp(s->family,p->familyName) &&
        !strcmp(s->model,p->modelName) ? s : NULL;
}

static const OsoPoseClip *p963_clip(const P956Profile *p,unsigned id,unsigned number)
{
    for (unsigned i=0;i<3;i++) {
        const OsoPoseClip *c=p->samples+i;
        if (c->id==id && number && number<=c->frames) return c;
    }
    return NULL;
}

static int p660_geometry(const P956Profile *profile)
{
    const unsigned *first=profile->first,*count=profile->count;
    static const unsigned stride[]={56,12,8,4,6,10,16,2,4,36};
    const void *base[]={p_stA3dGeneral,p_stSpeedVectors,p_stAngularSpeedQuats,p_stHierarchies,
        p_stNTTO,p_stOnlyFrames,p_stChannels,p_stFrames,p_stFramesKF,p_stKeyFrames};
    uint32_t tag=2166136261u;
    if (sizeof(void *)!=4 || sizeof(tdstA3dGENERAL)!=56 || sizeof(tdstKeyFrame)!=36 ||
        sizeof(tdstA3dChannel)!=16 || sizeof(tdstNTTO)!=6 || sizeof(tdstOnlyFrame)!=10 ||
        sizeof(tdstCouple)!=4 || sizeof(MTH3D_tdstVector)!=12 || sizeof(tdstA3dFrame)!=2)
        return 0;
    for (unsigned i=0;i<10;i++) {
        const unsigned char *p=base[i];
        if (!p || tdstStacks[i].ulResetPos>first[i] ||
            tdstStacks[i].ulStackPos<first[i]+count[i] ||
            tdstStacks[i].ulStackPos>tdstStacks[i].ulMaxPos) return 0;
        p+=first[i]*stride[i];
        for (unsigned j=0;j<count[i]*stride[i];j++) tag=(tag^p[j])*16777619u;
    }
    return tag==profile->tag;
}

static int p660_empty(unsigned clip,unsigned frame,unsigned channel)
{
    static const unsigned mask[]={0,0,0,8192,8256,64};
    return p963_profile(0) && clip==p963_profile(0)->states[3] && frame<6 && (mask[frame]&(1u<<channel));
}

/* Both actions use the very same 388. Only the first is launched by I2.
 * Five physical objects have negative custom zoom: they need real child
 * matrices with the native backface handling, not a flattened table. */
static int oso_guide_assets(MS_tdxHandleTo3dData d,tdxHandleToState state[6],const P956Profile *profile)
{
    static const unsigned ids[]={388,388,389,390,391,392},lengths[]={8,8,16,6,6,1};
    static const unsigned mirrored[]={1,3,4,6,0};
    tdxHandleToObjectsTablesList table;
    if (!d || !d->h_Family || d->h_Family->otObjectFamilyType!=(profile ? profile->family : 23) ||
        d->ulNumberOfChannels!=14 || d->h_Family->ulNumberOfChannels!=14 ||
        LST2_M_StaticGetNumberOfElements(&d->h_Family->hForStateArray)!=6 ||
        !(table=d->h_CurrentObjectsTable) || table!=d->h_InitialObjectsTable ||
        table!=d->h_Family->h_DefaultObjectsTable || table->wNumberOfElement!=13 ||
        !table->d_stObjectsTable || !d->stFrame3d.p_stArrayOfElts3d ||
        !d->hArrayOfChannels || !d->hFirstActiveChannel) return 0;
    /* OTI_AlwaysCreated installs a list even on actors without morphs. */
    if (d->hMorphChannelList && (LST2_M_DynamicGetNumberOfElements(d->hMorphChannelList) ||
        LST2_M_DynamicGetFirstElement(d->hMorphChannelList) ||
        LST2_M_DynamicGetLastElement(d->hMorphChannelList))) return 0;
    for (int i=0;i<13;i++) {
        tdstObjectsTableElement *e=table->d_stObjectsTable+i;
        const MTH3D_tdstVector *z=e->p_stCustomZoom;
        const PO_tdstPhysicalObject *po=e->h_Target;
        if (!po || e->uwChannelNumber!=255 || e->wTypeOfTarget!=C_wTdO_PhysicalObject ||
            !po->_hVisualSet || !po->_hBoundingVolume ||
            (i<8 ? z!=NULL : !z || z->xX!=(i==9 ? 1.f : -1.f) ||
                z->xY!=(i==9 ? -1.f : 1.f) || z->xZ!=1.f)) return 0;
        for (int j=0;j<i;j++) {
            const PO_tdstPhysicalObject *prev=table->d_stObjectsTable[j].h_Target;
            if (po==prev || (po->_hVisualSet==prev->_hVisualSet)!=(i>=8 && mirrored[i-8]==(unsigned)j))
                return 0;
        }
    }
    for (int i=0;i<6;i++) {
        tdstAnim3d *a;
        state[i]=i ? LST2_M_StaticGetNextElement(state[i-1]) :
                     LST2_M_StaticGetFirstElement(&d->h_Family->hForStateArray);
        if (!state[i] || !(a=state[i]->p_stAnim) || a->uwNumOfA3dGENERAL!=(profile ? profile->states[i] : ids[i]) ||
            a->uwNumberOfFrames!=lengths[i] || a->ucMaxNumberOfElements!=(i==5 ? 1 : 14) ||
            a->ucFrameRate!=(i==5 ? 30 : 25) || state[i]->scSpeedAnim!=a->ucFrameRate ||
            a->stOffsetMatrix.xX || a->stOffsetMatrix.xY || a->stOffsetMatrix.xZ || a->d_stMorphDataArray ||
            a->ucNumberOfEvents || a->d_stAnimEvent) return 0;
    }
    return !LST2_M_StaticGetNextElement(state[5]) && state[5]==d->h_InitialState &&
        state[0]->p_stAnim==state[1]->p_stAnim && state[0]->h_NextState==state[0] &&
        state[1]->h_NextState==state[1] && !state[2]->h_NextState &&
        state[3]->h_NextState==state[1] && state[4]->h_NextState==state[2] &&
        state[5]->h_NextState==state[5] && (profile ? p660_geometry(profile) : oso_guide_geometry());
}

/* PC depth, type and immediate operands. Skip the interpreter's skip cache
 * and relocated values; compare the relevant live references below. */
static int oso_guide_tree(const AI_tdstNodeInterpret *nodes,unsigned end,uint32_t expected)
{
    uint32_t tag=2166136261u;
    for (unsigned i=0;i<=end;i++) {
        const AI_tdstNodeInterpret *n=nodes+i;
        const unsigned char *operand=(const unsigned char *)&n->uParam;
        if ((n->eType==E_ti_EndTree)!=(i==end)) return 0;
        tag=(tag^n->ucDepth)*16777619u;
        tag=(tag^n->eType)*16777619u;
        if (n->eType<=E_ti_Real)
            for (int j=0;j<4;j++) tag=(tag^operand[j])*16777619u;
    }
    return tag==expected;
}

/* Inspect the relocated program, never interpreter globals (this is not
 * an AI callback). I11 increments d34 before I4 draws the following page.
 * That redraw is still covered by the preceding token. */
static int oso_guide_script(HIE_tdstSuperObject *so,int slot,unsigned page,
                            tdxHandleToState state[6],int host)
{
    static const unsigned char rules[]={2,2,3,2,2,1,1,3,1,2,1};
    const OsoGuideSite *site=oso_guide_sites+slot;
    AI_tdstMind *m;
    AI_tdstIntelligence *r;
    AI_tdstScriptAI *table;
    AI_tdstComport *c,*ref;
    AI_tdstNodeInterpret *poll,*held,*prompt,*redraw;
    HIE_tdstSuperObject *ray=g_stEngineStructure.g_hMainActor;
    MS_tdxHandleToStandardGame hero=oso_std(ray);
    unsigned text[12],cursor=1;
    const char *field;
    if (host) {
        cursor=page;
        if (!(m=oso_ly_mind(so,11,42,675,4,11))) {
            if (page>=oso_guides[slot].pages || !(m=oso_ly_mind(so,11,42,675,11,4))) return 0;
            ++cursor;
        }
    } else if (!(m=oso_ly_mind(so,11,42,675,1,2))) return 0;
    if (!hero || hero->h_SuperObject!=ray || hero->otObjectPersonalType ||
        hero->otObjectFamilyType || hero->otObjectModelType || !m->p_stAIModel ||
        m->p_stAIModel->p_stScriptAIIntell!=*m->p_stIntelligence->p_p_stScriptAI ||
        m->p_stAIModel->p_stDsgVar!=*m->p_stDsgMem->p_p_stDsgVar ||
        !oso_ly_value(m,0,674,eDsgVarType_0To255,oso_guides[slot].pages) ||
        !oso_ly_value(m,3,96,eDsgVarType_Integer,site->range) ||
        !oso_ly_value(m,19,336,eDsgVarType_Integer,site->award) ||
        !oso_ly_value(m,34,668,eDsgVarType_0To255,cursor) ||
        !(field=oso_poloc_field(m,1,eDsgVarType_TextArray,sizeof text)) ||
        field!=m->p_stDsgMem->p_cDsgMemBuffer) return 0;
    memcpy(text,field,sizeof text);
    if (text[0]!=14 || text[1]!=10 || oso_guides[slot].pages>10) return 0;
    for (unsigned i=0;i<oso_guides[slot].pages;i++)
        if (text[2+i]!=oso_guides[slot].first+i) return 0;
    c=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    if (!(r=m->p_stReflex) || !r->p_p_stScriptAI || !(table=*r->p_p_stScriptAI) ||
        table!=m->p_stAIModel->p_stScriptAIReflex || table->ulNbComport!=4 ||
        !(ref=table->p_stComport) || r->p_stCurrentSchedule ||
        r->p_stCurrentComport!=ref+(host ? 2 : 3) || r->p_stPrevComport!=ref+(host ? 1 : 0) ||
        ref[0].ucNbRules!=1 || ref[1].ucNbRules!=1 || ref[2].ucNbRules!=1 || ref[3].ucNbRules) return 0;
    for (int i=0;i<11;i++) if (c[i].ucNbRules!=rules[i] || !c[i].p_stRules) return 0;
    if (!(poll=AI_M_GetNodeInterpret(c[1].p_stRules+1)) ||
        !(held=AI_M_GetNodeInterpret(c[3].p_stRules)) ||
        !(redraw=AI_M_GetNodeInterpret(c[3].p_stRules+1)) ||
        !(prompt=AI_M_GetNodeInterpret(c[10].p_stRules)) ||
        !oso_guide_tree(poll,477,0x126be189u) || !oso_guide_tree(held,17,0xc7d8af5au) ||
        !oso_guide_tree(redraw,58,0xc13ae408u) || !oso_guide_tree(prompt,76,0xecf3e182u)) return 0;
    return poll[5].eType==E_ti_Condition && poll[5].uId.eCondId==eCond_Lesser &&
        poll[6].eType==E_ti_Function && poll[6].uId.eFuncId==eFunc_DistanceToPerso &&
        poll[7].eType==E_ti_PersoRef && poll[7].uParam.p_stEngObjValue==HIE_fn_hGetSuperObjectObject(ray) &&
        poll[8].eType==E_ti_DsgVarRef && poll[8].uParam.lValue==3 &&
        poll[10].eType==E_ti_PersoRef && poll[10].uParam.p_stEngObjValue==poll[7].uParam.p_stEngObjValue &&
        poll[11].eType==E_ti_Condition && poll[11].uId.eCondId==27 &&
        poll[470].eType==E_ti_Procedure && poll[470].uId.eProcedureId==eProc_ChangeAction &&
        poll[471].eType==E_ti_ActionRef && poll[471].uParam.tdxstHandleToState==state[0] &&
        poll[475].eType==E_ti_ComportRef && poll[475].uParam.pComport==c+2 &&
        poll[476].eType==E_ti_ComportRef && poll[476].uParam.pComport==ref+1 &&
        held[2].eType==E_ti_Condition && held[2].uId.eCondId==44 && held[3].eType==E_ti_Button &&
        prompt[2].eType==E_ti_Condition && prompt[2].uId.eCondId==45 && prompt[3].eType==E_ti_Button &&
        held[3].uId.hInputAction && held[3].uId.hInputAction==prompt[3].uId.hInputAction &&
        redraw[57].eType==E_ti_ComportRef && redraw[57].uParam.pComport==c+10 &&
        prompt[15].eType==E_ti_DsgVarRef && prompt[15].uParam.lValue==34 &&
        prompt[19].eType==E_ti_DsgVarRef && prompt[19].uParam.lValue==34 &&
        prompt[20].eType==E_ti_DsgVarRef && !prompt[20].uParam.lValue &&
        prompt[37].eType==E_ti_ActionRef && prompt[37].uParam.tdxstHandleToState==state[2] &&
        prompt[38].eType==E_ti_Procedure && prompt[38].uId.eProcedureId==eProc_ChangeAction &&
        prompt[39].eType==E_ti_ActionRef && prompt[39].uParam.tdxstHandleToState==state[1] &&
        prompt[53].eType==E_ti_ComportRef && prompt[53].uParam.pComport==c+4 &&
        prompt[54].eType==E_ti_ComportRef && prompt[54].uParam.pComport==ref &&
        prompt[75].eType==E_ti_ComportRef && prompt[75].uParam.pComport==c+3;
}

static int oso_guide_near(const MTH3D_tdstVector *p,const MTH3D_tdstVector *q)
{
    return fabs(p->xX-q->xX)<.001 && fabs(p->xY-q->xY)<.001 && fabs(p->xZ-q->xZ)<.001;
}

static tdstAnim3d *oso_guide_native(HIE_tdstSuperObject *so,int slot,unsigned page,int host)
{
    const OsoGuideSite *site=oso_guide_sites+slot;
    MS_tdxHandleToStandardGame st=oso_std(so);
    MS_tdxHandleTo3dData d;
    tdxHandleToState state[6];
    tdstAChannel *ch;
    POS_tdstCompletePosition *m;
    short basis[6];
    if (!st || site->id!=oso_guides[slot].actor || so!=oso_ly_find(site->id,23,32,site->name) ||
        so->hFatherDyn!=gp_stDynamicWorld || st->ucPlatFormType ||
        (st->ucMiscFlags&~GAM_C_UselessCulling)!=site->flags ||
        st->ucHitPoints!=3 || st->ucHitPointsMax!=3 ||
        (st->ulCustomBits&(GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitActorHasShadow|GAM_C_CustBitNeedModuleMatrices)) ||
        (so->ulFlags&(HIE_C_Flag_ulHidden|HIE_C_Flag_Superimposed|HIE_C_Flag_ulNoTransformationMatrix)) ||
        !so->hLocalMatrix || !(m=so->hGlobalMatrix) || m->ulType<POS_C_ulTranslationMatrixFlag ||
        m->ulType>POS_C_ulCompleteMatrixFlag || !oso_read_basis(m,basis) ||
        !oso_guide_near(&m->stTransformMatrix.stCol_0,&m->stRotationMatrix.stCol_0) ||
        !oso_guide_near(&m->stTransformMatrix.stCol_1,&m->stRotationMatrix.stCol_1) ||
        !oso_guide_near(&m->stTransformMatrix.stCol_2,&m->stRotationMatrix.stCol_2) ||
        !(d=M_GetMSHandle(so,3dData)) ||
        !oso_guide_assets(d,state,0) || !so->hBoundingVolume || so->hBoundingVolume!=d->h_Family->hBoundingSphere ||
        !oso_guide_script(so,slot,page,state,host) ||
        d->ucFlagModifState || d->ucFlagEndState || d->uwForcedFrame ||
        d->h_CurrentState!=state[host ? 0 : 5] || d->h_WantedState!=d->h_CurrentState ||
        d->h_FirstStateOfAction!=d->h_CurrentState ||
        d->stFrame3d.p_stAnim!=d->h_CurrentState->p_stAnim ||
        d->wSizeOfArrayOfElts3d!=(host ? 14 : 1) ||
        so->lNumberOfElementsDyn!=1 || !(ch=d->hFirstActiveChannel) || ch!=d->hArrayOfChannels ||
        !ch->hSupObject || ch->hSupObject!=so->hFirstElementDyn || ch->hSupObject!=so->hLastElementDyn ||
        ch->hSupObject->hFatherDyn!=so || ch->hZoomSupObject || !ch->bActiveChannel ||
        ch->bControlledChannel || ch->p_stFatherChannel) return NULL;
    if (host) {
        if (d->stFrame3d.uwFrameNumber>=8 || !d->stFrame3d.ucMatrixUpdated ||
            d->wCurrentHieNbCouples!=13 || d->p_stCurrentHieCouples!=p_stHierarchies+1345 ||
            d->stFrame3d.stHierarchy.ulNbOfCouples!=13 ||
            d->stFrame3d.stHierarchy.d_stCouples!=p_stHierarchies+1345) return NULL;
    } else {
        /* EndOfAnim can be set on the self-loop; its displayed frame is
         * still zero. Do not treat this as a request to advance the player. */
        if (!oso_guide_near(&m->stTranslationVector,&site->origin) ||
            d->uwCurrentFrame || d->stFrame3d.uwFrameNumber || ch->p_stNextActiveChannel ||
            d->wCurrentHieNbCouples || d->p_stCurrentHieCouples ||
            d->stFrame3d.stHierarchy.ulNbOfCouples || d->stFrame3d.stHierarchy.d_stCouples ||
            ch->hSupObject->lNumberOfElementsDyn || ch->hSupObject->hLinkedObject.p_Void ||
            ch->hSupObject->ulTypeOfLinkedObject!=HIE_C_ulSuperObject ||
            !d->stFrame3d.p_stArrayOfElts3d[0].bf1ActiveStatus ||
            d->stFrame3d.p_stArrayOfElts3d[0].ucChannelNumber ||
            d->stFrame3d.p_stArrayOfElts3d[0].eTypeOfElement!=TE_EmptyObject) return NULL;
        for (int i=1;i<14;i++) if (ch[i].hSupObject || ch[i].hZoomSupObject ||
            ch[i].bControlledChannel || !ch[i].bActiveChannel) return NULL;
    }
    return state[0]->p_stAnim;
}

/* The native 388 frame has one root and thirteen parent links. Check
 * actual modules too, so a stale clip pointer cannot certify a pose. */
static int oso_guide_modules(MS_tdxHandleTo3dData d)
{
    tdstAChannel *c=d->hArrayOfChannels;
    unsigned frame=d->stFrame3d.uwFrameNumber;
    unsigned clip=d->stFrame3d.p_stAnim->uwNumOfA3dGENERAL;
    const P956Profile *p=p963_profile(0);
    if (p ? !p963_clip(p,clip,frame+1) :
        (!oso_director_map_equal(g_stEngineStructure.szLevelName,"Learn_10") || clip!=388 || frame>=8))
        return 0;
    for (unsigned i=0;i<14;i++) {
        unsigned index=oso_guide_objects[i];
        tdstElement3d *e=d->stFrame3d.p_stArrayOfElts3d+i;
        HIE_tdstSuperObject *module=c[i].hSupObject;
        if (!module || !module->hLocalMatrix || HIE_fn_SO_bIsHidden(module) ||
            !c[i].bActiveChannel || c[i].bControlledChannel ||
            c[i].p_stNextActiveChannel!=(i==13 ? NULL : c+i+1) ||
            (i && (c[i].p_stFatherChannel!=c+oso_guide_parent[i] ||
                   module->hFatherDyn!=c[oso_guide_parent[i]].hSupObject)) ||
            e->ucChannelNumber!=i) return 0;
        if (p660_empty(clip,frame,i)) {
            if (e->eTypeOfElement!=TE_EmptyObject || c[i].hZoomSupObject ||
                module->ulTypeOfLinkedObject!=HIE_C_ulSuperObject || module->hLinkedObject.p_Void) return 0;
            continue;
        }
        if (e->eTypeOfElement!=TE_GraphicObject ||
            !e->bf1ActiveStatus || e->wElement!=index || e->ucTransparency!=255) return 0;
        if (index>=8) {
            const POS_tdstCompletePosition *zoom;
            const MTH3D_tdstVector *scale=d->h_CurrentObjectsTable->d_stObjectsTable[index].p_stCustomZoom;
            if (module->ulTypeOfLinkedObject!=HIE_C_ulSuperObject || module->hLinkedObject.p_Void ||
                !c[i].hZoomSupObject || c[i].hZoomSupObject->hFatherDyn!=module ||
                !(zoom=c[i].hZoomSupObject->hLocalMatrix) || zoom->ulType!=POS_C_ulCompleteMatrixFlag ||
                zoom->stTransformMatrix.stCol_0.xX!=scale->xX ||
                zoom->stTransformMatrix.stCol_1.xY!=scale->xY ||
                zoom->stTransformMatrix.stCol_2.xZ!=scale->xZ ||
                (c[i].hZoomSupObject->lDrawModeMask&GLI_C_lNotInvertBackfaces)) return 0;
            module=c[i].hZoomSupObject;
        } else if (c[i].hZoomSupObject) return 0;
        if (module->ulTypeOfLinkedObject!=HIE_C_ulPO || !module->hLocalMatrix ||
            HIE_fn_SO_bIsHidden(module) ||
            module->hLinkedObject.p_Void!=d->h_CurrentObjectsTable->d_stObjectsTable[index].h_Target)
            return 0;
    }
    if (p) return 1;
    /* Channel 2 has eight distinct Z rotations, one key at each frame.
     * Verify the displayed matrix against that key. Never infer a frame
     * from the matrix. See a3x_int.c ExpandQuat and QuatToMatrix. */
    {
        const tdstKeyFrame *key=p_stKeyFrames+p_stFramesKF[99151+16+frame];
        const short *q=p_stAngularSpeedQuats+4*key->uwNumOfQuatOri;
        const POS_tdstCompletePosition *m=c[2].hSupObject->hLocalMatrix;
        double z=q[2]/32767.,w=q[3]/32767.;
        return key->uwFrameNumber==frame && !q[0] && !q[1] &&
            fabs(m->stRotationMatrix.stCol_0.xX-(1.-2.*z*z))<.00001 &&
            fabs(m->stRotationMatrix.stCol_1.xY-(1.-2.*z*z))<.00001 &&
            fabs(m->stRotationMatrix.stCol_2.xZ-1.)<.00001 &&
            fabs(m->stRotationMatrix.stCol_0.xY+2.*z*w)<.00001 &&
            fabs(m->stRotationMatrix.stCol_1.xX-2.*z*w)<.00001;
    }
}

/* Called at serialization, with the rows of this exact complete WORLD.
 * No scene token, native frame clock or logical cursor is a pose. */
static int oso_guide_display_sample(OsoGuideDisplay *out,unsigned long tick,
                                    const OsoEntity *rows,int count,int partial)
{
    unsigned long token=oso_scene_id();
    int slot=oso_guide_token_slot(token);
    unsigned active=oso_active_roster()&15u;
    HIE_tdstSuperObject *so=oso_guide;
    MS_tdxHandleTo3dData d;
    const OsoEntity *row=NULL;
    OsoGuideDisplay f={0};
    if (!out || !tick || !rows || partial || count<1 || count>OSO_ENTITY_CAP ||
        slot<0 || !so || !oso_guide_display_live() || !oso_director_host() ||
        !oso_visit_started || oso_cut!=token || oso_guide_page!=oso_page_number(token) ||
        oso_outer || oso_cut_group || oso_entry_actor || oso_final_group ||
        /* oso_life_wiped() can initialize/reset life state. Read only. */
        oso_stage==OSO_ENCOUNTER_DEFEATED || !(active&~oso_life.dead) || oso_encounter_waiting() ||
        !oso_guide_native(so,slot,oso_guide_page,1)) return 0;
    for (int i=0;i<count;i++) if (rows[i].id==oso_guides[slot].actor) {
        if (row) return 0;
        row=rows+i;
    }
    d=M_GetMSHandle(so,3dData);
    if (!row || !oso_guide_row(row,oso_guide_sites+slot) ||
        row->flags!=oso_std(so)->ucMiscFlags ||
        !oso_guide_near(&row->pos,POS_fn_p_stGetTranslationVector(so->hGlobalMatrix)) ||
        !oso_read_basis(so->hGlobalMatrix,f.axes) || !oso_guide_modules(d)) return 0;
    f.tick=tick;
    f.token=token;
    f.actor=(uint32_t)row->id;
    f.pose=((unsigned)d->stFrame3d.p_stAnim->uwNumOfA3dGENERAL<<16) |
           (d->stFrame3d.uwFrameNumber+1u);
    *out=f;
    return 1;
}

static void oso_guide_display_publish(FILE *out,unsigned long tick,const OsoEntity *rows,int count)
{
    OsoGuideDisplay f;
    if (oso_guide && oso_guide_display_sample(&f,tick,rows,count,0))
        oso_guide_display_put(out,&f);
}

/* Bound the copy to the main sector traversal. It owns all mutable display
 * storage, including StandardGame (culling), the root and every zoom child.
 * No registration in the actor, sector, blend, physics or PLA heaps. */
typedef struct {
    HIE_tdstSuperObject root,parts[19];
    tdstEngineObject object;
    struct tdstStandardGame_ st;
    tdst3dData data;
    tdstElement3d elements[14];
    tdstAChannel channels[14];
    POS_tdstCompletePosition local[20],global[20];
} OsoGuideDraw;

static int oso_guide_build(OsoGuideDraw *draw,HIE_tdstSuperObject *so,tdstAnim3d *clip,
                           unsigned short frame,MTH3D_tdstVector *pos,const double v[9])
{
    HIE_tdstSuperObject *root=&draw->root;
    tdst3dData *d=&draw->data;
    MTH3D_tdstVector basis[3];
    int zoom=14;
    memset(draw,0,sizeof *draw);
    *root=*so;
    root->hFirstElementDyn=root->hLastElementDyn=NULL;
    root->lNumberOfElementsDyn=0;
    root->hPrevBrotherDyn=root->hNextBrotherDyn=NULL;
    root->hLinkedObject.p_stCharacter=&draw->object;
    draw->object.h_3dData=d;
    draw->object.h_StandardGame=&draw->st;
    draw->st=*oso_std(so);
    draw->st.h_SuperObject=root;
    root->hLocalMatrix=draw->local;
    root->hGlobalMatrix=draw->global;
    for (int i=0;i<3;i++)
        basis[i]=(MTH3D_tdstVector){(float)v[i*3],(float)v[i*3+1],(float)v[i*3+2]};
    POS_fn_vSetIdentityMatrix(draw->global);
    POS_fn_vSetRotationMatrix(draw->global,basis,basis+1,basis+2);
    POS_fn_vSetTranslationVector(draw->global,pos);
    draw->local[0]=draw->global[0];
    HIE_fn_vValidateGlobalMatrix(root);

    d->h_CurrentObjectsTable=M_GetMSHandle(so,3dData)->h_CurrentObjectsTable;
    d->wSizeOfArrayOfElts3d=14;
    d->stFrame3d.p_stArrayOfElts3d=draw->elements;
    d->hArrayOfChannels=draw->channels;
    d->ulNumberOfChannels=14;
    for (int i=0;i<19;i++) {
        HIE_tdstSuperObject *part=draw->parts+i;
        part->ulTypeOfLinkedObject=HIE_C_ulSuperObject;
        part->lDrawModeMask=GLI_C_lAllIsEnable;
        part->hLocalMatrix=draw->local+i+1;
        part->hGlobalMatrix=draw->global+i+1;
        part->lLastComputeFrame=HIE_gs_lCurrentFrame==0 ? 1 : 0;
        POS_fn_vSetIdentityMatrix(part->hLocalMatrix);
        if (i<14) {
            draw->channels[i].bActiveChannel=TRUE;
            draw->channels[i].hSupObject=part;
        }
    }
    /* Empty active list + all 14 channels preallocated: Init links them
     * in native order. No old channels can enter its heap-release branch. */
    PLA_fn_vInitAllChildInHeapNewAnim(root,clip,frame);
    if (d->stFrame3d.p_stAnim!=clip || d->stFrame3d.uwFrameNumber!=frame ||
        d->hFirstActiveChannel!=draw->channels || root->hFirstElementDyn!=draw->parts ||
        root->lNumberOfElementsDyn!=1) return 0;
    for (int i=0;i<14;i++) {
        const tdstElement3d *e=draw->elements+i;
        if (e->ucChannelNumber!=i) return 0;
        if (p660_empty(clip->uwNumOfA3dGENERAL,frame,i)) {
            if (e->eTypeOfElement!=TE_EmptyObject) return 0;
            continue;
        }
        if (e->eTypeOfElement!=TE_GraphicObject ||
            !e->bf1ActiveStatus || e->wElement!=oso_guide_objects[i]) return 0;
        if (e->wElement>=8) {
            HIE_tdstSuperObject *child;
            if (zoom>=19) return 0;
            child=draw->parts+zoom++;
            HIE_fn_vSuperObjectAddTail(draw->parts+i,child);
            draw->channels[i].hZoomSupObject=child;
        }
    }
    if (zoom!=19) return 0;
    /* DoFrame supplies the actual table targets, mirrored custom zoom,
     * visibility, transparency and interpolated key matrices. No events. */
    PLA_fn_vDoFrame(clip,frame,root);
    return d->stFrame3d.ucMatrixUpdated && oso_guide_modules(d);
}

/* Fixed-Ray sites. The host already validated the episode in oso_lesson_state
 * before STATE. Read that result without polling, advancing or releasing AI. */
static MS_tdxHandleTo3dData p660_bind(const P956Profile *p,HIE_tdstSuperObject *so,tdxHandleToState state[6])
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    MS_tdxHandleTo3dData d;
    if (!st || p!=p963_profile(p->id) ||
        so!=oso_ly_find(p->id,p->family,p->model,p->personal) || so->hFatherDyn!=gp_stDynamicWorld ||
        !so->hGlobalMatrix || !so->hLocalMatrix || !so->hBoundingVolume ||
        (so->ulFlags&(HIE_C_Flag_ulHidden|HIE_C_Flag_Superimposed|HIE_C_Flag_ulNoTransformationMatrix)) ||
        st->ucPlatFormType || (st->ucMiscFlags&~GAM_C_UselessCulling)!=14 ||
        st->ucHitPoints!=3 || st->ucHitPointsMax!=3 ||
        (st->ulCustomBits&(GAM_C_CustBitNoAnimPlayer|GAM_C_CustBitActorHasShadow|GAM_C_CustBitNeedModuleMatrices)) ||
        !(d=M_GetMSHandle(so,3dData)) || !oso_guide_assets(d,state,p) ||
        so->hBoundingVolume!=d->h_Family->hBoundingSphere) return NULL;
    return d;
}

#ifdef OSO_LESSON_HOST
/* Reserve space only after every other pose and facing. Merge by original
 * byte offset so that oso_pose_append still works from right to left. */
static void p660_add(unsigned long tick,OsoEntity *e,int end,int width,int used,
                     OsoPoseInsert *add,int *n,char *turns,int *length,int *count)
{
    const OsoLessonRecord *s=&oso_bast_lesson;
    HIE_tdstSuperObject *so=s->actor;
    tdxHandleToState state[6];
    MS_tdxHandleTo3dData d;
    tdstAnim3d *clip;
    unsigned id,number;
    const OsoPoseClip *sample;
    const P956Profile *p;
    const OsoPoseSite *site;
    short axes[6];
    if (!tick || !s->episode || s->episode>tick || s->last!=tick || !s->available ||
        !so || !e || oso_seat() || e->platform || e->riders || e->facing || e->pose_site ||
        *n>=OSO_POSE_CAP || used+32*(*n+1)>OSO_WORLD_BYTES-64 || width+32>127 ||
        !s->site || !e->id || !(p=p963_profile(e->id)) ||
        s->site!=oso_lesson_site(p->level,p->id) || !(site=p963_site(p)) ||
        !oso_pose_row(site,e) || !(d=p660_bind(p,so,state)) ||
        e->flags!=oso_std(so)->ucMiscFlags ||
        !oso_guide_near(&e->pos,POS_fn_p_stGetTranslationVector(so->hGlobalMatrix)) ||
        !oso_read_basis(so->hGlobalMatrix,axes) || d->wSizeOfArrayOfElts3d!=14 ||
        !(clip=d->stFrame3d.p_stAnim) || !d->stFrame3d.ucMatrixUpdated) return;
    id=clip->uwNumOfA3dGENERAL;
    number=d->stFrame3d.uwFrameNumber+1u;
    if (!(sample=p963_clip(p,id,number)) || !oso_pose_clip(site,id,number) ||
        clip!=state[sample->slot]->p_stAnim || !oso_guide_modules(d) ||
        !oso_append_facing(turns,OSO_WORLD_BYTES-32,length,count,p->id,axes)) return;
    e->pose_site=99+(unsigned)(p-p956_profiles);
    e->pose_clip=id;
    e->pose_number=number;
    int i=(*n)++;
    while (i && add[i-1].end>end) { add[i]=add[i-1]; --i; }
    add[i]=(OsoPoseInsert){end,width,e};
}
#endif

#ifdef OSO_CONTACT_GUEST
extern int oso_lesson_display_live(unsigned long,unsigned);
extern uint64_t oso_pending_local_lease(int,unsigned long,const char *);

/* No pose cache. Re-read the current committed pair even on a repeated
 * display pass. The original, one-element idle belongs to local AI. */
static int p660_present(const P956Profile *p,OsoGuideDraw *draw,HIE_tdstSuperObject *so,HIE_tdstSuperObject *sector)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    OsoRotation turns[OSO_PLATFORM_CAP];
    const char *line=oso_world_line();
    unsigned long stamp,tick=oso_snapshot_tick(),epoch=oso_snapshot_epoch();
    int seat=oso_seat(),count;
    long hp[2],n,partial;
    double v[9];
    MS_tdxHandleToSectInfo info;
    MS_tdxHandleTo3dData d;
    tdxHandleToState state[6];
    const OsoPoseSite *site=p963_site(p);
    OsoEntity *e=NULL;
    if (!site || seat<1 || seat>4 || !line || !strstr(line,",P1:") ||
        (seat==1 && !oso_lesson_display_live(tick,p->id)) ||
        !epoch || oso_hatch_epoch(tick)!=epoch || oso_world_transition_pending() ||
        !oso_scenery_frame(line,tick,0,seat,epoch) || oso_local_menu_open() ||
        !oso_pending_local_lease(seat,epoch,p->level) ||
        !oso_decode_world(line,rows,hp,&stamp,&n,&partial) || partial || stamp!=tick ||
        !(count=oso_rotation_frame(oso_platform_frame(tick),tick,turns)) ||
        !sector || !SECT_hFatherSector || !(info=M_GetMSHandle(so,SectInfo)) ||
        fn_h_SectInfoGetCurrentSector(info)!=sector || !(d=p660_bind(p,so,state)) ||
        d->ucFlagModifState || d->ucFlagEndState || d->uwForcedFrame || d->uwCurrentFrame ||
        d->h_FirstStateOfAction!=state[5] ||
        d->h_CurrentState!=state[5] || d->h_WantedState!=state[5] ||
        d->stFrame3d.p_stAnim!=state[5]->p_stAnim || d->stFrame3d.uwFrameNumber ||
        d->wSizeOfArrayOfElts3d!=1 || d->stFrame3d.p_stArrayOfElts3d[0].eTypeOfElement!=TE_EmptyObject)
        return 0;
    for (long i=0;i<n;i++) if (rows[i].pose_site>=99 && rows[i].pose_site<=106) {
        if (e || rows[i].pose_site!=99+(unsigned)(p-p956_profiles)) return 0;
        e=rows+i;
    }
    if (!e || !oso_pose_row(site,e) || e->platform || e->riders ||
        SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&e->pos)!=sector) return 0;
    const OsoPoseClip *sample=p963_clip(p,e->pose_clip,e->pose_number);
    if (!sample) return 0;
    for (int j=0;j<count;j++) if (turns[j].id==p->id && turns[j].riders==-1 &&
        oso_rotation_unpack(v,turns[j].v))
        return oso_guide_build(draw,so,state[sample->slot]->p_stAnim,
            (unsigned short)(e->pose_number-1),&e->pos,v);
    return 0;
}
#endif

static int oso_guide_pair(const OsoGuideReceipt *receipt,int slot)
{
    const OsoGuideDisplay *f=&receipt->sample;
    const OsoGuideSync *s=oso_guest_guide+slot;
    int seat=oso_seat();
    return seat>=1 && seat<=4 && seat==receipt->seat && receipt->lease &&
        receipt->lease==oso_actor_generation(seat) &&
        oso_player_actor(seat)==g_stEngineStructure.g_hMainActor &&
        (oso_roster()&~(unsigned)oso_dead()&(1u<<(seat-1))) &&
        oso_guide_display_live() && oso_level() && oso_director_map_equal(oso_level(),"Learn_10") &&
        !oso_reconnecting() && !oso_party_paused() && !oso_local_menu_open() &&
        !oso_completed() && !oso_link_stalled() && !oso_team_wipe() && !oso_encounter_held() &&
        receipt->epoch && receipt->epoch==oso_snapshot_epoch() &&
        receipt->visit && receipt->visit==oso_scene_visit() && f->tick>=receipt->visit &&
        f->tick==oso_snapshot_tick() && oso_scene_current(f->tick) &&
        f->token==oso_scene_id() && oso_guide_token_slot(f->token)==slot &&
        f->actor==(unsigned)oso_guides[slot].actor && s->epoch==receipt->epoch &&
        s->tick==f->tick && s->page==oso_page_number(f->token) && s->approved==s->page-1 && !s->local &&
        !s->waiting && !oso_guest_prompt[slot] &&
        (f->pose>>16)==388 && (f->pose&65535u)>=1 && (f->pose&65535u)<=8;
}

static int oso_guide_present(OsoGuideDraw *draw,HIE_tdstSuperObject *so,
                             HIE_tdstSuperObject *sector,int slot,const OsoGuideReceipt *receipt)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    const OsoGuideDisplay *f=&receipt->sample;
    long hp[2],n,partial;
    unsigned long stamp;
    double v[9];
    MS_tdxHandleToSectInfo info;
    tdstAnim3d *clip;
    if (!oso_guide_pair(receipt,slot) ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&n,&partial) || partial || stamp!=f->tick ||
        !oso_rotation_unpack(v,f->axes) ||
        !(clip=oso_guide_native(so,slot,oso_page_number(f->token),0)) ||
        !sector || !SECT_hFatherSector || !(info=M_GetMSHandle(so,SectInfo)) ||
        fn_h_SectInfoGetCurrentSector(info)!=sector) return 0;
    for (int i=0;i<6;i++) if (f->axes[i]<-32767) return 0;
    for (long i=0;i<n;i++) if (rows[i].id==oso_guides[slot].actor) {
        if (!oso_guide_row(rows+i,oso_guide_sites+slot) ||
            SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&rows[i].pos)!=sector) return 0;
        return oso_guide_build(draw,so,clip,(unsigned short)((f->pose&65535u)-1u),&rows[i].pos,v);
    }
    return 0;
}

/* Substitute only the iteration variable at the original sector position.
 * Every draw (including a repeated wire tick) requires a current receipt. */
static OsoGuideDraw oso_guide_draw;
static int oso_guide_drawing; /* 0 outside, 1 open, 2 scratch in use */

HIE_tdstSuperObject *oso_guide_display_actor(HIE_tdstSuperObject *so,HIE_tdstSuperObject *sector)
{
    MS_tdxHandleToStandardGame st;
    OsoGuideReceipt receipt={0};
    int slot;
#ifdef OSO_CONTACT_GUEST
    const P956Profile *p;
    if (oso_guide_drawing==3 && !bViewingInMirror && (st=oso_std(so)) &&
        (p=p963_profile((unsigned)st->otObjectPersonalType+1)) &&
        st->otObjectPersonalType==p->id-1 && st->otObjectFamilyType==p->family && st->otObjectModelType==p->model &&
        p660_present(p,&oso_guide_draw,so,sector)) {
        oso_guide_drawing=2;
        return &oso_guide_draw.root;
    }
#endif
    if (oso_guide_drawing!=1 || bViewingInMirror || !(st=oso_std(so)) || st->otObjectFamilyType!=23 ||
        st->otObjectModelType!=32 || (slot=oso_guide_token_slot(oso_scene_id()))<0 ||
        st->otObjectPersonalType!=oso_guides[slot].actor-1 ||
        oso_guide_display_get(&receipt)!=1 ||
        !oso_guide_present(&oso_guide_draw,so,sector,slot,&receipt)) return so;
    oso_guide_drawing=2;
    return &oso_guide_draw.root;
}

static void oso_guide_display_begin(void)
{
    oso_guide_drawing=oso_seat() && oso_guide_token_slot(oso_scene_id())>=0;
#ifdef OSO_CONTACT_GUEST
    if (oso_seat()>=1 && oso_seat()<=4 && !oso_scene_id() &&
        p963_profile(0))
        oso_guide_drawing=3; /* remote lesson pass; 2 still means the one scratch copy */
#endif
#ifdef RAYMAN2_HIGH_FRAMERATE
    if (GAM_g_ucEnginePass&GAM_C_ucEnginePassHidden) oso_guide_drawing=0;
#endif
}

static void oso_guide_display_end(void)
{
    oso_guide_drawing=0;
    if (oso_guide_draw.root.hLocalMatrix) memset(&oso_guide_draw,0,sizeof oso_guide_draw);
}
