/*
 =======================================================================================
  Name        : WideVmt.c
  Description : level data for targets with wide pointers: the visual materials and their
                textures, built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md
                "64-bit data"; the original engine's console loader: GLI/Specif/load.c,
                fn_h_LoadVisualMaterial and fn_p_stLoadTexture)

  The console loader creates the material (GLI_xCreateMaterial) and the texture
  (GLI_xCreateTexture) and sets them from their records; the PC's image holds both, so every
  field is read at its retail offset. A material's animated textures are a chain of display
  nodes (the PC's form of the console's texture list), each node built once, in the chain's
  order. A texture's bitmap, colour table and driver parameters are the texture loader's
  (GLI_vComputeTextures, from the textures file): their slots relocate to NULL, they stay NULL.
 =======================================================================================
 */

#include <string.h>

#include "GLI.h"
#include "GLI/mater_st.h"
#include "GAM/Specif/WideLoad.h"

/* GLI_tdstMaterial, retail layout (0x78 bytes) */
#define C_xMaterialType                 0x00
#define C_ulMaterialAmbient             0x04    /* GEO_tdstColor, 0x10 */
#define C_ulMaterialDiffuse             0x14
#define C_ulMaterialSpecular            0x24
#define C_ulMaterialColor               0x34
#define C_ulMaterialSpecularExponent    0x44
#define C_ulMaterialTexture             0x48
#define C_ulMaterialAddU                0x4C
#define C_ulMaterialAddV                0x50
#define C_ulMaterialConstantAddU        0x54
#define C_ulMaterialConstantAddV        0x58
#define C_ulMaterialIncrementIsEnable   0x5C
#define C_ulMaterialActualRefreshNumber 0x60
#define C_ulMaterialFirstAnimatedNode   0x64
#define C_ulMaterialActualAnimatedNode  0x68
#define C_ulMaterialNumberOfDisplayNode 0x6C
#define C_ulMaterialActualDisplayTime   0x70
#define C_ulMaterialIsLocked            0x74

/* GLI_tdstAnimatedTextureNode, retail layout (0x0C bytes) */
#define C_ulAnimatedNodeTexture         0x00
#define C_ulAnimatedNodeDisplayTime     0x04
#define C_ulAnimatedNodeNext            0x08

/* GLI_tdstTexture, retail layout (0xC8 bytes) */
#define C_ulTextureIsAvailable          0x00
#define C_ulTextureQuality              0x04
#define C_ulTextureBitMap               0x08
#define C_ulTextureColorTable           0x0C
#define C_ulTextureSpecParam            0x10
#define C_ulTextureCaps                 0x14
#define C_ulTextureHeight               0x18
#define C_ulTextureWidth                0x1A
#define C_ulTextureRealHeight           0x1C
#define C_ulTextureRealWidth            0x1E
#define C_ulTextureAddU                 0x20
#define C_ulTextureAddV                 0x24
#define C_ulTextureIncrementIsEnable    0x28
#define C_ulTextureChromakeyColorRGBA   0x2C
#define C_ulTextureNumberOfLod          0x30
#define C_ulTextureCompressionCounter   0x34
#define C_ulTextureTypeOfCompression    0x38
#define C_ulTextureTypeOfMipMapping     0x3C
#define C_ulTextureOfSubstitution       0x40
#define C_ulTextureBilinearMode         0x44
#define C_ulTextureCyclingMode          0x45
#define C_ulTextureFileName             0x46    /* 128 characters */

static void fn_vReadColor(GEO_tdstColor *p_stColor, SNA_tdxWideAddress xAddress)
{
    p_stColor->xR = SNA_fn_fWideReadFloat(xAddress);
    p_stColor->xG = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stColor->xB = SNA_fn_fWideReadFloat(xAddress + 8);
    p_stColor->xA = SNA_fn_fWideReadFloat(xAddress + 12);
}

/* a field the texture loader sets: its slot marked as read (it relocates to NULL) */
static void fn_vSkipLoaderPointer(SNA_tdxWideAddress xField)
{
    if (SNA_fn_bWideIsSlot(xField))
        SNA_fn_xWideReadPointer(xField);
}

