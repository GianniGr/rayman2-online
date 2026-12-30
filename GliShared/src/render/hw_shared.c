/*
 ----------------------------------------------------------------------------------------
  hw_shared.c : what the hardware branches of the renderer drivers share
  (GliDX6vf/GLI_HwShared.h): the vertices of a resident element and the free ranges of the
  buffers that hold the elements, and a draw's data as the element shaders read it.
  Device-independent: the OpenGL and Vulkan drivers use the same code.
 ----------------------------------------------------------------------------------------
 */
#include "GliDX6vf/GliDX6vf.h"
#include "GliDX6vf/GliDX6vf_State.h"
#include "GliDX6vf/GLI_HwShared.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- free ranges -------------------------------------------------------------------- */

long __cdecl GLI_fn_bHwInitRanges(GLI_tdstHwRanges *p_stRanges, uint64_t ulSize)
{
    p_stRanges->d_stFree = (GLI_tdstHwRange *)malloc(GLI_C_lHwMaxFreeRanges * sizeof(GLI_tdstHwRange));
    if ( p_stRanges->d_stFree == NULL )
    {
        p_stRanges->lNbFree = 0;
        return 0;
    }
    p_stRanges->lNbFree = 1;
    p_stRanges->d_stFree[0].ulOffset = 0;
    p_stRanges->d_stFree[0].ulSize = ulSize;
    return 1;
}

void __cdecl GLI_fn_vHwCloseRanges(GLI_tdstHwRanges *p_stRanges)
{
    free(p_stRanges->d_stFree);
    p_stRanges->d_stFree = NULL;
    p_stRanges->lNbFree = 0;
}

long __cdecl GLI_fn_bHwTakeRange(GLI_tdstHwRanges *p_stRanges, uint64_t ulSize, uint64_t *p_ulOffset)
{
    long lRange;

    for ( lRange = 0 ; lRange < p_stRanges->lNbFree ; lRange++ )
    {
        GLI_tdstHwRange *p_stRange = &p_stRanges->d_stFree[lRange];

        if ( p_stRange->ulSize >= ulSize )
        {
            *p_ulOffset = p_stRange->ulOffset;
            p_stRange->ulOffset += ulSize;
            p_stRange->ulSize -= ulSize;
            if ( p_stRange->ulSize == 0 )
            {
                memmove(p_stRange, p_stRange + 1, (size_t)(p_stRanges->lNbFree - lRange - 1) * sizeof(GLI_tdstHwRange));
                p_stRanges->lNbFree--;
            }
            return 1;
        }
    }
    return 0;
}

void __cdecl GLI_fn_vHwGiveRange(GLI_tdstHwRanges *p_stRanges, uint64_t ulOffset, uint64_t ulSize)
{
    GLI_tdstHwRange *d_stFree = p_stRanges->d_stFree;
    long lRange = 0;

    while ( lRange < p_stRanges->lNbFree && d_stFree[lRange].ulOffset < ulOffset )
    {
        lRange++;
    }
    if ( lRange > 0 && d_stFree[lRange - 1].ulOffset + d_stFree[lRange - 1].ulSize == ulOffset )
    {
        d_stFree[lRange - 1].ulSize += ulSize;
        if ( lRange < p_stRanges->lNbFree && ulOffset + ulSize == d_stFree[lRange].ulOffset )
        {
            d_stFree[lRange - 1].ulSize += d_stFree[lRange].ulSize;
            memmove(&d_stFree[lRange], &d_stFree[lRange + 1], (size_t)(p_stRanges->lNbFree - lRange - 1) * sizeof(GLI_tdstHwRange));
            p_stRanges->lNbFree--;
        }
        return;
    }
    if ( lRange < p_stRanges->lNbFree && ulOffset + ulSize == d_stFree[lRange].ulOffset )
    {
        d_stFree[lRange].ulOffset = ulOffset;
        d_stFree[lRange].ulSize += ulSize;
        return;
    }
    if ( p_stRanges->lNbFree == GLI_C_lHwMaxFreeRanges )
    {
        /* the list is full: the range stays unused until the chunk is freed */
        return;
    }
    memmove(&d_stFree[lRange + 1], &d_stFree[lRange], (size_t)(p_stRanges->lNbFree - lRange) * sizeof(GLI_tdstHwRange));
    d_stFree[lRange].ulOffset = ulOffset;
    d_stFree[lRange].ulSize = ulSize;
    p_stRanges->lNbFree++;
}

/* ---- vertices ---------------------------------------------------------------------- */

