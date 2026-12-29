/*
 ----------------------------------------------------------------------------------------
  GLM_glow.c : what glows lights its surroundings. The sprites whose picture is added to what is
  behind it (halos, sparks, flames), and the triangles of beams and flames, become lights of their picture's mean colour, the larger
  and brighter the farther they reach. The original has no such lights.
  Sparks come in hundreds, so their power is gathered on a grid fixed in the world: each
  gives it to the four corners around it, by shares that change evenly as it moves, and a corner lights
  from the middle of what it was given. Nothing jumps when sparks meet, part or cross
  the grid, and no frame has to know the last one.
 ----------------------------------------------------------------------------------------
 */
#include "GLM_priv.h"
#include "SCT/SctScene.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>

#include "GliModern/GLM_GlowShader.h"

#define C_xCell         5.0f        /* of the grid */
#define C_lMaxCorners   256
#define C_lNbKeys       1024        /* a power of two */
#define C_xMaxPiece     C_xCell     /* a triangle's longest side; a longer one is halved */
#define C_lMaxHalvings  12
#define C_xMaxDistance  170.0f      /* from the camera; the shaders' grid ends at 150 */
#define C_xMaxReach     10.0f       /* of endless power; the power of one unit wide and high, all white, reaches 7 */
#define C_xHalfPower    1.0f        /* (C_xMaxReach / 7)^2 - 1 */
#define C_xMinReach     0.5f        /* less lights nothing but itself */
#define C_xStrength     0.55f       /* at its place, of a small one; half is white */
#define C_xMoreStrength 0.4f        /* and of endless power so much more */
#define C_xWeakPower    0.03f       /* half as strong */
#define C_xMinColor     0.01f       /* a weaker part is not seen; up to twice this it fades in */

/* shaders/GLM_Scene.glsl: 6 x 4 slices of 48 x 27 points */
#define C_ulGlowWidth       288u
#define C_ulGlowHeight      108u
#define C_eGlowFormat       VK_FORMAT_B10G11R11_UFLOAT_PACK32
#define C_eGlowWayFormat    VK_FORMAT_R8G8B8A8_UNORM

typedef struct GLM_tdstCornerOfGrid_
{
    long  a3_lAt[3];
    float xPower;
    float a3_xColor[3];         /* times the power */
    float a3_xPosition[3];      /* times the power, then in cells */
} GLM_tdstCornerOfGrid;

static GLM_tdstCornerOfGrid GLM_gs_a_stCorner[C_lMaxCorners];
static short                GLM_gs_a_wKey[C_lNbKeys];       /* a corner + 1, 0: none */
static long                 GLM_gs_lNbCorners;
static GLM_tdstGlow         GLM_gs_a_stGlow[C_lMaxCorners];
static float                GLM_gs_a_xWeight[C_lMaxCorners];
static long                 GLM_gs_lNbGlows = 0;
static long                 GLM_gs_lGlow = -1;      /* -1: not asked yet */
static VkPipeline           GLM_gs_hGlowPipeline = VK_NULL_HANDLE;
static VkSampler            GLM_gs_hGlowSampler = VK_NULL_HANDLE;

/* R2_GLOW in the environment, for tests: 0: none, 2: the sprites only */
static long GLM_fn_lGlow(void)
{
    if ( GLM_gs_lGlow < 0 )
    {
        const char *szValue = SDL_getenv("R2_GLOW");

        GLM_gs_lGlow = szValue == NULL || szValue[0] < '0' || szValue[0] > '2' ? 1 : szValue[0] - '0';
    }
    return GLM_gs_lGlow;
}