GLI_tdstTexture *fn_p_stLoadTexture(SNA_tdxWideAddress _xTexture)
{
    GLI_tdstTexture *p_stTexture;
    unsigned long ulChar;

    if (_xTexture == 0)
        return NULL;
    p_stTexture = (GLI_tdstTexture *)SNA_fn_p_vWideFind(_xTexture, eWideKindTexture);
    if (p_stTexture != NULL)
        return p_stTexture;
    p_stTexture = (GLI_tdstTexture *)SNA_fn_p_vWideAlloc(_xTexture, sizeof(GLI_tdstTexture));
    if (p_stTexture == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xTexture, eWideKindTexture, p_stTexture);
    p_stTexture->bIsAvailable = (int)SNA_fn_lWideReadLong(_xTexture + C_ulTextureIsAvailable);
    p_stTexture->lTextureQuality = SNA_fn_lWideReadLong(_xTexture + C_ulTextureQuality);
    /* the bitmap, the colour table and the driver's parameters: the texture loader's */
    fn_vSkipLoaderPointer(_xTexture + C_ulTextureBitMap);
    fn_vSkipLoaderPointer(_xTexture + C_ulTextureColorTable);
    fn_vSkipLoaderPointer(_xTexture + C_ulTextureSpecParam);
    p_stTexture->ulTextureCaps = SNA_fn_ulWideReadDword(_xTexture + C_ulTextureCaps);
    p_stTexture->uwHeight = SNA_fn_uwWideReadWord(_xTexture + C_ulTextureHeight);
    p_stTexture->uwWidth = SNA_fn_uwWideReadWord(_xTexture + C_ulTextureWidth);
    p_stTexture->uwRealHeight = SNA_fn_uwWideReadWord(_xTexture + C_ulTextureRealHeight);
    p_stTexture->uwRealWidth = SNA_fn_uwWideReadWord(_xTexture + C_ulTextureRealWidth);
    p_stTexture->xAddU = SNA_fn_fWideReadFloat(_xTexture + C_ulTextureAddU);
    p_stTexture->xAddV = SNA_fn_fWideReadFloat(_xTexture + C_ulTextureAddV);
    p_stTexture->lIncrementIsEnable = (int)SNA_fn_lWideReadLong(_xTexture + C_ulTextureIncrementIsEnable);
    p_stTexture->ulChromakeyColorRGBA = SNA_fn_ulWideReadDword(_xTexture + C_ulTextureChromakeyColorRGBA);
    p_stTexture->lNumberOfLod = SNA_fn_lWideReadLong(_xTexture + C_ulTextureNumberOfLod);
    p_stTexture->ulCompressionCounter = SNA_fn_ulWideReadDword(_xTexture + C_ulTextureCompressionCounter);
    p_stTexture->ulTypeOfCompression = SNA_fn_ulWideReadDword(_xTexture + C_ulTextureTypeOfCompression);
    p_stTexture->ulTypeOfMipMapping = SNA_fn_ulWideReadDword(_xTexture + C_ulTextureTypeOfMipMapping);
    p_stTexture->p_TextureOfSubstitution = fn_p_stLoadTexture(
        SNA_fn_xWideReadPointer(_xTexture + C_ulTextureOfSubstitution));
    p_stTexture->ucBilinearMode = SNA_fn_ucWideReadByte(_xTexture + C_ulTextureBilinearMode);
    p_stTexture->ucCyclingMode = SNA_fn_ucWideReadByte(_xTexture + C_ulTextureCyclingMode);
    for (ulChar = 0; ulChar < sizeof(p_stTexture->szFileName); ulChar++)
        p_stTexture->szFileName[ulChar] = (char)SNA_fn_ucWideReadByte(_xTexture + C_ulTextureFileName + ulChar);
    return p_stTexture;
}

/* a chain of display nodes from _xNode: each node built once, linked in the chain's order;
   the chain ends at NULL or at a node built before */
