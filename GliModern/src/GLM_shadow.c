/*
 ----------------------------------------------------------------------------------------
  GLM_shadow.c : the shadow map. The actors largest on the screen have a tile each, drawn as the
  strongest of their sector's map lights that shines down on them sees them, or from above
  where there is none. What lies behind them loses that light's share (GLM_Shade.frag).

  An actor's tile holds its bounding sphere only, so a small one is as sharp as a large one and
  the depth's steps are fine; whatever lies behind the sphere is behind the whole tile.
 ----------------------------------------------------------------------------------------
 */
#include "GLM_priv.h"
#include "SCT/SctScene.h"
#include "GLI/light.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>

/* SPIR-V of shaders/ (generated at build time, CMakeLists.txt) */
#include "GliModern/GLM_ShadowShader.h"

#define C_eShadowFormat     VK_FORMAT_D16_UNORM
#define C_lTileSize         256         /* the edges are soft: more would not be seen */
#define C_lNbTileColumns    4
#define C_lMaxShadows       GLM_C_lMaxShadows
#define C_lMaxCasters       256
#define C_lNbEdges          64          /* GLM_fn_vFindPart */
#define C_lMaxShadowDraws   2048
#define C_xMaxSlope         0.5f        /* a flatter light than this throws no shadow: it would be endless */
#define C_xReach            5.0f        /* the shadow is gone this many radii behind the actor: no scenery stops it */
#define C_xMinShare         0.3f        /* of the light, so that it is seen, and not black under a single lamp */
#define C_xMaxShare         0.7f
#define C_xShareAbove       0.4f        /* of the light from above, where no lamp is */
#define C_xMinMoving        0.15f       /* a moving light giving less of the light than this throws none; it grows from there */
#define C_xEdge             1.08f       /* room in the tile for the soft edge */
#define C_xFadeKey          0.85f       /* the shadows thin out from this share of the first actor's key without one */
#define C_xTurnTime         150.0f      /* ms: how fast a shadow turns when another light becomes the strongest */
#define C_lMaxTurning       64
#define C_xMaxDistance      500.0f      /* radii: a light farther away is a parallel one. The tile's floats need it: turning to one from above, the
                                           distance grows without end */

/* an actor: its parts' bounding sphere in the world */
typedef struct GLM_tdstCaster_
{
    const void *hOwner;
    long        lSector;
    float       a3_xCenter[3];
    float       xRadius;
    float       xKey;                   /* its place in the row: the distance to the camera in radii, squared; 0: the played one's, always first */
} GLM_tdstCaster;

/* the light an actor's shadow comes from, kept from frame to frame: it turns to another one, it does not jump */
typedef struct GLM_tdstTurning_
{
    const void *hOwner;
    uint32_t    ulFrame;                /* the last it was used in */
    float       a3_xWay[3];
    float       xNearness;              /* 1 / the light's distance, 0: parallel */
    float       xShare;
} GLM_tdstTurning;

typedef struct GLM_tdstShadowDraw_
{
    GLI_tdstVKElement stElement;
    VkBuffer          hEndBuffer;
    VkDeviceSize      ulEndOffset;
    uint32_t          ulIndex;
    uint32_t          ulShadows;            /* a bit for each tile it is drawn into */
    long              bCutOut;
} GLM_tdstShadowDraw;

static VkPipelineLayout   GLM_gs_hShadowLayout = VK_NULL_HANDLE;
static VkPipeline         GLM_gs_a2_hShadowPipeline[2];     /* 1: of textures with holes */
static GLM_tdstCaster     GLM_gs_a_stCaster[C_lMaxCasters];
static VkSampler          GLM_gs_hShadowSampler = VK_NULL_HANDLE;
static GLM_tdstTurning    GLM_gs_a_stTurning[C_lMaxTurning];
static uint32_t           GLM_gs_ulFrame = 1;
static unsigned long      GLM_gs_ulTime = 0;
static GLM_tdstShadow     GLM_gs_a_stShadow[C_lMaxShadows];
static VkRect2D           GLM_gs_a_stShadowPart[C_lMaxShadows];     /* of the screen, in its pixels */
static const void        *GLM_gs_a_hShadowOwner[C_lMaxShadows];
static float              GLM_gs_a_xShadowRadius[C_lMaxShadows];   /* at its end */
static long               GLM_gs_lNbShadows = 0;
static GLM_tdstShadowDraw GLM_gs_a_stShadowDraw[C_lMaxShadowDraws];
static long               GLM_gs_lNbShadowDraws = 0;
static long               GLM_gs_lShadowMap = -1;       /* -1: not asked yet */

/* R2_SHADOW_MAP in the environment, for tests. 0: no shadows, 1: the map in place of the picture */
static long GLM_fn_lShadowMap(void)
{
    if ( GLM_gs_lShadowMap < 0 )
    {
        const char *szValue = SDL_getenv("R2_SHADOW_MAP");

        GLM_gs_lShadowMap = szValue != NULL && (szValue[0] == '0' || szValue[0] == '1') ? szValue[0] - '0' : 2;
    }
    return GLM_gs_lShadowMap;
}

long GLM_fn_bShowsMap(void)
{
    return GLM_fn_lShadowMap() == 1;
}

/* something to draw into the map */
long GLM_fn_bHasShadows(void)
{
    return GLM_gs_lNbShadowDraws != 0;
}

long GLM_fn_lGetNbShadows(void)
{
    return GLM_gs_lNbShadows;
}

/* where on the screen it may be */
const VkRect2D *GLM_fn_p_stGetShadowPart(long _lShadow)
{
    return &GLM_gs_a_stShadowPart[_lShadow];
}

const GLM_tdstShadow *GLM_fn_p_stGetShadow(long _lShadow)
{
    return &GLM_gs_a_stShadow[_lShadow];
}

