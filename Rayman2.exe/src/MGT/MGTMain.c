#include "MGT/MGT.h"
#include "MGT/Specif/PC_MGT.h"
#include "MGT/MGTStruc.h"
#include "POS.h"
#include "GEO/GeoObj.h"
#include "MTH/MTH3D.h"
#include "SPO/HieDraw.h"
#define D_MSMagnet_StructureDefine
#include "GAM/Actions/MSMag.h"
#include "IPO/IPOFunct.h"
#include "GLI/Memory.h"
#include "COL/Inters.h"
#include "GAM.h"

#include "GAM/GameEng.h"

struct HIE_tdstSuperObject_ *MGT_g_aDEF_hActivatedMagnets[8];   /* 0x0050ACA0 */
MGT_tdstModifiedObject *MGT_g_aDEF_hModifiedObjects[20];         /* 0x0050AC40 */
short MGT_g_xMaxIndexOfActivatedMagnet;                          /* 0x0050AC90 */
short MGT_g_xMaxIndexOfModifiedObject;

void __cdecl MGT_fn_vInitTreatement(void);                    /* 0x00441010 */
void __cdecl MGT_fn_vEndTreatement(void);                    /* 0x00441060 */
void __cdecl MGT_fn_bUpdateBoundingVolume(void);                  /* 0x00441420 */
unsigned char __cdecl MGT_fn_bMorphMagnetModif(MGT_tdstMagnetModification *p_stMod); /* 0x004417A0 */
void __cdecl MGT_fn_vClearAlreadyInfluencedPointsOfModifiedObject(MGT_tdstModifiedObject *p_stObj); /* 0x00441F80 */
void __cdecl MGT_fn_vRecurUpdateBoundingVolumeInHierarchy(struct HIE_tdstSuperObject_ *p_uSprObj); /* 0x00441450 */
void __cdecl MGT_fn_vComputeNewPosition(MGT_tdstMagnetModification *p_stUnused, short sPointIdx,
                                                   char *p_cBitmap, unsigned int uCount,
                                                   MTH3D_tdstVector *p_stPosA, MTH3D_tdstVector *p_stOut,
                                                   MTH3D_tdstVector *p_stPosB,
                                                   MTH_tdxReal xNearDist, MTH_tdxReal xFarDist,
                                                   MTH_tdxReal xFalloff, MTH_tdxReal xScale);  /* 0x00441B10 */
void __cdecl MGT_fn_vComputePreviousPosition(MGT_tdstMagnetModification *p_stUnused, short sPointIdx,
                                                     char *p_cBitmap, unsigned long ulCount,
                                                     unsigned long ulDelta, MTH3D_tdstVector *p_stPosA,
                                                     MTH3D_tdstVector *p_stOut);             /* 0x00441CD0 */

#include "GAM/Actions/SectInfo.h"
#include "SCT/SectExt.h"

#include "GEO/GeoBdVol.h"

#include <stdint.h>

#define MGT_M_uiBitmapByteCount(xNbPoints) \
    ((unsigned int)(((unsigned short)(xNbPoints) & 7) != 0) + \
     (unsigned int)((int)(xNbPoints) >> 3))

/* 0x00440D80 */
void __cdecl MGT_fn_vTreatMagnets(void)
{
    struct HIE_tdstSuperObject_       **p_hMagnet;
    MGT_tdxHandleToModifiedObject      *p_hObject;
    MGT_tdxHandleToMagnetModification  *p_hModif;
    MS_tdxHandleToMSMagnet              hMSMagnet;
    MTH3D_tdstVector                    stPosition;
    MTH3D_tdstVector                    stDiff;
    MTH3D_tdstVector                   *p_stOldPosition;
    ACP_tdxIndex                        xIndex;
    ACP_tdxIndex                        xObject;
    ACP_tdxBool                         bModified;

    if (MGT_g_xMaxIndexOfModifiedObject != 0)
        MGT_fn_vInitTreatement();

    for (xIndex = 0, p_hMagnet = MGT_g_aDEF_hActivatedMagnets; xIndex < MGT_g_xMaxIndexOfActivatedMagnet; xIndex++, p_hMagnet++)
    {
        hMSMagnet = *p_hMagnet ? M_GetMSHandle(*p_hMagnet, MSMagnet) : NULL;
        if (hMSMagnet != NULL)
        {
            fn_lMSMagnetGetStatus(hMSMagnet);
            if (fn_bMSMagnetIsNearFarModified(hMSMagnet))
            {
                POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(*p_hMagnet), &stPosition);
                p_stOldPosition = fn_hMSMagnetGetPosition(hMSMagnet);
                MTH3D_M_vSubVector(&stDiff, &stPosition, p_stOldPosition);
                fn_vMSMagnetSetPosition(hMSMagnet, &stPosition);
                MGT_fn_vComputeInfluence(*p_hMagnet, hMSMagnet, xIndex);
            }
            else
            {
                switch (fn_lMSMagnetGetStatus(hMSMagnet))
                {
                case MAGNETOFF:
                case MAGNETRECOVERING:
                    fn_vMSMagnetSetPositionModification(hMSMagnet, 0);
                    MGT_fn_vUpdateInfluence(hMSMagnet, 0);
                    MGT_fn_vSetMagnetModificationUse(hMSMagnet, 1);
                    break;
                case MAGNETON:
                case MAGNETGROWING:
                    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(*p_hMagnet), &stPosition);
                    p_stOldPosition = fn_hMSMagnetGetPosition(hMSMagnet);
                    MTH3D_M_vSubVector(&stDiff, &stPosition, p_stOldPosition);
                    if (MTH3D_M_xSqrVector(&stDiff) > 0.04)   /* 0x0049C840 */
                    {
                        fn_vMSMagnetSetPosition(hMSMagnet, &stPosition);
                        fn_vMSMagnetSetPositionModification(hMSMagnet, 1);
                        MGT_fn_vComputeInfluence(*p_hMagnet, hMSMagnet, xIndex);
                    }
                    else
                    {
                        fn_vMSMagnetSetPositionModification(hMSMagnet, 0);
                        MGT_fn_vSetMagnetModificationUse(hMSMagnet, 1);
                    }
                    break;
                }
            }
        }
    }

    if (MGT_g_xMaxIndexOfModifiedObject != 0)
        MGT_fn_vEndTreatement();

    for (xObject = 0, p_hObject = MGT_g_aDEF_hModifiedObjects; xObject < MGT_g_xMaxIndexOfModifiedObject; xObject++, p_hObject++)
    {
        if (*p_hObject != NULL)
        {
            bModified = FALSE;
            for (xIndex = 0, p_hModif = (*p_hObject)->aDEF_hMagnet; xIndex < MGT_MAX_NUMBEROF_MAGNETS; xIndex++, p_hModif++)
                if (*p_hModif != NULL && MGT_fn_bMorphMagnetModif(*p_hModif))
                    bModified = TRUE;
            if (bModified)
                GEO_vEndModifyObject2((ACP_tdxHandleOfObject)(*p_hObject)->p_stMorphedObject);
        }
    }

    if (MGT_g_xMaxIndexOfModifiedObject != 0)
    {
        MGT_fn_bUpdateBoundingVolume();
        MGT_fn_vUpdateModifiedObjectsList();
    }
    if (MGT_g_xMaxIndexOfActivatedMagnet != 0)
        MGT_fn_vUpdateActivatedMagnetsList();
}