static GLM_tdstCornerOfGrid *GLM_fn_p_stCornerAt(const long *_a3_lAt)
{
    uint32_t ulKey = ((uint32_t)_a3_lAt[0] * 73856093u ^ (uint32_t)_a3_lAt[1] * 19349663u ^ (uint32_t)_a3_lAt[2] * 83492791u) % C_lNbKeys;
    GLM_tdstCornerOfGrid *p_stCorner;

    for ( ; GLM_gs_a_wKey[ulKey] != 0 ; ulKey = (ulKey + 1) % C_lNbKeys )
    {
        p_stCorner = &GLM_gs_a_stCorner[GLM_gs_a_wKey[ulKey] - 1];
        if ( memcmp(p_stCorner->a3_lAt, _a3_lAt, sizeof(p_stCorner->a3_lAt)) == 0 )
        {
            return p_stCorner;
        }
    }
    if ( GLM_gs_lNbCorners == C_lMaxCorners )
    {
        return NULL;
    }
    p_stCorner = &GLM_gs_a_stCorner[GLM_gs_lNbCorners++];
    GLM_gs_a_wKey[ulKey] = (short)GLM_gs_lNbCorners;
    memset(p_stCorner, 0, sizeof(*p_stCorner));
    memcpy(p_stCorner->a3_lAt, _a3_lAt, sizeof(p_stCorner->a3_lAt));
    return p_stCorner;
}

/* a sprite's power to the corners of the tetrahedron it is in, one of the six of its cell */
static void GLM_fn_vGather(const float *_a3_xCenter, const float *_a3_xPower)
{
    float a3_xIn[3], xPower = SDL_max(_a3_xPower[0], SDL_max(_a3_xPower[1], _a3_xPower[2])), xLast = 1.0f;
    long a3_lAt[3], a3_lOrder[3] = { 0, 1, 2 }, i, k;

    for ( k = 0 ; k < 3 ; k++ )
    {
        float xAt = floorf(_a3_xCenter[k] / C_xCell);

        a3_lAt[k] = (long)xAt;
        a3_xIn[k] = _a3_xCenter[k] / C_xCell - xAt;
    }
    /* along the axes from the farthest in to the least */
    for ( i = 0 ; i < 3 ; i++ )
    {
        k = i == 1 ? 1 : 0;
        if ( a3_xIn[a3_lOrder[k]] < a3_xIn[a3_lOrder[k + 1]] )
        {
            long lSwap = a3_lOrder[k];

            a3_lOrder[k] = a3_lOrder[k + 1];
            a3_lOrder[k + 1] = lSwap;
        }
    }
    for ( i = 0 ; i < 4 ; i++ )
    {
        float xNext = i < 3 ? a3_xIn[a3_lOrder[i]] : 0.0f, xShare = xLast - xNext;
        GLM_tdstCornerOfGrid *p_stCorner = xShare > 0.0f ? GLM_fn_p_stCornerAt(a3_lAt) : NULL;

        if ( p_stCorner != NULL )
        {
            p_stCorner->xPower += xShare * xPower;
            for ( k = 0 ; k < 3 ; k++ )
            {
                p_stCorner->a3_xColor[k] += xShare * _a3_xPower[k];
                p_stCorner->a3_xPosition[k] += xShare * xPower * _a3_xCenter[k];
            }
        }
        if ( i < 3 )
        {
            a3_lAt[a3_lOrder[i]]++;
            xLast = xNext;
        }
    }
}

