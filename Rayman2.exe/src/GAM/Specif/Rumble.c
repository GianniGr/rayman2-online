/*
 =======================================================================================
  Name        : Rumble.c
  Description : Gamepad rumble: the Dreamcast's vibration request (
                GAM/Specif/Rumble.h)

  The Dreamcast's procedure keeps a request (frequency, power) and raises a flag; once per
  frame the engine loop sends a raised request to the vibration pack, or stops it for
  power 0. The pack stops by itself after its auto-stop time, which the game sets to 2
  (0.75 s). On the gamepads (SDL): the power gives the strength (power 1 at 30 %, rising
  evenly to the full strength at 7: weaker felt too weak on a gamepad), the frequency (8 to
  25.5 Hz on the pack) the share of the high-frequency motor; the auto-stop is the
  duration of each request.
 =======================================================================================
 */

#include <stdlib.h>
#include <string.h>
#include "AI.h"
#include "AI/AI_Struc.h"
#include "AI/GSParam.h"
#include "AI/StrIntel.h"
#include "AI/ActTable.h"
#include "GAM.h"
#include "GAM/ObjType.h"
#include "GAM/Actions/3dData.h"
#include "GAM/Family.h"
#include "GAM/STRUCTUR/State.h"
#include "SPO.h"
#include "INO/INO_rumble.h"
#include "GAM/Specif/Rumble.h"

/* the pack's frequency byte, power and auto-stop as the Dreamcast version sets them */
#define C_lRumbleFrequencyMin       15
#define C_lRumbleFrequencyMax       50
#define C_lRumbleArgumentMax        79
#define C_lRumblePowerMax           7
#define C_ulRumbleAutoStop          750     /* auto-stop 2: (2 + 1) x 0.25 s */
#define C_lRumbleStrengthMax        0xFFFF
#define C_lRumbleStrengthFloor      30      /* percent at power 1 (user's play test, 09.12.2026) */

static long gs_lRumbleFrequency;
static long gs_lRumblePower;
static long gs_bRumbleRequest;
static long gs_lRumbleOn = 1;       /* GAM_fn_vSetRumble */

void GAM_fn_vSetRumble(long lRumble)
{
    gs_lRumbleOn = lRumble ? 1 : 0;
    if (!gs_lRumbleOn)
        GAM_fn_vStopRumble();
}

long GAM_fn_lGetRumble(void)
{
    return gs_lRumbleOn;
}

tdstNodeInterpret *__cdecl fn_p_stRumbleProcedure(HIE_tdstSuperObject *p_SuperObjPerso,
                                                     tdstNodeInterpret *p_stTree)
{
    tdstGetSetParam stParam;
    long               lFrequency, lPower, lStop;

    (void)p_SuperObjPerso;
    M_EvalNextParameter(&stParam);
    lFrequency = M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    lPower = M_GetSetParam_lValue(&stParam);
    M_EvalNextParameter(&stParam);
    lStop = M_GetSetParam_lValue(&stParam);

    /* the Dreamcast's handler compares and divides unsigned: a negative argument is past
       the maximum (its options page's test pulse sends power -7: full power) */
    if ((unsigned long)lFrequency > (unsigned long)C_lRumbleArgumentMax)
        lFrequency = C_lRumbleArgumentMax;
    lFrequency = C_lRumbleFrequencyMax * lFrequency / C_lRumbleArgumentMax;
    if (lFrequency < C_lRumbleFrequencyMin)
        lFrequency = C_lRumbleFrequencyMin;
    if ((unsigned long)lPower > (unsigned long)C_lRumblePowerMax)
        lPower = C_lRumblePowerMax;
    if (lStop == 1)
        lPower = 0;

    gs_lRumbleFrequency = lFrequency;
    gs_lRumblePower     = lPower;
    gs_bRumbleRequest   = 1;
    return p_stTree;
}