/* 0x00441010 */
void __cdecl MGT_fn_vInitTreatement(void)
{
    short                    sIdx = 0;
    int                      iMag;
    MGT_tdstModifiedObject **pp_stObj = MGT_g_aDEF_hModifiedObjects;
    MGT_tdstMagnetModification **pp_stMag;

    if (0 < MGT_g_xMaxIndexOfModifiedObject) {
        do {
            if (*pp_stObj != (MGT_tdstModifiedObject *)0) {
                MGT_fn_vClearAlreadyInfluencedPointsOfModifiedObject(*pp_stObj);
                pp_stMag = (*pp_stObj)->aDEF_hMagnet;
                for (iMag = MGT_MAX_NUMBEROF_MAGNETS; iMag != 0; iMag--) {
                    if (*pp_stMag != (MGT_tdstMagnetModification *)0)
                        (*pp_stMag)->bUsed = 0;
                    pp_stMag++;
                }
            }
            sIdx = (short)(sIdx + 1);
            pp_stObj++;
        } while (sIdx < MGT_g_xMaxIndexOfModifiedObject);
    }
}

/* 0x00441060 */
void __cdecl MGT_fn_vEndTreatement(void)
{
    short                       sIdx = 0;
    short                       sMag;
    MGT_tdstModifiedObject    **pp_stObj = MGT_g_aDEF_hModifiedObjects;
    MGT_tdstMagnetModification *p_stMod;
    MGT_tdstMagnetModification **pp_stMag;

    if (0 < MGT_g_xMaxIndexOfModifiedObject) {
        do {
            if (*pp_stObj != (MGT_tdstModifiedObject *)0) {
                MGT_fn_vClearAlreadyInfluencedPointsOfModifiedObject(*pp_stObj);
                sMag = 0;
                pp_stMag = (*pp_stObj)->aDEF_hMagnet;
                do {
                    p_stMod = *pp_stMag;
                    if (p_stMod != (MGT_tdstMagnetModification *)0) {
                        if (p_stMod->bUsed != 0)
                            break;
                        MGT_fn_vDeleteMagnetModification(p_stMod);
                    }
                    sMag = (short)(sMag + 1);
                    pp_stMag++;
                } while (sMag < MGT_MAX_NUMBEROF_MAGNETS);
                if (sMag == MGT_MAX_NUMBEROF_MAGNETS)
                    MGT_fn_vDeleteModifiedObjectIfNeeded(sIdx);
            }
            sIdx = (short)(sIdx + 1);
            pp_stObj++;
        } while (sIdx < MGT_g_xMaxIndexOfModifiedObject);
    }
}

void __cdecl MGT_fn_vClearMagnetModificationFlagInHierarchy(struct HIE_tdstSuperObject_ *p_stSuper);
short __cdecl MGT_fn_bComputeInfluenceOnSuperObject(MS_tdxHandleToMSMagnet p_stTarget, short sSubTag, float fRadiusSq, struct HIE_tdstSuperObject_ *p_stSuper);
void __cdecl MGT_fn_vComputeInfluence(struct HIE_tdstSuperObject_ *hMagnetSO, MS_tdxHandleToMSMagnet p_stTarget, short sMagnetIdx)
{
    float           fFar, fFarSq;
    struct HIE_tdstSuperObject_ *p_stSector;
    SECT_tdxHandleOfElementLstCollisionInteraction hCollisionNode;
    short           sSlot;
    int             iCount;
    long            lCount;

    MGT_fn_vUpdateInfluence(p_stTarget, 1);
    MGT_fn_vSetMagnetModificationUse(p_stTarget, 0);
    fFar = fn_xMSMagnetGetFar(p_stTarget);
    fFarSq = MTH_M_xSqr(fFar);
    MGT_fn_vClearMagnetModificationFlagInHierarchy(SECT_hFatherSector);
    p_stSector = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hMagnetSO, SectInfo));
    MGT_fn_bComputeInfluenceOnSuperObject(p_stTarget, sMagnetIdx, fFarSq, p_stSector);

    lCount         = SECT_fn_iGetNumberOfNodesInCollisionList(p_stSector);
    hCollisionNode = SECT_fn_hGetFirstCollisionNodeInCollisionList(p_stSector);
    sSlot          = (short)lCount;
    if (0 < sSlot) {
        iCount = (int)sSlot;
        do {
            MGT_fn_bComputeInfluenceOnSuperObject(p_stTarget, sMagnetIdx, fFarSq,
                                        SECT_GetSectorInCollisionList(hCollisionNode));
            hCollisionNode = SECT_fn_hGetNextCollisionNodeInCollisionList(hCollisionNode);
            iCount--;
        } while (iCount != 0);
    }
    sSlot = 0;
    while (sSlot < MGT_MAX_NUMBEROF_MODIFIEDOBJECTS && fn_hMSMagnetGetMagnetModification(p_stTarget, sSlot) == (MGT_tdstMagnetModification *)0)
        sSlot = (short)(sSlot + 1);
    if (sSlot == MGT_MAX_NUMBEROF_MODIFIEDOBJECTS) {
        if (fn_lMSMagnetGetStatus(p_stTarget) == 3) {
            fn_vMSMagnetSetStatus(p_stTarget, 0);
            MGT_fn_vDeleteMagnetFromMagnetList(sMagnetIdx);
        }
    }
}