/* a triangle's power, for each unit of its area; a long one in pieces, so a beam lights along all its length */
static void GLM_fn_vGatherTriangle(const float *_a3_xA, const float *_a3_xB, const float *_a3_xC, float _xArea, const float *_a3_xPower, long _lHalvings)
{
    const float *a3_p_xCorner[3];
    float a3_xSide2[3] = { 0.0f, 0.0f, 0.0f }, a3_xMiddle[3], a3_xPower[3];
    long lLongest, k;

    a3_p_xCorner[0] = _a3_xA;
    a3_p_xCorner[1] = _a3_xB;
    a3_p_xCorner[2] = _a3_xC;
    for ( k = 0 ; k < 3 ; k++ )
    {
        a3_xSide2[0] += (_a3_xB[k] - _a3_xA[k]) * (_a3_xB[k] - _a3_xA[k]);
        a3_xSide2[1] += (_a3_xC[k] - _a3_xB[k]) * (_a3_xC[k] - _a3_xB[k]);
        a3_xSide2[2] += (_a3_xA[k] - _a3_xC[k]) * (_a3_xA[k] - _a3_xC[k]);
    }
    lLongest = a3_xSide2[0] >= a3_xSide2[1] ? (a3_xSide2[0] >= a3_xSide2[2] ? 0 : 2) : (a3_xSide2[1] >= a3_xSide2[2] ? 1 : 2);
    if ( a3_xSide2[lLongest] > C_xMaxPiece * C_xMaxPiece && _lHalvings > 0 )
    {
        const float *p_xFrom = a3_p_xCorner[lLongest], *p_xTo = a3_p_xCorner[(lLongest + 1) % 3], *p_xThird = a3_p_xCorner[(lLongest + 2) % 3];

        for ( k = 0 ; k < 3 ; k++ )
        {
            a3_xMiddle[k] = 0.5f * (p_xFrom[k] + p_xTo[k]);
        }
        GLM_fn_vGatherTriangle(p_xFrom, a3_xMiddle, p_xThird, 0.5f * _xArea, _a3_xPower, _lHalvings - 1);
        GLM_fn_vGatherTriangle(a3_xMiddle, p_xTo, p_xThird, 0.5f * _xArea, _a3_xPower, _lHalvings - 1);
        return;
    }
    for ( k = 0 ; k < 3 ; k++ )
    {
        a3_xMiddle[k] = (_a3_xA[k] + _a3_xB[k] + _a3_xC[k]) / 3.0f;
        a3_xPower[k] = _xArea * _a3_xPower[k];
    }
    if ( SDL_max(a3_xPower[0], SDL_max(a3_xPower[1], a3_xPower[2])) > 1e-5f )
    {
        GLM_fn_vGather(a3_xMiddle, a3_xPower);
    }
}

/* the beams and flames made of triangles */
static void GLM_fn_vGatherElements(const SCT_tdstScene *_p_stScene, const float *_a16_xC)
{
    long lObject, lElement, lFace, i, k;

    for ( lObject = 0 ; lObject < _p_stScene->lNbObjects ; lObject++ )
    {
        const SCT_tdstSceneObject *p_stObject = &_p_stScene->d_stObject[lObject];
        const GEO_tdstGeometricObject *p_stGeo = p_stObject->p_stGeo;
        const float *a16_xM = p_stObject->stMatrix.a16_xValue;

        for ( lElement = 0 ; lElement < p_stObject->lNbElements ; lElement++ )
        {
            const SCT_tdstSceneElement *p_stElement = &_p_stScene->d_stElement[p_stObject->lFirstElement + lElement];
            const GLI_tdstSceneMaterial *p_stMaterial = &p_stElement->stMaterial;
            const GEO_tdstElementIndexedTriangles *p_stTriangles;
            const GLI_tdstVKTexture *p_stVK;
            float a3_xPower[3];

            if ( !(p_stMaterial->ulFlags & GLI_C_ulSceneBlended) || p_stMaterial->p_stTexture == NULL || (p_stObject->ulFlags & SCT_C_ulSceneMirror)
                 || p_stGeo->d_xListOfElementsTypes[p_stElement->wIndex] != GEO_C_xElementIndexedTriangles )
            {
                continue;
            }
            p_stVK = (const GLI_tdstVKTexture *)p_stMaterial->p_stTexture->p_stSpecParam;
            if ( p_stVK == NULL || p_stVK->lSurface != C_lVKSurfaceGlows )
            {
                continue;
            }
            for ( k = 0 ; k < 3 ; k++ )
            {
                a3_xPower[k] = p_stVK->a3_xMean[k] * ((p_stMaterial->ulFlags & GLI_C_ulSceneSolid) ? 1.0f : p_stMaterial->xOpacity);
            }
            p_stTriangles = (const GEO_tdstElementIndexedTriangles *)p_stGeo->d_stListOfElements[p_stElement->wIndex];
            for ( lFace = 0 ; lFace < p_stTriangles->xNbFaces ; lFace++ )
            {
                float a3_a3_xCorner[3][3], a3_xU[3], a3_xV[3], xX, xY, xZ, xDepth = -C_xMaxDistance, xNearest = C_xMaxDistance;

                for ( i = 0 ; i < 3 ; i++ )
                {
                    const MTH3D_tdstVector *p_stPoint = &p_stGeo->d_stListOfPoints[p_stTriangles->d_stListOfFacesTripled[lFace].a3_xIndex[i]];
                    float xAway;

                    for ( k = 0 ; k < 3 ; k++ )
                    {
                        a3_a3_xCorner[i][k] = a16_xM[k] * p_stPoint->xX + a16_xM[4 + k] * p_stPoint->xY + a16_xM[8 + k] * p_stPoint->xZ + a16_xM[12 + k];
                    }
                    xAway = _a16_xC[2] * a3_a3_xCorner[i][0] + _a16_xC[6] * a3_a3_xCorner[i][1] + _a16_xC[10] * a3_a3_xCorner[i][2] + _a16_xC[14];
                    xDepth = SDL_max(xDepth, xAway);
                    xNearest = SDL_min(xNearest, xAway);
                }
                if ( !(xDepth > -2.0f * C_xMaxReach) || !(xNearest < C_xMaxDistance) )
                {
                    continue;       /* it lights nothing in sight */
                }
                for ( k = 0 ; k < 3 ; k++ )
                {
                    a3_xU[k] = a3_a3_xCorner[1][k] - a3_a3_xCorner[0][k];
                    a3_xV[k] = a3_a3_xCorner[2][k] - a3_a3_xCorner[0][k];
                }
                xX = a3_xU[1] * a3_xV[2] - a3_xU[2] * a3_xV[1];
                xY = a3_xU[2] * a3_xV[0] - a3_xU[0] * a3_xV[2];
                xZ = a3_xU[0] * a3_xV[1] - a3_xU[1] * a3_xV[0];
                GLM_fn_vGatherTriangle(a3_a3_xCorner[0], a3_a3_xCorner[1], a3_a3_xCorner[2], 0.5f * sqrtf(xX * xX + xY * xY + xZ * xZ), a3_xPower, C_lMaxHalvings);
            }
        }
    }
}

