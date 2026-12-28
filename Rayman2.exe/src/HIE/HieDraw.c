#include "SPO.h"
#include "HIE/Specif/PC_HiePick.h"
#include "HIE/Specif/PC_HieDraw.h"
#include "HIE/HieSpObj.h"
#include "POS.h"
#include "POS/PosProto.h"
#include "MTH/MTH_flt.h"
#include "GEO.h"
#include "GEO/GeoBdVol.h"
#include "GLI/light.h"
#include "GLI.h"
#include "GLI/Specif/PC_DllInterface.h"
#include "GLI/sprite.h"
#include "GLI/watrplan.h"
#include "GLI/Object.h"
#include "PO/POProto.h"
#include "IPO/IPOFunct.h"
#include "GLI/VisuSet.h"
#include "GEO/MMGGEO.h"
#include "MMG/CpaMmg.h"
#include "ERM/CpaError.h"
#include "GEO/ErrGEO.h"
#include "GLD/GLD_Pub.h"
#include "GEO/Culling.h"
#include "GLI/Vpt3D.h"
#include "HDL/HDL.h"
#include "GLI/GLI_BigGlobals.h"
#include "SPO/HieDrw.h"
#include "SPO/HieDraw.h"
#include "GLI/GLI_Defn.h"
#include "PRF.h"
#include "SCT/SctScene.h"

POS_tdstCompletePosition *g_p_stCurrentInCamCoordsMatrix;   /* 0x00514D64 */

/* 0x004B98DC */
ACP_tdxIndex g_xFixIndex	= 0;
ACP_tdxIndex g_xFixIndexSave	= 0;

unsigned char g_ucNbRLIUse = 0;
unsigned char g_ucIndex1 = 0;
unsigned char g_ucIndex2 = 0;
float g_xPercent;

ACP_tdxBool bViewingInMirror;   /* 0x005115C9 */

#include "GAM/Actions/StdGame.h"

#include "SPO/HieExt.h"

#include "ISI/ISI_Ext.h"
#include "ISI/ISI_Func.h"
#include "ISI/Specif/PC_Func.h"

#include "GLI/VisuS_st.h"

#include "GAM.h"
#include "SPO/HieMtStk.h"

#include "GAM/Actions/MSlight.h"

#include "GAM/Actions/3dData.h"

#define SPO_M_UpdateLightsBeforeSending(_hSO,_hLight,_hVpt) \
{                                                           \
    if (HIE_fn_bGetSuperObjectExcluLight(_hSO))             \
        GLI_xSetViewportLightsOnOff(0);                     \
    _hLight=HIE_fn_hGetSuperObjectLight(_hSO);              \
    if(_hLight)                                             \
        GLI_vAddLightToViewport(_hVpt,_hLight);             \
}

#define SPO_M_UpdateLightsAfterSending(_hSO,_hLight,_hVpt)  \
{                                                           \
    if(_hLight)                                             \
    {                                                       \
        GLI_vPopLightsInViewport(_hVpt , 1);                \
    }                                                       \
    if (HIE_fn_bGetSuperObjectExcluLight(_hSO))             \
        GLI_xSetViewportLightsOnOff(1);                     \
}

POS_tdstCompletePosition *HIE_hRetrieveCurrentMatrix(void)
{
    /* the culling reads the step's matrix, not the blended one drawn */
    POS_tdstCompletePosition *p_stStepMatrix = HIE_fn_p_stGetStepCameraMatrix();

    if (p_stStepMatrix != NULL)
        return p_stStepMatrix;
    return g_p_stCurrentInCamCoordsMatrix;
}