short __cdecl MGT_fn_xFindModifiedObject(void *p_stGeo);
unsigned char __cdecl MGT_fn_bComputeInfluenceOnObject(short sSubTag, float fRadiusSq, GEO_tdstGeometricObject *p_stGeo, short *psModIdx, MTH3D_tdstVector *p_stPos, struct HIE_tdstSuperObject_ *h_SuperObject);

/* 0x004411B0 */
short __cdecl MGT_fn_bComputeInfluenceOnSuperObject(MS_tdxHandleToMSMagnet p_stTarget, short sSubTag,
                                                  float fRadiusSq, struct HIE_tdstSuperObject_ *p_stSuper)
{
    ACP_tdxBool                    bTouched = TRUE;
    ACP_tdxBool                    bModified = FALSE;
    ACP_tdxBool                    bBox;
    ACP_tdxIndex                   xModifiedObject;
    ACP_tdxIndex                   i;
    GEO_tdxHandleToMatrix          hMatrix;
    struct HIE_tdstSuperObject_   *hChild;
    POS_tdstCompletePosition       stInv;
    MTH3D_tdstVector              *p_stPosition;
    MTH3D_tdstVector               stLocalPosition;
    MTH3D_tdstVector               stCenter;
    MTH3D_tdstVector               stBoxMin;
    MTH3D_tdstVector               stBoxMax;
    GEO_tdxHandleToParallelBox     hBox;
    GEO_tdxHandleToBoundingSphere  hSphere;
    MTH_tdxReal                    xRadius;
    void                          *p_stGeo;

    p_stGeo = HIE_fn_p_stGetGeometricObjectFromSuperObject(p_stSuper);
    if (p_stGeo != NULL)
    {
        bBox = HIE_fn_SO_bHasABoxBoundingVolume(p_stSuper);
        xModifiedObject = MGT_fn_xFindModifiedObject(p_stGeo);
        bModified = FALSE;
        hMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(p_stSuper);
        p_stPosition = fn_hMSMagnetGetPosition(p_stTarget);
        if (bBox)
        {
            hBox = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(p_stSuper);
            if (hBox != NULL)
            {
                MTH3D_M_vAddVector(&stBoxMax, POS_fn_p_stGetTranslationVector(hMatrix), GEO_fn_pGetMaxPointOfParallelBox(hBox));
                MTH3D_M_vAddVector(&stBoxMin, POS_fn_p_stGetTranslationVector(hMatrix), GEO_fn_pGetMinPointOfParallelBox(hBox));
                bTouched = INT_fn_bIntersectSphereWithBox(p_stPosition, fn_xMSMagnetGetFar(p_stTarget), &stBoxMin, &stBoxMax);
            }
            if (bTouched)
            {
                POS_fn_vInvertMatrix(&stInv, hMatrix);
                POS_fn_vMulMatrixVertex(&stLocalPosition, &stInv, p_stPosition);
            }
        }
        else
        {
            hSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(p_stSuper);
            POS_fn_vInvertMatrix(&stInv, hMatrix);
            POS_fn_vMulMatrixVertex(&stLocalPosition, &stInv, p_stPosition);
            if (hSphere != NULL)
            {
                MTH3D_M_vCopyVector(&stCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hSphere));
                xRadius = GEO_fn_xGetRadiusOfBoundingSphere(hSphere);
                bTouched = INT_fn_bIntersectSphereWithSphere(&stLocalPosition, fn_xMSMagnetGetFar(p_stTarget), &stCenter, xRadius);
            }
        }

        if (bTouched)
        {
            bModified = MGT_fn_bComputeInfluenceOnObject(sSubTag, fRadiusSq, (GEO_tdstGeometricObject *)p_stGeo,
                                                         &xModifiedObject, &stLocalPosition, p_stSuper);
            if (bModified)
                HIE_fn_vSetMagnetModification(p_stSuper, 1);
        }
        if (xModifiedObject != -1 && !bModified && fn_lMSMagnetGetStatus(p_stTarget) == MAGNETRECOVERING)
            MGT_fn_hDeleteIfExistsMagnetModification(xModifiedObject, sSubTag);
    }

    if (bTouched)
    {
        HIE_M_ForEachChildOf(p_stSuper, hChild, i)
            bModified |= MGT_fn_bComputeInfluenceOnSuperObject(p_stTarget, sSubTag, fRadiusSq, hChild);
    }

    HIE_fn_vSetMagnetModification(p_stSuper, bModified);
    return bModified;
}

/* 0x004413F0 */
void __cdecl MGT_fn_vClearMagnetModificationFlagInHierarchy(struct HIE_tdstSuperObject_ *p_stSuper)
{
    struct HIE_tdstSuperObject_ *iChild;

    HIE_fn_vSetMagnetModification(p_stSuper, 0);
    for (iChild = p_stSuper->hFirstElementDyn; iChild != NULL;
         iChild = iChild->hNextBrotherDyn) {
        MGT_fn_vClearMagnetModificationFlagInHierarchy(iChild);
    }
}

/* 0x00441420 */
void __cdecl MGT_fn_bUpdateBoundingVolume(void)
{
    HIE_tdstSuperObject *p_stSprObj;

    for (p_stSprObj = SECT_hFatherSector->hFirstElementDyn;
         p_stSprObj != (HIE_tdstSuperObject *)0;
         p_stSprObj = p_stSprObj->hNextBrotherDyn) {
        if (HIE_fn_bGetMagnetModification(p_stSprObj) != 0)
            MGT_fn_vRecurUpdateBoundingVolumeInHierarchy(p_stSprObj);
    }
}

