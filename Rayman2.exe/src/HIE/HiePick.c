#include "SND/SND.h"
#include "SPO.h"
#include "HIE/Specif/PC_HiePick.h"
#include "MTH/MTH_flt.h"
#include "AI.h"
#include "COL/Inters.h"
#include "INT/IntersGO.h"
#include "PO/POProto.h"
#include "IPO/IPOFunct.h"
#include "PCS/PCS_Prt.h"
#include "GLI/VisuSet.h"

MTH_tdxReal VoidReal;
ACP_tdxHandleOfObject GeoHandle;

/* 0x004B9A94 */
unsigned long g_ulSpoMask = 0;

#include "HIE/HieSpObj.h"

#include "GAM/ZdxStuff.h"

#include "GAM/Actions/StdGame.h"
#include "GAM/ToolCam.h"

#include "SPO/HieExt.h"

#include "PIC/Picking.h"

#include "GEO/GeoObj.h"
#include "GEO/GeoBdVol.h"
#include "SCT/SectExt.h"

#include "SCT/Sector.h"
#include "GAM.h"
#include "GAM/Actions/SectInfo.h"

#define M_hGetRepositionZoneFromPo(Po) \
    (GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(Po), 0, &VoidReal, &GeoHandle), GeoHandle)

/* 0x0045D390 */
static __inline void HiePick_vCopyTranslationVector(MTH3D_tdstVector *_p_stTrs, MTH3D_tdstVector *_p_stMatrixTrs)
{
    *_p_stTrs = *_p_stMatrixTrs;
}
#define HiePick_vGetTranslationVector(_hMatrix, _p_stTrs) \
    HiePick_vCopyTranslationVector((_p_stTrs), POS_fn_vGetTranslationVectorReadOnly(_hMatrix))

static ACP_tdxIndex fn_xIntersectSegmentWithRepositioningSuperObject( MTH3D_tdstVector *p_stVertexA, MTH3D_tdstVector *p_stVectAB, HIE_tdxHandleToSuperObject _hSprObj, HIE_tdstPickInfo *p_stPickInfo, ACP_tdxIndex *p_xNbPickInfo);

ACP_tdxBool HIE_bIntersectSegmentWithFirstSuperObject( MTH3D_tdstVector *_p_stVertexA, MTH3D_tdstVector *_p_stVectAB, HIE_tdxHandleToSuperObject hSprObj, MTH3D_tdstVector *_p_stHit, MTH3D_tdstVector *_p_stNormal, HIE_tdxHandleToSuperObject *_p_hSprObjHit);

/* 0x0045d150 */
ACP_tdxBool HIE_fn_bIsSegmentIntersectedInCameraSector(POS_tdstCompletePosition *p_stMatA,
                                                             POS_tdstCompletePosition *p_stMatB)
{
    POS_tdstCompletePosition stInv;
    MTH3D_tdstVector stT1, stT2, stAB, stHit, stNormal;
    HIE_tdstSuperObject *hCamera;
    HIE_tdstSuperObject *hSector;
    HIE_tdstSuperObject *hHitSO;
    SECT_tdxHandleOfElementLstGraphicInteraction p_stNode;
    struct tdstEngineObject_ *hEngine;
    SECT_tdstSector *hSectStruct;

    hCamera = CAM_fn_hGetActiveCamera(1);
    POS_fn_vInvertIsoMatrix(&stInv, p_stMatA);
    POS_fn_vGetTranslationVector(&stInv, &stT1);
    POS_fn_vGetTranslationVector(p_stMatB, &stT2);
    MTH3D_M_vSubVector(&stAB, &stT2, &stT1);

    hEngine = (struct tdstEngineObject_ *)hCamera->hLinkedObject.p_Void;
    hSector = fn_h_SectInfoGetCurrentSector(hEngine->h_SectInfo);

    MTH3D_M_vCopyVector(&stT2, &stAB);
    if (HIE_bIntersectSegmentWithFirstSuperObject(&stT1, &stT2, hSector,
                                                  &stHit, &stNormal, &hHitSO))
        return TRUE;

    hSectStruct = (SECT_tdstSector *)hSector->hLinkedObject.p_Void;
    p_stNode = LST2_M_StaticGetFirstElement(&hSectStruct->stListOfSectorsInGraphicInteraction);
    while (p_stNode != NULL) {
        MTH3D_M_vCopyVector(&stT2, &stAB);
        if (HIE_bIntersectSegmentWithFirstSuperObject(&stT1, &stT2, SECT_GetSectorInGraphicList(p_stNode),
                                                      &stHit, &stNormal, &hHitSO))
            return TRUE;
        p_stNode = LST2_M_StaticGetNextElement(p_stNode);
    }
    return FALSE;
}

