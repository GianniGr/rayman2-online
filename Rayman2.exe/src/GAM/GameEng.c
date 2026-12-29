#include "GAM.h"
#include "SPO/HieExt.h"
#include "GAM/Actions/StdGame.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "POS.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH_flt.h"
#include "ERM/CpaError.h"
#include "SND/SND.h"
#include "MGT/MGT.h"
#include "GAM/PlayAnim.h"
#include "GAM/ChanList.h"
#include "GLI/Texture.h"
#include "GLI.h"
#include "GLI/send.h"
#include "GLI/Specif/PC_DevVpt.h"
#include "GLI/watrplan.h"
#include "GLI/GLD.h"
#include "GEO/Culling.h"
#include "GLI/light.h"
#include "AGO/AGO.h"
#include "MOR/MOR.h"
#include "GAM/Micros.h"
#include "SCT/SectExt.h"
#include "GAM/AlwAct.h"
#include "MEC.h"
#include "GAM/ToolCam.h"
#include "GAM/ZdxStuff.h"
#include "PRF.h"

#include "GAM/STRUCTUR/Engmode.h"

#include "MEC/dnmcame.h"

#include "GAM/PlayAnim/PlayAnim.h"
#ifdef RAYMAN2_MODERN
#include "GliModern/GliModern.h"
#endif /* RAYMAN2_MODERN */

#include "GAM/effect.h"
#include "GAM/Actions/MSPrtSrc.h"

#include "GAM/Actions/SectInfo.h"

#include "GAM/Actions/cineinfo.h"

/* 0x0049F81C */
char gc_EraseBackground=1;
#include "cpa_std.h"
#include "GAM/Specif/PC_DrawLock.h"

#include "SHW/ShwFunct.h"

#include "GAM/Specif/PC_WinMain.h"

#include "GLI/Object.h"

#include "GAM/ErrGame.h"

#include "GAM/Macros.h"

#include "GAM/DspFix.h"
#include "GLI/Specif/PC_UDraw.h"

