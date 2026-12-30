/*
 =======================================================================================
  Name        : WideDsg.c
  Description : level data for targets with wide pointers: the designer variables of an AI
                model (declaration, info, default buffer) and of a mind (initial and current
                buffers), built from the 32-bit images at a native layout (RAYMAN2_WIDE_LEVELS,
                docs/PLAN.md "64-bit data"; the original engine's console loader:
                AI/AIBase/Specif/u_RdRule.c fn_pstLoadDsgVar, fn_vLoadInstanceDsgVar,
                u_DsgMem.c)
 =======================================================================================
 */

#include <stddef.h>
#include <string.h>

#include "GAM.h"
#include "AI.h"
#include "AI/AI_Struc.h"
#include "AI/DsgMem.h"
#include "AI/List.h"
#include "GAM/Specif/WideLoad.h"

/* tdstDsgVar, retail layout (0x10 bytes) */
#define C_ulDsgVarDefaultInit           0x00
#define C_ulDsgVarInfo                  0x04
#define C_ulDsgVarSize                  0x08
#define C_ulDsgVarNbDsgVar              0x0C

/* tdstDsgVarInfo, retail layout (0x10 bytes) */
#define C_ulDsgVarInfoOffsetInDsgMem    0x00
#define C_ulDsgVarInfoDsgVarTypeId      0x04
#define C_ulDsgVarInfoSaveType          0x08
#define C_ulDsgVarInfoInitType          0x0C
#define C_ulSizeofDsgVarInfo            0x10

/* tdstDsgMem, retail layout (0x0C bytes) */
#define C_ulDsgMemDsgVar                0x00
#define C_ulDsgMemBufferInit            0x04
#define C_ulDsgMemBuffer                0x08

/* tdstList1, retail layout (elements of 4 bytes) */
#define C_ulList1NbElt                  0x00
#define C_ulList1MaxSize                0x01
#define C_ulList1TabElt                 0x04
#define C_ulSizeofListElement           0x04

/* tdstArray1, retail layout (AI_tduGetSetParamForNode elements of 4 bytes) */
#define C_ulArray1Type                  0x00
#define C_ulArray1MaxSize               0x04
#define C_ulArray1ArrayElement          0x08
#define C_ulSizeofArrayElement          0x04

/* a vector: three reals */
#define C_ulSizeofVector                0x0C

static const char *gs_a_szDsgVarType[eNbDsgVarType + 1] =
{
#define M_DEFINE_DSGVAR_TYPE(a,b,c,d,e,f,g,h,i,j) c,
#include "AI/DefVar.h"
#undef M_DEFINE_DSGVAR_TYPE
    "?"
};

static unsigned long gs_ulLayoutOverflows;

/*----------------------------------------------------------------------------------------*/
/* the native layout (docs/PLAN.md "64-bit data", decided 01.12.2026): the retail offsets    */
/* on x86 for every model, native sizes elsewhere                                            */
/*----------------------------------------------------------------------------------------*/

static unsigned char fn_bIsArrayDsgVar(tdeDsgVarTypeId eType)
{
    return (unsigned char)(eType == eDsgVarType_PersoArray || eType == eDsgVarType_VectorArray
                           || eType == eDsgVarType_FloatArray || eType == eDsgVarType_IntegerArray
                           || eType == eDsgVarType_WayPointArray || eType == eDsgVarType_TextArray);
}

/* the alignment of a variable of a type and size */
static unsigned long fn_ulAlignOfDsgVar(tdeDsgVarTypeId eType, unsigned long ulSize)
{
    if (ulSize == 1 || ulSize == 2)
        return ulSize;
    switch (eType)
    {
    case eDsgVarType_Float:
    case eDsgVarType_Vector:
        return sizeof(MTH_tdxReal);
    case eDsgVarType_Integer:
    case eDsgVarType_PositiveInteger:
    case eDsgVarType_Text:
    case eDsgVarType_Caps:
        return sizeof(long);
    default:
        /* pointers; lists and arrays (pointer elements) */
        return sizeof(void *);
    }
}