/* 0x00426B80 */
void HIE_fn_vSendStaticWorldToViewport(GLD_tdxHandleToViewportAttributes _hVpt,
                                        HIE_tdxHandleToSuperObject _hSprObj,
                                        long _DrawMask,
                                        long _lCullingResult)
{
    ACP_tdxIndex i;
    HIE_tdxHandleToSuperObject	hChild;
    long lCullingResult;
    GEO_tdxHandleToParallelBox hParallelBox;
    MTH3D_tdstVector *p_stBdvMinPoint, *p_stBdvMaxPoint;
    MTH3D_tdstVector stMinPoint, stMaxPoint;

    _DrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

    HIE_fn_vPushMatrix(_hSprObj);
    HIE_fn_vPushOnCameraMatrixStack(_hSprObj);

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );

    if (_lCullingResult != GEO_C_lCullingOut)
    {

        if (HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ))
        {

            fn_vSendOneModuleToViewPort(_hVpt, _hSprObj, _DrawMask);
        }
    }

    HIE_M_ForEachChildOf(_hSprObj, hChild, i)
    {
        hParallelBox = (GEO_tdxHandleToParallelBox) HIE_fn_hGetSuperObjectBoundingVolume(hChild);
        if ( hParallelBox )
        {
            POS_tdstCompletePosition *hMatrix;

            p_stBdvMinPoint = GEO_fn_pGetMinPointOfParallelBox(hParallelBox);
            p_stBdvMaxPoint = GEO_fn_pGetMaxPointOfParallelBox(hParallelBox);

            hMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hChild);
            if(!POS_fn_ulIsIdentityMatrix(hMatrix))
            {

                MTH3D_M_vAddVector(&stMinPoint, POS_fn_vGetTranslationVectorReadOnly(hMatrix), p_stBdvMinPoint);
                MTH3D_M_vAddVector(&stMaxPoint, POS_fn_vGetTranslationVectorReadOnly(hMatrix), p_stBdvMaxPoint);
                p_stBdvMinPoint = &stMinPoint;
                p_stBdvMaxPoint = &stMaxPoint;
            }

            lCullingResult = GEO_lCullingBox(_hVpt, p_stBdvMinPoint, p_stBdvMaxPoint, _lCullingResult);
        }
        else
        {
            lCullingResult = GEO_C_lCullingIntersect;
        }
        if ( (lCullingResult != GEO_C_lCullingOut) || HIE_fn_SO_bCheckChildren(hChild) )
        {
            HIE_fn_vSendStaticWorldToViewport(_hVpt,
                hChild,
                _DrawMask,
                lCullingResult);
        }
    }

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

    HIE_fn_vPopMatrix ();
    HIE_fn_vPopOnCameraMatrixStack();

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
}

void HIE_fn_vSendCharacterModulesToViewPort(GLD_tdxHandleToViewportAttributes _hVpt,
                                             HIE_tdxHandleToSuperObject _hSprObj,
                                             long _DrawMask)
{
	ACP_tdxIndex						i;
	HIE_tdxHandleToSuperObject			hChild;
	GLI_tdxHandleToLight				hLight;

    if (HIE_fn_SO_bIsSuperimposed(_hSprObj))
        {
            return ;
        }

        PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
        PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

	HIE_fn_vPushMatrix (_hSprObj);
	HIE_fn_vPushOnCameraMatrixStack(_hSprObj);

  PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
  PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );

  SPO_M_UpdateLightsBeforeSending(_hSprObj , hLight , _hVpt);

  PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
  PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );

  _DrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
  if ( HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ) )
	  fn_vSendOneModuleToViewPort(_hVpt ,_hSprObj , _DrawMask);

	HIE_M_ForEachChildOf(_hSprObj, hChild, i)
	if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)
		HIE_fn_vSendCharacterModulesToViewPort(_hVpt, hChild, _DrawMask );

  PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
  PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );

  SPO_M_UpdateLightsAfterSending(_hSprObj , hLight , _hVpt);

  PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
  PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

	HIE_fn_vPopMatrix ();
	HIE_fn_vPopOnCameraMatrixStack();

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
}

void HIE_vSetCharactereRLI ( unsigned char ucNbRLI, unsigned char ucIndex1, unsigned char ucIndex2, MTH_tdxReal xPercent);

extern struct GLI_tdstLight_ *gs_aDEF_p_CurrentListOfLight[C_lMaxLightInViewport];

extern long gs_CurrentNumberOfLightInViewport;   /* 0x00503D4C */

