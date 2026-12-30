/*
 =======================================================================================
  Name        : WideRule.c
  Description : level data for targets with wide pointers: the mind of a brain, its AI model,
                scripts (behaviours, rules, schedules, node lists, macros), intelligence and
                reflex, built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit
                data"; the original engine's console loader: AI/AIBase/Specif/u_RdRule.c,
                fn_p_stLoadBrain, fn_pstLoadAIModel, fn_pstLoadScriptAI, ...)
 =======================================================================================
 */

#include <stddef.h>
#include <string.h>

#include "GAM.h"
#include "AI.h"
#include "AI/DsgMem.h"
#include "AI/AI_Struc.h"
#include "AI/EnumType.h"
#include "AI/StrIntel.h"
#include "AI/ActTable.h"
#include "GAM/Specif/WideLoad.h"

/* AI_tdstMind, retail layout (0x14 bytes) */
#define C_ulMindAIModel                 0x00
#define C_ulMindIntelligence            0x04
#define C_ulMindReflex                  0x08
#define C_ulMindDsgMem                  0x0C
#define C_ulMindDoingIntel              0x10

/* AI_tdstAIModel, retail layout (0x14 bytes: measured, the images' model allocations; the PC
   has no CFast block) */
#define C_ulAIModelScriptAIIntell       0x00
#define C_ulAIModelScriptAIReflex       0x04
#define C_ulAIModelDsgVar               0x08
#define C_ulAIModelListOfMacro          0x0C
#define C_ulAIModelSecondPassDone       0x10

/* tdstListOfMacro, retail layout (0x08 bytes) */
#define C_ulListOfMacroMacro            0x00
#define C_ulListOfMacroNbMacro          0x04

/* tdstScriptAI, retail layout (0x10 bytes) */
#define C_ulScriptAIComport             0x00
#define C_ulScriptAINbComport           0x04
#define C_ulScriptAINoComportInitDefault 0x08    /* a behaviour, held in an unsigned long */
#define C_ulScriptAIActionTableNbEntry  0x0C

/* tdstComport, retail layout (0x0C bytes, the stride of a script AI's array) */
#define C_ulComportRules                0x00
#define C_ulComportSchedule             0x04
#define C_ulComportNbRules              0x08
#define C_ulSizeofComport               0x0C

/* tdstTreeInterpret, retail layout (0x04 bytes) */
#define C_ulTreeNodeInterpret           0x00
#define C_ulSizeofTree                  0x04

/* tdstNodeInterpret, retail layout (0x08 bytes) */
#define C_ulNodeParam                   0x00
#define C_ulNodeNodeToSkip              0x04
#define C_ulNodeDepth                   0x06
#define C_ulNodeType                    0x07
#define C_ulSizeofNode                  0x08
#define C_lMaxNodes                     100000  /* a node list ends with depth 0 */

/* tdstMacro, retail layout (0x08 bytes) */
#define C_ulMacroInitTree               0x00
#define C_ulMacroCurrentTree            0x04
#define C_ulSizeofMacro                 0x08

/* tdstIntelligence, retail layout (0x18 bytes) */
#define C_ulIntelligenceScriptAI        0x00    /* the model's field that holds the script AI */
#define C_ulIntelligenceCurrentSchedule 0x04
#define C_ulIntelligenceCurrentComport  0x08
#define C_ulIntelligencePrevComport     0x0C
#define C_ulIntelligenceActionTable     0x10
#define C_ulIntelligenceNoComportInit   0x14    /* a behaviour, held in an unsigned long */

/* tdstActionTable, retail layout (0x08 bytes) */
#define C_ulActionTableEntry            0x00
#define C_ulActionTableNbEntries        0x04
#define C_ulActionTableNbEntriesUsed    0x05
#define C_ulActionTableCurrentEntry     0x06
#define C_ulActionTablePad              0x07

/* tdstActionTableEntry, retail layout (0x68 bytes) */
#define C_ulActionEntryParam            0x00
#define C_ulSizeofActionParam           0x0C    /* tduGetSetParam, C_MAX_NB_PARAM of them */
#define C_ulActionEntryNode             0x60
#define C_ulActionEntryUsed             0x64
#define C_ulActionEntryNumRule          0x65
#define C_ulActionEntryUseDefaultActionReturn 0x66
#define C_ulActionEntryNewActionReturn  0x67
#define C_ulSizeofActionEntry           0x68

static unsigned long gs_ulNodeMismatches;
static unsigned long gs_ulActionSlots;

/* a node type whose parameter is a pointer (tdeTypeInterpret, AI/DefType.h); a sound event's
   is relocated by the sound table (.rts), not by the block's */