/* 0x00441450 */
void __cdecl MGT_fn_vRecurUpdateBoundingVolumeInHierarchy(struct HIE_tdstSuperObject_ *p_uSprObj)
{
    GEO_tdstGeometricObject *p_stGeo;
    POS_tdstCompletePosition *p_uMat;
    struct HIE_tdstSuperObject_ *p_uChild;
    GEO_tdxHandleToBoundingSphere hSphere;
    GEO_tdxHandleToParallelBox hBox;
    MTH3D_tdstVector stCenter;
    MTH_tdxReal      xRadius;
    MTH3D_tdstVector stVertexMax;
    MTH3D_tdstVector stVertexMin;
    MTH3D_tdstVector *p_stMax;
    MTH3D_tdstVector *p_stMin;
    MTH3D_tdstVector *p_stPoint;

    if (HIE_fn_bGetMagnetModification(p_uSprObj)) {
        p_stGeo = HIE_fn_p_stGetGeometricObjectFromSuperObject(p_uSprObj);
        p_uMat = HIE_fn_hGetSuperObjectGlobalMatrix(p_uSprObj);
        if (HIE_fn_SO_ulGetFlags(p_uSprObj) & HIE_C_Flag_ulTypeOfBoundingVolume) {
            hBox = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(p_uSprObj);
            if (hBox != NULL) {
                p_stMax = GEO_fn_pGetMaxPointOfParallelBox(hBox);
                p_stMin = GEO_fn_pGetMinPointOfParallelBox(hBox);
                if (p_stGeo != NULL) {
                    p_stPoint = p_stGeo->d_stListOfPoints;
                    MTH3D_M_vCopyVector(&stVertexMax, p_stPoint);
                    MTH3D_M_vCopyVector(&stVertexMin, p_stPoint);
                    MTH3D_M_vMulMatrixVector(p_stMax, POS_fn_vGetTransformMatrixReadOnly(p_uMat), &stVertexMax);
                    MTH3D_M_vMulMatrixVector(p_stMin, POS_fn_vGetTransformMatrixReadOnly(p_uMat), &stVertexMin);
                    GEO_fn_vAddObjectToBox(p_stGeo, p_uMat, p_stMax, p_stMin);
                } else {
                    MTH3D_M_vNullVector(p_stMax);
                    MTH3D_M_vNullVector(p_stMin);
                }
            }
        } else {
            hSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(p_uSprObj);
            if (hSphere != NULL) {
                MTH3D_M_vCopyVector(&stCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hSphere));
                xRadius = GEO_fn_xGetRadiusOfBoundingSphere(hSphere);
                if (p_stGeo != NULL)
                    GEO_fn_vAddObjectToSphere(p_stGeo, &stCenter, &xRadius);
                else {
                    MTH3D_M_vNullVector(&stCenter);
                    xRadius = MTH_C_ZERO;
                }
            }
        }
        for (p_uChild = p_uSprObj->hFirstElementDyn; p_uChild != NULL;
             p_uChild = p_uChild->hNextBrotherDyn) {
            MGT_fn_vRecurUpdateBoundingVolumeInHierarchy(p_uChild);
        }
    }
}

short __cdecl MGT_fn_xCreateModifiedObject(GEO_tdstGeometricObject *p_stGeo);

/* 0x00441630 */
unsigned char __cdecl MGT_fn_bComputeInfluenceOnObject(short sSubTag, float fRadiusSq,
                                                       GEO_tdstGeometricObject *p_stGeo,
                                                       short *psModIdx, MTH3D_tdstVector *p_stPos,
                                                       struct HIE_tdstSuperObject_ *h_SuperObject)
{
    unsigned char               ucResult = 0;
    MGT_tdstMagnetModification *p_stMod  = NULL;
    short                       sPt;
    MTH3D_tdstVector           *p_stVertex;
    MTH3D_tdstVector            stDelta;
    MTH_tdxReal                 xSqrDist;

    p_stVertex = p_stGeo->d_stListOfPoints;
    /* 0x00441630 */
    for (sPt = 0; sPt < p_stGeo->xNbPoints; sPt++, p_stVertex++)
    {
        MTH3D_M_vSubVector(&stDelta, p_stPos, p_stVertex);

        xSqrDist = MTH_M_xSqr(MTH3D_M_xGetXofVector(&stDelta));
        if (MTH_M_bLess(xSqrDist, fRadiusSq))
        {
            xSqrDist = MTH_M_xAdd(MTH_M_xSqr(MTH3D_M_xGetYofVector(&stDelta)), xSqrDist);
            if (MTH_M_bLess(xSqrDist, fRadiusSq))
            {
                xSqrDist = MTH_M_xAdd(MTH_M_xSqr(MTH3D_M_xGetZofVector(&stDelta)), xSqrDist);
                if (MTH_M_bLess(xSqrDist, fRadiusSq))
                {
                    if (p_stMod == NULL)
                    {
                        if (*psModIdx == -1)
                            *psModIdx = MGT_fn_xCreateModifiedObject(p_stGeo);
                        p_stMod = MGT_fn_hFindOrAddMagnetModification(sSubTag, *psModIdx, p_stGeo);
                        if (p_stMod != NULL)
                        {
                            p_stMod->h_SuperObject = h_SuperObject;
                            p_stMod->bUsed = 1;
                            ucResult = 1;
                        }
                    }
                    if (p_stMod != NULL)
                    {
                        p_stMod->d_cFieldBitsModifiedPoints[sPt >> 3] |= 1 << (sPt & 7);
                        p_stMod->d_cFieldBitsInfluencedPoints[sPt >> 3] |= 1 << (sPt & 7);
                    }
                }
            }
        }
    }
    return ucResult;
}

/* 0x00441740 */
void __cdecl MGT_fn_vUpdateInfluence(MS_tdxHandleToMSMagnet p_target, ACP_tdxBool bFlag)
{
    short sSlot = 0;
    do {
        MGT_tdstMagnetModification *p_stMod = fn_hMSMagnetGetMagnetModification(p_target, sSlot);
        if (p_stMod != (MGT_tdstMagnetModification *)0)
            MGT_fn_vClearInfluencedPointsOfMagnetModification(p_stMod);
        sSlot = (short)(sSlot + 1);
    } while (sSlot < MGT_MAX_NUMBEROF_MODIFIEDOBJECTS);
}

/* 0x00441770 */
void __cdecl MGT_fn_vSetMagnetModificationUse(MS_tdxHandleToMSMagnet p_target, ACP_tdxBool bUsed)
{
    short sSlot = 0;
    do {
        MGT_tdstMagnetModification *p_stMod = fn_hMSMagnetGetMagnetModification(p_target, sSlot);
        if (p_stMod != (MGT_tdstMagnetModification *)0)
            p_stMod->bUsed = bUsed;
        sSlot = (short)(sSlot + 1);
    } while (sSlot < MGT_MAX_NUMBEROF_MODIFIEDOBJECTS);
}

