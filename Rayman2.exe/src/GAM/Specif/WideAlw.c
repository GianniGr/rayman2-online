/*
 =======================================================================================
  Name        : WideAlw.c
  Description : level data for targets with wide pointers: the always structure (the models'
                list and the arrays of the generated always), built from the 32-bit images
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original engine:
                GAM/Always.c, fn_vFirstInitAlwaysStructure, fn_vAddAnAlwaysModel)

  The level's .gpt holds g_stAlways (GAM/Initeng.c reads it whole, then the models' first and
  last element). The original allocates the arrays at the level's first init; the PC's image
  holds them initialised: the super-objects (each linked to its engine object), the engine
  objects (their standard game, 3D data and brain) and the generators. They are built before
  the hierarchy (a generated always may be in it), the engine objects first (a super-object's
  matrix lies in its engine object's 3D data). The models' list is built as the family list
  is (GAM/Specif/WideFml.c): from the last element back through the previous elements, the
  father the engine's anchor; it is built before the arrays, as the original's
  fn_vWideInitMindForAlways sizes each generated always's mind from the models' minds: a buffer
  the engine fills at a creation (fn_vSimulateMindAllocationFromAnotherMind), filled with its
  index + 1 until then. The PC engine has neither function (the image holds the buffers): both
  are the original's, the size counted in the native structures.
 =======================================================================================
 */

#include <stdlib.h>
#include <string.h>

#include "GAM/Always.h"
#include "GAM/Specif/PC_Session.h"
#include "AI.h"
#include "AI/AI_Struc.h"
#include "AI/ActTable.h"
#include "AI/DsgMem.h"
#define D_AlwAct_StructureDefine
#include "GAM/AlwAct.h"
#include "GAM/Specif/WideLoad.h"

/* tdstAlwaysModelList, retail layout (0x14 bytes) */
#define C_ulAlwaysModelPrevBrother      0x04
#define C_ulAlwaysModelObjectModelType  0x0C
#define C_ulAlwaysModelAlwaysObject     0x10

#define C_lMaxAlwaysModels              0x10000

/* tdstAlwaysActiveCharacter, retail layout (0x10 bytes) */
#define C_ulAlwaysActiveSuperObject     0x00
#define C_ulAlwaysActiveNextBrother     0x04
#define C_lMaxAlwaysActive              0x10000

/* tdstEngineObject and struct tdstBrain_, retail layout: the generated always's mind */
#define C_ulSizeofCharacter             0x38
#define C_ulCharacterBrain              0x0C
#define C_ulBrainMind                   0x00

/* the models' list as built here */
static LST2_M_DynamicAnchorDeclaration(ALW_tdxHandleToModelList) gs_stModelList;

static unsigned long gs_ulAlwaysMindSize;     /* this level's size of a generated always's mind */

/* the original's (AI/AIBase/AI_Proto.c); AI/AI_Proto.h declares it, the PC defines none */
unsigned long fn_ulGetSizeOfMindWithoutAIModel(AI_tdxHandleToMind p_stMind)
{
    unsigned long ulSize = 0;
    tdstIntelligence *p_stIntelligenceOrReflex;

    if (p_stMind == NULL)
        return 0;
    /* Mind structure */
    ulSize += sizeof(AI_tdstMind);
    /* Intelligence structure */
    p_stIntelligenceOrReflex = AI_M_p_stGetIntelligence(p_stMind);
    if (p_stIntelligenceOrReflex != NULL)
    {
        ulSize += sizeof(tdstIntelligence);
        ulSize += sizeof(tdstActionTable);
        ulSize += sizeof(tdstActionTableEntry) * M_ActionTableNbEntries(p_stIntelligenceOrReflex);
    }
    /* Reflex structure */
    p_stIntelligenceOrReflex = AI_M_p_stGetReflex(p_stMind);
    if (p_stIntelligenceOrReflex != NULL)
    {
        ulSize += sizeof(tdstIntelligence);
        ulSize += sizeof(tdstActionTable);
        ulSize += sizeof(tdstActionTableEntry) * M_ActionTableNbEntries(p_stIntelligenceOrReflex);
    }
    /* DsgMem */
    if (p_stMind->p_stAIModel != NULL && AI_M_GetDsgVarModel(p_stMind) != NULL && M_GetDsgVarSize(p_stMind) != 0)
    {
        ulSize += sizeof(tdstDsgMem);
        ulSize += M_GetDsgVarSize(p_stMind);
        if (M_GetDsgMem(p_stMind) != NULL && M_GetDsgMemBufferInit(p_stMind) != NULL)
            ulSize += M_GetDsgVarSize(p_stMind);
    }
    return ulSize;
}

