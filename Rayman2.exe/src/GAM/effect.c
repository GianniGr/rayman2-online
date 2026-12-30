#include "GAM.h"
#include "SPO.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "GAM/effect.h"
#include "GAM/Specif/PC_Effect.h"

#include "GAM/Actions/MSPrtSrc.h"
#include "GAM/Actions/SectInfo.h"

extern ACP_tdxBool __cdecl fn_bIsCharacterCrossingASurfaceOfWater(HIE_tdstSuperObject *_hCharacter, MTH3D_tdstVector *_p_stVector);
/* 0x0040C3F0 */
void __cdecl fn_vGenerateFoamInStreak(tdstWaterStreakEffect *_hWaterStreak, long _lElapsedTime, MTH3D_tdstVector *_p_stPosition);

void __cdecl fn_v_FootPath_Compute(HIE_tdstSuperObject *_hCharacter, ACP_tdxIndex _xType);

static float            gs_fDeltaZ = 0.01f; /* 0x0049F84C */

/* 0x0040C3B0 */
void __cdecl fn_vTreatWaterStreak(tdstWaterStreakEffect *_hWaterStreak, long _lElapsedTime)
{
    long lIndex;
    tdstWaterFoam *p_stFoam;

    p_stFoam = _hWaterStreak->a_stFoams;
    for (lIndex = 0; lIndex < _hWaterStreak->lNbFoams; lIndex++, p_stFoam++)
    {
        if (p_stFoam->bFoamIsActive != 0)
        {
            p_stFoam->lLifeTime = p_stFoam->lLifeTime - _lElapsedTime;
            if (p_stFoam->lLifeTime <= 0)
                p_stFoam->bFoamIsActive = 0;
        }
    }
}
static float            gs_fSPZ = 0.3f; /* 0x0049F850 */
static MTH3D_tdstVector gs_stPicking = { 0, 0, -0.6f }; /* 0x0049F858 */

/* 0x0040C3F0 */
void __cdecl fn_vGenerateFoamInStreak(tdstWaterStreakEffect *_hWaterStreak, long _lElapsedTime, MTH3D_tdstVector *_p_stPosition)
{
    long lIndex;
    unsigned long ulNow;
    tdstWaterFoam *p_stFoam;

    ulNow = g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
    if ((_hWaterStreak->ulLastTimeOfShift - ulNow) <= (unsigned long)_hWaterStreak->lTimeBetweenTwoShifts)
        return;
    _hWaterStreak->ulLastTimeOfShift = ulNow;

    p_stFoam = _hWaterStreak->a_stFoams;
    for (lIndex = 0; lIndex < _hWaterStreak->lNbFoams; lIndex++, p_stFoam++)
    {
        if (p_stFoam->bFoamIsActive == 0)
        {
            p_stFoam->lLifeTime = _hWaterStreak->lLifeTime;
            p_stFoam->stPosition.xX = _p_stPosition->xX;
            p_stFoam->stPosition.xY = _p_stPosition->xY;
            p_stFoam->stPosition.xZ = _p_stPosition->xZ;
            p_stFoam->bFoamIsActive = 1;
            return;
        }
    }
}

/* 0x0040C450 */
void __cdecl fn_vWaterStreakEffect(GLD_tdstViewportAttributes *_p_stViewportAttr, HIE_tdxHandleToSuperObject _hCharacter, long _lDrawMask)
{
   GAM_tdxHandleToWaterStreakEffect hWaterStreak;
   long lElapsedTime;
   MTH3D_tdstVector stV;

   if( M_GetMSHandle(_hCharacter,MSPrtSrc) )
   {
      hWaterStreak = fn_hMSPrtSrcGetWaterStreakGenerator( M_GetMSHandle(_hCharacter,MSPrtSrc) );
      if( !hWaterStreak )
         return;

      lElapsedTime = g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime;

      if( fn_bIsCharacterCrossingASurfaceOfWater(_hCharacter,&stV) )
      {

         fn_vGenerateFoamInStreak(hWaterStreak,lElapsedTime,&stV);
      }

      fn_vTreatWaterStreak(hWaterStreak,lElapsedTime);
   }
}

void fn_vInitWaterStreakEffect(void)
{
}
static ACP_tdxIndex     gs_a2a6_xUV[2][6] = { {0,1,3,1,2,3}, {1,0,2,0,3,2} }; /* 0x0049F868 */
static ACP_tdxIndex     gs_a4a2_xChangeSign[4][2] = { { 0, 0}, { 1, 0}, { 0, 1}, { 1,0} }; /* 0x0049F880 */