void GAM_fn_vSendRumble(void)
{
    long lStrength, lHigh;

    if (!gs_bRumbleRequest)
        return;
    gs_bRumbleRequest = 0;
    if (!gs_lRumbleOn)
        return;
    if (gs_lRumblePower <= 0)
    {
        INO_fn_vRumble(0, 0, 0);
        return;
    }
    /* power 1 to 7: the floor's share of the strength to the full strength, evenly */
    lStrength = C_lRumbleStrengthMax * (C_lRumbleStrengthFloor * (C_lRumblePowerMax - 1)
                                        + (100 - C_lRumbleStrengthFloor) * (gs_lRumblePower - 1))
                / (100 * (C_lRumblePowerMax - 1));
    lHigh = lStrength * (gs_lRumbleFrequency - C_lRumbleFrequencyMin)
            / (C_lRumbleFrequencyMax - C_lRumbleFrequencyMin);
    INO_fn_vRumble((unsigned short)(lStrength - lHigh), (unsigned short)lHigh, C_ulRumbleAutoStop);
}

void GAM_fn_vStopRumble(void)
{
    gs_bRumbleRequest = 0;
    INO_fn_vRumble(0, 0, 0);
}

/*
 ----------------------------------------------------------------------------------------
  The calls at load: each tree with patches gets a new node array, the PC's nodes with
  each patch's node range replaced by the Dreamcast's nodes (a call inserted, or the
  Dreamcast's block around its calls), the cached node skips cleared (the interpreter
  computes them again on first use). A patch node is a value, a copy of a node of the PC
  tree, the vibration procedure, a state of the actor's family (list index), a macro of
  the model (list index) or a behaviour (index) of the model's intelligence or of its added
  reflex script. A tree whose node count is not the measured one is left as it is. Trees
  of the fix are done once and kept; those of a level are done at each load of it, the
  previous level's arrays freed.
  The models whose PC data has no reflex script get the Dreamcast's (an empty behaviour
  and the rumble one, switched by their intelligence), and each of their actors a reflex
  of it. The script hangs on the actors' minds only, not on the model: a copy of the model
  made while the level runs is sized from the model and gets none, as before. Both go
  with the level, freed at the next load.
 ----------------------------------------------------------------------------------------
 */
#define GAM_C_ucRumbleIntel     0
#define GAM_C_ucRumbleReflex    1
#define GAM_C_ucRumbleMacro     2

#define GAM_C_ucRumbleValue     0   /* ulValue: the node's value (a real's bits for E_ti_Real) */
#define GAM_C_ucRumbleCopy      1   /* ulValue: a node of the PC tree, copied */
#define GAM_C_ucRumbleCall      2   /* the vibration procedure */
#define GAM_C_ucRumbleState     3   /* ulValue: a state of the actor's family, list index */
#define GAM_C_ucRumbleMacroRef  4   /* ulValue: a macro of the model, list index */
#define GAM_C_ucRumbleComport   5   /* ulValue: a behaviour of the model's intelligence */
#define GAM_C_ucRumbleReflexComport 6   /* ulValue: a behaviour of the added reflex script */

typedef struct GAM_tdstRumbleNode_
{
    unsigned char ucOp;         /* GAM_C_ucRumbleValue ... */
    unsigned char ucDepth;
    unsigned char eType;
    unsigned long ulValue;
} GAM_tdstRumbleNode;

typedef struct GAM_tdstRumbleSite_
{
    const char   *szModel;
    unsigned char ucKind;       /* GAM_C_ucRumbleIntel ... */
    unsigned char ucBehaviour;  /* behaviour, or macro index */
    unsigned char ucRule;
    unsigned char bFix;
    long          lNbNodes;     /* the PC tree, its end included */
    long          lBegin;       /* PC nodes [lBegin, lEnd) replaced by the patch's nodes */
    long          lEnd;
    short         wFirst;       /* in gs_a_stRumbleNode */
    short         wNbNodes;
} GAM_tdstRumbleSite;