void __cdecl fn_vTreatCharactersInSector(HIE_tdxHandleToSuperObject hCharacter)
{
    MTH3D_tdstVector stOldV;
    MS_tdxHandleToDynam h_Dynam;
    struct DNM_stDynamics   *p_stDynamic;
    ACP_tdxBool      bSectorChange = TRUE;
    unsigned long    ulTrameNow = g_stEngineStructure.stEngineTimer.ulTrameNumber;

    fn_vStandardGameSetLastTrame(M_GetMSHandle(hCharacter,StandardGame), ulTrameNow);
    POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hCharacter), &stOldV);

    if ((hCharacter != g_stEngineStructure.g_hMainActor) || !g_ucIsEdInGhostMode)
    {
        MS_tdxHandleTo3dData h_Current3dData;

        h_Current3dData  = M_GetMSHandle(hCharacter,3dData);

        if (h_Current3dData)
        {
            ACP_tdxBool			bSkip,bNoDisplay;
            unsigned long		ulCurrentBits;
            struct tdstState_  *p_stCurrentState;
            struct tdstAnim3d_ *p_stCurrentAnim;

            ulCurrentBits    = fn_ulStandardGameGetCustomBits(M_GetMSHandle(hCharacter,StandardGame));
            p_stCurrentState = fn_h3dDataGetCurrentState(h_Current3dData);
            p_stCurrentAnim	 = p_stCurrentState ? fn_p_stGetAnimInState(p_stCurrentState): NULL;

            bNoDisplay = (ACP_tdxBool) (
                (p_stCurrentAnim == NULL)
                || ((ulCurrentBits & GAM_C_CustBitNoAnimPlayer) && (HIE_M_lGetNumberOfChildren(hCharacter) > 0))
                || ((ulCurrentBits & GAM_C_CustBitOutOfVisibility) && (ulCurrentBits & (GAM_C_CustBitUnseenFrozen|GAM_C_CustBitUnseenFrozenAnimPlayer)))
                || ((ulCurrentBits & GAM_C_CustBitNoAnimPlayerWhenTooFar) && fn_bStandardGameIsTooFar(M_GetMSHandle(hCharacter,StandardGame)))
            );

            if (!bNoDisplay || ulCurrentBits & GAM_C_CustBitSoundWhenInvisible)
            {
                PRF_fn_vStartChrono( PRF_C_ulFctAnimPlayer, hCharacter );
                bSkip = PLA_fn_bSkipCurrentFrame(hCharacter);

                bSkip &= !fn_b3dDataHasAnimMatrixChanged(h_Current3dData);

                bSkip |= fn_uc3dDataGetFlagEndState(h_Current3dData);
                if (bSkip)
                {
                    PRF_fn_lIncIndependantVariable(PRF_C_ulIdpNbSkippedAnims,1);
                }

                if (!bSkip)
                {
                    PRF_fn_vStartChrono(PRF_C_ulFctAnimPlayer, hCharacter);
                    PLA_fn_bDoAnimPlayerForCharacter(hCharacter, bNoDisplay, (ACP_tdxBool)FALSE);
                    PRF_fn_vStopChrono(PRF_C_ulFctAnimPlayer, hCharacter);
                }
                PRF_fn_vStopChrono( PRF_C_ulFctAnimPlayer, hCharacter );
            }
            else
            {
                bSkip = TRUE;
            }

            fn_vMakeCharacterReact(hCharacter);

            if (!M_GetMSHandle(hCharacter, StandardGame))
                return;
        }

        PRF_fn_vStartChrono( PRF_C_ulFctIADNMPLAMisc, NULL );

        fn_vWaterStreakEffect(&g_stEngineStructure.stViewportAttr, hCharacter, g_stEngineStructure.ulDisplayMode);

        PRF_fn_vStartChrono(PRF_C_ulFctParticles, hCharacter);
        fn_vMSPrtSrcSourceGenerateParticles(hCharacter);
        PRF_fn_vStopChrono(PRF_C_ulFctParticles, hCharacter);

        PRF_fn_vStartChrono(PRF_C_ulFctLight, hCharacter);
        fn_vUpdateLight(hCharacter);
        PRF_fn_vStopChrono(PRF_C_ulFctLight, hCharacter);

        if (g_ucIsEdInGhostMode && CAM_fn_bSuperObjectIsACamera(hCharacter))
        {
            fn_vSectInfoSetCurrentSector(
                M_GetMSHandle(hCharacter, SectInfo),
                fn_h_SectInfoGetCurrentSector(M_GetMSHandle(g_stEngineStructure.g_hMainActor, SectInfo)));
            fn_vInsertObjectInSectorList(
                fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hCharacter, SectInfo)), hCharacter);
        }
        else
        {

            if (!(
                    (hCharacter->ulFlags & HIE_C_Flag_ulSuperimposed)
                    ||
                    (
                        CAM_fn_bSuperObjectIsACamera(hCharacter)
                        && (g_stEngineStructure.cCameraMode == C_CamModeLook)
                        && (M_GetMSHandle(hCharacter, Cineinfo)->hWork->uwDNMFlags & DNM_CAM_C_NoObstacle)
                    )
                ))
            {
                h_Dynam = M_GetMSHandle(hCharacter, Dynam);
                if (h_Dynam)
                {
                    p_stDynamic = fn_p_stDynamGetDynamics(h_Dynam);
                    if (p_stDynamic)
                    {
                        if ((DNM_M_bDynamicsIsAdvancedSize(p_stDynamic)) && (DNM_M_bDynamicsIsCollide(p_stDynamic)))
                            bSectorChange = (ACP_tdxBool)(DNM_M_cDynamicsGetCollideCounter(p_stDynamic) == 0);
                        else
                            bSectorChange = TRUE;
                    }
                }

                if (bSectorChange)
                    GAM_fn_vSectInfoTestChangeSectorForCharacter(hCharacter);
            }
        }
    }
    PRF_fn_vStopChrono( PRF_C_ulFctIADNMPLAMisc, NULL );
}
void fn_vTreatDynamicHierarchy(HIE_tdxHandleToSuperObject hSuperObj,
                                   HIE_tdxHandleToSuperObject hMainChar,
                                   MTH3D_tdstVector *p_stMainCharTranslation)
{
    HIE_tdxHandleToSuperObject hChild,hNextChild,hPrevChild;
    tdstEngineObject * p_stObj;
	long i;
    unsigned long             ulCustomBits;
    MTH3D_tdstVector          stDist;

    if(HIE_fn_ulGetSuperObjectType(hSuperObj) == HIE_C_ulActor)
    {
        MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(hSuperObj, StandardGame);
        p_stObj = (tdstEngineObject *) HIE_fn_hGetSuperObjectObject(hSuperObj);
        if( !hStdGame
            ||
            (
                (fn_ucStandardGameGetPlatFormType(hStdGame) == 0)
                &&
                (!M_ObjectIsActive(p_stObj) || M_ObjectIsAlreadyTreated(p_stObj))
            )
          )
        {

            return;
        }

        HIE_fn_vPushMatrix(hSuperObj);
        if ( fn_ucStandardGameGetPlatFormType(hStdGame) == 0 )
        {

            if ( !g_stEngineStructure.bEngineFrozen || (fn_ulStandardGameGetCustomBits(hStdGame) & GAM_C_CustBitUnfreezable) )
            {

                if ( hSuperObj == hMainChar )
                {
                    fn_vStandardGameSetTooFar(hStdGame,FALSE);
                }
                else
                {
                    ulCustomBits = fn_ulStandardGameGetCustomBits(hStdGame);
                    if ( ulCustomBits & (GAM_C_CustBitNoAnimPlayerWhenTooFar|GAM_C_CustBitNoAIWhenTooFar|GAM_C_CustBitNoMecaWhenTooFar) )
                    {
                        MTH3D_M_vSubVector( &stDist,
                                            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj)),
                                            p_stMainCharTranslation);

                        if( MTH_M_bLess(MTH3D_M_xNorm1Vector(&stDist) , MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(hStdGame))) )
                        {
                            fn_vStandardGameSetTooFar(hStdGame,FALSE);
                        }
                        else
                            {
                                fn_vStandardGameSetTooFar(hStdGame,TRUE);
                            }
                    }
                }
                fn_vTreatCharactersInSector(hSuperObj);
            }
            HIE_fn_bPopMatrix();
            HIE_fn_vPushMatrix(hSuperObj);

			if( hSuperObj == g_stEngineStructure.g_hMainActor )
			{

				HIE_M_ForEachMovingChildOf(hSuperObj,hChild,hNextChild,i)
				{
					if ((HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor) && !CAM_fn_bSuperObjectIsACamera(hChild))
						fn_vTreatDynamicHierarchy(hChild, hMainChar, p_stMainCharTranslation);
				}
			}
        }
        else
        {

            HIE_M_InvForEachMovingChildOf(hSuperObj,hChild,hPrevChild,i)
            {
                if ((HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor)
                    && !CAM_fn_bSuperObjectIsACamera(hSuperObj))
                    fn_vTreatDynamicHierarchy(hChild, hMainChar, p_stMainCharTranslation);
            }
        }
    }
    else
    {
        HIE_fn_vPushMatrix(hSuperObj);
		HIE_M_ForEachMovingChildOf(hSuperObj,hChild,hNextChild,i)
		{
			if ( (HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor) && !CAM_fn_bSuperObjectIsACamera(hChild) )
				fn_vTreatDynamicHierarchy(hChild, hMainChar, p_stMainCharTranslation);
		}
    }
    HIE_fn_bPopMatrix();
}
void fn_vTreatDynamicHierarchyOfPlatForms(HIE_tdxHandleToSuperObject hSuperObj)
{
	HIE_tdxHandleToSuperObject hChild,hNextChild;
	MS_tdxHandleToStandardGame hStdGame;
	tdstEngineObject * p_stObj;
	long lI;
	HIE_tdxHandleToSuperObject hMainChar;
	unsigned long ulCustomBits;
	MTH3D_tdstVector stDist , *p_stMainCharTranslation;

	hMainChar				= g_stEngineStructure.g_hMainActor;
	p_stMainCharTranslation = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hMainChar));

	HIE_fn_vPushMatrix(hSuperObj);

	HIE_M_ForEachMovingChildOf(hSuperObj,hChild,hNextChild,lI)
	{

		if ( HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor )
		{
			hStdGame = M_GetMSHandle(hChild, StandardGame);
			p_stObj  = (tdstEngineObject *) HIE_fn_hGetSuperObjectObject(hChild);
			if(
				!hStdGame
				|| !M_ObjectIsActive(p_stObj)
				|| (g_stEngineStructure.bEngineFrozen && (fn_ulStandardGameGetCustomBits(hStdGame) ^ GAM_C_CustBitUnfreezable))
			  )
			{

				continue;
			}

			if ( fn_ucStandardGameGetPlatFormType(hStdGame) != 0 )
			{
				if ( !M_ObjectIsAlreadyTreated(p_stObj) )
				{

					if ( hChild == hMainChar )
					{
						fn_vStandardGameSetTooFar(hStdGame,FALSE);
					}
					else
					{
						ulCustomBits = fn_ulStandardGameGetCustomBits(hStdGame);
						if ( ulCustomBits & (GAM_C_CustBitNoAnimPlayerWhenTooFar|GAM_C_CustBitNoAIWhenTooFar|GAM_C_CustBitNoMecaWhenTooFar) )
						{
							MTH3D_M_vSubVector( &stDist,
												POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hChild)),
												p_stMainCharTranslation);

							if( MTH_M_bLess(MTH3D_M_xNorm1Vector(&stDist) , MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(hStdGame))) )
							{
								fn_vStandardGameSetTooFar(hStdGame,FALSE);
							}
							else
							{
								fn_vStandardGameSetTooFar(hStdGame,TRUE);
							}
						}
					}

					HIE_fn_vPushMatrix( hChild );
					fn_vTreatCharactersInSector( hChild );
					HIE_fn_bPopMatrix();
				}
			}
			else
			{
				break;
			}
		}
	}
	HIE_fn_bPopMatrix();
}
void __cdecl fn_vTreatCameraHierarchy(HIE_tdxHandleToSuperObject hSuperObj,
                                      ACP_tdxBool bForcedActivity)
{
    HIE_tdxHandleToSuperObject hChild;
    tdstEngineObject * p_stObj;
    ACP_tdxBool               bTmp = FALSE;
    long                      i;

    HIE_fn_vPushMatrix(hSuperObj);

    if ((HIE_fn_ulGetSuperObjectType(hSuperObj) == HIE_C_ulActor)
        &&
        (
          !g_stEngineStructure.bEngineFrozen
          || (fn_ulStandardGameGetCustomBits(M_GetMSHandle(hSuperObj, StandardGame))
              & GAM_C_CustBitUnfreezable)
        ))
    {
        p_stObj = (tdstEngineObject*) HIE_fn_hGetSuperObjectObject(hSuperObj);

        if ( bForcedActivity )
        {
            bTmp = TRUE;
        }

        if (M_ObjectIsActivable(p_stObj) && (!M_ObjectIsAlreadyTreated(p_stObj)))
        {
            HIE_tdxHandleToSuperObject  hMainChar;
            unsigned long               ulCustomBits;
            MTH3D_tdstVector            stDist , *p_stMainCharTranslation;
            MS_tdxHandleToStandardGame  hStdGame;

            hMainChar               = g_stEngineStructure.g_hMainActor;
            p_stMainCharTranslation = POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hMainChar));

            hStdGame = M_GetMSHandle(hSuperObj, StandardGame);
            if (hStdGame)
            {
                ulCustomBits = fn_ulStandardGameGetCustomBits(hStdGame);
                if (ulCustomBits & (GAM_C_CustBitNoAnimPlayerWhenTooFar
                                    | GAM_C_CustBitNoAIWhenTooFar
                                    | GAM_C_CustBitNoMecaWhenTooFar))
                {
                    MTH3D_M_vSubVector(&stDist,
                        POS_fn_p_stGetTranslationVector(
                            HIE_fn_hGetSuperObjectGlobalMatrix(hSuperObj)),
                        p_stMainCharTranslation);

                    if (MTH_M_bLess(MTH3D_M_xNorm1Vector(&stDist),
                                    MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(hStdGame))))
                        {
                            fn_vStandardGameSetTooFar(hStdGame,FALSE);
                        }
                    else
                        {
                            fn_vStandardGameSetTooFar(hStdGame,TRUE);
                        }
                }
            }
            fn_vTreatCharactersInSector(hSuperObj);
            bTmp = TRUE;
        }

        HIE_fn_bPopMatrix();
        HIE_fn_vPushMatrix(hSuperObj);
    }

    HIE_M_ForEachChildOf(hSuperObj, hChild, i)
    {
        fn_vTreatCameraHierarchy(hChild, bTmp);
    }

    HIE_fn_bPopMatrix();
}