/* 0x004417A0 */
unsigned char __cdecl MGT_fn_bMorphMagnetModif(MGT_tdstMagnetModification *p_stMod)
{
    ACP_tdxBool                      bModified;
    ACP_tdxBool                      bRemoved;
    ACP_tdxBool                      bMagnetModified;
    ACP_tdxIndex                     xPoint;
    MGT_tdstModifiedObject          *p_stObj;
    struct GEO_tdstGeometricObject_ *p_stGeo;
    char                            *p_cBits;
    unsigned long                   *p_ulDuration;
    unsigned long                    ulDelta;
    unsigned long                    ulTime;
    MS_tdxHandleToMSMagnet           hMSMagnet;
    MTH3D_tdstVector                *p_stOriginal;
    MTH3D_tdstVector                *p_stPoint;
    MTH3D_tdstVector                *p_stPosition;
    MTH_tdxReal                      xFar;
    MTH_tdxReal                      xNear;
    MTH_tdxReal                      xStrength;
    MTH_tdxReal                      xFalloff;
    MTH_tdxReal                      xInvDuration;
    MTH3D_tdstVector                 stLocalPosition;
    POS_tdstCompletePosition         stInv;

    if (p_stMod == NULL || !MGT_fn_bIsExistModifiedPointsOnMagnetModification(p_stMod))
        return FALSE;

    p_stObj = MGT_g_aDEF_hModifiedObjects[p_stMod->xIndexOfModifiedObject];
    p_cBits = p_stObj->d_cFieldBitsAlreadyInfluencedPoints;
    ulDelta = g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime;
    p_stGeo = p_stObj->p_stMorphedObject;

    if (MGT_g_aDEF_hActivatedMagnets[p_stMod->xIndexOfActivatedMagnet] == NULL)
    {
        /* FIX(BUGS.md#3) */
        /* only set when a point is blended; start them as the active-magnet path does */
        bModified = FALSE;
        bRemoved = FALSE;
        for (xPoint = 0, p_ulDuration = p_stMod->d_ulCurrentDuration, p_stOriginal = p_stObj->d_stOriginalPosition, p_stPoint = p_stGeo->d_stListOfPoints;
             xPoint < p_stGeo->xNbPoints;
             xPoint++, p_ulDuration++, p_stOriginal++, p_stPoint++)
        {
            if ((p_stMod->d_cFieldBitsModifiedPoints[xPoint >> 3] & (1 << (xPoint & 7)))
                && !(p_stMod->d_cFieldBitsInfluencedPoints[xPoint >> 3] & (1 << (xPoint & 7)))
                && *p_ulDuration > 0)
            {
                ulTime = (*p_ulDuration < ulDelta) ? *p_ulDuration : ulDelta;
                *p_ulDuration -= ulTime;
                MGT_fn_vComputePreviousPosition(p_stMod, xPoint, p_cBits, *p_ulDuration, ulDelta, p_stOriginal, p_stPoint);
                bModified = TRUE;
                if (*p_ulDuration == 0)
                {
                    p_stMod->d_cFieldBitsModifiedPoints[xPoint >> 3] &= ~(1 << (xPoint & 7));
                    bRemoved = TRUE;
                }
            }
        }
    }
    else
    {
        hMSMagnet = M_GetMSHandle(MGT_g_aDEF_hActivatedMagnets[p_stMod->xIndexOfActivatedMagnet], MSMagnet);
        if (hMSMagnet == NULL)
            return FALSE;

        xFar = fn_xMSMagnetGetFar(hMSMagnet);
        xNear = fn_xMSMagnetGetNear(hMSMagnet);
        xStrength = fn_xMSMagnetGetStrength(hMSMagnet);
        xFalloff = MTH_M_xSub(xFar, xNear);
        bMagnetModified = fn_bMSMagnetIsNearFarModified(hMSMagnet) || fn_bMSMagnetIsStrengthModified(hMSMagnet) || fn_bMSMagnetIsPositionModified(hMSMagnet);

        if (MTH_M_bDifferentZero(xFalloff))
            xFalloff = MTH_M_xInv(xFalloff);
        else
            xFalloff = MTH_C_ONE;
        xInvDuration = MTH_M_xInv((MTH_tdxReal)hMSMagnet->ulDuration);

        POS_fn_vInvertMatrix(&stInv, HIE_fn_hGetSuperObjectGlobalMatrix(p_stMod->h_SuperObject));
        p_stPosition = fn_hMSMagnetGetPosition(hMSMagnet);
        POS_fn_vMulMatrixVertex(&stLocalPosition, &stInv, p_stPosition);

        p_stGeo = p_stObj->p_stMorphedObject;
        bModified = FALSE;
        bRemoved = FALSE;
        for (xPoint = 0, p_ulDuration = p_stMod->d_ulCurrentDuration, p_stOriginal = p_stObj->d_stOriginalPosition, p_stPoint = p_stGeo->d_stListOfPoints;
             xPoint < p_stGeo->xNbPoints;
             xPoint++, p_ulDuration++, p_stOriginal++, p_stPoint++)
        {
            if (p_stMod->d_cFieldBitsModifiedPoints[xPoint >> 3] & (1 << (xPoint & 7)))
            {
                if (p_stMod->d_cFieldBitsInfluencedPoints[xPoint >> 3] & (1 << (xPoint & 7)))
                {
                    if (*p_ulDuration < hMSMagnet->ulDuration || bMagnetModified)
                    {
                        *p_ulDuration += ulDelta;
                        if (*p_ulDuration > hMSMagnet->ulDuration)
                            *p_ulDuration = hMSMagnet->ulDuration;
                        MGT_fn_vComputeNewPosition(p_stMod, xPoint, p_cBits, *p_ulDuration, p_stOriginal, p_stPoint, p_stPosition,
                                                   xNear, xStrength, xFalloff, xInvDuration);
                        bModified = TRUE;
                    }
                }
                else if (*p_ulDuration > 0)
                {
                    ulTime = (*p_ulDuration < ulDelta) ? *p_ulDuration : ulDelta;
                    *p_ulDuration -= ulTime;
                    MGT_fn_vComputePreviousPosition(p_stMod, xPoint, p_cBits, *p_ulDuration, ulDelta, p_stOriginal, p_stPoint);
                    bModified = TRUE;
                    if (*p_ulDuration == 0)
                    {
                        p_stMod->d_cFieldBitsModifiedPoints[xPoint >> 3] &= ~(1 << (xPoint & 7));
                        bRemoved = TRUE;
                    }
                }
            }
        }
    }

    if (bRemoved && !MGT_fn_bIsExistModifiedPointsOnMagnetModification(p_stMod))
        MGT_fn_vDeleteMagnetModification(p_stMod);
    return bModified;
}