/* The offsets of the variables and the buffer's size, from their types and the lists' and
   arrays' max sizes: zones by alignment, largest first, declaration order inside a zone, the
   super-object variables last in their zone; 1-byte variables from the end of the buffer
   downward. The size counts every array as a vector array (the retail size). */
static unsigned long fn_ulLayoutDsgVar(tdstDsgVar *p_stDsgVar, const unsigned char *a_ucMaxSize)
{
    tdstDsgVarInfo *p_stInfo;
    tdeDsgVarTypeId eType;
    unsigned long ulTotal = 0;
    unsigned long ulTop;
    unsigned long ulOffset = 0;
    unsigned long ulAlign;
    unsigned long ulSize;
    unsigned char ucPass;
    unsigned char ucVar;

    for (ucVar = 0; ucVar < p_stDsgVar->ucNbDsgVar; ucVar++)
    {
        eType = p_stDsgVar->p_stDsgVarInfo[ucVar].eDsgVarTypeId;
        ulTotal += fn_ulSizeOfDsgVar(fn_bIsArrayDsgVar(eType) ? eDsgVarType_VectorArray : eType, a_ucMaxSize[ucVar]);
    }
    /* 8 is the largest alignment of any target (fn_ulAlignOfDsgVar) */
    for (ulAlign = 8; ulAlign >= 2; ulAlign /= 2)
    {
        for (ucPass = 0; ucPass < 2; ucPass++)
        {
            for (ucVar = 0; ucVar < p_stDsgVar->ucNbDsgVar; ucVar++)
            {
                p_stInfo = &p_stDsgVar->p_stDsgVarInfo[ucVar];
                ulSize = fn_ulSizeOfDsgVar(p_stInfo->eDsgVarTypeId, a_ucMaxSize[ucVar]);
                if (fn_ulAlignOfDsgVar(p_stInfo->eDsgVarTypeId, ulSize) != ulAlign
                    || (p_stInfo->eDsgVarTypeId == eDsgVarType_SuperObject) != ucPass)
                    continue;
                ulOffset = (ulOffset + ulAlign - 1) & ~(ulAlign - 1);
                p_stInfo->ulOffsetInDsgMem = ulOffset;
                ulOffset += ulSize;
            }
        }
    }
    ulTop = ulTotal;
    for (ucVar = 0; ucVar < p_stDsgVar->ucNbDsgVar; ucVar++)
    {
        p_stInfo = &p_stDsgVar->p_stDsgVarInfo[ucVar];
        ulSize = fn_ulSizeOfDsgVar(p_stInfo->eDsgVarTypeId, a_ucMaxSize[ucVar]);
        if (fn_ulAlignOfDsgVar(p_stInfo->eDsgVarTypeId, ulSize) != 1)
            continue;
        p_stInfo->ulOffsetInDsgMem = --ulTop;
    }
    /* the zones and the 1-byte variables must not meet (counted for the report) */
    if (ulOffset > ulTop)
        gs_ulLayoutOverflows++;
    return ulTotal;
}

/*----------------------------------------------------------------------------------------*/
/* values (the original's u_DsgMem.c: fn_vU64InitDsgVarValue)                               */
/*----------------------------------------------------------------------------------------*/