void HIE_fn_vSendCharacterToViewport
(
    GLD_tdxHandleToViewportAttributes    _hVpt,
    HIE_tdxHandleToSuperObject _hSprObj,
    long                                _DrawMask,
    long                                _lCullingResult
)
{
    ACP_tdxIndex                        i;
    HIE_tdxHandleToSuperObject			hChild;
    GLI_tdxHandleToLight				hLight = NULL;
    GEO_tdxHandleToBoundingSphere       hBoundingSphere = NULL;
    ACP_tdxBool                         bCanComputeLight , bDisplayed , bOnPlatform;
    MTH_tdxReal                         xTransparencyZoneLevel = 0.0f,xTransparencyZoneMax = 0.0f,xMaxZone,xMinZone;
    unsigned long                       ulCustomBit , ulFlags = 0 , ulDrawMask = 0;
    unsigned char                       ucIndex1, ucIndex2, ucNbRLIUse ;
    MTH_tdxReal                         xPercent ;
    MTH3D_tdstVector                    *p_stSphereCenter = NULL;
    MTH_tdxReal                         xSphereRadius = 0.0f;
    HIE_tdstSuperObject                 *hFather;

    MTH3D_tdstVector                    stTransformedCenter;
    int                                 iLight;
    POS_tdxHandleToPosition             hMatrix;

    if ( HIE_fn_SO_bIsSuperimposed (_hSprObj) || !M_ObjectIsActive((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(_hSprObj)) )
    {
        return ;
    }

    ulCustomBit = fn_ulStandardGameGetCustomBitsSO(_hSprObj);

    if( HIE_fn_SO_bIsHidden(_hSprObj) )
    {
        MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(_hSprObj,StandardGame);

        fn_vStandardGameSetCustomBits(hStdGame, ulCustomBit | GAM_C_CustBitOutOfVisibility);
        fn_vStandardGameSetUselessCulling(hStdGame,FALSE);
        return;
    }
    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

    bOnPlatform = FALSE;

    hFather = HIE_M_hGetSuperObjectFather(_hSprObj);
    if( hFather && (HIE_fn_ulGetSuperObjectType(hFather) == HIE_C_ulActor) && (fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hFather, StandardGame)) != 0) )
    {
        bOnPlatform = TRUE;
        HIE_fn_vPushMatrix (hFather);
        HIE_fn_vPushOnCameraMatrixStack(hFather);
    }

    HIE_fn_vPushMatrix (_hSprObj);
    HIE_fn_vPushOnCameraMatrixStack(_hSprObj);
    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );

    hBoundingSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
    if (hBoundingSphere)
    {
        p_stSphereCenter = GEO_fn_pGetCenterPointOfBoundingSphere(hBoundingSphere);
        xSphereRadius = GEO_fn_xGetRadiusOfBoundingSphere(hBoundingSphere);
    }

    if( ulCustomBit & GAM_C_CustBitUsesTransparencyZone )
    {
        xTransparencyZoneMax    = GEO_xGetZFar();
        xTransparencyZoneLevel  = GEO_xGetZFarTransparencyZone();
        xMaxZone                = MTH_M_xLongToReal(fn_ucStandardGameGetTransparencyZoneMaxSO(_hSprObj));
        xMinZone                = MTH_M_xLongToReal(fn_ucStandardGameGetTransparencyZoneMinSO(_hSprObj));

        if( MTH_M_bIsNull(xTransparencyZoneMax) )
        {
            GEO_vSetZFar( xMaxZone );
            GEO_vSetZFarTransparencyZone( MTH_M_xSub( xMaxZone , xMinZone ) );
        }
        else if( MTH_M_bLess( xMinZone , xTransparencyZoneMax ) )
        {
            GEO_vSetZFar( MTH_M_xMin(xTransparencyZoneMax , xMaxZone) );
            GEO_vSetZFarTransparencyZone( MTH_M_xSub( GEO_xGetZFar() , xMinZone ) );
        }
        ulFlags = HIE_fn_SO_ulGetFlags(_hSprObj);
        HIE_fn_SO_vSetFlags(_hSprObj, ulFlags | HIE_C_Flag_ModuleTransparency);
        ulDrawMask = HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
        HIE_fn_vSetSuperObjectDrawMask(_hSprObj , ulDrawMask & ~GLI_C_lIsNotGrided );

        _lCullingResult &= ~(GEO_C_lCullingNear | GEO_C_lCullingFar);
    }

    if( (_lCullingResult != GEO_C_lCullingIn) && hBoundingSphere )
        _lCullingResult = GEO_lCullingSphereNoMMM(_hVpt, p_stSphereCenter, xSphereRadius, HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj), _lCullingResult);
    else
    {
        _lCullingResult  = GEO_C_lCullingIn;
        /* FIX(BUGS.md#54): no culling, so no fade: not the level the last culled one left */
        GEO_g_xZFarTransparencyLevel = MTH_C_ONE;
    }

    _DrawMask |= ~HIE_C_InheritableFlags;
    _DrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);

    if ( HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ) && (_lCullingResult != GEO_C_lCullingOut) )
    {
        ulCustomBit &= ~GAM_C_CustBitOutOfVisibility;
        bDisplayed = TRUE;

        fn_vStandardGameSetUselessCulling(M_GetMSHandle(_hSprObj,StandardGame),TRUE);

    }
    else
    {

        ulCustomBit |= GAM_C_CustBitOutOfVisibility;
        bDisplayed = FALSE;

        fn_vStandardGameSetUselessCulling(M_GetMSHandle(_hSprObj,StandardGame),FALSE);

    }

    fn_vStandardGameSetCustomBits(M_GetMSHandle(_hSprObj,StandardGame), ulCustomBit);

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );

    if( bDisplayed && (HIE_M_lGetNumberOfChildren(_hSprObj) > 0) )
    {
        PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );

        ucNbRLIUse = fn_ucGetNumberOfRLIFromCharacter (_hSprObj, &ucIndex1, &ucIndex2, &xPercent) ;
        HIE_vSetCharactereRLI ( ucNbRLIUse, ucIndex1, ucIndex2, xPercent ) ;

        /* 0x45C6C1 */
        fn_v3dDataUpdateLightCounter(_hSprObj);
        bCanComputeLight = fn_b3dDataCanComputeLight(_hSprObj);

        if ( ucNbRLIUse > 0 )
        {
            GLI_xSetViewportLightsOnOff(0);
        }
        else
        {
            SPO_M_UpdateLightsBeforeSending(_hSprObj , hLight , _hVpt);
        }

        if (hBoundingSphere) {

            hMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj);
            xSphereRadius = MTH_M_xMul(POS_fn_xGetMaxScale(hMatrix), xSphereRadius);
            POS_fn_vMulMatrixVertex(&stTransformedCenter, hMatrix, p_stSphereCenter);
            for (iLight = 0; iLight < gs_CurrentNumberOfLightInViewport; iLight++) {
                if (GLI_bDoesLightAffectBV(gs_aDEF_p_CurrentListOfLight[iLight], &stTransformedCenter, xSphereRadius))
                    GLI_vSetLightActivityForChar(iLight, 1);
                else
                    GLI_vSetLightActivityForChar(iLight, 0);
            }
        } else {
            GLI_vResetTableOfActiveLightsForChar((char)(bCanComputeLight != 0));
        }

        PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
        PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );

        HIE_M_ForEachChildOf(_hSprObj, hChild, i)
        if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)
            HIE_fn_vSendCharacterModulesToViewPort(_hVpt, hChild, _DrawMask );

        PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
        PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
        if ( ucNbRLIUse > 0 )
        {
            GLI_xSetViewportLightsOnOff(1);
        }
        else
        {
            SPO_M_UpdateLightsAfterSending(_hSprObj , hLight , _hVpt);
        }

        HIE_vSetCharactereRLI ( 0, 0, 0, 0 ) ;

        PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
    }

    if( ulCustomBit & GAM_C_CustBitUsesTransparencyZone )
    {
        GEO_vSetZFar( xTransparencyZoneMax );
        GEO_vSetZFarTransparencyZone( xTransparencyZoneLevel );
        HIE_fn_SO_vSetFlags(_hSprObj, ulFlags);
        HIE_fn_vSetSuperObjectDrawMask(_hSprObj , ulDrawMask );
    }

    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

    HIE_fn_vPopMatrix();
    HIE_fn_vPopOnCameraMatrixStack();

    if( bOnPlatform )
    {
        HIE_fn_vPopMatrix ();
        HIE_fn_vPopOnCameraMatrixStack();
    }
    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendToViewPort );
}

