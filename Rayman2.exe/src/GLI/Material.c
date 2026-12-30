#include "GLI/Material.h"
#include "GLI.h"
#include "GLI/mater_st.h"
#include "GLI/GLI_Defn.h"
#include "GLI/Texture.h"
#include "MTH/MTH_flt.h"
#include "GEO/GeoMem.h"

/* 0x503D5C */
MTH_tdxReal gs_fCoefOfMultiplicationForScolledTextures;
MTH_tdxReal gs_fCoefOfMultiplicationForAnimatedTexture = MTH_C_ZERO;
unsigned long  gs_lActualRefreshNumberForScolledTextures = 0;
#define GLI_g_ulDefaultHandle70     (MTH_M_ulInterpretFloatAsLong(gs_fCoefOfMultiplicationForAnimatedTexture))

#include "GLI/light.h"

/* 0x00424bd0 */
void __cdecl GLI_xSetMaterialType( ACP_tdxHandleOfMaterial hMaterial, unsigned long xMType )
{
    hMaterial->xMaterialType = xMType;
}

void __cdecl GLI_xGetMaterialType( ACP_tdxHandleOfMaterial hMaterial, unsigned long *xMType )
{
    *xMType = hMaterial->xMaterialType;
}

#include "GLI/Specif/PC_DevInfo.h"

unsigned char g_bHasTextureAnimationFinished = 0;		/* 0x004A7270 */
unsigned char g_bTakeCareOfAnimationCoordination = 0;	/* 0x004A7274 */
unsigned char g_bOneShotAnim = 0;					/* 0x004A7278 */
float         g_BaseTimeForParticleAnimation;		/* 0x00503D60 */
struct tdstEngineObject_ *g_AlphabetCharacterPointer = NULL;

#include "GAM/PlayAnim.h"
#include "GEO.h"
#include "PO/POStruc.h"
#include "GLI/VisuS_st.h"

#include "GLI/Object.h"

void __cdecl GLI_xCreateMaterial( ACP_tdxHandleOfMaterial *hMaterial )
{

	GEO_M_CPAMalloc( *hMaterial, GLI_tdstMaterial*, sizeof(GLI_tdstMaterial), E_uwGEONotEnoughtMemory );

    (*hMaterial)->stAmbient.xR = MTH_C_ZERO;
    (*hMaterial)->stAmbient.xG = MTH_M_xConstFloatToReal(0.1f);
    (*hMaterial)->stAmbient.xB = MTH_M_xConstFloatToReal(0.1f);

    (*hMaterial)->stDiffuse.xR = MTH_M_xConstFloatToReal(0.8f);
    (*hMaterial)->stDiffuse.xG = MTH_M_xConstFloatToReal(0.8f);
    (*hMaterial)->stDiffuse.xB = MTH_M_xConstFloatToReal(0.8f);

    (*hMaterial)->stColor.xR = MTH_C_ONE;
    (*hMaterial)->stColor.xG = MTH_C_ZERO;
    (*hMaterial)->stColor.xB = MTH_C_ONE;

    (*hMaterial)->p_stTexture = NULL;
    (*hMaterial)->xMaterialType = 0xFFFFFFFF;
    (*hMaterial)->lIncrementIsEnable = 0;

    (*hMaterial)->p_stFistAnimatedTExtureNode = NULL;
    (*hMaterial)->p_stActualAnimatedTExtureNode = NULL;
    (*hMaterial)->lNumberOfDisplayNode = 0;
    MTH_M_ulInterpretFloatAsLong((*hMaterial)->xActualDisplayTimeSinceStartOfLastTexture) = GLI_g_ulDefaultHandle70;
    (*hMaterial)->dwActualRefreshNumber = gs_lActualRefreshNumberForScolledTextures;

    GLI_vUnLockAnimatedTexture(*hMaterial);
}