/* one variable (or array element) of a type from its retail bytes */
static void fn_vLoadDsgVarValue(char *p_cValue, SNA_tdxWideAddress xValue, tdeDsgVarTypeId eType)
{
    tdstList1 *p_stList;
    tdstArray1 *p_stArray;
    unsigned char ucElt;

    switch (eType)
    {
    case eDsgVarType_Boolean:
    case eDsgVarType__128To127:
    case eDsgVarType_0To255:
        *(unsigned char *)p_cValue = SNA_fn_ucWideReadByte(xValue);
        break;
    case eDsgVarType__32768To32767:
    case eDsgVarType_0To65535:
        *(unsigned short *)p_cValue = SNA_fn_uwWideReadWord(xValue);
        break;
    case eDsgVarType_Integer:
    case eDsgVarType_Text:
        *(long *)p_cValue = SNA_fn_lWideReadLong(xValue);
        break;
    case eDsgVarType_PositiveInteger:
    case eDsgVarType_Caps:
        *(unsigned long *)p_cValue = SNA_fn_ulWideReadDword(xValue);
        break;
    case eDsgVarType_Float:
        *(MTH_tdxReal *)p_cValue = SNA_fn_fWideReadFloat(xValue);
        break;
    case eDsgVarType_Vector:
        ((MTH3D_tdstVector *)p_cValue)->xX = SNA_fn_fWideReadFloat(xValue);
        ((MTH3D_tdstVector *)p_cValue)->xY = SNA_fn_fWideReadFloat(xValue + 4);
        ((MTH3D_tdstVector *)p_cValue)->xZ = SNA_fn_fWideReadFloat(xValue + 8);
        break;
    case eDsgVarType_Perso:
    case eDsgVarType_SuperObject:
        *(struct HIE_tdstSuperObject_ **)p_cValue = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xValue));
        break;
    case eDsgVarType_Comport:
        /* a behaviour of a script AI that may be loaded later */
        SNA_fn_vWideLoadRef(p_cValue, sizeof(void *), SNA_fn_xWideReadPointer(xValue), eWideKindComport);
        break;
    case eDsgVarType_Action:
        *(struct tdstState_ **)p_cValue = fn_h_LoadState(SNA_fn_xWideReadPointer(xValue));
        break;
    case eDsgVarType_GameMaterial:
        *(struct GMT_tdstGameMaterial_ **)p_cValue = fn_h_LoadGameMaterial(SNA_fn_xWideReadPointer(xValue));
        break;
    case eDsgVarType_List:
        p_stList = (tdstList1 *)p_cValue;
        p_stList->ucNbElt = SNA_fn_ucWideReadByte(xValue + C_ulList1NbElt);
        p_stList->ucMaxSize = SNA_fn_ucWideReadByte(xValue + C_ulList1MaxSize);
        for (ucElt = 0; ucElt < p_stList->ucMaxSize; ucElt++)
            p_stList->d_TabElt[ucElt] = fn_h_LoadSuperObject(
                SNA_fn_xWideReadPointer(xValue + C_ulList1TabElt + C_ulSizeofListElement * ucElt));
        break;
    case eDsgVarType_PersoArray:
    case eDsgVarType_VectorArray:
    case eDsgVarType_FloatArray:
    case eDsgVarType_IntegerArray:
    case eDsgVarType_WayPointArray:
    case eDsgVarType_TextArray:
        p_stArray = (tdstArray1 *)p_cValue;
        p_stArray->eType = (tdeDsgVarTypeId)SNA_fn_ulWideReadDword(xValue + C_ulArray1Type);
        p_stArray->ucMaxSize = SNA_fn_ucWideReadByte(xValue + C_ulArray1MaxSize);
        if (p_stArray->eType >= eNbDsgVarType || fn_bIsArrayDsgVar(p_stArray->eType)
            || p_stArray->eType == eDsgVarType_List)
            break;
        for (ucElt = 0; ucElt < p_stArray->ucMaxSize; ucElt++)
            fn_vLoadDsgVarValue((char *)M_ARRAY_ELEMENT(p_stArray, ucElt),
                                xValue + C_ulArray1ArrayElement
                                    + (p_stArray->eType == eDsgVarType_Vector ? C_ulSizeofVector : C_ulSizeofArrayElement) * ucElt,
                                p_stArray->eType);
        break;
    case eDsgVarType_WayPoint:
        *(struct WP_tdstWayPoint_ **)p_cValue = fn_h_LoadWaypoint(SNA_fn_xWideReadPointer(xValue));
        break;
    case eDsgVarType_Graph:
        *(struct WP_tdstGraph_ **)p_cValue = fn_hLoadGraph(SNA_fn_xWideReadPointer(xValue));
        break;
    default:
        break;
    }
}