static unsigned char fn_bIsPointerNodeType(unsigned char ucType)
{
    switch (ucType)
    {
    case E_ti_Button: case E_ti_String: case E_ti_LipsSynchroRef: case E_ti_FamilyRef:
    case E_ti_PersoRef: case E_ti_ActionRef: case E_ti_SuperObjectRef: case E_ti_WayPointRef:
    case E_ti_ComportRef: case E_ti_ModuleRef: case E_ti_ObjectTableRef: case E_ti_GameMaterialRef:
    case E_ti_ParticleGenerator: case E_ti_ModelRef: case E_ti_Light: case E_ti_Graph:
    case E_ti_MacroRef: case E_ti_SoundEventRef:
        return 1;
    default:
        return 0;
    }
}

/* the kind of a pointer parameter whose objects have a loader; none for the others (deferred) */
static unsigned long fn_ulNodeKind(unsigned char ucType)
{
    switch (ucType)
    {
    case E_ti_PersoRef:         return eWideKindCharacter;
    case E_ti_SuperObjectRef:   return eWideKindSuperObject;
    case E_ti_ComportRef:       return eWideKindComport;
    case E_ti_ModelRef:         return eWideKindAIModel;
    case E_ti_MacroRef:         return eWideKindMacro;
    case E_ti_ActionRef:        return eWideKindState;
    case E_ti_ObjectTableRef:   return eWideKindObjectsTable;
    case E_ti_FamilyRef:        return eWideKindFamily;
    case E_ti_GameMaterialRef:  return eWideKindGameMaterial;
    case E_ti_Light:            return eWideKindLight;
    case E_ti_String:           return eWideKindString;
    case E_ti_WayPointRef:      return eWideKindWayPoint;
    case E_ti_Graph:            return eWideKindGraph;
    case E_ti_Button:           return eWideKindEntryElement;
    default:                    return eWideKindNone;
    }
}

/*----------------------------------------------------------------------------------------*/
/* scripts                                                                                 */
/*----------------------------------------------------------------------------------------*/