/* 0x00424770 */
void __cdecl GLI_xDuplicateMaterial( ACP_tdxHandleOfMaterial *p_hDest, ACP_tdxHandleOfMaterial hSource )
{
    GEO_tdstColor            stColor;
    long                     lSpecularExponent;
    struct GLI_tdstTexture_ *p_stTexture;
    unsigned long            xMType;

    GLI_xCreateMaterial(p_hDest);

    **p_hDest = *hSource;

    GLI_xGetMaterialAmbientCoef(hSource, &stColor);       GLI_xSetMaterialAmbientCoef(*p_hDest, &stColor);
    GLI_xGetMaterialDiffuseCoef(hSource, &stColor);       GLI_xSetMaterialDiffuseCoef(*p_hDest, &stColor);
    GLI_xGetMaterialColor(hSource, &stColor);             GLI_xSetMaterialColor(*p_hDest, &stColor);
    GLI_xGetMaterialTexture(hSource, &p_stTexture);       GLI_xSetMaterialTexture(*p_hDest, p_stTexture);
    GLI_xGetMaterialType(hSource, &xMType);   /* 0x426F50 */
    GLI_xSetMaterialType(*p_hDest, xMType);   /* 0x426F40 */
    GLI_xGetMaterialSpecularCoef(hSource, &lSpecularExponent, &stColor);
    GLI_xSetMaterialSpecularCoef(*p_hDest, lSpecularExponent, &stColor);
}

/* 0x00424860 */
void __cdecl GLI_xSetMaterialAmbientCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor )
{
	hMaterial->stAmbient = *p_stColor;
}

/* 0x00424890 */
void __cdecl GLI_xGetMaterialAmbientCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor )
{
	*p_stColor = hMaterial->stAmbient;
}

/* 0x004248c0 */
void __cdecl GLI_xSetMaterialColor( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor )
{
	hMaterial->stColor = *p_stColor;
}

/* 0x004248f0 */
void __cdecl GLI_xGetMaterialColor( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor )
{
	*p_stColor = hMaterial->stColor;
}

/* 0x00424920 */
void __cdecl GLI_xSetMaterialDiffuseCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor )
{
	hMaterial->stDiffuse = *p_stColor;
}

/* 0x00424950 */
void __cdecl GLI_xGetMaterialDiffuseCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor )
{
	*p_stColor = hMaterial->stDiffuse;
}

/* 0x00424980 */
void __cdecl GLI_xSetMaterialSpecularCoef( ACP_tdxHandleOfMaterial hMaterial, long lSpecularExponent, struct GEO_tdstColor_ *p_stColor )
{
	hMaterial->stSpecular = *p_stColor;
	hMaterial->lSpecularExponent = lSpecularExponent;
}

/* 0x004249b0 */
void __cdecl GLI_xGetMaterialSpecularCoef( ACP_tdxHandleOfMaterial hMaterial, long *p_lSpecularExponent, struct GEO_tdstColor_ *p_stColor )
{
	*p_stColor = hMaterial->stSpecular;
	*p_lSpecularExponent = hMaterial->lSpecularExponent;
}

/* 0x004249e0 */
void __cdecl GLI_vSetMaterialAsChromed ( ACP_tdxHandleOfMaterial hMaterial , long bChromed )
{
    if (bChromed != 0) {
        hMaterial->xMaterialType &= (GLI_C_lAllIsEnable - GLI_C_lIsNotChromed);
    } else {
        hMaterial->xMaterialType |= GLI_C_lIsNotChromed;
    }
}

void __cdecl GLI_xSetMaterialTexture( ACP_tdxHandleOfMaterial hMaterial, struct GLI_tdstTexture_ *p_stTexture )
{
    hMaterial->p_stTexture = p_stTexture;
    if (p_stTexture != NULL) {

        if (*(unsigned char *)&p_stTexture->ulTextureCaps & GLI_C_lAlphaTexture)
            hMaterial->xMaterialType &= ~GLI_C_lIsTestingBackface;
        if (*(unsigned char *)&p_stTexture->ulTextureCaps & GLI_C_lNoZBufferWriteTexture)
            hMaterial->xMaterialType &= ~GLI_C_lIsWriteZBuffer;
        else
            hMaterial->xMaterialType |= GLI_C_lIsWriteZBuffer;
    }
    else
        hMaterial->xMaterialType |= GLI_C_lIsWriteZBuffer;
}

