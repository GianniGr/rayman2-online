#include <string.h>
#include <stdlib.h>
#include "COL/CollGO.h"
#include "PO/POProto.h"
#include "MOR/MOR.h"
#include "SPO.h"
#include "GEO.h"
#include "GEO/GeoObj.h"
#include "MTH/MTH3D.h"
#include "TMP/Tmp_Ext.h"
#include "GAM.h"
#include "GAM/ChanList.h"

MOR_tdstMorphStruct MorphList[MAX_MORPH_TASKS];   /* 0x0050b200 */

int MaxMorphTask = -1;                                /* 0x004a11d4 */

#include "PO/POStruc.h"
#include "GLI/VisuS_st.h"
#ifdef RAYMAN2_WIDE_LEVELS
#include "GLI/GLI_hwdrv.h"
#endif /* RAYMAN2_WIDE_LEVELS */

#include "GLI/VisuSet.h"

#include "GAM/PlayAnim.h"

/* 0x004435E0 */
ACP_tdxIndex __cdecl MOR_fn_xPrepareMorph(HIE_tdxHandleToSuperObject _hActorSuperObject,
                                          ACP_tdxIndex _xStartIndexInObjectTable,
                                          ACP_tdxIndex _xEndIndexInObjectTable,
                                          int _iNbMillisecond, int _iStart, int _iEnd,
                                          unsigned char _ucMorphType,
                                          ACP_tdxIndex _xChannelIndex)
{
    ACP_tdxIndex            xMorphListIndex;
    ACP_tdxIndex            xFreePosition = -1;
    MOR_tdstMorphStruct    *mp;
    PO_tdstPhysicalObject  *pStartPhysicalObject;
    PO_tdstPhysicalObject  *pEndPhysicalObject;
    short                   j;
    short                   i;

    _xStartIndexInObjectTable--;
    _xEndIndexInObjectTable--;

    xMorphListIndex = fn_hMorphListIndex(_hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->hMorphChannelList, _xChannelIndex);
    if (xMorphListIndex != -1 && MorphList[xMorphListIndex].bInUse == TRUE)
        return -1;

    for (j = 0; j < MAX_MORPH_TASKS; j++)
    {
        if (MorphList[j].bInUse == FALSE)
        {
            xFreePosition = j;
            break;
        }
    }
    if(xFreePosition == -1)
    {
        return -1;
    }

    pStartPhysicalObject = (PO_tdxHandleToPhysicalObject) _hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[_xStartIndexInObjectTable].h_Target;
    pEndPhysicalObject   = (PO_tdxHandleToPhysicalObject) _hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[_xEndIndexInObjectTable].h_Target;

    if (GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet) != GLI_lGetVisualSetNumbertOfLOD(pEndPhysicalObject->_hVisualSet))
        return -1;
    for (i = 0; i < GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet); i++)
    {
        if (GLI_hGetVisualSetGeometricForADistance(pStartPhysicalObject->_hVisualSet, (float)i)->xNbPoints !=
            GLI_hGetVisualSetGeometricForADistance(pEndPhysicalObject->_hVisualSet, (float)i)->xNbPoints)
            return -1;
    }

    mp = MorphList + xFreePosition;

    mp->bInUse                   = TRUE;
    mp->xChannelIndex            = _xChannelIndex;
    mp->hActorSuperObject        = _hActorSuperObject;
    mp->xStartIndexInObjectTable = _xStartIndexInObjectTable;
    mp->xEndIndexInObjectTable   = _xEndIndexInObjectTable;
    mp->iNbMillisecond           = _iNbMillisecond * 10;
    mp->iStart                   = _iStart * 10;
    mp->iEnd                     = _iEnd * 10;
    mp->iCurrent                 = _iStart * 10;
    mp->ucMorphType              = _ucMorphType;
    mp->iStep                    = mp->iStart <= mp->iEnd ? 10 : -10;
    mp->hOriginalPhysicalObject  = pStartPhysicalObject;

    {
        PO_tdstPhysicalObject *pMorphPO = (PO_tdstPhysicalObject *)TMP_M_p_Malloc(sizeof(PO_tdstPhysicalObject));
        GEO_tdstVisualSet     *geoMorph;

        mp->p_stMorphPO = pMorphPO;
        geoMorph = GLI_p_stCreateTMPVisualSet(GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet));
        pMorphPO->_hVisualSet = geoMorph;
        geoMorph->xLastDistance     = pStartPhysicalObject->_hVisualSet->xLastDistance;
        pMorphPO->_hVisualSet->xNbLodDefinitions = (ACP_tdxIndex)GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet);
        pMorphPO->_hCollideSet = pStartPhysicalObject->_hCollideSet;
        pMorphPO->_hBoundingVolume = pStartPhysicalObject->_hBoundingVolume;

        for (i = 0; i < GLI_lGetVisualSetNumbertOfLOD(pMorphPO->_hVisualSet); i++)
        {
            pMorphPO->_hVisualSet->d_xThresholdsTable[i]   = mp->hOriginalPhysicalObject->_hVisualSet->d_xThresholdsTable[i];
            pMorphPO->_hVisualSet->d_p_stLodDefinitions[i] = MOR_fn_xCopyGeometricObjectForMorph(mp->hOriginalPhysicalObject->_hVisualSet->d_p_stLodDefinitions[i]);
        }
    }

    fn_vPutMorphElementInChannel(_hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->hMorphChannelList,
                                      _xChannelIndex,xFreePosition);

    if (xFreePosition > MaxMorphTask)
        MaxMorphTask = xFreePosition;

    return xFreePosition;
}