GLD_tdhDevice fn_hGetGLDDevice(unsigned long _ulValue);
void __cdecl fn_vSendBackGroundColor(HIE_tdxHandleToSuperObject _hSprObjSector)
{
	ACP_tdxIndex							xI;
	SECT_tdxHandleOfSectorObject			hSectorObject;
	SECT_tdxHandleOfElementLstStaticLights	hStaticLightsElement;

	hSectorObject=(SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(_hSprObjSector);

	LST2_M_StaticForEachElementOf
		(
		&(hSectorObject->stListOfStaticLights),
		hStaticLightsElement,
		xI
		)
	{
		if (GLI_lGetLightType(hStaticLightsElement->hStaticLights) == GLI_C_lFogLight)
		{
			struct GEO_tdstColor_	stColor;
			GLI_xGetLightBackgroundColor(hStaticLightsElement->hStaticLights, &stColor);
			GLD_bSetBackgroundColorForDevice(
				fn_hGetGLDDevice(0),
				RGB(
				(char)(MTH_M_xRealToLong(MTH_M_xMul(stColor.xR, MTH_M_xLongToReal(255)))),
				(char)(MTH_M_xRealToLong(MTH_M_xMul(stColor.xG, MTH_M_xLongToReal(255)))),
				(char)(MTH_M_xRealToLong(MTH_M_xMul(stColor.xB, MTH_M_xLongToReal(255))))));
			break;
		}
	}
}

void fn_vUpdateDynamicHierarchy(void);

/* 0x00443D80 */
void __cdecl GEO_fn_vMorphAddInMainLoop(void);

extern ACP_tdxBool g_bInGameMenu;
/* What this pass of the engine does (GAM_types.h; fn_vOneTrame sets it). As the original engine
   structure's step mode (M_IfCanDoFullStep: a pass that draws without stepping), with a pass that
   steps without drawing beside it. The step: sound, logic, clock, the effects and morphs that
   advance with the useful DT. The draw: the rest; it changes no logic state. */
unsigned char GAM_g_ucEnginePass = GAM_C_ucEnginePassStep | GAM_C_ucEnginePassDraw;
#define M_IfCanDoFullStep()     if ( GAM_g_ucEnginePass & GAM_C_ucEnginePassStep )
#define M_IfCanDoDraw()         if ( GAM_g_ucEnginePass & GAM_C_ucEnginePassDraw )
#define M_IfCannotDoDraw()      if ( !( GAM_g_ucEnginePass & GAM_C_ucEnginePassDraw ) )
/* The flip shows what the last draw made: not after a hidden draw (GAM_C_ucEnginePassHidden) */
static unsigned char GAM_gs_bLastDrawShown = 1;
#define M_IfCanShowLastDraw()   if ( GAM_gs_bLastDrawShown )

void fn_vEngine(void)
{

    /* 0x00429F70 */
    GLD_tdhDevice mhDisplayDevice3D = g_stEngineStructure.hGLDDevice;
    GLD_tdhViewport mhDisplayViewport3D = g_stEngineStructure.hGLDViewport;
    /* FIX(BUGS.md#1) */
    /* read by the magnet test below before GLD_bRequestWriteToViewport sets it; on PC that call
       only ever stores 1. A step without a draw never calls it. */
    int bEnabledWrite = 1;

    PRF_fn_vStartChrono(PRF_C_ulFctSound, PRF_C_pvMisc);
    M_IfCanDoFullStep()
    SND_fn_vSynchroSound();   /* 0x452B70 */
    PRF_fn_vStopChrono(PRF_C_ulFctSound, PRF_C_pvMisc);
    M_IfCanDoDraw()           /* counts per draw (SCT/Sector.c) */
    SHW_fn_vInitShadowCounter();

    if (GLI_PC_fn_lGetHighFrameRate() && HIE_fn_bIsBlendOn())
    M_IfCanDoFullStep()       /* the positions the draws after this step blend from */
    {
        HIE_fn_vSnapshotLocalMatrices(gp_stDynamicWorld, &g_stEngineStructure.stViewportAttr);
        PLA_fn_vKeepStepTime();
    }

    M_IfCanDoFullStep()
    if (!fn_bIsEngineInPause())
    {
        HIE_tdstSuperObject *hMainChar;

        PRF_fn_vStartChrono(PRF_C_ulFctLogic, PRF_C_pvMisc);
        HIE_fn_vInvalidateAllGlobalMatrices();

        if (g_stEngineStructure.g_hNextMainActor != NULL)
        {
            g_stEngineStructure.g_hMainActor    = g_stEngineStructure.g_hNextMainActor;
            g_stEngineStructure.g_hNextMainActor = NULL;
        }

        fn_vUpdateDynamicHierarchy();
        fn_vKillAllAlwaysInNonActiveSectors();
        HIE_fn_vInitMatrixStack();

        if (bEnabledWrite)
            MGT_fn_vTreatMagnets();

        hMainChar = g_stEngineStructure.g_hMainActor;
        fn_vTreatDynamicHierarchyOfPlatForms(gp_stDynamicWorld);
        fn_vTreatDynamicHierarchy(
            gp_stDynamicWorld, hMainChar,
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hMainChar)));
        PRF_fn_vStartChrono(PRF_C_ulFctCamera, PRF_C_pvMisc);
        CAM_fn_vCameraManagement();
        PRF_fn_vStopChrono(PRF_C_ulFctCamera, PRF_C_pvMisc);

        GLI_vRefreshAllCyclingTextures(
            MTH_M_xDiv(
                MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime),
                MTH_M_xMul(M_xGetFrameLength(g_stEngineStructure.stEngineTimer), MTH_M_xLongToReal(1000))));
        PRF_fn_vStopChrono(PRF_C_ulFctLogic, PRF_C_pvMisc);
    }

    PRF_fn_vStartChrono(PRF_C_ulFctFlip, PRF_C_pvMisc);
    M_IfCanDoDraw()
    {
        GAM_PC_M_ulWaitDrawSemaphore(g_stEngineStructure.hDrawSem);

        M_IfCanShowLastDraw()
        {
            if (!GLD_bFlipDeviceWithSynchro(g_stEngineStructure.hGLDDevice, C_DefaultSynchro))
                M_GameFatalError(E_uwGameCantFlipDevice);
        }
    }
    PRF_fn_vStopChrono(PRF_C_ulFctFlip, PRF_C_pvMisc);
    M_IfCanDoDraw()
    {
        M_IfCanShowLastDraw()     /* the display's time, right after the synchro */
        GAM_fn_vSampleFrameTime();
        GAM_gs_bLastDrawShown = (unsigned char)!(GAM_g_ucEnginePass & GAM_C_ucEnginePassHidden);
    }

    M_IfCanDoFullStep()
    fn_vActualizeEngineClock();

    M_IfCanDoDraw()
    {
        if (gc_EraseBackground)
        {
            if (!GLD_bClearViewportWithChoice(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDFixViewport, GLD_C_CLEAR_BACKBUF | GLD_C_CLEAR_ZBUF))
                M_GameFatalError(E_uwGameCantClearViewPort);
        }
        else
        {
            if (!GLD_bClearViewportWithChoice(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDFixViewport, GLD_C_CLEAR_ZBUF))
                M_GameFatalError(E_uwGameCantClearViewPort);
        }
    }

    M_IfCanDoDraw()
    GLI_xClearViewingList();
    M_IfCanDoDraw()
    GLI_PC_fn_vBeginScene(mhDisplayDevice3D);
    M_IfCanDoFullStep()
    GLI_vUpdateEffectData(g_stEngineStructure.stEngineTimer.ulUsefulDeltaTime);

    M_IfCanDoDraw()
    if (!GLD_bRequestWriteToViewport(mhDisplayDevice3D, mhDisplayViewport3D,
                                     &g_stEngineStructure.stViewportAttr, &bEnabledWrite))
        M_GameFatalError(E_uwGameCantWriteToViewPort);

    if (bEnabledWrite)
    {
        HIE_tdstSuperObject *hSprObjCamera;
        MTH3D_tdstVector     stAbsolutePositionOfCamera;
        HIE_tdstSuperObject *hCamCurrentSector;

        M_IfCanDoFullStep()
        GEO_fn_vMorphAddInMainLoop();
        M_IfCannotDoDraw()
            return;

        hSprObjCamera = CAM_fn_hGetActiveCamera(CAM_e_MainViewport);
        POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSprObjCamera), &stAbsolutePositionOfCamera);
        hCamCurrentSector = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hSprObjCamera, SectInfo));

        fn_vSendBackGroundColor(hCamCurrentSector);

        PRF_fn_vStartChrono(PRF_C_ulFctSendSector, PRF_C_pvSendSector);
        /* the main view is drawn between the last two steps, the animations between two frames */
        {
            MTH_tdxReal xBlendFactor = (GAM_g_ucEnginePass & GAM_C_ucEnginePassHidden) ? MTH_C_ONE : GAM_fn_xGetBlendFactor();

            if (GLI_PC_fn_lGetHighFrameRate() && HIE_fn_bIsBlendOn()
                && HIE_fn_bBeginBlend(&g_stEngineStructure.stViewportAttr, &xBlendFactor))
            {
                PRF_fn_vStartChrono(PRF_C_ulFctBlendAnim, PRF_C_pvMisc);
                PLA_fn_vBlendAnimations(gp_stDynamicWorld, xBlendFactor);
                PRF_fn_vStopChrono(PRF_C_ulFctBlendAnim, PRF_C_pvMisc);
            }
        }
