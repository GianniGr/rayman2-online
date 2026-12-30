/*
 ----------------------------------------------------------------------------------------
  GLM_bounce.c : the light the scenery throws back on actors. The original lights an actor by its
  lamps only, so a side turned away from them is black beside a wall that is bright.
  The faces of a sector's scenery are gathered once into lumps, those of one cell and one
  side: their place, their area with where it faces, and the light they throw back (the stored colour
  times the texture's mean). An actor gets the sum of the lumps around it as one light that changes
  evenly with the side; nothing hides a lump but its own back.
 ----------------------------------------------------------------------------------------
 */
#include "GLM_priv.h"
#include "SCT/SctScene.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>

#define C_xCell         6.0f        /* the lumps' */
#define C_xMaxPiece     C_xCell     /* a face's longest side; a longer one is halved */
#define C_lMaxHalvings  12
#define C_lMaxLumps     16384
#define C_lMaxSectors   256
#define C_lNbKeys       8192        /* a power of two, more than a sector has lumps */
#define C_lMaxPoints    2500        /* SCT_fn_bGetSceneStartColors */
#define C_xReach        40.0f       /* a lump farther away gives nothing */
#define C_xStrength     2.5f        /* 1: thrown back once, as measured; hardly seen */
#define C_xFadeStep     (1.0f / 32.0f)  /* a frame: a sector that comes into the scene */
#define C_xNoMean       0.35f       /* of a texture the driver does not have yet */
#define C_xPi           3.14159265f

typedef struct GLM_tdstLump_
{
    float a3_xPosition[3];
    float a3_xNormal[3];        /* times the area */
    float a3_xColor[3];
    float xArea;
} GLM_tdstLump;

typedef struct GLM_tdstLumpKey_
{
    long a4_lAt[4];             /* the cell and the side */
    long lLump;                 /* + 1, 0: none */
} GLM_tdstLumpKey;

typedef struct GLM_tdstLumpSector_
{
    const void *hSector;
    long        lFirst, lNb;
    float       a3_xMin[3], a3_xMax[3];
    float       xShare;         /* 0 to 1, fades in */
} GLM_tdstLumpSector;

static GLM_tdstLump       GLM_gs_a_stLump[C_lMaxLumps];
static GLM_tdstLumpKey    GLM_gs_a_stLumpKey[C_lNbKeys];
static GLM_tdstLumpSector GLM_gs_a_stLumpSector[C_lMaxSectors];
static long               GLM_gs_lNbLumps = 0;
static long               GLM_gs_lNbLumpSectors = 0;
static const void        *GLM_gs_hBounceOwner;         /* the actor of the last answer in this frame */
static float              GLM_gs_a12_xBounce[12];

/* R2_BOUNCE=0 in the environment, for tests: none */
static long GLM_fn_bBounce(void)
{
    static long s_bBounce = -1;

    if ( s_bBounce < 0 )
    {
        const char *szValue = SDL_getenv("R2_BOUNCE");

        s_bBounce = szValue == NULL || szValue[0] != '0';
    }
    return s_bBounce;
}

static GLM_tdstLump *GLM_fn_p_stLumpAt(const float *_a3_xPosition, const float *_a3_xNormal)
{
    long a4_lAt[4], lSide = 0, k;
    uint32_t ulKey;

    for ( k = 0 ; k < 3 ; k++ )
    {
        a4_lAt[k] = (long)floorf(_a3_xPosition[k] / C_xCell);
        lSide = fabsf(_a3_xNormal[k]) > fabsf(_a3_xNormal[lSide]) ? k : lSide;
    }
    a4_lAt[3] = 2 * lSide + (_a3_xNormal[lSide] < 0.0f);
    ulKey = ((uint32_t)a4_lAt[0] * 73856093u ^ (uint32_t)a4_lAt[1] * 19349663u ^ (uint32_t)a4_lAt[2] * 83492791u ^ (uint32_t)a4_lAt[3] * 2654435761u) % C_lNbKeys;
    for ( k = 0 ; k < C_lNbKeys && GLM_gs_a_stLumpKey[ulKey].lLump != 0 ; k++, ulKey = (ulKey + 1) % C_lNbKeys )
    {
        if ( memcmp(GLM_gs_a_stLumpKey[ulKey].a4_lAt, a4_lAt, sizeof(a4_lAt)) == 0 )
        {
            return &GLM_gs_a_stLump[GLM_gs_a_stLumpKey[ulKey].lLump - 1];
        }
    }
    if ( k == C_lNbKeys || GLM_gs_lNbLumps == C_lMaxLumps )
    {
        return NULL;
    }
    memcpy(GLM_gs_a_stLumpKey[ulKey].a4_lAt, a4_lAt, sizeof(a4_lAt));
    memset(&GLM_gs_a_stLump[GLM_gs_lNbLumps], 0, sizeof(GLM_tdstLump));
    GLM_gs_a_stLumpKey[ulKey].lLump = ++GLM_gs_lNbLumps;
    return &GLM_gs_a_stLump[GLM_gs_lNbLumps - 1];
}