ACP_tdxIndex __cdecl MOR_fn_xStopMorph(HIE_tdxHandleToSuperObject _hActorSuperObject,
                                       ACP_tdxIndex _xChannelIndex)
{
    ACP_tdxIndex          xMorphListIndex;
    short                 j;
    MOR_tdstMorphStruct * mp = NULL;

    xMorphListIndex = fn_hMorphListIndex (_hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->hMorphChannelList, _xChannelIndex);
    if (xMorphListIndex == -1 || MorphList[xMorphListIndex].bInUse == FALSE)
        return -1;

    for (j = 0; j <= MaxMorphTask; j++)
    {
        mp = MorphList + j;

        if ((mp->bInUse != FALSE) && mp->hActorSuperObject == _hActorSuperObject && mp->xChannelIndex == _xChannelIndex)
            break;
        else
            mp = NULL;
    }

    if (mp == NULL)
        return -1;

    MOR_fn_bRemoveMorphedObjectFromHierarchy(mp->hActorSuperObject,
        mp->p_stMorphPO,
        fn_h3dDataGetCurrentObjectsTable(M_GetMSHandle(mp->hActorSuperObject, 3dData))->d_stObjectsTable[mp->xEndIndexInObjectTable].h_Target);

    MOR_fn_vDeletePhysicalObject(mp->p_stMorphPO);
    mp->p_stMorphPO = NULL;
    MOR_fn_vCleanMorph(mp);
    if (j == MaxMorphTask)
        MaxMorphTask--;

    fn_vRemoveChannelFromMorphList(fn_h3dDataGetMorphList(M_GetMSHandle(_hActorSuperObject, 3dData)), _xChannelIndex);

    return 0;
}