#ifdef RAYMAN2_MODERN
        GLM_fn_vBeginWorld();
#endif /* RAYMAN2_MODERN */
        SCT_fn_vSendSectorWhereIAmToViewportWithMirror(
            &stAbsolutePositionOfCamera, g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport, &g_stEngineStructure.stViewportAttr,
            hCamCurrentSector, g_stEngineStructure.ulDisplayMode);
        HIE_fn_vEndBlend();
        PRF_fn_vStopChrono(PRF_C_ulFctSendSector, PRF_C_pvSendSector);

        if (g_bInGameMenu)
        {
#ifdef RAYMAN2_MODERN
            GLM_fn_vSetDriverDraws(1);
#endif /* RAYMAN2_MODERN */
            GLI_fn_vDisplayMenuBackground(&g_stEngineStructure.stFixViewportAttr);
#ifdef RAYMAN2_MODERN
            GLM_fn_vSetDriverDraws(0);
#endif /* RAYMAN2_MODERN */
        }
        else
            fn_bDisplaySky(hCamCurrentSector, hSprObjCamera, &g_stEngineStructure.stViewportAttr);
    }
}

void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdxHandleToSuperObject h_SupObject)
{
	HIE_fn_vChangeFather(h_SupObject,gp_stDynamicWorld, fn_ucStandardGameGetPlatFormType(M_GetMSHandle(h_SupObject,StandardGame)));
}