static void fn_vLoadNode(tdstNodeInterpret *p_stNode, SNA_tdxWideAddress xNode)
{
    unsigned char bPointer;
    unsigned char bSlot;
    SNA_tdxWideAddress xTarget;

    p_stNode->uwNodeToSkip = SNA_fn_uwWideReadWord(xNode + C_ulNodeNodeToSkip);
    p_stNode->ucDepth = SNA_fn_ucWideReadByte(xNode + C_ulNodeDepth);
    p_stNode->eType = SNA_fn_ucWideReadByte(xNode + C_ulNodeType);
    bPointer = fn_bIsPointerNodeType(p_stNode->eType);
    /* the block's table names every pointer parameter but a sound event's (measured) */
    bSlot = SNA_fn_bWideIsSlot(xNode + C_ulNodeParam);
    if ((unsigned char)(bPointer && p_stNode->eType != E_ti_SoundEventRef) != bSlot
        && (bSlot || SNA_fn_ulWideReadDword(xNode + C_ulNodeParam) != 0))
        gs_ulNodeMismatches++;
    if (!bPointer)
    {
        if (p_stNode->eType == E_ti_Real)
            p_stNode->uParam.xValue = SNA_fn_fWideReadFloat(xNode + C_ulNodeParam);
        else if (p_stNode->eType == E_ti_Constant)
            p_stNode->uParam.lValue = SNA_fn_lWideReadLong(xNode + C_ulNodeParam);
        else
            p_stNode->uParam.ulValue = SNA_fn_ulWideReadDword(xNode + C_ulNodeParam);
        return;
    }
    if (p_stNode->eType == E_ti_SoundEventRef)
    {
        /* the sound table's (.snd), as the engine's sound load writes it */
        SNA_fn_vWideLoadSoundEvent(&p_stNode->uParam.pSoundEvent, xNode + C_ulNodeParam);
        return;
    }
    switch (fn_ulNodeKind(p_stNode->eType))
    {
    case eWideKindCharacter:
        p_stNode->uParam.p_stEngObjValue = fn_p_stLoadCharacter(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindSuperObject:
        p_stNode->uParam.hSuperObject = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindComport:
        /* a behaviour of a script AI that may be loaded later */
        xTarget = SNA_fn_xWideReadPointer(xNode + C_ulNodeParam);
        SNA_fn_vWideLoadRef(&p_stNode->uParam.pComport, sizeof(void *), xTarget, eWideKindComport);
        break;
    case eWideKindAIModel:
        p_stNode->uParam.p_stModel = fn_pstLoadAIModel(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindMacro:
        p_stNode->uParam.p_stMacro = fn_p_stLoadMacro(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindState:
        p_stNode->uParam.tdxstHandleToState = fn_h_LoadState(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindObjectsTable:
        p_stNode->uParam.hObjectTable = fn_h_LoadObjectsTable(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindFamily:
        p_stNode->uParam.hFamily = fn_h_LoadFamily(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindGameMaterial:
        p_stNode->uParam.hGameMaterial = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindLight:
        p_stNode->uParam.p_stLight = fn_p_stLoadStaticLight(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindString:
        /* copied to its terminator (the original's fn_vReadStringNode: fn_vCreateNodeString) */
        p_stNode->uParam.szString = GAM_fn_szWideLoadString(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindWayPoint:
        p_stNode->uParam.m_hWayPoint = fn_h_LoadWaypoint(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindGraph:
        p_stNode->uParam.hGraph = fn_hLoadGraph(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    case eWideKindEntryElement:
        /* a button: an entry of the fix's input actions (IPT_fn_vLoadAllKeyActions) */
        p_stNode->uId.hInputAction = IPT_fn_hWideLoadEntryElement(SNA_fn_xWideReadPointer(xNode + C_ulNodeParam));
        break;
    default:
        break;
    }
}

/* a tree's nodes, to the end node (depth 0); every node is remembered, as the intelligence
   and the action table point into the list */
static tdstNodeInterpret *fn_pstLoadNodeList(SNA_tdxWideAddress _xNode)
{
    tdstNodeInterpret *d_stNode;
    long lNbNodes;
    long lNode;

    if (_xNode == 0)
        return NULL;
    d_stNode = (tdstNodeInterpret *)SNA_fn_p_vWideFind(_xNode, eWideKindNode);
    if (d_stNode != NULL)
        return d_stNode;
    for (lNbNodes = 1; lNbNodes < C_lMaxNodes; lNbNodes++)
    {
        if (SNA_fn_ucWideReadByte(_xNode + C_ulSizeofNode * (lNbNodes - 1) + C_ulNodeDepth) == 0)
            break;
    }
    d_stNode = (tdstNodeInterpret *)SNA_fn_p_vWideAlloc(_xNode, (unsigned long)lNbNodes * sizeof(tdstNodeInterpret));
    if (d_stNode == NULL)
        return NULL;
    for (lNode = 0; lNode < lNbNodes; lNode++)
        SNA_fn_bWideRemember(_xNode + C_ulSizeofNode * (unsigned long)lNode, eWideKindNode, &d_stNode[lNode]);
    for (lNode = 0; lNode < lNbNodes; lNode++)
        fn_vLoadNode(&d_stNode[lNode], _xNode + C_ulSizeofNode * (unsigned long)lNode);
    return d_stNode;
}

/* a single tree: a schedule, a macro's tree */
static tdstTreeInterpret *fn_pstLoadRule(SNA_tdxWideAddress _xTree)
{
    tdstTreeInterpret *p_stTree;

    if (_xTree == 0)
        return NULL;
    p_stTree = (tdstTreeInterpret *)SNA_fn_p_vWideFind(_xTree, eWideKindTree);
    if (p_stTree != NULL)
        return p_stTree;
    p_stTree = (tdstTreeInterpret *)SNA_fn_p_vWideAlloc(_xTree, sizeof(tdstTreeInterpret));
    if (p_stTree == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xTree, eWideKindTree, p_stTree);
    p_stTree->p_stNodeInterpret = fn_pstLoadNodeList(SNA_fn_xWideReadPointer(_xTree + C_ulTreeNodeInterpret));
    return p_stTree;
}

/* a behaviour's rules: an array of trees */
static tdstTreeInterpret *fn_pstLoadRulesList(SNA_tdxWideAddress _xTree, unsigned char _ucNbRules)
{
    tdstTreeInterpret *d_stTree;
    unsigned long ulRule;
    SNA_tdxWideAddress xTree;

    if (_xTree == 0 || _ucNbRules == 0)
        return fn_pstLoadRule(_xTree);
    d_stTree = (tdstTreeInterpret *)SNA_fn_p_vWideFind(_xTree, eWideKindTree);
    if (d_stTree != NULL)
        return d_stTree;
    d_stTree = (tdstTreeInterpret *)SNA_fn_p_vWideAlloc(_xTree, _ucNbRules * sizeof(tdstTreeInterpret));
    if (d_stTree == NULL)
        return NULL;
    for (ulRule = 0; ulRule < _ucNbRules; ulRule++)
        SNA_fn_bWideRemember(_xTree + C_ulSizeofTree * ulRule, eWideKindTree, &d_stTree[ulRule]);
    for (ulRule = 0; ulRule < _ucNbRules; ulRule++)
    {
        xTree = _xTree + C_ulSizeofTree * ulRule;
        d_stTree[ulRule].p_stNodeInterpret = fn_pstLoadNodeList(SNA_fn_xWideReadPointer(xTree + C_ulTreeNodeInterpret));
    }
    return d_stTree;
}

static tdstComport *fn_p_stLoadComport(SNA_tdxWideAddress _xComport, tdstComport *_p_stComport)
{
    _p_stComport->ucNbRules = SNA_fn_ucWideReadByte(_xComport + C_ulComportNbRules);
    _p_stComport->p_stRules = fn_pstLoadRulesList(SNA_fn_xWideReadPointer(_xComport + C_ulComportRules),
                                                  _p_stComport->ucNbRules);
    _p_stComport->p_stSchedule = fn_pstLoadRule(SNA_fn_xWideReadPointer(_xComport + C_ulComportSchedule));
    return _p_stComport;
}

/* a script AI's behaviours: an array; each one is remembered (nodes and intelligences name them) */
static tdstComport *fn_pstLoadComportList(SNA_tdxWideAddress _xComport, unsigned long _ulNbComport)
{
    tdstComport *d_stComport;
    unsigned long ulComport;

    if (_xComport == 0 || _ulNbComport == 0)
        return NULL;
    d_stComport = (tdstComport *)SNA_fn_p_vWideFind(_xComport, eWideKindComport);
    if (d_stComport != NULL)
        return d_stComport;
    d_stComport = (tdstComport *)SNA_fn_p_vWideAlloc(_xComport, _ulNbComport * sizeof(tdstComport));
    if (d_stComport == NULL)
        return NULL;
    for (ulComport = 0; ulComport < _ulNbComport; ulComport++)
        SNA_fn_bWideRemember(_xComport + C_ulSizeofComport * ulComport, eWideKindComport, &d_stComport[ulComport]);
    for (ulComport = 0; ulComport < _ulNbComport; ulComport++)
        fn_p_stLoadComport(_xComport + C_ulSizeofComport * ulComport, &d_stComport[ulComport]);
    return d_stComport;
}

static tdstScriptAI *fn_pstLoadScriptAI(SNA_tdxWideAddress _xScriptAI)
{
    tdstScriptAI *p_stScriptAI;

    if (_xScriptAI == 0)
        return NULL;
    p_stScriptAI = (tdstScriptAI *)SNA_fn_p_vWideFind(_xScriptAI, eWideKindScriptAI);
    if (p_stScriptAI != NULL)
        return p_stScriptAI;
    p_stScriptAI = (tdstScriptAI *)SNA_fn_p_vWideAlloc(_xScriptAI, sizeof(tdstScriptAI));
    if (p_stScriptAI == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xScriptAI, eWideKindScriptAI, p_stScriptAI);
    p_stScriptAI->ulNbComport = SNA_fn_ulWideReadDword(_xScriptAI + C_ulScriptAINbComport);
    p_stScriptAI->ucActionTableNbEntry = SNA_fn_ucWideReadByte(_xScriptAI + C_ulScriptAIActionTableNbEntry);
    p_stScriptAI->p_stComport = fn_pstLoadComportList(SNA_fn_xWideReadPointer(_xScriptAI + C_ulScriptAIComport),
                                                      p_stScriptAI->ulNbComport);
    /* a pointer in an unsigned long (as the original; pointer-wide on Windows x64, AI/AI_types.h) */
    SNA_fn_vWideLoadRef(&p_stScriptAI->ulNoComportInitDefault, sizeof(p_stScriptAI->ulNoComportInitDefault),
                        SNA_fn_xWideReadPointer(_xScriptAI + C_ulScriptAINoComportInitDefault), eWideKindComport);
    return p_stScriptAI;
}

/* an AI model's macros (the original's console loader fills the model's list of macros): the
   list, then its array, every macro remembered first (a macro's trees may name another) */
static tdstListOfMacro *fn_p_stLoadListOfMacro(SNA_tdxWideAddress _xListOfMacro)
{
    tdstListOfMacro *p_stListOfMacro;
    tdstMacro *d_stMacro;
    SNA_tdxWideAddress xMacro;
    SNA_tdxWideAddress xArray;
    unsigned long ulMacro;

    if (_xListOfMacro == 0)
        return NULL;
    p_stListOfMacro = (tdstListOfMacro *)SNA_fn_p_vWideFind(_xListOfMacro, eWideKindListOfMacro);
    if (p_stListOfMacro != NULL)
        return p_stListOfMacro;
    p_stListOfMacro = (tdstListOfMacro *)SNA_fn_p_vWideAlloc(_xListOfMacro, sizeof(tdstListOfMacro));
    if (p_stListOfMacro == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xListOfMacro, eWideKindListOfMacro, p_stListOfMacro);
    p_stListOfMacro->ucNbMacro = SNA_fn_ucWideReadByte(_xListOfMacro + C_ulListOfMacroNbMacro);
    xArray = SNA_fn_xWideReadPointer(_xListOfMacro + C_ulListOfMacroMacro);
    if (xArray == 0 || p_stListOfMacro->ucNbMacro == 0)
    {
        p_stListOfMacro->p_stMacro = fn_p_stLoadMacro(xArray);
        return p_stListOfMacro;
    }
    d_stMacro = (tdstMacro *)SNA_fn_p_vWideFind(xArray, eWideKindMacro);
    if (d_stMacro == NULL)
    {
        d_stMacro = (tdstMacro *)SNA_fn_p_vWideAlloc(xArray, p_stListOfMacro->ucNbMacro * sizeof(tdstMacro));
        if (d_stMacro == NULL)
            return p_stListOfMacro;
        for (ulMacro = 0; ulMacro < p_stListOfMacro->ucNbMacro; ulMacro++)
            SNA_fn_bWideRemember(xArray + C_ulSizeofMacro * ulMacro, eWideKindMacro, &d_stMacro[ulMacro]);
        for (ulMacro = 0; ulMacro < p_stListOfMacro->ucNbMacro; ulMacro++)
        {
            xMacro = xArray + C_ulSizeofMacro * ulMacro;
            d_stMacro[ulMacro].p_stInitTree = fn_pstLoadRule(SNA_fn_xWideReadPointer(xMacro + C_ulMacroInitTree));
            d_stMacro[ulMacro].p_stCurrentTree = fn_pstLoadRule(SNA_fn_xWideReadPointer(xMacro + C_ulMacroCurrentTree));
        }
    }
    p_stListOfMacro->p_stMacro = d_stMacro;
    return p_stListOfMacro;
}

AI_tdstAIModel *fn_pstLoadAIModel(SNA_tdxWideAddress _xAIModel)
{
    AI_tdstAIModel *p_stAIModel;

    if (_xAIModel == 0)
        return NULL;
    p_stAIModel = (AI_tdstAIModel *)SNA_fn_p_vWideFind(_xAIModel, eWideKindAIModel);
    if (p_stAIModel != NULL)
        return p_stAIModel;
    p_stAIModel = (AI_tdstAIModel *)SNA_fn_p_vWideAlloc(_xAIModel, sizeof(AI_tdstAIModel));
    if (p_stAIModel == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xAIModel, eWideKindAIModel, p_stAIModel);
    /* the macros first: the scripts' nodes name them */
    AI_M_SetListOfMacroAIModel(p_stAIModel,
        fn_p_stLoadListOfMacro(SNA_fn_xWideReadPointer(_xAIModel + C_ulAIModelListOfMacro)));
    p_stAIModel->ucSecondPassDone = SNA_fn_ucWideReadByte(_xAIModel + C_ulAIModelSecondPassDone);
    p_stAIModel->p_stScriptAIIntell = fn_pstLoadScriptAI(SNA_fn_xWideReadPointer(_xAIModel + C_ulAIModelScriptAIIntell));
    p_stAIModel->p_stScriptAIReflex = fn_pstLoadScriptAI(SNA_fn_xWideReadPointer(_xAIModel + C_ulAIModelScriptAIReflex));
    p_stAIModel->p_stDsgVar = fn_pstLoadDsgVar(SNA_fn_xWideReadPointer(_xAIModel + C_ulAIModelDsgVar));
    return p_stAIModel;
}

/* the model's field a designer variable memory's p_p_stDsgVar points at (fn_p_stAllocDsgMem:
   the model's p_stDsgVar), from the field's source address */
tdstDsgVar **AI_fn_p_p_stWideDsgVarField(SNA_tdxWideAddress _xField)
{
    AI_tdstAIModel *p_stAIModel;

    if (_xField == 0)
        return NULL;
    p_stAIModel = (AI_tdstAIModel *)SNA_fn_p_vWideFind(_xField - C_ulAIModelDsgVar, eWideKindAIModel);
    return p_stAIModel == NULL ? NULL : &p_stAIModel->p_stDsgVar;
}

tdstMacro *fn_p_stLoadMacro(SNA_tdxWideAddress _xMacro)
{
    tdstMacro *p_stMacro;

    if (_xMacro == 0)
        return NULL;
    p_stMacro = (tdstMacro *)SNA_fn_p_vWideFind(_xMacro, eWideKindMacro);
    if (p_stMacro != NULL)
        return p_stMacro;
    p_stMacro = (tdstMacro *)SNA_fn_p_vWideAlloc(_xMacro, sizeof(tdstMacro));
    if (p_stMacro == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xMacro, eWideKindMacro, p_stMacro);
    p_stMacro->p_stInitTree = fn_pstLoadRule(SNA_fn_xWideReadPointer(_xMacro + C_ulMacroInitTree));
    p_stMacro->p_stCurrentTree = fn_pstLoadRule(SNA_fn_xWideReadPointer(_xMacro + C_ulMacroCurrentTree));
    return p_stMacro;
}

/*----------------------------------------------------------------------------------------*/
/* intelligence and reflex                                                                 */
/*----------------------------------------------------------------------------------------*/

/* the model's field an intelligence's p_p_stScriptAI points at (fn_p_stAllocIntelligence:
   the intelligence's or the reflex's script AI), from the field's source address */
static tdstScriptAI **fn_p_p_stScriptAIField(SNA_tdxWideAddress xField)
{
    AI_tdstAIModel *p_stAIModel;

    if (xField == 0)
        return NULL;
    p_stAIModel = (AI_tdstAIModel *)SNA_fn_p_vWideFind(xField - C_ulAIModelScriptAIIntell, eWideKindAIModel);
    if (p_stAIModel != NULL)
        return &p_stAIModel->p_stScriptAIIntell;
    p_stAIModel = (AI_tdstAIModel *)SNA_fn_p_vWideFind(xField - C_ulAIModelScriptAIReflex, eWideKindAIModel);
    if (p_stAIModel != NULL)
        return &p_stAIModel->p_stScriptAIReflex;
    return NULL;
}

static tdstActionTable *fn_p_stLoadActionTable(SNA_tdxWideAddress _xActionTable)
{
    tdstActionTable *p_stActionTable;
    tdstActionTableEntry *d_stEntry;
    SNA_tdxWideAddress xEntries;
    SNA_tdxWideAddress xEntry;
    unsigned long ulEntry;
    unsigned long ulParam;
    unsigned long ulByte;

    if (_xActionTable == 0)
        return NULL;
    p_stActionTable = (tdstActionTable *)SNA_fn_p_vWideFind(_xActionTable, eWideKindActionTable);
    if (p_stActionTable != NULL)
        return p_stActionTable;
    p_stActionTable = (tdstActionTable *)SNA_fn_p_vWideAlloc(_xActionTable, sizeof(tdstActionTable));
    if (p_stActionTable == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xActionTable, eWideKindActionTable, p_stActionTable);
    p_stActionTable->ucNbEntries = SNA_fn_ucWideReadByte(_xActionTable + C_ulActionTableNbEntries);
    p_stActionTable->ucNbEntriesUsed = SNA_fn_ucWideReadByte(_xActionTable + C_ulActionTableNbEntriesUsed);
    p_stActionTable->ucCurrentEntry = SNA_fn_ucWideReadByte(_xActionTable + C_ulActionTableCurrentEntry);
    xEntries = SNA_fn_xWideReadPointer(_xActionTable + C_ulActionTableEntry);
    if (xEntries == 0 || p_stActionTable->ucNbEntries == 0)
        return p_stActionTable;
    d_stEntry = (tdstActionTableEntry *)SNA_fn_p_vWideFind(xEntries, eWideKindActionEntry);
    if (d_stEntry == NULL)
    {
        d_stEntry = (tdstActionTableEntry *)SNA_fn_p_vWideAlloc(xEntries,
                        p_stActionTable->ucNbEntries * sizeof(tdstActionTableEntry));
        if (d_stEntry == NULL)
            return p_stActionTable;
        for (ulEntry = 0; ulEntry < p_stActionTable->ucNbEntries; ulEntry++)
        {
            xEntry = xEntries + C_ulSizeofActionEntry * ulEntry;
            SNA_fn_bWideRemember(xEntry, eWideKindActionEntry, &d_stEntry[ulEntry]);
            /* the parameters are written by the actions at run time; a slot among them is
               counted (the report: no pointer is widened here) */
            for (ulParam = 0; ulParam < C_MAX_NB_PARAM; ulParam++)
            {
                unsigned char *p_ucParam = (unsigned char *)&d_stEntry[ulEntry].stActionParam.a_uParam[ulParam];
                SNA_tdxWideAddress xParam = xEntry + C_ulActionEntryParam + C_ulSizeofActionParam * ulParam;

                for (ulByte = 0; ulByte < C_ulSizeofActionParam; ulByte++)
                {
                    p_ucParam[ulByte] = SNA_fn_ucWideReadByte(xParam + ulByte);
                    if (ulByte % 4 == 0 && SNA_fn_bWideIsSlot(xParam + ulByte))
                        gs_ulActionSlots++;
                }
            }
            SNA_fn_vWideLoadRef(&d_stEntry[ulEntry].p_stNode, sizeof(void *),
                                SNA_fn_xWideReadPointer(xEntry + C_ulActionEntryNode), eWideKindNode);
            d_stEntry[ulEntry].bUsed = SNA_fn_ucWideReadByte(xEntry + C_ulActionEntryUsed);
            d_stEntry[ulEntry].ucNumRule = SNA_fn_ucWideReadByte(xEntry + C_ulActionEntryNumRule);
            d_stEntry[ulEntry].bUseDefaultActionReturn = SNA_fn_ucWideReadByte(xEntry + C_ulActionEntryUseDefaultActionReturn);
            d_stEntry[ulEntry].ucNewActionReturn = SNA_fn_ucWideReadByte(xEntry + C_ulActionEntryNewActionReturn);
        }
    }
    p_stActionTable->p_stEntry = d_stEntry;
    return p_stActionTable;
}

/* an intelligence or a reflex: after the mind's model (its p_p_stScriptAI points into it) */
static tdstIntelligence *fn_p_stLoadIntelligence(SNA_tdxWideAddress _xIntelligence)
{
    tdstIntelligence *p_stIntelligence;

    if (_xIntelligence == 0)
        return NULL;
    p_stIntelligence = (tdstIntelligence *)SNA_fn_p_vWideFind(_xIntelligence, eWideKindIntelligence);
    if (p_stIntelligence != NULL)
        return p_stIntelligence;
    p_stIntelligence = (tdstIntelligence *)SNA_fn_p_vWideAlloc(_xIntelligence, sizeof(tdstIntelligence));
    if (p_stIntelligence == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xIntelligence, eWideKindIntelligence, p_stIntelligence);
    p_stIntelligence->p_p_stScriptAI =
        fn_p_p_stScriptAIField(SNA_fn_xWideReadPointer(_xIntelligence + C_ulIntelligenceScriptAI));
    SNA_fn_vWideLoadRef(&p_stIntelligence->p_stCurrentSchedule, sizeof(void *),
                        SNA_fn_xWideReadPointer(_xIntelligence + C_ulIntelligenceCurrentSchedule), eWideKindNode);
    SNA_fn_vWideLoadRef(&p_stIntelligence->p_stCurrentComport, sizeof(void *),
                        SNA_fn_xWideReadPointer(_xIntelligence + C_ulIntelligenceCurrentComport), eWideKindComport);
    SNA_fn_vWideLoadRef(&p_stIntelligence->p_stPrevComport, sizeof(void *),
                        SNA_fn_xWideReadPointer(_xIntelligence + C_ulIntelligencePrevComport), eWideKindComport);
    p_stIntelligence->p_stActionTable =
        fn_p_stLoadActionTable(SNA_fn_xWideReadPointer(_xIntelligence + C_ulIntelligenceActionTable));
    /* a pointer in an unsigned long, as ulNoComportInitDefault */
    SNA_fn_vWideLoadRef(&p_stIntelligence->ulNoComportInit, sizeof(p_stIntelligence->ulNoComportInit),
                        SNA_fn_xWideReadPointer(_xIntelligence + C_ulIntelligenceNoComportInit), eWideKindComport);
    return p_stIntelligence;
}

AI_tdstMind *fn_p_stLoadBrain(SNA_tdxWideAddress _xMind)
{
    AI_tdstMind *p_stMind;

    if (_xMind == 0)
        return NULL;
    p_stMind = (AI_tdstMind *)SNA_fn_p_vWideFind(_xMind, eWideKindMind);
    if (p_stMind != NULL)
        return p_stMind;
    /* a generated always's: a buffer (GAM/Specif/WideAlw.c) */
    p_stMind = (AI_tdstMind *)SNA_fn_p_vWideFind(_xMind, eWideKindAlwaysMind);
    if (p_stMind != NULL)
        return p_stMind;
    p_stMind = (AI_tdstMind *)SNA_fn_p_vWideAlloc(_xMind, sizeof(AI_tdstMind));
    if (p_stMind == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xMind, eWideKindMind, p_stMind);
    p_stMind->p_stAIModel = fn_pstLoadAIModel(SNA_fn_xWideReadPointer(_xMind + C_ulMindAIModel));
    p_stMind->p_stIntelligence = fn_p_stLoadIntelligence(SNA_fn_xWideReadPointer(_xMind + C_ulMindIntelligence));
    p_stMind->p_stReflex = fn_p_stLoadIntelligence(SNA_fn_xWideReadPointer(_xMind + C_ulMindReflex));
    p_stMind->p_stDsgMem = fn_p_stLoadDsgMem(SNA_fn_xWideReadPointer(_xMind + C_ulMindDsgMem));
    p_stMind->bDoingIntel = SNA_fn_ucWideReadByte(_xMind + C_ulMindDoingIntel);
    return p_stMind;
}

void AI_fn_vWideCounts(unsigned long *_p_ulNodeMismatches, unsigned long *_p_ulActionSlots)
{
    *_p_ulNodeMismatches = gs_ulNodeMismatches;
    *_p_ulActionSlots = gs_ulActionSlots;
    gs_ulNodeMismatches = 0;
    gs_ulActionSlots = 0;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

/* a pointer held in an unsigned long */
#define M_vCheckLongPointer(_p_N, _p_E, _Field, _eKind) \
    GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer((void *)(size_t)(_p_N)->_Field, (void *)(size_t)(_p_E)->_Field, \
                                                   (unsigned long)(_eKind)), #_Field)

void AI_fn_vWideCheckMind(void *_p_vNative, void *_p_vEngine)
{
    AI_tdstMind *p_stN = (AI_tdstMind *)_p_vNative;
    AI_tdstMind *p_stE = (AI_tdstMind *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stAIModel, eWideKindAIModel);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stIntelligence, eWideKindIntelligence);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stReflex, eWideKindIntelligence);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stDsgMem, eWideKindDsgMem);
    GAM_M_vWideCheckValue(p_stN, p_stE, bDoingIntel);
}

void AI_fn_vWideCheckAIModel(void *_p_vNative, void *_p_vEngine)
{
    AI_tdstAIModel *p_stN = (AI_tdstAIModel *)_p_vNative;
    AI_tdstAIModel *p_stE = (AI_tdstAIModel *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stScriptAIIntell, eWideKindScriptAI);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stScriptAIReflex, eWideKindScriptAI);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stDsgVar, eWideKindDsgVar);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stListOfMacro, eWideKindListOfMacro);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucSecondPassDone);
}

void AI_fn_vWideCheckListOfMacro(void *_p_vNative, void *_p_vEngine)
{
    tdstListOfMacro *p_stN = (tdstListOfMacro *)_p_vNative;
    tdstListOfMacro *p_stE = (tdstListOfMacro *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stMacro, eWideKindMacro);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNbMacro);
}

void AI_fn_vWideCheckScriptAI(void *_p_vNative, void *_p_vEngine)
{
    tdstScriptAI *p_stN = (tdstScriptAI *)_p_vNative;
    tdstScriptAI *p_stE = (tdstScriptAI *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stComport, eWideKindComport);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulNbComport);
    M_vCheckLongPointer(p_stN, p_stE, ulNoComportInitDefault, eWideKindComport);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucActionTableNbEntry);
}

void AI_fn_vWideCheckComport(void *_p_vNative, void *_p_vEngine)
{
    tdstComport *p_stN = (tdstComport *)_p_vNative;
    tdstComport *p_stE = (tdstComport *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stRules, eWideKindTree);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stSchedule, eWideKindTree);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNbRules);
}