ACP_tdxIndex __cdecl MOR_fn_xMorphing(HIE_tdxHandleToSuperObject _hActorSuperObject,
                                      ACP_tdxIndex _xStartIndexInObjectTable,
                                      ACP_tdxIndex _xEndIndexInObjectTable,
                                      int _iRatio,
                                      ACP_tdxIndex _xChannelIndex)
{
	ACP_tdxIndex	xMorphListIndex;
	short				    j;
	MOR_tdstMorphStruct  * mp;
	PO_tdstPhysicalObject* pStartPhysicalObject;
	PO_tdstPhysicalObject* pEndPhysicalObject;
    ACP_tdxBool            bCreateObject;

	pStartPhysicalObject = (PO_tdxHandleToPhysicalObject) _hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[_xStartIndexInObjectTable].h_Target;
	pEndPhysicalObject = (PO_tdxHandleToPhysicalObject) _hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->h_CurrentObjectsTable->d_stObjectsTable[_xEndIndexInObjectTable].h_Target;

    if (GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet) != GLI_lGetVisualSetNumbertOfLOD(pEndPhysicalObject->_hVisualSet))
        return -1;
    for (j = 0; j < GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet); j++)
    {
        if (pStartPhysicalObject->_hVisualSet->d_p_stLodDefinitions[j]->xNbPoints !=
            pEndPhysicalObject->_hVisualSet->d_p_stLodDefinitions[j]->xNbPoints)
            return -1;
    }

	xMorphListIndex = fn_hMorphListIndex (_hActorSuperObject->hLinkedObject.p_stCharacter->h_3dData->hMorphChannelList,_xChannelIndex);
	if ((xMorphListIndex == -1) || (MorphList [xMorphListIndex] . bInUse == FALSE))
    {
        xMorphListIndex = -1;
	    for(j=0 ; j<MAX_MORPH_TASKS ; j++)
	    {
		    if(MorphList[j] . bInUse == FALSE)
		    {
			    xMorphListIndex = j;
			    break;
		    }
	    }
		if(xMorphListIndex == -1)
		{
			return -1;
		}
        bCreateObject = TRUE;
    }
    else bCreateObject = FALSE;

	mp = MorphList + xMorphListIndex;
	mp -> bInUse                   = TRUE;
    mp -> xChannelIndex            = _xChannelIndex;
	mp -> hActorSuperObject        = _hActorSuperObject;
	mp -> xStartIndexInObjectTable = _xStartIndexInObjectTable;
	mp -> xEndIndexInObjectTable   = _xEndIndexInObjectTable;
	mp -> iNbMillisecond           = 100;
	mp -> iEnd                     = _iRatio;
	mp -> iStart                   = mp -> iEnd - 1;
	mp -> iCurrent                 = mp -> iStart;
	mp -> ucMorphType              = MORPH_WAITATEND;
    mp -> iStep                    = 10;
    mp -> hOriginalPhysicalObject  = pStartPhysicalObject;
    if (bCreateObject)
    {

        PO_tdstPhysicalObject *pMorphPO = (PO_tdstPhysicalObject *)TMP_M_p_Malloc(sizeof(PO_tdstPhysicalObject));
        GEO_tdstVisualSet     *geoMorph;

        mp->p_stMorphPO = pMorphPO;
        geoMorph = GLI_p_stCreateTMPVisualSet(GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet));
        pMorphPO->_hVisualSet = geoMorph;
        geoMorph->xLastDistance     = pStartPhysicalObject->_hVisualSet->xLastDistance;
        pMorphPO->_hVisualSet->xNbLodDefinitions = (ACP_tdxIndex)GLI_lGetVisualSetNumbertOfLOD(pStartPhysicalObject->_hVisualSet);
        pMorphPO->_hCollideSet = pStartPhysicalObject->_hCollideSet;
        pMorphPO->_hBoundingVolume = pStartPhysicalObject->_hBoundingVolume;

        for (j = 0; j < GLI_lGetVisualSetNumbertOfLOD(pMorphPO->_hVisualSet); j++)
        {
            pMorphPO->_hVisualSet->d_xThresholdsTable[j]   = mp->hOriginalPhysicalObject->_hVisualSet->d_xThresholdsTable[j];
            pMorphPO->_hVisualSet->d_p_stLodDefinitions[j] = MOR_fn_xCopyGeometricObjectForMorph(mp->hOriginalPhysicalObject->_hVisualSet->d_p_stLodDefinitions[j]);
        }

    	fn_vPutMorphElementInChannel (_hActorSuperObject -> hLinkedObject . p_stCharacter -> h_3dData -> hMorphChannelList ,
                                      _xChannelIndex , xMorphListIndex);
    }
    if (xMorphListIndex > MaxMorphTask)  MaxMorphTask = xMorphListIndex;
	return	xMorphListIndex;
}

#ifdef RAYMAN2_WIDE_LEVELS
/* what each task's copy was made from last: the hardware branch draws it from the two sources' GPU twins */
typedef struct MOR_tdstHwMorph_
{
    GEO_tdstVisualSet *hStart;
    GEO_tdstVisualSet *hEnd;
    MTH_tdxReal        xRatio;
} MOR_tdstHwMorph;