/* all the power around a corner's middle: whole up to one cell away, nothing from two on. A lone sprite's corners all
   find its whole power */
static float GLM_fn_xPowerAround(const float *_a3_xPosition)
{
    float xSum = 0.0f;
    long i, k;

    for ( i = 0 ; i < GLM_gs_lNbCorners ; i++ )
    {
        float xPart = GLM_gs_a_stCorner[i].xPower;

        for ( k = 0 ; k < 3 && xPart > 0.0f ; k++ )
        {
            xPart *= SDL_clamp(2.0f - fabsf((float)GLM_gs_a_stCorner[i].a3_lAt[k] - _a3_xPosition[k]), 0.0f, 1.0f);
        }
        xSum += xPart;
    }
    return xSum;
}

/* the strongest GLM_C_lMaxGlows; the weakest of them fade as they come near the first left out */
static void GLM_fn_vKeepStrongest(void)
{
    long i, k;

    for ( i = 0 ; i <= GLM_C_lMaxGlows ; i++ )
    {
        long lBest = i;

        for ( k = i + 1 ; k < GLM_gs_lNbGlows ; k++ )
        {
            if ( GLM_gs_a_xWeight[k] > GLM_gs_a_xWeight[lBest] )
            {
                lBest = k;
            }
        }
        if ( lBest != i )
        {
            GLM_tdstGlow stSwap = GLM_gs_a_stGlow[i];
            float xSwap = GLM_gs_a_xWeight[i];

            GLM_gs_a_stGlow[i] = GLM_gs_a_stGlow[lBest];
            GLM_gs_a_xWeight[i] = GLM_gs_a_xWeight[lBest];
            GLM_gs_a_stGlow[lBest] = stSwap;
            GLM_gs_a_xWeight[lBest] = xSwap;
        }
    }
    for ( i = 0 ; i < GLM_C_lMaxGlows ; i++ )
    {
        float xFade = SDL_min(2.0f * (1.0f - GLM_gs_a_xWeight[GLM_C_lMaxGlows] / GLM_gs_a_xWeight[i]), 1.0f);

        for ( k = 0 ; k < 3 ; k++ )
        {
            GLM_gs_a_stGlow[i].a3_xColor[k] *= xFade;
        }
    }
    GLM_gs_lNbGlows = GLM_C_lMaxGlows;
}

