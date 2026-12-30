/*
 =======================================================================================
  Name        : MatScene.c
  Description : The material an element is drawn with, for the scene feed (GLI/MatScene.h)
 =======================================================================================
 */

#include "GLI/MatScene.h"
#include "GLI.h"
#include "GLI/GLI_Defn.h"
#include "GLI/Init_Gli.h"
#include "GLI/Texture.h"
#include "GLI/Specif/PC_DevInfo.h"
#include "GLI/Specif/textu_st.h"
#include "GLI/hwdrv_st.h"
#include "MTH/MTH_flt.h"
#include <string.h>

/* the driver's names (GliDX6vf/GLI_DX6Constants.h) */
#define GLI_C_lSceneTexColourKey    0x00000002ul
#define GLI_C_lSceneTexAlpha        0x00000008ul
#define GLI_C_lSceneTexFiltered     0x00000010ul
#define GLI_C_lSceneTexAdditive     0x00000020ul
#define GLI_C_lSceneTexAlphaTest    0x00000100ul
#define GLI_C_lSceneMaskZTest       0x40000000l
#define GLI_C_xSceneMinOpacity      0.98f       /* drawn blended below it */

extern struct GLI_tdstMaterial_ *gs_hDefaultMaterial;
extern MTH_tdxReal gs_fCoefOfMultiplicationForScolledTextures;
extern MTH_tdxReal gs_fCoefOfMultiplicationForAnimatedTexture;
extern unsigned long gs_lActualRefreshNumberForScolledTextures;

/* a scrolled coordinate stays between -1 and 1 */
static MTH_tdxReal GLI_fn_xSceneScroll(MTH_tdxReal _xAdd)
{
    if (_xAdd >= 0.0f)
        return _xAdd - (float)(long)_xAdd;
    return -(-_xAdd - (float)(long)-_xAdd);
}

/* What GLI_xRefreshAnimatedTexture would show if the material were drawn now: a material moves on
   with its first draw of a step only */
static void GLI_fn_vGetSceneTexture(GLI_tdstSceneMaterial *_p_stScene, const GLI_tdstMaterial *_p_stMaterial)
{
    long bMoves = _p_stMaterial->dwActualRefreshNumber != gs_lActualRefreshNumberForScolledTextures;

    _p_stScene->p_stTexture = _p_stMaterial->p_stTexture;
    if (_p_stMaterial->p_stTexture == NULL)
        return;
    if (_p_stMaterial->lIncrementIsEnable)
    {
        _p_stScene->a2_xAddUV[0] = _p_stMaterial->fAddU;
        _p_stScene->a2_xAddUV[1] = _p_stMaterial->fAddV;
        if (_p_stMaterial->lIncrementIsEnable == 1 && bMoves)
        {
            _p_stScene->a2_xAddUV[0] = GLI_fn_xSceneScroll(_p_stMaterial->fAddU + _p_stMaterial->fConstantAddU * gs_fCoefOfMultiplicationForScolledTextures);
            _p_stScene->a2_xAddUV[1] = GLI_fn_xSceneScroll(_p_stMaterial->fAddV + _p_stMaterial->fConstantAddV * gs_fCoefOfMultiplicationForScolledTextures);
        }
    }
    if (_p_stMaterial->lNumberOfDisplayNode > 1 && !_p_stMaterial->xIsLocked && bMoves)
    {
        const GLI_tdstAnimatedTextureNode *p_stNode = _p_stMaterial->p_stActualAnimatedTExtureNode;
        MTH_tdxReal xShownSince = _p_stMaterial->xActualDisplayTimeSinceStartOfLastTexture;
        MTH_tdxReal xDisplayTime = p_stNode->xDisplayTime * GLI_g_stCaps.xRefreshRate;

        if (MTH_M_bGreaterZero(p_stNode->xDisplayTime))
        {
            while (gs_fCoefOfMultiplicationForAnimatedTexture - xShownSince > xDisplayTime)
            {
                xShownSince += xDisplayTime;
                p_stNode = p_stNode->p_stNextDisplayNode != NULL ? p_stNode->p_stNextDisplayNode : _p_stMaterial->p_stFistAnimatedTExtureNode;
                xDisplayTime = p_stNode->xDisplayTime * GLI_g_stCaps.xRefreshRate;
            }
        }
        _p_stScene->p_stTexture = p_stNode->p_stTexture;
    }
}