static MOR_tdstHwMorph MOR_gs_a_stHwMorph[MAX_MORPH_TASKS];   /* hStart NULL: not made yet */

/* for this step; also for a copy that waits at its end and is not made again */
static void MOR_fn_vSetHwMorph(const MOR_tdstMorphStruct *mp, long bWaiting)
{
    const MOR_tdstHwMorph *p_stHwMorph = &MOR_gs_a_stHwMorph[mp - MorphList];
    short j;

    if (p_stHwMorph->hStart == NULL)
        return;
    for (j = 0; j < GLI_lGetVisualSetNumbertOfLOD(p_stHwMorph->hStart); j++)
        GLI_fn_vHwSetMorph(mp->p_stMorphPO->_hVisualSet->d_p_stLodDefinitions[j], p_stHwMorph->hStart->d_p_stLodDefinitions[j],
                           p_stHwMorph->hEnd->d_p_stLodDefinitions[j], p_stHwMorph->xRatio, bWaiting);
}
#endif /* RAYMAN2_WIDE_LEVELS */

void __cdecl MOR_fn_vMorphTo(MOR_tdstMorphStruct *mp)
{
    MTH_tdxReal            xRatio;
    short                  j, k;
    PO_tdstPhysicalObject *phy1, *phy2, *phy3;

    xRatio = MTH_M_xDiv (MTH_M_xLongToReal (mp -> iCurrent) , MTH_M_xLongToReal (mp -> iNbMillisecond));
    if (MTH_M_bGreater (xRatio , MTH_C_ONE ))
		xRatio = MTH_C_ONE;
    else if (MTH_M_bLess    (xRatio , MTH_C_ZERO))
		xRatio = MTH_C_ZERO;

    phy1 = (PO_tdxHandleToPhysicalObject) mp -> hActorSuperObject -> hLinkedObject . p_stCharacter -> h_3dData ->
                                                h_CurrentObjectsTable -> d_stObjectsTable [mp -> xStartIndexInObjectTable] . h_Target;
    phy2 = (PO_tdxHandleToPhysicalObject) mp -> hActorSuperObject -> hLinkedObject . p_stCharacter -> h_3dData ->
                                                h_CurrentObjectsTable -> d_stObjectsTable [mp -> xEndIndexInObjectTable  ] . h_Target;
    phy3 = mp->p_stMorphPO;

    for (j = 0; j < GLI_lGetVisualSetNumbertOfLOD(phy1->_hVisualSet); j++)
    {
        GEO_tdstGeometricObject *geo1 = phy1->_hVisualSet->d_p_stLodDefinitions[j];
        GEO_tdstGeometricObject *geo2 = phy2->_hVisualSet->d_p_stLodDefinitions[j];
        GEO_tdstGeometricObject *geo3 = phy3->_hVisualSet->d_p_stLodDefinitions[j];

        for (k = 0; k < geo3->xNbPoints; k++)
        {
            MTH3D_M_vLinearInterpolVector(&geo3->d_stListOfPoints[k], &geo1->d_stListOfPoints[k], &geo2->d_stListOfPoints[k], xRatio);
        }

        GEO_vEndModifyObject2(geo3);
    }
#ifdef RAYMAN2_WIDE_LEVELS
    MOR_gs_a_stHwMorph[mp - MorphList].hStart = phy1->_hVisualSet;
    MOR_gs_a_stHwMorph[mp - MorphList].hEnd = phy2->_hVisualSet;
    MOR_gs_a_stHwMorph[mp - MorphList].xRatio = xRatio;
    MOR_fn_vSetHwMorph(mp, FALSE);
#endif /* RAYMAN2_WIDE_LEVELS */
}

void MOR_fn_vCleanMorph (MOR_tdstMorphStruct * mp)
{
	if( mp -> bInUse == FALSE)
	{
		return;
	}

#ifdef RAYMAN2_WIDE_LEVELS
	MOR_gs_a_stHwMorph[mp - MorphList].hStart = NULL;
#endif /* RAYMAN2_WIDE_LEVELS */
	memset(mp , 0 , sizeof (MOR_tdstMorphStruct));

	mp -> bInUse = FALSE;
}

