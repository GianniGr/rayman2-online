/*
 ----------------------------------------------------------------------------------------
  GLM_glow.c : what glows lights its surroundings. The sprites whose picture is added to what is
  behind it (halos, sparks, flames) become lights of their picture's mean colour, the larger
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

#define C_xCell         5.0f        /* of the grid */
#define C_lMaxCorners   256
#define C_lNbKeys       1024        /* a power of two */
#define C_xMaxReach     10.0f       /* of endless power; the power of one unit wide and high, all white, reaches 7 */
#define C_xHalfPower    1.0f        /* (C_xMaxReach / 7)^2 - 1 */
#define C_xMinReach     0.5f        /* less lights nothing but itself */
#define C_xStrength     0.55f       /* at its place, of a small one; half is white */
#define C_xMoreStrength 0.4f        /* and of endless power so much more */
#define C_xWeakPower    0.03f       /* half as strong */
#define C_xMinColor     0.01f       /* a weaker part is not seen; up to twice this it fades in */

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
static long                 GLM_gs_bGlow = -1;      /* -1: not asked yet */

/* R2_GLOW=0 in the environment, for tests: none */
static long GLM_fn_bGlow(void)
{
    if ( GLM_gs_bGlow < 0 )
    {
        const char *szValue = SDL_getenv("R2_GLOW");

        GLM_gs_bGlow = szValue == NULL || szValue[0] != '0';
    }
    return GLM_gs_bGlow;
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
    if ( !GLM_fn_bGlow() )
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

/* the tiles along one axis that a sphere can be seen in, as those between the two lines through the camera that touch it */
static void GLM_fn_vFindTiles(long *_p_lFirst, long *_p_lLast, float _xAt, float _xZ, float _xRadius, float _xScale, float _xMiddle, float _xSize, long _lNbTiles)
{
    float xSquare = _xZ * _xZ - _xRadius * _xRadius, xRoot, xLow, xHigh;

    *_p_lFirst = 0;
    *_p_lLast = _lNbTiles - 1;
    if ( _xZ <= _xRadius * 1.01f )
    {
        return;         /* the camera is in it or beside it */
    }
    xRoot = _xRadius * sqrtf(_xAt * _xAt + xSquare);
    xLow = ((_xAt * _xZ - xRoot) / xSquare * _xScale + _xMiddle) / _xSize * (float)_lNbTiles;
    xHigh = ((_xAt * _xZ + xRoot) / xSquare * _xScale + _xMiddle) / _xSize * (float)_lNbTiles;
    *_p_lFirst = (long)SDL_clamp(floorf(SDL_min(xLow, xHigh)), 0.0f, (float)_lNbTiles);
    *_p_lLast = (long)SDL_clamp(floorf(SDL_max(xLow, xHigh)), -1.0f, (float)(_lNbTiles - 1));
}

/* the glows and, for each tile of the picture, which of them it may show: a pixel reads no other */
void GLM_fn_vWriteGlows(GLM_tdstGlows *_p_stOut, const float *_a4_xProjection, const float *_a4_xScreen)
{
    static GLM_tdstGlows s_stGlows;
    long i, lX, lY;

    if ( GLM_gs_lNbGlows == 0 )
    {
        return;         /* no draw asks for them */
    }
    memset(&s_stGlows, 0, sizeof(s_stGlows));
    for ( i = 0 ; i < GLM_gs_lNbGlows ; i++ )
    {
        const GLM_tdstGlow *p_stGlow = &GLM_gs_a_stGlow[i];
        long lLeft, lRight, lTop, lBottom;

        memcpy(s_stGlows.a_stLight[i].a3_xPosition, p_stGlow->a3_xPosition, sizeof(p_stGlow->a3_xPosition));
        memcpy(s_stGlows.a_stLight[i].a3_xColor, p_stGlow->a3_xColor, sizeof(p_stGlow->a3_xColor));
        s_stGlows.a_stLight[i].xSpan = 1.0f / (p_stGlow->xReach * p_stGlow->xReach);
        GLM_fn_vFindTiles(&lLeft, &lRight, p_stGlow->a3_xPosition[0], p_stGlow->a3_xPosition[2], p_stGlow->xReach, _a4_xProjection[0], _a4_xProjection[2],
                          _a4_xScreen[0], GLM_C_lGlowTilesX);
        GLM_fn_vFindTiles(&lTop, &lBottom, p_stGlow->a3_xPosition[1], p_stGlow->a3_xPosition[2], p_stGlow->xReach, _a4_xProjection[1], _a4_xProjection[3],
                          _a4_xScreen[1], GLM_C_lGlowTilesY);
        for ( lY = lTop ; lY <= lBottom ; lY++ )
        {
            for ( lX = lLeft ; lX <= lRight ; lX++ )
            {
                s_stGlows.a_ulTile[lY * GLM_C_lGlowTilesX + lX] |= 1u << i;
            }
        }
    }
    memcpy(_p_stOut, &s_stGlows, sizeof(s_stGlows));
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