/* a face, or a piece of it: its corners' places and colours, its normal times its area */
static void GLM_fn_vGatherFace(const float *_a6_xA, const float *_a6_xB, const float *_a6_xC, const float *_a3_xNormal, long _lHalvings)
{
    const float *a3_p_xCorner[3];
    float a3_xSide2[3] = { 0.0f, 0.0f, 0.0f }, a6_xMiddle[6], xArea;
    GLM_tdstLump *p_stLump;
    long lLongest, k;

    a3_p_xCorner[0] = _a6_xA;
    a3_p_xCorner[1] = _a6_xB;
    a3_p_xCorner[2] = _a6_xC;
    for ( k = 0 ; k < 3 ; k++ )
    {
        a3_xSide2[0] += (_a6_xB[k] - _a6_xA[k]) * (_a6_xB[k] - _a6_xA[k]);
        a3_xSide2[1] += (_a6_xC[k] - _a6_xB[k]) * (_a6_xC[k] - _a6_xB[k]);
        a3_xSide2[2] += (_a6_xA[k] - _a6_xC[k]) * (_a6_xA[k] - _a6_xC[k]);
    }
    lLongest = a3_xSide2[0] >= a3_xSide2[1] ? (a3_xSide2[0] >= a3_xSide2[2] ? 0 : 2) : (a3_xSide2[1] >= a3_xSide2[2] ? 1 : 2);
    if ( a3_xSide2[lLongest] > C_xMaxPiece * C_xMaxPiece && _lHalvings > 0 )
    {
        const float *p_xFrom = a3_p_xCorner[lLongest], *p_xTo = a3_p_xCorner[(lLongest + 1) % 3], *p_xThird = a3_p_xCorner[(lLongest + 2) % 3];
        float a3_xHalf[3];

        for ( k = 0 ; k < 6 ; k++ )
        {
            a6_xMiddle[k] = 0.5f * (p_xFrom[k] + p_xTo[k]);
        }
        for ( k = 0 ; k < 3 ; k++ )
        {
            a3_xHalf[k] = 0.5f * _a3_xNormal[k];
        }
        GLM_fn_vGatherFace(p_xFrom, a6_xMiddle, p_xThird, a3_xHalf, _lHalvings - 1);
        GLM_fn_vGatherFace(a6_xMiddle, p_xTo, p_xThird, a3_xHalf, _lHalvings - 1);
        return;
    }
    for ( k = 0 ; k < 6 ; k++ )
    {
        a6_xMiddle[k] = (_a6_xA[k] + _a6_xB[k] + _a6_xC[k]) / 3.0f;
    }
    xArea = sqrtf(_a3_xNormal[0] * _a3_xNormal[0] + _a3_xNormal[1] * _a3_xNormal[1] + _a3_xNormal[2] * _a3_xNormal[2]);
    p_stLump = GLM_fn_p_stLumpAt(a6_xMiddle, _a3_xNormal);
    if ( p_stLump == NULL )
    {
        return;
    }
    p_stLump->xArea += xArea;
    for ( k = 0 ; k < 3 ; k++ )
    {
        p_stLump->a3_xPosition[k] += xArea * a6_xMiddle[k];
        p_stLump->a3_xColor[k] += xArea * a6_xMiddle[3 + k];
        p_stLump->a3_xNormal[k] += _a3_xNormal[k];
    }
}