/* 0x00441B10 */
void __cdecl MGT_fn_vComputeNewPosition(MGT_tdstMagnetModification *p_stUnused, short sPointIdx,
                                                   char *p_cBitmap, unsigned int uCount,
                                                   MTH3D_tdstVector *p_stPosA, MTH3D_tdstVector *p_stOut,
                                                   MTH3D_tdstVector *p_stPosB,
                                                   MTH_tdxReal xNearDist, MTH_tdxReal xFarDist,
                                                   MTH_tdxReal xFalloff, MTH_tdxReal xScale)
{
    MTH_tdxReal      xDist, xAmount;
    MTH3D_tdstVector stDiff, stDir, stAmount;

    xAmount = MTH_M_xMul(MTH_M_xLongToReal(uCount), xScale);
    MTH3D_M_vSubVector(&stDiff, p_stPosB, p_stPosA);
    xDist = MTH3D_M_xNormVector(&stDiff);
    MTH3D_M_vNormalizeVector(&stDir, &stDiff);
    if (MTH_M_bLess(xDist, xNearDist))
    {
        if (MTH_M_bLess(xDist, xFarDist))
            xAmount = MTH_M_xMul(xAmount, xDist);
        else
            xAmount = MTH_M_xMul(xAmount, xFarDist);
    }
    else
        xAmount = MTH_M_xMul(MTH_M_xMul(MTH_M_xSub(MTH_C_ONE, MTH_M_xMul(MTH_M_xSub(xDist, xNearDist), xFalloff)), xFarDist), xAmount);
    MTH3D_M_vMulScalarVector(&stAmount, xAmount, &stDir);

    if (p_cBitmap[sPointIdx >> 3] & (1 << (sPointIdx & 7)))
    {
        MTH3D_M_vAddVector(&stDir, p_stPosA, &stAmount);
        MTH3D_M_vAddVector(p_stOut, p_stOut, &stDir);
        MTH3D_M_vMulScalarVector(p_stOut, MTH_C_Inv2, p_stOut);
        return;
    }
    MTH3D_M_vAddVector(p_stOut, p_stPosA, &stAmount);
    p_cBitmap[sPointIdx >> 3] |= 1 << (sPointIdx & 7);
}

/* 0x00441CD0 */
void __cdecl MGT_fn_vComputePreviousPosition(MGT_tdstMagnetModification *p_stUnused, short sPointIdx,
                                                     char *p_cBitmap, unsigned long ulCount,
                                                     unsigned long ulDelta, MTH3D_tdstVector *p_stPosA,
                                                     MTH3D_tdstVector *p_stOut)
{
    MTH3D_tdstVector stDiff, stDelta, stTmp;
    MTH_tdxReal      xRatio;

    MTH3D_M_vSubVector(&stDiff, p_stOut, p_stPosA);
    xRatio = MTH_M_xDiv((MTH_tdxReal)ulCount, (MTH_tdxReal)(ulDelta + ulCount));
    MTH3D_M_vMulScalarVector(&stDelta, xRatio, &stDiff);
    if (p_cBitmap[sPointIdx >> 3] & (1 << (sPointIdx & 7)))
    {
        MTH3D_M_vAddVector(&stTmp, p_stPosA, &stDelta);
        MTH3D_M_vAddVector(p_stOut, p_stOut, &stTmp);
        MTH3D_M_vMulScalarVector(p_stOut, MTH_C_Inv2, p_stOut);
        return;
    }
    MTH3D_M_vAddVector(p_stOut, p_stPosA, &stDelta);
    p_cBitmap[sPointIdx >> 3] |= 1 << (sPointIdx & 7);
}

/* 0x00441E20 */
short __cdecl MGT_fn_xCreateModifiedObject(GEO_tdstGeometricObject *p_stGeo)
{
    MGT_tdstModifiedObject  *p_stObj;
    MGT_tdstModifiedObject **pp_stSlot;
    short                    sIdx;

    p_stObj = (MGT_tdstModifiedObject *)TMP_fnp_vMalloc(sizeof(MGT_tdstModifiedObject));
    p_stObj->p_stMorphedObject = p_stGeo;
    for (sIdx = 0; sIdx < MGT_MAX_NUMBEROF_MAGNETS; sIdx++)
        p_stObj->aDEF_hMagnet[sIdx] = NULL;

    p_stObj->d_cFieldBitsAlreadyInfluencedPoints =
        /* 0x00441E20 */
        (char *)TMP_fnp_vMalloc((p_stGeo->xNbPoints >> 3) + ((p_stGeo->xNbPoints & 7) != 0));
    MGT_fn_vClearAlreadyInfluencedPointsOfModifiedObject(p_stObj);

    /* 0x00441E20 */
    p_stObj->d_stOriginalPosition = (MTH3D_tdstVector *)TMP_fnp_vMalloc(p_stGeo->xNbPoints * sizeof(MTH3D_tdstVector));
    /* 0x00441E20 */
    memcpy(p_stObj->d_stOriginalPosition, p_stGeo->d_stListOfPoints, p_stGeo->xNbPoints * sizeof(MTH3D_tdstVector));

    p_stObj->p_stOctree = p_stGeo->p_stOctree;
    p_stGeo->p_stOctree = NULL;
    p_stObj->h_SuperObject = NULL;

    pp_stSlot = MGT_g_aDEF_hModifiedObjects;
    for (sIdx = 0; sIdx < MGT_g_xMaxIndexOfModifiedObject; sIdx++, pp_stSlot++)
    {
        if (*pp_stSlot == NULL)
        {
            *pp_stSlot = p_stObj;
            return sIdx;
        }
    }
    if (MGT_g_xMaxIndexOfModifiedObject < MGT_MAX_NUMBEROF_MODIFIEDOBJECTS)
    {
        *pp_stSlot = p_stObj;
        MGT_g_xMaxIndexOfModifiedObject++;
        return sIdx;
    }
    return -1;
}