typedef struct GAM_tdstRumbleReflex_
{
    const char   *szModel;
    unsigned char ucNbBehaviours;
    unsigned char ucInitial;    /* the behaviour active at start */
    unsigned char ucActionTable;
    short         wFirstRule;   /* in gs_a_stRumbleReflexRule, behaviour by behaviour */
    short         wNbRules;
} GAM_tdstRumbleReflex;

typedef struct GAM_tdstRumbleRule_
{
    unsigned char ucBehaviour;
    short         wFirst;       /* in gs_a_stRumbleNode */
    short         wNbNodes;
} GAM_tdstRumbleRule;

#include "GAM/Specif/RumbleSites.h"

#define C_lNbRumbleReflexes ((long)(sizeof(gs_a_stRumbleReflex) / sizeof(gs_a_stRumbleReflex[0])))

/* an added reflex script of this level's model; the minds' reflexes point at p_stScript */
typedef struct GAM_tdstRumbleScript_
{
    AI_tdstAIModel  *p_stModel;
    tdstScriptAI *p_stScript;
} GAM_tdstRumbleScript;

static GAM_tdstRumbleScript gs_a_stRumbleScript[C_lNbRumbleReflexes];
static long gs_lNbRumbleScripts;

/* this level's other memory: a list of blocks, freed at the next load */
typedef union GAM_tduRumbleBlock_
{
    union GAM_tduRumbleBlock_ *p_uNext;
    double                     xAlign;
} GAM_tduRumbleBlock;

static GAM_tduRumbleBlock *gs_p_uRumbleLevelBlock;

static void *fn_p_vRumbleLevelAlloc(size_t ulSize)
{
    GAM_tduRumbleBlock *p_uBlock = (GAM_tduRumbleBlock *)malloc(sizeof(GAM_tduRumbleBlock) + ulSize);

    if (p_uBlock == NULL)
        return NULL;
    memset(p_uBlock + 1, 0, ulSize);
    p_uBlock->p_uNext = gs_p_uRumbleLevelBlock;
    gs_p_uRumbleLevelBlock = p_uBlock;
    return p_uBlock + 1;
}

#define C_lNbRumbleSites    ((long)(sizeof(gs_a_stRumbleSite) / sizeof(gs_a_stRumbleSite[0])))
#define C_lMaxRumbleTrees   C_lNbRumbleSites

static tdstNodeInterpret *gs_a_p_stRumbleFixTree[C_lMaxRumbleTrees];
static long gs_lNbRumbleFixTrees;
static tdstNodeInterpret *gs_a_p_stRumbleLevelTree[C_lMaxRumbleTrees];
static long gs_lNbRumbleLevelTrees;

static long fn_lRumbleTreeLength(tdstNodeInterpret *p_stTree)
{
    long l = 0;

    while (!M_IsTheEndOfTree(p_stTree + l))
        l++;
    return l + 1;
}

static ACP_tdxBool fn_bIsRumbleTree(tdstNodeInterpret *p_stTree)
{
    long l;

    for (l = 0; l < gs_lNbRumbleFixTrees; l++)
        if (gs_a_p_stRumbleFixTree[l] == p_stTree)
            return TRUE;
    for (l = 0; l < gs_lNbRumbleLevelTrees; l++)
        if (gs_a_p_stRumbleLevelTree[l] == p_stTree)
            return TRUE;
    return FALSE;
}