void AI_fn_vWideCheckTree(void *_p_vNative, void *_p_vEngine)
{
    tdstTreeInterpret *p_stN = (tdstTreeInterpret *)_p_vNative;
    tdstTreeInterpret *p_stE = (tdstTreeInterpret *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stNodeInterpret, eWideKindNode);
}

void AI_fn_vWideCheckNode(void *_p_vNative, void *_p_vEngine)
{
    tdstNodeInterpret *p_stN = (tdstNodeInterpret *)_p_vNative;
    tdstNodeInterpret *p_stE = (tdstNodeInterpret *)_p_vEngine;
    unsigned long ulKind;

    GAM_M_vWideCheckValue(p_stN, p_stE, uwNodeToSkip);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucDepth);
    GAM_M_vWideCheckValue(p_stN, p_stE, eType);
    if (!fn_bIsPointerNodeType(p_stE->eType))
    {
        GAM_M_vWideCheckValue(p_stN, p_stE, uId);
        return;
    }
    /* a sound event: checked after the engine's .snd load (GAM_fn_vWideCheckSoundEvents) */
    if (p_stE->eType == E_ti_SoundEventRef)
        return;
    ulKind = fn_ulNodeKind(p_stE->eType);
    if (ulKind == eWideKindNone)
        GAM_M_vWideCheckDeferred(p_stE, uParam.p_stMacro);
    else
        GAM_M_vWideCheckPointer(p_stN, p_stE, uParam.p_stMacro, ulKind);
}