static void GLM_fn_vGatherObject(const SCT_tdstScene *_p_stScene, const SCT_tdstSceneObject *_p_stObject)
{
    static ISI_tdstColor s_a_stColor[C_lMaxPoints];
    const GEO_tdstGeometricObject *p_stGeo = _p_stObject->p_stGeo;
    const float *a16_xM = _p_stObject->stMatrix.a16_xValue;
    long lElement, lFace, i, k;

    if ( (_p_stObject->ulFlags & (SCT_C_ulSceneCharacter | SCT_C_ulSceneMirror | SCT_C_ulSceneLookAt)) || p_stGeo->xNbPoints > C_lMaxPoints
         || !SCT_fn_bGetSceneStartColors(_p_stObject, s_a_stColor) )
    {
        return;
    }
    for ( lElement = 0 ; lElement < _p_stObject->lNbElements ; lElement++ )
    {
        const SCT_tdstSceneElement *p_stElement = &_p_stScene->d_stElement[_p_stObject->lFirstElement + lElement];
        const GLI_tdstSceneMaterial *p_stMaterial = &p_stElement->stMaterial;
        const GEO_tdstElementIndexedTriangles *p_stTriangles;
        const GLI_tdstVKTexture *p_stVK;

        if ( (p_stMaterial->ulFlags & GLI_C_ulSceneBlended) || p_stMaterial->p_stTexture == NULL
             || p_stGeo->d_xListOfElementsTypes[p_stElement->wIndex] != GEO_C_xElementIndexedTriangles )
        {
            continue;
        }
        p_stVK = (const GLI_tdstVKTexture *)p_stMaterial->p_stTexture->p_stSpecParam;
        p_stTriangles = (const GEO_tdstElementIndexedTriangles *)p_stGeo->d_stListOfElements[p_stElement->wIndex];
        for ( lFace = 0 ; lFace < p_stTriangles->xNbFaces ; lFace++ )
        {
            const MTH3D_tdstVector *p_stNormal = &p_stTriangles->d_stListOfFacesNormals[lFace];
            float a3_a6_xCorner[3][6], a3_xU[3], a3_xV[3], a3_xCross[3], xSide = 0.0f;

            for ( i = 0 ; i < 3 ; i++ )
            {
                long lPoint = p_stTriangles->d_stListOfFacesTripled[lFace].a3_xIndex[i];
                const MTH3D_tdstVector *p_stPoint = &p_stGeo->d_stListOfPoints[lPoint];

                for ( k = 0 ; k < 3 ; k++ )
                {
                    a3_a6_xCorner[i][k] = a16_xM[k] * p_stPoint->xX + a16_xM[4 + k] * p_stPoint->xY + a16_xM[8 + k] * p_stPoint->xZ + a16_xM[12 + k];
                }
                a3_a6_xCorner[i][3] = SDL_clamp((float)s_a_stColor[lPoint].xRed / 256.0f, 0.0f, 1.0f) * (p_stVK != NULL ? p_stVK->a3_xMean[0] : C_xNoMean);
                a3_a6_xCorner[i][4] = SDL_clamp((float)s_a_stColor[lPoint].xGreen / 256.0f, 0.0f, 1.0f) * (p_stVK != NULL ? p_stVK->a3_xMean[1] : C_xNoMean);
                a3_a6_xCorner[i][5] = SDL_clamp((float)s_a_stColor[lPoint].xBlue / 256.0f, 0.0f, 1.0f) * (p_stVK != NULL ? p_stVK->a3_xMean[2] : C_xNoMean);
            }
            for ( k = 0 ; k < 3 ; k++ )
            {
                a3_xU[k] = a3_a6_xCorner[1][k] - a3_a6_xCorner[0][k];
                a3_xV[k] = a3_a6_xCorner[2][k] - a3_a6_xCorner[0][k];
            }
            for ( k = 0 ; k < 3 ; k++ )
            {
                a3_xCross[k] = 0.5f * (a3_xU[(k + 1) % 3] * a3_xV[(k + 2) % 3] - a3_xU[(k + 2) % 3] * a3_xV[(k + 1) % 3]);
                /* the stored normal says which side is the front */
                xSide += a3_xCross[k] * (a16_xM[k] * p_stNormal->xX + a16_xM[4 + k] * p_stNormal->xY + a16_xM[8 + k] * p_stNormal->xZ);
            }
            for ( k = 0 ; k < 3 && xSide < 0.0f ; k++ )
            {
                a3_xCross[k] = -a3_xCross[k];
            }
            if ( xSide != 0.0f )
            {
                GLM_fn_vGatherFace(a3_a6_xCorner[0], a3_a6_xCorner[1], a3_a6_xCorner[2], a3_xCross, C_lMaxHalvings);
            }
        }
    }
}

/* before a frame's first question: the lumps of the sectors that are new. One that leaves the scene keeps its lumps, so an actor
   near it does not change; a cut or another level starts afresh */