void fn_vRecurseDestructChildLink(HIE_tdxHandleToSuperObject _hSuperObjRoot)
{
	HIE_tdxHandleToSuperObject hChild,hNextChild,hPlatformChild,hPlatformNextChild;
	long xI, xJ;

	HIE_M_ForEachMovingChildOf(_hSuperObjRoot,hChild,hNextChild,xI)
	{
		if( HIE_fn_ulGetSuperObjectType(hChild)==HIE_C_ulActor )
		{
			if( fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hChild,StandardGame))!=0 )
			{

				HIE_M_ForEachMovingChildOf(hChild,hPlatformChild,hPlatformNextChild,xJ)
				{
					if( HIE_fn_ulGetSuperObjectType(hPlatformChild)==HIE_C_ulActor )
					{

						HIE_fn_vChangeFather(hPlatformChild,_hSuperObjRoot, FALSE);
					}
				}
			}
			else
			{
				break;
			}
		}
	}
}

/* 0x0040b0e0 */
void fn_vDestructAllFatherSonLinks(void)
{
    HIE_tdxHandleToSuperObject hChild,hNextChild,hMainCharacter;
	long xI;

    hMainCharacter = g_stEngineStructure.g_hMainActor;

	HIE_M_ForEachMovingChildOf(hMainCharacter,hChild,hNextChild,xI)
    {
        if ( HIE_fn_ulGetSuperObjectType(hChild)==HIE_C_ulActor )
            {
                HIE_fn_vChangeFather(hChild,gp_stDynamicWorld, fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hChild,StandardGame)));
            }
    }

    fn_vRecurseDestructChildLink(gp_stDynamicWorld);
    fn_vRecurseDestructChildLink(gp_stInactiveDynamicWorld);
}