static GLI_tdstAnimatedTextureNode *fn_p_stLoadAnimatedTextureNode(SNA_tdxWideAddress _xNode)
{
    GLI_tdstAnimatedTextureNode *p_stFirst = NULL;
    GLI_tdstAnimatedTextureNode *p_stPrevious = NULL;
    GLI_tdstAnimatedTextureNode *p_stNode;

    while (_xNode != 0)
    {
        p_stNode = (GLI_tdstAnimatedTextureNode *)SNA_fn_p_vWideFind(_xNode, eWideKindAnimatedTextureNode);
        if (p_stNode == NULL)
        {
            p_stNode = (GLI_tdstAnimatedTextureNode *)SNA_fn_p_vWideAlloc(_xNode, sizeof(GLI_tdstAnimatedTextureNode));
            if (p_stNode == NULL)
                break;
            SNA_fn_bWideRemember(_xNode, eWideKindAnimatedTextureNode, p_stNode);
            p_stNode->p_stTexture = fn_p_stLoadTexture(SNA_fn_xWideReadPointer(_xNode + C_ulAnimatedNodeTexture));
            p_stNode->xDisplayTime = SNA_fn_fWideReadFloat(_xNode + C_ulAnimatedNodeDisplayTime);
            p_stNode->p_stNextDisplayNode = NULL;
            _xNode = SNA_fn_xWideReadPointer(_xNode + C_ulAnimatedNodeNext);
        }
        else
            _xNode = 0;
        if (p_stPrevious != NULL)
            p_stPrevious->p_stNextDisplayNode = p_stNode;
        else
            p_stFirst = p_stNode;
        p_stPrevious = p_stNode;
    }
    return p_stFirst;
}

ACP_tdxHandleOfMaterial fn_h_LoadVisualMaterial(SNA_tdxWideAddress _xVisualMaterial)
{
    ACP_tdxHandleOfMaterial hVisualMaterial;

    if (_xVisualMaterial == 0)
        return NULL;
    hVisualMaterial = (ACP_tdxHandleOfMaterial)SNA_fn_p_vWideFind(_xVisualMaterial, eWideKindVisualMaterial);
    if (hVisualMaterial != NULL)
        return hVisualMaterial;
    hVisualMaterial = (ACP_tdxHandleOfMaterial)SNA_fn_p_vWideAlloc(_xVisualMaterial, sizeof(struct GLI_tdstMaterial_));
    if (hVisualMaterial == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xVisualMaterial, eWideKindVisualMaterial, hVisualMaterial);
    hVisualMaterial->xMaterialType = SNA_fn_ulWideReadDword(_xVisualMaterial + C_xMaterialType);
    fn_vReadColor(&hVisualMaterial->stAmbient, _xVisualMaterial + C_ulMaterialAmbient);
    fn_vReadColor(&hVisualMaterial->stDiffuse, _xVisualMaterial + C_ulMaterialDiffuse);
    fn_vReadColor(&hVisualMaterial->stSpecular, _xVisualMaterial + C_ulMaterialSpecular);
    fn_vReadColor(&hVisualMaterial->stColor, _xVisualMaterial + C_ulMaterialColor);
    hVisualMaterial->lSpecularExponent = SNA_fn_lWideReadLong(_xVisualMaterial + C_ulMaterialSpecularExponent);
    hVisualMaterial->p_stTexture = fn_p_stLoadTexture(SNA_fn_xWideReadPointer(_xVisualMaterial + C_ulMaterialTexture));
    hVisualMaterial->fAddU = SNA_fn_fWideReadFloat(_xVisualMaterial + C_ulMaterialAddU);
    hVisualMaterial->fAddV = SNA_fn_fWideReadFloat(_xVisualMaterial + C_ulMaterialAddV);
    hVisualMaterial->fConstantAddU = SNA_fn_fWideReadFloat(_xVisualMaterial + C_ulMaterialConstantAddU);
    hVisualMaterial->fConstantAddV = SNA_fn_fWideReadFloat(_xVisualMaterial + C_ulMaterialConstantAddV);
    hVisualMaterial->lIncrementIsEnable = SNA_fn_lWideReadLong(_xVisualMaterial + C_ulMaterialIncrementIsEnable);
    hVisualMaterial->dwActualRefreshNumber = SNA_fn_ulWideReadDword(_xVisualMaterial + C_ulMaterialActualRefreshNumber);
    hVisualMaterial->p_stFistAnimatedTExtureNode = fn_p_stLoadAnimatedTextureNode(
        SNA_fn_xWideReadPointer(_xVisualMaterial + C_ulMaterialFirstAnimatedNode));
    hVisualMaterial->p_stActualAnimatedTExtureNode = fn_p_stLoadAnimatedTextureNode(
        SNA_fn_xWideReadPointer(_xVisualMaterial + C_ulMaterialActualAnimatedNode));
    hVisualMaterial->lNumberOfDisplayNode = SNA_fn_lWideReadLong(_xVisualMaterial + C_ulMaterialNumberOfDisplayNode);
    hVisualMaterial->xActualDisplayTimeSinceStartOfLastTexture =
        SNA_fn_fWideReadFloat(_xVisualMaterial + C_ulMaterialActualDisplayTime);
    hVisualMaterial->xIsLocked = SNA_fn_ucWideReadByte(_xVisualMaterial + C_ulMaterialIsLocked);
    return hVisualMaterial;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GLI_fn_vWideCheckVisualMaterial(void *_p_vNative, void *_p_vEngine)
{
    struct GLI_tdstMaterial_ *p_stN = (struct GLI_tdstMaterial_ *)_p_vNative;
    struct GLI_tdstMaterial_ *p_stE = (struct GLI_tdstMaterial_ *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, xMaterialType);
    GAM_M_vWideCheckValue(p_stN, p_stE, stAmbient);
    GAM_M_vWideCheckValue(p_stN, p_stE, stDiffuse);
    GAM_M_vWideCheckValue(p_stN, p_stE, stSpecular);
    GAM_M_vWideCheckValue(p_stN, p_stE, stColor);
    GAM_M_vWideCheckValue(p_stN, p_stE, lSpecularExponent);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stTexture, eWideKindTexture);
    GAM_M_vWideCheckValue(p_stN, p_stE, fAddU);
    GAM_M_vWideCheckValue(p_stN, p_stE, fAddV);
    GAM_M_vWideCheckValue(p_stN, p_stE, fConstantAddU);
    GAM_M_vWideCheckValue(p_stN, p_stE, fConstantAddV);
    GAM_M_vWideCheckValue(p_stN, p_stE, lIncrementIsEnable);
    GAM_M_vWideCheckValue(p_stN, p_stE, dwActualRefreshNumber);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stFistAnimatedTExtureNode, eWideKindAnimatedTextureNode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stActualAnimatedTExtureNode, eWideKindAnimatedTextureNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, lNumberOfDisplayNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, xActualDisplayTimeSinceStartOfLastTexture);
    GAM_M_vWideCheckValue(p_stN, p_stE, xIsLocked);
}