void GLM_fn_vGatherBounce(const SCT_tdstScene *_p_stScene)
{
    long lSector, lObject, i, k;

    GLM_gs_hBounceOwner = NULL;
    if ( !GLM_fn_bBounce() )
    {
        return;
    }
    if ( _p_stScene->bCameraCut )
    {
        GLM_fn_vForgetBounce();
    }
    for ( i = 0 ; i < GLM_gs_lNbLumpSectors ; i++ )
    {
        GLM_gs_a_stLumpSector[i].xShare = SDL_min(GLM_gs_a_stLumpSector[i].xShare + C_xFadeStep, 1.0f);
    }
    for ( lSector = 0 ; lSector < _p_stScene->lNbSectors ; lSector++ )
    {
        GLM_tdstLumpSector *p_stSector = &GLM_gs_a_stLumpSector[GLM_gs_lNbLumpSectors];

        for ( i = 0 ; i < GLM_gs_lNbLumpSectors && GLM_gs_a_stLumpSector[i].hSector != _p_stScene->d_stSector[lSector].hSprObj ; i++ )
        {
        }
        if ( i < GLM_gs_lNbLumpSectors || i == C_lMaxSectors )
        {
            continue;
        }
        memset(p_stSector, 0, sizeof(*p_stSector));
        p_stSector->hSector = _p_stScene->d_stSector[lSector].hSprObj;
        p_stSector->lFirst = GLM_gs_lNbLumps;
        p_stSector->xShare = _p_stScene->bCameraCut ? 1.0f : 0.0f;
        memset(GLM_gs_a_stLumpKey, 0, sizeof(GLM_gs_a_stLumpKey));
        for ( lObject = 0 ; lObject < _p_stScene->lNbObjects ; lObject++ )
        {
            if ( _p_stScene->d_stObject[lObject].lSector == lSector )
            {
                GLM_fn_vGatherObject(_p_stScene, &_p_stScene->d_stObject[lObject]);
            }
        }
        p_stSector->lNb = GLM_gs_lNbLumps - p_stSector->lFirst;
        for ( i = p_stSector->lFirst ; i < GLM_gs_lNbLumps ; i++ )
        {
            GLM_tdstLump *p_stLump = &GLM_gs_a_stLump[i];

            for ( k = 0 ; k < 3 ; k++ )
            {
                p_stLump->a3_xPosition[k] /= SDL_max(p_stLump->xArea, 1e-6f);
                p_stLump->a3_xColor[k] /= SDL_max(p_stLump->xArea, 1e-6f);
                p_stSector->a3_xMin[k] = i == p_stSector->lFirst ? p_stLump->a3_xPosition[k] : SDL_min(p_stSector->a3_xMin[k], p_stLump->a3_xPosition[k]);
                p_stSector->a3_xMax[k] = i == p_stSector->lFirst ? p_stLump->a3_xPosition[k] : SDL_max(p_stSector->a3_xMax[k], p_stLump->a3_xPosition[k]);
            }
        }
        GLM_gs_lNbLumpSectors++;
    }
}

void GLM_fn_vForgetBounce(void)
{
    GLM_gs_lNbLumps = GLM_gs_lNbLumpSectors = 0;
}

/* the middle of an actor's parts, the larger the more: one light for all of them */
static void GLM_fn_vMiddleOfActor(float *_a3_xMiddle, const SCT_tdstScene *_p_stScene, const SCT_tdstSceneObject *_p_stObject)
{
    const SCT_tdstSceneObject *p_stEnd = _p_stScene->d_stObject + _p_stScene->lNbObjects;
    float xSum = 0.0f;
    long k;

    while ( _p_stObject > _p_stScene->d_stObject && _p_stObject[-1].hOwner == _p_stObject->hOwner )
    {
        _p_stObject--;
    }
    _a3_xMiddle[0] = _a3_xMiddle[1] = _a3_xMiddle[2] = 0.0f;
    for ( ; _p_stObject < p_stEnd && _p_stObject->hOwner == GLM_gs_hBounceOwner ; _p_stObject++ )
    {
        const MTH3D_tdstVector *p_stC = &_p_stObject->p_stGeo->xBoudingSphereCenter;
        const float *a16_xM = _p_stObject->stMatrix.a16_xValue;
        float xRadius = SDL_max(_p_stObject->p_stGeo->xBoudingSphereRadius, 1e-3f);

        for ( k = 0 ; k < 3 ; k++ )
        {
            _a3_xMiddle[k] += xRadius * (a16_xM[k] * p_stC->xX + a16_xM[4 + k] * p_stC->xY + a16_xM[8 + k] * p_stC->xZ + a16_xM[12 + k]);
        }
        xSum += xRadius;
    }
    for ( k = 0 ; k < 3 ; k++ )
    {
        _a3_xMiddle[k] /= xSum;
    }
}