void fn_vDisplayAll(void)
{
    PRF_fn_vStartChrono( PRF_C_ulFctDisplaySpecific, PRF_C_pvSendToList );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplay, PRF_C_pvDisplaySendToList );

    PRF_fn_vStartChrono(PRF_C_ulFctSendToViewport, PRF_C_pvSendToViewPort);
    GLI_xSendListToViewport(&g_stEngineStructure.stViewportAttr);
#ifdef RAYMAN2_MODERN
    GLM_fn_vEndWorld(&g_stEngineStructure.stViewportAttr, !(GAM_g_ucEnginePass & GAM_C_ucEnginePassHidden));
#endif /* RAYMAN2_MODERN */
    PRF_fn_vStopChrono(PRF_C_ulFctSendToViewport, PRF_C_pvSendToViewPort);

    if (GLD_bWriteToViewportFinished(g_stEngineStructure.hGLDDevice, g_stEngineStructure.hGLDViewport) == 0)
    {
        M_GameFatalError(E_uwGameCantWriteToViewPortFinished);
    }

    PRF_fn_vStartChrono(PRF_C_ulFctDisplayFix, PRF_C_pvSendFix);
    fn_vDisplayFix();
    PRF_fn_vStopChrono(PRF_C_ulFctDisplayFix, PRF_C_pvSendFix);

    /* 0x403290 */
    CAM_vDisplayInfo();

    PRF_fn_vStopChrono( PRF_C_ulFctDisplaySpecific, PRF_C_pvSendToList );
    PRF_fn_vStartChrono( PRF_C_ulFctMainMisc, NULL );

    GAM_PC_M_bReleaseDrawSemaphore(g_stEngineStructure.hDrawSem);

    PRF_fn_vStartChrono(PRF_C_ulFctEndScene, PRF_C_pvMisc);
    GLI_PC_fn_vEndScene(g_stEngineStructure.hGLDDevice);
    PRF_fn_vStopChrono(PRF_C_ulFctEndScene, PRF_C_pvMisc);

    PRF_fn_vStopChrono( PRF_C_ulFctMainMisc, NULL );
    PRF_fn_vStartChrono( PRF_C_ulFctDisplaySpecific, PRF_C_pvSendToList );
    PRF_fn_vStopChrono( PRF_C_ulFctDisplaySpecific, PRF_C_pvSendToList );
}