void GLI_fn_vGetSceneMaterial(GLI_tdstSceneMaterial *_p_stScene, ACP_tdxHandleOfMaterial _hMaterial, long _lDrawMask, MTH_tdxReal _xAlpha)
{
    unsigned long ulCaps = 0;
    long          lMask;

    memset(_p_stScene, 0, sizeof(*_p_stScene));
    _p_stScene->a2_xScaleUV[0] = _p_stScene->a2_xScaleUV[1] = 1.0f;
    /* GLI_vSetGlobalAlpha */
    _p_stScene->xOpacity = _xAlpha * (1.0f / 255.0f);
    if (_p_stScene->xOpacity > 1.0f)
        _p_stScene->xOpacity = 1.0f;
    if (_p_stScene->xOpacity < 0.0f)
        _p_stScene->xOpacity = 0.0f;
    if (!(_lDrawMask & GLI_C_lIsNotForceDefaultMaterial) || _hMaterial == NULL)
        _hMaterial = gs_hDefaultMaterial;
    _p_stScene->hMaterial = _hMaterial;
    _p_stScene->stAmbient = _hMaterial->stAmbient;
    _p_stScene->stDiffuse = _hMaterial->stDiffuse;
    lMask = _lDrawMask & (long)_hMaterial->xMaterialType;

    GLI_fn_vGetSceneTexture(_p_stScene, _hMaterial);
    if (_p_stScene->p_stTexture != NULL && !_p_stScene->p_stTexture->bIsAvailable)
        _p_stScene->p_stTexture = NULL;
    if (_p_stScene->p_stTexture != NULL)
    {
        ulCaps = _p_stScene->p_stTexture->ulTextureCaps;
        if (_p_stScene->p_stTexture->ucCyclingMode & 4)
            _p_stScene->a2_xScaleUV[0] = 0.5f;
        if (_p_stScene->p_stTexture->ucCyclingMode & 8)
        {
            _p_stScene->a2_xAddUV[1] += 1.0f;   /* GLI_PL_ScaleV */
            _p_stScene->a2_xScaleUV[1] = 0.5f;
        }
    }

    /* GLI_DRV_vDoOpaqueTextureSelection */
    if ((ulCaps & (GLI_C_lSceneTexAlpha | GLI_C_lSceneTexFiltered | GLI_C_lSceneTexAdditive))
     || (!(lMask & GLI_C_lIsNotGrided) && _p_stScene->xOpacity < GLI_C_xSceneMinOpacity))
    {
        _p_stScene->ulFlags |= GLI_C_ulSceneBlended;
        if (_p_stScene->p_stTexture != NULL && !(ulCaps & GLI_C_lSceneTexAlpha))
            _p_stScene->ulFlags |= GLI_C_ulSceneNoFog;
    }
    if (ulCaps & GLI_C_lSceneTexAdditive)
        _p_stScene->ulFlags |= GLI_C_ulSceneAdditive | GLI_C_ulSceneNoFog;
    if (ulCaps & GLI_C_lSceneTexAlphaTest)
        _p_stScene->ulFlags |= GLI_C_ulSceneAlphaTest;
    if (ulCaps & GLI_C_lSceneTexColourKey)
        _p_stScene->ulFlags |= GLI_C_ulSceneColourKey;
    if (!(lMask & GLI_C_lIsWriteZBuffer))
        _p_stScene->ulFlags |= GLI_C_ulSceneNoZWrite;
    if (!(lMask & GLI_C_lSceneMaskZTest))
        _p_stScene->ulFlags |= GLI_C_ulSceneNoZTest;
    if (!(_lDrawMask & GLI_C_lNotForceZSorting))
        _p_stScene->ulFlags |= GLI_C_ulSceneInFront;
    if (!(lMask & GLI_C_lIsNotChromed))
        _p_stScene->ulFlags |= GLI_C_ulSceneChrome;
    if (!(lMask & GLI_C_lNotHideWhatIsUnderWater))
        _p_stScene->ulFlags |= GLI_C_ulSceneUnderWater;

    /* GLI_vDoMaterialSelection */
    if (lMask & GLI_C_lIsNotGrided)
        _p_stScene->ulFlags |= GLI_C_ulSceneSolid;
    if (!(lMask & GLI_C_lIsNotLightAlphaSensitive))
        _p_stScene->ulFlags |= GLI_C_ulSceneAlphaOfPoints;
    else if (ulCaps & GLI_C_lSceneTexAdditive)
        _p_stScene->ulFlags |= GLI_C_ulSceneUnlit;

    /* GLI_fn_bHwSendElement */
    if (lMask & GLI_C_lIsTestingBackface)
    {
        long bPositive = (_lDrawMask & GLI_C_lIsNotDrawingInMirror) ? (lMask & GLI_C_lNotInvertBackfaces) != 0
                                                                    : (lMask & GLI_C_lNotInvertBackfaces) == 0;

        _p_stScene->lCull = bPositive ? GLI_C_lHwCullNegative : GLI_C_lHwCullPositive;
    }
}