/* the light on an actor's part: for red, green and blue the way it comes from, in camera space, and what comes from everywhere. A side n gets
   dot(way, n) + everywhere, and never less than 0 */
void GLM_fn_vBounceOn(float *_a12_xOut, const SCT_tdstScene *_p_stScene, const SCT_tdstSceneObject *_p_stObject, const GLI_tdstHwMatrix *_p_stCamera)
{
    const float *a16_xC = _p_stCamera->a16_xValue;
    float a3_a4_xSum[3][4], a3_xAt[3], xAll = 0.0f, xScale;
    long lSector, i, k, m;

    if ( !(_p_stObject->ulFlags & SCT_C_ulSceneCharacter) || _p_stObject->hOwner == NULL || !GLM_fn_bBounce() )
    {
        memset(_a12_xOut, 0, sizeof(GLM_gs_a12_xBounce));
        return;
    }
    if ( _p_stObject->hOwner == GLM_gs_hBounceOwner )
    {
        memcpy(_a12_xOut, GLM_gs_a12_xBounce, sizeof(GLM_gs_a12_xBounce));
        return;
    }
    GLM_gs_hBounceOwner = _p_stObject->hOwner;
    GLM_fn_vMiddleOfActor(a3_xAt, _p_stScene, _p_stObject);
    memset(a3_a4_xSum, 0, sizeof(a3_a4_xSum));
    for ( lSector = 0 ; lSector < GLM_gs_lNbLumpSectors ; lSector++ )
    {
        const GLM_tdstLumpSector *p_stSector = &GLM_gs_a_stLumpSector[lSector];
        float xAway2 = 0.0f;

        for ( k = 0 ; k < 3 ; k++ )
        {
            float xAway = SDL_max(SDL_max(p_stSector->a3_xMin[k] - a3_xAt[k], a3_xAt[k] - p_stSector->a3_xMax[k]), 0.0f);

            xAway2 += xAway * xAway;
        }
        for ( i = p_stSector->lFirst ; i < p_stSector->lFirst + p_stSector->lNb && xAway2 < C_xReach * C_xReach ; i++ )
        {
            const GLM_tdstLump *p_stLump = &GLM_gs_a_stLump[i];
            float a3_xTo[3], xR2, xFacing, xPart, xFade;

            for ( k = 0 ; k < 3 ; k++ )
            {
                a3_xTo[k] = p_stLump->a3_xPosition[k] - a3_xAt[k];
            }
            xR2 = a3_xTo[0] * a3_xTo[0] + a3_xTo[1] * a3_xTo[1] + a3_xTo[2] * a3_xTo[2] + 1e-4f;
            xFacing = -(a3_xTo[0] * p_stLump->a3_xNormal[0] + a3_xTo[1] * p_stLump->a3_xNormal[1] + a3_xTo[2] * p_stLump->a3_xNormal[2]);
            if ( xR2 >= C_xReach * C_xReach || xFacing <= 0.0f )
            {
                continue;
            }
            xR2 = 1.0f / xR2;
            xPart = sqrtf(xR2);     /* 1 / the distance */
            xFade = 1.0f - 1.0f / (xR2 * C_xReach * C_xReach);
            /* what a side that looks at it sees of it, as a disc's */
            xFacing *= xPart * xFade * xFade * p_stSector->xShare * xR2 / (C_xPi + p_stLump->xArea * xR2);
            xAll += xFacing;
            xPart *= 0.5f * xFacing;
            for ( m = 0 ; m < 3 ; m++ )
            {
                for ( k = 0 ; k < 3 ; k++ )
                {
                    a3_a4_xSum[m][k] += p_stLump->a3_xColor[m] * xPart * a3_xTo[k];
                }
                a3_a4_xSum[m][3] += p_stLump->a3_xColor[m] * 0.25f * xFacing;
            }
        }
    }
    /* all around it is 4; more is lumps behind each other */
    xScale = C_xStrength * (xAll > 4.0f ? 4.0f / xAll : 1.0f);
    for ( m = 0 ; m < 3 ; m++ )
    {
        for ( k = 0 ; k < 3 ; k++ )
        {
            GLM_gs_a12_xBounce[4 * m + k] = xScale * (a16_xC[k] * a3_a4_xSum[m][0] + a16_xC[4 + k] * a3_a4_xSum[m][1] + a16_xC[8 + k] * a3_a4_xSum[m][2]);
        }
        GLM_gs_a12_xBounce[4 * m + 3] = xScale * a3_a4_xSum[m][3];
    }
    memcpy(_a12_xOut, GLM_gs_a12_xBounce, sizeof(GLM_gs_a12_xBounce));
}