ACP_tdxBool fn_bDetectIntersectSegmentWithBoundingSphere(
    GEO_tdxHandleToMatrix _p_stCurrentMatrix,
    MTH3D_tdstVector            *_p_stVertexA,
    MTH3D_tdstVector            *_p_stVectAB,
    GEO_tdxHandleToBoundingSphere _hBoundingSphere)
{

	MTH3D_tdstVector	stGlobalSphereCenter;
	MTH_tdxReal			xScaledRadius;

	MTH3D_M_vMulMatrixVector(&stGlobalSphereCenter, &_p_stCurrentMatrix->stRotationMatrixPriv, GEO_fn_pGetCenterPointOfBoundingSphere(_hBoundingSphere));
	MTH3D_M_vAddVector(&stGlobalSphereCenter, POS_fn_vGetTranslationVectorReadOnly(_p_stCurrentMatrix), &stGlobalSphereCenter);

	/* 0x45D32F */
	xScaledRadius = MTH_M_xMul(GEO_fn_xGetRadiusOfBoundingSphere(_hBoundingSphere), POS_fn_xGetMaxScale(_p_stCurrentMatrix));

	return INT_fn_bDetectIntersectSegmentWithSphere (_p_stVertexA, _p_stVectAB, &stGlobalSphereCenter, xScaledRadius);
}

ACP_tdxIndex HIE_bIntersectSegmentWithSuperObject(
    MTH3D_tdstVector    *p_stVertexA,
    MTH3D_tdstVector    *p_stVectAB,
    HIE_tdxHandleToSuperObject hSprObj,
    HIE_tdstPickInfo    *p_stPickInfo)
{
	ACP_tdxIndex xNbPickInfo = 0, xReturnValue;

	HIE_fn_bLoadIdentity();
	xReturnValue = fn_xIntersectSegmentWithRepositioningSuperObject
	(
		p_stVertexA,
		p_stVectAB,
		hSprObj,
		p_stPickInfo,
		&xNbPickInfo
	);

	HIE_fn_bPopMatrix();

	return xReturnValue;
}