/* the frame's glows, in camera space */
void GLM_fn_vFindGlows(const SCT_tdstScene *_p_stScene, const GLI_tdstHwMatrix *_p_stCamera)
{
    const float *a16_xC = _p_stCamera->a16_xValue;
    long lSprite, i, k, m;

    GLM_gs_lNbGlows = 0;
    if ( GLM_fn_lGlow() == 0 )
    {
        return;
    }
    GLM_gs_lNbCorners = 0;
    memset(GLM_gs_a_wKey, 0, sizeof(GLM_gs_a_wKey));
    for ( lSprite = 0 ; lSprite < _p_stScene->lNbSprites ; lSprite++ )
    {
        const SCT_tdstSceneSprite *p_stSprite = &_p_stScene->d_stSprite[lSprite];
        const GLI_tdstSceneMaterial *p_stMaterial = &p_stSprite->stMaterial;
        const GLI_tdstVKTexture *p_stVK = p_stMaterial->p_stTexture != NULL ? (const GLI_tdstVKTexture *)p_stMaterial->p_stTexture->p_stSpecParam : NULL;
        const MTH3D_tdstVector *p_stX = &p_stSprite->stAxisX, *p_stY = &p_stSprite->stAxisY;
        float a3_xPower[3], a3_xCenter[3], xArea;

        if ( (p_stSprite->ulFlags & SCT_C_ulSceneScreen) || !(p_stMaterial->ulFlags & GLI_C_ulSceneAdditive) || p_stVK == NULL
             || (p_stSprite->lObject >= 0 && (_p_stScene->d_stObject[p_stSprite->lObject].ulFlags & SCT_C_ulSceneMirror)) )
        {
            continue;
        }
        xArea = 4.0f * sqrtf((p_stX->xX * p_stX->xX + p_stX->xY * p_stX->xY + p_stX->xZ * p_stX->xZ)
                             * (p_stY->xX * p_stY->xX + p_stY->xY * p_stY->xY + p_stY->xZ * p_stY->xZ));
        for ( k = 0 ; k < 3 ; k++ )
        {
            a3_xPower[k] = xArea * p_stVK->a3_xMean[k] * ((p_stMaterial->ulFlags & GLI_C_ulSceneSolid) ? 1.0f : p_stMaterial->xOpacity);
        }
        a3_xCenter[0] = p_stSprite->stCenter.xX;
        a3_xCenter[1] = p_stSprite->stCenter.xY;
        a3_xCenter[2] = p_stSprite->stCenter.xZ;
        if ( SDL_max(a3_xPower[0], SDL_max(a3_xPower[1], a3_xPower[2])) > 1e-5f && fabsf(a3_xCenter[0]) + fabsf(a3_xCenter[1]) + fabsf(a3_xCenter[2]) < 1e6f )
        {
            GLM_fn_vGather(a3_xCenter, a3_xPower);
        }
    }
    if ( GLM_fn_lGlow() != 2 )
    {
        GLM_fn_vGatherElements(_p_stScene, a16_xC);
    }
    for ( i = 0 ; i < GLM_gs_lNbCorners ; i++ )
    {
        for ( k = 0 ; k < 3 ; k++ )
        {
            GLM_gs_a_stCorner[i].a3_xPosition[k] /= GLM_gs_a_stCorner[i].xPower * C_xCell;
        }
    }
    for ( i = 0 ; i < GLM_gs_lNbCorners ; i++ )
    {
        const GLM_tdstCornerOfGrid *p_stCorner = &GLM_gs_a_stCorner[i];
        float xPower = GLM_fn_xPowerAround(p_stCorner->a3_xPosition), xReach = C_xMaxReach * sqrtf(xPower / (xPower + C_xHalfPower)), xScale, xLargest;
        GLM_tdstGlow stGlow;

        if ( !(xReach > C_xMinReach) )
        {
            continue;
        }
        /* its part of what all together light */
        xScale = (C_xStrength + C_xMoreStrength * xPower / (xPower + C_xHalfPower)) / (xPower + C_xWeakPower) * SDL_min((xReach - C_xMinReach) / C_xMinReach, 1.0f);
        for ( k = 0 ; k < 3 ; k++ )
        {
            stGlow.a3_xColor[k] = p_stCorner->a3_xColor[k] * xScale;
            stGlow.a3_xPosition[k] = (a16_xC[k] * p_stCorner->a3_xPosition[0] + a16_xC[4 + k] * p_stCorner->a3_xPosition[1]
                                      + a16_xC[8 + k] * p_stCorner->a3_xPosition[2]) * C_xCell + a16_xC[12 + k];
        }
        xLargest = SDL_max(stGlow.a3_xColor[0], SDL_max(stGlow.a3_xColor[1], stGlow.a3_xColor[2]));
        if ( xLargest <= C_xMinColor )
        {
            continue;
        }
        xLargest = SDL_min(xLargest / C_xMinColor - 1.0f, 1.0f);
        for ( k = 0 ; k < 3 ; k++ )
        {
            stGlow.a3_xColor[k] *= xLargest;
        }
        stGlow.xReach = xReach;
        if ( stGlow.a3_xPosition[2] < -xReach )
        {
            continue;       /* all of it behind the camera */
        }
        /* the corners of a lone sprite are one light */
        for ( m = 0 ; m < GLM_gs_lNbGlows ; m++ )
        {
            const float *a3_xAt = GLM_gs_a_stGlow[m].a3_xPosition;

            if ( fabsf(a3_xAt[0] - stGlow.a3_xPosition[0]) + fabsf(a3_xAt[1] - stGlow.a3_xPosition[1]) + fabsf(a3_xAt[2] - stGlow.a3_xPosition[2]) < 0.01f )
            {
                break;
            }
        }
        if ( m == GLM_gs_lNbGlows )
        {
            GLM_gs_a_stGlow[GLM_gs_lNbGlows++] = stGlow;
            GLM_gs_a_xWeight[m] = 0.0f;
        }
        else
        {
            for ( k = 0 ; k < 3 ; k++ )
            {
                GLM_gs_a_stGlow[m].a3_xColor[k] += stGlow.a3_xColor[k];
            }
        }
        /* about how much of the picture it fills */
        GLM_gs_a_xWeight[m] += p_stCorner->xPower * xScale * xReach * xReach
                               / (xReach * xReach + stGlow.a3_xPosition[0] * stGlow.a3_xPosition[0] + stGlow.a3_xPosition[1] * stGlow.a3_xPosition[1]
                                  + stGlow.a3_xPosition[2] * stGlow.a3_xPosition[2]);
    }
    if ( GLM_gs_lNbGlows > GLM_C_lMaxGlows )
    {
        GLM_fn_vKeepStrongest();
    }
}