void HIE_fn_hFindAllMirrorsInHierarchy(GLD_tdxHandleToViewportAttributes hVpt, HIE_tdstSuperObject *hSprObj,
    HIE_tdstSuperObject **p_hHandleOfMirror, ACP_tdxHandleOfObject *p_hHandleOfGeometricMirror,
    short *p_shNbOfMirrors, short shNbMaxOfMirrors)
{

    ACP_tdxIndex                    i;
    HIE_tdstSuperObject             *hChild;
    GEO_tdxHandleToBoundingSphere   hBoundingSphere = NULL;
    MTH3D_tdstVector                stSphereCenter;
    MTH_tdxReal                     xSphereRadius = 0.0f;
    GEO_tdxHandleToParallelBox      hParallelBox = NULL;
    MTH3D_tdstVector                stMinPoint;
    MTH3D_tdstVector                stMaxPoint;
    POS_tdstCompletePosition        stIdentityMatrix;
    ACP_tdxBool                     bHasABoxBoundingVolume;
    long                            lType;

    lType = HIE_fn_ulGetSuperObjectType(hSprObj);
    bHasABoxBoundingVolume = HIE_fn_SO_bHasABoxBoundingVolume(hSprObj);
    if( bHasABoxBoundingVolume )
        hParallelBox = (GEO_tdxHandleToParallelBox)HIE_fn_hGetSuperObjectBoundingVolume(hSprObj);
    else
        hBoundingSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(hSprObj);

    if ( (bHasABoxBoundingVolume) && (hParallelBox) )
    {
        MTH3D_tdstVector    *p_stMinPoint = GEO_fn_pGetMinPointOfParallelBox(hParallelBox);
        MTH3D_tdstVector    *p_stMaxPoint = GEO_fn_pGetMaxPointOfParallelBox(hParallelBox);
        MTH3D_tdstVector    *p_stTranslation = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSprObj));

        MTH3D_M_vAddVector(&stMinPoint, p_stMinPoint , p_stTranslation);
        MTH3D_M_vAddVector(&stMaxPoint, p_stMaxPoint , p_stTranslation);

        POS_fn_vSetIdentityMatrix(&stIdentityMatrix);
    }

    if ( (!bHasABoxBoundingVolume) && (hBoundingSphere) )
    {
        MTH3D_M_vCopyVector(&stSphereCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hBoundingSphere));
        xSphereRadius = GEO_fn_xGetRadiusOfBoundingSphere(hBoundingSphere);
    }

    if
    (
        ( (!hBoundingSphere) && (!hParallelBox) )
        ||
        (
            (!bHasABoxBoundingVolume)
            && (GEO_lCullingSphere(hVpt, &stSphereCenter, xSphereRadius, HIE_fn_hGetSuperObjectGlobalMatrix(hSprObj), 0) != GEO_C_lCullingOut)
        )
        ||
        (
            (bHasABoxBoundingVolume)
            && (GEO_lCullingBox(hVpt, &stMinPoint, &stMaxPoint, 0) != GEO_C_lCullingOut)
        )
    )
    {
        if (lType & (HIE_C_ulMirror | HIE_C_ulPO_Mirror | HIE_C_ulIPO_Mirror))
        {
            if (*p_shNbOfMirrors < shNbMaxOfMirrors)
            {
                p_hHandleOfMirror[*p_shNbOfMirrors] = hSprObj;
                if (lType == HIE_C_ulMirror)
                    p_hHandleOfGeometricMirror[*p_shNbOfMirrors] = HIE_fn_hGetSuperObjectObject(hSprObj);
                else if (lType == HIE_C_ulPO_Mirror)
                {
                    GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(HIE_fn_hGetSuperObjectObject(hSprObj)), 0, &VoidReal, &GeoHandle);
                    p_hHandleOfGeometricMirror[*p_shNbOfMirrors] = GeoHandle;
                }
                else if (lType == HIE_C_ulIPO_Mirror)
                {
                    GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(hSprObj))), 0, &VoidReal, &GeoHandle);
                    p_hHandleOfGeometricMirror[*p_shNbOfMirrors] = GeoHandle;
                }
                (*p_shNbOfMirrors)++;
            }
        }
        HIE_M_ForEachChildOf(hSprObj, hChild, i)
        {
            HIE_fn_hFindAllMirrorsInHierarchy(hVpt, hChild, p_hHandleOfMirror,
                                               p_hHandleOfGeometricMirror,
                                               p_shNbOfMirrors, shNbMaxOfMirrors);
        }
    }
}

