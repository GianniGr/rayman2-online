/*
 =======================================================================================
  Name        : DCInput.c
  Description : Dreamcast levels: the scripts' buttons on the PC's input
                (RAYMAN2_DREAMCAST_LEVELS, docs/PLAN.md "Dreamcast loading", 4.3c5)

  The engine keeps the PC's input (it lives in the PC fix). A Dreamcast script's button node
  names one of the console's entry actions, which the PC's input does not have, and the
  PC's entry actions carry no names at run time, so the map comes from the scripts: the PC
  level is loaded beside the Dreamcast one, the AI models of both are paired by their
  model's name, and in every pair of trees of the same shape (node types, depths, and the
  numbers of keywords, conditions, operators, functions, procedures and meta-actions) the
  button nodes at the same place name corresponding entry actions. Each Dreamcast entry
  action takes the PC entry action most trees name with it. A Dreamcast entry action no
  tree pairs gets an entry action that is never pressed.
 =======================================================================================
 */

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AI.h"
#include "AI/AI_Struc.h"
#include "GAM.h"
#include "GAM/ObjType.h"
#include "SPO.h"
#include "IPT/IPT.h"
#include "IPT/IPT_Str.h"
#include "GAM/Specif/DCLoad.h"
#include "GAM/Specif/DCWalk.h"
#include "GAM/Specif/DCConv.h"
#include "GAM/Specif/DCInput.h"

extern IPT_tdstInput IPT_g_hInputStructure;
#include "MMG/Specif/PC_SNAReloc.h"

#define C_lDCMaxModels      512
#define C_lDCMaxPairs       1024
#define C_lDCMaxTreeNodes   100000
#define C_lDCMaxAlignCells  4000000L   /* the alignment table of two trees (unsigned shorts) */
#define C_lDCMinAgreePercent 80
#define C_ucDCNodeButton    14      /* E_ti_Button (AI/DefType.h order) */
#define C_ucDCNodeLastId    5       /* KeyWord .. MetaAction: their numbers must agree */

typedef struct tdstDCModel_
{
    const char *szName;
    AI_tdstAIModel *p_stAIModel;
} tdstDCModel;

/* one Dreamcast entry action with one PC entry action and the number of button pairs */
typedef struct tdstDCButtonPair_
{
    void *hDCEntry;
    void *hPCEntry;
    unsigned long ulVotes;
} tdstDCButtonPair;

static tdstDCModel gs_a_stPCModel[C_lDCMaxModels];
static long gs_lNbPCModels;
static tdstDCModel gs_a_stDCModel[C_lDCMaxModels];
static long gs_lNbDCModels;
static tdstDCButtonPair gs_a_stPair[C_lDCMaxPairs];
static long gs_lNbPairs;
/* the entry action of the Dreamcast buttons no tree pairs: never pressed */
static IPT_tdstEntryElement gs_stDCNeverPressed;

/* The pad's axes as the console's scripts read them (their analog value) and the PC's arrow
   entry actions that feed them (fn_vDCInputKeysToAxes); index C_lDCAxisX .. C_lDCKeyRight */
#define C_lDCAxisX      0
#define C_lDCAxisY      1
#define C_lDCKeyUp      2
#define C_lDCKeyDown    3
#define C_lDCKeyLeft    4
#define C_lDCKeyRight   5
#define C_lDCNbAxisEntries 6
static const char *const gs_a_szDCAxisEntry[C_lDCNbAxisEntries] = {
    "Action_Pad_AxeX", "Action_Pad_AxeY", "Action_Clavier_Haut", "Action_Clavier_Bas", "Action_Clavier_Gauche",
    "Action_Clavier_Droite"
};
static IPT_tdstEntryElement *gs_a_hDCAxisEntry[C_lDCNbAxisEntries];

/* A header dword of image lImage after the relocation: a pointer in host memory */
static void *fn_p_vDCHeaderPointer(long lImage, long lDword)
{
    void *p_vValue;

    memcpy(&p_vValue, GAM_g_a_stDCImage[lImage].p_ucData + 4 * lDword, sizeof(void *));
    return p_vValue;
}