void GLI_fn_vWideCheckAnimatedTextureNode(void *_p_vNative, void *_p_vEngine)
{
    GLI_tdstAnimatedTextureNode *p_stN = (GLI_tdstAnimatedTextureNode *)_p_vNative;
    GLI_tdstAnimatedTextureNode *p_stE = (GLI_tdstAnimatedTextureNode *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stTexture, eWideKindTexture);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDisplayTime);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stNextDisplayNode, eWideKindAnimatedTextureNode);
}

void GLI_fn_vWideCheckTexture(void *_p_vNative, void *_p_vEngine)
{
    GLI_tdstTexture *p_stN = (GLI_tdstTexture *)_p_vNative;
    GLI_tdstTexture *p_stE = (GLI_tdstTexture *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, bIsAvailable);
    GAM_M_vWideCheckValue(p_stN, p_stE, lTextureQuality);
    GAM_M_vWideCheckDeferred(p_stE, p_vBitMap);
    GAM_M_vWideCheckDeferred(p_stE, p_vColorTable);
    GAM_M_vWideCheckDeferred(p_stE, p_stSpecParam);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulTextureCaps);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwHeight);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwWidth);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwRealHeight);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwRealWidth);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAddU);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAddV);
    GAM_M_vWideCheckValue(p_stN, p_stE, lIncrementIsEnable);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulChromakeyColorRGBA);
    GAM_M_vWideCheckValue(p_stN, p_stE, lNumberOfLod);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulCompressionCounter);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulTypeOfCompression);
    GAM_M_vWideCheckValue(p_stN, p_stE, ulTypeOfMipMapping);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_TextureOfSubstitution, eWideKindTexture);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucBilinearMode);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucCyclingMode);
    GAM_M_vWideCheckValue(p_stN, p_stE, szFileName);
}