VkShaderModule GLM_fn_hCreateShadeShader(long _bFragment)
{
    VkShaderModuleCreateInfo stModule;
    VkShaderModule hModule = VK_NULL_HANDLE;

    memset(&stModule, 0, sizeof(stModule));
    stModule.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    stModule.codeSize = _bFragment ? sizeof(GLM_gs_a_ulShadeFragment) : sizeof(GLM_gs_a_ulShadeVertex);
    stModule.pCode = _bFragment ? GLM_gs_a_ulShadeFragment : GLM_gs_a_ulShadeVertex;
    M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stModule, NULL, &hModule);
    return hModule;
}

VkSampler GLM_fn_hGetShadowSampler(void)
{
    return GLM_gs_hShadowSampler;
}

/*----------------------------------------------------------------------------------------*/
/* Which actors, which light                                                               */
/*----------------------------------------------------------------------------------------*/
/* the caster's sphere grows until the part's is in it */
static void GLM_fn_vAddSphere(GLM_tdstCaster *_p_stCaster, const float *_a3_xCenter, float _xRadius)
{
    float a3_xWay[3], xDistance, xRadius;
    long i;

    if ( _p_stCaster->xRadius <= 0.0f )
    {
        memcpy(_p_stCaster->a3_xCenter, _a3_xCenter, sizeof(_p_stCaster->a3_xCenter));
        _p_stCaster->xRadius = _xRadius;
        return;
    }
    for ( i = 0 ; i < 3 ; i++ )
    {
        a3_xWay[i] = _a3_xCenter[i] - _p_stCaster->a3_xCenter[i];
    }
    xDistance = sqrtf(a3_xWay[0] * a3_xWay[0] + a3_xWay[1] * a3_xWay[1] + a3_xWay[2] * a3_xWay[2]);
    if ( xDistance + _xRadius <= _p_stCaster->xRadius )
    {
        return;
    }
    if ( xDistance + _p_stCaster->xRadius <= _xRadius )
    {
        memcpy(_p_stCaster->a3_xCenter, _a3_xCenter, sizeof(_p_stCaster->a3_xCenter));
        _p_stCaster->xRadius = _xRadius;
        return;
    }
    xRadius = 0.5f * (xDistance + _xRadius + _p_stCaster->xRadius);
    for ( i = 0 ; i < 3 ; i++ )
    {
        _p_stCaster->a3_xCenter[i] += a3_xWay[i] * ((xRadius - _p_stCaster->xRadius) / xDistance);
    }
    _p_stCaster->xRadius = xRadius;
}

static long GLM_fn_lListCasters(const SCT_tdstScene *_p_stScene)
{
    long lObject, lNb = 0;

    for ( lObject = 0 ; lObject < _p_stScene->lNbObjects ; lObject++ )
    {
        const SCT_tdstSceneObject *p_stObject = &_p_stScene->d_stObject[lObject];
        const MTH3D_tdstVector *p_stC = &p_stObject->p_stGeo->xBoudingSphereCenter;
        const float *a16_xO = p_stObject->stMatrix.a16_xValue;
        float a3_xCenter[3], xScale = 0.0f;
        long i, lCaster;

        if ( p_stObject->hOwner == NULL || p_stObject->lSector < 0 || !(p_stObject->p_stGeo->xBoudingSphereRadius > 0.0f) )
        {
            continue;
        }
        /* an actor's parts follow each other */
        lCaster = lNb > 0 && GLM_gs_a_stCaster[lNb - 1].hOwner == p_stObject->hOwner ? lNb - 1 : lNb;
        if ( lCaster == lNb )
        {
            if ( lNb == C_lMaxCasters )
            {
                break;
            }
            memset(&GLM_gs_a_stCaster[lNb], 0, sizeof(GLM_gs_a_stCaster[0]));
            GLM_gs_a_stCaster[lNb].hOwner = p_stObject->hOwner;
            GLM_gs_a_stCaster[lNb++].lSector = p_stObject->lSector;
        }
        for ( i = 0 ; i < 3 ; i++ )
        {
            float xLength = a16_xO[4 * i] * a16_xO[4 * i] + a16_xO[4 * i + 1] * a16_xO[4 * i + 1] + a16_xO[4 * i + 2] * a16_xO[4 * i + 2];

            a3_xCenter[i] = a16_xO[i] * p_stC->xX + a16_xO[4 + i] * p_stC->xY + a16_xO[8 + i] * p_stC->xZ + a16_xO[12 + i];
            xScale = xLength > xScale ? xLength : xScale;
        }
        GLM_fn_vAddSphere(&GLM_gs_a_stCaster[lCaster], a3_xCenter, p_stObject->p_stGeo->xBoudingSphereRadius * sqrtf(xScale));
    }
    return lNb;
}

/* What a light gives at the actor's centre, 0: nothing. _a3_xWay is where its light goes there, not of length 1; _p_xDistance how far it
   is, 0: parallel; _p_xLength the way's length, 0: it throws no shadow of the actor.
   Most of the map's are painting ones, lit by the distance alone: they have a place too. No box light, whose formula is its own */