/* The model's name of an object model type (g_stObjectTypes as it stands) */
static const char *fn_szDCModelName(tdObjectType otModel)
{
    tdhHandleToObjectTypeElement hElement;
    unsigned long ulIndex;

    LST2_M_DynamicGetElementNumber(&g_stObjectTypes.hModelType, hElement, (unsigned long)otModel, ulIndex);
    return hElement != NULL ? hElement->szName : NULL;
}

static void fn_vDCNoteCharacter(struct tdstEngineObject_ *p_stPerso, tdstDCModel *a_stModel, long *p_lNbModels)
{
    struct tdstBrain_ *p_stBrain;
    AI_tdstAIModel *p_stAIModel;
    const char *szName;
    long lModel;

    if (p_stPerso == NULL || p_stPerso->h_StandardGame == NULL || p_stPerso->h_Brain == NULL)
        return;
    p_stBrain = (struct tdstBrain_ *)p_stPerso->h_Brain;
    if (p_stBrain->p_stMind == NULL || p_stBrain->p_stMind->p_stAIModel == NULL)
        return;
    p_stAIModel = p_stBrain->p_stMind->p_stAIModel;
    szName = fn_szDCModelName(p_stPerso->h_StandardGame->otObjectModelType);
    if (szName == NULL)
        return;
    for (lModel = 0; lModel < *p_lNbModels; lModel++)
    {
        if (a_stModel[lModel].p_stAIModel == p_stAIModel)
            return;
    }
    if (*p_lNbModels >= C_lDCMaxModels)
        return;
    a_stModel[*p_lNbModels].szName = szName;
    a_stModel[*p_lNbModels].p_stAIModel = p_stAIModel;
    (*p_lNbModels)++;
}

static void fn_vDCNoteHierarchy(HIE_tdstSuperObject *p_stSuperObject, tdstDCModel *a_stModel, long *p_lNbModels,
                                long lDepth)
{
    HIE_tdstSuperObject *p_stChild;
    long lChild;

    if (p_stSuperObject == NULL || lDepth > 64)
        return;
    if (p_stSuperObject->ulTypeOfLinkedObject == HIE_C_ulActor)
        fn_vDCNoteCharacter((struct tdstEngineObject_ *)p_stSuperObject->hLinkedObject.p_Void, a_stModel, p_lNbModels);
    HIE_M_ForEachChildOf(p_stSuperObject, p_stChild, lChild)
        fn_vDCNoteHierarchy(p_stChild, a_stModel, p_lNbModels, lDepth + 1);
}

/* The AI models the engine's globals reach: the dynamic worlds and the fix characters (not
   the always models: the PC creates their characters in the level's inits, after the hook) */
static void fn_vDCNoteModels(tdstDCModel *a_stModel, long *p_lNbModels)
{
    unsigned long ulFix;

    *p_lNbModels = 0;
    fn_vDCNoteHierarchy(gp_stDynamicWorld, a_stModel, p_lNbModels, 0);
    fn_vDCNoteHierarchy(gp_stInactiveDynamicWorld, a_stModel, p_lNbModels, 0);
    for (ulFix = 0; ulFix < SNA_g_stFixInfo.ulNbFixObject && ulFix < sizeof(SNA_g_stFixInfo.a_ulFixObject) / sizeof(SNA_g_stFixInfo.a_ulFixObject[0]); ulFix++)
        fn_vDCNoteCharacter((struct tdstEngineObject_ *)(size_t)SNA_g_stFixInfo.a_ulFixObject[ulFix], a_stModel, p_lNbModels);
}

void fn_vDCInputNotePCModels(void)
{
    memset(gs_a_hDCAxisEntry, 0, sizeof(gs_a_hDCAxisEntry));
    fn_vDCNoteModels(gs_a_stPCModel, &gs_lNbPCModels);
}