static ACP_tdxIndex fn_xIntersectSegmentWithRepositioningSuperObject(
    MTH3D_tdstVector    *p_stVertexA,
    MTH3D_tdstVector    *p_stVectAB,
    HIE_tdxHandleToSuperObject _hSprObj,
    HIE_tdstPickInfo    *p_stPickInfo,
    ACP_tdxIndex               *p_xNbPickInfo)
{
    static GEO_tdxHandleToBoundingSphere hBoundingSphere;   /* 0x004B9964 */
    static GEO_tdxHandleToParallelBox    hParallelBox;      /* 0x004B99F4 */
    static ACP_tdxHandleOfObject			hSentObject;       /* 0x004B99E0 */
    static MTH3D_tdstVector              stMinPoint;        /* 0x004B99C0 */
    static MTH3D_tdstVector              stMaxPoint;        /* 0x004B9958 */
    static ACP_tdxBool                   bBoxBoundingVolume, bIntersect;   /* 0x004B99D4 */
    ACP_tdxIndex							i;
    static long                          lType;             /* 0x004B99D8 */
    HIE_tdxHandleToSuperObject				hChild;
    static MTH3D_tdstVector              stVertexALocal, stVectAB;         /* 0x004B99F8 */
    static POS_tdstCompletePosition      stInvMatrix;       /* 0x004B9968 */
    static GLI_tdstPickedObject          stPickedObject;    /* 0x004B98F8 */
    register unsigned long               ulSpoFlags;

    ulSpoFlags = HIE_M_xGetSuperObjectMember(_hSprObj,ulFlags);

    if (ulSpoFlags & HIE_C_Flag_ulNotPickable)
    {
        return *p_xNbPickInfo;
    }

    lType = HIE_fn_ulGetSuperObjectType(_hSprObj);

    if (lType != HIE_C_ulActor)
    {
        if (ulSpoFlags & g_ulSpoMask)
            return *p_xNbPickInfo;
    }
    else
    {
        if ((!fn_ulStandardGameGetCustomBitsSO(_hSprObj)) & GAM_C_CustBitShadowOnMe)  /* as the original */
        {
            return *p_xNbPickInfo;
        }
    }

    hBoundingSphere = NULL;
    hParallelBox    = NULL;
    hSentObject     = NULL;

    HIE_fn_vPushMatrix(_hSprObj);

    bBoxBoundingVolume = (unsigned char)(ulSpoFlags & HIE_C_Flag_ulTypeOfBoundingVolume);

    if (bBoxBoundingVolume) {
        hParallelBox = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
        if (hParallelBox) {

            MTH3D_tdstVector *p_stMinPoint;
            MTH3D_tdstVector *p_stMaxPoint;
            MTH3D_tdstVector  stTranslation;

            p_stMinPoint = GEO_fn_pGetMinPointOfParallelBox(hParallelBox);
            p_stMaxPoint = GEO_fn_pGetMaxPointOfParallelBox(hParallelBox);
            HiePick_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj), &stTranslation);

            MTH3D_M_vAddVector(&stMinPoint, p_stMinPoint , &stTranslation);
            MTH3D_M_vAddVector(&stMaxPoint, p_stMaxPoint , &stTranslation);
        }
    } else {
        hBoundingSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
    }

    if (!hBoundingSphere && !hParallelBox)
        {

            bIntersect = TRUE;
        }
    else if (!bBoxBoundingVolume)
        {

            bIntersect = fn_bDetectIntersectSegmentWithBoundingSphere(HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj), p_stVertexA, p_stVectAB, hBoundingSphere);
        }
    else
        {

            bIntersect = INT_fn_bDetectIntersectSegmentWithBox(p_stVertexA, p_stVectAB, &stMinPoint, &stMaxPoint,NULL);
        }

    if (bIntersect) {

        if (lType & (HIE_C_ulMirror | HIE_C_ulEDT_Geometric)) {
            hSentObject = HIE_fn_hGetSuperObjectObject(_hSprObj);
        } else if (lType & (HIE_C_ulPO | HIE_C_ulPO_Mirror)) {
            PCS_tdxHandleToPhysicalCollSet hCollSet = PO_fn_hGetCollideSet((PO_tdxHandleToPhysicalObject) HIE_fn_hGetSuperObjectObject (_hSprObj));
            hSentObject = hCollSet ? PCS_fn_hGetZdrGeoObjOfPhysicalCollSet (hCollSet) : NULL;
        }
        else if( lType & (HIE_C_ulIPO | HIE_C_ulIPO_Mirror))
        {
            PCS_tdxHandleToPhysicalCollSet hCollSet = PO_fn_hGetCollideSet (IPO_fn_hGetPhysicalObject
                ((IPO_tdxHandleToInstanciatedPhysicalObject) HIE_fn_hGetSuperObjectObject (_hSprObj)));
            hSentObject = hCollSet ? PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hCollSet) : NULL;
        } else if (lType == HIE_C_ulActor) {
            hSentObject = fn_hMakeOneObjectFromManyZdx(C_ucTypeZdr, _hSprObj);
        }

        if (hSentObject) {
            if (ulSpoFlags & HIE_C_Flag_ulNoTransformationMatrix) {

                MTH3D_tdstVector *p_stMatTransVec;

                p_stMatTransVec = POS_fn_vGetTranslationVectorReadOnly(HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj));

                MTH3D_M_vSubVector (&stVertexALocal , p_stVertexA , p_stMatTransVec);

                MTH3D_M_vCopyVector(&stVectAB,p_stVectAB);
            } else {
                POS_fn_vInvertMatrix(&stInvMatrix,_hSprObj->hGlobalMatrix);

                POS_fn_vMulMatrixVertex(&stVertexALocal,&stInvMatrix, p_stVertexA);

                POS_fn_vMulMatrixVector(&stVectAB, &stInvMatrix, p_stVectAB);

            }

            if (PIC_bIntersectSegmentWithGeometricObject (&stVertexALocal,&stVectAB,hSentObject,&stPickedObject))
            {

                if (*p_xNbPickInfo == 0)
                {

                    p_stPickInfo[0].stPickedObject = stPickedObject;
                    p_stPickInfo[0].hSprObject = _hSprObj;
                    p_stPickInfo[0].hGeoObject = hSentObject;
                    *p_xNbPickInfo = 1;

                    MTH3D_M_vSubVector(p_stVectAB, &(stPickedObject.aDEF_stDataOfElement[0].stHit),p_stVertexA);
                }
                else
                {

                    if (stPickedObject.aDEF_stDataOfElement[0].xDistance < p_stPickInfo[0].stPickedObject.aDEF_stDataOfElement[0].xDistance)
                    {

                        p_stPickInfo[0].stPickedObject = stPickedObject;
                        p_stPickInfo[0].hSprObject = _hSprObj;
                        p_stPickInfo[0].hGeoObject = hSentObject;

                        MTH3D_M_vSubVector(p_stVectAB, &(stPickedObject.aDEF_stDataOfElement[0].stHit),p_stVertexA);
                    }
                }
            }
        }
    }

    if (bIntersect || HIE_fn_SO_bCheckChildren(_hSprObj)) {
        HIE_M_ForEachChildOf(_hSprObj, hChild, i)
        {

            fn_xIntersectSegmentWithRepositioningSuperObject
                (
                p_stVertexA,
                p_stVectAB,
                hChild,
                p_stPickInfo,
                p_xNbPickInfo
                );
        }
    }

    HIE_fn_vPopMatrix();
    return *p_xNbPickInfo;
}