static float GLM_fn_xLightAt(const GLI_tdstLight *_p_stLight, const GLM_tdstCaster *_p_stCaster, float *_a3_xWay, float *_p_xDistance, float *_p_xLength)
{
    float xStrength = _p_stLight->stColor.xR + _p_stLight->stColor.xG + _p_stLight->stColor.xB;

    *_p_xDistance = *_p_xLength = 0.0f;
    if ( !_p_stLight->b_lOnOff || _p_stLight->ucIsAlpha == 1 )
    {
        return 0.0f;
    }
    if ( _p_stLight->lTypeOfLight == GLI_C_lAmbientLight )
    {
        return xStrength;
    }
    if ( _p_stLight->lTypeOfLight == GLI_C_lParallelLight )
    {
        const MTH3D_tdstMatrix *p_stTurn = &_p_stLight->stMatrix.stRotationMatrixPriv;

        _a3_xWay[0] = p_stTurn->stCol_0.xZ;
        _a3_xWay[1] = p_stTurn->stCol_1.xZ;
        _a3_xWay[2] = p_stTurn->stCol_2.xZ;
    }
    else if ( _p_stLight->lTypeOfLight == GLI_C_lSphericalLight )
    {
        const MTH3D_tdstVector *p_stAt = &_p_stLight->stMatrix.stTranslationVectorPriv;
        float xNear2 = _p_stLight->xNear * _p_stLight->xNear, xFar2 = _p_stLight->xFar * _p_stLight->xFar, xDistance;

        _a3_xWay[0] = _p_stCaster->a3_xCenter[0] - p_stAt->xX;
        _a3_xWay[1] = _p_stCaster->a3_xCenter[1] - p_stAt->xY;
        _a3_xWay[2] = _p_stCaster->a3_xCenter[2] - p_stAt->xZ;
        xDistance = _a3_xWay[0] * _a3_xWay[0] + _a3_xWay[1] * _a3_xWay[1] + _a3_xWay[2] * _a3_xWay[2];
        if ( xDistance >= xFar2 && xDistance >= xNear2 )
        {
            return 0.0f;
        }
        if ( xDistance >= xNear2 )
        {
            xStrength *= (xFar2 - xDistance) / (xFar2 - xNear2);
        }
        *_p_xDistance = sqrtf(xDistance);
        if ( *_p_xDistance < 1.25f * _p_stCaster->xRadius )
        {
            return xStrength;       /* inside the actor or beside it: its tile would be too wide */
        }
    }
    else
    {
        return 0.0f;
    }
    *_p_xLength = sqrtf(_a3_xWay[0] * _a3_xWay[0] + _a3_xWay[1] * _a3_xWay[1] + _a3_xWay[2] * _a3_xWay[2]);
    return xStrength;
}

/* The two lights an actor throws a shadow from. 0: the strongest of the map's, none: from above. 1: the strongest moving one,
   its share 0 where there is none; it comes and goes with its share, so nothing jumps */
static void GLM_fn_vChooseLights(const SCT_tdstScene *_p_stScene, const GLM_tdstCaster *_p_stCaster, GLM_tdstTurning *_a2_stLight)
{
    const SCT_tdstSceneSector *p_stSector = &_p_stScene->d_stSector[_p_stCaster->lSector];
    float a2_xBest[2] = { 0.0f, 0.0f }, xSum = 0.0f, xLow = 0.0f;
    long i, k;

    memset(_a2_stLight, 0, 2 * sizeof(_a2_stLight[0]));
    _a2_stLight[0].a3_xWay[2] = -1.0f;
    for ( i = 0 ; i < p_stSector->lNbMapLights + _p_stScene->lNbLights ; i++ )
    {
        long lMoving = i >= p_stSector->lNbMapLights;
        const SCT_tdstSceneLight *p_stSceneLight = &_p_stScene->d_stLight[lMoving ? i - p_stSector->lNbMapLights
                                                                                  : _p_stScene->d_lObjectLight[p_stSector->lFirstMapLight + i]];
        float a3_xWay[3], xDistance, xLength, xStrength;

        /* an actor's own glow lights its parts, not the ground */
        if ( lMoving && (!(p_stSceneLight->ulFlags & SCT_C_ulSceneLightMoving) || p_stSceneLight->hOwner != NULL) )
        {
            continue;
        }
        xStrength = GLM_fn_xLightAt(p_stSceneLight->p_stLight, _p_stCaster, a3_xWay, &xDistance, &xLength);
        xSum += xStrength > 0.0f ? xStrength : 0.0f;
        if ( !(xLength > 0.0f) || !(xStrength > a2_xBest[lMoving]) || !(a3_xWay[2] < -C_xMaxSlope * xLength) )
        {
            continue;
        }
        a2_xBest[lMoving] = xStrength;
        _a2_stLight[lMoving].xNearness = xDistance > 0.0f ? 1.0f / xDistance : 0.0f;
        for ( k = 0 ; k < 3 ; k++ )
        {
            _a2_stLight[lMoving].a3_xWay[k] = a3_xWay[k] / xLength;
        }
    }
    _a2_stLight[0].xShare = a2_xBest[0] > 0.0f ? SDL_clamp(a2_xBest[0] / xSum, C_xMinShare, C_xMaxShare) : C_xShareAbove;
    if ( a2_xBest[1] > 0.0f )
    {
        xLow = SDL_clamp((-_a2_stLight[1].a3_xWay[2] - C_xMaxSlope) / 0.1f, 0.0f, 1.0f);     /* sinking to where it throws none */
        _a2_stLight[1].xShare = xLow * SDL_clamp((a2_xBest[1] / xSum - C_xMinMoving) / (1.0f - C_xMinMoving), 0.0f, C_xMaxShare);
    }
}

/* the map's light as the actor's shadow shows it: on the way from the last frame's to the one chosen now. _xStep 1: there at once */
static void GLM_fn_vTurnLight(GLM_tdstTurning *_p_stLight, const void *_hOwner, float _xStep)
{
    GLM_tdstTurning *p_stOld = &GLM_gs_a_stTurning[0];
    float xLength = 0.0f;
    long i;

    for ( i = 0 ; i < C_lMaxTurning ; i++ )
    {
        if ( GLM_gs_a_stTurning[i].hOwner == _hOwner )
        {
            p_stOld = &GLM_gs_a_stTurning[i];
            break;
        }
        if ( GLM_gs_a_stTurning[i].ulFrame < p_stOld->ulFrame )
        {
            p_stOld = &GLM_gs_a_stTurning[i];
        }
    }
    if ( p_stOld->hOwner == _hOwner && p_stOld->ulFrame + 1 == GLM_gs_ulFrame && _xStep < 1.0f )
    {
        for ( i = 0 ; i < 3 ; i++ )
        {
            _p_stLight->a3_xWay[i] = p_stOld->a3_xWay[i] + (_p_stLight->a3_xWay[i] - p_stOld->a3_xWay[i]) * _xStep;
            xLength += _p_stLight->a3_xWay[i] * _p_stLight->a3_xWay[i];
        }
        xLength = sqrtf(xLength);       /* both go down: never 0 */
        for ( i = 0 ; i < 3 ; i++ )
        {
            _p_stLight->a3_xWay[i] /= xLength;
        }
        _p_stLight->xNearness = p_stOld->xNearness + (_p_stLight->xNearness - p_stOld->xNearness) * _xStep;
        _p_stLight->xShare = p_stOld->xShare + (_p_stLight->xShare - p_stOld->xShare) * _xStep;
    }
    _p_stLight->hOwner = _hOwner;
    _p_stLight->ulFrame = GLM_gs_ulFrame;
    *p_stOld = *_p_stLight;
}