static void fn_vDCVote(void *hDCEntry, void *hPCEntry)
{
    long lPair;

    for (lPair = 0; lPair < gs_lNbPairs; lPair++)
    {
        if (gs_a_stPair[lPair].hDCEntry == hDCEntry && gs_a_stPair[lPair].hPCEntry == hPCEntry)
        {
            gs_a_stPair[lPair].ulVotes++;
            return;
        }
    }
    if (gs_lNbPairs >= C_lDCMaxPairs)
        return;
    gs_a_stPair[gs_lNbPairs].hDCEntry = hDCEntry;
    gs_a_stPair[gs_lNbPairs].hPCEntry = hPCEntry;
    gs_a_stPair[gs_lNbPairs].ulVotes = 1;
    gs_lNbPairs++;
}

/* The nodes of a tree up to its end (depth 0), 0 when it has none or is too long */
static long fn_lDCTreeLength(const tdstNodeInterpret *p_stTree)
{
    long lNode;

    if (p_stTree == NULL)
        return 0;
    for (lNode = 0; lNode < C_lDCMaxTreeNodes; lNode++)
    {
        if (p_stTree[lNode].ucDepth == 0)
            return lNode + 1;
    }
    return 0;
}

/* Two nodes in the same place of a tree: type, depth and, for keywords .. meta-actions, the
   number agree (a button's entry action is what the map looks for) */
static unsigned char fn_bDCSameNode(const tdstNodeInterpret *p_stDC, const tdstNodeInterpret *p_stPC)
{
    return p_stDC->eType == p_stPC->eType && p_stDC->ucDepth == p_stPC->ucDepth
           && (p_stDC->eType > C_ucDCNodeLastId || memcmp(&p_stDC->uId, &p_stPC->uId, sizeof(p_stDC->uId)) == 0);
}

/* Two trees aligned node by node (the longest common subsequence: the console's trees can
   hold rows the PC's do not, and the other way round). Returns the number of aligned nodes;
   with bVote the button nodes aligned with each other vote. */
static long fn_lDCAlignTrees(const tdstNodeInterpret *p_stDC, long lNbDC, const tdstNodeInterpret *p_stPC,
                             long lNbPC, unsigned char bVote)
{
    unsigned short *d_uwLength;
    long lDC;
    long lPC;
    long lWidth;
    long lAligned;

    if (lNbDC == 0 || lNbPC == 0 || (double)lNbDC * (double)lNbPC > (double)C_lDCMaxAlignCells)
        return 0;
    lWidth = lNbPC + 1;
    /* d_uwLength[i * lWidth + j]: the alignment of the trees' nodes from i and from j on */
    d_uwLength = (unsigned short *)calloc((size_t)(lNbDC + 1) * (size_t)lWidth, sizeof(unsigned short));
    if (d_uwLength == NULL)
        return 0;
    for (lDC = lNbDC - 1; lDC >= 0; lDC--)
    {
        for (lPC = lNbPC - 1; lPC >= 0; lPC--)
        {
            if (fn_bDCSameNode(&p_stDC[lDC], &p_stPC[lPC]))
                d_uwLength[lDC * lWidth + lPC] = (unsigned short)(d_uwLength[(lDC + 1) * lWidth + lPC + 1] + 1);
            else if (d_uwLength[(lDC + 1) * lWidth + lPC] >= d_uwLength[lDC * lWidth + lPC + 1])
                d_uwLength[lDC * lWidth + lPC] = d_uwLength[(lDC + 1) * lWidth + lPC];
            else
                d_uwLength[lDC * lWidth + lPC] = d_uwLength[lDC * lWidth + lPC + 1];
        }
    }
    lAligned = d_uwLength[0];
    lDC = 0;
    lPC = 0;
    while (bVote && lDC < lNbDC && lPC < lNbPC)
    {
        if (fn_bDCSameNode(&p_stDC[lDC], &p_stPC[lPC])
            && d_uwLength[lDC * lWidth + lPC] == d_uwLength[(lDC + 1) * lWidth + lPC + 1] + 1)
        {
            if (p_stDC[lDC].eType == C_ucDCNodeButton)
                fn_vDCVote((void *)p_stDC[lDC].uParam.ulValue, (void *)p_stPC[lPC].uParam.ulValue);
            lDC++;
            lPC++;
        }
        else if (d_uwLength[(lDC + 1) * lWidth + lPC] >= d_uwLength[lDC * lWidth + lPC + 1])
            lDC++;
        else
            lPC++;
    }
    free(d_uwLength);
    return lAligned;
}