ACP_tdxBool HIE_bIntersectSegmentWithFirstSuperObject(
    MTH3D_tdstVector     *_p_stVertexA,
    MTH3D_tdstVector     *_p_stVectAB,
    HIE_tdxHandleToSuperObject hSprObj,
    MTH3D_tdstVector     *_p_stHit,
    MTH3D_tdstVector     *_p_stNormal,
    HIE_tdxHandleToSuperObject *_p_hSprObjHit)
{
	HIE_aDEF_stTabOfPickInfo	aDEF_stIntersInfo;
	GEO_tdstGeometricObject		*p_stGeomObj;
	GLI_tdstDataOfElement		*p_stDataOfElement;
	MTH3D_tdstVector			stNormal;
	long                        lType;

	if( HIE_bIntersectSegmentWithSuperObject(_p_stVertexA,_p_stVectAB,hSprObj,aDEF_stIntersInfo) > 0)
	{

		p_stGeomObj = aDEF_stIntersInfo[0].hGeoObject;
		p_stDataOfElement = &(aDEF_stIntersInfo[0].stPickedObject.aDEF_stDataOfElement[0]);

		lType = HIE_fn_ulGetSuperObjectType(aDEF_stIntersInfo[0].hSprObject);

		if(lType & (HIE_C_ulEDT_Geometric | HIE_C_ulPO | HIE_C_ulMirror | HIE_C_ulPO_Mirror | HIE_C_ulActor | HIE_C_ulIPO | HIE_C_ulIPO_Mirror))
		{
			*_p_hSprObjHit = aDEF_stIntersInfo[0].hSprObject;
		}
		else
		{
			*_p_hSprObjHit = NULL;
		}

		MTH3D_M_vCopyVector( _p_stHit, &(p_stDataOfElement->stHit));

		if (_p_hSprObjHit && p_stGeomObj->d_xListOfElementsTypes[p_stDataOfElement->xElements] == GEO_C_xElementSpheres)
		{
			MTH3D_tdstVector         stSphereCenter;

			GEO_tdstElementSpheres * p_stElementSpheres = (GEO_tdstElementSpheres *) p_stGeomObj->d_stListOfElements[p_stDataOfElement->xElements];

			POS_fn_vMulMatrixVertex (& stSphereCenter,
									 HIE_fn_hGetSuperObjectGlobalMatrix(* _p_hSprObjHit),
									 & p_stGeomObj->d_stListOfPoints[p_stElementSpheres->d_stListOfSpheres[p_stDataOfElement->xIndexOfFace].xCenterPoint]);
			MTH3D_M_vSubVector       (_p_stNormal, _p_stHit, & stSphereCenter);
			MTH3D_M_vNormalizeVector (_p_stNormal, _p_stNormal);
		}
		else
		{
			GEO_vGetNormalOfGeometricObjectElement(p_stGeomObj,p_stDataOfElement->xElements,p_stDataOfElement->xIndexOfFace,&stNormal);
			POS_fn_vMulMatrixVector(_p_stNormal, HIE_fn_hGetSuperObjectGlobalMatrix(* _p_hSprObjHit), &stNormal);

			MTH3D_M_vNormalizeVector (_p_stNormal, _p_stNormal);
		}

		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

ACP_tdxBool HIE_bDetectIntersectSegmentWithSuperObject(
    MTH3D_tdstVector    *p_stVertexA,
    MTH3D_tdstVector    *p_stVectAB,
    HIE_tdxHandleToSuperObject _hSprObj)
{
    static GEO_tdxHandleToBoundingSphere hBoundingSphere;
    static GEO_tdxHandleToParallelBox    hParallelBox;
    static MTH3D_tdstVector              stMinPoint;
    static MTH3D_tdstVector              stMaxPoint;
    static MTH3D_tdstVector             *p_stTranslation;
    static ACP_tdxBool                   bBoxBoundingVolume, bIntersect;
    static ACP_tdxHandleOfObject			hSentObject;
    ACP_tdxIndex							i;
    HIE_tdxHandleToSuperObject				hChild;
    static long                          lType;
    static MTH3D_tdstVector              stVertexALocal, stVectAB;
    static POS_tdstCompletePosition      stInvMatrix;

    hBoundingSphere = NULL;
    hParallelBox    = NULL;
    hSentObject     = NULL;

    p_stTranslation = POS_fn_vGetTranslationVectorReadOnly(HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj));

    bBoxBoundingVolume = HIE_fn_SO_bHasABoxBoundingVolume(_hSprObj);

    if (bBoxBoundingVolume) {
        hParallelBox = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
        if (hParallelBox) {
            MTH3D_tdstVector *p_stMinPoint;
            MTH3D_tdstVector *p_stMaxPoint;

            p_stMinPoint = GEO_fn_pGetMinPointOfParallelBox(hParallelBox);
            p_stMaxPoint = GEO_fn_pGetMaxPointOfParallelBox(hParallelBox);

            MTH3D_M_vAddVector(&stMinPoint, p_stMinPoint , p_stTranslation);
            MTH3D_M_vAddVector(&stMaxPoint, p_stMaxPoint , p_stTranslation);
        }
    } else {
        hBoundingSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
    }

    if (!hBoundingSphere && !hParallelBox)
        {

            bIntersect = TRUE;
        }
    else if (!bBoxBoundingVolume)
        {

            bIntersect = fn_bDetectIntersectSegmentWithBoundingSphere(HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj), p_stVertexA, p_stVectAB, hBoundingSphere);
        }
    else
        {

            bIntersect = INT_fn_bDetectIntersectSegmentWithBox(p_stVertexA, p_stVectAB, &stMinPoint, &stMaxPoint,NULL);
        }

    if (bIntersect) {
        lType = HIE_fn_ulGetSuperObjectType(_hSprObj);

        if (lType & (HIE_C_ulMirror | HIE_C_ulEDT_Geometric)) {
            hSentObject = HIE_fn_hGetSuperObjectObject(_hSprObj);
        } else if (lType & (HIE_C_ulPO | HIE_C_ulPO_Mirror)) {
            hSentObject = M_hGetRepositionZoneFromPo((PO_tdxHandleToPhysicalObject)HIE_fn_hGetSuperObjectObject(_hSprObj));
        }
        else if( lType & (HIE_C_ulIPO | HIE_C_ulIPO_Mirror))
        {
            hSentObject = M_hGetRepositionZoneFromPo(IPO_fn_hGetPhysicalObject((IPO_tdxHandleToInstanciatedPhysicalObject)HIE_fn_hGetSuperObjectObject(_hSprObj)));
        } else if (lType == HIE_C_ulActor) {
            hSentObject = fn_hMakeOneObjectFromManyZdx(C_ucTypeZdr, _hSprObj);
        }

        if (hSentObject) {
            if (HIE_fn_SO_bHasNoTransformationMatrix(_hSprObj)) {
                MTH3D_M_vSubVector(&stVertexALocal, p_stVertexA, p_stTranslation);
                MTH3D_M_vCopyVector(&stVectAB, p_stVectAB);
            } else {
                POS_fn_vInvertMatrix(&stInvMatrix,_hSprObj->hGlobalMatrix);

                POS_fn_vMulMatrixVertex(&stVertexALocal,&stInvMatrix, p_stVertexA);

                POS_fn_vMulMatrixVector(&stVectAB, &stInvMatrix, p_stVectAB);
            }

            if( INT_fn_bDetectIntersectSegmentWithFaceOfGeometricObject(&stVertexALocal, &stVectAB, hSentObject))
            {
                return TRUE;
            }
        }
    }

    if (bIntersect || HIE_fn_SO_bCheckChildren(_hSprObj)) {
        HIE_M_ForEachChildOf(_hSprObj, hChild, i) {
            if( (HIE_fn_ulGetSuperObjectType(hChild) != HIE_C_ulActor) &&
                 (HIE_bDetectIntersectSegmentWithSuperObject(p_stVertexA,p_stVectAB,hChild))
              )
            {
                return TRUE;
            }
        }
    }
    return FALSE;
}