/* One patch node; FALSE when what it names is not there */
static ACP_tdxBool fn_bSetRumbleNode(tdstNodeInterpret *p_stNode, const GAM_tdstRumbleNode *p_stPatch,
                                     tdstNodeInterpret *p_stOld, long lNbOld, AI_tdstAIModel *p_stModel,
                                     tdstEngineObject *p_stObject, tdstScriptAI *p_stReflex)
{
    tdstScriptAI *p_stScript;

    memset(p_stNode, 0, sizeof(*p_stNode));
    switch (p_stPatch->ucOp)
    {
    case GAM_C_ucRumbleCopy:
        if ((long)p_stPatch->ulValue >= lNbOld || p_stOld[p_stPatch->ulValue].eType != p_stPatch->eType)
            return FALSE;
        *p_stNode = p_stOld[p_stPatch->ulValue];
        break;
    case GAM_C_ucRumbleCall:
        p_stNode->uId.eProcedureId = (enum tdeProcedureId_)GAM_C_uwProcedureRumble;
        break;
    case GAM_C_ucRumbleState:
    {
        tdxHandleToFamilyList hFamily;
        tdxHandleToState      hState = NULL;
        long                  i;

        if (p_stObject->h_3dData == NULL || (hFamily = p_stObject->h_3dData->h_Family) == NULL
            || (long)p_stPatch->ulValue >= (long)LST2_M_StaticGetNumberOfElements(&hFamily->hForStateArray))
            return FALSE;
        LST2_M_StaticGetElementNumber(&hFamily->hForStateArray, hState, (long)p_stPatch->ulValue, i);
        if (hState == NULL)
            return FALSE;
        p_stNode->uParam.tdxstHandleToState = hState;
        break;
    }
    case GAM_C_ucRumbleMacroRef:
        if (p_stModel->p_stListOfMacro == NULL || p_stPatch->ulValue >= p_stModel->p_stListOfMacro->ucNbMacro)
            return FALSE;
        p_stNode->uParam.p_stMacro = &p_stModel->p_stListOfMacro->p_stMacro[p_stPatch->ulValue];
        break;
    case GAM_C_ucRumbleComport:
    case GAM_C_ucRumbleReflexComport:
        p_stScript = (p_stPatch->ucOp == GAM_C_ucRumbleComport) ? p_stModel->p_stScriptAIIntell : p_stReflex;
        if (p_stScript == NULL || p_stPatch->ulValue >= p_stScript->ulNbComport)
            return FALSE;
        p_stNode->uParam.pComport = (tdstComport *)p_stScript->p_stComport + p_stPatch->ulValue;
        break;
    default:
        if (p_stPatch->eType == E_ti_Real)
            memcpy(&p_stNode->uParam.xValue, &p_stPatch->ulValue, sizeof(float));
        else
            p_stNode->uParam.ulValue = p_stPatch->ulValue;
        break;
    }
    p_stNode->eType        = p_stPatch->eType;
    p_stNode->ucDepth      = p_stPatch->ucDepth;
    p_stNode->uwNodeToSkip = 0;
    return TRUE;
}

/* The tree of the patches [lFirst, lLast) (one tree, in node order); NULL when it does not fit */
static tdstNodeInterpret *fn_p_stRumbleTree(tdstNodeInterpret *p_stTree, long lFirst, long lLast,
                                               AI_tdstAIModel *p_stModel, tdstEngineObject *p_stObject,
                                               tdstScriptAI *p_stReflex)
{
    tdstNodeInterpret *p_stNew;
    long lNb = fn_lRumbleTreeLength(p_stTree), lSize = lNb, lSite, l = 0, k = 0, a;

    for (lSite = lFirst; lSite < lLast; lSite++)
    {
        const GAM_tdstRumbleSite *p_stSite = &gs_a_stRumbleSite[lSite];

        if (p_stSite->lNbNodes != lNb || p_stSite->lBegin < l || p_stSite->lEnd < p_stSite->lBegin
            || p_stSite->lEnd >= lNb)
            return NULL;
        l = p_stSite->lEnd;
        lSize += p_stSite->wNbNodes - (p_stSite->lEnd - p_stSite->lBegin);
    }
    if ((p_stNew = (tdstNodeInterpret *)malloc((size_t)lSize * sizeof(tdstNodeInterpret))) == NULL)
        return NULL;
    for (l = 0, lSite = lFirst; l < lNb; )
    {
        if (lSite < lLast && gs_a_stRumbleSite[lSite].lBegin == l)
        {
            const GAM_tdstRumbleSite *p_stSite = &gs_a_stRumbleSite[lSite++];

            for (a = 0; a < p_stSite->wNbNodes; a++)
            {
                if (!fn_bSetRumbleNode(&p_stNew[k++], &gs_a_stRumbleNode[p_stSite->wFirst + a], p_stTree, lNb,
                                       p_stModel, p_stObject, p_stReflex))
                {
                    free(p_stNew);
                    return NULL;
                }
            }
            l = p_stSite->lEnd;
            continue;
        }
        p_stNew[k] = p_stTree[l++];
        p_stNew[k++].uwNodeToSkip = 0;
    }
    return p_stNew;
}