/* The trees of an AI model (rules and schedules of both scripts), in their order */
typedef struct tdstDCTree_
{
    const tdstNodeInterpret *p_stNodes;
    long lNbNodes;
    unsigned char bButton;
} tdstDCTree;

static void fn_vDCAddTree(const tdstTreeInterpret *p_stTree, tdstDCTree *a_stTree, long *p_lNbTrees, long lMax)
{
    const tdstNodeInterpret *p_stNodes = p_stTree != NULL ? p_stTree->p_stNodeInterpret : NULL;
    long lNode;

    if (p_stNodes == NULL || *p_lNbTrees >= lMax)
        return;
    a_stTree[*p_lNbTrees].p_stNodes = p_stNodes;
    a_stTree[*p_lNbTrees].lNbNodes = fn_lDCTreeLength(p_stNodes);
    a_stTree[*p_lNbTrees].bButton = 0;
    for (lNode = 0; lNode < a_stTree[*p_lNbTrees].lNbNodes; lNode++)
    {
        if (p_stNodes[lNode].eType == C_ucDCNodeButton)
            a_stTree[*p_lNbTrees].bButton = 1;
    }
    (*p_lNbTrees)++;
}

static void fn_vDCScriptTrees(const tdstScriptAI *p_stScript, tdstDCTree *a_stTree, long *p_lNbTrees, long lMax)
{
    const tdstComport *p_stComport;
    unsigned long ulComport;
    long lRule;

    if (p_stScript == NULL || p_stScript->p_stComport == NULL)
        return;
    for (ulComport = 0; ulComport < p_stScript->ulNbComport; ulComport++)
    {
        p_stComport = (const tdstComport *)p_stScript->p_stComport + ulComport;
        for (lRule = 0; p_stComport->p_stRules != NULL && lRule < p_stComport->ucNbRules; lRule++)
            fn_vDCAddTree(&p_stComport->p_stRules[lRule], a_stTree, p_lNbTrees, lMax);
        fn_vDCAddTree(p_stComport->p_stSchedule, a_stTree, p_lNbTrees, lMax);
    }
}

#define C_lDCMaxModelTrees  4096
static tdstDCTree gs_a_stDCTree[C_lDCMaxModelTrees];
static tdstDCTree gs_a_stPCTree[C_lDCMaxModelTrees];

/* Each Dreamcast tree with a button: the PC tree of the same model that aligns best; it votes
   when at least C_lDCMinAgreePercent of the longer tree aligns and no other PC tree aligns as
   well. Returns the trees that voted, *p_lTrees the trees with a button. */