long GAM_fn_lGetNbPersoActivableInSector(HIE_tdxHandleToSuperObject hSector)
{
	long lNbPerso=0;
	SECT_tdxHandleOfElementLstCharacter hCharacterList;
	int i;

	SECT_M_ForEachCharListInSector(hSector,hCharacterList,i) {
		if( M_ObjectIsActivable((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(SECT_GetCharacterInList(hCharacterList))) )
			lNbPerso++;
	}

	return lNbPerso;
}

long __cdecl GAM_fn_lGetNbPersoActive(void)
{
    long                 lNbPerso;
    HIE_tdxHandleToSuperObject hActiveSector;
    SECT_tdxHandleOfElementLstActivityInteraction hActivityList;
    int                  i;

    hActiveSector = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(g_stEngineStructure.g_hMainActor,SectInfo));

    lNbPerso = GAM_fn_lGetNbPersoActivableInSector(hActiveSector);

    SECT_M_ForEachActivityNodeInActivityInteractionList(hActiveSector,hActivityList,i) {
        lNbPerso += GAM_fn_lGetNbPersoActivableInSector(SECT_GetSectorInActivityList(hActivityList));
    }

    return lNbPerso;
}

unsigned char __cdecl GAM_fn_bIsCharacterActive(HIE_tdxHandleToSuperObject hSuperObj)
{

	return (unsigned char)
		   ( ((HIE_fn_hGetSuperObjectFather(hSuperObj)==gp_stDynamicWorld) ||
			  (HIE_fn_hGetSuperObjectFather(HIE_fn_hGetSuperObjectFather(hSuperObj))==gp_stDynamicWorld))
			 && M_ObjectIsActive(M_GetEngineObject(hSuperObj))
		   );
}

void fn_vClearDynamicHierarchy(HIE_tdxHandleToSuperObject _hSOCurrentSector)
{
    HIE_tdxHandleToSuperObject						hCharacter,hNextCharacter;
    HIE_tdxHandleToSuperObject						hChildSector;
    SECT_tdxHandleOfElementLstActivityInteraction hActivityList;
    long                 i;
    char                 cCounter;

    HIE_M_ForEachMovingChildOf(gp_stDynamicWorld,hCharacter,hNextCharacter,i)
    {
        if (( HIE_fn_ulGetSuperObjectType(hCharacter)==HIE_C_ulActor ) &&
            !CAM_fn_bSuperObjectIsACamera(hCharacter))
        {
            HIE_fn_vIsolate(hCharacter);
            if (fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hCharacter, StandardGame)) != 0)
            {
                HIE_fn_vSuperObjectAddHead(gp_stInactiveDynamicWorld, hCharacter);
            }
            else
            {
                HIE_fn_vSuperObjectAddTail(gp_stInactiveDynamicWorld, hCharacter);
            }
        }
    }

    if (_hSOCurrentSector)
    {
        cCounter = (char)g_stEngineStructure.stEngineTimer.ulTrameNumber;

        SECT_vSetCounterInSector( _hSOCurrentSector , cCounter );

		SECT_M_ForEachActivityNodeInActivityInteractionList(_hSOCurrentSector,hActivityList,i)
		{
			hChildSector = SECT_GetSectorInActivityList(hActivityList);
			SECT_vSetCounterInSector( hChildSector , cCounter );
		}
    }
}