/* 0x004A7248 */
void HIE_fn_vSendSPOToFixViewport
(
    GLD_tdxHandleToViewportAttributes   _hVpt,
    HIE_tdxHandleToSuperObject _hSprObj,
    long                                _DrawMask,
    long                                _lCullingResult
)
{
    ACP_tdxIndex                        i;
    HIE_tdxHandleToSuperObject          hChild;
    GLI_tdxHandleToLight                hLight;
    GEO_tdxHandleToBoundingSphere       hBoundingSphere = NULL;
    ACP_tdxBool                         bDisplayed;
    MTH3D_tdstVector                    stSphereCenter;
    MTH_tdxReal                         xSphereRadius = 0.0f;
    unsigned long                       ulCustomBit;
    unsigned char                       ucIndex1, ucIndex2, ucNbRLIUse ;
    MTH_tdxReal                         xPercent ;

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

    HIE_fn_vPushMatrix (_hSprObj);

    HIE_fn_vPushOnCameraMatrixStack(_hSprObj);

    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );

    if ( HIE_fn_ulGetSuperObjectType(_hSprObj) == HIE_C_ulActor )
    {
        if( HIE_M_lGetNumberOfChildren(_hSprObj) > 0)
        {
            MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(_hSprObj,StandardGame);

            hBoundingSphere = (GEO_tdxHandleToBoundingSphere)HIE_fn_hGetSuperObjectBoundingVolume(_hSprObj);
            if ( hBoundingSphere )
            {
                MTH3D_M_vCopyVector(&stSphereCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hBoundingSphere));
                xSphereRadius = GEO_fn_xGetRadiusOfBoundingSphere(hBoundingSphere);
            }

            if( (_lCullingResult != GEO_C_lCullingIn) && hBoundingSphere )
                _lCullingResult = GEO_lCullingSphereNoMMM(_hVpt, &stSphereCenter, xSphereRadius, HIE_fn_hGetSuperObjectGlobalMatrix(_hSprObj), _lCullingResult);
            else
                _lCullingResult = GEO_C_lCullingIn;

            _DrawMask |= ~HIE_C_InheritableFlags;
            _DrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
            ulCustomBit = fn_ulStandardGameGetCustomBitsSO(_hSprObj);

            if ( HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ) && (_lCullingResult != GEO_C_lCullingOut))
            {
                ulCustomBit &= ~GAM_C_CustBitOutOfVisibility;
                bDisplayed = TRUE;

                fn_vStandardGameSetUselessCulling(hStdGame, TRUE);

            }
            else
            {

                ulCustomBit |= GAM_C_CustBitOutOfVisibility;
                bDisplayed = FALSE;

                fn_vStandardGameSetUselessCulling(hStdGame, FALSE);

            }

            fn_vStandardGameSetCustomBits(hStdGame, ulCustomBit);

            PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );

            if(bDisplayed)
            {
                PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );

                SPO_M_UpdateLightsBeforeSending(_hSprObj , hLight , _hVpt);
                ucNbRLIUse = fn_ucGetNumberOfRLIFromCharacter (_hSprObj, &ucIndex1, &ucIndex2, &xPercent) ;
                HIE_vSetCharactereRLI ( ucNbRLIUse, ucIndex1, ucIndex2, xPercent ) ;

                PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
                PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );

                HIE_M_ForEachChildOf(_hSprObj, hChild, i)
                if (HIE_fn_ulGetSuperObjectType(hChild)!=HIE_C_ulActor)
                {

                    HIE_fn_vSendSPOToFixViewport(_hVpt, hChild, _DrawMask , _lCullingResult);
                }

                PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );
                PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );

                SPO_M_UpdateLightsAfterSending(_hSprObj , hLight , _hVpt);
                HIE_vSetCharactereRLI(0, 0, 0, 0) ;
                PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvLight );
            }
        }
        else
        {
            PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );
        }
    }
    else
    {
        PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );
        PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );

        _DrawMask &= HIE_fn_lGetSuperObjectDrawMask(_hSprObj);
        if ( HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ) )
            fn_vSendOneModuleToViewPort(_hVpt ,_hSprObj , _DrawMask);

        HIE_M_ForEachChildOf(_hSprObj, hChild, i)
        if ( HIE_fn_ulGetSuperObjectType(hChild) != HIE_C_ulActor )
            HIE_fn_vSendSPOToFixViewport(_hVpt, hChild, _DrawMask, _lCullingResult);

        PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );
    }

    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );

    HIE_fn_vPopMatrix ();
    HIE_fn_vPopOnCameraMatrixStack();
    PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvStack );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon , PRF_C_pvSendFix );
}