/* 0x00424a40 */
void __cdecl GLI_xGetMaterialTexture( ACP_tdxHandleOfMaterial hMaterial, struct GLI_tdstTexture_ **p_stTexture )
{

    *p_stTexture = hMaterial->p_stTexture;
}

void __cdecl GLI_xSetMaterialTextureScrollingCoef( ACP_tdxHandleOfMaterial hMaterial , long lNumberOfTexture , long bSwitch , MTH_tdxReal fUSpeed , MTH_tdxReal fVSpeed )
{
    hMaterial->fAddU = hMaterial->fConstantAddU = fUSpeed ;
    hMaterial->fAddV = hMaterial->fConstantAddV = fVSpeed ;
    hMaterial->lIncrementIsEnable = bSwitch ;

    if ((MTH_M_bEqual(fUSpeed, MTH_C_ZERO)) && (MTH_M_bEqual(fVSpeed, MTH_C_ZERO)))
        hMaterial->lIncrementIsEnable = 0;
}

void __cdecl GLI_xSetMaterialTextureDecalage( ACP_tdxHandleOfMaterial hMaterial , long lNumberOfTexture , long bSwitch , MTH_tdxReal fUSpeed , MTH_tdxReal fVSpeed )
{
    hMaterial->fAddU = fUSpeed ;
    hMaterial->fAddV = fVSpeed ;
    hMaterial->lIncrementIsEnable = bSwitch ;
    if ((MTH_M_bEqual(hMaterial->fAddU, MTH_C_ZERO)) && (MTH_M_bEqual(hMaterial->fAddV, MTH_C_ZERO)))
        hMaterial->lIncrementIsEnable = 0;
}

void __cdecl GLI_xGetMaterialTextureScrollingCoef( ACP_tdxHandleOfMaterial hMaterial , long lNumberOfTexture , long *p_bSwitch , MTH_tdxReal *p_fUSpeed , MTH_tdxReal *p_fVSpeed )
{
    *p_fUSpeed = hMaterial->fConstantAddU ;
    *p_fVSpeed = hMaterial->fConstantAddV ;
    *p_bSwitch = hMaterial->lIncrementIsEnable;
}

/* 0x00424B10 */
void __cdecl GLI_xSetMaterialTextureScrollingOnOff( ACP_tdxHandleOfMaterial hMaterial,long bSwitch)
{
	if( bSwitch && (MTH_M_bEqual(hMaterial->fConstantAddU, MTH_C_ZERO)) && (MTH_M_bEqual(hMaterial->fConstantAddV, MTH_C_ZERO)) )
		return;
	hMaterial->lIncrementIsEnable = bSwitch ;
}

/* 0x00424b40 */
long __cdecl GLI_lGetMaterialNumberOfAnimatedTexture( ACP_tdxHandleOfMaterial hMaterial )
{
    return hMaterial->lNumberOfDisplayNode;
}

/* 0x00424b50 */
long __cdecl GLI_lGetCurrentAnimatedTextureNumber( ACP_tdxHandleOfMaterial hMaterial )
{
    GLI_tdstAnimatedTextureNode *p_Node;
    long lNumber = 1;

    p_Node = hMaterial->p_stFistAnimatedTExtureNode;
    while (p_Node != hMaterial->p_stActualAnimatedTExtureNode)
    {
        lNumber ++;
        p_Node = p_Node->p_stNextDisplayNode ;
    }
    if (p_Node == hMaterial->p_stActualAnimatedTExtureNode)
        return lNumber;
    else
        return 0;
}