void __cdecl GEO_fn_vMorphAddInMainLoop(void)
{
    short i;
    MOR_tdstMorphStruct *mp;
    int iIncrement;

#ifdef RAYMAN2_WIDE_LEVELS
    GLI_fn_vHwClearMorphs();
#endif /* RAYMAN2_WIDE_LEVELS */
    for (i = 0; i <= MaxMorphTask; i++)
    {
        mp = MorphList + i;

        if (mp->bInUse == FALSE)
            continue;

        iIncrement   = (long)g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime * mp->iStep;
        mp->iCurrent += iIncrement;

        switch (mp->ucMorphType)
        {
        case MORPH_STOPATEND:
            if (mp->iCurrent > mp->iEnd)
            {

                MOR_fn_bRemoveMorphedObjectFromHierarchy(mp->hActorSuperObject, mp->p_stMorphPO,
                    fn_h3dDataGetCurrentObjectsTable(M_GetMSHandle(mp->hActorSuperObject, 3dData))->d_stObjectsTable[mp->xEndIndexInObjectTable].h_Target);
                MOR_fn_vDeletePhysicalObject(mp->p_stMorphPO);
                fn_vRemoveChannelFromMorphList(fn_h3dDataGetMorphList(M_GetMSHandle(mp->hActorSuperObject, 3dData)), mp->xChannelIndex);
                MOR_fn_vCleanMorph(mp);
                if (i == MaxMorphTask)
                    MaxMorphTask--;
                break;
            }
            MOR_fn_vMorphTo(mp);
            break;

        case MORPH_WAITATEND:
            if (mp->iCurrent > mp->iEnd)
            {
                if (mp->iCurrent - iIncrement < mp->iEnd)
                    mp->iCurrent = mp->iEnd;
                else
                {
#ifdef RAYMAN2_WIDE_LEVELS
                    MOR_fn_vSetHwMorph(mp, TRUE);
#endif /* RAYMAN2_WIDE_LEVELS */
                    break;
                }
            }
            MOR_fn_vMorphTo(mp);
            break;

        case MORPH_ROLLBACKATEND:
            if (mp->iCurrent > mp->iEnd)
            {
                if (mp->iCurrent < mp->iEnd + (mp->iEnd - mp->iStart))
                    mp->iCurrent = mp->iEnd - (mp->iCurrent - mp->iEnd);
                else
                    mp->iCurrent = mp->iEnd;
                mp->iStep = -abs(mp->iStep);
            }
            else if (mp->iCurrent < mp->iStart)
            {
                if (mp->iCurrent > mp->iStart - (mp->iEnd - mp->iStart))
                    mp->iCurrent = mp->iStart + (mp->iStart - mp->iCurrent);
                else
                    mp->iCurrent = mp->iStart;
                mp->iStep = abs(mp->iStep);
            }
            MOR_fn_vMorphTo(mp);
            break;
        }
    }
}

void  fn_vLastDeinitMorphTaskList()
{
	ACP_tdxIndex i;
	for(i=0 ; i<=MaxMorphTask ; i++)
	{

		if(MorphList[i] . bInUse != FALSE )
		{
			MOR_fn_vCleanMorph (MorphList + i);
		}
	}
}