/* a buffer of a model's variables (default, initial or current), from its source address and
   the model's retail info (the source offsets) */
static char *fn_p_cLoadDsgMemBuffer(SNA_tdxWideAddress xBuffer, tdstDsgVar *p_stDsgVar, SNA_tdxWideAddress xInfo)
{
    char *p_cBuffer;
    unsigned char ucVar;

    if (xBuffer == 0 || p_stDsgVar == NULL)
        return NULL;
    p_cBuffer = (char *)SNA_fn_p_vWideFind(xBuffer, eWideKindDsgBuffer);
    if (p_cBuffer != NULL)
        return p_cBuffer;
    p_cBuffer = (char *)SNA_fn_p_vWideAlloc(xBuffer, p_stDsgVar->ulSize ? p_stDsgVar->ulSize : 1);
    if (p_cBuffer == NULL)
        return NULL;
    SNA_fn_bWideRemember(xBuffer, eWideKindDsgBuffer, p_cBuffer);
    for (ucVar = 0; ucVar < p_stDsgVar->ucNbDsgVar; ucVar++)
        fn_vLoadDsgVarValue(p_cBuffer + p_stDsgVar->p_stDsgVarInfo[ucVar].ulOffsetInDsgMem,
                            xBuffer + SNA_fn_ulWideReadDword(xInfo + C_ulSizeofDsgVarInfo * ucVar + C_ulDsgVarInfoOffsetInDsgMem),
                            p_stDsgVar->p_stDsgVarInfo[ucVar].eDsgVarTypeId);
    return p_cBuffer;
}

/*----------------------------------------------------------------------------------------*/
/* the model's declaration and the mind's memory                                           */
/*----------------------------------------------------------------------------------------*/