void __cdecl GLI_fn_vHwBuildVertices(const GLI_tdstHwElementDesc *p_stElement, float *d_xVertex)
{
    long lVertex, lTriangle, lCorner;
    float *d_xBitangent = (float *)calloc((size_t)p_stElement->lNbVertices * 3, sizeof(float));

    memset(d_xVertex, 0, (size_t)p_stElement->lNbVertices * GLI_C_ulHwVertexBytes);
    for ( lVertex = 0 ; lVertex < p_stElement->lNbVertices ; lVertex++ )
    {
        float *p_xVertex = &d_xVertex[lVertex * GLI_C_lHwVertexWords];
        uint32_t ulPoint = p_stElement->d_uwPoint != NULL ? p_stElement->d_uwPoint[lVertex] : 0;

        memcpy(&p_xVertex[12], &ulPoint, sizeof(ulPoint));
        p_xVertex[0] = p_stElement->d_xPosition[3 * lVertex + 0];
        p_xVertex[1] = p_stElement->d_xPosition[3 * lVertex + 1];
        p_xVertex[2] = p_stElement->d_xPosition[3 * lVertex + 2];
        if ( p_stElement->d_xNormal != NULL )
        {
            p_xVertex[3] = p_stElement->d_xNormal[3 * lVertex + 0];
            p_xVertex[4] = p_stElement->d_xNormal[3 * lVertex + 1];
            p_xVertex[5] = p_stElement->d_xNormal[3 * lVertex + 2];
        }
        p_xVertex[6] = p_stElement->d_xUV[2 * lVertex + 0];
        p_xVertex[7] = p_stElement->d_xUV[2 * lVertex + 1];
    }
    for ( lTriangle = 0 ; lTriangle < p_stElement->lNbTriangles ; lTriangle++ )
    {
        const unsigned short *p_uwIndex = &p_stElement->d_uwIndex[3 * lTriangle];
        const float *p_x0 = &d_xVertex[p_uwIndex[0] * GLI_C_lHwVertexWords];
        const float *p_x1 = &d_xVertex[p_uwIndex[1] * GLI_C_lHwVertexWords];
        const float *p_x2 = &d_xVertex[p_uwIndex[2] * GLI_C_lHwVertexWords];
        float a3_xE1[3], a3_xE2[3], a3_xT[3], a3_xB[3], a3_xN[3];
        float xDU1 = p_x1[6] - p_x0[6], xDV1 = p_x1[7] - p_x0[7];
        float xDU2 = p_x2[6] - p_x0[6], xDV2 = p_x2[7] - p_x0[7];
        float xDet = xDU1 * xDV2 - xDU2 * xDV1;
        long i;

        for ( i = 0 ; i < 3 ; i++ )
        {
            a3_xE1[i] = p_x1[i] - p_x0[i];
            a3_xE2[i] = p_x2[i] - p_x0[i];
        }
        a3_xN[0] = a3_xE1[1] * a3_xE2[2] - a3_xE1[2] * a3_xE2[1];
        a3_xN[1] = a3_xE1[2] * a3_xE2[0] - a3_xE1[0] * a3_xE2[2];
        a3_xN[2] = a3_xE1[0] * a3_xE2[1] - a3_xE1[1] * a3_xE2[0];
        for ( i = 0 ; i < 3 ; i++ )
        {
            a3_xT[i] = xDet != 0.0f ? (a3_xE1[i] * xDV2 - a3_xE2[i] * xDV1) / xDet : 0.0f;
            a3_xB[i] = xDet != 0.0f ? (a3_xE2[i] * xDU1 - a3_xE1[i] * xDU2) / xDet : 0.0f;
        }
        for ( lCorner = 0 ; lCorner < 3 ; lCorner++ )
        {
            float *p_xVertex = &d_xVertex[p_uwIndex[lCorner] * GLI_C_lHwVertexWords];

            for ( i = 0 ; i < 3 ; i++ )
            {
                if ( p_stElement->d_xNormal == NULL )
                {
                    p_xVertex[3 + i] += a3_xN[i];   /* area-weighted face normal */
                }
                p_xVertex[8 + i] += a3_xT[i];
                if ( d_xBitangent != NULL )
                {
                    d_xBitangent[3 * p_uwIndex[lCorner] + i] += a3_xB[i];
                }
            }
        }
    }
    for ( lVertex = 0 ; lVertex < p_stElement->lNbVertices ; lVertex++ )
    {
        float *p_xN = &d_xVertex[lVertex * GLI_C_lHwVertexWords + 3];
        float *p_xT = &d_xVertex[lVertex * GLI_C_lHwVertexWords + 8];
        float xLength, xDot;

        if ( p_stElement->d_xNormal == NULL )
        {
            xLength = (float)sqrt(p_xN[0] * p_xN[0] + p_xN[1] * p_xN[1] + p_xN[2] * p_xN[2]);
            if ( xLength > 0.0f )
            {
                p_xN[0] /= xLength;
                p_xN[1] /= xLength;
                p_xN[2] /= xLength;
            }
        }
        /* Gram-Schmidt against the normal; w: the UV space's handedness */
        xDot = p_xN[0] * p_xT[0] + p_xN[1] * p_xT[1] + p_xN[2] * p_xT[2];
        p_xT[0] -= p_xN[0] * xDot;
        p_xT[1] -= p_xN[1] * xDot;
        p_xT[2] -= p_xN[2] * xDot;
        xLength = (float)sqrt(p_xT[0] * p_xT[0] + p_xT[1] * p_xT[1] + p_xT[2] * p_xT[2]);
        if ( xLength > 0.0f )
        {
            p_xT[0] /= xLength;
            p_xT[1] /= xLength;
            p_xT[2] /= xLength;
        }
        p_xT[3] = 1.0f;
        if ( d_xBitangent != NULL )
        {
            const float *p_xB = &d_xBitangent[3 * lVertex];
            float a3_xC[3];

            a3_xC[0] = p_xN[1] * p_xT[2] - p_xN[2] * p_xT[1];
            a3_xC[1] = p_xN[2] * p_xT[0] - p_xN[0] * p_xT[2];
            a3_xC[2] = p_xN[0] * p_xT[1] - p_xN[1] * p_xT[0];
            if ( a3_xC[0] * p_xB[0] + a3_xC[1] * p_xB[1] + a3_xC[2] * p_xB[2] < 0.0f )
            {
                p_xT[3] = -1.0f;
            }
        }
    }
    free(d_xBitangent);
}