/* 0x0045dc60 */
ACP_tdxBool __cdecl MOR_fn_bIsChannelMorphed(HIE_tdxHandleToSuperObject _hActorSuperObject,
                                             ACP_tdxIndex _xChannelIndex)
{
    short                 i;
    MOR_tdstMorphStruct  *mp;

    for (i = 0; i <= MaxMorphTask; i++)
    {
        mp = MorphList + i;

        if (mp->bInUse
            && mp->hActorSuperObject == _hActorSuperObject
            && mp->xChannelIndex == _xChannelIndex)
        {

            if ((mp -> ucMorphType == MORPH_WAITATEND || mp -> ucMorphType == MORPH_STOPATEND) && mp -> iCurrent >= mp -> iEnd)
                return FALSE;
            else
                return TRUE;
        }
    }

    return FALSE;
}
void __cdecl MOR_fn_vRemoveAllMorphedObjects(void)
{
    ACP_tdxIndex            i;
    MOR_tdstMorphStruct   * mp;

    for (i = 0 ; i <= MaxMorphTask ; i ++) {
        mp = MorphList + i;
        if (mp->bInUse != 0) {
            MOR_fn_bRemoveMorphedObjectFromHierarchy(mp->hActorSuperObject,
                                                     mp->p_stMorphPO,
                                                     mp->hOriginalPhysicalObject);

            if (mp->hActorSuperObject->hLinkedObject.p_stCharacter->h_StandardGame) {
                fn_vRemoveChannelFromMorphList   (mp -> hActorSuperObject -> hLinkedObject . p_stCharacter -> h_3dData -> hMorphChannelList, mp -> xChannelIndex);
            }
            MOR_fn_vDeletePhysicalObject(mp->p_stMorphPO);
            MOR_fn_vCleanMorph(mp);
        }
    }
    MaxMorphTask = -1;
}

ACP_tdxBool __cdecl MOR_fn_bRemoveMorphedObjectFromHierarchy(
    HIE_tdxHandleToSuperObject hSuperObject, PO_tdstPhysicalObject *p_stPhysicalObjectToRemove,
    PO_tdstPhysicalObject *p_stPhysicalObjectToPut)
{
    HIE_tdxHandleToSuperObject hChildSuperObject;
    ACP_tdxIndex i;

    if (HIE_fn_hGetSuperObjectObject(hSuperObject) == p_stPhysicalObjectToRemove)
    {
        HIE_fn_vSetSuperObjectObjectAndType(hSuperObject, p_stPhysicalObjectToPut, HIE_C_ulPO);
        return TRUE;
    }

    HIE_M_ForEachChildOf(hSuperObject, hChildSuperObject, i)
    {
        if (MOR_fn_bRemoveMorphedObjectFromHierarchy(hChildSuperObject,
                p_stPhysicalObjectToRemove, p_stPhysicalObjectToPut))
            return TRUE;
    }

    return FALSE;
}

PO_tdxHandleToPhysicalObject __cdecl MOR_fn_hGetMorphedObject(ACP_tdxIndex _xIndex)
{
    return MorphList[_xIndex].p_stMorphPO;
}

void __cdecl MOR_fn_vDoMorph(ACP_tdxIndex _xIndex)
{
    MOR_fn_vMorphTo(&MorphList[_xIndex]);
}