/* The tree a site names in a model, NULL if the model has none there */
static tdstTreeInterpret *fn_p_stRumbleSiteTree(AI_tdstAIModel *p_stModel, const GAM_tdstRumbleSite *p_stSite,
                                                  tdstTreeInterpret **p_p_stCurrent)
{
    tdstScriptAI *p_stScript;
    tdstComport  *p_stComport;

    *p_p_stCurrent = NULL;
    if (p_stSite->ucKind == GAM_C_ucRumbleMacro)
    {
        tdstListOfMacro *p_stList = p_stModel->p_stListOfMacro;
        tdstMacro       *p_stMacro;

        if (p_stList == NULL || p_stSite->ucBehaviour >= p_stList->ucNbMacro)
            return NULL;
        p_stMacro = &p_stList->p_stMacro[p_stSite->ucBehaviour];
        *p_p_stCurrent = p_stMacro->p_stCurrentTree;
        return p_stMacro->p_stInitTree;
    }
    p_stScript = (p_stSite->ucKind == GAM_C_ucRumbleIntel) ? p_stModel->p_stScriptAIIntell : p_stModel->p_stScriptAIReflex;
    if (p_stScript == NULL || p_stSite->ucBehaviour >= p_stScript->ulNbComport)
        return NULL;
    p_stComport = (tdstComport *)p_stScript->p_stComport + p_stSite->ucBehaviour;
    if (p_stSite->ucRule >= p_stComport->ucNbRules)
        return NULL;
    return &p_stComport->p_stRules[p_stSite->ucRule];
}

static void fn_vRumbleModel(AI_tdstAIModel *p_stModel, const char *szModel, tdstEngineObject *p_stObject,
                            tdstScriptAI *p_stReflex)
{
    long lFirst, lLast;

    for (lFirst = 0; lFirst < C_lNbRumbleSites; lFirst = lLast)
    {
        const GAM_tdstRumbleSite *p_stSite = &gs_a_stRumbleSite[lFirst];
        tdstTreeInterpret *p_stTree, *p_stCurrent;
        tdstNodeInterpret *p_stOld, *p_stNew;

        for (lLast = lFirst + 1; lLast < C_lNbRumbleSites
             && strcmp(gs_a_stRumbleSite[lLast].szModel, p_stSite->szModel) == 0
             && gs_a_stRumbleSite[lLast].ucKind == p_stSite->ucKind
             && gs_a_stRumbleSite[lLast].ucBehaviour == p_stSite->ucBehaviour
             && gs_a_stRumbleSite[lLast].ucRule == p_stSite->ucRule; lLast++)
        {
        }
        if (strcmp(p_stSite->szModel, szModel) != 0)
            continue;
        if ((p_stTree = fn_p_stRumbleSiteTree(p_stModel, p_stSite, &p_stCurrent)) == NULL
            || (p_stOld = p_stTree->p_stNodeInterpret) == NULL || fn_bIsRumbleTree(p_stOld))
            continue;
        if (p_stSite->bFix ? gs_lNbRumbleFixTrees >= C_lMaxRumbleTrees : gs_lNbRumbleLevelTrees >= C_lMaxRumbleTrees)
            continue;
        if ((p_stNew = fn_p_stRumbleTree(p_stOld, lFirst, lLast, p_stModel, p_stObject, p_stReflex)) == NULL)
            continue;
        if (p_stSite->bFix)
            gs_a_p_stRumbleFixTree[gs_lNbRumbleFixTrees++] = p_stNew;
        else
            gs_a_p_stRumbleLevelTree[gs_lNbRumbleLevelTrees++] = p_stNew;
        p_stTree->p_stNodeInterpret = p_stNew;
        /* a macro's current script runs the init one until the script changes it */
        if (p_stCurrent != NULL && p_stCurrent != p_stTree && p_stCurrent->p_stNodeInterpret == p_stOld)
            p_stCurrent->p_stNodeInterpret = p_stNew;
    }
}