/* the tile's clip space: the actor's sphere fills it, seen from the light. _a3_xCenter and _a3_xWay in camera space */
static void GLM_fn_vMakeTile(float *_a16_xTile, const float *_a3_xCenter, float _xRadius, const float *_a3_xWay, float _xDistance)
{
    float a3_xX[3], a3_xY[3], a3_xFrom[3], xLength;
    float xTan = _xDistance > 0.0f ? _xRadius / sqrtf(_xDistance * _xDistance - _xRadius * _xRadius) : _xRadius;
    float xNear = _xDistance - _xRadius, xFar = _xDistance + _xRadius;
    long i, lSmall = 0;

    for ( i = 1 ; i < 3 ; i++ )
    {
        lSmall = fabsf(_a3_xWay[i]) < fabsf(_a3_xWay[lSmall]) ? i : lSmall;
    }
    /* X at right angles to the way and to the axis it is farthest from, Y to both */
    a3_xX[lSmall] = 0.0f;
    a3_xX[(lSmall + 1) % 3] = -_a3_xWay[(lSmall + 2) % 3];
    a3_xX[(lSmall + 2) % 3] = _a3_xWay[(lSmall + 1) % 3];
    xLength = sqrtf(a3_xX[0] * a3_xX[0] + a3_xX[1] * a3_xX[1] + a3_xX[2] * a3_xX[2]);
    for ( i = 0 ; i < 3 ; i++ )
    {
        a3_xX[i] /= xLength;
    }
    for ( i = 0 ; i < 3 ; i++ )
    {
        a3_xY[i] = _a3_xWay[(i + 1) % 3] * a3_xX[(i + 2) % 3] - _a3_xWay[(i + 2) % 3] * a3_xX[(i + 1) % 3];
        a3_xFrom[i] = _a3_xCenter[i] - _a3_xWay[i] * _xDistance;    /* the light; a parallel one: the centre */
    }
    memset(_a16_xTile, 0, 16 * sizeof(_a16_xTile[0]));
    for ( i = 0 ; i < 3 ; i++ )
    {
        _a16_xTile[i] = a3_xX[i] / xTan;
        _a16_xTile[3] -= _a16_xTile[i] * a3_xFrom[i];
        _a16_xTile[4 + i] = a3_xY[i] / xTan;
        _a16_xTile[7] -= _a16_xTile[4 + i] * a3_xFrom[i];
        _a16_xTile[8 + i] = _a3_xWay[i] * (_xDistance > 0.0f ? xFar / (xFar - xNear) : 0.5f / _xRadius);
        _a16_xTile[11] -= _a16_xTile[8 + i] * a3_xFrom[i];
        _a16_xTile[12 + i] = _xDistance > 0.0f ? _a3_xWay[i] : 0.0f;
        _a16_xTile[15] -= _a16_xTile[12 + i] * a3_xFrom[i];
    }
    _a16_xTile[11] += _xDistance > 0.0f ? -xNear * xFar / (xFar - xNear) : 0.5f;
    _a16_xTile[15] += _xDistance > 0.0f ? 0.0f : 1.0f;
}

/* false: no part of the shadow is inside the clip window. The way is a row of spheres' */
static long GLM_fn_bShadowSeen(const float *_a3_xCenter, const float *_a3_xWay, float _xLength, float _xRadius, float _xEndRadius, const float _a4_a3_xPlane[4][3])
{
    long i;

    if ( _a3_xCenter[2] < -_xRadius && _a3_xCenter[2] + _a3_xWay[2] * _xLength < -_xEndRadius )
    {
        return 0;
    }
    for ( i = 0 ; i < 4 ; i++ )
    {
        const float *a3_xP = _a4_a3_xPlane[i];
        float xStart = a3_xP[0] * _a3_xCenter[0] + a3_xP[1] * _a3_xCenter[1] + a3_xP[2] * _a3_xCenter[2];
        float xMore = (a3_xP[0] * _a3_xWay[0] + a3_xP[1] * _a3_xWay[1] + a3_xP[2] * _a3_xWay[2]) * _xLength;

        if ( xStart < -_xRadius && xStart + xMore < -_xEndRadius )
        {
            return 0;
        }
    }
    return 1;
}

/* the columns (_lAxis 0) or rows (1) of the screen the shadow may be in: elsewhere the plane through the camera and one of
   their edges has it wholly on the other side. In steps of a 64th */