void fn_vDesinitInactivePerso()
{
	HIE_tdxHandleToSuperObject hCharacter,hChild;

	for (hCharacter = gp_stInactiveDynamicWorld->hFirstElementDyn; hCharacter != NULL; hCharacter = hCharacter->hNextBrotherDyn)
	{
		if (M_ObjectIsActive((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(hCharacter)))
		{
			if( fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hCharacter,StandardGame))!=0 )
			{
				for (hChild = hCharacter->hFirstElementDyn; hChild != NULL; hChild = hChild->hNextBrotherDyn)
				{
					if (HIE_fn_ulGetSuperObjectType(hChild) == HIE_C_ulActor)
					{
						PLA_fn_vDesInitAllChildOfCharacter(hChild,(struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(hChild));
						M_UnactivateObject((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(hChild));
						SND_fn_vKillObjectSound2((SND_tdxHandle)hChild,g_lSoundObjectTypeAnim);
					}
				}
			}
			PLA_fn_vDesInitAllChildOfCharacter(hCharacter,(struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(hCharacter));
			M_UnactivateObject((struct tdstEngineObject_*)HIE_fn_hGetSuperObjectObject(hCharacter));
			SND_fn_vKillObjectSound2((SND_tdxHandle)hCharacter,g_lSoundObjectTypeAnim);
		}
	}
}

void fn_vInsertActorInDynamicHierarchy(HIE_tdxHandleToSuperObject _hCharacter, ACP_tdxBool _bNewInsert)
{
    struct tdstEngineObject_ *p_stObject;
    p_stObject = (struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(_hCharacter);

    if (M_ObjectIsActivable(p_stObject)
        &&
        (
          (_bNewInsert
            &&
            (
              !fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame)
              ||
              (fn_eStandardGameGetInitFlagWhenDeadOrTaken(p_stObject->h_StandardGame) < OI_WhenPlayerIsDead)
            )
          )
          ||
          (
            !fn_bf1StandardGameGetIsDesactivateAtAll(p_stObject->h_StandardGame)
          )
        )
      )
    {
        if (HIE_fn_hGetSuperObjectFather(_hCharacter) == gp_stInactiveDynamicWorld)
        {
            if (fn_ucStandardGameGetPlatFormType(M_GetMSHandle(_hCharacter, StandardGame)) != 0)
            {
                HIE_fn_vSuperObjectAddHead(gp_stDynamicWorld, _hCharacter);
            }
            else
            {
                HIE_fn_vSuperObjectAddTail(gp_stDynamicWorld, _hCharacter);
            }
            M_ActivateObject(p_stObject);
            if (_bNewInsert)
            {
                MS_tdxHandleToStandardGame hStdGame = M_GetMSHandle(_hCharacter, StandardGame);
                fn_vStandardGameSetCustomBits(hStdGame, fn_ulStandardGameGetCustomBits(hStdGame) | GAM_C_CustBitOutOfVisibility);
            }
        }
    }
}

void fn_vFillDynamicHierarchy(HIE_tdxHandleToSuperObject _hSOCurrentSector, ACP_tdxBool _bInit)
{
    long                                            i,j;
    SECT_tdxHandleOfElementLstCharacter             hCharacterList;
    SECT_tdxHandleOfElementLstActivityInteraction   hActivityList;
    HIE_tdxHandleToSuperObject                      hCharacter;
    HIE_tdxHandleToSuperObject                      hChildSector;
    tdxHandleToAlwaysActiveCharacterNode            hCharAlwaysActiveNode;
    HIE_tdxHandleToSuperObject                      *p_hGenerator;
    HIE_tdxHandleToSuperObject                      *p_hLastGenerator;
    ACP_tdxIndex                                    xIndex , xIndexMax;
    char                                            cCounter;
    ACP_tdxBool                                     bNewSector;

    cCounter = (char)g_stEngineStructure.stEngineTimer.ulTrameNumber;

    bNewSector = (ACP_tdxBool) (_bInit || ( SECT_cGetCounterInSector(_hSOCurrentSector) != cCounter ));

    SECT_M_ForEachCharListInSector(_hSOCurrentSector,hCharacterList,i)
    {
        hCharacter = SECT_GetCharacterInList(hCharacterList);
        fn_vInsertActorInDynamicHierarchy(hCharacter , bNewSector);
    }

    SECT_M_ForEachActivityNodeInActivityInteractionList(_hSOCurrentSector,hActivityList,i)
    {
        hChildSector = SECT_GetSectorInActivityList(hActivityList);
        bNewSector = (ACP_tdxBool) (_bInit || ( SECT_cGetCounterInSector(hChildSector) != cCounter ));
        SECT_M_ForEachCharListInSector(hChildSector,hCharacterList,j)
        {
            hCharacter = SECT_GetCharacterInList(hCharacterList);
            fn_vInsertActorInDynamicHierarchy(hCharacter , bNewSector);
        }
    }

    M_ForEachAlwaysActiveCharacterNode(hCharAlwaysActiveNode,i)
    {
        hCharacter = fn_hGetCharacterInAlwaysActiveCharacterNode(hCharAlwaysActiveNode);
        fn_vInsertActorInDynamicHierarchy(hCharacter , _bInit);
    }

    hCharacter = g_stAlways.d_stAlwaysSuperObject;
    p_hGenerator = g_stAlways.d_hAlwaysGenerator;
    p_hLastGenerator = p_hGenerator + g_stAlways.ulMaxNumberOfAlways;
    for( ; p_hGenerator < p_hLastGenerator; hCharacter++, p_hGenerator++ )
    {
        if( M_GetMSHandle(hCharacter, StandardGame) )
        {

            bNewSector = (ACP_tdxBool) (_bInit ||
                        (	M_GetMSHandle(hCharacter,SectInfo) &&
                            fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hCharacter,SectInfo)) &&
                            (SECT_cGetCounterInSector(fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hCharacter,SectInfo))) != cCounter) ));

            fn_vInsertActorInDynamicHierarchy(hCharacter , bNewSector);
        }
    }

    xIndexMax = HIE_fn_xGetNumberOfElementInFixViewport () ;
    for ( xIndex=0 ; xIndex<xIndexMax ; xIndex++)
    {
        HIE_tdxHandleToSuperObject hFixSPO ;

        hFixSPO = HIE_fn_hGetElementFormFixViewport (xIndex) ;
        fn_vInsertActorInDynamicHierarchy(hFixSPO , _bInit);
    }
}

void fn_vUpdateDynamicHierarchy(void)
{
	HIE_tdxHandleToSuperObject hActualSector;

	hActualSector = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(g_stEngineStructure.g_hMainActor,SectInfo));
	if( hActualSector != g_hSOCurrentMainSector )
	{
		ACP_tdxBool		bInit;

		bInit = (ACP_tdxBool)(g_hSOCurrentMainSector == NULL);
		g_hSOPreviousMainSector = g_hSOCurrentMainSector;
		g_hSOCurrentMainSector = hActualSector;
		fn_vClearDynamicHierarchy(g_hSOPreviousMainSector);
		fn_vFillDynamicHierarchy(g_hSOCurrentMainSector,bInit);
		fn_vDesinitInactivePerso();
	}
}