/* as GLI_vDoMaterialSelection makes ulColorInitForSprite */
unsigned int GLI_fn_uiGetSceneSpriteColor(const GLI_tdstSceneMaterial *_p_stScene)
{
    unsigned int uiAmbient = ((unsigned int)(long)(_p_stScene->stAmbient.xR * 255.0f) & 0xff) << 16
                           | ((unsigned int)(long)(_p_stScene->stAmbient.xG * 255.0f) & 0xff) << 8
                           | ((unsigned int)(long)(_p_stScene->stAmbient.xB * 255.0f) & 0xff);
    unsigned int uiColor = 0xffffffff;

    if (!(_p_stScene->ulFlags & GLI_C_ulSceneSolid) && _p_stScene->xOpacity != 1.0f)
    {
        MTH_tdxReal xAlpha = _p_stScene->xOpacity + 49152.0f;
        unsigned int uiAlpha = MTH_M_ulInterpretFloatAsLong(xAlpha);

        uiColor = ((uiAlpha & 0x100) ? 0xff000000 : uiAlpha << 24) | uiAmbient;
    }
    if (_p_stScene->p_stTexture != NULL && (_p_stScene->p_stTexture->ulTextureCaps & GLI_C_lAAATexture))
        uiColor = (uiColor & 0xff000000) | uiAmbient;
    return uiColor;
}

void GLI_fn_vSetSceneSelectedTexture(GLI_tdstSceneMaterial *_p_stScene, const struct GLI_tdstTexture_ *_p_stTexture)
{
    long bScrolled = _p_stTexture != NULL && _p_stTexture->lIncrementIsEnable;

    _p_stScene->p_stTexture = (_p_stTexture != NULL && _p_stTexture->bIsAvailable) ? (struct GLI_tdstTexture_ *)_p_stTexture : NULL;
    _p_stScene->a2_xAddUV[0] = bScrolled ? _p_stTexture->xAddU : 0.0f;
    _p_stScene->a2_xAddUV[1] = bScrolled ? _p_stTexture->xAddV : 0.0f;
}

void GLI_fn_vGetSceneMaterialColors(const GLI_tdstSceneMaterial *_p_stScene, const GEO_tdstColor *_p_stAmbientLight, GEO_tdstColor *_p_stMul, GEO_tdstColor *_p_stAdd)
{
    MTH_tdxReal xAlpha = (_p_stScene->ulFlags & GLI_C_ulSceneSolid) ? 1.0f : _p_stScene->xOpacity * 0.5f;

    *_p_stMul = _p_stScene->stDiffuse;
    _p_stAdd->xR = _p_stAmbientLight->xR * _p_stMul->xR + _p_stScene->stAmbient.xR;
    _p_stAdd->xG = _p_stAmbientLight->xG * _p_stMul->xG + _p_stScene->stAmbient.xG;
    _p_stAdd->xB = _p_stAmbientLight->xB * _p_stMul->xB + _p_stScene->stAmbient.xB;
    _p_stAdd->xA = _p_stAmbientLight->xA * _p_stMul->xA + _p_stScene->stAmbient.xA;
    if (_p_stScene->ulFlags & GLI_C_ulSceneUnlit)
    {
        _p_stAdd->xR = _p_stAdd->xG = _p_stAdd->xB = xAlpha;
        _p_stMul->xR = _p_stMul->xG = _p_stMul->xB = 0.0f;
    }
    if ((_p_stScene->ulFlags & (GLI_C_ulSceneSolid | GLI_C_ulSceneUnlit)) || !(_p_stScene->ulFlags & GLI_C_ulSceneAlphaOfPoints))
    {
        _p_stAdd->xA = xAlpha;
        _p_stMul->xA = 0.0f;
    }
    _p_stAdd->xR = (GLI_g_xBrightness - 0.5f) + _p_stAdd->xR;
    _p_stAdd->xG = (GLI_g_xBrightness - 0.5f) + _p_stAdd->xG;
    _p_stAdd->xB = (GLI_g_xBrightness - 0.5f) + _p_stAdd->xB;
    _p_stMul->xR = (GLI_g_xBrightness - 0.5f) + _p_stMul->xR;
    _p_stMul->xG = (GLI_g_xBrightness - 0.5f) + _p_stMul->xG;
    _p_stMul->xB = (GLI_g_xBrightness - 0.5f) + _p_stMul->xB;
}