extern HIE_tdxHandleToSuperObject	gd_hFixSPO[HIE_C_MaxNumberOfSPOInTheFix] ;

#define HIE_fn_vUpdateRasterForSuperObject(_hSuperObject,_ulRasterObject,_ulRasterFace,_ulRasterElement)

ACP_tdxBool HIE_fn_bSendSPOToFixViewport(struct GLD_tdstViewportAttributes_ *p_stFixViewportAttr, long _lDrawMask)
{
	ACP_tdxIndex				xI;
	HIE_tdxHandleToSuperObject	*hSPO;
	char						cSaveSinusEffectState;
	char						cSaveGlobalFog = GLI_cGlobalFogIsOn;

	GLI_cGlobalFogIsOn = 0;
	GLI_vFogOff();
	cSaveSinusEffectState = GLI_fn_SinusEffect_vGetState();
	if ( !GLI_fn_SinusEffect_cIsSecondViewportAffected() )
		GLI_fn_SinusEffect_vSetState( 0 );

	PRF_fn_vSetIndependantVariable( PRF_C_ulIdpDynOrSta, PRF_C_ulFix );

	HIE_fn_bInitCameraMatrixStack(p_stFixViewportAttr);

	PRF_fn_vStopChrono( PRF_C_ulFctDisplaySpecific, PRF_C_pvSendToList );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplay, PRF_C_pvMisc );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendFix );

	for (xI=0, hSPO = gd_hFixSPO ; xI<g_xFixIndex; xI++, hSPO++)
	{
		PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendFix );
		PRF_fn_vStopChrono ( PRF_C_ulFctDisplay, PRF_C_pvMisc );
		PRF_fn_vStartChrono( PRF_C_ulFctMainMisc, NULL );

		HIE_fn_vUpdateRasterForSuperObject( *hSPO, PRF_C_ulVarFixObjects, PRF_C_ulVarFixFaces, PRF_C_ulVarFixElements );

		PRF_fn_vStopChrono ( PRF_C_ulFctMainMisc, NULL );
		PRF_fn_vStartChrono( PRF_C_ulFctDisplay, PRF_C_pvMisc );
		PRF_fn_vStartChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendFix );

		HIE_fn_vSendSPOToFixViewport(p_stFixViewportAttr, *hSPO,
		                             HIE_fn_lGetSuperObjectDrawMask(*hSPO)&_lDrawMask , GEO_C_lCullingOut);
	}

	PRF_fn_vStopChrono( PRF_C_ulFctDisplayCommon, PRF_C_pvSendFix );
	PRF_fn_vStopChrono( PRF_C_ulFctDisplay, PRF_C_pvMisc );
	PRF_fn_vStartChrono( PRF_C_ulFctDisplaySpecific, PRF_C_pvSendToList );

	GLI_fn_SinusEffect_vSetState( cSaveSinusEffectState );
	GLI_cGlobalFogIsOn = cSaveGlobalFog;
	if(cSaveGlobalFog)
		GLI_vFogOn();

  return TRUE;
}