static void GLM_fn_vFindPart(int32_t *_p_lFirst, uint32_t *_p_ulSize, long _lAxis, const float *_a3_xCenter, const float *_a3_xWay, float _xLength,
                             float _xRadius, float _xEndRadius, const float *_a4_xProjection, const float *_a4_xScreen)
{
    long lEdge, lFirst = 0, lEnd = C_lNbEdges;

    for ( lEdge = 0 ; lEdge <= C_lNbEdges ; lEdge++ )
    {
        float xSide = _a4_xProjection[_lAxis], xDeep = _a4_xProjection[2 + _lAxis] - _a4_xScreen[_lAxis] * (float)lEdge / C_lNbEdges;
        float xScale = sqrtf(xSide * xSide + xDeep * xDeep);
        float xStart = xSide * _a3_xCenter[_lAxis] + xDeep * _a3_xCenter[2];
        float xEnd = xStart + (xSide * _a3_xWay[_lAxis] + xDeep * _a3_xWay[2]) * _xLength;

        if ( xStart > _xRadius * xScale && xEnd > _xEndRadius * xScale )
        {
            lFirst = lEdge;         /* wholly beyond this edge */
        }
        else if ( xStart < -_xRadius * xScale && xEnd < -_xEndRadius * xScale && lEdge < lEnd )
        {
            lEnd = lEdge;
        }
    }
    lEnd = lEnd > lFirst ? lEnd : lFirst;
    *_p_lFirst = (int32_t)(_a4_xScreen[_lAxis] * (float)lFirst / C_lNbEdges);
    *_p_ulSize = (uint32_t)(_a4_xScreen[_lAxis] * (float)lEnd / C_lNbEdges + 1.0f) - (uint32_t)*_p_lFirst;
}

/* one shadow of the actor, where it is in sight; _a3_xCenter in camera space */
static void GLM_fn_vAddShadow(const GLM_tdstCaster *_p_stCaster, const float *_a3_xCenter, const GLM_tdstTurning *_p_stLight, const float *_a16_xCamera,
                              const float _a4_a3_xPlane[4][3], const float *_a4_xProjection, const float *_a4_xScreen)
{
    GLM_tdstShadow *p_stShadow = &GLM_gs_a_stShadow[GLM_gs_lNbShadows];
    VkRect2D *p_stPart = &GLM_gs_a_stShadowPart[GLM_gs_lNbShadows];
    float xRadius = _p_stCaster->xRadius, xLength = C_xReach * xRadius, xEndRadius, xDistance;
    float a3_xWay[3];
    long k;

    /* on the way between two lights it may come too near: as in GLM_fn_xLightAt */
    xDistance = _p_stLight->xNearness * xRadius > 1.0f / C_xMaxDistance ? SDL_max(1.0f / _p_stLight->xNearness, 1.25f * xRadius) : 0.0f;
    xEndRadius = xDistance > 0.0f ? xRadius * (1.0f + xLength / xDistance) : xRadius;     /* the sphere as large as the cone there */
    for ( k = 0 ; k < 3 ; k++ )
    {
        a3_xWay[k] = _a16_xCamera[k] * _p_stLight->a3_xWay[0] + _a16_xCamera[4 + k] * _p_stLight->a3_xWay[1] + _a16_xCamera[8 + k] * _p_stLight->a3_xWay[2];
    }
    if ( GLM_gs_lNbShadows == C_lMaxShadows || _p_stLight->xShare < 1.0f / 128.0f
         || !GLM_fn_bShadowSeen(_a3_xCenter, a3_xWay, xLength, xRadius, xEndRadius, _a4_a3_xPlane) )
    {
        return;
    }
    GLM_fn_vFindPart(&p_stPart->offset.x, &p_stPart->extent.width, 0, _a3_xCenter, a3_xWay, xLength, xRadius, xEndRadius, _a4_xProjection, _a4_xScreen);
    GLM_fn_vFindPart(&p_stPart->offset.y, &p_stPart->extent.height, 1, _a3_xCenter, a3_xWay, xLength, xRadius, xEndRadius, _a4_xProjection, _a4_xScreen);
    GLM_gs_a_hShadowOwner[GLM_gs_lNbShadows] = _p_stCaster->hOwner;
    GLM_gs_a_xShadowRadius[GLM_gs_lNbShadows] = xEndRadius;
    GLM_fn_vMakeTile(p_stShadow->a16_xTile, _a3_xCenter, xRadius, a3_xWay, xDistance);
    p_stShadow->a4_xAtlas[2] = 0.5f / C_lNbTileColumns;
    p_stShadow->a4_xAtlas[3] = 0.5f / (C_lMaxShadows / C_lNbTileColumns);
    p_stShadow->a4_xAtlas[0] = p_stShadow->a4_xAtlas[2] * (float)(2 * (GLM_gs_lNbShadows % C_lNbTileColumns) + 1);
    p_stShadow->a4_xAtlas[1] = p_stShadow->a4_xAtlas[3] * (float)(2 * (GLM_gs_lNbShadows / C_lNbTileColumns) + 1);
    memcpy(p_stShadow->a3_xCenter, _a3_xCenter, sizeof(p_stShadow->a3_xCenter));
    memcpy(p_stShadow->a3_xWay, a3_xWay, sizeof(a3_xWay));
    p_stShadow->xSlope = 1.0f / xLength;
    p_stShadow->xShare = _p_stLight->xShare;
    GLM_gs_lNbShadows++;
}