tdstDsgVar *fn_pstLoadDsgVar(SNA_tdxWideAddress _xDsgVar)
{
    tdstDsgVar *p_stDsgVar;
    tdstDsgVarInfo *p_stInfo;
    SNA_tdxWideAddress xInfo;
    SNA_tdxWideAddress xDefault;
    unsigned char a_ucMaxSize[256];
    unsigned long ulOffset;
    unsigned char ucVar;

    if (_xDsgVar == 0)
        return NULL;
    p_stDsgVar = (tdstDsgVar *)SNA_fn_p_vWideFind(_xDsgVar, eWideKindDsgVar);
    if (p_stDsgVar != NULL)
        return p_stDsgVar;
    p_stDsgVar = (tdstDsgVar *)SNA_fn_p_vWideAlloc(_xDsgVar, sizeof(tdstDsgVar));
    if (p_stDsgVar == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xDsgVar, eWideKindDsgVar, p_stDsgVar);
    p_stDsgVar->ucNbDsgVar = SNA_fn_ucWideReadByte(_xDsgVar + C_ulDsgVarNbDsgVar);
    xInfo = SNA_fn_xWideReadPointer(_xDsgVar + C_ulDsgVarInfo);
    xDefault = SNA_fn_xWideReadPointer(_xDsgVar + C_ulDsgVarDefaultInit);
    if (xInfo == 0 || p_stDsgVar->ucNbDsgVar == 0)
    {
        p_stDsgVar->ucNbDsgVar = 0;
        return p_stDsgVar;
    }
    p_stDsgVar->p_stDsgVarInfo = (tdstDsgVarInfo *)SNA_fn_p_vWideAlloc(
        xInfo, p_stDsgVar->ucNbDsgVar * sizeof(tdstDsgVarInfo));
    if (p_stDsgVar->p_stDsgVarInfo == NULL)
    {
        p_stDsgVar->ucNbDsgVar = 0;
        return p_stDsgVar;
    }
    for (ucVar = 0; ucVar < p_stDsgVar->ucNbDsgVar; ucVar++)
    {
        p_stInfo = &p_stDsgVar->p_stDsgVarInfo[ucVar];
        p_stInfo->eDsgVarTypeId = (tdeDsgVarTypeId)SNA_fn_ulWideReadDword(xInfo + C_ulSizeofDsgVarInfo * ucVar + C_ulDsgVarInfoDsgVarTypeId);
        p_stInfo->eSaveType = SNA_fn_ulWideReadDword(xInfo + C_ulSizeofDsgVarInfo * ucVar + C_ulDsgVarInfoSaveType);
        p_stInfo->eInitType = (tdeObjectTreeInit)SNA_fn_ulWideReadDword(xInfo + C_ulSizeofDsgVarInfo * ucVar + C_ulDsgVarInfoInitType);
        /* a list's or an array's max size: in the default buffer */
        ulOffset = SNA_fn_ulWideReadDword(xInfo + C_ulSizeofDsgVarInfo * ucVar + C_ulDsgVarInfoOffsetInDsgMem);
        a_ucMaxSize[ucVar] = 0;
        if (xDefault != 0 && p_stInfo->eDsgVarTypeId == eDsgVarType_List)
            a_ucMaxSize[ucVar] = SNA_fn_ucWideReadByte(xDefault + ulOffset + C_ulList1MaxSize);
        else if (xDefault != 0 && fn_bIsArrayDsgVar(p_stInfo->eDsgVarTypeId))
            a_ucMaxSize[ucVar] = SNA_fn_ucWideReadByte(xDefault + ulOffset + C_ulArray1MaxSize);
    }
    p_stDsgVar->ulSize = fn_ulLayoutDsgVar(p_stDsgVar, a_ucMaxSize);
    p_stDsgVar->p_cDsgMemDefaultInit = fn_p_cLoadDsgMemBuffer(xDefault, p_stDsgVar, xInfo);
    return p_stDsgVar;
}

/* the mind's memory: the model's variables (a pointer to the model's field), the initial and
   current buffers (the original's fn_p_stAllocDsgMem, fn_vLoadInstanceDsgVar) */
tdstDsgMem *fn_p_stLoadDsgMem(SNA_tdxWideAddress _xDsgMem)
{
    tdstDsgMem *p_stDsgMem;
    SNA_tdxWideAddress xField;
    SNA_tdxWideAddress xDsgVar;
    SNA_tdxWideAddress xInfo;
    tdstDsgVar *p_stDsgVar;

    if (_xDsgMem == 0)
        return NULL;
    p_stDsgMem = (tdstDsgMem *)SNA_fn_p_vWideFind(_xDsgMem, eWideKindDsgMem);
    if (p_stDsgMem != NULL)
        return p_stDsgMem;
    p_stDsgMem = (tdstDsgMem *)SNA_fn_p_vWideAlloc(_xDsgMem, sizeof(tdstDsgMem));
    if (p_stDsgMem == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xDsgMem, eWideKindDsgMem, p_stDsgMem);
    xField = SNA_fn_xWideReadPointer(_xDsgMem + C_ulDsgMemDsgVar);
    p_stDsgMem->p_p_stDsgVar = AI_fn_p_p_stWideDsgVarField(xField);
    if (p_stDsgMem->p_p_stDsgVar == NULL)
        return p_stDsgMem;
    /* through its loader, not the model's field: a model's scripts reach minds of the same
       model before the model's field is set (the declaration is laid out before its default
       buffer loads anything) */
    xDsgVar = SNA_fn_xWideReadPointer(xField);
    p_stDsgVar = fn_pstLoadDsgVar(xDsgVar);
    if (p_stDsgVar == NULL)
        return p_stDsgMem;
    /* the source offsets: the model's retail info */
    xInfo = SNA_fn_xWideReadPointer(xDsgVar + C_ulDsgVarInfo);
    p_stDsgMem->p_cDsgMemBufferInit = fn_p_cLoadDsgMemBuffer(
        SNA_fn_xWideReadPointer(_xDsgMem + C_ulDsgMemBufferInit), p_stDsgVar, xInfo);
    p_stDsgMem->p_cDsgMemBuffer = fn_p_cLoadDsgMemBuffer(
        SNA_fn_xWideReadPointer(_xDsgMem + C_ulDsgMemBuffer), p_stDsgVar, xInfo);
    return p_stDsgMem;
}