/* 0x0040C4B0 */
void __cdecl fn_v_FootPath_ReInit(tdstFootPath *_hFootPath)
{
    ACP_tdxIndex xLevel;
    int xI;

    if (_hFootPath->a8_hGeomObj[0] != 0)
    {
        xLevel = 0;
        if (0 < _hFootPath->xNumberOfAlphaLevels)
        {
            do
            {
                xI = (int)xLevel;
                xLevel = xLevel + 1;
                _hFootPath->a8_xNextFaces[xI] = 0;
                _hFootPath->a8_xNumberOfFaces[xI] = 0;
                ((GEO_tdstElementIndexedTriangles *)(_hFootPath->a8_hGeomObj[xI]->d_stListOfElements[0]))->xNbFaces = 0;
            } while (xLevel < _hFootPath->xNumberOfAlphaLevels);
        }
    }
}

/* 0x0040C4F0 */
void __cdecl fn_v_FootPath_Add(HIE_tdxHandleToSuperObject _hCharacter, ACP_tdxIndex _xFootPrintType)
{
    void *hMSPrtSrc = M_GetMSHandle((HIE_tdstSuperObject *)_hCharacter, MSPrtSrc);

    if (hMSPrtSrc != 0)
    {
        tdstFootPath *hFootPath = (tdstFootPath *)fn_hMSPrtSrcGetFootPath(hMSPrtSrc);
        if (hFootPath->a8_hGeomObj[0] != 0)
            fn_v_FootPath_Compute((HIE_tdstSuperObject *)_hCharacter, _xFootPrintType);
    }
}