/* the frame's shadows, before the scene's elements are collected */
void GLM_fn_vChooseShadows(const SCT_tdstScene *_p_stScene, const GLI_tdstHwMatrix *_p_stCamera, const float _a4_a3_xPlane[4][3],
                           const float *_a4_xProjection, const float *_a4_xScreen)
{
    const float *a16_xC = _p_stCamera->a16_xValue;
    float a_xKey[C_lMaxShadows], xKey = 0.0f, xStep;
    long lNbCasters, lActor = 0, i, k;

    GLM_gs_lNbShadows = GLM_gs_lNbShadowDraws = 0;
    if ( GLM_fn_lShadowMap() == 0 )
    {
        return;
    }
    xStep = _p_stScene->bCameraCut || _p_stScene->ulTime < GLM_gs_ulTime ? 1.0f : 1.0f - expf(-(float)(_p_stScene->ulTime - GLM_gs_ulTime) / C_xTurnTime);
    GLM_gs_ulTime = _p_stScene->ulTime;
    GLM_gs_ulFrame++;
    lNbCasters = GLM_fn_lListCasters(_p_stScene);
    for ( i = 0 ; i < lNbCasters ; i++ )
    {
        GLM_tdstCaster *p_stCaster = &GLM_gs_a_stCaster[i];

        p_stCaster->xRadius *= C_xEdge;
        for ( k = 0 ; k < 3 ; k++ )
        {
            float xPart = a16_xC[k] * p_stCaster->a3_xCenter[0] + a16_xC[4 + k] * p_stCaster->a3_xCenter[1] + a16_xC[8 + k] * p_stCaster->a3_xCenter[2]
                          + a16_xC[12 + k];

            p_stCaster->xKey += xPart * xPart;
        }
        p_stCaster->xKey = p_stCaster->hOwner == _p_stScene->hMainActor ? 0.0f : p_stCaster->xKey / (p_stCaster->xRadius * p_stCaster->xRadius);
    }
    for ( ;; )
    {
        GLM_tdstCaster *p_stNext = NULL;
        GLM_tdstTurning a2_stLight[2];
        float a3_xCenter[3];

        for ( i = 0 ; i < lNbCasters ; i++ )
        {
            if ( GLM_gs_a_stCaster[i].xKey >= 0.0f && (p_stNext == NULL || GLM_gs_a_stCaster[i].xKey < p_stNext->xKey) )
            {
                p_stNext = &GLM_gs_a_stCaster[i];
            }
        }
        if ( p_stNext == NULL )
        {
            return;
        }
        xKey = p_stNext->xKey;
        if ( GLM_gs_lNbShadows == C_lMaxShadows )
        {
            break;
        }
        p_stNext->xKey = -1.0f;         /* had its turn */
        for ( k = 0 ; k < 3 ; k++ )
        {
            a3_xCenter[k] = a16_xC[k] * p_stNext->a3_xCenter[0] + a16_xC[4 + k] * p_stNext->a3_xCenter[1] + a16_xC[8 + k] * p_stNext->a3_xCenter[2]
                            + a16_xC[12 + k];
        }
        GLM_fn_vChooseLights(_p_stScene, p_stNext, a2_stLight);
        GLM_fn_vTurnLight(&a2_stLight[0], p_stNext->hOwner, xStep);
        for ( i = 0 ; i < 2 ; i++ )
        {
            GLM_fn_vAddShadow(p_stNext, a3_xCenter, &a2_stLight[i], a16_xC, _a4_a3_xPlane, _a4_xProjection, _a4_xScreen);
        }
        for ( ; lActor < GLM_gs_lNbShadows ; lActor++ )
        {
            a_xKey[lActor] = xKey;
        }
    }
    /* actors change places in the row: the smallest ones' shadows are thin, so none comes or goes at once. xKey: the first actor's without one */
    for ( i = 0 ; i < GLM_gs_lNbShadows ; i++ )
    {
        float xNear = sqrtf(a_xKey[i] / SDL_max(xKey, 1e-6f));

        GLM_gs_a_stShadow[i].xShare *= SDL_clamp((1.0f - xNear) / (1.0f - C_xFadeKey), 0.0f, 1.0f);
    }
}

/* a bit for each shadow that may reach the object, not its own actor's. Its sphere in camera space, radius 0: unknown */
uint32_t GLM_fn_ulShadowsOn(const SCT_tdstSceneObject *_p_stObject, const float *_a4_xSphere)
{
    uint32_t ulShadows = 0;
    long i, k;

    for ( i = 0 ; i < GLM_gs_lNbShadows ; i++ )
    {
        const GLM_tdstShadow *p_stShadow = &GLM_gs_a_stShadow[i];
        float xReach = _a4_xSphere[3] + GLM_gs_a_xShadowRadius[i], xAlong = 0.0f, xDistance = 0.0f;

        if ( _p_stObject->hOwner != NULL && _p_stObject->hOwner == GLM_gs_a_hShadowOwner[i] )
        {
            continue;
        }
        for ( k = 0 ; k < 3 ; k++ )
        {
            xAlong += (_a4_xSphere[k] - p_stShadow->a3_xCenter[k]) * p_stShadow->a3_xWay[k];
        }
        xAlong = SDL_clamp(xAlong, 0.0f, 1.0f / p_stShadow->xSlope);
        for ( k = 0 ; k < 3 ; k++ )
        {
            float xPart = p_stShadow->a3_xCenter[k] + p_stShadow->a3_xWay[k] * xAlong - _a4_xSphere[k];

            xDistance += xPart * xPart;
        }
        if ( !(_a4_xSphere[3] > 0.0f) || xDistance < xReach * xReach )
        {
            ulShadows |= 1u << i;
        }
    }
    return ulShadows;
}

/* a bit for each shadow the object's actor throws */
uint32_t GLM_fn_ulShadowsOf(const SCT_tdstSceneObject *_p_stObject)
{
    uint32_t ulShadows = 0;
    long i;

    for ( i = 0 ; i < GLM_gs_lNbShadows && _p_stObject->hOwner != NULL ; i++ )
    {
        ulShadows |= GLM_gs_a_hShadowOwner[i] == _p_stObject->hOwner ? 1u << i : 0u;
    }
    return ulShadows;
}

/* an element of the actor, with its record's index in the frame's buffer */
void GLM_fn_vAddShadowDraw(uint32_t _ulShadows, const GLI_tdstVKElement *_p_stElement, VkBuffer _hEndBuffer, VkDeviceSize _ulEndOffset, uint32_t _ulIndex, long _bCutOut)
{
    if ( GLM_gs_lNbShadowDraws < C_lMaxShadowDraws )
    {
        GLM_tdstShadowDraw *p_stDraw = &GLM_gs_a_stShadowDraw[GLM_gs_lNbShadowDraws++];

        p_stDraw->stElement = *_p_stElement;
        p_stDraw->hEndBuffer = _hEndBuffer;
        p_stDraw->ulEndOffset = _ulEndOffset;
        p_stDraw->ulIndex = _ulIndex;
        p_stDraw->ulShadows = _ulShadows;
        p_stDraw->bCutOut = _bCutOut;
    }
}