unsigned long AI_fn_ulWideDsgOverflows(void)
{
    unsigned long ulOverflows = gs_ulLayoutOverflows;

    gs_ulLayoutOverflows = 0;
    return ulOverflows;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

static void fn_vCheckDsgVarValue(char *p_cN, char *p_cE, tdeDsgVarTypeId eType)
{
    const char *szType = gs_a_szDsgVarType[eType < eNbDsgVarType ? eType : eNbDsgVarType];
    tdstList1 *p_stListN;
    tdstList1 *p_stListE;
    tdstArray1 *p_stArrayN;
    tdstArray1 *p_stArrayE;
    unsigned char ucElt;

    switch (eType)
    {
    case eDsgVarType_Perso:
    case eDsgVarType_SuperObject:
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(*(void **)p_cN, *(void **)p_cE, eWideKindSuperObject), szType);
        break;
    case eDsgVarType_Comport:
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(*(void **)p_cN, *(void **)p_cE, eWideKindComport), szType);
        break;
    case eDsgVarType_Action:
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(*(void **)p_cN, *(void **)p_cE, eWideKindState), szType);
        break;
    case eDsgVarType_GameMaterial:
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(*(void **)p_cN, *(void **)p_cE, eWideKindGameMaterial), szType);
        break;
    case eDsgVarType_WayPoint:
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(*(void **)p_cN, *(void **)p_cE, eWideKindWayPoint), szType);
        break;
    case eDsgVarType_Graph:
        GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(*(void **)p_cN, *(void **)p_cE, eWideKindGraph), szType);
        break;
    case eDsgVarType_List:
        p_stListN = (tdstList1 *)p_cN;
        p_stListE = (tdstList1 *)p_cE;
        GAM_M_vWideCheckValue(p_stListN, p_stListE, ucNbElt);
        GAM_M_vWideCheckValue(p_stListN, p_stListE, ucMaxSize);
        for (ucElt = 0; ucElt < p_stListE->ucMaxSize; ucElt++)
            GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(p_stListN->d_TabElt[ucElt], p_stListE->d_TabElt[ucElt],
                                                           eWideKindSuperObject), "List element");
        break;
    case eDsgVarType_PersoArray:
    case eDsgVarType_VectorArray:
    case eDsgVarType_FloatArray:
    case eDsgVarType_IntegerArray:
    case eDsgVarType_WayPointArray:
    case eDsgVarType_TextArray:
        p_stArrayN = (tdstArray1 *)p_cN;
        p_stArrayE = (tdstArray1 *)p_cE;
        GAM_M_vWideCheckValue(p_stArrayN, p_stArrayE, eType);
        GAM_M_vWideCheckValue(p_stArrayN, p_stArrayE, ucMaxSize);
        if (p_stArrayE->eType >= eNbDsgVarType || fn_bIsArrayDsgVar(p_stArrayE->eType)
            || p_stArrayE->eType == eDsgVarType_List)
            break;
        for (ucElt = 0; ucElt < p_stArrayE->ucMaxSize; ucElt++)
            fn_vCheckDsgVarValue((char *)M_ARRAY_ELEMENT(p_stArrayN, ucElt), (char *)M_ARRAY_ELEMENT(p_stArrayE, ucElt),
                                 p_stArrayE->eType);
        break;
    default:
        GAM_fn_vWideCheckField((unsigned char)(eType < eNbDsgVarType
                                               && memcmp(p_cN, p_cE, fn_ulSizeOfDsgVar(eType, 0)) == 0), szType);
        break;
    }
}