#include "GEO.h"
#include "GMT/GmtFunct.h"
#include <string.h>
void __cdecl fn_v_FootPath_Compute(HIE_tdstSuperObject *_hCharacter, ACP_tdxIndex _xType)
{
    long                             eType;
    tdstFootPath                    *hFootPath;
    HIE_tdstSuperObject             *hSector;
    POS_tdstCompletePosition        *hMatrix;
    MTH3D_tdstVector                 stVectorI, stVectorJ, stVectorK, stPos, stPicked, stPoint;
    ACP_tdxIndex                     xHit = FALSE;
    MTH3D_tdstVector                 a4_stPoint[4];
    GEO_tdstGeometricObject         *hObject = NULL;
    ACP_tdxIndex                     xElement = 0;
    GMT_tdxHandleToGameMaterial      hGameMaterial;
    GMT_tdxHandleToCollideMaterial   hCollideMaterial;
    ACP_tdxIndex                     xI, xLevel, xSrcFace, xDstFace;
    GEO_tdstElementIndexedTriangles *hSrcElement, *hDstElement;
    MTH3D_tdstVector                *p_stDstPoint;

    hFootPath = (tdstFootPath *)fn_hMSPrtSrcGetFootPath(M_GetMSHandle(_hCharacter, MSPrtSrc));
    hSector = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(_hCharacter, SectInfo));
    hMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter);

    POS_fn_vGetTranslationVector(hMatrix, &stPos);
    POS_fn_vGetRotationMatrix(hMatrix, &stVectorI, &stVectorJ, &stVectorK);
    POS_fn_vRotateVector(&stVectorK, hMatrix, &hFootPath->a2_stOffset[_xType]);
    MTH3D_M_vAddVector(&stPos, &stPos, &stVectorK);
    stPos.xZ = stPos.xZ + gs_fSPZ;

    MTH3D_M_vMulScalarVectorC(&stVectorI, hFootPath->a2_xScale[0], &stVectorI);
    MTH3D_M_vMulScalarVectorC(&stVectorJ, hFootPath->a2_xScale[1], &stVectorJ);

    for (xI = 0; xI < 4; xI++)
    {
        if (gs_a4a2_xChangeSign[xI][0])
            MTH3D_M_vNegVectorC(&stVectorI, &stVectorI);
        if (gs_a4a2_xChangeSign[xI][1])
            MTH3D_M_vNegVectorC(&stVectorJ, &stVectorJ);

        MTH3D_M_vAddVector(&stPoint, &stVectorI, &stVectorJ);
        MTH3D_M_vAddVector(&stPoint, &stPoint, &stPos);
        MTH3D_M_vAddVector(&stPicked, &stPoint, &gs_stPicking);
        if (!xHit)
            break;
        if (hFootPath->xConsiderMaterial)
        {
            hGameMaterial = NULL;
            eType = GEO_xGetElementType(hObject, xElement);
            if (eType == GEO_C_xElementIndexedTriangles)
                GEO_vGetGameMaterialOfIndexedTriangles(hObject, xElement, &hGameMaterial);
            if (hGameMaterial == NULL)
                break;
            hCollideMaterial = GMT_fn_hGetCollideMaterial(hGameMaterial);
            if (hCollideMaterial == GMT_C_InvalidCollideMaterial)
                break;
            if (!(GMT_fn_hGetCollideMaterialIdentifier(hCollideMaterial) & hFootPath->xConsiderMaterial))
                break;
        }
        a4_stPoint[xI].xZ += gs_fDeltaZ;
    }

    if (xI == 4)
    {

        for (xLevel = hFootPath->xNumberOfAlphaLevels - 2; xLevel >= 0; xLevel--)
        {
            if (hFootPath->a8_xNextFaces[xLevel] < hFootPath->a8_xNumberOfFaces[xLevel])
            {
                hSrcElement = (GEO_tdstElementIndexedTriangles *)hFootPath->a8_hGeomObj[xLevel]->d_stListOfElements[0];
                xSrcFace = hFootPath->a8_xNextFaces[xLevel];
                hDstElement = (GEO_tdstElementIndexedTriangles *)hFootPath->a8_hGeomObj[xLevel + 1]->d_stListOfElements[0];
                xDstFace = hFootPath->a8_xNextFaces[xLevel + 1];
                p_stDstPoint = &hFootPath->a8_hGeomObj[xLevel + 1]->d_stListOfPoints[hFootPath->a8_xNextFaces[xLevel + 1] * 2];

                memcpy(p_stDstPoint,
                       &hFootPath->a8_hGeomObj[xLevel]->d_stListOfPoints[hFootPath->a8_xNextFaces[xLevel] * 2],
                       4 * sizeof(MTH3D_tdstVector));
                for (xI = 0; xI < 4; xI++)
                    p_stDstPoint[xI].xZ -= 0.001f;
                memcpy(&hDstElement->d_stListOfFacesTripledIndexUV[xDstFace],
                       &hSrcElement->d_stListOfFacesTripledIndexUV[xSrcFace], 2 * sizeof(GEO_tdstTripledIndex));

                hFootPath->a8_xNextFaces[xLevel + 1] += 2;
                if (hFootPath->a8_xNextFaces[xLevel + 1] > hFootPath->a8_xNumberOfFaces[xLevel + 1])
                {
                    hDstElement->xNbFaces = hFootPath->a8_xNextFaces[xLevel + 1];
                    hFootPath->a8_xNumberOfFaces[xLevel + 1] = hFootPath->a8_xNextFaces[xLevel + 1];
                }
                if (hFootPath->a8_xNextFaces[xLevel + 1] == hFootPath->a8_xMaxNumberOfFaces[xLevel + 1])
                    hFootPath->a8_xNextFaces[xLevel + 1] = 0;
            }
        }

        hDstElement = (GEO_tdstElementIndexedTriangles *)hFootPath->a8_hGeomObj[0]->d_stListOfElements[0];
        xDstFace = hFootPath->a8_xNextFaces[0];
        memcpy(&hFootPath->a8_hGeomObj[0]->d_stListOfPoints[hFootPath->a8_xNextFaces[0] * 2], a4_stPoint, sizeof(a4_stPoint));
        memcpy(&hDstElement->d_stListOfFacesTripledIndexUV[xDstFace], gs_a2a6_xUV[_xType], sizeof(gs_a2a6_xUV[0]));
        hFootPath->a8_xNextFaces[0] += 2;
        if (hFootPath->a8_xNextFaces[0] > hFootPath->a8_xNumberOfFaces[0])
        {
            hDstElement->xNbFaces = hFootPath->a8_xNextFaces[0];
            hFootPath->a8_xNumberOfFaces[0] = hFootPath->a8_xNextFaces[0];
        }
        if (hFootPath->a8_xNextFaces[0] == hFootPath->a8_xMaxNumberOfFaces[0])
            hFootPath->a8_xNextFaces[0] = 0;
    }
}

/* 0x00455060 */
ACP_tdxBool __cdecl fn_bIsCharacterCrossingASurfaceOfWater(HIE_tdstSuperObject *_hCharacter, MTH3D_tdstVector *_p_stVector)
{
    return FALSE;
}