/* 0x0045CD30 */
GEO_tdstGeometricObject *HIE_fn_p_stGetGeometricObjectFromSuperObject(HIE_tdstSuperObject *h_SuperObject)
{
    unsigned long   ulSOType;
    void           *h_PO;
    MTH_tdxReal     p_xThreshold;
    GEO_tdstGeometricObject *p_stObject;

    p_stObject = NULL;

    ulSOType = h_SuperObject->ulTypeOfLinkedObject;

    if (ulSOType == HIE_C_ulEDT_Geometric)
    {
        p_stObject = h_SuperObject->hLinkedObject.p_Void;
    }
    else if (ulSOType & (HIE_C_ulPO | HIE_C_ulPO_Mirror))
    {
        h_PO = h_SuperObject->hLinkedObject.p_Void;
        GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(h_PO), 0, &p_xThreshold, &p_stObject);
    }
    else if (ulSOType & (HIE_C_ulIPO | HIE_C_ulIPO_Mirror))
    {
        h_PO = IPO_fn_hGetPhysicalObject(h_SuperObject->hLinkedObject.p_Void);
        GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(h_PO), 0, &p_xThreshold, &p_stObject);
    }
    return p_stObject;
}

/* 0x0045CDA0 */
void HIE_vSetCharactereRLI ( unsigned char ucNbRLI, unsigned char ucIndex1, unsigned char ucIndex2, MTH_tdxReal xPercent)
{
    g_ucNbRLIUse = ucNbRLI;
    g_ucIndex1  = (unsigned char)(ucIndex1 - 1);
    g_ucIndex2  = (unsigned char)(ucIndex2 - 1);
    g_xPercent = xPercent;
}