/* for GLM_Glow.frag */
void GLM_fn_vWriteGlows(GLM_tdstGlows *_p_stOut)
{
    GLM_tdstGlows stGlows;
    long i;

    memset(&stGlows, 0, sizeof(stGlows));
    for ( i = 0 ; i < GLM_gs_lNbGlows ; i++ )
    {
        const GLM_tdstGlow *p_stGlow = &GLM_gs_a_stGlow[i];

        memcpy(stGlows.a_stLight[i].a3_xPosition, p_stGlow->a3_xPosition, sizeof(p_stGlow->a3_xPosition));
        memcpy(stGlows.a_stLight[i].a3_xColor, p_stGlow->a3_xColor, sizeof(p_stGlow->a3_xColor));
        stGlows.a_stLight[i].xReach = p_stGlow->xReach;
        stGlows.a_stLight[i].xSpan = 1.0f / (p_stGlow->xReach * p_stGlow->xReach);
    }
    memcpy(_p_stOut, &stGlows, sizeof(stGlows));
}

/* whether one reaches the sphere, in camera space (radius 0: not known) */
long GLM_fn_bGlowsOn(const float *_a4_xSphere)
{
    long i, k;

    for ( i = 0 ; i < GLM_gs_lNbGlows ; i++ )
    {
        float xReach = GLM_gs_a_stGlow[i].xReach + _a4_xSphere[3], xDistance = 0.0f;

        for ( k = 0 ; k < 3 ; k++ )
        {
            float xPart = GLM_gs_a_stGlow[i].a3_xPosition[k] - _a4_xSphere[k];

            xDistance += xPart * xPart;
        }
        if ( !(_a4_xSphere[3] > 0.0f) || xDistance <= xReach * xReach )
        {
            return 1;
        }
    }
    return 0;
}