/* the original's (GAM/Always.c), on the image's engine objects: each generated always's mind a
   buffer of the models' largest mind, filled with its index + 1 */
static void fn_vWideInitMindForAlways(SNA_tdxWideAddress _xEngineObjects, unsigned long _ulMax)
{
    ALW_tdxHandleToModelList hModel;
    AI_tdstMind *hMind;
    unsigned char *d_ucMind;
    SNA_tdxWideAddress xBrain;
    SNA_tdxWideAddress xMind;
    unsigned long ulTmpSize;
    unsigned long i;

    gs_ulAlwaysMindSize = 0;
    for (hModel = LST2_M_DynamicGetFirstElement(&gs_stModelList); hModel != NULL; hModel = LST2_M_DynamicGetNextElement(hModel))
    {
        if (hModel->p_stAlwaysObject == NULL || hModel->p_stAlwaysObject->h_Brain == NULL)
            continue;
        hMind = ((struct tdstBrain_ *)hModel->p_stAlwaysObject->h_Brain)->p_stMind;
        ulTmpSize = fn_ulGetSizeOfMindWithoutAIModel(hMind);
        if (ulTmpSize > gs_ulAlwaysMindSize)
            gs_ulAlwaysMindSize = ulTmpSize;
    }
    if (gs_ulAlwaysMindSize == 0 || _xEngineObjects == 0)
        return;
    for (i = 0; i < _ulMax; i++)
    {
        xBrain = SNA_fn_xWideReadPointer(_xEngineObjects + C_ulSizeofCharacter * i + C_ulCharacterBrain);
        xMind = xBrain == 0 ? 0 : SNA_fn_ulWideReadDword(xBrain + C_ulBrainMind);
        if (xMind == 0 || SNA_fn_p_vWideFind(xMind, eWideKindAlwaysMind) != NULL)
            continue;
        d_ucMind = (unsigned char *)SNA_fn_p_vWideAlloc(xMind, gs_ulAlwaysMindSize);
        if (d_ucMind == NULL)
            continue;
        memset(d_ucMind, (int)(i + 1), gs_ulAlwaysMindSize);
        SNA_fn_bWideRemember(xMind, eWideKindAlwaysMind, d_ucMind);
    }
}

static ALW_tdxHandleToModelList fn_h_LoadAlwaysModel(SNA_tdxWideAddress _xModel)
{
    ALW_tdxHandleToModelList hModel;

    if (_xModel == 0)
        return NULL;
    hModel = (ALW_tdxHandleToModelList)SNA_fn_p_vWideFind(_xModel, eWideKindAlwaysModel);
    if (hModel != NULL)
        return hModel;
    hModel = (ALW_tdxHandleToModelList)SNA_fn_p_vWideAlloc(_xModel, sizeof(struct tdstAlwaysModelList_));
    if (hModel == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xModel, eWideKindAlwaysModel, hModel);
    /* next, previous and father: set by the list */
    hModel->otObjectModelType = SNA_fn_lWideReadLong(_xModel + C_ulAlwaysModelObjectModelType);
    hModel->p_stAlwaysObject = fn_p_stLoadCharacter(SNA_fn_xWideReadPointer(_xModel + C_ulAlwaysModelAlwaysObject));
    return hModel;
}