/*----------------------------------------------------------------------------------------*/
/* The pass                                                                                */
/*----------------------------------------------------------------------------------------*/
long GLM_fn_bMakeShadows(VkDescriptorSetLayout _hSetLayout)
{
    static const VkDynamicState a2_eDynamic[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    static const VkVertexInputAttributeDescription a3_stAttribute[3] = {
        { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 }, { 2, 0, VK_FORMAT_R32G32_SFLOAT, 24 }, { 4, 1, VK_FORMAT_R32G32B32_SFLOAT, 0 } };
    static const VkVertexInputBindingDescription a2_stBinding[2] = {
        { 0, 52, VK_VERTEX_INPUT_RATE_VERTEX }, { 1, 52, VK_VERTEX_INPUT_RATE_VERTEX } };
    static const VkExtent2D stExtent = { C_lTileSize * C_lNbTileColumns, C_lTileSize * (C_lMaxShadows / C_lNbTileColumns) };
    static const VkPushConstantRange stPush = { VK_SHADER_STAGE_VERTEX_BIT, 0, 16 * sizeof(float) };
    VkShaderModuleCreateInfo stModule;
    VkPipelineLayoutCreateInfo stLayout;
    VkPipelineShaderStageCreateInfo a2_stStage[2];
    VkPipelineVertexInputStateCreateInfo stVertexInput;
    VkPipelineInputAssemblyStateCreateInfo stAssembly;
    VkPipelineViewportStateCreateInfo stViewport;
    VkPipelineRasterizationStateCreateInfo stRaster;
    VkPipelineMultisampleStateCreateInfo stMultisample;
    VkPipelineDepthStencilStateCreateInfo stDepth;
    VkPipelineDynamicStateCreateInfo stDynamic;
    VkPipelineRenderingCreateInfo stRendering;
    VkGraphicsPipelineCreateInfo stInfo;
    VkSamplerCreateInfo stSampler;
    VkFormatProperties stFormat;
    long bMade;

    if ( GLM_gs_a2_hShadowPipeline[1] != VK_NULL_HANDLE )
    {
        return 1;
    }
    if ( !GLM_fn_bMakeImage(GLM_C_lImageShadow, C_eShadowFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, stExtent,
                            VK_SAMPLE_COUNT_1_BIT) )
    {
        return 0;
    }
    M_VK(GetPhysicalDeviceFormatProperties)(GLI_g_hVKPhysicalDevice, C_eShadowFormat, &stFormat);
    memset(&stSampler, 0, sizeof(stSampler));
    stSampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    stSampler.magFilter = stSampler.minFilter = (stFormat.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) != 0
                                                ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    stSampler.addressModeU = stSampler.addressModeV = stSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    stSampler.compareEnable = VK_TRUE;
    stSampler.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;      /* lit: nothing of the actor is nearer to the light */
    if ( M_VK(CreateSampler)(GLI_g_hVKDevice, &stSampler, NULL, &GLM_gs_hShadowSampler) != VK_SUCCESS )
    {
        return 0;
    }
    memset(&stLayout, 0, sizeof(stLayout));
    stLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    stLayout.setLayoutCount = 1;
    stLayout.pSetLayouts = &_hSetLayout;
    stLayout.pushConstantRangeCount = 1;
    stLayout.pPushConstantRanges = &stPush;
    memset(&stModule, 0, sizeof(stModule));
    stModule.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    stModule.codeSize = sizeof(GLM_gs_a_ulShadowVertex);
    stModule.pCode = GLM_gs_a_ulShadowVertex;
    memset(a2_stStage, 0, sizeof(a2_stStage));
    a2_stStage[0].sType = a2_stStage[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    a2_stStage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    a2_stStage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    a2_stStage[0].pName = a2_stStage[1].pName = "main";
    if ( M_VK(CreatePipelineLayout)(GLI_g_hVKDevice, &stLayout, NULL, &GLM_gs_hShadowLayout) != VK_SUCCESS
         || M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stModule, NULL, &a2_stStage[0].module) != VK_SUCCESS )
    {
        return 0;
    }
    stModule.codeSize = sizeof(GLM_gs_a_ulShadowFragment);
    stModule.pCode = GLM_gs_a_ulShadowFragment;
    if ( M_VK(CreateShaderModule)(GLI_g_hVKDevice, &stModule, NULL, &a2_stStage[1].module) != VK_SUCCESS )
    {
        M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[0].module, NULL);
        return 0;
    }
    memset(&stVertexInput, 0, sizeof(stVertexInput));
    stVertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    stVertexInput.vertexBindingDescriptionCount = 2;
    stVertexInput.pVertexBindingDescriptions = a2_stBinding;
    stVertexInput.vertexAttributeDescriptionCount = 3;
    stVertexInput.pVertexAttributeDescriptions = a3_stAttribute;
    memset(&stAssembly, 0, sizeof(stAssembly));
    stAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    stAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    memset(&stViewport, 0, sizeof(stViewport));
    stViewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    stViewport.viewportCount = stViewport.scissorCount = 1;
    memset(&stRaster, 0, sizeof(stRaster));
    stRaster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    stRaster.polygonMode = VK_POLYGON_MODE_FILL;
    stRaster.cullMode = VK_CULL_MODE_NONE;      /* many parts are open */
    stRaster.lineWidth = 1.0f;
    memset(&stMultisample, 0, sizeof(stMultisample));
    stMultisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    stMultisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    stDepth.depthTestEnable = stDepth.depthWriteEnable = VK_TRUE;
    stDepth.depthCompareOp = VK_COMPARE_OP_LESS;
    memset(&stDynamic, 0, sizeof(stDynamic));
    stDynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    stDynamic.dynamicStateCount = 2;
    stDynamic.pDynamicStates = a2_eDynamic;
    memset(&stRendering, 0, sizeof(stRendering));
    stRendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    stRendering.depthAttachmentFormat = C_eShadowFormat;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    stInfo.pNext = &stRendering;
    stInfo.stageCount = 1;
    stInfo.pStages = a2_stStage;
    stInfo.pVertexInputState = &stVertexInput;
    stInfo.pInputAssemblyState = &stAssembly;
    stInfo.pViewportState = &stViewport;
    stInfo.pRasterizationState = &stRaster;
    stInfo.pMultisampleState = &stMultisample;
    stInfo.pDepthStencilState = &stDepth;
    stInfo.pDynamicState = &stDynamic;
    stInfo.layout = GLM_gs_hShadowLayout;
    bMade = M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &GLM_gs_a2_hShadowPipeline[0]) == VK_SUCCESS;
    stInfo.stageCount = 2;
    bMade = bMade && M_VK(CreateGraphicsPipelines)(GLI_g_hVKDevice, VK_NULL_HANDLE, 1, &stInfo, NULL, &GLM_gs_a2_hShadowPipeline[1]) == VK_SUCCESS;
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[0].module, NULL);
    M_VK(DestroyShaderModule)(GLI_g_hVKDevice, a2_stStage[1].module, NULL);
    return bMade;
}