/* a buffer: the pointer through the memo, then each variable at the engine's offset */
static void fn_vCheckDsgMemBuffer(char *p_cN, char *p_cE, tdstDsgVar *p_stDsgVarE, const char *szField)
{
    unsigned char ucVar;
    unsigned long ulOffset;

    GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer(p_cN, p_cE, eWideKindDsgBuffer), szField);
    if (p_cN == NULL || p_cE == NULL || p_stDsgVarE == NULL)
        return;
    for (ucVar = 0; ucVar < p_stDsgVarE->ucNbDsgVar; ucVar++)
    {
        ulOffset = p_stDsgVarE->p_stDsgVarInfo[ucVar].ulOffsetInDsgMem;
        fn_vCheckDsgVarValue(p_cN + ulOffset, p_cE + ulOffset, p_stDsgVarE->p_stDsgVarInfo[ucVar].eDsgVarTypeId);
    }
}

void AI_fn_vWideCheckDsgVar(void *_p_vNative, void *_p_vEngine)
{
    tdstDsgVar *p_stN = (tdstDsgVar *)_p_vNative;
    tdstDsgVar *p_stE = (tdstDsgVar *)_p_vEngine;
    unsigned char ucVar;

    GAM_M_vWideCheckValue(p_stN, p_stE, ucNbDsgVar);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulSize);
    if (p_stN->ucNbDsgVar != p_stE->ucNbDsgVar)
        return;
    for (ucVar = 0; ucVar < p_stE->ucNbDsgVar; ucVar++)
    {
        GAM_M_vWideCheckValue(p_stN, p_stE, p_stDsgVarInfo[ucVar].ulOffsetInDsgMem);
        GAM_M_vWideCheckValue(p_stN, p_stE, p_stDsgVarInfo[ucVar].eDsgVarTypeId);
        GAM_M_vWideCheckValue(p_stN, p_stE, p_stDsgVarInfo[ucVar].eSaveType);
        GAM_M_vWideCheckValue(p_stN, p_stE, p_stDsgVarInfo[ucVar].eInitType);
    }
    fn_vCheckDsgMemBuffer(p_stN->p_cDsgMemDefaultInit, p_stE->p_cDsgMemDefaultInit, p_stE, "p_cDsgMemDefaultInit");
}

void AI_fn_vWideCheckDsgMem(void *_p_vNative, void *_p_vEngine)
{
    tdstDsgMem *p_stN = (tdstDsgMem *)_p_vNative;
    tdstDsgMem *p_stE = (tdstDsgMem *)_p_vEngine;
    tdstDsgVar **p_p_stExpected;
    tdstDsgVar *p_stDsgVarE;

    /* a field of the model: the native model's field at the engine's source address */
    p_p_stExpected = p_stE->p_p_stDsgVar == NULL ? NULL
                   : AI_fn_p_p_stWideDsgVarField(SNA_fn_xWideSource(p_stE->p_p_stDsgVar));
    GAM_fn_vWideCheckField((unsigned char)(p_stN->p_p_stDsgVar == p_p_stExpected
                                           && (p_stE->p_p_stDsgVar == NULL) == (p_p_stExpected == NULL)),
                           "p_p_stDsgVar");
    p_stDsgVarE = p_stE->p_p_stDsgVar == NULL ? NULL : *p_stE->p_p_stDsgVar;
    fn_vCheckDsgMemBuffer(p_stN->p_cDsgMemBufferInit, p_stE->p_cDsgMemBufferInit, p_stDsgVarE, "p_cDsgMemBufferInit");
    fn_vCheckDsgMemBuffer(p_stN->p_cDsgMemBuffer, p_stE->p_cDsgMemBuffer, p_stDsgVarE, "p_cDsgMemBuffer");
}