/* the models from the last one back (GAM/Initeng.c's order), added in their order */
static void fn_vLoadAlwaysModelList(SNA_tdxWideAddress _xLastModel)
{
    ALW_tdxHandleToModelList hModel;
    SNA_tdxWideAddress *d_xModel;
    SNA_tdxWideAddress xModel;
    long lNbModels = 0;

    for (xModel = _xLastModel; xModel != 0 && lNbModels < C_lMaxAlwaysModels; lNbModels++)
        xModel = SNA_fn_xWideReadPointer(xModel + C_ulAlwaysModelPrevBrother);
    d_xModel = (SNA_tdxWideAddress *)malloc(lNbModels * sizeof(SNA_tdxWideAddress) + 1);
    if (d_xModel == NULL)
        return;
    xModel = _xLastModel;
    for (lNbModels = 0; xModel != 0 && lNbModels < C_lMaxAlwaysModels; lNbModels++)
    {
        d_xModel[lNbModels] = xModel;
        xModel = SNA_fn_xWideReadPointer(xModel + C_ulAlwaysModelPrevBrother);
    }
    memset(&gs_stModelList, 0, sizeof(gs_stModelList));
    while (lNbModels > 0)
    {
        hModel = fn_h_LoadAlwaysModel(d_xModel[--lNbModels]);
        if (hModel == NULL)
            continue;
        LST2_M_DynamicInitElement(hModel);
        LST2_M_DynamicAddTail(&gs_stModelList, hModel);
    }
    free(d_xModel);
    for (hModel = LST2_M_DynamicGetFirstElement(&gs_stModelList); hModel != NULL; hModel = LST2_M_DynamicGetNextElement(hModel))
        hModel->hFatherDyn = (void *)&g_stAlways.ALW_h_LstAlwaysModel;
}

/* g_stAlways's dwords as the level's .gpt holds them (GAM_C_ulWideAlways* index them) and the
   models' last element, read after them (the block's anchor is not the engine's) */
void GAM_fn_vWideLoadAlways(const unsigned long *_a_ulAlways, SNA_tdxWideAddress _xLastModel)
{
    unsigned long ulMax = _a_ulAlways[GAM_C_ulWideAlwaysMaxNumber];
    SNA_tdxWideAddress xEngineObjects = (SNA_tdxWideAddress)_a_ulAlways[GAM_C_ulWideAlwaysEngineObjectInit];
    SNA_tdxWideAddress xSuperObjects = (SNA_tdxWideAddress)_a_ulAlways[GAM_C_ulWideAlwaysSuperObject];
    struct tdstEngineObject_ *d_stEngineObject;
    HIE_tdstSuperObject *d_stSuperObject;
    HIE_tdxHandleToSuperObject *d_hGenerator;
    void **d_p_vOld;
    SNA_tdxWideAddress xGenerators;
    unsigned long ulIndex;

    /* the two arrays the engine walks as one, before the models may reach an element */
    d_stEngineObject = GAM_fn_d_stWideReserveCharacterArray(xEngineObjects, ulMax);
    d_stSuperObject = HIE_fn_p_stWideReserveSuperObjectTab(xSuperObjects, ulMax);
    fn_vLoadAlwaysModelList(_xLastModel);
    fn_vWideInitMindForAlways(xEngineObjects, ulMax);
    GAM_fn_vWideFillCharacterArray(d_stEngineObject, xEngineObjects, ulMax);
    HIE_fn_vWideFillSuperObjectTab(d_stSuperObject, xSuperObjects, ulMax);
    xGenerators = (SNA_tdxWideAddress)_a_ulAlways[GAM_C_ulWideAlwaysGenerator];
    d_hGenerator = (HIE_tdxHandleToSuperObject *)GAM_fn_d_p_vWideNewPointers(xGenerators, ulMax, &d_p_vOld);
    for (ulIndex = 0; d_hGenerator != NULL && ulIndex < ulMax; ulIndex++)
        d_hGenerator[ulIndex] = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xGenerators + 4 * ulIndex));
}