/*----------------------------------------------------------------------------------------*/
/* Their pass                                                                              */
/*----------------------------------------------------------------------------------------*/
static long GLM_fn_bMakeGlowPipeline(VkPipelineLayout _hLayout)
{
    static const VkDynamicState a2_eDynamic[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    static const VkFormat a2_eFormat[2] = { C_eGlowFormat, C_eGlowWayFormat };
    VkShaderModuleCreateInfo stModule;
    VkPipelineShaderStageCreateInfo a2_stStage[2];
    VkPipelineVertexInputStateCreateInfo stVertexInput;
    VkPipelineInputAssemblyStateCreateInfo stAssembly;
    VkPipelineViewportStateCreateInfo stViewport;
    VkPipelineRasterizationStateCreateInfo stRaster;
    VkPipelineMultisampleStateCreateInfo stMultisample;
    VkPipelineColorBlendAttachmentState a2_stBlend[2];
    VkPipelineColorBlendStateCreateInfo stBlend;
    VkPipelineDynamicStateCreateInfo stDynamic;
    VkPipelineRenderingCreateInfo stRendering;
    VkGraphicsPipelineCreateInfo stInfo;
    long bMade;

    memset(a2_stStage, 0, sizeof(a2_stStage));
    memset(&stModule, 0, sizeof(stModule));
    stModule.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    stModule.codeSize = sizeof(GLM_gs_a_ulGlowVertex);
    stModule.pCode = GLM_gs_a_ulGlowVertex;
    bMade = M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stModule, NULL, &a2_stStage[0].module) == VK_SUCCESS;
    stModule.codeSize = sizeof(GLM_gs_a_ulGlowFragment);
    stModule.pCode = GLM_gs_a_ulGlowFragment;
    bMade = M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stModule, NULL, &a2_stStage[1].module) == VK_SUCCESS && bMade;
    a2_stStage[0].sType = a2_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a2_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a2_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a2_stStage[0].pName = a2_stStage[1].pName = "main";
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    memset(&stAssembly, 0, sizeof(stAssembly));
    stAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    stAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    stViewport.viewportCount = stViewport.scissorCount = 1;
    memset(&stRaster, 0, sizeof(stRaster));
    stRaster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    stRaster.polygonMode = VK_POLYGON_MODE_FILL;
    stRaster.cullMode = VK_CULL_MODE_NONE;
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    memset(a2_stBlend, 0, sizeof(a2_stBlend));
    a2_stBlend[0].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    a2_stBlend[1] = a2_stBlend[0];
    memset(&stBlend, 0, sizeof(stBlend));
    stBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    stBlend.attachmentCount = 2;
    stBlend.pAttachments = a2_stBlend;
    memset(&stDynamic, 0, sizeof(stDynamic));
    stDynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    stDynamic.dynamicStateCount = 2;
    stDynamic.pDynamicStates = a2_eDynamic;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.colorAttachmentCount = 2;
    stRendering.pColorAttachmentFormats = a2_eFormat;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    stInfo.pNext = &stRendering;
    stInfo.stageCount = 2;
    stInfo.pStages = a2_stStage;
    stInfo.pVertexInputState = &stVertexInput;
    stInfo.pInputAssemblyState = &stAssembly;
    stInfo.pViewportState = &stViewport;
    stInfo.pRasterizationState = &stRaster;
    stInfo.pMultisampleState = &stMultisample;
    stInfo.pColorBlendState = &stBlend;
    stInfo.pDynamicState = &stDynamic;
    stInfo.layout = _hLayout;
    bMade = bMade && M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &GLM_gs_hGlowPipeline) == VK_SUCCESS;
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[0].module, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[1].module, NULL);
    return bMade;
}