static long fn_lDCCompareModels(const AI_tdstAIModel *p_stDC, const AI_tdstAIModel *p_stPC, long *p_lTrees)
{
    long lNbDC = 0;
    long lNbPC = 0;
    long lDC;
    long lPC;
    long lBest;
    long lBestAligned;
    long lAligned;
    long lLonger;
    unsigned char bTie;
    long lVoted = 0;

    fn_vDCScriptTrees(p_stDC->p_stScriptAIIntell, gs_a_stDCTree, &lNbDC, C_lDCMaxModelTrees);
    fn_vDCScriptTrees(p_stDC->p_stScriptAIReflex, gs_a_stDCTree, &lNbDC, C_lDCMaxModelTrees);
    fn_vDCScriptTrees(p_stPC->p_stScriptAIIntell, gs_a_stPCTree, &lNbPC, C_lDCMaxModelTrees);
    fn_vDCScriptTrees(p_stPC->p_stScriptAIReflex, gs_a_stPCTree, &lNbPC, C_lDCMaxModelTrees);
    for (lDC = 0; lDC < lNbDC; lDC++)
    {
        if (!gs_a_stDCTree[lDC].bButton)
            continue;
        (*p_lTrees)++;
        lBest = -1;
        lBestAligned = 0;
        bTie = 0;
        for (lPC = 0; lPC < lNbPC; lPC++)
        {
            if (!gs_a_stPCTree[lPC].bButton)
                continue;
            lLonger = gs_a_stDCTree[lDC].lNbNodes > gs_a_stPCTree[lPC].lNbNodes ? gs_a_stDCTree[lDC].lNbNodes
                                                                                 : gs_a_stPCTree[lPC].lNbNodes;
            /* too different in length to align well enough */
            if ((gs_a_stDCTree[lDC].lNbNodes < gs_a_stPCTree[lPC].lNbNodes ? gs_a_stDCTree[lDC].lNbNodes
                                                                         : gs_a_stPCTree[lPC].lNbNodes) * 100
                < lLonger * C_lDCMinAgreePercent)
                continue;
            lAligned = fn_lDCAlignTrees(gs_a_stDCTree[lDC].p_stNodes, gs_a_stDCTree[lDC].lNbNodes,
                                        gs_a_stPCTree[lPC].p_stNodes, gs_a_stPCTree[lPC].lNbNodes, 0);
            if (lAligned * 100 < lLonger * C_lDCMinAgreePercent)
                continue;
            if (lAligned > lBestAligned)
            {
                lBest = lPC;
                lBestAligned = lAligned;
                bTie = 0;
            }
            else if (lAligned == lBestAligned)
                bTie = 1;
        }
        if (lBest < 0 || bTie)
            continue;
        fn_lDCAlignTrees(gs_a_stDCTree[lDC].p_stNodes, gs_a_stDCTree[lDC].lNbNodes, gs_a_stPCTree[lBest].p_stNodes,
                         gs_a_stPCTree[lBest].lNbNodes, 1);
        lVoted++;
    }
    return lVoted;
}

/* The Dreamcast entry actions (the input structure, fix header dword 6: count at 0x278,
   array at 0x27C; 0x1C bytes each) and the PC's */
#define C_lDCEntrySize      0x1C
#define C_lDCMaxEntries     512

static void *gs_a_hDCEntryMap[C_lDCMaxEntries];
static unsigned char gs_a_ucDCEntryHow[C_lDCMaxEntries];  /* 0 none, 1 voted, 2 inferred */

static long fn_lDCEntryIndex(const unsigned char *p_ucArray, long lCount, long lSize, const void *hEntry)
{
    long lOffset = (long)((const unsigned char *)hEntry - p_ucArray);

    if (p_ucArray == NULL || hEntry == NULL || lOffset < 0 || lOffset % lSize != 0 || lOffset / lSize >= lCount)
        return -1;
    return lOffset / lSize;
}

/* The map by index. The votes give anchors: each Dreamcast entry action the PC one most of its
   button pairs name. Both arrays list the entry actions in one order, the PC's lacking some
   and holding a few of its own (measured: no anchor breaks the order), so an anchor that does
   is dropped, and between two anchors spanning as many entry actions on both sides the
   entries pair one to one (inferred, not voted). */