/* The added reflex script of a model, made at its first actor; NULL if it gets none */
static GAM_tdstRumbleScript *fn_p_stRumbleScript(AI_tdstAIModel *p_stModel, const char *szModel,
                                                 tdstEngineObject *p_stObject)
{
    const GAM_tdstRumbleReflex *p_stRow;
    GAM_tdstRumbleScript       *p_stEntry;
    tdstScriptAI            *p_stScript;
    tdstComport             *a_stComport;
    tdstTreeInterpret       *a_stRule;
    long                        l, r, a;

    for (l = 0; l < gs_lNbRumbleScripts; l++)
        if (gs_a_stRumbleScript[l].p_stModel == p_stModel)
            return &gs_a_stRumbleScript[l];
    for (l = 0; l < C_lNbRumbleReflexes && strcmp(gs_a_stRumbleReflex[l].szModel, szModel) != 0; l++)
    {
    }
    /* the model's own reflex script (the Dreamcast's data) is kept */
    if (l == C_lNbRumbleReflexes || p_stModel->p_stScriptAIReflex != NULL || gs_lNbRumbleScripts >= C_lNbRumbleReflexes)
        return NULL;
    p_stRow = &gs_a_stRumbleReflex[l];
    p_stScript  = (tdstScriptAI *)fn_p_vRumbleLevelAlloc(sizeof(tdstScriptAI));
    a_stComport = (tdstComport *)fn_p_vRumbleLevelAlloc(p_stRow->ucNbBehaviours * sizeof(tdstComport));
    a_stRule    = (tdstTreeInterpret *)fn_p_vRumbleLevelAlloc(p_stRow->wNbRules * sizeof(tdstTreeInterpret));
    if (p_stScript == NULL || a_stComport == NULL || a_stRule == NULL)
        return NULL;
    p_stScript->p_stComport            = a_stComport;
    p_stScript->ulNbComport            = p_stRow->ucNbBehaviours;
    p_stScript->ulNoComportInitDefault = (size_t)&a_stComport[p_stRow->ucInitial];
    p_stScript->ucActionTableNbEntry   = p_stRow->ucActionTable;
    for (r = 0; r < p_stRow->wNbRules; r++)
    {
        const GAM_tdstRumbleRule *p_stRule = &gs_a_stRumbleReflexRule[p_stRow->wFirstRule + r];
        tdstComport           *p_stComport = &a_stComport[p_stRule->ucBehaviour];
        tdstNodeInterpret     *p_stNodes;

        p_stNodes = (tdstNodeInterpret *)fn_p_vRumbleLevelAlloc(p_stRule->wNbNodes * sizeof(tdstNodeInterpret));
        if (p_stNodes == NULL)
            return NULL;
        for (a = 0; a < p_stRule->wNbNodes; a++)
            if (!fn_bSetRumbleNode(&p_stNodes[a], &gs_a_stRumbleNode[p_stRule->wFirst + a], NULL, 0, p_stModel,
                                   p_stObject, p_stScript))
                return NULL;
        /* the rules of a behaviour are consecutive */
        if (p_stComport->p_stRules == NULL)
            p_stComport->p_stRules = &a_stRule[r];
        p_stComport->ucNbRules++;
        a_stRule[r].p_stNodeInterpret = p_stNodes;
    }
    p_stEntry = &gs_a_stRumbleScript[gs_lNbRumbleScripts++];
    p_stEntry->p_stModel  = p_stModel;
    p_stEntry->p_stScript = p_stScript;
    return p_stEntry;
}

