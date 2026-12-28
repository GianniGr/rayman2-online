#ifndef RAYMAN2_GLI_MATSCENE_H
#define RAYMAN2_GLI_MATSCENE_H
/*
 =======================================================================================
  Name        : MatScene.h
  Description : The material an element is drawn with, for the scene feed (SCT/SctScene.h)

  GLI_vDoMaterialSelection and the driver's texture selection make it during the draw, in
  GLI_BIG_GLOBALS and the device's states. Here it is a value, made beside the draw: neither
  the material, its texture nor the driver is written.
 =======================================================================================
 */
#ifdef RAYMAN2_MODERN

#include "GEO.h"
#include "GLI/mater_st.h"

#define GLI_C_ulSceneBlended       0x00000001ul    /* drawn over what is behind it, sorted by depth */
#define GLI_C_ulSceneAdditive      0x00000002ul    /* its texture's colour is added, not lit */
#define GLI_C_ulSceneAlphaTest     0x00000004ul    /* the texture's holes are cut out */
#define GLI_C_ulSceneColourKey     0x00000008ul
#define GLI_C_ulSceneNoFog         0x00000010ul
#define GLI_C_ulSceneNoZWrite      0x00000020ul
#define GLI_C_ulSceneNoZTest       0x00000040ul    /* over all drawn before */
#define GLI_C_ulSceneInFront       0x00000080ul    /* its depth a little nearer (GLI_C_lNotForceZSorting not set) */
#define GLI_C_ulSceneChrome        0x00000100ul    /* its texture coordinates come from the normals in camera space */
#define GLI_C_ulSceneUnlit         0x00000200ul    /* one grey, xOpacity: no light, no start colours */
#define GLI_C_ulSceneSolid         0x00000400ul    /* xOpacity is not used */
#define GLI_C_ulSceneAlphaOfPoints 0x00000800ul    /* alpha from the points' colours, xOpacity is not used */
#define GLI_C_ulSceneUnderWater    0x00001000ul    /* the water plane hides its points */

typedef struct GLI_tdstSceneMaterial_
{
    ACP_tdxHandleOfMaterial  hMaterial;     /* its stable id */
    struct GLI_tdstTexture_ *p_stTexture;   /* the one an animation shows now; NULL: none */
    MTH_tdxReal              a2_xAddUV[2];
    MTH_tdxReal              a2_xScaleUV[2];
    GEO_tdstColor            stAmbient;     /* added */
    GEO_tdstColor            stDiffuse;     /* times the light */
    MTH_tdxReal              xOpacity;      /* 0 to 1 */
    long                     lCull;         /* GLI_C_lHwCull* (GLI/hwdrv_st.h) */
    unsigned long            ulFlags;       /* GLI_C_ulScene* */
} GLI_tdstSceneMaterial;

/* The material of an element with the game's material _hMaterial (NULL: none), drawn with the
   hierarchy's draw mask _lDrawMask and the transparency _xAlpha of GLI_vSetGlobalAlpha */
void GLI_fn_vGetSceneMaterial(GLI_tdstSceneMaterial *_p_stScene, ACP_tdxHandleOfMaterial _hMaterial, long _lDrawMask, MTH_tdxReal _xAlpha);

/* The element's colour terms: a point's light and start colour * *_p_stMul + *_p_stAdd, with the
   sum of the object's ambient lights in _p_stAmbientLight */
void GLI_fn_vGetSceneMaterialColors(const GLI_tdstSceneMaterial *_p_stScene, const GEO_tdstColor *_p_stAmbientLight, GEO_tdstColor *_p_stMul, GEO_tdstColor *_p_stAdd);

/* A sprite's colour, alpha in the top byte: no light changes it */
unsigned int GLI_fn_uiGetSceneSpriteColor(const GLI_tdstSceneMaterial *_p_stScene);

/* The texture and its scrolling as GLI_vDoMaterialSelection has just chosen them, for what has an
   animation time of its own (particles) */
void GLI_fn_vSetSceneSelectedTexture(GLI_tdstSceneMaterial *_p_stScene, const struct GLI_tdstTexture_ *_p_stTexture);

#endif /* RAYMAN2_MODERN */
#endif /* RAYMAN2_GLI_MATSCENE_H */