/* the grid's two images, their sampler and the pass's pipeline */
long GLM_fn_bMakeGlows(VkPipelineLayout _hLayout)
{
    static const VkExtent2D stExtent = { C_ulGlowWidth, C_ulGlowHeight };
    VkSamplerCreateInfo stSampler;

    if ( GLM_gs_hGlowPipeline != VK_NULL_HANDLE )
    {
        return 1;
    }
    memset(&stSampler, 0, sizeof(stSampler));
    stSampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    stSampler.magFilter = stSampler.minFilter = VK_FILTER_LINEAR;
    stSampler.addressModeU = stSampler.addressModeV = stSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    return GLM_fn_bMakeImage(GLM_C_lImageGlow, C_eGlowFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, stExtent, VK_SAMPLE_COUNT_1_BIT)
           && GLM_fn_bMakeImage(GLM_C_lImageGlowWay, C_eGlowWayFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, stExtent, VK_SAMPLE_COUNT_1_BIT)
           && M_VK(CreateSampler)(GLI_g_hVKDevice, &stSampler, NULL, &GLM_gs_hGlowSampler) == VK_SUCCESS && GLM_fn_bMakeGlowPipeline(_hLayout);
}

VkSampler GLM_fn_hGetGlowSampler(void)
{
    return GLM_gs_hGlowSampler;
}

long GLM_fn_bIsGlowWanted(const GLI_tdstVKHandOver *_p_stFrame)
{
    (void)_p_stFrame;
    return GLM_gs_lNbGlows != 0;        /* else no draw reads them */
}

void GLM_fn_vRecordGlows(VkCommandBuffer _hCommands, VkPipelineLayout _hLayout, VkDescriptorSet _hSet)
{
    static const VkViewport stViewport = { 0.0f, 0.0f, (float)C_ulGlowWidth, (float)C_ulGlowHeight, 0.0f, 1.0f };
    VkRenderingAttachmentInfo a2_stColor[2];
    VkRenderingInfo stInfo;

    memset(a2_stColor, 0, sizeof(a2_stColor));
    a2_stColor[0].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    a2_stColor[0].imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    a2_stColor[0].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    a2_stColor[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a2_stColor[1] = a2_stColor[0];
    a2_stColor[0].imageView = GLM_fn_hGetView(GLM_C_lImageGlow);
    a2_stColor[1].imageView = GLM_fn_hGetView(GLM_C_lImageGlowWay);
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent.width = C_ulGlowWidth;
    stInfo.renderArea.extent.height = C_ulGlowHeight;
    stInfo.layerCount = 1;
    stInfo.colorAttachmentCount = 2;
    stInfo.pColorAttachments = a2_stColor;
    M_VK(CmdBeginRendering)(_hCommands, &stInfo);
    M_VK(CmdSetViewport)(_hCommands, 0, 1, &stViewport);
    M_VK(CmdSetScissor)(_hCommands, 0, 1, &stInfo.renderArea);
    M_VK(CmdBindPipeline)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_hGlowPipeline);
    M_VK(CmdBindDescriptorSets)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, _hLayout, 0, 1, &_hSet, 0, NULL);
    M_VK(CmdDraw)(_hCommands, 3, 1, 0, 0);
    M_VK(CmdEndRendering)(_hCommands);
}

/* the images go with the passes */
void GLM_fn_vCloseGlows(void)
{
    M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_hGlowPipeline, NULL);
    M_VK(DestroySampler)(GLI_g_hVKDevice, GLM_gs_hGlowSampler, NULL);
    GLM_gs_hGlowPipeline = VK_NULL_HANDLE;
    GLM_gs_hGlowSampler = VK_NULL_HANDLE;
}