/* An actor of a model with an added script gets a reflex of it, in its initial behaviour */
static void fn_vRumbleReflex(AI_tdstMind *p_stMind, GAM_tdstRumbleScript *p_stEntry)
{
    tdstIntelligence *p_stReflex;
    char                *p_cBlock;
    unsigned char        ucNbEntries = p_stEntry->p_stScript->ucActionTableNbEntry;

    if (p_stMind->p_stReflex != NULL)
        return;
    p_cBlock = (char *)fn_p_vRumbleLevelAlloc(sizeof(tdstIntelligence) + sizeof(tdstActionTable)
                                              + ucNbEntries * sizeof(tdstActionTableEntry));
    if (p_cBlock == NULL)
        return;
    p_stReflex = fn_p_stSimulateAllocIntelligence(&p_cBlock, &p_stEntry->p_stScript, ucNbEntries);
    if (p_stReflex == NULL)
        return;
    fn_vReinitComport(p_stReflex);
    p_stMind->p_stReflex = p_stReflex;
}

static void fn_vRumbleWalk(HIE_tdstSuperObject *p_stSO)
{
    HIE_tdstSuperObject *p_stChild;

    if (p_stSO == NULL)
        return;
    if (p_stSO->ulTypeOfLinkedObject == HIE_C_ulActor && p_stSO->hLinkedObject.p_Void != NULL)
    {
        tdstEngineObject *p_stObject = (tdstEngineObject *)p_stSO->hLinkedObject.p_Void;
        struct tdstBrain_     *p_stBrain = (struct tdstBrain_ *)p_stObject->h_Brain;

        if (p_stObject->h_StandardGame != NULL && p_stBrain != NULL && p_stBrain->p_stMind != NULL
            && p_stBrain->p_stMind->p_stAIModel != NULL)
        {
            tdhHandleToObjectTypeElement hElement;
            unsigned long ulIndex;

            LST2_M_DynamicGetElementNumber(&g_stObjectTypes.hModelType, hElement,
                                           (unsigned long)p_stObject->h_StandardGame->otObjectModelType, ulIndex);
            if (hElement != NULL && hElement->szName != NULL)
            {
                AI_tdstAIModel       *p_stModel = p_stBrain->p_stMind->p_stAIModel;
                GAM_tdstRumbleScript *p_stEntry = fn_p_stRumbleScript(p_stModel, hElement->szName, p_stObject);

                fn_vRumbleModel(p_stModel, hElement->szName, p_stObject,
                                p_stEntry != NULL ? p_stEntry->p_stScript : NULL);
                if (p_stEntry != NULL)
                    fn_vRumbleReflex(p_stBrain->p_stMind, p_stEntry);
            }
        }
    }
    for (p_stChild = p_stSO->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn)
        fn_vRumbleWalk(p_stChild);
}

void GAM_fn_vRumbleAfterLoad(void)
{
    /* the trees of the previous level went with its memory */
    while (gs_lNbRumbleLevelTrees > 0)
        free(gs_a_p_stRumbleLevelTree[--gs_lNbRumbleLevelTrees]);
    while (gs_p_uRumbleLevelBlock != NULL)
    {
        GAM_tduRumbleBlock *p_uNext = gs_p_uRumbleLevelBlock->p_uNext;

        free(gs_p_uRumbleLevelBlock);
        gs_p_uRumbleLevelBlock = p_uNext;
    }
    gs_lNbRumbleScripts = 0;
    GAM_fn_vStopRumble();
    fn_vRumbleWalk(gp_stDynamicWorld);
    fn_vRumbleWalk(gp_stInactiveDynamicWorld);
}