void GLM_fn_vRecordShadows(VkCommandBuffer _hCommands, VkDescriptorSet _hSet)
{
    VkRenderingAttachmentInfo stDepth;
    VkRenderingInfo stInfo;
    long lDraw, lShadow, lPipeline = -1;

    memset(&stDepth, 0, sizeof(stDepth));
    stDepth.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    stDepth.imageView = GLM_fn_hGetView(GLM_C_lImageShadow);
    stDepth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    stDepth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    stDepth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    stDepth.clearValue.depthStencil.depth = 1.0f;
    memset(&stInfo, 0, sizeof(stInfo));
    stInfo.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    stInfo.renderArea.extent.width = C_lTileSize * C_lNbTileColumns;
    stInfo.renderArea.extent.height = C_lTileSize * (C_lMaxShadows / C_lNbTileColumns);
    stInfo.layerCount = 1;
    stInfo.pDepthAttachment = &stDepth;
    M_VK(CmdBeginRendering)(_hCommands, &stInfo);
    M_VK(CmdBindDescriptorSets)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_hShadowLayout, 0, 1, &_hSet, 0, NULL);
    for ( lShadow = 0 ; lShadow < GLM_gs_lNbShadows ; lShadow++ )
    {
        VkViewport stViewport;
        VkRect2D stTile;

        stTile.offset.x = (int32_t)(lShadow % C_lNbTileColumns * C_lTileSize);
        stTile.offset.y = (int32_t)(lShadow / C_lNbTileColumns * C_lTileSize);
        stTile.extent.width = stTile.extent.height = C_lTileSize;
        memset(&stViewport, 0, sizeof(stViewport));
        stViewport.x = (float)stTile.offset.x;
        stViewport.y = (float)stTile.offset.y;
        stViewport.width = stViewport.height = (float)C_lTileSize;
        stViewport.maxDepth = 1.0f;
        M_VK(CmdSetViewport)(_hCommands, 0, 1, &stViewport);
        M_VK(CmdSetScissor)(_hCommands, 0, 1, &stTile);
        M_VK(CmdPushConstants)(_hCommands, GLM_gs_hShadowLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(GLM_gs_a_stShadow[0].a16_xTile),
                               GLM_gs_a_stShadow[lShadow].a16_xTile);
        for ( lDraw = 0 ; lDraw < GLM_gs_lNbShadowDraws ; lDraw++ )
        {
            const GLM_tdstShadowDraw *p_stDraw = &GLM_gs_a_stShadowDraw[lDraw];
            VkBuffer a2_hBuffer[2];
            VkDeviceSize a2_ulOffset[2];

            if ( !(p_stDraw->ulShadows & (1u << lShadow)) )
            {
                continue;
            }
            if ( lPipeline != p_stDraw->bCutOut )
            {
                lPipeline = p_stDraw->bCutOut;
                M_VK(CmdBindPipeline)(_hCommands, VK_PIPELINE_BIND_POINT_GRAPHICS, GLM_gs_a2_hShadowPipeline[lPipeline]);
            }
            a2_hBuffer[0] = p_stDraw->stElement.hBuffer;
            a2_hBuffer[1] = p_stDraw->hEndBuffer;
            a2_ulOffset[0] = p_stDraw->stElement.ulVertexOffset;
            a2_ulOffset[1] = p_stDraw->ulEndOffset;
            M_VK(CmdBindVertexBuffers)(_hCommands, 0, 2, a2_hBuffer, a2_ulOffset);
            M_VK(CmdBindIndexBuffer)(_hCommands, p_stDraw->stElement.hBuffer, p_stDraw->stElement.ulIndexOffset, VK_INDEX_TYPE_UINT16);
            M_VK(CmdDrawIndexed)(_hCommands, p_stDraw->stElement.ulNbIndices, 1, 0, 0, p_stDraw->ulIndex);
        }
    }
    M_VK(CmdEndRendering)(_hCommands);
}

void GLM_fn_vCloseShadows(void)
{
    M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_a2_hShadowPipeline[0], NULL);
    M_VK(DestroyPipeline)(GLI_g_hVKDevice, GLM_gs_a2_hShadowPipeline[1], NULL);
    M_VK(DestroyPipelineLayout)(GLI_g_hVKDevice, GLM_gs_hShadowLayout, NULL);
    M_VK(DestroySampler)(GLI_g_hVKDevice, GLM_gs_hShadowSampler, NULL);
    GLM_gs_a2_hShadowPipeline[0] = GLM_gs_a2_hShadowPipeline[1] = VK_NULL_HANDLE;
    GLM_gs_hShadowLayout = VK_NULL_HANDLE;
    GLM_gs_hShadowSampler = VK_NULL_HANDLE;
}