static void fn_vDCBuildEntryMap(const unsigned char *p_ucDC, long lNbDC, IPT_tdstEntryElement *d_stPC, long lNbPC,
                                long *p_lVoted, long *p_lDropped, long *p_lInferred, long *p_lConflicts)
{
    long a_lAnchor[C_lDCMaxEntries];
    unsigned long a_ulVotes[C_lDCMaxEntries];
    long lPair;
    long lDC;
    long lPC;
    long lLastDC;
    long lLastPC;
    long lStep;

    *p_lVoted = *p_lDropped = *p_lInferred = *p_lConflicts = 0;
    for (lDC = 0; lDC < lNbDC; lDC++)
    {
        a_lAnchor[lDC] = -1;
        a_ulVotes[lDC] = 0;
        gs_a_hDCEntryMap[lDC] = NULL;
        gs_a_ucDCEntryHow[lDC] = 0;
    }
    for (lPair = 0; lPair < gs_lNbPairs; lPair++)
    {
        lDC = fn_lDCEntryIndex(p_ucDC, lNbDC, C_lDCEntrySize, gs_a_stPair[lPair].hDCEntry);
        lPC = fn_lDCEntryIndex((const unsigned char *)d_stPC, lNbPC, sizeof(IPT_tdstEntryElement),
                               gs_a_stPair[lPair].hPCEntry);
        if (lDC < 0 || lPC < 0)
            continue;
        if (a_lAnchor[lDC] >= 0)
            (*p_lConflicts)++;
        if (gs_a_stPair[lPair].ulVotes > a_ulVotes[lDC])
        {
            a_lAnchor[lDC] = lPC;
            a_ulVotes[lDC] = gs_a_stPair[lPair].ulVotes;
        }
    }
    /* the anchors in order; the start and the end of both arrays bound the first and last gap */
    lLastDC = -1;
    lLastPC = -1;
    for (lDC = 0; lDC <= lNbDC; lDC++)
    {
        if (lDC < lNbDC)
        {
            if (a_lAnchor[lDC] < 0)
                continue;
            if (a_lAnchor[lDC] <= lLastPC || a_lAnchor[lDC] - lLastPC > lNbPC)
            {
                (*p_lDropped)++;
                continue;
            }
            lPC = a_lAnchor[lDC];
            gs_a_hDCEntryMap[lDC] = &d_stPC[lPC];
            gs_a_ucDCEntryHow[lDC] = 1;
            (*p_lVoted)++;
        }
        else
            lPC = lNbPC;
        if (lDC - lLastDC == lPC - lLastPC)
        {
            for (lStep = 1; lLastDC + lStep < lDC; lStep++)
            {
                gs_a_hDCEntryMap[lLastDC + lStep] = &d_stPC[lLastPC + lStep];
                gs_a_ucDCEntryHow[lLastDC + lStep] = 2;
                (*p_lInferred)++;
            }
        }
        lLastDC = lDC;
        lLastPC = lPC;
    }
}