/* ---- a draw's data ------------------------------------------------------------------ */

/* the driver's own z-sorted list is being filled (GLI_DRV_vDoOpaqueTextureSelection) */
#define C_lHwListMode           0x8000l

long __cdecl GLI_fn_bHwDrawable(long lMaterial, const GLI_tdstHwDraw *p_stDraw)
{
    /* a material table entry (V1e), no colours of the CPU, the z-sorted list: the PC branch */
    return lMaterial == GLI_C_lHwMaterialOfStates && p_stDraw != NULL && p_stDraw->lNbPoints > 0
           && p_stDraw->p_vColor != NULL
           && (GLI_BIG_GLOBALS == NULL || (GLI_BIG_GLOBALS->lClippingModeMask & C_lHwListMode) == 0);
}

uint64_t __cdecl GLI_fn_ulHwDrawDataBytes(const GLI_tdstHwDraw *p_stDraw, long lNbLights)
{
    return sizeof(GLI_tdstHwDrawData) + (uint64_t)p_stDraw->lNbPoints * GLI_C_lHwPointWords * sizeof(uint32_t)
           + (uint64_t)lNbLights * sizeof(GLI_tdstHwLightData);
}

void __cdecl GLI_fn_vHwBuildDrawData(GLI_tdstHwDrawData *p_stData, const GLI_tdstHwCamera *p_stCamera,
                                     const GLI_tdstHwObject *p_stObject, const GLI_tdstHwObjectLight *d_stLight,
                                     long lNbLights, const GLI_tdstHwDraw *p_stDraw)
{
    uint32_t *p_ulPoint;
    long lPoint;

    memcpy(p_stData->a16_xObject, p_stObject->stMatrix.a16_xValue, sizeof(p_stData->a16_xObject));
    memcpy(p_stData->a16_xView, p_stCamera->stView.a16_xValue, sizeof(p_stData->a16_xView));
    memcpy(p_stData->a16_xProjection, p_stCamera->stProjection.a16_xValue, sizeof(p_stData->a16_xProjection));
    p_stData->a4_xParams[0] = p_stDraw->xDepthOffset;
    p_stData->a4_xParams[1] = p_stCamera->xNear;
    p_stData->a4_xParams[2] = p_stData->a4_xParams[3] = 0.0f;
    p_stData->a4_xUV[0] = p_stDraw->a2_xAddUV[0];
    p_stData->a4_xUV[1] = p_stDraw->a2_xAddUV[1];
    p_stData->a4_xUV[2] = p_stDraw->a2_xScaleUV[0];
    p_stData->a4_xUV[3] = p_stDraw->a2_xScaleUV[1];
    p_stData->a4_xColorsMul[0] = p_stDraw->stColorsMul.xR;
    p_stData->a4_xColorsMul[1] = p_stDraw->stColorsMul.xG;
    p_stData->a4_xColorsMul[2] = p_stDraw->stColorsMul.xB;
    p_stData->a4_xColorsMul[3] = p_stDraw->stColorsMul.xA;
    p_stData->a4_xColorsAdd[0] = p_stDraw->stColorsAdd.xR;
    p_stData->a4_xColorsAdd[1] = p_stDraw->stColorsAdd.xG;
    p_stData->a4_xColorsAdd[2] = p_stDraw->stColorsAdd.xB;
    p_stData->a4_xColorsAdd[3] = p_stDraw->stColorsAdd.xA;
    p_stData->a4_xFog[0] = GLI_g_FogOffset;
    p_stData->a4_xFog[1] = GLI_g_FogSlope;
    p_stData->a4_xFog[2] = GLI_g_FogEnd;
    memcpy(&p_stData->a4_xFog[3], &GLI_g_FogAlphaFar, sizeof(float));
    p_stData->a4_ulFlags[0] = p_stDraw->p_vFog != NULL;
    p_stData->a4_ulFlags[1] = p_stDraw->bAlphaPerPoint != 0;
    p_stData->a4_ulFlags[2] = p_stDraw->d_wStartColor != NULL;
    p_stData->a4_ulFlags[3] = (p_stDraw->ulFlags & GLI_C_ulHwDrawLightsOnCPU) != 0;
    p_stData->a4_ulLights[0] = (uint32_t)lNbLights;
    p_stData->a4_ulLights[1] = (uint32_t)(p_stDraw->lNbPoints * GLI_C_lHwPointWords);
    p_stData->a4_ulLights[2] = p_stData->a4_ulLights[3] = 0;
    for ( lPoint = 0 ; lPoint < lNbLights ; lPoint++ )
    {
        const GLI_tdstHwObjectLight *p_stLight = &d_stLight[lPoint];
        GLI_tdstHwLightData *p_stOut = GLI_M_p_stHwDrawLight(p_stData, lPoint);

        p_stOut->a4_xColor[0] = p_stLight->stColor.xR;
        p_stOut->a4_xColor[1] = p_stLight->stColor.xG;
        p_stOut->a4_xColor[2] = p_stLight->stColor.xB;
        p_stOut->a4_xColor[3] = p_stLight->stColor.xA;
        p_stOut->a4_xVector[0] = p_stLight->stVector.xX;
        p_stOut->a4_xVector[1] = p_stLight->stVector.xY;
        p_stOut->a4_xVector[2] = p_stLight->stVector.xZ;
        p_stOut->a4_xVector[3] = p_stLight->xNear2;
        p_stOut->a4_xCameraOrigin[0] = p_stLight->stCameraOrigin.xX;
        p_stOut->a4_xCameraOrigin[1] = p_stLight->stCameraOrigin.xY;
        p_stOut->a4_xCameraOrigin[2] = p_stLight->stCameraOrigin.xZ;
        p_stOut->a4_xCameraOrigin[3] = p_stLight->xFar2;
        p_stOut->a4_xFactors[0] = p_stLight->xSpan;
        p_stOut->a4_xFactors[1] = p_stLight->xMaxScale;
        p_stOut->a4_xFactors[2] = p_stOut->a4_xFactors[3] = 0.0f;
        p_stOut->a4_ulKind[0] = (uint32_t)p_stLight->lKind;
        p_stOut->a4_ulKind[1] = (uint32_t)p_stLight->lChannels;
        p_stOut->a4_ulKind[2] = p_stOut->a4_ulKind[3] = 0;
    }
    p_ulPoint = (uint32_t *)(p_stData + 1);
    for ( lPoint = 0 ; lPoint < p_stDraw->lNbPoints ; lPoint++ )
    {
        uint32_t *p_ulThis = &p_ulPoint[GLI_C_lHwPointWords * lPoint];

        memcpy(&p_ulThis[0], (const unsigned char *)p_stDraw->p_vColor + lPoint * p_stDraw->lColorStride, 4);
        if ( p_stDraw->p_vFog != NULL )
        {
            memcpy(&p_ulThis[1], (const unsigned char *)p_stDraw->p_vFog + lPoint * p_stDraw->lFogStride, 4);
        }
        else
        {
            p_ulThis[1] = 0xFFFFFFFFu;
        }
        if ( p_stDraw->d_wStartColor != NULL )
        {
            memcpy(&p_ulThis[2], &p_stDraw->d_wStartColor[4 * lPoint], 8);
        }
        else
        {
            p_ulThis[2] = p_ulThis[3] = 0;
        }
    }
}