static tdxHandleToAlwaysActiveCharacterNode fn_h_LoadAlwaysActiveCharacterNode(SNA_tdxWideAddress _xNode)
{
    tdstAlwaysActiveCharacter *p_stNode;

    p_stNode = (tdstAlwaysActiveCharacter *)SNA_fn_p_vWideFind(_xNode, eWideKindAlwaysActiveCharacter);
    if (p_stNode != NULL)
        return p_stNode;
    p_stNode = (tdstAlwaysActiveCharacter *)SNA_fn_p_vWideAlloc(_xNode, sizeof(tdstAlwaysActiveCharacter));
    if (p_stNode == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xNode, eWideKindAlwaysActiveCharacter, p_stNode);
    /* next, previous and father: set by the list */
    fn_vSetCharacterInAlwaysActiveCharacterNode(p_stNode,
        fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(_xNode + C_ulAlwaysActiveSuperObject)));
    return p_stNode;
}

/* The engine structure's always-active characters (GAM/AlwAct.c reads the list until the
   level's desinit resets it): from its first element through the next ones, added in their
   order. Built in a list of its own: on x86 the engine's anchor is the engine's read; each
   node's father is the engine's anchor (the image's is the retail exe's address, no slot). */
void GAM_fn_vWideLoadAlwaysActiveCharacters(SNA_tdxWideAddress _xFirstNode)
{
    LST2_M_DynamicAnchorDeclaration(tdxHandleToAlwaysActiveCharacterNode) stList;
    tdxHandleToAlwaysActiveCharacterNode hNode;
    SNA_tdxWideAddress xNode;
    long lNbNodes;

    memset(&stList, 0, sizeof(stList));
    xNode = _xFirstNode;
    for (lNbNodes = 0; xNode != 0 && lNbNodes < C_lMaxAlwaysActive; lNbNodes++)
    {
        hNode = fn_h_LoadAlwaysActiveCharacterNode(xNode);
        if (hNode != NULL)
        {
            LST2_M_DynamicInitElement(hNode);
            LST2_M_DynamicAddTail(&stList, hNode);
        }
        xNode = SNA_fn_xWideReadPointer(xNode + C_ulAlwaysActiveNextBrother);
    }
    for (hNode = LST2_M_DynamicGetFirstElement(&stList); hNode != NULL; hNode = LST2_M_DynamicGetNextElement(hNode))
        hNode->hFatherDyn = &g_stEngineStructure.hAlwaysActiveCharactersList;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckAlwaysModel(void *_p_vNative, void *_p_vEngine)
{
    struct tdstAlwaysModelList_ *p_stN = (struct tdstAlwaysModelList_ *)_p_vNative;
    struct tdstAlwaysModelList_ *p_stE = (struct tdstAlwaysModelList_ *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindAlwaysModel);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindAlwaysModel);
    GAM_M_vWideCheckValue(p_stN, p_stE, hFatherDyn);
    GAM_M_vWideCheckValue(p_stN, p_stE, otObjectModelType);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stAlwaysObject, eWideKindCharacter);
}

/* a generated always's mind: the buffer byte for byte, its size the image's allocation's */
void GAM_fn_vWideCheckAlwaysMind(void *_p_vNative, void *_p_vEngine)
{
    SNA_tdxWideAddress xMind = SNA_fn_xWideSource(_p_vEngine);
    unsigned long ulAllocated = xMind == 0 ? 0 : 4 * (SNA_fn_ulWideReadDword(xMind - 4) - 1);

    GAM_fn_vWideCheckField((unsigned char)(ulAllocated >= gs_ulAlwaysMindSize && ulAllocated < gs_ulAlwaysMindSize + 4),
                           "size");
    GAM_fn_vWideCheckField((unsigned char)(memcmp(_p_vNative, _p_vEngine, gs_ulAlwaysMindSize) == 0), "buffer");
}

/* the father is not compared: the engine's is the retail exe's address (no slot) */
void GAM_fn_vWideCheckAlwaysActiveCharacter(void *_p_vNative, void *_p_vEngine)
{
    tdstAlwaysActiveCharacter *p_stN = (tdstAlwaysActiveCharacter *)_p_vNative;
    tdstAlwaysActiveCharacter *p_stE = (tdstAlwaysActiveCharacter *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hAlwActSuperObject, eWideKindSuperObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindAlwaysActiveCharacter);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindAlwaysActiveCharacter);
}