/* 0x00424b80 */
void __cdecl GLI_vSetCurrentAnimatedTextureNumber( ACP_tdxHandleOfMaterial hMaterial, long lTextureNumber )
{
    GLI_tdstAnimatedTextureNode *p_Node;
    long lNumber=1;

    p_Node = hMaterial->p_stFistAnimatedTExtureNode;
    while ((p_Node != NULL) && (lNumber != lTextureNumber))
    {
        lNumber++;
        p_Node = p_Node->p_stNextDisplayNode;
    }
    hMaterial->p_stActualAnimatedTExtureNode = (p_Node == NULL) ? hMaterial->p_stFistAnimatedTExtureNode : p_Node;
}

/* 0x00424bb0 */
void __cdecl GLI_vLockAnimatedTexture(ACP_tdxHandleOfMaterial _hMaterial)
{
    _hMaterial->xIsLocked=TRUE;
}

/* 0x00424bc0 */
void __cdecl GLI_vUnLockAnimatedTexture(ACP_tdxHandleOfMaterial _hMaterial)
{
    _hMaterial->xIsLocked=FALSE;
}

void __cdecl GLI_vRefreshAllCyclingTextures(MTH_tdxReal fCoefOfMultiplication)
{
	gs_fCoefOfMultiplicationForScolledTextures = fCoefOfMultiplication;
	gs_fCoefOfMultiplicationForAnimatedTexture = MTH_M_xAdd(gs_fCoefOfMultiplicationForAnimatedTexture, fCoefOfMultiplication);
	gs_lActualRefreshNumberForScolledTextures++;
}