/* 0x0045CDD0 */
void fn_vSendOneModuleToViewPort(GLD_tdxHandleToViewportAttributes _hVpt,
									 HIE_tdxHandleToSuperObject   _hSprObj ,
									 long _lDrawMask)
{
    unsigned long	ulType;
    MTH_tdxReal		fGlobalAlphaTemp;
    MTH_tdxReal		fCullingTransparency;
    GEO_tdxHandleToBoundingSphere hBV = NULL;
    GEO_tdxHandleToParallelBox hBBox = NULL;
    MTH3D_tdstVector stCenter;
    MTH_tdxReal xRadius;
    void *hVS;
    ACP_tdxHandleToRadiosity hRLI;
#ifdef RAYMAN2_MODERN
    GEO_tdstGeometricObject *p_stLastObject = GLI_BIG_GLOBALS->p_stObj;

    if (SCT_g_lSceneView != SCT_C_lSceneViewNone)
    {
        SCT_fn_vSceneObjectBegin(_hSprObj);
        GLI_BIG_GLOBALS->p_stObj = NULL;    /* set by the send, when it sends the object */
    }
#endif /* RAYMAN2_MODERN */

    GLI_vSetLensFlareRef(_hSprObj);
    fGlobalAlphaTemp = GLI_vGetGlobalAlpha();
    fCullingTransparency = GEO_xGetZFarTransparencyLevel();
    GLI_vSetGlobalAlpha( fCullingTransparency * HIE_fn_fGetSuperObjectTransparenceLevel(_hSprObj) );

    ulType = HIE_fn_ulGetSuperObjectType(_hSprObj);
    if( ulType == HIE_C_ulPO )
    {
        hBV = PO_fn_hGetBoundingVolume(HIE_fn_hGetSuperObjectObject(_hSprObj));
        MTH3D_M_vCopyVector(&stCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hBV));
        xRadius = GEO_fn_xGetRadiusOfBoundingSphere(hBV);
        hVS = PO_fn_hGetVisualSet(HIE_fn_hGetSuperObjectObject(_hSprObj));

        if ((g_ucNbRLIUse == 0) && (GLI_lGetVisualSetNumbertOfLOD(hVS) == 1))
        {
            hRLI = GLI_hGetRLI(hVS, 0);
            GLI_lSendVisualSetToViewportWithRLI2(_hVpt, hVS, &stCenter, _lDrawMask, hRLI);
        }
        else if (g_ucNbRLIUse == 1)
        {
            hRLI = GLI_hGetRLI(hVS, g_ucIndex1);
            GLI_lSendVisualSetToViewportWithRLI2(_hVpt, hVS, &stCenter, _lDrawMask, hRLI);
        }
        else if (g_ucNbRLIUse == 2)
        {
            hRLI = GLI_hComputeBlendRLI(hVS, g_ucIndex1, g_ucIndex2, 0, g_xPercent);
            if (hRLI != NULL)
            {
                GLI_lSendVisualSetToViewportWithRLI2(_hVpt, hVS, &stCenter, _lDrawMask, hRLI);
                ISI_fn_vFreeISI(hRLI);
            }
            else
            {
                if ((hBV == NULL) && (hBBox == NULL))
                    GLI_lSendVisualSetToViewport2(_hVpt, hVS, &stCenter, _lDrawMask);
                else
                    GLI_lSendVisualSetToViewportBV2(_hVpt, hVS, &stCenter, xRadius, _lDrawMask);
            }
        }
        else
        {
            if ((hBV == NULL) && (hBBox == NULL))
                GLI_lSendVisualSetToViewport2(_hVpt, hVS, &stCenter, _lDrawMask);
            else
                GLI_lSendVisualSetToViewportBV2(_hVpt, hVS, &stCenter, xRadius, _lDrawMask);
        }
    }

    else if( ulType == HIE_C_ulIPO )
    {
        hBV = PO_fn_hGetBoundingVolume(IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(_hSprObj)));
        MTH3D_M_vCopyVector(&stCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hBV));
        xRadius = GEO_fn_xGetRadiusOfBoundingSphere(hBV);
        hRLI = IPO_fn_hGetRadiosity(HIE_fn_hGetSuperObjectObject(_hSprObj));
        GLI_lSendVisualSetToViewportWithRLI2(_hVpt, PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(_hSprObj))), &stCenter, _lDrawMask, hRLI);
    }
    else if( ulType == HIE_C_ulIPO_Mirror )
    {
        if (bViewingInMirror)
        {
            hBV = PO_fn_hGetBoundingVolume(IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(_hSprObj)));
            MTH3D_M_vCopyVector(&stCenter, GEO_fn_pGetCenterPointOfBoundingSphere(hBV));
            xRadius = GEO_fn_xGetRadiusOfBoundingSphere(hBV);
            hRLI = IPO_fn_hGetRadiosity(HIE_fn_hGetSuperObjectObject(_hSprObj));
            GLI_fn_vDrawMirror(1);
            GLI_lSendVisualSetToViewportWithRLI2(_hVpt, PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(_hSprObj))), &stCenter, _lDrawMask, hRLI);
            GLI_fn_vDrawMirror(0);
        }
    }

    else if (ulType & (HIE_C_ulEDT_Geometric | HIE_C_ulSpecialEffect))
    {
        GLI_xSendObjectToViewportWithLights(_hVpt, HIE_fn_hGetSuperObjectObject(_hSprObj), _lDrawMask);
    }

    GLI_vSetGlobalAlpha( fGlobalAlphaTemp );
#ifdef RAYMAN2_MODERN
    if (SCT_g_lSceneView != SCT_C_lSceneViewNone)
    {
        SCT_fn_vSceneObjectSent(_hVpt, _hSprObj, GLI_BIG_GLOBALS->p_stObj);
        if (GLI_BIG_GLOBALS->p_stObj == NULL)
            GLI_BIG_GLOBALS->p_stObj = p_stLastObject;
    }
#endif /* RAYMAN2_MODERN */
}