/* 0x00441F00 */
short __cdecl MGT_fn_xFindModifiedObject(void *p_stGeo)
{
    short sIdx;
    MGT_tdstModifiedObject **ppObj;

    sIdx = 0;
    ppObj = MGT_g_aDEF_hModifiedObjects;
    if (0 < MGT_g_xMaxIndexOfModifiedObject) {
        do {
            if (*ppObj != (MGT_tdstModifiedObject *)0 &&
                *(void **)*ppObj == p_stGeo) {
                return sIdx;
            }
            sIdx++;
            ppObj++;
        } while (sIdx < MGT_g_xMaxIndexOfModifiedObject);
    }
    return -1;
}

/* 0x00441F40 */
void __cdecl MGT_fn_vAddMagnetModificationToModifiedObject(MGT_tdstMagnetModification *p_stMod)
{
    MGT_tdstModifiedObject *p_stObj = MGT_g_aDEF_hModifiedObjects[p_stMod->xIndexOfModifiedObject];
    short sIdx;

    for (sIdx = 0; sIdx < MGT_MAX_NUMBEROF_MAGNETS; sIdx++) {
        if (p_stObj->aDEF_hMagnet[sIdx] == 0) {
            p_stObj->aDEF_hMagnet[sIdx] = p_stMod;
            return;
        }
    }
}

/* 0x00441F80 */
void __cdecl MGT_fn_vClearAlreadyInfluencedPointsOfModifiedObject(MGT_tdstModifiedObject *p_stObj)
{
#define MGT_PC_M_xNbPointsOfMorphed(p_stObj) ((p_stObj)->p_stMorphedObject->xNbPoints)
    memset(p_stObj->d_cFieldBitsAlreadyInfluencedPoints, 0,
           ((MGT_PC_M_xNbPointsOfMorphed(p_stObj) & 7) != 0) + (MGT_PC_M_xNbPointsOfMorphed(p_stObj) >> 3));
#undef MGT_PC_M_xNbPointsOfMorphed
}

#include "acp_base.h"
#include <stddef.h>
#ifdef ACP_PC_RETAIL_LAYOUT
typedef char MGT__assert_mod_size[(sizeof(MGT_tdstMagnetModification) == 0x18) ? 1 : -1];
typedef char MGT__assert_mod_hsuper[(offsetof(MGT_tdstMagnetModification, h_SuperObject) == 0x04) ? 1 : -1];
typedef char MGT__assert_mod_bitB[(offsetof(MGT_tdstMagnetModification, d_cFieldBitsInfluencedPoints) == 0x0C) ? 1 : -1];
typedef char MGT__assert_mod_tag[(offsetof(MGT_tdstMagnetModification, xIndexOfActivatedMagnet) == 0x14) ? 1 : -1];
typedef char MGT__assert_mod_used[(offsetof(MGT_tdstMagnetModification, bUsed) == 0x16) ? 1 : -1];
typedef char MGT__assert_obj_size[(sizeof(MGT_tdstModifiedObject) == 0x28) ? 1 : -1];
typedef char MGT__assert_obj_magnets[(offsetof(MGT_tdstModifiedObject, aDEF_hMagnet) == 0x04) ? 1 : -1];
typedef char MGT__assert_obj_hsuper[(offsetof(MGT_tdstModifiedObject, h_SuperObject) == 0x24) ? 1 : -1];
#endif

/* 0x00441FC0 */
void __cdecl MGT_fn_vDeleteMagnetModificationToModifiedObject(MGT_tdstMagnetModification *p_stMod)
{
    MGT_tdstModifiedObject *p_stObj = MGT_g_aDEF_hModifiedObjects[p_stMod->xIndexOfModifiedObject];
    short sIdx;

    for (sIdx = 0; sIdx < MGT_MAX_NUMBEROF_MAGNETS; sIdx++) {
        if (p_stObj->aDEF_hMagnet[sIdx] == p_stMod) {
            p_stObj->aDEF_hMagnet[sIdx] = 0;
            return;
        }
    }
}

/* 0x00441FF0 */
void __cdecl MGT_fn_vDeleteModifiedObject(short sModuleIdx)
{
    MGT_tdstModifiedObject *p_stObj = MGT_g_aDEF_hModifiedObjects[sModuleIdx];
    GEO_tdstGeometricObject *p_stGeo = p_stObj->p_stMorphedObject;

    TMP_fn_vFree((void **)&p_stObj->d_cFieldBitsAlreadyInfluencedPoints);
    /* 0x00441FF0 */
    memcpy(p_stGeo->d_stListOfPoints, p_stObj->d_stOriginalPosition, p_stGeo->xNbPoints * 12);
    TMP_fn_vFree((void **)&p_stObj->d_stOriginalPosition);
    p_stGeo->p_stOctree = p_stObj->p_stOctree;
    GEO_vEndModifyObject2(p_stGeo);
    MGT_g_aDEF_hModifiedObjects[sModuleIdx] = 0;
    if (sModuleIdx == MGT_g_xMaxIndexOfModifiedObject - 1)
        MGT_g_xMaxIndexOfModifiedObject--;
    TMP_fn_vFree((void **)&p_stObj);
}

/* 0x00442090 */
void __cdecl MGT_fn_hDeleteIfExistsMagnetModification(short sModuleIdx, short sSubTag)
{
    MGT_tdstMagnetModification **p_pstSlot;
    short                        sIdx;

    for (sIdx = 0, p_pstSlot = MGT_g_aDEF_hModifiedObjects[sModuleIdx]->aDEF_hMagnet; sIdx < MGT_MAX_NUMBEROF_MAGNETS; sIdx++, p_pstSlot++)
    {
        if (*p_pstSlot != NULL && (*p_pstSlot)->xIndexOfActivatedMagnet == sSubTag)
        {
            MGT_fn_vDeleteMagnetModification(*p_pstSlot);
            return;
        }
    }
}