void __cdecl GLI_xRefreshAnimatedTexture( ACP_tdxHandleOfMaterial hMaterial )
{
    if (hMaterial->p_stTexture)
    {
        if (hMaterial->lIncrementIsEnable)
        {
            hMaterial->p_stTexture->lIncrementIsEnable = 1;
            if (hMaterial->lIncrementIsEnable == 1 && hMaterial->dwActualRefreshNumber != gs_lActualRefreshNumberForScolledTextures)
            {
                hMaterial->fAddU += hMaterial->fConstantAddU * gs_fCoefOfMultiplicationForScolledTextures;
                hMaterial->fAddV += hMaterial->fConstantAddV * gs_fCoefOfMultiplicationForScolledTextures;

                if (hMaterial->fAddU >= 0.0f)
                    hMaterial->fAddU = hMaterial->fAddU - (float)(long)hMaterial->fAddU;
                else
                    hMaterial->fAddU = -(-hMaterial->fAddU - (float)(long)-hMaterial->fAddU);
                if (hMaterial->fAddV >= 0.0f)
                    hMaterial->fAddV = hMaterial->fAddV - (float)(long)hMaterial->fAddV;
                else
                    hMaterial->fAddV = -(-hMaterial->fAddV - (float)(long)-hMaterial->fAddV);
            }
            hMaterial->p_stTexture->xAddU = hMaterial->fAddU;
            hMaterial->p_stTexture->xAddV = hMaterial->fAddV;
        }
        else
            hMaterial->p_stTexture->lIncrementIsEnable = 0;

        if (hMaterial->lNumberOfDisplayNode > 1 && !hMaterial->xIsLocked && hMaterial->dwActualRefreshNumber != gs_lActualRefreshNumberForScolledTextures)
        {
            unsigned long ulSavedMaterialType;
            float         xDisplayTime;

            g_bHasTextureAnimationFinished = 0;
            if (g_bTakeCareOfAnimationCoordination)
            {
                hMaterial->p_stActualAnimatedTExtureNode = hMaterial->p_stFistAnimatedTExtureNode;
                xDisplayTime = hMaterial->p_stActualAnimatedTExtureNode->xDisplayTime * GLI_g_stCaps.xRefreshRate;
                while (gs_fCoefOfMultiplicationForAnimatedTexture - g_BaseTimeForParticleAnimation > xDisplayTime)
                {
                    g_BaseTimeForParticleAnimation += xDisplayTime;
                    if (hMaterial->p_stActualAnimatedTExtureNode->p_stNextDisplayNode)
                        hMaterial->p_stActualAnimatedTExtureNode = hMaterial->p_stActualAnimatedTExtureNode->p_stNextDisplayNode;
                    else
                    {
                        if (g_bOneShotAnim)
                            g_bHasTextureAnimationFinished = 1;
                        else
                            hMaterial->p_stActualAnimatedTExtureNode = hMaterial->p_stFistAnimatedTExtureNode;
                        break;
                    }
                    xDisplayTime = hMaterial->p_stActualAnimatedTExtureNode->xDisplayTime * GLI_g_stCaps.xRefreshRate;
                }
            }
            else if (MTH_M_bGreaterZero(hMaterial->p_stActualAnimatedTExtureNode->xDisplayTime))
            {
                xDisplayTime = hMaterial->p_stActualAnimatedTExtureNode->xDisplayTime * GLI_g_stCaps.xRefreshRate;
                while (gs_fCoefOfMultiplicationForAnimatedTexture - hMaterial->xActualDisplayTimeSinceStartOfLastTexture > xDisplayTime)
                {
                    hMaterial->xActualDisplayTimeSinceStartOfLastTexture += xDisplayTime;
                    if (hMaterial->p_stActualAnimatedTExtureNode->p_stNextDisplayNode)
                        hMaterial->p_stActualAnimatedTExtureNode = hMaterial->p_stActualAnimatedTExtureNode->p_stNextDisplayNode;
                    else
                        hMaterial->p_stActualAnimatedTExtureNode = hMaterial->p_stFistAnimatedTExtureNode;
                    xDisplayTime = hMaterial->p_stActualAnimatedTExtureNode->xDisplayTime * GLI_g_stCaps.xRefreshRate;
                }
            }

            if (hMaterial->p_stActualAnimatedTExtureNode->p_stTexture && hMaterial->p_stTexture)
            {
                hMaterial->p_stActualAnimatedTExtureNode->p_stTexture->xAddU = hMaterial->p_stTexture->xAddU;
                hMaterial->p_stActualAnimatedTExtureNode->p_stTexture->xAddV = hMaterial->p_stTexture->xAddV;
                hMaterial->p_stActualAnimatedTExtureNode->p_stTexture->lIncrementIsEnable = hMaterial->p_stTexture->lIncrementIsEnable;
            }

            GLI_xGetMaterialType(hMaterial, &ulSavedMaterialType);
            GLI_xSetMaterialTexture(hMaterial, hMaterial->p_stActualAnimatedTExtureNode->p_stTexture);
            GLI_xSetMaterialType(hMaterial, ulSavedMaterialType);
        }
    }
    if (!g_bTakeCareOfAnimationCoordination)
        hMaterial->dwActualRefreshNumber = gs_lActualRefreshNumberForScolledTextures;
}

/* 0x00424E90 */
void *__cdecl GLI_pGetVisualMaterialForLetter(int c)
{
    PO_tdstPhysicalObject *Po;
    tdxHandleToObjectsTablesList d_stObjectsTable;
    MS_tdxHandleTo3dData p3d;
    GEO_tdstGeometricObject *pObj;

    if (g_AlphabetCharacterPointer)
    {
        p3d = g_AlphabetCharacterPointer->h_3dData;
        d_stObjectsTable = p3d->h_CurrentObjectsTable;
        if (c <= d_stObjectsTable->wNumberOfElement)
        {
            Po = (PO_tdstPhysicalObject *)(d_stObjectsTable->d_stObjectsTable[c].h_Target);
            if (Po)
            {
                pObj = Po->_hVisualSet->d_p_stLodDefinitions[0];
                if (pObj && pObj->xNbElements == 1
                    && pObj->d_xListOfElementsTypes[0] == GEO_C_xElementIndexedTriangles)
                    return ((GEO_tdstElementIndexedTriangles *)pObj->d_stListOfElements[0])->hMaterial->hVisualMaterial;
            }
        }
    }
    return NULL;
}