ACP_tdxHandleOfObject __cdecl MOR_fn_xCopyGeometricObjectForMorph(GEO_tdstGeometricObject *_pGeometricObjectToCopy)
{
    GEO_tdstGeometricObject *pNew;
    /* 0x004440D0 */
    short xNbPoints   = (short)_pGeometricObjectToCopy->xNbPoints;
    short xNbElements = (short)_pGeometricObjectToCopy->xNbElements;
    short i;

    GEO_vCreateTMPGeometricObject((ACP_tdxHandleOfObject *)&pNew, xNbPoints, xNbElements);
    if (pNew == NULL)
        return NULL;

    memcpy(pNew->d_stListOfPoints, _pGeometricObjectToCopy->d_stListOfPoints,
           (size_t)xNbPoints * sizeof(MTH3D_tdstVector));
    memcpy(pNew->d_stListOfPointsNormals, _pGeometricObjectToCopy->d_stListOfPointsNormals,
           (size_t)xNbPoints * sizeof(MTH3D_tdstVector));
    memcpy(pNew->d_xListOfElementsTypes, _pGeometricObjectToCopy->d_xListOfElementsTypes,
           (size_t)xNbElements * sizeof(ACP_tdxIndex));

#define MOR_M_CopyElement(_type) \
        pNew->d_stListOfElements[i] = TMP_fnp_vMalloc(sizeof(_type)); \
        if (pNew->d_stListOfElements[i] == NULL) \
            return NULL; \
        pNew->d_xListOfElementsTypes[i] = _pGeometricObjectToCopy->d_xListOfElementsTypes[i]; \
        memcpy(pNew->d_stListOfElements[i], _pGeometricObjectToCopy->d_stListOfElements[i], sizeof(_type))
    for (i = 0; i < xNbElements; i++)
    {
        /* 0x444470 */
        switch (_pGeometricObjectToCopy->d_xListOfElementsTypes[i])
        {
        case GEO_C_xElementPoints:
            MOR_M_CopyElement(GEO_tdstElementPoints);
            break;
        case GEO_C_xElementLines:
            MOR_M_CopyElement(GEO_tdstElementLines);
            break;
        case GEO_C_xElementFaceMapDescriptors:
            MOR_M_CopyElement(GEO_tdstElementFaceMapDescriptors);
            break;
        case GEO_C_xElementSprites:
            MOR_M_CopyElement(GEO_tdstElementSprite);
            break;
        case GEO_C_xElementSpheres:
            MOR_M_CopyElement(GEO_tdstElementSpheres);
            break;
        case GEO_C_xElementAlignedBoxes:
            MOR_M_CopyElement(GEO_tdstElementAlignedBoxes);
            break;
        case GEO_C_xElementCones:

            /* FIX(BUGS.md#31) */
            MOR_M_CopyElement(GEO_tdstElementCones);
            break;
        case GEO_C_xElementTMeshes:
            MOR_M_CopyElement(GEO_tdstElementTMeshes);
            break;
        case GEO_C_xElementIndexedTriangles:
            MOR_M_CopyElement(GEO_tdstElementIndexedTriangles);
            break;
        case GEO_C_xElementNULL:
            break;
        }
    }
#undef MOR_M_CopyElement

    return pNew;
}

void __cdecl MOR_fn_vDeleteGeometricObject(ACP_tdxHandleOfObject *_ppGeometricObject)
{
    GEO_tdstGeometricObject **ppGeo = (GEO_tdstGeometricObject **)_ppGeometricObject;
    GEO_tdstGeometricObject  *pGeo  = *ppGeo;
    long i;

    /* 0x004444A0 */
    for (i = 0; i < pGeo->xNbElements; i++)
    {
        switch (pGeo->d_xListOfElementsTypes[i])
        {
        case GEO_C_xElementNULL:
            break;
        case GEO_C_xElementSprites:
        case GEO_C_xElementPoints:
        case GEO_C_xElementCones:
            TMP_M_Free(pGeo->d_stListOfElements[i]);
            break;
        case GEO_C_xElementTMeshes:
        case GEO_C_xElementLines:
        case GEO_C_xElementSpheres:
            TMP_M_Free(pGeo->d_stListOfElements[i]);
            break;
        case GEO_C_xElementIndexedTriangles:
        case GEO_C_xElementFaceMapDescriptors:
        case GEO_C_xElementAlignedBoxes:
            TMP_M_Free(pGeo->d_stListOfElements[i]);
            break;
        }
    }

    TMP_M_Free(pGeo->d_stListOfPoints);
    TMP_M_Free(pGeo->d_stListOfPointsNormals);
    TMP_M_Free(pGeo->d_xListOfElementsTypes);
    TMP_M_Free(pGeo->d_stListOfElements);
    TMP_M_Free(pGeo);
    *ppGeo = NULL;
}

void __cdecl MOR_fn_vDeletePhysicalObject(struct PO_tdstPhysicalObject_ *_pPhysicalObject)
{
    short i;

    /* 0x00444570 */
    for (i = 0; i < _pPhysicalObject->_hVisualSet->xNbLodDefinitions; i++)
        MOR_fn_vDeleteGeometricObject(&_pPhysicalObject->_hVisualSet->d_p_stLodDefinitions[i]);

    /* 0x00444570 */
    TMP_M_Free(_pPhysicalObject->_hVisualSet->d_xThresholdsTable);
    /* 0x00444570 */
    TMP_M_Free(_pPhysicalObject->_hVisualSet->d_p_stLodDefinitions);
    TMP_M_Free(_pPhysicalObject->_hVisualSet);
    TMP_M_Free(_pPhysicalObject);
}