/* 0x004420D0 */
void __cdecl MGT_fn_vDeleteModifiedObjectIfNeeded(short sModuleIdx)
{
    MGT_tdstModifiedObject *p_stObj = MGT_g_aDEF_hModifiedObjects[sModuleIdx];
    short                   sIdx;

    for (sIdx = 0; sIdx < MGT_MAX_NUMBEROF_MAGNETS; sIdx++) {
        if (p_stObj->aDEF_hMagnet[sIdx] != (MGT_tdstMagnetModification *)0)
            break;
    }

    if (sIdx == MGT_MAX_NUMBEROF_MAGNETS)
        MGT_fn_vDeleteModifiedObject(sModuleIdx);
}

/* 0x00442110 */
MGT_tdstMagnetModification *__cdecl MGT_fn_hFindOrAddMagnetModification(short sSubTag, short sModuleIdx, void *p_stGeo)
{
    MGT_tdstModifiedObject *p_stObj   = MGT_g_aDEF_hModifiedObjects[sModuleIdx];
    short                   sFreeSlot = MGT_MAX_NUMBEROF_MODIFIEDOBJECTS;
    short                   sIdx      = 0;

    (void)p_stGeo;

    do {
        MGT_tdstMagnetModification *p_stMod = p_stObj->aDEF_hMagnet[sIdx];
        if (p_stMod != (MGT_tdstMagnetModification *)0) {
            if (p_stMod->xIndexOfActivatedMagnet == sSubTag)
                return p_stMod;
        } else {
            if (sFreeSlot == MGT_MAX_NUMBEROF_MODIFIEDOBJECTS)
                sFreeSlot = sIdx;
        }
        sIdx++;
    } while (sIdx < MGT_MAX_NUMBEROF_MAGNETS);

    return MGT_fn_hCreateMagnetModification(sSubTag, sModuleIdx);
}

/* 0x00442160 */
MGT_tdstMagnetModification *__cdecl MGT_fn_hCreateMagnetModification(short sActivatedMagnet, short sModuleIdx)
{
    MGT_tdstModifiedObject *p_stObj = MGT_g_aDEF_hModifiedObjects[sModuleIdx];
    MS_tdxHandleToMSMagnet  hMagnet = M_GetMSHandle(MGT_g_aDEF_hActivatedMagnets[sActivatedMagnet], MSMagnet);
    MGT_tdstMagnetModification *p_stMod;
    uint32_t               *p_ulDur;

    p_stMod = (MGT_tdstMagnetModification *)TMP_fnp_vMalloc(sizeof(MGT_tdstMagnetModification));
    p_stMod->xIndexOfActivatedMagnet = sActivatedMagnet;
    p_stMod->xIndexOfModifiedObject  = sModuleIdx;
    p_stMod->h_SuperObject = 0;
    p_stMod->xNbPoints = p_stObj->p_stMorphedObject->xNbPoints;
    MGT_fn_vAddMagnetModificationToModifiedObject(p_stMod);
    fn_vMSMagnetAddMagnetModification(hMagnet, p_stMod);
    p_stMod->d_cFieldBitsInfluencedPoints =
        (char *)TMP_fnp_vMalloc(MGT_M_uiBitmapByteCount(p_stMod->xNbPoints));
    MGT_fn_vClearInfluencedPointsOfMagnetModification(p_stMod);
    p_stMod->d_cFieldBitsModifiedPoints =
        (char *)TMP_fnp_vMalloc(MGT_M_uiBitmapByteCount(p_stMod->xNbPoints));
    MGT_fn_vClearModifiedPointsOfMagnetModification(p_stMod);
    p_ulDur = (uint32_t *)TMP_fnp_vMalloc((unsigned int)((int)p_stMod->xNbPoints << 2));
    p_stMod->d_ulCurrentDuration = (unsigned long *)p_ulDur;
    memset(p_ulDur, 0, (unsigned int)((int)p_stMod->xNbPoints << 2));
    return p_stMod;
}

/* 0x00442260 */
void __cdecl MGT_fn_vClearModifiedPointsOfMagnetModification(void *p_stSub)
{
    MGT_tdstMagnetModification *p_stMod = (MGT_tdstMagnetModification *)p_stSub;

    memset(p_stMod->d_cFieldBitsModifiedPoints, 0,
           ((p_stMod->xNbPoints & 7) != 0) + (p_stMod->xNbPoints >> 3));
}

/* 0x004422A0 */
void __cdecl MGT_fn_vClearInfluencedPointsOfMagnetModification(void *p_stSub)
{
    MGT_tdstMagnetModification *p_stMod = (MGT_tdstMagnetModification *)p_stSub;

    memset(p_stMod->d_cFieldBitsInfluencedPoints, 0,
           ((p_stMod->xNbPoints & 7) != 0) + (p_stMod->xNbPoints >> 3));
}

/* 0x004422E0 */
void __cdecl MGT_fn_vDeleteMagnetModification(MGT_tdstMagnetModification *p_stMod)
{
    TMP_fn_vFree((void **)&p_stMod->d_cFieldBitsInfluencedPoints);
    TMP_fn_vFree((void **)&p_stMod->d_cFieldBitsModifiedPoints);
    TMP_fn_vFree((void **)&p_stMod->d_ulCurrentDuration);
    if (p_stMod->xIndexOfModifiedObject != -1)
        MGT_fn_vDeleteMagnetModificationToModifiedObject(p_stMod);
    if (p_stMod->xIndexOfActivatedMagnet != -1 &&
        MGT_g_aDEF_hActivatedMagnets[p_stMod->xIndexOfActivatedMagnet] != 0) {
        MS_tdxHandleToMSMagnet hMagnet = M_GetMSHandle(MGT_g_aDEF_hActivatedMagnets[p_stMod->xIndexOfActivatedMagnet], MSMagnet);
        if (hMagnet != NULL)
            fn_vMSMagnetDeleteMagnetModification(hMagnet, p_stMod);
    }
    TMP_fn_vFree((void **)&p_stMod);
}

/* 0x00442370 */
unsigned char __cdecl MGT_fn_bIsExistModifiedPointsOnMagnetModification(void *p_stSub)
{
    MGT_tdstMagnetModification *p_stMod = (MGT_tdstMagnetModification *)p_stSub;
    short          sByteCount = (short)MGT_M_uiBitmapByteCount(p_stMod->xNbPoints);
    short          sIdx       = 0;

    for (sIdx = 0; sIdx < sByteCount; sIdx++) {
        if (p_stMod->d_cFieldBitsModifiedPoints[sIdx] != 0)
            break;
    }

    return (unsigned char)(sIdx != sByteCount);
}