void AI_fn_vWideCheckString(void *_p_vNative, void *_p_vEngine)
{
    GAM_fn_vWideCheckField((unsigned char)(strcmp((char *)_p_vNative, (char *)_p_vEngine) == 0), "string");
}

void AI_fn_vWideCheckMacro(void *_p_vNative, void *_p_vEngine)
{
    tdstMacro *p_stN = (tdstMacro *)_p_vNative;
    tdstMacro *p_stE = (tdstMacro *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stInitTree, eWideKindTree);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stCurrentTree, eWideKindTree);
}

void AI_fn_vWideCheckIntelligence(void *_p_vNative, void *_p_vEngine)
{
    tdstIntelligence *p_stN = (tdstIntelligence *)_p_vNative;
    tdstIntelligence *p_stE = (tdstIntelligence *)_p_vEngine;
    tdstScriptAI **p_p_stExpected;

    /* a field of the model: the native model's field at the engine's source address */
    p_p_stExpected = p_stE->p_p_stScriptAI == NULL ? NULL
                   : fn_p_p_stScriptAIField(SNA_fn_xWideSource(p_stE->p_p_stScriptAI));
    GAM_fn_vWideCheckField((unsigned char)(p_stN->p_p_stScriptAI == p_p_stExpected
                                           && (p_stE->p_p_stScriptAI == NULL) == (p_p_stExpected == NULL)),
                           "p_p_stScriptAI");
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stCurrentSchedule, eWideKindNode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stCurrentComport, eWideKindComport);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stPrevComport, eWideKindComport);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stActionTable, eWideKindActionTable);
    M_vCheckLongPointer(p_stN, p_stE, ulNoComportInit, eWideKindComport);
}

void AI_fn_vWideCheckActionTable(void *_p_vNative, void *_p_vEngine)
{
    tdstActionTable *p_stN = (tdstActionTable *)_p_vNative;
    tdstActionTable *p_stE = (tdstActionTable *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stEntry, eWideKindActionEntry);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNbEntries);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNbEntriesUsed);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucCurrentEntry);
}

void AI_fn_vWideCheckActionEntry(void *_p_vNative, void *_p_vEngine)
{
    tdstActionTableEntry *p_stN = (tdstActionTableEntry *)_p_vNative;
    tdstActionTableEntry *p_stE = (tdstActionTableEntry *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, stActionParam);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stNode, eWideKindNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, bUsed);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNumRule);
    GAM_M_vWideCheckValue(p_stN, p_stE, bUseDefaultActionReturn);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNewActionReturn);
}