void fn_vDCInputMapButtons(void)
{
    GAM_tdstDCConvRange *d_stRange;
    unsigned long ulNbRanges;
    unsigned long ulRange;
    unsigned long ulNode;
    tdstNodeInterpret *p_stNode;
    unsigned char *p_ucInput;
    unsigned char *p_ucDCArray = NULL;
    unsigned long ulNbDCEntries = 0;
    long lEntry;
    long lDC;
    long lPC;
    long lPairedModels = 0;
    long lTrees = 0;
    long lVotedTrees = 0;
    long lVoted;
    long lDropped;
    long lInferred;
    long lConflicts;
    unsigned long a_ulButtons[3] = { 0, 0, 0 };

    fn_vDCNoteModels(gs_a_stDCModel, &gs_lNbDCModels);
    gs_lNbPairs = 0;
    for (lDC = 0; lDC < gs_lNbDCModels; lDC++)
    {
        for (lPC = 0; lPC < gs_lNbPCModels; lPC++)
        {
            if (strcmp(gs_a_stDCModel[lDC].szName, gs_a_stPCModel[lPC].szName) != 0)
                continue;
            lPairedModels++;
            lVotedTrees += fn_lDCCompareModels(gs_a_stDCModel[lDC].p_stAIModel, gs_a_stPCModel[lPC].p_stAIModel,
                                               &lTrees);
        }
    }

    p_ucInput = (unsigned char *)fn_p_vDCHeaderPointer(GAM_C_lDCFix, 6);
    if (p_ucInput != NULL)
    {
        memcpy(&ulNbDCEntries, p_ucInput + 0x278, sizeof(ulNbDCEntries));
        memcpy(&p_ucDCArray, p_ucInput + 0x27C, sizeof(p_ucDCArray));
    }
    if (p_ucDCArray == NULL || ulNbDCEntries > C_lDCMaxEntries)
        ulNbDCEntries = 0;
    fn_vDCBuildEntryMap(p_ucDCArray, (long)ulNbDCEntries, IPT_g_hInputStructure.d_stEntryElementArray,
                        (long)IPT_g_hInputStructure.ulNumberOfEntryElement, &lVoted, &lDropped, &lInferred,
                        &lConflicts);

    /* every rebuilt node array (rules, schedules, macros, wherever the walk met them) */
    memset(&gs_stDCNeverPressed, 0, sizeof(gs_stDCNeverPressed));
    ulNbRanges = fn_ulDCConvRanges(&d_stRange);
    for (ulRange = 0; ulRange < ulNbRanges; ulRange++)
    {
        if (d_stRange[ulRange].ulKind != eVisitNodes)
            continue;
        p_stNode = (tdstNodeInterpret *)fn_p_ucDCAddress(d_stRange[ulRange].ulNew);
        for (ulNode = 0; p_stNode != NULL && ulNode < d_stRange[ulRange].ulCount; ulNode++, p_stNode++)
        {
            if (p_stNode->eType != C_ucDCNodeButton)
                continue;
            lEntry = fn_lDCEntryIndex(p_ucDCArray, (long)ulNbDCEntries, C_lDCEntrySize,
                                      (void *)p_stNode->uParam.ulValue);
            if (lEntry >= 0 && gs_a_hDCEntryMap[lEntry] != NULL)
            {
                a_ulButtons[gs_a_ucDCEntryHow[lEntry]]++;
                p_stNode->uParam.ulValue = (unsigned long)(size_t)gs_a_hDCEntryMap[lEntry];
            }
            else
            {
                a_ulButtons[0]++;
                p_stNode->uParam.ulValue = (unsigned long)(size_t)&gs_stDCNeverPressed;
            }
        }
    }
    fprintf(stderr, "DCInput: models %ld of %ld paired (%ld PC), trees with a button %ld of %ld voted; entry actions "
            "%lu: %ld voted (%ld dropped, %ld conflicts), %ld inferred; buttons %lu voted, %lu inferred, %lu never "
            "pressed\n", lPairedModels, gs_lNbDCModels, gs_lNbPCModels, lVotedTrees, lTrees, ulNbDCEntries, lVoted,
            lDropped, lConflicts, lInferred, a_ulButtons[1], a_ulButtons[2], a_ulButtons[0]);
    for (lEntry = 0; lEntry < (long)ulNbDCEntries; lEntry++)
    {
        char *szName = NULL;
        long lAxis;

        memcpy(&szName, p_ucDCArray + C_lDCEntrySize * lEntry + 8, sizeof(szName));
        for (lAxis = 0; szName != NULL && lAxis < C_lDCNbAxisEntries; lAxis++)
        {
            if (strcmp(szName, gs_a_szDCAxisEntry[lAxis]) == 0)
                gs_a_hDCAxisEntry[lAxis] = (IPT_tdstEntryElement *)gs_a_hDCEntryMap[lEntry];
        }
        fprintf(stderr, "DCInput: %3ld %-28s -> %3ld %s\n", lEntry, szName != NULL ? szName : "-",
                gs_a_hDCEntryMap[lEntry] != NULL
                    ? (long)((IPT_tdstEntryElement *)gs_a_hDCEntryMap[lEntry] - IPT_g_hInputStructure.d_stEntryElementArray)
                    : -1L,
                gs_a_ucDCEntryHow[lEntry] == 1 ? "voted" : gs_a_ucDCEntryHow[lEntry] == 2 ? "inferred" : "");
    }
}

/* One axis: the joystick's value stands; at rest, an arrow entry action held gives the full
   deflection (-100 for hMinus, the up or left arrow; +100 for hPlus) */
static void fn_vDCKeysToAxis(IPT_tdstEntryElement *hAxis, IPT_tdstEntryElement *hMinus, IPT_tdstEntryElement *hPlus)
{
    if (hAxis == NULL || hAxis->xAnalogicValue != 0.0f)
        return;
    if (hMinus != NULL && IPT_fn_bIsValidated(hMinus))
        hAxis->xAnalogicValue = -100.0f;
    else if (hPlus != NULL && IPT_fn_bIsValidated(hPlus))
        hAxis->xAnalogicValue = 100.0f;
}

void fn_vDCInputKeysToAxes(void)
{
    fn_vDCKeysToAxis(gs_a_hDCAxisEntry[C_lDCAxisX], gs_a_hDCAxisEntry[C_lDCKeyLeft], gs_a_hDCAxisEntry[C_lDCKeyRight]);
    fn_vDCKeysToAxis(gs_a_hDCAxisEntry[C_lDCAxisY], gs_a_hDCAxisEntry[C_lDCKeyUp], gs_a_hDCAxisEntry[C_lDCKeyDown]);
}
